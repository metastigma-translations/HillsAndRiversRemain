#include "../../platform/sdl3/game_application.hpp"
#include "../../platform/sdl3/free_map_view_host.hpp"
#include "../../core/game/free_map_item_inventory_runtime.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace {

using hills_and_rivers::platform::sdl3::FreeMapViewHost;
using hills_and_rivers::platform::sdl3::GameApplication;
using hills_and_rivers::platform::sdl3::GameApplicationCreateError;
using hills_and_rivers::platform::sdl3::ApplicationConfig;

constexpr int kWindowWidth = 1200;
constexpr int kWindowHeight = 900;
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

bool loadBmpTexture(
    SDL_Renderer* renderer,
    const std::filesystem::path& path,
    MenuTexture& output) {
    output.destroy();
    const std::string utf8 = path.u8string();
    SDL_Surface* surface = SDL_LoadBMP(utf8.c_str());
    if (surface == nullptr) return false;

    output.width = surface->w;
    output.height = surface->h;
    output.texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_DestroySurface(surface);
    if (output.texture == nullptr) {
        output.width = 0;
        output.height = 0;
        return false;
    }
    (void)SDL_SetTextureBlendMode(output.texture, SDL_BLENDMODE_BLEND);
    (void)SDL_SetTextureScaleMode(output.texture, SDL_SCALEMODE_LINEAR);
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

struct TitleAssets {
    MenuTexture background{};
    MenuTexture title{};
    MenuTexture button{};
    MenuTexture cursor{};

    void destroy() noexcept {
        background.destroy();
        title.destroy();
        button.destroy();
        cursor.destroy();
    }
};

bool loadTitleAssets(
    SDL_Renderer* renderer,
    const std::filesystem::path& resourceRoot,
    TitleAssets& assets) {
    const bool background = loadBmpTexture(
        renderer, resourceRoot / "title_back_001.bmp", assets.background);
    const bool title = loadBmpTexture(
        renderer,
        resourceRoot / "English.lproj" / "title_name_001.bmp",
        assets.title);
    const bool button = loadBmpTexture(
        renderer,
        resourceRoot / "English.lproj" / "menu_button_top.bmp",
        assets.button);
    const bool cursor = loadBmpTexture(
        renderer, resourceRoot / "title_cursor_001.bmp", assets.cursor);
    return background && title && button && cursor;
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
        "Hills and Rivers Remain", kWindowWidth, kWindowHeight, 0);
    if (window == nullptr) {
        std::fprintf(stderr, "Title window creation failed: %s\n", SDL_GetError());
        SDL_Quit();
        return std::nullopt;
    }
    SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);
    if (renderer == nullptr) {
        std::fprintf(stderr, "Title renderer creation failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return std::nullopt;
    }
    (void)SDL_SetRenderVSync(renderer, 1);

    TitleAssets assets{};
    const bool assetsLoaded = loadTitleAssets(renderer, resourceRoot, assets);
    if (!assetsLoaded) {
        std::fprintf(stderr,
            "One or more original title images could not be loaded: %s\n",
            SDL_GetError());
    }

    constexpr std::array<SDL_FRect, 4> buttons{{
        {420.0F, 490.0F, 360.0F, 54.0F},
        {420.0F, 554.0F, 360.0F, 54.0F},
        {420.0F, 618.0F, 360.0F, 54.0F},
        {420.0F, 682.0F, 360.0F, 54.0F}
    }};
    constexpr std::array<std::string_view, 4> labels{{
        "NEW STORY", "CONTINUE", "FREE MAP", "EXIT"
    }};
    int selected = 0;
    bool running = true;
    bool generalPicker = false;
    std::int32_t generalId = 0;
    std::optional<TitleSelection> result;

    while (running) {
        SDL_Event event{};
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                running = false;
                result = TitleSelection{MenuAction::exit, generalId};
                break;
            }
            if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
                const SDL_Keycode key = event.key.key;
                if (generalPicker) {
                    if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) {
                        generalPicker = false;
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

                if (key == SDLK_UP || key == SDLK_LEFT) {
                    selected = (selected + 3) % 4;
                } else if (key == SDLK_DOWN || key == SDLK_RIGHT) {
                    selected = (selected + 1) % 4;
                } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER ||
                           key == SDLK_SPACE) {
                    if (selected == 0) {
                        generalPicker = true;
                    } else if (selected == 2) {
                        result = TitleSelection{MenuAction::freeMap, generalId};
                        running = false;
                    } else if (selected == 3) {
                        result = TitleSelection{MenuAction::exit, generalId};
                        running = false;
                    }
                } else if (key == SDLK_ESCAPE) {
                    result = TitleSelection{MenuAction::exit, generalId};
                    running = false;
                }
            }

            if (event.type == SDL_EVENT_MOUSE_BUTTON_UP &&
                event.button.button == SDL_BUTTON_LEFT) {
                const float x = event.button.x;
                const float y = event.button.y;
                if (generalPicker) {
                    const SDL_FRect previous{420.0F, 590.0F, 90.0F, 56.0F};
                    const SDL_FRect next{690.0F, 590.0F, 90.0F, 56.0F};
                    const SDL_FRect start{420.0F, 672.0F, 360.0F, 56.0F};
                    const SDL_FRect back{420.0F, 742.0F, 360.0F, 40.0F};
                    if (pointInside(x, y, previous)) {
                        generalId = (generalId + kGeneralCount - 1) % kGeneralCount;
                    } else if (pointInside(x, y, next)) {
                        generalId = (generalId + 1) % kGeneralCount;
                    } else if (pointInside(x, y, start)) {
                        result = TitleSelection{MenuAction::story, generalId};
                        running = false;
                    } else if (pointInside(x, y, back)) {
                        generalPicker = false;
                    }
                    continue;
                }
                for (std::size_t index = 0; index < buttons.size(); ++index) {
                    if (!pointInside(x, y, buttons[index])) continue;
                    selected = static_cast<int>(index);
                    if (index == 0u) generalPicker = true;
                    else if (index == 2u) {
                        result = TitleSelection{MenuAction::freeMap, generalId};
                        running = false;
                    } else if (index == 3u) {
                        result = TitleSelection{MenuAction::exit, generalId};
                        running = false;
                    }
                    break;
                }
            }
        }

        if (!running) break;

        int width = 0;
        int height = 0;
        (void)SDL_GetRenderOutputSize(renderer, &width, &height);
        (void)SDL_SetRenderDrawColor(renderer, 7, 12, 21, 255);
        (void)SDL_RenderClear(renderer);
        if (assets.background.texture != nullptr) {
            drawTexture(renderer, assets.background,
                SDL_FRect{0.0F, 0.0F,
                    static_cast<float>(width), static_cast<float>(height)});
        }
        if (assets.title.texture != nullptr) {
            const float targetWidth = std::min(
                570.0F, static_cast<float>(width) * 0.52F);
            const float ratio = static_cast<float>(assets.title.height) /
                static_cast<float>(std::max(1, assets.title.width));
            const float targetHeight = targetWidth * ratio;
            drawTexture(renderer, assets.title, SDL_FRect{
                (static_cast<float>(width) - targetWidth) * 0.5F,
                100.0F, targetWidth, targetHeight
            });
        }

        if (!generalPicker) {
            const SDL_FRect panel{390.0F, 466.0F, 420.0F, 292.0F};
            (void)SDL_SetRenderDrawColor(renderer, 7, 12, 21, 188);
            (void)SDL_RenderFillRect(renderer, &panel);
            for (std::size_t index = 0; index < buttons.size(); ++index) {
                const bool enabled = index != 1u;
                drawMenuButton(
                    renderer, buttons[index], labels[index],
                    selected == static_cast<int>(index), enabled,
                    &assets.button);
            }
            if (assets.cursor.texture != nullptr) {
                const SDL_FRect cursorRect{
                    buttons[static_cast<std::size_t>(selected)].x - 34.0F,
                    buttons[static_cast<std::size_t>(selected)].y + 8.0F,
                    22.0F, 38.0F
                };
                drawTexture(renderer, assets.cursor, cursorRect);
            }
            drawCenteredText(
                renderer, static_cast<float>(width) * 0.5F, 816.0F,
                "Hills and Rivers Remain — Windows");
        } else {
            const SDL_FRect panel{350.0F, 470.0F, 500.0F, 360.0F};
            (void)SDL_SetRenderDrawColor(renderer, 7, 12, 21, 228);
            (void)SDL_RenderFillRect(renderer, &panel);
            (void)SDL_SetRenderDrawColor(renderer, 218, 198, 155, 255);
            (void)SDL_RenderRect(renderer, &panel);
            drawCenteredText(renderer, 600.0F, 510.0F, "NEW STORY");
            drawCenteredText(renderer, 600.0F, 550.0F,
                "Select the General for State 1");
            drawMenuButton(renderer,
                SDL_FRect{420.0F, 590.0F, 90.0F, 56.0F},
                "<", false, true, &assets.button);
            drawMenuButton(renderer,
                SDL_FRect{690.0F, 590.0F, 90.0F, 56.0F},
                ">", false, true, &assets.button);
            drawCenteredText(renderer, 600.0F, 614.0F,
                "General ID: " + std::to_string(generalId));
            drawMenuButton(renderer,
                SDL_FRect{420.0F, 672.0F, 360.0F, 56.0F},
                "START STORY", true, true, &assets.button);
            drawMenuButton(renderer,
                SDL_FRect{420.0F, 742.0F, 360.0F, 40.0F},
                "BACK", false, true, &assets.button);
        }
        SDL_RenderPresent(renderer);
        SDL_Delay(8);
    }

    assets.destroy();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return result;
}

bool runStory(
    const std::filesystem::path& resourceRoot,
    std::int32_t playerGeneralId) {
    FreeMapViewHost gameHost;
    auto created = GameApplication::createFromStoryFiles(
        resourceRoot / "map.dat",
        resourceRoot / "stage.dat",
        0u,
        playerGeneralId,
        kStorySceneId,
        kArmySlotCount,
        gameHost,
        gameHost,
        gameHost);
    if (!created) {
        std::fprintf(stderr,
            "Story startup failed (error=%d, map=%d, stage=%d, events=%d, init=%d).\n",
            static_cast<int>(created.error),
            static_cast<int>(created.mapStateError),
            static_cast<int>(created.storyStageDataError),
            static_cast<int>(created.scriptEventError),
            static_cast<int>(created.scriptEventInitError));
        return false;
    }

    GameApplication& application = *created.application;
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
        resourceRoot / "English.lproj", 0);
    if (!localization.gameLoaded() ||
        !localization.commonSentenceLoaded() ||
        localization.storyText !=
            hills_and_rivers::resources::EventTextTableLoadStatus::loaded ||
        !localization.charaLoaded()) {
        std::fprintf(stderr,
            "Story localization is incomplete (Game=%d, CommonSentence=%d, StoryTxt00=%d, Chara=%d).\n",
            static_cast<int>(localization.game),
            static_cast<int>(localization.commonSentence),
            static_cast<int>(localization.storyText),
            static_cast<int>(localization.chara));
        return false;
    }
    (void)gameHost.loadItemLocalization(resourceRoot / "English.lproj");
    gameHost.setMapResourceDirectory(resourceRoot);

    ApplicationConfig config{};
    config.title = "Hills and Rivers Remain";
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
    if (!gameHost.loadStoryStageAnimation(resourceRoot, 0u)) {
        std::fprintf(stderr, "Story stage01 animation unavailable: %s\n",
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
        std::fprintf(stderr, "Story map_st terrain tiles unavailable: %s\n",
            gameHost.mapTextureStatus().c_str());
        shutdownStoryApplication();
        return false;
    }
    std::fprintf(stdout, "%s\n", gameHost.mapTextureStatus().c_str());

    while (application.iterate()) {
        gameHost.updateAudio();
    }
    gameHost.destroyRenderer();
    gameHost.shutdownAudio();
    application.shutdown();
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
    while (application.iterate()) gameHost.updateAudio();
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
