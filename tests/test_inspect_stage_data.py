import unittest

from tools.inspect_stage_data import (
    PARSED_DATA_SIZE,
    RUNTIME_STAGE_SIZE,
    STAGE_RECORD_SIZE,
    StageDataFormatError,
    parse_stage_data,
)


class InspectStageDataTests(unittest.TestCase):
    def test_decodes_native_disk_order_and_signed_values(self):
        # Three general bytes followed by three five-value item arrays.
        first = bytes([
            0xFF, 0x02, 0x80,
            0x01, 0xFF, 0x03, 0x04, 0x05,
            0x06, 0x07, 0x08, 0x09, 0x0A,
            0x0B, 0x0C, 0x0D, 0x0E, 0x0F,
        ])
        data = first + bytes(PARSED_DATA_SIZE - STAGE_RECORD_SIZE)
        parsed = parse_stage_data(data)
        record = parsed.records[0]

        self.assertEqual(len(parsed.records), 10)
        self.assertEqual(record.file_offset, 0)
        self.assertEqual(record.general_values_s8, (-1, 2, -128))
        self.assertEqual(
            [state.state_selector for state in record.states], [1, 2, 3]
        )
        self.assertEqual([state.general_value_s8 for state in record.states], [-1, 2, -128])
        self.assertEqual(record.states[0].item_values_s8, (1, -1, 3, 4, 5))
        self.assertEqual(record.states[1].item_values_s8, (6, 7, 8, 9, 10))
        self.assertEqual(record.states[2].item_values_s8, (11, 12, 13, 14, 15))

    def test_preserves_opaque_tail_without_interpreting_it(self):
        tail = bytes.fromhex("001122ff8042")
        parsed = parse_stage_data(bytes(PARSED_DATA_SIZE) + tail)
        self.assertEqual(parsed.trailing_data, tail)
        self.assertEqual(parsed.to_dict()["trailing_data_hex"], tail.hex())

    def test_runtime_layout_expands_to_three_24_byte_records_per_stage(self):
        parsed = parse_stage_data(bytes(PARSED_DATA_SIZE))
        self.assertEqual(STAGE_RECORD_SIZE, 18)
        self.assertEqual(RUNTIME_STAGE_SIZE, 72)
        self.assertEqual(parsed.to_dict()["runtime_expanded_size"], 720)

    def test_rejects_file_shorter_than_native_read_prefix(self):
        with self.assertRaisesRegex(StageDataFormatError, "reads at least 180 bytes"):
            parse_stage_data(bytes(PARSED_DATA_SIZE - 1))


if __name__ == "__main__":
    unittest.main()
