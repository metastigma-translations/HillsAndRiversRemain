#pragma once

#include <SDL3/SDL.h>

#include <filesystem>
#include <string>

namespace hills_and_rivers::platform::sdl3 {

struct SdlPngTextureResult {
    SDL_Texture* texture{nullptr};
    int width{0};
    int height{0};
    std::string error{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return texture != nullptr && error.empty();
    }
};

// Loads a standard PNG from the original loose game-resource tree and uploads
// its decoded RGBA pixels directly to SDL. The source PNG is never rewritten.
[[nodiscard]] SdlPngTextureResult loadSdlPngTexture(
    SDL_Renderer* renderer,
    const std::filesystem::path& path,
    SDL_ScaleMode scaleMode = SDL_SCALEMODE_LINEAR);

} // namespace hills_and_rivers::platform::sdl3
