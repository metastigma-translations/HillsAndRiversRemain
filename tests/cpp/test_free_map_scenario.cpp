#include "../../core/resources/free_map_scenario.hpp"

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

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

void be16(std::vector<std::uint8_t>& bytes, std::size_t offset,
          std::uint16_t value) {
    bytes[offset] = static_cast<std::uint8_t>(value >> 8u);
    bytes[offset + 1] = static_cast<std::uint8_t>(value);
}

void be32(std::vector<std::uint8_t>& bytes, std::size_t offset,
          std::uint32_t value) {
    bytes[offset] = static_cast<std::uint8_t>(value >> 24u);
    bytes[offset + 1] = static_cast<std::uint8_t>(value >> 16u);
    bytes[offset + 2] = static_cast<std::uint8_t>(value >> 8u);
    bytes[offset + 3] = static_cast<std::uint8_t>(value);
}

std::vector<std::uint8_t> makeSection(std::size_t mapId) {
    constexpr std::uint8_t width = 1;
    constexpr std::uint8_t height = 1;
    constexpr std::size_t spanSize =
        static_cast<std::size_t>(width) * height * 2u;
    const std::size_t controlOffset =
        kFreeMapSkippedSpanStart + spanSize * 2u;
    std::vector<std::uint8_t> bytes(controlOffset + 2u, 0);

    for (std::size_t index = 0; index < kFreeMapBaseDataCount; ++index) {
        bytes[kFreeMapBaseDataOffset + index * kFreeMapBaseDataRecordSize] =
            0xFF;
    }

    bytes[0] = 0x31;
    const std::size_t base0 = kFreeMapBaseDataOffset;
    bytes[base0] = static_cast<std::uint8_t>(mapId % 8u);
    bytes[base0 + 1] = static_cast<std::uint8_t>(mapId % 4u);
    bytes[base0 + 2] = static_cast<std::uint8_t>(mapId + 1u);
    bytes[kFreeMapBaseDataEnd] = width;
    bytes[kFreeMapBaseDataEnd + 1] = height;
    bytes[controlOffset] = 0x2A;
    bytes[controlOffset + 1] = static_cast<std::uint8_t>(mapId);
    return bytes;
}

std::vector<std::uint8_t> makeDat(
    const std::vector<std::vector<std::uint8_t>>& sections) {
    constexpr std::size_t fixedHeaderSize = 8;
    constexpr std::size_t offsetSize = 4;
    const std::size_t headerSize =
        fixedHeaderSize + sections.size() * offsetSize;
    std::size_t totalSize = headerSize;
    for (const auto& section : sections) {
        totalSize += section.size();
    }

    std::vector<std::uint8_t> bytes(totalSize, 0);
    be16(bytes, 0, 1);
    be16(bytes, 2, static_cast<std::uint16_t>(sections.size()));
    be32(bytes, 4, static_cast<std::uint32_t>(headerSize));

    std::size_t cursor = headerSize;
    for (std::size_t index = 0; index < sections.size(); ++index) {
        cursor += sections[index].size();
        be32(bytes, fixedHeaderSize + index * offsetSize,
             static_cast<std::uint32_t>(cursor));
        const std::size_t start = cursor - sections[index].size();
        std::copy(sections[index].begin(), sections[index].end(),
                  bytes.begin() + static_cast<std::ptrdiff_t>(start));
    }
    return bytes;
}

std::vector<std::uint8_t> makeFreeMapDat(std::size_t badMarkerMapId = 40) {
    std::vector<std::vector<std::uint8_t>> sections;
    sections.reserve(kFreeMapSectionCount);
    for (std::size_t mapId = 0; mapId < kFreeMapSectionCount; ++mapId) {
        sections.push_back(makeSection(mapId));
    }
    if (badMarkerMapId < sections.size()) {
        sections[badMarkerMapId][0] = 0x32;
    }
    return makeDat(sections);
}

struct TempFile {
    std::filesystem::path path;

    TempFile() {
        const auto stamp = std::chrono::steady_clock::now()
            .time_since_epoch().count();
        path = std::filesystem::temp_directory_path()
            / ("hrm_free_map_scenario_" + std::to_string(stamp) + ".dat");
    }

    ~TempFile() {
        std::error_code ignored;
        std::filesystem::remove(path, ignored);
    }
};

bool writeFile(const std::filesystem::path& path,
               const std::vector<std::uint8_t>& bytes) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) return false;
    output.write(reinterpret_cast<const char*>(bytes.data()),
                 static_cast<std::streamsize>(bytes.size()));
    output.flush();
    return static_cast<bool>(output);
}

bool testLoadsAndOwnsSelectedActualMapSection() {
    TempFile file;
    if (!expect(writeFile(file.path, makeFreeMapDat()),
                "valid freemap.dat fixture must be written")) {
        return false;
    }

    FreeMapScenario scenario;
    const auto error = scenario.loadFromFile(file.path, 23);
    std::error_code ignored;
    std::filesystem::remove(file.path, ignored);

    const FreeMapSectionData* section = scenario.section();
    return expect(error == FreeMapScenarioError::none,
                  "selected actual map section must load")
        && expect(scenario.loaded() && scenario.mapId() == 23,
                  "scenario must retain the selected actual map ID")
        && expect(section != nullptr, "decoded section must remain accessible")
        && expect(section->bases[0].baseTypeIndex == 7
                      && section->bases[0].ownerStateIndex == 3
                      && section->bases[0].neutralSoldierCount == 24,
                  "section parser must decode the selected map's BASE_DATA seed")
        && expect(section->rawControlByte == 0x2A,
                  "section control byte must be available")
        && expect(section->bytesAfterControl.size == 1
                      && section->bytesAfterControl.data[0] == 23,
                  "opaque tail view must remain valid while the wrapper owns the file bytes");
}

bool testRejectsOutOfRangeActualMapId() {
    TempFile file;
    if (!expect(writeFile(file.path, makeFreeMapDat()),
                "valid freemap.dat fixture must be written")) {
        return false;
    }

    FreeMapScenario scenario;
    const auto error = scenario.loadFromFile(file.path, kFreeMapSectionCount);
    return expect(error == FreeMapScenarioError::invalid_map_id,
                  "actual map ID 40 must be rejected")
        && expect(!scenario.loaded() && scenario.section() == nullptr,
                  "invalid map ID must not leave a selected section exposed");
}

bool testPreservesSectionParserFailure() {
    TempFile file;
    if (!expect(writeFile(file.path, makeFreeMapDat(9)),
                "malformed selected-section fixture must be written")) {
        return false;
    }

    FreeMapScenario scenario;
    const auto error = scenario.loadFromFile(file.path, 9);
    return expect(error == FreeMapScenarioError::section_parse_failed,
                  "invalid selected section must report section_parse_failed")
        && expect(scenario.sectionError() == FreeMapSectionError::wrong_format_marker,
                  "wrapper must preserve the section parser's error")
        && expect(!scenario.loaded() && scenario.section() == nullptr,
                  "failed section parse must not expose stale decoded views");
}

bool testFailedReloadClearsPreviousScenario() {
    TempFile validFile;
    TempFile missingFile;
    if (!expect(writeFile(validFile.path, makeFreeMapDat()),
                "valid freemap.dat fixture must be written")) {
        return false;
    }

    FreeMapScenario scenario;
    if (!expect(scenario.loadFromFile(validFile.path, 5) ==
                    FreeMapScenarioError::none,
                "initial scenario load must succeed")) {
        return false;
    }

    const auto reloadError = scenario.loadFromFile(missingFile.path, 5);
    return expect(reloadError == FreeMapScenarioError::resource_load_failed,
                  "missing replacement file must report resource_load_failed")
        && expect(scenario.resourceError() == FreeMapResourceError::open_failed,
                  "underlying file-open error must remain visible")
        && expect(!scenario.loaded() && scenario.section() == nullptr,
                  "failed reload must not retain the previous section or byte views");
}

bool testCloseInvalidatesBorrowedViews() {
    TempFile file;
    if (!expect(writeFile(file.path, makeFreeMapDat()),
                "valid freemap.dat fixture must be written")) {
        return false;
    }

    FreeMapScenario scenario;
    if (!expect(scenario.loadFromFile(file.path, 4) ==
                    FreeMapScenarioError::none,
                "scenario must load before close")) {
        return false;
    }

    scenario.close();
    return expect(!scenario.loaded() && scenario.section() == nullptr,
                  "close must hide the decoded section before releasing its owner")
        && expect(scenario.error() == FreeMapScenarioError::not_loaded,
                  "closed scenario must report not_loaded");
}

} // namespace

int main() {
    const bool passed =
        testLoadsAndOwnsSelectedActualMapSection()
        && testRejectsOutOfRangeActualMapId()
        && testPreservesSectionParserFailure()
        && testFailedReloadClearsPreviousScenario()
        && testCloseInvalidatesBorrowedViews();

    if (!passed) return 1;
    std::cout << "[PASS] 5 FreeMapScenario integration test groups\n";
    return 0;
}
