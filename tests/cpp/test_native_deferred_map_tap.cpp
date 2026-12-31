#include "../../core/game/native_deferred_map_tap.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <string>

using namespace hills_and_rivers::game;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

bool testProcess15TapIsSeparateAndDispatchedOnce() {
    NativeDeferredMapTap tap{};
    tap.begin();

    if (!expect(tap.isAwaitingPoint()
                && !tap.hasPendingPoint()
                && !tap.consumeOnNextNativeUpdate().has_value(),
                "dismissed process15 prompt waits for a new map point")) {
        return false;
    }

    if (!expect(tap.capture(320.0F, 184.0F)
                && tap.hasPendingPoint()
                && tap.isAwaitingPoint(),
                "the next separate tap is stored without immediate dispatch")) {
        return false;
    }

    const auto dispatched = tap.consumeOnNextNativeUpdate();
    const auto second = tap.consumeOnNextNativeUpdate();
    return expect(dispatched.has_value()
                  && dispatched->x == 320.0F
                  && dispatched->y == 184.0F
                  && !tap.isAwaitingPoint()
                  && !tap.hasPendingPoint(),
                  "the stored point is delivered on the following native update")
        && expect(!second.has_value(),
                  "the same deferred point cannot be dispatched twice");
}

bool testProcess15RejectsInvalidPointsAndCanRearm() {
    NativeDeferredMapTap tap{};
    tap.begin();

    if (!expect(!tap.capture(
                    std::numeric_limits<float>::quiet_NaN(), 10.0F)
                && !tap.capture(
                    10.0F, std::numeric_limits<float>::infinity())
                && tap.isAwaitingPoint()
                && !tap.hasPendingPoint(),
                "non-finite coordinates do not create a pending process15 point")) {
        return false;
    }

    if (!expect(tap.capture(10.0F, 20.0F),
                "a valid point can be queued after rejected coordinates")) {
        return false;
    }
    (void)tap.consumeOnNextNativeUpdate();
    tap.begin();
    if (!expect(tap.isAwaitingPoint()
                && !tap.hasPendingPoint(),
                "a later process15 prompt creates a fresh deferred-tap window")) {
        return false;
    }
    tap.cancel();
    return expect(!tap.isAwaitingPoint()
                  && !tap.hasPendingPoint()
                  && !tap.consumeOnNextNativeUpdate().has_value(),
                  "Escape/cancel clears both waiting and queued point state");
}

} // namespace

int main() {
    const bool passed =
        testProcess15TapIsSeparateAndDispatchedOnce()
        && testProcess15RejectsInvalidPointsAndCanRearm();
    if (!passed) return 1;
    std::cout << "[PASS] 2 native process15 deferred-map-tap test groups\n";
}
