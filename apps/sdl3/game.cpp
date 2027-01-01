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
    MenuTexture button{};
    MenuTexture cursor{};
    MenuTexture logo{};
    MenuTexture copyright{};
    MenuTexture modeSelect001{};
    MenuTexture modeSelect002{};
    MenuTexture modeSelect004{};
    MenuTexture helpFrame{};
    MenuTexture nameLite{};
    MenuTexture startButton{};

    void destroy() noexcept {
        button.destroy();
        cursor.destroy();
        logo.destroy();
        copyright.destroy();
        modeSelect001.destroy();
        modeSelect002.destroy();
        modeSelect004.destroy();
        helpFrame.destroy();
        nameLite.destroy();
        startButton.destroy();
    }
};

bool loadTitleAssets(
    SDL_Renderer* renderer,
    const std::filesystem::path& resourceRoot,
    TitleAssets& assets) {
    const auto english = resourceRoot / "English.lproj";
    const bool logo = loadBmpTexture(
        renderer, resourceRoot / "logo.bmp", assets.logo);
    const bool copyright = loadBmpTexture(
        renderer, resourceRoot / "copyright.bmp", assets.copyright);
    const bool cursor = loadBmpTexture(
        renderer, resourceRoot / "title_cursor_001.bmp", assets.cursor);
    const bool button = loadBmpTexture(
        renderer, english / "menu_button_top.bmp", assets.button);
    const bool mode001 = loadBmpTexture(
        renderer, english / "title_mode_select_001.bmp",
        assets.modeSelect001);
    const bool mode002 = loadBmpTexture(
        renderer, english / "title_mode_select_002.bmp",
        assets.modeSelect002);
    const bool mode004 = loadBmpTexture(
        renderer, english / "title_mode_select_004.bmp",
        assets.modeSelect004);
    const bool help = loadBmpTexture(
        renderer, resourceRoot / "title_help_frame.bmp", assets.helpFrame);
    const bool nameLite = loadBmpTexture(
        renderer, english / "title_name_lite_001.bmp", assets.nameLite);
    const bool start = loadBmpTexture(
        renderer, english / "b_start_001.bmp", assets.startButton);
    return logo && copyright && cursor && button && mode001 &&
        mode002 && mode004 && help && nameLite && start;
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

    // Scene::Boot draws the original logo/copyright textures before it asks
    // Manager to switch to Scene::Title. Keep this as a separate scene phase;
    // it is not part of the title menu or the Story bootstrap.
    for (int tick = 0; tick < 48 && running; ++tick) {
        SDL_Event event{};
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                running = false;
                result = TitleSelection{MenuAction::exit, 0};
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

        const float logoScale = std::min({
            1.0F,
            340.0F / static_cast<float>(std::max(1, assets.logo.width)),
            170.0F / static_cast<float>(std::max(1, assets.logo.height))
        });
        const float logoWidth = static_cast<float>(assets.logo.width) * logoScale;
        const float logoHeight = static_cast<float>(assets.logo.height) * logoScale;
        drawTexture(renderer, assets.logo,
            SDL_FRect{
                (480.0F - logoWidth) * 0.5F,
                112.0F - logoHeight * 0.5F,
                logoWidth, logoHeight
            },
            fade);
        const float copyrightWidth = static_cast<float>(assets.copyright.width);
        const float copyrightHeight = static_cast<float>(assets.copyright.height);
        drawTexture(renderer, assets.copyright,
            SDL_FRect{
                (480.0F - copyrightWidth) * 0.5F,
                292.0F - copyrightHeight,
                copyrightWidth, copyrightHeight
            },
            fade);
        SDL_RenderPresent(renderer);
        SDL_Delay(33);
    }

    // The original Title owns TitlePicker, StoryMenu and FreeMenu as separate
    // children. Keep those states separate here instead of presenting New
    // Story/Continue/Free Map/Exit as four invented top-level buttons.
    // Original atlas layout: title_mode_select_001 contains six 40px
    // rows; title_mode_select_002 contains Description and Options in the
    // same 40px row format. Native createList orders the visible modes as
    // Story, Free, Tutorial, Epilogue, Network, Resume, Description, Options.
    constexpr std::array<SDL_FRect, 8> mainButtons{{
        {12.0F, 60.0F, 225.0F, 32.5F},
        {12.0F, 92.5F, 225.0F, 32.5F},
        {12.0F, 125.0F, 225.0F, 32.5F},
        {12.0F, 157.5F, 225.0F, 32.5F},
        {12.0F, 190.0F, 225.0F, 32.5F},
        {12.0F, 222.5F, 225.0F, 32.5F},
        {12.0F, 255.0F, 225.0F, 32.5F},
        {12.0F, 287.5F, 225.0F, 32.5F}
    }};
    constexpr std::array<std::int32_t, 8> nativeModeRows{{
        0, 1, 5, 2, 4, 3, 6, 7
    }};
    constexpr SDL_FRect nativeStartButton{
        221.0F, 187.0F, 256.0F, 64.0F
    };
    constexpr std::array<SDL_FRect, 2> submenuButtons{{
        nativeStartButton,
        {365.0F, 270.0F, 105.0F, 28.0F}
    }};
    constexpr std::array<SDL_FRect, 4> generalButtons{{
        {174.0F, 215.0F, 40.0F, 28.0F},
        {266.0F, 215.0F, 40.0F, 28.0F},
        {174.0F, 249.0F, 132.0F, 28.0F},
        {194.0F, 281.0F, 92.0F, 24.0F}
    }};

    int selected = 0; // Story Mode is the first native TitlePicker entry.
    int submenuSelected = 0;
    bool storyMenuOpen = false;
    bool freeMenuOpen = false;
    bool explainOpen = false;
    bool optionOpen = false;
    bool generalPicker = false;
    std::int32_t generalId = 0;
    Uint64 nextAnimationTick = SDL_GetTicks();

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

                if (explainOpen || optionOpen) {
                    if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE ||
                        key == SDLK_RETURN || key == SDLK_SPACE) {
                        explainOpen = false;
                        optionOpen = false;
                    }
                    continue;
                }

                if (storyMenuOpen || freeMenuOpen) {
                    if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) {
                        storyMenuOpen = false;
                        freeMenuOpen = false;
                        submenuSelected = 0;
                    } else if (key == SDLK_UP || key == SDLK_LEFT) {
                        submenuSelected = (submenuSelected + 1) % 2;
                    } else if (key == SDLK_DOWN || key == SDLK_RIGHT) {
                        submenuSelected = (submenuSelected + 1) % 2;
                    } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER ||
                               key == SDLK_SPACE) {
                        if (submenuSelected == 0) {
                            if (storyMenuOpen) {
                                generalPicker = true;
                                storyMenuOpen = false;
                            } else {
                                result = TitleSelection{
                                    MenuAction::freeMap, generalId
                                };
                                running = false;
                            }
                        } else {
                            storyMenuOpen = false;
                            freeMenuOpen = false;
                        }
                    }
                    continue;
                }

                if (key == SDLK_UP || key == SDLK_LEFT) {
                    selected = (selected + 7) % 8;
                } else if (key == SDLK_DOWN || key == SDLK_RIGHT) {
                    selected = (selected + 1) % 8;
                } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER ||
                           key == SDLK_SPACE) {
                    switch (selected) {
                    case 0:
                        storyMenuOpen = true;
                        submenuSelected = 0;
                        break;
                    case 1:
                        freeMenuOpen = true;
                        submenuSelected = 0;
                        break;
                    case 6:
                        explainOpen = true;
                        break;
                    case 7:
                        optionOpen = true;
                        break;
                    default:
                        // Tutorial, Epilogue, Resume and Network are not yet
                        // connected to their native Manager/SaveData services.
                        // Keep them visible in the original order but fail closed.
                        break;
                    }
                } else if (key == SDLK_ESCAPE) {
                    result = TitleSelection{MenuAction::exit, generalId};
                    running = false;
                }
            }

            if (event.type == SDL_EVENT_MOUSE_BUTTON_UP &&
                event.button.button == SDL_BUTTON_LEFT) {
                const float x = event.button.x * 0.5F;
                const float y = event.button.y * 0.5F;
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
                    continue;
                }
                if (explainOpen || optionOpen) {
                    explainOpen = false;
                    optionOpen = false;
                    continue;
                }
                if (storyMenuOpen || freeMenuOpen) {
                    if (pointInside(x, y, submenuButtons[0])) {
                        submenuSelected = 0;
                        if (storyMenuOpen) {
                            generalPicker = true;
                            storyMenuOpen = false;
                        } else {
                            result = TitleSelection{
                                MenuAction::freeMap, generalId
                            };
                            running = false;
                        }
                    } else if (pointInside(x, y, submenuButtons[1])) {
                        storyMenuOpen = false;
                        freeMenuOpen = false;
                    }
                    continue;
                }
                bool clickedStart = pointInside(x, y, nativeStartButton);
                for (std::size_t index = 0; index < mainButtons.size(); ++index) {
                    if (!pointInside(x, y, mainButtons[index])) continue;
                    selected = static_cast<int>(index);
                    clickedStart = false;
                    break;
                }
                if (clickedStart) {
                    switch (selected) {
                    case 0: storyMenuOpen = true; submenuSelected = 0; break;
                    case 1: freeMenuOpen = true; submenuSelected = 0; break;
                    case 6: explainOpen = true; break;
                    case 7: optionOpen = true; break;
                    default: break;
                    }
                }
            }
        }

        if (!running) break;

        const Uint64 now = SDL_GetTicks();
        while (now >= nextAnimationTick) {
            titleHost.advanceTitleAnimation();
            nextAnimationTick += 33u;
        }
        (void)SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        (void)SDL_RenderClear(renderer);
        (void)titleHost.drawTitleAnimationFrame(480, 320);

        const SDL_FRect panel = generalPicker
            ? SDL_FRect{145.0F, 184.0F, 190.0F, 126.0F}
            : (storyMenuOpen || freeMenuOpen)
                ? SDL_FRect{265.0F, 180.0F, 205.0F, 110.0F}
                : (explainOpen || optionOpen)
                    ? SDL_FRect{250.0F, 180.0F, 220.0F, 110.0F}
                    : SDL_FRect{258.0F, 124.0F, 212.0F, 180.0F};
        if (generalPicker || storyMenuOpen || freeMenuOpen ||
            explainOpen || optionOpen) {
            (void)SDL_SetRenderDrawColor(renderer, 8, 11, 18, 188);
            (void)SDL_RenderFillRect(renderer, &panel);
        }

        if (generalPicker) {
            drawCenteredText(renderer, 240.0F, 194.0F, "STORY — NEW GAME");
            drawCenteredText(renderer, 240.0F, 204.0F,
                "General: " + std::to_string(generalId));
            drawMenuButton(renderer, generalButtons[0], "<", false, true,
                &assets.button);
            drawMenuButton(renderer, generalButtons[1], ">", false, true,
                &assets.button);
            drawMenuButton(renderer, generalButtons[2], "START", true, true,
                &assets.button);
            drawMenuButton(renderer, generalButtons[3], "BACK", false, true,
                &assets.button);
        } else if (storyMenuOpen || freeMenuOpen) {
            // The original title assets provide the Start Game button. The
            // Windows Story bootstrap remains a separate handoff after this
            // child-menu action; Continue/save restoration is not fabricated.
            drawTextureRegion(
                renderer, assets.modeSelect004,
                SDL_FRect{0.0F, 0.0F, 256.0F, 64.0F},
                nativeStartButton);
            drawMenuButton(renderer, submenuButtons[1], "BACK",
                submenuSelected == 1, true, &assets.button);
        } else if (explainOpen || optionOpen) {
            drawCenteredText(renderer, 360.0F, 199.0F,
                explainOpen ? "EXPLAIN MODE" : "OPTION");
            drawCenteredText(renderer, 360.0F, 224.0F,
                explainOpen ? "Game rules and controls" :
                    "Windows option controls are not connected");
            drawCenteredText(renderer, 360.0F, 263.0F, "ENTER / ESC — BACK");
        } else {
            for (std::size_t index = 0; index < mainButtons.size(); ++index) {
                const std::int32_t row = nativeModeRows[index];
                const bool inPrimaryAtlas = row < 6;
                const MenuTexture& atlas = inPrimaryAtlas
                    ? assets.modeSelect001 : assets.modeSelect002;
                const std::int32_t atlasRow = inPrimaryAtlas ? row : row - 6;
                const SDL_FRect sourceRect{
                    0.0F, static_cast<float>(atlasRow * 40),
                    225.0F, 40.0F
                };
                drawTextureRegion(
                    renderer, atlas, sourceRect, mainButtons[index],
                    selected == static_cast<int>(index) ? 255 : 220);
            }

            // Native TitlePicker::drawGameStart uses the original 256x64
            // Start Game art at (221,187) in the 480x320 canvas.
            drawTextureRegion(
                renderer, assets.modeSelect004,
                SDL_FRect{0.0F, 0.0F, 256.0F, 64.0F},
                nativeStartButton);

            if (assets.cursor.texture != nullptr) {
                const SDL_FRect cursorRect{
                    5.0F,
                    mainButtons[static_cast<std::size_t>(selected)].y + 6.0F,
                    18.0F,
                    20.0F
                };
                drawTexture(renderer, assets.cursor, cursorRect);
            }
        }

        SDL_RenderPresent(renderer);
        SDL_Delay(4);
    }

    assets.destroy();
    titleHost.destroyRenderer();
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
