#pragma once

#include "../resources/yas_animation_resource.hpp"

#include <cstddef>
#include <cstdint>

namespace hills_and_rivers::game {

enum class NativeCannonAnimationPhase {
    inactive,
    target,
    shot,
    hit,
    complete
};

enum class NativeCannonAnimationTick {
    inactive,
    playing,
    phase_changed,
    completed
};

struct NativeCannonAnimationSnapshot {
    NativeCannonAnimationPhase phase{NativeCannonAnimationPhase::inactive};
    std::size_t frameIndex{0u};
    std::uint32_t nativeUpdateTicks{0u};
    bool textureReady{false};
};

// Native CannonAnimation mode 0: target -> shot -> hit. The three child
// YAS clips are updated once per Game::BombardFunc pass. The texture atlas is
// an independent renderer resource; absence of that atlas does not alter the
// native child completion order or the time at which gameplay damage resolves.
class NativeCannonAnimationSequence {
public:
    [[nodiscard]] bool start(
        const resources::YasAnimationResource& target,
        const resources::YasAnimationResource& shot,
        const resources::YasAnimationResource& hit,
        bool textureReady = false) noexcept {
        if (target.frames.empty() || shot.frames.empty() ||
            hit.frames.empty()) {
            reset();
            return false;
        }
        target_ = &target;
        shot_ = &shot;
        hit_ = &hit;
        textureReady_ = textureReady;
        nativeUpdateTicks_ = 0u;
        phase_ = NativeCannonAnimationPhase::target;
        if (!cursor_.start(
                *target_, resources::YasPlaybackMode::play_once_and_hide)) {
            reset();
            return false;
        }
        return true;
    }

    [[nodiscard]] NativeCannonAnimationTick updateOneNativeTick() noexcept {
        if (phase_ == NativeCannonAnimationPhase::inactive) {
            return NativeCannonAnimationTick::inactive;
        }
        if (phase_ == NativeCannonAnimationPhase::complete) {
            return NativeCannonAnimationTick::completed;
        }

        ++nativeUpdateTicks_;
        (void)cursor_.updateOneNativeTick();
        if (!cursor_.isPlayEnd()) {
            return NativeCannonAnimationTick::playing;
        }

        // updateTargetAnimation chains to playShotAnimation on the same
        // BombardFunc call, but the shot child receives its first update only
        // on the next Game::BombardFunc invocation.
        if (phase_ == NativeCannonAnimationPhase::target) {
            phase_ = NativeCannonAnimationPhase::shot;
            if (!cursor_.start(
                    *shot_, resources::YasPlaybackMode::play_once_and_hide)) {
                reset();
                return NativeCannonAnimationTick::inactive;
            }
            return NativeCannonAnimationTick::phase_changed;
        }
        if (phase_ == NativeCannonAnimationPhase::shot) {
            phase_ = NativeCannonAnimationPhase::hit;
            if (!cursor_.start(
                    *hit_, resources::YasPlaybackMode::play_once_and_hide)) {
                reset();
                return NativeCannonAnimationTick::inactive;
            }
            return NativeCannonAnimationTick::phase_changed;
        }

        phase_ = NativeCannonAnimationPhase::complete;
        return NativeCannonAnimationTick::completed;
    }

    [[nodiscard]] NativeCannonAnimationSnapshot snapshot() const noexcept {
        NativeCannonAnimationSnapshot result{};
        result.phase = phase_;
        result.frameIndex = cursor_.frameIndex();
        result.nativeUpdateTicks = nativeUpdateTicks_;
        result.textureReady = textureReady_;
        return result;
    }

    [[nodiscard]] NativeCannonAnimationPhase phase() const noexcept {
        return phase_;
    }

    [[nodiscard]] bool isComplete() const noexcept {
        return phase_ == NativeCannonAnimationPhase::complete;
    }

    [[nodiscard]] bool textureReady() const noexcept {
        return textureReady_;
    }

    void reset() noexcept {
        cursor_.stop();
        target_ = nullptr;
        shot_ = nullptr;
        hit_ = nullptr;
        textureReady_ = false;
        nativeUpdateTicks_ = 0u;
        phase_ = NativeCannonAnimationPhase::inactive;
    }

private:
    const resources::YasAnimationResource* target_{nullptr};
    const resources::YasAnimationResource* shot_{nullptr};
    const resources::YasAnimationResource* hit_{nullptr};
    resources::YasAnimationCursor cursor_{};
    std::uint32_t nativeUpdateTicks_{0u};
    NativeCannonAnimationPhase phase_{NativeCannonAnimationPhase::inactive};
    bool textureReady_{false};
};

} // namespace hills_and_rivers::game
