#include "../../core/game/game_logical_turn_timed_effects.hpp"

#include <array>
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

bool testGameA850GateSkipsTheEnteredStateTimerLoop() {
    game::LogicalTurnTimedBaseEffectsSnapshot snapshot{};
    snapshot.bombDurationSlot7 = {{1,2,3,4}};
    snapshot.fieldHqDurationSlot8 = {{4,3,2,1}};
    snapshot.bombTargetBaseIndex = {{10,11,12,13}};
    snapshot.fieldHqTargetBaseIndex = {{20,21,22,23}};
    const std::array<std::int32_t,game::kStateCount> amounts{{3,4,5,6}};

    const auto result = game::advanceLogicalTurnTimedBaseEffects(
        snapshot, 0, 0x0Fu, amounts);
    return expect(result.next.bombDurationSlot7 == snapshot.bombDurationSlot7
                      && result.next.fieldHqDurationSlot8 ==
                         snapshot.fieldHqDurationSlot8
                      && result.next.fieldHqTargetBaseIndex ==
                         snapshot.fieldHqTargetBaseIndex,
                  "Game +0xA850 other than -1 skips Bomb and Field-HQ mutations")
        && expect(result.bombAnimationTargetCount == 0
                      && result.fieldHqReinforcementCount == 0,
                  "the closed gate emits no animation or AddSoldier requests");
}

bool testEnteredStateMaskSelectsOnlyTheFourNativeRows() {
    game::LogicalTurnTimedBaseEffectsSnapshot snapshot{};
    snapshot.bombDurationSlot7 = {{5,5,5,5}};
    snapshot.fieldHqDurationSlot8 = {{5,5,5,5}};
    snapshot.bombTargetBaseIndex = {{10,11,12,13}};
    snapshot.fieldHqTargetBaseIndex = {{20,21,22,23}};
    const std::array<std::int32_t,game::kStateCount> amounts{{1,2,3,4}};

    const auto result = game::advanceLogicalTurnTimedBaseEffects(
        snapshot, -1, 0x0Au, amounts);
    return expect(result.next.bombDurationSlot7 == std::array<std::int32_t,4>{{5,4,5,4}}
                      && result.next.fieldHqDurationSlot8 ==
                         std::array<std::int32_t,4>{{5,4,5,4}},
                  "only entered states 1 and 3 decrement their positive timers")
        && expect(result.fieldHqReinforcementCount == 2
                      && result.fieldHqReinforcements[0].stateIndex == 1
                      && result.fieldHqReinforcements[0].targetBaseIndex == 21
                      && result.fieldHqReinforcements[0].reinforcementAmount == 2
                      && result.fieldHqReinforcements[1].stateIndex == 3
                      && result.fieldHqReinforcements[1].reinforcementAmount == 4,
                  "Field-HQ AddSoldier requests follow ascending entered-state order");
}

bool testBombExpiryWritesMinusOneAndCollectsOnlyNonMinusOneTargets() {
    game::LogicalTurnTimedBaseEffectsSnapshot snapshot{};
    snapshot.bombDurationSlot7 = {{1,2,1,-1}};
    snapshot.bombTargetBaseIndex = {{40,41,-1,43}};
    const std::array<std::int32_t,game::kStateCount> amounts{};

    const auto result = game::advanceLogicalTurnTimedBaseEffects(
        snapshot, -1, 0x0Fu, amounts);
    return expect(result.next.bombDurationSlot7 ==
                      std::array<std::int32_t,4>{{-1,1,-1,-1}}
                      && result.bombDurationExpired[0]
                      && !result.bombDurationExpired[1]
                      && result.bombDurationExpired[2]
                      && !result.bombDurationExpired[3],
                  "positive Bomb timers decrement and exact-zero expiry writes -1")
        && expect(result.bombAnimationTargetCount == 1
                      && result.bombAnimationTargets[0].stateIndex == 0
                      && result.bombAnimationTargets[0].targetBaseIndex == 40,
                  "only expired Bomb timers with non-minus-one targets join animation setup");
}

bool testFieldHqReinforcementRunsBeforeExpiryClear() {
    game::LogicalTurnTimedBaseEffectsSnapshot snapshot{};
    snapshot.fieldHqDurationSlot8 = {{1,2,0,-4}};
    snapshot.fieldHqTargetBaseIndex = {{50,51,52,53}};
    const std::array<std::int32_t,game::kStateCount> amounts{{7,8,9,10}};

    const auto result = game::advanceLogicalTurnTimedBaseEffects(
        snapshot, -1, 0x0Fu, amounts);
    return expect(result.fieldHqReinforcementCount == 2
                      && result.fieldHqReinforcements[0].stateIndex == 0
                      && result.fieldHqReinforcements[0].targetBaseIndex == 50
                      && result.fieldHqReinforcements[0].reinforcementAmount == 7
                      && result.fieldHqReinforcements[1].stateIndex == 1
                      && result.fieldHqReinforcements[1].targetBaseIndex == 51,
                  "every positive Field-HQ duration requests one reinforcement before decrement")
        && expect(result.next.fieldHqDurationSlot8 ==
                      std::array<std::int32_t,4>{{0,1,0,-4}}
                      && result.fieldHqDurationExpired[0]
                      && !result.fieldHqDurationExpired[1]
                      && result.next.fieldHqTargetBaseIndex ==
                      std::array<std::int32_t,4>{{-1,51,52,53}},
                  "Field-HQ target is cleared only when the decremented duration reaches zero");
}

bool testBombThenFieldHqOrderAndRawNonpositiveValuesArePreserved() {
    game::LogicalTurnTimedBaseEffectsSnapshot snapshot{};
    snapshot.bombDurationSlot7 = {{1,-2,0,1}};
    snapshot.fieldHqDurationSlot8 = {{1,-3,0,-1}};
    snapshot.bombTargetBaseIndex = {{5,6,7,8}};
    snapshot.fieldHqTargetBaseIndex = {{15,16,17,18}};
    const std::array<std::int32_t,game::kStateCount> amounts{{9,9,9,9}};

    const auto result = game::advanceLogicalTurnTimedBaseEffects(
        snapshot, -1, 0x09u, amounts);
    return expect(result.next.bombDurationSlot7 ==
                      std::array<std::int32_t,4>{{-1,-2,0,-1}}
                      && result.next.fieldHqDurationSlot8 ==
                      std::array<std::int32_t,4>{{0,-3,0,-1}},
                  "only positive Bomb and Field-HQ counters are mutated")
        && expect(result.bombAnimationTargetCount == 2
                      && result.bombAnimationTargets[0].stateIndex == 0
                      && result.bombAnimationTargets[1].stateIndex == 3
                      && result.fieldHqReinforcementCount == 1
                      && result.fieldHqReinforcements[0].stateIndex == 0,
                  "requests are emitted in state order and Bomb is examined before Field-HQ per state")
        && expect(result.next.fieldHqTargetBaseIndex[3] == 18,
                  "nonpositive Field-HQ duration preserves its raw target");
}

bool testTimedTurnProjectionDoesNotMutateItsInputSnapshot() {
    game::LogicalTurnTimedBaseEffectsSnapshot snapshot{};
    snapshot.bombDurationSlot7 = {{2,0,0,0}};
    snapshot.fieldHqDurationSlot8 = {{1,0,0,0}};
    snapshot.bombTargetBaseIndex = {{6,-1,-1,-1}};
    snapshot.fieldHqTargetBaseIndex = {{8,-1,-1,-1}};
    const auto original = snapshot;
    const std::array<std::int32_t,game::kStateCount> amounts{{3,0,0,0}};

    const auto result = game::advanceLogicalTurnTimedBaseEffects(
        snapshot, -1, 0x01u, amounts);
    return expect(snapshot.bombDurationSlot7 == original.bombDurationSlot7
                      && snapshot.fieldHqDurationSlot8 ==
                         original.fieldHqDurationSlot8
                      && snapshot.fieldHqTargetBaseIndex ==
                         original.fieldHqTargetBaseIndex,
                  "logical turn timer projection never mutates its caller snapshot")
        && expect(result.next.bombDurationSlot7[0] == 1
                      && result.next.fieldHqDurationSlot8[0] == 0
                      && result.next.fieldHqTargetBaseIndex[0] == -1,
                  "staged output contains the independent Bomb and Field-HQ transitions");
}

} // namespace

int main() {
    const bool passed =
        testGameA850GateSkipsTheEnteredStateTimerLoop()
        && testEnteredStateMaskSelectsOnlyTheFourNativeRows()
        && testBombExpiryWritesMinusOneAndCollectsOnlyNonMinusOneTargets()
        && testFieldHqReinforcementRunsBeforeExpiryClear()
        && testBombThenFieldHqOrderAndRawNonpositiveValuesArePreserved()
        && testTimedTurnProjectionDoesNotMutateItsInputSnapshot();
    if (!passed) return 1;
    std::cout << "[PASS] 6 LogicalTurnTimedBaseEffects test groups\n";
}
