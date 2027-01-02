#pragma once

#include "../../core/engine/game_engine_runtime.hpp"
#include "../../core/resources/item_localization.hpp"
#include "../../core/resources/binary_plist_string_table.hpp"
#include "../../core/resources/pvr_texture_image.hpp"
#include "../../core/resources/native_sound_effect_catalog.hpp"
#include "../../core/resources/native_background_music_catalog.hpp"
#include "../../core/resources/yas_frame_draw_plan.hpp"
#include "../../core/resources/native_item_effect_asset_catalog.hpp"
#include "../../core/resources/story_resource.hpp"
#include "../../core/engine/manager_runtime.hpp"
#include "../../core/battle/native_mt19937.hpp"
#include "../../core/game/map_navigation.hpp"
#include "../../core/script/script_event_predicates.hpp"
#include "../../core/script/script_event_controller.hpp"
#include "../../core/script/script_yes_no_choice.hpp"
#include "../../core/game/map_route_runtime.hpp"
#include "../../core/game/native_base_hit_test.hpp"
#include "../../core/game/native_map_view_transform.hpp"
#include "../../core/game/native_teleporter_animation.hpp"
#include "../../core/game/native_item_effect_animation.hpp"
#include "../../core/game/native_item_effect_positions.hpp"
#include "../../core/game/native_free_map_stage_config.hpp"
#include "../../core/game/native_item_drop_replacement.hpp"
#include "../../core/game/native_cannon_animation.hpp"
#include "../../core/game/native_bomb_animation.hpp"
#include "../../core/game/native_deferred_map_tap.hpp"
#include "../../core/game/native_lava_cannon_animation.hpp"
#include "../../core/game/native_base_cursor_effect.hpp"
#include "../../core/game/story_campaign_progression.hpp"
#include "../../core/events/event_text_message_lookup.hpp"
#include "../../core/events/event_text_page_queue.hpp"
#include "../../core/events/native_event_text_animation.hpp"
#include "../../core/events/event_text_seek_bar.hpp"
#include "../../core/events/event_face_texture_rect.hpp"
#include "game_application_host.hpp"
#include "sdl3_application.hpp"
#include "sdl3_png_texture.hpp"
#include "sdl3_audio_host.hpp"
#include "audio_volume_preference_store.hpp"
#include "event_text_button_images.hpp"
#include "event_text_window_image.hpp"
#include "event_text_face_images.hpp"
#include "yas_atlas_images.hpp"
#include "windows_event_text_rasterizer.hpp"

#include "../../core/events/event_text_pointer_gesture.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

namespace hills_and_rivers::platform::sdl3 {

struct RuntimeYasAtlasTexture {
    SDL_Texture* texture{nullptr};
    int width{0};
    int height{0};
};

// Concrete SDL3 presentation/input owner for the native Free Map view.
// It renders original PVRTC terrain tiles beneath the live BASE_DATA graph,
// with the engine remaining the owner of map, base, and army state.
class FreeMapViewHost final : public engine::GameEngineHost,
                              public engine::GamePlayProcess9Host,
                              public engine::ManagerRuntimeHost,
                              public GamePlatformServices,
                              public script::ScriptEventPredicateHost,
                              public script::ScriptCommandExecutionHost,
                              public script::ScriptEventControllerServices,
                              public script::ScriptCommonRandomHost,
                              public script::ScriptSkipExecutionHost {
public:
    FreeMapViewHost()
        : randomSeed_(static_cast<std::uint32_t>(std::time(nullptr))),
          scriptRandom_(randomSeed_) {}
    FreeMapViewHost(const FreeMapViewHost&) = delete;
    FreeMapViewHost& operator=(const FreeMapViewHost&) = delete;

    ~FreeMapViewHost() override {
        audio_.shutdown();
        destroyRenderer();
    }

    [[nodiscard]] bool attachRuntime(
        engine::GameEngineRuntime& runtime,
        bool storyMode = false) {
        runtime_ = &runtime;
        storyMode_ = storyMode;
        if (!storyMode_ && !runtime.state().rawWordA7F4.has_value()) {
            // GameStart(false) in Free Map builds its initial WinInfo text
            // with selector100. Story mode does not use this resource.
            runtime.state().rawWordA7F4 = 100;
        }
        warInfoLookupKey_.reset();
        warInfoText_.clear();
        tutorialMessageNumber_.reset();
        tutorialMessageText_.clear();
        selectVisible_ = false;
        selectedScriptChoiceIndex_ = 0;
        pendingScriptChoiceIndex_.reset();
        gameplayMapTap_.begin();
        mapPointerGesture_ = {};
        cursorEffectMarkerBaseIndices_.clear();
        cursorEffectSubtype_ = 0;
        cursorEffectTicks_ = 0;
        cursorEffectBlinkPhase_ = 0;
        cursorEffectBlinkVisible_ = true;
        cursorEffectWaitActive_ = false;
        lastAutomaticBattleUpdateMs_ = SDL_GetTicks();
        // Game::Common::Rand and Script::Common::Rand are separate native
        // translation-unit streams; each static initializer seeds from time(0).
        runtime.seedGameLocalRandom(randomSeed_);

        // This is a fresh Free Map Game owner, not a restored suspend. Seed
        // the idle BombItem state so the normal post-lava update can distinguish
        // "no pending animation" from an unavailable raw Game field.
        const auto& bombRaw = runtime.bombItemRuntimeState().rawFields();
        if (!bombRaw.animationFlag.has_value()) {
            (void)runtime.bombItemRuntimeState().setAnimationFlag(0);
        }
        if (!bombRaw.lossCounters.has_value()) {
            (void)runtime.bombItemRuntimeState().setLossCounters(
                std::array<std::int32_t, 2>{{0, 0}});
        }
        if (!bombRaw.matchArmyIndex.has_value()) {
            (void)runtime.bombItemRuntimeState().setMatchArmyIndex(-1);
        }

        // GameStart(false) calls Script::ScriptInit, which initializes the
        // embedded timer owner: Script +0x0C/Game +0x10 flags = 0 and
        // Script +0x10/Game +0x14 value = 0. Keep both known in this fresh
        // Free Map session so TurnEndFunc's timer preflight can run.
        runtime.state().scriptTimerFlagsA710 = std::uint8_t{0};
        runtime.state().scriptTimerValueA714 = 0;
        gamePlayCallbackFailed_ = false;
        bombAnimationSequence_.reset();
        bombAnimationNativeSequenceActive_ = false;
        bombAnimationActive_ = false;
        bombAnimationTargetCount_ = 0;
        bombAnimationUntilMs_ = 0u;
        cannonBombardTargets_.clear();
        cannonBombardPresentationActive_ = false;
        cannonBombardPresentationUntilMs_ = 0u;
        cannonAnimationSequence_.reset();
        cannonNativeSequenceActive_ = false;
        lavaCannonAnimationSequence_.reset();
        lavaCannonNativeSequenceActive_ = false;
        lavaCannonFallbackActive_ = false;
        lavaCannonEffectVisible_ = false;
        lavaCannonFallbackUntilMs_ = 0u;
        teleporterAnimationSequence_.reset();
        teleporterNativeSequenceActive_ = false;
        holdItemEffectAnimation_.reset();
        shieldItemEffectAnimation_.reset();
        genericItemEffectAnimation_.reset();
        activeNativeItemEffectSelector_ = -1;
        lastNativeItemEffectPresentationGeneration_ = 0u;
        teleporterEffectVisible_ = false;
        teleporterPromptVisible_ = false;
        teleporterDestinationSelectionVisible_ = false;
        teleporterPromptReturnsToMap_ = false;
        teleporterProcess15Tap_.cancel();

        if (!storyMode_) {
            // Free Map only: native TeamConfig/StageConfig and SetFreeItem path.
            if (!runtime.state().freeMapInitialItemCountA82C.has_value()) {
                runtime.state().freeMapInitialItemCountA82C =
                    game::nativeDefaultFreeMapInitialItemCount(
                        runtime.mapRuntime().map().actualMapId);
            }

            participantSetupMask_ =
                enteredStateMaskA7EC_.value_or(std::uint32_t{0x01u});
            for (std::size_t stateIndex = 0;
                 stateIndex < game::kStateCount; ++stateIndex) {
                if (runtime.state().stateGeneralIdsA14[stateIndex].has_value()) {
                    participantSetupGeneralIds_[stateIndex] =
                        *runtime.state().stateGeneralIdsA14[stateIndex];
                }
            }
            if (enteredStateMaskA7EC_.has_value()) {
                runtime.state().enteredStateMaskA7EC = *enteredStateMaskA7EC_;
            }

            if (stageConfigScreenEnabled_) {
                const auto stageDefaults = game::nativeDefaultFreeMapStageConfig(
                    runtime.mapRuntime().map().actualMapId);
                stageConfigSelection_.difficultyIndex =
                    runtime.state().difficultyIndexA7F0.value_or(
                        stageDefaults.difficultyIndex);
                stageConfigSelection_.initialItemCount =
                    runtime.state().freeMapInitialItemCountA82C.value_or(
                        stageDefaults.initialItemCount);
                if (!stageConfigSelection_.valid()) {
                    lastRuntimeAttachError_ =
                        "Fresh Free Map StageConfig has an invalid native difficulty or item count.";
                    return false;
                }
                stageConfigVisible_ = true;
                statusText_ =
                    "Stage settings ready. Left/Right changes difficulty; Up/Down changes starting items; Enter continues.";
            } else if (!beginParticipantSetupOrStart()) {
                return false;
            }
        } else {
            // Story factory has already supplied the selected player's General
            // and Story stage defaults. Never open Free Map TeamConfig or run
            // SetFreeItem here.
            stageConfigVisible_ = false;
            participantSetupVisible_ = false;
            storyIntroAcknowledged_ = false;
            statusText_ = "Story stage 1 — Introduction";
        }

        // Native GameSceneInit stores 0.5f in Game+A644. A resumed Game
        // already has the saved value restored from outer suspend word 4127;
        // preserve that value rather than replacing it with the startup scale.
        if (!runtime.state().cameraScaleA644.has_value()) {
            runtime.state().cameraScaleA644 = 0.5F;
        }

        if (storyMode_) {
            if (runtime.setProcessSelector(0) !=
                engine::ProcessSelectorStatus::success) {
                lastRuntimeAttachError_ =
                    "Story Introduction process selector 0 is unavailable.";
                return false;
            }
            if (!runtime.registerProcessHandler(
                    0,
                    [this](engine::GameEngineRuntime& game,
                           engine::GameEngineHost&) {
                        if (!storyIntroAcknowledged_) {
                            return engine::ProcessHandlerStatus::completed;
                        }
                        game.state().rawWordA890 = 0;
                        if (game.setProcessSelector(2) !=
                            engine::ProcessSelectorStatus::success) {
                            statusText_ = "Story Introduction could not enter FadeIn process 2.";
                            return engine::ProcessHandlerStatus::failed;
                        }
                        statusText_ = "Story map transition — FadeIn.";
                        return engine::ProcessHandlerStatus::completed;
                    })) {
                lastRuntimeAttachError_ = "Could not register Story Introduction process 0.";
                return false;
            }
            if (!runtime.registerProcessHandler(
                    2,
                    [this](engine::GameEngineRuntime& game,
                           engine::GameEngineHost&) {
                        const std::int32_t next =
                            game.state().rawWordA890.value_or(0) + 1;
                        game.state().rawWordA890 = next;
                        if (next <= 37) {
                            return engine::ProcessHandlerStatus::completed;
                        }
                        game.state().rawWordA890 = 0;
                        if (game.setProcessSelector(4) !=
                            engine::ProcessSelectorStatus::success) {
                            statusText_ = "Story FadeIn could not enter MapView process 4.";
                            return engine::ProcessHandlerStatus::failed;
                        }
                        statusText_ = "Story map transition — MapView.";
                        return engine::ProcessHandlerStatus::completed;
                    })) {
                lastRuntimeAttachError_ = "Could not register Story FadeIn process 2.";
                return false;
            }
            if (!runtime.registerProcessHandler(
                    4,
                    [this](engine::GameEngineRuntime& game,
                           engine::GameEngineHost&) {
                        if (!storyStageAnimation_.has_value()) {
                            statusText_ = "Story stage YAS is unavailable; refusing to skip its native transition.";
                            return engine::ProcessHandlerStatus::failed;
                        }
                        storyStageAnimationStarted_ = false;
                        game.state().rawWordA890 = 0;
                        if (game.setProcessSelector(3) !=
                            engine::ProcessSelectorStatus::success) {
                            statusText_ = "Story MapView could not enter stage animation process 3.";
                            return engine::ProcessHandlerStatus::failed;
                        }
                        statusText_ = "Story stage animation.";
                        return engine::ProcessHandlerStatus::completed;
                    })) {
                lastRuntimeAttachError_ = "Could not register Story MapView process 4.";
                return false;
            }
            if (!runtime.registerProcessHandler(
                    3,
                    [this](engine::GameEngineRuntime& game,
                           engine::GameEngineHost&) {
                        if (!storyStageAnimation_.has_value()) {
                            statusText_ = "Story stage animation resource is unavailable.";
                            return engine::ProcessHandlerStatus::failed;
                        }

                        std::int32_t nativeCounter =
                            game.state().rawWordA890.value_or(0);
                        if (!storyStageAnimationStarted_) {
                            if (nativeCounter < 4) {
                                game.state().rawWordA890 = nativeCounter + 1;
                                return engine::ProcessHandlerStatus::completed;
                            }
                            game.state().rawWordA890 = 5;
                            if (!storyStageAnimationCursor_.start(
                                    *storyStageAnimation_,
                                    resources::YasPlaybackMode::play_once_and_hide)) {
                                statusText_ = "stage01.yas could not start playback.";
                                return engine::ProcessHandlerStatus::failed;
                            }
                            storyStageAnimationStarted_ = true;
                            return engine::ProcessHandlerStatus::completed;
                        }

                        if (!storyStageAnimationCursor_.isPlayEnd()) {
                            (void)storyStageAnimationCursor_.updateOneNativeTick();
                            return engine::ProcessHandlerStatus::completed;
                        }

                        nativeCounter = game.state().rawWordA890.value_or(0);
                        if (nativeCounter > 0) {
                            game.state().rawWordA890 = nativeCounter - 1;
                            return engine::ProcessHandlerStatus::completed;
                        }

                        // updateStageAnimation calls RunStartScript only after
                        // the stage animation has finished and its native
                        // preparation counter has returned to zero.
                        storyOpeningEventEnded_ = false;
                        const auto started = game.runNativeScriptStart();
                        if (!started.has_value() || !static_cast<bool>(*started)) {
                            statusText_ = started.has_value()
                                ? "Story opening event could not be released: RunStartScript returned a failure status."
                                : "Story opening event could not be released: Script state is unavailable.";
                            return engine::ProcessHandlerStatus::failed;
                        }
                        if (game.setProcessSelector(1) !=
                            engine::ProcessSelectorStatus::success) {
                            statusText_ = "Story stage animation could not enter process 1.";
                            return engine::ProcessHandlerStatus::failed;
                        }
                        statusText_ = "Story opening event — waiting for Script/EventText.";
                        return engine::ProcessHandlerStatus::completed;
                    })) {
                lastRuntimeAttachError_ = "Could not register Story stage animation process 3.";
                return false;
            }
            if (!runtime.registerProcessHandler(
                    1,
                    [this](engine::GameEngineRuntime& game,
                           engine::GameEngineHost&) {
                        if (!storyOpeningEventEnded_) {
                            return engine::ProcessHandlerStatus::completed;
                        }
                        if (!storyStartAnimation_.has_value()) {
                            statusText_ = "Story b_start_001.yas is unavailable.";
                            return engine::ProcessHandlerStatus::failed;
                        }
                        storyOpeningEventEnded_ = false;
                        storyStartAnimationStarted_ = false;
                        if (!storyStartAnimationCursor_.start(
                                *storyStartAnimation_,
                                resources::YasPlaybackMode::play_once_and_hide)) {
                            statusText_ = "b_start_001.yas could not start playback.";
                            return engine::ProcessHandlerStatus::failed;
                        }
                        storyStartAnimationStarted_ = true;
                        if (game.setProcessSelector(8) !=
                            engine::ProcessSelectorStatus::success) {
                            statusText_ = "Story opening event could not enter start-animation process 8.";
                            return engine::ProcessHandlerStatus::failed;
                        }
                        statusText_ = "Story start animation.";
                        return engine::ProcessHandlerStatus::completed;
                    })) {
                lastRuntimeAttachError_ = "Could not register Story pre-event process 1.";
                return false;
            }
        }

        // Both Story and Free Map enter native GamePlay at process 9. Story
        // reaches it only after its Introduction, deferred type-1 event and
        // start-animation handoff; Free Map starts there after TeamConfig.
        if (runtime.setProcessSelector(storyMode_ ? 0 : 9) !=
            engine::ProcessSelectorStatus::success) {
            lastRuntimeAttachError_ =
                "Free Map process selector 9 is outside the native dispatch table.";
            return false;
        }
        if (!runtime.registerProcessHandler(
                9,
                [this](engine::GameEngineRuntime& game,
                       engine::GameEngineHost& gameHost) {
                    if (stageConfigVisible_ || participantSetupVisible_) {
                        return engine::ProcessHandlerStatus::completed;
                    }

                    const auto gameplay = game.runGamePlayProcess9(
                        battle::NativeBattleSlice::armv7, false, *this);
                    if (!gameplay || gamePlayCallbackFailed_) {
                        statusText_ =
                            "Native GamePlay/TurnEndFunc paused (status " +
                            std::to_string(static_cast<int>(gameplay.status)) +
                            ")." + (gamePlayCallbackFailed_
                                ? " A required Script/presentation callback failed."
                                : "");
                        return engine::ProcessHandlerStatus::failed;
                    }
                    if (gameplay.gameEndTransitionScheduled) {
                        // The native process-9 winner gate is its final update
                        // tail. Freeze input, pending taps and zoom before the
                        // next frame is dispatched through process 10.
                        gameEndTransitionActive_ = true;
                        gameplayMapTap_.cancel();
                        teleporterProcess15Tap_.cancel();
                        nativeMapViewZoom_.cancel();
                        mapPointerGesture_ = {};
                        mapScrollActive_ = false;
                        manualSendActive_ = false;
                        selectedArmySlot_ = -1;
                        selectedSoldierCount_ = 0;
                        return engine::ProcessHandlerStatus::completed;
                    }

                    // Test-build pacing only: native AttackAnimation timing is
                    // not yet owned by this SDL host. Never advance battles
                    // while Script is presenting/yielding.
                    advanceNativeGameplayMapTap(game);
                    advanceNativeDoubleTapZoom();
                    if (!gameHost.scriptIsRunning()) {
                        (void)updateAutomaticBattles(SDL_GetTicks());
                    }
                    return engine::ProcessHandlerStatus::completed;
                })) {
            lastRuntimeAttachError_ =
                "Failed to register the Free Map process-9 runtime handler.";
            return false;
        }
        if (!runtime.registerProcessHandler(
                10,
                [this](engine::GameEngineRuntime& game,
                       engine::GameEngineHost&) {
                    const auto reset = game.applyNativeUpdateGameEnd();
                    if (!reset) {
                        statusText_ =
                            "Native updateGameEnd paused: ARMY_DATA row " +
                            std::to_string(reset.firstMissingArmySlot.value_or(0)) +
                            " is not available; no partial army reset was committed.";
                        return engine::ProcessHandlerStatus::failed;
                    }
                    gameEndScreenVisible_ = false;
                    statusText_ =
                        "Native updateGameEnd reset all 30 ARMY_DATA rows; process 11 fade-out begins.";
                    return engine::ProcessHandlerStatus::completed;
                })) {
            lastRuntimeAttachError_ =
                "Failed to register native GameEnd process 10.";
            return false;
        }
        if (!runtime.registerProcessHandler(
                11,
                [this](engine::GameEngineRuntime& game,
                       engine::GameEngineHost&) {
                    const auto pass = game.advanceNativeFadeOutPass();
                    if (!pass) {
                        statusText_ =
                            "Native fade-out paused (runtime status " +
                            std::to_string(static_cast<int>(pass.status)) +
                            "); required winner/progress state is unavailable.";
                        return engine::ProcessHandlerStatus::failed;
                    }
                    if (!pass.completed()) {
                        statusText_ =
                            "Native fade-out update " +
                            std::to_string(pass.progressAfter.value_or(0)) +
                            " / 39.";
                        return engine::ProcessHandlerStatus::completed;
                    }
                    statusText_ = pass.status ==
                        engine::NativeFadeOutStatus::result_route_selected
                        ? "Native fade-out selected the Result route (process 18)."
                        : "Native fade-out selected the GameOver route (process 19).";
                    return engine::ProcessHandlerStatus::completed;
                })) {
            lastRuntimeAttachError_ =
                "Failed to register native fade-out process 11.";
            return false;
        }
        if (!runtime.registerProcessHandler(
                18,
                [this](engine::GameEngineRuntime& game,
                       engine::GameEngineHost&) {
                    const auto winner = game.state().stateLoopGateA850;
                    const auto active = game.state().activeStateIndexA7E8;
                    if (!winner.has_value() || !active.has_value() ||
                        *winner != *active) {
                        statusText_ = "Result route reached without a matching winner/active-state pair.";
                        return engine::ProcessHandlerStatus::failed;
                    }
                    gameEndTransitionActive_ = true;
                    gameEndScreenVisible_ = true;
                    gameEndScreenVictory_ = true;
                    gameEndScreenCampaignComplete_ = false;
                    gameEndWinnerStateIndex_ = *winner;
                    gameEndActiveStateIndex_ = *active;

                    // The native Result scene calculates the points before
                    // presenting the result. Reuse the Game-owned projections;
                    // unknown raw inputs stay visibly unavailable.
                    gameEndTimePoint_.reset();
                    gameEndSoldierPoint_.reset();
                    gameEndCombinedTotal_.reset();
                    gameEndResultTier_.reset();
                    gameEndResultMinutes_.reset();
                    gameEndResultSeconds_.reset();
                    // Keep independently known components visible. The
                    // combined native projection still requires both A7FC
                    // playtime and A808 loss counters.
                    gameEndTimePoint_ = game.calcTimePoint();
                    gameEndSoldierPoint_ = game.calcSoldierPoint();
                    const auto projection =
                        game.calcResultPointProjectionAndRecordStoryTier();
                    if (projection.has_value()) {
                        gameEndCombinedTotal_ = projection->combinedTotal;
                        gameEndResultTier_ = projection->resultTier;
                    }
                    const auto timeParts = game.calcResultTimeParts();
                    if (timeParts.has_value()) {
                        gameEndResultMinutes_ = timeParts->minutes;
                        gameEndResultSeconds_ = timeParts->seconds;
                    }
                    statusText_ = projection.has_value()
                        ? "Game finished: Result route and native score projection."
                        : "Game finished: Result route; partial known score components are shown.";
                    return engine::ProcessHandlerStatus::completed;
                })) {
            lastRuntimeAttachError_ =
                "Failed to register the SDL Result presentation handler.";
            return false;
        }
        if (!runtime.registerProcessHandler(
                19,
                [this](engine::GameEngineRuntime& game,
                       engine::GameEngineHost&) {
                    const auto winner = game.state().stateLoopGateA850;
                    const auto active = game.state().activeStateIndexA7E8;
                    if (!winner.has_value() || !active.has_value() ||
                        *winner == *active) {
                        statusText_ = "GameOver route reached without a distinct winner/active-state pair.";
                        return engine::ProcessHandlerStatus::failed;
                    }
                    gameEndTransitionActive_ = true;
                    gameEndScreenVisible_ = true;
                    gameEndScreenVictory_ = false;
                    gameEndScreenCampaignComplete_ = false;
                    gameEndWinnerStateIndex_ = *winner;
                    gameEndActiveStateIndex_ = *active;
                    gameEndTimePoint_.reset();
                    gameEndSoldierPoint_.reset();
                    gameEndCombinedTotal_.reset();
                    gameEndResultTier_.reset();
                    gameEndResultMinutes_.reset();
                    gameEndResultSeconds_.reset();
                    statusText_ = "Game finished: GameOver route.";
                    return engine::ProcessHandlerStatus::completed;
                })) {
            lastRuntimeAttachError_ =
                "Failed to register the SDL GameOver presentation handler.";
            return false;
        }

        if (!runtime.registerProcessHandler(
                21,
                [this](engine::GameEngineRuntime& game,
                       engine::GameEngineHost&) {
                    if (!storyMode_) {
                        statusText_ = "Congraturation process 21 is only valid for Story mode.";
                        return engine::ProcessHandlerStatus::failed;
                    }
                    const auto winner = game.state().stateLoopGateA850;
                    const auto active = game.state().activeStateIndexA7E8;
                    if (!winner.has_value() || !active.has_value() ||
                        *winner != *active) {
                        statusText_ = "Congraturation reached without a matching winner/active-state pair.";
                        return engine::ProcessHandlerStatus::failed;
                    }
                    gameEndTransitionActive_ = true;
                    gameEndScreenVisible_ = true;
                    gameEndScreenVictory_ = true;
                    gameEndScreenCampaignComplete_ = true;
                    gameEndWinnerStateIndex_ = *winner;
                    gameEndActiveStateIndex_ = *active;
                    statusText_ = "Story campaign completed: Congraturation process 21.";
                    return engine::ProcessHandlerStatus::completed;
                })) {
            lastRuntimeAttachError_ =
                "Failed to register native Story Congraturation process 21.";
            return false;
        }

        if (!runtime.registerProcessHandler(
                13,
                [this](engine::GameEngineRuntime& game,
                       engine::GameEngineHost&) {
                    const auto pass = game.advanceNativeItemUsedPass(*this);
                    itemUseUpdatePassCount_ = pass.updatePassCount;
                    if (pass.status ==
                        engine::NativeItemUsedPassStatus::presenting) {
                        return engine::ProcessHandlerStatus::completed;
                    }
                    if (pass.status ==
                        engine::NativeItemUsedPassStatus::completed) {
                        itemUsePresentationVisible_ = false;
                        itemUsePresentationFailed_ = false;
                        if (pass.teleporterEffect.has_value()) {
                            const auto& effect = *pass.teleporterEffect;
                            teleporterEffectSourceBase_ = effect.sourceBaseIndex;
                            teleporterEffectDestinationBase_ =
                                effect.destinationBaseIndex;
                            teleporterEffectArmySlot_ = effect.armySlot;
                            teleporterEffectSoldierAmount_ = effect.soldierAmount;
                            teleporterEffectStartMs_ = SDL_GetTicks();
                            teleporterEffectEndMs_ =
                                teleporterEffectStartMs_ + 600u;
                            teleporterEffectVisible_ = true;
                            teleporterNativeSequenceActive_ = false;
                            if (teleporterYasAssetsLoaded_) {
                                const auto source = game.mapRuntime()
                                    .baseNativePosition(effect.sourceBaseIndex);
                                const auto destination = game.mapRuntime()
                                    .baseNativePosition(effect.destinationBaseIndex);
                                if (source.has_value() && destination.has_value()) {
                                    teleporterNativeSequenceActive_ =
                                        teleporterAnimationSequence_.start(
                                            *teleporterInboundYas_,
                                            *teleporterMoveYas_,
                                            *teleporterOutboundYas_,
                                            hills_and_rivers::game::NativeTeleporterPoint{
                                                source->worldX84,
                                                source->worldY88
                                            },
                                            hills_and_rivers::game::NativeTeleporterPoint{
                                                destination->worldX84,
                                                destination->worldY88
                                            });
                                }
                            }
                            statusText_ =
                                "Teleporter is moving " +
                                std::to_string(effect.soldierAmount) +
                                " soldiers from Base " +
                                std::to_string(effect.sourceBaseIndex) +
                                " to Base " +
                                std::to_string(effect.destinationBaseIndex) +
                                (teleporterNativeSequenceActive_
                                    ? " with native YAS frame timing."
                                    : "; native YAS unavailable, using the 600 ms fallback.");
                            return engine::ProcessHandlerStatus::completed;
                        }
                        if (pass.bombEffect.has_value()) {
                            statusText_ =
                                "Bomb armed at Base " +
                                std::to_string(pass.bombEffect->targetBaseIndex) +
                                " for " +
                                std::to_string(pass.bombEffect->logicalTurnsAdded) +
                                " logical turns; the target resolves after the BombAnimation window.";
                        } else if (pass.fieldHqEffect.has_value()) {
                            statusText_ =
                                "Field HQ deployed at Base " +
                                std::to_string(
                                    pass.fieldHqEffect->targetBaseIndex) +
                                " for " +
                                std::to_string(
                                    pass.fieldHqEffect->logicalTurnsAdded) +
                                " logical turns; AddSoldier reinforcement runs at each turn end.";
                        } else if (pass.holdEffect.has_value()) {
                            statusText_ =
                                "Hold extended " +
                                std::to_string(
                                    pass.holdEffect->affectedStateCount()) +
                                " opposing factions by " +
                                std::to_string(pass.holdEffect->durationAdded) +
                                " eligible update passes.";
                        } else if (pass.shieldEffect.has_value()) {
                            statusText_ =
                                "Shield applied to Base " +
                                std::to_string(pass.shieldEffect->targetBaseIndex) +
                                ": " +
                                std::to_string(pass.shieldEffect->shieldDurationAfter) +
                                " native update counts.";
                        } else if (pass.draftEffect.has_value() &&
                                   pass.draftEffect->addSoldier.has_value()) {
                            statusText_ =
                                "Draft added " +
                                std::to_string(pass.draftEffect->soldiersAdded()) +
                                " soldiers to Base " +
                                std::to_string(pass.draftEffect->targetBaseIndex) +
                                " (garrison " +
                                std::to_string(
                                    pass.draftEffect->addSoldier->finalSoldierCount) +
                                ").";
                        } else {
                            statusText_ =
                                "Item " + std::to_string(pass.itemId) +
                                " applied to State " +
                                std::to_string(pass.stateIndex + 1) + ".";
                        }
                        return engine::ProcessHandlerStatus::completed;
                    }
                    itemUsePresentationFailed_ = true;
                    statusText_ =
                        "Item use paused (runtime status " +
                        std::to_string(static_cast<int>(pass.status)) +
                        "). Press Escape to return to process 9.";
                    return engine::ProcessHandlerStatus::failed;
                })) {
            lastRuntimeAttachError_ =
                "Failed to register the native ItemUsed process-13 handler.";
            return false;
        }
        if (!runtime.registerProcessHandler(
                15,
                [this](engine::GameEngineRuntime& game,
                       engine::GameEngineHost&) {
                    if (teleporterPromptVisible_ &&
                        teleporterPromptReturnsToMap_) {
                        return engine::ProcessHandlerStatus::completed;
                    }
                    if (!teleporterProcess15Tap_.isAwaitingPoint()) {
                        return engine::ProcessHandlerStatus::failed;
                    }

                    advanceNativeDoubleTapZoom();
                    const float threshold = managerFpsA138_ * 8.0F / 30.0F;
                    const auto point =
                        teleporterProcess15Tap_.updateOneNativeTick(threshold);
                    if (!point.has_value()) {
                        return engine::ProcessHandlerStatus::completed;
                    }

                    game.state().dialogModeA87C = 0;
                    if (game.setProcessSelector(9) !=
                        engine::ProcessSelectorStatus::success) {
                        statusText_ =
                            "Process-15 ordinary tap could not return to process 9.";
                        return engine::ProcessHandlerStatus::failed;
                    }

                    // Native updateSelectItemBase's process-15 branch calls
                    // ordinary singleTapEnd, not the process-16 IsTeleport gate.
                    const auto outputPoint = nativePointToOutputPoint(
                        NativeMapPointerPoint{point->x, point->y});
                    if (outputPoint.has_value()) {
                        selectAt(outputPoint->x, outputPoint->y);
                    }
                    if (statusText_.empty()) {
                        statusText_ =
                            "Process-15 adaptive single tap dispatched through ordinary selection.";
                    }
                    return engine::ProcessHandlerStatus::completed;
                })) {
            lastRuntimeAttachError_ =
                "Failed to register the native Teleporter process-15 deferred tap handler.";
            return false;
        }
        if (!runtime.registerProcessHandler(
                16,
                [this](engine::GameEngineRuntime&,
                       engine::GameEngineHost&) {
                    if (teleporterPromptVisible_ ||
                        teleporterDestinationSelectionVisible_) {
                        return engine::ProcessHandlerStatus::completed;
                    }
                    return engine::ProcessHandlerStatus::failed;
                })) {
            lastRuntimeAttachError_ =
                "Failed to register the native Teleporter destination-selection process-16 handler.";
            return false;
        }
        if (!runtime.registerProcessHandler(
                14,
                [this](engine::GameEngineRuntime& game,
                       engine::GameEngineHost&) {
                    if (!teleporterEffectVisible_) {
                        return engine::ProcessHandlerStatus::failed;
                    }
                    if (teleporterNativeSequenceActive_) {
                        const auto update =
                            teleporterAnimationSequence_.updateOneNativeTick();
                        if (update == hills_and_rivers::game::NativeTeleporterTick::inactive) {
                            statusText_ =
                                "Native Teleporter YAS sequence became inactive before arrival.";
                            return engine::ProcessHandlerStatus::failed;
                        }
                        if (!teleporterAnimationSequence_.isComplete()) {
                            return engine::ProcessHandlerStatus::completed;
                        }
                    } else if (SDL_GetTicks() < teleporterEffectEndMs_) {
                        return engine::ProcessHandlerStatus::completed;
                    }
                    const auto arrival = game.resolveNativeTeleporterArrival();
                    if (!arrival) {
                        statusText_ =
                            "Teleporter arrival is blocked (runtime status " +
                            std::to_string(static_cast<int>(arrival.status)) +
                            "); the temporary army remains pending.";
                        return engine::ProcessHandlerStatus::failed;
                    }
                    teleporterEffectVisible_ = false;
                    teleporterEffectSourceBase_ = -1;
                    teleporterEffectDestinationBase_ = -1;
                    teleporterEffectArmySlot_ = -1;
                    teleporterEffectSoldierAmount_ = 0;
                    teleporterEffectStartMs_ = 0;
                    teleporterEffectEndMs_ = 0;
                    teleporterNativeSequenceActive_ = false;
                    teleporterAnimationSequence_.reset();
                    statusText_ = arrival.status ==
                            engine::NativeTeleporterArrivalStatus::success_merged
                        ? "Teleporter arrived and merged " +
                            std::to_string(arrival.soldierAmount) +
                            " soldiers at Base " +
                            std::to_string(arrival.destinationBaseIndex) + "."
                        : "Teleporter arrived at Base " +
                            std::to_string(arrival.destinationBaseIndex) +
                            "; SetBattle started with " +
                            std::to_string(arrival.soldierAmount) + " soldiers.";
                    return engine::ProcessHandlerStatus::completed;
                })) {
            lastRuntimeAttachError_ =
                "Failed to register the Teleporter ItemEffect process-14 handler.";
            return false;
        }
        lastRuntimeAttachError_.clear();
        return true;
    }

    [[nodiscard]] const std::string& lastRuntimeAttachError() const noexcept {
        return lastRuntimeAttachError_;
    }

    [[nodiscard]] bool storyNextStageRequested() const noexcept {
        return storyNextStageRequested_;
    }

    [[nodiscard]] bool gameEndExitRequested() const noexcept {
        return gameEndExitRequested_;
    }

    [[nodiscard]] bool participantSetupVisible() const noexcept {
        return participantSetupVisible_;
    }

    [[nodiscard]] bool stageConfigVisible() const noexcept {
        return stageConfigVisible_;
    }

    // The standalone Windows viewer opts into the StageConfig step. Tests and
    // embedding hosts retain the previous direct-start behavior by default.
    [[nodiscard]] bool enableStageConfigScreen(bool enabled = true) noexcept {
        if (runtime_ != nullptr) return false;
        stageConfigScreenEnabled_ = enabled;
        return true;
    }

    [[nodiscard]] bool selectBaseByIndex(std::int32_t baseIndex) {
        const auto* map = mapRuntime();
        if (map == nullptr) return false;
        const game::BaseRuntimeRecord* base =
            map->baseRuntime().base(baseIndex);
        if (base == nullptr || !base->occupied()) return false;
        selectSourceBase(baseIndex);
        return selectedBase_ == baseIndex;
    }

    [[nodiscard]] bool setEnteredStateMaskA7EC(
        std::uint32_t mask) noexcept {
        if ((mask & ~std::uint32_t{0x0F}) != 0u ||
            (mask & 0x01u) == 0u) {
            return false;
        }
        enteredStateMaskA7EC_ = mask;
        if (runtime_ != nullptr) {
            runtime_->state().enteredStateMaskA7EC = mask;
        }
        return true;
    }

    [[nodiscard]] resources::EventTextLocalizationLoadReport
    loadEnglishLocalization(
        const std::filesystem::path& englishLprojDirectory,
        std::int32_t mapIndex) {
        const auto report = eventTextLocalization_.loadEnglishDirectory(
            englishLprojDirectory, mapIndex);
        warInfoLookupKey_.reset();
        updateWarInfo();
        if (tutorialMessageNumber_.has_value()) {
            setTutorialMessageNo(*tutorialMessageNumber_);
        }
        return report;
    }

    [[nodiscard]] resources::ItemLocalizationLoadReport
    loadItemLocalization(
        const std::filesystem::path& englishLprojDirectory) {
        return itemLocalization_.loadEnglishDirectory(englishLprojDirectory);
    }

    void clearRuntimeYasAtlasTextures() noexcept {
        for (auto& entry : runtimeYasAtlasTextures_) {
            if (entry.second.texture != nullptr) {
                SDL_DestroyTexture(entry.second.texture);
                entry.second.texture = nullptr;
            }
        }
        runtimeYasAtlasTextures_.clear();
    }

    [[nodiscard]] bool loadRuntimeYasAtlasTextures(
        const std::filesystem::path& englishLprojDirectory,
        const resources::YasAnimationResource& animation) {
        for (const std::string& textureName : animation.textureNames) {
            // YAS reserves empty name slot 0 as a null sentinel. The native
            // title_mov.yas has no texture records referencing that slot.
            if (textureName.empty() ||
                yasAtlasImageIndex(textureName).has_value() ||
                runtimeYasAtlasTextures_.find(textureName) !=
                    runtimeYasAtlasTextures_.end()) {
                continue;
            }

            const std::filesystem::path relative(textureName);
            if (relative.empty() || relative.is_absolute()) {
                yasAtlasTextureError_ =
                    "YAS contains an invalid absolute/empty atlas path.";
                return false;
            }
            for (const auto& part : relative) {
                if (part == "..") {
                    yasAtlasTextureError_ =
                        "YAS atlas path escapes the English.lproj resource directory.";
                    return false;
                }
            }

            // YAS stores only an atlas filename. Most gameplay/story atlases
            // live in English.lproj, while title_mov.yas references the
            // original root-level title_back/title_cha/title_fog sheets.
            // Resolve the localized directory first, then the app root.
            std::filesystem::path pngPath =
                englishLprojDirectory / relative;
            std::error_code fileError;
            if (!std::filesystem::is_regular_file(pngPath, fileError)) {
                pngPath = englishLprojDirectory.parent_path() / relative;
            }
            auto loaded = loadSdlPngTexture(
                renderer_, pngPath, SDL_SCALEMODE_LINEAR);
            if (!loaded) {
                yasAtlasTextureError_ = loaded.error;
                return false;
            }

            RuntimeYasAtlasTexture atlas{};
            atlas.width = loaded.width;
            atlas.height = loaded.height;
            atlas.texture = loaded.texture;
            runtimeYasAtlasTextures_.emplace(textureName, atlas);
        }
        yasAtlasTextureError_.clear();
        return true;
    }

    // The title movie is a real native YAS animation in the app root.
    // Its root-level atlases and English.lproj title-name atlas are resolved
    // by loadRuntimeYasAtlasTextures() using the original loose-file layout.
    [[nodiscard]] bool loadTitleAnimation(
        const std::filesystem::path& resourceDirectory) {
        titleAnimation_.reset();
        titleAnimationCursor_ = {};
        titleAnimationStatus_.clear();
        if (renderer_ == nullptr) {
            titleAnimationStatus_ =
                "title_mov.yas requires an attached SDL renderer.";
            return false;
        }

        const auto loaded = resources::loadYasAnimationFile(
            resourceDirectory / "title_mov.yas");
        if (!loaded || !loaded.resource.has_value()) {
            titleAnimationStatus_ =
                "title_mov.yas failed to parse (error=" +
                std::to_string(static_cast<int>(loaded.error)) + ").";
            return false;
        }
        clearRuntimeYasAtlasTextures();
        if (!loadRuntimeYasAtlasTextures(
                resourceDirectory / "English.lproj", *loaded.resource)) {
            titleAnimationStatus_ =
                "title_mov.yas atlas loading failed: " +
                yasAtlasTextureError_;
            return false;
        }
        titleAnimation_ = *loaded.resource;
        if (!titleAnimationCursor_.start(
                *titleAnimation_, resources::YasPlaybackMode::hold_last_frame)) {
            titleAnimation_.reset();
            titleAnimationStatus_ =
                "title_mov.yas has no playable frames.";
            return false;
        }
        titleAnimationStatus_ =
            "title_mov.yas and all referenced original atlases loaded.";
        return true;
    }

    void advanceTitleAnimation() noexcept {
        if (titleAnimation_.has_value() &&
            titleAnimationCursor_.isPlaying()) {
            (void)titleAnimationCursor_.updateOneNativeTick();
        }
    }

    [[nodiscard]] bool drawTitleAnimationFrame(
        int logicalWidth = 480,
        int logicalHeight = 320) {
        if (renderer_ == nullptr || !titleAnimation_.has_value() ||
            !titleAnimationCursor_.visible() ||
            logicalWidth <= 0 || logicalHeight <= 0) {
            return false;
        }
        const std::vector<resources::YasAnimationDrawOrigin> origins{{
            0.0F, 0.0F
        }};
        const auto plan = resources::buildYasFrameDrawPlan(
            *titleAnimation_, titleAnimationCursor_.frameIndex(), origins);
        return drawYasFrameTextured(
            plan, logicalWidth, logicalHeight, true);
    }

    [[nodiscard]] const std::string& titleAnimationStatus() const noexcept {
        return titleAnimationStatus_;
    }

    [[nodiscard]] SDL_Renderer* renderer() const noexcept {
        return renderer_;
    }

    [[nodiscard]] resources::BinaryPlistStringTableStatus
    loadStoryIntroductionText(
        const std::filesystem::path& englishLprojDirectory) {
        const auto status = storyIntroductionText_.loadFile(
            englishLprojDirectory / "Introduction.strings");
        storyIntroductionLoaded_ =
            status == resources::BinaryPlistStringTableStatus::success;
        return status;
    }

    [[nodiscard]] bool loadStoryStageAnimation(
        const std::filesystem::path& resourceDirectory,
        std::size_t stageIndex) {
        storyStageAnimation_.reset();
        storyStageAnimationStarted_ = false;
        storyStageAnimationCursor_ = {};
        clearRuntimeYasAtlasTextures();
        if (renderer_ == nullptr || stageIndex >= 10u) {
            storyAnimationResourceStatus_ =
                "Story stage animation needs an attached renderer and a valid stage index.";
            return false;
        }
        char filename[24]{};
        std::snprintf(filename, sizeof(filename), "stage%02zu.yas", stageIndex + 1u);
        const auto loaded = resources::loadYasAnimationFile(
            resourceDirectory / "English.lproj" / filename);
        if (!loaded || !loaded.resource.has_value()) {
            storyAnimationResourceStatus_ =
                std::string(filename) + " failed to parse (error=" +
                std::to_string(static_cast<int>(loaded.error)) + ").";
            return false;
        }
        if (!loadRuntimeYasAtlasTextures(
                resourceDirectory / "English.lproj", *loaded.resource)) {
            storyAnimationResourceStatus_ =
                std::string(filename) + " atlas loading failed: " +
                yasAtlasTextureError_;
            return false;
        }
        storyStageAnimation_ = *loaded.resource;
        storyAnimationResourceStatus_ =
            std::string(filename) + " and its original texture atlas loaded.";
        return true;
    }

    [[nodiscard]] bool loadStoryStartAnimation(
        const std::filesystem::path& resourceDirectory) {
        storyStartAnimation_.reset();
        storyStartAnimationStarted_ = false;
        storyStartAnimationCursor_ = {};
        if (renderer_ == nullptr) {
            storyAnimationResourceStatus_ =
                "Story start animation needs an attached renderer.";
            return false;
        }
        const auto loaded = resources::loadYasAnimationFile(
            resourceDirectory / "English.lproj" / "b_start_001.yas");
        if (!loaded || !loaded.resource.has_value()) {
            storyAnimationResourceStatus_ =
                "b_start_001.yas failed to parse (error=" +
                std::to_string(static_cast<int>(loaded.error)) + ").";
            return false;
        }
        if (!loadRuntimeYasAtlasTextures(
                resourceDirectory / "English.lproj", *loaded.resource)) {
            storyAnimationResourceStatus_ =
                "b_start_001.yas atlas loading failed: " +
                yasAtlasTextureError_;
            return false;
        }
        storyStartAnimation_ = *loaded.resource;
        storyAnimationResourceStatus_ =
            "b_start_001.yas and its original texture atlas loaded.";
        return true;
    }

    [[nodiscard]] const std::string& storyAnimationResourceStatus() const noexcept {
        return storyAnimationResourceStatus_;
    }

    void setMapResourceDirectory(const std::filesystem::path& directory) {
        if (mapResourceDirectory_ == directory) return;
        audio_.shutdown();
        clearGameplaySpriteTextures();
        clearRuntimeYasAtlasTextures();
        for (SDL_Texture*& texture : mapTileTextures_) {
            if (texture != nullptr) {
                SDL_DestroyTexture(texture);
                texture = nullptr;
            }
        }
        for (auto& image : mapTileImages_) image = {};
        clearRuntimeYasAtlasTextures();
        mapResourceDirectory_ = directory;
        nextMapTileIndex_ = 0u;
        mapTextureStatus_.clear();
    }

    [[nodiscard]] bool loadNativeMapTextures() {
        if (runtime_ == nullptr || mapResourceDirectory_.empty()) {
            mapTextureStatus_ = "map texture loading has no runtime or resource root";
            return false;
        }
        while (nextMapTileIndex_ < mapTileImages_.size()) {
            const std::size_t before = nextMapTileIndex_;
            loadMapTexture();
            if (nextMapTileIndex_ == before) return false;
        }
        if (renderer_ == nullptr) return false;
        for (std::size_t index = 0; index < mapTileImages_.size(); ++index) {
            if (mapTileTextures_[index] == nullptr &&
                !uploadMapTileTexture(index)) {
                return false;
            }
        }
        for (SDL_Texture* texture : mapTileTextures_) {
            if (texture == nullptr) return false;
        }
        mapTextureStatus_ = "loaded and uploaded all 16 native PVR map tiles";
        return true;
    }

    [[nodiscard]] const std::string& mapTextureStatus() const noexcept {
        return mapTextureStatus_;
    }

    // Read the original standard PNG sprites directly from the loose game
    // resource tree. No generated bitmap sidecars are required.
    [[nodiscard]] bool loadNativeGameplaySprites(
        const std::filesystem::path& resourceDirectory) {
        clearGameplaySpriteTextures();
        if (renderer_ == nullptr || resourceDirectory.empty()) {
            gameplaySpriteStatus_ =
                "gameplay sprite loading requires an attached SDL renderer and resource root";
            return false;
        }

        const auto loadTexture = [&](const char* filename,
                                     SDL_Texture*& destination) {
            const auto path = resourceDirectory / filename;
            auto loaded = loadSdlPngTexture(
                renderer_, path, SDL_SCALEMODE_NEAREST);
            if (!loaded) {
                gameplaySpriteStatus_ = loaded.error;
                return false;
            }
            destination = loaded.texture;
            return true;
        };

        if (!loadTexture("base.png", baseNeutralTexture_)) {
            const std::string failure = gameplaySpriteStatus_;
            clearGameplaySpriteTextures();
            gameplaySpriteStatus_ = failure;
            return false;
        }
        constexpr std::array<const char*, 4> baseFiles{{
            "base_r.png", "base_b.png", "base_y.png", "base_p.png"
        }};
        constexpr std::array<const char*, 4> infantryFiles{{
            "heisi_m_r.png", "heisi_m_b.png",
            "heisi_m_y.png", "heisi_m_p.png"
        }};
        for (std::size_t state = 0; state < baseOwnerTextures_.size(); ++state) {
            if (!loadTexture(baseFiles[state], baseOwnerTextures_[state]) ||
                !loadTexture(infantryFiles[state], infantryTextures_[state])) {
                const std::string failure = gameplaySpriteStatus_;
                clearGameplaySpriteTextures();
                gameplaySpriteStatus_ = failure;
                return false;
            }
        }

        gameplaySpriteStatus_ =
            "loaded original base and four owner-coloured infantry sprites";
        return true;
    }

    [[nodiscard]] const std::string& gameplaySpriteStatus() const noexcept {
        return gameplaySpriteStatus_;
    }

    // getAnimationFileName(6/12/13) resolves the native inbound/move/outbound
    // Teleporter resources. Their original effect_001/effect_003 atlases are
    // embedded by the SDL3 build from the companion files repository.
    [[nodiscard]] bool loadNativeTeleporterAnimationResources(
        const std::filesystem::path& resourceDirectory) {
        teleporterAnimationSequence_.reset();
        teleporterNativeSequenceActive_ = false;
        teleporterYasAssetsLoaded_ = false;
        teleporterInboundYas_.reset();
        teleporterMoveYas_.reset();
        teleporterOutboundYas_.reset();
        teleporterAnimationResourceStatus_.clear();
        teleporterAnimationMissingAtlases_.clear();

        const auto inbound = resources::loadYasAnimationFile(
            resourceDirectory / std::string(resources::nativeItemEffectAssetForSelector(6)->animationFileName));
        if (!inbound) {
            teleporterAnimationResourceStatus_ =
                std::string(resources::nativeItemEffectAssetForSelector(6)->animationFileName) +
                " failed to load (YAS status " +
                std::to_string(static_cast<int>(inbound.error)) + ").";
            return false;
        }
        const auto move = resources::loadYasAnimationFile(
            resourceDirectory / std::string(resources::nativeItemEffectAssetForSelector(12)->animationFileName));
        if (!move) {
            teleporterAnimationResourceStatus_ =
                std::string(resources::nativeItemEffectAssetForSelector(12)->animationFileName) +
                " failed to load (YAS status " +
                std::to_string(static_cast<int>(move.error)) + ").";
            return false;
        }
        const auto outbound = resources::loadYasAnimationFile(
            resourceDirectory / std::string(resources::nativeItemEffectAssetForSelector(13)->animationFileName));
        if (!outbound) {
            teleporterAnimationResourceStatus_ =
                std::string(resources::nativeItemEffectAssetForSelector(13)->animationFileName) +
                " failed to load (YAS status " +
                std::to_string(static_cast<int>(outbound.error)) + ").";
            return false;
        }

        teleporterInboundYas_ = std::move(*inbound.resource);
        teleporterMoveYas_ = std::move(*move.resource);
        teleporterOutboundYas_ = std::move(*outbound.resource);
        teleporterYasAssetsLoaded_ = true;

        const auto inspectTextureNames =
            [this, &resourceDirectory](
                const resources::YasAnimationResource& animation) {
                for (const std::string& textureName : animation.textureNames) {
                    if (textureName.empty()) continue;
                    std::error_code existsError;
                    const bool exists = hasEmbeddedYasAtlas(textureName) ||
                        std::filesystem::exists(
                            resourceDirectory / textureName, existsError);
                    if (!exists || existsError) {
                        if (std::find(
                                teleporterAnimationMissingAtlases_.begin(),
                                teleporterAnimationMissingAtlases_.end(),
                                textureName) ==
                            teleporterAnimationMissingAtlases_.end()) {
                            teleporterAnimationMissingAtlases_.push_back(
                                textureName);
                        }
                    }
                }
            };
        inspectTextureNames(*teleporterInboundYas_);
        inspectTextureNames(*teleporterMoveYas_);
        inspectTextureNames(*teleporterOutboundYas_);

        teleporterAnimationResourceStatus_ =
            "Native YAS loaded: inbound " +
            std::to_string(teleporterInboundYas_->frames.size()) +
            ", move " + std::to_string(teleporterMoveYas_->frames.size()) +
            ", outbound " +
            std::to_string(teleporterOutboundYas_->frames.size()) +
            " frames.";
        if (!teleporterAnimationMissingAtlases_.empty()) {
            teleporterAnimationResourceStatus_ +=
                " Missing effect atlas: ";
            for (std::size_t i = 0;
                 i < teleporterAnimationMissingAtlases_.size(); ++i) {
                if (i != 0u) teleporterAnimationResourceStatus_ += ", ";
                teleporterAnimationResourceStatus_ +=
                    teleporterAnimationMissingAtlases_[i];
            }
            teleporterAnimationResourceStatus_ +=
                "; SDL projects the active YAS frame geometry until its atlas is available.";
        } else {
            teleporterAnimationResourceStatus_ +=
                " Original effect atlases are embedded for textured SDL frames.";
        }
        return true;
    }


    // The native raw selector chooses the one-shot YAS clip; Hold and Shield
    // also use selectors 10 and 11 through their dedicated loop methods.
    [[nodiscard]] bool loadNativeItemEffectAnimationResources(
        const std::filesystem::path& resourceDirectory) {
        nativeItemEffectYasAssetsLoaded_ = false;
        for (auto& animation : nativeItemUseYas_) animation.reset();
        nativeHoldYas_.reset();
        nativeShieldYas_.reset();
        nativeItemEffectAnimationMissingAtlases_.clear();
        nativeItemEffectAnimationResourceStatus_.clear();
        genericItemEffectAnimation_.reset();
        holdItemEffectAnimation_.reset();
        shieldItemEffectAnimation_.reset();
        activeNativeItemEffectSelector_ = -1;
        lastNativeItemEffectPresentationGeneration_ = 0u;

        const auto loadSelector = [this, &resourceDirectory](
            std::int32_t selector,
            std::optional<resources::YasAnimationResource>& destination) {
            const auto* asset =
                resources::nativeItemEffectAssetForSelector(selector);
            if (asset == nullptr) {
                nativeItemEffectAnimationResourceStatus_ =
                    "Native ItemEffect selector " + std::to_string(selector) +
                    " is absent from the confirmed asset catalog.";
                return false;
            }
            const auto loaded = resources::loadYasAnimationFile(
                resourceDirectory / std::string(asset->animationFileName));
            if (!loaded) {
                nativeItemEffectAnimationResourceStatus_ =
                    std::string(asset->animationFileName) +
                    " failed to load (YAS status " +
                    std::to_string(static_cast<int>(loaded.error)) + ").";
                return false;
            }
            if (!resources::yasAnimationUsesNativeItemEffectAsset(
                    *loaded.resource, *asset)) {
                nativeItemEffectAnimationResourceStatus_ =
                    std::string(asset->animationFileName) +
                    " does not reference its native " +
                    std::string(asset->textureFileName) + " atlas.";
                return false;
            }
            destination = std::move(*loaded.resource);
            return true;
        };

        // Game::UseItem sends selectors 0..4 through setPositions;
        // selectors 8 and 9 use setPosition on one selected base.
        constexpr std::array<std::int32_t, 7> oneShotSelectors{{
            0, 1, 2, 3, 4, 8, 9
        }};
        for (const std::int32_t selector : oneShotSelectors) {
            if (!loadSelector(
                    selector,
                    nativeItemUseYas_[static_cast<std::size_t>(selector)])) {
                return false;
            }
        }
        if (!loadSelector(10, nativeHoldYas_) ||
            !loadSelector(11, nativeShieldYas_)) {
            return false;
        }

        const auto inspectEmbeddedAtlas =
            [this](const resources::YasAnimationResource& animation) {
                for (const std::string& textureName : animation.textureNames) {
                    if (textureName.empty() || hasEmbeddedYasAtlas(textureName)) {
                        continue;
                    }
                    if (std::find(
                            nativeItemEffectAnimationMissingAtlases_.begin(),
                            nativeItemEffectAnimationMissingAtlases_.end(),
                            textureName) ==
                        nativeItemEffectAnimationMissingAtlases_.end()) {
                        nativeItemEffectAnimationMissingAtlases_.push_back(
                            textureName);
                    }
                }
            };
        for (const auto& animation : nativeItemUseYas_) {
            if (animation.has_value()) inspectEmbeddedAtlas(*animation);
        }
        inspectEmbeddedAtlas(*nativeHoldYas_);
        inspectEmbeddedAtlas(*nativeShieldYas_);
        nativeItemEffectYasAssetsLoaded_ = true;

        nativeItemEffectAnimationResourceStatus_ =
            "Native one-shot ItemEffect selectors 0-4, 8 and 9 loaded; "
            "Hold selector 10 loaded " +
            std::to_string(nativeHoldYas_->frames.size()) +
            "; Shield selector 11 loaded " +
            std::to_string(nativeShieldYas_->frames.size()) + " frames.";
        if (!nativeItemEffectAnimationMissingAtlases_.empty()) {
            nativeItemEffectAnimationResourceStatus_ +=
                " Missing embedded atlas: ";
            for (std::size_t i = 0;
                 i < nativeItemEffectAnimationMissingAtlases_.size(); ++i) {
                if (i != 0u) nativeItemEffectAnimationResourceStatus_ += ", ";
                nativeItemEffectAnimationResourceStatus_ +=
                    nativeItemEffectAnimationMissingAtlases_[i];
            }
            nativeItemEffectAnimationResourceStatus_ +=
                "; SDL uses the original YAS frame geometry fallback.";
        } else {
            nativeItemEffectAnimationResourceStatus_ +=
                " Original effect_001/effect_002/effect_003/effect_004 atlases are embedded.";
        }
        return true;
    }

    [[nodiscard]] const std::string&
    nativeItemEffectAnimationResourceStatus() const noexcept {
        return nativeItemEffectAnimationResourceStatus_;
    }

    // GameEngineRuntime calls this once per Game::update, including while
    // EventText blocks the current process handler. The owned map/runtime
    // remains the only source of active Hold/Shield timers and draw origins.
    void updateNativeItemEffectPresentation() override {
        if (runtime_ == nullptr || !nativeItemEffectYasAssetsLoaded_ ||
            !nativeHoldYas_.has_value() || !nativeShieldYas_.has_value()) {
            return;
        }
        // Only selectors present in the native setPositions/setPosition
        // dispatch are required. The ten-slot array deliberately keeps
        // selector values as indices, so absent selectors 5..7 stay empty.
        constexpr std::array<std::int32_t, 7> requiredSelectors{{
            0, 1, 2, 3, 4, 8, 9
        }};
        for (const std::int32_t selector : requiredSelectors) {
            if (!nativeItemUseYas_[static_cast<std::size_t>(selector)].has_value()) {
                return;
            }
        }

        const auto& itemEffectRequest =
            runtime_->nativeItemEffectPresentationRequest();
        if (itemEffectRequest.has_value() &&
            itemEffectRequest->generation != lastNativeItemEffectPresentationGeneration_) {
            const resources::YasAnimationResource* selectorAnimation = nullptr;
            switch (itemEffectRequest->selector) {
            case 0:
            case 1:
            case 2:
            case 3:
            case 4:
            case 8:
            case 9:
                if (nativeItemUseYas_[
                        static_cast<std::size_t>(itemEffectRequest->selector)]
                        .has_value()) {
                    selectorAnimation = &*nativeItemUseYas_[
                        static_cast<std::size_t>(itemEffectRequest->selector)];
                }
                break;
            default:
                break;
            }

            // ItemEffect::play(int) receives Game::UseItem's category selector.
            // Tier IDs have already been reduced by the native dispatcher; do
            // not substitute a different clip when a selector is unsupported.
            if (selectorAnimation != nullptr) {
                auto itemPositions =
                    (itemEffectRequest->selector == 8 ||
                     itemEffectRequest->selector == 9)
                        ? game::collectNativeSingleBaseItemEffectPosition(
                              runtime_->mapRuntime(), itemEffectRequest->baseIndex)
                        : game::collectNativeOwnedBaseItemEffectPositions(
                              runtime_->mapRuntime(), itemEffectRequest->stateIndex);
                if (itemPositions) {
                    if (itemPositions.origins.empty()) {
                        genericItemEffectAnimation_.setOrigins({});
                        activeNativeItemEffectSelector_ = -1;
                    } else {
                        (void)genericItemEffectAnimation_.start(
                            *selectorAnimation, std::move(itemPositions.origins),
                            resources::YasPlaybackMode::play_once_and_hide);
                        activeNativeItemEffectSelector_ = itemEffectRequest->selector;
                    }
                } else {
                    genericItemEffectAnimation_.setOrigins({});
                    activeNativeItemEffectSelector_ = -1;
                }
            } else {
                genericItemEffectAnimation_.setOrigins({});
                activeNativeItemEffectSelector_ = -1;
            }
            lastNativeItemEffectPresentationGeneration_ =
                itemEffectRequest->generation;
        }
        if (genericItemEffectAnimation_.snapshot().active) {
            (void)genericItemEffectAnimation_.updateOneNativeTick();
        }

        auto hold = game::collectNativeHoldEffectPositions(
            runtime_->mapRuntime());
        if (hold) {
            if (hold.origins.empty()) {
                holdItemEffectAnimation_.setOrigins({});
            } else if (!holdItemEffectAnimation_.snapshot().active) {
                (void)holdItemEffectAnimation_.start(
                    *nativeHoldYas_, std::move(hold.origins));
            } else {
                holdItemEffectAnimation_.setOrigins(std::move(hold.origins));
            }
            if (holdItemEffectAnimation_.snapshot().active) {
                (void)holdItemEffectAnimation_.updateOneNativeTick();
            }
        } else {
            // Missing live source fields must never leave a stale visual on screen.
            holdItemEffectAnimation_.setOrigins({});
        }

        auto shield = game::collectNativeShieldEffectPositions(
            runtime_->mapRuntime());
        if (shield) {
            if (shield.origins.empty()) {
                shieldItemEffectAnimation_.setOrigins({});
            } else if (!shieldItemEffectAnimation_.snapshot().active) {
                (void)shieldItemEffectAnimation_.start(
                    *nativeShieldYas_, std::move(shield.origins));
            } else {
                shieldItemEffectAnimation_.setOrigins(std::move(shield.origins));
            }
            if (shieldItemEffectAnimation_.snapshot().active) {
                (void)shieldItemEffectAnimation_.updateOneNativeTick();
            }
        } else {
            shieldItemEffectAnimation_.setOrigins({});
        }
    }


    // The mode-0 Game-owned CannonAnimation uses target -> shot -> hit.
    // These YAS files are siblings of freemap.dat. cannon_001.png is embedded
    // from the original companion resource repository by the SDL3 build.
    [[nodiscard]] bool loadNativeCannonAnimationResources(
        const std::filesystem::path& resourceDirectory) {
        cannonAnimationSequence_.reset();
        cannonNativeSequenceActive_ = false;
        cannonYasAssetsLoaded_ = false;
        cannonTargetYas_.reset();
        cannonShotYas_.reset();
        cannonHitYas_.reset();
        cannonAnimationMissingAtlases_.clear();
        cannonAnimationResourceStatus_.clear();

        const auto target = resources::loadYasAnimationFile(
            resourceDirectory / "c_tar_001.yas");
        if (!target) {
            cannonAnimationResourceStatus_ =
                "c_tar_001.yas failed to load (YAS status " +
                std::to_string(static_cast<int>(target.error)) + ").";
            return false;
        }
        const auto shot = resources::loadYasAnimationFile(
            resourceDirectory / "c_sho_001.yas");
        if (!shot) {
            cannonAnimationResourceStatus_ =
                "c_sho_001.yas failed to load (YAS status " +
                std::to_string(static_cast<int>(shot.error)) + ").";
            return false;
        }
        const auto hit = resources::loadYasAnimationFile(
            resourceDirectory / "c_hit_001.yas");
        if (!hit) {
            cannonAnimationResourceStatus_ =
                "c_hit_001.yas failed to load (YAS status " +
                std::to_string(static_cast<int>(hit.error)) + ").";
            return false;
        }

        cannonTargetYas_ = std::move(*target.resource);
        cannonShotYas_ = std::move(*shot.resource);
        cannonHitYas_ = std::move(*hit.resource);
        cannonYasAssetsLoaded_ = true;

        for (const auto* animation : {
                 &*cannonTargetYas_, &*cannonShotYas_, &*cannonHitYas_}) {
            for (const std::string& textureName : animation->textureNames) {
                if (textureName.empty()) continue;
                std::error_code existsError;
                if (!hasEmbeddedYasAtlas(textureName) &&
                    (!std::filesystem::exists(
                         resourceDirectory / textureName, existsError) ||
                     existsError)) {
                    if (std::find(
                            cannonAnimationMissingAtlases_.begin(),
                            cannonAnimationMissingAtlases_.end(),
                            textureName) ==
                        cannonAnimationMissingAtlases_.end()) {
                        cannonAnimationMissingAtlases_.push_back(textureName);
                    }
                }
            }
        }

        cannonAnimationResourceStatus_ =
            "Native Cannon YAS loaded: target " +
            std::to_string(cannonTargetYas_->frames.size()) +
            ", shot " + std::to_string(cannonShotYas_->frames.size()) +
            ", hit " + std::to_string(cannonHitYas_->frames.size()) +
            " frames (mode 0 target -> shot -> hit).";
        if (!cannonAnimationMissingAtlases_.empty()) {
            cannonAnimationResourceStatus_ += " Missing atlas: ";
            for (std::size_t i = 0;
                 i < cannonAnimationMissingAtlases_.size(); ++i) {
                if (i != 0u) cannonAnimationResourceStatus_ += ", ";
                cannonAnimationResourceStatus_ +=
                    cannonAnimationMissingAtlases_[i];
            }
            cannonAnimationResourceStatus_ +=
                "; SDL projects native YAS frame geometry until the cannon atlas is available.";
        } else {
            cannonAnimationResourceStatus_ +=
                " Original cannon atlas is embedded for textured SDL frames.";
        }
        return true;
    }

    [[nodiscard]] const std::string&
    nativeCannonAnimationResourceStatus() const noexcept {
        return cannonAnimationResourceStatus_;
    }

    // Script::playLava owns the second Game CannonAnimation at +0x4B68:
    // mode1 shot c_sho_001 -> hit c_hit_002. This is independent from the
    // mode0 target/shot/hit clip trio used by the first Cannon owner.
    [[nodiscard]] bool loadNativeLavaCannonAnimationResources(
        const std::filesystem::path& resourceDirectory) {
        lavaCannonAnimationSequence_.reset();
        lavaCannonNativeSequenceActive_ = false;
        lavaCannonFallbackActive_ = false;
        lavaCannonShotYas_.reset();
        lavaCannonHitYas_.reset();
        lavaCannonAnimationMissingAtlases_.clear();
        lavaCannonAnimationResourceStatus_.clear();

        const auto shot = resources::loadYasAnimationFile(
            resourceDirectory / "c_sho_001.yas");
        if (!shot) {
            lavaCannonAnimationResourceStatus_ =
                "c_sho_001.yas failed to load (YAS status " +
                std::to_string(static_cast<int>(shot.error)) + ").";
            return false;
        }
        const auto hit = resources::loadYasAnimationFile(
            resourceDirectory / "c_hit_002.yas");
        if (!hit) {
            lavaCannonAnimationResourceStatus_ =
                "c_hit_002.yas failed to load (YAS status " +
                std::to_string(static_cast<int>(hit.error)) + ").";
            return false;
        }

        lavaCannonShotYas_ = std::move(*shot.resource);
        lavaCannonHitYas_ = std::move(*hit.resource);
        for (const auto* animation : {
                 &*lavaCannonShotYas_, &*lavaCannonHitYas_}) {
            for (const std::string& textureName : animation->textureNames) {
                if (textureName.empty()) continue;
                std::error_code existsError;
                if (!hasEmbeddedYasAtlas(textureName) &&
                    (!std::filesystem::exists(
                         resourceDirectory / textureName, existsError) ||
                     existsError)) {
                    if (std::find(
                            lavaCannonAnimationMissingAtlases_.begin(),
                            lavaCannonAnimationMissingAtlases_.end(),
                            textureName) ==
                        lavaCannonAnimationMissingAtlases_.end()) {
                        lavaCannonAnimationMissingAtlases_.push_back(
                            textureName);
                    }
                }
            }
        }

        lavaCannonAnimationResourceStatus_ =
            "Native playLava mode1 YAS loaded: shot " +
            std::to_string(lavaCannonShotYas_->frames.size()) +
            ", hit " + std::to_string(lavaCannonHitYas_->frames.size()) +
            " frames.";
        if (!lavaCannonAnimationMissingAtlases_.empty()) {
            lavaCannonAnimationResourceStatus_ += " Missing atlas: ";
            for (std::size_t i = 0;
                 i < lavaCannonAnimationMissingAtlases_.size(); ++i) {
                if (i != 0u) lavaCannonAnimationResourceStatus_ += ", ";
                lavaCannonAnimationResourceStatus_ +=
                    lavaCannonAnimationMissingAtlases_[i];
            }
            lavaCannonAnimationResourceStatus_ +=
                "; textured frames use native vector positions when their atlas is available.";
        } else {
            lavaCannonAnimationResourceStatus_ +=
                " Original cannon_001.png is embedded for textured SDL frames.";
        }
        return true;
    }

    [[nodiscard]] const std::string&
    nativeLavaCannonAnimationResourceStatus() const noexcept {
        return lavaCannonAnimationResourceStatus_;
    }

    // BombAnimation owns a single one-shot c_hit_001 child. It shares the
    // asset with Cannon mode0, but its playback clock is independent and
    // advances from Game::updateBombItem().

    [[nodiscard]] bool loadNativeBombAnimationResources(
        const std::filesystem::path& resourceDirectory) {
        bombAnimationSequence_.reset();
        bombAnimationNativeSequenceActive_ = false;
        bombHitYas_.reset();
        bombAnimationMissingAtlases_.clear();
        bombAnimationResourceStatus_.clear();

        const auto hit = resources::loadYasAnimationFile(
            resourceDirectory / "c_hit_001.yas");
        if (!hit) {
            bombAnimationResourceStatus_ =
                "c_hit_001.yas failed to load (YAS status " +
                std::to_string(static_cast<int>(hit.error)) + ").";
            return false;
        }

        bombHitYas_ = std::move(*hit.resource);
        for (const std::string& textureName : bombHitYas_->textureNames) {
            if (textureName.empty()) continue;
            std::error_code existsError;
            if (!hasEmbeddedYasAtlas(textureName) &&
                (!std::filesystem::exists(
                     resourceDirectory / textureName, existsError) ||
                 existsError)) {
                if (std::find(
                        bombAnimationMissingAtlases_.begin(),
                        bombAnimationMissingAtlases_.end(),
                        textureName) == bombAnimationMissingAtlases_.end()) {
                    bombAnimationMissingAtlases_.push_back(textureName);
                }
            }
        }

        bombAnimationResourceStatus_ =
            "Native BombAnimation YAS loaded: c_hit_001, " +
            std::to_string(bombHitYas_->frames.size()) +
            " frames (one-shot mode 1).";
        if (!bombAnimationMissingAtlases_.empty()) {
            bombAnimationResourceStatus_ += " Missing atlas: ";
            for (std::size_t i = 0;
                 i < bombAnimationMissingAtlases_.size(); ++i) {
                if (i != 0u) bombAnimationResourceStatus_ += ", ";
                bombAnimationResourceStatus_ += bombAnimationMissingAtlases_[i];
            }
            bombAnimationResourceStatus_ +=
                "; SDL projects c_hit_001 texture-record geometry while its atlas is missing.";
        } else {
            bombAnimationResourceStatus_ +=
                " Original cannon atlas is embedded for textured SDL frames.";
        }
        return true;
    }

    [[nodiscard]] const std::string&
    nativeBombAnimationResourceStatus() const noexcept {
        return bombAnimationResourceStatus_;
    }

    [[nodiscard]] const std::string&
    nativeTeleporterAnimationResourceStatus() const noexcept {
        return teleporterAnimationResourceStatus_;
    }

    // Consume only the presentation requests produced by native ItemDrop.
    // StateData/base mutations have already happened in GameEngineRuntime.
    // The viewer displays the localized item name; it deliberately omits an
    // ItemText template while its native [sec]/[rate]/[num] macro is unresolved.
    [[nodiscard]] bool presentNativeItemDrop(
        const engine::NativeItemDropResult& result) {
        if (result.status != engine::NativeItemDropStatus::success ||
            !result.activeStateMatchKnown ||
            !result.activeOwnerPresentationRequested ||
            result.inventoryStateIndex < 0 ||
            result.inventoryStateIndex >=
                static_cast<std::int32_t>(game::kStateCount) ||
            !result.requestedDialogMode.has_value() ||
            *result.requestedDialogMode != 3 ||
            !result.requestedItemGetStyle.has_value() ||
            *result.requestedItemGetStyle != 4 ||
            !result.requestedGameA880.has_value() ||
            (*result.requestedGameA880 != 0 &&
             *result.requestedGameA880 != 1) ||
            (*result.requestedGameA880 != 0) != result.inventoryFull ||
            !result.requestedGameA884.has_value() ||
            *result.requestedGameA884 < 0) {
            return false;
        }

        itemGetId_ = *result.requestedGameA884;
        itemGetRewardItemId_ = itemGetId_;
        itemGetInventoryStateIndex_ = result.inventoryStateIndex;
        itemReplaceSelectedSlot_ = 0;
        itemReplaceSlotLabels_.fill({});
        itemFullMessageVisible_ = false;
        itemReplacementVisible_ = false;
        itemGetName_ = "Item ID " + std::to_string(itemGetId_);
        itemGetDescription_.reset();
        itemGetDescriptionOmittedForNativeMacro_ = false;
        itemGetInventoryFull_ =
            result.requestedGameA880.has_value() &&
            *result.requestedGameA880 != 0;
        itemGetSoundEffect_ = result.requestedSoundEffect;
        itemGetSendStateDataRequested_ = result.requestedSendStateData;

        const auto localized = itemLocalization_.lookup(itemGetId_);
        if (localized && localized.name.has_value()) {
            itemGetName_.assign(localized.name->data(), localized.name->size());
            if (localized.descriptionReadyForPresentation() &&
                localized.descriptionTemplate.has_value()) {
                itemGetDescription_ = std::string(
                    localized.descriptionTemplate->data(),
                    localized.descriptionTemplate->size());
            } else if (localized.descriptionHasUnresolvedNativeMacro) {
                itemGetDescriptionOmittedForNativeMacro_ = true;
            }
        }

        itemGetVisible_ = true;
        statusText_ = "ItemGet displayed: " + itemGetName_ + ".";
        if (itemGetSoundEffect_.has_value()) {
            playSoundEffect(*itemGetSoundEffect_);
            if (!lastSoundEffectPlaybackError_.empty()) {
                statusText_ += " SE playback unavailable: " +
                    lastSoundEffectPlaybackError_;
            }
        }
        if (itemGetSendStateDataRequested_) {
            statusText_ += " Native sendStateData request is not connected.";
        }
        return true;
    }

    [[nodiscard]] bool itemGetVisible() const noexcept {
        return itemGetVisible_;
    }

    [[nodiscard]] bool itemFullMessageVisible() const noexcept {
        return itemFullMessageVisible_;
    }

    [[nodiscard]] bool itemReplacementVisible() const noexcept {
        return itemReplacementVisible_;
    }

    [[nodiscard]] std::int32_t itemReplacementSelectedSlot() const noexcept {
        return itemReplaceSelectedSlot_;
    }

    void dismissItemGetPresentation() noexcept {
        itemGetVisible_ = false;
        if (itemGetInventoryFull_) {
            itemFullMessageVisible_ = true;
        }
    }

    [[nodiscard]] bool attachWindow(SDL_Window* window) {
        if (window == nullptr) {
            lastRendererError_ = "SDL window is null";
            return false;
        }
        destroyRenderer();
        renderer_ = SDL_CreateRenderer(window, nullptr);
        if (renderer_ == nullptr) {
            lastRendererError_ = SDL_GetError();
            return false;
        }
        window_ = window;
        (void)SDL_SetRenderVSync(renderer_, 1);
        if (!createEventTextButtonTextures() ||
            !createEventTextWindowTexture() ||
            !createEventTextFaceTextures()) {
            lastRendererError_ = SDL_GetError();
            destroyRenderer();
            return false;
        }
        yasAtlasTextureError_.clear();
        if (!createYasAtlasTextures()) {
            yasAtlasTextureError_ = SDL_GetError();
        }
        for (std::size_t index = 0; index < mapTileImages_.size(); ++index) {
            if (!mapTileImages_[index].rgba.empty() &&
                !uploadMapTileTexture(index)) {
                mapTextureStatus_ = "map tile texture upload failed: " +
                    std::string(SDL_GetError());
                break;
            }
        }
        // Audio is optional and must never prevent the playable renderer from
        // starting. Its files are resolved directly from this loose resource
        // root, after SDL video/events have been initialized by Application.
        (void)audio_.initialize(mapResourceDirectory_);
        loadNativeAudioVolumePreference();
        lastRendererError_.clear();
        return true;
    }

    void destroyRenderer() noexcept {
        cancelEventTextPointer();
        clearEventTextRasterTextures();
        clearGameplaySpriteTextures();
        clearRuntimeYasAtlasTextures();
        titleAnimation_.reset();
        titleAnimationCursor_ = {};
        if (skipButtonTexture_ != nullptr) {
            SDL_DestroyTexture(skipButtonTexture_);
            skipButtonTexture_ = nullptr;
        }
        if (logButtonTexture_ != nullptr) {
            SDL_DestroyTexture(logButtonTexture_);
            logButtonTexture_ = nullptr;
        }
        if (eventTextWindowTexture_ != nullptr) {
            SDL_DestroyTexture(eventTextWindowTexture_);
            eventTextWindowTexture_ = nullptr;
        }
        for (SDL_Texture*& texture : eventTextFaceTextures_) {
            if (texture != nullptr) {
                SDL_DestroyTexture(texture);
                texture = nullptr;
            }
        }
        for (SDL_Texture*& texture : yasAtlasTextures_) {
            if (texture != nullptr) {
                SDL_DestroyTexture(texture);
                texture = nullptr;
            }
        }
        for (SDL_Texture*& texture : mapTileTextures_) {
            if (texture != nullptr) {
                SDL_DestroyTexture(texture);
                texture = nullptr;
            }
        }
        if (renderer_ != nullptr) {
            SDL_DestroyRenderer(renderer_);
            renderer_ = nullptr;
        }
        window_ = nullptr;
    }

    [[nodiscard]] const std::string& lastRendererError() const noexcept {
        return lastRendererError_;
    }

    [[nodiscard]] bool audioReady() const noexcept {
        return audio_.ready();
    }

    [[nodiscard]] bool setNativeAudioVolume(float volume) noexcept {
        return audio_.setNativeVolume(volume);
    }

    [[nodiscard]] float nativeAudioVolume() const noexcept {
        return audio_.nativeVolume();
    }

    [[nodiscard]] bool saveNativeAudioVolumePreference() const {
        if (!audioVolumePreferenceStoreReady_) return false;
        return audioVolumePreferenceStore_.save(audio_.nativeVolume());
    }

    [[nodiscard]] bool audioSettingsVisible() const noexcept {
        return audioSettingsVisible_;
    }

    [[nodiscard]] const std::string& audioStatus() const noexcept {
        return audio_.status();
    }

    [[nodiscard]] const std::string& audioError() const noexcept {
        return audio_.lastError();
    }

    void updateAudio() noexcept {
        audio_.updateBackgroundMusic();
        (void)tryStartPendingBgmPlayback();
    }

    void shutdownAudio() noexcept {
        audio_.shutdown();
    }

    [[nodiscard]] std::int32_t selectedBase() const noexcept {
        return selectedBase_;
    }

    [[nodiscard]] std::int32_t targetBase() const noexcept {
        return targetBase_;
    }

    [[nodiscard]] const std::string& statusText() const noexcept {
        return statusText_;
    }

    static constexpr std::uint64_t kAutomaticBattleRoundIntervalMs = 1000u;

    [[nodiscard]] bool automaticBattlesEnabled() const noexcept {
        return automaticBattlesEnabled_;
    }

    [[nodiscard]] std::uint64_t automaticBattleClockMs() const noexcept {
        return lastAutomaticBattleUpdateMs_;
    }

    [[nodiscard]] std::int32_t managerFramesPerSecondForNativeItemCadence()
        const noexcept {
        if (managerFpsA138_ <= 1.0F) return 1;
        const double bounded = std::min(
            static_cast<double>(managerFpsA138_),
            static_cast<double>(std::numeric_limits<std::int32_t>::max()));
        return static_cast<std::int32_t>(bounded);
    }

    // One playable-test combat step per second, scanning every active battle.
    // The caller supplies SDL's monotonic clock so tests can drive the exact
    // same runtime path without sleeping. This is explicitly a port pacing
    // policy, not a claim about native AttackAnimation frame timing.
    [[nodiscard]] bool updateAutomaticBattles(std::uint64_t nowMs) {
        if (runtime_ == nullptr || !automaticBattlesEnabled_) return false;
        if (runtime_->state().dialogModeA87C.has_value() &&
            *runtime_->state().dialogModeA87C != 0) {
            return false;
        }
        if (nowMs < lastAutomaticBattleUpdateMs_) {
            lastAutomaticBattleUpdateMs_ = nowMs;
            return false;
        }
        if (nowMs - lastAutomaticBattleUpdateMs_ <
            kAutomaticBattleRoundIntervalMs) {
            return false;
        }
        lastAutomaticBattleUpdateMs_ = nowMs;

        const std::int32_t previousSelection = selectedBase_;
        bool battleUpdated = false;
        std::int32_t lastUpdatedBase = -1;
        std::string lastBattleStatus{};

        const auto updateOneBattle = [this, &battleUpdated,
                                      &lastUpdatedBase, &lastBattleStatus](
                                         std::int32_t baseIndex) {
            selectedBase_ = baseIndex;
            battleUpdated = true;
            lastUpdatedBase = baseIndex;

            if (battleSettlementAttemptedBase_ == baseIndex) {
                lastBattleStatus =
                    "automatic settlement is locked after a previous callback failure";
                return false;
            }

            if (pendingBattleSettlementBase_ == baseIndex) {
                settleSelectedBattle();
            } else if (baseHasActiveBattle(baseIndex)) {
                advanceSelectedBattle(true);
                if (pendingBattleSettlementBase_ == baseIndex &&
                    battleSettlementAttemptedBase_ != baseIndex) {
                    settleSelectedBattle();
                }
            }

            lastBattleStatus = statusText_;
            // Only one pending settlement slot is owned by this host. If a
            // capture callback failed, do not advance another battle into it.
            return pendingBattleSettlementBase_ != baseIndex;
        };

        // A manually advanced battle may already be awaiting settlement.
        if (pendingBattleSettlementBase_.has_value()) {
            const std::int32_t pending = *pendingBattleSettlementBase_;
            if (pending >= 0 &&
                static_cast<std::size_t>(pending) < game::kBaseCount) {
                if (!updateOneBattle(pending)) {
                    selectedBase_ = previousSelection;
                    statusText_ = "Automatic battle paused at base " +
                        std::to_string(pending) + ": " + lastBattleStatus;
                    return true;
                }
            }
        }

        for (std::size_t index = 0; index < game::kBaseCount; ++index) {
            const std::int32_t baseIndex = static_cast<std::int32_t>(index);
            if (pendingBattleSettlementBase_ == baseIndex ||
                !baseHasActiveBattle(baseIndex)) {
                continue;
            }
            if (!updateOneBattle(baseIndex)) {
                selectedBase_ = previousSelection;
                statusText_ = "Automatic battle paused at base " +
                    std::to_string(baseIndex) + ": " + lastBattleStatus;
                return true;
            }
        }

        selectedBase_ = previousSelection;
        if (battleUpdated) {
            statusText_ = "Automatic battle at base " +
                std::to_string(lastUpdatedBase) + ": " + lastBattleStatus;
        }
        return battleUpdated;
    }

    [[nodiscard]] bool hasRoutePreview() const noexcept {
        return routePreviewDirection_ >= 0;
    }

    // Native Game::update requests one of sixteen map tiles before entering
    // GameScene. Decode into an owned RGBA image first; SDL upload is deferred
    // until a renderer exists.
    void loadMapTexture() override {
        if (runtime_ == nullptr || mapResourceDirectory_.empty() ||
            nextMapTileIndex_ >= mapTileImages_.size()) {
            return;
        }
        const auto mapIndex = runtime_->state().mapIndexA7E0;
        const int maximumMapIndex = storyMode_ ? 9 : 39;
        if (!mapIndex.has_value() || *mapIndex < 0 ||
            *mapIndex > maximumMapIndex) {
            mapTextureStatus_ = "native map selector is unavailable or invalid";
            return;
        }
        const std::size_t tileIndex = nextMapTileIndex_;
        const int tileX = static_cast<int>(tileIndex % 4u);
        const int tileY = static_cast<int>(tileIndex / 4u);
        char fileName[64]{};
        if (storyMode_) {
            std::snprintf(fileName, sizeof(fileName),
                "map_st%02d_%d_%d.pvr", *mapIndex, tileX, tileY);
        } else {
            std::snprintf(fileName, sizeof(fileName),
                "map_fr%02d_%d_%d.pvr", *mapIndex + 1, tileX, tileY);
        }
        auto loaded = resources::loadPvrTextureImage(
            mapResourceDirectory_ / fileName);
        if (!loaded) {
            mapTextureStatus_ = "failed to decode " +
                std::string(fileName) + " (PVR image error " +
                std::to_string(static_cast<int>(loaded.error)) + ")";
            return;
        }
        if (loaded.image.width != 512u || loaded.image.height != 512u) {
            mapTextureStatus_ = std::string(fileName) +
                " has unexpected dimensions; expected 512x512";
            return;
        }
        mapTileImages_[tileIndex] = std::move(loaded.image);
        ++nextMapTileIndex_;
        mapTextureStatus_ = "decoded " + std::to_string(nextMapTileIndex_) +
            "/16 PVR map tiles";
        if (renderer_ != nullptr && !uploadMapTileTexture(tileIndex)) {
            mapTextureStatus_ = "decoded tile but SDL texture upload failed: " +
                std::string(SDL_GetError());
        }
    }
    void updateStartAnimation() override {
        if (!storyMode_ || runtime_ == nullptr ||
            !storyStartAnimationStarted_ ||
            !storyStartAnimation_.has_value() ||
            runtime_->state().processSelector != 8) {
            return;
        }
        if (!storyStartAnimationCursor_.isPlayEnd()) {
            (void)storyStartAnimationCursor_.updateOneNativeTick();
            return;
        }
        storyStartAnimationStarted_ = false;
        if (runtime_->setProcessSelector(9) !=
            engine::ProcessSelectorStatus::success) {
            statusText_ = "Story start animation could not enter gameplay process 9.";
            return;
        }
        statusText_ = "Story gameplay started.";
    }
    void eventCtrl() override {}
    void updateFlagAnimation() override {}
    [[nodiscard]] bool updateDialog() override {
        if (runtime_ != nullptr && messageVisible_) {
            // Game::updateDialog is the native once-per-Game-update call site
            // for EventText::update, before this frame's EventCtrl/MessageFunc.
            synchronizeEventTextPageQueue();
            // EventText::change copies EventData[0] to +0x30. Native update
            // compares that raw word unsigned against one; >1 fills every
            // channel immediately instead of taking the +0.07f fade step.
            const std::int32_t eventDataWord0 =
                runtime_->eventTextRuntime().cachedWords()[0];
            eventTextAnimation_.update(
                events::NativeEventTextAnimation::shouldBypassFade(
                    eventDataWord0));
        }
        return false;
    }
    // GamePlayProcess9Host: callbacks are composed by the engine in native
    // updateGamePlay order. Movement/AI remain the existing engine routines.
    void updateCharacter() override {
        gamePlayCallbackFailed_ = false;
        if (runtime_ == nullptr) {
            gamePlayCallbackFailed_ = true;
            return;
        }
        const auto movement =
            runtime_->runBattleFuncMovementAndArrivals(false, *this);
        lastBattleFuncStatus_ =
            static_cast<std::int32_t>(movement.status);
        if (!movement) {
            gamePlayCallbackFailed_ = true;
            statusText_ =
                "BattleFunc movement requires an unresolved native Script predicate.";
        }
    }

    void updateComputer() override {
        if (runtime_ == nullptr) {
            gamePlayCallbackFailed_ = true;
            return;
        }
        auto computer = runtime_->runNativeComputerArmyUpdate(
            scriptIsRunning(),
            battle::NativeBattleSlice::armv7,
            *this,
            managerFramesPerSecondForNativeItemCadence());
        if (!computer) {
            statusText_ =
                "Automatic AI army update paused at state " +
                std::to_string(computer.failedStateIndex + 1) +
                " (runtime status " +
                std::to_string(static_cast<int>(computer.status)) +
                "); the rest of GamePlay continues.";
            return;
        }

        if (computer.status != engine::ComputerArmyUpdateStatus::success) return;

        if (computer.itemSelectionPass.has_value() &&
            computer.itemSelectionPass->itemApplicationPending) {
            const auto& selection = *computer.itemSelectionPass;
            if (selection.kind ==
                engine::ComputerUseItemSelectionKind::ordinary_item_pending) {
                const auto begin =
                    runtime_->beginNativeComputerItemUse(selection);
                if (begin) {
                    itemUsePresentationVisible_ = true;
                    itemUsePresentationFailed_ = false;
                    computer.itemUseDeferred = false;
                    itemUseStateIndex_ = begin.stateIndex;
                    itemUseSelectedSlot_ = begin.inventorySlot;
                    itemUsePresentationItemId_ = begin.itemId;
                    itemUsePresentationItemName_ =
                        "AI State " + std::to_string(begin.stateIndex + 1) +
                        ": " + itemUseName(begin.itemId);
                    itemUseUpdatePassCount_ = 0;
                    statusText_ =
                        "AI State " + std::to_string(begin.stateIndex + 1) +
                        " is using " + itemUseName(begin.itemId) +
                        " through native ItemUsed/process13.";
                } else {
                    computer.itemUseDeferred = true;
                    statusText_ =
                        "AI selected " + std::to_string(selection.selectedItemId) +
                        " for State " +
                        std::to_string(selection.selectedStateIndex + 1) +
                        " but process13 could not start (runtime status " +
                        std::to_string(static_cast<int>(begin.status)) + ").";
                }
            } else if (selection.kind ==
                       engine::ComputerUseItemSelectionKind::teleporter_pending) {
                // AI category6 has its own GetFreeArmy/IsTeleport transaction.
                // It starts ItemUsed directly (process13); the manual Sally
                // process16 source/destination prompt is a different caller.
                const auto begin =
                    runtime_->beginNativeComputerTeleporterItemUse(selection);
                if (begin) {
                    itemUsePresentationVisible_ = true;
                    itemUsePresentationFailed_ = false;
                    computer.itemUseDeferred = false;
                    itemUseStateIndex_ = begin.stateIndex;
                    itemUseSelectedSlot_ = begin.inventorySlot;
                    itemUsePresentationItemId_ = begin.itemId;
                    itemUsePresentationItemName_ =
                        "AI State " + std::to_string(begin.stateIndex + 1) +
                        ": " + itemUseName(begin.itemId);
                    itemUseUpdatePassCount_ = 0;
                    statusText_ =
                        "AI Teleporter sends " +
                        std::to_string(begin.soldierAmount) + " soldiers from Base " +
                        std::to_string(begin.sourceBaseIndex) + " to Base " +
                        std::to_string(begin.baseIndex) +
                        " through native ItemUsed/process13.";
                } else {
                    computer.itemUseDeferred = true;
                    statusText_ =
                        "AI Teleporter for State " +
                        std::to_string(selection.selectedStateIndex + 1) +
                        " remains pending (runtime status " +
                        std::to_string(static_cast<int>(begin.status)) + ").";
                }
            }
        }

        std::string dispatchSummary;
        for (const auto& state : computer.states) {
            if (!state.eligible) continue;
            const std::string stateLabel =
                "AI state " + std::to_string(state.stateIndex + 1);
            if (state.inroad.has_value() && state.inroad->dispatched) {
                dispatchSummary +=
                    stateLabel + " sent " +
                    std::to_string(state.inroad->soldierAmount) +
                    " from base " +
                    std::to_string(state.inroad->selectedSourceBase) +
                    " toward " +
                    std::to_string(state.inroad->selectedTargetBase) + ". ";
            }
            if (state.sendArmy.has_value() && state.sendArmy->routeCommitted) {
                dispatchSummary +=
                    stateLabel + " sent " +
                    std::to_string(state.sendArmy->dispatchedSoldiers) +
                    " from base " +
                    std::to_string(state.sendArmy->sourceBaseIndex) +
                    " toward " +
                    std::to_string(state.sendArmy->targetBaseIndex) + ". ";
            }
            if (state.retreat.has_value()) {
                for (std::size_t send = 0;
                     send < state.retreat->sendCount; ++send) {
                    const auto& retreat = state.retreat->sends[send];
                    dispatchSummary +=
                        stateLabel + " evacuated " +
                        std::to_string(retreat.soldierAmount) +
                        " from base " +
                        std::to_string(retreat.sourceBaseIndex) +
                        " to " +
                        std::to_string(retreat.destinationBaseIndex) + ". ";
                }
            }
        }
        if (!dispatchSummary.empty()) statusText_ = std::move(dispatchSummary);
    }

    bool setGameEnd() override {
        if (runtime_ == nullptr) {
            gamePlayCallbackFailed_ = true;
            return false;
        }
        const bool resumedSetGameEndPhase =
            runtime_->hasPendingProcess9SetGameEndPhase();
        const auto result = runtime_->runNativeSetGameEndPass(*this);
        if (!result) {
            gamePlayCallbackFailed_ = true;
            statusText_ =
                "Native SetGameEnd paused (status " +
                std::to_string(static_cast<int>(result.status)) + ")";
            if (result.failedStateIndex.has_value()) {
                statusText_ += " at state " +
                    std::to_string(*result.failedStateIndex);
            }
            if (result.failedSelector.has_value()) {
                statusText_ += " selector " +
                    std::to_string(*result.failedSelector);
            }
            statusText_ += "; raw state/army/event inputs are incomplete.";
            return false;
        }
        if (result.newlyRuinedStateCount != 0u) {
            statusText_ =
                "SetGameEnd marked " +
                std::to_string(result.newlyRuinedStateCount) +
                " entered faction(s) ruined and polled ExtraEvent selectors 4/7.";
        } else if (runtime_->state().stateLoopGateA850.has_value() &&
                   *runtime_->state().stateLoopGateA850 != -1) {
            statusText_ =
                "Winner state detected; completing the native GamePlay tail.";
        }
        // updateCharacter() clears this latch on an ordinary process-9 pass.
        // Any SetGameEnd retry skips Character/Computer/TurnEndFunc, even
        // when the original failure occurred before an EventCheck continuation
        // could be identified (for example, missing A810 or ARMY_DATA).
        // Clear only the old SetGameEnd callback error, never a new ordinary
        // movement/AI error from this frame.
        if (resumedSetGameEndPhase) {
            gamePlayCallbackFailed_ = false;
        }
        return true;
    }

    void clearGameEndNotifications() override {
        // This is the SDL's visible capture-notification cache, not the
        // original ChangeBaseUser deque (which is not yet represented here).
        lastCapturePopupText_.clear();
    }

    void bombardFunc() override {
        if (!cannonBombardPendingResolution_ || runtime_ == nullptr) return;

        if (cannonNativeSequenceActive_) {
            const auto update = cannonAnimationSequence_.updateOneNativeTick();
            if (update == game::NativeCannonAnimationTick::inactive) {
                statusText_ =
                    "Native Cannon YAS sequence stopped before its final hit frame; pending target state was preserved.";
                return;
            }
            if (!cannonAnimationSequence_.isComplete()) return;
        } else if (SDL_GetTicks() < cannonBombardPresentationUntilMs_) {
            return;
        }

        // Native mode 0 completes target, shot, then final hit before the
        // BombardFunc casualty pass consumes BASE_DATA +0x28.
        const auto resolved = runtime_->runNativeCannonBombardResolvePass(
            battle::NativeBattleSlice::armv7);
        if (!resolved) {
            statusText_ =
                "Cannon bombard paused (native status " +
                std::to_string(static_cast<int>(resolved.status)) +
                "); pending targets and soldier counts were preserved.";
            return;
        }

        cannonBombardPendingResolution_ = false;
        cannonBombardPresentationActive_ = false;
        cannonBombardPresentationUntilMs_ = 0u;
        cannonNativeSequenceActive_ = false;
        cannonAnimationSequence_.reset();
        cannonBombardTargets_.clear();
        statusText_ =
            "Cannon bombard resolved " +
            std::to_string(resolved.resolvedTargetCount) +
            " target(s), " + std::to_string(resolved.totalHitCount) +
            " hit(s), consuming " +
            std::to_string(resolved.totalRandomDraws) +
            " Game-RNG draws.";
    }

    void writeScriptTimerValue(std::int32_t value) override {
        if (runtime_ != nullptr) {
            runtime_->state().scriptTimerValueA714 = value;
        } else {
            gamePlayCallbackFailed_ = true;
        }
    }

    void eventCheckTimerTypeFive() override {
        dispatchGamePlayEventCheck(5, 0, 0, 0);
    }

    void sendTurnEnd() override {
        // Free Map viewer is a local session, not native Network mode.
    }

    void playSoundEffect(std::int32_t effectIndex) override {
        lastRequestedSoundEffect_ = effectIndex;
        if (!audio_.playSoundEffect(effectIndex)) {
            lastSoundEffectPlaybackError_ = audio_.lastError();
        } else {
            lastSoundEffectPlaybackError_.clear();
        }
    }

    void eventCheck(
        std::int32_t eventType,
        std::int32_t selector,
        std::int32_t argument3,
        std::int32_t argument4) override {
        dispatchGamePlayEventCheck(
            eventType, selector, argument3, argument4);
    }

    void ensureBombAnimationTextureLoaded() override {
        // The original c_hit_001 child is loaded during viewer startup.
        // cannon_001.png is embedded by the SDL3 build and uploaded when the
        // renderer attaches; the bounded marker remains for missing YAS data.
        if (!bombHitYas_.has_value()) {
            bombAnimationResourceStatus_ =
                "BombAnimation c_hit_001.yas is unavailable; using the bounded marker fallback.";
        }
    }

    void setBombAnimationPositions(
        const std::array<game::BombAnimationPositionRequest, game::kStateCount>& positions,
        std::size_t count) override {
        bombAnimationTargets_.fill({});
        bombAnimationTargetCount_ = std::min(count, positions.size());
        for (std::size_t index = 0; index < bombAnimationTargetCount_; ++index) {
            bombAnimationTargets_[index] = positions[index];
        }
    }

    void playBombAnimation() override {
        bombAnimationSequence_.reset();
        bombAnimationNativeSequenceActive_ = false;
        bombAnimationActive_ = bombAnimationTargetCount_ != 0u;
        bombAnimationUntilMs_ = 0u;
        if (!bombAnimationActive_) return;

        if (bombHitYas_.has_value()) {
            bombAnimationNativeSequenceActive_ =
                bombAnimationSequence_.start(*bombHitYas_, false);
        }
        if (!bombAnimationNativeSequenceActive_) {
            bombAnimationUntilMs_ = SDL_GetTicks() + 450u;
        }
    }

    void turnEndBombard(game::MapRouteRuntime& mapRuntime) override {
        cannonBombardTargets_.clear();
        std::size_t cannonCount = 0u;
        std::size_t selectedCount = 0u;
        for (std::size_t sourceIndex = 0;
             sourceIndex < game::kBaseCount; ++sourceIndex) {
            const auto* source = mapRuntime.baseRuntime().base(
                static_cast<std::int32_t>(sourceIndex));
            if (source == nullptr || source->baseTypeIndex != 4) continue;
            ++cannonCount;
            if (!source->cannonTargetIndex28.has_value() ||
                *source->cannonTargetIndex28 < 0 ||
                *source->cannonTargetIndex28 >=
                    static_cast<std::int32_t>(game::kBaseCount)) {
                continue;
            }
            const std::int32_t targetIndex = *source->cannonTargetIndex28;
            const auto* target = mapRuntime.baseRuntime().base(targetIndex);
            if (target == nullptr) continue;
            const auto sourcePosition = mapRuntime.baseNativePosition(
                static_cast<std::int32_t>(sourceIndex));
            const auto targetPosition =
                mapRuntime.baseNativePosition(targetIndex);
            if (!sourcePosition.has_value() ||
                !targetPosition.has_value()) {
                continue;
            }
            cannonBombardTargets_.push_back({
                static_cast<std::int32_t>(sourceIndex), targetIndex
            });
            ++selectedCount;
        }

        const auto targetPass = runtime_ != nullptr
            ? runtime_->lastNativeCannonTurnEndResult()
            : std::nullopt;
        const std::size_t nativeSelectedCount = targetPass.has_value()
            ? targetPass->selectedTargetCount : selectedCount;
        cannonBombardPendingResolution_ = nativeSelectedCount != 0u;
        cannonBombardPresentationActive_ = selectedCount != 0u;
        cannonBombardPresentationUntilMs_ = 0u;
        cannonNativeSequenceActive_ = false;
        cannonAnimationSequence_.reset();
        if (cannonBombardPendingResolution_ && cannonYasAssetsLoaded_) {
            cannonNativeSequenceActive_ = cannonAnimationSequence_.start(
                *cannonTargetYas_, *cannonShotYas_, *cannonHitYas_, false);
        }
        if (cannonBombardPendingResolution_ && !cannonNativeSequenceActive_) {
            // Keep a bounded playtest fallback if any of the original YAS
            // resources is missing or malformed.
            cannonBombardPresentationUntilMs_ = SDL_GetTicks() + 450u;
        }
        if (cannonCount == 0u) return;

        statusText_ =
            "Cannon turn-end pass: " + std::to_string(cannonCount) +
            " Cannon(s), " + std::to_string(nativeSelectedCount) +
            " pending bombardment(s)." +
            (cannonNativeSequenceActive_
                ? " Native YAS target -> shot -> hit is playing."
                : " Native Cannon YAS unavailable; using the 450 ms marker fallback.");
    }

    void popupSetIn(
        std::int32_t popupType,
        std::int32_t baseIndex,
        std::int32_t stateIndex) override {
        lastLogicalTurnPopup_ = std::array<std::int32_t, 3>{
            popupType, baseIndex, stateIndex};
        statusText_ = "Logical turn special-base popup requested.";
    }

    void updateLavaAnimation() override {
        if (lavaCannonNativeSequenceActive_) {
            const auto update =
                lavaCannonAnimationSequence_.updateOneNativeTick();
            if (update == game::NativeLavaCannonTick::inactive) {
                // The native child did not reach isPlayEnd(); keep the owner
                // active rather than releasing its completion gate early.
                statusText_ =
                    "Lava Cannon YAS child stopped before play-end; effect remains pending.";
                return;
            }
            if (lavaCannonAnimationSequence_.isComplete()) {
                lavaCannonNativeSequenceActive_ = false;
                lavaCannonEffectVisible_ = false;
                statusText_ = "Native playLava shot/hit animation completed.";
            }
            return;
        }

        if (lavaCannonFallbackActive_ &&
            SDL_GetTicks() >= lavaCannonFallbackUntilMs_) {
            lavaCannonFallbackActive_ = false;
            lavaCannonEffectVisible_ = false;
            lavaCannonFallbackUntilMs_ = 0u;
        }
    }

    void updateBombAnimation() override {
        if (!bombAnimationActive_) return;

        if (bombAnimationNativeSequenceActive_) {
            const auto update = bombAnimationSequence_.updateOneNativeTick();
            if (update == game::NativeBombAnimationTick::inactive) {
                // A stopped child is not a successful play-end. Keep the
                // pending effect so gameplay resolution remains fail-closed.
                return;
            }
            if (bombAnimationSequence_.isComplete()) {
                bombAnimationActive_ = false;
                bombAnimationNativeSequenceActive_ = false;
                bombAnimationUntilMs_ = 0u;
                bombAnimationTargetCount_ = 0u;
            }
            return;
        }

        if (SDL_GetTicks() >= bombAnimationUntilMs_) {
            bombAnimationActive_ = false;
            bombAnimationUntilMs_ = 0u;
            bombAnimationTargetCount_ = 0u;
        }
    }

    [[nodiscard]] bool bombAnimationHasPendingEffects() const override {
        return bombAnimationActive_;
    }

    void updateWarInfo() override {
        if (runtime_ == nullptr) {
            warInfoLookupKey_.reset();
            warInfoText_.clear();
            return;
        }
        const auto& game = runtime_->state();
        if (!game.mapIndexA7E0.has_value() || !game.rawWordA7F4.has_value()) {
            warInfoLookupKey_.reset();
            warInfoText_.clear();
            return;
        }
        const std::array<std::int32_t, 3> key{{
            game.dialogExceptionValue, *game.mapIndexA7E0, *game.rawWordA7F4
        }};
        if (warInfoLookupKey_.has_value() && *warInfoLookupKey_ == key) return;
        warInfoLookupKey_ = key;
        const auto resolution = events::resolveEventTextMessage(
            key[0], key[1], key[2], eventTextLocalization_);
        if (resolution.resolved() && resolution.localizedText.value.has_value()) {
            warInfoText_ = std::string(*resolution.localizedText.value);
        } else {
            warInfoText_.clear();
        }
    }

    [[nodiscard]] bool hasCannonBase() const noexcept {
        if (runtime_ == nullptr) return false;
        for (std::size_t index = 0; index < game::kBaseCount; ++index) {
            const auto* base = runtime_->mapRuntime().baseRuntime().base(
                static_cast<std::int32_t>(index));
            if (base != nullptr && base->baseTypeIndex == 4) return true;
        }
        return false;
    }

    void dispatchGamePlayEventCheck(
        std::int32_t eventType,
        std::int32_t selector,
        std::int32_t argument3,
        std::int32_t argument4) {
        if (runtime_ == nullptr) {
            gamePlayCallbackFailed_ = true;
            return;
        }
        script::ScriptEventCheckRequest request{};
        request.eventType = eventType;
        request.descriptorSelector = selector;
        request.predicateValue = argument3;
        request.auxiliaryValue = argument4;
        const auto result = runtime_->runScriptEventCheck(request, *this);
        switch (result.status) {
        case script::ScriptEventCheckStatus::reserved_active:
        case script::ScriptEventCheckStatus::queued:
        case script::ScriptEventCheckStatus::not_found:
        case script::ScriptEventCheckStatus::winner_present:
            break;
        default:
            gamePlayCallbackFailed_ = true;
            statusText_ =
                "Logical turn EventCheck failed (status " +
                std::to_string(static_cast<int>(result.status)) + ").";
            break;
        }
    }

    [[nodiscard]] bool scriptIsRunning() const override {
        if (!storyMode_ &&
            (stageConfigVisible_ || participantSetupVisible_)) return true;
        if (runtime_ == nullptr) return false;
        const auto snapshot = runtime_->copyNativeScriptEventSnapshot();
        return snapshot.has_value() &&
            snapshot->queue.activeEventIndex != -1;
    }

    void drawCurrentScene() override {
        if (renderer_ == nullptr) return;
        drawMap();
        if (storyMode_) drawStoryPresentation();
    }

    script::ScriptCommandExecutionHost* scriptCommandExecutionHost() override {
        return (!storyMode_ &&
            (stageConfigVisible_ || participantSetupVisible_)) ? nullptr : this;
    }

    script::ScriptEventControllerServices* scriptEventControllerServices() override {
        return (!storyMode_ &&
            (stageConfigVisible_ || participantSetupVisible_)) ? nullptr : this;
    }

    script::ScriptCommonRandomHost* scriptCommonRandomHost() override {
        return this;
    }

    [[nodiscard]] std::optional<std::uint32_t>
    nextScriptMt19937Output() override {
        return scriptRandom_();
    }

    // Existing GameEngineRuntime owns and dispatches the implemented native
    // text/flag/expression/map-fill command hosts. This object is only the
    // fallback for commands with no connected runtime projection yet.
    [[nodiscard]] std::optional<std::int32_t> executeCommand(
        std::int32_t eventIndex,
        std::int32_t commandIndex,
        std::uint8_t opcode,
        const std::vector<std::uint8_t>& nativeCommandBytes,
        script::ScriptEventRuntimeSnapshot& snapshot) override {
        if (opcode == 36u || opcode == 33u || opcode == 32u || opcode == 31u ||
            opcode == 30u || opcode == 24u || opcode == 18u || opcode == 14u) {
            if (!snapshot.queue.commandCursor.has_value() ||
                *snapshot.queue.commandCursor != commandIndex ||
                commandIndex == std::numeric_limits<std::int32_t>::max()) {
                statusText_ =
                    "Native Script command cursor is unavailable, mismatched or overflowing.";
                return std::nullopt;
            }
        }

        if (opcode == 36u) {
            // The original yesNo child stages branch targets in yesNoScript,
            // then raises operation state36 while waiting for the user's
            // selection. SDL has no separate UIKit child object, so this host
            // owns that presentation boundary and supplies only numeric 0/1.
            const auto targets =
                script::decodeScriptYesNoBranchTargets(nativeCommandBytes);
            if (!targets.has_value() ||
                eventIndex != snapshot.queue.activeEventIndex) {
                statusText_ = "Malformed or detached native Script choice command.";
                return std::nullopt;
            }
            snapshot.yesNoBranchTargets = *targets;
            snapshot.queue.operationState = 36;
            selectedScriptChoiceIndex_ = 0;
            pendingScriptChoiceIndex_.reset();
            selectVisible_ = true;
            statusText_ =
                "Script choice pending: select Choice 1 or Choice 2.";
            return 0;
        }

        if (opcode == 14u) {
            // Script::winInfoScript stores its unsigned selector in Game +0xA7F4
            // and rebuilds WarInfo from Event::Map::getMessageId(mode,map,index).
            if (nativeCommandBytes.size() < 2u ||
                nativeCommandBytes[0] != 14u || runtime_ == nullptr) {
                statusText_ = "Malformed or detached native winInfoScript command.";
                return std::nullopt;
            }
            runtime_->state().rawWordA7F4 =
                static_cast<std::int32_t>(nativeCommandBytes[1]);
            warInfoLookupKey_.reset();
            updateWarInfo();
            return 0;
        }

        if (opcode == 31u) {
            // Script::bgmPlayScript passes signed cmd[1] directly to
            // Manager::playBgm(track); the native player loops the selected
            // basename from its ten-entry .m4a array.
            if (nativeCommandBytes.size() < 2u ||
                nativeCommandBytes[0] != 31u) {
                statusText_ = "Malformed native BGM command.";
                return std::nullopt;
            }
            const std::int32_t track = signedCommandByte(nativeCommandBytes[1]);
            if (track < 0 ||
                resources::nativeBackgroundMusicFilename(track).empty()) {
                statusText_ = "Unsupported native BGM track " +
                    std::to_string(track) + ".";
                return std::nullopt;
            }
            if (lastRequestedBgmTrack_ == track &&
                audio_.backgroundMusicPlaying() &&
                audio_.backgroundMusicTrack() ==
                    std::optional<std::int32_t>{track}) return 0;

            pendingBgmPlaybackTrack_.reset();
            lastRequestedBgmTrack_ = track;
            if (!audio_.playBackgroundMusic(track)) {
                lastBgmPlaybackError_ = audio_.lastError();
                lastStartedBgmTrack_.reset();
                statusText_ = "Native BGM " +
                    std::string(resources::nativeBackgroundMusicFilename(track)) +
                    ".m4a could not start: " + audio_.lastError();
            } else {
                lastStartedBgmTrack_ = track;
                lastBgmPlaybackError_.clear();
                statusText_ = "Native BGM playing: " +
                    std::string(resources::nativeBackgroundMusicFilename(track)) +
                    ".m4a (looping).";
            }
            return 0;
        }

        if (opcode == 32u) {
            // Script::sePlayScript maps its signed selector through the
            // native 35-entry table before calling Manager::playSe(index).
            if (nativeCommandBytes.size() < 2u ||
                nativeCommandBytes[0] != 32u) {
                statusText_ = "Malformed native sePlayScript command.";
                return std::nullopt;
            }
            const std::int32_t selector =
                signedCommandByte(nativeCommandBytes[1]);
            const std::int32_t managerIndex =
                resources::nativeSoundEffectManagerIndexForScriptSelector(
                    selector);
            if (managerIndex < 0) {
                statusText_ = "Unsupported native SE selector " +
                    std::to_string(selector) + ".";
                return std::nullopt;
            }
            playSoundEffect(managerIndex);
            return 0;
        }

        if (opcode == 30u) {
            // Native bgmFadeScript is not a fade envelope. It calls
            // Manager::playBgm only when signed byte +1 equals exactly 1;
            // otherwise it returns synchronously without a BGM change.
            if (nativeCommandBytes.size() < 4u ||
                nativeCommandBytes[0] != 30u) {
                statusText_ = "Malformed native bgmFadeScript command.";
                return std::nullopt;
            }
            if (signedCommandByte(nativeCommandBytes[1]) != 1) {
                return 0;
            }
            const std::int32_t track = signedCommandByte(nativeCommandBytes[3]);
            if (track < 0 ||
                resources::nativeBackgroundMusicFilename(track).empty()) {
                statusText_ = "Unsupported native bgmFadeScript track " +
                    std::to_string(track) + ".";
                return std::nullopt;
            }
            if (lastRequestedBgmTrack_ != track ||
                !audio_.backgroundMusicPlaying() ||
                audio_.backgroundMusicTrack() !=
                    std::optional<std::int32_t>{track}) {
                pendingBgmPlaybackTrack_.reset();
                lastRequestedBgmTrack_ = track;
                if (!audio_.playBackgroundMusic(track)) {
                    lastBgmPlaybackError_ = audio_.lastError();
                    lastStartedBgmTrack_.reset();
                    statusText_ = "bgmFadeScript track " +
                        std::string(resources::nativeBackgroundMusicFilename(track)) +
                        ".m4a could not start: " + audio_.lastError() +
                        "; native handler has no fade envelope.";
                } else {
                    lastStartedBgmTrack_ = track;
                    lastBgmPlaybackError_.clear();
                    statusText_ = "bgmFadeScript playing " +
                        std::string(resources::nativeBackgroundMusicFilename(track)) +
                        ".m4a; native handler has no fade envelope.";
                }
            }
            return 0;
        }

        if (opcode == 33u) {
            if (nativeCommandBytes.empty() || nativeCommandBytes[0] != 33u) {
                statusText_ = "Malformed native stopBgmScript command.";
                return std::nullopt;
            }
            audio_.stopBackgroundMusic();
            pendingBgmPlaybackTrack_.reset();
            lastRequestedBgmTrack_.reset();
            lastStartedBgmTrack_.reset();
            lastBgmPlaybackError_.clear();
            statusText_ = "Native BGM stopped.";
            return 0;
        }

        if (opcode == 24u) {
            if (nativeCommandBytes.size() < 4u ||
                nativeCommandBytes[0] != 24u ||
                runtime_ == nullptr) {
                statusText_ = "Malformed or unbound native map-scroll command.";
                return std::nullopt;
            }

            const std::int32_t targetSelector =
                signedCommandByte(nativeCommandBytes[1]);
            if (targetSelector == 4) {
                // Native selector 4 returns synchronously without changing
                // the map-view target.
                return 0;
            }

            std::optional<std::int32_t> targetBase{};
            if (targetSelector == -1) {
                targetBase = findBaseAtMatrix(
                    nativeCommandBytes[2], nativeCommandBytes[3]);
            } else if (targetSelector >= 0 && targetSelector < 4) {
                targetBase =
                    runtime_->mapRuntime().stateDataRuntime().mainHeadBaseIndex(
                        targetSelector);
                if (!targetBase.has_value() || *targetBase < 0 ||
                    *targetBase >= static_cast<std::int32_t>(game::kBaseCount)) {
                    statusText_ =
                        "Native map-scroll STATE_DATA head-base is unavailable.";
                    return std::nullopt;
                }
            } else {
                statusText_ =
                    "Native map-scroll selector is outside the confirmed Free Map range.";
                return std::nullopt;
            }

            game::BaseNativePosition targetPosition{};
            if (targetBase.has_value()) {
                const auto resolved =
                    runtime_->mapRuntime().baseNativePosition(*targetBase);
                if (!resolved.has_value()) {
                    statusText_ = "Native map-scroll target has no BASE_DATA position.";
                    return std::nullopt;
                }
                targetPosition = *resolved;
            } else {
                // The native selector -1 no-match branch feeds world point
                // (0,0) into worldToViewPos; it does not leave the camera still.
                targetPosition = game::BaseNativePosition{0, 0, 0.0F, 0.0F};
            }

            const std::int32_t mapId =
                runtime_->state().mapIndexA7E0.value_or(-1);
            constexpr float minWorldX = 272.0F;
            constexpr float maxWorldX = 1712.0F;
            constexpr float minWorldY = 192.0F;
            constexpr float maxWorldY = 1488.0F;
            targetCameraOffsetX_ =
                (minWorldX + maxWorldX) * 0.5F - targetPosition.worldX84;
            targetCameraOffsetY_ =
                (minWorldY + maxWorldY) * 0.5F - targetPosition.worldY88;

            // The paired native handler zeroes the X movement component for
            // Free Map IDs 32 and 34. Preserve the current horizontal camera
            // position for those scenarios while the SDL projection scrolls Y.
            if (mapId == 32 || mapId == 34) {
                targetCameraOffsetX_ = cameraOffsetX_;
            }
            pendingMapScrollTargetBase_ = targetBase;
            mapScrollActive_ = true;
            snapshot.queue.operationState = 24;
            ++(*snapshot.queue.commandCursor);
            statusText_ = "Native map scroll toward " +
                (targetBase.has_value()
                    ? std::string("BASE_DATA[") + std::to_string(*targetBase) + "]"
                    : std::string("the native (0,0) fallback")) + ".";
            return 1;
        }

        if (opcode == 18u) {
            if (nativeCommandBytes.size() < 11u ||
                nativeCommandBytes[0] != 18u ||
                runtime_ == nullptr) {
                statusText_ = "Malformed or unbound native effectScript command.";
                return std::nullopt;
            }

            const std::int32_t effectSelector =
                signedCommandByte(nativeCommandBytes[2]);
            const std::int32_t placementMode =
                signedCommandByte(nativeCommandBytes[4]);
            if (effectSelector <= 9 || placementMode == 1) {
                return 0;
            }
            if (effectSelector == 16 && placementMode == 0) {
                // Script::effectScript forwards the two raw unsigned bytes
                // directly to Script::playLava. Its BASE_DATA lookup compares
                // (argument1-1, argument2-1), including empty BASE_DATA rows.
                if (signedCommandByte(nativeCommandBytes[10]) != 0) {
                    statusText_ =
                        "Selector16 effectScript wait flag is not present in the confirmed Free Map payloads.";
                    return std::nullopt;
                }

                const std::int32_t argument1 =
                    static_cast<std::int32_t>(nativeCommandBytes[5]);
                const std::int32_t argument2 =
                    static_cast<std::int32_t>(nativeCommandBytes[6]);

                game::NativeLavaCannonPoint shotPosition{160.0F, 64.0F};
                const auto matchedBase = findBaseAtMatrix(
                    argument1 - 1, argument2 - 1);
                if (matchedBase.has_value()) {
                    const auto basePosition =
                        runtime_->mapRuntime().baseNativePosition(*matchedBase);
                    if (!basePosition.has_value()) {
                        statusText_ =
                            "Selector16 playLava matrix row has no BASE_DATA position.";
                        return std::nullopt;
                    }
                    shotPosition = {
                        basePosition->worldX84 + 80.0F,
                        basePosition->worldY88 + 64.0F
                    };
                }

                const game::NativeLavaCannonPoint hitPosition =
                    game::nativeLavaCannonHitPoint(argument1, argument2);
                lavaCannonShotPosition_ = shotPosition;
                lavaCannonHitPosition_ = hitPosition;
                lavaCannonEffectVisible_ = true;
                lavaCannonNativeSequenceActive_ = false;
                lavaCannonFallbackActive_ = false;

                if (lavaCannonShotYas_.has_value() &&
                    lavaCannonHitYas_.has_value()) {
                    lavaCannonNativeSequenceActive_ =
                        lavaCannonAnimationSequence_.start(
                            *lavaCannonShotYas_,
                            *lavaCannonHitYas_,
                            shotPosition,
                            hitPosition,
                            false);
                }

                if (!lavaCannonNativeSequenceActive_) {
                    // The four bundled Free Map commands are synchronous
                    // (byte +0x0A == 0). Preserve a bounded visual fallback
                    // when either original YAS resource cannot be loaded.
                    lavaCannonFallbackActive_ = true;
                    lavaCannonFallbackUntilMs_ = SDL_GetTicks() + 450u;
                }

                statusText_ =
                    "Native Script::playLava selector16 (" +
                    std::to_string(argument1) + "," +
                    std::to_string(argument2) + ") started " +
                    (lavaCannonNativeSequenceActive_
                        ? "c_sho_001 -> c_hit_002 native YAS timing."
                        : "the bounded marker fallback; native YAS unavailable.");
                return 0;
            }

            if (effectSelector >= 18 && effectSelector <= 23 &&
                placementMode == 0) {
                const auto baseIndex = findBaseAtMatrix(
                    nativeCommandBytes[5], nativeCommandBytes[6]);
                if (!baseIndex.has_value()) {
                    statusText_ =
                        "Native base-cursor effect matrix coordinate has no BASE_DATA row.";
                    return std::nullopt;
                }

                cursorEffectMarkerBaseIndices_.push_back(*baseIndex);
                cursorEffectSubtype_ = effectSelector - 17;
                cursorEffectTicks_ = 0;
                statusText_ =
                    "Native base-cursor effect subtype " +
                    std::to_string(cursorEffectSubtype_) +
                    " uses base_flash.png atlas cell " +
                    std::to_string(cursorEffectSubtype_) + ".";

                if (signedCommandByte(nativeCommandBytes[10]) != 0) {
                    cursorEffectWaitActive_ = true;
                    snapshot.queue.operationState = 18;
                    ++(*snapshot.queue.commandCursor);
                    return 1;
                }
                return 0;
            }

            // The Map32 startup only uses selector18 / placement mode0.
            // Other selector/placement branches need their separate native
            // resource/caller projections and are not treated as completed.
            statusText_ =
                "Native effectScript selector/mode requires an unconnected effect resource path.";
            return std::nullopt;
        }

        lastUnsupportedEvent_ = eventIndex;
        lastUnsupportedCommand_ = commandIndex;
        lastUnsupportedOpcode_ = opcode;
        statusText_ = "Script command " + std::to_string(opcode) +
            " has no connected runtime handler yet.";
        return std::nullopt;
    }

    [[nodiscard]] std::optional<std::int32_t>
    lastRequestedBgmTrack() const noexcept {
        return lastRequestedBgmTrack_;
    }

    [[nodiscard]] std::optional<std::int32_t>
    pendingBgmPlaybackTrack() const noexcept {
        return pendingBgmPlaybackTrack_;
    }

    [[nodiscard]] std::optional<std::int32_t>
    lastStartedBgmTrack() const noexcept {
        return lastStartedBgmTrack_;
    }

    [[nodiscard]] const std::vector<std::int32_t>&
    queuedBgmRequests() const noexcept {
        return queuedBgmRequests_;
    }

    [[nodiscard]] float cameraOffsetX() const noexcept {
        return cameraOffsetX_;
    }

    [[nodiscard]] float cameraOffsetY() const noexcept {
        return cameraOffsetY_;
    }

    [[nodiscard]] bool mapScrollActive() const noexcept {
        return mapScrollActive_;
    }

    [[nodiscard]] std::optional<std::int32_t>
    pendingMapScrollTargetBase() const noexcept {
        return pendingMapScrollTargetBase_;
    }

    [[nodiscard]] std::size_t cursorEffectMarkerCount() const noexcept {
        return cursorEffectMarkerBaseIndices_.size();
    }

    [[nodiscard]] std::int32_t cursorEffectSubtype() const noexcept {
        return cursorEffectSubtype_;
    }

    [[nodiscard]] bool cursorEffectFrameVisible() const noexcept {
        return cursorEffectWaitActive_ && cursorEffectBlinkVisible_;
    }

    void endEventScene(script::ScriptEventRuntimeSnapshot& snapshot) override {
        snapshot.yesNoBranchTargets.reset();
        pendingScriptChoiceIndex_.reset();
        eventSceneEnded_ = true;
        messageVisible_ = false;
        messageAdvanceRequested_ = false;
        eventTextSeekBar_.reset();
        cancelEventTextPointer();
        eventTextTouchEndPending_ = false;
        messagePageTransition_.reset();
        messagePageInitialized_ = false;
        messagePageRecordCursor_.reset();
        messagePageMapIndex_.reset();
        messagePageModeSelector_.reset();
        messagePageRawRecord_.reset();
        messagePageSource_ = {};
        eventTextPages_.load({});
        eventTextAnimation_.setLineCount(0u);
        selectVisible_ = false;
        eventTextFrameContextInitialized_ = false;
        if (runtime_ != nullptr) {
            if (storyMode_) {
                // In Story, endEventScene is the completion signal consumed
                // by native process 1; process 9 is entered only after the
                // original b_start_001 animation finishes in process 8.
                storyOpeningEventEnded_ = true;
            } else {
                runtime_->state().processSelector = 9;
            }
        }
        statusText_ = "Script event ended.";
    }

    void messageFunc(script::ScriptEventRuntimeSnapshot& snapshot) override {
        synchronizeEventTextPageQueue();
        eventTextSeekBar_.update();
        if (messageAdvanceRequested_ && snapshot.queue.operationState == 0) {
            const bool cameFromNativeTouchEnd = eventTextTouchEndPending_;
            eventTextTouchEndPending_ = false;
            if (!messagePageTransition_.active() &&
                eventTextPages_.hasNextPage()) {
                (void)messagePageTransition_.begin();
                statusText_ = "Dialogue page transition...";
            } else if (!messagePageTransition_.active()) {
                if (cameFromNativeTouchEnd && runtime_ != nullptr) {
                    const auto& text = runtime_->eventTextRuntime();
                    const auto cursor = text.currentRecordCursor();
                    const bool hasNextRecord =
                        cursor.has_value() &&
                        *cursor + 1u < text.recordCount();
                    // Native touchEnd sets EventText+0x16 only when the
                    // incremented EventData cursor reaches the vector end.
                    eventTextFrameVisibility_.touchEnd(hasNextRecord);
                }
                snapshot.queue.operationState = -1;
                statusText_ = "Dialogue acknowledged.";
            }
            // Ignore additional clicks while the native page transition is
            // active; they do not restart its +0x1C4 countdown.
            messageAdvanceRequested_ = false;
        }

        if (snapshot.queue.operationState == 0 &&
            messagePageTransition_.tick()) {
            if (eventTextPages_.advance()) {
                const events::EventTextPage* page = eventTextPages_.currentPage();
                eventTextAnimation_.setLineCount(
                    page != nullptr ? page->lines.size() : 0u);
                statusText_ = "Dialogue page advanced.";
            } else {
                // A page queue mutation during the transition must not leave
                // the Script message operation blocked indefinitely.
                snapshot.queue.operationState = -1;
                statusText_ = "Dialogue acknowledged.";
            }
        }

        if (runtime_ != nullptr &&
            runtime_->eventTextRuntime().recordCount() != 0u &&
            snapshot.queue.operationState == 0) {
            messageVisible_ = true;
        } else {
            messageVisible_ = false;
        }
    }

    void selectFunc(script::ScriptEventRuntimeSnapshot& snapshot) override {
        // This is the SDL counterpart of native SelectFunc: wait until the
        // user supplies a choice, then commit the signed BE16 branch target.
        // Choice labels remain neutral because the command carries indices,
        // not localized Yes/No strings.
        if (!snapshot.yesNoBranchTargets.has_value()) {
            selectVisible_ = true;
            statusText_ =
                "Script selection is waiting, but its branch targets are unavailable.";
            return;
        }
        if (!pendingScriptChoiceIndex_.has_value()) {
            selectVisible_ = true;
            return;
        }

        const std::int32_t selected = *pendingScriptChoiceIndex_;
        const auto result = script::applyScriptYesNoChoice(snapshot, selected);
        if (!result) {
            pendingScriptChoiceIndex_.reset();
            selectVisible_ = true;
            statusText_ =
                "Script choice could not resume: native branch target is unavailable or invalid.";
            return;
        }

        pendingScriptChoiceIndex_.reset();
        selectVisible_ = false;
        selectedScriptChoiceIndex_ = 0;
        if (runtime_ != nullptr) {
            runtime_->state().dialogModeA87C = 0;
        }
        statusText_ = "Script Choice " + std::to_string(selected + 1) +
            " committed; continuing at native command " +
            std::to_string(result.branchTarget) + ".";
    }

    void shakeFunc(script::ScriptEventRuntimeSnapshot&) override {
        // Camera shake is presentation-only; the current SDL base graph has
        // no camera transform. Preserve the request for honest UI reporting.
        ++pendingVisualServiceCount_;
    }
    void mapScrollFunc(
        script::ScriptEventRuntimeSnapshot& snapshot) override {
        if (!mapScrollActive_ || snapshot.queue.operationState != 24) {
            return;
        }

        // The native Game::MapScrollFunc advances a normalized view position
        // by 0.06 per EventCtrl pass. This host has a BASE_DATA graph projection
        // rather than the original stage renderer; scale that same 0.06 step
        // by the projection's world extent to pan its camera without claiming
        // an exact native pixel transform.
        constexpr float minWorldX = 272.0F;
        constexpr float maxWorldX = 1712.0F;
        constexpr float minWorldY = 192.0F;
        constexpr float maxWorldY = 1488.0F;
        const float stepX = 0.06F * (maxWorldX - minWorldX);
        const float stepY = 0.06F * (maxWorldY - minWorldY);

        const auto advance = [](float current, float target, float step) {
            const float delta = target - current;
            if (std::fabs(delta) <= step) return target;
            return current + std::copysign(step, delta);
        };
        cameraOffsetX_ =
            advance(cameraOffsetX_, targetCameraOffsetX_, stepX);
        cameraOffsetY_ =
            advance(cameraOffsetY_, targetCameraOffsetY_, stepY);

        if (cameraOffsetX_ == targetCameraOffsetX_ &&
            cameraOffsetY_ == targetCameraOffsetY_) {
            mapScrollActive_ = false;
            snapshot.queue.operationState = -1;
            statusText_ = "Map scroll target reached.";
        }
    }

    void effectFunc(
        script::ScriptEventRuntimeSnapshot& snapshot) override {
        if (!cursorEffectWaitActive_ ||
            snapshot.queue.operationState != 18) {
            return;
        }
        ++cursorEffectTicks_;
        // Native updateBaseCursorEffect toggles Script+0x764 whenever
        // Game+0xA690 is divisible by ten. The port owns only the waiting
        // EventCtrl cadence, so preserve the ten-update blink interval while
        // keeping its first visible phase at ScriptInit's native zero.
        ++cursorEffectBlinkPhase_;
        if (cursorEffectBlinkPhase_ >= 10) {
            cursorEffectBlinkPhase_ = 0;
            cursorEffectBlinkVisible_ = !cursorEffectBlinkVisible_;
        }
        if (cursorEffectTicks_ > 60) {
            cursorEffectMarkerBaseIndices_.clear();
            cursorEffectWaitActive_ = false;
            cursorEffectTicks_ = 0;
            snapshot.queue.operationState = -1;
            statusText_ =
                "Native base-cursor effect wait released after 61 EventCtrl updates.";
        }
    }
    void fadeFunc(script::ScriptEventRuntimeSnapshot&) override {
        ++pendingVisualServiceCount_;
    }
    void toneFunc(script::ScriptEventRuntimeSnapshot&) override {
        ++pendingVisualServiceCount_;
    }

    // Free Map bootstrap already evaluates the native condition categories
    // implemented by the Script runtime. This host deliberately leaves
    // unknown appearance/type-2/type-3 predicates unresolved instead of
    // guessing a match.
    script::ScriptEventPredicateHost* scriptEventPredicateHost() override {
        return this;
    }

    void setTutorialMessageNo(std::int32_t messageNo) const override {
        tutorialMessageNumber_ = messageNo;
        const auto text = eventTextLocalization_.lookup(4, messageNo);
        if (text.value.has_value()) {
            tutorialMessageText_ = std::string(*text.value);
        } else {
            tutorialMessageText_.clear();
        }
    }

    [[nodiscard]] std::optional<bool> isEventAppearing(
        std::size_t,
        const script::ScriptEventDescriptorState& descriptor) const override {
        if (descriptor.rawDescriptorBytes.has_value() &&
            (*descriptor.rawDescriptorBytes)[6] == 0u) {
            return true;
        }
        return std::nullopt;
    }

    [[nodiscard]] std::optional<bool> checkOtherEventPredicate(
        std::size_t eventIndex,
        const script::ScriptEventDescriptorState& descriptor,
        const script::ScriptEventCheckRequest& request) const override {
        if (runtime_ == nullptr) return std::nullopt;
        if (request.eventType == 2) {
            const auto checked = script::evaluateCheckBaseEvent(
                descriptor, request, runtime_->mapRuntime());
            return checked.matched;
        }
        if (request.eventType == 3) {
            const auto checked = script::evaluateCheckAreaEvent(
                eventIndex, descriptor, request, runtime_->mapRuntime(),
                runtime_->state().mapIndexA7E0);
            if (!checked.matched.has_value()) return std::nullopt;
            if (checked.armySlot.has_value() &&
                checked.armyEventValueWrite.has_value()) {
                if (!runtime_->mapRuntime().setArmyEventValue(
                        static_cast<std::size_t>(*checked.armySlot),
                        *checked.armyEventValueWrite)) {
                    return std::nullopt;
                }
            }
            if (checked.eventArmyIndexWrite.has_value()) {
                (void)runtime_->bombItemRuntimeState().setMatchArmyIndex(
                    *checked.eventArmyIndexWrite);
            }
            return checked.matched;
        }
        return std::nullopt;
    }

    [[nodiscard]] std::optional<game::NativeArmyDataSnapshot>
    scriptInitialArmyDataSnapshot() const override {
        game::NativeArmyDataSnapshot snapshot{};
        const auto freshRow = game::ArmyRouteState{}.rawWords();
        for (auto& row : snapshot) row = freshRow;
        return snapshot;
    }

    [[nodiscard]] std::optional<game::SallyModeRawFields>
    scriptInitialSallyModeRawFields() const override {
        // The Free Map setup screen keeps State slot 0 as the human-controlled
        // faction. Game +0xA7E8 is the active faction index consumed by
        // updateComputer(), not the optional Sally provisional-army index.
        return game::SallyModeRawFields{
            0, 0u, 0, -1, -1
        };
    }

    [[nodiscard]] std::optional<std::int32_t>
    scriptInitialEventArmyIndexA800() const override {
        return -1;
    }

    [[nodiscard]] std::optional<std::uint32_t>
    scriptEnteredStateMaskA7EC() const override {
        return enteredStateMaskA7EC_;
    }

    [[nodiscard]] std::optional<std::array<bool, 4>>
    scriptRuinStateFlagsA810() const override {
        if (runtime_ != nullptr &&
            runtime_->state().ruinStateFlagsA810.has_value()) {
            return runtime_->state().ruinStateFlagsA810;
        }
        return std::array<bool, 4>{{false, false, false, false}};
    }

    // ManagerRuntimeHost.
    void startChangeScene(
        engine::ManagerRuntime& manager,
        std::int32_t requestedSceneId) override {
        manager.setActiveSceneId(requestedSceneId);
    }

    // Native Manager::updateFps is called after the active scene update. Keep
    // the same one-second sampling window and minimum 1 FPS clamp; ComputerUseItem
    // consumes the previous sample on the next Game update.
    void updateFps() override {
        const std::uint64_t now = SDL_GetPerformanceCounter();
        const std::uint64_t frequency = SDL_GetPerformanceFrequency();
        if (frequency == 0u) {
            managerFpsA138_ = 1.0F;
            managerFpsWindowStartCounter_ = now;
            managerFpsFrameCount_ = 0u;
            managerFpsClockStarted_ = true;
            return;
        }

        if (!managerFpsClockStarted_ || now < managerFpsWindowStartCounter_) {
            managerFpsWindowStartCounter_ = now;
            managerFpsFrameCount_ = 1u;
            managerFpsClockStarted_ = true;
            managerFpsA138_ = 1.0F;
            return;
        }

        ++managerFpsFrameCount_;
        const std::uint64_t elapsed = now - managerFpsWindowStartCounter_;
        if (elapsed <= frequency) return;

        const double elapsedSeconds =
            static_cast<double>(elapsed) / static_cast<double>(frequency);
        const double measuredFramesPerSecond =
            static_cast<double>(managerFpsFrameCount_) / elapsedSeconds;
        managerFpsA138_ = static_cast<float>(
            std::max(1.0, measuredFramesPerSecond));
        managerFpsWindowStartCounter_ = now;
        managerFpsFrameCount_ = 0u;
    }

    // GamePlatformServices.
    void onPlatformEvent(const PlatformEvent& event) override {
        if (gameEndScreenVisible_) {
            const bool acknowledge =
                (event.type == PlatformEventType::key_down &&
                 !event.repeat &&
                 (event.code == SDLK_RETURN || event.code == SDLK_KP_ENTER ||
                  event.code == SDLK_SPACE)) ||
                (event.type == PlatformEventType::mouse_button_up &&
                 event.code == SDL_BUTTON_LEFT) ||
                event.type == PlatformEventType::touch_up;
            if (acknowledge) {
                if (!storyMode_ || runtime_ == nullptr) {
                    gameEndExitRequested_ = true;
                    statusText_ = "Game result acknowledged; leaving the current game session.";
                    return;
                }
                const auto action = game::resolveStoryCampaignResultAction(
                    gameEndScreenVictory_,
                    gameEndScreenCampaignComplete_,
                    runtime_->state().mapIndexA7E0.value_or(-1),
                    resources::kStoryStageCount);
                switch (action) {
                case game::StoryCampaignResultAction::next_stage:
                    storyNextStageRequested_ = true;
                    statusText_ = "Story Result acknowledged; loading the next Story map section.";
                    break;
                case game::StoryCampaignResultAction::show_congratulations:
                    if (runtime_->setProcessSelector(21) ==
                        engine::ProcessSelectorStatus::success) {
                        gameEndScreenVisible_ = false;
                        gameEndTransitionActive_ = false;
                        statusText_ = "Result acknowledged; entering native Story Congraturation process 21.";
                    } else {
                        gameEndExitRequested_ = true;
                        statusText_ = "Could not enter Story Congraturation process 21.";
                    }
                    break;
                case game::StoryCampaignResultAction::campaign_complete:
                    gameEndExitRequested_ = true;
                    statusText_ = "Story campaign complete; leaving the campaign session.";
                    break;
                case game::StoryCampaignResultAction::exit_after_result:
                    gameEndExitRequested_ = true;
                    statusText_ = "Story GameOver acknowledged; leaving the campaign session.";
                    break;
                case game::StoryCampaignResultAction::invalid_stage:
                    gameEndExitRequested_ = true;
                    statusText_ = "Story Result has an invalid stage index; refusing to load an unknown map section.";
                    break;
                }
            }
            return;
        }
        if (gameEndTransitionActive_) return;
        if (storyMode_ && runtime_ != nullptr) {
            const std::int32_t process = runtime_->state().processSelector;
            const bool acknowledge =
                (event.type == PlatformEventType::key_down &&
                 !event.repeat &&
                 (event.code == SDLK_RETURN || event.code == SDLK_KP_ENTER ||
                  event.code == SDLK_SPACE)) ||
                (event.type == PlatformEventType::mouse_button_up &&
                 event.code == SDL_BUTTON_LEFT) ||
                event.type == PlatformEventType::touch_up;
            if (acknowledge && process == 0) {
                storyIntroAcknowledged_ = true;
                return;
            }
            if (process == 0) {
                if (acknowledge) {
                    storyIntroAcknowledged_ = true;
                }
                return;
            }
            if (process == 3 || process == 8) {
                if (event.type == PlatformEventType::key_down &&
                    (event.code == SDLK_ESCAPE || event.code == SDLK_BACKSPACE)) {
                    statusText_ = "Story presentation is waiting for Enter or a tap.";
                }
                return;
            }
        }
        if (stageConfigVisible_) {
            handleStageConfigEvent(event);
            return;
        }
        if (selectVisible_) {
            handleScriptYesNoEvent(event);
            return;
        }
        if (event.type == PlatformEventType::key_down &&
            event.code == SDLK_V && !event.repeat) {
            audioSettingsVisible_ = !audioSettingsVisible_;
            audioSettingsPointerActive_ = false;
            statusText_ = audioSettingsVisible_
                ? "Audio settings opened. Adjust the shared native volume."
                : "Audio settings closed.";
            return;
        }
        if (audioSettingsVisible_) {
            handleAudioSettingsEvent(event);
            return;
        }
        if (participantSetupVisible_) {
            handleParticipantSetupEvent(event);
            return;
        }
        if (teleporterPromptVisible_) {
            if ((event.type == PlatformEventType::key_down &&
                 (event.code == SDLK_RETURN || event.code == SDLK_KP_ENTER ||
                  event.code == SDLK_SPACE)) ||
                (event.type == PlatformEventType::mouse_button_up &&
                 event.code == SDL_BUTTON_LEFT) ||
                event.type == PlatformEventType::touch_up) {
                // Native modes 8/9 are dismiss-only TextWindows. The
                // acknowledgement tap never doubles as a map/destination tap.
                teleporterPromptVisible_ = false;
                if (runtime_ != nullptr) {
                    runtime_->state().dialogModeA87C = 0;
                }
                if (teleporterPromptReturnsToMap_) {
                    // Native process15 remains active after the dismiss-only
                    // TextWindow. A later, separate map tap is deferred to
                    // ordinary singleTapEnd semantics; this acknowledgement
                    // itself never becomes the deferred point.
                    teleporterPromptReturnsToMap_ = false;
                    teleporterDestinationSelectionVisible_ = false;
                    teleporterProcess15Tap_.begin();
                    manualSendActive_ = false;
                    selectedArmySlot_ = -1;
                    selectedSoldierCount_ = 0;
                    statusText_ =
                        "Teleporter prompt dismissed; the next separate map tap will use ordinary process-15 selection. The item remains in inventory.";
                } else {
                    teleporterDestinationSelectionVisible_ = true;
                    statusText_ =
                        "Teleporter prompt dismissed. Tap an eligible owned or neutral destination base.";
                }
            } else if (event.type == PlatformEventType::key_down &&
                       (event.code == SDLK_ESCAPE ||
                        event.code == SDLK_BACKSPACE)) {
                if (runtime_ != nullptr) {
                    if (!teleporterPromptReturnsToMap_) {
                        (void)runtime_->cancelPendingNativeItemUse();
                        (void)runtime_->cancelManualArmySend();
                    }
                    runtime_->state().dialogModeA87C = 0;
                    (void)runtime_->setProcessSelector(9);
                }
                teleporterPromptVisible_ = false;
                teleporterDestinationSelectionVisible_ = false;
                teleporterPromptReturnsToMap_ = false;
                teleporterProcess15Tap_.cancel();
                itemUseMenuVisible_ = false;
                manualSendActive_ = false;
                selectedArmySlot_ = -1;
                selectedSoldierCount_ = 0;
                statusText_ = "Teleporter prompt dismissed; no destination was committed.";
            }
            return;
        }
        if (teleporterProcess15Tap_.isAwaitingPoint()) {
            if (isMapPointerDown(event)) {
                (void)beginMapPointerGesture(event, MapPointerContext::process15);
                return;
            }
            if (isMapPointerMove(event) &&
                mapPointerGesture_.context == MapPointerContext::process15) {
                if (moveMapPointerGesture(event)) {
                    // A drag is a pan, not a pending single/double tap.
                    teleporterProcess15Tap_.begin();
                }
                return;
            }
            if (isMapPointerUp(event) &&
                mapPointerGesture_.context == MapPointerContext::process15) {
                const auto gesture = finishMapPointerGesture(event);
                if (!gesture.has_value()) return;
                if (gesture->moved) {
                    teleporterProcess15Tap_.begin();
                    statusText_ = "Process-15 map drag applied.";
                    return;
                }

                const float threshold = managerFpsA138_ * 8.0F / 30.0F;
                const auto captured = teleporterProcess15Tap_.capture(
                    gesture->nativePoint.x, gesture->nativePoint.y, threshold);
                if (captured.status ==
                    game::NativeDeferredMapTapCaptureStatus::rejected) {
                    statusText_ =
                        "Process-15 release was rejected because its coordinates or adaptive threshold are invalid.";
                    return;
                }
                if (captured.status ==
                    game::NativeDeferredMapTapCaptureStatus::double_tap) {
                    const auto outputPoint =
                        nativePointToOutputPoint(gesture->nativePoint);
                    const bool zoomStarted = outputPoint.has_value() &&
                        beginNativeDoubleTapZoom(outputPoint->x, outputPoint->y);
                    statusText_ = zoomStarted
                        ? "Process-15 double tap started the native 0.1-step zoom."
                        : nativeMapViewZoom_.isActive()
                            ? "Process-15 double tap was ignored while the current zoom is active."
                            : "Process-15 double tap could not resolve a supported map focus.";
                } else {
                    statusText_ =
                        "Process-15 single tap queued; awaiting the Manager-FPS adaptive expiry.";
                }
                return;
            }
            if (event.type == PlatformEventType::key_down &&
                (event.code == SDLK_ESCAPE || event.code == SDLK_BACKSPACE)) {
                mapPointerGesture_ = {};
                if (runtime_ != nullptr) {
                    (void)runtime_->setProcessSelector(9);
                    runtime_->state().dialogModeA87C = 0;
                }
                teleporterProcess15Tap_.cancel();
                statusText_ = "Process-15 deferred map tap cancelled.";
            }
            return;
        }
        if (teleporterDestinationSelectionVisible_) {
            if (event.type == PlatformEventType::mouse_button_down &&
                event.code == SDL_BUTTON_LEFT) {
                selectTeleporterDestinationAt(event.x, event.y);
            } else if (event.type == PlatformEventType::touch_down) {
                int width = 0;
                int height = 0;
                if (renderer_ != nullptr &&
                    SDL_GetRenderOutputSize(renderer_, &width, &height)) {
                    selectTeleporterDestinationAt(
                        event.x * static_cast<float>(width),
                        event.y * static_cast<float>(height));
                }
            } else if (event.type == PlatformEventType::key_down &&
                       (event.code == SDLK_ESCAPE ||
                        event.code == SDLK_BACKSPACE)) {
                if (runtime_ != nullptr) {
                    (void)runtime_->cancelPendingNativeItemUse();
                    (void)runtime_->cancelManualArmySend();
                    runtime_->state().dialogModeA87C = 0;
                    (void)runtime_->setProcessSelector(9);
                }
                teleporterDestinationSelectionVisible_ = false;
                teleporterPromptReturnsToMap_ = false;
                teleporterProcess15Tap_.cancel();
                itemUseMenuVisible_ = false;
                manualSendActive_ = false;
                selectedArmySlot_ = -1;
                selectedSoldierCount_ = 0;
                statusText_ = "Teleporter destination selection cancelled; provisional Sally send rolled back.";
            }
            return;
        }
        if (itemReplacementVisible_) {
            handleItemReplacementEvent(event);
            return;
        }
        if (itemFullMessageVisible_) {
            if (event.type == PlatformEventType::mouse_button_down ||
                event.type == PlatformEventType::touch_down ||
                (event.type == PlatformEventType::key_down &&
                 !event.repeat &&
                 (event.code == SDLK_ESCAPE || event.code == SDLK_BACKSPACE ||
                  event.code == SDLK_RETURN || event.code == SDLK_KP_ENTER ||
                  event.code == SDLK_SPACE))) {
                beginItemReplacement();
            }
            return;
        }
        if (itemGetVisible_) {
            if (event.type == PlatformEventType::mouse_button_down ||
                event.type == PlatformEventType::touch_down) {
                dismissItemGetPresentation();
                return;
            }
            if (event.type == PlatformEventType::key_down) {
                if (!event.repeat &&
                    (event.code == SDLK_ESCAPE || event.code == SDLK_BACKSPACE ||
                     event.code == SDLK_RETURN || event.code == SDLK_KP_ENTER ||
                     event.code == SDLK_SPACE)) {
                    dismissItemGetPresentation();
                }
                return;
            }
            return;
        }

        if (itemUsePresentationVisible_) {
            if (itemUsePresentationFailed_ &&
                event.type == PlatformEventType::key_down &&
                (event.code == SDLK_ESCAPE || event.code == SDLK_BACKSPACE) &&
                runtime_ != nullptr) {
                (void)runtime_->cancelPendingNativeItemUse();
                itemUsePresentationVisible_ = false;
                itemUsePresentationFailed_ = false;
                statusText_ = "Item use cancelled after an unavailable native service.";
            }
            return;
        }
        if (itemUseMenuVisible_) {
            if (event.type == PlatformEventType::key_down) {
                if (event.code == SDLK_ESCAPE || event.code == SDLK_BACKSPACE) {
                    itemUseMenuVisible_ = false;
                    statusText_ = "Inventory closed.";
                } else if (event.code == SDLK_UP || event.code == SDLK_KP_8) {
                    cycleItemUseSelection(-1);
                } else if (event.code == SDLK_DOWN || event.code == SDLK_KP_2) {
                    cycleItemUseSelection(1);
                } else if (event.code == SDLK_RETURN ||
                           event.code == SDLK_KP_ENTER ||
                           event.code == SDLK_SPACE) {
                    confirmItemUseSelection();
                }
            }
            return;
        }

        if (messageVisible_) {
            if (event.type == PlatformEventType::mouse_button_down &&
                event.code == SDL_BUTTON_LEFT) {
                (void)beginEventTextPointer(event, EventTextPointerKind::mouse);
                return;
            }
            if (event.type == PlatformEventType::touch_down) {
                (void)beginEventTextPointer(event, EventTextPointerKind::touch);
                return;
            }
            if (event.type == PlatformEventType::mouse_motion &&
                eventTextPointerKind_ == EventTextPointerKind::mouse) {
                moveEventTextPointer(event);
                return;
            }
            if (event.type == PlatformEventType::touch_motion &&
                eventTextPointerKind_ == EventTextPointerKind::touch) {
                moveEventTextPointer(event);
                return;
            }
            if (event.type == PlatformEventType::mouse_button_up &&
                event.code == SDL_BUTTON_LEFT &&
                eventTextPointerKind_ == EventTextPointerKind::mouse) {
                endEventTextPointer(event);
                return;
            }
            if (event.type == PlatformEventType::touch_up &&
                eventTextPointerKind_ == EventTextPointerKind::touch) {
                endEventTextPointer(event);
                return;
            }
            if (event.type == PlatformEventType::key_down) {
                if (!eventTextSeekBar_.visible() &&
                    (event.code == SDLK_RETURN ||
                     event.code == SDLK_KP_ENTER ||
                     event.code == SDLK_SPACE)) {
                    messageAdvanceRequested_ = true;
                }
                return;
            }
            // While the Script message yield is active, don't pass pointer
            // input through to the underlying Free Map base-selection layer.
            return;
        }

        if (isMapPointerDown(event)) {
            (void)beginMapPointerGesture(event, MapPointerContext::gameplay);
            return;
        }
        if (isMapPointerMove(event) &&
            mapPointerGesture_.context == MapPointerContext::gameplay) {
            if (moveMapPointerGesture(event)) {
                gameplayMapTap_.begin();
                statusText_ = "Map drag processed; tap selection suppressed.";
            }
            return;
        }
        if (isMapPointerUp(event) &&
            mapPointerGesture_.context == MapPointerContext::gameplay) {
            const auto gesture = finishMapPointerGesture(event);
            if (!gesture.has_value()) return;
            if (gesture->moved) {
                gameplayMapTap_.begin();
                return;
            }

            const auto outputPoint =
                nativePointToOutputPoint(gesture->nativePoint);
            if (!outputPoint.has_value()) return;

            // Native touchEnd bypasses the adaptive single-tap timer while
            // Game +0xA698 manual Sally mode is active.
            if (manualSendActive_) {
                selectAt(outputPoint->x, outputPoint->y);
                return;
            }

            const float threshold = managerFpsA138_ * 8.0F / 30.0F;
            const auto captured = gameplayMapTap_.capture(
                gesture->nativePoint.x, gesture->nativePoint.y, threshold);
            if (captured.status ==
                game::NativeDeferredMapTapCaptureStatus::double_tap) {
                (void)beginNativeDoubleTapZoom(
                    outputPoint->x, outputPoint->y);
            }
            return;
        }
        if (event.type == PlatformEventType::mouse_button_down &&
            event.code == SDL_BUTTON_RIGHT) {
            clearSelection();
            return;
        }
        if (event.type != PlatformEventType::key_down) return;

        if (event.code == SDLK_ESCAPE || event.code == SDLK_BACKSPACE) {
            clearSelection();
        } else if (event.code == SDLK_U && !event.repeat) {
            (void)openItemUseMenu();
        } else if (event.code == SDLK_F && !event.repeat) {
            automaticBattlesEnabled_ = !automaticBattlesEnabled_;
            lastAutomaticBattleUpdateMs_ = SDL_GetTicks();
            statusText_ = automaticBattlesEnabled_
                ? "Automatic battles enabled: one round per second; R/C remain manual controls."
                : "Automatic battles paused; use R/C for manual battle testing.";
        } else if (event.code == SDLK_R) {
            advanceSelectedBattle();
        } else if (event.code == SDLK_C) {
            settleSelectedBattle();
        } else if (event.code == SDLK_1 || event.code == SDLK_2 ||
                   event.code == SDLK_3 || event.code == SDLK_4) {
            selectedComputerState_ =
                static_cast<std::int32_t>(event.code - SDLK_1);
            statusText_ = "Selected Computer state " +
                std::to_string(selectedComputerState_ + 1) +
                ". M: MoveHead; A: A744 prefix; I: Inroad; S: SendArmy; T: Retreat; B: Bomb.";
        } else if (event.code == SDLK_M) {
            runSelectedComputerMoveHead();
        } else if (event.code == SDLK_A) {
            runSelectedComputerFuncHeadBomb();
        } else if (event.code == SDLK_S) {
            runSelectedComputerSendArmy();
        } else if (event.code == SDLK_B) {
            runSelectedComputerAvoidBomb();
        } else if (event.code == SDLK_I) {
            runSelectedComputerInroad();
        } else if (event.code == SDLK_T) {
            runSelectedComputerRetreat();
        } else if (event.code == SDLK_UP || event.code == SDLK_KP_PLUS) {
            adjustSelectedSoldiers(1);
        } else if (event.code == SDLK_DOWN || event.code == SDLK_KP_MINUS) {
            adjustSelectedSoldiers(-1);
        } else if (event.code == SDLK_RETURN ||
                   event.code == SDLK_KP_ENTER ||
                   event.code == SDLK_SPACE) {
            commitSelectedRoute();
        }
    }

    void cancelTransientInput() override {
        // Game::touchCancel in processes 9/15 clears transient pointer/tap
        // state only. It deliberately does not call cancelArmy() or roll back
        // the Game +0xA698 Sally send / provisional ARMY_DATA row.
        if (audioSettingsPointerActive_) {
            persistNativeAudioVolumePreference();
        }
        audioSettingsPointerActive_ = false;
        cancelEventTextPointer();
        mapPointerGesture_ = {};
        gameplayMapTap_.begin();
        if (teleporterProcess15Tap_.isAwaitingPoint()) {
            // Keep process15 alive and ready for the next physical release;
            // begin() clears the cancelled point and its elapsed counter.
            teleporterProcess15Tap_.begin();
            statusText_ =
                "Process-15 touch cancelled; the map-tap window is ready again.";
        }
    }

    void onSurfaceRestored(SDL_Window* window) override {
        // A platform surface may have been recreated after backgrounding.
        // Recreate only the renderer; the game/map runtime stays alive.
        (void)attachWindow(window);
    }

    // Script::skip restores normalized Game +0xA648/+0xA64C coordinates
    // before ScriptInit. Invert the paired native worldToViewPos transform to
    // recover the BASE_DATA world point that should sit at the map-view center.
    // The SDL graph then uses the same center-minus-world convention as its
    // existing mapScrollScript projection.
    void restoreMapViewPosition(float x, float y) override {
        if (runtime_ == nullptr) return;
        runtime_->state().mapViewPositionA648 = x;
        runtime_->state().mapViewPositionA64C = y;

        const auto mapIndex = runtime_->state().mapIndexA7E0;
        const auto scale = runtime_->state().cameraScaleA644;
        if (!mapIndex.has_value() || !scale.has_value()) {
            mapViewProjectionApplied_ = false;
            statusText_ = "Native MapView position restored; SDL camera transform inputs are unavailable.";
            return;
        }

        const auto world = game::nativeMapViewToWorldPosition(
            *mapIndex, *scale, x, y);
        if (!world.has_value()) {
            mapViewProjectionApplied_ = false;
            statusText_ = "Native MapView position restored; its Matrix row or scale is unsupported.";
            return;
        }

        const auto viewerWorldCenter = mapWorldCenter();
        cameraOffsetX_ = viewerWorldCenter.x - world->x;
        cameraOffsetY_ = viewerWorldCenter.y - world->y;
        targetCameraOffsetX_ = cameraOffsetX_;
        targetCameraOffsetY_ = cameraOffsetY_;
        mapScrollActive_ = false;
        pendingMapScrollTargetBase_.reset();
        mapViewProjectionApplied_ = true;
        statusText_ = "Native MapView position restored into the SDL world projection.";
    }

    // Paired ARMv6/ARMv7 ScriptInit writes: Script +0x0C=0, +0x10=0,
    // +0x120=-1, +0x13C=0 and +0x150=-1. Other ScriptInit side effects
    // (ShakeInit and opaque fields +0x194/+0x198/+0x75C/+0x760/+0x764/+0xB44)
    // are not represented by this bounded snapshot and are not fabricated.
    void scriptInit(script::ScriptEventRuntimeSnapshot& snapshot) override {
        if (runtime_ != nullptr) {
            runtime_->state().scriptTimerFlagsA710 = 0u;
            runtime_->state().scriptTimerValueA714 = 0;
        }
        if (snapshot.visualEffects.has_value()) {
            snapshot.visualEffects->fadeDirection120 = -1;
            snapshot.visualEffects->flashCountdown13C = 0;
            snapshot.visualEffects->toneDirection150 = -1;
        }
    }

private:
    [[nodiscard]] std::string itemUseName(std::int32_t itemId) const {
        const auto localized = itemLocalization_.lookup(itemId);
        if (localized && localized.name.has_value()) {
            return std::string(
                localized.name->data(), localized.name->size());
        }
        return "Item ID " + std::to_string(itemId);
    }

    [[nodiscard]] bool openItemUseMenu() {
        if (runtime_ == nullptr) {
            statusText_ = "Game runtime is unavailable.";
            return false;
        }
        if (scriptIsRunning()) {
            statusText_ = "Finish the active Script event before opening inventory.";
            return false;
        }
        if (runtime_->pendingNativeItemUse().has_value()) {
            statusText_ = "An item is already being used.";
            return false;
        }
        const auto activeState = runtime_->state().activeStateIndexA7E8;
        if (!activeState.has_value() || *activeState < 0 ||
            *activeState >= static_cast<std::int32_t>(game::kStateCount)) {
            statusText_ = "Active faction inventory is unavailable.";
            return false;
        }
        const auto inventory =
            runtime_->mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
        if (!inventory.has_value()) {
            statusText_ = "Native item inventory is unavailable.";
            return false;
        }
        itemUseStateIndex_ = *activeState;
        itemUseSelectedSlot_ = -1;
        const auto& slots =
            (*inventory)[static_cast<std::size_t>(*activeState)];
        for (std::size_t slot = 0; slot < slots.size(); ++slot) {
            if (slots[slot] >= 0) {
                itemUseSelectedSlot_ = static_cast<std::int32_t>(slot);
                break;
            }
        }
        itemUseMenuVisible_ = true;
        statusText_ = itemUseSelectedSlot_ >= 0
            ? "Inventory opened. Up/Down selects a raw slot; Enter uses supported items."
            : "Inventory is empty.";
        return true;
    }

    [[nodiscard]] static SDL_FRect scriptYesNoPanelRect(
        int width, int height) noexcept {
        const float panelWidth = std::max(
            160.0F,
            std::min(460.0F, static_cast<float>(width) - 24.0F));
        constexpr float panelHeight = 144.0F;
        return SDL_FRect{
            (static_cast<float>(width) - panelWidth) * 0.5F,
            std::max(12.0F,
                (static_cast<float>(height) - panelHeight) * 0.5F),
            panelWidth,
            panelHeight
        };
    }

    [[nodiscard]] static std::array<SDL_FRect, 2> scriptYesNoButtonRects(
        int width, int height) noexcept {
        const SDL_FRect panel = scriptYesNoPanelRect(width, height);
        const float buttonWidth = (panel.w - 56.0F) * 0.5F;
        const float buttonY = panel.y + 86.0F;
        return {{
            SDL_FRect{panel.x + 20.0F, buttonY, buttonWidth, 40.0F},
            SDL_FRect{
                panel.x + 36.0F + buttonWidth,
                buttonY,
                buttonWidth,
                40.0F
            }
        }};
    }

    void queueScriptYesNoChoice(std::int32_t selection) {
        if (selection < 0 || selection > 1 ||
            pendingScriptChoiceIndex_.has_value()) {
            return;
        }
        selectedScriptChoiceIndex_ = selection;
        pendingScriptChoiceIndex_ = selection;
        statusText_ = "Script Choice " + std::to_string(selection + 1) +
            " selected; applying the native branch on the next update.";
    }

    void handleScriptYesNoEvent(const PlatformEvent& event) {
        if (pendingScriptChoiceIndex_.has_value()) return;

        if (event.type == PlatformEventType::key_down && !event.repeat) {
            if (event.code == SDLK_LEFT || event.code == SDLK_UP) {
                selectedScriptChoiceIndex_ = 0;
                statusText_ = "Script Choice 1 selected. Press Enter to continue.";
            } else if (event.code == SDLK_RIGHT || event.code == SDLK_DOWN) {
                selectedScriptChoiceIndex_ = 1;
                statusText_ = "Script Choice 2 selected. Press Enter to continue.";
            } else if (event.code == SDLK_1 || event.code == SDLK_KP_1) {
                queueScriptYesNoChoice(0);
            } else if (event.code == SDLK_2 || event.code == SDLK_KP_2) {
                queueScriptYesNoChoice(1);
            } else if (event.code == SDLK_RETURN ||
                       event.code == SDLK_KP_ENTER ||
                       event.code == SDLK_SPACE) {
                queueScriptYesNoChoice(selectedScriptChoiceIndex_);
            }
            return;
        }

        if (event.type == PlatformEventType::mouse_button_up &&
            event.code == SDL_BUTTON_LEFT) {
            int width = 0;
            int height = 0;
            if (renderer_ == nullptr ||
                !SDL_GetRenderOutputSize(renderer_, &width, &height)) {
                return;
            }
            const auto buttons = scriptYesNoButtonRects(width, height);
            for (std::size_t i = 0; i < buttons.size(); ++i) {
                const auto& rect = buttons[i];
                if (event.x >= rect.x && event.x < rect.x + rect.w &&
                    event.y >= rect.y && event.y < rect.y + rect.h) {
                    queueScriptYesNoChoice(static_cast<std::int32_t>(i));
                    return;
                }
            }
            return;
        }

        if (event.type == PlatformEventType::touch_up) {
            int width = 0;
            int height = 0;
            if (renderer_ == nullptr ||
                !SDL_GetRenderOutputSize(renderer_, &width, &height)) {
                return;
            }
            const float x = event.x * static_cast<float>(width);
            const float y = event.y * static_cast<float>(height);
            const auto buttons = scriptYesNoButtonRects(width, height);
            for (std::size_t i = 0; i < buttons.size(); ++i) {
                const auto& rect = buttons[i];
                if (x >= rect.x && x < rect.x + rect.w &&
                    y >= rect.y && y < rect.y + rect.h) {
                    queueScriptYesNoChoice(static_cast<std::int32_t>(i));
                    return;
                }
            }
        }
    }

    void cycleItemUseSelection(std::int32_t direction) {
        if (runtime_ == nullptr || itemUseStateIndex_ < 0) return;
        const auto inventory =
            runtime_->mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
        if (!inventory.has_value()) {
            statusText_ = "Native item inventory is unavailable.";
            return;
        }
        const auto& slots =
            (*inventory)[static_cast<std::size_t>(itemUseStateIndex_)];
        std::int32_t next = itemUseSelectedSlot_;
        for (std::size_t attempt = 0; attempt < slots.size(); ++attempt) {
            next = (next + direction + static_cast<std::int32_t>(slots.size())) %
                static_cast<std::int32_t>(slots.size());
            if (slots[static_cast<std::size_t>(next)] >= 0) {
                itemUseSelectedSlot_ = next;
                statusText_ =
                    "Selected inventory slot " + std::to_string(next) +
                    ": " + itemUseName(slots[static_cast<std::size_t>(next)]) + ".";
                return;
            }
        }
        itemUseSelectedSlot_ = -1;
        statusText_ = "Inventory is empty.";
    }

    void confirmItemUseSelection() {
        if (runtime_ == nullptr || itemUseStateIndex_ < 0 ||
            itemUseSelectedSlot_ < 0) {
            statusText_ = "Select a non-empty inventory slot first.";
            return;
        }
        const auto inventory =
            runtime_->mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
        if (!inventory.has_value()) {
            statusText_ = "Native item inventory is unavailable.";
            return;
        }
        const std::int32_t itemId =
            (*inventory)[static_cast<std::size_t>(itemUseStateIndex_)]
                       [static_cast<std::size_t>(itemUseSelectedSlot_)];
        const bool teleporter = itemId % 10 == 6;
        const auto begin = teleporter
            ? runtime_->beginNativeTeleporterDestinationSelection(
                  itemUseStateIndex_, itemUseSelectedSlot_)
            : runtime_->beginNativeItemUse(
                  itemUseStateIndex_, itemUseSelectedSlot_, selectedBase_);
        if (!begin) {
            statusText_ = begin.status ==
                    engine::NativeItemUseBeginStatus::team_data_unavailable
                ? "Hold needs confirmed team assignments for all four factions; this map does not provide them."
                : "Item " + std::to_string(itemId) +
                    " cannot be used (runtime status " +
                    std::to_string(static_cast<int>(begin.status)) + ").";
            return;
        }

        itemUseMenuVisible_ = false;
        itemUsePresentationFailed_ = false;
        itemUsePresentationItemId_ = itemId;
        itemUsePresentationItemName_ = itemUseName(itemId);
        itemUseUpdatePassCount_ = 0;
        if (teleporter) {
            teleporterPromptVisible_ = true;
            teleporterDestinationSelectionVisible_ = false;
            itemUsePresentationVisible_ = false;
            teleporterPromptReturnsToMap_ =
                runtime_->state().processSelector == 15;
            if (teleporterPromptReturnsToMap_) {
                manualSendActive_ = false;
                selectedArmySlot_ = -1;
                selectedSoldierCount_ = 0;
                statusText_ =
                    "Teleporter is not usable outside Sally mode. Dismiss this native process-15 prompt; the item is not consumed.";
            } else {
                statusText_ =
                    "Teleporter prepared from the active Sally send. Press Enter or tap to dismiss the process-16 prompt, then choose a destination.";
            }
            return;
        }

        itemUsePresentationVisible_ = true;
        statusText_ =
            "Using " + itemUsePresentationItemName_ +
            ". Native ItemUsed completion is 31 update passes.";
    }

    void drawItemUseMenu(int width, int height) {
        if (!itemUseMenuVisible_ || renderer_ == nullptr) return;
        constexpr float panelWidth = 430.0F;
        constexpr float panelHeight = 250.0F;
        const SDL_FRect panel{
            (static_cast<float>(width) - panelWidth) * 0.5F,
            (static_cast<float>(height) - panelHeight) * 0.5F,
            panelWidth, panelHeight
        };
        (void)SDL_SetRenderDrawColor(renderer_, 9, 15, 25, 248);
        (void)SDL_RenderFillRect(renderer_, &panel);
        (void)SDL_SetRenderDrawColor(renderer_, 184, 197, 215, 255);
        (void)SDL_RenderRect(renderer_, &panel);
        (void)SDL_SetRenderDrawColor(renderer_, 238, 242, 247, 255);
        drawText(panel.x + 20.0F, panel.y + 16.0F,
            "Inventory - active State " +
                std::to_string(itemUseStateIndex_ + 1));
        const auto inventory = runtime_ != nullptr
            ? runtime_->mapRuntime().stateDataRuntime().copyItemInventorySnapshot()
            : std::nullopt;
        if (!inventory.has_value() || itemUseStateIndex_ < 0) {
            drawText(panel.x + 24.0F, panel.y + 54.0F,
                "Inventory data unavailable.");
        } else {
            const auto& slots =
                (*inventory)[static_cast<std::size_t>(itemUseStateIndex_)];
            for (std::size_t slot = 0; slot < slots.size(); ++slot) {
                const std::int32_t itemId = slots[slot];
                const bool selected =
                    static_cast<std::int32_t>(slot) == itemUseSelectedSlot_;
                const std::string slotPrefix =
                    selected ? std::string{"> "} : std::string{"  "};
                const std::string label = itemId < 0
                    ? ("  Slot " + std::to_string(slot) + ": empty")
                    : (slotPrefix + "Slot " + std::to_string(slot) + ": " +
                       itemUseName(itemId) + "  [ID " +
                       std::to_string(itemId) + "]");
                (void)SDL_SetRenderDrawColor(
                    renderer_, selected ? 255 : 220, selected ? 220 : 229,
                    selected ? 150 : 239, 255);
                drawText(panel.x + 26.0F,
                    panel.y + 48.0F + static_cast<float>(slot) * 27.0F,
                    label);
            }
        }
        (void)SDL_SetRenderDrawColor(renderer_, 195, 205, 218, 255);
        drawText(panel.x + 20.0F, panel.y + panel.h - 42.0F,
            "Up/Down: select raw slot   Enter: use   Escape: close");
        drawText(panel.x + 20.0F, panel.y + panel.h - 24.0F,
            "Connected: timed items, Hold, Shield, Teleporter (active Sally), Bomb, Field HQ and Draft.");
    }

    void drawItemUsedPresentation(int width, int height) {
        if (!itemUsePresentationVisible_ || renderer_ == nullptr) return;
        constexpr float panelWidth = 430.0F;
        constexpr float panelHeight = 150.0F;
        const SDL_FRect panel{
            (static_cast<float>(width) - panelWidth) * 0.5F,
            (static_cast<float>(height) - panelHeight) * 0.5F,
            panelWidth, panelHeight
        };
        (void)SDL_SetRenderDrawColor(renderer_, 8, 11, 18, 250);
        (void)SDL_RenderFillRect(renderer_, &panel);
        (void)SDL_SetRenderDrawColor(renderer_, 229, 194, 112, 255);
        (void)SDL_RenderRect(renderer_, &panel);
        (void)SDL_SetRenderDrawColor(renderer_, 238, 242, 247, 255);
        drawText(panel.x + 20.0F, panel.y + 18.0F, "Item used");
        drawWrappedText(itemUsePresentationItemName_,
            panel.x + 20.0F, panel.y + 45.0F, panel.w - 40.0F, 2u);
        if (!itemUsePresentationFailed_) {
            drawText(panel.x + 20.0F, panel.y + 92.0F,
                "Native ItemUsed update passes: " +
                    std::to_string(itemUseUpdatePassCount_) + "/31");
            (void)SDL_SetRenderDrawColor(renderer_, 170, 180, 195, 255);
            const SDL_FRect track{
                panel.x + 20.0F, panel.y + 116.0F, panel.w - 40.0F, 8.0F
            };
            (void)SDL_RenderFillRect(renderer_, &track);
            const float fraction = std::clamp(
                static_cast<float>(itemUseUpdatePassCount_) / 31.0F,
                0.0F, 1.0F);
            (void)SDL_SetRenderDrawColor(renderer_, 221, 175, 91, 255);
            const SDL_FRect progress{
                track.x, track.y, track.w * fraction, track.h
            };
            (void)SDL_RenderFillRect(renderer_, &progress);
        } else {
            drawText(panel.x + 20.0F, panel.y + 98.0F,
                "A required native item-use input is unavailable.");
            drawText(panel.x + 20.0F, panel.y + 122.0F,
                "Escape: cancel this viewer item-use attempt.");
        }
    }

    [[nodiscard]] bool scheduleFreeMapStartScript() {
        if (runtime_ == nullptr) {
            lastRuntimeAttachError_ = "Free Map runtime is not attached.";
            return false;
        }
        const auto startScript = runtime_->runNativeScriptStart(this);
        if (!startScript.has_value()) {
            lastRuntimeAttachError_ =
                "Native RunStartScript requires a loaded Script event snapshot.";
            return false;
        }
        if (!*startScript) {
            lastRuntimeAttachError_ =
                "Native RunStartScript could not reserve the deferred Script event (status " +
                std::to_string(static_cast<int>(startScript->status)) + ").";
            return false;
        }
        lastRuntimeAttachError_.clear();
        return true;
    }

    [[nodiscard]] bool nativeAudioSliderScreenRect(
        int outputWidth, int outputHeight, SDL_FRect& rect,
        float& scale) const noexcept {
        if (outputWidth <= 0 || outputHeight <= 0) return false;
        scale = std::min(
            static_cast<float>(outputWidth) / 480.0F,
            static_cast<float>(outputHeight) / 320.0F);
        if (!(scale > 0.0F)) return false;
        const float originX =
            (static_cast<float>(outputWidth) - 480.0F * scale) * 0.5F;
        const float originY =
            (static_cast<float>(outputHeight) - 320.0F * scale) * 0.5F;
        rect = {
            originX + resources::kNativeAudioSliderX * scale,
            originY + resources::kNativeAudioSliderY * scale,
            resources::kNativeAudioSliderWidth * scale,
            resources::kNativeAudioSliderHeight * scale
        };
        return true;
    }

    void loadNativeAudioVolumePreference() {
        char* preferencePath = SDL_GetPrefPath(
            "metastigma-translations", "HillsAndRiversRemain");
        if (preferencePath == nullptr) {
            audioVolumePreferenceStoreReady_ = false;
            return;
        }
        audioVolumePreferenceStore_ =
            Sdl3AudioVolumePreferenceStore(
                std::filesystem::path(preferencePath));
        SDL_free(preferencePath);
        audioVolumePreferenceStoreReady_ = true;
        const auto savedPreferences =
            audioVolumePreferenceStore_.loadPreferences();
        if (savedPreferences.has_value()) {
            (void)audio_.setNativeVolume(savedPreferences->volume);
            (void)audio_.setBackgroundMusicEnabled(
                savedPreferences->bgmEnabled);
            (void)audio_.setSoundEffectsEnabled(
                savedPreferences->soundEffectsEnabled);
        }
    }

    void persistNativeAudioVolumePreference() {
        if (!audioVolumePreferenceStoreReady_) return;
        if (!audioVolumePreferenceStore_.save(audio_.nativeVolume())) {
            statusText_ =
                "Audio volume changed, but the user preference file could not be saved.";
        }
    }

    void updateNativeAudioVolumeFromPointer(float pointerX) {
        if (renderer_ == nullptr) return;
        int outputWidth = 0;
        int outputHeight = 0;
        if (!SDL_GetRenderOutputSize(
                renderer_, &outputWidth, &outputHeight)) return;
        SDL_FRect slider{};
        float scale = 1.0F;
        if (!nativeAudioSliderScreenRect(
                outputWidth, outputHeight, slider, scale)) return;
        const float volume =
            resources::nativeAudioVolumeFromSliderPointer(
                pointerX, slider.x, slider.w, scale);
        (void)audio_.setNativeVolume(volume);
        statusText_ = "Native shared audio volume: " +
            std::to_string(static_cast<int>(std::lround(volume * 100.0F))) +
            "%.";
    }

    void adjustNativeAudioVolume(int direction) {
        const float volume = resources::stepNativeCommonAudioVolume(
            audio_.nativeVolume(), direction);
        (void)audio_.setNativeVolume(volume);
        persistNativeAudioVolumePreference();
        statusText_ = "Native shared audio volume: " +
            std::to_string(static_cast<int>(std::lround(volume * 100.0F))) +
            "%.";
    }

    void handleAudioSettingsEvent(const PlatformEvent& event) {
        if (event.type == PlatformEventType::key_down) {
            if (event.code == SDLK_ESCAPE || event.code == SDLK_BACKSPACE) {
                audioSettingsVisible_ = false;
                audioSettingsPointerActive_ = false;
                statusText_ = "Audio settings closed.";
            } else if (event.code == SDLK_LEFT || event.code == SDLK_DOWN ||
                       event.code == SDLK_KP_MINUS || event.code == SDLK_LEFTBRACKET) {
                adjustNativeAudioVolume(-1);
            } else if (event.code == SDLK_RIGHT || event.code == SDLK_UP ||
                       event.code == SDLK_KP_PLUS || event.code == SDLK_RIGHTBRACKET) {
                adjustNativeAudioVolume(1);
            } else if (event.code == SDLK_HOME) {
                (void)audio_.setNativeVolume(0.0F);
                persistNativeAudioVolumePreference();
                statusText_ = "Native shared audio volume: 0%.";
            } else if (event.code == SDLK_END) {
                (void)audio_.setNativeVolume(1.0F);
                persistNativeAudioVolumePreference();
                statusText_ = "Native shared audio volume: 100%.";
            }
            return;
        }

        const bool pointerDown =
            (event.type == PlatformEventType::mouse_button_down &&
             event.code == SDL_BUTTON_LEFT) ||
            event.type == PlatformEventType::touch_down;
        const bool pointerMove =
            event.type == PlatformEventType::mouse_motion ||
            event.type == PlatformEventType::touch_motion;
        const bool pointerUp =
            (event.type == PlatformEventType::mouse_button_up &&
             event.code == SDL_BUTTON_LEFT) ||
            event.type == PlatformEventType::touch_up;

        if (pointerUp && audioSettingsPointerActive_) {
            float pointerX = 0.0F;
            float pointerY = 0.0F;
            if (eventTextPointerPosition(event, pointerX, pointerY)) {
                updateNativeAudioVolumeFromPointer(pointerX);
            }
            audioSettingsPointerActive_ = false;
            persistNativeAudioVolumePreference();
            return;
        }

        if (pointerDown || (pointerMove && audioSettingsPointerActive_)) {
            float pointerX = 0.0F;
            float pointerY = 0.0F;
            if (!eventTextPointerPosition(event, pointerX, pointerY)) return;
            if (pointerDown) {
                int outputWidth = 0;
                int outputHeight = 0;
                if (!SDL_GetRenderOutputSize(
                        renderer_, &outputWidth, &outputHeight)) return;
                SDL_FRect slider{};
                float scale = 1.0F;
                if (!nativeAudioSliderScreenRect(
                        outputWidth, outputHeight, slider, scale)) return;
                const SDL_FRect hitArea{
                    slider.x - 8.0F * scale,
                    slider.y - 10.0F * scale,
                    slider.w + 16.0F * scale,
                    slider.h + 20.0F * scale
                };
                if (pointerX < hitArea.x ||
                    pointerX > hitArea.x + hitArea.w ||
                    pointerY < hitArea.y ||
                    pointerY > hitArea.y + hitArea.h) {
                    return;
                }
                audioSettingsPointerActive_ = true;
            }
            updateNativeAudioVolumeFromPointer(pointerX);
        }
    }

    void drawAudioSettingsPanel(int outputWidth, int outputHeight) {
        if (!audioSettingsVisible_ || renderer_ == nullptr) return;
        float scale = std::min(
            static_cast<float>(outputWidth) / 480.0F,
            static_cast<float>(outputHeight) / 320.0F);
        if (!(scale > 0.0F)) return;
        const float originX =
            (static_cast<float>(outputWidth) - 480.0F * scale) * 0.5F;
        const float originY =
            (static_cast<float>(outputHeight) - 320.0F * scale) * 0.5F;
        SDL_FRect slider{};
        float sliderScale = 1.0F;
        if (!nativeAudioSliderScreenRect(
                outputWidth, outputHeight, slider, sliderScale)) return;

        // Panel placement remains the native Config::createSlider rectangle.
        // Its slider chrome and thumb now use the original CgBI atlas.
        const SDL_FRect panel{
            originX + 205.0F * scale,
            originY + 9.0F * scale,
            268.0F * scale,
            76.0F * scale
        };
        (void)SDL_SetRenderDrawColor(renderer_, 9, 15, 25, 248);
        (void)SDL_RenderFillRect(renderer_, &panel);
        (void)SDL_SetRenderDrawColor(renderer_, 184, 197, 215, 255);
        (void)SDL_RenderRect(renderer_, &panel);

        (void)SDL_SetRenderDrawColor(renderer_, 238, 242, 247, 255);
        drawText(panel.x + 8.0F * scale, panel.y + 7.0F * scale,
            "Sound volume: " +
                std::to_string(static_cast<int>(std::lround(
                    audio_.nativeVolume() * 100.0F))) + "%");

        const float knobWidth =
            resources::kNativeAudioSliderKnobWidth * scale;
        const float knobHeight =
            resources::kNativeAudioSliderHeight * scale;
        const float knobTravel = std::max(0.0F, slider.w - knobWidth);
        const float volume = resources::clampNativeCommonAudioVolume(
            audio_.nativeVolume());
        const float knobX = slider.x + knobTravel * volume;
        const SDL_FRect knob{
            knobX, slider.y + (slider.h - knobHeight) * 0.5F,
            knobWidth, knobHeight
        };

        const auto seekbarAtlasIndex = yasAtlasImageIndex("sound_seekbar.png");
        const bool hasNativeSeekbar = seekbarAtlasIndex.has_value() &&
            yasAtlasTextures_[*seekbarAtlasIndex] != nullptr;
        if (hasNativeSeekbar) {
            SDL_Texture* seekbarTexture =
                yasAtlasTextures_[*seekbarAtlasIndex];
            // Original 64x64 atlas: circular thumb at (0,0,26,26),
            // inactive capsule at (0,25,24,13), active capsule at
            // (0,37,24,12). Keep the source artwork intact and scale only
            // its destination rectangles to the native 480x320 slider.
            const SDL_FRect thumbSource{0.0F, 0.0F, 26.0F, 26.0F};
            const SDL_FRect trackSource{0.0F, 26.0F, 24.0F, 12.0F};
            const SDL_FRect fillSource{0.0F, 38.0F, 24.0F, 10.0F};
            const float trackHeight = 12.0F * scale;
            const float trackY = slider.y + (slider.h - trackHeight) * 0.5F;
            const SDL_FRect trackDestination{
                slider.x, trackY, slider.w, trackHeight
            };
            (void)SDL_RenderTexture(
                renderer_, seekbarTexture, &trackSource, &trackDestination);
            const float filledWidth = std::clamp(
                knobX + knobWidth * 0.5F - slider.x, 0.0F, slider.w);
            if (filledWidth > 0.0F) {
                const SDL_FRect fillDestination{
                    slider.x, trackY, filledWidth, trackHeight
                };
                (void)SDL_RenderTexture(
                    renderer_, seekbarTexture, &fillSource, &fillDestination);
            }
            const SDL_FRect thumbDestination{
                knob.x - 5.0F * scale, knob.y - 5.0F * scale,
                26.0F * scale, 26.0F * scale
            };
            (void)SDL_RenderTexture(
                renderer_, seekbarTexture, &thumbSource, &thumbDestination);
        } else {
            const float trackHeight = 6.0F * scale;
            const float trackY = slider.y +
                (slider.h - trackHeight) * 0.5F;
            const SDL_FRect track{
                slider.x, trackY, slider.w, trackHeight
            };
            (void)SDL_SetRenderDrawColor(renderer_, 72, 83, 101, 255);
            (void)SDL_RenderFillRect(renderer_, &track);
            const SDL_FRect filled{
                slider.x, trackY, knobX + knobWidth * 0.5F - slider.x,
                trackHeight
            };
            (void)SDL_SetRenderDrawColor(renderer_, 90, 165, 226, 255);
            (void)SDL_RenderFillRect(renderer_, &filled);
            (void)SDL_SetRenderDrawColor(renderer_, 244, 246, 250, 255);
            (void)SDL_RenderFillRect(renderer_, &knob);
            (void)SDL_SetRenderDrawColor(renderer_, 31, 43, 61, 255);
            (void)SDL_RenderRect(renderer_, &knob);
        }

        (void)SDL_SetRenderDrawColor(renderer_, 195, 205, 218, 255);
        drawText(panel.x + 8.0F * scale, panel.y + 55.0F * scale,
            "V/Esc close  |  Left/Right adjust  |  drag slider");
    }

    [[nodiscard]] std::vector<std::int32_t>
    freeMapGeneralCandidates() const {
        std::vector<std::int32_t> candidates{
            0, 1, 2, 9, 3, 10, 4, 5, 6
        };
        if (runtime_ == nullptr) return candidates;

        // TeamConfig::createGenerals inserts map-specific fixed Piece entries
        // in addition to the ordinary selectable list. Keep those entries
        // scoped to the maps whose confirmed setup contains the Piece.
        switch (runtime_->mapRuntime().map().actualMapId) {
        case 29:
            candidates.push_back(11);
            break;
        case 30:
        case 31:
        case 34:
            candidates.push_back(7);
            break;
        default:
            break;
        }
        return candidates;
    }

    [[nodiscard]] bool hasFreeMapGeneralRegulationOverride() const noexcept {
        if (runtime_ == nullptr) return false;
        const auto& prefix = runtime_->mapRuntime().map().rawPrefix;
        return prefix[0] == 0x31u && (prefix[11] & 0x02u) != 0u;
    }

    void cycleParticipantGeneralSelection(std::int32_t direction) {
        if (hasFreeMapGeneralRegulationOverride()) {
            statusText_ = "General IDs are fixed by this map's SetRegulation data.";
            return;
        }
        const auto candidates = freeMapGeneralCandidates();
        if (candidates.empty()) {
            statusText_ = "No selectable Generals are available for this map.";
            return;
        }
        const auto current = participantSetupGeneralIds_[
            static_cast<std::size_t>(participantSetupGeneralState_)];
        const auto found = std::find(
            candidates.begin(), candidates.end(), current);
        std::int32_t candidateIndex = found == candidates.end()
            ? (direction >= 0 ? -1 : 0)
            : static_cast<std::int32_t>(found - candidates.begin());
        const std::int32_t count =
            static_cast<std::int32_t>(candidates.size());
        candidateIndex = (candidateIndex + direction + count) % count;
        participantSetupGeneralIds_[static_cast<std::size_t>(
            participantSetupGeneralState_)] =
                candidates[static_cast<std::size_t>(candidateIndex)];

        statusText_ =
            "State " + std::to_string(participantSetupGeneralState_ + 1) +
            " General ID " +
            std::to_string(participantSetupGeneralIds_[static_cast<std::size_t>(
                participantSetupGeneralState_)]) +
            ". Tab selects a state; Up/Down changes its General.";
    }

    [[nodiscard]] bool beginParticipantSetupOrStart() {
        if (runtime_ == nullptr) {
            lastRuntimeAttachError_ = "StageConfig has no attached Game runtime.";
            return false;
        }

        participantSetupVisible_ = false;
        bool enteredGeneralsAvailable = enteredStateMaskA7EC_.has_value();
        if (enteredStateMaskA7EC_.has_value()) {
            for (std::size_t stateIndex = 0;
                 stateIndex < game::kStateCount; ++stateIndex) {
                const std::uint32_t bit =
                    std::uint32_t{1} << static_cast<unsigned int>(stateIndex);
                if ((*enteredStateMaskA7EC_ & bit) == 0u) continue;
                const auto general =
                    runtime_->mapRuntime().stateDataRuntime().generalIndex(
                        static_cast<std::int32_t>(stateIndex));
                if (!general.has_value() || *general < 0 ||
                    *general >= static_cast<std::int32_t>(
                        game::native_free_map_item_detail::kGeneralIdCount)) {
                    enteredGeneralsAvailable = false;
                    break;
                }
            }
        }

        if (!enteredGeneralsAvailable) {
            participantSetupVisible_ = true;
            statusText_ =
                hasFreeMapGeneralRegulationOverride()
                    ? "Choose participants. General IDs are fixed by map regulation."
                    : "Choose participants and a General for each state before starting.";
            return true;
        }

        const auto inventory = runtime_->runNativeFreeMapSetFreeItemPass();
        if (!inventory) {
            lastRuntimeAttachError_ =
                "Native Free Map SetFreeItem failed (status " +
                std::to_string(static_cast<int>(inventory.status)) + ").";
            statusText_ = lastRuntimeAttachError_;
            participantSetupVisible_ = true;
            return false;
        }
        freeMapInventoryInitialized_ = true;
        lastGeneratedItemCount_ = inventory.totalItemsGenerated;
        if (!scheduleFreeMapStartScript()) {
            participantSetupVisible_ = true;
            statusText_ = lastRuntimeAttachError_;
            return false;
        }

        char maskText[128]{};
        std::snprintf(maskText, sizeof(maskText),
            "Free Map started with participant mask 0x%02X; %d item(s) generated.",
            static_cast<unsigned int>(participantSetupMask_),
            static_cast<int>(lastGeneratedItemCount_));
        statusText_ = maskText;
        return true;
    }

    void updateStageConfigStatus() {
        statusText_ =
            "Difficulty index " +
            std::to_string(stageConfigSelection_.difficultyIndex) +
            " (0-4); starting items " +
            std::to_string(stageConfigSelection_.initialItemCount) +
            " (0-5). Left/Right: difficulty; Up/Down: items; Enter: continue.";
    }

    [[nodiscard]] static SDL_FRect stageConfigPanelRect(
        int width, int height) noexcept {
        const float panelWidth = std::min(
            560.0F, std::max(240.0F, static_cast<float>(width) - 32.0F));
        constexpr float panelHeight = 220.0F;
        return SDL_FRect{
            (static_cast<float>(width) - panelWidth) * 0.5F,
            (static_cast<float>(height) - panelHeight) * 0.5F,
            panelWidth, panelHeight
        };
    }

    [[nodiscard]] static std::array<SDL_FRect, 4>
    stageConfigControlRects(int width, int height) noexcept {
        const SDL_FRect panel = stageConfigPanelRect(width, height);
        const float left = panel.x + panel.w - 118.0F;
        const float right = panel.x + panel.w - 70.0F;
        return {{
            SDL_FRect{left, panel.y + 58.0F, 36.0F, 28.0F},
            SDL_FRect{right, panel.y + 58.0F, 36.0F, 28.0F},
            SDL_FRect{left, panel.y + 96.0F, 36.0F, 28.0F},
            SDL_FRect{right, panel.y + 96.0F, 36.0F, 28.0F}
        }};
    }

    void commitStageConfig() {
        if (runtime_ == nullptr || !stageConfigSelection_.valid()) {
            statusText_ =
                "StageConfig cannot be committed: native values are unavailable or invalid.";
            return;
        }
        runtime_->state().difficultyIndexA7F0 =
            stageConfigSelection_.difficultyIndex;
        runtime_->state().freeMapInitialItemCountA82C =
            stageConfigSelection_.initialItemCount;
        stageConfigVisible_ = false;
        if (!beginParticipantSetupOrStart()) {
            // A failed inventory/script startup stays visible in the
            // participant panel so the user can retry without losing the
            // chosen StageConfig values or generating duplicate items.
            participantSetupVisible_ = true;
        }
    }

    void applyStageConfigAdjustment(std::int32_t action) {
        bool changed = false;
        switch (action) {
        case 0:
            changed = stageConfigSelection_.adjustDifficulty(-1);
            break;
        case 1:
            changed = stageConfigSelection_.adjustDifficulty(1);
            break;
        case 2:
            changed = stageConfigSelection_.adjustInitialItemCount(-1);
            break;
        case 3:
            changed = stageConfigSelection_.adjustInitialItemCount(1);
            break;
        default:
            return;
        }
        if (changed) {
            updateStageConfigStatus();
        } else {
            statusText_ =
                "StageConfig value is already at its native boundary.";
        }
    }

    void handleStageConfigEvent(const PlatformEvent& event) {
        if (event.type == PlatformEventType::key_down) {
            if (event.repeat) return;
            switch (event.code) {
            case SDLK_LEFT:
                applyStageConfigAdjustment(0);
                return;
            case SDLK_RIGHT:
                applyStageConfigAdjustment(1);
                return;
            case SDLK_DOWN:
                applyStageConfigAdjustment(2);
                return;
            case SDLK_UP:
                applyStageConfigAdjustment(3);
                return;
            case SDLK_RETURN:
            case SDLK_KP_ENTER:
            case SDLK_SPACE:
                commitStageConfig();
                return;
            default:
                return;
            }
        }

        const bool mouseClick =
            event.type == PlatformEventType::mouse_button_up &&
            event.code == SDL_BUTTON_LEFT;
        const bool touchClick =
            event.type == PlatformEventType::touch_up;
        if (!mouseClick && !touchClick) return;

        int width = 0;
        int height = 0;
        if (renderer_ == nullptr ||
            !SDL_GetRenderOutputSize(renderer_, &width, &height)) {
            return;
        }
        const float x = touchClick
            ? event.x * static_cast<float>(width) : event.x;
        const float y = touchClick
            ? event.y * static_cast<float>(height) : event.y;
        const auto controls = stageConfigControlRects(width, height);
        for (std::size_t index = 0; index < controls.size(); ++index) {
            const SDL_FRect& rect = controls[index];
            if (x >= rect.x && x < rect.x + rect.w &&
                y >= rect.y && y < rect.y + rect.h) {
                applyStageConfigAdjustment(static_cast<std::int32_t>(index));
                return;
            }
        }
        const SDL_FRect panel = stageConfigPanelRect(width, height);
        const SDL_FRect continueRect{
            panel.x + 18.0F, panel.y + 172.0F,
            panel.w - 36.0F, 34.0F
        };
        if (x >= continueRect.x && x < continueRect.x + continueRect.w &&
            y >= continueRect.y && y < continueRect.y + continueRect.h) {
            commitStageConfig();
        }
    }

    void drawStageConfigPanel(int width, int height) {
        if (renderer_ == nullptr) return;
        const SDL_FRect panel = stageConfigPanelRect(width, height);
        const auto controls = stageConfigControlRects(width, height);
        (void)SDL_SetRenderDrawColor(renderer_, 9, 15, 25, 248);
        (void)SDL_RenderFillRect(renderer_, &panel);
        (void)SDL_SetRenderDrawColor(renderer_, 184, 197, 215, 255);
        (void)SDL_RenderRect(renderer_, &panel);
        (void)SDL_SetRenderDrawColor(renderer_, 238, 242, 247, 255);
        drawText(panel.x + 22.0F, panel.y + 22.0F,
            "Free Map - Stage settings");
        drawText(panel.x + 34.0F, panel.y + 66.0F,
            "Difficulty index (native 0-4): " +
                std::to_string(stageConfigSelection_.difficultyIndex));
        drawText(panel.x + 34.0F, panel.y + 104.0F,
            "Starting items per entered state (0-5): " +
                std::to_string(stageConfigSelection_.initialItemCount));
        drawText(panel.x + 22.0F, panel.y + 154.0F,
            "Left/Right: difficulty; Up/Down: item count; Enter continues.");
        drawText(panel.x + 22.0F, panel.y + 180.0F,
            "Mouse / touch: +/- and this line to continue.");
        for (std::size_t index = 0; index < controls.size(); ++index) {
            const SDL_FRect& rect = controls[index];
            (void)SDL_SetRenderDrawColor(renderer_, 36, 58, 76, 255);
            (void)SDL_RenderFillRect(renderer_, &rect);
            (void)SDL_SetRenderDrawColor(renderer_, 112, 218, 241, 255);
            (void)SDL_RenderRect(renderer_, &rect);
            (void)SDL_SetRenderDrawColor(renderer_, 238, 242, 247, 255);
            drawText(rect.x + 13.0F, rect.y + 6.0F,
                (index % 2u) == 0u ? "-" : "+");
        }
    }

    [[nodiscard]] bool applyParticipantGeneralSelections() {
        if (runtime_ == nullptr) return false;
        const bool regulated = hasFreeMapGeneralRegulationOverride();
        for (std::size_t stateIndex = 0;
             stateIndex < game::kStateCount; ++stateIndex) {
            const std::uint32_t stateBit =
                std::uint32_t{1} << static_cast<unsigned int>(stateIndex);
            if ((participantSetupMask_ & stateBit) == 0u) continue;

            const std::optional<std::int32_t> generalId = regulated
                ? runtime_->state().stateGeneralIdsA14[stateIndex]
                : std::optional<std::int32_t>{
                      participantSetupGeneralIds_[stateIndex]};
            if (!generalId.has_value() || *generalId < 0 || *generalId >=
                    static_cast<std::int32_t>(
                        game::native_free_map_item_detail::kGeneralIdCount)) {
                return false;
            }
            runtime_->state().stateGeneralIdsA14[stateIndex] = *generalId;
            if (!runtime_->mapRuntime().stateDataRuntime().setGeneralIndex(
                    static_cast<std::int32_t>(stateIndex), *generalId)) {
                return false;
            }
        }
        return true;
    }

    void handleParticipantSetupEvent(const PlatformEvent& event) {
        if (event.type != PlatformEventType::key_down) return;

        if (event.code == SDLK_TAB) {
            participantSetupGeneralState_ =
                (participantSetupGeneralState_ + 1) %
                static_cast<std::int32_t>(game::kStateCount);
            statusText_ =
                "Editing General for State " +
                std::to_string(participantSetupGeneralState_ + 1) + ".";
            return;
        }
        if (event.code == SDLK_UP || event.code == SDLK_DOWN) {
            cycleParticipantGeneralSelection(
                event.code == SDLK_UP ? 1 : -1);
            return;
        }

        std::int32_t stateIndex = -1;
        switch (event.code) {
        case SDLK_2: stateIndex = 1; break;
        case SDLK_3: stateIndex = 2; break;
        case SDLK_4: stateIndex = 3; break;
        default: break;
        }
        if (stateIndex >= 1 && stateIndex < 4) {
            participantSetupMask_ ^=
                (std::uint32_t{1} << static_cast<unsigned int>(stateIndex));
            char maskText[96]{};
            std::snprintf(maskText, sizeof(maskText),
                "Participant mask 0x%02X. Toggle states 2-4; Tab/Up/Down selects Generals.",
                static_cast<unsigned int>(participantSetupMask_));
            statusText_ = maskText;
            return;
        }
        if (event.code == SDLK_RETURN || event.code == SDLK_KP_ENTER ||
            event.code == SDLK_SPACE) {
            if ((participantSetupMask_ & 0x01u) == 0u ||
                (participantSetupMask_ & ~std::uint32_t{0x0F}) != 0u) {
                statusText_ = "The active player state (State 1) must remain selected.";
                return;
            }
            if (!applyParticipantGeneralSelections()) {
                statusText_ =
                    hasFreeMapGeneralRegulationOverride()
                        ? "Map regulation has no valid General for every selected state."
                        : "Choose a General for every selected state with Tab and Up/Down.";
                return;
            }

            enteredStateMaskA7EC_ = participantSetupMask_;
            runtime_->state().enteredStateMaskA7EC = participantSetupMask_;
            if (!freeMapInventoryInitialized_) {
                const auto inventory =
                    runtime_->runNativeFreeMapSetFreeItemPass();
                if (!inventory) {
                    enteredStateMaskA7EC_.reset();
                    runtime_->state().enteredStateMaskA7EC.reset();
                    statusText_ =
                        "Native Free Map SetFreeItem failed (status " +
                        std::to_string(static_cast<int>(inventory.status)) + ").";
                    return;
                }
                freeMapInventoryInitialized_ = true;
                lastGeneratedItemCount_ = inventory.totalItemsGenerated;
            }
            if (!scheduleFreeMapStartScript()) {
                participantSetupVisible_ = true;
                enteredStateMaskA7EC_.reset();
                runtime_->state().enteredStateMaskA7EC.reset();
                statusText_ = lastRuntimeAttachError_;
                return;
            }
            participantSetupVisible_ = false;
            char maskText[128]{};
            std::snprintf(maskText, sizeof(maskText),
                "Free Map started with participant mask 0x%02X; %d item(s) generated.",
                static_cast<unsigned int>(participantSetupMask_),
                static_cast<int>(lastGeneratedItemCount_));
            statusText_ = maskText;
        }
    }

    void drawParticipantSetup(int width, int height) {
        if (renderer_ == nullptr) return;
        const float panelWidth = std::min(560.0F, static_cast<float>(width) - 32.0F);
        const float panelHeight = 318.0F;
        const SDL_FRect panel{
            (static_cast<float>(width) - panelWidth) * 0.5F,
            (static_cast<float>(height) - panelHeight) * 0.5F,
            panelWidth, panelHeight
        };
        (void)SDL_SetRenderDrawColor(renderer_, 9, 15, 25, 245);
        (void)SDL_RenderFillRect(renderer_, &panel);
        (void)SDL_SetRenderDrawColor(renderer_, 184, 197, 215, 255);
        (void)SDL_RenderRect(renderer_, &panel);
        (void)SDL_SetRenderDrawColor(renderer_, 238, 242, 247, 255);
        drawText(panel.x + 22.0F, panel.y + 22.0F,
            "Free Map - participants and Generals");
        for (std::int32_t state = 0; state < 4; ++state) {
            const bool enabled =
                (participantSetupMask_ &
                 (std::uint32_t{1} << static_cast<unsigned int>(state))) != 0u;
            const bool editing =
                state == participantSetupGeneralState_;
            const std::int32_t generalId =
                participantSetupGeneralIds_[static_cast<std::size_t>(state)];
            const std::string generalLabel =
                hasFreeMapGeneralRegulationOverride()
                    ? (runtime_ != nullptr &&
                       runtime_->state().stateGeneralIdsA14[
                           static_cast<std::size_t>(state)].has_value()
                        ? std::to_string(*runtime_->state().stateGeneralIdsA14[
                              static_cast<std::size_t>(state)])
                        : "map-defined")
                    : (generalId >= 0
                        ? std::to_string(generalId)
                        : "choose");
            const std::string label =
                std::string(editing ? "> " : "  ") +
                (enabled ? "[X] " : "[ ] ") +
                "State " + std::to_string(state + 1) +
                (state == 0 ? " (active)" :
                    " (press " + std::to_string(state + 1) + ")") +
                "  General ID: " + generalLabel;
            drawText(panel.x + 34.0F,
                panel.y + 58.0F + static_cast<float>(state) * 31.0F,
                label);
        }
        drawText(panel.x + 22.0F, panel.y + panel.h - 62.0F,
            "Keys 2-4 toggle opponents. Tab selects a state to edit.");
        drawText(panel.x + 22.0F, panel.y + panel.h - 43.0F,
            "Up/Down selects its General ID; Enter / Space starts.");
        drawText(panel.x + 22.0F, panel.y + panel.h - 24.0F,
            hasFreeMapGeneralRegulationOverride()
                ? "General IDs are fixed by MapData SetRegulation."
                : "Each selected state needs a General before starting.");
    }

    enum class EventTextPointerKind {
        none,
        mouse,
        touch
    };

    enum class EventTextPointerTarget {
        none,
        skip_button,
        log_button,
        message_body,
        seek_bar
    };

    struct ScreenPoint {
        float x{0.0F};
        float y{0.0F};
    };

    [[nodiscard]] bool createEventTextButtonTextures() {
        const auto create = [this](
            const std::uint8_t* pixels) -> SDL_Texture* {
            SDL_Texture* texture = SDL_CreateTexture(
                renderer_, SDL_PIXELFORMAT_RGBA32,
                SDL_TEXTUREACCESS_STATIC,
                assets::kEventTextButtonWidth,
                assets::kEventTextButtonHeight);
            if (texture == nullptr) return nullptr;
            if (!SDL_UpdateTexture(
                    texture, nullptr, pixels,
                    assets::kEventTextButtonWidth * 4) ||
                !SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND)) {
                SDL_DestroyTexture(texture);
                return nullptr;
            }
            return texture;
        };

        skipButtonTexture_ = create(assets::kEventTextSkipButtonRgba.data());
        if (skipButtonTexture_ == nullptr) return false;
        logButtonTexture_ = create(assets::kEventTextLogButtonRgba.data());
        if (logButtonTexture_ == nullptr) {
            SDL_DestroyTexture(skipButtonTexture_);
            skipButtonTexture_ = nullptr;
            return false;
        }
        return true;
    }

    [[nodiscard]] bool createEventTextWindowTexture() {
        SDL_Texture* texture = SDL_CreateTexture(
            renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
            assets::kEventTextWindowWidth, assets::kEventTextWindowHeight);
        if (texture == nullptr) return false;
        if (!SDL_UpdateTexture(
                texture, nullptr, assets::kEventTextWindowRgba.data(),
                assets::kEventTextWindowWidth * 4) ||
            !SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE)) {
            SDL_DestroyTexture(texture);
            return false;
        }
        eventTextWindowTexture_ = texture;
        return true;
    }

    [[nodiscard]] bool createEventTextFaceTextures() {
        for (std::size_t index = 0;
             index < assets::kEventTextFaces.size(); ++index) {
            const assets::EventTextFaceImageView& face =
                assets::kEventTextFaces[index];
            if (face.width <= 0 || face.height <= 0 ||
                face.pixels == nullptr ||
                face.byteCount != static_cast<std::size_t>(face.width) *
                    static_cast<std::size_t>(face.height) * 4u) {
                return false;
            }
            SDL_Texture* texture = SDL_CreateTexture(
                renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
                face.width, face.height);
            if (texture == nullptr) return false;
            if (!SDL_UpdateTexture(
                    texture, nullptr, face.pixels, face.width * 4) ||
                !SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND)) {
                SDL_DestroyTexture(texture);
                return false;
            }
            eventTextFaceTextures_[index] = texture;
        }
        return true;
    }

    [[nodiscard]] static std::optional<std::size_t> yasAtlasImageIndex(
        std::string_view textureName) noexcept {
        for (std::size_t index = 0;
             index < assets::kYasAtlasImages.size(); ++index) {
            const assets::YasAtlasImageView& image =
                assets::kYasAtlasImages[index];
            if (image.name != nullptr && textureName == image.name &&
                image.width > 0 && image.height > 0 &&
                image.rgba != nullptr &&
                image.byteCount == static_cast<std::size_t>(image.width) *
                    static_cast<std::size_t>(image.height) * 4u) {
                return index;
            }
        }
        return std::nullopt;
    }

    [[nodiscard]] static bool hasEmbeddedYasAtlas(
        std::string_view textureName) noexcept {
        return yasAtlasImageIndex(textureName).has_value();
    }

    [[nodiscard]] bool createYasAtlasTextures() {
        if (renderer_ == nullptr) return false;
        bool success = true;
        for (std::size_t index = 0;
             index < assets::kYasAtlasImages.size(); ++index) {
            const assets::YasAtlasImageView& image =
                assets::kYasAtlasImages[index];
            if (image.rgba == nullptr) continue;
            if (image.width <= 0 || image.height <= 0 ||
                image.byteCount != static_cast<std::size_t>(image.width) *
                    static_cast<std::size_t>(image.height) * 4u) {
                success = false;
                continue;
            }
            SDL_Texture* texture = SDL_CreateTexture(
                renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
                image.width, image.height);
            if (texture == nullptr) {
                success = false;
                continue;
            }
            if (!SDL_UpdateTexture(
                    texture, nullptr, image.rgba, image.width * 4) ||
                !SDL_SetTextureBlendMode(
                    texture, SDL_BLENDMODE_BLEND_PREMULTIPLIED) ||
                (std::string_view(image.name) == "base_flash.png" &&
                 !SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST))) {
                SDL_DestroyTexture(texture);
                success = false;
                continue;
            }
            yasAtlasTextures_[index] = texture;
        }
        return success;
    }

    [[nodiscard]] static std::int32_t signedCommandByte(
        std::uint8_t value) noexcept {
        return value < 0x80u
            ? static_cast<std::int32_t>(value)
            : static_cast<std::int32_t>(value) - 0x100;
    }

    [[nodiscard]] bool nativeEventTextRightLayout() const noexcept {
        if (runtime_ == nullptr) return false;
        return events::resolveNativeEventTextFrameMode(
            runtime_->eventTextRuntime().cachedWords()[0]) ==
            events::NativeEventTextFrameMode::right;
    }

    [[nodiscard]] static SDL_FRect eventTextPanelRect(
        int width, int height, bool rightLayout = false) noexcept {
        const auto bounds = rightLayout
            ? events::nativeEventTextRightFrameBounds(width, height)
            : events::nativeEventTextLeftFrameBounds(width, height);
        return {bounds.x, bounds.y, bounds.width, bounds.height};
    }

    [[nodiscard]] static SDL_FRect eventTextMessageBodyRect(
        int width, int height, bool rightLayout = false) noexcept {
        const auto body = rightLayout
            ? events::nativeEventTextRightFrameBody(width, height)
            : events::nativeEventTextLeftFrameBody(width, height);
        return {body.x, body.y, body.width, body.height};
    }

    [[nodiscard]] static SDL_FRect eventTextSkipButtonRect(
        int width, int height) noexcept {
        // Native Control::Button rect: (347,3,128,48) in a 480x320 stage.
        const float scaleX = static_cast<float>(width) / 480.0F;
        const float scaleY = static_cast<float>(height) / 320.0F;
        return {
            347.0F * scaleX, 3.0F * scaleY,
            128.0F * scaleX, 48.0F * scaleY
        };
    }

    [[nodiscard]] static SDL_FRect eventTextLogButtonRect(
        int width, int height) noexcept {
        // Native Control::Button rect: (5,3,128,48) in a 480x320 stage.
        const float scaleX = static_cast<float>(width) / 480.0F;
        const float scaleY = static_cast<float>(height) / 320.0F;
        return {
            5.0F * scaleX, 3.0F * scaleY,
            128.0F * scaleX, 48.0F * scaleY
        };
    }

    [[nodiscard]] static SDL_FRect eventTextSeekBarTrackRect(
        int width, int height) noexcept {
        // Native Control::Slider rect: (121,282,238,16) in 480x320.
        const float scaleX = static_cast<float>(width) / 480.0F;
        const float scaleY = static_cast<float>(height) / 320.0F;
        return {
            121.0F * scaleX, 282.0F * scaleY,
            238.0F * scaleX, 16.0F * scaleY
        };
    }

    [[nodiscard]] static SDL_FRect eventTextSeekBarHitRect(
        int width, int height) noexcept {
        // Slider::getTouchRect() is (117,282,224,26), not the visual rect.
        const float scaleX = static_cast<float>(width) / 480.0F;
        const float scaleY = static_cast<float>(height) / 320.0F;
        return {
            117.0F * scaleX, 282.0F * scaleY,
            224.0F * scaleX, 26.0F * scaleY
        };
    }

    [[nodiscard]] static bool pointInside(
        const SDL_FRect& rectangle, float x, float y) noexcept {
        return x >= rectangle.x && y >= rectangle.y &&
            x < rectangle.x + rectangle.w &&
            y < rectangle.y + rectangle.h;
    }

    [[nodiscard]] bool eventTextPointerPosition(
        const PlatformEvent& event, float& x, float& y) const noexcept {
        if (renderer_ == nullptr) return false;
        int outputWidth = 0;
        int outputHeight = 0;
        if (!SDL_GetRenderOutputSize(renderer_, &outputWidth, &outputHeight) ||
            outputWidth <= 0 || outputHeight <= 0) {
            return false;
        }

        if (event.type == PlatformEventType::touch_down ||
            event.type == PlatformEventType::touch_motion ||
            event.type == PlatformEventType::touch_up) {
            x = event.x * static_cast<float>(outputWidth);
            y = event.y * static_cast<float>(outputHeight);
            return true;
        }

        if (window_ == nullptr) return false;
        int windowWidth = 0;
        int windowHeight = 0;
        SDL_GetWindowSize(window_, &windowWidth, &windowHeight);
        if (windowWidth <= 0 || windowHeight <= 0) return false;
        x = event.x * static_cast<float>(outputWidth) /
            static_cast<float>(windowWidth);
        y = event.y * static_cast<float>(outputHeight) /
            static_cast<float>(windowHeight);
        return true;
    }

    [[nodiscard]] bool eventTextPointerMatches(
        const PlatformEvent& event, EventTextPointerKind kind) const noexcept {
        if (kind != eventTextPointerKind_ ||
            event.deviceId != eventTextPointerDeviceId_) {
            return false;
        }
        return kind != EventTextPointerKind::touch ||
            event.contactId == eventTextPointerContactId_;
    }

    [[nodiscard]] SDL_FRect eventTextPointerTargetRect(
        int width, int height) const noexcept {
        const SDL_FRect panel =
            eventTextPanelRect(width, height, nativeEventTextRightLayout());
        switch (eventTextPointerTarget_) {
        case EventTextPointerTarget::skip_button:
            return eventTextSkipButtonRect(width, height);
        case EventTextPointerTarget::log_button:
            return eventTextLogButtonRect(width, height);
        case EventTextPointerTarget::seek_bar:
            return eventTextSeekBarHitRect(width, height);
        case EventTextPointerTarget::message_body:
            return panel;
        case EventTextPointerTarget::none:
            break;
        }
        return {};
    }

    void selectEventTextRecordAt(float x, int width, int height) {
        if (runtime_ == nullptr ||
            eventTextSeekBar_.offset() !=
                events::NativeEventTextSeekBar::kShownOffset) {
            return;
        }
        // Native EventText::touchSeekBar resets +0x2C before it checks
        // the vector size, so even a one-record touch postpones auto-hide.
        eventTextSeekBar_.noteInteraction();
        const std::size_t recordCount =
            runtime_->eventTextRuntime().recordCount();
        if (recordCount <= 1u) return;

        const SDL_FRect hit = eventTextSeekBarHitRect(width, height);
        const auto selected = eventTextSeekBar_.selectAt(
            x, hit.x, hit.w, recordCount);
        if (!selected.has_value()) return;
        if (runtime_->eventTextRuntime().touchSeekBar(*selected)) {
            synchronizeEventTextPageQueue();
            statusText_ = "Dialogue seek position " +
                std::to_string(*selected + 1u) + "/" +
                std::to_string(runtime_->eventTextRuntime().recordCount()) + ".";
        }
    }

    [[nodiscard]] bool beginEventTextPointer(
        const PlatformEvent& event, EventTextPointerKind kind) {
        if (runtime_ == nullptr || !messageVisible_ ||
            eventTextPointerTarget_ != EventTextPointerTarget::none) {
            return false;
        }
        float x = 0.0F;
        float y = 0.0F;
        if (!eventTextPointerPosition(event, x, y)) return false;
        int width = 0;
        int height = 0;
        if (!SDL_GetRenderOutputSize(renderer_, &width, &height)) return false;
        const SDL_FRect panel =
            eventTextPanelRect(width, height, nativeEventTextRightLayout());

        EventTextPointerTarget target = EventTextPointerTarget::none;
        // Native touchBegin checks the independent +0x1B4 Skip Button first.
        if (runtime_->eventTextRuntime().skipable() &&
            skipButtonTexture_ != nullptr &&
            pointInside(eventTextSkipButtonRect(width, height), x, y)) {
            target = EventTextPointerTarget::skip_button;
        } else if (eventTextSeekBar_.visible()) {
            // Native Slider input is gated by EventText +0x1C and +0x20==42;
            // it is not gated by Script::isSkipable (+0x1B4).
            if (eventTextSeekBar_.offset() !=
                    events::NativeEventTextSeekBar::kShownOffset ||
                !pointInside(eventTextSeekBarHitRect(width, height), x, y)) {
                return false;
            }
            target = EventTextPointerTarget::seek_bar;
        } else if (logButtonTexture_ != nullptr &&
                   pointInside(eventTextLogButtonRect(width, height), x, y)) {
            target = EventTextPointerTarget::log_button;
        } else if (pointInside(panel, x, y)) {
            target = EventTextPointerTarget::message_body;
        } else {
            return false;
        }

        if (target == EventTextPointerTarget::none ||
            !eventTextPointerGesture_.begin(true)) {
            return false;
        }
        eventTextPointerKind_ = kind;
        eventTextPointerDeviceId_ = event.deviceId;
        eventTextPointerContactId_ = event.contactId;
        eventTextPointerTarget_ = target;
        if (target == EventTextPointerTarget::seek_bar) {
            // Native touchBegin immediately calls touchSeekBar at the down
            // position; subsequent in-range moves update the same slider.
            selectEventTextRecordAt(x, width, height);
        }
        return true;
    }

    void moveEventTextPointer(const PlatformEvent& event) {
        if (eventTextPointerTarget_ == EventTextPointerTarget::none) return;
        const EventTextPointerKind kind =
            event.type == PlatformEventType::touch_motion
                ? EventTextPointerKind::touch : EventTextPointerKind::mouse;
        if (!eventTextPointerMatches(event, kind)) return;

        float x = 0.0F;
        float y = 0.0F;
        int width = 0;
        int height = 0;
        const bool positionReady = eventTextPointerPosition(event, x, y) &&
            SDL_GetRenderOutputSize(renderer_, &width, &height);
        const bool inside = positionReady && pointInside(
            eventTextPointerTargetRect(width, height), x, y);

        // Native Slider::touchMove seeks only while the pointer is in range.
        // Leaving the range clears +0x1A8; moving back in may seek again, but
        // does not restore +0x1A8, so the release will not immediately hide it.
        eventTextPointerGesture_.move(inside);
        if (eventTextPointerTarget_ == EventTextPointerTarget::seek_bar &&
            inside) {
            selectEventTextRecordAt(x, width, height);
        }
    }

    void endEventTextPointer(const PlatformEvent& event) {
        if (eventTextPointerTarget_ == EventTextPointerTarget::none) return;
        const EventTextPointerKind kind =
            event.type == PlatformEventType::touch_up
                ? EventTextPointerKind::touch : EventTextPointerKind::mouse;
        if (!eventTextPointerMatches(event, kind)) return;

        float x = 0.0F;
        float y = 0.0F;
        int width = 0;
        int height = 0;
        const bool positionReady = eventTextPointerPosition(event, x, y) &&
            SDL_GetRenderOutputSize(renderer_, &width, &height);
        const bool inside = positionReady && pointInside(
            eventTextPointerTargetRect(width, height), x, y);
        const bool activated = eventTextPointerGesture_.end(inside);
        const EventTextPointerTarget target = eventTextPointerTarget_;
        eventTextPointerKind_ = EventTextPointerKind::none;
        eventTextPointerTarget_ = EventTextPointerTarget::none;
        eventTextPointerDeviceId_ = 0;
        eventTextPointerContactId_ = 0;

        if (target == EventTextPointerTarget::seek_bar) {
            // EventText::touchEnd hides the seek bar when its Slider down flag
            // (+0x1A8) survived touchMove range checks and the separate native
            // +0x1C0 automatic-transition gate is clear. Script Skipable is
            // +0x1B4 and does not gate Slider release.
            if (activated) {
                eventTextSeekBar_.hide();
                statusText_ = "Dialogue seek bar closing.";
            }
            return;
        }
        if (!activated) return;
        switch (target) {
        case EventTextPointerTarget::skip_button:
            if (runtime_ != nullptr) {
                runtime_->finishEventTextSkipButtonPress();
            }
            performNativeEventTextSkip();
            break;
        case EventTextPointerTarget::log_button:
            eventTextSeekBar_.open();
            statusText_ = "Dialogue seek bar opening.";
            break;
        case EventTextPointerTarget::message_body:
            messageAdvanceRequested_ = true;
            eventTextTouchEndPending_ = true;
            break;
        case EventTextPointerTarget::seek_bar:
        case EventTextPointerTarget::none:
            break;
        }
    }

    void synchronizeAfterNativeGameSkip(bool eventTextStepped) {
        if (!eventTextStepped || runtime_ == nullptr) return;
        eventTextSeekBar_.reset();
        messagePageTransition_.reset();
        messageAdvanceRequested_ = false;
        const auto cursor = runtime_->eventTextRuntime().currentRecordCursor();
        if (!cursor.has_value() ||
            *cursor >= runtime_->eventTextRuntime().recordCount()) {
            messageVisible_ = false;
        } else {
            messageVisible_ = true;
            synchronizeEventTextPageQueue();
        }
    }

    void performNativeEventTextSkip() {
        if (runtime_ == nullptr) return;
        const bool eventTextStepped =
            runtime_->state().dialogModeA87C.has_value() &&
            *runtime_->state().dialogModeA87C == 7;
        eventTextTouchEndPending_ = false;
        const auto result = runtime_->runNativeGameSkip(*this);
        if (eventTextStepped) {
            // Game::skip calls EventText::skip(), which sets +0x16 regardless
            // of whether another EventData row remains.
            eventTextFrameVisibility_.skip();
        }
        synchronizeAfterNativeGameSkip(eventTextStepped);

        if (!result.has_value()) {
            statusText_ = eventTextStepped
                ? "EventText advanced; native Script snapshot is unavailable."
                : "Native Script skip is unavailable.";
            return;
        }
        if (result->status == script::ScriptSkipStatus::map_view_position_unavailable) {
            statusText_ = eventTextStepped
                ? "EventText advanced; Script skip requires restored native MapView coordinates."
                : "Script skip requires restored native MapView coordinates.";
            return;
        }
        if (result->status == script::ScriptSkipStatus::no_skip_target) {
            statusText_ = eventTextStepped
                ? "EventText advanced; no native Script skip destination is configured."
                : "No native Script skip destination is configured.";
            return;
        }

        if (mapViewProjectionApplied_) {
            statusText_ = "Native Script skip jumped to command " +
                std::to_string(result->targetCommandIndex.value_or(-1)) +
                " and restored the SDL map projection.";
        } else {
            statusText_ = "Native Script skip jumped to command " +
                std::to_string(result->targetCommandIndex.value_or(-1)) +
                "; saved native MapView coordinates were retained but could not be projected.";
        }
    }

    void cancelEventTextPointer() noexcept {
        eventTextPointerGesture_.cancel();
        eventTextPointerKind_ = EventTextPointerKind::none;
        eventTextPointerTarget_ = EventTextPointerTarget::none;
        eventTextPointerDeviceId_ = 0;
        eventTextPointerContactId_ = 0;
    }

    [[nodiscard]] std::optional<std::int32_t> findBaseAtMatrix(
        std::int32_t column,
        std::int32_t row) const noexcept {
        const auto* map = mapRuntime();
        if (map == nullptr) return std::nullopt;
        for (std::int32_t baseIndex = 0;
             baseIndex < static_cast<std::int32_t>(game::kBaseCount);
             ++baseIndex) {
            const auto position = map->baseNativePosition(baseIndex);
            if (position.has_value() &&
                position->matrixColumn7C == column &&
                position->matrixRow80 == row) {
                return baseIndex;
            }
        }
        return std::nullopt;
    }

    [[nodiscard]] const game::MapRouteRuntime* mapRuntime() const noexcept {
        return runtime_ == nullptr ? nullptr : &runtime_->mapRuntime();
    }

    static constexpr float kNativeViewWidth = 480.0F;
    static constexpr float kNativeViewHeight = 320.0F;

    enum class MapPointerKind {
        none,
        mouse,
        touch
    };

    enum class MapPointerContext {
        none,
        gameplay,
        process15
    };

    struct NativeMapPointerPoint {
        float x{0.0F};
        float y{0.0F};
    };

    struct NativeMapPointerEnd {
        NativeMapPointerPoint nativePoint{};
        bool moved{false};
    };

    struct NativeMapPointerGesture {
        MapPointerKind kind{MapPointerKind::none};
        MapPointerContext context{MapPointerContext::none};
        std::uint64_t deviceId{0u};
        std::uint64_t contactId{0u};
        NativeMapPointerPoint last{};
        bool moved{false};

        [[nodiscard]] bool active() const noexcept {
            return kind != MapPointerKind::none;
        }
    };

    [[nodiscard]] static bool isMapPointerDown(
        const PlatformEvent& event) noexcept {
        return (event.type == PlatformEventType::mouse_button_down &&
                event.code == SDL_BUTTON_LEFT) ||
            event.type == PlatformEventType::touch_down;
    }

    [[nodiscard]] static bool isMapPointerMove(
        const PlatformEvent& event) noexcept {
        return event.type == PlatformEventType::mouse_motion ||
            event.type == PlatformEventType::touch_motion;
    }

    [[nodiscard]] static bool isMapPointerUp(
        const PlatformEvent& event) noexcept {
        return (event.type == PlatformEventType::mouse_button_up &&
                event.code == SDL_BUTTON_LEFT) ||
            event.type == PlatformEventType::touch_up;
    }

    [[nodiscard]] std::optional<NativeMapPointerPoint>
    eventToNativeMapPoint(const PlatformEvent& event) const noexcept {
        if (!std::isfinite(event.x) || !std::isfinite(event.y)) {
            return std::nullopt;
        }
        if (event.type == PlatformEventType::touch_down ||
            event.type == PlatformEventType::touch_motion ||
            event.type == PlatformEventType::touch_up) {
            const NativeMapPointerPoint point{
                event.x * kNativeViewWidth,
                event.y * kNativeViewHeight
            };
            if (point.x < 0.0F || point.x > kNativeViewWidth ||
                point.y < 0.0F || point.y > kNativeViewHeight) {
                return std::nullopt;
            }
            return point;
        }
        if (window_ == nullptr) return std::nullopt;
        int windowWidth = 0;
        int windowHeight = 0;
        SDL_GetWindowSize(window_, &windowWidth, &windowHeight);
        if (windowWidth <= 0 || windowHeight <= 0) return std::nullopt;
        return NativeMapPointerPoint{
            event.x * kNativeViewWidth / static_cast<float>(windowWidth),
            event.y * kNativeViewHeight / static_cast<float>(windowHeight)
        };
    }

    [[nodiscard]] std::optional<ScreenPoint>
    nativePointToOutputPoint(NativeMapPointerPoint point) const noexcept {
        int outputWidth = 0;
        int outputHeight = 0;
        if (renderer_ == nullptr ||
            !SDL_GetRenderOutputSize(renderer_, &outputWidth, &outputHeight) ||
            outputWidth <= 0 || outputHeight <= 0 ||
            !std::isfinite(point.x) || !std::isfinite(point.y)) {
            return std::nullopt;
        }
        return ScreenPoint{
            point.x * static_cast<float>(outputWidth) / kNativeViewWidth,
            point.y * static_cast<float>(outputHeight) / kNativeViewHeight
        };
    }

    [[nodiscard]] bool mapPointerEventMatches(
        const PlatformEvent& event) const noexcept {
        if (!mapPointerGesture_.active()) return false;
        if (mapPointerGesture_.kind == MapPointerKind::mouse) {
            if (event.deviceId != mapPointerGesture_.deviceId) return false;
            return event.type == PlatformEventType::mouse_motion ||
                (event.type == PlatformEventType::mouse_button_up &&
                 event.code == SDL_BUTTON_LEFT);
        }
        return mapPointerGesture_.kind == MapPointerKind::touch &&
            event.deviceId == mapPointerGesture_.deviceId &&
            event.contactId == mapPointerGesture_.contactId &&
            (event.type == PlatformEventType::touch_motion ||
             event.type == PlatformEventType::touch_up);
    }

    [[nodiscard]] bool beginMapPointerGesture(
        const PlatformEvent& event,
        MapPointerContext context) noexcept {
        if (mapPointerGesture_.active() || context == MapPointerContext::none) {
            return false;
        }
        const auto point = eventToNativeMapPoint(event);
        if (!point.has_value()) return false;

        NativeMapPointerGesture gesture{};
        gesture.kind = event.type == PlatformEventType::touch_down
            ? MapPointerKind::touch : MapPointerKind::mouse;
        gesture.context = context;
        gesture.deviceId = event.deviceId;
        gesture.contactId = event.contactId;
        gesture.last = *point;
        mapPointerGesture_ = gesture;
        return true;
    }

    [[nodiscard]] bool moveMapPointerGesture(
        const PlatformEvent& event) noexcept {
        if (!mapPointerEventMatches(event)) return false;
        const auto point = eventToNativeMapPoint(event);
        if (!point.has_value()) return false;
        const float deltaX = point->x - mapPointerGesture_.last.x;
        const float deltaY = point->y - mapPointerGesture_.last.y;
        mapPointerGesture_.last = *point;
        if (deltaX == 0.0F && deltaY == 0.0F) {
            return false;
        }

        // Even when limitScroll clamps the camera at an edge, this is still
        // a drag gesture and must suppress the pending single-tap dispatch.
        mapPointerGesture_.moved = true;
        (void)applyNativeMapPan(deltaX, deltaY);
        return true;
    }

    [[nodiscard]] std::optional<NativeMapPointerEnd>
    finishMapPointerGesture(const PlatformEvent& event) noexcept {
        if (!mapPointerEventMatches(event)) return std::nullopt;
        const auto point = eventToNativeMapPoint(event);
        if (!point.has_value()) {
            mapPointerGesture_ = {};
            return std::nullopt;
        }
        const float deltaX = point->x - mapPointerGesture_.last.x;
        const float deltaY = point->y - mapPointerGesture_.last.y;
        if (std::fabs(deltaX) >= 0.01F || std::fabs(deltaY) >= 0.01F) {
            mapPointerGesture_.moved = true;
            (void)applyNativeMapPan(deltaX, deltaY);
        }

        const NativeMapPointerEnd result{
            *point, mapPointerGesture_.moved
        };
        mapPointerGesture_ = {};
        return result;
    }

    [[nodiscard]] std::optional<game::NativeMapViewPosition>
    currentNativeMapScroll(
        std::int32_t mapIndex,
        float scale) const noexcept {
        if (runtime_ != nullptr &&
            runtime_->state().mapViewPositionA648.has_value() &&
            runtime_->state().mapViewPositionA64C.has_value()) {
            return game::NativeMapViewPosition{
                *runtime_->state().mapViewPositionA648,
                *runtime_->state().mapViewPositionA64C
            };
        }

        int outputWidth = 0;
        int outputHeight = 0;
        if (renderer_ == nullptr ||
            !SDL_GetRenderOutputSize(renderer_, &outputWidth, &outputHeight) ||
            outputWidth <= 0 || outputHeight <= 0) {
            return std::nullopt;
        }
        const MapProjectionGeometry geometry =
            mapProjectionGeometry(outputWidth, outputHeight);
        const auto worldCenter = mapWorldPointAtScreen(
            geometry.screenCenterX, geometry.screenCenterY);
        if (!worldCenter.has_value()) return std::nullopt;
        return game::nativeWorldToMapViewPosition(
            mapIndex, scale, worldCenter->x, worldCenter->y);
    }

    [[nodiscard]] bool applyNativeMapPan(
        float deltaNativeX,
        float deltaNativeY) noexcept {
        if (runtime_ == nullptr ||
            !runtime_->state().mapIndexA7E0.has_value() ||
            !runtime_->state().cameraScaleA644.has_value()) {
            return false;
        }

        const std::int32_t mapIndex = *runtime_->state().mapIndexA7E0;
        const float scale = *runtime_->state().cameraScaleA644;
        const auto current = currentNativeMapScroll(mapIndex, scale);
        if (!current.has_value()) return false;

        const auto result = game::nativeApplyMapScrollDelta(
            mapIndex, scale, *current, deltaNativeX, deltaNativeY);
        if (!result.has_value()) return false;

        if (!result->changed) return false;
        const auto worldCenter = game::nativeMapViewToWorldPosition(
            mapIndex, scale, result->scroll.x, result->scroll.y);
        if (!worldCenter.has_value()) return false;

        const auto viewerWorldCenter = mapWorldCenter();
        const float nextCameraOffsetX = viewerWorldCenter.x - worldCenter->x;
        const float nextCameraOffsetY = viewerWorldCenter.y - worldCenter->y;
        if (!std::isfinite(nextCameraOffsetX) ||
            !std::isfinite(nextCameraOffsetY)) {
            return false;
        }

        runtime_->state().mapViewPositionA648 = result->scroll.x;
        runtime_->state().mapViewPositionA64C = result->scroll.y;
        cameraOffsetX_ = nextCameraOffsetX;
        cameraOffsetY_ = nextCameraOffsetY;
        targetCameraOffsetX_ = cameraOffsetX_;
        targetCameraOffsetY_ = cameraOffsetY_;
        mapScrollActive_ = false;
        pendingMapScrollTargetBase_.reset();
        mapViewProjectionApplied_ = true;
        return true;
    }

    void advanceNativeGameplayMapTap(engine::GameEngineRuntime& game) {
        if (!gameplayMapTap_.isAwaitingPoint()) return;
        const float threshold = managerFpsA138_ * 8.0F / 30.0F;
        const auto point = gameplayMapTap_.updateOneNativeTick(threshold);
        if (!point.has_value()) return;

        gameplayMapTap_.begin();
        const auto outputPoint = nativePointToOutputPoint(
            NativeMapPointerPoint{point->x, point->y});
        if (!outputPoint.has_value()) return;
        (void)game;
        selectAt(outputPoint->x, outputPoint->y);
    }

    struct MapProjectionGeometry {
        float zoomScale{1.0F};
        float worldCenterX{0.0F};
        float worldCenterY{0.0F};
        float screenCenterX{0.0F};
        float screenCenterY{0.0F};
    };

    [[nodiscard]] game::NativeMapWorldPosition mapWorldCenter() const noexcept {
        if (runtime_ != nullptr &&
            runtime_->state().mapIndexA7E0.has_value()) {
            const auto stage = game::nativeMapStageDimensions(
                *runtime_->state().mapIndexA7E0);
            if (stage.has_value()) {
                return {
                    static_cast<float>(stage->width) * 0.5F,
                    static_cast<float>(stage->height) * 0.5F
                };
            }
        }
        // Only used before a scene selector exists. Normal gameplay always
        // takes its center from the selected native Scene::Matrix row.
        return {992.0F, 840.0F};
    }

    [[nodiscard]] MapProjectionGeometry mapProjectionGeometry(
        int width,
        int height) const noexcept {
        constexpr float margin = 44.0F;
        constexpr float headerHeight = 54.0F;

        const float availableWidth = std::max(
            1.0F, static_cast<float>(width) - margin * 2.0F);
        const float availableHeight = std::max(
            1.0F, static_cast<float>(height) - margin * 2.0F - headerHeight);
        const auto center = mapWorldCenter();
        const auto stage = runtime_ != nullptr &&
                runtime_->state().mapIndexA7E0.has_value()
            ? game::nativeMapStageDimensions(*runtime_->state().mapIndexA7E0)
            : std::nullopt;
        const float worldWidth = stage.has_value()
            ? static_cast<float>(stage->width) : 1440.0F;
        const float worldHeight = stage.has_value()
            ? static_cast<float>(stage->height) : 1296.0F;
        const float fitScale = std::min(
            availableWidth / worldWidth,
            availableHeight / worldHeight);
        const float nativeScale = runtime_ != nullptr &&
                runtime_->state().cameraScaleA644.has_value()
            ? *runtime_->state().cameraScaleA644
            : 0.5F;
        const float displayZoom = std::clamp(nativeScale / 0.5F, 1.0F, 2.0F);
        return {
            fitScale * displayZoom,
            center.x,
            center.y,
            static_cast<float>(width) * 0.5F,
            headerHeight + margin + availableHeight * 0.5F
        };
    }

    [[nodiscard]] std::optional<game::NativeMapWorldPosition>
    mapWorldPointAtScreen(float screenX, float screenY) const noexcept {
        int width = 0;
        int height = 0;
        if (renderer_ == nullptr ||
            !SDL_GetRenderOutputSize(renderer_, &width, &height) ||
            width <= 0 || height <= 0) {
            return std::nullopt;
        }
        const MapProjectionGeometry geometry =
            mapProjectionGeometry(width, height);
        if (!std::isfinite(screenX) || !std::isfinite(screenY) ||
            geometry.zoomScale <= 0.0F) {
            return std::nullopt;
        }
        return game::NativeMapWorldPosition{
            geometry.worldCenterX - cameraOffsetX_ +
                (screenX - geometry.screenCenterX) / geometry.zoomScale,
            geometry.worldCenterY - cameraOffsetY_ +
                (screenY - geometry.screenCenterY) / geometry.zoomScale
        };
    }

    [[nodiscard]] bool beginNativeDoubleTapZoom(
        float screenX, float screenY) {
        if (runtime_ == nullptr ||
            !runtime_->state().cameraScaleA644.has_value() ||
            !runtime_->state().mapIndexA7E0.has_value() ||
            nativeMapViewZoom_.isActive()) {
            return false;
        }

        const auto focus = mapWorldPointAtScreen(screenX, screenY);
        if (!focus.has_value()) return false;

        const std::int32_t mapIndex = *runtime_->state().mapIndexA7E0;
        const float scale = *runtime_->state().cameraScaleA644;
        game::NativeMapViewPosition currentScroll{};
        if (runtime_->state().mapViewPositionA648.has_value() &&
            runtime_->state().mapViewPositionA64C.has_value()) {
            currentScroll = {
                *runtime_->state().mapViewPositionA648,
                *runtime_->state().mapViewPositionA64C
            };
        } else {
            // Fresh Free Map does not yet expose the complete native initial
            // scroll calculation. Derive the current view position from the
            // active SDL graph center, then use the exact native transform
            // for all subsequent zoom steps.
            const auto viewerWorldCenter = mapWorldCenter();
            const auto view = game::nativeWorldToMapViewPosition(
                mapIndex, scale,
                viewerWorldCenter.x - cameraOffsetX_,
                viewerWorldCenter.y - cameraOffsetY_);
            if (!view.has_value()) return false;
            currentScroll = *view;
        }

        if (!nativeMapViewZoom_.start(mapIndex, scale, currentScroll, *focus)) {
            return false;
        }
        runtime_->state().mapViewPositionA648 = currentScroll.x;
        runtime_->state().mapViewPositionA64C = currentScroll.y;
        return true;
    }

    void advanceNativeDoubleTapZoom() {
        if (runtime_ == nullptr || !nativeMapViewZoom_.isActive()) return;

        int width = 0;
        int height = 0;
        if (renderer_ == nullptr ||
            !SDL_GetRenderOutputSize(renderer_, &width, &height) ||
            width <= 0 || height <= 0) {
            return;
        }
        const auto mapIndex = runtime_->state().mapIndexA7E0;
        if (!mapIndex.has_value()) {
            nativeMapViewZoom_.cancel();
            return;
        }

        const auto step = nativeMapViewZoom_.updateOneNativeTick();
        if (!step.has_value()) return;

        runtime_->state().cameraScaleA644 = step->scale;
        runtime_->state().mapViewPositionA648 = step->scroll.x;
        runtime_->state().mapViewPositionA64C = step->scroll.y;

        // Native Game::zoom uses worldToViewPos(focus)+AB84/AB88, then
        // writes A648/A64C. Invert that same transform to position the
        // SDL world graph at the resulting native camera center.
        const auto worldCenter = game::nativeMapViewToWorldPosition(
            *mapIndex, step->scale, step->scroll.x, step->scroll.y);
        if (!worldCenter.has_value()) {
            nativeMapViewZoom_.cancel();
            return;
        }
        const auto viewerWorldCenter = mapWorldCenter();
        cameraOffsetX_ = viewerWorldCenter.x - worldCenter->x;
        cameraOffsetY_ = viewerWorldCenter.y - worldCenter->y;
        targetCameraOffsetX_ = cameraOffsetX_;
        targetCameraOffsetY_ = cameraOffsetY_;
    }

    [[nodiscard]] ScreenPoint toScreen(
        float worldX,
        float worldY,
        int width,
        int height) const noexcept {
        const MapProjectionGeometry geometry =
            mapProjectionGeometry(width, height);
        return {
            geometry.screenCenterX +
                (worldX + cameraOffsetX_ - geometry.worldCenterX) *
                    geometry.zoomScale,
            geometry.screenCenterY +
                (worldY + cameraOffsetY_ - geometry.worldCenterY) *
                    geometry.zoomScale
        };
    }

    [[nodiscard]] ScreenPoint toScreen(
        const game::BaseNativePosition& position,
        int width,
        int height) const noexcept {
        // BASE_DATA +0x84/+0x88 are cell origins. GetArmyPath and the native
        // map's base-center geometry use GetBasePoint + (32,32).
        return toScreen(
            position.worldX84 + 32.0F,
            position.worldY88 + 32.0F,
            width, height);
    }

    // BASE_DATA::contain uses the raw +0x84/+0x88 origin and a 128x128
    // rectangle. Invert the same SDL map projection used by drawMap rather
    // than selecting the nearest base-center with an arbitrary pixel radius.
    [[nodiscard]] std::optional<std::int32_t> baseAtScreenPoint(
        float screenX, float screenY) const noexcept {
        const auto* map = mapRuntime();
        if (map == nullptr) return std::nullopt;
        const auto world = mapWorldPointAtScreen(screenX, screenY);
        if (!world.has_value()) return std::nullopt;
        for (std::size_t baseIndex = 0;
             baseIndex < game::kBaseCount; ++baseIndex) {
            const auto* base = map->baseRuntime().base(
                static_cast<std::int32_t>(baseIndex));
            if (base != nullptr &&
                game::nativeBaseDataContainsWorldPoint(
                    *base, world->x, world->y)) {
                return static_cast<std::int32_t>(baseIndex);
            }
        }
        return std::nullopt;
    }

    [[nodiscard]] std::optional<game::NativeBaseArrowDirection>
    nativeArrowAtScreenPoint(
        std::int32_t sourceBaseIndex,
        float screenX, float screenY) const noexcept {
        const auto* map = mapRuntime();
        if (map == nullptr) return std::nullopt;
        const auto* base = map->baseRuntime().base(sourceBaseIndex);
        const auto world = mapWorldPointAtScreen(screenX, screenY);
        if (base == nullptr || !world.has_value()) return std::nullopt;
        return game::nativeBaseDataArrowAtWorldPoint(
            *base, world->x, world->y);
    }

    [[nodiscard]] bool baseHasActiveBattle(
        std::int32_t baseIndex) const noexcept {
        if (runtime_ == nullptr) return false;
        const game::BaseRuntimeRecord* base =
            runtime_->mapRuntime().baseRuntime().base(baseIndex);
        return base != nullptr && base->battleAttackerStateIndex.has_value() &&
            *base->battleAttackerStateIndex >= 0;
    }

    void selectSourceBase(std::int32_t baseIndex) {
        selectedBase_ = baseIndex;
        targetBase_ = -1;
        routePreviewDirection_ = -1;
        selectedSoldierCount_ = 0;
        selectedArmySlot_ = -1;
        manualSendActive_ = false;

        if (baseHasActiveBattle(baseIndex)) {
            const auto* base =
                runtime_->mapRuntime().baseRuntime().base(baseIndex);
            statusText_ = "Battle at base " + std::to_string(baseIndex) +
                ": attacker state " +
                std::to_string(*base->battleAttackerStateIndex) +
                " vs owner state " + std::to_string(base->ownerStateIndex) +
                (automaticBattlesEnabled_
                    ? ". Automatic round/settlement is ON; R/C remain manual controls."
                    : ". Press R to advance a round and C to settle.");
            return;
        }

        if (runtime_ != nullptr) {
            const auto begun = runtime_->beginManualArmySend(baseIndex);
            if (begun) {
                selectedArmySlot_ = begun.armySlot;
                manualSendActive_ = true;
                statusText_ = "Source selected. Tap a direction arrow or adjacent base; Up/Down changes the troop count.";
                (void)runtime_->selectManualArmySendAmount(0);
            } else {
                statusText_ = "This base cannot start a Sally send in the current Game state.";
            }
        }
    }

    void selectTeleporterDestinationAt(float x, float y) {
        const auto* map = mapRuntime();
        if (runtime_ == nullptr || map == nullptr || renderer_ == nullptr ||
            !teleporterDestinationSelectionVisible_) {
            return;
        }

        int width = 0;
        int height = 0;
        if (!SDL_GetRenderOutputSize(renderer_, &width, &height)) return;

        const auto nearestBase = baseAtScreenPoint(x, y);
        if (!nearestBase.has_value()) {
            statusText_ =
                "No occupied base at that point. Select an occupied base.";
            return;
        }

        const auto committed =
            runtime_->commitNativeTeleporterDestination(*nearestBase);
        if (!committed) {
            statusText_ =
                "Base " + std::to_string(*nearestBase) +
                " is not a valid Teleporter destination (runtime status " +
                std::to_string(static_cast<int>(committed.status)) + ").";
            return;
        }

        teleporterDestinationSelectionVisible_ = false;
        manualSendActive_ = false;
        selectedArmySlot_ = -1;
        selectedSoldierCount_ = 0;
        itemUsePresentationVisible_ = true;
        itemUsePresentationFailed_ = false;
        itemUsePresentationItemId_ = committed.itemId;
        itemUsePresentationItemName_ = itemUseName(committed.itemId);
        itemUseUpdatePassCount_ = 0;
        statusText_ =
            "Teleporter destination Base " +
            std::to_string(committed.destinationBaseIndex) +
            " committed; ItemUsed presentation is running.";
    }

    void selectAt(float x, float y) {
        const auto* map = mapRuntime();
        if (map == nullptr || renderer_ == nullptr) return;

        int width = 0;
        int height = 0;
        if (!SDL_GetRenderOutputSize(renderer_, &width, &height)) return;

        // Native singleTapEnd tests the four directional arrows before the
        // ordinary BASE_DATA destination hit. Preserve that input priority.
        if (selectedBase_ >= 0 && !baseHasActiveBattle(selectedBase_)) {
            const auto arrow = nativeArrowAtScreenPoint(selectedBase_, x, y);
            if (arrow.has_value()) {
                const auto direction = static_cast<std::int32_t>(*arrow);
                const auto neighbor = game::lookupNeighborBase(
                    map->map(), selectedBase_, direction);
                if (!neighbor) {
                    statusText_ =
                        "The selected direction has no occupied neighboring base.";
                    return;
                }
                targetBase_ = static_cast<std::int32_t>(
                    *neighbor.neighborBaseIndex);
                routePreviewDirection_ = direction;
                if (manualSendActive_) {
                    commitSelectedRoute();
                } else {
                    statusText_ =
                        "Native direction arrow selected Base " +
                        std::to_string(targetBase_) + ".";
                }
                return;
            }
        }

        const auto nearestBase = baseAtScreenPoint(x, y);
        if (!nearestBase.has_value()) {
            clearSelection();
            return;
        }

        if (selectedBase_ < 0) {
            selectSourceBase(*nearestBase);
            return;
        }

        // A selected battle base is inspected, not treated as a Sally source.
        // Clicking another base starts a fresh source selection.
        if (baseHasActiveBattle(selectedBase_)) {
            if (*nearestBase == selectedBase_) {
                clearSelection();
            } else {
                selectSourceBase(*nearestBase);
            }
            return;
        }

        if (nearestBase == selectedBase_) {
            if (manualSendActive_) {
                clearSelection();
                statusText_ =
                    "No valid destination was selected; the native Sally send was cancelled.";
            } else {
                targetBase_ = -1;
                routePreviewDirection_ = -1;
            }
            return;
        }

        targetBase_ = *nearestBase;
        const game::ChainDirectionResult direction =
            map->findChainDirection(selectedBase_, targetBase_);
        routePreviewDirection_ = direction.direction.has_value()
            ? static_cast<std::int32_t>(*direction.direction)
            : -1;
        if (routePreviewDirection_ >= 0) {
            if (manualSendActive_) {
                // Native singleTapEnd routes an accepted destination tap
                // directly through troop(direction). Keep Enter as a
                // keyboard-only playtest fallback, not an extra touch step.
                commitSelectedRoute();
            } else {
                statusText_ =
                    "Road selected, but no native Sally send is active for this source.";
            }
        } else if (manualSendActive_) {
            // The native isSelectDestBase failure path calls cancelArmy();
            // do not leave the provisional Sally row reserved after a tap
            // that cannot produce a legal neighboring destination.
            clearSelection();
            statusText_ =
                "No valid connected destination; the native Sally send was cancelled.";
        } else {
            statusText_ = "The selected bases are not directly connected.";
        }
    }

    [[nodiscard]] static bool completedEventCheck(
        const script::ScriptEventCheckResult& result) noexcept {
        switch (result.status) {
        case script::ScriptEventCheckStatus::reserved_active:
        case script::ScriptEventCheckStatus::queued:
        case script::ScriptEventCheckStatus::not_found:
        case script::ScriptEventCheckStatus::winner_present:
            return true;
        default:
            return false;
        }
    }

    [[nodiscard]] bool dispatchSetBaseEventCheck(
        std::int32_t eventType,
        std::int32_t eventCode,
        std::int32_t predicateValue,
        std::int32_t auxiliaryValue) {
        script::ScriptEventCheckRequest request{};
        request.eventType = eventType;
        request.descriptorSelector = eventCode;
        request.predicateValue = predicateValue;
        request.auxiliaryValue = auxiliaryValue;
        const auto result = runtime_->runScriptEventCheck(request, *this);
        return completedEventCheck(result);
    }

    [[nodiscard]] bool queueBgmPlaybackRequest(std::int32_t track) noexcept {
        if (track < 0 ||
            resources::nativeBackgroundMusicFilename(track).empty()) {
            return false;
        }
        try {
            queuedBgmRequests_.push_back(track);
        } catch (...) {
            return false;
        }
        lastRequestedBgmTrack_ = track;
        pendingBgmPlaybackTrack_ = track;
        (void)tryStartPendingBgmPlayback();
        return true;
    }

    void updatePendingBgmStatus(
        std::int32_t track, bool started) noexcept {
        try {
            const std::string pending =
                "BGM " + std::to_string(track) +
                " is pending until SDL audio is available.";
            const std::size_t position = statusText_.find(pending);
            if (position == std::string::npos) return;

            std::string replacement;
            if (started) {
                replacement = "BGM " + std::to_string(track) + " is playing.";
            } else {
                replacement = "BGM " + std::to_string(track) +
                    " could not start: " + lastBgmPlaybackError_ + ".";
            }
            statusText_.replace(position, pending.size(), replacement);
        } catch (...) {
            // Status text is presentation-only; never interrupt the game loop.
        }
    }

    [[nodiscard]] bool tryStartPendingBgmPlayback() noexcept {
        if (!pendingBgmPlaybackTrack_.has_value()) return true;
        if (!audio_.ready()) return false;

        const std::int32_t track = *pendingBgmPlaybackTrack_;
        if (audio_.backgroundMusicPlaying() &&
            audio_.backgroundMusicTrack() ==
                std::optional<std::int32_t>{track}) {
            lastStartedBgmTrack_ = track;
            pendingBgmPlaybackTrack_.reset();
            lastBgmPlaybackError_.clear();
            return true;
        }

        try {
            if (!audio_.playBackgroundMusic(track)) {
                lastBgmPlaybackError_ = audio_.lastError();
                lastStartedBgmTrack_.reset();
                pendingBgmPlaybackTrack_.reset();
                updatePendingBgmStatus(track, false);
                return false;
            }
        } catch (...) {
            try {
                lastBgmPlaybackError_ =
                    "Unexpected exception while starting native BGM.";
            } catch (...) {
                // Preserve the main battle/capture loop even if diagnostics
                // cannot allocate memory.
            }
            pendingBgmPlaybackTrack_.reset();
            return false;
        }

        lastStartedBgmTrack_ = track;
        pendingBgmPlaybackTrack_.reset();
        lastBgmPlaybackError_.clear();
        updatePendingBgmStatus(track, true);
        return true;
    }

    void settleSelectedBattle() {
        if (runtime_ == nullptr || selectedBase_ < 0 ||
            pendingBattleSettlementBase_ != selectedBase_) {
            statusText_ = "Select a battle that has reached defender elimination.";
            return;
        }
        if (battleSettlementAttemptedBase_ == selectedBase_) {
            statusText_ =
                "Settlement was already attempted for this battle; no repeated mutations are allowed.";
            return;
        }

        const auto outcome =
            game::evaluateBattleRoundOutcome(runtime_->mapRuntime(), selectedBase_);
        if (!outcome ||
            outcome.outcome !=
                game::BattleRoundOutcomeKind::defender_eliminated_requires_settlement) {
            statusText_ = "Battle outcome is no longer ready for settlement.";
            return;
        }
        const auto planned = runtime_->buildNativeBattleSettlementPlan(outcome);
        if (!planned) {
            statusText_ = "Capture plan blocked by native state (status " +
                std::to_string(static_cast<int>(planned.status)) + ").";
            return;
        }

        const game::BattleSettlementPlan& plan = planned.plan;
        if (plan.branch ==
            game::BattleSettlementBranch::sally_nonzero_pending_transfer) {
            const auto active = runtime_->state().activeStateIndexA7E8;
            if (!active.has_value()) {
                statusText_ = "Sally transfer requires the active Game state.";
                return;
            }
            const auto newOwnerTeam =
                runtime_->mapRuntime().stateDataRuntime().teamIndex(*active);
            const auto activeTeam =
                runtime_->mapRuntime().stateDataRuntime().teamIndex(*active);
            if (!newOwnerTeam.has_value() || !activeTeam.has_value()) {
                statusText_ = "Sally transfer requires known active-state team data.";
                return;
            }
            const auto ownerTransition =
                runtime_->mapRuntime().setBaseUserOwnerTransitionWithSally(
                    selectedBase_, *active, *newOwnerTeam, *activeTeam,
                    runtime_->sallyModeRuntimeState());
            if (!ownerTransition) {
                statusText_ = "Sally owner handoff failed (status " +
                    std::to_string(static_cast<int>(ownerTransition.status)) + ").";
                return;
            }
            battleSettlementAttemptedBase_ = selectedBase_;
            const auto transfer = runtime_->applyNativeBattleSallySettlement(plan);
            if (!transfer) {
                statusText_ = "Sally transfer mutation failed (status " +
                    std::to_string(static_cast<int>(transfer.status)) + ").";
                return;
            }
            statusText_ =
                "Sally pending transfer applied. Native +0x1C marker is preserved; "
                "no ordinary capture callbacks were fabricated.";
            return;
        }

        if (plan.branch ==
            game::BattleSettlementBranch::sally_zero_pending_cleanup_then_capture) {
            battleSettlementAttemptedBase_ = selectedBase_;
            const auto cleanup = runtime_->applyNativeBattleSallySettlement(plan);
            if (!cleanup) {
                statusText_ = "Sally zero-pending cleanup failed (status " +
                    std::to_string(static_cast<int>(cleanup.status)) + ").";
                return;
            }
        }

        // Native Sound(4) calls Manager::playSe(4), which resolves to
        // se_05.wav in Manager::loadSe. Audio failure is non-fatal to capture.
        playSoundEffect(4);

        // From here on ItemDrop/EventCheck may mutate owned state. Lock retries
        // even if a later callback fails; never apply the same reward twice.
        battleSettlementAttemptedBase_ = selectedBase_;
        const auto capture =
            runtime_->dispatchBattleCaptureEventCheck24(plan, true, *this);
        if (!capture) {
            statusText_ = "Capture EventCheck(2,4)/SetBaseUser preparation failed (status " +
                std::to_string(static_cast<int>(capture.status)) +
                "). Battle mutations are locked against duplicate retries.";
            return;
        }

        // ItemDrop has already committed the reward/inventory result inside
        // GameEngineRuntime. Surface the native mode-3 ItemGet request here;
        // the host then advances the +0xA880 full-inventory path to mode4/5.
        if (capture.itemDrop.activeOwnerPresentationRequested &&
            !presentNativeItemDrop(capture.itemDrop)) {
            statusText_ =
                "Native ItemDrop committed but its active-owner presentation request was malformed.";
            return;
        }

        const auto& preparation = capture.setBaseUserPreparation;
        const auto& notifications = preparation.setBaseUser.notifications;
        if (notifications.eventCheck.has_value()) {
            const auto& request = *notifications.eventCheck;
            if (!dispatchSetBaseEventCheck(
                    request.eventType, request.eventCode,
                    request.newOwnerStateIndex, request.argument3)) {
                statusText_ = "SetBaseUser EventCheck(4,5) callback failed.";
                return;
            }
        }
        if (notifications.popupSetIn.has_value()) {
            const auto& popup = *notifications.popupSetIn;
            lastCapturePopupText_ =
                "CAPTURE: base " + std::to_string(popup.baseIndex) +
                " -> state " + std::to_string(popup.newOwnerStateIndex);
        }

        const auto active = runtime_->state().activeStateIndexA7E8;
        const auto enteredMask = runtime_->state().enteredStateMaskA7EC;
        if (!active.has_value() || !enteredMask.has_value()) {
            statusText_ = "SetBaseUser phase two requires active state and entered-state mask.";
            return;
        }
        std::array<std::int32_t, game::kStateCount> soldierTotals{};
        std::array<std::int32_t, game::kStateCount> speedBonusTimers{};
        for (std::size_t state = 0; state < game::kStateCount; ++state) {
            const auto soldiers = runtime_->mapRuntime().nativeGetSoldierCount(
                static_cast<std::int32_t>(state));
            const auto speedTimer =
                runtime_->mapRuntime().stateDataRuntime().processPassEffectCounter(
                    static_cast<std::int32_t>(state), 0u);
            if (!soldiers.has_value() || !speedTimer.has_value()) {
                statusText_ = "SetBaseUser phase two is missing SoldierTotal or Speed-up timer data.";
                return;
            }
            soldierTotals[state] = *soldiers;
            speedBonusTimers[state] = *speedTimer;
        }

        const auto phaseTwo = game::applyBattleCaptureSetBaseUserAfterNotifications(
            runtime_->mapRuntime(), preparation, true, *active,
            runtime_->state().dialogExceptionValue, *enteredMask,
            soldierTotals, speedBonusTimers, runtime_->sallyModeRuntimeState());
        if (!phaseTwo) {
            statusText_ = "SetBaseUser owner transition failed (status " +
                std::to_string(static_cast<int>(phaseTwo.status)) + ").";
            return;
        }

        const auto stateWrites =
            runtime_->mapRuntime().applySetNewHeadStateWrites(phaseTwo.setBaseUser);
        if (!stateWrites) {
            statusText_ = "SetNewHead STATE_DATA writes failed (status " +
                std::to_string(static_cast<int>(stateWrites.status)) + ").";
            return;
        }
        bool setNewHeadEventDispatched = true;
        if (phaseTwo.setBaseUser.setNewHeadSelection.eventCheck.has_value()) {
            const auto& request =
                *phaseTwo.setBaseUser.setNewHeadSelection.eventCheck;
            setNewHeadEventDispatched = dispatchSetBaseEventCheck(
                request.eventType, request.eventCode,
                request.headBaseIndex, request.previousOwnerStateIndex);
        }
        if (!setNewHeadEventDispatched) {
            statusText_ = "SetNewHead EventCheck(2,5) callback failed.";
            return;
        }

        const auto phaseThree =
            runtime_->mapRuntime().continueSetBaseUserTransitionAfterSetNewHead(
                phaseTwo.setBaseUser, setNewHeadEventDispatched);
        if (!phaseThree) {
            statusText_ = "SetBaseUser phase-three continuation failed (status " +
                std::to_string(static_cast<int>(phaseThree.status)) + ").";
            return;
        }

        bool bgmRequestDispatched = true;
        std::optional<std::int32_t> settlementBgmTrack{};
        if (phaseThree.bgm.status == game::SetBaseUserBgmRequestStatus::request_bgm) {
            if (!phaseThree.bgm.bgmIndex.has_value()) {
                statusText_ = "SetBaseUser returned a BGM request without a track index.";
                return;
            }
            // Preserve the native SetBaseUser BGM request and start it through
            // SDL immediately when ready; updateAudio retries while the device
            // is not yet available.
            settlementBgmTrack = *phaseThree.bgm.bgmIndex;
            bgmRequestDispatched =
                queueBgmPlaybackRequest(*settlementBgmTrack);
            if (!bgmRequestDispatched) {
                statusText_ = "Could not enqueue the pending native BGM request.";
                return;
            }
        }

        const auto completion = game::completeBattleCaptureAfterSetBaseUser(
            runtime_->mapRuntime(), plan, preparation, phaseTwo.setBaseUser,
            phaseThree, bgmRequestDispatched);
        if (!completion) {
            statusText_ = "Battle capture phase-three completion failed (status " +
                std::to_string(static_cast<int>(completion.status)) + ").";
            return;
        }

        const auto& eventCheck26 = completion.eventCheck26;
        if (!dispatchSetBaseEventCheck(
                eventCheck26.arg1, eventCheck26.arg2,
                eventCheck26.arg0, eventCheck26.arg3)) {
            statusText_ = "Battle capture EventCheck(2,6) callback failed.";
            return;
        }
        const auto headBase =
            game::applyBattleCaptureAttackerHeadBaseAfterEventCheck26(
                runtime_->mapRuntime(), plan, completion, true);
        if (!headBase) {
            statusText_ = "Attacker head-base update failed (status " +
                std::to_string(static_cast<int>(headBase.status)) + ").";
            return;
        }
        if (headBase.hasEventCheck25 &&
            !dispatchSetBaseEventCheck(
                headBase.eventCheck25.arg1, headBase.eventCheck25.arg2,
                headBase.eventCheck25.arg0, headBase.eventCheck25.arg3)) {
            statusText_ = "Battle capture EventCheck(2,5) callback failed.";
            return;
        }

        pendingBattleSettlementBase_.reset();
        battleSettlementAttemptedBase_.reset();
        const auto* capturedBase =
            runtime_->mapRuntime().baseRuntime().base(selectedBase_);
        const std::string soundStatus =
            lastSoundEffectPlaybackError_.empty()
                ? "Sound(4) played through the native WAV backend."
                : "Sound(4) playback unavailable: " +
                    lastSoundEffectPlaybackError_ + ".";
        std::string bgmStatus = "BGM skipped.";
        if (settlementBgmTrack.has_value()) {
            if (pendingBgmPlaybackTrack_ == settlementBgmTrack) {
                bgmStatus = "BGM " + std::to_string(*settlementBgmTrack) +
                    " is pending until SDL audio is available.";
            } else if (lastStartedBgmTrack_ == settlementBgmTrack &&
                       audio_.backgroundMusicTrack() == settlementBgmTrack) {
                bgmStatus = "BGM " + std::to_string(*settlementBgmTrack) +
                    " is playing.";
            } else {
                bgmStatus = "BGM " + std::to_string(*settlementBgmTrack) +
                    " could not start: " +
                    (lastBgmPlaybackError_.empty()
                        ? audio_.lastError() : lastBgmPlaybackError_) + ".";
            }
        }
        statusText_ = "Base captured by state " +
            std::to_string(capturedBase != nullptr ? capturedBase->ownerStateIndex : -1) +
            ". " + soundStatus + " " + bgmStatus;
    }

    void runSelectedComputerMoveHead() {
        if (runtime_ == nullptr) {
            statusText_ = "Free Map runtime is not attached.";
            return;
        }
        const auto result = runtime_->runNativeComputerMoveHead(
            selectedComputerState_, battle::NativeBattleSlice::armv7, *this);
        if (!result) {
            statusText_ = "ComputerMoveHead failed for state " +
                std::to_string(selectedComputerState_ + 1) +
                " (status " +
                std::to_string(static_cast<int>(result.status)) + ").";
            return;
        }
        if (!result.mainHeadWritten) {
            if (result.selectedBaseIndex == -1) {
                statusText_ = "ComputerMoveHead: GetImportantBase found no candidate; main-head and EventCheck unchanged.";
            } else {
                statusText_ = "ComputerMoveHead: selected base " +
                    std::to_string(result.selectedBaseIndex) +
                    " is already the state's Field-HQ target; no write or EventCheck.";
            }
            return;
        }
        statusText_ = "ComputerMoveHead state " +
            std::to_string(selectedComputerState_ + 1) +
            ": main-head changed from " +
            std::to_string(result.previousMainHeadBaseIndex.value_or(-1)) +
            " to " + std::to_string(result.selectedBaseIndex) +
            "; EventCheck(2,5) " +
            (result.eventCheck.has_value()
                ? std::to_string(static_cast<int>(result.eventCheck->status))
                : std::string("not dispatched")) + ".";
    }

    void runSelectedComputerFuncHeadBomb() {
        if (runtime_ == nullptr) {
            statusText_ = "Free Map runtime is not attached.";
            return;
        }
        // This is the ComputerFunc prefix only. The caller-driven viewer still
        // does not synthesize updateComputer's timer/process cadence.
        if (scriptIsRunning()) {
            statusText_ = "ComputerFunc prefix blocked while Script is running.";
            return;
        }
        const auto dialogMode = runtime_->state().dialogModeA87C;
        if (dialogMode.has_value() && *dialogMode != 0) {
            statusText_ = "ComputerFunc prefix blocked by Game +0xA87C dialog mode.";
            return;
        }

        const auto result =
            runtime_->runNativeComputerFuncHeadAndBomb(
                selectedComputerState_, battle::NativeBattleSlice::armv7, *this);
        if (!result) {
            statusText_ = "ComputerFunc prefix failed for state " +
                std::to_string(selectedComputerState_ + 1) +
                " (status " +
                std::to_string(static_cast<int>(result.status)) + ").";
            return;
        }
        if (result.status ==
            engine::ComputerFuncHeadBombStatus::countdown_gate_not_reached) {
            statusText_ = "ComputerFunc state " +
                std::to_string(selectedComputerState_ + 1) +
                ": Game +0xA744=" + std::to_string(result.countdownValue) +
                ", required " + std::to_string(result.requiredCountdownValue) +
                "; no MoveHead, EventCheck or Random draw.";
            return;
        }

        const bool headWritten =
            result.moveHead.has_value() && result.moveHead->mainHeadWritten;
        const std::int32_t selectedBase =
            result.moveHead.has_value()
                ? result.moveHead->selectedBaseIndex : -1;
        const std::size_t evacuations =
            result.avoidBomb.has_value()
                ? result.avoidBomb->evacuationCount : 0u;
        statusText_ = "ComputerFunc prefix state " +
            std::to_string(selectedComputerState_ + 1) +
            " at A744=" + std::to_string(result.countdownValue) +
            ": MoveHead selected " + std::to_string(selectedBase) +
            (headWritten ? " (main-head updated)" : " (no head write)") +
            "; AvoidBomb Random(100)=" +
            std::to_string(result.avoidBomb->randomRoll) + "/" +
            std::to_string(result.avoidBomb->randomThreshold) +
            ", evacuations=" + std::to_string(evacuations) + ".";
        if (evacuations > 0u) {
            const auto& evacuation = result.avoidBomb->evacuations[0];
            statusText_ += " First route " +
                std::to_string(evacuation.sourceBaseIndex) + " -> " +
                std::to_string(evacuation.targetBaseIndex) + " (" +
                std::to_string(evacuation.soldierCount) + " soldiers).";
        }
    }

    void runSelectedComputerInroad() {
        if (runtime_ == nullptr) {
            statusText_ = "Free Map runtime is not attached.";
            return;
        }
        // This is one manually stepped ComputerFunc substage, not an
        // updateComputer scheduler. Preserve the native Script/dialog gates.
        if (scriptIsRunning()) {
            statusText_ = "ComputerInroad blocked while Script is running.";
            return;
        }
        const auto dialogMode = runtime_->state().dialogModeA87C;
        if (dialogMode.has_value() && *dialogMode != 0) {
            statusText_ = "ComputerInroad blocked by Game +0xA87C dialog mode.";
            return;
        }

        const auto result = runtime_->runNativeComputerInroad(
            selectedComputerState_, battle::NativeBattleSlice::armv7, *this);
        if (!result) {
            statusText_ = "ComputerInroad failed for state " +
                std::to_string(selectedComputerState_ + 1) +
                " (status " +
                std::to_string(static_cast<int>(result.status)) + ").";
            return;
        }
        if (result.noFreeArmySlot) {
            statusText_ = "ComputerInroad: GetFreeArmy returned -1; no candidate scan or RNG.";
            return;
        }
        if (result.entryBlockedByArmyLimit) {
            statusText_ = "ComputerInroad: GetArmy(state)=" +
                std::to_string(result.inFlightArmyCount) +
                " exceeds difficulty " + std::to_string(result.difficultyIndex) +
                "; no candidate scan or RNG.";
            return;
        }
        if (!result.dispatched) {
            statusText_ = "ComputerInroad state " +
                std::to_string(selectedComputerState_ + 1) +
                ": no send. candidates=" + std::to_string(result.candidateCount) +
                ", active-attack garrison accumulator=" +
                std::to_string(result.accumulatedAttackGarrison) +
                ", selected source=" + std::to_string(result.selectedSourceBase) +
                ", Random bound=" + std::to_string(result.randomBound) + ".";
            return;
        }

        statusText_ = "ComputerInroad state " +
            std::to_string(selectedComputerState_ + 1) +
            " sent " + std::to_string(result.soldierAmount) +
            " soldiers: base " + std::to_string(result.selectedSourceBase) +
            " -> " + std::to_string(result.selectedTargetBase) +
            " (direction " + std::to_string(result.selectedDirection) +
            ", score " + std::to_string(result.selectedSourceScore) +
            ", surplus " + std::to_string(result.selectedRouteSurplus) +
            "). Dispatch pool " +
            std::to_string(result.dispatchPoolBefore.value_or(-1)) + " -> " +
            std::to_string(result.dispatchPoolAfter.value_or(-1)) +
            " (native pre-debit + SetArmyMove debit).";
        if (result.eventCheck.has_value()) {
            statusText_ += " EventCheck(2,2)=" +
                std::to_string(static_cast<int>(result.eventCheck->status)) + ".";
        }
    }

    void runSelectedComputerSendArmy() {
        if (runtime_ == nullptr) {
            statusText_ = "Free Map runtime is not attached.";
            return;
        }
        if (scriptIsRunning()) {
            statusText_ = "ComputerSendArmy blocked while Script is running.";
            return;
        }
        const auto dialogMode = runtime_->state().dialogModeA87C;
        if (dialogMode.has_value() && *dialogMode != 0) {
            statusText_ = "ComputerSendArmy blocked by Game +0xA87C dialog mode.";
            return;
        }

        const auto result =
            runtime_->runNativeComputerSendArmy(
                selectedComputerState_, battle::NativeBattleSlice::armv7, *this);
        if (!result) {
            statusText_ = "ComputerSendArmy failed for state " +
                std::to_string(selectedComputerState_ + 1) +
                " (status " +
                std::to_string(static_cast<int>(result.status)) + ").";
            return;
        }
        if (!result.routeCommitted) {
            statusText_ = "ComputerSendArmy state " +
                std::to_string(selectedComputerState_ + 1) +
                ": target " + std::to_string(result.importantBaseIndex) +
                ", source " + std::to_string(result.sourceBaseIndex) +
                ", metric " + std::to_string(result.pathMetric) +
                "; no army dispatched.";
            return;
        }
        statusText_ = "ComputerSendArmy state " +
            std::to_string(selectedComputerState_ + 1) +
            ": target " + std::to_string(result.importantBaseIndex) +
            ", source " + std::to_string(result.sourceBaseIndex) +
            ", route " + std::to_string(result.pathDirection) +
            " -> " + std::to_string(result.targetBaseIndex) +
            ", dispatched " + std::to_string(result.dispatchedSoldiers) +
            ", Random(" + std::to_string(result.randomBound) + ") loss " +
            std::to_string(result.randomLoss) + ".";
    }

    void runSelectedComputerRetreat() {
        if (runtime_ == nullptr) {
            statusText_ = "Free Map runtime is not attached.";
            return;
        }
        if (scriptIsRunning()) {
            statusText_ = "ComputerRetreat blocked while Script is running.";
            return;
        }
        const auto dialogMode = runtime_->state().dialogModeA87C;
        if (dialogMode.has_value() && *dialogMode != 0) {
            statusText_ = "ComputerRetreat blocked by Game +0xA87C dialog mode.";
            return;
        }

        const auto result = runtime_->runNativeComputerRetreat(
            selectedComputerState_, battle::NativeBattleSlice::armv7, *this);
        if (!result) {
            statusText_ = "ComputerRetreat failed for state " +
                std::to_string(selectedComputerState_ + 1) +
                " (status " +
                std::to_string(static_cast<int>(result.status)) + ").";
            return;
        }
        statusText_ = "ComputerRetreat state " +
            std::to_string(selectedComputerState_ + 1) +
            ": own bases " + std::to_string(result.ownedBaseCandidateCount) +
            ", Random(200) draws " + std::to_string(result.randomDrawCount) +
            " / threshold " + std::to_string(result.randomThreshold) +
            ", armies evacuated " + std::to_string(result.sendCount) + ".";
        for (std::size_t i = 0; i < result.sendCount; ++i) {
            const auto& send = result.sends[i];
            statusText_ += " [" + std::to_string(send.sourceBaseIndex) +
                "->" + std::to_string(send.destinationBaseIndex) +
                " dir " + std::to_string(send.direction) +
                " n=" + std::to_string(send.soldierAmount) + "]";
        }
        if (result.sortedArmyRefreshPending) {
            statusText_ +=
                " updateSortedArmyData remains unprojected; route/army state is committed.";
        }
    }

    void runSelectedComputerAvoidBomb() {
        if (runtime_ == nullptr) {
            statusText_ = "Free Map runtime is not attached.";
            return;
        }
        const auto result = runtime_->runNativeComputerAvoidBomb(
            selectedComputerState_, *this);
        if (!result) {
            statusText_ = "ComputerAvoidBomb failed for state " +
                std::to_string(selectedComputerState_ + 1) +
                " (status " +
                std::to_string(static_cast<int>(result.status)) + ").";
            return;
        }
        if (result.evacuationCount == 0) {
            const bool randomGatePassed =
                result.randomRoll < result.randomThreshold;
            statusText_ = "ComputerAvoidBomb state " +
                std::to_string(selectedComputerState_ + 1) +
                ": Random(100)=" + std::to_string(result.randomRoll) +
                " / threshold " + std::to_string(result.randomThreshold) +
                (randomGatePassed
                    ? "; gate passed, no eligible bombed base required evacuation."
                    : "; native random gate rejected the scan.");
            return;
        }
        const auto& evacuation = result.evacuations[0];
        statusText_ = "AI state " +
            std::to_string(selectedComputerState_ + 1) +
            " evacuated base " + std::to_string(evacuation.sourceBaseIndex) +
            " -> " + std::to_string(evacuation.targetBaseIndex) +
            " with " + std::to_string(evacuation.soldierCount) +
            " soldiers (direction " +
            std::to_string(evacuation.direction) + ").";
        if (result.evacuationCount > 1u) {
            statusText_ += " Additional evacuations: " +
                std::to_string(result.evacuationCount - 1u) + ".";
        }
    }

    void advanceSelectedBattle(bool automatic = false) {
        if (runtime_ == nullptr || selectedBase_ < 0 ||
            !baseHasActiveBattle(selectedBase_)) {
            statusText_ = "Select a base marked BATTLE before pressing R.";
            return;
        }
        if (pendingBattleSettlementBase_ == selectedBase_) {
            statusText_ =
                "This battle is awaiting capture settlement; another round is blocked.";
            return;
        }

        const auto result =
            runtime_->runNativeDamageCalculateRoundFromOwnedState(
                selectedBase_, battle::NativeBattleSlice::armv7);
        if (!result) {
            if (result.status ==
                engine::NativeDamageCalculateRoundStatus::round_inputs_unavailable) {
                statusText_ = "Battle round blocked by missing Game/STATE_DATA input "
                    + std::to_string(static_cast<int>(result.inputStatus)) +
                    ". Supply the real participant mask with --entered-state-mask.";
            } else {
                const auto& sallyFields =
                    runtime_->sallyModeRuntimeState().rawFields();
                const auto& bombFields =
                    runtime_->bombItemRuntimeState().rawFields();
                const std::string sallyMode = sallyFields.modeFlag.has_value()
                    ? std::to_string(static_cast<int>(*sallyFields.modeFlag))
                    : std::string("unknown");
                const std::string sallyActive = sallyFields.activeStateIndex.has_value()
                    ? std::to_string(*sallyFields.activeStateIndex)
                    : std::string("unknown");
                const std::string bombCounters =
                    bombFields.lossCounters.has_value()
                    ? (std::to_string((*bombFields.lossCounters)[0]) + "/" +
                       std::to_string((*bombFields.lossCounters)[1]))
                    : std::string("unknown");
                statusText_ = "Battle round failed (status " +
                    std::to_string(static_cast<int>(result.status)) +
                    ", inputs " +
                    std::to_string(static_cast<int>(result.inputStatus)) +
                    ", application " +
                    std::to_string(static_cast<int>(result.application.status)) +
                    ", Sally mode/active " + sallyMode + "/" + sallyActive +
                    ", Game+0xA808 " + bombCounters +
                    ", active Game state " +
                    (runtime_->state().activeStateIndexA7E8.has_value()
                        ? std::to_string(*runtime_->state().activeStateIndexA7E8)
                        : std::string("unknown")) +
                    ").";
            }
            return;
        }

        const std::int32_t side0Losses =
            result.calculation.casualties.side0;
        const std::int32_t side1Losses =
            result.calculation.casualties.side1;
        switch (result.outcome.outcome) {
        case game::BattleRoundOutcomeKind::attacker_eliminated:
            pendingBattleSettlementBase_.reset();
            statusText_ = "Attacker eliminated. Battle closed. Round losses " +
                std::to_string(side0Losses) + "/" +
                std::to_string(side1Losses) + ".";
            break;
        case game::BattleRoundOutcomeKind::battle_continues:
            pendingBattleSettlementBase_.reset();
            statusText_ = "Battle round applied. Losses " +
                std::to_string(side0Losses) + "/" +
                std::to_string(side1Losses) +
                (automatic ? "." : ". Press R for the next round.");
            break;
        case game::BattleRoundOutcomeKind::defender_eliminated_requires_settlement:
            pendingBattleSettlementBase_ = selectedBase_;
            statusText_ = (automatic
                ? std::string("Defender eliminated. Applying capture settlement automatically. Losses ")
                : std::string("Defender eliminated. Capture settlement is ready: press C. "
                              "Further rounds are blocked. Losses ")) +
                std::to_string(side0Losses) + "/" +
                std::to_string(side1Losses) + ".";
            break;
        }
    }

    void adjustSelectedSoldiers(std::int32_t delta) {
        if (!manualSendActive_ || runtime_ == nullptr) return;
        const std::int32_t requested =
            std::max(0, selectedSoldierCount_ + delta);
        const auto selection = runtime_->selectManualArmySendAmount(requested);
        if (!selection) {
            statusText_ = "The source has no dispatchable soldiers.";
            return;
        }
        selectedSoldierCount_ = selection.selection.selectedAmount;
        statusText_ = "Selected " + std::to_string(selectedSoldierCount_) +
            " soldiers. Tap a connected destination to send (Enter also works).";
    }

    void commitSelectedRoute() {
        if (selectedBase_ >= 0 && baseHasActiveBattle(selectedBase_)) {
            statusText_ =
                "This base is already in battle. Use R for one combat round, then C to settle a defender-elimination victory.";
            return;
        }
        if (!manualSendActive_ || runtime_ == nullptr ||
            selectedBase_ < 0 || targetBase_ < 0 ||
            routePreviewDirection_ < 0) {
            statusText_ = "Select a valid connected target first.";
            return;
        }
        const auto sent = runtime_->commitManualArmySend(
            routePreviewDirection_, *this);
        if (!sent) {
            statusText_ = "Send rejected by native gameplay gate (status " +
                std::to_string(static_cast<int>(sent.status)) + ").";
            return;
        }

        lastSentArmySlot_ = sent.armySlot;
        manualSendActive_ = false;
        selectedArmySlot_ = -1;
        selectedSoldierCount_ = 0;
        statusText_ = "Army " + std::to_string(lastSentArmySlot_) +
            " sent from " + std::to_string(sent.sourceBaseIndex) +
            " to " + std::to_string(sent.targetBaseIndex) + ".";
        selectedBase_ = -1;
        targetBase_ = -1;
        routePreviewDirection_ = -1;
    }

    void clearSelection() noexcept {
        if (manualSendActive_ && runtime_ != nullptr) {
            (void)runtime_->cancelManualArmySend();
        }
        manualSendActive_ = false;
        selectedArmySlot_ = -1;
        selectedSoldierCount_ = 0;
        selectedBase_ = -1;
        targetBase_ = -1;
        routePreviewDirection_ = -1;
        statusText_ = "Selection cleared.";
    }

    struct EventTextRasterTexture {
        std::string value{};
        SDL_Texture* texture{nullptr};
        int width{0};
        int height{0};
        float measuredWidth{0.0F};
    };

    [[nodiscard]] EventTextRasterTexture* findOrCreateEventTextRasterTexture(
        std::string_view value) {
        if (renderer_ == nullptr || value.empty()) return nullptr;
        const auto existing = std::find_if(
            eventTextRasterTextures_.begin(), eventTextRasterTextures_.end(),
            [value](const EventTextRasterTexture& entry) {
                return std::string_view(entry.value) == value;
            });
        if (existing != eventTextRasterTextures_.end()) {
            return &*existing;
        }

        const auto raster =
            WindowsEventTextRasterizer::rasterizeUtf8(value, 16);
        if (!raster.has_value() || raster->rgba.empty()) return nullptr;

        SDL_Texture* texture = SDL_CreateTexture(
            renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
            raster->width, raster->height);
        if (texture == nullptr) return nullptr;
        const int pitch = raster->width * 4;
        if (!SDL_UpdateTexture(
                texture, nullptr, raster->rgba.data(), pitch)) {
            SDL_DestroyTexture(texture);
            return nullptr;
        }
        (void)SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        (void)SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR);

        constexpr std::size_t kMaxCachedEventTextTextures = 48u;
        if (eventTextRasterTextures_.size() >=
            kMaxCachedEventTextTextures) {
            if (eventTextRasterTextures_.front().texture != nullptr) {
                SDL_DestroyTexture(eventTextRasterTextures_.front().texture);
            }
            eventTextRasterTextures_.erase(eventTextRasterTextures_.begin());
        }
        eventTextRasterTextures_.push_back({
            std::string(value), texture, raster->width, raster->height,
            raster->measuredWidth
        });
        return &eventTextRasterTextures_.back();
    }

    void drawEventTextRasterTexture(
        const EventTextRasterTexture& entry,
        float x, float y, float scaleX, float scaleY,
        Uint8 red, Uint8 green, Uint8 blue, Uint8 alpha) {
        if (renderer_ == nullptr || entry.texture == nullptr) return;
        (void)SDL_SetTextureColorMod(entry.texture, red, green, blue);
        (void)SDL_SetTextureAlphaMod(entry.texture, alpha);
        const SDL_FRect destination{
            x, y,
            static_cast<float>(entry.width) * scaleX,
            static_cast<float>(entry.height) * scaleY
        };
        (void)SDL_RenderTexture(
            renderer_, entry.texture, nullptr, &destination);
    }

    void clearEventTextRasterTextures() noexcept {
        for (EventTextRasterTexture& entry : eventTextRasterTextures_) {
            if (entry.texture != nullptr) {
                SDL_DestroyTexture(entry.texture);
                entry.texture = nullptr;
            }
        }
        eventTextRasterTextures_.clear();
    }

    void drawText(float x, float y, const std::string& value) {
        if (renderer_ == nullptr) return;
        (void)SDL_RenderDebugText(renderer_, x, y, value.c_str());
    }

    void drawStoryPresentation() {
        if (!storyMode_ || runtime_ == nullptr ||
            runtime_->state().processSelector == 9) return;
        int width = 0;
        int height = 0;
        if (!SDL_GetRenderOutputSize(renderer_, &width, &height)) return;
        const SDL_FRect panel{
            static_cast<float>(width) * 0.12F,
            static_cast<float>(height) * 0.66F,
            static_cast<float>(width) * 0.76F,
            static_cast<float>(height) * 0.28F
        };
        (void)SDL_SetRenderDrawColor(renderer_, 8, 13, 22, 224);
        (void)SDL_RenderFillRect(renderer_, &panel);
        (void)SDL_SetRenderDrawColor(renderer_, 218, 198, 155, 255);
        (void)SDL_RenderRect(renderer_, &panel);

        const std::int32_t process = runtime_->state().processSelector;
        if (process == 0) {
            drawText(panel.x + 22.0F, panel.y + 22.0F, "STORY — INTRODUCTION");
            const auto intro = storyIntroductionLoaded_
                ? storyIntroductionText_.find(
                    std::to_string(runtime_->state().mapIndexA7E0.value_or(0)))
                : std::nullopt;
            if (intro.has_value()) {
                (void)drawWrappedText(
                    *intro, panel.x + 22.0F, panel.y + 54.0F,
                    panel.w - 44.0F, 5u);
            } else {
                drawText(panel.x + 22.0F, panel.y + 54.0F,
                    "Introduction.strings key is unavailable.");
            }
            drawText(panel.x + 22.0F, panel.y + panel.h - 24.0F,
                "Enter / Space / tap — continue");
        } else if (process == 2 || process == 4) {
            drawText(panel.x + 22.0F, panel.y + 28.0F,
                process == 2 ? "STORY — FADE IN" : "STORY — MAP VIEW");
        } else if (process == 3) {
            if (storyStageAnimation_.has_value() &&
                storyStageAnimationCursor_.visible()) {
                const std::vector<resources::YasAnimationDrawOrigin> origins{{
                    623, 511
                }};
                const auto plan = resources::buildYasFrameDrawPlan(
                    *storyStageAnimation_,
                    storyStageAnimationCursor_.frameIndex(), origins);
                (void)drawYasFrame(plan, 255, 255, 255, width, height);
            }
        } else if (process == 1) {
            drawText(panel.x + 22.0F, panel.y + 28.0F,
                "STORY — RUNNING OPENING EVENT");
        } else if (process == 8) {
            if (storyStartAnimation_.has_value() &&
                storyStartAnimationCursor_.visible()) {
                const std::vector<resources::YasAnimationDrawOrigin> origins{{
                    623, 511
                }};
                const auto plan = resources::buildYasFrameDrawPlan(
                    *storyStartAnimation_,
                    storyStartAnimationCursor_.frameIndex(), origins);
                (void)drawYasFrame(plan, 255, 255, 255, width, height);
            }
        }
    }

    std::size_t drawWrappedText(
        std::string_view value,
        float x,
        float y,
        float maxWidth,
        std::size_t maxLines) {
        if (renderer_ == nullptr || maxLines == 0u) return 0u;
        const std::size_t maxCharacters = std::max<std::size_t>(
            1u, static_cast<std::size_t>(std::max(1.0F, maxWidth) / 8.0F));
        std::size_t offset = 0;
        std::size_t linesDrawn = 0;
        while (offset < value.size() && linesDrawn < maxLines) {
            while (offset < value.size() &&
                   (value[offset] == '\r' || value[offset] == '\n')) {
                ++offset;
            }
            if (offset >= value.size()) break;

            const std::size_t paragraphEnd =
                value.find_first_of("\r\n", offset);
            const std::size_t hardEnd = paragraphEnd == std::string_view::npos
                ? value.size() : paragraphEnd;
            std::size_t lineEnd =
                std::min(hardEnd, offset + maxCharacters);
            if (lineEnd < hardEnd) {
                const std::size_t space = value.rfind(' ', lineEnd);
                if (space != std::string_view::npos &&
                    space > offset && space < lineEnd) {
                    lineEnd = space;
                }
            }
            if (lineEnd <= offset) {
                lineEnd = std::min(hardEnd, offset + maxCharacters);
            }

            drawText(x, y, std::string(value.substr(offset, lineEnd - offset)));
            y += 14.0F;
            ++linesDrawn;
            offset = lineEnd;

            if (offset == hardEnd &&
                paragraphEnd != std::string_view::npos) {
                if (value[offset] == '\r' && offset + 1u < value.size() &&
                    value[offset + 1u] == '\n') {
                    offset += 2u;
                } else {
                    ++offset;
                }
            } else {
                while (offset < value.size() && value[offset] == ' ') {
                    ++offset;
                }
            }
        }

        if (offset < value.size() && linesDrawn == maxLines) {
            drawText(x, y, "...");
        }
        return linesDrawn;
    }

    [[nodiscard]] bool drawYasFrameGeometry(
        const resources::YasFrameDrawPlan& plan,
        Uint8 red, Uint8 green, Uint8 blue,
        int width, int height) {
        if (renderer_ == nullptr || !plan) return false;
        bool drewGeometry = false;
        (void)SDL_SetRenderDrawColor(renderer_, red, green, blue, 255);
        for (const auto& command : plan.commands) {
            const ScreenPoint topLeft = toScreen(
                command.destinationX, command.destinationY,
                width, height);
            const ScreenPoint bottomRight = toScreen(
                command.destinationX +
                    static_cast<float>(command.destinationWidth),
                command.destinationY +
                    static_cast<float>(command.destinationHeight),
                width, height);
            const SDL_FRect rectangle{
                std::min(topLeft.x, bottomRight.x),
                std::min(topLeft.y, bottomRight.y),
                std::abs(bottomRight.x - topLeft.x),
                std::abs(bottomRight.y - topLeft.y)
            };
            if (rectangle.w <= 0.0F || rectangle.h <= 0.0F) continue;
            (void)SDL_RenderRect(renderer_, &rectangle);
            drewGeometry = true;
        }
        return drewGeometry;
    }

    [[nodiscard]] bool drawYasFrameTextured(
        const resources::YasFrameDrawPlan& plan,
        int width, int height,
        bool nativeCanvas = false) {
        if (renderer_ == nullptr || !plan || plan.commands.empty()) {
            return false;
        }

        struct TextureSource {
            SDL_Texture* texture{nullptr};
            int width{0};
            int height{0};
            bool skip{false};
        };
        std::vector<TextureSource> textureSources;
        textureSources.reserve(plan.commands.size());
        for (const resources::YasFrameDrawCommand& command : plan.commands) {
            TextureSource source{};
            const auto embeddedIndex = yasAtlasImageIndex(command.textureName);
            if (embeddedIndex.has_value()) {
                source.texture = yasAtlasTextures_[*embeddedIndex];
                source.width = static_cast<int>(
                    assets::kYasAtlasImages[*embeddedIndex].width);
                source.height = static_cast<int>(
                    assets::kYasAtlasImages[*embeddedIndex].height);
            } else {
                const auto runtimeAtlas =
                    runtimeYasAtlasTextures_.find(command.textureName);
                if (runtimeAtlas == runtimeYasAtlasTextures_.end()) {
                    return false;
                }
                source.texture = runtimeAtlas->second.texture;
                source.width = runtimeAtlas->second.width;
                source.height = runtimeAtlas->second.height;
            }
            if (source.texture == nullptr) return false;

            if (command.destinationWidth == 0 ||
                command.destinationHeight == 0 ||
                command.sourceWidth == 0 ||
                command.sourceHeight == 0) {
                source.skip = true;
                textureSources.push_back(source);
                continue;
            }
            if (command.destinationWidth < 0 ||
                command.destinationHeight < 0 ||
                command.sourceX < 0 || command.sourceY < 0 ||
                command.sourceWidth < 0 || command.sourceHeight < 0) {
                return false;
            }
            const std::int64_t sourceRight =
                static_cast<std::int64_t>(command.sourceX) +
                static_cast<std::int64_t>(command.sourceWidth);
            const std::int64_t sourceBottom =
                static_cast<std::int64_t>(command.sourceY) +
                static_cast<std::int64_t>(command.sourceHeight);
            if (sourceRight > source.width || sourceBottom > source.height) {
                return false;
            }
            textureSources.push_back(source);
        }

        static constexpr int kTriangleIndices[6]{0, 1, 2, 0, 2, 3};
        bool drewAny = false;
        for (std::size_t commandIndex = 0;
             commandIndex < plan.commands.size(); ++commandIndex) {
            const TextureSource& source = textureSources[commandIndex];
            if (source.skip) continue;
            const resources::YasFrameDrawCommand& command =
                plan.commands[commandIndex];
            SDL_Texture* texture = source.texture;

            const ScreenPoint topLeft = nativeCanvas
                ? ScreenPoint{
                    command.destinationX, command.destinationY
                }
                : toScreen(
                    command.destinationX, command.destinationY,
                    width, height);
            const ScreenPoint bottomRight = nativeCanvas
                ? ScreenPoint{
                    command.destinationX +
                        static_cast<float>(command.destinationWidth),
                    command.destinationY +
                        static_cast<float>(command.destinationHeight)
                }
                : toScreen(
                    command.destinationX +
                        static_cast<float>(command.destinationWidth),
                    command.destinationY +
                        static_cast<float>(command.destinationHeight),
                    width, height);

            float uLeft = static_cast<float>(command.sourceX) /
                static_cast<float>(source.width);
            float uRight = static_cast<float>(
                command.sourceX + command.sourceWidth) /
                static_cast<float>(source.width);
            float vTop = static_cast<float>(command.sourceY) /
                static_cast<float>(source.height);
            float vBottom = static_cast<float>(
                command.sourceY + command.sourceHeight) /
                static_cast<float>(source.height);
            if (command.flipHorizontal) std::swap(uLeft, uRight);
            if (command.flipVertical) std::swap(vTop, vBottom);

            const float modulation =
                static_cast<float>(command.modulation) / 255.0F;
            const SDL_FColor color{
                modulation, modulation, modulation, modulation
            };
            SDL_Vertex vertices[4]{};
            vertices[0].position = {topLeft.x, topLeft.y};
            vertices[0].color = color;
            vertices[0].tex_coord = {uLeft, vTop};
            vertices[1].position = {bottomRight.x, topLeft.y};
            vertices[1].color = color;
            vertices[1].tex_coord = {uRight, vTop};
            vertices[2].position = {bottomRight.x, bottomRight.y};
            vertices[2].color = color;
            vertices[2].tex_coord = {uRight, vBottom};
            vertices[3].position = {topLeft.x, bottomRight.y};
            vertices[3].color = color;
            vertices[3].tex_coord = {uLeft, vBottom};

            if (!SDL_RenderGeometry(
                    renderer_, texture, vertices, 4,
                    kTriangleIndices, 6)) {
                yasAtlasTextureError_ = SDL_GetError();
                break;
            }
            drewAny = true;
        }
        return drewAny;
    }

    [[nodiscard]] bool drawYasFrame(
        const resources::YasFrameDrawPlan& plan,
        Uint8 fallbackRed, Uint8 fallbackGreen, Uint8 fallbackBlue,
        int width, int height) {
        if (drawYasFrameTextured(plan, width, height)) return true;
        return drawYasFrameGeometry(
            plan, fallbackRed, fallbackGreen, fallbackBlue, width, height);
    }

    [[nodiscard]] bool uploadMapTileTexture(std::size_t index) {
        if (renderer_ == nullptr || index >= mapTileImages_.size() ||
            mapTileImages_[index].rgba.empty()) {
            return false;
        }
        if (mapTileTextures_[index] != nullptr) return true;
        constexpr int tileWidth = 512;
        constexpr int tileHeight = 512;
        SDL_Texture* texture = SDL_CreateTexture(
            renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
            tileWidth, tileHeight);
        if (texture == nullptr) return false;
        if (!SDL_UpdateTexture(
                texture, nullptr, mapTileImages_[index].rgba.data(),
                tileWidth * 4)) {
            SDL_DestroyTexture(texture);
            return false;
        }
        // Native Scene::Game::drawMap disables GL_BLEND for the base
        // map-tile pass and re-enables it only for the later override layer.
        if (!SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE)) {
            SDL_DestroyTexture(texture);
            return false;
        }
        mapTileTextures_[index] = texture;
        return true;
    }

    void drawMapTerrainTextures(int width, int height) {
        if (runtime_ == nullptr || renderer_ == nullptr) return;
        const auto mapIndex = runtime_->state().mapIndexA7E0;
        if (!mapIndex.has_value()) return;
        const auto stage = game::nativeMapStageDimensions(*mapIndex);
        if (!stage.has_value()) return;

        static constexpr int tileSize = 512;
        static constexpr int triangleIndices[6]{0, 1, 2, 0, 2, 3};
        for (std::size_t index = 0; index < mapTileTextures_.size(); ++index) {
            SDL_Texture* texture = mapTileTextures_[index];
            if (texture == nullptr) continue;
            const int tileX = static_cast<int>(index % 4u);
            const int tileY = static_cast<int>(index / 4u);
            const auto tile = game::nativeMapTileRegion(
                *mapIndex, tileX, tileY);
            if (!tile.has_value()) continue;

            const ScreenPoint topLeft =
                toScreen(static_cast<float>(tile->worldX),
                         static_cast<float>(tile->worldY), width, height);
            const ScreenPoint bottomRight =
                toScreen(static_cast<float>(tile->worldX + tile->visibleWidth),
                         static_cast<float>(tile->worldY + tile->visibleHeight),
                         width, height);
            const float uRight =
                static_cast<float>(tile->visibleWidth) /
                static_cast<float>(tileSize);
            const float vBottom =
                static_cast<float>(tile->visibleHeight) /
                static_cast<float>(tileSize);
            const SDL_FColor white{1.0F, 1.0F, 1.0F, 1.0F};
            SDL_Vertex vertices[4]{};
            vertices[0].position = {topLeft.x, topLeft.y};
            vertices[0].color = white;
            vertices[0].tex_coord = {0.0F, 0.0F};
            vertices[1].position = {bottomRight.x, topLeft.y};
            vertices[1].color = white;
            vertices[1].tex_coord = {uRight, 0.0F};
            vertices[2].position = {bottomRight.x, bottomRight.y};
            vertices[2].color = white;
            vertices[2].tex_coord = {uRight, vBottom};
            vertices[3].position = {topLeft.x, bottomRight.y};
            vertices[3].color = white;
            vertices[3].tex_coord = {0.0F, vBottom};
            if (!SDL_RenderGeometry(
                    renderer_, texture, vertices, 4,
                    triangleIndices, 6)) {
                mapTextureStatus_ = "SDL map tile draw failed: " +
                    std::string(SDL_GetError());
                return;
            }
        }
    }

    void drawNativeDirectionArrows(int width, int height) {
        const auto* map = mapRuntime();
        if (map == nullptr || selectedBase_ < 0 ||
            baseHasActiveBattle(selectedBase_)) {
            return;
        }
        const auto source = map->baseNativePosition(selectedBase_);
        if (!source.has_value()) return;

        struct ArrowVisual {
            game::NativeBaseArrowDirection direction;
            float centerOffsetX;
            float centerOffsetY;
            float tipX;
            float tipY;
        };
        constexpr ArrowVisual arrows[] = {
            {game::NativeBaseArrowDirection::up, 64.0F, -32.0F, 0.0F, -9.0F},
            {game::NativeBaseArrowDirection::down, 64.0F, 112.0F, 0.0F, 9.0F},
            {game::NativeBaseArrowDirection::left, 0.0F, 64.0F, -9.0F, 0.0F},
            {game::NativeBaseArrowDirection::right, 120.0F, 64.0F, 9.0F, 0.0F}
        };
        for (const ArrowVisual& arrow : arrows) {
            const auto neighbor = game::lookupNeighborBase(
                map->map(), selectedBase_,
                static_cast<std::int32_t>(arrow.direction));
            const ScreenPoint center = toScreen(
                source->worldX84 + arrow.centerOffsetX,
                source->worldY88 + arrow.centerOffsetY,
                width, height);
            const ScreenPoint tip{
                center.x + arrow.tipX,
                center.y + arrow.tipY
            };
            (void)SDL_SetRenderDrawColor(
                renderer_,
                neighbor ? 255 : 128,
                neighbor ? 224 : 136,
                neighbor ? 142 : 148,
                255);
            if (arrow.direction == game::NativeBaseArrowDirection::up ||
                arrow.direction == game::NativeBaseArrowDirection::down) {
                const float sign =
                    arrow.direction == game::NativeBaseArrowDirection::up
                        ? -1.0F : 1.0F;
                (void)SDL_RenderLine(
                    renderer_, center.x, center.y - sign * 7.0F,
                    center.x, tip.y);
                (void)SDL_RenderLine(
                    renderer_, tip.x, tip.y,
                    tip.x - 6.0F, tip.y - sign * 7.0F);
                (void)SDL_RenderLine(
                    renderer_, tip.x, tip.y,
                    tip.x + 6.0F, tip.y - sign * 7.0F);
            } else {
                const float sign =
                    arrow.direction == game::NativeBaseArrowDirection::left
                        ? -1.0F : 1.0F;
                (void)SDL_RenderLine(
                    renderer_, center.x - sign * 7.0F, center.y,
                    tip.x, center.y);
                (void)SDL_RenderLine(
                    renderer_, tip.x, tip.y,
                    tip.x - sign * 7.0F, tip.y - 6.0F);
                (void)SDL_RenderLine(
                    renderer_, tip.x, tip.y,
                    tip.x - sign * 7.0F, tip.y + 6.0F);
            }
        }
    }

    void clearGameplaySpriteTextures() noexcept {
        if (baseNeutralTexture_ != nullptr) {
            SDL_DestroyTexture(baseNeutralTexture_);
            baseNeutralTexture_ = nullptr;
        }
        for (SDL_Texture*& texture : baseOwnerTextures_) {
            if (texture != nullptr) {
                SDL_DestroyTexture(texture);
                texture = nullptr;
            }
        }
        for (SDL_Texture*& texture : infantryTextures_) {
            if (texture != nullptr) {
                SDL_DestroyTexture(texture);
                texture = nullptr;
            }
        }
        gameplaySpriteStatus_.clear();
    }

    void drawMap() {
        const auto* map = mapRuntime();
        if (map == nullptr || renderer_ == nullptr) return;

        int width = 0;
        int height = 0;
        if (!SDL_GetRenderOutputSize(renderer_, &width, &height)) return;

        (void)SDL_SetRenderDrawColor(renderer_, 13, 19, 30, 255);
        (void)SDL_RenderClear(renderer_);
        // The original terrain tile layer is beneath the base/army overlays.
        drawMapTerrainTextures(width, height);

        (void)SDL_SetRenderDrawColor(renderer_, 45, 59, 75, 255);
        for (std::size_t baseIndex = 0; baseIndex < game::kBaseCount; ++baseIndex) {
            const auto* base = map->baseRuntime().base(
                static_cast<std::int32_t>(baseIndex));
            if (base == nullptr || !base->occupied()) continue;
            const auto sourcePosition = map->baseNativePosition(
                static_cast<std::int32_t>(baseIndex));
            if (!sourcePosition.has_value()) continue;
            const ScreenPoint source = toScreen(*sourcePosition, width, height);

            for (std::size_t direction = 0;
                 direction < game::kMapDirectionSlotCount;
                 ++direction) {
                const auto neighbor = game::lookupNeighborBase(
                    map->map(), static_cast<std::int32_t>(baseIndex),
                    static_cast<std::int32_t>(direction));
                if (!neighbor || *neighbor.neighborBaseIndex <= baseIndex) continue;

                const auto targetPosition = map->baseNativePosition(
                    static_cast<std::int32_t>(*neighbor.neighborBaseIndex));
                if (!targetPosition.has_value()) continue;
                const ScreenPoint target =
                    toScreen(*targetPosition, width, height);
                (void)SDL_RenderLine(
                    renderer_, source.x, source.y, target.x, target.y);
            }
        }

        // Highlight the actual first road edge selected by the user. No route
        // is drawn for non-neighbor targets; this avoids inventing connectivity.
        if (selectedBase_ >= 0 && targetBase_ >= 0 &&
            routePreviewDirection_ >= 0) {
            const auto sourcePosition =
                map->baseNativePosition(selectedBase_);
            const auto targetPosition =
                map->baseNativePosition(targetBase_);
            if (sourcePosition.has_value() && targetPosition.has_value()) {
                const ScreenPoint source =
                    toScreen(*sourcePosition, width, height);
                const ScreenPoint target =
                    toScreen(*targetPosition, width, height);
                (void)SDL_SetRenderDrawColor(renderer_, 242, 179, 78, 255);
                (void)SDL_RenderLine(
                    renderer_, source.x, source.y, target.x, target.y);
            }
        }

        for (std::size_t baseIndex = 0; baseIndex < game::kBaseCount; ++baseIndex) {
            const auto* base = map->baseRuntime().base(
                static_cast<std::int32_t>(baseIndex));
            if (base == nullptr || !base->occupied()) continue;
            const auto position = map->baseNativePosition(
                static_cast<std::int32_t>(baseIndex));
            if (!position.has_value()) continue;
            const ScreenPoint point = toScreen(*position, width, height);

            SDL_Texture* baseTexture = baseNeutralTexture_;
            if (base->ownerStateIndex >= 0 &&
                base->ownerStateIndex <
                    static_cast<std::int32_t>(baseOwnerTextures_.size())) {
                baseTexture = baseOwnerTextures_[static_cast<std::size_t>(
                    base->ownerStateIndex)];
            }
            if (baseTexture != nullptr) {
                // BASE_DATA native position is the map-node centre for this
                // overlay. Keep road endpoints on the centre of the base art.
                const SDL_FRect sprite{
                    point.x - 16.0F, point.y - 16.0F, 32.0F, 32.0F
                };
                (void)SDL_RenderTexture(
                    renderer_, baseTexture, nullptr, &sprite);
            } else {
                // Explicit fallback for old/incomplete resource folders.
                switch (base->ownerStateIndex) {
                case 0:
                    (void)SDL_SetRenderDrawColor(renderer_, 219, 92, 83, 255);
                    break;
                case 1:
                    (void)SDL_SetRenderDrawColor(renderer_, 89, 150, 218, 255);
                    break;
                case 2:
                    (void)SDL_SetRenderDrawColor(renderer_, 222, 181, 85, 255);
                    break;
                case 3:
                    (void)SDL_SetRenderDrawColor(renderer_, 165, 121, 206, 255);
                    break;
                default:
                    (void)SDL_SetRenderDrawColor(renderer_, 155, 164, 174, 255);
                    break;
                }
                const SDL_FRect node{
                    point.x - 8.0F, point.y - 8.0F, 16.0F, 16.0F
                };
                (void)SDL_RenderFillRect(renderer_, &node);
            }

            std::int32_t garrisonTotal = 0;
            for (const std::int32_t soldiers : base->soldierCounts) {
                if (soldiers > 0) garrisonTotal += soldiers;
            }
            if (garrisonTotal > 0) {
                SDL_Texture* garrisonTexture = nullptr;
                const bool ownedGarrison =
                    base->ownerStateIndex >= 0 &&
                    base->ownerStateIndex <
                        static_cast<std::int32_t>(infantryTextures_.size());
                if (ownedGarrison) {
                    garrisonTexture = infantryTextures_[
                        static_cast<std::size_t>(base->ownerStateIndex)];
                } else {
                    // Neutral civilians have no separate colour variant in
                    // the staged art; tint the same original infantry shape
                    // grey rather than assigning a fictitious faction.
                    garrisonTexture = infantryTextures_[0];
                    if (garrisonTexture != nullptr) {
                        (void)SDL_SetTextureColorMod(
                            garrisonTexture, 188, 198, 208);
                    }
                }
                if (garrisonTexture != nullptr) {
                    const SDL_FRect garrisonSprite{
                        point.x - 22.0F, point.y + 10.0F, 12.0F, 12.0F
                    };
                    (void)SDL_RenderTexture(
                        renderer_, garrisonTexture, nullptr, &garrisonSprite);
                    if (!ownedGarrison) {
                        (void)SDL_SetTextureColorMod(
                            garrisonTexture, 255, 255, 255);
                    }
                }
                char garrisonLabel[16]{};
                std::snprintf(
                    garrisonLabel, sizeof(garrisonLabel), "%d",
                    garrisonTotal);
                drawText(point.x - 8.0F, point.y + 13.0F, garrisonLabel);
            }

            const bool activeBattle =
                base->battleAttackerStateIndex.has_value() &&
                *base->battleAttackerStateIndex >= 0;
            if (activeBattle) {
                (void)SDL_SetRenderDrawColor(renderer_, 255, 111, 82, 255);
                const SDL_FRect battleRing{
                    point.x - 20.0F, point.y - 20.0F, 40.0F, 40.0F
                };
                (void)SDL_RenderRect(renderer_, &battleRing);
                drawText(point.x + 8.0F, point.y + 7.0F, "B");
            }

            if (static_cast<std::int32_t>(baseIndex) == selectedBase_) {
                (void)SDL_SetRenderDrawColor(renderer_, 255, 255, 255, 255);
                const SDL_FRect highlight{
                    point.x - 19.0F, point.y - 19.0F, 38.0F, 38.0F
                };
                (void)SDL_RenderRect(renderer_, &highlight);
            } else if (static_cast<std::int32_t>(baseIndex) == targetBase_) {
                (void)SDL_SetRenderDrawColor(renderer_, 242, 179, 78, 255);
                const SDL_FRect highlight{
                    point.x - 19.0F, point.y - 19.0F, 38.0F, 38.0F
                };
                (void)SDL_RenderRect(renderer_, &highlight);
            }

            (void)SDL_SetRenderDrawColor(renderer_, 205, 214, 225, 255);
            char label[8]{};
            std::snprintf(label, sizeof(label), "%02zu", baseIndex);
            drawText(point.x + 8.0F, point.y - 5.0F, label);
        }

        drawNativeDirectionArrows(width, height);

        // Render each moving army at GetArmyPoint's actual three-segment
        // path position. This deliberately does not draw a straight source to
        // target interpolation, and skips rows whose native geometry is invalid.
        for (std::size_t armySlot = 0;
             armySlot < game::kNativeArmyDataRecordCount;
             ++armySlot) {
            const game::ArmyRouteState* army = map->armyRoute(armySlot);
            if (army == nullptr ||
                army->ownerStateIndex < 0 ||
                army->movementProgress.rawValue() < 0) {
                continue;
            }
            const game::NativeArmyPointResult position =
                map->nativeArmyPoint(armySlot);
            if (!position) continue;

            switch (army->ownerStateIndex) {
            case 0:
                (void)SDL_SetRenderDrawColor(renderer_, 255, 222, 214, 255);
                break;
            case 1:
                (void)SDL_SetRenderDrawColor(renderer_, 214, 235, 255, 255);
                break;
            case 2:
                (void)SDL_SetRenderDrawColor(renderer_, 255, 239, 196, 255);
                break;
            case 3:
                (void)SDL_SetRenderDrawColor(renderer_, 235, 215, 255, 255);
                break;
            default:
                (void)SDL_SetRenderDrawColor(renderer_, 235, 239, 244, 255);
                break;
            }
            const ScreenPoint point = toScreen(
                position.point.x, position.point.y, width, height);
            SDL_Texture* infantryTexture = nullptr;
            if (army->ownerStateIndex >= 0 &&
                army->ownerStateIndex <
                    static_cast<std::int32_t>(infantryTextures_.size())) {
                infantryTexture = infantryTextures_[static_cast<std::size_t>(
                    army->ownerStateIndex)];
            }
            if (infantryTexture != nullptr) {
                const SDL_FRect sprite{
                    point.x - 10.0F, point.y - 10.0F, 20.0F, 20.0F
                };
                (void)SDL_RenderTexture(
                    renderer_, infantryTexture, nullptr, &sprite);
            } else {
                const SDL_FRect marker{
                    point.x - 6.0F, point.y - 6.0F, 12.0F, 12.0F
                };
                (void)SDL_RenderFillRect(renderer_, &marker);
            }
            if (army->soldierCount > 0) {
                char armyLabel[16]{};
                std::snprintf(
                    armyLabel, sizeof(armyLabel), "%d", army->soldierCount);
                drawText(point.x + 9.0F, point.y + 6.0F, armyLabel);
            }
        }

        // c_hit_001 uses the original cannon_001.png atlas embedded by the
        // SDL3 build. drawYasFrame submits its source crops, signed UV flips
        // and modulation; geometry outlines remain only as a failure fallback.
        if (bombAnimationActive_) {
            bool drewFrameGeometry = false;
            if (bombAnimationNativeSequenceActive_ && bombHitYas_.has_value()) {
                std::vector<resources::YasAnimationDrawOrigin> origins;
                origins.reserve(bombAnimationTargetCount_);
                for (std::size_t targetIndex = 0;
                     targetIndex < bombAnimationTargetCount_; ++targetIndex) {
                    const auto& request = bombAnimationTargets_[targetIndex];
                    origins.push_back({
                        request.position.worldX84,
                        request.position.worldY88
                    });
                }

                const auto animationState = bombAnimationSequence_.snapshot();
                const auto drawPlan = resources::buildYasFrameDrawPlan(
                    *bombHitYas_, animationState.frameIndex, origins);
                drewFrameGeometry = drawYasFrame(
                    drawPlan, 255, 168, 72, width, height);
            }

            // Retain a visible fallback for unavailable YAS clips, invalid
            // frames, or valid empty frames; never clear the Bomb owner early.
            if (!drewFrameGeometry) {
                (void)SDL_SetRenderDrawColor(
                    renderer_, 255, 168, 72, 255);
                for (std::size_t targetIndex = 0;
                     targetIndex < bombAnimationTargetCount_; ++targetIndex) {
                    const auto& request = bombAnimationTargets_[targetIndex];
                    const auto position =
                        map->baseNativePosition(request.targetBaseIndex);
                    if (!position.has_value()) continue;
                    const ScreenPoint point =
                        toScreen(*position, width, height);
                    const SDL_FRect marker{
                        point.x - 16.0F, point.y - 16.0F, 32.0F, 32.0F
                    };
                    (void)SDL_RenderRect(renderer_, &marker);
                }
            }
        }

        // The CannonAnimation's two native position lists remain paired:
        // target/hit consume BASE_DATA target points (+0x268), while shot
        // consumes source points (+0x25C). Preserve the turnEndBombard scan
        // order when expanding each active YAS frame into textured SDL quads.
        if (cannonBombardPresentationActive_) {
            bool drewCannonFrameGeometry = false;
            if (cannonNativeSequenceActive_ &&
                cannonTargetYas_.has_value() &&
                cannonShotYas_.has_value() &&
                cannonHitYas_.has_value()) {
                const auto animation = cannonAnimationSequence_.snapshot();
                const resources::YasAnimationResource* currentYas = nullptr;
                bool useTargetPositions = true;
                switch (animation.phase) {
                case game::NativeCannonAnimationPhase::target:
                    currentYas = &*cannonTargetYas_;
                    useTargetPositions = true;
                    break;
                case game::NativeCannonAnimationPhase::shot:
                    currentYas = &*cannonShotYas_;
                    useTargetPositions = false;
                    break;
                case game::NativeCannonAnimationPhase::hit:
                    currentYas = &*cannonHitYas_;
                    useTargetPositions = true;
                    break;
                case game::NativeCannonAnimationPhase::inactive:
                case game::NativeCannonAnimationPhase::complete:
                    break;
                }

                if (currentYas != nullptr) {
                    std::vector<resources::YasAnimationDrawOrigin> origins;
                    origins.reserve(cannonBombardTargets_.size());
                    for (const auto& targetPair : cannonBombardTargets_) {
                        const std::int32_t baseIndex = useTargetPositions
                            ? targetPair.targetBaseIndex
                            : targetPair.sourceBaseIndex;
                        const auto position =
                            map->baseNativePosition(baseIndex);
                        if (!position.has_value()) continue;
                        origins.push_back({
                            position->worldX84, position->worldY88
                        });
                    }
                    const auto drawPlan = resources::buildYasFrameDrawPlan(
                        *currentYas, animation.frameIndex, origins);
                    drewCannonFrameGeometry = drawYasFrame(
                        drawPlan, 250, 116, 88, width, height);
                }
            }

            (void)SDL_SetRenderDrawColor(renderer_, 250, 116, 88, 255);
            for (const auto& targetPair : cannonBombardTargets_) {
                const auto sourcePosition = map->baseNativePosition(
                    targetPair.sourceBaseIndex);
                const auto targetPosition = map->baseNativePosition(
                    targetPair.targetBaseIndex);
                if (!sourcePosition.has_value() ||
                    !targetPosition.has_value()) {
                    continue;
                }
                const ScreenPoint source = toScreen(
                    *sourcePosition, width, height);
                const ScreenPoint target = toScreen(
                    *targetPosition, width, height);
                (void)SDL_RenderLine(
                    renderer_, source.x, source.y, target.x, target.y);
                if (!drewCannonFrameGeometry) {
                    const SDL_FRect ring{
                        target.x - 15.0F, target.y - 15.0F, 30.0F, 30.0F
                    };
                    (void)SDL_RenderRect(renderer_, &ring);
                }
                char cannonLabel[16]{};
                std::snprintf(
                    cannonLabel, sizeof(cannonLabel), "C:%02d",
                    targetPair.sourceBaseIndex);
                drawText(target.x + 16.0F, target.y - 6.0F, cannonLabel);
            }
        }

        if (lavaCannonEffectVisible_) {
            const ScreenPoint shot = toScreen(
                lavaCannonShotPosition_.x,
                lavaCannonShotPosition_.y,
                width, height);
            const ScreenPoint hit = toScreen(
                lavaCannonHitPosition_.x,
                lavaCannonHitPosition_.y,
                width, height);

            bool drewLavaYasFrame = false;
            if (lavaCannonNativeSequenceActive_ &&
                lavaCannonShotYas_.has_value() &&
                lavaCannonHitYas_.has_value()) {
                const auto animation =
                    lavaCannonAnimationSequence_.snapshot();
                const resources::YasAnimationResource* currentYas = nullptr;
                game::NativeLavaCannonPoint animationPosition{};
                switch (animation.phase) {
                case game::NativeLavaCannonPhase::shot:
                    currentYas = &*lavaCannonShotYas_;
                    animationPosition = animation.shotPosition;
                    break;
                case game::NativeLavaCannonPhase::hit:
                    currentYas = &*lavaCannonHitYas_;
                    animationPosition = animation.hitPosition;
                    break;
                case game::NativeLavaCannonPhase::inactive:
                case game::NativeLavaCannonPhase::complete:
                    break;
                }
                if (currentYas != nullptr) {
                    const std::vector<resources::YasAnimationDrawOrigin>
                        origins{{animationPosition.x, animationPosition.y}};
                    const auto drawPlan = resources::buildYasFrameDrawPlan(
                        *currentYas, animation.frameIndex, origins);
                    drewLavaYasFrame = drawYasFrame(
                        drawPlan, 246, 184, 96, width, height);
                }
            }

            // Keep the native position cue only when the YAS frame or its
            // embedded cannon atlas cannot be submitted by the SDL renderer.
            if (!drewLavaYasFrame) {
                (void)SDL_SetRenderDrawColor(renderer_, 246, 184, 96, 255);
                (void)SDL_RenderLine(
                    renderer_, shot.x, shot.y, hit.x, hit.y);
                const SDL_FRect shotMarker{
                    shot.x - 12.0F, shot.y - 12.0F, 24.0F, 24.0F
                };
                const SDL_FRect hitMarker{
                    hit.x - 16.0F, hit.y - 16.0F, 32.0F, 32.0F
                };
                (void)SDL_RenderRect(renderer_, &shotMarker);
                (void)SDL_RenderRect(renderer_, &hitMarker);
            }
            drawText(hit.x + 18.0F, hit.y - 8.0F, "Lava Cannon");
        }

        // Game::UseItem's generic ItemEffect renders one YAS frame at
        // every native position using its category selector and mode 1.
        const auto generic = genericItemEffectAnimation_.snapshot();
        const resources::YasAnimationResource* genericResource = nullptr;
        switch (activeNativeItemEffectSelector_) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
        case 8:
        case 9:
            genericResource = nativeItemUseYas_[
                static_cast<std::size_t>(activeNativeItemEffectSelector_)].has_value()
                ? &*nativeItemUseYas_[
                    static_cast<std::size_t>(activeNativeItemEffectSelector_)]
                : nullptr;
            break;
        default:
            break;
        }
        if (genericResource != nullptr && generic.active) {
            const auto plan = resources::buildYasFrameDrawPlan(
                *genericResource, generic.frameIndex, generic.origins);
            (void)drawYasFrame(plan, 255, 255, 255, width, height);
        }

        // ItemEffect::drawHold / drawShield submit one YAS frame at
        // every position in their native vector, sharing one cursor per effect.
        if (nativeHoldYas_.has_value()) {
            const auto hold = holdItemEffectAnimation_.snapshot();
            if (hold.active) {
                const auto plan = resources::buildYasFrameDrawPlan(
                    *nativeHoldYas_, hold.frameIndex, hold.origins);
                (void)drawYasFrame(plan, 255, 255, 255, width, height);
            }
        }
        if (nativeShieldYas_.has_value()) {
            const auto shield = shieldItemEffectAnimation_.snapshot();
            if (shield.active) {
                const auto plan = resources::buildYasFrameDrawPlan(
                    *nativeShieldYas_, shield.frameIndex, shield.origins);
                (void)drawYasFrame(plan, 255, 255, 255, width, height);
            }
        }

        if (teleporterEffectVisible_ &&
            teleporterEffectSourceBase_ >= 0 &&
            teleporterEffectDestinationBase_ >= 0) {
            const auto sourcePosition =
                map->baseNativePosition(teleporterEffectSourceBase_);
            const auto destinationPosition =
                map->baseNativePosition(teleporterEffectDestinationBase_);
            if (sourcePosition.has_value() &&
                destinationPosition.has_value()) {
                const ScreenPoint source =
                    toScreen(*sourcePosition, width, height);
                const ScreenPoint destination =
                    toScreen(*destinationPosition, width, height);
                float markerX = source.x;
                float markerY = source.y;
                float progress = 0.0F;
                bool drewTeleporterFrameGeometry = false;
                if (teleporterNativeSequenceActive_) {
                    const auto animation =
                        teleporterAnimationSequence_.snapshot();
                    const ScreenPoint marker = toScreen(
                        animation.armyEffectPosition.x + 32.0F,
                        animation.armyEffectPosition.y + 32.0F,
                        width, height);
                    markerX = marker.x;
                    markerY = marker.y;
                    progress = animation.movementProgress;

                    const resources::YasAnimationResource* currentYas = nullptr;
                    switch (animation.phase) {
                    case game::NativeTeleporterPhase::inbound:
                        if (teleporterInboundYas_.has_value()) {
                            currentYas = &*teleporterInboundYas_;
                        }
                        break;
                    case game::NativeTeleporterPhase::moving:
                        if (teleporterMoveYas_.has_value()) {
                            currentYas = &*teleporterMoveYas_;
                        }
                        break;
                    case game::NativeTeleporterPhase::outbound:
                        if (teleporterOutboundYas_.has_value()) {
                            currentYas = &*teleporterOutboundYas_;
                        }
                        break;
                    case game::NativeTeleporterPhase::inactive:
                    case game::NativeTeleporterPhase::complete:
                        break;
                    }

                    if (currentYas != nullptr) {
                        const std::vector<resources::YasAnimationDrawOrigin>
                            origins{{
                                animation.animationPosition.x,
                                animation.animationPosition.y
                            }};
                        const auto drawPlan = resources::buildYasFrameDrawPlan(
                            *currentYas, animation.frameIndex, origins);
                        drewTeleporterFrameGeometry = drawYasFrame(
                            drawPlan, 112, 218, 241, width, height);
                    }
                } else {
                    const std::uint64_t now = SDL_GetTicks();
                    const std::uint64_t duration =
                        teleporterEffectEndMs_ > teleporterEffectStartMs_
                            ? teleporterEffectEndMs_ - teleporterEffectStartMs_
                            : 1u;
                    progress = static_cast<float>(
                        std::min(now > teleporterEffectStartMs_
                                ? now - teleporterEffectStartMs_ : 0u,
                            duration)) / static_cast<float>(duration);
                    markerX =
                        source.x + (destination.x - source.x) * progress;
                    markerY =
                        source.y + (destination.y - source.y) * progress;
                }
                (void)SDL_SetRenderDrawColor(renderer_, 112, 218, 241, 255);
                (void)SDL_RenderLine(
                    renderer_, source.x, source.y,
                    destination.x, destination.y);
                if (!drewTeleporterFrameGeometry) {
                    const SDL_FRect marker{
                        markerX - 7.0F, markerY - 7.0F, 14.0F, 14.0F
                    };
                    (void)SDL_RenderRect(renderer_, &marker);
                }
                char teleporterLabel[24]{};
                std::snprintf(
                    teleporterLabel, sizeof(teleporterLabel), "T:%d",
                    teleporterEffectSoldierAmount_);
                drawText(markerX + 9.0F, markerY - 6.0F, teleporterLabel);
            }
        }

        drawCursorEffectMarkers(width, height);

        (void)SDL_SetRenderDrawColor(renderer_, 238, 242, 247, 255);
        if (!messageVisible_) {
            drawText(18.0F, 14.0F, "Hills and Rivers Remain - Free Map");
            drawText(18.0F, 29.0F,
                automaticBattlesEnabled_
                    ? "Tap base / direction arrow   Up/Down: soldiers   Enter: send   U: inventory   F: auto battles ON (1s)   R/C: battle controls   1-4: AI state   ESC: cancel"
                    : "Tap base / direction arrow   Up/Down: soldiers   Enter: send   U: inventory   F: auto battles OFF   R: battle round   C: settle   1-4: AI state   ESC: cancel");
        }

        char selection[256]{};
        if (selectedBase_ < 0) {
            std::snprintf(selection, sizeof(selection),
                          "Select a base owned by the active state to start a Sally send.");
        } else if (baseHasActiveBattle(selectedBase_)) {
            const auto* battleBase =
                map->baseRuntime().base(selectedBase_);
            const std::int32_t attacker =
                *battleBase->battleAttackerStateIndex;
            const std::int32_t defender = battleBase->ownerStateIndex;
            const auto attackerSoldiers =
                map->baseSoldierSlot(selectedBase_, attacker);
            const auto defenderSoldiers =
                map->baseSoldierSlot(selectedBase_, defender);
            std::snprintf(selection, sizeof(selection),
                          "BATTLE %d | attacker state %d: %d | defender state %d: %d",
                          selectedBase_, attacker,
                          attackerSoldiers.value_or(-1), defender,
                          defenderSoldiers.value_or(-1));
        } else if (targetBase_ < 0) {
            std::snprintf(selection, sizeof(selection),
                          "Source %d. Select a connected target.", selectedBase_);
        } else if (routePreviewDirection_ >= 0) {
            const auto garrison = map->baseSoldierSlot(
                selectedBase_,
                runtime_ != nullptr &&
                    runtime_->state().activeStateIndexA7E8.has_value()
                    ? *runtime_->state().activeStateIndexA7E8 : -1);
            const auto pool = map->baseDispatchPool(
                selectedBase_,
                runtime_ != nullptr &&
                    runtime_->state().activeStateIndexA7E8.has_value()
                    ? *runtime_->state().activeStateIndexA7E8 : -1);
            std::snprintf(selection, sizeof(selection),
                          "Route %d -> %d dir %d | selected %d | garrison %d | dispatch %d",
                          selectedBase_, targetBase_, routePreviewDirection_,
                          selectedSoldierCount_,
                          garrison.value_or(-1), pool.value_or(-1));
        } else {
            std::snprintf(selection, sizeof(selection),
                          "No direct road: %d -> %d.",
                          selectedBase_, targetBase_);
        }
        drawText(18.0F, static_cast<float>(height) - 42.0F, selection);
        if (!lastCapturePopupText_.empty()) {
            drawText(18.0F, static_cast<float>(height) - 76.0F,
                lastCapturePopupText_);
        }
        if (pendingBattleSettlementBase_ == selectedBase_ &&
            selectedBase_ >= 0) {
            drawText(18.0F, static_cast<float>(height) - 58.0F,
                "SETTLEMENT PENDING - battle progression is paused");
        }
        drawText(18.0F, static_cast<float>(height) - 24.0F, statusText_);

        drawEventTextPanel(width, height);
        drawItemGetPanel(width, height);
        drawItemUseMenu(width, height);
        drawItemUsedPresentation(width, height);
        drawTeleporterSelectionPanel(width, height);
        if (participantSetupVisible_) {
            drawParticipantSetup(width, height);
        }
        drawAudioSettingsPanel(width, height);
        drawWarInfoPanel(width, height);
        drawScriptYesNoPanel(width, height);
        if (stageConfigVisible_) {
            drawStageConfigPanel(width, height);
        }
        if (gameEndScreenVisible_) {
            drawGameEndPanel(width, height);
        }
        (void)SDL_RenderPresent(renderer_);
    }

    void drawGameEndPanel(int width, int height) {
        if (renderer_ == nullptr) return;
        const float screenWidth = static_cast<float>(std::max(1, width));
        const float screenHeight = static_cast<float>(std::max(1, height));
        const SDL_FRect dimmer{0.0F, 0.0F, screenWidth, screenHeight};
        (void)SDL_SetRenderDrawColor(renderer_, 2, 5, 10, 205);
        (void)SDL_RenderFillRect(renderer_, &dimmer);

        const float panelWidth = std::min(520.0F,
            std::max(260.0F, screenWidth - 36.0F));
        const float panelHeight = 252.0F;
        const SDL_FRect panel{
            (screenWidth - panelWidth) * 0.5F,
            (screenHeight - panelHeight) * 0.5F,
            panelWidth, panelHeight
        };
        (void)SDL_SetRenderDrawColor(renderer_, 10, 17, 28, 255);
        (void)SDL_RenderFillRect(renderer_, &panel);
        (void)SDL_SetRenderDrawColor(renderer_, 134, 181, 207, 255);
        (void)SDL_RenderRect(renderer_, &panel);
        (void)SDL_SetRenderDrawColor(renderer_, 240, 244, 249, 255);
        drawText(panel.x + 24.0F, panel.y + 24.0F,
            gameEndScreenCampaignComplete_ ? "CONGRATULATIONS" :
                (gameEndScreenVictory_ ? "RESULT" : "GAME OVER"));
        drawText(panel.x + 24.0F, panel.y + 72.0F,
            "Winner selector: " + std::to_string(gameEndWinnerStateIndex_));
        drawText(panel.x + 24.0F, panel.y + 102.0F,
            "Active State: " + std::to_string(gameEndActiveStateIndex_ + 1));
        if (gameEndScreenVictory_) {
            if (gameEndResultMinutes_.has_value() &&
                gameEndResultSeconds_.has_value()) {
                char resultTime[48]{};
                std::snprintf(resultTime, sizeof(resultTime),
                    "Time: %d:%02d",
                    *gameEndResultMinutes_, *gameEndResultSeconds_);
                drawText(panel.x + 24.0F, panel.y + 116.0F, resultTime);
            } else {
                drawText(panel.x + 24.0F, panel.y + 116.0F,
                    "Time: unavailable (Game +0xA7FC is unknown)");
            }
            if (gameEndTimePoint_.has_value() ||
                gameEndSoldierPoint_.has_value()) {
                drawText(panel.x + 24.0F, panel.y + 146.0F,
                    "Time pts: " +
                    (gameEndTimePoint_.has_value()
                        ? std::to_string(*gameEndTimePoint_) : "unavailable") +
                    " | Soldier pts: " +
                    (gameEndSoldierPoint_.has_value()
                        ? std::to_string(*gameEndSoldierPoint_) : "unavailable"));
            } else {
                drawText(panel.x + 24.0F, panel.y + 146.0F,
                    "Component points unavailable: native inputs are missing.");
            }
            if (gameEndCombinedTotal_.has_value() &&
                gameEndResultTier_.has_value()) {
                drawText(panel.x + 24.0F, panel.y + 176.0F,
                    "Total: " + std::to_string(*gameEndCombinedTotal_) +
                    " | Tier: " + std::to_string(*gameEndResultTier_));
            } else {
                drawText(panel.x + 24.0F, panel.y + 176.0F,
                    "Total and tier unavailable: both native inputs are required.");
            }
        } else {
            drawText(panel.x + 24.0F, panel.y + 124.0F,
                "The active state did not match the winner selector.");
        }
        drawText(panel.x + 24.0F, panel.y + 192.0F,
            "Original Result/GameOver artwork is not yet ported.");
        const char* acknowledgementText = "Enter / Space / tap — close game";
        if (storyMode_) {
            acknowledgementText = gameEndScreenCampaignComplete_
                ? "Enter / Space / tap — finish campaign"
                : (gameEndScreenVictory_
                    ? (runtime_ != nullptr &&
                       runtime_->state().mapIndexA7E0.value_or(-1) ==
                           static_cast<std::int32_t>(resources::kStoryStageCount - 1u)
                        ? "Enter / Space / tap — show ending"
                        : "Enter / Space / tap — next Story stage")
                    : "Enter / Space / tap — exit Story");
        }
        drawText(panel.x + 24.0F, panel.y + 218.0F,
            acknowledgementText);
    }

    void drawWarInfoPanel(int width, int height) {
        const bool tutorialVisible = !tutorialMessageText_.empty();
        const std::string& visibleText =
            tutorialVisible ? tutorialMessageText_ : warInfoText_;
        if (renderer_ == nullptr || visibleText.empty() || selectVisible_) return;
        const float screenWidth = static_cast<float>(std::max(1, width));
        const float panelWidth = std::min(
            340.0F, std::max(160.0F, screenWidth - 36.0F));
        constexpr float panelHeight = 104.0F;
        const SDL_FRect panel{
            std::max(18.0F, screenWidth - panelWidth - 18.0F),
            52.0F, panelWidth, panelHeight
        };
        (void)SDL_SetRenderDrawColor(renderer_, 10, 17, 26, 226);
        (void)SDL_RenderFillRect(renderer_, &panel);
        (void)SDL_SetRenderDrawColor(renderer_, 92, 142, 168, 255);
        (void)SDL_RenderRect(renderer_, &panel);
        (void)SDL_SetRenderDrawColor(renderer_, 236, 242, 247, 255);
        if (!tutorialVisible) {
            drawText(panel.x + 14.0F, panel.y + 12.0F, "Win requirements");
        }
        (void)drawWrappedText(
            visibleText, panel.x + 14.0F, panel.y + 34.0F,
            panel.w - 28.0F, 4u);
    }

    void drawScriptYesNoPanel(int width, int height) {
        if (renderer_ == nullptr || !selectVisible_) return;

        const SDL_FRect panel = scriptYesNoPanelRect(width, height);
        const auto buttons = scriptYesNoButtonRects(width, height);
        (void)SDL_SetRenderDrawColor(renderer_, 8, 13, 23, 250);
        (void)SDL_RenderFillRect(renderer_, &panel);
        (void)SDL_SetRenderDrawColor(renderer_, 112, 218, 241, 255);
        (void)SDL_RenderRect(renderer_, &panel);
        (void)SDL_SetRenderDrawColor(renderer_, 238, 242, 247, 255);
        drawText(panel.x + 18.0F, panel.y + 16.0F, "Script choice");
        drawText(
            panel.x + 18.0F, panel.y + 42.0F,
            "Choose a branch to continue. Arrow keys move; Enter confirms.");

        for (std::size_t i = 0; i < buttons.size(); ++i) {
            const SDL_FRect& button = buttons[i];
            if (static_cast<std::int32_t>(i) == selectedScriptChoiceIndex_) {
                (void)SDL_SetRenderDrawColor(renderer_, 34, 91, 124, 255);
            } else {
                (void)SDL_SetRenderDrawColor(renderer_, 35, 44, 58, 255);
            }
            (void)SDL_RenderFillRect(renderer_, &button);
            (void)SDL_SetRenderDrawColor(renderer_, 112, 218, 241, 255);
            (void)SDL_RenderRect(renderer_, &button);
            (void)SDL_SetRenderDrawColor(renderer_, 238, 242, 247, 255);
            const std::string label = "Choice " +
                std::to_string(i + 1u) + "  [" +
                std::to_string(i + 1u) + "]";
            drawText(button.x + 16.0F, button.y + 12.0F, label);
        }
        if (pendingScriptChoiceIndex_.has_value()) {
            drawText(
                panel.x + 18.0F, panel.y + 72.0F,
                "Applying selected branch...");
        }
    }

    void drawCursorEffectMarkers(int width, int height) {
        const auto* map = mapRuntime();
        if (map == nullptr || !cursorEffectWaitActive_ ||
            !cursorEffectBlinkVisible_ ||
            cursorEffectMarkerBaseIndices_.empty()) {
            return;
        }

        const auto tile =
            game::nativeBaseCursorEffectTileForSubtype(cursorEffectSubtype_);
        const auto atlasIndex = yasAtlasImageIndex("base_flash.png");
        if (tile.has_value() && atlasIndex.has_value() &&
            yasAtlasTextures_[*atlasIndex] != nullptr) {
            SDL_Texture* texture = yasAtlasTextures_[*atlasIndex];
            const SDL_FRect source{
                static_cast<float>(tile->sourceX),
                static_cast<float>(tile->sourceY),
                static_cast<float>(tile->width),
                static_cast<float>(tile->height)
            };
            for (const std::int32_t baseIndex : cursorEffectMarkerBaseIndices_) {
                const auto position = map->baseNativePosition(baseIndex);
                if (!position.has_value()) continue;

                // Native Script::effectScript pushes BASE_DATA +0x84/+0x88
                // directly into Script+0x76C. drawBaseCursorEffect uses each
                // point as the top-left of a 128x128 destination quad; unlike
                // base-selection markers, it must not add the base-center
                // (+32,+32) offset.
                const ScreenPoint topLeft = toScreen(
                    position->worldX84, position->worldY88, width, height);
                const ScreenPoint bottomRight = toScreen(
                    position->worldX84 + static_cast<float>(tile->width),
                    position->worldY88 + static_cast<float>(tile->height),
                    width, height);
                const SDL_FRect destination{
                    topLeft.x, topLeft.y,
                    bottomRight.x - topLeft.x,
                    bottomRight.y - topLeft.y
                };
                if (destination.w > 0.0F && destination.h > 0.0F) {
                    (void)SDL_RenderTexture(
                        renderer_, texture, &source, &destination);
                }
            }
            return;
        }

        // If the exact CgBI atlas cannot be uploaded, keep a world-space
        // 128x128 marker at the native BASE_DATA cell origin.
        (void)SDL_SetRenderDrawColor(renderer_, 250, 225, 125, 255);
        for (const std::int32_t baseIndex : cursorEffectMarkerBaseIndices_) {
            const auto position = map->baseNativePosition(baseIndex);
            if (!position.has_value()) continue;
            const ScreenPoint topLeft = toScreen(
                position->worldX84, position->worldY88, width, height);
            const ScreenPoint bottomRight = toScreen(
                position->worldX84 + 128.0F,
                position->worldY88 + 128.0F,
                width, height);
            const SDL_FRect fallback{
                topLeft.x, topLeft.y,
                bottomRight.x - topLeft.x,
                bottomRight.y - topLeft.y
            };
            (void)SDL_RenderRect(renderer_, &fallback);
        }
    }

    void drawTeleporterSelectionPanel(int width, int height) {
        if (renderer_ == nullptr ||
            (!teleporterPromptVisible_ &&
             !teleporterDestinationSelectionVisible_)) {
            return;
        }

        constexpr float panelWidth = 480.0F;
        constexpr float panelHeight = 118.0F;
        const SDL_FRect panel{
            (static_cast<float>(width) - panelWidth) * 0.5F,
            std::max(28.0F,
                (static_cast<float>(height) - panelHeight) * 0.5F),
            panelWidth, panelHeight
        };
        (void)SDL_SetRenderDrawColor(renderer_, 8, 13, 23, 248);
        (void)SDL_RenderFillRect(renderer_, &panel);
        (void)SDL_SetRenderDrawColor(renderer_, 112, 218, 241, 255);
        (void)SDL_RenderRect(renderer_, &panel);
        (void)SDL_SetRenderDrawColor(renderer_, 238, 242, 247, 255);

        if (teleporterPromptVisible_) {
            drawText(panel.x + 18.0F, panel.y + 16.0F,
                teleporterPromptReturnsToMap_
                    ? "Teleporter needs an active Sally send"
                    : "Teleporter prompt - active Sally army is ready");
            drawWrappedText(
                teleporterPromptReturnsToMap_
                    ? "Dismiss this prompt with Enter, Space or a tap. "
                      "The item stays in inventory; no destination is selected."
                    : "Dismiss this prompt with Enter, Space or a tap. "
                      "The next tap selects the destination base.",
                panel.x + 18.0F, panel.y + 43.0F, panel.w - 36.0F, 2u);
        } else {
            drawText(panel.x + 18.0F, panel.y + 16.0F,
                "Choose Teleporter destination");
            drawWrappedText(
                "Tap an occupied friendly base or an eligible neutral base. "
                "Other factions and bases already in a neutral battle are rejected.",
                panel.x + 18.0F, panel.y + 43.0F, panel.w - 36.0F, 2u);
        }
    }

    [[nodiscard]] static SDL_FRect itemFullMessagePanelRect(
        int width, int height) noexcept {
        const float panelWidth = std::min(
            500.0F, std::max(220.0F, static_cast<float>(width) - 28.0F));
        constexpr float panelHeight = 158.0F;
        return SDL_FRect{
            (static_cast<float>(width) - panelWidth) * 0.5F,
            std::max(12.0F,
                (static_cast<float>(height) - panelHeight) * 0.5F),
            panelWidth, panelHeight
        };
    }

    [[nodiscard]] static SDL_FRect itemReplacementPanelRect(
        int width, int height) noexcept {
        const float panelWidth = std::min(
            580.0F, std::max(250.0F, static_cast<float>(width) - 24.0F));
        constexpr float panelHeight = 300.0F;
        return SDL_FRect{
            (static_cast<float>(width) - panelWidth) * 0.5F,
            std::max(8.0F,
                (static_cast<float>(height) - panelHeight) * 0.5F),
            panelWidth, panelHeight
        };
    }

    [[nodiscard]] static std::array<SDL_FRect, 5>
    itemReplacementSlotRects(int width, int height) noexcept {
        const SDL_FRect panel = itemReplacementPanelRect(width, height);
        std::array<SDL_FRect, 5> rows{};
        for (std::size_t slot = 0; slot < rows.size(); ++slot) {
            rows[slot] = SDL_FRect{
                panel.x + 18.0F,
                panel.y + 82.0F + static_cast<float>(slot) * 31.0F,
                panel.w - 36.0F,
                27.0F
            };
        }
        return rows;
    }

    [[nodiscard]] static SDL_FRect itemReplacementActionRect(
        int width, int height, bool confirm) noexcept {
        const SDL_FRect panel = itemReplacementPanelRect(width, height);
        constexpr float buttonWidth = 150.0F;
        constexpr float buttonHeight = 32.0F;
        return SDL_FRect{
            confirm
                ? panel.x + panel.w - buttonWidth - 18.0F
                : panel.x + 18.0F,
            panel.y + panel.h - buttonHeight - 12.0F,
            buttonWidth, buttonHeight
        };
    }

    [[nodiscard]] bool beginItemReplacement() {
        if (runtime_ == nullptr || itemGetInventoryStateIndex_ < 0 ||
            itemGetRewardItemId_ < 0) {
            statusText_ =
                "Native ReplaceItem cannot open: reward owner or item ID is unavailable.";
            // Keep the FullItemMessage on screen when its source inventory
            // is unavailable; hiding it would silently discard the pending
            // reward. A later input may retry once the projection is restored.
            return false;
        }

        const auto inventory =
            runtime_->mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
        if (!inventory.has_value() ||
            itemGetInventoryStateIndex_ >=
                static_cast<std::int32_t>(game::kStateCount)) {
            statusText_ =
                "Native ReplaceItem cannot open: the owner's inventory is unavailable.";
            // Keep the full-inventory warning and pending reward visible.
            // A missing projection is a retryable presentation failure.
            return false;
        }

        const auto& row =
            (*inventory)[static_cast<std::size_t>(itemGetInventoryStateIndex_)];
        for (std::size_t slot = 0; slot < row.size(); ++slot) {
            if (row[slot] < 0) {
                statusText_ =
                    "Native ReplaceItem refused: the active inventory is not full.";
                // Do not discard the pending full-inventory reward if the
                // imported inventory is inconsistent with Game +0xA880.
                return false;
            }
            const auto localized = itemLocalization_.lookup(row[slot]);
            if (localized.name.has_value()) {
                itemReplaceSlotLabels_[slot] = std::string(
                    localized.name->data(), localized.name->size());
            } else {
                itemReplaceSlotLabels_[slot] =
                    "Item ID " + std::to_string(row[slot]);
            }
        }

        const auto reward = itemLocalization_.lookup(itemGetRewardItemId_);
        itemReplaceRewardLabel_ = reward.name.has_value()
            ? std::string(reward.name->data(), reward.name->size())
            : "Item ID " + std::to_string(itemGetRewardItemId_);
        itemReplaceSelectedSlot_ = 0;
        itemFullMessageVisible_ = false;
        itemReplacementVisible_ = true;
        statusText_ =
            "Inventory full. Choose one of the five raw STATE_DATA slots to replace.";
        return true;
    }

    void finishItemReplacement(bool cancel) {
        if (!itemReplacementVisible_) return;
        if (cancel) {
            itemReplacementVisible_ = false;
            itemGetInventoryFull_ = false;
            statusText_ =
                "Item replacement cancelled; the existing five-item inventory is unchanged.";
            if (itemGetSendStateDataRequested_) {
                statusText_ +=
                    " Native sendStateData is not connected in the offline viewer.";
            }
            return;
        }

        if (runtime_ == nullptr) {
            statusText_ =
                "Native ReplaceItem could not commit: Game runtime is unavailable.";
            return;
        }
        const auto replaced = game::replaceNativeItemDropInventorySlot(
            runtime_->mapRuntime().stateDataRuntime(),
            itemGetInventoryStateIndex_,
            static_cast<std::size_t>(itemReplaceSelectedSlot_),
            itemGetRewardItemId_);
        if (!replaced) {
            statusText_ =
                "Native ReplaceItem rejected the selected raw slot (status " +
                std::to_string(static_cast<int>(replaced.status)) + ").";
            return;
        }

        itemReplacementVisible_ = false;
        itemGetInventoryFull_ = false;
        statusText_ =
            "Replaced " + itemReplaceSlotLabels_[
                static_cast<std::size_t>(itemReplaceSelectedSlot_)] +
            " with " + itemReplaceRewardLabel_ + ".";
        if (itemGetSendStateDataRequested_) {
            statusText_ +=
                " Local inventory updated; native sendStateData is not connected in the offline viewer.";
        }
    }

    void handleItemReplacementEvent(const PlatformEvent& event) {
        if (event.type == PlatformEventType::key_down) {
            if (event.repeat) return;
            if (event.code == SDLK_ESCAPE || event.code == SDLK_BACKSPACE) {
                finishItemReplacement(true);
            } else if (event.code == SDLK_UP || event.code == SDLK_LEFT) {
                itemReplaceSelectedSlot_ =
                    (itemReplaceSelectedSlot_ +
                     static_cast<std::int32_t>(game::kItemInventorySlotCount) - 1) %
                    static_cast<std::int32_t>(game::kItemInventorySlotCount);
            } else if (event.code == SDLK_DOWN || event.code == SDLK_RIGHT) {
                itemReplaceSelectedSlot_ =
                    (itemReplaceSelectedSlot_ + 1) %
                    static_cast<std::int32_t>(game::kItemInventorySlotCount);
            } else if (event.code == SDLK_RETURN ||
                       event.code == SDLK_KP_ENTER ||
                       event.code == SDLK_SPACE) {
                finishItemReplacement(false);
            } else if (event.code >= SDLK_1 && event.code <= SDLK_5) {
                itemReplaceSelectedSlot_ =
                    static_cast<std::int32_t>(event.code - SDLK_1);
            }
            return;
        }

        const bool mouse = event.type == PlatformEventType::mouse_button_down &&
            event.code == SDL_BUTTON_LEFT;
        const bool touch = event.type == PlatformEventType::touch_down;
        if (!mouse && !touch) return;
        int width = 0;
        int height = 0;
        if (renderer_ == nullptr ||
            !SDL_GetRenderOutputSize(renderer_, &width, &height)) {
            return;
        }
        const float x = touch
            ? event.x * static_cast<float>(width) : event.x;
        const float y = touch
            ? event.y * static_cast<float>(height) : event.y;
        const auto rows = itemReplacementSlotRects(width, height);
        for (std::size_t slot = 0; slot < rows.size(); ++slot) {
            const SDL_FRect& rect = rows[slot];
            if (x >= rect.x && x < rect.x + rect.w &&
                y >= rect.y && y < rect.y + rect.h) {
                itemReplaceSelectedSlot_ = static_cast<std::int32_t>(slot);
                return;
            }
        }

        const SDL_FRect confirm =
            itemReplacementActionRect(width, height, true);
        if (x >= confirm.x && x < confirm.x + confirm.w &&
            y >= confirm.y && y < confirm.y + confirm.h) {
            finishItemReplacement(false);
            return;
        }
        const SDL_FRect cancel =
            itemReplacementActionRect(width, height, false);
        if (x >= cancel.x && x < cancel.x + cancel.w &&
            y >= cancel.y && y < cancel.y + cancel.h) {
            finishItemReplacement(true);
        }
    }

    void drawItemGetPanel(int width, int height) {
        if (renderer_ == nullptr) return;
        if (itemGetVisible_) {
            constexpr float panelWidth = 390.0F;
            constexpr float panelHeight = 144.0F;
            const SDL_FRect panel{
                std::max(16.0F, static_cast<float>(width) - panelWidth - 24.0F),
                66.0F,
                std::min(panelWidth, std::max(
                    180.0F, static_cast<float>(width) - 48.0F)),
                panelHeight
            };
            (void)SDL_SetRenderDrawColor(renderer_, 8, 11, 18, 245);
            (void)SDL_RenderFillRect(renderer_, &panel);
            (void)SDL_SetRenderDrawColor(renderer_, 229, 194, 112, 255);
            (void)SDL_RenderRect(renderer_, &panel);
            const float left = panel.x + 16.0F;
            (void)SDL_SetRenderDrawColor(renderer_, 238, 242, 247, 255);
            drawText(
                left, panel.y + 14.0F,
                itemGetInventoryFull_ ? "Item reward" : "Item acquired");
            drawWrappedText(itemGetName_, left, panel.y + 36.0F,
                            panel.w - 32.0F, 2u);
            float nextY = panel.y + 68.0F;
            if (itemGetDescription_.has_value()) {
                drawWrappedText(*itemGetDescription_, left, nextY,
                                panel.w - 32.0F, 2u);
            } else if (itemGetDescriptionOmittedForNativeMacro_) {
                drawText(left, nextY,
                    "Effect parameters require native ItemGet macros.");
            }
            drawText(left, panel.y + panel.h - 18.0F,
                "Click / Enter / Escape: close");
            return;
        }

        if (itemFullMessageVisible_) {
            const SDL_FRect panel =
                itemFullMessagePanelRect(width, height);
            (void)SDL_SetRenderDrawColor(renderer_, 8, 11, 18, 248);
            (void)SDL_RenderFillRect(renderer_, &panel);
            (void)SDL_SetRenderDrawColor(renderer_, 235, 174, 104, 255);
            (void)SDL_RenderRect(renderer_, &panel);
            (void)SDL_SetRenderDrawColor(renderer_, 238, 242, 247, 255);
            drawText(panel.x + 18.0F, panel.y + 20.0F, "Inventory full");
            drawWrappedText(
                "All five inventory slots are occupied. Replace one item to receive " +
                    itemReplaceRewardLabel_ + ".",
                panel.x + 18.0F, panel.y + 56.0F,
                panel.w - 36.0F, 3u);
            drawText(panel.x + 18.0F, panel.y + panel.h - 22.0F,
                "Click / Enter: choose an item to replace");
            return;
        }

        if (itemReplacementVisible_) {
            const SDL_FRect panel =
                itemReplacementPanelRect(width, height);
            const auto rows = itemReplacementSlotRects(width, height);
            const SDL_FRect cancel =
                itemReplacementActionRect(width, height, false);
            const SDL_FRect confirm =
                itemReplacementActionRect(width, height, true);
            (void)SDL_SetRenderDrawColor(renderer_, 8, 11, 18, 250);
            (void)SDL_RenderFillRect(renderer_, &panel);
            (void)SDL_SetRenderDrawColor(renderer_, 112, 218, 241, 255);
            (void)SDL_RenderRect(renderer_, &panel);
            (void)SDL_SetRenderDrawColor(renderer_, 238, 242, 247, 255);
            drawText(panel.x + 18.0F, panel.y + 17.0F,
                "Replace one inventory item");
            drawWrappedText(
                "New reward: " + itemReplaceRewardLabel_,
                panel.x + 18.0F, panel.y + 43.0F, panel.w - 36.0F, 1u);
            for (std::size_t slot = 0; slot < rows.size(); ++slot) {
                const SDL_FRect& rect = rows[slot];
                (void)SDL_SetRenderDrawColor(
                    renderer_,
                    static_cast<std::int32_t>(slot) == itemReplaceSelectedSlot_
                        ? 42 : 28,
                    static_cast<std::int32_t>(slot) == itemReplaceSelectedSlot_
                        ? 86 : 42,
                    static_cast<std::int32_t>(slot) == itemReplaceSelectedSlot_
                        ? 112 : 58,
                    255);
                (void)SDL_RenderFillRect(renderer_, &rect);
                (void)SDL_SetRenderDrawColor(renderer_, 112, 218, 241, 255);
                (void)SDL_RenderRect(renderer_, &rect);
                (void)SDL_SetRenderDrawColor(renderer_, 238, 242, 247, 255);
                drawText(rect.x + 10.0F, rect.y + 6.0F,
                    std::to_string(slot + 1u) + ". " +
                        itemReplaceSlotLabels_[slot]);
            }
            (void)SDL_SetRenderDrawColor(renderer_, 35, 44, 58, 255);
            (void)SDL_RenderFillRect(renderer_, &cancel);
            (void)SDL_RenderFillRect(renderer_, &confirm);
            (void)SDL_SetRenderDrawColor(renderer_, 112, 218, 241, 255);
            (void)SDL_RenderRect(renderer_, &cancel);
            (void)SDL_RenderRect(renderer_, &confirm);
            (void)SDL_SetRenderDrawColor(renderer_, 238, 242, 247, 255);
            drawText(cancel.x + 18.0F, cancel.y + 8.0F, "Keep old items");
            drawText(confirm.x + 22.0F, confirm.y + 8.0F, "Replace selected");
        }
    }

    void synchronizeEventTextPageQueue() {
        if (runtime_ == nullptr) {
            eventTextSeekBar_.reset();
            messagePageTransition_.reset();
            messagePageInitialized_ = false;
            messagePageRecordCursor_.reset();
            messagePageMapIndex_.reset();
            messagePageModeSelector_.reset();
            messagePageRawRecord_.reset();
            messagePageSource_ = {};
            eventTextPages_.load({});
            eventTextAnimation_.setLineCount(0u);
            eventTextTouchEndPending_ = false;
            eventTextFrameContextInitialized_ = false;
            return;
        }

        const auto& text = runtime_->eventTextRuntime();
        const auto cursor = text.currentRecordCursor();
        const auto mapIndex = text.mapIndex();
        const auto modeSelector = text.modeSelector();
        const std::size_t recordCount = text.recordCount();
        const bool newEventContext =
            !eventTextFrameContextInitialized_ ||
            mapIndex != eventTextFrameLastMapIndex_ ||
            modeSelector != eventTextFrameLastModeSelector_;
        const bool newEventTextRecord =
            eventTextFrameContextInitialized_ &&
            recordCount > eventTextFrameLastRecordCount_;
        if (newEventContext) {
            eventTextFrameVisibility_.show();
        } else if (newEventTextRecord) {
            eventTextFrameVisibility_.add();
        }
        eventTextFrameContextInitialized_ = true;
        eventTextFrameLastRecordCount_ = recordCount;
        eventTextFrameLastMapIndex_ = mapIndex;
        eventTextFrameLastModeSelector_ = modeSelector;
        std::optional<script::NativeEventDataRecord> rawRecord{};
        std::string_view source{};
        if (cursor.has_value()) {
            rawRecord = text.record(*cursor);
            const auto resolved =
                text.resolveMessageAt(*cursor, eventTextLocalization_);
            if (resolved.has_value() &&
                resolved->localizedText.value.has_value()) {
                source = *resolved->localizedText.value;
            }
        }

        // EventText::end clears vector size but retains its cursor/cache words.
        // Include the complete four-word EventData and mode in the page-cache
        // identity so a new EventText::show at cursor zero cannot display the
        // previous event's already-advanced page when its new string is empty.
        const bool changed =
            !messagePageInitialized_ ||
            cursor != messagePageRecordCursor_ ||
            mapIndex != messagePageMapIndex_ ||
            modeSelector != messagePageModeSelector_ ||
            rawRecord != messagePageRawRecord_ ||
            source != messagePageSource_;
        if (!changed) return;

        messagePageTransition_.reset();
        eventTextPages_.load(source);
        const events::EventTextPage* page = eventTextPages_.currentPage();
        eventTextAnimation_.setLineCount(
            page != nullptr ? page->lines.size() : 0u);
        messagePageRecordCursor_ = cursor;
        messagePageMapIndex_ = mapIndex;
        messagePageModeSelector_ = modeSelector;
        messagePageRawRecord_ = rawRecord;
        messagePageSource_ = source;
        messagePageInitialized_ = true;
    }

    void drawEventTextSeekBar(
        int width, int height, const SDL_FRect& panel) {
        const SDL_FRect track = eventTextSeekBarTrackRect(width, height);
        const float alpha = std::clamp(eventTextSeekBar_.alpha(), 0.0F, 1.0F);
        const Uint8 opacity = static_cast<Uint8>(alpha * 230.0F);
        // sound_seekbar.png exists in the companion archive. Its native crop
        // and destination mapping are not yet resolved, so keep the neutral
        // geometry until its exact placement is implemented.
        (void)SDL_SetRenderDrawColor(renderer_, 24, 31, 43, opacity);
        (void)SDL_RenderFillRect(renderer_, &track);
        (void)SDL_SetRenderDrawColor(renderer_, 154, 168, 188, opacity);
        (void)SDL_RenderRect(renderer_, &track);

        const float thumbX = track.x +
            eventTextSeekBar_.sliderValue() * track.w;
        const SDL_FRect thumb{
            thumbX - 3.0F, track.y - 5.0F, 6.0F, track.h + 10.0F
        };
        (void)SDL_SetRenderDrawColor(renderer_, 236, 218, 164, opacity);
        (void)SDL_RenderFillRect(renderer_, &thumb);

        if (runtime_ != nullptr) {
            const auto cursor = runtime_->eventTextRuntime().currentRecordCursor();
            const auto count = runtime_->eventTextRuntime().recordCount();
                const std::string label =
                "History " + std::to_string(cursor.has_value() ? *cursor + 1u : 0u) +
                "/" + std::to_string(count) +
                "  -  drag to seek; release to close";
            drawText(track.x, panel.y + panel.h - 32.0F, label);
        }
    }

    [[nodiscard]] bool drawEventTextSpeakerFace(
        int outputWidth, int outputHeight,
        const script::ScriptEventTextFaceResolution& face,
        bool rightLayout) {
        if (!face.nameId.finalNameId.has_value() ||
            !face.faceCoordinates.rect.has_value()) {
            return false;
        }
        const std::int32_t nameId = *face.nameId.finalNameId;
        if (nameId < 0 ||
            static_cast<std::size_t>(nameId) >= eventTextFaceTextures_.size()) {
            return false;
        }
        const std::size_t faceIndex = static_cast<std::size_t>(nameId);
        SDL_Texture* texture = eventTextFaceTextures_[faceIndex];
        if (texture == nullptr) return false;

        const assets::EventTextFaceImageView& image =
            assets::kEventTextFaces[faceIndex];
        const auto sourcePixels = events::resolveEventFacePixelRect(
            *face.faceCoordinates.rect, image.width, image.height);
        if (!sourcePixels.has_value()) return false;

        const SDL_FRect source{
            sourcePixels->x, sourcePixels->y,
            sourcePixels->width, sourcePixels->height
        };
        // Texture selection/crop and destination follow native drawLeft()
        // or drawRight() according to the active EventText frame mode. The
        // speaker-name width remains an SDL debug-font estimate.
        const auto nativeDestination = rightLayout
            ? events::resolveNativeEventTextRightFaceDestination(
                outputWidth, outputHeight)
            : events::resolveNativeEventFaceDestination(
                outputWidth, outputHeight);
        if (!nativeDestination.has_value()) return false;
        const SDL_FRect destination{
            nativeDestination->x, nativeDestination->y,
            nativeDestination->width, nativeDestination->height
        };
        return SDL_RenderTexture(renderer_, texture, &source, &destination);
    }

    [[nodiscard]] bool drawEventTextWindowFrame(
        int outputWidth, int outputHeight, bool rightLayout) {
        if (renderer_ == nullptr || eventTextWindowTexture_ == nullptr) {
            return false;
        }
        const auto slices = rightLayout
            ? events::resolveNativeEventTextRightFrameSlices(
                outputWidth, outputHeight)
            : events::resolveNativeEventTextLeftFrameSlices(
                outputWidth, outputHeight);
        if (!slices.has_value()) return false;

        const SDL_FRect body = eventTextMessageBodyRect(
            outputWidth, outputHeight, rightLayout);
        (void)SDL_SetRenderDrawColor(renderer_, 8, 11, 18, 238);
        (void)SDL_RenderFillRect(renderer_, &body);

        bool success = true;
        for (const events::EventTextFrameSlice& slice : *slices) {
            const SDL_FRect source{
                slice.source.x, slice.source.y,
                slice.source.width, slice.source.height
            };
            const SDL_FRect destination{
                slice.destination.x, slice.destination.y,
                slice.destination.width, slice.destination.height
            };
            if (!SDL_RenderTexture(
                    renderer_, eventTextWindowTexture_, &source, &destination)) {
                success = false;
            }
        }
        return success;
    }

    void drawEventTextPanel(int width, int height) {
        if (runtime_ == nullptr || !messageVisible_) return;
        synchronizeEventTextPageQueue();
        const auto& text = runtime_->eventTextRuntime();
        if (text.recordCount() == 0u) return;

        const auto cursor = text.currentRecordCursor();
        if (!cursor.has_value()) return;
        const auto message =
            text.resolveMessageAt(*cursor, eventTextLocalization_);
        const auto nameId = text.resolveNameIdAt(*cursor);
        const auto speaker = eventTextLocalization_.lookupSpeakerName(
            nameId.has_value() ? nameId->finalNameId : std::nullopt);

        // Native getName() resolves Name%d through Chara.strings. The same
        // final name ID keys the native face texture; EventData word3 supplies
        // the crop rectangle. Missing/no-name/out-of-range face IDs stay
        // portrait-free rather than selecting a substitute.
        // +0x30 chooses left/right; the separate +0x16 latch follows the
        // native show/add/touchEnd/skip lifecycle above.
        const bool rightLayout =
            text.cachedWords()[0] == 1;
        const events::NativeEventTextFrameMode frameMode =
            events::resolveNativeEventTextFrameMode(
                text.cachedWords()[0],
                eventTextFrameVisibility_.suppressed());
        const SDL_FRect panel =
            eventTextPanelRect(width, height, rightLayout);
        const SDL_FRect messageBody =
            eventTextMessageBodyRect(width, height, rightLayout);
        const auto faceResolution = text.resolveCurrentFaceCoordinates();
        const bool hasNativeFrame =
            frameMode != events::NativeEventTextFrameMode::none &&
            drawEventTextWindowFrame(width, height, rightLayout);
        if (frameMode != events::NativeEventTextFrameMode::none &&
            !hasNativeFrame) {
            (void)SDL_SetRenderDrawColor(renderer_, 8, 11, 18, 238);
            (void)SDL_RenderFillRect(renderer_, &panel);
            (void)SDL_SetRenderDrawColor(renderer_, 215, 224, 236, 255);
            (void)SDL_RenderRect(renderer_, &panel);
        }
        if (frameMode != events::NativeEventTextFrameMode::none &&
            faceResolution.has_value()) {
            (void)drawEventTextSpeakerFace(
                width, height, *faceResolution, rightLayout);
        }

        const SDL_FRect buttonSource{
            0.0F, 0.0F,
            static_cast<float>(assets::kEventTextButtonWidth),
            static_cast<float>(assets::kEventTextButtonVisibleHeight)
        };

        // +0x1B4 is set by Game::addEventText from Script::isSkipable().
        // The original Skip bitmap is rendered at its native (347,3,128,48).
        if (text.skipable() && skipButtonTexture_ != nullptr) {
            const SDL_FRect skipDestination = eventTextSkipButtonRect(width, height);
            (void)SDL_RenderTexture(
                renderer_, skipButtonTexture_, &buttonSource, &skipDestination);
        }

        if (eventTextSeekBar_.visible()) {
            drawEventTextSeekBar(width, height, panel);
        } else if (logButtonTexture_ != nullptr) {
            // The original Log bitmap occupies native (5,3,128,48) while
            // EventText +0x1C is clear. The seek-bar replaces it in log mode.
            const SDL_FRect logDestination = eventTextLogButtonRect(width, height);
            (void)SDL_RenderTexture(
                renderer_, logButtonTexture_, &buttonSource, &logDestination);
        }

        const std::string speakerLabel =
            speaker && speaker.value.has_value()
                ? std::string(speaker.value->data(), speaker.value->size())
                : "Dialogue";
        const float scaleX = static_cast<float>(width) / 480.0F;
        const float scaleY = static_cast<float>(height) / 320.0F;
        if (frameMode != events::NativeEventTextFrameMode::none) {
            // Native drawLeft() centers at (385,184); drawRight() centers
            // at (95,33). The SDL GDI system-font rasterizer supplies a
            // measured proportional width instead of counting UTF-8 bytes.
            const EventTextRasterTexture* speakerRaster =
                findOrCreateEventTextRasterTexture(speakerLabel);
            const float measuredNameWidth = speakerRaster != nullptr
                ? speakerRaster->measuredWidth
                : static_cast<float>(speakerLabel.size()) * 8.0F;
            const auto nativeNamePosition = rightLayout
                ? events::resolveNativeEventRightSpeakerNamePosition(
                    measuredNameWidth, width, height)
                : events::resolveNativeEventSpeakerNamePosition(
                    measuredNameWidth, width, height);
            if (nativeNamePosition.has_value()) {
                if (speakerRaster != nullptr) {
                    drawEventTextRasterTexture(
                        *speakerRaster, nativeNamePosition->x,
                        nativeNamePosition->y, scaleX, scaleY,
                        215, 224, 236, 255);
                } else {
                    (void)SDL_SetRenderDrawColor(
                        renderer_, 215, 224, 236, 255);
                    drawText(
                        nativeNamePosition->x, nativeNamePosition->y,
                        speakerLabel);
                }
            }
        }

        const float textWidth = messageBody.w - 16.0F;
        float textX = messageBody.x + 8.0F;
        float textY = messageBody.y + 16.0F;
        std::size_t renderedRows = 0u;
        constexpr std::size_t kMaxRenderedRows = 4u;
        constexpr float kDebugGlyphWidth = 8.0F;
        const float kNativeRowStep = 20.0F * scaleY;

        if (message.has_value() && message->resolved() &&
            message->localizedText.value.has_value()) {
            const events::EventTextPage* page = eventTextPages_.currentPage();
            if (page != nullptr) {
                float maximumLineWidth = 0.0F;
                for (const events::EventTextLine& line : page->lines) {
                    const EventTextRasterTexture* lineRaster =
                        findOrCreateEventTextRasterTexture(line.text);
                    const float lineWidth = lineRaster != nullptr
                        ? lineRaster->measuredWidth
                        : static_cast<float>(line.text.size()) *
                            kDebugGlyphWidth;
                    maximumLineWidth = std::max(maximumLineWidth, lineWidth);
                }

                // Native drawMessage uses a common X origin and centers the
                // maximum measured texture width in the 480-unit viewport.
                const float projectedBlockWidth = maximumLineWidth * scaleX;
                if (projectedBlockWidth <= textWidth) {
                    textX = messageBody.x +
                        (messageBody.w - projectedBlockWidth) * 0.5F;
                }

                const std::size_t logicalLineCount = page->lines.size();
                const float bodyCenterY =
                    messageBody.y + messageBody.h * 0.5F;
                textY = bodyCenterY -
                    10.0F * static_cast<float>(logicalLineCount) * scaleY;

                std::size_t nativeLineIndex = 0u;
                for (const events::EventTextLine& line : page->lines) {
                    if (renderedRows >= kMaxRenderedRows) break;
                    const auto fade =
                        eventTextAnimation_.lineFade(nativeLineIndex);
                    ++nativeLineIndex;
                    if (line.text.empty()) {
                        textY += kNativeRowStep;
                        ++renderedRows;
                        continue;
                    }

                    // Native +0x1C8 contains one fade scalar per line.
                    // SDL modulates the rasterized GDI glyph alpha by the
                    // same scalar; debug-text wrapping remains only a fallback
                    // when the platform rasterizer cannot supply a texture.
                    const float modulation =
                        std::clamp(fade.value_or(0.0F), 0.0F, 1.0F);
                    const Uint8 red = static_cast<Uint8>(215.0F * modulation);
                    const Uint8 green = static_cast<Uint8>(224.0F * modulation);
                    const Uint8 blue = static_cast<Uint8>(236.0F * modulation);
                    const Uint8 alpha = static_cast<Uint8>(255.0F * modulation);
                    const EventTextRasterTexture* lineRaster =
                        findOrCreateEventTextRasterTexture(line.text);
                    if (lineRaster != nullptr) {
                        drawEventTextRasterTexture(
                            *lineRaster, textX, textY, scaleX, scaleY,
                            red, green, blue, alpha);
                        textY += kNativeRowStep;
                        ++renderedRows;
                    } else {
                        (void)SDL_SetRenderDrawColor(
                            renderer_, red, green, blue, alpha);
                        const std::size_t used = drawWrappedText(
                            line.text, textX, textY, textWidth,
                            kMaxRenderedRows - renderedRows);
                        const std::size_t actualRows =
                            std::max<std::size_t>(1u, used);
                        textY += static_cast<float>(actualRows) *
                            kNativeRowStep;
                        renderedRows += actualRows;
                    }
                }
            }
        } else {
            std::string fallback = "Dialogue text is unavailable.";
            if (message.has_value()) {
                switch (message->messageVector.status) {
                case events::EventMessageVectorStatus::no_message:
                    fallback = "No dialogue message is registered for this page.";
                    break;
                case events::EventMessageVectorStatus::unsupported_mode:
                    fallback = "Dialogue is not available in this mode.";
                    break;
                case events::EventMessageVectorStatus::unsupported_creator_vector:
                    fallback = "Dialogue resources are not available for this map.";
                    break;
                case events::EventMessageVectorStatus::index_out_of_range:
                    fallback = "This dialogue page has no matching text entry.";
                    break;
                case events::EventMessageVectorStatus::resolved:
                    switch (message->localizedText.status) {
                    case resources::EventTextStringLookupStatus::unsupported_table_selector:
                        fallback = "This dialogue table is not supported yet.";
                        break;
                    case resources::EventTextStringLookupStatus::table_not_loaded:
                        fallback = "The required dialogue table is not loaded.";
                        break;
                    case resources::EventTextStringLookupStatus::key_not_found:
                        fallback = "The dialogue text entry was not found.";
                        break;
                    case resources::EventTextStringLookupStatus::not_requested:
                    case resources::EventTextStringLookupStatus::resolved:
                        break;
                    }
                    break;
                }
            }
            (void)drawWrappedText(
                fallback, textX, textY, textWidth, kMaxRenderedRows);
        }

        // Native drawRight() samples CommonWindow's page-indicator atlas cell
        // (112,112,16,16) and draws it at (332,139/+0x18C,16,16) in 480x320.
        // The animation's all-current-lines gate is the native visibility test.
        if (eventTextWindowTexture_ != nullptr &&
            eventTextAnimation_.pageIconVisible()) {
            constexpr float kNativeWidth = 480.0F;
            constexpr float kNativeHeight = 320.0F;
            const float scaleX = static_cast<float>(width) / kNativeWidth;
            const float scaleY = static_cast<float>(height) / kNativeHeight;
            const SDL_FRect source{
                static_cast<float>(events::NativeEventTextAnimation::kNativePageIndicatorSourceX),
                static_cast<float>(events::NativeEventTextAnimation::kNativePageIndicatorSourceY),
                static_cast<float>(events::NativeEventTextAnimation::kNativePageIndicatorWidth),
                static_cast<float>(events::NativeEventTextAnimation::kNativePageIndicatorHeight)
            };
            const SDL_FRect destination{
                static_cast<float>(events::NativeEventTextAnimation::kNativePageIndicatorBaseX) * scaleX,
                static_cast<float>(eventTextAnimation_.pageIndicatorY()) * scaleY,
                static_cast<float>(events::NativeEventTextAnimation::kNativePageIndicatorWidth) * scaleX,
                static_cast<float>(events::NativeEventTextAnimation::kNativePageIndicatorHeight) * scaleY
            };
            (void)SDL_RenderTexture(
                renderer_, eventTextWindowTexture_, &source, &destination);
        }

        (void)SDL_SetRenderDrawColor(renderer_, 215, 224, 236, 255);
        const std::size_t pageNumber = eventTextPages_.currentPageIndex() + 1u;
        const std::size_t pageCount = eventTextPages_.pageCount();
        const std::string footer = eventTextPages_.hasNextPage()
            ? "Page " + std::to_string(pageNumber) + "/" +
                std::to_string(pageCount) + "  -  Enter / Space / tap: next"
            : "Page " + std::to_string(pageNumber) + "/" +
                std::to_string(pageCount) + "  -  Enter / Space / tap: continue";
        const float footerY = eventTextSeekBar_.visible()
            ? panel.y + panel.h - 48.0F
            : panel.y + panel.h - 18.0F;
        drawText(panel.x + 16.0F, footerY, footer);
    }
    std::uint32_t randomSeed_{0};
    battle::NativeMt19937 scriptRandom_{0};
    float managerFpsA138_{1.0F};
    game::NativeMapViewZoomCursor nativeMapViewZoom_{};
    std::uint64_t managerFpsWindowStartCounter_{0u};
    std::uint64_t managerFpsFrameCount_{0u};
    bool managerFpsClockStarted_{false};
    std::optional<std::uint32_t> enteredStateMaskA7EC_{};
    game::NativeFreeMapStageConfigSelection stageConfigSelection_{};
    bool stageConfigScreenEnabled_{false};
    bool stageConfigVisible_{false};
    bool storyMode_{false};
    std::optional<resources::YasAnimationResource> titleAnimation_{};
    resources::YasAnimationCursor titleAnimationCursor_{};
    std::string titleAnimationStatus_{};
    bool storyIntroAcknowledged_{false};
    bool storyIntroductionLoaded_{false};
    resources::BinaryPlistStringTable storyIntroductionText_{};
    std::optional<resources::YasAnimationResource> storyStageAnimation_{};
    std::optional<resources::YasAnimationResource> storyStartAnimation_{};
    resources::YasAnimationCursor storyStageAnimationCursor_{};
    resources::YasAnimationCursor storyStartAnimationCursor_{};
    bool storyStageAnimationStarted_{false};
    bool storyStartAnimationStarted_{false};
    bool storyOpeningEventEnded_{false};
    std::unordered_map<std::string, struct RuntimeYasAtlasTexture>
        runtimeYasAtlasTextures_{};
    std::string storyAnimationResourceStatus_{};
    std::uint32_t participantSetupMask_{0x01u};
    std::array<std::int32_t, game::kStateCount>
        participantSetupGeneralIds_{{-1, -1, -1, -1}};
    std::int32_t participantSetupGeneralState_{0};
    bool participantSetupVisible_{false};
    bool freeMapInventoryInitialized_{false};
    std::int32_t lastGeneratedItemCount_{0};
    engine::GameEngineRuntime* runtime_{nullptr};
    resources::EventTextLocalizationCatalog eventTextLocalization_{};
    resources::ItemLocalizationCatalog itemLocalization_{};
    SDL_Window* window_{nullptr};
    SDL_Renderer* renderer_{nullptr};
    Sdl3AudioHost audio_{};
    Sdl3AudioVolumePreferenceStore audioVolumePreferenceStore_{};
    bool audioVolumePreferenceStoreReady_{false};
    std::string lastSoundEffectPlaybackError_{};
    bool audioSettingsVisible_{false};
    bool audioSettingsPointerActive_{false};
    std::filesystem::path mapResourceDirectory_{};
    std::array<resources::PvrTextureImage, 16> mapTileImages_{};
    std::array<SDL_Texture*, 16> mapTileTextures_{};
    std::size_t nextMapTileIndex_{0u};
    std::string mapTextureStatus_{};
    SDL_Texture* baseNeutralTexture_{nullptr};
    std::array<SDL_Texture*, 4> baseOwnerTextures_{};
    std::array<SDL_Texture*, 4> infantryTextures_{};
    std::string gameplaySpriteStatus_{};
    SDL_Texture* skipButtonTexture_{nullptr};
    SDL_Texture* logButtonTexture_{nullptr};
    SDL_Texture* eventTextWindowTexture_{nullptr};
    std::array<SDL_Texture*, assets::kEventTextFaceCount> eventTextFaceTextures_{};
    std::array<SDL_Texture*, assets::kYasAtlasImages.size()> yasAtlasTextures_{};
    std::string yasAtlasTextureError_{};
    std::vector<EventTextRasterTexture> eventTextRasterTextures_{};
    std::string lastRendererError_{};
    std::string lastRuntimeAttachError_{};
    std::int32_t selectedBase_{-1};
    std::int32_t targetBase_{-1};
    std::int32_t routePreviewDirection_{-1};
    std::int32_t selectedArmySlot_{-1};
    std::int32_t lastSentArmySlot_{-1};
    std::int32_t selectedSoldierCount_{0};
    std::optional<std::int32_t> pendingBattleSettlementBase_{};
    std::optional<std::int32_t> battleSettlementAttemptedBase_{};
    bool automaticBattlesEnabled_{true};
    std::uint64_t lastAutomaticBattleUpdateMs_{0u};
    std::int32_t selectedComputerState_{1};
    std::string lastCapturePopupText_{};
    bool gameEndTransitionActive_{false};
    bool gameEndScreenVisible_{false};
    bool gameEndScreenVictory_{false};
    bool gameEndScreenCampaignComplete_{false};
    bool storyNextStageRequested_{false};
    bool gameEndExitRequested_{false};
    std::int32_t gameEndWinnerStateIndex_{-1};
    std::int32_t gameEndActiveStateIndex_{-1};
    std::optional<std::int32_t> gameEndTimePoint_{};
    std::optional<std::int32_t> gameEndSoldierPoint_{};
    std::optional<std::int32_t> gameEndCombinedTotal_{};
    std::optional<std::int32_t> gameEndResultTier_{};
    std::optional<std::int32_t> gameEndResultMinutes_{};
    std::optional<std::int32_t> gameEndResultSeconds_{};
    std::int32_t lastBattleFuncStatus_{0};
    bool gamePlayCallbackFailed_{false};
    std::optional<std::int32_t> lastRequestedSoundEffect_{};
    std::optional<std::array<std::int32_t, 3>> lastLogicalTurnPopup_{};
    std::array<game::BombAnimationPositionRequest, game::kStateCount>
        bombAnimationTargets_{};
    std::size_t bombAnimationTargetCount_{0u};
    bool bombAnimationActive_{false};
    Uint64 bombAnimationUntilMs_{0u};
    std::optional<resources::YasAnimationResource> bombHitYas_{};
    game::NativeBombAnimationSequence bombAnimationSequence_{};
    std::vector<std::string> bombAnimationMissingAtlases_{};
    std::string bombAnimationResourceStatus_{};
    bool bombAnimationNativeSequenceActive_{false};
    struct CannonTargetPair {
        std::int32_t sourceBaseIndex{-1};
        std::int32_t targetBaseIndex{-1};
    };
    std::vector<CannonTargetPair> cannonBombardTargets_{};
    bool cannonBombardPresentationActive_{false};
    Uint64 cannonBombardPresentationUntilMs_{0u};
    bool cannonBombardPendingResolution_{false};
    std::optional<resources::YasAnimationResource> lavaCannonShotYas_{};
    std::optional<resources::YasAnimationResource> lavaCannonHitYas_{};
    game::NativeLavaCannonAnimationSequence lavaCannonAnimationSequence_{};
    std::vector<std::string> lavaCannonAnimationMissingAtlases_{};
    std::string lavaCannonAnimationResourceStatus_{};
    game::NativeLavaCannonPoint lavaCannonShotPosition_{};
    game::NativeLavaCannonPoint lavaCannonHitPosition_{};
    Uint64 lavaCannonFallbackUntilMs_{0u};
    bool lavaCannonEffectVisible_{false};
    bool lavaCannonNativeSequenceActive_{false};
    bool lavaCannonFallbackActive_{false};
    std::optional<resources::YasAnimationResource> cannonTargetYas_{};
    std::optional<resources::YasAnimationResource> cannonShotYas_{};
    std::optional<resources::YasAnimationResource> cannonHitYas_{};
    game::NativeCannonAnimationSequence cannonAnimationSequence_{};
    std::vector<std::string> cannonAnimationMissingAtlases_{};
    std::string cannonAnimationResourceStatus_{};
    bool cannonYasAssetsLoaded_{false};
    bool cannonNativeSequenceActive_{false};
    std::optional<std::int32_t> lastRequestedBgmTrack_{};
    std::optional<std::int32_t> pendingBgmPlaybackTrack_{};
    std::optional<std::int32_t> lastStartedBgmTrack_{};
    std::string lastBgmPlaybackError_{};
    std::vector<std::int32_t> queuedBgmRequests_{};
    std::int32_t itemGetId_{-1};
    std::int32_t itemGetRewardItemId_{-1};
    std::int32_t itemGetInventoryStateIndex_{-1};
    std::string itemGetName_{};
    std::optional<std::string> itemGetDescription_{};
    std::optional<std::int32_t> itemGetSoundEffect_{};
    std::array<std::string, game::kItemInventorySlotCount>
        itemReplaceSlotLabels_{};
    std::string itemReplaceRewardLabel_{};
    std::int32_t itemReplaceSelectedSlot_{0};
    bool itemGetDescriptionOmittedForNativeMacro_{false};
    bool itemGetInventoryFull_{false};
    bool itemGetSendStateDataRequested_{false};
    bool itemGetVisible_{false};
    bool itemFullMessageVisible_{false};
    bool itemReplacementVisible_{false};
    bool itemUseMenuVisible_{false};
    bool itemUsePresentationVisible_{false};
    bool itemUsePresentationFailed_{false};
    std::int32_t itemUseStateIndex_{-1};
    std::int32_t itemUseSelectedSlot_{-1};
    std::int32_t itemUsePresentationItemId_{-1};
    std::string itemUsePresentationItemName_{};
    std::int32_t itemUseUpdatePassCount_{0};
    bool teleporterPromptVisible_{false};
    bool teleporterDestinationSelectionVisible_{false};
    bool teleporterPromptReturnsToMap_{false};
    game::NativeDeferredMapTap teleporterProcess15Tap_{};
    game::NativeDeferredMapTap gameplayMapTap_{};
    NativeMapPointerGesture mapPointerGesture_{};
    std::int32_t teleporterEffectSourceBase_{-1};
    std::int32_t teleporterEffectDestinationBase_{-1};
    std::int32_t teleporterEffectArmySlot_{-1};
    std::int32_t teleporterEffectSoldierAmount_{0};
    std::uint64_t teleporterEffectStartMs_{0u};
    std::uint64_t teleporterEffectEndMs_{0u};
    bool teleporterEffectVisible_{false};
    std::optional<resources::YasAnimationResource> teleporterInboundYas_{};
    std::optional<resources::YasAnimationResource> teleporterMoveYas_{};
    std::optional<resources::YasAnimationResource> teleporterOutboundYas_{};
    game::NativeTeleporterAnimationSequence teleporterAnimationSequence_{};
    std::vector<std::string> teleporterAnimationMissingAtlases_{};
    std::string teleporterAnimationResourceStatus_{};
    bool teleporterYasAssetsLoaded_{false};
    bool teleporterNativeSequenceActive_{false};
    std::array<std::optional<resources::YasAnimationResource>, 10>
        nativeItemUseYas_{};
    std::optional<resources::YasAnimationResource> nativeHoldYas_{};
    std::optional<resources::YasAnimationResource> nativeShieldYas_{};
    game::NativeMultiPositionItemEffectAnimation genericItemEffectAnimation_{};
    game::NativeMultiPositionItemEffectAnimation holdItemEffectAnimation_{};
    game::NativeMultiPositionItemEffectAnimation shieldItemEffectAnimation_{};
    std::int32_t activeNativeItemEffectSelector_{-1};
    std::uint64_t lastNativeItemEffectPresentationGeneration_{0};
    std::vector<std::string> nativeItemEffectAnimationMissingAtlases_{};
    std::string nativeItemEffectAnimationResourceStatus_{};
    bool nativeItemEffectYasAssetsLoaded_{false};
    float cameraOffsetX_{0.0F};
    float cameraOffsetY_{0.0F};
    float targetCameraOffsetX_{0.0F};
    float targetCameraOffsetY_{0.0F};
    bool mapScrollActive_{false};
    bool mapViewProjectionApplied_{false};
    std::optional<std::int32_t> pendingMapScrollTargetBase_{};
    std::vector<std::int32_t> cursorEffectMarkerBaseIndices_{};
    std::int32_t cursorEffectSubtype_{0};
    std::int32_t cursorEffectTicks_{0};
    std::int32_t cursorEffectBlinkPhase_{0};
    bool cursorEffectBlinkVisible_{true};
    bool cursorEffectWaitActive_{false};
    bool manualSendActive_{false};
    bool messageVisible_{false};
    bool messageAdvanceRequested_{false};
    bool eventTextTouchEndPending_{false};
    events::NativeEventTextPageQueue eventTextPages_{};
    events::NativeEventTextAnimation eventTextAnimation_{};
    events::NativeEventTextPageTransition messagePageTransition_{};
    events::EventTextPointerGesture eventTextPointerGesture_{};
    EventTextPointerKind eventTextPointerKind_{EventTextPointerKind::none};
    EventTextPointerTarget eventTextPointerTarget_{EventTextPointerTarget::none};
    std::uint64_t eventTextPointerDeviceId_{0};
    std::uint64_t eventTextPointerContactId_{0};
    events::NativeEventTextSeekBar eventTextSeekBar_{};
    std::optional<std::size_t> messagePageRecordCursor_{};
    std::optional<std::int32_t> messagePageMapIndex_{};
    std::optional<std::int32_t> messagePageModeSelector_{};
    std::optional<script::NativeEventDataRecord> messagePageRawRecord_{};
    std::string_view messagePageSource_{};
    bool messagePageInitialized_{false};
    events::NativeEventTextFrameVisibility eventTextFrameVisibility_{};
    std::size_t eventTextFrameLastRecordCount_{0u};
    std::optional<std::int32_t> eventTextFrameLastMapIndex_{};
    std::optional<std::int32_t> eventTextFrameLastModeSelector_{};
    bool eventTextFrameContextInitialized_{false};
    std::optional<std::array<std::int32_t, 3>> warInfoLookupKey_{};
    std::string warInfoText_{};
    mutable std::optional<std::int32_t> tutorialMessageNumber_{};
    mutable std::string tutorialMessageText_{};
    bool selectVisible_{false};
    std::int32_t selectedScriptChoiceIndex_{0};
    std::optional<std::int32_t> pendingScriptChoiceIndex_{};
    bool eventSceneEnded_{false};
    std::size_t pendingVisualServiceCount_{0};
    std::int32_t lastUnsupportedEvent_{-1};
    std::int32_t lastUnsupportedCommand_{-1};
    std::int32_t lastUnsupportedOpcode_{-1};
    std::string statusText_{"Select a base to begin."};
};

} // namespace hills_and_rivers::platform::sdl3
