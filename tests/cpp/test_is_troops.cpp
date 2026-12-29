#include "../../core/game/map_route_runtime.hpp"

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

game::MapState makeMap(std::int32_t sourceOwner = 0) {
    game::MapState map{};
    map.bases[5].baseTypeIndex = 1;
    map.bases[5].ownerStateIndex = static_cast<std::int8_t>(sourceOwner);
    map.bases[5].neighborBaseIndices[2] = 6;
    map.bases[5].passabilityRules[2] = 0;
    map.bases[6].baseTypeIndex = 1;
    map.bases[6].ownerStateIndex = 1;
    return map;
}

bool initializeGarrisonAndCounters(game::MapRouteRuntime& runtime,
                                   std::int32_t soldiers = 8) {
    return runtime.setBaseSoldierSlot(5, 0, soldiers)
        && runtime.stateDataRuntime().setProcessPassEffectCounter(0, 3, 0)
        && runtime.stateDataRuntime().setProcessPassEffectCounter(0, 4, 0)
        && runtime.stateDataRuntime().setProcessPassEffectCounter(1, 3, 0)
        && runtime.stateDataRuntime().setProcessPassEffectCounter(1, 4, 0);
}

bool testSelectedDirectionRequiresPassableUnreservedLink() {
    game::MapRouteRuntime runtime(makeMap(), game::kNativeArmyDataRecordCount);
    if (!expect(initializeGarrisonAndCounters(runtime),
                "source garrison and effect counters initialize")) return false;

    const auto result = runtime.checkIsTroops(5, 0, 0, 2, 0);
    return expect(static_cast<bool>(result)
                      && result.allowedDirection == 2,
                  "native IsTroops accepts a passable unreserved selected direction");
}

bool testDirectionMinusOneScansSlotsInNativeOrder() {
    auto map = makeMap();
    map.bases[5].neighborBaseIndices[0] = 7;
    map.bases[5].passabilityRules[0] = 3;
    map.bases[5].neighborBaseIndices[1] = 8;
    map.bases[5].passabilityRules[1] = 1;
    map.bases[5].neighborBaseIndices[3] = 9;
    map.bases[5].passabilityRules[3] = 0;
    for (const std::size_t index : {7u, 8u, 9u}) {
        map.bases[index].baseTypeIndex = 1;
        map.bases[index].ownerStateIndex = 0;
    }

    game::MapRouteRuntime runtime(map, game::kNativeArmyDataRecordCount);
    if (!expect(initializeGarrisonAndCounters(runtime),
                "all-state counters initialize")) return false;
    if (!expect(runtime.stateDataRuntime().setProcessPassEffectCounter(0, 3, 1),
                "rule-one passability counter becomes positive")) return false;

    const auto result = runtime.checkIsTroops(5, 0, 0, -1, 0);
    return expect(static_cast<bool>(result) && result.allowedDirection == 1,
                  "direction -1 scans all four links and returns first passable free slot");
}

bool testDirectionReservationBitRejectsOnlyThatStateDirection() {
    game::MapRouteRuntime runtime(makeMap(), game::kNativeArmyDataRecordCount);
    if (!expect(initializeGarrisonAndCounters(runtime),
                "source garrison and counters initialize")) return false;
    if (!expect(runtime.configureArmySlot(0, 0, 5),
                "reservation owner army configures")) return false;

    const auto route = runtime.issueRouteSegment(0, 2);
    if (!expect(route.has_value() && static_cast<bool>(*route),
                "direction two is reserved by state zero")) return false;

    const auto sameState = runtime.checkIsTroops(5, 0, 0, 2, 0);
    const auto otherState = runtime.checkIsTroops(5, 1, 0, 2, 0);
    return expect(sameState.status ==
                      game::IsTroopsStatus::no_passable_unreserved_direction,
                  "an existing reservation bit blocks the same state and direction")
        && expect(static_cast<bool>(otherState),
                  "the reservation bit for state zero does not block state one");
}

bool testHoldUsesPositiveOnlyAndBlocksSelectedState() {
    game::MapRouteRuntime runtime(makeMap(), game::kNativeArmyDataRecordCount);
    if (!expect(initializeGarrisonAndCounters(runtime),
                "source garrison and counters initialize")) return false;

    if (!expect(runtime.stateDataRuntime().setProcessPassEffectCounter(0, 4, 1),
                "positive Hold counter is installed")) return false;
    const auto held = runtime.checkIsTroops(5, 0, 0, 2, 0);
    if (!expect(held.status == game::IsTroopsStatus::hold_active,
                "positive STATE_DATA +0x3C[4] rejects IsTroops")) return false;

    if (!expect(runtime.stateDataRuntime().setProcessPassEffectCounter(0, 4, -1),
                "negative nonzero Hold counter is installed")) return false;
    const auto negative = runtime.checkIsTroops(5, 0, 0, 2, 0);
    return expect(static_cast<bool>(negative),
                  "native IsTroops uses Hold > 0, not Hold != 0");
}

bool testMinimumSoldiersAppliesOnlyToGameActiveOwner() {
    game::MapRouteRuntime owned(makeMap(0), game::kNativeArmyDataRecordCount);
    if (!expect(initializeGarrisonAndCounters(owned, 0),
                "owned source has zero soldiers")) return false;
    const auto insufficient = owned.checkIsTroops(5, 0, 0, 2, 1);
    if (!expect(insufficient.status ==
                    game::IsTroopsStatus::insufficient_source_garrison,
                "active player's own base must meet the requested minimum")) {
        return false;
    }

    game::MapRouteRuntime foreign(makeMap(1), game::kNativeArmyDataRecordCount);
    if (!expect(initializeGarrisonAndCounters(foreign, 0),
                "foreign-owned source has zero soldiers for active state")) return false;
    const auto foreignOwner = foreign.checkIsTroops(5, 0, 0, 2, 1);
    return expect(static_cast<bool>(foreignOwner),
                  "native IsTroops forces the minimum to zero when source owner differs from Game +0xA7E8");
}

bool testRuleOneUsesStatePassabilityCounterWithoutNeighborGate() {
    auto map = makeMap();
    map.bases[5].neighborBaseIndices[1] = -1;
    map.bases[5].passabilityRules[1] = 1;
    game::MapRouteRuntime runtime(map, game::kNativeArmyDataRecordCount);
    if (!expect(initializeGarrisonAndCounters(runtime),
                "source garrison and counters initialize")) return false;

    const auto closed = runtime.checkIsTroops(5, 0, 0, 1, 0);
    if (!expect(closed.status ==
                    game::IsTroopsStatus::no_passable_unreserved_direction,
                "rule one rejects while STATE_DATA slot three is zero")) {
        return false;
    }
    if (!expect(runtime.stateDataRuntime().setProcessPassEffectCounter(0, 3, 1),
                "rule-one passability counter becomes positive")) return false;
    const auto open = runtime.checkIsTroops(5, 0, 0, 1, 0);
    return expect(static_cast<bool>(open) && open.allowedDirection == 1,
                  "native IsPassable rule one depends on counter three, not a neighbor link");
}

bool testActiveStateMustBeKnownAndDirectionMustBeNativeSlot() {
    game::MapRouteRuntime runtime(makeMap(), game::kNativeArmyDataRecordCount);
    if (!expect(initializeGarrisonAndCounters(runtime),
                "source garrison and counters initialize")) return false;

    const auto badState = runtime.checkIsTroops(5, -1, 0, 2, 0);
    const auto badActive = runtime.checkIsTroops(5, 0, 4, 2, 0);
    const auto badDirection = runtime.checkIsTroops(5, 0, 0, 4, 0);
    return expect(badState.status == game::IsTroopsStatus::invalid_state_index,
                  "invalid STATE_DATA index is rejected")
        && expect(badActive.status == game::IsTroopsStatus::invalid_active_state,
                  "unknown/out-of-range Game +0xA7E8 state is rejected")
        && expect(badDirection.status == game::IsTroopsStatus::invalid_direction,
                  "direction outside native slots zero through three is rejected");
}

bool testAllFourNativeDirectionSlotsAreIndividuallyAddressable() {
    auto map = makeMap();
    for (std::size_t direction = 0; direction < 4; ++direction) {
        map.bases[5].neighborBaseIndices[direction] =
            static_cast<std::int8_t>(6 + direction);
        map.bases[5].passabilityRules[direction] = 0;
        map.bases[6 + direction].baseTypeIndex = 1;
        map.bases[6 + direction].ownerStateIndex = 1;
    }
    game::MapRouteRuntime runtime(map, game::kNativeArmyDataRecordCount);
    if (!expect(initializeGarrisonAndCounters(runtime),
                "source garrison and counters initialize")) return false;

    for (std::int32_t direction = 0; direction < 4; ++direction) {
        const auto result = runtime.checkIsTroops(5, 0, 0, direction, 0);
        if (!expect(static_cast<bool>(result)
                        && result.allowedDirection == direction,
                    "each numeric route slot is accepted independently")) {
            return false;
        }
    }
    return true;
}

} // namespace

int main() {
    const bool passed =
        testSelectedDirectionRequiresPassableUnreservedLink()
        && testDirectionMinusOneScansSlotsInNativeOrder()
        && testDirectionReservationBitRejectsOnlyThatStateDirection()
        && testHoldUsesPositiveOnlyAndBlocksSelectedState()
        && testMinimumSoldiersAppliesOnlyToGameActiveOwner()
        && testRuleOneUsesStatePassabilityCounterWithoutNeighborGate()
        && testActiveStateMustBeKnownAndDirectionMustBeNativeSlot()
        && testAllFourNativeDirectionSlotsAreIndividuallyAddressable();
    if (passed) {
        std::cout << "All IsTroops runtime tests passed\n";
    }
    return passed ? 0 : 1;
}
