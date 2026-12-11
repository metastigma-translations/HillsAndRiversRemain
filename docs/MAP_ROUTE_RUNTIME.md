# Minimal map route runtime

Last updated: 2026-12-10

## Purpose

`core/game/map_route_runtime.hpp` is the first owning runtime container that connects the static decoded map snapshot, partial army route fields, and per-base direction reservations. It intentionally models only this bounded route-reservation slice; it is not the full game simulation.

## Owned state

A `MapRouteRuntime` owns:

- one `MapState` snapshot, including the numeric neighbor links;
- one four-word `DirectionReservationMasks` value for each of the 100 BASE_DATA indices;
- a caller-sized vector of optional `ArmyRouteState` entries. The army-slot count is supplied by the caller because this slice does not assume a recovered global ARMY_DATA capacity.

The mutable base projection is initialized from the MapState base-type/owner seeds and then changes independently; the MapState snapshot remains immutable. Neighbor/chain queries read link slots from MapState but occupancy and owner counts from current runtime fields. The reservation table starts at zero when a new runtime is constructed.

## Operations

- `configureArmySlot` imports the owner STATE_DATA index and current/source BASE_DATA index into an unused slot.
- `issueRouteSegment` invokes the reserve=true route operation: it resolves the source link, writes the numeric direction/next-base fields, and reserves the owner's bit at the source base.
- `completeRouteSegment` releases only that army's owner bit from its original source/direction word. It deliberately does not advance the current base; the caller must perform that transition explicitly.
- `clearCarryDirection` applies the whole-word cleanup to one source-base/direction word.
- `isDirectionReserved` exposes a checked read-only query.
- `baseRuntime()` exposes the current base type/owner projection; `setBaseTypeIndex` and `setBaseOwnerStateIndex` update those fields without mutating MapState seeds.
- `lookupNeighbor` and `findChainDirection` use current runtime occupancy, not the original seed occupancy.

An invalid or unconfigured army slot returns `nullopt`; otherwise the lower-level route status is preserved.

## Boundaries

This container still has no full army movement interpolation, battle state, turn loop, event system, or complete save/suspend codec. It does not infer a maximum army-slot count. It also does not implement full GetBasePath. Those are separate integration boundaries and must not be implied by this narrow container.

## Tests

`tests/cpp/test_map_route_runtime.cpp` adds seven test groups for snapshot ownership, mutable base queries, initial zero reservation state, route issue, arrival release, invalid army slots, atomic route failure and carry cleanup. CI builds the target under C++17 with warning-as-error settings.


## STATE_DATA passability counter input

The runtime container also owns a separate 4 × 8 signed `StateBaseTypeCounters` value, initialized from the documented MapData scan of occupied base type/owner seeds. Rule 1 receives the current owner state's counter at numeric index 3 and evaluates the native signed predicate `> 0`. The value can be read/written explicitly with `stateBaseTypeCounter` / `setStateBaseTypeCounter`; it is not inferred from item timer slot 3 at STATE_DATA +0x3C.

Base type/owner setters do not automatically rewrite this independent counter array. The exact complete native mutation lifecycle for all base type/owner paths is not part of this bounded implementation; callers keep the counter input synchronized through the explicit setter until those established paths are integrated.


## Army movement progress

Configured army route slots include the signed ARMY_DATA +0x1C progress value. Successful route issue resets it to zero. `applyArmyProgressCandidate(slot,candidate,holdTimer)` applies a caller-computed/clamped candidate unless progress is inactive or the raw Hold timer is positive. This keeps animation outside the movement-progress value and avoids assuming a speed increment or time unit. See `docs/ARMY_MOVEMENT_PROGRESS.md`.


The route progress projection also preserves raw ARMY_DATA +0x20/+0x24 threshold words. `setArmyRouteThresholds` writes those two supplied signed values; `restoreArmyMovementRawValues` restores progress and both thresholds together. This does not derive speed geometry or choose GetArmyPath segment boundaries.


## Complete army record access

Configured slots expose `armyRecordRawWords` and `restoreArmyRecordRawWords` for all fourteen signed ARMY_DATA words. The runtime exposes caller-supplied +0x18 chain index, +0x28 army-event value, and checked +0x34 movement-visual selector setters. Successful route issue applies documented SetArmyMove resets while retaining the supplied chain result. See `docs/ARMY_DATA_RUNTIME.md`.


## Explicit relay transition

`completeRouteSegment(slot)` remains a release-only operation and does not change the army's source/target fields. The separate `continueArmyRouteSegment(slot)` models the native continue/relay outcome: it releases the current source/direction owner bit and, only on success, changes source to the previously stored target. Invalid targets or invalid route fields do not advance the source. A valid route with an already-clear owner bit still completes the idempotent clear operation and advances; this is required for the non-reserving SetArmyMove path as well. The next direction/chain/route setup remains a separate caller action; no automatic relay or merge/battle choice is made.


## Non-reserving route setup

`startUnreservedRouteSegment(slot,direction)` exposes the `SetArmyMove(..., reserve=false)` common route setup. It resolves the link and writes the army route fields/progress start while leaving the entire reservation table unchanged. It does not execute the reserve-only EventCheck branch. The separate post-branch dispatch-pool debit/pending-amount clear remains outside MapRouteRuntime.


## BASE_DATA dispatch arrays

The runtime now owns an independent `BaseDispatchRuntime` for BASE_DATA +0x8C..+0xB0. It preserves five signed 32-bit dispatch-pool values and five pending-send values per base; every word starts at zero as in the native BASE_DATA constructor. The normal send path uses faction indices 0..3, while the fifth slot is retained as raw state.

`commitArmyDispatch(slot)` is an explicit projection of the reserve=true SetArmyMove post-branch accounting: subtract the army's +0x08 quantity from the matching source-base +0x8C owner pool and clear the corresponding +0xA0 pending-send value. It is not called automatically by either route-setup method. In particular, `startUnreservedRouteSegment` does not run this reserve=true commit. Garrison soldier slots and touch-gauge repartition remain outside this runtime projection.


## Soldier-slot and AddSoldier post-cap projection

`BaseRuntimeState` now owns all five BASE_DATA soldier slots per base. Slots 0..3 start at zero; slot 4 is seeded from the map record's unsigned byte 2. `baseSoldierSlot` / `setBaseSoldierSlot` expose checked raw slot access.

`applyAddSoldierFinalCount(base,state,final)` accepts the final post-cap count from the caller. For faction states 0..3 it writes the soldier slot and applies the same `final - previous` delta to the corresponding +0x8C dispatch pool. It leaves +0xA0 pending-send amount alone. State -1 returns the native neutral-slot no-op without changing slot 4. The 999 cap and Sally Base adjustment are deliberately not reproduced here.


## Explicit ArmyArrival merge outcome

`mergeArmyIntoTargetBase(slot)` projects the merge/stop data writes only. It validates target +0x14 and owner +0x00, then adds army +0x08 to the target's owner soldier slot (+0x08+4*owner) and dispatch pool (+0x8C+4*owner), using native 32-bit word addition. Pending-send +0xA0 is untouched.

Call it after `completeRouteSegment(slot)` when the caller has selected the native merge outcome. It does not automatically select battle/relay, clear or free the army record, mutate source/route words, or perform ArmyInit. Invalid target/owner fields reject the operation atomically.


## Explicit SetBattle handoff

`handoffArmyToBattle(slot)` represents the native SetBattle record/pool writes after the caller has released the incoming army's source route. It validates the destination +0x14 and owner +0x00. Equal destination/army owners return `same_owner_no_battle` without mutation. Otherwise it:
- stores the army owner at target BASE_DATA +0x1C as the active attacker marker;
- replaces target soldier slot +0x08+4*owner with ARMY_DATA +0x08;
- clears target BASE_DATA +0x20 to zero (its wider semantics remain unknown);
- subtracts ARMY_DATA +0x08 from target BASE_DATA +0x8C+4*owner.

It leaves target +0xA0 pending-send unchanged and does not run battle animation, damage calculation, or ArmyInit. It also does not release the source reservation itself: the caller invokes `completeRouteSegment(slot)` first and selects this path only when the native ArmyArrival branch chooses battle rather than merge/relay.


## Explicit ArmyInit partial reset

`applyArmyInitPartialReset(slot)` applies the native three-word ARMY_DATA reset only: +0x00=-1, +0x04=-1, +0x08=0. All trailing +0x0C..+0x34 values survive, including stale route, progress, event and visual fields. It is an explicit operation, not an automatic side effect of SetBattle or merge. The separate Game +0xA800 equality/clear is not modeled because MapRouteRuntime does not own that Game scalar.


## Explicit cancelArmy rollback

`cancelPendingArmySend(selectedBase,state,armySlot)` models the pending-send rollback: restore the soldier slot from the matching dispatch pool, clear the pending amount, then apply partial ArmyInit to the supplied provisional army record. Inputs are explicit; no Game/UI global or stale ARMY_DATA source field is consulted. It does not alter dispatch pool, other states, route reservations, or external Sally-mode globals.


## touchGauge integer partition

`applyTouchGaugeSelection(selectedBase,activeState,armySlot,requested)` accepts the requested integer after UI/CGPoint interpretation. It:
- limits the selection to zero or above and at most the dispatch pool;
- if the selected base owner equals the active state, limits it to pool-1 when pool is nonzero;
- writes selected amount to BASE_DATA +0xA0+4*state and ARMY_DATA +0x08;
- writes pool-selection to BASE_DATA +0x08+4*state;
- leaves the +0x8C dispatch pool unchanged.

The runtime does not compute the selection from screen coordinates, render the gauge, or infer the active state from Game globals. The caller passes the active state and requested amount. A negative dispatch pool is rejected as invalid input.


## Manual troop(direction) send commit

`commitSelectedArmySend(slot,direction,routeAuthorization)` composes the current core manual-send primitives. The caller supplies the result of its external `IsTroops`/route authorization checks. A strictly positive pending amount at the army source and owner is required; the method then issues the reserve=true route segment and, only after route setup succeeds, debits the source +0x8C dispatch pool by ARMY_DATA +0x08 and clears the matching +0xA0 pending amount.

A rejected route predicate, zero/non-positive pending selection, or failed route setup leaves pool and pending amount unchanged. It does not clear Game +0xA698 or touch +0xABB8. The native EventCheck callback and the external Sally-mode flag owner remain outside this projection; do not treat this as the complete Game/UI troop path.


## Game Sally scalar integration

The Game scalar projection remains a separate value object. The two manual lifecycle wrappers now accept it explicitly:
- `commitSelectedSallyArmySend` requires a known active +0xA698 byte; after route reservation and dispatch commit succeeds it sets only +0xA698=0.
- `cancelPendingSallyArmySend` requires a known active +0xA698 byte; after garrison/pending rollback and partial ArmyInit succeeds it sets only +0xA698=0.

If mode flag is unknown or zero, the wrapper rejects before changing map/army state. If the underlying operation fails, the mode flag remains active. Both wrappers preserve +0xABB8, which can remain stale. Teleporter transitions stay explicit methods on SallyModeRuntimeState.


## StateDataRuntime-backed SetBaseUser phase continuation

Phase two resolves the four teamIndex values, the previous owner's +0x04 main-head base index and +0x10 Field-HQ target from the runtime-owned `StateDataRuntime`. Missing values produce a specific error before Cannon cleanup or owner/count mutation.

The caller then applies SetNewHead's optional +0x04 write and special +0x10/+0x3C[8] clear through `applySetNewHeadStateWrites(phaseTwo)`. This operation validates the phase-two snapshot and commits the projected fields itself; a boolean claiming external state writes is no longer accepted. The caller dispatches the returned EventCheck externally, then releases phase three with `continueSetBaseUserTransitionAfterSetNewHead(phaseTwo,eventCheckDispatched)`. Phase three validates the actual StateDataRuntime values and applies the parent changed-base Field-HQ clear through the same projection. It retains no caller-owned Field-HQ integer references.


## Entered-state logical turn-end reinforcement pass

`MapRouteRuntime::applyTurnEndReinforcementPass(...)` is the current composition boundary for the gated Bomb / primary-HQ / Field-HQ state loop in `Scene::Game::turnEnd()`. It receives the ARM slice, raw Game +0xA850 gate, entered-state mask, Game mode selector, Sally runtime fields and complete 30-row ARMY_DATA owner/soldier snapshot. It reads main-head, Bomb and Field-HQ fields from `StateDataRuntime`, calculates one reinforcement amount per entered state, then applies native AddSoldier to the primary HQ followed by an active Field HQ using that same amount. Bomb and Field-HQ timer writes are committed with the soldier/dispatch updates through a staged `MapRouteRuntime` copy.

The call remains caller-driven: route-only army records are not treated as the complete ARMY_DATA array. Bomb target indices are returned for a later position/animation operation. The method does not dispatch entry sound/EventCheck, BombAnimation, Bombard, Fort/Gold-Mine processors, popup/audio callbacks or SortedBaseData refresh. The live process-9 handler / turnEnd owner is still absent. CI #1553 passed exact SHA `99ac4a9e45bbda44d2f309f0325515b6e853d21b`: 344 native groups, 52 Python tests and SDL3 CTest 3/3; MapRouteRuntime has 97 groups.


## BombAnimation world-position collection

`MapRouteRuntime::applyTurnEndReinforcementPass()` now resolves every non--1 Bomb target collected on slot-7 expiry to the original BASE_DATA world position at +0x84/+0x88. `BaseNativePosition` retains both matrix indices (+0x7C/+0x80) and float world coordinates. Native MapData behavior is `column=index%10`, `row=index/10`, `x=column*160+240`, `y=row*144+160`; all 100 record indices have points even when the base is unoccupied. Invalid target indices reject the staged pass atomically. Results expose state index, target base index and point in `bombAnimationPositions`; loading/playing BombAnimation remains a separate host callback. CI #1560 passed on SHA `a30506a189fea26118b1767dbd13244b65fdf66b`: 347 native groups, 52 Python tests and SDL3 CTest 3/3.
