#include "../../core/script/save_data_skip_persistence_host.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

using namespace hills_and_rivers;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

class MemorySkipStore final : public script::SaveDataSkipBlobStore {
public:
    script::SaveDataSkipBlobReadStatus readStatus{
        script::SaveDataSkipBlobReadStatus::not_found};
    std::vector<std::uint8_t> stored{};
    std::vector<std::uint8_t> lastWrite{};
    std::string lastReadKey{};
    std::string lastWriteKey{};
    std::size_t readCalls{0};
    std::size_t writeCalls{0};
    bool writeResult{true};

    [[nodiscard]] script::SaveDataSkipBlobReadResult readBlob(
        const char* key) override {
        ++readCalls;
        lastReadKey = key == nullptr ? "" : key;
        return {readStatus, stored};
    }

    [[nodiscard]] bool writeAndSynchronize(
        const char* key,
        const std::uint8_t* bytes,
        std::size_t byteCount) override {
        ++writeCalls;
        lastWriteKey = key == nullptr ? "" : key;
        lastWrite.assign(bytes, bytes + byteCount);
        if (!writeResult) return false;
        stored = lastWrite;
        return true;
    }
};

bool testNativePayloadHasExactHeaderAndFieldOffsets() {
    game::SaveDataSkipSnapshot snapshot{};
    if (!snapshot.setIntroductionSkipMarker(0, true) ||
        !snapshot.setIntroductionSkipMarker(39, true)) {
        return false;
    }
    snapshot.group2Words[0] = 0x78563412u;
    snapshot.group2Words[15] = 0xFEDCBA98u;

    const auto bytes = snapshot.encodeLittleEndianBytes();
    return expect(bytes.size() == 232u
                    && bytes[0] == 1u && bytes[1] == 0u
                    && bytes[2] == 0u && bytes[3] == 0u
                    && bytes[4] == 0u && bytes[5] == 0u
                    && bytes[6] == 0u && bytes[7] == 0u,
                  "native vector header is the two int32 literals 1,0")
        && expect(bytes[8] == 1u && bytes[9] == 0u
                    && bytes[10] == 0u && bytes[11] == 0u
                    && bytes[164] == 1u
                    && bytes[168] == 0x12u
                    && bytes[169] == 0x34u
                    && bytes[170] == 0x56u
                    && bytes[171] == 0x78u
                    && bytes[228] == 0x98u
                    && bytes[229] == 0xBAu
                    && bytes[230] == 0xDCu
                    && bytes[231] == 0xFEu,
                  "40 marker words and 16 group-2 words occupy exact native little-endian offsets");
}

bool testDecodeRoundTripsAllMarkersAndGroupTwoBits() {
    game::SaveDataSkipSnapshot expected{};
    for (std::size_t i = 0; i < expected.introductionMarkers.size(); ++i) {
        expected.introductionMarkers[i] = (i % 3u) == 1u;
    }
    for (std::size_t i = 0; i < expected.group2Words.size(); ++i) {
        expected.group2Words[i] =
            0x80000000u | static_cast<std::uint32_t>(0x010203u * (i + 1u));
    }
    const auto bytes = expected.encodeLittleEndianBytes();

    game::SaveDataSkipSnapshot::DecodeError error{};
    const auto decoded = game::SaveDataSkipSnapshot::decodeLittleEndianBytes(
        bytes.data(), bytes.size(), &error);
    return expect(decoded.has_value()
                    && error == game::SaveDataSkipSnapshot::DecodeError::none
                    && decoded->introductionMarkers == expected.introductionMarkers
                    && decoded->group2Words == expected.group2Words,
                  "all 40 marker booleans and 16 opaque group-2 words round-trip");
}

bool testNativeLoaderIgnoresTheTwoHeaderWordsAndNormalizesBooleanInts() {
    game::SaveDataSkipSnapshot source{};
    source.introductionMarkers[0] = true;
    source.group2Words[15] = 0xA1B2C3D4u;
    auto bytes = source.encodeLittleEndianBytes();
    bytes[0] = 0xAAu;
    bytes[1] = 0xBBu;
    bytes[2] = 0xCCu;
    bytes[3] = 0xDDu;
    bytes[4] = 0x11u;
    bytes[5] = 0x22u;
    bytes[6] = 0x33u;
    bytes[7] = 0x44u;
    // The source bool marker at payload word 2 is int32 2, not canonical 1.
    bytes[8] = 2u;

    const auto decoded = game::SaveDataSkipSnapshot::decodeLittleEndianBytes(
        bytes.data(), bytes.size());
    return expect(decoded.has_value()
                    && decoded->introductionMarkers[0]
                    && decoded->group2Words[15] == 0xA1B2C3D4u,
                  "loader skips header words and converts every nonzero marker int32 to true");
}

bool testDecodeAllowsTrailingBytesButRejectsShortOrNullBuffers() {
    const auto fixedBytes = game::SaveDataSkipSnapshot{}.encodeLittleEndianBytes();
    std::vector<std::uint8_t> bytes(fixedBytes.begin(), fixedBytes.end());
    bytes.push_back(0xEEu);
    game::SaveDataSkipSnapshot::DecodeError error{};
    const auto trailing = game::SaveDataSkipSnapshot::decodeLittleEndianBytes(
        bytes.data(), bytes.size(), &error);
    if (!expect(trailing.has_value()
                    && error == game::SaveDataSkipSnapshot::DecodeError::none,
                "native fixed-copy payload accepts trailing data")) {
        return false;
    }

    const auto shortBlob = game::SaveDataSkipSnapshot::decodeLittleEndianBytes(
        bytes.data(), 231u, &error);
    if (!expect(!shortBlob.has_value()
                    && error == game::SaveDataSkipSnapshot::DecodeError::truncated_payload,
                "portable decoder rejects a short blob before native fixed-size reads")) {
        return false;
    }

    const auto nullBlob = game::SaveDataSkipSnapshot::decodeLittleEndianBytes(
        nullptr, 232u, &error);
    return expect(!nullBlob.has_value()
                    && error == game::SaveDataSkipSnapshot::DecodeError::null_source,
                  "null data pointers are rejected");
}

bool testIntroductionMarkerBoundsAreChecked() {
    game::SaveDataSkipSnapshot snapshot{};
    if (!expect(!snapshot.introductionSkipMarked(40u).has_value()
                    && !snapshot.setIntroductionSkipMarker(40u, true),
                "indices at or above forty are rejected")) {
        return false;
    }
    if (!expect(snapshot.setIntroductionSkipMarker(39u, true)
                    && snapshot.introductionSkipMarked(39u) ==
                        std::optional<bool>{true},
                "the final native marker index 39 is accessible")) {
        return false;
    }
    return expect(snapshot.introductionSkipMarked(0u) ==
                      std::optional<bool>{false},
                  "unwritten markers default to false");
}

bool testMissingBlobUsesNativeZeroInitializedDefaults() {
    MemorySkipStore store;
    script::SaveDataSkipPersistenceHost host(store);
    const auto status = host.load();
    return expect(status == script::SaveDataSkipLoadStatus::defaults_used
                    && store.readCalls == 1u
                    && store.lastReadKey == "direct_flag.dat"
                    && host.snapshot().introductionMarkers ==
                        game::SaveDataSkipSnapshot::IntroductionMarkers{}
                    && host.snapshot().group2Words ==
                        game::SaveDataSkipSnapshot::Group2Words{},
                  "missing native preference leaves constructor-zeroed arrays in place");
}

bool testFoundBlobLoadsBothFieldsAndUsesNativeKey() {
    game::SaveDataSkipSnapshot saved{};
    saved.introductionMarkers[7] = true;
    saved.group2Words[3] = 0xDEADBEEFu;
    MemorySkipStore store;
    store.readStatus = script::SaveDataSkipBlobReadStatus::found;
    const auto bytes = saved.encodeLittleEndianBytes();
    store.stored.assign(bytes.begin(), bytes.end());
    script::SaveDataSkipPersistenceHost host(store);

    const auto status = host.load();
    return expect(status == script::SaveDataSkipLoadStatus::loaded
                    && store.lastReadKey == "direct_flag.dat"
                    && host.snapshot().introductionMarkers[7]
                    && host.snapshot().group2Words[3] == 0xDEADBEEFu,
                  "one direct_flag.dat load restores both Introduction markers and EventFlag group2");
}

bool testGroupTwoSavePreservesMarkersAndIsFailureAtomic() {
    game::SaveDataSkipSnapshot saved{};
    saved.introductionMarkers[11] = true;
    saved.group2Words[0] = 0x11223344u;
    MemorySkipStore store;
    store.readStatus = script::SaveDataSkipBlobReadStatus::found;
    const auto initial = saved.encodeLittleEndianBytes();
    store.stored.assign(initial.begin(), initial.end());
    script::SaveDataSkipPersistenceHost host(store);
    if (!expect(host.load() == script::SaveDataSkipLoadStatus::loaded,
                "group-2 persistence fixture loads")) {
        return false;
    }

    auto updated = saved.group2Words;
    updated[15] = 0xFEDCBA98u;
    store.writeResult = false;
    const bool failed = host.saveSkipGroup2Words(updated);
    if (!expect(!failed
                    && host.snapshot().group2Words == saved.group2Words
                    && host.snapshot().introductionMarkers == saved.introductionMarkers,
                "failed durable write does not publish group-2 or marker changes")) {
        return false;
    }

    store.writeResult = true;
    const bool ok = host.saveSkipGroup2Words(updated);
    if (!expect(ok
                    && store.lastWriteKey == "direct_flag.dat"
                    && store.lastWrite.size() == 232u
                    && host.snapshot().group2Words == updated
                    && host.snapshot().introductionMarkers == saved.introductionMarkers,
                "successful group-2 mutation persists the complete shared blob while preserving 40 markers")) {
        return false;
    }

    const auto decoded = game::SaveDataSkipSnapshot::decodeLittleEndianBytes(
        store.stored.data(), store.stored.size());
    return expect(decoded.has_value()
                    && decoded->introductionMarkers[11]
                    && decoded->group2Words == updated,
                  "the stored preference contains both the saved markers and updated group-2 words");
}

bool testIntroductionMarkerSaveSharesGroupTwoPayloadAndDeduplicates() {
    game::SaveDataSkipSnapshot saved{};
    saved.group2Words[4] = 0xCAFEBABEu;
    MemorySkipStore store;
    store.readStatus = script::SaveDataSkipBlobReadStatus::found;
    const auto bytes = saved.encodeLittleEndianBytes();
    store.stored.assign(bytes.begin(), bytes.end());
    script::SaveDataSkipPersistenceHost host(store);
    if (!expect(host.load() == script::SaveDataSkipLoadStatus::loaded,
                "Introduction marker fixture loads")) {
        return false;
    }

    if (!expect(host.markIntroductionSkip(5u)
                    && store.writeCalls == 1u
                    && host.snapshot().introductionMarkers[5]
                    && host.snapshot().group2Words[4] == 0xCAFEBABEu,
                "Introduction completion persists its marker and retains group-2 state")) {
        return false;
    }
    if (!expect(host.markIntroductionSkip(5u) && store.writeCalls == 1u,
                "an already-set Introduction marker does not call save again")) {
        return false;
    }
    return expect(!host.markIntroductionSkip(40u)
                    && store.writeCalls == 1u,
                  "invalid Introduction marker index does not write the shared payload");
}

bool testMalformedLoadAndStorageFailureDoNotCorruptCurrentSnapshot() {
    MemorySkipStore store;
    script::SaveDataSkipPersistenceHost host(store);
    if (!expect(host.load() == script::SaveDataSkipLoadStatus::defaults_used,
                "failure fixture starts from defaults")) {
        return false;
    }
    const std::array<std::uint32_t, 16> words{{
        1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16
    }};
    if (!expect(host.saveSkipGroup2Words(words),
                "pre-load persistence can initialize a valid current snapshot")) {
        return false;
    }
    const auto before = host.snapshot();

    store.readStatus = script::SaveDataSkipBlobReadStatus::found;
    store.stored.assign(12u, 0u);
    if (!expect(host.load() == script::SaveDataSkipLoadStatus::malformed_blob
                    && host.snapshot().group2Words == before.group2Words,
                "short existing blob is rejected without replacing the live snapshot")) {
        return false;
    }

    store.readStatus = script::SaveDataSkipBlobReadStatus::failure;
    return expect(host.load() == script::SaveDataSkipLoadStatus::storage_failure
                    && host.snapshot().group2Words == before.group2Words,
                  "store I/O failure leaves the existing snapshot unchanged");
}

} // namespace

int main() {
    const bool passed =
        testNativePayloadHasExactHeaderAndFieldOffsets()
        && testDecodeRoundTripsAllMarkersAndGroupTwoBits()
        && testNativeLoaderIgnoresTheTwoHeaderWordsAndNormalizesBooleanInts()
        && testDecodeAllowsTrailingBytesButRejectsShortOrNullBuffers()
        && testIntroductionMarkerBoundsAreChecked()
        && testMissingBlobUsesNativeZeroInitializedDefaults()
        && testFoundBlobLoadsBothFieldsAndUsesNativeKey()
        && testGroupTwoSavePreservesMarkersAndIsFailureAtomic()
        && testIntroductionMarkerSaveSharesGroupTwoPayloadAndDeduplicates()
        && testMalformedLoadAndStorageFailureDoNotCorruptCurrentSnapshot();
    if (!passed) return 1;
    std::cout << "[PASS] 10 SaveData::Skip snapshot and persistence tests\n";
}
