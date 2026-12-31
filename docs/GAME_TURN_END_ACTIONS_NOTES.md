# Native logical turn-end actions and timed special bases

This note records the work performed by `Scene::Game::turnEnd()` at a logical turn boundary, followed by its three unconditional special-base processors. It is an ARMv6/ARMv7 trace. Keep this function distinct from `TurnEndFunc()`, which only advances the +0xA744 update-pass countdown and decides when this routine is called.

## 1. Entry order and the Game +0xA850 gate

| Function / operation | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Scene::Game::turnEnd()` | `0x1D4D8` | `0x1E178` |
| `playSe(3)` | `0x1D534` | `0x1E1D4` |
| `EventCheck(4,1,0,0)` | `0x1D550` | `0x1E1F0` |
| Increment `Game +0xA7F8` | `0x1D564–0x1D570` | `0x1E204–0x1E210` |
| Test `Game +0xA850 == -1` | `0x1D560–0x1D574` | `0x1E1F8–0x1E214` |

At entry, turnEnd:
1. plays sound effect 3;
2. calls `EventCheck(4,1,0,0)`;
3. increments `Game +0xA7F8` by one;
4. tests the raw integer at `Game +0xA850`.

The four arguments are established from the call setup in both executable slices:

- ARMv7 call at `0x1D550`: `r1=4`, `r2=1`, `r3=0`, and the fourth stack argument is 0.
- ARMv6 call at `0x1E1F0`: the same argument values.
- The Game wrapper forwards them unchanged to the embedded Script object: ARMv7 `Scene::Game::EventCheck` at `0x14758`, ARMv6 at `0x15200`; both add 4 to the Game pointer and call `Script::EventCheck`.

This is a **type-4 Extra Event check**, not type 0. `Script::EventCheck` first searches from event index 0 for an appearing record whose signed byte +1 is 4 and signed byte +18 is 1. It then dispatches type 4 to `CheckExtraEvent` (ARMv7 `0x6F86C`, ARMv6 `0x7109C`) with selector 1. Selector 1 reads a signed BE16 value at descriptor offsets +19..+20 using `FileManager::GetBuffTo2Byte`; it returns true immediately for sentinel `0x270F`, otherwise it requires equality with `Scene::Game::getTurnCount()`, which reads `Game +0xA7F8`. The third EventCheck argument, 0, is not read by this selector-1 branch. Because this occurs before `turnEnd()` increments +0xA7F8, the comparison uses the pre-increment displayed turn count. A passing event is reserved with `ReserveScript` only when `Game::hasWinner()` is false. The reserve function first places the event index in the first free slot of the 16-entry queue at Script +0xC8; this call reserves an event for later EventCtrl processing rather than executing the body inline.

A concrete bundled match exists in the fixed map.dat selector-2 section 11 (zero-based index 10), event index 5. Its descriptor is type 4, immediately appearing, byte +18 = 1, and signed BE16 +19..+20 = 0, so it matches EventCheck(4,1,0,0) at displayed turn count zero when no winner exists. The same predicate occurs in the corresponding section 11 records of trial_map.dat and tgs2009_map.dat. Its descriptor and nested commands are documented in MAP_EVENT_NOTES.md. This is static content/dispatch agreement, not a live runtime capture or proof that this fixed selector-2 resource is reached by the ordinary Story selector-0 path.

Only when `Game +0xA850 == -1` does it enter the four-state loop that processes Bomb and Field HQ state. If the field is not -1, that state loop and its BombAnimation handoff are skipped. The routine still reaches the final special-base calls in section 4.

Do not assign a semantic name to +0xA850 from this gate alone. It is also checked by `updateComputer()` before its parameterless `ComputerUseItem()` path (see [BATTLE_RNG_STREAM_NOTES.md](BATTLE_RNG_STREAM_NOTES.md)); its broader meaning is not established by these consumers.

## 2. Entered-state processing: Bomb and Field HQ

When the +0xA850 gate passes, turnEnd visits STATE_DATA slots 0, 1, 2, and 3. A state is processed only when its bit is set in `Game +0xA7EC`.

### Bomb countdown (STATE_DATA +0x3C[7])

For each entered state:
- if `STATE_DATA +0x3C[7]` is positive, turnEnd decrements it by one;
- when the new value becomes zero, it writes -1 to the counter and reads the Bomb target BASE_DATA index from `STATE_DATA +0x08`;
- when that target index is not -1, it reads the target's position at BASE_DATA +0x84 and appends the position to a local vector;
- after the state loop, a nonempty vector starts `BombAnimation::play()` and sets the Game-wide animation flag `Game +0xA806`.

The animation setup is conditional on the target-position vector being nonempty. The later troop/army mutation is not performed by this countdown block: `updateBombItem()` handles the pending `+0x3C[7] == -1` resolution from the normal Game update path. The exact Bomb state fields and integer troop-reduction rules are in [MAP_RECORD_NOTES.md](MAP_RECORD_NOTES.md), section “Native Bomb state fields and turn sequence”.

### Field HQ reinforcement (STATE_DATA +0x3C[8])

After the Bomb block for an entered state, turnEnd checks the Field HQ duration at `STATE_DATA +0x3C[8]`.

When it is positive:
- it reads the target BASE_DATA index from `STATE_DATA +0x10`;
- calls `AddSoldier(targetBase, stateIndex, amount)` using the same per-turn reinforcement amount calculated for the primary headquarters in this turnEnd invocation;
- decrements the +0x3C[8] duration;
- when the decremented value reaches zero, it clears `STATE_DATA +0x10` to -1.

This is the temporary second reinforcement target from the Field HQ item, not a second permanent headquarters. Its writer, ownership-change cleanup, head-base interaction, and ordinary-save versus suspend-save behavior are detailed in [MAP_RECORD_NOTES.md](MAP_RECORD_NOTES.md), section “STATE_DATA +0x10 — Field HQ target base”.

### Primary headquarters reinforcement and the Gold Mine multiplier

The same turnEnd invocation calculates one per-turn reinforcement amount and applies it to the primary headquarters at `STATE_DATA +0x04` when that index is valid. The calculation reads the active state's base-type count at `STATE_DATA +0x64[6]` and applies this sequence:

```
baseAmount = trunc_toward_zero(GetUpParam(stateIndex, 0) / 100) + 3
activeGoldMineCount = STATE_DATA[stateIndex].baseTypeCount[6]
reinforcementAmount =
    trunc_toward_zero(baseAmount * (activeGoldMineCount + 2) / 2)
```

The native order is significant:
1. `GetUpParam(stateIndex, 0)` is evaluated with selector 0. This variant starts at 0 and sums the selector-0 static table contribution for the bases owned by that state.
2. The result is divided by 100 using native signed-integer division (truncation toward zero), then 3 is added.
3. The value is multiplied by the number of owned base-type-6 records plus 2.
4. The product is divided by 2 with signed truncation toward zero.

For nonnegative game-state values, each owned type-6 base adds one half of the base reinforcement amount: 0 active Gold Mines gives 1.0×, 1 gives 1.5×, 2 gives 2.0×, and so forth. The same computed amount is used for the primary HQ and an active Field HQ target.

This calculation provides a native implementation cross-check for the English help text, which says that an occupied Gold Mine increases troops added each turn by 50%. The counter is the owner's STATE_DATA type-6 count; type 7, written when a Gold Mine expires below, is not included in this count. Do not replace the integer operation order with floating-point arithmetic.

ARMv7's relevant instructions are around `0x1D6A8–0x1D708` (GetUpParam, signed /100, +3, multiply by count[6]+2, /2); the Field HQ and primary HQ AddSoldier paths follow in `0x1D710–0x1D910`. ARMv6 has the matching sequence around `0x1E348–0x1E3A8`, with primary/Field HQ updates through `0x1E5B0`.

## 3. BombAnimation handoff

After all four entered-state slots have been checked, turnEnd tests whether the collected Bomb target-position vector is empty. If it is nonempty, it:
- loads the Bomb animation texture if the texture has not already been loaded;
- assigns the collected positions to the embedded `BombAnimation` object;
- calls `BombAnimation::play()`;
- sets byte `Game +0xA806` to 1.

ARMv7 setup and play sequence: `0x1D928–0x1D9BC`; ARMv6: `0x1E5C8–0x1E65C`. The update-time flag consumer and Bomb troop resolution remain separate from this turn-end countdown; see [MAP_RECORD_NOTES.md](MAP_RECORD_NOTES.md).

## 4. Unconditional post-state processors: Bombard → Fort → Gold Mine

After the optional entered-state/BombAnimation block, turnEnd calls these three methods in a fixed order, including when +0xA850 is not -1:

| Method | ARMv7 entry / call | ARMv6 entry / call | Native role |
|---|---:|---:|---|
| `turnEndBombard()` | `0x1D0A8 / 0x1D9CC` | `0x1DD3C / 0x1E66C` | Cannon/bombard target selection |
| `turnEndFort()` | `0x1BB78 / 0x1D9D4` | `0x1C7F0 / 0x1E674` | Five-turn Fort transformation |
| `turnEndGoldMine()` | `0x1B92C / 0x1D9DC` | `0x1C5A4 / 0x1E67C` | Three-turn Gold Mine transformation |

The call order in both slices is therefore **Bombard, Fort, Gold Mine**. The pre-existing Cannon path is covered in [MAP_RECORD_NOTES.md](MAP_RECORD_NOTES.md) and [BATTLE_RNG_STREAM_NOTES.md](BATTLE_RNG_STREAM_NOTES.md); the following sections record the two additional timed base transformations.

## 5. Fort: owned type-5 base becomes type 1 after five logical turn ends

`turnEndFort()` scans the 100 BASE_DATA records. For an occupied type-5 base whose owner at `BASE_DATA +0x04` is not -1:
1. increments that base's `BASE_DATA +0x24` counter;
2. continues while the incremented value is <=4;
3. when it becomes greater than 4, writes base type index 1 to `BASE_DATA +0x00`;
4. decrements the owning state's type-5 count at `STATE_DATA +0x64[5]`;
5. increments that state's type-1 count at `STATE_DATA +0x64[1]`;
6. calls `PopupSetIn(1,-1,-1)` and plays sound effect 15.

Because the counter is incremented before the strict `>4` test, a base that remains an owned type-5 base through five invocations of turnEndFort transforms on the fifth logical turn-end. The original English special-base explanation says a Fort becomes a Castle after five turns; the native transformation to base type 1 and the state counter updates confirm the implemented transition. Do not equate this per-base +0x24 field with the Game-wide +0xA744 countdown.

ARMv7's first-record path includes the +0x24 increment/threshold at `0x1BBA4–0x1BBB4`, the type-1 store at `0x1BBE8`, and the owning-state counts at `0x1BBF0–0x1BC28`. The same operations appear in ARMv6 at `0x1C81C–0x1C82C`, `0x1C860`, and `0x1C864–0x1C8A0`; equivalent repeated record blocks are present in both slices.

## 6. Gold Mine: owned type-6 base becomes type 7 after three logical turn ends

`turnEndGoldMine()` scans the 100 BASE_DATA records. For an occupied type-6 base whose owner at `BASE_DATA +0x04` is not -1:
1. increments that base's `BASE_DATA +0x24` counter;
2. continues while the incremented value is <=2;
3. when it becomes greater than 2, writes base type index 7 to `BASE_DATA +0x00`;
4. decrements the owning state's type-6 count at `STATE_DATA +0x64[6]`;
5. increments that state's type-7 count at `STATE_DATA +0x64[7]`.

The counter is incremented before the strict `>2` test, so an owned type-6 base that remains eligible transforms on the third logical turn-end. The type-6 count used by the headquarters reinforcement calculation is decremented when the base becomes type 7. Consequently the third turn's headquarters reinforcement is calculated while the mine is still type 6, and the conversion occurs later in the same `turnEnd()` call (because turnEnd calculates/applies reinforcement before its final `turnEndGoldMine()` call).

The executable proves the type-6 → type-7 transition and the corresponding base-type counter changes. The player-facing help identifies the three-turn Gold Mine bonus, but this note does not assign a visual or source-level class name to base type 7. Keep that type index as 7 unless a separate native consumer or resource proves a more specific label.

ARMv7's first-record path includes the +0x24 increment/threshold at `0x1B958–0x1B968`, the type-7 store at `0x1B97C`, and the owning-state counts at `0x1B984–0x1B9BC`. ARMv6 has the matching instructions at `0x1C5D0–0x1C5E0`, `0x1C5F4`, and `0x1C5F8–0x1C634`; equivalent repeated record blocks are present in both slices.

## 7. Cross-slice agreement and limits

ARMv6 and ARMv7 agree on:
- sound 3 and `EventCheck(4,1,0,0)` at turnEnd entry, followed by incrementing +0xA7F8;
- the `Game +0xA850 == -1` gate around the entered-state Bomb/Field HQ loop and BombAnimation handoff;
- the per-entered-state Bomb slot-7 decrement and expiry marker -1;
- the Field HQ slot-8 decrement, target +0x10 reinforcement, and target clear at expiry;
- the GetUpParam selector-0 /100, +3, active type-6 count +2, and /2 order for headquarters reinforcement;
- the unconditional post-loop call order `turnEndBombard → turnEndFort → turnEndGoldMine`;
- Fort type 5 → type 1 after the incremented +0x24 counter exceeds 4, with state type-count transfer 5→1;
- Gold Mine type 6 → type 7 after the incremented +0x24 counter exceeds 2, with state type-count transfer 6→7.

Not established by these routines alone:
- the visual/resource identity represented by base type index 7;
- a wall-clock duration for any of the turn-end counters;
- whether an unusual nonstandard caller reaches these helpers outside the normal logical turn-end path.

Do not map `BASE_DATA +0x24` to one universal timer: it is reused by different base-type-specific turn-end logic, including Cannon/Bombard, Fort and Gold Mine.


## 8. Deferred event execution and its effect on later turn countdowns

The EventCheck(4,1,0,0) call described in section 1 only reserves an event; its command body is not executed inline by turnEnd(). The follow-on path is:

1. ReserveScript makes the event active immediately when Script +0x108 == -1; otherwise it places it in the first free of 16 pending slots.
2. The current GameScene() invocation has already called EventCtrl() and passed its isRun() guard before process 9 enters updateGamePlay() and reaches turnEnd(). The just-reserved event therefore cannot be advanced by that invocation's earlier EventCtrl call.
3. The current process-9 updateGamePlay() invocation finishes. On the next GameScene update, EventCtrl() advances the active event, then isRun() detects Script +0x108 != -1.
4. For ordinary processes, the active-script guard returns before process dispatch. Process 20 is the explicit exception. Consequently process 9—and therefore later TurnEndFunc() countdown decrements—does not run while the script remains active.
5. If an event was queued behind another active script, ScriptFuncEnd() promotes the first queued event when the current script ends; the active-script gate remains in effect across the handoff if another event becomes active.

The relevant ARMv7 routines are Script::ReserveScript 0x709CC, Script::isRun 0x6D734, Script::EventCtrl 0x73BF8, Script::ScriptFunc 0x73840, Script::ScriptFuncEnd 0x70D00, and Game::GameScene 0x387C8. ARMv6 has the same scheduling and pause behavior. This establishes how a matching turn-end event can delay later logical turn countdowns; it does not establish that any supplied scenario currently contains such an event (the completed archive event-table examples have count zero).


## 8. Portable entered-state Bomb / Field-HQ timer transition

`core/game/game_logical_turn_timed_effects.hpp` now models only the gated state-loop timer writes and returns requests for the native side effects. The loop is skipped unless raw Game +0xA850 equals -1; within it, only states whose bit is set in Game +0xA7EC are processed in ascending state order.

For each entered state, positive Bomb slot 7 is decremented first. If it reaches zero, the slot becomes -1 and the Bomb target is collected only if the raw target index is not -1. The caller must later resolve the base position and start the shared BombAnimation if the collected vector is nonempty. Next, positive Field-HQ slot 8 produces one AddSoldier request using the caller-supplied primary-HQ reinforcement amount, then decrements; if the new value is zero, the target slot is cleared to -1. Target validity and actual AddSoldier execution are caller responsibilities; the helper does not clamp raw target indices or fabricate amounts.

Six strict native test groups cover the +0xA850 gate, entered-state mask, Bomb expiry sentinel/target collection, Field-HQ request/decrement/clear order, preservation of nonpositive raw values, and snapshot immutability. Primary-HQ reinforcement formula, AddSoldier mutation, Bomb position lookup/animation, Bomb item resolution and the unconditional Bombard/Fort/Gold-Mine processors remain separate operations.


## 9. Portable Bomb / Field-HQ logical-turn timer implementation — CI verified

`LogicalTurnTimedBaseEffects` models the gated entered-state timer work separately from `TurnEndFunc`'s +0xA744 update-pass countdown and +0x3C[0..4]/Shield process-pass timers. CI #1522 passed on exact SHA `5521894f7c4141826c3d345950d60c7ba7c2c3c4`: 321 native groups, 52 Python tests and SDL3 CTest 3/3. The helper returns Bomb target and Field-HQ AddSoldier requests; actual position lookup, reinforcement calculation/commit and animation remain caller operations.


## 10. Portable primary-HQ reinforcement calculation

`core/game/turn_end_reinforcement.hpp` and `MapRouteRuntime::calculateTurnEndReinforcement(stateIndex, slice)` now implement the arithmetic for the amount calculated once per entered state in `turnEnd()`.

The runtime adapter builds the selector input from current mutable BASE_DATA projections (all 100 records, current owner and base type) and reads the current STATE_DATA type-6 counter from `StateBaseTypeCounters`. It then reuses `battle::getUpParamForState(..., selector=0, ...)`. The ARMv6 and ARMv7 selector-0 constant tables must remain separate; this is not the selector-1 battle-power path.

The arithmetic preserves native signed division order:

```
baseAmount = trunc_toward_zero(GetUpParam(stateIndex, 0) / 100) + 3
reinforcementAmount =
    trunc_toward_zero(baseAmount * (activeGoldMineCount + 2) / 2)
```

Regression examples from the test fixture:
- With ARMv6 selector-0 contributions totaling 250 and two active Gold Mines: `(250 / 100 + 3) * (2 + 2) / 2 = 10`.
- With the same owned-base mix in the ARMv7 table, GetUpParam(0)=3: `(3 / 100 + 3) * (2 + 2) / 2 = 6`.
- For a fixed ARMv6 base amount of 4, zero/one/two/three Gold Mines produce 4/6/8/10 respectively (1.0x/1.5x/2.0x/2.5x).

The calculation is explicit about the selected binary slice and rejects state or base-type inputs outside the recovered GetUpParam table. Four strict native test groups cover both slice tables, the Gold Mine multiplier, mutable owner aggregation after a transfer, and invalid input handling. CI #1525 passed on exact SHA `e83cd96386b116cd219995f1e4a4c04990abff7a`: 325 native groups, 52 Python tests and SDL3 CTest 3/3.

The native AddSoldier calculation and commit are now implemented by `calculateNativeAddSoldier(...)` and `MapRouteRuntime::applyNativeAddSoldier(...)`. The caller must pass the calculated reinforcement amount, the current Game mode selector, SallyModeRuntimeState and a complete 30-row ARMY_DATA snapshot. The API applies the owner-dependent floor, per-base/faction 999 caps, selector-2 Sally combined 100 cap and synchronized +0x8C delta while preserving +0xA0. The live `turnEnd()` owner still needs to invoke it for the valid primary-HQ and active Field-HQ requests in the native order.


## 11. AddSoldier implementation and turnEnd integration boundary

The complete native value calculation for `Scene::Game::AddSoldier(int,int,int)` is now implemented and tested in `core/game/add_soldier_runtime.hpp`, with `MapRouteRuntime::applyNativeAddSoldier(...)` committing the resulting soldier slot and +0x8C dispatch-pool delta. It includes the owner-dependent 1/0 floor, individual and faction-wide 999 caps, `GetSoldier` aggregation across occupied BASE_DATA rows and all 30 ARMY_DATA rows, and the selector-2 Sally combined 100 cap using Game +0xA698/+0xABB8. It leaves pending-send +0xA0 unchanged.

The `turnEnd()` caller is not yet implemented. It must calculate the per-state reinforcement once, pass the same amount to a valid primary HQ and any active Field-HQ target in native order, and provide the complete ARMY_DATA snapshot and raw Sally/Game selector inputs to each AddSoldier call. Do not equate the helper's returned Field-HQ request with a completed soldier mutation.


## 12. Fort / Gold Mine logical-turn runtime transition — CI verified

`MapRouteRuntime::applyTurnEndFortAndGoldMine()` now implements the two unconditional post-state timer scans in native order: all owned raw-type-5 Fort rows first, then all owned raw-type-6 Gold Mine rows. Both use the shared `BASE_DATA +0x24` word, whose constructor seed is zero in both ARM slices. Fort converts when the incremented value is >4 (fifth logical turn-end); Gold Mine converts when the incremented value is >2 (third logical turn-end). The runtime updates type counters 5→1 and 6→7 and returns Fort PopupSetIn/sound-15 request counts. It deliberately does not execute Bombard, UI/audio callbacks or refresh sorted data. CI #1537 passed on SHA `478ed1c02b62453a3dfa5c516c5432e357737af6`: 339 native groups, 52 Python tests and SDL3 CTest 3/3.


## 13. Entered-state reinforcement runtime composition — CI #1553 verified

`MapRouteRuntime::applyTurnEndReinforcementPass(...)` now connects the previously separate calculation, AddSoldier and Bomb/Field-HQ timer projections for the four-state entered-state loop.

Inputs remain explicit where their owning Game/runtime layer is not yet implemented: native-binary slice, raw Game +0xA850, entered-state mask +0xA7EC, Game mode selector +0xA7E4, raw Sally fields and a complete 30-row ARMY_DATA owner/+0x08 snapshot. The method reads Bomb/Field-HQ targets and durations plus primary head indices from the owned `StateDataRuntime`.

For each entered state, native order is retained: Bomb slot 7 decrement/expiry marker first; calculate the primary-HQ reinforcement amount once using the current GetUpParam selector-0 and owned Gold Mine count; call `AddSoldier` for a valid primary HQ; if Field-HQ slot 8 is positive, call `AddSoldier` for its +0x10 target using the same amount; then decrement slot 8 and clear +0x10 to -1 when the new value is zero. The method applies the same AddSoldier cap/Sally/dispatch-pool behavior to both destinations. All state and soldier changes are staged in a copied MapRouteRuntime and committed only after the complete entered-state pass succeeds.

Four strict tests validate the shared amount to both HQs, the last Field-HQ turn being applied before clear, both Game gate and entered-state mask, and atomic rejection when an ARMY_DATA row is unknown. CI #1553 passed exact SHA `99ac4a9e45bbda44d2f309f0325515b6e853d21b`: 344 native groups, 52 Python tests and SDL3 CTest 3/3.

Scope remains bounded: Bomb target-index requests are returned for later position lookup/BombAnimation; the method does not execute BombAnimation, turnEnd entry sound/EventCheck/turn-count work, `turnEndBombard()`, Fort/Gold Mine calls, PopupSetIn/sound requests or SortedBaseData refresh. No live process-9 / `turnEnd()` caller has been attached yet.


## 14. Bomb expiry resolves native BASE_DATA world positions — CI #1560 verified

`MapData::LoadMapData` seeds +0x7C/+0x80 and +0x84/+0x88 for every BASE_DATA index using `indexToMatrix`: column=index%10, row=index/10, world X=column*160+240, world Y=row*144+160. Paired ARMv6/ARMv7 entries and stores are recorded in `docs/MAP_RECORD_NOTES.md`.

`MapRouteRuntime::applyTurnEndReinforcementPass()` now turns each Bomb expiry target index into a `BombAnimationPositionRequest` with the exact native world float point. This closes the missing MapRoute coordinate source; no position is inferred from on-disk BASE_DATA bytes. Three new tests cover the ten-by-ten matrix corners, Bomb target index 23 resolving to `(720,448)`, and atomic rejection when a Bomb target is outside 0..99. CI #1560 passed exact SHA `a30506a189fea26118b1767dbd13244b65fdf66b`: 347 native groups, 52 Python tests, SDL3 CTest 3/3.

The returned positions are only the input vector for BombAnimation. Texture loading, `setPositions`, `play()`, and Game +0xA806 animation-state writes remain presentation/host operations and are not claimed implemented.


## 15. TurnEnd AddSoldier reads its army totals from the owned ARMY_DATA table — CI #1655 verified

`MapRouteRuntime::copyAddSoldierArmySnapshot()` now derives the 30 `AddSoldierArmyRecordSnapshot` rows from its own optional `ArmyRouteState` records. For each native slot, `ownerStateIndex` is copied from ARMY_DATA `+0x00`, and `soldierCount` from `+0x08`; every imported native row, including owner `-1`, is marked known. The copy requires exactly 30 configured rows and leaves caller output untouched if the table is incomplete, reporting the first missing slot.

`MapRouteRuntime::applyTurnEndReinforcementPass()` no longer accepts a second caller-owned army array. Once its state preflight shows that a primary-HQ or active Field-HQ `AddSoldier()` call will execute, it captures the AddSoldier view from its own army table. Missing rows return `TurnEndReinforcementPassStatus::incomplete_army_snapshot` before any state/troop mutation; an entered-state pass with no AddSoldier target does not demand an unused army view.

Regression coverage verifies output preservation on the first missing row, exact projection of an active owner's +0x00/+0x08 and the empty owner -1 row, and migration of all existing entered-state reinforcement fixtures to complete raw ARMY_DATA imports. CI run [48787519194](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48787519194) passed exact source/test SHA `0f639ef8265417385069ff59e15c51e1dd4c4b1d`: 379 native groups total (MapRouteRuntime 117; GameEngineRuntime 18; TurnEndFunc/countdown 12), Python 52/52, SDL3 CTest 3/3.

**Integration boundary:** this composes the AddSoldier army input with the owned map runtime, but it does not yet compose logical `turnEnd()` entry sound/EventCheck, BombAnimation, Bombard and Fort/Gold-Mine dispatch. Those remain the next bounded caller-driven coordinator.

## 17. Portable logical turnEnd coordinator — CI #1658 verified

`core/game/logical_turn_end_runtime.hpp` adds `runLogicalTurnEnd()` over the owned `MapRouteRuntime`, `BombItemRuntimeState` and caller-owned `SallyModeRuntimeState`. It takes the four Game globals required by the recovered routine as explicit optionals: displayed turn count +0xA7F8, entered-state gate +0xA850, entered-state mask +0xA7EC and AddSoldier mode selector +0xA7E4. A missing input is rejected before any sound, Script/EventCheck or state mutation.

The coordinator first stages the entered-state pass on a copy of MapRouteRuntime. This includes the existing Bomb/Field-HQ logical timers, selector-0 reinforcement calculation, primary/Field-HQ AddSoldier and Bomb target-position requests. It then probes Fort and Gold-Mine phase validity against a disposable copy. Incomplete Army/STATE_DATA, invalid Bomb targets or invalid special-base owner/counters therefore fail before entry side effects.

On a validated pass the observable order is:

1. `playSoundEffect(3)`.
2. `eventCheck(4,1,0,0)` using the pre-increment turn count.
3. Native-width increment of Game +0xA7F8.
4. Commit the entered-state runtime pass; if the Bomb target-position vector is nonempty, ensure the texture is loaded, set positions, call `BombAnimation::play()`, then set Game +0xA806 to 1.
5. Unconditional host `turnEndBombard(MapRouteRuntime&)`.
6. `MapRouteRuntime::applyTurnEndFort()`, then one `PopupSetIn(1,-1,-1)` and sound 15 for each transformed Fort.
7. `MapRouteRuntime::applyTurnEndGoldMine()`.

`GameEngineRuntime::runLogicalTurnEnd()` exposes the coordinator through its owned MapRoute/Bomb/Sally state but still takes the native Game globals and `LogicalTurnEndHost` from the caller. The host interface uses pure virtual operations for every external sound, Script/EventCheck, BombAnimation, Bombard and PopupSetIn effect; no empty-success implementation is supplied.

Three new GameEngineRuntime groups cover the complete entered-state/BombAnimation/Fort/Gold-Mine order, the closed +0xA850 gate with unconditional Bombard/Fort/Gold-Mine tail, and rejection of an incomplete ARMY_DATA image before entry callbacks or +0xA7F8 mutation. CI run [48789346378](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48789346378) passed exact source/test SHA `68b4e5226f287aef00cb4664dfc7bc5dd86fb2a9`: 383 native groups total (GameEngineRuntime 21; MapRouteRuntime 118; TurnEndFunc/countdown 12), Python 52/52, SDL3 CTest 3/3.

**Live Free Map composition (2026-12-31):** `GameEngineRuntime::runLogicalTurnEnd()` is now called by the local `TurnEndBridge` inside the registered process-9 `runGamePlayProcess9()` path when `TurnEndFunc` reaches its exact-zero callback. The Free Map host supplies the logical-turn sound/EventCheck, BombAnimation target positions/play, Cannon turn-end target callback and PopupSetIn request service; the remainder of process 9 then runs SetGameEnd, BombardFunc and the post-lava Bomb/updateBombItem stage before WarInfo. This is a concrete playable-host composition, not a complete production `Scene::Game`: sound/popup presentation is approximate, `updateLavaAnimation()` and `WarInfo::update()` are no-op host services, the full raw 0xAC STATE_DATA image is unavailable, and original effect atlases are missing.

## Native Cannon turn-end selection, YAS animation and BombardFunc resolution — 2026-12-31

The process-9 Free Map host now connects the two Cannon stages that were previously separate:
- Logical turnEnd's native Cannon target pass increments/reset BASE_DATA +0x24 and writes GetBombardTarget into the Cannon source row +0x28 in BASE_DATA order.
- The concrete FreeMapViewHost turnEndBombard callback collects the aligned source/target world positions for the SDL playtest marker, then starts the original mode-0 Cannon YAS child sequence when those resources load.
- Each process-9 BombardFunc update advances one YAS frame/update tick. Mode 0 is target c_tar_001 (15 frames) → shot c_sho_001 (7 frames) → hit c_hit_001 (19 frames). The mode0 clip durations are all one native update tick, for 41 updates total. c_hit_002 is the separate mode1 hit clip; it is not substituted into mode0.
- Only final-hit completion calls GameEngineRuntime::runNativeCannonBombardResolvePass(). The pass stages target garrison/dispatch losses, active Sally overflow/ArmyInit, entered union partner losses, A808/A80C updates, and +0x28 consumption. It restores the Game MT19937 snapshot and leaves staged state uncommitted if a later target fails.

The native Cannon animation frame clock is therefore connected to the same process-9 owner that applies the gameplay result. This is native update-tick sequencing, not milliseconds or the old 450 ms fallback interval. If the three YAS files are missing or malformed, the host keeps the bounded 450 ms marker fallback; it does not discard the pending +0x28 target.

**Confirmed:** ARMv6/ARMv7 target-pass and BombardFunc ownership; mode0 clip names, frame counts, one-tick durations and target→shot→hit order; final-hit damage gate; sampled casualties and failure-atomic Game RNG/state; Windows C++ target registration.

**Open:** Cannon atlas cannon_001.png is absent from the supplied archive, so SDL still draws geometry markers rather than texture-record sprites. The separate BombAnimation path is not yet attached to its expiry/turn-end owner, although its hit child also opens c_hit_001.yas.

## BombAnimation hit-child playback in the live Free Map updateBombItem owner — 2026-12-31

The logical turn-end callback already supplies BombAnimation target positions and sets Game +0xA806. The Free Map host now loads the original `c_hit_001.yas` one-shot and advances it once per `updateBombItem()` process-9 pass. Its 19 one-tick frames complete before `bombAnimationHasPendingEffects()` becomes false and before `MapRouteRuntime::applyBombItemUpdateAfterAnimation()` resolves the pending Bomb target losses. Missing YAS retains the bounded marker fallback; the target-loss pass remains gated by the callback's completion result.

The source YAS resource references `cannon_001.png`, absent from the supplied reduced archive. This step connects the native update cadence and gameplay handoff, not textured BombAnimation drawing. See `docs/YAS_FORMAT_NOTES.md` for the ARM child/owner offsets and clip record.
