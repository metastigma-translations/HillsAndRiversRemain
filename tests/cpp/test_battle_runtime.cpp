#include "../../core/game/battle_runtime.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string>
#include <utility>

using namespace hills_and_rivers;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

game::MapRouteRuntime makeRuntimeWithOccupiedBase() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 1;
    map.bases[0].ownerStateIndex = 0;
    return game::MapRouteRuntime(std::move(map), 0);
}

bool seedTeams(game::MapRouteRuntime& runtime,
               const std::array<std::int32_t, game::kStateCount>& teams) {
    for (std::size_t state = 0; state < teams.size(); ++state) {
        if (!runtime.stateDataRuntime().setTeamIndex(
                static_cast<std::int32_t>(state), teams[state])) {
            return false;
        }
    }
    return true;
}

bool testEnteredSameTeamPartnerReceivesShareButAlliesSetSideTotal() {
    auto runtime = makeRuntimeWithOccupiedBase();
    if (!expect(seedTeams(runtime, {{7, 7, 9, 7}}),
                "all faction team indices can be seeded explicitly")) return false;

    constexpr std::array<std::int32_t, 5> soldiers{{50, 30, 20, 5, 0}};
    constexpr std::array<std::int32_t, 4> dispatch{{80, 45, 25, 9}};
    constexpr std::array<std::int32_t, 4> pending{{9, 7, 3, 0}};
    for (std::size_t slot = 0; slot < soldiers.size(); ++slot) {
        if (!runtime.setBaseSoldierSlot(
                0, static_cast<std::int32_t>(slot), soldiers[slot])) return false;
    }
    for (std::size_t state = 0; state < dispatch.size(); ++state) {
        const auto index = static_cast<std::int32_t>(state);
        if (!runtime.setBaseDispatchPool(0, index, dispatch[state]) ||
            !runtime.setPendingBaseSendAmount(0, index, pending[state])) return false;
    }

    const auto applied = game::applyBattleCasualtiesAtBase(
        runtime, 0, 0, 0x02U, 31);
    if (!expect(applied.status ==
                    game::BattleCasualtyApplicationStatus::success,
                "native coalition casualty application accepts a valid base/side")) {
        return false;
    }

    return expect(applied.sideTotal == 85,
                  "non-entered same-team state contributes to side total")
        && expect(applied.partnerSelection.coalitionMembers ==
                      std::array<bool, 4>{{false, true, false, true}},
                  "coalition membership includes both same-team partners")
        && expect(applied.partnerSelection.eligiblePartnerLosses ==
                      std::array<bool, 4>{{false, true, false, false}},
                  "entered-state mask limits only the loss-sharing set")
        && expect(applied.losses.partnerLosses == 10 &&
                      applied.losses.anchorLosses == 21 &&
                      applied.losses.unappliedLosses == 0,
                  "losses use the exact side-total denominator and anchor remainder")
        && expect(runtime.baseSoldierSlot(0, 0) == 29 &&
                      runtime.baseSoldierSlot(0, 1) == 20 &&
                      runtime.baseSoldierSlot(0, 2) == 20 &&
                      runtime.baseSoldierSlot(0, 3) == 5,
                  "only the anchor and entered same-team partner soldier slots change")
        && expect(runtime.baseDispatchPool(0, 0) == 59 &&
                      runtime.baseDispatchPool(0, 1) == 35 &&
                      runtime.baseDispatchPool(0, 2) == 25 &&
                      runtime.baseDispatchPool(0, 3) == 9,
                  "matching faction dispatch pools receive identical loss debits")
        && expect(runtime.pendingBaseSendAmount(0, 0) == 9 &&
                      runtime.pendingBaseSendAmount(0, 1) == 7 &&
                      runtime.pendingBaseSendAmount(0, 2) == 3 &&
                      runtime.pendingBaseSendAmount(0, 3) == 0,
                  "pending-send values remain unchanged");
}

bool testMinimumOneFallbackUsesPendingSendPlusOne() {
    auto runtime = makeRuntimeWithOccupiedBase();
    if (!expect(seedTeams(runtime, {{3, 3, 8, 9}}),
                "minimum-one fixture team indices are known")) return false;

    const std::array<std::int32_t, 5> soldiers{{1, 99, 0, 0, 0}};
    for (std::size_t slot = 0; slot < soldiers.size(); ++slot) {
        if (!runtime.setBaseSoldierSlot(
                0, static_cast<std::int32_t>(slot), soldiers[slot])) return false;
    }
    if (!runtime.setBaseDispatchPool(0, 0, 8) ||
        !runtime.setBaseDispatchPool(0, 1, 120) ||
        !runtime.setPendingBaseSendAmount(0, 0, 6)) return false;

    const auto applied = game::applyBattleCasualtiesAtBase(
        runtime, 0, 0, 0x02U, 50);
    return expect(applied && applied.losses.anchorRestoredToOne,
                  "native minimum-one fallback is surfaced in the runtime result")
        && expect(runtime.baseSoldierSlot(0, 0) == 1 &&
                      runtime.baseSoldierSlot(0, 1) == 50,
                  "anchor returns to one while its coalition partner keeps its loss")
        && expect(runtime.baseDispatchPool(0, 0) == 7 &&
                      runtime.baseDispatchPool(0, 1) == 71,
                  "restored anchor dispatch becomes pending-send plus one")
        && expect(runtime.pendingBaseSendAmount(0, 0) == 6,
                  "minimum-one fallback reads but does not mutate pending-send");
}

bool testNeutralAnchorUsesFifthSoldierSlotOnly() {
    auto runtime = makeRuntimeWithOccupiedBase();
    if (!runtime.setBaseSoldierSlot(0, 4, 13)) return false;
    for (std::int32_t state = 0; state < 4; ++state) {
        if (!runtime.setBaseDispatchPool(0, state, 10 + state) ||
            !runtime.setPendingBaseSendAmount(0, state, 20 + state)) return false;
    }

    const auto applied = game::applyBattleCasualtiesAtBase(
        runtime, 0, -1, 0x0FU, 20);
    return expect(applied && applied.sideTotal == 13,
                  "neutral side resolves without faction team-index inputs")
        && expect(applied.losses.anchorLosses == 13 &&
                      runtime.baseSoldierSlot(0, 4) == 0,
                  "neutral casualties apply only to soldier slot four")
        && expect(runtime.baseDispatchPool(0, 0) == 10 &&
                      runtime.baseDispatchPool(0, 1) == 11 &&
                      runtime.baseDispatchPool(0, 2) == 12 &&
                      runtime.baseDispatchPool(0, 3) == 13,
                  "neutral casualties do not debit faction dispatch pools");
}

bool testUnknownTeamIndexRejectsWithoutMutation() {
    auto runtime = makeRuntimeWithOccupiedBase();
    if (!runtime.setBaseSoldierSlot(0, 0, 20) ||
        !runtime.setBaseSoldierSlot(0, 1, 10) ||
        !runtime.setBaseDispatchPool(0, 0, 20) ||
        !runtime.setBaseDispatchPool(0, 1, 10)) return false;

    const auto applied = game::applyBattleCasualtiesAtBase(
        runtime, 0, 0, 0x02U, 5);
    return expect(applied.status ==
                      game::BattleCasualtyApplicationStatus::unknown_team_index,
                  "unknown team indices are not synthesized from faction indices")
        && expect(runtime.baseSoldierSlot(0, 0) == 20 &&
                      runtime.baseSoldierSlot(0, 1) == 10 &&
                      runtime.baseDispatchPool(0, 0) == 20 &&
                      runtime.baseDispatchPool(0, 1) == 10,
                  "unknown team data leaves every BASE_DATA casualty field unchanged");
}

bool testInvalidBaseAnchorAndCasualtyCountAreRejected() {
    auto runtime = makeRuntimeWithOccupiedBase();
    const auto invalidBase = game::applyBattleCasualtiesAtBase(
        runtime, -1, 0, 0, 1);
    const auto invalidAnchor = game::applyBattleCasualtiesAtBase(
        runtime, 0, 4, 0, 1);
    const auto invalidCasualty = game::applyBattleCasualtiesAtBase(
        runtime, 0, 0, 0, -1);

    game::MapState emptyMap{};
    game::MapRouteRuntime emptyRuntime(std::move(emptyMap), 0);
    const auto emptyBase = game::applyBattleCasualtiesAtBase(
        emptyRuntime, 0, -1, 0, 1);

    return expect(invalidBase.status ==
                      game::BattleCasualtyApplicationStatus::invalid_base_index
                      && invalidAnchor.status ==
                         game::BattleCasualtyApplicationStatus::invalid_anchor_state
                      && invalidCasualty.status ==
                         game::BattleCasualtyApplicationStatus::invalid_casualty_count
                      && emptyBase.status ==
                         game::BattleCasualtyApplicationStatus::unoccupied_base,
                  "invalid indices, negative casualty counts and empty rows are rejected");
}


struct TwoPhaseBattleEngine {
    std::size_t calls{0};

    std::uint32_t operator()() noexcept {
        const std::size_t current = calls++;
        return current < 17 ? (90U << 4U) : 0U;
    }
};

struct CountingZeroEngine {
    std::size_t calls{0};

    std::uint32_t operator()() noexcept {
        ++calls;
        return 0;
    }
};

game::MapRouteRuntime makeCalculatedBattleRuntime(std::size_t armySlotCount = 0) {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 0;
    map.bases[0].ownerStateIndex = 2;
    map.bases[1].baseTypeIndex = 0;
    map.bases[1].ownerStateIndex = 0;
    map.bases[2].baseTypeIndex = 0;
    map.bases[2].ownerStateIndex = 1;
    return game::MapRouteRuntime(std::move(map), armySlotCount);
}

bool seedCalculatedBattleRuntime(game::MapRouteRuntime& runtime) {
    constexpr std::array<std::int32_t, 4> teams{{7, 7, 9, 7}};
    constexpr std::array<std::int32_t, 5> soldiers{{50, 20, 10, 5, 0}};
    for (std::size_t state = 0; state < teams.size(); ++state) {
        if (!runtime.stateDataRuntime().setTeamIndex(
                static_cast<std::int32_t>(state), teams[state])) return false;
    }
    for (std::size_t slot = 0; slot < soldiers.size(); ++slot) {
        if (!runtime.setBaseSoldierSlot(
                0, static_cast<std::int32_t>(slot), soldiers[slot])) return false;
    }
    return true;
}

bool testTwoSidedBattleRoundUsesSharedNAndNativeSliceProfile() {
    for (const battle::NativeBattleSlice slice : {
             battle::NativeBattleSlice::armv7,
             battle::NativeBattleSlice::armv6}) {
        auto runtime = makeCalculatedBattleRuntime();
        if (!expect(seedCalculatedBattleRuntime(runtime),
                    "battle runtime provides all team and soldier inputs")) return false;

        std::array<game::BattleEffectCounters, game::kStateCount> effects{};
        effects[0] = {1, 1, 0};
        effects[2] = {0, 0, 1};
        const std::array<bool, game::kStateCount> ruined{{false, false, false, false}};
        TwoPhaseBattleEngine engine{};

        const auto result = game::calculateBattleRound(
            runtime, 0, 0, 0x02U, ruined, effects, 0, slice, engine);
        // Both Mach-O slices resolve the same coefficient bytes. Keep
        // their profiles separate because the native pointers/call sites are
        // slice-local, but do not retain the superseded ARMv7=101 expectation.
        const std::int32_t expectedParameter = 100;
        const std::int32_t expectedBaseAttacker =
            17 * expectedParameter;
        const std::int32_t expectedBaseDefender =
            10 * expectedParameter;
        const std::int32_t expectedAttackerAfterBattle =
            expectedBaseAttacker + 100;

        if (!expect(result.status ==
                        game::BattleRoundCalculationStatus::success,
                    "two-sided DamageCalculate calculation accepts a complete explicit snapshot")) {
            return false;
        }
        if (!expect(result.trialCount == 17 &&
                        result.attackerSideTotal == 75 &&
                        result.defenderSideTotal == 10 &&
                        result.attackerParticipantCap == 17 &&
                        result.defenderParticipantCap == 10,
                    "shared N and both direct coalition totals/caps are calculated from the battle base")) {
            return false;
        }
        if (!expect(result.attackerUnionParameter == expectedParameter &&
                        result.defenderUnionParameter == expectedParameter &&
                        result.attackerBaseRating == expectedBaseAttacker &&
                        result.defenderBaseRating == expectedBaseDefender,
                    "both slice-specific GetUpParam profiles use the confirmed byte-identical coefficients")) {
            return false;
        }
        if (!expect(result.attackerRatings.offense == expectedAttackerAfterBattle * 3 &&
                        result.attackerRatings.defense == expectedAttackerAfterBattle &&
                        result.defenderRatings.offense == expectedBaseDefender &&
                        result.defenderRatings.defense == expectedBaseDefender * 3,
                    "Battle, Offense and Defense counters are applied in native order")) {
            return false;
        }
        if (!expect(result.attackerCasualtyChancePercent == 35 &&
                        result.defenderCasualtyChancePercent == 64,
                    "integer casualty chances preserve native division/truncation")) {
            return false;
        }
        if (!expect(result.attackerLossPartners.coalitionMembers ==
                        std::array<bool, 4>{{false, true, false, true}} &&
                        result.attackerLossPartners.eligiblePartnerLosses ==
                        std::array<bool, 4>{{false, true, false, false}},
                    "the direct coalition denominator and entered loss-sharing subset remain distinct")) {
            return false;
        }
        if (!expect(result.casualties.side0 == 0 &&
                        result.casualties.side1 == 17 &&
                        engine.calls == 34,
                    "the engine consumes 17 attacker trials before 17 defender trials")) {
            return false;
        }
    }
    return true;
}

bool testSallyTemporaryArmyBonusChangesNButNotCoalitionTotals() {
    auto runtime = makeCalculatedBattleRuntime();
    if (!expect(seedCalculatedBattleRuntime(runtime),
                "Sally bonus fixture has explicit team/soldier state")) return false;
    std::array<game::BattleEffectCounters, game::kStateCount> effects{};
    const std::array<bool, game::kStateCount> ruined{{false, false, false, false}};
    CountingZeroEngine engine{};

    const auto result = game::calculateBattleRound(
        runtime, 0, 0, 0x02U, ruined, effects, 20,
        battle::NativeBattleSlice::armv7, engine);
    return expect(result && result.trialCount == 21,
                  "explicit Sally temporary army bonus affects the shared trial count")
        && expect(result.attackerSideTotal == 75 &&
                      result.defenderSideTotal == 10,
                  "Sally temporary army does not enter coalition casualty totals")
        && expect(engine.calls == 42,
                  "Sally-adjusted shared N consumes N attacker plus N defender draws");
}

bool testBattleRoundRejectsUnknownTeamAndOutOfWindowBaseTypeBeforeRng() {
    auto unknownRuntime = makeCalculatedBattleRuntime();
    CountingZeroEngine unknownEngine{};
    std::array<game::BattleEffectCounters, game::kStateCount> effects{};
    const std::array<bool, game::kStateCount> ruined{{false, false, false, false}};
    const auto unknown = game::calculateBattleRound(
        unknownRuntime, 0, 0, 0x02U, ruined, effects, 0,
        battle::NativeBattleSlice::armv7, unknownEngine);
    if (!expect(unknown.status ==
                    game::BattleRoundCalculationStatus::unknown_team_index
                    && unknownEngine.calls == 0,
                "unknown team identities are rejected before random consumption")) {
        return false;
    }

    game::MapState invalidTypeMap{};
    invalidTypeMap.bases[0].baseTypeIndex = 0;
    invalidTypeMap.bases[0].ownerStateIndex = 2;
    invalidTypeMap.bases[1].baseTypeIndex = 8;
    invalidTypeMap.bases[1].ownerStateIndex = 0;
    game::MapRouteRuntime invalidTypeRuntime(std::move(invalidTypeMap), 0);
    if (!expect(seedCalculatedBattleRuntime(invalidTypeRuntime),
                "invalid-table fixture team and soldiers can be set")) return false;
    CountingZeroEngine invalidTypeEngine{};
    const auto invalidType = game::calculateBattleRound(
        invalidTypeRuntime, 0, 0, 0x02U, ruined, effects, 0,
        battle::NativeBattleSlice::armv7, invalidTypeEngine);
    return expect(invalidType.status ==
                      game::BattleRoundCalculationStatus::invalid_union_parameter
                      && invalidTypeEngine.calls == 0,
                  "runtime base type outside extracted GetUpParam rows is safely rejected before RNG");
}

bool testBattleRoundLeavesRuntimeUnchanged() {
    auto runtime = makeCalculatedBattleRuntime();
    if (!expect(seedCalculatedBattleRuntime(runtime),
                "calculation-only fixture is fully seeded")) return false;
    std::array<game::BattleEffectCounters, game::kStateCount> effects{};
    const std::array<bool, game::kStateCount> ruined{{false, false, false, false}};
    CountingZeroEngine engine{};
    const auto before = std::array<std::optional<std::int32_t>, 5>{{
        runtime.baseSoldierSlot(0, 0), runtime.baseSoldierSlot(0, 1),
        runtime.baseSoldierSlot(0, 2), runtime.baseSoldierSlot(0, 3),
        runtime.baseSoldierSlot(0, 4)
    }};
    const auto result = game::calculateBattleRound(
        runtime, 0, 0, 0x02U, ruined, effects, 0,
        battle::NativeBattleSlice::armv7, engine);
    const auto after = std::array<std::optional<std::int32_t>, 5>{{
        runtime.baseSoldierSlot(0, 0), runtime.baseSoldierSlot(0, 1),
        runtime.baseSoldierSlot(0, 2), runtime.baseSoldierSlot(0, 3),
        runtime.baseSoldierSlot(0, 4)
    }};
    return expect(result && before == after,
                  "battle round calculation returns casualties without applying BASE_DATA losses");
}


struct FixedZeroBattleEngine {
    std::size_t calls{0};
    std::uint32_t operator()() noexcept {
        ++calls;
        return 0;
    }
};

bool seedBattleDispatch(game::MapRouteRuntime& runtime) {
    constexpr std::array<std::int32_t, 4> dispatch{{80, 40, 20, 15}};
    constexpr std::array<std::int32_t, 4> pending{{3, 4, 5, 6}};
    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        const auto index = static_cast<std::int32_t>(state);
        if (!runtime.setBaseDispatchPool(0, index, dispatch[state]) ||
            !runtime.setPendingBaseSendAmount(0, index, pending[state])) return false;
    }
    return true;
}

bool testAtomicRoundApplicationUsesSamePreRoundSnapshot() {
    auto runtime = makeCalculatedBattleRuntime();
    if (!seedCalculatedBattleRuntime(runtime) ||
        !seedBattleDispatch(runtime)) return false;

    std::array<game::BattleEffectCounters, game::kStateCount> effects{};
    const std::array<bool, game::kStateCount> ruined{{false, false, false, false}};
    FixedZeroBattleEngine engine{};
    const auto round = game::calculateBattleRound(
        runtime, 0, 0, 0x02U, ruined, effects, 0,
        battle::NativeBattleSlice::armv7, engine);
    if (!expect(round && round.casualties.side0 == round.trialCount &&
                      round.casualties.side1 == round.trialCount,
                  "fixed zero engine produces both side casualty counts")) return false;

    const auto applied = game::applyBattleRoundCasualties(runtime, round);
    return expect(static_cast<bool>(applied), "complete disjoint battle round applies atomically")
        && expect(runtime.baseSoldierSlot(0, 0) == 37 &&
                      runtime.baseSoldierSlot(0, 1) == 16 &&
                      runtime.baseSoldierSlot(0, 2) == 0 &&
                      runtime.baseSoldierSlot(0, 3) == 5 &&
                      runtime.baseSoldierSlot(0, 4) == 0,
                  "both side soldier losses are applied from the original five-slot snapshot")
        && expect(runtime.baseDispatchPool(0, 0) == 67 &&
                      runtime.baseDispatchPool(0, 1) == 36 &&
                      runtime.baseDispatchPool(0, 2) == 10 &&
                      runtime.baseDispatchPool(0, 3) == 15,
                  "attacker and defender dispatch debits are combined for their distinct slots")
        && expect(runtime.pendingBaseSendAmount(0, 0) == 3 &&
                      runtime.pendingBaseSendAmount(0, 1) == 4 &&
                      runtime.pendingBaseSendAmount(0, 2) == 5 &&
                      runtime.pendingBaseSendAmount(0, 3) == 6,
                  "dual-side application preserves all pending-send words");
}

bool testBattleRoundUpdatesGameResultCountersFromPostRoundState() {
    auto runtime = makeCalculatedBattleRuntime();
    if (!seedCalculatedBattleRuntime(runtime) ||
        !seedBattleDispatch(runtime)) return false;

    std::array<game::BattleEffectCounters, game::kStateCount> effects{};
    const std::array<bool, game::kStateCount> ruined{{false, false, false, false}};
    FixedZeroBattleEngine engine{};
    const auto round = game::calculateBattleRound(
        runtime, 0, 0, 0x02U, ruined, effects, 0,
        battle::NativeBattleSlice::armv7, engine);
    if (!expect(round && round.temporarySallyArmyBonus == 0 &&
                    round.casualties.side0 == 17 &&
                    round.casualties.side1 == 17,
                "counter fixture produces the known two-sided casualty round")) {
        return false;
    }

    game::BombItemRuntimeState bombItem{};
    if (!bombItem.setLossCounters({{7, 11}})) return false;
    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({-1, static_cast<std::uint8_t>(0), 0, -1, -1});

    const auto applied = game::applyBattleRoundCasualties(
        runtime, round, 0, sally, bombItem);
    const auto update = applied.gameResultCounters;
    return expect(static_cast<bool>(applied) && update.has_value(),
                  "Game counter-aware application commits with the BASE_DATA round")
        && expect(update->activeStateShare == 11 &&
                      update->opposingCoalitionLosses == 10 &&
                      update->opposingLossCredit == 10 &&
                      update->activeStateLosses == 13,
                  "native share, opposing coalition loss credit and own loss use post-round slots")
        && expect(update->previousCounters == std::array<std::int32_t, 2>{{7, 11}} &&
                      update->updatedCounters == std::array<std::int32_t, 2>{{17, 24}} &&
                      bombItem.rawFields().lossCounters ==
                          std::optional<std::array<std::int32_t, 2>>{{17, 24}},
                  "Game +0xA808 counters accumulate opposing credit and active losses")
        && expect(runtime.baseSoldierSlot(0, 0) == 37 &&
                      runtime.baseSoldierSlot(0, 1) == 16 &&
                      runtime.baseSoldierSlot(0, 2) == 0,
                  "counter writes accompany the exact same atomic BASE_DATA casualty result");
}

bool testBattleRoundGameCountersSubtractRemainingSallyArmy() {
    auto runtime = makeCalculatedBattleRuntime(1);
    if (!seedCalculatedBattleRuntime(runtime) ||
        !seedBattleDispatch(runtime) ||
        !runtime.configureArmySlot(0, 2, 0)) return false;
    const game::ArmyRouteState::RawWords armyWords{{
        2, 0, 20, 0, -1, -1, -1, -1, 0, 1, -1, -1, 0, 1
    }};
    if (!runtime.restoreArmyRecordRawWords(0, armyWords)) return false;

    std::array<game::BattleEffectCounters, game::kStateCount> effects{};
    const std::array<bool, game::kStateCount> ruined{{false, false, false, false}};
    FixedZeroBattleEngine engine{};
    const auto round = game::calculateBattleRound(
        runtime, 0, 0, 0x02U, ruined, effects, 20,
        battle::NativeBattleSlice::armv7, engine);
    if (!expect(round && round.temporarySallyArmyBonus == 20 &&
                    round.trialCount == 21,
                "Sally army contributes to shared N before DamageCalculate")) return false;

    game::BombItemRuntimeState bombItem{};
    if (!bombItem.setLossCounters({{0, 0}})) return false;
    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({0, static_cast<std::uint8_t>(1), 2, 0, -1});

    const auto applied = game::applyBattleRoundCasualties(
        runtime, round, 2, sally, bombItem);
    const auto update = applied.gameResultCounters;
    const auto armyAfter = runtime.armyRecordRawWords(0);
    return expect(static_cast<bool>(applied) && update.has_value() &&
                      update->includedSallyArmy,
                  "selected same-team Sally base includes its provisional army in Game counters")
        && expect(update->activeStateShare == 63 &&
                      update->opposingCoalitionLosses == 21 &&
                      update->opposingLossCredit == 21,
                  "opposing credit is clipped against the Sally-adjusted active share")
        && expect(runtime.baseSoldierSlot(0, 2) == 0 &&
                      armyAfter.has_value() && (*armyAfter)[2] == 20,
                  "DamageCalculate consumes base troops while retaining the provisional army row")
        && expect(update->activeStateLosses == 10 &&
                      update->updatedCounters == std::array<std::int32_t, 2>{{21, 10}} &&
                      bombItem.rawFields().lossCounters ==
                          std::optional<std::array<std::int32_t, 2>>{{21, 10}},
                  "active-state counter subtracts the surviving ARMY_DATA +0x08 remainder");
}

bool testBattleRoundGameCounterInputsMustBeKnownAndCurrent() {
    auto makeRound = [] (game::MapRouteRuntime& runtime) {
        std::array<game::BattleEffectCounters, game::kStateCount> effects{};
        const std::array<bool, game::kStateCount> ruined{{false, false, false, false}};
        FixedZeroBattleEngine engine{};
        return game::calculateBattleRound(
            runtime, 0, 0, 0x02U, ruined, effects, 0,
            battle::NativeBattleSlice::armv7, engine);
    };

    auto missingCountersRuntime = makeCalculatedBattleRuntime();
    if (!seedCalculatedBattleRuntime(missingCountersRuntime) ||
        !seedBattleDispatch(missingCountersRuntime)) return false;
    const auto missingCountersRound = makeRound(missingCountersRuntime);
    game::BombItemRuntimeState missingCounters{};
    game::SallyModeRuntimeState inactiveSally{};
    inactiveSally.restoreRawFields({-1, static_cast<std::uint8_t>(0), 0, -1, -1});
    const auto missing = game::applyBattleRoundCasualties(
        missingCountersRuntime, missingCountersRound, 0, inactiveSally,
        missingCounters);
    if (!expect(missing.status ==
                    game::BattleRoundApplicationStatus::unknown_loss_counters &&
                    missingCountersRuntime.baseSoldierSlot(0, 0) == 50,
                "unknown Game +0xA808 snapshot rejects before BASE_DATA writes")) {
        return false;
    }

    auto unknownSallyRuntime = makeCalculatedBattleRuntime();
    if (!seedCalculatedBattleRuntime(unknownSallyRuntime) ||
        !seedBattleDispatch(unknownSallyRuntime)) return false;
    const auto unknownSallyRound = makeRound(unknownSallyRuntime);
    game::BombItemRuntimeState knownCounters{};
    if (!knownCounters.setLossCounters({{3, 4}})) return false;
    game::SallyModeRuntimeState unknownSally{};
    const auto unknown = game::applyBattleRoundCasualties(
        unknownSallyRuntime, unknownSallyRound, 0, unknownSally, knownCounters);
    if (!expect(unknown.status ==
                    game::BattleRoundApplicationStatus::unknown_sally_state &&
                    unknownSallyRuntime.baseSoldierSlot(0, 0) == 50 &&
                    knownCounters.rawFields().lossCounters ==
                        std::optional<std::array<std::int32_t, 2>>{{3, 4}},
                "unknown Sally mode does not silently become false or mutate counters")) {
        return false;
    }

    auto staleArmyRuntime = makeCalculatedBattleRuntime(1);
    if (!seedCalculatedBattleRuntime(staleArmyRuntime) ||
        !seedBattleDispatch(staleArmyRuntime) ||
        !staleArmyRuntime.configureArmySlot(0, 2, 0)) return false;
    const game::ArmyRouteState::RawWords armyWords{{
        2, 0, 19, 0, -1, -1, -1, -1, 0, 1, -1, -1, 0, 1
    }};
    if (!staleArmyRuntime.restoreArmyRecordRawWords(0, armyWords)) return false;
    const auto staleRound = [&] {
        std::array<game::BattleEffectCounters, game::kStateCount> effects{};
        const std::array<bool, game::kStateCount> ruined{{false, false, false, false}};
        FixedZeroBattleEngine engine{};
        return game::calculateBattleRound(
            staleArmyRuntime, 0, 0, 0x02U, ruined, effects, 20,
            battle::NativeBattleSlice::armv7, engine);
    }();
    game::BombItemRuntimeState staleCounters{};
    if (!staleCounters.setLossCounters({{5, 6}})) return false;
    game::SallyModeRuntimeState staleSally{};
    staleSally.restoreRawFields({0, static_cast<std::uint8_t>(1), 2, 0, -1});
    const auto stale = game::applyBattleRoundCasualties(
        staleArmyRuntime, staleRound, 2, staleSally, staleCounters);
    return expect(stale.status ==
                      game::BattleRoundApplicationStatus::invalid_sally_army &&
                      staleArmyRuntime.baseSoldierSlot(0, 2) == 10 &&
                      staleCounters.rawFields().lossCounters ==
                          std::optional<std::array<std::int32_t, 2>>{{5, 6}},
                  "changed provisional army count invalidates the calculated Sally round atomically");
}

bool testRoundApplicationRejectsStaleRuntimeSnapshot() {
    auto runtime = makeCalculatedBattleRuntime();
    if (!seedCalculatedBattleRuntime(runtime) ||
        !seedBattleDispatch(runtime)) return false;
    std::array<game::BattleEffectCounters, game::kStateCount> effects{};
    const std::array<bool, game::kStateCount> ruined{{false, false, false, false}};
    FixedZeroBattleEngine engine{};
    const auto round = game::calculateBattleRound(
        runtime, 0, 0, 0x02U, ruined, effects, 0,
        battle::NativeBattleSlice::armv7, engine);
    if (!round || !runtime.setBaseSoldierSlot(0, 4, 1)) return false;
    const auto applied = game::applyBattleRoundCasualties(runtime, round);
    return expect(applied.status ==
                      game::BattleRoundApplicationStatus::stale_snapshot,
                  "changed battle-base soldier state invalidates the calculated round")
        && expect(runtime.baseSoldierSlot(0, 0) == 50 &&
                      runtime.baseSoldierSlot(0, 4) == 1 &&
                      runtime.baseDispatchPool(0, 0) == 80,
                  "stale round rejection performs no additional writes");
}

bool testRoundApplicationRejectsOverlappingAlliedSides() {
    auto runtime = makeCalculatedBattleRuntime();
    if (!seedCalculatedBattleRuntime(runtime) ||
        !seedBattleDispatch(runtime)) return false;
    for (std::int32_t state = 0; state < 3; ++state) {
        if (!runtime.stateDataRuntime().setTeamIndex(state, 7)) return false;
    }
    std::array<game::BattleEffectCounters, game::kStateCount> effects{};
    const std::array<bool, game::kStateCount> ruined{{false, false, false, false}};
    FixedZeroBattleEngine engine{};
    const auto round = game::calculateBattleRound(
        runtime, 0, 0, 0x07U, ruined, effects, 0,
        battle::NativeBattleSlice::armv7, engine);
    if (!expect(static_cast<bool>(round), "allied attacker and defender round can be calculated")) return false;
    const auto before = std::array<std::int32_t, 5>{{
        *runtime.baseSoldierSlot(0, 0), *runtime.baseSoldierSlot(0, 1),
        *runtime.baseSoldierSlot(0, 2), *runtime.baseSoldierSlot(0, 3),
        *runtime.baseSoldierSlot(0, 4)
    }};
    const auto applied = game::applyBattleRoundCasualties(runtime, round);
    const auto after = std::array<std::int32_t, 5>{{
        *runtime.baseSoldierSlot(0, 0), *runtime.baseSoldierSlot(0, 1),
        *runtime.baseSoldierSlot(0, 2), *runtime.baseSoldierSlot(0, 3),
        *runtime.baseSoldierSlot(0, 4)
    }};
    return expect(applied.status ==
                      game::BattleRoundApplicationStatus::overlapping_coalitions,
                  "same-team attacker/defender slot overlap is explicitly rejected")
        && expect(before == after,
                  "overlap rejection leaves all soldier slots unchanged");
}


game::MapRouteRuntime makeBattleOutcomeRuntime(std::int32_t defenderOwner) {
    game::MapState map{};
    map.bases[5].baseTypeIndex = 1;
    map.bases[5].neighborBaseIndices[1] = 8;
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = static_cast<std::int8_t>(defenderOwner);
    game::MapRouteRuntime runtime(std::move(map), 1);

    const game::ArmyRouteState::RawWords armyWords{{
        2, 0, 17, 5, -1, -1, -1, -1, 0, 1, -1, -1, 0, 1
    }};
    if (!runtime.configureArmySlot(0, 2, 5) ||
        !runtime.restoreArmyRecordRawWords(0, armyWords)) return runtime;

    const auto issued = runtime.issueRouteSegment(0, 1);
    if (!issued.has_value() || !static_cast<bool>(*issued)) return runtime;
    const auto released = runtime.completeRouteSegment(0);
    if (released != std::optional<game::ArmyRouteOperationStatus>{
                        game::ArmyRouteOperationStatus::success}) return runtime;
    const auto handoff = runtime.handoffArmyToBattle(0);
    if (handoff != std::optional<game::ArmyBattleHandoffStatus>{
                       game::ArmyBattleHandoffStatus::success}) return runtime;

    constexpr std::array<std::int32_t, game::kStateCount> teams{{7, 7, 9, 9}};
    constexpr std::array<std::int32_t, 4> factionSoldiers{{10, 4, 17, 3}};
    for (std::size_t state = 0; state < teams.size(); ++state) {
        if (!runtime.stateDataRuntime().setTeamIndex(
                static_cast<std::int32_t>(state), teams[state])) return runtime;
        if (!runtime.setBaseSoldierSlot(
                8, static_cast<std::int32_t>(state), factionSoldiers[state])) return runtime;
    }
    if (!runtime.setBaseSoldierSlot(8, 4, 0)) return runtime;
    return runtime;
}


game::MapRouteRuntime makeBattleCaptureSetBaseUserRuntime() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 1;
    map.bases[8].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map), 0);
    constexpr std::array<std::int32_t, game::kStateCount> teams{{0, 0, 1, 1}};
    for (std::size_t state = 0; state < teams.size(); ++state) {
        const auto index = static_cast<std::int32_t>(state);
        if (!runtime.stateDataRuntime().setTeamIndex(index, teams[state]) ||
            !runtime.stateDataRuntime().setMainHeadBaseIndex(index, -1)) return runtime;
    }
    if (!runtime.stateDataRuntime().setFieldHqBaseIndex(0, -1) ||
        !runtime.stateDataRuntime().setFieldHqDurationSlot8(0, 0) ||
        !runtime.setBaseSoldierSlot(8, 0, 0) ||
        !runtime.setBaseSoldierSlot(8, 1, 0) ||
        !runtime.setBaseSoldierSlot(8, 2, 10) ||
        !runtime.setBaseSoldierSlot(8, 3, 5) ||
        !runtime.setBaseSoldierSlot(8, 4, 0) ||
        !runtime.setBattleAttackerStateIndex(8, 2) ||
        !runtime.setRawBattleWord20(8, 77)) return runtime;
    return runtime;
}

bool testBattleOutcomeClassifiesAttackerEliminationBeforeDefenderSettlement() {
    auto runtime = makeBattleOutcomeRuntime(0);
    const auto initial = game::evaluateBattleRoundOutcome(runtime, 8);
    if (!expect(static_cast<bool>(initial) &&
                    initial.outcome == game::BattleRoundOutcomeKind::battle_continues
                    && initial.attackerSideTotal == 20
                    && initial.defenderSideTotal == 14,
                "active battle totals include all direct same-team partners")) return false;

    if (!runtime.setBaseSoldierSlot(8, 2, 0) ||
        !runtime.setBaseSoldierSlot(8, 3, 0) ||
        !runtime.setBaseSoldierSlot(8, 0, 0) ||
        !runtime.setBaseSoldierSlot(8, 1, 0)) return false;
    const auto eliminated = game::evaluateBattleRoundOutcome(runtime, 8);
    return expect(static_cast<bool>(eliminated) &&
                      eliminated.outcome ==
                          game::BattleRoundOutcomeKind::attacker_eliminated
                      && eliminated.attackerSideTotal == 0
                      && eliminated.defenderSideTotal == 0,
                  "attacker-eliminated branch has precedence when both sides reach zero");
}

bool testBattleOutcomeClassifiesDefenderEliminationAsPendingSettlement() {
    auto runtime = makeBattleOutcomeRuntime(0);
    if (!runtime.setBaseSoldierSlot(8, 0, 0) ||
        !runtime.setBaseSoldierSlot(8, 1, 0)) return false;
    const auto outcome = game::evaluateBattleRoundOutcome(runtime, 8);
    return expect(static_cast<bool>(outcome) &&
                      outcome.outcome == game::BattleRoundOutcomeKind::
                          defender_eliminated_requires_settlement
                      && outcome.attackerSideTotal == 20
                      && outcome.defenderSideTotal == 0,
                  "defender elimination is reported without choosing Sally or ordinary capture");
}

bool testBattleOutcomeSupportsNeutralDefenderAndRejectsBadRuntimeData() {
    auto neutralRuntime = makeBattleOutcomeRuntime(-1);
    if (!neutralRuntime.setBaseSoldierSlot(8, 4, 6)) return false;
    const auto neutralAlive = game::evaluateBattleRoundOutcome(
        neutralRuntime, 8);
    if (!expect(static_cast<bool>(neutralAlive) &&
                    neutralAlive.outcome == game::BattleRoundOutcomeKind::battle_continues
                    && neutralAlive.defenderSideTotal == 6,
                "neutral defender total uses the fifth soldier slot")) return false;
    if (!neutralRuntime.setBaseSoldierSlot(8, 4, 0)) return false;
    const auto neutralDefeated = game::evaluateBattleRoundOutcome(
        neutralRuntime, 8);
    if (!expect(static_cast<bool>(neutralDefeated) &&
                    neutralDefeated.outcome ==
                        game::BattleRoundOutcomeKind::defender_eliminated_requires_settlement,
                "empty neutral slot reports defender elimination")) return false;

    game::MapState emptyMap{};
    emptyMap.bases[8].baseTypeIndex = 2;
    emptyMap.bases[8].ownerStateIndex = 0;
    game::MapRouteRuntime noBattle(std::move(emptyMap), 0);
    const auto noMarker = game::evaluateBattleRoundOutcome(noBattle, 8);
    if (!expect(noMarker.status ==
                    game::BattleRoundOutcomeStatus::no_active_battle,
                "missing SetBattle marker is not mistaken for an empty attacker")) return false;

    auto negativeRuntime = makeBattleOutcomeRuntime(0);
    if (!negativeRuntime.setBaseSoldierSlot(8, 2, -1)) return false;
    const auto invalid = game::evaluateBattleRoundOutcome(negativeRuntime, 8);
    return expect(invalid.status ==
                      game::BattleRoundOutcomeStatus::invalid_soldier_total,
                  "negative soldier slots are rejected rather than classified as zero");
}


bool testBattleOutcomeTransitionClearsOnlyAttackerMarkerOnFailure() {
    auto runtime = makeBattleOutcomeRuntime(0);
    if (!runtime.setBaseSoldierSlot(8, 2, 0) ||
        !runtime.setBaseSoldierSlot(8, 3, 0) ||
        !runtime.setRawBattleWord20(8, 77)) return false;
    const auto outcome = game::evaluateBattleRoundOutcome(runtime, 8);
    if (!expect(static_cast<bool>(outcome) &&
                    outcome.outcome == game::BattleRoundOutcomeKind::attacker_eliminated,
                "attacker loss creates the failure transition")) return false;

    const auto applied = game::applyBattleRoundOutcomeBaseFlags(runtime, outcome);
    const auto* base = runtime.baseRuntime().base(8);
    return expect(static_cast<bool>(applied) && base != nullptr,
                  "attacker-eliminated transition applies")
        && expect(base->battleAttackerStateIndex == std::optional<std::int32_t>{-1},
                  "failed attack clears only the active +0x1C marker")
        && expect(base->rawBattleWord20 == std::optional<std::int32_t>{77},
                  "attacker-eliminated transition leaves +0x20 untouched")
        && expect(runtime.baseSoldierSlot(8, 0) == 10 &&
                      runtime.baseSoldierSlot(8, 1) == 4 &&
                      runtime.baseSoldierSlot(8, 2) == 0 &&
                      runtime.baseSoldierSlot(8, 3) == 0,
                  "base soldier fields are not rewritten by the outcome flag transition");
}

bool testBattleOutcomeTransitionClearsWord20AndKeepsActiveMarkerWhenContinuing() {
    auto runtime = makeBattleOutcomeRuntime(0);
    if (!runtime.setRawBattleWord20(8, 77)) return false;
    const auto outcome = game::evaluateBattleRoundOutcome(runtime, 8);
    if (!expect(static_cast<bool>(outcome) &&
                    outcome.outcome == game::BattleRoundOutcomeKind::battle_continues,
                "positive defender total creates a continue transition")) return false;

    const auto applied = game::applyBattleRoundOutcomeBaseFlags(runtime, outcome);
    const auto* base = runtime.baseRuntime().base(8);
    return expect(static_cast<bool>(applied) && base != nullptr,
                  "battle-continues transition applies")
        && expect(base->battleAttackerStateIndex == std::optional<std::int32_t>{2},
                  "continuing battle retains attacker +0x1C marker")
        && expect(base->rawBattleWord20 == std::optional<std::int32_t>{0},
                  "continuing battle clears raw +0x20 to zero");
}

bool testBattleOutcomeTransitionLeavesDefenderSettlementFieldsUntouched() {
    auto runtime = makeBattleOutcomeRuntime(0);
    if (!runtime.setBaseSoldierSlot(8, 0, 0) ||
        !runtime.setBaseSoldierSlot(8, 1, 0) ||
        !runtime.setRawBattleWord20(8, 77)) return false;
    const auto outcome = game::evaluateBattleRoundOutcome(runtime, 8);
    if (!expect(static_cast<bool>(outcome) &&
                    outcome.outcome == game::BattleRoundOutcomeKind::
                        defender_eliminated_requires_settlement,
                "defender elimination yields settlement-required")) return false;

    const auto applied = game::applyBattleRoundOutcomeBaseFlags(runtime, outcome);
    const auto* base = runtime.baseRuntime().base(8);
    return expect(applied.status ==
                      game::BattleRoundOutcomeTransitionStatus::settlement_required
                      && base != nullptr,
                  "settlement-required outcome is returned without applying either flag write")
        && expect(base->battleAttackerStateIndex == std::optional<std::int32_t>{2} &&
                      base->rawBattleWord20 == std::optional<std::int32_t>{77},
                  "Sally/ordinary settlement receives original +0x1C/+0x20 state");
}

bool testBattleOutcomeTransitionRejectsStaleTotalsBeforeWriting() {
    auto runtime = makeBattleOutcomeRuntime(0);
    if (!runtime.setRawBattleWord20(8, 77)) return false;
    const auto outcome = game::evaluateBattleRoundOutcome(runtime, 8);
    if (!outcome || !runtime.setBaseSoldierSlot(8, 2, 9)) return false;
    const auto applied = game::applyBattleRoundOutcomeBaseFlags(runtime, outcome);
    const auto* base = runtime.baseRuntime().base(8);
    return expect(applied.status ==
                      game::BattleRoundOutcomeTransitionStatus::stale_outcome
                      && base != nullptr,
                  "changed coalition total invalidates the previously classified outcome")
        && expect(base->battleAttackerStateIndex == std::optional<std::int32_t>{2} &&
                      base->rawBattleWord20 == std::optional<std::int32_t>{77},
                  "stale outcome does not clear either base battle field");
}


bool makeDefenderEliminatedOutcome(
    game::MapRouteRuntime& runtime,
    game::BattleRoundOutcomeResult& outcome)
{
    if (!runtime.setBaseSoldierSlot(8, 0, 0) ||
        !runtime.setBaseSoldierSlot(8, 1, 0)) return false;
    outcome = game::evaluateBattleRoundOutcome(runtime, 8);
    return static_cast<bool>(outcome) &&
        outcome.outcome == game::BattleRoundOutcomeKind::
            defender_eliminated_requires_settlement;
}

bool testOrdinaryBattleSettlementPlanPreservesNativeEventOrder() {
    auto runtime = makeBattleOutcomeRuntime(0);
    game::BattleRoundOutcomeResult outcome{};
    if (!makeDefenderEliminatedOutcome(runtime, outcome)) return false;
    const auto plan = game::buildBattleSettlementPlan(
        runtime, outcome, false, false, 2, 0, 7, -1);
    if (!expect(static_cast<bool>(plan) &&
                    plan.branch == game::BattleSettlementBranch::ordinary_capture
                    && plan.actionCount == 8,
                "non-Sally defender elimination produces the ordinary capture plan")) return false;
    const auto& a = plan.actions;
    return expect(a[0].kind == game::BattleSettlementActionKind::play_capture_sound
                      && a[0].arg0 == 4
                      && a[1].kind == game::BattleSettlementActionKind::item_drop
                      && a[2].kind == game::BattleSettlementActionKind::event_check
                      && a[2].arg0 == 8 && a[2].arg1 == 2 &&
                         a[2].arg2 == 4 && a[2].arg3 == 2,
                  "sound, ItemDrop and pre-capture EventCheck keep native order")
        && expect(a[3].kind == game::BattleSettlementActionKind::write_base_word
                      && a[3].arg1 == 0x1C && a[3].arg2 == -1
                      && a[4].kind == game::BattleSettlementActionKind::set_base_user
                      && a[4].arg1 == 2
                      && a[5].kind == game::BattleSettlementActionKind::event_check
                      && a[5].arg2 == 6,
                  "attacker marker clears before SetBaseUser and post-capture EventCheck")
        && expect(a[6].kind ==
                      game::BattleSettlementActionKind::assign_attacker_head_base
                      && a[6].arg0 == 2 && a[6].arg1 == 8
                      && a[7].kind == game::BattleSettlementActionKind::event_check
                      && a[7].arg2 == 5,
                  "missing attacker head gets assigned before EventCheck(2,5)");
}

bool testSallyNegativePendingSettlementTransfersRawWordAndSkipsCaptureEvents() {
    auto runtime = makeBattleOutcomeRuntime(0);
    game::BattleRoundOutcomeResult outcome{};
    if (!makeDefenderEliminatedOutcome(runtime, outcome)) return false;
    const auto plan = game::buildBattleSettlementPlan(
        runtime, outcome, true, true, 2, -7, 11, -1);
    if (!expect(static_cast<bool>(plan) &&
                    plan.branch ==
                        game::BattleSettlementBranch::sally_nonzero_pending_transfer
                    && plan.actionCount == 10,
                "negative nonzero pending-send takes the Sally transfer branch")) return false;
    const auto& a = plan.actions;
    return expect(a[0].kind == game::BattleSettlementActionKind::set_base_user
                      && a[0].arg0 == 8 && a[0].arg1 == 2
                      && a[1].kind ==
                         game::BattleSettlementActionKind::copy_pending_send_to_soldier_slot
                      && a[1].arg0 == 8 && a[1].arg1 == 2 && a[1].arg2 == -7
                      && a[2].kind ==
                         game::BattleSettlementActionKind::overwrite_dispatch_from_soldier_slot,
                  "Sally transfer optionally changes owner, copies raw pending to soldiers then overwrites dispatch")
        && expect(a[3].kind == game::BattleSettlementActionKind::clear_pending_send
                      && a[3].arg2 == 0
                      && a[4].kind == game::BattleSettlementActionKind::army_init
                      && a[4].arg0 == 11,
                  "pending word clears before ArmyInit")
        && expect(a[5].kind == game::BattleSettlementActionKind::write_game_byte
                      && a[5].arg0 == 0xA698 && a[5].arg1 == 0
                      && a[6].arg0 == 0xA61C
                      && a[7].arg0 == 0xA6C8
                      && a[8].kind == game::BattleSettlementActionKind::write_game_word
                      && a[8].arg0 == 0xA6AC && a[8].arg1 == -1
                      && a[9].kind == game::BattleSettlementActionKind::write_base_word
                      && a[9].arg1 == 0x20 && a[9].arg2 == 0,
                  "Sally transfer resets raw Game fields and +0x20 in native order");
}

bool testSallyZeroPendingRecheckRunsCleanupThenOrdinaryCapture() {
    auto runtime = makeBattleOutcomeRuntime(0);
    game::BattleRoundOutcomeResult outcome{};
    if (!makeDefenderEliminatedOutcome(runtime, outcome)) return false;
    const auto plan = game::buildBattleSettlementPlan(
        runtime, outcome, true, true, 2, 0, 11, -1);
    if (!expect(static_cast<bool>(plan) &&
                    plan.branch == game::BattleSettlementBranch::
                        sally_zero_pending_cleanup_then_capture
                    && plan.actionCount == 15,
                "zero pending with successful Sally recheck cleans army then captures")) return false;
    const auto& a = plan.actions;
    return expect(a[0].kind == game::BattleSettlementActionKind::set_base_user
                      && a[1].kind == game::BattleSettlementActionKind::army_init
                      && a[2].kind == game::BattleSettlementActionKind::write_game_byte
                      && a[2].arg0 == 0xA698
                      && a[5].kind == game::BattleSettlementActionKind::write_game_word
                      && a[5].arg0 == 0xA6AC
                      && a[6].kind == game::BattleSettlementActionKind::write_base_word
                      && a[6].arg1 == 0x20,
                  "Sally zero path performs owner/army/transient cleanup before ordinary capture")
        && expect(a[7].kind == game::BattleSettlementActionKind::play_capture_sound
                      && a[8].kind == game::BattleSettlementActionKind::item_drop
                      && a[9].kind == game::BattleSettlementActionKind::event_check
                      && a[9].arg2 == 4,
                  "ordinary capture starts only after Sally zero cleanup");
}

bool testSallyZeroPendingFailedRecheckFallsThroughToOrdinaryCapture() {
    auto runtime = makeBattleOutcomeRuntime(0);
    game::BattleRoundOutcomeResult outcome{};
    if (!makeDefenderEliminatedOutcome(runtime, outcome)) return false;
    const auto plan = game::buildBattleSettlementPlan(
        runtime, outcome, true, false, 2, 0, 11, 5);
    return expect(static_cast<bool>(plan) &&
                      plan.branch == game::BattleSettlementBranch::ordinary_capture
                      && plan.actionCount == 6,
                  "failed second IsSallyBase check skips Sally cleanup and ordinary head-base branch is shortened")
        && expect(plan.actions[0].kind ==
                      game::BattleSettlementActionKind::play_capture_sound
                      && plan.actions[1].kind ==
                         game::BattleSettlementActionKind::item_drop
                      && plan.actions[2].kind ==
                         game::BattleSettlementActionKind::event_check
                      && plan.actions[3].arg1 == 0x1C
                      && plan.actions[4].kind ==
                         game::BattleSettlementActionKind::set_base_user
                      && plan.actions[5].kind ==
                         game::BattleSettlementActionKind::event_check
                      && plan.actions[5].arg2 == 6,
                  "zero recheck false flows directly through ordinary capture event sequence");
}

bool testBattleSettlementPlannerRejectsStaleOrInvalidGameInputs() {
    auto runtime = makeBattleOutcomeRuntime(0);
    game::BattleRoundOutcomeResult outcome{};
    if (!makeDefenderEliminatedOutcome(runtime, outcome)) return false;
    const auto stale = outcome;
    if (!runtime.setBaseSoldierSlot(8, 2, 9)) return false;
    const auto stalePlan = game::buildBattleSettlementPlan(
        runtime, stale, false, false, 2, 0, 7, -1);
    if (!expect(stalePlan.status ==
                    game::BattleSettlementPlanStatus::stale_outcome,
                "settlement planner rejects changed outcome totals")) return false;

    auto currentRuntime = makeBattleOutcomeRuntime(0);
    game::BattleRoundOutcomeResult currentOutcome{};
    if (!makeDefenderEliminatedOutcome(currentRuntime, currentOutcome)) return false;
    const auto badSally = game::buildBattleSettlementPlan(
        currentRuntime, currentOutcome, true, true, 4, 1, 7, -1);
    const auto badArmy = game::buildBattleSettlementPlan(
        currentRuntime, currentOutcome, true, true, 2, 1, 30, -1);
    const auto badHead = game::buildBattleSettlementPlan(
        currentRuntime, currentOutcome, false, false, 2, 0, 7, 100);
    return expect(badSally.status ==
                      game::BattleSettlementPlanStatus::invalid_active_state
                      && badArmy.status ==
                      game::BattleSettlementPlanStatus::invalid_army_index
                      && badHead.status ==
                      game::BattleSettlementPlanStatus::invalid_attacker_head_base,
                  "invalid state, army and head-base inputs are rejected");
}


bool completePlannedSallyActiveOwnerTransition(
    game::MapRouteRuntime& runtime,
    game::SallyModeRuntimeState& sallyMode,
    const game::BattleSettlementPlan& plan)
{
    const auto* before = runtime.baseRuntime().base(plan.baseIndex);
    if (!plan || before == nullptr || !before->occupied()) return false;
    if (!game::battleSettlementHasSetBaseUserAction(
            plan, plan.baseIndex, plan.activeStateIndex)) {
        return before->ownerStateIndex == plan.activeStateIndex &&
            sallyMode.rawFields().modeFlag.has_value() &&
            *sallyMode.rawFields().modeFlag != 0;
    }
    const std::int32_t activeTeam =
        plan.teamIndexByState[static_cast<std::size_t>(plan.activeStateIndex)];
    const auto transition = runtime.setBaseUserOwnerTransitionWithSally(
        plan.baseIndex, plan.activeStateIndex, activeTeam, activeTeam, sallyMode);
    const auto* after = runtime.baseRuntime().base(plan.baseIndex);
    return static_cast<bool>(transition) &&
        transition.sallyHandoffStatus ==
            std::optional<game::SallyBaseBattleHandoffStatus>{
                game::SallyBaseBattleHandoffStatus::same_owner_no_battle} &&
        after != nullptr && after->ownerStateIndex == plan.activeStateIndex &&
        sallyMode.rawFields().modeFlag == std::optional<std::uint8_t>{0};
}

bool seedSallyNonzeroPendingTransfer(
    game::MapRouteRuntime& runtime,
    game::SallyModeRuntimeState& sallyMode,
    game::BattleSettlementPlan& plan)
{
    runtime = makeBattleOutcomeRuntime(0);
    constexpr std::array<std::int32_t, game::kStateCount> teams{{0, 0, 1, 1}};
    for (std::size_t state = 0; state < teams.size(); ++state) {
        if (!runtime.stateDataRuntime().setTeamIndex(
                static_cast<std::int32_t>(state), teams[state])) return false;
    }
    if (!runtime.setBaseSoldierSlot(8, 0, 0) ||
        !runtime.setBaseSoldierSlot(8, 1, 0) ||
        !runtime.setBaseSoldierSlot(8, 2, 17) ||
        !runtime.setBaseDispatchPool(8, 2, 60) ||
        !runtime.setPendingBaseSendAmount(8, 2, -7) ||
        !runtime.setRawBattleWord20(8, 77)) return false;

    const auto outcome = game::evaluateBattleRoundOutcome(runtime, 8);
    if (!outcome || outcome.outcome != game::BattleRoundOutcomeKind::
            defender_eliminated_requires_settlement) return false;

    plan = game::buildBattleSettlementPlan(
        runtime, outcome, true, true, 2, -7, 0, -1);
    if (!plan) return false;

    game::SallyModeRuntimeState::RawFields raw{};
    raw.selectedBaseIndex = 8;
    raw.modeFlag = 1;
    raw.activeStateIndex = 2;
    raw.provisionalArmyIndex = 0;
    sallyMode.restoreRawFields(raw);
    return true;
}

bool testSallyNonzeroPendingTransferAppliesInternalRuntimeWrites() {
    auto runtime = makeBattleOutcomeRuntime(0);
    game::SallyModeRuntimeState sallyMode{};
    game::BattleSettlementPlan plan{};
    if (!seedSallyNonzeroPendingTransfer(runtime, sallyMode, plan)) return false;

    // The ordered plan requests SetBaseUser(active) first. Simulate that
    // caller-owned owner transition before applying the internal transfer.
    if (!completePlannedSallyActiveOwnerTransition(runtime, sallyMode, plan)) return false;
    const auto armyBefore = runtime.armyRecordRawWords(0);
    if (!armyBefore.has_value()) return false;
    const auto applied = game::applySallyNonzeroPendingSettlementTransfer(
        runtime, sallyMode, plan);
    const auto armyAfter = runtime.armyRecordRawWords(0);
    const auto* base = runtime.baseRuntime().base(8);
    const auto& sally = sallyMode.rawFields();

    return expect(static_cast<bool>(applied) && base != nullptr &&
                      armyAfter.has_value(),
                  "caller-owned owner transition enables Sally internal transfer")
        && expect(applied.transferredPendingWord == -7 &&
                      runtime.baseSoldierSlot(8, 2) == -7 &&
                      runtime.baseDispatchPool(8, 2) == -7 &&
                      runtime.pendingBaseSendAmount(8, 2) == 0,
                  "raw negative pending word overwrites soldier and dispatch then writes zero to pending")
        && expect((*armyAfter)[0] == -1 && (*armyAfter)[1] == -1 &&
                      (*armyAfter)[2] == 0,
                  "ArmyInit performs its exact three-word partial reset")
        && expect(std::equal(armyBefore->begin() + 3, armyBefore->end(),
                             armyAfter->begin() + 3),
                  "ArmyInit preserves all eleven trailing army words")
        && expect(sally.modeFlag == std::optional<std::uint8_t>{0} &&
                      sally.rawByteA61C == std::optional<std::uint8_t>{0} &&
                      sally.rawByteA6C8 == std::optional<std::uint8_t>{0} &&
                      sally.rawWordA6AC == std::optional<std::int32_t>{-1},
                  "Sally flag and unknown Game raw fields receive exact settlement values")
        && expect(sally.provisionalArmyIndex == std::optional<std::int32_t>{0} &&
                      base->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{2} &&
                      base->rawBattleWord20 == std::optional<std::int32_t>{0},
                  "Game +0xABB8 remains stale while base +0x20 clears");
}

bool testSallyNonzeroPendingTransferRequiresOwnerTransitionFirst() {
    auto runtime = makeBattleOutcomeRuntime(0);
    game::SallyModeRuntimeState sallyMode{};
    game::BattleSettlementPlan plan{};
    if (!seedSallyNonzeroPendingTransfer(runtime, sallyMode, plan)) return false;
    const auto beforeArmy = runtime.armyRecordRawWords(0);
    const auto result = game::applySallyNonzeroPendingSettlementTransfer(
        runtime, sallyMode, plan);
    const auto afterArmy = runtime.armyRecordRawWords(0);
    const auto& sally = sallyMode.rawFields();
    return expect(result.status ==
                      game::SallyPendingTransferApplicationStatus::
                          owner_transition_required,
                  "Sally transfer refuses to duplicate the planned SetBaseUser call")
        && expect(runtime.baseSoldierSlot(8, 2) == 17 &&
                      runtime.baseDispatchPool(8, 2) == 60 &&
                      runtime.pendingBaseSendAmount(8, 2) == -7 &&
                      beforeArmy == afterArmy &&
                      sally.modeFlag == std::optional<std::uint8_t>{1} &&
                      runtime.baseRuntime().base(8)->rawBattleWord20 ==
                          std::optional<std::int32_t>{77},
                  "missing owner transition leaves all runtime and Sally fields unchanged");
}

bool testSallyNonzeroPendingTransferRejectsStalePendingWithoutMutation() {
    auto runtime = makeBattleOutcomeRuntime(0);
    game::SallyModeRuntimeState sallyMode{};
    game::BattleSettlementPlan plan{};
    if (!seedSallyNonzeroPendingTransfer(runtime, sallyMode, plan) ||
        !completePlannedSallyActiveOwnerTransition(runtime, sallyMode, plan) ||
        !runtime.setPendingBaseSendAmount(8, 2, -8)) return false;
    const auto beforeArmy = runtime.armyRecordRawWords(0);
    const auto result = game::applySallyNonzeroPendingSettlementTransfer(
        runtime, sallyMode, plan);
    const auto afterArmy = runtime.armyRecordRawWords(0);
    const auto& sally = sallyMode.rawFields();
    return expect(result.status ==
                      game::SallyPendingTransferApplicationStatus::
                          stale_runtime_state,
                  "changed raw pending value invalidates the plan")
        && expect(runtime.baseSoldierSlot(8, 2) == 17 &&
                      runtime.baseDispatchPool(8, 2) == 60 &&
                      runtime.pendingBaseSendAmount(8, 2) == -8 &&
                      beforeArmy == afterArmy &&
                      sally.modeFlag == std::optional<std::uint8_t>{0} &&
                      runtime.baseRuntime().base(8)->rawBattleWord20 ==
                          std::optional<std::int32_t>{77},
                  "stale pending rejection leaves all other runtime fields unchanged");
}

bool testSallyNonzeroPendingTransferRequiresKnownModeAndProvisionalArmy() {
    auto runtime = makeBattleOutcomeRuntime(0);
    game::SallyModeRuntimeState sallyMode{};
    game::BattleSettlementPlan plan{};
    if (!seedSallyNonzeroPendingTransfer(runtime, sallyMode, plan) ||
        !completePlannedSallyActiveOwnerTransition(runtime, sallyMode, plan)) return false;
    auto raw = sallyMode.rawFields();
    raw.provisionalArmyIndex = 1;
    sallyMode.restoreRawFields(raw);
    const auto result = game::applySallyNonzeroPendingSettlementTransfer(
        runtime, sallyMode, plan);
    return expect(result.status ==
                      game::SallyPendingTransferApplicationStatus::
                          missing_sally_state ||
                      result.status ==
                      game::SallyPendingTransferApplicationStatus::
                          stale_runtime_state,
                  "unknown or mismatched provisional army cannot be cleared")
        && expect(runtime.baseSoldierSlot(8, 2) == 17 &&
                      runtime.baseDispatchPool(8, 2) == 60 &&
                      runtime.pendingBaseSendAmount(8, 2) == -7 &&
                      runtime.baseRuntime().base(8)->rawBattleWord20 ==
                          std::optional<std::int32_t>{77},
                  "wrong Sally army index leaves base and dispatch state unchanged");
}


bool seedSallyZeroPendingCleanup(
    game::MapRouteRuntime& runtime,
    game::SallyModeRuntimeState& sallyMode,
    game::BattleSettlementPlan& plan,
    std::int32_t activeStateIndex = 2)
{
    runtime = makeBattleOutcomeRuntime(0);
    constexpr std::array<std::int32_t, game::kStateCount> teams{{0, 0, 1, 1}};
    for (std::size_t state = 0; state < teams.size(); ++state) {
        if (!runtime.stateDataRuntime().setTeamIndex(
                static_cast<std::int32_t>(state), teams[state])) return false;
    }
    if (!runtime.setBaseSoldierSlot(8, 0, 0) ||
        !runtime.setBaseSoldierSlot(8, 1, 0) ||
        !runtime.setBaseSoldierSlot(8, 2, 17) ||
        !runtime.setBaseDispatchPool(8, 2, 60) ||
        !runtime.setPendingBaseSendAmount(8, 2, 0) ||
        !runtime.setRawBattleWord20(8, 77)) return false;

    auto armyWords = runtime.armyRecordRawWords(0);
    if (!armyWords.has_value()) return false;
    (*armyWords)[0] = activeStateIndex;
    if (!runtime.restoreArmyRecordRawWords(0, *armyWords)) return false;

    const auto outcome = game::evaluateBattleRoundOutcome(runtime, 8);
    if (!outcome || outcome.outcome != game::BattleRoundOutcomeKind::
            defender_eliminated_requires_settlement) return false;

    plan = game::buildBattleSettlementPlan(
        runtime, outcome, true, true, activeStateIndex, 0, 0, -1);
    if (!plan || plan.branch != game::BattleSettlementBranch::
            sally_zero_pending_cleanup_then_capture) return false;

    game::SallyModeRuntimeState::RawFields raw{};
    raw.selectedBaseIndex = 8;
    raw.modeFlag = 1;
    raw.activeStateIndex = activeStateIndex;
    raw.provisionalArmyIndex = 0;
    sallyMode.restoreRawFields(raw);
    return true;
}

bool testSallyZeroPendingCleanupAppliesOnlyInternalWrites() {
    auto runtime = makeBattleOutcomeRuntime(0);
    game::SallyModeRuntimeState sallyMode{};
    game::BattleSettlementPlan plan{};
    if (!seedSallyZeroPendingCleanup(runtime, sallyMode, plan) ||
        !completePlannedSallyActiveOwnerTransition(runtime, sallyMode, plan)) return false;
    const auto armyBefore = runtime.armyRecordRawWords(0);
    if (!armyBefore.has_value()) return false;

    const auto applied = game::applySallyZeroPendingSettlementCleanup(
        runtime, sallyMode, plan);
    const auto armyAfter = runtime.armyRecordRawWords(0);
    const auto* base = runtime.baseRuntime().base(8);
    const auto& sally = sallyMode.rawFields();

    return expect(static_cast<bool>(applied) && armyAfter.has_value() &&
                      base != nullptr,
                  "Sally zero-pending cleanup succeeds after caller-owned owner transition")
        && expect(runtime.baseSoldierSlot(8, 2) == 17 &&
                      runtime.baseDispatchPool(8, 2) == 60 &&
                      runtime.pendingBaseSendAmount(8, 2) == 0,
                  "zero-pending cleanup preserves soldier, dispatch and pending slots")
        && expect((*armyAfter)[0] == -1 && (*armyAfter)[1] == -1 &&
                      (*armyAfter)[2] == 0 &&
                      std::equal(armyBefore->begin() + 3, armyBefore->end(),
                                 armyAfter->begin() + 3),
                  "zero-pending ArmyInit resets only the first three army words")
        && expect(sally.modeFlag == std::optional<std::uint8_t>{0} &&
                      sally.rawByteA61C == std::optional<std::uint8_t>{0} &&
                      sally.rawByteA6C8 == std::optional<std::uint8_t>{0} &&
                      sally.rawWordA6AC == std::optional<std::int32_t>{-1} &&
                      sally.provisionalArmyIndex ==
                          std::optional<std::int32_t>{0},
                  "Sally transient fields clear while provisional army index remains raw")
        && expect(base->battleAttackerStateIndex ==
                      std::optional<std::int32_t>{2} &&
                      base->rawBattleWord20 == std::optional<std::int32_t>{0} &&
                      base->ownerStateIndex == 2,
                  "cleanup clears only +0x20 and leaves ordinary capture for its caller");
}


bool testSallyZeroPendingCleanupWithoutSetBaseUserKeepsSallyModeActiveUntilCleanup() {
    auto runtime = makeBattleOutcomeRuntime(0);
    constexpr std::array<std::int32_t, game::kStateCount> teams{{0, 0, 1, 1}};
    for (std::size_t state = 0; state < teams.size(); ++state) {
        if (!runtime.stateDataRuntime().setTeamIndex(
                static_cast<std::int32_t>(state), teams[state])) return false;
    }
    if (!runtime.setBaseSoldierSlot(8, 0, 0) ||
        !runtime.setBaseSoldierSlot(8, 1, 0) ||
        !runtime.setPendingBaseSendAmount(8, 0, 0) ||
        !runtime.setRawBattleWord20(8, 77)) return false;

    auto armyWords = runtime.armyRecordRawWords(0);
    if (!armyWords.has_value()) return false;
    (*armyWords)[0] = 0;
    if (!runtime.restoreArmyRecordRawWords(0, *armyWords)) return false;

    const auto outcome = game::evaluateBattleRoundOutcome(runtime, 8);
    if (!outcome || outcome.outcome != game::BattleRoundOutcomeKind::
            defender_eliminated_requires_settlement) return false;
    const auto plan = game::buildBattleSettlementPlan(
        runtime, outcome, true, true, 0, 0, 0, -1);
    if (!expect(static_cast<bool>(plan) &&
                    plan.branch == game::BattleSettlementBranch::
                        sally_zero_pending_cleanup_then_capture &&
                    !game::battleSettlementHasSetBaseUserAction(plan, 8, 0),
                "already-active Sally owner produces zero-cleanup plan without SetBaseUser")) {
        return false;
    }

    game::SallyModeRuntimeState sallyMode{};
    sallyMode.restoreRawFields({8, static_cast<std::uint8_t>(1), 0, 0, -1});
    const auto applied = game::applySallyZeroPendingSettlementCleanup(
        runtime, sallyMode, plan);
    const auto afterArmy = runtime.armyRecordRawWords(0);
    const auto& sally = sallyMode.rawFields();
    return expect(static_cast<bool>(applied) && afterArmy.has_value(),
                  "zero cleanup accepts active Sally flag when no owner transition was planned")
        && expect((*afterArmy)[0] == -1 && (*afterArmy)[1] == -1 &&
                      (*afterArmy)[2] == 0 &&
                      sally.modeFlag == std::optional<std::uint8_t>{0},
                  "zero cleanup runs ArmyInit and clears Sally mode itself")
        && expect(runtime.baseSoldierSlot(8, 0) == 0 &&
                      runtime.pendingBaseSendAmount(8, 0) == 0 &&
                      runtime.baseRuntime().base(8)->ownerStateIndex == 0 &&
                      runtime.baseRuntime().base(8)->rawBattleWord20 ==
                          std::optional<std::int32_t>{0},
                  "no-owner-transition branch preserves current owner and zero pending slots");
}


bool testSallyZeroPendingCleanupRequiresOwnerTransitionFirst() {
    auto runtime = makeBattleOutcomeRuntime(0);
    game::SallyModeRuntimeState sallyMode{};
    game::BattleSettlementPlan plan{};
    if (!seedSallyZeroPendingCleanup(runtime, sallyMode, plan)) return false;
    const auto beforeArmy = runtime.armyRecordRawWords(0);
    const auto result = game::applySallyZeroPendingSettlementCleanup(
        runtime, sallyMode, plan);
    const auto afterArmy = runtime.armyRecordRawWords(0);
    return expect(result.status ==
                      game::SallyZeroPendingCleanupStatus::
                          owner_transition_required,
                  "zero-pending cleanup does not duplicate caller-owned SetBaseUser")
        && expect(beforeArmy == afterArmy &&
                      runtime.pendingBaseSendAmount(8, 2) == 0 &&
                      runtime.baseSoldierSlot(8, 2) == 17 &&
                      runtime.baseDispatchPool(8, 2) == 60 &&
                      runtime.baseRuntime().base(8)->rawBattleWord20 ==
                          std::optional<std::int32_t>{77} &&
                      sallyMode.rawFields().modeFlag ==
                          std::optional<std::uint8_t>{1},
                  "missing owner transition leaves Sally and runtime state untouched");
}

bool testSallyZeroPendingCleanupRejectsStalePending() {
    auto runtime = makeBattleOutcomeRuntime(0);
    game::SallyModeRuntimeState sallyMode{};
    game::BattleSettlementPlan plan{};
    if (!seedSallyZeroPendingCleanup(runtime, sallyMode, plan) ||
        !completePlannedSallyActiveOwnerTransition(runtime, sallyMode, plan) ||
        !runtime.setPendingBaseSendAmount(8, plan.activeStateIndex, 1)) return false;
    const auto beforeArmy = runtime.armyRecordRawWords(0);
    const auto result = game::applySallyZeroPendingSettlementCleanup(
        runtime, sallyMode, plan);
    const auto afterArmy = runtime.armyRecordRawWords(0);
    return expect(result.status ==
                      game::SallyZeroPendingCleanupStatus::stale_runtime_state,
                  "pending value changed after planning invalidates zero cleanup")
        && expect(beforeArmy == afterArmy &&
                      runtime.pendingBaseSendAmount(8, 2) == 1 &&
                      runtime.baseSoldierSlot(8, 2) == 17 &&
                      runtime.baseDispatchPool(8, 2) == 60 &&
                      runtime.baseRuntime().base(8)->rawBattleWord20 ==
                          std::optional<std::int32_t>{77} &&
                      sallyMode.rawFields().modeFlag ==
                          std::optional<std::uint8_t>{0},
                  "stale pending rejection leaves all other fields unchanged");
}

bool testSallyZeroPendingCleanupRequiresMatchingSallyState() {
    auto runtime = makeBattleOutcomeRuntime(0);
    game::SallyModeRuntimeState sallyMode{};
    game::BattleSettlementPlan plan{};
    if (!seedSallyZeroPendingCleanup(runtime, sallyMode, plan) ||
        !completePlannedSallyActiveOwnerTransition(runtime, sallyMode, plan)) return false;
    auto raw = sallyMode.rawFields();
    raw.provisionalArmyIndex = 1;
    sallyMode.restoreRawFields(raw);
    const auto result = game::applySallyZeroPendingSettlementCleanup(
        runtime, sallyMode, plan);
    return expect(result.status ==
                      game::SallyZeroPendingCleanupStatus::missing_sally_state,
                  "mismatched provisional army prevents zero-pending cleanup")
        && expect(runtime.baseSoldierSlot(8, 2) == 17 &&
                      runtime.baseDispatchPool(8, 2) == 60 &&
                      runtime.pendingBaseSendAmount(8, 2) == 0 &&
                      runtime.baseRuntime().base(8)->rawBattleWord20 ==
                          std::optional<std::int32_t>{77},
                  "mismatched Sally state cannot partially modify runtime");
}


bool testBattleCaptureSetBaseUserPreparationRequiresPriorCallbacks() {
    auto runtime = makeBattleOutcomeRuntime(0);
    game::BattleRoundOutcomeResult outcome{};
    if (!makeDefenderEliminatedOutcome(runtime, outcome) ||
        !runtime.setRawBattleWord20(8, 77)) return false;
    const auto plan = game::buildBattleSettlementPlan(
        runtime, outcome, false, false, 2, 0, 7, -1);
    if (!plan) return false;

    const auto result = game::prepareBattleCaptureSetBaseUserTransition(
        runtime, plan, false);
    const auto* base = runtime.baseRuntime().base(8);
    return expect(result.status ==
                      game::BattleCaptureSetBaseUserPreparationStatus::
                          capture_callbacks_not_dispatched &&
                      base != nullptr,
                  "capture transition requires prior Sound, ItemDrop and EventCheck acknowledgement")
        && expect(base->battleAttackerStateIndex ==
                      std::optional<std::int32_t>{2} &&
                      base->ownerStateIndex == 0,
                  "callback barrier rejection leaves battle marker and owner unchanged");
}

bool testBattleCapturePreparationClearsMarkerAndReturnsSetBaseUserPhaseOne() {
    auto runtime = makeBattleOutcomeRuntime(0);
    game::BattleRoundOutcomeResult outcome{};
    if (!makeDefenderEliminatedOutcome(runtime, outcome) ||
        !runtime.setRawBattleWord20(8, 77)) return false;
    const auto plan = game::buildBattleSettlementPlan(
        runtime, outcome, false, false, 2, 0, 7, -1);
    if (!plan) return false;

    const auto result = game::prepareBattleCaptureSetBaseUserTransition(
        runtime, plan, true);
    const auto* base = runtime.baseRuntime().base(8);
    return expect(static_cast<bool>(result) && base != nullptr &&
                      result.battleAttackerMarkerCleared,
                  "confirmed pre-capture callback barrier advances to SetBaseUser phase one")
        && expect(result.setBaseUser.status ==
                      game::SetBaseUserNotificationStatus::success &&
                      result.setBaseUser.previousOwnerStateIndex == 0 &&
                      result.setBaseUser.newOwnerStateIndex == 2,
                  "prepared SetBaseUser token retains old owner and attacker target")
        && expect(result.setBaseUser.notifications.eventCheck.has_value() &&
                      result.setBaseUser.notifications.popupSetIn.has_value(),
                  "SetBaseUser EventCheck and PopupSetIn remain explicit caller requests")
        && expect(base->battleAttackerStateIndex ==
                      std::optional<std::int32_t>{-1} &&
                      base->ownerStateIndex == 0,
                  "battle marker clears before phase two while ownership is still untouched");
}

bool testBattleCapturePreparationAfterSallyZeroCleanupUsesActiveOwnerAsPreviousOwner() {
    auto runtime = makeBattleOutcomeRuntime(0);
    game::SallyModeRuntimeState sallyMode{};
    game::BattleSettlementPlan plan{};
    if (!seedSallyZeroPendingCleanup(runtime, sallyMode, plan, 1) ||
        !runtime.setBaseOwnerStateIndex(8, plan.activeStateIndex)) return false;
    sallyMode.setModeFlag(0);

    const auto cleanup = game::applySallyZeroPendingSettlementCleanup(
        runtime, sallyMode, plan);
    if (!expect(static_cast<bool>(cleanup),
                "Sally zero-pending internal cleanup completes before ordinary capture")) {
        return false;
    }

    const auto prepared = game::prepareBattleCaptureSetBaseUserTransition(
        runtime, plan, true, &sallyMode);
    const auto* base = runtime.baseRuntime().base(8);
    return expect(static_cast<bool>(prepared) && base != nullptr,
                  "Sally zero-pending path enters the ordinary SetBaseUser continuation")
        && expect(prepared.setBaseUser.previousOwnerStateIndex == 1 &&
                      prepared.setBaseUser.newOwnerStateIndex == 2 &&
                      prepared.setBaseUser.notifications.eventCheck.has_value(),
                  "second SetBaseUser transition uses active Sally owner as its previous owner")
        && expect(base->ownerStateIndex == 1 &&
                      base->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{-1} &&
                      base->rawBattleWord20 == std::optional<std::int32_t>{0},
                  "Sally cleanup remains applied while ordinary owner write awaits phase two");
}

bool testBattleCapturePreparationRejectsUnfinishedSallyZeroCleanup() {
    auto runtime = makeBattleOutcomeRuntime(0);
    game::SallyModeRuntimeState sallyMode{};
    game::BattleSettlementPlan plan{};
    if (!seedSallyZeroPendingCleanup(runtime, sallyMode, plan, 1) ||
        !runtime.setBaseOwnerStateIndex(8, plan.activeStateIndex)) return false;

    const auto result = game::prepareBattleCaptureSetBaseUserTransition(
        runtime, plan, true, &sallyMode);
    const auto* base = runtime.baseRuntime().base(8);
    return expect(result.status ==
                      game::BattleCaptureSetBaseUserPreparationStatus::
                          stale_runtime_state &&
                      base != nullptr,
                  "ordinary capture cannot start before Sally zero cleanup has completed")
        && expect(base->battleAttackerStateIndex ==
                      std::optional<std::int32_t>{2} &&
                      base->rawBattleWord20 == std::optional<std::int32_t>{77} &&
                      sallyMode.rawFields().modeFlag ==
                          std::optional<std::uint8_t>{1},
                  "unfinished Sally branch leaves the battle marker, +0x20 and mode unchanged");
}

bool testBattleCapturePreparationRejectsStaleBattleSnapshot() {
    auto runtime = makeBattleOutcomeRuntime(0);
    game::BattleRoundOutcomeResult outcome{};
    if (!makeDefenderEliminatedOutcome(runtime, outcome) ||
        !runtime.setRawBattleWord20(8, 77)) return false;
    const auto plan = game::buildBattleSettlementPlan(
        runtime, outcome, false, false, 2, 0, 7, -1);
    if (!plan || !runtime.setBaseSoldierSlot(8, 2, 9)) return false;

    const auto result = game::prepareBattleCaptureSetBaseUserTransition(
        runtime, plan, true);
    const auto* base = runtime.baseRuntime().base(8);
    return expect(result.status ==
                      game::BattleCaptureSetBaseUserPreparationStatus::
                          stale_runtime_state &&
                      base != nullptr,
                  "changed soldier snapshot invalidates battle capture preparation")
        && expect(base->battleAttackerStateIndex ==
                      std::optional<std::int32_t>{2} &&
                      base->ownerStateIndex == 0,
                  "stale battle capture plan cannot clear the attacker marker or change owner");
}


bool testBattleCaptureSetBaseUserPhaseTwoUsesExistingNotificationBarrier() {
    auto runtime = makeBattleCaptureSetBaseUserRuntime();
    const auto outcome = game::evaluateBattleRoundOutcome(runtime, 8);
    if (!outcome || outcome.outcome != game::BattleRoundOutcomeKind::
            defender_eliminated_requires_settlement) return false;
    const auto plan = game::buildBattleSettlementPlan(
        runtime, outcome, false, false, 2, 0, -1, -1);
    if (!plan) return false;
    const auto prepared = game::prepareBattleCaptureSetBaseUserTransition(
        runtime, plan, true);
    if (!prepared) return false;

    const std::array<std::int32_t, game::kStateCount> soldiers{{20, 10, 30, 40}};
    const std::array<std::int32_t, game::kStateCount> timers{{0, 0, 0, 0}};
    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({8, static_cast<std::uint8_t>(0), 2, -1, -1});
    const auto blocked = game::applyBattleCaptureSetBaseUserAfterNotifications(
        runtime, prepared, false, 2, 2, 0x0f, soldiers, timers, sally);
    const auto* afterBlocked = runtime.baseRuntime().base(8);
    if (!expect(blocked.status ==
                    game::BattleCaptureSetBaseUserPhaseTwoStatus::
                        set_base_user_apply_failed &&
                    blocked.applyStatus ==
                    game::SetBaseUserTransitionApplyStatus::notifications_not_dispatched &&
                    afterBlocked != nullptr,
                "SetBaseUser phase two preserves its EventCheck/PopupSetIn acknowledgement gate")) {
        return false;
    }
    if (!expect(afterBlocked->ownerStateIndex == 0 &&
                    afterBlocked->battleAttackerStateIndex ==
                        std::optional<std::int32_t>{-1},
                "missing SetBaseUser notifications leave the old owner and cleared battle marker intact")) {
        return false;
    }

    const auto applied = game::applyBattleCaptureSetBaseUserAfterNotifications(
        runtime, prepared, true, 2, 2, 0x0f, soldiers, timers, sally);
    const auto* afterApplied = runtime.baseRuntime().base(8);
    return expect(static_cast<bool>(applied) && afterApplied != nullptr,
                  "acknowledged SetBaseUser notifications permit phase two (apply status " +
                      std::to_string(static_cast<int>(applied.applyStatus)) + ")")
        && expect(applied.setBaseUser.previousOwnerStateIndex == 0 &&
                      applied.setBaseUser.newOwnerStateIndex == 2 &&
                      afterApplied->ownerStateIndex == 2,
                  "phase two applies the attacker owner through the existing MapRouteRuntime transition");
}

bool testOrdinaryBattleCaptureCompletesTwoPhaseOwnerAndPostCaptureChain() {
    auto runtime = makeBattleCaptureSetBaseUserRuntime();
    const auto outcome = game::evaluateBattleRoundOutcome(runtime, 8);
    if (!expect(static_cast<bool>(outcome) &&
                    outcome.outcome == game::BattleRoundOutcomeKind::
                        defender_eliminated_requires_settlement,
                "ordinary capture fixture starts at defender-eliminated outcome")) {
        return false;
    }

    const auto plan = game::buildBattleSettlementPlan(
        runtime, outcome, false, false, 2, 0, -1, -1);
    if (!expect(static_cast<bool>(plan) &&
                    plan.branch == game::BattleSettlementBranch::ordinary_capture &&
                    plan.actionCount == 8,
                "non-Sally outcome selects exactly the eight-action capture sequence")) {
        return false;
    }

    const auto& actions = plan.actions;
    if (!expect(actions[0].kind ==
                    game::BattleSettlementActionKind::play_capture_sound &&
                    actions[0].arg0 == 4 &&
                    actions[1].kind ==
                    game::BattleSettlementActionKind::item_drop &&
                    actions[1].arg0 == 8 &&
                    actions[2].kind ==
                    game::BattleSettlementActionKind::event_check &&
                    actions[2].arg0 == 8 && actions[2].arg1 == 2 &&
                    actions[2].arg2 == 4 && actions[2].arg3 == 2 &&
                    actions[3].kind ==
                    game::BattleSettlementActionKind::write_base_word &&
                    actions[3].arg0 == 8 && actions[3].arg1 == 0x1C &&
                    actions[3].arg2 == -1,
                "Sound, ItemDrop, EventCheck(2,4) and attacker-marker clear retain native order")) {
        return false;
    }
    if (!expect(actions[4].kind ==
                    game::BattleSettlementActionKind::set_base_user &&
                    actions[4].arg0 == 8 && actions[4].arg1 == 2 &&
                    actions[5].kind ==
                    game::BattleSettlementActionKind::event_check &&
                    actions[5].arg0 == 8 && actions[5].arg1 == 2 &&
                    actions[5].arg2 == 6 && actions[5].arg3 == 2 &&
                    actions[6].kind ==
                    game::BattleSettlementActionKind::assign_attacker_head_base &&
                    actions[6].arg0 == 2 && actions[6].arg1 == 8 &&
                    actions[7].kind ==
                    game::BattleSettlementActionKind::event_check &&
                    actions[7].arg0 == 8 && actions[7].arg1 == 2 &&
                    actions[7].arg2 == 5 && actions[7].arg3 == 2,
                "SetBaseUser, post-capture EventCheck(2,6), head assignment and EventCheck(2,5) retain order")) {
        return false;
    }

    const auto blockedPreparation =
        game::prepareBattleCaptureSetBaseUserTransition(runtime, plan, false);
    const auto* afterBlockedPreparation = runtime.baseRuntime().base(8);
    if (!expect(blockedPreparation.status ==
                    game::BattleCaptureSetBaseUserPreparationStatus::
                        capture_callbacks_not_dispatched &&
                    afterBlockedPreparation != nullptr &&
                    afterBlockedPreparation->ownerStateIndex == 0 &&
                    afterBlockedPreparation->battleAttackerStateIndex ==
                        std::optional<std::int32_t>{2},
                "capture cannot cross the Sound/ItemDrop/EventCheck(2,4) barrier early")) {
        return false;
    }

    const auto prepared =
        game::prepareBattleCaptureSetBaseUserTransition(runtime, plan, true);
    const auto* afterPreparation = runtime.baseRuntime().base(8);
    if (!expect(static_cast<bool>(prepared) && afterPreparation != nullptr &&
                    prepared.setBaseUser.notifications.eventCheck.has_value() &&
                    prepared.setBaseUser.notifications.popupSetIn.has_value(),
                "phase one prepares the second EventCheck/PopupSetIn notification barrier")) {
        return false;
    }
    if (!expect(prepared.setBaseUser.notifications.eventCheck->eventType == 4 &&
                    prepared.setBaseUser.notifications.eventCheck->eventCode == 5 &&
                    prepared.setBaseUser.notifications.eventCheck->newOwnerStateIndex == 2 &&
                    prepared.setBaseUser.notifications.eventCheck->argument3 == 0 &&
                    prepared.setBaseUser.notifications.popupSetIn->baseIndex == 8 &&
                    prepared.setBaseUser.notifications.popupSetIn->baseTypeIndex == 1 &&
                    prepared.setBaseUser.notifications.popupSetIn->newOwnerStateIndex == 2,
                "phase-one notifications carry exact native owner/base arguments")) {
        return false;
    }
    if (!expect(afterPreparation->ownerStateIndex == 0 &&
                    afterPreparation->battleAttackerStateIndex ==
                        std::optional<std::int32_t>{-1},
                "phase one clears +0x1C but does not write the new owner")) {
        return false;
    }

    const std::array<std::int32_t, game::kStateCount> soldiers{{20, 10, 30, 40}};
    const std::array<std::int32_t, game::kStateCount> timers{{0, 0, 0, 0}};
    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({8, static_cast<std::uint8_t>(0), 2, -1, -1});

    const auto blockedPhaseTwo =
        game::applyBattleCaptureSetBaseUserAfterNotifications(
            runtime, prepared, false, 2, 2, 0x0f, soldiers, timers, sally);
    const auto* afterBlockedPhaseTwo = runtime.baseRuntime().base(8);
    if (!expect(blockedPhaseTwo.applyStatus ==
                    game::SetBaseUserTransitionApplyStatus::notifications_not_dispatched &&
                    afterBlockedPhaseTwo != nullptr &&
                    afterBlockedPhaseTwo->ownerStateIndex == 0,
                "phase two cannot mutate ownership before EventCheck(4,5)/PopupSetIn")) {
        return false;
    }

    const auto phaseTwo =
        game::applyBattleCaptureSetBaseUserAfterNotifications(
            runtime, prepared, true, 2, 2, 0x0f, soldiers, timers, sally);
    const auto* afterPhaseTwo = runtime.baseRuntime().base(8);
    if (!expect(static_cast<bool>(phaseTwo) && afterPhaseTwo != nullptr &&
                    phaseTwo.setBaseUser.previousOwnerStateIndex == 0 &&
                    phaseTwo.setBaseUser.newOwnerStateIndex == 2 &&
                    afterPhaseTwo->ownerStateIndex == 2,
                "acknowledged phase two changes the owner from defender 0 to attacker 2")) {
        return false;
    }

    const auto stateWrites =
        runtime.applySetNewHeadStateWrites(phaseTwo.setBaseUser);
    if (!expect(static_cast<bool>(stateWrites),
                "SetNewHead state writes are applied before phase-three continuation")) {
        return false;
    }
    const auto phaseThree =
        runtime.continueSetBaseUserTransitionAfterSetNewHead(
            phaseTwo.setBaseUser, false);
    if (!expect(static_cast<bool>(phaseThree) &&
                    phaseThree.sortedBaseRefreshPending &&
                    phaseThree.bgm.status ==
                        game::SetBaseUserBgmRequestStatus::skipped_mode_flag_two,
                "phase three completes Field-HQ/ArmySpeed and records the explicit BGM skip")) {
        return false;
    }

    const auto completed = game::completeBattleCaptureAfterSetBaseUser(
        runtime, plan, prepared, phaseTwo.setBaseUser, phaseThree, false);
    if (!expect(static_cast<bool>(completed) && completed.hasEventCheck26 &&
                    completed.eventCheck26.kind ==
                        game::BattleSettlementActionKind::event_check &&
                    completed.eventCheck26.arg0 == 8 &&
                    completed.eventCheck26.arg1 == 2 &&
                    completed.eventCheck26.arg2 == 6 &&
                    completed.eventCheck26.arg3 == 2,
                "battle EventCheck(2,6) is released only after sorted-base refresh")) {
        return false;
    }

    const auto blockedHead =
        game::applyBattleCaptureAttackerHeadBaseAfterEventCheck26(
            runtime, plan, completed, false);
    if (!expect(blockedHead.status ==
                    game::BattleCaptureAttackerHeadBaseApplyStatus::
                        event_check26_not_dispatched &&
                    runtime.stateDataRuntime().mainHeadBaseIndex(2) ==
                        std::optional<std::int32_t>{-1},
                "attacker head-base write waits for EventCheck(2,6) acknowledgement")) {
        return false;
    }

    const auto headCompletion =
        game::applyBattleCaptureAttackerHeadBaseAfterEventCheck26(
            runtime, plan, completed, true);
    return expect(static_cast<bool>(headCompletion) &&
                      headCompletion.hasEventCheck25 &&
                      headCompletion.eventCheck25.arg0 == 8 &&
                      headCompletion.eventCheck25.arg1 == 2 &&
                      headCompletion.eventCheck25.arg2 == 5 &&
                      headCompletion.eventCheck25.arg3 == 2,
                  "attacker head-base continuation returns the final EventCheck(2,5) request")
        && expect(runtime.stateDataRuntime().mainHeadBaseIndex(2) ==
                      std::optional<std::int32_t>{8},
                  "ordinary capture assigns the captured base as attacker's head base")
        && expect(runtime.baseRuntime().base(8)->ownerStateIndex == 2 &&
                      runtime.baseRuntime().base(8)->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{-1},
                  "ordinary capture completes with attacker ownership and cleared battle marker");
}

bool testBattleCaptureSetBaseUserCompletionPreservesPostOwnerOrder() {
    auto runtime = makeBattleCaptureSetBaseUserRuntime();
    const auto outcome = game::evaluateBattleRoundOutcome(runtime, 8);
    if (!outcome) return false;
    const auto plan = game::buildBattleSettlementPlan(
        runtime, outcome, false, false, 2, 0, -1, -1);
    if (!plan) return false;
    const auto prepared = game::prepareBattleCaptureSetBaseUserTransition(
        runtime, plan, true);
    if (!prepared) return false;
    const std::array<std::int32_t, game::kStateCount> soldiers{{20, 10, 30, 40}};
    const std::array<std::int32_t, game::kStateCount> timers{{0, 0, 0, 0}};
    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({8, static_cast<std::uint8_t>(0), 2, -1, -1});
    const auto phaseTwo = game::applyBattleCaptureSetBaseUserAfterNotifications(
        runtime, prepared, true, 2, 2, 0x0f, soldiers, timers, sally);
    if (!phaseTwo) return false;
    const auto stateWrites = runtime.applySetNewHeadStateWrites(phaseTwo.setBaseUser);
    if (!expect(static_cast<bool>(stateWrites),
                "SetBaseUser applies its previous-owner SetNewHead writes first")) return false;
    const auto phaseThree = runtime.continueSetBaseUserTransitionAfterSetNewHead(
        phaseTwo.setBaseUser, false);
    if (!expect(static_cast<bool>(phaseThree) && phaseThree.sortedBaseRefreshPending,
                "SetBaseUser phase three completes Field-HQ/ArmySpeed and returns sorted refresh")) {
        return false;
    }
    if (!expect(phaseThree.bgm.status ==
                    game::SetBaseUserBgmRequestStatus::skipped_mode_flag_two,
                "test mode explicitly skips BGM rather than fabricating playback")) return false;

    const auto completed = game::completeBattleCaptureAfterSetBaseUser(
        runtime, plan, prepared, phaseTwo.setBaseUser, phaseThree, false);
    if (!expect(static_cast<bool>(completed) && completed.hasEventCheck26,
                "battle EventCheck(2,6) is released only after SetBaseUser's sorted refresh")) {
        return false;
    }
    const auto afterNoAck = game::applyBattleCaptureAttackerHeadBaseAfterEventCheck26(
        runtime, plan, completed, false);
    if (!expect(afterNoAck.status ==
                    game::BattleCaptureAttackerHeadBaseApplyStatus::
                        event_check26_not_dispatched,
                "attacker head-base write waits for EventCheck(2,6) acknowledgement")) {
        return false;
    }
    const auto headWrite = game::applyBattleCaptureAttackerHeadBaseAfterEventCheck26(
        runtime, plan, completed, true);
    const auto attackerHead = runtime.stateDataRuntime().mainHeadBaseIndex(2);
    return expect(static_cast<bool>(headWrite) && headWrite.hasEventCheck25 &&
                      headWrite.eventCheck25.kind ==
                          game::BattleSettlementActionKind::event_check &&
                      headWrite.eventCheck25.arg1 == 2 &&
                      headWrite.eventCheck25.arg2 == 5 &&
                      headWrite.eventCheck25.arg3 == 2,
                  "EventCheck(2,5) is returned after the attacker main-head write")
        && expect(attackerHead == std::optional<std::int32_t>{8},
                  "conditional attacker STATE_DATA +0x04 write assigns the captured base");
}



bool testSallyNonzeroPendingCompletesHandoffAndBypassesCapture() {
    game::MapState map{};
    map.bases[5].baseTypeIndex = 1;
    map.bases[5].neighborBaseIndices[1] = 8;
    map.bases[8].baseTypeIndex = 1;
    map.bases[8].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map), 1);
    constexpr std::array<std::int32_t, game::kStateCount> teams{{0, 0, 1, 1}};
    const std::array<std::int32_t, game::kStateCount> soldierTotals{{0, 0, 0, 0}};
    const std::array<std::int32_t, game::kStateCount> speedTimers{{0, 0, 0, 0}};
    for (std::size_t state = 0; state < teams.size(); ++state) {
        const auto index = static_cast<std::int32_t>(state);
        if (!runtime.stateDataRuntime().setTeamIndex(index, teams[state]) ||
            !runtime.stateDataRuntime().setMainHeadBaseIndex(index, -1) ||
            !runtime.stateDataRuntime().setFieldHqBaseIndex(index, -1) ||
            !runtime.stateDataRuntime().setFieldHqDurationSlot8(index, 0)) {
            return false;
        }
    }
    if (!runtime.configureArmySlot(0, 2, 5) ||
        !runtime.setBaseSoldierSlot(8, 0, 0) ||
        !runtime.setBaseSoldierSlot(8, 1, 0) ||
        !runtime.setBaseSoldierSlot(8, 2, 17) ||
        !runtime.setBaseSoldierSlot(8, 3, 5) ||
        !runtime.setBaseSoldierSlot(8, 4, 0) ||
        !runtime.setBaseDispatchPool(8, 2, 60) ||
        !runtime.setPendingBaseSendAmount(8, 2, -7) ||
        !runtime.setBattleAttackerStateIndex(8, 2) ||
        !runtime.setRawBattleWord20(8, 77)) return false;

    const auto outcome = game::evaluateBattleRoundOutcome(runtime, 8);
    if (!expect(static_cast<bool>(outcome) &&
                    outcome.outcome == game::BattleRoundOutcomeKind::
                        defender_eliminated_requires_settlement &&
                    outcome.attackerStateIndex == 2 &&
                    outcome.defenderStateIndex == 0,
                "Sally nonzero fixture starts from a valid defender-eliminated battle")) {
        return false;
    }

    const auto plan = game::buildBattleSettlementPlan(
        runtime, outcome, true, true, 2, -7, 0, -1);
    if (!expect(static_cast<bool>(plan) &&
                    plan.branch == game::BattleSettlementBranch::
                        sally_nonzero_pending_transfer &&
                    game::battleSettlementHasSetBaseUserAction(plan, 8, 2),
                "nonzero pending selects the Sally transfer branch with an owner handoff")) {
        return false;
    }

    bool hasCaptureCallback = false;
    bool hasSecondSetBaseUser = false;
    for (std::size_t index = 0; index < plan.actionCount; ++index) {
        const auto& action = plan.actions[index];
        hasCaptureCallback = hasCaptureCallback ||
            action.kind == game::BattleSettlementActionKind::play_capture_sound ||
            action.kind == game::BattleSettlementActionKind::item_drop ||
            action.kind == game::BattleSettlementActionKind::event_check;
        hasSecondSetBaseUser = hasSecondSetBaseUser ||
            (action.kind == game::BattleSettlementActionKind::set_base_user &&
             action.arg1 == plan.attackerStateIndex &&
             action.arg1 != plan.activeStateIndex);
    }
    if (!expect(!hasCaptureCallback && !hasSecondSetBaseUser,
                "Sally nonzero branch does not schedule ordinary capture callbacks or attacker capture")) {
        return false;
    }

    game::SallyModeRuntimeState sallyMode{};
    sallyMode.restoreRawFields(
        {8, static_cast<std::uint8_t>(1), 2, 0, -1});

    // The branch's optional SetBaseUser(active) runs first, including its Sally
    // SetBattle attempt and mode-flag clear.
    const auto firstPrepared = runtime.prepareSetBaseUserTransition(8, 2);
    if (!expect(static_cast<bool>(firstPrepared) &&
                    firstPrepared.notifications.eventCheck.has_value() &&
                    firstPrepared.notifications.popupSetIn.has_value(),
                "Sally transfer owner handoff produces the native SetBaseUser notification requests")) {
        return false;
    }
    const auto firstPhaseTwo = runtime.applySetBaseUserTransitionAfterNotifications(
        firstPrepared, true, 2, 2, 0x0f,
        soldierTotals, speedTimers, sallyMode);
    const auto* afterOwner = runtime.baseRuntime().base(8);
    if (!expect(static_cast<bool>(firstPhaseTwo) && afterOwner != nullptr &&
                    firstPhaseTwo.ownership.sallyHandoffStatus ==
                        std::optional<game::SallyBaseBattleHandoffStatus>{
                            game::SallyBaseBattleHandoffStatus::same_owner_no_battle} &&
                    afterOwner->ownerStateIndex == 2 &&
                    sallyMode.rawFields().modeFlag ==
                        std::optional<std::uint8_t>{0},
                "first SetBaseUser completes the same-owner Sally handoff and clears mode")) {
        return false;
    }
    if (!expect(runtime.stateBaseTypeCounter(0, 1) ==
                    std::optional<std::int32_t>{0} &&
                runtime.stateBaseTypeCounter(2, 1) ==
                    std::optional<std::int32_t>{1},
                "Sally SetBaseUser transfers the base-type counter to active owner 2")) {
        return false;
    }

    const auto headWrites = runtime.applySetNewHeadStateWrites(firstPhaseTwo);
    if (!expect(static_cast<bool>(headWrites),
                "Sally SetBaseUser applies its SetNewHead state write phase")) return false;
    const auto phaseThree = runtime.continueSetBaseUserTransitionAfterSetNewHead(
        firstPhaseTwo, firstPhaseTwo.setNewHeadSelection.eventCheck.has_value());
    if (!expect(static_cast<bool>(phaseThree) && phaseThree.sortedBaseRefreshPending &&
                    phaseThree.bgm.status ==
                        game::SetBaseUserBgmRequestStatus::skipped_mode_flag_two,
                "Sally SetBaseUser completes Field-HQ/ArmySpeed and its BGM skip path")) {
        return false;
    }
    if (!expect(runtime.updateSortedBaseData() ==
                    game::SortedBaseDataUpdateStatus::success,
                "Sally owner handoff completes sorted-base refresh before ArmyInit")) {
        return false;
    }

    const auto armyBefore = runtime.armyRecordRawWords(0);
    if (!armyBefore.has_value()) return false;
    const auto transfer = game::applySallyNonzeroPendingSettlementTransfer(
        runtime, sallyMode, plan);
    const auto armyAfter = runtime.armyRecordRawWords(0);
    const auto* finalBase = runtime.baseRuntime().base(8);
    return expect(static_cast<bool>(transfer) && armyAfter.has_value() &&
                      finalBase != nullptr,
                  "nonzero pending transfer applies after the completed Sally owner handoff")
        && expect(transfer.transferredPendingWord == -7 &&
                      runtime.baseSoldierSlot(8, 2) == -7 &&
                      runtime.baseDispatchPool(8, 2) == -7 &&
                      runtime.pendingBaseSendAmount(8, 2) == 0,
                  "the raw negative pending word overwrites soldier/dispatch and pending is written to zero")
        && expect((*armyAfter)[0] == -1 && (*armyAfter)[1] == -1 &&
                      (*armyAfter)[2] == 0 &&
                      std::equal(armyBefore->begin() + 3, armyBefore->end(),
                                 armyAfter->begin() + 3),
                  "partial ArmyInit resets only the first three provisional ArmyData words")
        && expect(sallyMode.rawFields().modeFlag ==
                      std::optional<std::uint8_t>{0} &&
                      sallyMode.rawFields().provisionalArmyIndex ==
                      std::optional<std::int32_t>{0} &&
                      finalBase->battleAttackerStateIndex ==
                      std::optional<std::int32_t>{2} &&
                      finalBase->rawBattleWord20 ==
                      std::optional<std::int32_t>{0},
                  "Sally transient state clears while +0xABB8 and attacker marker remain")
        && expect(finalBase->ownerStateIndex == 2 &&
                      runtime.stateBaseTypeCounter(0, 1) ==
                      std::optional<std::int32_t>{0} &&
                      runtime.stateBaseTypeCounter(2, 1) ==
                      std::optional<std::int32_t>{1},
                  "nonzero Sally transfer leaves active owner in place and never enters ordinary capture");
}

bool testSallyZeroPendingCompletesBothOwnerTransitionsAndBattleCapture() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 1;
    map.bases[8].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map), 1);

    constexpr std::array<std::int32_t, game::kStateCount> teams{{0, 0, 1, 1}};
    const std::array<std::int32_t, game::kStateCount> soldierTotals{{0, 0, 0, 0}};
    const std::array<std::int32_t, game::kStateCount> speedTimers{{0, 0, 0, 0}};
    for (std::size_t state = 0; state < teams.size(); ++state) {
        const auto index = static_cast<std::int32_t>(state);
        if (!runtime.stateDataRuntime().setTeamIndex(index, teams[state]) ||
            !runtime.stateDataRuntime().setMainHeadBaseIndex(index, -1) ||
            !runtime.stateDataRuntime().setFieldHqBaseIndex(index, -1) ||
            !runtime.stateDataRuntime().setFieldHqDurationSlot8(index, 0)) {
            return false;
        }
    }

    if (!runtime.configureArmySlot(0, 1, 7) ||
        !runtime.setBaseSoldierSlot(8, 0, 0) ||
        !runtime.setBaseSoldierSlot(8, 1, 0) ||
        !runtime.setBaseSoldierSlot(8, 2, 17) ||
        !runtime.setBaseSoldierSlot(8, 3, 5) ||
        !runtime.setBaseSoldierSlot(8, 4, 0) ||
        !runtime.setBaseDispatchPool(8, 2, 60) ||
        !runtime.setPendingBaseSendAmount(8, 1, 0) ||
        !runtime.setBattleAttackerStateIndex(8, 2) ||
        !runtime.setRawBattleWord20(8, 77)) {
        return false;
    }

    const auto outcome = game::evaluateBattleRoundOutcome(runtime, 8);
    if (!expect(static_cast<bool>(outcome) &&
                    outcome.outcome == game::BattleRoundOutcomeKind::
                        defender_eliminated_requires_settlement &&
                    outcome.attackerStateIndex == 2 &&
                    outcome.defenderStateIndex == 0,
                "Sally fixture produces the same confirmed defender-eliminated battle outcome")) {
        return false;
    }

    const auto plan = game::buildBattleSettlementPlan(
        runtime, outcome, true, true, 1, 0, 0, -1);
    if (!expect(static_cast<bool>(plan) &&
                    plan.branch == game::BattleSettlementBranch::
                        sally_zero_pending_cleanup_then_capture &&
                    game::battleSettlementHasSetBaseUserAction(plan, 8, 1),
                "Sally zero-pending plan records its first owner transition before cleanup")) {
        return false;
    }

    game::SallyModeRuntimeState sallyMode{};
    sallyMode.restoreRawFields(
        {8, static_cast<std::uint8_t>(1), 1, 0, -1});

    // First SetBaseUser: defender owner 0 -> Sally active owner 1.
    const auto firstPrepared = runtime.prepareSetBaseUserTransition(8, 1);
    if (!expect(static_cast<bool>(firstPrepared) &&
                    firstPrepared.notifications.eventCheck.has_value() &&
                    firstPrepared.notifications.popupSetIn.has_value(),
                "first SetBaseUser returns EventCheck(4,5) then PopupSetIn requests")) {
        return false;
    }
    const auto firstPhaseTwo = runtime.applySetBaseUserTransitionAfterNotifications(
        firstPrepared, true, 1, 2, 0x0f,
        soldierTotals, speedTimers, sallyMode);
    const auto* afterFirstOwner = runtime.baseRuntime().base(8);
    if (!expect(static_cast<bool>(firstPhaseTwo) &&
                    firstPhaseTwo.ownership.sallyHandoffStatus ==
                        std::optional<game::SallyBaseBattleHandoffStatus>{
                            game::SallyBaseBattleHandoffStatus::same_owner_no_battle} &&
                    afterFirstOwner != nullptr &&
                    afterFirstOwner->ownerStateIndex == 1 &&
                    sallyMode.rawFields().modeFlag ==
                        std::optional<std::uint8_t>{0},
                "first owner transition runs Sally SetBattle same-owner path and clears mode")) {
        return false;
    }
    if (!expect(runtime.stateBaseTypeCounter(0, 1) ==
                    std::optional<std::int32_t>{0} &&
                runtime.stateBaseTypeCounter(1, 1) ==
                    std::optional<std::int32_t>{1},
                "first SetBaseUser moves the base-type counter from owner 0 to owner 1")) {
        return false;
    }

    const auto firstHeadWrites =
        runtime.applySetNewHeadStateWrites(firstPhaseTwo);
    if (!expect(static_cast<bool>(firstHeadWrites),
                "first SetBaseUser applies its SetNewHead state write phase")) {
        return false;
    }
    const auto firstPhaseThree =
        runtime.continueSetBaseUserTransitionAfterSetNewHead(
            firstPhaseTwo, firstPhaseTwo.setNewHeadSelection.eventCheck.has_value());
    if (!expect(static_cast<bool>(firstPhaseThree) &&
                    firstPhaseThree.sortedBaseRefreshPending &&
                    firstPhaseThree.bgm.status ==
                        game::SetBaseUserBgmRequestStatus::skipped_mode_flag_two,
                "first SetBaseUser completes Field-HQ/ArmySpeed and skips BGM by mode flag")) {
        return false;
    }
    if (!expect(runtime.updateSortedBaseData() ==
                    game::SortedBaseDataUpdateStatus::success,
                "first SetBaseUser completes its sorted-base refresh before battle cleanup")) {
        return false;
    }

    // Model the active state's now-current main-head reference before its later loss.
    if (!runtime.stateDataRuntime().setMainHeadBaseIndex(1, 8)) return false;

    const auto sallyCleanup =
        game::applySallyZeroPendingSettlementCleanup(runtime, sallyMode, plan);
    const auto armyAfterCleanup = runtime.armyRecordRawWords(0);
    if (!expect(static_cast<bool>(sallyCleanup) && armyAfterCleanup.has_value(),
                "Sally zero-pending internal cleanup follows the completed first SetBaseUser")) {
        return false;
    }
    if (!expect((*armyAfterCleanup)[0] == -1 &&
                    (*armyAfterCleanup)[1] == -1 &&
                    (*armyAfterCleanup)[2] == 0 &&
                    runtime.pendingBaseSendAmount(8, 1) == 0 &&
                    runtime.baseSoldierSlot(8, 2) == 17 &&
                    runtime.baseDispatchPool(8, 2) == 60 &&
                    runtime.baseRuntime().base(8)->rawBattleWord20 ==
                        std::optional<std::int32_t>{0},
                "Sally cleanup resets only the provisional ArmyData row and battle word")) {
        return false;
    }

    // Ordinary capture resumes only after the external pre-capture callback barrier.
    const auto capturePrepared =
        game::prepareBattleCaptureSetBaseUserTransition(
            runtime, plan, true, &sallyMode);
    if (!expect(static_cast<bool>(capturePrepared) &&
                    capturePrepared.setBaseUser.previousOwnerStateIndex == 1 &&
                    capturePrepared.setBaseUser.newOwnerStateIndex == 2 &&
                    capturePrepared.setBaseUser.notifications.eventCheck.has_value() &&
                    capturePrepared.setBaseUser.notifications.popupSetIn.has_value(),
                "ordinary capture prepares its second SetBaseUser transition from Sally owner 1 to attacker 2")) {
        return false;
    }

    const auto capturePhaseTwo =
        game::applyBattleCaptureSetBaseUserAfterNotifications(
            runtime, capturePrepared, true, 1, 2, 0x0f,
            soldierTotals, speedTimers, sallyMode);
    const auto* afterCaptureOwner = runtime.baseRuntime().base(8);
    if (!expect(static_cast<bool>(capturePhaseTwo) && afterCaptureOwner != nullptr &&
                    capturePhaseTwo.setBaseUser.previousOwnerStateIndex == 1 &&
                    capturePhaseTwo.setBaseUser.newOwnerStateIndex == 2 &&
                    afterCaptureOwner->ownerStateIndex == 2,
                "second SetBaseUser transfers the Sally-owned base to battle attacker 2")) {
        return false;
    }
    if (!expect(runtime.stateBaseTypeCounter(0, 1) ==
                    std::optional<std::int32_t>{0} &&
                runtime.stateBaseTypeCounter(1, 1) ==
                    std::optional<std::int32_t>{0} &&
                runtime.stateBaseTypeCounter(2, 1) ==
                    std::optional<std::int32_t>{1},
                "second SetBaseUser moves type counter from Sally owner 1 to attacker 2")) {
        return false;
    }

    const auto captureHeadWrites =
        runtime.applySetNewHeadStateWrites(capturePhaseTwo.setBaseUser);
    if (!expect(static_cast<bool>(captureHeadWrites),
                "second SetBaseUser applies previous-owner SetNewHead writes")) {
        return false;
    }
    const auto capturePhaseThree =
        runtime.continueSetBaseUserTransitionAfterSetNewHead(
            capturePhaseTwo.setBaseUser,
            capturePhaseTwo.setBaseUser.setNewHeadSelection.eventCheck.has_value());
    if (!expect(static_cast<bool>(capturePhaseThree) &&
                    capturePhaseThree.sortedBaseRefreshPending &&
                    capturePhaseThree.bgm.status ==
                        game::SetBaseUserBgmRequestStatus::skipped_mode_flag_two,
                "second SetBaseUser completes its post-head continuation before battle EventCheck")) {
        return false;
    }

    const auto completed = game::completeBattleCaptureAfterSetBaseUser(
        runtime, plan, capturePrepared, capturePhaseTwo.setBaseUser,
        capturePhaseThree, false);
    if (!expect(static_cast<bool>(completed) && completed.hasEventCheck26 &&
                    completed.eventCheck26.arg0 == 8 &&
                    completed.eventCheck26.arg1 == 2 &&
                    completed.eventCheck26.arg2 == 6 &&
                    completed.eventCheck26.arg3 == 2,
                "battle EventCheck(2,6) is released after both owner transitions and sorted refresh")) {
        return false;
    }

    const auto headWrite =
        game::applyBattleCaptureAttackerHeadBaseAfterEventCheck26(
            runtime, plan, completed, true);
    const auto attackerHead = runtime.stateDataRuntime().mainHeadBaseIndex(2);
    return expect(static_cast<bool>(headWrite) && headWrite.hasEventCheck25 &&
                      headWrite.eventCheck25.arg1 == 2 &&
                      headWrite.eventCheck25.arg2 == 5 &&
                      headWrite.eventCheck25.arg3 == 2,
                  "attacker head-base assignment returns EventCheck(2,5) afterward")
        && expect(attackerHead == std::optional<std::int32_t>{8} &&
                      runtime.baseRuntime().base(8)->ownerStateIndex == 2 &&
                      runtime.baseRuntime().base(8)->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{-1},
                  "Sally zero-pending capture completes with attacker 2 as owner and head base");
}

bool testBattleCaptureCompletionRequiresRequestedBgmDispatch() {
    auto runtime = makeBattleCaptureSetBaseUserRuntime();
    const auto outcome = game::evaluateBattleRoundOutcome(runtime, 8);
    if (!outcome) return false;
    if (!runtime.stateDataRuntime().setMainHeadBaseIndex(2, 0)) return false;
    const auto plan = game::buildBattleSettlementPlan(
        runtime, outcome, false, false, 2, 0, -1, 0);
    if (!plan) return false;
    const auto prepared = game::prepareBattleCaptureSetBaseUserTransition(
        runtime, plan, true);
    if (!prepared) return false;
    const std::array<std::int32_t, game::kStateCount> soldiers{{20, 10, 30, 40}};
    const std::array<std::int32_t, game::kStateCount> timers{{0, 0, 0, 0}};
    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({8, static_cast<std::uint8_t>(0), 2, -1, -1});
    const auto phaseTwo = game::applyBattleCaptureSetBaseUserAfterNotifications(
        runtime, prepared, true, 2, 0, 0x0f, soldiers, timers, sally);
    if (!phaseTwo) return false;
    const auto writes = runtime.applySetNewHeadStateWrites(phaseTwo.setBaseUser);
    if (!writes) return false;
    const auto phaseThree = runtime.continueSetBaseUserTransitionAfterSetNewHead(
        phaseTwo.setBaseUser, false);
    if (!phaseThree || phaseThree.bgm.status !=
            game::SetBaseUserBgmRequestStatus::request_bgm) return false;

    const auto blocked = game::completeBattleCaptureAfterSetBaseUser(
        runtime, plan, prepared, phaseTwo.setBaseUser, phaseThree, false);
    return expect(blocked.status ==
                      game::BattleCapturePostSetBaseUserStatus::bgm_not_dispatched,
                  "required SetBaseUser BGM request must be acknowledged before sorted refresh and battle EventCheck");
}

} // namespace

int main() {
    const bool passed =
        testEnteredSameTeamPartnerReceivesShareButAlliesSetSideTotal()
        && testMinimumOneFallbackUsesPendingSendPlusOne()
        && testNeutralAnchorUsesFifthSoldierSlotOnly()
        && testUnknownTeamIndexRejectsWithoutMutation()
        && testInvalidBaseAnchorAndCasualtyCountAreRejected()
        && testTwoSidedBattleRoundUsesSharedNAndNativeSliceProfile()
        && testSallyTemporaryArmyBonusChangesNButNotCoalitionTotals()
        && testBattleRoundRejectsUnknownTeamAndOutOfWindowBaseTypeBeforeRng()
        && testBattleRoundLeavesRuntimeUnchanged()
        && testAtomicRoundApplicationUsesSamePreRoundSnapshot()
        && testBattleRoundUpdatesGameResultCountersFromPostRoundState()
        && testBattleRoundGameCountersSubtractRemainingSallyArmy()
        && testBattleRoundGameCounterInputsMustBeKnownAndCurrent()
        && testRoundApplicationRejectsStaleRuntimeSnapshot()
        && testRoundApplicationRejectsOverlappingAlliedSides()
        && testBattleOutcomeClassifiesAttackerEliminationBeforeDefenderSettlement()
        && testBattleOutcomeClassifiesDefenderEliminationAsPendingSettlement()
        && testBattleOutcomeSupportsNeutralDefenderAndRejectsBadRuntimeData()
        && testBattleOutcomeTransitionClearsOnlyAttackerMarkerOnFailure()
        && testBattleOutcomeTransitionClearsWord20AndKeepsActiveMarkerWhenContinuing()
        && testBattleOutcomeTransitionLeavesDefenderSettlementFieldsUntouched()
        && testBattleOutcomeTransitionRejectsStaleTotalsBeforeWriting()
        && testOrdinaryBattleSettlementPlanPreservesNativeEventOrder()
        && testSallyNegativePendingSettlementTransfersRawWordAndSkipsCaptureEvents()
        && testSallyZeroPendingRecheckRunsCleanupThenOrdinaryCapture()
        && testSallyZeroPendingFailedRecheckFallsThroughToOrdinaryCapture()
        && testBattleSettlementPlannerRejectsStaleOrInvalidGameInputs()
        && testSallyNonzeroPendingTransferAppliesInternalRuntimeWrites()
        && testSallyNonzeroPendingTransferRequiresOwnerTransitionFirst()
        && testSallyNonzeroPendingTransferRejectsStalePendingWithoutMutation()
        && testSallyNonzeroPendingTransferRequiresKnownModeAndProvisionalArmy()
        && testSallyZeroPendingCleanupAppliesOnlyInternalWrites()
        && testSallyZeroPendingCleanupWithoutSetBaseUserKeepsSallyModeActiveUntilCleanup()
        && testSallyZeroPendingCleanupRequiresOwnerTransitionFirst()
        && testSallyZeroPendingCleanupRejectsStalePending()
        && testSallyZeroPendingCleanupRequiresMatchingSallyState()
        && testBattleCaptureSetBaseUserPreparationRequiresPriorCallbacks()
        && testBattleCapturePreparationClearsMarkerAndReturnsSetBaseUserPhaseOne()
        && testBattleCapturePreparationAfterSallyZeroCleanupUsesActiveOwnerAsPreviousOwner()
        && testBattleCapturePreparationRejectsUnfinishedSallyZeroCleanup()
        && testBattleCapturePreparationRejectsStaleBattleSnapshot()
        && testOrdinaryBattleCaptureCompletesTwoPhaseOwnerAndPostCaptureChain()
        && testBattleCaptureSetBaseUserPhaseTwoUsesExistingNotificationBarrier()
        && testBattleCaptureSetBaseUserCompletionPreservesPostOwnerOrder()
        && testBattleCaptureCompletionRequiresRequestedBgmDispatch()
        && testSallyZeroPendingCompletesBothOwnerTransitionsAndBattleCapture()
        && testSallyNonzeroPendingCompletesHandoffAndBypassesCapture();

    if (!passed) return 1;
    std::cout << "[PASS] 47 BattleRuntime integration groups\n";
    return 0;
}
