#pragma once

#include "../resources/yas_animation_resource.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace hills_and_rivers::game {

struct NativeTeleporterPoint {
    float x{0.0F};
    float y{0.0F};
};

enum class NativeTeleporterPhase {
    inactive,
    inbound,
    moving,
    outbound,
    complete
};

enum class NativeTeleporterTick {
    inactive,
    playing,
    phase_changed,
    completed
};

struct NativeTeleporterSnapshot {
    NativeTeleporterPhase phase{NativeTeleporterPhase::inactive};
    NativeTeleporterPoint armyEffectPosition{};
    NativeTeleporterPoint animationPosition{};
    std::size_t frameIndex{0u};
    std::uint32_t movementTicks{0u};
    float movementProgress{0.0F};
};

// ItemEffect::playTeleportIn / Move / Out and updateTeleport* state machine.
// Each update is one native Game::updateItemEffect pass, not elapsed time.
// The supplied .yas resources must outlive this sequence.
class NativeTeleporterAnimationSequence {
public:
    [[nodiscard]] bool start(
        const resources::YasAnimationResource& inbound,
        const resources::YasAnimationResource& move,
        const resources::YasAnimationResource& outbound,
        NativeTeleporterPoint source,
        NativeTeleporterPoint destination) noexcept {
        if (inbound.frames.empty() || move.frames.empty() ||
            outbound.frames.empty() ||
            !std::isfinite(source.x) || !std::isfinite(source.y) ||
            !std::isfinite(destination.x) || !std::isfinite(destination.y)) {
            reset();
            return false;
        }

        inbound_ = &inbound;
        move_ = &move;
        outbound_ = &outbound;
        source_ = source;
        destination_ = destination;
        current_ = source;
        animationPosition_ = source;
        velocity_ = {
            (destination.x - source.x) / kNativeMovementDivisor,
            (destination.y - source.y) / kNativeMovementDivisor
        };
        movementTicks_ = 0u;
        phase_ = NativeTeleporterPhase::inbound;
        if (!cursor_.start(
                *inbound_, resources::YasPlaybackMode::play_once_and_hide)) {
            reset();
            return false;
        }
        return true;
    }

    [[nodiscard]] NativeTeleporterTick updateOneNativeTick() noexcept {
        switch (phase_) {
        case NativeTeleporterPhase::inactive:
            return NativeTeleporterTick::inactive;

        case NativeTeleporterPhase::inbound: {
            (void)cursor_.updateOneNativeTick();
            if (!cursor_.isPlayEnd()) return NativeTeleporterTick::playing;

            phase_ = NativeTeleporterPhase::moving;
            animationPosition_ = source_;
            if (!cursor_.start(*move_, resources::YasPlaybackMode::loop)) {
                reset();
                return NativeTeleporterTick::inactive;
            }
            return NativeTeleporterTick::phase_changed;
        }

        case NativeTeleporterPhase::moving: {
            // updateTeleportMove increments the first Vector2 by
            // (destination - source) / 10 before updating the YAS child.
            current_.x += velocity_.x;
            current_.y += velocity_.y;
            ++movementTicks_;
            (void)cursor_.updateOneNativeTick();

            // Native updateTeleportMove calls Animation::setPosition with
            // the second (destination) Vector2 on every movement update.
            animationPosition_ = destination_;
            const float dx = destination_.x - current_.x;
            const float dy = destination_.y - current_.y;
            if (std::hypot(dx, dy) > kNativeArrivalDistance) {
                return NativeTeleporterTick::playing;
            }

            // Animation::stop() is followed by close() for key 12. The
            // outbound one-shot is started on this same native update pass.
            cursor_.stop();
            phase_ = NativeTeleporterPhase::outbound;
            animationPosition_ = source_;
            if (!cursor_.start(
                    *outbound_,
                    resources::YasPlaybackMode::play_once_and_hide)) {
                reset();
                return NativeTeleporterTick::inactive;
            }
            return NativeTeleporterTick::phase_changed;
        }

        case NativeTeleporterPhase::outbound:
            (void)cursor_.updateOneNativeTick();
            if (!cursor_.isPlayEnd()) return NativeTeleporterTick::playing;
            phase_ = NativeTeleporterPhase::complete;
            return NativeTeleporterTick::completed;

        case NativeTeleporterPhase::complete:
            return NativeTeleporterTick::completed;
        }
        return NativeTeleporterTick::inactive;
    }

    [[nodiscard]] NativeTeleporterSnapshot snapshot() const noexcept {
        NativeTeleporterSnapshot result{};
        result.phase = phase_;
        result.armyEffectPosition = current_;
        result.animationPosition = animationPosition_;
        result.frameIndex = cursor_.frameIndex();
        result.movementTicks = movementTicks_;

        const float totalX = destination_.x - source_.x;
        const float totalY = destination_.y - source_.y;
        const float totalDistance = std::hypot(totalX, totalY);
        if (totalDistance <= 0.0F) {
            result.movementProgress =
                phase_ == NativeTeleporterPhase::moving ? 0.0F : 1.0F;
        } else {
            const float movedX = current_.x - source_.x;
            const float movedY = current_.y - source_.y;
            result.movementProgress = std::clamp(
                std::hypot(movedX, movedY) / totalDistance, 0.0F, 1.0F);
        }
        return result;
    }

    [[nodiscard]] NativeTeleporterPhase phase() const noexcept {
        return phase_;
    }

    [[nodiscard]] bool isComplete() const noexcept {
        return phase_ == NativeTeleporterPhase::complete;
    }

    void reset() noexcept {
        cursor_.stop();
        inbound_ = nullptr;
        move_ = nullptr;
        outbound_ = nullptr;
        source_ = {};
        destination_ = {};
        current_ = {};
        velocity_ = {};
        animationPosition_ = {};
        movementTicks_ = 0u;
        phase_ = NativeTeleporterPhase::inactive;
    }

private:
    static constexpr float kNativeMovementDivisor = 10.0F;
    static constexpr float kNativeArrivalDistance = 1.2F;

    const resources::YasAnimationResource* inbound_{nullptr};
    const resources::YasAnimationResource* move_{nullptr};
    const resources::YasAnimationResource* outbound_{nullptr};
    resources::YasAnimationCursor cursor_{};
    NativeTeleporterPoint source_{};
    NativeTeleporterPoint destination_{};
    NativeTeleporterPoint current_{};
    NativeTeleporterPoint velocity_{};
    NativeTeleporterPoint animationPosition_{};
    std::uint32_t movementTicks_{0u};
    NativeTeleporterPhase phase_{NativeTeleporterPhase::inactive};
};

} // namespace hills_and_rivers::game
