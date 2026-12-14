#!/usr/bin/env python3
"""Build a paired ARMv6/ARMv7 function catalogue from Mach-O STABS records.

The original app executable retains N_SO source-file records and paired N_FUN
function-start/function-size records. This tool preserves their native symbol
names and addresses, verifies each function span against __TEXT,__text, and
emits a deterministic CSV suitable for repository-wide analysis.
"""

from __future__ import annotations

import argparse
import csv
import gzip
import hashlib
import io
import json
import lzma
import shutil
import struct
import subprocess
import sys
from dataclasses import asdict, dataclass
from pathlib import Path
from typing import Sequence

FAT_MAGIC = 0xCAFEBABE
FAT_MAGIC_64 = 0xCAFEBABF
MH_MAGIC = 0xFEEDFACE
LC_SEGMENT = 0x1
LC_SYMTAB = 0x2
N_FUN = 0x24
N_SO = 0x64
N_OSO = 0x66
CPU_TYPE_ARM = 12
CPU_SUBTYPE_ARM_V6 = 6
CPU_SUBTYPE_ARM_V7 = 9

CSV_FIELDS = (
    "architecture",
    "cpu_type",
    "cpu_subtype",
    "address_hex",
    "address_decimal",
    "size_bytes",
    "symbol_name",
    "demangled_name",
    "source_path",
    "object_path",
)


class MachOError(ValueError):
    """Malformed or unsupported Mach-O input."""


@dataclass(frozen=True)
class SliceInfo:
    architecture: str
    cpu_type: int
    cpu_subtype: int
    slice_offset: int
    slice_size: int
    text_address: int
    text_size: int


@dataclass(frozen=True)
class FunctionRecord:
    architecture: str
    cpu_type: int
    cpu_subtype: int
    address: int
    size: int
    symbol_name: str
    demangled_name: str
    source_path: str
    object_path: str

    def to_csv_row(self) -> dict[str, str | int]:
        return {
            "architecture": self.architecture,
            "cpu_type": self.cpu_type,
            "cpu_subtype": self.cpu_subtype,
            "address_hex": f"0x{self.address:08X}",
            "address_decimal": self.address,
            "size_bytes": self.size,
            "symbol_name": self.symbol_name,
            "demangled_name": self.demangled_name,
            "source_path": self.source_path,
            "object_path": self.object_path,
        }


def _cstring(table: bytes, offset: int) -> str:
    if offset == 0:
        return ""
    if offset < 0 or offset >= len(table):
        raise MachOError(f"string-table index {offset} is out of range")
    end = table.find(b"\\0", offset)
    if end < 0:
        raise MachOError(f"unterminated string at string-table index {offset}")
    return table[offset:end].decode("utf-8", errors="replace")


def _macho_slices(data: bytes) -> list[tuple[int, int, int, int]]:
    """Return (offset, size, cpu_type, cpu_subtype) for thin or FAT32 Mach-O."""
    if len(data) < 4:
        raise MachOError("input is shorter than a Mach-O magic")
    magic = struct.unpack_from(">I", data, 0)[0]
    if magic == FAT_MAGIC:
        if len(data) < 8:
            raise MachOError("truncated FAT header")
        count = struct.unpack_from(">I", data, 4)[0]
        if count == 0 or 8 + count * 20 > len(data):
            raise MachOError("invalid FAT architecture table")
        slices = []
        for index in range(count):
            cpu, subtype, offset, size, _align = struct.unpack_from(">IIIII", data, 8 + index * 20)
            if offset > len(data) or size > len(data) - offset:
                raise MachOError(f"FAT slice {index} exceeds file bounds")
            slices.append((offset, size, cpu, subtype & 0x00FFFFFF))
        return slices
    if magic == FAT_MAGIC_64:
        raise MachOError("FAT64 is not needed for the 32-bit ARM source executable")
    if data[:4] == b"\\xce\\xfa\\xed\\xfe":
        if len(data) < 28:
            raise MachOError("truncated thin Mach-O header")
        _magic, cpu, subtype, _filetype, _ncmds, _sizeofcmds, _flags = struct.unpack_from("<IiiIIII", data, 0)
        return [(0, len(data), cpu, subtype & 0x00FFFFFF)]
    raise MachOError(f"unsupported Mach-O magic {data[:4].hex()}")


def _parse_slice(data: bytes, offset: int, size: int, fat_cpu: int, fat_subtype: int) -> tuple[SliceInfo, list[FunctionRecord]]:
    blob = data[offset : offset + size]
    if len(blob) < 28 or blob[:4] != b"\\xce\\xfa\\xed\\xfe":
        raise MachOError("slice is not a little-endian 32-bit Mach-O")
    _magic, cpu, subtype_signed, filetype, ncmds, sizeofcmds, _flags = struct.unpack_from("<IiiIIII", blob, 0)
    subtype = subtype_signed & 0x00FFFFFF
    if cpu != CPU_TYPE_ARM:
        raise MachOError(f"unexpected CPU type {cpu}; expected 32-bit ARM")
    if (fat_cpu, fat_subtype) != (cpu, subtype):
        raise MachOError("FAT architecture metadata disagrees with inner Mach-O header")
    if filetype != 2:
        raise MachOError(f"expected MH_EXECUTE (2), got file type {filetype}")
    architecture = {
        CPU_SUBTYPE_ARM_V6: "armv6",
        CPU_SUBTYPE_ARM_V7: "armv7",
    }.get(subtype, f"arm-subtype-{subtype}")

    command_end = 28 + sizeofcmds
    if command_end > len(blob):
        raise MachOError("load-command table exceeds slice bounds")
    position = 28
    symtab: tuple[int, int, int, int] | None = None
    text_section: tuple[int, int] | None = None
    for _ in range(ncmds):
        if position + 8 > command_end:
            raise MachOError("truncated load command")
        command, command_size = struct.unpack_from("<II", blob, position)
        if command_size < 8 or position + command_size > command_end:
            raise MachOError("invalid load-command size")
        if command == LC_SYMTAB:
            if command_size < 24:
                raise MachOError("truncated LC_SYMTAB")
            symtab = struct.unpack_from("<IIII", blob, position + 8)
        elif command == LC_SEGMENT:
            if command_size < 56:
                raise MachOError("truncated LC_SEGMENT")
            segment_name = blob[position + 8 : position + 24].split(b"\\0", 1)[0].decode("ascii", "replace")
            section_count = struct.unpack_from("<I", blob, position + 48)[0]
            section_position = position + 56
            if section_position + section_count * 68 > position + command_size:
                raise MachOError("section table exceeds LC_SEGMENT")
            for _section_index in range(section_count):
                section_name = blob[section_position : section_position + 16].split(b"\\0", 1)[0].decode("ascii", "replace")
                section_segment = blob[section_position + 16 : section_position + 32].split(b"\\0", 1)[0].decode("ascii", "replace")
                address, section_size = struct.unpack_from("<II", blob, section_position + 32)
                if segment_name == "__TEXT" and section_segment == "__TEXT" and section_name == "__text":
                    text_section = (address, section_size)
                section_position += 68
        position += command_size
    if position != command_end:
        raise MachOError("load-command sizes do not sum to sizeofcmds")
    if symtab is None or text_section is None:
        raise MachOError("required LC_SYMTAB or __TEXT,__text section is missing")

    symbol_offset, symbol_count, string_offset, string_size = symtab
    if symbol_offset + symbol_count * 12 > len(blob) or string_offset + string_size > len(blob):
        raise MachOError("symbol or string table exceeds slice bounds")
    string_table = blob[string_offset : string_offset + string_size]
    text_start, text_size = text_section
    text_end = text_start + text_size

    records: list[FunctionRecord] = []
    source_path = ""
    object_path = ""
    pending: tuple[int, str, str, str, int] | None = None
    for index in range(symbol_count):
        str_index, symbol_type, section_index, _description, value = struct.unpack_from(
            "<IBBHI", blob, symbol_offset + index * 12
        )
        name = _cstring(string_table, str_index)
        if symbol_type == N_SO:
            source_path = name
        elif symbol_type == N_OSO:
            object_path = name
        elif symbol_type == N_FUN:
            if name:
                if pending is not None:
                    raise MachOError(f"N_FUN {pending[1]!r} has no size record before next function")
                if not source_path:
                    raise MachOError(f"function {name!r} has no active N_SO source path")
                if section_index != 1:
                    raise MachOError(f"function {name!r} points to section {section_index}, expected __text section 1")
                pending = (value, name, source_path, object_path, section_index)
            elif pending is not None:
                address, symbol_name, source, object_file, _section = pending
                function_size = value
                if function_size <= 0:
                    raise MachOError(f"function {symbol_name!r} has invalid size {function_size}")
                if address < text_start or address >= text_end or address + function_size > text_end:
                    raise MachOError(f"function {symbol_name!r} span 0x{address:X}+0x{function_size:X} escapes __text")
                records.append(FunctionRecord(
                    architecture=architecture, cpu_type=cpu, cpu_subtype=subtype,
                    address=address, size=function_size, symbol_name=symbol_name,
                    demangled_name=symbol_name, source_path=source, object_path=object_file,
                ))
                pending = None
    if pending is not None:
        raise MachOError(f"last N_FUN {pending[1]!r} has no matching size record")
    if not records:
        raise MachOError(f"no N_FUN function records found in {architecture} slice")
    return SliceInfo(architecture, cpu, subtype, offset, size, text_start, text_size), records


def demangle_symbols(records: Sequence[FunctionRecord]) -> list[FunctionRecord]:
    tool = shutil.which("llvm-cxxfilt") or shutil.which("c++filt")
    if not tool:
        return list(records)
    indices, names = [], []
    for index, record in enumerate(records):
        candidate = record.symbol_name[1:] if record.symbol_name.startswith("__Z") else record.symbol_name
        if candidate.startswith("_Z"):
            indices.append(index)
            names.append(candidate)
    if not names:
        return list(records)
    try:
        completed = subprocess.run([tool], input="\\n".join(names) + "\\n", text=True, check=True, capture_output=True)
    except (OSError, subprocess.SubprocessError):
        return list(records)
    demangled = completed.stdout.splitlines()
    if len(demangled) != len(indices):
        raise MachOError("demangler returned an unexpected number of lines")
    updated = list(records)
    for index, name in zip(indices, demangled):
        old = updated[index]
        updated[index] = FunctionRecord(
            old.architecture, old.cpu_type, old.cpu_subtype, old.address, old.size,
            old.symbol_name, name, old.source_path, old.object_path,
        )
    return updated


def extract_function_catalog(data: bytes) -> tuple[list[SliceInfo], list[FunctionRecord]]:
    infos, functions = [], []
    for offset, size, cpu, subtype in _macho_slices(data):
        info, records = _parse_slice(data, offset, size, cpu, subtype)
        infos.append(info)
        functions.extend(demangle_symbols(records))
    names = [info.architecture for info in infos]
    if len(names) != len(set(names)):
        raise MachOError(f"duplicate architecture slices: {names}")
    return infos, functions


def validate_paired_slices(functions: Sequence[FunctionRecord], architectures: Sequence[str]) -> dict[str, int]:
    if set(architectures) != {"armv6", "armv7"}:
        raise MachOError(f"expected paired armv6/armv7 slices; found {list(architectures)}")
    by_arch = {"armv6": {}, "armv7": {}}
    for record in functions:
        key = (record.symbol_name, record.source_path)
        if key in by_arch[record.architecture]:
            raise MachOError(f"duplicate function key in {record.architecture}: {key}")
        by_arch[record.architecture][key] = record
    arm6, arm7 = by_arch["armv6"], by_arch["armv7"]
    missing_arm7, missing_arm6 = sorted(set(arm6) - set(arm7)), sorted(set(arm7) - set(arm6))
    if missing_arm6 or missing_arm7:
        raise MachOError(f"ARM slice symbol/source sets differ: armv6-only={len(missing_arm7)}, armv7-only={len(missing_arm6)}")
    return {
        "paired_functions": len(arm6),
        "function_size_differences": sum(arm6[key].size != arm7[key].size for key in arm6),
        "function_address_differences": sum(arm6[key].address != arm7[key].address for key in arm6),
    }


def validate_non_overlapping_functions(functions: Sequence[FunctionRecord]) -> dict[str, int]:
    counts = {}
    for architecture in sorted({record.architecture for record in functions}):
        rows = sorted(
            (record.address, record.address + record.size, record.symbol_name)
            for record in functions if record.architecture == architecture
        )
        for previous, current in zip(rows, rows[1:]):
            if previous[1] > current[0]:
                raise MachOError(f"overlapping {architecture} functions: {previous[2]!r} and {current[2]!r}")
        counts[architecture] = len(rows)
    return counts


def write_catalog_csv(path: Path, functions: Sequence[FunctionRecord]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    ordered = sorted(functions, key=lambda row: (row.architecture, row.address, row.symbol_name))
    stream = io.StringIO(newline="")
    writer = csv.DictWriter(stream, fieldnames=CSV_FIELDS, lineterminator="\\n")
    writer.writeheader()
    for record in ordered:
        writer.writerow(record.to_csv_row())
    content = stream.getvalue().encode("utf-8")
    if path.suffix == ".gz":
        path.write_bytes(gzip.compress(content, compresslevel=9, mtime=0))
    elif path.suffix == ".xz":
        path.write_bytes(lzma.compress(content, format=lzma.FORMAT_XZ, check=lzma.CHECK_CRC64, preset=9))
    else:
        path.write_bytes(content)


def build_manifest(
    input_path: Path, data: bytes, infos: Sequence[SliceInfo], functions: Sequence[FunctionRecord],
    pair_summary: dict[str, int], non_overlapping_counts: dict[str, int],
    source_archive_path: Path | None = None, catalog_path: Path | None = None,
    source_archive_member: str | None = None,
) -> dict[str, object]:
    return {
        "schema_version": 1,
        "source_file": input_path.name,
        "source_sha256": hashlib.sha256(data).hexdigest(),
        "source_archive": source_archive_path.name if source_archive_path else None,
        "source_archive_sha256": hashlib.sha256(source_archive_path.read_bytes()).hexdigest() if source_archive_path else None,
        "source_archive_member": source_archive_member,
        "function_catalogue": catalog_path.name if catalog_path else "FUNCTION_CATALOG_ARMV6_ARMV7.csv.xz",
        "function_catalogue_sha256": hashlib.sha256(catalog_path.read_bytes()).hexdigest() if catalog_path else None,
        "function_count_total": len(functions),
        "demangled_function_count": sum(record.symbol_name != record.demangled_name for record in functions),
        "non_overlapping_function_count_by_architecture": non_overlapping_counts,
        "function_count_by_architecture": {
            architecture: sum(record.architecture == architecture for record in functions)
            for architecture in sorted({record.architecture for record in functions})
        },
        "source_file_count_by_architecture": {
            architecture: len({record.source_path for record in functions if record.architecture == architecture})
            for architecture in sorted({record.architecture for record in functions})
        },
        "paired_slice_comparison": pair_summary,
        "demangler": shutil.which("llvm-cxxfilt") or shutil.which("c++filt") or "unavailable; demangled_name equals symbol_name",
        "slices": [asdict(info) for info in infos],
        "columns": list(CSV_FIELDS),
    }


def main(argv: Sequence[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path, help="thin or FAT32 32-bit ARM Mach-O executable")
    parser.add_argument("--csv", type=Path, default=Path("FUNCTION_CATALOG_ARMV6_ARMV7.csv.xz"), help="CSV output; .gz and .xz suffixes write deterministic compressed CSV")
    parser.add_argument("--manifest", type=Path, default=Path("FUNCTION_CATALOG_MANIFEST.json"))
    parser.add_argument("--source-archive", type=Path, help="optional original ZIP used to extract the executable")
    parser.add_argument("--source-archive-member", help="exact ZIP member path of the executable")
    parser.add_argument("--no-pair-check", action="store_true", help="skip exact ARMv6/ARMv7 symbol/source set comparison")
    args = parser.parse_args(argv)
    try:
        data = args.input.read_bytes()
        infos, functions = extract_function_catalog(data)
        pair_summary = {} if args.no_pair_check else validate_paired_slices(functions, [info.architecture for info in infos])
        non_overlapping_counts = validate_non_overlapping_functions(functions)
        write_catalog_csv(args.csv, functions)
        manifest = build_manifest(data=data, input_path=args.input, infos=infos, functions=functions,
            pair_summary=pair_summary, non_overlapping_counts=non_overlapping_counts,
            source_archive_path=args.source_archive, catalog_path=args.csv,
            source_archive_member=args.source_archive_member)
        args.manifest.parent.mkdir(parents=True, exist_ok=True)
        args.manifest.write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\\n", encoding="utf-8")
    except (OSError, MachOError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 2
    print(json.dumps({
        "csv": str(args.csv), "manifest": str(args.manifest), "functions": len(functions),
        "slices": {info.architecture: sum(row.architecture == info.architecture for row in functions) for info in infos},
        "paired": pair_summary,
    }, ensure_ascii=False, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
