#pragma once

// Caller-driven orchestration of the confirmed TurnEndFunc pass. Logical
// turn-end, Speed-up SetArmySpeed, Script EventCheck and network send remain
// explicit host callbacks; this type does not invent a live Game owner.

#include "game_turn_countdown.hpp"
#include "game_script_timer_pass.hpp"
#include "game_turn_effect_timers.hpp"
#include "map_route_runtime.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::game {

struct TurnEndFuncScriptRawFields {
    std::optional<std::uint8_t> timerFlags{};   // Script +0x0C / Game +0x10
    std::optional<std::int32_t> timerValue{};   // Script +0x10 / Game +0x14
    std::optional<std::int32_t> timerMaximum{}; // native Script::getTimerMax() result
};

enum class TurnEndFuncPassStatus {
    success,
    skipped_network_client,
    unknown_script_timer_flags,
    unknown_script_timer_value,
    unknown_script_timer_maximum,
    process_timer_snapshot_unavailable,
    process_timer_commit_failed,
    sorted_base_refresh_failed
};

struct TurnEndFuncPassResult {
    TurnEndFuncPassStatus status{TurnEndFuncPassStatus::process_timer_snapshot_unavailable};
    TurnEndCountdownPassResult countdown{};
    GameTurnEffectTimerPassResult processTimers{};
    GameScriptTimerPassResult scriptTimer{};
    std::optional<std::int32_t> scriptTimerValueAfter{};
    std::array<bool,kStateCount> speedUpRefreshRequested{};
    std::array<std::int32_t,kBaseCount> expiredShieldBaseIndices{};
    std::size_t expiredShieldCount{0};
    bool logicalTurnEndExecuted{false};
    bool networkTurnEndSent{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == TurnEndFuncPassStatus::success;
    }
};

// The owner supplies operations whose native implementation belongs to
// another subsystem or platform bridge. The callback order is fixed here.
class TurnEndFuncHost {
public:
    virtual ~TurnEndFuncHost() = default;
    virtual void executeLogicalTurnEnd() = 0;
    virtual void refreshArmySpeedAfterExpiry(std::int32_t stateIndex) = 0;
    virtual void writeScriptTimerValue(std::int32_t value) = 0;
    virtual void eventCheckTimerTypeFive() = 0;
    virtual void sendTurnEnd() = 0;
};

// One exact TurnEndFunc invocation:
//   network-client guard -> +0xA744 decrement -> logical turnEnd at zero
//   -> per-state/per-base timer pass -> Speed-up callbacks
//   -> Script timer and EventCheck(5,0,0,0) -> -7 rollover tail
//   -> network server SortedBaseData refresh and send at the zero boundary.
//
// The caller passes the live Script timer fields and implements the host
// callbacks. Speed-up refresh must inspect all 30 native ARMY_DATA rows;
// MapRouteRuntime's route-only projection is not a substitute for that table.
[[nodiscard]] inline TurnEndFuncPassResult runTurnEndFuncPass(
    MapRouteRuntime& mapRuntime,
    GameTurnCountdownRuntime& countdown,
    std::int32_t gameModeSelector,
    bool networkIsServer,
    const TurnEndFuncScriptRawFields& scriptRaw,
    TurnEndFuncHost& host)
{
    TurnEndFuncPassResult result{};
    result.expiredShieldBaseIndices.fill(-1);

    // Native Network clients return before every countdown/timer action.
    if (gameModeSelector == kGameNetworkModeSelector && !networkIsServer) {
        result.countdown = countdown.beginPass(gameModeSelector, false);
        result.status = TurnEndFuncPassStatus::skipped_network_client;
        return result;
    }

    // Preflight every input required by this invocation before the first
    // mutation. A timer-off Script requires flags but not its value/max.
    if (!scriptRaw.timerFlags.has_value()) {
        result.status = TurnEndFuncPassStatus::unknown_script_timer_flags;
        return result;
    }
    const bool scriptTimerOn =
        (*scriptRaw.timerFlags & kScriptTimerOnFlag) != 0;
    const bool scriptTimerCountUp =
        (*scriptRaw.timerFlags & kScriptTimerCountUpFlag) != 0;
    if (scriptTimerOn && !scriptRaw.timerValue.has_value()) {
        result.status = TurnEndFuncPassStatus::unknown_script_timer_value;
        return result;
    }
    if (scriptTimerOn && scriptTimerCountUp &&
        !scriptRaw.timerMaximum.has_value()) {
        result.status = TurnEndFuncPassStatus::unknown_script_timer_maximum;
        return result;
    }
    // Read-only preflight avoids decrementing +0xA744 when required timer
    // input is unknown. The actual snapshot is taken again after turnEnd(),
    // because native process-pass timer loops execute after that callback.
    const auto timerSnapshotPreflight =
        mapRuntime.captureProcessPassTimerSnapshot();
    if (!timerSnapshotPreflight.has_value()) {
        result.status = TurnEndFuncPassStatus::process_timer_snapshot_unavailable;
        return result;
    }

    result.countdown = countdown.beginPass(gameModeSelector, networkIsServer);
    if (result.countdown.status !=
        TurnEndCountdownPassStatus::advanced) {
        result.status = TurnEndFuncPassStatus::skipped_network_client;
        return result;
    }

    // Native callsite is before the process-pass timer loops.
    if (result.countdown.logicalTurnEndRequested) {
        host.executeLogicalTurnEnd();
        result.logicalTurnEndExecuted = true;
    }

    const auto timerSnapshotAfterTurnEnd =
        mapRuntime.captureProcessPassTimerSnapshot();
    if (!timerSnapshotAfterTurnEnd.has_value()) {
        result.status = TurnEndFuncPassStatus::process_timer_snapshot_unavailable;
        return result;
    }
    result.processTimers =
        advanceGameTurnEffectTimers(*timerSnapshotAfterTurnEnd);
    if (!mapRuntime.commitProcessPassTimerSnapshot(result.processTimers.next)) {
        result.status = TurnEndFuncPassStatus::process_timer_commit_failed;
        return result;
    }
    result.expiredShieldBaseIndices =
        result.processTimers.expiredShieldBaseIndices;
    result.expiredShieldCount = result.processTimers.expiredShieldCount;

    // SetArmySpeed requests follow state order. The host must resolve each
    // request against the complete native ARMY_DATA[0..29] snapshot.
    for (std::size_t state = 0; state < kStateCount; ++state) {
        if (!result.processTimers.speedUpExpired[state]) continue;
        result.speedUpRefreshRequested[state] = true;
        host.refreshArmySpeedAfterExpiry(static_cast<std::int32_t>(state));
    }

    const std::int32_t scriptTimerValue =
        scriptRaw.timerValue.value_or(0);
    const std::int32_t scriptTimerMaximum =
        scriptRaw.timerMaximum.value_or(0);
    result.scriptTimer = advanceGameScriptTimerPass(
        *scriptRaw.timerFlags, scriptTimerValue, scriptTimerMaximum);
    result.scriptTimerValueAfter = scriptTimerOn
        ? std::optional<std::int32_t>{result.scriptTimer.timerAfter}
        : scriptRaw.timerValue;
    if (result.scriptTimer.eventCheckRequested) {
        host.writeScriptTimerValue(result.scriptTimer.timerAfter);
        host.eventCheckTimerTypeFive();
    }

    // Native -7 -> 400 clamp is a TurnEndFunc tail operation.
    countdown.finishPass(result.countdown);

    if (result.countdown.networkTurnEndSendRequested) {
        if (mapRuntime.updateSortedBaseData() !=
            SortedBaseDataUpdateStatus::success) {
            result.status = TurnEndFuncPassStatus::sorted_base_refresh_failed;
            return result;
        }
        host.sendTurnEnd();
        result.networkTurnEndSent = true;
    }

    result.status = TurnEndFuncPassStatus::success;
    return result;
}

} // namespace hills_and_rivers::game
