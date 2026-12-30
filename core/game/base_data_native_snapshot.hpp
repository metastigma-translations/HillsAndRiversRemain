#pragma once

#include "map_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace hills_and_rivers::game {

inline constexpr std::size_t kNativeBaseDataRecordBytes = 0xB4;

using NativeBaseDataRecord =
    std::array<std::uint8_t, kNativeBaseDataRecordBytes>;
using NativeBaseDataSnapshot =
    std::array<NativeBaseDataRecord, kBaseCount>;

namespace base_data_native_snapshot_detail {

inline constexpr std::size_t kTypeIndexOffset = 0x00;
inline constexpr std::size_t kOwnerStateIndexOffset = 0x04;
// ItemDrop's one-shot BASE_DATA bitfield; only bit zero is tested/set.
inline constexpr std::size_t kItemDropGuardOffset = 0x2C;
inline constexpr std::size_t kSoldierCountsOffset = 0x08;
inline constexpr std::size_t kBattleAttackerStateOffset = 0x1C;
inline constexpr std::size_t kRawBattleWordOffset = 0x20;
inline constexpr std::size_t kTurnEndCounterOffset = 0x24;
inline constexpr std::size_t kCannonTargetOffset = 0x28;
inline constexpr std::size_t kShieldDurationOffset = 0x30;
inline constexpr std::size_t kNeighborLinksOffset = 0x34;
inline constexpr std::size_t kPassabilityRulesOffset = 0x44;
inline constexpr std::size_t kDirectionReservationMasksOffset = 0x54;
inline constexpr std::size_t kItemDropCodesOffset = 0x64;
inline constexpr std::size_t kItemDropThresholdsOffset = 0x70;
inline constexpr std::size_t kMatrixColumnOffset = 0x7C;
inline constexpr std::size_t kMatrixRowOffset = 0x80;
inline constexpr std::size_t kWorldXOffset = 0x84;
inline constexpr std::size_t kWorldYOffset = 0x88;
inline constexpr std::size_t kDispatchPoolOffset = 0x8C;
inline constexpr std::size_t kPendingSendOffset = 0xA0;

[[nodiscard]] inline std::int8_t readSignedByte(
    const NativeBaseDataRecord& record,
    std::size_t offset) noexcept
{
    std::int8_t value = 0;
    std::memcpy(&value, record.data() + offset, sizeof(value));
    return value;
}

inline void writeSignedByte(
    NativeBaseDataRecord& record,
    std::size_t offset,
    std::int8_t value) noexcept
{
    const std::uint8_t bits = static_cast<std::uint8_t>(value);
    record[offset] = bits;
}

[[nodiscard]] inline std::uint32_t readUInt32LE(
    const NativeBaseDataRecord& record,
    std::size_t offset) noexcept
{
    return static_cast<std::uint32_t>(record[offset])
        | (static_cast<std::uint32_t>(record[offset + 1]) << 8)
        | (static_cast<std::uint32_t>(record[offset + 2]) << 16)
        | (static_cast<std::uint32_t>(record[offset + 3]) << 24);
}

inline void writeUInt32LE(
    NativeBaseDataRecord& record,
    std::size_t offset,
    std::uint32_t value) noexcept
{
    record[offset] = static_cast<std::uint8_t>(value & 0xFFu);
    record[offset + 1] = static_cast<std::uint8_t>((value >> 8) & 0xFFu);
    record[offset + 2] = static_cast<std::uint8_t>((value >> 16) & 0xFFu);
    record[offset + 3] = static_cast<std::uint8_t>((value >> 24) & 0xFFu);
}

[[nodiscard]] inline std::int32_t readInt32LE(
    const NativeBaseDataRecord& record,
    std::size_t offset) noexcept
{
    const std::uint32_t bits = readUInt32LE(record, offset);
    std::int32_t value = 0;
    static_assert(sizeof(value) == sizeof(bits),
                  "native BASE_DATA words must remain 32-bit");
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

inline void writeInt32LE(
    NativeBaseDataRecord& record,
    std::size_t offset,
    std::int32_t value) noexcept
{
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    writeUInt32LE(record, offset, bits);
}

[[nodiscard]] inline float readFloat32LE(
    const NativeBaseDataRecord& record,
    std::size_t offset) noexcept
{
    const std::uint32_t bits = readUInt32LE(record, offset);
    float value = 0.0F;
    static_assert(sizeof(value) == sizeof(bits),
                  "native BASE_DATA coordinates must be 32-bit floats");
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

inline void writeFloat32LE(
    NativeBaseDataRecord& record,
    std::size_t offset,
    float value) noexcept
{
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    writeUInt32LE(record, offset, bits);
}

} // namespace base_data_native_snapshot_detail

static_assert(kNativeBaseDataRecordBytes == 0xB4,
              "native BASE_DATA records must remain 0xB4 bytes");
static_assert(sizeof(NativeBaseDataRecord) == 0xB4,
              "native BASE_DATA raw backing must not contain padding");
static_assert(kBaseCount == 100,
              "native BASE_DATA snapshot contains exactly 100 records");

} // namespace hills_and_rivers::game
