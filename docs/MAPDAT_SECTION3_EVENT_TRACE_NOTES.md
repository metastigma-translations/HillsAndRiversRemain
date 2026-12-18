# map.dat section 3 — Story stage2 structural event checkpoint

Date: 2026-12-19

## Source identity and reproducibility

Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.

Bundled `map.dat`: 105,397 bytes, SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`; version1, 13 sections, 0x3C header.

Story section indices are zero-based in `Game+0xA7E0`; the DAT section count is one-based. Story stage2 therefore selects zero-based section index2, i.e. section3.

Section3 file bounds: `[0x2E75,0x4438)`, size `0x15C3` (5,571 bytes). Section SHA-256: `82a4b59bac23cade9dff269a75a8fed1260c5435b0c3b394d2641c0faac72eaa`.

Current-main parser implementations were inspected and mirrored against the original resource:
- `tools/inspect_map_pack.py`: blob `82ce90cce04eb35cfb128000328bb63e82e8e2ab`;
- `tools/inspect_map_event_directory.py`: blob `a29f53fa87f25f2bf35d07005b896cfa1d3a1b8d`;
- `tools/inspect_map_events.py`: blob `5250bd9f204d6d9f8fe1a731ae035ca73f4e59ab`.

## Confirmed section directory path

- Extent bytes at section offsets `0x597/0x598`: `15,15`.
- Native post-span control location: `0x59B + 4 × (15 × 15) = 0x91F`.
- Control byte at `0x91F`: `0x04` (signed +4). Low two bits select mode0; unsigned prefix byte count is4.
- Prefix payload begins at `0x920`. Mode0 groups entries in fours; this section has one group of four entries. Each prefix record advances the cursor by `length+1`.
- Chained signed-BE16 table begins at section offset `0x944`; first signed delta is `+358`, giving the first next cursor `0x0AAC`.
- All 256 chained signed-BE16 reads complete. The last cursor and event-count byte offset are both `0x129B`; event count is6.
- First event descriptor begins at `0x129C`; six descriptors and their nested strings consume through exclusive section end `0x15C3`; trailing bytes:0.

### Prefix entry offsets

| Entry | Group | Section offset | File offset | Length | Next section offset |
|---:|---:|---:|---:|---:|---:|
| 0 | 0 | `0x0920` | `0x3795` | 0 | `0x0921` |
| 1 | 0 | `0x0921` | `0x3796` | 12 | `0x092E` |
| 2 | 0 | `0x092E` | `0x37A3` | 6 | `0x0935` |
| 3 | 0 | `0x0935` | `0x37AA` | 14 | `0x0944` |

Cursor table start file offset: `0x37B9`. Event-count byte file offset: `0x4110`.

## Confirmed event directory

Descriptor offsets are section-relative; file offsets add section base `0x2E75`. Native command hashes cover concatenated marker+payload strings, with the signed-length wire byte excluded.

| Event | Type | Descriptor section offset | Descriptor file offset | Nested commands | Raw descriptor +18..+20 | Native command-string SHA-256 |
|---:|---:|---:|---:|---:|---|---|
| 0 | 0 | `0x129C` | `0x4111` | 6 | `00 00 00` | `9f3678c8c587680b791d4305d3f8d31860089736a8589364cf3d0859e1c99e2e` |
| 1 | 1 | `0x12E5` | `0x415A` | 26 | `00 00 00` | `fe6578d71718adb48f9d8ceabd352f140c7b78c70fdcd3db7435e09972c43082` |
| 2 | 4 | `0x1394` | `0x4209` | 24 | `03 01 02` | `1a57a9f57a06d7229121435acd3c208a6450d68bb7ff272b3a9eab15edef1afe` |
| 3 | 4 | `0x142D` | `0x42A2` | 23 | `04 01 00` | `0a70809903a59302acaced1367749112153267f3acae78e3a7c0834560fc80b2` |
| 4 | 4 | `0x14D0` | `0x4345` | 4 | `04 00 00` | `73511b47a16d0e644b727ba698a0b2c92f00e590e0dd82373a94bf38a5d5ceeb` |
| 5 | 4 | `0x1504` | `0x4379` | 23 | `05 04 00` | `eae561e482cb2081bca924e7f6206f1648cbd090e8e3a136bc922fe67149860f` |

Numeric type inventory: event0/type0, event1/type1, and type4 events2–5. Raw +18..+20 values are retained as search leads only; no selector/caller claims are made here.

## Evidence boundary

**Confirmed**
- Original archive and map.dat identities, version1/13-section pack, section3 bounds/size/hash, 15×15 extents.
- Native post-span control/mode, prefix group width/count and all four prefix entries.
- Complete 256-read signed-BE16 cursor chain, event-count offset/value, all six descriptor offsets/types/counts/raw +18..+20 bytes, native command hashes and exact consumption to section end with zero trailing bytes.

**Open**
- Live values of the stage1 Result completion byte, `Game+0xA7E0`, mode selector and Script queue at the section transition; the native path is statically proven, not captured in a live session.
- Runtime EventCheck gates: SetBattle owner pair and `isBattled`; state0/state1 A7EC/completion/GetSoldier values; SetBaseUser coordinates, BASE_DATA sentinel and old/new owners; outer `hasWinner()` and queue occupancy.
- Entry values and live branch reachability for group2 bits7/8/9, dynamic STATE_DATA generalId, and actual tone/flash/SE/BGM presentation.
- Localized EventText strings/speaker labels, resource names and player-facing/authored meanings for result codes, counters and flag bits.

## Next bounded native action

Story stage2 / map.dat section3 is now command-level traced for all six event records: startup event0/type0 and event1/type1; type4 events2–5 via selector3/4/5 callers; bodies of 6, 26, 24, 23, 4 and 23 commands respectively. Begin the next untraced Story resource with map.dat section4 (Story stage3): verify its source bounds/hash and native prefix/256-cursor/event directory against the original archive, then prove the Story transition selector/section mapping and event caller/scheduling routes before decoding command bodies. Do not infer stage3 data or routes from section3.

## 4. Story stage1 → stage2 section selection and startup queue

### 4.1 Non-final Result transition selects section3

The selector-0 Story route is shared with the previously traced section2 transition. When the current Story index is1 and Result's embedded fade-out has completed, `Game::updateResult()` takes the non-final path (the final-stage test is index9):

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Game::updateResult()` entry | `0x386A4` | `0x39854` |
| Result-complete byte read (`Game+0x3165` alias) | `0x386C0` | `0x39870` |
| increment `Game+0xA7E0` (1 → 2) and clear `Game+0xA84C` | `0x38744–0x38750` | `0x398F0–0x39900` |
| call `GameStart(false)` | `0x38758` | `0x39908` |
| `GameStart(bool)` entry | `0x37F10` | `0x39064` |
| `GameStart` calls `initState()` | `0x37F28` | `0x3907C` |
| `GameStart` calls `LoadMapData(true)` | `0x37F34` | `0x39088` |
| `Game::LoadMapData(bool)` entry | `0x37A7C` | `0x38B90` |
| `LoadMapData` calls `MapData::LoadMapData(true)` | `0x37BDC` | `0x38D2C` |

`Game::LoadMapData` copies the incremented Game+0xA7E0 value into temporary `MapData+0x04`. `MapData::Initialize()` clears resource selector `MapData+0x00` to0; no intervening write changes it. `MapData::readPackData(0)` therefore chooses `map.dat`, and section index2 (zero-based) selects the third indexed section, whose file range is `[0x2E75,0x4438)`. This is the section3 payload identified in §1–3.

This proves section3 is the fresh stage2 resource after the non-final stage1 Result transition. It does not infer a live UI observation; the route follows the paired instructions and the supplied indexed-file header.

### 4.2 Section3 type0/type1 descriptor appearance and EventDataInit order

The original 30-byte descriptors at section offsets `0x129C` and `0x12E5` were inspected directly in `map.dat`. Both have `descriptor[+6]=0` and `descriptor[+7]=0`:

| Event | Type | Descriptor offset | +6 | +7 | Nested commands |
|---:|---:|---:|---:|---:|---:|
| 0 | 0 | `0x129C` | `0` | `0` | `6` |
| 1 | 1 | `0x12E5` | `0` | `0` | `26` |

`Script::IsEventAppear()` (ARMv7 `0x73C90`, ARMv6 `0x754D4`) reads descriptor byte +6 and returns success immediately when it is zero; on this path it does not enter `ConditionCheck`. Byte +7 is present and zero in these records, but is not consulted by the zero-appearance-byte fast path.

`Script::LoadMapEvent()` prepares a fresh event controller by calling `ScriptStackClear`, setting Script+0x11C=-1, calling `ScriptInit`, and then iterating the six descriptors in index order. Paired entry/call points:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Script::LoadMapEvent()` entry | `0x74010` | `0x75854` |
| ScriptStackClear call | `0x741D0` | `0x75A14` |
| ScriptInit call | `0x741E4` | `0x75A28` |
| `EventDataInit(index)` loop call | `0x74324` | `0x75B68` |
| `EventDataInit()` entry | `0x73EC4` | `0x75708` |
| `IsEventAppear()` entry | `0x73C90` | `0x754D4` |
| type1 pending-index store to Script+0x118 | `0x73F44` | `0x75788` |

Native type dispatch for these two records:
- Event0/type0 passes the immediate-success appearance gate and `EventDataInit` calls `ReserveScript(0)` during the descriptor loop. It is the first active/reserved event for the new section.
- Event1/type1 also passes the appearance gate, but `EventDataInit` stores index1 in the single deferred slot Script+0x118; it does not call `ReserveScript(1)` in this loop.

Because event0's immediate reservation occurs before event1's deferred store, event0 occupies the Script active/queue order before event1. `ReserveScript` does not execute the command body inline within EventDataInit.

### 4.3 Stage2 process path releases the deferred type1 entry

For Story selector0, the new section starts through the same stage introduction sequence established in the paired startup census: process0 Introduction → process2 FadeIn → process4 MapView → process3 stage YAS. `GameScene` performs EventCtrl/`isRun` before dispatching the current process handler. The stage-YAS completion routine then:

- updates the YAS completion path and closes/disposes the animation;
- sets Game process1;
- because Game+0xA7E4 is selector0 (not selector5), calls `RunStartScript()`.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Game::updateStageAnimation()` entry | `0x170C0` | `0x17C68` |
| completion branch / disposal | `0x17128–0x17154` | `0x17CD0–0x17CFC` |
| set process1 | `0x17160` | `0x17D08` |
| selector check (`Game+0xA7E4 != 5`) | `0x1716C` | `0x17D14` |
| `RunStartScript()` call | `0x17178` | `0x17D20` |
| `RunStartScript()` entry | `0x70CD0` | `0x724FC` |

`RunStartScript()` sees pending index1 at Script+0x118, calls `ReserveScript(1)`, then clears +0x118 to -1 and writes byte Script+0xB48=1. It does not dispatch the nested command list inline. Since event0 was reserved during EventDataInit, event1 is transferred behind event0 in the 16-slot Script queue.

The RunStartScript call occurs inside process3 after that GameScene invocation's EventCtrl/`isRun` check. Therefore the newly reserved event1's earliest ordinary EventCtrl dispatch is the next eligible GameScene update. If event0 remains active at that time, event1 stays behind it until ScriptFuncEnd queue promotion. The `isRun` gate prevents process1 from advancing through the stage continuation while Script work remains active.

**Confirmed:** section3 is selected by the stage1→stage2 non-final Result transition (`Game+0xA7E0:1→2`) in both ARMv6 and ARMv7. Section3 event0/type0 immediately reserves index0; event1/type1 (+6=0) stores index1 in +0x118; stage2 YAS completion transfers index1 through RunStartScript and ReserveScript behind event0.

**Open:** live values of the Result completion flag, current Game+0xA7E0 and selector during an actual play session; runtime drain timing; command-level bodies and caller routes for section3's six records.

## 5. Native type-4 caller routes (paired ARMv6 / ARMv7)

The six section3 descriptors are searched by `Script::EventCheck` from index0. The Game wrapper forwards all four arguments unchanged. The dispatcher filters descriptor type byte +1 and selector byte +18, runs `IsEventAppear`, then calls the matching type-specific reader. A matching reader only reserves the candidate when `Game::hasWinner()` is false; `ReserveScript` appends to the first free slot in the 16-entry Script queue. EventDataInit does not immediately reserve these type4 records.

### 5.1 Event2 — selector3, SetBattle unequal-owner pair

Event2 is descriptor section offset `0x1394` / file offset `0x4209`, raw +18..+20=`03 01 02`. It matches `CheckExtraEvent` selector3 at ARMv7 `0x6F918`, ARMv6 `0x71148`.

Selector3 first evaluates `Game::isBattled(thirdArgument,fourthArgument)` and rejects a pair already marked battled. It then reads descriptor signed byte +19 and +20 independently; each must match either the third or fourth caller argument, unless that individual descriptor byte is sentinel5 (wildcard). Thus this descriptor requires the ordered caller pair to contain values1 and2, in either orientation, and the exact `isBattled(third,fourth)` check must return false.

`Scene::Game::SetBattle(BASE_DATA&,int)` is the native caller. It only reaches the selector3 EventCheck when the selected BASE_DATA owner (`+0x04`) differs from the selected ARMY_DATA owner (`+0x00`):

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `SetBattle(BASE_DATA&,int)` entry | `0x2B240` | `0x2C168` |
| ARMY_DATA row lookup | `0x2B254–0x2B268` | `0x2C17C–0x2C190` |
| compare BASE_DATA owner with ARMY_DATA owner | `0x2B26C–0x2B27C` | `0x2C194–0x2C1A4` |
| `EventCheck(4,3,armyOwner+1,baseOwner+1)` | `0x2B28C–0x2B2AC` | `0x2C1B4–0x2C1D4` |

The third argument is selected `ARMY_DATA[armyIndex]+0x00` owner plus1; fourth is selected `BASE_DATA+0x04` owner plus1. For event2 to pass its selector3 byte tests, the two owners must be states0 and1 in either army/base orientation. The actual `isBattled` call receives that same ordered pair; do not normalize the pair order when recording battle-state lookup.

### 5.2 Event3 — selector4, SetGameEnd state1

Event3 descriptor section offset `0x142D` / file offset `0x42A2`, raw +18..+20=`04 01 00`. It matches `CheckExtraEvent` selector4 at ARMv7 `0x6F978`, ARMv6 `0x711A8`. The reader compares signed descriptor byte +19 with EventCheck argument3; descriptor byte +20 is not read.

`Scene::Game::SetGameEnd()` state1 branch calls `EventCheck(4,4,1,0)`. The paired guard and call sites are:

| State1 guard/action | ARMv7 | ARMv6 |
|---|---:|---:|
| `SetGameEnd()` entry | `0x15CA4` | `0x167B8` |
| test Game+0xA7EC bit1 | `0x15D3C–0x15D44` | `0x16850–0x16858` |
| read completion boolean Game+0xA810[1] | `0x15D50–0x15D64` | `0x16864–0x16878` |
| call `GetSoldier(1)` and require zero | `0x15D68–0x15D78` | `0x1687C–0x1688C` |
| set completion boolean true | `0x15D7C–0x15D94` | `0x16890–0x168A8` |
| `EventCheck(4,4,1,0)` | `0x15DA0` | `0x168B4` |

The fourth argument is the return value retained from `GetSoldier(1)` after the zero guard, not a duplicate state index. The completion boolean is written before EventCheck. The candidate must additionally pass the outer `hasWinner()`/queue admission in Script::EventCheck.

### 5.3 Event4 — selector4, SetGameEnd state0

Event4 descriptor section offset `0x14D0` / file offset `0x4345`, raw +18..+20=`04 00 00`. It uses the same selector4 reader and matches the state0 `EventCheck(4,4,0,0)` call. The state0 branch has an independent set of guards:

| State0 guard/action | ARMv7 | ARMv6 |
|---|---:|---:|
| test Game+0xA7EC bit0 | `0x15CB4–0x15CBC` | `0x167C4–0x167D0` |
| read completion boolean Game+0xA810[0] | `0x15CCC–0x15CE0` | `0x167E0–0x167F4` |
| call `GetSoldier(0)` and require zero | `0x15CE4–0x15CF0` | `0x167F8–0x1680C` |
| set completion boolean true | `0x15CF4–0x15D08` | `0x16808–0x1681C` |
| `EventCheck(4,4,0,0)` | `0x15D1C` | `0x16830` |

Selector4 matches descriptor +19=0 to the third caller argument0; +20=0 is unused. As with state1, the completion boolean is set before the call and the preceding `GetSoldier(0)` result supplies the fourth argument zero.

SetGameEnd checks state0 before state1. If both per-state gates pass during one SetGameEnd call, the state0 EventCheck is issued first and can reserve event4; the subsequent state1 EventCheck can then reserve event3. These are separate state-specific checks, not a single mutually exclusive selector4 choice.

### 5.4 Event5 — selector5, SetBaseUser owner change

Event5 descriptor section offset `0x1504` / file offset `0x4379`, raw +18..+20=`05 04 00`. It matches `CheckExtraEvent` selector5 at ARMv7 `0x6F984`, ARMv6 `0x711B4`. Selector5 reads signed descriptor byte +19 only; value4 is the wildcard and +20 is not consulted.

`Scene::Game::SetBaseUser(int x,int y,int newOwner)` calls `EventCheck(4,5,newOwner,0)` only after the new-owner/coordinate validation, the selected BASE_DATA row passes its leading -1 sentinel guard, and the existing owner differs from `newOwner`:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `SetBaseUser(int,int,int)` entry | `0x2CE2C` | `0x2DDA4` |
| owner/coordinate bounds | `0x2CE3C–0x2CE9C` | `0x2DDB4–0x2DE14` |
| BASE_DATA row resolution / leading sentinel | `0x2CEC4–0x2CF08` | `0x2DE3C–0x2DE80` |
| compare old owner with newOwner | `0x2CF0C–0x2CF14` | `0x2DE84–0x2DE8C` |
| `EventCheck(4,5,newOwner,0)` | `0x2CF20–0x2CF38` | `0x2DE98–0x2DEB0` |

An invalid/sentinel row or same-owner call bypasses the EventCheck. The descriptor's +19=4 passes the selector5 wildcard; +20=0 is unused. The outer no-winner gate remains required before reservation.

### 5.5 Negative selector/caller matches and search order

- Event0/type0 and event1/type1 are not candidates in this audit because EventCheck is called with eventType4; their appearance-success startup routes are a separate section4 matter.
- Event2 has selector +18=3 and is the first type4 candidate. It is considered by the SetBattle selector3 path; its byte constraints require the caller owner pair `{1,2}` and a false `isBattled` result.
- Events3 and4 both have selector +18=4. SetGameEnd state0 is tested first and matches only event4 (+19=0); state1 follows and matches only event3 (+19=1). Selector4 ignores +20.
- Event5 is the only selector +18=5 candidate; its +19 wildcard4 passes the guarded SetBaseUser call. Selector5 ignores +20.
- No section3 descriptor has selector +18=1,2,6 or7, so the turnEnd selector1, nonmatching selector2, and CheckExtraEvent selector6/7 paths do not match a type4 record in this section.

**Confirmed:** all four section3 type4 records now have paired native caller/selector matches: event2 selector3/SetBattle owner pair `{1,2}` plus not-battled predicate; event3 selector4/SetGameEnd state1 `(4,4,1,0)`; event4 selector4/state0 `(4,4,0,0)`; event5 selector5/guarded SetBaseUser `(4,5,newOwner,0)`. Callsite guards, selector-reader addresses, and search/queue behavior are recorded above.

**Open:** runtime owner pair and `isBattled` value; per-state A7EC/completion/GetSoldier values; SetBaseUser coordinates, sentinel and owner values; outer hasWinner/queue occupancy; actual trigger occurrences. Nested command bodies remain undecoded.

## 6. Event0 — six-command immediate type0 startup body

Event0 is the immediate type0 record. Section4 proves the scheduler route: EventDataInit calls `ReserveScript(0)` after `IsEventAppear(0)` succeeds; event1/type1 remains pending in Script+0x118 until stage2's YAS-completion RunStartScript path.

Event0's concatenated marker+payload SHA-256 is `9f3678c8c587680b791d4305d3f8d31860089736a8589364cf3d0859e1c99e2e`, matching the original map.dat directory in §3.

| Index | Native string hex | Decode / operands |
|---:|---|---|
| 0 | `25 01 00 02 00 07 02` | Opcode37 `ifScript`, category1, true destination2; tests EventFlag group2 bit7 for clear. |
| 1 | `23 01 00 05` | Opcode35 `skipGotoScript`: permission1; stores absolute skip destination5. Reached only if group2 bit7 was already set. |
| 2 | `1F 02` | Opcode31 `bgmPlayScript`: request `Manager::playBgm(2)`. |
| 3 | `02 00 00 C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00` | Opcode2 `sentenceScript`; the handler ignores the complete 19-byte payload. |
| 4 | `1C 0F` | Opcode28 `waitScript(15)` would initialize 30 Script wait-update passes if dispatched; it is skipped by sentenceScript's native cursor effect. |
| 5 | `2A` | Opcode42 `ScriptFuncEnd`. |

### 6.1 Condition and optional skip configuration

Command0 condition bytes are `00 07 02`: signed BE16 bit index7, group selector2, high/expected-state bit clear. Category1 invokes `EventFlag(group2,bit7,flopCheck=3)` and compares the returned bit state with zero. It is true exactly when group2 bit7 is clear.

- If bit7 is clear, ifScript branches directly to command2, bypassing command1's optional skip configuration.
- If bit7 is already set, execution falls through to command1, which stores destination5 in Script+0x11C. This only configures skip availability; the separate Script::skip() input path must consume the target. No actual player skip is observed.

### 6.2 sentenceScript double cursor advance skips command4

Command3 dispatches to `Script::sentenceScript(std::string const&)` (ARMv7 `0x6F5FC`, ARMv6 `0x70E20`). The handler increments Script+0x10C on entry and returns0 without reading the command string or any of its 19 payload bytes. The common ScriptFunc postamble then increments the same cursor once more (ARMv7 `0x73B94–0x73BC0`, ARMv6 `0x753D8–0x75404`). Starting from command3, the double increment moves directly to command5; command4's waitScript(15) is never dispatched.

For the current Story section, Game+0xA7E4 is selector0 and Game+0xA7E0 is stage index2. sentenceScript's Story-ending branch only checks stage index9, so it does not call `isOwnOnlyAlive()` or `toEndingProcess()` here. It performs only the cursor increment and returns0.

### 6.3 Resulting event0 behavior

- Both branch outcomes reach command2 and request BGM track2. The command-dispatch request is confirmed; actual audible playback remains subject to Manager's current-track/resource guards.
- When group2 bit7 is clear, command1 is bypassed. When bit7 is set, command1 configures skip destination5; absent an actual skip action, BGM2 and sentenceScript still run.
- sentenceScript bypasses command4 in either case, and command5 ScriptFuncEnd ends event0. It does not mutate group2 bit7.
- Because the dispatched commands before ScriptFuncEnd are synchronous and command4 is skipped, event0 can complete through command5 during its ordinary EventCtrl dispatch. The queued/pending type1 event1 remains governed by the startup handoff in §4.

Paired handler entries: ifScript V7/V6 `0x737AC/0x74FF4`; skipGotoScript `0x6E198/0x6F994`; bgmPlayScript `0x6E404/0x6FBFC`; sentenceScript `0x6F5FC/0x70E20`; ScriptFuncEnd `0x70D00/0x7252C`; EventFlag `0x700C4/0x718FC`.

**Confirmed:** all six event0 command strings are accounted for. The event tests group2 bit7, optionally configures skip5 when already set, requests BGM2, then sentenceScript double-increments the command cursor over waitScript(15) and ScriptFuncEnd completes the immediate type0 event.

**Open:** entry value and authored meaning of group2 bit7; whether an independent skip action occurs; actual audio playback; event1/type1's 26-command body; localized text and player-facing purpose.

## 7. Event1 — 26-command deferred type1 Story stage2 body

Section4 proves the scheduler route: EventDataInit stores event1 in Script+0x118; stage2 YAS completion calls RunStartScript, which reserves event1 behind the already-reserved event0. This section decodes the event1 nested body after that caller/queue proof.

Event1 concatenated marker+payload SHA-256: `fe6578d71718adb48f9d8ceabd352f140c7b78c70fdcd3db7435e09972c43082`, matching the original map.dat directory in §3.

### 7.1 Exact native command strings

| Index | Native string hex | Decode / operands |
|---:|---|---|
| 0 | `25 01 00 03 00 07 02` | Opcode37 `ifScript`, category1, true destination3; tests EventFlag group2 bit7 for clear. |
| 1 | `23 01 00 19` | Opcode35 `skipGotoScript`: permission1; stores absolute skip destination25. Reached when group2 bit7 is already set. |
| 2 | `29` | Opcode41 shared cursor advance: increments Script+0x10C and returns from this ScriptFunc call. |
| 3 | `1C 14` | Opcode28 `waitScript(20)`: 40 Script wait-update passes. |
| 4 | `12 00 0B 02 02 00 0C 00 00 00 01 00` | Opcode18 `effectScript`: selector11, mode2, signed STATE_DATA index0 at +5, wait flag1 at +10. Byte +6=`0x0C` is not consumed by mode2. Starts the state0 head-base YAS animation and waits in state18 for playback completion. |
| 5 | `13 00` | Opcode19: no dedicated handler; advances through the common command-dispatch postamble. |
| 6 | `1C 0A` | waitScript(10): 20 Script wait-update passes. |
| 7 | `00 01 1F 01 14 01 01` | Opcode0 `messageScript` → `addEventText(1,1,1,20)`. |
| 8 | `1C 05` | waitScript(5): 10 wait-update passes. |
| 9 | `00 02 A9 00 00 01 02` | messageScript → `addEventText(0,2,2,0)`. |
| 10 | `1C 05` | waitScript(5): 10 wait-update passes. |
| 11 | `00 13 1F 01 14 01 01` | messageScript → `addEventText(1,19,1,20)`. |
| 12 | `1C 05` | waitScript(5): 10 wait-update passes. |
| 13 | `00 14 A9 00 00 01 02` | messageScript → `addEventText(0,20,2,0)`. |
| 14 | `1C 05` | waitScript(5): 10 wait-update passes. |
| 15 | `00 03 1F 01 14 01 01` | messageScript → `addEventText(1,3,1,20)`. |
| 16 | `1C 05` | waitScript(5): 10 wait-update passes. |
| 17 | `00 04 A9 00 00 01 02` | messageScript → `addEventText(0,4,2,0)`. |
| 18 | `1C 0F` | waitScript(15): 30 wait-update passes. |
| 19 | `29` | Opcode41 shared cursor advance: increments Script+0x10C and returns from this ScriptFunc call. |
| 20 | `12 00 12 00 00 02 02 00 00 00 01 01` | Opcode18 `effectScript`: selector18, mode0, explicit matrix coordinates `(2,2)`, wait flag1 at +10. Initializes generic base-cursor effect subtype `18−17=1`; waits in state18 for the cursor effect to finish. Trailing byte +11=1 is not consumed by the confirmed handler. |
| 21 | `1C 0A` | waitScript(10): 20 wait-update passes after the state18 cursor effect releases. |
| 22 | `00 05 A9 02 00 01 01` | messageScript → `addEventText(2,5,1,0)`. |
| 23 | `1E 00 01 00 14` | Opcode30 `bgmFadeScript`: gate byte+1=0, so no Manager::playBgm call; no-op. |
| 24 | `04 02 00 07 01` | Opcode4 `flagScript`: EventFlag group2 bit7, operation1 (set). The group2 mutation tail copies the flag words to SaveData::Skip and calls save(). |
| 25 | `2A` | Opcode42 `ScriptFuncEnd`. |

### 7.2 Entry condition, skip and persistent one-time bit

Command0 condition bytes are `00 07 02`: signed BE16 bit index7, group selector2, expected state clear. Category1 invokes `EventFlag(group2,bit7,flopCheck=3)` and compares the returned bit state with0. It is true exactly when group2 bit7 is clear.

- If bit7 is clear, ifScript branches directly to command3; it bypasses command1's optional skip configuration and command2's one-update cursor split.
- If bit7 is already set, command1 configures skip destination25. This only exposes `Script::isSkipable()`; it does not jump immediately. Command2 then advances the current command cursor and returns from that ScriptFunc call; absent an actual skip action, the next dispatch begins command3.
- On normal completion, command24 sets group2 bit7 with EventFlag operation1. The native group2 mutation path copies the updated group2 flag words into SaveData::Skip and calls save().
- If an actual skip action consumes destination25, it jumps directly to command25 and bypasses commands3–24; bit7 was already set on that entry path. No actual player skip is observed.

Event0 and event1 share group2 bit7. Event0 checks it and does not mutate it; event1 checks it and sets/saves it on ordinary completion. This proves their shared gate/one-time state relation, not the authored meaning of the bit.

### 7.3 Effect handlers and state18 completion

Command4 effectScript selector11/mode2 reads byte+5 as signed STATE_DATA index0. It resolves that state's current head-base index at STATE_DATA+0x04, looks up the BASE_DATA row, converts its hit-test origin through Game::toLocalPoint, and starts the Script-owned YAS animation. Byte+6 (`0x0C`) is not read by this mode2 branch. The nonzero byte+10 enters Script state18; EffectFunc updates the animation until `yas::Animation::isPlayEnd()` releases the state.

Command20 effectScript selector18/mode0 uses unsigned bytes+5/+6 as matrix coordinates `(2,2)`. The generic selector18..23 branch resolves the matching local base position, appends the marker position to Script's cursor-effect vector, lazily loads `base_flash.png`, selects subtype `18−17=1` (zero-based atlas tile index0, column0,row0), and enters Script state18. The archive does not include `base_flash.png`, so the tile's visual name/meaning remains unverified. EffectFunc calls `updateBaseCursorEffect()` while state18/mode1; it toggles the cursor visibility on the Game+0xA690 modulo-10 gate, increments the per-update counter, and clears marker positions/releases state after the counter exceeds60 (61 update calls).

These are independent asynchronous effect waits. They are not opcode28's fixed wait counts and are excluded from the wait total below. Both state18 effects must release before the next Script command is dispatched.

### 7.4 Numeric messages, waits and BGM

There are seven opcode0 EventText submissions. Their exact numeric arguments in native order `(cmd[+3],cmd[+1],signed(cmd[+6]),cmd[+4])` are:

`(1,1,1,20)`, `(0,2,2,0)`, `(1,19,1,20)`, `(0,20,2,0)`, `(1,3,1,20)`, `(0,4,2,0)`, `(2,5,1,0)`.

There are nine opcode28 waits with encoded arguments `20,10,5,5,5,5,5,15,10`: sum80, multiplied by2, for **160 Script wait-update passes**. Commands4 and20 are separate state18 effect-completion gates, not part of this 160-pass total.

Command23's bgmFadeScript gate byte+1 is zero, so it performs no BGM transition. The event body contains no BGM play or SoundEffect request.

### 7.5 Paired native handler verification

| Handler | ARMv7 | ARMv6 |
|---|---:|---:|
| ifScript | `0x737AC` | `0x74FF4` |
| skipGotoScript | `0x6E198` | `0x6F994` |
| waitScript | `0x6DA08` | `0x6F204` |
| effectScript | `0x72E64` | `0x74610` |
| messageScript | `0x6F6E0` | `0x70F0C` |
| bgmFadeScript | `0x6E428` | `0x6FC20` |
| flagScript | `0x701FC` | `0x71A34` |
| ScriptFuncEnd | `0x70D00` | `0x7252C` |
| `updateBasePointEffect` | `0x7080C` | `0x7203C` |
| `updateBaseCursorEffect` | `0x73348` | `0x74B8C` |
| `drawBasePointEffect` | `0x70F08` | `0x720D8` |
| `drawBaseCursorEffect` | `0x719A0` | `0x731CC` |

Generic mode/offset semantics and the paired state18 effect consumers are documented in `docs/MAP_EVENT_NOTES.md` §Command argument layout—opcode18 and §State18 consumer.

**Confirmed:** all26 native event1 strings are accounted for. The event checks group2 bit7; optionally configures skip25 if the bit was already set; runs one state0 head-base YAS effect, seven numeric EventText submissions, nine waitScript commands (160 wait-update passes), one explicit matrix `(2,2)` base-cursor effect, a no-op BGM-fade record, then sets/saves group2 bit7 and ends. It contains no map-scroll opcode, BGM play or SoundEffect request.

**Open:** runtime entry value of group2 bit7 and actual skip use; current STATE_DATA[0] head-base index; existence/position of BASE_DATA matrix `(2,2)` in this stage; actual YAS/atlas rendering; localized EventText text and authored narrative purpose.

## 8. Event2 — 24-command selector3 / SetBattle unequal-owner body

Event2 is the type4 descriptor at section offset `0x1394` / file offset `0x4209`, raw +18..+20=`03 01 02`. Section5 proves its native caller: `SetBattle(BASE_DATA&,int)` issues `EventCheck(4,3,armyOwner+1,baseOwner+1)` only when army/base owners differ; selector3 checks the pair is not already battled and both descriptor bytes +19/+20 independently match either owner+1 value or wildcard5. For this descriptor the ordered caller pair must contain values1 and2 in either orientation and `isBattled(third,fourth)` must return false.

Event2's concatenated marker+payload SHA-256 is `1a57a9f57a06d7229121435acd3c208a6450d68bb7ff272b3a9eab15edef1afe`, matching the original DAT directory.

### 8.1 Exact native command strings

| Index | Native string hex | Decode / operands |
|---:|---|---|
| 0 | `25 01 00 02 00 08 02` | Opcode37 `ifScript`, category1, true destination2; tests EventFlag group2 bit8 for clear. |
| 1 | `23 01 00 17` | Opcode35 `skipGotoScript`: permission1; stores absolute skip destination23. Reached when group2 bit8 is already set. |
| 2 | `1C 07` | Opcode28 `waitScript(7)`: 14 Script wait-update passes. |
| 3 | `16 01 08 00 00 00 80 01` | Opcode22 tone-in: direction1, duration8 ToneFunc calls, RGB `(0,0,0)`, maximum alpha128, wait flag1. |
| 4 | `1C 0A` | waitScript(10): 20 Script wait-update passes; ToneFunc independently completes the eight-call fade during this wait. |
| 5 | `20 20` | Opcode32 `sePlayScript`: command selector32 maps to Manager::playSe index19, non-looping request. |
| 6 | `1C 1E` | waitScript(30): 60 wait-update passes. |
| 7 | `20 0A` | Opcode32 selector10 maps to Manager::playSe index8, non-looping request. |
| 8 | `15 FF FF FF 01 80` | Opcode21 `flashScript`: input RGB `(255,255,255)` is halved to `(127,127,127)`; duration1×4=4 EventCtrl countdown passes; alpha128. |
| 9 | `1C 0A` | waitScript(10): 20 update passes; the independent flash countdown completes during this wait. |
| 10 | `20 1C` | Opcode32 selector28 maps to Manager::playSe index20, non-looping request. |
| 11 | `15 FF FF FF 01 80` | Second flash with the same RGB `(127,127,127)`, alpha128, duration4 EventCtrl passes. |
| 12 | `1C 0F` | waitScript(15): 30 update passes; the second flash completes during this wait. |
| 13 | `00 06 A9 00 17 01 03` | Opcode0 `messageScript` → `addEventText(0,6,3,23)`. |
| 14 | `1C 05` | waitScript(5): 10 update passes. |
| 15 | `00 07 1F 01 02 01 02` | messageScript → `addEventText(1,7,2,2)`. |
| 16 | `1C 05` | waitScript(5): 10 update passes. |
| 17 | `00 08 A9 00 17 01 03` | messageScript → `addEventText(0,8,3,23)`. |
| 18 | `1C 05` | waitScript(5): 10 update passes. |
| 19 | `00 09 1F 01 02 01 02` | messageScript → `addEventText(1,9,2,2)`. |
| 20 | `1C 0A` | waitScript(10): 20 update passes. |
| 21 | `16 00 08 00 00 00 80 01` | Opcode22 tone-out: direction0, duration8 ToneFunc calls, RGB `(0,0,0)`, maximum alpha128, wait flag1. |
| 22 | `04 02 00 08 01` | Opcode4 `flagScript`: EventFlag group2 bit8, operation1 (set). Group2 writes copy the flag words to SaveData::Skip and call save(). |
| 23 | `2A` | Opcode42 `ScriptFuncEnd`. |

### 8.2 Entry condition, skip and persistent marker

Command0 condition bytes are `00 08 02`: signed BE16 bit index8, group selector2, expected state clear. Category1 invokes `EventFlag(group2,bit8,flopCheck=3)` and compares the returned bit state with0. It is true exactly when group2 bit8 is clear.

- If bit8 is clear, ifScript branches directly to command2, bypassing command1's optional skip configuration.
- If bit8 is already set, command1 configures skip destination23. This is only `Script::isSkipable()` availability; no immediate jump occurs. The ordinary path continues through command2 unless a separate `Script::skip()` action consumes the destination.
- On normal completion, command22 sets group2 bit8 with EventFlag operation1. The native group2 mutation tail copies the updated group2 flag words into SaveData::Skip and calls save().
- If an actual skip action consumes destination23, it jumps directly to ScriptFuncEnd and bypasses commands2–22; bit8 was already set on that entry path. No actual player skip is observed.

### 8.3 Tone, flash and SoundEffect effects

Command3 fades in a black full-screen tone overlay (direction1, RGB0/0/0, maximum alpha128) over eight ToneFunc calls. Command21 requests the reverse fade-out over eight calls. Tone state22 is advanced independently by ToneFunc during EventCtrl; the explicit opcode28 waits hold Script state28 while the fade proceeds.

Both flash commands use input RGB255/255/255, halved by `flashScript` to127/127/127, alpha128 and a four-count EventCtrl countdown. DrawEventCtrl fills the screen only on odd countdown values; EventCtrl decrements the countdown once per update. Each following waitScript lasts20 or30 update passes, so the four-count flash completes during that wait. These are native update counts, not seconds or proven rendered frames.

The three `sePlayScript` selectors map through the native 35-entry selector table to SoundEffect indices19,8,20. Manager::playSe obtains the shared SoundEffect, applies configured volume, and calls `SoundEffect::play(false)`; each is a non-looping request. Actual sound audibility/resource labels are not established.

### 8.4 Numeric messages and wait totals

The four opcode0 EventText tuples in native order `(cmd[+3],cmd[+1],signed(cmd[+6]),cmd[+4])` are `(0,6,3,23)`, `(1,7,2,2)`, `(0,8,3,23)`, `(1,9,2,2)`. Their localized text is unresolved.

There are nine opcode28 waits with arguments `7,10,30,10,15,5,5,5,10`: encoded sum97, multiplied by2, for **194 Script wait-update passes**. The two tone fades (eight ToneFunc calls each) and two flashes (four EventCtrl countdown passes each) are independent counters and are not included in194.

### 8.5 Paired native handler verification

| Handler | ARMv7 | ARMv6 |
|---|---:|---:|
| ifScript | `0x737AC` | `0x74FF4` |
| skipGotoScript | `0x6E198` | `0x6F994` |
| waitScript | `0x6DA08` | `0x6F204` |
| toneScript | `0x6D990` | `0x6F18C` |
| flashScript | `0x6D92C` | `0x6F128` |
| sePlayScript | `0x6E27C` | `0x6FA74` |
| messageScript | `0x6F6E0` | `0x70F0C` |
| flagScript | `0x701FC` | `0x71A34` |
| ScriptFuncEnd | `0x70D00` | `0x7252C` |
| Manager::playSe | `0xDF0FC` | `0xE0EC8` |

**Confirmed:** all24 native command strings are accounted for. The body checks group2 bit8, optionally configures skip23, requests three non-looping SE indices19/8/20, runs black tone-in/out, displays two white four-count flashes, submits four numeric EventText records, performs nine waits totaling194 update passes, sets/saves bit8, and ends. All command branches are forward-only.

**Open:** runtime group2 bit8 entry value and skip use; SetBattle owner pair `{1,2}`/isBattled result at trigger time; actual SE/tone/flash playback; localized EventText text and resource names; authored meaning of bit8/presentation.

## 9. Event3 — 23-command selector4 / SetGameEnd state1 body

Event3 is the type4 descriptor at section offset `0x142D`, file offset `0x42A2`, raw +18..+20=`04 01 00`. Section5 proves its caller: `SetGameEnd` state1 issues `EventCheck(4,4,1,0)` after the state1 A7EC/completion/GetSoldier gates. Selector4 compares descriptor signed byte +19 with argument3; byte +20 is unused. The caller and paired guards are documented in §5.2.

Event3's concatenated marker+payload SHA-256 is `0a70809903a59302acaced1367749112153267f3acae78e3a7c0834560fc80b2`, matching §3's original-resource directory.

### 9.1 Exact native command strings

| Index | Native string hex | Decode / operands |
|---:|---|---|
| 0 | `1C 0A` | Opcode28 `waitScript(10)`: 20 Script wait-update passes. |
| 1 | `00 10 5B 02 02 01 00` | Opcode0 `messageScript` → `addEventText(2,16,0,2)`. |
| 2 | `1E 00 01 00 1E` | Opcode30 `bgmFadeScript`: gate byte+1=0; no Manager::playBgm call, so this is a no-op. |
| 3 | `25 06 01 00 05 00 09 02` | Opcode37 `ifScript`, category1, true destination5; tests EventFlag group2 bit9 for clear. |
| 4 | `23 01 00 15` | Opcode35 `skipGotoScript`: permission1; stores absolute skip destination21. Reached only when bit9 is already set. |
| 5 | `16 01 08 00 00 00 80 01` | Opcode22 tone-in: direction1, duration8 ToneFunc calls, RGB `(0,0,0)`, maximum alpha128, wait flag1. |
| 6 | `1C 0A` | waitScript(10): 20 wait-update passes; ToneFunc independently completes the eight-call fade during this wait. |
| 7 | `00 0A 1F 01 14 01 01` | messageScript → `addEventText(1,10,1,20)`. |
| 8 | `1C 05` | waitScript(5): 10 update passes. |
| 9 | `00 0B A9 00 02 01 02` | messageScript → `addEventText(0,11,2,2)`. |
| 10 | `1C 0A` | waitScript(10): 20 update passes. |
| 11 | `00 0C 1F 01 14 01 01` | messageScript → `addEventText(1,12,1,20)`. |
| 12 | `1C 05` | waitScript(5): 10 update passes. |
| 13 | `00 0D A9 00 02 01 02` | messageScript → `addEventText(0,13,2,2)`. |
| 14 | `1C 05` | waitScript(5): 10 update passes. |
| 15 | `00 0E 1F 01 14 01 01` | messageScript → `addEventText(1,14,1,20)`. |
| 16 | `1C 05` | waitScript(5): 10 update passes. |
| 17 | `00 0F A9 00 02 01 02` | messageScript → `addEventText(0,15,2,2)`. |
| 18 | `1E 00 01 00 14` | Opcode30 `bgmFadeScript`: gate byte+1=0; no-op. |
| 19 | `16 00 08 00 00 00 80 01` | Opcode22 tone-out: direction0, duration8 ToneFunc calls, RGB `(0,0,0)`, maximum alpha128, wait flag1. |
| 20 | `04 02 00 09 01` | Opcode4 `flagScript`: EventFlag group2 bit9, operation1 (set); group2 mutations copy the flag words to SaveData::Skip and call save(). |
| 21 | `28 00` | Opcode40 `gameEndScript`, signed numeric result0; writes Game+0xA850=0, calls ScriptStackClear, returns1. |
| 22 | `2A` | Opcode42 ScriptFuncEnd; structurally present but unreachable because command21 returns1 and clears the Script stack. |

### 9.2 Entry condition, optional skip and persistent marker

Command3 condition bytes are `00 09 02`: signed BE16 bit index9, group selector2, expected state clear. Category1 invokes `EventFlag(group2,bit9,flopCheck=3)` and compares the returned bit state with0. It is true exactly when group2 bit9 is clear.

- If bit9 is clear, ifScript branches directly to command5 and bypasses command4's optional skip configuration.
- If bit9 is already set, command4 configures skip destination21. It does not jump immediately; an actual `Script::skip()` action is a separate input path and has not been observed.
- On ordinary completion, command20 sets group2 bit9 using EventFlag operation1. The native group2 mutation tail copies the updated group2 flag words into SaveData::Skip and calls save().
- If an actual skip action consumes destination21, it jumps directly to gameEndScript(0), bypassing commands5–20; bit9 was already set on that entry path.

Bits4,5,6,7 and9 are separate markers used by distinct scripts in this stage. Event3 sets/saves bit9 only; do not merge it with the event0/event1 bit7 or event2 bit8 pair.

### 9.3 Tone, messages, waits and terminal result

Commands5 and19 perform black full-screen tone-in/tone-out, direction1/0, maximum alpha128, duration8 ToneFunc calls each. Tone state22 advances independently through ToneFunc during EventCtrl; the opcode28 waits are separate fixed Script wait-state counters.

There are seven EventText submissions; exact tuples in native order `(cmd[+3],cmd[+1],signed(cmd[+6]),cmd[+4])` are `(2,16,0,2)`, `(1,10,1,20)`, `(0,11,2,2)`, `(1,12,1,20)`, `(0,13,2,2)`, `(1,14,1,20)`, `(0,15,2,2)`. Localized strings remain unresolved.

There are seven opcode28 waits with arguments `10,10,5,10,5,5,5`: sum50, multiplied by2, for **100 Script wait-update passes**. The two tone fades (eight ToneFunc calls each) are independent and are not included in100.

Both bgmFadeScript commands have gate byte0 and do not call Manager::playBgm. There is no BGM-play or SoundEffect command. Command21 stores numeric result0 in Game+0xA850 and calls ScriptStackClear; it is a real result code, but its player-facing meaning is not assigned. The following ScriptFuncEnd at command22 is unreachable on normal completion.

### 9.4 Paired native handler verification

| Handler | ARMv7 | ARMv6 |
|---|---:|---:|
| ifScript | `0x737AC` | `0x74FF4` |
| skipGotoScript | `0x6E198` | `0x6F994` |
| waitScript | `0x6DA08` | `0x6F204` |
| messageScript | `0x6F6E0` | `0x70F0C` |
| bgmFadeScript | `0x6E428` | `0x6FC20` |
| toneScript | `0x6D990` | `0x6F18C` |
| flagScript | `0x701FC` | `0x71A34` |
| gameEndScript | `0x6E7B0` | `0x6FFA8` |
| ScriptStackClear | `0x6E68C` | `0x6FE84` |

**Confirmed:** all23 native command strings are accounted for. The event checks group2 bit9; when already set it optionally configures skip21; the normal path performs tone-in/out around seven numeric EventText records, seven waits totaling100 update passes, two no-op BGM-fade commands, sets/saves bit9, then terminates with gameEnd result0 and ScriptStackClear. Command22 ScriptFuncEnd is unreachable.

**Open:** runtime entry bit9, actual skip input, state1 SetGameEnd gates at this occurrence, actual tone rendering/audio, localized EventText and authored meaning of result0/bit9.

## 10. Event4 — four-command selector4 / SetGameEnd state0 terminal body

Event4 is the type4 descriptor at section offset `0x14D0`, file offset `0x4345`, raw +18..+20=`04 00 00`. Section5.3 proves its caller: `SetGameEnd()` state0 issues `EventCheck(4,4,0,0)` after the state0 A7EC/completion/GetSoldier guards. Selector4 compares descriptor signed byte +19 with argument3; byte +20 is unused. The caller checks state0 before state1.

Event4's concatenated marker+payload SHA-256 is `73511b47a16d0e644b727ba698a0b2c92f00e590e0dd82373a94bf38a5d5ceeb`, matching §3.

### 10.1 Exact native command strings

| Index | Native string hex | Decode / operands |
|---:|---|---|
| 0 | `1C 0A` | Opcode28 `waitScript(10)`: 20 Script wait-update passes. |
| 1 | `00 11 5B 02 00 01 00` | Opcode0 `messageScript` → `addEventText(2,17,0,0)`. |
| 2 | `1E 00 01 00 14` | Opcode30 `bgmFadeScript`: gate byte+1=0; does not call Manager::playBgm; no-op. |
| 3 | `28 01` | Opcode40 `gameEndScript`, signed numeric result1; stores Game+0xA850=1, calls ScriptStackClear, returns1. |

There is no explicit opcode42 ScriptFuncEnd record. The terminal opcode40 is the final command and terminates the active Script stack.

### 10.2 Terminal result and paired native handlers

`gameEndScript` is ARMv7 entry `0x6E7B0`, ARMv6 `0x6FFA8`. It reads signed byte +1, writes that value to Game+0xA850, calls ScriptStackClear (ARMv7 `0x6E68C`, ARMv6 `0x6FE84`) and returns1. The nonzero handler result exits ScriptFunc without running its common cursor postamble.

`Scene::Game::hasWinner()` uses Game+0xA850 != -1 as the result-present test. Therefore numeric1 is a concrete result code, but this command alone does not establish whether1 means win, loss, draw or another authored outcome.

Command2's bgmFadeScript gate0 is a no-op. This four-command body has no BGM-play, SoundEffect, tone, flash, effect, map or flag command. The only presentation request is the numeric EventText tuple after the fixed wait20.

| Handler | ARMv7 | ARMv6 |
|---|---:|---:|
| waitScript | `0x6DA08` | `0x6F204` |
| messageScript | `0x6F6E0` | `0x70F0C` |
| bgmFadeScript | `0x6E428` | `0x6FC20` |
| gameEndScript | `0x6E7B0` | `0x6FFA8` |
| ScriptStackClear | `0x6E68C` | `0x6FE84` |
| SetGameEnd state0 EventCheck | `0x15D1C` | `0x16830` |

**Confirmed:** all four event4 strings are accounted for. The selector4/state0 body waits20 update passes, submits `addEventText(2,17,0,0)`, executes an inactive BGM fade, then writes Game+0xA850=1 and clears the Script stack. No explicit ScriptFuncEnd follows.

**Open:** runtime state0 caller gates; localized EventText; player-facing meaning of result1; any subsequent Result/WinAnimation transition at runtime.

## 11. Event5 — 23-command selector5 / SetBaseUser owner-change body

Event5 is the type4 descriptor at section offset `0x1504`, file offset `0x4379`, raw descriptor +18..+20=`05 04 00`. Section5.4 proves the native route: `Scene::Game::SetBaseUser(int x,int y,int newOwner)` calls `EventCheck(4,5,newOwner,0)` after coordinate/range validation, after the selected BASE_DATA row passes its leading -1 sentinel guard, and only when its old owner differs from `newOwner`. Selector5 reads descriptor signed byte +19; value4 is the wildcard, and +20 is unused.

The descriptor's signed BE16 nested-string count is23. The command stream begins at file offset `0x4399` (section offset `0x1524`) and ends at exclusive file offset `0x4438` (section offset `0x15C3`). All 23 strings are decoded from the original `map.dat` section3. Concatenated marker+payload SHA-256, excluding the signed-length wire bytes, is `eae561e482cb2081bca924e7f6206f1648cbd090e8e3a136bc922fe67149860f`, matching the directory in §3.

### 11.1 Exact native command strings

| Index | Native string hex | Decode / operands |
|---:|---|---|
| 0 | `29` | Opcode41, shared command advance. |
| 1 | `25 00 00 16 01 00 00 04 00 00 00 00 00 06` | Opcode37 ifScript, category0, target22. Condition is `GetExpressionVariable(type1,arg0)` (neutral base count) with operator4 and literal6: native B<=A order means `6 <= neutralBaseCount`, i.e. count>=6. |
| 2 | `29` | Opcode41, shared command advance. |
| 3 | `25 01 00 16 00 00 80` | Opcode37 ifScript, category1, target22; EventFlag group0 bit0 is expected set. |
| 4 | `25 00 00 06 01 00 01 04 00 00 00 00 00 0F` | Opcode37 ifScript, category0, target6. `GetExpressionVariable(type1,arg1)` = state0 base count; operator4 with literal15 means `15 <= state0BaseCount`, i.e. count>=15. |
| 5 | `26 00 0C` | Opcode38 gotoScript, absolute target12. Skips the first presentation branch when state0 base count is below15. |
| 6 | `16 01 06 00 00 00 80 01` | Opcode22 toneScript: direction1 fade-in, duration6 ToneFunc calls, RGB(0,0,0), maximum alpha128, wait flag1. |
| 7 | `00 69 A9 00 04 01 02` | Opcode0 messageScript → `addEventText(0,105,2,4)`. |
| 8 | `16 00 06 00 00 00 80 01` | Opcode22 toneScript: direction0 fade-out, duration6 ToneFunc calls, RGB(0,0,0), maximum alpha128, wait flag1. |
| 9 | `04 00 00 00 01` | Opcode4 flagScript: EventFlag group0 bit0, operation1 (set). |
| 10 | `04 00 00 01 00` | Opcode4 flagScript: EventFlag group0 bit1, operation0 (clear). |
| 11 | `26 00 15` | Opcode38 gotoScript, absolute target21. Ends the first presentation branch and skips the second branch. |
| 12 | `29` | Opcode41, shared command advance. |
| 13 | `25 01 00 16 00 01 80` | Opcode37 ifScript, category1, target22; EventFlag group0 bit1 is expected set. |
| 14 | `25 00 00 10 01 00 01 05 00 00 00 00 00 03` | Opcode37 ifScript, category0, target16. `GetExpressionVariable(type1,arg1)` = state0 base count; operator5 with literal3 means `3 >= state0BaseCount`, i.e. count<=3. |
| 15 | `26 00 15` | Opcode38 gotoScript, absolute target21. Ends the second test when state0 base count is above3. |
| 16 | `16 01 06 00 00 00 80 01` | Opcode22 toneScript: direction1 fade-in, duration6 ToneFunc calls, RGB(0,0,0), maximum alpha128, wait flag1. |
| 17 | `00 6B A9 00 02 01 02` | Opcode0 messageScript → `addEventText(0,107,2,2)`. |
| 18 | `16 00 06 00 00 00 80 01` | Opcode22 toneScript: direction0 fade-out, duration6 ToneFunc calls, RGB(0,0,0), maximum alpha128, wait flag1. |
| 19 | `04 00 00 00 00` | Opcode4 flagScript: EventFlag group0 bit0, operation0 (clear). |
| 20 | `04 00 00 01 01` | Opcode4 flagScript: EventFlag group0 bit1, operation1 (set). |
| 21 | `29` | Opcode41, shared command advance. |
| 22 | `2A` | Opcode42 ScriptFuncEnd. |

### 11.2 Branch graph and native comparison order

The category0 tests use `ConditionCheck`'s documented operand order B op A (shared note §§ConditionCheck and GetExpressionVariable). Type1 argument0 is `Game::getNeutralBaseCount()`; type1 argument1 is `Game::getBaseCount(0)` (state0). Operator4 therefore tests literal<=count; operator5 tests literal>=count.

```text
0 advance
1: neutralBaseCount >= 6 ?
   true  -> 22 END
   false -> 2 advance
3: group0 bit0 set ?
   true  -> 22 END
   false -> 4
4: state0BaseCount >= 15 ?
   true  -> 6..11 (first presentation branch) -> 21 -> 22 END
   false -> 5 goto12
13: group0 bit1 set ?
    true  -> 22 END
    false -> 14
14: state0BaseCount <= 3 ?
    true  -> 16..20 (second presentation branch) -> 21 -> 22 END
    false -> 15 goto21 -> 22 END
```

Every branch target is greater than its source index; there are no cycles. The complete conditions are therefore:
- If neutral-base count>=6, the event ends without presentation or flag changes.
- Otherwise, if group0 bit0 is already set, the event ends. This prevents the high-count presentation branch from repeating while bit0 remains set.
- If bit0 is clear and state0 base count>=15, branch A runs: tone-in, EventText `(0,105,2,4)`, tone-out, set group0 bit0, clear group0 bit1, then end.
- If the high-count threshold is false, branch B is considered. If group0 bit1 is already set, the event ends. Otherwise, state0 base count<=3 runs tone-in, EventText `(0,107,2,2)`, tone-out, clear group0 bit0, set group0 bit1, then end.
- State0 base counts 4..14 reach the terminal path without a presentation or flag mutation.

The two branch effects exchange group0 bits0/1. This is a confirmed flag transition, not proof of their authored labels or narrative purpose. Group0 EventFlag writes do not take the special group2 SaveData::Skip copy/save tail described in the shared EventFlag note.

### 11.3 Tone and EventText behavior

All four tone commands use RGB `(0,0,0)`, maximum alpha128, duration6 and wait flag1. ToneScript increments the command cursor, enters Script state22, and yields; ToneFunc advances once per eligible EventCtrl update and releases state22 after the sixth call. Direction1 fades the black overlay in to alpha128; direction0 fades it out and disables the tone at completion. These are native update calls, not seconds or proven rendered frames.

The two message commands use exact `addEventText(field0,field1,field2,field3)` tuples `(0,105,2,4)` and `(0,107,2,2)`. Their text/speaker labels remain unresolved. There are no explicit opcode28 waits, no BGM or SoundEffect commands, no map/effect commands, and no direct state result writer.

### 11.4 Paired native handler verification

| Handler | ARMv7 | ARMv6 |
|---|---:|---:|
| ifScript | `0x737AC` | `0x74FF4` |
| gotoScript | `0x6E138` | `0x6F934` |
| toneScript | `0x6D990` | `0x6F18C` |
| messageScript | `0x6F6E0` | `0x70F0C` |
| flagScript | `0x701FC` | `0x71A34` |
| ScriptFuncEnd | `0x70D00` | `0x7252C` |
| ConditionCheck | `0x73408` | `0x74C50` |
| GetExpressionVariable | `0x70240` | `0x71A78` |
| EventFlag | `0x700C4` | `0x718FC` |

The paired slices consume the same command operand offsets, branch targets and flag arguments. The generic handler layouts and B-op-A comparison order are documented in `docs/MAP_EVENT_NOTES.md`; event5's exact marker+payload strings and hash above were checked against the original `map.dat` bytes.

**Confirmed:** all23 commands are decoded; the active graph has one neutral-base short-circuit and two state0 base-count presentation branches. The high phase threshold is>=15 and sets group0 bit0/clears bit1; the low phase threshold is<=3 and clears bit0/sets bit1. The middle range4..14 and all failed guards terminate without mutation. No cycles or explicit waits/BGM/SE/effect commands are present.

**Open:** live neutral/state0 base counts; runtime values of group0 bits0/1; actual SetBaseUser owner-change occurrences; whether either presentation branch is reached; localized EventText text and authored meaning of the alternating markers.
