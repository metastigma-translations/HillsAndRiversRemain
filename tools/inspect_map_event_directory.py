#!/usr/bin/env python3
"""Trace the mode-0 16-bit cursor table before Script::LoadMapEvent.

This tool mirrors only the ARMv7 cursor arithmetic. It does not interpret the
256 values as strings, event IDs, or a semantic table. Invalid cursor movement
is reported immediately instead of reading outside the section.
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
except ImportError:  # Running as python tools/inspect_map_event_directory.py ...
    from inspect_map_pack import MapPackFormatError, parse_map_pack


MODE_OFFSET = 0x920
MODE_WORD_SIZE = 2
MODE0_GROUPS = 32
MODE0_FIELDS_PER_GROUP = 8
MODE0_FIELD_COUNT = MODE0_GROUPS * MODE0_FIELDS_PER_GROUP


class MapEventDirectoryError(MapPackFormatError):
    """Raised when the native mode-0 cursor walk cannot stay inside the section."""


@dataclass(frozen=True)
class CursorField:
    group: int
    field_in_group: int
    read_offset: int
    signed_delta: int
    next_cursor: int


@dataclass(frozen=True)
class MapEventDirectory:
    section_number: int
    section_start: int
    section_end: int
    section_size: int
    mode_offset: int
    mode_byte_signed: int
    mode_selector: int
    control_word_offset: int
    control_word_signed: int
    initial_cursor: int
    cursor_after_256_fields: int
    event_offset: int
    event_count_byte: int
    fields: tuple[CursorField, ...]

    def to_dict(self) -> dict[str, Any]:
        return {
            "section_number": self.section_number,
            "section_start": self.section_start,
            "section_end": self.section_end,
            "section_size": self.section_size,
            "mode_offset": self.mode_offset,
            "mode_byte_signed": self.mode_byte_signed,
            "mode_selector": self.mode_selector,
            "control_word_offset": self.control_word_offset,
            "control_word_signed": self.control_word_signed,
            "initial_cursor": self.initial_cursor,
            "cursor_after_256_fields": self.cursor_after_256_fields,
            "event_offset": self.event_offset,
            "event_count_byte": self.event_count_byte,
            "field_count": len(self.fields),
            "fields": [asdict(item) for item in self.fields],
        }


def _s8(value: int) -> int:
    return value - 0x100 if value & 0x80 else value


def _s16be(data: bytes, offset: int) -> int:
    return int.from_bytes(data[offset:offset + 2], "big", signed=True)


def trace_mode0_event_directory(data: bytes, section_number: int = 1) -> MapEventDirectory:
    """Trace 32 groups of eight reads, including the initial mode/control word."""
    pack = parse_map_pack(data)
    if section_number < 1 or section_number > len(pack.sections):
        raise MapEventDirectoryError(
            f"section number {section_number} is outside 1..{len(pack.sections)}"
        )

    section = pack.sections[section_number - 1]
    payload = data[section.start:section.end]
    if len(payload) < MODE_OFFSET + MODE_WORD_SIZE:
        raise MapEventDirectoryError(
            f"section {section_number} is too short for mode word at 0x{MODE_OFFSET:x}"
        )

    mode_byte_signed = _s8(payload[MODE_OFFSET])
    mode_selector = mode_byte_signed & 0x03
    if mode_selector != 0:
        raise MapEventDirectoryError(
            f"section {section_number} uses mode selector {mode_selector}; "
            "only the mode-0 path is implemented"
        )

    control_word = _s16be(payload, MODE_OFFSET)
    cursor = MODE_OFFSET
    initial_cursor: int | None = None
    fields: list[CursorField] = []

    for group in range(MODE0_GROUPS):
        for field_in_group in range(MODE0_FIELDS_PER_GROUP):
            # The first read is the signed control word at 0x920 itself.
            # Every subsequent read is relative to cursor + 2. The native
            # 32x8 counter includes that first control-word read, so there
            # are 255 later relative adjustments, not 256.
            read_offset = (
                MODE_OFFSET
                if group == 0 and field_in_group == 0
                else cursor + MODE_WORD_SIZE
            )
            if read_offset < 0 or read_offset + MODE_WORD_SIZE > len(payload):
                raise MapEventDirectoryError(
                    f"mode-0 cursor leaves section before field "
                    f"{group * MODE0_FIELDS_PER_GROUP + field_in_group}: "
                    f"read at {read_offset:#x}, section size 0x{len(payload):x}, "
                    f"cursor was {cursor:#x}"
                )

            delta = _s16be(payload, read_offset)
            next_cursor = read_offset + delta
            fields.append(
                CursorField(group, field_in_group, read_offset, delta, next_cursor)
            )
            cursor = next_cursor
            if group == 0 and field_in_group == 0:
                initial_cursor = cursor

    assert initial_cursor is not None

    event_offset = cursor + MODE_WORD_SIZE
    if event_offset < 0 or event_offset >= len(payload):
        raise MapEventDirectoryError(
            f"mode-0 cursor walk finished outside section: event offset "
            f"0x{event_offset:x}, section size 0x{len(payload):x}"
        )

    # Script::LoadMapEvent reads this byte as its event count.
    event_count = payload[event_offset]
    return MapEventDirectory(
        section_number=section_number,
        section_start=section.start,
        section_end=section.end,
        section_size=section.size,
        mode_offset=MODE_OFFSET,
        mode_byte_signed=mode_byte_signed,
        mode_selector=mode_selector,
        control_word_offset=MODE_OFFSET,
        control_word_signed=control_word,
        initial_cursor=initial_cursor,
        cursor_after_256_fields=cursor,
        event_offset=event_offset,
        event_count_byte=event_count,
        fields=tuple(fields),
    )


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Trace the mode-0 map-event cursor table in an indexed DAT section"
    )
    parser.add_argument("file", type=Path, help="input map/freemap DAT file")
    parser.add_argument("--section", type=int, default=1, help="1-based section number")
    parser.add_argument("--json", action="store_true", help="print all 256 BE16 reads as JSON")
    args = parser.parse_args(argv)

    try:
        report = trace_mode0_event_directory(args.file.read_bytes(), args.section)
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
        print(f"Mode byte: {report.mode_byte_signed} (selector {report.mode_selector})")
        print(f"Mode-0 control word: {report.control_word_signed}")
        print(f"Initial cursor: 0x{report.initial_cursor:x}")
        print(f"Signed BE16 cursor reads (control included): {len(report.fields)}")
        print(f"Cursor after table: 0x{report.cursor_after_256_fields:x}")
        print(f"Script::LoadMapEvent offset: 0x{report.event_offset:x}")
        print(f"Script::LoadMapEvent event-count byte: {report.event_count_byte}")
        print("Validation: all cursor reads and final event-count byte lie inside the section")
        print("Note: the 256 signed BE16 reads are kept numeric; their semantic field names are unresolved.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
