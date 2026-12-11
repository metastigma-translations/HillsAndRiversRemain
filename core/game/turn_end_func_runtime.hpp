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
    logical_turn_end_failed,
    army_speed_refresh_failed,
    sorted_base_refresh_failed
};

struct TurnEndFuncPassResult {
    TurnEndFuncPassStatus status{TurnEndFuncPassStatus::process_timer_snapshot_unavailable};
    TurnEndCountdownPassResult countdown{};
    GameTurnEffectTimerPassResult processTimers{};
    GameScriptTimerPassResult scriptTimer{};
    std::optional<std::int32_t> scriptTimerValueAfter{};
    std::array<bool,kStateCount> speedUpRefreshRequested{};
    std::array<SpeedUpExpiryArmyRefreshResult,kStateCount>
        speedUpArmyRefreshResults{};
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
    [[nodiscard]] virtual bool executeLogicalTurnEnd() = 0;
    virtual void writeScriptTimerValue(std::int32_t value) = 0;
    virtual void eventCheckTimerTypeFive() = 0;
    virtual void sendTurnEnd() = 0;
};

// One exact TurnEndFunc invocation:
//   network-client guard -> +0xA744 decrement -> logical turnEnd at zero
//   -> per-state/per-base timer pass -> native ARMY_DATA Speed-up refresh
//   -> Script timer and EventCheck(5,0,0,0) -> -7 rollover tail
//   -> network server SortedBaseData refresh and send at the zero boundary.
//
// The caller passes the live Script timer fields and implements logical
// turnEnd, Script timer/EventCheck and network send. Speed-up expiry is now
// applied directly through MapRouteRuntime and requires a complete 30-row
// native ARMY_DATA image before any countdown/turn-end mutation can proceed.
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

    // A one-to-zero Speed-up transition can invoke SetArmySpeed in this pass.
    // turnEnd() is also allowed to change timer inputs before the timer loop,
    // so require the complete army image on its zero-boundary pass as well.
    bool speedUpExpiryMayRun = countdown.value() == 1;
    for (std::size_t state = 0; state < kStateCount; ++state) {
        speedUpExpiryMayRun = speedUpExpiryMayRun ||
            timerSnapshotPreflight->stateEffectCounters[state][0] == 1;
    }
    if (speedUpExpiryMayRun &&
        !mapRuntime.hasCompleteNativeArmyDataSnapshot()) {
        result.status = TurnEndFuncPassStatus::army_speed_refresh_failed;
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
        if (!host.executeLogicalTurnEnd()) {
            result.status = TurnEndFuncPassStatus::logical_turn_end_failed;
            return result;
        }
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

    // Native SetArmySpeed(row,false) refreshes the complete ARMY_DATA table
    // for each state whose Speed-up timer just transitioned from one to zero.
    // Preserve state order and the native sequential row mutations/results.
    for (std::size_t state = 0; state < kStateCount; ++state) {
        if (!result.processTimers.speedUpExpired[state]) continue;
        result.speedUpRefreshRequested[state] = true;
        result.speedUpArmyRefreshResults[state] =
            mapRuntime.refreshArmiesAfterSpeedUpExpires(
                static_cast<std::int32_t>(state));
        if (!result.speedUpArmyRefreshResults[state]) {
            result.status = TurnEndFuncPassStatus::army_speed_refresh_failed;
            return result;
        }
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
