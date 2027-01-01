#include "../../platform/sdl3/game_application.hpp"
#include "../../platform/sdl3/free_map_view_host.hpp"

#include <SDL3/SDL.h>

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

namespace {

struct ViewerOptions {
    std::filesystem::path resourceDirectory{};
    std::filesystem::path freeMapPath{};
    std::filesystem::path englishLprojDirectory{};
    std::size_t mapId{31u};
    std::optional<std::uint32_t> enteredStateMask{};
};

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

bool isDecimalNumber(std::string_view text) noexcept {
    if (text.empty()) return false;
    for (const char value : text) {
        if (value < '0' || value > '9') return false;
    }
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

[[nodiscard]] std::filesystem::path pathFromUtf8(
    std::string_view value) {
    return std::filesystem::u8path(value.begin(), value.end());
}

[[nodiscard]] std::filesystem::path absoluteFrom(
    const std::filesystem::path& value,
    const std::filesystem::path& base) {
    if (value.is_absolute()) return value.lexically_normal();
    return (base / value).lexically_normal();
}

[[nodiscard]] std::filesystem::path executableDirectory() {
    // SDL_GetBasePath returns the EXE's directory as a cached UTF-8 string.
    // Do not fall back to current_path(): that would reintroduce the launch-CWD bug.
    const char* basePath = SDL_GetBasePath();
    if (basePath == nullptr || basePath[0] == '\0') return {};
    return pathFromUtf8(basePath).lexically_normal();
}

[[nodiscard]] bool parseViewerOptions(
    int argc,
    char** argv,
    const std::filesystem::path& executableDir,
    const std::filesystem::path& currentDir,
    ViewerOptions& output,
    std::string& error) {
    output.resourceDirectory = executableDir;
    output.freeMapPath = executableDir / "freemap.dat";
    output.englishLprojDirectory = executableDir / "English.lproj";

    int argument = 1;
    bool legacyFileArgument = false;
    bool resourcesWasSet = false;
    bool englishWasSet = false;
    bool sectionWasSet = false;

    // Simple form: viewer.exe [section-id]. No arguments opens section 31.
    // Backward-compatible form: viewer.exe <freemap.dat> <section-id>
    // [English.lproj]. Legacy paths stay relative to the process CWD.
    if (argc > 1 && argv[1][0] != '-') {
        const std::string_view first(argv[1]);
        std::size_t section = 0;
        if (parseMapId(first, section)) {
            output.mapId = section;
            sectionWasSet = true;
            argument = 2;
        } else if (isDecimalNumber(first)) {
            error = "section id must be in range 0..39";
            return false;
        } else {
            if (argc < 3 || !parseMapId(argv[2], output.mapId)) {
                error =
                    "legacy syntax requires <freemap.dat> followed by section-id 0..39";
                return false;
            }
            legacyFileArgument = true;
            output.freeMapPath = absoluteFrom(
                pathFromUtf8(argv[1]), currentDir);
            output.resourceDirectory = output.freeMapPath.parent_path();
            output.englishLprojDirectory =
                output.resourceDirectory / "English.lproj";
            sectionWasSet = true;
            argument = 3;

            if (argument < argc && argv[argument][0] != '-') {
                output.englishLprojDirectory =
                    absoluteFrom(pathFromUtf8(argv[argument]), currentDir);
                englishWasSet = true;
                ++argument;
            }
        }
    }

    for (; argument < argc;) {
        const std::string_view value(argv[argument]);
        if (value == "--help" || value == "-h") {
            error = "help";
            return false;
        }

        if (value == "--resources") {
            if (legacyFileArgument || resourcesWasSet ||
                argument + 1 >= argc) {
                error = "--resources requires one resource-directory path";
                return false;
            }
            output.resourceDirectory = absoluteFrom(
                pathFromUtf8(argv[argument + 1]), executableDir);
            resourcesWasSet = true;
            argument += 2;
            continue;
        }
        if (value == "--english") {
            if (englishWasSet || argument + 1 >= argc) {
                error = "--english requires one English.lproj directory path";
                return false;
            }
            output.englishLprojDirectory =
                pathFromUtf8(argv[argument + 1]);
            englishWasSet = true;
            argument += 2;
            continue;
        }
        if (value == "--section") {
            std::size_t parsedSection = 0;
            if (sectionWasSet || argument + 1 >= argc ||
                !parseMapId(argv[argument + 1], parsedSection)) {
                error = "--section requires one integer from 0 through 39";
                return false;
            }
            output.mapId = parsedSection;
            sectionWasSet = true;
            argument += 2;
            continue;
        }
        if (value == "--entered-state-mask") {
            if (output.enteredStateMask.has_value() ||
                argument + 1 >= argc) {
                error =
                    "--entered-state-mask requires one value in range 0x0..0x0F";
                return false;
            }
            std::uint32_t parsedMask = 0;
            if (!parseEnteredStateMask(argv[argument + 1], parsedMask)) {
                error =
                    "invalid entered-state mask; use decimal or 0x0..0x0F";
                return false;
            }
            output.enteredStateMask = parsedMask;
            argument += 2;
            continue;
        }

        error = "unrecognized or misplaced argument: " + std::string(value);
        return false;
    }

    if (!legacyFileArgument) {
        output.freeMapPath = output.resourceDirectory / "freemap.dat";
    }
    if (englishWasSet && !legacyFileArgument) {
        output.englishLprojDirectory = absoluteFrom(
            output.englishLprojDirectory, output.resourceDirectory);
    } else if (!englishWasSet && !legacyFileArgument) {
        output.englishLprojDirectory =
            output.resourceDirectory / "English.lproj";
    }
    return true;
}

void printUsage() {
    std::fprintf(stderr,
        "Usage (resources beside EXE):\n"
        "  hnr_sdl3_free_map_viewer.exe\n"
        "  hnr_sdl3_free_map_viewer.exe [section-id 0..39]\n"
        "  hnr_sdl3_free_map_viewer.exe --section 31\n"
        "  hnr_sdl3_free_map_viewer.exe --resources <folder> --section 31\n"
        "  hnr_sdl3_free_map_viewer.exe --resources <folder> --section 31 "
        "--english <English.lproj>\n"
        "\n"
        "Legacy form remains supported:\n"
        "  hnr_sdl3_free_map_viewer.exe <freemap.dat> <section-id> [English.lproj]\n"
        "No arguments opens section 31 from the EXE directory.\n");
}

} // namespace

int main(int argc, char** argv) {
    using namespace hills_and_rivers;
    using namespace hills_and_rivers::platform::sdl3;

    const std::filesystem::path executableDir = executableDirectory();
    if (executableDir.empty()) {
        std::fprintf(stderr,
            "SDL could not resolve the directory containing this EXE; "
            "refusing to fall back to the process working directory.\n");
        return 1;
    }
    std::error_code currentPathError;
    const std::filesystem::path currentDir =
        std::filesystem::current_path(currentPathError);
    const std::filesystem::path safeCurrentDir =
        currentPathError ? executableDir : currentDir;

    ViewerOptions options{};
    std::string argumentError;
    if (!parseViewerOptions(
            argc, argv, executableDir, safeCurrentDir,
            options, argumentError)) {
        if (argumentError != "help") {
            std::fprintf(stderr, "%s\n", argumentError.c_str());
        }
        printUsage();
        return argumentError == "help" ? 0 : 2;
    }

    std::error_code resourceError;
    if (!std::filesystem::is_regular_file(
            options.freeMapPath, resourceError) || resourceError) {
        const std::string expected = options.freeMapPath.u8string();
        const std::string resourceRoot = options.resourceDirectory.u8string();
        std::fprintf(stderr,
            "Free Map data file was not found: %s\n"
            "Resolved resource root: %s\n"
            "Expected freemap.dat beside the EXE, or pass --resources <folder>.\n",
            expected.c_str(), resourceRoot.c_str());
        printUsage();
        return 1;
    }

    FreeMapViewHost gameHost;
    if (!gameHost.enableStageConfigScreen()) {
        std::fprintf(stderr, "Could not enable the native Free Map StageConfig step.\\n");
        return 1;
    }
    if (options.enteredStateMask.has_value() &&
        !gameHost.setEnteredStateMaskA7EC(*options.enteredStateMask)) {
        std::fprintf(stderr,
            "Entered-state mask must use only the four Free Map state bits.\n");
        return 2;
    }
    auto created = GameApplication::createFromFreeMapFile(
        options.freeMapPath, options.mapId, 4,
        game::kNativeArmyDataRecordCount,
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
        options.freeMapPath.parent_path();
    gameHost.setMapResourceDirectory(resourceDirectory);
    std::fprintf(stdout, "EXE directory: %s\n",
        executableDir.u8string().c_str());
    std::fprintf(stdout, "Resource root: %s\n",
        resourceDirectory.u8string().c_str());
    std::fprintf(stdout, "Free Map data: %s\n",
        options.freeMapPath.u8string().c_str());
    std::fprintf(stdout, "English localization: %s\n",
        options.englishLprojDirectory.u8string().c_str());

    if (!gameHost.loadNativeTeleporterAnimationResources(resourceDirectory)) {
        std::fprintf(stderr, "Teleporter YAS resources are unavailable: %s\n",
            gameHost.nativeTeleporterAnimationResourceStatus().c_str());
    } else {
        std::fprintf(stderr, "%s\n",
            gameHost.nativeTeleporterAnimationResourceStatus().c_str());
    }

    if (!gameHost.loadNativeItemEffectAnimationResources(resourceDirectory)) {
        std::fprintf(stderr, "native ItemEffect YAS resources are unavailable: %s\n",
            gameHost.nativeItemEffectAnimationResourceStatus().c_str());
    } else {
        std::fprintf(stderr, "%s\n",
            gameHost.nativeItemEffectAnimationResourceStatus().c_str());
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
        options.englishLprojDirectory,
        static_cast<std::int32_t>(options.mapId));
    if (!localization.gameLoaded()) {
        std::fprintf(stderr,
            "English Game.strings is not loaded from %s (status=%d).\n",
            options.englishLprojDirectory.u8string().c_str(),
            static_cast<int>(localization.game));
    }
    if (!localization.commonSentenceLoaded()) {
        std::fprintf(stderr,
            "English CommonSentence.strings is not loaded from %s (status=%d).\n",
            options.englishLprojDirectory.u8string().c_str(),
            static_cast<int>(localization.commonSentence));
    }
    if (!localization.charaLoaded()) {
        std::fprintf(stderr,
            "English Chara.strings is not loaded from %s "
            "(speaker labels will be hidden; status=%d).\n",
            options.englishLprojDirectory.u8string().c_str(),
            static_cast<int>(localization.chara));
    }

    const auto itemLocalization =
        gameHost.loadItemLocalization(options.englishLprojDirectory);
    if (!itemLocalization.ready()) {
        std::fprintf(stderr,
            "English Item.strings / ItemText.strings are not both loaded from %s "
            "(names=%d, descriptions=%d).\n",
            options.englishLprojDirectory.u8string().c_str(),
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
        gameHost.shutdownAudio();
        application.shutdown();
        return 1;
    }
    if (!gameHost.loadNativeGameplaySprites(resourceDirectory)) {
        std::fprintf(stderr,
            "Original Free Map base/infantry sprites unavailable; using debug fallback: %s\\n",
            gameHost.gameplaySpriteStatus().c_str());
    } else {
        std::fprintf(stdout, "%s\\n",
            gameHost.gameplaySpriteStatus().c_str());
    }

    if (!gameHost.audioReady()) {
        std::fprintf(stderr, "Native WAV playback unavailable: %s\n",
            gameHost.audioStatus().c_str());
    } else {
        std::fprintf(stdout, "%s\n", gameHost.audioStatus().c_str());
    }

    if (!gameHost.loadNativeMapTextures()) {
        std::fprintf(stderr, "Native map PVR textures are incomplete: %s\n",
            gameHost.mapTextureStatus().c_str());
    } else {
        std::fprintf(stdout, "%s\n", gameHost.mapTextureStatus().c_str());
    }

    std::printf(
        "Loaded Free Map section %zu through GameApplication. "
        "Native map events and EventDataInit were processed.\n",
        options.mapId);
    if (options.enteredStateMask.has_value()) {
        std::printf("Game +0xA7EC entered-state mask: 0x%02X.\n",
            static_cast<unsigned int>(*options.enteredStateMask));
    } else {
        std::printf(
            "Game +0xA7EC entered-state mask: unavailable; battle rounds remain gated.\n");
    }

    while (application.iterate()) {
        // GameApplicationHost runs Manager -> GameEngineScene -> GameEngineRuntime.
        // Refill the native looping BGM queue during the active game loop.
        gameHost.updateAudio();
    }

    gameHost.destroyRenderer();
    gameHost.shutdownAudio();
    application.shutdown();
    return 0;
}
