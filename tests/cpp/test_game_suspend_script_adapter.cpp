#include "../../core/script/game_suspend_script_adapter.hpp"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

using namespace hills_and_rivers;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

game::GameSuspendPayload makeProcess18Payload() {
    std::vector<std::int32_t> words(game::kGameSuspendFixedWordCount, 0);
    words[3] = game::kGameSuspendResultProcess;
    for (std::size_t local = 0;
         local < game::kGameSuspendScriptWordCount;
         ++local) {
        words[game::kGameSuspendScriptOffset + local] =
            static_cast<std::int32_t>(0x53000000u
                + static_cast<std::uint32_t>(local * 0x101u));
    }
    words.insert(words.end(), {0x111, 0x222, 0x333, 0x444});

    const auto decoded = game::GameSuspendPayload::decode(
        words.data(), words.size());
    if (!decoded.has_value()) return {};
    return *decoded;
}


game::GameSuspendPayload makeKnownScriptFieldsPayload() {
    std::vector<std::int32_t> words(game::kGameSuspendFixedWordCount, 0);
    words[3] = game::kGameSuspendResultProcess;
    for (std::size_t local = 0;
         local < game::kGameSuspendScriptWordCount;
         ++local) {
        words[game::kGameSuspendScriptOffset + local] =
            static_cast<std::int32_t>(0x44000000u
                + static_cast<std::uint32_t>(local * 0x101u));
    }
    const std::size_t script = game::kGameSuspendScriptOffset;
    words[script + 0] = 9;
    words[script + 1] = 4;
    words[script + 2] = 12;
    words[script + 3] = 3;
    words[script + 4] = 1;    // Fade direction
    words[script + 5] = 2;    // Fade style
    words[script + 6] = 11;
    words[script + 7] = 22;
    words[script + 8] = 33;
    words[script + 9] = 4;    // Fade progress
    words[script + 10] = 10; // Fade duration in update calls
    words[script + 11] = 7;  // Flash countdown
    words[script + 12] = 128;
    words[script + 13] = 64;
    words[script + 14] = 32;
    words[script + 15] = 255;
    words[script + 16] = 1;  // Tone direction
    words[script + 17] = 6;  // Tone duration in update calls
    words[script + 18] = 90;
    words[script + 19] = 80;
    words[script + 20] = 70;
    words[script + 21] = 200;
    words[script + 22] = 3;  // Tone progress
    for (std::size_t i = 0; i < 8; ++i) {
        words[script + 23 + i] =
            static_cast<std::int32_t>(0x81000000u + static_cast<std::uint32_t>(i));
    }
    words[script + 51] = -128; // low byte 0x80 survives LDRSB/STRB round trip
    words[script + 52] = -4321;
    words[script + 54] = 1250;
    words[script + 55] = -325;
    for (std::size_t i = 0; i < 16; ++i) {
        words[script + 56 + i] = static_cast<std::int32_t>(50 + i);
    }
    words.insert(words.end(), {0x111, 0x222, 0x333, 0x444});
    const auto decoded = game::GameSuspendPayload::decode(
        words.data(), words.size());
    if (!decoded.has_value()) return {};
    return *decoded;
}

bool testKnownScriptSuspendFieldsRestoreIntoExistingOwners() {
    const auto payload = makeKnownScriptFieldsPayload();
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.operationState = 28;
    snapshot.queue.waitRemainder114 = 19;
    snapshot.queue.scriptFuncContinuationGateB48 = true;
    snapshot.eventFlags.group0.fill(0xABCDEF01u);
    snapshot.eventFlags.group1[0] = 0x12345678u;
    snapshot.eventFlags.group2[15] = 0x87654321u;
    engine::GameEngineState gameState{};
    gameState.scriptTimerFlagsA710 = 0xAAu;
    gameState.scriptTimerValueA714 = 999;

    const auto status =
        script::restoreKnownScriptSuspendFieldsFromGameSuspendPayload(
            snapshot, gameState, payload);
    if (!expect(status == script::ScriptSubstitutionSuspendRestoreStatus::restored,
                "known 72-word Script subranges restore from the embedded payload")) {
        return false;
    }

    for (std::size_t slot = 0; slot < script::kNativeScriptEventQueueCapacity; ++slot) {
        if (!expect(snapshot.queue.pendingEventIndices[slot] ==
                        static_cast<std::int32_t>(50 + slot),
                    "all sixteen queue slots map local words 56..71 exactly")) {
            return false;
        }
    }
    bool group0Restored = true;
    for (std::size_t word = 0; word < snapshot.eventFlags.group0.size(); ++word) {
        const std::int32_t raw = static_cast<std::int32_t>(
            0x44000000u + static_cast<std::uint32_t>((23u + word) * 0x101u));
        group0Restored = group0Restored &&
            snapshot.eventFlags.group0[word] == static_cast<std::uint32_t>(raw);
    }

    return expect(group0Restored
                    && snapshot.queue.activeEventIndex == 9
                    && snapshot.queue.commandCursor == std::optional<std::int32_t>{4}
                    && snapshot.queue.skipTarget11C == 12
                    && snapshot.queue.deferredStartIndex == 3
                    && snapshot.queue.operationState == 28
                    && snapshot.queue.waitRemainder114 == std::optional<std::int32_t>{19}
                    && snapshot.queue.scriptFuncContinuationGateB48
                    && snapshot.eventFlags.group1[0] == 0x12345678u
                    && snapshot.eventFlags.group2[15] == 0x87654321u
                    && gameState.scriptTimerFlagsA710 == std::optional<std::uint8_t>{0x80u}
                    && gameState.scriptTimerValueA714 == std::optional<std::int32_t>{-4321}
                    && snapshot.skipMapViewX754 == std::optional<float>{12.5F}
                    && snapshot.skipMapViewY758 == std::optional<float>{-3.25F}
                    && snapshot.visualEffects.has_value()
                    && snapshot.visualEffects->fadeDirection120 == 1
                    && snapshot.visualEffects->fadeStyle124 == 2
                    && snapshot.visualEffects->fadeRgb128 ==
                        std::array<std::int32_t, 3>{{11, 22, 33}}
                    && snapshot.visualEffects->fadeProgress134 == 4
                    && snapshot.visualEffects->fadeDuration138 == 10
                    && snapshot.visualEffects->flashCountdown13C == 7
                    && snapshot.visualEffects->flashRgba140 ==
                        std::array<std::int32_t, 4>{{128, 64, 32, 255}}
                    && snapshot.visualEffects->toneDirection150 == 1
                    && snapshot.visualEffects->toneDuration154 == 6
                    && snapshot.visualEffects->toneRgba158 ==
                        std::array<std::int32_t, 4>{{90, 80, 70, 200}}
                    && snapshot.visualEffects->toneProgress168 == 3
                    && snapshot.scriptSubstitutionSlots[0] ==
                        std::optional<std::int32_t>{static_cast<std::int32_t>(0x44000000u
                            + 31u * 0x101u)},
                  "queue prefix, eight EventFlag group0 words, Script timer and map-view floats restore while group1/group2 and absent fields remain untouched");
}

bool testScriptSubstitutionSlotsRestoreFromOuterGamePayload() {
    const auto payload = makeProcess18Payload();
    script::ScriptEventRuntimeSnapshot snapshot{};

    snapshot.queue.activeEventIndex = 7;
    snapshot.queue.pendingEventIndices[0] = 12;
    snapshot.queue.commandCursor = 5;
    snapshot.queue.deferredStartIndex = 19;
    snapshot.queue.waitRemainder114 = 23;
    snapshot.eventFlags.group0[2] = 0xA5A50001u;
    snapshot.eventFlags.group2[15] = 0x5A5A0002u;
    snapshot.skipMapViewX754 = 12.5F;
    snapshot.skipMapViewY758 = -3.25F;

    const auto status =
        script::restoreScriptSubstitutionSlotsFromGameSuspendPayload(
            snapshot, payload);

    if (!expect(status == script::ScriptSubstitutionSuspendRestoreStatus::restored,
                "the 72-word embedded Script component is accepted")) {
        return false;
    }

    for (std::size_t slot = 0;
         slot < script::kNativeScriptSubstitutionSlotCount;
         ++slot) {
        const std::int32_t expected = static_cast<std::int32_t>(
            0x53000000u
            + static_cast<std::uint32_t>(
                (script::kNativeScriptSubstitutionSuspendFirstWord + slot)
                * 0x101u));
        if (!expect(snapshot.scriptSubstitutionSlots[slot] ==
                        std::optional<std::int32_t>{expected},
                    "each substitution slot maps local Script words 31..50 exactly")) {
            return false;
        }
    }

    return expect(snapshot.queue.activeEventIndex == 7
                    && snapshot.queue.pendingEventIndices[0] == 12
                    && snapshot.queue.commandCursor ==
                        std::optional<std::int32_t>{5}
                    && snapshot.queue.deferredStartIndex == 19
                    && snapshot.queue.waitRemainder114 ==
                        std::optional<std::int32_t>{23}
                    && snapshot.eventFlags.group0[2] == 0xA5A50001u
                    && snapshot.eventFlags.group2[15] == 0x5A5A0002u
                    && snapshot.skipMapViewX754 ==
                        std::optional<float>{12.5F}
                    && snapshot.skipMapViewY758 ==
                        std::optional<float>{-3.25F},
                  "the narrow importer does not overwrite Script queue, EventFlag or view-position projections");
}

bool testAdapterOnlyImportsTheConfirmedSubstitutionRange() {
    const auto payload = makeProcess18Payload();
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.scriptSubstitutionSlots[0] = -999;
    snapshot.scriptSubstitutionSlots[19] = 999;
    snapshot.queue.operationState = 28;
    snapshot.queue.skipTarget11C = 44;

    const auto status =
        script::restoreScriptSubstitutionSlotsFromGameSuspendPayload(
            snapshot, payload);

    return expect(status == script::ScriptSubstitutionSuspendRestoreStatus::restored
                    && snapshot.scriptSubstitutionSlots[0] ==
                        std::optional<std::int32_t>{static_cast<std::int32_t>(0x53000000u
                            + 31u * 0x101u)}
                    && snapshot.scriptSubstitutionSlots[19] ==
                        std::optional<std::int32_t>{static_cast<std::int32_t>(0x53000000u
                            + 50u * 0x101u)}
                    && snapshot.queue.operationState == 28
                    && snapshot.queue.skipTarget11C == 44,
                  "the adapter restores only the known +0x78..+0xC4 substitution array");
}

} // namespace

int main() {
    const bool success =
        testScriptSubstitutionSlotsRestoreFromOuterGamePayload()
        && testAdapterOnlyImportsTheConfirmedSubstitutionRange()
        && testKnownScriptSuspendFieldsRestoreIntoExistingOwners();
    if (success) {
        std::cout << "[PASS] 3 Script suspend payload adapter test groups\n";
        return 0;
    }
    return 1;
}
