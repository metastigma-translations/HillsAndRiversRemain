#include "../../core/resources/free_map_section.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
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

std::vector<std::uint8_t> makeSection(std::uint8_t width, std::uint8_t height) {
    const std::size_t spanSize =
        static_cast<std::size_t>(width) * height * 2;
    const std::size_t modeOffset = kFreeMapSkippedSpanStart + spanSize * 2 + 1;
    std::vector<std::uint8_t> bytes(modeOffset + 4, 0);
    for (std::size_t i = 0; i < kFreeMapBaseDataCount; ++i) {
        bytes[kFreeMapBaseDataOffset + i * kFreeMapBaseDataRecordSize] = 0xFF;
    }
    bytes[0] = 0x31;
    bytes[1] = 0xFF;
    bytes[2] = 0xFE;
    bytes[11] = 0x16;
    bytes[15] = 0x01;
    bytes[25] = 0xFF;
    bytes[26] = 0x02;
    bytes[27] = 0x03;
    bytes[28] = 0x00;
    bytes[29] = 0x05;
    bytes[30] = 0x06;
    bytes[kFreeMapBaseDataEnd] = width;
    bytes[kFreeMapBaseDataEnd + 1] = height;
    bytes[kFreeMapBaseDataEnd + 2] = 0xFC;
    bytes[kFreeMapBaseDataEnd + 3] = 0x01;
    bytes[modeOffset - 1] = 0x0C;
    bytes[modeOffset] = 0;
    bytes[modeOffset + 1] = 0xAA;
    bytes[modeOffset + 2] = 0xBB;
    bytes[modeOffset + 3] = 0xCC;
    return bytes;
}

void putRecord(std::vector<std::uint8_t>& bytes, std::size_t index,
               const std::array<std::uint8_t, 14>& raw) {
    const std::size_t offset = kFreeMapBaseDataOffset +
        index * kFreeMapBaseDataRecordSize;
    std::copy(raw.begin(), raw.end(), bytes.begin() +
              static_cast<std::ptrdiff_t>(offset));
}

bool testDecodesNativeBaseDataInputRecord() {
    auto bytes = makeSection(3, 2);
    const std::array<std::uint8_t, 14> raw{{
        0x06, 0xFF, 0x0B, 0xFF, 0x15, 0x16, 0x63,
        0x6C, 0xF4, 0xFA, 0x07, 0x1E, 0x80, 0x00
    }};
    putRecord(bytes, 37, raw);

    const auto parsed = parseFreeMapSection({bytes.data(), bytes.size()});
    if (!expect(static_cast<bool>(parsed), "valid Free Map section parses")) {
        return false;
    }
    const auto& base = parsed.section.bases[37];
    return expect(base.occupied(), "base type other than -1 denotes an occupied slot")
        && expect(base.baseTypeIndex == 6, "base type index is signed byte 0")
        && expect(base.ownerStateIndex == -1, "owner index is signed byte 1")
        && expect(base.neutralSoldierCount == 11, "neutral soldier count is byte 2")
        && expect(base.neighborBaseIndices == std::array<std::int8_t, 4>{{-1, 21, 22, 99}},
                  "four neighbor references preserve their signed values")
        && expect(base.passabilityRules == std::array<std::uint8_t, 4>{{1, 2, 3, 0}},
                  "four two-bit passability rules are unpacked MS pair first")
        && expect(base.itemDrops[0].rewardCode == -12 && base.itemDrops[0].threshold == 250,
                  "item-drop option zero is signed-code plus unsigned threshold")
        && expect(base.itemDrops[1].rewardCode == 7 && base.itemDrops[1].threshold == 30,
                  "item-drop option one is decoded")
        && expect(base.itemDrops[2].rewardCode == -128 && base.itemDrops[2].threshold == 0,
                  "item-drop option two retains the signed minimum code")
        && expect(base.rawBytes == raw, "complete raw 14-byte record is preserved")
        && expect(!parsed.section.bases[0].occupied(), "empty base sentinel is preserved");
}

bool testRetainsHeaderAndOpaqueSpanBytes() {
    auto bytes = makeSection(3, 2);
    const std::size_t spanSize = 3u * 2u * 2u;
    for (std::size_t i = 0; i < spanSize; ++i) {
        bytes[kFreeMapSkippedSpanStart + i] = static_cast<std::uint8_t>(i);
        bytes[kFreeMapSkippedSpanStart + spanSize + i] =
            static_cast<std::uint8_t>(0x80u + i);
    }

    const auto parsed = parseFreeMapSection({bytes.data(), bytes.size()});
    if (!expect(static_cast<bool>(parsed), "section with opaque spans parses")) {
        return false;
    }
    const auto& section = parsed.section;
    return expect(section.rawPrefix[11] == 0x16 && section.rawControlFlagsByte11 == 0x16,
                  "native control byte is exposed and raw prefix retained")
        && expect(section.rawPrefix[12] == 0 && section.rawPrefix[14] == 0,
                  "uninterpreted prefix bytes remain available")
        && expect(section.rawHeaderByte1 == -1 && section.rawHeaderByte2 == -2,
                  "signed raw header bytes retain their signed interpretation")
        && expect(section.rawMapDataByte15 == 1,
                  "section byte 15 is preserved separately")
        && expect(section.rawStateDataBytes25To28 == std::array<std::int8_t, 4>{{-1, 2, 3, 0}},
                  "section bytes 25..28 are preserved as signed state-data inputs")
        && expect(section.stateDataSeeds[0].initialItemCursorBaseIndex == -1
                      && !section.stateDataSeeds[0].hasInitialItemCursorBase(),
                  "state zero preserves the native unset cursor-base sentinel")
        && expect(section.stateDataSeeds[1].initialItemCursorBaseIndex == 2
                      && section.stateDataSeeds[1].hasInitialItemCursorBase()
                      && section.stateDataSeeds[2].initialItemCursorBaseIndex == 3
                      && section.stateDataSeeds[2].hasInitialItemCursorBase()
                      && section.stateDataSeeds[3].initialItemCursorBaseIndex == 0
                      && section.stateDataSeeds[3].hasInitialItemCursorBase(),
                  "state seed values expose in-range initial cursor BASE_DATA indices")
        && expect(section.rawMapDataByte29 == 5 && section.rawMapDataByte30 == 6,
                  "section bytes 29 and 30 are retained")
        && expect(section.extentByte0 == 3 && section.extentByte1 == 2,
                  "raw trailing extents are exposed")
        && expect(section.rawTrailingByte599 == -4 && section.rawTrailingByte59A == 1,
                  "raw post-BASE_DATA header values are retained")
        && expect(section.skippedSpanSize == spanSize,
                  "each native skipped span has 2 * extent0 * extent1 bytes")
        && expect(section.skippedSpan0.data[5] == 5 && section.skippedSpan1.data[0] == 0x80,
                  "both skipped spans are exposed without interpretation")
        && expect(section.rawGapByte == 0x0C && section.rawModeByte == 0,
                  "gap byte and mode byte remain raw")
        && expect(section.modeByteOffset == kFreeMapSkippedSpanStart + spanSize * 2 + 1,
                  "mode-byte position follows both skipped spans and the gap byte")
        && expect(section.bytesAfterMode.size == 3 && section.bytesAfterMode.data[0] == 0xAA,
                  "bytes after the mode byte are retained as an opaque view");
}

bool testDoesNotRejectNeighborReferencesToEmptySlots() {
    auto bytes = makeSection(1, 1);
    const std::array<std::uint8_t, 14> raw{{
        0x00, 0xFF, 0x05, 0x63, 0x7F, 0xFF, 0xFF,
        0x00, 0, 0, 0, 0, 0, 0
    }};
    putRecord(bytes, 4, raw);
    // Index 99 is a valid array index but is deliberately left empty.
    const auto parsed = parseFreeMapSection({bytes.data(), bytes.size()});
    if (!expect(static_cast<bool>(parsed), "structural parser accepts a valid raw record")) {
        return false;
    }
    const auto& base = parsed.section.bases[4];
    return expect(base.neighborBaseIndices[0] == 99,
                  "reference to an empty target is preserved")
        && expect(base.neighborBaseIndices[1] == 127,
                  "out-of-domain signed reference is not rewritten")
        && expect(!parsed.section.bases[99].occupied(),
                  "target record remains empty")
        && expect(base.neighborBaseIndices[2] == -1 && base.neighborBaseIndices[3] == -1,
                  "-1 continues to mean no link");
}

bool testDecodesLastBaseRecordAtExactEndBoundary() {
    auto bytes = makeSection(1, 1);
    const std::array<std::uint8_t, 14> raw{{
        0x03, 0x02, 0x07, 0xFF, 0xFF, 0xFF, 0xFF,
        0x00, 0x12, 0x34, 0x13, 0x56, 0x14, 0x78
    }};
    putRecord(bytes, 99, raw);
    const auto parsed = parseFreeMapSection({bytes.data(), bytes.size()});
    if (!expect(static_cast<bool>(parsed), "last BASE_DATA input record parses")) {
        return false;
    }
    const auto& base = parsed.section.bases[99];
    return expect(base.baseTypeIndex == 3 && base.ownerStateIndex == 2,
                  "record 99 starts at section offset 0x589")
        && expect(base.neutralSoldierCount == 7,
                  "record 99's byte 2 is decoded")
        && expect(base.itemDrops[0].rewardCode == 0x12 && base.itemDrops[0].threshold == 0x34
                      && base.itemDrops[1].rewardCode == 0x13 && base.itemDrops[1].threshold == 0x56
                      && base.itemDrops[2].rewardCode == 0x14 && base.itemDrops[2].threshold == 0x78,
                  "record 99 ends exactly at the 0x597 boundary");
}

bool testRejectsInvalidSectionBoundaries() {
    std::vector<std::uint8_t> shortBytes(kFreeMapBaseDataEnd - 1, 0x31);
    const auto tooShort = parseFreeMapSection({shortBytes.data(), shortBytes.size()});

    auto wrongMarker = makeSection(1, 1);
    wrongMarker[0] = 0x32;
    const auto badMarker = parseFreeMapSection({wrongMarker.data(), wrongMarker.size()});

    std::vector<std::uint8_t> missingTail(kFreeMapBaseDataEnd + 3, 0x31);
    const auto noTailHeader = parseFreeMapSection({missingTail.data(), missingTail.size()});

    auto missingGrid = makeSection(30, 30);
    missingGrid.resize(kFreeMapSkippedSpanStart + 10);
    const auto shortGrid = parseFreeMapSection({missingGrid.data(), missingGrid.size()});

    return expect(tooShort.error == FreeMapSectionError::too_small_for_base_records,
                  "truncated BASE_DATA region is rejected")
        && expect(badMarker.error == FreeMapSectionError::wrong_format_marker,
                  "unexpected format marker is rejected")
        && expect(noTailHeader.error == FreeMapSectionError::truncated_trailing_header,
                  "truncated trailing four-byte header is rejected")
        && expect(shortGrid.error == FreeMapSectionError::truncated_skipped_spans,
                  "section ending inside the native skipped spans is rejected");
}

} // namespace

int main() {
    const bool passed =
        testDecodesNativeBaseDataInputRecord()
        && testRetainsHeaderAndOpaqueSpanBytes()
        && testDoesNotRejectNeighborReferencesToEmptySlots()
        && testDecodesLastBaseRecordAtExactEndBoundary()
        && testRejectsInvalidSectionBoundaries();
    if (!passed) return 1;
    std::cout << "[PASS] 5 Free Map section parser test groups\n";
    return 0;
}
