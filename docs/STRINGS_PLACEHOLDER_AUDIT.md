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

The five non-binary resources are localized `Settings.bundle/*/Root.strings` files; each begins with a UTF-8 BOM and contains an OpenStep text dictionary. They are intentionally kept separate from the 56 binary app dictionaries and are parsed by `tools/inspect_settings_root_strings.py` (14 regression tests); see `docs/SETTINGS_ROOT_STRINGS_AUDIT.md`.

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

**Confirmed after the original census:** all three source occurrences of `[itemname]` in `Game.strings` (keys 84, 85 and 86) have native replacement paths in both ARM slices. Key 84 is consumed by ItemUsed; keys 85/86 are selected by ItemGet; key 86 is also consumed by Result. Each path calls `Object::Item::name(int)` and replaces the exact token. See `ITEMNAME_NATIVE_EXPANSION_NOTES.md`, `ITEMGET_ITEMNAME_EXPANSION_NOTES.md`, and `RESULT_ITEMNAME_EXPANSION_NOTES.md`.

**Confirmed Achievement `[condition]` mapping:** Silver and Bronze build the generic `Condition` template; Gold's full 0–39 V6 dispatch is recorded, and the V7 anomalous format reference resolves through the explicit one-space fallback for the normal branch (special inputs 15/17/22 bypass it). Static consumer census found no native consumer for `LiteCondition`, `LiteGet0`, or `LiteGet1` in either slice. The origin of the V7 image-name format reference remains Open. See `ACHIEVEMENT_CONDITION_MACRO_NOTES.md`.

**Confirmed Settings follow-up:** the five UTF-8-BOM OpenStep Settings dictionaries are parsed separately and have their own 14-test parser and exact-value/hash report. No extraction/reinsertion pipeline is claimed for any original `.strings` resource.

**Open:** other placeholder spellings still require individual consumer classification; preserve exact bytes and spacing and do not infer semantics from names or English prose. Game.strings keys35 `[influence]` and 57 `[red]`/`[green ]` have no fixed/direct Game-table consumer or matching selector-0 Event::Data pair; see their dedicated audit notes. GameOver.strings:kPersons is now mapped to the HandicapSelect count-text path in `HANDICAP_KPERSONS_MACRO_AUDIT.md`.

**Confirmed Result time macro:** `Result.strings:kMinutesSeconds = "[min]:[sec]"` is consumed by `Result::getTimeText(int,int)` in both slices. Locale value 0 formats with `%d`; nonzero formats with `%02d`; `[min]` and `[sec]` are replaced sequentially. `Game::toResultScene()` derives the values from `Game+0xA7FC`; the result is created in `Result+0x870` and drawn by `drawTimeValueText()`. Full paired evidence: `docs/RESULT_MINUTES_SECONDS_MACRO_AUDIT.md`.

Next: reconcile the 77 source placeholder occurrences against existing per-token technical notes and classify each as statically mapped, bounded-negative, partially open or not yet analyzed. Choose only the first genuinely unaccounted occurrence; do not reopen closed Achievement, `[itemname]`, Settings, Network, Game35/57, RankList/MapDetail, purchase-prompt, GameOver `kPersons`, or Result `[min]/[sec]` work.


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

`System.strings:kStageNoMacro` is exactly `Stage [num]`; `kStageNameMacro` is exactly ` : [stagename]`. `Scene::RankList::createStageNames()` in both ARMv6/ARMv7 formats stage numbers 1–10 and replaces `[stagename]` with `Text::getMapText(i)` for stage indices 0–9. The original CFString objects, selectors and all callsite addresses are in `docs/RANKLIST_STAGE_NAME_MACRO_NOTES.md`. The separate `MapDetail::touchEnd()` `[stagename]` xref is closed in `docs/RANKLIST_STAGE_NAME_MACRO_NOTES.md`.


## Five non-binary Settings text dictionaries — parsed separately

The five `Settings.bundle/{English,French,German,Japanese,Spanish}.lproj/Root.strings` files are UTF-8-BOM OpenStep text plists, not binary plists. They were validated separately with `plutil -lint` and converted to JSON, then covered by the strict read-only parser `tools/inspect_settings_root_strings.py` and 14 regression tests. Each contains exactly `Volume`, `BGM`, `SE`, and `FixOrientation`; all 20 exact locale values and each file's size/hash are in `docs/SETTINGS_ROOT_STRINGS_AUDIT.md`. The source files were not reserialized or modified.

## Purchase prompt placeholder follow-up — partial native result

The source English System.strings entry `kBuy?` contains `[num]`, `[stagename]`, `[num2]`, `[stagename2]`, and `[price]`. A first paired ARMv6/ARMv7 trace of `Scene::BuyMap::createPrice()` confirms lookups for `kAdditionalScenario` and `kPrice`, but those are distinct inputs to the method's own price text; they do not yet prove that `kBuy?` is consumed. See `docs/PURCHASE_PROMPT_MACRO_AUDIT.md`. The `kBuy?` consumer and exact `[stagename2]` / `[price]` mappings remain Open.

## Purchase prompt fixed-literal scan — negative in both Mach-O slices

The complete ARMv6 and ARMv7 thin Mach-O byte streams were scanned independently for exact ASCII, UTF-16LE and UTF-16BE forms of `kBuy?`, `[stagename2]`, `[price]`, and `Purchase Scenario`; no occurrences were found. Positive controls `kAdditionalScenario` and `kPrice` are present in both slices. This is a fixed-literal negative result only; it does not exclude runtime-generated or indirect string use. Full slice hashes and evidence boundary: `docs/PURCHASE_PROMPT_MACRO_AUDIT.md`.

## Purchase confirmation prompt — candidate caller census

The original `System.strings:kBuy?` value contains **five** exact placeholders: `[num]`, `[stagename]`, `[num2]`, `[stagename2]`, and `[price]`. The whole-slice fixed-literal scan and the paired ARMv6/ARMv7 candidate callsite census found no statically identifiable native consumer or replacement path for the template. The direct valid purchase-class lookups are separate connection/status keys (`kConnecting`, `kConnectFailed`, `kPurchaseRestrict`) and the price-line builder's `kAdditionalScenario`/`kPrice` pair. Pointer anomalies and the exact evidence boundary are in `docs/PURCHASE_PROMPT_MACRO_AUDIT.md`; do not infer runtime-unused status from this static result.

## Network WinLoseCount — paired native macro anomaly

The original `Network.strings:WinLoseCount` value is `[num1] wins [num2] losses`. The paired `Text::Network::getWinLoseText(int,int)` trace finds two architecture-specific issues: V6 searches the two source tokens, V7 searches `kStageNoMacro` instead of `[num1]`, and both slices use `gameover_handicap_button.png` (no `%` conversions) as the format string supplied to two `stringWithFormat:` sends. The helper also passes a pointer into `__DATA,__const` rather than the canonical `Network` CFString as `table:`. The returned string is passed by `CharacterSelect::createBattleHistory` to texture creation, but no successful UI output is claimed. Full raw pointer, callsite and source-hash evidence: `docs/NETWORK_WIN_LOSE_TEXT_MACRO_AUDIT.md`.

## Network player-name placeholders — bounded negative native consumer result

The two source occurrences of `[playername]` are in `Network.strings:PlayerHeadSelecting` and `Network.strings:PlayerCharacterSelecting`. The complete ARMv6/ARMv7 thin Mach-O scans found neither exact key nor `[playername]` in ASCII, UTF-16LE or UTF-16BE. The complete direct `Text::Network::getText` call census contains only CharacterSelect::createBattleHistory, WaitBaseSelect::show and getWinLoseText; none passes either player-name key. Exact sites and the other malformed Network pointer arguments are in `docs/NETWORK_WIN_LOSE_TEXT_MACRO_AUDIT.md`. This closes the fixed-literal/direct-call audit only; dynamic or indirect lookup is not excluded.

## Game.strings key 35 — [influence] eliminated

The exact source value is `Game.strings:35 = "[influence] eliminated."`. The complete ARMv6/ARMv7 scans contain no literal token, no fixed Game-table caller requests key35, and the exhaustive registered Event::Data vectors have no `(tableSelector=0,resourceKey=35)` pair. All vector arrays match across slices. Occurrences `(1,35)` and `(2,35)` are in CommonSentence and StoryTxt%02d table families, not Game. Exact hashes, selectors, callsites and evidence boundary: `GAME_INFLUENCE_ELIMINATED_TEXT_AUDIT.md`.

## Game.strings key 57 — alliance color placeholders

The exact source value is `Game.strings:57 = "The [red] and the [green ]\\r\\nhave formed an alliance."`. The exact tokens `[red]` and `[green ]` are absent from both complete Mach-O slices in ASCII/UTF-16; the fixed Game-table xref inventory has no key57 caller, and the 34 registered Event::Data arrays contain no `(selector=0,key=57)` pair. Three `(2,57)` records address StoryTxt%02d instead. The significant inner space in `[green ]` is preserved. Full evidence: `GAME_ALLIANCE_COLOR_MACRO_AUDIT.md`.

## GameOver.strings kPersons — native HandicapSelect consumer

The source `GameOver.strings:kPersons` value is exactly `[num] persons`. Both ARM slices call it through `HandicapSelect::getText` with the explicit `GameOver` table CFString. The count field at `HandicapSelect+0x284` is formatted with `%d`, replaces exact `[num]`, and renders through texture `HandicapSelect+0xE0`; initial value 5 and NumberPicker updates are paired in both slices. See `HANDICAP_KPERSONS_MACRO_AUDIT.md` for hashes, calls, selector/CFString identities and fallback boundary.

## Game.strings numeric keys 81, 82 and 99 — bounded negative consumer result

The fixed Game-table CFString xref inventory has no consumer for these keys. The exhaustive paired 34 × 256 Event::Data vectors contain no selector-0 pairs (0,81), (0,82), or (0,99); the only matches for 81/82 are selector-2 StoryTxt pairs in createStory9, and 99 appears under no selector. Full source values, both thin-slice hashes, reconstruction status and evidence boundary: docs/GAME_NUMERIC_PLACEHOLDERS_81_82_99_AUDIT.md.

Next: classify the separate Lite.strings PlayStage? [stagename] consumer. This does not reopen the System RankList/MapDetail mappings.

## Lite.strings PlayStage? — bounded static consumer result

The exact source value is Play followed by CRLF, [stagename], and ?. Both complete thin Mach-O scans contain no standalone null-delimited PlayStage? key, no exact PlayStage? CFString and no Lite table CFString. The only PlayStage? byte substring is inside the separate System key kPlayStage?; its MapDetail call path is already documented and is not the Lite key. The generic [stagename] CFString is used by System RankList/MapDetail paths, not evidence for Lite. No named Lite runtime method was found. Full hashes and boundary: docs/LITE_PLAY_STAGE_MACRO_AUDIT.md.

Next: classify Network.strings:IsPlay [num] through an actual native lookup; do not repeat already-closed Network paths.

## Network.strings IsPlay — bounded static consumer result

The source IsPlay value is Play as [num]?. Both thin-slice scans find no exact IsPlay key or full value in ASCII/UTF-16 and no IsPlay CFString. The complete direct Text::Network::getText call inventory contains only CharacterSelect::createBattleHistory, WaitBaseSelect::show and getWinLoseText; none passes IsPlay. The shared Network helper's non-CFString table argument remains an independent caveat. Full source hash, caller addresses and evidence boundary: docs/NETWORK_ISPLAY_MACRO_AUDIT.md.

Next: classify the guards and message-window control paths for Save helper direct callers with keys 0–3 (Result save prompt/replacement-item scene, Save update-message-window, Save touch-end). All key arguments, seven callsites and the shared malformed helper are already recorded; do not repeat key 4 or the helper trace.

## Save.strings keys 0–4 — complete direct caller census

The original five-entry Save dictionary has direct callers for every key in both ARM slices: key 0 is called twice by Result methods; key 1 once by Save::touchEnd; key 2 once by Save::touchEnd; key 3 twice by Save::updateMessageWindow / Save::touchEnd; key 4 once by Save::updateItemCount. All seven direct callsites and the shared malformed Text::getSaveText helper are detailed in `docs/SAVE_ITEMS_ACQUIRED_MACRO_AUDIT.md`. Caller presence does not prove correct localized output because the helper constructs `gameover_handicap_button.png` rather than the numeric key and has architecture-specific fallback arguments.

## Save.strings key 4 — native caller/helper/render path completed

`Scene::Save::updateItemCount()` counts occupied entries in the selected `SaveData::StorySlot+0x08` five-int array, calls `Text::getSaveText(4)`, formats the count with `%d`, replaces `[num]`, and creates the texture at `Save+0x184`; `Save::drawItemCount()` binds/draws it. The shared helper does not request key `4`: it formats `gameover_handicap_button.png` with no `%` conversion and asks table `Save`; V6 fallback is CFString `wholebody_damon.png`, while V7 passes a non-CFString `__DATA,__objc_selrefs` pointer for `requestProductData:`. See `docs/SAVE_ITEMS_ACQUIRED_MACRO_AUDIT.md`.

## Save key 4 — native caller/helper/render result

The complete ARMv6/ARMv7 path is documented in `docs/SAVE_ITEMS_ACQUIRED_MACRO_AUDIT.md`: `Save::updateItemCount()` counts occupied StorySlot item entries, calls `Text::getSaveText(4)`, uses a correct `%d` formatter and exact `[num]` replacement, then creates `Save+0x184`; `Save::drawItemCount()` later binds/draws that texture. However, the helper's own key formatter is `gameover_handicap_button.png` with no format directives, so the lookup key is not `4`. The explicit fallback is V6 CFString `wholebody_damon.png` but V7 a non-CFString `__objc_selrefs` pointer. Static arguments are confirmed; Foundation runtime outcome is not.
