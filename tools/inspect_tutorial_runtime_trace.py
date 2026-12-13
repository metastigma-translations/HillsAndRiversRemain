#!/usr/bin/env python3
"""Validate a JSONL capture from lldb_capture_tutorial_runtime.py."""
import argparse
import json
import sys
from collections import defaultdict
from pathlib import Path

EXPECTED_SHA = "fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de"
EXPECTED_EVENTS = ("game_scene_entry", "eventctrl_scriptfunc_call", "script_func_entry",
         "game_end_script_entry", "script_stack_clear_entry",
         "update_game_play_entry", "a850_gate")
SCRIPT_EVENTS = set(EXPECTED_EVENTS[1:5])
TABLE_EVENTS = ("game_scene_entry", "game_end_script_entry", "a850_gate")
ROOTS = {"STATE_DATA": 0x5450, "BASE_DATA": 0x5700, "ARMY_DATA": 0x9DA0}
HEX_LENGTHS = {"state_raw_hex": 4 * 0xAC * 2,
               "base_raw_hex": 100 * 0xB4 * 2,
               "army_raw_hex": 30 * 0x38 * 2}


class TraceValidationError(ValueError):
    pass


def load_jsonl(path):
    records = []
    for line_no, line in enumerate(Path(path).read_text(encoding="utf-8").splitlines(), 1):
        if not line.strip():
            continue
        try:
            item = json.loads(line)
        except json.JSONDecodeError as exc:
            raise TraceValidationError("line %d: invalid JSON: %s" % (line_no, exc)) from exc
        if not isinstance(item, dict):
            raise TraceValidationError("line %d: record is not an object" % line_no)
        item["_line"] = line_no
        records.append(item)
    if not records or records[0].get("event") != "capture_header":
        raise TraceValidationError("first record must be capture_header")
    return records


def validate_table(record):
    tables = record.get("native_tables")
    if not isinstance(tables, dict):
        raise TraceValidationError("%s lacks native_tables" % record.get("event"))
    game = int(record["game"], 16)
    roots = tables.get("roots", {})
    for label, offset in ROOTS.items():
        try:
            actual = int(roots.get(label), 16)
        except (TypeError, ValueError) as exc:
            raise TraceValidationError("%s root is not a hexadecimal address" % label) from exc
        if actual != game + offset:
            raise TraceValidationError("%s root should resolve to Game+0x%X" % (label, offset))
    for label, expected_len in HEX_LENGTHS.items():
        raw = tables.get(label)
        if not isinstance(raw, str) or len(raw) != expected_len:
            raise TraceValidationError("%s has wrong raw length" % label)
        try:
            bytes.fromhex(raw)
        except ValueError as exc:
            raise TraceValidationError("%s is not hexadecimal" % label) from exc
    army = tables.get("army_rows_30x14_i32")
    if not isinstance(army, list) or len(army) != 30 or any(
        not isinstance(row, list) or len(row) != 14 for row in army
    ):
        raise TraceValidationError("ARMY_DATA must decode as 30 rows × 14 words")
    states = tables.get("state_rows_4")
    if not isinstance(states, list) or len(states) != 4:
        raise TraceValidationError("STATE_DATA must decode as four rows")
    selected = tables.get("selected_base")
    if selected is not None and len(selected.get("soldier_slots", [])) != 5:
        raise TraceValidationError("selected BASE_DATA row must contain five soldier slots")


def validate_trace(records, require_tables=True, require_sally_active=False):
    header = records[0]
    if header.get("binary_sha256") != EXPECTED_SHA:
        raise TraceValidationError("unexpected original Mach-O SHA-256")
    arch, slide = header.get("arch"), header.get("slide")
    if arch not in ("armv6", "armv7") or not isinstance(slide, str) or not slide.startswith("0x"):
        raise TraceValidationError("invalid architecture or ASLR slide in header")

    groups = defaultdict(list)
    last_seq = 0
    for item in records[1:]:
        if item.get("event") == "capture_error":
            raise TraceValidationError("capture contains error: %s" % item.get("error"))
        seq = item.get("sequence")
        if not isinstance(seq, int) or seq <= last_seq:
            raise TraceValidationError("record sequence is not strictly increasing")
        last_seq = seq
        if item.get("binary_sha256") != EXPECTED_SHA:
            raise TraceValidationError("record %s has mismatched binary SHA" % item.get("_line"))
        if item.get("arch") != arch or item.get("slide") != slide:
            raise TraceValidationError("record %s changes architecture/slide" % item.get("_line"))
        if item.get("event") not in EXPECTED_EVENTS:
            continue
        pass_id = item.get("game_scene_pass")
        if not isinstance(pass_id, int) or pass_id < 1:
            raise TraceValidationError("process-9 record lacks game_scene_pass")
        key = (item.get("pid"), item.get("thread_id"), item.get("game"), pass_id)
        groups[key].append(item)

    valid, errors = [], []
    for key, items in groups.items():
        items.sort(key=lambda x: x["sequence"])
        names = [x["event"] for x in items]
        missing = [label for label in EXPECTED_EVENTS if label not in names]
        duplicate = [label for label in EXPECTED_EVENTS if names.count(label) != 1]
        if missing or duplicate:
            errors.append("pass %s incomplete/duplicated; missing=%s duplicate=%s" %
                          (key, missing, duplicate))
            continue
        positions = [names.index(label) for label in EXPECTED_EVENTS]
        if positions != sorted(positions):
            errors.append("pass %s has wrong callback order" % (key,))
            continue
        if any(x.get("script_this_matches_Game_plus4") is not True
               for x in items if x["event"] in SCRIPT_EVENTS):
            errors.append("pass %s has Script this != Game+0x04" % (key,))
            continue
        handler = next(x for x in items if x["event"] == "game_end_script_entry")
        gate = next(x for x in items if x["event"] == "a850_gate")
        hf, gf = handler.get("game_fields", {}), gate.get("game_fields", {})
        if gf.get("A844_process") != 9:
            errors.append("pass %s final gate record is not process 9" % (key,))
            continue
        if gf.get("A850_winner") == -1 or hf.get("A850_winner") != gf.get("A850_winner"):
            errors.append("pass %s A850 not set or changed between opcode 40 and gate" % (key,))
            continue
        if require_sally_active and gf.get("A698_sally") == 0:
            errors.append("pass %s Sally mode is inactive at final gate" % (key,))
            continue
        try:
            if require_tables:
                for label in TABLE_EVENTS:
                    validate_table(next(x for x in items if x["event"] == label))
        except (TraceValidationError, KeyError, TypeError, ValueError) as exc:
            errors.append("pass %s: %s" % (key, exc))
            continue
        valid.append({"pid": key[0], "thread_id": key[1], "game": key[2],
                      "game_scene_pass": key[3], "A698_at_gate": gf.get("A698_sally"),
                      "A850_at_gate": gf.get("A850_winner")})
    if errors:
        raise TraceValidationError("\n".join(errors))
    if not valid:
        raise TraceValidationError("no complete process-9 opcode-40 pass found")
    return {"architecture": arch, "slide": slide, "records": len(records) - 1,
            "validated_passes": valid}


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", help="JSONL produced by LLDB Tutorial capture helper")
    parser.add_argument("--allow-missing-tables", action="store_true")
    parser.add_argument("--require-sally-active", action="store_true")
    args = parser.parse_args(argv)
    try:
        result = validate_trace(load_jsonl(args.trace),
                                require_tables=not args.allow_missing_tables,
                                require_sally_active=args.require_sally_active)
    except (OSError, TraceValidationError) as exc:
        print("INVALID: %s" % exc, file=sys.stderr)
        return 1
    print(json.dumps(result, indent=2, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
