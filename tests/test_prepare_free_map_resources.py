import importlib.util
import io
import pathlib
import tempfile
import unittest
import wave
import zipfile
import struct
import zlib


ROOT = pathlib.Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "tools" / "prepare_free_map_resources.py"
SPEC = importlib.util.spec_from_file_location("prepare_free_map_resources", SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(MODULE)


def png_chunk(kind: bytes, payload: bytes) -> bytes:
    return (
        struct.pack(">I", len(payload)) + kind + payload
        + struct.pack(">I", zlib.crc32(kind + payload) & 0xFFFFFFFF)
    )


def make_standard_png_rgba(rgba: bytes, width: int = 1, height: int = 1) -> bytes:
    if len(rgba) != width * height * 4:
        raise ValueError("unexpected RGBA fixture size")
    filtered = b"".join(
        b"\x00" + rgba[row * width * 4:(row + 1) * width * 4]
        for row in range(height)
    )
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    return (
        b"\x89PNG\r\n\x1a\n"
        + png_chunk(b"IHDR", ihdr)
        + png_chunk(b"IDAT", zlib.compress(filtered, 9))
        + png_chunk(b"IEND", b"")
    )


class PrepareFreeMapResourcesTests(unittest.TestCase):
    def make_source_app(self, root: pathlib.Path) -> pathlib.Path:
        app = root / "Payload" / "国破れて山河.app"
        app.mkdir(parents=True)

        # The catalog is at the companion repository root and describes the
        # loose extracted app tree, not the ZIP-packed GitHub storage tree.
        catalog_lines = [
            "type,relative_path,name,extension,size_bytes,modified_utc,sha256,error"
        ]
        for tile_x, tile_y in MODULE.MAP32_TILE_COORDINATES:
            name = f"map_fr32_{tile_x}_{tile_y}.pvr"
            catalog_lines.append(
                f"file,Payload/国破れて山河.app/{name},{name},.pvr,174900,,,"
            )
        for name in MODULE.STORY_TILE_FILES:
            catalog_lines.append(
                f"file,Payload/国破れて山河.app/{name},{name},.pvr,174900,,,"
            )
        for name in (
            *MODULE.PNG_FILES,
            *MODULE.GAMEPLAY_SPRITE_PNG_FILES,
            *MODULE.STORY_TITLE_PNG_FILES,
            *MODULE.STORY_STAGE_PNG_FILES,
        ):
            catalog_lines.append(
                f"file,Payload/国破れて山河.app/{name},{name},.png,2048,,,"
            )
        for name in MODULE.AUDIO_FILES:
            extension = pathlib.Path(name).suffix
            catalog_lines.append(
                f"file,Payload/国破れて山河.app/{name},{name},{extension},1024,,,"
            )
        (root / "file_catalog.csv").write_text(
            "\n".join(catalog_lines) + "\n", encoding="utf-8"
        )

        with zipfile.ZipFile(
            app / "dat.zip", "w", compression=zipfile.ZIP_LZMA
        ) as archive:
            archive.writestr("freemap.dat", b"free-map-fixture")
            archive.writestr("map.dat", b"story-map-fixture")
            archive.writestr("stage.dat", b"stage-fixture" * 42)

        with zipfile.ZipFile(
            app / "yas.zip", "w", compression=zipfile.ZIP_LZMA
        ) as archive:
            for name in MODULE.YAS_FILES:
                archive.writestr(name, b"YAS\0fixture")

        png = make_standard_png_rgba(bytes((180, 90, 45, 128)))
        with zipfile.ZipFile(
            app / "png.zip", "w", compression=zipfile.ZIP_STORED
        ) as archive:
            for name in (
                *MODULE.PNG_FILES,
                *MODULE.GAMEPLAY_SPRITE_PNG_FILES,
                *MODULE.STORY_TITLE_PNG_FILES,
                *MODULE.STORY_STAGE_PNG_FILES,
            ):
                if name == "English.lproj/load_button.png":
                    # Preserve the real StoryMenu atlas dimensions so the
                    # 256x64 Load/New/Resume source crops stay in bounds.
                    atlas_rgba = bytes((0x40, 0x20, 0x80, 0xFF)) * (256 * 512)
                    archive.writestr(
                        name,
                        make_standard_png_rgba(atlas_rgba, width=256, height=512),
                    )
                else:
                    archive.writestr(name, png)

        with zipfile.ZipFile(
            app / "English.lproj.zip", "w", compression=zipfile.ZIP_DEFLATED
        ) as archive:
            for name in MODULE.ENGLISH_FILES:
                archive.writestr(
                    "English.lproj/" + name,
                    ("localized:" + name).encode("ascii"),
                )
            for name in (
                "title_lite.yas", "b_start_001.yas",
                *MODULE.STORY_STAGE_YAS_FILES,
            ):
                archive.writestr(
                    name if "/" in name else "English.lproj/" + name,
                    b"YAS\x00title-fixture",
                )

        m4a_fixture = (
            b"\x00\x00\x00\x18ftypM4A "
            b"\x00\x00\x02\x00M4A isom"
        )
        with zipfile.ZipFile(
            app / "m4a.zip", "w", compression=zipfile.ZIP_DEFLATED
        ) as archive:
            for name in MODULE.M4A_FILES:
                archive.writestr(name, m4a_fixture)

        wav_stream = io.BytesIO()
        with wave.open(wav_stream, "wb") as wav:
            wav.setnchannels(1)
            wav.setsampwidth(2)
            wav.setframerate(8000)
            wav.writeframes(b"\x00\x00" * 64)
        wav_fixture = wav_stream.getvalue()
        with zipfile.ZipFile(
            app / "wav.zip", "w", compression=zipfile.ZIP_DEFLATED
        ) as archive:
            for name in MODULE.WAV_FILES:
                archive.writestr(name, wav_fixture)

        # Match the original 512x512 PVR v2 map32 tile records. The test only
        # needs valid headers and bounded payloads; the runtime decoder has
        # separate compressed-image regression coverage.
        tile = bytearray(174900)
        tile[0x04:0x08] = (512).to_bytes(4, "little")
        tile[0x08:0x0C] = (512).to_bytes(4, "little")
        tile[0x10] = 25
        tile[0x14:0x18] = (174848).to_bytes(4, "little")
        tile[0x2C:0x30] = b"PVR!"
        temp_zip = app / "pvr-fixture.zip"
        with zipfile.ZipFile(
            temp_zip, "w", compression=zipfile.ZIP_LZMA
        ) as archive:
            for tile_x, tile_y in MODULE.MAP32_TILE_COORDINATES:
                archive.writestr(f"map_fr32_{tile_x}_{tile_y}.pvr", tile)
            for name in MODULE.STORY_TILE_FILES:
                archive.writestr(name, tile)
        joined = temp_zip.read_bytes()
        temp_zip.unlink()
        part_size = (len(joined) + 3) // 4
        for index, name in enumerate(MODULE.REPOSITORY_PVR_ZIP_PARTS):
            (app / name).write_bytes(
                joined[index * part_size:(index + 1) * part_size]
            )

        return app

    def test_extracts_members_at_archive_parent_and_preserves_folder_prefixes(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            app = self.make_source_app(root)
            output = root / "HRR-FreeMapResources"

            manifest = MODULE.prepare_free_map_resources(app, output)

            # dat/yas/png/English/m4a/wav containers include Story/title resources.
            self.assertEqual(len(manifest["repository_storage_containers_expanded"]), 6)
            self.assertEqual(manifest["extracted_file_count"], 140)
            self.assertEqual(len(manifest["pvr_map_tiles"]), 16)
            self.assertEqual(len(manifest["story_pvr_tiles"]), 16)
            self.assertEqual(
                (output / "map_fr32_0_0.pvr").stat().st_size, 174900
            )
            self.assertEqual(
                (output / "map_fr32_3_3.pvr").read_bytes()[0x2C:0x30],
                b"PVR!",
            )
            self.assertEqual(
                (output / "map_st00_3_3.pvr").read_bytes()[0x2C:0x30],
                b"PVR!",
            )
            self.assertEqual((output / "freemap.dat").read_bytes(), b"free-map-fixture")
            self.assertEqual((output / "map.dat").read_bytes(), b"story-map-fixture")
            self.assertEqual((output / "stage.dat").read_bytes(), b"stage-fixture" * 42)
            self.assertEqual(
                (output / "English.lproj" / "Introduction.strings").read_bytes(),
                b"localized:Introduction.strings",
            )
            self.assertEqual(
                (output / "English.lproj" / "StoryTxt00.strings").read_bytes(),
                b"localized:StoryTxt00.strings",
            )
            self.assertEqual(
                (output / "title_back_001.png").read_bytes()[:8],
                bytes([137, 80, 78, 71, 13, 10, 26, 10]),
            )
            self.assertEqual(
                (output / "English.lproj" / "title_mode_select_001.png").read_bytes()[:8],
                bytes([137, 80, 78, 71, 13, 10, 26, 10]),
            )
            self.assertTrue((output / "copyright.bmp").is_file())
            self.assertTrue((output / "logo.bmp").is_file())
            for name in (
                "English.lproj/load_button.bmp",
                "English.lproj/freemap_back_button.bmp",
                "English.lproj/freemap_no_button.bmp",
                "English.lproj/freemap_ok_button.bmp",
                "English.lproj/freemap_yes_button.bmp",
            ):
                self.assertTrue((output / name).is_file(), name)
            load_button_bmp = (
                output / "English.lproj" / "load_button.bmp"
            ).read_bytes()
            self.assertEqual(int.from_bytes(
                load_button_bmp[18:22], "little", signed=True
            ), 256)
            self.assertEqual(int.from_bytes(
                load_button_bmp[22:26], "little", signed=True
            ), 512)
            self.assertTrue((output / "title_back_001.bmp").is_file())
            for name in (
                "title_cha_001.bmp", "title_black_white.bmp",
                "title_black_bg.bmp", "title_fog.bmp",
            ):
                self.assertTrue((output / name).is_file(), name)
            self.assertTrue(
                (output / "English.lproj" / "title_name_001.bmp").is_file()
            )
            self.assertTrue((output / "English.lproj" / "title_mode_select_001.bmp").is_file())
            self.assertTrue((output / "English.lproj" / "title_lite.yas").is_file())
            self.assertTrue((output / "English.lproj" / "stage01.yas").is_file())
            self.assertTrue((output / "English.lproj" / "stage10.yas").is_file())
            self.assertTrue((output / "English.lproj" / "stage01_01.bmp").is_file())
            self.assertTrue((output / "English.lproj" / "stage10_01.bmp").is_file())
            self.assertEqual(
                (output / "English.lproj" / "stage01.yas").read_bytes(),
                b"YAS\x00title-fixture",
            )
            self.assertEqual(
                (output / "cannon_001.png").read_bytes()[:8],
                bytes([137, 80, 78, 71, 13, 10, 26, 10]),
            )
            self.assertEqual(
                len(manifest["derived_gameplay_sprite_bitmaps"]),
                len(MODULE.GAMEPLAY_SPRITE_BMP_FILES) +
                len(MODULE.STORY_TITLE_BMP_FILES) +
                len(MODULE.STORY_STAGE_BMP_FILES),
            )
            for name in MODULE.GAMEPLAY_SPRITE_BMP_FILES:
                bitmap = (output / name).read_bytes()
                self.assertEqual(bitmap[:2], b"BM")
                self.assertEqual(int.from_bytes(bitmap[14:18], "little"), 108)
                self.assertEqual(int.from_bytes(bitmap[28:30], "little"), 32)
                self.assertEqual(int.from_bytes(bitmap[30:34], "little"), 3)
                self.assertEqual(bitmap[-4:], bytes((45, 90, 180, 128)))
            for name in ("base_flash.png", "effect_002.png", "effect_003.png", "effect_004.png", "sound_seekbar.png"):
                self.assertEqual(
                    (output / name).read_bytes()[:8],
                    bytes([137, 80, 78, 71, 13, 10, 26, 10]),
                    f"{name} must be staged as a loose root PNG",
                )
            self.assertEqual((output / "title_mov.yas").read_bytes(), b"YAS\0fixture")
            self.assertEqual((output / "c_hit_001.yas").read_bytes(), b"YAS\0fixture")
            for name in ("e_hors_001.yas", "e_merc_001.yas", "e_cast_001.yas", "e_atta_001.yas", "e_defe_001.yas", "e_stin_001.yas", "e_jiin_001.yas", "e_stco_001.yas", "e_bloc_002.yas"):
                self.assertEqual((output / name).read_bytes(), b"YAS\0fixture")

            self.assertEqual(
                (output / "English.lproj" / "Game.strings").read_bytes(),
                b"localized:Game.strings",
            )
            self.assertEqual(
                (output / "English.lproj" / "FreeTxt30.strings").read_bytes(),
                b"localized:FreeTxt30.strings",
            )
            self.assertEqual(
                (output / "title.m4a").read_bytes()[4:8], b"ftyp"
            )
            self.assertEqual(
                (output / "se_01.wav").read_bytes()[:4], b"RIFF"
            )
            self.assertEqual(
                sum(1 for name in MODULE.AUDIO_FILES if (output / name).is_file()),
                40,
            )
            self.assertTrue((output / "resource_manifest.json").is_file())
            self.assertTrue((output / "RUN_VIEWER.txt").is_file())
            self.assertTrue((output / "RUN_VIEWER.bat").is_file())
            self.assertTrue((output / "RUN_GAME.txt").is_file())
            self.assertTrue((output / "RUN_GAME.bat").is_file())
            gameBatch = (output / "RUN_GAME.bat").read_text(encoding="utf-8")
            self.assertIn("DisableDelayedExpansion", gameBatch)
            self.assertIn('"%GAME%"', gameBatch)
            self.assertIn("file_catalog.csv", manifest["source_layout"])
            self.assertIn("game executable", manifest["source_layout"])
            for name in MODULE.REPOSITORY_PVR_ZIP_PARTS:
                self.assertFalse((output / name).exists())
            instructions = (output / "RUN_VIEWER.txt").read_text(encoding="utf-8")
            self.assertIn("not part of the original game filesystem", instructions)
            self.assertIn("never reads a ZIP archive", instructions)

            batch = (output / "RUN_VIEWER.bat").read_text(encoding="utf-8")
            self.assertIn("DisableDelayedExpansion", batch)
            self.assertIn('"%VIEWER%" --section "%SECTION%"', batch)
            self.assertNotIn("--resources", batch)

    def test_expanded_loose_game_filesystem_needs_no_repository_storage_zips(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            app = self.make_source_app(root)

            # Convert the fixture's repository-storage representation to the
            # original app layout: ordinary files under Payload/<app>, with
            # the root catalog remaining authoritative for paths.
            for archive_name in MODULE.ARCHIVE_NAMES:
                MODULE.extract_archive(
                    app / archive_name, app, overwrite=False
                )
            MODULE.stage_pvr_map_tiles(
                app,
                app,
                tuple(
                    f"map_fr32_{x}_{y}.pvr"
                    for x, y in MODULE.MAP32_TILE_COORDINATES
                ),
                overwrite=True,
            )
            MODULE.stage_pvr_map_tiles(
                app,
                app,
                MODULE.STORY_TILE_FILES,
                overwrite=True,
            )
            for storage_name in (
                *MODULE.ARCHIVE_NAMES,
                *MODULE.REPOSITORY_PVR_ZIP_PARTS,
            ):
                (app / storage_name).unlink()

            output = root / "loose-runtime"
            manifest = MODULE.prepare_free_map_resources(app, output)

            self.assertEqual(manifest["source_mode"], "expanded_game_filesystem")
            self.assertEqual(manifest["repository_storage_containers_expanded"], [])
            self.assertEqual(len(manifest["loose_game_files_copied"]), 140)
            self.assertEqual(len(manifest["pvr_map_tiles"]), 16)
            self.assertEqual(len(manifest["story_pvr_tiles"]), 16)
            self.assertEqual((output / "freemap.dat").read_bytes(), b"free-map-fixture")
            self.assertEqual(
                (output / "map_st00_0_0.pvr").stat().st_size, 174900
            )
            self.assertEqual(
                (output / "map_fr32_0_0.pvr").stat().st_size, 174900
            )
            self.assertTrue((output / "English.lproj" / "Game.strings").is_file())
            self.assertTrue((output / "map.dat").is_file())
            self.assertTrue((output / "stage.dat").is_file())
            self.assertTrue((output / "English.lproj" / "Introduction.strings").is_file())
            self.assertTrue((output / "English.lproj" / "StoryTxt00.strings").is_file())
            self.assertTrue((output / "title_back_001.bmp").is_file())
            for name in (
                "title_cha_001.bmp", "title_black_white.bmp",
                "title_black_bg.bmp", "title_fog.bmp",
            ):
                self.assertTrue((output / name).is_file(), name)
            self.assertTrue(
                (output / "English.lproj" / "title_name_001.bmp").is_file()
            )
            self.assertTrue((output / "English.lproj" / "title_mode_select_001.bmp").is_file())
            self.assertTrue((output / "English.lproj" / "title_lite.yas").is_file())
            self.assertTrue((output / "English.lproj" / "stage01.yas").is_file())
            self.assertTrue((output / "English.lproj" / "stage10.yas").is_file())
            self.assertTrue((output / "English.lproj" / "stage01_01.bmp").is_file())
            self.assertTrue((output / "English.lproj" / "stage10_01.bmp").is_file())
            self.assertTrue((output / "title.m4a").is_file())
            self.assertTrue((output / "se_picker.wav").is_file())
            for name in MODULE.GAMEPLAY_SPRITE_BMP_FILES:
                self.assertTrue((output / name).is_file(), name)
            for name in ("e_hors_001.yas", "e_merc_001.yas", "e_jiin_001.yas", "e_stco_001.yas", "e_bloc_002.yas"):
                self.assertEqual((output / name).read_bytes(), b"YAS\0fixture")
            for name in ("base_flash.png", "effect_002.png", "effect_003.png", "effect_004.png", "sound_seekbar.png"):
                self.assertTrue((output / name).is_file(), name)
            self.assertFalse(any(
                path.name.endswith(".zip") or ".zip." in path.name
                for path in output.rglob("*")
                if path.is_file()
            ))
            instructions = (output / "RUN_VIEWER.txt").read_text(
                encoding="utf-8"
            )
            self.assertIn("already-expanded game filesystem", instructions)
            self.assertIn("no repository storage ZIPs were needed", instructions)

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

    def test_catalog_is_required_and_must_list_all_sixteen_map32_tiles(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            app = self.make_source_app(root)
            catalog = root / "file_catalog.csv"
            rows = catalog.read_text(encoding="utf-8").splitlines()
            missing_tile = next(
                index for index, row in enumerate(rows)
                if "/map_fr32_3_3.pvr," in row
            )
            rows.pop(missing_tile)
            catalog.write_text("\n".join(rows) + "\n", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "map32 tile inventory"):
                MODULE.prepare_free_map_resources(app, root / "out")

    def test_catalog_is_required_and_must_list_all_sixteen_map32_tiles(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            app = self.make_source_app(root)
            catalog = root / "file_catalog.csv"
            rows = catalog.read_text(encoding="utf-8").splitlines()
            missing_tile = next(
                index for index, row in enumerate(rows)
                if "/map_fr32_3_3.pvr," in row
            )
            rows.pop(missing_tile)
            catalog.write_text("\n".join(rows) + "\n", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "map32 tile inventory"):
                MODULE.prepare_free_map_resources(app, root / "out")

    def test_catalog_must_include_required_native_root_pngs(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            app = self.make_source_app(root)
            catalog = root / "file_catalog.csv"
            rows = catalog.read_text(encoding="utf-8").splitlines()
            missing_png = next(
                index for index, row in enumerate(rows)
                if row.endswith("/sound_seekbar.png,sound_seekbar.png,.png,2048,,,")
            )
            rows.pop(missing_png)
            catalog.write_text("\n".join(rows) + "\n", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "required native PNG inventory"):
                MODULE.prepare_free_map_resources(app, root / "out")

    def test_catalog_must_include_all_native_audio_assets(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            app = self.make_source_app(root)
            catalog = root / "file_catalog.csv"
            rows = catalog.read_text(encoding="utf-8").splitlines()
            missing_audio = next(
                index for index, row in enumerate(rows)
                if row.endswith("/se_01.wav,se_01.wav,.wav,1024,,,")
            )
            rows.pop(missing_audio)
            catalog.write_text("\n".join(rows) + "\n", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "native audio inventory"):
                MODULE.prepare_free_map_resources(app, root / "out")
    def test_incomplete_loose_tree_and_missing_repository_containers_are_reported(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            app = self.make_source_app(root)
            for name in (*MODULE.ARCHIVE_NAMES, *MODULE.REPOSITORY_PVR_ZIP_PARTS):
                (app / name).unlink()
            with self.assertRaisesRegex(ValueError, "neither a complete expanded game filesystem"):
                MODULE.prepare_free_map_resources(app, root / "out")

    def test_source_and_output_cannot_be_nested(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            app = self.make_source_app(root)
            with self.assertRaisesRegex(ValueError, "must be separate"):
                MODULE.prepare_free_map_resources(app, app / "prepared")


if __name__ == "__main__":
    unittest.main()
