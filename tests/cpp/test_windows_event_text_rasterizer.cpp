#include "windows_event_text_rasterizer.hpp"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <string_view>

namespace {

bool expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

std::size_t coveredPixels(
    const hills_and_rivers::platform::sdl3::RasterizedEventText& raster) {
    std::size_t covered = 0u;
    for (std::size_t index = 3u; index < raster.rgba.size(); index += 4u) {
        if (raster.rgba[index] != 0u) {
            ++covered;
        }
    }
    return covered;
}

}  // namespace

int main() {
#if !defined(_WIN32)
    std::cerr << "[FAIL] Windows GDI text rasterizer test requires Win32.\n";
    return 1;
#else
    using hills_and_rivers::platform::sdl3::WindowsEventTextRasterizer;

    const auto narrow = WindowsEventTextRasterizer::rasterizeUtf8("iiii", 16);
    const auto wide = WindowsEventTextRasterizer::rasterizeUtf8("WWWW", 16);
    const auto cyrillic = WindowsEventTextRasterizer::rasterizeUtf8(
        "\xD0\x94\xD0\xB8\xD0\xB0\xD0\xBB\xD0\xBE\xD0\xB3", 16);
    const auto empty = WindowsEventTextRasterizer::rasterizeUtf8("", 16);
    const auto invalidSize = WindowsEventTextRasterizer::rasterizeUtf8("test", 0);

    if (!expect(narrow.has_value() && wide.has_value(),
                "GDI rasterizes basic UTF-8 text")) {
        return 1;
    }
    if (!expect(wide->measuredWidth > narrow->measuredWidth,
                "GDI text metrics preserve proportional glyph widths")) {
        return 1;
    }
    if (!expect(narrow->height > 0 && wide->height > 0 &&
                    narrow->rgba.size() ==
                        static_cast<std::size_t>(narrow->width) *
                            static_cast<std::size_t>(narrow->height) * 4u,
                "rasterized dimensions match RGBA32 storage")) {
        return 1;
    }
    if (!expect(coveredPixels(*narrow) > 0u &&
                    coveredPixels(*wide) > 0u,
                "rasterized glyphs contain non-transparent coverage")) {
        return 1;
    }
    if (!expect(cyrillic.has_value() && coveredPixels(*cyrillic) > 0u,
                "UTF-8 Cyrillic text produces a visible glyph mask")) {
        return 1;
    }
    if (!expect(!empty.has_value() && !invalidSize.has_value(),
                "empty text and invalid font sizes are rejected")) {
        return 1;
    }

    std::cout << "[PASS] Windows EventText proportional UTF-8 rasterizer\n";
    return 0;
#endif
}
