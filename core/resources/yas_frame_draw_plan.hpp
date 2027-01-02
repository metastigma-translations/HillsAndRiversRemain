#pragma once

// Platform-neutral projection of one YAS frame into ordered draw commands.
// Texture ownership/decoding and the final renderer remain platform adapters.

#include "yas_animation_resource.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace hills_and_rivers::resources {

enum class YasFrameDrawPlanError {
    none,
    frame_index_out_of_range,
    texture_record_index_out_of_range,
    texture_name_slot_out_of_range,
    invalid_animation_origin
};

struct YasAnimationDrawOrigin {
    // Position supplied to the native Animation owner, in its local map space.
    float x{0.0F};
    float y{0.0F};
};

struct YasFrameDrawCommand {
    std::uint32_t textureRecordIndex{0u};
    std::string textureName{};

    float destinationX{0.0F};
    float destinationY{0.0F};
    std::int32_t destinationWidth{0};
    std::int32_t destinationHeight{0};

    std::int32_t sourceX{0};
    std::int32_t sourceY{0};
    std::int32_t sourceWidth{0};
    std::int32_t sourceHeight{0};

    bool flipHorizontal{false};
    bool flipVertical{false};
    std::uint8_t modulation{0};
};

struct YasFrameDrawPlan {
    YasFrameDrawPlanError error{YasFrameDrawPlanError::none};
    std::vector<YasFrameDrawCommand> commands{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return error == YasFrameDrawPlanError::none;
    }
};

[[nodiscard]] inline std::int32_t yasAbsoluteSignedSize(
    std::int16_t value) noexcept {
    const std::int32_t wide = static_cast<std::int32_t>(value);
    return wide < 0 ? -wide : wide;
}

// Mirrors Animation::draw's frame-reference/texture-record traversal without
// depending on SDL or assuming that the referenced atlas is available.
// Records remain in frame order; each record is expanded across animation
// origins in origin order, matching the native multi-position draw path.
// A nonnegative source width uses the owning Animation's horizontal-flip
// fallback flag; negative source width forces the horizontal flip. The
// source-height sign independently controls the vertical flip.
[[nodiscard]] inline YasFrameDrawPlan buildYasFrameDrawPlan(
    const YasAnimationResource& resource,
    std::size_t frameIndex,
    const std::vector<YasAnimationDrawOrigin>& origins,
    bool animationHorizontalFlip = false) {
    YasFrameDrawPlan result{};
    if (frameIndex >= resource.frames.size()) {
        result.error = YasFrameDrawPlanError::frame_index_out_of_range;
        return result;
    }

    for (const YasAnimationDrawOrigin& origin : origins) {
        if (!std::isfinite(origin.x) || !std::isfinite(origin.y)) {
            result.error = YasFrameDrawPlanError::invalid_animation_origin;
            result.commands.clear();
            return result;
        }
    }

    const YasFrame& frame = resource.frames[frameIndex];
    for (const std::uint32_t textureRecordIndex : frame.textureRecordIndices) {
        if (textureRecordIndex >= resource.textureRecords.size()) {
            result.error =
                YasFrameDrawPlanError::texture_record_index_out_of_range;
            result.commands.clear();
            return result;
        }

        const YasTextureRecord& record =
            resource.textureRecords[textureRecordIndex];
        if (record.nameSlot >= resource.textureNames.size()) {
            result.error = YasFrameDrawPlanError::texture_name_slot_out_of_range;
            result.commands.clear();
            return result;
        }

        for (const YasAnimationDrawOrigin& origin : origins) {
            YasFrameDrawCommand command{};
            command.textureRecordIndex = textureRecordIndex;
            command.textureName = resource.textureNames[record.nameSlot];
            command.destinationX =
                origin.x + static_cast<float>(record.drawX);
            command.destinationY =
                origin.y + static_cast<float>(record.drawY);
            command.destinationWidth =
                static_cast<std::int32_t>(record.drawWidth);
            command.destinationHeight =
                static_cast<std::int32_t>(record.drawHeight);
            command.sourceX = static_cast<std::int32_t>(record.sourceX);
            command.sourceY = static_cast<std::int32_t>(record.sourceY);
            command.sourceWidth =
                yasAbsoluteSignedSize(record.sourceWidthSigned);
            command.sourceHeight =
                yasAbsoluteSignedSize(record.sourceHeightSigned);
            command.flipHorizontal =
                record.sourceWidthSigned < 0 || animationHorizontalFlip;
            command.flipVertical = record.sourceHeightSigned < 0;
            command.modulation = record.modulation;
            result.commands.push_back(std::move(command));
        }
    }

    return result;
}

} // namespace hills_and_rivers::resources
