#include "../../core/simulation/battle_rules.hpp"

#include <array>
#include <iostream>
#include <random>
#include <string>

using namespace hills_and_rivers::simulation;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

bool testSampleCountAndParticipantCaps() {
    const std::array<std::int32_t, 5> empty{};
    const std::array<std::int32_t, 5> troops{{10, 20, 30, 40, 50}};
    std::int32_t samples = 0;
    std::int32_t cap = 0;

    return expect(tryCalculateTrialCount(empty, samples) && samples == 5,
                  "empty temporary slots still produce the native minimum N=5")
        && expect(tryCalculateTrialCount(troops, samples) && samples == 30,
                  "five temporary soldier slots sum to 150 and produce N=30")
        && expect(tryCalculateParticipantCap(30, 17, cap) && cap == 17,
                  "participant cap is min(N, coalition total)")
        && expect(tryCalculateParticipantCap(30, 80, cap) && cap == 30,
                  "large coalition is capped at N");
}

bool testCombatRatingsAndIntegerProbabilities() {
    CombatRating attacker{};
    CombatRating defender{};
    std::int32_t attackerLossChance = 0;
    std::int32_t defenderLossChance = 0;

    const CombatEffectCounters attackerEffects{1, 1, 0};
    const CombatEffectCounters defenderEffects{1, 0, 1};

    return expect(tryBuildCombatRating(31, 120, attackerEffects, attacker),
                  "attacker rating inputs are in the native value domain")
        && expect(attacker.offense == 11460 && attacker.defense == 3820,
                  "Battle adds 100 before Offense multiplies offense by three")
        && expect(tryBuildCombatRating(21, 110, defenderEffects, defender),
                  "defender rating inputs are in the native value domain")
        && expect(defender.offense == 2410 && defender.defense == 7230,
                  "Battle adds 100 before Defense multiplies defense by three")
        && expect(tryCalculateLossChancePercent(
                      defender.offense, attacker.defense, attackerLossChance)
                      && attackerLossChance == 38,
                  "attacker loss chance is integer floor(100*defender offense / sum)")
        && expect(tryCalculateLossChancePercent(
                      attacker.offense, defender.defense, defenderLossChance)
                      && defenderLossChance == 61,
                  "defender loss chance is integer floor(100*attacker offense / sum)")
        && expect(!tryCalculateLossChancePercent(0, 0, attackerLossChance),
                  "zero denominator is rejected instead of invoking undefined division");
}

bool testNativeRandomOutputMapping() {
    return expect(nativeRandomFromOutput(3499211612u, 100) == 25,
                  "first MT19937 output maps through shift-four then modulo 100")
        && expect(nativeRandomFromOutput(581869302u, 100) == 31,
                  "second MT19937 output preserves native modulo mapping")
        && expect(nativeRandomFromOutput(3890346734u, 100) == 70,
                  "third MT19937 output preserves native modulo mapping")
        && expect(nativeRandomFromOutput(3499211612u, 0) == 0,
                  "non-positive upper bound returns zero");
}

bool testFixedSeedDrawOrderAndConsumption() {
    std::mt19937 engine(5489u);
    BattleTrialResult result{};

    if (!expect(tryRollBattleTrials(engine, 5, 40, 60, result),
                "valid two-side battle trial sequence is accepted")) {
        return false;
    }

    return expect(result.side0Casualties == 3,
                  "side slot 0 consumes the first five MT outputs: three losses")
        && expect(result.side1Casualties == 1,
                  "side slot 1 consumes the next five MT outputs: one loss")
        && expect(nativeRandomValue(engine, 100) == 2,
                  "two sides consume exactly 2*N draws, leaving the eleventh output next");
}

bool testZeroChanceStillConsumesOneDrawPerTrial() {
    std::mt19937 engine(5489u);
    std::mt19937 reference(5489u);
    std::int32_t losses = -1;

    if (!expect(tryRollCasualties(engine, 5, 0, losses),
                "zero-percent trial sequence is valid")) {
        return false;
    }

    (void)reference();
    (void)reference();
    (void)reference();
    (void)reference();
    (void)reference();

    return expect(losses == 0, "zero-percent chance produces no losses")
        && expect(nativeRandomValue(engine, 100) == nativeRandomValue(reference, 100),
                  "zero-percent trials still consume all five native random draws");
}

bool testProportionalPartnerLossAndAnchorRemainder() {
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
                "valid coalition loss fixture is accepted")) {
        return false;
    }

    return expect(result.partnerLosses == 15 && result.anchorLosses == 16,
                  "partner floors are 9 and 6; the remaining 16 hit the anchor")
        && expect(result.unappliedLosses == 0 && !result.anchorRestoredToOne,
                  "all 31 requested losses are applied without the minimum-one fallback")
        && expect(state.soldiers == std::array<std::int32_t, 5>{{34, 21, 14, 5, 0}},
                  "soldier slots reflect proportional partner and anchor losses")
        && expect(state.dispatchPool == std::array<std::int32_t, 4>{{64, 36, 19, 9}},
                  "matching dispatch pools are debited by the same actual losses");
}

bool testNativeMinimumOneAnchorSafeguard() {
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

    return expect(result.partnerLosses == 49 && result.anchorLosses == 1,
                  "partner receives floor(99*50/100)=49 before anchor remainder")
        && expect(result.anchorRestoredToOne,
                  "one anchor soldier is restored while a coalition partner survives")
        && expect(state.soldiers[0] == 1 && state.soldiers[1] == 50,
                  "surviving coalition keeps the anchor slot at one")
        && expect(state.dispatchPool[0] == 7 && state.dispatchPool[1] == 71,
                  "restored anchor pool is overwritten with pending-send plus one");
}

bool testNeutralAnchorUsesDedicatedSoldierSlot() {
    BattleLossState state{};
    state.soldiers[4] = 13;
    state.dispatchPool = {{4, 5, 6, 7}};

    CoalitionLossRules rules{};
    rules.anchorSlot = kNeutralSoldierSlot;
    rules.sideTotal = 13;

    CoalitionLossResult result{};
    if (!expect(tryApplyCoalitionLosses(state, 20, rules, result),
                "neutral defender fixture is accepted")) {
        return false;
    }

    return expect(state.soldiers[4] == 0 && result.anchorLosses == 13,
                  "neutral casualties clamp the dedicated fifth soldier slot to zero")
        && expect(state.dispatchPool == std::array<std::int32_t, 4>{{4, 5, 6, 7}},
                  "neutral slot has no faction dispatch-pool debit");
}

bool testInvalidAllocationIsTransactional() {
    BattleLossState state{};
    state.soldiers = {{10, 20, 0, 0, 0}};
    state.dispatchPool = {{10, 20, 0, 0}};
    const BattleLossState before = state;

    CoalitionLossRules rules{};
    rules.anchorSlot = 0;
    rules.sideTotal = 999; // Deliberately inconsistent with slots 0 and 1.
    rules.coalitionMembers = {{false, true, false, false}};
    rules.eligiblePartnerLosses = {{false, true, false, false}};

    CoalitionLossResult result{};
    return expect(!tryApplyCoalitionLosses(state, 5, rules, result),
                  "mismatched coalition total is rejected")
        && expect(state.soldiers == before.soldiers &&
                      state.dispatchPool == before.dispatchPool,
                  "rejected allocation leaves all input state unchanged");
}

} // namespace

int main() {
    const bool passed =
        testSampleCountAndParticipantCaps()
        && testCombatRatingsAndIntegerProbabilities()
        && testNativeRandomOutputMapping()
        && testFixedSeedDrawOrderAndConsumption()
        && testZeroChanceStillConsumesOneDrawPerTrial()
        && testProportionalPartnerLossAndAnchorRemainder()
        && testNativeMinimumOneAnchorSafeguard()
        && testNeutralAnchorUsesDedicatedSoldierSlot()
        && testInvalidAllocationIsTransactional();

    if (!passed) {
        return 1;
    }
    std::cout << "[PASS] 9 native battle-rule golden tests\n";
    return 0;
}
