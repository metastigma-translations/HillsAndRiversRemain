#include "../../core/game/battle_runtime.hpp"

#include <array>
#include <cstdint>
#include <iostream>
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

} // namespace

int main() {
    const bool passed =
        testEnteredSameTeamPartnerReceivesShareButAlliesSetSideTotal()
        && testMinimumOneFallbackUsesPendingSendPlusOne()
        && testNeutralAnchorUsesFifthSoldierSlotOnly()
        && testUnknownTeamIndexRejectsWithoutMutation()
        && testInvalidBaseAnchorAndCasualtyCountAreRejected();

    if (!passed) return 1;
    std::cout << "[PASS] 5 BattleRuntime integration groups\n";
    return 0;
}
