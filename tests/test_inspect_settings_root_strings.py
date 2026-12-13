import io
import tempfile
import unittest
import zipfile
from pathlib import Path

from tools.inspect_settings_root_strings import (
    SettingsStringsError,
    parse_openstep_strings,
    scan_settings_root_strings,
)

BOM = b"\xef\xbb\xbf"


def make_archive(members):
    output = io.BytesIO()
    with zipfile.ZipFile(output, "w", compression=zipfile.ZIP_DEFLATED) as archive:
        for name, data in members.items():
            archive.writestr(name, data)
    return output.getvalue()


class ParseOpenStepStringsTests(unittest.TestCase):
    def test_parses_bom_comments_unicode_and_common_escapes(self):
        raw = BOM + (
            '/* header */\n'
            '"plain" = "Lautstärke";\n'
            '// line comment\n'
            '"escaped" = "quote: \\" slash: \\\\ line\\nnext";\n'
            '"unicode" = "\\U97F3\\U91CF";\n'
            '"supplementary" = "\\UD83D\\UDE00";\n'
        ).encode("utf-8")
        parsed = parse_openstep_strings(raw, "fixture.strings")
        self.assertEqual(parsed["plain"], "Lautstärke")
        self.assertEqual(parsed["escaped"], 'quote: " slash: \\ line\nnext')
        self.assertEqual(parsed["unicode"], "音量")
        self.assertEqual(parsed["supplementary"], "😀")

    def test_parses_exact_settings_file_shape(self):
        raw = BOM + b'/* settings */\n"Volume" = "Volume";\n"BGM" = "Musique";\n'
        parsed = parse_openstep_strings(raw)
        self.assertEqual(parsed, {"Volume": "Volume", "BGM": "Musique"})

    def test_requires_utf8_bom(self):
        with self.assertRaisesRegex(SettingsStringsError, "missing UTF-8 BOM"):
            parse_openstep_strings(b'"key" = "value";')

    def test_rejects_non_utf8(self):
        with self.assertRaisesRegex(SettingsStringsError, "invalid UTF-8"):
            parse_openstep_strings(BOM + b'"key" = "\xff";')

    def test_rejects_unquoted_key(self):
        with self.assertRaisesRegex(SettingsStringsError, "expected a quoted string"):
            parse_openstep_strings(BOM + b'key = "value";')

    def test_rejects_unquoted_value(self):
        with self.assertRaisesRegex(SettingsStringsError, "expected a quoted string"):
            parse_openstep_strings(BOM + b'"key" = value;')

    def test_rejects_duplicate_keys(self):
        with self.assertRaisesRegex(SettingsStringsError, "duplicate key"):
            parse_openstep_strings(BOM + b'"key" = "one"; "key" = "two";')

    def test_rejects_missing_semicolon(self):
        with self.assertRaisesRegex(SettingsStringsError, "expected \';\'"):
            parse_openstep_strings(BOM + b'"key" = "value"')

    def test_rejects_unterminated_comment(self):
        with self.assertRaisesRegex(SettingsStringsError, "unterminated block comment"):
            parse_openstep_strings(BOM + b'/* comment')

    def test_rejects_unknown_escape(self):
        with self.assertRaisesRegex(SettingsStringsError, "unsupported escape"):
            parse_openstep_strings(BOM + b'"key" = "bad\\q";')

    def test_rejects_empty_dictionary(self):
        with self.assertRaisesRegex(SettingsStringsError, "dictionary is empty"):
            parse_openstep_strings(BOM + b'/* only comment */')


class ScanSettingsRootStringsTests(unittest.TestCase):
    def scan(self, members):
        with tempfile.TemporaryDirectory() as temp_dir:
            path = Path(temp_dir) / "fixture.zip"
            path.write_bytes(make_archive(members))
            original = path.read_bytes()
            report = scan_settings_root_strings(path)
            self.assertEqual(path.read_bytes(), original)
            return report

    def test_scans_and_hashes_localized_root_strings(self):
        english = BOM + b'"Volume" = "Volume"; "BGM" = "BGM";'
        french = BOM + '"Volume" = "Volume"; "BGM" = "Musique";'.encode("utf-8")
        report = self.scan({
            "Payload/Test.app/Settings.bundle/English.lproj/Root.strings": english,
            "Payload/Test.app/Settings.bundle/French.lproj/Root.strings": french,
            "Payload/Test.app/Game.strings": b"not settings",
        })
        self.assertEqual(report.file_count, 2)
        self.assertEqual([x.locale for x in report.files], ["English", "French"])
        self.assertEqual(report.files[0].values["BGM"], "BGM")
        self.assertEqual(report.files[1].values["BGM"], "Musique")
        self.assertTrue(all(x.has_utf8_bom for x in report.files))
        self.assertEqual(report.files[0].sha256, __import__("hashlib").sha256(english).hexdigest())

    def test_rejects_duplicate_locales(self):
        raw = BOM + b'"key" = "value";'
        with self.assertRaisesRegex(SettingsStringsError, "duplicate Settings Root.strings locales"):
            self.scan({
                "Settings.bundle/English.lproj/Root.strings": raw,
                "Other/Settings.bundle/English.lproj/Root.strings": raw,
            })

    def test_fails_when_archive_has_no_settings_roots(self):
        with self.assertRaisesRegex(SettingsStringsError, "contains no Settings.bundle"):
            self.scan({"Game.strings": b"bplist00not-used"})


if __name__ == "__main__":
    unittest.main()
