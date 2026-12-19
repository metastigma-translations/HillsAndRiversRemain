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
## Section10 type-4 and type-2 trigger routing (paired ARMv6 / ARMv7)

Source identity was rechecked against the original archive (SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`), its `map.dat` (SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`) and universal Mach-O (SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`). The descriptor bytes listed here were sliced directly from section10 at the offsets in the directory table above; the native callsites were checked in both executable slices.

### Shared EventCheck and appearance rules used below

- `Scene::Game::EventCheck(eventType,descriptorByte18,predicateValue,auxiliaryValue)` forwards its four arguments unchanged to Script::EventCheck (Game wrapper V7 `0x14758`, V6 `0x15200`; Script dispatcher V7 `0x73DAC`, V6 `0x755F0`). The target scan starts at event index0, applies `IsEventAppear`, then matches signed descriptor +1 and +18. A failed type-specific predicate continues scanning. A successful candidate is reserved only if `Game::hasWinner()` is false and the normal 16-slot reservation path succeeds.
- For all section10 type4 records (events2–8 and14), descriptor +6 is zero, so `IsEventAppear` takes the immediate-success branch. Their remaining +7..+10 bytes do not impose an appearance predicate.
- For type2 records (events9–13), descriptor +6=1 and +7=1. `IsEventAppear` calls `ConditionCheck` with condition type1 and expression offset8. Category1 reads signed BE16 bit index +8..+9, uses descriptor +10 low7 bits as EventFlag group and +10 high bit as expected state, and calls `EventFlag(group,bit,3)`. Operation3 is read-only `flopCheck`: it returns1 iff the bit is set. All five records have +10=`0x00`, so they pass appearance only while group0's selected bit is clear. No names are assigned to these bits.
- The type4 selector reader is `Script::CheckExtraEvent`; the type2 reader is `Script::CheckBaseEvent`. The branch details below are paired-slice behavior, not inferred names from the raw +18 byte.

### Type4 events2–4 — selector3, SetBattle unequal-owner pair

`CheckExtraEvent` selector3 is ARMv7 `0x6F918`, ARMv6 `0x71148`. It first rejects a pair already reported by `Game::isBattled(thirdArgument,fourthArgument)`. It then reads signed descriptor bytes +19 and +20 independently; each must match either the third or fourth EventCheck argument, unless that individual byte is sentinel5 (wildcard). This selector does not use descriptor rectangle +2..+5.

`Scene::Game::SetBattle(BASE_DATA&,int)` is ARMv7 `0x2B240`, ARMv6 `0x2C168`. After looking up the ARMY_DATA row, it compares that row's owner to the selected BASE_DATA owner and skips this trigger when they are equal (V7 `0x2B26C–0x2B27C`; V6 `0x2C194–0x2C1A4`). On the unequal-owner path it calls `EventCheck(4,3,armyOwner+1,baseOwner+1)`: ARMv7 call `0x2B2AC`, ARMv6 `0x2C1D4`. The +1 values are the actual arguments; do not silently replace them with zero-based owner IDs.

| Event | Descriptor +18..+20 | Required unordered EventCheck owner pair | Corresponding zero-based owner states |
|---:|---|---|---|
| 2 | `03 01 02` | `{1,2}` | `{0,1}` |
| 3 | `03 01 03` | `{1,3}` | `{0,2}` |
| 4 | `03 01 04` | `{1,4}` | `{0,3}` |

Thus each candidate is tied to one unequal army/base owner pair and also requires that pair not already satisfy `isBattled`. The descriptor's +19/+20 values are checked against the actual SetBattle argument pair, not against event index or a guessed faction label.

### Type4 events5–8 — selector4, SetGameEnd state-loss branches

`CheckExtraEvent` selector4 is ARMv7 `0x6F978`, ARMv6 `0x711A8`. It compares signed descriptor byte +19 with EventCheck argument3; descriptor +20 is not read.

`Scene::Game::SetGameEnd()` entry is ARMv7 `0x15CA4`, ARMv6 `0x167B8`. It has four separate state blocks. For state `i=0..3`, the block requires the matching entered-state bit in Game +0xA7EC, the corresponding completion/ruin boolean Game +0xA810[i] to be false, and `GetSoldier(i)==0`. It then sets that boolean and calls `EventCheck(4,4,i,0)`, followed by the separate selector7 check `EventCheck(4,7,i,0)`. The section10 records match selector4 only; there are no section10 type4 descriptors with +18=7.

| Event | Descriptor +18..+20 | Required state | ARMv7 EventCheck(4,4,state,0) | ARMv6 EventCheck(4,4,state,0) |
|---:|---|---:|---:|---:|
| 5 | `04 01 00` | 1 | `0x15DA0` | `0x168B4` |
| 6 | `04 02 00` | 2 | `0x15E28` | `0x1693C` |
| 7 | `04 03 00` | 3 | `0x15EB0` | `0x169C4` |
| 8 | `04 00 00` | 0 | `0x15D1C` | `0x16830` |

This establishes the previously unrecorded state3 calls at V7 `0x15EB0` / V6 `0x169C4`. These are conditional native checks, not unconditional announcements: entered bit, clear state boolean, zero `GetSoldier` result, no winner and queue admission all remain gates. The table does not assign a player-facing “defeat” or “victory” meaning to the records.

### Type4 event14 — selector5, SetBaseUser guarded owner change

`CheckExtraEvent` selector5 is ARMv7 `0x6F984`, ARMv6 `0x711B4`. It reads signed descriptor byte +19 only; value4 is wildcard and +20 is not read. Event14 has +18..+20=`05 04 00`, so its selector-specific byte is a wildcard.

`Scene::Game::SetBaseUser(int x,int y,int newOwner)` entry is ARMv7 `0x2CE2C`, ARMv6 `0x2DDA4`. It validates the coordinates, looks up the BASE_DATA row, rejects the empty-row sentinel, and compares its existing owner with `newOwner`. Same-owner calls bypass the EventCheck. Only the valid, different-owner path calls `EventCheck(4,5,newOwner,0)`: ARMv7 `0x2CF38`, ARMv6 `0x2DEB0`. The call occurs before the remaining popup/ownership-transfer work in SetBaseUser. Therefore event14 is an owner-change trigger with no narrower new-owner value filter in its descriptor; it is not a generic coordinate-only event.

### Type2 events9–13 — selector4, DamageCalculate capture-base route

`Script::CheckBaseEvent` is ARMv7 `0x6FCE4`, ARMv6 `0x7151C`. It maps the third EventCheck argument (linear BASE_DATA index) to the base-cell center:
- gridX = `3 * (baseIndex % 10) + 1`;
- gridY = `3 * trunc(baseIndex / 10) + 1`.

Signed descriptor bytes +2/+3 are rectangle start X/Y; +4/+5 are width/height; both coordinates use half-open bounds. All five section10 type2 records have a 1×1 rectangle, so each selects one exact BASE_DATA center. Selector4 compares signed descriptor +19 to EventCheck argument4 unless +19=4, which is wildcard; +20 is not read. All five have +18=4 and +19=4, so their caller filter accepts any fourth argument once the exact base rectangle and appearance condition pass.

The only paired native `EventCheck(2,4,...)` callsite in these executable slices is in `Scene::Game::DamageCalculate(int)`: ARMv7 `0x2EB90`, ARMv6 `0x2FB3C`. Its arguments are `EventCheck(2,4,baseIndex,attackerState)`. On the ordinary capture path it runs after `ItemDrop(baseIndex)` and before BASE_DATA +0x1C is cleared and before `SetBaseUser(baseIndex,attackerState)`. This branch requires the attacker coalition to remain positive while the defender coalition is eliminated. The already-documented Sally special branch can bypass the ordinary sequence; no claim is made that every capture reaches this call.

| Event | Rectangle (x,y,w,h) | Appearance condition | Exact BASE_DATA index | Native caller match |
|---:|---|---|---:|---|
| 9 | `(13,19,1,1)` | group0 bit3 must be clear | 64 | `DamageCalculate` EventCheck(2,4,64,attackerState) |
| 10 | `(4,22,1,1)` | group0 bit4 must be clear | 71 | `DamageCalculate` EventCheck(2,4,71,attackerState) |
| 11 | `(16,13,1,1)` | group0 bit5 must be clear | 45 | `DamageCalculate` EventCheck(2,4,45,attackerState) |
| 12 | `(19,10,1,1)` | group0 bit6 must be clear | 36 | `DamageCalculate` EventCheck(2,4,36,attackerState) |
| 13 | `(19,28,1,1)` | group0 bit7 must be clear | 96 | `DamageCalculate` EventCheck(2,4,96,attackerState) |

The owner/attacker argument is not constrained by these five descriptors because +19=4 is the selector4 wildcard. The event-specific appearance flag is a separate necessary condition. The check is queued before the subsequent SetBaseUser call; when that call reaches its valid owner-change branch, section10 event14 may then be queued through type4 selector5. This is native call ordering, not proof that either event actually ran in a live session.

### Routing boundary

**Confirmed static caller routing:** every section10 type4/type2 record (events2–8 and9–14) now has its matching native predicate and caller family identified in both ARM slices. For the selector values present in these records, the exact callsites are SetBattle (4,3), SetGameEnd (4,4), SetBaseUser (4,5), and DamageCalculate (2,4).

**Still open:** live values for owner pairs, `isBattled`, state entry/ruin flags, GetSoldier counts, group0 event flags, winner state and queue availability; actual execution of any trigger; all nested command bodies and their presentation/localization/meaning. Static matching does not remove the section9 mode3 loader blocker and does not establish a live transition into section10.

## Event2 — 16-command body and branch graph (paired native handler semantics)

### Exact parse boundary

The descriptor is event index2 (type4), section-relative offset `0x2EE5` / file offset `0x1564C`. Its complete 30-byte descriptor is:

```
03 04 00 0D 01 01 00 00 00 00 00 00 00 00 00 00
00 00 03 01 02 00 00 00 00 00 00 00 00 00
```

The signed BE16 nested-command count immediately after the descriptor at `+30..+31` is `00 10` = 16. The command wire stream begins at section offset `0x2F05` (file `0x1566C`) and ends exclusively at `0x2F5E` (file `0x156C5`), exactly the next event3 descriptor boundary. Native strings are marker+payload, excluding the signed-length wire byte. Their aggregate is 73 bytes and SHA-256 is `b71a0549a612c07acd69d1f950f4b3cbc548c0bb261aef527e2a7d06c341caed`, matching the event directory.

### Native command records

| Index | Section offset | Wire record | Native string (marker+payload) | Native decode |
|---:|---:|---|---|---|
| 0 | `0x2F05` | `25 06 01 00 02 00 24 02` | `25 01 00 02 00 24 02` | opcode37 `ifScript`: ConditionCheck category1; branch target2; test group2 / bit36 expected clear |
| 1 | `0x2F0D` | `23 03 01 00 0F` | `23 01 00 0F` | opcode35 `skipGotoScript`: configure skip target15 |
| 2 | `0x2F12` | `1C 01 07` | `1C 07` | opcode28 `waitScript`: wait value7 → 14 EventCtrl wait-update passes |
| 3 | `0x2F15` | `16 07 01 08 00 00 00 80 01` | `16 01 08 00 00 00 80 01` | opcode22 tone fade-in; duration8 updates, black RGB, max alpha0x80, wait flag1 |
| 4 | `0x2F1E` | `1C 01 0A` | `1C 0A` | opcode28: wait value10 → 20 update passes |
| 5 | `0x2F21` | `00 06 2B A9 00 04 01 01` | `00 2B A9 00 04 01 01` | opcode0 messageScript → EventText arguments `(0,43,1,4)` |
| 6 | `0x2F29` | `1C 01 05` | `1C 05` | opcode28: wait value5 → 10 update passes |
| 7 | `0x2F2C` | `00 06 2C 1F 01 14 01 06` | `00 2C 1F 01 14 01 06` | opcode0 messageScript → EventText arguments `(1,44,6,20)` |
| 8 | `0x2F34` | `1C 01 05` | `1C 05` | opcode28: wait value5 → 10 update passes |
| 9 | `0x2F37` | `00 06 2D 1F 01 17 01 07` | `00 2D 1F 01 17 01 07` | opcode0 messageScript → EventText arguments `(1,45,7,23)` |
| 10 | `0x2F3F` | `1C 01 05` | `1C 05` | opcode28: wait value5 → 10 update passes |
| 11 | `0x2F42` | `00 06 2E 1F 01 15 01 08` | `00 2E 1F 01 15 01 08` | opcode0 messageScript → EventText arguments `(1,46,8,21)` |
| 12 | `0x2F4A` | `1C 01 0A` | `1C 0A` | opcode28: wait value10 → 20 update passes |
| 13 | `0x2F4D` | `16 07 00 08 00 00 00 80 01` | `16 00 08 00 00 00 80 01` | opcode22 tone fade-out; duration8 updates, black RGB, max alpha0x80, wait flag1 |
| 14 | `0x2F56` | `04 04 02 00 24 01` | `04 02 00 24 01` | opcode4 flagScript: EventFlag group2 / bit36 / operation1 (set) |
| 15 | `0x2F5C` | `2A 00` | `2A` | opcode42 ScriptFuncEnd; finish this Script function |

### Conditional graph and state effect

Command0 is `ifScript(category=1,target=2,operands=00 24 02)`. Category1 calls `EventFlag(group,bit,3)`; group is byte+10 low7 bits (2), bit is signed BE16 +8..+9 (36), and operation3 is read-only `flopCheck`. The top bit of byte+10 is zero, so the condition passes exactly when group2/bit36 is clear. On true, ifScript stores target-1 and the common command-cursor increment lands at command index2; command1 is bypassed. On false, it leaves the cursor for the normal advance to command1.

Command1 configures a skip destination only on that false/flag-already-set path. Its permission byte is1 and its BE16 destination is15, stored in Script +0x11C. This is not an immediate jump: the separate `Script::skip()` operation consumes that destination only when skip is requested. If consumed, it sets the nested cursor to15, clears the wait/control and skip-target fields, restores the saved map-view position, and calls ScriptInit; command15 then dispatches ScriptFuncEnd. No claim is made here about the UI gesture that may request skip.

The ordinary path from command2 continues through the waits, tone transitions and four EventText submissions. Opcode0 `messageScript` passes `(cmd[+3],cmd[+1],signed(cmd[+6]),cmd[+4])` to `addEventText`; these become EventData fields0..3. The known downstream roles are: field0 selects left/right/message rendering, field1 participates in message-text selection, field2 is the primary name selector, and field3 feeds the face-atlas sub-rectangle for name IDs≤6. The four exact tuples are retained above; their final localized strings and player-facing labels are **not decoded here**.

Opcode28 stores `wait_value × 2` at Script +0x114; Script::wait decrements it once per EventCtrl wait-update pass until it reaches zero. The six waits therefore encode 14, 20, 10, 10, 10 and 20 update passes respectively. They are not milliseconds or assumed rendered-frame counts.

For both tone commands, byte+7=1 enables state22 waiting. ToneFunc advances once per EventCtrl update pass over eight steps. Command3 uses direction1, so it fades the black full-screen (320×480 logical surface) overlay in to alpha0x80 and leaves it enabled at completion while releasing the wait. Command13 uses direction0, fades that overlay out over eight updates, then disables it and releases the wait.

On the normal non-skipped completion path, command14 sets the same group2/bit36 tested by command0. EventFlag operation1 is `flopSet`; the group2 mutation also takes the native EventFlag save tail that copies the 16 words at Script +0x38 to `SaveData::Skip +0x28` and calls `SaveData::Skip::save()`. This makes the bit a real saved Script flag. The command1 skip branch is therefore enabled only when the bit was already set before this event; a skip to index15 bypasses the later tone fade-out and the command14 set, while preserving the already-set bit.

**Combined with the descriptor route:** event2 is type4 / selector3 and is admitted by `SetBattle` only on the unequal-owner pair whose EventCheck +1 arguments are {1,2} (zero-based owner states {0,1}), when `isBattled` reports that pair not yet battled, no winner is active, and queue reservation succeeds. Its descriptor appearance byte +6 is zero, so there is no separate EventFlag appearance condition for this type4 event. The group2/bit36 check above belongs to the event's own first nested command, not to the descriptor admission gate.

### Event3 — 12-command body and branch graph (paired native handler semantics)

### Exact parse boundary

Event index3 is type4, descriptor section offset `0x2F5E` / file offset `0x156C5`. Its 30-byte descriptor is:

```
04 04 01 0D 01 01 00 00 01 FF FF 00 00 00 00 00
00 00 03 01 03 00 00 00 00 00 00 00 00 00
```

The signed BE16 nested-command count after the descriptor is `00 0C` = 12. The nested wire stream is section-relative `[0x2F7E,0x2FC1)` (file `[0x156E5,0x15728)`), exactly ending at the event4 descriptor. Native marker+payload strings total 55 bytes; SHA-256 `0d4e10d0c0172849ddfbbba4215f149f92f592f161055e269b7d316ad8f46f94`, matching the directory table.

### Native command records

| Index | Section offset | Wire record | Native string | Native decode |
|---:|---:|---|---|---|
| 0 | `0x2F7E` | `25 06 01 00 02 00 25 02` | `25 01 00 02 00 25 02` | opcode37 ifScript: category1, target2, test group2 / bit37 expected clear |
| 1 | `0x2F86` | `23 03 01 00 0B` | `23 01 00 0B` | opcode35 skipGoto: configure skip target11 |
| 2 | `0x2F8B` | `1C 01 07` | `1C 07` | opcode28 wait7 → 14 EventCtrl wait-update passes |
| 3 | `0x2F8E` | `16 07 01 08 00 00 00 80 01` | `16 01 08 00 00 00 80 01` | opcode22 tone fade-in, duration8, black, max alpha0x80, wait |
| 4 | `0x2F97` | `1C 01 0A` | `1C 0A` | opcode28 wait10 → 20 update passes |
| 5 | `0x2F9A` | `00 06 2F A9 00 04 01 01` | `00 2F A9 00 04 01 01` | opcode0 messageScript → EventText tuple `(0,47,1,4)` |
| 6 | `0x2FA2` | `1C 01 05` | `1C 05` | opcode28 wait5 → 10 update passes |
| 7 | `0x2FA5` | `00 06 30 1F 01 1A 01 04` | `00 30 1F 01 1A 01 04` | opcode0 messageScript → EventText tuple `(1,48,4,26)` |
| 8 | `0x2FAD` | `1C 01 0A` | `1C 0A` | opcode28 wait10 → 20 update passes |
| 9 | `0x2FB0` | `16 07 00 08 00 00 00 80 01` | `16 00 08 00 00 00 80 01` | opcode22 tone fade-out, duration8, black, max alpha0x80, wait |
| 10 | `0x2FB9` | `04 04 02 00 25 01` | `04 02 00 25 01` | opcode4 flagScript: EventFlag group2 / bit37 / operation1 (set) |
| 11 | `0x2FBF` | `2A 00` | `2A` | opcode42 ScriptFuncEnd |

### Conditional graph and state effect

Command0 is `ifScript(category=1,target=2,operands=00 25 02)`. Category1 calls `EventFlag(group,bit,3)`; group is2, signed BE16 bit index is37, and byte+10's high bit is zero. The condition therefore passes exactly when group2/bit37 is clear. A true result branches to command2 and bypasses command1. A false result falls through to command1, which sets skip destination11 through Script+0x11C; it does not jump immediately. The separate `Script::skip()` operation consumes that target only when skip is requested. If consumed, the cursor lands on command11 and ScriptFuncEnd closes this function.

The ordinary path executes wait14, tone fade-in over eight EventCtrl updates to black alpha0x80, wait20, then two EventText records `(0,47,1,4)` and `(1,48,4,26)`, separated by wait10; it then fades the tone overlay out over eight updates, waits for completion, sets group2/bit37 and ends the Script function. Opcode0 argument order is `(cmd[+3],cmd[+1],signed(cmd[+6]),cmd[+4])`; the tuples are EventData fields0..3, not decoded dialogue strings. Their localized text/name resources remain open.

As for event2, wait values are multiplied by2 and decremented by Script::wait once per EventCtrl wait-update pass; they are not milliseconds or assumed rendered-frame counts. Tone direction1 fades the overlay in and leaves it enabled at completion; direction0 fades out and disables it. The group2 operation1 write takes the native EventFlag save tail that copies the 16 group2 words into `SaveData::Skip +0x28` and calls `SaveData::Skip::save()`.

**Combined with the descriptor route:** event3 is type4 selector3 with descriptor +18..+20=`03 01 03`. It matches `SetBattle`'s unequal-owner EventCheck arguments {1,3}, corresponding to zero-based owner states {0,2}; `isBattled` must not report the pair already battled, no winner may be active, and queue reservation must succeed. The descriptor has +6=0, so its appearance is immediate; group2/bit37 is an internal nested-command condition, not the descriptor appearance gate.

### Event4 — 12-command body and branch graph (paired native handler semantics)

### Exact parse boundary

Event index4 is type4, descriptor section offset `0x2FC1` / file offset `0x15728`. Its 30-byte descriptor is:

```
05 04 02 0D 01 01 00 00 01 FF FF 00 00 01 00 00
00 00 03 01 04 00 00 00 00 00 00 00 00 00
```

The signed BE16 nested-command count after the descriptor is `00 0C` = 12. Its nested wire stream is section-relative `[0x2FE1,0x3024)` (file `[0x15748,0x1578B)`), exactly ending at the event5 descriptor. Native marker+payload strings total 55 bytes; SHA-256 `eee7ce85a1294d1069d7661ec81e589000320b7918a22fff41f74a602aaad97c`, matching the event directory.

### Native command records

| Index | Section offset | Wire record | Native string | Native decode |
|---:|---:|---|---|---|
| 0 | `0x2FE1` | `25 06 01 00 02 00 26 02` | `25 01 00 02 00 26 02` | opcode37 ifScript: category1, target2, test group2 / bit38 expected clear |
| 1 | `0x2FE9` | `23 03 01 00 0B` | `23 01 00 0B` | opcode35 skipGoto: configure skip target11 |
| 2 | `0x2FEE` | `1C 01 07` | `1C 07` | opcode28 wait7 → 14 EventCtrl wait-update passes |
| 3 | `0x2FF1` | `16 07 01 08 00 00 00 80 01` | `16 01 08 00 00 00 80 01` | opcode22 tone fade-in, duration8, black, max alpha0x80, wait |
| 4 | `0x2FFA` | `1C 01 0A` | `1C 0A` | opcode28 wait10 → 20 update passes |
| 5 | `0x2FFD` | `00 06 32 A9 00 04 01 01` | `00 32 A9 00 04 01 01` | opcode0 messageScript → EventText tuple `(0,50,1,4)` |
| 6 | `0x3005` | `1C 01 05` | `1C 05` | opcode28 wait5 → 10 update passes |
| 7 | `0x3008` | `00 06 33 1F 01 1F 01 05` | `00 33 1F 01 1F 01 05` | opcode0 messageScript → EventText tuple `(1,51,5,31)` |
| 8 | `0x3010` | `1C 01 0A` | `1C 0A` | opcode28 wait10 → 20 update passes |
| 9 | `0x3013` | `16 07 00 08 00 00 00 80 01` | `16 00 08 00 00 00 80 01` | opcode22 tone fade-out, duration8, black, max alpha0x80, wait |
| 10 | `0x301C` | `04 04 02 00 26 01` | `04 02 00 26 01` | opcode4 flagScript: EventFlag group2 / bit38 / operation1 (set) |
| 11 | `0x3022` | `2A 00` | `2A` | opcode42 ScriptFuncEnd |

### Conditional graph and state effect

Command0 is `ifScript(category=1,target=2,operands=00 26 02)`. Category1 calls `EventFlag(group,bit,3)`; group is2, bit index is38, and the expected flag-state high bit is zero. It passes only while group2/bit38 is clear. A true result branches to command2, bypassing skip configuration. If the bit is already set, execution falls through to command1, which configures skip target11 in Script+0x11C. The separate `Script::skip()` operation, not opcode35 itself, consumes the target when skip is requested; the target then lands on command11/ScriptFuncEnd.

On the ordinary path the body runs wait14, an eight-update black tone fade-in to alpha0x80, wait20, EventText tuple `(0,50,1,4)`, wait10, EventText tuple `(1,51,5,31)`, wait20, an eight-update tone fade-out, and then sets group2/bit38 before ending. The two opcode0 tuples are exact `addEventText` arguments/EventData fields0..3, not localized dialogue strings. As in events2/3, the group2 operation1 write invokes the native SaveData::Skip save tail; actual user-visible text and portrait/name resolution remain Open.

**Combined with the descriptor route:** event4 has type4 selector3, raw +18..+20=`03 01 04`. It matches `SetBattle`'s unequal-owner argument pair {1,4}, corresponding to zero-based owner states {0,3}. The pair must not already be marked battled; no winner may be active and ordinary queue reservation must succeed. Descriptor +6=0 is immediate appearance. The nested group2/bit38 test is separate from EventDataInit/IsEventAppear.

### Evidence boundary for event4

**Confirmed static semantics:** all12 wire records and exact stream/hash, category1 group2-bit38 branch, skip target11, wait/tone behavior, EventText tuples, group2 bit set/save and ScriptFuncEnd.

**Open:** final localized text/name resolution, actual SetBattle owner/isBattled values, winner/queue availability, whether skip is requested, live execution and all later event bodies.

## Evidence boundary for event3

**Confirmed static semantics:** all12 wire records, exact stream bounds/hash, opcode mapping, category1 EventFlag condition, branch target2, skip target11, waits/tone behavior, EventText tuples, group2 bit37 set/save, and ScriptFuncEnd.

**Open:** final localized text/name resolution, actual owner pair and isBattled result, queue/winner values, whether skip is requested in a live session, actual runtime execution, and any player-facing meaning. Event4 and later bodies remain independent.

## Evidence boundary for event2

**Confirmed static semantics:** all16 wire records and exact stream bounds/hash; opcode dispatch to ifScript, skipGoto, wait, tone, message, flag and ScriptFuncEnd; condition/group/bit/targets; wait and tone update-count behavior; EventText argument tuples; same-bit set/save effect; relationship between the SetBattle descriptor route and the nested condition.

**Open:** final localized text, resource/name-ID resolution for the four EventText tuples, visible timing on a live GameScene, actual owner/isBattled/winner/queue values, whether skip is requested by a player in a real session, and live execution. Events3/4 and the other event bodies remain independent and undecoded.

## Evidence boundary

**Confirmed**
- Original archive/map.dat identities, version1/13-section header, section10 bounds/hash, dimensions30×30, mode1/control0x0D, all13 prefix records, complete 256-cell chained cursor path, event count15, all descriptor offsets/types/counts/raw +18..+20 values, nested native-command hashes and exact consumption to section end.
- All 15 nested command vectors parse to exclusive offset `0x3AC4`; trailing bytes0.

**Open**
- **Open:** whether the supplied stock section9 can reach its Result/next-stage caller; actual runtime gate values and a live transition into section10.
- **Open:** actual runtime values/gates for the now-matched section10 callers (owner pairs, isBattled, entered/ruin flags, GetSoldier, group0 event flags, hasWinner and queue availability) and a live transition through the blocked section9.
- **Open:** command-level control flow, runtime predicates, state mutations, presentation, localization and player-facing meaning for all15 section10 bodies.

## Next bounded native action

Events2–4 each have independently parsed and decoded nested command graphs, including their separate group2 completion bits and SetBattle owner-pair routes. Continue with event5 (89 nested commands) as a distinct body, first verifying its signed-BE16 count, wire bounds and native SHA. Its selector4 caller is SetGameEnd/state1; do not assume its long command stream repeats the event2–4 pattern.
