#include "../../core/game/sally_mode_runtime_state.hpp"

#include <iostream>
#include <string>

using namespace hills_and_rivers::game;

namespace {

bool expect(bool value, const std::string& message) {
    if (!value) std::cerr << "[FAIL] " << message << '\n';
    return value;
}

SallyModeRawFields configuredFields() {
    return {11, static_cast<std::uint8_t>(1), 2, 5, -1};
}

bool testIsSallyBaseUsesTeamEqualityRatherThanOwnerEquality() {
    SallyModeRuntimeState state{};
    state.restoreRawFields(configuredFields());
    return expect(state.isSallyBase(11, 1, 4, 4),
                  "selected base owned by a different state on the same team is Sally base")
        && expect(!state.isSallyBase(11, 2, 4, 3),
                  "different team indices are not Sally base")
        && expect(!state.isSallyBase(10, 1, 4, 4),
                  "candidate must match saved selected base")
        && expect(!state.isSallyBase(11, -1, 4, 4),
                  "neutral base owner -1 is not Sally base");
}

bool testIsSallyBaseRequiresActiveModeAndKnownSelection() {
    SallyModeRuntimeState inactive{};
    inactive.restoreRawFields({11, static_cast<std::uint8_t>(0), 2, 5, -1});
    if (!expect(!inactive.isSallyBase(11, 1, 4, 4),
                "zero Sally mode flag disables the predicate")) return false;

    SallyModeRuntimeState unknown{};
    unknown.restoreRawFields({std::nullopt, static_cast<std::uint8_t>(1), 2, 5, -1});
    if (!expect(!unknown.isSallyBase(11, 1, 4, 4),
                "unknown selected base cannot satisfy the predicate")) return false;

    SallyModeRuntimeState noActiveState{};
    noActiveState.restoreRawFields({11, static_cast<std::uint8_t>(1),
                                    std::nullopt, 5, -1});
    return expect(!noActiveState.isSallyBase(11, 1, 4, 4),
                  "unknown active state cannot resolve active team")
        && expect(!noActiveState.isSallyBase(-1, 1, 4, 4),
                  "negative candidate base is rejected");
}

bool testEvaluateIsSallyBaseFollowsNativeTeamBeforeSelectionOrder() {
    SallyModeRuntimeState selectedMismatch{};
    selectedMismatch.restoreRawFields({
        11, static_cast<std::uint8_t>(1), 0, 5, -1
    });
    const auto unknownTeams = selectedMismatch.evaluateIsSallyBase(
        10, 2, std::nullopt, std::nullopt);
    if (!expect(!unknownTeams.has_value(),
                "missing team indexes remain unknown before selected-base comparison")) {
        return false;
    }

    SallyModeRuntimeState unknownSelection{};
    unknownSelection.restoreRawFields({
        std::nullopt, static_cast<std::uint8_t>(1), 0, 5, -1
    });
    const auto differentTeams = unknownSelection.evaluateIsSallyBase(
        10, 2, 4, 3);
    if (!expect(differentTeams.has_value() && !*differentTeams,
                "known team mismatch returns false before unknown selected-base access")) {
        return false;
    }
    const auto matchingTeams = unknownSelection.evaluateIsSallyBase(
        10, 2, 4, 4);
    if (!expect(!matchingTeams.has_value(),
                "matching teams continue to the unavailable selected-base field")) {
        return false;
    }

    unknownSelection.setSelectedBaseIndex(10);
    const auto selected = unknownSelection.evaluateIsSallyBase(
        10, 2, 4, 4);
    return expect(selected.has_value() && *selected,
                  "matching teams and selected base produce a true Sally predicate");
}

bool testManualSendAndCancelClearOnlyModeFlag() {
    SallyModeRuntimeState sent{};
    sent.restoreRawFields(configuredFields());
    if (!expect(sent.clearModeFlagAfterManualSend(),
                "successful manual send clears a known Sally flag")) return false;
    const auto afterSend = sent.rawFields();
    if (!expect(afterSend.modeFlag == std::optional<std::uint8_t>{0}
                    && afterSend.provisionalArmyIndex ==
                       std::optional<std::int32_t>{5},
                "manual send preserves stale provisional army index")) return false;
    if (!expect(afterSend.selectedBaseIndex ==
                    std::optional<std::int32_t>{11}
                    && afterSend.activeStateIndex ==
                    std::optional<std::int32_t>{2}
                    && afterSend.teleporterArmyIndex ==
                    std::optional<std::int32_t>{-1},
                "manual send leaves all other Game Sally scalars unchanged")) {
        return false;
    }

    SallyModeRuntimeState cancelled{};
    cancelled.restoreRawFields(configuredFields());
    return expect(cancelled.clearModeFlagAfterCancel()
                      && cancelled.rawFields().modeFlag ==
                         std::optional<std::uint8_t>{0}
                      && cancelled.rawFields().provisionalArmyIndex ==
                         std::optional<std::int32_t>{5},
                  "cancelArmy clears the Sally flag without clearing +0xABB8");
}

bool testTeleporterTransferMovesProvisionalIndexAndClearsMode() {
    SallyModeRuntimeState state{};
    state.restoreRawFields(configuredFields());
    const bool transferred = state.transferProvisionalArmyToTeleporter();
    const auto afterTransfer = state.rawFields();
    if (!expect(transferred
                    && afterTransfer.teleporterArmyIndex ==
                       std::optional<std::int32_t>{5}
                    && afterTransfer.provisionalArmyIndex ==
                       std::optional<std::int32_t>{-1}
                    && afterTransfer.modeFlag ==
                       std::optional<std::uint8_t>{0},
                "Teleporter handoff moves +0xABB8 to +0xABBC and clears mode")) {
        return false;
    }
    return expect(state.clearTeleporterArmyAfterArrival()
                      && state.rawFields().teleporterArmyIndex ==
                         std::optional<std::int32_t>{-1},
                  "Teleporter arrival clears +0xABBC")
        && expect(state.rawFields().selectedBaseIndex ==
                      std::optional<std::int32_t>{11}
                      && state.rawFields().activeStateIndex ==
                      std::optional<std::int32_t>{2},
                  "Teleporter transitions preserve selected base and active state");
}

bool testUnknownAndInvalidTransferInputsAreAtomic() {
    SallyModeRuntimeState empty{};
    const auto beforeEmpty = empty.rawFields();
    if (!expect(!empty.clearModeFlagAfterManualSend()
                    && !empty.clearModeFlagAfterCancel()
                    && !empty.transferProvisionalArmyToTeleporter()
                    && !empty.clearTeleporterArmyAfterArrival(),
                "unset Game scalars cannot be cleared/transferred speculatively")) {
        return false;
    }
    if (!expect(empty.rawFields().modeFlag == beforeEmpty.modeFlag
                    && empty.rawFields().provisionalArmyIndex ==
                       beforeEmpty.provisionalArmyIndex
                    && empty.rawFields().teleporterArmyIndex ==
                       beforeEmpty.teleporterArmyIndex,
                "unknown values remain unknown after rejected operations")) {
        return false;
    }

    SallyModeRuntimeState noArmy{};
    noArmy.restoreRawFields({11, static_cast<std::uint8_t>(1), 2, -1, 7});
    const auto beforeNoArmy = noArmy.rawFields();
    return expect(!noArmy.transferProvisionalArmyToTeleporter()
                      && noArmy.rawFields().modeFlag == beforeNoArmy.modeFlag
                      && noArmy.rawFields().provisionalArmyIndex ==
                         beforeNoArmy.provisionalArmyIndex
                      && noArmy.rawFields().teleporterArmyIndex ==
                         beforeNoArmy.teleporterArmyIndex,
                  "missing provisional army leaves all Teleporter fields unchanged");
}

bool testRawOptionalFieldsRoundTrip() {
    SallyModeRuntimeState state{};
    const SallyModeRawFields raw{4, std::nullopt, 3, 6, std::nullopt};
    state.restoreRawFields(raw);
    return expect(state.rawFields().selectedBaseIndex == raw.selectedBaseIndex
                      && state.rawFields().modeFlag == raw.modeFlag
                      && state.rawFields().activeStateIndex == raw.activeStateIndex
                      && state.rawFields().provisionalArmyIndex == raw.provisionalArmyIndex
                      && state.rawFields().teleporterArmyIndex == raw.teleporterArmyIndex,
                  "raw snapshot round-trips both known and unknown Game values");
}

} // namespace

int main() {
    const bool passed =
        testIsSallyBaseUsesTeamEqualityRatherThanOwnerEquality()
        && testIsSallyBaseRequiresActiveModeAndKnownSelection()
        && testEvaluateIsSallyBaseFollowsNativeTeamBeforeSelectionOrder()
        && testManualSendAndCancelClearOnlyModeFlag()
        && testTeleporterTransferMovesProvisionalIndexAndClearsMode()
        && testUnknownAndInvalidTransferInputsAreAtomic()
        && testRawOptionalFieldsRoundTrip();

    if (!passed) return 1;
    std::cout << "[PASS] 7 SallyModeRuntimeState test groups\n";
    return 0;
}
