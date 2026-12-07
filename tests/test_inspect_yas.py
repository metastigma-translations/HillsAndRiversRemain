import struct
import unittest

from tools.inspect_yas import YasFormatError, parse_yas


def make_yas(frame_payloads=((),)):
    names = b"\0" * 32 + b"unit.png\0" + b"\0" * (32 - len(b"unit.png\0"))
    texture_record = struct.pack("<I", 1) + bytes(28)
    frame_data = bytearray()
    for refs in frame_payloads:
        frame_data += struct.pack("<b3sb3s", 1, b"\0\0\0", len(refs), b"\0\0\0")
        for ref in refs:
            frame_data += struct.pack("<I", ref)
    header = struct.pack(
        "<8I",
        int.from_bytes(b"YAS\0", "little"),
        1,
        0,
        len(frame_payloads),
        0x20,
        len(names),
        len(texture_record),
        len(frame_data),
    )
    return header + names + texture_record + frame_data


class InspectYasTests(unittest.TestCase):
    def test_parses_sections_and_frame_references(self):
        parsed = parse_yas(make_yas(((0,), ())))
        self.assertEqual(parsed.version_field, 1)
        self.assertEqual(parsed.frame_count, 2)
        self.assertEqual(parsed.names, ("", "unit.png"))
        self.assertEqual(parsed.texture_records[0].name, "unit.png")
        self.assertEqual(parsed.frames[0].duration_ticks, 1)
        self.assertEqual(parsed.frames[0].texture_record_indices, (0,))
        self.assertEqual(parsed.frames[1].texture_record_indices, ())

    def test_rejects_bad_section_boundary(self):
        data = bytearray(make_yas())
        struct.pack_into("<I", data, 0x1C, 100)
        with self.assertRaises(YasFormatError):
            parse_yas(bytes(data))

    def test_rejects_texture_name_index_out_of_range(self):
        data = bytearray(make_yas())
        struct.pack_into("<I", data, 0x20 + 64, 99)
        with self.assertRaises(YasFormatError):
            parse_yas(bytes(data))

    def test_rejects_frame_texture_reference_out_of_range(self):
        with self.assertRaises(YasFormatError):
            parse_yas(make_yas(((7,),)))

    def test_rejects_partial_frame_record(self):
        data = bytearray(make_yas(((0,),)))
        del data[-1]
        with self.assertRaises(YasFormatError):
            parse_yas(bytes(data))


if __name__ == "__main__":
    unittest.main()
