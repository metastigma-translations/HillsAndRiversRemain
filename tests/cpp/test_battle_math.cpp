#include "../../core/battle/battle_math.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <limits>
#include <random>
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

bool testCalcTimePointUsesNativeBaseCountAndThresholds() {
    return calcTimePointFromNativeInputs(0, 0) == 10
        && calcTimePointFromNativeInputs(14970, 0) == 2
        && calcTimePointFromNativeInputs(15000, 0) == 1
        && calcTimePointFromNativeInputs(20999, 60) == 10
        && calcTimePointFromNativeInputs(21000, 60) == 9
        && calcTimePointFromNativeInputs(60000, 100) == 8
        && calcTimePointFromNativeInputs(2147483647, 0) == 1
        && calcTimePointFromNativeInputs(-2147483647 - 1, 0) == 10
        && !calcTimePointFromNativeInputs(0, -1).has_value()
        && !calcTimePointFromNativeInputs(0, 101).has_value();
}

bool testNativeResultTimePartsMatchNativeDisplayFields() {
    const auto atZero = projectNativeResultTimeParts(0);
    const auto beforeFirstSecond = projectNativeResultTimeParts(29);
    const auto atOneSecond = projectNativeResultTimeParts(30);
    const auto atFiftyNineSeconds = projectNativeResultTimeParts(1799);
    const auto atOneMinute = projectNativeResultTimeParts(1800);
    const auto atOneMinuteFiftyNine = projectNativeResultTimeParts(3599);
    const auto atTwoMinutes = projectNativeResultTimeParts(3600);
    const auto atFiftyNineMinutesFiftyNine = projectNativeResultTimeParts(107999);
    const auto atHourRollover = projectNativeResultTimeParts(108000);
    const auto negativeSecond = projectNativeResultTimeParts(-30);
    const auto negativeMinute = projectNativeResultTimeParts(-1800);

    return expect(atZero.minutes == 0 && atZero.seconds == 0,
                  "zero raw time produces 00:00 numeric components")
        && expect(beforeFirstSecond.minutes == 0 && beforeFirstSecond.seconds == 0,
                  "29 raw units remain below the first displayed second")
        && expect(atOneSecond.minutes == 0 && atOneSecond.seconds == 1,
                  "30 raw units produce one displayed second")
        && expect(atFiftyNineSeconds.minutes == 0 && atFiftyNineSeconds.seconds == 59,
                  "the seconds component is reduced modulo sixty")
        && expect(atOneMinute.minutes == 1 && atOneMinute.seconds == 0,
                  "1800 raw units produce one minute")
        && expect(atOneMinuteFiftyNine.minutes == 1 && atOneMinuteFiftyNine.seconds == 59,
                  "minute and second components are calculated independently")
        && expect(atTwoMinutes.minutes == 2 && atTwoMinutes.seconds == 0,
                  "3600 raw units produce two minutes")
        && expect(atFiftyNineMinutesFiftyNine.minutes == 59
                      && atFiftyNineMinutesFiftyNine.seconds == 59,
                  "the display components approach the hour boundary")
        && expect(atHourRollover.minutes == 0 && atHourRollover.seconds == 0,
                  "the native mm:ss display wraps after sixty minutes")
        && expect(negativeSecond.minutes == 0 && negativeSecond.seconds == -1
                      && negativeMinute.minutes == -1 && negativeMinute.seconds == 0,
                  "negative raw input preserves signed truncation-toward-zero remainders");
}

bool testNativeResultPointTierBoundariesAndSignedDivision() {
    const auto atOne = projectNativeResultPoints(1, 0);
    const auto atFive = projectNativeResultPoints(5, 0);
    const auto atSix = projectNativeResultPoints(6, 0);
    const auto atTen = projectNativeResultPoints(10, 0);
    const auto atEleven = projectNativeResultPoints(11, 0);
    const auto atFifteen = projectNativeResultPoints(15, 0);
    const auto atSixteen = projectNativeResultPoints(16, 0);
    const auto atTwenty = projectNativeResultPoints(20, 0);
    const auto atTwentyOne = projectNativeResultPoints(21, 0);
    const auto combined = projectNativeResultPoints(8, 5);

    return expect(atOne.resultTier == 3 && atFive.resultTier == 3,
                  "totals 1 and 5 map to native tier 3")
        && expect(atSix.resultTier == 2 && atTen.resultTier == 2,
                  "totals 6 and 10 cross to native tier 2")
        && expect(atEleven.resultTier == 1 && atFifteen.resultTier == 1,
                  "totals 11 and 15 map to native tier 1")
        && expect(atSixteen.resultTier == 0 && atTwenty.resultTier == 0,
                  "totals 16 and 20 map to native tier 0")
        && expect(atTwentyOne.resultTier == -1,
                  "native result tier has no lower clamp")
        && expect(projectNativeResultPoints(0, 0).resultTier == 3,
                  "native signed division truncates -1/5 to zero, not floor")
        && expect(projectNativeResultPoints(-4, 0).resultTier == 4,
                  "negative totals preserve signed truncation toward zero")
        && expect(combined.timePoint == 8 && combined.soldierPoint == 5
                      && combined.combinedTotal == 13 && combined.resultTier == 1,
                  "native projection retains both source points, wrapped sum and tier");
}

bool testNativeResultPointProjectionUsesArm32Wraparound() {
    const auto additionWrap = projectNativeResultPoints(
        std::numeric_limits<std::int32_t>::max(), 1);
    const auto subtractionWrap = projectNativeResultPoints(
        std::numeric_limits<std::int32_t>::min(), 0);

    const std::int32_t expectedTier =
        3 - (std::numeric_limits<std::int32_t>::max() / 5);
    return expect(additionWrap.combinedTotal ==
                      std::numeric_limits<std::int32_t>::min(),
                  "native ADD wraps INT_MAX + 1 to INT_MIN")
        && expect(additionWrap.resultTier == expectedTier,
                  "native subtract-one wraps INT_MIN - 1 before signed division")
        && expect(subtractionWrap.combinedTotal ==
                      std::numeric_limits<std::int32_t>::min()
                      && subtractionWrap.resultTier == expectedTier,
                  "INT_MIN total follows the same wrapped subtract-one path");
}

bool testCalcSoldierPointMatchesNativeFormula() {
    return expect(calcSoldierPointFromCounters({{17, 24}}) == 3,
                  "native 40*17 / (10*24) truncates to 2, then adds one")
        && expect(calcSoldierPointFromCounters({{10, 10}}) == 5,
                  "ordinary ratio preserves integer division")
        && expect(calcSoldierPointFromCounters({{10, 0}}) == 10,
                  "denominator values below ten are replaced by ten before division")
        && expect(calcSoldierPointFromCounters({{0, 99}}) == 1,
                  "zero numerator still receives the native +1 point")
        && expect(calcSoldierPointFromCounters({{99999, 0}}) == 10,
                  "native result score clamps only its upper bound to ten")
        && expect(calcSoldierPointFromCounters({{-10, 10}}) == -3,
                  "native result score does not lower-clamp negative values");
}

bool testCalcSoldierPointPreservesArm32ProductWrap() {
    return expect(calcSoldierPointFromCounters({{0x40000000, 1}}) == 1,
                  "40*numerator wraps to zero in the native 32-bit shifts/add")
        && expect(calcSoldierPointFromCounters({{10, 0x40000000}}) == 10,
                  "10*denominator wraps to INT_MIN and takes the native <=9 fallback")
        && expect(calcSoldierPointFromCounters({{10, 2147483647}}) == 10,
                  "largest positive denominator wraps before the signed threshold check");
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

bool testGetUpParamTablesPreserveBothNativeSlices() {
    const GetUpParamTable expectedArmv7{{
        50, 0, 0,
        50, 50, 0,
        50, 0, 100,
        50, 0, 0,
        50, 0, 0,
        50, 0, 0,
        50, 0, 0,
        50, 0, 0
    }};
    const GetUpParamTable expectedArmv6{{
        50, 0, 0,
        50, 50, 0,
        50, 0, 100,
        50, 0, 0,
        50, 0, 0,
        50, 0, 0,
        50, 0, 0,
        50, 0, 0
    }};

    return expect(kGetUpParamArmv7 == expectedArmv7,
                  "ARMv7 GetUpParam table matches the original Mach-O bytes")
        && expect(kGetUpParamArmv6 == expectedArmv6,
                  "ARMv6 GetUpParam table matches the original Mach-O bytes")
        && expect(kGetUpParamArmv7 == kGetUpParamArmv6,
                  "the two slice pointers resolve to byte-identical coefficient tables")
        && expect(getUpParamTable(NativeBattleSlice::armv7) == &kGetUpParamArmv7,
                  "ARMv7 keeps its independently addressed table profile")
        && expect(getUpParamTable(NativeBattleSlice::armv6) == &kGetUpParamArmv6,
                  "ARMv6 keeps its independently addressed table profile");
}

bool testGetUpParamAggregatesOwnedBaseTypesAndSelectors() {
    BaseTypeOwnerRecords bases{};
    bases[0] = {0, 2};
    bases[1] = {4, 2};
    bases[2] = {1, 2};
    bases[3] = {2, 2};
    bases[4] = {7, 2};
    bases[5] = {0, 1};
    bases[6] = {-1, 2}; // Empty record is ignored.

    const auto armv7Selector1 =
        getUpParamForState(NativeBattleSlice::armv7, 2, 1, bases);
    const auto armv6Selector1 =
        getUpParamForState(NativeBattleSlice::armv6, 2, 1, bases);
    const auto armv7Selector0 =
        getUpParamForState(NativeBattleSlice::armv7, 2, 0, bases);
    const auto armv6Selector0 =
        getUpParamForState(NativeBattleSlice::armv6, 2, 0, bases);
    const auto armv7Selector2 =
        getUpParamForState(NativeBattleSlice::armv7, 2, 2, bases);
    const auto armv6Selector2 =
        getUpParamForState(NativeBattleSlice::armv6, 2, 2, bases);
    const auto anotherOwner =
        getUpParamForState(NativeBattleSlice::armv7, 1, 1, bases);

    return expect(armv7Selector1 == 150,
                  "ARMv7 selector 1 starts at 100 and adds the type-1 coefficient 50")
        && expect(armv6Selector1 == 150,
                  "ARMv6 selector 1 starts at 100 and adds type 1's 50")
        && expect(armv7Selector0 == 250,
                  "selector 0 sums five owned-base first-column values of 50")
        && expect(armv6Selector0 == 250,
                  "selector 0 sums ARMv6 first-column values for five owned bases")
        && expect(armv7Selector2 == 200 && armv6Selector2 == 200,
                  "selector 2 uses the third column and nonzero base 100")
        && expect(anotherOwner == 100,
                  "only bases owned by the requested state contribute; both slices share the same coefficients");
}

bool testGetSolPowMatchesNativeFormulaAndNeutralBranch() {
    BaseTypeOwnerRecords oneTypeOneBase{};
    oneTypeOneBase[0] = {1, 0};

    const auto armv7 = getSolPowForState(
        NativeBattleSlice::armv7, 10, 0, oneTypeOneBase);
    const auto armv6 = getSolPowForState(
        NativeBattleSlice::armv6, 10, 0, oneTypeOneBase);
    const auto negative = getSolPowForState(
        NativeBattleSlice::armv7, -5, 0, oneTypeOneBase);

    BaseTypeOwnerRecords twoTypeOneBases = oneTypeOneBase;
    twoTypeOneBases[1] = {1, 0};
    const auto increased = getSolPowForState(
        NativeBattleSlice::armv7, 10, 0, twoTypeOneBases);
    const auto neutral = getSolPowForState(
        NativeBattleSlice::armv7, -17, -1, oneTypeOneBase);
    const auto invalidState = getSolPowForState(
        NativeBattleSlice::armv7, 10, 4, oneTypeOneBase);

    return expect(armv7 == 12 && armv6 == 12,
                  "one owned type-1 base gives u=150, coefficient=60 and GetSolPow(10)=12 in both slices")
        && expect(negative == -6,
                  "GetSolPow keeps signed multiplication and division truncation toward zero")
        && expect(increased == 13,
                  "two owned type-1 bases give u=200 and coefficient truncates to 66 before scaling")
        && expect(neutral == -17,
                  "GetSolPow(state=-1) returns the neutral soldier count without scaling")
        && expect(invalidState == 0,
                  "invalid faction state follows native GetUpParam zero-return behavior");
}

bool testGetUpParamRejectsUnboundedNativeInputsSafely() {
    BaseTypeOwnerRecords bases{};
    bases[0] = {8, 2};
    const auto invalidType =
        getUpParamForState(NativeBattleSlice::armv7, 2, 1, bases);
    const auto otherOwnerIgnored =
        getUpParamForState(NativeBattleSlice::armv7, 1, 1, bases);

    BaseTypeOwnerRecords negativeType{};
    negativeType[0] = {-2, 2};

    return expect(!invalidType,
                  "a scripted matching base type beyond extracted row 7 is rejected")
        && expect(otherOwnerIgnored == 100,
                  "an out-of-range type owned by another state is not indexed")
        && expect(!getUpParamForState(
                      NativeBattleSlice::armv7, 4, 1, bases),
                  "state indices outside 0..3 are rejected")
        && expect(!getUpParamForState(
                      NativeBattleSlice::armv7, 2, 3, bases),
                  "selectors outside the extracted three-column table are rejected")
        && expect(!getUpParamForState(
                      NativeBattleSlice::armv7, 2, 1, negativeType),
                  "invalid negative non-empty type indices are rejected")
        && expect(!getUpParamForState(
                      static_cast<NativeBattleSlice>(255), 2, 1, bases),
                  "unknown original-slice profile is rejected");
}


bool testGetUnionParamNativePartnerGatesAndAverage() {
    BaseTypeOwnerRecords bases{};
    // Owned type-1 bases add 50 for selector 1 in both original slices.
    bases[0] = {0, 0};
    bases[1] = {4, 0}; // State 0 => 100.
    bases[2] = {1, 1};
    bases[3] = {2, 1}; // State 1 => 150.
    bases[4] = {2, 2}; // State 2 is a different team and must be excluded.
    bases[5] = {4, 3}; // State 3 => 100.

    UnionParamContext context{};
    context.enteredStateMask = 0x0F;
    context.states = {{
        {7, false}, // Anchor state 0.
        {7, false}, // Partner 1: same team and eligible.
        {8, false}, // Partner 2: different team.
        {7, false}  // Partner 3: same team and eligible.
    }};
    context.baseSoldiers = {{40, 20, 90, 10}};

    const auto armv7 = getUnionParamForState(
        NativeBattleSlice::armv7, 42, 0, 1, bases, context);
    const auto armv6 = getUnionParamForState(
        NativeBattleSlice::armv6, 42, 0, 1, bases, context);
    if (!expect(armv7 == 116,
                "ARMv7 averages anchor 100, partner 1 value 150 and partner 3 value 100") ||
        !expect(armv6 == 116,
                "ARMv6 uses the same native coefficient average")) {
        return false;
    }

    // Each native exclusion gate must independently remove a partner.
    UnionParamContext excluded = context;
    excluded.enteredStateMask &= ~(std::uint32_t{1} << 1);
    const auto notEntered = getUnionParamForState(
        NativeBattleSlice::armv7, 42, 0, 1, bases, excluded);
    if (!expect(notEntered == 100,
                "missing entered-state bit excludes partner 1")) {
        return false;
    }

    excluded = context;
    excluded.states[3].ruined = true;
    const auto ruined = getUnionParamForState(
        NativeBattleSlice::armv7, 42, 0, 1, bases, excluded);
    if (!expect(ruined == 125,
                "ruined-state flag excludes partner 3")) {
        return false;
    }

    excluded = context;
    excluded.baseSoldiers[1] = 0;
    const auto noSoldiers = getUnionParamForState(
        NativeBattleSlice::armv7, 42, 0, 1, bases, excluded);
    if (!expect(noSoldiers == 100,
                "zero soldier count at the selected base excludes partner 1")) {
        return false;
    }

    excluded = context;
    excluded.states[1].teamIndex = 99;
    const auto notUnion = getUnionParamForState(
        NativeBattleSlice::armv7, 42, 0, 1, bases, excluded);
    if (!expect(notUnion == 100,
                "team-index mismatch excludes partner 1")) {
        return false;
    }

    excluded = context;
    excluded.enteredStateMask = 0;
    const auto noneEntered = getUnionParamForState(
        NativeBattleSlice::armv7, 42, 0, 1, bases, excluded);
    if (!expect(noneEntered == 100,
                "anchor value is returned unchanged when no partners qualify")) {
        return false;
    }

    // The anchor is not itself counted as a partner: IsUnion(state,state)
    // is false, and the divisor begins at exactly one.
    excluded = context;
    excluded.enteredStateMask = 0x01;
    const auto selfOnly = getUnionParamForState(
        NativeBattleSlice::armv7, 42, 0, 1, bases, excluded);
    return expect(selfOnly == 100,
                  "self bit does not duplicate the anchor in the average");
}

bool testGetUnionParamNativeNeutralAndInvalidInputs() {
    BaseTypeOwnerRecords bases{};
    UnionParamContext context{};
    context.enteredStateMask = 0x0F;
    context.states = {{{1, false}, {1, false}, {1, false}, {1, false}}};
    context.baseSoldiers = {{10, 10, 10, 10}};

    return expect(getUnionParamForState(
                      NativeBattleSlice::armv7, 0, -1, 99, bases, context) == 100,
                  "neutral anchor returns 100 before validating selector or base")
        && expect(getUnionParamForState(
                      NativeBattleSlice::armv7, 0, -2, 1, bases, context) == 0,
                  "native state index below -1 returns zero")
        && expect(getUnionParamForState(
                      NativeBattleSlice::armv7, 0, 4, 1, bases, context) == 0,
                  "native state index above 3 returns zero")
        && expect(!getUnionParamForState(
                      NativeBattleSlice::armv7, -1, 0, 1, bases, context),
                  "portable helper rejects an invalid non-neutral base index")
        && expect(!getUnionParamForState(
                      NativeBattleSlice::armv7, 100, 0, 1, bases, context),
                  "portable helper rejects a base index outside 0..99")
        && expect(!getUnionParamForState(
                      NativeBattleSlice::armv7, 0, 0, 3, bases, context),
                  "portable helper rejects selector outside extracted table");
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

bool testMt19937Seed5489GoldenOutputSequence() {
    // Canonical MT19937 reference seed. This is a deterministic engine test,
    // not a claim that the original game was observed using seed 5489.
    const std::array<std::uint32_t, 10> expectedRaw{{
        3499211612U, 581869302U, 3890346734U, 3586334585U, 545404204U,
        4161255391U, 3922919429U, 949333985U, 2715962298U, 1323567403U
    }};

    std::mt19937 rawEngine(5489U);
    for (std::size_t i = 0; i < expectedRaw.size(); ++i) {
        if (!expect(rawEngine() == expectedRaw[i],
                    "seed 5489 produces the canonical MT19937 raw output")) {
            return false;
        }
    }

    // The native wrapper discards the low four bits before modulo reduction.
    const std::array<std::int32_t, 4> bounds{{100, 255, 255, 255}};
    const std::array<std::int32_t, 4> expectedMapped{{25, 6, 90, 146}};
    std::mt19937 mappedEngine(5489U);
    for (std::size_t i = 0; i < bounds.size(); ++i) {
        if (!expect(nativeRandomValue(mappedEngine, bounds[i]) == expectedMapped[i],
                    "seeded MT output follows the native shift-four modulo mapping")) {
            return false;
        }
    }
    return true;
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


bool testRandomNonpositiveBoundDoesNotAdvanceAndCertainTrialsConsumeNDraws() {
    std::mt19937 noDrawEngine(5489u);
    std::mt19937 untouchedEngine(5489u);

    if (!expect(nativeRandomValue(noDrawEngine, 0) == 0 &&
                    nativeRandomValue(noDrawEngine, -1) == 0,
                "nonpositive Random bounds return zero")) {
        return false;
    }
    if (!expect(noDrawEngine() == untouchedEngine(),
                "nonpositive Random bounds do not consume MT outputs")) {
        return false;
    }

    std::mt19937 certainEngine(5489u);
    std::mt19937 referenceEngine(5489u);
    std::int32_t losses = -1;
    if (!expect(tryRollCasualties(certainEngine, 5, 100, losses),
                "100-percent casualty trials are valid")) {
        return false;
    }
    if (!expect(losses == 5,
                "100-percent chance records every trial as a casualty")) {
        return false;
    }
    for (int i = 0; i < 5; ++i) {
        (void)referenceEngine();
    }
    return expect(certainEngine() == referenceEngine(),
                  "100-percent trials still consume exactly N MT outputs");
}

bool testSeededMtEngineAndTwoLoopDrawConsumption() {
    std::mt19937 engine(5489u);
    BattleTrialCasualties casualties{};

    if (!expect(tryRollBattleTrials(engine, 5, 40, 60, casualties),
                "seeded MT engine battle trials are accepted")) {
        return false;
    }

    if (!expect(casualties.side0 == 3 && casualties.side1 == 1,
                "side 0 consumes first five outputs and side 1 consumes next five")) {
        return false;
    }

    if (!expect(nativeRandomValue(engine, 100) == 2,
                "exactly ten MT outputs were consumed by two N=5 loops")) {
        return false;
    }

    std::mt19937 zeroChanceEngine(5489u);
    std::int32_t zeroLosses = -1;
    if (!expect(tryRollCasualties(zeroChanceEngine, 5, 0, zeroLosses),
                "zero-chance trials are valid")) {
        return false;
    }
    return expect(zeroLosses == 0 &&
                      nativeRandomValue(zeroChanceEngine, 100) == 61,
                  "zero-percent trials still consume all five engine outputs");
}

bool testCasualtyLossPartnerSelectionUsesEnteredMaskAndIsUnion() {
    const std::array<std::int32_t, 4> teamIndices{{7, 7, 9, 7}};

    const auto oneEnteredPartner =
        resolveCasualtyLossPartnerSelection(0, 0x02U, teamIndices);
    if (!expect(oneEnteredPartner.has_value(),
                "valid faction anchor resolves casualty partner sets")) {
        return false;
    }
    if (!expect(oneEnteredPartner->coalitionMembers ==
                    std::array<bool, 4>{{false, true, false, true}},
                "side total includes every direct same-team partner")) {
        return false;
    }
    if (!expect(oneEnteredPartner->eligiblePartnerLosses ==
                    std::array<bool, 4>{{false, true, false, false}},
                "only the same-team partner with an entered bit receives a loss share")) {
        return false;
    }

    const auto bothEnteredPartners =
        resolveCasualtyLossPartnerSelection(0, 0x0AU, teamIndices);
    if (!expect(bothEnteredPartners &&
                    bothEnteredPartners->eligiblePartnerLosses ==
                        std::array<bool, 4>{{false, true, false, true}},
                "entered mask bits 1 and 3 select both same-team partners")) {
        return false;
    }

    const auto neutral =
        resolveCasualtyLossPartnerSelection(-1, 0x0FU, teamIndices);
    if (!expect(neutral &&
                    neutral->coalitionMembers ==
                        std::array<bool, 4>{{false, false, false, false}} &&
                    neutral->eligiblePartnerLosses ==
                        std::array<bool, 4>{{false, false, false, false}},
                "neutral anchor uses no faction partner slots")) {
        return false;
    }

    return expect(!resolveCasualtyLossPartnerSelection(-2, 0, teamIndices) &&
                      !resolveCasualtyLossPartnerSelection(4, 0, teamIndices),
                  "invalid anchor indices are rejected safely");
}
bool testStatefulCoalitionLossesUpdateBothSlotsAndDispatch() {
    BattleLossState state{};
    state.soldiers = {{50, 30, 20, 5, 0}};
    state.dispatchPool = {{80, 45, 25, 9}};
    state.pendingSend = {{9, 7, 3, 0}};

    CoalitionLossRules rules{};
    rules.anchorSlot = 0;
    rules.sideTotal = 100;
    rules.coalitionMembers = {{false, true, true, false}};
    rules.eligiblePartnerLosses = {{false, true, true, false}};

    CoalitionLossResult result{};
    if (!expect(tryApplyCoalitionLosses(state, 31, rules, result),
                "valid stateful coalition fixture is accepted")) {
        return false;
    }

    return expect(result.partnerLosses == 15 && result.anchorLosses == 16 &&
                      result.unappliedLosses == 0,
                  "partner floors 9 and 6; anchor receives remainder 16")
        && expect(state.soldiers == std::array<std::int32_t, 5>{{34, 21, 14, 5, 0}},
                  "soldier slots reflect the actual assigned losses")
        && expect(state.dispatchPool == std::array<std::int32_t, 4>{{64, 36, 19, 9}},
                  "matching dispatch pools are debited by the same amounts");
}

bool testMinimumOneSafeguardAndNeutralLossSlot() {
    BattleLossState state{};
    state.soldiers = {{1, 99, 0, 0, 0}};
    state.dispatchPool = {{8, 120, 0, 0}};
    state.pendingSend = {{6, 0, 0, 0}};

    CoalitionLossRules rules{};
    rules.anchorSlot = 0;
    rules.sideTotal = 100;
    rules.coalitionMembers = {{false, true, false, false}};
    rules.eligiblePartnerLosses = {{false, true, false, false}};

    CoalitionLossResult result{};
    if (!expect(tryApplyCoalitionLosses(state, 50, rules, result),
                "minimum-one fixture is accepted")) {
        return false;
    }
    if (!expect(result.anchorRestoredToOne && state.soldiers[0] == 1 &&
                    state.soldiers[1] == 50 && state.dispatchPool[0] == 7 &&
                    state.dispatchPool[1] == 71,
                "native fallback restores one anchor soldier and sets pending + 1")) {
        return false;
    }

    BattleLossState neutral{};
    neutral.soldiers[4] = 13;
    neutral.dispatchPool = {{4, 5, 6, 7}};
    CoalitionLossRules neutralRules{};
    neutralRules.anchorSlot = 4;
    neutralRules.sideTotal = 13;

    CoalitionLossResult neutralResult{};
    return expect(tryApplyCoalitionLosses(neutral, 20, neutralRules, neutralResult),
                  "neutral side can use the fifth soldier slot")
        && expect(neutral.soldiers[4] == 0 && neutralResult.anchorLosses == 13,
                  "neutral losses clamp at the available soldier count")
        && expect(neutral.dispatchPool == std::array<std::int32_t, 4>{{4, 5, 6, 7}},
                  "neutral slot has no faction dispatch-pool debit");
}

} // namespace

int main() {
    const bool passed =
        testCalcTimePointUsesNativeBaseCountAndThresholds()
        && testNativeResultPointTierBoundariesAndSignedDivision()
        && testNativeResultTimePartsMatchNativeDisplayFields()
        && testNativeResultPointProjectionUsesArm32Wraparound()
        && testCalcSoldierPointMatchesNativeFormula()
        && testCalcSoldierPointPreservesArm32ProductWrap()
        && testTrialCountMinimumAndIntegerDivision()
        && testSallyArmyContributionIsAnExplicitTemporaryBonus()
        && testGetUpParamTablesPreserveBothNativeSlices()
        && testGetUpParamAggregatesOwnedBaseTypesAndSelectors()
        && testGetSolPowMatchesNativeFormulaAndNeutralBranch()
        && testGetUpParamRejectsUnboundedNativeInputsSafely()
        && testGetUnionParamNativePartnerGatesAndAverage()
        && testGetUnionParamNativeNeutralAndInvalidInputs()
        && testParticipantCapAndInitialRating()
        && testItemModifiersPreserveNativeOrder()
        && testCasualtyPercentagesUseIntegerTruncation()
        && testNativeMtOutputMapping()
        && testMt19937Seed5489GoldenOutputSequence()
        && testRandomNonpositiveBoundDoesNotAdvanceAndCertainTrialsConsumeNDraws()
        && testOrderedAttackerThenDefenderTrialSlices()
        && testProportionalAllyAndAnchorLossShares()
        && testCasualtyLossPartnerSelectionUsesEnteredMaskAndIsUnion()
        && testSeededMtEngineAndTwoLoopDrawConsumption()
        && testStatefulCoalitionLossesUpdateBothSlotsAndDispatch()
        && testMinimumOneSafeguardAndNeutralLossSlot();

    if (!passed) return 1;
    std::cout << "[PASS] 25 battle math tests\n";
    return 0;
}
