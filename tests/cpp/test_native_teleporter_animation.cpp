#include "../../core/game/native_teleporter_animation.hpp"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>

using namespace hills_and_rivers::game;
using hills_and_rivers::resources::YasAnimationResource;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

YasAnimationResource makeAnimation(std::size_t frameCount) {
    YasAnimationResource resource{};
    resource.frames.resize(frameCount);
    for (auto& frame : resource.frames) {
        frame.durationTicks = 1;
    }
    return resource;
}

bool testNativeInMoveOutPhaseOrderAndFrameTiming() {
    const auto inbound = makeAnimation(29u);
    const auto move = makeAnimation(22u);
    const auto outbound = makeAnimation(15u);
    NativeTeleporterAnimationSequence sequence{};

    if (!expect(sequence.start(
            inbound, move, outbound, {0.0F, 0.0F}, {100.0F, 0.0F}),
            "sequence starts with all three YAS resources")) {
        return false;
    }

    for (std::size_t tick = 0; tick < inbound.frames.size(); ++tick) {
        const auto result = sequence.updateOneNativeTick();
        if (tick + 1u == inbound.frames.size()) {
            if (!expect(result == NativeTeleporterTick::phase_changed
                        && sequence.phase() == NativeTeleporterPhase::moving
                        && sequence.snapshot().movementTicks == 0u,
                        "the final inbound frame starts movement without moving on the same tick")) {
                return false;
            }
        } else if (!expect(result == NativeTeleporterTick::playing
                           && sequence.phase() == NativeTeleporterPhase::inbound,
                           "inbound YAS remains active until its native one-shot end")) {
            return false;
        }
    }

    for (std::uint32_t tick = 1u; tick <= 10u; ++tick) {
        const auto result = sequence.updateOneNativeTick();
        const auto state = sequence.snapshot();
        if (tick < 10u) {
            if (!expect(result == NativeTeleporterTick::playing
                        && state.phase == NativeTeleporterPhase::moving
                        && state.movementTicks == tick
                        && state.armyEffectPosition.x ==
                            static_cast<float>(tick) * 10.0F,
                        "movement advances by one tenth of the native vector per update")) {
                return false;
            }
        } else if (!expect(result == NativeTeleporterTick::phase_changed
                           && state.phase == NativeTeleporterPhase::outbound
                           && state.movementTicks == 10u
                           && state.armyEffectPosition.x == 100.0F,
                           "the tenth movement update reaches the endpoint and starts outbound")) {
            return false;
        }
    }

    for (std::size_t tick = 0; tick < outbound.frames.size(); ++tick) {
        const auto result = sequence.updateOneNativeTick();
        if (tick + 1u == outbound.frames.size()) {
            if (!expect(result == NativeTeleporterTick::completed
                        && sequence.isComplete(),
                        "the final outbound frame completes the native effect")) {
                return false;
            }
        } else if (!expect(result == NativeTeleporterTick::playing,
                           "outbound YAS remains active until its own one-shot end")) {
            return false;
        }
    }

    return expect(sequence.updateOneNativeTick() ==
                      NativeTeleporterTick::completed,
                  "completed teleporter remains terminal");
}

bool testNativeMovementUsesOnePointTwoUnitArrivalThreshold() {
    const auto inbound = makeAnimation(1u);
    const auto move = makeAnimation(1u);
    const auto outbound = makeAnimation(1u);

    NativeTeleporterAnimationSequence nearDestination{};
    if (!expect(nearDestination.start(
            inbound, move, outbound, {0.0F, 0.0F}, {1.0F, 0.0F}),
            "short-distance sequence starts")) {
        return false;
    }
    if (!expect(nearDestination.updateOneNativeTick() ==
                    NativeTeleporterTick::phase_changed,
                "one inbound tick enters movement")) {
        return false;
    }
    const auto arrival = nearDestination.updateOneNativeTick();
    const auto nearState = nearDestination.snapshot();
    if (!expect(arrival == NativeTeleporterTick::phase_changed
                && nearState.phase == NativeTeleporterPhase::outbound
                && nearState.movementTicks == 1u
                && nearState.armyEffectPosition.x > 0.0F
                && nearState.armyEffectPosition.x < 1.0F,
                "movement ends as soon as the remaining distance is at most 1.2")) {
        return false;
    }

    NativeTeleporterAnimationSequence zeroDistance{};
    if (!expect(zeroDistance.start(
            inbound, move, outbound, {4.0F, 9.0F}, {4.0F, 9.0F}),
            "zero-distance sequence starts")) {
        return false;
    }
    (void)zeroDistance.updateOneNativeTick();
    return expect(zeroDistance.updateOneNativeTick() ==
                      NativeTeleporterTick::phase_changed
                  && zeroDistance.phase() == NativeTeleporterPhase::outbound
                  && zeroDistance.snapshot().movementTicks == 1u,
                  "zero-distance native movement transitions after its first update");
}

bool testNativeTeleporterRejectsMissingOrInvalidResources() {
    const auto valid = makeAnimation(1u);
    const auto empty = makeAnimation(0u);
    NativeTeleporterAnimationSequence sequence{};

    const bool rejectsEmpty = !sequence.start(
        valid, empty, valid, {0.0F, 0.0F}, {1.0F, 1.0F});
    const bool rejectsNonFinite = !sequence.start(
        valid, valid, valid,
        {0.0F, 0.0F}, {std::numeric_limits<float>::infinity(), 1.0F});
    return expect(rejectsEmpty
                  && sequence.phase() == NativeTeleporterPhase::inactive,
                  "empty YAS resources prevent a partial sequence start")
        && expect(rejectsNonFinite
                  && sequence.phase() == NativeTeleporterPhase::inactive,
                  "non-finite BASE_DATA positions are rejected");
}

} // namespace

int main() {
    const bool passed =
        testNativeInMoveOutPhaseOrderAndFrameTiming()
        && testNativeMovementUsesOnePointTwoUnitArrivalThreshold()
        && testNativeTeleporterRejectsMissingOrInvalidResources();
    if (!passed) return 1;
    std::cout << "[PASS] 3 native Teleporter animation test groups\n";
}
