#include "../../core/script/script_event_text_command.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <optional>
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

class RecordingSink final : public script::ScriptEventTextSink {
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

bool testOpcodeTwentyFiveReadsUnsignedBytesAndAppliesScenarioTwentyNine() {
    game::OverrideMapRuntime runtime;
    script::ScriptMapFillCommandHost host(runtime, 29);
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 6;
    const auto result = host.executeCommand(
        0, 6, 25u, {25u, 0xFFu, 0xFDu, 0xFCu}, snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && host.lastError() == script::ScriptMapFillCommandError::none,
                  "opcode 25 returns zero and decodes a four-byte native command")
        && expect(host.lastResult().has_value()
                      && host.lastResult()->status ==
                          game::OverrideMapRuntimeStatus::unsupported_key
                      && host.lastResult()->key ==
                          std::array<std::int32_t, 2>{{0xFD, 0xFC}},
                  "map-fill arguments are read as unsigned bytes at +2 and +3")
        && expect(snapshot.queue.commandCursor == std::optional<std::int32_t>{6},
                  "mapFillScript leaves the common cursor +1 to ScriptFunc");
}

bool testRouterRoutesOpcodeTwentyFiveBeforeGenericFallback() {
    game::OverrideMapRuntime runtime;
    script::ScriptMapFillCommandHost mapFillHost(runtime, 29);
    RecordingSink sink;
    RecordingFallback fallback;
    std::array<std::optional<std::int32_t>, 4> generalIds{};
    script::ScriptEventTextCommandRouter router(
        generalIds, sink, fallback,
        nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, nullptr, &mapFillHost);
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    const auto result = router.executeCommand(
        0, 0, 25u, {25u, 0u, 3u, 1u}, snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && runtime.chips().size() == 1
                      && runtime.chips()[0].key ==
                          std::array<std::int32_t, 2>{{3, 1}},
                  "ScriptEventTextCommandRouter dispatches opcode 25 to the map-fill owner")
        && expect(fallback.calls == 0 && sink.calls == 0,
                  "opcode 25 does not fall through to the generic command or text sink");
}

bool testMapFillRejectsWrongOpcodeShortCommandAndMissingScenario() {
    game::OverrideMapRuntime runtime;
    script::ScriptMapFillCommandHost host(runtime, std::nullopt);
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    const auto wrong = host.executeCommand(
        0, 0, 27u, {27u, 0u, 3u, 1u}, snapshot);
    if (!expect(!wrong.has_value()
                    && host.lastError() ==
                        script::ScriptMapFillCommandError::wrong_opcode,
                "map-fill host rejects a different Script opcode")) {
        return false;
    }
    const auto shortCommand = host.executeCommand(
        0, 0, 25u, {25u, 0u, 3u}, snapshot);
    if (!expect(!shortCommand.has_value()
                    && host.lastError() ==
                        script::ScriptMapFillCommandError::command_too_short,
                "map-fill host requires the two native argument bytes")) {
        return false;
    }
    const auto missingScenario = host.executeCommand(
        0, 0, 25u, {25u, 0u, 3u, 1u}, snapshot);
    return expect(!missingScenario.has_value()
                      && host.lastError() ==
                          script::ScriptMapFillCommandError::scenario_unavailable
                      && runtime.chips().empty(),
                  "map-fill does not guess the native scenario selector when unavailable");
}

bool testMapFillRejectsUnavailableOrMismatchedCursorBeforeMutation() {
    game::OverrideMapRuntime runtime;
    script::ScriptMapFillCommandHost host(runtime, 29);
    script::ScriptEventRuntimeSnapshot snapshot{};
    const auto missing = host.executeCommand(
        0, 0, 25u, {25u, 0u, 3u, 1u}, snapshot);
    if (!expect(!missing.has_value()
                    && host.lastError() ==
                        script::ScriptMapFillCommandError::script_command_cursor_unavailable,
                "missing Script command cursor prevents map mutation")) {
        return false;
    }
    snapshot.queue.commandCursor = 1;
    const auto mismatch = host.executeCommand(
        0, 0, 25u, {25u, 0u, 3u, 1u}, snapshot);
    return expect(!mismatch.has_value()
                      && host.lastError() ==
                          script::ScriptMapFillCommandError::script_command_cursor_mismatch
                      && runtime.chips().empty(),
                  "command cursor mismatch prevents map mutation");
}

} // namespace

int main() {
    const bool passed =
        testOpcodeTwentyFiveReadsUnsignedBytesAndAppliesScenarioTwentyNine()
        && testRouterRoutesOpcodeTwentyFiveBeforeGenericFallback()
        && testMapFillRejectsWrongOpcodeShortCommandAndMissingScenario()
        && testMapFillRejectsUnavailableOrMismatchedCursorBeforeMutation();
    if (!passed) return 1;
    std::cout << "[PASS] 4 Script opcode-25 mapFill command test groups\n";
}
