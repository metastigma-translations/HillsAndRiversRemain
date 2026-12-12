#pragma once

#include "script_event_runtime.hpp"

#include <cstddef>
#include <cstdint>

namespace hills_and_rivers::script {

inline constexpr std::size_t kDefaultScriptFuncSynchronousStepBudget = 256;

enum class ScriptEventControllerStatus {
    completed,
    script_step_incomplete,
    synchronous_step_budget_exhausted,
    invalid_step_budget,
};

struct ScriptEventControllerResult {
    ScriptEventControllerStatus status{ScriptEventControllerStatus::completed};
    ScriptFuncStepStatus lastScriptStep{ScriptFuncStepStatus::idle_no_active_event};
    std::size_t scriptFuncStepCount{0};
    bool selectFuncCalled{false};
    bool endEventSceneCalled{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ScriptEventControllerStatus::completed;
    }
};

class ScriptEventControllerServices {
public:
    virtual ~ScriptEventControllerServices() = default;

    // ScriptFuncEnd calls Game::endEventScene before EventCtrl resumes with
    // MessageFunc. The engine bridge clears its owned raw EventText vector;
    // the downstream host handles other Game dialog-mode/presentation effects.
    virtual void endEventScene(ScriptEventRuntimeSnapshot& snapshot) = 0;

    // EventCtrl invokes these in native order after ScriptFunc.
    virtual void messageFunc(ScriptEventRuntimeSnapshot& snapshot) = 0;
    virtual void selectFunc(ScriptEventRuntimeSnapshot& snapshot) = 0;
    virtual void shakeFunc(ScriptEventRuntimeSnapshot& snapshot) = 0;
    virtual void mapScrollFunc(ScriptEventRuntimeSnapshot& snapshot) = 0;
    virtual void effectFunc(ScriptEventRuntimeSnapshot& snapshot) = 0;
    virtual void fadeFunc(ScriptEventRuntimeSnapshot& snapshot) = 0;
    virtual void toneFunc(ScriptEventRuntimeSnapshot& snapshot) = 0;
};

[[nodiscard]] inline bool isSynchronousScriptStep(
    ScriptFuncStepStatus status) noexcept {
    return status == ScriptFuncStepStatus::synchronous_command_completed ||
           status == ScriptFuncStepStatus::shared_command_advanced ||
           status == ScriptFuncStepStatus::invalid_opcode_advanced;
}

[[nodiscard]] inline bool isIncompleteScriptStep(
    ScriptFuncStepStatus status) noexcept {
    return status == ScriptFuncStepStatus::command_cursor_unavailable ||
           status == ScriptFuncStepStatus::active_event_index_out_of_range ||
           status == ScriptFuncStepStatus::command_cursor_out_of_range ||
           status == ScriptFuncStepStatus::wait_counter_unavailable ||
           status == ScriptFuncStepStatus::wait_state_29_requires_host ||
           status == ScriptFuncStepStatus::command_handler_unavailable;
}

// Coordinates one native EventCtrl pass. It consumes synchronous ScriptFunc
// commands in order until the native dispatcher yields/blocks/ends or the
// portable safety budget is reached. Then it always calls MessageFunc, tests
// operation state 36 after MessageFunc, and continues the remaining native
// visual/effect update services in their recovered order.
//
// The step budget is a portable runaway-loop guard for scripts containing
// synchronous goto cycles; it is not a native timing limit.
[[nodiscard]] inline ScriptEventControllerResult runScriptEventController(
    ScriptEventRuntimeSnapshot& snapshot,
    ScriptCommandExecutionHost& commandHost,
    ScriptEventControllerServices& services,
    std::size_t maxSynchronousSteps =
        kDefaultScriptFuncSynchronousStepBudget) {
    ScriptEventControllerResult result{};
    if (maxSynchronousSteps == 0u) {
        result.status = ScriptEventControllerStatus::invalid_step_budget;
    } else {
        for (std::size_t step = 0; step < maxSynchronousSteps; ++step) {
            const ScriptFuncStepResult scriptStep =
                runScriptFuncStep(snapshot, &commandHost);
            result.lastScriptStep = scriptStep.status;
            ++result.scriptFuncStepCount;

            if (scriptStep.endResult.has_value() &&
                scriptStep.endResult->endEventSceneRequested) {
                services.endEventScene(snapshot);
                result.endEventSceneCalled = true;
            }

            if (isSynchronousScriptStep(scriptStep.status)) {
                if (step + 1u == maxSynchronousSteps) {
                    result.status =
                        ScriptEventControllerStatus::synchronous_step_budget_exhausted;
                }
                continue;
            }

            if (isIncompleteScriptStep(scriptStep.status)) {
                result.status = ScriptEventControllerStatus::script_step_incomplete;
            }
            break;
        }
    }

    // EventCtrl always proceeds through these calls after ScriptFunc returns,
    // including explicit portable error/budget outcomes. A host may inspect the
    // retained Script state and decide how to surface an unsupported service.
    services.messageFunc(snapshot);
    if (snapshot.queue.operationState == 36) {
        services.selectFunc(snapshot);
        result.selectFuncCalled = true;
    }
    services.shakeFunc(snapshot);
    services.mapScrollFunc(snapshot);
    services.effectFunc(snapshot);
    services.fadeFunc(snapshot);
    services.toneFunc(snapshot);
    return result;
}

} // namespace hills_and_rivers::script
