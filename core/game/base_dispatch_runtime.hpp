#pragma once

#include "army_route_reservations.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>

namespace hills_and_rivers::game {

inline constexpr std::size_t kBaseDispatchSlotCount = 5;

// The final two BASE_DATA arrays (+0x8C..+0xB0). All five words are retained;
// normal army-dispatch owner indices are still restricted to states 0..3.
struct BaseDispatchAmounts {
    std::array<std::int32_t, kBaseDispatchSlotCount> dispatchPool{};
    std::array<std::int32_t, kBaseDispatchSlotCount> pendingSendAmount{};
};

class BaseDispatchRuntime {
public:
    using Record = BaseDispatchAmounts;

    [[nodiscard]] const Record* base(std::int32_t baseIndex) const noexcept {
        if (baseIndex < 0 ||
            baseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            return nullptr;
        }
        return &bases_[static_cast<std::size_t>(baseIndex)];
    }

    [[nodiscard]] std::optional<std::int32_t> dispatchPool(
        std::int32_t baseIndex, std::int32_t stateIndex) const noexcept
    {
        const Record* record = base(baseIndex);
        if (record == nullptr || !validSlot(stateIndex)) return std::nullopt;
        return record->dispatchPool[static_cast<std::size_t>(stateIndex)];
    }

    [[nodiscard]] std::optional<std::int32_t> pendingSendAmount(
        std::int32_t baseIndex, std::int32_t stateIndex) const noexcept
    {
        const Record* record = base(baseIndex);
        if (record == nullptr || !validSlot(stateIndex)) return std::nullopt;
        return record->pendingSendAmount[static_cast<std::size_t>(stateIndex)];
    }

    [[nodiscard]] bool setDispatchPool(
        std::int32_t baseIndex,
        std::int32_t stateIndex,
        std::int32_t value) noexcept
    {
        if (!validBase(baseIndex) || !validSlot(stateIndex)) return false;
        bases_[static_cast<std::size_t>(baseIndex)]
            .dispatchPool[static_cast<std::size_t>(stateIndex)] = value;
        return true;
    }

    [[nodiscard]] bool setPendingSendAmount(
        std::int32_t baseIndex,
        std::int32_t stateIndex,
        std::int32_t value) noexcept
    {
        if (!validBase(baseIndex) || !validSlot(stateIndex)) return false;
        bases_[static_cast<std::size_t>(baseIndex)]
            .pendingSendAmount[static_cast<std::size_t>(stateIndex)] = value;
        return true;
    }

private:
    [[nodiscard]] static constexpr bool validBase(
        std::int32_t baseIndex) noexcept {
        return baseIndex >= 0 &&
            baseIndex < static_cast<std::int32_t>(kBaseCount);
    }

    [[nodiscard]] static constexpr bool validSlot(
        std::int32_t stateIndex) noexcept {
        return stateIndex >= 0 &&
            stateIndex < static_cast<std::int32_t>(kBaseDispatchSlotCount);
    }

    std::array<Record, kBaseCount> bases_{};
};

enum class ArmyDispatchAccountingStatus {
    success,
    invalid_source_base,
    invalid_owner_state
};

namespace detail {

// ARM's native 32-bit integer subtraction wraps in the word. Reproduce that
// explicitly rather than invoking signed-overflow undefined behavior in C++.
[[nodiscard]] inline std::int32_t subtractNativeInt32(
    std::int32_t value, std::int32_t amount) noexcept
{
    static_assert(sizeof(std::int32_t) == sizeof(std::uint32_t),
                  "native dispatch arithmetic requires 32-bit words");
    const std::uint32_t resultBits =
        static_cast<std::uint32_t>(value) - static_cast<std::uint32_t>(amount);
    std::int32_t result = 0;
    std::memcpy(&result, &resultBits, sizeof(result));
    return result;
}

[[nodiscard]] inline std::int32_t addNativeInt32(
    std::int32_t value, std::int32_t amount) noexcept
{
    const std::uint32_t resultBits =
        static_cast<std::uint32_t>(value) + static_cast<std::uint32_t>(amount);
    std::int32_t result = 0;
    std::memcpy(&result, &resultBits, sizeof(result));
    return result;
}

} // namespace detail

// SetArmyMove's post-branch dispatch commit for its reserve=true path:
// subtract ARMY_DATA +0x08 from BASE_DATA +0x8C+4*owner and zero
// BASE_DATA +0xA0+4*owner. Call this explicitly; unreserved setup does not
// perform this commit. No garrison or pending-gauge rebalancing is implied.
[[nodiscard]] inline ArmyDispatchAccountingStatus commitArmyDispatchAccounting(
    BaseDispatchRuntime& dispatch,
    const ArmyRouteState& army) noexcept
{
    if (army.sourceBaseIndex < 0 ||
        army.sourceBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        return ArmyDispatchAccountingStatus::invalid_source_base;
    }
    if (army.ownerStateIndex < 0 ||
        army.ownerStateIndex >= static_cast<std::int32_t>(kReservationOwnerCount)) {
        return ArmyDispatchAccountingStatus::invalid_owner_state;
    }

    const auto oldPool =
        dispatch.dispatchPool(army.sourceBaseIndex, army.ownerStateIndex);
    if (!oldPool.has_value()) {
        return ArmyDispatchAccountingStatus::invalid_source_base;
    }

    const std::int32_t newPool =
        detail::subtractNativeInt32(*oldPool, army.soldierCount);
    const bool poolUpdated = dispatch.setDispatchPool(
        army.sourceBaseIndex, army.ownerStateIndex, newPool);
    const bool pendingCleared = dispatch.setPendingSendAmount(
        army.sourceBaseIndex, army.ownerStateIndex, 0);
    if (!poolUpdated || !pendingCleared) {
        return ArmyDispatchAccountingStatus::invalid_source_base;
    }
    return ArmyDispatchAccountingStatus::success;
}

} // namespace hills_and_rivers::game
