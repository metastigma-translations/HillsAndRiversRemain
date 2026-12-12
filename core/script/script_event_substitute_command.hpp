#pragma once

// Portable Script::substituteScript(opcode 5) command adapter.
// All source values are explicit optional projections of the current
// BASE_DATA / STATE_DATA / ARMY_DATA and Sally-mode owners.

#include "script_event_runtime.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace hills_and_rivers::script {

inline constexpr std::size_t kScriptSubstituteBaseCount = 100;
inline constexpr std::size_t kScriptSubstituteArmyCount = 30;
inline constexpr std::size_t kScriptSubstituteSoldierSlotCount = 5;

struct ScriptSubstituteInputs {
    std::array<
        std::array<std::optional<std::int32_t>, kScriptSubstituteSoldierSlotCount>,
        kScriptSubstituteBaseCount> baseSoldierCounts{};
    std::array<std::optional<std::int32_t>, kScriptSubstituteBaseCount>
        baseOwnerStateIndices{};
    std::array<std::optional<std::int32_t>, 4> stateTeamIndices{};
    std::optional<std::int32_t> activeStateIndex{};      // Game +0xA7E8
    std::optional<std::int32_t> selectedBaseIndex{};    // Game +0xA620
    std::optional<std::uint8_t> sallyModeFlag{};         // Game +0xA698
    std::optional<std::int32_t> provisionalArmyIndex{};  // Game +0xABB8
    std::array<std::optional<std::int32_t>, kScriptSubstituteArmyCount>
        armySoldierCounts{};
};

enum class ScriptSubstituteCommandError {
    none,
    wrong_opcode,
    command_too_short,
    script_command_cursor_unavailable,
    script_command_cursor_mismatch,
    script_command_cursor_overflow,
    base_index_out_of_range,
    base_soldier_value_unavailable,
    invalid_soldier_selector,
    active_state_index_unavailable,
    sally_predicate_input_unavailable,
    provisional_army_index_unavailable,
    provisional_army_index_out_of_range,
    provisional_army_record_unavailable,
};

namespace script_substitute_detail {

[[nodiscard]] inline std::int32_t readSignedByte(
    std::uint8_t value) noexcept {
    return value < 0x80u
        ? static_cast<std::int32_t>(value)
        : static_cast<std::int32_t>(value) - 0x100;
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

enum class SallyPredicateResult {
    false_result,
    true_result,
    unknown
};

// Tri-state implementation of Game::IsSallyBase(baseIndex), preserving the
// native short-circuit order: Sally mode, valid owner, team equality, selected base.
[[nodiscard]] inline SallyPredicateResult evaluateIsSallyBase(
    const ScriptSubstituteInputs& inputs,
    std::int32_t baseIndex) noexcept {
    if (!inputs.sallyModeFlag.has_value()) {
        return SallyPredicateResult::unknown;
    }
    if (*inputs.sallyModeFlag == 0u) {
        return SallyPredicateResult::false_result;
    }

    const auto& baseOwner = inputs.baseOwnerStateIndices[
        static_cast<std::size_t>(baseIndex)];
    if (!baseOwner.has_value()) {
        return SallyPredicateResult::unknown;
    }
    if (*baseOwner == -1) {
        return SallyPredicateResult::false_result;
    }

    // Native IsSallyBase indexes the active state's STATE_DATA first, then
    // the base owner's STATE_DATA. It compares team indexes before reading
    // Game +0xA620, so selected-base absence/mismatch cannot mask an earlier
    // unavailable team input.
    if (!inputs.activeStateIndex.has_value() ||
        *inputs.activeStateIndex < 0 ||
        *inputs.activeStateIndex >= 4 ||
        *baseOwner < 0 || *baseOwner >= 4) {
        return SallyPredicateResult::unknown;
    }

    const auto activeTeam =
        inputs.stateTeamIndices[static_cast<std::size_t>(*inputs.activeStateIndex)];
    if (!activeTeam.has_value()) {
        return SallyPredicateResult::unknown;
    }
    const auto ownerTeam =
        inputs.stateTeamIndices[static_cast<std::size_t>(*baseOwner)];
    if (!ownerTeam.has_value()) {
        return SallyPredicateResult::unknown;
    }
    if (*activeTeam != *ownerTeam) {
        return SallyPredicateResult::false_result;
    }

    if (!inputs.selectedBaseIndex.has_value()) {
        return SallyPredicateResult::unknown;
    }
    return *inputs.selectedBaseIndex == baseIndex
        ? SallyPredicateResult::true_result
        : SallyPredicateResult::false_result;
}

} // namespace script_substitute_detail

class ScriptSubstituteCommandHost final : public ScriptCommandExecutionHost {
public:
    explicit ScriptSubstituteCommandHost(
        const ScriptSubstituteInputs& inputs) noexcept
        : inputs_(inputs) {}

    [[nodiscard]] static bool handlesCommand(
        std::uint8_t opcode,
        const std::vector<std::uint8_t>& nativeCommandBytes) noexcept {
        return opcode == 5u && !nativeCommandBytes.empty() &&
               nativeCommandBytes[0] == 5u;
    }

    [[nodiscard]] ScriptSubstituteCommandError lastError() const noexcept {
        return lastError_;
    }

    [[nodiscard]] std::optional<std::size_t> lastDestination() const noexcept {
        return lastDestination_;
    }

    [[nodiscard]] std::optional<std::int32_t> lastWrittenValue() const noexcept {
        return lastWrittenValue_;
    }

    [[nodiscard]] bool lastSallyPredicateWasEvaluated() const noexcept {
        return lastSallyPredicateWasEvaluated_;
    }

    [[nodiscard]] std::optional<bool> lastSallyPredicate() const noexcept {
        return lastSallyPredicate_;
    }

    [[nodiscard]] std::optional<std::int32_t> executeCommand(
        std::int32_t,
        std::int32_t commandIndex,
        std::uint8_t opcode,
        const std::vector<std::uint8_t>& nativeCommandBytes,
        ScriptEventRuntimeSnapshot& snapshot) override {
        using namespace script_substitute_detail;

        lastError_ = ScriptSubstituteCommandError::none;
        lastDestination_.reset();
        lastWrittenValue_.reset();
        lastSallyPredicateWasEvaluated_ = false;
        lastSallyPredicate_.reset();

        if (opcode != 5u || nativeCommandBytes.empty() ||
            nativeCommandBytes[0] != 5u) {
            lastError_ = ScriptSubstituteCommandError::wrong_opcode;
            return std::nullopt;
        }
        if (nativeCommandBytes.size() < 4u) {
            lastError_ = ScriptSubstituteCommandError::command_too_short;
            return std::nullopt;
        }
        if (!snapshot.queue.commandCursor.has_value()) {
            lastError_ =
                ScriptSubstituteCommandError::script_command_cursor_unavailable;
            return std::nullopt;
        }
        if (*snapshot.queue.commandCursor != commandIndex) {
            lastError_ =
                ScriptSubstituteCommandError::script_command_cursor_mismatch;
            return std::nullopt;
        }
        if (commandIndex == std::numeric_limits<std::int32_t>::max()) {
            lastError_ = ScriptSubstituteCommandError::script_command_cursor_overflow;
            return std::nullopt;
        }

        // Native checks the destination before touching BASE_DATA. The command
        // string is four bytes; +4 is not read by substituteScript().
        const std::uint8_t destination = nativeCommandBytes[3];
        if (destination > 19u) {
            return 0;
        }
        lastDestination_ = static_cast<std::size_t>(destination);

        const std::size_t baseIndex =
            static_cast<std::size_t>(nativeCommandBytes[1]);
        if (baseIndex >= kScriptSubstituteBaseCount) {
            lastError_ = ScriptSubstituteCommandError::base_index_out_of_range;
            return std::nullopt;
        }

        const std::int32_t soldierSelector =
            readSignedByte(nativeCommandBytes[2]);
        std::int32_t baseSoldierValue = 0;
        bool shouldCheckSally = false;

        if (soldierSelector == -1) {
            // Native neutral selector reads BASE_DATA +0x18 and skips Sally.
            const auto neutral =
                inputs_.baseSoldierCounts[baseIndex][4];
            if (!neutral.has_value()) {
                lastError_ =
                    ScriptSubstituteCommandError::base_soldier_value_unavailable;
                return std::nullopt;
            }
            baseSoldierValue = *neutral;
        } else if (soldierSelector >= 0 && soldierSelector <= 3) {
            const auto soldier =
                inputs_.baseSoldierCounts[baseIndex][
                    static_cast<std::size_t>(soldierSelector)];
            if (!soldier.has_value()) {
                lastError_ =
                    ScriptSubstituteCommandError::base_soldier_value_unavailable;
                return std::nullopt;
            }
            baseSoldierValue = *soldier;

            // Other selectors enter the Sally branch only when equal to the
            // Game's active STATE_DATA index.
            if (inputs_.activeStateIndex.has_value()) {
                shouldCheckSally =
                    soldierSelector == *inputs_.activeStateIndex;
            } else if (inputs_.sallyModeFlag.has_value() &&
                       *inputs_.sallyModeFlag == 0u) {
                shouldCheckSally = false;
            } else {
                lastError_ =
                    ScriptSubstituteCommandError::active_state_index_unavailable;
                return std::nullopt;
            }
        } else if (soldierSelector == 4) {
            // Selector 4 sums every signed soldier slot and always checks Sally.
            for (std::size_t slot = 0;
                 slot < kScriptSubstituteSoldierSlotCount;
                 ++slot) {
                const auto soldier =
                    inputs_.baseSoldierCounts[baseIndex][slot];
                if (!soldier.has_value()) {
                    lastError_ =
                        ScriptSubstituteCommandError::base_soldier_value_unavailable;
                    return std::nullopt;
                }
                baseSoldierValue = addInt32Wrapping(baseSoldierValue, *soldier);
            }
            shouldCheckSally = true;
        } else {
            // Other signed selectors would address outside the five-word
            // portable record; do not reproduce the native out-of-record read.
            lastError_ = ScriptSubstituteCommandError::invalid_soldier_selector;
            return std::nullopt;
        }

        std::int32_t resultValue = baseSoldierValue;
        if (shouldCheckSally) {
            lastSallyPredicateWasEvaluated_ = true;
            const SallyPredicateResult sally =
                evaluateIsSallyBase(inputs_, static_cast<std::int32_t>(baseIndex));
            if (sally == SallyPredicateResult::unknown) {
                lastError_ =
                    ScriptSubstituteCommandError::sally_predicate_input_unavailable;
                return std::nullopt;
            }
            lastSallyPredicate_ =
                sally == SallyPredicateResult::true_result;
            if (sally == SallyPredicateResult::true_result) {
                if (!inputs_.provisionalArmyIndex.has_value()) {
                    lastError_ =
                        ScriptSubstituteCommandError::provisional_army_index_unavailable;
                    return std::nullopt;
                }
                const std::int32_t armyIndex = *inputs_.provisionalArmyIndex;
                if (armyIndex < 0 ||
                    armyIndex >= static_cast<std::int32_t>(
                        kScriptSubstituteArmyCount)) {
                    lastError_ =
                        ScriptSubstituteCommandError::provisional_army_index_out_of_range;
                    return std::nullopt;
                }
                const auto armySoldiers =
                    inputs_.armySoldierCounts[static_cast<std::size_t>(armyIndex)];
                if (!armySoldiers.has_value()) {
                    lastError_ =
                        ScriptSubstituteCommandError::provisional_army_record_unavailable;
                    return std::nullopt;
                }
                resultValue = addInt32Wrapping(resultValue, *armySoldiers);
            }
        }

        snapshot.scriptSubstitutionSlots[
            static_cast<std::size_t>(destination)] = resultValue;
        lastWrittenValue_ = resultValue;
        return 0;
    }

private:
    ScriptSubstituteInputs inputs_{};
    ScriptSubstituteCommandError lastError_{
        ScriptSubstituteCommandError::none};
    std::optional<std::size_t> lastDestination_{};
    std::optional<std::int32_t> lastWrittenValue_{};
    bool lastSallyPredicateWasEvaluated_{false};
    std::optional<bool> lastSallyPredicate_{};
};

} // namespace hills_and_rivers::script
