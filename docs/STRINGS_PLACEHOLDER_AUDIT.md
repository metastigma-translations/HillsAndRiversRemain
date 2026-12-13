# Binary .strings placeholder and whitespace audit

Date: 2026-12-13

## Input identity and scope

Input: original project archive `Hills and Rivers Remain.zip`.

SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.

This audit enumerates every `.strings` resource in the supplied archive. It does not modify or reserialize source resources.

## Confirmed format census

| Measure | Result |
|---|---:|
| All `.strings` files | 61 |
| Binary property lists (`bplist00`) | 56 |
| Other `.strings` resources | 5 |
| Binary plists that parsed successfully | 56 / 56 |
| Entries across binary dictionaries | 1,375 |
| Binary-dictionary values of type string | 1,375 / 1,375 |

The five non-binary resources are localized `Settings.bundle/*/Root.strings` files; each begins with a UTF-8 BOM and text content. They are kept separate from the 56 binary app dictionaries in this report and have not yet been parsed as OpenStep text dictionaries.

## Confirmed placeholder inventory

The 56 binary dictionaries contain **77 bracket-placeholder occurrences**, comprising **19 exact token spellings** across **65 values in 10 dictionaries**.

| Exact token | Occurrences |
|---|---:|
| `[num]` | 31 |
| `[sec]` | 13 |
| `[condition]` | 4 |
| `[num2]` | 3 |
| `[itemname]` | 3 |
| `[medal]` | 2 |
| `[rate]` | 2 |
| `[personname]` | 2 |
| `[enemy]` | 2 |
| `[stagename]` | 5 |
| `[playername]` | 2 |
| `[red]` | 1 |
| `[green ]` | 1 |
| `[influence]` | 1 |
| `[personname2]` | 1 |
| `[num1]` | 1 |
| `[min]` | 1 |
| `[stagename2]` | 1 |
| `[price]` | 1 |
| **Total** | **77** |

Important exact spelling: Game.strings key `57` contains both `[red]` and **`[green ]` with a space before the closing bracket**. A normalizer that trims token contents would change this identifier and break exact matching.

Distribution by dictionary:

| Dictionary | Placeholder occurrences |
|---|---:|
| Achievement.strings | 19 |
| ExplainItem.strings | 10 |
| Game.strings | 15 |
| GameOver.strings | 1 |
| ItemText.strings | 9 |
| Lite.strings | 1 |
| Network.strings | 5 |
| Result.strings | 2 |
| Save.strings | 1 |
| System.strings | 14 |
| **Total** | **77** |

No bracket placeholders were found in the other 46 binary dictionaries.

## Confirmed whitespace and empty-value inventory

- **892** of the 1,375 values contain CRLF line breaks (`\r\n`). No LF-only or lone-CR linebreak values were observed in the scanned binary dictionaries.
- **271** values end with one or more literal spaces. These include dialogue/presentation padding after line breaks; the audit does not classify them as accidental whitespace.
- One value is exactly empty: `Network.strings`, key `BattleHistory`.
- **34** values contain a percent sign: 31 are URL-encoded values in `Localizable.strings` (including `%2F`, `%3F`, `%252F` and `%253F`); three are ordinary prose percentages (two 50% descriptions and one 70% story line). These percent signs are not printf placeholders.

## Preservation requirements

Until a native consumer proves otherwise, extracted/reinserted dictionaries must preserve:

1. Exact bracket-token bytes and spacing, including `[green ]`.
2. CRLF sequences and the exact trailing spaces.
3. Empty strings as present keys with empty values (do not drop them or replace them with a default).
4. Percent-encoded URL values without decode/re-encode normalization.
5. String key/value types and all 1,375 entries.

A semantic plist round-trip test is not a byte-identical archive round-trip test. Re-encoding with a plist writer may change binary object ordering/serialization even when decoded key/value content is identical; this report makes no byte-preservation claim for the complete plist binary.

## Evidence boundary and next step

**Confirmed:** archive identity, format counts, dictionary/value counts, all listed placeholder spellings/frequencies, CRLF/trailing-space/empty-value counts and percent-value categories were computed from the archive bytes.

**Open:** the native code paths that expand each placeholder have not all been paired with this inventory; the five Settings text dictionaries have not been parsed in this pass; no extraction/reinsertion pipeline is claimed.

Next: add a deterministic read-only scanner and regression tests that assert exact token, CRLF, trailing-space, empty-value and URL-escape preservation on synthetic binary plists; then connect selected high-use tokens to their native expansion call sites without guessing missing semantics.


## Reproducible read-only scanner

Added `tools/inspect_strings_plists.py` and eight tests in `tests/test_inspect_strings_plists.py`.

Command:

```text
python tools/inspect_strings_plists.py "Hills and Rivers Remain.zip"
python tools/inspect_strings_plists.py "Hills and Rivers Remain.zip" --json
```

The scanner classifies every ZIP/IPA `.strings` member by signature, parses only `bplist00` resources as binary plists, fails closed unless each binary dictionary is `dict[str, str]`, and keeps non-binary resources separate. It reports exact bracket placeholders, CRLF/LF/CR, trailing literal spaces, empty values, percent-bearing values and percent-escape occurrences. Each binary plist is decoded and re-encoded with `plistlib` only to verify **semantic dictionary equality**; the scanner neither writes back into the archive nor claims byte-identical plist serialization.

The original archive run reproduced: 61 total `.strings` files, 56 binary / 5 non-binary, 1,375 entries, 77 placeholder occurrences across 19 exact spellings in 65 values / 10 files, 892 CRLF-bearing values, 0 LF-only / lone-CR values, 271 trailing-space values, one empty value, 34 percent-bearing values (329 `%HH` escapes; three values contain literal percentages without a valid escape), and 56/56 successful semantic round-trips. The archive SHA-256 remains `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.

## Native `[num]` consumer mapping — StageConfig

The source archive's English `System.strings` values `kCountMacro = "[num]"` and `kStateMacro = "Countries: [num]"` are now paired with the original Mach-O's `Scene::StageConfig::getMacroText(NSString*, int) const` in ARMv6 and ARMv7. That method calls Objective-C `stringWithFormat:` with the constant `%d`, then replaces the exact `[num]` token using `stringByReplacingOccurrencesOfString:withString:`. Its callers are `createInitItemCountText()` (integer `StageConfig+0xB00`) and `createStateCountText()` (`+0xAF8`). Full addresses and selector/CFString evidence are in `docs/STAGE_CONFIG_MACRO_TEXT_NOTES.md`. This confirms the native expansion mapping statically; it is not a live runtime presentation claim.

## Native Result key-90 name placeholders

The original `Game.strings` key `90` contains both `[personname2]` and `[personname]` with CRLF line breaks and two trailing spaces. Both ARM slices' `Scene::Result::getCharacterReplaceText()` localize this key from the `Game` table and sequentially replace the two exact tokens using `Text::getGeneralName` and `stringByReplacingOccurrencesOfString:withString:`. The selection field is `Result+0xC98`: zero chooses name indices 9 then 2; nonzero chooses 10 then 3. Addresses and exact source text: `docs/RESULT_CHARACTER_REPLACE_TEXT_NOTES.md`.

## Native Result key-172 person-name consumer

The original `Game.strings` key `172` is `You can use [personname]\r\nin Free Mode!`. Both ARM slices' `Scene::Result::getCharacterUsableText()` load this key from the `Game` localization table and replace `[personname]` using `Text::getGeneralName`. The method dispatches on `Game+0xA7E0` (valid branches 1→9, 2→10, 8→4/5 selected by `Result+0xC98`, 9→6). Full addresses and selector/CFString evidence are in `docs/RESULT_CHARACTER_REPLACE_TEXT_NOTES.md`.

## Native RankList stage-label consumers

`System.strings:kStageNoMacro` is exactly `Stage [num]`; `kStageNameMacro` is exactly ` : [stagename]`. `Scene::RankList::createStageNames()` in both ARMv6/ARMv7 formats stage numbers 1–10 and replaces `[stagename]` with `Text::getMapText(i)` for stage indices 0–9. The original CFString objects, selectors and all callsite addresses are in `docs/RANKLIST_STAGE_NAME_MACRO_NOTES.md`. A separate `[stagename]` xref in `MapDetail::touchEnd()` remains open.


## Five non-binary Settings text dictionaries — parsed separately

The five `Settings.bundle/{English,French,German,Japanese,Spanish}.lproj/Root.strings` files are UTF-8-BOM OpenStep text plists, not binary plists. They were validated separately with `plutil -lint` and converted to JSON. Each contains exactly `Volume`, `BGM`, `SE`, and `FixOrientation`; all 20 exact locale values and each file's size/hash are in `docs/SETTINGS_ROOT_STRINGS_AUDIT.md`. The source files were not reserialized or modified.
