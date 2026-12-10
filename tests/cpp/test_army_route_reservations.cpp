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

bool testNativeArmyDataConstructorWords() {
    const game::ArmyRouteState army{};
    const game::ArmyRouteState::RawWords expected{{
        -1, -1, 0, -1, -1, -1, -1, -1, 0, 1, -1, -1, 0, 1
    }};
    return expect(army.rawWords() == expected,
                  "default ArmyRouteState matches all fourteen native constructor words");
}

bool testRawRestoreAndArmyInitPartialReset() {
    game::ArmyRouteState army{};
    const game::ArmyRouteState::RawWords imported{{
        2, 3, 44, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 2
    }};
    army.restoreRawWords(imported);
    if (!expect(army.rawWords() == imported,
                "all fourteen signed words round-trip without layout assumptions")) return false;
    army.applyArmyInitPartialReset();
    const game::ArmyRouteState::RawWords afterInit{{
        -1, -1, 0, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 2
    }};
    return expect(army.rawWords() == afterInit,
                  "ArmyInit changes only +0x00, +0x04 and +0x08");
}

bool testArmyEventAndMovementVisualAccessors() {
    game::ArmyRouteState army{};
    army.setArmyEvent(37);
    if (!expect(army.getArmyEvent() == 37,
                "setArmyEvent/getArmyEvent project +0x28")) return false;
    if (!expect(army.setMovementVisualState(3)
                    && army.movementVisualState == 3,
                "movement visual selector accepts native values 0..3")) return false;
    return expect(!army.setMovementVisualState(4)
                      && !army.setMovementVisualState(-1)
                      && army.movementVisualState == 3,
                  "invalid movement selector values are rejected atomically");
}

bool testSetArmyMoveResetsDocumentedAuxiliaryWords() {
    game::MapState map{};
    map.bases[7].neighborBaseIndices = {{-1, 21, 22, 23}};
    game::BaseDirectionReservationTable reservations{};
    game::ArmyRouteState army{};
    army.ownerStateIndex = 2;
    army.sourceOwnerAffiliation = 3;
    army.soldierCount = 55;
    army.sourceBaseIndex = 7;
    army.setChainIndex(6);
    army.setArmyEvent(19);
    army.rawWord2C = 28;
    army.rawWord30 = 30;
    army.movementProgress.restoreRawValues(88, 940, 120);
    army.movementVisualState = 1;

    const auto result =
        game::reserveArmyRouteSegment(map, reservations, army, 2);
    return expect(static_cast<bool>(result),
                  "valid SetArmyMove reserve path must succeed")
        && expect(result.nextBaseIndex == 22
                      && army.direction == 2 && army.nextBaseIndex == 22,
                  "route direction and linked next base are stored")
        && expect(army.movementProgress.rawValue() == 0
                      && army.movementProgress.active(),
                  "SetArmyMove route setup resets progress to zero")
        && expect(army.movementProgress.progressLimit() == 940
                      && army.movementProgress.segmentSpan() == 120,
                  "portable route setup leaves geometry thresholds caller-supplied")
        && expect(army.getArmyEvent() == -1
                      && army.rawWord2C == -1 && army.rawWord30 == 0,
                  "SetArmyMove applies documented +0x28/+0x2C/+0x30 resets")
        && expect(army.movementVisualState == 2,
                  "SetArmyMove initially passes owner to SetArmyAnim")
        && expect(army.chainIndex == 6
                      && army.sourceOwnerAffiliation == 3
                      && army.soldierCount == 55,
                  "route setup preserves caller-supplied chain and send fields")
        && expect(reservations[7].isReserved(2, 2) ==
                      std::optional<bool>{true},
                  "owner bit is set on the source-base direction word")
        && expect(reservations[7].isReserved(1, 2) ==
                      std::optional<bool>{false},
                  "other direction slots remain independent");
}

bool testSetArmyMoveWithoutReservationAppliesCommonSetupOnly() {
    game::MapState map{};
    map.bases[7].neighborBaseIndices[1] = 22;
    game::BaseDirectionReservationTable reservations{};
    game::ArmyRouteState army{};
    army.ownerStateIndex = 2;
    army.sourceOwnerAffiliation = 3;
    army.soldierCount = 55;
    army.sourceBaseIndex = 7;
    army.setChainIndex(6);
    army.setArmyEvent(19);
    army.rawWord2C = 28;
    army.rawWord30 = 30;
    army.movementProgress.restoreRawValues(88, 940, 120);
    army.movementVisualState = 1;
    if (!expect(reservations[7].reserve(0, 0),
                "unreserved route fixture unrelated reservation must be accepted")) return false;
    const auto masksBefore = reservations[7].rawMasks();

    const auto result =
        game::startArmyRouteSegmentWithoutReservation(map, army, 1);
    return expect(static_cast<bool>(result) && result.nextBaseIndex == 22,
                  "reserve=false setup resolves the same native neighbor link")
        && expect(army.direction == 1 && army.nextBaseIndex == 22,
                  "reserve=false setup writes direction and target")
        && expect(army.movementProgress.rawValue() == 0
                      && army.movementProgress.progressLimit() == 940
                      && army.movementProgress.segmentSpan() == 120,
                  "reserve=false setup resets only progress and preserves supplied thresholds")
        && expect(army.getArmyEvent() == -1
                      && army.rawWord2C == -1 && army.rawWord30 == 0
                      && army.movementVisualState == 2,
                  "reserve=false setup performs the shared auxiliary field and visual writes")
        && expect(army.chainIndex == 6
                      && army.sourceOwnerAffiliation == 3
                      && army.soldierCount == 55,
                  "reserve=false setup preserves caller-owned chain and dispatch fields")
        && expect(reservations[7].rawMasks() == masksBefore
                      && reservations[7].isReserved(0, 0) ==
                         std::optional<bool>{true}
                      && reservations[7].isReserved(1, 2) ==
                         std::optional<bool>{false},
                  "reserve=false setup does not mutate any reservation mask");
}

bool testUnreservedRouteSetupRejectsMissingLinkAtomically() {
    game::MapState map{};
    game::BaseDirectionReservationTable reservations{};
    game::ArmyRouteState army{};
    army.ownerStateIndex = 1;
    army.sourceBaseIndex = 4;
    army.direction = 77;
    army.nextBaseIndex = 88;
    army.setArmyEvent(12);
    army.movementProgress.restoreRawValues(30, 500, 60);
    const auto before = army.rawWords();
    const auto result =
        game::startArmyRouteSegmentWithoutReservation(map, army, 0);
    return expect(result.status == game::ArmyRouteOperationStatus::no_neighbor_link,
                  "unreserved route setup still rejects an absent native link")
        && expect(army.rawWords() == before,
                  "failed unreserved setup leaves all fourteen words untouched")
        && expect(reservations[4].rawMasks() ==
                      game::DirectionReservationMasks::Storage{{0, 0, 0, 0}},
                  "failed unreserved setup does not mutate reservation masks");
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

bool testRelayReleasesThenPromotesSource() {
    game::BaseDirectionReservationTable reservations{};
    game::ArmyRouteState army{};
    army.ownerStateIndex = 1;
    army.sourceBaseIndex = 9;
    army.direction = 3;
    army.nextBaseIndex = 44;
    if (!expect(reservations[9].reserve(3, 0)
                    && reservations[9].reserve(3, 1)
                    && reservations[9].reserve(3, 3),
                "relay fixture reservations must be accepted")) return false;

    const auto status = game::relayArmyRouteSegment(reservations, army);
    return expect(status == game::ArmyRouteOperationStatus::success,
                  "explicit relay must release the completed segment")
        && expect(army.sourceBaseIndex == 44,
                  "relay promotes the reached target to the next source base")
        && expect(army.direction == 3 && army.nextBaseIndex == 44,
                  "relay does not invent the next direction or target")
        && expect(reservations[9].rawMasks()[3] ==
                      ((std::uint32_t{1} << 0) | (std::uint32_t{1} << 3)),
                  "relay clears only this army's bit on the old source");
}

bool testRelayRejectsInvalidTargetOrRouteFieldsAtomically() {
    game::BaseDirectionReservationTable reservations{};
    game::ArmyRouteState invalidTarget{};
    invalidTarget.ownerStateIndex = 1;
    invalidTarget.sourceBaseIndex = 9;
    invalidTarget.direction = 2;
    invalidTarget.nextBaseIndex = 100;
    if (!expect(reservations[9].reserve(2, 1),
                "invalid-target fixture reservation must be accepted")) return false;

    const auto badTarget =
        game::relayArmyRouteSegment(reservations, invalidTarget);
    if (!expect(badTarget == game::ArmyRouteOperationStatus::invalid_neighbor_index
                    && invalidTarget.sourceBaseIndex == 9
                    && reservations[9].isReserved(2, 1) == std::optional<bool>{true},
                "invalid relay target must leave source and reservation untouched")) {
        return false;
    }

    game::ArmyRouteState invalidRoute{};
    invalidRoute.ownerStateIndex = 0;
    invalidRoute.sourceBaseIndex = 7;
    invalidRoute.direction = 4;
    invalidRoute.nextBaseIndex = 18;
    const auto badRoute =
        game::relayArmyRouteSegment(reservations, invalidRoute);
    return expect(badRoute == game::ArmyRouteOperationStatus::invalid_direction
                      && invalidRoute.sourceBaseIndex == 7,
                  "invalid route fields must not advance the source");
}

bool testRelayReleaseIsIdempotentForClearOwnerBit() {
    game::BaseDirectionReservationTable reservations{};
    game::ArmyRouteState army{};
    army.ownerStateIndex = 0;
    army.sourceBaseIndex = 7;
    army.direction = 1;
    army.nextBaseIndex = 18;

    const auto status = game::relayArmyRouteSegment(reservations, army);
    return expect(status == game::ArmyRouteOperationStatus::success,
                  "valid owner/direction release succeeds even when its bit is already clear")
        && expect(army.sourceBaseIndex == 18,
                  "the idempotent release permits the explicit relay source promotion")
        && expect(reservations[7].rawMasks()[1] == 0,
                  "an already-clear reservation word remains clear");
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
        testNativeArmyDataConstructorWords()
        && testRawRestoreAndArmyInitPartialReset()
        && testArmyEventAndMovementVisualAccessors()
        && testSetArmyMoveResetsDocumentedAuxiliaryWords()
        && testSetArmyMoveWithoutReservationAppliesCommonSetupOnly()
        && testUnreservedRouteSetupRejectsMissingLinkAtomically()
        && testNoLinkDoesNotMutateArmyOrMasks()
        && testReservationValidatesIndicesAndLinkRange()
        && testArrivalClearsOnlyThisArmyOwnerBit()
        && testRelayReleasesThenPromotesSource()
        && testRelayRejectsInvalidTargetOrRouteFieldsAtomically()
        && testRelayReleaseIsIdempotentForClearOwnerBit()
        && testCarryCleanupClearsWholeDirectionWord()
        && testArrivalAndCarryRejectInvalidFields();

    if (!passed) return 1;
    std::cout << "[PASS] 14 ArmyRouteReservation test groups\n";
    return 0;
}
