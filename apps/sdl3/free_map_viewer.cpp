#include "../../platform/sdl3/game_application.hpp"
#include "../../platform/sdl3/free_map_view_host.hpp"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string_view>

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

bool parseEnteredStateMask(
    std::string_view text, std::uint32_t& output) {
    int base = 10;
    if (text.size() >= 2u && text[0] == '0' &&
        (text[1] == 'x' || text[1] == 'X')) {
        text.remove_prefix(2u);
        base = 16;
    }
    if (text.empty()) return false;
    std::uint32_t value = 0;
    const auto parsed = std::from_chars(
        text.data(), text.data() + text.size(), value, base);
    if (parsed.ec != std::errc{} ||
        parsed.ptr != text.data() + text.size() ||
        (value & ~std::uint32_t{0x0F}) != 0u) {
        return false;
    }
    output = value;
    return true;
}

} // namespace

int main(int argc, char** argv) {
    using namespace hills_and_rivers;
    using namespace hills_and_rivers::platform::sdl3;

    if (argc < 3 || argc > 6) {
        std::fprintf(stderr,
            "Usage: hnr_sdl3_free_map_viewer <freemap.dat> <section-id 0..39> "
            "[English.lproj] [--entered-state-mask 0x0F]\n");
        return 2;
    }

    std::size_t mapId = 0;
    if (!parseMapId(argv[2], mapId)) {
        std::fprintf(stderr, "Invalid Free Map section id: %s\n", argv[2]);
        return 2;
    }

    std::filesystem::path englishLprojDirectory =
        std::filesystem::path(argv[1]).parent_path() / "English.lproj";
    bool customEnglishDirectory = false;
    std::optional<std::uint32_t> enteredStateMask{};
    for (int argument = 3; argument < argc;) {
        const std::string_view value(argv[argument]);
        if (value == "--entered-state-mask") {
            if (enteredStateMask.has_value() || argument + 1 >= argc) {
                std::fprintf(stderr,
                    "--entered-state-mask requires one value in range 0x0..0x0F.\n");
                return 2;
            }
            std::uint32_t parsedMask = 0;
            if (!parseEnteredStateMask(argv[argument + 1], parsedMask)) {
                std::fprintf(stderr,
                    "Invalid entered-state mask '%s'; use decimal or 0x0..0x0F.\n",
                    argv[argument + 1]);
                return 2;
            }
            enteredStateMask = parsedMask;
            argument += 2;
            continue;
        }
        if (!value.empty() && value[0] == '-') {
            std::fprintf(stderr, "Unknown option: %s\n", argv[argument]);
            return 2;
        }
        if (customEnglishDirectory) {
            std::fprintf(stderr, "Only one English.lproj path may be supplied.\n");
            return 2;
        }
        englishLprojDirectory = std::filesystem::path(argv[argument]);
        customEnglishDirectory = true;
        ++argument;
    }

    FreeMapViewHost gameHost;
    if (enteredStateMask.has_value() &&
        !gameHost.setEnteredStateMaskA7EC(*enteredStateMask)) {
        std::fprintf(stderr, "Entered-state mask must use only the four Free Map state bits.\n");
        return 2;
    }
    auto created = GameApplication::createFromFreeMapFile(
        argv[1], mapId, 4, game::kNativeArmyDataRecordCount,
        gameHost, gameHost, gameHost);
    if (!created) {
        std::fprintf(stderr,
            "Free Map startup failed (error=%d, resource=%d, map=%d, "
            "events=%d, event-init=%d, SaveData::Skip=%d)\n",
            static_cast<int>(created.error),
            static_cast<int>(created.scenarioError),
            static_cast<int>(created.mapStateError),
            static_cast<int>(created.scriptEventError),
            static_cast<int>(created.scriptEventInitError),
            static_cast<int>(created.saveDataSkipLoadStatus));
        return 1;
    }

    GameApplication& application = *created.application;
    if (!gameHost.attachRuntime(application.gameRuntime())) {
        std::fprintf(stderr, "Free Map runtime startup failed: %s\n",
            gameHost.lastRuntimeAttachError().c_str());
        return 1;
    }

    const std::filesystem::path resourceDirectory =
        std::filesystem::path(argv[1]).parent_path();
    if (!gameHost.loadNativeTeleporterAnimationResources(resourceDirectory)) {
        std::fprintf(stderr, "Teleporter YAS resources are unavailable: %s\n",
            gameHost.nativeTeleporterAnimationResourceStatus().c_str());
    } else {
        std::fprintf(stderr, "%s\n",
            gameHost.nativeTeleporterAnimationResourceStatus().c_str());
    }

    if (!gameHost.loadNativeCannonAnimationResources(resourceDirectory)) {
        std::fprintf(stderr, "Cannon YAS resources are unavailable: %s\n",
            gameHost.nativeCannonAnimationResourceStatus().c_str());
    } else {
        std::fprintf(stderr, "%s\n",
            gameHost.nativeCannonAnimationResourceStatus().c_str());
    }

    if (!gameHost.loadNativeBombAnimationResources(resourceDirectory)) {
        std::fprintf(stderr, "BombAnimation YAS resources are unavailable: %s\n",
            gameHost.nativeBombAnimationResourceStatus().c_str());
    } else {
        std::fprintf(stderr, "%s\n",
            gameHost.nativeBombAnimationResourceStatus().c_str());
    }

    if (!gameHost.loadNativeLavaCannonAnimationResources(resourceDirectory)) {
        std::fprintf(stderr, "Lava Cannon YAS resources are unavailable: %s\n",
            gameHost.nativeLavaCannonAnimationResourceStatus().c_str());
    } else {
        std::fprintf(stderr, "%s\n",
            gameHost.nativeLavaCannonAnimationResourceStatus().c_str());
    }

    const auto localization = gameHost.loadEnglishLocalization(
        englishLprojDirectory, static_cast<std::int32_t>(mapId));
    if (!localization.gameLoaded()) {
        std::fprintf(stderr,
            "English Game.strings is not loaded from %s (status=%d).\n",
            englishLprojDirectory.string().c_str(),
            static_cast<int>(localization.game));
    }
    if (!localization.commonSentenceLoaded()) {
        std::fprintf(stderr,
            "English CommonSentence.strings is not loaded from %s (status=%d).\n",
            englishLprojDirectory.string().c_str(),
            static_cast<int>(localization.commonSentence));
    }

    if (!localization.charaLoaded()) {
        std::fprintf(stderr,
            "English Chara.strings is not loaded from %s (speaker labels will be hidden; status=%d).\n",
            englishLprojDirectory.string().c_str(),
            static_cast<int>(localization.chara));
    }

    const auto itemLocalization =
        gameHost.loadItemLocalization(englishLprojDirectory);
    if (!itemLocalization.ready()) {
        std::fprintf(stderr,
            "English Item.strings / ItemText.strings are not both loaded from %s "
            "(names=%d, descriptions=%d).\n",
            englishLprojDirectory.string().c_str(),
            static_cast<int>(itemLocalization.names),
            static_cast<int>(itemLocalization.descriptions));
    }

    ApplicationConfig config{};
    config.title = "Hills and Rivers Remain - Free Map";
    config.width = 1200;
    config.height = 900;

    if (!application.start(config)) {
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
        "Loaded Free Map section %zu through GameApplication. "
        "Native map events and EventDataInit were processed.\n",
        mapId);
    if (enteredStateMask.has_value()) {
        std::printf("Game +0xA7EC entered-state mask: 0x%02X.\n",
            static_cast<unsigned int>(*enteredStateMask));
    } else {
        std::printf("Game +0xA7EC entered-state mask: unavailable; battle rounds remain gated.\n");
    }

    while (application.iterate()) {
        // GameApplicationHost runs Manager -> GameEngineScene -> GameEngineRuntime.
    }

    gameHost.destroyRenderer();
    application.shutdown();
    return 0;
}
