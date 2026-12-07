#pragma once

#include "indexed_dat.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace hills_and_rivers::resources {

inline constexpr std::size_t kFreeMapSectionPrefixSize = 0x1F;
inline constexpr std::size_t kFreeMapBaseDataCount = 100;
inline constexpr std::size_t kFreeMapBaseDataRecordSize = 14;
inline constexpr std::size_t kFreeMapBaseDataOffset = kFreeMapSectionPrefixSize;
inline constexpr std::size_t kFreeMapBaseDataEnd =
    kFreeMapBaseDataOffset + kFreeMapBaseDataCount * kFreeMapBaseDataRecordSize;
inline constexpr std::size_t kFreeMapTrailingHeaderSize = 4;
inline constexpr std::size_t kFreeMapSkippedSpanStart =
    kFreeMapBaseDataEnd + kFreeMapTrailingHeaderSize;

struct ItemDropSeed {
    std::int8_t rewardCode{0};
    std::uint8_t threshold{0};
};

// The four signed seed values are loaded into STATE_DATA[stateIndex] + 0x04.
// selectPlayerHeadBase(int) writes this field for the active state, while
// GameSceneInit seeds Game + 0xA624 from state zero's value. updateItemCursor
// consumes Game + 0xA624 as a BASE_DATA index. -1 is the native unset value.
struct StateDataSeed {
    std::int8_t initialHeadBaseIndex{-1};

    [[nodiscard]] bool hasInitialHeadBase() const noexcept {
        return initialItemCursorBaseIndex >= 0 &&
            initialItemCursorBaseIndex < static_cast<std::int8_t>(kFreeMapBaseDataCount);
    }
};

// The 14-byte on-disk input record, expanded by the native loader into BASE_DATA.
// This type describes only fields directly mapped by MapData::LoadMapData.
struct BaseDataSeed {
    std::int8_t baseTypeIndex{-1};
    std::int8_t ownerStateIndex{-1};
    std::uint8_t neutralSoldierCount{0};
    std::array<std::int8_t, 4> neighborBaseIndices{{-1, -1, -1, -1}};
    std::array<std::uint8_t, 4> passabilityRules{{0, 0, 0, 0}};
    std::array<ItemDropSeed, 3> itemDrops{};
    std::array<std::uint8_t, kFreeMapBaseDataRecordSize> rawBytes{};

    [[nodiscard]] bool occupied() const noexcept {
        return baseTypeIndex != -1;
    }
};

// Prefix fields and BASE_DATA seeds are copied into this result. The two
// skipped-span views and bytesAfterMode remain non-owning views into the input;
// their lifetime cannot exceed the source FreeMapResource/file buffer.
struct FreeMapSectionData {
    // Retain every byte of the 31-byte prefix; only the named projections below
    // have a native read/store mapping. The remaining bytes stay uninterpreted.
    std::array<std::uint8_t, kFreeMapSectionPrefixSize> rawPrefix{};
    std::int8_t rawHeaderByte1{0};
    std::int8_t rawHeaderByte2{0};
    std::uint8_t rawControlFlagsByte11{0};
    std::uint8_t rawMapDataByte15{0};
    std::array<std::int8_t, 4> rawStateDataBytes25To28{};
    std::array<StateDataSeed, 4> stateDataSeeds{};
    std::int8_t rawMapDataByte29{0};
    std::int8_t rawMapDataByte30{0};

    std::array<BaseDataSeed, kFreeMapBaseDataCount> bases{};

    // These are raw extents used by the native loader to skip two spans.
    // The span bytes themselves have no established cell/terrain semantics.
    std::uint8_t extentByte0{0};
    std::uint8_t extentByte1{0};
    std::int8_t rawTrailingByte599{0};
    std::uint8_t rawTrailingByte59A{0};
    std::size_t skippedSpanSize{0};
    ByteView skippedSpan0{};
    ByteView skippedSpan1{};
    std::uint8_t rawGapByte{0};
    std::uint8_t rawModeByte{0};
    std::size_t modeByteOffset{0};
    ByteView bytesAfterMode{};
};

enum class FreeMapSectionError {
    none,
    null_data,
    too_small_for_base_records,
    wrong_format_marker,
    truncated_trailing_header,
    truncated_skipped_spans
};

struct FreeMapSectionParseResult {
    FreeMapSectionError error{FreeMapSectionError::null_data};
    FreeMapSectionData section{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return error == FreeMapSectionError::none;
    }
};

[[nodiscard]] inline std::int8_t readSignedByte(std::uint8_t value) noexcept {
    const int signedValue = value < 0x80u
        ? static_cast<int>(value)
        : static_cast<int>(value) - 0x100;
    return static_cast<std::int8_t>(signedValue);
}

[[nodiscard]] inline FreeMapSectionParseResult parseFreeMapSection(
    ByteView input) noexcept
{
    FreeMapSectionParseResult result{};
    if (!input) {
        result.error = FreeMapSectionError::null_data;
        return result;
    }
    if (input.size < kFreeMapBaseDataEnd) {
        result.error = FreeMapSectionError::too_small_for_base_records;
        return result;
    }
    if (input.data[0] != 0x31u) {
        result.error = FreeMapSectionError::wrong_format_marker;
        return result;
    }
    if (input.size < kFreeMapSkippedSpanStart) {
        result.error = FreeMapSectionError::truncated_trailing_header;
        return result;
    }

    FreeMapSectionData& out = result.section;
    for (std::size_t i = 0; i < kFreeMapSectionPrefixSize; ++i) {
        out.rawPrefix[i] = input.data[i];
    }
    out.rawHeaderByte1 = readSignedByte(input.data[1]);
    out.rawHeaderByte2 = readSignedByte(input.data[2]);
    out.rawControlFlagsByte11 = input.data[11];
    out.rawMapDataByte15 = input.data[15];
    for (std::size_t i = 0; i < out.rawStateDataBytes25To28.size(); ++i) {
        out.rawStateDataBytes25To28[i] = readSignedByte(input.data[25 + i]);
        out.stateDataSeeds[i].initialItemCursorBaseIndex =
            out.rawStateDataBytes25To28[i];
    }
    out.rawMapDataByte29 = readSignedByte(input.data[29]);
    out.rawMapDataByte30 = readSignedByte(input.data[30]);

    for (std::size_t index = 0; index < kFreeMapBaseDataCount; ++index) {
        const std::size_t offset =
            kFreeMapBaseDataOffset + index * kFreeMapBaseDataRecordSize;
        const std::uint8_t* record = input.data + offset;
        BaseDataSeed& base = out.bases[index];

        for (std::size_t i = 0; i < kFreeMapBaseDataRecordSize; ++i) {
            base.rawBytes[i] = record[i];
        }
        base.baseTypeIndex = readSignedByte(record[0]);
        base.ownerStateIndex = readSignedByte(record[1]);
        base.neutralSoldierCount = record[2];

        for (std::size_t direction = 0; direction < 4; ++direction) {
            base.neighborBaseIndices[direction] =
                readSignedByte(record[3 + direction]);
            const unsigned shift = static_cast<unsigned>(6 - direction * 2);
            base.passabilityRules[direction] =
                static_cast<std::uint8_t>((record[7] >> shift) & 0x03u);
        }

        for (std::size_t option = 0; option < 3; ++option) {
            base.itemDrops[option].rewardCode =
                readSignedByte(record[8 + option * 2]);
            base.itemDrops[option].threshold = record[9 + option * 2];
        }
    }

    out.extentByte0 = input.data[kFreeMapBaseDataEnd];
    out.extentByte1 = input.data[kFreeMapBaseDataEnd + 1];
    out.rawTrailingByte599 = readSignedByte(input.data[kFreeMapBaseDataEnd + 2]);
    out.rawTrailingByte59A = input.data[kFreeMapBaseDataEnd + 3];

    const std::size_t extentCount =
        static_cast<std::size_t>(out.extentByte0) * out.extentByte1;
    out.skippedSpanSize = extentCount * 2;
    const std::size_t gapOffset =
        kFreeMapSkippedSpanStart + out.skippedSpanSize * 2;
    out.modeByteOffset = gapOffset + 1;
    if (out.modeByteOffset >= input.size) {
        result.error = FreeMapSectionError::truncated_skipped_spans;
        result.section = FreeMapSectionData{};
        return result;
    }

    out.skippedSpan0 = {input.data + kFreeMapSkippedSpanStart, out.skippedSpanSize};
    out.skippedSpan1 = {
        input.data + kFreeMapSkippedSpanStart + out.skippedSpanSize,
        out.skippedSpanSize
    };
    out.rawGapByte = input.data[gapOffset];
    out.rawModeByte = input.data[out.modeByteOffset];
    const std::size_t afterMode = out.modeByteOffset + 1;
    out.bytesAfterMode = {input.data + afterMode, input.size - afterMode};

    result.error = FreeMapSectionError::none;
    return result;
}

} // namespace hills_and_rivers::resources
