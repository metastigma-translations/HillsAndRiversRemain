#!/usr/bin/env python3
"""Read-only census of .strings resources in a ZIP/IPA archive.

Binary plist resources are parsed as dict[str, str]. Other .strings formats
are catalogued separately. The source archive is never modified. The plist
round-trip check is semantic, not byte-identical.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import plistlib
import re
import sys
import zipfile
from collections import Counter
from dataclasses import asdict, dataclass
from pathlib import Path
from typing import Any

BINARY_MAGIC = b"bplist00"
PLACEHOLDER_RE = re.compile(r"\[[^\[\]\r\n]+\]")
PERCENT_ESCAPE_RE = re.compile(r"%[0-9A-Fa-f]{2}")


class StringsArchiveError(ValueError):
    """Invalid archive or invalid binary .strings dictionary."""


@dataclass(frozen=True)
class StringsFileSummary:
    path: str
    format: str
    size: int
    entry_count: int | None = None
    placeholder_occurrences: int = 0
    placeholder_values: int = 0
    crlf_values: int = 0
    trailing_space_values: int = 0
    empty_values: int = 0
    percent_values: int = 0
    semantic_round_trip: bool | None = None


@dataclass(frozen=True)
class StringsArchiveReport:
    archive_sha256: str
    archive_size: int
    strings_file_count: int
    binary_plist_count: int
    non_binary_count: int
    binary_entry_count: int
    placeholder_occurrences: int
    placeholder_value_count: int
    placeholder_file_count: int
    placeholder_counts: dict[str, int]
    placeholder_files: dict[str, int]
    crlf_value_count: int
    lf_only_value_count: int
    lone_cr_value_count: int
    trailing_space_value_count: int
    empty_value_count: int
    percent_value_count: int
    percent_escape_occurrences: int
    non_escape_percent_value_count: int
    semantic_round_trip_count: int
    files: tuple[StringsFileSummary, ...]

    def to_dict(self) -> dict[str, Any]:
        return {
            "archive_sha256": self.archive_sha256,
            "archive_size": self.archive_size,
            "summary": {
                key: value for key, value in vars(self).items()
                if key not in {"archive_sha256", "archive_size", "placeholder_counts",
                               "placeholder_files", "files"}
            },
            "placeholder_counts": dict(sorted(self.placeholder_counts.items())),
            "placeholder_files": dict(sorted(self.placeholder_files.items())),
            "files": [asdict(item) for item in self.files],
        }


def _decode_binary_strings(path: str, raw: bytes) -> dict[str, str]:
    try:
        value = plistlib.loads(raw)
    except Exception as exc:
        raise StringsArchiveError(f"{path}: invalid binary plist: {exc}") from exc
    if not isinstance(value, dict):
        raise StringsArchiveError(f"{path}: plist root is {type(value).__name__}, not dict")
    for key, text in value.items():
        if not isinstance(key, str):
            raise StringsArchiveError(f"{path}: non-string key type {type(key).__name__}")
        if not isinstance(text, str):
            raise StringsArchiveError(
                f"{path}: value for {key!r} has non-string type {type(text).__name__}"
            )
    return value


def _non_binary_format(raw: bytes) -> str:
    if raw.startswith(b"\xef\xbb\xbf"):
        return "utf8-bom-text"
    if raw.lstrip().startswith(b"<?xml"):
        return "xml-text"
    return "other-text-or-unknown"


def scan_strings_archive(path: str | Path) -> StringsArchiveReport:
    """Inspect every .strings member in a ZIP/IPA without changing its bytes."""
    source = Path(path)
    try:
        archive_bytes = source.read_bytes()
    except OSError as exc:
        raise StringsArchiveError(f"cannot read {source}: {exc}") from exc
    digest = hashlib.sha256(archive_bytes).hexdigest()
    try:
        archive = zipfile.ZipFile(source, "r")
    except (OSError, zipfile.BadZipFile) as exc:
        raise StringsArchiveError(f"not a readable ZIP archive: {exc}") from exc

    files: list[StringsFileSummary] = []
    token_counts: Counter[str] = Counter()
    token_files: Counter[str] = Counter()
    totals: Counter[str] = Counter()
    binary_count = non_binary_count = entry_count = round_trip_count = 0

    try:
        for info in archive.infolist():
            if info.is_dir() or not info.filename.lower().endswith(".strings"):
                continue
            try:
                raw = archive.read(info)
            except (OSError, RuntimeError, zipfile.BadZipFile) as exc:
                raise StringsArchiveError(f"{info.filename}: ZIP read failed: {exc}") from exc
            if not raw.startswith(BINARY_MAGIC):
                non_binary_count += 1
                files.append(StringsFileSummary(
                    path=info.filename, format=_non_binary_format(raw), size=len(raw)
                ))
                continue

            binary_count += 1
            dictionary = _decode_binary_strings(info.filename, raw)
            entry_count += len(dictionary)
            current: Counter[str] = Counter()
            for text in dictionary.values():
                matches = PLACEHOLDER_RE.findall(text)
                if matches:
                    current["placeholder_values"] += 1
                    current["placeholder_occurrences"] += len(matches)
                    token_counts.update(matches)
                if "\r\n" in text:
                    current["crlf_values"] += 1
                without_crlf = text.replace("\r\n", "")
                if "\n" in without_crlf:
                    current["lf_only_values"] += 1
                if "\r" in without_crlf:
                    current["lone_cr_values"] += 1
                if text.endswith(" "):
                    current["trailing_space_values"] += 1
                if text == "":
                    current["empty_values"] += 1
                if "%" in text:
                    current["percent_values"] += 1
                    current["percent_escape_occurrences"] += len(
                        PERCENT_ESCAPE_RE.findall(text)
                    )
                    if PERCENT_ESCAPE_RE.search(text) is None:
                        current["non_escape_percent_values"] += 1

            # Semantic equality only; plistlib may serialize a different byte layout.
            try:
                restored = plistlib.loads(
                    plistlib.dumps(dictionary, fmt=plistlib.FMT_BINARY)
                )
            except Exception as exc:
                raise StringsArchiveError(
                    f"{info.filename}: semantic plist round-trip failed: {exc}"
                ) from exc
            if restored != dictionary:
                raise StringsArchiveError(
                    f"{info.filename}: semantic round-trip changed decoded dictionary"
                )
            round_trip_count += 1
            totals.update(current)
            if current["placeholder_occurrences"]:
                token_files[info.filename] = current["placeholder_occurrences"]
            files.append(StringsFileSummary(
                path=info.filename,
                format="binary-plist",
                size=len(raw),
                entry_count=len(dictionary),
                placeholder_occurrences=current["placeholder_occurrences"],
                placeholder_values=current["placeholder_values"],
                crlf_values=current["crlf_values"],
                trailing_space_values=current["trailing_space_values"],
                empty_values=current["empty_values"],
                percent_values=current["percent_values"],
                semantic_round_trip=True,
            ))
    finally:
        archive.close()

    return StringsArchiveReport(
        archive_sha256=digest,
        archive_size=len(archive_bytes),
        strings_file_count=len(files),
        binary_plist_count=binary_count,
        non_binary_count=non_binary_count,
        binary_entry_count=entry_count,
        placeholder_occurrences=sum(token_counts.values()),
        placeholder_value_count=totals["placeholder_values"],
        placeholder_file_count=len(token_files),
        placeholder_counts=dict(token_counts),
        placeholder_files=dict(token_files),
        crlf_value_count=totals["crlf_values"],
        lf_only_value_count=totals["lf_only_values"],
        lone_cr_value_count=totals["lone_cr_values"],
        trailing_space_value_count=totals["trailing_space_values"],
        empty_value_count=totals["empty_values"],
        percent_value_count=totals["percent_values"],
        percent_escape_occurrences=totals["percent_escape_occurrences"],
        non_escape_percent_value_count=totals["non_escape_percent_values"],
        semantic_round_trip_count=round_trip_count,
        files=tuple(files),
    )


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path, help="input IPA or ZIP archive")
    parser.add_argument("--json", action="store_true", help="print complete JSON report")
    args = parser.parse_args(argv)
    try:
        report = scan_strings_archive(args.archive)
    except StringsArchiveError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2
    if args.json:
        print(json.dumps(report.to_dict(), ensure_ascii=False, indent=2))
    else:
        summary = report.to_dict()["summary"]
        print(f"Archive SHA-256: {report.archive_sha256}")
        for key, value in summary.items():
            print(f"{key}: {value}")
        print("Placeholder tokens:")
        for token, count in sorted(report.placeholder_counts.items()):
            print(f"  {token}: {count}")
        print("Validation: OK (semantic plist equality only; archive unchanged)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
