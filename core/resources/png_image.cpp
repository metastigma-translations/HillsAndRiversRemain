#include "png_image.hpp"

#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STB_IMAGE_IMPLEMENTATION
#include "../../third_party/stb/stb_image.h"

#include <array>
#include <fstream>
#include <limits>
#include <new>
#include <utility>

namespace hills_and_rivers::resources {
namespace {

constexpr std::array<std::uint8_t, 8> kPngSignature{{
    0x89u, 0x50u, 0x4Eu, 0x47u, 0x0Du, 0x0Au, 0x1Au, 0x0Au
}};
constexpr std::size_t kMaximumFileBytes = 256u * 1024u * 1024u;
constexpr std::uint32_t kMaximumDimension = 16384u;
constexpr std::uint64_t kMaximumPixelCount = 16'777'216u;

PngImageResult failure(std::string message) {
    PngImageResult result{};
    result.error = std::move(message);
    return result;
}

} // namespace

PngImageResult decodePngImage(
    const std::uint8_t* bytes,
    std::size_t byteCount) {
    if (bytes == nullptr || byteCount < kPngSignature.size()) {
        return failure("PNG data is empty or truncated");
    }
    if (byteCount > kMaximumFileBytes ||
        byteCount > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        return failure("PNG file exceeds the 256 MiB safety limit");
    }
    for (std::size_t index = 0; index < kPngSignature.size(); ++index) {
        if (bytes[index] != kPngSignature[index]) {
            return failure("resource is not a standard PNG file");
        }
    }

    const int inputLength = static_cast<int>(byteCount);
    int width = 0;
    int height = 0;
    int sourceChannels = 0;
    if (stbi_info_from_memory(
            bytes, inputLength, &width, &height, &sourceChannels) == 0) {
        const char* reason = stbi_failure_reason();
        return failure(
            std::string("PNG header could not be decoded: ") +
            (reason != nullptr ? reason : "unknown stb_image error"));
    }
    if (width <= 0 || height <= 0 ||
        static_cast<std::uint32_t>(width) > kMaximumDimension ||
        static_cast<std::uint32_t>(height) > kMaximumDimension ||
        static_cast<std::uint64_t>(width) *
            static_cast<std::uint64_t>(height) > kMaximumPixelCount ||
        sourceChannels < 1 || sourceChannels > 4) {
        return failure("PNG dimensions or colour channels exceed supported limits");
    }

    int decodedWidth = 0;
    int decodedHeight = 0;
    int decodedChannels = 0;
    stbi_uc* decoded = stbi_load_from_memory(
        bytes, inputLength, &decodedWidth, &decodedHeight,
        &decodedChannels, STBI_rgb_alpha);
    if (decoded == nullptr) {
        const char* reason = stbi_failure_reason();
        return failure(
            std::string("PNG pixels could not be decoded: ") +
            (reason != nullptr ? reason : "unknown stb_image error"));
    }

    if (decodedWidth != width || decodedHeight != height) {
        stbi_image_free(decoded);
        return failure("PNG dimensions changed between header and pixel decoding");
    }

    PngImageResult result{};
    result.image.width = static_cast<std::uint32_t>(width);
    result.image.height = static_cast<std::uint32_t>(height);
    try {
        const std::size_t rgbaBytes =
            static_cast<std::size_t>(width) *
            static_cast<std::size_t>(height) * 4u;
        result.image.rgba.assign(decoded, decoded + rgbaBytes);
    } catch (const std::bad_alloc&) {
        stbi_image_free(decoded);
        return failure("not enough memory for decoded PNG pixels");
    }
    stbi_image_free(decoded);
    return result;
}

PngImageResult loadPngImage(const std::filesystem::path& path) {
    std::error_code fileError;
    const std::uintmax_t fileSize = std::filesystem::file_size(path, fileError);
    if (fileError || fileSize == 0u) {
        return failure("PNG file is missing or cannot be sized: " + path.u8string());
    }
    if (fileSize > kMaximumFileBytes) {
        return failure("PNG file exceeds the 256 MiB safety limit: " + path.u8string());
    }

    std::vector<std::uint8_t> bytes;
    try {
        bytes.resize(static_cast<std::size_t>(fileSize));
    } catch (const std::bad_alloc&) {
        return failure("not enough memory to read PNG file: " + path.u8string());
    }

    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        return failure("PNG file could not be opened: " + path.u8string());
    }
    stream.read(
        reinterpret_cast<char*>(bytes.data()),
        static_cast<std::streamsize>(bytes.size()));
    if (!stream || static_cast<std::size_t>(stream.gcount()) != bytes.size()) {
        return failure("PNG file could not be read completely: " + path.u8string());
    }
    return decodePngImage(bytes.data(), bytes.size());
}

} // namespace hills_and_rivers::resources
