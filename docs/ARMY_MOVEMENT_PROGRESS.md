# ARMY_DATA movement progress and Hold gate

Last updated: 2026-12-10

## Confirmed native contract

ARMY_DATA +0x1C is the signed current route-progress value. The constructor uses -1 for an inactive record. SetArmyMove calls SetArmySpeed(index,true), which resets +0x1C to zero for a new route and derives route thresholds at +0x20 and +0x24. BattleFunc skips records with owner +0x00 == -1 or negative progress; active entries are advanced by the ordinary movement path and reach ArmyArrival after progress exceeds +0x20.

Hold reads STATE_DATA +0x3C[4] for the current army owner. A positive timer branches around the +0x1C progress write. The later per-frame processing continues, and the walking animation is not stopped by this Hold gate. ARMv6 and ARMv7 agree. See `docs/GAME_HOLD_ARMY_MOVEMENT_NOTES.md` and the “Path geometry and progress” / “Update and arrival lifecycle” sections of `docs/ARMY_DATA_NOTES.md`.

## Implemented value projection

`core/game/army_movement_progress.hpp` stores only the signed +0x1C value. It starts with native constructor values +0x1C=-1, +0x20=0 and +0x24=1; exposes getters; resets only +0x1C to zero on `startNewRoute()`; and preserves all three signed values through raw restore.

`applyBattleFuncCandidate(computedCandidate, holdTimer)` models the narrow update gate in this order: inactive progress returns `inactive`; positive raw Hold timer returns `held` without changing +0x1C; otherwise it stores the caller-computed candidate. The method intentionally accepts the candidate rather than inventing the native speed increment or reimplementing route-geometry clamping.

`ArmyRouteState` now owns this progress value, and successful `reserveArmyRouteSegment` setup starts the route at zero, matching the documented `SetArmySpeed(true)` route initialization. `MapRouteRuntime` exposes the progress value and the Hold-gated candidate update for configured army slots.

## Deliberate separation and Open

The value type contains no animation state and never pauses or updates walking animation. It does not implement `GetArmyPath`, `GetArmyPoint`, speed parameter scaling, segment orientation +0x34, interpolation, or arrival. The caller supplies the computed/clamped progress candidate. Exact movement increment and threshold-boundary math remain in the existing ARMY_DATA note and are not approximated here.

Hold uses the raw signed timer comparison `> 0`; zero and negative values do not block progress. The timer is not converted into seconds or update counts by this projection.

## Tests

`tests/cpp/test_army_movement_progress.cpp` adds seven groups for the -1 inactive sentinel, new-route reset to zero, inactive-before-Hold ordering, positive Hold skip, zero/negative Hold behavior, direct application of a caller-computed candidate, and raw signed restore. Army-route and MapRouteRuntime test targets also verify new-route reset and Hold-gated integration.

## Raw route thresholds

The projection now also stores the two route-geometry words without interpretation:
- `progressLimit()` — ARMY_DATA +0x20, constructor default 0;
- `segmentSpan()` — ARMY_DATA +0x24, constructor default 1.

`setRouteThresholds` stores the signed values supplied by the SetArmySpeed calculation. `restoreRawValues` restores +0x1C/+0x20/+0x24 together. MapRouteRuntime exposes both APIs.

`SetArmySpeed(true)` computes +0x20/+0x24 from route geometry and speed. `SetArmySpeed(false)` recalculates the thresholds while preserving proportional current progress. This implementation preserves the supplied results; it does not attempt to derive them or perform the proportional recalculation.

The native constructor defaults are confirmed by the constructor table in `docs/ARMY_DATA_NOTES.md`. The current `GetArmyPath` note identifies comparisons against +0x24 and +0x20−+0x24 but this projection intentionally does not choose strict/equality boundary semantics or select a trajectory segment.


## Full ARMY_DATA word preservation

The progress value is embedded in a fourteen-word `ArmyRouteState` record. Raw import/export preserves +0x1C/+0x20/+0x24 with all other ARMY_DATA words in native word order. This does not implement native suspend byte framing or endian conversion. Constructor defaults and partial ArmyInit reset are in `docs/ARMY_DATA_RUNTIME.md`.


## SetBaseUser raw-type-2 refresh candidate collection

`MapRouteRuntime::collectSetBaseUserArmySpeedRefreshRequests` models the SetBaseUser loop that scans the native 30 ARMY_DATA records when the changed base's raw type is 2. A row is returned only when it is configured/occupied (`+0x00 != -1)), has active movement progress (`+0x1C >= 0`), and its owner equals either the requested new owner or the previous owner. The result is a fixed-capacity ordered request list with `resetRoute=false`, corresponding to `SetArmySpeed(index,false)`.

The collector is read-only: it does not change progress, route endpoints, reservations or thresholds. If the MapRouteRuntime was constructed with fewer than 30 slots, only those configured slots can be examined; if it has more, slots at index 30 and above are deliberately ignored because the native array has 30 records. The actual SetArmySpeed calculation and proportional-progress adjustment remain unimplemented here.
