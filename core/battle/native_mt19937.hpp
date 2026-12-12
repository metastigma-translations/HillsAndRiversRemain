#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace hills_and_rivers::battle {

inline constexpr std::size_t kNativeMt19937WordCount = 624;
inline constexpr std::size_t kNativeMt19937BankCount = 2;
inline constexpr std::size_t kNativeMt19937StateWordCount =
    kNativeMt19937WordCount * kNativeMt19937BankCount;
inline constexpr std::uint32_t kNativeMt19937InitialIndex = 624;
inline constexpr std::uint32_t kNativeMt19937FinalIndex = 1248;
inline constexpr std::size_t kNativeMt19937SnapshotByteCount = 0x1384;

// Byte-for-byte shape of the original Boost MT19937 object on both game
// slices: two alternating 624-word banks followed by the cursor. Raw game
// memory is little-endian; each element here is one host uint32_t word.
struct NativeMt19937Snapshot {
    std::array<std::uint32_t, kNativeMt19937StateWordCount> words{};
    std::uint32_t index{kNativeMt19937InitialIndex};
};

static_assert(offsetof(NativeMt19937Snapshot, index) == 0x1380);
static_assert(sizeof(NativeMt19937Snapshot) == kNativeMt19937SnapshotByteCount);

// Reproduction of the game's Boost mersenne_twister<uint32_t, 32, 624, 397>
// state and draw sequence. Its sole data member is the raw snapshot layout,
// so a captured native block can be restored without losing its active bank
// or cursor. This models the engine only; it does not supply the game's
// time(0)-derived seed or any battle call-site scheduling.
class NativeMt19937 {
public:
    explicit NativeMt19937(std::uint32_t seed) noexcept {
        seedWith(seed);
    }

    // Boost seed() initializes Bank A and sets the cursor to 624. Bank B is
    // left untouched because it is regenerated before its first read.
    void seedWith(std::uint32_t seed) noexcept {
        state_.words[0] = seed;
        for (std::size_t i = 1; i < kNativeMt19937WordCount; ++i) {
            const std::uint32_t previous = state_.words[i - 1];
            state_.words[i] = 1812433253U * (previous ^ (previous >> 30)) +
                              static_cast<std::uint32_t>(i);
        }
        state_.index = kNativeMt19937InitialIndex;
    }

    [[nodiscard]] std::uint32_t operator()() noexcept {
        if (state_.index == kNativeMt19937InitialIndex) {
            twistBank(state_.words.data(),
                      state_.words.data() + kNativeMt19937WordCount);
        } else if (state_.index == kNativeMt19937FinalIndex) {
            twistBank(state_.words.data() + kNativeMt19937WordCount,
                      state_.words.data());
            state_.index = 0;
        }

        std::uint32_t value = state_.words[state_.index++];
        value ^= value >> 11;
        value ^= (value << 7) & 0x9D2C5680U;
        value ^= (value << 15) & 0xEFC60000U;
        value ^= value >> 18;
        return value;
    }

    // Import the exact little-endian memory block emitted by LLDB for the
    // native Boost object. Decode explicitly so the dump format is stable on
    // hosts with a different endianness; reject invalid sizes/cursors without
    // changing the current engine state.
    [[nodiscard]] bool restoreFromLittleEndianBytes(
        const std::uint8_t* bytes, std::size_t byteCount) noexcept
    {
        if (bytes == nullptr || byteCount != kNativeMt19937SnapshotByteCount) {
            return false;
        }

        NativeMt19937Snapshot candidate{};
        for (std::size_t i = 0; i < candidate.words.size(); ++i) {
            const std::size_t offset = i * sizeof(std::uint32_t);
            candidate.words[i] =
                static_cast<std::uint32_t>(bytes[offset]) |
                (static_cast<std::uint32_t>(bytes[offset + 1]) << 8) |
                (static_cast<std::uint32_t>(bytes[offset + 2]) << 16) |
                (static_cast<std::uint32_t>(bytes[offset + 3]) << 24);
        }

        constexpr std::size_t indexOffset =
            offsetof(NativeMt19937Snapshot, index);
        candidate.index =
            static_cast<std::uint32_t>(bytes[indexOffset]) |
            (static_cast<std::uint32_t>(bytes[indexOffset + 1]) << 8) |
            (static_cast<std::uint32_t>(bytes[indexOffset + 2]) << 16) |
            (static_cast<std::uint32_t>(bytes[indexOffset + 3]) << 24);
        return restore(candidate);
    }

    // Export in the native little-endian object layout for byte-for-byte
    // comparison with an LLDB memory dump.
    [[nodiscard]] bool writeLittleEndianBytes(
        std::uint8_t* bytes, std::size_t byteCount) const noexcept
    {
        if (bytes == nullptr || byteCount != kNativeMt19937SnapshotByteCount) {
            return false;
        }

        for (std::size_t i = 0; i < state_.words.size(); ++i) {
            const std::uint32_t word = state_.words[i];
            const std::size_t offset = i * sizeof(std::uint32_t);
            bytes[offset] = static_cast<std::uint8_t>(word);
            bytes[offset + 1] = static_cast<std::uint8_t>(word >> 8);
            bytes[offset + 2] = static_cast<std::uint8_t>(word >> 16);
            bytes[offset + 3] = static_cast<std::uint8_t>(word >> 24);
        }

        constexpr std::size_t indexOffset =
            offsetof(NativeMt19937Snapshot, index);
        bytes[indexOffset] = static_cast<std::uint8_t>(state_.index);
        bytes[indexOffset + 1] = static_cast<std::uint8_t>(state_.index >> 8);
        bytes[indexOffset + 2] = static_cast<std::uint8_t>(state_.index >> 16);
        bytes[indexOffset + 3] = static_cast<std::uint8_t>(state_.index >> 24);
        return true;
    }

    [[nodiscard]] NativeMt19937Snapshot snapshot() const noexcept {
        return state_;
    }

    [[nodiscard]] bool restore(
        const NativeMt19937Snapshot& snapshot) noexcept
    {
        if (snapshot.index > kNativeMt19937FinalIndex) {
            return false;
        }
        state_ = snapshot;
        return true;
    }

private:
    // The wraparound portion of the MT recurrence consumes values already
    // written into destination. Keeping two banks makes those dependencies
    // explicit and matches the original Boost object's absolute word index.
    static void twistBank(
        const std::uint32_t* source,
        std::uint32_t* destination) noexcept
    {
        constexpr std::uint32_t kUpperMask = 0x80000000U;
        constexpr std::uint32_t kLowerMask = 0x7FFFFFFFU;
        constexpr std::uint32_t kMatrixA = 0x9908B0DFU;
        constexpr std::size_t kRecurrenceOffset = 397;

        for (std::size_t i = 0; i < kNativeMt19937WordCount; ++i) {
            const std::size_t next =
                i + 1 < kNativeMt19937WordCount ? i + 1 : 0;
            const std::size_t recurrence = i + kRecurrenceOffset;
            const std::uint32_t nextWord =
                i + 1 < kNativeMt19937WordCount ? source[next] : destination[0];
            const std::uint32_t recurrenceWord =
                recurrence < kNativeMt19937WordCount
                    ? source[recurrence]
                    : destination[recurrence - kNativeMt19937WordCount];
            const std::uint32_t joined =
                (source[i] & kUpperMask) | (nextWord & kLowerMask);
            destination[i] = recurrenceWord ^ (joined >> 1) ^
                             ((joined & 1U) != 0 ? kMatrixA : 0U);
        }
    }

    NativeMt19937Snapshot state_{};
};

static_assert(std::is_standard_layout<NativeMt19937>::value);
static_assert(sizeof(NativeMt19937) == sizeof(NativeMt19937Snapshot));

} // namespace hills_and_rivers::battle
