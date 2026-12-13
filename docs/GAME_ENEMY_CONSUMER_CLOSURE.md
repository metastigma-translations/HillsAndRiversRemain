# Game.strings `[enemy]` consumer closure — ARMv6 / ARMv7

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Original English `Game.strings` SHA-256: `6e380a24cc34baa02af1d65e3f546fb7010ced79431bcbdf121fc97f5b3f9ba8`.
- ARMv6 and ARMv7 were independently disassembled; the source archive's string resources and all registered Event::Data message vectors were independently decoded.

## Exact source strings

| Game.strings key | Exact value |
|---:|---|
| `65` | `You encountered a\r\n[enemy]!\r\n  ` |
| `159` | `You were attacked by a\r\n[enemy]!` |

The original executable contains no exact `[enemy]`, `[Enemy]`, or lowercase `enemy` byte literal in either slice's `__cstring` / `__cfstring`; the previous literal audit records the complete byte-scan boundary in `GAME_ENEMY_TOKEN_LITERAL_AUDIT.md`.

## All canonical Game-table call paths

The `Game` C string is unique in each slice, and the corrected paired ARMv6/ARMv7 reference census identifies eight materializations in each executable. All eight are now classified:

| Consumer | Confirmed lookup |
|---|---|
| `Result::getCharacterReplaceText()` | fixed Game key `90` |
| `Result::getCharacterUsableText()` | fixed Game key `172` |
| `Result::getStateCountText()` | fixed Game key `91` |
| `Result::createItemText()` | fixed Game key `86` |
| `ItemUsed::show()` | fixed Game key `84`; its additional `getItemMessage()` uses the separate `ItemMessage%d` table, not Game |
| `ItemGet::show()` | separate Game lookup of key `87` (`Effect`), then branch-selected key `85` or `86` |
| `EventText::getText()` | dynamic `(tableSelector,resourceKey)` returned by `Event::Map::getMessageId` |
| `WarInfo::getText()` | same dynamic Event::Data pair; its setter calls the same `getMessageId` method |

Exact function entries, CFString xref pairs, selectors and wrapper ownership: `GAME_TABLE_CFSTRING_XREF_AUDIT.md`, `ITEM_WRAPPER_LOCALIZATION_OWNERSHIP_NOTES.md`, `ITEM_USED_GAME_TABLE_LOOKUP.md`, and `WARINFO_EVENT_MESSAGE_LOOKUP_NOTES.md`.

No fixed direct caller among the eight uses Game key `65` or `159`. The dynamic EventText/WarInfo path is checked separately below.

## Event::Data vector closure, including opcode 0 and opcode 1

`Event::Map::getMessageId()` has exactly two direct callsites in each complete ARM text section: `EventText::getMessage()` and `WarInfo::setWinRequirementsNo()`. There is no third direct caller. Both consumers resolve the registered Event::Data pair; neither owns a separate message vector.

The 34 registered creator arrays each contain 256 Event::Data pairs. All 34 were reconstructed independently in ARMv6 and ARMv7; all 8,704 pairs match between slices. Across every index in every array:

- no pair is `(tableSelector=0, resourceKey=65)`;
- no pair is `(tableSelector=0, resourceKey=159)`;
- the only pair whose numeric key is `65` is `(tableSelector=2, resourceKey=65)` at Story9 vector index 66; it is not a Game-table lookup.

Opcode 0 `messageScript` supplies its message index directly from command byte `+1` and sends it through `Game::addEventText` to EventText.

Opcode 1 `generalMessageScript` does not bypass this map. In both slices it obtains `generalId` from the selected state's `STATE_DATA +0x14`, computes EventData field 1 as `u8(command[+1]) + generalId`, and calls the same `Game::addEventText` adapter. That adapter forwards the mode/map tuple to EventText, whose `getMessage()` calls `Event::Map::getMessageId`. Thus opcode-1 message-index variation changes only the vector index; it cannot select a `(0,65)` or `(0,159)` pair because neither exists at any registered vector index.

The real command census contains 605 opcode-1 strings: 597 in Free Map data and 8 in archive-only TGS2009 data. The 24 section33 commands with section-seeded general IDs are fully resolved; the other 573 runtime Free Map commands depend on the user-selected `FreeModeData` general IDs. Their exact formula and dynamic-byte bounds are recorded in `MAP_EVENT_NOTES.md` and `EVENT_NAME_ID_CORPUS_AUDIT.md`. Regardless of selected in-range vector index, the full registered Event::Data vectors contain no Game key 65 or 159.

## Conclusion and evidence boundary

**Confirmed negative result:** the supplied executable has no literal `[enemy]` token; none of the eight canonical Game-table lookup paths selects keys 65 or 159; and neither opcode-0 nor opcode-1 Event::Data routing can select those keys from any registered vector. The two `[enemy]` strings are therefore not connected to a statically identified native lookup path in this executable/resource set. The already-expanded Game keys 160–164, by contrast, are selected by proven Free Map opcode-0 commands (see the three `FREEMAP_EVENT_GAME_MESSAGE_JOIN*.md` notes).

**Not claimed:** absolute impossibility of a runtime-generated key/table name assembled from unrelated fragments, external code outside the supplied executable, or a code path not using the canonical Game table. Therefore the strongest supported wording is “no native consumer identified in the supplied binary's audited Game-table/Event::Data paths”; do not silently relabel the source entries as definitively deleted or prove global non-use. No live rendering or runtime callback is claimed.