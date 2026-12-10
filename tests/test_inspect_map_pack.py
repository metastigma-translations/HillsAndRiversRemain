import struct
import unittest

from tools.inspect_map_pack import MapPackFormatError, parse_map_pack


def make_pack(sections=(b"abc", b"defg"), version=1):
    header_size = 8 + len(sections) * 4
    ends = []
    cursor = header_size
    for section in sections:
        cursor += len(section)
        ends.append(cursor)
    return (
        struct.pack(">HHI", version, len(sections), header_size)
        + struct.pack(">" + "I" * len(ends), *ends)
        + b"".join(sections)
    )


class InspectMapPackTests(unittest.TestCase):
    def test_parses_big_endian_index_and_sections(self):
        parsed = parse_map_pack(make_pack((b"abc", b"defg")))
        self.assertEqual(parsed.version, 1)
        self.assertEqual(parsed.section_count, 2)
        self.assertEqual(parsed.header_size, 16)
        self.assertEqual(
            [(x.start, x.end, x.size) for x in parsed.sections],
            [(16, 19, 3), (19, 23, 4)],
        )

    def test_rejects_wrong_header_size(self):
        data = bytearray(make_pack())
        struct.pack_into(">I", data, 4, 17)
        with self.assertRaises(MapPackFormatError):
            parse_map_pack(bytes(data))

    def test_rejects_non_monotonic_offsets(self):
        data = bytearray(make_pack())
        struct.pack_into(">I", data, 12, 17)
        with self.assertRaises(MapPackFormatError):
            parse_map_pack(bytes(data))

    def test_rejects_last_offset_not_equal_to_file_size(self):
        data = bytearray(make_pack())
        struct.pack_into(">I", data, 12, 22)
        with self.assertRaises(MapPackFormatError):
            parse_map_pack(bytes(data))

    def test_rejects_offset_beyond_end_of_file(self):
        data = bytearray(make_pack())
        struct.pack_into(">I", data, 8, len(data) + 10)
        with self.assertRaises(MapPackFormatError):
            parse_map_pack(bytes(data))


if __name__ == "__main__":
    unittest.main()
