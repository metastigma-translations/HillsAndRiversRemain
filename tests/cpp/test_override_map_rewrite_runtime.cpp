#include "../../core/game/override_map_rewrite_runtime.hpp"
#include "../../core/game/override_map_runtime.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <string>

using namespace hills_and_rivers;

namespace {

bool expect(bool value, const std::string& message) {
    if (!value) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

bool testSelectorNineAddsExactChipToSecondVectorOnly() {
    game::OverrideMapRewriteRuntime rewrite;
    game::OverrideMapRuntime mapFill;
    (void)mapFill.applyMapFill(29, 3, 1);

    const auto result = rewrite.applyTwoArgument(9, 9, 4);
    return expect(
        result.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && result.stateChanged
            && result.countBefore == 0u
            && result.countAfter == 1u
            && result.destination ==
                game::OverrideMapLiveVectorOwner::second_at_a3ec
            && rewrite.firstVector().empty()
            && rewrite.secondVector().size() == 1u
            && rewrite.secondVector()[0].key ==
                std::array<std::int32_t, 2>{{9, 4}}
            && rewrite.secondVector()[0].source.x == 16.0F
            && rewrite.secondVector()[0].source.y == 16.0F
            && rewrite.secondVector()[0].source.width == 96.0F
            && rewrite.secondVector()[0].source.height == 192.0F
            && rewrite.secondVector()[0].destination.x == 1696.0F
            && rewrite.secondVector()[0].destination.y == 672.0F
            && rewrite.secondVector()[0].destination.width == 96.0F
            && rewrite.secondVector()[0].destination.height == 192.0F
            && mapFill.chips().size() == 1u
            && mapFill.chips()[0].key ==
                std::array<std::int32_t, 2>{{3, 1}},
        "selector 9 creates the native 40-byte chip in +A3EC without touching the mapFill +A3E0 owner");
}


bool testSelectorNinePairsPopulateIndependentSecondVectorRecords() {
    game::OverrideMapRewriteRuntime runtime;
    const auto first = runtime.applyTwoArgument(9, 9, 4);
    const auto second = runtime.applyTwoArgument(9, 0, 2);
    const auto third = runtime.applyTwoArgument(9, 0, 9);
    const auto fourth = runtime.applyTwoArgument(9, 1, 7);
    const auto fifth = runtime.applyTwoArgument(9, 6, 9);
    const auto sixth = runtime.applyTwoArgument(9, 7, 9);
    return expect(
        first.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && second.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && third.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && fourth.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && fifth.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && sixth.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && first.destination ==
                game::OverrideMapLiveVectorOwner::second_at_a3ec
            && second.destination ==
                game::OverrideMapLiveVectorOwner::second_at_a3ec
            && runtime.firstVector().empty()
            && runtime.secondVector().size() == 6u
            && sixth.destination ==
                game::OverrideMapLiveVectorOwner::second_at_a3ec
            && fifth.destination ==
                game::OverrideMapLiveVectorOwner::second_at_a3ec
            && fourth.destination ==
                game::OverrideMapLiveVectorOwner::second_at_a3ec
            && third.destination ==
                game::OverrideMapLiveVectorOwner::second_at_a3ec
            && runtime.secondVector()[0].key ==
                std::array<std::int32_t, 2>{{9, 4}}
            && runtime.secondVector()[1].key ==
                std::array<std::int32_t, 2>{{0, 2}}
            && runtime.secondVector()[1].source.x == 16.0F
            && runtime.secondVector()[1].source.y == 304.0F
            && runtime.secondVector()[1].destination.x == 256.0F
            && runtime.secondVector()[1].destination.y == 384.0F
            && runtime.secondVector()[2].key ==
                std::array<std::int32_t, 2>{{0, 9}}
            && runtime.secondVector()[2].source.x == 304.0F
            && runtime.secondVector()[2].source.y == 144.0F
            && runtime.secondVector()[2].destination.x == 256.0F
            && runtime.secondVector()[2].destination.y == 1216.0F
            && runtime.secondVector()[3].key ==
                std::array<std::int32_t, 2>{{1, 7}}
            && runtime.secondVector()[3].source.x == 32.0F
            && runtime.secondVector()[3].source.y == 32.0F
            && runtime.secondVector()[3].destination.x == 416.0F
            && runtime.secondVector()[3].destination.y == 960.0F
            && runtime.secondVector()[4].key ==
                std::array<std::int32_t, 2>{{6, 9}}
            && runtime.secondVector()[4].source.x == 320.0F
            && runtime.secondVector()[4].source.y == 32.0F
            && runtime.secondVector()[4].destination.x == 1216.0F
            && runtime.secondVector()[4].destination.y == 1248.0F
            && runtime.secondVector()[5].key ==
                std::array<std::int32_t, 2>{{7, 9}}
            && runtime.secondVector()[5].source.x == 240.0F
            && runtime.secondVector()[5].source.y == 16.0F
            && runtime.secondVector()[5].destination.x == 1216.0F
            && runtime.secondVector()[5].destination.y == 1472.0F,
        "both confirmed selector-9 key pairs append their distinct chips in order to the second vector");
}


bool testSeparateRewriteSnapshotRoundTripsBothVectors() {
    game::OverrideMapRewriteRuntime source;
    (void)source.applyTwoArgument(9, 9, 4);
    auto snapshot = source.snapshot();
    snapshot.firstVector.push_back(game::OverrideMapChipRecord{
        {{7, 7}}, {1, 2, 3, 4}, {5, 6, 7, 8}
    });

    game::OverrideMapRewriteRuntime restored;
    restored.restoreSnapshot(snapshot);
    return expect(
        restored.firstVector().size() == 1u
            && restored.secondVector().size() == 1u
            && restored.firstVector()[0].key ==
                std::array<std::int32_t, 2>{{7, 7}}
            && restored.secondVector()[0].key ==
                std::array<std::int32_t, 2>{{9, 4}}
            && restored.secondVector()[0].source.x == 16.0F
            && restored.secondVector()[0].destination.x == 1696.0F,
        "mapReWrite first/second vector snapshots preserve independent 40-byte records");
}

bool testTextureAndFourArgumentBranchesDoNotMutateChipVectors() {
    game::OverrideMapRewriteRuntime runtime;
    const auto selectorFive = runtime.applyTwoArgument(5, 8, 8);
    const auto selectorSeven = runtime.applyTwoArgument(7, -2, 7);
    const auto selectorTwentyThree = runtime.applyTwoArgument(23, 3, 1);

    return expect(
        selectorFive.status ==
            game::OverrideMapRewriteRuntimeStatus::texture_request_required
            && selectorFive.textureRequest.has_value()
            && selectorSeven.status ==
                game::OverrideMapRewriteRuntimeStatus::texture_request_required
            && selectorSeven.textureRequest.has_value()
            && selectorTwentyThree.status ==
                game::OverrideMapRewriteRuntimeStatus::four_argument_path_required
            && runtime.firstVector().empty()
            && runtime.secondVector().empty(),
        "texture loader and four-argument special-map effects remain external owners");
}

bool testOtherSelectorNinePairRemainsUnsupportedWithoutMutation() {
    game::OverrideMapRewriteRuntime runtime;
    const auto result = runtime.applyTwoArgument(9, 3, 3);
    return expect(
        result.status ==
            game::OverrideMapRewriteRuntimeStatus::scenario_effect_not_projected
            && !result.stateChanged
            && runtime.firstVector().empty()
            && runtime.secondVector().empty(),
        "unaccepted selector-9 pair (3,3) does not inherit a neighboring chip");
}

} // namespace

int main() {
    const bool success =
        testSelectorNineAddsExactChipToSecondVectorOnly()
        && testSelectorNinePairsPopulateIndependentSecondVectorRecords()
        && testSeparateRewriteSnapshotRoundTripsBothVectors()
        && testTextureAndFourArgumentBranchesDoNotMutateChipVectors()
        && testOtherSelectorNinePairRemainsUnsupportedWithoutMutation();
    if (success) {
        std::cout << "[PASS] 6 OverrideMapRewriteRuntime test groups\n";
        return 0;
    }
    return 1;
}
