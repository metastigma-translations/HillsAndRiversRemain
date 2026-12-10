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

bool testNativeConstructorThresholdDefaults() {
    const ArmyMovementProgress progress{};
    return expect(progress.rawValue() == -1
                      && progress.progressLimit() == 0
                      && progress.segmentSpan() == 1,
                  "ARMY_DATA constructor defaults +0x1C/-0x20/+0x24 are preserved");
}

bool testThresholdWritesPreserveRawSignedValues() {
    ArmyMovementProgress progress{};
    progress.setRouteThresholds(840, 120);
    return expect(progress.progressLimit() == 840 && progress.segmentSpan() == 120,
                  "SetArmySpeed results are stored as supplied")
        && (progress.setRouteThresholds(-7, -3),
            expect(progress.progressLimit() == -7 && progress.segmentSpan() == -3,
                   "raw signed threshold values are not clamped"));
}

bool testNewRouteResetDoesNotInventThresholds() {
    ArmyMovementProgress progress{};
    progress.setRouteThresholds(900, 140);
    progress.restoreRawValue(500);
    progress.startNewRoute();
    return expect(progress.rawValue() == 0,
                  "new route resets only current progress to zero")
        && expect(progress.progressLimit() == 900 && progress.segmentSpan() == 140,
                  "threshold values remain separate caller-supplied route data");
}

bool testRawRestoreRoundTripsAllThreeWords() {
    ArmyMovementProgress progress{};
    progress.restoreRawValues(-2, 777, 88);
    return expect(progress.rawValue() == -2
                      && progress.progressLimit() == 777
                      && progress.segmentSpan() == 88,
                  "raw restore preserves progress and both route thresholds");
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
        testNativeConstructorThresholdDefaults()
        && testThresholdWritesPreserveRawSignedValues()
        && testNewRouteResetDoesNotInventThresholds()
        && testRawRestoreRoundTripsAllThreeWords()
        && testDefaultInactiveSentinel()
        && testNewRouteResetsProgressToZero()
        && testInactiveEntryIsSkippedBeforeHoldGate()
        && testPositiveHoldTimerSkipsOnlyProgressWrite()
        && testNonpositiveHoldTimerAppliesCandidate()
        && testCandidateIsStoredWithoutRecomputingGeometry()
        && testRawRestorePreservesSignedValue();
    if (!passed) return 1;
    std::cout << "[PASS] 11 ArmyMovementProgress test groups\n";
    return 0;
}
