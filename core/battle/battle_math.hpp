#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>

namespace hills_and_rivers::battle {

inline constexpr std::int32_t kMinimumCasualtyTrials = 5;

struct CombatRatings {
    std::int32_t offense{0};
    std::int32_t defense{0};
};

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
// GetUnionParam is supplied by the game-state layer and is intentionally not
// reconstructed from an unverified/static table here.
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

} // namespace hills_and_rivers::battle
