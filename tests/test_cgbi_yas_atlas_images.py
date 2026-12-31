import importlib.util
import pathlib
import struct
import sys
import tempfile
import unittest
import zlib


ROOT = pathlib.Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools"
sys.path.insert(0, str(TOOLS))

GENERATOR = TOOLS / "generate_cgbi_yas_atlas_images.py"
SPEC = importlib.util.spec_from_file_location("yas_atlas_images", GENERATOR)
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


def make_standard_png(width: int, height: int, rgba: bytes) -> bytes:
    stride = width * 4
    if len(rgba) != stride * height:
        raise ValueError("unexpected RGBA fixture size")
    filtered = bytearray()
    for y in range(height):
        filtered.append(0)
        filtered.extend(rgba[y * stride : (y + 1) * stride])
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    return (
        b"\x89PNG\r\n\x1a\n"
        + png_chunk(b"IHDR", ihdr)
        + png_chunk(b"IDAT", zlib.compress(bytes(filtered), 9))
        + png_chunk(b"IEND", b"")
    )


class YasAtlasImageGeneratorTests(unittest.TestCase):
    def test_missing_original_atlases_generate_null_views(self):
        with tempfile.TemporaryDirectory() as temporary:
            source = pathlib.Path(temporary) / "atlases"
            source.mkdir()
            output = pathlib.Path(temporary) / "generated" / "yas_atlas_images.hpp"
            MODULE.generate_header(source, output)
            generated = output.read_text(encoding="utf-8")

        for filename in ("cannon_001.png", "effect_001.png", "effect_003.png"):
            self.assertIn(f'{{"{filename}", 0, 0, nullptr, 0u}}', generated)
        self.assertIn("kYasAtlasImages", generated)

    def test_standard_png_is_embedded_as_premultiplied_rgba(self):
        rgba = bytes((200, 100, 50, 128, 12, 34, 56, 255))
        expected_premultiplied = bytes((100, 50, 25, 128, 12, 34, 56, 255))
        with tempfile.TemporaryDirectory() as temporary:
            source = pathlib.Path(temporary) / "atlases"
            source.mkdir()
            (source / "cannon_001.png").write_bytes(
                make_standard_png(2, 1, rgba)
            )
            output = pathlib.Path(temporary) / "yas_atlas_images.hpp"
            MODULE.generate_header(source, output)
            generated = output.read_text(encoding="utf-8")

        self.assertIn("kCannon001Rgba", generated)
        self.assertIn("0x64, 0x32, 0x19, 0x80", generated)
        self.assertIn('{"cannon_001.png", 2, 1, kCannon001Rgba.data()', generated)
        self.assertIn('{"effect_001.png", 0, 0, nullptr, 0u}', generated)
        self.assertEqual(len(expected_premultiplied), 8)

    def test_malformed_present_atlas_fails_generation(self):
        with tempfile.TemporaryDirectory() as temporary:
            source = pathlib.Path(temporary) / "atlases"
            source.mkdir()
            (source / "effect_003.png").write_bytes(b"not a PNG")
            output = pathlib.Path(temporary) / "yas_atlas_images.hpp"
            with self.assertRaisesRegex(ValueError, "invalid PNG signature"):
                MODULE.generate_header(source, output)


if __name__ == "__main__":
    unittest.main()
