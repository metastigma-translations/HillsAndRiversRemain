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


def make_valid_payload(control_byte=0, event_count=2, prefix_lengths=None, include_event=True):
    if prefix_lengths is None:
        prefix_lengths = [0] * control_byte
    assert len(prefix_lengths) == control_byte
    data_end = 0x59B + 4
    cursor = data_end + 1
    prefix_locations = []
    for length in prefix_lengths:
        prefix_locations.append((cursor, length))
        cursor += 1 + length
    table_start = cursor
    event_offset = table_start + 512
    payload = bytearray(event_offset + (1 if include_event else 0))
    payload[0] = ord("1")
    payload[0x597:0x59B] = bytes([1, 1, 0, 0])
    payload[data_end] = control_byte
    for offset, length in prefix_locations:
        payload[offset] = length
    if include_event:
        payload[event_offset] = event_count
    return bytes(payload), table_start, event_offset


class InspectMapEventDirectoryTests(unittest.TestCase):
    def test_mode0_without_prefix_traces_256_chained_reads(self):
        payload, table_start, event_offset = make_valid_payload(0, 11)
        report = trace_map_event_directory(make_pack(payload), 1)
        self.assertEqual(report.control_byte_unsigned, 0)
        self.assertEqual(report.control_byte_signed, 0)
        self.assertEqual(report.mode_selector, 0)
        self.assertEqual(report.prefix_byte_count, 0)
        self.assertEqual(report.prefix_group_sizes, ())
        self.assertEqual(report.table_start_offset, table_start)
        self.assertEqual(report.first_table_value_offset, table_start)
        self.assertEqual(report.first_table_value_signed, 0)
        self.assertEqual(report.initial_cursor, table_start + 2)
        self.assertEqual(len(report.fields), 256)
        self.assertEqual(report.fields[0].read_offset, table_start)
        self.assertEqual(report.fields[1].read_offset, table_start + 2)
        self.assertEqual(report.fields[-1].read_offset, event_offset - 2)
        self.assertEqual(report.cursor_after_256_fields, event_offset)
        self.assertEqual(report.event_offset, event_offset)
        self.assertEqual(report.event_count_byte, 11)

    def test_mode0_consumes_prefix_entries_in_groups_of_four(self):
        prefix = [0, 1, 0, 1]
        payload, table_start, event_offset = make_valid_payload(4, 3, prefix)
        report = trace_map_event_directory(make_pack(payload), 1)
        self.assertEqual(report.control_byte_unsigned, 4)
        self.assertEqual(report.mode_selector, 0)
        self.assertEqual(report.prefix_byte_count, 4)
        self.assertEqual(report.prefix_group_sizes, (4,))
        self.assertEqual([x.length for x in report.prefix_entries], prefix)
        self.assertEqual([x.group for x in report.prefix_entries], [0, 0, 0, 0])
        self.assertEqual(report.table_start_offset, table_start)
        self.assertEqual(report.event_offset, event_offset)
        self.assertEqual(report.event_count_byte, 3)

    def test_mode0_control_12_consumes_three_groups_of_four(self):
        payload, table_start, event_offset = make_valid_payload(12, 6)
        report = trace_map_event_directory(make_pack(payload), 1)
        self.assertEqual(report.prefix_group_sizes, (4, 4, 4))
        self.assertEqual(len(report.prefix_entries), 12)
        self.assertEqual(report.table_start_offset, table_start)
        self.assertEqual(report.event_offset, event_offset)
        self.assertEqual(report.event_count_byte, 6)

    def test_modes_one_two_and_terminating_three_use_native_group_widths(self):
        cases = (
            (5, (1, 1, 1, 1, 1)),
            (6, (2, 2, 2)),
            (3, (3,)),
        )
        for control_byte, expected_groups in cases:
            with self.subTest(control_byte=control_byte):
                payload, table_start, event_offset = make_valid_payload(
                    control_byte, 4, [0] * control_byte
                )
                report = trace_map_event_directory(make_pack(payload), 1)
                self.assertEqual(report.control_byte_unsigned, control_byte)
                self.assertEqual(report.mode_selector, control_byte & 3)
                self.assertEqual(report.prefix_group_sizes, expected_groups)
                self.assertEqual(report.table_start_offset, table_start)
                self.assertEqual(len(report.fields), 256)
                self.assertEqual(report.event_offset, event_offset)
                self.assertEqual(report.event_count_byte, 4)

    def test_mode_three_control_above_three_is_native_nonadvancing_loop(self):
        payload, _table_start, _event_offset = make_valid_payload(7, 0, [0] * 7)
        with self.assertRaisesRegex(MapEventDirectoryError, "native prefix loop resets its counter to three"):
            trace_map_event_directory(make_pack(payload), 1)

    def test_uses_signed_be16_relative_cursor_adjustments(self):
        payload, table_start, _event_offset = make_valid_payload(0, 0)
        data = bytearray(payload)
        data[table_start:table_start + 2] = struct.pack(">h", 6)
        data[table_start + 8:table_start + 10] = struct.pack(">h", -32768)
        with self.assertRaisesRegex(MapEventDirectoryError, "cursor leaves section"):
            trace_map_event_directory(make_pack(bytes(data)), 1)

    def test_rejects_truncated_variable_prefix(self):
        data_end = 0x59B + 4
        payload = bytearray(data_end + 1)
        payload[0] = ord("1")
        payload[0x597:0x59B] = bytes([1, 1, 0, 0])
        payload[data_end] = 4
        with self.assertRaisesRegex(MapEventDirectoryError, "prefix entry 0"):
            trace_map_event_directory(make_pack(bytes(payload)), 1)

    def test_rejects_event_count_outside_section(self):
        payload, _table_start, _event_offset = make_valid_payload(0, 0, include_event=False)
        with self.assertRaisesRegex(MapEventDirectoryError, "event offset"):
            trace_map_event_directory(make_pack(payload), 1)


if __name__ == "__main__":
    unittest.main()
