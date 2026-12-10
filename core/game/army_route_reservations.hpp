#pragma once

#include "army_movement_progress.hpp"
#include "directional_reservations.hpp"
#include "map_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace hills_and_rivers::game {

using BaseDirectionReservationTable =
    std::array<DirectionReservationMasks, kBaseCount>;

// A deliberately small projection of the ARMY_DATA route fields involved in
// directional reservation. It is not a complete ARMY_DATA model.
struct ArmyRouteState {
    std::int32_t ownerStateIndex{-1};     // ARMY_DATA +0x00
    std::int32_t sourceBaseIndex{-1};     // ARMY_DATA +0x0C
    std::int32_t direction{-1};           // ARMY_DATA +0x10
    std::int32_t nextBaseIndex{-1};       // ARMY_DATA +0x14
    ArmyMovementProgress movementProgress{}; // ARMY_DATA +0x1C
};

enum class ArmyRouteOperationStatus {
    success,
    invalid_source_base,
    invalid_direction,
    invalid_owner_state,
    no_neighbor_link,
    invalid_neighbor_index
};

struct ArmyRouteReservationResult {
    ArmyRouteOperationStatus status{ArmyRouteOperationStatus::invalid_source_base};
    std::int32_t nextBaseIndex{-1};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ArmyRouteOperationStatus::success;
    }
};

[[nodiscard]] inline ArmyRouteReservationResult reserveArmyRouteSegment(
    const MapState& map,
    BaseDirectionReservationTable& reservations,
    ArmyRouteState& army,
    std::int32_t direction) noexcept
{
    if (army.sourceBaseIndex < 0 ||
        army.sourceBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        return {ArmyRouteOperationStatus::invalid_source_base, -1};
    }
    if (direction < 0 ||
        direction >= static_cast<std::int32_t>(kDirectionReservationCount)) {
        return {ArmyRouteOperationStatus::invalid_direction, -1};
    }
    if (army.ownerStateIndex < 0 ||
        army.ownerStateIndex >= static_cast<std::int32_t>(kReservationOwnerCount)) {
        return {ArmyRouteOperationStatus::invalid_owner_state, -1};
    }

    const std::int8_t linkedBase =
        map.bases[static_cast<std::size_t>(army.sourceBaseIndex)]
            .neighborBaseIndices[static_cast<std::size_t>(direction)];
    if (linkedBase == -1) {
        return {ArmyRouteOperationStatus::no_neighbor_link, -1};
    }
    if (linkedBase < 0 ||
        linkedBase >= static_cast<std::int8_t>(kBaseCount)) {
        return {ArmyRouteOperationStatus::invalid_neighbor_index, -1};
    }

    // All inputs have been validated; the reservation write cannot fail.
    const std::int32_t nextBaseIndex = linkedBase;
    const bool reserved = reservations[
        static_cast<std::size_t>(army.sourceBaseIndex)].reserve(
            direction, army.ownerStateIndex);
    if (!reserved) {
        return {ArmyRouteOperationStatus::invalid_direction, -1};
    }

    army.direction = direction;
    army.nextBaseIndex = nextBaseIndex;
    army.movementProgress.startNewRoute();
    return {ArmyRouteOperationStatus::success, nextBaseIndex};
}

// ArmyArrival releases the reservation from the segment's original source
// base. The caller advances sourceBaseIndex only after this operation.
[[nodiscard]] inline ArmyRouteOperationStatus releaseArmyRouteSegment(
    BaseDirectionReservationTable& reservations,
    const ArmyRouteState& army) noexcept
{
    if (army.sourceBaseIndex < 0 ||
        army.sourceBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        return ArmyRouteOperationStatus::invalid_source_base;
    }
    if (army.direction < 0 ||
        army.direction >= static_cast<std::int32_t>(kDirectionReservationCount)) {
        return ArmyRouteOperationStatus::invalid_direction;
    }
    if (army.ownerStateIndex < 0 ||
        army.ownerStateIndex >= static_cast<std::int32_t>(kReservationOwnerCount)) {
        return ArmyRouteOperationStatus::invalid_owner_state;
    }

    return reservations[static_cast<std::size_t>(army.sourceBaseIndex)]
        .release(army.direction, army.ownerStateIndex)
        ? ArmyRouteOperationStatus::success
        : ArmyRouteOperationStatus::invalid_direction;
}

// ArmyCarry cleanup is a whole-word clear of the affected source-base slot.
// It is intentionally not an owner-bit release.
[[nodiscard]] inline ArmyRouteOperationStatus clearArmyCarryDirection(
    BaseDirectionReservationTable& reservations,
    std::int32_t sourceBaseIndex,
    std::int32_t direction) noexcept
{
    if (sourceBaseIndex < 0 ||
        sourceBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        return ArmyRouteOperationStatus::invalid_source_base;
    }
    if (direction < 0 ||
        direction >= static_cast<std::int32_t>(kDirectionReservationCount)) {
        return ArmyRouteOperationStatus::invalid_direction;
    }

    return reservations[static_cast<std::size_t>(sourceBaseIndex)]
        .clearDirection(direction)
        ? ArmyRouteOperationStatus::success
        : ArmyRouteOperationStatus::invalid_direction;
}

} // namespace hills_and_rivers::game
