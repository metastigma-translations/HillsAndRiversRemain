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



def make_cgbi_png(width: int, height: int, premultiplied_rgba: bytes) -> bytes:
    stride = width * 4
    if len(premultiplied_rgba) != stride * height:
        raise ValueError("unexpected premultiplied RGBA fixture size")
    filtered = bytearray()
    for y in range(height):
        filtered.append(0)
        row = premultiplied_rgba[y * stride : (y + 1) * stride]
        for offset in range(0, stride, 4):
            red, green, blue, alpha = row[offset : offset + 4]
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

        for filename in ("cannon_001.png", "effect_001.png", "effect_003.png", "base_flash.png", "effect_002.png", "effect_004.png", "sound_seekbar.png"):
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


    def test_cgbi_atlas_is_embedded_without_unpremultiplying(self):
        premultiplied = bytes((40, 20, 10, 128, 9, 17, 25, 255))
        with tempfile.TemporaryDirectory() as temporary:
            source = pathlib.Path(temporary) / "atlases"
            source.mkdir()
            (source / "cannon_001.png").write_bytes(
                make_cgbi_png(2, 1, premultiplied)
            )
            output = pathlib.Path(temporary) / "yas_atlas_images.hpp"
            MODULE.generate_header(source, output)
            generated = output.read_text(encoding="utf-8")

        self.assertIn("0x28, 0x14, 0x0A, 0x80", generated)
        self.assertIn("0x09, 0x11, 0x19, 0xFF", generated)

    def test_original_companion_repository_atlases_are_checked_in_and_decodable(self):
        resource_dir = ROOT / "resources" / "sdl3" / "yas_atlases"
        expected = {
            "cannon_001.png": (256, 128),
            "effect_001.png": (512, 256),
            "effect_003.png": (512, 256),
            "base_flash.png": (512, 256),
            "effect_002.png": (512, 256),
            "effect_004.png": (512, 256),
            "sound_seekbar.png": (64, 64),
        }
        expected_hashes = {
            "base_flash.png": "50142adaccfd79dcc3eb137132812b7ecd061470c1183bf9db7fae772d1549cc",
            "effect_002.png": "4e53f5fa1a966994f2631395ae27d3442620dadce8355ce92357777054b319dd",
            "effect_004.png": "b97a782bd84e4fe7784d2941b6bace99af30f4b6101f076a6199755f0aa140bf",
            "sound_seekbar.png": "ed7bd421d47451ea643d8ac44afef92390c40c83e75b94ddd6f4c580f5b87e64",
        }
        for filename, dimensions in expected.items():
            path = resource_dir / filename
            self.assertTrue(path.is_file(), f"missing original atlas {filename}")
            if filename in expected_hashes:
                import hashlib
                self.assertEqual(
                    hashlib.sha256(path.read_bytes()).hexdigest(),
                    expected_hashes[filename],
                    filename,
                )
            width, height, pixels = MODULE.decode_cgbi_rgba(
                path,
                allow_standard_png=True,
                expected_dimensions=None,
                premultiplied_output=True,
            )
            self.assertEqual((width, height), dimensions, filename)
            self.assertEqual(len(pixels), width * height * 4, filename)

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
