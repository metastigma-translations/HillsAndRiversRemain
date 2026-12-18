# map.dat section 1 — first Story resource event checkpoint

Date: 2026-12-18

## Source identity and reproducibility

The original supplied archive has SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`. Its bundled `map.dat` is 105,397 bytes, SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`.

Current-main parser blobs used on the original `map.dat`:
- `tools/inspect_map_pack.py`: `82ce90cce04eb35cfb128000328bb63e82e8e2ab`;
- `tools/inspect_map_event_directory.py`: `a29f53fa87f25f2bf35d07005b896cfa1d3a1b8d`;
- `tools/inspect_map_events.py`: `5250bd9f204d6d9f8fe1a731ae035ca73f4e59ab`.

The read-only pack inspector reports version1, 13 sections, header size `0x3C`, strictly increasing exclusive end offsets, final end equal to file size, and validation OK.

Section1 bounds are file offsets `[0x3C,0x1699)`, size `0x165D` (5,725 bytes). Section SHA-256: `74af523f978f756ea9bdc6c798e1cce87557c1e7ad21241094e1124ddb07f0cc`.

## Confirmed section directory path

- Extent bytes at section offsets `0x597/0x598` are `15,15`. The native post-span control location is `0x59B + 4 × (15 × 15) = 0x91F`.
- Control byte at `0x91F` is `0x05`: low two bits select mode1; unsigned count is five prefix records.
- Prefix payload begins at `0x920`. Mode1 uses five groups of one entry each; each prefix record advances the cursor by `length+1`.
- The chained signed-BE16 table begins at section offset `0x94D`; its first signed value is `+238`, producing initial cursor `0x0A3D`.
- All 256 chained reads end at section offset `0x1237`, which is also the event-count byte offset. Event count is six.
- First descriptor begins at `0x1238`; all six descriptors and nested command vectors consume through exclusive section end `0x1699`; trailing bytes: zero.

### Prefix entry offsets

| Entry | Group | Section offset | Length | Next offset |
|---:|---:|---:|---:|---:|
| 0 | 0 | `0x0920` | 0 | `0x0921` |
| 1 | 1 | `0x0921` | 12 | `0x092E` |
| 2 | 2 | `0x092E` | 6 | `0x0935` |
| 3 | 3 | `0x0935` | 8 | `0x093E` |
| 4 | 4 | `0x093E` | 14 | `0x094D` |

## Confirmed event directory

Descriptor offsets are section-relative; file offsets add section base `0x3C`. Native command hashes cover concatenated marker+payload strings, with the signed-length wire byte excluded.

| Event | Type | Descriptor section offset | Descriptor file offset | Nested commands | Raw descriptor +18..+20 | Native command-string SHA-256 |
|---:|---:|---:|---:|---:|---|---|
| 0 | 0 | `0x1238` | `0x1274` | 9 | `00 00 00` | `c1da88fe4aa2a36a20e09952826a4666ffa75902898716ca123bdf96c88f090d` |
| 1 | 1 | `0x1287` | `0x12C3` | 46 | `00 00 00` | `bdfcb8b10cf2a7b52f47a1b0fb4545ffce16b0f7fd780852688ab9e2caeffb8d` |
| 2 | 4 | `0x1392` | `0x13CE` | 28 | `03 01 04` | `8685281247f0db0aa44cd5073fc546552572d167c0058f0360ec505a22f188a2` |
| 3 | 4 | `0x1441` | `0x147D` | 22 | `04 03 00` | `185b4f3bb4ba07856f61fe045d2b46bad78ff7373071623811d7cbe2abd3c7f2` |
| 4 | 4 | `0x14DC` | `0x1518` | 4 | `04 00 00` | `f5d9061741f7559251ca1ac32dff9bcb5c15001f1b04e4fa79de112fdcfd8d98` |
| 5 | 4 | `0x1510` | `0x154C` | 43 | `05 04 00` | `b1062f4d75c5d230ecc12a285d4af3e5734920e3c7393d36b22f3e99f9c8ac09` |

Numeric event-type inventory: one type0 (event0), one type1 (event1), and four type4 records (events2–5). The raw descriptor bytes are not promoted to caller/selector proof in this structural note. Event2's `03 01 04` is especially kept opaque until the matching native selector reader is found.

## Evidence boundary

**Confirmed**
- Original archive and map.dat identities, section count13, section1 file bounds/hash, 15×15 dimensions, mode1/control byte, five single-entry prefix groups and exact prefix offsets.
- Complete 256-read signed-BE16 cursor chain, event-count offset/value, all six descriptor offsets/types/counts/raw +18..+20 values, native command hashes, exact event payload consumption to section end and zero trailing bytes.
- All six native event streams are structurally decoded; this does not establish their execution order.

**Open**
- **Not Open:** fresh Story selector0 selects the first `map.dat` section; paired caller chain and type0/type1 queue ordering are proven in §7.
- **Not Open:** all four type4 caller/selector routes for events2–5 are proven in §5–6.
- Command graphs, runtime predicates, state mutations, message/resource names and player-facing meaning for all six bodies remain open; event0/event1 scheduling order does not decode their commands.
undefined

## Next bounded native action

Trace the Story startup call chain that selects `map.dat` section1 and prove the event0/type0 immediate and event1/type1 deferred reservation/handoff in both ARMv6 and ARMv7. In parallel within this same active map trace, match type4 events2–5 against actual `EventCheck` callers and selector-specific readers, preserving exact PCs, arguments and caller gates. Do not assign routes from event index or raw +18..+20 bytes. Decode the nested bodies only after their callers/scheduling routes are established.

## 5. Confirmed type-4 caller route — event2 / CheckExtraEvent selector3

Event2 is descriptor file offset `0x13CE`, with type byte +1=`4`, appearance byte +6=`0`, and raw selector fields +18..+20=`03 01 04`. Its native caller is not inferred from the bytes alone: the paired ARMv6/ARMv7 `Scene::Game::SetBattle(BASE_DATA&, int)` callsite independently supplies the matching selector and owner-pair arguments.

### 5.1 CheckExtraEvent selector3 semantics

`Script::CheckExtraEvent(std::string const&, int selector, int predicateValue, int auxiliaryValue) const` dispatches selector3 at ARMv7 `0x6F918` and ARMv6 `0x71148`.

The selector3 branch:
1. Calls `Scene::Game::isBattled(predicateValue, auxiliaryValue)`; a nonzero result rejects the candidate.
2. Reads signed descriptor byte +19. It must equal either `predicateValue` or `auxiliaryValue`, unless it is sentinel value5.
3. Reads signed descriptor byte +20. It must independently equal either `predicateValue` or `auxiliaryValue`, unless it is sentinel value5.
4. Returns success only after the battle-state and both descriptor-field checks pass.

The operand detail in points 2–3 matters: the native code tests each descriptor byte against either supplied argument; it does not bind +19 only to the third argument and +20 only to the fourth. Because this descriptor contains distinct values `(1,4)`, both supplied arguments must collectively provide the pair 1 and4 (in either order), absent the sentinel path. The `isBattled` call still receives the ordered caller tuple.

### 5.2 SetBattle caller and argument provenance

`Scene::Game::SetBattle(BASE_DATA&, int)` entries and relevant sites:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Function entry | `0x2B240` | `0x2C168` |
| `ARMY_DATA[armyIndex]` lookup | `0x2B254–0x2B268` | `0x2C17C–0x2C190` |
| Compare BASE_DATA owner (`+0x04`) with ARMY_DATA owner (`+0x00`) | `0x2B26C–0x2B27C` | `0x2C194–0x2C1A4` |
| `EventCheck(4,3,armyOwner+1,baseOwner+1)` | `0x2B28C–0x2B2AC` | `0x2C1B4–0x2C1D4` |
| Adjacent, distinct type-2 `EventCheck` | `0x2B2B0–0x2B2D8` | `0x2C1D8–0x2C200` |

The selector3 call is bypassed when the army owner and base owner are equal. On the differing-owner path, the third EventCheck argument is selected `ARMY_DATA[armyIndex]+0x00` owner plus1; the fourth argument is `BASE_DATA+0x04` owner plus1. The call therefore supplies an ordered owner-pair to `isBattled`, and the selector3 byte comparisons require both values1 and4 to be present in that pair (either ownership orientation).

For this section1 descriptor, a passing match requires the caller's two `owner+1` values to be `{1,4}` and `Game::isBattled(thirdArgument,fourthArgument)==false`. The event's +6 appearance byte is zero, so `IsEventAppear` succeeds immediately. Script::EventCheck still applies its normal `hasWinner()` gate before reserving the matching index.

The following call at ARMv7 `0x2B2D8` / ARMv6 `0x2C200` is `EventCheck(2,3,...)`, not another type-4 candidate; its event-type argument is2.

**Confirmed:** event2 maps to the SetBattle owner-pair / CheckExtraEvent selector3 route in both executable slices, including its unequal-owner gate, exact argument sources/order, battle-state test and descriptor comparisons.

**Open:** whether the owner pair `{1,4}` and false `isBattled` predicate occur during a live fresh Story stage0 session; whether an earlier type4 descriptor can satisfy the same search before event2; the 28-command body remains undecoded pending completion of the caller audit.

## 6. Remaining type-4 caller routes — events3,4,5

The three remaining records are matched by the paired native EventCheck/CheckExtraEvent dispatch, not by descriptor index or raw bytes alone.

### 6.1 Event3 — selector4, SetGameEnd state3

Event3 descriptor is section offset `0x1441` / file offset `0x147D`; type4, +6=0, raw +18..+20=`04 03 00`.

`CheckExtraEvent` selector4 is the native branch reached at ARMv7 `0x6F978` / ARMv6 `0x711A8`. It reads signed descriptor byte +19 and compares it with the third EventCheck argument. Descriptor byte +20 is not read by this selector.

`Scene::Game::SetGameEnd()` calls `EventCheck(4,4,3,3)` from its state3 branch:

| State3 guard/action | ARMv7 | ARMv6 |
|---|---:|---:|
| SetGameEnd entry | `0x15CA4` | `0x167B8` |
| Test Game+0xA7EC bit3 | `0x15E4C–0x15E50` | `0x16960–0x16964` |
| Read state3 completion boolean at Game+0xA810[3] | `0x15E5C–0x15E70` | `0x16970–0x16984` |
| Call `GetSoldier(3)` | `0x15E74–0x15E80` | `0x16988–0x16994` |
| Set completion boolean true | `0x15E88–0x15EA4` | `0x1699C–0x169B8` |
| `EventCheck(4,4,3,3)` | `0x15EB0` | `0x169C4` |

The caller skips this EventCheck unless state3's A7EC bit is set, its completion boolean is false, and `GetSoldier(3)==0`. It stores the completion boolean before asking EventCheck. Event3 matches because descriptor +19 is3; +20=0 is unused by selector4. Script::EventCheck still applies the outer `hasWinner()` gate before reserving.

### 6.2 Event4 — selector4, SetGameEnd state0

Event4 descriptor is section offset `0x14DC` / file offset `0x1518`; type4, +6=0, raw +18..+20=`04 00 00`.

It uses the same selector4 reader (`0x6F978` / `0x711A8`) and matches `Scene::Game::SetGameEnd()` state0's `EventCheck(4,4,0,0)` call:

| State0 guard/action | ARMv7 | ARMv6 |
|---|---:|---:|
| SetGameEnd entry | `0x15CA4` | `0x167B8` |
| Test Game+0xA7EC bit0 | `0x15CB4–0x15CBC` | `0x167C4–0x167D0` |
| Read state0 completion boolean at Game+0xA810[0] | `0x15CCC–0x15CE0` | `0x167E0–0x167F4` |
| Call `GetSoldier(0)` | `0x15CE4–0x15CEC` | `0x167F8–0x16800` |
| Set completion boolean true | `0x15CF4–0x15D08` | `0x16808–0x1681C` |
| `EventCheck(4,4,0,0)` | `0x15D1C` | `0x16830` |

The caller skips the check unless state0's A7EC bit is set, its completion boolean is false, and `GetSoldier(0)==0`. It sets the completion boolean before EventCheck. Descriptor +19=0 matches the third argument0; +20=0 is not read by selector4.

### 6.3 Event5 — selector5, SetBaseUser owner change

Event5 descriptor is section offset `0x1510` / file offset `0x154C`; type4, +6=0, raw +18..+20=`05 04 00`.

`CheckExtraEvent` selector5 is the dispatch-table branch at ARMv7 `0x6F984` / ARMv6 `0x711B4`. It reads signed descriptor +19; value4 is an unconditional wildcard, otherwise it compares with the third EventCheck argument. It does not read descriptor +20.

`Scene::Game::SetBaseUser(int x,int y,int newOwner)` provides the matching call `EventCheck(4,5,newOwner,0)`:

| Guard/action | ARMv7 | ARMv6 |
|---|---:|---:|
| SetBaseUser entry | `0x2CE2C` | `0x2DDA4` |
| Check `newOwner+1 <= 5` and coordinate bounds | `0x2CE3C–0x2CE9C` | `0x2DDB4–0x2DE14` |
| Resolve selected BASE_DATA row and test its leading sentinel | `0x2CEC4–0x2CF08` | `0x2DE3C–0x2DE80` |
| Compare old BASE_DATA owner against newOwner | `0x2CF0C–0x2CF14` | `0x2DE84–0x2DE8C` |
| `EventCheck(4,5,newOwner,0)` | `0x2CF20–0x2CF38` | `0x2DE98–0x2DEB0` |

The EventCheck call is bypassed if the selected BASE_DATA row has leading sentinel `-1`, or if its existing owner already equals `newOwner`. It runs only on the valid-row / actual-owner-change path. The third argument is the new owner value (not incremented); fourth argument is0. Event5's +19=4 matches selector5's wildcard; +20=0 is ignored. The same candidate still needs +6 appearance success and the outer no-winner gate.

**Confirmed:** all four section1 type4 records now have paired native caller/selector matches: event2 selector3 SetBattle owner pair; event3 selector4 SetGameEnd state3; event4 selector4 SetGameEnd state0; event5 selector5 SetBaseUser owner change.

**Open:** live state/owner values and whether each predicate is ever true during fresh Story stage0; actual event queue admission order among type4 candidates; command bodies for events2–5.

## 7. Fresh Story selector0 — section selection and startup queue order

The original `Scene::Game::startStoryGame()` → GameStart → MapData path establishes that a fresh Story loads `map.dat` section index0 (the first one-based section). The paired ARMv6/ARMv7 trace also establishes how this section's type0 and type1 records are reserved and when the deferred slot is submitted.

### 7.1 Fresh Story selects map.dat section1

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::Game::startStoryGame()` entry | `0x3A420` | `0x3B664` |
| Store Game+0xA7E4=0 (MapData resource selector) | `0x3A434` | `0x3B67C` |
| Store Game+0xA7E8=0 (selected state) | `0x3A440` | `0x3B684` |
| Store Game+0xA7E0=0 (zero-based map section index) | `0x3A444` | `0x3B68C` |
| Conditional `SaveData::Story+0x360` check / `loadSaveData()` | `0x3A454–0x3A468` | `0x3B698–0x3B6AC` |
| Call `GameStart(false)` | `0x3A47C` | `0x3B6C0` |
| Call `GameSceneInit()` | `0x3A484` | `0x3B6C8` |
| Call `loadStageTexture()` | `0x3A48C` | `0x3B6D0` |
| Set process0 | `0x3A498` | `0x3B6DC` |
| `IntroductionText::show(selectedState)` | `0x3A4A4` | `0x3B6E8` |

For a fresh Story, the saved-slot flag at `SaveData::Story+0x360` is zero, so the loadSaveData branch is skipped and Game+0xA7E0 remains zero. `GameStart(false)` nevertheless invokes `LoadMapData(true)` unconditionally (V7 `0x37F34`; V6 `0x39088`). `Game::LoadMapData()` copies Game+0xA7E4 to MapData+0x00 and Game+0xA7E0 to MapData+0x04; MapData selector0 selects `map.dat`, and section index0 selects file range `[0x3C,0x1699)`. The exact section SHA and parser trace are in §§1–3.

Saved Story resume is a distinct path: when the save-slot flag is set, `loadSaveData()` replaces the zeroed Game+0xA7E0 with the stored field. Do not silently apply the fresh Story section0 conclusion to a resumed save without separately resolving the saved-index semantics.

### 7.2 Event0 immediate reservation precedes process0

`LoadMapEvent()` V7 `0x74010` / V6 `0x75854` decodes the event list, calls ScriptStackClear, initializes Script, then iterates the descriptors and invokes EventDataInit (V7 call `0x74324`; V6 `0x75B68`).

- Event0 is descriptor type0 and has appearance byte +6=0. `IsEventAppear()` therefore takes its immediate-success branch; EventDataInit calls `ReserveScript(0)` during map load.
- Event1 is type1 and also has +6=0. EventDataInit stores index1 to the single pending word Script+0x118 (V7 store `0x73F44`; V6 `0x75788`); it does not reserve event1 at this stage.

Thus after the section load, event0 is already active/queued in the 16-slot Script queue, while event1 is separate in +0x118. The later descriptor index does not make event1 execute before event0.

### 7.3 Process path from IntroductionText to stage YAS

GameScene's normal update sequence performs `Script::EventCtrl()` then `Script::isRun()` before dispatching the current Game process. The paired callsites are V7 `0x38810/0x38818`, V6 `0x399D4/0x399DC`. If a Script event is still running, GameScene returns before the ordinary process handler except for process20.

Fresh Story's process sequence is:

1. `startStoryGame()` sets process0 and shows IntroductionText. `updateIntroduction()` is V7 `0x175E8`, V6 `0x181B4`; it calls `IntroductionText::update()` and checks `isEnd()`. If not complete, it returns. On completion it calls `createTexture()` (V7 `0x17614`; V6 `0x181E0`) and changes to process2 (V7 `0x17620`; V6 `0x181EC`).
2. `updateFadeIn()` is V7 `0x17314`, V6 `0x17ED0`. When its A890 threshold completes, Story selector0 follows the default branch and sets process4 (V7 `0x1743C`; V6 `0x17FF8`) while initializing MapView. Its RunStartScript callsites are specific to selectors3 and2; selector0 does not release the deferred event here.
3. `updateMapView()` is V7 `0x17188`, V6 `0x17D38`. After its early Game+0x43A1 gate, the selector0 branch sets process3 (V7 `0x1721C`; V6 `0x17DCC`), opens the stage YAS selected through Game+0xA7E0 (V7 `0x17244`; V6 `0x17DF0`) and loads its texture. Free Map masks do not apply to this selector0 branch.
4. `updateStageAnimation()` is V7 `0x170C0`, V6 `0x17C68`. When the stage animation completes, it closes/disposes the YAS and sets process1 (V7 `0x17160`; V6 `0x17D08`). It then tests Game+0xA7E4 against5; because fresh Story selector0 is not5, it calls `Script::RunStartScript()` (V7 `0x17178`; V6 `0x17D20`).

### 7.4 Deferred event1 becomes eligible after the YAS transition

`RunStartScript()` reads Script+0x118. Because EventDataInit stored event1 there, it calls `ReserveScript(1)` and clears +0x118 to -1; it does not execute the command vector inline. `updateStageAnimation()` reaches this call after that GameScene invocation's EventCtrl/Script::isRun check. The next eligible GameScene update therefore gets the first ordinary EventCtrl opportunity to advance the now-reserved event1.

Because event0 was reserved during EventDataInit, it precedes the deferred event1 in Script's active/queue order. The GameScene `isRun()` gate prevents normal process0/2/4/3 progression while an active Script is still running (process20 is the only normal exception). Consequently the static native order is: event0 gets the first Script opportunity and must finish before the process transition can advance; then stage YAS is reached; on its completion event1 is reserved; event1's first ordinary EventCtrl opportunity is the following GameScene update.

**Confirmed:** fresh Story selector0 → map.dat section index0; event0 immediate reservation; event1 pending +0x118; process0 IntroductionText → process2 FadeIn → process4 MapView → process3 stage YAS; stage-YAS completion calls RunStartScript for selector0, reserving event1 after event0. Paired ARMv6/ARMv7 callsites and the native GameScene EventCtrl-before-process ordering agree.

**Open:** live dialog-gate values, texture/YAS open/play success, actual callback cadence and wall-clock timing, and whether the Story stage0 state values make every later type4 predicate true. This is a static path reconstruction, not a live playthrough or device capture.

## 8. Event0 — immediate type0 startup body (9 commands)

Event0 is the first descriptor in the section and is type0 with appearance byte +6=0. Section7 establishes that EventDataInit immediately reserves event index0 during LoadMapEvent. The command strings below are the original marker+payload bytes; the signed-length wire byte is omitted.

| Index | Native string hex | Decode |
|---:|---|---|
| 0 | `25 01 00 02 00 01 02` | Opcode37 ifScript: category1; branch target2; condition payload tests Script EventFlag group2 bit1 for clear. |
| 1 | `23 01 00 08` | Opcode35 skipGotoScript: enable user skip and set Script+0x11C target8. Executed only when command0's condition is false (bit1 is set). |
| 2 | `1F 02` | Opcode31 bgmPlayScript: request BGM track2. |
| 3 | `02 00 00 C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00` | Opcode2 sentenceScript. The handler ignores this 20-byte command payload. |
| 4 | `29` | Opcode41 shared cursor advance; this record is skipped by sentenceScript's extra cursor increment. |
| 5 | `29` | Opcode41 shared cursor advance. |
| 6 | `29` | Opcode41 shared cursor advance. |
| 7 | `1C 0F` | Opcode28 waitScript(15): 30 Script/EventCtrl wait-update passes. |
| 8 | `2A` | Opcode42 ScriptFuncEnd. |

### 8.1 Condition and optional skip setup

Command0 is `ifScript(category=1,target=2,conditionBytes=00 01 02)`. ConditionCheck category1 reads BE16 bit index1 from command offsets +4..+5, then command byte +6=`0x02`: group selector is low seven bits2; high bit0 is the expected returned flag state. It calls `Script::EventFlag(group=2,bit=1,operation=3)`, where operation3 is `flopCheck` and returns1 only when the bit is set. The ifScript therefore takes target2 when the bit is **clear**.

When group2 bit1 is set, the condition is false and command1 executes. `skipGotoScript` has permission byte1 and absolute target8, so it configures Script+0x11C=8. This enables a later user/system skip request to jump to the final ScriptFuncEnd. When group2 bit1 is clear, command1 is skipped and no skip target is configured by this body. The condition itself is read-only: EventFlag operation3 does not take the group2 mutation/save path.

### 8.2 BGM, sentenceScript and cursor behavior

Command2 requests `Manager::playBgm(2)` through opcode31. The command handler forwards signed byte+1 unchanged and does not create a Script wait state. Actual playback remains subject to Manager's normal current-track and availability guards; no audio output is claimed from static code alone.

Command3 is opcode2 `sentenceScript`. It does not inspect any of the command's payload bytes. It increments Script+0x10C itself, then returns0; the common ScriptFunc postamble performs its ordinary increment as well. The net effect is a two-command-index advance, skipping command4 and resuming at command5.

For this fresh Story run, Game+0xA7E4=0 and Game+0xA7E0=0. `sentenceScript` only enters its Story-ending check when the selected section index equals9; because this is section index0, it does not call `isOwnOnlyAlive()` or `toEndingProcess()` here. It still performs the same double cursor advance.

Commands5 and6 are ordinary opcode41 shared advances, bringing the cursor to command7. Command7 waits for `15×2=30` Script::wait update passes. Command8 then calls ScriptFuncEnd and finishes the event. These are EventCtrl update counts, not seconds or proven rendered frames.

### 8.3 Reachable graph and evidence boundary

```text
0: group2 bit1 clear?
   true  -> 2
   false -> 1: configure skip target8 -> 2
2: request BGM2
3: sentenceScript (extra cursor increment)
   -> skips 4, resumes at5
5 -> 6 -> 7: wait30 update passes
8: ScriptFuncEnd
```

**Confirmed:** all nine nested records are accounted for. The event condition checks group2 bit1 clear; only when set does it configure skip target8. Both branches request BGM2, pass through the Story-only sentenceScript helper (which is non-terminal at section index0), wait30 update passes and end at ScriptFuncEnd. There is no EventText command or EventFlag mutation in this body.

**Open:** initial persisted group2 bit1 value, whether the user/system actually invokes the configured skip, Manager BGM availability/current track, and live timing/visibility of this immediate type0 event. The 20-byte sentenceScript payload is preserved but unused by the handler.

## 9. Event1 — deferred type1 Story startup body (46 commands)

Event1 is the type1 record at descriptor section offset `0x1287` / file offset `0x12C3`; `+6=0` makes `IsEventAppear()` succeed immediately. EventDataInit stores index1 in Script+0x118. Section7 proves the fresh Story stage-YAS completion path later calls RunStartScript and submits this event behind the already-reserved event0.

### 9.1 Command-stream identity and complete raw list

- Command count: 46.
- Concatenated native marker+payload stream: 189 bytes (the signed-length wire byte for each subrecord is excluded).
- SHA-256: `bdfcb8b10cf2a7b52f47a1b0fb4545ffce16b0f7fd780852688ab9e2caeffb8d`, matching the structural directory in §3.

| Index | Native string hex |
|---:|---|
| 0 | `25 01 00 02 00 01 02` |
| 1 | `23 01 00 2D` |
| 2 | `29` |
| 3 | `29` |
| 4 | `29` |
| 5 | `1C 1E` |
| 6 | `12 00 0B 02 02 00 00 00 00 00 01 00` |
| 7 | `13 00` |
| 8 | `1C 0A` |
| 9 | `00 01 1F 01 14 01 01` |
| 10 | `1C 05` |
| 11 | `00 02 A9 00 00 01 02` |
| 12 | `1C 0A` |
| 13 | `00 03 1F 01 14 01 01` |
| 14 | `1C 05` |
| 15 | `00 04 A9 00 00 01 02` |
| 16 | `1C 05` |
| 17 | `00 05 1F 01 14 01 01` |
| 18 | `1C 05` |
| 19 | `00 06 A9 00 00 01 02` |
| 20 | `1C 0F` |
| 21 | `29` |
| 22 | `29` |
| 23 | `29` |
| 24 | `12 00 0B 02 02 03 0A 00 00 00 01 00` |
| 25 | `13 00` |
| 26 | `1C 0A` |
| 27 | `00 07 A9 00 05 01 03` |
| 28 | `1C 05` |
| 29 | `00 08 1F 01 15 01 04` |
| 30 | `1C 05` |
| 31 | `00 09 A9 00 05 01 03` |
| 32 | `1C 05` |
| 33 | `00 0A 1F 01 15 01 04` |
| 34 | `1C 05` |
| 35 | `00 0B A9 00 05 01 03` |
| 36 | `1C 0F` |
| 37 | `0F 22 00` |
| 38 | `1C 0A` |
| 39 | `12 00 0B 02 02 00 0A 02 00 00 01 00` |
| 40 | `13 00` |
| 41 | `1C 0A` |
| 42 | `00 0C 5B 02 00 01 00` |
| 43 | `1E 00 01 00 14` |
| 44 | `04 02 00 01 01` |
| 45 | `2A` |

### 9.2 Initial flag gate and optional skip

Command0 is opcode37 `ifScript(category=1,target=2,condition=00 01 02)`. Category1 ConditionCheck reads BE16 bit index1 and selector byte `0x02`: group2, expected state clear. It invokes `EventFlag(group=2,bit=1,operation=3)`, where operation3 is read-only `flopCheck`.

- If group2 bit1 is clear, the condition succeeds and the cursor jumps directly to command2; command1 is bypassed.
- If group2 bit1 is set, the condition fails and command1 executes: opcode35 `skipGotoScript(permission=1,target=45)`, storing target45 at Script+0x11C. The separate skip action can later jump to command45.

The check at command0 does not mutate or save EventFlag. Command44 later performs the persistent set. Do not equate configuration of the skip target with the player/system actually invoking `Script::skip()`.

### 9.3 Effects and their native completion gates

Three opcode18 records use selector11, placement mode2, and the wait flag at command byte+10 set to1. The native mode2 branch interprets byte+5 as a signed STATE_DATA index and uses that state's head-base index at STATE_DATA+0x04 to locate its BASE_DATA record and hit-test origin. Byte+6 is not consumed by this mode2 branch.

| Command | Mode2 state index (+5) | Effect |
|---:|---:|---|
| 6 | 0 | Selector11 base/head-base YAS effect for STATE_DATA[0]. |
| 24 | 3 | Same selector11 path for STATE_DATA[3]. |
| 39 | 0 | Same selector11 path for STATE_DATA[0] again. |

The nonzero +10 wait flag makes effectScript store Script+0x110=18, increment the command cursor and yield. EventCtrl's EffectFunc routes state18/mode+0x75C=0 to `updateBasePointEffect()`, which updates the Script-owned YAS animation and clears state18 only when `Animation::isPlayEnd()` becomes true. These are animation-completion waits, not fixed counts. If the selected state's head-base reference does not resolve to a valid BASE_DATA record, the actual effect start is conditional; live STATE_DATA/BASE_DATA values are not captured here. The bundled archive lacks the referenced effect texture/YAS imagery needed to assign a visual name.

Commands7, 25 and40 are marker19 (`0x13`) with no dedicated handler; they use the common cursor advance. No extra effect operation is hidden in their trailing byte.

### 9.4 Numeric EventText submissions and update-pass waits

Opcode0 `messageScript` calls `addEventText(cmd[+3],cmd[+1],signed(cmd[+6]),cmd[+4])`. The 12 submissions therefore decode to these exact numeric tuples:

| Command | Tuple `(field0,field1,field2,field3)` |
|---:|---|
| 9 | `(1,1,1,20)` |
| 11 | `(0,2,2,0)` |
| 13 | `(1,3,1,20)` |
| 15 | `(0,4,2,0)` |
| 17 | `(1,5,1,20)` |
| 19 | `(0,6,2,0)` |
| 27 | `(0,7,3,5)` |
| 29 | `(1,8,4,21)` |
| 31 | `(0,9,3,5)` |
| 33 | `(1,10,4,21)` |
| 35 | `(0,11,3,5)` |
| 42 | `(2,12,0,0)` |

Do not rename the values to localized text, character names, speaker names or message categories. EventText's downstream resource resolution depends on these numeric fields and map position; the display strings are not recovered by this event trace.

All opcode28 waits store twice their argument in Script+0x114 and decrement once per eligible Script wait update. The 16 wait records are:

| Commands | Wait values | EventCtrl wait-update passes |
|---|---:|---:|
| 5 | 30 | 60 |
| 8, 12, 26, 38, 41 | 10 | 20 each |
| 10, 14, 16, 18, 28, 30, 32, 34 | 5 | 10 each |
| 20, 36 | 15 | 30 each |

These are Script/EventCtrl update-pass counts, not seconds or proven rendered frames. Opcode0 queues EventText and returns synchronously; the next opcode28 then yields through its own wait state. The outer GameScene dialog gate may also delay the next ordinary EventCtrl opportunity.

### 9.5 Terminal audio/flag commands and linear flow

- Command43 `1E 00 01 00 14` is opcode30 `bgmFadeScript`. Its gate byte +1 is zero, so the handler returns immediately. It does not call Manager::playBgm, calculate a fade, or set a Script wait. The other supplied bytes are not consumed on this branch.
- Command44 `04 02 00 01 01` is opcode4 `flagScript`: EventFlag group2, signed BE16 bit1, operation1 (`flopSet`). The native EventFlag common tail saves all 16 group2 words to `SaveData::Skip +0x28` and calls SaveData::Skip::save() because the operation is not3.
- Command45 `2A` is opcode42 `ScriptFuncEnd`, which finishes the current script function and returns to a saved parent context if one exists.

Only command0 is conditional. The remaining records execute linearly, subject to the waits and three YAS completion gates. No gotoScript or backward edge appears. The terminal group2 bit1 set is the same bit checked by event0 at its entry: this event can persist the flag that causes a later run of the type0/type1 startup pair to configure skip targets. This establishes the dataflow between the two records, not the initial value on the first fresh Story run or proof that a skip input was ever used.

**Confirmed:** all 46 native strings are accounted for; command stream reproduces the section-directory SHA-256. The body performs initial group2 bit1 read/optional skip setup, three state-targeted selector11 effect waits (states0,3,0), twelve numeric EventText submissions, sixteen waitScript operations, a gated no-op opcode30, a saved set of group2 bit1 and ScriptFuncEnd.

**Open:** initial group2 bit1 value, whether the skip input is invoked, live head-base validity for STATE_DATA[0]/[3], actual animation/message presentation, runtime wait cadence and authored narrative/resource names.

## 10. Event2 — 28-command SetBattle selector3 body

Event2 is the type4 record at descriptor section offset `0x1392` / file offset `0x13CE`; raw +18..+20=`03 01 04`. Section6 proves its paired caller route: `SetBattle(BASE_DATA&,armyIndex)` issues `EventCheck(4,3,armyOwner+1,baseOwner+1)` only on the unequal-owner path; the owner pair must contain 1 and4 (either order), and `isBattled(third,fourth)` must be false. The body below is reached only if EventCheck's candidate search and outer no-winner gate reserve this event.

### 10.1 Stream identity and complete native strings

- Command count: 28.
- Concatenated native marker+payload stream: 115 bytes (wire signed-length bytes excluded).
- SHA-256: `8685281247f0db0aa44cd5073fc546552572d167c0058f0360ec505a22f188a2`, matching §3.

| Index | Native string hex |
|---:|---|
| 0 | `25 01 00 02 00 02 02` |
| 1 | `23 01 00 1B` |
| 2 | `1C 07` |
| 3 | `16 01 08 00 00 00 80 01` |
| 4 | `1C 0A` |
| 5 | `20 20` |
| 6 | `1C 0A` |
| 7 | `20 1C` |
| 8 | `15 FF FF FF 01 80` |
| 9 | `1C 0A` |
| 10 | `20 0A` |
| 11 | `15 FF FF FF 01 80` |
| 12 | `1C 0F` |
| 13 | `00 0D A9 00 05 01 03` |
| 14 | `1C 05` |
| 15 | `00 0E 1F 01 03 01 02` |
| 16 | `1C 05` |
| 17 | `00 0F A9 00 05 01 03` |
| 18 | `1C 05` |
| 19 | `00 10 1F 01 02 01 02` |
| 20 | `1C 05` |
| 21 | `00 11 A9 00 05 01 03` |
| 22 | `1C 05` |
| 23 | `00 12 1F 01 02 01 02` |
| 24 | `1C 0A` |
| 25 | `16 00 08 00 00 00 80 01` |
| 26 | `04 02 00 02 01` |
| 27 | `2A` |

### 10.2 Initial group2 flag gate and optional skip

Command0 is opcode37 `ifScript(category=1,target=2,condition=00 02 02)`. ConditionCheck category1 reads BE16 bit index2 and selector byte `0x02`: group2, expected state clear. It calls `EventFlag(group=2,bit=2,operation=3)` (read-only `flopCheck`).

- If group2 bit2 is clear, the condition succeeds and the cursor jumps to command2, bypassing command1.
- If group2 bit2 is set, the condition fails and command1 executes: opcode35 `skipGotoScript(permission=1,target=27)`, configuring Script+0x11C=27, the final ScriptFuncEnd index.

Command26 later sets this same bit. This is a persistent dataflow from the body to its own later-entry skip gate; the initial bit value and actual user/system skip invocation remain Open.

### 10.3 Tone, SoundEffect and flash commands

**Tone commands**

- Command3 `16 01 08 00 00 00 80 01`: tone direction1 (fade in), duration8 ToneFunc updates, RGB `(0,0,0)`, maximum alpha128, wait flag1.
- Command25 `16 00 08 00 00 00 80 01`: tone direction0 (fade out), same duration/color/alpha and wait flag1.

Each tone command yields Script state22 and releases when ToneFunc reaches eight update calls. Tone-in leaves the black overlay at its maximum alpha until tone-out disables it at completion. These are ToneFunc update calls, not milliseconds or proven rendered frames.

**SoundEffect commands**

| Command | Raw selector byte (+1) | Manager::playSe index |
|---:|---:|---:|
| 5 | `0x20` (32) | 19 |
| 7 | `0x1C` (28) | 20 |
| 10 | `0x0A` (10) | 8 |

Opcode32 maps its signed command selector through a fixed native table before calling `Manager::playSe(index)`. These are numeric SoundEffect indices; this trace does not assign localized/audio asset names. The commands return synchronously and do not set a Script wait state.

**Flash commands**

Commands8 and11 are both `15 FF FF FF 01 80` (opcode21 flashScript). Native field use gives:
- RGB input bytes `FF FF FF`, each logically shifted right by1 before storage → RGB `(127,127,127)`;
- duration byte `+4=1`, shifted left by2 → countdown4 EventCtrl updates;
- alpha byte `+5=0x80` → alpha128.

flashScript advances the command index and returns1, ending that ScriptFunc invocation. The flash countdown is decremented by EventCtrl; drawing is performed only on odd countdown values over the full 320×480 logical surface. State21 is a flash/countdown marker, not a blocking fixed-duration wait; subsequent Script dispatch can continue under the normal +0xB48 continuation gate. Do not equate the four countdown updates with four rendered frames.

### 10.4 Numeric EventText and waitScript sequence

Opcode0 `messageScript` forwards `(cmd[+3],cmd[+1],signed(cmd[+6]),cmd[+4])`. Six submissions:

| Command | Numeric EventText tuple `(field0,field1,field2,field3)` |
|---:|---|
| 13 | `(0,13,3,5)` |
| 15 | `(1,14,2,3)` |
| 17 | `(0,15,3,5)` |
| 19 | `(1,16,2,2)` |
| 21 | `(0,17,3,5)` |
| 23 | `(1,18,2,2)` |

Field values are preserved as numbers; no message text, character label or authored meaning is inferred.

Eleven waitScript commands:

| Command | Argument | EventCtrl wait-update passes |
|---:|---:|---:|
| 2 | 7 | 14 |
| 4, 6, 9 | 10 | 20 each |
| 12 | 15 | 30 |
| 14, 16, 18, 20, 22 | 5 | 10 each |
| 24 | 10 | 20 |

Each opcode28 wait stores twice its argument and releases after that many eligible Script/EventCtrl wait passes. These are not seconds or proven rendered frames. Tone state22 and flash state21 progress alongside the command sequence through their own EventCtrl consumers.

### 10.5 Terminal flag mutation and reachable flow

Command26 `04 02 00 02 01` is opcode4 flagScript: `EventFlag(group=2,bitIndex=2,operation=1)` sets group2 bit2. As a group2 mutation (operation is not3), the native EventFlag tail copies all 16 group2 words into `SaveData::Skip +0x28` and calls `SaveData::Skip::save()`.

Command27 `2A` is opcode42 ScriptFuncEnd. There are no gotoScript records; the only branch is command0's target2, and all command indices thereafter execute linearly subject to the waits/tone completion/flash countdown.

**Confirmed:** all 28 records are decoded and reproduce the manifest hash. The event has one group2 bit2 read/optional skip setup, three numeric SE calls (mapped indices19/20/8), two full-screen gray flashes, tone-in/out over black RGB at max alpha128, six numeric EventText submissions, eleven waitScript commands, a persistent set of group2 bit2 and ScriptFuncEnd.

**Open:** whether the caller owner pair `{1,4}` and `isBattled=false` occur during a live Story stage0 SetBattle call; initial group2 bit2 value/skip input use; actual sound/flash/tone/dialog presentation, localized content and authored meaning.

## 11. Event3 — 22-command selector4 / SetGameEnd state3 body

Event3 is the type4 descriptor at section offset `0x1441` / file offset `0x147D`, raw +18..+20=`04 03 00`. Section6 proves its caller: `SetGameEnd()`'s state3 branch calls `EventCheck(4,4,3,3)` only when A7EC bit3 is enabled, the state3 completion boolean is false, and `GetSoldier(3)==0`; it sets the completion boolean before EventCheck. Selector4 compares descriptor +19 against the third argument; +20 is unused.

### 11.1 Stream identity and complete native command strings

- Command count: 22.
- Concatenated native marker+payload stream: 101 bytes (signed-length wire bytes excluded).
- SHA-256: `185b4f3bb4ba07856f61fe045d2b46bad78ff7373071623811d7cbe2abd3c7f2`, matching §3.

| Index | Native string hex |
|---:|---|
| 0 | `1C 0A` |
| 1 | `00 18 5B 02 00 01 00` |
| 2 | `1E 00 01 00 1E` |
| 3 | `25 01 00 06 00 03 02` |
| 4 | `23 01 00 14` |
| 5 | `1F 02` |
| 6 | `16 01 08 00 00 00 80 01` |
| 7 | `1C 0A` |
| 8 | `00 13 A9 00 00 01 02` |
| 9 | `1C 05` |
| 10 | `00 14 1F 01 14 01 01` |
| 11 | `1C 05` |
| 12 | `00 15 A9 00 00 01 02` |
| 13 | `1C 05` |
| 14 | `00 16 1F 01 14 01 01` |
| 15 | `1C 05` |
| 16 | `00 17 A9 00 00 01 02` |
| 17 | `1E 00 01 00 14` |
| 18 | `16 00 08 00 00 00 80 01` |
| 19 | `04 02 00 03 01` |
| 20 | `28 00` |
| 21 | `2A` |

### 11.2 Initial wait/message, completion-marker condition and optional skip

- Command0 `1C 0A`: waitScript(10), 20 Script/EventCtrl wait-update passes.
- Command1 `00 18 5B 02 00 01 00`: messageScript → numeric EventText tuple `(2,24,0,0)`.
- Command2 `1E 00 01 00 1E`: opcode30 bgmFadeScript. Gate byte +1 is0, so this call is a no-op; it does not play track `0x1E` or start a fade.

Command3 is opcode37 `ifScript(category=1,target=6,condition=00 03 02)`. Category1 checks EventFlag group2 bit3 with operation3 (`flopCheck`), expected clear:
- if bit3 is clear, the condition succeeds and branches directly to command6, bypassing commands4 and5;
- if bit3 is set, the condition fails; command4 executes opcode35 `skipGotoScript(permission=1,target=20)`, configuring a skip target at the later opcode40. Command5 then requests BGM track2.

Thus BGM2 is requested only on the already-set-bit branch. Skip target20 is merely configured; it is not itself an immediate branch. The separate skip action must be invoked before the cursor reaches the later commands for the configured destination to be used.

### 11.3 Tone and five later EventText submissions

Command6 `16 01 08 00 00 00 80 01` is tone-in: direction1, duration8 ToneFunc update calls, RGB `(0,0,0)`, maximum alpha128, wait flag1. It yields Script state22 until ToneFunc completes the eight updates.

Commands7–16 contain five message/wait pairs:

| Message command | Numeric EventText tuple | Following wait | EventCtrl wait-update passes |
|---:|---|---:|---:|
| 8 | `(0,19,2,0)` | command9: wait5 | 10 |
| 10 | `(1,20,1,20)` | command11: wait5 | 10 |
| 12 | `(0,21,2,0)` | command13: wait5 | 10 |
| 14 | `(1,22,1,20)` | command15: wait5 | 10 |
| 16 | `(0,23,2,0)` | command17: not a wait; gated bgmFadeScript no-op | — |

All values remain numeric; no localized text or speaker/resource label is assigned.

Command17 `1E 00 01 00 14` is another bgmFadeScript with gate0 and therefore a no-op. Command18 `16 00 08 00 00 00 80 01` is tone-out: direction0, duration8 ToneFunc updates, RGB black, maximum alpha128 and wait flag1. It fades out and disables the same black tone overlay.

### 11.4 Flag save, numeric game-end result and unreachable tail

Command19 `04 02 00 03 01` is opcode4 flagScript: `EventFlag(group=2,bitIndex=3,operation=1)` sets group2 bit3. The native EventFlag tail persists the group2 array through `SaveData::Skip +0x28` / `SaveData::Skip::save()` because this is a mutation, not operation3.

Command20 `28 00` is opcode40 gameEndScript with numeric result0. It writes Game+0xA850=0, calls ScriptStackClear(), and returns1 from the command handler. The nonzero handler return exits the current ScriptFunc immediately. `Game::hasWinner()` treats any Game+0xA850 value other than -1 as winner/result-present, so result0 is a real numeric game-end result, not the no-result sentinel.

Command21 `2A` (opcode42 ScriptFuncEnd) is structurally present but unreachable in ordinary dispatch: command20 has already cleared the active Script stack, set +0x108/+0x110/+0x118 to -1, and returned immediately. Do not model command21 as a second terminator or move it before gameEndScript.

### 11.5 Reachable graph and evidence boundary

```text
0: wait20
1: EventText(2,24,0,0)
2: bgmFade gate0 -> no-op
3: group2 bit3 clear?
   true  -> 6
   false -> 4: configure skip target20 -> 5: request BGM2 -> 6
6: tone-in / wait for ToneFunc
7..16: five numeric EventText commands with waits
17: bgmFade gate0 -> no-op
18: tone-out / wait for ToneFunc
19: set/save group2 bit3
20: gameEndScript(result0), clears Script stack
21: unreachable ScriptFuncEnd
```

**Confirmed:** all 22 records are accounted for. The only branch checks group2 bit3; when already set, it configures skip target20 and requests BGM2. The script then runs tone-in, five further numeric EventText submissions with wait5 after the first four, a gated no-op bgmFade, tone-out, sets/saves group2 bit3 and ends through gameEndScript result0. The final ScriptFuncEnd is unreachable.

**Open:** live state3 GetSoldier/A7EC/completion values and EventCheck reachability; initial group2 bit3/skip-input state; actual message, sound and tone presentation; result0's player-facing meaning; authored scenario intent.

## 12. Event4 — four-command selector4 / SetGameEnd state0 body

Event4 is the type4 descriptor at section offset `0x14DC` / file offset `0x1518`, raw +18..+20=`04 00 00`. Section6 proves the caller route: SetGameEnd state0 calls `EventCheck(4,4,0,0)` only when A7EC bit0 is enabled, the state0 completion boolean is false, and `GetSoldier(0)==0`; it sets the completion boolean before EventCheck. Selector4 compares descriptor +19 with the third EventCheck argument; +20 is ignored.

### 12.1 Stream identity and native strings

- Command count: 4.
- Concatenated native marker+payload stream: 16 bytes.
- SHA-256: `f5d9061741f7559251ca1ac32dff9bcb5c15001f1b04e4fa79de112fdcfd8d98`, matching §3.

| Index | Native string hex | Decode |
|---:|---|---|
| 0 | `1C 0A` | Opcode28 waitScript(10) = 20 Script/EventCtrl wait-update passes. |
| 1 | `00 19 5B 02 00 01 00` | Opcode0 messageScript → numeric EventText tuple `(2,25,0,0)`. |
| 2 | `1E 00 01 00 14` | Opcode30 bgmFadeScript; gate byte +1 is0, so no-op. No BGM transition or fade is invoked. |
| 3 | `28 03` | Opcode40 gameEndScript with numeric result selector3. |

### 12.2 Terminal behavior

Command3 stores signed byte +1 (=3) into Game+0xA850, calls ScriptStackClear(), and returns1 from the command handler. ScriptStackClear clears all 16 queued/saved Script entries and sets current event index/control/deferred slot (+0x108/+0x110/+0x118) to -1. This is an immediate ScriptFunc exit; there is no ordinary cursor increment and no continuation to a separate ScriptFuncEnd record.

`Scene::Game::hasWinner()` returns true when Game+0xA850 is not -1, so the resulting value3 is a present numeric game-end result. Its player-facing/result-scene meaning is not assigned by this four-command event trace.

**Confirmed:** all four native commands are accounted for: wait20 → EventText(2,25,0,0) → gated no-op bgmFade → gameEndScript(3), which clears the Script queue and terminates the current ScriptFunc.

**Open:** whether state0's SetGameEnd predicates are true at runtime; actual EventText presentation; the meaning of numeric result3 and authored story intent.

## 13. Event5 — 43-command selector5 / SetBaseUser owner-change graph

Event5 is the type4 descriptor at section offset `0x1510` / file offset `0x154C`, raw +18..+20=`05 04 00`. Section6 proves its caller route: `Scene::Game::SetBaseUser(x,y,newOwner)` calls `EventCheck(4,5,newOwner,0)` only after the selected BASE_DATA row passes the leading -1 sentinel guard and its existing owner differs from `newOwner`. Selector5 accepts descriptor +19=4 as a wildcard; +20 is not read. The outer EventCheck appearance and no-winner gates still apply.

### 13.1 Stream identity and complete native strings

- Command count: 43.
- Concatenated native marker+payload stream: 258 bytes (wire signed-length bytes excluded).
- SHA-256: `b1062f4d75c5d230ecc12a285d4af3e5734920e3c7393d36b22f3e99f9c8ac09`, matching §3.

| Index | Native string hex |
|---:|---|
| 0 | `29` |
| 1 | `25 00 00 2A 01 00 00 04 00 00 00 00 00 06` |
| 2 | `29` |
| 3 | `25 01 00 0C 00 00 80` |
| 4 | `25 00 00 06 01 00 04 04 00 00 00 00 00 0F` |
| 5 | `26 00 0C` |
| 6 | `16 01 06 00 00 00 80 01` |
| 7 | `00 6E A9 00 06 01 03` |
| 8 | `16 00 06 00 00 00 80 01` |
| 9 | `04 00 00 00 01` |
| 10 | `04 00 00 02 00` |
| 11 | `26 00 29` |
| 12 | `29` |
| 13 | `25 01 00 16 00 01 80` |
| 14 | `25 00 00 1A 01 00 01 04 05 00 00 00 00 03` |
| 15 | `26 00 16` |
| 16 | `16 01 06 00 00 00 80 01` |
| 17 | `00 69 A9 00 01 01 02` |
| 18 | `16 00 06 00 00 00 80 01` |
| 19 | `04 00 00 01 01` |
| 20 | `04 00 00 03 00` |
| 21 | `26 00 29` |
| 22 | `29` |
| 23 | `25 01 00 20 00 02 80` |
| 24 | `25 00 00 1A 01 00 04 05 00 00 00 00 00 03` |
| 25 | `26 00 20` |
| 26 | `16 01 06 00 00 00 80 01` |
| 27 | `00 70 A9 00 07 01 03` |
| 28 | `16 00 06 00 00 00 80 01` |
| 29 | `04 00 00 00 00` |
| 30 | `04 00 00 02 01` |
| 31 | `26 00 29` |
| 32 | `29` |
| 33 | `25 01 00 2A 00 03 80` |
| 34 | `25 00 00 24 01 00 01 05 00 00 00 00 00 03` |
| 35 | `26 00 2A` |
| 36 | `16 01 06 00 00 00 80 01` |
| 37 | `00 6B A9 00 02 01 02` |
| 38 | `16 00 06 00 00 00 80 01` |
| 39 | `04 00 00 01 00` |
| 40 | `04 00 00 03 01` |
| 41 | `29` |
| 42 | `2A` |

### 13.2 Global short-circuit and count operand semantics

Command0 is the shared cursor advance. Command1 is opcode37 ifScript, category0, target42:

`25 00 00 2A 01 00 00 04 00 00 00 00 00 06`

It evaluates `GetExpressionVariable(type1,arg0)` = `Game::getNeutralBaseCount()`, operator4, against literal6. ConditionCheck compares B op A, so `6 <= neutralBaseCount`. When the neutral-base count is at least6, the branch jumps directly to command42 ScriptFuncEnd. Only a neutral count below6 proceeds to the state-marker groups.

For the other category0 checks, expression variable type1 with argument1 selects `Game::getBaseCount(0)` (state0); argument4 selects `Game::getBaseCount(3)` (state3). Operator4 with literal15/3 means `baseCount >=15`/`>=3` (commands4/14). Operator5 with literal3 means `baseCount <=3` (commands24/34), because the native comparison is B op A. Preserve this operand order; do not reverse these inequalities.

### 13.3 Four priority branches and exact thresholds

After the global neutral-count short-circuit, the command graph tests four group0 marker bits and state base counts in this exact order:

| Branch | Marker test | Count test if marker clear | Action body | Cursor exit |
|---|---|---|---|---|
| A | group0 bit0 set? command3; if set, skip A | `getBaseCount(3) >=15` (state3), command4 | commands6–10 | command11 goto41 |
| B | group0 bit1 set? command13; if set, skip B | `getBaseCount(0) >=3` (state0), command14 | commands16–20 | command21 goto41 |
| C | group0 bit2 set? command23; if set, skip C | `getBaseCount(3) <=3` (state3), command24 | commands26–30 | command31 goto41 |
| D | group0 bit3 set? command33; if set, skip D | `getBaseCount(0) <=3` (state0), command34 | commands36–40 | command41 shared advance →42 |

Each marker condition is category1 with BE16 bit index0/1/2/3 and selector byte `0x80`, meaning group0 and expected EventFlag result1. If a marker is already set, the corresponding action is bypassed. If a marker is clear but the count predicate is false, the branch's gotoScript skips to the next marker group. The first body whose marker is clear and count threshold passes exits to command41; later action bodies are not reached in that invocation. If no body qualifies, execution reaches command42 without a presentation body.

### 13.4 Four action bodies and their numeric side effects

All four bodies share the pattern tone-in → messageScript → tone-out → two EventFlag writes. Their tone strings are `16 01 06 00 00 00 80 01` and `16 00 06 00 00 00 80 01`: direction1/0, duration6 ToneFunc updates, RGB `(0,0,0)`, maximum alpha128, wait flag1. ToneFunc releases state22 after each six-update transition.

| Body | Selected predicate | EventText tuple | Group0 writes |
|---|---|---|---|
| A (commands6–10) | bit0 clear and state3 base count≥15 | `(0,110,3,6)` | set bit0; clear bit2 |
| B (commands16–20) | bit1 clear and state0 base count≥3 | `(0,105,2,1)` | set bit1; clear bit3 |
| C (commands26–30) | bit2 clear and state3 base count≤3 | `(0,112,3,7)` | clear bit0; set bit2 |
| D (commands36–40) | bit3 clear and state0 base count≤3 | `(0,107,2,2)` | clear bit1; set bit3 |

Each messageScript is opcode0 with exact native argument order `(cmd[+3],cmd[+1],signed(cmd[+6]),cmd[+4])`. The tuples remain numeric; the command's field1 values110/105/112/107 are not assigned localized names.

All eight EventFlag writes use group0. Unlike group2, group0 does not take EventFlag's special `SaveData::Skip` copy/save tail. Do not claim these marker bits are persisted by that path; their other lifecycle/persistence is outside this event body.

### 13.5 Complete forward-only graph and raw behavior

Branch destinations (inclusive command indices) are:

| Command | Native operation | Target / effect |
|---:|---|---|
| 1 | ifScript category0 | neutralBaseCount≥6 →42 |
| 3 | ifScript category1 | group0 bit0 set →12 |
| 4 | ifScript category0 | state3 base count≥15 →6 |
| 5 | gotoScript | 12 |
| 11 | gotoScript | 41 |
| 13 | ifScript category1 | group0 bit1 set →22 |
| 14 | ifScript category0 | state0 base count≥3 →26 |
| 15 | gotoScript | 22 |
| 21 | gotoScript | 41 |
| 23 | ifScript category1 | group0 bit2 set →32 |
| 24 | ifScript category0 | state3 base count≤3 →26 |
| 25 | gotoScript | 32 |
| 31 | gotoScript | 41 |
| 33 | ifScript category1 | group0 bit3 set →42 |
| 34 | ifScript category0 | state0 base count≤3 →36 |
| 35 | gotoScript | 42 |

All branch/goto targets are greater than their source indices; there are no cycles. The native opcode37 handler stores target−1 and the common command advance lands at the encoded target; opcode38 gotoScript uses the same target−1/common-increment rule.

Action order is first-match, not four independent always-run blocks: a qualifying A/B/C body jumps directly to command41 and ScriptFuncEnd, preventing later bodies from running in the same event. The raw marker transitions are intentionally preserved: A sets bit0/clears bit2; B sets bit1/clears bit3; C clears bit0/sets bit2; D clears bit1/sets bit3. Do not normalize these pairs into an assumed semantic state machine.

Command42 `2A` is the only explicit ScriptFuncEnd. The event contains no opcode28 waits, no dedicated BGM/SE/flash command and no direct BASE_DATA mutation. Its only presentation wait is tone state22; the rest of the script advances synchronously through message and flag handlers plus shared/goto cursor operations.

**Confirmed:** all 43 native strings are accounted for. A global neutral-base threshold `>=6` ends the script; otherwise the first eligible priority branch is selected from state3 `>=15`, state0 `>=3`, state3 `<=3`, state0 `<=3`, with four group0 marker bits controlling the branch gates. Each selected body performs one black tone-in/message/tone-out and paired group0 flag writes. The graph is strictly forward-only with no cycles.

**Open:** runtime neutral/base counts and group0 marker values; actual SetBaseUser owner-change calls; whether any branch is selected; EventText display names/content; persistence/readers of group0 marker bits and authored meaning.
