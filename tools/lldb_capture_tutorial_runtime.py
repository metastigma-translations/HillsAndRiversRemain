"""Capture one original-app Tutorial GameScene/process-9 pass from LLDB.

After attaching to the original app:
  command script import /path/to/lldb_capture_tutorial_runtime.py
  image list -o -f
  tutorial-capture --arch armv7 --slide 0x... --binary-sha256 fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de --output /tmp/tutorial.jsonl
  continue
  tutorial-capture-stop

This helper records original-process memory. Portable tests are not runtime evidence.
"""
import argparse
import datetime
import json
import lldb
import os
import shlex
import time

NAME = "lldb_capture_tutorial_runtime"
SHA = "fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de"
VA = {
    "armv7": {"game_scene_entry": 0x387C8, "eventctrl_scriptfunc_call": 0x73C08,
              "script_func_entry": 0x73840, "game_end_script_entry": 0x6E7C0,
              "script_stack_clear_entry": 0x6E79C, "update_game_play_entry": 0x30B2C,
              "a850_gate": 0x30E18},
    "armv6": {"game_scene_entry": 0x3998C, "eventctrl_scriptfunc_call": 0x75410,
              "script_func_entry": 0x75088, "game_end_script_entry": 0x6FFB8,
              "script_stack_clear_entry": 0x6FF94, "update_game_play_entry": 0x31B5C,
              "a850_gate": 0x31E48},
}
FIELDS = {"A620_selected_base": (0xA620, 4, True), "A698_sally": (0xA698, 1, False),
          "A7E4_mode": (0xA7E4, 4, True), "A7E8_active_state": (0xA7E8, 4, True),
          "A844_process": (0xA844, 4, True), "A850_winner": (0xA850, 4, True),
          "ABB8_provisional_army": (0xABB8, 4, True), "A744_countdown": (0xA744, 4, True),
          "A7F8_turn": (0xA7F8, 4, True)}
ROOTS = {"STATE_DATA": (0x5450, 4 * 0xAC), "BASE_DATA": (0x5700, 100 * 0xB4),
         "ARMY_DATA": (0x9DA0, 30 * 0x38)}
SCRIPT = 4
state = None
target = None
breakpoints = []
games = {}
pass_counts = {}
output = None
sequence = 0


def next_game_scene_pass(counters, thread_id):
    """Allocate a monotonically increasing process-9 GameScene pass ID per thread."""
    counters[thread_id] = counters.get(thread_id, 0) + 1
    return counters[thread_id]


def set_breakpoint_callback(breakpoint):
    """Use LLDB's error-reporting overload rather than the legacy void overload."""
    error = breakpoint.SetScriptCallbackFunction(
        NAME + ".on_breakpoint", lldb.SBStructuredData())
    if error.Fail():
        raise RuntimeError(error.GetCString() or "LLDB rejected the breakpoint script callback")
    return True


def read_memory(process, address, size):
    error = lldb.SBError()
    data = process.ReadMemory(address, size, error)
    if error.Fail() or data is None or len(data) != size:
        raise RuntimeError("ReadMemory failed at 0x%X (%d bytes): %s" %
                           (address, size, error.GetCString() if error.Fail() else "short read"))
    return bytes(data)


def i32(data, offset):
    return int.from_bytes(data[offset:offset + 4], "little", signed=True)


def game_fields(process, game):
    return {name: int.from_bytes(read_memory(process, game + off, size), "little", signed=signed)
            for name, (off, size, signed) in FIELDS.items()}


def script_snapshot(process, game):
    raw = read_memory(process, game + SCRIPT, 0x120)
    return {"address": hex(game + SCRIPT), "timer_flags_0C": raw[0x0C],
            "timer_value_10": i32(raw, 0x10),
            "queue_C8_104": [i32(raw, 0xC8 + 4 * i) for i in range(16)],
            "active_event_108": i32(raw, 0x108), "command_cursor_10C": i32(raw, 0x10C),
            "operation_state_110": i32(raw, 0x110), "wait_remainder_114": i32(raw, 0x114),
            "deferred_start_118": i32(raw, 0x118), "skip_target_11C": i32(raw, 0x11C),
            "continuation_gate_B48": read_memory(process, game + SCRIPT + 0xB48, 1)[0], "raw_hex": raw.hex()}


def table_snapshot(process, game, fields):
    state_raw = read_memory(process, game + ROOTS["STATE_DATA"][0], ROOTS["STATE_DATA"][1])
    base_raw = read_memory(process, game + ROOTS["BASE_DATA"][0], ROOTS["BASE_DATA"][1])
    army_raw = read_memory(process, game + ROOTS["ARMY_DATA"][0], ROOTS["ARMY_DATA"][1])
    states = []
    for index in range(4):
        row = state_raw[index * 0xAC:(index + 1) * 0xAC]
        states.append({"state": index, "team_index": i32(row, 0), "head_base_index": i32(row, 4),
                       "bomb_target": i32(row, 8), "field_hq_target": i32(row, 0x10)})
    armies = [[i32(army_raw, row * 0x38 + word * 4) for word in range(14)]
              for row in range(30)]
    selected = fields["A620_selected_base"]
    selected_base = None
    if 0 <= selected < 100:
        row = base_raw[selected * 0xB4:(selected + 1) * 0xB4]
        selected_base = {"index": selected,
                         "type": int.from_bytes(row[0:1], "little", signed=True),
                         "owner_state": int.from_bytes(row[4:5], "little", signed=True),
                         "soldier_slots": [i32(row, 8 + 4 * slot) for slot in range(5)],
                         "battle_attacker": i32(row, 0x1C), "shield_duration": i32(row, 0x30)}
    return {"state_rows_4": states, "state_raw_hex": state_raw.hex(),
            "selected_base": selected_base, "base_raw_hex": base_raw.hex(),
            "army_rows_30x14_i32": armies, "army_raw_hex": army_raw.hex(),
            "roots": {name: hex(game + info[0]) for name, info in ROOTS.items()}}


def emit(record):
    global sequence
    sequence += 1
    record.update(sequence=sequence, timestamp_utc=datetime.datetime.now(
        datetime.timezone.utc).isoformat(), monotonic_ns=time.monotonic_ns())
    output.write(json.dumps(record, sort_keys=True, separators=(",", ":")) + "\n")
    output.flush()


def on_breakpoint(frame, location, extra_args, internal_dict):
    try:
        thread = frame.GetThread()
        process, tid = thread.GetProcess(), thread.GetThreadID()
        label = state["labels"][location.GetBreakpoint().GetID()]
        r0 = frame.FindRegister("r0").GetValueAsUnsigned(0)
        context = games.get(tid)
        if label == "game_scene_entry":
            game = r0
            if game_fields(process, game)["A844_process"] != 9:
                games.pop(tid, None)
                return False
            pass_id = next_game_scene_pass(pass_counts, tid)
            context = (game, pass_id)
            games[tid] = context
        elif label == "update_game_play_entry":
            game = r0
            if game_fields(process, game)["A844_process"] != 9:
                return False
            if context is None or context[0] != game:
                return False
            pass_id = context[1]
        else:
            if context is None:
                return False
            game, pass_id = context
        if context is None:
            return False
        fields = game_fields(process, game)
        record = {"event": label, "arch": state["arch"], "slide": hex(state["slide"]),
                  "binary_sha256": SHA, "pid": process.GetProcessID(), "thread_id": tid,
                  "game_scene_pass": pass_id, "game": hex(game), "pc": hex(frame.GetPC()),
                  "lr": hex(frame.FindRegister("lr").GetValueAsUnsigned(0)), "r0": hex(r0),
                  "r1": hex(frame.FindRegister("r1").GetValueAsUnsigned(0)),
                  "r2": hex(frame.FindRegister("r2").GetValueAsUnsigned(0)),
                  "r3": hex(frame.FindRegister("r3").GetValueAsUnsigned(0)),
                  "game_fields": fields, "script": script_snapshot(process, game)}
        if label in ("eventctrl_scriptfunc_call", "script_func_entry",
                     "game_end_script_entry", "script_stack_clear_entry"):
            record["script_this_matches_Game_plus4"] = (r0 == game + SCRIPT)
        if state["tables"] and label in ("game_scene_entry", "game_end_script_entry", "a850_gate"):
            record["native_tables"] = table_snapshot(process, game, fields)
        emit(record)
        if sequence >= state["max_events"]:
            print("Capture event limit reached. Run tutorial-capture-stop.")
            return True
    except Exception as exc:
        try:
            emit({"event": "capture_error", "error": str(exc)})
        except Exception:
            pass
    return False


def configure(debugger, command, result, internal_dict):
    global state, target, breakpoints, games, pass_counts, output, sequence
    parser = argparse.ArgumentParser(prog="tutorial-capture")
    parser.add_argument("--arch", choices=sorted(VA), required=True)
    parser.add_argument("--slide", required=True, help="image slide from image list -o -f")
    parser.add_argument("--binary-sha256", required=True)
    parser.add_argument("--output", default="tutorial-runtime-trace.jsonl")
    parser.add_argument("--no-tables", action="store_true")
    parser.add_argument("--max-events", type=int, default=500)
    try:
        args = parser.parse_args(shlex.split(command))
        if args.binary_sha256.lower() != SHA:
            raise RuntimeError("original Mach-O SHA-256 mismatch")
        if args.max_events < 1:
            raise RuntimeError("--max-events must be positive")
        selected = debugger.GetSelectedTarget()
        if not selected.IsValid() or not selected.GetProcess().IsValid():
            raise RuntimeError("attach to the original app before configuring capture")
        if output is not None:
            raise RuntimeError("capture already active; run tutorial-capture-stop first")
        target, sequence, games, pass_counts, breakpoints = selected, 0, {}, {}, []
        output = open(os.path.abspath(args.output), "w", encoding="utf-8")
        state = {"arch": args.arch, "slide": int(args.slide, 0), "tables": not args.no_tables,
                 "max_events": args.max_events, "labels": {}}
        emit({"event": "capture_header", "arch": args.arch, "slide": hex(state["slide"]),
              "binary_sha256": SHA, "memory_roots": {"Script": "Game+0x04",
              "STATE_DATA": "Game+0x5450 (4x0xAC)", "BASE_DATA": "Game+0x5700 (100x0xB4)",
              "ARMY_DATA": "Game+0x9DA0 (30x0x38; array object Game+0x9D50)"}})
        failures = []
        for label, va in VA[args.arch].items():
            address = selected.ResolveLoadAddress(state["slide"] + va)
            if not address.IsValid():
                failures.append("%s unresolved at 0x%X" % (label, state["slide"] + va))
                continue
            bp = selected.BreakpointCreateBySBAddress(address)
            if not bp.IsValid() or bp.GetNumLocations() == 0:
                failures.append(label + " breakpoint location setup failed")
                if bp.IsValid():
                    selected.BreakpointDelete(bp.GetID())
                continue
            try:
                set_breakpoint_callback(bp)
            except RuntimeError as exc:
                failures.append("%s callback setup failed: %s" % (label, exc))
                selected.BreakpointDelete(bp.GetID())
                continue
            breakpoints.append(bp.GetID())
            state["labels"][bp.GetID()] = label
        if failures:
            raise RuntimeError("; ".join(failures))
        result.AppendMessage("Tutorial capture ready: %d breakpoints; JSONL=%s" %
                             (len(breakpoints), os.path.abspath(args.output)))
    except SystemExit:
        return
    except Exception as exc:
        result.SetError(str(exc))
        stop(debugger, "", result, internal_dict)


def stop(debugger, command, result, internal_dict):
    global state, target, breakpoints, games, pass_counts, output
    removed = 0
    if target is not None:
        for bid in breakpoints:
            removed += int(target.BreakpointDelete(bid))
    breakpoints, games, pass_counts, state, target = [], {}, {}, None, None
    if output is not None:
        output.flush()
        output.close()
        output = None
    result.AppendMessage("Capture stopped; removed %d breakpoints" % removed)


def __lldb_init_module(debugger, internal_dict):
    debugger.HandleCommand("command script add -f %s.configure tutorial-capture" % NAME)
    debugger.HandleCommand("command script add -f %s.stop tutorial-capture-stop" % NAME)
    print("Loaded tutorial-capture and tutorial-capture-stop")
