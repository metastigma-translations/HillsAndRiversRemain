#include "../../core/engine/game_engine_runtime.hpp"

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

game::MapState makeMap(bool knownTeams = true, bool sameTeam = false) {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 1;
    map.bases[0].ownerStateIndex = 0;
    map.bases[1].baseTypeIndex = 1;
    map.bases[1].ownerStateIndex = 1;
    if (knownTeams) {
        map.rawControlFlagsByte11 = 0x04;
        map.rawPrefix[7] = 10;
        map.rawPrefix[8] = sameTeam ? 10 : 11;
        map.rawPrefix[9] = 12;
        map.rawPrefix[10] = 13;
    }
    return map;
}

game::NativeArmyDataSnapshot makeArmyTable() {
    game::NativeArmyDataSnapshot snapshot{};
    const auto empty = game::ArmyRouteState{}.rawWords();
    for (auto& row : snapshot) row = empty;
    snapshot[0] = game::ArmyRouteState::RawWords{{
        0, -1, 20, 0, 0, 1, 2, 10, 20, 4, -1, -1, 0, 1
    }};
    return snapshot;
}

bool installArmyTable(game::MapRouteRuntime& runtime,
                      const game::NativeArmyDataSnapshot& snapshot) {
    return runtime.restoreNativeArmyDataSnapshot(snapshot);
}

bool testOrdinaryMovementAdvancesExactlyOneNativeUnit() {
    game::MapRouteRuntime runtime(makeMap(), game::kNativeArmyDataRecordCount);
    if (!expect(installArmyTable(runtime, makeArmyTable()),
                "complete native army table installs")) return false;

    const auto result = game::runBattleFuncMovementPass(runtime, 1, false);
    const auto army = runtime.armyRecordRawWords(0);
    return expect(static_cast<bool>(result), "ordinary BattleFunc movement pass succeeds")
        && expect(army.has_value() && (*army)[7] == 11,
                  "an active army advances by exactly one native progress unit")
        && expect(result.advancedArmyCount == 1 && result.heldArmyCount == 0,
                  "the active row is counted as advanced")
        && expect(result.eventCheckCount == 1
                      && result.eventChecks[0].eventType == 3
                      && result.eventChecks[0].selector == 0
                      && result.eventChecks[0].argument3 == 0
                      && result.eventChecks[0].argument4 == 0,
                  "the per-army EventCheck(3,0,index,0) request is returned")
        && expect(result.arrivalCount == 0,
                  "an army below its route threshold does not request arrival");
}

bool testHoldStopsProgressButKeepsNativeEventPoll() {
    game::MapRouteRuntime runtime(makeMap(), game::kNativeArmyDataRecordCount);
    if (!expect(installArmyTable(runtime, makeArmyTable())
                    && runtime.stateDataRuntime().setProcessPassEffectCounter(0, 4, 3),
                "army and positive Hold timer are installed")) return false;

    const auto result = game::runBattleFuncMovementPass(runtime, 1, false);
    const auto army = runtime.armyRecordRawWords(0);
    return expect(static_cast<bool>(result), "held movement pass succeeds")
        && expect(army.has_value() && (*army)[7] == 10,
                  "positive STATE_DATA +0x3C[4] preserves progress")
        && expect(result.heldArmyCount == 1
                      && result.eventCheckCount == 1
                      && result.eventChecks[0].eventType == 3,
                  "Hold skips the progress write but still reaches the common EventCheck tail");
}

bool testNegativeNonzeroHoldTimerAlsoStopsProgress() {
    game::MapRouteRuntime runtime(makeMap(), game::kNativeArmyDataRecordCount);
    if (!expect(installArmyTable(runtime, makeArmyTable())
                    && runtime.stateDataRuntime().setProcessPassEffectCounter(0, 4, -1),
                "army and negative nonzero Hold timer are installed")) return false;

    const auto result = game::runBattleFuncMovementPass(runtime, 1, false);
    const auto army = runtime.armyRecordRawWords(0);
    return expect(static_cast<bool>(result) && army.has_value() && (*army)[7] == 10,
                  "native BattleFunc branches on Hold != 0, not Hold > 0")
        && expect(result.heldArmyCount == 1 && result.eventCheckCount == 1,
                  "negative nonzero Hold preserves the common EventCheck tail");
}

bool testHostileShieldClampsAtLastPreEntryProgress() {
    game::MapRouteRuntime runtime(makeMap(), game::kNativeArmyDataRecordCount);
    auto armies = makeArmyTable();
    armies[0][7] = 15; // limit - segmentSpan is 16.
    if (!expect(installArmyTable(runtime, armies)
                    && runtime.setBaseShieldDuration30(1, 5),
                "hostile target has a positive Shield duration")) return false;

    const auto heldAtGate = game::runBattleFuncMovementPass(runtime, 1, false);
    auto army = runtime.armyRecordRawWords(0);
    if (!expect(static_cast<bool>(heldAtGate) && army.has_value() && (*army)[7] == 15,
                "positive Shield clamps an enemy army at limit - segmentSpan - 1")) {
        return false;
    }

    if (!expect(runtime.setBaseShieldDuration30(1, 0),
                "target Shield duration expires")) return false;
    const auto crossedGate = game::runBattleFuncMovementPass(runtime, 1, false);
    army = runtime.armyRecordRawWords(0);
    return expect(static_cast<bool>(crossedGate) && army.has_value() && (*army)[7] == 16,
                  "the army resumes and crosses the entry boundary after Shield expires")
        && expect(crossedGate.armies[0].pathSegmentDestinationReached,
                  "crossing the entry boundary is surfaced to the path/presentation owner")
        && expect(army.has_value() && (*army)[13] == 3,
                  "the native chainIndex XOR 1 movement visual selector is applied");
}

bool testSegmentOriginUsesGeometrySelectionNotChainFlip() {
    game::MapRouteRuntime runtime(makeMap(), game::kNativeArmyDataRecordCount);
    auto armies = makeArmyTable();
    armies[0][7] = 3;  // +1 reaches +0x24 (segmentSpan).
    armies[0][9] = 4;
    armies[0][6] = 2;
    if (!expect(installArmyTable(runtime, armies),
                "army route starts immediately before the segment origin")) return false;

    const auto result = game::runBattleFuncMovementPass(runtime, 1, false);
    const auto army = runtime.armyRecordRawWords(0);
    return expect(static_cast<bool>(result) && army.has_value() && (*army)[7] == 4,
                  "native progress reaches the segment origin")
        && expect(result.armies[0].pathSegmentOriginReached
                      && result.armies[0].pathGeometrySelectionRequired,
                  "the segment origin requests native GetArmyPath geometry selection")
        && expect(army.has_value() && (*army)[13] == 1,
                  "origin geometry selection is not replaced by the chainIndex XOR flip");
}

bool testAlliedShieldDoesNotStopMovement() {
    game::MapRouteRuntime runtime(makeMap(true, true), game::kNativeArmyDataRecordCount);
    auto armies = makeArmyTable();
    armies[0][7] = 15;
    if (!expect(installArmyTable(runtime, armies)
                    && runtime.setBaseShieldDuration30(1, 5),
                "allied target has positive Shield duration")) return false;

    const auto result = game::runBattleFuncMovementPass(runtime, 1, false);
    const auto army = runtime.armyRecordRawWords(0);
    return expect(static_cast<bool>(result) && army.has_value() && (*army)[7] == 16,
                  "IsUnion prevents the hostile Shield pre-entry clamp")
        && expect(result.arrivalCount == 0,
                  "crossing the intermediate boundary does not yet arrive");
}

bool testNetworkClientDoesNotAdvanceOrArrive() {
    game::MapRouteRuntime runtime(makeMap(), game::kNativeArmyDataRecordCount);
    auto armies = makeArmyTable();
    armies[0][7] = 20;
    if (!expect(installArmyTable(runtime, armies),
                "network army table installs")) return false;

    const auto result = game::runBattleFuncMovementPass(
        runtime, game::kGameNetworkModeSelector, false);
    const auto army = runtime.armyRecordRawWords(0);
    return expect(static_cast<bool>(result) && army.has_value() && (*army)[7] == 20,
                  "network clients do not advance movement progress")
        && expect(result.networkPausedArmyCount == 1 && result.arrivalCount == 0
                      && !result.networkArrivalPacketRequested,
                  "network clients cannot locally settle or send army arrival");
}

bool testNetworkServerAdvancesAndRequestsArrivalPacket() {
    game::MapRouteRuntime runtime(makeMap(), game::kNativeArmyDataRecordCount);
    auto armies = makeArmyTable();
    armies[0][7] = 20;
    if (!expect(installArmyTable(runtime, armies),
                "network server army table installs")) return false;

    const auto result = game::runBattleFuncMovementPass(
        runtime, game::kGameNetworkModeSelector, true);
    const auto army = runtime.armyRecordRawWords(0);
    return expect(static_cast<bool>(result) && army.has_value() && (*army)[7] == 21,
                  "network server uses the ordinary one-unit progress step")
        && expect(result.arrivalCount == 1 && result.arrivals[0].armySlot == 0
                      && result.arrivals[0].targetBaseIndex == 1,
                  "crossing progressLimit emits one ArmyArrival request")
        && expect(result.eventCheckCount == 2
                      && result.eventChecks[1].eventType == 2
                      && result.eventChecks[1].selector == 2
                      && result.eventChecks[1].argument3 == 1
                      && result.eventChecks[1].argument4 == 0,
                  "arrival EventCheck(2,2,targetBase,0) precedes ArmyArrival")
        && expect(result.networkArrivalPacketRequested,
                  "network server requests one sendArmyArrival packet for collected arrivals");
}

bool testNeutralShieldAlsoBlocksHostilePreEntry() {
    game::MapState map = makeMap(false);
    map.bases[1].ownerStateIndex = -1;
    game::MapRouteRuntime runtime(map, game::kNativeArmyDataRecordCount);
    auto armies = makeArmyTable();
    armies[0][7] = 15;
    if (!expect(installArmyTable(runtime, armies)
                    && runtime.setBaseShieldDuration30(1, 5),
                "neutral target has positive Shield duration")) return false;

    const auto result = game::runBattleFuncMovementPass(runtime, 1, false);
    const auto army = runtime.armyRecordRawWords(0);
    return expect(static_cast<bool>(result) && army.has_value() && (*army)[7] == 15,
                  "a neutral target is not treated as an allied state when Shield is active");
}

bool testUnknownUnionInputsRejectTheWholePassBeforeMutation() {
    game::MapState map = makeMap(false);
    game::MapRouteRuntime runtime(map, game::kNativeArmyDataRecordCount);
    auto armies = makeArmyTable();
    armies[0][7] = 5;
    armies[1] = game::ArmyRouteState::RawWords{{
        1, -1, 15, 1, 0, 0, 1, 5, 20, 4, -1, -1, 0, 1
    }};
    if (!expect(installArmyTable(runtime, armies)
                    && runtime.setBaseShieldDuration30(0, 3),
                "two active armies and a hostile Shield target are installed")) return false;

    const auto result = game::runBattleFuncMovementPass(runtime, 1, false);
    const auto first = runtime.armyRecordRawWords(0);
    const auto second = runtime.armyRecordRawWords(1);
    return expect(result.status == game::BattleFuncMovementPassStatus::unknown_team_index,
                  "unknown IsUnion input is reported instead of guessed")
        && expect(first.has_value() && (*first)[7] == 5
                      && second.has_value() && (*second)[7] == 5,
                  "preflight failure leaves every army progress word unchanged");
}


bool testGameEngineOwnsMovementPassAndUsesItsModeSelector() {
    engine::GameEngineRuntime runtime(
        makeMap(), game::kNativeArmyDataRecordCount);
    runtime.state().dialogExceptionValue = 1;
    if (!expect(installArmyTable(runtime.mapRuntime(), makeArmyTable()),
                "GameEngineRuntime imports the native army table")) return false;

    const auto result = runtime.runBattleFuncMovementPass(false);
    const auto army = runtime.mapRuntime().armyRecordRawWords(0);
    return expect(static_cast<bool>(result) && army.has_value() && (*army)[7] == 11,
                  "GameEngineRuntime advances its owned army table by one native unit");
}

bool testGameEngineModeFivePausesClientMovement() {
    engine::GameEngineRuntime runtime(
        makeMap(), game::kNativeArmyDataRecordCount);
    runtime.state().dialogExceptionValue = game::kGameNetworkModeSelector;
    if (!expect(installArmyTable(runtime.mapRuntime(), makeArmyTable()),
                "network GameEngineRuntime imports the native army table")) return false;

    const auto result = runtime.runBattleFuncMovementPass(false);
    const auto army = runtime.mapRuntime().armyRecordRawWords(0);
    return expect(static_cast<bool>(result) && army.has_value() && (*army)[7] == 10,
                  "GameEngineRuntime's mode-five network client does not advance army progress")
        && expect(result.networkPausedArmyCount == 1,
                  "engine facade uses its own native mode field for the server gate");
}

bool testInactiveAndUnownedArmyRowsAreSkipped() {
    game::MapRouteRuntime runtime(makeMap(), game::kNativeArmyDataRecordCount);
    auto armies = makeArmyTable();
    armies[0][0] = -1;
    armies[0][7] = 50;
    armies[1] = game::ArmyRouteState::RawWords{{
        0, -1, 10, 0, 0, 1, 0, -1, 20, 4, -1, -1, 0, 1
    }};
    if (!expect(installArmyTable(runtime, armies),
                "inactive rows install")) return false;

    const auto result = game::runBattleFuncMovementPass(runtime, 1, false);
    const auto first = runtime.armyRecordRawWords(0);
    const auto second = runtime.armyRecordRawWords(1);
    return expect(static_cast<bool>(result) && result.activeArmyCount == 0,
                  "free and negative-progress rows do not enter BattleFunc movement")
        && expect(first.has_value() && (*first)[7] == 50
                      && second.has_value() && (*second)[7] == -1,
                  "inactive raw records are preserved verbatim");
}

} // namespace

int main() {
    const bool passed =
        testOrdinaryMovementAdvancesExactlyOneNativeUnit()
        && testHoldStopsProgressButKeepsNativeEventPoll()
        && testNegativeNonzeroHoldTimerAlsoStopsProgress()
        && testHostileShieldClampsAtLastPreEntryProgress()
        && testSegmentOriginUsesGeometrySelectionNotChainFlip()
        && testAlliedShieldDoesNotStopMovement()
        && testNetworkClientDoesNotAdvanceOrArrive()
        && testNetworkServerAdvancesAndRequestsArrivalPacket()
        && testNeutralShieldAlsoBlocksHostilePreEntry()
        && testUnknownUnionInputsRejectTheWholePassBeforeMutation()
        && testGameEngineOwnsMovementPassAndUsesItsModeSelector()
        && testGameEngineModeFivePausesClientMovement()
        && testInactiveAndUnownedArmyRowsAreSkipped();
    if (passed) {
        std::cout << "All BattleFunc movement-pass tests passed\n";
    }
    return passed ? 0 : 1;
}
