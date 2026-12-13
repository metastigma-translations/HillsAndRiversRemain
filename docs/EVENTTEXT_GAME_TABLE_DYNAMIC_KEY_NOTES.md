# EventText dynamic localization-key path into Game.strings

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Both ARMv7 and ARMv6 executable slices were independently disassembled.

## Confirmed table/key resolver

`Scene::EventText::getMessage(int) const` gets an `Event::Data` record from `Event::Map::getMessageId(...)`, formats the record's second integer through Objective-C `stringWithFormat:`, and forwards the record's first integer plus the formatted key string to `Scene::EventText::getText(int, NSString*) const`.

| Role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Event::Map::getMessageId(int,int,int) const` entry | `0x9E840` | `0xA0268` |
| `EventText::getMessage(int) const` entry | `0x828F4` | `0x841C4` |
| `EventText::getMessage` call to `getMessageId` | `0x82920` | `0x841F0` |
| two returned `Event::Data` words loaded into registers | `0x82924` | `0x841F4` |
| `NSString stringWithFormat:` call | `0x82944` | `0x84214` |
| tail call to `EventText::getText` | `0x8295C` | `0x8422C` |
| `EventText::getText(int,NSString*) const` entry | `0x8264C` | `0x83F1C` |
| `getText` localized-string lookup call | `0x82728` | `0x83FF8` |

The Objective-C selectors are present in each slice's `__objc_selrefs`:

| Selector | ARMv7 | ARMv6 |
|---|---:|---:|
| `stringWithFormat:` | `0x1005D8` | `0x1025D8` |
| `localizedStringForKey:value:table:` | `0x1005E0` | `0x1025E0` |

## Confirmed Game table branch

`EventText::getText` switches on its first integer argument (range 0–5). Case 0 supplies the literal `Game` as the localization table argument to `localizedStringForKey:value:table:`.

| Literal | ARMv7 | ARMv6 |
|---|---:|---:|
| `Game` CFString object | `0x101F2C` | `0x103F2C` |
| referenced C-string | `0xF7654` | `0xF9654` |
| case-0 address-materialization instruction | `0x82688` | `0x83F58` |

Thus the native EventText pipeline contains a genuine dynamic lookup path into the `Game.strings` dictionary: `Event::Map::getMessageId` chooses the table selector and numeric key pair; `EventText::getMessage` formats the key; `EventText::getText` selector 0 resolves it in `Game.strings`.

## Evidence boundary

**Confirmed statically:** the paired ARMv6/ARMv7 call chain, the two-word `Event::Data` result, the `stringWithFormat:` call, the `getText` handoff, the case-0 `Game` CFString and the localized lookup selector.

**Not established:** whether the records returned for any particular event resolve specifically to Game keys `65` or `159`; whether all registered event records reach case 0; or whether keys `160`–`164` are selected for the enemy-attack messages. The absence of a literal `[enemy]` from the executable therefore does not prove that these source entries are unused or that substitution is dynamic. Those questions require a bounded join of `Event::Map` message vectors / callers to the source map event records.

## Next bounded step

Decode the `Event::Map::getMessageId` return-data vector routing for the Story/Tutorial/Free Map tuples already documented in `EVENT_NAME_ID_MAPPING_NOTES.md` and `EVENT_NAME_ID_CORPUS_AUDIT.md`. Join message indices passed by `messageScript` / `generalMessageScript` to the returned `(tableSelector, numericKey)` pairs. Specifically test keys `65`, `159` and `160`–`164`; do not reopen the map event binary parser or EventData lifecycle audit.

## Follow-up — message-vector / DAT join completed

The Event::Data message vectors and DAT opcode-0/opcode-1 consumers have now been joined. All 34 registered message vectors have 256 entries and none contains `(Game selector 0,key 65)` or `(Game selector 0,key 159)`. Opcode 1 computes `cmd[1]+STATE_DATA[state].generalId` and uses this same EventText path; see `EVENT_MAP_MESSAGE_VECTOR_AUDIT.md`, `EVENT_NAME_ID_CORPUS_AUDIT.md`, `MAP_EVENT_NOTES.md`, and `GAME_ENEMY_CONSUMER_CLOSURE.md`. The previous next-step statement to perform this join is superseded.

## Follow-up — key35 table selectors and Game exclusion

The table-selector switch in `EventText::getText(int,NSString*) const` resolves selector 0 to the canonical `Game` CFString, selector 1 to the `CommonSentence` CFString (V7 `0x1025FC`, V6 `0x1045FC`), and selector 2 by formatting the `StoryTxt%02d` CFString (V7 `0x10260C`, V6 `0x10460C`). The complete Event::Data arrays contain zero `(0,35)` records; the 67 `(1,35)` and 7 `(2,35)` entries address the other two table families. See `GAME_INFLUENCE_ELIMINATED_TEXT_AUDIT.md`.

## Follow-up — key57 table-selector check

The full Event::Data array scan found zero `(0,57)` and zero `(1,57)` records; there are three `(2,57)` records. Selector 0 is `Game`, selector 1 is `CommonSentence`, and selector 2 formats `StoryTxt%02d`. Thus the three remaining numeric-key hits are StoryTxt lookups, not `Game.strings:57`. See `GAME_ALLIANCE_COLOR_MACRO_AUDIT.md`.

## Follow-up — numeric Game key route check: 81, 82, 99

Selector identity is unchanged: 0 = Game, 1 = CommonSentence, 2 = StoryTxt%02d. In the complete paired 34-array scan, keys 81 and 82 occur only as selector-2 pairs in createStory9; neither appears with selector 0. Key 99 is absent from every registered pair. Therefore these numbers do not establish native consumers of Game.strings:81/82/99. See GAME_NUMERIC_PLACEHOLDERS_81_82_99_AUDIT.md.
