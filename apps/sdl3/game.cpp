#include "../../platform/sdl3/game_application.hpp"
#include "../../platform/sdl3/sdl3_application.hpp"
#include "../../platform/sdl3/title_menu_help_text.hpp"
#include "../../platform/sdl3/title_menu_layout.hpp"
#include "../../platform/sdl3/windows_event_text_rasterizer.hpp"
#include "../../platform/sdl3/free_map_view_host.hpp"
#include "../../platform/sdl3/sdl3_png_texture.hpp"
#include "../../platform/sdl3/sdl3_audio_host.hpp"
#include "../../platform/sdl3/audio_volume_preference_store.hpp"
#include "../../core/resources/native_audio_volume.hpp"
#include "../../core/game/free_map_item_inventory_runtime.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_touch.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include <utility>

namespace {

using hills_and_rivers::platform::sdl3::FreeMapViewHost;
using hills_and_rivers::platform::sdl3::Sdl3AudioHost;
using hills_and_rivers::platform::sdl3::Sdl3AudioVolumePreferenceStore;
using hills_and_rivers::platform::sdl3::Sdl3CommonConfigPreferences;
using hills_and_rivers::platform::sdl3::TitleMenuHelpText;
using hills_and_rivers::resources::BinaryPlistStringTableStatus;
using hills_and_rivers::platform::sdl3::GameApplication;
using hills_and_rivers::platform::sdl3::GameApplicationCreateError;
using hills_and_rivers::platform::sdl3::ApplicationConfig;
using hills_and_rivers::platform::sdl3::isWindowFullscreenShortcut;
using hills_and_rivers::platform::sdl3::toggleWindowFullscreen;
using hills_and_rivers::resources::BinaryPlistStringTable;

constexpr int kWindowWidth = 960;
constexpr int kWindowHeight = 640;
constexpr std::int32_t kStorySceneId = 4;
constexpr std::size_t kStoryStageCount = 10;
// The native Story factory accepts the twelve confirmed General IDs
// represented by the original General table; keep the picker inside that range.
constexpr std::int32_t kGeneralCount =
    static_cast<std::int32_t>(
        hills_and_rivers::game::native_free_map_item_detail::kGeneralIdCount);
constexpr std::size_t kArmySlotCount = 30;

struct MenuTexture {
    SDL_Texture* texture{nullptr};
    int width{0};
    int height{0};

    void destroy() noexcept {
        if (texture != nullptr) {
            SDL_DestroyTexture(texture);
            texture = nullptr;
        }
        width = 0;
        height = 0;
    }
};

bool loadPngTexture(
    SDL_Renderer* renderer,
    const std::filesystem::path& path,
    MenuTexture& output) {
    output.destroy();
    auto loaded = hills_and_rivers::platform::sdl3::loadSdlPngTexture(
        renderer, path, SDL_SCALEMODE_LINEAR);
    if (!loaded) {
        std::fprintf(stderr, "%s\n", loaded.error.c_str());
        return false;
    }
    output.width = loaded.width;
    output.height = loaded.height;
    output.texture = loaded.texture;
    return true;
}

void drawTexture(
    SDL_Renderer* renderer,
    const MenuTexture& texture,
    const SDL_FRect& destination,
    Uint8 alpha = 255) {
    if (renderer == nullptr || texture.texture == nullptr) return;
    (void)SDL_SetTextureAlphaMod(texture.texture, alpha);
    (void)SDL_RenderTexture(renderer, texture.texture, nullptr, &destination);
    (void)SDL_SetTextureAlphaMod(texture.texture, 255);
}

void drawTextureRegion(
    SDL_Renderer* renderer,
    const MenuTexture& texture,
    const SDL_FRect& source,
    const SDL_FRect& destination,
    Uint8 alpha = 255) {
    if (renderer == nullptr || texture.texture == nullptr) return;
    (void)SDL_SetTextureAlphaMod(texture.texture, alpha);
    (void)SDL_RenderTexture(renderer, texture.texture, &source, &destination);
    (void)SDL_SetTextureAlphaMod(texture.texture, 255);
}

bool createRasterizedTextTexture(
    SDL_Renderer* renderer,
    std::string_view text,
    int fontPixelHeight,
    MenuTexture& output) {
    output.destroy();
    if (renderer == nullptr || text.empty()) return false;
    const auto raster =
        hills_and_rivers::platform::sdl3::WindowsEventTextRasterizer::
            rasterizeUtf8(text, fontPixelHeight);
    if (!raster.has_value() || raster->rgba.empty() ||
        raster->width <= 0 || raster->height <= 0) {
        return false;
    }

    SDL_Texture* texture = SDL_CreateTexture(
        renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
        raster->width, raster->height);
    if (texture == nullptr ||
        !SDL_UpdateTexture(
            texture, nullptr, raster->rgba.data(), raster->width * 4)) {
        if (texture != nullptr) SDL_DestroyTexture(texture);
        return false;
    }
    (void)SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    (void)SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR);
    output.texture = texture;
    output.width = raster->width;
    output.height = raster->height;
    return true;
}

void drawConfigText(
    SDL_Renderer* renderer,
    const MenuTexture& texture,
    float x,
    float y) {
    if (renderer == nullptr || texture.texture == nullptr) return;
    const SDL_FRect destination{
        x, y, static_cast<float>(texture.width),
        static_cast<float>(texture.height)
    };
    SDL_FRect shadow = destination;
    shadow.x += 1.0F;
    shadow.y += 1.0F;
    (void)SDL_SetTextureColorMod(texture.texture, 0, 0, 0);
    (void)SDL_SetTextureAlphaMod(texture.texture, 160);
    (void)SDL_RenderTexture(renderer, texture.texture, nullptr, &shadow);
    (void)SDL_SetTextureColorMod(texture.texture, 255, 255, 255);
    (void)SDL_SetTextureAlphaMod(texture.texture, 255);
    drawTexture(renderer, texture, destination);
}

bool rasterizeTitleHelpText(
    SDL_Renderer* renderer,
    std::string_view value,
    std::array<MenuTexture, 4>& output,
    std::size_t& outputCount) {
    outputCount = 0u;
    for (MenuTexture& line : output) line.destroy();
    if (renderer == nullptr || value.empty()) return false;

    std::size_t cursor = 0u;
    while (cursor < value.size() && outputCount < output.size()) {
        const std::size_t lineEnd = value.find('\n', cursor);
        const std::size_t end = lineEnd == std::string_view::npos
            ? value.size() : lineEnd;
        std::size_t trimmedEnd = end;
        while (trimmedEnd > cursor &&
               (value[trimmedEnd - 1u] == ' ' ||
                value[trimmedEnd - 1u] == '\t' ||
                value[trimmedEnd - 1u] == '\r')) {
            --trimmedEnd;
        }

        const std::string_view line =
            value.substr(cursor, trimmedEnd - cursor);
        if (!line.empty()) {
            const auto raster =
                hills_and_rivers::platform::sdl3::
                    WindowsEventTextRasterizer::rasterizeUtf8(line, 14);
            if (!raster.has_value() || raster->rgba.empty()) {
                for (MenuTexture& created : output) created.destroy();
                outputCount = 0u;
                return false;
            }

            SDL_Texture* texture = SDL_CreateTexture(
                renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
                raster->width, raster->height);
            if (texture == nullptr ||
                !SDL_UpdateTexture(
                    texture, nullptr, raster->rgba.data(),
                    raster->width * 4)) {
                if (texture != nullptr) SDL_DestroyTexture(texture);
                for (MenuTexture& created : output) created.destroy();
                outputCount = 0u;
                return false;
            }
            (void)SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
            (void)SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR);
            output[outputCount].texture = texture;
            output[outputCount].width = raster->width;
            output[outputCount].height = raster->height;
            ++outputCount;
        }

        if (lineEnd == std::string_view::npos) break;
        cursor = lineEnd + 1u;
    }
    return outputCount > 0u;
}

void drawTitleHelpText(
    SDL_Renderer* renderer,
    const std::array<MenuTexture, 4>& lines,
    std::size_t lineCount) {
    if (renderer == nullptr) return;

    // Scene::TitlePicker::drawHelpText() draws the text texture at (224,246).
    constexpr float kNativeTextX = 224.0F;
    constexpr float kNativeTextY = 246.0F;
    constexpr float kLineAdvance = 17.0F;
    for (std::size_t index = 0; index < lineCount; ++index) {
        const MenuTexture& line = lines[index];
        if (line.texture == nullptr) continue;
        drawTexture(renderer, line, SDL_FRect{
            kNativeTextX,
            kNativeTextY + static_cast<float>(index) * kLineAdvance,
            static_cast<float>(line.width),
            static_cast<float>(line.height)
        });
    }
}

void drawCenteredText(
    SDL_Renderer* renderer,
    float centerX,
    float y,
    const std::string& value) {
    if (renderer == nullptr) return;
    const float estimatedWidth = static_cast<float>(value.size()) * 8.0F;
    (void)SDL_RenderDebugText(
        renderer, centerX - estimatedWidth * 0.5F, y, value.c_str());
}

void drawMenuButton(
    SDL_Renderer* renderer,
    const SDL_FRect& rect,
    std::string_view label,
    bool selected,
    bool enabled = true,
    const MenuTexture* buttonArt = nullptr) {
    if (renderer == nullptr) return;
    if (buttonArt != nullptr && buttonArt->texture != nullptr) {
        drawTexture(renderer, *buttonArt, rect,
            static_cast<Uint8>(selected ? 255 : 205));
    } else {
        if (selected) {
            (void)SDL_SetRenderDrawColor(renderer, 105, 78, 42, 238);
        } else {
            (void)SDL_SetRenderDrawColor(renderer, 18, 24, 35, 218);
        }
        (void)SDL_RenderFillRect(renderer, &rect);
    }
    if (selected) {
        (void)SDL_SetRenderDrawColor(renderer, 245, 215, 155, 255);
    } else {
        (void)SDL_SetRenderDrawColor(renderer, 139, 151, 167, 255);
    }
    (void)SDL_RenderRect(renderer, &rect);
    const std::string text(label);
    const float width = static_cast<float>(text.size()) * 8.0F;
    (void)SDL_SetRenderDrawColor(
        renderer,
        enabled ? 246 : 130,
        enabled ? 235 : 136,
        enabled ? 211 : 146,
        255);
    (void)SDL_RenderDebugText(
        renderer,
        rect.x + (rect.w - width) * 0.5F,
        rect.y + (rect.h - 8.0F) * 0.5F,
        text.c_str());
}

void drawTitleOptionSwitch(
    SDL_Renderer* renderer,
    const MenuTexture& texture,
    const SDL_FRect& nativeTouchRect,
    bool enabled) {
    if (renderer == nullptr || texture.texture == nullptr) return;

    // Native sound_switch.png has a 102x37 gold frame and a lower strip
    // containing ON text, the movable thumb, and OFF text. Draw the active
    // state label and thumb from their original atlas regions.
    constexpr SDL_FRect frameSource{0.0F, 0.0F, 102.0F, 37.0F};
    constexpr SDL_FRect onLabelSource{0.0F, 64.0F, 52.0F, 27.0F};
    constexpr SDL_FRect knobSource{52.0F, 64.0F, 64.0F, 27.0F};
    constexpr SDL_FRect offLabelSource{
        hills_and_rivers::resources::kNativeConfigSwitchOffLabelAtlasX,
        64.0F, 64.0F, 27.0F
    };
    drawTextureRegion(renderer, texture, frameSource, nativeTouchRect);

    constexpr float knobWidth =
        hills_and_rivers::resources::kNativeConfigSwitchKnobWidth;
    constexpr float knobHeight =
        hills_and_rivers::resources::kNativeConfigSwitchKnobHeight;
    constexpr float knobTravel = 38.0F;
    const float knobY = nativeTouchRect.y +
        (nativeTouchRect.h - knobHeight) * 0.5F;

    if (enabled) {
        drawTextureRegion(renderer, texture, onLabelSource, SDL_FRect{
            nativeTouchRect.x, knobY, 52.0F, knobHeight
        });
        drawTextureRegion(renderer, texture, knobSource, SDL_FRect{
            nativeTouchRect.x + knobTravel, knobY, knobWidth, knobHeight
        });
    } else {
        drawTextureRegion(renderer, texture, offLabelSource, SDL_FRect{
            nativeTouchRect.x + knobTravel, knobY, 64.0F, knobHeight
        });
        drawTextureRegion(renderer, texture, knobSource, SDL_FRect{
            nativeTouchRect.x, knobY, knobWidth, knobHeight
        });
    }
}

void drawTitleOptionBack(
    SDL_Renderer* renderer,
    const MenuTexture& texture,
    const SDL_FRect& destination,
    bool selected) {
    if (renderer == nullptr || texture.texture == nullptr) return;
    // Each half of the 256x64 atlas is one complete native Back state.
    const SDL_FRect source{
        selected ? 128.0F : 0.0F, 0.0F, 128.0F, 64.0F
    };
    drawTextureRegion(renderer, texture, source, destination);
}

void drawTitleOptionSlider(
    SDL_Renderer* renderer,
    const MenuTexture& seekbar,
    const SDL_FRect& rect,
    float volume) {
    if (renderer == nullptr) return;
    const float clamped =
        hills_and_rivers::resources::clampNativeCommonAudioVolume(volume);
    const float knobWidth =
        hills_and_rivers::resources::kNativeAudioSliderKnobWidth;
    const float knobX = rect.x + (rect.w - knobWidth) * clamped;
    const SDL_FRect trackDestination{
        rect.x, rect.y + (rect.h - 12.0F) * 0.5F, rect.w, 12.0F
    };
    const SDL_FRect fillDestination{
        rect.x, trackDestination.y,
        std::clamp(knobX + knobWidth * 0.5F - rect.x, 0.0F, rect.w), 12.0F
    };
    const SDL_FRect thumbDestination{
        knobX - 5.0F, rect.y - 5.0F, 26.0F, 26.0F
    };
    if (seekbar.texture != nullptr) {
        drawTextureRegion(renderer, seekbar,
            SDL_FRect{0.0F, 26.0F, 24.0F, 12.0F}, trackDestination);
        if (fillDestination.w > 0.0F) {
            drawTextureRegion(renderer, seekbar,
                SDL_FRect{0.0F, 38.0F, 24.0F, 10.0F}, fillDestination);
        }
        drawTextureRegion(renderer, seekbar,
            SDL_FRect{0.0F, 0.0F, 26.0F, 26.0F}, thumbDestination);
    } else {
        const SDL_FRect track{
            rect.x, rect.y + (rect.h - 6.0F) * 0.5F, rect.w, 6.0F
        };
        const SDL_FRect fill{
            rect.x, track.y,
            std::clamp(knobX + knobWidth * 0.5F - rect.x, 0.0F, rect.w),
            track.h
        };
        (void)SDL_SetRenderDrawColor(renderer, 72, 83, 101, 255);
        (void)SDL_RenderFillRect(renderer, &track);
        (void)SDL_SetRenderDrawColor(renderer, 216, 184, 116, 255);
        (void)SDL_RenderFillRect(renderer, &fill);
        const SDL_FRect knob{
            knobX, rect.y + (rect.h - knobWidth) * 0.5F,
            knobWidth, knobWidth
        };
        (void)SDL_SetRenderDrawColor(renderer, 240, 222, 181, 255);
        (void)SDL_RenderFillRect(renderer, &knob);
    }
}

struct TitleAssets {
    MenuTexture cursor{};
    MenuTexture logo{};
    MenuTexture copyright{};
    MenuTexture helpFrame{};
    TitleMenuHelpText helpText{};
    std::array<MenuTexture, 4> helpTextLines{};
    std::size_t helpTextLineCount{0u};
    std::int32_t helpTextMode{-1};
    MenuTexture storyLoadButton{};
    MenuTexture modeSelect001{};
    MenuTexture modeSelect002{};
    MenuTexture modeSelect004{};
    MenuTexture soundSeekbar{};
    MenuTexture soundFace{};
    MenuTexture soundSwitch{};
    MenuTexture optionsBack{};
    BinaryPlistStringTable configStrings{};
    MenuTexture configVolumeText{};
    MenuTexture configBgmText{};
    std::array<MenuTexture, 2> configPriorityText{};
    MenuTexture configSeText{};
    MenuTexture configRotateText{};

    void destroy() noexcept {
        cursor.destroy();
        logo.destroy();
        copyright.destroy();
        helpFrame.destroy();
        for (MenuTexture& line : helpTextLines) line.destroy();
        helpTextLineCount = 0u;
        helpTextMode = -1;
        storyLoadButton.destroy();
        modeSelect001.destroy();
        modeSelect002.destroy();
        modeSelect004.destroy();
        soundSeekbar.destroy();
        soundFace.destroy();
        soundSwitch.destroy();
        optionsBack.destroy();
        configVolumeText.destroy();
        configBgmText.destroy();
        for (MenuTexture& line : configPriorityText) line.destroy();
        configSeText.destroy();
        configRotateText.destroy();
    }
};

bool createConfigTextAssets(
    SDL_Renderer* renderer,
    TitleAssets& assets) {
    const auto volume = assets.configStrings.find("Volume");
    const auto bgm = assets.configStrings.find("Bgm");
    const auto priority = assets.configStrings.find("Priority");
    const auto effects = assets.configStrings.find("Se");
    const auto rotate = assets.configStrings.find("Rotate");
    if (!volume || !bgm || !priority || !effects || !rotate) return false;

    const std::size_t lineBreak = priority->find_first_of("\r\n");
    if (lineBreak == std::string_view::npos) return false;
    const std::string_view firstLine = priority->substr(0, lineBreak);
    std::size_t secondStart = lineBreak;
    while (secondStart < priority->size() &&
           ((*priority)[secondStart] == '\r' ||
            (*priority)[secondStart] == '\n')) {
        ++secondStart;
    }
    const std::string_view secondLine = priority->substr(secondStart);
    return createRasterizedTextTexture(
               renderer, *volume, 16, assets.configVolumeText) &&
        createRasterizedTextTexture(
               renderer, *bgm, 16, assets.configBgmText) &&
        createRasterizedTextTexture(
               renderer, firstLine, 10, assets.configPriorityText[0]) &&
        createRasterizedTextTexture(
               renderer, secondLine, 10, assets.configPriorityText[1]) &&
        createRasterizedTextTexture(
               renderer, *effects, 16, assets.configSeText) &&
        createRasterizedTextTexture(
               renderer, *rotate, 16, assets.configRotateText);
}

bool loadTitleAssets(
    SDL_Renderer* renderer,
    const std::filesystem::path& resourceRoot,
    TitleAssets& assets) {
    const auto english = resourceRoot / "English.lproj";
    const bool logo = loadPngTexture(
        renderer, resourceRoot / "logo.png", assets.logo);
    const bool copyright = loadPngTexture(
        renderer, resourceRoot / "copyright.png", assets.copyright);
    const bool cursor = loadPngTexture(
        renderer, resourceRoot / "title_cursor_001.png", assets.cursor);
    const bool helpFrame = loadPngTexture(
        renderer, resourceRoot / "title_help_frame.png", assets.helpFrame);
    const bool storyLoadButton = loadPngTexture(
        renderer, english / "load_button.png", assets.storyLoadButton);
    const bool mode001 = loadPngTexture(
        renderer, english / "title_mode_select_001.png",
        assets.modeSelect001);
    const bool mode002 = loadPngTexture(
        renderer, english / "title_mode_select_002.png",
        assets.modeSelect002);
    const bool mode004 = loadPngTexture(
        renderer, english / "title_mode_select_004.png",
        assets.modeSelect004);
    // Options uses the original loose resource files from the expanded app
    // tree. The game opens these PNGs directly beside the executable and in
    // English.lproj; no ZIP lookup, extraction or embedded duplicate is used.
    const bool soundSeekbar = loadPngTexture(
        renderer, resourceRoot / "sound_seekbar.png", assets.soundSeekbar);
    const bool soundFace = loadPngTexture(
        renderer, resourceRoot / "sound_face.png", assets.soundFace);
    const bool soundSwitch = loadPngTexture(
        renderer, english / "sound_switch.png", assets.soundSwitch);
    const bool optionsBack = loadPngTexture(
        renderer, english / "freemap_back_button.png", assets.optionsBack);
    const bool helpText = assets.helpText.loadFile(
        english / "ExplainMode.strings") ==
        BinaryPlistStringTableStatus::success;
    const bool configStrings = assets.configStrings.loadFile(
        english / "Config.strings") ==
        BinaryPlistStringTableStatus::success;
    const bool configText = configStrings &&
        createConfigTextAssets(renderer, assets);
    if (!helpText) {
        std::fprintf(stderr,
            "Unable to load English.lproj/ExplainMode.strings for the title menu.\\n");
    }
    if (!configText) {
        std::fprintf(stderr,
            "Unable to load/rasterize native English.lproj/Config.strings.\\n");
    }
    return logo && copyright && cursor && helpFrame && storyLoadButton &&
        mode001 && mode002 && mode004 && soundSeekbar && soundFace &&
        soundSwitch && optionsBack && helpText && configText;
}

enum class MenuAction {
    exit,
    story,
    freeMap
};

struct TitleSelection {
    MenuAction action{MenuAction::exit};
    std::int32_t generalId{0};
};

bool pointInside(float x, float y, const SDL_FRect& rect) noexcept {
    return x >= rect.x && x <= rect.x + rect.w &&
           y >= rect.y && y <= rect.y + rect.h;
}

std::optional<TitleSelection> runTitleMenu(
    const std::filesystem::path& resourceRoot) {
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        std::fprintf(stderr, "Title SDL startup failed: %s\n", SDL_GetError());
        return std::nullopt;
    }

    SDL_Window* window = SDL_CreateWindow(
        "Hills and Rivers Remain", kWindowWidth, kWindowHeight,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (window == nullptr) {
        std::fprintf(stderr, "Title window creation failed: %s\n", SDL_GetError());
        SDL_Quit();
        return std::nullopt;
    }

    // The title window now uses the same native 480x320 logical canvas as
    // title_mov.yas. FreeMapViewHost owns the SDL renderer and native YAS
    // texture path instead of creating a separate debug-only renderer.
    FreeMapViewHost titleHost;
    if (!titleHost.attachWindow(window)) {
        std::fprintf(stderr, "Title renderer creation failed: %s\n",
            titleHost.lastRendererError().c_str());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return std::nullopt;
    }
    SDL_Renderer* renderer = titleHost.renderer();
    if (renderer == nullptr ||
        !SDL_SetRenderLogicalPresentation(
            renderer, 480, 320, SDL_LOGICAL_PRESENTATION_LETTERBOX)) {
        std::fprintf(stderr, "Title logical canvas setup failed: %s\n",
            SDL_GetError());
        titleHost.destroyRenderer();
        SDL_DestroyWindow(window);
        SDL_Quit();
        return std::nullopt;
    }

    TitleAssets assets{};
    if (!loadTitleAssets(renderer, resourceRoot, assets)) {
        std::fprintf(stderr,
            "Original Boot/Title artwork could not be loaded: %s\n",
            SDL_GetError());
        assets.destroy();
        titleHost.destroyRenderer();
        SDL_DestroyWindow(window);
        SDL_Quit();
        return std::nullopt;
    }
    if (!titleHost.loadTitleAnimation(resourceRoot)) {
        std::fprintf(stderr, "Original title animation failed: %s\n",
            titleHost.titleAnimationStatus().c_str());
        assets.destroy();
        titleHost.destroyRenderer();
        SDL_DestroyWindow(window);
        SDL_Quit();
        return std::nullopt;
    }

    std::optional<TitleSelection> result;
    bool running = true;

    // Boot::drawLogo() draws the publisher logo alone. The native copyright
    // texture belongs to Scene::Title::drawCopyright(), called by drawPicker().
    for (int tick = 0; tick < 48 && running; ++tick) {
        SDL_Event event{};
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                running = false;
                result = TitleSelection{MenuAction::exit, 0};
            } else if (event.type == SDL_EVENT_KEY_DOWN &&
                       isWindowFullscreenShortcut(event.key)) {
                if (!toggleWindowFullscreen(window)) {
                    std::fprintf(stderr, "Fullscreen toggle failed: %s\n",
                        SDL_GetError());
                }
            }
        }
        if (!running) break;

        const Uint8 fade = tick < 18
            ? static_cast<Uint8>(std::min(255, tick * 15))
            : (tick >= 38
                ? static_cast<Uint8>(std::max(0, 255 - (tick - 38) * 25))
                : static_cast<Uint8>(255));
        (void)SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        (void)SDL_RenderClear(renderer);

        const auto logoRect =
            hills_and_rivers::platform::sdl3::titleBootLogoGeometry(
                static_cast<float>(assets.logo.width),
                static_cast<float>(assets.logo.height));
        drawTexture(renderer, assets.logo,
            SDL_FRect{
                logoRect.x, logoRect.y,
                logoRect.width, logoRect.height
            },
            fade);
        SDL_RenderPresent(renderer);
        SDL_Delay(33);
    }

    Sdl3AudioVolumePreferenceStore audioPreferenceStore;
    bool audioPreferenceStoreReady = false;
    char* preferencePath = SDL_GetPrefPath(
        "metastigma-translations", "HillsAndRiversRemain");
    if (preferencePath != nullptr) {
        audioPreferenceStore = Sdl3AudioVolumePreferenceStore(
            std::filesystem::path(preferencePath));
        SDL_free(preferencePath);
        audioPreferenceStoreReady = true;
    }
    Sdl3CommonConfigPreferences audioPreferences{};
    if (const auto stored = audioPreferenceStore.loadPreferences()) {
        audioPreferences = *stored;
    }
    bool optionsSaveFailed = false;

    // Apply persisted CommonConfig before title BGM starts. The gameplay host
    // will load the same preference record when Story or Free Map is opened.
    Sdl3AudioHost titleAudio;
    if (titleAudio.initialize(resourceRoot)) {
        (void)titleAudio.setNativeVolume(audioPreferences.volume);
        (void)titleAudio.setBackgroundMusicEnabled(audioPreferences.bgmEnabled);
        (void)titleAudio.setSoundEffectsEnabled(audioPreferences.soundEffectsEnabled);
        if (!titleAudio.playBackgroundMusic(0)) {
            std::fprintf(stderr, "Title BGM unavailable: %s\n",
                titleAudio.lastError().c_str());
        }
    } else {
        std::fprintf(stderr, "Title audio unavailable: %s\n",
            titleAudio.lastError().c_str());
    }

    // TitlePicker::createList filters SaveData::Mode in its native order.
    // The iOS NSUserDefaults preference record is still not bridged on Windows;
    // these first-launch defaults reproduce the public original title screen.
    const std::vector<std::int32_t> nativeModeIds =
        hills_and_rivers::platform::sdl3::buildTitleMenuModeList(
            hills_and_rivers::platform::sdl3::TitleModeFlags{});
    constexpr SDL_FRect nativeStartButton{
        221.0F, 187.0F, 256.0F, 64.0F
    };
    // StoryMenu's original load_button atlas has three 256x64
    // labelled rows. Keep this SDL arrangement within the native 480x320
    // title canvas; native pixel-exact child layout is still being ported.
    constexpr std::array<SDL_FRect, 3> storyMenuButtons{{
        {212.0F, 64.0F, 256.0F, 64.0F},
        {212.0F, 132.0F, 256.0F, 64.0F},
        {212.0F, 200.0F, 256.0F, 64.0F}
    }};
    constexpr SDL_FRect storyBackRect{354.0F, 270.0F, 112.0F, 32.0F};
    constexpr std::array<SDL_FRect, 2> submenuButtons{{
        {288.0F, 190.0F, 176.0F, 26.0F},
        {365.0F, 270.0F, 105.0F, 28.0F}
    }};
    constexpr std::array<SDL_FRect, 4> generalButtons{{
        {174.0F, 215.0F, 40.0F, 28.0F},
        {266.0F, 215.0F, 40.0F, 28.0F},
        {174.0F, 249.0F, 132.0F, 28.0F},
        {194.0F, 281.0F, 92.0F, 24.0F}
    }};
    constexpr SDL_FRect optionsSlider{
        hills_and_rivers::resources::kNativeAudioSliderX,
        hills_and_rivers::resources::kNativeAudioSliderY,
        hills_and_rivers::resources::kNativeAudioSliderWidth,
        hills_and_rivers::resources::kNativeAudioSliderHeight
    };
    constexpr SDL_FRect optionsSliderHitArea{
        218.0F, 27.0F, 247.0F, 40.0F
    };
    // Native Config switch touch rectangles are 102x37. The first row
    // is BGM, the second is SE, and the third is orientation lock.
    constexpr SDL_FRect optionsBgmButton{
        hills_and_rivers::resources::kNativeConfigSwitchX,
        hills_and_rivers::resources::kNativeConfigBgmSwitchY,
        hills_and_rivers::resources::kNativeConfigSwitchWidth,
        hills_and_rivers::resources::kNativeConfigSwitchHeight
    };
    constexpr SDL_FRect optionsSeButton{
        hills_and_rivers::resources::kNativeConfigSwitchX,
        hills_and_rivers::resources::kNativeConfigSeSwitchY,
        hills_and_rivers::resources::kNativeConfigSwitchWidth,
        hills_and_rivers::resources::kNativeConfigSwitchHeight
    };
    constexpr SDL_FRect optionsOrientationSwitch{
        hills_and_rivers::resources::kNativeConfigSwitchX,
        hills_and_rivers::resources::kNativeConfigOrientationSwitchY,
        hills_and_rivers::resources::kNativeConfigSwitchWidth,
        hills_and_rivers::resources::kNativeConfigSwitchHeight
    };
    // Native artwork and hit rect share the confirmed 90x41 Back geometry.
    constexpr SDL_FRect optionsBackButton{
        hills_and_rivers::resources::kNativeConfigBackX,
        hills_and_rivers::resources::kNativeConfigBackY,
        hills_and_rivers::resources::kNativeConfigBackWidth,
        hills_and_rivers::resources::kNativeConfigBackHeight
    };

    hills_and_rivers::platform::sdl3::TitleMenuScrollState menuScroll{};
    menuScroll.reset(0); // Story Mode is the first native TitlePicker entry.
    int submenuSelected = 0;
    bool storyMenuOpen = false;
    bool freeMenuOpen = false;
    bool explainOpen = false;
    bool optionOpen = false;
    bool tutorialUnavailableOpen = false;
    bool storyActionUnavailableOpen = false;
    bool storyUnavailableIsResume = false;
    bool generalPicker = false;
    std::int32_t generalId = 0;
    Uint64 nextAnimationTick = SDL_GetTicks();

    bool mouseMenuPointerActive = false;
    bool optionVolumePointerActive = false;
    bool touchPointerActive = false;
    bool touchMenuDragEligible = false;
    bool touchOptionVolumeActive = false;
    int optionsSelectedRow = 0;
    SDL_FingerID activeTouchFinger = 0;

    const auto saveAudioPreferences = [&]() {
        if (!audioPreferenceStoreReady ||
            !audioPreferenceStore.savePreferences(audioPreferences)) {
            optionsSaveFailed = true;
            return false;
        }
        optionsSaveFailed = false;
        return true;
    };
    const auto updateOptionsVolume = [&](float pointerX) {
        audioPreferences.volume =
            hills_and_rivers::resources::nativeAudioVolumeFromSliderPointer(
                pointerX, optionsSlider.x, optionsSlider.w, 1.0F);
        (void)titleAudio.setNativeVolume(audioPreferences.volume);
    };
    const auto adjustOptionsVolume = [&](int direction) {
        audioPreferences.volume =
            hills_and_rivers::resources::stepNativeCommonAudioVolume(
                audioPreferences.volume, direction);
        (void)titleAudio.setNativeVolume(audioPreferences.volume);
    };
    const auto toggleOptionsBgm = [&]() {
        audioPreferences.bgmEnabled = !audioPreferences.bgmEnabled;
        (void)titleAudio.setBackgroundMusicEnabled(audioPreferences.bgmEnabled);
    };
    const auto toggleOptionsSe = [&]() {
        audioPreferences.soundEffectsEnabled =
            !audioPreferences.soundEffectsEnabled;
        (void)titleAudio.setSoundEffectsEnabled(
            audioPreferences.soundEffectsEnabled);
    };
    const auto closeOptions = [&]() {
        if (!saveAudioPreferences()) {
            std::fprintf(stderr,
                "Options changed, but audio preferences could not be saved.\n");
        }
        optionOpen = false;
        optionVolumePointerActive = false;
        touchOptionVolumeActive = false;
    };

    const auto mainTitlePickerActive = [&]() {
        return !generalPicker && !storyMenuOpen && !freeMenuOpen &&
            !explainOpen && !optionOpen && !tutorialUnavailableOpen &&
            !storyActionUnavailableOpen;
    };

    const auto activateSelectedTitleMode = [&]() {
        const std::size_t selectedIndex =
            menuScroll.selectedIndex(nativeModeIds.size());
        const std::int32_t mode = nativeModeIds[selectedIndex];
        switch (mode) {
        case 0:
            storyMenuOpen = true;
            submenuSelected = 1;
            break;
        case 1:
            freeMenuOpen = true;
            submenuSelected = 0;
            break;
        case 5:
            tutorialUnavailableOpen = true;
            break;
        case 6:
            explainOpen = true;
            break;
        case 7:
            optionOpen = true;
            break;
        case 2:
        case 4:
        default:
            // Epilogue and Network still require their native service paths.
            break;
        }
    };

    const auto handleTitleTap = [&](float x, float y) {
        if (generalPicker) {
            if (pointInside(x, y, generalButtons[0])) {
                generalId = (generalId + kGeneralCount - 1) % kGeneralCount;
            } else if (pointInside(x, y, generalButtons[1])) {
                generalId = (generalId + 1) % kGeneralCount;
            } else if (pointInside(x, y, generalButtons[2])) {
                result = TitleSelection{MenuAction::story, generalId};
                running = false;
            } else if (pointInside(x, y, generalButtons[3])) {
                generalPicker = false;
                storyMenuOpen = true;
            }
            return;
        }
        if (optionOpen) {
            if (pointInside(x, y, optionsSliderHitArea)) {
                updateOptionsVolume(x);
                return;
            }
            if (pointInside(x, y, optionsBgmButton)) {
                toggleOptionsBgm();
                return;
            }
            if (pointInside(x, y, optionsSeButton)) {
                toggleOptionsSe();
                return;
            }
            if (pointInside(x, y, optionsBackButton)) {
                closeOptions();
                return;
            }
            return;
        }
        if (explainOpen || tutorialUnavailableOpen ||
            storyActionUnavailableOpen) {
            explainOpen = false;
            tutorialUnavailableOpen = false;
            storyActionUnavailableOpen = false;
            return;
        }
        if (storyMenuOpen) {
            if (pointInside(x, y, storyBackRect)) {
                storyMenuOpen = false;
                submenuSelected = 0;
                return;
            }
            for (std::size_t index = 0;
                 index < storyMenuButtons.size(); ++index) {
                if (!pointInside(x, y, storyMenuButtons[index])) continue;
                submenuSelected = static_cast<int>(index);
                if (index == 1u) {
                    generalPicker = true;
                    storyMenuOpen = false;
                } else {
                    storyUnavailableIsResume = index == 2u;
                    storyActionUnavailableOpen = true;
                }
                return;
            }
            return;
        }
        if (freeMenuOpen) {
            if (pointInside(x, y, submenuButtons[0])) {
                result = TitleSelection{MenuAction::freeMap, generalId};
                running = false;
            } else if (pointInside(x, y, submenuButtons[1])) {
                freeMenuOpen = false;
                submenuSelected = 0;
            }
            return;
        }

        if (nativeModeIds.size() == 1u) {
            if (pointInside(x, y, nativeStartButton) &&
                nativeModeIds.front() == 5) {
                tutorialUnavailableOpen = true;
            }
            return;
        }

        // A tap anywhere in the visible title list confirms the item currently
        // centered by the scroll gesture. Tapping neighboring rows never moves
        // the selection; movement is exclusively wheel/swipe/keyboard driven.
        constexpr SDL_FRect menuTapArea{210.0F, 142.0F, 260.0F, 88.0F};
        if (pointInside(x, y, menuTapArea)) {
            activateSelectedTitleMode();
        }
    };

    Uint64 previousScrollTick = SDL_GetTicks();

    while (running) {
        SDL_Event event{};
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                running = false;
                result = TitleSelection{MenuAction::exit, generalId};
                break;
            }
            if (event.type == SDL_EVENT_KEY_DOWN &&
                isWindowFullscreenShortcut(event.key)) {
                if (!toggleWindowFullscreen(window)) {
                    std::fprintf(stderr, "Fullscreen toggle failed: %s\n",
                        SDL_GetError());
                }
                continue;
            }

            // Convert mouse/touch input through SDL's logical viewport mapping.
            // This keeps hit-testing correct after resize, high-DPI changes and
            // fullscreen letterboxing; title controls stay in 480x320 space.
            (void)SDL_ConvertEventToRenderCoordinates(renderer, &event);
            if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
                const SDL_Keycode key = event.key.key;
                if (generalPicker) {
                    if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) {
                        generalPicker = false;
                        storyMenuOpen = true;
                    } else if (key == SDLK_UP || key == SDLK_LEFT) {
                        generalId = (generalId + kGeneralCount - 1) % kGeneralCount;
                    } else if (key == SDLK_DOWN || key == SDLK_RIGHT) {
                        generalId = (generalId + 1) % kGeneralCount;
                    } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER ||
                               key == SDLK_SPACE) {
                        result = TitleSelection{MenuAction::story, generalId};
                        running = false;
                    }
                    continue;
                }

                if (optionOpen) {
                    if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) {
                        closeOptions();
                    } else if (key == SDLK_UP) {
                        optionsSelectedRow = (optionsSelectedRow + 4) % 5;
                    } else if (key == SDLK_DOWN) {
                        optionsSelectedRow = (optionsSelectedRow + 1) % 5;
                    } else if (key == SDLK_LEFT || key == SDLK_RIGHT ||
                               key == SDLK_KP_MINUS || key == SDLK_KP_PLUS) {
                        const int direction =
                            (key == SDLK_LEFT || key == SDLK_KP_MINUS) ? -1 : 1;
                        if (optionsSelectedRow == 0) {
                            adjustOptionsVolume(direction);
                        } else if (optionsSelectedRow == 1) {
                            toggleOptionsBgm();
                        } else if (optionsSelectedRow == 2) {
                            toggleOptionsSe();
                        }
                    } else if (key == SDLK_HOME && optionsSelectedRow == 0) {
                        audioPreferences.volume = 0.0F;
                        (void)titleAudio.setNativeVolume(0.0F);
                    } else if (key == SDLK_END && optionsSelectedRow == 0) {
                        audioPreferences.volume = 1.0F;
                        (void)titleAudio.setNativeVolume(1.0F);
                    } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER ||
                               key == SDLK_SPACE) {
                        if (optionsSelectedRow == 1) toggleOptionsBgm();
                        else if (optionsSelectedRow == 2) toggleOptionsSe();
                        else if (optionsSelectedRow == 4) closeOptions();
                    }
                    continue;
                }

                if (explainOpen || tutorialUnavailableOpen ||
                    storyActionUnavailableOpen) {
                    if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE ||
                        key == SDLK_RETURN || key == SDLK_SPACE) {
                        explainOpen = false;
                        tutorialUnavailableOpen = false;
                        storyActionUnavailableOpen = false;
                    }
                    continue;
                }

                if (storyMenuOpen) {
                    if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) {
                        storyMenuOpen = false;
                        submenuSelected = 0;
                    } else if (key == SDLK_UP || key == SDLK_LEFT) {
                        submenuSelected = (submenuSelected + 3) % 4;
                    } else if (key == SDLK_DOWN || key == SDLK_RIGHT) {
                        submenuSelected = (submenuSelected + 1) % 4;
                    } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER ||
                               key == SDLK_SPACE) {
                        switch (submenuSelected) {
                        case 0: // Load data
                            storyUnavailableIsResume = false;
                            storyActionUnavailableOpen = true;
                            break;
                        case 1: // New
                            generalPicker = true;
                            storyMenuOpen = false;
                            break;
                        case 2: // Resume
                            storyUnavailableIsResume = true;
                            storyActionUnavailableOpen = true;
                            break;
                        default: // Back
                            storyMenuOpen = false;
                            submenuSelected = 0;
                            break;
                        }
                    }
                    continue;
                }
                if (freeMenuOpen) {
                    if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) {
                        freeMenuOpen = false;
                        submenuSelected = 0;
                    } else if (key == SDLK_UP || key == SDLK_LEFT) {
                        submenuSelected = (submenuSelected + 1) % 2;
                    } else if (key == SDLK_DOWN || key == SDLK_RIGHT) {
                        submenuSelected = (submenuSelected + 1) % 2;
                    } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER ||
                               key == SDLK_SPACE) {
                        if (submenuSelected == 0) {
                            result = TitleSelection{
                                MenuAction::freeMap, generalId
                            };
                            running = false;
                        } else {
                            freeMenuOpen = false;
                            submenuSelected = 0;
                        }
                    }
                    continue;
                }

                if (key == SDLK_UP || key == SDLK_LEFT) {
                    menuScroll.scrollBy(-1.0F);
                } else if (key == SDLK_DOWN || key == SDLK_RIGHT) {
                    menuScroll.scrollBy(1.0F);
                } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER ||
                           key == SDLK_SPACE) {
                    activateSelectedTitleMode();
                } else if (key == SDLK_ESCAPE) {
                    result = TitleSelection{MenuAction::exit, generalId};
                    running = false;
                }
            }

            if (event.type == SDL_EVENT_MOUSE_WHEEL) {
                if (mainTitlePickerActive()) {
                    float wheelY = event.wheel.y;
                    if (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) {
                        wheelY = -wheelY;
                    }
                    if (std::abs(wheelY) < 0.001F) {
                        menuScroll.finishWheel();
                    } else {
                        menuScroll.scrollBy(-wheelY);
                    }
                }
                continue;
            }

            if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                event.button.button == SDL_BUTTON_LEFT &&
                event.button.which != SDL_TOUCH_MOUSEID) {
                const float x = event.button.x;
                const float y = event.button.y;
                if (optionOpen && pointInside(x, y, optionsSliderHitArea)) {
                    optionVolumePointerActive = true;
                    updateOptionsVolume(x);
                } else if (mainTitlePickerActive() &&
                    x >= 205.0F && y >= 112.0F && y <= 270.0F) {
                    mouseMenuPointerActive = true;
                    menuScroll.beginPointer(y);
                }
                continue;
            }

            if (event.type == SDL_EVENT_MOUSE_MOTION &&
                event.motion.which != SDL_TOUCH_MOUSEID &&
                (event.motion.state & SDL_BUTTON_LMASK) != 0u) {
                if (optionVolumePointerActive) {
                    updateOptionsVolume(event.motion.x);
                    continue;
                }
                if (mouseMenuPointerActive) {
                    menuScroll.movePointer(event.motion.y);
                    continue;
                }
            }

            if (event.type == SDL_EVENT_MOUSE_BUTTON_UP &&
                event.button.button == SDL_BUTTON_LEFT &&
                event.button.which != SDL_TOUCH_MOUSEID) {
                const float x = event.button.x;
                const float y = event.button.y;
                if (optionVolumePointerActive) {
                    updateOptionsVolume(x);
                    optionVolumePointerActive = false;
                } else if (mouseMenuPointerActive) {
                    const bool dragged = menuScroll.endPointer();
                    mouseMenuPointerActive = false;
                    if (!dragged) handleTitleTap(x, y);
                } else {
                    handleTitleTap(x, y);
                }
                continue;
            }

            if (event.type == SDL_EVENT_FINGER_DOWN) {
                touchPointerActive = true;
                activeTouchFinger = event.tfinger.fingerID;
                const float x = event.tfinger.x;
                const float y = event.tfinger.y;
                touchOptionVolumeActive =
                    optionOpen && pointInside(x, y, optionsSliderHitArea);
                if (touchOptionVolumeActive) {
                    updateOptionsVolume(x);
                } else {
                    touchMenuDragEligible = mainTitlePickerActive() &&
                        x >= 205.0F && y >= 112.0F && y <= 270.0F;
                    if (touchMenuDragEligible) menuScroll.beginPointer(y);
                }
                continue;
            }

            if (event.type == SDL_EVENT_FINGER_MOTION &&
                touchPointerActive &&
                event.tfinger.fingerID == activeTouchFinger) {
                if (touchOptionVolumeActive) {
                    updateOptionsVolume(event.tfinger.x);
                    continue;
                }
                if (touchMenuDragEligible) {
                    menuScroll.movePointer(event.tfinger.y);
                    continue;
                }
            }

            if (event.type == SDL_EVENT_FINGER_UP &&
                touchPointerActive &&
                event.tfinger.fingerID == activeTouchFinger) {
                const float x = event.tfinger.x;
                const float y = event.tfinger.y;
                const bool dragged = touchMenuDragEligible
                    ? menuScroll.endPointer() : false;
                const bool wasOptionsSlider = touchOptionVolumeActive;
                if (wasOptionsSlider) updateOptionsVolume(x);
                touchPointerActive = false;
                touchMenuDragEligible = false;
                touchOptionVolumeActive = false;
                if (!dragged && !wasOptionsSlider) handleTitleTap(x, y);
                continue;
            }

            if (event.type == SDL_EVENT_FINGER_CANCELED &&
                touchPointerActive &&
                event.tfinger.fingerID == activeTouchFinger) {
                if (touchMenuDragEligible) (void)menuScroll.endPointer();
                touchPointerActive = false;
                touchMenuDragEligible = false;
                touchOptionVolumeActive = false;
                continue;
            }
        }

        if (!running) break;

        const Uint64 scrollNow = SDL_GetTicks();
        const float scrollDeltaSeconds =
            static_cast<float>(scrollNow - previousScrollTick) / 1000.0F;
        previousScrollTick = scrollNow;
        menuScroll.update(scrollDeltaSeconds);

        const std::int32_t selectedMode =
            nativeModeIds[menuScroll.selectedIndex(nativeModeIds.size())];
        if (assets.helpTextMode != selectedMode) {
            const auto help = assets.helpText.forMode(selectedMode);
            if (help.has_value() &&
                rasterizeTitleHelpText(
                    renderer, *help, assets.helpTextLines,
                    assets.helpTextLineCount)) {
                assets.helpTextMode = selectedMode;
            } else {
                for (MenuTexture& line : assets.helpTextLines) line.destroy();
                assets.helpTextLineCount = 0u;
                assets.helpTextMode = selectedMode;
            }
        }

        titleAudio.updateBackgroundMusic();

        const Uint64 now = SDL_GetTicks();
        while (now >= nextAnimationTick) {
            titleHost.advanceTitleAnimation();
            nextAnimationTick += 33u;
        }
        // Config's transparent sound_face artwork is composited over the
        // original deep-purple scene background. Clearing to black leaks
        // through its transparent lower/right regions and creates the
        // black half-screen seen in the Windows capture.
        if (optionOpen) {
            (void)SDL_SetRenderDrawColor(renderer, 34, 5, 43, 255);
        } else {
            (void)SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        }
        (void)SDL_RenderClear(renderer);
        if (!optionOpen) {
            (void)titleHost.drawTitleAnimationFrame(480, 320);
        }

        const SDL_FRect panel = generalPicker
            ? SDL_FRect{145.0F, 184.0F, 190.0F, 126.0F}
            : (freeMenuOpen)
                ? SDL_FRect{265.0F, 180.0F, 205.0F, 110.0F}
                : (explainOpen || tutorialUnavailableOpen ||
                storyActionUnavailableOpen)
                    ? SDL_FRect{250.0F, 180.0F, 220.0F, 110.0F}
                    : SDL_FRect{258.0F, 124.0F, 212.0F, 180.0F};
        if (storyMenuOpen && !storyActionUnavailableOpen) {
            // StoryMenu::draw() uses the scene-wide Base fade; do not put a
            // small opaque card over its three source-atlas button rows.
            const SDL_FRect fullCanvas{0.0F, 0.0F, 480.0F, 320.0F};
            (void)SDL_SetRenderDrawColor(renderer, 0, 0, 0, 104);
            (void)SDL_RenderFillRect(renderer, &fullCanvas);
        } else if (generalPicker || freeMenuOpen || explainOpen ||
                   tutorialUnavailableOpen || storyActionUnavailableOpen) {
            (void)SDL_SetRenderDrawColor(renderer, 8, 11, 18, 188);
            (void)SDL_RenderFillRect(renderer, &panel);
        }

        if (generalPicker) {
            drawCenteredText(renderer, 240.0F, 194.0F, "STORY — NEW GAME");
            drawCenteredText(renderer, 240.0F, 204.0F,
                "General: " + std::to_string(generalId));
            drawMenuButton(renderer, generalButtons[0], "<", false, true);
            drawMenuButton(renderer, generalButtons[1], ">", false, true);
            drawMenuButton(renderer, generalButtons[2], "START", true, true);
            drawMenuButton(renderer, generalButtons[3], "BACK", false, true);
        } else if (storyActionUnavailableOpen) {
            drawCenteredText(renderer, 360.0F, 199.0F,
                storyUnavailableIsResume ? "RESUME" : "LOAD DATA");
            drawCenteredText(renderer, 360.0F, 224.0F,
                "Windows Story save data is not connected yet.");
            drawCenteredText(renderer, 360.0F, 263.0F, "ENTER / ESC — BACK");
        } else if (storyMenuOpen) {
            // Native StoryMenu::createButton loads load_button.png. Its
            // 256x512 atlas contains Load data / New / Resume, each with
            // normal and selected 256x64 rows. Save/Resume remain fail-closed
            // until the Windows Story save adapter is present.
            constexpr std::array<int, 3> normalRows{{0, 128, 256}};
            constexpr std::array<int, 3> selectedRows{{64, 192, 320}};
            for (std::size_t index = 0; index < storyMenuButtons.size(); ++index) {
                const bool enabled = index == 1u;
                const int sourceY = enabled &&
                    submenuSelected == static_cast<int>(index)
                    ? selectedRows[index] : normalRows[index];
                drawTextureRegion(
                    renderer, assets.storyLoadButton,
                    SDL_FRect{0.0F, static_cast<float>(sourceY), 256.0F, 64.0F},
                    storyMenuButtons[index],
                    enabled ? 255 : 118);
            }
            drawMenuButton(renderer, storyBackRect, "BACK",
                submenuSelected == 3, true);
        } else if (freeMenuOpen) {
            // FreeMenu is not ported yet. Keep its diagnostic route separate
            // instead of reusing StoryMenu art and presenting it as native.
            drawCenteredText(renderer, 360.0F, 192.0F, "FREE MODE");
            drawMenuButton(renderer, submenuButtons[0],
                "OPEN FREE MAP", submenuSelected == 0, true);
            drawMenuButton(renderer, submenuButtons[1],
                "BACK", submenuSelected == 1, true);
        } else if (tutorialUnavailableOpen) {
            drawCenteredText(renderer, 360.0F, 199.0F, "TUTORIAL");
            drawCenteredText(renderer, 360.0F, 224.0F,
                "The native Tutorial Manager path is not yet ported.");
            drawCenteredText(renderer, 360.0F, 263.0F, "ENTER / ESC — BACK");
        } else if (optionOpen) {
            // Scene::Config is a separate full-canvas screen, not a panel over
            // TitlePicker. Its original 480x320 sound_face artwork fills the
            // logical viewport and the Config.strings labels are rasterized
            // with the Windows system-font adapter.
            drawTexture(renderer, assets.soundFace, SDL_FRect{
                0.0F, 0.0F,
                hills_and_rivers::resources::kNativeConfigArtworkDrawWidth,
                hills_and_rivers::resources::kNativeConfigArtworkDrawHeight
            });
            drawTitleOptionSlider(
                renderer, assets.soundSeekbar, optionsSlider,
                audioPreferences.volume);
            drawConfigText(renderer, assets.configVolumeText,
                hills_and_rivers::resources::kNativeConfigLabelX,
                hills_and_rivers::resources::kNativeConfigVolumeLabelY);
            drawConfigText(renderer, assets.configBgmText,
                hills_and_rivers::resources::kNativeConfigLabelX,
                hills_and_rivers::resources::kNativeConfigBgmLabelY);
            drawConfigText(renderer, assets.configPriorityText[0],
                hills_and_rivers::resources::kNativeConfigPriorityX,
                hills_and_rivers::resources::kNativeConfigPriorityLabelY);
            drawConfigText(renderer, assets.configPriorityText[1],
                hills_and_rivers::resources::kNativeConfigPriorityX,
                hills_and_rivers::resources::kNativeConfigPriorityLabelY + 13.0F);
            drawConfigText(renderer, assets.configSeText,
                hills_and_rivers::resources::kNativeConfigLabelX,
                hills_and_rivers::resources::kNativeConfigSeLabelY);
            drawConfigText(renderer, assets.configRotateText,
                hills_and_rivers::resources::kNativeConfigLabelX,
                hills_and_rivers::resources::kNativeConfigRotateLabelY);

            drawTitleOptionSwitch(
                renderer, assets.soundSwitch, optionsBgmButton,
                audioPreferences.bgmEnabled);
            drawTitleOptionSwitch(
                renderer, assets.soundSwitch, optionsSeButton,
                audioPreferences.soundEffectsEnabled);
            // Windows has a fixed landscape viewport. Preserve the stored
            // CommonConfig orientation state visually but do not offer a
            // rotation action that the platform cannot honor.
            drawTitleOptionSwitch(
                renderer, assets.soundSwitch, optionsOrientationSwitch,
                audioPreferences.fixOrientation);
            drawTitleOptionBack(
                renderer, assets.optionsBack, optionsBackButton,
                optionsSelectedRow == 4);
            if (optionsSaveFailed) {
                drawCenteredText(renderer, 280.0F, 237.0F,
                    "PREFERENCE SAVE FAILED");
            }
        } else if (explainOpen) {
            drawCenteredText(renderer, 360.0F, 199.0F, "DESCRIPTION");
            drawCenteredText(renderer, 360.0F, 224.0F,
                "This native child scene is not yet ported.");
            drawCenteredText(renderer, 360.0F, 263.0F, "ENTER / ESC — BACK");
        } else if (nativeModeIds.size() == 1u) {
            // Native TitlePicker::draw() takes an early single-item branch:
            // draw Start Game only, without menu rows or the help panel.
            drawTextureRegion(
                renderer, assets.modeSelect004,
                SDL_FRect{0.0F, 0.0F, 256.0F, 64.0F},
                nativeStartButton);
        } else {
            const auto animatedRows =
                hills_and_rivers::platform::sdl3::titleMenuAnimatedRows(
                    nativeModeIds, menuScroll.position);

            // The cursor remains on the focus line while the textured labels
            // scroll through the five native scale/position slots underneath.
            if (assets.cursor.texture != nullptr) {
                drawTexture(renderer, assets.cursor,
                    SDL_FRect{207.0F, 171.0F, 35.0F, 35.0F});
            }

            const SDL_Rect nativeMenuClip{0, 142, 480, 88};
            (void)SDL_SetRenderClipRect(renderer, &nativeMenuClip);
            for (const auto& row : animatedRows) {
                if (row.modeId < 0) continue;
                const bool inPrimaryAtlas = row.modeId < 6;
                const MenuTexture& atlas = inPrimaryAtlas
                    ? assets.modeSelect001 : assets.modeSelect002;
                const std::int32_t atlasRow =
                    inPrimaryAtlas ? row.modeId : row.modeId - 6;
                const SDL_FRect sourceRect{
                    0.0F, static_cast<float>(atlasRow * 40),
                    225.0F, 40.0F
                };
                const SDL_FRect destination{
                    row.x, row.y, row.width, row.height
                };
                drawTextureRegion(
                    renderer, atlas, sourceRect, destination, row.alpha);
            }
            (void)SDL_SetRenderClipRect(renderer, nullptr);

            // Native draw order: menu rows, help frame, separate system-font text.
            constexpr SDL_FRect helpFrameRect{
                214.0F, 240.0F, 244.0F, 64.0F
            };
            if (assets.helpFrame.texture != nullptr) {
                drawTexture(renderer, assets.helpFrame, helpFrameRect, 242);
            }
            drawTitleHelpText(
                renderer, assets.helpTextLines, assets.helpTextLineCount);
        }

        // TitlePicker's copyright belongs to the title screen, not Config.
        if (!optionOpen) {
            const auto copyrightRect =
                hills_and_rivers::platform::sdl3::titleCopyrightGeometry(
                    static_cast<float>(assets.copyright.width),
                    static_cast<float>(assets.copyright.height));
            drawTexture(renderer, assets.copyright, SDL_FRect{
                copyrightRect.x, copyrightRect.y,
                copyrightRect.width, copyrightRect.height
            });
        }

        SDL_RenderPresent(renderer);
        SDL_Delay(4);
    }

    titleAudio.stopBackgroundMusic();
    titleAudio.shutdown();
    assets.destroy();
    titleHost.destroyRenderer();
    SDL_DestroyWindow(window);
    SDL_Quit();
    return result;
}

bool runStory(
    const std::filesystem::path& resourceRoot,
    std::int32_t playerGeneralId) {
    std::array<std::int32_t,
        hills_and_rivers::resources::kStoryStageCount> campaignResultTierHistory{};

    for (std::size_t stageIndex = 0;
         stageIndex < hills_and_rivers::resources::kStoryStageCount;) {
        FreeMapViewHost gameHost;
        auto created = GameApplication::createFromStoryFiles(
            resourceRoot / "map.dat",
            resourceRoot / "stage.dat",
            stageIndex,
            playerGeneralId,
            kStorySceneId,
            kArmySlotCount,
            gameHost,
            gameHost,
            gameHost);
        if (!created) {
            std::fprintf(stderr,
                "Story stage %zu startup failed (error=%d, map=%d, stage=%d, events=%d, init=%d).\n",
                stageIndex + 1u,
                static_cast<int>(created.error),
                static_cast<int>(created.mapStateError),
                static_cast<int>(created.storyStageDataError),
                static_cast<int>(created.scriptEventError),
                static_cast<int>(created.scriptEventInitError));
            return false;
        }
        if (created.storyMode3CompatibilityRecoveryUsed) {
            std::fprintf(stdout,
                "Story section %zu: bounded mode-3 compatibility recovery enabled.\n",
                stageIndex + 1u);
        }

        GameApplication& application = *created.application;
        application.gameRuntime().state().resultTierHistoryA854 =
            campaignResultTierHistory;
        if (!gameHost.attachRuntime(application.gameRuntime(), true)) {
            std::fprintf(stderr, "Story runtime startup failed: %s\n",
                gameHost.lastRuntimeAttachError().c_str());
            return false;
        }

        const auto introStatus = gameHost.loadStoryIntroductionText(
            resourceRoot / "English.lproj");
        if (introStatus !=
            hills_and_rivers::resources::BinaryPlistStringTableStatus::success) {
            std::fprintf(stderr, "Introduction.strings could not be loaded (status=%d).\n",
                static_cast<int>(introStatus));
            return false;
        }
        const auto localization = gameHost.loadEnglishLocalization(
            resourceRoot / "English.lproj",
            static_cast<std::int32_t>(stageIndex));
        if (!localization.gameLoaded() ||
            !localization.commonSentenceLoaded() ||
            localization.storyText !=
                hills_and_rivers::resources::EventTextTableLoadStatus::loaded ||
            !localization.charaLoaded()) {
            std::fprintf(stderr,
                "Story stage %zu localization is incomplete (Game=%d, CommonSentence=%d, StoryTxt=%d, Chara=%d).\n",
                stageIndex + 1u,
                static_cast<int>(localization.game),
                static_cast<int>(localization.commonSentence),
                static_cast<int>(localization.storyText),
                static_cast<int>(localization.chara));
            return false;
        }
        (void)gameHost.loadItemLocalization(resourceRoot / "English.lproj");
        gameHost.setMapResourceDirectory(resourceRoot);

        ApplicationConfig config{};
        config.title = "Hills and Rivers Remain — Story " +
            std::to_string(stageIndex + 1u);
        config.width = kWindowWidth;
        config.height = kWindowHeight;
        if (!application.start(config)) {
            std::fprintf(stderr, "Story SDL startup failed: %s\n",
                application.lastError().c_str());
            return false;
        }
        if (!gameHost.attachWindow(application.window())) {
            std::fprintf(stderr, "Story renderer startup failed: %s\n",
                gameHost.lastRendererError().c_str());
            application.shutdown();
            return false;
        }
        const auto shutdownStoryApplication = [&]() {
            gameHost.destroyRenderer();
            gameHost.shutdownAudio();
            application.shutdown();
        };
        if (!gameHost.loadStoryStageAnimation(resourceRoot, stageIndex)) {
            std::fprintf(stderr, "Story stage%02zu animation unavailable: %s\n",
                stageIndex + 1u,
                gameHost.storyAnimationResourceStatus().c_str());
            shutdownStoryApplication();
            return false;
        }
        if (!gameHost.loadStoryStartAnimation(resourceRoot)) {
            std::fprintf(stderr, "Story start animation unavailable: %s\n",
                gameHost.storyAnimationResourceStatus().c_str());
            shutdownStoryApplication();
            return false;
        }
        if (!gameHost.loadNativeGameplaySprites(resourceRoot)) {
            std::fprintf(stderr, "Story base/infantry sprites unavailable: %s\n",
                gameHost.gameplaySpriteStatus().c_str());
            shutdownStoryApplication();
            return false;
        }
        if (!gameHost.loadNativeMapTextures()) {
            std::fprintf(stderr, "Story map_st%02zu terrain tiles unavailable: %s\n",
                stageIndex,
                gameHost.mapTextureStatus().c_str());
            shutdownStoryApplication();
            return false;
        }
        std::fprintf(stdout, "Story stage %zu: %s\n",
            stageIndex + 1u, gameHost.mapTextureStatus().c_str());

        while (application.iterate()) {
            gameHost.updateAudio();
            if (gameHost.storyNextStageRequested() ||
                gameHost.gameEndExitRequested()) {
                break;
            }
        }

        const bool nextStageRequested =
            gameHost.storyNextStageRequested();
        const bool exitRequested =
            gameHost.gameEndExitRequested();
        campaignResultTierHistory =
            application.gameRuntime().state().resultTierHistoryA854;
        shutdownStoryApplication();

        if (exitRequested || !nextStageRequested) {
            return true;
        }

        ++stageIndex;
    }
    return true;
}

bool runFreeMap(const std::filesystem::path& resourceRoot) {
    FreeMapViewHost gameHost;
    if (!gameHost.enableStageConfigScreen()) return false;
    auto created = GameApplication::createFromFreeMapFile(
        resourceRoot / "freemap.dat",
        31u,
        kStorySceneId,
        kArmySlotCount,
        gameHost,
        gameHost,
        gameHost);
    if (!created) {
        std::fprintf(stderr, "Free Map startup failed (error=%d).\n",
            static_cast<int>(created.error));
        return false;
    }

    GameApplication& application = *created.application;
    if (!gameHost.attachRuntime(application.gameRuntime())) {
        std::fprintf(stderr, "Free Map runtime startup failed: %s\n",
            gameHost.lastRuntimeAttachError().c_str());
        return false;
    }
    gameHost.setMapResourceDirectory(resourceRoot);
    (void)gameHost.loadEnglishLocalization(resourceRoot / "English.lproj", 31);
    (void)gameHost.loadItemLocalization(resourceRoot / "English.lproj");

    ApplicationConfig config{};
    config.title = "Hills and Rivers Remain — Free Map";
    config.width = kWindowWidth;
    config.height = kWindowHeight;
    if (!application.start(config)) {
        std::fprintf(stderr, "Free Map SDL startup failed: %s\n",
            application.lastError().c_str());
        return false;
    }
    if (!gameHost.attachWindow(application.window())) {
        std::fprintf(stderr, "Free Map renderer startup failed: %s\n",
            gameHost.lastRendererError().c_str());
        application.shutdown();
        return false;
    }
    (void)gameHost.loadNativeGameplaySprites(resourceRoot);
    (void)gameHost.loadNativeMapTextures();
    while (application.iterate()) {
        gameHost.updateAudio();
        if (gameHost.gameEndExitRequested()) break;
    }
    gameHost.destroyRenderer();
    gameHost.shutdownAudio();
    application.shutdown();
    return true;
}

} // namespace

int main() {
    const char* basePath = SDL_GetBasePath();
    if (basePath == nullptr || basePath[0] == '\0') {
        std::fprintf(stderr,
            "SDL could not resolve the directory containing this EXE.\n");
        return 1;
    }
    const std::filesystem::path resourceRoot =
        std::filesystem::u8path(basePath).lexically_normal();
    const auto menu = runTitleMenu(resourceRoot);
    if (!menu.has_value()) return 1;
    if (menu->action == MenuAction::exit) return 0;
    if (menu->action == MenuAction::story) {
        return runStory(resourceRoot, menu->generalId) ? 0 : 1;
    }
    return runFreeMap(resourceRoot) ? 0 : 1;
}
