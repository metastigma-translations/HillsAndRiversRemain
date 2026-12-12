#include "game_application.hpp"

#include <utility>

namespace hills_and_rivers::platform::sdl3 {

GameApplication::GameApplication(
    std::int32_t gameSceneId,
    game::MapState initialMap,
    std::size_t armySlotCount,
    engine::GameEngineHost& gameHost,
    engine::ManagerRuntimeHost& managerHost,
    GamePlatformServices& platformServices)
    : gameRuntime_(std::move(initialMap), armySlotCount),
      gameScene_(std::make_shared<engine::GameEngineScene>(
          gameRuntime_, gameHost)),
      host_(manager_, managerHost, platformServices),
      gameSceneId_(gameSceneId) {
    gameSceneRegistered_ = manager_.registerScene(gameSceneId_, gameScene_);
    if (gameSceneRegistered_) {
        manager_.setActiveSceneId(gameSceneId_);
    } else {
        constructionError_ = "failed to register the initial Game scene";
    }
}

GameApplicationCreateResult GameApplication::createFromFreeMapFile(
    const std::filesystem::path& freemapPath,
    std::size_t actualMapId,
    std::int32_t gameSceneId,
    std::size_t armySlotCount,
    engine::GameEngineHost& gameHost,
    engine::ManagerRuntimeHost& managerHost,
    GamePlatformServices& platformServices) {
    GameApplicationCreateResult result{};

    resources::FreeMapScenario scenario;
    result.scenarioError = scenario.loadFromFile(freemapPath, actualMapId);
    if (!scenario.loaded()) {
        result.error = GameApplicationCreateError::resource_load_failed;
        return result;
    }

    const game::MapStateCopyResult copied = game::copyMapState(scenario);
    result.mapStateError = copied.error;
    if (!copied) {
        result.error = GameApplicationCreateError::map_state_copy_failed;
        return result;
    }

    script::ScriptEventMapLoadResult scriptEvents =
        script::loadFreeMapScriptEvents(copied.state);
    result.scriptEventError = scriptEvents.error;
    if (!scriptEvents) {
        result.error = GameApplicationCreateError::script_event_data_parse_failed;
        return result;
    }

    const script::ScriptEventMapInitResult initializedEvents =
        script::initializeFreeMapScriptEvents(scriptEvents.snapshot);
    result.scriptEventInitError = initializedEvents.error;
    if (!initializedEvents) {
        result.error = GameApplicationCreateError::script_event_init_failed;
        return result;
    }

    std::unique_ptr<GameApplication> application =
        std::make_unique<GameApplication>(
            gameSceneId, copied.state, armySlotCount,
            gameHost, managerHost, platformServices);
    if (!application->gameSceneRegistered()) {
        result.error = GameApplicationCreateError::game_scene_registration_failed;
        return result;
    }
    // This factory creates the native Free Map mode, whose Game +0xA7E4
    // selector is exactly 1; the generic GameEngineRuntime default remains
    // separate for Story/other launch paths.
    application->gameRuntime().state().dialogExceptionValue = 1;
    application->gameRuntime().restoreNativeScriptEventSnapshot(scriptEvents.snapshot);

    result.application = std::move(application);
    result.error = GameApplicationCreateError::none;
    return result;
}

GameApplication::~GameApplication() {
    shutdown();
}

bool GameApplication::start(const ApplicationConfig& config) {
    if (!gameSceneRegistered_) {
        return false;
    }
    return platformApplication_.start(config, host_);
}

bool GameApplication::iterate() {
    return platformApplication_.iterate();
}

bool GameApplication::run(const ApplicationConfig& config) {
    if (!start(config)) {
        return false;
    }

    while (platformApplication_.iterate()) {
    }

    platformApplication_.shutdown();
    return true;
}

void GameApplication::shutdown() noexcept {
    platformApplication_.shutdown();
}

bool GameApplication::running() const noexcept {
    return platformApplication_.running();
}

SDL_Window* GameApplication::window() const noexcept {
    return platformApplication_.window();
}

const std::string& GameApplication::lastError() const noexcept {
    if (!constructionError_.empty()) {
        return constructionError_;
    }
    return platformApplication_.lastError();
}

} // namespace hills_and_rivers::platform::sdl3
