#include "../../core/resources/png_image.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace {

constexpr std::array<std::uint8_t, 78> kTwoByTwoPng{{
    0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,
    0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,
    0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x02,
    0x08,0x06,0x00,0x00,0x00,0x72,0xB6,0x0D,
    0x24,0x00,0x00,0x00,0x15,0x49,0x44,0x41,
    0x54,0x78,0x9C,0x63,0xF8,0xCF,0xC0,0xF0,
    0x1F,0x08,0x1B,0x18,0x80,0x34,0x08,0x30,
    0x00,0x00,0x43,0xD3,0x08,0x79,0xC9,0x15,
    0x1C,0x0F,0x00,0x00,0x00,0x00,0x49,0x45,
    0x4E,0x44,0xAE,0x42,0x60,0x82
}};

int fail(const char* message) {
    std::cerr << message << '\n';
    return 1;
}

} // namespace

int main() {
    const auto decoded = hills_and_rivers::resources::decodePngImage(
        kTwoByTwoPng.data(), kTwoByTwoPng.size());
    if (!decoded) return fail(decoded.error.c_str());
    if (decoded.image.width != 2u || decoded.image.height != 2u) {
        return fail("standard PNG dimensions were not preserved");
    }
    constexpr std::array<std::uint8_t, 16> expected{{
        255, 0, 0, 255, 0, 255, 0, 128,
        0, 0, 255, 255, 255, 255, 255, 0
    }};
    if (decoded.image.rgba.size() != expected.size() ||
        !std::equal(
            decoded.image.rgba.begin(), decoded.image.rgba.end(),
            expected.begin(), expected.end())) {
        return fail("decoded PNG RGBA pixels or alpha channel differ");
    }

    const std::array<std::uint8_t, 8> invalidSignature{{
        0x00, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A
    }};
    const auto invalid = hills_and_rivers::resources::decodePngImage(
        invalidSignature.data(), invalidSignature.size());
    if (invalid) return fail("invalid PNG signature was accepted");

    const std::filesystem::path temporary =
        std::filesystem::temp_directory_path() / "hrr_standard_png_test.png";
    {
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        if (!output) return fail("could not create temporary PNG fixture");
        output.write(
            reinterpret_cast<const char*>(kTwoByTwoPng.data()),
            static_cast<std::streamsize>(kTwoByTwoPng.size()));
        if (!output) return fail("could not write temporary PNG fixture");
    }
    const auto loaded = hills_and_rivers::resources::loadPngImage(temporary);
    std::error_code removeError;
    std::filesystem::remove(temporary, removeError);
    if (!loaded || loaded.image.rgba != decoded.image.rgba) {
        return fail("filesystem PNG loading did not preserve decoded pixels");
    }

    std::cout << "Standard PNG RGBA decoding tests passed.\n";
    return 0;
}
