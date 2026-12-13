#!/usr/bin/env python3
"""Read-only parser for UTF-8-BOM Settings.bundle/*/Root.strings files.

This intentionally supports only the dictionary grammar present in the
supplied Settings Root.strings resources: a UTF-8 BOM, whitespace/comments,
and quoted string key = quoted string value; statements. It is not a general
OpenStep property-list parser. Unsupported syntax fails closed. Source ZIP
members are read only and their original bytes are never rewritten.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import sys
import zipfile
from dataclasses import asdict, dataclass
from pathlib import Path
from typing import Any

UTF8_BOM = b"\xef\xbb\xbf"
SETTINGS_ROOT_RE = re.compile(r"(?:^|/)Settings\.bundle/([^/]+)\.lproj/Root\.strings$")


class SettingsStringsError(ValueError):
    """Invalid archive or unsupported/invalid Settings Root.strings syntax."""


class _OpenStepStringsParser:
    def __init__(self, text: str, source: str) -> None:
        self.text = text
        self.source = source
        self.pos = 0

    def _error(self, message: str) -> SettingsStringsError:
        line = self.text.count("\n", 0, self.pos) + 1
        last_newline = self.text.rfind("\n", 0, self.pos)
        column = self.pos - last_newline
        return SettingsStringsError(f"{self.source}:{line}:{column}: {message}")

    def _skip_space_and_comments(self) -> None:
        text = self.text
        length = len(text)
        while self.pos < length:
            if text[self.pos].isspace():
                self.pos += 1
                continue
            if text.startswith("/*", self.pos):
                end = text.find("*/", self.pos + 2)
                if end < 0:
                    raise self._error("unterminated block comment")
                self.pos = end + 2
                continue
            if text.startswith("//", self.pos):
                end = text.find("\n", self.pos + 2)
                self.pos = length if end < 0 else end + 1
                continue
            break

    def _read_quoted_string(self) -> str:
        if self.pos >= len(self.text) or self.text[self.pos] != '"':
            raise self._error("expected a quoted string")
        self.pos += 1
        out: list[str] = []
        text = self.text
        while self.pos < len(text):
            char = text[self.pos]
            self.pos += 1
            if char == '"':
                return "".join(out)
            if char in "\r\n":
                raise self._error("unescaped line break inside quoted string")
            if char != "\\":
                out.append(char)
                continue
            if self.pos >= len(text):
                raise self._error("trailing backslash in quoted string")
            esc = text[self.pos]
            self.pos += 1
            simple = {
                '"': '"',
                "\\": "\\",
                "n": "\n",
                "r": "\r",
                "t": "\t",
                "b": "\b",
                "f": "\f",
            }
            if esc in simple:
                out.append(simple[esc])
                continue
            if esc in "01234567":
                digits = esc
                while len(digits) < 3 and self.pos < len(text) and text[self.pos] in "01234567":
                    digits += text[self.pos]
                    self.pos += 1
                out.append(chr(int(digits, 8)))
                continue
            if esc == "U":
                digits = text[self.pos:self.pos + 4]
                if len(digits) != 4 or any(c not in "0123456789abcdefABCDEF" for c in digits):
                    raise self._error("expected four hexadecimal digits after \\U")
                self.pos += 4
                code_unit = int(digits, 16)
                if 0xD800 <= code_unit <= 0xDBFF:
                    if not text.startswith("\\U", self.pos):
                        raise self._error("high surrogate must be followed by a low \\U surrogate")
                    low_digits = text[self.pos + 2:self.pos + 6]
                    if len(low_digits) != 4 or any(c not in "0123456789abcdefABCDEF" for c in low_digits):
                        raise self._error("invalid low surrogate escape")
                    low = int(low_digits, 16)
                    if not 0xDC00 <= low <= 0xDFFF:
                        raise self._error("high surrogate must be followed by a low surrogate")
                    self.pos += 6
                    scalar = 0x10000 + ((code_unit - 0xD800) << 10) + (low - 0xDC00)
                    out.append(chr(scalar))
                elif 0xDC00 <= code_unit <= 0xDFFF:
                    raise self._error("unpaired low surrogate escape")
                else:
                    out.append(chr(code_unit))
                continue
            raise self._error(f"unsupported escape sequence \\{esc}")
        raise self._error("unterminated quoted string")

    def parse(self) -> dict[str, str]:
        result: dict[str, str] = {}
        while True:
            self._skip_space_and_comments()
            if self.pos >= len(self.text):
                return result
            key = self._read_quoted_string()
            if key in result:
                raise self._error(f"duplicate key {key!r}")
            self._skip_space_and_comments()
            if self.pos >= len(self.text) or self.text[self.pos] != "=":
                raise self._error("expected '=' after key")
            self.pos += 1
            self._skip_space_and_comments()
            value = self._read_quoted_string()
            self._skip_space_and_comments()
            if self.pos >= len(self.text) or self.text[self.pos] != ";":
                raise self._error("expected ';' after value")
            self.pos += 1
            result[key] = value


def parse_openstep_strings(raw: bytes, source: str = "Root.strings") -> dict[str, str]:
    """Decode the restricted BOM-prefixed OpenStep dictionary grammar."""
    if not raw.startswith(UTF8_BOM):
        raise SettingsStringsError(f"{source}: missing UTF-8 BOM")
    try:
        text = raw[len(UTF8_BOM):].decode("utf-8", errors="strict")
    except UnicodeDecodeError as exc:
        raise SettingsStringsError(f"{source}: invalid UTF-8: {exc}") from exc
    dictionary = _OpenStepStringsParser(text, source).parse()
    if not dictionary:
        raise SettingsStringsError(f"{source}: dictionary is empty")
    return dictionary


@dataclass(frozen=True)
class SettingsStringsFile:
    path: str
    locale: str
    size: int
    sha256: str
    has_utf8_bom: bool
    entry_count: int
    keys: tuple[str, ...]
    values: dict[str, str]


@dataclass(frozen=True)
class SettingsStringsArchiveReport:
    archive_sha256: str
    archive_size: int
    file_count: int
    files: tuple[SettingsStringsFile, ...]

    def to_dict(self) -> dict[str, Any]:
        return {
            "archive_sha256": self.archive_sha256,
            "archive_size": self.archive_size,
            "file_count": self.file_count,
            "files": [asdict(item) for item in self.files],
        }


def scan_settings_root_strings(path: str | Path) -> SettingsStringsArchiveReport:
    """Parse all Settings.bundle locale Root.strings members in a ZIP/IPA."""
    source = Path(path)
    try:
        archive_bytes = source.read_bytes()
    except OSError as exc:
        raise SettingsStringsError(f"cannot read {source}: {exc}") from exc
    archive_digest = hashlib.sha256(archive_bytes).hexdigest()
    try:
        archive = zipfile.ZipFile(source, "r")
    except (OSError, zipfile.BadZipFile) as exc:
        raise SettingsStringsError(f"not a readable ZIP archive: {exc}") from exc

    files: list[SettingsStringsFile] = []
    try:
        for info in archive.infolist():
            match = SETTINGS_ROOT_RE.search(info.filename)
            if info.is_dir() or match is None:
                continue
            try:
                raw = archive.read(info)
            except (OSError, RuntimeError, zipfile.BadZipFile) as exc:
                raise SettingsStringsError(f"{info.filename}: ZIP read failed: {exc}") from exc
            values = parse_openstep_strings(raw, info.filename)
            files.append(SettingsStringsFile(
                path=info.filename,
                locale=match.group(1),
                size=len(raw),
                sha256=hashlib.sha256(raw).hexdigest(),
                has_utf8_bom=raw.startswith(UTF8_BOM),
                entry_count=len(values),
                keys=tuple(sorted(values)),
                values=dict(sorted(values.items())),
            ))
    finally:
        archive.close()

    if not files:
        raise SettingsStringsError("archive contains no Settings.bundle/*/Root.strings resources")
    locales = [item.locale for item in files]
    if len(set(locales)) != len(locales):
        raise SettingsStringsError("archive contains duplicate Settings Root.strings locales")
    return SettingsStringsArchiveReport(
        archive_sha256=archive_digest,
        archive_size=len(archive_bytes),
        file_count=len(files),
        files=tuple(sorted(files, key=lambda item: item.locale)),
    )


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path, help="input ZIP or IPA archive")
    parser.add_argument("--json", action="store_true", help="print complete JSON report")
    args = parser.parse_args(argv)
    try:
        report = scan_settings_root_strings(args.archive)
    except SettingsStringsError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2
    if args.json:
        print(json.dumps(report.to_dict(), ensure_ascii=False, indent=2))
    else:
        print(f"Archive SHA-256: {report.archive_sha256}")
        print(f"Settings Root.strings files: {report.file_count}")
        for item in report.files:
            print(f"{item.locale}: {item.entry_count} keys, {item.size} bytes, SHA-256 {item.sha256}")
        print("Validation: OK (restricted BOM/OpenStep dictionary grammar; source archive unchanged)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
