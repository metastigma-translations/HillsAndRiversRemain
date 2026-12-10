#include "../../core/game/game_turn_effect_timers.hpp"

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

bool testPositiveProcessPassCountersDecrementForAllStates() {
    game::GameTurnEffectTimerPassSnapshot snapshot{};
    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        for (std::size_t slot = 0; slot < 5; ++slot) {
            snapshot.stateEffectCounters[state][slot] =
                static_cast<std::int32_t>(state + slot + 1);
        }
    }

    const auto result = game::advanceGameTurnEffectTimers(snapshot);
    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        for (std::size_t slot = 0; slot < 5; ++slot) {
            if (!expect(result.next.stateEffectCounters[state][slot] ==
                            snapshot.stateEffectCounters[state][slot] - 1,
                        "positive process-pass timer decrements exactly once")) {
                return false;
            }
        }
    }
    return true;
}

bool testLogicalTurnAndUnusedCounterSlotsAreUntouched() {
    game::GameTurnEffectTimerPassSnapshot snapshot{};
    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        snapshot.stateEffectCounters[state][5] = 51;
        snapshot.stateEffectCounters[state][6] = 61;
        snapshot.stateEffectCounters[state][7] = 71; // Bomb: logical turns
        snapshot.stateEffectCounters[state][8] = 81; // Field HQ: logical turns
        snapshot.stateEffectCounters[state][9] = 91;
    }

    const auto result = game::advanceGameTurnEffectTimers(snapshot);
    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        for (std::size_t slot : {5u, 6u, 7u, 8u, 9u}) {
            if (!expect(result.next.stateEffectCounters[state][slot] ==
                            snapshot.stateEffectCounters[state][slot],
                        "logical-turn and unused STATE_DATA timer slots remain unchanged")) {
                return false;
            }
        }
    }
    return true;
}

bool testSpeedUpExpiryIsReportedOnlyOnOneToZeroTransition() {
    game::GameTurnEffectTimerPassSnapshot snapshot{};
    snapshot.stateEffectCounters[0][0] = 1;
    snapshot.stateEffectCounters[1][0] = 2;
    snapshot.stateEffectCounters[2][0] = 0;
    snapshot.stateEffectCounters[3][0] = -4;

    const auto result = game::advanceGameTurnEffectTimers(snapshot);
    return expect(result.speedUpExpired[0]
                      && !result.speedUpExpired[1]
                      && !result.speedUpExpired[2]
                      && !result.speedUpExpired[3],
                  "only the Speed-up counter that reaches zero requests army recalculation")
        && expect(result.next.stateEffectCounters[0][0] == 0
                      && result.next.stateEffectCounters[1][0] == 1
                      && result.next.stateEffectCounters[2][0] == 0
                      && result.next.stateEffectCounters[3][0] == -4,
                  "Speed-up values preserve exact positive-decrement semantics");
}

bool testShieldTimersScanAllOneHundredBaseRows() {
    game::GameTurnEffectTimerPassSnapshot snapshot{};
    snapshot.baseShieldDurations[0] = 1;
    snapshot.baseShieldDurations[17] = 3;
    snapshot.baseShieldDurations[50] = 0;
    snapshot.baseShieldDurations[99] = 1;

    const auto result = game::advanceGameTurnEffectTimers(snapshot);
    return expect(result.next.baseShieldDurations[0] == 0
                      && result.next.baseShieldDurations[17] == 2
                      && result.next.baseShieldDurations[50] == 0
                      && result.next.baseShieldDurations[99] == 0,
                  "positive BASE_DATA +0x30 values decrement across the entire table")
        && expect(result.expiredShieldCount == 2
                      && result.expiredShieldBaseIndices[0] == 0
                      && result.expiredShieldBaseIndices[1] == 99
                      && result.expiredShieldBaseIndices[2] == -1,
                  "Shield expiry reports exact base indices in ascending order");
}

bool testNonpositiveTimersRemainRawAndAreNotClamped() {
    game::GameTurnEffectTimerPassSnapshot snapshot{};
    snapshot.stateEffectCounters[0][0] = -7;
    snapshot.stateEffectCounters[1][4] = -1;
    snapshot.baseShieldDurations[10] = -9;
    snapshot.baseShieldDurations[11] = 0;

    const auto result = game::advanceGameTurnEffectTimers(snapshot);
    return expect(result.next.stateEffectCounters[0][0] == -7
                      && result.next.stateEffectCounters[1][4] == -1,
                  "nonpositive STATE_DATA timer words are preserved")
        && expect(result.next.baseShieldDurations[10] == -9
                      && result.next.baseShieldDurations[11] == 0
                      && result.expiredShieldCount == 0,
                  "nonpositive Shield words are preserved without false expiry");
}

bool testTimerPassDoesNotMutateItsInputSnapshot() {
    game::GameTurnEffectTimerPassSnapshot snapshot{};
    snapshot.stateEffectCounters[2][0] = 30;
    snapshot.stateEffectCounters[2][7] = 3;
    snapshot.baseShieldDurations[42] = 75;
    const auto original = snapshot;

    const auto result = game::advanceGameTurnEffectTimers(snapshot);
    return expect(snapshot.stateEffectCounters == original.stateEffectCounters
                      && snapshot.baseShieldDurations == original.baseShieldDurations,
                  "timer projection leaves caller-owned input untouched")
        && expect(result.next.stateEffectCounters[2][0] == 29
                      && result.next.stateEffectCounters[2][7] == 3
                      && result.next.baseShieldDurations[42] == 74,
                  "timer changes exist only in the staged output snapshot");
}

} // namespace

int main() {
    const bool passed =
        testPositiveProcessPassCountersDecrementForAllStates()
        && testLogicalTurnAndUnusedCounterSlotsAreUntouched()
        && testSpeedUpExpiryIsReportedOnlyOnOneToZeroTransition()
        && testShieldTimersScanAllOneHundredBaseRows()
        && testNonpositiveTimersRemainRawAndAreNotClamped()
        && testTimerPassDoesNotMutateItsInputSnapshot();

    if (!passed) return 1;
    std::cout << "[PASS] 6 GameTurnEffectTimerPass test groups\n";
}
