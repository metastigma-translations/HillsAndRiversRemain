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

## Evidence boundary

**Confirmed**
- Original archive/map.dat identities, 13-section pack header, section2 bounds/size/hash, 15×15 extents.
- Native mode3/control3 one-group prefix path with three exact entries, full 256-read cursor chain, event-count offset/value, six descriptor offsets/types/counts/raw +18..+20 values and command hashes.
- All nested command vectors parse to section end exactly, with no trailing bytes.

**Open**
- Native Story transition and the exact runtime path by which section2 is selected (the section index is known in the packed resource; this note does not claim a live stage transition).
- Type0/type1 startup reservation and deferred RunStartScript release path for this section.
- Native caller routes/selector readers for type4 events2–5.
- All six command bodies, runtime gates, state mutations, EventText keys and authored/player-facing meaning.

## Next bounded native action

Verify section2's Story selection/transition path and prove EventDataInit scheduling for event0/type0 and event1/type1 in paired ARMv6/ARMv7. Then match type4 events2–5 against actual EventCheck callsites and selector readers, recording exact PCs, arguments and caller gates. Do not assign routes from event index or raw +18..+20 bytes; in particular, event2's `03 01 03` remains unproven until a selector3 native caller is matched. Decode command bodies only after caller/scheduling proof.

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
