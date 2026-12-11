#include "../../core/game/map_route_runtime.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <utility>

using namespace hills_and_rivers;

namespace {

using ArmyRows =
    std::array<game::AddSoldierArmyRecordSnapshot,
               game::kAddSoldierArmyRecordCount>;

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

game::AddSoldierSnapshot emptySnapshot() {
    game::AddSoldierSnapshot snapshot{};
    for (auto& base : snapshot.bases) {
        base.occupied = false;
        base.ownerStateIndex = -1;
        base.soldierCounts.fill(0);
    }
    for (auto& army : snapshot.armies) {
        army.known = true;
        army.ownerStateIndex = -1;
        army.soldierCount = 0;
    }
    return snapshot;
}

ArmyRows emptyArmyRows() {
    ArmyRows armies{};
    for (auto& army : armies) {
        army.known = true;
        army.ownerStateIndex = -1;
        army.soldierCount = 0;
    }
    return armies;
}

bool testOwnerAwareMinimumAndNeutralNoOp() {
    auto snapshot = emptySnapshot();
    snapshot.bases[0].occupied = true;
    snapshot.bases[0].ownerStateIndex = 0;
    snapshot.bases[0].soldierCounts[0] = 0;
    snapshot.bases[1].occupied = true;
    snapshot.bases[1].ownerStateIndex = 1;
    snapshot.bases[1].soldierCounts[0] = 0;

    const auto ownBase = game::calculateNativeAddSoldier(
        snapshot, 0, 0, -10, 0, std::nullopt, std::nullopt, 100);
    const auto foreignBase = game::calculateNativeAddSoldier(
        snapshot, 1, 0, -10, 0, std::nullopt, std::nullopt, 100);
    const auto neutral = game::calculateNativeAddSoldier(
        snapshot, 0, -1, 99, 2, std::nullopt, std::nullopt, std::nullopt);

    return expect(static_cast<bool>(ownBase)
                      && ownBase.ownerMinimumApplied
                      && ownBase.initialSoldierCandidate == 1
                      && ownBase.finalSoldierCount == 1
                      && ownBase.newDispatchPool == 101,
                  "an owned base has a floor of one after the initial add")
        && expect(static_cast<bool>(foreignBase)
                      && foreignBase.ownerMinimumApplied
                      && foreignBase.initialSoldierCandidate == 0
                      && foreignBase.finalSoldierCount == 0
                      && foreignBase.newDispatchPool == 100,
                  "a base not owned by the recipient state has a floor of zero")
        && expect(neutral.status ==
                      game::NativeAddSoldierStatus::ignored_neutral_slot,
                  "state -1 returns before army/Sally/dispatch processing");
}

bool testPerBase999CapIsAppliedBeforeFactionWideTotal() {
    auto snapshot = emptySnapshot();
    snapshot.bases[0].occupied = true;
    snapshot.bases[0].ownerStateIndex = 0;
    snapshot.bases[0].soldierCounts[0] = 980;

    const auto result = game::calculateNativeAddSoldier(
        snapshot, 0, 0, 100, 0, std::nullopt, std::nullopt, 1500);
    return expect(static_cast<bool>(result)
                      && result.initialSoldierCandidate == 999
                      && result.perBase999CapApplied
                      && result.globalSoldierTotalAfterInitialWrite == 999
                      && !result.faction999CapApplied
                      && result.finalSoldierCount == 999
                      && result.newDispatchPool == 1519,
                  "the per-base 999 cap runs before GetSoldier's faction-wide check");
}

bool testFaction999CapCountsOccupiedBasesAndAllThirtyArmyRows() {
    auto snapshot = emptySnapshot();
    // These records are deliberately not owned by state 0. GetSoldier reads
    // the requested faction's soldier slot from every occupied base row.
    snapshot.bases[0].occupied = true;
    snapshot.bases[0].ownerStateIndex = 1;
    snapshot.bases[0].soldierCounts[0] = 400;
    snapshot.bases[1].occupied = true;
    snapshot.bases[1].ownerStateIndex = 2;
    snapshot.bases[1].soldierCounts[0] = 500;
    snapshot.armies[0].ownerStateIndex = 0;
    snapshot.armies[0].soldierCount = 120;

    const auto result = game::calculateNativeAddSoldier(
        snapshot, 0, 0, 100, 0, std::nullopt, std::nullopt, 750);
    return expect(static_cast<bool>(result)
                      && result.initialSoldierCandidate == 500
                      && result.globalSoldierTotalAfterInitialWrite == 1120
                      && result.faction999CapApplied
                      && result.finalSoldierCount == 379
                      && result.newDispatchPool == 729,
                  "GetSoldier sums every occupied base slot and matching ARMY_DATA +0x08");
}

bool testSallyModeTwoAppliesTheHundredCombinedCapWithOrWithoutFlag() {
    auto snapshot = emptySnapshot();
    snapshot.bases[0].occupied = true;
    snapshot.bases[0].ownerStateIndex = 0;
    snapshot.bases[0].soldierCounts[0] = 80;

    const auto inactiveSally = game::calculateNativeAddSoldier(
        snapshot, 0, 0, 40, 2, std::uint8_t{0}, std::nullopt, 100);
    auto activeRows = emptyArmyRows();
    activeRows[7].ownerStateIndex = 0;
    activeRows[7].soldierCount = 65;
    snapshot.armies = activeRows;
    const auto activeSally = game::calculateNativeAddSoldier(
        snapshot, 0, 0, 40, 2, std::uint8_t{1}, 7, 100);

    return expect(static_cast<bool>(inactiveSally)
                      && inactiveSally.initialSoldierCandidate == 120
                      && inactiveSally.provisionalArmySoldiers == 0
                      && inactiveSally.sally100CapApplied
                      && inactiveSally.finalSoldierCount == 100
                      && inactiveSally.newDispatchPool == 120,
                  "mode 2 enforces the 100 cap even when Sally mode flag is zero")
        && expect(static_cast<bool>(activeSally)
                      && activeSally.provisionalArmySoldiers == 65
                      && activeSally.sally100CapApplied
                      && activeSally.finalSoldierCount == 35
                      && activeSally.newDispatchPool == 55,
                  "an active Sally flag includes the provisional army's soldier count");
}

bool testSallyHundredCapRunsAfterFaction999Correction() {
    auto snapshot = emptySnapshot();
    snapshot.bases[0].occupied = true;
    snapshot.bases[0].ownerStateIndex = 1;
    snapshot.bases[0].soldierCounts[0] = 400;
    snapshot.bases[1].occupied = true;
    snapshot.bases[1].ownerStateIndex = 2;
    snapshot.bases[1].soldierCounts[0] = 500;
    snapshot.armies[0].ownerStateIndex = 0;
    snapshot.armies[0].soldierCount = 120;
    const auto result = game::calculateNativeAddSoldier(
        snapshot, 0, 0, 100, 2, std::uint8_t{1}, 1, 750);

    // Army row 1 is the provisional Sally row. Its 65 soldiers are included
    // in the GetSoldier total too, because all owner-matching army rows count.
    // Replace row 0's 120 with an ordinary faction army and row 1 with 65.
    snapshot.armies[1].ownerStateIndex = 0;
    snapshot.armies[1].soldierCount = 65;
    const auto ordered = game::calculateNativeAddSoldier(
        snapshot, 0, 0, 100, 2, std::uint8_t{1}, 1, 750);

    return expect(static_cast<bool>(result)
                      && result.globalSoldierTotalAfterInitialWrite == 1120
                      && result.faction999CapApplied
                      && result.provisionalArmySoldiers == 0,
                  "with Sally flag set, the provisional row selected by +0xABB8 is read")
        && expect(static_cast<bool>(ordered)
                      && ordered.globalSoldierTotalAfterInitialWrite == 1185
                      && ordered.faction999CapApplied
                      && ordered.sally100CapApplied
                      && ordered.finalSoldierCount == 35,
                  "the Sally 100 combined cap is applied after the faction-wide 999 adjustment");
}

bool testIncompleteArmyAndMissingSallyInputsAreRejected() {
    auto incomplete = emptySnapshot();
    incomplete.armies[29].known = false;
    const auto unknown = game::calculateNativeAddSoldier(
        incomplete, 0, 0, 10, 0, std::nullopt, std::nullopt, 100);

    auto complete = emptySnapshot();
    complete.bases[0].occupied = true;
    complete.bases[0].ownerStateIndex = 0;
    const auto missingFlag = game::calculateNativeAddSoldier(
        complete, 0, 0, 10, 2, std::nullopt, std::nullopt, 100);
    const auto missingProvisional = game::calculateNativeAddSoldier(
        complete, 0, 0, 10, 2, std::uint8_t{1}, std::nullopt, 100);
    const auto badProvisional = game::calculateNativeAddSoldier(
        complete, 0, 0, 10, 2, std::uint8_t{1}, 30, 100);

    return expect(unknown.status ==
                      game::NativeAddSoldierStatus::incomplete_army_snapshot,
                  "unknown ARMY_DATA rows are not assumed empty")
        && expect(missingFlag.status ==
                      game::NativeAddSoldierStatus::missing_sally_mode_flag
                      && missingProvisional.status ==
                      game::NativeAddSoldierStatus::missing_sally_provisional_army_index
                      && badProvisional.status ==
                      game::NativeAddSoldierStatus::invalid_sally_provisional_army_index,
                  "mode-2 Sally inputs are validated only when the native branch needs them");
}

bool testMapRouteRuntimeCommitsSoldierAndDispatchDeltaButNotPendingSend() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 1;
    map.bases[0].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map), 0);
    if (!expect(runtime.setBaseSoldierSlot(0, 0, 20)
                    && runtime.setBaseDispatchPool(0, 0, 100)
                    && runtime.setPendingBaseSendAmount(0, 0, 77),
                "runtime AddSoldier base/dispatch fixture must be stored")) {
        return false;
    }

    const ArmyRows armies = emptyArmyRows();
    game::SallyModeRuntimeState sally{};
    const auto result = runtime.applyNativeAddSoldier(
        0, 0, 30, 0, sally, armies);
    return expect(static_cast<bool>(result)
                      && result.oldSoldierCount == 20
                      && result.finalSoldierCount == 50
                      && result.oldDispatchPool == 100
                      && result.newDispatchPool == 130,
                  "runtime commits the final soldier slot and the same delta to +0x8C")
        && expect(runtime.baseSoldierSlot(0, 0) == std::optional<std::int32_t>{50}
                      && runtime.baseDispatchPool(0, 0) ==
                         std::optional<std::int32_t>{130},
                  "soldier slot and dispatch pool both receive the native final value")
        && expect(runtime.pendingBaseSendAmount(0, 0) ==
                      std::optional<std::int32_t>{77},
                  "AddSoldier does not modify the pending-send +0xA0 word");
}

bool testMapRouteRuntimeReadsProvisionalArmyFromExplicitSallySnapshot() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 1;
    map.bases[0].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map), 0);
    if (!expect(runtime.setBaseSoldierSlot(0, 0, 80)
                    && runtime.setBaseDispatchPool(0, 0, 100),
                "Sally AddSoldier fixture must be stored")) {
        return false;
    }

    ArmyRows armies = emptyArmyRows();
    armies[5].ownerStateIndex = 0;
    armies[5].soldierCount = 65;
    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({
        0, static_cast<std::uint8_t>(1), 0, 5, -1
    });

    const auto result = runtime.applyNativeAddSoldier(
        0, 0, 40, game::kNativeSallyGameModeSelector, sally, armies);
    return expect(static_cast<bool>(result)
                      && result.provisionalArmySoldiers == 65
                      && result.sally100CapApplied
                      && result.finalSoldierCount == 35
                      && runtime.baseSoldierSlot(0, 0) ==
                         std::optional<std::int32_t>{35}
                      && runtime.baseDispatchPool(0, 0) ==
                         std::optional<std::int32_t>{55},
                  "MapRouteRuntime applies the Sally cap from Game +0xABB8");
}

bool testNativeAdditionWrapsAtSignedThirtyTwoBitsBeforeCaps() {
    auto snapshot = emptySnapshot();
    snapshot.bases[0].occupied = true;
    snapshot.bases[0].ownerStateIndex = 0;
    snapshot.bases[0].soldierCounts[0] =
        std::numeric_limits<std::int32_t>::max();
    const auto result = game::calculateNativeAddSoldier(
        snapshot, 0, 0, 1, 0, std::nullopt, std::nullopt, 0);
    return expect(static_cast<bool>(result)
                      && result.initialSoldierCandidate == 1
                      && result.ownerMinimumApplied
                      && result.newDispatchPool ==
                         std::numeric_limits<std::int32_t>::min() + 2,
                  "native ADD wraps INT32_MAX+1 before signed lower-bound and pool arithmetic");
}

} // namespace

int main() {
    const bool passed =
        testOwnerAwareMinimumAndNeutralNoOp()
        && testPerBase999CapIsAppliedBeforeFactionWideTotal()
        && testFaction999CapCountsOccupiedBasesAndAllThirtyArmyRows()
        && testSallyModeTwoAppliesTheHundredCombinedCapWithOrWithoutFlag()
        && testSallyHundredCapRunsAfterFaction999Correction()
        && testIncompleteArmyAndMissingSallyInputsAreRejected()
        && testMapRouteRuntimeCommitsSoldierAndDispatchDeltaButNotPendingSend()
        && testMapRouteRuntimeReadsProvisionalArmyFromExplicitSallySnapshot()
        && testNativeAdditionWrapsAtSignedThirtyTwoBitsBeforeCaps();
    if (!passed) return 1;
    std::cout << "[PASS] 9 NativeAddSoldier runtime test groups\n";
}
