#include "../../core/game/map_navigation.hpp"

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

void occupy(game::MapState& state, std::size_t index,
            std::int8_t owner = 0) {
    state.bases[index].baseTypeIndex = 1;
    state.bases[index].ownerStateIndex = owner;
}

bool testFourNumericDirectionSlots() {
    game::MapState state{};
    occupy(state, 5);
    for (std::size_t direction = 0; direction < 4; ++direction) {
        const std::size_t target = 20 + direction;
        occupy(state, target);
        state.bases[5].neighborBaseIndices[direction] =
            static_cast<std::int8_t>(target);
    }

    for (std::int32_t direction = 0; direction < 4; ++direction) {
        const auto result = game::lookupNeighborBase(state, 5, direction);
        if (!expect(result.status == game::NeighborLookupStatus::found
                        && result.neighborBaseIndex ==
                            std::optional<std::size_t>{
                                static_cast<std::size_t>(20 + direction)},
                    "numeric direction slot must resolve its own neighbor")) {
            return false;
        }
    }
    return expect(game::lookupNeighborBase(state, 5, -1).status ==
                      game::NeighborLookupStatus::invalid_direction
                  && game::lookupNeighborBase(state, 5, 4).status ==
                      game::NeighborLookupStatus::invalid_direction,
                  "directions outside 0..3 must be rejected");
}

bool testNeighborValidation() {
    game::MapState state{};
    occupy(state, 0);
    occupy(state, 1);
    occupy(state, 2);
    state.bases[0].neighborBaseIndices[0] = -1;
    state.bases[0].neighborBaseIndices[1] = -2;
    state.bases[0].neighborBaseIndices[2] = 100;
    state.bases[0].neighborBaseIndices[3] = 3;

    return expect(game::lookupNeighborBase(state, -1, 0).status ==
                      game::NeighborLookupStatus::invalid_base_index
                  && game::lookupNeighborBase(state, 100, 0).status ==
                      game::NeighborLookupStatus::invalid_base_index,
                  "source indices outside BASE_DATA[0..99] must be rejected")
        && expect(game::lookupNeighborBase(state, 5, 0).status ==
                      game::NeighborLookupStatus::source_unoccupied,
                  "an unoccupied source record cannot produce a neighbor")
        && expect(game::lookupNeighborBase(state, 0, 0).status ==
                      game::NeighborLookupStatus::no_link,
                  "-1 must remain the native no-link sentinel")
        && expect(game::lookupNeighborBase(state, 0, 1).status ==
                      game::NeighborLookupStatus::target_index_out_of_range
                  && game::lookupNeighborBase(state, 0, 2).status ==
                      game::NeighborLookupStatus::target_index_out_of_range,
                  "other negative or out-of-range neighbor indices must be rejected")
        && expect(game::lookupNeighborBase(state, 0, 3).status ==
                      game::NeighborLookupStatus::target_unoccupied,
                  "a valid but unoccupied target is not a traversable neighbor");
}

bool testRulesZeroAndOne() {
    game::MapState state{};
    occupy(state, 0);
    occupy(state, 1);
    state.bases[0].neighborBaseIndices[0] = 1;
    state.bases[0].passabilityRules[0] = 0;
    state.bases[0].passabilityRules[1] = 1;

    const auto rule0 = game::evaluatePassabilityRule(state, 0, 0, 0);
    if (!expect(rule0.status == game::PassabilityRuleStatus::passable,
                "rule 0 is passable with a valid occupied neighbor")) {
        return false;
    }

    const auto rule1Missing = game::evaluatePassabilityRule(state, 0, 0, 1);
    const auto rule1Open = game::evaluatePassabilityRule(state, 0, 0, 1, 1);
    const auto rule1Closed = game::evaluatePassabilityRule(state, 0, 0, 1, 0);
    const auto badOwner = game::evaluatePassabilityRule(state, 0, 4, 1, 1);
    state.bases[0].neighborBaseIndices[1] = -1;
    const auto rule1WithoutLink = game::evaluatePassabilityRule(state, 0, 0, 1, 1);

    state.bases[0].neighborBaseIndices[0] = -1;
    const auto rule0NoLink = game::evaluatePassabilityRule(state, 0, 0, 0);
    state.bases[0].neighborBaseIndices[0] = 2;
    const auto rule0EmptyTarget = game::evaluatePassabilityRule(state, 0, 0, 0);

    return expect(rule1Missing.status ==
                      game::PassabilityRuleStatus::needs_state_counter,
                  "rule 1 must expose a missing runtime state counter")
        && expect(rule1Open.status == game::PassabilityRuleStatus::passable
                      && rule1Closed.status == game::PassabilityRuleStatus::blocked,
                  "rule 1 is passable only when STATE_DATA counter index 3 is positive")
        && expect(badOwner.status ==
                      game::PassabilityRuleStatus::invalid_owner_state,
                  "rule 1 must reject an owner state outside 0..3")
        && expect(rule1WithoutLink.status == game::PassabilityRuleStatus::passable
                      && rule1WithoutLink.neighbor.status ==
                          game::NeighborLookupStatus::no_link,
                  "rule 1 predicate checks the state counter; edge lookup remains separate")
        && expect(rule0NoLink.status == game::PassabilityRuleStatus::blocked
                      && rule0EmptyTarget.status == game::PassabilityRuleStatus::blocked,
                  "rule 0 must block missing links and unoccupied targets");
}

bool testRulesTwoAndThreeRemainBlocked() {
    game::MapState state{};
    occupy(state, 0);
    occupy(state, 1);
    state.bases[0].neighborBaseIndices[0] = 1;
    state.bases[0].neighborBaseIndices[1] = 1;
    state.bases[0].passabilityRules[0] = 2;
    state.bases[0].passabilityRules[1] = 3;

    const auto rule2 = game::evaluatePassabilityRule(state, 0, 0, 0, 10);
    const auto rule3 = game::evaluatePassabilityRule(state, 0, 0, 1, 10);
    return expect(rule2.status == game::PassabilityRuleStatus::blocked
                      && rule3.status == game::PassabilityRuleStatus::blocked,
                  "native rules 2 and 3 stay blocked even with a valid neighbor and positive counter");
}

bool testChainDirectionUsesFirstMatchingNumericSlot() {
    game::MapState state{};
    // The source is intentionally left unoccupied: the documented GetChain
    // predicate gates the target's occupancy and compares source link slots.
    state.bases[0].neighborBaseIndices = {{1, 1, 2, 3}};
    occupy(state, 1);
    occupy(state, 2);
    occupy(state, 3);
    occupy(state, 4);

    const auto firstDuplicate = game::findChainDirection(state, 0, 1);
    const auto second = game::findChainDirection(state, 0, 2);
    const auto fourth = game::findChainDirection(state, 0, 3);
    const auto missing = game::findChainDirection(state, 0, 4);
    const auto emptyTarget = game::findChainDirection(state, 0, 5);

    return expect(firstDuplicate.status == game::ChainDirectionStatus::found
                      && firstDuplicate.direction == std::optional<std::size_t>{0},
                  "duplicate matching links must return the first numeric slot")
        && expect(second.direction == std::optional<std::size_t>{2}
                      && fourth.direction == std::optional<std::size_t>{3},
                  "GetChain must preserve direction slot values 0..3")
        && expect(missing.status == game::ChainDirectionStatus::not_linked,
                  "an occupied but unlinked target must return not_linked")
        && expect(emptyTarget.status == game::ChainDirectionStatus::target_unoccupied,
                  "GetChain must reject a target whose BASE_DATA row is unoccupied")
        && expect(game::findChainDirection(state, -1, 1).status ==
                      game::ChainDirectionStatus::invalid_source_index
                  && game::findChainDirection(state, 0, 100).status ==
                      game::ChainDirectionStatus::invalid_target_index,
                  "chain lookup must reject indices outside the 100-base array");
}

bool testFirstPassableNeighborUsesNativeSlotOrder() {
    game::MapState state{};
    occupy(state, 0);
    for (std::size_t direction = 0; direction < 4; ++direction) {
        occupy(state, direction + 1);
        state.bases[0].neighborBaseIndices[direction] =
            static_cast<std::int8_t>(direction + 1);
    }
    state.bases[0].passabilityRules = {{1, 0, 2, 3}};

    const auto unresolved = game::findFirstPassableNeighbor(state, 0, 0);
    const auto blockedFirst = game::findFirstPassableNeighbor(state, 0, 0, 0);
    const auto openFirst = game::findFirstPassableNeighbor(state, 0, 0, 1);

    if (!expect(unresolved.status == game::TraversalStatus::needs_state_counter
                    && unresolved.direction == 0
                    && unresolved.neighborBaseIndex == std::optional<std::size_t>{1},
                "an unresolved earlier rule-1 candidate must not be skipped")) {
        return false;
    }
    if (!expect(blockedFirst.status == game::TraversalStatus::found
                    && blockedFirst.direction == 1
                    && blockedFirst.neighborBaseIndex == std::optional<std::size_t>{2},
                "a closed rule-1 edge must allow the next passable slot")) {
        return false;
    }
    if (!expect(openFirst.status == game::TraversalStatus::found
                    && openFirst.direction == 0
                    && openFirst.neighborBaseIndex == std::optional<std::size_t>{1},
                "a positive rule-1 counter must preserve first-slot priority")) {
        return false;
    }

    state.bases[0].passabilityRules = {{2, 3, 2, 3}};
    const auto none = game::findFirstPassableNeighbor(state, 0, 0, 1);
    return expect(none.status == game::TraversalStatus::no_passable_neighbor,
                  "no step is returned when every linked direction is blocked");
}

} // namespace

int main() {
    const bool passed =
        testFourNumericDirectionSlots()
        && testNeighborValidation()
        && testRulesZeroAndOne()
        && testRulesTwoAndThreeRemainBlocked()
        && testChainDirectionUsesFirstMatchingNumericSlot()
        && testFirstPassableNeighborUsesNativeSlotOrder();

    if (!passed) return 1;
    std::cout << "[PASS] 6 MapNavigation test groups\n";
    return 0;
}
