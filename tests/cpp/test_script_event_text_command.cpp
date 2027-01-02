#include "../../core/script/script_event_text_command.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string>
#include <utility>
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

class RecordingEventTextSink final : public script::ScriptEventTextSink {
public:
    void setSkipable(bool value) override { skipable = value; }
    void addEventText(const script::ScriptEventTextArguments& arguments) override {
        requests.push_back(arguments);
    }
    bool skipable{false};
    std::vector<script::ScriptEventTextArguments> requests{};
};

script::ScriptEventNestedCommandRaw command(
    std::uint8_t opcode, const std::vector<std::uint8_t>& payload) {
    script::ScriptEventNestedCommandRaw result{};
    result.markerByte = opcode;
    result.signedPayloadLength = static_cast<std::int8_t>(payload.size());
    result.payloadBytes = payload;
    result.rawWireBytes.push_back(opcode);
    result.rawWireBytes.push_back(static_cast<std::uint8_t>(payload.size()));
    result.rawWireBytes.insert(result.rawWireBytes.end(), payload.begin(), payload.end());
    return result;
}

script::ScriptEventRuntimeSnapshot activeSnapshot(
    script::ScriptEventNestedCommandRaw commandRecord) {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;
    snapshot.nestedCommandsByEvent.push_back({std::move(commandRecord)});
    return snapshot;
}

std::array<std::optional<std::int32_t>, 4> unknownGenerals() {
    return {{std::nullopt, std::nullopt, std::nullopt, std::nullopt}};
}

bool testOpcodeZeroBuildsExactNativeEventDataArguments() {
    const std::vector<std::uint8_t> bytes{
        0x00, 0xFE, 0x99, 0x22, 0x33, 0x44, 0x80
    };
    const auto built = script::buildMessageScriptArguments(bytes);
    return expect(static_cast<bool>(built), "valid opcode-0 native string builds")
        && expect(built.arguments.fields ==
                      std::array<std::int32_t, 4>{{0x22, 0xFE, -128, 0x33}},
                  "messageScript forwards cmd[3], cmd[1], signed cmd[6], cmd[4] in native order");
}

bool testOpcodeZeroRejectsShortOrWrongCommand() {
    const auto shortCommand =
        script::buildMessageScriptArguments({0x00, 1, 2, 3, 4, 5});
    const auto wrongCommand =
        script::buildMessageScriptArguments({0x01, 1, 2, 3, 4, 5, 6});
    return expect(shortCommand.error ==
                      script::ScriptEventTextBuildError::command_too_short,
                  "opcode 0 requires the signed field at resulting string offset +6")
        && expect(wrongCommand.error ==
                      script::ScriptEventTextBuildError::wrong_opcode,
                  "the opcode-0 builder does not silently parse another command type");
}

bool testOpcodeOneUsesSelectedStateGeneralAndAllTwelveOffsets() {
    std::vector<std::uint8_t> bytes(13, 0);
    bytes[0] = 1;
    bytes[1] = 31;
    bytes[3] = 0x42;
    bytes[4] = 2;
    bytes[11] = 0x70;
    auto generals = unknownGenerals();
    generals[2] = 5;

    const auto built = script::buildGeneralMessageScriptArguments(bytes, generals);
    return expect(static_cast<bool>(built), "valid opcode-1 command and known state general build")
        && expect(built.selectedState == 2 && built.generalId == 5
                      && built.dynamicCommandByteIndex == 11,
                  "the command's +4 state selects STATE_DATA +0x14 and dynamic index 6+generalId")
        && expect(built.arguments.fields ==
                      std::array<std::int32_t, 4>{{0x42, 36, 6, 0x70 + 29}},
                  "generalMessageScript applies generalId and native generalOffset[5]=29")
        && expect(script::kNativeGeneralMessageOffsets ==
                      std::array<std::int32_t, 12>{{0,5,10,15,24,29,34,20,21,22,23,22}},
                  "the complete 12-word ARMv6/ARMv7 generalOffset table is preserved");
}

bool testOpcodeOneRejectsUnknownNegativeAndOutOfRangeGeneralInputs() {
    std::vector<std::uint8_t> bytes(13, 0);
    bytes[0] = 1;
    bytes[4] = 1;
    auto generals = unknownGenerals();
    const auto unknown = script::buildGeneralMessageScriptArguments(bytes, generals);

    generals[1] = -1;
    const auto negative = script::buildGeneralMessageScriptArguments(bytes, generals);

    generals[1] = 12;
    const auto outOfRange = script::buildGeneralMessageScriptArguments(bytes, generals);

    bytes[4] = 4;
    const auto invalidState = script::buildGeneralMessageScriptArguments(bytes, generals);
    return expect(unknown.error ==
                      script::ScriptEventTextBuildError::selected_state_general_unknown,
                  "missing STATE_DATA general ID is not defaulted")
        && expect(negative.error ==
                      script::ScriptEventTextBuildError::negative_general_id,
                  "negative native general ID is not used as a table index")
        && expect(outOfRange.error ==
                      script::ScriptEventTextBuildError::general_offset_index_out_of_range,
                  "general IDs beyond the 12-word native table are rejected")
        && expect(invalidState.error ==
                      script::ScriptEventTextBuildError::selected_state_out_of_range,
                  "the selected STATE_DATA index is checked against four states");
}

bool testOpcodeOnePreservesNativeDynamicOutOfStringReadAsError() {
    std::vector<std::uint8_t> bytes(13, 0);
    bytes[0] = 1;
    bytes[4] = 0;
    auto generals = unknownGenerals();
    generals[0] = 10;
    const auto built = script::buildGeneralMessageScriptArguments(bytes, generals);
    return expect(built.error ==
                      script::ScriptEventTextBuildError::native_dynamic_command_read_out_of_bounds
                      && built.dynamicCommandByteIndex == 16,
                  "generalId 10 computes cmd[16] and the portable builder reports the real 13-byte boundary");
}

bool testTextCommandHostUsesNativeOpcodeReturnAndCursorContracts() {
    RecordingEventTextSink sink;
    auto generals = unknownGenerals();
    generals[1] = 6;
    script::ScriptEventTextCommandHost host(generals, sink);

    auto opcode0 = activeSnapshot(command(0, {12, 0, 7, 0, 0, 0xFF}));
    const auto yielded0 = script::runScriptFuncStep(opcode0, &host);
    if (!expect(yielded0.status ==
                    script::ScriptFuncStepStatus::command_handler_yielded
                    && opcode0.queue.commandCursor == 1
                    && opcode0.queue.operationState == 0,
                "opcode 0 messageScript sets +0x110=0, advances +0x10C itself and yields")) {
        return false;
    }

    auto opcode1 = activeSnapshot(command(1, {21, 0, 4, 1, 0, 0, 0, 0, 0, 0, 0, 21}));
    const auto yielded1 = script::runScriptFuncStep(opcode1, &host);
    return expect(yielded1.status == script::ScriptFuncStepStatus::command_handler_yielded
                      && opcode1.queue.commandCursor == 1
                      && opcode1.queue.operationState == 0,
                  "opcode 1 generalMessageScript has the same native yield/cursor contract")
        && expect(sink.requests.size() == 2
                      && sink.requests[0].fields ==
                          std::array<std::int32_t, 4>{{7, 12, -1, 0}}
                      && sink.requests[1].fields ==
                          std::array<std::int32_t, 4>{{4, 27, 7, 21 + 34}},
                  "both native command types submit the exact four EventData words to the injected sink");
}

bool testTextCommandHostExposesBuildErrorsWithoutQueueOrSinkMutation() {
    RecordingEventTextSink sink;
    auto generals = unknownGenerals();
    generals[0] = 10;
    script::ScriptEventTextCommandHost host(generals, sink);
    auto snapshot = activeSnapshot(command(1, {1, 2, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0}));
    const auto result = script::runScriptFuncStep(snapshot, &host);
    return expect(result.status ==
                      script::ScriptFuncStepStatus::command_handler_unavailable,
                  "unsupported native data fails the injected command handler explicitly")
        && expect(host.lastBuildError() ==
                      script::ScriptEventTextBuildError::native_dynamic_command_read_out_of_bounds,
                  "the host exposes the precise native dynamic-byte bounds discrepancy")
        && expect(sink.requests.empty()
                      && snapshot.queue.commandCursor == 0
                      && snapshot.queue.operationState == -1,
                  "a rejected EventText build does not queue text or mutate Script state");
}

bool testTextCommandHostPassesNativeSkipableFlag() {
    RecordingEventTextSink sink;
    auto generals = unknownGenerals();
    script::ScriptEventTextCommandHost host(generals, sink);
    auto snapshot = activeSnapshot(command(0, {12, 0, 7, 0, 0, 0}));
    snapshot.queue.skipTarget11C = 17;
    const auto result = script::runScriptFuncStep(snapshot, &host);
    return expect(result.status ==
                      script::ScriptFuncStepStatus::command_handler_yielded
                      && snapshot.queue.commandCursor == 1
                      && snapshot.queue.operationState == 0
                      && sink.skipable,
                  "messageScript yields with +0x110=0 after importing Script::isSkipable into Game::addEventText")
        && expect(sink.requests.size() == 1
                      && sink.requests[0].fields ==
                          std::array<std::int32_t, 4>{{7, 12, 0, 0}},
                  "skipability import does not alter the EventData argument words");
}


bool testOpcode35BuildsNativeSignedSkipTargets() {
    const auto positive = script::buildScriptSkipTarget({35, 1, 0x12, 0x34});
    const auto negative = script::buildScriptSkipTarget({35, 0xFF, 0xFF, 0xFE});
    const auto disabled = script::buildScriptSkipTarget({35, 0, 0x12, 0x34});
    return expect(static_cast<bool>(positive) && positive.target == 0x1234,
                  "opcode 35 stores the signed BE16 target unchanged")
        && expect(static_cast<bool>(negative) && negative.target == -2,
                  "opcode 35 preserves non-sentinel negative signed BE16 targets")
        && expect(static_cast<bool>(disabled) && disabled.target == -1,
                  "signed byte +1 equal to zero disables the skip target");
}

bool testOpcode35RejectsShortOrWrongNativeStrings() {
    const auto shortCommand = script::buildScriptSkipTarget({35, 1, 0x12});
    const auto wrongCommand = script::buildScriptSkipTarget({34, 1, 0x12, 0x34});
    return expect(shortCommand.error ==
                      script::ScriptSkipTargetBuildError::command_too_short,
                  "opcode 35 requires the two BE16 target bytes at +2..+3")
        && expect(wrongCommand.error ==
                      script::ScriptSkipTargetBuildError::wrong_opcode,
                  "skip-target builder rejects markers other than 35");
}

bool testOpcode35HandlerWritesSkipTargetAndUsesCommonCursorPostamble() {
    script::ScriptSkipTargetCommandHost skipHost{};
    auto snapshot = activeSnapshot(command(35, {1, 0x01, 0x23}));
    snapshot.queue.skipTarget11C = 77;
    const auto result = script::runScriptFuncStep(snapshot, &skipHost);
    return expect(result.status ==
                      script::ScriptFuncStepStatus::synchronous_command_completed
                      && snapshot.queue.commandCursor == 1,
                  "opcode 35 returns zero and receives exactly one ScriptFunc cursor increment")
        && expect(snapshot.queue.skipTarget11C == 0x0123,
                  "opcode 35 stores the target into Script +0x11C")
        && expect(script::isScriptSkipable(snapshot.queue),
                  "the stored +0x11C target makes Script::isSkipable true");
}

bool testOpcode35DisableClearsSkipableFlag() {
    script::ScriptSkipTargetCommandHost skipHost{};
    auto snapshot = activeSnapshot(command(35, {0, 0x12, 0x34}));
    snapshot.queue.skipTarget11C = 15;
    const auto result = script::runScriptFuncStep(snapshot, &skipHost);
    return expect(result.status ==
                      script::ScriptFuncStepStatus::synchronous_command_completed
                      && snapshot.queue.commandCursor == 1,
                  "disabled opcode 35 is still a synchronous command")
        && expect(snapshot.queue.skipTarget11C == -1
                      && !script::isScriptSkipable(snapshot.queue),
                  "opcode 35 with zero permission clears the configured skip target");
}

bool testMap32IfScriptChecksGroupTwoBit49AndBranchesNatively() {
    script::ScriptIfCommandHost host;
    auto unsetFlag = activeSnapshot(command(37, {1, 0, 8, 0, 49, 2}));
    const auto branchTaken = script::runScriptFuncStep(unsetFlag, &host);
    if (!expect(branchTaken.status ==
                    script::ScriptFuncStepStatus::synchronous_command_completed
                    && unsetFlag.queue.commandCursor == 8,
                "Map32 type-1 ifScript jumps to command 8 when EventFlag group2 bit49 is clear")) {
        return false;
    }

    auto setFlag = activeSnapshot(command(37, {1, 0, 8, 0, 49, 2}));
    setFlag.eventFlags.group2[1] = std::uint32_t{1} << 17u;
    const auto branchNotTaken = script::runScriptFuncStep(setFlag, &host);
    if (!expect(branchNotTaken.status ==
                    script::ScriptFuncStepStatus::synchronous_command_completed
                    && setFlag.queue.commandCursor == 1,
                "Map32 type-1 ifScript does not jump when EventFlag group2 bit49 is set")) {
        return false;
    }

    auto unsupported = activeSnapshot(command(37, {0, 0, 8, 0, 49, 2}));
    const auto rejected = host.executeCommand(
        0, 0, 37,
        unsupported.nestedCommandsByEvent[0][0].nativeStringBytes(),
        unsupported);
    return expect(!rejected.has_value()
                      && host.lastError() ==
                          script::ScriptIfCommandError::unsupported_condition_type
                      && unsupported.queue.commandCursor == 0,
                  "non-Map32 ConditionCheck families remain explicit unsupported results");
}

bool testTextCommandHostRejectsCursorMismatchBeforeQueueing() {
    RecordingEventTextSink sink;
    auto generals = unknownGenerals();
    script::ScriptEventTextCommandHost host(generals, sink);
    auto snapshot = activeSnapshot(command(0, {1, 0, 2, 0, 0, 0}));
    snapshot.queue.commandCursor = 3;
    const auto result = host.executeCommand(
        0, 0, 0, snapshot.nestedCommandsByEvent[0][0].nativeStringBytes(), snapshot);
    return expect(!result.has_value()
                      && host.lastBuildError() ==
                          script::ScriptEventTextBuildError::script_command_cursor_mismatch,
                  "the text command host requires its command index to match Script +0x10C")
        && expect(sink.requests.empty(),
                  "cursor mismatch is rejected before the external EventText sink is called");
}

} // namespace

int main() {
    const bool passed =
        testOpcodeZeroBuildsExactNativeEventDataArguments()
        && testOpcodeZeroRejectsShortOrWrongCommand()
        && testOpcodeOneUsesSelectedStateGeneralAndAllTwelveOffsets()
        && testOpcodeOneRejectsUnknownNegativeAndOutOfRangeGeneralInputs()
        && testOpcodeOnePreservesNativeDynamicOutOfStringReadAsError()
        && testTextCommandHostUsesNativeOpcodeReturnAndCursorContracts()
        && testTextCommandHostExposesBuildErrorsWithoutQueueOrSinkMutation()
        && testTextCommandHostPassesNativeSkipableFlag()
        && testOpcode35BuildsNativeSignedSkipTargets()
        && testOpcode35RejectsShortOrWrongNativeStrings()
        && testOpcode35HandlerWritesSkipTargetAndUsesCommonCursorPostamble()
        && testOpcode35DisableClearsSkipableFlag()
        && testMap32IfScriptChecksGroupTwoBit49AndBranchesNatively()
        && testTextCommandHostRejectsCursorMismatchBeforeQueueing();
    if (!passed) return 1;
    std::cout << "[PASS] 14 Script EventText/skip command tests\\n";
}
