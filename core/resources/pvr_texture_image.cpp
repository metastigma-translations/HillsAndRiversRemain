#include "pvr_texture_image.hpp"

#include "../../third_party/pvrtc/PVRTDecompress.h"

#include <fstream>
#include <limits>
#include <new>

namespace hills_and_rivers::resources {

PvrTextureImageResult decodePvrTextureImage(
    const std::uint8_t* bytes, std::size_t byteCount) noexcept {
    PvrTextureImageResult result{};
    if (bytes == nullptr) {
        result.error = PvrTextureImageError::null_input;
        return result;
    }

    const PvrTextureParseResult parsed = parsePvrTexture(bytes, byteCount);
    if (!parsed) {
        result.error = PvrTextureImageError::invalid_pvr;
        return result;
    }

    const PvrTextureView& view = parsed.texture;
    if (view.width > 8192u || view.height > 8192u) {
        result.error = PvrTextureImageError::dimensions_too_large;
        return result;
    }

    const std::uint64_t pixelCount =
        static_cast<std::uint64_t>(view.width) * view.height;
    if (pixelCount > std::numeric_limits<std::uint64_t>::max() / 4u) {
        result.error = PvrTextureImageError::decoded_image_too_large;
        return result;
    }
    const std::uint64_t decodedBytes = pixelCount * 4u;
    if (decodedBytes > kMaxPvrDecodedImageBytes ||
        decodedBytes > std::numeric_limits<std::size_t>::max()) {
        result.error = PvrTextureImageError::decoded_image_too_large;
        return result;
    }

    if (view.mipLevelCount == 0u) {
        result.error = PvrTextureImageError::invalid_pvr;
        return result;
    }
    const PvrMipLevel& largestMip = view.mipLevels[0];
    const std::uint64_t payloadStart =
        static_cast<std::uint64_t>(kPvrV2HeaderSize) +
        largestMip.payloadOffset;
    if (payloadStart > byteCount ||
        largestMip.payloadSize > byteCount - payloadStart ||
        largestMip.payloadSize > std::numeric_limits<std::uint32_t>::max()) {
        result.error = PvrTextureImageError::invalid_pvr;
        return result;
    }

    try {
        result.image.rgba.resize(static_cast<std::size_t>(decodedBytes));
    } catch (const std::bad_alloc&) {
        result.error = PvrTextureImageError::allocation_failed;
        return result;
    }

    std::uint32_t decodedCompressedBytes = 0u;
    try {
        decodedCompressedBytes = pvr::PVRTDecompressPVRTC(
            bytes + static_cast<std::size_t>(payloadStart),
            view.pixelFormat == PvrPixelFormat::rgbaPvrtc2Bpp ? 1u : 0u,
            view.width,
            view.height,
            result.image.rgba.data());
    } catch (const std::bad_alloc&) {
        result.image.rgba.clear();
        result.error = PvrTextureImageError::allocation_failed;
        return result;
    }
    if (decodedCompressedBytes != largestMip.payloadSize) {
        result.image.rgba.clear();
        result.error = PvrTextureImageError::decode_failed;
        return result;
    }

    result.image.width = view.width;
    result.image.height = view.height;
    result.image.pixelFormat = view.pixelFormat;
    result.error = PvrTextureImageError::success;
    return result;
}

PvrTextureImageResult loadPvrTextureImage(
    const std::filesystem::path& path,
    std::size_t maximumFileBytes) noexcept {
    PvrTextureImageResult result{};
    std::ifstream input(path, std::ios::binary);
    if (!input.is_open()) {
        result.error = PvrTextureImageError::file_not_found;
        return result;
    }

    input.seekg(0, std::ios::end);
    const std::streamoff end = input.tellg();
    if (end < 0) {
        result.error = PvrTextureImageError::file_size_unavailable;
        return result;
    }
    const auto fileBytes = static_cast<std::uint64_t>(end);
    if (fileBytes == 0u ||
        fileBytes > maximumFileBytes ||
        fileBytes > std::numeric_limits<std::size_t>::max() ||
        fileBytes > static_cast<std::uint64_t>(
            std::numeric_limits<std::streamsize>::max())) {
        result.error = PvrTextureImageError::file_too_large;
        return result;
    }

    try {
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(fileBytes));
        input.seekg(0, std::ios::beg);
        input.read(
            reinterpret_cast<char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
        if (!input || static_cast<std::size_t>(input.gcount()) != bytes.size()) {
            result.error = PvrTextureImageError::file_read_failed;
            return result;
        }
        return decodePvrTextureImage(bytes.data(), bytes.size());
    } catch (const std::bad_alloc&) {
        result.error = PvrTextureImageError::allocation_failed;
        return result;
    }
}

} // namespace hills_and_rivers::resources
