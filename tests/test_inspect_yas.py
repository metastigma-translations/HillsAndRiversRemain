import struct
import unittest

from tools.inspect_yas import YasFormatError, parse_yas


def make_yas(frame_payloads=((),), *, source_width=32, source_height=32):
    names = b"\\0" * 32 + b"unit.png\\0" + b"\\0" * (32 - len(b"unit.png\\0"))
    record = struct.pack(
        "<I12h4B", 1,
        84, 37, 1, 0,
        96, 96,
        32, 32,
        source_width, source_height,
        0, 0,
        248, 248, 248, 192,
    )
    frame_data = bytearray()
    for refs in frame_payloads:
        frame_data += struct.pack("<b3sb3s", 1, b"\\0\\0\\0", len(refs), b"\\0\\0\\0")
        for ref in refs:
            frame_data += struct.pack("<I", ref)
    header = struct.pack(
        "<8I", int.from_bytes(b"YAS\\0", "little"), 1, 0,
        len(frame_payloads), 0x20, len(names), len(record), len(frame_data)
    )
    return header + names + record + frame_data


class InspectYasTests(unittest.TestCase):
    def test_parses_sections_frames_and_texture_geometry(self):
        parsed = parse_yas(make_yas(((0,), ())))
        rec = parsed.texture_records[0]
        self.assertEqual(parsed.version_field, 1)
        self.assertEqual(parsed.frame_count, 2)
        self.assertEqual(parsed.names, ("", "unit.png"))
        self.assertEqual(rec.name, "unit.png")
        self.assertEqual((rec.draw_x, rec.draw_y, rec.draw_width, rec.draw_height), (84, 37, 96, 96))
        self.assertEqual((rec.source_x, rec.source_y, rec.source_width_signed, rec.source_height_signed), (32, 32, 32, 32))
        self.assertEqual(rec.draw_modulation_byte, 192)
        self.assertEqual(rec.to_dict()["draw_rgba_modulation"], [192, 192, 192, 192])
        self.assertEqual(parsed.frames[0].texture_record_indices, (0,))

    def test_negative_source_dimensions_preserve_flip_signals(self):
        rec = parse_yas(make_yas(((0,),), source_width=-96, source_height=-48)).texture_records[0]
        obj = rec.to_dict()
        self.assertEqual(obj["source_rect_pixels"], {"x": 32, "y": 32, "width": 96, "height": 48})
        self.assertTrue(obj["negative_source_width_forces_horizontal_flip"])
        self.assertTrue(obj["negative_source_height_sets_vertical_flip"])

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
