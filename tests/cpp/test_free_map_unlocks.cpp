#include "../../core/progression/free_map_unlocks.hpp"

#include <iostream>
#include <string>

using hills_and_rivers::progression::MapFlags;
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

} // namespace

int main() {
    const bool passed =
        testPreservesOrdinaryAvailability()
        && testStaleLegacyStageBitsDoNotBypassProgression()
        && testFirstPairRequiresBothPreviousFreeMaps()
        && testEachPairRequiresTheImmediatelyPreviousPair()
        && testAllNinePairsUnlockAfterTheirPredecessorsAreCleared()
        && testMappingUsesActualMapIds()
        && testInputsAreNotMutated();

    if (!passed) {
        return 1;
    }

    std::cout << "[PASS] 7 Free Map progression tests\n";
    return 0;
}
