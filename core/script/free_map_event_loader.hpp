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

enum class ScriptEventMapPrefixPolicy {
    native_only,
    story_mode3_compatibility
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

enum class ScriptEventMapInitError {
    none,
    conditional_appearance_requires_native_predicate,
    unknown_appearance_result,
    reserve_script_queue_full_fallback_required,
};

struct ScriptEventMapInitResult {
    ScriptEventMapInitError error{ScriptEventMapInitError::none};
    std::size_t processedDescriptorCount{0};
    std::size_t immediateReservations{0};
    std::size_t deferredStartWrites{0};
    std::size_t queueFullFallbacks{0};
    std::size_t type3Mutations{0};
    std::size_t type5Mutations{0};

    [[nodiscard]] explicit operator bool() const noexcept {
        return error == ScriptEventMapInitError::none;
    }
};

// Applies the proven LoadMapEvent post-parse initialization for Free Map
// descriptors. ScriptStackClear's queue/deferred reset is applied first.
// Free Map type-0/type-1 records with descriptor +6 == 0 take the
// native unconditional-success branch. A nonzero +6 is evaluated through
// the optional native predicate host; absent/unknown predicates stay errors.
// Initialization is failure-atomic.
[[nodiscard]] inline ScriptEventMapInitResult initializeFreeMapScriptEvents(
    ScriptEventRuntimeSnapshot& snapshot,
    const ScriptEventPredicateHost* appearanceHost = nullptr,
    std::optional<std::uint32_t> enteredStateMaskA7EC = std::nullopt,
    const ScriptEventMainHeadBaseIndices* mainHeadBaseIndices = nullptr,
    const ScriptEventBasePredicateInputs* basePredicateInputs = nullptr,
    const game::StateDataItemInventorySnapshot* itemInventories = nullptr,
    const ScriptExpressionVariableInputs* expressionVariables = nullptr,
    std::optional<std::int32_t> dialogExceptionValue = std::nullopt) {
    ScriptEventMapInitResult result{};
    ScriptEventRuntimeSnapshot candidate = snapshot;

    // EventDataInit and runtime EventCheck share the same Script-owned
    // substitution slots. Preserve all caller-supplied Game/Map inputs while
    // overlaying the candidate Script snapshot as the authoritative type-6
    // source, including its unknown/uninitialized slots.
    ScriptExpressionVariableInputs effectiveExpressionVariables{};
    if (expressionVariables != nullptr) {
        effectiveExpressionVariables = *expressionVariables;
    }
    effectiveExpressionVariables.scriptSubstitutionSlots =
        candidate.scriptSubstitutionSlots;

    ScriptEventQueueRuntime queue{};
    queue.restoreState(candidate.queue);
    queue.resetForMapLoad();

    for (std::size_t index = 0;
         index < candidate.descriptorTable.descriptors.size();
         ++index) {
        ScriptEventDescriptorRaw& descriptor =
            candidate.descriptorTable.descriptors[index];
        const std::int8_t eventType =
            script_event_map_detail::readSignedByte(descriptor[1]);

        if (eventType == 0 || eventType == 1) {
            // IsEventAppear returns true immediately when descriptor +6 is 0.
            // Nonzero conditions use the same tri-state host contract as EventCheck.
            bool appears = descriptor[6] == 0u;
            if (!appears) {
                // ConditionCheck category 1 is fully owned by Script's
                // EventFlag arrays. Other condition categories remain
                // delegated to the application/native predicate host.
                std::optional<bool> nativeCondition =
                    evaluateConditionCheckType0(
                        descriptor, &effectiveExpressionVariables);
                if (!nativeCondition.has_value()) {
                    nativeCondition =
                        evaluateConditionCheckType1(descriptor, candidate.eventFlags);
                }
                if (!nativeCondition.has_value()) {
                    nativeCondition = evaluateConditionCheckType5(
                        descriptor, enteredStateMaskA7EC);
                }
                if (!nativeCondition.has_value()) {
                    nativeCondition = evaluateConditionCheckType4(
                        descriptor, mainHeadBaseIndices);
                }
                if (!nativeCondition.has_value()) {
                    nativeCondition = evaluateConditionCheckType3(
                        descriptor, basePredicateInputs, mainHeadBaseIndices);
                }
                if (!nativeCondition.has_value()) {
                    nativeCondition = evaluateConditionCheckType2(
                        descriptor, itemInventories);
                }
                if (nativeCondition.has_value()) {
                    appears = *nativeCondition;
                } else {
                    if (appearanceHost == nullptr) {
                        result.error =
                            ScriptEventMapInitError::conditional_appearance_requires_native_predicate;
                        return result;
                    }
                    const ScriptEventDescriptorState decoded =
                        decodeScriptEventDescriptor(descriptor);
                    const std::optional<bool> appearance =
                        appearanceHost->isEventAppearing(index, decoded);
                    if (!appearance.has_value()) {
                        result.error =
                            ScriptEventMapInitError::unknown_appearance_result;
                        return result;
                    }
                    appears = *appearance;
                }
            }
            if (!appears) {
                // A false appearance predicate suppresses both immediate
                // reservation and deferred-start replacement for this record.
                ++result.processedDescriptorCount;
                continue;
            }

            const std::int32_t eventIndex = static_cast<std::int32_t>(index);
            if (eventType == 0) {
                const ScriptEventQueueResult reserved =
                    queue.reserveScript(eventIndex, dialogExceptionValue,
                                        appearanceHost);
                if (reserved.status ==
                    ScriptEventQueueStatus::activated_queue_full_fallback) {
                    ++result.queueFullFallbacks;
                }
                if (reserved.status ==
                    ScriptEventQueueStatus::queue_full_fallback_required) {
                    result.error =
                        ScriptEventMapInitError::reserve_script_queue_full_fallback_required;
                    return result;
                }
                if (!reserved) {
                    result.error =
                        ScriptEventMapInitError::reserve_script_queue_full_fallback_required;
                    return result;
                }
                ++result.immediateReservations;
            } else {
                ScriptEventQueueSnapshot queueState = queue.copyState();
                // Native +0x118 is a single word: later passing type-1
                // descriptors replace an earlier deferred index.
                queueState.deferredStartIndex = eventIndex;
                queue.restoreState(queueState);
                ++result.deferredStartWrites;
            }
        } else if (eventType == 3) {
            descriptor[20] = descriptor[18];
            descriptor[18] = 0;
            ++result.type3Mutations;
        } else if (eventType == 5) {
            descriptor[21] = descriptor[18];
            descriptor[18] = 0;
            // Keep the two original BE16 bytes in their native wire order.
            descriptor[22] = descriptor[19];
            descriptor[23] = descriptor[20];
            descriptor[24] = 0;
            ++result.type5Mutations;
        }

        // Types 2/4, negative values and unknown types have no additional
        // EventDataInit mutation in the recovered native helper.
        ++result.processedDescriptorCount;
    }

    candidate.queue = queue.copyState();
    snapshot = std::move(candidate);
    result.error = ScriptEventMapInitError::none;
    return result;
}

// Sections 6–9 (zero-based indexes 5–8) of the supplied Story map.dat have
// mode-3 control values 7/11. The stock ARM counter is unreachable for these
// values, but the saved cross-pack manifest validates the intended byte layout:
// exactly control length-prefixed names, then the 256 chained signed-BE16
// cursor reads, then the ordinary event directory. This bounded recovery is
// an explicit Windows Story compatibility policy; Free Map and default calls
// retain the strict native-stall result.
[[nodiscard]] inline bool supportsStoryMode3CompatibilityRecovery(
    const game::MapState& map) noexcept {
    if (map.rawControlByte != 7u && map.rawControlByte != 11u) return false;
    return map.actualMapId >= 5u && map.actualMapId <= 8u &&
        ((map.actualMapId <= 7u && map.rawControlByte == 7u) ||
         (map.actualMapId == 8u && map.rawControlByte == 11u));
}

// Parses the section tail beginning immediately after its control byte. It
// preserves prefix entries, all 256 relative BE16 cursor entries, descriptors
// and nested commands. EventDataInit and runtime script execution remain
// separate operations.
[[nodiscard]] inline ScriptEventMapLoadResult loadFreeMapScriptEvents(
    const game::MapState& map,
    ScriptEventMapPrefixPolicy prefixPolicy =
        ScriptEventMapPrefixPolicy::native_only) {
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

    // Native mode 3 resets its progress counter to three for controls 7/11.
    // Only the Story factory can opt into a bounded parser for these known
    // section indexes; arbitrary Free Map or malformed inputs stay rejected.
    const bool useStoryMode3Recovery =
        metadata.modeSelector == 3u && map.rawControlByte > 3u &&
        prefixPolicy == ScriptEventMapPrefixPolicy::story_mode3_compatibility &&
        supportsStoryMode3CompatibilityRecovery(map);
    if (metadata.modeSelector == 3u && map.rawControlByte > 3u &&
        !useStoryMode3Recovery) {
        result.error = ScriptEventMapLoadError::native_nonadvancing_mode3_prefix;
        return result;
    }
    if (metadata.prefixGroupWidth == 0u ||
        (!useStoryMode3Recovery &&
         metadata.prefixEntryCount % metadata.prefixGroupWidth != 0u)) {
        result.error = ScriptEventMapLoadError::invalid_prefix_group_width;
        return result;
    }
    metadata.storyMode3CompatibilityRecovery = useStoryMode3Recovery;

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
