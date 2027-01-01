#pragma once

// One native ItemEffect Animation shared across an ordered list of draw
// origins (ItemEffect::drawHold / drawShield).
#include "../resources/yas_frame_draw_plan.hpp"

#include <cstddef>
#include <utility>
#include <vector>

namespace hills_and_rivers::game {

struct NativeMultiPositionItemEffectSnapshot {
    bool active{false};
    std::size_t frameIndex{0u};
    std::vector<resources::YasAnimationDrawOrigin> origins{};
};

class NativeMultiPositionItemEffectAnimation {
public:
    [[nodiscard]] bool start(
        const resources::YasAnimationResource& resource,
        std::vector<resources::YasAnimationDrawOrigin> origins,
        resources::YasPlaybackMode mode = resources::YasPlaybackMode::loop) noexcept {
        resource_ = &resource;
        playbackMode_ = mode;
        origins_ = std::move(origins);
        active_ = !origins_.empty() &&
            cursor_.start(resource, playbackMode_);
        if (!active_) origins_.clear();
        return active_;
    }

    // The native owner refreshes its position vector independently from the
    // animation clock. Keep the current frame while the set of affected
    // objects changes; an empty native list closes this visual owner.
    void setOrigins(
        std::vector<resources::YasAnimationDrawOrigin> origins) noexcept {
        origins_ = std::move(origins);
        if (origins_.empty()) {
            cursor_.stop();
            active_ = false;
            return;
        }
        if (!active_ && resource_ != nullptr) {
            active_ = cursor_.start(*resource_, playbackMode_);
        }
    }

    [[nodiscard]] resources::YasPlaybackUpdate
    updateOneNativeTick() noexcept {
        if (!active_) return resources::YasPlaybackUpdate::not_started;
        const auto update = cursor_.updateOneNativeTick();
        if (update == resources::YasPlaybackUpdate::not_started ||
            (update == resources::YasPlaybackUpdate::completed &&
             playbackMode_ ==
                 resources::YasPlaybackMode::play_once_and_hide)) {
            active_ = false;
            origins_.clear();
        }
        return update;
    }

    [[nodiscard]] NativeMultiPositionItemEffectSnapshot snapshot() const {
        NativeMultiPositionItemEffectSnapshot result{};
        result.active = active_ && cursor_.visible();
        result.frameIndex = cursor_.frameIndex();
        if (result.active) result.origins = origins_;
        return result;
    }

    void reset() noexcept {
        cursor_.stop();
        active_ = false;
        resource_ = nullptr;
        playbackMode_ = resources::YasPlaybackMode::loop;
        origins_.clear();
    }

private:
    const resources::YasAnimationResource* resource_{nullptr};
    resources::YasAnimationCursor cursor_{};
    resources::YasPlaybackMode playbackMode_{resources::YasPlaybackMode::loop};
    std::vector<resources::YasAnimationDrawOrigin> origins_{};
    bool active_{false};
};

} // namespace hills_and_rivers::game
