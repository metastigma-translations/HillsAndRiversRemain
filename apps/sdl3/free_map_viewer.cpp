#include "../../core/engine/game_engine_scene.hpp"
#include "../../core/engine/manager_runtime.hpp"
#include "../../core/game/map_state.hpp"
#include "../../core/resources/free_map_scenario.hpp"
#include "../../platform/sdl3/free_map_view_host.hpp"
#include "../../platform/sdl3/game_application_host.hpp"
#include "../../platform/sdl3/sdl3_application.hpp"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string_view>
#include <utility>

namespace {

bool parseMapId(std::string_view text, std::size_t& output) {
    std::uint64_t value = 0;
    const auto parsed = std::from_chars(
        text.data(), text.data() + text.size(), value);
    if (parsed.ec != std::errc{} ||
        parsed.ptr != text.data() + text.size() ||
        value >= hills_and_rivers::resources::kFreeMapSectionCount) {
        return false;
    }
    output = static_cast<std::size_t>(value);
    return true;
}

} // namespace

int main(int argc, char** argv) {
    using namespace hills_and_rivers;
    using namespace hills_and_rivers::platform::sdl3;

    if (argc != 3) {
        std::fprintf(stderr,
            "Usage: hnr_sdl3_free_map_viewer <freemap.dat> <section-id 0..39>\n");
        return 2;
    }

    std::size_t mapId = 0;
    if (!parseMapId(argv[2], mapId)) {
        std::fprintf(stderr, "Invalid Free Map section id: %s\n", argv[2]);
        return 2;
    }

    resources::FreeMapScenario scenario;
    const auto resourceError = scenario.loadFromFile(
        std::filesystem::path(argv[1]), mapId);
    if (!scenario.loaded()) {
        std::fprintf(stderr, "Could not load Free Map section %zu (error %d)\n",
            mapId, static_cast<int>(resourceError));
        return 1;
    }

    const game::MapStateCopyResult copied = game::copyMapState(scenario);
    if (!copied) {
        std::fprintf(stderr, "Could not copy Free Map section %zu (error %d)\n",
            mapId, static_cast<int>(copied.error));
        return 1;
    }

    engine::GameEngineRuntime runtime(copied.state, game::kNativeArmyDataRecordCount);
    engine::ManagerRuntime manager;
    FreeMapViewHost gameHost;
    gameHost.attachRuntime(runtime);

    constexpr std::int32_t kGameSceneId = 4;
    auto gameScene = std::make_shared<engine::GameEngineScene>(
        runtime, gameHost);
    if (!manager.registerScene(kGameSceneId, gameScene)) {
        std::fprintf(stderr, "Could not register the Game scene\n");
        return 1;
    }
    manager.setActiveSceneId(kGameSceneId);

    GameApplicationHost applicationHost(manager, gameHost, gameHost);
    Application application;
    ApplicationConfig config{};
    config.title = "Hills and Rivers Remain - Free Map";
    config.width = 1200;
    config.height = 900;

    if (!application.start(config, applicationHost)) {
        std::fprintf(stderr, "SDL3 startup failed: %s\n",
            application.lastError().c_str());
        return 1;
    }
    if (!gameHost.attachWindow(application.window())) {
        std::fprintf(stderr, "SDL3 renderer startup failed: %s\n",
            gameHost.lastRendererError().c_str());
        application.shutdown();
        return 1;
    }

    std::printf(
        "Loaded Free Map section %zu: %zu occupied bases. "
        "This build renders the native base/road graph and route selection preview.\n",
        mapId, copied.state.occupiedBaseCount());

    while (application.iterate()) {
        // The GameEngineScene update/draw order is driven by Manager through
        // GameApplicationHost::onFrame().
    }

    gameHost.destroyRenderer();
    application.shutdown();
    return 0;
}
