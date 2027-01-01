#include "../../core/game/native_item_effect_positions.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <utility>

using namespace hills_and_rivers;

namespace {

bool expect(bool condition, const char* message) {
    if (!condition) std::cerr << "[FAIL] " << message << '\n';
    return condition;
}

game::NativeArmyDataSnapshot emptyArmySnapshot() {
    game::NativeArmyDataSnapshot snapshot{};
    for (auto& row : snapshot) {
        row[0] = -1;
        row[1] = -1;
        row[2] = 0;
        row[3] = -1;
        row[4] = -1;
        row[5] = -1;
        row[6] = -1;
        row[7] = -1;
        row[8] = 0;
        row[9] = 0;
        row[10] = -1;
        row[11] = -1;
        row[12] = 0;
        row[13] = 1;
    }
    return snapshot;
}

game::MapRouteRuntime makeRuntimeWithNativeArmy() {
    game::MapState map{};
    game::MapRouteRuntime runtime(std::move(map), game::kNativeArmyDataRecordCount);
    (void)runtime.setBaseTypeIndex(0, 0);
    (void)runtime.setBaseOwnerStateIndex(0, 1);
    (void)runtime.setBaseTypeIndex(1, 0);
    (void)runtime.setBaseOwnerStateIndex(1, 2);

    auto armies = emptyArmySnapshot();
    armies[0][0] = 1;
    armies[0][1] = -1;
    armies[0][2] = 12;
    armies[0][3] = 0;
    armies[0][4] = 0;
    armies[0][5] = 1;
    armies[0][6] = 0;
    armies[0][7] = -1;
    armies[0][8] = 100;
    armies[0][9] = 32;
    (void)runtime.restoreNativeArmyDataSnapshot(armies);
    return runtime;
}

bool testHoldUsesOnlyActiveHeldStateArmyRoutePoints() {
    auto runtime = makeRuntimeWithNativeArmy();
    auto armies = emptyArmySnapshot();
    armies[0][0] = 1;
    armies[0][2] = 0; // Native getHoldPositions does not test this word.
    armies[0][3] = 0;
    armies[0][4] = 0;
    armies[0][5] = 1;
    armies[0][6] = 0;
    armies[0][7] = -1;
    armies[0][8] = 100;
    armies[0][9] = 32;
    (void)runtime.restoreNativeArmyDataSnapshot(armies);
    (void)runtime.stateDataRuntime().setProcessPassEffectCounter(1, 4u, 50);
    (void)runtime.stateDataRuntime().setProcessPassEffectCounter(2, 4u, 0);
    const auto positions = game::collectNativeHoldEffectPositions(runtime);
    if (!expect(static_cast<bool>(positions),
                "complete native army table produces Hold positions")) return false;
    if (!expect(positions.origins.size() == 1u,
                "only army rows owned by a state with an active Hold timer are included")) {
        return false;
    }
    const auto expected = runtime.nativeArmyPoint(0u);
    return expect(static_cast<bool>(expected) &&
                  positions.origins[0].x == expected.point.x &&
                  positions.origins[0].y == expected.point.y,
                  "Hold draw origin uses native GetArmyPoint map coordinates");
}

bool testHoldIncludesStationaryArmyAtItsNativeSourceCenter() {
    auto runtime = makeRuntimeWithNativeArmy();
    (void)runtime.stateDataRuntime().setProcessPassEffectCounter(1, 4u, 20);

    auto armies = emptyArmySnapshot();
    armies[0][0] = 1;
    armies[0][1] = -1;
    armies[0][2] = 0;    // GetHoldPositions does not gate on soldier count.
    armies[0][3] = 0;    // source base
    armies[0][4] = 0;    // GetArmyPath source-exit selector
    armies[0][5] = -1;   // stationary ARMY_DATA has no destination yet
    armies[0][6] = -1;   // source-exit GetArmyPath does not read chain +0x18

    armies[0][7] = -1;   // native inactive/stationary progress sentinel
    armies[0][8] = 0;
    armies[0][9] = 1;
    (void)runtime.restoreNativeArmyDataSnapshot(armies);

    const auto positions = game::collectNativeHoldEffectPositions(runtime);
    if (!expect(static_cast<bool>(positions) && positions.origins.size() == 1u,
                "native GetHoldPositions includes owned stationary rows when their owner's Hold timer is active")) {
        return false;
    }

    const auto expected = runtime.nativeArmyPoint(0u);
    const auto source = runtime.baseNativePosition(0);
    return expect(static_cast<bool>(expected) && source.has_value() &&
                  positions.origins[0].x == expected.point.x &&
                  positions.origins[0].y == expected.point.y &&
                  expected.point.x == source->worldX84 + 32.0F &&
                  expected.point.y == source->worldY88 + 32.0F,
                  "stationary GetArmyPoint uses the source base center without requiring destination +0x14");
}

bool testShieldUsesPositiveBaseShieldDurationsAndRawBaseOrigins() {
    game::MapState map{};
    game::MapRouteRuntime runtime(std::move(map), game::kNativeArmyDataRecordCount);
    (void)runtime.setBaseTypeIndex(0, 0);
    // Native getShieldPositions tests +0x30 directly; it does not inspect
    // BASE_DATA +0x00 before appending +0x84/+0x88.
    (void)runtime.setBaseShieldDuration30(0, 120);
    (void)runtime.setBaseShieldDuration30(1, 20);
    const auto positions = game::collectNativeShieldEffectPositions(runtime);
    if (!expect(static_cast<bool>(positions) &&
                positions.origins.size() == 2u,
                "Shield includes every BASE_DATA row with positive +0x30, independent of +0x00")) {
        return false;
    }
    const auto expected = runtime.baseNativePosition(0);
    return expect(expected.has_value() &&
                  positions.origins[0].x == expected->worldX84 &&
                  positions.origins[0].y == expected->worldY88,
                  "Shield uses raw BASE_DATA +0x84/+0x88 origin without center offset");
}

bool testCastUsesEveryBaseOwnedByTheActingState() {
    game::MapState map{};
    game::MapRouteRuntime runtime(std::move(map), game::kNativeArmyDataRecordCount);
    (void)runtime.setBaseTypeIndex(0, 0);
    (void)runtime.setBaseOwnerStateIndex(0, 1);
    (void)runtime.setBaseTypeIndex(1, 0);
    (void)runtime.setBaseOwnerStateIndex(1, 2);
    (void)runtime.setBaseOwnerStateIndex(2, 1);

    const auto positions =
        game::collectNativeOwnedBaseItemEffectPositions(runtime, 1);
    if (!expect(static_cast<bool>(positions) && positions.origins.size() == 2u,
                "cast selector collects every BASE_DATA row whose owner +0x04 matches the acting state")) {
        return false;
    }
    const auto first = runtime.baseNativePosition(0);
    const auto second = runtime.baseNativePosition(2);
    return expect(first.has_value() && second.has_value() &&
                  positions.origins[0].x == first->worldX84 &&
                  positions.origins[0].y == first->worldY88 &&
                  positions.origins[1].x == second->worldX84 &&
                  positions.origins[1].y == second->worldY88,
                  "cast selector uses raw BASE_DATA +0x84/+0x88 positions in native row order");
}

bool testSingleBaseItemEffectUsesSelectedBaseRawOrigin() {
    game::MapState map{};
    game::MapRouteRuntime runtime(std::move(map), game::kNativeArmyDataRecordCount);
    (void)runtime.setBaseTypeIndex(7, 0);
    (void)runtime.setBaseOwnerStateIndex(7, 2);
    const auto position = runtime.baseNativePosition(7);
    const auto result =
        game::collectNativeSingleBaseItemEffectPosition(runtime, 7);
    if (!expect(position.has_value() && static_cast<bool>(result) &&
                result.origins.size() == 1u,
                "native ItemEffect::setPosition creates exactly one selected base origin")) {
        return false;
    }
    const bool exact = result.origins[0].x == position->worldX84 &&
        result.origins[0].y == position->worldY88;
    const auto invalid =
        game::collectNativeSingleBaseItemEffectPosition(runtime, -1);
    const auto high =
        game::collectNativeSingleBaseItemEffectPosition(
            runtime, static_cast<std::int32_t>(game::kBaseCount));
    return expect(exact,
                  "single-base YAS uses raw BASE_DATA +0x84/+0x88 without a center offset")
        && expect(!invalid && !high && invalid.origins.empty() &&
                  high.origins.empty(),
                  "invalid native setPosition base indices fail closed");
}

bool testMissingArmyImageFailsClosed() {
    game::MapState map{};
    game::MapRouteRuntime runtime(std::move(map), game::kNativeArmyDataRecordCount);
    (void)runtime.stateDataRuntime().setProcessPassEffectCounter(1, 4u, 20);
    const auto positions = game::collectNativeHoldEffectPositions(runtime);
    return expect(!positions &&
                  positions.status ==
                      game::NativeItemEffectPositionStatus::army_data_unavailable &&
                  positions.origins.empty(),
                  "Hold refuses to invent positions when the full ARMY_DATA image is absent");
}


} // namespace

int main() {
    if (!testHoldUsesOnlyActiveHeldStateArmyRoutePoints() ||
        !testHoldIncludesStationaryArmyAtItsNativeSourceCenter() ||
        !testShieldUsesPositiveBaseShieldDurationsAndRawBaseOrigins() ||
        !testCastUsesEveryBaseOwnedByTheActingState() ||
        !testSingleBaseItemEffectUsesSelectedBaseRawOrigin() ||
        !testMissingArmyImageFailsClosed()) {
        return 1;
    }
    std::cout << "[PASS] 6 native Hold/Shield/Cast/single-base position test groups\n";
}
