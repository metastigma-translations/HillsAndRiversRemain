#include "sdl3_png_texture.hpp"

#include "../../core/resources/png_image.hpp"

#include <cstdint>
#include <limits>
#include <utility>

namespace hills_and_rivers::platform::sdl3 {

SdlPngTextureResult loadSdlPngTexture(
    SDL_Renderer* renderer,
    const std::filesystem::path& path,
    SDL_ScaleMode scaleMode) {
    SdlPngTextureResult result{};
    if (renderer == nullptr) {
        result.error = "PNG texture upload requires an active SDL renderer";
        return result;
    }

    auto decoded = resources::loadPngImage(path);
    if (!decoded) {
        result.error = path.u8string() + ": " + decoded.error;
        return result;
    }

    if (decoded.image.width >
            static_cast<std::uint32_t>(std::numeric_limits<int>::max()) ||
        decoded.image.height >
            static_cast<std::uint32_t>(std::numeric_limits<int>::max()) ||
        decoded.image.width >
            static_cast<std::uint32_t>(std::numeric_limits<int>::max() / 4)) {
        result.error = path.u8string() + ": PNG dimensions cannot be uploaded to SDL";
        return result;
    }

    result.width = static_cast<int>(decoded.image.width);
    result.height = static_cast<int>(decoded.image.height);
    result.texture = SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_RGBA32,
        SDL_TEXTUREACCESS_STATIC,
        result.width,
        result.height);
    if (result.texture == nullptr) {
        result.error = path.u8string() +
            ": SDL_CreateTexture failed: " + SDL_GetError();
        return result;
    }

    const int pitch = result.width * 4;
    if (!SDL_UpdateTexture(
            result.texture, nullptr, decoded.image.rgba.data(), pitch) ||
        !SDL_SetTextureBlendMode(result.texture, SDL_BLENDMODE_BLEND) ||
        !SDL_SetTextureScaleMode(result.texture, scaleMode)) {
        result.error = path.u8string() +
            ": SDL PNG texture upload failed: " + SDL_GetError();
        SDL_DestroyTexture(result.texture);
        result.texture = nullptr;
        result.width = 0;
        result.height = 0;
        return result;
    }
    return result;
}

} // namespace hills_and_rivers::platform::sdl3
