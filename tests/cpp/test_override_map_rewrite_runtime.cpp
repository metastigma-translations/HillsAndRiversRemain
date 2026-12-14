#include "../../core/game/override_map_rewrite_runtime.hpp"
#include "../../core/game/override_map_rewrite_four_argument_projection.hpp"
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

bool testSelectorEighteenInsertsFirstVectorChipWhenKeyIsMissing() {
    game::OverrideMapRewriteRuntime runtime;
    auto initial = runtime.snapshot();
    initial.firstVector.push_back(game::OverrideMapChipRecord{
        {{2, 2}}, {1.0F, 2.0F, 3.0F, 4.0F}, {5.0F, 6.0F, 7.0F, 8.0F}
    });
    initial.secondVector.push_back(game::OverrideMapChipRecord{
        {{9, 9}}, {9.0F, 8.0F, 7.0F, 6.0F}, {5.0F, 4.0F, 3.0F, 2.0F}
    });
    runtime.restoreSnapshot(initial);

    const auto result = runtime.applyTwoArgument(18, 6, 1);
    return expect(
        result.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && result.projectionStatus ==
                game::OverrideMapRewriteProjectionStatus::chip_toggle_projection
            && result.destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && result.countBefore == 1u
            && result.countAfter == 2u
            && result.stateChanged
            && runtime.firstVector().size() == 2u
            && runtime.firstVector()[0].key ==
                std::array<std::int32_t, 2>{{2, 2}}
            && runtime.firstVector()[1].key ==
                std::array<std::int32_t, 2>{{6, 1}}
            && runtime.firstVector()[1].source.width == 352.0F
            && runtime.firstVector()[1].destination.x == 768.0F
            && runtime.firstVector()[1].destination.y == 320.0F
            && runtime.secondVector().size() == 1u
            && runtime.secondVector()[0].key ==
                std::array<std::int32_t, 2>{{9, 9}},
        "selector 18 inserts the exact missing (6,1) chip into +0xA3E0 only");
}

bool testSelectorEighteenErasesOnlyFirstMatchingFirstVectorRecord() {
    game::OverrideMapRewriteRuntime runtime;
    auto initial = runtime.snapshot();
    const game::OverrideMapChipRecord firstMatch{
        {{6, 1}}, {10.0F, 11.0F, 12.0F, 13.0F}, {14.0F, 15.0F, 16.0F, 17.0F}
    };
    const game::OverrideMapChipRecord secondMatch{
        {{6, 1}}, {20.0F, 21.0F, 22.0F, 23.0F}, {24.0F, 25.0F, 26.0F, 27.0F}
    };
    initial.firstVector = {
        {{2, 2}, {1.0F, 1.0F, 1.0F, 1.0F}, {2.0F, 2.0F, 2.0F, 2.0F}},
        firstMatch,
        secondMatch
    };
    initial.secondVector.push_back(game::OverrideMapChipRecord{
        {{6, 1}}, {30.0F, 31.0F, 32.0F, 33.0F}, {34.0F, 35.0F, 36.0F, 37.0F}
    });
    runtime.restoreSnapshot(initial);

    const auto result = runtime.applyTwoArgument(18, 6, 1);
    return expect(
        result.status == game::OverrideMapRewriteRuntimeStatus::chip_removed
            && result.projectionStatus ==
                game::OverrideMapRewriteProjectionStatus::chip_toggle_projection
            && result.destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && result.affectedRecord.has_value()
            && result.affectedRecord->source.x == firstMatch.source.x
            && result.affectedRecord->destination.y == firstMatch.destination.y
            && result.countBefore == 3u
            && result.countAfter == 2u
            && result.stateChanged
            && runtime.firstVector().size() == 2u
            && runtime.firstVector()[0].key ==
                std::array<std::int32_t, 2>{{2, 2}}
            && runtime.firstVector()[1].key ==
                std::array<std::int32_t, 2>{{6, 1}}
            && runtime.firstVector()[1].source.x == secondMatch.source.x
            && runtime.firstVector()[1].destination.y == secondMatch.destination.y
            && runtime.secondVector().size() == 1u
            && runtime.secondVector()[0].key ==
                std::array<std::int32_t, 2>{{6, 1}}
            && runtime.secondVector()[0].source.x == 30.0F,
        "selector 18 mem_find/erase removes only the first matching first-vector record");
}

bool testSelectorEighteenWrongPairMissingDoesNotMutateEitherVector() {
    game::OverrideMapRewriteRuntime runtime;
    const auto result = runtime.applyTwoArgument(18, 2, 3);
    return expect(
        result.status == game::OverrideMapRewriteRuntimeStatus::key_not_found
            && result.projectionStatus ==
                game::OverrideMapRewriteProjectionStatus::chip_toggle_projection
            && !result.stateChanged
            && result.countBefore == 0u
            && result.countAfter == 0u
            && runtime.firstVector().empty()
            && runtime.secondVector().empty(),
        "selector 18 searches the supplied pair but does not insert an unsupported pair when missing");
}

bool testSelectorEighteenExistingUnsupportedPairStillErasesFirstVectorMatch() {
    game::OverrideMapRewriteRuntime runtime;
    auto initial = runtime.snapshot();
    initial.firstVector.push_back(game::OverrideMapChipRecord{
        {{2, 3}}, {11.0F, 12.0F, 13.0F, 14.0F}, {15.0F, 16.0F, 17.0F, 18.0F}
    });
    initial.firstVector.push_back(game::OverrideMapChipRecord{
        {{8, 8}}, {1.0F, 1.0F, 1.0F, 1.0F}, {2.0F, 2.0F, 2.0F, 2.0F}
    });
    initial.secondVector.push_back(game::OverrideMapChipRecord{
        {{2, 3}}, {21.0F, 22.0F, 23.0F, 24.0F}, {25.0F, 26.0F, 27.0F, 28.0F}
    });
    runtime.restoreSnapshot(initial);

    const auto result = runtime.applyTwoArgument(18, 2, 3);
    return expect(
        result.status == game::OverrideMapRewriteRuntimeStatus::chip_removed
            && result.projectionStatus ==
                game::OverrideMapRewriteProjectionStatus::chip_toggle_projection
            && result.destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && result.affectedRecord.has_value()
            && result.affectedRecord->source.x == 11.0F
            && result.affectedRecord->destination.y == 16.0F
            && result.countBefore == 2u
            && result.countAfter == 1u
            && result.stateChanged
            && runtime.firstVector().size() == 1u
            && runtime.firstVector()[0].key ==
                std::array<std::int32_t, 2>{{8, 8}}
            && runtime.secondVector().size() == 1u
            && runtime.secondVector()[0].key ==
                std::array<std::int32_t, 2>{{2, 3}}
            && runtime.secondVector()[0].source.x == 21.0F,
        "native lookup precedes the insertion-key gate, so an existing unsupported key is still erased");
}


bool testSelectorNineteenAddsBothExactRecordsToFirstVectorOnly() {
    game::OverrideMapRewriteRuntime runtime;
    const auto first = runtime.applyTwoArgument(19, 7, 1);
    const auto second = runtime.applyTwoArgument(19, 8, 1);
    return expect(
        first.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && first.projectionStatus ==
                game::OverrideMapRewriteProjectionStatus::chip_toggle_projection
            && first.destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && first.countBefore == 0u && first.countAfter == 1u
            && second.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && second.destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && second.countBefore == 1u && second.countAfter == 2u
            && runtime.firstVector().size() == 2u
            && runtime.secondVector().empty()
            && runtime.firstVector()[0].key ==
                std::array<std::int32_t, 2>{{7, 1}}
            && runtime.firstVector()[0].source.x == 0.0F
            && runtime.firstVector()[0].source.y == 0.0F
            && runtime.firstVector()[0].source.width == 96.0F
            && runtime.firstVector()[0].source.height == 480.0F
            && runtime.firstVector()[0].destination.x == 1376.0F
            && runtime.firstVector()[0].destination.y == 352.0F
            && runtime.firstVector()[0].destination.width == 96.0F
            && runtime.firstVector()[0].destination.height == 480.0F
            && runtime.firstVector()[1].key ==
                std::array<std::int32_t, 2>{{8, 1}}
            && runtime.firstVector()[1].source.x == 96.0F
            && runtime.firstVector()[1].source.y == 0.0F
            && runtime.firstVector()[1].source.width == 96.0F
            && runtime.firstVector()[1].source.height == 192.0F
            && runtime.firstVector()[1].destination.x == 1536.0F
            && runtime.firstVector()[1].destination.y == 224.0F
            && runtime.firstVector()[1].destination.width == 96.0F
            && runtime.firstVector()[1].destination.height == 192.0F,
        "selector 19 inserts distinct (7,1)/(8,1) records into first vector +0xA3E0 only");
}

bool testSelectorNineteenErasesOnlyFirstMatchingFirstVectorRecord() {
    game::OverrideMapRewriteRuntime runtime;
    auto initial = runtime.snapshot();
    const game::OverrideMapChipRecord firstMatch{
        {{7, 1}}, {10.0F, 11.0F, 12.0F, 13.0F}, {14.0F, 15.0F, 16.0F, 17.0F}
    };
    const game::OverrideMapChipRecord secondMatch{
        {{7, 1}}, {20.0F, 21.0F, 22.0F, 23.0F}, {24.0F, 25.0F, 26.0F, 27.0F}
    };
    initial.firstVector = {
        {{4, 4}, {1.0F, 1.0F, 1.0F, 1.0F}, {2.0F, 2.0F, 2.0F, 2.0F}},
        firstMatch,
        secondMatch
    };
    initial.secondVector.push_back(game::OverrideMapChipRecord{
        {{7, 1}}, {30.0F, 31.0F, 32.0F, 33.0F}, {34.0F, 35.0F, 36.0F, 37.0F}
    });
    runtime.restoreSnapshot(initial);

    const auto result = runtime.applyTwoArgument(19, 7, 1);
    return expect(
        result.status == game::OverrideMapRewriteRuntimeStatus::chip_removed
            && result.projectionStatus ==
                game::OverrideMapRewriteProjectionStatus::chip_toggle_projection
            && result.destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && result.affectedRecord.has_value()
            && result.affectedRecord->source.x == firstMatch.source.x
            && result.affectedRecord->destination.y == firstMatch.destination.y
            && result.countBefore == 3u && result.countAfter == 2u
            && result.stateChanged
            && runtime.firstVector().size() == 2u
            && runtime.firstVector()[0].key ==
                std::array<std::int32_t, 2>{{4, 4}}
            && runtime.firstVector()[1].key ==
                std::array<std::int32_t, 2>{{7, 1}}
            && runtime.firstVector()[1].source.x == secondMatch.source.x
            && runtime.firstVector()[1].destination.y == secondMatch.destination.y
            && runtime.secondVector().size() == 1u
            && runtime.secondVector()[0].key ==
                std::array<std::int32_t, 2>{{7, 1}},
        "selector 19 mem_find/erase removes only the first matching first-vector record");
}

bool testSelectorNineteenExistingUnsupportedPairStillErasesFirstVectorMatch() {
    game::OverrideMapRewriteRuntime runtime;
    auto initial = runtime.snapshot();
    initial.firstVector.push_back(game::OverrideMapChipRecord{
        {{4, 4}}, {41.0F, 42.0F, 43.0F, 44.0F}, {45.0F, 46.0F, 47.0F, 48.0F}
    });
    initial.secondVector.push_back(game::OverrideMapChipRecord{
        {{4, 4}}, {51.0F, 52.0F, 53.0F, 54.0F}, {55.0F, 56.0F, 57.0F, 58.0F}
    });
    runtime.restoreSnapshot(initial);

    const auto result = runtime.applyTwoArgument(19, 4, 4);
    return expect(
        result.status == game::OverrideMapRewriteRuntimeStatus::chip_removed
            && result.destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && result.countBefore == 1u && result.countAfter == 0u
            && result.stateChanged
            && runtime.firstVector().empty()
            && runtime.secondVector().size() == 1u
            && runtime.secondVector()[0].key ==
                std::array<std::int32_t, 2>{{4, 4}},
        "selector 19 removes an existing unsupported key before applying the insertion whitelist");
}

bool testSelectorNineteenMissingUnsupportedPairDoesNotMutateEitherVector() {
    game::OverrideMapRewriteRuntime runtime;
    const auto result = runtime.applyTwoArgument(19, 4, 4);
    return expect(
        result.status == game::OverrideMapRewriteRuntimeStatus::key_not_found
            && result.projectionStatus ==
                game::OverrideMapRewriteProjectionStatus::chip_toggle_projection
            && !result.stateChanged
            && result.countBefore == 0u && result.countAfter == 0u
            && runtime.firstVector().empty()
            && runtime.secondVector().empty(),
        "selector 19 does not insert an unsupported pair when first-vector lookup misses");
}


bool testSelectorTwentyOneAppendsAllFiveIndependentRecordsToFirstVector() {
    game::OverrideMapRewriteRuntime runtime;
    const auto pair20 = runtime.applyTwoArgument(21, 2, 0);
    const auto pair02 = runtime.applyTwoArgument(21, 0, 2);
    const auto pair14 = runtime.applyTwoArgument(21, 1, 4);
    const auto pair24 = runtime.applyTwoArgument(21, 2, 4);
    const auto pair41 = runtime.applyTwoArgument(21, 4, 1);
    const auto repeated = runtime.applyTwoArgument(21, 2, 0);
    const auto& records = runtime.firstVector();
    return expect(
        pair20.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && pair20.destination == game::OverrideMapLiveVectorOwner::first_at_a3e0
            && pair20.countBefore == 0u && pair20.countAfter == 1u
            && pair02.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && pair02.destination == game::OverrideMapLiveVectorOwner::first_at_a3e0
            && pair02.countBefore == 1u && pair02.countAfter == 2u
            && pair14.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && pair14.destination == game::OverrideMapLiveVectorOwner::first_at_a3e0
            && pair14.countBefore == 2u && pair14.countAfter == 3u
            && pair24.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && pair24.destination == game::OverrideMapLiveVectorOwner::first_at_a3e0
            && pair24.countBefore == 3u && pair24.countAfter == 4u
            && pair41.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && pair41.destination == game::OverrideMapLiveVectorOwner::first_at_a3e0
            && pair41.countBefore == 4u && pair41.countAfter == 5u
            && repeated.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && repeated.countBefore == 5u && repeated.countAfter == 6u
            && records.size() == 6u
            && runtime.secondVector().empty()
            && records[0].key == std::array<std::int32_t, 2>{{2, 0}}
            && records[0].source.x == 0.0F && records[0].source.y == 0.0F
            && records[0].source.width == 96.0F && records[0].source.height == 224.0F
            && records[0].destination.x == 576.0F && records[0].destination.y == 256.0F
            && records[0].destination.width == 96.0F && records[0].destination.height == 224.0F
            && records[1].key == std::array<std::int32_t, 2>{{0, 2}}
            && records[1].source.x == 96.0F && records[1].source.y == 0.0F
            && records[1].source.width == 256.0F && records[1].source.height == 96.0F
            && records[1].destination.x == 320.0F && records[1].destination.y == 480.0F
            && records[1].destination.width == 256.0F && records[1].destination.height == 96.0F
            && records[2].key == std::array<std::int32_t, 2>{{1, 4}}
            && records[2].source.x == 96.0F && records[2].source.y == 96.0F
            && records[2].source.width == 96.0F && records[2].source.height == 128.0F
            && records[2].destination.x == 416.0F && records[2].destination.y == 672.0F
            && records[2].destination.width == 96.0F && records[2].destination.height == 128.0F
            && records[3].key == std::array<std::int32_t, 2>{{2, 4}}
            && records[3].source.x == 192.0F && records[3].source.y == 96.0F
            && records[3].source.width == 96.0F && records[3].source.height == 128.0F
            && records[3].destination.x == 576.0F && records[3].destination.y == 672.0F
            && records[3].destination.width == 96.0F && records[3].destination.height == 128.0F
            && records[4].key == std::array<std::int32_t, 2>{{4, 1}}
            && records[4].source.x == 384.0F && records[4].source.y == 0.0F
            && records[4].source.width == 128.0F && records[4].source.height == 96.0F
            && records[4].destination.x == 800.0F && records[4].destination.y == 320.0F
            && records[4].destination.width == 128.0F && records[4].destination.height == 96.0F
            && records[5].key == std::array<std::int32_t, 2>{{2, 0}}
            && records[5].source.x == records[0].source.x
            && records[5].destination.x == records[0].destination.x,
        "selector 21 appends all five independent records to +0xA3E0 and repeated keys do not toggle");
}

bool testSelectorTwentyOneUnsupportedPairDoesNotMutateEitherVector() {
    game::OverrideMapRewriteRuntime runtime;
    const auto result = runtime.applyTwoArgument(21, 3, 3);
    return expect(
        result.status ==
            game::OverrideMapRewriteRuntimeStatus::scenario_effect_not_projected
            && !result.stateChanged
            && runtime.firstVector().empty()
            && runtime.secondVector().empty(),
        "selector 21 unsupported pair (3,3) leaves both OverrideMap vectors unchanged");
}

bool testSelectorTwentyThreeHorizontalInsertOnlyIfMissingAndEraseOnlyIfFound() {
    game::OverrideMapRewriteRuntime runtime;
    const auto inserted = runtime.applyFourArgument(2, 1, 3, false);
    const auto duplicate = runtime.applyFourArgument(2, 1, 3, false);
    const auto erased = runtime.applyFourArgument(2, 1, 3, true);
    const auto absent = runtime.applyFourArgument(2, 1, 3, true);
    return expect(
        inserted.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && inserted.destination == game::OverrideMapLiveVectorOwner::first_at_a3e0
            && inserted.countBefore == 0u && inserted.countAfter == 1u
            && duplicate.status == game::OverrideMapRewriteRuntimeStatus::key_already_present
            && !duplicate.stateChanged && duplicate.countBefore == 1u && duplicate.countAfter == 1u
            && erased.status == game::OverrideMapRewriteRuntimeStatus::chip_removed
            && erased.countBefore == 1u && erased.countAfter == 0u
            && absent.status == game::OverrideMapRewriteRuntimeStatus::key_not_found
            && !absent.stateChanged
            && runtime.firstVector().empty() && runtime.secondVector().empty(),
        "selector 23 horizontal false inserts only on a miss; true erases only on a hit");
}

bool testSelectorTwentyThreeVerticalUsesSecondVectorAndSameKeyIsIndependent() {
    game::OverrideMapRewriteRuntime runtime;
    const auto horizontal = runtime.applyFourArgument(0, 0, 3, false);
    const auto vertical = runtime.applyFourArgument(0, 0, 1, false);
    const auto eraseVertical = runtime.applyFourArgument(0, 0, 1, true);
    return expect(
        horizontal.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && horizontal.destination == game::OverrideMapLiveVectorOwner::first_at_a3e0
            && vertical.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && vertical.destination == game::OverrideMapLiveVectorOwner::second_at_a3ec
            && vertical.countBefore == 0u && vertical.countAfter == 1u
            && vertical.affectedRecord.has_value()
            && vertical.affectedRecord->key == std::array<std::int32_t, 2>{{0, 0}}
            && vertical.affectedRecord->source.width == 64.0F
            && vertical.affectedRecord->source.height == 96.0F
            && vertical.affectedRecord->destination.x == 273.0F
            && vertical.affectedRecord->destination.y == 256.0F
            && runtime.firstVector().size() == 1u
            && runtime.firstVector()[0].key == std::array<std::int32_t, 2>{{0, 0}}
            && runtime.firstVector()[0].source.width == 128.0F
            && runtime.firstVector()[0].source.height == 64.0F
            && runtime.firstVector()[0].destination.x == 320.0F
            && runtime.firstVector()[0].destination.y == 192.0F
            && eraseVertical.status == game::OverrideMapRewriteRuntimeStatus::chip_removed
            && runtime.firstVector().size() == 1u && runtime.secondVector().empty(),
        "selector 23 keeps same-key horizontal and vertical records in independent vectors");
}

bool testSelectorTwentyThreeUnknownStaticKeyAppendsZeroRecordUsingCallerKeyLookup() {
    game::OverrideMapRewriteRuntime runtime;
    const auto first = runtime.applyFourArgument(99, 99, 3, false);
    const auto repeated = runtime.applyFourArgument(99, 99, 3, false);
    const auto removeMissing = runtime.applyFourArgument(99, 99, 3, true);
    const auto vertical = runtime.applyFourArgument(98, 98, 1, false);
    const auto& firstRows = runtime.firstVector();
    const auto& secondRows = runtime.secondVector();

    const auto isZeroRecord = [](const game::OverrideMapChipRecord& record) {
        return record.key == std::array<std::int32_t, 2>{{0, 0}}
            && record.source.x == 0.0F && record.source.y == 0.0F
            && record.source.width == 0.0F && record.source.height == 0.0F
            && record.destination.x == 0.0F && record.destination.y == 0.0F
            && record.destination.width == 0.0F && record.destination.height == 0.0F;
    };

    game::OverrideMapRewriteRuntime seeded;
    auto snapshot = seeded.snapshot();
    snapshot.firstVector.push_back(game::OverrideMapChipRecord{
        {{99, 99}}, {1.0F, 2.0F, 3.0F, 4.0F}, {5.0F, 6.0F, 7.0F, 8.0F}
    });
    seeded.restoreSnapshot(snapshot);
    const auto removeExisting = seeded.applyFourArgument(99, 99, 3, true);

    const auto invalid = runtime.applyFourArgument(0, 0, 2, false);
    return expect(
        first.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && first.destination == game::OverrideMapLiveVectorOwner::first_at_a3e0
            && first.countBefore == 0u && first.countAfter == 1u
            && first.affectedRecord.has_value() && isZeroRecord(*first.affectedRecord)
            && repeated.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && repeated.countBefore == 1u && repeated.countAfter == 2u
            && repeated.affectedRecord.has_value() && isZeroRecord(*repeated.affectedRecord)
            && removeMissing.status == game::OverrideMapRewriteRuntimeStatus::key_not_found
            && !removeMissing.stateChanged && removeMissing.countBefore == 2u
            && removeMissing.countAfter == 2u
            && firstRows.size() == 2u && isZeroRecord(firstRows[0]) && isZeroRecord(firstRows[1])
            && vertical.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && vertical.destination == game::OverrideMapLiveVectorOwner::second_at_a3ec
            && secondRows.size() == 1u && isZeroRecord(secondRows[0])
            && removeExisting.status == game::OverrideMapRewriteRuntimeStatus::chip_removed
            && removeExisting.destination == game::OverrideMapLiveVectorOwner::first_at_a3e0
            && seeded.firstVector().empty()
            && invalid.status == game::OverrideMapRewriteRuntimeStatus::selector_has_no_native_case,
        "selector 23 unknown pairs append zero default records, search by supplied key, and erase only supplied-key matches");
}

bool testSelectorThirtySixAppendsBothRecordsToFirstVectorWithoutToggling() {
    game::OverrideMapRewriteRuntime runtime;
    const auto pairOneThree = runtime.applyTwoArgument(36, 1, 3);
    const auto pairFourFive = runtime.applyTwoArgument(36, 4, 5);
    const auto repeated = runtime.applyTwoArgument(36, 1, 3);
    const auto& records = runtime.firstVector();
    return expect(
        pairOneThree.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && pairOneThree.projectionStatus ==
                game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && pairOneThree.destination == game::OverrideMapLiveVectorOwner::first_at_a3e0
            && pairOneThree.countBefore == 0u && pairOneThree.countAfter == 1u
            && pairFourFive.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && pairFourFive.destination == game::OverrideMapLiveVectorOwner::first_at_a3e0
            && pairFourFive.countBefore == 1u && pairFourFive.countAfter == 2u
            && repeated.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && repeated.countBefore == 2u && repeated.countAfter == 3u
            && records.size() == 3u
            && runtime.secondVector().empty()
            && records[0].key == std::array<std::int32_t, 2>{{1, 3}}
            && records[0].source.x == 32.0F && records[0].source.y == 224.0F
            && records[0].source.width == 96.0F && records[0].source.height == 288.0F
            && records[0].destination.x == 416.0F && records[0].destination.y == 384.0F
            && records[0].destination.width == 96.0F && records[0].destination.height == 288.0F
            && records[1].key == std::array<std::int32_t, 2>{{4, 5}}
            && records[1].source.x == 0.0F && records[1].source.y == 32.0F
            && records[1].source.width == 512.0F && records[1].source.height == 96.0F
            && records[1].destination.x == 928.0F && records[1].destination.y == 896.0F
            && records[1].destination.width == 512.0F && records[1].destination.height == 96.0F
            && records[2].key == std::array<std::int32_t, 2>{{1, 3}}
            && records[2].source.x == records[0].source.x
            && records[2].destination.x == records[0].destination.x,
        "selector 36 appends both independent records to +0xA3E0; repeats do not toggle");
}

bool testSelectorThirtySixUnsupportedPairDoesNotMutateEitherVector() {
    game::OverrideMapRewriteRuntime runtime;
    const auto result = runtime.applyTwoArgument(36, 3, 3);
    return expect(
        result.status ==
            game::OverrideMapRewriteRuntimeStatus::scenario_effect_not_projected
            && !result.stateChanged
            && runtime.firstVector().empty()
            && runtime.secondVector().empty(),
        "selector 36 unsupported pair (3,3) leaves both OverrideMap vectors unchanged");
}

bool testSelectorThirtyNineAppendsArbitrarySuppliedKeysAndDuplicatesToFirstVector() {
    game::OverrideMapRewriteRuntime runtime;
    const auto first = runtime.applyTwoArgument(39, 7, 9);
    const auto second = runtime.applyTwoArgument(39, -3, 5);
    const auto repeated = runtime.applyTwoArgument(39, 7, 9);
    const auto& records = runtime.firstVector();
    return expect(
        first.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && first.projectionStatus ==
                game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && first.destination == game::OverrideMapLiveVectorOwner::first_at_a3e0
            && first.countBefore == 0u && first.countAfter == 1u
            && second.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && second.destination == game::OverrideMapLiveVectorOwner::first_at_a3e0
            && second.countBefore == 1u && second.countAfter == 2u
            && repeated.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && repeated.countBefore == 2u && repeated.countAfter == 3u
            && records.size() == 3u
            && runtime.secondVector().empty()
            && records[0].key == std::array<std::int32_t, 2>{{7, 9}}
            && records[1].key == std::array<std::int32_t, 2>{{-3, 5}}
            && records[2].key == std::array<std::int32_t, 2>{{7, 9}}
            && records[0].source.x == 0.0F
            && records[0].source.y == 384.0F
            && records[0].source.width == 160.0F
            && records[0].source.height == 128.0F
            && records[0].destination.x == 704.0F
            && records[0].destination.y == 480.0F
            && records[0].destination.width == 160.0F
            && records[0].destination.height == 128.0F
            && records[1].source.x == records[0].source.x
            && records[1].destination.y == records[0].destination.y,
        "selector 39 accepts arbitrary supplied keys and appends fixed-geometry duplicates to first vector");
}

bool testSelectorThirtyThreeAppendsBothRecordsToFirstVectorWithoutToggling() {
    game::OverrideMapRewriteRuntime runtime;
    const auto pairOneOne = runtime.applyTwoArgument(33, 1, 1);
    const auto pairFiveOne = runtime.applyTwoArgument(33, 5, 1);
    const auto repeated = runtime.applyTwoArgument(33, 1, 1);
    const auto& records = runtime.firstVector();
    return expect(
        pairOneOne.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && pairOneOne.projectionStatus ==
                game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && pairOneOne.destination == game::OverrideMapLiveVectorOwner::first_at_a3e0
            && pairOneOne.countBefore == 0u && pairOneOne.countAfter == 1u
            && pairFiveOne.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && pairFiveOne.destination == game::OverrideMapLiveVectorOwner::first_at_a3e0
            && pairFiveOne.countBefore == 1u && pairFiveOne.countAfter == 2u
            && repeated.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && repeated.countBefore == 2u && repeated.countAfter == 3u
            && records.size() == 3u
            && runtime.secondVector().empty()
            && records[0].key == std::array<std::int32_t, 2>{{1, 1}}
            && records[0].source.x == 0.0F && records[0].source.y == 0.0F
            && records[0].source.width == 512.0F && records[0].source.height == 256.0F
            && records[0].destination.x == 256.0F && records[0].destination.y == 256.0F
            && records[0].destination.width == 512.0F && records[0].destination.height == 256.0F
            && records[1].key == std::array<std::int32_t, 2>{{5, 1}}
            && records[1].source.x == 0.0F && records[1].source.y == 256.0F
            && records[1].source.width == 512.0F && records[1].source.height == 256.0F
            && records[1].destination.x == 800.0F && records[1].destination.y == 256.0F
            && records[1].destination.width == 512.0F && records[1].destination.height == 256.0F
            && records[2].key == std::array<std::int32_t, 2>{{1, 1}}
            && records[2].source.x == records[0].source.x
            && records[2].destination.x == records[0].destination.x,
        "selector 33 appends both independent records to +0xA3E0; repeats do not toggle");
}

bool testSelectorThirtyThreeUnsupportedPairDoesNotMutateEitherVector() {
    game::OverrideMapRewriteRuntime runtime;
    const auto result = runtime.applyTwoArgument(33, 3, 3);
    return expect(
        result.status ==
            game::OverrideMapRewriteRuntimeStatus::scenario_effect_not_projected
            && !result.stateChanged
            && runtime.firstVector().empty()
            && runtime.secondVector().empty(),
        "selector 33 unsupported pair (3,3) leaves both OverrideMap vectors unchanged");
}

bool testSelectorThirtyAppendsAllFourDistinctFirstVectorRecordsWithoutToggling() {
    game::OverrideMapRewriteRuntime runtime;
    const auto pair33 = runtime.applyTwoArgument(30, 3, 3);
    const auto pair35 = runtime.applyTwoArgument(30, 3, 5);
    const auto pair24 = runtime.applyTwoArgument(30, 2, 4);
    const auto pair44 = runtime.applyTwoArgument(30, 4, 4);
    const auto repeated = runtime.applyTwoArgument(30, 2, 4);
    const auto& records = runtime.firstVector();
    return expect(
        pair33.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && pair33.projectionStatus ==
                game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && pair33.destination == game::OverrideMapLiveVectorOwner::first_at_a3e0
            && pair33.countBefore == 0u && pair33.countAfter == 1u
            && pair35.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && pair35.destination == game::OverrideMapLiveVectorOwner::first_at_a3e0
            && pair35.countBefore == 1u && pair35.countAfter == 2u
            && pair24.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && pair24.destination == game::OverrideMapLiveVectorOwner::first_at_a3e0
            && pair24.countBefore == 2u && pair24.countAfter == 3u
            && pair44.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && pair44.destination == game::OverrideMapLiveVectorOwner::first_at_a3e0
            && pair44.countBefore == 3u && pair44.countAfter == 4u
            && repeated.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && repeated.countBefore == 4u && repeated.countAfter == 5u
            && records.size() == 5u
            && runtime.secondVector().empty()
            && records[0].key == std::array<std::int32_t, 2>{{3, 3}}
            && records[0].source.x == 0.0F && records[0].source.y == 0.0F
            && records[0].source.width == 32.0F && records[0].source.height == 128.0F
            && records[0].destination.x == 768.0F && records[0].destination.y == 672.0F
            && records[0].destination.width == 32.0F && records[0].destination.height == 128.0F
            && records[1].key == std::array<std::int32_t, 2>{{3, 5}}
            && records[1].source.x == 32.0F && records[1].source.y == 0.0F
            && records[1].source.width == 32.0F && records[1].source.height == 160.0F
            && records[1].destination.x == 768.0F && records[1].destination.y == 800.0F
            && records[1].destination.width == 32.0F && records[1].destination.height == 160.0F
            && records[2].key == std::array<std::int32_t, 2>{{2, 4}}
            && records[2].source.x == 352.0F && records[2].source.y == 16.0F
            && records[2].source.width == 128.0F && records[2].source.height == 64.0F
            && records[2].destination.x == 640.0F && records[2].destination.y == 768.0F
            && records[2].destination.width == 128.0F && records[2].destination.height == 64.0F
            && records[3].key == std::array<std::int32_t, 2>{{4, 4}}
            && records[3].source.x == 336.0F && records[3].source.y == 112.0F
            && records[3].source.width == 160.0F && records[3].source.height == 64.0F
            && records[3].destination.x == 800.0F && records[3].destination.y == 768.0F
            && records[3].destination.width == 160.0F && records[3].destination.height == 64.0F
            && records[4].key == std::array<std::int32_t, 2>{{2, 4}}
            && records[4].source.x == records[2].source.x
            && records[4].source.y == records[2].source.y
            && records[4].destination.x == records[2].destination.x
            && records[4].destination.y == records[2].destination.y,
        "selector 30 appends all four distinct first-vector records and repeated keys do not toggle");
}

bool testSelectorThirtyUnsupportedPairDoesNotMutateEitherVector() {
    game::OverrideMapRewriteRuntime runtime;
    const auto result = runtime.applyTwoArgument(30, 3, 1);
    return expect(
        result.status ==
            game::OverrideMapRewriteRuntimeStatus::scenario_effect_not_projected
            && !result.stateChanged
            && runtime.firstVector().empty()
            && runtime.secondVector().empty(),
        "selector 30 unsupported pair (3,1) leaves both OverrideMap vectors unchanged");
}

bool testSelectorTwentySixAppendsBothIndependentFirstVectorRecordsWithoutToggling() {
    game::OverrideMapRewriteRuntime runtime;
    const auto pairEightZero = runtime.applyTwoArgument(26, 8, 0);
    const auto pairZeroEight = runtime.applyTwoArgument(26, 0, 8);
    const auto repeated = runtime.applyTwoArgument(26, 8, 0);
    const auto& records = runtime.firstVector();
    return expect(
        pairEightZero.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && pairEightZero.projectionStatus ==
                game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && pairEightZero.destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && pairEightZero.countBefore == 0u && pairEightZero.countAfter == 1u
            && pairZeroEight.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && pairZeroEight.destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && pairZeroEight.countBefore == 1u && pairZeroEight.countAfter == 2u
            && repeated.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && repeated.countBefore == 2u && repeated.countAfter == 3u
            && records.size() == 3u
            && runtime.secondVector().empty()
            && records[0].key == std::array<std::int32_t, 2>{{8, 0}}
            && records[0].source.x == 32.0F
            && records[0].source.y == 16.0F
            && records[0].source.width == 240.0F
            && records[0].source.height == 208.0F
            && records[0].destination.x == 1408.0F
            && records[0].destination.y == 176.0F
            && records[0].destination.width == 240.0F
            && records[0].destination.height == 208.0F
            && records[1].key == std::array<std::int32_t, 2>{{0, 8}}
            && records[1].source.x == 16.0F
            && records[1].source.y == 288.0F
            && records[1].source.width == 240.0F
            && records[1].source.height == 208.0F
            && records[1].destination.x == 240.0F
            && records[1].destination.y == 1216.0F
            && records[1].destination.width == 240.0F
            && records[1].destination.height == 208.0F
            && records[2].key == std::array<std::int32_t, 2>{{8, 0}}
            && records[2].source.x == records[0].source.x
            && records[2].source.y == records[0].source.y
            && records[2].destination.x == records[0].destination.x
            && records[2].destination.y == records[0].destination.y,
        "selector 26 appends both independent records to +0xA3E0; repeated key does not toggle");
}

bool testSelectorTwentySixUnsupportedPairDoesNotMutateEitherVector() {
    game::OverrideMapRewriteRuntime runtime;
    const auto result = runtime.applyTwoArgument(26, 3, 3);
    return expect(
        result.status ==
            game::OverrideMapRewriteRuntimeStatus::scenario_effect_not_projected
            && !result.stateChanged
            && runtime.firstVector().empty()
            && runtime.secondVector().empty(),
        "selector 26 unsupported pair (3,3) leaves both OverrideMap vectors unchanged");
}

bool testSelectorTwentyAppendsBothIndependentFirstVectorRecordsWithoutToggling() {
    game::OverrideMapRewriteRuntime runtime;
    const auto first = runtime.applyTwoArgument(20, 2, 2);
    const auto second = runtime.applyTwoArgument(20, 4, 2);
    const auto repeated = runtime.applyTwoArgument(20, 2, 2);
    return expect(
        first.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && first.projectionStatus ==
                game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && first.destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && first.countBefore == 0u && first.countAfter == 1u
            && second.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && second.destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && second.countBefore == 1u && second.countAfter == 2u
            && repeated.status == game::OverrideMapRewriteRuntimeStatus::chip_added
            && repeated.countBefore == 2u && repeated.countAfter == 3u
            && runtime.firstVector().size() == 3u
            && runtime.secondVector().empty()
            && runtime.firstVector()[0].key ==
                std::array<std::int32_t, 2>{{2, 2}}
            && runtime.firstVector()[0].source.x == 0.0F
            && runtime.firstVector()[0].source.y == 0.0F
            && runtime.firstVector()[0].source.width == 96.0F
            && runtime.firstVector()[0].source.height == 448.0F
            && runtime.firstVector()[0].destination.x == 576.0F
            && runtime.firstVector()[0].destination.y == 512.0F
            && runtime.firstVector()[0].destination.width == 96.0F
            && runtime.firstVector()[0].destination.height == 448.0F
            && runtime.firstVector()[1].key ==
                std::array<std::int32_t, 2>{{4, 2}}
            && runtime.firstVector()[1].source.x == 160.0F
            && runtime.firstVector()[1].source.y == 0.0F
            && runtime.firstVector()[1].source.width == 96.0F
            && runtime.firstVector()[1].source.height == 128.0F
            && runtime.firstVector()[1].destination.x == 896.0F
            && runtime.firstVector()[1].destination.y == 512.0F
            && runtime.firstVector()[1].destination.width == 96.0F
            && runtime.firstVector()[1].destination.height == 128.0F
            && runtime.firstVector()[2].key ==
                std::array<std::int32_t, 2>{{2, 2}},
        "selector 20 appends both independent records to +0xA3E0 and repeated keys do not toggle");
}

bool testSelectorTwentyUnsupportedPairDoesNotMutateEitherVector() {
    game::OverrideMapRewriteRuntime runtime;
    const auto result = runtime.applyTwoArgument(20, 3, 1);
    return expect(
        result.status ==
            game::OverrideMapRewriteRuntimeStatus::scenario_effect_not_projected
            && !result.stateChanged
            && runtime.firstVector().empty()
            && runtime.secondVector().empty(),
        "selector 20 unsupported pair (3,1) leaves both OverrideMap vectors unchanged");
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
        && testOtherSelectorNinePairRemainsUnsupportedWithoutMutation()
        && testSelectorEighteenInsertsFirstVectorChipWhenKeyIsMissing()
        && testSelectorEighteenErasesOnlyFirstMatchingFirstVectorRecord()
        && testSelectorEighteenWrongPairMissingDoesNotMutateEitherVector()
        && testSelectorEighteenExistingUnsupportedPairStillErasesFirstVectorMatch()
        && testSelectorNineteenAddsBothExactRecordsToFirstVectorOnly()
        && testSelectorNineteenErasesOnlyFirstMatchingFirstVectorRecord()
        && testSelectorNineteenExistingUnsupportedPairStillErasesFirstVectorMatch()
        && testSelectorNineteenMissingUnsupportedPairDoesNotMutateEitherVector()
        && testSelectorTwentyOneAppendsAllFiveIndependentRecordsToFirstVector()
        && testSelectorTwentyOneUnsupportedPairDoesNotMutateEitherVector()
        && testSelectorTwentyThreeHorizontalInsertOnlyIfMissingAndEraseOnlyIfFound()
        && testSelectorTwentyThreeVerticalUsesSecondVectorAndSameKeyIsIndependent()
        && testSelectorTwentyThreeUnknownStaticKeyAppendsZeroRecordUsingCallerKeyLookup()
        && testSelectorThirtySixAppendsBothRecordsToFirstVectorWithoutToggling()
        && testSelectorThirtySixUnsupportedPairDoesNotMutateEitherVector()
        && testSelectorThirtyNineAppendsArbitrarySuppliedKeysAndDuplicatesToFirstVector()
        && testSelectorThirtyThreeAppendsBothRecordsToFirstVectorWithoutToggling()
        && testSelectorThirtyThreeUnsupportedPairDoesNotMutateEitherVector()
        && testSelectorThirtyAppendsAllFourDistinctFirstVectorRecordsWithoutToggling()
        && testSelectorThirtyUnsupportedPairDoesNotMutateEitherVector()
        && testSelectorTwentySixAppendsBothIndependentFirstVectorRecordsWithoutToggling()
        && testSelectorTwentySixUnsupportedPairDoesNotMutateEitherVector()
        && testSelectorTwentyAppendsBothIndependentFirstVectorRecordsWithoutToggling()
        && testSelectorTwentyUnsupportedPairDoesNotMutateEitherVector();
    if (success) {
        std::cout << "[PASS] 30 OverrideMapRewriteRuntime test groups\n";
        return 0;
    }
    return 1;
}
