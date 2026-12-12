#pragma once

// Portable numeric projection of Scene::EventText::getFaceCoord().
// The low-ID table, signed arithmetic and binary32 dimensions are confirmed
// in both ARMv6 and ARMv7; see docs/EVENT_TEXT_DATA_LIFECYCLE_NOTES.md §8.

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>

namespace hills_and_rivers::events {

inline constexpr std::array<std::int32_t, 7> kEventFaceOffsetByNameId{{
    0, 5, 10, 15, 24, 29, 34
}};

static_assert(sizeof(float) == sizeof(std::uint32_t),
              "EventText face rectangles require binary32 float storage");
static_assert(std::numeric_limits<float>::is_iec559,
              "EventText face rectangles require IEEE-754 binary32 floats");

// Native ARMv6/ARMv7 CGRect dimensions, preserved as the corresponding
// exactly-rounded binary32 constants.
inline constexpr float kEventFaceWidth = 0.496086061000824F;
inline constexpr float kEventFaceHeight = 0.2890625F;

struct EventFaceCoordinateRect {
    float x{0.0F};
    float y{0.0F};
    float width{kEventFaceWidth};
    float height{kEventFaceHeight};
};

enum class EventFaceCoordinateStatus {
    resolved,
    no_name,
    name_id_unavailable,
};

struct EventFaceCoordinateResult {
    EventFaceCoordinateStatus status{
        EventFaceCoordinateStatus::name_id_unavailable};
    std::optional<EventFaceCoordinateRect> rect{};
    std::optional<std::int64_t> delta{};
    std::optional<std::int64_t> gridColumn{};
    std::optional<std::int64_t> gridRow{};
    bool lowNameIdBranch{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == EventFaceCoordinateStatus::resolved &&
               rect.has_value();
    }
};

// Mirrors getFaceCoord(field3,nameId):
// - nameId < 0: EventText has no portrait/name; no face rectangle is formed.
// - nameId 0..6: field3 selects a cell relative to the native offset table.
// - nameId > 6: nameId-7 selects a regular two-column cell; field3 is ignored.
//
// C++ signed / and % intentionally provide truncation toward zero and a
// remainder with the dividend's sign, matching the ARM native sequence.
// int64_t intermediates avoid undefined signed overflow for synthetic inputs;
// all confirmed producer-domain values fit the native signed 32-bit range.
[[nodiscard]] inline EventFaceCoordinateResult resolveEventFaceCoordinates(
    std::int32_t field3,
    std::optional<std::int32_t> nameId) noexcept {
    if (!nameId.has_value()) {
        return {EventFaceCoordinateStatus::name_id_unavailable};
    }
    if (*nameId < 0) {
        return {EventFaceCoordinateStatus::no_name};
    }

    std::int64_t delta = 0;
    const bool lowNameIdBranch = *nameId <= 6;
    if (lowNameIdBranch) {
        delta = static_cast<std::int64_t>(field3) -
            kEventFaceOffsetByNameId[static_cast<std::size_t>(*nameId)];
    } else {
        delta = static_cast<std::int64_t>(*nameId) - 7;
    }

    const std::int64_t gridColumn = delta % 2;
    const std::int64_t gridRow = delta / 2;

    EventFaceCoordinateRect rect{};
    rect.x = static_cast<float>(gridColumn) * kEventFaceWidth;
    rect.y = static_cast<float>(gridRow) * kEventFaceHeight;

    return {
        EventFaceCoordinateStatus::resolved,
        rect,
        delta,
        gridColumn,
        gridRow,
        lowNameIdBranch
    };
}

} // namespace hills_and_rivers::events
