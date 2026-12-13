#pragma once

// Portable mirror of the native SaveData::Skip object and its shared
// "direct_flag.dat" NSUserDefaults payload. This codec is platform-neutral;
// a concrete application must supply the preference/blob store.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::game {

inline constexpr char kSaveDataSkipPreferenceKey[] = "direct_flag.dat";
inline constexpr std::size_t kSaveDataSkipIntroductionMarkerCount = 40u;
inline constexpr std::size_t kSaveDataSkipGroup2WordCount = 16u;
inline constexpr std::size_t kSaveDataSkipPayloadInt32Count = 58u;
inline constexpr std::size_t kSaveDataSkipPayloadByteCount =
    kSaveDataSkipPayloadInt32Count * sizeof(std::uint32_t);
inline constexpr std::size_t kSaveDataSkipHeaderOffset = 0u;
inline constexpr std::size_t kSaveDataSkipIntroductionWordsOffset = 8u;
inline constexpr std::size_t kSaveDataSkipGroup2WordsOffset = 168u;

static_assert(kSaveDataSkipPayloadByteCount == 232u,
              "native direct_flag.dat payload is exactly 232 bytes");
static_assert(
    kSaveDataSkipIntroductionWordsOffset
        + kSaveDataSkipIntroductionMarkerCount * 4u
        == kSaveDataSkipGroup2WordsOffset,
    "the 40 widened Introduction markers precede group-2 words");
static_assert(
    kSaveDataSkipGroup2WordsOffset
        + kSaveDataSkipGroup2WordCount * 4u
        == kSaveDataSkipPayloadByteCount,
    "the 16 group-2 words end at byte 232");

// Mirrors SaveData::Skip:
//   +0x00: boost::array<bool, 40>
//   +0x28: boost::array<int, 16>
//
// The group-2 values are represented as uint32_t so all native int bit
// patterns are preserved without signed-conversion assumptions.
struct SaveDataSkipSnapshot {
    using IntroductionMarkers =
        std::array<bool, kSaveDataSkipIntroductionMarkerCount>;
    using Group2Words =
        std::array<std::uint32_t, kSaveDataSkipGroup2WordCount>;
    using Blob = std::array<std::uint8_t, kSaveDataSkipPayloadByteCount>;

    enum class DecodeError {
        none,
        null_source,
        truncated_payload
    };

    IntroductionMarkers introductionMarkers{};
    Group2Words group2Words{};

    [[nodiscard]] std::optional<bool> introductionSkipMarked(
        std::size_t index) const noexcept {
        if (index >= introductionMarkers.size()) return std::nullopt;
        return introductionMarkers[index];
    }

    [[nodiscard]] bool setIntroductionSkipMarker(
        std::size_t index,
        bool marked) noexcept {
        if (index >= introductionMarkers.size()) return false;
        introductionMarkers[index] = marked;
        return true;
    }

    void setGroup2Words(const Group2Words& words) noexcept {
        group2Words = words;
    }

    [[nodiscard]] Blob encodeLittleEndianBytes() const noexcept {
        Blob bytes{};
        // Native save() writes two int32 literals; native load() skips them
        // rather than validating them.
        writeU32LE(bytes, 0u, 1u);
        writeU32LE(bytes, 4u, 0u);

        for (std::size_t index = 0;
             index < introductionMarkers.size();
             ++index) {
            writeU32LE(bytes,
                kSaveDataSkipIntroductionWordsOffset + index * 4u,
                introductionMarkers[index] ? 1u : 0u);
        }
        for (std::size_t index = 0; index < group2Words.size(); ++index) {
            writeU32LE(bytes,
                kSaveDataSkipGroup2WordsOffset + index * 4u,
                group2Words[index]);
        }
        return bytes;
    }

    [[nodiscard]] static std::optional<SaveDataSkipSnapshot>
    decodeLittleEndianBytes(
        const std::uint8_t* source,
        std::size_t byteCount,
        DecodeError* error = nullptr) noexcept {
        setError(error, DecodeError::none);
        if (source == nullptr) {
            setError(error, DecodeError::null_source);
            return std::nullopt;
        }
        if (byteCount < kSaveDataSkipPayloadByteCount) {
            setError(error, DecodeError::truncated_payload);
            return std::nullopt;
        }

        SaveDataSkipSnapshot snapshot{};
        // The native load() starts reading at bytes +8. It does not inspect
        // the two leading header words; preserve that compatibility.
        for (std::size_t index = 0;
             index < snapshot.introductionMarkers.size();
             ++index) {
            const std::uint32_t value = readU32LE(
                source,
                kSaveDataSkipIntroductionWordsOffset + index * 4u);
            snapshot.introductionMarkers[index] = value != 0u;
        }
        for (std::size_t index = 0;
             index < snapshot.group2Words.size();
             ++index) {
            snapshot.group2Words[index] = readU32LE(
                source,
                kSaveDataSkipGroup2WordsOffset + index * 4u);
        }
        // The native reader performs fixed copies and does not query NSData
        // length. Extra bytes are therefore ignored; short input is rejected
        // here to prevent an out-of-bounds portable read.
        return snapshot;
    }

private:
    static void setError(DecodeError* error, DecodeError value) noexcept {
        if (error != nullptr) *error = value;
    }

    static void writeU32LE(
        Blob& destination,
        std::size_t offset,
        std::uint32_t value) noexcept {
        destination[offset] = static_cast<std::uint8_t>(value & 0xFFu);
        destination[offset + 1u] =
            static_cast<std::uint8_t>((value >> 8u) & 0xFFu);
        destination[offset + 2u] =
            static_cast<std::uint8_t>((value >> 16u) & 0xFFu);
        destination[offset + 3u] =
            static_cast<std::uint8_t>((value >> 24u) & 0xFFu);
    }

    static std::uint32_t readU32LE(
        const std::uint8_t* source,
        std::size_t offset) noexcept {
        return static_cast<std::uint32_t>(source[offset]) |
            (static_cast<std::uint32_t>(source[offset + 1u]) << 8u) |
            (static_cast<std::uint32_t>(source[offset + 2u]) << 16u) |
            (static_cast<std::uint32_t>(source[offset + 3u]) << 24u);
    }
};

} // namespace hills_and_rivers::game
