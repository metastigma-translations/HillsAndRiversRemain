#!/usr/bin/env python3
"""Inspect native-confirmed fields in one indexed map DAT record.

The optional native scan is reported as a conditional branch result: the
original LoadMapData routine only enters it when a MapData instance flag is set.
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
except ImportError:  # Running as python tools/inspect_map_record.py ...
    from inspect_map_pack import MapPackFormatError, parse_map_pack


NATIVE_SCAN_START = 31
NATIVE_SCAN_END = 0x589
NATIVE_SCAN_ROWS = 33
NATIVE_ROW_STRIDE = 42
NATIVE_SLOT_DELTAS = (0, 14)


@dataclass(frozen=True)
class NativeScanSlot:
    row: int
    slot_in_row: int
    native_index: int
    section_offset: int
    value_byte: int
    marker_byte: int
    marker_signed: int
    passes_primary_filter: bool
    added_to_nonzero_index_list: bool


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
    native_scan_area_complete: bool
    native_scan_is_conditional: bool
    native_scan_slots: tuple[NativeScanSlot, ...]
    primary_scan_indices: tuple[int, ...]
    nonzero_scan_indices: tuple[int, ...]

    def to_dict(self) -> dict[str, Any]:
        return {
            "section_number": self.section_number,
            "section_start": self.section_start,
            "section_end": self.section_end,
            "section_size": self.section_size,
            "tag_byte": self.tag_byte,
            "tag_is_ascii_one": self.tag_is_ascii_one,
            "byte_15": self.byte_15,
            "state_data_bytes_25_to_28": list(self.state_data_bytes_25_to_28),
            "byte_29": self.byte_29,
            "byte_30": self.byte_30,
            "first_64_bytes_hex": self.first_64_bytes_hex,
            "bytes_31_to_0x588_length": self.bytes_31_to_0x588_length,
            "native_scan_area_complete": self.native_scan_area_complete,
            "native_scan_is_conditional": self.native_scan_is_conditional,
            "native_scan_slots": [asdict(x) for x in self.native_scan_slots],
            "primary_scan_indices": list(self.primary_scan_indices),
            "nonzero_scan_indices": list(self.nonzero_scan_indices),
        }


def _signed_byte(value: int) -> int:
    return value - 0x100 if value & 0x80 else value


def _inspect_conditional_native_scan(payload: bytes) -> tuple[NativeScanSlot, ...]:
    """Mirror only the slot-selection predicates seen in LoadMapData.

    This does not claim that the instance's optional scan flag was enabled.
    """
    if len(payload) < NATIVE_SCAN_END:
        return ()

    entries = []
    for row in range(NATIVE_SCAN_ROWS):
        row_start = NATIVE_SCAN_START + row * NATIVE_ROW_STRIDE
        for slot_in_row, delta in enumerate(NATIVE_SLOT_DELTAS):
            offset = row_start + delta
            value_byte = payload[offset]
            marker_byte = payload[offset + 1]
            marker_signed = _signed_byte(marker_byte)
            passes = (
                marker_signed == -1
                and value_byte not in (0xFF, 0x03)
            )
            native_index = row * 3 + slot_in_row
            entries.append(
                NativeScanSlot(
                    row=row,
                    slot_in_row=slot_in_row,
                    native_index=native_index,
                    section_offset=offset,
                    value_byte=value_byte,
                    marker_byte=marker_byte,
                    marker_signed=marker_signed,
                    passes_primary_filter=passes,
                    added_to_nonzero_index_list=(passes and value_byte != 0),
                )
            )
    return tuple(entries)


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

    scan_area_complete = len(payload) >= NATIVE_SCAN_END
    scan_slots = _inspect_conditional_native_scan(payload)
    primary_indices = tuple(
        slot.native_index for slot in scan_slots if slot.passes_primary_filter
    )
    nonzero_indices = tuple(
        slot.native_index for slot in scan_slots if slot.added_to_nonzero_index_list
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
        bytes_31_to_0x588_length=max(0, min(len(payload), NATIVE_SCAN_END) - 31),
        native_scan_area_complete=scan_area_complete,
        native_scan_is_conditional=True,
        native_scan_slots=scan_slots,
        primary_scan_indices=primary_indices,
        nonzero_scan_indices=nonzero_indices,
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
        if report.native_scan_area_complete:
            print("Conditional native scan: 33 rows, two 14-byte slot starts per row")
            print(f"Primary candidate indices: {list(report.primary_scan_indices)}")
            print(f"Nonzero candidate indices: {list(report.nonzero_scan_indices)}")
            print("Note: candidate lists apply only if MapData +0x10 enables this branch.")
        else:
            print("Conditional native scan: incomplete section payload")
        print(f"First 64 bytes: {report.first_64_bytes_hex}")
        print("Note: meanings of selected indices and bytes remain unresolved.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
