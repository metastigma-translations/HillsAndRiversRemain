#pragma once

#include "../../core/engine/game_engine_runtime.hpp"
#include "../../core/engine/manager_runtime.hpp"
#include "../../core/game/map_navigation.hpp"
#include "../../core/game/map_route_runtime.hpp"
#include "game_application_host.hpp"
#include "sdl3_application.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

namespace hills_and_rivers::platform::sdl3 {

// Concrete SDL3 presentation/input owner for the first native Free Map view.
// It deliberately renders the decoded BASE_DATA graph, not fabricated terrain
// or interpolated army positions. The engine remains the owner of map state.
class FreeMapViewHost final : public engine::GameEngineHost,
                              public engine::ManagerRuntimeHost,
                              public GamePlatformServices,
                              public script::ScriptEventPredicateHost {
public:
    FreeMapViewHost() = default;
    FreeMapViewHost(const FreeMapViewHost&) = delete;
    FreeMapViewHost& operator=(const FreeMapViewHost&) = delete;

    ~FreeMapViewHost() override {
        destroyRenderer();
    }

    void attachRuntime(engine::GameEngineRuntime& runtime) noexcept {
        runtime_ = &runtime;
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
        (void)SDL_SetRenderVSync(renderer_, 1);
        lastRendererError_.clear();
        return true;
    }

    void destroyRenderer() noexcept {
        if (renderer_ != nullptr) {
            SDL_DestroyRenderer(renderer_);
            renderer_ = nullptr;
        }
    }

    [[nodiscard]] const std::string& lastRendererError() const noexcept {
        return lastRendererError_;
    }

    [[nodiscard]] std::int32_t selectedBase() const noexcept {
        return selectedBase_;
    }

    [[nodiscard]] std::int32_t targetBase() const noexcept {
        return targetBase_;
    }

    [[nodiscard]] bool hasRoutePreview() const noexcept {
        return routePreviewDirection_ >= 0;
    }

    // GameEngineHost: the map-view executable has no production script/dialog,
    // start-animation, texture or process-9 owner yet. Those callbacks remain
    // inert rather than claiming that an unavailable native service completed.
    void updateFlagAnimation() override {}
    [[nodiscard]] bool updateDialog() override { return false; }
    void loadMapTexture() override {}
    void updateStartAnimation() override {}
    void eventCtrl() override {}
    [[nodiscard]] bool scriptIsRunning() const override { return false; }

    void drawCurrentScene() override {
        if (renderer_ == nullptr) return;
        drawMap();
    }

    // Free Map bootstrap already evaluates the native condition categories
    // implemented by the Script runtime. This host deliberately leaves
    // unknown appearance/type-2/type-3 predicates unresolved instead of
    // guessing a match.
    script::ScriptEventPredicateHost* scriptEventPredicateHost() override {
        return this;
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
        std::size_t,
        const script::ScriptEventDescriptorState&,
        const script::ScriptEventCheckRequest&) const override {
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
        return game::SallyModeRawFields{
            -1, 0u, 0, -1, -1
        };
    }

    [[nodiscard]] std::optional<std::int32_t>
    scriptInitialEventArmyIndexA800() const override {
        return -1;
    }

    [[nodiscard]] std::optional<std::array<bool, 4>>
    scriptRuinStateFlagsA810() const override {
        return std::array<bool, 4>{{false, false, false, false}};
    }

    // ManagerRuntimeHost.
    void startChangeScene(
        engine::ManagerRuntime& manager,
        std::int32_t requestedSceneId) override {
        manager.setActiveSceneId(requestedSceneId);
    }
    void updateFps() override {}

    // GamePlatformServices.
    void onPlatformEvent(const PlatformEvent& event) override {
        if (event.type == PlatformEventType::mouse_button_down &&
            event.code == SDL_BUTTON_LEFT) {
            selectAt(event.x, event.y);
            return;
        }
        if (event.type == PlatformEventType::touch_down) {
            int width = 0;
            int height = 0;
            if (renderer_ != nullptr &&
                SDL_GetRenderOutputSize(renderer_, &width, &height)) {
                selectAt(event.x * static_cast<float>(width),
                         event.y * static_cast<float>(height));
            }
            return;
        }
        if (event.type == PlatformEventType::mouse_button_down &&
            event.code == SDL_BUTTON_RIGHT) {
            clearSelection();
            return;
        }
        if (event.type == PlatformEventType::key_down) {
            if (event.code == SDLK_ESCAPE || event.code == SDLK_BACKSPACE) {
                clearSelection();
            }
        }
    }

    void cancelTransientInput() override {}

    void onSurfaceRestored(SDL_Window* window) override {
        // A platform surface may have been recreated after backgrounding.
        // Recreate only the renderer; the game/map runtime stays alive.
        (void)attachWindow(window);
    }

private:
    struct ScreenPoint {
        float x{0.0F};
        float y{0.0F};
    };

    [[nodiscard]] const game::MapRouteRuntime* mapRuntime() const noexcept {
        return runtime_ == nullptr ? nullptr : &runtime_->mapRuntime();
    }

    [[nodiscard]] ScreenPoint toScreen(
        const game::BaseNativePosition& position,
        int width,
        int height) const noexcept {
        constexpr float minWorldX = 240.0F;
        constexpr float minWorldY = 160.0F;
        constexpr float maxWorldX = 1680.0F;
        constexpr float maxWorldY = 1456.0F;
        constexpr float margin = 44.0F;
        constexpr float headerHeight = 54.0F;

        const float availableWidth = std::max(
            1.0F, static_cast<float>(width) - margin * 2.0F);
        const float availableHeight = std::max(
            1.0F, static_cast<float>(height) - margin * 2.0F - headerHeight);
        const float scale = std::min(
            availableWidth / (maxWorldX - minWorldX),
            availableHeight / (maxWorldY - minWorldY));

        const float contentWidth = (maxWorldX - minWorldX) * scale;
        const float contentHeight = (maxWorldY - minWorldY) * scale;
        const float offsetX = (static_cast<float>(width) - contentWidth) * 0.5F;
        const float offsetY =
            headerHeight + (availableHeight - contentHeight) * 0.5F + margin;

        return {
            offsetX + (position.worldX84 - minWorldX) * scale,
            offsetY + (position.worldY88 - minWorldY) * scale
        };
    }

    void selectAt(float x, float y) {
        const auto* map = mapRuntime();
        if (map == nullptr || renderer_ == nullptr) return;

        int width = 0;
        int height = 0;
        if (!SDL_GetRenderOutputSize(renderer_, &width, &height)) return;

        std::int32_t nearestBase = -1;
        float nearestDistanceSquared = 18.0F * 18.0F;
        for (std::size_t baseIndex = 0; baseIndex < game::kBaseCount; ++baseIndex) {
            const game::BaseRuntimeRecord* base =
                map->baseRuntime().base(static_cast<std::int32_t>(baseIndex));
            if (base == nullptr || !base->occupied()) continue;
            const auto position = map->baseNativePosition(
                static_cast<std::int32_t>(baseIndex));
            if (!position.has_value()) continue;

            const ScreenPoint point = toScreen(*position, width, height);
            const float dx = point.x - x;
            const float dy = point.y - y;
            const float distanceSquared = dx * dx + dy * dy;
            if (distanceSquared < nearestDistanceSquared) {
                nearestDistanceSquared = distanceSquared;
                nearestBase = static_cast<std::int32_t>(baseIndex);
            }
        }

        if (nearestBase < 0) {
            clearSelection();
            return;
        }

        if (selectedBase_ < 0 || targetBase_ >= 0) {
            selectedBase_ = nearestBase;
            targetBase_ = -1;
            routePreviewDirection_ = -1;
            return;
        }

        if (nearestBase == selectedBase_) {
            clearSelection();
            return;
        }

        targetBase_ = nearestBase;
        const game::ChainDirectionResult direction =
            map->findChainDirection(selectedBase_, targetBase_);
        routePreviewDirection_ = direction.direction.has_value()
            ? static_cast<std::int32_t>(*direction.direction)
            : -1;
    }

    void clearSelection() noexcept {
        selectedBase_ = -1;
        targetBase_ = -1;
        routePreviewDirection_ = -1;
    }

    void drawText(float x, float y, const std::string& value) {
        if (renderer_ == nullptr) return;
        (void)SDL_RenderDebugText(renderer_, x, y, value.c_str());
    }

    void drawMap() {
        const auto* map = mapRuntime();
        if (map == nullptr || renderer_ == nullptr) return;

        int width = 0;
        int height = 0;
        if (!SDL_GetRenderOutputSize(renderer_, &width, &height)) return;

        (void)SDL_SetRenderDrawColor(renderer_, 13, 19, 30, 255);
        (void)SDL_RenderClear(renderer_);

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
                point.x - 6.0F, point.y - 6.0F, 12.0F, 12.0F
            };
            (void)SDL_RenderFillRect(renderer_, &node);

            if (static_cast<std::int32_t>(baseIndex) == selectedBase_) {
                (void)SDL_SetRenderDrawColor(renderer_, 255, 255, 255, 255);
                const SDL_FRect highlight{
                    point.x - 10.0F, point.y - 10.0F, 20.0F, 20.0F
                };
                (void)SDL_RenderRect(renderer_, &highlight);
            } else if (static_cast<std::int32_t>(baseIndex) == targetBase_) {
                (void)SDL_SetRenderDrawColor(renderer_, 242, 179, 78, 255);
                const SDL_FRect highlight{
                    point.x - 10.0F, point.y - 10.0F, 20.0F, 20.0F
                };
                (void)SDL_RenderRect(renderer_, &highlight);
            }

            (void)SDL_SetRenderDrawColor(renderer_, 205, 214, 225, 255);
            char label[8]{};
            std::snprintf(label, sizeof(label), "%02zu", baseIndex);
            drawText(point.x + 8.0F, point.y - 5.0F, label);
        }

        (void)SDL_SetRenderDrawColor(renderer_, 238, 242, 247, 255);
        drawText(18.0F, 14.0F, "Hills and Rivers Remain - Free Map");
        drawText(18.0F, 29.0F,
            "Left click: select source / adjacent target   Right click or ESC: clear   Wheel: not mapped");

        char selection[128]{};
        if (selectedBase_ < 0) {
            std::snprintf(selection, sizeof(selection),
                          "Select a base to inspect its road connections.");
        } else if (targetBase_ < 0) {
            std::snprintf(selection, sizeof(selection),
                          "Source: %d. Select an adjacent base for a route preview.",
                          selectedBase_);
        } else if (routePreviewDirection_ >= 0) {
            std::snprintf(selection, sizeof(selection),
                          "Route preview: %d -> %d (direction %d). Garrison/send UI not connected yet.",
                          selectedBase_, targetBase_, routePreviewDirection_);
        } else {
            std::snprintf(selection, sizeof(selection),
                          "No direct road: %d -> %d.",
                          selectedBase_, targetBase_);
        }
        drawText(18.0F, static_cast<float>(height) - 24.0F, selection);

        (void)SDL_RenderPresent(renderer_);
    }

    engine::GameEngineRuntime* runtime_{nullptr};
    SDL_Renderer* renderer_{nullptr};
    std::string lastRendererError_{};
    std::int32_t selectedBase_{-1};
    std::int32_t targetBase_{-1};
    std::int32_t routePreviewDirection_{-1};
};

} // namespace hills_and_rivers::platform::sdl3
