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

game::MapState makeMap(
    std::int32_t targetOwner,
    std::int32_t activeAttacker = -1,
    bool knownTeams = true)
{
    game::MapState map{};
    map.bases[5].baseTypeIndex = 1;
    map.bases[5].ownerStateIndex = 2;
    map.bases[5].neighborBaseIndices[1] = 8;
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex =
        static_cast<std::int8_t>(targetOwner);
    // AI return-to-important-base route: reached base 8 can continue toward 3.
    map.bases[8].neighborBaseIndices[2] = 3;
    map.bases[3].baseTypeIndex = 1;
    map.bases[3].ownerStateIndex = 2;
    map.bases[3].neighborBaseIndices[1] = 8;
    if (knownTeams) {
        map.rawControlFlagsByte11 = 0x04;
        map.rawPrefix[7] = 10;
        map.rawPrefix[8] = 11;
        map.rawPrefix[9] = 12;
        map.rawPrefix[10] = 13;
    }
    (void)activeAttacker;
    return map;
}

bool installCompleteEmptyArmyTable(game::MapRouteRuntime& runtime) {
    game::NativeArmyDataSnapshot snapshot{};
    const auto empty = game::ArmyRouteState{}.rawWords();
    for (auto& row : snapshot) row = empty;
    return runtime.restoreNativeArmyDataSnapshot(snapshot);
}

bool configureArrivingArmyCompleteTable(
    game::MapRouteRuntime& runtime,
    std::int32_t importantBase = -1,
    std::int32_t progress = 901)
{
    if (!installCompleteEmptyArmyTable(runtime)) return false;
    auto words = runtime.armyRecordRawWords(0);
    if (!words.has_value()) return false;
    (*words)[0] = 2;
    (*words)[1] = importantBase;
    (*words)[2] = 17;
    (*words)[3] = 5;
    (*words)[4] = 1;
    (*words)[5] = 8;
    (*words)[6] = 2;
    (*words)[7] = progress;
    (*words)[8] = 900;
    (*words)[9] = 120;
    (*words)[13] = 2;
    if (!runtime.restoreArmyRecordRawWords(0, *words)) return false;
    const auto route = runtime.issueRouteSegment(0, 1);
    if (!route.has_value() ||
        route->status != game::ArmyRouteOperationStatus::success) {
        return false;
    }
    words = runtime.armyRecordRawWords(0);
    if (!words.has_value()) return false;
    (*words)[7] = progress;
    (*words)[8] = 900;
    (*words)[9] = 120;
    (*words)[1] = importantBase;
    (*words)[2] = 17;
    return runtime.restoreArmyRecordRawWords(0, *words);
}

bool configureArrivingArmy(game::MapRouteRuntime& runtime,
                           std::int32_t importantBase = -1,
                           std::int32_t progress = 901) {
    if (!runtime.configureArmySlot(0, 2, 5)) return false;
    const auto route = runtime.issueRouteSegment(0, 1);
    if (!route.has_value() ||
        route->status != game::ArmyRouteOperationStatus::success) {
        return false;
    }
    auto words = runtime.armyRecordRawWords(0);
    if (!words.has_value()) return false;
    (*words)[0] = 2;
    (*words)[1] = importantBase;
    (*words)[2] = 17;
    (*words)[3] = 5;
    (*words)[4] = 1;
    (*words)[5] = 8;
    (*words)[6] = 2;
    (*words)[7] = progress;
    (*words)[8] = 900;
    (*words)[9] = 120;
    (*words)[13] = 2;
    return runtime.restoreArmyRecordRawWords(0, *words);
}

bool testManualHostileArrivalStartsBattleAndArmyInit() {
    game::MapRouteRuntime runtime(makeMap(0), 1);
    if (!expect(configureArrivingArmy(runtime)
                    && runtime.setBaseDispatchPool(8, 2, 60),
                "hostile arrival row and dispatch baseline are initialized")) return false;

    const auto result = game::resolveArmyArrival(runtime, 0, true);
    const auto* target = runtime.baseRuntime().base(8);
    const auto army = runtime.armyRecordRawWords(0);
    return expect(result.status == game::ArmyArrivalStatus::battle_started,
                  "hostile arrival with no active attacker starts SetBattle")
        && expect(result.routeReservationReleased
                      && runtime.isDirectionReserved(5, 1, 2) ==
                         std::optional<bool>{false},
                  "ArmyArrival releases the source route reservation")
        && expect(target != nullptr
                      && target->battleAttackerStateIndex ==
                         std::optional<std::int32_t>{2}
                      && target->rawBattleWord20 ==
                         std::optional<std::int32_t>{0},
                  "SetBattle records the new attacker and clears BASE_DATA +0x20")
        && expect(runtime.baseSoldierSlot(8, 2) ==
                         std::optional<std::int32_t>{17}
                      && runtime.baseDispatchPool(8, 2) ==
                         std::optional<std::int32_t>{43},
                  "SetBattle replaces the attacker garrison and debits dispatch pool")
        && expect(army.has_value() && (*army)[0] == -1
                      && (*army)[1] == -1 && (*army)[2] == 0
                      && (*army)[5] == 8 && (*army)[7] == 901,
                  "ArmyInit resets only +0/+4/+8 and preserves route/history words");
}

bool testManualFriendlyArrivalMergesAndInitializes() {
    game::MapRouteRuntime runtime(makeMap(2), 1);
    if (!expect(configureArrivingArmy(runtime)
                    && runtime.setBaseSoldierSlot(8, 2, 30)
                    && runtime.setBaseDispatchPool(8, 2, 70),
                "friendly arrival row and target garrison are initialized")) return false;

    const auto result = game::resolveArmyArrival(runtime, 0, true);
    const auto army = runtime.armyRecordRawWords(0);
    return expect(result.status == game::ArmyArrivalStatus::merged_into_target,
                  "friendly arrival follows the target merge branch")
        && expect(runtime.baseSoldierSlot(8, 2) ==
                         std::optional<std::int32_t>{47}
                      && runtime.baseDispatchPool(8, 2) ==
                         std::optional<std::int32_t>{87},
                  "merge adds army +0x08 to target soldier and dispatch words")
        && expect(result.armyInitialized && army.has_value()
                      && (*army)[0] == -1 && (*army)[1] == -1 && (*army)[2] == 0,
                  "friendly merge performs the native partial ArmyInit")
        && expect(runtime.isDirectionReserved(5, 1, 2) ==
                         std::optional<bool>{false},
                  "friendly merge releases its original reservation");
}

bool testArrivalJoinsExistingBattleWhenAlliedWithAttacker() {
    game::MapState map = makeMap(0);
    game::MapRouteRuntime runtime(map, 1);
    if (!expect(configureArrivingArmy(runtime)
                    && runtime.setBattleAttackerStateIndex(8, 2)
                    && runtime.setBaseSoldierSlot(8, 2, 9)
                    && runtime.setBaseDispatchPool(8, 2, 40),
                "active battle is assigned to the arriving army's state")) return false;

    const auto result = game::resolveArmyArrival(runtime, 0, true);
    return expect(result.status == game::ArmyArrivalStatus::merged_into_target,
                  "an arriving army allied with the current attacker joins that side")
        && expect(runtime.baseSoldierSlot(8, 2) ==
                         std::optional<std::int32_t>{26}
                      && runtime.baseDispatchPool(8, 2) ==
                         std::optional<std::int32_t>{57},
                  "joining the active attacker adds its troops and dispatch amount")
        && expect(runtime.isDirectionReserved(5, 1, 2) ==
                         std::optional<bool>{false},
                  "joining an existing battle releases the incoming route");
}

bool testIndependentThirdSideWaitsForExistingBattle() {
    game::MapState map = makeMap(0);
    game::MapRouteRuntime runtime(map, 1);
    if (!expect(configureArrivingArmy(runtime)
                    && runtime.setBattleAttackerStateIndex(8, 1),
                "ongoing battle has a third, independent attacker")) return false;

    const auto result = game::resolveArmyArrival(runtime, 0, true);
    const auto army = runtime.armyRecordRawWords(0);
    return expect(result.status ==
                      game::ArmyArrivalStatus::waiting_for_existing_battle,
                  "a third non-allied force waits for the current battle")
        && expect(army.has_value() && (*army)[0] == 2 && (*army)[2] == 17
                      && (*army)[7] == (*army)[8],
                  "waiting resets progress to +0x20 without applying ArmyInit")
        && expect(runtime.isDirectionReserved(5, 1, 2) ==
                         std::optional<bool>{true},
                  "waiting preserves the route reservation");
}

bool testMissingArrivalEventCheckPreventsAnyMutation() {
    game::MapRouteRuntime runtime(makeMap(2), 1);
    if (!expect(configureArrivingArmy(runtime),
                "friendly arrival is configured")) return false;
    const auto beforeArmy = runtime.armyRecordRawWords(0);
    const auto beforeSoldiers = runtime.baseSoldierSlot(8, 2);
    const auto result = game::resolveArmyArrival(runtime, 0, false);
    return expect(result.status == game::ArmyArrivalStatus::event_check_not_dispatched,
                  "ArmyArrival refuses to run before EventCheck(2,2,target,0)")
        && expect(runtime.armyRecordRawWords(0) == beforeArmy
                      && runtime.baseSoldierSlot(8, 2) == beforeSoldiers
                      && runtime.isDirectionReserved(5, 1, 2) ==
                         std::optional<bool>{true},
                  "the missing callback boundary leaves all game state unchanged");
}

bool testAiImportantBaseRequiresGetBasePathWithoutMutation() {
    game::MapRouteRuntime runtime(makeMap(2), 1);
    if (!expect(configureArrivingArmy(runtime, 3),
                "AI return-to-important-base army is configured")) return false;
    const auto beforeArmy = runtime.armyRecordRawWords(0);
    const auto result = game::resolveArmyArrival(runtime, 0, true);
    return expect(result.status == game::ArmyArrivalStatus::get_base_path_required,
                  "AI return route requests the missing native GetBasePath result")
        && expect(runtime.armyRecordRawWords(0) == beforeArmy
                      && runtime.isDirectionReserved(5, 1, 2) ==
                         std::optional<bool>{true},
                  "the path-dependent branch does not release or mutate a route early");
}

bool testAiMissingPathFallsBackToMergeAndFreePathStartsNextSegment() {
    game::MapRouteRuntime noPath(makeMap(2), 1);
    if (!expect(configureArrivingArmy(noPath, 3),
                "AI route with no path is configured")) return false;
    const auto merge = game::resolveArmyArrival(noPath, 0, true, -1);
    if (!expect(merge.status == game::ArmyArrivalStatus::merged_into_target,
                "GetBasePath -1 uses the native merge fallback")) return false;

    game::MapRouteRuntime freePath(makeMap(2), 1);
    if (!expect(configureArrivingArmy(freePath, 3)
                    && freePath.setBaseDispatchPool(8, 2, 60),
                "AI route with a free next segment and dispatch pool is configured")) {
        return false;
    }
    const auto relay = game::resolveArmyArrival(freePath, 0, true, 2);
    const auto army = freePath.armyRecordRawWords(0);
    return expect(relay.status == game::ArmyArrivalStatus::route_relay_prepared
                      && relay.requestedRelayDirection ==
                         std::optional<std::int32_t>{2},
                  "a valid native GetBasePath result starts the next SetArmyMove segment")
        && expect(relay.routeStartEventCheck.has_value()
                      && relay.routeStartEventCheck->eventType == 2
                      && relay.routeStartEventCheck->selector == 0
                      && relay.routeStartEventCheck->argument3 == 8,
                  "the next route emits EventCheck(2,0,newSource,0)")
        && expect(relay.routeAnimation.has_value()
                      && relay.routeAnimation->sourceBaseIndex == 8
                      && relay.routeAnimation->targetBaseIndex == 3
                      && relay.routeAnimation->direction == 2,
                  "SetArmyMove returns the source/target/direction animation request")
        && expect(army.has_value() && (*army)[3] == 8 && (*army)[4] == 2
                      && (*army)[5] == 3 && (*army)[6] == 2 && (*army)[7] == 0,
                  "the row now owns the next source, target, chain and reset progress")
        && expect(freePath.isDirectionReserved(5, 1, 2) ==
                         std::optional<bool>{false}
                      && freePath.isDirectionReserved(8, 2, 2) ==
                         std::optional<bool>{true},
                  "the old route is released and the new route reserved")
        && expect(freePath.baseDispatchPool(8, 2) ==
                         std::optional<std::int32_t>{60}
                      && !relay.dispatchAccountingCommitted,
                  "dispatch debit is deferred until the route EventCheck returns");
}

bool testEngineClearsGameA800OnlyWhenArmyInitMatches() {
    engine::GameEngineRuntime runtime(makeMap(2), 1);
    if (!expect(configureArrivingArmy(runtime.mapRuntime()),
                "engine-owned arrival row is configured")) return false;
    auto globals = runtime.copyNativeGameGlobals();
    globals.bombItem.matchArmyIndex = 0;
    if (!expect(runtime.restoreNativeGameGlobals(globals),
                "Game +0xA800 match selector is imported")) return false;

    const auto result = runtime.resolveArmyArrival(0, true);
    const auto after = runtime.copyNativeGameGlobals();
    return expect(result.status == game::ArmyArrivalStatus::merged_into_target,
                  "engine owner completes a friendly ArmyArrival")
        && expect(after.bombItem.matchArmyIndex ==
                         std::optional<std::int32_t>{-1},
                  "ArmyInit clears Game +0xA800 when it references this army row");
}

bool testEngineKeepsUnrelatedGameA800Selector() {
    engine::GameEngineRuntime runtime(makeMap(2), 1);
    if (!expect(configureArrivingArmy(runtime.mapRuntime()),
                "engine-owned arrival row is configured")) return false;
    auto globals = runtime.copyNativeGameGlobals();
    globals.bombItem.matchArmyIndex = 7;
    if (!expect(runtime.restoreNativeGameGlobals(globals),
                "unrelated Game +0xA800 selector is imported")) return false;

    const auto result = runtime.resolveArmyArrival(0, true);
    const auto after = runtime.copyNativeGameGlobals();
    return expect(result.status == game::ArmyArrivalStatus::merged_into_target,
                  "engine owner completes the matching friendly arrival")
        && expect(after.bombItem.matchArmyIndex ==
                         std::optional<std::int32_t>{7},
                  "ArmyInit does not clear a Game +0xA800 value for another row");
}

bool testEngineSkipsGetBasePathForAnExistingBattle() {
    game::MapState map = makeMap(0);
    map.bases[3].baseTypeIndex = -1;
    map.bases[3].ownerStateIndex = -1;
    engine::GameEngineRuntime runtime(map, 1);
    if (!expect(configureArrivingArmy(runtime.mapRuntime(), 3)
                    && runtime.mapRuntime().setBattleAttackerStateIndex(8, 2)
                    && runtime.mapRuntime().setBaseSoldierSlot(8, 2, 9)
                    && runtime.mapRuntime().setBaseDispatchPool(8, 2, 40),
                "existing battle is configured with an unavailable important base")) {
        return false;
    }

    const auto result = runtime.resolveArmyArrival(0, true);
    return expect(result.status == game::ArmyArrivalStatus::merged_into_target,
                  "an army allied with the current attacker joins the existing battle")
        && expect(result.status != game::ArmyArrivalStatus::get_base_path_failed,
                  "GameEngineRuntime does not run GetBasePath when the target already has a battle");
}

struct EmptyScriptEventPredicateHost final
    : script::ScriptEventPredicateHost {
    [[nodiscard]] std::optional<bool> isEventAppearing(
        std::size_t,
        const script::ScriptEventDescriptorState&) const override {
        return true;
    }

    [[nodiscard]] std::optional<bool> checkOtherEventPredicate(
        std::size_t,
        const script::ScriptEventDescriptorState&,
        const script::ScriptEventCheckRequest&) const override {
        return true;
    }
};

bool testEngineExecutesAiArrivalAndNextRouteCommitInNativeOrder() {
    engine::GameEngineRuntime runtime(
        makeMap(2), game::kNativeArmyDataRecordCount);
    if (!expect(configureArrivingArmyCompleteTable(
                    runtime.mapRuntime(), 3)
                    && runtime.mapRuntime().setBaseDispatchPool(8, 2, 60)
                    && runtime.mapRuntime().setPendingBaseSendAmount(8, 2, 12),
                "AI route, full army table and dispatch baseline are initialized")) {
        return false;
    }
    runtime.restoreNativeScriptEventSnapshot(
        script::ScriptEventRuntimeSnapshot{});
    EmptyScriptEventPredicateHost predicates;

    const auto result = runtime.runBattleFuncMovementAndArrivals(
        false, predicates);
    const auto army = runtime.mapRuntime().armyRecordRawWords(0);
    if (!result) {
        std::cerr << "AI route integration failure: execution="
                  << static_cast<int>(result.status)
                  << " movement=" << static_cast<int>(result.movement.status)
                  << " events=" << result.eventCheckCount
                  << " arrivals=" << result.arrivalCount << '\n';
    }
    return expect(static_cast<bool>(result),
                  "engine executes AI movement, arrival, GetBasePath and SetArmyMove")
        && expect(result.eventCheckCount == 3
                      && result.arrivalCount == 1
                      && result.routeAnimationCount == 1,
                  "the complete AI arrival emits three checks and one route animation")
        && expect(result.movement.eventChecks[0].eventType == 3
                      && result.movement.eventChecks[1].eventType == 2
                      && result.eventChecks[2].status ==
                         script::ScriptEventCheckStatus::not_found,
                  "the route-start EventCheck follows the arrival EventCheck")
        && expect(result.arrivals[0].status ==
                         game::ArmyArrivalStatus::route_relay_started
                      && result.arrivals[0].dispatchAccountingCommitted,
                  "route relay completes dispatch accounting after EventCheck")
        && expect(army.has_value() && (*army)[3] == 8 && (*army)[4] == 2
                      && (*army)[5] == 3 && (*army)[7] == 0,
                  "ARMY_DATA now contains the next live route segment")
        && expect(runtime.mapRuntime().isDirectionReserved(5, 1, 2) ==
                         std::optional<bool>{false}
                      && runtime.mapRuntime().isDirectionReserved(8, 2, 2) ==
                         std::optional<bool>{true},
                  "route reservation ownership moves from old source to reached base")
        && expect(runtime.mapRuntime().baseDispatchPool(8, 2) ==
                         std::optional<std::int32_t>{43}
                      && runtime.mapRuntime().pendingBaseSendAmount(8, 2) ==
                         std::optional<std::int32_t>{0},
                  "SetArmyMove subtracts soldiers and clears the pending-send amount")
        && expect(runtime.state().rawWordA890 ==
                         std::optional<std::int32_t>{1},
                  "GetBasePath writes its shortest route length to Game +0xA890");
}

bool testMovementDispatchesEventChecksBeforeArmyArrival() {
    engine::GameEngineRuntime runtime(
        makeMap(0), game::kNativeArmyDataRecordCount);
    if (!expect(configureArrivingArmyCompleteTable(runtime.mapRuntime())
                    && runtime.mapRuntime().setBaseDispatchPool(8, 2, 60),
                "engine-owned hostile arrival and complete ARMY_DATA table are configured")) {
        return false;
    }
    runtime.restoreNativeScriptEventSnapshot(
        script::ScriptEventRuntimeSnapshot{});
    EmptyScriptEventPredicateHost predicates;

    const auto result = runtime.runBattleFuncMovementAndArrivals(
        false, predicates);
    if (!result) {
        std::cerr << "movement integration failure: execution="
                  << static_cast<int>(result.status)
                  << " movement=" << static_cast<int>(result.movement.status)
                  << " events=" << result.eventCheckCount
                  << " arrivals=" << result.arrivalCount;
        if (result.failedEventCheckIndex.has_value()) {
            std::cerr << " failed-event-index=" << *result.failedEventCheckIndex;
        }
        if (result.arrivalCount != 0) {
            std::cerr << " arrival-status="
                      << static_cast<int>(result.arrivals[result.arrivalCount - 1].status);
        }
        std::cerr << '\n';
    }
    const auto* target = runtime.mapRuntime().baseRuntime().base(8);
    const auto army = runtime.mapRuntime().armyRecordRawWords(0);
    return expect(static_cast<bool>(result),
                  "the engine executes movement, EventCheck and ArmyArrival")
        && expect(result.movement.eventCheckCount == 2
                      && result.eventCheckCount == 2,
                  "one common type-3 check and one arrival type-2 check are run")
        && expect(result.movement.eventChecks[0].eventType == 3
                      && result.movement.eventChecks[0].selector == 0
                      && result.movement.eventChecks[1].eventType == 2
                      && result.movement.eventChecks[1].selector == 2
                      && result.movement.eventChecks[1].argument3 == 8,
                  "EventCheck(3,0,army,0) precedes EventCheck(2,2,target,0)")
        && expect(result.arrivalCount == 1
                      && result.arrivals[0].status ==
                         game::ArmyArrivalStatus::battle_started,
                  "ArmyArrival runs only after its arrival EventCheck returns")
        && expect(target != nullptr
                      && target->battleAttackerStateIndex ==
                         std::optional<std::int32_t>{2}
                      && army.has_value() && (*army)[0] == -1,
                  "the battle handoff and ArmyInit commit into engine-owned tables");
}

} // namespace

int main() {
    const bool passed =
        testManualHostileArrivalStartsBattleAndArmyInit()
        && testManualFriendlyArrivalMergesAndInitializes()
        && testArrivalJoinsExistingBattleWhenAlliedWithAttacker()
        && testIndependentThirdSideWaitsForExistingBattle()
        && testMissingArrivalEventCheckPreventsAnyMutation()
        && testAiImportantBaseRequiresGetBasePathWithoutMutation()
        && testAiMissingPathFallsBackToMergeAndFreePathStartsNextSegment()
        && testEngineClearsGameA800OnlyWhenArmyInitMatches()
        && testEngineKeepsUnrelatedGameA800Selector()
        && testEngineSkipsGetBasePathForAnExistingBattle()
        && testEngineExecutesAiArrivalAndNextRouteCommitInNativeOrder()
        && testMovementDispatchesEventChecksBeforeArmyArrival();
    if (passed) {
        std::cout << "All ArmyArrival runtime tests passed\n";
    }
    return passed ? 0 : 1;
}
