#pragma once

#include "../resources/yas_animation_resource.hpp"

#include <cstddef>
#include <cstdint>

namespace hills_and_rivers::game {

enum class NativeLavaCannonPhase {
    inactive,
    shot,
    hit,
    complete
};

enum class NativeLavaCannonTick {
    inactive,
    playing,
    phase_changed,
    completed
};

struct NativeLavaCannonPoint {
    float x{0.0F};
    float y{0.0F};
};

struct NativeLavaCannonAnimationSnapshot {
    NativeLavaCannonPhase phase{NativeLavaCannonPhase::inactive};
    NativeLavaCannonPoint shotPosition{};
    NativeLavaCannonPoint hitPosition{};
    std::size_t frameIndex{0u};
    std::uint32_t nativeUpdateTicks{0u};
    bool textureReady{false};
};

// The four actual Free Map opcode-18 selector-16/mode-0 payload pairs.
// Other pairs use the native (0,0) second-vector default.
[[nodiscard]] inline NativeLavaCannonPoint nativeLavaCannonHitPoint(
    std::int32_t argument1,
    std::int32_t argument2) noexcept {
    if (argument1 == 1 && argument2 == 1) return {344.0F, 264.0F};
    if (argument1 == 3 && argument2 == 3) return {664.0F, 552.0F};
    if (argument1 == 5 && argument2 == 4) return {984.0F, 696.0F};
    if (argument1 == 7 && argument2 == 5) return {1304.0F, 840.0F};
    return {};
}

// Script::playLava sets CannonAnimation mode 1 on the second Game-owned
// instance (+0x4B68): shot child +0xCC using c_sho_001, then hit child +0x194
// using c_hit_002. Game::updateLavaAnimation advances one child update per
// process-9 GamePlay update; this is independent from Cannon mode0/BombardFunc.
class NativeLavaCannonAnimationSequence {
public:
    [[nodiscard]] bool start(
        const resources::YasAnimationResource& shot,
        const resources::YasAnimationResource& hit,
        NativeLavaCannonPoint shotPosition,
        NativeLavaCannonPoint hitPosition,
        bool textureReady = false) noexcept {
        if (shot.frames.empty() || hit.frames.empty()) {
            reset();
            return false;
        }
        shot_ = &shot;
        hit_ = &hit;
        shotPosition_ = shotPosition;
        hitPosition_ = hitPosition;
        textureReady_ = textureReady;
        nativeUpdateTicks_ = 0u;
        phase_ = NativeLavaCannonPhase::shot;
        if (!cursor_.start(
                *shot_, resources::YasPlaybackMode::play_once_and_hide)) {
            reset();
            return false;
        }
        return true;
    }

    [[nodiscard]] NativeLavaCannonTick updateOneNativeTick() noexcept {
        if (phase_ == NativeLavaCannonPhase::inactive) {
            return NativeLavaCannonTick::inactive;
        }
        if (phase_ == NativeLavaCannonPhase::complete) {
            return NativeLavaCannonTick::completed;
        }

        ++nativeUpdateTicks_;
        (void)cursor_.updateOneNativeTick();
        if (!cursor_.isPlayEnd()) return NativeLavaCannonTick::playing;

        if (phase_ == NativeLavaCannonPhase::shot) {
            phase_ = NativeLavaCannonPhase::hit;
            if (!cursor_.start(
                    *hit_, resources::YasPlaybackMode::play_once_and_hide)) {
                reset();
                return NativeLavaCannonTick::inactive;
            }
            return NativeLavaCannonTick::phase_changed;
        }

        phase_ = NativeLavaCannonPhase::complete;
        return NativeLavaCannonTick::completed;
    }

    [[nodiscard]] NativeLavaCannonAnimationSnapshot snapshot() const noexcept {
        return {
            phase_,
            shotPosition_,
            hitPosition_,
            cursor_.frameIndex(),
            nativeUpdateTicks_,
            textureReady_
        };
    }

    [[nodiscard]] NativeLavaCannonPhase phase() const noexcept {
        return phase_;
    }

    [[nodiscard]] bool isComplete() const noexcept {
        return phase_ == NativeLavaCannonPhase::complete;
    }

    [[nodiscard]] bool textureReady() const noexcept {
        return textureReady_;
    }

    void reset() noexcept {
        cursor_.stop();
        shot_ = nullptr;
        hit_ = nullptr;
        shotPosition_ = {};
        hitPosition_ = {};
        textureReady_ = false;
        nativeUpdateTicks_ = 0u;
        phase_ = NativeLavaCannonPhase::inactive;
    }

private:
    const resources::YasAnimationResource* shot_{nullptr};
    const resources::YasAnimationResource* hit_{nullptr};
    resources::YasAnimationCursor cursor_{};
    NativeLavaCannonPoint shotPosition_{};
    NativeLavaCannonPoint hitPosition_{};
    std::uint32_t nativeUpdateTicks_{0u};
    NativeLavaCannonPhase phase_{NativeLavaCannonPhase::inactive};
    bool textureReady_{false};
};

} // namespace hills_and_rivers::game
