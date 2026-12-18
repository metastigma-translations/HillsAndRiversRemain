# map.dat section 2 — next Story resource structural checkpoint

Date: 2026-12-18

## Source identity and reproducibility

Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.

Original `map.dat`: 105,397 bytes, SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`; version1, 13 sections, header size `0x3C`.

Section2 bounds: file offsets `[0x1699,0x2E75)`, size `0x17DC` (6,108 bytes). Section SHA-256: `9627b42d2d2068a5d66d20740c9337a9280bfb76c10def6c48729a10398bc377`.

Current-main parser blobs used on the original resource:
- `tools/inspect_map_pack.py`: `82ce90cce04eb35cfb128000328bb63e82e8e2ab`;
- `tools/inspect_map_event_directory.py`: `a29f53fa87f25f2bf35d07005b896cfa1d3a1b8d`;
- `tools/inspect_map_events.py`: `5250bd9f204d6d9f8fe1a731ae035ca73f4e59ab`.

## Confirmed section directory path

- Extent bytes at section offsets `0x597/0x598` are `15,15`; the post-span control location is `0x91F`.
- Control byte at `0x91F` is `0x03`: low two bits select mode3; unsigned prefix count is3.
- This is the terminating native mode3/control3 form: one three-entry prefix group advances the native counter to its terminating value3. It is not the mode3/control7-or11 counter-stall case.
- Prefix payload begins at `0x920`. The three prefix records advance by length+1:

| Entry | Group | Section offset | Length | Next offset |
|---:|---:|---:|---:|---:|
| 0 | 0 | `0x0920` | 0 | `0x0921` |
| 1 | 0 | `0x0921` | 6 | `0x0928` |
| 2 | 0 | `0x0928` | 12 | `0x0935` |

- The signed-BE16 cursor table begins at section offset `0x0C95`; its first value is `+290`, producing initial cursor `0x0DB9`.
- All 256 chained signed-BE16 reads finish at section offset `0x14A3`, which is the event-count byte offset. Event count:6.
- All six fixed descriptors and nested command vectors consume through exclusive section end `0x17DC`; trailing bytes:0.

## Confirmed event directory

Descriptor offsets are section-relative; file offsets add section base `0x1699`. Native command hashes cover concatenated marker+payload strings, with the signed-length wire byte excluded.

| Event | Type | Descriptor section offset | Descriptor file offset | Nested commands | Raw descriptor +18..+20 | Native command-string SHA-256 |
|---:|---:|---:|---:|---:|---|---|
| 0 | 0 | `0x14A4` | `0x2B3D` | 6 | `00 00 00` | `dc0f28c432efde337d735234160234c48fa6e58af992b10b1d57695737eaec5e` |
| 1 | 1 | `0x14ED` | `0x2B86` | 37 | `00 00 00` | `25f5560573fb007452c623fbec2c4515b2841f94f3dbb59fee66cfae8e29db4d` |
| 2 | 4 | `0x15D6` | `0x2C6F` | 20 | `03 01 03` | `cc721cd6f788de7e071fe255f6a9a088068f66bf833c46ff9607deeb6611852e` |
| 3 | 4 | `0x1659` | `0x2CF2` | 20 | `04 02 00` | `ac5664d5a8364b0e9e9ab9ee6aa61c37934a888574965162f43075eb6c1a5ba9` |
| 4 | 4 | `0x16E9` | `0x2D82` | 4 | `04 00 00` | `11f1d47b145ba9455e99ccdce4a3d0050f89a31e08dd9ba77aabf803d493a3a1` |
| 5 | 4 | `0x171D` | `0x2DB6` | 23 | `05 04 00` | `e5c307b2f6ae22daabf2c449f51b9e1299dcd61c81d8c010facf35409eb6f847` |

Numeric event-type inventory: type0 event0; type1 event1; type4 events2–5. The raw +18..+20 values are retained as search leads only; no native caller or selector semantics are inferred from this structural directory.

## Current evidence boundary

**Confirmed structural facts**
- Original archive/map.dat identities, 13-section pack header, section2 bounds/size/hash, 15×15 extents.
- Native mode3/control3 terminating prefix path with three exact entries, full 256-read cursor chain, event-count offset/value, six descriptor offsets/types/counts/raw +18..+20 values and command hashes.
- All nested command vectors parse to section end exactly with no trailing bytes.

**Confirmed native selection and queue paths**
- Fresh Story start selects map.dat section index0. A non-final Result transition increments Game+0xA7E0 to1, calls GameStart(false), then LoadMapData(true) resolves map.dat zero-based section1 (this section). Paired ARMv6/ARMv7 provenance is in §4.
- Both section2 type0 event0 and type1 event1 have descriptor +6=0. EventDataInit immediately reserves event0 and stores event1 in Script+0x118; stage1's process/YAS completion releases event1 via RunStartScript after the EventCtrl pass that preceded the call. Paired ARMv6/ARMv7 path is in §5.

**Confirmed type4 callers**
- Event2: selector3, SetBattle unequal-owner pair; descriptor +19/+20 independently match the third/fourth caller values (or native wildcard sentinel5), and the owner pair must not already be battled. Actual caller arguments are `(armyOwner+1, baseOwner+1)`; current candidate requires values1 and3 in either order.
- Event3: selector4, SetGameEnd state2, actual arguments `(4,4,2,0)` after state2 bit/completion/GetSoldier gates.
- Event4: selector4, SetGameEnd state0, actual arguments `(4,4,0,0)` after state0 gates.
- Event5: selector5, SetBaseUser owner-change call `(4,5,newOwner,0)` after coordinate/range checks, valid BASE_DATA sentinel and actual old/new owner inequality.
- All four routes and negative gates are detailed in §6 with paired ARMv6/ARMv7 addresses. No descriptor-index inference is used.

**Still Open**
- Command-level bodies for type1 event1 and type4 events2–5; runtime values for Story state/owner/battle flags and authored/player-facing meaning.

## 7. Event0 — six-command type0 startup body

Event0 is the immediate type0 startup event. §5 establishes that `EventDataInit` calls `ReserveScript(0)` while loading section2; the deferred type1 event1 remains in `Script+0x118` until stage1's YAS-completion `RunStartScript` call. Event0 therefore occupies the earlier Script position.

### 7.1 Exact native command strings

The original `map.dat` section2 nested parser gives event0 a 6-command stream whose concatenated marker+payload SHA-256 is `dc0f28c432efde337d735234160234c48fa6e58af992b10b1d57695737eaec5e`, matching the structural directory in §3.

| Index | Native string hex | Decode |
|---:|---|---|
| 0 | `25 01 00 02 00 04 02` | Opcode37 `ifScript`, category1, true destination2; tests EventFlag group2 bit4 for clear. |
| 1 | `23 01 00 05` | Opcode35 `skipGotoScript`: permission1, stores absolute skip destination5. Reached only if group2 bit4 was already set. |
| 2 | `1F 02` | Opcode31 `bgmPlayScript`: request `Manager::playBgm(2)`. |
| 3 | `02 00 00 C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00` | Opcode2 `sentenceScript`; the handler ignores the complete 19-byte payload. |
| 4 | `1C 0F` | Opcode28 `waitScript(15)` would mean 30 wait-update passes if dispatched; it is unreachable through ordinary sequential dispatch. |
| 5 | `2A` | Opcode42 `ScriptFuncEnd`. |

### 7.2 Condition, optional skip and exact cursor path

Command0's condition payload is `00 04 02`: signed BE16 bit index4, group selector2, high/expected-state bit clear. Category1 invokes `EventFlag(group2, bit4, flopCheck=3)` and compares the returned bit state with zero. Thus command0 is true exactly when group2 bit4 is clear.

Both ARMv7 and ARMv6 `ifScript` handlers store target−1 only for a true condition; the shared ScriptFunc cursor advance then lands on the encoded target. When bit4 is clear, command0 goes directly to command2 and bypasses command1. When bit4 is set, execution falls through to command1, where `skipGotoScript` stores destination5 in Script+0x11C. This only configures skip availability; the actual `Script::skip()` action is a separate input path and is not observed here.

After that optional branch, commands2 and3 are synchronous. `sentenceScript` (ARMv7 `0x6F5FC`, ARMv6 `0x70E20`) increments Script+0x10C on entry and returns0 without reading the supplied string. The common ScriptFunc postamble increments the same cursor once more (ARMv7 `0x73B94–0x73BC0`, ARMv6 `0x753D8–0x75404`). Starting from command3, the double increment moves directly to command5; command4's waitScript(15) is therefore skipped.

For this Story section, Game+0xA7E4 is selector0 and Game+0xA7E0 is stage index1. `sentenceScript` checks the Story ending only when the stage index equals9. Since this is section/stage index1, it does not call `isOwnOnlyAlive()` or `toEndingProcess()`; it only performs the cursor increment and returns0.

### 7.3 Resulting event0 behavior

- If group2 bit4 is clear, command1 is bypassed; BGM2 is requested, then sentenceScript double-advances over command4 and command5 ends the event.
- If group2 bit4 is set, command1 configures skip destination5; absent a separate actual skip action, BGM2 and sentenceScript still run, command4 is still bypassed, and command5 ends the event.
- Event0 does not mutate group2 bit4. The flag's authored/player-facing meaning remains Open.
- All dispatched handlers on the ordinary path return synchronously; the wait at command4 is not executed. ScriptFunc can therefore consume the commands through ScriptFuncEnd in the same EventCtrl call. Event1 remains pending until the later RunStartScript stage/YAS route.
- The `Manager::playBgm(2)` request is confirmed at command-dispatch level; actual audio playback is subject to Manager's current-track/resource guards and has not been observed live.

Paired handler entries: ifScript ARMv7/ARMv6 `0x737AC/0x74FF4`; skipGotoScript `0x6E198/0x6F994`; bgmPlayScript `0x6E404/0x6FBFC`; sentenceScript `0x6F5FC/0x70E20`; ScriptFuncEnd `0x70D00/0x7252C`; EventFlag `0x700C4/0x718FC`.

**Confirmed:** all six native strings are accounted for. Event0 is an immediate type0 reservation. It checks group2 bit4, optionally configures skip destination5, requests BGM2, then the sentenceScript double cursor advance skips the encoded wait15 and synchronously ends the event.

**Open:** entry value and meaning of group2 bit4; whether an independent skip input ever occurs; actual audio playback; event1's 37-command deferred body; the four type4 command bodies and runtime predicates.

## 4. Story stage1 selection — Result progression and section-index provenance

Section2 is the second one-based indexed section. The ordinary fresh Story selector0 transition from stage index0 to stage index1 is proven in paired ARMv6/ARMv7 `Result` / `Game::updateResult()` control flow; this is the runtime path that selects section2, not a guess based on section numbering.

### 4.1 Non-final Story Result path increments the live cursor

GameScene's normal dispatch calls EventCtrl and `Script::isRun()` before dispatching process18 `updateResult()`. Therefore the Result completion branch can only run when the current Script queue has drained.

`Result::show()` clears the embedded completion byte; `Result::toNextStage()` sets the fade-out state; `Result::updateFadeOut()` advances its progress until it sets Result+0xC89. Game+0x3165 aliases this byte. `Game::updateResult()` observes it after `Result::update()` and proceeds only when completion is signaled.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Game::updateResult()` entry | `0x386A4` | `0x39854` |
| Read Result completion alias Game+0x3165 | `0x386C0` | `0x39870` |
| Compare live Story stage Game+0xA7E0 with final index9 | `0x386E8–0x386F4` | `0x39898–0x398A4` |
| Increment Game+0xA7E0 and clear Game+0xA84C | `0x38744–0x38750` | `0x398F0–0x39900` |
| Call `GameStart(false)` | `0x38758` | `0x39908` |
| `GameStart(false)` calls `LoadMapData(true)` | `0x37F34` | `0x39088` |
| `Game::LoadMapData()` entry / MapData loader call | `0x37A7C` / `0x37BDC` | `0x38B90` / `0x38D2C` |

For current stage index0, the non-final check succeeds. The live cursor is incremented from0 to1 before `GameStart(false)`. GameStart calls `initState()` then `LoadMapData(true)`; Game::LoadMapData copies Game+0xA7E0 (=1) into temporary MapData+0x04, while MapData+0x00 remains resource selector0. `MapData::readPackData(0)` selects `map.dat`; `ReadBuffPackData` receives zero-based section index1. This is precisely section2's file range `[0x1699,0x2E75)`.

After GameStart returns, updateResult calls GameSceneInit, sets process0 and shows IntroductionText for the incremented stage. The current GameScene invocation already ran EventCtrl at entry; new EventDataInit reservations are not executed inline during GameStart.

At final Story index9, the separate branch sets process21/Congraturation and does not increment or load a further section. Therefore section2 is stage index1 / second one-based section; no later section index is inferred from this statement.

## 5. Section2 type0/type1 startup reservation and deferred release

### 5.1 Descriptor appearance fields

The original descriptor bytes confirm:

| Event | Type | Descriptor section offset | +6 appearance | +7 condition type |
|---:|---:|---:|---:|---:|
| 0 | 0 | `0x14A4` | `0` | `0` |
| 1 | 1 | `0x14ED` | `0` | `0` |

`Script::IsEventAppear()` reads descriptor +6 first. When it is zero, it returns success immediately without evaluating the condition byte +7 or entering `ConditionCheck`. Thus both startup candidates pass appearance in this section; no live flag or condition value is needed for this particular admission result.

### 5.2 EventDataInit order

`Script::LoadMapEvent()` V7 `0x74010` / V6 `0x75854` first calls ScriptStackClear, ScriptInit, then iterates descriptors and calls `EventDataInit(index)` (V7 call `0x74324`; V6 `0x75B68`).

- Event0 is type0: because +6=0, EventDataInit calls `ReserveScript(0)` immediately while loading section2.
- Event1 is type1: because +6=0, EventDataInit stores index1 in the single deferred slot Script+0x118 (V7 store `0x73F44`; V6 `0x75788`). It is not reserved in the descriptor loop.

Therefore event0 has priority in the Script queue; event1 is separate in +0x118 until a later RunStartScript call. Descriptor order and queue behavior agree here, but the result is proven from the native type dispatch/ReserveScript callsites rather than assumed from event indices.

### 5.3 The stage1 process path releases event1 after YAS

After the new map load, `updateResult()` calls GameSceneInit, sets process0 and shows the stage1 IntroductionText. The next eligible GameScene update reaches EventCtrl before process0 update. Event0, already reserved by EventDataInit, receives the first Script opportunity; when it is active, `Script::isRun()` prevents normal process0 Introduction updates until its event script completes.

The remaining Story selector0 process route matches the paired sequence already established for section1:

1. process0 IntroductionText completes and selects process2 FadeIn;
2. selector0 FadeIn initializes MapView and selects process4;
3. selector0 updateMapView selects process3 and opens the stage-specific YAS;
4. when stage YAS completes, `updateStageAnimation()` sets process1 and calls `Script::RunStartScript()` because selector0 is not5: ARMv7 `0x17178`, ARMv6 `0x17D20`;
5. RunStartScript reads Script+0x118, calls `ReserveScript(1)`, clears +0x118 to -1, and returns; it does not dispatch the 37 nested commands inline.

Because that RunStartScript call occurs after the current GameScene invocation's EventCtrl/isRun sequence, event1 first becomes eligible for ordinary ScriptFunc dispatch on the following eligible GameScene update. If an active/queued Script event still exists, ReserveScript preserves that entry and places event1 behind it; the ordinary process path only reaches the YAS completion caller once the Script gate allows process dispatch.

**Confirmed:** section2 is selected by the non-final Story Result transition stage0→stage1; event0/type0 immediately reserves index0 during EventDataInit; event1/type1 with +6=0 is stored in Script+0x118; stage1's normal YAS completion calls RunStartScript and submits event1 after event0. Paired ARMv6/ARMv7 callsites and the generic EventDataInit/RunStartScript implementations establish this ordering.

**Open:** live Result fade values, actual player progression through stage0, event0/event1 runtime side effects and wait cadence, runtime owner/count/flag state for section2's later type4 events. This is static provenance/queue tracing, not a live playthrough.

## 6. Native type-4 caller routes — events2–5

Every event in this section has descriptor +6=0, including all four type4 records, so IsEventAppear succeeds immediately. The following caller/selector matches are proven from paired ARMv6/ARMv7 callsites and the native CheckExtraEvent readers; they are not assigned from descriptor event index alone.

### 6.1 Event2 — selector3, SetBattle unequal-owner pair

Event2 is descriptor section offset `0x15D6` / file offset `0x2C6F`, raw +18..+20=`03 01 03`. It uses `CheckExtraEvent` selector3 at ARMv7 `0x6F918` / ARMv6 `0x71148`.

Selector3 first calls `Game::isBattled(thirdArgument,fourthArgument)` and rejects if that pair is already battled. It then checks descriptor +19 and +20 independently: each must match either the third or fourth argument, unless the descriptor byte is sentinel5. Therefore this record requires the caller pair to contain values1 and3, in either order, and `isBattled(third,fourth)==false`.

`Scene::Game::SetBattle(BASE_DATA&, int)` makes the selector3 call only when the selected BASE_DATA owner (`+0x04`) differs from the selected ARMY_DATA owner (`+0x00`). It passes `EventCheck(4,3,armyOwner+1,baseOwner+1)`:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| SetBattle entry | `0x2B240` | `0x2C168` |
| Load selected ARMY_DATA owner | `0x2B254–0x2B268` | `0x2C17C–0x2C190` |
| Compare army owner with BASE_DATA owner | `0x2B26C–0x2B27C` | `0x2C194–0x2C1A4` |
| EventCheck selector3 call | `0x2B28C–0x2B2AC` | `0x2C1B4–0x2C1D4` |

For this section2 candidate, the ordered `owner+1` values must be `(1,3)` or `(3,1)`. EventCheck's normal first-match scan and outer `hasWinner()` gate still apply. The actual owner values and battle state are Open.

### 6.2 Event3 — selector4, SetGameEnd state2

Event3 is section offset `0x1659` / file offset `0x2CF2`, raw +18..+20=`04 02 00`. It matches selector4, whose reader is ARMv7 `0x6F978` / ARMv6 `0x711A8`: signed descriptor +19 is compared against the third EventCheck argument; +20 is not read.

`Scene::Game::SetGameEnd()` state2 branch requires A7EC bit2 set, state2 completion/ruin flag clear, and `GetSoldier(2)==0`. It stores the completion flag before the check, then calls `EventCheck(4,4,2,0)`. The fourth argument is the actual GetSoldier result (zero under this branch's guard), not a repeated state index.

| State2 guard/action | ARMv7 | ARMv6 |
|---|---:|---:|
| Test A7EC bit2 | `0x15DC0–0x15DC8` | `0x168D4–0x168DC` |
| Read state2 completion flag | `0x15DD4–0x15DE8` | `0x168E8–0x16900` |
| Call GetSoldier(2) | `0x15DF0–0x15DF8` | `0x16904–0x1690C` |
| Set completion flag true | `0x15E00–0x15E1C` | `0x16914–0x16930` |
| `EventCheck(4,4,2,0)` | `0x15E28` | `0x1693C` |

Event3's descriptor +19=2 matches the third argument2. The outer EventCheck no-winner and first-match conditions still apply.

### 6.3 Event4 — selector4, SetGameEnd state0

Event4 is section offset `0x16E9` / file offset `0x2D82`, raw +18..+20=`04 00 00`. It also uses selector4 and matches the state0 `EventCheck(4,4,0,0)` call. The state0 caller gates and exact paired PCs are already independently documented by the native SetGameEnd trace: ARMv7 call `0x15D1C`, ARMv6 `0x16830`; A7EC bit0 must be set, state0 completion flag clear, and `GetSoldier(0)==0`. The completion flag is written before EventCheck. Descriptor +19=0 matches the third argument; +20 is ignored.

### 6.4 Event5 — selector5, SetBaseUser owner change

Event5 is section offset `0x171D` / file offset `0x2DB6`, raw +18..+20=`05 04 00`. It matches `CheckExtraEvent` selector5 at ARMv7 `0x6F984` / ARMv6 `0x711B4`: signed descriptor +19=4 is the selector's wildcard; +20 is ignored.

`Scene::Game::SetBaseUser(int x,int y,int newOwner)` calls `EventCheck(4,5,newOwner,0)` only after the coordinate/owner bounds pass, the selected BASE_DATA row's leading sentinel is not -1, and its existing owner differs from `newOwner`:

| Guard/action | ARMv7 | ARMv6 |
|---|---:|---:|
| SetBaseUser entry | `0x2CE2C` | `0x2DDA4` |
| newOwner / coordinate range checks | `0x2CE3C–0x2CE9C` | `0x2DDB4–0x2DE14` |
| selected BASE_DATA row / leading sentinel | `0x2CEC4–0x2CF08` | `0x2DE3C–0x2DE80` |
| compare old owner with newOwner | `0x2CF0C–0x2CF14` | `0x2DE84–0x2DE8C` |
| `EventCheck(4,5,newOwner,0)` | `0x2CF20–0x2CF38` | `0x2DE98–0x2DEB0` |

Thus event5 is only eligible on a valid BASE_DATA record whose owner actually changes. Its +19=4 passes the selector5 wildcard; the event's appearance +6=0 succeeds; the outer no-winner/first-match gates still apply.

**Confirmed:** all four section2 type4 records have paired native route matches: event2 selector3 SetBattle owner pair `{1,3}` and not-battled predicate; event3 selector4 SetGameEnd state2 `EventCheck(4,4,2,0)`; event4 selector4 state0 `EventCheck(4,4,0,0)`; event5 selector5 guarded SetBaseUser `EventCheck(4,5,newOwner,0)`. All section2 descriptor +6 bytes are zero.

**Open:** live state2/state0 A7EC/completion/GetSoldier values; SetBattle owner pair and isBattled state; SetBaseUser owner-change values; whether an earlier matching descriptor is returned first in each EventCheck scan; all command bodies and authored meaning.

## 8. Event1 — 37-command deferred type1 Story stage1 body

Section5 proves the scheduling path: EventDataInit stores event1 in Script+0x118; stage1's YAS-completion RunStartScript submits it behind the already-reserved event0. This section decodes its nested command stream after that route proof.

### 8.1 Exact native command strings and decoded effects

Event1's concatenated marker+payload SHA-256 is `25f5560573fb007452c623fbec2c4515b2841f94f3dbb59fee66cfae8e29db4d`, matching §3. The 37 native strings are:

| Index | Native string hex | Decode / operands |
|---:|---|---|
| 0 | `25 01 00 03 00 04 02` | Opcode37 `ifScript`, category1, true destination3; tests EventFlag group2 bit4 for clear. |
| 1 | `23 01 00 24` | Opcode35 `skipGotoScript`: permission1; stores absolute skip destination36. Reached when bit4 is already set. |
| 2 | `29` | Opcode41: increments Script+0x10C and returns from this ScriptFunc call. |
| 3 | `1C 14` | Opcode28 `waitScript(20)`: 40 wait-update passes. |
| 4 | `12 00 0B 02 02 00 00 00 00 00 01 00` | Opcode18 `effectScript`: selector11, mode2, signed STATE_DATA index0, wait flag1. Starts the state0 head-base YAS effect and waits for completion. |
| 5 | `13 00` | Opcode19: no dedicated handler; shared synchronous command advance. |
| 6 | `1C 0A` | waitScript(10): 20 wait-update passes. |
| 7 | `00 01 A9 00 00 01 01` | Opcode0 `messageScript` → `addEventText(0,1,1,0)`. |
| 8 | `1C 05` | waitScript(5): 10 wait-update passes. |
| 9 | `00 02 1F 01 14 01 02` | messageScript → `addEventText(1,2,2,20)`. |
| 10 | `1C 05` | waitScript(5): 10 wait-update passes. |
| 11 | `00 03 A9 00 00 01 01` | messageScript → `addEventText(0,3,1,0)`. |
| 12 | `1C 05` | waitScript(5): 10 wait-update passes. |
| 13 | `00 04 1F 01 14 01 02` | messageScript → `addEventText(1,4,2,20)`. |
| 14 | `1C 05` | waitScript(5): 10 wait-update passes. |
| 15 | `00 14 A9 00 00 01 01` | messageScript → `addEventText(0,20,1,0)`. |
| 16 | `1C 05` | waitScript(5): 10 wait-update passes. |
| 17 | `00 15 1F 01 14 01 02` | messageScript → `addEventText(1,21,2,20)`. |
| 18 | `1C 05` | waitScript(5): 10 wait-update passes. |
| 19 | `00 05 A9 00 00 01 01` | messageScript → `addEventText(0,5,1,0)`. |
| 20 | `1C 05` | waitScript(5): 10 wait-update passes. |
| 21 | `00 06 1F 01 14 01 02` | messageScript → `addEventText(1,6,2,20)`. |
| 22 | `1C 05` | waitScript(5): 10 wait-update passes. |
| 23 | `00 07 A9 00 01 01 01` | messageScript → `addEventText(0,7,1,1)`. |
| 24 | `1C 0F` | waitScript(15): 30 wait-update passes. |
| 25 | `18 FF 02 03 08 00 01` | Opcode24 `mapScrollScript`: selector−1 means explicit matrix coordinates `(X=2,Y=3)`; trailing bytes `08 00 01` are not consumed by the confirmed handler. |
| 26 | `1C 0A` | waitScript(10): 20 wait-update passes after map-scroll state24 releases. |
| 27 | `29` | Opcode41: advances the command index and returns from this ScriptFunc call. |
| 28 | `12 00 13 00 00 02 03 00 00 00 01 00` | Opcode18 `effectScript`: selector19, mode0, explicit matrix coordinates `(2,3)`, wait flag1. Starts generic base-cursor effect subtype2 and waits in state18. |
| 29 | `13 00` | Opcode19: no dedicated handler; shared synchronous command advance. |
| 30 | `1C 0A` | waitScript(10): 20 wait-update passes after the cursor effect completes. |
| 31 | `00 08 A9 02 00 01 00` | messageScript → `addEventText(2,8,0,0)`. |
| 32 | `1C 0A` | waitScript(10): 20 wait-update passes. |
| 33 | `18 00 07 0A 08 00 01` | mapScrollScript: selector0 targets `STATE_DATA[0]`'s current head-base. Trailing bytes `08 00 01` are not consumed by the confirmed handler. |
| 34 | `1E 00 01 00 14` | Opcode30 `bgmFadeScript`: gate byte+1 is0, so no Manager::playBgm call; this invocation is a no-op. |
| 35 | `04 02 00 04 01` | Opcode4 `flagScript`: EventFlag group2 bit4, operation1 (set). Group2 writes take the SaveData::Skip copy/save tail. |
| 36 | `2A` | Opcode42 `ScriptFuncEnd`. |

### 8.2 Entry condition, skip and persistent one-time bit

Command0 condition bytes are `00 04 02`: signed BE16 bit index4, group selector2, high/expected-state bit clear. Category1 invokes `EventFlag(group2,bit4,flopCheck=3)` and compares the returned state with0. It is true exactly when group2 bit4 is clear.

- If bit4 is clear, ifScript branches directly to command3, skipping both the optional skip configuration at command1 and the explicit one-update return at command2.
- If bit4 is set, command1 configures skip destination36; command2 then performs its explicit cursor increment/return before the next ScriptFunc dispatch. Configuring the skip target is not itself a jump: the separate Script::skip() input path must consume it. No actual player skip is observed here.
- On normal completion, command35 sets group2 bit4 with EventFlag operation1. The native group2 mutation tail copies the group2 flag words into SaveData::Skip and calls save(). Thus the bit is set/persisted when the event reaches command35.
- If the configured skip is actually invoked, the current cursor jumps to command36 and bypasses commands3–35; bit4 was already set on that entry path. No inference is made about who/what invokes skip.

Event0 and event1 consult the same group2 bit4. Event0 does not change it; event1 sets and saves it on ordinary completion. This proves their shared gate/one-time state relation, not the authored meaning of the bit.

### 8.3 Effects and map-view movement

Command4 is effect selector11, mode2, STATE_DATA index0. The mode2 handler reads STATE_DATA[0].headBase, resolves the selected BASE_DATA row's hit-test origin, positions the Script-owned YAS animation and starts playback. Wait flag+10=1 enters Script state18; EventCtrl's EffectFunc updates that animation until `isPlayEnd()` releases state18. This is an animation-completion wait, not opcode28's fixed update counter.

Command25 scrolls to the BASE_DATA matrix row whose coordinates match `(2,3)` (mapScroll selector−1). The command enters state24; MapScrollFunc advances toward its converted world/view destination by the native per-update step until the target is reached. The subsequent waitScript(10) begins only after the scroll state releases.

Command28 is effect selector19, mode0, coordinates `(2,3)`, wait flag1. Selector19 is in the generic 18..23 effect branch: it appends the resolved local position to Script's cursor-marker vector, lazily loads `base_flash.png`, selects subtype `19−17=2`, and enters Script state18. The selector maps to zero-based atlas tile index1 (column1,row0 in the 4×4 atlas). EffectFunc performs the cursor update/toggle and releases the state after its counter exceeds60; these are update-call counts, not seconds or proven rendered frames. The reduced archive lacks the texture asset, so its visual/game-facing name is not assigned.

Command33 scrolls to the current head-base selected by STATE_DATA[0] (mapScroll selector0). It again waits in asynchronous state24 until MapScrollFunc reaches the target. No fixed wait count is encoded in either map-scroll command.

### 8.4 Numeric messages, waits and audio gate

There are ten opcode0 EventText submissions; exact tuples in native argument order `(cmd[+3],cmd[+1],signed(cmd[+6]),cmd[+4])` are:

`(0,1,1,0)`, `(1,2,2,20)`, `(0,3,1,0)`, `(1,4,2,20)`, `(0,20,1,0)`, `(1,21,2,20)`, `(0,5,1,0)`, `(1,6,2,20)`, `(0,7,1,1)`, `(2,8,0,0)`.

There are fourteen opcode28 waits, whose encoded arguments sum to115 and therefore total230 Script wait-update passes after the native ×2 multiplier. The two YAS/cursor-effect waits (state18) and two map-scroll transitions (state24) are separate asynchronous operations and are not included in that230 count.

Command34's bgmFadeScript has gate byte0, so it performs no BGM transition. The event body contains no dedicated BGM track-play or SoundEffect request. Do not invent a soundtrack transition from the presence of the no-op record.

### 8.5 Paired native handler verification

| Handler | ARMv7 | ARMv6 |
|---|---:|---:|
| ifScript | `0x737AC` | `0x74FF4` |
| skipGotoScript | `0x6E198` | `0x6F994` |
| waitScript | `0x6DA08` | `0x6F204` |
| effectScript | `0x72E64` | `0x74610` |
| messageScript | `0x6F6E0` | `0x70F0C` |
| mapScrollScript | `0x71C08` | `0x73380` |
| bgmFadeScript | `0x6E428` | `0x6FC20` |
| flagScript | `0x701FC` | `0x71A34` |
| ScriptFuncEnd | `0x70D00` | `0x7252C` |

**Confirmed:** all37 native command strings are accounted for; event1 has ten numeric EventText submissions, fourteen waitScript commands (230 wait-update passes), one STATE_DATA[0] head-base YAS effect wait, one coordinate `(2,3)` base-cursor effect wait, two map-scroll transitions, one no-op BGM-fade record, and one persistent group2 bit4 set. All branches/cursor paths are forward; bit-clear bypasses skip setup, bit-set configures skip36.

**Open:** runtime value of group2 bit4 on stage1 entry; whether a skip action occurs; actual BASE_DATA row matching coordinate `(2,3)` and STATE_DATA[0] head-base index at runtime; actual resource rendering and localized EventText content; authored story meaning.

## 9. Event2 — 20-command selector3 / SetBattle unequal-owner body

Event2 is the type4 descriptor at section offset `0x15D6`, raw +18..+20=`03 01 03`, with 20 nested commands and stream SHA-256 `cc721cd6f788de7e071fe255f6a9a088068f66bf833c46ff9607deeb6611852e`. Section6 proves its caller: `SetBattle(BASE_DATA&,int)` issues `EventCheck(4,3,armyOwner+1,baseOwner+1)` after the owner values differ; selector3 checks the pair is not already battled and each descriptor byte +19/+20 independently matches either caller value or wildcard5. For this descriptor the pair must be1 and3 in either order.

### 9.1 Exact native command strings

| Index | Native string hex | Decode / operands |
|---:|---|---|
| 0 | `25 01 00 02 00 05 02` | Opcode37 `ifScript`, category1, true destination2; tests EventFlag group2 bit5 for clear. |
| 1 | `23 01 00 13` | Opcode35 `skipGotoScript`: permission1; stores absolute skip destination19. Reached only if group2 bit5 is already set. |
| 2 | `1C 07` | Opcode28 `waitScript(7)`: 14 Script wait-update passes. |
| 3 | `16 01 08 00 00 00 80 01` | Opcode22 tone-in: direction1, duration8 ToneFunc update calls, RGB `(0,0,0)`, maximum alpha128, wait flag1. |
| 4 | `1C 0A` | waitScript(10): 20 wait-update passes. ToneFunc runs independently during this wait and completes the eight-call fade-in before the 20-pass wait expires. |
| 5 | `20 20` | Opcode32 `sePlayScript`, command selector32 maps to Manager::playSe index19; non-looping request. |
| 6 | `1C 1E` | waitScript(30): 60 wait-update passes. |
| 7 | `20 0A` | Opcode32 selector10 maps to Manager::playSe index8; non-looping request. |
| 8 | `15 FF FF FF 01 80` | Opcode21 `flashScript`: input RGB `(255,255,255)` is halved to `(127,127,127)`; duration1×4=4 EventCtrl countdown passes; alpha128. |
| 9 | `1C 0A` | waitScript(10): 20 wait-update passes. Flash countdown continues during this wait and completes after four EventCtrl passes. |
| 10 | `20 1C` | Opcode32 selector28 maps to Manager::playSe index20; non-looping request. |
| 11 | `15 FF FF FF 01 80` | Second opcode21 flash with the same RGB `(127,127,127)`, alpha128, duration4 EventCtrl passes. |
| 12 | `1C 0F` | waitScript(15): 30 wait-update passes. Flash countdown continues independently and completes during this wait. |
| 13 | `00 09 1F 01 14 01 02` | Opcode0 `messageScript` → `addEventText(1,9,2,20)`. |
| 14 | `1C 05` | waitScript(5): 10 wait-update passes. |
| 15 | `00 0A A9 00 00 01 01` | messageScript → `addEventText(0,10,1,0)`. |
| 16 | `1C 0A` | waitScript(10): 20 wait-update passes. |
| 17 | `16 00 08 00 00 00 80 01` | Opcode22 tone-out: direction0, duration8 ToneFunc update calls, RGB `(0,0,0)`, maximum alpha128, wait flag1. |
| 18 | `04 02 00 05 01` | Opcode4 `flagScript`: EventFlag group2 bit5, operation1 (set). Group2 writes take the SaveData::Skip copy/save tail. |
| 19 | `2A` | Opcode42 `ScriptFuncEnd`. |

### 9.2 Entry condition, skip and persistent marker

Command0 condition bytes are `00 05 02`: signed BE16 bit index5, group selector2, expected state clear. Category1 invokes `EventFlag(group2,bit5,flopCheck=3)` and compares the returned state with0. It is true exactly when group2 bit5 is clear.

- If bit5 is clear, ifScript branches directly to command2 and bypasses the optional skip configuration at command1.
- If bit5 is set, command1 configures skip destination19. This does not jump immediately: `Script::skip()` is a separate input path, and no actual skip action has been observed. In the ordinary path, command2 and the rest of the script still execute.
- On normal completion, command18 sets group2 bit5 with EventFlag operation1. The native group2 mutation tail copies the group2 flag words into SaveData::Skip and calls save(). Thus the event's completion marks bit5 set/persisted.
- If an actual skip action consumes the configured destination19, it jumps directly to ScriptFuncEnd and bypasses command18; bit5 was already set on that entry path.

### 9.3 Tone and flash behavior

Both tone strings use the native toneScript layout: direction at +1, duration at +2, RGB at +3..+5, maximum alpha +6, wait flag +7. The in/out commands therefore fade a full-screen black overlay over eight ToneFunc calls each. Direction1 fades in to max alpha128 and leaves the overlay active; direction0 fades out and disables it at completion. The handler sets state22 and returns1, but state22 is not one of ScriptFunc's unconditional early-return states. ToneFunc advances independently during EventCtrl; the explicit following opcode28 wait holds the script in state28 while the fade completes.

Each flash stores input RGB255/255/255 halved to127/127/127, with alpha128 and countdown4. DrawEventCtrl calls the full-screen `fillRect` only while the countdown is odd. EventCtrl decrements the countdown once per update; the state21 marker clears when the countdown reaches1. The following opcode28 waits (20 or30 passes) outlast the four-pass countdown, so each flash finishes while the script is waiting. These are update-call counters, not milliseconds or proven rendered frames.

### 9.4 Sound, messages and update counts

Opcode32's native 35-entry selector map resolves command selectors32,10,28 to SoundEffect indices19,8,20. Manager::playSe selects the shared effect, applies configured volume, and calls `SoundEffect::play(false)`; these are non-looping requests. Actual audibility/resource labels are not established.

The two EventText tuples are `(1,9,2,20)` and `(0,10,1,0)`. They are the numeric arguments passed to `addEventText` in native order; localized display strings are unresolved.

There are seven opcode28 waits with arguments `7,10,30,10,15,5,10`: encoded sum87, each multiplied by2, for **174 Script wait-update passes**. The two tone fades (eight ToneFunc calls each) and two flashes (four EventCtrl countdown passes each) are independent counters and are not added to the 174.

### 9.5 Paired native handler verification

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

**Confirmed:** all20 native strings are accounted for. The event checks group2 bit5; optionally configures skip19 when already set; performs tone-in, three non-looping SE requests (mapped indices19/8/20), two white four-pass flashes, seven waits totaling174 Script wait-update passes, two numeric EventText submissions, tone-out, sets/saves bit5, then ScriptFuncEnd. Branches are forward-only; the configured skip is a separate input action.

**Open:** runtime entry value of group2 bit5 and actual skip use; SetBattle owner pair and `isBattled` result at event occurrence; actual sound/flash/tone playback; localized EventText content/resource names; authored meaning of the bit and presentation.

## 10. Event3 — 20-command selector4 / SetGameEnd state2 body

Event3 is the type4 descriptor at section offset `0x1659`, raw +18..+20=`04 02 00`, with 20 nested commands and stream SHA-256 `ac5664d5a8364b0e9e9ab9ee6aa61c37934a888574965162f43075eb6c1a5ba9`. Section6 proves its caller: `SetGameEnd` state2 calls `EventCheck(4,4,2,0)` after the state2 Game+0xA7EC bit is set, the state2 completion/ruin boolean is clear, and `GetSoldier(2)==0`; the completion boolean is set before EventCheck. Selector4 compares descriptor signed byte +19 with the third EventCheck argument (2); descriptor +20 is not read.

### 10.1 Exact native command strings

| Index | Native string hex | Decode / operands |
|---:|---|---|
| 0 | `1C 0A` | Opcode28 `waitScript(10)`: 20 Script wait-update passes. |
| 1 | `00 0F 5B 02 14 01 00` | Opcode0 `messageScript` → `addEventText(2,15,1,20)`. |
| 2 | `1E 00 01 00 1E` | Opcode30 `bgmFadeScript`: gate byte+1=0, so no Manager::playBgm call; no-op. |
| 3 | `25 01 00 06 00 06 02` | Opcode37 `ifScript`, category1, true destination6; tests EventFlag group2 bit6 for clear. |
| 4 | `23 01 00 12` | Opcode35 `skipGotoScript`: permission1; stores absolute skip destination18. Reached when group2 bit6 is already set. |
| 5 | `1F 02` | Opcode31 `bgmPlayScript`: request `Manager::playBgm(2)`. |
| 6 | `16 01 08 00 00 00 80 01` | Opcode22 tone-in: direction1, duration8 ToneFunc calls, RGB `(0,0,0)`, maximum alpha128, wait flag1. |
| 7 | `1C 0A` | waitScript(10): 20 wait-update passes; ToneFunc independently completes the eight-call fade-in during this wait. |
| 8 | `00 0B A9 00 00 01 01` | messageScript → `addEventText(0,11,1,0)`. |
| 9 | `1C 05` | waitScript(5): 10 wait-update passes. |
| 10 | `00 0C 1F 01 14 01 02` | messageScript → `addEventText(1,12,2,20)`. |
| 11 | `1C 05` | waitScript(5): 10 wait-update passes. |
| 12 | `00 0D A9 00 00 01 01` | messageScript → `addEventText(0,13,1,0)`. |
| 13 | `1C 05` | waitScript(5): 10 wait-update passes. |
| 14 | `00 0E 1F 01 14 01 02` | messageScript → `addEventText(1,14,2,20)`. |
| 15 | `1E 00 01 00 14` | Opcode30 `bgmFadeScript`: gate byte+1=0, so no Manager::playBgm call; no-op. |
| 16 | `16 00 08 00 00 00 80 01` | Opcode22 tone-out: direction0, duration8 ToneFunc calls, RGB `(0,0,0)`, maximum alpha128, wait flag1. |
| 17 | `04 02 00 06 01` | Opcode4 `flagScript`: EventFlag group2 bit6, operation1 (set). Group2 writes take the SaveData::Skip copy/save tail. |
| 18 | `28 00` | Opcode40 `gameEndScript`, signed numeric result0; stores Game+0xA850=0, calls ScriptStackClear and returns1. |
| 19 | `2A` | Opcode42 ScriptFuncEnd; structurally present but unreachable after command18 returns1 and clears the Script stack. |

### 10.2 Condition, optional skip and persistent marker

Command3 condition bytes are `06 02`: signed BE16 bit index6 and group selector2, with high/expected-state bit clear. Category1 invokes `EventFlag(group2,bit6,flopCheck=3)` and compares the returned state with0. It is true exactly when group2 bit6 is clear.

- If bit6 is clear, ifScript branches directly to command6, bypassing command4's optional skip configuration.
- If bit6 is already set, command3 falls through to command4, which configures skip destination18. This only exposes `Script::isSkipable()`; it does not immediately jump. No actual skip action has been observed.
- On normal completion, command17 sets group2 bit6 with EventFlag operation1. The group2 mutation path copies the updated group2 flag words into SaveData::Skip and calls save().
- If an actual skip action consumes destination18, it jumps to the gameEndScript and bypasses commands5–17. The bit was already set on that entry path. No inference is made about who/what invokes skip.

Event0 and event1 use group2 bit4, while event3 uses bit6; these flags are distinct. Event3's own completion sets/saves bit6. Do not merge the three stage-one startup/caller flags into one generic marker.

### 10.3 Tone, messages, waits and BGM effects

Both tone commands use the native byte layout: direction +1, duration +2, RGB +3..+5, maximum alpha +6, wait flag +7. Command6 fades in a black full-screen overlay over eight ToneFunc calls; command16 requests the reverse fade-out over eight calls. Tone state22 is updated independently by ToneFunc during EventCtrl; it is not opcode28's fixed wait counter.

There are five opcode0 EventText submissions; exact tuples in native order `(cmd[+3],cmd[+1],signed(cmd[+6]),cmd[+4])` are `(2,15,1,20)`, `(0,11,1,0)`, `(1,12,2,20)`, `(0,13,1,0)`, `(1,14,2,20)`. Their localized strings and display names remain unresolved.

There are five opcode28 waits with arguments `10,10,5,5,5`: sum35, multiplied by2, for **70 Script wait-update passes**. Commands2 and15 are no-op BGM-fade records (gate byte0); command5 separately requests BGM track2. Actual playback is subject to Manager's native current-track and availability guards.

### 10.4 Terminal result and branch reachability

All branches are forward-only. The ordinary clear-bit path is `0 → 1 → 2 → 3 → 6 … 18`; the already-set path is `0 → 1 → 2 → 3 → 4 → 5 → 6 … 18`, unless a separate skip action jumps to18. Command18 `gameEndScript(0)` stores Game+0xA850=0, clears the Script stack and returns1; command19 is therefore not dispatched on normal completion.

### 10.5 Paired native handler verification

| Handler | ARMv7 | ARMv6 |
|---|---:|---:|
| ifScript | `0x737AC` | `0x74FF4` |
| skipGotoScript | `0x6E198` | `0x6F994` |
| waitScript | `0x6DA08` | `0x6F204` |
| messageScript | `0x6F6E0` | `0x70F0C` |
| bgmFadeScript | `0x6E428` | `0x6FC20` |
| bgmPlayScript | `0x6E404` | `0x6FBFC` |
| toneScript | `0x6D990` | `0x6F18C` |
| flagScript | `0x701FC` | `0x71A34` |
| gameEndScript | `0x6E7B0` | `0x6FFA8` |
| ScriptFuncEnd | `0x70D00` | `0x7252C` |

**Confirmed:** all20 command strings are accounted for. Event3 checks group2 bit6, optionally configures skip18, requests BGM2, runs tone-in and tone-out around five numeric EventText records and five waits (70 wait-update passes), sets/saves bit6, and ends with numeric result0. Two bgmFadeScript gates are no-ops. The terminal gameEndScript clears the stack, making command19 ScriptFuncEnd unreachable.

**Open:** runtime entry value of group2 bit6 and actual skip use; SetGameEnd state2 caller gate values; actual BGM/tone rendering; localized EventText text and authored meaning of the bit/result.

## 11. Event4 — four-command selector4 / SetGameEnd state0 terminal body

Event4 is the type4 descriptor at section offset `0x16E9`, raw +18..+20=`04 00 00`, with four commands and stream SHA-256 `11f1d47b145ba9455e99ccdce4a3d0050f89a31e08dd9ba77aabf803d493a3a1`. Section6 proves its caller: `SetGameEnd()` state0 calls `EventCheck(4,4,0,0)` only when Game+0xA7EC bit0 is enabled, the state0 completion boolean is false, and `GetSoldier(0)==0`; it sets the completion boolean before EventCheck. Selector4 compares descriptor +19 against third argument0; +20 is unused. Call PCs: ARMv7 `0x15D1C`, ARMv6 `0x16830`.

### 11.1 Exact native command strings

| Index | Native string hex | Decode / operands |
|---:|---|---|
| 0 | `1C 0A` | Opcode28 `waitScript(10)`: 20 Script wait-update passes. |
| 1 | `00 10 5B 02 00 01 00` | Opcode0 `messageScript` → `addEventText(2,16,1,0)`. |
| 2 | `1E 00 01 00 14` | Opcode30 `bgmFadeScript`: gate byte+1=0; returns without calling Manager::playBgm; no-op. |
| 3 | `28 02` | Opcode40 `gameEndScript`: signed result2; stores Game+0xA850=2, calls ScriptStackClear and returns1. |

The native command-stream SHA-256 is recorded in §3 and matches the original `map.dat` parser result.

### 11.2 Terminal behavior and result boundary

Opcode40 `gameEndScript` is paired across both executable slices: ARMv7 entry `0x6E7B0`, ARMv6 entry `0x6FFA8`. It reads signed command byte +1, writes that value to Game+0xA850, calls ScriptStackClear (ARMv7 `0x6E68C`; the corresponding ARMv6 routine is in the paired ScriptStackClear trace), then returns1. The nonzero handler result exits the current ScriptFunc immediately; the common command-cursor postamble is not run.

`Scene::Game::hasWinner()` treats any Game+0xA850 value other than -1 as result-present. Thus numeric2 is a real game-end/result code, not the no-result sentinel. The handler alone does not establish whether2 means win, loss, draw or another authored outcome; preserve it numerically.

Command2's `bgmFadeScript` has gate0 and is a no-op. There is no BGM-play command, effect, tone, flash, flag mutation or explicit ScriptFuncEnd in this body. Command3 itself terminates the current Script stack and pending Script queue.

### 11.3 Paired native handler verification

| Handler | ARMv7 | ARMv6 |
|---|---:|---:|
| waitScript | `0x6DA08` | `0x6F204` |
| messageScript | `0x6F6E0` | `0x70F0C` |
| bgmFadeScript | `0x6E428` | `0x6FC20` |
| gameEndScript | `0x6E7B0` | `0x6FFA8` |
| ScriptStackClear | `0x6E68C` | `0x6FE84` |
| SetGameEnd state0 EventCheck | `0x15D1C` | `0x16830` |

**Confirmed:** all four command strings are accounted for. Event4 runs wait20, submits numeric EventText `(2,16,1,0)`, executes an inactive BGM-fade gate, then ends via numeric gameEnd result2 and clears ScriptStack. It has no separate opcode42 terminator.

**Open:** runtime state0 SetGameEnd gates; localized EventText; actual interpretation of result2; any resulting UI/scene transition beyond the confirmed Game+0xA850/ScriptStackClear write.

## 12. Event5 — 23-command selector5 / SetBaseUser owner-change body

Event5 is the final type4 descriptor at section offset `0x171D`, raw +18..+20=`05 04 00`, with 23 nested commands and stream SHA-256 `e5c307b2f6ae22daabf2c449f51b9e1299dcd61c81d8c010facf35409eb6f847`. Section6 proves its selector5 caller: `SetBaseUser(int x,int y,int newOwner)` reaches `EventCheck(4,5,newOwner,0)` only after coordinate/range validation, the selected BASE_DATA row passes its -1 sentinel guard, and the existing owner differs from `newOwner`. Selector5 reads descriptor +19 only; value4 is the wildcard and +20 is unused.

### 12.1 Exact native command strings

| Index | Native string hex | Decode / operands |
|---:|---|---|
| 0 | `29` | Opcode41 shared cursor advance: increments Script+0x10C and returns from this ScriptFunc call. |
| 1 | `25 00 00 16 01 00 00 04 00 00 00 00 00 0A` | Opcode37 `ifScript`, category0, true destination22; A=`GetExpressionVariable(type1,arg0)` neutral-base count; operator4 tests literal10 ≤ A, so true when neutralBaseCount≥10. |
| 2 | `29` | Opcode41 shared cursor advance / ScriptFunc return. |
| 3 | `25 01 00 16 00 00 80` | Opcode37 category1, true destination22; tests group2 bit0? **Correction: condition payload is `00 00 80`, so this is group0 bit0 expected set.** |
| 4 | `25 00 00 06 01 00 01 04 00 00 00 00 00 17` | Opcode37 category0, true destination6; A=`GetExpressionVariable(type1,arg1)` state0 base count; operator4 tests literal23 ≤ A, so state0 base count≥23. |
| 5 | `26 00 0C` | Opcode38 `gotoScript`, absolute destination12; skips the state0 high action when its count predicate is false. |
| 6 | `16 01 06 00 00 00 80 01` | Opcode22 tone-in: direction1, duration6 ToneFunc calls, RGB `(0,0,0)`, maximum alpha128, wait flag1. |
| 7 | `00 69 A9 00 01 01 01` | Opcode0 `messageScript` → `addEventText(0,105,1,1)`. |
| 8 | `16 00 06 00 00 00 80 01` | Opcode22 tone-out: direction0, duration6 ToneFunc calls, RGB `(0,0,0)`, maximum alpha128, wait flag1. |
| 9 | `04 00 00 00 01` | Opcode4 `flagScript`: EventFlag group0 bit0, operation1 (set). |
| 10 | `04 00 00 01 00` | flagScript: group0 bit1, operation0 (clear). |
| 11 | `26 00 15` | Opcode38 gotoScript destination21; exits the high action and bypasses the state1 low branch. |
| 12 | `29` | Opcode41 shared cursor advance / ScriptFunc return. |
| 13 | `25 01 00 16 00 01 80` | Opcode37 category1, true destination22; condition payload `00 01 80` tests group0 bit1 expected set. |
| 14 | `25 00 00 10 01 00 01 05 00 00 00 00 00 05` | Opcode37 category0, true destination16; A=`GetExpressionVariable(type1,arg2)` state1 base count; operator5 tests literal5 ≥ A, so state1 base count≤5. |
| 15 | `26 00 15` | Opcode38 gotoScript destination21; skips the state1 low action when its count predicate is false. |
| 16 | `16 01 06 00 00 00 80 01` | Opcode22 tone-in: direction1, duration6, black RGB, maximum alpha128, wait flag1. |
| 17 | `00 6B A9 00 02 01 01` | messageScript → `addEventText(0,107,1,2)`. |
| 18 | `16 00 06 00 00 00 80 01` | Opcode22 tone-out: direction0, duration6, black RGB, maximum alpha128, wait flag1. |
| 19 | `04 00 00 00 00` | flagScript: group0 bit0, operation0 (clear). |
| 20 | `04 00 00 01 01` | flagScript: group0 bit1, operation1 (set). |
| 21 | `29` | Opcode41 shared cursor advance / ScriptFunc return. |
| 22 | `2A` | Opcode42 `ScriptFuncEnd`. |

### 12.2 Native predicates and complete branch graph

Category0 compares B op A. For this body, type1/argument0 is `Game::getNeutralBaseCount()`, type1/argument1 is `Game::getBaseCount(0)`, and type1/argument2 is `Game::getBaseCount(1)`. Therefore:

- Command1 is true when `10 <= neutralBaseCount`, so neutral-base count≥10 ends the event at command22.
- Command4 is true when `23 <= state0 base count`, so the high action is entered only at state0 base count≥23.
- Command14 is true when `5 >= state1 base count`, so the low action is entered only at state1 base count≤5.

Category1 command3 has payload `00 00 80`: group selector `0x00`, signed bit index0, expected state1. It branches to command22 when group0 bit0 is set; therefore the high action is considered only when bit0 is clear. Command13 payload `00 01 80` similarly branches to command22 when group0 bit1 is set; therefore the low action is considered only when bit1 is clear.

Zero-based control flow (ifScript stores target−1 and the common cursor increment lands on the encoded target; gotoScript uses the same target−1/shared-increment behavior):

```text
0 advance
1 neutralBaseCount >=10 ? true -> 22 END; false -> 2 advance
3 group0 bit0 set ? true -> 22 END; false -> 4
4 state0 baseCount >=23 ? true -> 6 high body; false -> 5 goto12
6..10 high tone/message/tone/set bit0/clear bit1
11 goto21 -> 22 END
12 advance
13 group0 bit1 set ? true -> 22 END; false -> 14
14 state1 baseCount <=5 ? true -> 16 low body; false -> 15 goto21
16..20 low tone/message/tone/clear bit0/set bit1
21 advance -> 22 END
```

All branch targets are forward. The high and low action bodies are mutually exclusive: a successful high body leaves via command11 to command21; the low body is only considered when the high threshold did not pass. The command0/2/12/21 opcode41 records explicitly split ScriptFunc dispatch calls but do not set a wait/control state.

### 12.3 Branch effects and flag pair

- **High/state0 action:** black tone-in, numeric EventText `(0,105,1,1)`, black tone-out; then sets group0 bit0 and clears group0 bit1.
- **Low/state1 action:** black tone-in, numeric EventText `(0,107,1,2)`, black tone-out; then clears group0 bit0 and sets group0 bit1.
- Tone payloads use RGB `(0,0,0)`, maximum alpha128 and six ToneFunc calls in each direction. The tone wait flag sets state22 but tone progression is handled independently by ToneFunc; do not translate it into a fixed opcode28 wait.
- These are group0 mutations. The special EventFlag-to-SaveData::Skip copy/save tail documented for group2 does not apply to these group0 writes.
- If the global neutral-base short-circuit, group2 bit6 prerequisite, group0 marker guard, or selected base-count threshold fails, no tone/message/flag action is taken; control reaches the ScriptFuncEnd at command22.

### 12.4 Paired native handler verification

| Handler | ARMv7 | ARMv6 |
|---|---:|---:|
| ifScript | `0x737AC` | `0x74FF4` |
| gotoScript | `0x6E138` | `0x6F934` |
| shared cursor advance | `0x73BB8` | `0x753FC` |
| toneScript | `0x6D990` | `0x6F18C` |
| messageScript | `0x6F6E0` | `0x70F0C` |
| flagScript | `0x701FC` | `0x71A34` |
| ScriptFuncEnd | `0x70D00` | `0x7252C` |

Both slices use identical if/goto target adjustment, the same B-op-A condition order, and the same tone/message/flag handler operands. Type1 expression reads are through `Script::GetExpressionVariable` (ARMv7 `0x70240`, ARMv6 `0x71A78`); its type1 argument map is documented in docs/MAP_EVENT_NOTES.md.

**Confirmed:** all23 native strings are accounted for. The event is short-circuited by neutralBaseCount≥10; otherwise it requires group2 bit6 to have been set by the earlier state2 script, and then selects a high state0-count≥23 action if group0 bit0 is clear, or a low state1-count≤5 action if the high threshold fails and group0 bit1 is clear. The two actions toggle the group0 bit0/bit1 pair and submit their own numeric EventText. All branches are forward-only.

**Open:** runtime neutral/state base counts, group2 bit6 and group0 marker values at owner-change time; whether a particular action is taken; localized EventText; authored meaning of the paired markers and owner-change sequence.
