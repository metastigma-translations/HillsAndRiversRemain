"""Capture the stock section-9 heap immediately before its first invalid LDRB."""
import argparse
import datetime
import hashlib
import json
import lldb
import os
import shlex
import time

NAME = "lldb_capture_section9_heap"
SHA = "fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de"
VA = {"armv7": 0x6D384, "armv6": 0x6EB68}
STRING_OBJECT_SP_OFFSET = 0x1C0
REP_HEADER_SIZE = 0x0C
REQUESTED_ALLOCATION_SIZE = 0x2EE3
PHYSICAL_CLASS_SIZE = 0x3000
STRING_LENGTH = 0x2ED6
FIRST_INVALID_INDEX = 0x2EEB

state = None
target = None
breakpoint_id = None
output = None
sequence = 0


def read_memory(process, address, size):
    error = lldb.SBError()
    data = process.ReadMemory(address, size, error)
    if error.Fail() or data is None or len(data) != size:
        message = error.GetCString() if error.Fail() else "short read"
        raise RuntimeError("ReadMemory failed at 0x%X (%d bytes): %s" %
                           (address, size, message))
    return bytes(data)


def replay_length_byte_cursor(block, data_pointer, start_index):
    """Replay only the length-byte cursor reads backed by this captured class."""
    cursor = start_index
    reads = []
    while True:
        block_offset = REP_HEADER_SIZE + cursor
        if block_offset < 0 or block_offset >= len(block):
            return {
                "read_count_inside_class": len(reads),
                "reads": reads,
                "next_length_index_outside_class": cursor,
                "next_length_address": hex(data_pointer + cursor),
                "next_length_offset_in_class": block_offset,
            }
        value = block[block_offset]
        read_number = len(reads)
        if read_number == 0:
            iteration, entry = 193, 3
        else:
            following = read_number - 1
            iteration, entry = 194 + following // 3, 1 + following % 3
        next_cursor = cursor + 1 + value
        reads.append({
            "read_number": read_number + 1,
            "loop_iteration": iteration,
            "entry_in_three_entry_group": entry,
            "length_index": cursor,
            "offset_in_class": block_offset,
            "length_byte": value,
            "next_length_index": next_cursor,
        })
        if len(reads) > len(block):
            raise RuntimeError("length-byte replay failed to advance within a finite block")
        cursor = next_cursor


def capture_heap(process, sp):
    string_object = sp + STRING_OBJECT_SP_OFFSET
    object_raw = read_memory(process, string_object, 4)
    data_pointer = int.from_bytes(object_raw, "little")
    if data_pointer < REP_HEADER_SIZE:
        raise RuntimeError("parser std::string data pointer is not a valid address")
    allocation_base = data_pointer - REP_HEADER_SIZE
    rep_raw = read_memory(process, allocation_base, REP_HEADER_SIZE)
    length = int.from_bytes(rep_raw[0:4], "little", signed=True)
    capacity = int.from_bytes(rep_raw[4:8], "little", signed=True)
    refcount = int.from_bytes(rep_raw[8:12], "little", signed=True)
    if length != STRING_LENGTH or capacity != STRING_LENGTH:
        raise RuntimeError(
            "parser _Rep mismatch: length=0x%X capacity=0x%X; expected both 0x%X" %
            (length & 0xFFFFFFFF, capacity & 0xFFFFFFFF, STRING_LENGTH))
    block = read_memory(process, allocation_base, PHYSICAL_CLASS_SIZE)
    first_address = data_pointer + FIRST_INVALID_INDEX
    first_offset = first_address - allocation_base
    if first_offset != REP_HEADER_SIZE + FIRST_INVALID_INDEX:
        raise RuntimeError("derived first-invalid offset does not match the confirmed layout")
    if not (0 <= first_offset < len(block)):
        raise RuntimeError("first invalid LDRB is outside the captured allocator class")
    first_byte = block[first_offset]
    second_index = FIRST_INVALID_INDEX + 1 + first_byte
    second_offset = REP_HEADER_SIZE + second_index
    if not (0 <= second_offset < len(block)):
        raise RuntimeError("second length-byte address is outside the captured allocator class")
    second_byte = block[second_offset]
    third_index = second_index + 1 + second_byte
    third_offset = REP_HEADER_SIZE + third_index
    third_in_class = 0 <= third_offset < len(block)
    third_byte = block[third_offset] if third_in_class else None
    cursor_replay = replay_length_byte_cursor(block, data_pointer, FIRST_INVALID_INDEX)
    return {
        "string_object_address": hex(string_object),
        "string_object_raw_hex": object_raw.hex(),
        "data_pointer": hex(data_pointer),
        "allocation_base": hex(allocation_base),
        "rep_header_raw_hex": rep_raw.hex(),
        "rep_length": length,
        "rep_capacity": capacity,
        "rep_refcount": refcount,
        "rep_is_marked_leaked": refcount == -1,
        "requested_allocation_size": REQUESTED_ALLOCATION_SIZE,
        "physical_small_allocation_class_size": PHYSICAL_CLASS_SIZE,
        "block_sha256": hashlib.sha256(block).hexdigest(),
        "block_raw_hex": block.hex(),
        "first_invalid_index": FIRST_INVALID_INDEX,
        "first_invalid_address": hex(first_address),
        "first_invalid_offset_in_class": first_offset,
        "first_invalid_byte_before_ldrb": first_byte,
        "extent_from_first_invalid_offset_to_class_end": PHYSICAL_CLASS_SIZE - first_offset,
        "second_length_index": second_index,
        "second_length_address": hex(data_pointer + second_index),
        "second_length_byte": second_byte,
        "third_length_index_after_second_byte": third_index,
        "third_length_address": hex(data_pointer + third_index),
        "third_length_read_inside_same_class": third_in_class,
        "third_length_byte_if_inside_same_class": third_byte,
        "length_byte_cursor_replay": cursor_replay,
    }


def set_breakpoint_callback(breakpoint):
    error = breakpoint.SetScriptCallbackFunction(
        NAME + ".on_breakpoint", lldb.SBStructuredData())
    if error.Fail():
        raise RuntimeError(error.GetCString() or "LLDB rejected the breakpoint callback")
    return True


def register_snapshot(frame):
    names = ["r%d" % index for index in range(13)] + ["sp", "lr", "pc", "cpsr"]
    values = {}
    for name in names:
        register = frame.FindRegister(name)
        values[name] = (hex(register.GetValueAsUnsigned(0))
                        if register.IsValid() else None)
    return values


def emit(record):
    global sequence
    sequence += 1
    record.update(sequence=sequence,
                  timestamp_utc=datetime.datetime.now(
                      datetime.timezone.utc).isoformat(),
                  monotonic_ns=time.monotonic_ns())
    output.write(json.dumps(record, sort_keys=True, separators=(",", ":")) + "\n")
    output.flush()


def on_breakpoint(frame, location, extra_args, internal_dict):
    try:
        thread = frame.GetThread()
        process = thread.GetProcess()
        registers = register_snapshot(frame)
        sp = frame.FindRegister("sp").GetValueAsUnsigned(0)
        pc = frame.GetPC()
        record = {
            "event": "section9_first_invalid_ldrb",
            "arch": state["arch"],
            "slide": hex(state["slide"]),
            "binary_sha256": SHA,
            "pid": process.GetProcessID(),
            "thread_id": thread.GetThreadID(),
            "pc": hex(pc),
            "breakpoint_va": hex(VA[state["arch"]]),
            "sp": hex(sp),
            "registers": registers,
        }
        try:
            record["instruction_bytes"] = read_memory(process, pc, 4).hex()
        except RuntimeError as exc:
            record["instruction_read_error"] = str(exc)
        try:
            record["heap"] = capture_heap(process, sp)
        except RuntimeError as exc:
            record["capture_error"] = str(exc)
        emit(record)
        state["captured"] = True
        location.SetEnabled(False)
    except Exception as exc:
        try:
            emit({"event": "section9_capture_callback_error", "error": str(exc)})
        except Exception:
            pass
    return True


def configure(debugger, command, result, internal_dict):
    global state, target, breakpoint_id, output, sequence
    parser = argparse.ArgumentParser(prog="section9-heap-capture")
    parser.add_argument("--arch", choices=sorted(VA), required=True)
    parser.add_argument("--slide", required=True)
    parser.add_argument("--binary-sha256", required=True)
    parser.add_argument("--output", required=True)
    try:
        args = parser.parse_args(shlex.split(command))
        if args.binary_sha256.lower() != SHA:
            raise RuntimeError("binary SHA-256 does not match the known original universal Mach-O")
        if output is not None:
            raise RuntimeError("capture already active; run section9-heap-capture-stop first")
        slide = int(args.slide, 0)
        if slide < 0:
            raise RuntimeError("ASLR slide must be nonnegative")
        selected = debugger.GetSelectedTarget()
        if not selected or not selected.IsValid():
            raise RuntimeError("no valid LLDB target is selected")
        address = selected.ResolveLoadAddress(slide + VA[args.arch])
        if not address.IsValid():
            raise RuntimeError("section-9 LDRB address did not resolve in the selected target")
        bp = selected.BreakpointCreateBySBAddress(address)
        if not bp.IsValid() or bp.GetNumLocations() == 0:
            if bp.IsValid():
                selected.BreakpointDelete(bp.GetID())
            raise RuntimeError("LLDB could not create the section-9 LDRB breakpoint")
        try:
            set_breakpoint_callback(bp)
        except RuntimeError:
            selected.BreakpointDelete(bp.GetID())
            raise
        target, breakpoint_id = selected, bp.GetID()
        sequence = 0
        output = open(os.path.abspath(args.output), "w", encoding="utf-8")
        state = {"arch": args.arch, "slide": slide, "captured": False}
        emit({"event": "capture_header", "arch": args.arch, "slide": hex(slide),
              "binary_sha256": SHA, "breakpoint_va": hex(VA[args.arch]),
              "string_object_sp_offset": hex(STRING_OBJECT_SP_OFFSET),
              "requested_allocation_size": hex(REQUESTED_ALLOCATION_SIZE),
              "physical_class_size": hex(PHYSICAL_CLASS_SIZE)})
        result.AppendMessage(
            "Section-9 heap capture armed at 0x%X; first hit will stop before LDRB; JSONL=%s" %
            (slide + VA[args.arch], os.path.abspath(args.output)))
    except SystemExit:
        return
    except Exception as exc:
        result.SetError(str(exc))
        stop(debugger, "", result, internal_dict)


def stop(debugger, command, result, internal_dict):
    global state, target, breakpoint_id, output, sequence
    removed = 0
    if target is not None and breakpoint_id is not None:
        removed = int(target.BreakpointDelete(breakpoint_id))
    target, breakpoint_id, state, sequence = None, None, None, 0
    if output is not None:
        output.flush()
        output.close()
        output = None
    result.AppendMessage("Section-9 heap capture stopped; removed %d breakpoint(s)" % removed)


def __lldb_init_module(debugger, internal_dict):
    debugger.HandleCommand("command script add -f %s.configure section9-heap-capture" % NAME)
    debugger.HandleCommand("command script add -f %s.stop section9-heap-capture-stop" % NAME)
    print("Loaded section9-heap-capture and section9-heap-capture-stop")
