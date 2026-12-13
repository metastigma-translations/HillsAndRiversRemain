#include "../../core/game/override_map_runtime.hpp"

#include <array>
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

bool testScenarioTwentyNineAddsExactFirstChipAndRects() {
    game::OverrideMapRuntime runtime;
    const auto result = runtime.applyMapFill(29, 3, 1);
    const auto& chips = runtime.chips();
    return expect(result.status == game::OverrideMapRuntimeStatus::added
                      && result.stateChanged
                      && result.countBefore == 0
                      && result.countAfter == 1
                      && chips.size() == 1,
                  "scenario 29 inserts an accepted pair when it is absent")
        && expect(chips[0].key == std::array<std::int32_t, 2>{{3, 1}}
                      && chips[0].source.x == 16.0F
                      && chips[0].source.y == 176.0F
                      && chips[0].source.width == 96.0F
                      && chips[0].source.height == 320.0F
                      && chips[0].destination.x == 736.0F
                      && chips[0].destination.y == 352.0F
                      && chips[0].destination.width == 96.0F
                      && chips[0].destination.height == 320.0F,
                  "the pair maps to the native source and destination CGRect values");
}

bool testScenarioTwentyNineTogglesAnExistingChipOff() {
    game::OverrideMapRuntime runtime;
    (void)runtime.applyMapFill(29, 3, 7);
    const auto result = runtime.applyMapFill(29, 3, 7);
    return expect(result.status == game::OverrideMapRuntimeStatus::removed
                      && result.stateChanged
                      && result.countBefore == 1
                      && result.countAfter == 0
                      && runtime.chips().empty(),
                  "scenario 29 removes an existing matching key instead of duplicating it");
}

bool testScenarioTwentyNineRejectsUnlistedKey() {
    game::OverrideMapRuntime runtime;
    const auto result = runtime.applyMapFill(29, 8, 8);
    return expect(result.status == game::OverrideMapRuntimeStatus::unsupported_key
                      && !result.stateChanged
                      && runtime.chips().empty(),
                  "scenario 29 inserts only its four native key pairs");
}

bool testScenariosTwentyAndThirtyFiveEraseOnlyMatchingKeys() {
    game::OverrideMapRuntime runtime;
    (void)runtime.applyMapFill(29, 3, 1);
    (void)runtime.applyMapFill(29, 5, 4);
    const auto removed = runtime.applyMapFill(20, 3, 1);
    const auto absent = runtime.applyMapFill(35, 3, 1);
    return expect(removed.status == game::OverrideMapRuntimeStatus::removed
                      && removed.countAfter == 1
                      && runtime.chips()[0].key ==
                          std::array<std::int32_t, 2>{{5, 4}},
                  "scenario 20 erases the first matching record and leaves other keys")
        && expect(absent.status == game::OverrideMapRuntimeStatus::key_not_found
                      && !absent.stateChanged
                      && runtime.chips().size() == 1,
                  "scenario 35 treats a missing key as a no-op");
}

bool testScenarioTwentyNineNineClearsAllChips() {
    game::OverrideMapRuntime runtime;
    (void)runtime.applyMapFill(29, 3, 1);
    (void)runtime.applyMapFill(29, 1, 4);
    const auto result = runtime.applyMapFill(39, 0xFEu, 0xFDu);
    return expect(result.status == game::OverrideMapRuntimeStatus::cleared
                      && result.stateChanged
                      && result.countBefore == 2
                      && result.countAfter == 0
                      && runtime.chips().empty(),
                  "scenario 39 clears the whole overlay vector independently of the key pair");
}

bool testOtherScenariosDoNotMutateTheChipVector() {
    game::OverrideMapRuntime runtime;
    (void)runtime.applyMapFill(29, 3, 1);
    const auto result = runtime.applyMapFill(23, 3, 1);
    return expect(result.status == game::OverrideMapRuntimeStatus::unsupported_scenario
                      && !result.stateChanged
                      && runtime.chips().size() == 1,
                  "unrecognized scenario IDs leave OverrideMapChip state unchanged");
}

bool testSnapshotRoundTripPreservesAllChipFields() {
    game::OverrideMapRuntime source;
    (void)source.applyMapFill(29, 5, 4);
    const auto snapshot = source.snapshot();
    game::OverrideMapRuntime restored;
    restored.restoreSnapshot(snapshot);
    return expect(restored.chips().size() == 1
                      && restored.chips()[0].key ==
                          std::array<std::int32_t, 2>{{5, 4}}
                      && restored.chips()[0].source.x == 288.0F
                      && restored.chips()[0].source.y == 352.0F
                      && restored.chips()[0].source.width == 160.0F
                      && restored.chips()[0].source.height == 64.0F
                      && restored.chips()[0].destination.x == 960.0F
                      && restored.chips()[0].destination.y == 768.0F
                      && restored.chips()[0].destination.width == 160.0F
                      && restored.chips()[0].destination.height == 64.0F,
                  "OverrideMapRuntime snapshot preserves the 40-byte record projection");
}

} // namespace

int main() {
    const bool passed =
        testScenarioTwentyNineAddsExactFirstChipAndRects()
        && testScenarioTwentyNineTogglesAnExistingChipOff()
        && testScenarioTwentyNineRejectsUnlistedKey()
        && testScenariosTwentyAndThirtyFiveEraseOnlyMatchingKeys()
        && testScenarioTwentyNineNineClearsAllChips()
        && testOtherScenariosDoNotMutateTheChipVector()
        && testSnapshotRoundTripPreservesAllChipFields();
    if (!passed) return 1;
    std::cout << "[PASS] 7 OverrideMapRuntime test groups\n";
}
