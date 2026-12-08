# Battle arithmetic — deterministic reference fixtures

Status: 18 standalone C++17 tests cover the native-confirmed arithmetic and the narrowly reconstructed soldier/dispatch loss update. They are deterministic synthetic probes, not captured battles and not a wired Game simulation.

## Native evidence represented

The primary native references are [BATTLE_RESOLUTION_NOTES.md](BATTLE_RESOLUTION_NOTES.md) and [BATTLE_RNG_STREAM_NOTES.md](BATTLE_RNG_STREAM_NOTES.md). The formulas represented here were compared across the ARMv6 and ARMv7 slices.

- `DamageCalculate(int)`: ARMv7 0x2DEFC, ARMv6 0x2EEA8.
- `Common::Random::operator()(int)`: ARMv7 0x3EC68, ARMv6 0x3FF9C.
- `GetUpParam(int,int) const`: ARMv7 0x18DD8, ARMv6 0x19A08; both scan 100 BASE_DATA records and index the selected architecture's eight-row, three-column table.
- `GetUnionParam(int,int,int) const`: ARMv7 0x196CC, ARMv6 0x1A308; the partner scan and signed integer average match across slices.
- The casualty trial loop consumes N random values for side slot 0, then N for side slot 1.
- Each eligible casualty-loss partner receives its own truncated proportional share, capped at its current soldier count. The same loss is subtracted from its BASE_DATA soldier and dispatch-pool slots; the anchor receives the remainder.
- When the anchor reaches zero while its coalition still contains soldiers, the native path restores one anchor soldier and overwrites that dispatch-pool slot with pending-send + 1.
- A neutral defender uses the separate fifth soldier slot at BASE_DATA +0x18 and has no faction dispatch-pool slot.

## GetUpParam lookup tables

The original universal binary contains different constants in its two architecture slices. The rows below are ordered by baseTypeIndex; each tuple is selector 0, 1, 2.

| Type | ARMv7 (0, 1, 2) | ARMv6 (0, 1, 2) |
|---:|---|---|
| 0 | (1, 1, 0) | (50, 0, 0) |
| 1 | (0, 0, 0) | (50, 50, 0) |
| 2 | (1, 0, 0) | (50, 0, 100) |
| 3 | (0, 0, 0) | (50, 0, 0) |
| 4 | (0, 1, 0) | (50, 0, 0) |
| 5 | (0, 0, 0) | (50, 0, 0) |
| 6 | (0, 0, 0) | (50, 0, 0) |
| 7 | (0, 0, 0) | (50, 0, 0) |

Both slices compute `baseTypeIndex * 3 + selector`. `GetUpParam(state, selector)` starts at 100 when selector is nonzero and at zero otherwise, then adds the selected word for every non-empty base owned by that state. The portable helper keeps the slice explicit through `NativeBattleSlice::armv6` / `armv7`.

All 78 sections in the four supplied indexed map packs were scanned: 13 `map.dat`, 12 `trial_map.dat`, 13 `tgs2009_map.dat`, and 40 `freemap.dat` sections. Across 7,800 seed slots there are 2,628 occupied BASE_DATA records, all with seed type indices 0..6. Type 7 exists in the extracted table but is absent from the bundled seeds. This is not a runtime restriction: Script opcode 9 writes an unchecked signed byte to BASE_DATA +0x00. The portable helper rejects a matching type index outside the extracted eight-row table rather than performing an out-of-bounds read.

The original executable SHA-256 is recorded in the session handoff. Exact pointer derivation, addresses and resource hashes are in [BATTLE_RESOLUTION_NOTES.md](BATTLE_RESOLUTION_NOTES.md).

## What the 18 tests cover

The tests in `tests/cpp/test_battle_math.cpp` exercise these native-derived pieces:

1. `casualtyTrialCount`: sum the five temporary soldier slots, add an explicitly supplied Sally army bonus when the caller has established that gate, divide by five using integer truncation, and clamp to a minimum of five trials.
2. Both `GetUpParam` tables and per-state aggregation across the 100 base records, including all three selectors, owner filtering, ignored empty records, and safe rejection of invalid matching type indices.
3. `GetUnionParam`: partner indices 0..3, native ruined/entered/positive-soldier/team-equality gates, neutral and invalid-state returns, and the equal-weight signed-integer average including the anchor.
4. `participantCap` and `initialSideRating`: `min(N, coalitionSoldiers)`, then multiplication by the supplied coefficient (which can be resolved by `getUnionParamForState`).
5. `applyItemRatingModifiers`: positive Battle adds 100 to both ratings first; positive Offense and Defense counters independently multiply the matching rating by three.
6. `attackerCasualtyChancePercent` and `defenderCasualtyChancePercent`: preserve the native integer ratios and truncation.
7. `nativeRandomRollFromOutput`, `nativeRandomValue`, and the two casualty-trial loops: preserve `(mt19937_output >> 4) % n`, consume side slot 0 before side slot 1, and consume every trial even at 0% or 100% chance. A new regression also verifies that `n <= 0` returns zero without advancing the engine.
8. `resolveCasualtyLossPartnerSelection`: all direct same-team partners contribute to the side total, but only partners whose `Game +0xA7EC` bit is set and whose team identity matches the anchor receive loss shares. This is separate from `GetUnionParam`'s ruin/positive-soldier gates.
9. Stateless partner-loss shares and anchor remainder, including floor division and soldier-count caps.
10. `tryApplyCoalitionLosses`: update the anchor and eligible direct coalition partner slots, debit matching dispatch pools, apply the anchor remainder and native minimum-one fallback, and keep the neutral fifth slot separate.

## Synthetic fixture values

None of the following values is claimed to have been captured from a native match.

### Trial count

Five temporary slots `[10, 20, 30, 40, 50]` sum to 150, so N is 30. A zero sum still gives the native minimum N=5. In the Sally-specific input probe, `[10, 0, 0, 0, 0]` gives N=5 without a temporary army bonus and N=6 with an explicitly supplied bonus of 20.

### GetUpParam and GetUnionParam

The owned-base aggregate fixture supplies state 2 with base types 0, 4, 1, 2, and 7:

- ARMv7 selector 1: initial 100 + type 0's 1 + type 4's 1 = 102.
- ARMv6 selector 1: initial 100 + type 1's 50 = 150.

The union fixture uses state 0 as anchor and states 1 and 3 as qualifying same-team partners; state 2 has a different team index. For selector 1:

- ARMv7 averages 102, 100, and 101 to 101.
- ARMv6 averages 100, 150, and 100 to 116 by signed integer truncation.

Separate probes remove each partner through its entered bit, ruined flag, non-positive soldier slot, or team-index mismatch. The anchor is counted once, not again as its own partner.

### Casualty-loss partner selection

For anchor state 0 and team-index words `[7, 7, 9, 7]`:

- The full `coalitionMembers` mask is `[false, true, false, true]`, because states 1 and 3 pass `IsUnion(0, partner)`.
- With entered mask `0x02`, the `eligiblePartnerLosses` mask is `[false, true, false, false]`. State 3 still contributes to the side total, but does not receive a proportional loss share because its entered bit is clear.
- With entered mask `0x0A`, both same-team partners are eligible.
- Neutral anchor `-1` returns empty faction masks and uses only soldier slot 4.

This selector intentionally has no ruined-state or per-base soldier-count input: the native casualty-loss loop does not apply the extra `Game +0xA810` and positive-soldier gates used by `GetUnionParam`.
### Rating and casualty probability

With N=7, coalition total 20, and an already-resolved coefficient of 125, the participant cap is 7 and the initial rating is 875.

For attacker ratings `[offense=80, defense=60]` and defender ratings `[offense=45, defense=70]`:

- attacker loss chance: `floor(100 × 45 / (45 + 60)) = 42`;
- defender loss chance: `floor(100 × 80 / (80 + 70)) = 53`.

### MT19937 mapping and draw order

The harness seeds `std::mt19937` with 5489 only to make the test repeatable. This is not the original game's time-based seed. Under that fixture seed, the first ten native-mapped values are `25, 31, 70, 11, 62, 61, 64, 74, 43, 62`. With N=5, side-0 chance 40% and side-1 chance 60%, the test produces 3 and 1 casualties respectively; the next mapped value is 2, showing that ten outputs were consumed. The zero-percent case still consumes all five draws. The added edge test checks that bounds 0 and -1 consume no output, while five 100-percent trials consume exactly five outputs.

The original Game-local engine is separately seeded by its static initializer through `time(0)`. Exact battle replay still requires its runtime seed/state and all earlier guarded calls on that stream; seed 5489 is not evidence of a native runtime sequence.

### Loss allocation

For side total 100, anchor soldiers 50 and partner slots 30 and 20, with 31 casualties, the partner losses are 9 and 6 and the anchor remainder is 16. The resulting soldier slots are `[34, 21, 14, 5, 0]`; the matching dispatch pools become `[64, 36, 19, 9]`.

The minimum-one fixture starts with anchor 1 and partner 99, side total 100 and 50 casualties. The partner loses 49, the anchor reaches zero, and the still-surviving coalition triggers the native safeguard: anchor soldier count becomes 1 and its dispatch pool is overwritten with pending-send 6 + 1 = 7.

The neutral fixture uses only soldier slot 4. A casualty request greater than its 13 soldiers removes those 13 soldiers; the faction dispatch pools remain unchanged.

## Deliberately not claimed

- The portable helper does not model the separate active-state casualty-share accumulator (its native formula is documented in `BATTLE_RESOLUTION_NOTES.md`). The downstream meaning of the `Game +0xA808` aggregate it feeds remains unidentified; the complete `DamageCalculate`/Game state machine is also outside this test layer.
- The tests do not model Sally settlement/ownership side effects, ItemDrop, EventCheck, animations, or the complete `DamageCalculate` / Game state machine.
- The fixed seed 5489 is not the original `time(0)` seed and does not reproduce the Game-local stream after startup or other Game calls. See [BATTLE_RNG_STREAM_NOTES.md](BATTLE_RNG_STREAM_NOTES.md).
- The helper uses safe bounds for the extracted lookup table and rejects invalid or overflowing inputs; it does not reproduce unchecked native out-of-range table reads.
- These tests are arithmetic/state-transition probes, not end-to-end golden battles from a captured map, save, or runtime trace.

Next bounded battle tasks remain separate from this test checkpoint: the open RNG provenance/route-scoring/update-dispatch work in [BATTLE_RNG_STREAM_NOTES.md](BATTLE_RNG_STREAM_NOTES.md); exhaustive Sally invalidation proof; and a captured full-state battle fixture. Do not treat this helper as a portable combat simulator.
