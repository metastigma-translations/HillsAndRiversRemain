import struct
import unittest

from tools.inspect_map_event_directory import (
    MapEventDirectoryError,
    trace_map_event_directory,
)


def make_pack(payload):
    header_size = 12
    end = header_size + len(payload)
    return struct.pack(">HHII", 1, 1, header_size, end) + payload


def make_valid_payload(mode_byte=0, event_count=2):
    if mode_byte == 0:
        table_start = 0x920
        payload = bytearray(table_start + 524 + 1)
    else:
        # The mode byte is also the first unsigned length byte. The remaining
        # prefix entries use zero-length payloads for this deterministic fixture.
        table_start = 0x920 + 2 * mode_byte
        payload = bytearray(table_start + 512 + 1)
        payload[0x920] = mode_byte
        cursor = 0x920 + 1 + mode_byte
        for _ in range(mode_byte - 1):
            payload[cursor] = 0
            cursor += 1
        assert cursor == table_start

    if mode_byte == 0:
        payload[table_start:table_start + 524] = bytes(524)
        payload[table_start:table_start + 2] = struct.pack(">h", 12)
        event_offset = table_start + 524
    else:
        payload[table_start:table_start + 512] = bytes(512)
        event_offset = table_start + 512
    payload[event_offset] = event_count
    return bytes(payload), table_start, event_offset


class InspectMapEventDirectoryTests(unittest.TestCase):
    def test_traces_256_total_reads_including_mode0_control_word(self):
        payload, table_start, event_offset = make_valid_payload(0, 11)
        report = trace_map_event_directory(make_pack(payload), 1)
        self.assertEqual(report.mode_byte_unsigned, 0)
        self.assertEqual(report.mode_selector, 0)
        self.assertEqual(report.prefix_entry_count, 0)
        self.assertEqual(report.prefix_group_sizes, ())
        self.assertEqual(report.table_start_offset, table_start)
        self.assertEqual(report.control_word_offset, 0x920)
        self.assertEqual(report.control_word_signed, 12)
        self.assertEqual(report.initial_cursor, 0x92c)
        self.assertEqual(len(report.fields), 256)
        self.assertEqual(report.fields[0].read_offset, 0x920)
        self.assertEqual(report.fields[0].signed_delta, 12)
        self.assertEqual(report.fields[1].read_offset, 0x92e)
        self.assertEqual(report.fields[-1].read_offset, event_offset - 2)
        self.assertEqual(report.cursor_after_256_fields, event_offset - 2)
        self.assertEqual(report.event_offset, event_offset)
        self.assertEqual(report.event_count_byte, 11)

    def test_mode1_uses_one_initial_prefix_then_groups_of_four(self):
        payload, table_start, event_offset = make_valid_payload(5, 3)
        report = trace_map_event_directory(make_pack(payload), 1)
        self.assertEqual(report.mode_byte_signed, 5)
        self.assertEqual(report.mode_selector, 1)
        self.assertEqual(report.prefix_entry_count, 5)
        self.assertEqual(report.prefix_group_sizes, (1, 4))
        self.assertEqual(report.prefix_entries[0].offset, 0x920)
        self.assertEqual(report.prefix_entries[0].length, 5)
        self.assertEqual(report.prefix_entries[0].next_offset, 0x926)
        self.assertEqual([x.group for x in report.prefix_entries], [0, 1, 1, 1, 1])
        self.assertEqual(report.table_start_offset, table_start)
        self.assertEqual(report.control_word_offset, table_start)
        self.assertEqual(report.control_word_signed, 0)
        self.assertEqual(len(report.fields), 256)
        self.assertEqual(report.event_offset, event_offset)
        self.assertEqual(report.event_count_byte, 3)

    def test_mode2_and_mode3_handle_their_initial_prefix_width(self):
        for mode_byte, expected_groups in ((6, (2, 4)), (7, (3, 4))):
            with self.subTest(mode_byte=mode_byte):
                payload, table_start, event_offset = make_valid_payload(mode_byte, 1)
                report = trace_map_event_directory(make_pack(payload), 1)
                self.assertEqual(report.mode_selector, mode_byte & 3)
                self.assertEqual(report.prefix_entry_count, mode_byte)
                self.assertEqual(report.prefix_group_sizes, expected_groups)
                self.assertEqual(report.table_start_offset, table_start)
                self.assertEqual(report.event_offset, event_offset)
                self.assertEqual(report.event_count_byte, 1)

    def test_selector0_can_skip_prefix_entries_in_groups_of_four(self):
        payload, table_start, event_offset = make_valid_payload(4, 9)
        report = trace_map_event_directory(make_pack(payload), 1)
        self.assertEqual(report.mode_selector, 0)
        self.assertEqual(report.prefix_entry_count, 4)
        self.assertEqual(report.prefix_group_sizes, (4,))
        self.assertEqual(report.table_start_offset, table_start)
        self.assertEqual(report.event_offset, event_offset)
        self.assertEqual(report.event_count_byte, 9)

    def test_uses_signed_relative_cursor_adjustments(self):
        payload, _table_start, _event_offset = make_valid_payload(0)
        data = bytearray(payload)
        # First relative adjustment is +1667; second is -32446.
        # The next read is negative, so the trace must stop before it.
        data[0x92e:0x930] = bytes([0x06, 0x83])
        second_read = 0x92e + 1667 + 2
        data[second_read:second_read + 2] = bytes([0x81, 0x42])
        with self.assertRaisesRegex(MapEventDirectoryError, "cursor leaves section"):
            trace_map_event_directory(make_pack(bytes(data)), 1)

    def test_rejects_truncated_variable_prefix(self):
        payload = bytearray(0x921)
        payload[0x920] = 1  # One prefix entry claims one payload byte.
        with self.assertRaisesRegex(MapEventDirectoryError, "prefix entry 0"):
            trace_map_event_directory(make_pack(bytes(payload)), 1)

    def test_rejects_event_count_outside_section(self):
        payload, _table_start, event_offset = make_valid_payload(0)
        data = payload[:event_offset]
        with self.assertRaisesRegex(MapEventDirectoryError, "event offset"):
            trace_map_event_directory(make_pack(data), 1)


if __name__ == "__main__":
    unittest.main()
