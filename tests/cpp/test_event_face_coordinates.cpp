#include "../../core/events/event_face_coordinates.hpp"
#include "../../core/events/event_face_texture_rect.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <optional>
#include <string>

namespace {

using hills_and_rivers::events::EventFaceCoordinateStatus;
using hills_and_rivers::events::kEventFaceOffsetByNameId;
using hills_and_rivers::events::kEventFaceHeight;
using hills_and_rivers::events::kEventFaceWidth;
using hills_and_rivers::events::resolveEventFaceCoordinates;

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

std::uint32_t floatBits(float value) {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

bool testAllSevenLowNameOffsetsUseNativeGridArithmetic() {
    for (std::size_t nameId = 0;
         nameId < kEventFaceOffsetByNameId.size();
         ++nameId) {
        const std::int32_t field3 =
            kEventFaceOffsetByNameId[nameId] + 5;
        const auto result = resolveEventFaceCoordinates(
            field3, static_cast<std::int32_t>(nameId));
        if (!expect(result.status == EventFaceCoordinateStatus::resolved
                        && result.lowNameIdBranch
                        && result.delta == std::optional<std::int64_t>{5}
                        && result.gridColumn == std::optional<std::int64_t>{1}
                        && result.gridRow == std::optional<std::int64_t>{2}
                        && result.rect.has_value()
                        && result.rect->x == kEventFaceWidth
                        && result.rect->y == 2.0F * kEventFaceHeight,
                    "low-name offset/grid mismatch at name ID " +
                        std::to_string(nameId))) {
            return false;
        }
    }
    return true;
}

bool testLowNameNegativeDeltaPreservesSignedRemainderAndTruncation() {
    const auto minusOne = resolveEventFaceCoordinates(4, 1);
    const auto minusThree = resolveEventFaceCoordinates(2, 1);
    const auto minusFive = resolveEventFaceCoordinates(0, 1);

    return expect(minusOne.status == EventFaceCoordinateStatus::resolved
                      && minusOne.delta == std::optional<std::int64_t>{-1}
                      && minusOne.gridColumn == std::optional<std::int64_t>{-1}
                      && minusOne.gridRow == std::optional<std::int64_t>{0}
                      && minusOne.rect->x == -kEventFaceWidth
                      && minusOne.rect->y == 0.0F,
                  "delta -1 keeps signed remainder -1 and quotient truncation to zero")
        && expect(minusThree.delta == std::optional<std::int64_t>{-3}
                      && minusThree.gridColumn == std::optional<std::int64_t>{-1}
                      && minusThree.gridRow == std::optional<std::int64_t>{-1}
                      && minusThree.rect->x == -kEventFaceWidth
                      && minusThree.rect->y == -kEventFaceHeight,
                  "delta -3 maps to column -1 and row -1, not floor(-1.5)")
        && expect(minusFive.delta == std::optional<std::int64_t>{-5}
                      && minusFive.gridColumn == std::optional<std::int64_t>{-1}
                      && minusFive.gridRow == std::optional<std::int64_t>{-2},
                  "delta -5 retains C/C++ signed division and remainder semantics");
}

bool testHighNameIdsUseRegularTwoColumnGridAndIgnoreField3() {
    const auto id7 = resolveEventFaceCoordinates(0, 7);
    const auto id8 = resolveEventFaceCoordinates(255, 8);
    const auto id9 = resolveEventFaceCoordinates(-99, 9);
    const auto id10 = resolveEventFaceCoordinates(42, 10);

    return expect(id7.status == EventFaceCoordinateStatus::resolved
                      && !id7.lowNameIdBranch
                      && id7.delta == std::optional<std::int64_t>{0}
                      && id7.gridColumn == std::optional<std::int64_t>{0}
                      && id7.gridRow == std::optional<std::int64_t>{0}
                      && id7.rect->x == 0.0F
                      && id7.rect->y == 0.0F,
                  "name ID 7 selects the first high-ID grid cell")
        && expect(id8.delta == std::optional<std::int64_t>{1}
                      && id8.gridColumn == std::optional<std::int64_t>{1}
                      && id8.gridRow == std::optional<std::int64_t>{0}
                      && id8.rect->x == kEventFaceWidth
                      && id8.rect->y == 0.0F,
                  "name ID 8 selects column 1, row 0")
        && expect(id9.delta == std::optional<std::int64_t>{2}
                      && id9.gridColumn == std::optional<std::int64_t>{0}
                      && id9.gridRow == std::optional<std::int64_t>{1}
                      && id9.rect->x == 0.0F
                      && id9.rect->y == kEventFaceHeight,
                  "name ID 9 selects column 0, row 1")
        && expect(id10.delta == std::optional<std::int64_t>{3}
                      && id10.gridColumn == std::optional<std::int64_t>{1}
                      && id10.gridRow == std::optional<std::int64_t>{1}
                      && id10.rect->x == kEventFaceWidth
                      && id10.rect->y == kEventFaceHeight,
                  "name ID 10 selects column 1, row 1 independent of field3");
}

bool testFaceTextureCropMapsToPixelRectWithoutClamping() {
    for (std::size_t nameId = 0;
         nameId < kEventFaceOffsetByNameId.size();
         ++nameId) {
        const auto native = resolveEventFaceCoordinates(
            kEventFaceOffsetByNameId[nameId],
            static_cast<std::int32_t>(nameId));
        if (!expect(native.rect.has_value(),
                    "native portrait crop is available for low name ID")) {
            return false;
        }
        const auto pixels = hills_and_rivers::events::resolveEventFacePixelRect(
            *native.rect, 256, 256);
        if (!expect(pixels.has_value()
                        && pixels->x == 0.0F
                        && pixels->y == 0.0F
                        && pixels->width == kEventFaceWidth * 256.0F
                        && pixels->height == kEventFaceHeight * 256.0F,
                    "normalized EventText face crop projects to the corresponding source pixels")) {
            return false;
        }
    }

    const auto negative = resolveEventFaceCoordinates(4, 1);
    const auto outOfBounds =
        hills_and_rivers::events::resolveEventFacePixelRect(
            *negative.rect, 256, 256);
    return expect(!outOfBounds.has_value(),
                  "invalid negative native crop is omitted rather than clamped")
        && expect(!hills_and_rivers::events::resolveEventFacePixelRect(
                      *resolveEventFaceCoordinates(0, 0).rect, 0, 256)
                      .has_value(),
                  "a zero-sized portrait texture cannot produce a crop");
}

bool testNativeDrawLeftPortraitAndNameGeometry() {
    using hills_and_rivers::events::resolveNativeEventFaceDestination;
    using hills_and_rivers::events::resolveNativeEventSpeakerNamePosition;

    const auto native = resolveNativeEventFaceDestination(480, 320);
    const auto doubled = resolveNativeEventFaceDestination(960, 640);
    const auto nativeName = resolveNativeEventSpeakerNamePosition(80.0F, 480, 320);
    const auto doubledName = resolveNativeEventSpeakerNamePosition(80.0F, 960, 640);
    return expect(native.has_value()
                      && native->x == 4.0F
                      && native->y == 160.0F
                      && native->width == 124.0F
                      && native->height == 148.0F,
                  "EventText::drawLeft() portrait destination is (4,160,124,148) at the native stage")
        && expect(doubled.has_value()
                      && doubled->x == 8.0F
                      && doubled->y == 320.0F
                      && doubled->width == 248.0F
                      && doubled->height == 296.0F,
                  "native face destination scales uniformly with a doubled render output")
        && expect(nativeName.has_value()
                      && nativeName->x == 345.0F
                      && nativeName->y == 184.0F
                      && doubledName.has_value()
                      && doubledName->x == 690.0F
                      && doubledName->y == 368.0F,
                  "EventText name texture is centered at x=385 and y=184 using its measured width")
        && expect(!resolveNativeEventFaceDestination(0, 320).has_value()
                      && !resolveNativeEventSpeakerNamePosition(-1.0F, 480, 320).has_value(),
                  "invalid output dimensions or negative projected label width are rejected");
}

bool testNativeDrawLeftWindowFrameSlices() {
    using hills_and_rivers::events::nativeEventTextLeftFrameBody;
    using hills_and_rivers::events::nativeEventTextLeftFrameBounds;
    using hills_and_rivers::events::resolveNativeEventTextLeftFrameSlices;

    const auto native = resolveNativeEventTextLeftFrameSlices(480, 320);
    const auto shifted = resolveNativeEventTextLeftFrameSlices(480, 320, 12);
    const auto doubled = resolveNativeEventTextLeftFrameSlices(960, 640);
    if (!expect(native.has_value() && native->size() == 6u,
                "native drawLeftSentence exposes six atlas nine-slice draws")) {
        return false;
    }

    constexpr std::array<hills_and_rivers::events::EventTextFrameSlice, 6>
        expected{{
            {{88.0F, 64.0F, 40.0F, 32.0F}, {272.0F, 172.0F, 40.0F, 32.0F}},
            {{88.0F, 32.0F, 8.0F, 32.0F}, {312.0F, 172.0F, 124.0F, 32.0F}},
            {{88.0F, 0.0F, 40.0F, 32.0F}, {436.0F, 172.0F, 40.0F, 32.0F}},
            {{8.0F, 0.0F, 32.0F, 112.0F}, {4.0F, 204.0F, 32.0F, 112.0F}},
            {{40.0F, 0.0F, 8.0F, 112.0F}, {36.0F, 204.0F, 408.0F, 112.0F}},
            {{48.0F, 0.0F, 32.0F, 112.0F}, {444.0F, 204.0F, 32.0F, 112.0F}}
        }};
    for (std::size_t i = 0; i < expected.size(); ++i) {
        const auto& actual = (*native)[i];
        const auto& want = expected[i];
        if (!expect(actual.source.x == want.source.x
                        && actual.source.y == want.source.y
                        && actual.source.width == want.source.width
                        && actual.source.height == want.source.height
                        && actual.destination.x == want.destination.x
                        && actual.destination.y == want.destination.y
                        && actual.destination.width == want.destination.width
                        && actual.destination.height == want.destination.height,
                    "native CommonWindow frame slice mismatch at index " +
                        std::to_string(i))) {
            return false;
        }
    }

    const auto bounds = nativeEventTextLeftFrameBounds(480, 320);
    const auto body = nativeEventTextLeftFrameBody(480, 320);
    const auto shiftedBounds = nativeEventTextLeftFrameBounds(480, 320, 12);
    return expect(bounds.x == 4.0F && bounds.y == 172.0F
                      && bounds.width == 472.0F && bounds.height == 144.0F,
                  "native EventText left frame bounds are (4,172,472,144)")
        && expect(body.x == 36.0F && body.y == 204.0F
                      && body.width == 408.0F && body.height == 112.0F,
                  "native EventText message body is (36,204,408,112)")
        && expect(shiftedBounds.y == 160.0F
                      && shifted->at(0).destination.y == 160.0F
                      && shifted->at(3).destination.y == 192.0F,
                  "EventText +0x20 offsets the top and body slices together")
        && expect(doubled.has_value()
                      && doubled->at(0).destination.x == 544.0F
                      && doubled->at(0).destination.y == 344.0F
                      && doubled->at(4).destination.width == 816.0F,
                  "native six-slice frame scales with a doubled render output")
        && expect(!resolveNativeEventTextLeftFrameSlices(0, 320).has_value(),
                  "invalid output dimensions reject native frame layout");
}

bool testNativeDrawRightWindowFrameAndPortraitGeometry() {
    using hills_and_rivers::events::nativeEventTextRightFrameBody;
    using hills_and_rivers::events::nativeEventTextRightFrameBounds;
    using hills_and_rivers::events::resolveNativeEventTextRightFaceDestination;
    using hills_and_rivers::events::resolveNativeEventTextRightFrameSlices;
    using hills_and_rivers::events::resolveNativeEventRightSpeakerNamePosition;
    using hills_and_rivers::events::resolveNativeEventTextFrameMode;
    using hills_and_rivers::events::NativeEventTextFrameMode;

    const auto native = resolveNativeEventTextRightFrameSlices(480, 320);
    const auto doubled = resolveNativeEventTextRightFrameSlices(960, 640);
    if (!expect(native.has_value() && native->size() == 6u,
                "native drawRightSentence exposes six atlas nine-slice draws")) {
        return false;
    }

    constexpr std::array<hills_and_rivers::events::EventTextFrameSlice, 6>
        expected{{
            {{88.0F, 0.0F, 40.0F, 32.0F}, {4.0F, 21.0F, 40.0F, 32.0F}},
            {{88.0F, 32.0F, 8.0F, 32.0F}, {44.0F, 21.0F, 124.0F, 32.0F}},
            {{88.0F, 64.0F, 40.0F, 32.0F}, {168.0F, 21.0F, 40.0F, 32.0F}},
            {{8.0F, 0.0F, 32.0F, 112.0F}, {4.0F, 53.0F, 32.0F, 112.0F}},
            {{40.0F, 0.0F, 8.0F, 112.0F}, {36.0F, 53.0F, 408.0F, 112.0F}},
            {{48.0F, 0.0F, 32.0F, 112.0F}, {444.0F, 53.0F, 32.0F, 112.0F}}
        }};
    for (std::size_t i = 0; i < expected.size(); ++i) {
        const auto& actual = (*native)[i];
        const auto& want = expected[i];
        if (!expect(actual.source.x == want.source.x
                        && actual.source.y == want.source.y
                        && actual.source.width == want.source.width
                        && actual.source.height == want.source.height
                        && actual.destination.x == want.destination.x
                        && actual.destination.y == want.destination.y
                        && actual.destination.width == want.destination.width
                        && actual.destination.height == want.destination.height,
                    "native right CommonWindow slice mismatch at index " +
                        std::to_string(i))) {
            return false;
        }
    }

    const auto bounds = nativeEventTextRightFrameBounds(480, 320);
    const auto body = nativeEventTextRightFrameBody(480, 320);
    const auto face = resolveNativeEventTextRightFaceDestination(480, 320);
    const auto doubledFace = resolveNativeEventTextRightFaceDestination(960, 640);
    const auto name = resolveNativeEventRightSpeakerNamePosition(80.0F, 480, 320);
    const auto doubledName =
        resolveNativeEventRightSpeakerNamePosition(80.0F, 960, 640);
    return expect(bounds.x == 4.0F && bounds.y == 21.0F
                      && bounds.width == 472.0F && bounds.height == 144.0F,
                  "native right frame bounds are (4,21,472,144)")
        && expect(body.x == 36.0F && body.y == 53.0F
                      && body.width == 408.0F && body.height == 112.0F,
                  "native right message body is (36,53,408,112)")
        && expect(face.has_value()
                      && face->x == 348.0F && face->y == 9.0F
                      && face->width == 124.0F && face->height == 148.0F,
                  "native drawRight portrait destination is (348,9,124,148)")
        && expect(doubledFace.has_value()
                      && doubledFace->x == 696.0F && doubledFace->y == 18.0F
                      && doubledFace->width == 248.0F
                      && doubledFace->height == 296.0F,
                  "right portrait destination scales with doubled output")
        && expect(name.has_value() && name->x == 55.0F && name->y == 33.0F
                      && doubledName.has_value()
                      && doubledName->x == 110.0F && doubledName->y == 66.0F,
                  "right speaker name is centered at (95,33)")
        && expect(doubled.has_value()
                      && doubled->at(0).destination.x == 8.0F
                      && doubled->at(0).destination.y == 42.0F
                      && doubled->at(4).destination.width == 816.0F,
                  "right frame slices scale with doubled output")
        && expect(resolveNativeEventTextFrameMode(0) == NativeEventTextFrameMode::left
                      && resolveNativeEventTextFrameMode(1) == NativeEventTextFrameMode::right
                      && resolveNativeEventTextFrameMode(2) == NativeEventTextFrameMode::none
                      && resolveNativeEventTextFrameMode(1, true) == NativeEventTextFrameMode::none,
                  "EventText::draw selects left/right from +0x30 and respects +0x16 suppression")
        && expect(!resolveNativeEventTextRightFrameSlices(0, 320).has_value()
                      && !resolveNativeEventRightSpeakerNamePosition(-1.0F, 480, 320).has_value(),
                  "invalid right layout dimensions are rejected");
}

bool testNativeEventTextFrameVisibilityLifecycle() {
    using hills_and_rivers::events::NativeEventTextFrameMode;
    using hills_and_rivers::events::NativeEventTextFrameVisibility;
    using hills_and_rivers::events::resolveNativeEventTextFrameMode;

    NativeEventTextFrameVisibility visibility;
    const auto visibleLeft = [&]() {
        return resolveNativeEventTextFrameMode(0, visibility.suppressed());
    };
    const auto visibleRight = [&]() {
        return resolveNativeEventTextFrameMode(1, visibility.suppressed());
    };

    if (!expect(!visibility.suppressed()
                    && visibleLeft() == NativeEventTextFrameMode::left
                    && visibleRight() == NativeEventTextFrameMode::right,
                "show starts with the native EventText frame visible")) {
        return false;
    }

    visibility.touchEnd(true);
    if (!expect(!visibility.suppressed()
                    && visibleLeft() == NativeEventTextFrameMode::left,
                "touchEnd keeps the frame when another EventData record exists")) {
        return false;
    }

    visibility.touchEnd(false);
    if (!expect(visibility.suppressed()
                    && visibleLeft() == NativeEventTextFrameMode::none
                    && visibleRight() == NativeEventTextFrameMode::none,
                "touchEnd suppresses both frames at the end of EventData")) {
        return false;
    }

    visibility.add();
    if (!expect(!visibility.suppressed()
                    && visibleRight() == NativeEventTextFrameMode::right,
                "EventText::add restores the selected frame")) {
        return false;
    }

    visibility.skip();
    if (!expect(visibility.suppressed()
                    && visibleLeft() == NativeEventTextFrameMode::none,
                "EventText::skip suppresses the current frame")) {
        return false;
    }

    visibility.touchEnd(true);
    if (!expect(visibility.suppressed(),
                "touchEnd with a next record does not clear skip suppression")) {
        return false;
    }

    visibility.add();
    visibility.touchEnd(false);
    visibility.show();
    return expect(!visibility.suppressed()
                      && visibleLeft() == NativeEventTextFrameMode::left,
                  "a new EventText::show clears the suppression latch");
}

bool testNativeBinary32DimensionsAndMissingNameStates() {
    const auto resolved = resolveEventFaceCoordinates(12, 8);
    const auto noName = resolveEventFaceCoordinates(12, -1);
    const auto unavailable = resolveEventFaceCoordinates(12, std::nullopt);

    return expect(floatBits(kEventFaceWidth) == 0x3EFDFEFEu
                      && floatBits(kEventFaceHeight) == 0x3E940000u
                      && resolved.rect.has_value()
                      && floatBits(resolved.rect->width) == 0x3EFDFEFEu
                      && floatBits(resolved.rect->height) == 0x3E940000u,
                  "rectangle dimensions preserve exact native binary32 bit patterns")
        && expect(noName.status == EventFaceCoordinateStatus::no_name
                      && !noName.rect.has_value(),
                  "negative name-ID sentinel does not synthesize a face rectangle")
        && expect(unavailable.status ==
                      EventFaceCoordinateStatus::name_id_unavailable
                      && !unavailable.rect.has_value(),
                  "an unresolved dictionary key stays distinct from a no-name sentinel");
}

} // namespace

int main() {
    const bool passed =
        testAllSevenLowNameOffsetsUseNativeGridArithmetic()
        && testLowNameNegativeDeltaPreservesSignedRemainderAndTruncation()
        && testHighNameIdsUseRegularTwoColumnGridAndIgnoreField3()
        && testFaceTextureCropMapsToPixelRectWithoutClamping()
        && testNativeDrawLeftPortraitAndNameGeometry()
        && testNativeDrawLeftWindowFrameSlices()
        && testNativeDrawRightWindowFrameAndPortraitGeometry()
        && testNativeEventTextFrameVisibilityLifecycle()
        && testNativeBinary32DimensionsAndMissingNameStates();
    if (!passed) return 1;
    std::cout << "[PASS] 9 EventText frame/face-coordinate test groups\n";
}
