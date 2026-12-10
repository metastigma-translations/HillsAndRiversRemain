#include "../../core/game/map_route_runtime.hpp"

#include <cstdint>
#include <iostream>
#include <optional>
#include <string>

using namespace hills_and_rivers;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\\n';
        return false;
    }
    return true;
}

bool configureMovingArmy(
    game::MapRouteRuntime& runtime,
    std::size_t slot,
    std::int32_t owner,
    std::int32_t source,
    std::int32_t target,
    std::int32_t progress,
    std::int32_t progressLimit,
    std::int32_t direction = 0,
    std::int32_t chain = 0) {
    if (!runtime.configureArmySlot(slot, owner, source)) return false;
    game::ArmyRouteState::RawWords words{{
        owner, -1, 25, source, direction, target, chain,
        progress, progressLimit, 50, -1, -1, 0, owner
    }};
    return runtime.restoreArmyRecordRawWords(slot, words);
}

bool testExpiryRecalculatesOnlyTheExpiredOwnersMovingArmies() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 2;
    map.bases[0].ownerStateIndex = 0;
    map.bases[1].baseTypeIndex = 2;
    map.bases[1].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map), 4);

    if (!expect(configureMovingArmy(runtime, 0, 0, 0, 11, 100, 300)
                    && configureMovingArmy(runtime, 1, 1, 2, 13, 100, 300)
                    && configureMovingArmy(runtime, 2, 0, 3, 14, -1, 300),
                "moving, other-owner and inactive army rows must configure")) {
        return false;
    }

    const auto speedBeforeExpiry = runtime.updateArmySpeed(0, 1, true);
    if (!expect(static_cast<bool>(speedBeforeExpiry)
                    && speedBeforeExpiry.effectiveSpeedParameter == 400,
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
                  "expiry visits only configured moving rows owned by the expired faction")
        && expect(refreshed.updates[0].effectiveSpeedParameter == 300,
                  "expiry recalculates using GetUpParam(owner,2) without the +200 bonus")
        && expect(refreshedArmy != nullptr
                      && refreshedArmy->movementProgress.progressLimit() < highBonusLimit
                      && refreshedArmy->movementProgress.rawValue() > 0,
                  "SetArmySpeed(false) lowers the threshold while preserving proportional progress")
        && expect(otherOwner != nullptr
                      && otherOwner->movementProgress.progressLimit() == otherOwnerLimit,
                  "another faction's moving army is left untouched")
        && expect(inactive != nullptr
                      && inactive->movementProgress.rawValue() == inactiveProgress,
                  "an inactive army row with negative progress is skipped");
}

bool testExpiryScansOnlyTheNativeThirtyArmyRows() {
    game::MapState map{};
    game::MapRouteRuntime runtime(std::move(map), 31);
    if (!expect(configureMovingArmy(runtime, 30, 0, 0, 1, 40, 200),
                "fixture can configure a row beyond native ARMY_DATA[0..29]")) {
        return false;
    }
    const auto before = runtime.armyRecordRawWords(30);
    const auto result = runtime.refreshArmiesAfterSpeedUpExpires(0);
    const auto after = runtime.armyRecordRawWords(30);
    return expect(static_cast<bool>(result)
                      && result.candidateCount == 0
                      && result.appliedCount == 0,
                  "the expiry scan is capped at native ARMY_DATA rows 0..29")
        && expect(before == after,
                  "rows beyond the native 30-record table are not modified");
}

bool testInvalidStateIsRejectedAndNoCandidatesIsASuccessfulNoOp() {
    game::MapState map{};
    game::MapRouteRuntime runtime(std::move(map), 2);
    const auto invalid = runtime.refreshArmiesAfterSpeedUpExpires(-1);
    const auto empty = runtime.refreshArmiesAfterSpeedUpExpires(2);
    return expect(invalid.status ==
                      game::SpeedUpExpiryArmyRefreshStatus::invalid_state_index,
                  "state indices outside 0..3 are rejected")
        && expect(empty.status == game::SpeedUpExpiryArmyRefreshStatus::success
                      && empty.candidateCount == 0
                      && empty.appliedCount == 0,
                  "valid state with no allocated moving armies is a successful no-op");
}

bool testNativeSequentialRefreshReportsTheFirstInvalidCandidate() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 2;
    map.bases[0].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map), 2);
    if (!expect(configureMovingArmy(runtime, 0, 0, 0, 11, 100, 300)
                    && configureMovingArmy(runtime, 1, 0, 1, 12, 100, 300,
                                           0, 4),
                "valid and invalid-chain army candidates must configure")) {
        return false;
    }

    const auto firstBefore = runtime.armyRecordRawWords(0);
    const auto secondBefore = runtime.armyRecordRawWords(1);
    if (!expect(firstBefore.has_value() && secondBefore.has_value(),
                "both raw army records must be readable")) {
        return false;
    }
    auto highBonus = *firstBefore;
    highBonus[8] = 300;
    highBonus[7] = 100;
    if (!expect(runtime.restoreArmyRecordRawWords(0, highBonus),
                "first candidate must have valid old route thresholds")) {
        return false;
    }
    const auto result = runtime.refreshArmiesAfterSpeedUpExpires(0);
    const auto firstAfter = runtime.armyRecordRawWords(0);
    const auto secondAfter = runtime.armyRecordRawWords(1);
    return expect(result.status ==
                      game::SpeedUpExpiryArmyRefreshStatus::army_speed_update_failed
                      && result.candidateCount == 2
                      && result.appliedCount == 1
                      && result.failedArmySlot == std::optional<std::size_t>{1},
                  "the failed second SetArmySpeed call reports the exact slot and prior completion")
        && expect(firstAfter.has_value()
                      && (*firstAfter)[8] != (*highBonus)[8],
                  "the preceding native-equivalent SetArmySpeed call remains applied")
        && expect(secondAfter == secondBefore,
                  "the invalid second row is not partially mutated");
}

} // namespace

int main() {
    const bool passed =
        testExpiryRecalculatesOnlyTheExpiredOwnersMovingArmies()
        && testExpiryScansOnlyTheNativeThirtyArmyRows()
        && testInvalidStateIsRejectedAndNoCandidatesIsASuccessfulNoOp()
        && testNativeSequentialRefreshReportsTheFirstInvalidCandidate();
    if (!passed) return 1;
    std::cout << "[PASS] 4 SpeedUpExpiryArmyRefresh test groups\\n";
}
