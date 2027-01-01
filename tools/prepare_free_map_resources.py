#!/usr/bin/env python3
"""Prepare a loose Windows runtime folder from the game's expanded app filesystem.

The preferred input is the expanded loose-file tree described by root-level
file_catalog.csv. The helper also accepts the companion GitHub repository's
storage representation, where ZIP containers exist only to work around
per-file storage limits. Those containers are not part of the original game
bundle and are never read by the game executable.
"""

from __future__ import annotations

import argparse
import csv
import hashlib
import json
import shutil
import stat
import struct
import tempfile
import zipfile
from pathlib import Path, PurePosixPath
from typing import Any

ARCHIVE_NAMES = (
    "dat.zip", "yas.zip", "png.zip", "English.lproj.zip", "m4a.zip", "wav.zip"
)
REPOSITORY_PVR_ZIP_PARTS = (
    "pvr.zip.001", "pvr.zip.002", "pvr.zip.003", "pvr.zip.004"
)
# Expected coordinates for the default map32 scene. Filenames themselves are
# taken from file_catalog.csv, the extracted-filesystem inventory at repo root.
MAP32_TILE_COORDINATES = tuple(
    (x, y) for y in range(4) for x in range(4)
)
STORY_TILE_COORDINATES = MAP32_TILE_COORDINATES
STORY_FIRST_STAGE_INDEX = 0
STORY_TILE_FILES = tuple(
    f"map_st{STORY_FIRST_STAGE_INDEX:02d}_{x}_{y}.pvr"
    for x, y in STORY_TILE_COORDINATES
)
YAS_FILES = (
    "title_mov.yas",
    "c_tar_001.yas",
    "c_sho_001.yas",
    "c_hit_001.yas",
    "c_hit_002.yas",
    "e_hors_001.yas",
    "e_merc_001.yas",
    "e_sodo_001.yas",
    "e_cast_001.yas",
    "e_atta_001.yas",
    "e_defe_001.yas",
    "e_stin_001.yas",
    "e_jiin_001.yas",
    "e_jiwa_001.yas",
    "e_jien_001.yas",
    "e_stco_001.yas",
    "e_bloc_002.yas",
)
PNG_FILES = (
    "cannon_001.png",
    "effect_001.png",
    "effect_002.png",
    "effect_003.png",
    "effect_004.png",
    "base_flash.png",
    "sound_seekbar.png",
)

# Original root-level gameplay sprites needed to replace debug map markers.
# The current Windows viewer palette is red/blue/yellow/purple for states 0..3.
# The generic base image is retained as the neutral/missing-color fallback.
GAMEPLAY_SPRITE_PNG_FILES = (
    "base.png",
    "base_r.png",
    "base_b.png",
    "base_y.png",
    "base_p.png",
    "heisi_m_r.png",
    "heisi_m_b.png",
    "heisi_m_y.png",
    "heisi_m_p.png",
)
GAMEPLAY_SPRITE_BMP_FILES = tuple(
    str(Path(name).with_suffix(".bmp")) for name in GAMEPLAY_SPRITE_PNG_FILES
)

# Actual title/menu art used by the primary Story entry flow. The English
# localization directory is part of the original loose app filesystem.
STORY_TITLE_PNG_FILES = (
    # Boot::drawLogo uses the original company logo and copyright artwork
    # before Manager::setNextScene(Title). Keep both in the loose EXE folder.
    "copyright.png",
    "logo.png",
    "title_back_001.png",
    "title_black_bg.png",
    "title_black_white.png",
    "title_cha_001.png",
    "title_cursor_001.png",
    "title_fog.png",
    "title_help_frame.png",
    # Original StoryMenu/FreeMenu button atlases referenced by native code.
    "English.lproj/load_button.png",
    "English.lproj/freemap_back_button.png",
    "English.lproj/freemap_no_button.png",
    "English.lproj/freemap_ok_button.png",
    "English.lproj/freemap_yes_button.png",
    "window_main01.png",
    "window_main02.png",
    "English.lproj/title_mode_select_001.png",
    "English.lproj/title_mode_select_002.png",
    "English.lproj/title_mode_select_004.png",
    "English.lproj/title_name_001.png",
    "English.lproj/title_name_lite_001.png",
    "English.lproj/menu_button_top.png",
    "English.lproj/b_start_001.png",
)
STORY_TITLE_BMP_FILES = tuple(
    str(Path(name).with_suffix(".bmp")) for name in STORY_TITLE_PNG_FILES
)
STORY_STAGE_YAS_FILES = tuple(
    f"English.lproj/stage{index:02d}.yas" for index in range(1, 11)
)
STORY_STAGE_PNG_FILES = tuple(
    f"English.lproj/stage{index:02d}_01.png" for index in range(1, 11)
)
STORY_STAGE_BMP_FILES = tuple(
    str(Path(name).with_suffix(".bmp")) for name in STORY_STAGE_PNG_FILES
)
STORY_STAGE_FILES = (
    "map.dat",
    "stage.dat",
    "English.lproj/title_lite.yas",
    "English.lproj/b_start_001.yas",
    *STORY_STAGE_YAS_FILES,
)
M4A_FILES = (
    "title.m4a",
    "menu.m4a",
    "scenario.m4a",
    "game.m4a",
    "chance.m4a",
    "pinch.m4a",
    "sorrow.m4a",
    "boss.m4a",
    "new_game.m4a",
    "add_scenario.m4a",
)
WAV_FILES = (
    "se_01.wav",
    "se_02.wav",
    "se_03.wav",
    "se_04.wav",
    "se_05.wav",
    "se_06.wav",
    "se_07.wav",
    "se_08.wav",
    "se_09.wav",
    "se_10.wav",
    "se_11.wav",
    "se_12.wav",
    "se_13.wav",
    "se_14.wav",
    "se_15.wav",
    "se_16.wav",
    "se_17.wav",
    "se_18.wav",
    "se_19.wav",
    "se_20.wav",
    "se_21.wav",
    "se_22_1.wav",
    "se_22_2.wav",
    "se_23.wav",
    "se_24.wav",
    "se_25.wav",
    "se_26.wav",
    "se_27.wav",
    "se_28.wav",
    "se_picker.wav",
)
AUDIO_FILES = (*M4A_FILES, *WAV_FILES)
ENGLISH_FILES = (
    "Game.strings",
    "Introduction.strings",
    *(f"StoryTxt{index:02d}.strings" for index in range(10)),
    "CommonSentence.strings",
    "Chara.strings",
    "Item.strings",
    "ItemText.strings",
    "FreeTxt30.strings",
    "Tutorial.strings",
    "Epilogue.strings",
)
REQUIRED_FILES = (
    "freemap.dat",
    *STORY_STAGE_FILES,
    *YAS_FILES,
    *PNG_FILES,
    *GAMEPLAY_SPRITE_PNG_FILES,
    *STORY_TITLE_PNG_FILES,
    *STORY_STAGE_PNG_FILES,
    *(f"English.lproj/{name}" for name in ENGLISH_FILES),
    *AUDIO_FILES,
)
GENERATED_NAMES = (
    "resource_manifest.json", "RUN_GAME.txt", "RUN_GAME.bat",
    "RUN_VIEWER.txt", "RUN_VIEWER.bat",
    *GAMEPLAY_SPRITE_BMP_FILES, *STORY_TITLE_BMP_FILES,
    *STORY_STAGE_BMP_FILES
)
MAX_MEMBER_BYTES = 64 * 1024 * 1024
MAX_ARCHIVE_UNCOMPRESSED_BYTES = 512 * 1024 * 1024


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def safe_member_path(root: Path, member_name: str) -> Path:
    normalized = member_name.replace("\\", "/")
    member = PurePosixPath(normalized)
    if (
        "\x00" in normalized
        or member.is_absolute()
        or not member.parts
        or any(part in ("", ".", "..") or ":" in part for part in member.parts)
    ):
        raise ValueError(f"unsafe ZIP member path: {member_name!r}")

    root_resolved = root.resolve()
    target = root.joinpath(*member.parts)
    target_resolved = target.resolve()
    if target_resolved != root_resolved and root_resolved not in target_resolved.parents:
        raise ValueError(f"ZIP member escapes output directory: {member_name!r}")
    return target


def inspect_archive(archive_path: Path, output_root: Path) -> list[dict[str, Any]]:
    inspected: list[dict[str, Any]] = []
    total_uncompressed = 0
    try:
        archive = zipfile.ZipFile(archive_path, "r")
    except (OSError, zipfile.BadZipFile) as exc:
        raise ValueError(f"cannot open source archive {archive_path.name}: {exc}") from exc

    with archive:
        for info in archive.infolist():
            safe_member_path(output_root, info.filename)
            if info.is_dir():
                continue

            mode = (info.external_attr >> 16) & 0xFFFF
            if stat.S_ISLNK(mode):
                raise ValueError(
                    f"{archive_path.name}: symbolic-link member is not allowed: "
                    f"{info.filename!r}"
                )
            if info.flag_bits & 0x1:
                raise ValueError(
                    f"{archive_path.name}: encrypted member is not supported: "
                    f"{info.filename!r}"
                )
            if info.file_size > MAX_MEMBER_BYTES:
                raise ValueError(
                    f"{archive_path.name}:{info.filename} exceeds the "
                    f"{MAX_MEMBER_BYTES}-byte per-file safety limit"
                )
            total_uncompressed += info.file_size
            if total_uncompressed > MAX_ARCHIVE_UNCOMPRESSED_BYTES:
                raise ValueError(
                    f"{archive_path.name} exceeds the "
                    f"{MAX_ARCHIVE_UNCOMPRESSED_BYTES}-byte uncompressed safety limit"
                )
            inspected.append({
                "archive": archive_path.name,
                "member": info.filename,
                "size_bytes": info.file_size,
                "crc32": f"{info.CRC:08x}",
            })
    return inspected


def extract_archive(
    archive_path: Path,
    output_root: Path,
    *,
    overwrite: bool,
) -> list[dict[str, Any]]:
    extracted: list[dict[str, Any]] = []
    try:
        archive = zipfile.ZipFile(archive_path, "r")
    except (OSError, zipfile.BadZipFile) as exc:
        raise ValueError(f"cannot open {archive_path.name}: {exc}") from exc

    with archive:
        for info in archive.infolist():
            target = safe_member_path(output_root, info.filename)
            if info.is_dir():
                target.mkdir(parents=True, exist_ok=True)
                continue

            mode = (info.external_attr >> 16) & 0xFFFF
            if stat.S_ISLNK(mode):
                raise ValueError(
                    f"{archive_path.name}: symbolic-link member is not allowed: "
                    f"{info.filename!r}"
                )
            if info.flag_bits & 0x1:
                raise ValueError(
                    f"{archive_path.name}: encrypted member is not supported: "
                    f"{info.filename!r}"
                )
            if target.exists() and not overwrite:
                raise FileExistsError(
                    f"{target} already exists; use --overwrite to replace it"
                )
            if target.is_dir():
                raise IsADirectoryError(
                    f"archive file would replace an existing directory: {target}"
                )

            target.parent.mkdir(parents=True, exist_ok=True)
            try:
                with archive.open(info, "r") as source, target.open("wb") as destination:
                    shutil.copyfileobj(source, destination, length=1024 * 1024)
            except (OSError, RuntimeError, zipfile.BadZipFile, NotImplementedError) as exc:
                raise ValueError(
                    f"failed to extract {archive_path.name}:{info.filename}: {exc}"
                ) from exc

            if target.stat().st_size != info.file_size:
                raise ValueError(
                    f"size mismatch after extracting {archive_path.name}:"
                    f"{info.filename}"
                )
            extracted.append({
                "archive": archive_path.name,
                "path": target.relative_to(output_root).as_posix(),
                "size_bytes": info.file_size,
                "crc32": f"{info.CRC:08x}",
            })
    return extracted


def _decode_gameplay_sprite_png(path: Path) -> tuple[int, int, bytes]:
    try:
        from generate_cgbi_event_text_buttons import decode_cgbi_rgba
    except ModuleNotFoundError:
        from tools.generate_cgbi_event_text_buttons import decode_cgbi_rgba

    return decode_cgbi_rgba(
        path,
        allow_standard_png=True,
        expected_dimensions=None,
        premultiplied_output=False,
    )


def write_bmp32_rgba(path: Path, width: int, height: int, rgba: bytes) -> None:
    if width <= 0 or height <= 0 or width * height > 16_777_216:
        raise ValueError(f"{path}: invalid or oversized sprite dimensions {width}x{height}")
    expected_bytes = width * height * 4
    if len(rgba) != expected_bytes:
        raise ValueError(
            f"{path}: RGBA byte count {len(rgba)} does not match {expected_bytes}"
        )

    # BITMAPV4HEADER + BI_BITFIELDS preserves the PNG alpha channel. Pixels are
    # stored bottom-up as BGRA; the SDL BMP loader can then create a blended
    # texture without SDL_image or a runtime PNG decoder.
    pixel_data = bytearray()
    stride = width * 4
    for y in range(height - 1, -1, -1):
        row = rgba[y * stride:(y + 1) * stride]
        for offset in range(0, len(row), 4):
            red, green, blue, alpha = row[offset:offset + 4]
            pixel_data.extend((blue, green, red, alpha))

    dib_header = struct.pack(
        "<IiiHHIIiiII",
        108, width, height, 1, 32, 3, len(pixel_data),
        2835, 2835, 0, 0,
    )
    dib_header += struct.pack(
        "<IIIII",
        0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000,
        0x73524742,  # LCS_sRGB
    )
    dib_header += bytes(36)  # CIEXYZTRIPLE endpoints
    dib_header += struct.pack("<III", 0, 0, 0)  # gamma RGB
    if len(dib_header) != 108:
        raise AssertionError("BITMAPV4HEADER must be exactly 108 bytes")

    pixel_offset = 14 + len(dib_header)
    file_header = struct.pack(
        "<2sIHHI", b"BM", pixel_offset + len(pixel_data), 0, 0, pixel_offset
    )
    path.write_bytes(file_header + dib_header + pixel_data)


def convert_gameplay_sprite_pngs_to_bmp(
    resource_root: Path,
) -> list[dict[str, Any]]:
    generated: list[dict[str, Any]] = []
    for png_name, bmp_name in (
        *zip(GAMEPLAY_SPRITE_PNG_FILES, GAMEPLAY_SPRITE_BMP_FILES),
        *zip(STORY_TITLE_PNG_FILES, STORY_TITLE_BMP_FILES),
        *zip(STORY_STAGE_PNG_FILES, STORY_STAGE_BMP_FILES),
    ):
        source = resource_root / png_name
        width, height, rgba = _decode_gameplay_sprite_png(source)
        target = resource_root / bmp_name
        write_bmp32_rgba(target, width, height, rgba)
        generated.append({
            "source_png": png_name,
            "runtime_bmp": bmp_name,
            "width": width,
            "height": height,
            "size_bytes": target.stat().st_size,
        })
    return generated


def validate_prepared_resources(output_root: Path) -> None:
    missing = [
        relative for relative in REQUIRED_FILES
        if not (output_root / relative).is_file()
    ]
    if missing:
        raise ValueError(
            "resource preparation is incomplete; required files are missing: "
            + ", ".join(missing)
        )

    if (output_root / "freemap.dat").stat().st_size == 0:
        raise ValueError("freemap.dat is empty")

    for relative in (*YAS_FILES, *STORY_STAGE_YAS_FILES):
        if (output_root / relative).read_bytes()[:4] != b"YAS\0":
            raise ValueError(f"{relative} has an invalid YAS signature")

    for relative in (
        *PNG_FILES, *GAMEPLAY_SPRITE_PNG_FILES,
        *STORY_TITLE_PNG_FILES, *STORY_STAGE_PNG_FILES
    ):
        if (output_root / relative).read_bytes()[:8] != b"\x89PNG\r\n\x1a\n":
            raise ValueError(f"{relative} has an invalid PNG signature")

    for relative in M4A_FILES:
        header = (output_root / relative).read_bytes()[:12]
        if len(header) < 8 or header[4:8] != b"ftyp":
            raise ValueError(f"{relative} has an invalid ISO BMFF/M4A signature")

    for relative in WAV_FILES:
        header = (output_root / relative).read_bytes()[:12]
        if len(header) < 12 or header[:4] != b"RIFF" or header[8:12] != b"WAVE":
            raise ValueError(f"{relative} has an invalid RIFF/WAVE signature")



def validate_pvr_tile_bytes(relative: str, data: bytes) -> None:
    if len(data) < 52 or data[0x2C:0x30] != b"PVR!":
        raise ValueError(f"{relative} has an invalid legacy PVR header")
    height = int.from_bytes(data[0x04:0x08], "little")
    width = int.from_bytes(data[0x08:0x0C], "little")
    pixel_format = data[0x10]
    payload_size = int.from_bytes(data[0x14:0x18], "little")
    if width != 512 or height != 512 or pixel_format not in (24, 25):
        raise ValueError(
            f"{relative} has unsupported PVR dimensions or format "
            f"({width}x{height}, format={pixel_format})"
        )
    if payload_size == 0 or payload_size > len(data) - 52:
        raise ValueError(f"{relative} has a truncated PVR payload")


def catalogued_map32_tile_files(source_app_directory: Path) -> tuple[str, ...]:
    # The catalog is deliberately at the companion repository root, not in
    # the app directory. Its relative_path values describe the fully expanded
    # game filesystem even though GitHub stores some resources in ZIP parts.
    repository_root = source_app_directory.parent.parent
    catalog_path = repository_root / "file_catalog.csv"
    if not catalog_path.is_file():
        raise ValueError(
            f"repository root file_catalog.csv is missing: {catalog_path}"
        )

    app_relative_path = source_app_directory.relative_to(repository_root).as_posix()
    found: dict[tuple[int, int], str] = {}
    with catalog_path.open("r", encoding="utf-8-sig", newline="") as stream:
        for row in csv.DictReader(stream):
            if row.get("type") != "file":
                continue
            relative_path = row.get("relative_path", "")
            if not relative_path:
                continue
            path = PurePosixPath(relative_path)
            if path.parent.as_posix() != app_relative_path:
                continue
            name = path.name
            if not name.startswith("map_fr32_") or not name.endswith(".pvr"):
                continue
            parts = name.removesuffix(".pvr").split("_")
            if len(parts) != 4 or parts[0] != "map" or parts[1] != "fr32":
                continue
            try:
                tile_x, tile_y = int(parts[2]), int(parts[3])
            except ValueError:
                continue
            coordinate = (tile_x, tile_y)
            if coordinate in found:
                raise ValueError(
                    f"file_catalog.csv contains duplicate map32 tile {name}"
                )
            found[coordinate] = name

    expected = set(MAP32_TILE_COORDINATES)
    if set(found) != expected:
        missing = sorted(expected - set(found))
        unexpected = sorted(set(found) - expected)
        raise ValueError(
            "file_catalog.csv map32 tile inventory does not match the native "
            f"4x4 grid (missing={missing}, unexpected={unexpected})"
        )
    return tuple(
        found[(tile_x, tile_y)]
        for tile_x, tile_y in MAP32_TILE_COORDINATES
    )


def catalogued_story_tile_files(source_app_directory: Path) -> tuple[str, ...]:
    repository_root = source_app_directory.parent.parent
    catalog_path = repository_root / "file_catalog.csv"
    if not catalog_path.is_file():
        raise ValueError(
            f"repository root file_catalog.csv is missing: {catalog_path}"
        )

    app_relative_path = source_app_directory.relative_to(repository_root).as_posix()
    found: set[str] = set()
    with catalog_path.open("r", encoding="utf-8-sig", newline="") as stream:
        for row in csv.DictReader(stream):
            if row.get("type") != "file":
                continue
            relative_path = row.get("relative_path", "")
            if not relative_path:
                continue
            path = PurePosixPath(relative_path)
            if path.parent.as_posix() != app_relative_path:
                continue
            if path.name.startswith("map_st00_") and path.suffix.lower() == ".pvr":
                found.add(path.name)

    expected = set(STORY_TILE_FILES)
    if found != expected:
        missing = sorted(expected - found)
        unexpected = sorted(found - expected)
        raise ValueError(
            "file_catalog.csv first Story stage tile inventory does not match "
            f"the native 4x4 grid (missing={missing}, unexpected={unexpected})"
        )
    return STORY_TILE_FILES


def catalogued_audio_files(source_app_directory: Path) -> tuple[str, ...]:
    # Use the same authoritative expanded-game catalog as the loose files.
    repository_root = source_app_directory.parent.parent
    catalog_path = repository_root / "file_catalog.csv"
    if not catalog_path.is_file():
        raise ValueError(
            f"repository root file_catalog.csv is missing: {catalog_path}"
        )

    app_relative_path = source_app_directory.relative_to(repository_root).as_posix()
    found: set[str] = set()
    with catalog_path.open("r", encoding="utf-8-sig", newline="") as stream:
        for row in csv.DictReader(stream):
            if row.get("type") != "file":
                continue
            relative_path = row.get("relative_path", "")
            if not relative_path:
                continue
            path = PurePosixPath(relative_path)
            if path.parent.as_posix() != app_relative_path:
                continue
            if path.suffix.lower() in {".m4a", ".wav"}:
                found.add(path.name)

    expected = set(AUDIO_FILES)
    if found != expected:
        missing = sorted(expected - found)
        unexpected = sorted(found - expected)
        raise ValueError(
            "file_catalog.csv native audio inventory does not match the "
            f"expected loose root files (missing={missing}, unexpected={unexpected})"
        )
    return AUDIO_FILES




def catalogued_required_png_files(source_app_directory: Path) -> tuple[str, ...]:
    # Only the required root PNGs are checked here; the original game has
    # hundreds of other PNG resources outside this bounded Free Map playtest.
    repository_root = source_app_directory.parent.parent
    catalog_path = repository_root / "file_catalog.csv"
    if not catalog_path.is_file():
        raise ValueError(
            f"repository root file_catalog.csv is missing: {catalog_path}"
        )

    app_relative_path = source_app_directory.relative_to(repository_root).as_posix()
    prefix = PurePosixPath(app_relative_path)
    found: set[str] = set()
    with catalog_path.open("r", encoding="utf-8-sig", newline="") as stream:
        for row in csv.DictReader(stream):
            if row.get("type") != "file":
                continue
            relative_path = row.get("relative_path", "")
            if not relative_path:
                continue
            path = PurePosixPath(relative_path)
            try:
                within_app = path.relative_to(prefix).as_posix()
            except ValueError:
                continue
            if path.suffix.lower() == ".png":
                found.add(within_app)

    expected = (
        *PNG_FILES, *GAMEPLAY_SPRITE_PNG_FILES,
        *STORY_TITLE_PNG_FILES, *STORY_STAGE_PNG_FILES
    )
    missing = sorted(set(expected) - found)
    if missing:
        raise ValueError(
            "file_catalog.csv required native PNG inventory is incomplete "
            f"(missing={missing})"
        )
    return expected


def stage_pvr_map_tiles(
    source_app_directory: Path,
    output_directory: Path,
    tile_files: tuple[str, ...],
    *,
    overwrite: bool,
) -> list[dict[str, Any]]:
    staged: list[dict[str, Any]] = []
    raw_sources = [
        source_app_directory / relative for relative in tile_files
    ]
    if all(path.is_file() and not path.is_symlink() for path in raw_sources):
        for relative, source in zip(tile_files, raw_sources):
            source_size = source.stat().st_size
            if source_size > MAX_MEMBER_BYTES:
                raise ValueError(
                    f"{relative} exceeds the {MAX_MEMBER_BYTES}-byte loose PVR limit"
                )
            data = source.read_bytes()
            validate_pvr_tile_bytes(relative, data)
            target = output_directory / relative
            if target.exists() and not overwrite:
                raise FileExistsError(
                    f"{target} already exists; use --overwrite to replace it"
                )
            target.write_bytes(data)
            staged.append({
                "path": relative,
                "source": "extracted-app-filesystem",
                "size_bytes": len(data),
                "sha256": sha256_file(target),
            })
        return staged

    part_paths = [source_app_directory / name for name in REPOSITORY_PVR_ZIP_PARTS]
    missing_parts = [
        path.name for path in part_paths if not path.is_file()
    ]
    if missing_parts:
        raise ValueError(
            "map32 loose .pvr files are absent and the repository-only split "
            "ZIP storage parts are missing: " + ", ".join(missing_parts)
        )

    for relative in tile_files:
        target = output_directory / relative
        if target.exists() and not overwrite:
            raise FileExistsError(
                f"{target} already exists; use --overwrite to replace it"
            )

    # These split files are a GitHub repository storage representation only.
    # Join them temporarily, then emit ordinary loose .pvr files into the output;
    # neither the original game nor the Windows viewer opens this ZIP container.
    try:
        with tempfile.TemporaryFile(mode="w+b") as combined:
            for part_path in part_paths:
                with part_path.open("rb") as part:
                    shutil.copyfileobj(part, combined, length=1024 * 1024)
            combined.seek(0)
            with zipfile.ZipFile(combined, "r") as archive:
                for relative in tile_files:
                    try:
                        info = archive.getinfo(relative)
                    except KeyError as exc:
                        raise ValueError(
                            f"split PVR archive is missing {relative}"
                        ) from exc
                    if info.is_dir() or info.file_size > MAX_MEMBER_BYTES:
                        raise ValueError(
                            f"{relative} is not a supported PVR file entry"
                        )
                    with archive.open(info, "r") as member:
                        data = member.read(MAX_MEMBER_BYTES + 1)
                    if len(data) != info.file_size:
                        raise ValueError(
                            f"size mismatch while extracting PVR member {relative}"
                        )
                    validate_pvr_tile_bytes(relative, data)
                    target = output_directory / relative
                    target.write_bytes(data)
                    staged.append({
                        "path": relative,
                        "source": "companion-repository-storage-parts",
                        "size_bytes": len(data),
                        "sha256": sha256_file(target),
                    })
    except (OSError, RuntimeError, zipfile.BadZipFile, NotImplementedError) as exc:
        raise ValueError(
            f"failed to expand repository-only PVR storage parts: {exc}"
        ) from exc
    return staged

def write_viewer_batch(output_directory: Path) -> None:
    # No resource path is passed on the command line: the viewer gets its
    # resource root from SDL_GetBasePath(), i.e. the directory containing EXE.
    batch = r"""@echo off
setlocal DisableDelayedExpansion
pushd "%~dp0" >nul

set "VIEWER=%~dp0hnr_sdl3_free_map_viewer.exe"
if not exist "%VIEWER%" (
    echo Viewer executable is not beside this script:
    echo "%VIEWER%"
    echo Copy the Windows x86 or x64 viewer EXE into this folder first.
    pause
    popd
    exit /b 2
)

set "SECTION=31"
if not "%~1"=="" set "SECTION=%~1"

"%VIEWER%" --section "%SECTION%"
set "RESULT=%ERRORLEVEL%"
popd
if not "%RESULT%"=="0" pause
exit /b %RESULT%
"""
    (output_directory / "RUN_VIEWER.bat").write_text(
        batch, encoding="utf-8", newline="\r\n"
    )


def write_game_batch(output_directory: Path) -> None:
    batch = r"""@echo off
setlocal DisableDelayedExpansion
pushd "%~dp0" >nul

set "GAME=%~dp0hnr_sdl3_game.exe"
if not exist "%GAME%" (
    echo Main game executable is not beside this script:
    echo "%GAME%"
    echo Copy hnr_sdl3_game.exe into this folder first.
    pause
    popd
    exit /b 2
)

"%GAME%"
set "RESULT=%ERRORLEVEL%"
popd
if not "%RESULT%"=="0" pause
exit /b %RESULT%
"""
    (output_directory / "RUN_GAME.bat").write_text(
        batch, encoding="utf-8", newline="\r\n"
    )


def copy_loose_game_files(
    source_app_directory: Path,
    output_directory: Path,
    relative_paths: tuple[str, ...],
    *,
    overwrite: bool,
) -> list[dict[str, Any]]:
    copied: list[dict[str, Any]] = []
    total_bytes = 0
    for relative in relative_paths:
        source = safe_member_path(source_app_directory, relative)
        if source.is_symlink() or not source.is_file():
            raise ValueError(
                f"expanded game filesystem is missing a regular loose file: {relative}"
            )
        size_bytes = source.stat().st_size
        if size_bytes > MAX_MEMBER_BYTES:
            raise ValueError(
                f"expanded game file exceeds the {MAX_MEMBER_BYTES}-byte limit: {relative}"
            )
        total_bytes += size_bytes
        if total_bytes > MAX_ARCHIVE_UNCOMPRESSED_BYTES:
            raise ValueError(
                "expanded game files exceed the "
                f"{MAX_ARCHIVE_UNCOMPRESSED_BYTES}-byte total safety limit"
            )

        target = safe_member_path(output_directory, relative)
        if target.exists() and not overwrite:
            raise FileExistsError(
                f"{target} already exists; use --overwrite to replace it"
            )
        if target.is_dir():
            raise IsADirectoryError(
                f"loose game file would replace an existing directory: {target}"
            )
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, target)
        if target.stat().st_size != size_bytes:
            raise ValueError(f"size mismatch while copying loose game file: {relative}")
        copied.append({
            "path": relative,
            "source": "expanded-game-filesystem",
            "size_bytes": size_bytes,
            "sha256": sha256_file(target),
        })
    return copied


def prepare_free_map_resources(
    source_app_directory: Path,
    output_directory: Path,
    *,
    overwrite: bool = False,
) -> dict[str, Any]:
    source_app_directory = source_app_directory.expanduser().resolve()
    output_directory = output_directory.expanduser().resolve()
    if not source_app_directory.is_dir():
        raise ValueError(
            f"source game app directory does not exist: {source_app_directory}"
        )

    if (
        output_directory == source_app_directory
        or source_app_directory in output_directory.parents
        or output_directory in source_app_directory.parents
    ):
        raise ValueError(
            "source game app and loose runtime output must be separate, non-nested folders"
        )
    if output_directory.is_symlink():
        raise ValueError(f"output directory must not be a symbolic link: {output_directory}")
    if output_directory.exists() and not output_directory.is_dir():
        raise ValueError(f"output path is not a directory: {output_directory}")

    # file_catalog.csv defines the real app filesystem regardless of whether
    # the input folder is already expanded or is the companion repository's
    # storage representation.
    map32_tile_files = catalogued_map32_tile_files(source_app_directory)
    story_tile_files = catalogued_story_tile_files(source_app_directory)
    audio_files = catalogued_audio_files(source_app_directory)
    if audio_files != AUDIO_FILES:
        raise ValueError("native audio catalog order differs from runtime requirements")
    png_files = catalogued_required_png_files(source_app_directory)
    expected_png_files = (
        *PNG_FILES, *GAMEPLAY_SPRITE_PNG_FILES,
        *STORY_TITLE_PNG_FILES, *STORY_STAGE_PNG_FILES
    )
    if png_files != expected_png_files:
        raise ValueError("native PNG catalog inventory differs from runtime requirements")
    loose_game_paths = (*REQUIRED_FILES, *map32_tile_files, *story_tile_files)
    has_complete_loose_game_files = all(
        (source_app_directory / relative).is_file() and
        not (source_app_directory / relative).is_symlink()
        for relative in loose_game_paths
    )
    has_repository_storage_containers = all(
        (source_app_directory / name).is_file()
        for name in ARCHIVE_NAMES
    )
    has_repository_pvr_storage_parts = all(
        (source_app_directory / name).is_file()
        for name in REPOSITORY_PVR_ZIP_PARTS
    )
    has_loose_map32_tiles = all(
        (source_app_directory / relative).is_file() and
        not (source_app_directory / relative).is_symlink()
        for relative in map32_tile_files
    )
    has_loose_story_tiles = all(
        (source_app_directory / relative).is_file() and
        not (source_app_directory / relative).is_symlink()
        for relative in story_tile_files
    )
    if not has_complete_loose_game_files and not (
        has_repository_storage_containers and
        (has_repository_pvr_storage_parts or
         (has_loose_map32_tiles and has_loose_story_tiles))
    ):
        missing_loose_files = [
            relative for relative in loose_game_paths
            if not (source_app_directory / relative).is_file()
        ]
        missing_containers = [
            name for name in ARCHIVE_NAMES
            if not (source_app_directory / name).is_file()
        ]
        raise ValueError(
            "source is neither a complete expanded game filesystem nor a "
            "repository-storage checkout; missing loose files: "
            + ", ".join(missing_loose_files[:8])
            + "; missing repository storage containers: "
            + ", ".join(missing_containers)
        )

    source_mode = (
        "expanded_game_filesystem"
        if has_complete_loose_game_files
        else "repository_storage_containers"
    )
    if not overwrite:
        existing_files = [
            relative for relative in loose_game_paths
            if (output_directory / relative).exists()
        ]
        if existing_files:
            raise FileExistsError(
                "runtime file already exists; use --overwrite to replace it: "
                + ", ".join(existing_files[:8])
            )
    for generated_name in GENERATED_NAMES:
        generated_path = output_directory / generated_name
        if generated_path.exists() and not overwrite:
            raise FileExistsError(
                f"{generated_path} already exists; use --overwrite to replace it"
            )

    output_directory.mkdir(parents=True, exist_ok=True)
    repository_container_manifest: list[dict[str, Any]] = []
    extracted_files: list[dict[str, Any]] = []
    loose_game_files_copied: list[dict[str, Any]] = []

    if source_mode == "expanded_game_filesystem":
        # The input already contains the original game's loose files. No
        # repository container is required or opened in this mode.
        loose_game_files_copied = copy_loose_game_files(
            source_app_directory,
            output_directory,
            tuple(REQUIRED_FILES),
            overwrite=overwrite
        )
        pvr_map_tiles = stage_pvr_map_tiles(
            source_app_directory,
            output_directory,
            map32_tile_files,
            overwrite=overwrite
        )
        story_pvr_tiles = stage_pvr_map_tiles(
            source_app_directory,
            output_directory,
            story_tile_files,
            overwrite=overwrite
        )
    else:
        # Validate all container members and output paths before extracting.
        seen_paths: set[str] = set()
        for archive_name in ARCHIVE_NAMES:
            archive_path = source_app_directory / archive_name
            for item in inspect_archive(archive_path, output_directory):
                relative = PurePosixPath(item["member"]).as_posix()
                if relative in seen_paths:
                    raise ValueError(
                        f"duplicate output path across repository containers: {relative}"
                    )
                seen_paths.add(relative)
                target = output_directory.joinpath(*PurePosixPath(relative).parts)
                if target.exists() and not overwrite:
                    raise FileExistsError(
                        f"{target} already exists; use --overwrite to replace it"
                    )
                if target.is_dir():
                    raise IsADirectoryError(
                        f"repository container member would replace a directory: {target}"
                    )

        for archive_name in ARCHIVE_NAMES:
            archive_path = source_app_directory / archive_name
            repository_container_manifest.append({
                "name": archive_name,
                "source_path": archive_path.relative_to(source_app_directory).as_posix(),
                "size_bytes": archive_path.stat().st_size,
                "sha256": sha256_file(archive_path),
            })
            extracted_files.extend(extract_archive(
                archive_path, output_directory, overwrite=overwrite
            ))

        pvr_map_tiles = stage_pvr_map_tiles(
            source_app_directory,
            output_directory,
            map32_tile_files,
            overwrite=overwrite
        )
        story_pvr_tiles = stage_pvr_map_tiles(
            source_app_directory,
            output_directory,
            story_tile_files,
            overwrite=overwrite
        )

    validate_prepared_resources(output_directory)
    derived_sprite_bitmaps = convert_gameplay_sprite_pngs_to_bmp(
        output_directory
    )
    for relative in (*map32_tile_files, *story_tile_files):
        staged_path = output_directory / relative
        if not staged_path.is_file():
            raise ValueError(f"loose runtime PVR tile was not staged: {relative}")

    required_files = (*REQUIRED_FILES, *map32_tile_files, *story_tile_files)
    required_hashes = {
        relative: sha256_file(output_directory / relative)
        for relative in required_files
    }
    manifest = {
        "source_mode": source_mode,
        "source_app_directory": str(source_app_directory),
        "game_filesystem_catalog": str(source_app_directory.parent.parent / "file_catalog.csv"),
        "source_layout": (
            "file_catalog.csv at the expanded app tree's repository root describes "
            "the original game filesystem. ZIP containers, when used, are only a "
            "companion-repository storage representation. The output contains loose "
            "runtime files only; the game executable never reads a ZIP archive."
        ),
        "repository_expansion_rule": (
            "Repository-storage mode expands selected container members into the "
            "output's loose game-filesystem paths. Expanded-filesystem mode copies "
            "those same loose paths directly without using ZIP containers."
        ),
        "output_resource_root": str(output_directory),
        "runtime_path_rule": (
            "The primary Windows game and the separate Free Map viewer both "
            "resolve resources from the directory containing their own EXE. "
            "map.dat, stage.dat, freemap.dat, shared YAS files and native WAV/M4A "
            "audio are loose files at that root; English.lproj is a child directory."
        ),
        "repository_storage_containers_expanded": repository_container_manifest,
        "extracted_file_count": len(extracted_files),
        "extracted_files": extracted_files,
        "loose_game_files_copied": loose_game_files_copied,
        "pvr_map_tiles": pvr_map_tiles,
        "story_pvr_tiles": story_pvr_tiles,
        "derived_gameplay_sprite_bitmaps": derived_sprite_bitmaps,
        "loose_runtime_file_count": (
            len(extracted_files) + len(loose_game_files_copied)
            + len(pvr_map_tiles) + len(story_pvr_tiles)
            + len(derived_sprite_bitmaps)
        ),
        "required_files": list(required_files),
        "required_file_sha256": required_hashes,
        "repository_containers_not_expanded_for_this_viewer": {
            "French.lproj.zip, German.lproj.zip, Japanese.lproj.zip and Spanish.lproj.7z": (
                "These repository storage containers hold other locale files; this "
                "Windows build currently loads English."
            ),
        },
        "default_launch": ["hnr_sdl3_game.exe"],
        "story_launch": {
            "executable": "hnr_sdl3_game.exe",
            "map_resource": "map.dat",
            "stage_resource": "stage.dat",
            "first_story_section": 0,
            "introduction_strings": "English.lproj/Introduction.strings",
        },
        "post_story_free_map_launch": [
            "hnr_sdl3_free_map_viewer.exe", "--section", "31"
        ],
    }

    (output_directory / "resource_manifest.json").write_text(
        json.dumps(manifest, ensure_ascii=False, indent=2) + "\n",
        encoding="utf-8",
    )
    instructions = (
        "Hills and Rivers Remain — Windows game resources\n\n"
        + (
            "Input was the already-expanded game filesystem. Loose files were "
            "copied directly; no repository storage ZIPs were needed.\n\n"
            if source_mode == "expanded_game_filesystem"
            else
            "ZIP containers exist only in the companion GitHub repository as a\n"
            "storage workaround. They are not part of the original game filesystem.\n"
            "This step expands their members into loose files in this runtime folder;\n"
            "the game executable never reads a ZIP archive.\n\n"
        )
        + "MAIN GAME — STORY MODE:\n"
        "1. Copy hnr_sdl3_game.exe (Win32/x86 or x64) into this folder.\n"
        "2. Double-click RUN_GAME.bat to open the original title/menu assets.\n"
        "3. Choose Story Mode, select New in the Story menu, then select the starting General.\n\n"
        "FREE MAP — SEPARATE POST-STORY MODE:\n"
        "Copy hnr_sdl3_free_map_viewer.exe and use RUN_VIEWER.bat only when\n"
        "you explicitly want the Free Map diagnostic/post-story mode.\n\n"
        "The main game finds map.dat, stage.dat, shared YAS files and native\n"
        "WAV/M4A audio beside its own EXE, and English.lproj below that directory.\n"
        "The Free Map viewer uses freemap.dat only when explicitly launched.\n"
        "Neither executable depends on the\n"
        "working directory from which Windows starts the process. The BAT file\n"
        "uses %~dp0 and disables delayed expansion to preserve paths with spaces,\n"
        "Cyrillic characters and exclamation marks.\n\n"
        "The Free Map viewer opens the sixteen loose map32 .pvr files directly.\n"
        "Gameplay and title PNGs are decoded by this preparation tool into transparent\n"
        "32-bit BMP textures because the SDL3 applications have no SDL_image dependency.\n"
        "The executable reads those derived BMP files beside itself.\n"
        "It does not read repository ZIP containers.\n\n"
        "All 40 native audio assets (10 M4A tracks and 30 WAV effects) are\n"
        "expanded as loose files beside the EXE. The viewer reads them directly.\n"
        "Other-language resources are not expanded yet.\n"
        "See resource_manifest.json for source inputs and loose output files.\n"
    )
    (output_directory / "RUN_VIEWER.txt").write_text(
        instructions, encoding="utf-8", newline="\n"
    )
    (output_directory / "RUN_GAME.txt").write_text(
        "Run hnr_sdl3_game.exe or double-click RUN_GAME.bat.\n"
        "The primary executable starts at the title menu and launches Story from map.dat/stage.dat.\n"
        "Free Map remains a separate post-story mode; use RUN_VIEWER.bat only to open it.\n",
        encoding="utf-8", newline="\n"
    )
    write_viewer_batch(output_directory)
    write_game_batch(output_directory)
    return manifest


def main() -> int:
    parser = argparse.ArgumentParser(
        description=(
            "Prepare loose Windows runtime resources from an expanded game app "
            "directory or from the companion repository's storage representation."
        )
    )
    parser.add_argument(
        "--source-app-dir", "--repository-payload-dir", "--app-dir",
        dest="source_app_directory",
        required=True, type=Path,
        help=(
            "expanded Payload/<name>.app directory (preferred), or its companion "
            "GitHub checkout representation; original game files are loose"
        ),
    )
    parser.add_argument(
        "--output-dir", required=True, type=Path,
        help="resource root; place hnr_sdl3_free_map_viewer.exe in this same folder",
    )
    parser.add_argument(
        "--overwrite", action="store_true",
        help="replace same-named extracted files and generated launch instructions",
    )
    args = parser.parse_args()
    try:
        manifest = prepare_free_map_resources(
            args.source_app_directory, args.output_dir, overwrite=args.overwrite
        )
    except (OSError, ValueError) as exc:
        parser.error(str(exc))

    if manifest["source_mode"] == "expanded_game_filesystem":
        print(
            f"Copied {len(manifest['loose_game_files_copied'])} loose game files "
            f"and staged {len(manifest['pvr_map_tiles'])} loose PVR tiles from "
            f"the expanded app filesystem into {args.output_dir.resolve()}"
        )
    else:
        print(
            f"Expanded {manifest['extracted_file_count']} loose files from "
            f"{len(manifest['repository_storage_containers_expanded'])} repository "
            f"storage containers and staged {len(manifest['pvr_map_tiles'])} "
            f"loose PVR files into {args.output_dir.resolve()}"
        )
    print("Copy hnr_sdl3_free_map_viewer.exe into that folder, then run RUN_VIEWER.bat.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
