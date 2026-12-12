#pragma once

#include "script_event_runtime.hpp"
#include "../game/map_state.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace hills_and_rivers::script {

inline constexpr std::size_t kNativeMapEventDescriptorSize = 30;
inline constexpr std::size_t kNativeMapEventCursorReadCount = 256;

enum class ScriptEventMapLoadError {
    none,
    empty_directory_tail,
    native_nonadvancing_mode3_prefix,
    invalid_prefix_group_width,
    truncated_prefix_entry_length,
    truncated_prefix_entry_payload,
    truncated_cursor_table_read,
    cursor_target_out_of_range,
    missing_event_count,
    truncated_event_descriptor,
    negative_nested_command_count,
    truncated_nested_command_header,
    negative_nested_command_length,
    truncated_nested_command_payload,
};

struct ScriptEventMapLoadResult {
    ScriptEventMapLoadError error{ScriptEventMapLoadError::empty_directory_tail};
    ScriptEventRuntimeSnapshot snapshot{};
    ScriptEventDirectoryMetadata directory{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return error == ScriptEventMapLoadError::none;
    }
};

namespace script_event_map_detail {

[[nodiscard]] inline std::int16_t readSignedBigEndian16(
    const std::uint8_t* bytes) noexcept {
    const std::uint16_t bits = static_cast<std::uint16_t>(
        (static_cast<std::uint16_t>(bytes[0]) << 8u) |
        static_cast<std::uint16_t>(bytes[1]));
    const std::int32_t signedValue = bits < 0x8000u
        ? static_cast<std::int32_t>(bits)
        : static_cast<std::int32_t>(bits) - 0x10000;
    return static_cast<std::int16_t>(signedValue);
}

[[nodiscard]] inline std::int8_t readSignedByte(
    std::uint8_t value) noexcept {
    const std::int32_t signedValue = value < 0x80u
        ? static_cast<std::int32_t>(value)
        : static_cast<std::int32_t>(value) - 0x100;
    return static_cast<std::int8_t>(signedValue);
}

} // namespace script_event_map_detail

// Parses the native Free Map section tail beginning immediately after its
// control byte. It preserves the mode-prefix records, all 256 relative BE16
// cursor entries, all raw 30-byte descriptors, and each nested command record.
// This is the resource-load projection only: EventDataInit mutation and
// EventCtrl/ScriptFunc execution remain separate runtime operations.
[[nodiscard]] inline ScriptEventMapLoadResult loadFreeMapScriptEvents(
    const game::MapState& map) {
    ScriptEventMapLoadResult result{};
    const std::vector<std::uint8_t>& tail = map.bytesAfterControl;
    if (tail.empty()) {
        result.error = ScriptEventMapLoadError::empty_directory_tail;
        return result;
    }

    ScriptEventDirectoryMetadata& metadata = result.directory;
    metadata.rawControlByte = map.rawControlByte;
    metadata.modeSelector = static_cast<std::uint8_t>(map.rawControlByte & 0x03u);
    metadata.prefixEntryCount = map.rawControlByte;
    metadata.prefixGroupWidth = metadata.modeSelector == 0
        ? 4u
        : static_cast<std::size_t>(metadata.modeSelector);

    // Native mode 3 resets its prefix counter to three on each iteration for
    // control values above three. Preserve this as an explicit unsupported
    // native path; do not make a portable parser advance past it.
    if (metadata.modeSelector == 3u && map.rawControlByte > 3u) {
        result.error = ScriptEventMapLoadError::native_nonadvancing_mode3_prefix;
        return result;
    }
    if (metadata.prefixGroupWidth == 0u ||
        metadata.prefixEntryCount % metadata.prefixGroupWidth != 0u) {
        result.error = ScriptEventMapLoadError::invalid_prefix_group_width;
        return result;
    }

    std::size_t cursor = 0;
    result.snapshot.rawMapEventDirectoryBytes = tail;
    result.snapshot.rawPrefixEntries.clear();
    result.snapshot.rawPrefixEntries.reserve(metadata.prefixEntryCount);

    for (std::size_t index = 0; index < metadata.prefixEntryCount; ++index) {
        if (cursor >= tail.size()) {
            result.error = ScriptEventMapLoadError::truncated_prefix_entry_length;
            return result;
        }
        const std::uint8_t payloadLength = tail[cursor];
        const std::size_t entryStart = cursor;
        ++cursor;
        if (static_cast<std::size_t>(payloadLength) > tail.size() - cursor) {
            result.error = ScriptEventMapLoadError::truncated_prefix_entry_payload;
            return result;
        }
        cursor += static_cast<std::size_t>(payloadLength);
        result.snapshot.rawPrefixEntries.emplace_back(
            tail.begin() + static_cast<std::ptrdiff_t>(entryStart),
            tail.begin() + static_cast<std::ptrdiff_t>(cursor));
    }
    metadata.prefixEndOffset = cursor;

    // The native table contains exactly 32 × 8 chained signed BE16 reads.
    for (std::size_t field = 0; field < kNativeMapEventCursorReadCount; ++field) {
        if (cursor > tail.size() || tail.size() - cursor < 2u) {
            result.error = ScriptEventMapLoadError::truncated_cursor_table_read;
            return result;
        }
        const std::int16_t delta =
            script_event_map_detail::readSignedBigEndian16(tail.data() + cursor);
        const std::int64_t next = static_cast<std::int64_t>(cursor) +
            static_cast<std::int64_t>(delta) + 2;
        if (next < 0 ||
            next > static_cast<std::int64_t>(tail.size())) {
            result.error = ScriptEventMapLoadError::cursor_target_out_of_range;
            return result;
        }
        cursor = static_cast<std::size_t>(next);
    }
    metadata.cursorTableEndOffset = cursor;
    metadata.eventCountOffset = cursor;
    if (cursor >= tail.size()) {
        result.error = ScriptEventMapLoadError::missing_event_count;
        return result;
    }

    metadata.eventCount = tail[cursor];
    ++cursor;
    result.snapshot.descriptorTable.descriptors.clear();
    result.snapshot.nestedCommandsByEvent.clear();
    result.snapshot.descriptorTable.descriptors.reserve(metadata.eventCount);
    result.snapshot.nestedCommandsByEvent.reserve(metadata.eventCount);

    for (std::size_t eventIndex = 0;
         eventIndex < static_cast<std::size_t>(metadata.eventCount);
         ++eventIndex) {
        if (cursor > tail.size() ||
            tail.size() - cursor < kNativeMapEventDescriptorSize + 2u) {
            result.error = ScriptEventMapLoadError::truncated_event_descriptor;
            return result;
        }

        ScriptEventDescriptorRaw descriptor{};
        for (std::size_t byte = 0; byte < descriptor.size(); ++byte) {
            descriptor[byte] = tail[cursor + byte];
        }
        const std::int16_t nestedCount =
            script_event_map_detail::readSignedBigEndian16(
                tail.data() + cursor + kNativeMapEventDescriptorSize);
        cursor += kNativeMapEventDescriptorSize + 2u;
        if (nestedCount < 0) {
            result.error = ScriptEventMapLoadError::negative_nested_command_count;
            return result;
        }

        std::vector<ScriptEventNestedCommandRaw> commands;
        commands.reserve(static_cast<std::size_t>(nestedCount));
        for (std::int32_t commandIndex = 0;
             commandIndex < static_cast<std::int32_t>(nestedCount);
             ++commandIndex) {
            if (cursor > tail.size() || tail.size() - cursor < 2u) {
                result.error = ScriptEventMapLoadError::truncated_nested_command_header;
                return result;
            }
            const std::uint8_t marker = tail[cursor];
            const std::int8_t signedLength =
                script_event_map_detail::readSignedByte(tail[cursor + 1u]);
            if (signedLength < 0) {
                result.error = ScriptEventMapLoadError::negative_nested_command_length;
                return result;
            }
            const std::size_t payloadLength =
                static_cast<std::size_t>(signedLength);
            if (payloadLength > tail.size() - cursor - 2u) {
                result.error = ScriptEventMapLoadError::truncated_nested_command_payload;
                return result;
            }

            ScriptEventNestedCommandRaw command{};
            command.markerByte = marker;
            command.signedPayloadLength = signedLength;
            command.payloadBytes.assign(
                tail.begin() + static_cast<std::ptrdiff_t>(cursor + 2u),
                tail.begin() + static_cast<std::ptrdiff_t>(cursor + 2u + payloadLength));
            command.rawWireBytes.assign(
                tail.begin() + static_cast<std::ptrdiff_t>(cursor),
                tail.begin() + static_cast<std::ptrdiff_t>(cursor + 2u + payloadLength));
            commands.push_back(std::move(command));
            cursor += 2u + payloadLength;
        }

        result.snapshot.descriptorTable.descriptors.push_back(descriptor);
        result.snapshot.nestedCommandsByEvent.push_back(std::move(commands));
    }

    metadata.eventPayloadEndOffset = cursor;
    metadata.trailingBytes = tail.size() - cursor;
    metadata.sectionEventCountOffset =
        map.controlByteOffset + 1u + metadata.eventCountOffset;
    result.snapshot.rawMapEventControlByte = map.rawControlByte;
    result.snapshot.eventDirectoryMetadata = metadata;
    result.error = ScriptEventMapLoadError::none;
    return result;
}

} // namespace hills_and_rivers::script
