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
