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
        self.assertEqual(len(result.native_scan_slots), 66)
        self.assertEqual(len(result.base_data_records), 100)

    def test_conditional_scan_uses_33_rows_and_two_slots_per_row(self):
        payload = bytearray(0x589)
        payload[0] = ord("1")
        offset = 31 + 2 * 42
        payload[offset] = 0x00
        payload[offset + 1] = 0xFF
        offset += 14
        payload[offset] = 0x02
        payload[offset + 1] = 0xFF
        result = inspect_map_record(make_pack([bytes(payload)]))
        self.assertIn(6, result.primary_scan_indices)
        self.assertIn(7, result.primary_scan_indices)
        self.assertNotIn(6, result.nonzero_scan_indices)
        self.assertIn(7, result.nonzero_scan_indices)
        self.assertEqual(len(result.primary_scan_indices), 2)
        self.assertEqual(len(result.nonzero_scan_indices), 1)
        self.assertTrue(result.native_scan_is_conditional)
        self.assertFalse(result.base_data_area_complete)
        self.assertEqual(result.base_data_records, ())

    def test_conditional_scan_rejects_reserved_values_and_missing_marker(self):
        payload = bytearray(0x589)
        payload[0] = ord("1")
        p = 31
        payload[p] = 3
        payload[p + 1] = 0xFF
        p = 31 + 14
        payload[p] = 9
        payload[p + 1] = 0xFE
        p = 31 + 42
        payload[p] = 0xFF
        payload[p + 1] = 0xFF
        result = inspect_map_record(make_pack([bytes(payload)]))
        self.assertEqual(result.primary_scan_indices, ())
        self.assertEqual(result.nonzero_scan_indices, ())

    def test_parses_100_base_records_and_10_by_10_index_coordinates(self):
        payload = bytearray(31 + 100 * 14)
        payload[0] = ord("1")
        # Record 23: byte 0 is the base-type index; byte 1 is the owner STATE_DATA index.
        offset = 31 + 23 * 14
        payload[offset:offset + 14] = bytes([
            2, 3, 0x55, 0x80, 0x7F, 5, 6, 0b10_01_11_00,
            0xFE, 0xAA, 0xFD, 0xBB, 0xFC, 0xCC
        ])
        result = inspect_map_record(make_pack([bytes(payload)]))
        record = result.base_data_records[23]
        self.assertEqual((record.base_type_index, record.owner_state_index), (2, 3))
        self.assertEqual(record.owner_slot_4_soldier_count, 0x55)
        self.assertEqual(record.neighbor_up_index, -128)
        self.assertEqual(record.neighbor_down_index, 127)
        self.assertEqual(
            (record.field_44_bits_6_7, record.field_48_bits_4_5,
             record.field_4c_bits_2_3, record.field_50_bits_0_1),
            (2, 1, 3, 0)
        )
        self.assertEqual((record.matrix_x, record.matrix_y), (3, 2))
        self.assertEqual((record.neighbor_left_index, record.neighbor_right_index), (5, 6))
        self.assertEqual(record.to_dict()["neighbor_base_indices"], {"up": -128, "down": 127, "left": 5, "right": 6})
        self.assertEqual((record.hit_test_origin_x, record.hit_test_origin_y), (720, 448))
        self.assertEqual(record.to_dict()["hit_test_rect"], {"x": 720, "y": 448, "width": 128, "height": 128})
        self.assertTrue(record.to_dict()["base_present"])
        self.assertTrue(result.base_data_area_complete)

    def test_base_record_state_index_minus_one_is_preserved(self):
        payload = bytearray(31 + 100 * 14)
        payload[0] = ord("1")
        offset = 31 + 99 * 14
        payload[offset:offset + 2] = b"\x00\xff"
        result = inspect_map_record(make_pack([bytes(payload)]))
        self.assertEqual(result.base_data_records[99].owner_state_index, -1)


    def test_base_type_sentinel_marks_empty_base_record(self):
        payload = bytearray(31 + 100 * 14)
        payload[0] = ord("1")
        offset = 31 + 8 * 14
        payload[offset] = 0xFF
        payload[offset + 1] = 0xFF
        result = inspect_map_record(make_pack([bytes(payload)]))
        record = result.base_data_records[8]
        self.assertEqual(record.base_type_index, -1)
        self.assertEqual(record.owner_state_index, -1)
        self.assertFalse(record.to_dict()["base_present"])
        self.assertEqual(record.to_dict()["hit_test_rect"]["width"], 128)

    def test_reports_failed_native_tag_check_without_rejecting_binary(self):
        payload = bytearray(80)
        payload[0] = 0x32
        result = inspect_map_record(make_pack([bytes(payload)]))
        self.assertFalse(result.tag_is_ascii_one)
        self.assertFalse(result.native_scan_area_complete)
        self.assertEqual(result.native_scan_slots, ())
        self.assertFalse(result.base_data_area_complete)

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
