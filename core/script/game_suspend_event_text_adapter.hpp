#pragma once

// Restores only the EventText-owned raw EventData vector from the non-18
// outer Game suspend tail. Mode/map/cursor/cache/skip state are not part of
// this component and remain owned by their other native restore paths.

#include "../game/game_suspend_payload.hpp"
#include "script_event_text_runtime.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace hills_and_rivers::script {

enum class GameSuspendEventTextRestoreStatus {
    restored,
    result_branch_has_no_event_text,
    invalid_event_text_record_layout
};

[[nodiscard]] inline GameSuspendEventTextRestoreStatus
restoreEventTextRecordsFromGameSuspendPayload(
    ScriptEventTextSnapshot& snapshot,
    const game::GameSuspendPayload& payload)
{
    const auto recordWords = payload.eventTextRecordWordsRange();
    if (!recordWords.has_value()) {
        return GameSuspendEventTextRestoreStatus::result_branch_has_no_event_text;
    }

    const auto& outerWords = payload.words();
    if ((recordWords->count % kNativeEventDataWordCount) != 0u ||
        recordWords->endOffset() > outerWords.size()) {
        return GameSuspendEventTextRestoreStatus::invalid_event_text_record_layout;
    }

    std::vector<NativeEventDataRecord> restored{};
    restored.reserve(recordWords->count / kNativeEventDataWordCount);

    for (std::size_t offset = 0;
         offset < recordWords->count;
         offset += kNativeEventDataWordCount) {
        const std::size_t start = recordWords->offset + offset;
        restored.push_back(NativeEventDataRecord{{
            outerWords[start],
            outerWords[start + 1u],
            outerWords[start + 2u],
            outerWords[start + 3u]
        }});
    }

    // The native setter resizes/writes EventText +0x04's vector. The mode,
    // map, current cursor, cached words/key and skipable byte are separate
    // object fields and are not written by this component setter.
    snapshot.records = std::move(restored);
    return GameSuspendEventTextRestoreStatus::restored;
}

} // namespace hills_and_rivers::script
