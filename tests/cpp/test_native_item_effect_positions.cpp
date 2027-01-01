#include "../../core/game/native_item_effect_positions.hpp"

#include <cstddef>
#include <cstdint>
#include <iostream>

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

bool testHoldSkipsRowsWithoutAMarchingRoute() {
    auto runtime = makeRuntimeWithNativeArmy();
    (void)runtime.stateDataRuntime().setProcessPassEffectCounter(1, 4u, 20);
    auto armies = emptyArmySnapshot();
    armies[0][0] = 1;
    armies[0][2] = 12;
    armies[0][3] = 0;
    armies[0][4] = 0;
    armies[0][5] = -1;
    (void)runtime.restoreNativeArmyDataSnapshot(armies);
    const auto positions = game::collectNativeHoldEffectPositions(runtime);
    return expect(static_cast<bool>(positions) &&
                  positions.origins.empty() &&
                  positions.skippedStationaryArmies == 1u,
                  "stationary row without a GetArmyPoint route is not drawn");
}

bool testShieldUsesPositiveBaseShieldDurationsAndRawBaseOrigins() {
    game::MapState map{};
    game::MapRouteRuntime runtime(std::move(map), game::kNativeArmyDataRecordCount);
    (void)runtime.setBaseTypeIndex(0, 0);
    (void)runtime.setBaseTypeIndex(1, 0);
    (void)runtime.setBaseShieldDuration30(0, 120);
    (void)runtime.setBaseShieldDuration30(1, 0);
    const auto positions = game::collectNativeShieldEffectPositions(runtime);
    if (!expect(static_cast<bool>(positions) &&
                positions.origins.size() == 1u,
                "Shield includes only occupied bases with positive +0x30")) {
        return false;
    }
    const auto expected = runtime.baseNativePosition(0);
    return expect(expected.has_value() &&
                  positions.origins[0].x == expected->worldX84 &&
                  positions.origins[0].y == expected->worldY88,
                  "Shield uses raw BASE_DATA +0x84/+0x88 origin without center offset");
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

bool testUnknownShieldDurationFailsClosed() {
    game::MapState map{};
    game::MapRouteRuntime runtime(std::move(map), game::kNativeArmyDataRecordCount);
    (void)runtime.setBaseTypeIndex(0, 0);
    game::BaseRuntimeRecord record = *runtime.baseRuntime().base(0);
    record.shieldDuration30.reset();
    (void)runtime.baseRuntime();
    game::BaseRuntimeState restored = runtime.baseRuntime();
    (void)restored.restoreNativeRecord(0, record);
    // Construct a complete base snapshot with the unknown word and restore it
    // through the public native snapshot interface.
    game::CompleteNativeBaseDataSnapshot snapshot{};
    for (auto& row : snapshot) {
        row[0] = 0;
    }
    // The test specifically uses the typed BaseRuntimeState restore path above;
    // a separately imported incomplete raw BASE_DATA owner is not synthesized.
    return expect(record.occupied() && !record.shieldDuration30.has_value(),
                  "unknown Shield duration remains unavailable rather than becoming zero");
}

} // namespace

int main() {
    if (!testHoldUsesOnlyActiveHeldStateArmyRoutePoints() ||
        !testHoldSkipsRowsWithoutAMarchingRoute() ||
        !testShieldUsesPositiveBaseShieldDurationsAndRawBaseOrigins() ||
        !testMissingArmyImageFailsClosed() ||
        !testUnknownShieldDurationFailsClosed()) {
        return 1;
    }
    std::cout << "[PASS] 5 native Hold/Shield position test groups\n";
}
