#pragma once

#include "script_event_runtime.hpp"
#include "script_event_flag_command.hpp"
#include "script_event_expression_command.hpp"
#include "script_event_substitute_command.hpp"
#include "script_event_map_fill_command.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace hills_and_rivers::script {

inline constexpr std::array<std::int32_t, 12> kNativeGeneralMessageOffsets{{
    0, 5, 10, 15, 24, 29, 34, 20, 21, 22, 23, 22
}};

struct ScriptEventTextArguments {
    // Exact four int32 values passed to Scene::Game::addEventText().
    std::array<std::int32_t, 4> fields{};
};

enum class ScriptEventTextBuildError {
    none,
    wrong_opcode,
    command_too_short,
    selected_state_out_of_range,
    selected_state_general_unknown,
    negative_general_id,
    general_offset_index_out_of_range,
    native_dynamic_command_read_out_of_bounds,
    script_command_cursor_mismatch,
    script_command_cursor_overflow,
};

struct ScriptEventTextBuildResult {
    ScriptEventTextBuildError error{ScriptEventTextBuildError::wrong_opcode};
    ScriptEventTextArguments arguments{};
    std::optional<std::int32_t> selectedState{};
    std::optional<std::int32_t> generalId{};
    std::optional<std::size_t> dynamicCommandByteIndex{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return error == ScriptEventTextBuildError::none;
    }
};

// Opcode 0: addEventText(cmd[3], cmd[1], signed(cmd[6]), cmd[4]).
[[nodiscard]] inline ScriptEventTextBuildResult buildMessageScriptArguments(
    const std::vector<std::uint8_t>& nativeCommandBytes) noexcept {
    ScriptEventTextBuildResult result{};
    if (nativeCommandBytes.empty() || nativeCommandBytes[0] != 0u) {
        result.error = ScriptEventTextBuildError::wrong_opcode;
        return result;
    }
    if (nativeCommandBytes.size() <= 6u) {
        result.error = ScriptEventTextBuildError::command_too_short;
        return result;
    }

    const std::uint8_t signedByte = nativeCommandBytes[6];
    const std::int32_t signedValue = signedByte < 0x80u
        ? static_cast<std::int32_t>(signedByte)
        : static_cast<std::int32_t>(signedByte) - 0x100;
    result.arguments.fields = {{
        static_cast<std::int32_t>(nativeCommandBytes[3]),
        static_cast<std::int32_t>(nativeCommandBytes[1]),
        signedValue,
        static_cast<std::int32_t>(nativeCommandBytes[4])
    }};
    result.error = ScriptEventTextBuildError::none;
    return result;
}

// Opcode 1: the command's +4 byte selects STATE_DATA. Its +0x14 general ID
// selects the static 12-word offset table and also chooses cmd[6 + generalId].
// The dynamic byte access is bounds-checked here; the native handler itself
// performs no local string-length check and some archive rows read beyond the
// resulting native std::string.
[[nodiscard]] inline ScriptEventTextBuildResult buildGeneralMessageScriptArguments(
    const std::vector<std::uint8_t>& nativeCommandBytes,
    const std::array<std::optional<std::int32_t>, 4>& stateGeneralIds) noexcept {
    ScriptEventTextBuildResult result{};
    if (nativeCommandBytes.empty() || nativeCommandBytes[0] != 1u) {
        result.error = ScriptEventTextBuildError::wrong_opcode;
        return result;
    }
    if (nativeCommandBytes.size() <= 6u) {
        result.error = ScriptEventTextBuildError::command_too_short;
        return result;
    }

    const std::int32_t stateIndex =
        static_cast<std::int32_t>(nativeCommandBytes[4]);
    result.selectedState = stateIndex;
    if (stateIndex < 0 ||
        stateIndex >= static_cast<std::int32_t>(stateGeneralIds.size())) {
        result.error = ScriptEventTextBuildError::selected_state_out_of_range;
        return result;
    }
    if (!stateGeneralIds[static_cast<std::size_t>(stateIndex)].has_value()) {
        result.error = ScriptEventTextBuildError::selected_state_general_unknown;
        return result;
    }

    const std::int32_t generalId =
        *stateGeneralIds[static_cast<std::size_t>(stateIndex)];
    result.generalId = generalId;
    if (generalId < 0) {
        result.error = ScriptEventTextBuildError::negative_general_id;
        return result;
    }
    if (generalId >=
        static_cast<std::int32_t>(kNativeGeneralMessageOffsets.size())) {
        result.error = ScriptEventTextBuildError::general_offset_index_out_of_range;
        return result;
    }

    const std::size_t dynamicIndex = 6u + static_cast<std::size_t>(generalId);
    result.dynamicCommandByteIndex = dynamicIndex;
    if (dynamicIndex >= nativeCommandBytes.size()) {
        result.error =
            ScriptEventTextBuildError::native_dynamic_command_read_out_of_bounds;
        return result;
    }

    const std::int32_t offset =
        kNativeGeneralMessageOffsets[static_cast<std::size_t>(generalId)];
    result.arguments.fields = {{
        static_cast<std::int32_t>(nativeCommandBytes[3]),
        static_cast<std::int32_t>(nativeCommandBytes[1]) + generalId,
        generalId + 1,
        static_cast<std::int32_t>(nativeCommandBytes[dynamicIndex]) + offset
    }};
    result.error = ScriptEventTextBuildError::none;
    return result;
}

class ScriptEventTextSink {
public:
    virtual ~ScriptEventTextSink() = default;
    virtual void setSkipable(bool skipable) { (void)skipable; }
    virtual void addEventText(const ScriptEventTextArguments& arguments) = 0;
};

// Executes the two confirmed text-producing handlers. Both native
// messageScript() and generalMessageScript() set Script +0x110 to zero,
// increment +0x10C themselves and return one, yielding to MessageFunc rather
// than receiving ScriptFunc's common cursor postamble.
class ScriptEventTextCommandHost final : public ScriptCommandExecutionHost {
public:
    ScriptEventTextCommandHost(
        const std::array<std::optional<std::int32_t>, 4>& stateGeneralIds,
        ScriptEventTextSink& sink) noexcept
        : stateGeneralIds_(stateGeneralIds), sink_(sink) {}

    [[nodiscard]] ScriptEventTextBuildError lastBuildError() const noexcept {
        return lastBuildError_;
    }

    [[nodiscard]] std::optional<std::int32_t> executeCommand(
        std::int32_t,
        std::int32_t commandIndex,
        std::uint8_t opcode,
        const std::vector<std::uint8_t>& nativeCommandBytes,
        ScriptEventRuntimeSnapshot& snapshot) override {
        lastBuildError_ = ScriptEventTextBuildError::none;
        if (opcode != 0u && opcode != 1u) {
            lastBuildError_ = ScriptEventTextBuildError::wrong_opcode;
            return std::nullopt;
        }
        if (!snapshot.queue.commandCursor.has_value() ||
            *snapshot.queue.commandCursor != commandIndex ||
            commandIndex == std::numeric_limits<std::int32_t>::max()) {
            lastBuildError_ = !snapshot.queue.commandCursor.has_value() ||
                    *snapshot.queue.commandCursor != commandIndex
                ? ScriptEventTextBuildError::script_command_cursor_mismatch
                : ScriptEventTextBuildError::script_command_cursor_overflow;
            return std::nullopt;
        }

        const ScriptEventTextBuildResult built = opcode == 0u
            ? buildMessageScriptArguments(nativeCommandBytes)
            : buildGeneralMessageScriptArguments(
                nativeCommandBytes, stateGeneralIds_);
        lastBuildError_ = built.error;
        if (!built) return std::nullopt;

        sink_.setSkipable(snapshot.queue.skipTarget11C != -1);
        sink_.addEventText(built.arguments);
        snapshot.queue.operationState = 0;
        ++(*snapshot.queue.commandCursor);
        return 1;
    }

private:
    std::array<std::optional<std::int32_t>, 4> stateGeneralIds_{};
    ScriptEventTextSink& sink_;
    ScriptEventTextBuildError lastBuildError_{ScriptEventTextBuildError::none};
};


enum class ScriptIfCommandError {
    none,
    wrong_opcode,
    command_too_short,
    unsupported_condition_type,
    script_command_cursor_unavailable,
    script_command_cursor_mismatch,
    script_command_cursor_overflow,
};

// Implements the condition family used by the real Map32 startup events.
// Paired ConditionCheck ARMv6/ARMv7 type 1 calls EventFlag(group, bit, 3),
// compares the result with cmd[6] >> 7, and if true loads the branch target
// from BE16(cmd[2..3]) into Script +0x10C minus one (ScriptFunc adds one).
class ScriptIfCommandHost final : public ScriptCommandExecutionHost {
public:
    [[nodiscard]] ScriptIfCommandError lastError() const noexcept {
        return lastError_;
    }

    [[nodiscard]] std::optional<std::int32_t> executeCommand(
        std::int32_t,
        std::int32_t commandIndex,
        std::uint8_t opcode,
        const std::vector<std::uint8_t>& nativeCommandBytes,
        ScriptEventRuntimeSnapshot& snapshot) override {
        lastError_ = ScriptIfCommandError::none;
        if (opcode != 37u || nativeCommandBytes.empty() ||
            nativeCommandBytes[0] != 37u) {
            lastError_ = ScriptIfCommandError::wrong_opcode;
            return std::nullopt;
        }
        if (nativeCommandBytes.size() < 7u) {
            lastError_ = ScriptIfCommandError::command_too_short;
            return std::nullopt;
        }
        if (!snapshot.queue.commandCursor.has_value()) {
            lastError_ =
                ScriptIfCommandError::script_command_cursor_unavailable;
            return std::nullopt;
        }
        if (*snapshot.queue.commandCursor != commandIndex) {
            lastError_ = ScriptIfCommandError::script_command_cursor_mismatch;
            return std::nullopt;
        }
        if (commandIndex == std::numeric_limits<std::int32_t>::max()) {
            lastError_ = ScriptIfCommandError::script_command_cursor_overflow;
            return std::nullopt;
        }

        // ConditionCheck type 1 is the native EventFlag comparison used by
        // Map32 event 0 and deferred event 1. Other ConditionCheck families
        // remain explicitly unsupported rather than being treated as true.
        if (static_cast<std::int8_t>(nativeCommandBytes[1]) != 1) {
            lastError_ = ScriptIfCommandError::unsupported_condition_type;
            return std::nullopt;
        }

        const std::int32_t branchTarget =
            (static_cast<std::int32_t>(nativeCommandBytes[2]) << 8) |
            static_cast<std::int32_t>(nativeCommandBytes[3]);
        const std::int32_t eventFlagBit =
            (static_cast<std::int32_t>(nativeCommandBytes[4]) << 8) |
            static_cast<std::int32_t>(nativeCommandBytes[5]);
        const std::uint8_t encodedGroup =
            nativeCommandBytes[6];
        const std::int32_t eventFlagGroup =
            static_cast<std::int32_t>(encodedGroup & 0x7Fu);
        const std::int32_t expectedValue =
            static_cast<std::int32_t>(encodedGroup >> 7u);

        const events::EventFlagResult checked = events::executeEventFlag(
            snapshot.eventFlags,
            eventFlagGroup,
            eventFlagBit,
            static_cast<std::int32_t>(events::EventFlagOperation::check));
        if (checked.nativeReturnValue == expectedValue) {
            snapshot.queue.commandCursor = branchTarget - 1;
        }
        // Native ifScript returns zero; ScriptFunc performs its common +1.
        return 0;
    }

private:
    ScriptIfCommandError lastError_{ScriptIfCommandError::none};
};

enum class ScriptSkipTargetBuildError {
    none,
    wrong_opcode,
    command_too_short,
};

struct ScriptSkipTargetBuildResult {
    ScriptSkipTargetBuildError error{ScriptSkipTargetBuildError::wrong_opcode};
    std::int32_t target{-1};

    [[nodiscard]] explicit operator bool() const noexcept {
        return error == ScriptSkipTargetBuildError::none;
    }
};

// Opcode 35 stores -1 when signed cmd[1] == 0; otherwise it stores the
// signed BE16 at resulting native string bytes +2..+3 unchanged.
[[nodiscard]] inline ScriptSkipTargetBuildResult buildScriptSkipTarget(
    const std::vector<std::uint8_t>& nativeCommandBytes) noexcept {
    ScriptSkipTargetBuildResult result{};
    if (nativeCommandBytes.empty() || nativeCommandBytes[0] != 35u) {
        result.error = ScriptSkipTargetBuildError::wrong_opcode;
        return result;
    }
    if (nativeCommandBytes.size() < 4u) {
        result.error = ScriptSkipTargetBuildError::command_too_short;
        return result;
    }

    const std::int32_t permission = nativeCommandBytes[1] < 0x80u
        ? static_cast<std::int32_t>(nativeCommandBytes[1])
        : static_cast<std::int32_t>(nativeCommandBytes[1]) - 0x100;
    if (permission == 0) {
        result.target = -1;
    } else {
        const std::uint16_t bits = static_cast<std::uint16_t>(
            (static_cast<std::uint16_t>(nativeCommandBytes[2]) << 8u) |
            static_cast<std::uint16_t>(nativeCommandBytes[3]));
        result.target = bits < 0x8000u
            ? static_cast<std::int32_t>(bits)
            : static_cast<std::int32_t>(bits) - 0x10000;
    }
    result.error = ScriptSkipTargetBuildError::none;
    return result;
}

class ScriptSkipTargetCommandHost final : public ScriptCommandExecutionHost {
public:
    [[nodiscard]] ScriptSkipTargetBuildError lastBuildError() const noexcept {
        return lastBuildError_;
    }

    [[nodiscard]] std::optional<std::int32_t> executeCommand(
        std::int32_t,
        std::int32_t,
        std::uint8_t opcode,
        const std::vector<std::uint8_t>& nativeCommandBytes,
        ScriptEventRuntimeSnapshot& snapshot) override {
        const ScriptSkipTargetBuildResult built =
            buildScriptSkipTarget(nativeCommandBytes);
        lastBuildError_ = built.error;
        if (!built || opcode != 35u) {
            if (built && opcode != 35u) {
                lastBuildError_ = ScriptSkipTargetBuildError::wrong_opcode;
            }
            return std::nullopt;
        }
        snapshot.queue.skipTarget11C = built.target;
        // The native handler returns zero and relies on ScriptFunc's common
        // +1 cursor postamble.
        return 0;
    }

private:
    ScriptSkipTargetBuildError lastBuildError_{ScriptSkipTargetBuildError::none};
};

enum class ScriptWaitBuildError {
    none,
    wrong_opcode,
    command_too_short,
};

struct ScriptWaitBuildResult {
    ScriptWaitBuildError error{ScriptWaitBuildError::wrong_opcode};
    std::int32_t updatePassCount{0};

    [[nodiscard]] explicit operator bool() const noexcept {
        return error == ScriptWaitBuildError::none;
    }
};

// Opcode 28 reads only the unsigned argument byte at native command +1.
// The Script wait remainder is twice this value.
[[nodiscard]] inline ScriptWaitBuildResult buildScriptWait(
    const std::vector<std::uint8_t>& nativeCommandBytes) noexcept {
    ScriptWaitBuildResult result{};
    if (nativeCommandBytes.empty() || nativeCommandBytes[0] != 28u) {
        result.error = ScriptWaitBuildError::wrong_opcode;
        return result;
    }
    if (nativeCommandBytes.size() < 2u) {
        result.error = ScriptWaitBuildError::command_too_short;
        return result;
    }
    result.updatePassCount =
        static_cast<std::int32_t>(nativeCommandBytes[1]) * 2;
    result.error = ScriptWaitBuildError::none;
    return result;
}

class ScriptWaitCommandHost final : public ScriptCommandExecutionHost {
public:
    [[nodiscard]] ScriptWaitBuildError lastBuildError() const noexcept {
        return lastBuildError_;
    }

    [[nodiscard]] std::optional<std::int32_t> executeCommand(
        std::int32_t,
        std::int32_t commandIndex,
        std::uint8_t opcode,
        const std::vector<std::uint8_t>& nativeCommandBytes,
        ScriptEventRuntimeSnapshot& snapshot) override {
        const ScriptWaitBuildResult built = buildScriptWait(nativeCommandBytes);
        lastBuildError_ = built.error;
        if (!built || opcode != 28u) {
            if (built && opcode != 28u) {
                lastBuildError_ = ScriptWaitBuildError::wrong_opcode;
            }
            return std::nullopt;
        }
        if (!snapshot.queue.commandCursor.has_value() ||
            *snapshot.queue.commandCursor != commandIndex ||
            commandIndex == std::numeric_limits<std::int32_t>::max()) {
            lastBuildError_ = ScriptWaitBuildError::command_too_short;
            return std::nullopt;
        }

        snapshot.queue.operationState = 28;
        snapshot.queue.waitRemainder114 = built.updatePassCount;
        ++(*snapshot.queue.commandCursor);
        // Native waitScript increments the cursor itself and yields.
        return 1;
    }

private:
    ScriptWaitBuildError lastBuildError_{ScriptWaitBuildError::none};
};

class ScriptSentenceEndingHost {
public:
    virtual ~ScriptSentenceEndingHost() = default;
    [[nodiscard]] virtual std::optional<bool> isOwnOnlyAlive(
        const ScriptEventRuntimeSnapshot& snapshot) const = 0;
    virtual void toEndingProcess(ScriptEventRuntimeSnapshot& snapshot) = 0;
};

enum class ScriptSentenceCommandError {
    none,
    wrong_opcode,
    map_index_unavailable,
    ending_predicate_unavailable,
    command_cursor_unavailable,
    command_cursor_mismatch,
    command_cursor_overflow,
};

class ScriptSentenceCommandHost final : public ScriptCommandExecutionHost {
public:
    ScriptSentenceCommandHost(
        std::int32_t modeSelector,
        std::optional<std::int32_t> mapIndex,
        ScriptSentenceEndingHost* endingHost = nullptr) noexcept
        : modeSelector_(modeSelector),
          mapIndex_(mapIndex),
          endingHost_(endingHost) {}

    [[nodiscard]] ScriptSentenceCommandError lastError() const noexcept {
        return lastError_;
    }

    [[nodiscard]] std::optional<std::int32_t> executeCommand(
        std::int32_t,
        std::int32_t commandIndex,
        std::uint8_t opcode,
        const std::vector<std::uint8_t>& nativeCommandBytes,
        ScriptEventRuntimeSnapshot& snapshot) override {
        lastError_ = ScriptSentenceCommandError::none;
        if (opcode != 2u || nativeCommandBytes.empty() ||
            nativeCommandBytes[0] != 2u) {
            lastError_ = ScriptSentenceCommandError::wrong_opcode;
            return std::nullopt;
        }
        if (!snapshot.queue.commandCursor.has_value()) {
            lastError_ = ScriptSentenceCommandError::command_cursor_unavailable;
            return std::nullopt;
        }
        if (*snapshot.queue.commandCursor != commandIndex) {
            lastError_ = ScriptSentenceCommandError::command_cursor_mismatch;
            return std::nullopt;
        }
        if (commandIndex == std::numeric_limits<std::int32_t>::max()) {
            lastError_ = ScriptSentenceCommandError::command_cursor_overflow;
            return std::nullopt;
        }

        // sentenceScript increments +0x10C on entry and returns zero. The
        // ScriptFunc common postamble performs the second increment.
        ScriptEventRuntimeSnapshot staged = snapshot;
        ++(*staged.queue.commandCursor);

        if (modeSelector_ == 0) {
            if (!mapIndex_.has_value()) {
                lastError_ = ScriptSentenceCommandError::map_index_unavailable;
                return std::nullopt;
            }
            if (*mapIndex_ == 9) {
                if (endingHost_ == nullptr) {
                    lastError_ =
                        ScriptSentenceCommandError::ending_predicate_unavailable;
                    return std::nullopt;
                }
                const std::optional<bool> ownOnlyAlive =
                    endingHost_->isOwnOnlyAlive(staged);
                if (!ownOnlyAlive.has_value()) {
                    lastError_ =
                        ScriptSentenceCommandError::ending_predicate_unavailable;
                    return std::nullopt;
                }
                if (*ownOnlyAlive) {
                    endingHost_->toEndingProcess(staged);
                }
            }
        }

        snapshot = std::move(staged);
        return 0;
    }

private:
    std::int32_t modeSelector_{0};
    std::optional<std::int32_t> mapIndex_{};
    ScriptSentenceEndingHost* endingHost_{nullptr};
    ScriptSentenceCommandError lastError_{ScriptSentenceCommandError::none};
};

class ScriptEventTextCommandRouter final : public ScriptCommandExecutionHost {
public:
    ScriptEventTextCommandRouter(
        const std::array<std::optional<std::int32_t>, 4>& stateGeneralIds,
        ScriptEventTextSink& sink,
        ScriptCommandExecutionHost& fallback,
        ScriptSkipTargetCommandHost* skipHost = nullptr,
        ScriptWaitCommandHost* waitHost = nullptr,
        ScriptSentenceCommandHost* sentenceHost = nullptr,
        ScriptEventFlagCommandHost* flagHost = nullptr,
        ScriptExpressionAction6CommandHost* expressionAction6Host = nullptr,
        ScriptSubstituteCommandHost* substituteHost = nullptr,
        ScriptExpressionAction5CommandHost* expressionAction5Host = nullptr,
        ScriptExpressionAction4CommandHost* expressionAction4Host = nullptr,
        ScriptExpressionAction3CommandHost* expressionAction3Host = nullptr,
        ScriptMapFillCommandHost* mapFillHost = nullptr,
        ScriptIfCommandHost* ifCommandHost = nullptr)
        : textHost_(stateGeneralIds, sink),
          fallback_(fallback),
          skipHost_(skipHost),
          waitHost_(waitHost),
          sentenceHost_(sentenceHost),
          flagHost_(flagHost),
          expressionAction6Host_(expressionAction6Host),
          substituteHost_(substituteHost),
          expressionAction5Host_(expressionAction5Host),
          expressionAction4Host_(expressionAction4Host),
          expressionAction3Host_(expressionAction3Host),
          mapFillHost_(mapFillHost),
          ifCommandHost_(ifCommandHost) {}

    [[nodiscard]] ScriptEventTextBuildError lastTextBuildError() const noexcept {
        return textHost_.lastBuildError();
    }

    [[nodiscard]] ScriptEventFlagCommandError lastFlagCommandError() const noexcept {
        return flagHost_ == nullptr
            ? ScriptEventFlagCommandError::flag_host_unavailable
            : flagHost_->lastError();
    }

    [[nodiscard]] std::optional<ScriptExpressionAction6Error>
    lastExpressionAction6Error() const noexcept {
        if (expressionAction6Host_ == nullptr ||
            expressionAction6Host_->lastError() ==
                ScriptExpressionAction6Error::none ||
            expressionAction6Host_->lastError() ==
                ScriptExpressionAction6Error::not_handled) {
            return std::nullopt;
        }
        return expressionAction6Host_->lastError();
    }

    [[nodiscard]] std::optional<ScriptExpressionAction5Error>
    lastExpressionAction5Error() const noexcept {
        if (expressionAction5Host_ == nullptr ||
            expressionAction5Host_->lastError() ==
                ScriptExpressionAction5Error::none ||
            expressionAction5Host_->lastError() ==
                ScriptExpressionAction5Error::not_handled) {
            return std::nullopt;
        }
        return expressionAction5Host_->lastError();
    }

    [[nodiscard]] std::optional<ScriptExpressionAction3Error>
    lastExpressionAction3Error() const noexcept {
        if (expressionAction3Host_ == nullptr ||
            expressionAction3Host_->lastError() ==
                ScriptExpressionAction3Error::none ||
            expressionAction3Host_->lastError() ==
                ScriptExpressionAction3Error::not_handled) {
            return std::nullopt;
        }
        return expressionAction3Host_->lastError();
    }

    [[nodiscard]] std::optional<ScriptExpressionAction4Error>
    lastExpressionAction4Error() const noexcept {
        if (expressionAction4Host_ == nullptr ||
            expressionAction4Host_->lastError() ==
                ScriptExpressionAction4Error::none ||
            expressionAction4Host_->lastError() ==
                ScriptExpressionAction4Error::not_handled) {
            return std::nullopt;
        }
        return expressionAction4Host_->lastError();
    }

    [[nodiscard]] std::optional<ScriptSubstituteCommandError>
    lastSubstituteCommandError() const noexcept {
        if (substituteHost_ == nullptr ||
            substituteHost_->lastError() == ScriptSubstituteCommandError::none) {
            return std::nullopt;
        }
        return substituteHost_->lastError();
    }

    [[nodiscard]] std::optional<std::int32_t> executeCommand(
        std::int32_t eventIndex,
        std::int32_t commandIndex,
        std::uint8_t opcode,
        const std::vector<std::uint8_t>& nativeCommandBytes,
        ScriptEventRuntimeSnapshot& snapshot) override {
        if (opcode == 0u || opcode == 1u) {
            return textHost_.executeCommand(
                eventIndex, commandIndex, opcode, nativeCommandBytes, snapshot);
        }
        if (opcode == 37u && ifCommandHost_ != nullptr) {
            return ifCommandHost_->executeCommand(
                eventIndex, commandIndex, opcode, nativeCommandBytes, snapshot);
        }
        if (opcode == 35u && skipHost_ != nullptr) {
            return skipHost_->executeCommand(
                eventIndex, commandIndex, opcode, nativeCommandBytes, snapshot);
        }
        if (opcode == 28u && waitHost_ != nullptr) {
            return waitHost_->executeCommand(
                eventIndex, commandIndex, opcode, nativeCommandBytes, snapshot);
        }
        if (opcode == 2u && sentenceHost_ != nullptr) {
            return sentenceHost_->executeCommand(
                eventIndex, commandIndex, opcode, nativeCommandBytes, snapshot);
        }
        if (opcode == 4u && flagHost_ != nullptr) {
            return flagHost_->executeCommand(
                eventIndex, commandIndex, opcode, nativeCommandBytes, snapshot);
        }
        if (ScriptExpressionAction3CommandHost::handlesCommand(
                opcode, nativeCommandBytes) &&
            expressionAction3Host_ != nullptr) {
            return expressionAction3Host_->executeCommand(
                eventIndex, commandIndex, opcode, nativeCommandBytes, snapshot);
        }
        if (ScriptExpressionAction4CommandHost::handlesCommand(
                opcode, nativeCommandBytes) &&
            expressionAction4Host_ != nullptr) {
            return expressionAction4Host_->executeCommand(
                eventIndex, commandIndex, opcode, nativeCommandBytes, snapshot);
        }
        if (ScriptExpressionAction6CommandHost::handlesCommand(
                opcode, nativeCommandBytes) &&
            expressionAction6Host_ != nullptr) {
            return expressionAction6Host_->executeCommand(
                eventIndex, commandIndex, opcode, nativeCommandBytes, snapshot);
        }
        if (ScriptExpressionAction5CommandHost::handlesCommand(
                opcode, nativeCommandBytes) &&
            expressionAction5Host_ != nullptr) {
            return expressionAction5Host_->executeCommand(
                eventIndex, commandIndex, opcode, nativeCommandBytes, snapshot);
        }
        if (opcode == 5u && substituteHost_ != nullptr) {
            return substituteHost_->executeCommand(
                eventIndex, commandIndex, opcode, nativeCommandBytes, snapshot);
        }
        if (opcode == 25u && mapFillHost_ != nullptr) {
            return mapFillHost_->executeCommand(
                eventIndex, commandIndex, opcode, nativeCommandBytes, snapshot);
        }
        return fallback_.executeCommand(
            eventIndex, commandIndex, opcode, nativeCommandBytes, snapshot);
    }

private:
    ScriptEventTextCommandHost textHost_;
    ScriptCommandExecutionHost& fallback_;
    ScriptSkipTargetCommandHost* skipHost_{nullptr};
    ScriptWaitCommandHost* waitHost_{nullptr};
    ScriptSentenceCommandHost* sentenceHost_{nullptr};
    ScriptEventFlagCommandHost* flagHost_{nullptr};
    ScriptExpressionAction6CommandHost* expressionAction6Host_{nullptr};
    ScriptSubstituteCommandHost* substituteHost_{nullptr};
    ScriptExpressionAction5CommandHost* expressionAction5Host_{nullptr};
    ScriptExpressionAction4CommandHost* expressionAction4Host_{nullptr};
    ScriptExpressionAction3CommandHost* expressionAction3Host_{nullptr};
    ScriptMapFillCommandHost* mapFillHost_{nullptr};
    ScriptIfCommandHost* ifCommandHost_{nullptr};
};
} // namespace hills_and_rivers::script
