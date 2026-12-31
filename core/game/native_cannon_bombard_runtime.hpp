#pragma once

#include "../battle/battle_math.hpp"
#include "bomb_item_runtime.hpp"
#include "native_cannon_target_runtime.hpp"
#include "sally_mode_runtime_state.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <optional>
#include <utility>

namespace hills_and_rivers::game {

inline constexpr std::int32_t kNativeCannonLossCounterMaximum = 99999;

enum class NativeCannonBombardStatus {
    success,
    active_state_unavailable,
    entered_state_mask_unavailable,
    source_base_unavailable,
    target_base_unavailable,
    invalid_source_owner,
    invalid_target_owner,
    base_type_snapshot_unavailable,
    get_up_param_unavailable,
    target_soldier_count_unavailable,
    unknown_sally_state,
    invalid_sally_army_index,
    sally_army_unavailable,
    attack_probability_invalid,
    game_random_unavailable,
    random_value_out_of_range,
    target_dispatch_pool_unavailable,
    target_base_write_failed,
    allied_dispatch_pool_unavailable,
    allied_base_write_failed,
    army_write_failed,
    army_init_failed,
    sally_flag_write_failed,
    loss_counters_unavailable,
    cannon_target_clear_failed,
    game_random_restore_failed
};

struct NativeCannonBombardTargetResult {
    std::int32_t sourceBaseIndex{-1};
    std::int32_t targetBaseIndex{-1};
    std::int32_t sourceOwnerStateIndex{-1};
    std::int32_t targetOwnerStateIndex{-1};
    std::int32_t targetSoldiersBefore{0};
    std::int32_t targetSoldiersAfter{0};
    std::int32_t sampleCount{0};
    std::int32_t attackChancePercent{0};
    std::int32_t hitCount{0};
    std::int32_t targetGarrisonLoss{0};
    std::int32_t targetSallyArmyLoss{0};
    std::array<std::int32_t, kStateCount> alliedGarrisonLosses{};
    std::size_t alliedStateCount{0u};
    bool targetWasSallyBase{false};
    bool sallyArmyInitialized{false};
    bool targetCleared{false};
};

struct NativeCannonBombardPassResult {
    NativeCannonBombardStatus status{NativeCannonBombardStatus::success};
    std::array<NativeCannonBombardTargetResult, kBaseCount> targets{};
    std::size_t pendingTargetCount{0u};
    std::size_t resolvedTargetCount{0u};
    std::size_t totalRandomDraws{0u};
    std::size_t totalHitCount{0u};
    std::size_t armyInitCount{0u};
    std::size_t lossCounterWriteCount{0u};
    bool gameRandomRestoredAfterFailure{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeCannonBombardStatus::success;
    }
};

using NativeCannonBombardRandomCallback =
    std::function<std::optional<std::int32_t>(std::int32_t)>;

namespace native_cannon_bombard_detail {

[[nodiscard]] inline std::int32_t wrapAdd(
    std::int32_t lhs, std::int32_t rhs) noexcept {
    const std::uint32_t bits =
        static_cast<std::uint32_t>(lhs) + static_cast<std::uint32_t>(rhs);
    std::int32_t result = 0;
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

[[nodiscard]] inline std::int32_t wrapSubtract(
    std::int32_t lhs, std::int32_t rhs) noexcept {
    const std::uint32_t bits =
        static_cast<std::uint32_t>(lhs) - static_cast<std::uint32_t>(rhs);
    std::int32_t result = 0;
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

[[nodiscard]] inline std::int32_t wrapMultiply(
    std::int32_t lhs, std::int32_t rhs) noexcept {
    const std::uint32_t bits =
        static_cast<std::uint32_t>(lhs) *
        static_cast<std::uint32_t>(rhs);
    std::int32_t result = 0;
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

[[nodiscard]] inline std::optional<battle::BaseTypeOwnerRecords>
copyBaseTypeOwnerRecords(const MapRouteRuntime& mapRuntime) noexcept {
    battle::BaseTypeOwnerRecords result{};
    for (std::size_t index = 0; index < kBaseCount; ++index) {
        const BaseRuntimeRecord* base =
            mapRuntime.baseRuntime().base(static_cast<std::int32_t>(index));
        if (base == nullptr) return std::nullopt;
        result[index] = {
            static_cast<std::int32_t>(base->baseTypeIndex),
            static_cast<std::int32_t>(base->ownerStateIndex)
        };
    }
    return result;
}

[[nodiscard]] inline std::optional<std::int32_t> getUpParam(
    battle::NativeBattleSlice slice,
    std::int32_t stateIndex,
    const battle::BaseTypeOwnerRecords& baseTypes) noexcept {
    if (stateIndex == -1) return std::int32_t{100};
    return battle::getUpParamForState(slice, stateIndex, 1, baseTypes);
}

struct BaseSoldierRead {
    std::int32_t soldiers{0};
    bool sallyBase{false};
    std::optional<std::size_t> sallyArmyIndex{};
};

[[nodiscard]] inline std::optional<BaseSoldierRead> getBaseSoldier(
    const MapRouteRuntime& mapRuntime,
    const SallyModeRuntimeState& sallyMode,
    std::int32_t activeStateIndex,
    std::int32_t baseIndex) noexcept {
    const BaseRuntimeRecord* base = mapRuntime.baseRuntime().base(baseIndex);
    if (base == nullptr || !base->occupied()) return std::nullopt;

    const std::int32_t owner = base->ownerStateIndex;
    if (owner < -1 || owner >= static_cast<std::int32_t>(kStateCount)) {
        return std::nullopt;
    }
    const std::int32_t slot = owner == -1
        ? static_cast<std::int32_t>(kStateCount)
        : owner;
    const auto garrison = mapRuntime.baseSoldierSlot(baseIndex, slot);
    if (!garrison.has_value()) return std::nullopt;

    BaseSoldierRead result{};
    result.soldiers = *garrison;
    if (owner == -1) return result;

    // IsSallyBase(target) compares the selected base's team with the base
    // owner's team; the owner need not be the active faction itself.
    const auto& sally = sallyMode.rawFields();
    if (!sally.modeFlag.has_value()) return std::nullopt;
    if (*sally.modeFlag == 0u) return result;
    if (!sally.activeStateIndex.has_value() ||
        *sally.activeStateIndex != activeStateIndex) {
        return std::nullopt;
    }

    const auto ownerTeam = mapRuntime.stateDataRuntime().teamIndex(owner);
    const auto activeTeam =
        mapRuntime.stateDataRuntime().teamIndex(activeStateIndex);
    if (!ownerTeam.has_value() || !activeTeam.has_value()) {
        return std::nullopt;
    }
    const auto isSallyBase = sallyMode.evaluateIsSallyBase(
        baseIndex, owner, ownerTeam, activeTeam);
    if (!isSallyBase.has_value()) return std::nullopt;
    if (!*isSallyBase) return result;

    if (!sally.provisionalArmyIndex.has_value() ||
        *sally.provisionalArmyIndex < 0 ||
        *sally.provisionalArmyIndex >=
            static_cast<std::int32_t>(kNativeArmyDataRecordCount)) {
        return std::nullopt;
    }
    const std::size_t armyIndex =
        static_cast<std::size_t>(*sally.provisionalArmyIndex);
    const auto army = mapRuntime.armyRecordRawWords(armyIndex);
    if (!army.has_value() ||
        (*army)[0] != activeStateIndex ||
        (*army)[2] < 0) {
        return std::nullopt;
    }

    result.soldiers = wrapAdd(result.soldiers, (*army)[2]);
    result.sallyBase = true;
    result.sallyArmyIndex = armyIndex;
    return result;
}

[[nodiscard]] inline std::optional<bool> isUnion(
    const MapRouteRuntime& mapRuntime,
    std::int32_t leftState,
    std::int32_t rightState) noexcept {
    if (leftState == rightState || leftState == -1 || rightState == -1) {
        return false;
    }
    if (leftState < 0 || leftState >= static_cast<std::int32_t>(kStateCount) ||
        rightState < 0 || rightState >= static_cast<std::int32_t>(kStateCount)) {
        return std::nullopt;
    }
    const auto leftTeam = mapRuntime.stateDataRuntime().teamIndex(leftState);
    const auto rightTeam = mapRuntime.stateDataRuntime().teamIndex(rightState);
    if (!leftTeam.has_value() || !rightTeam.has_value()) return std::nullopt;
    return *leftTeam == *rightTeam;
}

[[nodiscard]] inline std::int32_t applyMinimumOneLoss(
    std::int32_t current, std::int32_t hits) noexcept {
    const std::int32_t remaining = wrapSubtract(current, hits);
    return remaining <= 0 ? 1 : remaining;
}

[[nodiscard]] inline std::int32_t addLossCounter(
    std::int32_t current, std::int32_t loss) noexcept {
    const std::int32_t updated = wrapAdd(current, loss);
    return updated > kNativeCannonLossCounterMaximum
        ? kNativeCannonLossCounterMaximum : updated;
}

} // namespace native_cannon_bombard_detail

// Resolves pending BASE_DATA +0x28 Cannon targets after CannonAnimation
// completes. Native order is Cannon source BASE_DATA order; each pending
// target uses max(5,(GetBaseSoldier(target)+10)/10) Game-RNG samples.
//
// The per-sample hit threshold is
//   100 * (min(sampleCount,10) * GetUpParam(cannonOwner,1)) /
//   (sourcePower + min(sampleCount,targetSoldiers) * GetUpParam(targetOwner,1))
// with neutral owner -1 contributing 100. Native signed integer division
// truncates toward zero. Every successful pass clears each consumed +0x28
// marker; missing owned inputs fail atomically and leave the caller's runtime
// unchanged so the game cannot silently discard a pending bombardment.
[[nodiscard]] inline NativeCannonBombardPassResult
runNativeCannonBombardResolvePass(
    MapRouteRuntime& mapRuntime,
    std::optional<std::uint32_t> enteredStateMask,
    std::optional<std::int32_t> activeStateIndex,
    SallyModeRuntimeState& sallyMode,
    BombItemRuntimeState& bombItemState,
    battle::NativeBattleSlice slice,
    const NativeCannonBombardRandomCallback& random) {
    using namespace native_cannon_bombard_detail;

    NativeCannonBombardPassResult result{};
    if (!activeStateIndex.has_value() ||
        *activeStateIndex < 0 ||
        *activeStateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = NativeCannonBombardStatus::active_state_unavailable;
        return result;
    }

    const auto baseTypes = copyBaseTypeOwnerRecords(mapRuntime);
    if (!baseTypes.has_value()) {
        result.status = NativeCannonBombardStatus::base_type_snapshot_unavailable;
        return result;
    }

    MapRouteRuntime stagedMap = mapRuntime;
    SallyModeRuntimeState stagedSally{};
    stagedSally.restoreRawFields(sallyMode.rawFields());
    BombItemRuntimeState stagedBomb{};
    stagedBomb.restoreRawFields(bombItemState.rawFields());

    for (std::size_t sourceIndex = 0; sourceIndex < kBaseCount; ++sourceIndex) {
        const BaseRuntimeRecord* source =
            stagedMap.baseRuntime().base(static_cast<std::int32_t>(sourceIndex));
        if (source == nullptr) {
            result.status = NativeCannonBombardStatus::source_base_unavailable;
            return result;
        }
        if (source->baseTypeIndex != 4) continue;

        if (!source->cannonTargetIndex28.has_value()) {
            result.status = NativeCannonBombardStatus::target_base_unavailable;
            return result;
        }
        const std::int32_t targetIndex = *source->cannonTargetIndex28;
        if (targetIndex == -1) continue;
        ++result.pendingTargetCount;

        if (targetIndex < 0 ||
            targetIndex >= static_cast<std::int32_t>(kBaseCount)) {
            result.status = NativeCannonBombardStatus::target_base_unavailable;
            return result;
        }
        const BaseRuntimeRecord* target =
            stagedMap.baseRuntime().base(targetIndex);
        if (target == nullptr || !target->occupied()) {
            result.status = NativeCannonBombardStatus::target_base_unavailable;
            return result;
        }

        NativeCannonBombardTargetResult& targetResult =
            result.targets[result.resolvedTargetCount];
        targetResult.sourceBaseIndex = static_cast<std::int32_t>(sourceIndex);
        targetResult.targetBaseIndex = targetIndex;
        targetResult.sourceOwnerStateIndex = source->ownerStateIndex;
        targetResult.targetOwnerStateIndex = target->ownerStateIndex;

        const std::int32_t sourceOwner = source->ownerStateIndex;
        const std::int32_t targetOwner = target->ownerStateIndex;
        if (sourceOwner < -1 ||
            sourceOwner >= static_cast<std::int32_t>(kStateCount)) {
            result.status = NativeCannonBombardStatus::invalid_source_owner;
            return result;
        }
        if (targetOwner < -1 ||
            targetOwner >= static_cast<std::int32_t>(kStateCount)) {
            result.status = NativeCannonBombardStatus::invalid_target_owner;
            return result;
        }

        const auto initialBaseSoldier = getBaseSoldier(
            stagedMap, stagedSally, *activeStateIndex, targetIndex);
        if (!initialBaseSoldier.has_value() ||
            initialBaseSoldier->soldiers < 0) {
            result.status =
                NativeCannonBombardStatus::target_soldier_count_unavailable;
            return result;
        }
        targetResult.targetSoldiersBefore = initialBaseSoldier->soldiers;
        targetResult.targetWasSallyBase = initialBaseSoldier->sallyBase;

        // ARM's signed magic multiply implements (soldiers + 10) / 10;
        // the first branch clamps that trial count to at least five.
        const std::int32_t trialNumerator =
            wrapAdd(initialBaseSoldier->soldiers, 10);
        const std::int32_t calculatedTrials = trialNumerator / 10;
        const std::int32_t sampleCount = std::max(5, calculatedTrials);
        // ARM uses different scale clamps for the attacker and defender:
        // min(sampleCount, 10) for the Cannon owner, but
        // min(sampleCount, GetBaseSoldier(target)) for the target owner.
        const std::int32_t sourceScale = std::min(sampleCount, 10);
        const std::int32_t targetScale = std::min(
            sampleCount, initialBaseSoldier->soldiers);
        targetResult.sampleCount = sampleCount;

        const auto sourceUpParam = getUpParam(slice, sourceOwner, *baseTypes);
        const auto targetUpParam = getUpParam(slice, targetOwner, *baseTypes);
        if (!sourceUpParam.has_value() || !targetUpParam.has_value()) {
            result.status = NativeCannonBombardStatus::get_up_param_unavailable;
            return result;
        }

        const std::int32_t sourcePower =
            wrapMultiply(sourceScale, *sourceUpParam);
        const std::int32_t targetPower =
            wrapMultiply(targetScale, *targetUpParam);
        const std::int32_t denominator =
            wrapAdd(sourcePower, targetPower);
        const std::int32_t numerator =
            wrapMultiply(sourcePower, 100);
        if (denominator == 0) {
            result.status = NativeCannonBombardStatus::attack_probability_invalid;
            return result;
        }
        const std::int32_t hitChance = numerator / denominator;
        targetResult.attackChancePercent = hitChance;

        if (!random) {
            result.status = NativeCannonBombardStatus::game_random_unavailable;
            return result;
        }
        for (std::int32_t trial = 0; trial < sampleCount; ++trial) {
            const auto roll = random(100);
            if (!roll.has_value()) {
                result.status = NativeCannonBombardStatus::game_random_unavailable;
                return result;
            }
            if (*roll < 0 || *roll >= 100) {
                result.status = NativeCannonBombardStatus::random_value_out_of_range;
                return result;
            }
            ++result.totalRandomDraws;
            if (*roll < hitChance) ++targetResult.hitCount;
        }
        result.totalHitCount +=
            static_cast<std::size_t>(targetResult.hitCount);

        if (targetResult.hitCount > 0) {
            const std::int32_t targetSlot = targetOwner == -1
                ? static_cast<std::int32_t>(kStateCount)
                : targetOwner;
            const auto oldGarrison =
                stagedMap.baseSoldierSlot(targetIndex, targetSlot);
            const auto oldDispatch =
                stagedMap.baseDispatchPool(targetIndex, targetSlot);
            if (!oldGarrison.has_value() || !oldDispatch.has_value()) {
                result.status =
                    NativeCannonBombardStatus::target_dispatch_pool_unavailable;
                return result;
            }

            const std::int32_t newGarrison =
                applyMinimumOneLoss(*oldGarrison, targetResult.hitCount);
            const std::int32_t newDispatch =
                applyMinimumOneLoss(*oldDispatch, targetResult.hitCount);
            if (!stagedMap.setBaseSoldierSlot(
                    targetIndex, targetSlot, newGarrison) ||
                !stagedMap.setBaseDispatchPool(
                    targetIndex, targetSlot, newDispatch)) {
                result.status = NativeCannonBombardStatus::target_base_write_failed;
                return result;
            }
            targetResult.targetGarrisonLoss =
                wrapSubtract(*oldGarrison, newGarrison);

            const std::int32_t overflowLoss =
                wrapSubtract(targetResult.hitCount,
                             targetResult.targetGarrisonLoss);
            if (targetOwner != -1 && overflowLoss > 0 &&
                initialBaseSoldier->sallyBase) {
                if (!initialBaseSoldier->sallyArmyIndex.has_value()) {
                    result.status =
                        NativeCannonBombardStatus::invalid_sally_army_index;
                    return result;
                }
                const std::size_t armyIndex =
                    *initialBaseSoldier->sallyArmyIndex;
                auto army = stagedMap.armyRecordRawWords(armyIndex);
                if (!army.has_value() || (*army)[2] < 0) {
                    result.status = NativeCannonBombardStatus::sally_army_unavailable;
                    return result;
                }
                const std::int32_t armyBefore = (*army)[2];
                const std::int32_t armyAfterRaw =
                    wrapSubtract(armyBefore, overflowLoss);
                const std::int32_t armyAfter =
                    armyAfterRaw <= 0 ? 0 : armyAfterRaw;
                targetResult.targetSallyArmyLoss =
                    wrapSubtract(armyBefore, armyAfter);
                (*army)[2] = armyAfter;

                if (armyAfter == 0) {
                    if (!stagedMap.applyArmyInitPartialReset(armyIndex)) {
                        result.status = NativeCannonBombardStatus::army_init_failed;
                        return result;
                    }
                    if (!stagedSally.clearModeFlagAfterCancel()) {
                        result.status =
                            NativeCannonBombardStatus::sally_flag_write_failed;
                        return result;
                    }
                    targetResult.sallyArmyInitialized = true;
                    ++result.armyInitCount;

                } else if (!stagedMap.restoreArmyRecordRawWords(armyIndex, *army)) {
                    result.status = NativeCannonBombardStatus::army_write_failed;
                    return result;
                }
            }

            auto counters = stagedBomb.rawFields().lossCounters;
            if (!enteredStateMask.has_value()) {
                result.status =
                    NativeCannonBombardStatus::entered_state_mask_unavailable;
                return result;
            }
            bool activeUnionSlotProcessed = false;
            for (std::size_t partner = 0; partner < kStateCount; ++partner) {
                const std::uint32_t bit =
                    std::uint32_t{1} << static_cast<unsigned int>(partner);
                if ((*enteredStateMask & bit) == 0u) continue;

                const auto allied = isUnion(
                    stagedMap, targetOwner, static_cast<std::int32_t>(partner));
                if (!allied.has_value()) {
                    result.status =
                        NativeCannonBombardStatus::target_base_unavailable;
                    return result;
                }
                if (!*allied) continue;

                const std::int32_t stateSlot =
                    static_cast<std::int32_t>(partner);
                const auto oldAlliedGarrison =
                    stagedMap.baseSoldierSlot(targetIndex, stateSlot);
                const auto oldAlliedDispatch =
                    stagedMap.baseDispatchPool(targetIndex, stateSlot);
                if (!oldAlliedGarrison.has_value() ||
                    !oldAlliedDispatch.has_value()) {
                    result.status =
                        NativeCannonBombardStatus::allied_dispatch_pool_unavailable;
                    return result;
                }

                const bool activeSallySlot =
                    *activeStateIndex == stateSlot &&
                    initialBaseSoldier->sallyBase;
                activeUnionSlotProcessed =
                    activeUnionSlotProcessed || (*activeStateIndex == stateSlot);
                const std::int32_t rawAlliedGarrison =
                    wrapSubtract(*oldAlliedGarrison, targetResult.hitCount);
                const std::int32_t newAlliedGarrison = activeSallySlot
                    ? std::max(0, rawAlliedGarrison)
                    : std::max(1, rawAlliedGarrison);

                std::int32_t newAlliedDispatch = 0;
                if (activeSallySlot) {
                    if (!initialBaseSoldier->sallyArmyIndex.has_value()) {
                        result.status =
                            NativeCannonBombardStatus::invalid_sally_army_index;
                        return result;
                    }
                    const auto army = stagedMap.armyRecordRawWords(
                        *initialBaseSoldier->sallyArmyIndex);
                    if (!army.has_value() || (*army)[2] < 0) {
                        result.status =
                            NativeCannonBombardStatus::sally_army_unavailable;
                        return result;
                    }
                    newAlliedDispatch = wrapAdd(
                        newAlliedGarrison, (*army)[2]);
                } else {
                    newAlliedDispatch =
                        std::max(1, wrapSubtract(
                            *oldAlliedDispatch, targetResult.hitCount));
                }

                if (!stagedMap.setBaseSoldierSlot(
                        targetIndex, stateSlot, newAlliedGarrison) ||
                    !stagedMap.setBaseDispatchPool(
                        targetIndex, stateSlot, newAlliedDispatch)) {
                    result.status =
                        NativeCannonBombardStatus::allied_base_write_failed;
                    return result;
                }

                const std::int32_t alliedLoss =
                    wrapSubtract(*oldAlliedGarrison, newAlliedGarrison);
                targetResult.alliedGarrisonLosses[partner] = alliedLoss;
                ++targetResult.alliedStateCount;
            }

            const auto afterBaseSoldier = getBaseSoldier(
                stagedMap, stagedSally, *activeStateIndex, targetIndex);
            if (!afterBaseSoldier.has_value()) {
                result.status =
                    NativeCannonBombardStatus::target_soldier_count_unavailable;
                return result;
            }
            targetResult.targetSoldiersAfter = afterBaseSoldier->soldiers;

            if (*activeStateIndex == sourceOwner ||
                *activeStateIndex == targetOwner ||
                activeUnionSlotProcessed) {
                if (!counters.has_value()) {
                    result.status =
                        NativeCannonBombardStatus::loss_counters_unavailable;
                    return result;
                }
                if (*activeStateIndex == sourceOwner ||
                    *activeStateIndex == targetOwner) {
                    const std::size_t counterIndex =
                        *activeStateIndex == sourceOwner ? 0u : 1u;
                    const std::int32_t actualLoss =
                        wrapSubtract(targetResult.targetSoldiersBefore,
                                     targetResult.targetSoldiersAfter);
                    (*counters)[counterIndex] = addLossCounter(
                        (*counters)[counterIndex], actualLoss);
                } else {
                    // The native entered-union branch updates A80C from the
                    // active physical BASE_DATA slot's old/new garrison.
                    (*counters)[1] = addLossCounter(
                        (*counters)[1],
                        targetResult.alliedGarrisonLosses[
                            static_cast<std::size_t>(*activeStateIndex)]);
                }
                (void)stagedBomb.setLossCounters(*counters);
                ++result.lossCounterWriteCount;
            }
        } else {
            // The native path still consumes a pending +0x28 target when all
            // sampled rolls miss; only the casualty writes are skipped.
            targetResult.targetSoldiersAfter =
                targetResult.targetSoldiersBefore;
        }

        if (!stagedMap.setBaseCannonTargetIndex28(
                static_cast<std::int32_t>(sourceIndex), -1)) {
            result.status =
                NativeCannonBombardStatus::cannon_target_clear_failed;
            return result;
        }
        targetResult.targetCleared = true;
        ++result.resolvedTargetCount;
    }

    mapRuntime = std::move(stagedMap);
    sallyMode.restoreRawFields(stagedSally.rawFields());
    bombItemState.restoreRawFields(stagedBomb.rawFields());
    return result;
}

} // namespace hills_and_rivers::game
