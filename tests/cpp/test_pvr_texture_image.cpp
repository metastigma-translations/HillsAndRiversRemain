#include "../../core/game/native_map_view_transform.hpp"
#include "../../core/resources/pvr_texture_image.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using namespace hills_and_rivers::resources;

namespace {

bool expect(bool condition, const char* message) {
    if (!condition) std::cerr << "[FAIL] " << message << '\n';
    return condition;
}

void writeLe32(std::vector<std::uint8_t>& bytes,
               std::size_t offset, std::uint32_t value) {
    for (std::size_t i = 0; i < 4u; ++i) {
        bytes[offset + i] = static_cast<std::uint8_t>(
            (value >> (i * 8u)) & 0xFFu);
    }
}

std::vector<std::uint8_t> makePvr(std::uint8_t format) {
    constexpr std::uint32_t width = 512u;
    constexpr std::uint32_t height = 512u;
    const std::uint32_t payloadBytes =
        format == 24u ? (width * height / 4u) : (width * height / 2u);
    std::vector<std::uint8_t> bytes(
        kPvrV2HeaderSize + payloadBytes, 0u);
    writeLe32(bytes, 0x04u, height);
    writeLe32(bytes, 0x08u, width);
    bytes[0x10u] = format;
    writeLe32(bytes, 0x14u, payloadBytes);
    writeLe32(bytes, 0x2Cu, kPvrV2Magic);
    return bytes;
}

bool testDecodesPvrtc2And4BppToRgba8888() {
    const auto twoBppBytes = makePvr(24u);
    const auto fourBppBytes = makePvr(25u);
    const auto twoBpp = decodePvrTextureImage(
        twoBppBytes.data(), twoBppBytes.size());
    const auto fourBpp = decodePvrTextureImage(
        fourBppBytes.data(), fourBppBytes.size());

    return expect(static_cast<bool>(twoBpp),
                  "PVRTC 2bpp fixture decodes")
        && expect(static_cast<bool>(fourBpp),
                  "PVRTC 4bpp fixture decodes")
        && expect(twoBpp.image.width == 512u &&
                  twoBpp.image.height == 512u &&
                  twoBpp.image.rgba.size() == 512u * 512u * 4u,
                  "2bpp output is a full RGBA8888 image")
        && expect(fourBpp.image.width == 512u &&
                  fourBpp.image.height == 512u &&
                  fourBpp.image.rgba.size() == 512u * 512u * 4u,
                  "4bpp output is a full RGBA8888 image");
}

bool testDecodesFullMap32MipChain() {
    std::vector<std::uint8_t> bytes(174900u, 0u);
    writeLe32(bytes, 0x04u, 512u);
    writeLe32(bytes, 0x08u, 512u);
    bytes[0x10u] = 25u;
    writeLe32(bytes, 0x14u, 174848u);
    writeLe32(bytes, 0x2Cu, kPvrV2Magic);
    const auto parsed = parsePvrTexture(bytes.data(), bytes.size());
    const auto decoded = decodePvrTextureImage(bytes.data(), bytes.size());
    return expect(static_cast<bool>(parsed) &&
                  parsed.texture.mipLevelCount == 10u &&
                  parsed.texture.uploadedPayloadSize == 174848u,
                  "map32 PVR file validates its complete ten-level mip chain")
        && expect(static_cast<bool>(decoded) &&
                  decoded.image.width == 512u &&
                  decoded.image.height == 512u &&
                  decoded.image.rgba.size() == 512u * 512u * 4u,
                  "map32 PVR largest mip decodes to RGBA8888");
}

bool testRejectsTruncatedAndInvalidPvr() {
    auto truncated = makePvr(25u);
    truncated.resize(40u);
    const auto shortHeader = decodePvrTextureImage(
        truncated.data(), truncated.size());

    auto invalid = makePvr(25u);
    invalid[0x2Cu] = 'X';
    const auto badMagic = decodePvrTextureImage(
        invalid.data(), invalid.size());

    return expect(shortHeader.error == PvrTextureImageError::invalid_pvr,
                  "truncated PVR header is rejected")
        && expect(badMagic.error == PvrTextureImageError::invalid_pvr,
                  "invalid PVR magic is rejected")
        && expect(decodePvrTextureImage(nullptr, 0u).error ==
                      PvrTextureImageError::null_input,
                  "null image data is rejected");
}

bool testLoadsPvrFromDisk() {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() /
        "hrr_pvr_texture_image_test.pvr";
    std::error_code removeError;
    std::filesystem::remove(path, removeError);
    const auto bytes = makePvr(25u);
    {
        std::ofstream output(path, std::ios::binary);
        if (!output.is_open()) {
            return expect(false, "temporary PVR fixture can be created");
        }
        output.write(reinterpret_cast<const char*>(bytes.data()),
                     static_cast<std::streamsize>(bytes.size()));
        if (!output) {
            std::filesystem::remove(path, removeError);
            return expect(false, "temporary PVR fixture is written");
        }
    }

    const auto loaded = loadPvrTextureImage(path);
    const auto tooLarge = loadPvrTextureImage(path, 64u);
    std::filesystem::remove(path, removeError);

    return expect(static_cast<bool>(loaded) &&
                  loaded.image.rgba.size() == 512u * 512u * 4u,
                  "disk loader reads and decodes a bounded PVR")
        && expect(tooLarge.error == PvrTextureImageError::file_too_large,
                  "disk loader rejects an over-limit PVR");
}

bool testNativeStageDimensionsAndTileCropping() {
    const auto freeMap = hills_and_rivers::game::nativeMapStageDimensions(31);
    const auto story = hills_and_rivers::game::nativeMapStageDimensions(0);
    const auto rightBottom =
        hills_and_rivers::game::nativeMapTileRegion(31, 3, 3);
    const auto rightEdge =
        hills_and_rivers::game::nativeMapTileRegion(31, 3, 0);
    const auto bottomEdge =
        hills_and_rivers::game::nativeMapTileRegion(31, 0, 3);
    const auto outside =
        hills_and_rivers::game::nativeMapTileRegion(31, 4, 0);
    return expect(freeMap.has_value() &&
                  freeMap->width == 2047 && freeMap->height == 1759,
                  "Free Map section 31 uses native 2047x1759 bounds")
        && expect(story.has_value() &&
                  story->width == 1247 && story->height == 1023,
                  "Story map dimensions use its native matrix entry")
        && expect(rightBottom.has_value() &&
                  rightBottom->worldX == 1536 &&
                  rightBottom->worldY == 1536 &&
                  rightBottom->visibleWidth == 511 &&
                  rightBottom->visibleHeight == 223,
                  "map32 bottom-right tile is clipped to 511x223")
        && expect(rightEdge.has_value() &&
                  rightEdge->visibleWidth == 511 &&
                  rightEdge->visibleHeight == 512,
                  "map32 right column is clipped horizontally")
        && expect(bottomEdge.has_value() &&
                  bottomEdge->visibleWidth == 512 &&
                  bottomEdge->visibleHeight == 223,
                  "map32 bottom row is clipped vertically")
        && expect(!outside.has_value() &&
                  !hills_and_rivers::game::nativeMapStageDimensions(-1).has_value() &&
                  !hills_and_rivers::game::nativeMapStageDimensions(40).has_value(),
                  "out-of-grid tiles and invalid scene selectors are rejected");
}

} // namespace

int main(int argc, char** argv) {
    const bool passed =
        testDecodesPvrtc2And4BppToRgba8888()
        && testDecodesFullMap32MipChain()
        && testRejectsTruncatedAndInvalidPvr()
        && testLoadsPvrFromDisk()
        && testNativeStageDimensionsAndTileCropping();
    if (!passed) return 1;
    std::cout << "[PASS] 5 PVR image and map-dimension test groups\n";

    // Optional real-resource mode is used by Windows CI after the catalogued
    // map32 files have been expanded from repository storage into loose files.
    for (int index = 1; index < argc; ++index) {
        const std::filesystem::path path(argv[index]);
        const auto decoded = loadPvrTextureImage(path);
        if (!decoded) {
            std::cerr << "[FAIL] original PVR resource did not decode: "
                      << path.string() << " (error="
                      << static_cast<int>(decoded.error) << ")\n";
            return 1;
        }
        if (decoded.image.width != 512u || decoded.image.height != 512u ||
            decoded.image.rgba.size() != 512u * 512u * 4u) {
            std::cerr << "[FAIL] original PVR resource has unexpected decoded "
                      << "dimensions: " << path.string() << "\n";
            return 1;
        }
    }
    if (argc > 1) {
        std::cout << "[PASS] decoded " << (argc - 1)
                  << " original loose map32 PVR resources\n";
    }
    return 0;
}
