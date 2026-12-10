#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::game {

inline constexpr std::size_t kStateDataSuspendWordCount = 40;
inline constexpr std::size_t kStateDataSuspendRecordBytes =
    kStateDataSuspendWordCount * sizeof(std::int32_t);

// Exact STATE_DATA contribution to the suspend vector: 40 int32 words.
// This is intentionally not a C++ mirror of the 0xAC-byte in-memory struct.
class StateDataSuspendRecord {
public:
    using Words = std::array<std::int32_t,kStateDataSuspendWordCount>;

    static constexpr std::size_t kWordCount = kStateDataSuspendWordCount;
    static constexpr std::size_t kByteCount = kStateDataSuspendRecordBytes;

    StateDataSuspendRecord() = default;

    explicit StateDataSuspendRecord(const Words& words) noexcept
        : words_(words) {}

    // Map a native STATE_DATA byte offset to its packed vector word index.
    // The unpersisted +0x18..+0x23 bytes intentionally return nullopt.
    [[nodiscard]] static constexpr std::optional<std::size_t>
    packedWordIndexForNativeOffset(std::size_t offset) noexcept {
        switch (offset) {
        case 0x00: return 0;
        case 0x04: return 1;
        case 0x08: return 2;
        case 0x0C: return 3;
        case 0x10: return 4;
        case 0x14: return 5;
        case 0x24: return 6;
        default: break;
        }

        if (offset >= 0x28 && offset < 0x3C &&
            ((offset - 0x28) % sizeof(std::int32_t)) == 0) {
            return 7 + (offset - 0x28) / sizeof(std::int32_t);
        }
        if (offset >= 0x3C && offset < 0x64 &&
            ((offset - 0x3C) % sizeof(std::int32_t)) == 0) {
            return 12 + (offset - 0x3C) / sizeof(std::int32_t);
        }
        if (offset >= 0x64 && offset < 0x84 &&
            ((offset - 0x64) % sizeof(std::int32_t)) == 0) {
            return 22 + (offset - 0x64) / sizeof(std::int32_t);
        }
        if (offset >= 0x84 && offset < 0xAC &&
            ((offset - 0x84) % sizeof(std::int32_t)) == 0) {
            return 30 + (offset - 0x84) / sizeof(std::int32_t);
        }
        return std::nullopt;
    }

    [[nodiscard]] std::optional<std::int32_t> valueAtNativeOffset(
        std::size_t offset) const noexcept {
        const auto index = packedWordIndexForNativeOffset(offset);
        return index.has_value()
            ? std::optional<std::int32_t>{words_[*index]}
            : std::nullopt;
    }

    [[nodiscard]] bool setValueAtNativeOffset(
        std::size_t offset,
        std::int32_t value) noexcept {
        const auto index = packedWordIndexForNativeOffset(offset);
        if (!index.has_value()) return false;
        words_[*index] = value;
        return true;
    }

    [[nodiscard]] std::int32_t teamIndex() const noexcept {
        return words_[0];
    }

    [[nodiscard]] std::int32_t mainHeadBaseIndex() const noexcept {
        return words_[1];
    }

    [[nodiscard]] std::int32_t fieldHqBaseIndex() const noexcept {
        return words_[4];
    }

    [[nodiscard]] std::int32_t fieldHqDurationSlot8() const noexcept {
        return words_[20];
    }

    [[nodiscard]] const Words& words() const noexcept {
        return words_;
    }

    // The native serializer uses vector<int> elements, not a byte-packed
    // structure. Require exactly 40 32-bit words to prevent cursor drift.
    [[nodiscard]] static std::optional<StateDataSuspendRecord> fromWords(
        const std::int32_t* source,
        std::size_t wordCount) noexcept {
        if (source == nullptr || wordCount != kWordCount) {
            return std::nullopt;
        }
        Words copied{};
        for (std::size_t index = 0; index < kWordCount; ++index) {
            copied[index] = source[index];
        }
        return StateDataSuspendRecord{copied};
    }

    [[nodiscard]] bool copyWordsTo(
        std::int32_t* destination,
        std::size_t wordCount) const noexcept {
        if (destination == nullptr || wordCount != kWordCount) {
            return false;
        }
        for (std::size_t index = 0; index < kWordCount; ++index) {
            destination[index] = words_[index];
        }
        return true;
    }

private:
    Words words_{};
};

static_assert(sizeof(std::int32_t) == 4,
              "native suspend STATE_DATA entries are 32-bit int words");
static_assert(sizeof(StateDataSuspendRecord) == kStateDataSuspendRecordBytes,
              "packed STATE_DATA adapter must remain exactly 160 bytes");

} // namespace hills_and_rivers::game
