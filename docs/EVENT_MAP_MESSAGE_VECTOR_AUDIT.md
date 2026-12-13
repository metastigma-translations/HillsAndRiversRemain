# Event::Map message-vector audit — ARMv6 and ARMv7

Date: 2026-12-13

## Source identity and method

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- The ARMv7 and ARMv6 slices were parsed independently. The Event::Data vector-initialization control flow was followed from the constructor return to the first Event::Data vector-copy constructor, including unconditional branches and compare-controlled loops. All stores into the 256-record data region were collected.
- The same 34 creator functions and 34 Event::Data unordered-map insertion callsites occur in each slice. The vector initializer for each creator uses 256 `Event::Data` entries. No unsupported instruction or unresolved data-store form remained in any of the 34 bounded initialization paths.
- Each recovered initializer was reconstructed with its verified default pair. The arrays match exactly between ARMv6 and ARMv7 for all 256 records in all 34 creators.

## Default records

- 33 creators initialize every untouched vector entry to `{tableSelector=0, resourceKey=-1}`.
- `createTutorial` initializes untouched entries to `{tableSelector=4, resourceKey=-1}`.
- The 34 defaults above are independently confirmed from the stack values passed to the 256-entry vector constructor in both slices.

## Complete creator/callsite inventory

Addresses are slice-relative Mach-O VAs. `Data-vector copy` is the call reached after the initializer has written its vector entries. `Map insert` is the unique insertion of that `Event::Data` vector into the map.

| Creator | Entry V7/V6 | 256-item ctor V7/V6 | Data-vector copy V7/V6 | Map insert V7/V6 | Non-default rows |
|---|---:|---:|---:|---:|---:|
| `createStory0` | `0x9E93C` / `0xA0364` | `0x9E9D4` / `0xA03FC` | `0x9EC80` / `0xA06A8` | `0x9ECFC` / `0xA0724` | 31 |
| `createEpilogue` | `0x9EDCC` / `0xA07F4` | `0x9EE54` / `0xA087C` | `0x9EF80` / `0xA09A8` | `0x9EFFC` / `0xA0A24` | 5 |
| `createTutorial` | `0x9F0CC` / `0xA0AF4` | `0x9F154` / `0xA0B7C` | `0x9F36C` / `0xA0D94` | `0x9F3EC` / `0xA0E14` | 17 |
| `createFree39` | `0x9F4BC` / `0xA0EE4` | `0x9F588` / `0xA0FB0` | `0x9FAF8` / `0xA1520` | `0x9FB78` / `0xA15A0` | 77 |
| `createFree37` | `0x9FC44` / `0xA166C` | `0x9FD10` / `0xA1738` | `0xA0270` / `0xA1C98` | `0xA02F0` / `0xA1D18` | 76 |
| `createFree25` | `0xA03BC` / `0xA1DE4` | `0xA0488` / `0xA1EB0` | `0xA096C` / `0xA2394` | `0xA09EC` / `0xA2414` | 69 |
| `createFree24` | `0xA0AB8` / `0xA24E0` | `0xA0B84` / `0xA25AC` | `0xA1078` / `0xA2AA0` | `0xA10F8` / `0xA2B20` | 70 |
| `createFree23` | `0xA11C4` / `0xA2BEC` | `0xA1290` / `0xA2CB8` | `0xA1870` / `0xA3298` | `0xA18EC` / `0xA3314` | 84 |
| `createFree22` | `0xA19B8` / `0xA33E0` | `0xA1A84` / `0xA34AC` | `0xA1F84` / `0xA39AC` | `0xA2004` / `0xA3A2C` | 71 |
| `createFree21` | `0xA20D0` / `0xA3AF8` | `0xA219C` / `0xA3BC4` | `0xA269C` / `0xA40C4` | `0xA271C` / `0xA4144` | 71 |
| `createFree36` | `0xA27E8` / `0xA4210` | `0xA28B4` / `0xA42DC` | `0xA2A54` / `0xA447C` | `0xA2AD4` / `0xA44FC` | 36 |
| `createFree34` | `0xA2C70` / `0xA4698` | `0xA2D3C` / `0xA4764` | `0xA2E10` / `0xA4838` | `0xA2E90` / `0xA48B8` | 31 |
| `createFree33` | `0xA3118` / `0xA4B40` | `0xA31E4` / `0xA4C0C` | `0xA3398` / `0xA4DC0` | `0xA3418` / `0xA4E40` | 40 |
| `createFree32` | `0xA35CC` / `0xA4FF4` | `0xA3698` / `0xA50C0` | `0xA39B8` / `0xA53E0` | `0xA3A38` / `0xA5460` | 36 |
| `createFree31` | `0xA3B04` / `0xA552C` | `0xA3C00` / `0xA5628` | `0xA3E78` / `0xA58A0` | `0xA3EF8` / `0xA5920` | 53 |
| `createFree30` | `0xA4094` / `0xA5ABC` | `0xA4160` / `0xA5B88` | `0xA4248` / `0xA5C70` | `0xA42C8` / `0xA5CF0` | 30 |
| `createFree29` | `0xA4538` / `0xA5F60` | `0xA464C` / `0xA6074` | `0xA48A4` / `0xA62CC` | `0xA4924` / `0xA634C` | 24 |
| `createFree19` | `0xA49F0` / `0xA6418` | `0xA4ABC` / `0xA64E4` | `0xA5074` / `0xA6A9C` | `0xA50F0` / `0xA6B18` | 83 |
| `createFree18` | `0xA51BC` / `0xA6BE4` | `0xA5288` / `0xA6CB0` | `0xA586C` / `0xA7294` | `0xA58EC` / `0xA7314` | 87 |
| `createFree17` | `0xA59B8` / `0xA73E0` | `0xA5A84` / `0xA74AC` | `0xA603C` / `0xA7A64` | `0xA60BC` / `0xA7AE4` | 83 |
| `createFree16` | `0xA6188` / `0xA7BB0` | `0xA6254` / `0xA7C7C` | `0xA67FC` / `0xA8224` | `0xA6878` / `0xA82A0` | 82 |
| `createFree11` | `0xA6944` / `0xA836C` | `0xA6A10` / `0xA8438` | `0xA6FFC` / `0xA8A24` | `0xA707C` / `0xA8AA4` | 87 |
| `createFree09` | `0xA7148` / `0xA8B70` | `0xA7214` / `0xA8C3C` | `0xA75C4` / `0xA8FEC` | `0xA7644` / `0xA906C` | 49 |
| `createFreeNoEvent` | `0xA7710` / `0xA9138` | `0xA77DC` / `0xA9204` | `0xA7E04` / `0xA982C` | `0xA7E84` / `0xA98AC` | 90 |
| `createFreeOfStory` | `0xA7F50` / `0xA9978` | `0xA801C` / `0xA9A44` | `0xA83B8` / `0xA9DE0` | `0xA8438` / `0xA9E60` | 47 |
| `createStory9` | `0xA8504` / `0xA9F2C` | `0xA85C0` / `0xA9FE8` | `0xA87E0` / `0xAA208` | `0xA8860` / `0xAA288` | 98 |
| `createStory8` | `0xA8B34` / `0xAA55C` | `0xA8BD8` / `0xAA600` | `0xA8E6C` / `0xAA894` | `0xA8EEC` / `0xAA914` | 69 |
| `createStory7` | `0xA9178` / `0xAABA0` | `0xA920C` / `0xAAC34` | `0xA95C8` / `0xAAFF0` | `0xA9648` / `0xAB070` | 47 |
| `createStory6` | `0xA9718` / `0xAB140` | `0xA97AC` / `0xAB1D4` | `0xA9B30` / `0xAB558` | `0xA9BB0` / `0xAB5D8` | 65 |
| `createStory5` | `0xA9D9C` / `0xAB7C4` | `0xA9E30` / `0xAB858` | `0xAA140` / `0xABB68` | `0xAA1C0` / `0xABBE8` | 58 |
| `createStory4` | `0xAA3D4` / `0xABDFC` | `0xAA46C` / `0xABE94` | `0xAA7DC` / `0xAC204` | `0xAA85C` / `0xAC284` | 43 |
| `createStory3` | `0xAA92C` / `0xAC354` | `0xAA9C4` / `0xAC3EC` | `0xAAB64` / `0xAC58C` | `0xAABE0` / `0xAC608` | 43 |
| `createStory2` | `0xAAE60` / `0xAC888` | `0xAAEE8` / `0xAC910` | `0xAB160` / `0xACB88` | `0xAB1E0` / `0xACC08` | 23 |
| `createStory1` | `0xAB2B0` / `0xACCD8` | `0xAB338` / `0xACD60` | `0xAB560` / `0xACF88` | `0xAB5E0` / `0xAD008` | 22 |

## Confirmed key-selection results

`EventText::getText` table selector `0` is the `Game` localization table, as documented in `EVENTTEXT_GAME_TABLE_DYNAMIC_KEY_NOTES.md`. Across all 34 complete arrays (including the default record for every untouched index):

- There are **zero** records `{0,65}`.
- There are **zero** records `{0,159}`.
- The one occurrence of numeric key `65` is `createStory9`, message index `66`, pair `{2,65}`; it is **not** a Game-table lookup. The two data-word stores are ARMv7 `0xA89E8/0xA89EC` and ARMv6 `0xAA410/0xAA414`.

Pre-expanded Game-table keys are present in the Free Map message vectors:

| Game resource key | Message-vector index | Creator vectors containing the pair |
|---:|---:|---|
| `160` | 91 | `createFree18`, `createFree17`, `createFree16` |
| `161` | 96 | `createFree18` |
| `162` | 92 | `createFree19`, `createFree18`, `createFree17`, `createFree16`, `createFree11`, `createFreeNoEvent` |
| `163` | 93 | same six creators as key `162` |
| `164` | 97 | `createFree18` |

Representative exact data-word store callsites for these Game-table pairs:

| Pair | ARMv7 stores | ARMv6 stores |
|---|---|---|
| Free18 index 91 `{0,160}` | `0xA55F4/0xA55F8` | `0xA701C/0xA7020` |
| Free18 index 96 `{0,161}` | `0xA5640/0xA5644` | `0xA7068/0xA706C` |
| Free18 index 92 `{0,162}` | `0xA5600/0xA5604` | `0xA7028/0xA702C` |
| Free18 index 93 `{0,163}` | `0xA5610/0xA5614` | `0xA7038/0xA703C` |
| Free18 index 97 `{0,164}` | `0xA5654/0xA5658` | `0xA707C/0xA7080` |

## Evidence boundary

**Confirmed:** all 34 256-entry `Event::Data` message arrays; their defaults and every non-default pair; equality between ARMv6 and ARMv7; all map-insert callsites; absence of Game-table pairs `(0,65)` and `(0,159)`; the single non-Game `(2,65)` record; and the presence of pre-expanded Game keys `160`–`164` at the message indices shown.

**Not yet established:** which of the message indices 91–97 are actually submitted by the parsed `freemap.dat` event commands for each map ID; which `createFree*` initializer pair is selected by each map ID after `getMessageId` routing; whether a message uses `messageScript` or `generalMessageScript` and its runtime generalId; or whether `WarInfo::setWinRequirementsNo` can select an additional index. This note does not claim that any key 160–164 was displayed in a live session.

## Next bounded step

Join the already parsed nested command records to these complete vectors. For opcode 0, the message-vector index is command byte `+1`; for opcode 1, it is command byte `+1` plus the selected STATE_DATA generalId. Resolve the actual `(mode,mapIndex)` routing in `Event::Map::getMessageId`, inspect the independent `WarInfo::setWinRequirementsNo` caller, and report exact map section / event / nested-command / vector-index / returned `(table,key)` evidence. Do not repeat the DAT binary parser or EventData lifecycle audit. After the message consumer join is completed, parse the five UTF-8-BOM Settings Root.strings files separately as OpenStep text dictionaries.

## Follow-up — key 35 selector census

Across all 34 reconstructed 256-entry arrays, ARMv6 and ARMv7 have zero `(tableSelector=0,resourceKey=35)` records. The arrays match exactly between slices; both independent scans completed with zero errors and zero unknown instructions. Numeric key 35 occurs only under selector 1 (67 records in 19 Free Map creator arrays) and selector 2 (7 records in Story creator arrays 3–9). EventText selector 0 is Game, selector 1 is CommonSentence, and selector 2 uses the formatted StoryTxt%02d table. Thus these non-Game occurrences cannot consume Game.strings key35. Full selector identities and source hashes: `GAME_INFLUENCE_ELIMINATED_TEXT_AUDIT.md`.

## Follow-up — key 57 selector census

Across all 34 reconstructed 256-entry arrays, ARMv6 and ARMv7 have zero `(tableSelector=0,resourceKey=57)` records. Three occurrences are `(2,57)` in Story creators 3, 4 and 6; selector 2 formats the StoryTxt%02d table. The arrays match exactly between slices; both independent scans completed with zero errors and zero unknown instructions. No selector-1 CommonSentence or selector-0 Game pair with key57 exists. See `GAME_ALLIANCE_COLOR_MACRO_AUDIT.md`.

## Follow-up — Game.strings numeric keys 81, 82 and 99

The reconstructed 34 × 256 arrays are identical in ARMv6/ARMv7 and show no (0,81), (0,82), or (0,99) pairs. The sole numeric 81 and 82 pairs are (2,81) and (2,82) in createStory9; selector 2 resolves to StoryTxt%02d, not Game. Numeric key 99 is absent under every selector. The scans completed with zero errors and zero unknown instructions. Exact summary and bounded evidence boundary: GAME_NUMERIC_PLACEHOLDERS_81_82_99_AUDIT.md.
