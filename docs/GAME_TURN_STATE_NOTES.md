# Game turn cadence and the Game +0xA744 counter

This note records the counter that links the per-update GamePlay path to the logical `turnEnd()` operation. It is an ARMv6/ARMv7 instruction trace. The counter is described by offset and behavior; no source-level member name is assumed.

## 1. Relevant functions and call path

| Function | ARMv7 VA | ARMv6 VA | Role |
|---|---:|---:|---|
| `Scene::Game::GameStart(bool)` | `0x37F10` | `0x39064` | Resets Game +0xA744 to zero only for false, after successful LoadMapData |
| `Scene::Game::ComputerFunc(int)` | `0x2545C` | `0x26298` | Gates ComputerMoveHead / ComputerAvoidBomb on the counter and difficulty |
| `Scene::Game::TurnEndFunc()` | `0x25658` | `0x264AC` | Advances the counter and invokes logical turn-end at zero |
| `Scene::Game::turnEnd()` | `0x1D4D8` | `0x1E178` | Applies the logical turn-end actions |
| `Scene::Game::updateGamePlay()` | `0x30B2C` | `0x31B5C` | Calls updateComputer, then TurnEndFunc |

The only direct call to `TurnEndFunc()` in the retained ARMv6/ARMv7 slices is from `updateGamePlay()`:
- ARMv7: call at `0x30DCC`;
- ARMv6: call at `0x31DFC`.

That call is reached whenever any native `updateGamePlay()` route is admitted. The normal route is GameScene process 9; in selector 5, `updateItemSelect`, `updateItemUsed`, `updateItemEffect`, and `updateSelectItemBase` also call `updateGamePlay()` before their local item-screen update. All routes remain subject to the outer GameScene dialog/script gates. Therefore +0xA744 advances in **TurnEndFunc invocations**, not only process-9 passes and not on every UIKit callback unconditionally. See `GAME_UPDATE_DISPATCH_NOTES.md`, section 12. The five recovered direct GamePlay call edges are mutually exclusive alternatives within one process dispatch; together with the one Manager update/scene virtual call per drawView, they bound the mapped direct route to at most one GamePlay/TurnEndFunc entry per delivered timer callback. The callback may produce zero such entries, and a Network client may return from TurnEndFunc before decrement. See `GAME_UPDATE_DISPATCH_NOTES.md`, section 13.

## 2. Initialization and persistence

`GameStart(bool)` does not write the bool value to `Game +0xA744`. It first saves the low byte of the argument, calls `initState()`, then calls `LoadMapData(true)`. If `LoadMapData` returns zero, `GameStart` exits before the later reset block (ARMv7 return branch `0x37F38–0x37F3C`; ARMv6 `0x3908C–0x39090`). After a successful map load it tests the bool: nonzero branches around the reset block (ARMv7 `0x37F40–0x37F44`; ARMv6 `0x39094–0x39098`); only false/zero executes the reset block and stores zero to `Game +0xA744` (ARMv7 address materialization `0x37F88`, word store `0x37FA0`; ARMv6 literal-pool word `0x39194=0xA744`, load `0x390D0`, store `0x390F4`).

Thus `GameStart(false)` resets the countdown to zero after a successful `LoadMapData`, while `GameStart(true)` performs no A744 write. `suspendLoad()` calls `GameStart(true)` before restoring the saved integer vector; vector entry 28 then writes the actual saved `Game +0xA744` value before resumed process dispatch. Do not model `GameStart(true)` as temporarily setting the countdown to one. Section 12 records the other stores in the false-only reset block and their post-restore override effects. The complete caller and restore-branch census is in section 11; the save-vector position is also documented in [BATTLE_RNG_STREAM_NOTES.md](BATTLE_RNG_STREAM_NOTES.md), section 9.

## 3. TurnEndFunc countdown and rollover

The counter decrement and the -7 clamp are distinct operations in `TurnEndFunc()`.

### Entry and decrement

The entry first checks the mode selector at `Game +0xA7E4`:
- for selector 5 (Network), it calls `isServer()`; a non-server/client returns immediately, before decrementing +0xA744 or running this method's timer/effect passes;
- for selector 5 on the server, and for selectors other than 5, execution continues.

The counter is then decremented once:

- ARMv7: offset materialized at `0x25A60`; load at `0x25A64`, subtract 1 at `0x25A68`, store at `0x25A70`;
- ARMv6: literal-pool offset is loaded at `0x268AC`; the value is loaded at `0x268B4`, decremented at `0x268B8`, and stored at `0x268C0`.

If the decremented result is nonzero, the code skips the `turnEnd()` call and enters the normal per-state/per-base update loops. If the result is exactly zero, it branches to `turnEnd()` before entering those loops:

- ARMv7 call site: `0x256E0`;
- ARMv6 call site: `0x26534`.

So the condition is the post-decrement value **equal to zero**, not merely reaching a negative value or being below a threshold.

### Negative bootstrap and 400-pass reset

After the per-state/per-base update work, `TurnEndFunc()` checks the current +0xA744 value and clamps it to 400 when it is less than or equal to -7:

- ARMv7: load at `0x25A0C`, `cmn r3,#7` at `0x25A10`, conditional `movle #400` / store at `0x25A14–0x25A18`;
- ARMv6: load at `0x2685C`, `cmn r3,#7` at `0x26860`, conditional `movle #400` / store at `0x26864–0x26868`.

The clamp occurs **after** the decrement and the method's per-update work in that invocation. Consequently, starting from the fresh-start value 0, the counter progresses through -1, -2, …, -7; the invocation that produces -7 then resets the field to 400. Subsequent invocations count down 400, 399, …, 1, 0. The invocation that changes 1 to 0 calls `turnEnd()`.

For a fresh local-mode start where a successful `GameStart(false)` set +0xA744 to 0, and assuming every consecutive eligible `TurnEndFunc()` invocation is reached (not a Network-client early return):
- the first logical `turnEnd()` occurs on the 407th `TurnEndFunc()` invocation: seven negative bootstrap passes, then 400 countdown passes;
- subsequent `turnEnd()` calls are separated by 407 `TurnEndFunc()` invocations: the seven-pass negative rollover followed by the 400-countdown interval.

This is an exact count of native method invocations, **not seconds, frames, or wall-clock time**. Pauses, dialogs, script gates, and scene/process transitions can prevent a GamePlay pass from reaching TurnEndFunc and therefore extend elapsed real time.

## 4. Network server/client distinction

Selector 5 has an explicit server split:

- A network client returns from `TurnEndFunc()` at the entry `isServer()` check. It does not decrement +0xA744 or run the local per-update loops in this method.
- A network server follows the same decrement/zero test. When the method reaches its tail with selector 5 and +0xA744 equal to zero, it refreshes sorted base/army data and calls `sendTurnEnd()`:
  - ARMv7 call at `0x25A54`;
  - ARMv6 call at `0x268A4`.

In the server path, the same invocation that decrements +0xA744 to zero first calls `turnEnd()`, performs the method's update loops, then reaches the `sendTurnEnd()` branch. Do not apply this server message path to local selectors or to network clients.

## 5. Difficulty-scaled computer head/evacuation checkpoint

`ComputerFunc(state)` reads both `Game +0xA7F0` (difficulty index) and `Game +0xA744` (countdown). It calls `ComputerMoveHead(state)` followed by `ComputerAvoidBomb(state)` only when:

```
Game[A744] == 1 + 10 * (5 - Game[A7F0])
```

This multiplication by 10 is confirmed instruction-by-instruction in both slices:
- ARMv7 `0x25478–0x25494`: compute `5 - difficulty`, shift left by 1 and by 3 (2x + 8x), add them, then add 1 and compare with Game +0xA744;
- ARMv6 `0x262B4–0x262D0`: the same `2x + 8x + 1` sequence and equality test.

For the five native Free Map difficulty indices 0 through 4, the equality values are:

| Game +0xA7F0 | Difficulty | ComputerMoveHead / ComputerAvoidBomb gate |
|---:|---|---:|
| 0 | Easy | 51 |
| 1 | Normal | 41 |
| 2 | Hard | 31 |
| 3 | Very Hard | 21 |
| 4 | Hardest | 11 |

This is one countdown checkpoint per difficulty cycle. The actual call still depends on `updateComputer()`'s outer script/entered-state/active-state/ruined-state guards and on the relevant state reaching `ComputerFunc()`. The rest of the ComputerFunc order remains ComputerInroad → ComputerSendArmy → ComputerRetreat → ComputerUseItem, as documented in [COMPUTER_AI_NOTES.md](COMPUTER_AI_NOTES.md) and [BATTLE_RNG_STREAM_NOTES.md](BATTLE_RNG_STREAM_NOTES.md).

**Correction:** an earlier RNG-note table recorded `1 + 9 * (5 - difficulty)`. That factor was incorrect. The native instructions perform `2*(5-d) + 8*(5-d) + 1`, i.e. `1 + 10*(5-d)`. The table in section 7 of [BATTLE_RNG_STREAM_NOTES.md](BATTLE_RNG_STREAM_NOTES.md) is being corrected to match.

## 6. HUD TimerEffect rendering linkage

The +0xA744 countdown is directly consumed by the native HUD timer renderer. This is not inferred from the class name: the object layout and instructions connect the Game field to the draw calculation.

### Game::DrawPlayInfo passes the displayed counter and the TimerEffect subobject

| Function / call | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Scene::Game::DrawPlayInfo() const` | `0x180B0` | `0x18CB4` |
| `TimerEffect::draw(int) const` call | `0x180D0` | `0x18CD4` |
| `Scene::GameDetail::TimerEffect::draw(int) const` | `0x6AA74` | `0x6C1F8` |
| `TimerEffect::drawTurn(int) const` | `0x6A880` | `0x6C004` |
| `TimerEffect::drawTimerEffect(int,int,int,int) const` | `0x6A740` | `0x6BEC4` |

In both slices, `DrawPlayInfo()` computes the embedded TimerEffect address as:

```
timerEffect = Game + 0xA600 + 0xD4 = Game + 0xA6D4
```

It then loads `Game +0xA7F8` and passes that integer as the argument to `TimerEffect::draw(int)`.

### TimerEffect::draw reads +0xA744 through its own object layout

The embedded TimerEffect subobject begins at `Game +0xA6D4`. Inside `TimerEffect::draw`, the code loads the integer at `this + 0x70`:

- ARMv7 load: `0x6AADC`, `ldr r9,[r5,#0x70]`;
- ARMv6 load: `0x6C260`, same field-relative read.

Because `this = Game +0xA6D4`, the address is exactly:

```
(Game + 0xA6D4) + 0x70 = Game + 0xA744
```

The draw routine calls `drawTimeIcon()`, draws the numeric value through `drawTurn()`, draws the timer frame, and then uses the value from `this+0x70` in its integer progress calculation before calling `drawTimerEffect(...)` to draw the segmented timer graphic. Therefore:

- `Game +0xA744` is both the logical per-update countdown used by `TurnEndFunc()` and an input to the visible TimerEffect progress graphic.
- `Game +0xA7F8` is the separate numeric value passed to `drawTurn()`.

### +0xA7F8 is the displayed turn counter

The value passed to `drawTurn()` has a distinct lifecycle in the same two slices:

- `GameStart(bool)` stores its low-byte bool argument into both `Game +0xA744` and `Game +0xA7F8`. ARMv7 writes +0xA7F8 at `0x37F68` and +0xA744 at `0x37FA0`; ARMv6 writes the matching fields at `0x390BC` and `0x390F4`.
- `turnEnd()` increments `Game +0xA7F8` by one at every logical turn-end entry. ARMv7 reads/adds/stores at `0x1D564–0x1D570`; ARMv6 does the same at `0x1E204–0x1E210`.
- `TimerEffect::draw()` passes this value into `drawTurn()`. Values above 999 are clamped to 999 before the digit drawing path; `drawTurn()` renders one, two or three digits.

This proves that the HUD combines two different pieces of state: the update-pass countdown's graphical progress and a displayed turn counter. The numeric value is not a seconds readout, and the progress graphic does not establish a wall-clock duration for +0xA744.

## 7. Logical turn-end work after the countdown reaches zero

The full order inside `turnEnd()`, including Bomb/Field HQ handling and the timed Fort/Gold Mine base transitions, is recorded in [GAME_TURN_END_ACTIONS_NOTES.md](GAME_TURN_END_ACTIONS_NOTES.md). The confirmed top-level sequence is:

```
playSe(3)
EventCheck(4, 1, 0, 0)
Game +0xA7F8 += 1
if Game +0xA850 == -1:
    process entered states 0..3:
        Bomb countdown / expiration target collection
        Field HQ reinforcement / duration decrement
    if Bomb target-position list is nonempty:
        BombAnimation::play()
        Game +0xA806 = 1
turnEndBombard()
turnEndFort()
turnEndGoldMine()
```

The +0xA850 comparison gates the entered-state Bomb and Field HQ loop plus BombAnimation setup; it does not skip the three final helper calls. Its wider semantic label remains unknown.

The same note records the newly confirmed active-Gold-Mine reinforcement multiplier and the two type transitions:
- Fort (base type 5) increments its per-base +0x24 counter and becomes type 1 after the incremented value exceeds 4; the owning state's type counts transfer from 5 to 1.
- Gold Mine (type 6) increments +0x24 and becomes type 7 after the incremented value exceeds 2; type counts transfer from 6 to 7. The routine proves type 7, but not its visual/source-level name.
- Primary HQ reinforcement is based on `trunc((trunc(GetUpParam(state,0)/100)+3) * (ownedType6BaseCount+2) / 2)`. The Gold Mine count is read before `turnEndGoldMine()` runs, so the third logical turn-end still receives its +50% bonus before the mine changes from type 6 to type 7.

These are logical turn-end actions, not per-update timer ticks. They run only when the +0xA744 countdown reaches its native zero boundary and `TurnEndFunc()` calls `turnEnd()`.

## 8. What remains unknown

- The conversion from +0xA744 update passes to wall-clock seconds is not established by the binary-only trace; `drawView` callback frequency is not proven.
- The -7 bootstrap length and 400-count interval are directly observed, but the original source-level names/rationale for those constants are not recoverable.
- The precise network protocol consequences of `sendTurnEnd()` are outside this countdown trace.
- The HUD relationship is now confirmed in section 6: TimerEffect reads +0xA744 at its subobject-relative +0x70 and uses it to calculate the segmented progress graphic. Exact wall-clock duration and a device-independent frame/second mapping remain unproven.

Keep +0xA744 as a native update-pass countdown and preserve the mode/server guards. Do not rename it to seconds or turn-count without further runtime evidence.


## 9. Separate Script timer counter polled from TurnEndFunc

There is a second, independent timer mechanism in TurnEndFunc(), distinct from the logical-turn countdown at Game +0xA744 documented above.

The Script object is embedded at Game +0x04. The Game::EventCheck wrapper proves this by adding 4 to the Game pointer before calling Script::EventCheck. Consequently Script +0x10 aliases Game +0x14, while Script +0x0C aliases Game +0x10. Do not confuse these fields with Game +0xA744 or Game +0xA7F8.

In both ARM slices, the end of TurnEndFunc() contains a Script timer update:
- ARMv7 TurnEndFunc entry 0x25658; timer block 0x258EC–0x25980.
- ARMv6 entry 0x264AC; timer block 0x2672C–0x267D4.
- It calls Script::isTimerOn() (bit 0 of Script +0x0C). If off, this timer block skips the update and the type-5 event poll.
- If on, it calls isTimerCountUp() (bit 1). Count-up increments Game +0x14 by one and clamps against Script::getTimerMax(); count-down subtracts one and clamps at zero.
- After storing the new value, it invokes EventCheck(5,0,0,0) once for that TurnEndFunc pass. The type-5 check therefore observes the already-updated value.
- This call occurs on each eligible TurnEndFunc invocation, not only when the separate +0xA744 logical-turn countdown reaches zero.

The real timer-trigger data and command/event connection are detailed in MAP_EVENT_NOTES.md: UseItem(5) can reserve a type-4 event that configures a 60-unit count-down; the type-5 one-shot descriptor then becomes eligible when the aliased Game +0x14 value reaches zero. The same note records the relevant descriptor initialization and EventCtrl scheduling. This is a fixed map.dat selector-2 section example, not a live runtime capture or proof that the normal fresh-Story selector-0 path loads that section.

The app's EAGLView is configured with a nominal animation interval of 1/30 second (see EAGLVIEW_UPDATE_CADENCE_NOTES.md), so 60 uninterrupted TurnEndFunc timer passes correspond to a nominal two-second interval. Process-9 gates, active scripts/dialogs, delayed callbacks and other scene states can extend wall-clock time; retain the exact native unit as eligible TurnEndFunc passes, not guaranteed seconds.


## 10. Portable Game +0xA744 countdown contract

The new portable helper in core/game/game_turn_countdown.hpp contains a narrow caller-driven runtime projection for the countdown portion of TurnEndFunc(). It is not a complete process-9/updateGamePlay implementation.

The helper models only the instruction-confirmed countdown gates:

- seedFromGameStart(false) models the successful native GameStart reset by writing zero; seedFromGameStart(true) is a no-op because the native true branch skips the +0xA744 reset block.
- restoreSuspendValue(rawWord) models the later suspendLoad restoration of saved vector entry 28. GameStart(true) does not write an interim value; the restore is a separate subsequent write.
- advancePass(modeSelector, isServer) returns immediately without mutation for mode selector 5 on a network client.
- Every other eligible call subtracts exactly one with native signed 32-bit wrap semantics.
- logicalTurnEndRequested is true only when the post-decrement value equals zero. The caller must execute turnEnd() before the remaining per-state/per-base work.
- Values at or below -7 become 400 at the method tail. The result retains both the intermediate post-decrement value and the final post-pass value.
- networkTurnEndSendRequested is true only for a network server on the exact zero pass; the caller performs this send after its per-pass work.

Twelve native test groups cover the 407-invocation fresh local interval, the repeated 407-invocation interval, Network-client early return, Network-server zero boundary, GameStart(false) reset, GameStart(true) no-op, independent suspend restoration, the -7/400 rollover and signed 32-bit wrap.

Explicit non-goals: the helper does not execute turnEnd(), increment displayed Game +0xA7F8, run Bomb/Field-HQ/Fort/Gold-Mine actions, decrement the separate STATE_DATA/base item timers, dispatch EventCheck or sound, run computer AI, or send network messages. Those operations remain caller responsibilities and must not be inferred from this countdown result alone.


## 11. CI verification of the portable countdown contract

CI #1512 passed on code/test SHA `0805826c0519ddb0465b56f3a903ec600d7d4ccf`: 299 native C++ groups, 52 Python tests and SDL3 CTest 3/3. The six GameTurnCountdownRuntime groups passed in the native job. This verifies the isolated +0xA744 contract only; it does not register or complete process 9.


## 12. Generic effect timer and Script timer verification

The effect timer projection and Script timer tail projection are independently covered by native CI. CI #1514 passed on `6ac88463e7b89185d5b3cf7acb683a34a81b3e06` with 305 native groups; CI #1515 passed on `033d8a11ded6f737b54deb851e4937d2b71f6e26` with 311 native groups, 52 Python tests and SDL3 CTest 3/3. These results validate their respective portable input/output contracts; they do not prove the missing integration callbacks execute.


## 13. Logical turn Bomb / Field-HQ timer helper — CI verified

The new `LogicalTurnTimedBaseEffects` helper represents the state loop inside `turnEnd()` under the exact `Game +0xA850 == -1` gate and the `Game +0xA7EC` entered-state mask. It is intentionally separate from the per-update +0xA744 countdown and timer pass. CI #1522 passed on code/test SHA `5521894f7c4141826c3d345950d60c7ba7c2c3c4`: 321 native groups, 52 Python tests and SDL3 CTest 3/3. It only returns BombAnimation target IDs and Field-HQ AddSoldier requests; it does not execute the callbacks or the final special-base processors.


## 14. Portable process-pass timer snapshot and suspend projection — CI verified

`StateDataRuntimeRecord` now projects the five per-update counters in `STATE_DATA +0x3C[0..4]` separately from logical-turn Bomb slot 7 and Field-HQ slot 8. The packed suspend mapping is direct: native offsets `0x3C, 0x40, 0x44, 0x48, 0x4C` map to STATE_DATA suspend vector words 12..16. Restore imports these five signed words; export overlays their live values while preserving every unprojected word.

`BaseRuntimeState::shieldDuration30(index)` exposes BASE_DATA `+0x30`, whose constructor value is zero. `MapRouteRuntime::captureProcessPassTimerSnapshot()` reads all 20 STATE_DATA pass counters and all 100 Shield words; `commitProcessPassTimerSnapshot()` stages and commits the five counters per state plus every Shield word atomically. The operation intentionally does not write logical-turn slots 7/8 or unused slots 5/6/9.

The pure `advanceGameTurnEffectTimers()` transition can now be applied against the owned MapRoute state: it reports exact Speed-up 1→0 state expiries and expired Shield base indices; this snapshot bridge does not itself call SetArmySpeed or dispatch visual/audio effects. Speed-up army refresh still requires a complete native 30-row ARMY_DATA projection; the existing route-only vector may contain unconfigured rows and cannot be treated as proof that those native rows are empty.

Two new MapRouteRuntime groups verify suspend restore/export of `+0x3C[0..4]`, full 4×5 plus 100-base snapshot/commit, nonpositive timer preservation, and separation from Bomb/Field-HQ slots 7/8. CI run [48774645630](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48774645630) passed on exact source/test SHA `32bff1652638c2072b6f7c75c210e5438da042da`: 358 native C++ groups total (`MapRouteRuntime` 107), Python 52/52, SDL3 CTest 3/3.



## 15. Caller-driven TurnEndFunc pass coordinator — CI verified

`GameTurnCountdownRuntime` now exposes `beginPass()` and `finishPass()` in addition to the convenience `advancePass()`. This separates the native +0xA744 decrement from its tail-only `<= -7 → 400` rollover so `turnEnd()` and the per-pass work can run between them.

`core/game/turn_end_func_runtime.hpp` adds `runTurnEndFuncPass()`. Its confirmed callback sequence is: Network-client early return; preflight Script timer and process-timer inputs; decrement +0xA744; invoke the host logical `turnEnd()` callback only when the decremented value is exactly zero; apply/commit the STATE_DATA +0x3C[0..4] and BASE_DATA +0x30 timer transition; request per-state Speed-up refresh in ascending state order; update Script +0x14 when timer-on and then invoke EventCheck(5,0,0,0); apply the -7 rollover at the tail; on the Network server zero pass, refresh the owned SortedBaseData and invoke the host `sendTurnEnd()` callback.

The host still supplies the real logical-turn callback, Script timer write/EventCheck and network send. Speed-up expiry is no longer delegated: the coordinator calls `MapRouteRuntime::refreshArmiesAfterSpeedUpExpires()` directly for each expired state in ascending state order and stores the full result in `TurnEndFuncPassResult::speedUpArmyRefreshResults`. Before mutating countdown, it requires a complete 30-row army image whenever a Speed-up can expire or this invocation reaches the logical turn-end boundary. Missing/incomplete input returns `army_speed_refresh_failed` without decrementing +0xA744 or executing turnEnd. A SetArmySpeed failure during the sequential native scan returns the same distinct status and retains its exact per-state/per-row result. The coordinator is still not registered as process 9. The network tail still only refreshes portable SortedBaseData; native army sort and live send remain open.

Five new strict groups cover the split decrement/tail rollover, zero-boundary ordering, Speed-up and Shield timer transitions, Script timer write-before-EventCheck, Network-client no-op, Network-server tail send, and atomic rejection of unknown Script inputs. CI run [48775465701](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48775465701) passed on exact source/test SHA `1dc71d8cfd508678e3d6b847ea0e1c45cf3e0073`: 363 native C++ groups total (MapRouteRuntime 107; TurnEndFunc/countdown 11), Python 52/52 and SDL3 CTest 3/3.



## 16. TurnEndFunc timer snapshot is taken after logical turnEnd — CI verified

`runTurnEndFuncPass()` now performs a read-only preflight of the complete process-pass snapshot before decrementing Game +0xA744, so an unavailable timer input does not leave the countdown partially advanced. If the post-decrement value is exactly zero, the host `turnEnd()` operation runs next. Only after that callback does the coordinator capture STATE_DATA `+0x3C[0..4]` and BASE_DATA Shield `+0x30` for the process-pass decrement/expiry loop.

This matters because `turnEnd()` may change runtime state that is consumed by the immediately following per-pass work. The regression host mutates STATE_DATA slot `[0]` from 1 to 5 and Shield duration from 1 to 3 inside `executeLogicalTurnEnd()`; the subsequent timer pass must therefore commit 4 and 2, respectively. Independent state/base timer expiries are checked in the same fixture.

CI run [48778833142](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48778833142) passed exact source/test SHA `1786fc2c9dc01bf1cf14a0b47c79b9d5c6a66ca2`: 368 native groups (GameEngineRuntime 18; TurnEndFunc/countdown 11; MapRouteRuntime 107), Python 52/52, SDL3 CTest 3/3.



## 17. Complete native ARMY_DATA snapshot — implemented and CI verified

`MapRouteRuntime` now exposes `NativeArmyDataSnapshot`, a fixed `std::array` of all 30 native rows, each retaining the fourteen raw signed words from `+0x00..+0x34`. `restoreNativeArmyDataSnapshot()` imports the whole image atomically and accepts neutral/empty owner `-1` rows; `copyNativeArmyDataSnapshot()` exports only when all 30 rows are present; `hasCompleteNativeArmyDataSnapshot()` makes completeness explicit.

`refreshArmiesAfterSpeedUpExpires()` now requires exactly 30 configured raw rows before scanning. It returns `incomplete_native_army_snapshot` for a 29-row vector, a 31-row vector, or a 30-row vector containing any unconfigured optional row; it identifies the first missing slot where one exists. On a complete image it scans all rows 0..29 in native order and applies SetArmySpeed(false) only to the expired state's nonnegative-progress armies.

The independent `SetBaseUser` raw-type-2 army-speed collector was deliberately left on its pre-existing contract; the stricter complete-image requirement is scoped to the TurnEnd Speed-up expiry path rather than changing the separate SetBaseUser/Field-HQ call chain.

Three new MapRouteRuntime groups verify exact 30×14 round-trip including owner -1, strict size/completeness rejection, and sequential owner/moving-row refresh with unchanged inactive/other-owner records. The separate `SpeedUpExpiryArmyRefresh` suite now uses complete native images and tests wrong-size/incomplete rejection plus sequential failure behavior. CI run [48780786172](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48780786172) passed on exact source/test SHA `ff57371641d6e6bd5d684a519350a6d43a01cd5d`: 371 native groups total (MapRouteRuntime 110; GameEngineRuntime 18; TurnEnd/countdown 11; SpeedUpExpiryArmyRefresh 4), Python 52/52, SDL3 CTest 3/3.

**Remaining integration:** `runTurnEndFuncPass()` still asks the injected `TurnEndFuncHost::refreshArmySpeedAfterExpiry()` callback to perform the refresh. The next step is to remove that no-op-capable host boundary and call the now-complete `MapRouteRuntime::refreshArmiesAfterSpeedUpExpires()` directly, returning a distinct failure if the snapshot is incomplete or a SetArmySpeed row fails.

## 18. TurnEnd coordinator owns Speed-up SetArmySpeed refresh — CI verified

`TurnEndFuncHost::refreshArmySpeedAfterExpiry()` has been removed. `runTurnEndFuncPass()` now calls `MapRouteRuntime::refreshArmiesAfterSpeedUpExpires(state)` itself for every timer slot `[0]` that transitions from one to zero, in ascending state order. Each full `SpeedUpExpiryArmyRefreshResult` is stored in `TurnEndFuncPassResult::speedUpArmyRefreshResults[state]`; `speedUpRefreshRequested[state]` records the reached operation.

Before countdown mutation, the coordinator requires a complete 30-row ARMY_DATA image when a Speed-up is about to expire or the current invocation will call logical `turnEnd()` (which may change timer inputs). Incomplete input returns `army_speed_refresh_failed` without decrementing Game +0xA744 or invoking turnEnd. A later SetArmySpeed row failure also returns that status with the precise refresh result; the callback is no longer a host hook that could silently do nothing.

Tests verify actual `+0x1C/+0x20/+0x24` mutation on a matching moving ARMY_DATA row, a no-callback host order, engine ownership, Process9 composition, and early rejection of incomplete Army input. CI run [48781646168](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48781646168) passed exact source/test/test SHA `a090ba8b414fc583923ab094ba34853c60189468`: 372 native groups (GameEngineRuntime 18; TurnEnd/countdown 12; MapRouteRuntime 110; SpeedUpExpiryArmyRefresh 4), Python 52/52, SDL3 CTest 3/3.



## 18. Engine-owned selected Game globals for logical turnEnd — CI verified

`GameEngineState` now owns the Game fields consumed by the recovered outer/gameplay and logical-turn paths: +0xABC0, +0xA7E4 and +0xA844 remain its existing scalar members; +0xA7F8, +0xA850 and +0xA7EC are explicit optional projections whose default is unknown. The +0xA7E4 mode selector deliberately remains one canonical `dialogExceptionValue` field, shared by the outer dialog exception bypass and logical-turn AddSoldier selector.

`GameEngineGlobalsSnapshot` copies/restores the selected GameEngineState together with Game +0xA744 countdown, BombItem raw globals (+0xA806, +0xA808/+0xA80C and +0xA800) and Sally raw globals (the existing optional projection). It preserves unknown optional values rather than inventing zero defaults. `copyNativeGameGlobals()` and `restoreNativeGameGlobals()` are the engine boundary for those selected fields.

`GameEngineRuntime::runLogicalTurnEnd(slice,host)` no longer accepts a temporary `LogicalTurnEndGameFields` from the caller. It constructs that view from its owned state, invokes the portable logical-turn coordinator, and writes the changed +0xA7F8 count back into the engine state. A later-phase failure still preserves the earlier native turn-count increment, matching the point at which the write occurs.

One new round-trip group checks the selected Game fields, +0xA744, Bomb raw fields and all Sally optional/raw fields; the three logical-turn composition groups now use the engine-owned overload. CI run [48792149649](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48792149649) passed exact source/test SHA `8061ae74381c1f8e5cb9d5c1f9000d19a085325e`: 384 native groups total, including GameEngineRuntime 22, MapRouteRuntime 118 and TurnEnd/countdown 12; Python 52/52; SDL3 CTest 3/3.

**Scope boundary:** this is a selected Game-global field projection, not a complete raw byte image of the original Game object. `NativeMapWorldSnapshot` remains the separate lossless BASE_DATA/STATE_DATA/ARMY_DATA transport; Script/EventCheck queue, sound, BombAnimation object/resources, Bombard and PopupSetIn are not owned by GameEngineRuntime yet.

## 19. TurnEndFunc zero-boundary now invokes the logical turnEnd coordinator

`GameEngineRuntime::runGamePlayProcess9()` constructs a private `TurnEndBridge` for `runTurnEndFuncPass()`. The bridge implements `executeLogicalTurnEnd()` by calling `GameEngineRuntime::runLogicalTurnEnd(slice, processHost)` and storing its `LogicalTurnEndResult` in `GamePlayProcess9Result`; the binary slice is therefore explicit at this integration boundary.

`TurnEndFuncHost::executeLogicalTurnEnd()` now returns `bool`. If logical turnEnd rejects an unknown Game global, incomplete STATE_DATA/BASE_DATA/ARMY_DATA, or another preflight input, TurnEndFunc returns `logical_turn_end_failed` immediately after the native countdown zero decrement. It does not apply the post-turnEnd process timer snapshot, Speed-up army refresh, Script timer/EventCheck(5), negative rollover tail or network send. GamePlayProcess9 then stops before SetGameEnd/Bombard/Lava/WarInfo.

When logical turnEnd succeeds, its required operations still come from the process host's `LogicalTurnEndHost` pure-virtual service contract: SE3, EventCheck(4,1,0,0), BombAnimation texture/positions/play, turnEndBombard and PopupSetIn/SE15. Its +0xA7F8 increment and owned map/Bomb/Sally state writes complete before TurnEndFunc's per-pass timer loop; the timer snapshot is then re-captured after this callback as previously tested.

CI run [48793335732](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48793335732) passed exact source/test SHA `a97deca5db88a24a14f28b4638388890b74b679b`: native 385 groups (GameEngineRuntime 23; MapRouteRuntime 118; TurnEnd/countdown 12), Python 52/52, SDL3 CTest 3/3.



## 20. Engine-owned Script timer fields +0x10/+0x14

GameEngineState now projects the two raw timer fields aliased to the embedded Script object: Game +0x10 = Script +0x0C (timer flags), and Game +0x14 = Script +0x10 (timer value). Both are optional/unknown by default and travel in GameEngineGlobalsSnapshot. They remain distinct from Game +0xA744 logical-turn countdown and Game +0xA7F8 displayed turn count.

The process-9 shell constructs `TurnEndFuncScriptRawFields` only from engine-owned +0x10/+0x14 values. The maximum is not supplied by a host: `core/game/game_script_timer_pass.hpp` owns `kNativeScriptTimerMaximum = 0x001340CA`, recovered from the paired ARMv6/ARMv7 getters below. The helper accepts only timer flags and the current value. `GamePlayProcess9Host` no longer exposes a `scriptTimerMaximum()` callback, and TurnEnd no longer has an `unknown_script_timer_maximum` failure state.

When the timer is on, the portable transition validates the raw timer value before the countdown can mutate. At the tail, if EventCheck(5) is requested, TurnEndBridge stores the new Game +0x14 in engine state, calls the host write operation, then the coordinator invokes EventCheck(5,0,0,0). Timer-off leaves an unknown value unknown.

CI run [48800023379](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48800023379) passed exact source/test SHA `4da96e1ecdd136f24dcdb67fb0375424810c6c64`: native 388 groups (GameEngineRuntime 25; MapRouteRuntime 118; TurnEnd/countdown 12; GameScriptTimerPass 7), Python 52/52, SDL3 CTest 3/3.



## 21. Script::getTimerMax is a paired-slice constant

The original universal Mach-O was extracted from the Library source archive and disassembled as separate ARMv6/ARMv7 thin slices. The `Script::getTimerMax() const` symbol is present in both:

| Slice | Getter address | Instruction | Literal address |
|---|---:|---|---:|
| ARMv7 | `0x6DA50` | `ldr r0, [pc] ; bx lr` | `0x6DA58` |
| ARMv6 | `0x6F24C` | `ldr r0, [pc] ; bx lr` | `0x6F254` |

Both literal words are byte-identical: `CA 40 13 00`, little-endian `int32 = 0x001340CA = 1,261,770`. The getter does not dereference `this`, inspect Script/Game fields, call another method or branch. It returns this constant unconditionally.

The paired TurnEndFunc callers confirm it is used only on the count-up branch after incrementing Game +0x14 and before the signed `incremented > getTimerMax()` comparison: ARMv7 call at `0x2591C`; ARMv6 call at `0x26770`. The count-down branch bypasses the getter and clamps negative results at zero. The runtime now implements this as `kNativeScriptTimerMaximum = 0x001340CA` in `game_script_timer_pass.hpp`; the host getter and optional maximum input have been removed.

This closes the getter implementation and ARM slice parity question. It does not create a live Script object, event queue or EventCtrl owner.

## 22. Native Script timer maximum is wired into the engine — implemented and CI verified

`game_script_timer_pass.hpp` now defines `kNativeScriptTimerMaximum = 0x001340CA` (1,261,770) and `advanceGameScriptTimerPass()` takes only the raw flag byte and current timer value. The count-up branch increments with native signed 32-bit wrap, then clamps only when the incremented value is strictly greater than this constant; count-down still decrements and clamps at zero.

`TurnEndFuncScriptRawFields` now contains only optional Script flags and value. The `unknown_script_timer_maximum` status and maximum preflight are removed. `GamePlayProcess9Host::scriptTimerMaximum()` is removed; Process9 no longer asks an injected service for a value already proven to be a native constant.

Seven GameScriptTimerPass groups include the paired-slice literal parity and exact maximum boundary tests. GameEngineRuntime runs the count-up path for both ARMv6 and ARMv7 labels at `max-1` and `max`, checking that `max-1` increments to the maximum without clamp and `max` increments beyond it then clamps to the same maximum. CI [48800023379](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48800023379) passed exact source/test SHA `4da96e1ecdd136f24dcdb67fb0375424810c6c64`: 388 native groups, Python 52/52, SDL3 CTest 3/3.

**Still open:** the live Script event queue and EventCtrl scheduling owner remain unconnected. The constant implementation does not register Process9 or claim a playable runtime.

## 11. GameStart(bool) callers and the exact +0xA744 reset/restore precedence

The direct-reference census contains eleven calls to GameStart in each executable slice. The bool is the low byte of r1; the callsites divide into ten false calls and one true call:

| Caller / condition | ARMv7 callsite and argument | ARMv6 callsite and argument | +0xA744 effect after successful LoadMapData |
|---|---:|---:|---|
| retryGameStart() | 0x381A0, false | 0x39320, false | Reset to zero |
| startEpilogue() | 0x382E0, false | 0x39480, false | Reset to zero |
| updateResult() | 0x38758, false | 0x39908, false | Reset to zero |
| Initial suspendLoad() call | 0x38AE0, true | 0x39CB0, true | No write; saved value is restored later |
| suspendLoad(), saved process 0 branch | 0x393D8, false | 0x3A5A8, false | Reset to zero |
| suspendLoad(), saved process 2/3/4 branch | 0x39418, false | 0x3A5E8, false | Reset to zero |
| suspendLoad(), saved process 1 fallback | 0x394F8, false | 0x3A6C8, false | Reset to zero only on the fallback branch |
| startTutorial() | 0x39C58, false | 0x3AE60, false | Reset to zero |
| startNetworkGame(FreeModeData const&) | 0x3A080, false (r10=0) | 0x3B290, false (r10=0) | Reset to zero |
| startFreeGame(FreeModeData const&) | 0x3A37C, false | 0x3B5A4, false | Reset to zero |
| startStoryGame() | 0x3A47C, false | 0x3B6C0, false | Reset to zero |

### Suspend restore branch precedence

The initial suspendLoad() call uses true (V7 0x38AE0, V6 0x39CB0). It calls initState() and LoadMapData(true), but then skips the GameStart reset block; it does not set +0xA744 to one or zero. The suspend vector subsequently restores +0xA744 from integer entry 28, before the saved Game process is dispatched.

After that restore, some process branches deliberately restart Game state with a second GameStart(false) call and therefore replace the saved countdown with zero:

- Saved process 0 always takes the false call at V7 0x393D8 / V6 0x3A5A8, then calls GameSceneInit() and sets process 0.
- Saved processes 2, 3 or 4 take the false call at V7 0x39418 / V6 0x3A5E8, then calls GameSceneInit() and sets process 2.
- Saved process 1 first restores process 1 and calls RunStartScript(). It takes the false fallback at V7 0x394F8 / V6 0x3A6C8 only when selector Game +0xA7E4 is nonzero and the saved stage index fails the accepted range/mask check (stage index 29..36 with mask 0xBF). If selector is zero, or that stage check passes, the branch retains the restored vector-entry-28 value.
- Saved processes 7–9 and 12–17 go through the generic restore branch to process 9 and do not call this false-reset fallback. Saved process 18 remains on the Result handler path and does not become GamePlay.

This distinction is important: the resume path always begins with a true/no-write GameStart call, but the final countdown is either the saved raw entry-28 value or zero if the later process-specific fallback calls GameStart(false). Do not describe every suspend resume as preserving the saved countdown unconditionally.

### Evidence boundary

The false-only A744 store is inside the GameStart reset block after the successful LoadMapData result test. No A744 write occurs on the true branch. The 11 direct callsites above and their argument values agree between ARMv6 and ARMv7. This section classifies the direct GameStart callers and the observed suspend branches; it does not assign a semantic name to Game +0xABC0 or infer behavior for an unobserved saved-process path.


## 12. GameStart(false) reset block — complete saved-field override matrix

**Status: Confirmed from the supplied universal Mach-O in both ARMv6 and ARMv7.** Executable SHA-256: \`fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de\`. \`GameStart(bool)\` entries: ARMv7 \`0x37F10\`; ARMv6 \`0x39064\`.

### Gate and ordering

Both implementations:
1. Preserve the low byte of the bool argument.
2. Call \`initState()\`.
3. Call \`LoadMapData(true)\`.
4. Return before the reset block if \`LoadMapData\` returns zero: ARMv7 branch \`0x37F38–0x37F3C\`; ARMv6 \`0x3908C–0x39090\`.
5. If the bool is nonzero, branch around the entire reset block: ARMv7 \`0x37F40–0x37F44\`; ARMv6 \`0x39094–0x39098\`.
6. Only a successful \`GameStart(false)\` executes the stores below.

### Direct stores in the false-only block

| Game destination | False-path value | ARMv7 store / operation | ARMv6 store / operation | Suspend payload mapping |
|---|---:|---:|---:|---|
| \`+0xA7F8\` | \`0\` | \`0x37F68\` | \`0x390BC\` | element 8 |
| \`+0xA7F4\` | \`100\` | \`0x37F74\` | \`0x390C4\` | element 6 |
| \`+0xA7FC\` | \`0\` | \`0x37F8C\` | \`0x390E8\` | element 9 |
| \`+0xA800\` | \`-1\` | \`0x37F98\` | \`0x390E4\` | element 14 |
| \`+0xA744\` | \`0\` | \`0x37FA0\` | \`0x390F4\` | element 28 |
| \`+0xA808[0]\` | \`0\` | \`0x37FD4\` | \`0x39128\` | element 16 |
| \`+0xA808[1]\` | \`0\` | \`0x37FD0\` | \`0x39124\` | element 17 |
| \`+0xA810[0..3]\` | all \`false\` | \`std::fill<bool>\` call \`0x37FF0\` | call \`0x39144\` | elements 19–22 |
| \`+0xA814[0..4]\` | all \`0\` | \`std::fill<int>\` call \`0x38008\` | call \`0x3915C\` | elements 23–27 |
| \`+0xA850\` | \`-1\` | \`0x3801C\` | \`0x39170\` | element 10 |

The byte/word values in the table are the retained low-byte argument; in the false path that argument is zero. The two A808 stores are obtained through separate \`boost::array<int,2>::operator[]\` calls. Index 0 is stored at ARMv7 \`0x37FD4\` / ARMv6 \`0x39128\`; index 1 at ARMv7 \`0x37FD0\` / ARMv6 \`0x39124\`.

Two additional tail stores are present in the same reset block but are not assigned source-level meanings here and are not part of the listed outer suspend-vector Game scalar prefix: raw \`Game +0xAC3C = low-byte argument\` (ARMv7 \`0x37FE4\`; ARMv6 \`0x39138\`) and \`Game +0xAC40 = 60\` (ARMv7 \`0x37FD8\`; ARMv6 \`0x3912C\`). Keep these as raw offsets; do not label them timer values from the literal 60 alone.

### Saved-process paths that execute the override after vector restoration

The suspend loader's order is:
- Restore \`Game +0xA7E0\` and process \`+0xA844\`, clear \`+0xA84C\`, then call \`GameStart(true)\`.
- After that call, restore saved scalar elements 4–10, then the remaining Game-owned vectors/arrays, STATE_DATA, BASE_DATA, ARMY_DATA, Script and the process-dependent tail.
- Only after these restores do the following saved-process paths call \`GameStart(false)\`:

| Saved process | Condition | ARMv7 false call | ARMv6 false call | Direct follow-up |
|---|---|---:|---:|---|
| 0 | unconditional process-0 branch | \`0x393D8\` | \`0x3A5A8\` | \`GameSceneInit()\`, then \`setProcess(0)\` |
| 2, 3 or 4 | shared process-2/3/4 branch | \`0x39418\` | \`0x3A5E8\` | \`GameSceneInit()\`, then \`setProcess(2)\` |
| 1 | selector \`Game +0xA7E4 != 0\` and saved stage index fails the accepted \`29..36\` / \`0xBF\` mask test | \`0x394F8\` | \`0x3A6C8\` | \`GameSceneInit()\`, then \`setProcess(2)\` |

The accepted process-1 stage test is the same range/mask gate already documented in section 11. When selector is zero or the stage check passes, that fallback is skipped and the restored vector fields are not overwritten by this \`GameStart(false)\` call.

The process-18 Result restore branch does not call \`GameStart(false)\`. The other suspend branches have no additional direct false callsite in \`suspendLoad()\`; this is a direct-call statement, not proof that every other branch's transitive UI/helper calls leave all saved fields unchanged.

### Resulting post-restore values

For saved process 0 and saved processes 2–4, and for process 1 only when its fallback gate is taken, the successful false-path reset overwrites these previously restored words/arrays:

- \`A7F4\` (element 6) becomes 100, although the payload stored it raw.
- \`A7F8\` (element 8, displayed/logical turn counter) becomes 0.
- \`A7FC\` (element 9, raw) becomes 0.
- \`A800\` (element 14) becomes -1.
- \`A808[0..1]\` (elements 16–17) both become 0, replacing the restored two result counters.
- \`A810[0..3]\` (elements 19–22) become false.
- \`A814[0..4]\` (elements 23–27) become 0.
- \`A744\` (element 28, update-pass countdown) becomes 0.
- \`A850\` (element 10, turn-end gate) becomes -1.

This explains why the post-resume state is not simply “the saved vector restored”: the saved-process restart branches replay the full successful \`GameStart(false)\` initialization/reset path after the vector has been restored. In particular, both the displayed turn counter \`A7F8\` and the distinct update-pass countdown \`A744\` are reset together; do not conflate their clock domains.

### Scope boundary

The matrix above is the direct reset block inside \`GameStart(false)\`. That method also calls \`initState()\` and \`LoadMapData(true)\` before reaching it. Their other state/data side effects are a separate callee audit and are not declared absent by this section. Likewise, the later \`GameSceneInit()\` call clears \`A698\` as recorded in section 31 of \`GAME_SALLY_MODE_LIFECYCLE_AUDIT.md\`; it does not replace this reset matrix.


## 13. GameStart(false) callee effects — initState and LoadMapData timer overwrites

**Status: Confirmed in ARMv6 and ARMv7** from the supplied universal Mach-O (SHA-256 \`fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de\`). This section separates callee effects from the direct GameStart reset stores in section 12.

### Ordering inside GameStart

Both slices call \`initState()\`, then \`LoadMapData(true)\`, and only after a successful LoadMapData return reach the false-only direct reset block from section 12:

- \`GameStart(bool)\`: ARMv7 \`0x37F10\`; ARMv6 \`0x39064\`.
- \`initState()\`: ARMv7 \`0x1B8D4\`; ARMv6 \`0x1C544\`.
- \`LoadMapData(bool)\`: ARMv7 \`0x37A7C\`; ARMv6 \`0x38BA4\`.

This order matters on resume. The first \`GameStart(true)\` inside \`suspendLoad()\` runs before the saved Game arrays are restored; its map-load timer defaults are subsequently overwritten by the vector restore. A later saved-process \`GameStart(false)\` runs after that restore, so its callee resets can overwrite saved timers before the process is dispatched.

### initState() — raw Game byte and per-state initialization

At entry, \`initState()\` reads \`Game +0xA7E4\`. If the selector is neither 1 nor 5, it clears the byte \`Game +0xA828\`:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| selector compare against 1 | \`0x1B8E8\` | \`0x1C55C\` |
| compare against 5 if not 1 | \`0x1B8F0\` | \`0x1C560\` |
| byte-clear store to \`Game +0xA828\` | \`0x1B8FC\` | \`0x1C56C\` |
| literal offset \`0xA828\` | immediate \`movw\` at \`0x1B8F4\` | pool word \`0x1C5A0=0xA828\`, loaded at \`0x1C568\` |

It then calls \`initState(int)\` for state indices 0, 1, 2 and 3:
- ARMv7 calls/branch: \`0x1B900\`, \`0x1B90C\`, \`0x1B918\`, tail branch \`0x1B928\`.
- ARMv6: \`0x1C570\`, \`0x1C57C\`, \`0x1C588\`, tail branch \`0x1C598\`.

The \`+0xA828\` write is a byte store. Its semantic name is not assigned here; the suspend vector separately widens this byte into integer element 30. On an in-process resume, the first \`GameStart(true)\` may clear it before restoration, but the saved element is restored later. A post-restore \`GameStart(false)\` clears it again only when the current \`+0xA7E4\` selector is neither 1 nor 5.

### initState(int) does not clear the ten-word timer array

The per-state method entries are ARMv7 \`0x1B744\` and ARMv6 \`0x1C3A8\`. It directly resets STATE_DATA identity/target fields (including \`+0x04\`, \`+0x08\`, \`+0x10\`, \`+0x18\`) and derives \`+0x24\` from the Game difficulty value. Its mode-specific inventory fills end at \`STATE_DATA +0x3C\` (exclusive): the five-word \`+0x28..+0x38\` region is initialized, but the ten-word timer/effect array beginning at \`+0x3C\` is not touched by this method.

The tutorial/epilogue fill uses \`[STATE_DATA+0x28, STATE_DATA+0x3C)\`: ARMv7 fill call \`0x1B8BC\`; ARMv6 \`0x1C51C\`. The start/end addresses cover five int32 words and end exactly where the timer array begins. Story paths copy the five inventory words to the same range. No direct store by \`initState(int)\` enters \`+0x3C..+0x63\` in either slice.

### MapData::LoadMapData clears every STATE_DATA timer array

\`Game::LoadMapData(bool)\` first copies the current four-record STATE_DATA block into a stack-local \`MapData\` object, then calls \`MapData::LoadMapData(bool)\`. The callee explicitly zero-fills the ten int32 words \`STATE_DATA +0x3C..+0x60\` for each of the four state records; the end pointer is \`+0x64\`, exclusive:

| State index | ARMv7 \`std::fill<int*>\` call | ARMv6 \`std::fill<int*>\` call |
|---:|---:|---:|
| 0 | \`0x6C2A8\` | \`0x6DA74\` |
| 1 | \`0x6C2E8\` | \`0x6DABC\` |
| 2 | \`0x6C330\` | \`0x6DB04\` |
| 3 | \`0x6C380\` | \`0x6DB4C\` |

The start and end pointers are formed from the returned STATE_DATA pointer with offsets \`+0x3C\` and \`+0x64\`. Each fill covers \`0x28\` bytes: all ten timer/effect values \`[0..9]\`. The loader separately clears the eight base-type counters at \`+0x64..+0x83\`; those are not part of the timer array and are rebuilt from the loaded base records.

The subsequent STATE_DATA accesses in this map loader set map-provided head-base values at \`+0x04\` and increment the base-type counters at \`+0x64\`. They do not repopulate \`+0x3C..+0x63\`; those ten words remain zero at the end of the loader.

### BASE_DATA +0x30 Shield duration is reset for all 100 records

The same \`MapData::LoadMapData(bool)\` loop explicitly writes zero to each BASE_DATA row's \`+0x30\` member:

- ARMv7 direct store: \`0x6CC3C\`.
- ARMv6 direct store: \`0x6E400\`.

The loop covers the 100 BASE_DATA records. The field is the per-base Shield duration (see \`MAP_RECORD_NOTES.md\`, section “BASE_DATA +0x30 — Shield duration, presentation, and combat gate”). Do not confuse this row member with the separate \`MapData object +0x30\` header byte, which the Game wrapper copies to \`Game +0xA404\`.

### Full-array copyback and post-restore result

The Game wrapper copies the arrays back from the local MapData object after its loader returns:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| initial Game STATE_DATA → local MapData copy, \`0x2B0\` bytes | \`0x37BBC\` | \`0x38CE4\` |
| call \`MapData::LoadMapData(true)\` | \`0x37BDC\` | \`0x38D04\` |
| copy 100 BASE_DATA rows, \`0x4650\` bytes | \`0x37C0C\` | \`0x38D34\` |
| copy four STATE_DATA rows, \`0x2B0\` bytes | \`0x37C1C\` | \`0x38D44\` |
| call \`Game::initBase()\` after copyback | \`0x37C88\` | \`0x38DB0\` |

Therefore the cleared \`STATE_DATA +0x3C..+0x63\` timer arrays and \`BASE_DATA +0x30\` Shield durations are copied into the live Game arrays. The subsequent \`initBase()\` body has no direct stores to those timer fields; this bounded finding does not make a claim about every possible transitive helper.

For saved process 0, saved processes 2–4, and the conditional saved-process-1 fallback that call the second \`GameStart(false)\` after vector restoration, the resulting post-restore changes are:

- all four \`STATE_DATA +0x3C[0..9]\` arrays become ten zeros each;
- all 100 \`BASE_DATA +0x30\` Shield durations become zero;
- \`Game +0xA828\` becomes zero only when \`Game +0xA7E4\` is neither 1 nor 5;
- then the independent direct reset matrix in section 12 overwrites its listed Game fields.

For the initial \`GameStart(true)\` before suspend vector restoration, these same callee resets occur too, but the later STATE_DATA/BASE_DATA restore replaces them with saved values. Saved process 18 and saved process 1 when its false fallback is skipped do not take this second false-path overwrite. This describes this GameStart/MapData chain only; later process-specific handlers may perform their own writes.


## 14. Saved process 1 and process 18 — RunStartScript and Result-restore side effects

**Status: Confirmed in both ARMv6 and ARMv7 slices** from universal Mach-O SHA-256 \`fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de\`. This section is restricted to the process-1 \`RunStartScript()\` pass-through and the process-18 Result branch inside \`suspendLoad()\`; it does not broaden into other saved-process paths.

### Saved process 1 — RunStartScript is Script-local, not a Game timer reset

The process-1 branch sets process 1 and calls the embedded Script object's \`RunStartScript()\`:
- ARMv7 callsite: \`suspendLoad 0x394AC\`.
- ARMv6 callsite: \`suspendLoad 0x3A67C\`.
- Function entries: ARMv7 \`0x70CD0\`; ARMv6 \`0x724FC\`.

The method body:
1. Reads \`Script +0x118\` and compares it with -1 (ARMv7 \`0x70CD8/0x70CE0\`; ARMv6 \`0x72504/0x7250C\`).
2. If not -1, calls \`ReserveScript(id)\` (ARMv7 \`0x70CE8\`; ARMv6 \`0x72514\`).
3. Writes -1 back to \`Script +0x118\` (ARMv7 \`0x70CF0\`; ARMv6 \`0x7251C\`).
4. Writes byte 1 to \`Script +0xB48\` (ARMv7 \`0x70CFC\`; ARMv6 \`0x72524\`).

No direct store in this method targets \`Game +0xA744\`, \`+0xA7F4\`, \`+0xA7F8\`, \`+0xA7FC\`, \`+0xA800\`, \`+0xA808\`, \`+0xA810\`, \`+0xA814\`, \`+0xA828\`, \`+0xA850\`, any \`STATE_DATA +0x3C..+0x63\` word, or \`BASE_DATA +0x30\`. The two direct writes above are relative to the embedded Script object. This negative finding is limited to \`RunStartScript()\` itself; it does not claim the transitive implementation of \`ReserveScript()\` has been exhaustively audited for unrelated effects.

After \`RunStartScript()\`, process 1 checks \`Game +0xA7E4\`. When it is zero, the false-GameStart fallback is skipped. When nonzero, the stage index \`Game +0xA7E0\` is checked against 29..36 and mask \`0xBF\`; a failed check calls \`GameStart(false)\` at ARMv7 \`0x394F8\` / ARMv6 \`0x3A6C8\`, then \`GameSceneInit()\`. That fallback does overwrite the fields already mapped in sections 12–13. A passing stage check retains the restored saved fields through this process-1 branch, apart from the Script-local RunStartScript stores.

### Saved process 18 — Result path and Game-owned writes

The process-18 branch is selected from saved \`Game +0xA844 == 18\` (comparison ARMv7 \`0x392B0–0x392B4\`; ARMv6 \`0x3A480–0x3A484\`). Its ordered calls are:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| \`Script::RunStartScript()\` call | \`0x392BC\` | \`0x3A48C\` |
| \`Result::setPreSuspendSaveData(int*)\` call | \`0x392D4\` | \`0x3A4A4\` |
| \`Game::toResultScene()\` call | \`0x392DC\` | \`0x3A4AC\` |
| \`Result::setSuspendSaveData(int*)\` call | \`0x392EC\` | \`0x3A4BC\` |

\`Game::toResultScene()\` entries are ARMv7 \`0x34AB4\` and ARMv6 \`0x35BA0\`. Its relevant direct Game accesses are:

- It writes a full zero word to raw \`Game +0xA87C\`: ARMv7 \`0x34B1C\`; ARMv6 \`0x35C0C\` (the ARMv6 literal-pool word at \`0x35E64\` is \`0xA87C\`). Keep A87C distinct from the timer fields listed here.
- It reads \`Game +0xA7FC\` for the Result arithmetic, without writing A7FC: ARMv7 load \`0x34C40\`; ARMv6 load \`0x35D2C\`. This confirms that the saved raw A7FC value is consumed in the Result path; it is not reset by \`toResultScene()\`.
- It reads \`Game +0xA7E4\` and compares with zero: ARMv7 \`0x34C80/0x34C84\`; ARMv6 \`0x35D6C/0x35D70\`. Only when this selector is zero does it write a computed value into the ten-word Game array \`+0xA854[Game +0xA7E0]\`: map-index read ARMv7 \`0x34C98\` / ARMv6 \`0x35D84\`; indexed store ARMv7 \`0x34CA4\` / ARMv6 \`0x35D90\`. This is a separate Game-owned array update, not one of the STATE_DATA timer slots or BASE_DATA Shield duration.
- It sets process 18 at ARMv7 \`0x34CB8\` / ARMv6 \`0x35DA4\`, then calls \`Result::show(...)\` at ARMv7 \`0x34D58\` / ARMv6 \`0x35E38\`.

Within the \`toResultScene()\` body there is no direct store to \`Game +0xA744\`, \`+0xA7F4\`, \`+0xA7F8\`, \`+0xA7FC\`, \`+0xA800\`, \`+0xA808\`, \`+0xA810\`, \`+0xA814\`, \`+0xA828\`, or \`+0xA850\`; no write to \`STATE_DATA +0x3C..+0x63\); and no write to \`BASE_DATA +0x30\`. The one A7FC access is a read. The confirmed non-timer writes are A87C and the conditional A854 array element described above.

The two Result setters operate on the separate \`Scene::Result\` object, not the Game/STATE_DATA/BASE_DATA timer storage:
- \`setPreSuspendSaveData(int*)\` copies the first int32 input to \`Result +0xC74\`: ARMv7 load/store \`0x5018C/0x50190\`; ARMv6 \`0x514B8/0x514BC\`.
- \`setSuspendSaveData(int*)\` normalizes input word 0 into byte \`Result +0xC94\` (ARMv7 \`0x5019C–0x501A8\`; ARMv6 \`0x514C8–0x514D4\`). If input word 1 is nonzero it sets Result bytes \`+0xC80\`, \`+0xC88\`, and \`+0xC89\` to 1 (ARMv7 \`0x501B8/0x501BC/0x501C0\`; ARMv6 \`0x514E4/0x514E8/0x514EC\`); the zero branch does not clear those three bytes. Input word 2 becomes normalized byte \`Result +0xC9C\` (ARMv7 \`0x501D0\`; ARMv6 \`0x514FC\`).

### Post-restore conclusion for these two branches

- Process 1 with a passing stage gate: \`RunStartScript()\` changes Script-local fields only; it does not directly reset the saved Game/STATE_DATA/BASE_DATA timer fields. The false fallback, when taken, remains governed by sections 12–13.
- Process 18: the Result setters update Result-owned fields. \`toResultScene()\` preserves the saved raw \`Game +0xA7FC\` for its calculation and does not directly change the saved timer fields from sections 12–13. It does normalize raw \`Game +0xA87C\` to zero and conditionally updates \`Game +0xA854[mapIndex]\`; neither is a timer slot covered by the preceding reset matrix.
- The initial \`GameStart(true)\` and the later vector restore ordering remain as recorded in suspend sections 9–10. This section does not claim that every possible transitive helper called by Result presentation is free of unrelated Game effects.


## 15. Generic saved-process restore — process 7–9 / 12–17 rehydrates effects without resetting their timers

**Status: Confirmed in both ARMv6 and ARMv7** from the supplied universal Mach-O (SHA-256 \`fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de\`). The branch IDs are selected from saved \`Game +0xA844\`; this section is limited to process values 7, 8, 9 and 12–17 and the Game/STATE_DATA/BASE_DATA timer fields tracked in sections 12–14.

### Dispatch to the shared generic restore body

The saved process selector is loaded and range-checked against 21, then used by a branch table:
- ARMv7 selector load/compare/table dispatch: \`0x39360/0x39364/0x39368\`. Table entries for IDs 7, 8, 9 are \`0x3938C/0x39390/0x39394\`; IDs 12–17 are \`0x393A0/0x393A4/0x393A8/0x393AC/0x393B0/0x393B4\`. Every one branches to shared body \`0x39624\`.
- ARMv6 selector load/compare/table dispatch: \`0x3A530/0x3A534/0x3A538\`. Table entries for IDs 7, 8, 9 are \`0x3A55C/0x3A560/0x3A564\`; IDs 12–17 are \`0x3A570/0x3A574/0x3A578/0x3A57C/0x3A580/0x3A584\`. Every one branches to shared body \`0x3A82C\`.

### Shared body and process transition

- The branch invokes embedded \`Script::RunStartScript()\`: ARMv7 \`0x39630\`; ARMv6 \`0x3A838\`.
- It reads raw \`Game +0xA87C\` and compares it with 4: ARMv7 load/compare \`0x3963C/0x39640\`; ARMv6 load/compare \`0x3A844/0x3A848\`. Equality calls \`FullItemMessage::show()\` at ARMv7 \`0x39650\` / ARMv6 \`0x3A858\`; inequality calls \`Game::setDialogMode(0)\` at ARMv7 \`0x39668\` / ARMv6 \`0x3A870\`.
- It sets the active process to 9 via \`Game::setProcess(9)\`: ARMv7 call \`0x39698\`; ARMv6 \`0x3A8A0\`.
- It then reconstructs AttackAnimation entries from the restored BASE_DATA rows and their owner/attacker/target information, resolving column indices, total soldiers, scale and map points before \`AttackAnimationList::add\` / \`AttackAnimation::play\`. These writes are to the presentation list, not BASE_DATA or its timer fields.

### Hold visual reconstruction — reads STATE_DATA slot [4], no timer write

For each state index 0..3, the generic branch:
1. tests the corresponding entered-state bit in \`Game +0xA7EC\`;
2. calls \`Game::isRuinState(state)\` and skips a ruined state;
3. reads \`STATE_DATA[state].timer[4]\` (the Hold timer at \`STATE_DATA +0x3C + 4*4 = +0x4C\`);
4. only if the signed value is positive, obtains Hold positions, installs them in \`ItemEffect\`, and calls \`ItemEffect::playHold()\`.

| State | Entered-bit test V7 / V6 | \`isRuinState\` V7 / V6 | timer[4] load V7 / V6 | positive branch V7 / V6 |
|---:|---|---|---|---|
| 0 | \`0x397C0\` / \`0x3A9C8\`, mask 1 | \`0x397D0\` / \`0x3A9D8\` | \`0x397EC\` / \`0x3A9F4\` | \`0x397F0\` / \`0x3A9F8\` |
| 1 | \`0x39864\` / \`0x3AA6C\`, mask 2 | \`0x39870\` / \`0x3AA78\` | \`0x3988C\` / \`0x3AA94\` | \`0x39890\` / \`0x3AA98\` |
| 2 | \`0x39904\` / \`0x3AB0C\`, mask 4 | \`0x39910\` / \`0x3AB18\` | \`0x3992C\` / \`0x3AB34\` | \`0x39930\` / \`0x3AB38\` |
| 3 | \`0x399A4\` / \`0x3ABAC\`, mask 8 | \`0x399B4\` / \`0x3ABBC\` | \`0x39AD4\` / \`0x3ACDC\` | \`0x39AD8\` / \`0x3ACE0\` |

The per-state \`getHoldPositions()\` calls are ARMv7 \`0x39810\`, \`0x398B0\`, \`0x39950\`, \`0x399E4\`; ARMv6 \`0x3AA18\`, \`0x3AAB8\`, \`0x3AB58\`, \`0x3ABEC\`. They feed the returned local position vector to \`ItemEffect::setHoldPositions()\` and \`playHold()\`; they do not store back to the STATE_DATA timer array.

The helper entries are ARMv7 \`Game::getHoldPositions() const = 0x1C9B4\`; ARMv6 \`0x1D648\`. Its scan reads the relevant state Hold timer for army owners and appends calculated positions to a local vector. The helper does not mutate the source STATE_DATA timer or ARMY_DATA records.

### Shield visual reconstruction — reads BASE_DATA +0x30, no timer write

After the four Hold checks, the generic body calls \`Game::getShieldPositions() const\`:
- ARMv7 call \`0x39A24\`; ARMv6 call \`0x3AC2C\`.
- It checks whether the returned local vector is empty (V7 \`0x39A2C\`; V6 \`0x3AC34\`).
- If non-empty, it calls \`ItemEffect::setShieldPositions()\` (V7 \`0x39A58\`; V6 \`0x3AC60\`) and \`ItemEffect::playShield()\` (V7 \`0x39A60\`; V6 \`0x3AC68\`).

Helper entries: ARMv7 \`Game::getShieldPositions() const = 0x1CCBC\`; ARMv6 \`0x1D950\`. The helper walks the 100 BASE_DATA records, tests each signed \`BASE_DATA +0x30\` duration against zero, and appends that base's map position to a local vector only for positive durations. It does not write the BASE_DATA duration, owner, type, soldier or dispatch fields.

### Timer-field write classification and relation to sections 12–14

In the shared generic restore body, the tracked timer state is consumed but not reset:
- It reads \`STATE_DATA +0x3C[4]\` for each of the four states; it does not store any value to \`STATE_DATA +0x3C..+0x63\`.
- Through \`getShieldPositions()\`, it reads \`BASE_DATA +0x30\` over the 100 rows; it does not store to \`BASE_DATA +0x30\`.
- The generic body contains no direct store to the tracked Game fields \`+0xA744\`, \`+0xA7F4\`, \`+0xA7F8\`, \`+0xA7FC\`, \`+0xA800\`, \`+0xA808\`, \`+0xA810\`, \`+0xA814\`, \`+0xA828\`, or \`+0xA850\`. It reads \`+0xA87C\` for the FullItemMessage/dialog choice and \`+0xA7EC\` for entered-state tests, then sets process 9.
- Presentation-list and ItemEffect operations update their separate visual objects; the timer source values remain unchanged by the operations identified above.

Consequently, a saved process 7–9 or 12–17 reaches the visual reconstruction using its restored Hold/Shield timer data. This differs from saved process 0, processes 2–4 and the process-1 fallback: those paths take \`GameStart(false)\), whose \`LoadMapData\` callee resets the timer arrays and Shield durations before this kind of gameplay restoration can occur (sections 12–13). Process 1 with a passing stage gate and process 18 remain separately classified in section 14.

This is a bounded direct/callee audit of the restore block and the two position helpers named above. It does not claim that every transitive UI/audio helper in the branch is globally free of unrelated Game writes.


## 16. Remaining explicit saved-process branches — BaseSelect, GameOver, Ending and Congraturation

**Status: Confirmed in both ARMv6 and ARMv7** from the supplied universal Mach-O (SHA-256 \`fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de\`). Scope: saved-process IDs 5, 6, 10, 11, 19, 20 and 21 and their direct Game dispatch/callee bodies, restricted to Game/STATE_DATA/BASE_DATA timer fields in sections 12–15.

### Switch-table IDs and branch routing

| Saved process | ARMv7 switch entry → target | ARMv6 switch entry → target | Resulting route |
|---:|---|---|---|
| 5 | \`0x39384 → 0x39528\` | \`0x3A554 → 0x3A6F8\` | RunStartScript, BaseSelectInfo, process 5 |
| 6 | \`0x39388 → 0x39528\` | \`0x3A558 → 0x3A6F8\` | Same shared BaseSelectInfo route |
| 10 | \`0x39398 → 0x39560\` | \`0x3A568 → 0x3A730\` | Compare A850/A7E8; Result or GameOver |
| 11 | \`0x3939C → 0x39560\` | \`0x3A56C → 0x3A730\` | Same shared Result/GameOver route |
| 19 | \`0x393BC → 0x395B4\` | \`0x3A58C → 0x3A7BC\` | Direct GameOver route |
| 20 | \`0x393C0 → 0x395C8\` | \`0x3A590 → 0x3A7D0\` | Ending route |
| 21 | \`0x393C4 → 0x395E8\` | \`0x3A594 → 0x3A7F0\` | Congraturation route |

Process 18 is separate and remains covered by section 14; it is not grouped into these remaining switch-table branches.

### Processes 5 and 6 — Script start and BaseSelectInfo

The shared branch calls:
- \`Script::RunStartScript()\`: ARMv7 \`0x39534\`; ARMv6 \`0x3A704\`.
- \`Game::setProcess(5)\`: ARMv7 \`0x39540\`; ARMv6 \`0x3A710\`.
- \`BaseSelectInfo::show()\`: ARMv7 \`0x39550\`; ARMv6 \`0x3A720\`.
- It selects BGM 3 through the common manager tail (ARMv7 sets the argument at \`0x39558\`, then branches to \`0x3961C\`; ARMv6 sets it at \`0x3A728\`, then branches to \`0x3A824\`).

The shared dispatch block itself has no direct stores to the tracked Game timer/reset fields, STATE_DATA \`+0x3C..+0x63\`, or BASE_DATA \`+0x30\`. The Script-local effects of RunStartScript are already classified in section 14. This statement does not extend to an unbounded transitive audit of the BaseSelectInfo presentation method.

### Processes 10 and 11 — Result versus GameOver gate

The shared branch compares \`Game +0xA850\` against \`Game +0xA7E8\`:
- ARMv7 loads A850 at \`0x3956C\`, A7E8 at \`0x39570\`, compares at \`0x39574\`; mismatch branches to the GameOver path at \`0x395B4\`. Equality calls \`toResultScene()\` at \`0x39584\`.
- ARMv6 loads the same two fields at \`0x3A73C/0x3A740\`, compares at \`0x3A744\`; mismatch branches to \`0x3A7BC\`. Equality calls \`toResultScene()\` at \`0x3A754\`.

The equal branch is the previously documented Result path (section 14): it reads A7FC for the Result calculation, clears A87C, and can update A854[mapIndex], but does not directly rewrite the tracked timer fields. The mismatch branch enters the GameOver helper below.

### Process 19 and the GameOver helper

Process 19 directly selects \`toGameOverScene()\` (ARMv7 call \`0x395C0\`; ARMv6 call \`0x3A7C8\`). The same helper is reached by the mismatch branch for processes 10 and 11.

- Function entry: ARMv7 \`0x1512C\`; ARMv6 \`0x15BF8\`.
- It calls \`Game::setProcess(19)\`: ARMv7 \`0x1513C\`; ARMv6 \`0x15C08\`.
- It reads \`Game +0xA7E4\` and \`Game +0xA7E0\`, then calls \`GameOver::show(mode, mapIndex)\`: ARMv7 \`0x15158\`; ARMv6 \`0x15C24\`.

The helper body has no direct write to the Game fields tracked in sections 12–13, no STATE_DATA timer-array write, and no BASE_DATA \`+0x30\` write. The presentation work is delegated to the separate GameOver object.

### Process 20 and the Ending helper

Process 20 calls \`playBgm(9)\` then \`Game::toEndingProcess()\`: ARMv7 calls at \`0x395D8/0x395E0\`; ARMv6 at \`0x3A7D8/0x3A7E8\`.

- Function entry: ARMv7 \`0x1466C\`; ARMv6 \`0x1510C\`.
- Calls \`Game::setDialogMode(0)\`: ARMv7 \`0x1467C\`; ARMv6 \`0x1511C\`.
- Calls \`Game::setProcess(20)\`: ARMv7 \`0x14688\`; ARMv6 \`0x15128\`.
- Calls \`Ending::show()\`: ARMv7 \`0x14694\`; ARMv6 \`0x15134\`.

The helper body contains no direct writes to the tracked Game timer/reset fields, STATE_DATA timer arrays, or BASE_DATA \`+0x30\`. Do not infer a timer reset from the transition to the Ending presentation.

### Process 21 and Congraturation presentation

Process 21 calls \`Game::setProcess(21)\` (ARMv7 \`0x395F8\`; ARMv6 \`0x3A800\`), then \`Congraturation::show(array)\` (ARMv7 \`0x39610\`; ARMv6 \`0x3A818\`) and selects BGM 1 through the manager tail (V7 \`0x3961C\`; V6 \`0x3A824\`).

The dispatch arm itself contains no direct writes to the tracked Game timer/reset fields, STATE_DATA timer arrays, or BASE_DATA \`+0x30\`. Its Congraturation call consumes a separate ten-int presentation array; the body of that presentation object is not included in this bounded timer-write census.

### Resulting timer-write classification

For IDs 5, 6, 10, 11, 19, 20 and 21, the direct dispatch instructions do not rewrite the saved timer fields from sections 12–15. The only fork with a timer-relevant alternate path is processes 10/11: the equality route delegates to the Result behavior already classified in section 14; the mismatch route enters GameOver, whose Game body sets the process and shows GameOver without writing those timer fields. Processes 5/6 and 19–21 take their respective presentation routes without a direct Game/STATE_DATA/BASE_DATA timer reset in the inspected dispatch/callee bodies.

This finding is bounded to the direct dispatch and the named Game transition helpers. It does not assert that every transitive presentation/UI callback is free of unrelated state writes.


## 17. BaseSelectInfo, GameOver, Ending and Congraturation presentation callees — timer writes excluded

**Status: Confirmed in both ARMv6 and ARMv7** from universal Mach-O SHA-256 \`fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de\`. This is a bounded body-level audit of the four presentation callees dispatched by saved-process IDs in section 16. It classifies each direct store by receiver object; it does not claim that every transitive rendering/resource method is globally free of Game effects.

### BaseSelectInfo::show()

- Function entries: ARMv7 \`0xAE1E8\`; ARMv6 \`0xAFC28\`.
- Its only direct member store is byte zero to \`BaseSelectInfo +0x5C\`: ARMv7 \`0xAE1F8\`; ARMv6 \`0xAFC38\`.
- It calls \`Text::getSystemText()\` (V7 \`0xAE204\`; V6 \`0xAFC44\`), then \`TextWindow::show()\` on the embedded window at \`this + 4\` (V7 \`0xAE214\`; V6 \`0xAFC54\`).
- The receiver is the BaseSelectInfo object, not Scene::Game. No Game/STATE_DATA/BASE_DATA timer source or destination is addressed directly by this body.

### GameOver::show(int,int)

- Function entries: ARMv7 \`0xBF684\`; ARMv6 \`0xC1190\`.
- Direct member initialization writes to the GameOver receiver:
  - bytes \`this+0x630=0\`, \`+0x04=0\`, \`+0xE8=0\`, \`+0x628=0\`;
  - words \`this+0x62C=0\`, \`+0x624=0\`;
  - arguments to \`this+0x61C\` and \`this+0x620\`;
  - byte \`this+0x629=1\`.
- ARMv7 stores are at \`0xBF694/0xBF698/0xBF69C/0xBF6A0/0xBF6A4/0xBF6A8/0xBF6AC/0xBF6B4/0xBF6BC\`; ARMv6 at \`0xC11A8/0xC11AC/0xC11B0/0xC11B4/0xC11B8/0xC11BC/0xC11C4/0xC11A0/0xC11C8\`.
- It then calls its own createTexture/createButton/createGeneral methods and requests BGM 6: V7 \`0xBF6C4/0xBF6CC/0xBF6DC/0xBF6E8\`; V6 \`0xC11D0/0xC11D8/0xC11E8/0xC11F4\`.
- All listed offsets are relative to the GameOver receiver in r0. None is a Scene::Game, STATE_DATA or BASE_DATA pointer. The helper does not directly write the tracked timer fields.

### Ending::show()

- Function entries: ARMv7 \`0xCF0A4\`; ARMv6 \`0xD0CF4\`.
- It initializes the Ending receiver fields:
  - byte \`this+0x71=0\`;
  - word \`this+0x58\` from its literal-loaded local value (kept raw; no semantic timer name inferred);
  - byte \`this+0x68=0\`;
  - word \`this+0x5C=1.0f\`;
  - words \`this+0x60=0\`, \`this+0x64=0\`;
  - byte \`this+0x69=0\`;
  - word \`this+0x6C=0\`.
- ARMv7 stores: \`0xCF0B8/0xCF0BC/0xCF0C0/0xCF0C4/0xCF0CC/0xCF0D0/0xCF0D4/0xCF0D8\`; ARMv6: \`0xD0D10/0xD0D0C/0xD0D14/0xD0D18/0xD0D20/0xD0D1C/0xD0D24/0xD0D28\`.
- It calls \`Ending::loadText()\` and \`Ending::loadGradationBoard()\`: V7 \`0xCF0E0/0xCF0EC\`; V6 \`0xD0D30/0xD0D3C\`.
- These are Ending object fields in the incoming \`this\` pointer. They are not writes to Game timer fields, STATE_DATA timer arrays or BASE_DATA Shield duration.

### Congraturation::show(array<int,10> const&) and calcTotalRank()

- Show entries: ARMv7 \`0xCF34C\`; ARMv6 \`0xD0FA8\`.
- The method copies exactly ten input int32 values into its own object starting at \`this+0x860\` (40 bytes): V7 \`0xCF35C..0xCF37C\`; V6 \`0xD0FB8..0xD0FD8\`.
- It calls \`calcTotalRank() const\`: V7 \`0xCF384\`; V6 \`0xD0FE0\`. That helper accumulates only the ten words in \`this+0x860..+0x888\`, divides by ten and takes ceil: V7 entry \`0xCF29C\`; V6 \`0xD0EF4\`. Its input range and output calculation remain within the Congraturation object.
- It initializes its own rank/presentation fields: \`this+0x88C=0\`, \`this+0x890=-1\`, \`this+0x888=calcTotalRank()\`, and float \`1.0\` at \`this+0x894\`. V7 stores at \`0xCF394/0xCF398/0xCF39C/0xCF3AC\`; V6 at \`0xD0FF0/0xD0FF4/0xD0FF8/0xD1008\`.
- It then calls \`Congraturation::createTexture()\`: V7 \`0xCF3B4\`; V6 \`0xD1010\`.
- These operations consume the 10-int presentation array and write only the Congraturation object. No Game/STATE_DATA/BASE_DATA timer member is accessed as a destination in this show/calcTotalRank path.

### Combined timer-field result

For all four inspected presentation bodies:
- no direct store targets \`Game +0xA744\`, \`+0xA7F4\`, \`+0xA7F8\`, \`+0xA7FC\`, \`+0xA800\`, \`+0xA808\`, \`+0xA810\`, \`+0xA814\`, \`+0xA828\`, or \`+0xA850\`;
- no store targets any \`STATE_DATA +0x3C..+0x63\` timer slot;
- no store targets \`BASE_DATA +0x30\` Shield duration;
- the observed writes are receiver-relative presentation object state, plus the Congraturation-owned copy of its ten-int input array.

This closes the specifically requested presentation-callee boundary for timer persistence. It is not a blanket claim about every transitive texture, TextWindow, button, audio or manager callback.
