#pragma once

// Portable Script::expressionScript outer action selector 6 writer.
// The Script-local Common::Rand stream is supplied by the owning Game/save
// adapter; this file never substitutes another RNG source.

#include "script_event_runtime.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace hills_and_rivers::script {

enum class ScriptExpressionAction6Error {
    none,
    not_handled,
    wrong_opcode,
    command_too_short,
    script_command_cursor_unavailable,
    script_command_cursor_mismatch,
    script_command_cursor_overflow,
    expression_rhs_unavailable,
    destination_value_unknown,
    script_rng_host_missing,
    script_rng_output_unavailable,
};

class ScriptCommonRandomHost {
public:
    virtual ~ScriptCommonRandomHost() = default;

    // Returns exactly the next raw uint32 output from Script's own
    // Common::Rand MT19937 engine. The caller applies (output >> 4) % bound.
    // This function must consume exactly one output per invocation.
    [[nodiscard]] virtual std::optional<std::uint32_t>
    nextScriptMt19937Output() = 0;
};

namespace script_expression_action6_detail {

[[nodiscard]] inline std::int32_t readSignedByte(
    std::uint8_t value) noexcept {
    return value < 0x80u
        ? static_cast<std::int32_t>(value)
        : static_cast<std::int32_t>(value) - 0x100;
}

[[nodiscard]] inline std::uint16_t readUnsignedBigEndian16(
    const std::vector<std::uint8_t>& bytes,
    std::size_t offset) noexcept {
    return static_cast<std::uint16_t>(
        (static_cast<std::uint16_t>(bytes[offset]) << 8u) |
        static_cast<std::uint16_t>(bytes[offset + 1u]));
}

[[nodiscard]] inline std::int32_t readSignedBigEndian32(
    const std::vector<std::uint8_t>& bytes,
    std::size_t offset) noexcept {
    const std::uint32_t bits =
        (static_cast<std::uint32_t>(bytes[offset]) << 24u) |
        (static_cast<std::uint32_t>(bytes[offset + 1u]) << 16u) |
        (static_cast<std::uint32_t>(bytes[offset + 2u]) << 8u) |
        static_cast<std::uint32_t>(bytes[offset + 3u]);
    if (bits <= static_cast<std::uint32_t>(
                    std::numeric_limits<std::int32_t>::max())) {
        return static_cast<std::int32_t>(bits);
    }
    return -1 - static_cast<std::int32_t>(
        std::numeric_limits<std::uint32_t>::max() - bits);
}

[[nodiscard]] inline std::int32_t fromSignedBits(
    std::uint32_t bits) noexcept {
    if (bits <= static_cast<std::uint32_t>(
                    std::numeric_limits<std::int32_t>::max())) {
        return static_cast<std::int32_t>(bits);
    }
    return -1 - static_cast<std::int32_t>(
        std::numeric_limits<std::uint32_t>::max() - bits);
}

[[nodiscard]] inline std::int32_t addInt32Wrapping(
    std::int32_t left,
    std::int32_t right) noexcept {
    return fromSignedBits(
        static_cast<std::uint32_t>(left) +
        static_cast<std::uint32_t>(right));
}

[[nodiscard]] inline std::int32_t subtractInt32Wrapping(
    std::int32_t left,
    std::int32_t right) noexcept {
    return fromSignedBits(
        static_cast<std::uint32_t>(left) -
        static_cast<std::uint32_t>(right));
}

} // namespace script_expression_action6_detail

class ScriptExpressionAction6CommandHost final
    : public ScriptCommandExecutionHost {
public:
    explicit ScriptExpressionAction6CommandHost(
        const ScriptExpressionVariableInputs& inputs,
        ScriptCommonRandomHost* randomHost = nullptr) noexcept
        : inputs_(inputs), randomHost_(randomHost) {}

    [[nodiscard]] static bool handlesCommand(
        std::uint8_t opcode,
        const std::vector<std::uint8_t>& nativeCommandBytes) noexcept {
        if (opcode != 3u || nativeCommandBytes.empty() ||
            nativeCommandBytes[0] != 3u) {
            return false;
        }
        // A truncated opcode-3 string is routed here so the error is explicit.
        if (nativeCommandBytes.size() < 2u) return true;
        return script_expression_action6_detail::readSignedByte(
                   nativeCommandBytes[1]) == 6;
    }

    [[nodiscard]] ScriptExpressionAction6Error lastError() const noexcept {
        return lastError_;
    }

    [[nodiscard]] std::optional<std::size_t> lastDestination() const noexcept {
        return lastDestination_;
    }

    [[nodiscard]] std::optional<std::int32_t> lastWrittenValue() const noexcept {
        return lastWrittenValue_;
    }

    [[nodiscard]] std::size_t rngCalls() const noexcept {
        return rngCalls_;
    }

    [[nodiscard]] std::optional<std::int32_t> executeCommand(
        std::int32_t,
        std::int32_t commandIndex,
        std::uint8_t opcode,
        const std::vector<std::uint8_t>& nativeCommandBytes,
        ScriptEventRuntimeSnapshot& snapshot) override {
        using namespace script_expression_action6_detail;

        lastError_ = ScriptExpressionAction6Error::none;
        lastDestination_.reset();
        lastWrittenValue_.reset();
        rngCalls_ = 0;

        if (opcode != 3u || nativeCommandBytes.empty() ||
            nativeCommandBytes[0] != 3u) {
            lastError_ = ScriptExpressionAction6Error::wrong_opcode;
            return std::nullopt;
        }
        if (nativeCommandBytes.size() < 2u) {
            lastError_ = ScriptExpressionAction6Error::command_too_short;
            return std::nullopt;
        }
        if (readSignedByte(nativeCommandBytes[1]) != 6) {
            lastError_ = ScriptExpressionAction6Error::not_handled;
            return std::nullopt;
        }
        if (nativeCommandBytes.size() < 11u) {
            lastError_ = ScriptExpressionAction6Error::command_too_short;
            return std::nullopt;
        }
        if (!snapshot.queue.commandCursor.has_value()) {
            lastError_ =
                ScriptExpressionAction6Error::script_command_cursor_unavailable;
            return std::nullopt;
        }
        if (*snapshot.queue.commandCursor != commandIndex) {
            lastError_ =
                ScriptExpressionAction6Error::script_command_cursor_mismatch;
            return std::nullopt;
        }
        if (commandIndex == std::numeric_limits<std::int32_t>::max()) {
            lastError_ =
                ScriptExpressionAction6Error::script_command_cursor_overflow;
            return std::nullopt;
        }

        // RHS resolution occurs before the random bound and before destination
        // validation, matching expressionScript's native command ordering.
        const std::int32_t operation = readSignedByte(nativeCommandBytes[4]);
        std::optional<std::int32_t> rhs{};
        if (readSignedByte(nativeCommandBytes[5]) == 1) {
            const std::int32_t variableType =
                readSignedByte(nativeCommandBytes[6]);
            const std::int32_t variableArgument =
                readSignedBigEndian32(nativeCommandBytes, 7);

            ScriptExpressionVariableInputs currentInputs = inputs_;
            currentInputs.scriptSubstitutionSlots =
                snapshot.scriptSubstitutionSlots;
            rhs = resolveScriptExpressionVariable(
                variableType, variableArgument, currentInputs);
        } else {
            rhs = readSignedBigEndian32(nativeCommandBytes, 7);
        }

        if (!rhs.has_value()) {
            lastError_ =
                ScriptExpressionAction6Error::expression_rhs_unavailable;
            return std::nullopt;
        }

        // Native signed rhs + 1 wraps as a 32-bit word. Common::Random(n)
        // returns zero and consumes no MT output for n <= 0.
        if (operation == 3) {
            const std::int32_t bound = addInt32Wrapping(*rhs, 1);
            if (bound <= 0) {
                rhs = 0;
            } else {
                if (randomHost_ == nullptr) {
                    lastError_ =
                        ScriptExpressionAction6Error::script_rng_host_missing;
                    return std::nullopt;
                }
                const auto output = randomHost_->nextScriptMt19937Output();
                ++rngCalls_;
                if (!output.has_value()) {
                    lastError_ =
                        ScriptExpressionAction6Error::script_rng_output_unavailable;
                    return std::nullopt;
                }
                rhs = static_cast<std::int32_t>(
                    (*output >> 4u) %
                    static_cast<std::uint32_t>(bound));
            }
        }

        // The native destination is an unsigned BE16 index. In the action-6
        // branch, invalid indexes return synchronously without a slot write.
        const std::uint16_t destination = readUnsignedBigEndian16(
            nativeCommandBytes, 2u);
        if (destination >= kNativeScriptSubstitutionSlotCount) {
            return 0;
        }
        lastDestination_ = static_cast<std::size_t>(destination);

        const std::size_t slot = static_cast<std::size_t>(destination);
        std::int32_t nextValue = *rhs;
        switch (operation) {
        case 0:
        case 3:
            // Assignment establishes a previously untouched slot.
            break;
        case 1:
            if (!snapshot.scriptSubstitutionSlots[slot].has_value()) {
                lastError_ =
                    ScriptExpressionAction6Error::destination_value_unknown;
                return std::nullopt;
            }
            nextValue = addInt32Wrapping(
                *snapshot.scriptSubstitutionSlots[slot], *rhs);
            break;
        case 2:
            if (!snapshot.scriptSubstitutionSlots[slot].has_value()) {
                lastError_ =
                    ScriptExpressionAction6Error::destination_value_unknown;
                return std::nullopt;
            }
            nextValue = subtractInt32Wrapping(
                *snapshot.scriptSubstitutionSlots[slot], *rhs);
            break;
        default:
            // Native unsupported operation values leave the array unchanged.
            return 0;
        }

        snapshot.scriptSubstitutionSlots[slot] = nextValue;
        lastWrittenValue_ = nextValue;
        return 0;
    }

private:
    ScriptExpressionVariableInputs inputs_{};
    ScriptCommonRandomHost* randomHost_{nullptr};
    ScriptExpressionAction6Error lastError_{
        ScriptExpressionAction6Error::none};
    std::optional<std::size_t> lastDestination_{};
    std::optional<std::int32_t> lastWrittenValue_{};
    std::size_t rngCalls_{0};
};

} // namespace hills_and_rivers::script
