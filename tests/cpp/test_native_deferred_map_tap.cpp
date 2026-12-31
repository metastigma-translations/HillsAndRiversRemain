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

bool testNativeMapViewPanUsesNativeOneTwoHundredthPointDelta() {
    const auto moved = nativeApplyMapScrollDelta(
        31, 0.5F, NativeMapViewPosition{-1.5F, 2.0F}, 40.0F, -20.0F);
    return expect(moved.has_value() && moved->changed,
                  "one-touch pan changes the native camera inside the map bounds")
        && expect(std::fabs(moved->scroll.x - (-1.3F)) < 0.0001F
                  && std::fabs(moved->scroll.y - 1.9F) < 0.0001F,
                  "Game::scroll adds current-minus-previous screen points divided by 200");
}

bool testNativeMapViewPanReturnsFalseAtClampedEdges() {
    const auto limits = nativeMapViewScrollLimits(31, 0.5F);
    if (!expect(limits.has_value(),
                "map31 has pan clamp bounds")) {
        return false;
    }
    const auto unchanged = nativeApplyMapScrollDelta(
        31, 0.5F,
        NativeMapViewPosition{limits->upperX, limits->lowerY},
        80.0F, -40.0F);
    return expect(unchanged.has_value() && !unchanged->changed
                  && std::fabs(unchanged->scroll.x - limits->upperX) < 0.0001F
                  && std::fabs(unchanged->scroll.y - limits->lowerY) < 0.0001F,
                  "Game::scroll returns false when limitScroll cancels both outward deltas")
        && expect(!nativeApplyMapScrollDelta(
                      31, 0.5F, NativeMapViewPosition{-1.0F, 2.0F},
                      std::numeric_limits<float>::quiet_NaN(), 0.0F).has_value(),
                  "non-finite touch movement is rejected atomically");
}

bool testNativeMapViewSetScrollLimitUsesStageSpecificBounds() {
    const auto limits = nativeMapViewScrollLimits(31, 0.5F);
    if (!expect(limits.has_value(),
                "map31 scale0.5 has native scroll bounds")) {
        return false;
    }

    return expect(std::fabs(limits->lowerX - (-2.765F)) < 0.0001F
                  && std::fabs(limits->upperX - (-0.6F)) < 0.0001F
                  && std::fabs(limits->lowerY - 0.5F) < 0.0001F
                  && std::fabs(limits->upperY - 4.0F) < 0.0001F,
                  "map31 uses GetStageScrollMax/OffsetMax values for all four native bounds")
        && expect(!nativeMapViewScrollLimits(31, 0.49F).has_value()
                  && !nativeMapViewScrollLimits(31, 1.01F).has_value()
                  && !nativeMapViewScrollLimits(-1, 0.5F).has_value(),
                  "invalid map and out-of-range scales fail closed");
}

bool testNativeMapViewLimitScrollClampsBothCoordinates() {
    const auto clamped = nativeClampMapViewScroll(
        31, 0.5F, NativeMapViewPosition{10.0F, -5.0F});
    if (!expect(clamped.has_value(),
                "native limitScroll resolves the map31 bound values")) {
        return false;
    }
    const auto limits = nativeMapViewScrollLimits(31, 0.5F);
    return expect(limits.has_value()
                  && std::fabs(clamped->x - limits->upperX) < 0.0001F
                  && std::fabs(clamped->y - limits->lowerY) < 0.0001F,
                  "limitScroll independently clamps X to A668 and Y to A66C")
        && expect(!nativeClampMapViewScroll(
                      31, 0.5F,
                      NativeMapViewPosition{
                          std::numeric_limits<float>::quiet_NaN(), 0.0F
                      }).has_value(),
                  "non-finite normalized camera scroll fails closed");
}

bool testNativeMapViewZoomAppliesSetScrollLimitAfterAnchor() {
    constexpr std::int32_t mapIndex = 31;
    const auto initialScroll = nativeWorldToMapViewPosition(
        mapIndex, 0.5F, 1024.0F, 880.0F);
    if (!expect(initialScroll.has_value(),
                "map31 has a native initial camera scroll")) {
        return false;
    }

    NativeMapViewZoomCursor zoom{};
    if (!expect(zoom.start(
                    mapIndex, 0.5F, *initialScroll,
                    NativeMapWorldPosition{100000.0F, -100000.0F}),
                "extreme-focus zoom starts so the clamp is exercised")) {
        return false;
    }
    const auto step = zoom.updateOneNativeTick();
    const auto limits = nativeMapViewScrollLimits(mapIndex, 0.6F);
    return expect(step.has_value() && limits.has_value()
                  && std::fabs(step->scale - 0.6F) < 0.0001F,
                  "the first native zoom update reaches the 0.6 scale")
        && expect(std::fabs(step->scroll.x - limits->lowerX) < 0.0001F
                  && std::fabs(step->scroll.y - limits->lowerY) < 0.0001F,
                  "each Game::zoom step applies native limitScroll after focus anchoring");
}

bool testNativeMapViewZoomUsesFocusAnchorAndNativeScrollTransform() {
    constexpr std::int32_t mapIndex = 31;
    constexpr float startScale = 0.5F;
    const NativeMapWorldPosition focus{720.0F, 840.0F};
    const auto currentScroll = nativeWorldToMapViewPosition(
        mapIndex, startScale, 1024.0F, 880.0F);
    const auto initialFocusView = nativeWorldToMapViewPosition(
        mapIndex, startScale, focus.x, focus.y);
    if (!expect(currentScroll.has_value() && initialFocusView.has_value(),
                "native stage transform produces scroll and focus inputs")) {
        return false;
    }

    NativeMapViewZoomCursor zoom{};
    if (!expect(zoom.start(mapIndex, startScale, *currentScroll, focus)
                && zoom.isActive() && zoom.direction() == 1,
                "startZoom sets direction +1 at the lower native scale")) {
        return false;
    }

    const float initialAnchorX =
        currentScroll->x - initialFocusView->x;
    const float initialAnchorY =
        currentScroll->y - initialFocusView->y;
    std::optional<NativeMapViewZoomStep> last{};
    for (int tick = 0; tick < 5; ++tick) {
        last = zoom.updateOneNativeTick();
        if (!expect(last.has_value(),
                    "each active native zoom update returns a new scroll state")) {
            return false;
        }
        const auto focusView = nativeWorldToMapViewPosition(
            mapIndex, last->scale, focus.x, focus.y);
        if (!expect(focusView.has_value()
                    && std::fabs(last->scroll.x -
                        (initialAnchorX + focusView->x)) < 0.0001F
                    && std::fabs(last->scroll.y -
                        (initialAnchorY + focusView->y)) < 0.0001F,
                    "each zoom step preserves the native Game +0xAB84/+0xAB88 focus anchor")) {
            return false;
        }
    }

    const auto inverse = nativeMapViewToWorldPosition(
        mapIndex, last->scale, last->scroll.x, last->scroll.y);
    return expect(last->scale == 1.0F
                  && !last->active
                  && last->endpointFlagA688 == 0u
                  && !zoom.isActive()
                  && inverse.has_value(),
                  "zoom-in ends at 1.0 and clears the native +0xA682 activity flag")
        && expect(!zoom.updateOneNativeTick().has_value(),
                  "completed native zoom no longer consumes update ticks");
}

bool testNativeMapViewZoomDownSetsNativeEndpointFlag() {
    constexpr std::int32_t mapIndex = 31;
    constexpr float startScale = 0.8F;
    const NativeMapWorldPosition focus{850.0F, 690.0F};
    const auto scroll = nativeWorldToMapViewPosition(
        mapIndex, startScale, 1000.0F, 820.0F);
    if (!expect(scroll.has_value(),
                "map31 has a native scroll coordinate at scale 0.8")) {
        return false;
    }

    NativeMapViewZoomCursor zoom{};
    if (!expect(zoom.start(mapIndex, startScale, *scroll, focus)
                && zoom.direction() == -1,
                "startZoom chooses direction -1 when scale is above 0.75")) {
        return false;
    }
    auto step = zoom.updateOneNativeTick();
    if (!expect(step.has_value() && step->scale > 0.5F && step->active,
                "zoom-down keeps running before the lower endpoint")) {
        return false;
    }
    step = zoom.updateOneNativeTick();
    if (!expect(step.has_value()
                && std::fabs(step->scale - 0.6F) < 0.0001F
                && step->active,
                "the second native update reaches scale 0.6")) {
        return false;
    }
    step = zoom.updateOneNativeTick();
    if (!expect(step.has_value() && step->scale == 0.5F
                && !step->active && step->endpointFlagA688 == 1u,
                "zoom-down clamps at 0.5 and sets the native endpoint flag")) {
        return false;
    }
    return expect(!zoom.isActive()
                  && zoom.endpointFlagA688() == 1u,
                  "lower-endpoint zoom remains closed after completion");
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
        && testNativeDoubleTapZoomUsesDirectionAndTenPercentTicks()
        && testNativeMapViewPanUsesNativeOneTwoHundredthPointDelta()
        && testNativeMapViewPanReturnsFalseAtClampedEdges()
        && testNativeMapViewSetScrollLimitUsesStageSpecificBounds()
        && testNativeMapViewLimitScrollClampsBothCoordinates()
        && testNativeMapViewZoomAppliesSetScrollLimitAfterAnchor()
        && testNativeMapViewZoomUsesFocusAnchorAndNativeScrollTransform()
        && testNativeMapViewZoomDownSetsNativeEndpointFlag();
    if (!passed) return 1;
    std::cout << "[PASS] 13 native process15 deferred-tap/zoom test groups\n";
}
