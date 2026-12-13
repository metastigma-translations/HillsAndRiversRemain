"""Unit tests for raw-memory decoding in the LLDB Tutorial capture helper."""
import importlib.util
import pathlib
import struct
import sys
import types
import unittest


class FakeError:
    def __init__(self):
        self.failed = False
    def Fail(self):
        return self.failed
    def GetCString(self):
        return "unmapped fake memory"


class FakeStructuredData:
    pass


fake_lldb = types.ModuleType("lldb")
fake_lldb.SBError = FakeError
fake_lldb.SBStructuredData = FakeStructuredData
sys.modules["lldb"] = fake_lldb
helper_path = pathlib.Path(__file__).parents[1] / "tools" / "lldb_capture_tutorial_runtime.py"
spec = importlib.util.spec_from_file_location("tutorial_capture_helper_test", helper_path)
helper = importlib.util.module_from_spec(spec)
spec.loader.exec_module(helper)


class FakeProcess:
    def __init__(self, base=0x100000, size=0xB000):
        self.base = base
        self.memory = bytearray(size)
    def ReadMemory(self, address, size, error):
        start = address - self.base
        if start < 0 or start + size > len(self.memory):
            error.failed = True
            return b""
        return bytes(self.memory[start:start + size])
    def put_i32(self, offset, value):
        struct.pack_into("<i", self.memory, offset, value)


class CaptureMemoryTests(unittest.TestCase):
    def setUp(self):
        self.game = 0x100000
        self.process = FakeProcess()

    def test_breakpoint_callback_uses_error_reporting_overload(self):
        class FakeBreakpoint:
            def __init__(self, error):
                self.error = error
                self.args = None
            def SetScriptCallbackFunction(self, *args):
                self.args = args
                return self.error

        bp = FakeBreakpoint(FakeError())
        self.assertTrue(helper.set_breakpoint_callback(bp))
        self.assertEqual(len(bp.args), 2)
        self.assertTrue(bp.args[0].endswith(".on_breakpoint"))
        self.assertIsInstance(bp.args[1], FakeStructuredData)

    def test_breakpoint_callback_reports_llbd_registration_failure(self):
        error = FakeError()
        error.failed = True
        class FakeBreakpoint:
            def SetScriptCallbackFunction(self, *args):
                return error
        with self.assertRaises(RuntimeError):
            helper.set_breakpoint_callback(FakeBreakpoint())

    def test_game_scene_pass_ids_are_monotonic_per_thread(self):
        counters = {}
        self.assertEqual(helper.next_game_scene_pass(counters, 10), 1)
        self.assertEqual(helper.next_game_scene_pass(counters, 20), 1)
        self.assertEqual(helper.next_game_scene_pass(counters, 10), 2)
        self.assertEqual(helper.next_game_scene_pass(counters, 10), 3)
        self.assertEqual(helper.next_game_scene_pass(counters, 20), 2)

    def test_game_field_offsets(self):
        self.process.put_i32(0xA620, 12)
        self.process.memory[0xA698] = 1
        self.process.put_i32(0xA7E4, 2)
        self.process.put_i32(0xA7E8, 0)
        self.process.put_i32(0xA844, 9)
        self.process.put_i32(0xA850, 3)
        self.process.put_i32(0xABB8, 17)
        fields = helper.game_fields(self.process, self.game)
        self.assertEqual(fields["A620_selected_base"], 12)
        self.assertEqual(fields["A698_sally"], 1)
        self.assertEqual(fields["A7E4_mode"], 2)
        self.assertEqual(fields["A7E8_active_state"], 0)
        self.assertEqual(fields["A844_process"], 9)
        self.assertEqual(fields["A850_winner"], 3)
        self.assertEqual(fields["ABB8_provisional_army"], 17)

    def test_script_queue_timer_and_stack_fields(self):
        p = 4
        self.process.memory[p + 0x0C] = 3
        self.process.put_i32(p + 0x10, 123456)
        self.process.put_i32(p + 0xC8, 7)
        self.process.put_i32(p + 0xC8 + 4 * 15, 22)
        self.process.put_i32(p + 0x108, 6)
        self.process.put_i32(p + 0x10C, 4)
        self.process.put_i32(p + 0x110, -1)
        self.process.put_i32(p + 0x114, 0)
        self.process.put_i32(p + 0x118, -1)
        self.process.put_i32(p + 0x11C, -1)
        self.process.memory[p + 0xB48] = 1
        result = helper.script_snapshot(self.process, self.game)
        self.assertEqual(result["timer_flags_0C"], 3)
        self.assertEqual(result["timer_value_10"], 123456)
        self.assertEqual(result["queue_C8_104"][0], 7)
        self.assertEqual(result["queue_C8_104"][15], 22)
        self.assertEqual(result["active_event_108"], 6)
        self.assertEqual(result["command_cursor_10C"], 4)
        self.assertEqual(result["continuation_gate_B48"], 1)

    def test_complete_table_roots_and_all_30_army_rows(self):
        for row in range(30):
            for word in range(14):
                self.process.put_i32(0x9DA0 + row * 0x38 + word * 4, row * 100 + word)
        self.process.memory[0x5450:0x5450 + 4 * 0xAC] = bytes([0xA5]) * (4 * 0xAC)
        self.process.memory[0x5700:0x5700 + 100 * 0xB4] = bytes([0x5A]) * (100 * 0xB4)
        fields = helper.game_fields(self.process, self.game)
        result = helper.table_snapshot(self.process, self.game, fields)
        self.assertEqual(len(result["army_rows_30x14_i32"]), 30)
        self.assertEqual(len(result["army_rows_30x14_i32"][0]), 14)
        self.assertEqual(result["army_rows_30x14_i32"][17][8], 1708)
        self.assertEqual(len(result["state_raw_hex"]), 4 * 0xAC * 2)
        self.assertEqual(len(result["base_raw_hex"]), 100 * 0xB4 * 2)
        self.assertEqual(len(result["army_raw_hex"]), 30 * 0x38 * 2)

    def test_selected_base_owner_and_soldier_slots(self):
        self.process.put_i32(0xA620, 12)
        base = 0x5700 + 12 * 0xB4
        self.process.memory[base] = 4
        self.process.memory[base + 4] = 2
        for slot, value in enumerate((101, 202, 303, 404, 505)):
            self.process.put_i32(base + 8 + 4 * slot, value)
        self.process.put_i32(base + 0x1C, 1)
        self.process.put_i32(base + 0x30, 600)
        result = helper.table_snapshot(self.process, self.game,
                                       helper.game_fields(self.process, self.game))
        self.assertEqual(result["selected_base"], {
            "index": 12, "type": 4, "owner_state": 2,
            "soldier_slots": [101, 202, 303, 404, 505],
            "battle_attacker": 1, "shield_duration": 600})

    def test_short_memory_read_fails_closed(self):
        with self.assertRaises(RuntimeError):
            helper.read_memory(self.process, self.game + 0xB000, 4)


if __name__ == "__main__":
    unittest.main()
