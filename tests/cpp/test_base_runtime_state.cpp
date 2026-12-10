#include "../../core/game/base_runtime_state.hpp"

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

bool testSeedProjectionAndNeutralValue() {
    resources::FreeMapSectionData source{};
    source.bases[0].baseTypeIndex = 2;
    source.bases[0].ownerStateIndex = 1;
    source.bases[1].baseTypeIndex = 3;
    source.bases[1].ownerStateIndex = -1;
    const auto copied = game::copyMapState(8, source);
    if (!expect(static_cast<bool>(copied), "MapState seed copy succeeds")) return false;
    const game::BaseRuntimeState runtime(copied.state);
    const auto* a = runtime.base(0);
    const auto* b = runtime.base(1);
    const auto* empty = runtime.base(2);
    return expect(a && a->occupied() && a->baseTypeIndex == 2 &&
                      a->ownerStateIndex == 1, "type and owner copied")
        && expect(b && b->occupied() && b->ownerStateIndex == -1,
                  "neutral owner remains -1")
        && expect(empty && !empty->occupied(), "default base remains empty");
}

bool testFiveSoldierSlotsUseNativeMapSeed() {
    resources::FreeMapSectionData source{};
    source.bases[5].baseTypeIndex = 3;
    source.bases[5].ownerStateIndex = -1;
    source.bases[5].neutralSoldierCount = 77;
    const auto copied = game::copyMapState(9, source);
    if (!expect(static_cast<bool>(copied), "MapState seed copy succeeds")) return false;
    const game::BaseRuntimeState runtime(copied.state);
    for (std::int32_t slot = 0; slot < 4; ++slot) {
        if (!expect(runtime.soldierSlot(5, slot) ==
                        std::optional<std::int32_t>{0},
                    "faction soldier slots begin at zero")) return false;
    }
    return expect(runtime.soldierSlot(5, 4) ==
                      std::optional<std::int32_t>{77},
                  "input byte 2 seeds the neutral soldier slot at +0x18")
        && expect(!runtime.soldierSlot(5, 5).has_value(),
                  "soldier slots beyond the native five-word range are rejected");
}

bool testRuntimeWritesDoNotMutateSeed() {
    resources::FreeMapSectionData source{};
    source.bases[4].baseTypeIndex = 5;
    source.bases[4].ownerStateIndex = 0;
    const auto copied = game::copyMapState(1, source);
    if (!expect(static_cast<bool>(copied), "MapState seed copy succeeds")) return false;
    game::BaseRuntimeState runtime(copied.state);
    if (!expect(runtime.setOwnerStateIndex(4, 2) &&
                    runtime.setBaseTypeIndex(4, -1), "runtime writes succeed")) {
        return false;
    }
    const auto* current = runtime.base(4);
    return expect(current && !current->occupied() && current->ownerStateIndex == 2,
                  "runtime type and owner mutate independently")
        && expect(copied.state.bases[4].baseTypeIndex == 5 &&
                      copied.state.bases[4].ownerStateIndex == 0,
                  "MapState seed is unchanged");
}

bool testRuntimeCountsAndUnknownOwners() {
    resources::FreeMapSectionData source{};
    source.bases[0].baseTypeIndex = 1; source.bases[0].ownerStateIndex = 0;
    source.bases[1].baseTypeIndex = 2; source.bases[1].ownerStateIndex = 1;
    source.bases[2].baseTypeIndex = 3; source.bases[2].ownerStateIndex = -1;
    source.bases[3].baseTypeIndex = 4; source.bases[3].ownerStateIndex = 9;
    const auto copied = game::copyMapState(2, source);
    if (!expect(static_cast<bool>(copied), "MapState seed copy succeeds")) return false;
    game::BaseRuntimeState runtime(copied.state);
    if (!expect(runtime.setOwnerStateIndex(1, 0) &&
                    runtime.setBaseTypeIndex(2, -1), "runtime count updates succeed")) {
        return false;
    }
    return expect(runtime.occupiedBaseCount() == 3, "runtime occupied count")
        && expect(runtime.baseCountForOwner(0) == std::optional<std::size_t>{2} &&
                      runtime.baseCountForOwner(1) == std::optional<std::size_t>{0},
                  "runtime owner counts reflect transfers")
        && expect(runtime.neutralBaseCount() == 1,
                  "unknown owner value remains in residual count");
}

bool testInvalidIndicesRejected() {
    game::BaseRuntimeState runtime{};
    return expect(runtime.base(-1) == nullptr && runtime.base(100) == nullptr,
                  "invalid record queries rejected")
        && expect(!runtime.setBaseTypeIndex(-1, 1) &&
                      !runtime.setOwnerStateIndex(100, 0),
                  "invalid field writes rejected")
        && expect(!runtime.baseCountForOwner(-1).has_value() &&
                      !runtime.baseCountForOwner(4).has_value(),
                  "invalid owner count queries rejected");
}

bool testNeighborLookupUsesRuntimeOccupancy() {
    resources::FreeMapSectionData source{};
    source.bases[0].baseTypeIndex = 1;
    source.bases[1].baseTypeIndex = 2;
    source.bases[0].neighborBaseIndices[0] = 1;
    const auto copied = game::copyMapState(3, source);
    if (!expect(static_cast<bool>(copied), "MapState seed copy succeeds")) return false;
    game::BaseRuntimeState runtime(copied.state);
    const auto found = game::lookupRuntimeNeighborBase(copied.state, runtime, 0, 0);
    if (!expect(found.status == game::NeighborLookupStatus::found,
                "occupied runtime target resolves")) return false;
    if (!expect(runtime.setBaseTypeIndex(1, -1), "runtime target removal succeeds")) {
        return false;
    }
    const auto empty = game::lookupRuntimeNeighborBase(copied.state, runtime, 0, 0);
    return expect(empty.status == game::NeighborLookupStatus::target_unoccupied,
                  "neighbor lookup reads current target occupancy")
        && expect(copied.state.bases[1].occupied(), "original seed is not modified");
}

bool testGetChainUsesRuntimeTargetAndFirstSlot() {
    resources::FreeMapSectionData source{};
    source.bases[0].neighborBaseIndices = {{2, 1, 1, 3}};
    source.bases[1].baseTypeIndex = 1;
    source.bases[2].baseTypeIndex = 1;
    const auto copied = game::copyMapState(4, source);
    if (!expect(static_cast<bool>(copied), "MapState seed copy succeeds")) return false;
    game::BaseRuntimeState runtime(copied.state);
    const auto found = game::findRuntimeChainDirection(copied.state, runtime, 0, 1);
    if (!expect(found.status == game::ChainDirectionStatus::found &&
                    found.direction == std::optional<std::size_t>{1},
                "first duplicate numeric slot is returned")) return false;
    if (!expect(runtime.setBaseTypeIndex(1, -1), "runtime target removal succeeds")) {
        return false;
    }
    return expect(game::findRuntimeChainDirection(copied.state, runtime, 0, 1).status ==
                      game::ChainDirectionStatus::target_unoccupied,
                  "GetChain-style lookup gates on runtime target occupancy");
}
}

int main() {
    const bool passed =
        testSeedProjectionAndNeutralValue()
        && testFiveSoldierSlotsUseNativeMapSeed()
        && testRuntimeWritesDoNotMutateSeed()
        && testRuntimeCountsAndUnknownOwners()
        && testInvalidIndicesRejected()
        && testNeighborLookupUsesRuntimeOccupancy()
        && testGetChainUsesRuntimeTargetAndFirstSlot();
    if (!passed) return 1;
    std::cout << "[PASS] 7 BaseRuntimeState test groups\n";
    return 0;
}
