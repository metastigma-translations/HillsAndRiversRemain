#include "../../core/engine/game_engine_runtime.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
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

class UnknownScriptEventPredicateHost final
    : public script::ScriptEventPredicateHost {
public:
    [[nodiscard]] std::optional<bool> isEventAppearing(
        std::size_t,
        const script::ScriptEventDescriptorState&) const override {
        return true;
    }

    [[nodiscard]] std::optional<bool> checkOtherEventPredicate(
        std::size_t,
        const script::ScriptEventDescriptorState&,
        const script::ScriptEventCheckRequest&) const override {
        return std::nullopt;
    }
};

game::MapState makeMap(bool sourceIsSallyOwned = true) {
    game::MapState map{};
    map.rawControlFlagsByte11 = 0x04;
    map.rawPrefix[7] = 10;
    map.rawPrefix[8] = 11;
    map.rawPrefix[9] = 12;
    map.rawPrefix[10] = 13;
    map.stateDataSeeds[0].initialHeadBaseIndex = 5;

    map.bases[5].baseTypeIndex = 1;
    map.bases[5].ownerStateIndex = sourceIsSallyOwned ? 0 : 1;
    map.bases[5].neighborBaseIndices[2] = 6;
    map.bases[5].passabilityRules[2] = 0;

    map.bases[6].baseTypeIndex = 1;
    map.bases[6].ownerStateIndex = 1;
    return map;
}

game::NativeArmyDataSnapshot makeFreshArmyTable() {
    game::NativeArmyDataSnapshot snapshot{};
    const auto freshRow = game::ArmyRouteState{}.rawWords();
    for (auto& row : snapshot) row = freshRow;
    return snapshot;
}

bool initializeManualSendRuntime(engine::GameEngineRuntime& runtime,
                                 std::int32_t dispatchPool = 10,
                                 bool installScriptSnapshot = true) {
    runtime.state().activeStateIndexA7E8 = 0;
    runtime.state().dialogExceptionValue = 1;
    if (!runtime.mapRuntime().restoreNativeArmyDataSnapshot(makeFreshArmyTable())) {
        return false;
    }
    if (!runtime.mapRuntime().setBaseSoldierSlot(5, 0, dispatchPool) ||
        !runtime.mapRuntime().setBaseDispatchPool(5, 0, dispatchPool)) {
        return false;
    }
    if (!runtime.mapRuntime().stateDataRuntime()
             .setProcessPassEffectCounter(0, 0, 0) ||
        !runtime.mapRuntime().stateDataRuntime()
             .setProcessPassEffectCounter(0, 3, 0) ||
        !runtime.mapRuntime().stateDataRuntime()
             .setProcessPassEffectCounter(0, 4, 0)) {
        return false;
    }
    if (installScriptSnapshot) {
        runtime.restoreNativeScriptEventSnapshot(
            script::ScriptEventRuntimeSnapshot{});
    }
    return true;
}

bool testManualSallySendCompletesNativeSetArmyMoveOrder() {
    engine::GameEngineRuntime runtime(makeMap(), game::kNativeArmyDataRecordCount);
    if (!expect(initializeManualSendRuntime(runtime),
                "fresh Free Map army table, garrison, timers and script snapshot install")) {
        return false;
    }
    UnknownScriptEventPredicateHost eventHost;

    const auto begun = runtime.beginManualArmySend(5);
    if (!expect(static_cast<bool>(begun) && begun.armySlot == 0,
                "singleTapEnd allocates the first free native ARMY_DATA row")) {
        return false;
    }

    const auto provisionalBefore =
        runtime.mapRuntime().armyRecordRawWords(0);
    if (!expect(provisionalBefore.has_value()
                    && (*provisionalBefore)[0] == 0
                    && (*provisionalBefore)[1] == -1
                    && (*provisionalBefore)[2] == 0,
                "manual provisional row writes only owner, importantBase and zero amount")) {
        return false;
    }

    const auto selected = runtime.selectManualArmySendAmount(4);
    if (!expect(static_cast<bool>(selected)
                    && selected.selection.selectedAmount == 4
                    && selected.selection.remainingGarrison == 6,
                "touchGauge moves four soldiers into the provisional army")) {
        return false;
    }

    const auto sent = runtime.commitManualArmySend(2, eventHost);
    const auto army = runtime.mapRuntime().armyRecordRawWords(0);
    const auto& sally = runtime.sallyModeRuntimeState().rawFields();
    if (!sent) {
        std::cerr << "manual send status="
                  << static_cast<int>(sent.status)
                  << " event="
                  << (sent.routeEventCheck.has_value()
                      ? static_cast<int>(sent.routeEventCheck->status) : -1)
                  << " progressLimit=" << sent.progressLimit
                  << " segmentSpan=" << sent.segmentSpan << '\\n';
    }
    return expect(static_cast<bool>(sent),
                  "troop(direction) passes IsTroops and completes SetArmyMove")
        && expect(sent.sourceBaseIndex == 5 && sent.targetBaseIndex == 6
                      && sent.direction == 2 && sent.selectedSoldierCount == 4,
                  "the army record describes the selected source, road and troop amount")
        && expect(sent.routeEventCheck.has_value()
                      && sent.routeEventCheck->status ==
                         script::ScriptEventCheckStatus::not_found,
                  "SetArmyMove performs EventCheck(2,2,mainHeadBase,state) before accounting")
        && expect(army.has_value() && (*army)[0] == 0 && (*army)[1] == -1
                      && (*army)[2] == 4 && (*army)[3] == 5
                      && (*army)[4] == 2 && (*army)[5] == 6
                      && (*army)[6] == 2,
                  "native ARMY_DATA route words are committed after EventCheck")
        && expect(army.has_value() && (*army)[7] == 0
                      && (*army)[8] == sent.progressLimit
                      && (*army)[9] == sent.segmentSpan,
                  "SetArmySpeed commits the movement progress thresholds")
        && expect(runtime.mapRuntime().baseSoldierSlot(5, 0) ==
                         std::optional<std::int32_t>{6}
                      && runtime.mapRuntime().baseDispatchPool(5, 0) ==
                         std::optional<std::int32_t>{6}
                      && runtime.mapRuntime().pendingBaseSendAmount(5, 0) ==
                         std::optional<std::int32_t>{0},
                  "dispatch pool debit and pending gauge clear happen after route setup")
        && expect(runtime.mapRuntime().isDirectionReserved(5, 2, 0) ==
                         std::optional<bool>{true},
                  "the source direction owner bit is reserved")
        && expect(sally.modeFlag == std::optional<std::uint8_t>{0}
                      && sally.selectedBaseIndex == std::optional<std::int32_t>{5}
                      && sally.provisionalArmyIndex == std::optional<std::int32_t>{0},
                  "successful troop(direction) clears only Sally mode and retains the native row selector");
}

bool testUnknownEventPredicateRollsBackRouteAndKeepsPendingSallySelection() {
    engine::GameEngineRuntime runtime(makeMap(), game::kNativeArmyDataRecordCount);
    if (!expect(initializeManualSendRuntime(runtime),
                "fresh send runtime initializes")) return false;

    script::ScriptEventRuntimeSnapshot eventSnapshot{};
    script::ScriptEventDescriptorRaw descriptor{};
    descriptor[1] = 2;   // event type 2
    descriptor[6] = 0;   // unconditional appearance
    descriptor[18] = 2;  // EventCheck selector 2
    eventSnapshot.descriptorTable.descriptors.push_back(descriptor);
    runtime.restoreNativeScriptEventSnapshot(eventSnapshot);
    UnknownScriptEventPredicateHost eventHost;

    if (!expect(static_cast<bool>(runtime.beginManualArmySend(5))
                    && static_cast<bool>(runtime.selectManualArmySendAmount(4)),
                "manual send is provisionally selected")) return false;
    const auto beforeEvents = runtime.copyNativeScriptEventSnapshot();
    const auto result = runtime.commitManualArmySend(2, eventHost);
    const auto army = runtime.mapRuntime().armyRecordRawWords(0);
    return expect(result.status == engine::ManualArmySendStatus::event_check_failed,
                  "unimplemented live type-2 selector-2 predicate rejects the send")
        && expect(army.has_value() && (*army)[0] == 0
                      && (*army)[2] == 4 && (*army)[3] == -1,
                  "failed EventCheck leaves the provisional army without a route")
        && expect(runtime.mapRuntime().baseDispatchPool(5, 0) ==
                         std::optional<std::int32_t>{10}
                      && runtime.mapRuntime().pendingBaseSendAmount(5, 0) ==
                         std::optional<std::int32_t>{4}
                      && runtime.mapRuntime().isDirectionReserved(5, 2, 0) ==
                         std::optional<bool>{false},
                  "failed EventCheck does not debit dispatch, clear gauge or reserve a road")
        && expect(runtime.sallyModeRuntimeState().rawFields().modeFlag ==
                         std::optional<std::uint8_t>{1},
                  "failed EventCheck preserves the active Sally selection")
        && expect(runtime.copyNativeScriptEventSnapshot().has_value()
                      && beforeEvents.has_value()
                      && runtime.copyNativeScriptEventSnapshot()->descriptorTable.descriptors ==
                         beforeEvents->descriptorTable.descriptors
                      && runtime.copyNativeScriptEventSnapshot()->queue.activeEventIndex ==
                         beforeEvents->queue.activeEventIndex
                      && runtime.copyNativeScriptEventSnapshot()->queue.pendingEventIndices ==
                         beforeEvents->queue.pendingEventIndices
                      && runtime.copyNativeScriptEventSnapshot()->queue.deferredStartIndex ==
                         beforeEvents->queue.deferredStartIndex,
                  "failed EventCheck restores its prior Script queue/descriptors");
}

bool testIsTroopsFailureDoesNotCreateRouteOrDebitSelection() {
    engine::GameEngineRuntime runtime(makeMap(), game::kNativeArmyDataRecordCount);
    if (!expect(initializeManualSendRuntime(runtime),
                "fresh send runtime initializes")) return false;
    UnknownScriptEventPredicateHost eventHost;

    if (!expect(static_cast<bool>(runtime.beginManualArmySend(5))
                    && static_cast<bool>(runtime.selectManualArmySendAmount(4))
                    && runtime.mapRuntime().stateDataRuntime()
                           .setProcessPassEffectCounter(0, 4, 1),
                "manual selection is prepared and Hold becomes active")) return false;

    const auto result = runtime.commitManualArmySend(2, eventHost);
    const auto army = runtime.mapRuntime().armyRecordRawWords(0);
    return expect(result.status == engine::ManualArmySendStatus::route_not_authorized,
                  "IsTroops rejects a source state with positive Hold")
        && expect(army.has_value() && (*army)[3] == -1 && (*army)[5] == -1,
                  "failed IsTroops leaves route words untouched")
        && expect(runtime.mapRuntime().baseDispatchPool(5, 0) ==
                         std::optional<std::int32_t>{10}
                      && runtime.mapRuntime().pendingBaseSendAmount(5, 0) ==
                         std::optional<std::int32_t>{4}
                      && runtime.mapRuntime().isDirectionReserved(5, 2, 0) ==
                         std::optional<bool>{false},
                  "failed IsTroops does not alter soldiers, pending amount, dispatch pool or reservations");
}

bool testBeginManualSendRejectsNonAlliedSourceWithoutAllocating() {
    engine::GameEngineRuntime runtime(
        makeMap(false), game::kNativeArmyDataRecordCount);
    if (!expect(initializeManualSendRuntime(runtime),
                "fresh send runtime initializes")) return false;

    const auto result = runtime.beginManualArmySend(5);
    const auto army = runtime.mapRuntime().armyRecordRawWords(0);
    return expect(result.status == engine::ManualArmySendStatus::source_not_sally_base,
                  "manual Sally mode cannot begin on a base outside the active team")
        && expect(army.has_value() && (*army)[0] == -1,
                  "rejected source does not allocate an ARMY_DATA row")
        && expect(!runtime.sallyModeRuntimeState().rawFields().modeFlag.has_value(),
                  "rejected source does not enable the Sally flag");
}

bool testManualSendRequiresCompleteArmyAndScriptSnapshots() {
    engine::GameEngineRuntime incomplete(makeMap(), 30);
    incomplete.state().activeStateIndexA7E8 = 0;
    const auto noArmies = incomplete.beginManualArmySend(5);
    if (!expect(noArmies.status == engine::ManualArmySendStatus::army_table_unavailable,
                "free-slot scan refuses an incomplete native ARMY_DATA table")) {
        return false;
    }

    engine::GameEngineRuntime missingScript(
        makeMap(), game::kNativeArmyDataRecordCount);
    if (!expect(initializeManualSendRuntime(missingScript, 10, false),
                "native army table initializes without fabricating a Script snapshot")) {
        return false;
    }
    if (!expect(static_cast<bool>(missingScript.beginManualArmySend(5))
                    && static_cast<bool>(missingScript.selectManualArmySendAmount(4)),
                "manual Sally selection is prepared")) return false;

    UnknownScriptEventPredicateHost eventHost;
    const auto send = missingScript.commitManualArmySend(2, eventHost);
    const auto army = missingScript.mapRuntime().armyRecordRawWords(0);
    return expect(send.status == engine::ManualArmySendStatus::event_check_unavailable,
                  "SetArmyMove refuses to bypass missing Script event state")
        && expect(army.has_value() && (*army)[3] == -1 && (*army)[2] == 4,
                  "missing Script snapshot leaves the route uncommitted")
        && expect(missingScript.mapRuntime().baseDispatchPool(5, 0) ==
                         std::optional<std::int32_t>{10}
                      && missingScript.mapRuntime().pendingBaseSendAmount(5, 0) ==
                         std::optional<std::int32_t>{4},
                  "missing Script snapshot leaves the selected dispatch/gauge state intact");
}

} // namespace

int main() {
    const bool passed =
        testManualSallySendCompletesNativeSetArmyMoveOrder()
        && testUnknownEventPredicateRollsBackRouteAndKeepsPendingSallySelection()
        && testIsTroopsFailureDoesNotCreateRouteOrDebitSelection()
        && testBeginManualSendRejectsNonAlliedSourceWithoutAllocating()
        && testManualSendRequiresCompleteArmyAndScriptSnapshots();
    if (passed) {
        std::cout << "All manual army send runtime tests passed\n";
    }
    return passed ? 0 : 1;
}
