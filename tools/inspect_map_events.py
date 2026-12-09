#!/usr/bin/env python3
"""Read-only parser for the nested event records consumed by Script::LoadMapEvent.

The parser keeps the 30-byte event descriptors and all nested string records
as raw bytes. It does not assign names to event types or nested marker bytes.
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
    from .inspect_map_event_directory import trace_map_event_directory
except ImportError:  # Running as python tools/inspect_map_events.py ...
    from inspect_map_pack import MapPackFormatError, parse_map_pack
    from inspect_map_event_directory import trace_map_event_directory


EVENT_FIXED_SIZE = 30
EVENT_SUBCOUNT_SIZE = 2
EVENT_SUBRECORD_HEADER_SIZE = 2


class MapEventFormatError(MapPackFormatError):
    """Raised when a nested map-event record exceeds its containing section."""


@dataclass(frozen=True)
class EventSubrecord:
    marker_byte: int
    signed_length: int
    payload_hex: str
    raw_hex: str

    def to_dict(self) -> dict[str, Any]:
        return {
            "marker_byte": self.marker_byte,
            "signed_length": self.signed_length,
            "payload_hex": self.payload_hex,
            "raw_hex": self.raw_hex,
            "resulting_string_hex": bytes([self.marker_byte]).hex() + self.payload_hex,
        }


@dataclass(frozen=True)
class MapEventRecord:
    index: int
    section_offset: int
    fixed_record_hex: str
    event_type_signed: int
    nested_string_count: int
    nested_strings: tuple[EventSubrecord, ...]
    end_offset: int

    def to_dict(self) -> dict[str, Any]:
        return {
            "index": self.index,
            "section_offset": self.section_offset,
            "fixed_record_size": EVENT_FIXED_SIZE,
            "fixed_record_hex": self.fixed_record_hex,
            "event_type_signed": self.event_type_signed,
            "nested_string_count": self.nested_string_count,
            "nested_strings": [x.to_dict() for x in self.nested_strings],
            "end_offset": self.end_offset,
        }


@dataclass(frozen=True)
class MapEventPayload:
    event_count_offset: int
    event_count: int
    first_event_offset: int
    consumed_end_offset: int
    trailing_bytes: int
    trailing_data_hex: str
    events: tuple[MapEventRecord, ...]

    def to_dict(self) -> dict[str, Any]:
        return {
            "event_count_offset": self.event_count_offset,
            "event_count": self.event_count,
            "first_event_offset": self.first_event_offset,
            "consumed_end_offset": self.consumed_end_offset,
            "trailing_bytes": self.trailing_bytes,
            "trailing_data_hex": self.trailing_data_hex,
            "events": [x.to_dict() for x in self.events],
        }


def _s8(value: int) -> int:
    return value - 0x100 if value & 0x80 else value


def parse_map_event_payload(
    section: bytes,
    event_count_offset: int,
) -> MapEventPayload:
    """Parse the event-count byte, N fixed records, and each record's subrecords.

    Wire layout:
      u8 event_count
      repeated event_count times:
        30 raw descriptor bytes
        s16 BE nested_string_count
        repeated nested_string_count times:
          u8 marker
          s8 payload_length
          payload_length raw bytes

    Each nested std::string in the native loader is marker_byte + payload.
    """
    if event_count_offset < 0 or event_count_offset >= len(section):
        raise MapEventFormatError(
            f"event-count offset 0x{event_count_offset:x} is outside section "
            f"(size 0x{len(section):x})"
        )

    event_count = section[event_count_offset]
    cursor = event_count_offset + 1
    first_event_offset = cursor
    events: list[MapEventRecord] = []

    for event_index in range(event_count):
        event_start = cursor
        fixed_end = event_start + EVENT_FIXED_SIZE
        count_end = fixed_end + EVENT_SUBCOUNT_SIZE
        if count_end > len(section):
            raise MapEventFormatError(
                f"event {event_index} fixed record/count overruns section: "
                f"need 0x{count_end:x}, size 0x{len(section):x}"
            )

        fixed_record = section[event_start:fixed_end]
        nested_count = int.from_bytes(section[fixed_end:count_end], "big", signed=True)
        if nested_count < 0:
            raise MapEventFormatError(
                f"event {event_index} has negative nested-string count {nested_count}"
            )

        cursor = count_end
        nested_strings: list[EventSubrecord] = []
        for string_index in range(nested_count):
            header_end = cursor + EVENT_SUBRECORD_HEADER_SIZE
            if header_end > len(section):
                raise MapEventFormatError(
                    f"event {event_index} nested string {string_index} header "
                    f"overruns section at 0x{cursor:x}"
                )

            marker = section[cursor]
            signed_length = _s8(section[cursor + 1])
            if signed_length < 0:
                raise MapEventFormatError(
                    f"event {event_index} nested string {string_index} has "
                    f"negative signed length {signed_length} at 0x{cursor + 1:x}"
                )

            payload_start = header_end
            payload_end = payload_start + signed_length
            if payload_end > len(section):
                raise MapEventFormatError(
                    f"event {event_index} nested string {string_index} payload "
                    f"ends at 0x{payload_end:x}, beyond section size 0x{len(section):x}"
                )

            payload = section[payload_start:payload_end]
            raw = section[cursor:payload_end]
            nested_strings.append(
                EventSubrecord(marker, signed_length, payload.hex(), raw.hex())
            )
            cursor = payload_end

        events.append(
            MapEventRecord(
                index=event_index,
                section_offset=event_start,
                fixed_record_hex=fixed_record.hex(),
                event_type_signed=_s8(fixed_record[1]),
                nested_string_count=nested_count,
                nested_strings=tuple(nested_strings),
                end_offset=cursor,
            )
        )

    return MapEventPayload(
        event_count_offset=event_count_offset,
        event_count=event_count,
        first_event_offset=first_event_offset,
        consumed_end_offset=cursor,
        trailing_bytes=len(section) - cursor,
        trailing_data_hex=section[cursor:].hex(),
        events=tuple(events),
    )


def inspect_map_events(data: bytes, section_number: int) -> tuple[dict[str, Any], MapEventPayload]:
    """Run the native mode-prefix/cursor tracer, then parse any nonzero event payload."""
    pack = parse_map_pack(data)
    if section_number < 1 or section_number > len(pack.sections):
        raise MapEventFormatError(
            f"section number {section_number} is outside 1..{len(pack.sections)}"
        )

    section_info = pack.sections[section_number - 1]
    section = data[section_info.start:section_info.end]
    cursor_report = trace_map_event_directory(data, section_number)
    event_payload = parse_map_event_payload(section, cursor_report.event_offset)
    cursor_meta = {
        "section_number": section_number,
        "section_start": section_info.start,
        "section_end": section_info.end,
        "section_size": section_info.size,
        "control_byte_signed": cursor_report.control_byte_signed,
        "control_byte_unsigned": cursor_report.control_byte_unsigned,
        "mode_selector": cursor_report.mode_selector,
        "prefix_byte_count": cursor_report.prefix_byte_count,
        "prefix_group_sizes": list(cursor_report.prefix_group_sizes),
        "prefix_entries": [asdict(item) for item in cursor_report.prefix_entries],
        "table_start_offset": cursor_report.table_start_offset,
        "first_table_value_signed": cursor_report.first_table_value_signed,
        "initial_cursor": cursor_report.initial_cursor,
        "event_count_offset": cursor_report.event_offset,
    }
    return cursor_meta, event_payload


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Inspect nested map-event records after the native mode-prefix/cursor path"
    )
    parser.add_argument("file", type=Path, help="input map/freemap DAT file")
    parser.add_argument("--section", type=int, required=True, help="1-based DAT section number")
    parser.add_argument("--json", action="store_true", help="print every fixed/nested record as JSON")
    args = parser.parse_args(argv)

    try:
        meta, payload = inspect_map_events(args.file.read_bytes(), args.section)
    except (OSError, MapPackFormatError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2

    if args.json:
        print(json.dumps({"section": meta, "event_payload": payload.to_dict()}, indent=2))
    else:
        print(f"File: {args.file}")
        print(f"Section: {meta['section_number']} ({meta['section_size']} bytes)")
        print(
            f"Control byte: {meta['control_byte_unsigned']} "
            f"(mode {meta['mode_selector']}, prefix bytes {meta['prefix_byte_count']})"
        )
        print(f"Prefix groups: {meta['prefix_group_sizes']}")
        print(f"BE16 table start / first value: 0x{meta['table_start_offset']:x} / {meta['first_table_value_signed']}")
        print(f"Event-count offset: 0x{payload.event_count_offset:x}")
        print(f"Event count: {payload.event_count}")
        print(f"Fixed event descriptors: {EVENT_FIXED_SIZE} bytes each")
        print("Nested record layout: marker u8, signed length s8, then length bytes")
        for event in payload.events:
            print(
                f"  event {event.index}: offset 0x{event.section_offset:x}, "
                f"type {event.event_type_signed}, nested strings {event.nested_string_count}, "
                f"end 0x{event.end_offset:x}"
            )
        print(f"Consumed end: 0x{payload.consumed_end_offset:x}")
        print(f"Trailing bytes: {payload.trailing_bytes}")
        if payload.trailing_bytes:
            print("Opaque trailing data (first 64 bytes): " + payload.trailing_data_hex[:128])
        print("Validation: all event descriptors and nested records fit within the section")
        print("Note: event types and nested marker bytes remain numeric/opaque.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
