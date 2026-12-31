import importlib.util
import pathlib
import tempfile
import unittest
import zipfile


ROOT = pathlib.Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "tools" / "prepare_free_map_resources.py"
SPEC = importlib.util.spec_from_file_location("prepare_free_map_resources", SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(MODULE)


class PrepareFreeMapResourcesTests(unittest.TestCase):
    def make_source_app(self, root: pathlib.Path) -> pathlib.Path:
        app = root / "Original.app"
        app.mkdir()

        with zipfile.ZipFile(app / "dat.zip", "w", compression=zipfile.ZIP_LZMA) as archive:
            archive.writestr("freemap.dat", b"free-map-fixture")
        with zipfile.ZipFile(app / "yas.zip", "w", compression=zipfile.ZIP_LZMA) as archive:
            for name in (
                "c_tar_001.yas", "c_sho_001.yas", "c_hit_001.yas",
                "c_hit_002.yas", "e_sodo_001.yas", "e_jiwa_001.yas",
                "e_jien_001.yas",
            ):
                archive.writestr(name, b"YAS\0fixture")
        png = b"\x89PNG\r\n\x1a\nfixture"
        with zipfile.ZipFile(app / "png.zip", "w", compression=zipfile.ZIP_STORED) as archive:
            for name in ("cannon_001.png", "effect_001.png", "effect_003.png"):
                archive.writestr(name, png)
        with zipfile.ZipFile(app / "English.lproj.zip", "w", compression=zipfile.ZIP_DEFLATED) as archive:
            archive.writestr("English.lproj/Game.strings", b"localized-game-fixture")
        return app

    def test_extracts_all_four_original_archive_families(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            app = self.make_source_app(root)
            output = root / "prepared"
            manifest = MODULE.prepare_free_map_resources(app, output)

            self.assertEqual(manifest["extracted_file_count"], 12)
            self.assertEqual((output / "freemap.dat").read_bytes(), b"free-map-fixture")
            self.assertEqual(
                (output / "English.lproj" / "Game.strings").read_bytes(),
                b"localized-game-fixture",
            )
            self.assertTrue((output / "cannon_001.png").is_file())
            self.assertTrue((output / "resource_manifest.json").is_file())
            self.assertTrue((output / "RUN_VIEWER.txt").is_file())

    def test_rejects_zip_path_traversal(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            app = self.make_source_app(root)
            with zipfile.ZipFile(app / "png.zip", "w") as archive:
                archive.writestr("../outside.txt", b"escape")
            output = root / "prepared"

            with self.assertRaisesRegex(ValueError, "unsafe ZIP member path"):
                MODULE.prepare_free_map_resources(app, output)
            self.assertFalse((root / "outside.txt").exists())

    def test_refuses_to_overwrite_existing_files_without_flag(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            app = self.make_source_app(root)
            output = root / "prepared"
            output.mkdir()
            (output / "freemap.dat").write_bytes(b"existing")

            with self.assertRaisesRegex(FileExistsError, "already exists"):
                MODULE.prepare_free_map_resources(app, output)
            self.assertEqual((output / "freemap.dat").read_bytes(), b"existing")

    def test_missing_original_archive_is_reported(self):
        with tempfile.TemporaryDirectory() as temporary:
            app = pathlib.Path(temporary) / "Original.app"
            app.mkdir()
            with self.assertRaisesRegex(ValueError, "missing required original archives"):
                MODULE.prepare_free_map_resources(app, pathlib.Path(temporary) / "out")


if __name__ == "__main__":
    unittest.main()
