#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

namespace hills_and_rivers::events {

// One native NSString lineRangeForRange: result, represented as visible
// UTF-8 content without the line-terminator code units.
struct EventTextLine {
    std::string_view text{};
};

struct EventTextPage {
    std::vector<EventTextLine> lines{};
};

// NSString lineRangeForRange: recognizes the Cocoa line terminators below.
// The original EventText::createTextQueue groups three returned line ranges
// per deque entry. A trailing terminator does not synthesize another line.
[[nodiscard]] inline std::size_t eventTextLineTerminatorLength(
    std::string_view text,
    std::size_t offset) noexcept {
    if (offset >= text.size()) return 0u;

    const unsigned char first =
        static_cast<unsigned char>(text[offset]);
    if (first == '\r') {
        return offset + 1u < text.size() && text[offset + 1u] == '\n'
            ? 2u : 1u;
    }
    if (first == '\n' || first == '\v' || first == '\f') return 1u;

    // Unicode NEL (U+0085), LINE SEPARATOR (U+2028) and
    // PARAGRAPH SEPARATOR (U+2029) in UTF-8.
    if (offset + 1u < text.size() &&
        first == 0xC2u &&
        static_cast<unsigned char>(text[offset + 1u]) == 0x85u) {
        return 2u;
    }
    if (offset + 2u < text.size() &&
        first == 0xE2u &&
        static_cast<unsigned char>(text[offset + 1u]) == 0x80u &&
        (static_cast<unsigned char>(text[offset + 2u]) == 0xA8u ||
         static_cast<unsigned char>(text[offset + 2u]) == 0xA9u)) {
        return 3u;
    }
    return 0u;
}

[[nodiscard]] inline std::vector<EventTextPage> splitNativeEventTextPages(
    std::string_view text) {
    std::vector<EventTextPage> pages;
    EventTextPage page{};

    // NSString lineRangeForRange:NSMakeRange(0, 0) produces an empty range
    // for an empty NSString; createTextQueue still appends that one line.
    if (text.empty()) {
        page.lines.push_back({text});
        pages.push_back(std::move(page));
        return pages;
    }

    std::size_t offset = 0u;
    std::size_t lineOrdinal = 1u;
    while (offset < text.size()) {
        const std::size_t lineStart = offset;
        std::size_t terminatorStart = text.size();
        std::size_t terminatorLength = 0u;

        for (std::size_t index = lineStart; index < text.size(); ++index) {
            const std::size_t length =
                eventTextLineTerminatorLength(text, index);
            if (length != 0u) {
                terminatorStart = index;
                terminatorLength = length;
                break;
            }
        }

        if (terminatorLength == 0u) {
            page.lines.push_back({text.substr(lineStart)});
            offset = text.size();
        } else {
            const std::size_t lineRangeLength =
                terminatorStart - lineStart + terminatorLength;
            const bool bareCarriageReturnLineFeed =
                lineRangeLength == 2u &&
                text.substr(lineStart, lineRangeLength) == "\r\n";

            // Native special case: when lineRangeForRange: returns exactly
            // the two-unit CRLF string, createTextQueue compares that substring
            // with @"\r\n", appends only its first code unit, and advances
            // over both units. Visually this is one empty logical line.
            const std::size_t visibleLength = bareCarriageReturnLineFeed
                ? 0u : terminatorStart - lineStart;
            page.lines.push_back({
                text.substr(lineStart, visibleLength)
            });
            offset = terminatorStart + terminatorLength;
        }

        if (lineOrdinal % 3u == 0u) {
            pages.push_back(std::move(page));
            page = EventTextPage{};
        }
        ++lineOrdinal;
    }

    if (!page.lines.empty()) pages.push_back(std::move(page));
    return pages;
}

// EventText::touchEnd sets +0x1C0; update() subtracts eight from
// +0x1C4 each frame and advances only when the value becomes < -80.
class NativeEventTextPageTransition {
public:
    [[nodiscard]] bool begin() noexcept {
        if (active_) return false;
        active_ = true;
        counter_ = 0;
        return true;
    }

    [[nodiscard]] bool tick() noexcept {
        if (!active_) return false;
        counter_ -= 8;
        if (counter_ >= -80) return false;
        active_ = false;
        counter_ = 0;
        return true;
    }

    void reset() noexcept {
        active_ = false;
        counter_ = 0;
    }

    [[nodiscard]] bool active() const noexcept {
        return active_;
    }

    [[nodiscard]] std::int32_t counter() const noexcept {
        return counter_;
    }

private:
    bool active_{false};
    std::int32_t counter_{0};
};

class NativeEventTextPageQueue {
public:
    void load(std::string_view text) {
        pages_ = splitNativeEventTextPages(text);
        currentPageIndex_ = 0u;
    }

    [[nodiscard]] bool advance() noexcept {
        if (!hasNextPage()) return false;
        ++currentPageIndex_;
        return true;
    }

    [[nodiscard]] bool hasNextPage() const noexcept {
        return currentPageIndex_ + 1u < pages_.size();
    }

    [[nodiscard]] std::size_t pageCount() const noexcept {
        return pages_.size();
    }

    [[nodiscard]] std::size_t currentPageIndex() const noexcept {
        return currentPageIndex_;
    }

    [[nodiscard]] const EventTextPage* currentPage() const noexcept {
        return currentPageIndex_ < pages_.size()
            ? &pages_[currentPageIndex_]
            : nullptr;
    }

private:
    std::vector<EventTextPage> pages_{};
    std::size_t currentPageIndex_{0u};
};

} // namespace hills_and_rivers::events
