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

bool testProcess15SingleTapUsesStrictAdaptiveThreshold() {
    NativeDeferredMapTap tap{};
    tap.begin();

    const auto queued = tap.capture(320.0F, 184.0F, 16.0F);
    if (!expect(queued.status == NativeDeferredMapTapCaptureStatus::queued
                && tap.isAwaitingPoint() && tap.hasPendingPoint(),
                "the first release queues a deferred process15 point")) {
        return false;
    }

    for (unsigned int tick = 0u; tick < 16u; ++tick) {
        if (!expect(!tap.updateOneNativeTick(16.0F).has_value(),
                    "a counter equal to the threshold does not expire the tap")) {
            return false;
        }
    }

    const auto dispatched = tap.updateOneNativeTick(16.0F);
    const auto second = tap.updateOneNativeTick(16.0F);
    return expect(dispatched.has_value()
                  && dispatched->x == 320.0F
                  && dispatched->y == 184.0F
                  && !tap.isAwaitingPoint()
                  && !tap.hasPendingPoint(),
                  "the 17th update dispatches the point because the native comparison is strictly greater-than")
        && expect(!second.has_value(),
                  "the same deferred point cannot be dispatched twice");
}

bool testProcess15ThresholdTracksManagerFpsEstimate() {
    const auto runSingle = [](float fps, unsigned int expectedTicks) {
        NativeDeferredMapTap tap{};
        tap.begin();
        const float threshold = fps * 8.0F / 30.0F;
        if (!tap.capture(10.0F, 20.0F, threshold)) return false;
        for (unsigned int tick = 1u; tick < expectedTicks; ++tick) {
            if (tap.updateOneNativeTick(threshold).has_value()) return false;
        }
        const auto due = tap.updateOneNativeTick(threshold);
        return due.has_value() && due->x == 10.0F && due->y == 20.0F;
    };

    return expect(runSingle(60.0F, 17u),
                  "60 FPS produces the native 16-tick threshold and expires on tick 17")
        && expect(runSingle(30.0F, 9u),
                  "30 FPS produces the native 8-tick threshold and expires on tick 9")
        && expect(runSingle(1.0F, 1u),
                  "the one-FPS clamp expires the tap on the first update");
}

bool testProcess15SecondTapWithinThresholdUsesDoubleTapRoute() {
    NativeDeferredMapTap tap{};
    tap.begin();
    if (!expect(tap.capture(100.0F, 110.0F, 16.0F).status ==
                    NativeDeferredMapTapCaptureStatus::queued,
                "first release starts a pending single tap")) {
        return false;
    }
    for (unsigned int tick = 0u; tick < 15u; ++tick) {
        (void)tap.updateOneNativeTick(16.0F);
    }

    const auto second = tap.capture(118.0F, 125.0F, 16.0F);
    return expect(second.status ==
                      NativeDeferredMapTapCaptureStatus::double_tap
                  && second.point.has_value()
                  && second.point->x == 118.0F
                  && second.point->y == 125.0F,
                  "a second release while the pending counter is strictly below threshold yields doubleTapEnd")
        && expect(tap.isAwaitingPoint() && !tap.hasPendingPoint(),
                  "doubleTapEnd clears the old pending point but leaves process15 available for another gesture");
}

bool testProcess15ThresholdBoundaryDoesNotCountAsDoubleTap() {
    NativeDeferredMapTap tap{};
    tap.begin();
    (void)tap.capture(1.0F, 2.0F, 8.0F);
    for (unsigned int tick = 0u; tick < 8u; ++tick) {
        (void)tap.updateOneNativeTick(8.0F);
    }

    const auto boundary = tap.capture(3.0F, 4.0F, 8.0F);
    return expect(boundary.status ==
                      NativeDeferredMapTapCaptureStatus::queued
                  && !boundary.point.has_value()
                  && tap.elapsedNativeTicks() == 0u
                  && tap.hasPendingPoint(),
                  "a counter equal to the dynamic threshold is not a double tap and starts a fresh pending tap");
}

bool testProcess15RejectsInvalidPointsAndCanRearm() {
    NativeDeferredMapTap tap{};
    tap.begin();

    if (!expect(!tap.capture(
                    std::numeric_limits<float>::quiet_NaN(), 10.0F, 16.0F)
                && !tap.capture(
                    10.0F, std::numeric_limits<float>::infinity(), 16.0F)
                && tap.isAwaitingPoint()
                && !tap.hasPendingPoint(),
                "non-finite coordinates do not create a pending process15 point")) {
        return false;
    }

    if (!expect(static_cast<bool>(tap.capture(10.0F, 20.0F, 16.0F)),
                "a valid point can be queued after rejected coordinates")) {
        return false;
    }
    (void)tap.updateOneNativeTick(16.0F);
    tap.begin();
    if (!expect(tap.isAwaitingPoint()
                && !tap.hasPendingPoint()
                && tap.elapsedNativeTicks() == 0u,
                "a later process15 prompt creates a fresh deferred-tap window")) {
        return false;
    }
    if (!expect(tap.capture(30.0F, 40.0F, 16.0F).status ==
                    NativeDeferredMapTapCaptureStatus::queued
                && tap.hasPendingPoint(),
                "a fresh pending tap is queued before cancellation")) {
        return false;
    }
    (void)tap.updateOneNativeTick(16.0F);
    tap.cancel();
    return expect(!tap.isAwaitingPoint()
                  && !tap.hasPendingPoint()
                  && tap.elapsedNativeTicks() == 0u
                  && !tap.updateOneNativeTick(16.0F).has_value(),
                  "Escape/focus-loss cancellation clears waiting, queued point and elapsed counter");
}

bool testNativeDoubleTapZoomUsesDirectionAndTenPercentTicks() {
    NativeDoubleTapZoomCursor zoomIn{};
    if (!expect(zoomIn.start(0.5F)
                && zoomIn.direction() == 1,
                "scale at or below 0.75 starts the native zoom-in direction")) {
        return false;
    }
    const float up1 = *zoomIn.updateOneNativeTick(0.5F);
    const float up2 = *zoomIn.updateOneNativeTick(up1);
    const float up3 = *zoomIn.updateOneNativeTick(up2);
    const float up4 = *zoomIn.updateOneNativeTick(up3);
    const float up5 = *zoomIn.updateOneNativeTick(up4);

    NativeDoubleTapZoomCursor zoomOut{};
    if (!expect(zoomOut.start(0.8F)
                && zoomOut.direction() == -1,
                "scale greater than 0.75 starts the native zoom-out direction")) {
        return false;
    }
    const float down1 = *zoomOut.updateOneNativeTick(0.8F);
    const float down2 = *zoomOut.updateOneNativeTick(down1);
    const float down3 = *zoomOut.updateOneNativeTick(down2);

    NativeDoubleTapZoomCursor busy{};
    if (!expect(busy.start(0.75F)
                && !busy.start(0.75F),
                "a running startZoom ignores a second start request")) {
        return false;
    }

    return expect(std::fabs(up1 - 0.6F) < 0.0001F
                  && std::fabs(up2 - 0.7F) < 0.0001F
                  && std::fabs(up3 - 0.8F) < 0.0001F
                  && std::fabs(up4 - 0.9F) < 0.0001F
                  && std::fabs(up5 - 1.0F) < 0.0001F
                  && !zoomIn.isActive()
                  && !zoomIn.updateOneNativeTick(up5).has_value()
                  && std::fabs(down1 - 0.7F) < 0.0001F
                  && std::fabs(down2 - 0.6F) < 0.0001F
                  && std::fabs(down3 - 0.5F) < 0.0001F
                  && !zoomOut.isActive(),
                  "native zoom moves by 0.1 per update and stops at 0.5 or 1.0");
}

} // namespace

int main() {
    const bool passed =
        testProcess15SingleTapUsesStrictAdaptiveThreshold()
        && testProcess15ThresholdTracksManagerFpsEstimate()
        && testProcess15SecondTapWithinThresholdUsesDoubleTapRoute()
        && testProcess15ThresholdBoundaryDoesNotCountAsDoubleTap()
        && testProcess15RejectsInvalidPointsAndCanRearm()
        && testNativeDoubleTapZoomUsesDirectionAndTenPercentTicks();
    if (!passed) return 1;
    std::cout << "[PASS] 6 native process15 deferred-tap/zoom test groups\n";
}
