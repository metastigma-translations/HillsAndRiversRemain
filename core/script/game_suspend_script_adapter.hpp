#pragma once

// Narrow adapter for the only Script subrange currently exposed as a portable
// runtime field: the twenty native substitution words at Script +0x78..+0xC4.
// This does not claim to restore the complete 72-word Script object.

#include "../engine/game_engine_runtime.hpp"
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

// Import every subrange of the 72-word Script vector that already has an
// exact portable owner: queue prefix, EventFlag group0, substitution slots,
// Script timer flags/value, map-view position and all 16 pending queue slots.
// The 19-word +0x120..+0x168 block and word 53 remain opaque; EventFlag
// group1/group2 and nonserialized Script operation/wait fields are untouched.
[[nodiscard]] inline ScriptSubstitutionSuspendRestoreStatus
restoreKnownScriptSuspendFieldsFromGameSuspendPayload(
    ScriptEventRuntimeSnapshot& snapshot,
    engine::GameEngineState& gameState,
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
    const std::vector<std::int32_t> words(first, last);

    // Reuse the exact existing substitution-slot importer.
    const auto substitutionStatus =
        restoreScriptSubstitutionSlotsFromSuspendVector(snapshot, words);
    if (substitutionStatus != ScriptSubstitutionSuspendRestoreStatus::restored) {
        return substitutionStatus;
    }

    // Script +0x108/+0x10C/+0x11C/+0x118 and +0xC8..+0x104.
    snapshot.queue.activeEventIndex = words[0];
    snapshot.queue.commandCursor = words[1];
    snapshot.queue.skipTarget11C = words[2];
    snapshot.queue.deferredStartIndex = words[3];
    for (std::size_t slot = 0; slot < kNativeScriptEventQueueCapacity; ++slot) {
        snapshot.queue.pendingEventIndices[slot] = words[56u + slot];
    }

    // Script +0x14..+0x30 is the eight-word EventFlag group0 array. This
    // address/length is independently confirmed by the EventFlag native
    // getter/setter mapping (MAP_EVENT_NOTES.md, Event flag storage section).
    // Groups 1 (+0x34) and 2 (+0x38..+0x74) are outside this 72-word vector.
    for (std::size_t word = 0; word < snapshot.eventFlags.group0.size(); ++word) {
        snapshot.eventFlags.group0[word] =
            static_cast<std::uint32_t>(words[23u + word]);
    }

    // The 19 words at Script +0x120..+0x168 are the native Fade/Flash/Tone
    // state, restored as full signed int32 values by setSuspendSaveData().
    ScriptVisualEffectSnapshot visualEffects{};
    visualEffects.fadeDirection120 = words[4];
    visualEffects.fadeStyle124 = words[5];
    visualEffects.fadeRgb128 = {{words[6], words[7], words[8]}};
    visualEffects.fadeProgress134 = words[9];
    visualEffects.fadeDuration138 = words[10];
    visualEffects.flashCountdown13C = words[11];
    visualEffects.flashRgba140 = {{words[12], words[13], words[14], words[15]}};
    visualEffects.toneDirection150 = words[16];
    visualEffects.toneDuration154 = words[17];
    visualEffects.toneRgba158 = {{words[18], words[19], words[20], words[21]}};
    visualEffects.toneProgress168 = words[22];
    snapshot.visualEffects = visualEffects;

    // Script +0x0C is saved as a sign-extended byte and restored with STRB;
    // Script +0x10 is the native timer value owned as GameEngineState fields.
    gameState.scriptTimerFlagsA710 =
        static_cast<std::uint8_t>(static_cast<std::uint32_t>(words[51]) & 0xFFu);
    gameState.scriptTimerValueA714 = words[52];

    // The getter multiplies the native float by 100 and truncates toward zero;
    // the setter divides the signed int by 100.0f.
    snapshot.skipMapViewX754 = static_cast<float>(words[54]) / 100.0F;
    snapshot.skipMapViewY758 = static_cast<float>(words[55]) / 100.0F;

    return ScriptSubstitutionSuspendRestoreStatus::restored;
}

} // namespace hills_and_rivers::script
