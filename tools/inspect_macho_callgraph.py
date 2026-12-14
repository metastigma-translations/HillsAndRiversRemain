#!/usr/bin/env python3
"""Extract a paired ARMv6/ARMv7 direct-call graph from a 32-bit ARM Mach-O.

The executable is ARM-state code: all retained STABS N_FUN entries are word
aligned. This tool scans the complete __TEXT,__text section for ARM BL, BLX
(immediate), and BLX (register) encodings. Direct targets are resolved only
when they equal a retained N_FUN entry or a symbol in __symbol_stub4. Other
branch-shaped words are retained as unresolved candidates and are not promoted
to graph edges (important for literal pools embedded in __text).
"""
from __future__ import annotations

import argparse
import bisect
import csv
import hashlib
import json
import lzma
import re
import struct
import sys
from collections import Counter
from dataclasses import dataclass
from pathlib import Path
from typing import Iterable, Sequence

FAT_MAGIC = 0xCAFEBABE
FAT_MAGIC_64 = 0xCAFEBABF
CPU_TYPE_ARM = 12
CPU_SUBTYPE_ARM_V6 = 6
CPU_SUBTYPE_ARM_V7 = 9
LC_SEGMENT = 0x1
LC_SYMTAB = 0x2
LC_DYSYMTAB = 0xB
S_SYMBOL_STUBS = 0x8
INDIRECT_SYMBOL_LOCAL = 0x80000000
INDIRECT_SYMBOL_ABS = 0x40000000
ARM_BLX_REGISTER_MASK = 0x0FFFFFF0
ARM_BLX_REGISTER_VALUE = 0x012FFF30
COND_NAMES = ("eq", "ne", "cs", "cc", "mi", "pl", "vs", "vc",
              "hi", "ls", "ge", "lt", "gt", "le", "al", "nv")
DISASSEMBLY_CALL_RE = re.compile(
    r"^\s*([0-9a-fA-F]+):\s+(?:(?:[0-9a-fA-F]{2}\s+){4})([a-z][a-z0-9.]*)\s*(.*)$"
)
CALLSITE_FIELDS = (
    "architecture", "pc_hex", "instruction_word_hex", "call_kind", "condition",
    "target_hex", "target_kind", "target_symbol", "caller_symbol", "caller_demangled",
    "caller_source_path", "caller_object_path", "caller_address_hex", "target_demangled",
    "target_source_path", "target_object_path", "target_address_hex",
)


class MachOError(ValueError):
    """Malformed or unsupported Mach-O input."""


@dataclass(frozen=True)
class Function:
    architecture: str
    address: int
    size: int
    symbol: str
    demangled: str
    source_path: str
    object_path: str

    @property
    def end(self) -> int:
        return self.address + self.size

    @property
    def key(self) -> tuple[str, str]:
        return self.symbol, self.source_path


@dataclass(frozen=True)
class Section:
    segment: str
    name: str
    address: int
    size: int
    file_offset: int
    flags: int
    reserved1: int
    reserved2: int


@dataclass(frozen=True)
class MachOSlice:
    architecture: str
    cpu_type: int
    cpu_subtype: int
    slice_offset: int
    slice_size: int
    text: Section
    stubs: Section
    symbol_names: tuple[str, ...]
    indirect_symbols: tuple[int, ...]
    text_bytes: bytes
    stub_targets: dict[int, str]


@dataclass(frozen=True)
class DecodedCall:
    kind: str
    condition: str
    target: int | None
    register: str | None


def decode_arm_call(word: int) -> DecodedCall | None:
    """Decode only ARM BL, BLX immediate and BLX register encodings."""
    if (word & ARM_BLX_REGISTER_MASK) == ARM_BLX_REGISTER_VALUE:
        reg = word & 0xF
        names = ("r0", "r1", "r2", "r3", "r4", "r5", "r6", "r7",
                 "r8", "r9", "r10", "r11", "r12", "sp", "lr", "pc")
        return DecodedCall("blx_register", COND_NAMES[(word >> 28) & 0xF], None, names[reg])

    if ((word >> 25) & 0x7) != 0x5:
        return None

    cond = (word >> 28) & 0xF
    imm24 = word & 0x00FFFFFF
    if cond == 0xF:  # BLX immediate: H is bit 24, offset is signed 26-bit.
        offset = (imm24 << 2) | (((word >> 24) & 1) << 1)
        if offset & (1 << 25):
            offset -= 1 << 26
        return DecodedCall("blx_immediate", "nv", offset, None)

    if ((word >> 24) & 1) == 0:  # B/B<cond>, not a call.
        return None
    if imm24 & (1 << 23):
        imm24 -= 1 << 24
    return DecodedCall("bl", COND_NAMES[cond], imm24 << 2, None)


def iter_fat_slices(data: bytes) -> list[tuple[int, int, int, int]]:
    if len(data) < 4:
        raise MachOError("input is shorter than a Mach-O magic")
    magic = struct.unpack_from(">I", data, 0)[0]
    if magic == FAT_MAGIC_64:
        raise MachOError("FAT64 is outside the retained 32-bit source executable format")
    if magic != FAT_MAGIC:
        raise MachOError(f"expected FAT32 Mach-O, got {data[:4].hex()}")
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


def _cstring(strings: bytes, offset: int) -> str:
    if offset == 0:
        return ""
    if offset < 0 or offset >= len(strings):
        raise MachOError(f"string-table index {offset} outside table")
    end = strings.find(b"\0", offset)
    if end < 0:
        raise MachOError(f"unterminated string at table offset {offset}")
    return strings[offset:end].decode("utf-8", errors="replace")


def _parse_slice(data: bytes, offset: int, size: int, fat_cpu: int, fat_subtype: int) -> MachOSlice:
    blob = data[offset:offset + size]
    if len(blob) < 28 or blob[:4] != b"\xce\xfa\xed\xfe":
        raise MachOError("slice is not little-endian 32-bit Mach-O")
    _magic, cpu, subtype_signed, filetype, ncmds, sizeofcmds, _flags = struct.unpack_from("<IiiIIII", blob, 0)
    subtype = subtype_signed & 0x00FFFFFF
    if cpu != CPU_TYPE_ARM or (cpu, subtype) != (fat_cpu, fat_subtype):
        raise MachOError("FAT and thin ARM architecture metadata disagree")
    if filetype != 2:
        raise MachOError(f"expected MH_EXECUTE, got file type {filetype}")
    architecture = {CPU_SUBTYPE_ARM_V6: "armv6", CPU_SUBTYPE_ARM_V7: "armv7"}.get(subtype)
    if architecture is None:
        raise MachOError(f"unsupported ARM subtype {subtype}")

    command_end = 28 + sizeofcmds
    if command_end > len(blob):
        raise MachOError("load-command table exceeds slice bounds")
    position = 28
    symtab = None
    dysymtab = None
    sections: dict[tuple[str, str], Section] = {}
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
        elif command == LC_DYSYMTAB:
            if command_size < 80:
                raise MachOError("truncated LC_DYSYMTAB")
            dysymtab = struct.unpack_from("<20I", blob, position)
        elif command == LC_SEGMENT:
            if command_size < 56:
                raise MachOError("truncated LC_SEGMENT")
            segment = blob[position + 8:position + 24].split(b"\0", 1)[0].decode("ascii", "replace")
            nsects = struct.unpack_from("<I", blob, position + 48)[0]
            section_pos = position + 56
            if section_pos + nsects * 68 > position + command_size:
                raise MachOError("section table exceeds LC_SEGMENT")
            for _section_index in range(nsects):
                name = blob[section_pos:section_pos + 16].split(b"\0", 1)[0].decode("ascii", "replace")
                segname = blob[section_pos + 16:section_pos + 32].split(b"\0", 1)[0].decode("ascii", "replace")
                address, section_size, file_offset, _align, _reloff, _nreloc, flags, reserved1, reserved2 = struct.unpack_from(
                    "<IIIIIIIII", blob, section_pos + 32
                )
                section = Section(segname, name, address, section_size, file_offset, flags, reserved1, reserved2)
                sections[(segname, name)] = section
                section_pos += 68
        position += command_size
    if position != command_end:
        raise MachOError("load-command sizes do not sum to sizeofcmds")
    if symtab is None or dysymtab is None:
        raise MachOError("LC_SYMTAB and LC_DYSYMTAB are required")
    text = sections.get(("__TEXT", "__text"))
    stubs = sections.get(("__TEXT", "__symbol_stub4"))
    if text is None or stubs is None:
        raise MachOError("required __TEXT,__text or __TEXT,__symbol_stub4 section missing")
    if text.address % 4 or text.size % 4:
        raise MachOError("__text must be 4-byte aligned ARM-state code")
    if text.file_offset > len(blob) or text.size > len(blob) - text.file_offset:
        raise MachOError("__text file range exceeds slice")
    if stubs.file_offset > len(blob) or stubs.size > len(blob) - stubs.file_offset:
        raise MachOError("__symbol_stub4 file range exceeds slice")
    if stubs.reserved2 <= 0 or stubs.size % stubs.reserved2:
        raise MachOError("invalid __symbol_stub4 entry size")
    if stubs.flags & 0xFF != S_SYMBOL_STUBS:
        raise MachOError("__symbol_stub4 section type is not S_SYMBOL_STUBS")

    symbol_offset, symbol_count, string_offset, string_size = symtab
    if symbol_offset + symbol_count * 12 > len(blob) or string_offset + string_size > len(blob):
        raise MachOError("symbol or string table exceeds slice bounds")
    strings = blob[string_offset:string_offset + string_size]
    symbol_names = []
    for index in range(symbol_count):
        string_index = struct.unpack_from("<I", blob, symbol_offset + index * 12)[0]
        symbol_names.append(_cstring(strings, string_index))

    indirect_offset, indirect_count = dysymtab[14], dysymtab[15]
    if indirect_offset + indirect_count * 4 > len(blob):
        raise MachOError("indirect symbol table exceeds slice bounds")
    indirect_symbols = struct.unpack_from(f"<{indirect_count}I", blob, indirect_offset) if indirect_count else ()
    stub_count = stubs.size // stubs.reserved2
    if stubs.reserved1 + stub_count > len(indirect_symbols):
        raise MachOError("__symbol_stub4 range exceeds indirect symbol table")
    stub_targets = {}
    for index in range(stub_count):
        symbol_index = indirect_symbols[stubs.reserved1 + index]
        if symbol_index & (INDIRECT_SYMBOL_LOCAL | INDIRECT_SYMBOL_ABS):
            continue
        if symbol_index >= len(symbol_names):
            raise MachOError(f"stub indirect symbol index {symbol_index} exceeds nlist")
        name = symbol_names[symbol_index]
        if not name:
            raise MachOError(f"stub {index} maps to an empty symbol")
        stub_targets[stubs.address + index * stubs.reserved2] = name

    return MachOSlice(
        architecture, cpu, subtype, offset, size, text, stubs,
        tuple(symbol_names), tuple(indirect_symbols),
        blob[text.file_offset:text.file_offset + text.size], stub_targets,
    )


def parse_macho(data: bytes) -> list[MachOSlice]:
    parsed = [_parse_slice(data, *entry) for entry in iter_fat_slices(data)]
    architectures = [item.architecture for item in parsed]
    if set(architectures) != {"armv6", "armv7"} or len(architectures) != 2:
        raise MachOError(f"expected paired ARMv6/ARMv7 slices, got {architectures}")
    return parsed


def load_function_catalog(path: Path) -> dict[str, list[Function]]:
    if path.suffix == ".xz":
        raw = lzma.decompress(path.read_bytes()).decode("utf-8")
    elif path.suffix == ".gz":
        import gzip
        raw = gzip.decompress(path.read_bytes()).decode("utf-8")
    else:
        raw = path.read_text(encoding="utf-8")
    reader = csv.DictReader(raw.splitlines())
    required = {"architecture", "address_decimal", "size_bytes", "symbol_name", "demangled_name", "source_path", "object_path"}
    if reader.fieldnames is None or not required.issubset(reader.fieldnames):
        raise MachOError("function catalog lacks required STABS columns")
    result = {"armv6": [], "armv7": []}
    for row in reader:
        arch = row["architecture"]
        if arch not in result:
            continue
        fn = Function(arch, int(row["address_decimal"]), int(row["size_bytes"]), row["symbol_name"],
                      row["demangled_name"], row["source_path"], row["object_path"])
        if fn.size <= 0 or fn.address % 4:
            raise MachOError(f"invalid ARM function start/size: {fn}")
        result[arch].append(fn)
    for arch, functions in result.items():
        functions.sort(key=lambda fn: fn.address)
        if not functions:
            raise MachOError(f"catalog has no {arch} functions")
        for previous, current in zip(functions, functions[1:]):
            if previous.end > current.address:
                raise MachOError(f"overlapping {arch} function ranges: {previous.symbol!r}, {current.symbol!r}")
    return result


def _find_owner(address: int, functions: Sequence[Function], starts: Sequence[int]) -> Function | None:
    index = bisect.bisect_right(starts, address) - 1
    if index < 0:
        return None
    candidate = functions[index]
    return candidate if address < candidate.end else None


def scan_slice_calls(slice_info: MachOSlice, functions: Sequence[Function]) -> dict[str, object]:
    starts = [fn.address for fn in functions]
    exact_functions = {fn.address: fn for fn in functions}
    direct_sites = []
    indirect_sites = []
    unresolved = []
    for offset in range(0, len(slice_info.text_bytes), 4):
        pc = slice_info.text.address + offset
        word = struct.unpack_from("<I", slice_info.text_bytes, offset)[0]
        decoded = decode_arm_call(word)
        if decoded is None:
            continue
        owner = _find_owner(pc, functions, starts)
        if decoded.kind == "blx_register":
            indirect_sites.append({
                "architecture": slice_info.architecture,
                "pc": pc,
                "word": word,
                "caller": owner,
                "kind": decoded.kind,
                "condition": decoded.condition,
                "register": decoded.register,
            })
            continue

        assert decoded.target is not None
        target = pc + 8 + decoded.target
        if target in slice_info.stub_targets:
            target_kind = "external_symbol_stub"
            target_function = None
            target_symbol = slice_info.stub_targets[target]
        elif target in exact_functions:
            target_kind = "internal_function"
            target_function = exact_functions[target]
            target_symbol = target_function.symbol
        else:
            target_owner = _find_owner(target, functions, starts)
            in_text = slice_info.text.address <= target < slice_info.text.address + slice_info.text.size
            if target_owner is not None:
                target_kind = "function_interior"
                target_function = target_owner
                target_symbol = target_owner.symbol
            else:
                target_kind = "unresolved_text_target" if in_text else "unresolved_outside_code"
                target_function = None
                target_symbol = ""
            unresolved.append({
                "architecture": slice_info.architecture,
                "pc": pc,
                "word": word,
                "caller": owner,
                "kind": decoded.kind,
                "target": target,
                "target_kind": target_kind,
            })
            continue

        direct_sites.append({
            "architecture": slice_info.architecture,
            "pc": pc,
            "word": word,
            "caller": owner,
            "kind": decoded.kind,
            "condition": decoded.condition,
            "target": target,
            "target_kind": target_kind,
            "target_symbol": target_symbol,
            "target_function": target_function,
        })
    return {"direct_sites": direct_sites, "indirect_sites": indirect_sites, "unresolved": unresolved}


def _function_key(function: Function | None) -> tuple[str, str]:
    return (function.symbol, function.source_path) if function else ("<unattributed>", "")


def aggregate_edges(scans: dict[str, dict[str, object]]) -> tuple[list[dict[str, object]], list[dict[str, object]]]:
    internal_by_arch = {}
    external_by_arch = {}
    for arch, scan in scans.items():
        internal = Counter()
        external = Counter()
        details = {}
        for site in scan["direct_sites"]:
            caller = site["caller"]
            if caller is None:
                continue
            src = _function_key(caller)
            if site["target_kind"] == "internal_function":
                dest = _function_key(site["target_function"])
                key = (src, dest)
                internal[key] += 1
                details[key] = (caller, site["target_function"])
            elif site["target_kind"] == "external_symbol_stub":
                key = (src, site["target_symbol"])
                external[key] += 1
                details[key] = (caller, site["target_symbol"])
        internal_by_arch[arch] = (internal, details)
        external_by_arch[arch] = (external, details)

    def make_rows(kind: str, values: dict[str, tuple[Counter, dict]]) -> list[dict[str, object]]:
        left, right = values["armv6"][0], values["armv7"][0]
        rows = []
        for key in sorted(set(left) | set(right)):
            n6, n7 = left.get(key, 0), right.get(key, 0)
            detail = values["armv6"][1].get(key) or values["armv7"][1].get(key)
            caller = detail[0]
            row = {
                "edge_kind": kind,
                "caller_symbol": caller.symbol,
                "caller_demangled": caller.demangled,
                "caller_source_path": caller.source_path,
                "caller_object_path": caller.object_path,
                "armv6_call_count": n6,
                "armv7_call_count": n7,
                "parity": "exact" if n6 == n7 else "DIFFERENT",
            }
            if kind == "internal_function":
                target = detail[1]
                row.update({"target_symbol": target.symbol, "target_demangled": target.demangled,
                            "target_source_path": target.source_path, "target_object_path": target.object_path})
            else:
                row.update({"target_symbol": detail[1], "target_demangled": "", "target_source_path": "", "target_object_path": ""})
            rows.append(row)
        return rows

    return make_rows("internal_function", internal_by_arch), make_rows("external_symbol_stub", external_by_arch)


def validate_disassembly_call_sites(
    disassembly_path: Path,
    scan: dict[str, object],
) -> dict[str, object]:
    """Require exact PC-set agreement with llvm-objdump's BL/BLX mnemonics."""
    disassembled: set[int] = set()
    for line_number, line in enumerate(disassembly_path.read_text(encoding="utf-8").splitlines(), 1):
        match = DISASSEMBLY_CALL_RE.match(line)
        if match is None:
            continue
        mnemonic = match.group(2).lower()
        if mnemonic == "bl" or mnemonic.startswith("blx"):
            disassembled.add(int(match.group(1), 16))

    scanned = {
        site["pc"]
        for group in (scan["direct_sites"], scan["indirect_sites"], scan["unresolved"])
        for site in group
    }
    missing = sorted(scanned - disassembled)
    extra = sorted(disassembled - scanned)
    if missing or extra:
        raise MachOError(
            f"{disassembly_path.name} BL/BLX PC mismatch: "
            f"scanner-only={len(missing)}, disassembly-only={len(extra)}"
        )
    return {
        "all_call_instruction_pcs_match": True,
        "bl_blx_instruction_count": len(disassembled),
        "missing_from_disassembly": 0,
        "extra_in_disassembly": 0,
    }


def paired_indirect_summary(scans: dict[str, dict[str, object]]) -> list[dict[str, object]]:
    counters = {}
    for arch, scan in scans.items():
        counter = Counter()
        details = {}
        for site in scan["indirect_sites"]:
            caller = site["caller"]
            key = (_function_key(caller), site["kind"], site["condition"], site["register"])
            counter[key] += 1
            details[key] = caller
        counters[arch] = (counter, details)
    rows = []
    a, b = counters["armv6"][0], counters["armv7"][0]
    for key in sorted(set(a) | set(b)):
        caller = counters["armv6"][1].get(key) or counters["armv7"][1].get(key)
        rows.append({
            "caller_symbol": caller.symbol if caller else "<unattributed>",
            "caller_demangled": caller.demangled if caller else "<unattributed>",
            "caller_source_path": caller.source_path if caller else "",
            "call_kind": key[1], "condition": key[2], "register": key[3],
            "armv6_call_count": a.get(key, 0), "armv7_call_count": b.get(key, 0),
            "parity": "exact" if a.get(key, 0) == b.get(key, 0) else "DIFFERENT",
        })
    return rows


def _write_xz_csv(path: Path, fields: Sequence[str], rows: Iterable[dict[str, object]]) -> None:
    import io
    stream = io.StringIO(newline="")
    writer = csv.DictWriter(stream, fieldnames=fields, lineterminator="\n", extrasaction="ignore")
    writer.writeheader()
    writer.writerows(rows)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(lzma.compress(stream.getvalue().encode("utf-8"), format=lzma.FORMAT_XZ, check=lzma.CHECK_CRC64, preset=9))


def _function_to_flat(prefix: str, function: Function | None) -> dict[str, object]:
    """Return function metadata; the resolved target symbol is stored separately."""
    if function is None:
        return {f"{prefix}_demangled": "", f"{prefix}_source_path": "",
                f"{prefix}_object_path": "", f"{prefix}_address_hex": ""}
    return {f"{prefix}_demangled": function.demangled,
            f"{prefix}_source_path": function.source_path, f"{prefix}_object_path": function.object_path,
            f"{prefix}_address_hex": f"0x{function.address:08X}"}


def build_outputs(
    macho_path: Path,
    catalog_path: Path,
    out_dir: Path,
    disassembly_paths: dict[str, Path] | None = None,
) -> dict[str, object]:
    binary = macho_path.read_bytes()
    slices = parse_macho(binary)
    catalog = load_function_catalog(catalog_path)
    for item in slices:
        text_end = item.text.address + item.text.size
        for function in catalog[item.architecture]:
            if function.address < item.text.address or function.end > text_end:
                raise MachOError(
                    f"{item.architecture} function {function.symbol!r} span "
                    f"0x{function.address:X}+0x{function.size:X} escapes __text"
                )
    scans = {item.architecture: scan_slice_calls(item, catalog[item.architecture]) for item in slices}
    disassembly_validation = None
    if disassembly_paths is not None:
        if set(disassembly_paths) != {"armv6", "armv7"}:
            raise MachOError("disassembly validation requires both armv6 and armv7 files")
        disassembly_validation = {
            architecture: validate_disassembly_call_sites(disassembly_paths[architecture], scans[architecture])
            for architecture in ("armv6", "armv7")
        }
    internal_edges, stub_edges = aggregate_edges(scans)
    indirect_edges = paired_indirect_summary(scans)

    site_rows = []
    for arch, scan in scans.items():
        for site in scan["direct_sites"]:
            caller = site["caller"]
            row = {
                "architecture": arch, "pc_hex": f"0x{site['pc']:08X}",
                "instruction_word_hex": f"0x{site['word']:08X}",
                "call_kind": site["kind"], "condition": site["condition"],
                "target_hex": f"0x{site['target']:08X}", "target_kind": site["target_kind"],
                "target_symbol": site["target_symbol"],
            }
            row.update(_function_to_flat("caller", caller))
            row.update(_function_to_flat("target", site["target_function"]))
            site_rows.append(row)

    indirect_rows = []
    for arch, scan in scans.items():
        for site in scan["indirect_sites"]:
            row = {"architecture": arch, "pc_hex": f"0x{site['pc']:08X}",
                   "instruction_word_hex": f"0x{site['word']:08X}", "call_kind": site["kind"],
                   "condition": site["condition"], "register": site["register"]}
            row.update(_function_to_flat("caller", site["caller"]))
            indirect_rows.append(row)

    unresolved_rows = []
    for arch, scan in scans.items():
        for site in scan["unresolved"]:
            row = {"architecture": arch, "pc_hex": f"0x{site['pc']:08X}",
                   "instruction_word_hex": f"0x{site['word']:08X}", "call_kind": site["kind"],
                   "target_hex": f"0x{site['target'] & 0xFFFFFFFF:08X}",
                   "target_kind": site["target_kind"]}
            row.update(_function_to_flat("caller", site["caller"]))
            unresolved_rows.append(row)

    out_dir.mkdir(parents=True, exist_ok=True)
    callsite_path = out_dir / "FUNCTION_CALL_SITES_ARMV6_ARMV7.csv.xz"
    edge_path = out_dir / "FUNCTION_CALL_EDGES_ARMV6_ARMV7.csv.xz"
    indirect_path = out_dir / "FUNCTION_INDIRECT_CALLS_ARMV6_ARMV7.csv.xz"
    unresolved_path = out_dir / "FUNCTION_UNRESOLVED_BRANCH_CANDIDATES_ARMV6_ARMV7.csv.xz"
    edge_rows = internal_edges + stub_edges
    _write_xz_csv(callsite_path, CALLSITE_FIELDS, site_rows)
    _write_xz_csv(edge_path, ["edge_kind", "caller_symbol", "caller_demangled", "caller_source_path", "caller_object_path", "target_symbol", "target_demangled", "target_source_path", "target_object_path",
                              "armv6_call_count", "armv7_call_count", "parity"], edge_rows)
    _write_xz_csv(indirect_path, ["architecture", "pc_hex", "instruction_word_hex", "call_kind", "condition", "register", "caller_symbol", "caller_demangled", "caller_source_path", "caller_object_path", "caller_address_hex"], indirect_rows)
    _write_xz_csv(unresolved_path, ["architecture", "pc_hex", "instruction_word_hex", "call_kind", "target_hex", "target_kind", "caller_symbol", "caller_demangled", "caller_source_path", "caller_object_path", "caller_address_hex"], unresolved_rows)

    counts = {}
    for arch, scan in scans.items():
        direct_internal = [x for x in scan["direct_sites"] if x["target_kind"] == "internal_function"]
        direct_stub = [x for x in scan["direct_sites"] if x["target_kind"] == "external_symbol_stub"]
        incoming = Counter(x["target_function"].key for x in direct_internal)
        outgoing = Counter(x["caller"].key for x in direct_internal if x["caller"] is not None)
        funcs = catalog[arch]
        counts[arch] = {
            "function_count": len(funcs),
            "direct_internal_call_sites": len(direct_internal),
            "direct_external_stub_call_sites": len(direct_stub),
            "direct_call_sites_total": len(direct_internal) + len(direct_stub),
            "indirect_blx_register_sites": len(scan["indirect_sites"]),
            "indirect_blx_sites_attributed_to_function": sum(x["caller"] is not None for x in scan["indirect_sites"]),
            "unresolved_branch_shaped_words": len(scan["unresolved"]),
            "unique_internal_edges": len({(x["caller"].key, x["target_function"].key) for x in direct_internal}),
            "unique_external_stub_edges": len({(x["caller"].key, x["target_symbol"]) for x in direct_stub}),
            "functions_with_direct_outgoing_calls": len(outgoing),
            "functions_with_direct_incoming_calls": len(incoming),
            "functions_without_direct_outgoing_calls": len(funcs) - len(outgoing),
            "functions_without_direct_incoming_calls": len(funcs) - len(incoming),
        }

    internal_parity = all(row["parity"] == "exact" for row in internal_edges)
    stub_parity = all(row["parity"] == "exact" for row in stub_edges)
    indirect_parity = all(row["parity"] == "exact" for row in indirect_edges)
    manifest = {
        "schema_version": 1,
        "source_macho": macho_path.name,
        "source_macho_sha256": hashlib.sha256(binary).hexdigest(),
        "function_catalogue": catalog_path.name,
        "function_catalogue_sha256": hashlib.sha256(catalog_path.read_bytes()).hexdigest(),
        "callsite_file": callsite_path.name,
        "edge_file": edge_path.name,
        "indirect_file": indirect_path.name,
        "unresolved_candidate_file": unresolved_path.name,
        "counts_by_architecture": counts,
        "disassembly_validation": disassembly_validation,
        "paired_graph_parity": {
            "internal_edge_keys_and_multiplicity_match": internal_parity,
            "external_stub_edge_keys_and_multiplicity_match": stub_parity,
            "indirect_caller_and_register_counts_match": indirect_parity,
            "internal_unique_edges": len(internal_edges),
            "external_unique_edges": len(stub_edges),
            "indirect_caller_register_groups": len(indirect_edges),
        },
        "interpretation": {
            "direct_internal": "ARM BL/BLX-immediate targets exactly matching an N_FUN entry",
            "external_stub": "ARM BL/BLX-immediate targets mapped by __symbol_stub4 and LC_DYSYMTAB indirect symbols",
            "indirect": "BLX register call; destination is dynamic and intentionally unresolved",
            "unresolved_candidates": "Branch-shaped words not resolving to an N_FUN entry or __symbol_stub4; not counted as calls",
            "scope": "ARM-state direct call edges only; B/conditional B, BX register tail transfers and Objective-C dispatch semantics are outside this graph",
        },
    }
    manifest_path = out_dir / "FUNCTION_CALLGRAPH_MANIFEST.json"
    manifest_path.write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    return manifest


def main(argv: Sequence[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("macho", type=Path, help="original FAT32 ARMv6/ARMv7 executable")
    parser.add_argument("--catalog", type=Path, required=True, help="STABS function catalogue CSV, .gz or .xz")
    parser.add_argument("--out-dir", type=Path, default=Path("function_callgraph"))
    parser.add_argument("--armv6-disassembly", type=Path, help="optional llvm-objdump -macho --arch=armv6 -d output for call-PC cross-check")
    parser.add_argument("--armv7-disassembly", type=Path, help="optional llvm-objdump -macho --arch=armv7 -d output for call-PC cross-check")
    args = parser.parse_args(argv)
    try:
        disassembly_paths = None
        if args.armv6_disassembly is not None or args.armv7_disassembly is not None:
            if args.armv6_disassembly is None or args.armv7_disassembly is None:
                raise MachOError("provide both --armv6-disassembly and --armv7-disassembly")
            disassembly_paths = {"armv6": args.armv6_disassembly, "armv7": args.armv7_disassembly}
        result = build_outputs(args.macho, args.catalog, args.out_dir, disassembly_paths)
    except (OSError, MachOError, struct.error) as error:
        print(f"error: {error}", file=sys.stderr)
        return 2
    print(json.dumps({"out_dir": str(args.out_dir), "counts_by_architecture": result["counts_by_architecture"],
                      "paired_graph_parity": result["paired_graph_parity"],
                      "disassembly_validation": result["disassembly_validation"]}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
