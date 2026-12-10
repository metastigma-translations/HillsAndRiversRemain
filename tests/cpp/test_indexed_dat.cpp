#include "../../core/resources/indexed_dat.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

using namespace hills_and_rivers::resources;

namespace {

bool expect(bool ok, const std::string& message) {
    if (!ok) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

void be16(std::vector<std::uint8_t>& b, std::size_t p, std::uint16_t v) {
    b[p] = static_cast<std::uint8_t>(v >> 8);
    b[p + 1] = static_cast<std::uint8_t>(v);
}

void be32(std::vector<std::uint8_t>& b, std::size_t p, std::uint32_t v) {
    b[p] = static_cast<std::uint8_t>(v >> 24);
    b[p + 1] = static_cast<std::uint8_t>(v >> 16);
    b[p + 2] = static_cast<std::uint8_t>(v >> 8);
    b[p + 3] = static_cast<std::uint8_t>(v);
}

std::vector<std::uint8_t> makeDat(
    const std::vector<std::vector<std::uint8_t>>& sections) {
    constexpr std::size_t prefix = 8;
    constexpr std::size_t entrySize = 4;
    const std::size_t header = prefix + sections.size() * entrySize;
    std::size_t size = header;
    for (const auto& section : sections) size += section.size();

    std::vector<std::uint8_t> bytes(size, 0);
    be16(bytes, 0, 1);
    be16(bytes, 2, static_cast<std::uint16_t>(sections.size()));
    be32(bytes, 4, static_cast<std::uint32_t>(header));

    std::size_t cursor = header;
    for (std::size_t i = 0; i < sections.size(); ++i) {
        const auto& section = sections[i];
        const std::size_t start = cursor;
        cursor += section.size();
        be32(bytes, prefix + i * entrySize, static_cast<std::uint32_t>(cursor));
        std::copy(section.begin(), section.end(),
                  bytes.begin() + static_cast<std::ptrdiff_t>(start));
    }
    return bytes;
}

bool testVariableLengthSections() {
    const auto bytes = makeDat({{0x10}, {0x20, 0x21, 0x22}, {0x30, 0x31}});
    const auto dat = IndexedDatView::parse(bytes.data(), bytes.size());
    const auto a = dat.section(0);
    const auto b = dat.section(1);
    const auto c = dat.section(2);

    return expect(dat.valid(), "valid indexed DAT parses")
        && expect(dat.version() == 1 && dat.sectionCount() == 3,
                  "version and section count are exposed")
        && expect(dat.headerSize() == 20, "header size includes the complete index")
        && expect(a.size == 1 && a.data[0] == 0x10,
                  "section zero starts at headerSize")
        && expect(b.size == 3 && b.data[0] == 0x20 && b.data[2] == 0x22,
                  "following section starts at previous exclusive end")
        && expect(c.size == 2 && c.data[0] == 0x30 && c.data[1] == 0x31,
                  "last section ends at file size");
}

bool testFreeMapUsesActualMapId() {
    std::vector<std::vector<std::uint8_t>> sections(40);
    for (std::size_t id = 0; id < sections.size(); ++id) {
        sections[id] = {static_cast<std::uint8_t>(id), 0xA5};
    }
    const auto bytes = makeDat(sections);
    const auto dat = IndexedDatView::parse(bytes.data(), bytes.size());
    const auto map31 = freeMapSectionForActualId(dat, 31);
    const auto map39 = freeMapSectionForActualId(dat, 39);

    const auto oneSectionBytes = makeDat({{0x01}});
    const auto oneSection = IndexedDatView::parse(
        oneSectionBytes.data(), oneSectionBytes.size());

    return expect(dat.valid() && dat.sectionCount() == 40,
                  "freemap fixture has 40 sections")
        && expect(map31.size == 2 && map31.data[0] == 31 && map31.data[1] == 0xA5,
                  "actual map ID 31 resolves section 31 directly")
        && expect(map39.size == 2 && map39.data[0] == 39,
                  "actual map ID 39 resolves the last section")
        && expect(!freeMapSectionForActualId(dat, 40),
                  "out-of-range actual map IDs are rejected")
        && expect(!freeMapSectionForActualId(oneSection, 0),
                  "Free Map lookup rejects a non-40-section DAT");
}

bool testRejectsNullShortAndUnsupportedHeader() {
    const auto nullView = IndexedDatView::parse(nullptr, 8);
    const std::vector<std::uint8_t> shortBytes(7, 0);
    const auto shortView = IndexedDatView::parse(shortBytes.data(), shortBytes.size());

    auto wrongVersion = makeDat({{0x01}});
    be16(wrongVersion, 0, 2);
    auto zeroCount = makeDat({{0x01}});
    be16(zeroCount, 2, 0);

    return expect(nullView.error() == IndexedDatError::null_data,
                  "null input is rejected")
        && expect(shortView.error() == IndexedDatError::header_too_small,
                  "header shorter than eight bytes is rejected")
        && expect(IndexedDatView::parse(wrongVersion.data(), wrongVersion.size()).error()
                      == IndexedDatError::unsupported_version,
                  "unsupported version is rejected")
        && expect(IndexedDatView::parse(zeroCount.data(), zeroCount.size()).error()
                      == IndexedDatError::zero_sections,
                  "zero section count is rejected");
}

bool testRejectsIndexAndHeaderBounds() {
    auto truncated = makeDat({{0x01}, {0x02}});
    truncated.resize(15);
    auto tooSmall = makeDat({{0x01}});
    be32(tooSmall, 4, 11);
    auto tooLarge = makeDat({{0x01}});
    be32(tooLarge, 4, 0x1000);

    return expect(IndexedDatView::parse(truncated.data(), truncated.size()).error()
                      == IndexedDatError::truncated_index,
                  "truncated end-offset table is rejected")
        && expect(IndexedDatView::parse(tooSmall.data(), tooSmall.size()).error()
                      == IndexedDatError::invalid_header_size,
                  "header smaller than the index is rejected")
        && expect(IndexedDatView::parse(tooLarge.data(), tooLarge.size()).error()
                      == IndexedDatError::invalid_header_size,
                  "header extending beyond the file is rejected");
}

bool testRejectsInvalidSectionOffsets() {
    auto empty = makeDat({{0x01}, {0x02}});
    be32(empty, 8, 16); // Header size is 16: first section becomes empty.
    auto decreasing = makeDat({{0x01}, {0x02}, {0x03}});
    be32(decreasing, 12, 20);
    auto outOfBounds = makeDat({{0x01}, {0x02}});
    be32(outOfBounds, 8, 0x1000);
    auto finalMismatch = makeDat({{0x01}, {0x02}});
    finalMismatch.push_back(0xEE);

    return expect(IndexedDatView::parse(empty.data(), empty.size()).error()
                      == IndexedDatError::empty_section,
                  "empty section is rejected")
        && expect(IndexedDatView::parse(decreasing.data(), decreasing.size()).error()
                      == IndexedDatError::non_monotonic_offsets,
                  "decreasing offsets are rejected")
        && expect(IndexedDatView::parse(outOfBounds.data(), outOfBounds.size()).error()
                      == IndexedDatError::section_out_of_bounds,
                  "section end beyond file size is rejected")
        && expect(IndexedDatView::parse(finalMismatch.data(), finalMismatch.size()).error()
                      == IndexedDatError::final_offset_mismatch,
                  "last exclusive end must match total file size");
}

bool testRejectsInvalidSectionIndex() {
    const auto bytes = makeDat({{0x01}});
    const auto dat = IndexedDatView::parse(bytes.data(), bytes.size());
    const auto missing = dat.section(1);
    return expect(!missing && missing.size == 0,
                  "invalid section index returns an empty view");
}

} // namespace

int main() {
    const bool passed =
        testVariableLengthSections()
        && testFreeMapUsesActualMapId()
        && testRejectsNullShortAndUnsupportedHeader()
        && testRejectsIndexAndHeaderBounds()
        && testRejectsInvalidSectionOffsets()
        && testRejectsInvalidSectionIndex();

    if (!passed) return 1;
    std::cout << "[PASS] 6 indexed DAT tests\n";
    return 0;
}
