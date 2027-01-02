#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace hills_and_rivers::game {

inline constexpr std::size_t kNativeStateDataRecordBytes = 0xAC;

using NativeStateDataRecord =
    std::array<std::uint8_t, kNativeStateDataRecordBytes>;
using NativeStateDataSnapshot =
    std::array<NativeStateDataRecord, 4>;

inline constexpr std::size_t kItemInventorySlotCount = 5;
inline constexpr std::size_t kStateDataInventoryStateCount = 4;
using StateDataItemInventorySlots =
    std::array<std::int32_t, kItemInventorySlotCount>;
using StateDataItemInventorySnapshot =
    std::array<StateDataItemInventorySlots, kStateDataInventoryStateCount>;

namespace state_data_native_snapshot_detail {

inline constexpr std::size_t kTeamIndexOffset = 0x00;
inline constexpr std::size_t kMainHeadBaseIndexOffset = 0x04;
inline constexpr std::size_t kGeneralIndexOffset = 0x14;
inline constexpr std::size_t kBombTargetBaseIndexOffset = 0x08;
inline constexpr std::size_t kBombVariantOffset = 0x0C;
inline constexpr std::size_t kFieldHqBaseIndexOffset = 0x10;
// Five exact-value item IDs in STATE_DATA +0x28..+0x38.
inline constexpr std::size_t kComputerItemSelectionSlotOverrideOffset = 0x18;
inline constexpr std::size_t kComputerItemTargetBaseIndexOffset = 0x1C;
// Native ComputerUseItem(state,int) writes the independently selected Teleporter destination.
inline constexpr std::size_t kComputerTeleporterDestinationBaseIndexOffset = 0x20;
// Native GetItemIndex rejects a positive ComputerUseItem cooldown at this word.
inline constexpr std::size_t kComputerItemCooldownOffset = 0x24;
inline constexpr std::size_t kItemInventorySlotsOffset = 0x28;
inline constexpr std::size_t kEffectCountersOffset = 0x3C;
inline constexpr std::size_t kEffectCounterCount = 10;
inline constexpr std::size_t kBaseTypeCountersOffset = 0x64;
inline constexpr std::size_t kBaseTypeCounterCount = 8;
inline constexpr std::size_t kItemUseCountersOffset = 0x84;
inline constexpr std::size_t kItemUseCounterCount = 10;

[[nodiscard]] inline std::uint32_t readUInt32LE(
    const NativeStateDataRecord& record, std::size_t offset) noexcept {
    return static_cast<std::uint32_t>(record[offset])
        | (static_cast<std::uint32_t>(record[offset + 1]) << 8)
        | (static_cast<std::uint32_t>(record[offset + 2]) << 16)
        | (static_cast<std::uint32_t>(record[offset + 3]) << 24);
}

inline void writeUInt32LE(
    NativeStateDataRecord& record, std::size_t offset,
    std::uint32_t value) noexcept {
    record[offset] = static_cast<std::uint8_t>(value & 0xFFu);
    record[offset + 1] = static_cast<std::uint8_t>((value >> 8) & 0xFFu);
    record[offset + 2] = static_cast<std::uint8_t>((value >> 16) & 0xFFu);
    record[offset + 3] = static_cast<std::uint8_t>((value >> 24) & 0xFFu);
}

[[nodiscard]] inline std::int32_t readInt32LE(
    const NativeStateDataRecord& record, std::size_t offset) noexcept {
    const std::uint32_t bits = readUInt32LE(record, offset);
    std::int32_t value = 0;
    static_assert(sizeof(value) == sizeof(bits),
                  "native STATE_DATA words must remain 32-bit");
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

inline void writeInt32LE(
    NativeStateDataRecord& record, std::size_t offset,
    std::int32_t value) noexcept {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    writeUInt32LE(record, offset, bits);
}

static_assert(kItemInventorySlotsOffset +
                  kItemInventorySlotCount * sizeof(std::int32_t) ==
                  kEffectCountersOffset,
              "the five STATE_DATA inventory slots end exactly at +0x3C");

} // namespace state_data_native_snapshot_detail

static_assert(kNativeStateDataRecordBytes == 0xAC,
              "native STATE_DATA records must remain 0xAC bytes");
static_assert(sizeof(NativeStateDataRecord) == 0xAC,
              "STATE_DATA raw backing must not contain padding");
static_assert(NativeStateDataSnapshot{}.size() == 4,
              "native STATE_DATA contains exactly four faction records");

} // namespace hills_and_rivers::game
