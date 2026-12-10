#pragma once

#include "army_movement_progress.hpp"
#include "directional_reservations.hpp"
#include "map_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace hills_and_rivers::game {

inline constexpr std::size_t kNativeArmyDataRecordCount = 30;

using BaseDirectionReservationTable =
    std::array<DirectionReservationMasks, kBaseCount>;

// Owned value projection of the native fourteen-word ARMY_DATA record.
// Words with unresolved gameplay meaning remain raw and round-trip unchanged.
struct ArmyRouteState {
    using RawWords = std::array<std::int32_t, 14>;

    std::int32_t ownerStateIndex{-1};          // +0x00
    std::int32_t sourceOwnerAffiliation{-1};   // +0x04, source-owner snapshot
    std::int32_t soldierCount{0};              // +0x08
    std::int32_t sourceBaseIndex{-1};           // +0x0C
    std::int32_t direction{-1};                 // +0x10
    std::int32_t nextBaseIndex{-1};             // +0x14
    std::int32_t chainIndex{-1};                // +0x18, GetChain result
    ArmyMovementProgress movementProgress{};   // +0x1C/+0x20/+0x24
    std::int32_t armyEventValue{-1};             // +0x28
    std::int32_t rawWord2C{-1};                 // +0x2C, meaning unresolved
    std::int32_t rawWord30{0};                  // +0x30, meaning unresolved
    std::int32_t movementVisualState{1};        // +0x34, selector 0..3

    // Explicit word-order projection for save/import code. This does not rely
    // on compiler struct layout, padding, or host endianness.
    [[nodiscard]] constexpr RawWords rawWords() const noexcept {
        return {{
            ownerStateIndex, sourceOwnerAffiliation, soldierCount,
            sourceBaseIndex, direction, nextBaseIndex, chainIndex,
            movementProgress.rawValue(), movementProgress.progressLimit(),
            movementProgress.segmentSpan(), armyEventValue, rawWord2C,
            rawWord30, movementVisualState
        }};
    }

    constexpr void restoreRawWords(const RawWords& words) noexcept {
        ownerStateIndex = words[0];
        sourceOwnerAffiliation = words[1];
        soldierCount = words[2];
        sourceBaseIndex = words[3];
        direction = words[4];
        nextBaseIndex = words[5];
        chainIndex = words[6];
        movementProgress.restoreRawValues(words[7], words[8], words[9]);
        armyEventValue = words[10];
        rawWord2C = words[11];
        rawWord30 = words[12];
        movementVisualState = words[13];
    }

    // ArmyInit is a partial reset: only +0x00/+0x04/+0x08 are written here.
    // The caller remains responsible for any route/reservation cleanup that
    // precedes the native reset path.
    constexpr void applyArmyInitPartialReset() noexcept {
        ownerStateIndex = -1;
        sourceOwnerAffiliation = -1;
        soldierCount = 0;
    }

    // Native setArmyEvent/getArmyEvent accessors operate on +0x28.
    constexpr void setArmyEvent(std::int32_t value) noexcept {
        armyEventValue = value;
    }

    [[nodiscard]] constexpr std::int32_t getArmyEvent() const noexcept {
        return armyEventValue;
    }

    // +0x18 is supplied by the caller's GetChain result. Its numeric domain
    // is kept raw here rather than guessed from a direction or base index.
    constexpr void setChainIndex(std::int32_t value) noexcept {
        chainIndex = value;
    }

    // +0x34 is consumed as a 0..3 movement-presentation selector. It can
    // change at path-segment boundaries and is not a permanent owner/direction.
    [[nodiscard]] constexpr bool setMovementVisualState(
        std::int32_t value) noexcept {
        if (value < 0 || value > 3) return false;
        movementVisualState = value;
        return true;
    }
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

namespace detail {

[[nodiscard]] inline ArmyRouteReservationResult validateArmyRouteSegment(
    const MapState& map,
    const ArmyRouteState& army,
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
    return {ArmyRouteOperationStatus::success, linkedBase};
}

constexpr void applyArmyRouteSegmentSetup(
    ArmyRouteState& army,
    std::int32_t direction,
    std::int32_t nextBaseIndex) noexcept
{
    army.direction = direction;
    army.nextBaseIndex = nextBaseIndex;
    // SetArmyMove's common route-field resets. GetChain's +0x18 result and
    // SetArmySpeed's +0x20/+0x24 geometry results remain caller-supplied.
    army.setArmyEvent(-1);
    army.rawWord2C = -1;
    army.rawWord30 = 0;
    army.movementProgress.startNewRoute();
    army.movementVisualState = army.ownerStateIndex;
}

} // namespace detail

[[nodiscard]] inline ArmyRouteReservationResult reserveArmyRouteSegment(
    const MapState& map,
    BaseDirectionReservationTable& reservations,
    ArmyRouteState& army,
    std::int32_t direction) noexcept
{
    const ArmyRouteReservationResult validated =
        detail::validateArmyRouteSegment(map, army, direction);
    if (!validated) return validated;

    const bool reserved = reservations[
        static_cast<std::size_t>(army.sourceBaseIndex)].reserve(
            direction, army.ownerStateIndex);
    if (!reserved) {
        return {ArmyRouteOperationStatus::invalid_direction, -1};
    }

    detail::applyArmyRouteSegmentSetup(army, direction, validated.nextBaseIndex);
    return validated;
}

// SetArmyMove(..., reserve=false): performs the common record setup but
// deliberately skips the reservation-mask and EventCheck branch.
[[nodiscard]] inline ArmyRouteReservationResult
startArmyRouteSegmentWithoutReservation(
    const MapState& map,
    ArmyRouteState& army,
    std::int32_t direction) noexcept
{
    const ArmyRouteReservationResult validated =
        detail::validateArmyRouteSegment(map, army, direction);
    if (!validated) return validated;

    detail::applyArmyRouteSegmentSetup(army, direction, validated.nextBaseIndex);
    return validated;
}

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

// Native ArmyArrival's continue/relay branch first releases this segment's
// reservation, then promotes its target (+0x14) to the next source (+0x0C).
// Merge/stop/battle callers must use releaseArmyRouteSegment instead.
[[nodiscard]] inline ArmyRouteOperationStatus relayArmyRouteSegment(
    BaseDirectionReservationTable& reservations,
    ArmyRouteState& army) noexcept
{
    if (army.nextBaseIndex < 0 ||
        army.nextBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        return ArmyRouteOperationStatus::invalid_neighbor_index;
    }

    const ArmyRouteOperationStatus released =
        releaseArmyRouteSegment(reservations, army);
    if (released != ArmyRouteOperationStatus::success) {
        return released;
    }

    army.sourceBaseIndex = army.nextBaseIndex;
    return ArmyRouteOperationStatus::success;
}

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
