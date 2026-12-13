# Game.strings table literal xrefs — paired ARMv6 / ARMv7 census

Date: 2026-12-13

## Source identity and method

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Original universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- ARMv6 and ARMv7 were independently disassembled from the universal Mach-O.
- The exact UTF-8 C-string `Game` occurs once in each slice's `__TEXT,__cstring`; exactly one `__cfstring` record in each slice points to that C string and has length 4.
- The initial literal-materialization census found six references. A subsequent callsite-level audit of the two item-message wrappers identified two additional references to the same canonical CFString; the current classified inventory is eight references per slice. All resolve to ARMv7 CFString `0x101F2C` and ARMv6 CFString `0x103F2C`.

## Canonical Game CFString

| Field | ARMv7 | ARMv6 |
|---|---:|---:|
| `__cstring` address | `0xF7654` | `0xF9654` |
| `__cfstring` object | `0x101F2C` | `0x103F2C` |
| exact bytes / length | `Game` / 4 | `Game` / 4 |

## Complete materialized xref list

| Consumer | ARMv7 function entry / xref | ARMv6 function entry / xref | Confirmed lookup path |
|---|---:|---:|---|
| `Scene::Result::getCharacterReplaceText()` | `0x506A8 / 0x50708` | `0x519E0 / 0x51A40` | Game key `90`; see `RESULT_CHARACTER_REPLACE_TEXT_NOTES.md` |
| `Scene::Result::getCharacterUsableText()` | `0x507D4 / 0x50804` | `0x51B14 / 0x51B3C` | Game key `172`; see `RESULT_CHARACTER_REPLACE_TEXT_NOTES.md` |
| `Scene::Result::getStateCountText()` | `0x50914 / 0x50944` | `0x51C5C / 0x51C80` | Game key `91`; see `RESULT_STATE_COUNT_TEXT_NOTES.md` |
| `Scene::Result::createItemText()` | `0x50EFC / 0x50F64` | `0x5225C / 0x522C4` | Game key `86`; see `RESULT_ITEMNAME_EXPANSION_NOTES.md` |
| `Scene::EventText::getText(int,NSString*) const` | `0x8264C / 0x82684` | `0x83F1C / 0x83F54` | Dynamic `Event::Data` selector/key pair; see `EVENTTEXT_GAME_TABLE_DYNAMIC_KEY_NOTES.md` |
| `Scene::ItemUsed::show(int,int,int,int)` | `0x89EB0 / 0x8A0E4` | `0x8B7F4 / 0x8BA28` | Direct Game key `84`; see `ITEM_WRAPPER_LOCALIZATION_OWNERSHIP_NOTES.md` |
| `Scene::ItemGet::show(int,int)` | `0x97D98 / 0x97E44` | `0x99758 / 0x99804` | Direct Game keys `87` and `85` / `86`; see `ITEM_WRAPPER_LOCALIZATION_OWNERSHIP_NOTES.md` |
| `Scene::WarInfo::getText(int,int,int) const` | `0x8CA70 / 0x8CAA8` | `0x8E3DC / 0x8E414` | Dynamic `Event::Data` selector/key pair; see `WARINFO_EVENT_MESSAGE_LOOKUP_NOTES.md` |

The two item-wrapper xrefs above supersede the earlier six-reference count. The currently classified set contains eight materializations in each slice; ItemUsed and ItemGet reuse the same `Game` CFString object, and the five-argument Objective-C calls prove that it is passed as the `table:` argument.

## What this establishes for direct Game lookups

The four Result methods resolve fixed Game keys 90, 172, 91 and 86. `ItemUsed::show` directly resolves Game key 84. `ItemGet::show` directly resolves Game key 87 and then key 85 or 86 according to its argument comparison. EventText and WarInfo consume the `Event::Data` pair from `Event::Map::getMessageId`; the complete vector audit establishes no registered `(tableSelector=0,key=65)` or `(tableSelector=0,key=159)` pair.

The ItemUsed method also calls `Scene::getItemMessage`, whose fifth `table:` argument is dynamically formatted `ItemMessage%d`, not `Game`. The item-wrapper selector/receiver/argument proof is documented in `ITEM_WRAPPER_LOCALIZATION_OWNERSHIP_NOTES.md`.

## Evidence boundary

**Confirmed:** unique `Game` C string and CFString in both slices; eight currently classified address-materialization references per architecture; the four fixed Result keys; ItemUsed key84; ItemGet keys87 and 85/86; and the dynamic EventText/WarInfo Event::Data paths. The actual `table:` argument is confirmed in each direct wrapper call.

**Open:** whether another non-canonical or dynamically formed lookup path reaches Game keys65/159; whether the `[enemy]` resource values are unused or consumed outside the audited paths; and the static ItemMessage key-pointer table used by `getItemMessage`. No live rendering or runtime callback is claimed.

## Follow-up — non-Game secondary ItemUsed table

The `Scene::getItemMessage(int,int)` pointer table is now decoded in `ITEM_MESSAGE_LOOKUP_TABLE_NOTES.md`: argument 0 selects `ItemMessage[min(generalId,7)]`, argument 1 selects `Attack`/`Defense`/`BeefUp` by `%10`. It does not use the canonical Game table. The earlier Open label for this static table is closed.

The full `[enemy]` conclusion and remaining evidence boundary are recorded in `GAME_ENEMY_CONSUMER_CLOSURE.md`.

## Follow-up — Game.strings key35 fixed and dynamic consumer check

The fixed Game-table references above contain no caller for key35. The only two dynamic Event::Data consumers are EventText and WarInfo; the complete 34 × 256 registered arrays in each slice contain zero pair `(tableSelector=0,resourceKey=35)`. Selector 1 is CommonSentence and selector 2 formats StoryTxt%02d; key35 pairs in those tables are not Game lookups. See `GAME_INFLUENCE_ELIMINATED_TEXT_AUDIT.md`.

## Follow-up — Game.strings key57 fixed and dynamic consumer check

The fixed Game-table references above contain no caller for key57. The only two dynamic Event::Data consumers are EventText and WarInfo; the complete 34 × 256 registered arrays in each slice contain zero pair `(tableSelector=0,resourceKey=57)`. The three `(2,57)` entries resolve through StoryTxt%02d and are not Game lookups. See `GAME_ALLIANCE_COLOR_MACRO_AUDIT.md`.

## Follow-up — Game.strings keys 81, 82 and 99

The complete fixed Game-table caller inventory contains no callsite for keys 81, 82 or 99. The exhaustive 34 × 256 Event::Data pair census finds zero selector-0 pairs (0,81), (0,82), (0,99) in either ARM slice. The only numeric 81/82 matches are (2,81) and (2,82) in createStory9, which resolve through the selector-2 StoryTxt%02d table, not Game.strings; key 99 occurs under no selector. See GAME_NUMERIC_PLACEHOLDERS_81_82_99_AUDIT.md.
