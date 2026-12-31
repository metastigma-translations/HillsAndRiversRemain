#pragma once

#include "../resources/yas_animation_resource.hpp"

#include <cstddef>
#include <cstdint>

namespace hills_and_rivers::game {

enum class NativeBombAnimationTick {
    inactive,
    playing,
    completed
};

struct NativeBombAnimationSnapshot {
    std::uint32_t nativeUpdateTicks{0u};
    std::size_t frameIndex{0u};
    bool complete{false};
    bool textureReady{false};
};

// BombAnimation owns a single YAS child at +0x04. playHitAnimation opens
// c_hit_001.yas, sets its target-position vector and calls play(1); update()
// advances this child once per native Game::updateBombItem() pass.
class NativeBombAnimationSequence {
public:
    [[nodiscard]] bool start(
        const resources::YasAnimationResource& hit,
        bool textureReady = false) noexcept {
        if (hit.frames.empty()) {
            reset();
            return false;
        }
        textureReady_ = textureReady;
        nativeUpdateTicks_ = 0u;
        complete_ = false;
        if (!cursor_.start(
                hit, resources::YasPlaybackMode::play_once_and_hide)) {
            reset();
            return false;
        }
        active_ = true;
        return true;
    }

    [[nodiscard]] NativeBombAnimationTick updateOneNativeTick() noexcept {
        if (complete_) return NativeBombAnimationTick::completed;
        if (!active_) return NativeBombAnimationTick::inactive;

        ++nativeUpdateTicks_;
        (void)cursor_.updateOneNativeTick();
        if (!cursor_.isPlayEnd()) return NativeBombAnimationTick::playing;

        complete_ = true;
        active_ = false;
        return NativeBombAnimationTick::completed;
    }

    [[nodiscard]] NativeBombAnimationSnapshot snapshot() const noexcept {
        return {
            nativeUpdateTicks_,
            cursor_.frameIndex(),
            complete_,
            textureReady_
        };
    }

    [[nodiscard]] bool active() const noexcept {
        return active_;
    }

    [[nodiscard]] bool isComplete() const noexcept {
        return complete_;
    }

    [[nodiscard]] bool textureReady() const noexcept {
        return textureReady_;
    }

    void reset() noexcept {
        cursor_.stop();
        active_ = false;
        complete_ = false;
        textureReady_ = false;
        nativeUpdateTicks_ = 0u;
    }

private:
    resources::YasAnimationCursor cursor_{};
    std::uint32_t nativeUpdateTicks_{0u};
    bool active_{false};
    bool complete_{false};
    bool textureReady_{false};
};

} // namespace hills_and_rivers::game
