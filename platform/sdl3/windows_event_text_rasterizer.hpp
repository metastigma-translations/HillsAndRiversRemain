#pragma once

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace hills_and_rivers::platform::sdl3 {

struct RasterizedEventText {
    int width{0};
    int height{0};
    float measuredWidth{0.0F};
    // RGBA32 pixels containing white glyphs and grayscale coverage in alpha.
    std::vector<std::uint8_t> rgba{};
};

// Windows-only presentation adapter for the native iOS system-font path.
// The original uses UIFont::systemFontOfSize:; Arial is used here as a
// metrically similar installed Windows font. Geometry and glyph coverage are
// measured from GDI rather than estimated from UTF-8 byte counts.
class WindowsEventTextRasterizer final {
public:
    [[nodiscard]] static std::optional<RasterizedEventText> rasterizeUtf8(
        std::string_view text, int fontPixelHeight = 16) {
#if defined(_WIN32)
        constexpr std::size_t kMaxUtf8Bytes = 16384u;
        if (text.empty() || text.size() > kMaxUtf8Bytes ||
            text.size() >
                static_cast<std::size_t>(std::numeric_limits<int>::max()) ||
            fontPixelHeight <= 0 || fontPixelHeight > 64) {
            return std::nullopt;
        }

        const int inputLength = static_cast<int>(text.size());
        const int wideLength = MultiByteToWideChar(
            CP_UTF8, 0, text.data(), inputLength, nullptr, 0);
        if (wideLength <= 0) {
            return std::nullopt;
        }

        std::wstring wideText(static_cast<std::size_t>(wideLength), L'\0');
        if (MultiByteToWideChar(
                CP_UTF8, 0, text.data(), inputLength,
                wideText.data(), wideLength) != wideLength) {
            return std::nullopt;
        }

        HDC deviceContext = CreateCompatibleDC(nullptr);
        if (deviceContext == nullptr) {
            return std::nullopt;
        }

        HFONT font = CreateFontW(
            -fontPixelHeight, 0, 0, 0, FW_NORMAL,
            FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
            DEFAULT_PITCH | FF_DONTCARE, L"Arial");
        if (font == nullptr) {
            DeleteDC(deviceContext);
            return std::nullopt;
        }

        const HGDIOBJ previousFont = SelectObject(deviceContext, font);
        if (previousFont == nullptr || previousFont == HGDI_ERROR) {
            DeleteObject(font);
            DeleteDC(deviceContext);
            return std::nullopt;
        }

        SIZE extent{};
        TEXTMETRICW metrics{};
        const BOOL measured = GetTextExtentPoint32W(
            deviceContext, wideText.data(), wideLength, &extent);
        const BOOL gotMetrics = GetTextMetricsW(deviceContext, &metrics);
        if (measured == FALSE || gotMetrics == FALSE) {
            (void)SelectObject(deviceContext, previousFont);
            DeleteObject(font);
            DeleteDC(deviceContext);
            return std::nullopt;
        }

        constexpr int kGlyphPadding = 2;
        const LONG measuredWidth = std::max<LONG>(0, extent.cx);
        const int width = static_cast<int>(
            std::max<LONG>(1, extent.cx)) + kGlyphPadding;
        const int height = static_cast<int>(
            std::max<LONG>(
                std::max<LONG>(1, extent.cy), metrics.tmHeight)) +
            kGlyphPadding;
        if (width > 2048 || height > 128) {
            (void)SelectObject(deviceContext, previousFont);
            DeleteObject(font);
            DeleteDC(deviceContext);
            return std::nullopt;
        }

        BITMAPINFO bitmapInfo{};
        bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bitmapInfo.bmiHeader.biWidth = width;
        bitmapInfo.bmiHeader.biHeight = -height;
        bitmapInfo.bmiHeader.biPlanes = 1;
        bitmapInfo.bmiHeader.biBitCount = 32;
        bitmapInfo.bmiHeader.biCompression = BI_RGB;

        void* dibPixels = nullptr;
        HBITMAP bitmap = CreateDIBSection(
            deviceContext, &bitmapInfo, DIB_RGB_COLORS,
            &dibPixels, nullptr, 0);
        if (bitmap == nullptr || dibPixels == nullptr) {
            if (bitmap != nullptr) {
                DeleteObject(bitmap);
            }
            (void)SelectObject(deviceContext, previousFont);
            DeleteObject(font);
            DeleteDC(deviceContext);
            return std::nullopt;
        }

        const HGDIOBJ previousBitmap = SelectObject(deviceContext, bitmap);
        if (previousBitmap == nullptr || previousBitmap == HGDI_ERROR) {
            DeleteObject(bitmap);
            (void)SelectObject(deviceContext, previousFont);
            DeleteObject(font);
            DeleteDC(deviceContext);
            return std::nullopt;
        }

        const std::size_t pixelCount =
            static_cast<std::size_t>(width) *
            static_cast<std::size_t>(height);
        auto* source = static_cast<std::uint8_t*>(dibPixels);
        std::fill_n(source, pixelCount * 4u, static_cast<std::uint8_t>(0));

        (void)SetBkMode(deviceContext, TRANSPARENT);
        (void)SetTextColor(deviceContext, RGB(255, 255, 255));
        (void)SetTextAlign(
            deviceContext, TA_LEFT | TA_TOP | TA_NOUPDATECP);
        const BOOL drawn = TextOutW(
            deviceContext, 1, 1, wideText.data(), wideLength);

        RasterizedEventText result;
        result.width = width;
        result.height = height;
        result.measuredWidth = static_cast<float>(measuredWidth);
        result.rgba.resize(pixelCount * 4u);

        if (drawn != FALSE) {
            for (std::size_t index = 0; index < pixelCount; ++index) {
                const std::uint8_t* pixel = source + index * 4u;
                const std::uint8_t coverage =
                    std::max({pixel[0], pixel[1], pixel[2]});
                std::uint8_t* output = result.rgba.data() + index * 4u;
                output[0] = 255u;
                output[1] = 255u;
                output[2] = 255u;
                output[3] = coverage;
            }
        }

        (void)SelectObject(deviceContext, previousBitmap);
        (void)SelectObject(deviceContext, previousFont);
        DeleteObject(bitmap);
        DeleteObject(font);
        DeleteDC(deviceContext);

        if (drawn == FALSE) {
            return std::nullopt;
        }
        return result;
#else
        (void)text;
        (void)fontPixelHeight;
        return std::nullopt;
#endif
    }
};

}  // namespace hills_and_rivers::platform::sdl3
