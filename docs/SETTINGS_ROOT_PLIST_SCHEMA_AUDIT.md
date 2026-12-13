# Settings.bundle Root.plist — preference schema audit

Date: 2026-12-13

## Source identity and format

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- `Settings.bundle/Root.plist` size: 1,489 bytes.
- SHA-256: `3c0bc6a4d6b74a73c2be5a2d0913c075b2d8c1c6ed51d609c2765c34af2e4243`.
- The file begins with `<?xml` and is a valid XML property list (`plutil -lint` succeeds). It is not a binary plist.
- The reduced archive's `Settings.bundle` contains exactly this `Root.plist` and five localized `Root.strings` resources: English, French, German, Japanese and Spanish. No additional Settings bundle resources were present in that archive subtree.

## Top-level schema

| Key | Exact decoded value / type |
|---|---|
| `StringsTable` | `Root` (string) |
| `Title` | `YOUR_PROJECT_NAME` (string, literal) |
| `PreferenceSpecifiers` | array of 6 dictionaries |

`StringsTable = Root` pairs the preference title identifiers with the corresponding five locale-specific `Root.strings` dictionaries documented in `SETTINGS_ROOT_STRINGS_AUDIT.md`. The top-level title `YOUR_PROJECT_NAME` is a literal schema value and is not one of the four Root.strings keys; no actual product title is inferred.

## All six PreferenceSpecifiers

| Index | Type | Title | Key | Other values |
|---:|---|---|---|---|
| 0 | `PSGroupSpecifier` | `Volume` | — | no additional fields |
| 1 | `PSSliderSpecifier` | — | `volume` | `MinimumValue=0`, `MaximumValue=1`, `DefaultValue=0.5` |
| 2 | `PSGroupSpecifier` | empty string | — | no additional fields |
| 3 | `PSToggleSwitchSpecifier` | `BGM` | `bgm` | `DefaultValue=true` |
| 4 | `PSToggleSwitchSpecifier` | `SE` | `se` | `DefaultValue=true` |
| 5 | `PSToggleSwitchSpecifier` | `FixOrientation` | `fix_orientation` | `DefaultValue=true` |

All values were decoded from the original XML plist. The numeric slider bounds are integers and its default is a real number; the three toggle defaults are Boolean true values, not the strings `true`.

## Cross-check against the five Root.strings files

| Preference specifier title identifier | Localized Root.strings key | English | French | German | Japanese | Spanish |
|---|---|---|---|---|---|---|
| Volume group | `Volume` | `Volume` | `Volume` | `Lautstärke` | `音量` | `Volumen` |
| BGM toggle | `BGM` | `BGM` | `Musique` | `Musik` | `BGM` | `Música` |
| SE toggle | `SE` | `SE` | `ES` | `Soundeffekte` | `SE` | `Efectos` |
| Orientation toggle | `FixOrientation` | `Fix screen orientation` | `Orientation écran` | `Bildschirm neu ausrichten` | `画面方向の固定` | `Ajustar orientación pantalla` |

The blank second group specifier has an empty title and therefore has no matching localized label in the four-key Root.strings schema. The `volume` slider key is a preference storage key, not a localized title key.

## Confirmed conclusion and evidence boundary

**Confirmed:** archive subtree inventory; Root.plist hash/size/XML format; all top-level fields; six ordered preference specifiers with exact types, title identifiers, keys, numeric bounds and default values; mapping of the four localized title identifiers to the five Root.strings dictionaries.

**Not claimed:** that the Settings UI was launched on a device, that the operating system displayed every specifier exactly as this static schema describes, or that these defaults were observed being written to persistent preferences. This is static resource/schema evidence only.

## Reproducible Root.strings parser

`tools/inspect_settings_root_strings.py` provides a read-only, strict parser for the five UTF-8-BOM OpenStep Root.strings dictionaries. It preserves source bytes, emits each original size/hash and decoded mapping, and has 14 regression tests. Run `python tools/inspect_settings_root_strings.py "Hills and Rivers Remain.zip" --json`. It is scoped to the quoted string-pair grammar in these resources, not the full OpenStep plist language.