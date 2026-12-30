#pragma once

// Exact 256-entry Event::Data message vector for Free Map creator 32.
// Default constructor pair: {tableSelector=0, resourceKey=-1}. The 36
// non-default rows below were reconstructed from createFree32() in the
// original ARMv7 binary and count-checked against the ARMv6/ARMv7 audit.
// Other Free Map creators return an explicit unsupported status until their
// vectors have been imported; they are never silently treated as empty.

#include "event_name_id_lookup.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::events {

struct EventMessageIdPair {
    std::int32_t tableSelector{0};
    std::int32_t resourceKey{-1};
};

enum class EventMessageVectorStatus {
    resolved,
    no_message,
    unsupported_mode,
    unsupported_creator_vector,
    index_out_of_range
};

struct EventMessageVectorResult {
    EventMessageVectorStatus status{
        EventMessageVectorStatus::unsupported_creator_vector};
    std::optional<EventNameIdKey> selectedKey{};
    EventMessageIdPair pair{};
    std::size_t vectorLength{0};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == EventMessageVectorStatus::resolved ||
               status == EventMessageVectorStatus::no_message;
    }
};

struct NativeEventMessageEntry {
    std::uint8_t messageIndex{0};
    std::int16_t tableSelector{0};
    std::int32_t resourceKey{-1};
};

inline constexpr NativeEventMessageEntry kFreeMap32MessageOverrides[] = {
    {0, 0, 0},
    {1, 0, 2},
    {15, 1, 4},
    {17, 1, 6},
    {30, 1, 12},
    {32, 1, 14},
    {65, 1, 32},
    {67, 1, 34},
    {79, 1, 40},
    {81, 1, 42},
    {100, 0, 70},
    {110, 3, 0},
    {111, 3, 1},
    {112, 3, 2},
    {113, 3, 3},
    {114, 3, 4},
    {115, 3, 5},
    {116, 3, 6},
    {117, 3, 7},
    {118, 3, 8},
    {122, 3, 9},
    {123, 3, 10},
    {124, 3, 11},
    {125, 3, 12},
    {126, 3, 13},
    {127, 3, 14},
    {129, 3, 15},
    {130, 3, 16},
    {135, 3, 17},
    {136, 3, 18},
    {137, 3, 19},
    {142, 1, 49},
    {144, 1, 52},
    {152, 3, 20},
    {153, 3, 21},
    {154, 3, 22}
};

// Mirrors Event::Map::getMessageId(mode,mapIndex,messageIndex) for the
// currently imported Free Map vector. Native Event::Map selector routing is
// the same three-part key routing used by EventText name-id lookup.
[[nodiscard]] inline EventMessageVectorResult lookupEventMapMessageId(
    std::int32_t mode,
    std::int32_t mapIndex,
    std::int32_t messageIndex) noexcept {
    if (mode != 1) {
        return {EventMessageVectorStatus::unsupported_mode,
                std::nullopt, {}, 0};
    }

    const EventNameIdKey key =
        event_name_id_detail::selectKey(mode, mapIndex);
    if (key.mode != 1 || key.mapIndex != 32) {
        return {EventMessageVectorStatus::unsupported_creator_vector,
                key, {}, 0};
    }
    if (messageIndex < 0 || messageIndex >= 256) {
        return {EventMessageVectorStatus::index_out_of_range,
                key, {}, 256};
    }

    for (const NativeEventMessageEntry& entry
         : kFreeMap32MessageOverrides) {
        if (entry.messageIndex == static_cast<std::uint8_t>(messageIndex)) {
            const EventMessageIdPair pair{
                entry.tableSelector, entry.resourceKey
            };
            return {
                pair.resourceKey == -1
                    ? EventMessageVectorStatus::no_message
                    : EventMessageVectorStatus::resolved,
                key, pair, 256
            };
        }
    }

    // Every other slot in createFree32 is the native vector constructor's
    // {0,-1} default pair.
    return {
        EventMessageVectorStatus::no_message,
        key, EventMessageIdPair{0, -1}, 256
    };
}

} // namespace hills_and_rivers::events
