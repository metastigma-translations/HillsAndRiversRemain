#include "../../core/game/map_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string>

using namespace hills_and_rivers;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

bool testCopiesKnownFieldsAndOpaqueBytes() {
    resources::FreeMapSectionData input{};
    input.rawPrefix[7] = 0xA7;
    input.rawHeaderByte1 = -2;
    input.rawControlFlagsByte11 = 0x16;
    input.rawStateDataBytes25To28 = {{-1, 2, 3, 0}};
    input.stateDataSeeds[1].initialHeadBaseIndex = 2;
    input.extentByte0 = 2;
    input.extentByte1 = 3;
    input.skippedSpanSize = 12;
    input.rawControlByte = 0x0C;
    input.controlByteOffset = 1459;

    input.bases[0].baseTypeIndex = 2;
    input.bases[0].ownerStateIndex = 0;
    input.bases[0].rawBytes[0] = 2;
    input.bases[1].baseTypeIndex = 3;
    input.bases[1].ownerStateIndex = 1;
    input.bases[2].baseTypeIndex = 4;
    input.bases[2].ownerStateIndex = -1;
    input.bases[3].baseTypeIndex = 5;
    input.bases[3].ownerStateIndex = 7; // Preserved; not normalized.
    input.bases[4].baseTypeIndex = -1;

    const std::array<std::uint8_t, 3> span0{{0x10, 0x11, 0x12}};
    const std::array<std::uint8_t, 2> span1{{0x20, 0x21}};
    const std::array<std::uint8_t, 2> tail{{0xAA, 0xBB}};
    input.skippedSpan0 = {span0.data(), span0.size()};
    input.skippedSpan1 = {span1.data(), span1.size()};
    input.bytesAfterControl = {tail.data(), tail.size()};

    const auto copied = game::copyMapState(17, input);
    if (!expect(static_cast<bool>(copied), "valid decoded section must copy")) {
        return false;
    }

    const auto& state = copied.state;
    return expect(state.actualMapId == 17, "actual map ID must be retained")
        && expect(state.rawPrefix[7] == 0xA7 && state.rawHeaderByte1 == -2
                      && state.rawControlFlagsByte11 == 0x16,
                  "raw header projections must be copied")
        && expect(state.stateDataSeeds[1].initialHeadBaseIndex == 2,
                  "state seed values must be copied")
        && expect(state.bases[0].rawBytes[0] == 2
                      && state.bases[3].ownerStateIndex == 7,
                  "raw BASE_DATA bytes and unnormalized owner values must be retained")
        && expect(state.skippedSpan0 == std::vector<std::uint8_t>({0x10, 0x11, 0x12})
                      && state.skippedSpan1 == std::vector<std::uint8_t>({0x20, 0x21})
                      && state.bytesAfterControl == std::vector<std::uint8_t>({0xAA, 0xBB}),
                  "opaque source spans must be copied into owned vectors");
}

bool testNativeBaseCountProjections() {
    resources::FreeMapSectionData input{};
    input.bases[0].baseTypeIndex = 0;
    input.bases[0].ownerStateIndex = 0;
    input.bases[1].baseTypeIndex = 1;
    input.bases[1].ownerStateIndex = 0;
    input.bases[2].baseTypeIndex = 2;
    input.bases[2].ownerStateIndex = 2;
    input.bases[3].baseTypeIndex = 3;
    input.bases[3].ownerStateIndex = -1;
    input.bases[4].baseTypeIndex = 4;
    input.bases[4].ownerStateIndex = 9;
    input.bases[5].baseTypeIndex = -1;

    const auto copied = game::copyMapState(4, input);
    if (!expect(static_cast<bool>(copied), "count fixture must copy")) {
        return false;
    }

    const auto& state = copied.state;
    return expect(state.occupiedBaseCount() == 5,
                  "occupied count must ignore only the -1 base-type sentinel")
        && expect(state.baseCountForOwner(0) == std::optional<std::size_t>{2}
                      && state.baseCountForOwner(1) == std::optional<std::size_t>{0}
                      && state.baseCountForOwner(2) == std::optional<std::size_t>{1}
                      && !state.baseCountForOwner(4).has_value(),
                  "owned counts must filter occupied entries and reject invalid state IDs")
        && expect(state.neutralBaseCount() == 2,
                  "native neutral-count arithmetic subtracts only states 0..3 from occupied total");
}

bool testRejectsInvalidMapIdAndBrokenOpaqueView() {
    resources::FreeMapSectionData input{};
    const auto badId = game::copyMapState(resources::kFreeMapSectionCount, input);
    input.skippedSpan0 = {nullptr, 1};
    const auto badView = game::copyMapState(0, input);

    return expect(badId.error == game::MapStateCopyError::invalid_map_id,
                  "out-of-range actual map IDs must be rejected")
        && expect(badView.error == game::MapStateCopyError::invalid_opaque_view,
                  "non-empty null opaque views must be rejected");
}

bool testAcceptsEmptyOpaqueViews() {
    resources::FreeMapSectionData input{};
    const auto copied = game::copyMapState(0, input);
    return expect(static_cast<bool>(copied),
                  "empty opaque views are valid for zero-length sections")
        && expect(copied.state.skippedSpan0.empty()
                      && copied.state.skippedSpan1.empty()
                      && copied.state.bytesAfterControl.empty(),
                  "zero-length opaque data must copy as empty owned vectors");
}

} // namespace

int main() {
    const bool passed =
        testCopiesKnownFieldsAndOpaqueBytes()
        && testNativeBaseCountProjections()
        && testRejectsInvalidMapIdAndBrokenOpaqueView()
        && testAcceptsEmptyOpaqueViews();

    if (!passed) return 1;
    std::cout << "[PASS] 4 MapState projection test groups\n";
    return 0;
}
