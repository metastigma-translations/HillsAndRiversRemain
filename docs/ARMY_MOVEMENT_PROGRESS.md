# ARMY_DATA movement progress and Hold gate

Last updated: 2026-12-10

## Confirmed native contract

ARMY_DATA +0x1C is the signed current route-progress value. The constructor uses -1 for an inactive record. SetArmyMove calls SetArmySpeed(index,true), which resets +0x1C to zero for a new route and derives route thresholds at +0x20 and +0x24. BattleFunc skips records with owner +0x00 == -1 or negative progress; active entries are advanced by the ordinary movement path and reach ArmyArrival after progress exceeds +0x20.

Hold reads STATE_DATA +0x3C[4] for the current army owner. A positive timer branches around the +0x1C progress write. The later per-frame processing continues, and the walking animation is not stopped by this Hold gate. ARMv6 and ARMv7 agree. See `docs/GAME_HOLD_ARMY_MOVEMENT_NOTES.md` and the “Path geometry and progress” / “Update and arrival lifecycle” sections of `docs/ARMY_DATA_NOTES.md`.

## Implemented value projection

`core/game/army_movement_progress.hpp` stores only the signed +0x1C value. It starts at -1, exposes `active()`, resets to zero on `startNewRoute()`, and preserves exact signed values through raw restore.

`applyBattleFuncCandidate(computedCandidate, holdTimer)` models the narrow update gate in this order: inactive progress returns `inactive`; positive raw Hold timer returns `held` without changing +0x1C; otherwise it stores the caller-computed candidate. The method intentionally accepts the candidate rather than inventing the native speed increment or reimplementing route-geometry clamping.

`ArmyRouteState` now owns this progress value, and successful `reserveArmyRouteSegment` setup starts the route at zero, matching the documented `SetArmySpeed(true)` route initialization. `MapRouteRuntime` exposes the progress value and the Hold-gated candidate update for configured army slots.

## Deliberate separation and Open

The value type contains no animation state and never pauses or updates walking animation. It does not implement `GetArmyPath`, `GetArmyPoint`, speed parameter scaling, segment orientation +0x34, interpolation, or arrival. The caller supplies the computed/clamped progress candidate. Exact movement increment and threshold-boundary math remain in the existing ARMY_DATA note and are not approximated here.

Hold uses the raw signed timer comparison `> 0`; zero and negative values do not block progress. The timer is not converted into seconds or update counts by this projection.

## Tests

`tests/cpp/test_army_movement_progress.cpp` adds seven groups for the -1 inactive sentinel, new-route reset to zero, inactive-before-Hold ordering, positive Hold skip, zero/negative Hold behavior, direct application of a caller-computed candidate, and raw signed restore. Army-route and MapRouteRuntime test targets also verify new-route reset and Hold-gated integration.