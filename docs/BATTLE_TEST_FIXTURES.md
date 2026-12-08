# Battle arithmetic — deterministic reference fixtures

Status: 14 standalone C++17 golden tests cover the native-confirmed arithmetic and GetUpParam aggregation primitives. This is a reference layer and test harness, not a wired game simulation or a claim that the full DamageCalculate function has been ported.

## Native evidence represented

The primary reference is `docs/BATTLE_RESOLUTION_NOTES.md`. The two executable slices agree on the relevant operations:

- `DamageCalculate(int)`: ARMv7 0x2DEFC, ARMv6 0x2EEA8 (symbol entry may precede the first body instruction by the usual prologue boundary).
- `Common::Random::operator()(int)`: ARMv7 0x3EC68, ARMv6 0x3FF9C.
- `GetUnionParam(..., 1)` supplies the side base coefficient; its per-state `GetUpParam` contribution now has an extracted eight-row, three-column lookup table for each Mach-O slice. The ARMv6 and ARMv7 table values differ; see `docs/BATTLE_RESOLUTION_NOTES.md`.
- The casualty trial loop starts at side index 0, performs N calls to `Common::Random(100)`, then advances to side index 1 and performs another N calls.
- Each eligible partner's share uses integer multiplication/division, is capped at the partner's current soldier count, and is subtracted from both its BASE_DATA soldier slot and matching dispatch-pool slot. The anchor receives the remainder.
- When the anchor slot reaches zero but `GetTotalSoldier()` still reports coalition soldiers, the native path restores one in the anchor slot and overwrites that dispatch-pool value with pending-send + 1.
- The neutral defender uses the separate fifth soldier slot at BASE_DATA +0x18; it has no faction dispatch-pool slot.

## Extracted GetUpParam lookup — wired into the helper

The original binary has architecture-specific constants. The eight rows below are in baseTypeIndex order; selector 1 is the middle value.

| Type | ARMv7 (selector 0,1,2) | ARMv6 (selector 0,1,2) |
|---:|---|---|
| 0 | (1, 1, 0) | (50, 0, 0) |
| 1 | (0, 0, 0) | (50, 50, 0) |
| 2 | (1, 0, 0) | (50, 0, 100) |
| 3 | (0, 0, 0) | (50, 0, 0) |
| 4 | (0, 1, 0) | (50, 0, 0) |
| 5 | (0, 0, 0) | (50, 0, 0) |
| 6 | (0, 0, 0) | (50, 0, 0) |
| 7 | (0, 0, 0) | (50, 0, 0) |

Both slices compute `baseTypeIndex * 3 + selector`. `GetSolPow()` passes selector 1, and `GetUpParam(state,1)` starts at 100 then adds the middle-column value for each owned base. `core/battle/battle_math.hpp` now exposes two explicit profiles (`NativeBattleSlice::armv6` / `armv7`) and `getUpParamForState()`, which scans the 100 base records, filters by owner, and uses the selected slice's extracted table. Exact pointer derivation, instructions, and resource hashes are in `docs/BATTLE_RESOLUTION_NOTES.md`.

All 78 sections in the four supplied indexed map packs were checked: 13 map.dat, 12 trial_map.dat, 13 tgs2009_map.dat, and 40 freemap.dat. Across 7,800 seed slots there are 2,628 occupied BASE_DATA records, all with type indices 0..6; type 7 is present in the lookup table but absent from the bundled seed records. This does not exclude runtime/script type changes.

**Do not implement one shared table.** The current battle helper still accepts a resolved union parameter as an input; no architecture-specific GetUpParam fixture is in the code yet. First confirm whether the script/base-type mutation path can assign type 7, then add explicit ARMv6 and ARMv7 owned-base aggregation fixtures and decide how the portable core selects its original-slice compatibility profile.

## What the helper models

`core/battle/battle_math.hpp` contains small native-reference functions:

1. `casualtyTrialCount(fiveSlots, temporaryArmyBonus)`: sums the five temporary soldier slots, optionally with the gated Sally army contribution, then calculates `max(5, floor(sum/5))`.
2. `participantCap` and `initialSideRating`: calculate `min(N, coalitionSoldiers)` and multiply by the already-resolved `GetUnionParam(..., 1)` value.
3. `applyItemRatingModifiers`: positive Battle adds 100 to both ratings before positive Offense and Defense independently multiply their corresponding rating by three.
4. `casualtyChancePercent`, `attackerCasualtyChancePercent`, and `defenderCasualtyChancePercent`: preserve the native integer ratios and truncation.
5. `nativeRandomRollFromOutput` and `nativeRandomValue`: reproduce `(mt19937_output >> 4) % n`; the engine overload consumes one output for positive n and no output for n <= 0.
6. `tryRollBattleTrials`: consume N engine outputs for side slot 0, then N for side slot 1, including at 0% chance.
7. `tryApplyCoalitionLosses`: update the anchor and eligible direct coalition partner soldier slots and matching dispatch pools; apply the anchor remainder and native minimum-one fallback.

The allocation helper takes direct coalition membership and the separate eligible-partner mask as inputs. The latter is separate because the native routine also checks alliance-option bits. It does not reconstruct Game's union or option state.

The helper rejects invalid or overflowing test inputs rather than relying on C++ signed-overflow behavior. Golden fixtures stay within the native 32-bit arithmetic range observed for game values. This is a deliberate safety boundary, not a claim about undocumented extreme-value behavior.

## Golden fixture values

All fixture values below are synthetic arithmetic probes. They are not claimed to be a captured map or save-state.

### Trial count and rating

Temporary soldier slots `[10, 20, 30, 40, 50]` sum to 150, so N is 30. A zero sum still gives the native minimum N=5.

The test suite checks participant caps and item modifiers with synthetic inputs. It also checks the chance ratios with attacker ratings `[offense=80, defense=60]` and defender ratings `[offense=45, defense=70]`:

- attacker loss chance: `floor(100 × 45 / (45 + 60)) = 42`;
- defender loss chance: `floor(100 × 80 / (80 + 70)) = 53`.

### MT19937 call order

The harness seeds `std::mt19937` with 5489 solely to make the fixture repeatable. This engine produces the same MT19937 sequence as the Boost engine instantiated by the original binary for the same explicit seed. The first ten native-mapped values are:

`25, 31, 70, 11, 62, 61, 64, 74, 43, 62`

With N=5, side0 chance 40% and side1 chance 60%, the fixture gives 3 and 1 casualties respectively. The next mapped value is 2, proving that exactly ten engine outputs were consumed. A separate 0% test confirms that all five outputs are still consumed; the next mapped value is 61.

Important runtime distinction: the original `Random.mm` static initialization seeds its Boost MT engine from `time(0)`. The fixed 5489 seed is a reproducible test seed, not the original game's fixed seed. Full run parity still requires capturing/reproducing the runtime seed and every earlier random draw, including draws from unrelated game systems.

### Loss allocation

For side total 100, anchor soldiers 50 and partner slots 30 and 20, with 31 casualties:

- partner shares: `floor(30×31/100)=9` and `floor(20×31/100)=6`;
- anchor remainder: `31−9−6=16`;
- soldier slots become `[34, 21, 14, 5, 0]`;
- dispatch slots become `[64, 36, 19, 9]`.

The minimum-one fixture starts with anchor 1 and partner 99, side total 100 and 50 casualties. The partner loses 49, the anchor remainder removes its last soldier, and the still-surviving coalition triggers the native safeguard: anchor soldier count becomes 1 and its dispatch pool is overwritten with pending-send 6 + 1 = 7.

The neutral fixture uses only slot 4 and verifies that faction dispatch pools are untouched.

## Deliberately not claimed

- `GetUnionParam` union/option selection and averaging are not reconstructed by this helper; callers still provide the resolved union parameter to `initialSideRating()`.
- The helper does not resolve `GetUnionParam`, alliance membership or option masks; those remain inputs from the recovered native state.
- The harness does not model Sally settlement/ownership side effects, ItemDrop, EventCheck, animations, or the complete Game object.
- The fixed test seed does not equal the original time-based runtime seed or cross-system random stream.
- These tests validate proven primitives; they are not yet end-to-end golden battles from a captured original-game state.

Next bounded task: trace the remaining `GetUnionParam(baseIndex, state, 1)` partner-selection and option-mask logic, then add a small fixture that combines the already-tested architecture-specific `GetUpParam` values with the native partner-inclusion and integer-averaging rules. Keep this separate from a full Game/DamageCalculate port.
