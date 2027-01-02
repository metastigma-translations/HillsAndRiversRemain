#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>

namespace hills_and_rivers::battle {

inline constexpr std::int32_t kMinimumCasualtyTrials = 5;
inline constexpr std::size_t kBaseDataRecordCount = 100;

struct CombatRatings {
    std::int32_t offense{0};
    std::int32_t defense{0};
};

namespace result_point_detail {

[[nodiscard]] inline std::int32_t signedFromBits(std::uint32_t bits) noexcept {
    std::int32_t result = 0;
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

[[nodiscard]] inline std::int32_t nativeMultiplyBy40(
    std::int32_t value) noexcept {
    const std::uint32_t bits = static_cast<std::uint32_t>(value);
    // ARM sequence: (value << 5) + (value << 3), modulo 2^32.
    return signedFromBits((bits << 5u) + (bits << 3u));
}

[[nodiscard]] inline std::int32_t nativeMultiplyBy10(
    std::int32_t value) noexcept {
    const std::uint32_t bits = static_cast<std::uint32_t>(value);
    // ARM sequence: (value << 3) + (value << 1), modulo 2^32.
    return signedFromBits((bits << 3u) + (bits << 1u));
}

[[nodiscard]] inline std::int32_t wrapMultiply(
    std::int32_t lhs, std::int32_t rhs) noexcept {
    const std::uint32_t product =
        static_cast<std::uint32_t>(lhs) * static_cast<std::uint32_t>(rhs);
    return signedFromBits(product);
}

[[nodiscard]] inline std::int32_t wrapAdd(
    std::int32_t lhs, std::int32_t rhs) noexcept {
    const std::uint32_t sum =
        static_cast<std::uint32_t>(lhs) + static_cast<std::uint32_t>(rhs);
    return signedFromBits(sum);
}

[[nodiscard]] inline std::int32_t wrapSubtract(
    std::int32_t lhs, std::int32_t rhs) noexcept {
    const std::uint32_t difference =
        static_cast<std::uint32_t>(lhs) - static_cast<std::uint32_t>(rhs);
    return signedFromBits(difference);
}

} // namespace result_point_detail

// Exact Scene::Game::calcSoldierPoint() arithmetic from both ARM slices.
// Counter products wrap as signed 32-bit ARM instructions do; denominator
// values <= 9 are replaced by 10; __divsi3 truncates toward zero; only the
// upper result bound is clamped. In particular, negative inputs/results are
// not normalized or lower-clamped.
[[nodiscard]] inline std::int32_t calcSoldierPointFromCounters(
    const std::array<std::int32_t, 2>& counters) noexcept {
    const std::int32_t numerator =
        result_point_detail::nativeMultiplyBy40(counters[0]);
    const std::int32_t nativeDenominator =
        result_point_detail::nativeMultiplyBy10(counters[1]);
    const std::int32_t denominator = nativeDenominator > 9
        ? nativeDenominator : 10;

    // denominator is guaranteed positive and at least 10, so INT_MIN / -1
    // cannot occur and signed C++ division matches ARM __divsi3 here.
    const std::int32_t score = numerator / denominator + 1;
    return score > 10 ? 10 : score;
}

// Exact Scene::Game::calcTimePoint() formula from both ARM slices.
// GetBaseTotal is the number of the 100 BASE_DATA rows whose baseTypeIndex
// is not -1. The raw +0xA7FC word is divided by 30 (signed truncation toward
// zero); factor * quotient and 35000 - product are native 32-bit operations.
// The remaining budget is floored at zero, converted at 3500 per point, and
// capped only at the upper bound ten.
[[nodiscard]] inline std::optional<std::int32_t> calcTimePointFromNativeInputs(
    std::int32_t rawGameWordA7FC,
    std::int32_t occupiedBaseCount) noexcept {
    if (occupiedBaseCount < 0 ||
        occupiedBaseCount > static_cast<std::int32_t>(kBaseDataRecordCount)) {
        return std::nullopt;
    }

    const std::int32_t adjustedBaseCount = 63 - occupiedBaseCount;
    const std::int32_t multiplier =
        adjustedBaseCount > 4 ? adjustedBaseCount : 5;
    const std::int32_t turnBlocks = rawGameWordA7FC / 30;
    const std::int32_t elapsed =
        result_point_detail::wrapMultiply(multiplier, turnBlocks);
    const std::int32_t rawRemaining =
        result_point_detail::wrapSubtract(35000, elapsed);
    const std::int32_t remaining = rawRemaining >= 0 ? rawRemaining : 0;

    // Native subtracts one before signed division by 3500, then adds one.
    // For a zero budget, -1 / 3500 truncates toward zero and still yields 1.
    const std::int32_t score = ((remaining - 1) / 3500) + 1;
    return score > 10 ? 10 : score;
}

// Native toResultScene() adds time and soldier points with ARM 32-bit ADD,
// then forms (total - 1), divides by five with signed truncation toward zero,
// and computes 3 - bucket. The total and subtraction both wrap at 32 bits.
struct NativeResultPointProjection {
    std::int32_t timePoint{0};
    std::int32_t soldierPoint{0};
    std::int32_t combinedTotal{0};
    std::int32_t resultTier{0};
};

[[nodiscard]] inline NativeResultPointProjection projectNativeResultPoints(
    std::int32_t timePoint,
    std::int32_t soldierPoint) noexcept {
    const std::int32_t combinedTotal =
        result_point_detail::wrapAdd(timePoint, soldierPoint);
    const std::int32_t tierNumerator =
        result_point_detail::wrapSubtract(combinedTotal, 1);
    const std::int32_t tierBucket = tierNumerator / 5;
    return NativeResultPointProjection{
        timePoint,
        soldierPoint,
        combinedTotal,
        3 - tierBucket
    };
}

// Result::toResultScene() passes the minute and second components from the
// raw Game +0xA7FC counter to Result::getTimeText(). ARM's signed magic-divide
// sequences are equivalent to truncating division by 1800 and by 30.
struct NativeResultTimeParts {
    std::int32_t minutes{0};
    std::int32_t seconds{0};
};

[[nodiscard]] inline NativeResultTimeParts projectNativeResultTimeParts(
    std::int32_t rawGameWordA7FC) noexcept {
    const std::int32_t totalMinutes = rawGameWordA7FC / 1800;
    const std::int32_t elapsedHours = totalMinutes / 60;
    const std::int32_t minutePart = totalMinutes - elapsedHours * 60;

    const std::int32_t totalSeconds = rawGameWordA7FC / 30;
    const std::int32_t elapsedMinutes = totalSeconds / 60;
    const std::int32_t secondPart = totalSeconds - elapsedMinutes * 60;

    return NativeResultTimeParts{minutePart, secondPart};
}

// GetUpParam's table is stored at different virtual addresses in the two
// original universal-binary slices, but the 24 signed 32-bit values are byte-for-byte
// identical. Keep the slice selector explicit because the call/literal addresses
// differ; both profiles intentionally carry the same extracted coefficients.
enum class NativeBattleSlice : std::uint8_t {
    armv6,
    armv7
};

inline constexpr std::size_t kGetUpParamBaseTypeCount = 8;
inline constexpr std::size_t kGetUpParamSelectorCount = 3;

using GetUpParamTable = std::array<
    std::int32_t,
    kGetUpParamBaseTypeCount * kGetUpParamSelectorCount>;

inline constexpr GetUpParamTable kGetUpParamArmv7{{
    50, 0, 0,
    50, 50, 0,
    50, 0, 100,
    50, 0, 0,
    50, 0, 0,
    50, 0, 0,
    50, 0, 0,
    50, 0, 0
}};

inline constexpr GetUpParamTable kGetUpParamArmv6{{
    50, 0, 0,
    50, 50, 0,
    50, 0, 100,
    50, 0, 0,
    50, 0, 0,
    50, 0, 0,
    50, 0, 0,
    50, 0, 0
}};

struct BaseTypeOwnerRecord {
    std::int32_t baseTypeIndex{-1};
    std::int32_t ownerStateIndex{-1};
};

using BaseTypeOwnerRecords =
    std::array<BaseTypeOwnerRecord, kBaseDataRecordCount>;

[[nodiscard]] inline const GetUpParamTable* getUpParamTable(
    NativeBattleSlice slice) noexcept
{
    switch (slice) {
    case NativeBattleSlice::armv6:
        return &kGetUpParamArmv6;
    case NativeBattleSlice::armv7:
        return &kGetUpParamArmv7;
    }
    return nullptr;
}

// Safe reference to GetUpParam(state, selector). Native code scans all 100
// BASE_DATA records, ignores empty baseTypeIndex==-1 records, filters by owner,
// then looks up baseTypeIndex*3+selector. The original handler has no bounds
// check on either the selector or baseTypeIndex; this portable helper rejects
// values outside the extracted table window instead of reading out of bounds.
[[nodiscard]] inline std::optional<std::int32_t> getUpParamForState(
    NativeBattleSlice slice,
    std::int32_t stateIndex,
    std::int32_t selector,
    const BaseTypeOwnerRecords& bases) noexcept
{
    const GetUpParamTable* table = getUpParamTable(slice);
    if (table == nullptr || stateIndex < 0 || stateIndex >= 4 ||
        selector < 0 ||
        selector >= static_cast<std::int32_t>(kGetUpParamSelectorCount)) {
        return std::nullopt;
    }

    std::int64_t result = selector != 0 ? 100 : 0;
    for (const BaseTypeOwnerRecord& base : bases) {
        if (base.baseTypeIndex == -1 || base.ownerStateIndex != stateIndex) {
            continue;
        }
        if (base.baseTypeIndex < 0 ||
            base.baseTypeIndex >= static_cast<std::int32_t>(
                kGetUpParamBaseTypeCount)) {
            return std::nullopt;
        }

        const std::size_t index =
            static_cast<std::size_t>(base.baseTypeIndex) *
                kGetUpParamSelectorCount +
            static_cast<std::size_t>(selector);
        result += (*table)[index];
        if (result < std::numeric_limits<std::int32_t>::min() ||
            result > std::numeric_limits<std::int32_t>::max()) {
            return std::nullopt;
        }
    }

    return static_cast<std::int32_t>(result);
}

namespace battle_math_detail {

[[nodiscard]] inline std::uint32_t int32Bits(std::int32_t value) noexcept {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

[[nodiscard]] inline std::int32_t signedInt32(std::uint32_t bits) noexcept {
    std::int32_t value = 0;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

// The original ARM implementation uses 32-bit ADD/MUL instructions before
// its signed __divsi3 calls. Preserve their modulo-2^32 result explicitly.
[[nodiscard]] inline std::int32_t wrapAdd(
    std::int32_t left, std::int32_t right) noexcept {
    return signedInt32(int32Bits(left) + int32Bits(right));
}

[[nodiscard]] inline std::int32_t wrapMultiply(
    std::int32_t left, std::int32_t right) noexcept {
    return signedInt32(int32Bits(left) * int32Bits(right));
}

[[nodiscard]] inline std::int32_t wrapSubtract(
    std::int32_t left, std::int32_t right) noexcept {
    return signedInt32(int32Bits(left) - int32Bits(right));
}

} // namespace battle_math_detail

// Scene::Game::GetSolPow(soldiers,state). Neutral state -1 returns the raw
// soldier count. Faction states use GetUpParam(state,1), then perform the
// native signed 32-bit expression:
//   trunc0( (2 * soldiers) * trunc0((100 * u) / (u + 100)) / 100 ).
// Invalid faction selectors follow native GetUpParam's zero return; malformed
// table data and a zero division denominator are rejected by this adapter.
[[nodiscard]] inline std::optional<std::int32_t> getSolPowForState(
    NativeBattleSlice slice,
    std::int32_t soldiers,
    std::int32_t stateIndex,
    const BaseTypeOwnerRecords& bases) noexcept
{
    if (stateIndex == -1) return soldiers;
    if (stateIndex < 0 || stateIndex >= 4) return 0;

    const auto upParam = getUpParamForState(slice, stateIndex, 1, bases);
    if (!upParam.has_value()) return std::nullopt;

    const std::int32_t denominator =
        battle_math_detail::wrapAdd(*upParam, 100);
    if (denominator == 0) return std::nullopt;

    const std::int32_t numerator =
        battle_math_detail::wrapMultiply(*upParam, 100);
    // Signed integer division in both ARM slices truncates toward zero.
    const std::int32_t coefficient = numerator / denominator;
    const std::int32_t doubledSoldiers =
        battle_math_detail::wrapMultiply(soldiers, 2);
    const std::int32_t scaled =
        battle_math_detail::wrapMultiply(doubledSoldiers, coefficient);
    return scaled / 100;
}


// Native state used by GetUnionParam's partner gates. teamIndex is STATE_DATA
// +0x00; ruined mirrors Game +0xA810; entered membership is supplied separately
// as Game +0xA7EC's bit mask.
struct UnionParamState {
    std::int32_t teamIndex{-1};
    bool ruined{false};
};

struct UnionParamContext {
    std::uint32_t enteredStateMask{0};
    std::array<UnionParamState, 4> states{};
    // The four faction counts from BASE_DATA +0x08..+0x14 at this base.
    std::array<std::int32_t, 4> baseSoldiers{};
};

// Safe, data-driven reconstruction of GetUnionParam(baseIndex, state, selector).
// Native partner order is 0,1,2,3. A partner contributes one equally weighted
// GetUpParam value only if it is not ruined, its entered-mask bit is set, its
// soldier slot at this base is positive, and IsUnion(anchor, partner) succeeds.
// The result is a signed integer average (truncation toward zero). The neutral
// anchor returns 100 before selector/base lookup; an invalid native state
// index logs and returns 0. Invalid data outside the reconstructed domain is
// rejected instead of indexing native arrays out of bounds.
[[nodiscard]] inline std::optional<std::int32_t> getUnionParamForState(
    NativeBattleSlice slice,
    std::int32_t baseIndex,
    std::int32_t stateIndex,
    std::int32_t selector,
    const BaseTypeOwnerRecords& bases,
    const UnionParamContext& context) noexcept
{
    if (stateIndex < -1 || stateIndex >= 4) {
        return 0;
    }
    if (stateIndex == -1) {
        return 100;
    }
    if (baseIndex < 0 ||
        baseIndex >= static_cast<std::int32_t>(kBaseDataRecordCount) ||
        selector < 0 ||
        selector >= static_cast<std::int32_t>(kGetUpParamSelectorCount)) {
        return std::nullopt;
    }

    const auto anchorValue =
        getUpParamForState(slice, stateIndex, selector, bases);
    if (!anchorValue) {
        return std::nullopt;
    }

    std::int64_t sum = *anchorValue;
    std::int32_t divisor = 1;

    for (std::size_t partner = 0; partner < 4; ++partner) {
        const UnionParamState& candidate = context.states[partner];

        // This order matches the native branches: ruin flag, entered mask,
        // positive BASE_DATA soldier count, then IsUnion(teamIndex equality).
        if (candidate.ruined) {
            continue;
        }
        const std::uint32_t partnerBit =
            std::uint32_t{1} << static_cast<unsigned int>(partner);
        if ((context.enteredStateMask & partnerBit) == 0) {
            continue;
        }
        if (context.baseSoldiers[partner] <= 0) {
            continue;
        }

        // IsUnion rejects equal state indices and either index == -1; here
        // partner is 0..3 and the anchor has already been validated likewise.
        if (static_cast<std::int32_t>(partner) == stateIndex ||
            context.states[static_cast<std::size_t>(stateIndex)].teamIndex !=
                candidate.teamIndex) {
            continue;
        }

        const auto partnerValue = getUpParamForState(
            slice, static_cast<std::int32_t>(partner), selector, bases);
        if (!partnerValue) {
            return std::nullopt;
        }
        sum += *partnerValue;
        if (sum < std::numeric_limits<std::int32_t>::min() ||
            sum > std::numeric_limits<std::int32_t>::max()) {
            return std::nullopt;
        }
        ++divisor;
    }

    // C++ signed division truncates toward zero, matching __divsi3.
    return static_cast<std::int32_t>(sum / divisor);
}

// DamageCalculate builds a temporary five-slot sum. For the selected active
// Sally Base only, the caller may add ARMY_DATA[index].soldiers to the active
// faction's temporary slot before calling this function. Pass zero otherwise.
// Negative values and sums outside the native signed 32-bit domain are
// rejected rather than assigned invented behavior.
[[nodiscard]] inline std::optional<std::int32_t> casualtyTrialCount(
    const std::array<std::int32_t, 5>& soldierSlots,
    std::int32_t temporaryArmyBonus = 0) noexcept
{
    if (temporaryArmyBonus < 0) {
        return std::nullopt;
    }

    std::int64_t total = temporaryArmyBonus;
    for (const std::int32_t soldiers : soldierSlots) {
        if (soldiers < 0) {
            return std::nullopt;
        }
        total += soldiers;
    }

    if (total > std::numeric_limits<std::int32_t>::max()) {
        return std::nullopt;
    }

    const auto divided = static_cast<std::int32_t>(total / 5);
    return std::max(kMinimumCasualtyTrials, divided);
}

// Each side starts from min(N, coalition soldiers) * GetUnionParam(..., 1).
// getUpParamForState() provides the native per-state GetUpParam term for either
// original slice; getUnionParamForState() resolves the native partner gates and
// equal-weight average from the supplied game-state inputs.
[[nodiscard]] inline std::optional<std::int32_t> participantCap(
    std::int32_t trialCount,
    std::int32_t coalitionSoldiers) noexcept
{
    if (trialCount < 0 || coalitionSoldiers < 0) {
        return std::nullopt;
    }
    return std::min(trialCount, coalitionSoldiers);
}

[[nodiscard]] inline std::optional<std::int32_t> initialSideRating(
    std::int32_t trialCount,
    std::int32_t coalitionSoldiers,
    std::int32_t unionParameter) noexcept
{
    if (unionParameter < 0) {
        return std::nullopt;
    }

    const auto cap = participantCap(trialCount, coalitionSoldiers);
    if (!cap) {
        return std::nullopt;
    }

    const std::int64_t rating =
        static_cast<std::int64_t>(*cap) * unionParameter;
    if (rating > std::numeric_limits<std::int32_t>::max()) {
        return std::nullopt;
    }
    return static_cast<std::int32_t>(rating);
}

// Native order: Battle adds 100 to both ratings first; then Offense and
// Defense independently multiply their respective rating by three.
[[nodiscard]] inline std::optional<CombatRatings> applyItemRatingModifiers(
    std::int32_t baseRating,
    std::int32_t battleCounter,
    std::int32_t offenseCounter,
    std::int32_t defenseCounter) noexcept
{
    if (baseRating < 0) {
        return std::nullopt;
    }

    std::int64_t offense = baseRating;
    std::int64_t defense = baseRating;

    if (battleCounter > 0) {
        offense += 100;
        defense += 100;
    }
    if (offenseCounter > 0) {
        offense *= 3;
    }
    if (defenseCounter > 0) {
        defense *= 3;
    }

    if (offense > std::numeric_limits<std::int32_t>::max() ||
        defense > std::numeric_limits<std::int32_t>::max()) {
        return std::nullopt;
    }

    return CombatRatings{
        static_cast<std::int32_t>(offense),
        static_cast<std::int32_t>(defense)
    };
}

// Native integer percentage: floor(100 * numerator / (numerator + other)).
// The two named wrappers below identify which combat ratings feed each side.
[[nodiscard]] inline std::optional<std::int32_t> casualtyChancePercent(
    std::int32_t numeratorRating,
    std::int32_t otherRating) noexcept
{
    if (numeratorRating < 0 || otherRating < 0) {
        return std::nullopt;
    }

    const std::int64_t denominator =
        static_cast<std::int64_t>(numeratorRating) + otherRating;
    if (denominator == 0) {
        return std::nullopt;
    }

    const std::int64_t numerator =
        static_cast<std::int64_t>(100) * numeratorRating;
    return static_cast<std::int32_t>(numerator / denominator);
}

[[nodiscard]] inline std::optional<std::int32_t> attackerCasualtyChancePercent(
    const CombatRatings& attacker,
    const CombatRatings& defender) noexcept
{
    return casualtyChancePercent(defender.offense, attacker.defense);
}

[[nodiscard]] inline std::optional<std::int32_t> defenderCasualtyChancePercent(
    const CombatRatings& attacker,
    const CombatRatings& defender) noexcept
{
    return casualtyChancePercent(attacker.offense, defender.defense);
}

// Common::Random::operator()(n) returns zero for n <= 0. For positive n,
// Boost MT19937's raw 32-bit output is shifted right by four and reduced
// modulo n. This helper accepts a raw engine output; it does not seed or
// advance an MT19937 engine.
[[nodiscard]] inline std::uint32_t nativeRandomRollFromOutput(
    std::uint32_t mtOutput,
    std::int32_t exclusiveUpperBound) noexcept
{
    if (exclusiveUpperBound <= 0) {
        return 0;
    }
    return (mtOutput >> 4) % static_cast<std::uint32_t>(exclusiveUpperBound);
}

[[nodiscard]] inline bool isCasualtyTrialHit(
    std::uint32_t mtOutput,
    std::int32_t exclusiveUpperBound,
    std::int32_t chancePercent) noexcept
{
    return static_cast<std::int32_t>(
        nativeRandomRollFromOutput(mtOutput, exclusiveUpperBound)) < chancePercent;
}

// Count hits in a caller-supplied slice of raw MT outputs. DamageCalculate
// consumes N outputs for the attacker first, then N for the defender; callers
// preserve that ordering when supplying slices. The global MT state/seed is
// deliberately outside this stateless arithmetic helper.
[[nodiscard]] inline std::size_t countCasualtyHits(
    const std::uint32_t* mtOutputs,
    std::size_t outputCount,
    std::int32_t exclusiveUpperBound,
    std::int32_t chancePercent) noexcept
{
    if (mtOutputs == nullptr && outputCount != 0) {
        return 0;
    }

    std::size_t hits = 0;
    for (std::size_t i = 0; i < outputCount; ++i) {
        if (isCasualtyTrialHit(
                mtOutputs[i], exclusiveUpperBound, chancePercent)) {
            ++hits;
        }
    }
    return hits;
}

// Proportional allied loss: min(member soldiers,
// floor(member soldiers * side casualties / coalition total)).
[[nodiscard]] inline std::optional<std::int32_t> proportionalLossShare(
    std::int32_t memberSoldiers,
    std::int32_t sideCasualties,
    std::int32_t coalitionTotal) noexcept
{
    if (memberSoldiers < 0 || sideCasualties < 0 || coalitionTotal <= 0) {
        return std::nullopt;
    }

    const std::int64_t rawShare =
        static_cast<std::int64_t>(memberSoldiers) * sideCasualties /
        coalitionTotal;
    return static_cast<std::int32_t>(
        std::min<std::int64_t>(memberSoldiers, rawShare));
}

// The anchor receives the casualties left after partner shares, capped at
// its available soldiers. The separate native minimum-one safeguard (which
// can restore an anchor slot and set dispatch to pending + 1) is stateful and
// is not folded into this arithmetic-only helper.
[[nodiscard]] inline std::optional<std::int32_t> anchorLossRemainder(
    std::int32_t sideCasualties,
    std::int32_t partnerLossesAssigned,
    std::int32_t anchorSoldiers) noexcept
{
    if (sideCasualties < 0 || partnerLossesAssigned < 0 || anchorSoldiers < 0) {
        return std::nullopt;
    }

    const std::int32_t remaining =
        std::max<std::int32_t>(0, sideCasualties - partnerLossesAssigned);
    return std::min(anchorSoldiers, remaining);
}


// Stateful, slot-aware casualty application. coalitionMembers represents all
// direct IsUnion partners that contribute to GetTotalSoldier; eligiblePartnerLosses
// is the subset whose entered-state mask bit allows proportional loss sharing.
struct BattleLossState {
    std::array<std::int32_t, 5> soldiers{};
    std::array<std::int32_t, 4> dispatchPool{};
    std::array<std::int32_t, 4> pendingSend{};
};

struct CasualtyLossPartnerSelection {
    // All direct same-team partners contribute to GetTotalSoldier's side total,
    // whether or not their entered-state bit is set.
    std::array<bool, 4> coalitionMembers{};
    // Only entered same-team partners receive a proportional casualty share.
    std::array<bool, 4> eligiblePartnerLosses{};
};

// Resolve the two distinct native sets used by ordinary DamageCalculate:
// GetTotalSoldier counts every direct IsUnion partner, while the subsequent
// loss loop additionally requires that partner's Game +0xA7EC bit. Unlike
// GetUnionParam, this loss loop does not test Game +0xA810 or require positive
// soldiers before selecting a partner. A neutral anchor (-1) has no faction
// partner set and uses the separate fifth soldier slot.
[[nodiscard]] inline std::optional<CasualtyLossPartnerSelection>
resolveCasualtyLossPartnerSelection(
    std::int32_t anchorStateIndex,
    std::uint32_t enteredStateMask,
    const std::array<std::int32_t, 4>& teamIndices) noexcept
{
    if (anchorStateIndex < -1 || anchorStateIndex >= 4) {
        return std::nullopt;
    }

    CasualtyLossPartnerSelection selection{};
    if (anchorStateIndex == -1) {
        return selection;
    }

    for (std::size_t partner = 0; partner < 4; ++partner) {
        const std::int32_t partnerIndex =
            static_cast<std::int32_t>(partner);
        if (partnerIndex == anchorStateIndex ||
            teamIndices[partner] !=
                teamIndices[static_cast<std::size_t>(anchorStateIndex)]) {
            continue;
        }

        selection.coalitionMembers[partner] = true;
        const std::uint32_t partnerBit =
            std::uint32_t{1} << static_cast<unsigned int>(partner);
        if ((enteredStateMask & partnerBit) != 0) {
            selection.eligiblePartnerLosses[partner] = true;
        }
    }

    return selection;
}

struct CoalitionLossRules {
    std::size_t anchorSlot{0}; // 0..3 faction, 4 neutral
    std::int32_t sideTotal{0};
    // Supply both masks from resolveCasualtyLossPartnerSelection().
    std::array<bool, 4> coalitionMembers{};
    std::array<bool, 4> eligiblePartnerLosses{};
};

struct CoalitionLossResult {
    std::int32_t partnerLosses{0};
    std::int32_t anchorLosses{0};
    std::int32_t unappliedLosses{0};
    bool anchorRestoredToOne{false};
};

// Partner losses are floored per eligible member, capped at its current count,
// and debited from both soldier and dispatch slots. The anchor takes the
// unassigned remainder, also capped by its soldiers. If an active coalition
// remains after the anchor reaches zero, the native safeguard restores one
// anchor soldier and overwrites that dispatch slot with pendingSend + 1.
[[nodiscard]] inline bool tryApplyCoalitionLosses(
    BattleLossState& state,
    std::int32_t casualtyCount,
    const CoalitionLossRules& rules,
    CoalitionLossResult& result) noexcept
{
    if (rules.anchorSlot >= 5 || casualtyCount < 0 || rules.sideTotal <= 0) {
        return false;
    }

    const bool neutralAnchor = rules.anchorSlot == 4;
    if (neutralAnchor) {
        for (std::size_t i = 0; i < 4; ++i) {
            if (rules.coalitionMembers[i] || rules.eligiblePartnerLosses[i]) {
                return false;
            }
        }
    } else if (rules.coalitionMembers[rules.anchorSlot] ||
               rules.eligiblePartnerLosses[rules.anchorSlot]) {
        return false;
    }

    std::int64_t computedSideTotal = state.soldiers[rules.anchorSlot];
    if (computedSideTotal < 0) {
        return false;
    }
    for (std::size_t i = 0; i < 4; ++i) {
        if (state.soldiers[i] < 0) {
            return false;
        }
        if (rules.eligiblePartnerLosses[i] && !rules.coalitionMembers[i]) {
            return false;
        }
        if (rules.coalitionMembers[i]) {
            computedSideTotal += state.soldiers[i];
        }
    }
    if (computedSideTotal != rules.sideTotal) {
        return false;
    }

    BattleLossState nextState = state;
    CoalitionLossResult nextResult{};
    std::int64_t assignedPartnerLosses = 0;

    if (!neutralAnchor) {
        for (std::size_t partner = 0; partner < 4; ++partner) {
            if (!rules.eligiblePartnerLosses[partner] ||
                nextState.soldiers[partner] <= 0) {
                continue;
            }

            const std::int64_t product =
                static_cast<std::int64_t>(nextState.soldiers[partner]) *
                casualtyCount;
            if (product > std::numeric_limits<std::int32_t>::max()) {
                return false;
            }

            const std::int64_t rawShare = product / rules.sideTotal;
            const std::int32_t actualLoss = static_cast<std::int32_t>(
                std::min<std::int64_t>(nextState.soldiers[partner], rawShare));
            const std::int64_t newPool =
                static_cast<std::int64_t>(nextState.dispatchPool[partner]) -
                actualLoss;
            if (newPool < std::numeric_limits<std::int32_t>::min() ||
                newPool > std::numeric_limits<std::int32_t>::max()) {
                return false;
            }

            nextState.soldiers[partner] -= actualLoss;
            nextState.dispatchPool[partner] = static_cast<std::int32_t>(newPool);
            assignedPartnerLosses += actualLoss;
        }
    }

    if (assignedPartnerLosses > casualtyCount) {
        return false;
    }
    const std::int32_t anchorRemainder = static_cast<std::int32_t>(
        casualtyCount - assignedPartnerLosses);
    const std::int32_t anchorBefore = nextState.soldiers[rules.anchorSlot];
    const std::int32_t anchorLoss = std::min(anchorBefore, anchorRemainder);
    nextState.soldiers[rules.anchorSlot] = anchorBefore - anchorLoss;

    if (!neutralAnchor) {
        const std::int64_t newPool =
            static_cast<std::int64_t>(nextState.dispatchPool[rules.anchorSlot]) -
            anchorLoss;
        if (newPool < std::numeric_limits<std::int32_t>::min() ||
            newPool > std::numeric_limits<std::int32_t>::max()) {
            return false;
        }
        nextState.dispatchPool[rules.anchorSlot] = static_cast<std::int32_t>(newPool);
    }

    nextResult.partnerLosses = static_cast<std::int32_t>(assignedPartnerLosses);
    nextResult.anchorLosses = anchorLoss;
    nextResult.unappliedLosses =
        casualtyCount - nextResult.partnerLosses - nextResult.anchorLosses;

    if (!neutralAnchor && nextState.soldiers[rules.anchorSlot] == 0) {
        std::int64_t coalitionRemaining = nextState.soldiers[rules.anchorSlot];
        for (std::size_t i = 0; i < 4; ++i) {
            if (rules.coalitionMembers[i]) {
                coalitionRemaining += nextState.soldiers[i];
            }
        }

        if (coalitionRemaining > 0) {
            const std::int64_t restoredPool =
                static_cast<std::int64_t>(nextState.pendingSend[rules.anchorSlot]) + 1;
            if (restoredPool < std::numeric_limits<std::int32_t>::min() ||
                restoredPool > std::numeric_limits<std::int32_t>::max()) {
                return false;
            }
            nextState.soldiers[rules.anchorSlot] = 1;
            nextState.dispatchPool[rules.anchorSlot] =
                static_cast<std::int32_t>(restoredPool);
            nextResult.anchorRestoredToOne = true;
        }
    }

    state = nextState;
    result = nextResult;
    return true;
}

// Advance a caller-supplied MT engine exactly as Common::Random does.
// For every positive bound, one engine result is consumed. The original game
// uses a time-based seed; this helper intentionally does not choose a seed.
template <typename Engine>
[[nodiscard]] inline std::int32_t nativeRandomValue(
    Engine& engine,
    std::int32_t exclusiveUpperBound)
{
    if (exclusiveUpperBound <= 0) {
        return 0;
    }
    return static_cast<std::int32_t>(
        nativeRandomRollFromOutput(
            static_cast<std::uint32_t>(engine()), exclusiveUpperBound));
}

template <typename Engine>
[[nodiscard]] inline bool tryRollCasualties(
    Engine& engine,
    std::int32_t trialCount,
    std::int32_t chancePercent,
    std::int32_t& casualtyCount)
{
    if (trialCount < 0 || chancePercent < 0 || chancePercent > 100) {
        return false;
    }

    std::int32_t losses = 0;
    for (std::int32_t trial = 0; trial < trialCount; ++trial) {
        // Keep the call even for 0% and 100%: native code consumes every draw.
        if (nativeRandomValue(engine, 100) < chancePercent) {
            ++losses;
        }
    }
    casualtyCount = losses;
    return true;
}

struct BattleTrialCasualties {
    std::int32_t side0{0};
    std::int32_t side1{0};
};

template <typename Engine>
[[nodiscard]] inline bool tryRollBattleTrials(
    Engine& engine,
    std::int32_t trialCount,
    std::int32_t side0ChancePercent,
    std::int32_t side1ChancePercent,
    BattleTrialCasualties& casualties)
{
    if (trialCount < 0 || side0ChancePercent < 0 || side0ChancePercent > 100 ||
        side1ChancePercent < 0 || side1ChancePercent > 100) {
        return false;
    }

    BattleTrialCasualties result{};
    if (!tryRollCasualties(
            engine, trialCount, side0ChancePercent, result.side0) ||
        !tryRollCasualties(
            engine, trialCount, side1ChancePercent, result.side1)) {
        return false;
    }
    casualties = result;
    return true;
}

} // namespace hills_and_rivers::battle
