#include "../../core/game/native_free_map_stage_config.hpp"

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

bool testDefaultsMatchFreshFreeMapConstruction() {
    const auto ordinary = game::nativeDefaultFreeMapStageConfig(32u);
    const auto map11 = game::nativeDefaultFreeMapStageConfig(11u);
    const auto map18 = game::nativeDefaultFreeMapStageConfig(18u);
    const auto map31 = game::nativeDefaultFreeMapStageConfig(31u);
    return expect(ordinary.valid() && ordinary.difficultyIndex == 1 &&
                      ordinary.initialItemCount == 2,
                  "ordinary maps start at native difficulty index1 and two items")
        && expect(map11.initialItemCount == 0 && map18.initialItemCount == 3 &&
                      map31.initialItemCount == 0,
                  "TeamConfig FixCondition item-count overrides remain map-specific")
        && expect(map11.difficultyIndex == 1 && map18.difficultyIndex == 1 &&
                      map31.difficultyIndex == 1,
                  "the native default difficulty is retained for overridden maps");
}

bool testDifficultyUsesTheRuntimeValidatedNativeRange() {
    game::NativeFreeMapStageConfigSelection selection{1, 2};
    return expect(selection.adjustDifficulty(-1) && selection.difficultyIndex == 0,
                  "difficulty steps down to native index0")
        && expect(selection.adjustDifficulty(1) && selection.difficultyIndex == 1,
                  "difficulty steps back to native default index1")
        && expect(selection.adjustDifficulty(1) && selection.difficultyIndex == 2 &&
                      selection.adjustDifficulty(1) && selection.difficultyIndex == 3 &&
                      selection.adjustDifficulty(1) && selection.difficultyIndex == 4,
                  "difficulty reaches the last validated native index4")
        && expect(!selection.adjustDifficulty(1) && selection.difficultyIndex == 4,
                  "difficulty cannot exceed index4")
        && expect(selection.adjustDifficulty(-1) && selection.difficultyIndex == 3,
                  "difficulty can move back from its upper boundary");
}

bool testInitialItemCountUsesTheFiveSlotInventoryRange() {
    game::NativeFreeMapStageConfigSelection selection{1, 2};
    return expect(selection.adjustInitialItemCount(-1) &&
                      selection.initialItemCount == 1,
                  "initial item count can be reduced")
        && expect(selection.adjustInitialItemCount(-1) &&
                      selection.initialItemCount == 0,
                  "zero starting items is allowed")
        && expect(!selection.adjustInitialItemCount(-1) &&
                      selection.initialItemCount == 0,
                  "initial item count cannot become negative")
        && expect(selection.adjustInitialItemCount(1) &&
                      selection.initialItemCount == 1 &&
                      selection.adjustInitialItemCount(1) &&
                      selection.adjustInitialItemCount(1) &&
                      selection.adjustInitialItemCount(1) &&
                      selection.adjustInitialItemCount(1) &&
                      selection.initialItemCount == 5,
                  "initial item count can fill all five STATE_DATA slots")
        && expect(!selection.adjustInitialItemCount(1) &&
                      selection.initialItemCount == 5,
                  "initial item count cannot exceed the inventory capacity");
}

bool testInvalidLoadedValuesAreRejectedWithoutNormalization() {
    const game::NativeFreeMapStageConfigSelection badDifficulty{5, 2};
    const game::NativeFreeMapStageConfigSelection badCount{1, 6};
    const game::NativeFreeMapStageConfigSelection badNegative{-1, -1};
    return expect(!badDifficulty.valid(),
                  "out-of-range persisted difficulty is not silently clamped")
        && expect(!badCount.valid(),
                  "item count above native inventory capacity is rejected")
        && expect(!badNegative.valid(),
                  "negative configuration fields are rejected");
}

bool testZeroDeltaDoesNotMutateSelection() {
    game::NativeFreeMapStageConfigSelection selection{2, 4};
    return expect(!selection.adjustDifficulty(0) &&
                      !selection.adjustInitialItemCount(0) &&
                      selection.difficultyIndex == 2 &&
                      selection.initialItemCount == 4,
                  "zero adjustment leaves the staged settings unchanged");
}

} // namespace

int main() {
    const bool passed =
        testDefaultsMatchFreshFreeMapConstruction()
        && testDifficultyUsesTheRuntimeValidatedNativeRange()
        && testInitialItemCountUsesTheFiveSlotInventoryRange()
        && testInvalidLoadedValuesAreRejectedWithoutNormalization()
        && testZeroDeltaDoesNotMutateSelection();
    if (!passed) return 1;
    std::cout << "[PASS] 5 native Free Map StageConfig test groups\n";
}
