#include "../../core/game/state_base_type_counters.hpp"
#include <cstdint>
#include <iostream>
#include <optional>
#include <string>
using namespace hills_and_rivers;

namespace {
bool expect(bool value, const std::string& message) {
    if (!value) std::cerr << "[FAIL] " << message << '\n';
    return value;
}

bool testMapLoadCounterProjection() {
    resources::FreeMapSectionData source{};
    source.bases[0].baseTypeIndex = 3; source.bases[0].ownerStateIndex = 0;
    source.bases[1].baseTypeIndex = 3; source.bases[1].ownerStateIndex = 0;
    source.bases[2].baseTypeIndex = 4; source.bases[2].ownerStateIndex = 0;
    source.bases[3].baseTypeIndex = 3; source.bases[3].ownerStateIndex = 1;
    source.bases[4].baseTypeIndex = 3; source.bases[4].ownerStateIndex = -1;
    source.bases[5].baseTypeIndex = -1; source.bases[5].ownerStateIndex = 0;
    const auto copied = game::copyMapState(2, source);
    if (!expect(static_cast<bool>(copied), "MapState seed copy succeeds")) return false;
    const game::StateBaseTypeCounters counters(copied.state);
    return expect(counters.value(0, 3) == std::optional<std::int32_t>{2},
                  "count occupied type-3 bases owned by state 0")
        && expect(counters.value(0, 4) == std::optional<std::int32_t>{1},
                  "other base type has a separate counter")
        && expect(counters.value(1, 3) == std::optional<std::int32_t>{1},
                  "owner states have independent counter rows")
        && expect(counters.value(2, 3) == std::optional<std::int32_t>{0},
                  "unseeded counter starts at zero");
}

bool testNeutralUnknownAndEmptyBasesDoNotIncrement() {
    resources::FreeMapSectionData source{};
    source.bases[0].baseTypeIndex = 3; source.bases[0].ownerStateIndex = -1;
    source.bases[1].baseTypeIndex = 3; source.bases[1].ownerStateIndex = 7;
    source.bases[2].baseTypeIndex = -1; source.bases[2].ownerStateIndex = 1;
    const auto copied = game::copyMapState(0, source);
    if (!expect(static_cast<bool>(copied), "MapState seed copy succeeds")) return false;
    const game::StateBaseTypeCounters counters(copied.state);
    return expect(counters.value(0, 3) == std::optional<std::int32_t>{0}
                      && counters.value(1, 3) == std::optional<std::int32_t>{0},
                  "neutral, unknown-owner and empty rows do not populate counters");
}

bool testRawSignedCounterValuesArePreserved() {
    game::StateBaseTypeCounters counters{};
    if (!expect(counters.setValue(2, 3, -4), "valid raw write succeeds")) return false;
    return expect(counters.value(2, 3) == std::optional<std::int32_t>{-4},
                  "negative values are not clamped")
        && expect(counters.rawValues()[2][3] == -4, "raw storage keeps signed value");
}

bool testInvalidIndicesAreRejected() {
    game::StateBaseTypeCounters counters{};
    return expect(!counters.value(-1, 3).has_value()
                      && !counters.value(4, 3).has_value()
                      && !counters.value(0, -1).has_value()
                      && !counters.value(0, 8).has_value(),
                  "invalid counter reads return nullopt")
        && expect(!counters.setValue(-1, 3, 5)
                      && !counters.setValue(4, 3, 5)
                      && !counters.setValue(0, -1, 5)
                      && !counters.setValue(0, 8, 5),
                  "invalid counter writes are rejected");
}

bool testPassabilityCounterUsesNumericIndexThree() {
    resources::FreeMapSectionData source{};
    source.bases[0].baseTypeIndex = 3; source.bases[0].ownerStateIndex = 0;
    const auto copied = game::copyMapState(0, source);
    if (!expect(static_cast<bool>(copied), "MapState seed copy succeeds")) return false;
    const game::StateBaseTypeCounters counters(copied.state);
    return expect(counters.value(0, 3) == std::optional<std::int32_t>{1},
                  "numeric counter index 3 is seeded from base type 3")
        && expect(game::kPassabilityRule1CounterIndex == 3,
                  "rule 1 uses the confirmed numeric counter index");
}
} // namespace

int main() {
    const bool passed =
        testMapLoadCounterProjection()
        && testNeutralUnknownAndEmptyBasesDoNotIncrement()
        && testRawSignedCounterValuesArePreserved()
        && testInvalidIndicesAreRejected()
        && testPassabilityCounterUsesNumericIndexThree();
    if (!passed) return 1;
    std::cout << "[PASS] 5 StateBaseTypeCounters test groups\n";
    return 0;
}
