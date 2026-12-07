import struct
import unittest

from tools.inspect_map_record import inspect_map_record
from tools.inspect_map_pack import MapPackFormatError


def make_pack(section_payloads):
    count = len(section_payloads)
    header_size = 8 + count * 4
    ends = []
    pos = header_size
    for payload in section_payloads:
        pos += len(payload)
        ends.append(pos)
    return (
        struct.pack(">HHI", 1, count, header_size)
        + struct.pack(">" + "I" * count, *ends)
        + b"".join(section_payloads)
    )


class InspectMapRecordTests(unittest.TestCase):
    def test_extracts_only_native_confirmed_prefix_fields(self):
        payload = bytearray(1600)
        payload[0] = ord("1")
        payload[15] = 0xA1
        payload[25:31] = bytes([0x10, 0x20, 0x30, 0x40, 0x50, 0x60])
        result = inspect_map_record(make_pack([bytes(payload)]))
        self.assertTrue(result.tag_is_ascii_one)
        self.assertEqual(result.byte_15, 0xA1)
        self.assertEqual(result.state_data_bytes_25_to_28, (0x10, 0x20, 0x30, 0x40))
        self.assertEqual(result.byte_29, 0x50)
        self.assertEqual(result.byte_30, 0x60)
        self.assertEqual(result.bytes_31_to_0x588_length, 1417 - 31)

    def test_reports_failed_native_tag_check_without_rejecting_binary(self):
        payload = bytearray(80)
        payload[0] = 0x32
        result = inspect_map_record(make_pack([bytes(payload)]))
        self.assertFalse(result.tag_is_ascii_one)

    def test_selects_second_section_using_one_based_number(self):
        result = inspect_map_record(make_pack([b"1" + bytes(40), b"2" + bytes(60)]), 2)
        self.assertEqual(result.section_number, 2)
        self.assertEqual(result.tag_byte, ord("2"))

    def test_rejects_out_of_range_section(self):
        with self.assertRaises(MapPackFormatError):
            inspect_map_record(make_pack([b"1" + bytes(40)]), 2)

    def test_rejects_short_section(self):
        with self.assertRaises(MapPackFormatError):
            inspect_map_record(make_pack([b"1" + bytes(20)]))


if __name__ == "__main__":
    unittest.main()
