#include "../../core/game/map_route_runtime.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <string>
#include <utility>

using namespace hills_and_rivers;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

bool testArchitectureSpecificGetUpParamTablesFeedTheSameNativeFormula() {
    battle::BaseTypeOwnerRecords bases{};
    for (auto& base : bases) base = {-1,-1};
    bases[0] = {0,0};
    bases[1] = {0,0};
    bases[2] = {2,0};
    bases[3] = {6,0};
    bases[4] = {6,0};
    bases[5] = {0,1}; // Must not contribute to state 0.

    const auto armv6 = game::calculateTurnEndReinforcementAmount(
        battle::NativeBattleSlice::armv6, 0, bases, 2);
    const auto armv7 = game::calculateTurnEndReinforcementAmount(
        battle::NativeBattleSlice::armv7, 0, bases, 2);

    return expect(static_cast<bool>(armv6)
                      && armv6.getUpParam0 == 250
                      && armv6.baseAmount == 5
                      && armv6.goldMineCount == 2
                      && armv6.reinforcementAmount == 10,
                  "ARMv6 selector-0 table yields 250, then 5 base and 10 reinforcements")
        && expect(static_cast<bool>(armv7)
                      && armv7.getUpParam0 == 250
                      && armv7.baseAmount == 5
                      && armv7.goldMineCount == 2
                      && armv7.reinforcementAmount == 10,
                  "ARMv7 resolves the same selector-0 bytes: 250, then 5 base and 10 reinforcements");
}

bool testGoldMineCountAppliesExactFiftyPercentIntegerMultiplier() {
    battle::BaseTypeOwnerRecords bases{};
    for (auto& base : bases) base = {-1,-1};
    bases[0] = {0,0};
    bases[1] = {0,0};
    bases[2] = {2,0};

    const auto noMines = game::calculateTurnEndReinforcementAmount(
        battle::NativeBattleSlice::armv6, 0, bases, 0);
    const auto oneMine = game::calculateTurnEndReinforcementAmount(
        battle::NativeBattleSlice::armv6, 0, bases, 1);
    const auto twoMines = game::calculateTurnEndReinforcementAmount(
        battle::NativeBattleSlice::armv6, 0, bases, 2);
    const auto threeMines = game::calculateTurnEndReinforcementAmount(
        battle::NativeBattleSlice::armv6, 0, bases, 3);

    return expect(noMines.reinforcementAmount == 4
                      && oneMine.reinforcementAmount == 6
                      && twoMines.reinforcementAmount == 8
                      && threeMines.reinforcementAmount == 10,
                  "0/1/2/3 Gold Mines produce exact 1.0x/1.5x/2.0x/2.5x integer amounts");
}

bool testRuntimeAdapterReadsCurrentOwnersAndTypeSixCounter() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 0;
    map.bases[0].ownerStateIndex = 0;
    map.bases[1].baseTypeIndex = 0;
    map.bases[1].ownerStateIndex = 0;
    map.bases[2].baseTypeIndex = 2;
    map.bases[2].ownerStateIndex = 0;
    map.bases[3].baseTypeIndex = 6;
    map.bases[3].ownerStateIndex = 0;
    map.bases[4].baseTypeIndex = 6;
    map.bases[4].ownerStateIndex = 0;
    map.bases[5].baseTypeIndex = 0;
    map.bases[5].ownerStateIndex = 1;

    game::MapRouteRuntime runtime(std::move(map), 0);
    const auto before = runtime.calculateTurnEndReinforcement(
        0, battle::NativeBattleSlice::armv6);
    if (!expect(static_cast<bool>(before)
                    && before.getUpParam0 == 250
                    && before.goldMineCount == 2
                    && before.reinforcementAmount == 10,
                "MapRouteRuntime composes current BASE_DATA ownership with STATE_DATA type-6 count")) {
        return false;
    }

    if (!expect(runtime.setBaseUserOwnerTransition(4,1) ==
                    game::BaseOwnershipTransitionStatus::success,
                "one Gold Mine transfers to state 1")) {
        return false;
    }
    const auto afterOldOwner = runtime.calculateTurnEndReinforcement(
        0, battle::NativeBattleSlice::armv6);
    const auto afterNewOwner = runtime.calculateTurnEndReinforcement(
        1, battle::NativeBattleSlice::armv6);
    return expect(static_cast<bool>(afterOldOwner)
                      && afterOldOwner.getUpParam0 == 200
                      && afterOldOwner.goldMineCount == 1
                      && afterOldOwner.reinforcementAmount == 7,
                  "previous owner aggregation and Gold Mine counter update together")
        && expect(static_cast<bool>(afterNewOwner)
                      && afterNewOwner.getUpParam0 == 100
                      && afterNewOwner.goldMineCount == 1
                      && afterNewOwner.reinforcementAmount == 6,
                  "new owner aggregation includes the transferred Gold Mine");
}

bool testInvalidInputsAndOutOfWindowBaseTypeAreRejected() {
    battle::BaseTypeOwnerRecords bases{};
    for (auto& base : bases) base = {-1,-1};
    bases[0] = {8,0};
    const auto invalidType = game::calculateTurnEndReinforcementAmount(
        battle::NativeBattleSlice::armv6, 0, bases, 0);
    const auto invalidState = game::calculateTurnEndReinforcementAmount(
        battle::NativeBattleSlice::armv6, 4, bases, 0);

    game::MapState map{};
    game::MapRouteRuntime runtime(std::move(map), 0);
    const auto badState = runtime.calculateTurnEndReinforcement(
        -1, battle::NativeBattleSlice::armv7);
    return expect(invalidType.status ==
                      game::TurnEndReinforcementStatus::invalid_state_or_slice_or_get_up_data,
                  "scripted base type outside the recovered GetUpParam table is rejected safely")
        && expect(invalidState.status ==
                      game::TurnEndReinforcementStatus::invalid_state_or_slice_or_get_up_data,
                  "GetUpParam rejects state indices outside 0..3")
        && expect(badState.status ==
                      game::TurnEndReinforcementStatus::invalid_state_or_slice_or_get_up_data,
                  "MapRouteRuntime rejects invalid state indices");
}

} // namespace

int main() {
    const bool passed =
        testArchitectureSpecificGetUpParamTablesFeedTheSameNativeFormula()
        && testGoldMineCountAppliesExactFiftyPercentIntegerMultiplier()
        && testRuntimeAdapterReadsCurrentOwnersAndTypeSixCounter()
        && testInvalidInputsAndOutOfWindowBaseTypeAreRejected();
    if (!passed) return 1;
    std::cout << "[PASS] 4 TurnEndReinforcementCalculation test groups\n";
}
