"""Synthetic JSONL tests for Tutorial runtime trace validation."""
import json
import tempfile
import unittest
from pathlib import Path

from tools.inspect_tutorial_runtime_trace import (
    EXPECTED_EVENTS, EXPECTED_SHA, TraceValidationError, load_jsonl, validate_trace
)


def record(event, sequence):
    game = 0x100000
    item = {
        "event": event, "sequence": sequence, "arch": "armv7", "slide": "0x1000",
        "binary_sha256": EXPECTED_SHA, "pid": 42, "thread_id": 7,
        "game_scene_pass": 1, "game": hex(game), "pc": "0x101000",
        "game_fields": {"A620_selected_base": 12, "A698_sally": 1, "A7E4_mode": 2,
                        "A7E8_active_state": 0, "A844_process": 9, "A850_winner": 0,
                        "ABB8_provisional_army": 17},
        "script_this_matches_Game_plus4": True,
    }
    if event in ("game_scene_entry", "game_end_script_entry", "a850_gate"):
        item["native_tables"] = {
            "roots": {"STATE_DATA": "0x105450", "BASE_DATA": "0x105700", "ARMY_DATA": "0x109da0"},
            "state_raw_hex": (bytes(4 * 0xAC)).hex(),
            "base_raw_hex": (bytes(100 * 0xB4)).hex(),
            "army_raw_hex": (bytes(30 * 0x38)).hex(),
            "state_rows_4": [{"state": i} for i in range(4)],
            "army_rows_30x14_i32": [[0] * 14 for _ in range(30)],
            "selected_base": {"soldier_slots": [1, 2, 3, 4, 5]},
        }
    return item


def complete_trace():
    return [{"event": "capture_header", "arch": "armv7", "slide": "0x1000",
             "binary_sha256": EXPECTED_SHA}] + [
        record(name, index + 1) for index, name in enumerate(EXPECTED_EVENTS)
    ]


class TutorialTraceValidatorTests(unittest.TestCase):
    def test_accepts_complete_ordered_pass_and_raw_tables(self):
        result = validate_trace(complete_trace())
        self.assertEqual(len(result["validated_passes"]), 1)
        self.assertEqual(result["validated_passes"][0]["game_scene_pass"], 1)

    def test_rejects_missing_opcode40_handler(self):
        items = [x for x in complete_trace() if x.get("event") != "game_end_script_entry"]
        with self.assertRaises(TraceValidationError):
            validate_trace(items)

    def test_rejects_wrong_callback_order(self):
        items = complete_trace()
        items[4], items[5] = items[5], items[4]
        items = items[:1] + [dict(x, sequence=i) for i, x in enumerate(items[1:], 1)]
        with self.assertRaises(TraceValidationError):
            validate_trace(items)

    def test_rejects_invalid_army_rows(self):
        items = complete_trace()
        items[-1]["native_tables"]["army_rows_30x14_i32"] = [[0] * 13 for _ in range(30)]
        with self.assertRaises(TraceValidationError):
            validate_trace(items)

    def test_can_require_sally_active_at_gate(self):
        items = complete_trace()
        items[-1]["game_fields"]["A698_sally"] = 0
        with self.assertRaises(TraceValidationError):
            validate_trace(items, require_sally_active=True)

    def test_rejects_malformed_jsonl(self):
        with tempfile.TemporaryDirectory() as temp_dir:
            path = Path(temp_dir) / "trace.jsonl"
            path.write_text('{"event":"capture_header"}\n{bad json}\n', encoding="utf-8")
            with self.assertRaises(TraceValidationError):
                load_jsonl(path)


if __name__ == "__main__":
    unittest.main()
