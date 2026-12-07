#include "../../core/progression/free_map_unlocks.hpp"

#include <iostream>
#include <string>

using hills_and_rivers::progression::MapFlags;
using hills_and_rivers::progression::kFreeMapCount;
using hills_and_rivers::progression::kFormerIapPairs;
using hills_and_rivers::progression::kPrerequisiteForFirstFormerIapPair;
using hills_and_rivers::progression::kVisualOrderToMapId;
using hills_and_rivers::progression::reconcileFreeMapAvailability;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

bool testPreservesOrdinaryAvailability() {
    MapFlags stored{};
    MapFlags firstClear{};
    stored[0] = true;
    stored[24] = true; // An ordinary map ID, not one of the former IAP pairs.

    const MapFlags result = reconcileFreeMapAvailability(stored, firstClear);

    return expect(result[0], "ordinary map availability must be preserved")
        && expect(result[24], "ordinary map availability must be preserved");
}

bool testStaleLegacyStageBitsDoNotBypassProgression() {
    MapFlags stored{};
    MapFlags firstClear{};
    stored.fill(true); // Legacy releasePurchaseMap() made all 18 entries true.

    const MapFlags result = reconcileFreeMapAvailability(stored, firstClear);

    for (const auto& pair : kFormerIapPairs) {
        if (!expect(!result[pair.first], "stale Stage bit must not unlock first map in pair")
            || !expect(!result[pair.second], "stale Stage bit must not unlock second map in pair")) {
            return false;
        }
    }
    return true;
}

bool testFirstPairRequiresBothPreviousFreeMaps() {
    MapFlags stored{};
    MapFlags firstClear{};

    firstClear[kPrerequisiteForFirstFormerIapPair.first] = true;
    MapFlags result = reconcileFreeMapAvailability(stored, firstClear);
    if (!expect(!result[kFormerIapPairs[0].first],
                "one cleared prerequisite must not unlock the first pair")) {
        return false;
    }

    firstClear[kPrerequisiteForFirstFormerIapPair.second] = true;
    result = reconcileFreeMapAvailability(stored, firstClear);
    return expect(result[kFormerIapPairs[0].first],
                  "both cleared prerequisites must unlock first map")
        && expect(result[kFormerIapPairs[0].second],
                  "both cleared prerequisites must unlock second map");
}

bool testEachPairRequiresTheImmediatelyPreviousPair() {
    MapFlags stored{};
    MapFlags firstClear{};
    firstClear[kPrerequisiteForFirstFormerIapPair.first] = true;
    firstClear[kPrerequisiteForFirstFormerIapPair.second] = true;

    MapFlags result = reconcileFreeMapAvailability(stored, firstClear);
    if (!expect(result[kFormerIapPairs[0].first], "pair 0 should be unlocked")
        || !expect(!result[kFormerIapPairs[1].first], "pair 1 must remain locked")) {
        return false;
    }

    for (std::size_t i = 0; i + 1 < kFormerIapPairs.size(); ++i) {
        firstClear[kFormerIapPairs[i].first] = true;
        result = reconcileFreeMapAvailability(stored, firstClear);
        if (!expect(!result[kFormerIapPairs[i + 1].first],
                    "one first-clear in the previous pair is insufficient")) {
            return false;
        }

        firstClear[kFormerIapPairs[i].second] = true;
        result = reconcileFreeMapAvailability(stored, firstClear);
        if (!expect(result[kFormerIapPairs[i + 1].first],
                    "completing the previous pair must unlock the next pair")
            || !expect(result[kFormerIapPairs[i + 1].second],
                       "both maps in the next pair must become playable")) {
            return false;
        }
    }
    return true;
}

bool testAllNinePairsUnlockAfterTheirPredecessorsAreCleared() {
    MapFlags stored{};
    MapFlags firstClear{};
    firstClear[kPrerequisiteForFirstFormerIapPair.first] = true;
    firstClear[kPrerequisiteForFirstFormerIapPair.second] = true;
    for (std::size_t i = 0; i + 1 < kFormerIapPairs.size(); ++i) {
        firstClear[kFormerIapPairs[i].first] = true;
        firstClear[kFormerIapPairs[i].second] = true;
    }

    const MapFlags result = reconcileFreeMapAvailability(stored, firstClear);
    for (const auto& pair : kFormerIapPairs) {
        if (!expect(result[pair.first], "all pairs should unlock after all prerequisites")
            || !expect(result[pair.second], "all pairs should unlock after all prerequisites")) {
            return false;
        }
    }
    return true;
}

bool testMappingUsesActualMapIds() {
    return expect(kVisualOrderToMapId[20] == 11, "visual position 20 maps to actual ID 11")
        && expect(kVisualOrderToMapId[21] == 29, "visual position 21 maps to actual ID 29")
        && expect(kVisualOrderToMapId[22] == 10, "visual position 22 maps to actual ID 10")
        && expect(kVisualOrderToMapId[39] == 18, "visual position 39 maps to actual ID 18")
        && expect(kFormerIapPairs[0].first == kVisualOrderToMapId[22],
                  "pair table must use actual IDs, not list positions");
}

bool testInputsAreNotMutated() {
    MapFlags stored{};
    MapFlags firstClear{};
    stored.fill(true);
    firstClear[11] = true;

    const MapFlags storedBefore = stored;
    const MapFlags firstClearBefore = firstClear;
    (void)reconcileFreeMapAvailability(stored, firstClear);

    return expect(stored == storedBefore, "stored availability input must not be mutated")
        && expect(firstClear == firstClearBefore, "achievement input must not be mutated");
}


bool testLegacySaveMigrationClearsStaleAvailabilityAndNotifications() {
    using hills_and_rivers::progression::FreeMapSaveState;
    using hills_and_rivers::progression::reconcileFreeMapSaveState;

    FreeMapSaveState state{};
    state.stageAvailable.fill(true);
    state.newStagePending.fill(true);

    reconcileFreeMapSaveState(state);

    for (const auto& pair : kFormerIapPairs) {
        if (!expect(!state.stageAvailable[pair.first],
                    "legacy bulk Stage bit must be cleared for unearned maps")
            || !expect(!state.stageAvailable[pair.second],
                       "legacy bulk Stage bit must be cleared for unearned maps")
            || !expect(!state.newStagePending[pair.first],
                       "stale NewStage notification must be cleared for locked maps")
            || !expect(!state.newStagePending[pair.second],
                       "stale NewStage notification must be cleared for locked maps")) {
            return false;
        }
    }

    return expect(state.stageAvailable[0],
                  "ordinary Stage entries must survive legacy migration")
        && expect(state.newStagePending[0],
                  "ordinary NewStage entries must survive legacy migration");
}

bool testMigrationPreservesAcknowledgedAndPendingNotifications() {
    using hills_and_rivers::progression::FreeMapSaveState;
    using hills_and_rivers::progression::reconcileFreeMapSaveState;

    FreeMapSaveState state{};
    state.firstClear[11] = true;
    state.firstClear[29] = true;
    state.newStagePending[kFormerIapPairs[0].first] = false;
    state.newStagePending[kFormerIapPairs[0].second] = true;

    reconcileFreeMapSaveState(state);

    return expect(state.stageAvailable[kFormerIapPairs[0].first],
                  "earned pair must be available after migration")
        && expect(state.stageAvailable[kFormerIapPairs[0].second],
                  "both maps in earned pair must be available after migration")
        && expect(!state.newStagePending[kFormerIapPairs[0].first],
                  "an acknowledged notification must remain acknowledged")
        && expect(state.newStagePending[kFormerIapPairs[0].second],
                  "an existing pending notification must be preserved");
}

bool testRecordingFinalPrerequisiteFirstClearNotifiesNewPair() {
    using hills_and_rivers::progression::FreeMapSaveState;
    using hills_and_rivers::progression::recordMapFirstClear;

    FreeMapSaveState state{};
    state.firstClear[kPrerequisiteForFirstFormerIapPair.first] = true;
    state.stageAvailable[kPrerequisiteForFirstFormerIapPair.first] = true;

    const auto delta = recordMapFirstClear(
        state, kPrerequisiteForFirstFormerIapPair.second);

    return expect(delta.firstClearRecorded,
                  "first clear must be recorded")
        && expect(delta.newlyUnlocked[kFormerIapPairs[0].first],
                  "first map in pair 0 must be reported newly unlocked")
        && expect(delta.newlyUnlocked[kFormerIapPairs[0].second],
                  "second map in pair 0 must be reported newly unlocked")
        && expect(state.stageAvailable[kFormerIapPairs[0].first],
                  "first map in pair 0 must be available")
        && expect(state.stageAvailable[kFormerIapPairs[0].second],
                  "second map in pair 0 must be available")
        && expect(state.newStagePending[kFormerIapPairs[0].first],
                  "first map in pair 0 must get a new-stage notification")
        && expect(state.newStagePending[kFormerIapPairs[0].second],
                  "second map in pair 0 must get a new-stage notification");
}

bool testRepeatedFirstClearDoesNotReannouncePair() {
    using hills_and_rivers::progression::FreeMapSaveState;
    using hills_and_rivers::progression::recordMapFirstClear;

    FreeMapSaveState state{};
    state.firstClear[11] = true;
    const auto first = recordMapFirstClear(state, 29);
    if (!expect(first.newlyUnlocked[10], "initial transition must unlock map 10")) {
        return false;
    }

    state.newStagePending[10] = false; // Player has acknowledged the notification.
    const auto repeated = recordMapFirstClear(state, 29);

    return expect(!repeated.firstClearRecorded,
                  "replaying a first-cleared map must not record a new first clear")
        && expect(!repeated.newlyUnlocked[10],
                  "replaying must not produce another unlock event")
        && expect(!state.newStagePending[10],
                  "replaying must not reissue an acknowledged notification");
}

bool testEachCompletedFormerIapPairNotifiesOnlyTheNextPair() {
    using hills_and_rivers::progression::FreeMapSaveState;
    using hills_and_rivers::progression::recordMapFirstClear;

    FreeMapSaveState state{};
    state.firstClear[11] = true;
    const auto firstUnlock = recordMapFirstClear(state, 29);
    if (!expect(firstUnlock.newlyUnlocked[10] && firstUnlock.newlyUnlocked[31],
                "ordinary prerequisite pair must unlock former-IAP pair 0")) {
        return false;
    }

    for (std::size_t i = 0; i + 1 < kFormerIapPairs.size(); ++i) {
        const auto firstMember = recordMapFirstClear(state, kFormerIapPairs[i].first);
        if (!expect(firstMember.firstClearRecorded,
                    "first member's first-clear must be recorded")
            || !expect(!firstMember.newlyUnlocked[kFormerIapPairs[i + 1].first],
                       "one cleared member must not unlock the next pair")) {
            return false;
        }

        const auto secondMember = recordMapFirstClear(state, kFormerIapPairs[i].second);
        if (!expect(secondMember.firstClearRecorded,
                    "second member's first-clear must be recorded")
            || !expect(secondMember.newlyUnlocked[kFormerIapPairs[i + 1].first],
                       "completed pair must unlock the next pair's first map")
            || !expect(secondMember.newlyUnlocked[kFormerIapPairs[i + 1].second],
                       "completed pair must unlock the next pair's second map")) {
            return false;
        }

        for (std::size_t earlier = 0; earlier <= i; ++earlier) {
            if (!expect(!secondMember.newlyUnlocked[kFormerIapPairs[earlier].first],
                        "unlock event must not re-notify an earlier pair")) {
                return false;
            }
        }
    }
    return true;
}

bool testInvalidFirstClearDoesNotMutateState() {
    using hills_and_rivers::progression::FreeMapSaveState;
    using hills_and_rivers::progression::recordMapFirstClear;

    FreeMapSaveState state{};
    state.stageAvailable.fill(true);
    const FreeMapSaveState before = state;

    const auto delta = recordMapFirstClear(state, kFreeMapCount);

    return expect(!delta.firstClearRecorded, "out-of-range map ID must be rejected")
        && expect(state.stageAvailable == before.stageAvailable,
                  "invalid map ID must not mutate Stage")
        && expect(state.firstClear == before.firstClear,
                  "invalid map ID must not mutate achievements")
        && expect(state.newStagePending == before.newStagePending,
                  "invalid map ID must not mutate NewStage");
}

} // namespace

int main() {
    const bool passed =
        testPreservesOrdinaryAvailability()
        && testStaleLegacyStageBitsDoNotBypassProgression()
        && testFirstPairRequiresBothPreviousFreeMaps()
        && testEachPairRequiresTheImmediatelyPreviousPair()
        && testAllNinePairsUnlockAfterTheirPredecessorsAreCleared()
        && testMappingUsesActualMapIds()
        && testInputsAreNotMutated()
        && testLegacySaveMigrationClearsStaleAvailabilityAndNotifications()
        && testMigrationPreservesAcknowledgedAndPendingNotifications()
        && testRecordingFinalPrerequisiteFirstClearNotifiesNewPair()
        && testRepeatedFirstClearDoesNotReannouncePair()
        && testEachCompletedFormerIapPairNotifiesOnlyTheNextPair()
        && testInvalidFirstClearDoesNotMutateState();

    if (!passed) {
        return 1;
    }

    std::cout << "[PASS] 13 Free Map progression tests\n";
    return 0;
}
