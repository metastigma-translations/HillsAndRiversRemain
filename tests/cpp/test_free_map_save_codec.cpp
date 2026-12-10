#include "../../core/progression/free_map_save_codec.hpp"

#include <iostream>
#include <string>

using namespace hills_and_rivers::progression;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

bool testRoundTripAllThreeArrays() {
    FreeMapSaveState original{};
    for (std::size_t i = 0; i < kFreeMapCount; ++i) {
        original.stageAvailable[i] = (i % 2) == 0;
        original.newStagePending[i] = (i % 3) == 0;
        original.firstClear[i] = (i % 5) == 0;
    }

    const auto encoded = encodeFreeMapProgressionSave(original);
    const auto decoded = decodeFreeMapProgressionSave(encoded.data(), encoded.size());

    return expect(static_cast<bool>(decoded), "round-trip data must decode")
        && expect(decoded.state.stageAvailable == original.stageAvailable,
                  "Stage flags must round-trip")
        && expect(decoded.state.newStagePending == original.newStagePending,
                  "NewStage flags must round-trip")
        && expect(decoded.state.firstClear == original.firstClear,
                  "first-clear flags must round-trip");
}

bool testEncodedLayoutAndBooleanCanonicalization() {
    FreeMapSaveState state{};
    state.stageAvailable[0] = true;
    state.newStagePending[1] = true;
    state.firstClear[39] = true;

    const auto encoded = encodeFreeMapProgressionSave(state);

    return expect(encoded.size() == 132, "progression block must be 132 bytes")
        && expect(encoded[8] == 1 && encoded[9] == 0,
                  "version must be little-endian 1")
        && expect(encoded[10] == 120 && encoded[11] == 0,
                  "payload size must be little-endian 120")
        && expect(encoded[12] == 1 && encoded[13] == 0,
                  "Stage flags must be canonical bytes")
        && expect(encoded[52] == 0 && encoded[53] == 1,
                  "NewStage flags must follow Stage flags")
        && expect(encoded[92 + 39] == 1,
                  "first-clear flags must occupy the final 40 bytes");
}

bool testRejectsWrongSizeAndNullInput() {
    const auto encoded = encodeFreeMapProgressionSave(FreeMapSaveState{});
    const auto shortData = decodeFreeMapProgressionSave(encoded.data(), encoded.size() - 1);
    const auto nullData = decodeFreeMapProgressionSave(nullptr, encoded.size());

    return expect(shortData.error == ProgressionSaveError::wrong_size,
                  "truncated progression block must be rejected")
        && expect(nullData.error == ProgressionSaveError::null_data,
                  "null data pointer must be rejected");
}

bool testRejectsBadMagic() {
    auto encoded = encodeFreeMapProgressionSave(FreeMapSaveState{});
    encoded[0] ^= 0xFFu;
    const auto decoded = decodeFreeMapProgressionSave(encoded.data(), encoded.size());

    return expect(decoded.error == ProgressionSaveError::bad_magic,
                  "bad magic must be rejected");
}

bool testRejectsUnsupportedVersion() {
    auto encoded = encodeFreeMapProgressionSave(FreeMapSaveState{});
    encoded[8] = 2;
    const auto decoded = decodeFreeMapProgressionSave(encoded.data(), encoded.size());

    return expect(decoded.error == ProgressionSaveError::unsupported_version,
                  "unsupported version must be rejected");
}

bool testRejectsIncorrectPayloadLength() {
    auto encoded = encodeFreeMapProgressionSave(FreeMapSaveState{});
    encoded[10] = 119;
    const auto decoded = decodeFreeMapProgressionSave(encoded.data(), encoded.size());

    return expect(decoded.error == ProgressionSaveError::bad_payload_size,
                  "incorrect payload length must be rejected");
}

bool testRejectsNonCanonicalBooleanValues() {
    auto encoded = encodeFreeMapProgressionSave(FreeMapSaveState{});
    encoded[12 + 17] = 2;
    const auto decoded = decodeFreeMapProgressionSave(encoded.data(), encoded.size());

    return expect(decoded.error == ProgressionSaveError::invalid_boolean,
                  "boolean values other than 0 or 1 must be rejected")
        && expect(decoded.state.stageAvailable == MapFlags{},
                  "failed decode must not return partially decoded state");
}

} // namespace

int main() {
    const bool passed =
        testRoundTripAllThreeArrays()
        && testEncodedLayoutAndBooleanCanonicalization()
        && testRejectsWrongSizeAndNullInput()
        && testRejectsBadMagic()
        && testRejectsUnsupportedVersion()
        && testRejectsIncorrectPayloadLength()
        && testRejectsNonCanonicalBooleanValues();

    if (!passed) {
        return 1;
    }

    std::cout << "[PASS] 7 Free Map save codec tests\n";
    return 0;
}
