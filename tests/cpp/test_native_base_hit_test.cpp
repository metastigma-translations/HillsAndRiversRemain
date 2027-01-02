#include "../../core/game/native_base_hit_test.hpp"

#include <iostream>
#include <limits>

using namespace hills_and_rivers;

namespace {

bool expect(bool value, const char* message) {
    if (!value) std::cerr << "[FAIL] " << message << '\n';
    return value;
}

game::BaseRuntimeRecord makeBase() {
    game::BaseRuntimeRecord base{};
    base.baseTypeIndex = 0;
    base.ownerStateIndex = 1;
    base.nativePosition84_88 = game::BaseNativePosition{
        2, 3, 560.0F, 592.0F
    };
    return base;
}

bool testNativeRectOriginAndInterior() {
    const auto base = makeBase();
    return expect(
        game::nativeBaseDataContainsWorldPoint(base, 560.0F, 592.0F) &&
        game::nativeBaseDataContainsWorldPoint(base, 624.0F, 656.0F) &&
        game::nativeBaseDataContainsWorldPoint(base, 687.999F, 719.999F),
        "native BASE_DATA 128x128 hit rectangle includes its origin and interior");
}

bool testNativeRectRejectsOutsideAndFarSideEdges() {
    const auto base = makeBase();
    return expect(
        !game::nativeBaseDataContainsWorldPoint(base, 559.999F, 592.0F) &&
        !game::nativeBaseDataContainsWorldPoint(base, 560.0F, 591.999F) &&
        !game::nativeBaseDataContainsWorldPoint(base, 688.0F, 640.0F) &&
        !game::nativeBaseDataContainsWorldPoint(base, 640.0F, 720.0F),
        "native BASE_DATA hit rectangle rejects outside points and half-open far edges");
}

bool testEmptyAndUnavailableBaseCannotBeHit() {
    auto base = makeBase();
    base.baseTypeIndex = -1;
    if (!expect(!game::nativeBaseDataContainsWorldPoint(base, 600.0F, 640.0F),
                "empty BASE_DATA rows do not receive hits")) return false;
    base = makeBase();
    base.nativePosition84_88.reset();
    return expect(!game::nativeBaseDataContainsWorldPoint(base, 600.0F, 640.0F),
                  "unknown BASE_DATA position remains unselectable");
}

bool testFourNativeArrowRegionsMatchDirectionSlots() {
    const auto base = makeBase();
    const float x = base.nativePosition84_88->worldX84;
    const float y = base.nativePosition84_88->worldY88;
    const auto up = game::nativeBaseDataArrowAtWorldPoint(base, x + 64.0F, y - 32.0F);
    const auto down = game::nativeBaseDataArrowAtWorldPoint(base, x + 64.0F, y + 112.0F);
    const auto left = game::nativeBaseDataArrowAtWorldPoint(base, x, y + 64.0F);
    const auto right = game::nativeBaseDataArrowAtWorldPoint(base, x + 120.0F, y + 64.0F);
    return expect(
        up == game::NativeBaseArrowDirection::up &&
        down == game::NativeBaseArrowDirection::down &&
        left == game::NativeBaseArrowDirection::left &&
        right == game::NativeBaseArrowDirection::right,
        "four arrow regions map to native direction slots 0=up, 1=down, 2=left, 3=right");
}

bool testArrowRegionsRejectUnoccupiedAndNonFiniteInputs() {
    auto base = makeBase();
    base.baseTypeIndex = -1;
    if (!expect(!game::nativeBaseDataArrowAtWorldPoint(base, 624.0F, 560.0F),
                "empty BASE_DATA rows do not expose direction arrows")) return false;
    base = makeBase();
    return expect(
        !game::nativeBaseDataArrowAtWorldPoint(base,
            std::numeric_limits<float>::quiet_NaN(), 640.0F),
        "non-finite arrow tap coordinates are rejected");
}

bool testInvalidPointCannotHit() {
    const auto base = makeBase();
    return expect(
        !game::nativeBaseDataContainsWorldPoint(base,
            std::numeric_limits<float>::quiet_NaN(), 640.0F) &&
        !game::nativeBaseDataContainsWorldPoint(base, 600.0F,
            std::numeric_limits<float>::infinity()),
        "non-finite pointer coordinates are rejected");
}

} // namespace

int main() {
    if (!testNativeRectOriginAndInterior() ||
        !testNativeRectRejectsOutsideAndFarSideEdges() ||
        !testEmptyAndUnavailableBaseCannotBeHit() ||
        !testFourNativeArrowRegionsMatchDirectionSlots() ||
        !testArrowRegionsRejectUnoccupiedAndNonFiniteInputs() ||
        !testInvalidPointCannotHit()) {
        return 1;
    }
    std::cout << "[PASS] 6 native BASE_DATA hit-test groups\n";
}
