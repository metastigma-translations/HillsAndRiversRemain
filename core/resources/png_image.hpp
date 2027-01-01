#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace hills_and_rivers::resources {

struct PngImage {
    std::uint32_t width{0};
    std::uint32_t height{0};
    // Straight-alpha RGBA8 pixels, top row first.
    std::vector<std::uint8_t> rgba{};
};

struct PngImageResult {
    PngImage image{};
    std::string error{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return error.empty() && !image.rgba.empty();
    }
};

// Decodes a standard PNG (not Apple CgBI) into straight-alpha RGBA8.
[[nodiscard]] PngImageResult decodePngImage(
    const std::uint8_t* bytes,
    std::size_t byteCount);

[[nodiscard]] PngImageResult loadPngImage(
    const std::filesystem::path& path);

} // namespace hills_and_rivers::resources
