#include "../../core/battle/battle_math.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <string>

using namespace hills_and_rivers::battle;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

bool testTrialCountMinimumAndIntegerDivision() {
    return expect(casualtyTrialCount({{0, 0, 0, 0, 0}}) == 5,
                  "empty five-slot sum still uses five trials")
        && expect(casualtyTrialCount({{4, 5, 6, 4, 5}}) == 5,
                  "sum 24 remains at the minimum")
        && expect(casualtyTrialCount({{5, 5, 5, 5, 5}}) == 5,
                  "sum 25 divides to five")
        && expect(casualtyTrialCount({{6, 6, 6, 6, 5}}) == 5,
                  "sum 29 truncates to five")
        && expect(casualtyTrialCount({{6, 6, 6, 6, 6}}) == 6,
                  "sum 30 advances to six trials")
        && expect(!casualtyTrialCount({{-1, 0, 0, 0, 0}}),
                  "negative soldier input is outside the modeled domain");
}

bool testSallyArmyContributionIsAnExplicitTemporaryBonus() {
    const std::array<std::int32_t, 5> slots{{10, 0, 0, 0, 0}};
    return expect(casualtyTrialCount(slots) == 5,
                  "without Sally contribution the slot sum remains ten")
        && expect(casualtyTrialCount(slots, 20) == 6,
                  "selected Sally army troops join the temporary sum")
        && expect(!casualtyTrialCount(slots, -1),
                  "negative temporary army bonus is rejected");
}

bool testParticipantCapAndInitialRating() {
    return expect(participantCap(20, 7) == 7,
                  "side participant cap cannot exceed the coalition total")
        && expect(participantCap(7, 20) == 7,
                  "side participant cap cannot exceed N")
        && expect(initialSideRating(7, 20, 125) == 875,
                  "initial rating is cap multiplied by supplied union parameter")
        && expect(initialSideRating(7, 20, -1) == std::nullopt,
                  "negative coefficient is outside the modeled domain");
}

bool testItemModifiersPreserveNativeOrder() {
    const auto withAll = applyItemRatingModifiers(40, 1, 1, 1);
    const auto noBattle = applyItemRatingModifiers(40, 0, 1, 1);
    const auto inactiveCounters = applyItemRatingModifiers(40, 0, -1, 0);

    return expect(withAll.has_value(), "valid modifier set produces ratings")
        && expect(withAll->offense == 420 && withAll->defense == 420,
                  "Battle adds 100 before Offense/Defense multiply by three")
        && expect(noBattle && noBattle->offense == 120 && noBattle->defense == 120,
                  "Offense/Defense multiply independently without Battle")
        && expect(inactiveCounters && inactiveCounters->offense == 40
                      && inactiveCounters->defense == 40,
                  "zero and negative effect counters are inactive");
}

bool testCasualtyPercentagesUseIntegerTruncation() {
    const CombatRatings attacker{80, 60};
    const CombatRatings defender{45, 70};
    const auto attackerLoss = attackerCasualtyChancePercent(attacker, defender);
    const auto defenderLoss = defenderCasualtyChancePercent(attacker, defender);

    return expect(attackerLoss == 42,
                  "attacker loss chance is floor(100*defender offense/(defender offense+attacker defense))")
        && expect(defenderLoss == 53,
                  "defender loss chance is floor(100*attacker offense/(attacker offense+defender defense))")
        && expect(casualtyChancePercent(1, 200) == 0,
                  "small positive probability truncates to zero percent")
        && expect(casualtyChancePercent(100, 0) == 100,
                  "zero opposing rating gives 100 percent")
        && expect(!casualtyChancePercent(0, 0),
                  "zero denominator is not assigned invented native behavior");
}

bool testNativeMtOutputMapping() {
    return expect(nativeRandomRollFromOutput(0x0000000FU, 100) == 0,
                  "low four engine-output bits are discarded")
        && expect(nativeRandomRollFromOutput(0x00000010U, 100) == 1,
                  "first bit above the discarded nibble becomes roll one")
        && expect(nativeRandomRollFromOutput(0x12345678U, 100) == 43,
                  "raw engine output maps through shift-four then modulo")
        && expect(nativeRandomRollFromOutput(0xFFFFFFFFU, 100) == 55,
                  "maximum engine output preserves native modulo result")
        && expect(nativeRandomRollFromOutput(0xFFFFFFFFU, 255) == 15,
                  "random helper uses caller's exact exclusive bound")
        && expect(nativeRandomRollFromOutput(0x12345678U, 0) == 0,
                  "nonpositive bounds return zero");
}

bool testOrderedAttackerThenDefenderTrialSlices() {
    // These are injected raw MT engine outputs, not a claimed native seed.
    // DamageCalculate consumes the attacker N-trial loop before the defender.
    const std::array<std::uint32_t, 10> orderedOutputs{{
        0x00000010U, 0x00000020U, 0x00000030U, 0x00000040U, 0x00000050U,
        0x00000100U, 0x00000200U, 0x00000300U, 0x00000400U, 0x00000500U
    }};

    const auto attackerHits = countCasualtyHits(
        orderedOutputs.data(), 5, 100, 40);
    const auto defenderHits = countCasualtyHits(
        orderedOutputs.data() + 5, 5, 100, 50);

    return expect(attackerHits == 5,
                  "first N supplied engine outputs feed the attacker loop")
        && expect(defenderHits == 3,
                  "following N supplied engine outputs feed the defender loop")
        && expect(countCasualtyHits(nullptr, 0, 100, 100) == 0,
                  "an empty trial slice has no casualties");
}

bool testProportionalAllyAndAnchorLossShares() {
    const auto allyOne = proportionalLossShare(15, 31, 100);
    const auto allyTwo = proportionalLossShare(25, 31, 100);
    const auto anchor = anchorLossRemainder(
        31, allyOne.value_or(0) + allyTwo.value_or(0), 60);
    const auto cappedAlly = proportionalLossShare(3, 80, 10);
    const auto cappedAnchor = anchorLossRemainder(50, 30, 10);

    return expect(allyOne == 4 && allyTwo == 7,
                  "each union partner receives its own truncated proportional share")
        && expect(anchor == 20,
                  "anchor receives the unassigned remainder")
        && expect(cappedAlly == 3,
                  "partner loss cannot exceed its available soldiers")
        && expect(cappedAnchor == 10,
                  "anchor loss cannot exceed its available soldiers")
        && expect(!proportionalLossShare(10, 5, 0),
                  "zero coalition total is rejected rather than divided");
}

} // namespace

int main() {
    const bool passed =
        testTrialCountMinimumAndIntegerDivision()
        && testSallyArmyContributionIsAnExplicitTemporaryBonus()
        && testParticipantCapAndInitialRating()
        && testItemModifiersPreserveNativeOrder()
        && testCasualtyPercentagesUseIntegerTruncation()
        && testNativeMtOutputMapping()
        && testOrderedAttackerThenDefenderTrialSlices()
        && testProportionalAllyAndAnchorLossShares();

    if (!passed) return 1;
    std::cout << "[PASS] 8 battle math tests\n";
    return 0;
}
