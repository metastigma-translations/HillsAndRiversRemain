#pragma once

// Narrow adapter for the only Script subrange currently exposed as a portable
// runtime field: the twenty native substitution words at Script +0x78..+0xC4.
// This does not claim to restore the complete 72-word Script object.

#include "../game/game_suspend_payload.hpp"
#include "script_event_runtime.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace hills_and_rivers::script {

[[nodiscard]] inline ScriptSubstitutionSuspendRestoreStatus
restoreScriptSubstitutionSlotsFromGameSuspendPayload(
    ScriptEventRuntimeSnapshot& snapshot,
    const game::GameSuspendPayload& payload)
{
    const game::GameSuspendWordRange scriptRange = payload.scriptRange();
    const auto& outerWords = payload.words();
    if (scriptRange.count != kNativeScriptSuspendWordCount ||
        scriptRange.endOffset() > outerWords.size()) {
        return ScriptSubstitutionSuspendRestoreStatus::invalid_suspend_vector_size;
    }

    const auto first = outerWords.begin()
        + static_cast<std::ptrdiff_t>(scriptRange.offset);
    const auto last = first
        + static_cast<std::ptrdiff_t>(scriptRange.count);
    const std::vector<std::int32_t> scriptWords(first, last);

    // Reuse the existing exact 72-word importer. It changes only the twenty
    // validated substitution slots and leaves queue, EventFlag, descriptors,
    // map-event directory bytes and skip-position projections untouched.
    return restoreScriptSubstitutionSlotsFromSuspendVector(
        snapshot, scriptWords);
}

} // namespace hills_and_rivers::script
