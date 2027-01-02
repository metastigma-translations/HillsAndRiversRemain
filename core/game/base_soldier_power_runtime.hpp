#pragma once

#include "../battle/battle_math.hpp"
#include "map_route_runtime.hpp"
#include "sally_mode_runtime_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::game {

enum class NativeBaseSolPowStatus {
    success,
    invalid_base_index,
    unoccupied_base,
    invalid_state_index,
    invalid_owner_state,
    missing_entered_state_mask,
    missing_active_state_index,
    missing_battle_attacker_marker,
    missing_soldier_slot,
    missing_team_index,
    invalid_base_type,
    get_sol_pow_failed,
    missing_sally_mode_flag,
    sally_active_state_mismatch,
    missing_sally_provisional_army,
    invalid_sally_provisional_army,
    missing_sally_army_record
};

struct NativeBaseSolPowResult {
    NativeBaseSolPowStatus status{
        NativeBaseSolPowStatus::invalid_base_index};
    std::int32_t baseIndex{-1};
    std::int32_t stateIndex{-1};
    std::int32_t baseOwnerStateIndex{-1};
    std::int32_t initialSoldierCount{0};
    std::int32_t initialPower{0};
    std::int32_t attackerPower{0};
    std::int32_t value{0};
    bool sallyArmyIncluded{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeBaseSolPowStatus::success;
    }
};

namespace base_soldier_power_detail {

[[nodiscard]] inline std::optional<battle::BaseTypeOwnerRecords>
copyBaseTypeOwnerRecords(const MapRouteRuntime& runtime) noexcept {
    battle::BaseTypeOwnerRecords records{};
    for (std::size_t index = 0; index < kBaseCount; ++index) {
        const BaseRuntimeRecord* base =
            runtime.baseRuntime().base(static_cast<std::int32_t>(index));
        if (base == nullptr) return std::nullopt;
        records[index] = {
            static_cast<std::int32_t>(base->baseTypeIndex),
            static_cast<std::int32_t>(base->ownerStateIndex)
        };
    }
    return records;
}

[[nodiscard]] inline std::optional<bool> isNativeUnion(
    const MapRouteRuntime& runtime,
    std::int32_t leftState,
    std::int32_t rightState) noexcept {
    if (leftState == rightState || leftState == -1 || rightState == -1) {
        return false;
    }
    if (leftState < 0 || leftState >= static_cast<std::int32_t>(kStateCount) ||
        rightState < 0 || rightState >= static_cast<std::int32_t>(kStateCount)) {
        return std::nullopt;
    }
    const auto leftTeam = runtime.stateDataRuntime().teamIndex(leftState);
    const auto rightTeam = runtime.stateDataRuntime().teamIndex(rightState);
    if (!leftTeam.has_value() || !rightTeam.has_value()) return std::nullopt;
    return *leftTeam == *rightTeam;
}

[[nodiscard]] inline std::optional<std::int32_t> baseSoldiers(
    const MapRouteRuntime& runtime,
    std::int32_t baseIndex,
    std::int32_t stateIndex) noexcept {
    const std::int32_t slot = stateIndex == -1
        ? static_cast<std::int32_t>(kStateCount)
        : stateIndex;
    return runtime.baseSoldierSlot(baseIndex, slot);
}

[[nodiscard]] inline std::optional<std::int32_t> getSolPow(
    const battle::BaseTypeOwnerRecords& baseTypes,
    battle::NativeBattleSlice slice,
    std::int32_t soldiers,
    std::int32_t stateIndex) noexcept {
    return battle::getSolPowForState(
        slice, soldiers, stateIndex, baseTypes);
}

} // namespace base_soldier_power_detail

// Portable GetBaseSolPow(baseIndex,state) using current BASE_DATA/STATE_DATA/
// ARMY_DATA projections and the Game-owned membership/Sally values. No fallback
// troop-total approximation is used when a native input is unavailable.
[[nodiscard]] inline NativeBaseSolPowResult getNativeBaseSolPow(
    const MapRouteRuntime& runtime,
    const SallyModeRuntimeState& sallyMode,
    std::optional<std::uint32_t> enteredStateMask,
    std::optional<std::int32_t> activeStateIndex,
    std::int32_t baseIndex,
    std::int32_t stateIndex,
    battle::NativeBattleSlice slice) noexcept {
    NativeBaseSolPowResult result{};
    result.baseIndex = baseIndex;
    result.stateIndex = stateIndex;

    if (baseIndex < 0 || baseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        result.status = NativeBaseSolPowStatus::invalid_base_index;
        return result;
    }
    if (stateIndex < -1 ||
        stateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = NativeBaseSolPowStatus::invalid_state_index;
        return result;
    }
    const BaseRuntimeRecord* base = runtime.baseRuntime().base(baseIndex);
    if (base == nullptr) {
        result.status = NativeBaseSolPowStatus::invalid_base_index;
        return result;
    }
    if (!base->occupied()) {
        result.status = NativeBaseSolPowStatus::unoccupied_base;
        return result;
    }
    result.baseOwnerStateIndex = base->ownerStateIndex;
    if (base->ownerStateIndex < -1 ||
        base->ownerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = NativeBaseSolPowStatus::invalid_owner_state;
        return result;
    }
    if (!enteredStateMask.has_value()) {
        result.status = NativeBaseSolPowStatus::missing_entered_state_mask;
        return result;
    }

    const auto baseTypes =
        base_soldier_power_detail::copyBaseTypeOwnerRecords(runtime);
    if (!baseTypes.has_value()) {
        result.status = NativeBaseSolPowStatus::invalid_base_type;
        return result;
    }

    const std::int32_t owner = base->ownerStateIndex;
    std::int32_t initialSoldiers = 0;
    std::int32_t initialPower = 0;

    // GetBaseSolPow uses GetBaseSoldier only when the requested state owns the
    // base. GetBaseSoldier selects slot 4 for neutral bases and, for an owned
    // active Sally Base, adds ARMY_DATA[Game +0xABB8].+0x08.
    if (owner == stateIndex) {
        if (!activeStateIndex.has_value()) {
            result.status = NativeBaseSolPowStatus::missing_active_state_index;
            return result;
        }
        const auto garrison =
            base_soldier_power_detail::baseSoldiers(runtime, baseIndex, owner);
        if (!garrison.has_value()) {
            result.status = NativeBaseSolPowStatus::missing_soldier_slot;
            return result;
        }
        initialSoldiers = *garrison;

        if (*activeStateIndex == owner) {
            const auto& sally = sallyMode.rawFields();
            if (!sally.modeFlag.has_value()) {
                result.status = NativeBaseSolPowStatus::missing_sally_mode_flag;
                return result;
            }
            if (*sally.modeFlag != 0u && owner != -1) {
                if (!sally.activeStateIndex.has_value() ||
                    *sally.activeStateIndex != *activeStateIndex) {
                    result.status =
                        NativeBaseSolPowStatus::sally_active_state_mismatch;
                    return result;
                }
                const auto ownerTeam =
                    runtime.stateDataRuntime().teamIndex(owner);
                const auto activeTeam =
                    runtime.stateDataRuntime().teamIndex(*activeStateIndex);
                if (!ownerTeam.has_value() || !activeTeam.has_value()) {
                    result.status =
                        NativeBaseSolPowStatus::missing_team_index;
                    return result;
                }
                const auto isSallyBase =
                    sallyMode.evaluateIsSallyBase(
                        baseIndex, owner, ownerTeam, activeTeam);
                if (!isSallyBase.has_value()) {
                    result.status =
                        NativeBaseSolPowStatus::missing_team_index;
                    return result;
                }
                if (*isSallyBase) {
                    if (!sally.provisionalArmyIndex.has_value()) {
                        result.status =
                            NativeBaseSolPowStatus::missing_sally_provisional_army;
                        return result;
                    }
                    const std::int32_t armyIndex =
                        *sally.provisionalArmyIndex;
                    if (armyIndex < 0 ||
                        armyIndex >=
                            static_cast<std::int32_t>(kNativeArmyDataRecordCount)) {
                        result.status =
                            NativeBaseSolPowStatus::invalid_sally_provisional_army;
                        return result;
                    }
                    const auto army = runtime.armyRecordRawWords(
                        static_cast<std::size_t>(armyIndex));
                    if (!army.has_value()) {
                        result.status =
                            NativeBaseSolPowStatus::missing_sally_army_record;
                        return result;
                    }
                    initialSoldiers = battle::battle_math_detail::wrapAdd(
                        initialSoldiers, (*army)[2]);
                    result.sallyArmyIncluded = true;
                }
            }
        }

        const auto power = base_soldier_power_detail::getSolPow(
            *baseTypes, slice, initialSoldiers, stateIndex);
        if (!power.has_value()) {
            result.status = NativeBaseSolPowStatus::get_sol_pow_failed;
            return result;
        }
        initialPower = *power;
    } else if (owner == -1) {
        const auto neutral =
            base_soldier_power_detail::baseSoldiers(runtime, baseIndex, -1);
        if (!neutral.has_value()) {
            result.status = NativeBaseSolPowStatus::missing_soldier_slot;
            return result;
        }
        initialSoldiers = *neutral;
        initialPower = *neutral;
    } else {
        const auto ownerSoldiers =
            base_soldier_power_detail::baseSoldiers(runtime, baseIndex, owner);
        if (!ownerSoldiers.has_value()) {
            result.status = NativeBaseSolPowStatus::missing_soldier_slot;
            return result;
        }
        initialSoldiers = *ownerSoldiers;
        const auto power = base_soldier_power_detail::getSolPow(
            *baseTypes, slice, *ownerSoldiers, owner);
        if (!power.has_value()) {
            result.status = NativeBaseSolPowStatus::get_sol_pow_failed;
            return result;
        }
        initialPower = *power;
    }

    result.initialSoldierCount = initialSoldiers;
    result.initialPower = initialPower;
    std::int32_t value = initialPower;

    // The base-owner/requested-state coalition loop is gated by Game +0xA7EC.
    for (std::int32_t partner = 0;
         partner < static_cast<std::int32_t>(kStateCount);
         ++partner) {
        const std::uint32_t partnerBit =
            std::uint32_t{1} << static_cast<unsigned int>(partner);
        if ((*enteredStateMask & partnerBit) == 0u) continue;

        const auto isUnion =
            base_soldier_power_detail::isNativeUnion(
                runtime, stateIndex, partner);
        if (!isUnion.has_value()) {
            result.status = NativeBaseSolPowStatus::missing_team_index;
            return result;
        }
        if (!*isUnion) continue;

        const auto soldiers =
            base_soldier_power_detail::baseSoldiers(runtime, baseIndex, partner);
        if (!soldiers.has_value()) {
            result.status = NativeBaseSolPowStatus::missing_soldier_slot;
            return result;
        }
        const auto power = base_soldier_power_detail::getSolPow(
            *baseTypes, slice, *soldiers, partner);
        if (!power.has_value()) {
            result.status = NativeBaseSolPowStatus::get_sol_pow_failed;
            return result;
        }
        value = battle::battle_math_detail::wrapAdd(value, *power);
    }

    if (!base->battleAttackerStateIndex.has_value()) {
        result.status =
            NativeBaseSolPowStatus::missing_battle_attacker_marker;
        return result;
    }
    const std::int32_t attacker = *base->battleAttackerStateIndex;
    if (attacker != -1) {
        if (attacker < 0 ||
            attacker >= static_cast<std::int32_t>(kStateCount)) {
            result.status = NativeBaseSolPowStatus::invalid_state_index;
            return result;
        }
        const auto attackerSoldiers =
            base_soldier_power_detail::baseSoldiers(runtime, baseIndex, attacker);
        if (!attackerSoldiers.has_value()) {
            result.status = NativeBaseSolPowStatus::missing_soldier_slot;
            return result;
        }
        const auto attackerInitialPower =
            base_soldier_power_detail::getSolPow(
                *baseTypes, slice, *attackerSoldiers, attacker);
        if (!attackerInitialPower.has_value()) {
            result.status = NativeBaseSolPowStatus::get_sol_pow_failed;
            return result;
        }
        std::int32_t attackerPower = *attackerInitialPower;

        // Damage/attacker contribution uses direct IsUnion checks but does not
        // apply the entered-state-mask gate used by the base-state loop above.
        for (std::int32_t partner = 0;
             partner < static_cast<std::int32_t>(kStateCount);
             ++partner) {
            const auto isUnion =
                base_soldier_power_detail::isNativeUnion(
                    runtime, attacker, partner);
            if (!isUnion.has_value()) {
                result.status = NativeBaseSolPowStatus::missing_team_index;
                return result;
            }
            if (!*isUnion) continue;

            const auto soldiers =
                base_soldier_power_detail::baseSoldiers(runtime, baseIndex, partner);
            if (!soldiers.has_value()) {
                result.status = NativeBaseSolPowStatus::missing_soldier_slot;
                return result;
            }
            const auto power = base_soldier_power_detail::getSolPow(
                *baseTypes, slice, *soldiers, partner);
            if (!power.has_value()) {
                result.status = NativeBaseSolPowStatus::get_sol_pow_failed;
                return result;
            }
            attackerPower =
                battle::battle_math_detail::wrapAdd(attackerPower, *power);
        }

        result.attackerPower = attackerPower;
        if (owner == stateIndex) {
            value = battle::battle_math_detail::wrapSubtract(
                value, attackerPower);
        } else if (attacker == stateIndex) {
            value = battle::battle_math_detail::wrapAdd(
                value, attackerPower);
        }
    }

    result.value = value;
    result.status = NativeBaseSolPowStatus::success;
    return result;
}

} // namespace hills_and_rivers::game
