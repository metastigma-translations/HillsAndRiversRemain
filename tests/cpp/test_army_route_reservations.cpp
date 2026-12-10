#include "../../core/game/army_route_reservations.hpp"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>

using namespace hills_and_rivers;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

bool testSetArmyMoveReservesAndStoresRouteFields() {
    game::MapState map{};
    map.bases[7].neighborBaseIndices = {{-1, 21, 22, 23}};
    game::BaseDirectionReservationTable reservations{};
    game::ArmyRouteState army{};
    army.ownerStateIndex = 2;
    army.sourceBaseIndex = 7;

    const auto result =
        game::reserveArmyRouteSegment(map, reservations, army, 2);
    return expect(static_cast<bool>(result),
                  "valid SetArmyMove reserve path must succeed")
        && expect(result.nextBaseIndex == 22
                      && army.direction == 2 && army.nextBaseIndex == 22,
                  "route direction and linked next base must be stored")
        && expect(army.movementProgress.rawValue() == 0
                      && army.movementProgress.active(),
                  "SetArmyMove route setup resets ARMY_DATA progress to zero")
        && expect(reservations[7].isReserved(2, 2) ==
                      std::optional<bool>{true},
                  "the army owner's bit must be set on the source-base direction word")
        && expect(reservations[7].isReserved(1, 2) ==
                      std::optional<bool>{false},
                  "other direction slots remain independent");
}

bool testNoLinkDoesNotMutateArmyOrMasks() {
    game::MapState map{};
    map.bases[3].neighborBaseIndices = {{-1, -1, -1, -1}};
    game::BaseDirectionReservationTable reservations{};
    game::ArmyRouteState army{};
    army.ownerStateIndex = 1;
    army.sourceBaseIndex = 3;
    army.direction = 77;
    army.nextBaseIndex = 88;

    const auto result =
        game::reserveArmyRouteSegment(map, reservations, army, 0);
    return expect(result.status == game::ArmyRouteOperationStatus::no_neighbor_link,
                  "native -1 neighbor sentinel must reject a route reservation")
        && expect(army.direction == 77 && army.nextBaseIndex == 88,
                  "invalid route setup must not partially overwrite ARMY_DATA route fields")
        && expect(reservations[3].rawMasks() ==
                      game::DirectionReservationMasks::Storage{{0, 0, 0, 0}},
                  "invalid route setup must not set a reservation bit");
}

bool testReservationValidatesIndicesAndLinkRange() {
    game::MapState map{};
    map.bases[0].neighborBaseIndices[0] = 100;
    map.bases[0].neighborBaseIndices[1] = -2;
    map.bases[0].neighborBaseIndices[2] = 5;
    game::BaseDirectionReservationTable reservations{};
    game::ArmyRouteState army{};
    army.ownerStateIndex = 0;
    army.sourceBaseIndex = 0;

    const auto outOfRangeTarget =
        game::reserveArmyRouteSegment(map, reservations, army, 0);
    const auto invalidNegativeTarget =
        game::reserveArmyRouteSegment(map, reservations, army, 1);
    const auto invalidDirection =
        game::reserveArmyRouteSegment(map, reservations, army, 4);
    army.ownerStateIndex = 4;
    const auto invalidOwner =
        game::reserveArmyRouteSegment(map, reservations, army, 2);
    army.ownerStateIndex = 0;
    army.sourceBaseIndex = 100;
    const auto invalidSource =
        game::reserveArmyRouteSegment(map, reservations, army, 2);

    return expect(outOfRangeTarget.status ==
                      game::ArmyRouteOperationStatus::invalid_neighbor_index
                  && invalidNegativeTarget.status ==
                      game::ArmyRouteOperationStatus::invalid_neighbor_index,
                  "linked base indices outside 0..99 must be rejected")
        && expect(invalidDirection.status ==
                      game::ArmyRouteOperationStatus::invalid_direction
                  && invalidOwner.status ==
                      game::ArmyRouteOperationStatus::invalid_owner_state
                  && invalidSource.status ==
                      game::ArmyRouteOperationStatus::invalid_source_base,
                  "source, direction and owner indices must be validated")
        && expect(reservations[0].rawMasks() ==
                      game::DirectionReservationMasks::Storage{{0, 0, 0, 0}},
                  "rejected route requests must not mutate reservation masks");
}

bool testArrivalClearsOnlyThisArmyOwnerBit() {
    game::BaseDirectionReservationTable reservations{};
    game::ArmyRouteState army{};
    army.ownerStateIndex = 1;
    army.sourceBaseIndex = 9;
    army.direction = 3;
    army.nextBaseIndex = 44;

    if (!expect(reservations[9].reserve(3, 0)
                    && reservations[9].reserve(3, 1)
                    && reservations[9].reserve(3, 3)
                    && reservations[9].reserve(2, 1),
                "arrival fixture reservations must be accepted")) {
        return false;
    }

    const auto status =
        game::releaseArmyRouteSegment(reservations, army);
    return expect(status == game::ArmyRouteOperationStatus::success,
                  "ArmyArrival route release must succeed")
        && expect(reservations[9].rawMasks()[3] ==
                      ((std::uint32_t{1} << 0) | (std::uint32_t{1} << 3)),
                  "arrival clears only the arriving owner's bit in the original slot")
        && expect(reservations[9].rawMasks()[2] == (std::uint32_t{1} << 1),
                  "arrival leaves other source-base directions intact")
        && expect(army.sourceBaseIndex == 9 && army.direction == 3,
                  "release does not advance the army's source route fields");
}

bool testCarryCleanupClearsWholeDirectionWord() {
    game::BaseDirectionReservationTable reservations{};
    if (!expect(reservations[12].reserve(1, 0)
                    && reservations[12].reserve(1, 1)
                    && reservations[12].reserve(1, 3)
                    && reservations[12].reserve(2, 2),
                "carry fixture reservations must be accepted")) {
        return false;
    }

    const auto status = game::clearArmyCarryDirection(reservations, 12, 1);
    return expect(status == game::ArmyRouteOperationStatus::success,
                  "ArmyCarry cleanup must accept a valid base/direction")
        && expect(reservations[12].rawMasks()[1] == 0,
                  "ArmyCarry cleanup zeros the whole selected direction word")
        && expect(reservations[12].rawMasks()[2] == (std::uint32_t{1} << 2),
                  "other direction words on the same base remain unchanged");
}

bool testArrivalAndCarryRejectInvalidFields() {
    game::BaseDirectionReservationTable reservations{};
    game::ArmyRouteState army{};
    army.ownerStateIndex = 0;
    army.sourceBaseIndex = 1;
    army.direction = 4;

    const auto badArrival =
        game::releaseArmyRouteSegment(reservations, army);
    const auto badCarryBase =
        game::clearArmyCarryDirection(reservations, -1, 0);
    const auto badCarryDirection =
        game::clearArmyCarryDirection(reservations, 0, -1);

    return expect(badArrival == game::ArmyRouteOperationStatus::invalid_direction,
                  "ArmyArrival must reject invalid saved direction slots")
        && expect(badCarryBase ==
                      game::ArmyRouteOperationStatus::invalid_source_base
                  && badCarryDirection ==
                      game::ArmyRouteOperationStatus::invalid_direction,
                  "ArmyCarry clear must validate source base and direction");
}

} // namespace

int main() {
    const bool passed =
        testSetArmyMoveReservesAndStoresRouteFields()
        && testNoLinkDoesNotMutateArmyOrMasks()
        && testReservationValidatesIndicesAndLinkRange()
        && testArrivalClearsOnlyThisArmyOwnerBit()
        && testCarryCleanupClearsWholeDirectionWord()
        && testArrivalAndCarryRejectInvalidFields();

    if (!passed) return 1;
    std::cout << "[PASS] 6 ArmyRouteReservation test groups\n";
    return 0;
}
