import hashlib
import pathlib
import subprocess
import sys
import tempfile
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[1]
ASSET = ROOT / "resources" / "sdl3" / "event_text" / "window_serihu.png"
GENERATOR = ROOT / "tools" / "generate_cgbi_event_text_window.py"


class CgBIEventTextWindowTests(unittest.TestCase):
    def test_original_common_window_atlas_and_native_indicator_texels(self):
        raw = ASSET.read_bytes()
        self.assertEqual(
            hashlib.sha256(raw).hexdigest(),
            "1d6a264913c1e21c56bd9b7aff026a0b5a566955e5618feee9dab14869a0dad2",
        )

        # The source is Apple's CgBI variant; the build converter restores
        # premultiplied BGRA into straight RGBA without changing the pixels.
        import importlib.util

        decoder_path = ROOT / "tools" / "generate_cgbi_event_text_buttons.py"
        spec = importlib.util.spec_from_file_location("event_text_cgbi_decoder", decoder_path)
        self.assertIsNotNone(spec)
        self.assertIsNotNone(spec.loader)
        decoder = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(decoder)
        width, height, rgba = decoder.decode_cgbi_rgba(
            ASSET, expected_dimensions=(128, 128)
        )
        self.assertEqual((width, height), (128, 128))
        self.assertEqual(len(rgba), 128 * 128 * 4)

        # drawRight() selects source rect (112,112,16,16) for its page icon.
        alpha_pixels = sum(
            rgba[(y * width + x) * 4 + 3] != 0
            for y in range(112, 128)
            for x in range(112, 128)
        )
        self.assertEqual(alpha_pixels, 181)

    def test_build_converter_embeds_the_window_atlas(self):
        with tempfile.TemporaryDirectory() as temporary:
            output = pathlib.Path(temporary) / "event_text_window_image.hpp"
            completed = subprocess.run(
                [sys.executable, str(GENERATOR), str(ASSET), str(output)],
                check=False,
                capture_output=True,
                text=True,
            )
            self.assertEqual(completed.returncode, 0, completed.stderr)
            header = output.read_text(encoding="utf-8")
        self.assertIn("kEventTextWindowWidth = 128", header)
        self.assertIn("kEventTextWindowHeight = 128", header)
        self.assertIn("kEventTextWindowRgba", header)
        self.assertIn("0x", header)


if __name__ == "__main__":
    unittest.main()
