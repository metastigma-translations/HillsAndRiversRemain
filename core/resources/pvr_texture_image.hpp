#pragma once

#include "pvr_texture.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace hills_and_rivers::resources {

enum class PvrTextureImageError {
    success,
    null_input,
    invalid_pvr,
    dimensions_too_large,
    decoded_image_too_large,
    decode_failed,
    file_not_found,
    file_size_unavailable,
    file_too_large,
    file_read_failed,
    allocation_failed
};

struct PvrTextureImage {
    std::uint32_t width{0};
    std::uint32_t height{0};
    PvrPixelFormat pixelFormat{PvrPixelFormat::rgbaPvrtc4Bpp};
    // Byte order is R,G,B,A; callers may upload it as SDL_PIXELFORMAT_RGBA32.
    std::vector<std::uint8_t> rgba;
};

struct PvrTextureImageResult {
    PvrTextureImageError error{PvrTextureImageError::null_input};
    PvrTextureImage image{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return error == PvrTextureImageError::success;
    }
};

inline constexpr std::size_t kMaxPvrTextureFileBytes = 16u * 1024u * 1024u;
inline constexpr std::size_t kMaxPvrDecodedImageBytes = 128u * 1024u * 1024u;

// Decodes the largest mip level to portable RGBA8888. The parser still validates
// the complete declared mip payload before any decoder reads compressed bytes.
[[nodiscard]] PvrTextureImageResult decodePvrTextureImage(
    const std::uint8_t* bytes, std::size_t byteCount) noexcept;

[[nodiscard]] PvrTextureImageResult loadPvrTextureImage(
    const std::filesystem::path& path,
    std::size_t maximumFileBytes = kMaxPvrTextureFileBytes) noexcept;

} // namespace hills_and_rivers::resources
