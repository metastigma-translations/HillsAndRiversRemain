import hashlib
import importlib.util
import pathlib
import subprocess
import sys
import tempfile
import unittest
import zipfile
import zlib


ROOT = pathlib.Path(__file__).resolve().parents[1]
ASSET = ROOT / "resources" / "sdl3" / "event_text" / "freemap_faces.zip"
GENERATOR = ROOT / "tools" / "generate_cgbi_event_text_faces.py"
DECODER_PATH = ROOT / "tools" / "generate_cgbi_event_text_buttons.py"

FACE_ASSETS = (
    (0, "freemap_face_alan.png", 0xF18A172A),
    (1, "freemap_face_dean.png", 0xAFE17A78),
    (2, "freemap_face_claude.png", 0xF4C6F6DD),
    (3, "freemap_face_viola.png", 0x5B8FFC12),
    (4, "freemap_face_damon.png", 0x43DB5D04),
    (5, "freemap_face_saki.png", 0xCEB2B834),
    (6, "freemap_face_zelgius.png", 0xD2DA790D),
)


def load_decoder():
    spec = importlib.util.spec_from_file_location("event_text_face_decoder", DECODER_PATH)
    if spec is None or spec.loader is None:
        raise RuntimeError("could not load the shared CgBI decoder")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class CgBIEventTextFacesTests(unittest.TestCase):
    def test_all_seven_original_portraits_extract_and_decode(self):
        decoder = load_decoder()
        with zipfile.ZipFile(ASSET, "r") as archive:
            self.assertEqual(len(archive.namelist()), 7)
            for _face_id, filename, expected_crc in FACE_ASSETS:
                info = archive.getinfo(filename)
                self.assertEqual(info.CRC, expected_crc, filename)
                png_bytes = archive.read(filename)
                self.assertEqual(zlib.crc32(png_bytes) & 0xFFFFFFFF, expected_crc)
                with tempfile.TemporaryDirectory() as temporary:
                    png_path = pathlib.Path(temporary) / filename
                    png_path.write_bytes(png_bytes)
                    width, height, rgba = decoder.decode_cgbi_rgba(
                        png_path, allow_standard_png=True, expected_dimensions=None
                    )
                self.assertGreater(width, 0, filename)
                self.assertGreater(height, 0, filename)
                self.assertEqual(len(rgba), width * height * 4, filename)

    def test_build_converter_generates_the_native_name_id_order(self):
        with tempfile.TemporaryDirectory() as temporary:
            output = pathlib.Path(temporary) / "event_text_face_images.hpp"
            completed = subprocess.run(
                [sys.executable, str(GENERATOR), str(ASSET), str(output)],
                check=False,
                capture_output=True,
                text=True,
            )
            self.assertEqual(completed.returncode, 0, completed.stderr)
            header = output.read_text(encoding="utf-8")
        self.assertIn("kEventTextFaceCount = 7u", header)
        for face_id, filename, _crc in FACE_ASSETS:
            self.assertIn(f"kEventTextFace{face_id}Rgba", header)
            self.assertIn(filename.split("_")[-1].split(".")[0], header)
            self.assertIn(
                f"// Native name ID {face_id}: {filename}\n", header
            )


if __name__ == "__main__":
    unittest.main()
