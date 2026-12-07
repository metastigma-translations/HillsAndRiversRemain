#!/usr/bin/env python3
"""Trace native variable-length mode prefixes and the following BE16 cursor table.

The ARMv7 loader uses the unsigned mode byte at section offset 0x920 both as
the low-two-bit selector and as the number of length-prefixed entries to skip.
After that prefix it reads 32 groups of eight signed BE16 relative cursor
values. All byte ranges are checked before access.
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
    mode_offset: int
    mode_byte_signed: int
    mode_byte_unsigned: int
    mode_selector: int
    prefix_entry_count: int
    prefix_group_sizes: tuple[int, ...]
    prefix_entries: tuple[PrefixEntry, ...]
    table_start_offset: int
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
            "mode_byte_unsigned": self.mode_byte_unsigned,
            "mode_selector": self.mode_selector,
            "prefix_entry_count": self.prefix_entry_count,
            "prefix_group_sizes": list(self.prefix_group_sizes),
            "prefix_entries": [asdict(item) for item in self.prefix_entries],
            "table_start_offset": self.table_start_offset,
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


def _native_prefix_group_sizes(mode_selector: int, entry_count: int) -> tuple[int, ...]:
    """The native code handles selector entries individually, then batches of four."""
    groups: list[int] = []
    first_group = mode_selector
    if first_group:
        groups.append(first_group)
    remaining = entry_count - first_group
    while remaining > 0:
        size = min(4, remaining)
        groups.append(size)
        remaining -= size
    return tuple(groups)


def trace_map_event_directory(data: bytes, section_number: int = 1) -> MapEventDirectory:
    """Trace the native mode prefix and 32×8 signed-BE16 cursor reads."""
    pack = parse_map_pack(data)
    if section_number < 1 or section_number > len(pack.sections):
        raise MapEventDirectoryError(
            f"section number {section_number} is outside 1..{len(pack.sections)}"
        )

    section = pack.sections[section_number - 1]
    payload = data[section.start:section.end]
    if len(payload) <= MODE_OFFSET:
        raise MapEventDirectoryError(
            f"section {section_number} is too short for mode byte at 0x{MODE_OFFSET:x}"
        )

    mode_byte_unsigned = payload[MODE_OFFSET]
    mode_byte_signed = _s8(mode_byte_unsigned)
    mode_selector = mode_byte_unsigned & 0x03
    prefix_entry_count = mode_byte_unsigned
    prefix_group_sizes = _native_prefix_group_sizes(mode_selector, prefix_entry_count)

    # LoadMapData starts the prefix walk at 0x920. Each entry is u8 length
    # followed by exactly length payload bytes. The first length byte is also
    # the mode byte, which is why the raw mode byte is the entry count.
    prefix_cursor = MODE_OFFSET
    prefix_entries: list[PrefixEntry] = []
    entry_index = 0
    for group_index, group_size in enumerate(prefix_group_sizes):
        for _ in range(group_size):
            if prefix_cursor < 0 or prefix_cursor >= len(payload):
                raise MapEventDirectoryError(
                    f"mode selector {mode_selector} prefix entry {entry_index} "
                    f"starts at 0x{prefix_cursor:x}, beyond section size 0x{len(payload):x}"
                )
            length = payload[prefix_cursor]
            next_offset = prefix_cursor + 1 + length
            if next_offset > len(payload):
                raise MapEventDirectoryError(
                    f"mode selector {mode_selector} prefix entry {entry_index} "
                    f"at 0x{prefix_cursor:x} has length {length}, ending at "
                    f"0x{next_offset:x} beyond section size 0x{len(payload):x}"
                )
            prefix_entries.append(
                PrefixEntry(
                    index=entry_index,
                    group=group_index,
                    offset=prefix_cursor,
                    length=length,
                    next_offset=next_offset,
                )
            )
            prefix_cursor = next_offset
            entry_index += 1

    table_start_offset = prefix_cursor
    if table_start_offset < 0 or table_start_offset + MODE_WORD_SIZE > len(payload):
        raise MapEventDirectoryError(
            f"mode selector {mode_selector} skipped {prefix_entry_count} prefix entries; "
            f"BE16 cursor table starts at 0x{table_start_offset:x}, outside "
            f"section size 0x{len(payload):x}"
        )

    control_word = _s16be(payload, table_start_offset)
    cursor = table_start_offset
    initial_cursor: int | None = None
    fields: list[CursorField] = []

    for group in range(CURSOR_GROUP_COUNT):
        for field_in_group in range(CURSOR_READS_PER_GROUP):
            # The first BE16 read is the control word at table_start_offset.
            # The remaining 255 reads use the current relative cursor + 2.
            read_offset = (
                table_start_offset
                if group == 0 and field_in_group == 0
                else cursor + MODE_WORD_SIZE
            )
            if read_offset < 0 or read_offset + MODE_WORD_SIZE > len(payload):
                field_index = group * CURSOR_READS_PER_GROUP + field_in_group
                raise MapEventDirectoryError(
                    f"mode selector {mode_selector} (raw byte 0x{mode_byte_unsigned:02x}), "
                    f"after {prefix_entry_count} prefix entries table at "
                    f"0x{table_start_offset:x}: cursor leaves section before BE16 "
                    f"read {field_index + 1}/256 at {read_offset:#x}; "
                    f"section size 0x{len(payload):x}, cursor was {cursor:#x}"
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
            f"mode selector {mode_selector} cursor walk completed 256 reads but "
            f"event offset 0x{event_offset:x} is outside section size 0x{len(payload):x}"
        )

    event_count = payload[event_offset]
    return MapEventDirectory(
        section_number=section_number,
        section_start=section.start,
        section_end=section.end,
        section_size=section.size,
        mode_offset=MODE_OFFSET,
        mode_byte_signed=mode_byte_signed,
        mode_byte_unsigned=mode_byte_unsigned,
        mode_selector=mode_selector,
        prefix_entry_count=prefix_entry_count,
        prefix_group_sizes=prefix_group_sizes,
        prefix_entries=tuple(prefix_entries),
        table_start_offset=table_start_offset,
        control_word_offset=table_start_offset,
        control_word_signed=control_word,
        initial_cursor=initial_cursor,
        cursor_after_256_fields=cursor,
        event_offset=event_offset,
        event_count_byte=event_count,
        fields=tuple(fields),
    )


def trace_mode0_event_directory(data: bytes, section_number: int = 1) -> MapEventDirectory:
    """Backward-compatible name for the historical mode-0 tracer entry point."""
    return trace_map_event_directory(data, section_number)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Trace native map-data prefixes and the 256-entry event cursor table"
    )
    parser.add_argument("file", type=Path, help="input map/freemap DAT file")
    parser.add_argument("--section", type=int, default=1, help="1-based section number")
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
            f"Mode byte: {report.mode_byte_signed} signed / "
            f"0x{report.mode_byte_unsigned:02x} unsigned "
            f"(selector {report.mode_selector})"
        )
        print(f"Length-prefixed entries skipped: {report.prefix_entry_count}")
        print(f"Native prefix group sizes: {list(report.prefix_group_sizes)}")
        print(f"BE16 cursor table start: 0x{report.table_start_offset:x}")
        print(f"BE16 control word: {report.control_word_signed}")
        print(f"Initial cursor: 0x{report.initial_cursor:x}")
        print(f"Signed BE16 cursor reads (control included): {len(report.fields)}")
        print(f"Cursor after table: 0x{report.cursor_after_256_fields:x}")
        print(f"Script::LoadMapEvent offset: 0x{report.event_offset:x}")
        print(f"Script::LoadMapEvent event-count byte: {report.event_count_byte}")
        print("Validation: all prefix, cursor reads and final event-count byte lie inside the section")
        print("Note: prefix payloads and signed cursor values remain raw; no semantic names are inferred.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
