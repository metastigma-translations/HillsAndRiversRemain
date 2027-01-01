#include "../../core/resources/story_resource.hpp"
#include "../../core/resources/free_map_resource.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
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

void be16(std::vector<std::uint8_t>& bytes, std::size_t offset,
          std::uint16_t value) {
    bytes[offset] = static_cast<std::uint8_t>(value >> 8u);
    bytes[offset + 1u] = static_cast<std::uint8_t>(value);
}

void be32(std::vector<std::uint8_t>& bytes, std::size_t offset,
          std::uint32_t value) {
    bytes[offset] = static_cast<std::uint8_t>(value >> 24u);
    bytes[offset + 1u] = static_cast<std::uint8_t>(value >> 16u);
    bytes[offset + 2u] = static_cast<std::uint8_t>(value >> 8u);
    bytes[offset + 3u] = static_cast<std::uint8_t>(value);
}

std::vector<std::uint8_t> makeIndexedDat(
    const std::vector<std::vector<std::uint8_t>>& sections) {
    constexpr std::size_t fixedHeader = 8u;
    constexpr std::size_t offsetSize = 4u;
    const std::size_t headerSize =
        fixedHeader + sections.size() * offsetSize;
    std::size_t totalSize = headerSize;
    for (const auto& section : sections) totalSize += section.size();

    std::vector<std::uint8_t> bytes(totalSize, 0u);
    be16(bytes, 0u, 1u);
    be16(bytes, 2u, static_cast<std::uint16_t>(sections.size()));
    be32(bytes, 4u, static_cast<std::uint32_t>(headerSize));

    std::size_t cursor = headerSize;
    for (std::size_t index = 0; index < sections.size(); ++index) {
        const std::size_t start = cursor;
        cursor += sections[index].size();
        be32(bytes, fixedHeader + index * offsetSize,
             static_cast<std::uint32_t>(cursor));
        std::copy(
            sections[index].begin(), sections[index].end(),
            bytes.begin() + static_cast<std::ptrdiff_t>(start));
    }
    return bytes;
}

struct TempFile {
    std::filesystem::path path;

    TempFile() {
        const auto stamp = std::chrono::steady_clock::now()
            .time_since_epoch().count();
        path = std::filesystem::temp_directory_path()
            / ("hrm_story_resource_" + std::to_string(stamp) + ".dat");
    }

    ~TempFile() {
        std::error_code ignored;
        std::filesystem::remove(path, ignored);
    }
};

bool writeFile(
    const std::filesystem::path& path,
    const std::vector<std::uint8_t>& bytes) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) return false;
    if (!bytes.empty()) {
        output.write(
            reinterpret_cast<const char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
    }
    output.flush();
    return static_cast<bool>(output);
}

bool testStoryStageDataNativeRecordLayoutAndOpaqueTail() {
    std::vector<std::uint8_t> bytes(kStoryStagePrefixSize + 7u, 0xEEu);
    const std::size_t first = 0u;
    // General selector values: -1, 9, -128.
    bytes[first + 0u] = 0xFFu;
    bytes[first + 1u] = 0x09u;
    bytes[first + 2u] = 0x80u;
    // Selector 1 items: -1, 2, 3, 4, 5.
    bytes[first + 3u] = 0xFFu;
    bytes[first + 4u] = 0x02u;
    bytes[first + 5u] = 0x03u;
    bytes[first + 6u] = 0x04u;
    bytes[first + 7u] = 0x05u;
    // Selector 2 items: 6, 7, 8, 9, 10.
    for (std::size_t index = 0; index < 5u; ++index) {
        bytes[first + 8u + index] =
            static_cast<std::uint8_t>(6u + index);
    }
    // Selector 3 items: 11, 12, 13, 14, 15.
    for (std::size_t index = 0; index < 5u; ++index) {
        bytes[first + 13u + index] =
            static_cast<std::uint8_t>(11u + index);
    }

    StoryStageDataError error{};
    const StoryStageData parsed =
        StoryStageData::parse(bytes.data(), bytes.size(), error);
    const StoryStageRecord* stage = parsed.stage(0u);
    if (!expect(error == StoryStageDataError::none,
                "complete stage.dat native prefix must parse")
        || !expect(parsed.stageCount() == 10u,
                   "StoryStageData must expose ten records")
        || !expect(stage != nullptr, "first stage record must exist")) {
        return false;
    }

    return expect(stage->selectors[0].generalIndex == -1,
                  "selector 1 General keeps signed -1")
        && expect(stage->selectors[1].generalIndex == 9,
                  "selector 2 General uses byte offset 1")
        && expect(stage->selectors[2].generalIndex == -128,
                  "selector 3 General keeps signed -128")
        && expect(stage->selectors[0].itemValues ==
                      std::array<std::int32_t, 5>{{-1, 2, 3, 4, 5}},
                  "selector 1 reads item bytes at offsets 3..7")
        && expect(stage->selectors[1].itemValues ==
                      std::array<std::int32_t, 5>{{6, 7, 8, 9, 10}},
                  "selector 2 reads item bytes at offsets 8..12")
        && expect(stage->selectors[2].itemValues ==
                      std::array<std::int32_t, 5>{{11, 12, 13, 14, 15}},
                  "selector 3 reads item bytes at offsets 13..17")
        && expect(parsed.trailingData().size() == 7u,
                  "bytes after ten native rows remain preserved")
        && expect(parsed.trailingData().front() == 0xEEu,
                  "opaque stage.dat tail is not discarded");
}

bool testStoryStageDataRejectsTruncatedPrefix() {
    std::vector<std::uint8_t> bytes(kStoryStagePrefixSize - 1u, 0u);
    StoryStageDataError error{};
    const StoryStageData parsed =
        StoryStageData::parse(bytes.data(), bytes.size(), error);
    return expect(error == StoryStageDataError::truncated_native_prefix,
                  "stage.dat shorter than 180 bytes must fail closed")
        && expect(parsed.stageCount() == 0u,
                  "truncated stage data must not expose partial rows");
}

bool testStoryMapResourceLoadsThirteenSectionsAndParsesSectionZero() {
    std::vector<std::uint8_t> firstStorySection(
        kFreeMapSkippedSpanStart + 1u, 0u);
    firstStorySection[0] = 0x31u; // Native map section format marker.
    firstStorySection[kFreeMapBaseDataEnd] = 0u; // Extent X.
    firstStorySection[kFreeMapBaseDataEnd + 1u] = 0u; // Extent Y.
    firstStorySection[kFreeMapSkippedSpanStart] = 0x05u; // Event control.
    for (std::size_t base = 0; base < kFreeMapBaseDataCount; ++base) {
        const std::size_t offset =
            kFreeMapBaseDataOffset + base * kFreeMapBaseDataRecordSize;
        firstStorySection[offset] = 0xFFu; // Empty base type.
        firstStorySection[offset + 1u] = 0xFFu; // No owner.
    }

    std::vector<std::vector<std::uint8_t>> sections(
        kStoryMapSectionCount, std::vector<std::uint8_t>{0x7Fu});
    sections[0] = firstStorySection;
    const auto bytes = makeIndexedDat(sections);
    TempFile file;
    if (!expect(writeFile(file.path, bytes),
                "13-section Story map.dat fixture must be written")) {
        return false;
    }

    StoryMapResource resource;
    const auto error = resource.loadFromFile(file.path);
    const auto parsed = resource.parseSection(0u);
    const auto laterSection = resource.section(12u);
    return expect(error == StoryMapResourceError::none,
                  "13-section Story map.dat must load")
        && expect(resource.loaded() && resource.sectionCount() == 13u,
                  "Story map resource must retain its actual section count")
        && expect(parsed.error == FreeMapSectionError::none,
                  "first Story section must use the native map section parser")
        && expect(parsed.section.rawControlByte == 0x05u,
                  "section zero control byte must be retained")
        && expect(parsed.section.bases[0].baseTypeIndex == -1,
                  "BASE_DATA signed empty-base sentinel must be decoded")
        && expect(laterSection.size == 1u && laterSection.data[0] == 0x7Fu,
                  "last Story section must remain addressable");
}

bool testStoryMapResourceRequiresThirteenSectionsAndRejectsFreeMapOnlyShape() {
    const auto storyBytes = makeIndexedDat(
        std::vector<std::vector<std::uint8_t>>(
            kStoryMapSectionCount, std::vector<std::uint8_t>{0x11u}));
    TempFile storyFile;
    if (!expect(writeFile(storyFile.path, storyBytes),
                "thirteen-section Story fixture must be written")) {
        return false;
    }

    StoryMapResource story;
    const auto storyError = story.loadFromFile(storyFile.path);
    FreeMapResource freeMap;
    const auto freeMapError = freeMap.loadFromFile(storyFile.path);
    if (!expect(storyError == StoryMapResourceError::none,
                "StoryMapResource must accept the thirteen-section Story map.dat")
        || !expect(story.sectionCount() == kStoryMapSectionCount,
                   "Story map loader must retain all thirteen sections")
        || !expect(freeMapError == FreeMapResourceError::wrong_section_count,
                   "FreeMapResource must continue to reject the Story map.dat")) {
        return false;
    }

    const auto freeMapBytes = makeIndexedDat(
        std::vector<std::vector<std::uint8_t>>(40u, std::vector<std::uint8_t>{0x22u}));
    TempFile freeMapFile;
    if (!expect(writeFile(freeMapFile.path, freeMapBytes),
                "forty-section Free Map fixture must be written")) {
        return false;
    }
    const auto wrongStoryError = story.loadFromFile(freeMapFile.path);
    return expect(
        wrongStoryError == StoryMapResourceError::wrong_story_section_count,
        "StoryMapResource must reject the forty-section Free Map container");
}

} // namespace

int main() {
    const bool passed =
        testStoryStageDataNativeRecordLayoutAndOpaqueTail()
        && testStoryStageDataRejectsTruncatedPrefix()
        && testStoryMapResourceLoadsThirteenSectionsAndParsesSectionZero()
        && testStoryMapResourceRequiresThirteenSectionsAndRejectsFreeMapOnlyShape();
    if (!passed) return 1;
    std::cout << "[PASS] 4 Story map/stage resource tests\n";
    return 0;
}
