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
    def test_extracts_native_confirmed_prefix_fields(self):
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

    def test_parses_base_owner_links_and_directional_fields(self):
        payload = bytearray(31 + 100 * 14)
        payload[0] = ord("1")
        offset = 31 + 23 * 14
        payload[offset:offset + 14] = bytes([
            2, 3, 0x55, 0x80, 0x7F, 5, 6, 0b10_01_11_00,
            0xFE, 0xAA, 0x02, 0x28, 0xFF, 0x05
        ])
        result = inspect_map_record(make_pack([bytes(payload)]))
        record = result.base_data_records[23]
        self.assertEqual((record.base_type_index, record.owner_state_index), (2, 3))
        self.assertEqual(record.neutral_soldier_count, 0x55)
        self.assertEqual(
            (record.neighbor_base_index_dir_0, record.neighbor_base_index_dir_1,
             record.neighbor_base_index_dir_2, record.neighbor_base_index_dir_3),
            (-128, 127, 5, 6)
        )
        self.assertEqual(
            (record.passability_rule_dir_0, record.passability_rule_dir_1,
             record.passability_rule_dir_2, record.passability_rule_dir_3),
            (2, 1, 3, 0)
        )
        self.assertEqual(record.passability_rule_bits, 0b10_01_11_00)
        self.assertEqual(
            (record.item_drop_code_0_s8, record.item_drop_code_1_s8, record.item_drop_code_2_s8),
            (-2, 2, -1)
        )
        self.assertEqual(
            (record.item_drop_threshold_0_u8, record.item_drop_threshold_1_u8,
             record.item_drop_threshold_2_u8),
            (0xAA, 0x28, 0x05)
        )
        self.assertEqual((record.matrix_x, record.matrix_y), (3, 2))
        self.assertEqual(record.to_dict()["neighbor_base_indices"], {
            "dir_0": -128, "dir_1": 127, "dir_2": 5, "dir_3": 6
        })
        self.assertEqual((record.hit_test_origin_x, record.hit_test_origin_y), (720, 448))
        self.assertEqual(record.to_dict()["hit_test_rect"], {
            "x": 720, "y": 448, "width": 128, "height": 128
        })
        self.assertTrue(record.to_dict()["base_present"])
        self.assertTrue(result.base_data_area_complete)

    def test_base_record_summary_checks_graph_targets_and_rules(self):
        payload = bytearray([0xFF] * (31 + 100 * 14))
        payload[0] = ord("1")
        # Two occupied records with one reciprocal link pair.
        a = 31 + 3 * 14
        b = 31 + 4 * 14
        payload[a:a + 14] = bytes([0, 0xFF, 5, 4, 0xFF, 0xFF, 0xFF, 0b01_10_11_00] + [0] * 6)
        payload[b:b + 14] = bytes([0, 0xFF, 5, 0xFF, 3, 0xFF, 0xFF, 0] + [0] * 6)
        result = inspect_map_record(make_pack([bytes(payload)]))
        summary = result.to_dict()["base_data_summary"]
        self.assertEqual(summary["occupied_count"], 2)
        self.assertEqual(summary["neighbor_link_count"], 2)
        self.assertEqual(summary["neighbor_link_counts_by_direction"], {
            "0": 1, "1": 1, "2": 0, "3": 0
        })
        self.assertEqual(summary["distinct_undirected_neighbor_pairs"], 1)
        self.assertEqual(summary["invalid_neighbor_targets"], [])
        self.assertEqual(summary["nonreciprocal_neighbor_links"], [])
        self.assertEqual(summary["passability_rule_counts"], {
            "0": 5, "1": 1, "2": 1, "3": 1
        })

    def test_empty_base_sentinel_and_neutral_owner_are_preserved(self):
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

    def test_base_data_area_is_bounded(self):
        payload = bytearray(31 + 100 * 14 - 1)
        payload[0] = ord("1")
        result = inspect_map_record(make_pack([bytes(payload)]))
        self.assertFalse(result.base_data_area_complete)
        self.assertEqual(result.base_data_records, ())

    def test_trailing_extent_bytes_define_skipped_two_table_span(self):
        payload = bytearray(0x59B + 4 * 6 + 4)
        payload[0] = ord("1")
        payload[0x597] = 2
        payload[0x598] = 3
        payload[0x599] = 0xFE
        payload[0x59A] = 1
        payload[0x59B + 4 * 6] = 0xFE
        payload[0x59B + 4 * 6 + 1] = 0x06
        payload[0x59B + 4 * 6 + 2] = 0x07
        result = inspect_map_record(make_pack([bytes(payload)]))
        self.assertEqual((result.grid_dimension_0, result.grid_dimension_1), (2, 3))
        self.assertEqual(result.grid_entry_count, 6)
        self.assertEqual(result.grid_data_start, 0x59B)
        self.assertEqual(result.grid_data_bytes, 24)
        self.assertEqual(result.post_grid_control_offset, 0x5B3)
        self.assertEqual(result.post_grid_control_byte, 0xFE)
        self.assertEqual(result.post_grid_mode_selector, 2)
        self.assertEqual(result.post_grid_payload_offset, 0x5B4)
        self.assertEqual(result.post_grid_first_word_be, 0x0607)
        self.assertEqual(result.section_byte_599_s8, -2)
        self.assertTrue(result.section_byte_59a_flag)

    def test_real_world_15_by_15_extent_layout(self):
        payload = bytearray(0x59B + 4 * 225 + 3)
        payload[0] = ord("1")
        payload[0x597:0x59B] = bytes([15, 15, 8, 0])
        payload[0x59B + 4 * 225] = 0x05
        payload[0x59B + 4 * 225 + 1] = 0x00
        payload[0x59B + 4 * 225 + 2] = 0x0C
        result = inspect_map_record(make_pack([bytes(payload)]))
        self.assertEqual(result.grid_entry_count, 225)
        self.assertEqual(result.grid_data_bytes, 900)
        self.assertEqual(result.post_grid_control_offset, 0x91F)
        self.assertEqual(result.post_grid_control_byte, 0x05)
        self.assertEqual(result.post_grid_mode_selector, 1)
        self.assertEqual(result.post_grid_payload_offset, 0x920)
        self.assertEqual(result.post_grid_first_word_be, 0x000C)

    def test_mode_zero_cursor_consumes_four_prefix_bytes_then_256_signed_be16_values(self):
        data_end = 0x59B + 4
        payload = bytearray(data_end + 1 + 6 + 512)
        payload[0] = ord("1")
        payload[0x597:0x59B] = bytes([1, 1, 0, 0])
        payload[data_end] = 4
        payload[data_end + 1:data_end + 5] = bytes([0, 1, 0, 1])
        result = inspect_map_record(make_pack([bytes(payload)]))
        self.assertEqual(result.post_grid_control_offset, data_end)
        self.assertEqual(result.post_grid_control_byte, 4)
        self.assertEqual(result.post_grid_mode_selector, 0)
        self.assertEqual(result.mode0_cursor_status, "complete")
        self.assertEqual(result.mode0_prefix_byte_count, 4)
        self.assertEqual(result.mode0_fixed_read_count, 256)
        self.assertEqual(result.mode0_final_cursor, data_end + 1 + 6 + 512)
        self.assertIsNone(result.mode0_first_oob_offset)

    def test_failed_tag_is_reported_without_rejecting_binary(self):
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
