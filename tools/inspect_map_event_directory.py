#!/usr/bin/env python3
"""Trace the native post-span control byte and terminating prefix forms.

The signed control byte is located immediately after the two skipped spans.
Its low two bits select the parser branch. Modes 0–2 and mode 3 with a raw
control value of exactly three are mirrored, followed by 256 chained
signed-BE16 cursor reads. Mode 3 with a larger control value is a native
non-advancing loop and is rejected explicitly."""
branch-specific cursor logic is separately verified.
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
except ImportError:
    from inspect_map_pack import MapPackFormatError, parse_map_pack


BASE_DATA_END = 31 + 100 * 14
TRAILING_SPAN_START = BASE_DATA_END + 4
CURSOR_GROUP_COUNT = 32
CURSOR_READS_PER_GROUP = 8
CURSOR_READ_COUNT = CURSOR_GROUP_COUNT * CURSOR_READS_PER_GROUP


class MapEventDirectoryError(MapPackFormatError):
    """Raised when a native prefix or cursor read leaves its containing section."""


@dataclass(frozen=True)
class PrefixEntry:
    index: int
    group: int
    offset: int
    length: int
    next_offset: int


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
    control_byte_offset: int
    control_byte_signed: int
    control_byte_unsigned: int
    mode_selector: int
    prefix_byte_count: int
    prefix_group_sizes: tuple[int, ...]
    prefix_entries: tuple[PrefixEntry, ...]
    table_start_offset: int
    first_table_value_offset: int
    first_table_value_signed: int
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
            "control_byte_offset": self.control_byte_offset,
            "control_byte_signed": self.control_byte_signed,
            "control_byte_unsigned": self.control_byte_unsigned,
            "mode_selector": self.mode_selector,
            "prefix_byte_count": self.prefix_byte_count,
            "prefix_group_sizes": list(self.prefix_group_sizes),
            "prefix_entries": [asdict(item) for item in self.prefix_entries],
            "table_start_offset": self.table_start_offset,
            "first_table_value_offset": self.first_table_value_offset,
            "first_table_value_signed": self.first_table_value_signed,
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


def trace_map_event_directory(data: bytes, section_number: int = 1) -> MapEventDirectory:
    """Trace terminating native prefix forms and 32×8 signed-BE16 cursor reads."""
    pack = parse_map_pack(data)
    if section_number < 1 or section_number > len(pack.sections):
        raise MapEventDirectoryError(
            f"section number {section_number} is outside 1..{len(pack.sections)}"
        )

    section_info = pack.sections[section_number - 1]
    payload = data[section_info.start:section_info.end]
    if len(payload) < TRAILING_SPAN_START:
        raise MapEventDirectoryError(
            f"section {section_number} is too short for trailing-span factors"
        )

    factor0 = payload[BASE_DATA_END]
    factor1 = payload[BASE_DATA_END + 1]
    data_end = TRAILING_SPAN_START + 4 * factor0 * factor1
    control_offset = data_end
    if control_offset < 0 or control_offset >= len(payload):
        raise MapEventDirectoryError(
            f"section {section_number} has no post-span control byte at 0x{control_offset:x}"
        )

    control_unsigned = payload[control_offset]
    control_signed = _s8(control_unsigned)
    selector = control_unsigned & 0x03
    prefix_byte_count = control_unsigned
    payload_cursor = control_offset + 1

    if selector == 3 and prefix_byte_count > 3:
        raise MapEventDirectoryError(
            f"section {section_number} uses mode 3 with control byte "
            f"0x{control_unsigned:02x}; native prefix loop resets its counter "
            "to three on every iteration and therefore never reaches this bound"
        )

    # Native prefix group width: selector 0 -> 4 entries; selectors 1, 2,
    # and 3 -> 1, 2, and 3 entries respectively. Supplied counts are divisible.
    group_width = 4 if selector == 0 else selector
    if prefix_byte_count % group_width:
        raise MapEventDirectoryError(
            f"mode-{selector} control byte {prefix_byte_count} is not divisible "
            f"by native group width {group_width}"
        )
    prefix_group_sizes = (group_width,) * (prefix_byte_count // group_width)
    prefix_entries: list[PrefixEntry] = []
    entry_index = 0
    for group_index, group_size in enumerate(prefix_group_sizes):
        for _ in range(group_size):
            if payload_cursor < 0 or payload_cursor >= len(payload):
                raise MapEventDirectoryError(
                    f"mode prefix entry {entry_index} starts at 0x{payload_cursor:x}, "
                    f"beyond section size 0x{len(payload):x}"
                )
            length = payload[payload_cursor]
            next_offset = payload_cursor + 1 + length
            if next_offset > len(payload):
                raise MapEventDirectoryError(
                    f"mode prefix entry {entry_index} at 0x{payload_cursor:x} "
                    f"has length {length}, ending at 0x{next_offset:x} "
                    f"beyond section size 0x{len(payload):x}"
                )
            prefix_entries.append(
                PrefixEntry(entry_index, group_index, payload_cursor, length, next_offset)
            )
            payload_cursor = next_offset
            entry_index += 1

    table_start = payload_cursor
    if table_start < 0 or table_start + 2 > len(payload):
        raise MapEventDirectoryError(
            f"native cursor table starts at 0x{table_start:x}, "
            f"outside section size 0x{len(payload):x}"
        )

    first_table_value = _s16be(payload, table_start)
    cursor = table_start
    initial_cursor: int | None = None
    fields: list[CursorField] = []

    for field_index in range(CURSOR_READ_COUNT):
        read_offset = cursor
        if read_offset < 0 or read_offset + 2 > len(payload):
            raise MapEventDirectoryError(
                f"mode {selector} after {prefix_byte_count} prefix bytes: cursor leaves section "
                f"before BE16 read {field_index + 1}/256 at {read_offset:#x}; "
                f"section size 0x{len(payload):x}, cursor was {cursor:#x}"
            )

        delta = _s16be(payload, read_offset)
        next_cursor = read_offset + delta + 2
        fields.append(
            CursorField(
                field_index // CURSOR_READS_PER_GROUP,
                field_index % CURSOR_READS_PER_GROUP,
                read_offset,
                delta,
                next_cursor,
            )
        )
        cursor = next_cursor
        if field_index == 0:
            initial_cursor = cursor

    assert initial_cursor is not None
    event_offset = cursor
    if event_offset < 0 or event_offset >= len(payload):
        raise MapEventDirectoryError(
            f"native cursor walk completed 256 reads but event offset "
            f"0x{event_offset:x} is outside section size 0x{len(payload):x}"
        )

    return MapEventDirectory(
        section_number=section_number,
        section_start=section_info.start,
        section_end=section_info.end,
        section_size=section_info.size,
        control_byte_offset=control_offset,
        control_byte_signed=control_signed,
        control_byte_unsigned=control_unsigned,
        mode_selector=selector,
        prefix_byte_count=prefix_byte_count,
        prefix_group_sizes=prefix_group_sizes,
        prefix_entries=tuple(prefix_entries),
        table_start_offset=table_start,
        first_table_value_offset=table_start,
        first_table_value_signed=first_table_value,
        initial_cursor=initial_cursor,
        cursor_after_256_fields=cursor,
        event_offset=event_offset,
        event_count_byte=payload[event_offset],
        fields=tuple(fields),
    )


def trace_mode0_event_directory(data: bytes, section_number: int = 1) -> MapEventDirectory:
    """Compatibility alias for the native cursor tracer."""
    return trace_map_event_directory(data, section_number)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Trace native map-data prefixes and the 256-entry cursor table"
    )
    parser.add_argument("file", type=Path, help="input map/freemap DAT file")
    parser.add_argument("--section", type=int, default=1, help="1-based DAT section number")
    parser.add_argument("--json", action="store_true", help="print all prefix and BE16 reads as JSON")
    args = parser.parse_args(argv)

    try:
        report = trace_map_event_directory(args.file.read_bytes(), args.section)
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
        print(
            f"Control byte: {report.control_byte_signed} signed / "
            f"0x{report.control_byte_unsigned:02x} unsigned "
            f"(mode {report.mode_selector})"
        )
        print(f"Mode-0 prefix bytes: {report.prefix_byte_count}")
        print(f"Native prefix group sizes: {list(report.prefix_group_sizes)}")
        print(f"BE16 cursor table start: 0x{report.table_start_offset:x}")
        print(f"First BE16 value: {report.first_table_value_signed}")
        print(f"Initial cursor: 0x{report.initial_cursor:x}")
        print(f"Signed BE16 cursor reads: {len(report.fields)}")
        print(f"Cursor after 256 fields / event-count offset: 0x{report.event_offset:x}")
        print(f"Script::LoadMapEvent event-count byte: {report.event_count_byte}")
        print("Validation: prefix bytes, cursor reads and event-count byte fit the section")
        print("Note: mode 3 control values above 3 are rejected because the native loop does not advance.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
