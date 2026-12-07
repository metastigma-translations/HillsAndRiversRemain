#!/usr/bin/env python3
"""Read-only inspector for indexed Hills and Rivers Remain DAT containers."""
from __future__ import annotations

import argparse
import json
import struct
import sys
from dataclasses import asdict, dataclass
from pathlib import Path
from typing import Any

PREFIX = struct.Struct(">HHI")
U32_BE = struct.Struct(">I")


class MapPackFormatError(ValueError):
    """Raised when an indexed DAT container header or offset table is invalid."""


@dataclass(frozen=True)
class MapPackSection:
    index: int
    start: int
    end: int
    size: int


@dataclass(frozen=True)
class MapPackFile:
    version: int
    section_count: int
    header_size: int
    end_offsets: tuple[int, ...]
    sections: tuple[MapPackSection, ...]
    file_size: int

    def to_dict(self) -> dict[str, Any]:
        return {
            "version": self.version,
            "section_count": self.section_count,
            "header_size": self.header_size,
            "end_offsets": list(self.end_offsets),
            "sections": [asdict(x) for x in self.sections],
            "file_size": self.file_size,
        }


def parse_map_pack(data: bytes) -> MapPackFile:
    if len(data) < PREFIX.size:
        raise MapPackFormatError("file is shorter than the 8-byte prefix")

    version, section_count, header_size = PREFIX.unpack_from(data, 0)
    expected_header_size = PREFIX.size + section_count * U32_BE.size
    if section_count == 0:
        raise MapPackFormatError("section_count must be nonzero")
    if header_size != expected_header_size:
        raise MapPackFormatError(
            f"header_size is 0x{header_size:x}, expected 0x{expected_header_size:x} "
            f"for {section_count} end offsets"
        )
    if header_size > len(data):
        raise MapPackFormatError("header extends beyond end of file")

    end_offsets = tuple(
        U32_BE.unpack_from(data, PREFIX.size + index * U32_BE.size)[0]
        for index in range(section_count)
    )

    previous = header_size
    sections = []
    for index, end in enumerate(end_offsets):
        if end <= previous:
            raise MapPackFormatError(
                f"section {index} has non-increasing boundary 0x{end:x} "
                f"after 0x{previous:x}"
            )
        if end > len(data):
            raise MapPackFormatError(
                f"section {index} ends at 0x{end:x}, beyond file size 0x{len(data):x}"
            )
        sections.append(MapPackSection(index, previous, end, end - previous))
        previous = end

    if end_offsets[-1] != len(data):
        raise MapPackFormatError(
            f"last section ends at 0x{end_offsets[-1]:x}, file size is 0x{len(data):x}"
        )

    return MapPackFile(
        version, section_count, header_size, end_offsets, tuple(sections), len(data)
    )


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Inspect an indexed map DAT container")
    parser.add_argument("file", type=Path, help="input map/freemap DAT file")
    parser.add_argument("--json", action="store_true", help="print parsed structure as JSON")
    args = parser.parse_args(argv)

    try:
        parsed = parse_map_pack(args.file.read_bytes())
    except (OSError, MapPackFormatError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2

    if args.json:
        print(json.dumps(parsed.to_dict(), indent=2))
    else:
        print(f"File: {args.file}")
        print(f"Size: {parsed.file_size} bytes")
        print(f"Version: {parsed.version}")
        print(f"Sections: {parsed.section_count}")
        print(f"Header size: 0x{parsed.header_size:x}")
        print("Index  Start     End       Size")
        for section in parsed.sections:
            print(
                f"{section.index:5d}  0x{section.start:06x}  "
                f"0x{section.end:06x}  0x{section.size:05x}"
            )
        print("Validation: OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
