#pragma once

#include "../resources/free_map_scenario.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace hills_and_rivers::game {

inline constexpr std::size_t kStateCount = 4;
inline constexpr std::size_t kBaseCount =
    resources::kFreeMapBaseDataCount;

// Owned platform-neutral snapshot of the fields decoded from one Free Map
// section. Opaque byte spans are copied so this value can outlive the loader.
struct MapState {
    std::size_t actualMapId{0};

    std::array<std::uint8_t, resources::kFreeMapSectionPrefixSize> rawPrefix{};
    std::int8_t rawHeaderByte1{0};
    std::int8_t rawHeaderByte2{0};
    std::uint8_t rawControlFlagsByte11{0};
    std::uint8_t rawMapDataByte15{0};
    std::array<std::int8_t, kStateCount> rawStateDataBytes25To28{};
    std::array<resources::StateDataSeed, kStateCount> stateDataSeeds{};
    std::int8_t rawMapDataByte29{0};
    std::int8_t rawMapDataByte30{0};

    std::array<resources::BaseDataSeed, kBaseCount> bases{};

    std::uint8_t extentByte0{0};
    std::uint8_t extentByte1{0};
    std::int8_t rawTrailingByte599{0};
    std::uint8_t rawTrailingByte59A{0};
    std::size_t skippedSpanSize{0};
    std::vector<std::uint8_t> skippedSpan0;
    std::vector<std::uint8_t> skippedSpan1;
    std::uint8_t rawControlByte{0};
    std::size_t controlByteOffset{0};
    std::vector<std::uint8_t> bytesAfterControl;

    [[nodiscard]] std::size_t occupiedBaseCount() const noexcept {
        std::size_t count = 0;
        for (const resources::BaseDataSeed& base : bases) {
            if (base.occupied()) ++count;
        }
        return count;
    }

    // Counts occupied records owned by one of the four native states.
    // Invalid state indices are rejected rather than silently clamped.
    [[nodiscard]] std::optional<std::size_t> baseCountForOwner(
        std::int32_t stateIndex) const noexcept
    {
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return std::nullopt;
        }

        std::size_t count = 0;
        for (const resources::BaseDataSeed& base : bases) {
            if (base.occupied() && base.ownerStateIndex == stateIndex) {
                ++count;
            }
        }
        return count;
    }

    // Mirrors the native neutral-count arithmetic: total occupied bases minus
    // the counts for states 0..3. No new owner-value normalization is applied.
    [[nodiscard]] std::size_t neutralBaseCount() const noexcept {
        std::size_t owned = 0;
        for (std::size_t state = 0; state < kStateCount; ++state) {
            owned += *baseCountForOwner(static_cast<std::int32_t>(state));
        }
        const std::size_t total = occupiedBaseCount();
        return total >= owned ? total - owned : 0;
    }
};

enum class MapStateCopyError {
    none,
    invalid_map_id,
    invalid_opaque_view
};

struct MapStateCopyResult {
    MapStateCopyError error{MapStateCopyError::invalid_map_id};
    MapState state{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return error == MapStateCopyError::none;
    }
};

[[nodiscard]] inline bool copyOpaqueView(
    resources::ByteView source,
    std::vector<std::uint8_t>& destination)
{
    if (source.size != 0 && source.data == nullptr) {
        return false;
    }
    if (source.size == 0) {
        destination.clear();
        return true;
    }
    destination.assign(source.data, source.data + source.size);
    return true;
}

// Copies only native-decoded fields. The source views are validated and copied;
// the returned MapState owns every byte it exposes and no longer depends on the
// FreeMapScenario or source file lifetime.
[[nodiscard]] inline MapStateCopyResult copyMapState(
    std::size_t actualMapId,
    const resources::FreeMapSectionData& source)
{
    MapStateCopyResult result{};
    if (actualMapId >= resources::kFreeMapSectionCount) {
        result.error = MapStateCopyError::invalid_map_id;
        return result;
    }

    MapState& out = result.state;
    out.actualMapId = actualMapId;
    out.rawPrefix = source.rawPrefix;
    out.rawHeaderByte1 = source.rawHeaderByte1;
    out.rawHeaderByte2 = source.rawHeaderByte2;
    out.rawControlFlagsByte11 = source.rawControlFlagsByte11;
    out.rawMapDataByte15 = source.rawMapDataByte15;
    out.rawStateDataBytes25To28 = source.rawStateDataBytes25To28;
    out.stateDataSeeds = source.stateDataSeeds;
    out.rawMapDataByte29 = source.rawMapDataByte29;
    out.rawMapDataByte30 = source.rawMapDataByte30;
    out.bases = source.bases;
    out.extentByte0 = source.extentByte0;
    out.extentByte1 = source.extentByte1;
    out.rawTrailingByte599 = source.rawTrailingByte599;
    out.rawTrailingByte59A = source.rawTrailingByte59A;
    out.skippedSpanSize = source.skippedSpanSize;
    out.rawControlByte = source.rawControlByte;
    out.controlByteOffset = source.controlByteOffset;

    if (!copyOpaqueView(source.skippedSpan0, out.skippedSpan0) ||
        !copyOpaqueView(source.skippedSpan1, out.skippedSpan1) ||
        !copyOpaqueView(source.bytesAfterControl, out.bytesAfterControl)) {
        result.state = MapState{};
        result.error = MapStateCopyError::invalid_opaque_view;
        return result;
    }

    result.error = MapStateCopyError::none;
    return result;
}

[[nodiscard]] inline MapStateCopyResult copyMapState(
    const resources::FreeMapScenario& scenario)
{
    const resources::FreeMapSectionData* section = scenario.section();
    if (!scenario.loaded() || section == nullptr) {
        return {};
    }
    return copyMapState(scenario.mapId(), *section);
}

} // namespace hills_and_rivers::game
