#pragma once

// Caller-driven composition of the native logical Scene::Game::turnEnd()
// sequence. Game globals and external audio/script/animation services remain
// explicit inputs; this is not a live Game owner or a process-9 handler.

#include "map_route_runtime.hpp"
#include "bomb_item_runtime.hpp"
#include "sally_mode_runtime_state.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::game {

struct LogicalTurnEndGameFields {
    std::optional<std::int32_t> turnCountA7F8{};       // Game +0xA7F8
    std::optional<std::int32_t> stateLoopGateA850{};   // Game +0xA850
    std::optional<std::uint32_t> enteredStateMaskA7EC{}; // Game +0xA7EC
    std::optional<std::int32_t> gameModeSelectorA7E4{}; // Game +0xA7E4
};

enum class LogicalTurnEndStatus {
    success,
    unknown_turn_count,
    unknown_state_loop_gate,
    unknown_entered_state_mask,
    unknown_game_mode_selector,
    entered_state_pass_failed,
    fort_preflight_failed,
    gold_mine_preflight_failed,
    fort_phase_failed,
    gold_mine_phase_failed,
    bombard_phase_failed
};

struct LogicalTurnEndResult {
    LogicalTurnEndStatus status{LogicalTurnEndStatus::unknown_turn_count};
    std::int32_t turnCountBefore{-1};
    std::int32_t turnCountAfter{-1};
    TurnEndReinforcementPassResult enteredStatePass{};
    TurnEndSpecialBaseTransitionResult fortPhase{};
    TurnEndSpecialBaseTransitionResult goldMinePhase{};
    bool bombAnimationStarted{false};
    bool bombardCalled{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == LogicalTurnEndStatus::success;
    }
};

// Required external owners in native turnEnd() order. These are pure virtual
// so missing sound, Script/EventCheck, BombAnimation, Bombard or PopupSetIn
// work cannot silently become an empty successful implementation.
class LogicalTurnEndHost {
public:
    virtual ~LogicalTurnEndHost() = default;

    virtual void playSoundEffect(std::int32_t effectIndex) = 0;
    virtual void eventCheck(
        std::int32_t eventType,
        std::int32_t selector,
        std::int32_t argument3,
        std::int32_t argument4) = 0;

    virtual void ensureBombAnimationTextureLoaded() = 0;
    virtual void setBombAnimationPositions(
        const std::array<BombAnimationPositionRequest,kStateCount>& positions,
        std::size_t count) = 0;
    virtual void playBombAnimation() = 0;

    // The full native Bombard owner is not yet a portable MapRouteRuntime
    // operation. A concrete adapter receives the current runtime explicitly.
    virtual void turnEndBombard(MapRouteRuntime& mapRuntime) = 0;

    // An engine bridge may precompute native Cannon target state before the
    // presentation owner consumes BASE_DATA +0x28. Existing external hosts
    // default to success and retain their original callback contract.
    [[nodiscard]] virtual bool turnEndBombardSucceeded() const noexcept {
        return true;
    }

    virtual void popupSetIn(
        std::int32_t popupType,
        std::int32_t baseIndex,
        std::int32_t stateIndex) = 0;
};

[[nodiscard]] inline LogicalTurnEndResult runLogicalTurnEnd(
    MapRouteRuntime& mapRuntime,
    LogicalTurnEndGameFields& gameFields,
    BombItemRuntimeState& bombItemState,
    const SallyModeRuntimeState& sallyMode,
    battle::NativeBattleSlice slice,
    LogicalTurnEndHost& host)
{
    LogicalTurnEndResult result{};

    // Every raw Game field read by this composition is explicit. Reject an
    // incomplete host snapshot before the first sound, EventCheck or write.
    if (!gameFields.turnCountA7F8.has_value()) {
        result.status = LogicalTurnEndStatus::unknown_turn_count;
        return result;
    }
    if (!gameFields.stateLoopGateA850.has_value()) {
        result.status = LogicalTurnEndStatus::unknown_state_loop_gate;
        return result;
    }
    if (!gameFields.enteredStateMaskA7EC.has_value()) {
        result.status = LogicalTurnEndStatus::unknown_entered_state_mask;
        return result;
    }
    if (!gameFields.gameModeSelectorA7E4.has_value()) {
        result.status = LogicalTurnEndStatus::unknown_game_mode_selector;
        return result;
    }

    result.turnCountBefore = *gameFields.turnCountA7F8;

    // Stage the entered-state writes before external callbacks. This catches
    // missing STATE_DATA, reinforcement, target, Sally or ARMY_DATA inputs
    // without advancing the turn count or emitting presentation side effects.
    MapRouteRuntime staged = mapRuntime;
    result.enteredStatePass = staged.applyTurnEndReinforcementPass(
        slice,
        *gameFields.stateLoopGateA850,
        *gameFields.enteredStateMaskA7EC,
        *gameFields.gameModeSelectorA7E4,
        sallyMode);
    if (!result.enteredStatePass) {
        result.status = LogicalTurnEndStatus::entered_state_pass_failed;
        return result;
    }

    // Preflight both unconditional special-base scans against the state that
    // will exist after the entered-state loop. The probes are disposable; the
    // live runtime is not changed until entry sound/EventCheck have run.
    MapRouteRuntime specialBaseProbe = staged;
    const auto fortProbe = specialBaseProbe.applyTurnEndFort();
    if (!fortProbe) {
        result.fortPhase = fortProbe;
        result.status = LogicalTurnEndStatus::fort_preflight_failed;
        return result;
    }
    const auto goldMineProbe = specialBaseProbe.applyTurnEndGoldMine();
    if (!goldMineProbe) {
        result.goldMinePhase = goldMineProbe;
        result.status = LogicalTurnEndStatus::gold_mine_preflight_failed;
        return result;
    }

    // Confirmed native entry: SE(3), EventCheck(4,1,0,0), then +0xA7F8++.
    host.playSoundEffect(3);
    host.eventCheck(4, 1, 0, 0);
    gameFields.turnCountA7F8 = turn_end_special_base_detail::addOneNativeInt32(
        *gameFields.turnCountA7F8);
    result.turnCountAfter = *gameFields.turnCountA7F8;

    // Publish only the already-validated entered-state changes. The Bomb
    // animation handoff follows this four-state loop and precedes Bombard.
    mapRuntime = std::move(staged);
    if (result.enteredStatePass.bombAnimationPositionCount != 0) {
        host.ensureBombAnimationTextureLoaded();
        host.setBombAnimationPositions(
            result.enteredStatePass.bombAnimationPositions,
            result.enteredStatePass.bombAnimationPositionCount);
        host.playBombAnimation();
        (void)bombItemState.setAnimationFlag(1);
        result.bombAnimationStarted = true;
    }

    // The three post-state processors are unconditional, even when +0xA850
    // did not admit the entered-state loop.
    host.turnEndBombard(mapRuntime);
    result.bombardCalled = true;
    if (!host.turnEndBombardSucceeded()) {
        result.status = LogicalTurnEndStatus::bombard_phase_failed;
        return result;
    }

    result.fortPhase = mapRuntime.applyTurnEndFort();
    if (!result.fortPhase) {
        result.status = LogicalTurnEndStatus::fort_phase_failed;
        return result;
    }
    for (std::size_t index = 0;
         index < result.fortPhase.fortTransformCount; ++index) {
        host.popupSetIn(1, -1, -1);
        host.playSoundEffect(15);
    }

    result.goldMinePhase = mapRuntime.applyTurnEndGoldMine();
    if (!result.goldMinePhase) {
        result.status = LogicalTurnEndStatus::gold_mine_phase_failed;
        return result;
    }

    result.status = LogicalTurnEndStatus::success;
    return result;
}

} // namespace hills_and_rivers::game
