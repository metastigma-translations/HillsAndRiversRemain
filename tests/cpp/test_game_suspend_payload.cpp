#include "../../core/game/game_suspend_payload.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

using namespace hills_and_rivers::game;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

std::vector<std::int32_t> makeFixedPrefix(std::int32_t process) {
    std::vector<std::int32_t> words(kGameSuspendFixedWordCount);
    for (std::size_t index = 0; index < words.size(); ++index) {
        words[index] = static_cast<std::int32_t>(
            0x51000000u + static_cast<std::uint32_t>(index * 37u));
    }
    words[3] = process;
    return words;
}

std::vector<std::int32_t> makeNonResultPayload(
    std::int32_t eventTextWords,
    std::int32_t firstOverrideWords,
    std::int32_t secondOverrideWords) {
    std::vector<std::int32_t> words = makeFixedPrefix(9);
    words.push_back(eventTextWords);
    for (std::int32_t index = 0; index < eventTextWords; ++index) {
        words.push_back(static_cast<std::int32_t>(0x61000000u
            + static_cast<std::uint32_t>(index * 19)));
    }
    words.push_back(firstOverrideWords);
    for (std::int32_t index = 0; index < firstOverrideWords; ++index) {
        words.push_back(static_cast<std::int32_t>(0x72000000u
            + static_cast<std::uint32_t>(index * 11)));
    }
    words.push_back(secondOverrideWords);
    for (std::int32_t index = 0; index < secondOverrideWords; ++index) {
        words.push_back(static_cast<std::int32_t>(0x73000000u
            + static_cast<std::uint32_t>(index * 13)));
    }
    return words;
}

bool testProcess18ResultBranchHasExactlyFourTailWords() {
    auto words = makeFixedPrefix(kGameSuspendResultProcess);
    words.insert(words.end(), {
        static_cast<std::int32_t>(0x7FFFFFFFu), 1, 0, 1
    });

    GameSuspendPayloadError error{};
    const auto decoded = GameSuspendPayload::decode(
        words.data(), words.size(), &error);
    if (!expect(decoded.has_value()
                    && error == GameSuspendPayloadError::none,
                "process 18 payload decodes with a four-word Result tail")) {
        return false;
    }

    const auto resultRange = decoded->resultRange();
    return expect(decoded->tailKind() == GameSuspendPayloadTailKind::result
                    && decoded->savedProcessSelector() == 18
                    && decoded->wordCount() == 4208
                    && resultRange.has_value()
                    && resultRange->offset == 4204
                    && resultRange->count == 4
                    && !decoded->eventTextBlockRange().has_value()
                    && !decoded->overrideMapBlockRange().has_value(),
                  "process 18 selects only Result[4] and excludes EventText/OverrideMap");
}

bool testNon18BranchParsesEventTextAndTwoOverrideStreams() {
    const auto words = makeNonResultPayload(8, 4, 2);
    GameSuspendPayloadError error{};
    const auto decoded = GameSuspendPayload::decode(
        words.data(), words.size(), &error);
    if (!expect(decoded.has_value()
                    && error == GameSuspendPayloadError::none,
                "non-18 payload decodes its count-prefixed variable tail")) {
        return false;
    }

    const auto eventBlock = decoded->eventTextBlockRange();
    const auto eventWords = decoded->eventTextRecordWordsRange();
    const auto overrideBlock = decoded->overrideMapBlockRange();
    const auto firstCoordinates =
        decoded->overrideMapFirstCoordinateWordsRange();
    const auto secondCoordinates =
        decoded->overrideMapSecondCoordinateWordsRange();

    return expect(decoded->tailKind() ==
                      GameSuspendPayloadTailKind::event_text_and_override_map
                    && decoded->savedProcessSelector() == 9
                    && decoded->eventTextRecordCount() == 2u
                    && decoded->overrideMapFirstRecordCount() == 2u
                    && decoded->overrideMapSecondRecordCount() == 1u
                    && eventBlock == GameSuspendWordRange{4204, 9}
                    && eventWords == GameSuspendWordRange{4205, 8}
                    && overrideBlock == GameSuspendWordRange{4213, 8}
                    && firstCoordinates == GameSuspendWordRange{4214, 4}
                    && secondCoordinates == GameSuspendWordRange{4219, 2},
                  "event records and both independent OverrideMap coordinate streams have exact ranges");
}

bool testEmptyNon18TailIsStillSelfDelimiting() {
    const auto words = makeNonResultPayload(0, 0, 0);
    const auto decoded = GameSuspendPayload::decode(words.data(), words.size());
    if (!expect(decoded.has_value(), "zero-length EventText and OverrideMap vectors decode")) {
        return false;
    }
    return expect(decoded->wordCount() == 4207
                    && decoded->eventTextRecordCount() == 0u
                    && decoded->overrideMapFirstRecordCount() == 0u
                    && decoded->overrideMapSecondRecordCount() == 0u
                    && decoded->overrideMapBlockRange() ==
                        GameSuspendWordRange{4205, 2},
                  "empty variable components retain their two explicit count headers");
}

bool testAllFixedComponentRangesAreExactAndLossless() {
    auto words = makeFixedPrefix(kGameSuspendResultProcess);
    words.insert(words.end(), {0, 1, 2, 3});
    const auto decoded = GameSuspendPayload::decode(words.data(), words.size());
    if (!expect(decoded.has_value(), "fixed component-range test payload decodes")) {
        return false;
    }

    const auto copied = decoded->words();
    return expect(decoded->gamePrefixRange() == GameSuspendWordRange{0, 47}
                    && decoded->stateDataRange() == GameSuspendWordRange{47, 160}
                    && decoded->baseDataRange() == GameSuspendWordRange{207, 3500}
                    && decoded->armyDataRange() == GameSuspendWordRange{3707, 420}
                    && decoded->cameraAuxRange() == GameSuspendWordRange{4127, 5}
                    && decoded->scriptRange() == GameSuspendWordRange{4132, 72}
                    && copied == words,
                  "fixed prefix components map to the native outer indices without changing raw words");
}

bool testWordCopyRoundTripsEveryOpaqueValue() {
    auto words = makeNonResultPayload(4, 2, 2);
    words[0] = std::numeric_limits<std::int32_t>::min();
    words[6] = std::numeric_limits<std::int32_t>::max();
    words[220] = -123456789;
    words[4000] = -1;
    const auto decoded = GameSuspendPayload::decode(words.data(), words.size());
    if (!expect(decoded.has_value(), "payload with signed opaque values decodes")) {
        return false;
    }
    std::vector<std::int32_t> copied(words.size(), 0);
    if (!expect(decoded->copyWordsTo(copied.data(), copied.size()),
                "word export accepts the exact destination length")) {
        return false;
    }
    return expect(copied == words
                    && !decoded->copyWordsTo(copied.data(), copied.size() - 1u)
                    && !decoded->copyWordsTo(nullptr, copied.size()),
                  "copy preserves every opaque word and rejects invalid output buffers");
}

bool testLittleEndianByteRoundTrip() {
    auto words = makeFixedPrefix(kGameSuspendResultProcess);
    words[0] = 0x01020304;
    words.insert(words.end(), {
        std::numeric_limits<std::int32_t>::min(), -1, 0x01020304, 1
    });
    const auto decoded = GameSuspendPayload::decode(words.data(), words.size());
    if (!expect(decoded.has_value(), "payload for byte round-trip decodes")) {
        return false;
    }

    std::vector<std::uint8_t> bytes(words.size() * 4u, 0);
    if (!expect(decoded->copyLittleEndianBytesTo(bytes.data(), bytes.size()),
                "little-endian byte export accepts exact NSData length")) {
        return false;
    }
    const auto byteDecoded = GameSuspendPayload::decodeLittleEndianBytes(
        bytes.data(), bytes.size());
    if (!expect(byteDecoded.has_value(),
                "little-endian NSData bytes decode on the portable codec")) {
        return false;
    }
    return expect(byteDecoded->words() == words
                    && bytes[0] == 0x01u
                    && bytes[1] == 0x02u
                    && bytes[2] == 0x03u
                    && bytes[3] == 0x04u
                    && !decoded->copyLittleEndianBytesTo(bytes.data(), bytes.size() - 1u)
                    && !decoded->copyLittleEndianBytesTo(nullptr, bytes.size()),
                  "little-endian conversion preserves signed values and rejects invalid buffers");
}

bool testRejectNullAndUnalignedInputs() {
    GameSuspendPayloadError error{};
    const auto nullWordPayload = GameSuspendPayload::decode(nullptr, 0, &error);
    if (!expect(!nullWordPayload.has_value()
                    && error == GameSuspendPayloadError::null_source,
                "null word input is rejected explicitly")) {
        return false;
    }

    const std::array<std::uint8_t, 3> unaligned{{1u, 2u, 3u}};
    const auto unalignedPayload = GameSuspendPayload::decodeLittleEndianBytes(
        unaligned.data(), unaligned.size(), &error);
    return expect(!unalignedPayload.has_value()
                    && error == GameSuspendPayloadError::byte_count_not_word_aligned,
                  "non-four-byte NSData length is rejected");
}

bool testRejectTruncatedFixedAndResultBranches() {
    auto fixed = makeFixedPrefix(9);
    fixed.pop_back();
    GameSuspendPayloadError error{};
    if (!expect(!GameSuspendPayload::decode(fixed.data(), fixed.size(), &error)
                    && error == GameSuspendPayloadError::truncated_fixed_prefix,
                "fixed prefix shorter than 4204 words is rejected")) {
        return false;
    }

    auto missingResult = makeFixedPrefix(kGameSuspendResultProcess);
    if (!expect(!GameSuspendPayload::decode(
                        missingResult.data(), missingResult.size(), &error)
                    && error == GameSuspendPayloadError::missing_result_component,
                "process 18 requires its four-word Result component")) {
        return false;
    }

    missingResult.insert(missingResult.end(), {0, 0, 0, 0, 0});
    return expect(!GameSuspendPayload::decode(
                        missingResult.data(), missingResult.size(), &error)
                    && error == GameSuspendPayloadError::unexpected_result_tail_length,
                  "process 18 rejects an unexpected second tail component");
}

bool testRejectEventTextCountAnomaliesAndTruncation() {
    GameSuspendPayloadError error{};
    auto negative = makeFixedPrefix(7);
    negative.push_back(-4);
    if (!expect(!GameSuspendPayload::decode(negative.data(), negative.size(), &error)
                    && error == GameSuspendPayloadError::negative_event_text_word_count,
                "negative EventText word count is rejected")) {
        return false;
    }

    auto unaligned = makeFixedPrefix(7);
    unaligned.push_back(3);
    if (!expect(!GameSuspendPayload::decode(unaligned.data(), unaligned.size(), &error)
                    && error == GameSuspendPayloadError::invalid_event_text_word_count,
                "EventText payload must contain complete four-word records")) {
        return false;
    }

    auto truncated = makeFixedPrefix(7);
    truncated.push_back(8);
    truncated.insert(truncated.end(), {1, 2, 3, 4});
    return expect(!GameSuspendPayload::decode(
                        truncated.data(), truncated.size(), &error)
                    && error == GameSuspendPayloadError::truncated_event_text_component,
                  "incomplete EventText record data is rejected before OverrideMap parsing");
}

bool testRejectOverrideMapCountAnomaliesAndTrailingData() {
    GameSuspendPayloadError error{};
    auto firstNegative = makeNonResultPayload(0, 0, 0);
    firstNegative[4205] = -2;
    if (!expect(!GameSuspendPayload::decode(firstNegative.data(), firstNegative.size(), &error)
                    && error == GameSuspendPayloadError::negative_first_override_word_count,
                "negative first OverrideMap word count is rejected")) {
        return false;
    }

    auto firstOdd = makeNonResultPayload(0, 0, 0);
    firstOdd[4205] = 3;
    if (!expect(!GameSuspendPayload::decode(firstOdd.data(), firstOdd.size(), &error)
                    && error == GameSuspendPayloadError::invalid_first_override_word_count,
                "first OverrideMap payload must contain complete x/y pairs")) {
        return false;
    }

    auto secondNegative = makeNonResultPayload(0, 2, 0);
    secondNegative[4208] = -1;
    if (!expect(!GameSuspendPayload::decode(secondNegative.data(), secondNegative.size(), &error)
                    && error == GameSuspendPayloadError::negative_second_override_word_count,
                "negative second OverrideMap word count is rejected")) {
        return false;
    }

    auto secondOdd = makeNonResultPayload(0, 2, 0);
    secondOdd[4208] = 1;
    if (!expect(!GameSuspendPayload::decode(secondOdd.data(), secondOdd.size(), &error)
                    && error == GameSuspendPayloadError::invalid_second_override_word_count,
                "second OverrideMap payload must contain complete x/y pairs")) {
        return false;
    }

    auto trailing = makeNonResultPayload(0, 0, 0);
    trailing.push_back(99);
    return expect(!GameSuspendPayload::decode(trailing.data(), trailing.size(), &error)
                    && error == GameSuspendPayloadError::trailing_words,
                  "non-18 payload rejects extra words after the second coordinate stream");
}

} // namespace

int main() {
    const bool success =
        testProcess18ResultBranchHasExactlyFourTailWords()
        && testNon18BranchParsesEventTextAndTwoOverrideStreams()
        && testEmptyNon18TailIsStillSelfDelimiting()
        && testAllFixedComponentRangesAreExactAndLossless()
        && testWordCopyRoundTripsEveryOpaqueValue()
        && testLittleEndianByteRoundTrip()
        && testRejectNullAndUnalignedInputs()
        && testRejectTruncatedFixedAndResultBranches()
        && testRejectEventTextCountAnomaliesAndTruncation()
        && testRejectOverrideMapCountAnomaliesAndTrailingData();
    if (success) {
        std::cout << "[PASS] 10 Game suspend payload codec test groups\n";
        return 0;
    }
    return 1;
}
