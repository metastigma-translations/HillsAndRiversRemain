#pragma once

#include "free_map_unlocks.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace hills_and_rivers::progression {

inline constexpr std::size_t kProgressionSaveMagicSize = 8;
inline constexpr std::size_t kProgressionSaveHeaderSize = 12;
inline constexpr std::size_t kProgressionSavePayloadSize = 3 * kFreeMapCount;
inline constexpr std::size_t kProgressionSaveSize =
    kProgressionSaveHeaderSize + kProgressionSavePayloadSize;
inline constexpr std::uint16_t kProgressionSaveVersion = 1;

using ProgressionSaveBytes = std::array<std::uint8_t, kProgressionSaveSize>;

inline constexpr std::array<std::uint8_t, kProgressionSaveMagicSize>
    kProgressionSaveMagic{{'H', 'R', 'M', 'P', 'R', 'O', 'G', 0}};

enum class ProgressionSaveError {
    none,
    null_data,
    wrong_size,
    bad_magic,
    unsupported_version,
    bad_payload_size,
    invalid_boolean
};

struct DecodedProgressionSave {
    ProgressionSaveError error{ProgressionSaveError::none};
    FreeMapSaveState state{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return error == ProgressionSaveError::none;
    }
};

[[nodiscard]] inline ProgressionSaveBytes encodeFreeMapProgressionSave(
    const FreeMapSaveState& state) noexcept
{
    ProgressionSaveBytes bytes{};

    for (std::size_t i = 0; i < kProgressionSaveMagicSize; ++i) {
        bytes[i] = kProgressionSaveMagic[i];
    }

    // Fixed little-endian header fields.
    bytes[8] = static_cast<std::uint8_t>(kProgressionSaveVersion & 0xFFu);
    bytes[9] = static_cast<std::uint8_t>(kProgressionSaveVersion >> 8u);
    bytes[10] = static_cast<std::uint8_t>(kProgressionSavePayloadSize & 0xFFu);
    bytes[11] = static_cast<std::uint8_t>(kProgressionSavePayloadSize >> 8u);

    std::size_t offset = kProgressionSaveHeaderSize;
    for (const bool value : state.stageAvailable) {
        bytes[offset++] = value ? 1u : 0u;
    }
    for (const bool value : state.newStagePending) {
        bytes[offset++] = value ? 1u : 0u;
    }
    for (const bool value : state.firstClear) {
        bytes[offset++] = value ? 1u : 0u;
    }

    return bytes;
}

[[nodiscard]] inline DecodedProgressionSave decodeFreeMapProgressionSave(
    const std::uint8_t* data,
    std::size_t size) noexcept
{
    DecodedProgressionSave result{};

    if (data == nullptr) {
        result.error = ProgressionSaveError::null_data;
        return result;
    }
    if (size != kProgressionSaveSize) {
        result.error = ProgressionSaveError::wrong_size;
        return result;
    }

    for (std::size_t i = 0; i < kProgressionSaveMagicSize; ++i) {
        if (data[i] != kProgressionSaveMagic[i]) {
            result.error = ProgressionSaveError::bad_magic;
            return result;
        }
    }

    const std::uint16_t version = static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(data[8])
        | (static_cast<std::uint16_t>(data[9]) << 8u));
    if (version != kProgressionSaveVersion) {
        result.error = ProgressionSaveError::unsupported_version;
        return result;
    }

    const std::uint16_t payloadSize = static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(data[10])
        | (static_cast<std::uint16_t>(data[11]) << 8u));
    if (payloadSize != kProgressionSavePayloadSize) {
        result.error = ProgressionSaveError::bad_payload_size;
        return result;
    }

    std::size_t offset = kProgressionSaveHeaderSize;
    auto readFlags = [&](MapFlags& flags) noexcept -> bool {
        for (std::size_t i = 0; i < kFreeMapCount; ++i) {
            if (data[offset] > 1u) {
                return false;
            }
            flags[i] = data[offset] == 1u;
            ++offset;
        }
        return true;
    };

    if (!readFlags(result.state.stageAvailable)
        || !readFlags(result.state.newStagePending)
        || !readFlags(result.state.firstClear)) {
        result.error = ProgressionSaveError::invalid_boolean;
        result.state = FreeMapSaveState{};
        return result;
    }

    result.error = ProgressionSaveError::none;
    return result;
}

} // namespace hills_and_rivers::progression
