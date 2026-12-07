import struct
import unittest

from tools.inspect_map_event_directory import (
    MapEventDirectoryError,
    trace_mode0_event_directory,
)


def make_pack(payload):
    header_size = 12
    end = header_size + len(payload)
    return struct.pack(">HHII", 1, 1, header_size, end) + payload


def make_valid_payload(event_count=2):
    # The first of 32 groups × 8 reads is the control word at 0x920.
    # The remaining 255 signed BE16 values are read at cursor + 2.
    event_offset = 0x92e + 255 * 2
    payload = bytearray(event_offset + 1)
    payload[0x920:0x922] = struct.pack(">h", 12)
    payload[0x92e:event_offset] = bytes(255 * 2)
    payload[event_offset] = event_count
    return bytes(payload), event_offset


class InspectMapEventDirectoryTests(unittest.TestCase):
    def test_traces_256_total_reads_including_control_word(self):
        payload, event_offset = make_valid_payload(11)
        report = trace_mode0_event_directory(make_pack(payload), 1)
        self.assertEqual(report.mode_selector, 0)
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

    def test_uses_signed_relative_cursor_adjustments(self):
        payload, _ = make_valid_payload()
        data = bytearray(payload)
        # First relative adjustment is +1667; second is -32446.
        # The next cursor is negative, so the following read must fail.
        data[0x92e:0x930] = bytes([0x06, 0x83])
        second_read = 0x92e + 1667 + 2
        data[second_read:second_read + 2] = bytes([0x81, 0x42])
        with self.assertRaises(MapEventDirectoryError):
            trace_mode0_event_directory(make_pack(bytes(data)), 1)

    def test_rejects_nonzero_mode_selector(self):
        payload, _ = make_valid_payload()
        data = bytearray(payload)
        data[0x920] = 1
        with self.assertRaisesRegex(MapEventDirectoryError, "mode selector 1"):
            trace_mode0_event_directory(make_pack(bytes(data)), 1)

    def test_rejects_event_count_outside_section(self):
        payload, event_offset = make_valid_payload()
        data = payload[:event_offset]
        with self.assertRaisesRegex(MapEventDirectoryError, "outside section"):
            trace_mode0_event_directory(make_pack(data), 1)


if __name__ == "__main__":
    unittest.main()
