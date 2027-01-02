#pragma once

#include "script_event_runtime.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace hills_and_rivers::script {

[[nodiscard]] inline std::int32_t readScriptSignedBigEndian16(
    const std::vector<std::uint8_t>& bytes,
    std::size_t offset) noexcept {
    const std::int32_t value =
        (static_cast<std::int32_t>(bytes[offset]) << 8) |
        static_cast<std::int32_t>(bytes[offset + 1u]);
    return value >= 0x8000 ? value - 0x10000 : value;
}

// Native yesNoScript reads cmd[1..2] into Script +0x73C and cmd[3..4]
// into +0x740. SelectFunc's pointer arithmetic means choice 1 consumes +0x73C
// while choice 0 consumes +0x740.
[[nodiscard]] inline std::optional<ScriptYesNoBranchTargets>
decodeScriptYesNoBranchTargets(
    const std::vector<std::uint8_t>& nativeCommandBytes) noexcept {
    if (nativeCommandBytes.size() < 5u ||
        nativeCommandBytes[0] != 36u) {
        return std::nullopt;
    }

    return ScriptYesNoBranchTargets{
        readScriptSignedBigEndian16(nativeCommandBytes, 3u),
        readScriptSignedBigEndian16(nativeCommandBytes, 1u)
    };
}

enum class ScriptYesNoChoiceStatus {
    selected,
    invalid_choice,
    not_waiting_for_choice,
    branch_targets_unavailable,
    active_event_unavailable,
    branch_target_out_of_range
};

struct ScriptYesNoChoiceResult {
    ScriptYesNoChoiceStatus status{ScriptYesNoChoiceStatus::not_waiting_for_choice};
    std::int32_t selection{-1};
    std::int32_t branchTarget{-1};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ScriptYesNoChoiceStatus::selected;
    }
};

// Applies the branch-selection result that the native SelectFunc writes to
// Script +0x10C and clears Script +0x110. The SDL UI supplies only the numeric
// 0/1 selection; it does not invent localized Yes/No labels.
[[nodiscard]] inline ScriptYesNoChoiceResult applyScriptYesNoChoice(
    ScriptEventRuntimeSnapshot& snapshot,
    std::int32_t selection) noexcept {
    ScriptYesNoChoiceResult result{};
    result.selection = selection;

    if (selection < 0 || selection > 1) {
        result.status = ScriptYesNoChoiceStatus::invalid_choice;
        return result;
    }
    if (snapshot.queue.operationState != 36) {
        result.status = ScriptYesNoChoiceStatus::not_waiting_for_choice;
        return result;
    }
    if (!snapshot.yesNoBranchTargets.has_value()) {
        result.status = ScriptYesNoChoiceStatus::branch_targets_unavailable;
        return result;
    }

    const std::int32_t eventIndex = snapshot.queue.activeEventIndex;
    if (eventIndex < 0 ||
        static_cast<std::size_t>(eventIndex) >=
            snapshot.nestedCommandsByEvent.size()) {
        result.status = ScriptYesNoChoiceStatus::active_event_unavailable;
        return result;
    }

    const std::int32_t target = selection == 0
        ? snapshot.yesNoBranchTargets->selectionZeroTarget
        : snapshot.yesNoBranchTargets->selectionOneTarget;
    const auto& commands = snapshot.nestedCommandsByEvent[
        static_cast<std::size_t>(eventIndex)];
    if (target < 0 ||
        static_cast<std::size_t>(target) > commands.size()) {
        result.status = ScriptYesNoChoiceStatus::branch_target_out_of_range;
        return result;
    }

    snapshot.queue.commandCursor = target;
    snapshot.queue.operationState = -1;
    snapshot.yesNoBranchTargets.reset();
    result.status = ScriptYesNoChoiceStatus::selected;
    result.branchTarget = target;
    return result;
}

} // namespace hills_and_rivers::script
