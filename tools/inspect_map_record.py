#!/usr/bin/env python3
"""Inspect native-confirmed fields in one indexed map DAT record.

This is deliberately not a full map decoder. It reports only byte locations
that are directly read by the original MapData::LoadMapData implementation.
"""
from __future__ import annotations

import argparse
import json
import sys
from dataclasses import asdict, dataclass
from pathlib import Path
from typing import Any

try:
    from .inspect_map_pack import MapPackFormatError, parse_map_pack
except ImportError:  # Running as `python tools/inspect_map_record.py ...`
    from inspect_map_pack import MapPackFormatError, parse_map_pack


@dataclass(frozen=True)
class NativeMapRecordFields:
    section_number: int
    section_start: int
    section_end: int
    section_size: int
    tag_byte: int
    tag_is_ascii_one: bool
    byte_15: int
    state_data_bytes_25_to_28: tuple[int, int, int, int]
    byte_29: int
    byte_30: int
    first_64_bytes_hex: str
    bytes_31_to_0x588_length: int

    def to_dict(self) -> dict[str, Any]:
        return asdict(self)


def inspect_map_record(data: bytes, section_number: int = 1) -> NativeMapRecordFields:
    """Report fields read by MapData::LoadMapData for a 1-based section number."""
    pack = parse_map_pack(data)
    if section_number < 1 or section_number > len(pack.sections):
        raise MapPackFormatError(
            f"section number {section_number} is outside 1..{len(pack.sections)}"
        )

    section = pack.sections[section_number - 1]
    payload = data[section.start:section.end]
    if len(payload) < 31:
        raise MapPackFormatError(
            f"section {section_number} is too short for the native 31-byte prefix "
            f"(size {len(payload)})"
        )

    return NativeMapRecordFields(
        section_number=section_number,
        section_start=section.start,
        section_end=section.end,
        section_size=section.size,
        tag_byte=payload[0],
        tag_is_ascii_one=(payload[0] == ord("1")),
        byte_15=payload[15],
        state_data_bytes_25_to_28=tuple(payload[25:29]),
        byte_29=payload[29],
        byte_30=payload[30],
        first_64_bytes_hex=payload[:64].hex(),
        bytes_31_to_0x588_length=max(0, min(len(payload), 0x589) - 31),
    )


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Inspect native-confirmed fields in an indexed map DAT section"
    )
    parser.add_argument("file", type=Path, help="input map/freemap DAT file")
    parser.add_argument(
        "--section", type=int, default=1,
        help="1-based section number (default: 1)"
    )
    parser.add_argument("--json", action="store_true", help="print full report as JSON")
    args = parser.parse_args(argv)

    try:
        report = inspect_map_record(args.file.read_bytes(), args.section)
    except (OSError, MapPackFormatError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2

    if args.json:
        print(json.dumps(report.to_dict(), indent=2))
    else:
        print(f"File: {args.file}")
        print(f"Section: {report.section_number}")
        print(
            f"Bounds: 0x{report.section_start:x}..0x{report.section_end:x} "
            f"({report.section_size} bytes)"
        )
        print(f"Native format tag: 0x{report.tag_byte:02x}")
        print(f"Tag check ('1'): {'PASS' if report.tag_is_ascii_one else 'FAIL'}")
        print(f"Byte 15: 0x{report.byte_15:02x}")
        print("Bytes 25..28: " + " ".join(f"{x:02x}" for x in report.state_data_bytes_25_to_28))
        print(f"Byte 29: 0x{report.byte_29:02x}")
        print(f"Byte 30: 0x{report.byte_30:02x}")
        print(
            "Native scan area bytes available from 31 through 0x588: "
            f"{report.bytes_31_to_0x588_length}"
        )
        print(f"First 64 bytes: {report.first_64_bytes_hex}")
        print("Note: field meanings beyond the confirmed native reads are not inferred.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
