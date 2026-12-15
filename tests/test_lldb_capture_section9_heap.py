"""Synthetic-memory tests for the section-9 LLDB heap capture helper."""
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
helper_path = pathlib.Path(__file__).parents[1] / "tools" / "lldb_capture_section9_heap.py"
spec = importlib.util.spec_from_file_location("section9_heap_capture_helper_test", helper_path)
helper = importlib.util.module_from_spec(spec)
spec.loader.exec_module(helper)


class FakeProcess:
    def __init__(self, base=0x100000, size=0x10000):
        self.base = base
        self.memory = bytearray(size)
    def ReadMemory(self, address, size, error):
        start = address - self.base
        if start < 0 or start + size > len(self.memory):
            error.failed = True
            return b""
        return bytes(self.memory[start:start + size])
    def put_u32(self, address, value):
        struct.pack_into("<I", self.memory, address - self.base, value)
    def put_i32(self, address, value):
        struct.pack_into("<i", self.memory, address - self.base, value)


class Section9HeapCaptureTests(unittest.TestCase):
    def setUp(self):
        self.process = FakeProcess()
        self.sp = self.process.base + 0x1000
        self.allocation_base = self.process.base + 0x4000
        self.data_pointer = self.allocation_base + helper.REP_HEADER_SIZE
        self.process.put_u32(self.sp + helper.STRING_OBJECT_SP_OFFSET, self.data_pointer)
        for index in range(helper.PHYSICAL_CLASS_SIZE):
            self.process.memory[self.allocation_base - self.process.base + index] = (index * 7) & 0xFF
        self.process.put_i32(self.allocation_base, helper.STRING_LENGTH)
        self.process.put_i32(self.allocation_base + 4, helper.STRING_LENGTH)
        self.process.put_i32(self.allocation_base + 8, -1)
        self.first_byte = 5
        first_offset = helper.REP_HEADER_SIZE + helper.FIRST_INVALID_INDEX
        self.process.memory[self.allocation_base - self.process.base + first_offset] = self.first_byte
        self.second_index = helper.FIRST_INVALID_INDEX + 1 + self.first_byte
        second_offset = helper.REP_HEADER_SIZE + self.second_index
        self.second_byte = 3
        self.process.memory[self.allocation_base - self.process.base + second_offset] = self.second_byte

    def test_captures_full_block_and_derives_following_indices(self):
        result = helper.capture_heap(self.process, self.sp)
        self.assertEqual(result["string_object_address"], hex(self.sp + 0x1C0))
        self.assertEqual(result["data_pointer"], hex(self.data_pointer))
        self.assertEqual(result["allocation_base"], hex(self.allocation_base))
        self.assertEqual(result["rep_length"], 0x2ED6)
        self.assertEqual(result["rep_capacity"], 0x2ED6)
        self.assertEqual(result["rep_refcount"], -1)
        self.assertTrue(result["rep_is_marked_leaked"])
        self.assertEqual(result["requested_allocation_size"], 0x2EE3)
        self.assertEqual(result["physical_small_allocation_class_size"], 0x3000)
        self.assertEqual(result["first_invalid_offset_in_class"], 0x2EF7)
        self.assertEqual(result["first_invalid_byte_before_ldrb"], self.first_byte)
        self.assertEqual(result["second_length_index"], self.second_index)
        self.assertEqual(result["second_length_byte"], self.second_byte)
        self.assertEqual(result["third_length_index_after_second_byte"],
                         self.second_index + 1 + self.second_byte)
        self.assertTrue(result["third_length_read_inside_same_class"])
        replay = result["length_byte_cursor_replay"]
        self.assertGreaterEqual(replay["read_count_inside_class"], 3)
        self.assertEqual(replay["reads"][0]["loop_iteration"], 193)
        self.assertEqual(replay["reads"][0]["entry_in_three_entry_group"], 3)
        self.assertEqual(replay["reads"][0]["length_index"], helper.FIRST_INVALID_INDEX)
        self.assertEqual(replay["reads"][0]["length_byte"], self.first_byte)
        self.assertEqual(replay["reads"][0]["next_length_index"], self.second_index)
        self.assertEqual(replay["reads"][1]["loop_iteration"], 194)
        self.assertEqual(replay["reads"][1]["entry_in_three_entry_group"], 1)
        self.assertEqual(replay["reads"][1]["length_byte"], self.second_byte)
        self.assertEqual(replay["reads"][1]["next_length_index"],
                         self.second_index + 1 + self.second_byte)
        self.assertGreater(replay["next_length_offset_in_class"], 0x2FFF)
        self.assertGreater(replay["next_length_offset_in_class"], helper.PHYSICAL_CLASS_SIZE - 1)
        self.assertEqual(replay["next_length_offset_in_class"],
                         helper.REP_HEADER_SIZE + replay["next_length_index_outside_class"])
        self.assertEqual(len(bytes.fromhex(result["block_raw_hex"])), 0x3000)
        self.assertEqual(len(result["block_sha256"]), 64)

    def test_replay_stops_at_first_candidate_outside_class(self):
        start = (self.allocation_base - self.process.base) + 0x2EF7
        self.process.memory[start:start + (0x3000 - 0x2EF7)] = bytes(0x3000 - 0x2EF7)
        result = helper.capture_heap(self.process, self.sp)
        replay = result["length_byte_cursor_replay"]
        self.assertEqual(replay["read_count_inside_class"], 0x109)
        self.assertEqual(replay["reads"][0]["length_index"], 0x2EEB)
        self.assertEqual(replay["reads"][-1]["length_index"], 0x2FF3)
        self.assertEqual(replay["reads"][-1]["length_byte"], 0)
        self.assertEqual(replay["next_length_index_outside_class"], 0x2FF4)
        self.assertEqual(replay["next_length_offset_in_class"], 0x3000)

    def test_rejects_unexpected_parser_representation(self):
        self.process.put_i32(self.allocation_base + 4, 0x2FE3)
        with self.assertRaisesRegex(RuntimeError, "parser _Rep mismatch"):
            helper.capture_heap(self.process, self.sp)

    def test_rejects_unmapped_or_short_heap_block(self):
        short = FakeProcess(base=0x200000, size=0x5000)
        short_sp = short.base + 0x1000
        short_alloc = short.base + 0x4000
        short_data = short_alloc + helper.REP_HEADER_SIZE
        short.put_u32(short_sp + helper.STRING_OBJECT_SP_OFFSET, short_data)
        short.put_i32(short_alloc, helper.STRING_LENGTH)
        short.put_i32(short_alloc + 4, helper.STRING_LENGTH)
        short.put_i32(short_alloc + 8, -1)
        with self.assertRaisesRegex(RuntimeError, "ReadMemory failed"):
            helper.capture_heap(short, short_sp)


if __name__ == "__main__":
    unittest.main()
