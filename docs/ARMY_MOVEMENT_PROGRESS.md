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

The value type contains no animation state and never pauses or updates walking animation. Exact SetArmySpeed route geometry, speed parameter scaling and the +0x1C/+0x20/+0x24 update are implemented in `core/game/army_movement_speed.hpp`. Remaining separate paths include `GetArmyPath`, `GetArmyPoint`, segment orientation +0x34, interpolation, per-frame animation and arrival.

Hold uses the raw signed timer comparison `> 0`; zero and negative values do not block progress. The timer is not converted into seconds or update counts by this projection.

## Tests

`tests/cpp/test_army_movement_progress.cpp` adds seven groups for the -1 inactive sentinel, new-route reset to zero, inactive-before-Hold ordering, positive Hold skip, zero/negative Hold behavior, direct application of a caller-computed candidate, and raw signed restore. Army-route and MapRouteRuntime test targets also verify new-route reset and Hold-gated integration.

## Raw route thresholds

The projection now also stores the two route-geometry words without interpretation:
- `progressLimit()` — ARMY_DATA +0x20, constructor default 0;
- `segmentSpan()` — ARMY_DATA +0x24, constructor default 1.

`setRouteThresholds` stores the signed values supplied by the SetArmySpeed calculation. `restoreRawValues` restores +0x1C/+0x20/+0x24 together. MapRouteRuntime exposes both APIs.

`calculateSetArmySpeed` / `applySetArmySpeed` derive the exact native +0x20/+0x24 values and implement both bool branches. The false branch preserves proportional progress using the low 32 bits of the native MUL result followed by signed division. `MapRouteRuntime::updateArmySpeed` supplies GetUpParam(owner,2) from current owned raw-type-2 bases; the owner's STATE_DATA +0x3C[0] remains an explicit input.

The native constructor defaults are confirmed by the constructor table in `docs/ARMY_DATA_NOTES.md`. The current `GetArmyPath` note identifies comparisons against +0x24 and +0x20−+0x24 but this projection intentionally does not choose strict/equality boundary semantics or select a trajectory segment.


## Full ARMY_DATA word preservation

The progress value is embedded in a fourteen-word `ArmyRouteState` record. Raw import/export preserves +0x1C/+0x20/+0x24 with all other ARMY_DATA words in native word order. This does not implement native suspend byte framing or endian conversion. Constructor defaults and partial ArmyInit reset are in `docs/ARMY_DATA_RUNTIME.md`.


## SetBaseUser raw-type-2 refresh and application

ARMv6/ARMv7 SetBaseUser run this loop only when the changed base's raw type is 2. The callsite order is after the new-owner counter increment, BASE_DATA owner write, Sally SetBattle branch and old-owner counter debit, then the previous owner's SetNewHead and Field HQ cleanup. The loop scans ARMY_DATA rows 0..29 and calls `SetArmySpeed(index,false)` for each occupied row with +0x1C >= 0 and owner equal to either the new or previous owner.

`MapRouteRuntime::collectSetBaseUserArmySpeedRefreshRequests` returns the fixed-capacity candidate list. `applySetBaseUserArmySpeedRefreshes` applies those requests in native row order, using the supplied per-state STATE_DATA +0x3C[0] timer so each army receives its owner's own +200 modifier. A non-type-2 base is a successful no-op. Each army update changes only +0x1C/+0x20/+0x24. If a later row fails portable validation, earlier rows remain updated as separate native calls would; the result reports the failure slot and number already applied.

The calculation itself is implemented by `army_movement_speed.hpp`; see `docs/ARMY_DATA_NOTES.md` for the ARMv6/ARMv7 instruction-level derivation.


## SetArmySpeed complete calculation

For source/target base matrix indices `s,t`, direction selector `d`, chain selector `c`:
`P(i)=(160*(i%10)+240, 144*(i/10)+160)`.
The selector vectors are `[(32,-9),(32,72),(-9,32),(72,32)]`. The source endpoint is `P(s)+offset[d]`; target is `P(t)+offset[c]`; `D=floor(sqrt(dx*dx+dy*dy))`.

With `V=100+100*(owned raw-type-2 base count)+(timer0>0?200:0)`:
- `R=trunc((31200+400D)/192)`;
- `L=max(3,trunc(100R/V))`, stored to +0x20;
- bool true: +0x1C=0;
- bool false: +0x1C=trunc(low32(oldProgress*L)/oldLimit);
- both: +0x24=max(1,trunc(39L/(D+78))).

All signed divisions truncate toward zero; the false-branch product wraps to the low 32 bits before division. Invalid selectors, zero V, zero old limit and signed INT_MIN/-1 division report statuses with no partial per-army write.


## Speed-up expiry army refresh integration

The existing `MapRouteRuntime::updateArmySpeed(slot, timer0, false)` implements GetUpParam(owner,2), the +200 positive Speed-up adjustment and proportional-progress recalculation. A new `refreshArmiesAfterSpeedUpExpires(stateIndex)` performs the TurnEndFunc expiry scan across slots 0..29 and calls that operation with timer0=0 for configured rows matching owner state and progress >=0. The caller must trigger it only on the timer's positive→zero transition. It does not restart routes or update other owners' armies. CI #1520 verifies four new integration groups.
