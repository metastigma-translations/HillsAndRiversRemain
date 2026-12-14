#include "../../core/game/override_map_rewrite_four_argument_projection.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <optional>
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

bool testSelectorFiveUsesFixedNativeKeyAndPvrResource() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(5, -91, 77);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::texture_resource_request
            && projection.textureRequest.has_value()
            && projection.textureRequest->textureMapKey ==
                std::array<std::int32_t, 2>{{2, 1}}
            && projection.textureRequest->pvrResourceName ==
                "map_st06_2_1_02.pvr"
            && projection.textureRequest->setsGameMapRewriteFlagA88C,
        "selector 5 ignores command coordinates and assigns the fixed (2,1) map texture");
}

bool testSelectorSevenFormatsSignedCommandPairIntoPvrResourceName() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(7, -12, 7);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::texture_resource_request
            && projection.textureRequest.has_value()
            && projection.textureRequest->textureMapKey ==
                std::array<std::int32_t, 2>{{-12, 7}}
            && projection.textureRequest->pvrResourceName ==
                "map_st08_-12_7_02.pvr"
            && projection.textureRequest->setsGameMapRewriteFlagA88C,
        "selector 7 preserves the signed pair as texture-map key and formats both decimal fields");
}

bool testSelectorSevenFormatsZeroAndPositiveCoordinatesWithoutPadding() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(7, 0, 123);
    return expect(
        projection.textureRequest.has_value()
            && projection.textureRequest->pvrResourceName ==
                "map_st08_0_123_02.pvr",
        "selector 7 uses ordinary signed %d formatting rather than zero padding");
}

bool testSelectorTwentyThreeAllFortySevenStaticMapKeysProjectOnCorrectVectors() {
    constexpr std::array<std::array<std::int32_t, 2>, 25> horizontalKeys{{
        {{0,0}}, {{1,0}}, {{2,0}}, {{3,0}}, {{4,0}}, {{2,1}}, {{3,1}}, {{4,1}}, {{0,2}}, {{1,2}}, {{3,2}}, {{4,2}}, {{0,3}}, {{1,3}}, {{2,3}}, {{3,3}}, {{4,3}}, {{0,4}}, {{1,4}}, {{3,4}}, {{4,4}}, {{0,5}}, {{1,5}}, {{3,5}}, {{4,5}}
    }};
    constexpr std::array<std::array<std::int32_t, 2>, 22> verticalKeys{{
        {{0,0}}, {{1,0}}, {{2,0}}, {{3,0}}, {{4,0}}, {{5,0}}, {{0,1}}, {{1,1}}, {{2,1}}, {{5,1}}, {{0,2}}, {{1,2}}, {{3,2}}, {{4,2}}, {{5,2}}, {{0,3}}, {{4,3}}, {{5,3}}, {{0,4}}, {{1,4}}, {{2,4}}, {{3,4}}
    }};

    for (const auto& key : horizontalKeys) {
        const auto projected = game::projectSelectorTwentyThreeFourArgumentMapRewrite(
            key[0], key[1], 3, false);
        if (!expect(
                projected.status == game::OverrideMapRewriteProjectionStatus::chip_toggle_projection
                    && projected.chipProjection.has_value()
                    && projected.chipProjection->destination ==
                        game::OverrideMapLiveVectorOwner::first_at_a3e0
                    && projected.chipProjection->mutation ==
                        game::OverrideMapChipMutation::insert_if_missing
                    && projected.chipProjection->record.key == key,
                "selector 23 horizontal key projects to first vector insert-if-missing")) {
            return false;
        }
    }
    for (const auto& key : verticalKeys) {
        const auto projected = game::projectSelectorTwentyThreeFourArgumentMapRewrite(
            key[0], key[1], 1, false);
        if (!expect(
                projected.status == game::OverrideMapRewriteProjectionStatus::chip_toggle_projection
                    && projected.chipProjection.has_value()
                    && projected.chipProjection->destination ==
                        game::OverrideMapLiveVectorOwner::second_at_a3ec
                    && projected.chipProjection->mutation ==
                        game::OverrideMapChipMutation::insert_if_missing
                    && projected.chipProjection->record.key == key,
                "selector 23 vertical key projects to second vector insert-if-missing")) {
            return false;
        }
    }
    return true;
}

bool testSelectorTwentyThreeKnownRectanglesAndRemoveModeAreExact() {
    const auto horizontal = game::projectSelectorTwentyThreeFourArgumentMapRewrite(2, 1, 3, false);
    const auto vertical = game::projectSelectorTwentyThreeFourArgumentMapRewrite(3, 4, 1, true);
    return expect(
        horizontal.chipProjection.has_value()
            && horizontal.chipProjection->record.source.x == 0.0F
            && horizontal.chipProjection->record.source.y == 128.0F
            && horizontal.chipProjection->record.source.width == 96.0F
            && horizontal.chipProjection->record.source.height == 64.0F
            && horizontal.chipProjection->record.destination.x == 657.0F
            && horizontal.chipProjection->record.destination.y == 352.0F
            && vertical.chipProjection.has_value()
            && vertical.chipProjection->destination == game::OverrideMapLiveVectorOwner::second_at_a3ec
            && vertical.chipProjection->mutation == game::OverrideMapChipMutation::erase_if_found
            && vertical.chipProjection->record.source.x == 448.0F
            && vertical.chipProjection->record.source.y == 416.0F
            && vertical.chipProjection->record.source.width == 64.0F
            && vertical.chipProjection->record.source.height == 96.0F
            && vertical.chipProjection->record.destination.x == 753.0F
            && vertical.chipProjection->record.destination.y == 832.0F,
        "selector 23 horizontal and vertical map rows retain independent exact CGRect data");
}

bool testSelectorTwentyThreeUnknownStaticKeyProjectsNativeZeroDefault() {
    const auto horizontal = game::projectSelectorTwentyThreeFourArgumentMapRewrite(
        99, 99, 3, false);
    const auto vertical = game::projectSelectorTwentyThreeFourArgumentMapRewrite(
        98, 98, 1, false);
    const auto remove = game::projectSelectorTwentyThreeFourArgumentMapRewrite(
        99, 99, 3, true);
    const auto invalid = game::projectSelectorTwentyThreeFourArgumentMapRewrite(
        0, 0, 2, false);
    const auto isZeroRecord = [](const game::OverrideMapChipRecord& record) {
        return record.key == std::array<std::int32_t, 2>{{0, 0}}
            && record.source.x == 0.0F && record.source.y == 0.0F
            && record.source.width == 0.0F && record.source.height == 0.0F
            && record.destination.x == 0.0F && record.destination.y == 0.0F
            && record.destination.width == 0.0F && record.destination.height == 0.0F;
    };
    return expect(
        horizontal.status == game::OverrideMapRewriteProjectionStatus::chip_toggle_projection
            && horizontal.chipProjection.has_value()
            && horizontal.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && horizontal.chipProjection->mutation ==
                game::OverrideMapChipMutation::insert_if_missing
            && isZeroRecord(horizontal.chipProjection->record)
            && vertical.status == game::OverrideMapRewriteProjectionStatus::chip_toggle_projection
            && vertical.chipProjection.has_value()
            && vertical.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::second_at_a3ec
            && vertical.chipProjection->mutation ==
                game::OverrideMapChipMutation::insert_if_missing
            && isZeroRecord(vertical.chipProjection->record)
            && remove.chipProjection.has_value()
            && remove.chipProjection->mutation ==
                game::OverrideMapChipMutation::erase_if_found
            && isZeroRecord(remove.chipProjection->record)
            && invalid.status ==
                game::OverrideMapRewriteProjectionStatus::selector_has_no_native_case
            && !invalid.chipProjection.has_value(),
        "selector 23 unknown static keys use the architecture-parity zero record while retaining mapKind routing");
}

bool testSelectorTwentyThreeIsNotMistakenForTwoArgumentTexturePath() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(23, 3, 1);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::four_argument_selector_uses_separate_path
            && !projection.textureRequest.has_value(),
        "selector 23 belongs to the four-argument mapReWrite overload");
}

bool testScenarioChipBranchesRemainExplicitlyUnprojected() {
    // Selectors 18/19 have dedicated lookup/toggle projections;
    // selectors 20/21/26/30/33 have dedicated append projections.
    constexpr std::array<std::int32_t, 3> selectors{{
        9, 20, 21
    }};
    for (const auto selector : selectors) {
        const auto projection =
            game::projectTwoArgumentMapRewrite(selector, 3, 1);
        if (!expect(
                projection.status ==
                    game::OverrideMapRewriteProjectionStatus::scenario_chip_effect_not_projected
                    && !projection.textureRequest.has_value(),
                "known chip-construction selector is not falsely treated as a texture-map branch")) {
            return false;
        }
    }
    return true;
}


bool testSelectorNinePairNineFourBuildsSecondVectorChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(9, 9, 4);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && !projection.textureRequest.has_value()
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::second_at_a3ec
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{9, 4}}
            && projection.chipProjection->record.source.x == 16.0F
            && projection.chipProjection->record.source.y == 16.0F
            && projection.chipProjection->record.source.width == 96.0F
            && projection.chipProjection->record.source.height == 192.0F
            && projection.chipProjection->record.destination.x == 1696.0F
            && projection.chipProjection->record.destination.y == 672.0F
            && projection.chipProjection->record.destination.width == 96.0F
            && projection.chipProjection->record.destination.height == 192.0F,
        "selector 9 key (9,4) reconstructs the exact 40-byte chip in the second +0xA3EC vector");
}


bool testSelectorNinePairZeroTwoBuildsDistinctSecondVectorChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(9, 0, 2);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::second_at_a3ec
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{0, 2}}
            && projection.chipProjection->record.source.x == 16.0F
            && projection.chipProjection->record.source.y == 304.0F
            && projection.chipProjection->record.source.width == 96.0F
            && projection.chipProjection->record.source.height == 192.0F
            && projection.chipProjection->record.destination.x == 256.0F
            && projection.chipProjection->record.destination.y == 384.0F
            && projection.chipProjection->record.destination.width == 96.0F
            && projection.chipProjection->record.destination.height == 192.0F,
        "selector 9 key (0,2) reconstructs its distinct 40-byte chip in the second +0xA3EC vector");
}


bool testSelectorNinePairZeroNineBuildsItsOwnSecondVectorChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(9, 0, 9);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::second_at_a3ec
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{0, 9}}
            && projection.chipProjection->record.source.x == 304.0F
            && projection.chipProjection->record.source.y == 144.0F
            && projection.chipProjection->record.source.width == 192.0F
            && projection.chipProjection->record.source.height == 352.0F
            && projection.chipProjection->record.destination.x == 256.0F
            && projection.chipProjection->record.destination.y == 1216.0F
            && projection.chipProjection->record.destination.width == 192.0F
            && projection.chipProjection->record.destination.height == 352.0F,
        "selector 9 key (0,9) reconstructs its independent 40-byte second-vector chip from paired ARM literals");
}


bool testSelectorNinePairOneSevenBuildsItsOwnSecondVectorChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(9, 1, 7);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::second_at_a3ec
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{1, 7}}
            && projection.chipProjection->record.source.x == 32.0F
            && projection.chipProjection->record.source.y == 32.0F
            && projection.chipProjection->record.source.width == 224.0F
            && projection.chipProjection->record.source.height == 448.0F
            && projection.chipProjection->record.destination.x == 416.0F
            && projection.chipProjection->record.destination.y == 960.0F
            && projection.chipProjection->record.destination.width == 224.0F
            && projection.chipProjection->record.destination.height == 448.0F,
        "selector 9 key (1,7) reconstructs its independent 40-byte second-vector chip from paired ARM literals");
}


bool testSelectorNinePairSixNineBuildsItsOwnSecondVectorChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(9, 6, 9);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::second_at_a3ec
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{6, 9}}
            && projection.chipProjection->record.source.x == 320.0F
            && projection.chipProjection->record.source.y == 32.0F
            && projection.chipProjection->record.source.width == 96.0F
            && projection.chipProjection->record.source.height == 320.0F
            && projection.chipProjection->record.destination.x == 1216.0F
            && projection.chipProjection->record.destination.y == 1248.0F
            && projection.chipProjection->record.destination.width == 96.0F
            && projection.chipProjection->record.destination.height == 320.0F,
        "selector 9 key (6,9) reconstructs its independent 40-byte second-vector chip from paired ARM literals");
}


bool testSelectorNinePairSevenNineBuildsItsOwnSecondVectorChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(9, 7, 9);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::second_at_a3ec
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{7, 9}}
            && projection.chipProjection->record.source.x == 240.0F
            && projection.chipProjection->record.source.y == 16.0F
            && projection.chipProjection->record.source.width == 256.0F
            && projection.chipProjection->record.source.height == 96.0F
            && projection.chipProjection->record.destination.x == 1216.0F
            && projection.chipProjection->record.destination.y == 1472.0F
            && projection.chipProjection->record.destination.width == 256.0F
            && projection.chipProjection->record.destination.height == 96.0F,
        "selector 9 key (7,9) reconstructs its independent 40-byte second-vector chip from paired ARM literals");
}

bool testSelectorEighteenPairSixOneProjectsFirstVectorToggleChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(18, 6, 1);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_toggle_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::toggle_first_match
            && projection.chipProjection->insertIfMissing
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{6, 1}}
            && projection.chipProjection->record.source.x == 0.0F
            && projection.chipProjection->record.source.y == 0.0F
            && projection.chipProjection->record.source.width == 352.0F
            && projection.chipProjection->record.source.height == 96.0F
            && projection.chipProjection->record.destination.x == 768.0F
            && projection.chipProjection->record.destination.y == 320.0F
            && projection.chipProjection->record.destination.width == 352.0F
            && projection.chipProjection->record.destination.height == 96.0F,
        "selector 18 key (6,1) projects its exact 40-byte toggle chip to first vector +0xA3E0");
}

bool testSelectorEighteenOtherPairStillProjectsLookupWithoutInsert() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(18, 2, 3);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_toggle_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::toggle_first_match
            && !projection.chipProjection->insertIfMissing
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{2, 3}},
        "selector 18 searches any supplied pair but only (6,1) may be inserted on a miss");
}


bool testSelectorNineteenPairSevenOneProjectsExactFirstVectorToggleChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(19, 7, 1);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_toggle_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::toggle_first_match
            && projection.chipProjection->insertIfMissing
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{7, 1}}
            && projection.chipProjection->record.source.x == 0.0F
            && projection.chipProjection->record.source.y == 0.0F
            && projection.chipProjection->record.source.width == 96.0F
            && projection.chipProjection->record.source.height == 480.0F
            && projection.chipProjection->record.destination.x == 1376.0F
            && projection.chipProjection->record.destination.y == 352.0F
            && projection.chipProjection->record.destination.width == 96.0F
            && projection.chipProjection->record.destination.height == 480.0F,
        "selector 19 key (7,1) projects its independent 40-byte chip to first vector +0xA3E0");
}

bool testSelectorNineteenPairEightOneProjectsDistinctFirstVectorToggleChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(19, 8, 1);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_toggle_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::toggle_first_match
            && projection.chipProjection->insertIfMissing
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{8, 1}}
            && projection.chipProjection->record.source.x == 96.0F
            && projection.chipProjection->record.source.y == 0.0F
            && projection.chipProjection->record.source.width == 96.0F
            && projection.chipProjection->record.source.height == 192.0F
            && projection.chipProjection->record.destination.x == 1536.0F
            && projection.chipProjection->record.destination.y == 224.0F
            && projection.chipProjection->record.destination.width == 96.0F
            && projection.chipProjection->record.destination.height == 192.0F,
        "selector 19 key (8,1) projects its distinct 40-byte chip to first vector +0xA3E0");
}

bool testSelectorNineteenOtherPairStillProjectsLookupWithoutInsert() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(19, 4, 4);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_toggle_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::toggle_first_match
            && !projection.chipProjection->insertIfMissing
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{4, 4}},
        "selector 19 searches an arbitrary supplied pair but only (7,1)/(8,1) may be inserted on a miss");
}


bool testSelectorTwentyOnePair20ProjectsExactFirstVectorAppendChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(21, 2, 0);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::append
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{2, 0}}
            && projection.chipProjection->record.source.x == 0.0F
            && projection.chipProjection->record.source.y == 0.0F
            && projection.chipProjection->record.source.width == 96.0F
            && projection.chipProjection->record.source.height == 224.0F
            && projection.chipProjection->record.destination.x == 576.0F
            && projection.chipProjection->record.destination.y == 256.0F
            && projection.chipProjection->record.destination.width == 96.0F
            && projection.chipProjection->record.destination.height == 224.0F,
        "selector 21 key (2,0) projects its exact first-vector append record");
}

bool testSelectorTwentyOnePair02ProjectsExactFirstVectorAppendChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(21, 0, 2);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::append
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{0, 2}}
            && projection.chipProjection->record.source.x == 96.0F
            && projection.chipProjection->record.source.y == 0.0F
            && projection.chipProjection->record.source.width == 256.0F
            && projection.chipProjection->record.source.height == 96.0F
            && projection.chipProjection->record.destination.x == 320.0F
            && projection.chipProjection->record.destination.y == 480.0F
            && projection.chipProjection->record.destination.width == 256.0F
            && projection.chipProjection->record.destination.height == 96.0F,
        "selector 21 key (0,2) projects its exact first-vector append record");
}

bool testSelectorTwentyOnePair14ProjectsExactFirstVectorAppendChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(21, 1, 4);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::append
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{1, 4}}
            && projection.chipProjection->record.source.x == 96.0F
            && projection.chipProjection->record.source.y == 96.0F
            && projection.chipProjection->record.source.width == 96.0F
            && projection.chipProjection->record.source.height == 128.0F
            && projection.chipProjection->record.destination.x == 416.0F
            && projection.chipProjection->record.destination.y == 672.0F
            && projection.chipProjection->record.destination.width == 96.0F
            && projection.chipProjection->record.destination.height == 128.0F,
        "selector 21 key (1,4) projects its exact first-vector append record");
}

bool testSelectorTwentyOnePair24ProjectsExactFirstVectorAppendChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(21, 2, 4);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::append
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{2, 4}}
            && projection.chipProjection->record.source.x == 192.0F
            && projection.chipProjection->record.source.y == 96.0F
            && projection.chipProjection->record.source.width == 96.0F
            && projection.chipProjection->record.source.height == 128.0F
            && projection.chipProjection->record.destination.x == 576.0F
            && projection.chipProjection->record.destination.y == 672.0F
            && projection.chipProjection->record.destination.width == 96.0F
            && projection.chipProjection->record.destination.height == 128.0F,
        "selector 21 key (2,4) projects its exact first-vector append record");
}

bool testSelectorTwentyOnePair41ProjectsExactFirstVectorAppendChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(21, 4, 1);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::append
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{4, 1}}
            && projection.chipProjection->record.source.x == 384.0F
            && projection.chipProjection->record.source.y == 0.0F
            && projection.chipProjection->record.source.width == 128.0F
            && projection.chipProjection->record.source.height == 96.0F
            && projection.chipProjection->record.destination.x == 800.0F
            && projection.chipProjection->record.destination.y == 320.0F
            && projection.chipProjection->record.destination.width == 128.0F
            && projection.chipProjection->record.destination.height == 96.0F,
        "selector 21 key (4,1) projects its exact first-vector append record");
}

bool testSelectorTwentyOneOtherPairHasNoProjection() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(21, 3, 3);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::scenario_chip_effect_not_projected
            && !projection.textureRequest.has_value()
            && !projection.chipProjection.has_value(),
        "selector 21 accepts only its five native keys, without inferred geometry");
}

bool testSelectorThirtySixPair13ProjectsExactFirstVectorAppendChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(36, 1, 3);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::append
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{1, 3}}
            && projection.chipProjection->record.source.x == 32.0F
            && projection.chipProjection->record.source.y == 224.0F
            && projection.chipProjection->record.source.width == 96.0F
            && projection.chipProjection->record.source.height == 288.0F
            && projection.chipProjection->record.destination.x == 416.0F
            && projection.chipProjection->record.destination.y == 384.0F
            && projection.chipProjection->record.destination.width == 96.0F
            && projection.chipProjection->record.destination.height == 288.0F,
        "selector 36 key (1,3) projects its exact first-vector append record");
}

bool testSelectorThirtySixPair45ProjectsExactFirstVectorAppendChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(36, 4, 5);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::append
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{4, 5}}
            && projection.chipProjection->record.source.x == 0.0F
            && projection.chipProjection->record.source.y == 32.0F
            && projection.chipProjection->record.source.width == 512.0F
            && projection.chipProjection->record.source.height == 96.0F
            && projection.chipProjection->record.destination.x == 928.0F
            && projection.chipProjection->record.destination.y == 896.0F
            && projection.chipProjection->record.destination.width == 512.0F
            && projection.chipProjection->record.destination.height == 96.0F,
        "selector 36 key (4,5) projects its exact first-vector append record");
}

bool testSelectorThirtySixOtherPairHasNoProjection() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(36, 3, 3);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::scenario_chip_effect_not_projected
            && !projection.textureRequest.has_value()
            && !projection.chipProjection.has_value(),
        "selector 36 accepts only (1,3) and (4,5), with no inferred geometry");
}

bool testSelectorThirtyNinePreservesAnySuppliedPairAndFixedFirstVectorGeometry() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(39, -7, 42);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::append
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{-7, 42}}
            && projection.chipProjection->record.source.x == 0.0F
            && projection.chipProjection->record.source.y == 384.0F
            && projection.chipProjection->record.source.width == 160.0F
            && projection.chipProjection->record.source.height == 128.0F
            && projection.chipProjection->record.destination.x == 704.0F
            && projection.chipProjection->record.destination.y == 480.0F
            && projection.chipProjection->record.destination.width == 160.0F
            && projection.chipProjection->record.destination.height == 128.0F,
        "selector 39 appends fixed geometry for any supplied pair without key filtering");
}

bool testSelectorThirtyThreePair11ProjectsExactFirstVectorAppendChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(33, 1, 1);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::append
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{1, 1}}
            && projection.chipProjection->record.source.x == 0.0F
            && projection.chipProjection->record.source.y == 0.0F
            && projection.chipProjection->record.source.width == 512.0F
            && projection.chipProjection->record.source.height == 256.0F
            && projection.chipProjection->record.destination.x == 256.0F
            && projection.chipProjection->record.destination.y == 256.0F
            && projection.chipProjection->record.destination.width == 512.0F
            && projection.chipProjection->record.destination.height == 256.0F,
        "selector 33 key (1,1) projects its exact first-vector append record");
}

bool testSelectorThirtyThreePair51ProjectsExactFirstVectorAppendChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(33, 5, 1);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::append
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{5, 1}}
            && projection.chipProjection->record.source.x == 0.0F
            && projection.chipProjection->record.source.y == 256.0F
            && projection.chipProjection->record.source.width == 512.0F
            && projection.chipProjection->record.source.height == 256.0F
            && projection.chipProjection->record.destination.x == 800.0F
            && projection.chipProjection->record.destination.y == 256.0F
            && projection.chipProjection->record.destination.width == 512.0F
            && projection.chipProjection->record.destination.height == 256.0F,
        "selector 33 key (5,1) projects its exact first-vector append record");
}

bool testSelectorThirtyThreeOtherPairHasNoProjection() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(33, 3, 3);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::scenario_chip_effect_not_projected
            && !projection.textureRequest.has_value()
            && !projection.chipProjection.has_value(),
        "selector 33 accepts only (1,1) and (5,1), with no inferred geometry");
}

bool testSelectorThirtyPair33ProjectsExactFirstVectorAppendChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(30, 3, 3);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::append
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{3, 3}}
            && projection.chipProjection->record.source.x == 0.0F
            && projection.chipProjection->record.source.y == 0.0F
            && projection.chipProjection->record.source.width == 32.0F
            && projection.chipProjection->record.source.height == 128.0F
            && projection.chipProjection->record.destination.x == 768.0F
            && projection.chipProjection->record.destination.y == 672.0F
            && projection.chipProjection->record.destination.width == 32.0F
            && projection.chipProjection->record.destination.height == 128.0F,
        "selector 30 key (3,3) projects its exact first-vector append record");
}

bool testSelectorThirtyPair35ProjectsExactFirstVectorAppendChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(30, 3, 5);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::append
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{3, 5}}
            && projection.chipProjection->record.source.x == 32.0F
            && projection.chipProjection->record.source.y == 0.0F
            && projection.chipProjection->record.source.width == 32.0F
            && projection.chipProjection->record.source.height == 160.0F
            && projection.chipProjection->record.destination.x == 768.0F
            && projection.chipProjection->record.destination.y == 800.0F
            && projection.chipProjection->record.destination.width == 32.0F
            && projection.chipProjection->record.destination.height == 160.0F,
        "selector 30 key (3,5) projects its separate first-vector append record");
}

bool testSelectorThirtyPair24ProjectsExactFirstVectorAppendChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(30, 2, 4);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::append
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{2, 4}}
            && projection.chipProjection->record.source.x == 352.0F
            && projection.chipProjection->record.source.y == 16.0F
            && projection.chipProjection->record.source.width == 128.0F
            && projection.chipProjection->record.source.height == 64.0F
            && projection.chipProjection->record.destination.x == 640.0F
            && projection.chipProjection->record.destination.y == 768.0F
            && projection.chipProjection->record.destination.width == 128.0F
            && projection.chipProjection->record.destination.height == 64.0F,
        "selector 30 key (2,4) projects its exact first-vector append record");
}

bool testSelectorThirtyPair44ProjectsExactFirstVectorAppendChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(30, 4, 4);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::append
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{4, 4}}
            && projection.chipProjection->record.source.x == 336.0F
            && projection.chipProjection->record.source.y == 112.0F
            && projection.chipProjection->record.source.width == 160.0F
            && projection.chipProjection->record.source.height == 64.0F
            && projection.chipProjection->record.destination.x == 800.0F
            && projection.chipProjection->record.destination.y == 768.0F
            && projection.chipProjection->record.destination.width == 160.0F
            && projection.chipProjection->record.destination.height == 64.0F,
        "selector 30 key (4,4) projects its exact first-vector append record");
}

bool testSelectorThirtyOtherPairHasNoProjection() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(30, 3, 1);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::scenario_chip_effect_not_projected
            && !projection.textureRequest.has_value()
            && !projection.chipProjection.has_value(),
        "selector 30 accepts only (3,3), (3,5), (2,4), and (4,4), with no inferred geometry");
}

bool testSelectorTwentySixPairEightZeroProjectsExactFirstVectorAppendChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(26, 8, 0);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::append
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{8, 0}}
            && projection.chipProjection->record.source.x == 32.0F
            && projection.chipProjection->record.source.y == 16.0F
            && projection.chipProjection->record.source.width == 240.0F
            && projection.chipProjection->record.source.height == 208.0F
            && projection.chipProjection->record.destination.x == 1408.0F
            && projection.chipProjection->record.destination.y == 176.0F
            && projection.chipProjection->record.destination.width == 240.0F
            && projection.chipProjection->record.destination.height == 208.0F,
        "selector 26 key (8,0) projects its exact first-vector append record");
}

bool testSelectorTwentySixPairZeroEightProjectsDistinctFirstVectorAppendChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(26, 0, 8);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::append
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{0, 8}}
            && projection.chipProjection->record.source.x == 16.0F
            && projection.chipProjection->record.source.y == 288.0F
            && projection.chipProjection->record.source.width == 240.0F
            && projection.chipProjection->record.source.height == 208.0F
            && projection.chipProjection->record.destination.x == 240.0F
            && projection.chipProjection->record.destination.y == 1216.0F
            && projection.chipProjection->record.destination.width == 240.0F
            && projection.chipProjection->record.destination.height == 208.0F,
        "selector 26 key (0,8) projects its independent first-vector append record");
}

bool testSelectorTwentySixOtherPairHasNoProjection() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(26, 3, 3);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::scenario_chip_effect_not_projected
            && !projection.textureRequest.has_value()
            && !projection.chipProjection.has_value(),
        "selector 26 accepts only (8,0) and (0,8), with no inferred geometry");
}

bool testSelectorTwentyPairTwoTwoProjectsExactFirstVectorAppendChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(20, 2, 2);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::append
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{2, 2}}
            && projection.chipProjection->record.source.x == 0.0F
            && projection.chipProjection->record.source.y == 0.0F
            && projection.chipProjection->record.source.width == 96.0F
            && projection.chipProjection->record.source.height == 448.0F
            && projection.chipProjection->record.destination.x == 576.0F
            && projection.chipProjection->record.destination.y == 512.0F
            && projection.chipProjection->record.destination.width == 96.0F
            && projection.chipProjection->record.destination.height == 448.0F,
        "selector 20 key (2,2) projects the exact first-vector append record");
}

bool testSelectorTwentyPairFourTwoProjectsDistinctFirstVectorAppendChip() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(20, 4, 2);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::chip_record_projection
            && projection.chipProjection.has_value()
            && projection.chipProjection->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && projection.chipProjection->mutation ==
                game::OverrideMapChipMutation::append
            && projection.chipProjection->record.key ==
                std::array<std::int32_t, 2>{{4, 2}}
            && projection.chipProjection->record.source.x == 160.0F
            && projection.chipProjection->record.source.y == 0.0F
            && projection.chipProjection->record.source.width == 96.0F
            && projection.chipProjection->record.source.height == 128.0F
            && projection.chipProjection->record.destination.x == 896.0F
            && projection.chipProjection->record.destination.y == 512.0F
            && projection.chipProjection->record.destination.width == 96.0F
            && projection.chipProjection->record.destination.height == 128.0F,
        "selector 20 key (4,2) projects its own distinct first-vector append record");
}

bool testSelectorTwentyOtherPairHasNoProjection() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(20, 3, 1);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::scenario_chip_effect_not_projected
            && !projection.textureRequest.has_value()
            && !projection.chipProjection.has_value(),
        "selector 20 accepts only (2,2) and (4,2), with no inferred neighboring geometry");
}

bool testOtherSelectorNinePairsRemainUnprojected() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(9, 3, 3);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::scenario_chip_effect_not_projected
            && !projection.textureRequest.has_value()
            && !projection.chipProjection.has_value(),
        "unaccepted selector-9 pair (3,3) remains a no-op rather than inheriting an accepted chip");
}

bool testUnknownSelectorDoesNotInventAResourceRequest() {
    const auto projection =
        game::projectTwoArgumentMapRewrite(37, 3, 1);
    return expect(
        projection.status ==
            game::OverrideMapRewriteProjectionStatus::selector_has_no_native_case
            && !projection.textureRequest.has_value(),
        "unlisted selectors remain no-op in the two-argument mapReWrite switch");
}

} // namespace

int main() {
    const bool success =
        testSelectorFiveUsesFixedNativeKeyAndPvrResource()
        && testSelectorSevenFormatsSignedCommandPairIntoPvrResourceName()
        && testSelectorSevenFormatsZeroAndPositiveCoordinatesWithoutPadding()
        && testSelectorTwentyThreeAllFortySevenStaticMapKeysProjectOnCorrectVectors()
        && testSelectorTwentyThreeKnownRectanglesAndRemoveModeAreExact()
        && testSelectorTwentyThreeUnknownStaticKeyProjectsNativeZeroDefault()
        && testSelectorTwentyThreeIsNotMistakenForTwoArgumentTexturePath()
        && testScenarioChipBranchesRemainExplicitlyUnprojected()
        && testSelectorNinePairNineFourBuildsSecondVectorChip()
        && testSelectorNinePairZeroTwoBuildsDistinctSecondVectorChip()
        && testSelectorNinePairZeroNineBuildsItsOwnSecondVectorChip()
        && testSelectorNinePairOneSevenBuildsItsOwnSecondVectorChip()
        && testSelectorNinePairSixNineBuildsItsOwnSecondVectorChip()
        && testSelectorNinePairSevenNineBuildsItsOwnSecondVectorChip()
        && testSelectorEighteenPairSixOneProjectsFirstVectorToggleChip()
        && testSelectorEighteenOtherPairStillProjectsLookupWithoutInsert()
        && testSelectorNineteenPairSevenOneProjectsExactFirstVectorToggleChip()
        && testSelectorNineteenPairEightOneProjectsDistinctFirstVectorToggleChip()
        && testSelectorNineteenOtherPairStillProjectsLookupWithoutInsert()
        && testSelectorTwentyOnePair20ProjectsExactFirstVectorAppendChip()
        && testSelectorTwentyOnePair02ProjectsExactFirstVectorAppendChip()
        && testSelectorTwentyOnePair14ProjectsExactFirstVectorAppendChip()
        && testSelectorTwentyOnePair24ProjectsExactFirstVectorAppendChip()
        && testSelectorTwentyOnePair41ProjectsExactFirstVectorAppendChip()
        && testSelectorTwentyOneOtherPairHasNoProjection()
        && testSelectorThirtySixPair13ProjectsExactFirstVectorAppendChip()
        && testSelectorThirtySixPair45ProjectsExactFirstVectorAppendChip()
        && testSelectorThirtySixOtherPairHasNoProjection()
        && testSelectorThirtyNinePreservesAnySuppliedPairAndFixedFirstVectorGeometry()
        && testSelectorThirtyThreePair11ProjectsExactFirstVectorAppendChip()
        && testSelectorThirtyThreePair51ProjectsExactFirstVectorAppendChip()
        && testSelectorThirtyThreeOtherPairHasNoProjection()
        && testSelectorThirtyPair33ProjectsExactFirstVectorAppendChip()
        && testSelectorThirtyPair35ProjectsExactFirstVectorAppendChip()
        && testSelectorThirtyPair24ProjectsExactFirstVectorAppendChip()
        && testSelectorThirtyPair44ProjectsExactFirstVectorAppendChip()
        && testSelectorThirtyOtherPairHasNoProjection()
        && testSelectorTwentySixPairEightZeroProjectsExactFirstVectorAppendChip()
        && testSelectorTwentySixPairZeroEightProjectsDistinctFirstVectorAppendChip()
        && testSelectorTwentySixOtherPairHasNoProjection()
        && testSelectorTwentyPairTwoTwoProjectsExactFirstVectorAppendChip()
        && testSelectorTwentyPairFourTwoProjectsDistinctFirstVectorAppendChip()
        && testSelectorTwentyOtherPairHasNoProjection()
        && testOtherSelectorNinePairsRemainUnprojected()
        && testUnknownSelectorDoesNotInventAResourceRequest();
    if (success) {
        std::cout << "[PASS] 45 mapReWrite texture/chip projection test groups\n";
        return 0;
    }
    return 1;
}
