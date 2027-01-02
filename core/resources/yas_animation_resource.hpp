#pragma once

// Bounds-checked parser for the native YAS animation resource container.
// Rendering and texture ownership remain platform adapters.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <limits>
#include <fstream>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace hills_and_rivers::resources {

inline constexpr std::size_t kYasHeaderSize = 32u;
inline constexpr std::size_t kYasNameSlotSize = 32u;
inline constexpr std::size_t kYasTextureRecordSize = 32u;
inline constexpr std::size_t kYasFramePrefixSize = 8u;

enum class YasParseError {
    none,
    truncated_header,
    invalid_signature,
    invalid_section_offset,
    invalid_name_table_size,
    invalid_texture_table_size,
    section_bounds_mismatch,
    invalid_name_slot,
    unterminated_name_slot,
    invalid_texture_name_reference,
    frame_count_exceeds_section,
    truncated_frame_record,
    negative_texture_reference_count,
    truncated_frame_references,
    invalid_texture_record_reference,
    unconsumed_frame_data,
    file_size_unavailable,
    file_open_failed,
    file_too_large,
    file_read_failed
};

struct YasTextureRecord {
    std::uint32_t nameSlot{0};
    std::int16_t drawX{0};
    std::int16_t drawY{0};
    std::uint16_t unknown08{0};
    std::uint16_t unknown0A{0};
    std::int16_t drawWidth{0};
    std::int16_t drawHeight{0};
    std::int16_t sourceX{0};
    std::int16_t sourceY{0};
    std::int16_t sourceWidthSigned{0};
    std::int16_t sourceHeightSigned{0};
    std::uint16_t unknown18{0};
    std::uint16_t unknown1A{0};
    std::array<std::uint8_t, 3> opaqueBytes1C1E{{0, 0, 0}};
    std::uint8_t modulation{0};
};

struct YasFrame {
    std::int8_t durationTicks{0};
    std::array<std::uint8_t, 3> unknownHeaderBytes{{0, 0, 0}};
    std::array<std::uint8_t, 3> unknownPaddingBytes{{0, 0, 0}};
    std::vector<std::uint32_t> textureRecordIndices{};
};

struct YasAnimationResource {
    std::uint32_t versionField{0};
    std::uint32_t unknownHeaderWord{0};
    std::uint32_t sectionsOffset{0};
    std::vector<std::string> textureNames{};
    std::vector<YasTextureRecord> textureRecords{};
    std::vector<YasFrame> frames{};
    std::size_t fileSize{0};
};

struct YasParseResult {
    YasParseError error{YasParseError::none};
    std::size_t errorOffset{0};
    std::optional<YasAnimationResource> resource{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return error == YasParseError::none && resource.has_value();
    }
};

namespace yas_detail {

inline std::uint16_t readU16(const std::vector<std::uint8_t>& bytes,
                             std::size_t offset) noexcept {
    return static_cast<std::uint16_t>(bytes[offset]) |
        static_cast<std::uint16_t>(
            static_cast<std::uint16_t>(bytes[offset + 1u]) << 8u);
}

inline std::int16_t readS16(const std::vector<std::uint8_t>& bytes,
                            std::size_t offset) noexcept {
    const std::uint16_t value = readU16(bytes, offset);
    std::int16_t result = 0;
    static_assert(sizeof(result) == sizeof(value), "unexpected int16 width");
    std::memcpy(&result, &value, sizeof(result));
    return result;
}

inline std::uint32_t readU32(const std::vector<std::uint8_t>& bytes,
                             std::size_t offset) noexcept {
    return static_cast<std::uint32_t>(bytes[offset]) |
        (static_cast<std::uint32_t>(bytes[offset + 1u]) << 8u) |
        (static_cast<std::uint32_t>(bytes[offset + 2u]) << 16u) |
        (static_cast<std::uint32_t>(bytes[offset + 3u]) << 24u);
}

inline std::int8_t readS8(std::uint8_t value) noexcept {
    std::int8_t result = 0;
    static_assert(sizeof(result) == sizeof(value), "unexpected int8 width");
    std::memcpy(&result, &value, sizeof(result));
    return result;
}

inline YasParseResult fail(YasParseError error, std::size_t offset) {
    YasParseResult result{};
    result.error = error;
    result.errorOffset = offset;
    return result;
}

} // namespace yas_detail

// The native container uses a 32-byte header, 32-byte texture-name slots,
// 32-byte texture records and variable-length frame records. Every offset and
// index is validated before it is exposed to a renderer.
[[nodiscard]] inline YasParseResult parseYasAnimation(
    const std::vector<std::uint8_t>& bytes) {
    using namespace yas_detail;

    if (bytes.size() < kYasHeaderSize) {
        return fail(YasParseError::truncated_header, bytes.size());
    }
    if (bytes[0] != static_cast<std::uint8_t>('Y') ||
        bytes[1] != static_cast<std::uint8_t>('A') ||
        bytes[2] != static_cast<std::uint8_t>('S') ||
        bytes[3] != 0u) {
        return fail(YasParseError::invalid_signature, 0u);
    }

    const std::uint32_t version = readU32(bytes, 0x04u);
    const std::uint32_t unknown = readU32(bytes, 0x08u);
    const std::uint32_t frameCount = readU32(bytes, 0x0Cu);
    const std::uint32_t sectionsOffset = readU32(bytes, 0x10u);
    const std::uint32_t nameBytes = readU32(bytes, 0x14u);
    const std::uint32_t textureBytes = readU32(bytes, 0x18u);
    const std::uint32_t frameBytes = readU32(bytes, 0x1Cu);

    if (sectionsOffset < kYasHeaderSize || sectionsOffset > bytes.size()) {
        return fail(YasParseError::invalid_section_offset, 0x10u);
    }
    if (nameBytes % kYasNameSlotSize != 0u) {
        return fail(YasParseError::invalid_name_table_size, 0x14u);
    }
    if (textureBytes % kYasTextureRecordSize != 0u) {
        return fail(YasParseError::invalid_texture_table_size, 0x18u);
    }

    const std::uint64_t sectionEnd =
        static_cast<std::uint64_t>(sectionsOffset) +
        static_cast<std::uint64_t>(nameBytes) +
        static_cast<std::uint64_t>(textureBytes) +
        static_cast<std::uint64_t>(frameBytes);
    if (sectionEnd != bytes.size()) {
        return fail(YasParseError::section_bounds_mismatch, 0x14u);
    }

    const std::size_t nameCount =
        static_cast<std::size_t>(nameBytes / kYasNameSlotSize);
    const std::size_t textureCount =
        static_cast<std::size_t>(textureBytes / kYasTextureRecordSize);
    const std::size_t namesStart = sectionsOffset;
    const std::size_t texturesStart = namesStart + nameBytes;
    const std::size_t framesStart = texturesStart + textureBytes;
    const std::size_t framesEnd = framesStart + frameBytes;

    if (frameCount > frameBytes / kYasFramePrefixSize) {
        return fail(YasParseError::frame_count_exceeds_section, 0x0Cu);
    }

    YasAnimationResource resource{};
    resource.versionField = version;
    resource.unknownHeaderWord = unknown;
    resource.sectionsOffset = sectionsOffset;
    resource.fileSize = bytes.size();
    resource.textureNames.reserve(nameCount);
    resource.textureRecords.reserve(textureCount);
    resource.frames.reserve(frameCount);

    for (std::size_t slot = 0; slot < nameCount; ++slot) {
        const std::size_t slotOffset =
            namesStart + slot * kYasNameSlotSize;
        const auto begin = bytes.begin() +
            static_cast<std::vector<std::uint8_t>::difference_type>(slotOffset);
        const auto end = begin +
            static_cast<std::vector<std::uint8_t>::difference_type>(
                kYasNameSlotSize);
        const auto nul = std::find(begin, end, static_cast<std::uint8_t>(0));
        if (nul == end) {
            return fail(YasParseError::unterminated_name_slot, slotOffset);
        }
        resource.textureNames.emplace_back(
            begin, nul);
    }

    for (std::size_t index = 0; index < textureCount; ++index) {
        const std::size_t offset =
            texturesStart + index * kYasTextureRecordSize;
        YasTextureRecord record{};
        record.nameSlot = readU32(bytes, offset);
        if (record.nameSlot >= nameCount) {
            return fail(YasParseError::invalid_texture_name_reference, offset);
        }
        record.drawX = readS16(bytes, offset + 0x04u);
        record.drawY = readS16(bytes, offset + 0x06u);
        record.unknown08 = readU16(bytes, offset + 0x08u);
        record.unknown0A = readU16(bytes, offset + 0x0Au);
        record.drawWidth = readS16(bytes, offset + 0x0Cu);
        record.drawHeight = readS16(bytes, offset + 0x0Eu);
        record.sourceX = readS16(bytes, offset + 0x10u);
        record.sourceY = readS16(bytes, offset + 0x12u);
        record.sourceWidthSigned = readS16(bytes, offset + 0x14u);
        record.sourceHeightSigned = readS16(bytes, offset + 0x16u);
        record.unknown18 = readU16(bytes, offset + 0x18u);
        record.unknown1A = readU16(bytes, offset + 0x1Au);
        record.opaqueBytes1C1E = {{
            bytes[offset + 0x1Cu],
            bytes[offset + 0x1Du],
            bytes[offset + 0x1Eu]
        }};
        record.modulation = bytes[offset + 0x1Fu];
        resource.textureRecords.push_back(record);
    }

    std::size_t cursor = framesStart;
    for (std::uint32_t frameIndex = 0; frameIndex < frameCount; ++frameIndex) {
        if (cursor > framesEnd ||
            framesEnd - cursor < kYasFramePrefixSize) {
            return fail(YasParseError::truncated_frame_record, cursor);
        }
        YasFrame frame{};
        frame.durationTicks = readS8(bytes[cursor]);
        frame.unknownHeaderBytes = {{
            bytes[cursor + 1u], bytes[cursor + 2u], bytes[cursor + 3u]
        }};
        const std::int8_t signedReferenceCount = readS8(bytes[cursor + 4u]);
        frame.unknownPaddingBytes = {{
            bytes[cursor + 5u], bytes[cursor + 6u], bytes[cursor + 7u]
        }};
        if (signedReferenceCount < 0) {
            return fail(
                YasParseError::negative_texture_reference_count,
                cursor + 4u);
        }
        const std::size_t referenceCount =
            static_cast<std::size_t>(signedReferenceCount);
        const std::size_t referenceBytes = referenceCount * 4u;
        if (referenceBytes > framesEnd - cursor - kYasFramePrefixSize) {
            return fail(
                YasParseError::truncated_frame_references,
                cursor + kYasFramePrefixSize);
        }
        frame.textureRecordIndices.reserve(referenceCount);
        for (std::size_t reference = 0; reference < referenceCount; ++reference) {
            const std::size_t referenceOffset =
                cursor + kYasFramePrefixSize + reference * 4u;
            const std::uint32_t textureIndex = readU32(bytes, referenceOffset);
            if (textureIndex >= textureCount) {
                return fail(
                    YasParseError::invalid_texture_record_reference,
                    referenceOffset);
            }
            frame.textureRecordIndices.push_back(textureIndex);
        }
        cursor += kYasFramePrefixSize + referenceBytes;
        resource.frames.push_back(std::move(frame));
    }

    if (cursor != framesEnd) {
        return fail(YasParseError::unconsumed_frame_data, cursor);
    }

    YasParseResult result{};
    result.resource = std::move(resource);
    return result;
}


enum class YasPlaybackMode : std::int32_t {
    hold_last_frame = 0,
    play_once_and_hide = 1,
    loop = 2
};

enum class YasPlaybackUpdate {
    not_started,
    paused,
    same_frame,
    advanced_frame,
    completed
};

// Mirrors the observed native play(0/1/2) update behavior. A tick is one
// Animation::update() call, not a millisecond or display-refresh interval.
class YasAnimationCursor {
public:
    [[nodiscard]] bool start(
        const YasAnimationResource& resource,
        YasPlaybackMode mode) noexcept {
        if (resource.frames.empty() ||
            (mode != YasPlaybackMode::hold_last_frame &&
             mode != YasPlaybackMode::play_once_and_hide &&
             mode != YasPlaybackMode::loop)) {
            resetClosedState();
            return false;
        }
        resource_ = &resource;
        mode_ = mode;
        frameIndex_ = 0u;
        elapsedTicks_ = 0;
        playbackState_ = 3;
        playing_ = true;
        visible_ = true;
        return true;
    }

    // Native stop() only clears the playing flag; it retains the resource,
    // playback state, visibility and current frame.
    void stop() noexcept {
        if (playbackState_ != 0) playing_ = false;
    }

    void setVisible(bool visible) noexcept {
        visible_ = visible;
    }

    [[nodiscard]] YasPlaybackUpdate updateOneNativeTick() noexcept {
        if (resource_ == nullptr || playbackState_ == 0) {
            return YasPlaybackUpdate::not_started;
        }
        if (playbackState_ == 5) return YasPlaybackUpdate::completed;
        if (!playing_ || !visible_) return YasPlaybackUpdate::paused;

        ++elapsedTicks_;
        const auto duration = static_cast<std::int32_t>(
            resource_->frames[frameIndex_].durationTicks);
        if (elapsedTicks_ < duration) {
            return YasPlaybackUpdate::same_frame;
        }

        ++frameIndex_;
        elapsedTicks_ = 0;
        if (frameIndex_ < resource_->frames.size()) {
            return YasPlaybackUpdate::advanced_frame;
        }

        if (mode_ == YasPlaybackMode::hold_last_frame) {
            frameIndex_ = resource_->frames.size() - 1u;
            playbackState_ = 5;
            return YasPlaybackUpdate::completed;
        }
        if (mode_ == YasPlaybackMode::play_once_and_hide) {
            visible_ = false;
            frameIndex_ = 0u;
            playbackState_ = 5;
            return YasPlaybackUpdate::completed;
        }

        frameIndex_ = 0u;
        return YasPlaybackUpdate::advanced_frame;
    }

    [[nodiscard]] const YasFrame* currentFrame() const noexcept {
        if (resource_ == nullptr || frameIndex_ >= resource_->frames.size()) {
            return nullptr;
        }
        return &resource_->frames[frameIndex_];
    }

    [[nodiscard]] std::size_t frameIndex() const noexcept {
        return frameIndex_;
    }

    [[nodiscard]] std::int32_t elapsedTicksInFrame() const noexcept {
        return elapsedTicks_;
    }

    [[nodiscard]] std::int32_t playbackState() const noexcept {
        return playbackState_;
    }

    [[nodiscard]] bool isPlaying() const noexcept {
        return playing_;
    }

    [[nodiscard]] bool visible() const noexcept {
        return visible_;
    }

    [[nodiscard]] bool isPlayEnd() const noexcept {
        return playbackState_ == 5;
    }

private:
    void resetClosedState() noexcept {
        resource_ = nullptr;
        frameIndex_ = 0u;
        elapsedTicks_ = 0;
        playbackState_ = 0;
        playing_ = false;
        visible_ = false;
    }

    const YasAnimationResource* resource_{nullptr};
    YasPlaybackMode mode_{YasPlaybackMode::play_once_and_hide};
    std::size_t frameIndex_{0u};
    std::int32_t elapsedTicks_{0};
    std::int32_t playbackState_{0};
    bool playing_{false};
    bool visible_{false};
};


// Disk-backed entry point for the SDL host. The size limit prevents a bad
// resource path from turning a malformed asset into an unbounded allocation.
[[nodiscard]] inline YasParseResult loadYasAnimationFile(
    const std::filesystem::path& path,
    std::size_t maximumFileSize = 32u * 1024u * 1024u) {
    std::error_code fileSizeError;
    const std::uintmax_t fileSize =
        std::filesystem::file_size(path, fileSizeError);
    if (fileSizeError) {
        return yas_detail::fail(
            YasParseError::file_size_unavailable, 0u);
    }
    if (fileSize > static_cast<std::uintmax_t>(maximumFileSize) ||
        fileSize > static_cast<std::uintmax_t>(
            std::numeric_limits<std::size_t>::max())) {
        return yas_detail::fail(YasParseError::file_too_large, 0u);
    }

    std::ifstream input(path, std::ios::binary);
    if (!input.is_open()) {
        return yas_detail::fail(YasParseError::file_open_failed, 0u);
    }

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(fileSize));
    if (!bytes.empty()) {
        input.read(
            reinterpret_cast<char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
        if (!input || input.gcount() !=
                static_cast<std::streamsize>(bytes.size())) {
            return yas_detail::fail(
                YasParseError::file_read_failed,
                static_cast<std::size_t>(input.gcount()));
        }
    }
    return parseYasAnimation(bytes);
}

} // namespace hills_and_rivers::resources
