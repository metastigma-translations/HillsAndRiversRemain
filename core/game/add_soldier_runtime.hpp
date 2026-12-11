#pragma once

// Portable projection of native Scene::Game::AddSoldier(int,int,int).
// The caller must provide a complete 30-row ARMY_DATA owner/soldier snapshot;
// omitted rows are not silently treated as empty.

#include "map_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>

namespace hills_and_rivers::game {

inline constexpr std::size_t kAddSoldierArmyRecordCount = 30;
inline constexpr std::size_t kAddSoldierBaseRecordCount = kBaseCount;
inline constexpr std::size_t kAddSoldierSlotCount = 5;
inline constexpr std::int32_t kNativeAddSoldierBaseCap = 999;
inline constexpr std::int32_t kNativeAddSoldierSallyCombinedCap = 100;
inline constexpr std::int32_t kNativeSallyGameModeSelector = 2;

struct AddSoldierBaseRecordSnapshot {
    bool occupied{false}; // BASE_DATA +0x00 != -1
    std::int32_t ownerStateIndex{-1};
    std::array<std::int32_t,kAddSoldierSlotCount> soldierCounts{};
};

struct AddSoldierArmyRecordSnapshot {
    // All thirty rows must be supplied, including empty rows (owner == -1).
    bool known{false};
    std::int32_t ownerStateIndex{-1}; // ARMY_DATA +0x00
    std::int32_t soldierCount{0};     // ARMY_DATA +0x08
};

struct AddSoldierSnapshot {
    std::array<AddSoldierBaseRecordSnapshot,kAddSoldierBaseRecordCount> bases{};
    std::array<AddSoldierArmyRecordSnapshot,kAddSoldierArmyRecordCount> armies{};
};

enum class NativeAddSoldierStatus {
    success,
    ignored_neutral_slot,
    invalid_base_index,
    invalid_state_index,
    missing_dispatch_pool,
    incomplete_army_snapshot,
    missing_sally_mode_flag,
    missing_sally_provisional_army_index,
    invalid_sally_provisional_army_index,
    commit_failed
};

struct NativeAddSoldierResult {
    NativeAddSoldierStatus status{NativeAddSoldierStatus::invalid_base_index};
    std::int32_t baseIndex{-1};
    std::int32_t stateIndex{-1};
    std::int32_t amount{0};
    std::int32_t oldSoldierCount{0};
    std::int32_t initialSoldierCandidate{0};
    std::int32_t globalSoldierTotalAfterInitialWrite{0};
    std::int32_t provisionalArmySoldiers{0};
    std::int32_t finalSoldierCount{0};
    std::int32_t oldDispatchPool{0};
    std::int32_t newDispatchPool{0};
    bool ownerMinimumApplied{false};
    bool perBase999CapApplied{false};
    bool faction999CapApplied{false};
    bool sally100CapApplied{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeAddSoldierStatus::success;
    }
};

namespace add_soldier_detail {

// ARM ADD/SUB operations preserve the low 32 bits. Avoid C++ signed-overflow
// undefined behavior while retaining the native signed bit pattern for later
// comparisons.
[[nodiscard]] inline std::int32_t addNativeInt32(
    std::int32_t lhs, std::int32_t rhs) noexcept {
    const std::uint32_t bits =
        static_cast<std::uint32_t>(lhs) + static_cast<std::uint32_t>(rhs);
    std::int32_t result = 0;
    static_assert(sizeof(result) == sizeof(bits),
                  "native 32-bit arithmetic requires 32-bit int storage");
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

[[nodiscard]] inline std::int32_t subtractNativeInt32(
    std::int32_t lhs, std::int32_t rhs) noexcept {
    const std::uint32_t bits =
        static_cast<std::uint32_t>(lhs) - static_cast<std::uint32_t>(rhs);
    std::int32_t result = 0;
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

} // namespace add_soldier_detail

// Mirrors the value/cap path in AddSoldier:
//
// 1. state == -1 returns without changing the neutral slot.
// 2. Add amount to BASE_DATA[base].soldier[state]. If that base is owned by
//    this state, a result below 1 becomes 1; otherwise a result below 0
//    becomes 0. Then clamp this one base slot to 999.
// 3. GetSoldier(state) is evaluated after that first write. It sums the
//    matching soldier slot from every occupied BASE_DATA row, irrespective of
//    base owner, plus +0x08 from every ARMY_DATA row whose +0x00 owner matches.
//    If that total is >999, subtract (total-999) from this base's slot.
// 4. In Game +0xA7E4 mode 2, read Game +0xA698. If nonzero, the provisional
//    ARMY_DATA row selected by Game +0xABB8 contributes its +0x08 count;
//    otherwise that contribution is zero. When baseSoldiers+armySoldiers >100,
//    replace this base's slot with 100-armySoldiers.
// 5. The dispatch pool receives oldPool + finalSlot - oldSlot. Pending +0xA0
//    is not touched.
//
// The order of the 999 faction cap and the Sally 100 combined cap is native.
// The caller supplies raw Game mode/Sally fields and the complete army table.
[[nodiscard]] inline NativeAddSoldierResult calculateNativeAddSoldier(
    const AddSoldierSnapshot& snapshot,
    std::int32_t baseIndex,
    std::int32_t stateIndex,
    std::int32_t amount,
    std::int32_t gameModeSelector,
    std::optional<std::uint8_t> sallyModeFlag,
    std::optional<std::int32_t> provisionalArmyIndex,
    std::optional<std::int32_t> dispatchPoolBefore) noexcept
{
    NativeAddSoldierResult result{};
    result.baseIndex = baseIndex;
    result.stateIndex = stateIndex;
    result.amount = amount;

    if (baseIndex < 0 ||
        baseIndex >= static_cast<std::int32_t>(kAddSoldierBaseRecordCount)) {
        result.status = NativeAddSoldierStatus::invalid_base_index;
        return result;
    }
    if (stateIndex == -1) {
        result.status = NativeAddSoldierStatus::ignored_neutral_slot;
        return result;
    }
    if (stateIndex < 0 || stateIndex >= 4) {
        result.status = NativeAddSoldierStatus::invalid_state_index;
        return result;
    }
    if (!dispatchPoolBefore.has_value()) {
        result.status = NativeAddSoldierStatus::missing_dispatch_pool;
        return result;
    }

    // GetSoldier(state) reads all 30 records. An unknown row must never be
    // assumed empty because doing so can miss the native faction-wide 999 cap.
    for (const AddSoldierArmyRecordSnapshot& army : snapshot.armies) {
        if (!army.known) {
            result.status = NativeAddSoldierStatus::incomplete_army_snapshot;
            return result;
        }
    }

    std::int32_t sallyArmySoldiers = 0;
    if (gameModeSelector == kNativeSallyGameModeSelector) {
        if (!sallyModeFlag.has_value()) {
            result.status = NativeAddSoldierStatus::missing_sally_mode_flag;
            return result;
        }
        if (*sallyModeFlag != 0) {
            if (!provisionalArmyIndex.has_value()) {
                result.status =
                    NativeAddSoldierStatus::missing_sally_provisional_army_index;
                return result;
            }
            if (*provisionalArmyIndex < 0 ||
                *provisionalArmyIndex >=
                    static_cast<std::int32_t>(kAddSoldierArmyRecordCount)) {
                result.status =
                    NativeAddSoldierStatus::invalid_sally_provisional_army_index;
                return result;
            }
            sallyArmySoldiers = snapshot.armies[
                static_cast<std::size_t>(*provisionalArmyIndex)].soldierCount;
        }
    }

    const AddSoldierBaseRecordSnapshot& target =
        snapshot.bases[static_cast<std::size_t>(baseIndex)];
    const std::int32_t oldSoldiers =
        target.soldierCounts[static_cast<std::size_t>(stateIndex)];
    result.oldSoldierCount = oldSoldiers;
    result.oldDispatchPool = *dispatchPoolBefore;
    result.provisionalArmySoldiers = sallyArmySoldiers;

    std::int32_t candidate =
        add_soldier_detail::addNativeInt32(oldSoldiers, amount);
    const std::int32_t ownerMinimum =
        target.ownerStateIndex == stateIndex ? 1 : 0;
    if (candidate < ownerMinimum) {
        candidate = ownerMinimum;
        result.ownerMinimumApplied = true;
    }
    if (candidate > kNativeAddSoldierBaseCap) {
        candidate = kNativeAddSoldierBaseCap;
        result.perBase999CapApplied = true;
    }
    result.initialSoldierCandidate = candidate;

    // Exact GetSoldier(state) observation after the initial BASE_DATA write:
    // include all occupied base rows and all matching army-owner rows.
    std::int32_t globalSoldiers = 0;
    for (std::size_t index = 0; index < snapshot.bases.size(); ++index) {
        const AddSoldierBaseRecordSnapshot& base = snapshot.bases[index];
        if (!base.occupied) continue;
        const std::int32_t count =
            index == static_cast<std::size_t>(baseIndex)
                ? candidate
                : base.soldierCounts[static_cast<std::size_t>(stateIndex)];
        globalSoldiers = add_soldier_detail::addNativeInt32(
            globalSoldiers, count);
    }
    for (const AddSoldierArmyRecordSnapshot& army : snapshot.armies) {
        if (army.ownerStateIndex == stateIndex) {
            globalSoldiers = add_soldier_detail::addNativeInt32(
                globalSoldiers, army.soldierCount);
        }
    }
    result.globalSoldierTotalAfterInitialWrite = globalSoldiers;

    if (globalSoldiers > kNativeAddSoldierBaseCap) {
        const std::int32_t overflow =
            add_soldier_detail::subtractNativeInt32(
                globalSoldiers, kNativeAddSoldierBaseCap);
        candidate = add_soldier_detail::subtractNativeInt32(
            candidate, overflow);
        result.faction999CapApplied = true;
    }

    // Native order: this Sally branch runs after the faction-wide 999 cap.
    // It is gated by game mode 2, not by IsSallyBase(); the mode flag merely
    // decides whether the provisional army contributes to the 100 cap.
    if (gameModeSelector == kNativeSallyGameModeSelector) {
        const std::int32_t combined =
            add_soldier_detail::addNativeInt32(candidate, sallyArmySoldiers);
        if (combined > kNativeAddSoldierSallyCombinedCap) {
            candidate = add_soldier_detail::subtractNativeInt32(
                kNativeAddSoldierSallyCombinedCap, sallyArmySoldiers);
            result.sally100CapApplied = true;
        }
    }

    result.finalSoldierCount = candidate;
    const std::int32_t delta =
        add_soldier_detail::subtractNativeInt32(candidate, oldSoldiers);
    result.newDispatchPool =
        add_soldier_detail::addNativeInt32(*dispatchPoolBefore, delta);
    result.status = NativeAddSoldierStatus::success;
    return result;
}

} // namespace hills_and_rivers::game
