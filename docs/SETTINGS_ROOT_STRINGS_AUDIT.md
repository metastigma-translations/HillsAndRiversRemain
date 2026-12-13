# Settings.bundle Root.strings — five UTF-8-BOM OpenStep dictionaries

Date: 2026-12-13

## Source identity and format

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- All five files are under `Settings.bundle/<Locale>.lproj/Root.strings` in the original archive.
- Every file starts with UTF-8 BOM bytes `EF BB BF`, followed by an OpenStep text property list with one block comment and four quoted string key/value pairs.
- `plutil -lint` returned `OK` for all five; `plutil -convert json -o -` successfully decoded each dictionary. They are not binary plists and were not passed through the binary-only scanner.
- All five dictionaries have exactly the same four keys: `Volume`, `BGM`, `SE`, `FixOrientation`. No duplicate keys, additional entries, bracket placeholders, or empty values were observed in the source files.

## Exact resources and byte identity

| Locale | Size | SHA-256 | BOM | Validation |
|---|---:|---|---|---|
| English | 289 | `675c04bc51ee5569b5a69d19dedbb4880b9a4bcf2a85fbf3079e2082d0bb5a2e` | `EF BB BF` | plist OK |
| French | 289 | `d420e0f62d5a68e2bd0795528873f69015ef71dc8925e40e132bdc6d5922910f` | `EF BB BF` | plist OK |
| German | 309 | `2f107af9cf0304a414ea78792702a7fcf4e03148188eaceca87c251eb6c466b6` | `EF BB BF` | plist OK |
| Japanese | 288 | `b73a415c2cb33e329bbe84e5823694a04889423d62e075dffc641312dfaf5c82` | `EF BB BF` | plist OK |
| Spanish | 306 | `65698740f0389529cf93b3fc5ba4fc5bcd98b872733d28f926b41555f5c3b096` | `EF BB BF` | plist OK |

## Parsed localization values

| Key | English | French | German | Japanese | Spanish |
|---|---|---|---|---|---|
| `Volume` | `Volume` | `Volume` | `Lautstärke` | `音量` | `Volumen` |
| `BGM` | `BGM` | `Musique` | `Musik` | `BGM` | `Música` |
| `SE` | `SE` | `ES` | `Soundeffekte` | `SE` | `Efectos` |
| `FixOrientation` | `Fix screen orientation` | `Orientation écran` | `Bildschirm neu ausrichten` | `画面方向の固定` | `Ajustar orientación pantalla` |

These are the decoded dictionary values; the source files themselves are unchanged. UTF-8 characters are shown as decoded text, while the BOM and original byte hashes are preserved in the identity table.

## Relationship to the earlier archive census

The original 61-file `.strings` census remains 56 binary game dictionaries plus these five non-binary Settings dictionaries. The binary-plist scanner correctly classified these five as `utf8-bom-text` and did not attempt to decode them as binary plists. This note completes the separate Settings text-dictionary parse.

## Evidence boundary / next step

**Confirmed:** all five raw file identities and lengths; UTF-8 BOM on each; successful OpenStep plist validation and JSON conversion; exact four-key schema; all 20 locale/key values.

**Not claimed:** that these Settings labels are wired to a live Settings UI on the current device or that every localized preference is available in all runtime contexts. The reduced archive contains these five text dictionaries; no on-device Settings presentation trace was captured.
## Reproducible read-only OpenStep parser

Added `tools/inspect_settings_root_strings.py` and 14 regression tests in `tests/test_inspect_settings_root_strings.py`.

Command:

```text
python tools/inspect_settings_root_strings.py "Hills and Rivers Remain.zip" --json
```

The tool parses only the resource grammar found in these five BOM-prefixed Settings files: C-style comments plus quoted string key/value statements terminated by semicolons. It supports the tested common escape forms, reports exact source SHA-256/size/keys/values, and fails closed on unsupported syntax, malformed UTF-8, missing BOM or duplicate keys. It is deliberately **not** a general OpenStep property-list parser and does not replace the binary-only `.strings` scanner. The source archive and members are never rewritten.

The original archive run reproduced all five locale files, four keys per file and the exact hashes/values recorded in this audit.