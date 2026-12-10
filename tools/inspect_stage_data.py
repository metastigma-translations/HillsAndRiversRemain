#!/usr/bin/env python3
"""Read-only parser for the stage.dat records consumed by StoryStageData::load."""
from __future__ import annotations

import argparse
import json
import sys
from dataclasses import asdict, dataclass
from pathlib import Path
from typing import Any

STAGE_COUNT = 10
STATE_SELECTOR_COUNT = 3
ITEM_COUNT = 5
STAGE_RECORD_SIZE = STATE_SELECTOR_COUNT + STATE_SELECTOR_COUNT * ITEM_COUNT
PARSED_DATA_SIZE = STAGE_COUNT * STAGE_RECORD_SIZE
RUNTIME_STATE_RECORD_SIZE = 6 * 4  # general + five int32 item values
RUNTIME_STAGE_SIZE = STATE_SELECTOR_COUNT * RUNTIME_STATE_RECORD_SIZE


class StageDataFormatError(ValueError):
    """Raised when stage.dat does not contain the bytes read by the native loader."""


def _s8(value: int) -> int:
    return value - 0x100 if value & 0x80 else value


@dataclass(frozen=True)
class StageStateInitialData:
    """One of the three selector records expanded by StoryStageData::load."""

    state_selector: int
    general_value_s8: int
    item_values_s8: tuple[int, ...]

    def to_dict(self) -> dict[str, Any]:
        return {
            "state_selector": self.state_selector,
            "general_value_s8": self.general_value_s8,
            "item_values_s8": list(self.item_values_s8),
        }


@dataclass(frozen=True)
class StageRecord:
    index: int
    file_offset: int
    general_values_s8: tuple[int, ...]
    states: tuple[StageStateInitialData, ...]
    raw_hex: str

    def to_dict(self) -> dict[str, Any]:
        return {
            "index": self.index,
            "stage_number": self.index + 1,
            "file_offset": self.file_offset,
            "general_values_s8": list(self.general_values_s8),
            "states": [state.to_dict() for state in self.states],
            "raw_hex": self.raw_hex,
        }


@dataclass(frozen=True)
class StageDataFile:
    file_size: int
    stage_count: int
    record_size: int
    parsed_data_size: int
    runtime_stage_size: int
    records: tuple[StageRecord, ...]
    trailing_data: bytes

    def to_dict(self) -> dict[str, Any]:
        return {
            "file_size": self.file_size,
            "stage_count": self.stage_count,
            "record_size": self.record_size,
            "parsed_data_size": self.parsed_data_size,
            "runtime_stage_size": self.runtime_stage_size,
            "runtime_expanded_size": self.stage_count * self.runtime_stage_size,
            "trailing_data_offset": self.parsed_data_size,
            "trailing_data_size": len(self.trailing_data),
            "trailing_data_hex": self.trailing_data.hex(),
            "records": [record.to_dict() for record in self.records],
        }


def parse_stage_data(data: bytes) -> StageDataFile:
    """Parse the 10 × 18 signed-byte prefix read by StoryStageData::load.

    Native disk order per stage is three general values, followed by five item
    values for selector 1, then selector 2, then selector 3. The in-memory
    loader expands each selector into a 24-byte record of six int32 values.
    Any bytes after the 180-byte prefix are retained verbatim as opaque tail.
    """
    if len(data) < PARSED_DATA_SIZE:
        raise StageDataFormatError(
            f"stage.dat is {len(data)} bytes; StoryStageData::load reads at least "
            f"{PARSED_DATA_SIZE} bytes ({STAGE_COUNT} × {STAGE_RECORD_SIZE})"
        )

    records: list[StageRecord] = []
    for stage_index in range(STAGE_COUNT):
        offset = stage_index * STAGE_RECORD_SIZE
        raw = data[offset:offset + STAGE_RECORD_SIZE]
        if len(raw) != STAGE_RECORD_SIZE:
            raise StageDataFormatError(f"stage record {stage_index} is truncated")

        general_values = tuple(_s8(value) for value in raw[:STATE_SELECTOR_COUNT])
        states: list[StageStateInitialData] = []
        for selector_index in range(STATE_SELECTOR_COUNT):
            item_start = STATE_SELECTOR_COUNT + selector_index * ITEM_COUNT
            item_values = tuple(
                _s8(value) for value in raw[item_start:item_start + ITEM_COUNT]
            )
            states.append(
                StageStateInitialData(
                    state_selector=selector_index + 1,
                    general_value_s8=general_values[selector_index],
                    item_values_s8=item_values,
                )
            )

        records.append(
            StageRecord(
                index=stage_index,
                file_offset=offset,
                general_values_s8=general_values,
                states=tuple(states),
                raw_hex=raw.hex(),
            )
        )

    return StageDataFile(
        file_size=len(data),
        stage_count=STAGE_COUNT,
        record_size=STAGE_RECORD_SIZE,
        parsed_data_size=PARSED_DATA_SIZE,
        runtime_stage_size=RUNTIME_STAGE_SIZE,
        records=tuple(records),
        trailing_data=data[PARSED_DATA_SIZE:],
    )


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Inspect the native StoryStageData::load stage.dat prefix"
    )
    parser.add_argument("file", type=Path, help="input stage.dat file")
    parser.add_argument("--json", action="store_true", help="print all parsed records and opaque tail")
    args = parser.parse_args(argv)

    try:
        result = parse_stage_data(args.file.read_bytes())
    except (OSError, StageDataFormatError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2

    if args.json:
        print(json.dumps(result.to_dict(), indent=2))
    else:
        print(f"File: {args.file}")
        print(f"Size: {result.file_size} bytes")
        print(f"Native records: {result.stage_count} × {result.record_size} bytes")
        print(f"Native prefix consumed: {result.parsed_data_size} bytes")
        print(
            f"Runtime layout: {result.stage_count} × {result.runtime_stage_size} bytes "
            f"({result.stage_count * result.runtime_stage_size} bytes total)"
        )
        for record in result.records:
            print(f"Stage {record.index + 1:02}: general={list(record.general_values_s8)}")
            for state in record.states:
                print(
                    f"  selector {state.state_selector}: general={state.general_value_s8}, "
                    f"items={list(state.item_values_s8)}"
                )
        print(
            f"Opaque trailing data: {len(result.trailing_data)} bytes "
            f"starting at 0x{result.parsed_data_size:x}"
        )
        if result.trailing_data:
            print("Tail (first 64 bytes): " + result.trailing_data[:64].hex())
        print("Validation: all ten native records fit; tail bytes preserved verbatim")
        print("Note: numeric values remain signed; no semantic names are inferred for item codes.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
