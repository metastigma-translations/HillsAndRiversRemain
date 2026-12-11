#include "../../core/game/map_route_runtime.hpp"

#include <cstdint>
#include <iostream>
#include <optional>
#include <string>

using namespace hills_and_rivers;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
    }
    return condition;
}

game::NativeArmyDataSnapshot emptyNativeArmySnapshot() {
    game::NativeArmyDataSnapshot snapshot{};
    const auto emptyRow = game::ArmyRouteState{}.rawWords();
    for (auto& row : snapshot) row = emptyRow;
    return snapshot;
}

game::ArmyRouteState::RawWords makeArmyRow(
    std::int32_t owner,
    std::int32_t source,
    std::int32_t target,
    std::int32_t progress,
    std::int32_t progressLimit,
    std::int32_t direction = 0,
    std::int32_t chain = 0) {
    auto words = game::ArmyRouteState{}.rawWords();
    words[0] = owner;
    words[1] = -1;
    words[2] = 25;
    words[3] = source;
    words[4] = direction;
    words[5] = target;
    words[6] = chain;
    words[7] = progress;
    words[8] = progressLimit;
    words[9] = 50;
    words[10] = -1;
    words[11] = -1;
    words[12] = 0;
    words[13] = owner >= 0 ? owner : 1;
    return words;
}

bool testExpiryRecalculatesOnlyTheExpiredOwnersMovingArmies() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 2;
    map.bases[0].ownerStateIndex = 0;
    map.bases[1].baseTypeIndex = 2;
    map.bases[1].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map), game::kNativeArmyDataRecordCount);

    auto snapshot = emptyNativeArmySnapshot();
    snapshot[0] = makeArmyRow(0, 0, 11, 100, 300);
    snapshot[1] = makeArmyRow(1, 2, 13, 100, 300);
    snapshot[2] = makeArmyRow(0, 3, 14, -1, 300);
    if (!expect(runtime.restoreNativeArmyDataSnapshot(snapshot),
                "complete 30-row army image imports moving, other-owner and inactive records")) {
        return false;
    }

    const auto speedBeforeExpiry = runtime.updateArmySpeed(0, 1, true);
    if (!expect(static_cast<bool>(speedBeforeExpiry)
                    && speedBeforeExpiry.effectiveSpeedParameter == 500,
                "positive Speed-up contributes +200 before the expiry pass")) {
        return false;
    }
    auto words = runtime.armyRecordRawWords(0);
    if (!expect(words.has_value(), "active army raw record must be available")) return false;
    (*words)[7] = 100;
    if (!expect(runtime.restoreArmyRecordRawWords(0, *words),
                "army progress is restored after the synthetic route-start fixture")) {
        return false;
    }
    const auto highBonusLimit = runtime.armyRoute(0)->movementProgress.progressLimit();
    const auto otherOwnerLimit = runtime.armyRoute(1)->movementProgress.progressLimit();
    const auto inactiveProgress = runtime.armyRoute(2)->movementProgress.rawValue();

    const auto refreshed = runtime.refreshArmiesAfterSpeedUpExpires(0);
    const auto* refreshedArmy = runtime.armyRoute(0);
    const auto* otherOwner = runtime.armyRoute(1);
    const auto* inactive = runtime.armyRoute(2);
    return expect(static_cast<bool>(refreshed)
                      && refreshed.candidateCount == 1
                      && refreshed.appliedCount == 1
                      && !refreshed.failedArmySlot.has_value(),
                  "expiry visits only the expired owner's moving rows in the complete native image")
        && expect(refreshed.updates[0].effectiveSpeedParameter == 300,
                  "expiry recalculates using GetUpParam(owner,2) without the +200 bonus")
        && expect(refreshedArmy != nullptr
                      && refreshedArmy->movementProgress.progressLimit() > highBonusLimit
                      && refreshedArmy->movementProgress.rawValue() > 0,
                  "SetArmySpeed(false) lowers the threshold while preserving proportional progress")
        && expect(otherOwner != nullptr
                      && otherOwner->movementProgress.progressLimit() == otherOwnerLimit,
                  "another faction's moving army is left untouched")
        && expect(inactive != nullptr
                      && inactive->movementProgress.rawValue() == inactiveProgress,
                  "an inactive army row with negative progress is skipped");
}

bool testExpiryRejectsAnyIncompleteOrWrongSizedArmyTable() {
    game::MapRouteRuntime shortRuntime(game::MapState{}, 29);
    const auto shortResult = shortRuntime.refreshArmiesAfterSpeedUpExpires(0);
    if (!expect(shortResult.status ==
                    game::SpeedUpExpiryArmyRefreshStatus::incomplete_native_army_snapshot,
                "29 rows cannot stand in for native ARMY_DATA[0..29]")) return false;

    game::MapRouteRuntime extraRuntime(game::MapState{}, 31);
    const auto extraResult = extraRuntime.refreshArmiesAfterSpeedUpExpires(0);
    if (!expect(extraResult.status ==
                    game::SpeedUpExpiryArmyRefreshStatus::incomplete_native_army_snapshot,
                "31-row route capacity is not accepted as the exact native 30-row image")) return false;

    game::MapRouteRuntime partialRuntime(game::MapState{}, 30);
    const auto partialResult = partialRuntime.refreshArmiesAfterSpeedUpExpires(0);
    return expect(partialResult.status ==
                      game::SpeedUpExpiryArmyRefreshStatus::incomplete_native_army_snapshot
                      && partialResult.failedArmySlot == std::optional<std::size_t>{0},
                  "one unknown optional row is reported rather than silently skipped as empty");
}

bool testValidEmptyThirtyRowImageIsASuccessfulNoOp() {
    game::MapRouteRuntime runtime(game::MapState{}, game::kNativeArmyDataRecordCount);
    const auto snapshot = emptyNativeArmySnapshot();
    if (!expect(runtime.restoreNativeArmyDataSnapshot(snapshot),
                "known owner -1 records are imported for every native row")) return false;
    const auto result = runtime.refreshArmiesAfterSpeedUpExpires(2);
    game::NativeArmyDataSnapshot exported{};
    return expect(result.status == game::SpeedUpExpiryArmyRefreshStatus::success
                      && result.candidateCount == 0
                      && result.appliedCount == 0,
                  "complete empty native table is a valid no-candidate no-op")
        && expect(runtime.copyNativeArmyDataSnapshot(exported)
                      && exported == snapshot,
                  "empty rows preserve every raw word through import/export");
}

bool testNativeSequentialRefreshReportsTheFirstInvalidCandidate() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 2;
    map.bases[0].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map), game::kNativeArmyDataRecordCount);
    auto snapshot = emptyNativeArmySnapshot();
    snapshot[0] = makeArmyRow(0, 0, 11, 100, 300);
    snapshot[1] = makeArmyRow(0, 1, 12, 100, 300, 0, 4);
    if (!expect(runtime.restoreNativeArmyDataSnapshot(snapshot),
                "valid and invalid-chain candidates are imported with all 30 rows")) return false;

    const auto firstBefore = runtime.armyRecordRawWords(0);
    const auto secondBefore = runtime.armyRecordRawWords(1);
    if (!expect(firstBefore.has_value() && secondBefore.has_value(),
                "both raw army records must be readable")) return false;
    auto highBonus = *firstBefore;
    highBonus[8] = 300;
    highBonus[7] = 100;
    if (!expect(runtime.restoreArmyRecordRawWords(0, highBonus),
                "first candidate must have valid old route thresholds")) return false;

    const auto result = runtime.refreshArmiesAfterSpeedUpExpires(0);
    const auto firstAfter = runtime.armyRecordRawWords(0);
    const auto secondAfter = runtime.armyRecordRawWords(1);
    return expect(result.status ==
                      game::SpeedUpExpiryArmyRefreshStatus::army_speed_update_failed
                      && result.candidateCount == 2
                      && result.appliedCount == 1
                      && result.failedArmySlot == std::optional<std::size_t>{1},
                  "failed second SetArmySpeed call reports the exact slot and prior completion")
        && expect(firstAfter.has_value() && (*firstAfter)[8] != highBonus[8],
                  "preceding native-equivalent SetArmySpeed call remains applied")
        && expect(secondAfter == secondBefore,
                  "invalid second row is not partially mutated");
}

} // namespace

int main() {
    const bool passed =
        testExpiryRecalculatesOnlyTheExpiredOwnersMovingArmies()
        && testExpiryRejectsAnyIncompleteOrWrongSizedArmyTable()
        && testValidEmptyThirtyRowImageIsASuccessfulNoOp()
        && testNativeSequentialRefreshReportsTheFirstInvalidCandidate();
    if (!passed) return 1;
    std::cout << "[PASS] 4 SpeedUpExpiryArmyRefresh test groups\n";
}
