import importlib.util
import pathlib
import struct
import tempfile
import unittest
import zlib


ROOT = pathlib.Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "tools" / "generate_cgbi_event_text_buttons.py"
SPEC = importlib.util.spec_from_file_location("cgbi_event_text_buttons", SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(MODULE)


def png_chunk(kind: bytes, payload: bytes) -> bytes:
    return (
        struct.pack(">I", len(payload))
        + kind
        + payload
        + struct.pack(">I", zlib.crc32(kind + payload) & 0xFFFFFFFF)
    )


def make_cgbi_png(width: int, height: int, rgba: bytes) -> bytes:
    stride = width * 4
    if len(rgba) != stride * height:
        raise ValueError("unexpected RGBA fixture size")

    # The CgBI fixtures use filter 0, premultiplied BGRA, and raw DEFLATE.
    filtered = bytearray()
    for y in range(height):
        filtered.append(0)
        row = rgba[y * stride : (y + 1) * stride]
        for offset in range(0, stride, 4):
            red, green, blue, alpha = row[offset : offset + 4]
            if alpha == 0:
                red = green = blue = 0
            elif alpha != 255:
                red = (red * alpha + 127) // 255
                green = (green * alpha + 127) // 255
                blue = (blue * alpha + 127) // 255
            filtered.extend((blue, green, red, alpha))

    compressor = zlib.compressobj(level=9, wbits=-15)
    compressed = compressor.compress(bytes(filtered)) + compressor.flush()
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    return (
        b"\x89PNG\r\n\x1a\n"
        + png_chunk(b"CgBI", b"\x00\x00\x00\x00")
        + png_chunk(b"IHDR", ihdr)
        + png_chunk(b"IDAT", compressed)
        + png_chunk(b"IEND", b"")
    )


def make_standard_png(width: int, height: int, rgba: bytes) -> bytes:
    stride = width * 4
    filtered = bytearray()
    for y in range(height):
        filtered.append(0)
        filtered.extend(rgba[y * stride : (y + 1) * stride])
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    return (
        b"\\x89PNG\\r\\n\\x1a\\n"
        + png_chunk(b"IHDR", ihdr)
        + png_chunk(b"IDAT", zlib.compress(bytes(filtered), 9))
        + png_chunk(b"IEND", b"")
    )


class CgBIEventTextButtonTests(unittest.TestCase):
    def make_exact_rgba_fixture(self) -> bytes:
        pixels = bytearray()
        for index in range(128 * 64):
            # Values are chosen so 8-bit premultiply/unpremultiply is exact
            # for alpha 85/170. This checks BGRA channel order and alpha math.
            alpha = (0, 85, 170, 255)[index % 4]
            red = (index * 3) % 252
            green = ((index + 17) * 3) % 252
            blue = ((index + 53) * 3) % 252
            if alpha == 0:
                red = green = blue = 0
            pixels.extend((red, green, blue, alpha))
        return bytes(pixels)

    def test_decodes_cgbi_premultiplied_bgra_to_straight_rgba(self):
        expected = self.make_exact_rgba_fixture()
        encoded = make_cgbi_png(128, 64, expected)
        with tempfile.TemporaryDirectory() as temporary:
            source = pathlib.Path(temporary) / "button.png"
            source.write_bytes(encoded)
            width, height, actual = MODULE.decode_cgbi_rgba(source)

        self.assertEqual((width, height), (128, 64))
        self.assertEqual(actual, expected)

    def test_decodes_canonical_standard_rgba_png_without_pixel_changes(self):
        expected = self.make_exact_rgba_fixture()
        encoded = make_standard_png(128, 64, expected)
        with tempfile.TemporaryDirectory() as temporary:
            source = pathlib.Path(temporary) / "canonical.png"
            source.write_bytes(encoded)
            width, height, actual = MODULE.decode_cgbi_rgba(
                source, allow_standard_png=True
            )

        self.assertEqual((width, height), (128, 64))
        self.assertEqual(actual, expected)

    def test_rejects_non_cgbi_png(self):
        expected = self.make_exact_rgba_fixture()
        encoded = make_cgbi_png(128, 64, expected)
        # Strip the first CgBI chunk while retaining a valid PNG signature.
        length = struct.unpack_from(">I", encoded, 8)[0]
        without_cgbi = encoded[:8] + encoded[8 + 12 + length :]
        with tempfile.TemporaryDirectory() as temporary:
            source = pathlib.Path(temporary) / "ordinary.png"
            source.write_bytes(without_cgbi)
            with self.assertRaisesRegex(ValueError, "expected original Apple CgBI"):
                MODULE.decode_cgbi_rgba(source)

    def test_rejects_wrong_dimensions(self):
        encoded = make_cgbi_png(16, 16, bytes(16 * 16 * 4))
        with tempfile.TemporaryDirectory() as temporary:
            source = pathlib.Path(temporary) / "wrong-size.png"
            source.write_bytes(encoded)
            with self.assertRaisesRegex(ValueError, "expected non-interlaced 128x64"):
                MODULE.decode_cgbi_rgba(source)


if __name__ == "__main__":
    unittest.main()
