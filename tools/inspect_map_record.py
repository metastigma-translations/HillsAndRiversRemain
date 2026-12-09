#!/usr/bin/env python3
"""Inspect native-confirmed fields in one indexed map DAT record.

The optional index scan is reported as a conditional branch result. The
subsequent 100-record BASE_DATA initialization is parsed separately.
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

BASE_DATA_START = 31
BASE_DATA_RECORD_COUNT = 100
BASE_DATA_RECORD_SIZE = 14
BASE_DATA_END = BASE_DATA_START + BASE_DATA_RECORD_COUNT * BASE_DATA_RECORD_SIZE
BASE_DATA_MEMORY_STRIDE = 0xB4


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
class NativeBaseRecord:
    index: int
    section_offset: int
    base_type_index: int
    owner_state_index: int
    neutral_soldier_count: int
    neighbor_base_index_dir_0: int
    neighbor_base_index_dir_1: int
    neighbor_base_index_dir_2: int
    neighbor_base_index_dir_3: int
    passability_rule_bits: int
    passability_rule_dir_0: int
    passability_rule_dir_1: int
    passability_rule_dir_2: int
    passability_rule_dir_3: int
    item_drop_code_0_s8: int
    item_drop_threshold_0_u8: int
    item_drop_code_1_s8: int
    item_drop_threshold_1_u8: int
    item_drop_code_2_s8: int
    item_drop_threshold_2_u8: int
    matrix_x: int
    matrix_y: int
    hit_test_origin_x: int
    hit_test_origin_y: int
    raw_hex: str

    def to_dict(self) -> dict[str, Any]:
        value = asdict(self)
        value["neighbor_base_indices"] = {
            "dir_0": self.neighbor_base_index_dir_0,
            "dir_1": self.neighbor_base_index_dir_1,
            "dir_2": self.neighbor_base_index_dir_2,
            "dir_3": self.neighbor_base_index_dir_3,
        }
        value["base_present"] = self.base_type_index != -1
        value["item_drop_options"] = [
            {"code": self.item_drop_code_0_s8, "threshold": self.item_drop_threshold_0_u8},
            {"code": self.item_drop_code_1_s8, "threshold": self.item_drop_threshold_1_u8},
            {"code": self.item_drop_code_2_s8, "threshold": self.item_drop_threshold_2_u8},
        ]
        value["hit_test_rect"] = {
            "x": self.hit_test_origin_x,
            "y": self.hit_test_origin_y,
            "width": 128,
            "height": 128,
        }
        return value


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
    base_data_area_complete: bool
    base_data_start: int
    base_data_end: int
    base_data_record_size: int
    base_data_memory_stride: int
    base_data_records: tuple[NativeBaseRecord, ...]
    tail_area_available: bool
    grid_dimension_0: int | None
    grid_dimension_1: int | None
    grid_entry_count: int | None
    grid_data_start: int | None
    grid_data_bytes: int | None
    post_grid_control_offset: int | None
    post_grid_control_byte: int | None
    post_grid_mode_selector: int | None
    post_grid_payload_offset: int | None
    post_grid_first_word_be: int | None
    section_byte_599_s8: int | None
    section_byte_59a_flag: bool | None
    mode0_cursor_status: str | None
    mode0_prefix_byte_count: int | None
    mode0_fixed_read_count: int | None
    mode0_final_cursor: int | None
    mode0_first_oob_offset: int | None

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
            "base_data_area_complete": self.base_data_area_complete,
            "base_data_start": self.base_data_start,
            "base_data_end": self.base_data_end,
            "base_data_record_size": self.base_data_record_size,
            "base_data_memory_stride": self.base_data_memory_stride,
            "base_data_records": [x.to_dict() for x in self.base_data_records],
            "base_data_summary": _summarize_base_records(self.base_data_records),
            "tail_area_available": self.tail_area_available,
            "grid_dimension_0": self.grid_dimension_0,
            "grid_dimension_1": self.grid_dimension_1,
            "grid_entry_count": self.grid_entry_count,
            "grid_data_start": self.grid_data_start,
            "grid_data_bytes": self.grid_data_bytes,
            "grid_data_layout_observed": "two consecutive spans, each 2 * grid_entry_count bytes; LoadMapData advances over them without decoding their contents",
            "post_grid_control_offset": self.post_grid_control_offset,
            "post_grid_control_byte": self.post_grid_control_byte,
            "post_grid_mode_selector": self.post_grid_mode_selector,
            "post_grid_payload_offset": self.post_grid_payload_offset,
            "post_grid_first_word_be": self.post_grid_first_word_be,
            "section_byte_599_s8": self.section_byte_599_s8,
            "section_byte_59a_flag": self.section_byte_59a_flag,
            "mode0_cursor_status": self.mode0_cursor_status,
            "mode0_prefix_byte_count": self.mode0_prefix_byte_count,
            "mode0_fixed_read_count": self.mode0_fixed_read_count,
            "mode0_final_cursor": self.mode0_final_cursor,
            "mode0_first_oob_offset": self.mode0_first_oob_offset,
            "state_data_linked_base_records": [
                asdict(x) for x in self.base_data_records
                if x.owner_state_index != -1
            ],
        }


def _summarize_base_records(records: tuple[NativeBaseRecord, ...]) -> dict[str, Any]:
    present = {record.index for record in records if record.base_type_index != -1}
    links = []
    direction_counts = {str(direction): 0 for direction in range(4)}
    passability_counts = {str(rule): 0 for rule in range(4)}
    invalid_targets = []
    for record in records:
        if record.base_type_index == -1:
            continue
        neighbors = (
            record.neighbor_base_index_dir_0,
            record.neighbor_base_index_dir_1,
            record.neighbor_base_index_dir_2,
            record.neighbor_base_index_dir_3,
        )
        rules = (
            record.passability_rule_dir_0,
            record.passability_rule_dir_1,
            record.passability_rule_dir_2,
            record.passability_rule_dir_3,
        )
        for direction, target in enumerate(neighbors):
            if target == -1:
                continue
            direction_counts[str(direction)] += 1
            links.append((record.index, direction, target))
            if target not in present:
                invalid_targets.append({"from": record.index, "direction": direction, "target": target})
        for rule in rules:
            passability_counts[str(rule)] += 1

    link_pairs = {(source, target) for source, _direction, target in links}
    nonreciprocal = [
        {"from": source, "direction": direction, "target": target}
        for source, direction, target in links
        if (target, source) not in link_pairs
    ]
    undirected_pair_count = len({tuple(sorted((source, target))) for source, target in link_pairs})
    return {
        "occupied_count": len(present),
        "neighbor_link_count": len(links),
        "neighbor_link_counts_by_direction": direction_counts,
        "distinct_undirected_neighbor_pairs": undirected_pair_count,
        "invalid_neighbor_targets": invalid_targets,
        "nonreciprocal_neighbor_links": nonreciprocal,
        "passability_rule_counts": passability_counts,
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


def _inspect_base_data(payload: bytes) -> tuple[NativeBaseRecord, ...]:
    """Parse the 100 sequential 14-byte records used to initialize BASE_DATA."""
    if len(payload) < BASE_DATA_END:
        return ()

    records = []
    for index in range(BASE_DATA_RECORD_COUNT):
        offset = BASE_DATA_START + index * BASE_DATA_RECORD_SIZE
        raw = payload[offset:offset + BASE_DATA_RECORD_SIZE]
        values = list(raw)

        matrix_x = index % 10
        matrix_y = index // 10
        records.append(
            NativeBaseRecord(
                index=index,
                section_offset=offset,
                base_type_index=_signed_byte(values[0]),
                owner_state_index=_signed_byte(values[1]),
                neutral_soldier_count=values[2],
                neighbor_base_index_dir_0=_signed_byte(values[3]),
                neighbor_base_index_dir_1=_signed_byte(values[4]),
                neighbor_base_index_dir_2=_signed_byte(values[5]),
                neighbor_base_index_dir_3=_signed_byte(values[6]),
                passability_rule_bits=values[7],
                passability_rule_dir_0=(values[7] >> 6) & 0x03,
                passability_rule_dir_1=(values[7] >> 4) & 0x03,
                passability_rule_dir_2=(values[7] >> 2) & 0x03,
                passability_rule_dir_3=values[7] & 0x03,
                item_drop_code_0_s8=_signed_byte(values[8]),
                item_drop_threshold_0_u8=values[9],
                item_drop_code_1_s8=_signed_byte(values[10]),
                item_drop_threshold_1_u8=values[11],
                item_drop_code_2_s8=_signed_byte(values[12]),
                item_drop_threshold_2_u8=values[13],
                matrix_x=matrix_x,
                matrix_y=matrix_y,
                hit_test_origin_x=160 * matrix_x + 240,
                hit_test_origin_y=144 * matrix_y + 160,
                raw_hex=raw.hex(),
            )
        )
    return tuple(records)


def _inspect_mode0_cursor(
    payload: bytes,
    control_offset: int | None,
    control_byte: int | None,
) -> tuple[str | None, int | None, int | None, int | None, int | None]:
    """Mirror the mode-0 prefix and 256 chained signed-BE16 reads.

    The control byte is at the end of the two skipped spans. Its low two bits
    select the parser mode; in mode 0, the full unsigned byte is a count of
    prefix bytes, consumed in groups of four variable-length entries.
    """
    if control_offset is None or control_byte is None or (control_byte & 0x03) != 0:
        return None, None, None, None, None

    cursor = control_offset + 1
    prefix_count = control_byte & 0xFF
    for _ in range(prefix_count):
        if cursor < 0 or cursor >= len(payload):
            return "prefix-out-of-bounds", prefix_count, 0, None, cursor
        cursor += payload[cursor] + 1

    fixed_reads = 0
    for _ in range(256):
        if cursor < 0 or cursor + 2 > len(payload):
            return "fixed-table-out-of-bounds", prefix_count, fixed_reads, None, cursor
        value = int.from_bytes(payload[cursor:cursor + 2], "big", signed=True)
        cursor += value + 2
        fixed_reads += 1

    return "complete", prefix_count, fixed_reads, cursor, None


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
    base_records = _inspect_base_data(payload)

    tail_area_available = len(payload) > 0x59A
    grid_dimension_0 = payload[0x597] if len(payload) > 0x597 else None
    grid_dimension_1 = payload[0x598] if len(payload) > 0x598 else None
    grid_entry_count = (
        grid_dimension_0 * grid_dimension_1
        if grid_dimension_0 is not None and grid_dimension_1 is not None
        else None
    )
    grid_data_start = 0x59B if grid_entry_count is not None else None
    grid_data_bytes = 4 * grid_entry_count if grid_entry_count is not None else None
    post_grid_control_offset = (
        grid_data_start + grid_data_bytes
        if grid_data_start is not None and grid_data_bytes is not None
        else None
    )
    post_grid_payload_offset = (
        post_grid_control_offset + 1
        if post_grid_control_offset is not None
        else None
    )
    post_grid_control_byte = (
        payload[post_grid_control_offset]
        if post_grid_control_offset is not None and post_grid_control_offset < len(payload)
        else None
    )
    post_grid_mode_selector = (
        post_grid_control_byte & 0x03 if post_grid_control_byte is not None else None
    )
    post_grid_first_word_be = (
        int.from_bytes(payload[post_grid_payload_offset:post_grid_payload_offset + 2], "big")
        if post_grid_payload_offset is not None and post_grid_payload_offset + 2 <= len(payload)
        else None
    )
    section_byte_599_s8 = _signed_byte(payload[0x599]) if len(payload) > 0x599 else None
    section_byte_59a_flag = bool(payload[0x59A]) if len(payload) > 0x59A else None
    (
        mode0_cursor_status,
        mode0_prefix_byte_count,
        mode0_fixed_read_count,
        mode0_final_cursor,
        mode0_first_oob_offset,
    ) = _inspect_mode0_cursor(payload, post_grid_control_offset, post_grid_control_byte)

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
        base_data_area_complete=(len(payload) >= BASE_DATA_END),
        base_data_start=BASE_DATA_START,
        base_data_end=BASE_DATA_END,
        base_data_record_size=BASE_DATA_RECORD_SIZE,
        base_data_memory_stride=BASE_DATA_MEMORY_STRIDE,
        base_data_records=base_records,
        tail_area_available=tail_area_available,
        grid_dimension_0=grid_dimension_0,
        grid_dimension_1=grid_dimension_1,
        grid_entry_count=grid_entry_count,
        grid_data_start=grid_data_start,
        grid_data_bytes=grid_data_bytes,
        post_grid_control_offset=post_grid_control_offset,
        post_grid_control_byte=post_grid_control_byte,
        post_grid_mode_selector=post_grid_mode_selector,
        post_grid_payload_offset=post_grid_payload_offset,
        post_grid_first_word_be=post_grid_first_word_be,
        section_byte_599_s8=section_byte_599_s8,
        section_byte_59a_flag=section_byte_59a_flag,
        mode0_cursor_status=mode0_cursor_status,
        mode0_prefix_byte_count=mode0_prefix_byte_count,
        mode0_fixed_read_count=mode0_fixed_read_count,
        mode0_final_cursor=mode0_final_cursor,
        mode0_first_oob_offset=mode0_first_oob_offset,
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
        if report.base_data_area_complete:
            linked = [
                record for record in report.base_data_records
                if record.owner_state_index != -1
            ]
            present = [record for record in report.base_data_records if record.base_type_index != -1]
            print("BASE_DATA records: 100 × 14 bytes from section offset 31")
            print(f"Occupied base records: {len(present)}")
            print(f"Records linked to one of four STATE_DATA entries: {len(linked)}")
            print(
                "Occupied record / base type / owner-state: "
                + ", ".join(
                    f"{record.index}:{record.base_type_index}/{record.owner_state_index}"
                    for record in linked
                )
            )
            print("Neighbor slots: numeric direction codes 0..3 (no compass labels assigned)")
            summary = _summarize_base_records(report.base_data_records)
            print("Neighbor links: " + str(summary["neighbor_link_count"]))
            print("Passability rule counts: " + str(summary["passability_rule_counts"]))
            print("Matrix index mapping: x=index%10, y=index//10")
            print("Hit-test rectangle: 128×128 at the derived coordinate fields")
            drop_rules = [
                (record.index,
                 (record.item_drop_code_0_s8, record.item_drop_threshold_0_u8),
                 (record.item_drop_code_1_s8, record.item_drop_threshold_1_u8),
                 (record.item_drop_code_2_s8, record.item_drop_threshold_2_u8))
                for record in present
                if any((record.item_drop_threshold_0_u8,
                        record.item_drop_threshold_1_u8,
                        record.item_drop_threshold_2_u8))
            ]
            print("Configured item-drop code/threshold triples: " + str(drop_rules))
        if report.tail_area_available and report.grid_entry_count is not None:
            print(
                "Trailing map extents / entry count: "
                f"{report.grid_dimension_0} × {report.grid_dimension_1} = {report.grid_entry_count}"
            )
            print(
                "Two skipped spans: "
                f"0x{report.grid_data_start:x}..0x{report.post_grid_gap_offset:x} "
                f"({report.grid_data_bytes} bytes total; no cell decoding yet)"
            )
            print(
                "Control byte offset / value / low-two-bit parser mode: "
                f"{report.post_grid_control_offset!r} / {report.post_grid_control_byte!r} / "
                f"{report.post_grid_mode_selector!r}"
            )
            print(
                "First payload offset / first big-endian word: "
                f"{report.post_grid_payload_offset!r} / {report.post_grid_first_word_be!r}"
            )
            if report.mode0_cursor_status is not None:
                print(
                    "Mode-0 cursor walk: "
                    f"{report.mode0_cursor_status}; prefix bytes "
                    f"{report.mode0_prefix_byte_count}; fixed reads "
                    f"{report.mode0_fixed_read_count}; final cursor "
                    f"{report.mode0_final_cursor}; first out-of-bounds offset "
                    f"{report.mode0_first_oob_offset}"
                )
            print(
                "Section byte 0x599 (signed) / 0x59A (boolean): "
                f"{report.section_byte_599_s8!r} / {report.section_byte_59a_flag!r}"
            )
        if not report.base_data_area_complete:
            print("BASE_DATA area: incomplete (requires 1,431 bytes from section start)")
        print(f"First 64 bytes: {report.first_64_bytes_hex}")
        print("Note: neighbor direction codes are numeric; passability rules are interpreted from IsPassable.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
