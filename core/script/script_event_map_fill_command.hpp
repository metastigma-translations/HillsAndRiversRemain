#pragma once

// Portable Script opcode-25 adapter for Scene::Game::mapFill. It mutates only
// the OverrideMapChip presentation-state owner; opcode 27 is a separate path.

#include "../game/override_map_runtime.hpp"
#include "script_event_runtime.hpp"

#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace hills_and_rivers::script {

enum class ScriptMapFillCommandError {
    none,
    wrong_opcode,
    command_too_short,
    scenario_unavailable,
    script_command_cursor_unavailable,
    script_command_cursor_mismatch,
    script_command_cursor_overflow
};

class ScriptMapFillCommandHost final : public ScriptCommandExecutionHost {
public:
    ScriptMapFillCommandHost(
        game::OverrideMapRuntime& runtime,
        std::optional<std::int32_t> scenarioId) noexcept
        : runtime_(runtime), scenarioId_(scenarioId) {}

    [[nodiscard]] ScriptMapFillCommandError lastError() const noexcept {
        return lastError_;
    }

    [[nodiscard]] const std::optional<game::OverrideMapRuntimeResult>&
    lastResult() const noexcept {
        return lastResult_;
    }

    [[nodiscard]] std::optional<std::int32_t> executeCommand(
        std::int32_t,
        std::int32_t commandIndex,
        std::uint8_t opcode,
        const std::vector<std::uint8_t>& nativeCommandBytes,
        ScriptEventRuntimeSnapshot& snapshot) override {
        lastError_ = ScriptMapFillCommandError::none;
        lastResult_.reset();

        if (opcode != 25u || nativeCommandBytes.empty() ||
            nativeCommandBytes[0] != 25u) {
            lastError_ = ScriptMapFillCommandError::wrong_opcode;
            return std::nullopt;
        }
        if (nativeCommandBytes.size() < 4u) {
            lastError_ = ScriptMapFillCommandError::command_too_short;
            return std::nullopt;
        }
        if (!snapshot.queue.commandCursor.has_value()) {
            lastError_ =
                ScriptMapFillCommandError::script_command_cursor_unavailable;
            return std::nullopt;
        }
        if (*snapshot.queue.commandCursor != commandIndex) {
            lastError_ =
                ScriptMapFillCommandError::script_command_cursor_mismatch;
            return std::nullopt;
        }
        if (commandIndex == std::numeric_limits<std::int32_t>::max()) {
            lastError_ =
                ScriptMapFillCommandError::script_command_cursor_overflow;
            return std::nullopt;
        }
        if (!scenarioId_.has_value()) {
            lastError_ = ScriptMapFillCommandError::scenario_unavailable;
            return std::nullopt;
        }

        lastResult_ = runtime_.applyMapFill(
            *scenarioId_, nativeCommandBytes[2], nativeCommandBytes[3]);
        return 0;
    }

private:
    game::OverrideMapRuntime& runtime_;
    std::optional<std::int32_t> scenarioId_{};
    ScriptMapFillCommandError lastError_{ScriptMapFillCommandError::none};
    std::optional<game::OverrideMapRuntimeResult> lastResult_{};
};

} // namespace hills_and_rivers::script
