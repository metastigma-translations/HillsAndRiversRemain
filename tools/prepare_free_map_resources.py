#!/usr/bin/env python3
"""Expand repository-packed game assets into a loose Windows runtime folder.

ZIP containers and split ZIP parts exist only in the companion GitHub repository
to work around per-file storage limits. They are not part of the original game
bundle and are never read by the game executable. This tool expands the
repository representation into the extracted app filesystem described by the
root file_catalog.csv, then places loose resources beside the Windows viewer.
"""

from __future__ import annotations

import argparse
import csv
import hashlib
import json
import shutil
import stat
import tempfile
import zipfile
from pathlib import Path, PurePosixPath
from typing import Any

ARCHIVE_NAMES = ("dat.zip", "yas.zip", "png.zip", "English.lproj.zip")
REPOSITORY_PVR_ZIP_PARTS = (
    "pvr.zip.001", "pvr.zip.002", "pvr.zip.003", "pvr.zip.004"
)
# Expected coordinates for the default map32 scene. Filenames themselves are
# taken from file_catalog.csv, the extracted-filesystem inventory at repo root.
MAP32_TILE_COORDINATES = tuple(
    (x, y) for y in range(4) for x in range(4)
)
YAS_FILES = (
    "c_tar_001.yas",
    "c_sho_001.yas",
    "c_hit_001.yas",
    "c_hit_002.yas",
    "e_sodo_001.yas",
    "e_jiwa_001.yas",
    "e_jien_001.yas",
)
PNG_FILES = ("cannon_001.png", "effect_001.png", "effect_003.png")
ENGLISH_FILES = (
    "Game.strings",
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
    *YAS_FILES,
    *PNG_FILES,
    *(f"English.lproj/{name}" for name in ENGLISH_FILES),
)
GENERATED_NAMES = ("resource_manifest.json", "RUN_VIEWER.txt", "RUN_VIEWER.bat")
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

    for relative in YAS_FILES:
        if (output_root / relative).read_bytes()[:4] != b"YAS\0":
            raise ValueError(f"{relative} has an invalid YAS signature")

    for relative in PNG_FILES:
        if (output_root / relative).read_bytes()[:8] != b"\x89PNG\r\n\x1a\n":
            raise ValueError(f"{relative} has an invalid PNG signature")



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


def catalogued_map32_tile_files(repository_payload_directory: Path) -> tuple[str, ...]:
    # The catalog is deliberately at the companion repository root, not in
    # the app directory. Its relative_path values describe the fully expanded
    # game filesystem even though GitHub stores some resources in ZIP parts.
    repository_root = repository_payload_directory.parent.parent
    catalog_path = repository_root / "file_catalog.csv"
    if not catalog_path.is_file():
        raise ValueError(
            f"repository root file_catalog.csv is missing: {catalog_path}"
        )

    app_relative_path = repository_payload_directory.relative_to(repository_root).as_posix()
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


def stage_pvr_map_tiles(
    repository_payload_directory: Path,
    output_directory: Path,
    tile_files: tuple[str, ...],
    *,
    overwrite: bool,
) -> list[dict[str, Any]]:
    staged: list[dict[str, Any]] = []
    raw_sources = [
        repository_payload_directory / relative for relative in tile_files
    ]
    if all(path.is_file() for path in raw_sources):
        for relative, source in zip(tile_files, raw_sources):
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

    part_paths = [repository_payload_directory / name for name in REPOSITORY_PVR_ZIP_PARTS]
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


def prepare_free_map_resources(
    repository_payload_directory: Path,
    output_directory: Path,
    *,
    overwrite: bool = False,
) -> dict[str, Any]:
    repository_payload_directory = repository_payload_directory.expanduser().resolve()
    output_directory = output_directory.expanduser().resolve()
    if not repository_payload_directory.is_dir():
        raise ValueError(f"repository Payload storage directory does not exist: {repository_payload_directory}")

    if (
        output_directory == repository_payload_directory
        or repository_payload_directory in output_directory.parents
        or output_directory in repository_payload_directory.parents
    ):
        raise ValueError(
            "repository storage input and loose runtime output must be separate, non-nested folders"
        )
    if output_directory.is_symlink():
        raise ValueError(f"output directory must not be a symbolic link: {output_directory}")
    if output_directory.exists() and not output_directory.is_dir():
        raise ValueError(f"output path is not a directory: {output_directory}")

    missing_archives = [
        name for name in ARCHIVE_NAMES if not (repository_payload_directory / name).is_file()
    ]
    if missing_archives:
        raise ValueError(
            f"{repository_payload_directory} is missing repository storage containers: "
            + ", ".join(missing_archives)
        )

    map32_tile_files = catalogued_map32_tile_files(repository_payload_directory)
    has_extracted_tiles = all(
        (repository_payload_directory / relative).is_file() for relative in map32_tile_files
    )
    has_repository_storage_parts = all(
        (repository_payload_directory / name).is_file() for name in REPOSITORY_PVR_ZIP_PARTS
    )
    if not has_extracted_tiles and not has_repository_storage_parts:
        raise ValueError(
            "catalogued loose map32 .pvr files and repository-only PVR ZIP "
            "storage parts are both absent"
        )
    if not overwrite:
        existing_tiles = [
            relative for relative in map32_tile_files
            if (output_directory / relative).exists()
        ]
        if existing_tiles:
            raise FileExistsError(
                "map texture files already exist; use --overwrite to replace them: "
                + ", ".join(existing_tiles)
            )

    output_directory.mkdir(parents=True, exist_ok=True)

    # Read every ZIP directory first. Refuse conflicts before extracting
    # anything, rather than discovering a clash halfway through a copy.
    all_members: list[dict[str, Any]] = []
    seen_paths: set[str] = set()
    for archive_name in ARCHIVE_NAMES:
        archive_path = repository_payload_directory / archive_name
        for item in inspect_archive(archive_path, output_directory):
            relative = PurePosixPath(item["member"]).as_posix()
            if relative in seen_paths:
                raise ValueError(f"duplicate output path across archives: {relative}")
            seen_paths.add(relative)
            target = output_directory.joinpath(*PurePosixPath(relative).parts)
            if target.exists() and not overwrite:
                raise FileExistsError(
                    f"{target} already exists; use --overwrite to replace it"
                )
            if target.is_dir():
                raise IsADirectoryError(f"archive file would replace a directory: {target}")
            all_members.append(item)

    for generated_name in GENERATED_NAMES:
        generated_path = output_directory / generated_name
        if generated_path.exists() and not overwrite:
            raise FileExistsError(
                f"{generated_path} already exists; use --overwrite to replace it"
            )

    repository_container_manifest: list[dict[str, Any]] = []
    extracted_files: list[dict[str, Any]] = []
    for archive_name in ARCHIVE_NAMES:
        archive_path = repository_payload_directory / archive_name
        archive_manifest.append({
            "name": archive_name,
            "source_path": archive_path.relative_to(repository_payload_directory).as_posix(),
            "size_bytes": archive_path.stat().st_size,
            "sha256": sha256_file(archive_path),
        })
        extracted_files.extend(extract_archive(
            archive_path, output_directory, overwrite=overwrite
        ))

    pvr_map_tiles = stage_pvr_map_tiles(
        repository_payload_directory, output_directory, map32_tile_files,
        overwrite=overwrite
    )
    validate_prepared_resources(output_directory)
    for relative in map32_tile_files:
        staged_path = output_directory / relative
        if not staged_path.is_file():
            raise ValueError(f"loose runtime PVR tile was not staged: {relative}")

    required_files = (*REQUIRED_FILES, *map32_tile_files)
    required_hashes = {
        relative: sha256_file(output_directory / relative)
        for relative in required_files
    }
    manifest = {
        "repository_storage_directory": str(repository_payload_directory),
        "game_filesystem_catalog": str(repository_payload_directory.parent.parent / "file_catalog.csv"),
        "source_layout": (
            "file_catalog.csv at repository root is the inventory of the expanded "
            "game app filesystem. ZIP containers and pvr.zip.001..004 are only the "
            "companion repository's storage representation. This preparation step "
            "expands the required members into loose runtime files; no ZIP is copied "
            "to the runtime folder or opened by the game executable."
        ),
        "repository_expansion_rule": (
            "During local preparation only, root-level repository-container "
            "members become loose files in the output root; prefixed entries "
            "preserve their subdirectories."
        ),
        "output_resource_root": str(output_directory),
        "runtime_path_rule": (
            "The Windows viewer defaults to the directory containing its EXE. "
            "freemap.dat and shared YAS files are at that root; English.lproj "
            "is a child directory."
        ),
        "repository_storage_containers_expanded": archive_manifest,
        "extracted_file_count": len(extracted_files),
        "extracted_files": extracted_files,
        "pvr_map_tiles": pvr_map_tiles,
        "required_files": list(required_files),
        "required_file_sha256": required_hashes,
        "repository_containers_not_expanded_for_this_viewer": {
            "m4a.zip and wav.zip": (
                "These are repository storage containers for original audio files. "
                "Audio playback is not yet connected."
            ),
            "French.lproj.zip, German.lproj.zip, Japanese.lproj.zip and Spanish.lproj.7z": (
                "These repository storage containers hold other locale files; this "
                "playtest viewer currently loads English."
            ),
        },
        "default_launch": [
            "hnr_sdl3_free_map_viewer.exe",
            "--section",
            "31",
        ],
    }

    (output_directory / "resource_manifest.json").write_text(
        json.dumps(manifest, ensure_ascii=False, indent=2) + "\n",
        encoding="utf-8",
    )
    instructions = (
        "Hills and Rivers Remain — Windows Free Map resources\n\n"
        "ZIP containers exist only in the companion GitHub repository as a\n"
        "storage workaround. They are not part of the original game filesystem.\n"
        "This step expands their members into loose files in this runtime folder;\n"
        "the game executable never reads a ZIP archive.\n\n"
        "LAUNCH:\n"
        "1. Copy hnr_sdl3_free_map_viewer.exe (Win32/x86 or x64) into this folder.\n"
        "2. Double-click RUN_VIEWER.bat. It opens section 31 by default.\n"
        "3. This bundle currently contains map32 terrain for section 31.\n\n"
        "The viewer finds freemap.dat and shared YAS files beside its own EXE,\n"
        "and English.lproj below that directory. It does not depend on the\n"
        "working directory from which Windows starts the process. The BAT file\n"
        "uses %~dp0 and disables delayed expansion to preserve paths with spaces,\n"
        "Cyrillic characters and exclamation marks.\n\n"
        "This preparation expands the repository's dat/yas/png/English storage\n"
        "containers and also writes the sixteen catalogued map32 .pvr files as\n"
        "loose files beside the EXE. The viewer opens those .pvr files directly.\n"
        "The PVR ZIP parts are not copied into this folder or used at runtime.\n\n"
        "Audio and other-language repository containers are not expanded yet.\n"
        "See resource_manifest.json for repository inputs and loose output files.\n"
    )
    (output_directory / "RUN_VIEWER.txt").write_text(
        instructions, encoding="utf-8", newline="\n"
    )
    write_viewer_batch(output_directory)
    return manifest


def main() -> int:
    parser = argparse.ArgumentParser(
        description=(
            "Expand repository storage containers from Payload/<name>.app into "
            "the loose game filesystem layout described by root file_catalog.csv."
        )
    )
    parser.add_argument(
        "--repository-payload-dir", "--app-dir",
        dest="repository_payload_directory",
        required=True, type=Path,
        help=(
            "Payload/<name>.app path in the companion GitHub checkout; ZIP files "
            "there are repository storage containers, not files in the original game"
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
            args.repository_payload_directory, args.output_dir, overwrite=args.overwrite
        )
    except (OSError, ValueError) as exc:
        parser.error(str(exc))

    print(
        f"Expanded {manifest['extracted_file_count']} loose files from "
        f"{len(manifest['repository_storage_containers_expanded'])} repository storage containers "
        f"and staged {len(manifest['pvr_map_tiles'])} loose PVR files into "
        f"{args.output_dir.resolve()}"
    )
    print("Copy hnr_sdl3_free_map_viewer.exe into that folder, then run RUN_VIEWER.bat.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
