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
        app = root / "Payload" / "国破れて山河.app"
        app.mkdir(parents=True)

        with zipfile.ZipFile(
            app / "dat.zip", "w", compression=zipfile.ZIP_LZMA
        ) as archive:
            archive.writestr("freemap.dat", b"free-map-fixture")
            archive.writestr("map.dat", b"map-fixture")

        with zipfile.ZipFile(
            app / "yas.zip", "w", compression=zipfile.ZIP_LZMA
        ) as archive:
            for name in MODULE.YAS_FILES:
                archive.writestr(name, b"YAS\0fixture")

        png = b"\x89PNG\r\n\x1a\nfixture"
        with zipfile.ZipFile(
            app / "png.zip", "w", compression=zipfile.ZIP_STORED
        ) as archive:
            for name in MODULE.PNG_FILES:
                archive.writestr(name, png)

        with zipfile.ZipFile(
            app / "English.lproj.zip", "w", compression=zipfile.ZIP_DEFLATED
        ) as archive:
            for name in MODULE.ENGLISH_FILES:
                archive.writestr(
                    "English.lproj/" + name,
                    ("localized:" + name).encode("ascii"),
                )

        return app

    def test_extracts_members_at_archive_parent_and_preserves_folder_prefixes(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            app = self.make_source_app(root)
            output = root / "HRR-FreeMapResources"

            manifest = MODULE.prepare_free_map_resources(app, output)

            # dat.zip: 2 files; yas.zip: 7; png.zip: 3; English: 8.
            self.assertEqual(len(manifest["archives_extracted"]), 4)
            self.assertEqual(manifest["extracted_file_count"], 20)
            self.assertEqual((output / "freemap.dat").read_bytes(), b"free-map-fixture")
            self.assertEqual((output / "map.dat").read_bytes(), b"map-fixture")
            self.assertEqual((output / "cannon_001.png").read_bytes(), bytes([137, 80, 78, 71, 13, 10, 26, 10]) + b"fixture")
            self.assertEqual((output / "c_hit_001.yas").read_bytes(), b"YAS\0fixture")
            self.assertEqual(
                (output / "English.lproj" / "Game.strings").read_bytes(),
                b"localized:Game.strings",
            )
            self.assertEqual(
                (output / "English.lproj" / "FreeTxt30.strings").read_bytes(),
                b"localized:FreeTxt30.strings",
            )
            self.assertTrue((output / "resource_manifest.json").is_file())
            self.assertTrue((output / "RUN_VIEWER.txt").is_file())
            self.assertTrue((output / "RUN_VIEWER.bat").is_file())

            batch = (output / "RUN_VIEWER.bat").read_text(encoding="utf-8")
            self.assertIn("DisableDelayedExpansion", batch)
            self.assertIn('"%VIEWER%" --section "%SECTION%"', batch)
            self.assertNotIn("--resources", batch)

    def test_rejects_zip_path_traversal(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            app = self.make_source_app(root)
            with zipfile.ZipFile(app / "png.zip", "w") as archive:
                archive.writestr("../outside.txt", b"escape")

            with self.assertRaisesRegex(ValueError, "unsafe ZIP member path"):
                MODULE.prepare_free_map_resources(app, root / "prepared")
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

    def test_overwrite_refreshes_existing_extracted_files(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            app = self.make_source_app(root)
            output = root / "prepared"
            output.mkdir()
            (output / "freemap.dat").write_bytes(b"old")

            MODULE.prepare_free_map_resources(app, output, overwrite=True)
            self.assertEqual((output / "freemap.dat").read_bytes(), b"free-map-fixture")

    def test_missing_source_archive_is_reported(self):
        with tempfile.TemporaryDirectory() as temporary:
            app = pathlib.Path(temporary) / "Payload" / "Original.app"
            app.mkdir(parents=True)
            with self.assertRaisesRegex(ValueError, "missing required source archives"):
                MODULE.prepare_free_map_resources(app, pathlib.Path(temporary) / "out")

    def test_source_and_output_cannot_be_nested(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            app = self.make_source_app(root)
            with self.assertRaisesRegex(ValueError, "must be separate"):
                MODULE.prepare_free_map_resources(app, app / "prepared")


if __name__ == "__main__":
    unittest.main()
