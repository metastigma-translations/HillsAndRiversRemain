#include "../../core/script/script_event_text_command.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace hills_and_rivers;

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

class RecordingFlagPersistence final
    : public script::ScriptEventFlagPersistenceHost {
public:
    bool result{true};
    std::size_t calls{0};
    std::array<std::uint32_t, 16> lastWords{};

    [[nodiscard]] bool saveSkipGroup2Words(
        const std::array<std::uint32_t, 16>& words) override {
        ++calls;
        lastWords = words;
        return result;
    }
};

class RecordingTextSink final : public script::ScriptEventTextSink {
public:
    void addEventText(const script::ScriptEventTextArguments&) override {
        ++calls;
    }
    std::size_t calls{0};
};

class RecordingFallback final : public script::ScriptCommandExecutionHost {
public:
    [[nodiscard]] std::optional<std::int32_t> executeCommand(
        std::int32_t,
        std::int32_t,
        std::uint8_t,
        const std::vector<std::uint8_t>&,
        script::ScriptEventRuntimeSnapshot&) override {
        ++calls;
        return 0;
    }
    std::size_t calls{0};
};

std::vector<std::uint8_t> flagCommand(
    std::uint8_t group,
    std::uint16_t bitIndex,
    std::uint8_t operation) {
    return {
        4u,
        group,
        static_cast<std::uint8_t>((bitIndex >> 8u) & 0xFFu),
        static_cast<std::uint8_t>(bitIndex & 0xFFu),
        operation
    };
}

bool testOpcode4DecodesFiveNativeBytesAndSetsGroupZero() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    script::ScriptEventFlagCommandHost host;

    const auto result = host.executeCommand(
        0, 0, 4, flagCommand(0, 35, 1), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && host.lastError() == script::ScriptEventFlagCommandError::none
                      && host.lastGroup() == 0
                      && host.lastBitIndex() == 35
                      && host.lastOperation() == 1,
                  "opcode 4 decodes group, signed BE16 bit index and operation")
        && expect(host.lastFlagResult().validAddress
                      && host.lastFlagResult().recognizedOperation
                      && host.lastFlagResult().mutationApplied
                      && host.lastFlagResult().stateChanged
                      && snapshot.eventFlags.group0[1] == 0x8u,
                  "operation 1 sets group-0 bit 35 in Script-owned words")
        && expect(snapshot.queue.commandCursor == std::optional<std::int32_t>{0},
                  "flagScript returns synchronously and leaves common cursor +1 to ScriptFunc");
}

bool testSignedGroupBitAndOperationBytesArePreserved() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 3;
    script::ScriptEventFlagCommandHost host;

    const auto result = host.executeCommand(
        0, 3, 4, {4u, 0xFFu, 0xFFu, 0xFFu, 0xFFu}, snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && host.lastGroup() == -1
                      && host.lastBitIndex() == -1
                      && host.lastOperation() == -1,
                  "opcode 4 sign-extends the s8 group/op and signed big-endian bit index")
        && expect(!host.lastFlagResult().validAddress
                      && snapshot.eventFlags.group0 ==
                          events::EventFlagState{}.group0,
                  "negative group/bit address matches native invalid-address no-op");
}

bool testGroupOneUsesItsSingleWordAndDoesNotSaveSkip() {
    RecordingFlagPersistence persistence;
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    script::ScriptEventFlagCommandHost host(&persistence);

    const auto result = host.executeCommand(
        0, 0, 4, flagCommand(1, 31, 1), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && snapshot.eventFlags.group1[0] == 0x80000000u
                      && host.lastFlagResult().validAddress,
                  "group 1 accepts its final native bit 31")
        && expect(persistence.calls == 0
                      && !host.lastFlagResult().requiresSkipSave,
                  "group 1 mutations do not enter the group-2 SaveData::Skip tail");
}

bool testGroupTwoMutationPersistsAllSixteenUpdatedWords() {
    RecordingFlagPersistence persistence;
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    for (std::size_t i = 0; i < snapshot.eventFlags.group2.size(); ++i) {
        snapshot.eventFlags.group2[i] =
            static_cast<std::uint32_t>(0x1000u + i);
    }
    const auto original = snapshot.eventFlags.group2;
    script::ScriptEventFlagCommandHost host(&persistence);

    const auto result = host.executeCommand(
        0, 0, 4, flagCommand(2, 511, 1), snapshot);
    auto expected = original;
    expected[15] |= 0x80000000u;

    return expect(result == std::optional<std::int32_t>{0}
                      && snapshot.eventFlags.group2 == expected
                      && host.lastFlagResult().requiresSkipSave,
                  "group-2 operation 1 mutates the selected Script word and requires persistence")
        && expect(persistence.calls == 1
                      && persistence.lastWords == expected,
                  "SaveData::Skip callback receives all sixteen post-mutation group-2 words")
        && expect(snapshot.eventFlags.group0 ==
                      events::EventFlagState{}.group0
                      && snapshot.eventFlags.group1 ==
                      events::EventFlagState{}.group1,
                  "group-2 command does not mutate independent groups 0 or 1");
}

bool testGroupTwoCheckDoesNotSaveAndReturnsSynchronously() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    snapshot.eventFlags.group2[0] = 0x20u;
    script::ScriptEventFlagCommandHost host;

    const auto result = host.executeCommand(
        0, 0, 4, flagCommand(2, 5, 3), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && host.lastFlagResult().validAddress
                      && host.lastFlagResult().nativeReturnValue == 1
                      && !host.lastFlagResult().requiresSkipSave,
                  "group-2 operation 3 reads the set bit without a persistence service")
        && expect(snapshot.eventFlags.group2[0] == 0x20u,
                  "flagScript ignores EventFlag's check return and does not mutate the bit");
}

bool testUnsupportedGroupTwoOperationStillRunsNativeSaveTail() {
    RecordingFlagPersistence persistence;
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    snapshot.eventFlags.group2[2] = 0x12345678u;
    const auto before = snapshot.eventFlags.group2;
    script::ScriptEventFlagCommandHost host(&persistence);

    const auto result = host.executeCommand(
        0, 0, 4, flagCommand(2, 70, 0xFFu), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && host.lastOperation() == -1
                      && host.lastFlagResult().validAddress
                      && !host.lastFlagResult().recognizedOperation
                      && !host.lastFlagResult().mutationApplied
                      && host.lastFlagResult().requiresSkipSave,
                  "unsupported signed operation leaves the bit alone but reaches group-2 common save tail")
        && expect(persistence.calls == 1
                      && persistence.lastWords == before
                      && snapshot.eventFlags.group2 == before,
                  "unsupported group-2 operation persists all unchanged words");
}

bool testMissingOrFailedGroupTwoPersistenceIsFailureAtomic() {
    script::ScriptEventRuntimeSnapshot noHostSnapshot{};
    noHostSnapshot.queue.commandCursor = 0;
    noHostSnapshot.eventFlags.group2[3] = 0x10u;
    const auto noHostOriginal = noHostSnapshot;
    script::ScriptEventFlagCommandHost noHost;
    const auto missing = noHost.executeCommand(
        0, 0, 4, flagCommand(2, 99, 1), noHostSnapshot);

    RecordingFlagPersistence failedPersistence;
    failedPersistence.result = false;
    script::ScriptEventRuntimeSnapshot failedSnapshot{};
    failedSnapshot.queue.commandCursor = 0;
    failedSnapshot.eventFlags.group2[3] = 0x10u;
    const auto failedOriginal = failedSnapshot;
    script::ScriptEventFlagCommandHost failedHost(&failedPersistence);
    const auto failed = failedHost.executeCommand(
        0, 0, 4, flagCommand(2, 99, 1), failedSnapshot);

    return expect(!missing.has_value()
                      && noHost.lastError() ==
                          script::ScriptEventFlagCommandError::group_two_persistence_host_missing
                      && noHostSnapshot.eventFlags.group2 ==
                          noHostOriginal.eventFlags.group2,
                  "group-2 mutation is rejected without a persistence host and does not commit Script words")
        && expect(!failed.has_value()
                      && failedHost.lastError() ==
                          script::ScriptEventFlagCommandError::group_two_persistence_failed
                      && failedSnapshot.eventFlags.group2 ==
                          failedOriginal.eventFlags.group2
                      && failedPersistence.calls == 1,
                  "failed SaveData::Skip persistence returns an error and keeps Script state unchanged");
}

bool testInvalidNativeAddressesDoNotSaveOrMutate() {
    RecordingFlagPersistence persistence;
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    snapshot.eventFlags.group2[15] = 0xA5A5u;
    const auto before = snapshot.eventFlags.group2;
    script::ScriptEventFlagCommandHost host(&persistence);

    const auto result = host.executeCommand(
        0, 0, 4, flagCommand(2, 512, 1), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && !host.lastFlagResult().validAddress
                      && persistence.calls == 0
                      && snapshot.eventFlags.group2 == before,
                  "out-of-range group-2 bit is native invalid-address no-op and skips persistence");
}

bool testRouterDispatchesOpcodeFourBeforeGenericFallback() {
    RecordingFlagPersistence persistence;
    script::ScriptEventFlagCommandHost flagHost(&persistence);
    RecordingTextSink sink;
    RecordingFallback fallback;
    std::array<std::optional<std::int32_t>, 4> generalIds{};
    script::ScriptEventTextCommandRouter router(
        generalIds, sink, fallback,
        nullptr, nullptr, nullptr, &flagHost);

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    const auto result = router.executeCommand(
        0, 0, 4, flagCommand(0, 8, 1), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && snapshot.eventFlags.group0[0] == 0x100u,
                  "router sends opcode 4 to the portable EventFlag command host")
        && expect(fallback.calls == 0 && sink.calls == 0,
                  "opcode 4 does not fall through to the generic command host or EventText sink");
}

bool testFlagCommandRejectsMalformedWireOrCursorBeforeMutation() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 1;
    script::ScriptEventFlagCommandHost host;

    const auto shortCommand = host.executeCommand(
        0, 1, 4, {4u, 0u, 0u, 1u}, snapshot);
    if (!expect(!shortCommand.has_value()
                    && host.lastError() ==
                        script::ScriptEventFlagCommandError::command_too_short,
                "four-byte opcode-4 strings are rejected")) {
        return false;
    }
    const auto wrongOpcode = host.executeCommand(
        0, 1, 3, flagCommand(0, 1, 1), snapshot);
    if (!expect(!wrongOpcode.has_value()
                    && host.lastError() ==
                        script::ScriptEventFlagCommandError::wrong_opcode,
                "host does not capture another opcode's command string")) {
        return false;
    }

    snapshot.queue.commandCursor.reset();
    const auto noCursor = host.executeCommand(
        0, 1, 4, flagCommand(0, 1, 1), snapshot);
    if (!expect(!noCursor.has_value()
                    && host.lastError() ==
                        script::ScriptEventFlagCommandError::script_command_cursor_unavailable,
                "missing Script +0x10C prevents mutation")) {
        return false;
    }

    snapshot.queue.commandCursor = 0;
    const auto mismatch = host.executeCommand(
        0, 1, 4, flagCommand(0, 1, 1), snapshot);
    if (!expect(!mismatch.has_value()
                    && host.lastError() ==
                        script::ScriptEventFlagCommandError::script_command_cursor_mismatch,
                "command index mismatch prevents mutation")) {
        return false;
    }

    snapshot.queue.commandCursor = std::numeric_limits<std::int32_t>::max();
    const auto overflow = host.executeCommand(
        0, std::numeric_limits<std::int32_t>::max(), 4,
        flagCommand(0, 1, 1), snapshot);
    return expect(!overflow.has_value()
                      && host.lastError() ==
                          script::ScriptEventFlagCommandError::script_command_cursor_overflow
                      && snapshot.eventFlags.group0[0] == 0,
                  "cursor overflow is rejected before changing EventFlag state");
}

bool testEventFlagGroupsRoundTripWithTheScriptSnapshot() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.eventFlags.group0[7] = 0x80000001u;
    snapshot.eventFlags.group1[0] = 0x80000000u;
    snapshot.eventFlags.group2[15] = 0xFEDCBA98u;

    const auto copied = snapshot;
    script::ScriptEventRuntimeSnapshot restored{};
    restored = copied;

    return expect(restored.eventFlags.group0 == snapshot.eventFlags.group0
                      && restored.eventFlags.group1 == snapshot.eventFlags.group1
                      && restored.eventFlags.group2 == snapshot.eventFlags.group2,
                  "all 8+1+16 EventFlag words survive Script snapshot copy/restore");
}

} // namespace

int main() {
    const bool passed =
        testOpcode4DecodesFiveNativeBytesAndSetsGroupZero()
        && testSignedGroupBitAndOperationBytesArePreserved()
        && testGroupOneUsesItsSingleWordAndDoesNotSaveSkip()
        && testGroupTwoMutationPersistsAllSixteenUpdatedWords()
        && testGroupTwoCheckDoesNotSaveAndReturnsSynchronously()
        && testUnsupportedGroupTwoOperationStillRunsNativeSaveTail()
        && testMissingOrFailedGroupTwoPersistenceIsFailureAtomic()
        && testInvalidNativeAddressesDoNotSaveOrMutate()
        && testRouterDispatchesOpcodeFourBeforeGenericFallback()
        && testFlagCommandRejectsMalformedWireOrCursorBeforeMutation()
        && testEventFlagGroupsRoundTripWithTheScriptSnapshot();
    if (!passed) return 1;
    std::cout << "[PASS] 11 Script EventFlag command tests\n";
}
