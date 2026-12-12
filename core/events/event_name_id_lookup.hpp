#pragma once

// Portable projection of Event::Map::getNameId() and the name-ID overrides
// applied by EventText::getName(). Values and routing are transcribed from the
// paired ARMv6/ARMv7 tables in docs/EVENT_NAME_ID_MAPPING_NOTES.md.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::events {

struct EventNameIdKey {
    std::int32_t mode{0};
    std::int32_t mapIndex{0};
};

[[nodiscard]] inline bool operator==(
    const EventNameIdKey& left,
    const EventNameIdKey& right) noexcept {
    return left.mode == right.mode && left.mapIndex == right.mapIndex;
}

enum class EventNameIdLookupStatus {
    resolved,
    no_name,
    invalid_free_map_index,
    unregistered_key,
    field2_out_of_range
};

struct EventNameIdLookupResult {
    EventNameIdLookupStatus status{EventNameIdLookupStatus::unregistered_key};
    std::optional<EventNameIdKey> selectedKey{};
    std::optional<std::int32_t> nameId{};
    std::size_t vectorLength{0};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == EventNameIdLookupStatus::resolved ||
               status == EventNameIdLookupStatus::no_name;
    }
};

struct EventTextNameIdResolution {
    EventNameIdLookupResult rawLookup{};
    std::optional<std::int32_t> finalNameId{};
    bool overrideApplied{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return rawLookup.status == EventNameIdLookupStatus::resolved ||
               rawLookup.status == EventNameIdLookupStatus::no_name;
    }
};

namespace event_name_id_detail {

struct IntVectorView {
    const std::int32_t* values{nullptr};
    std::size_t size{0};
};

template <std::size_t N>
[[nodiscard]] constexpr IntVectorView view(
    const std::array<std::int32_t, N>& values) noexcept {
    return {values.data(), N};
}

// Story stage vectors, keyed by (mode 0, stage index).
inline constexpr std::array<std::int32_t, 5> kStory0{{
    -1, 7, 0, 1, 8
}};
inline constexpr std::array<std::int32_t, 3> kStory1{{
    -1, 0, 7
}};
inline constexpr std::array<std::int32_t, 4> kStory2{{
    -1, 7, 0, 10
}};
inline constexpr std::array<std::int32_t, 8> kStory3{{
    -1, 2, 9, 0, 7, 3, 9, 10
}};
inline constexpr std::array<std::int32_t, 5> kStory4{{
    -1, 2, 3, 0, 7
}};
inline constexpr std::array<std::int32_t, 7> kStory5{{
    -1, 7, 0, 2, 3, 1, 9
}};
inline constexpr std::array<std::int32_t, 7> kStory6{{
    -1, 0, 1, 2, 9, 3, 10
}};
inline constexpr std::array<std::int32_t, 7> kStory7{{
    -1, 3, 10, 0, 4, 5, 7
}};
inline constexpr std::array<std::int32_t, 11> kStory8{{
    -1, 1, 3, 10, 0, 6, 6, 7, 10, 5, 4
}};
inline constexpr std::array<std::int32_t, 13> kStory9{{
    -1, 0, 1, 6, 4, 5, 7, 10, 8, 7, 10, 8, 3
}};

// Tutorial and Epilogue each use a single registered (mode,map) key.
inline constexpr std::array<std::int32_t, 2> kTutorial0{{-1, 7}};
inline constexpr std::array<std::int32_t, 2> kEpilogue0{{-1, 6}};

// The registered Free Map creator keys below point to separate native map
// entries, even though these keys share the same twelve values.
inline constexpr std::array<std::int32_t, 12> kFreeMapCommon{{
    -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10
}};
inline constexpr std::array<std::int32_t, 14> kFreeMap29{{
    -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12
}};
inline constexpr std::array<std::int32_t, 13> kFreeMap31{{
    -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11
}};

[[nodiscard]] inline bool isFreeMapDedicatedKey(
    std::int32_t mapIndex) noexcept {
    switch (mapIndex) {
    case 0:
    case 9:
    case 11:
    case 16:
    case 17:
    case 18:
    case 19:
    case 21:
    case 22:
    case 23:
    case 24:
    case 25:
    case 29:
    case 30:
    case 31:
    case 32:
    case 33:
    case 34:
    case 36:
    case 37:
    case 39:
    case 99:
        return true;
    default:
        return false;
    }
}

[[nodiscard]] inline EventNameIdKey selectKey(
    std::int32_t mode,
    std::int32_t mapIndex) noexcept {
    if (mode == 3) {
        // Native Epilogue lookup forces (3,0), ignoring the passed map index.
        return {3, 0};
    }
    if (mode != 1) {
        return {mode, mapIndex};
    }

    // The native launch domain for Free Map is exactly map IDs 0..39.
    if (mapIndex >= 0 && mapIndex <= 8) {
        return {1, 0};
    }
    if (mapIndex == 9) {
        return {1, 9};
    }

    if (mapIndex >= 29 && mapIndex <= 36) {
        const auto bit = static_cast<unsigned>(mapIndex - 29);
        if ((std::uint32_t{0xBF} & (std::uint32_t{1} << bit)) != 0u) {
            return {1, mapIndex};
        }
    }

    if (mapIndex >= 11 && mapIndex <= 39) {
        const auto bit = static_cast<unsigned>(mapIndex - 11);
        if ((std::uint32_t{0x14007DE1} & (std::uint32_t{1} << bit)) != 0u) {
            return {1, mapIndex};
        }
    }

    return {1, 99};
}

[[nodiscard]] inline IntVectorView findVector(
    const EventNameIdKey& key) noexcept {
    if (key.mode == 0) {
        switch (key.mapIndex) {
        case 0: return view(kStory0);
        case 1: return view(kStory1);
        case 2: return view(kStory2);
        case 3: return view(kStory3);
        case 4: return view(kStory4);
        case 5: return view(kStory5);
        case 6: return view(kStory6);
        case 7: return view(kStory7);
        case 8: return view(kStory8);
        case 9: return view(kStory9);
        default: return {};
        }
    }

    if (key.mode == 1) {
        if (!isFreeMapDedicatedKey(key.mapIndex)) {
            return {};
        }
        if (key.mapIndex == 29) return view(kFreeMap29);
        if (key.mapIndex == 31) return view(kFreeMap31);
        return view(kFreeMapCommon);
    }

    if (key.mode == 2 && key.mapIndex == 0) {
        return view(kTutorial0);
    }
    if (key.mode == 3 && key.mapIndex == 0) {
        return view(kEpilogue0);
    }
    return {};
}

} // namespace event_name_id_detail

// Mirrors the native mode/map key selection. The negative field2 sentinel is
// handled before key selection, just as getNameId() returns -1 before .at().
[[nodiscard]] inline EventNameIdLookupResult lookupEventNameId(
    std::int32_t mode,
    std::int32_t mapIndex,
    std::int32_t field2) noexcept {
    if (field2 < 0) {
        return {
            EventNameIdLookupStatus::no_name,
            std::nullopt,
            std::int32_t{-1},
            0
        };
    }

    if (mode == 1 && (mapIndex < 0 || mapIndex > 39)) {
        return {
            EventNameIdLookupStatus::invalid_free_map_index,
            std::nullopt,
            std::nullopt,
            0
        };
    }

    const EventNameIdKey key =
        event_name_id_detail::selectKey(mode, mapIndex);
    const auto vector = event_name_id_detail::findVector(key);
    if (vector.values == nullptr) {
        return {
            EventNameIdLookupStatus::unregistered_key,
            key,
            std::nullopt,
            0
        };
    }

    if (static_cast<std::uint64_t>(field2) >= vector.size) {
        return {
            EventNameIdLookupStatus::field2_out_of_range,
            key,
            std::nullopt,
            vector.size
        };
    }

    return {
        EventNameIdLookupStatus::resolved,
        key,
        vector.values[static_cast<std::size_t>(field2)],
        vector.size
    };
}

struct EventTextNameOverrideResult {
    std::int32_t nameId{-1};
    bool overrideApplied{false};
};

// Mirrors EventText::getName(field2,field1) after the raw getNameId lookup.
// The second EventData word is kept separate from field2 and is used only by
// the exact map-specific override branches below.
[[nodiscard]] inline EventTextNameOverrideResult applyEventTextNameOverride(
    std::int32_t mapIndex,
    std::int32_t field1,
    std::int32_t rawNameId) noexcept {
    if (mapIndex == 7 && (field1 == 17 || field1 == 15)) {
        return {17, true};
    }
    if (mapIndex == 8 && (field1 == 8 || field1 == 6)) {
        return {16, true};
    }
    if (mapIndex == 9) {
        switch (rawNameId) {
        case 7: return {13, true};
        case 10: return {14, true};
        case 8: return {15, true};
        default: break;
        }
    }
    if (mapIndex == 29 && rawNameId == 9) {
        return {12, true};
    }
    if (mapIndex == 31 && (field1 == 115 || field1 == 113)) {
        return {15, true};
    }
    return {rawNameId, false};
}

// Resolves both stages used by EventText: raw mode/map vector ID, then the
// independent field1/mapIndex override. Failed/unknown dictionary lookups do
// not fabricate a final ID.
[[nodiscard]] inline EventTextNameIdResolution resolveEventTextNameId(
    std::int32_t mode,
    std::int32_t mapIndex,
    std::int32_t field1,
    std::int32_t field2) noexcept {
    EventTextNameIdResolution result{};
    result.rawLookup = lookupEventNameId(mode, mapIndex, field2);
    if (!result.rawLookup.nameId.has_value()) {
        return result;
    }

    const auto overridden = applyEventTextNameOverride(
        mapIndex, field1, *result.rawLookup.nameId);
    result.finalNameId = overridden.nameId;
    result.overrideApplied = overridden.overrideApplied;
    return result;
}

} // namespace hills_and_rivers::events
