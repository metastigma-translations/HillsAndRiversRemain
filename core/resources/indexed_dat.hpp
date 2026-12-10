#pragma once

#include <cstddef>
#include <cstdint>

namespace hills_and_rivers::resources {

struct ByteView {
    const std::uint8_t* data{nullptr};
    std::size_t size{0};

    [[nodiscard]] explicit operator bool() const noexcept {
        return data != nullptr;
    }
};

enum class IndexedDatError {
    none,
    null_data,
    header_too_small,
    unsupported_version,
    zero_sections,
    truncated_index,
    invalid_header_size,
    non_monotonic_offsets,
    empty_section,
    section_out_of_bounds,
    final_offset_mismatch
};

// Non-owning, bounds-checked view. The caller owns and retains the source bytes.
class IndexedDatView {
public:
    [[nodiscard]] static IndexedDatView parse(
        const std::uint8_t* bytes, std::size_t byteCount) noexcept
    {
        IndexedDatView out{};
        if (bytes == nullptr) {
            out.error_ = IndexedDatError::null_data;
            return out;
        }
        if (byteCount < kFixedHeaderSize) {
            out.error_ = IndexedDatError::header_too_small;
            return out;
        }

        const std::uint16_t version = readBe16(bytes);
        const std::uint16_t count = readBe16(bytes + 2);
        const std::size_t headerSize = readBe32(bytes + 4);
        if (version != kVersion) {
            out.error_ = IndexedDatError::unsupported_version;
            return out;
        }
        if (count == 0) {
            out.error_ = IndexedDatError::zero_sections;
            return out;
        }

        const std::size_t indexEnd =
            kFixedHeaderSize + static_cast<std::size_t>(count) * kOffsetSize;
        if (indexEnd > byteCount) {
            out.error_ = IndexedDatError::truncated_index;
            return out;
        }
        if (headerSize < indexEnd || headerSize > byteCount) {
            out.error_ = IndexedDatError::invalid_header_size;
            return out;
        }

        std::size_t start = headerSize;
        for (std::size_t i = 0; i < count; ++i) {
            const std::size_t end = readBe32(
                bytes + kFixedHeaderSize + i * kOffsetSize);
            if (end < start) {
                out.error_ = IndexedDatError::non_monotonic_offsets;
                return out;
            }
            if (end == start) {
                out.error_ = IndexedDatError::empty_section;
                return out;
            }
            if (end > byteCount) {
                out.error_ = IndexedDatError::section_out_of_bounds;
                return out;
            }
            start = end;
        }
        if (start != byteCount) {
            out.error_ = IndexedDatError::final_offset_mismatch;
            return out;
        }

        out.bytes_ = bytes;
        out.byteCount_ = byteCount;
        out.headerSize_ = headerSize;
        out.sectionCount_ = count;
        out.error_ = IndexedDatError::none;
        return out;
    }

    [[nodiscard]] bool valid() const noexcept {
        return error_ == IndexedDatError::none;
    }
    [[nodiscard]] IndexedDatError error() const noexcept { return error_; }
    [[nodiscard]] std::uint16_t version() const noexcept {
        return valid() ? kVersion : 0;
    }
    [[nodiscard]] std::size_t sectionCount() const noexcept {
        return valid() ? sectionCount_ : 0;
    }
    [[nodiscard]] std::size_t headerSize() const noexcept {
        return valid() ? headerSize_ : 0;
    }
    [[nodiscard]] std::size_t byteCount() const noexcept {
        return valid() ? byteCount_ : 0;
    }

    [[nodiscard]] ByteView section(std::size_t index) const noexcept {
        if (!valid() || index >= sectionCount_) {
            return {};
        }
        const std::size_t start = index == 0
            ? headerSize_
            : readBe32(bytes_ + kFixedHeaderSize + (index - 1) * kOffsetSize);
        const std::size_t end =
            readBe32(bytes_ + kFixedHeaderSize + index * kOffsetSize);
        return {bytes_ + start, end - start};
    }

private:
    static constexpr std::size_t kFixedHeaderSize = 8;
    static constexpr std::size_t kOffsetSize = 4;
    static constexpr std::uint16_t kVersion = 1;

    [[nodiscard]] static std::uint16_t readBe16(
        const std::uint8_t* p) noexcept
    {
        return static_cast<std::uint16_t>(
            (static_cast<std::uint16_t>(p[0]) << 8) | p[1]);
    }

    [[nodiscard]] static std::uint32_t readBe32(
        const std::uint8_t* p) noexcept
    {
        return (static_cast<std::uint32_t>(p[0]) << 24) |
            (static_cast<std::uint32_t>(p[1]) << 16) |
            (static_cast<std::uint32_t>(p[2]) << 8) |
            static_cast<std::uint32_t>(p[3]);
    }

    const std::uint8_t* bytes_{nullptr};
    std::size_t byteCount_{0};
    std::size_t headerSize_{0};
    std::size_t sectionCount_{0};
    IndexedDatError error_{IndexedDatError::null_data};
};

inline constexpr std::size_t kFreeMapSectionCount = 40;

// freemap.dat is indexed by actual map ID (0..39), not menu visual position.
[[nodiscard]] inline ByteView freeMapSectionForActualId(
    const IndexedDatView& freemap, std::size_t actualMapId) noexcept
{
    if (!freemap.valid() || freemap.sectionCount() != kFreeMapSectionCount ||
        actualMapId >= kFreeMapSectionCount) {
        return {};
    }
    return freemap.section(actualMapId);
}

} // namespace hills_and_rivers::resources
