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
        !testInvalidPointCannotHit()) {
        return 1;
    }
    std::cout << "[PASS] 4 native BASE_DATA hit-test groups\n";
}
