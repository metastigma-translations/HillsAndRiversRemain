#include "../../core/game/army_movement_progress.hpp"

#include <cstdint>
#include <iostream>
#include <string>

using namespace hills_and_rivers::game;

namespace {

bool expect(bool value, const std::string& message) {
    if (!value) std::cerr << "[FAIL] " << message << '\n';
    return value;
}

bool testDefaultInactiveSentinel() {
    const ArmyMovementProgress progress{};
    return expect(progress.rawValue() == -1 && !progress.active(),
                  "default ARMY_DATA +0x1C projection is inactive at -1");
}

bool testNewRouteResetsProgressToZero() {
    ArmyMovementProgress progress{77};
    progress.startNewRoute();
    return expect(progress.rawValue() == 0 && progress.active(),
                  "SetArmySpeed(true) route start resets progress to zero");
}

bool testInactiveEntryIsSkippedBeforeHoldGate() {
    ArmyMovementProgress progress{-1};
    const auto result = progress.applyBattleFuncCandidate(10, 5);
    return expect(result.status == ArmyProgressUpdateStatus::inactive
                      && result.previousValue == -1 && result.currentValue == -1,
                  "negative progress sentinel is skipped even with a positive Hold timer")
        && expect(progress.rawValue() == -1,
                  "inactive progress remains unchanged");
}

bool testPositiveHoldTimerSkipsOnlyProgressWrite() {
    ArmyMovementProgress progress{24};
    const auto result = progress.applyBattleFuncCandidate(31, 1);
    return expect(result.status == ArmyProgressUpdateStatus::held
                      && !result.changed(),
                  "positive STATE_DATA +0x3C[4] timer blocks the progress write")
        && expect(progress.rawValue() == 24,
                  "Hold leaves ARMY_DATA +0x1C unchanged");
}

bool testNonpositiveHoldTimerAppliesCandidate() {
    ArmyMovementProgress progress{24};
    const auto noHold = progress.applyBattleFuncCandidate(25, 0);
    const auto expired = progress.applyBattleFuncCandidate(29, -1);
    return expect(noHold.status == ArmyProgressUpdateStatus::updated
                      && noHold.currentValue == 25,
                  "zero Hold timer permits the computed candidate")
        && expect(expired.status == ArmyProgressUpdateStatus::updated
                      && expired.currentValue == 29,
                  "negative Hold timer also permits the computed candidate")
        && expect(progress.rawValue() == 29,
                  "last accepted candidate is retained");
}

bool testCandidateIsStoredWithoutRecomputingGeometry() {
    ArmyMovementProgress progress{};
    progress.startNewRoute();
    const auto result = progress.applyBattleFuncCandidate(1234, 0);
    return expect(result.status == ArmyProgressUpdateStatus::updated
                      && progress.rawValue() == 1234,
                  "projection stores caller-computed/clamped progress without inventing a speed formula");
}

bool testRawRestorePreservesSignedValue() {
    ArmyMovementProgress progress{};
    progress.restoreRawValue(-8);
    return expect(progress.rawValue() == -8 && !progress.active(),
                  "raw restore preserves a negative progress value exactly");
}

} // namespace

int main() {
    const bool passed =
        testDefaultInactiveSentinel()
        && testNewRouteResetsProgressToZero()
        && testInactiveEntryIsSkippedBeforeHoldGate()
        && testPositiveHoldTimerSkipsOnlyProgressWrite()
        && testNonpositiveHoldTimerAppliesCandidate()
        && testCandidateIsStoredWithoutRecomputingGeometry()
        && testRawRestorePreservesSignedValue();
    if (!passed) return 1;
    std::cout << "[PASS] 7 ArmyMovementProgress test groups\n";
    return 0;
}
