#pragma once

// Portable Script::expressionScript outer action selector 6 writer.
// The Script-local Common::Rand stream is supplied by the owning Game/save
// adapter; this file never substitutes another RNG source.

#include "script_event_runtime.hpp"

#include <array>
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
        : ownedInputs_(inputs), inputs_(&ownedInputs_), randomHost_(randomHost) {}

    explicit ScriptExpressionAction6CommandHost(
        ScriptExpressionVariableInputs& inputs,
        ScriptCommonRandomHost* randomHost = nullptr) noexcept
        : inputs_(&inputs), randomHost_(randomHost) {}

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

            ScriptExpressionVariableInputs currentInputs = *inputs_;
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
    ScriptExpressionVariableInputs ownedInputs_{};
    const ScriptExpressionVariableInputs* inputs_{nullptr};
    ScriptCommonRandomHost* randomHost_{nullptr};
    ScriptExpressionAction6Error lastError_{
        ScriptExpressionAction6Error::none};
    std::optional<std::size_t> lastDestination_{};
    std::optional<std::int32_t> lastWrittenValue_{};
    std::size_t rngCalls_{0};
};



enum class ScriptExpressionAction5Error {
    none,
    not_handled,
    wrong_opcode,
    command_too_short,
    script_command_cursor_unavailable,
    script_command_cursor_mismatch,
    script_command_cursor_overflow,
    expression_rhs_unavailable,
    current_event_army_unknown,
    current_event_army_out_of_range,
    army_record_unavailable,
    soldier_total_unavailable,
    army_mutation_commit_failed,
    script_rng_host_missing,
    script_rng_output_unavailable,
};

inline constexpr std::int32_t kScriptExpressionStateCount = 4;
inline constexpr std::int32_t kScriptExpressionBaseCount = 100;
inline constexpr std::int32_t kScriptExpressionDirectionCount = 4;

using ScriptExpressionAction5ArmyWords = std::array<std::int32_t, 14>;

class ScriptExpressionAction5RuntimeHost {
public:
    virtual ~ScriptExpressionAction5RuntimeHost() = default;

    [[nodiscard]] virtual std::optional<std::int32_t>
    currentEventArmyIndex() const noexcept = 0;

    [[nodiscard]] virtual std::optional<ScriptExpressionAction5ArmyWords>
    armyRecordRawWords(std::size_t armyIndex) const noexcept = 0;

    [[nodiscard]] virtual std::optional<std::int32_t>
    nativeGetSoldierCount(std::int32_t ownerStateIndex) const noexcept = 0;

    // Commits the selected row. When initializeArmy is true, the adapter must
    // release only that row's source/direction/owner reservation and then run
    // the native partial ArmyInit + matching Game +0xA800 clear. Implementations
    // validate the full operation before changing any owner.
    [[nodiscard]] virtual bool commitArmyMutation(
        std::size_t armyIndex,
        const ScriptExpressionAction5ArmyWords& words,
        bool initializeArmy) noexcept = 0;

    // Refresh all Game-owned expression inputs after a mutation so following
    // commands in the same EventCtrl pass observe the same live owners.
    virtual void refreshExpressionVariableInputs(
        ScriptExpressionVariableInputs& inputs) = 0;
};

class ScriptExpressionAction5CommandHost final
    : public ScriptCommandExecutionHost {
public:
    explicit ScriptExpressionAction5CommandHost(
        ScriptExpressionVariableInputs& inputs,
        ScriptExpressionAction5RuntimeHost& runtimeHost,
        ScriptCommonRandomHost* randomHost = nullptr) noexcept
        : inputs_(inputs), runtimeHost_(runtimeHost), randomHost_(randomHost) {}

    [[nodiscard]] static bool handlesCommand(
        std::uint8_t opcode,
        const std::vector<std::uint8_t>& nativeCommandBytes) noexcept {
        if (opcode != 3u || nativeCommandBytes.empty() ||
            nativeCommandBytes[0] != 3u) {
            return false;
        }
        // A truncated opcode-3 string is routed here for an explicit error.
        if (nativeCommandBytes.size() < 2u) return true;
        return script_expression_action6_detail::readSignedByte(
                   nativeCommandBytes[1]) == 5;
    }

    [[nodiscard]] ScriptExpressionAction5Error lastError() const noexcept {
        return lastError_;
    }

    [[nodiscard]] std::optional<std::size_t> lastUpdatedArmyIndex() const noexcept {
        return lastUpdatedArmyIndex_;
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

        lastError_ = ScriptExpressionAction5Error::none;
        lastUpdatedArmyIndex_.reset();
        rngCalls_ = 0;

        if (opcode != 3u || nativeCommandBytes.empty() ||
            nativeCommandBytes[0] != 3u) {
            lastError_ = ScriptExpressionAction5Error::wrong_opcode;
            return std::nullopt;
        }
        if (nativeCommandBytes.size() < 2u) {
            lastError_ = ScriptExpressionAction5Error::command_too_short;
            return std::nullopt;
        }
        if (readSignedByte(nativeCommandBytes[1]) != 5) {
            lastError_ = ScriptExpressionAction5Error::not_handled;
            return std::nullopt;
        }
        if (nativeCommandBytes.size() < 11u) {
            lastError_ = ScriptExpressionAction5Error::command_too_short;
            return std::nullopt;
        }
        if (!snapshot.queue.commandCursor.has_value()) {
            lastError_ =
                ScriptExpressionAction5Error::script_command_cursor_unavailable;
            return std::nullopt;
        }
        if (*snapshot.queue.commandCursor != commandIndex) {
            lastError_ =
                ScriptExpressionAction5Error::script_command_cursor_mismatch;
            return std::nullopt;
        }
        if (commandIndex == std::numeric_limits<std::int32_t>::max()) {
            lastError_ =
                ScriptExpressionAction5Error::script_command_cursor_overflow;
            return std::nullopt;
        }

        // expressionScript obtains the RHS (and consumes its RNG prelude) before
        // dispatching the outer selector/subselector. Even route reversal does
        // not bypass expression evaluation or a requested operation-3 draw.
        const std::int32_t subselector = readUnsignedBigEndian16(
            nativeCommandBytes, 2u);
        const std::int32_t operation = readSignedByte(nativeCommandBytes[4]);
        std::optional<std::int32_t> rhs{};
        if (readSignedByte(nativeCommandBytes[5]) == 1) {
            runtimeHost_.refreshExpressionVariableInputs(inputs_);
            const std::int32_t variableType =
                readSignedByte(nativeCommandBytes[6]);
            const std::int32_t variableArgument =
                readSignedBigEndian32(nativeCommandBytes, 7);
            rhs = resolveScriptExpressionVariable(
                variableType, variableArgument, inputs_);
        } else {
            rhs = readSignedBigEndian32(nativeCommandBytes, 7);
        }
        if (!rhs.has_value()) {
            lastError_ = ScriptExpressionAction5Error::expression_rhs_unavailable;
            return std::nullopt;
        }

        if (operation == 3) {
            const std::int32_t bound = addInt32Wrapping(*rhs, 1);
            if (bound <= 0) {
                rhs = 0;
            } else {
                if (randomHost_ == nullptr) {
                    lastError_ = ScriptExpressionAction5Error::script_rng_host_missing;
                    return std::nullopt;
                }
                const auto output = randomHost_->nextScriptMt19937Output();
                ++rngCalls_;
                if (!output.has_value()) {
                    lastError_ =
                        ScriptExpressionAction5Error::script_rng_output_unavailable;
                    return std::nullopt;
                }
                rhs = static_cast<std::int32_t>(
                    (*output >> 4u) % static_cast<std::uint32_t>(bound));
            }
        }

        const auto currentIndex = runtimeHost_.currentEventArmyIndex();
        if (!currentIndex.has_value()) {
            lastError_ = ScriptExpressionAction5Error::current_event_army_unknown;
            return std::nullopt;
        }
        // Native hasEventArmy() returns false only for the exact -1 sentinel.
        if (*currentIndex == -1) return 0;
        if (*currentIndex < 0 ||
            *currentIndex >=
                static_cast<std::int32_t>(kNativeExpressionEventArmyRecordCount)) {
            lastError_ = ScriptExpressionAction5Error::current_event_army_out_of_range;
            return std::nullopt;
        }

        // The native switch has only these three selected-row operations.
        if (subselector < 0 || subselector > 2) return 0;

        const std::size_t armyIndex = static_cast<std::size_t>(*currentIndex);
        auto words = runtimeHost_.armyRecordRawWords(armyIndex);
        if (!words.has_value()) {
            lastError_ = ScriptExpressionAction5Error::army_record_unavailable;
            return std::nullopt;
        }

        if (subselector == 0) {
            std::int32_t nextOwner = (*words)[0];
            switch (operation) {
            case 0:
            case 3:
                nextOwner = *rhs > 3 ? 3 : *rhs;
                break;
            case 1:
                nextOwner = addInt32Wrapping(nextOwner, *rhs);
                if (nextOwner > 3) nextOwner = 3;
                break;
            case 2:
                nextOwner = subtractInt32Wrapping(nextOwner, *rhs);
                if (nextOwner < 0) nextOwner = 0;
                break;
            default:
                return 0;
            }
            (*words)[0] = nextOwner;
        } else if (subselector == 1) {
            std::int32_t nextSoldiers = (*words)[2];
            switch (operation) {
            case 0:
            case 3:
                nextSoldiers = *rhs;
                break;
            case 1:
                nextSoldiers = addInt32Wrapping(nextSoldiers, *rhs);
                if (nextSoldiers > 999) nextSoldiers = 999;
                break;
            case 2:
                nextSoldiers = subtractInt32Wrapping(nextSoldiers, *rhs);
                break;
            default:
                return 0;
            }

            // Game::GetSoldier is evaluated after storing the selected row.
            // Reconstruct that native total from the owned pre-write total and
            // the selected row delta; GetSoldier(-1)/invalid owner deliberately
            // excludes ARMY_DATA and therefore receives no row delta.
            const std::int32_t owner = (*words)[0];
            const auto oldTotal = runtimeHost_.nativeGetSoldierCount(owner);
            if (!oldTotal.has_value()) {
                lastError_ = ScriptExpressionAction5Error::soldier_total_unavailable;
                return std::nullopt;
            }
            std::int32_t totalAfterWrite = *oldTotal;
            if (owner >= 0 &&
                owner < kScriptExpressionStateCount) {
                totalAfterWrite = addInt32Wrapping(
                    totalAfterWrite,
                    subtractInt32Wrapping(nextSoldiers, (*words)[2]));
            }
            if (totalAfterWrite >= 1000) {
                nextSoldiers = subtractInt32Wrapping(
                    nextSoldiers,
                    subtractInt32Wrapping(totalAfterWrite, 999));
            }
            (*words)[2] = nextSoldiers;

            const bool initializeArmy = nextSoldiers <= 0;
            if (initializeArmy) {
                // ArmyInit follows reservation release. Refuse to commit when
                // the route key cannot be represented by the native bit owner.
                if ((*words)[0] < 0 ||
                    (*words)[0] >= kScriptExpressionStateCount ||
                    (*words)[3] < 0 ||
                    (*words)[3] >= kScriptExpressionBaseCount ||
                    (*words)[4] < 0 ||
                    (*words)[4] >= kScriptExpressionDirectionCount) {
                    lastError_ = ScriptExpressionAction5Error::army_mutation_commit_failed;
                    return std::nullopt;
                }
            }

            if (!runtimeHost_.commitArmyMutation(
                    armyIndex, *words, initializeArmy)) {
                lastError_ = ScriptExpressionAction5Error::army_mutation_commit_failed;
                return std::nullopt;
            }
            lastUpdatedArmyIndex_ = armyIndex;
            runtimeHost_.refreshExpressionVariableInputs(inputs_);
            return 0;
        } else {
            // Turn the army around. Keep the unmentioned raw words exactly as
            // they were, including event/visual/progress metadata.
            const std::int32_t oldSource = (*words)[3];
            const std::int32_t oldDirection = (*words)[4];
            const std::int32_t oldTarget = (*words)[5];
            const std::int32_t oldChain = (*words)[6];
            const std::int32_t oldProgress = (*words)[7];
            const std::int32_t oldLimit = (*words)[8];
            (*words)[1] = -1;
            (*words)[3] = oldTarget;
            (*words)[4] = oldChain;
            (*words)[5] = oldSource;
            (*words)[6] = oldDirection;
            (*words)[7] = subtractInt32Wrapping(oldLimit, oldProgress);
        }

        if (!runtimeHost_.commitArmyMutation(armyIndex, *words, false)) {
            lastError_ = ScriptExpressionAction5Error::army_mutation_commit_failed;
            return std::nullopt;
        }
        lastUpdatedArmyIndex_ = armyIndex;
        runtimeHost_.refreshExpressionVariableInputs(inputs_);
        return 0;
    }

private:
    ScriptExpressionVariableInputs& inputs_;
    ScriptExpressionAction5RuntimeHost& runtimeHost_;
    ScriptCommonRandomHost* randomHost_{nullptr};
    ScriptExpressionAction5Error lastError_{ScriptExpressionAction5Error::none};
    std::optional<std::size_t> lastUpdatedArmyIndex_{};
    std::size_t rngCalls_{0};
};



enum class ScriptExpressionAction3Error {
    none,
    not_handled,
    wrong_opcode,
    command_too_short,
    script_command_cursor_unavailable,
    script_command_cursor_mismatch,
    script_command_cursor_overflow,
    expression_rhs_unavailable,
    invalid_state_index,
    state_team_index_unavailable,
    betray_runtime_unavailable,
    script_rng_host_missing,
    script_rng_output_unavailable,
};

class ScriptExpressionAction3RuntimeHost {
public:
    virtual ~ScriptExpressionAction3RuntimeHost() = default;

    // Applies the complete selector-3/Betray projection, including the
    // selector's final STATE_DATA +0x00 write. expectedOldTeam makes the host
    // reject a stale expression snapshot rather than applying a stale branch.
    [[nodiscard]] virtual bool applyExpressionSelector3(
        std::int32_t stateIndex,
        std::int32_t expectedOldTeam,
        std::int32_t newTeam) noexcept = 0;

    virtual void refreshExpressionVariableInputs(
        ScriptExpressionVariableInputs& inputs) = 0;
};

class ScriptExpressionAction3CommandHost final
    : public ScriptCommandExecutionHost {
public:
    explicit ScriptExpressionAction3CommandHost(
        ScriptExpressionVariableInputs& inputs,
        ScriptExpressionAction3RuntimeHost& runtimeHost,
        ScriptCommonRandomHost* randomHost = nullptr) noexcept
        : inputs_(inputs), runtimeHost_(runtimeHost), randomHost_(randomHost) {}

    [[nodiscard]] static bool handlesCommand(
        std::uint8_t opcode,
        const std::vector<std::uint8_t>& nativeCommandBytes) noexcept {
        if (opcode != 3u || nativeCommandBytes.size() < 2u ||
            nativeCommandBytes[0] != 3u) {
            return false;
        }
        return script_expression_action6_detail::readSignedByte(
                   nativeCommandBytes[1]) == 3;
    }

    [[nodiscard]] ScriptExpressionAction3Error lastError() const noexcept {
        return lastError_;
    }

    [[nodiscard]] std::optional<std::int32_t> lastStateIndex() const noexcept {
        return lastStateIndex_;
    }

    [[nodiscard]] std::optional<std::int32_t> lastOldTeamIndex() const noexcept {
        return lastOldTeamIndex_;
    }

    [[nodiscard]] std::optional<std::int32_t> lastWrittenValue() const noexcept {
        return lastWrittenValue_;
    }

    [[nodiscard]] bool lastBetrayFuncCalled() const noexcept {
        return lastBetrayFuncCalled_;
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

        lastError_ = ScriptExpressionAction3Error::none;
        lastStateIndex_.reset();
        lastOldTeamIndex_.reset();
        lastWrittenValue_.reset();
        lastBetrayFuncCalled_ = false;
        rngCalls_ = 0;

        if (opcode != 3u || nativeCommandBytes.empty() ||
            nativeCommandBytes[0] != 3u) {
            lastError_ = ScriptExpressionAction3Error::wrong_opcode;
            return std::nullopt;
        }
        if (nativeCommandBytes.size() < 2u) {
            lastError_ = ScriptExpressionAction3Error::command_too_short;
            return std::nullopt;
        }
        if (readSignedByte(nativeCommandBytes[1]) != 3) {
            lastError_ = ScriptExpressionAction3Error::not_handled;
            return std::nullopt;
        }
        if (nativeCommandBytes.size() < 11u) {
            lastError_ = ScriptExpressionAction3Error::command_too_short;
            return std::nullopt;
        }
        if (!snapshot.queue.commandCursor.has_value()) {
            lastError_ =
                ScriptExpressionAction3Error::script_command_cursor_unavailable;
            return std::nullopt;
        }
        if (*snapshot.queue.commandCursor != commandIndex) {
            lastError_ =
                ScriptExpressionAction3Error::script_command_cursor_mismatch;
            return std::nullopt;
        }
        if (commandIndex == std::numeric_limits<std::int32_t>::max()) {
            lastError_ =
                ScriptExpressionAction3Error::script_command_cursor_overflow;
            return std::nullopt;
        }

        // expressionScript resolves RHS and consumes its common operation-3
        // Script-local RNG prelude before dispatching the outer selector.
        const std::int32_t stateIndex = static_cast<std::int32_t>(
            readUnsignedBigEndian16(nativeCommandBytes, 2u));
        const std::int32_t operation = readSignedByte(nativeCommandBytes[4]);
        std::optional<std::int32_t> rhs{};
        if (readSignedByte(nativeCommandBytes[5]) == 1) {
            runtimeHost_.refreshExpressionVariableInputs(inputs_);
            const std::int32_t variableType =
                readSignedByte(nativeCommandBytes[6]);
            const std::int32_t variableArgument =
                readSignedBigEndian32(nativeCommandBytes, 7);
            rhs = resolveScriptExpressionVariable(
                variableType, variableArgument, inputs_);
        } else {
            rhs = readSignedBigEndian32(nativeCommandBytes, 7);
        }
        if (!rhs.has_value()) {
            lastError_ =
                ScriptExpressionAction3Error::expression_rhs_unavailable;
            return std::nullopt;
        }

        if (operation == 3) {
            const std::int32_t bound = addInt32Wrapping(*rhs, 1);
            if (bound <= 0) {
                rhs = 0;
            } else {
                if (randomHost_ == nullptr) {
                    lastError_ =
                        ScriptExpressionAction3Error::script_rng_host_missing;
                    return std::nullopt;
                }
                const auto output = randomHost_->nextScriptMt19937Output();
                ++rngCalls_;
                if (!output.has_value()) {
                    lastError_ =
                        ScriptExpressionAction3Error::script_rng_output_unavailable;
                    return std::nullopt;
                }
                rhs = static_cast<std::int32_t>(
                    (*output >> 4u) % static_cast<std::uint32_t>(bound));
            }
        }

        // The native selector compares RHS as unsigned and accepts 0..3 only.
        // Invalid RHS values are synchronous no-ops after expression/RNG work.
        if (*rhs < 0 || *rhs > 3) return 0;

        // Native indexes boost::array<STATE_DATA,4> directly. Reject invalid
        // indexes safely rather than reproducing an out-of-bounds array access.
        if (stateIndex < 0 || stateIndex >= 4) {
            lastError_ = ScriptExpressionAction3Error::invalid_state_index;
            return std::nullopt;
        }

        auto oldTeam = inputs_.teamIndexByState[
            static_cast<std::size_t>(stateIndex)];
        if (!oldTeam.has_value()) {
            runtimeHost_.refreshExpressionVariableInputs(inputs_);
            oldTeam = inputs_.teamIndexByState[
                static_cast<std::size_t>(stateIndex)];
        }
        if (!oldTeam.has_value()) {
            lastError_ =
                ScriptExpressionAction3Error::state_team_index_unavailable;
            return std::nullopt;
        }

        // BetrayFunc is conditional. The host is still called for the
        // equal-value case so the selector's final store remains represented.
        const bool changed = *oldTeam != *rhs;
        if (!runtimeHost_.applyExpressionSelector3(
                stateIndex, *oldTeam, *rhs)) {
            lastError_ =
                ScriptExpressionAction3Error::betray_runtime_unavailable;
            return std::nullopt;
        }

        lastStateIndex_ = stateIndex;
        lastOldTeamIndex_ = *oldTeam;
        lastWrittenValue_ = *rhs;
        lastBetrayFuncCalled_ = changed;
        runtimeHost_.refreshExpressionVariableInputs(inputs_);
        return 0;
    }

private:
    ScriptExpressionVariableInputs& inputs_;
    ScriptExpressionAction3RuntimeHost& runtimeHost_;
    ScriptCommonRandomHost* randomHost_{nullptr};
    ScriptExpressionAction3Error lastError_{ScriptExpressionAction3Error::none};
    std::optional<std::int32_t> lastStateIndex_{};
    std::optional<std::int32_t> lastOldTeamIndex_{};
    std::optional<std::int32_t> lastWrittenValue_{};
    bool lastBetrayFuncCalled_{false};
    std::size_t rngCalls_{0};
};

enum class ScriptExpressionAction4Error {
    none,
    not_handled,
    wrong_opcode,
    command_too_short,
    script_command_cursor_unavailable,
    script_command_cursor_mismatch,
    script_command_cursor_overflow,
    expression_rhs_unavailable,
    invalid_state_index,
    state_data_unavailable,
    script_rng_host_missing,
    script_rng_output_unavailable,
};

class ScriptExpressionAction4RuntimeHost {
public:
    virtual ~ScriptExpressionAction4RuntimeHost() = default;

    [[nodiscard]] virtual bool setStateGeneralIndex(
        std::int32_t stateIndex, std::int32_t value) noexcept = 0;

    virtual void refreshExpressionVariableInputs(
        ScriptExpressionVariableInputs& inputs) = 0;
};

class ScriptExpressionAction4CommandHost final
    : public ScriptCommandExecutionHost {
public:
    explicit ScriptExpressionAction4CommandHost(
        ScriptExpressionVariableInputs& inputs,
        ScriptExpressionAction4RuntimeHost& runtimeHost,
        ScriptCommonRandomHost* randomHost = nullptr) noexcept
        : inputs_(inputs), runtimeHost_(runtimeHost), randomHost_(randomHost) {}

    [[nodiscard]] static bool handlesCommand(
        std::uint8_t opcode,
        const std::vector<std::uint8_t>& nativeCommandBytes) noexcept {
        if (opcode != 3u || nativeCommandBytes.size() < 2u ||
            nativeCommandBytes[0] != 3u) {
            return false;
        }
        return script_expression_action6_detail::readSignedByte(
                   nativeCommandBytes[1]) == 4;
    }

    [[nodiscard]] ScriptExpressionAction4Error lastError() const noexcept {
        return lastError_;
    }

    [[nodiscard]] std::optional<std::int32_t> lastStateIndex() const noexcept {
        return lastStateIndex_;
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

        lastError_ = ScriptExpressionAction4Error::none;
        lastStateIndex_.reset();
        lastWrittenValue_.reset();
        rngCalls_ = 0;

        if (opcode != 3u || nativeCommandBytes.empty() ||
            nativeCommandBytes[0] != 3u) {
            lastError_ = ScriptExpressionAction4Error::wrong_opcode;
            return std::nullopt;
        }
        if (nativeCommandBytes.size() < 2u) {
            lastError_ = ScriptExpressionAction4Error::command_too_short;
            return std::nullopt;
        }
        if (readSignedByte(nativeCommandBytes[1]) != 4) {
            lastError_ = ScriptExpressionAction4Error::not_handled;
            return std::nullopt;
        }
        if (nativeCommandBytes.size() < 11u) {
            lastError_ = ScriptExpressionAction4Error::command_too_short;
            return std::nullopt;
        }
        if (!snapshot.queue.commandCursor.has_value()) {
            lastError_ =
                ScriptExpressionAction4Error::script_command_cursor_unavailable;
            return std::nullopt;
        }
        if (*snapshot.queue.commandCursor != commandIndex) {
            lastError_ =
                ScriptExpressionAction4Error::script_command_cursor_mismatch;
            return std::nullopt;
        }
        if (commandIndex == std::numeric_limits<std::int32_t>::max()) {
            lastError_ =
                ScriptExpressionAction4Error::script_command_cursor_overflow;
            return std::nullopt;
        }

        // expressionScript resolves RHS and performs its common operation-3
        // RNG prelude before it dispatches the outer action selector.
        const std::int32_t stateIndex = static_cast<std::int32_t>(
            readUnsignedBigEndian16(nativeCommandBytes, 2u));
        const std::int32_t operation = readSignedByte(nativeCommandBytes[4]);
        std::optional<std::int32_t> rhs{};
        if (readSignedByte(nativeCommandBytes[5]) == 1) {
            runtimeHost_.refreshExpressionVariableInputs(inputs_);
            const std::int32_t variableType =
                readSignedByte(nativeCommandBytes[6]);
            const std::int32_t variableArgument =
                readSignedBigEndian32(nativeCommandBytes, 7);
            rhs = resolveScriptExpressionVariable(
                variableType, variableArgument, inputs_);
        } else {
            rhs = readSignedBigEndian32(nativeCommandBytes, 7);
        }
        if (!rhs.has_value()) {
            lastError_ =
                ScriptExpressionAction4Error::expression_rhs_unavailable;
            return std::nullopt;
        }

        if (operation == 3) {
            const std::int32_t bound = addInt32Wrapping(*rhs, 1);
            if (bound <= 0) {
                rhs = 0;
            } else {
                if (randomHost_ == nullptr) {
                    lastError_ =
                        ScriptExpressionAction4Error::script_rng_host_missing;
                    return std::nullopt;
                }
                const auto output = randomHost_->nextScriptMt19937Output();
                ++rngCalls_;
                if (!output.has_value()) {
                    lastError_ =
                        ScriptExpressionAction4Error::script_rng_output_unavailable;
                    return std::nullopt;
                }
                rhs = static_cast<std::int32_t>(
                    (*output >> 4u) % static_cast<std::uint32_t>(bound));
            }
        }

        // Native cmp/bhi accepts only unsigned RHS values 0..11. All other
        // values are synchronous no-ops after RHS/RNG evaluation.
        if (*rhs < 0 || *rhs > 11) return 0;
        // The native boost::array<STATE_DATA,4> access is unchecked. Never
        // emulate an invalid index with an out-of-bounds portable memory access.
        if (stateIndex < 0 || stateIndex >= 4) {
            lastError_ = ScriptExpressionAction4Error::invalid_state_index;
            return std::nullopt;
        }

        if (!runtimeHost_.setStateGeneralIndex(stateIndex, *rhs)) {
            lastError_ = ScriptExpressionAction4Error::state_data_unavailable;
            return std::nullopt;
        }
        lastStateIndex_ = stateIndex;
        lastWrittenValue_ = *rhs;
        runtimeHost_.refreshExpressionVariableInputs(inputs_);
        return 0;
    }

private:
    ScriptExpressionVariableInputs& inputs_;
    ScriptExpressionAction4RuntimeHost& runtimeHost_;
    ScriptCommonRandomHost* randomHost_{nullptr};
    ScriptExpressionAction4Error lastError_{ScriptExpressionAction4Error::none};
    std::optional<std::int32_t> lastStateIndex_{};
    std::optional<std::int32_t> lastWrittenValue_{};
    std::size_t rngCalls_{0};
};


} // namespace hills_and_rivers::script
