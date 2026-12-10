import struct
import unittest

from tools.inspect_map_events import MapEventFormatError, inspect_map_events, parse_map_event_payload


def make_event(fixed_record, nested):
    assert len(fixed_record) == 30
    body = bytearray(fixed_record)
    body += struct.pack(">h", len(nested))
    for marker, payload in nested:
        body.append(marker)
        body += struct.pack("b", len(payload))
        body += payload
    return bytes(body)


class InspectMapEventsTests(unittest.TestCase):
    def test_parses_two_fixed_events_and_nested_string_records(self):
        fixed0 = bytes([0, 3]) + bytes(28)
        fixed1 = bytes([1, 5]) + bytes(28)
        body = make_event(fixed0, [(0x1C, b"abc"), (0x29, b"")])
        body += make_event(fixed1, [(0x07, b"xyz12")])
        section = bytes([2]) + body
        parsed = parse_map_event_payload(section, 0)
        self.assertEqual(parsed.event_count, 2)
        self.assertEqual(len(parsed.events), 2)
        self.assertEqual(parsed.events[0].event_type_signed, 3)
        self.assertEqual(parsed.events[0].nested_string_count, 2)
        self.assertEqual(parsed.events[0].nested_strings[0].marker_byte, 0x1C)
        self.assertEqual(parsed.events[0].nested_strings[0].payload_hex, b"abc".hex())
        self.assertEqual(parsed.events[0].nested_strings[0].signed_length, 3)
        self.assertEqual(parsed.events[0].nested_strings[1].payload_hex, "")
        self.assertEqual(parsed.events[1].event_type_signed, 5)
        self.assertEqual(parsed.trailing_bytes, 0)
        self.assertEqual(parsed.trailing_data_hex, "")

    def test_zero_event_count_leaves_payload_unconsumed(self):
        section = bytes([0]) + bytes(10)
        parsed = parse_map_event_payload(section, 0)
        self.assertEqual(parsed.event_count, 0)
        self.assertEqual(parsed.events, ())
        self.assertEqual(parsed.consumed_end_offset, 1)
        self.assertEqual(parsed.trailing_bytes, 10)
        self.assertEqual(parsed.trailing_data_hex, bytes(10).hex())


    def test_inspection_exposes_control_prefix_metadata_and_tail(self):
        data_end = 0x59B + 4
        table_start = data_end + 1
        event_offset = table_start + 512
        section = bytearray(event_offset + 1 + 4)
        section[0x597:0x59B] = bytes([1, 1, 0, 0])
        section[data_end] = 0
        section[event_offset] = 0
        section[event_offset + 1:] = bytes.fromhex("aabbccdd")
        pack = struct.pack(">HHII", 1, 1, 12, 12 + len(section)) + section

        meta, payload = inspect_map_events(pack, 1)
        self.assertEqual(meta["control_byte_unsigned"], 0)
        self.assertEqual(meta["mode_selector"], 0)
        self.assertEqual(meta["prefix_byte_count"], 0)
        self.assertEqual(meta["prefix_group_sizes"], [])
        self.assertEqual(meta["table_start_offset"], table_start)
        self.assertEqual(meta["event_count_offset"], event_offset)
        self.assertEqual(payload.event_count, 0)
        self.assertEqual(payload.trailing_data_hex, "aabbccdd")

    def test_rejects_negative_nested_count(self):
        section = bytes([1]) + bytes(30) + struct.pack(">h", -1)
        with self.assertRaisesRegex(MapEventFormatError, "negative nested-string count"):
            parse_map_event_payload(section, 0)

    def test_rejects_negative_nested_length(self):
        section = bytes([1]) + bytes(30) + struct.pack(">h", 1) + bytes([0x1C, 0xFF])
        with self.assertRaisesRegex(MapEventFormatError, "negative signed length"):
            parse_map_event_payload(section, 0)

    def test_rejects_truncated_fixed_record(self):
        section = bytes([1]) + bytes(31)
        with self.assertRaisesRegex(MapEventFormatError, "fixed record/count overruns"):
            parse_map_event_payload(section, 0)

    def test_rejects_truncated_nested_payload(self):
        section = bytes([1]) + bytes(30) + struct.pack(">h", 1) + bytes([0x05, 0x03, 0x41])
        with self.assertRaisesRegex(MapEventFormatError, "payload ends"):
            parse_map_event_payload(section, 0)

    def test_rejects_event_count_offset_outside_section(self):
        with self.assertRaisesRegex(MapEventFormatError, "outside section"):
            parse_map_event_payload(bytes(4), 4)


if __name__ == "__main__":
    unittest.main()
