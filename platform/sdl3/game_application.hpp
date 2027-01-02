#pragma once

#include "game_application_host.hpp"
#include "save_data_skip_file_store.hpp"
#include "../../core/engine/game_engine_scene.hpp"
#include "../../core/engine/game_suspend_resume_coordinator.hpp"
#include "../../core/engine/game_suspend_preference_store.hpp"
#include "../../core/game/map_route_runtime.hpp"
#include "../../core/game/map_state.hpp"
#include "../../core/game/state_data_native_snapshot.hpp"
#include "../../core/resources/free_map_scenario.hpp"
#include "../../core/resources/story_resource.hpp"
#include "../../core/script/free_map_event_loader.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace hills_and_rivers::platform::sdl3 {

class GameApplication;

enum class GameApplicationCreateError {
    none,
    resource_load_failed,
    map_state_copy_failed,
    script_event_data_parse_failed,
    script_event_init_failed,
    native_state_data_snapshot_restore_failed,
    native_base_data_snapshot_restore_failed,
    native_army_data_snapshot_restore_failed,
    save_data_skip_load_failed,
    game_scene_registration_failed
};

struct GameApplicationCreateResult;

enum class GameApplicationSuspendResumePrepareStatus {
    ready,
    invalid_resume_mode,
    resume_plan_already_pending,
    preference_not_found,
    preference_read_failed,
    payload_prepare_failed,
    manager_resume_request_unavailable,
    preference_store_unavailable
};

struct GameApplicationSuspendResumePrepareResult {
    GameApplicationSuspendResumePrepareStatus status{
        GameApplicationSuspendResumePrepareStatus::preference_read_failed};
    std::string_view preferenceKey{};
    std::optional<engine::GameSuspendResumeMode> resumeMode{};
    engine::GameSuspendResumePrepareResult preparation{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == GameApplicationSuspendResumePrepareStatus::ready &&
            static_cast<bool>(preparation);
    }
};

// Owns the initial Game scene, outer Manager, SDL-to-engine host bridge and
// SDL application lifecycle. All game-specific services remain injected.
class GameApplication {
public:
    GameApplication(
        std::int32_t gameSceneId,
        game::MapState initialMap,
        std::size_t armySlotCount,
        engine::GameEngineHost& gameHost,
        engine::ManagerRuntimeHost& managerHost,
        GamePlatformServices& platformServices,
        std::filesystem::path saveDataSkipPreferenceDirectory = {},
        std::shared_ptr<engine::GameSuspendPreferenceDataStore>
            gameSuspendPreferenceStore = {});

    // Starts Story selector 0 from map.dat/stage.dat. The player General is
    // selected explicitly by the title/character-selection flow; Story never
    // uses freemap.dat, FreeModeData, or the Free Map SetFreeItem path.
    [[nodiscard]] static GameApplicationCreateResult createFromStoryFiles(
        const std::filesystem::path& mapDatPath,
        const std::filesystem::path& stageDatPath,
        std::size_t storyStageIndex,
        std::int32_t playerGeneralId,
        std::int32_t gameSceneId,
        std::size_t armySlotCount,
        engine::GameEngineHost& gameHost,
        engine::ManagerRuntimeHost& managerHost,
        GamePlatformServices& platformServices,
        std::filesystem::path saveDataSkipPreferenceDirectory = {},
        std::shared_ptr<engine::GameSuspendPreferenceDataStore>
            gameSuspendPreferenceStore = {});

    [[nodiscard]] static GameApplicationCreateResult createFromFreeMapFile(
        const std::filesystem::path& freemapPath,
        std::size_t actualMapId,
        std::int32_t gameSceneId,
        std::size_t armySlotCount,
        engine::GameEngineHost& gameHost,
        engine::ManagerRuntimeHost& managerHost,
        GamePlatformServices& platformServices,
        std::filesystem::path saveDataSkipPreferenceDirectory = {},
        std::shared_ptr<engine::GameSuspendPreferenceDataStore>
            gameSuspendPreferenceStore = {});

    GameApplication(const GameApplication&) = delete;
    GameApplication& operator=(const GameApplication&) = delete;
    GameApplication(GameApplication&&) = delete;
    GameApplication& operator=(GameApplication&&) = delete;
    ~GameApplication();

    [[nodiscard]] bool start(const ApplicationConfig& config = {});
    // One SDL event/frame iteration. Returns false after quit or when not started.
    [[nodiscard]] bool iterate();
    // Starts and pumps the application until SDL reports quit/close.
    [[nodiscard]] bool run(const ApplicationConfig& config = {});
    void shutdown() noexcept;

    [[nodiscard]] bool running() const noexcept;
    [[nodiscard]] SDL_Window* window() const noexcept;
    [[nodiscard]] const std::string& lastError() const noexcept;

    // The persistence owner supplies the already-read outer-suspend bytes.
    // Preparation applies only the native pre-GameStart Game prefix. The
    // caller must run the real GameStart(true)/map-load lifecycle before
    // completing the restore; this API deliberately does not invent storage
    // paths or a synthetic resume event.
    [[nodiscard]] engine::GameSuspendResumePrepareResult
    prepareOuterSuspendResume(
        const std::uint8_t* littleEndianBytes,
        std::size_t byteCount);

    // Select the native Story/Free NSUserDefaults key, read its NSData
    // bytes through an injected preference owner, then prepare the same
    // application-owned two-phase resume session. The store is retained
    // non-owningly until post-GameStart restore succeeds, when the native
    // removeObjectForKey:/synchronize sequence is replayed. Keep it alive
    // while this application has a pending preference-backed resume plan.
    // Native startResumeGame(int) sets Game +0xA7E4 before suspendLoad.
    [[nodiscard]] GameApplicationSuspendResumePrepareResult
    prepareOuterSuspendResumeFromPreferences(
        engine::GameSuspendPreferenceDataStore& preferenceStore,
        engine::GameSuspendResumeMode mode);

    // Owning overload for scene/application composition. The shared store is
    // retained until successful post-map restore clears its key, so a scene
    // callback may safely release its local reference after prepare succeeds.
    [[nodiscard]] GameApplicationSuspendResumePrepareResult
    prepareOuterSuspendResumeFromPreferences(
        std::shared_ptr<engine::GameSuspendPreferenceDataStore> preferenceStore,
        engine::GameSuspendResumeMode mode);

    // Called by the Game-scene start owner after GameSceneInit/createTexture
    // and before GameStart(true). It reads the native 0/1 mode retained by
    // ManagerRuntime, selects the matching preference key and prepares the
    // application's own two-phase session. The caller explicitly consumes
    // the Manager mode only after accepting this prepared handoff.
    [[nodiscard]] GameApplicationSuspendResumePrepareResult
    prepareOuterSuspendResumeFromManagerRequest(
        engine::ManagerRuntime& manager,
        engine::GameSuspendPreferenceDataStore& preferenceStore);

    [[nodiscard]] GameApplicationSuspendResumePrepareResult
    prepareOuterSuspendResumeFromManagerRequest(
        engine::ManagerRuntime& manager,
        std::shared_ptr<engine::GameSuspendPreferenceDataStore> preferenceStore);

    // Uses the provider owned by this GameApplication. The same shared owner
    // remains alive across future resume requests and pending restore retries.
    [[nodiscard]] GameApplicationSuspendResumePrepareResult
    prepareOuterSuspendResumeFromManagerRequest(
        engine::ManagerRuntime& manager);

    // Complete only after the external/native map-load phase has populated
    // this application's MapRouteRuntime with the complete BASE_DATA image.
    [[nodiscard]] engine::GameSuspendResumeRestoreResult
    restoreOuterSuspendResumeAfterGameStart();
    [[nodiscard]] bool hasPendingOuterSuspendResume() const noexcept {
        return pendingOuterSuspendResumePlan_.has_value();
    }
    [[nodiscard]] bool hasConfiguredGameSuspendPreferenceStore() const noexcept {
        return static_cast<bool>(configuredGameSuspendPreferenceStore_);
    }

    [[nodiscard]] engine::GameEngineRuntime& gameRuntime() noexcept {
        return gameRuntime_;
    }
    [[nodiscard]] const engine::GameEngineRuntime& gameRuntime() const noexcept {
        return gameRuntime_;
    }
    [[nodiscard]] engine::ManagerRuntime& manager() noexcept {
        return manager_;
    }
    [[nodiscard]] const engine::ManagerRuntime& manager() const noexcept {
        return manager_;
    }
    [[nodiscard]] const std::shared_ptr<engine::GameEngineScene>&
    gameScene() const noexcept {
        return gameScene_;
    }
    [[nodiscard]] std::int32_t gameSceneId() const noexcept {
        return gameSceneId_;
    }
    [[nodiscard]] bool gameSceneRegistered() const noexcept {
        return gameSceneRegistered_;
    }
    [[nodiscard]] script::SaveDataSkipLoadStatus
    saveDataSkipLoadStatus() const noexcept {
        return saveDataSkipLoadStatus_;
    }
    [[nodiscard]] bool markIntroductionSkip(std::size_t index) {
        return gameHost_.markIntroductionSkip(index);
    }
    [[nodiscard]] std::uint64_t frameCount() const noexcept {
        return host_.frameCount();
    }
    [[nodiscard]] const std::optional<engine::ManagerFrameResult>&
    lastFrame() const noexcept {
        return host_.lastFrame();
    }

private:
    // The store must outlive the persistence host that holds its reference.
    Sdl3SaveDataSkipServices saveDataSkipServices_;
    engine::GameEngineHost& gameHost_;
    script::SaveDataSkipLoadStatus saveDataSkipLoadStatus_{
        script::SaveDataSkipLoadStatus::storage_failure};
    bool saveDataSkipServiceBound_{false};
    std::shared_ptr<engine::GameSuspendPreferenceDataStore>
        configuredGameSuspendPreferenceStore_{};
    engine::GameEngineRuntime gameRuntime_;
    std::optional<engine::GameSuspendResumePlan> pendingOuterSuspendResumePlan_{};
    // An owning composition path can retain the concrete Foundation/store
    // object for the entire pending resume session. The reference overload
    // remains available for externally managed lifetimes and tests.
    std::shared_ptr<engine::GameSuspendPreferenceDataStore>
        pendingOuterSuspendPreferenceStoreOwner_{};
    engine::GameSuspendPreferenceDataStore* pendingOuterSuspendPreferenceStore_{nullptr};
    std::optional<std::string_view> pendingOuterSuspendPreferenceKey_{};
    std::shared_ptr<engine::GameEngineScene> gameScene_;
    engine::ManagerRuntime manager_;
    GameApplicationHost host_;
    Application platformApplication_;
    std::int32_t gameSceneId_{-1};
    bool gameSceneRegistered_{false};
    std::string constructionError_;
};

struct GameApplicationCreateResult {
    GameApplicationCreateError error{GameApplicationCreateError::resource_load_failed};
    resources::FreeMapScenarioError scenarioError{
        resources::FreeMapScenarioError::not_loaded};
    resources::StoryMapResourceError storyMapResourceError{
        resources::StoryMapResourceError::none};
    resources::StoryStageDataError storyStageDataError{
        resources::StoryStageDataError::none};
    game::MapStateCopyError mapStateError{game::MapStateCopyError::invalid_map_id};
    script::ScriptEventMapLoadError scriptEventError{
        script::ScriptEventMapLoadError::empty_directory_tail};
    script::ScriptEventMapInitError scriptEventInitError{
        script::ScriptEventMapInitError::none};
    bool storyMode3CompatibilityRecoveryUsed{false};
    game::NativeStateDataSnapshotStatus stateDataSnapshotStatus{
        game::NativeStateDataSnapshotStatus::success};
    game::NativeBaseDataSnapshotStatus baseDataSnapshotStatus{
        game::NativeBaseDataSnapshotStatus::success};
    script::SaveDataSkipLoadStatus saveDataSkipLoadStatus{
        script::SaveDataSkipLoadStatus::storage_failure};
    std::unique_ptr<GameApplication> application{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return error == GameApplicationCreateError::none &&
            application != nullptr;
    }
};

} // namespace hills_and_rivers::platform::sdl3
