#!/usr/bin/env python3
"""Stage Windows Free Map resources from the original app's ZIP files.

The ZIP files are stored under Payload/<name>.app in the companion repository.
Each archive is extracted into the output equivalent of that same directory:
root-level members stay at the output root and directory prefixes are retained.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import shutil
import stat
import zipfile
from pathlib import Path, PurePosixPath
from typing import Any

ARCHIVE_NAMES = ("dat.zip", "yas.zip", "png.zip", "English.lproj.zip")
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
    app_directory: Path,
    output_directory: Path,
    *,
    overwrite: bool = False,
) -> dict[str, Any]:
    app_directory = app_directory.expanduser().resolve()
    output_directory = output_directory.expanduser().resolve()
    if not app_directory.is_dir():
        raise ValueError(f"app directory does not exist: {app_directory}")

    if (
        output_directory == app_directory
        or app_directory in output_directory.parents
        or output_directory in app_directory.parents
    ):
        raise ValueError(
            "source .app and output directory must be separate, non-nested folders"
        )
    if output_directory.is_symlink():
        raise ValueError(f"output directory must not be a symbolic link: {output_directory}")
    if output_directory.exists() and not output_directory.is_dir():
        raise ValueError(f"output path is not a directory: {output_directory}")

    missing_archives = [
        name for name in ARCHIVE_NAMES if not (app_directory / name).is_file()
    ]
    if missing_archives:
        raise ValueError(
            f"{app_directory} is missing required source archives: "
            + ", ".join(missing_archives)
        )

    output_directory.mkdir(parents=True, exist_ok=True)

    # Read every ZIP directory first. Refuse conflicts before extracting
    # anything, rather than discovering a clash halfway through a copy.
    all_members: list[dict[str, Any]] = []
    seen_paths: set[str] = set()
    for archive_name in ARCHIVE_NAMES:
        archive_path = app_directory / archive_name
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

    archive_manifest: list[dict[str, Any]] = []
    extracted_files: list[dict[str, Any]] = []
    for archive_name in ARCHIVE_NAMES:
        archive_path = app_directory / archive_name
        archive_manifest.append({
            "name": archive_name,
            "source_path": archive_path.relative_to(app_directory).as_posix(),
            "size_bytes": archive_path.stat().st_size,
            "sha256": sha256_file(archive_path),
        })
        extracted_files.extend(extract_archive(
            archive_path, output_directory, overwrite=overwrite
        ))

    validate_prepared_resources(output_directory)

    required_hashes = {
        relative: sha256_file(output_directory / relative)
        for relative in REQUIRED_FILES
    }
    manifest = {
        "source_app_directory": str(app_directory),
        "source_layout": (
            "ZIP files are stored inside Payload/<name>.app. Every archive entry "
            "is extracted into this output root with its internal relative path intact."
        ),
        "extraction_rule": (
            "Root-level ZIP members become files beside the ZIP; entries with "
            "a folder prefix create that folder below the ZIP's parent."
        ),
        "output_resource_root": str(output_directory),
        "runtime_path_rule": (
            "The Windows viewer defaults to the directory containing its EXE. "
            "freemap.dat and shared YAS files are at that root; English.lproj "
            "is a child directory."
        ),
        "archives_extracted": archive_manifest,
        "extracted_file_count": len(extracted_files),
        "extracted_files": extracted_files,
        "required_files": list(REQUIRED_FILES),
        "required_file_sha256": required_hashes,
        "archives_not_yet_used_by_this_viewer": {
            "pvr.zip.001..004": (
                "Contains the original PVR map textures; PVR map-tile loading "
                "and rendering are not yet connected to this SDL viewer."
            ),
            "m4a.zip and wav.zip": (
                "Original audio is present but playback is not yet connected."
            ),
            "French.lproj.zip, German.lproj.zip, Japanese.lproj.zip and Spanish.lproj.7z": (
                "Other language resources are present; this playtest viewer currently loads English."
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
        "The source ZIP files are stored inside Payload/国破れて山河.app in the\n"
        "companion repository. This script extracts archive entries into this\n"
        "folder while preserving each member path. Root-level files remain at\n"
        "this folder's root; English.lproj/Game.strings becomes\n"
        "English.lproj\\Game.strings. Nothing is flattened.\n\n"
        "LAUNCH:\n"
        "1. Copy hnr_sdl3_free_map_viewer.exe (Win32/x86 or x64) into this folder.\n"
        "2. Double-click RUN_VIEWER.bat. It opens section 31 by default.\n"
        "3. To choose another section, run: RUN_VIEWER.bat 32\n\n"
        "The viewer finds freemap.dat and shared YAS files beside its own EXE,\n"
        "and English.lproj below that directory. It does not depend on the\n"
        "working directory from which Windows starts the process. The BAT file\n"
        "uses %~dp0 and disables delayed expansion to preserve paths with spaces,\n"
        "Cyrillic characters and exclamation marks.\n\n"
        "This preparation extracts dat.zip, yas.zip, png.zip and English.lproj.zip.\n"
        "The original PVR, audio and other-language archives remain in the source\n"
        "repository; they are deferred because their runtime paths are not yet\n"
        "connected to this viewer. They are not missing from the original game.\n\n"
        "See resource_manifest.json for source archive hashes and extracted paths.\n"
    )
    (output_directory / "RUN_VIEWER.txt").write_text(
        instructions, encoding="utf-8", newline="\n"
    )
    write_viewer_batch(output_directory)
    return manifest


def main() -> int:
    parser = argparse.ArgumentParser(
        description=(
            "Extract dat.zip, yas.zip, png.zip and English.lproj.zip from the "
            "real Payload/<name>.app directory. Archive member paths are preserved."
        )
    )
    parser.add_argument(
        "--app-dir", required=True, type=Path,
        help="Payload/<name>.app directory containing the source ZIP files",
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
            args.app_dir, args.output_dir, overwrite=args.overwrite
        )
    except (OSError, ValueError) as exc:
        parser.error(str(exc))

    print(
        f"Extracted {manifest['extracted_file_count']} files "
        f"from {len(manifest['archives_extracted'])} ZIP archives into "
        f"{args.output_dir.resolve()}"
    )
    print("Copy hnr_sdl3_free_map_viewer.exe into that folder, then run RUN_VIEWER.bat.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
