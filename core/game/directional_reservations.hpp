#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::game {

inline constexpr std::size_t kDirectionReservationCount = 4;
inline constexpr std::size_t kReservationOwnerCount = 4;

// Runtime-only BASE_DATA outgoing-army reservation words. These are not part
// of the 14-byte map input record; MapData initializes them to zero on load.
class DirectionReservationMasks {
public:
    using Storage = std::array<std::uint32_t, kDirectionReservationCount>;

    constexpr DirectionReservationMasks() noexcept = default;

    // Raw restore path for suspend/runtime snapshots. All 32 bits are retained,
    // including bits whose interpretation is not exposed by this API.
    explicit constexpr DirectionReservationMasks(Storage rawMasks) noexcept
        : masks_(rawMasks) {}

    [[nodiscard]] constexpr const Storage& rawMasks() const noexcept {
        return masks_;
    }

    constexpr void restoreRawMasks(const Storage& rawMasks) noexcept {
        masks_ = rawMasks;
    }

    // Invalid direction/owner inputs are represented as nullopt rather than
    // being confused with a valid, clear bit.
    [[nodiscard]] std::optional<bool> isReserved(
        std::int32_t direction,
        std::int32_t ownerState) const noexcept
    {
        if (!validDirection(direction) || !validOwner(ownerState)) {
            return std::nullopt;
        }
        const std::uint32_t ownerBit =
            std::uint32_t{1} << static_cast<unsigned>(ownerState);
        return (masks_[static_cast<std::size_t>(direction)] & ownerBit) != 0;
    }

    // SetArmyMove(..., reserve=true): set this owner's bit in one direction.
    [[nodiscard]] bool reserve(
        std::int32_t direction,
        std::int32_t ownerState) noexcept
    {
        if (!validDirection(direction) || !validOwner(ownerState)) {
            return false;
        }
        const std::uint32_t ownerBit =
            std::uint32_t{1} << static_cast<unsigned>(ownerState);
        masks_[static_cast<std::size_t>(direction)] |= ownerBit;
        return true;
    }

    // ArmyArrival: clear only the arriving owner's bit in that direction.
    [[nodiscard]] bool release(
        std::int32_t direction,
        std::int32_t ownerState) noexcept
    {
        if (!validDirection(direction) || !validOwner(ownerState)) {
            return false;
        }
        const std::uint32_t ownerBit =
            std::uint32_t{1} << static_cast<unsigned>(ownerState);
        masks_[static_cast<std::size_t>(direction)] &= ~ownerBit;
        return true;
    }

    // ArmyCarry cleanup: native branches clear the whole selected direction
    // word, not just one owner's bit.
    [[nodiscard]] bool clearDirection(std::int32_t direction) noexcept {
        if (!validDirection(direction)) return false;
        masks_[static_cast<std::size_t>(direction)] = 0;
        return true;
    }

    // MapData::LoadMapData initializes all four words to zero.
    void clearAll() noexcept {
        for (std::uint32_t& mask : masks_) {
            mask = 0;
        }
    }

private:
    [[nodiscard]] static constexpr bool validDirection(
        std::int32_t direction) noexcept
    {
        return direction >= 0 &&
            direction < static_cast<std::int32_t>(kDirectionReservationCount);
    }

    [[nodiscard]] static constexpr bool validOwner(
        std::int32_t ownerState) noexcept
    {
        return ownerState >= 0 &&
            ownerState < static_cast<std::int32_t>(kReservationOwnerCount);
    }

    Storage masks_{};
};

} // namespace hills_and_rivers::game
