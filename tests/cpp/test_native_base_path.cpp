#include "../../core/game/map_route_runtime.hpp"

#include <cstddef>
#include <cstdint>
#include <iostream>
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

game::MapState makeGraph() {
    game::MapState map{};
    for (auto& base : map.bases) {
        base.baseTypeIndex = -1;
        base.ownerStateIndex = -1;
    }
    for (const std::size_t index : {0u, 1u, 2u, 3u, 4u}) {
        map.bases[index].baseTypeIndex = 1;
        map.bases[index].ownerStateIndex = 0;
    }
    map.rawControlFlagsByte11 = 0x04;
    map.rawPrefix[7] = 10;
    map.rawPrefix[8] = 10;
    map.rawPrefix[9] = 20;
    map.rawPrefix[10] = 30;
    return map;
}

void link(game::MapState& map, std::size_t from, std::size_t direction,
          std::size_t to) {
    map.bases[from].neighborBaseIndices[direction] =
        static_cast<std::int8_t>(to);
    map.bases[from].passabilityRules[direction] = 0;
}

bool testGetBasePathChoosesShortestRouteAndReturnsStartDirection() {
    auto map = makeGraph();
    // Two-hop route from 0 through 1 to 3.
    link(map, 0, 1, 1);
    link(map, 1, 3, 0);
    link(map, 1, 0, 3);
    link(map, 3, 2, 1);
    // A longer three-hop route from 0 through 2 and 4 to 3.
    link(map, 0, 0, 2);
    link(map, 2, 2, 0);
    link(map, 2, 0, 4);
    link(map, 4, 2, 2);
    link(map, 4, 3, 3);
    link(map, 3, 1, 4);

    // Start is deliberately not owned by the moving state. Native
    // GetBasePath marks start as an endpoint after the ownership pass.
    map.bases[0].ownerStateIndex = 2;
    game::MapRouteRuntime runtime(map, 0);

    const auto path = runtime.findBasePath(0, 3, 0);
    return expect(static_cast<bool>(path), "a connected friendly path is found")
        && expect(path.direction == 1,
                  "the returned direction is from start toward the target")
        && expect(path.pathLength == 2,
                  "Game +0xA890 path length is the shortest edge count");
}

bool testEnemyIntermediateBaseBlocksPath() {
    auto map = makeGraph();
    link(map, 0, 2, 1);
    link(map, 1, 0, 0);
    link(map, 1, 1, 2);
    link(map, 2, 3, 1);
    map.bases[1].ownerStateIndex = 2;

    game::MapRouteRuntime runtime(map, 0);
    const auto path = runtime.findBasePath(0, 2, 0);
    return expect(path.status == game::NativeBasePathStatus::no_path,
                  "GetBasePath does not traverse a non-allied enemy intermediate base");
}

bool testUnionOwnedIntermediateBaseIsTraversable() {
    auto map = makeGraph();
    link(map, 0, 2, 1);
    link(map, 1, 0, 0);
    link(map, 1, 1, 2);
    link(map, 2, 3, 1);
    map.bases[1].ownerStateIndex = 1; // team index 10, allied with state 0.

    game::MapRouteRuntime runtime(map, 0);
    const auto path = runtime.findBasePath(0, 2, 0);
    return expect(static_cast<bool>(path) && path.direction == 2
                      && path.pathLength == 2,
                  "same-team ownership makes an intermediate base traversable");
}

bool testNeutralIntermediateIsBlockedForPlayerButAllowedForNeutralOwner() {
    auto map = makeGraph();
    link(map, 0, 2, 1);
    link(map, 1, 0, 0);
    link(map, 1, 1, 2);
    link(map, 2, 3, 1);
    map.bases[1].ownerStateIndex = -1;

    game::MapRouteRuntime runtime(map, 0);
    const auto playerPath = runtime.findBasePath(0, 2, 0);
    const auto neutralPath = runtime.findBasePath(0, 2, -1);
    return expect(playerPath.status == game::NativeBasePathStatus::no_path,
                  "a neutral intermediate base is not treated as an allied base")
        && expect(static_cast<bool>(neutralPath) && neutralPath.direction == 2,
                  "owner -1 bypasses the owned/allied intermediate-base filter");
}

bool testRuleOneUsesStateDataSlotThree() {
    auto map = makeGraph();
    link(map, 0, 2, 1);
    link(map, 1, 0, 0);
    link(map, 1, 1, 2);
    link(map, 2, 3, 1);
    map.bases[2].passabilityRules[3] = 1;

    game::MapRouteRuntime runtime(map, 0);
    if (!expect(runtime.stateDataRuntime().setProcessPassEffectCounter(0, 3, 0),
                "rule-one passability counter is set to zero")) return false;
    const auto blocked = runtime.findBasePath(0, 2, 0);
    if (!expect(blocked.status == game::NativeBasePathStatus::no_path,
                "rule one blocks the final edge while STATE_DATA slot three is zero")) {
        return false;
    }

    if (!expect(runtime.stateDataRuntime().setProcessPassEffectCounter(0, 3, 1),
                "rule-one passability counter becomes positive")) return false;
    const auto opened = runtime.findBasePath(0, 2, 0);
    return expect(static_cast<bool>(opened) && opened.direction == 2
                      && opened.pathLength == 2,
                  "positive STATE_DATA slot three enables rule-one edges");
}

bool testEqualLengthPathsUseNativeDirectionOrder() {
    auto map = makeGraph();
    // target 3 discovers base 2 through direction 0, then base 1 through 1.
    link(map, 3, 0, 2);
    link(map, 3, 1, 1);
    link(map, 2, 0, 0);
    link(map, 1, 1, 0);
    link(map, 0, 0, 2);
    link(map, 0, 1, 1);

    game::MapRouteRuntime runtime(map, 0);
    const auto path = runtime.findBasePath(0, 3, 0);
    return expect(static_cast<bool>(path) && path.direction == 0,
                  "equal-length path tie-breaking follows BFS direction-slot order");
}

bool testAsymmetricStartLinkReturnsNoPath() {
    auto map = makeGraph();
    link(map, 3, 2, 1);
    link(map, 1, 0, 3);
    // The target-side BFS can reach the source sentinel, but start has no
    // matching outbound neighbor. Native GetBasePath returns -1 here.
    game::MapRouteRuntime runtime(map, 0);
    const auto path = runtime.findBasePath(0, 3, 0);
    return expect(path.status == game::NativeBasePathStatus::no_path,
                  "an asymmetric reverse edge does not invent a start direction");
}

bool testInvalidInputsAreRejected() {
    game::MapRouteRuntime runtime(makeGraph(), 0);
    const auto badStart = runtime.findBasePath(-1, 3, 0);
    const auto badTarget = runtime.findBasePath(0, 100, 0);
    const auto badOwner = runtime.findBasePath(0, 3, 4);
    return expect(badStart.status ==
                      game::NativeBasePathStatus::invalid_start_base,
                  "invalid start index is rejected")
        && expect(badTarget.status ==
                      game::NativeBasePathStatus::invalid_target_base,
                  "invalid target index is rejected")
        && expect(badOwner.status ==
                      game::NativeBasePathStatus::invalid_owner_state,
                  "invalid owner state is rejected");
}

} // namespace

int main() {
    const bool passed =
        testGetBasePathChoosesShortestRouteAndReturnsStartDirection()
        && testEnemyIntermediateBaseBlocksPath()
        && testUnionOwnedIntermediateBaseIsTraversable()
        && testNeutralIntermediateIsBlockedForPlayerButAllowedForNeutralOwner()
        && testRuleOneUsesStateDataSlotThree()
        && testEqualLengthPathsUseNativeDirectionOrder()
        && testAsymmetricStartLinkReturnsNoPath()
        && testInvalidInputsAreRejected();
    if (passed) {
        std::cout << "All native GetBasePath tests passed\n";
    }
    return passed ? 0 : 1;
}
