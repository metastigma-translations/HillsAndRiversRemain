#pragma once

// Lossless structural codec for the original Game::suspendSave() int32 vector.
// It validates the fixed Game/STATE_DATA/BASE_DATA/ARMY_DATA/camera/Script
// prefix and the mutually exclusive process-18 Result or non-18 EventText +
// OverrideMap tail. It deliberately does not reinterpret raw component words
// or perform platform persistence.

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <vector>

namespace hills_and_rivers::game {

inline constexpr std::size_t kGameSuspendGamePrefixWordCount = 47;
inline constexpr std::size_t kGameSuspendResultTierHistoryOffset = 37;
inline constexpr std::size_t kGameSuspendResultTierHistoryWordCount = 10;
inline constexpr std::size_t kGameSuspendStateDataOffset = 47;
inline constexpr std::size_t kGameSuspendStateDataWordCount = 160;
inline constexpr std::size_t kGameSuspendBaseDataOffset = 207;
inline constexpr std::size_t kGameSuspendBaseDataWordCount = 3500;
inline constexpr std::size_t kGameSuspendArmyDataOffset = 3707;
inline constexpr std::size_t kGameSuspendArmyDataWordCount = 420;
inline constexpr std::size_t kGameSuspendCameraAuxOffset = 4127;
inline constexpr std::size_t kGameSuspendCameraAuxWordCount = 5;
inline constexpr std::size_t kGameSuspendScriptOffset = 4132;
inline constexpr std::size_t kGameSuspendScriptWordCount = 72;
inline constexpr std::size_t kGameSuspendFixedWordCount = 4204;
inline constexpr std::int32_t kGameSuspendResultProcess = 18;

struct GameSuspendWordRange {
    std::size_t offset{0};
    std::size_t count{0};

    [[nodiscard]] constexpr std::size_t endOffset() const noexcept {
        return offset + count;
    }

    friend constexpr bool operator==(
        const GameSuspendWordRange& left,
        const GameSuspendWordRange& right) noexcept {
        return left.offset == right.offset && left.count == right.count;
    }

    friend constexpr bool operator!=(
        const GameSuspendWordRange& left,
        const GameSuspendWordRange& right) noexcept {
        return !(left == right);
    }
};

enum class GameSuspendPayloadTailKind {
    result,
    event_text_and_override_map
};

enum class GameSuspendPayloadError {
    none,
    null_source,
    truncated_fixed_prefix,
    missing_result_component,
    unexpected_result_tail_length,
    missing_event_text_header,
    negative_event_text_word_count,
    invalid_event_text_word_count,
    truncated_event_text_component,
    missing_first_override_count,
    negative_first_override_word_count,
    invalid_first_override_word_count,
    truncated_first_override_component,
    missing_second_override_count,
    negative_second_override_word_count,
    invalid_second_override_word_count,
    truncated_second_override_component,
    trailing_words,
    byte_count_not_word_aligned,
    null_byte_destination,
    destination_size_mismatch
};

// Exact word-preserving representation of one getter-produced native suspend
// payload. The component ranges identify the confirmed vector boundaries;
// opaque scalar/component words are intentionally left uninterpreted.
class GameSuspendPayload {
public:
    using Words = std::vector<std::int32_t>;

    [[nodiscard]] static std::optional<GameSuspendPayload> decode(
        const std::int32_t* source,
        std::size_t wordCount,
        GameSuspendPayloadError* error = nullptr)
    {
        setError(error, GameSuspendPayloadError::none);
        if (source == nullptr) {
            setError(error, GameSuspendPayloadError::null_source);
            return std::nullopt;
        }

        GameSuspendPayload payload{};
        if (!payload.buildLayout(source, wordCount, error)) {
            return std::nullopt;
        }
        payload.words_.assign(source, source + wordCount);
        return payload;
    }

    // NSData is a little-endian sequence of native 32-bit int words in both
    // supplied ARM slices. This entry point decodes those bytes independent
    // of the host machine's byte order.
    [[nodiscard]] static std::optional<GameSuspendPayload> decodeLittleEndianBytes(
        const std::uint8_t* source,
        std::size_t byteCount,
        GameSuspendPayloadError* error = nullptr)
    {
        setError(error, GameSuspendPayloadError::none);
        if (source == nullptr) {
            setError(error, GameSuspendPayloadError::null_source);
            return std::nullopt;
        }
        if ((byteCount % sizeof(std::int32_t)) != 0u) {
            setError(error, GameSuspendPayloadError::byte_count_not_word_aligned);
            return std::nullopt;
        }

        Words decodedWords{};
        decodedWords.reserve(byteCount / sizeof(std::int32_t));
        for (std::size_t offset = 0; offset < byteCount; offset += 4u) {
            const std::uint32_t bits =
                static_cast<std::uint32_t>(source[offset]) |
                (static_cast<std::uint32_t>(source[offset + 1u]) << 8u) |
                (static_cast<std::uint32_t>(source[offset + 2u]) << 16u) |
                (static_cast<std::uint32_t>(source[offset + 3u]) << 24u);
            std::int32_t value{};
            static_assert(sizeof(value) == sizeof(bits),
                          "native suspend words must be 32-bit");
            std::memcpy(&value, &bits, sizeof(value));
            decodedWords.push_back(value);
        }

        return decode(
            decodedWords.data(), decodedWords.size(), error);
    }

    [[nodiscard]] bool copyWordsTo(
        std::int32_t* destination,
        std::size_t destinationWordCount) const noexcept
    {
        if (destination == nullptr) return false;
        if (destinationWordCount != words_.size()) return false;
        for (std::size_t index = 0; index < words_.size(); ++index) {
            destination[index] = words_[index];
        }
        return true;
    }

    [[nodiscard]] bool copyLittleEndianBytesTo(
        std::uint8_t* destination,
        std::size_t destinationByteCount) const noexcept
    {
        if (destination == nullptr) return false;
        if (words_.size() > static_cast<std::size_t>(-1) / 4u ||
            destinationByteCount != words_.size() * 4u) {
            return false;
        }
        for (std::size_t index = 0; index < words_.size(); ++index) {
            const std::uint32_t bits =
                static_cast<std::uint32_t>(words_[index]);
            const std::size_t offset = index * 4u;
            destination[offset] = static_cast<std::uint8_t>(bits & 0xFFu);
            destination[offset + 1u] =
                static_cast<std::uint8_t>((bits >> 8u) & 0xFFu);
            destination[offset + 2u] =
                static_cast<std::uint8_t>((bits >> 16u) & 0xFFu);
            destination[offset + 3u] =
                static_cast<std::uint8_t>((bits >> 24u) & 0xFFu);
        }
        return true;
    }

    [[nodiscard]] const Words& words() const noexcept { return words_; }
    [[nodiscard]] std::size_t wordCount() const noexcept { return words_.size(); }
    [[nodiscard]] std::int32_t savedProcessSelector() const noexcept {
        return words_.size() > 3u ? words_[3] : -1;
    }
    // Game +0xA7E0 is outer-suspend word 2 / NSData byte offset +0x08.
    // It is distinct from the process selector at Game +0xA844 / word 3.
    [[nodiscard]] std::int32_t savedMapIndexA7E0() const noexcept {
        return words_.size() > 2u ? words_[2] : -1;
    }
    [[nodiscard]] GameSuspendPayloadTailKind tailKind() const noexcept {
        return tailKind_;
    }

    [[nodiscard]] GameSuspendWordRange gamePrefixRange() const noexcept {
        return {0u, kGameSuspendGamePrefixWordCount};
    }
    // Game +0xA854[10] is copied verbatim at outer vector words 37..46.
    [[nodiscard]] GameSuspendWordRange resultTierHistoryRange() const noexcept {
        return {kGameSuspendResultTierHistoryOffset,
                kGameSuspendResultTierHistoryWordCount};
    }
    [[nodiscard]] GameSuspendWordRange stateDataRange() const noexcept {
        return {kGameSuspendStateDataOffset, kGameSuspendStateDataWordCount};
    }
    [[nodiscard]] GameSuspendWordRange baseDataRange() const noexcept {
        return {kGameSuspendBaseDataOffset, kGameSuspendBaseDataWordCount};
    }
    [[nodiscard]] GameSuspendWordRange armyDataRange() const noexcept {
        return {kGameSuspendArmyDataOffset, kGameSuspendArmyDataWordCount};
    }
    [[nodiscard]] GameSuspendWordRange cameraAuxRange() const noexcept {
        return {kGameSuspendCameraAuxOffset, kGameSuspendCameraAuxWordCount};
    }
    [[nodiscard]] GameSuspendWordRange scriptRange() const noexcept {
        return {kGameSuspendScriptOffset, kGameSuspendScriptWordCount};
    }

    [[nodiscard]] std::optional<GameSuspendWordRange>
    resultRange() const noexcept
    {
        return tailKind_ == GameSuspendPayloadTailKind::result
            ? resultRange_ : std::nullopt;
    }
    [[nodiscard]] std::optional<GameSuspendWordRange>
    eventTextBlockRange() const noexcept
    {
        if (tailKind_ != GameSuspendPayloadTailKind::event_text_and_override_map) {
            return std::nullopt;
        }
        return std::optional<GameSuspendWordRange>{eventTextBlockRange_};
    }
    [[nodiscard]] std::optional<GameSuspendWordRange>
    eventTextRecordWordsRange() const noexcept
    {
        if (tailKind_ != GameSuspendPayloadTailKind::event_text_and_override_map) {
            return std::nullopt;
        }
        return std::optional<GameSuspendWordRange>{eventTextRecordWordsRange_};
    }
    [[nodiscard]] std::optional<GameSuspendWordRange>
    overrideMapBlockRange() const noexcept
    {
        if (tailKind_ != GameSuspendPayloadTailKind::event_text_and_override_map) {
            return std::nullopt;
        }
        return std::optional<GameSuspendWordRange>{overrideMapBlockRange_};
    }
    [[nodiscard]] std::optional<GameSuspendWordRange>
    overrideMapFirstCoordinateWordsRange() const noexcept
    {
        if (tailKind_ != GameSuspendPayloadTailKind::event_text_and_override_map) {
            return std::nullopt;
        }
        return std::optional<GameSuspendWordRange>{overrideMapFirstCoordinateWordsRange_};
    }
    [[nodiscard]] std::optional<GameSuspendWordRange>
    overrideMapSecondCoordinateWordsRange() const noexcept
    {
        if (tailKind_ != GameSuspendPayloadTailKind::event_text_and_override_map) {
            return std::nullopt;
        }
        return std::optional<GameSuspendWordRange>{overrideMapSecondCoordinateWordsRange_};
    }

    [[nodiscard]] std::optional<std::size_t> eventTextRecordCount() const noexcept {
        if (tailKind_ != GameSuspendPayloadTailKind::event_text_and_override_map) {
            return std::nullopt;
        }
        return eventTextRecordWordsRange_.count / 4u;
    }
    [[nodiscard]] std::optional<std::size_t>
    overrideMapFirstRecordCount() const noexcept
    {
        if (tailKind_ != GameSuspendPayloadTailKind::event_text_and_override_map) {
            return std::nullopt;
        }
        return overrideMapFirstCoordinateWordsRange_.count / 2u;
    }
    [[nodiscard]] std::optional<std::size_t>
    overrideMapSecondRecordCount() const noexcept
    {
        if (tailKind_ != GameSuspendPayloadTailKind::event_text_and_override_map) {
            return std::nullopt;
        }
        return overrideMapSecondCoordinateWordsRange_.count / 2u;
    }

private:
    static void setError(
        GameSuspendPayloadError* error,
        GameSuspendPayloadError value) noexcept
    {
        if (error != nullptr) *error = value;
    }

    [[nodiscard]] bool buildLayout(
        const std::int32_t* source,
        std::size_t wordCount,
        GameSuspendPayloadError* error) noexcept
    {
        if (wordCount < kGameSuspendFixedWordCount) {
            setError(error, GameSuspendPayloadError::truncated_fixed_prefix);
            return false;
        }

        if (source[3] == kGameSuspendResultProcess) {
            const std::size_t expected =
                kGameSuspendFixedWordCount + 4u;
            if (wordCount < expected) {
                setError(error, GameSuspendPayloadError::missing_result_component);
                return false;
            }
            if (wordCount > expected) {
                setError(error, GameSuspendPayloadError::unexpected_result_tail_length);
                return false;
            }
            tailKind_ = GameSuspendPayloadTailKind::result;
            resultRange_ = GameSuspendWordRange{
                kGameSuspendFixedWordCount, 4u};
            return true;
        }

        tailKind_ = GameSuspendPayloadTailKind::event_text_and_override_map;
        std::size_t cursor = kGameSuspendFixedWordCount;
        if (cursor >= wordCount) {
            setError(error, GameSuspendPayloadError::missing_event_text_header);
            return false;
        }

        const std::int32_t rawEventTextWords = source[cursor];
        if (rawEventTextWords < 0) {
            setError(error, GameSuspendPayloadError::negative_event_text_word_count);
            return false;
        }
        const std::size_t eventTextWords =
            static_cast<std::size_t>(rawEventTextWords);
        if ((eventTextWords % 4u) != 0u) {
            setError(error, GameSuspendPayloadError::invalid_event_text_word_count);
            return false;
        }
        if (eventTextWords > wordCount - cursor - 1u) {
            setError(error, GameSuspendPayloadError::truncated_event_text_component);
            return false;
        }
        eventTextBlockRange_ = GameSuspendWordRange{
            cursor, eventTextWords + 1u};
        eventTextRecordWordsRange_ = GameSuspendWordRange{
            cursor + 1u, eventTextWords};
        cursor += eventTextWords + 1u;

        if (cursor >= wordCount) {
            setError(error, GameSuspendPayloadError::missing_first_override_count);
            return false;
        }
        const std::int32_t rawFirstWords = source[cursor];
        if (rawFirstWords < 0) {
            setError(error, GameSuspendPayloadError::negative_first_override_word_count);
            return false;
        }
        const std::size_t firstWords = static_cast<std::size_t>(rawFirstWords);
        if ((firstWords % 2u) != 0u) {
            setError(error, GameSuspendPayloadError::invalid_first_override_word_count);
            return false;
        }
        if (firstWords > wordCount - cursor - 1u) {
            setError(error, GameSuspendPayloadError::truncated_first_override_component);
            return false;
        }
        const std::size_t overrideStart = cursor;
        const std::size_t firstCoordinateStart = cursor + 1u;
        cursor += 1u + firstWords;

        if (cursor >= wordCount) {
            setError(error, GameSuspendPayloadError::missing_second_override_count);
            return false;
        }
        const std::int32_t rawSecondWords = source[cursor];
        if (rawSecondWords < 0) {
            setError(error, GameSuspendPayloadError::negative_second_override_word_count);
            return false;
        }
        const std::size_t secondWords = static_cast<std::size_t>(rawSecondWords);
        if ((secondWords % 2u) != 0u) {
            setError(error, GameSuspendPayloadError::invalid_second_override_word_count);
            return false;
        }
        if (secondWords > wordCount - cursor - 1u) {
            setError(error, GameSuspendPayloadError::truncated_second_override_component);
            return false;
        }
        const std::size_t secondCoordinateStart = cursor + 1u;
        cursor += 1u + secondWords;

        if (cursor != wordCount) {
            setError(error, GameSuspendPayloadError::trailing_words);
            return false;
        }

        overrideMapBlockRange_ = GameSuspendWordRange{
            overrideStart, 2u + firstWords + secondWords};
        overrideMapFirstCoordinateWordsRange_ = GameSuspendWordRange{
            firstCoordinateStart, firstWords};
        overrideMapSecondCoordinateWordsRange_ = GameSuspendWordRange{
            secondCoordinateStart, secondWords};
        return true;
    }

    Words words_{};
    GameSuspendPayloadTailKind tailKind_{
        GameSuspendPayloadTailKind::result};
    std::optional<GameSuspendWordRange> resultRange_{};
    GameSuspendWordRange eventTextBlockRange_{};
    GameSuspendWordRange eventTextRecordWordsRange_{};
    GameSuspendWordRange overrideMapBlockRange_{};
    GameSuspendWordRange overrideMapFirstCoordinateWordsRange_{};
    GameSuspendWordRange overrideMapSecondCoordinateWordsRange_{};
};

static_assert(
    kGameSuspendResultTierHistoryOffset + kGameSuspendResultTierHistoryWordCount ==
        kGameSuspendGamePrefixWordCount,
    "Game +0xA854 tier-history array must remain inside the 47-word prefix");
static_assert(
    kGameSuspendGamePrefixWordCount + kGameSuspendStateDataWordCount ==
        kGameSuspendBaseDataOffset,
    "suspend STATE_DATA segment must end at BASE_DATA element 207");
static_assert(
    kGameSuspendBaseDataOffset + kGameSuspendBaseDataWordCount ==
        kGameSuspendArmyDataOffset,
    "suspend BASE_DATA projection must end at ARMY_DATA element 3707");
static_assert(
    kGameSuspendArmyDataOffset + kGameSuspendArmyDataWordCount ==
        kGameSuspendCameraAuxOffset,
    "suspend ARMY_DATA segment must end at camera/aux element 4127");
static_assert(
    kGameSuspendCameraAuxOffset + kGameSuspendCameraAuxWordCount ==
        kGameSuspendScriptOffset,
    "suspend camera/aux segment must end at Script element 4132");
static_assert(
    kGameSuspendScriptOffset + kGameSuspendScriptWordCount ==
        kGameSuspendFixedWordCount,
    "suspend fixed prefix must end at element 4204");
static_assert(sizeof(std::int32_t) == 4,
              "native suspend vector entries are 32-bit integers");

} // namespace hills_and_rivers::game
