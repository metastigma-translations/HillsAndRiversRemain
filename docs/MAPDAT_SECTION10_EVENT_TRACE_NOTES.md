# map.dat section 10 — Story resource structural event checkpoint

Date: 2026-12-19

## Source identity and reproducibility

Original archive SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`. Its bundled `map.dat` is 105,397 bytes, SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`.

Indexed header bytes `00 01 00 0D 00 00 00 3C`: version1, 13 sections, header size `0x3C`.

Section10 is zero-based section index9 / one-based section number10. File bounds `[0x12767,0x1622B)`, size `0x3AC4` (15,044 bytes), section SHA-256 `1cc6d90fae60f3dc63c4c93c8baa8bbd36c3f4c0481e808558a41d77bb155e15`.

Current-main parser implementations were followed on the original bytes: `tools/inspect_map_pack.py` 82ce90cce04eb35cfb128000328bb63e82e8e2ab; `tools/inspect_map_event_directory.py` a29f53fa87f25f2bf35d07005b896cfa1d3a1b8d; `tools/inspect_map_events.py` 5250bd9f204d6d9f8fe1a731ae035ca73f4e59ab. The nested decoder below uses the same signed-length, marker+payload construction as the current event parser.

## Confirmed prefix and 256-cell cursor path

- Extent factors at section offsets `0x597/0x598`: `30,30`.
- Post-span control location: `0x59B + 4 × 30 × 30 = 0x13AB`.
- Raw control byte at section offset `0x13AB` is `0x0D`: low two bits select mode1; full native prefix-record count is13.
- Prefix payload begins at `0x13AC`; mode1 uses one entry per prefix group, so 13 groups of one.

### Prefix entry offsets

| Entry | Group | Section offset | Length | Next offset |
|---:|---:|---:|---:|---:|
| 0 | 0 | `0x13AC` | 0 | `0x13AD` |
| 1 | 1 | `0x13AD` | 6 | `0x13B4` |
| 2 | 2 | `0x13B4` | 8 | `0x13BD` |
| 3 | 3 | `0x13BD` | 10 | `0x13C8` |
| 4 | 4 | `0x13C8` | 6 | `0x13CF` |
| 5 | 5 | `0x13CF` | 4 | `0x13D4` |
| 6 | 6 | `0x13D4` | 10 | `0x13DF` |
| 7 | 7 | `0x13DF` | 10 | `0x13EA` |
| 8 | 8 | `0x13EA` | 12 | `0x13F7` |
| 9 | 9 | `0x13F7` | 12 | `0x1404` |
| 10 | 10 | `0x1404` | 14 | `0x1413` |
| 11 | 11 | `0x1413` | 14 | `0x1422` |
| 12 | 12 | `0x1422` | 8 | `0x142B` |

- Chained signed-BE16 table begins at section offset `0x142B`.
- First signed delta is `+328` (`0x0148`), producing initial cursor `0x1575` after the two-byte delta field.
- All 256 chained signed-BE16 reads complete. Final cursor and event-count byte offset are `0x2B45`; event count is15.
- First descriptor begins at `0x2B46`; all 15 descriptors and nested command vectors consume through exclusive section end `0x3AC4`; trailing bytes0.

## Confirmed event directory

Descriptor offsets are section-relative; file offsets add section base `0x12767`. Native command hashes cover concatenated marker+payload strings, with the signed-length wire byte excluded.

| Event | Type | Descriptor section offset | Descriptor file offset | Nested commands | Raw +18..+20 | Native command-string SHA-256 |
|---:|---:|---:|---:|---:|---|---|
| 0 | 0 | `0x2B46` | `0x152AD` | 12 | `00 00 00` | `5804c374600211d8dcb88b62bee3c4535844a9fe64788ad3ce43ecac3f99dc7f` |
| 1 | 1 | `0x2BAD` | `0x15314` | 145 | `00 00 00` | `0212a670be8c099e0a2a4b0ae2fe2985e05686ac71646a4071b1e025a24eb2ac` |
| 2 | 4 | `0x2EE5` | `0x1564C` | 16 | `03 01 02` | `b71a0549a612c07acd69d1f950f4b3cbc548c0bb261aef527e2a7d06c341caed` |
| 3 | 4 | `0x2F5E` | `0x156C5` | 12 | `03 01 03` | `0d4e10d0c0172849ddfbbba4215f149f92f592f161055e269b7d316ad8f46f94` |
| 4 | 4 | `0x2FC1` | `0x15728` | 12 | `03 01 04` | `eee7ce85a1294d1069d7661ec81e589000320b7918a22fff41f74a602aaad97c` |
| 5 | 4 | `0x3024` | `0x1578B` | 89 | `04 01 00` | `6999dc4a9176597e8d38dc1be73b732d8260ec332f737f3c1ea2f5990eab5d4a` |
| 6 | 4 | `0x322F` | `0x15996` | 89 | `04 02 00` | `be4e71bb3227436affd642a07b6eab1af9526b6f31a89880e2a34ca553143581` |
| 7 | 4 | `0x343A` | `0x15BA1` | 89 | `04 03 00` | `b6203c380463dd828af5287b49f9124d3ce5d9d573f3f0430644c3021d5c30a3` |
| 8 | 4 | `0x3645` | `0x15DAC` | 4 | `04 00 00` | `e2f26cffe8a5cd70ff7b5817782b977371453186ecf880900fcc3e301e212868` |
| 9 | 2 | `0x3679` | `0x15DE0` | 12 | `04 04 00` | `2617351f0bc96c2709840f2cbe43eb766d216a3e1ea612682dc68732c127e413` |
| 10 | 2 | `0x36EF` | `0x15E56` | 7 | `04 04 00` | `8ac205b08ecbf6b87fbf8de97fa046e831ed521f6053a9e260c1d61c7623f4b8` |
| 11 | 2 | `0x373E` | `0x15EA5` | 7 | `04 04 00` | `a9dd163930b090bd4b0be915417366ea26a577aaf9786823c0837517bc5127d6` |
| 12 | 2 | `0x378D` | `0x15EF4` | 7 | `04 04 00` | `d544a37b4420c20aaf80e2f2176e058138238e2384700b056aa5ba1a7fafbc42` |
| 13 | 2 | `0x37DC` | `0x15F43` | 7 | `04 04 00` | `cfd9a1005ecd515aadec8402d85f6cb3ba6a5a17861860578da58a8d795ae1d4` |
| 14 | 4 | `0x382B` | `0x15F92` | 89 | `05 04 00` | `442113fe858def4783c4f85470ea60ae9956f3d6f38e0e4df4f4d52c32dd04ec` |

Numeric type inventory: type0 event0; type1 event1; type4 events2–8 and14; type2 events9–13. Raw descriptor +18..+20 values are retained as bytes, not selector/caller claims. In particular, type2 records and event2–4 selector candidate bytes `03 01 02 / 03 01 03 / 03 01 04` remain unresolved until native `EventCheck` arguments and readers are matched.

## Story caller and final-stage selection (paired ARMv6 / ARMv7)

**Confirmed caller contract**

- Story mode is `Game +0xA7E4 == 0`. `Game +0xA7E0` is the zero-based Story stage/map cursor; the ordinary Game-level map loader copies it to `MapData +0x04`, while the resource selector copied to `MapData +0x00` is zero for Story and selects `map.dat`. Do not conflate the two fields.
- `Game::updateResult()` treats index9 as the final Story stage. When the current cursor is index8, the final-index comparison fails, the non-final branch increments `Game +0xA7E0` to9, then calls `GameStart(false)`. `GameStart` calls `initState()` and then `LoadMapData(true)`; the ordinary loader therefore selects `map.dat`, zero-based section index9 / one-based section10.
- Paired native sites:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Game::updateResult()` entry | `0x386A4` | `0x39854` |
| Story selector0 gate | `0x386D8–0x386E4` | `0x39888–0x39894` |
| Read cursor / compare final index9 | `0x386E8–0x386F4` | `0x39898–0x398A4` |
| Non-final branch | `0x38734` | `0x398E4` |
| Increment cursor / clear transition field | `0x38744–0x38750` | `0x398F0–0x39900` |
| Call `GameStart(false)` | `0x38758` | `0x39908` |
| `GameStart(bool)` entry | `0x37F10` | `0x39064` |
| `GameStart` calls `LoadMapData(true)` | `0x37F34` | `0x39088` |
| Game-level `LoadMapData(bool)` entry | `0x37A7C` | `0x38B90` |
| `LoadMapData` calls `MapData::LoadMapData(true)` | `0x37BDC` | `0x38D2C` |

**Confirmed StorySlot path to the same cursor**

- On the ordinary Story Result path, `Result::show()` only takes the Story save branch while the current cursor is `<= 8`; it calls `Game::createSaveData()` before the Result fade completes.
- `createSaveData()` returns for current index9. For current index8 it writes `currentStage + 1` (9) to the StorySlot word at `SaveData::Story +0x364`. The later Result-completion `updateResult()` increments the live cursor to9. Thus the persisted value9 is the next-stage cursor, not an off-by-one.
- On a later Story entry, `startStoryGame()` initializes the cursor to0, then when an active StorySlot is present it calls `loadSaveData()`; that helper copies the saved word at `+0x364` directly to `Game +0xA7E0`, without decrement. It then calls `GameStart(false)`, so an active StorySlot containing9 also selects section10.
- Paired StorySlot evidence: `Result::show()` Story/cursor gates V7 `0x53AE4–0x53AFC`, V6 `0x54E5C–0x54E74`; call to `createSaveData()` V7 `0x53B4C`, V6 `0x54EC4`; helper's final-index9 return check V7 `0x14A24–0x14A28`, V6 `0x154D0–0x154D4`; write of current+1 V7 `0x14A40/0x14A48`, V6 `0x154EC/0x154F0`; `startStoryGame()` active-slot restore calls V7 `0x3A468`, V6 `0x3B6AC`; direct StorySlot cursor restore V7 `0x14AEC`, V6 `0x1559C`.
- At cursor9 itself, the next Story Result does **not** load another map: `updateResult()` selects process21/Congraturation instead of incrementing; `createSaveData()` returns and does not store cursor10. Therefore section10 is the final Story map resource.

**Reachability boundary**

- The caller and index mapping above are **Confirmed static control flow**. They do not prove that the stock game reaches index8/section9 and then index9/section10 in a live session.
- One-based section9 is zero-based index8 and lies in the already-audited mode3/control`0x0B` blocker range (sections6–9). The native prefix counter does not reach that section's cursor bound on an in-bounds completed group, and the paired callsite census found no in-image direct bypass around the common parser. Consequently, normal progression from index8 is the exact caller route to section10, but actual reachability through the supplied stock section9 remains **Open / blocked**. No live playthrough or runtime exception is claimed.
- The final-stage YAS resource name is selected by the same zero-based cursor; section10 corresponds to the stage10 entry. This resource lookup does not by itself prove map/event runtime execution.

## Section10 type-0/type-1 startup scheduling (paired ARMv6 / ARMv7)

- The section10 event directory begins with event0/type0 (12 commands) and event1/type1 (145 commands). The Story startup census independently records one immediate type0 descriptor in map.dat section10 and confirms its `1C 0F` wait command. Both descriptor records have the zero appearance-byte value used by the native startup scheduler.
- During `Script::LoadMapEvent`, the loader initializes the Script/event state and visits descriptors in directory order. `EventDataInit` immediately reserves an eligible type0 event; an eligible type1 event is instead stored in the single pending slot `Script +0x118`. Therefore section10 event0 is reserved during the initial pass, and event1 is deferred rather than executed inline.
- For Story selector0, completion of the stage-animation handler sets process1 and calls `Script::RunStartScript()`, which releases the pending type1 event. Paired sites: ARMv7 `updateStageAnimation()` entry `0x170C0`, process1 write `0x1715C`, RunStartScript call `0x17178`; ARMv6 entry `0x17C68`, process1 write `0x17D08`, RunStartScript call `0x17D20`.
- The RunStartScript call reserves the pending event; it does not dispatch its nested commands inline. The first type1 command dispatch is on the next eligible GameScene update. The active type0 queue is ahead of this deferred type1 entry.
- This closes the **static startup scheduling/order** for event0 and event1. It does not decode their 12/145 command bodies or establish a live run through the section9 loader blocker.
## Evidence boundary

**Confirmed**
- Original archive/map.dat identities, version1/13-section header, section10 bounds/hash, dimensions30×30, mode1/control0x0D, all13 prefix records, complete 256-cell chained cursor path, event count15, all descriptor offsets/types/counts/raw +18..+20 values, nested native-command hashes and exact consumption to section end.
- All 15 nested command vectors parse to exclusive offset `0x3AC4`; trailing bytes0.

**Open**
- **Open:** whether the supplied stock section9 can reach its Result/next-stage caller; actual runtime gate values and a live transition into section10.
- **Open:** native caller routes/selector readers for all type4 records, especially event2–4 selector3 candidate bytes and type2 events9–13.
- **Open:** command-level control flow, runtime predicates, state mutations, presentation, localization and player-facing meaning for all15 bodies.

## Next bounded native action

Continue with the remaining native caller census for section10: identify the ARMv6/ARMv7 `EventCheck` callers and selector-specific readers for type4 events2–8/14 and the separate type2 events9–13. Preserve call PCs, gates, argument sources and descriptor-field comparison widths. Do not assign routes from event index, raw descriptor bytes or byte-similar command hashes alone. After matching a record to its caller, decode only that record's bounded command graph.
