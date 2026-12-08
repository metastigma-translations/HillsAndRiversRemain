#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace hills_and_rivers::simulation {

inline constexpr std::size_t kSoldierSlotCount = 5;
inline constexpr std::size_t kFactionCount = 4;
inline constexpr std::size_t kNeutralSoldierSlot = 4;

struct CombatEffectCounters {
    std::int32_t battle{0};
    std::int32_t offense{0};
    std::int32_t defense{0};
};

struct CombatRating {
    std::int32_t offense{0};
    std::int32_t defense{0};
};

// DamageCalculate sums the five temporary BASE_DATA soldier slots, then uses
// max(5, floor(sum / 5)). The caller supplies the temporary slots, so a Sally
// army contribution is included only when the native IsSallyBase gate allowed
// it to be added before this function is called.
[[nodiscard]] inline bool tryCalculateTrialCount(
    const std::array<std::int32_t, kSoldierSlotCount>& temporarySoldiers,
    std::int32_t& trialCount) noexcept
{
    std::int64_t total = 0;
    for (const std::int32_t soldiers : temporarySoldiers) {
        if (soldiers < 0) {
            return false;
        }
        total += soldiers;
    }

    const std::int64_t calculated = total / 5;
    const std::int64_t result = calculated < 5 ? 5 : calculated;
    if (result > std::numeric_limits<std::int32_t>::max()) {
        return false;
    }

    trialCount = static_cast<std::int32_t>(result);
    return true;
}

[[nodiscard]] inline bool tryCalculateParticipantCap(
    std::int32_t trialCount,
    std::int32_t coalitionSoldiers,
    std::int32_t& participantCap) noexcept
{
    if (trialCount < 0 || coalitionSoldiers < 0) {
        return false;
    }
    participantCap = trialCount < coalitionSoldiers ? trialCount : coalitionSoldiers;
    return true;
}

// GetUnionParam(..., 1) is resolved by the native Game object and passed in as
// unionParam. Positive item counters apply +100 to both ratings for Battle,
// then x3 to offense and/or defense. Static GetUpParam table contents are not
// duplicated here: they remain a separately audited input to unionParam.
[[nodiscard]] inline bool tryBuildCombatRating(
    std::int32_t participantCap,
    std::int32_t unionParam,
    const CombatEffectCounters& effects,
    CombatRating& rating) noexcept
{
    if (participantCap < 0 || unionParam < 0) {
        return false;
    }

    std::int64_t base = static_cast<std::int64_t>(participantCap) * unionParam;
    if (effects.battle > 0) {
        base += 100;
    }

    std::int64_t offense = base;
    std::int64_t defense = base;
    if (effects.offense > 0) {
        offense *= 3;
    }
    if (effects.defense > 0) {
        defense *= 3;
    }

    const auto maxValue = std::numeric_limits<std::int32_t>::max();
    if (offense > maxValue || defense > maxValue) {
        return false;
    }

    rating.offense = static_cast<std::int32_t>(offense);
    rating.defense = static_cast<std::int32_t>(defense);
    return true;
}

// Native integer percentage: floor(100 * opponentOffense /
// (opponentOffense + ownDefense)). The native path assumes a positive
// denominator; invalid zero/negative inputs are rejected rather than divided.
// Products are limited to signed 32-bit range, matching the ARM MUL inputs
// used by the audited game-value domain and avoiding undefined C++ overflow.
[[nodiscard]] inline bool tryCalculateLossChancePercent(
    std::int32_t opponentOffense,
    std::int32_t ownDefense,
    std::int32_t& percentage) noexcept
{
    if (opponentOffense < 0 || ownDefense < 0) {
        return false;
    }

    const std::int64_t denominator =
        static_cast<std::int64_t>(opponentOffense) + ownDefense;
    const std::int64_t numerator =
        static_cast<std::int64_t>(opponentOffense) * 100;
    if (denominator <= 0 ||
        numerator > std::numeric_limits<std::int32_t>::max()) {
        return false;
    }

    percentage = static_cast<std::int32_t>(numerator / denominator);
    return percentage >= 0 && percentage <= 100;
}

// Common::Random::operator()(n): zero for n <= 0; otherwise consume one
// 32-bit MT output and return (output >> 4) % n. This overload lets a test
// assert the exact conversion independently of engine seeding.
[[nodiscard]] inline std::int32_t nativeRandomFromOutput(
    std::uint32_t output,
    std::int32_t upperBound) noexcept
{
    if (upperBound <= 0) {
        return 0;
    }
    return static_cast<std::int32_t>(
        (output >> 4) % static_cast<std::uint32_t>(upperBound));
}

template <typename Engine>
[[nodiscard]] inline std::int32_t nativeRandomValue(
    Engine& engine,
    std::int32_t upperBound)
{
    if (upperBound <= 0) {
        return 0;
    }
    return nativeRandomFromOutput(static_cast<std::uint32_t>(engine()), upperBound);
}

template <typename Engine>
[[nodiscard]] inline bool tryRollCasualties(
    Engine& engine,
    std::int32_t trialCount,
    std::int32_t lossChancePercent,
    std::int32_t& casualtyCount)
{
    if (trialCount < 0 || lossChancePercent < 0 || lossChancePercent > 100) {
        return false;
    }

    std::int32_t losses = 0;
    for (std::int32_t trial = 0; trial < trialCount; ++trial) {
        // Do not skip draws at 0% or 100%: the native code still invokes
        // Common::Random(100) once for every trial.
        if (nativeRandomValue(engine, 100) < lossChancePercent) {
            ++losses;
        }
    }

    casualtyCount = losses;
    return true;
}

struct BattleTrialResult {
    std::int32_t side0Casualties{0};
    std::int32_t side1Casualties{0};
};

template <typename Engine>
[[nodiscard]] inline bool tryRollBattleTrials(
    Engine& engine,
    std::int32_t trialCount,
    std::int32_t side0LossChancePercent,
    std::int32_t side1LossChancePercent,
    BattleTrialResult& result)
{
    BattleTrialResult next{};
    // DamageCalculate's loop counter starts at side slot 0 and then advances
    // to side slot 1. Each side consumes trialCount draws, in that order.
    if (!tryRollCasualties(engine, trialCount,
                           side0LossChancePercent, next.side0Casualties) ||
        !tryRollCasualties(engine, trialCount,
                           side1LossChancePercent, next.side1Casualties)) {
        return false;
    }
    result = next;
    return true;
}

struct BattleLossState {
    std::array<std::int32_t, kSoldierSlotCount> soldiers{};
    std::array<std::int32_t, kFactionCount> dispatchPool{};
    std::array<std::int32_t, kFactionCount> pendingSend{};
};

struct CoalitionLossRules {
    // 0..3 is a faction anchor; 4 is the neutral soldier slot.
    std::size_t anchorSlot{0};
    std::int32_t sideTotal{0};
    // Direct IsUnion membership used by GetTotalSoldier. The anchor is
    // implicit; these flags describe the other participating faction slots.
    std::array<bool, kFactionCount> coalitionMembers{};
    // The native loss allocator can restrict which union partners receive
    // proportional shares. This is the already-resolved eligibility mask from
    // the native option/IsUnion checks, not a second alliance calculation.
    std::array<bool, kFactionCount> eligiblePartnerLosses{};
};

struct CoalitionLossResult {
    std::int32_t partnerLosses{0};
    std::int32_t anchorLosses{0};
    std::int32_t unappliedLosses{0};
    bool anchorRestoredToOne{false};
};

// Apply one side's already-rolled casualty count. Eligible partners are
// visited in state-slot order, each gets floor(slot * casualties / sideTotal)
// capped at its current slot, and the remaining loss is applied to the anchor.
// If the anchor becomes zero while GetTotalSoldier would still be positive,
// native code restores one soldier and overwrites that dispatch pool with
// pendingSend[anchor] + 1.
//
// sideTotal must match the pre-loss sum of the anchor and direct coalition
// members. Products used by native MUL must fit signed 32-bit range. The
// function is transactional: invalid input leaves state unchanged.
[[nodiscard]] inline bool tryApplyCoalitionLosses(
    BattleLossState& state,
    std::int32_t casualtyCount,
    const CoalitionLossRules& rules,
    CoalitionLossResult& result) noexcept
{
    if (rules.anchorSlot >= kSoldierSlotCount || casualtyCount < 0 ||
        rules.sideTotal <= 0) {
        return false;
    }

    const bool neutralAnchor = rules.anchorSlot == kNeutralSoldierSlot;
    if (neutralAnchor) {
        for (std::size_t i = 0; i < kFactionCount; ++i) {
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

    for (std::size_t i = 0; i < kFactionCount; ++i) {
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

    if (casualtyCount == 0) {
        result = {};
        return true;
    }

    BattleLossState nextState = state;
    CoalitionLossResult nextResult{};
    std::int64_t assignedPartnerLosses = 0;

    if (!neutralAnchor) {
        for (std::size_t partner = 0; partner < kFactionCount; ++partner) {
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

            std::int64_t share = product / rules.sideTotal;
            if (share > nextState.soldiers[partner]) {
                share = nextState.soldiers[partner];
            }
            const std::int32_t actualLoss = static_cast<std::int32_t>(share);
            const std::int64_t partnerPool =
                static_cast<std::int64_t>(nextState.dispatchPool[partner]) - actualLoss;
            if (partnerPool < std::numeric_limits<std::int32_t>::min() ||
                partnerPool > std::numeric_limits<std::int32_t>::max()) {
                return false;
            }

            nextState.soldiers[partner] -= actualLoss;
            nextState.dispatchPool[partner] = static_cast<std::int32_t>(partnerPool);
            assignedPartnerLosses += actualLoss;
        }
    }

    if (assignedPartnerLosses > casualtyCount) {
        return false;
    }

    const std::int32_t anchorRemainder = static_cast<std::int32_t>(
        casualtyCount - assignedPartnerLosses);
    const std::int32_t anchorBefore = nextState.soldiers[rules.anchorSlot];
    const std::int32_t actualAnchorLoss =
        anchorRemainder < anchorBefore ? anchorRemainder : anchorBefore;
    nextState.soldiers[rules.anchorSlot] = anchorBefore - actualAnchorLoss;
    if (!neutralAnchor) {
        const std::int64_t anchorPool =
            static_cast<std::int64_t>(nextState.dispatchPool[rules.anchorSlot]) -
            actualAnchorLoss;
        if (anchorPool < std::numeric_limits<std::int32_t>::min() ||
            anchorPool > std::numeric_limits<std::int32_t>::max()) {
            return false;
        }
        nextState.dispatchPool[rules.anchorSlot] =
            static_cast<std::int32_t>(anchorPool);
    }

    nextResult.partnerLosses = static_cast<std::int32_t>(assignedPartnerLosses);
    nextResult.anchorLosses = actualAnchorLoss;
    nextResult.unappliedLosses =
        casualtyCount - nextResult.partnerLosses - nextResult.anchorLosses;

    if (!neutralAnchor && nextState.soldiers[rules.anchorSlot] == 0) {
        std::int64_t coalitionRemaining = 0;
        for (std::size_t i = 0; i < kFactionCount; ++i) {
            if (rules.coalitionMembers[i]) {
                coalitionRemaining += nextState.soldiers[i];
            }
        }
        coalitionRemaining += nextState.soldiers[rules.anchorSlot];

        if (coalitionRemaining > 0) {
            const std::int64_t restoredDispatch =
                static_cast<std::int64_t>(nextState.pendingSend[rules.anchorSlot]) + 1;
            if (restoredDispatch < std::numeric_limits<std::int32_t>::min() ||
                restoredDispatch > std::numeric_limits<std::int32_t>::max()) {
                return false;
            }
            nextState.soldiers[rules.anchorSlot] = 1;
            nextState.dispatchPool[rules.anchorSlot] =
                static_cast<std::int32_t>(restoredDispatch);
            nextResult.anchorRestoredToOne = true;
        }
    }

    state = nextState;
    result = nextResult;
    return true;
}

} // namespace hills_and_rivers::simulation
