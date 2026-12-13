import io
import plistlib
import tempfile
import unittest
import zipfile
from pathlib import Path

from tools.inspect_strings_plists import StringsArchiveError, scan_strings_archive


def make_archive(members):
    output = io.BytesIO()
    with zipfile.ZipFile(output, "w", compression=zipfile.ZIP_DEFLATED) as archive:
        for name, data in members.items():
            archive.writestr(name, data)
    return output.getvalue()


class InspectStringsPlistsTests(unittest.TestCase):
    def scan(self, members):
        with tempfile.TemporaryDirectory() as temp_dir:
            path = Path(temp_dir) / "fixture.zip"
            path.write_bytes(make_archive(members))
            return scan_strings_archive(path)

    def test_exact_placeholders_keep_internal_spaces(self):
        binary = plistlib.dumps(
            {"a": "[red] [green ]", "b": "[green] [num] [num2] [sec]"},
            fmt=plistlib.FMT_BINARY,
        )
        report = self.scan({"Game.strings": binary})
        self.assertEqual(report.placeholder_occurrences, 6)
        self.assertEqual(report.placeholder_counts["[green ]"], 1)
        self.assertEqual(report.placeholder_counts["[green]"], 1)

    def test_crlf_trailing_space_empty_and_percent_categories(self):
        binary = plistlib.dumps(
            {"dialogue": "one\r\ntwo  ", "empty": "",
             "url": "https://example.invalid/a%2Fb%3Fq%3D1",
             "percent": "Offer 50% off", "lf": "one\ntwo"},
            fmt=plistlib.FMT_BINARY,
        )
        report = self.scan({"Localizable.strings": binary})
        self.assertEqual(report.crlf_value_count, 1)
        self.assertEqual(report.lf_only_value_count, 1)
        self.assertEqual(report.trailing_space_value_count, 1)
        self.assertEqual(report.empty_value_count, 1)
        self.assertEqual(report.percent_value_count, 2)
        self.assertEqual(report.percent_escape_occurrences, 3)
        self.assertEqual(report.non_escape_percent_value_count, 1)

    def test_non_binary_settings_resources_are_separate(self):
        binary = plistlib.dumps({"key": "value"}, fmt=plistlib.FMT_BINARY)
        text = b"\xef\xbb\xbf/* settings */\n\"Title\" = \"Example\";\n"
        report = self.scan({"Game.strings": binary, "Settings.bundle/Root.strings": text})
        self.assertEqual(report.binary_plist_count, 1)
        self.assertEqual(report.non_binary_count, 1)
        other = next(item for item in report.files if item.format != "binary-plist")
        self.assertEqual(other.format, "utf8-bom-text")
        self.assertIsNone(other.entry_count)

    def test_semantic_round_trip_is_reported_without_claiming_byte_identity(self):
        binary = plistlib.dumps({"key": "text\r\nwith pad  "}, fmt=plistlib.FMT_BINARY)
        report = self.scan({"Game.strings": binary})
        self.assertEqual(report.semantic_round_trip_count, 1)
        self.assertTrue(report.files[0].semantic_round_trip)

    def test_non_string_values_are_rejected(self):
        binary = plistlib.dumps({"ok": "text", "bad": 1}, fmt=plistlib.FMT_BINARY)
        with self.assertRaises(StringsArchiveError):
            self.scan({"Game.strings": binary})

    def test_non_dictionary_root_is_rejected(self):
        binary = plistlib.dumps(["not", "a", "dictionary"], fmt=plistlib.FMT_BINARY)
        with self.assertRaises(StringsArchiveError):
            self.scan({"Game.strings": binary})

    def test_invalid_binary_plist_is_rejected(self):
        with self.assertRaises(StringsArchiveError):
            self.scan({"Game.strings": b"bplist00broken"})

    def test_unrelated_zip_members_are_ignored(self):
        binary = plistlib.dumps({"key": "value"}, fmt=plistlib.FMT_BINARY)
        report = self.scan({
            "Info.plist": plistlib.dumps({"name": "game"}),
            "Game.strings": binary,
            "image.png": b"not a plist",
        })
        self.assertEqual(report.strings_file_count, 1)
        self.assertEqual(report.binary_entry_count, 1)


if __name__ == "__main__":
    unittest.main()
