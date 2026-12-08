# Battle arithmetic — deterministic reference fixtures

Status: 9 standalone C++17 golden tests cover the native-confirmed arithmetic primitives. This is a reference model and test harness, not a wired game simulation or a claim that the full DamageCalculate function has been ported.

## Native evidence represented

The primary reference is `docs/BATTLE_RESOLUTION_NOTES.md`. The two executable slices agree on the relevant operations:

- `DamageCalculate(int)`: ARMv7 0x2DEFC, ARMv6 0x2EEA8 (symbol entry may precede the first body instruction by the usual prologue boundary).
- `Common::Random::operator()(int)`: ARMv7 0x3EC68, ARMv6 0x3FF9C.
- `GetUnionParam(..., 1)` supplies the side base coefficient; it depends on the still-un-tabulated `GetUpParam` table and the active union state.
- The casualty trial loop starts at side index 0, performs N calls to `Common::Random(100)`, then advances to side index 1 and performs another N calls.
- Each eligible partner's share uses integer multiplication/division, is capped at the partner's current soldier count, and is subtracted from both its BASE_DATA soldier slot and matching dispatch-pool slot. The anchor receives the remainder.
- When the anchor slot reaches zero but `GetTotalSoldier()` still reports coalition soldiers, the native path restores one in the anchor slot and overwrites that dispatch-pool value with pending-send + 1.
- The neutral defender uses the separate fifth soldier slot at BASE_DATA +0x18; it has no faction dispatch-pool slot.

## What the helper models

`core/simulation/battle_rules.hpp` contains small pure functions:

1. `tryCalculateTrialCount`: sum five temporary soldier slots and calculate `max(5, floor(sum/5))`. The caller decides whether the Sally army amount is admitted to that temporary sum.
2. `tryCalculateParticipantCap`: `min(N, coalitionSoldiers)`.
3. `tryBuildCombatRating`: `participantCap * unionParam`; positive Battle adds 100 to both ratings; positive Offense multiplies offense by 3; positive Defense multiplies defense by 3. The GetUnionParam table result is an explicit input, not fabricated here.
4. `tryCalculateLossChancePercent`: integer floor of `100 * opponentOffense / (opponentOffense + ownDefense)`.
5. `nativeRandomFromOutput` / `nativeRandomValue`: reproduce the native `(mt19937_output >> 4) % n` mapping and the no-draw result of zero for `n <= 0`.
6. `tryRollBattleTrials`: consume N draws for side slot 0, then N draws for side slot 1. Draws are consumed even when a side's chance is 0%.
7. `tryApplyCoalitionLosses`: apply explicitly supplied coalition membership and loss-eligible partner masks. Membership comes from direct IsUnion relationships; the eligible mask is supplied separately because the native routine also checks its alliance-option bits. It does not attempt to reconstruct Game's union or option state.

The helper rejects invalid or overflowing test inputs rather than relying on C++ signed-overflow behavior. Golden fixtures stay within the native 32-bit arithmetic range observed for game values. This is a deliberate safety boundary, not a claim about undocumented extreme-value behavior.

## Golden fixture values

All fixture values below are synthetic arithmetic probes. They are not claimed to be a captured map or save-state.

### Trial count and rating

Temporary soldier slots `[10, 20, 30, 40, 50]` sum to 150, so N is 30. A zero sum still gives the native minimum N=5.

An attacker probe uses cap 31, unionParam 120 and positive Battle/Offense counters:
- base rating: 31 × 120 = 3720;
- Battle: 3720 + 100 = 3820 for offense and defense;
- Offense: 3820 × 3 = 11460 offense; defense remains 3820.

A defender probe uses cap 21, unionParam 110 and positive Battle/Defense counters:
- base rating: 21 × 110 = 2310;
- Battle: 2310 + 100 = 2410;
- Defense: 2410 × 3 = 7230 defense; offense remains 2410.

The corresponding integer chance probes yield:
- attacker loss chance: floor(100 × 2410 / (2410 + 3820)) = 38;
- defender loss chance: floor(100 × 11460 / (11460 + 7230)) = 61.

### MT19937 call order

The harness seeds `std::mt19937` with 5489 solely to make the fixture repeatable. This engine produces the same MT19937 sequence as the Boost engine instantiated by the original binary for the same explicit seed. The first ten native-mapped values are:

`25, 31, 70, 11, 62, 61, 64, 74, 43, 62`

With N=5, side0 chance 40% and side1 chance 60%, the fixture gives 3 and 1 casualties respectively. The next mapped value is 2, which proves that exactly ten engine outputs were consumed.

Important runtime distinction: the original `Random.mm` static initialization seeds its Boost MT engine from `time(0)`. The fixed 5489 seed is a reproducible test seed, not the original game's fixed seed. Full run parity still requires capturing/reproducing the runtime seed and every earlier random draw, including draws from unrelated game systems.

### Loss allocation

For side total 100, anchor soldiers 50 and partner slots 30 and 20, with 31 casualties:
- partner shares: floor(30×31/100)=9 and floor(20×31/100)=6;
- anchor remainder: 31−9−6=16;
- soldier slots become `[34, 21, 14, 5, 0]`;
- dispatch slots become `[64, 36, 19, 9]`.

The minimum-one fixture starts with anchor 1 and partner 99, side total 100 and 50 casualties:
- partner share is 49;
- anchor remainder is 1, leaving its slot at zero;
- partner still has 50, so the native safeguard restores anchor soldier count to 1;
- anchor dispatch pool is overwritten with pending-send 6 + 1 = 7.

The neutral fixture uses only slot 4 and verifies that faction dispatch pools are untouched.

## Deliberately not claimed

- Exact `GetUpParam` static table contents are not yet extracted into the helper.
- The helper does not resolve `GetUnionParam`, alliance membership or option masks; those remain inputs from the recovered native state.
- The harness does not model Sally settlement/ownership side effects, ItemDrop, EventCheck, animations, or the complete Game object.
- The fixed test seed does not equal the original time-based runtime seed.
- These tests validate proven primitives; they are not yet end-to-end golden battles from a captured original-game state.

Next bounded task: extract and document the static `GetUpParam` table, then add a fixture that derives the real side coefficients from base-type counts rather than passing synthetic unionParam values.
