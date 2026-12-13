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
        && testAdapterOnlyImportsTheConfirmedSubstitutionRange();
    if (success) {
        std::cout << "[PASS] 2 Script suspend payload adapter test groups\n";
        return 0;
    }
    return 1;
}
