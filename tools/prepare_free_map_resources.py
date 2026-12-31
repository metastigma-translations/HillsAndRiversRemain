#!/usr/bin/env python3
"""Prepare a Windows Free Map resource directory from the original app archives."""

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
REQUIRED_FILES = (
    "freemap.dat",
    "c_tar_001.yas",
    "c_sho_001.yas",
    "c_hit_001.yas",
    "c_hit_002.yas",
    "e_sodo_001.yas",
    "e_jiwa_001.yas",
    "e_jien_001.yas",
    "cannon_001.png",
    "effect_001.png",
    "effect_003.png",
    "English.lproj/Game.strings",
)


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
        member.is_absolute()
        or not member.parts
        or any(part in ("", ".", "..") for part in member.parts)
        or (member.parts and ":" in member.parts[0])
    ):
        raise ValueError(f"unsafe ZIP member path: {member_name!r}")

    root_resolved = root.resolve()
    target = root.joinpath(*member.parts)
    target_resolved = target.resolve()
    if target_resolved != root_resolved and root_resolved not in target_resolved.parents:
        raise ValueError(f"ZIP member escapes output directory: {member_name!r}")
    return target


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
                "size": info.file_size,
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

    for relative in (
        "c_tar_001.yas",
        "c_sho_001.yas",
        "c_hit_001.yas",
        "c_hit_002.yas",
        "e_sodo_001.yas",
        "e_jiwa_001.yas",
        "e_jien_001.yas",
    ):
        if (output_root / relative).read_bytes()[:4] != b"YAS\0":
            raise ValueError(f"{relative} has an invalid YAS signature")

    for relative in (
        "cannon_001.png",
        "effect_001.png",
        "effect_003.png",
    ):
        if (output_root / relative).read_bytes()[:8] != b"\x89PNG\r\n\x1a\n":
            raise ValueError(f"{relative} has an invalid PNG signature")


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

    missing_archives = [
        name for name in ARCHIVE_NAMES if not (app_directory / name).is_file()
    ]
    if missing_archives:
        raise ValueError(
            f"{app_directory} is missing required original archives: "
            + ", ".join(missing_archives)
        )

    if output_directory.exists() and not output_directory.is_dir():
        raise ValueError(f"output path is not a directory: {output_directory}")
    output_directory.mkdir(parents=True, exist_ok=True)

    archive_manifest = []
    extracted_files: list[dict[str, Any]] = []
    for archive_name in ARCHIVE_NAMES:
        archive_path = app_directory / archive_name
        archive_manifest.append({
            "name": archive_name,
            "size": archive_path.stat().st_size,
            "sha256": sha256_file(archive_path),
        })
        extracted_files.extend(extract_archive(
            archive_path, output_directory, overwrite=overwrite
        ))

    validate_prepared_resources(output_directory)

    manifest = {
        "source_app_directory": str(app_directory),
        "archives": archive_manifest,
        "extracted_file_count": len(extracted_files),
        "extracted_files": extracted_files,
        "required_files": list(REQUIRED_FILES),
        "viewer_arguments": [
            str(output_directory / "freemap.dat"),
            "<section-id 0..39>",
            str(output_directory / "English.lproj"),
        ],
    }
    manifest_path = output_directory / "resource_manifest.json"
    instructions_path = output_directory / "RUN_VIEWER.txt"
    for path in (manifest_path, instructions_path):
        if path.exists() and not overwrite:
            raise FileExistsError(
                f"{path} already exists; use --overwrite to replace it"
            )

    manifest_path.write_text(
        json.dumps(manifest, ensure_ascii=False, indent=2) + "\n",
        encoding="utf-8",
    )
    instructions = (
        "Original Hills and Rivers Remain Free Map resources are prepared.\n\n"
        "Run the viewer, replacing <section-id> with the desired index 0..39:\n\n"
        'hnr_sdl3_free_map_viewer.exe "'
        + str(output_directory / "freemap.dat")
        + '" <section-id> "'
        + str(output_directory / "English.lproj")
        + '"\n\n'
        "The shared YAS and PNG resources are extracted beside freemap.dat. "
        "Original CgBI atlases used by the current SDL textured effects are "
        "also embedded in the Windows viewer build.\n"
    )
    instructions_path.write_text(instructions, encoding="utf-8", newline="\n")
    return manifest


def main() -> int:
    parser = argparse.ArgumentParser(
        description=(
            "Extract dat.zip, yas.zip, png.zip and English.lproj.zip from the "
            "original app bundle into a folder accepted by the SDL3 Free Map viewer."
        )
    )
    parser.add_argument(
        "--app-dir", required=True, type=Path,
        help="directory containing the four original ZIP archives",
    )
    parser.add_argument(
        "--output-dir", required=True, type=Path,
        help="directory where the Free Map resources will be extracted",
    )
    parser.add_argument(
        "--overwrite", action="store_true",
        help="replace existing extracted files in the output directory",
    )
    args = parser.parse_args()
    try:
        manifest = prepare_free_map_resources(
            args.app_dir, args.output_dir, overwrite=args.overwrite
        )
    except (OSError, ValueError) as exc:
        parser.error(str(exc))

    print(
        f"Prepared {manifest['extracted_file_count']} files in "
        f"{args.output_dir.resolve()}"
    )
    print(f"Instructions: {args.output_dir.resolve() / 'RUN_VIEWER.txt'}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
