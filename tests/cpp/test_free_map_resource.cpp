#include "../../core/resources/free_map_resource.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <utility>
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
    constexpr std::size_t offsetSize = 4;
    const std::size_t headerSize = prefix + sections.size() * offsetSize;
    std::size_t totalSize = headerSize;
    for (const auto& section : sections) totalSize += section.size();

    std::vector<std::uint8_t> bytes(totalSize, 0);
    be16(bytes, 0, 1);
    be16(bytes, 2, static_cast<std::uint16_t>(sections.size()));
    be32(bytes, 4, static_cast<std::uint32_t>(headerSize));

    std::size_t cursor = headerSize;
    for (std::size_t i = 0; i < sections.size(); ++i) {
        const std::size_t start = cursor;
        cursor += sections[i].size();
        be32(bytes, prefix + i * offsetSize, static_cast<std::uint32_t>(cursor));
        std::copy(sections[i].begin(), sections[i].end(),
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
            / ("hrm_free_map_resource_" + std::to_string(stamp) + ".dat");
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

std::vector<std::vector<std::uint8_t>> makeFreeMapSections() {
    std::vector<std::vector<std::uint8_t>> sections(40);
    for (std::size_t id = 0; id < sections.size(); ++id) {
        sections[id] = {
            static_cast<std::uint8_t>(id),
            static_cast<std::uint8_t>(id ^ 0xA5u),
            0x31
        };
    }
    return sections;
}

bool testLoadsOwnedFileAndResolvesActualIds() {
    TempFile file;
    const auto bytes = makeDat(makeFreeMapSections());
    if (!expect(writeFile(file.path, bytes), "fixture file must be written")) {
        return false;
    }

    FreeMapResource resource;
    const auto error = resource.loadFromFile(file.path);
    const auto section31 = resource.section(31);
    const auto section39 = resource.section(39);

    return expect(error == FreeMapResourceError::none,
                  "40-section Free Map resource must load")
        && expect(resource.loaded(), "resource must report loaded")
        && expect(resource.fileSize() == bytes.size(),
                  "resource must retain the complete source file")
        && expect(resource.sectionCount() == 40,
                  "resource must expose all 40 map sections")
        && expect(section31.size == 3 && section31.data[0] == 31
                      && section31.data[1] == static_cast<std::uint8_t>(31 ^ 0xA5u),
                  "actual map ID 31 must resolve section 31")
        && expect(section39.size == 3 && section39.data[0] == 39,
                  "actual map ID 39 must resolve the final section")
        && expect(!resource.section(40),
                  "out-of-range actual map IDs must return an empty view");
}

bool testMissingFileAndMalformedContainerAreRejected() {
    TempFile missing;
    FreeMapResource noFile;
    const auto missingError = noFile.loadFromFile(missing.path);

    TempFile malformed;
    const std::vector<std::uint8_t> shortBytes(7, 0xFF);
    const bool wrote = writeFile(malformed.path, shortBytes);
    FreeMapResource badFile;
    const auto badError = badFile.loadFromFile(malformed.path);

    return expect(missingError == FreeMapResourceError::open_failed,
                  "missing file must report open_failed")
        && expect(!noFile.loaded(), "missing file must leave resource unloaded")
        && expect(wrote, "malformed fixture must be written")
        && expect(badError == FreeMapResourceError::invalid_container,
                  "bad DAT header must report invalid_container")
        && expect(badFile.parserError() == IndexedDatError::header_too_small,
                  "loader must preserve the indexed parser's validation error")
        && expect(!badFile.loaded(), "malformed file must not become loaded");
}

bool testWrongSectionCountIsRejected() {
    TempFile file;
    const auto bytes = makeDat({{0x01}});
    if (!expect(writeFile(file.path, bytes), "wrong-count fixture must be written")) {
        return false;
    }

    FreeMapResource resource;
    const auto error = resource.loadFromFile(file.path);
    return expect(error == FreeMapResourceError::wrong_section_count,
                  "Free Map loader must require exactly 40 sections")
        && expect(!resource.loaded() && resource.sectionCount() == 0,
                  "wrong section count must leave resource unloaded");
}

bool testFailedReloadClearsPreviousResource() {
    TempFile file;
    const auto bytes = makeDat(makeFreeMapSections());
    if (!expect(writeFile(file.path, bytes), "valid fixture must be written")) {
        return false;
    }

    FreeMapResource resource;
    if (!expect(resource.loadFromFile(file.path) == FreeMapResourceError::none,
                "initial load must succeed")) {
        return false;
    }

    std::error_code ignored;
    std::filesystem::remove(file.path, ignored);
    const auto reloadError = resource.loadFromFile(file.path);

    return expect(reloadError == FreeMapResourceError::open_failed,
                  "failed reload must report its I/O error")
        && expect(!resource.loaded() && resource.fileSize() == 0,
                  "failed reload must not expose stale bytes")
        && expect(!resource.section(31),
                  "failed reload must not expose a stale map section");
}

bool testMoveConstructionAndAssignmentRebindViews() {
    TempFile file;
    const auto bytes = makeDat(makeFreeMapSections());
    if (!expect(writeFile(file.path, bytes), "move fixture must be written")) {
        return false;
    }

    FreeMapResource original;
    if (!expect(original.loadFromFile(file.path) == FreeMapResourceError::none,
                "resource must load before move")) {
        return false;
    }

    FreeMapResource moved(std::move(original));
    const auto movedSection = moved.section(31);
    if (!expect(moved.loaded() && movedSection.size == 3 &&
                    movedSection.data[0] == 31,
                "move construction must rebind the view to the owned buffer")
        || !expect(!original.loaded() && !original.section(31),
                   "moved-from resource must be unloaded")) {
        return false;
    }

    FreeMapResource assigned;
    assigned = std::move(moved);
    const auto assignedSection = assigned.section(39);
    return expect(assigned.loaded() && assignedSection.size == 3 &&
                      assignedSection.data[0] == 39,
                  "move assignment must rebind the view to the new owner")
        && expect(!moved.loaded() && !moved.section(39),
                  "move-assigned-from resource must be unloaded");
}

bool testCloseReleasesResource() {
    TempFile file;
    const auto bytes = makeDat(makeFreeMapSections());
    if (!expect(writeFile(file.path, bytes), "close fixture must be written")) {
        return false;
    }

    FreeMapResource resource;
    if (!expect(resource.loadFromFile(file.path) == FreeMapResourceError::none,
                "resource must load before close")) {
        return false;
    }
    resource.close();

    return expect(!resource.loaded(), "close must clear loaded state")
        && expect(resource.error() == FreeMapResourceError::not_loaded,
                  "close must report not_loaded")
        && expect(resource.fileSize() == 0 && resource.sectionCount() == 0,
                  "close must release bytes and section index")
        && expect(!resource.section(0), "close must invalidate section access");
}

} // namespace

int main() {
    const bool passed =
        testLoadsOwnedFileAndResolvesActualIds()
        && testMissingFileAndMalformedContainerAreRejected()
        && testWrongSectionCountIsRejected()
        && testFailedReloadClearsPreviousResource()
        && testMoveConstructionAndAssignmentRebindViews()
        && testCloseReleasesResource();

    if (!passed) return 1;
    std::cout << "[PASS] 6 FreeMapResource file-I/O tests\n";
    return 0;
}
