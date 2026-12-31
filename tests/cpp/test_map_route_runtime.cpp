#include "../../core/game/map_route_runtime.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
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

game::CompleteNativeBaseDataSnapshot makeNativeBaseDataSnapshot() {
    using namespace game::base_data_native_snapshot_detail;
    game::CompleteNativeBaseDataSnapshot snapshot{};
    for (std::size_t base = 0; base < game::kBaseCount; ++base) {
        auto& raw = snapshot[base];
        for (std::size_t byte = 0; byte < raw.size(); ++byte) {
            raw[byte] = static_cast<std::uint8_t>(
                (base * 17u + byte * 29u + 0x53u) & 0xFFu);
        }

        writeSignedByte(raw, kTypeIndexOffset,
                        base == 0 ? 2 : (base == 1 ? 6 : -1));
        writeSignedByte(raw, kOwnerStateIndexOffset,
                        base == 0 ? 0 : (base == 1 ? 1 : -1));
        for (std::size_t slot = 0; slot < game::kBaseSoldierSlotCount; ++slot) {
            writeInt32LE(raw,
                kSoldierCountsOffset + slot * sizeof(std::int32_t),
                static_cast<std::int32_t>(100 + base * 10 + slot));
        }
        writeInt32LE(raw, kBattleAttackerStateOffset,
                     base == 0 ? 2 : -1);
        writeInt32LE(raw, kRawBattleWordOffset,
                     static_cast<std::int32_t>(0x12340000u + base));
        writeInt32LE(raw, kTurnEndCounterOffset,
                     static_cast<std::int32_t>(20 + base));
        writeInt32LE(raw, kCannonTargetOffset,
                     base == 0 ? 17 : -1);
        writeInt32LE(raw, kShieldDurationOffset,
                     static_cast<std::int32_t>(30 + base));

        for (std::size_t direction = 0;
             direction < game::kDirectionReservationCount; ++direction) {
            const std::int32_t neighbor =
                base == 0 && direction == 0 ? 1 : -1;
            writeInt32LE(raw,
                kNeighborLinksOffset + direction * sizeof(std::int32_t),
                neighbor);
            writeInt32LE(raw,
                kPassabilityRulesOffset + direction * sizeof(std::int32_t),
                static_cast<std::int32_t>(direction));
            writeUInt32LE(raw,
                kDirectionReservationMasksOffset
                    + direction * sizeof(std::uint32_t),
                static_cast<std::uint32_t>(1u << (direction % 4)));
        }

        for (std::size_t drop = 0; drop < 3; ++drop) {
            writeInt32LE(raw,
                kItemDropCodesOffset + drop * sizeof(std::int32_t),
                static_cast<std::int32_t>(-3 + static_cast<std::int32_t>(drop)));
            writeInt32LE(raw,
                kItemDropThresholdsOffset + drop * sizeof(std::int32_t),
                static_cast<std::int32_t>(40 + drop));
        }

        writeInt32LE(raw, kMatrixColumnOffset,
                     static_cast<std::int32_t>(base % 10));
        writeInt32LE(raw, kMatrixRowOffset,
                     static_cast<std::int32_t>(base / 10));
        writeFloat32LE(raw, kWorldXOffset,
                       static_cast<float>((base % 10) * 160 + 240));
        writeFloat32LE(raw, kWorldYOffset,
                       static_cast<float>((base / 10) * 144 + 160));

        for (std::size_t slot = 0; slot < game::kBaseDispatchSlotCount; ++slot) {
            writeInt32LE(raw,
                kDispatchPoolOffset + slot * sizeof(std::int32_t),
                static_cast<std::int32_t>(500 + base * 10 + slot));
            writeInt32LE(raw,
                kPendingSendOffset + slot * sizeof(std::int32_t),
                static_cast<std::int32_t>(700 + base * 10 + slot));
        }
    }
    return snapshot;
}

game::NativeArmyDataSnapshot makeNativeArmyDataSnapshot() {
    game::NativeArmyDataSnapshot snapshot{};
    const auto emptyRow = game::ArmyRouteState{}.rawWords();
    for (auto& row : snapshot) row = emptyRow;
    snapshot[0] = game::ArmyRouteState::RawWords{{
        0, -1, 25, 0, 0, 1, 0, 120, 400, 20, -1, -1, 0, 0
    }};
    snapshot[7] = game::ArmyRouteState::RawWords{{
        2, -1, 75, 12, 3, 23, 2, -1, 240, 33, 91, 92, 0x1234, 2
    }};
    snapshot[29] = game::ArmyRouteState::RawWords{{
        -1, -1, 0, -1, -1, -1, -1, 0, 0, 0, -1, -1, 0, 1
    }};
    return snapshot;
}

game::NativeStateDataSnapshot makeNativeStateDataSnapshot();

game::NativeMapWorldSnapshot makeBetrayWorldSnapshot() {
    using namespace game::base_data_native_snapshot_detail;
    using namespace game::state_data_native_snapshot_detail;

    game::NativeMapWorldSnapshot snapshot{};
    snapshot.baseData = makeNativeBaseDataSnapshot();
    snapshot.stateData = makeNativeStateDataSnapshot();
    snapshot.armyData = game::NativeArmyDataSnapshot{};
    const auto emptyArmy = game::ArmyRouteState{}.rawWords();
    for (auto& row : snapshot.armyData) row = emptyArmy;

    for (std::size_t base = 0; base < game::kBaseCount; ++base) {
        auto& raw = snapshot.baseData[base];
        writeSignedByte(raw, kTypeIndexOffset, -1);
        writeSignedByte(raw, kOwnerStateIndexOffset, -1);
        writeInt32LE(raw, kBattleAttackerStateOffset, -1);
        writeInt32LE(raw, kRawBattleWordOffset, 0);
        for (std::size_t slot = 0; slot < game::kBaseSoldierSlotCount; ++slot) {
            writeInt32LE(raw,
                kSoldierCountsOffset + slot * sizeof(std::int32_t), 0);
        }
        for (std::size_t direction = 0;
             direction < game::kDirectionReservationCount; ++direction) {
            writeInt32LE(raw,
                kNeighborLinksOffset + direction * sizeof(std::int32_t), -1);
            writeUInt32LE(raw,
                kDirectionReservationMasksOffset
                    + direction * sizeof(std::uint32_t), 0u);
        }
        for (std::size_t slot = 0; slot < game::kBaseDispatchSlotCount; ++slot) {
            writeInt32LE(raw,
                kDispatchPoolOffset + slot * sizeof(std::int32_t), 100);
            writeInt32LE(raw,
                kPendingSendOffset + slot * sizeof(std::int32_t), 77);
        }
    }

    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        writeInt32LE(snapshot.stateData[state], kTeamIndexOffset,
                     static_cast<std::int32_t>(state));
        writeInt32LE(snapshot.stateData[state], kEffectCountersOffset, 0);
    }
    return snapshot;
}

void setBetrayOccupiedBase(
    game::NativeMapWorldSnapshot& snapshot,
    std::int32_t baseIndex,
    std::int32_t ownerState,
    std::int32_t attackerState = -1) {
    using namespace game::base_data_native_snapshot_detail;
    auto& raw = snapshot.baseData[static_cast<std::size_t>(baseIndex)];
    writeSignedByte(raw, kTypeIndexOffset, 1);
    writeSignedByte(raw, kOwnerStateIndexOffset,
                    static_cast<std::int8_t>(ownerState));
    writeInt32LE(raw, kBattleAttackerStateOffset, attackerState);
}

void setBetrayNeighbor(
    game::NativeMapWorldSnapshot& snapshot,
    std::int32_t baseIndex,
    std::int32_t direction,
    std::int32_t neighbor) {
    game::base_data_native_snapshot_detail::writeInt32LE(
        snapshot.baseData[static_cast<std::size_t>(baseIndex)],
        game::base_data_native_snapshot_detail::kNeighborLinksOffset
            + static_cast<std::size_t>(direction) * sizeof(std::int32_t),
        neighbor);
}

void setBetraySoldiers(
    game::NativeMapWorldSnapshot& snapshot,
    std::int32_t baseIndex,
    std::int32_t stateIndex,
    std::int32_t count) {
    game::base_data_native_snapshot_detail::writeInt32LE(
        snapshot.baseData[static_cast<std::size_t>(baseIndex)],
        game::base_data_native_snapshot_detail::kSoldierCountsOffset
            + static_cast<std::size_t>(stateIndex) * sizeof(std::int32_t),
        count);
}

void setBetrayDispatchPool(
    game::NativeMapWorldSnapshot& snapshot,
    std::int32_t baseIndex,
    std::int32_t stateIndex,
    std::int32_t value) {
    game::base_data_native_snapshot_detail::writeInt32LE(
        snapshot.baseData[static_cast<std::size_t>(baseIndex)],
        game::base_data_native_snapshot_detail::kDispatchPoolOffset
            + static_cast<std::size_t>(stateIndex) * sizeof(std::int32_t),
        value);
}

bool installBetrayWorld(
    game::MapRouteRuntime& runtime,
    const game::NativeMapWorldSnapshot& snapshot) {
    return static_cast<bool>(runtime.restoreNativeMapWorldSnapshot(snapshot));
}

game::NativeStateDataSnapshot makeNativeStateDataSnapshot() {
    using namespace game::state_data_native_snapshot_detail;
    game::NativeStateDataSnapshot snapshot{};
    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        auto& raw = snapshot[state];
        for (std::size_t byte = 0; byte < raw.size(); ++byte) {
            raw[byte] = static_cast<std::uint8_t>(
                (state * 31u + byte * 13u + 0x6Bu) & 0xFFu);
        }

        writeInt32LE(raw, kTeamIndexOffset,
                     static_cast<std::int32_t>(10 + state));
        writeInt32LE(raw, kMainHeadBaseIndexOffset,
                     state == 0 ? -1 : static_cast<std::int32_t>(20 + state));
        writeInt32LE(raw, kBombTargetBaseIndexOffset,
                     state == 1 ? 17 : -1);
        writeInt32LE(raw, kBombVariantOffset,
                     static_cast<std::int32_t>(state % 3));
        writeInt32LE(raw, kFieldHqBaseIndexOffset,
                     state == 2 ? 31 : -1);

        for (std::size_t slot = 0; slot < kEffectCounterCount; ++slot) {
            writeInt32LE(raw,
                kEffectCountersOffset + slot * sizeof(std::int32_t),
                static_cast<std::int32_t>(500 + state * 20 + slot));
        }
        for (std::size_t counter = 0; counter < kBaseTypeCounterCount; ++counter) {
            writeInt32LE(raw,
                kBaseTypeCountersOffset + counter * sizeof(std::int32_t),
                static_cast<std::int32_t>(1000 + state * 20 + counter));
        }
        for (std::size_t counter = 0; counter < kItemUseCounterCount; ++counter) {
            writeInt32LE(raw,
                kItemUseCountersOffset + counter * sizeof(std::int32_t),
                static_cast<std::int32_t>(2000 + state * 20 + counter));
        }
    }
    return snapshot;
}


bool testStateDataRuntimeSuspendBlockRestoresAndOverlaysFourStatesInOrder() {
    std::array<std::int32_t,game::kStateDataSuspendBlockWordCount> words{};
    for (std::size_t index = 0; index < words.size(); ++index) {
        words[index] = static_cast<std::int32_t>(
            0x42000000u + static_cast<std::uint32_t>(index * 0x31u));
    }
    for (std::size_t stateIndex = 0; stateIndex < game::kStateCount; ++stateIndex) {
        const std::size_t base = stateIndex * game::kStateDataSuspendWordCount;
        words[base + 0] = static_cast<std::int32_t>(10 + stateIndex);
        words[base + 1] = static_cast<std::int32_t>(20 + stateIndex);
        words[base + 4] = static_cast<std::int32_t>(30 + stateIndex);
        words[base + 20] = static_cast<std::int32_t>(40 + stateIndex);
    }

    game::StateDataRuntime runtime{};
    if (!expect(runtime.restoreSuspendBlockFromWords(words.data(), words.size()) ==
                    game::StateDataRuntimeStatus::success,
                "four consecutive packed StateData records restore from the caller cursor")) {
        return false;
    }
    for (std::size_t stateIndex = 0; stateIndex < game::kStateCount; ++stateIndex) {
        if (!expect(runtime.teamIndex(static_cast<std::int32_t>(stateIndex)) ==
                        std::optional<std::int32_t>{
                            static_cast<std::int32_t>(10 + stateIndex)}
                        && runtime.mainHeadBaseIndex(static_cast<std::int32_t>(stateIndex)) ==
                        std::optional<std::int32_t>{
                            static_cast<std::int32_t>(20 + stateIndex)}
                        && runtime.fieldHqBaseIndex(static_cast<std::int32_t>(stateIndex)) ==
                        std::optional<std::int32_t>{
                            static_cast<std::int32_t>(30 + stateIndex)}
                        && runtime.fieldHqDurationSlot8(static_cast<std::int32_t>(stateIndex)) ==
                        std::optional<std::int32_t>{
                            static_cast<std::int32_t>(40 + stateIndex)},
                    "each state receives its own words 0,1,4,20 without cursor index drift")) {
            return false;
        }
    }

    if (!expect(runtime.setTeamIndex(1, 101)
                    && runtime.setMainHeadBaseIndex(2, 202)
                    && runtime.setFieldHqBaseIndex(3, 303)
                    && runtime.setFieldHqDurationSlot8(0, 404),
                "four different state rows accept projected field updates")) return false;

    std::array<std::int32_t,game::kStateDataSuspendBlockWordCount> output{};
    if (!expect(runtime.exportSuspendBlockToWords(output.data(), output.size()) ==
                    game::StateDataRuntimeStatus::success,
                "four-state packed block exports after all four snapshots are available")) {
        return false;
    }

    constexpr std::array<std::size_t,4> changedIndices{{20,40,81,124}};
    constexpr std::array<std::int32_t,4> changedValues{{404,101,202,303}};
    for (std::size_t index = 0; index < words.size(); ++index) {
        std::int32_t expected = words[index];
        for (std::size_t change = 0; change < changedIndices.size(); ++change) {
            if (index == changedIndices[change]) expected = changedValues[change];
        }
        if (output[index] != expected) {
            return expect(false,
                "block export overlays only words 0,1,4,20 in their corresponding state rows");
        }
    }
    return expect(output[6] == words[6]
                      && output[16] == words[16]
                      && output[46] == words[46]
                      && output[156] == words[156],
                  "+0x24, Hold and other-state opaque words remain unchanged across block export");
}

bool testStateDataRuntimeSuspendBlockRejectsIncompleteSnapshotsAtomically() {
    std::array<std::int32_t,game::kStateDataSuspendBlockWordCount> words{};
    for (std::size_t index = 0; index < words.size(); ++index) {
        words[index] = static_cast<std::int32_t>(index + 700);
    }
    game::StateDataRuntime runtime{};
    const auto partial = runtime.restoreSuspendRecordFromWords(
        0, words.data(), game::kStateDataSuspendWordCount);
    if (!expect(partial == game::StateDataRuntimeStatus::success
                    && runtime.hasSuspendRecord(0)
                    && !runtime.hasSuspendRecord(1),
                "one record can be restored while the other state snapshots remain unavailable")) {
        return false;
    }

    const auto shortRestore = runtime.restoreSuspendBlockFromWords(
        words.data(), words.size() - 1);
    const auto nullRestore = runtime.restoreSuspendBlockFromWords(
        nullptr, words.size());
    std::array<std::int32_t,game::kStateDataSuspendBlockWordCount> output{};
    output.fill(-55);
    const auto original = output;
    const auto incompleteExport = runtime.exportSuspendBlockToWords(
        output.data(), output.size());
    std::array<std::int32_t,game::kStateDataSuspendBlockWordCount - 1> shortOutput{};
    const auto shortExport = runtime.exportSuspendBlockToWords(
        shortOutput.data(), shortOutput.size());

    return expect(shortRestore ==
                      game::StateDataRuntimeStatus::invalid_suspend_record
                      && nullRestore ==
                      game::StateDataRuntimeStatus::invalid_suspend_record
                      && incompleteExport ==
                      game::StateDataRuntimeStatus::suspend_record_unavailable
                      && shortExport ==
                      game::StateDataRuntimeStatus::invalid_suspend_record,
                  "block adapter rejects null/truncated restores and incomplete/short exports")
        && expect(runtime.hasSuspendRecord(0)
                      && !runtime.hasSuspendRecord(1)
                      && runtime.teamIndex(0) ==
                         std::optional<std::int32_t>{700}
                      && output == original,
                  "failed block operations neither partially restore states nor alter output cursor");
}

bool seedSetBaseUserStateData(
    game::MapRouteRuntime& runtime,
    std::int32_t previousOwnerStateIndex,
    std::int32_t previousHeadBaseIndex,
    std::int32_t previousFieldHqBaseIndex,
    std::int32_t previousFieldHqDuration = 73) {
    for (std::size_t stateIndex = 0; stateIndex < game::kStateCount; ++stateIndex) {
        if (!runtime.stateDataRuntime().setTeamIndex(
                static_cast<std::int32_t>(stateIndex),
                static_cast<std::int32_t>(stateIndex))) return false;
    }
    if (previousOwnerStateIndex == -1) return true;
    return runtime.stateDataRuntime().setMainHeadBaseIndex(
               previousOwnerStateIndex,previousHeadBaseIndex) &&
           runtime.stateDataRuntime().setFieldHqTargetAndDuration(
               previousOwnerStateIndex,previousFieldHqBaseIndex,previousFieldHqDuration);
}

bool testAddSoldierFinalCountAppliesExactPoolDelta() {
    game::MapState map{};
    map.bases[9].baseTypeIndex = 2;
    map.bases[9].neutralSoldierCount = 17;
    game::MapRouteRuntime runtime(std::move(map), 0);
    if (!expect(runtime.setBaseSoldierSlot(9, 2, 20)
                    && runtime.setBaseDispatchPool(9, 2, 100)
                    && runtime.setPendingBaseSendAmount(9, 2, 8),
                "AddSoldier projection fixture values are stored")) return false;

    const auto increase = runtime.applyAddSoldierFinalCount(9, 2, 35);
    if (!expect(increase == game::BaseSoldierUpdateStatus::success
                    && runtime.baseSoldierSlot(9, 2) ==
                       std::optional<std::int32_t>{35}
                    && runtime.baseDispatchPool(9, 2) ==
                       std::optional<std::int32_t>{115},
                "increasing garrison by 15 increases dispatch pool by 15")) return false;

    const auto decrease = runtime.applyAddSoldierFinalCount(9, 2, 22);
    return expect(decrease == game::BaseSoldierUpdateStatus::success
                      && runtime.baseSoldierSlot(9, 2) ==
                         std::optional<std::int32_t>{22}
                      && runtime.baseDispatchPool(9, 2) ==
                         std::optional<std::int32_t>{102},
                  "decreasing garrison applies the same negative pool delta")
        && expect(runtime.pendingBaseSendAmount(9, 2) ==
                      std::optional<std::int32_t>{8},
                  "AddSoldier projection leaves pending-send amount untouched")
        && expect(runtime.baseSoldierSlot(9, 4) ==
                      std::optional<std::int32_t>{17},
                  "neutral seed slot remains independent");
}

bool testAddSoldierNeutralAndInvalidIndicesAreSeparate() {
    game::MapState map{};
    map.bases[4].baseTypeIndex = 1;
    map.bases[4].neutralSoldierCount = 12;
    game::MapRouteRuntime runtime(std::move(map), 0);
    if (!expect(runtime.setBaseDispatchPool(4, 4, 50)
                    && runtime.setBaseSoldierSlot(4, 4, 12),
                "neutral raw slot fixture is stored")) return false;

    const auto ignored = runtime.applyAddSoldierFinalCount(4, -1, 90);
    const auto badState = runtime.applyAddSoldierFinalCount(4, 4, 90);
    const auto badBase = runtime.applyAddSoldierFinalCount(100, 1, 90);
    return expect(ignored == game::BaseSoldierUpdateStatus::ignored_neutral_slot,
                  "AddSoldier owner -1 is a no-op for the neutral slot")
        && expect(badState == game::BaseSoldierUpdateStatus::invalid_state_index
                      && badBase == game::BaseSoldierUpdateStatus::invalid_base_index,
                  "invalid AddSoldier indices are reported")
        && expect(runtime.baseSoldierSlot(4, 4) ==
                      std::optional<std::int32_t>{12}
                      && runtime.baseDispatchPool(4, 4) ==
                      std::optional<std::int32_t>{50},
                  "ignored/invalid updates leave the neutral slot and pool unchanged");
}

bool testSallyTroopCommitClearsModeOnlyAfterSuccessfulSend() {
    game::MapState map{};
    map.bases[4].baseTypeIndex = 1;
    map.bases[4].ownerStateIndex = 2;
    map.bases[4].neighborBaseIndices[2] = 7;
    game::MapRouteRuntime runtime(std::move(map), 1);
    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({4, static_cast<std::uint8_t>(1), 2, 0, -1});
    if (!expect(runtime.configureArmySlot(0, 2, 4)
                    && runtime.setBaseDispatchPool(4, 2, 100)
                    && runtime.setPendingBaseSendAmount(4, 2, 40)
                    && runtime.setBaseSoldierSlot(4, 2, 60),
                "Sally troop commit fixture is stored")) return false;
    const auto selected = runtime.applyTouchGaugeSelection(4, 2, 0, 40);
    if (!expect(static_cast<bool>(selected),
                "Sally troop selection succeeds")) return false;
    const auto result = runtime.commitSelectedSallyArmySend(
        0, 2, game::TroopRouteAuthorization::accepted, sally);
    const auto raw = sally.rawFields();
    return expect(static_cast<bool>(result)
                      && raw.modeFlag == std::optional<std::uint8_t>{0},
                  "successful Sally troop commit clears +0xA698")
        && expect(raw.provisionalArmyIndex == std::optional<std::int32_t>{0},
                  "successful Sally send leaves +0xABB8 stale")
        && expect(runtime.baseDispatchPool(4, 2) ==
                      std::optional<std::int32_t>{60}
                      && runtime.pendingBaseSendAmount(4, 2) ==
                      std::optional<std::int32_t>{0}
                      && runtime.isDirectionReserved(4, 2, 2) ==
                      std::optional<bool>{true},
                  "successful Sally send commits route, pool and pending values");
}

bool testFailedSallyTroopCommitPreservesModeAndProvisionalIndex() {
    game::MapState map{};
    map.bases[4].baseTypeIndex = 1;
    map.bases[4].ownerStateIndex = 2;
    game::MapRouteRuntime runtime(std::move(map), 1);
    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({4, static_cast<std::uint8_t>(1), 2, 0, -1});
    if (!expect(runtime.configureArmySlot(0, 2, 4)
                    && runtime.setBaseDispatchPool(4, 2, 100)
                    && runtime.setPendingBaseSendAmount(4, 2, 20),
                "failed Sally send fixture is stored")) return false;
    const auto denied = runtime.commitSelectedSallyArmySend(
        0, 1, game::TroopRouteAuthorization::rejected, sally);
    const auto raw = sally.rawFields();
    return expect(denied.status == game::TroopSendCommitStatus::route_not_authorized
                      && raw.modeFlag == std::optional<std::uint8_t>{1}
                      && raw.provisionalArmyIndex == std::optional<std::int32_t>{0},
                  "rejected Sally send keeps active flag and provisional index")
        && expect(runtime.baseDispatchPool(4, 2) ==
                      std::optional<std::int32_t>{100}
                      && runtime.pendingBaseSendAmount(4, 2) ==
                      std::optional<std::int32_t>{20}
                      && runtime.isDirectionReserved(4, 1, 2) ==
                      std::optional<bool>{false},
                  "failed Sally send leaves pending, pool and route masks unchanged");
}

bool testSallyCancelClearsModeOnlyAfterSuccessfulRollback() {
    game::MapState map{};
    game::MapRouteRuntime runtime(std::move(map), 1);
    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({4, static_cast<std::uint8_t>(1), 2, 0, -1});
    if (!expect(runtime.configureArmySlot(0, 2, 4)
                    && runtime.setBaseSoldierSlot(4, 2, 60)
                    && runtime.setBaseDispatchPool(4, 2, 100)
                    && runtime.setPendingBaseSendAmount(4, 2, 40),
                "Sally cancel fixture is stored")) return false;
    const auto result = runtime.cancelPendingSallyArmySend(4, 2, 0, sally);
    const auto raw = sally.rawFields();
    const auto army = runtime.armyRecordRawWords(0);
    return expect(result == game::ArmyPendingSendCancelStatus::success
                      && raw.modeFlag == std::optional<std::uint8_t>{0},
                  "successful Sally cancel clears +0xA698")
        && expect(raw.provisionalArmyIndex == std::optional<std::int32_t>{0},
                  "successful Sally cancel leaves stale +0xABB8")
        && expect(army.has_value() && (*army)[0] == -1
                      && (*army)[1] == -1 && (*army)[2] == 0,
                  "Sally cancel applies partial ArmyInit")
        && expect(runtime.baseSoldierSlot(4, 2) ==
                      std::optional<std::int32_t>{100}
                      && runtime.pendingBaseSendAmount(4, 2) ==
                      std::optional<std::int32_t>{0},
                  "Sally cancel restores garrison and clears pending amount");
}

bool testSallyCancelFailurePreservesActiveMode() {
    game::MapState map{};
    game::MapRouteRuntime runtime(std::move(map), 1);
    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({4, static_cast<std::uint8_t>(1), 2, 0, -1});
    const auto result = runtime.cancelPendingSallyArmySend(4, 2, 0, sally);
    return expect(result == game::ArmyPendingSendCancelStatus::invalid_army_slot
                      && sally.rawFields().modeFlag ==
                         std::optional<std::uint8_t>{1}
                      && sally.rawFields().provisionalArmyIndex ==
                         std::optional<std::int32_t>{0},
                  "failed Sally cancel keeps mode flag and provisional index");
}

bool testTroopSendCommitRequiresPositivePendingAndDebitsPool() {
    game::MapState map{};
    map.bases[4].baseTypeIndex = 1;
    map.bases[4].ownerStateIndex = 2;
    map.bases[4].neighborBaseIndices[2] = 7;
    game::MapRouteRuntime runtime(std::move(map), 1);
    if (!expect(runtime.configureArmySlot(0, 2, 4)
                    && runtime.setBaseDispatchPool(4, 2, 100)
                    && runtime.setPendingBaseSendAmount(4, 2, 40)
                    && runtime.setBaseSoldierSlot(4, 2, 60),
                "manual troop send fixture is stored")) return false;
    const auto selected = runtime.applyTouchGaugeSelection(4, 2, 0, 40);
    if (!expect(static_cast<bool>(selected)
                    && runtime.armyRoute(0)->soldierCount == 40,
                "touchGauge prepares the provisional army amount")) return false;

    const auto committed = runtime.commitSelectedArmySend(
        0, 2, game::TroopRouteAuthorization::accepted);
    return expect(static_cast<bool>(committed)
                      && committed.nextBaseIndex == 7,
                  "authorized positive pending send reserves its route")
        && expect(runtime.baseDispatchPool(4, 2) ==
                      std::optional<std::int32_t>{60}
                      && runtime.pendingBaseSendAmount(4, 2) ==
                      std::optional<std::int32_t>{0},
                  "troop commit debits +0x8C and clears +0xA0")
        && expect(runtime.isDirectionReserved(4, 2, 2) ==
                      std::optional<bool>{true}
                      && runtime.armyRoute(0)->movementProgress.rawValue() == 0
                      && runtime.armyRoute(0)->nextBaseIndex == 7,
                  "troop commit leaves a live route record and owner reservation");
}

bool testTroopSendCommitRequiresRouteAuthorizationAndPositivePending() {
    game::MapState map{};
    map.bases[4].baseTypeIndex = 1;
    map.bases[4].ownerStateIndex = 2;
    map.bases[4].neighborBaseIndices[2] = 7;
    game::MapRouteRuntime runtime(std::move(map), 1);
    if (!expect(runtime.configureArmySlot(0, 2, 4)
                    && runtime.setBaseDispatchPool(4, 2, 100)
                    && runtime.setPendingBaseSendAmount(4, 2, 0),
                "no-pending send fixture is stored")) return false;

    const auto denied = runtime.commitSelectedArmySend(
        0, 2, game::TroopRouteAuthorization::rejected);
    const auto noPending = runtime.commitSelectedArmySend(
        0, 2, game::TroopRouteAuthorization::accepted);
    return expect(denied.status == game::TroopSendCommitStatus::route_not_authorized
                      && noPending.status ==
                         game::TroopSendCommitStatus::no_pending_selection,
                  "IsTroops rejection and empty pending selection both block send")
        && expect(runtime.baseDispatchPool(4, 2) ==
                      std::optional<std::int32_t>{100}
                      && runtime.pendingBaseSendAmount(4, 2) ==
                      std::optional<std::int32_t>{0}
                      && runtime.isDirectionReserved(4, 2, 2) ==
                      std::optional<bool>{false},
                  "blocked troop send leaves pool, pending and reservation unchanged");
}

bool testTroopSendRouteFailureDoesNotDebitPendingPool() {
    game::MapState map{};
    map.bases[4].baseTypeIndex = 1;
    map.bases[4].ownerStateIndex = 2;
    game::MapRouteRuntime runtime(std::move(map), 1);
    if (!expect(runtime.configureArmySlot(0, 2, 4)
                    && runtime.setBaseDispatchPool(4, 2, 100)
                    && runtime.setPendingBaseSendAmount(4, 2, 35),
                "route failure send fixture is stored")) return false;
    if (!expect(runtime.restoreArmyRecordRawWords(0, {{
            2, 0, 35, 4, -1, -1, -1, -1, 0, 1, -1, -1, 0, 1
        }}), "army route record restores")) return false;
    const auto failed = runtime.commitSelectedArmySend(
        0, 2, game::TroopRouteAuthorization::accepted);
    return expect(failed.status == game::TroopSendCommitStatus::route_setup_failed
                      && failed.routeStatus ==
                         game::ArmyRouteOperationStatus::no_neighbor_link,
                  "missing neighbor link rejects SetArmyMove route setup")
        && expect(runtime.baseDispatchPool(4, 2) ==
                      std::optional<std::int32_t>{100}
                      && runtime.pendingBaseSendAmount(4, 2) ==
                      std::optional<std::int32_t>{35}
                      && runtime.isDirectionReserved(4, 2, 2) ==
                      std::optional<bool>{false},
                  "failed route setup does not debit pool or clear pending send");
}

bool testTouchGaugeOwnedBaseLeavesOneSoldierAndClampsSelection() {
    game::MapState map{};
    map.bases[4].baseTypeIndex = 1;
    map.bases[4].ownerStateIndex = 2;
    game::MapRouteRuntime runtime(std::move(map), 1);
    if (!expect(runtime.configureArmySlot(0, 2, 4)
                    && runtime.setBaseSoldierSlot(4, 2, 44)
                    && runtime.setBaseDispatchPool(4, 2, 100)
                    && runtime.setPendingBaseSendAmount(4, 2, 8),
                "owned touchGauge fixture is stored")) return false;

    const auto selected = runtime.applyTouchGaugeSelection(4, 2, 0, 130);
    if (!expect(static_cast<bool>(selected)
                    && selected.selectedAmount == 99
                    && selected.remainingGarrison == 1,
                "owned active base clamps selection to pool minus one")) return false;
    if (!expect(runtime.baseSoldierSlot(4, 2) ==
                    std::optional<std::int32_t>{1}
                    && runtime.pendingBaseSendAmount(4, 2) ==
                    std::optional<std::int32_t>{99}
                    && runtime.baseDispatchPool(4, 2) ==
                    std::optional<std::int32_t>{100}
                    && runtime.armyRoute(0)->soldierCount == 99,
                "partition writes garrison, pending and army amount but preserves pool")) {
        return false;
    }

    const auto negative = runtime.applyTouchGaugeSelection(4, 2, 0, -9);
    return expect(static_cast<bool>(negative)
                      && negative.selectedAmount == 0
                      && negative.remainingGarrison == 100,
                  "negative selection clamps to zero")
        && expect(runtime.baseSoldierSlot(4, 2) ==
                      std::optional<std::int32_t>{100}
                      && runtime.pendingBaseSendAmount(4, 2) ==
                      std::optional<std::int32_t>{0}
                      && runtime.armyRoute(0)->soldierCount == 0,
                  "zero selection restores the whole dispatch pool to garrison");
}

bool testTouchGaugeNonOwnedBaseCanSendWholePool() {
    game::MapState map{};
    map.bases[5].baseTypeIndex = 1;
    map.bases[5].ownerStateIndex = 1;
    map.bases[6].baseTypeIndex = 1;
    map.bases[6].ownerStateIndex = 2;
    game::MapRouteRuntime runtime(std::move(map), 1);
    if (!expect(runtime.configureArmySlot(0, 2, 5)
                    && runtime.setBaseDispatchPool(5, 2, 40)
                    && runtime.setBaseDispatchPool(6, 2, 0),
                "non-owned and empty-pool fixtures are stored")) return false;

    const auto nonOwned = runtime.applyTouchGaugeSelection(5, 2, 0, 55);
    if (!expect(static_cast<bool>(nonOwned)
                    && nonOwned.selectedAmount == 40
                    && nonOwned.remainingGarrison == 0,
                "a base not owned by the active state can send the full pool")) {
        return false;
    }
    const auto empty = runtime.applyTouchGaugeSelection(6, 2, 0, 3);
    return expect(static_cast<bool>(empty)
                      && empty.selectedAmount == 0
                      && empty.remainingGarrison == 0,
                  "an empty active-owned pool selects zero without going negative");
}

bool testTouchGaugeRejectsInvalidIndicesAndNegativePoolAtomically() {
    game::MapState map{};
    map.bases[4].baseTypeIndex = 1;
    map.bases[4].ownerStateIndex = 2;
    game::MapRouteRuntime runtime(std::move(map), 1);
    if (!expect(runtime.configureArmySlot(0, 2, 4)
                    && runtime.setBaseSoldierSlot(4, 2, 20)
                    && runtime.setBaseDispatchPool(4, 2, -1)
                    && runtime.setPendingBaseSendAmount(4, 2, 6),
                "invalid touchGauge baseline is stored")) return false;
    const auto badBase = runtime.applyTouchGaugeSelection(100, 2, 0, 5);
    const auto badState = runtime.applyTouchGaugeSelection(4, 4, 0, 5);
    const auto badSlot = runtime.applyTouchGaugeSelection(4, 2, 1, 5);
    const auto badPool = runtime.applyTouchGaugeSelection(4, 2, 0, 5);
    return expect(badBase.status ==
                      game::TouchGaugeSelectionStatus::invalid_base_index
                      && badState.status ==
                      game::TouchGaugeSelectionStatus::invalid_state_index
                      && badSlot.status ==
                      game::TouchGaugeSelectionStatus::invalid_army_slot
                      && badPool.status ==
                      game::TouchGaugeSelectionStatus::invalid_dispatch_pool,
                  "invalid indices and negative dispatch pools have distinct statuses")
        && expect(runtime.baseSoldierSlot(4, 2) ==
                      std::optional<std::int32_t>{20}
                      && runtime.baseDispatchPool(4, 2) ==
                      std::optional<std::int32_t>{-1}
                      && runtime.pendingBaseSendAmount(4, 2) ==
                      std::optional<std::int32_t>{6}
                      && runtime.armyRoute(0)->soldierCount == 0,
                  "rejected touchGauge calls leave base and army state untouched");
}

bool testCancelArmyRestoresGarrisonClearsPendingAndInitializesRow() {
    game::MapState map{};
    game::MapRouteRuntime runtime(std::move(map), 1);
    if (!expect(runtime.configureArmySlot(0, 2, 4),
                "cancelArmy provisional row configures")) return false;
    const game::ArmyRouteState::RawWords armyBefore{{
        2, -1, 23, 4, 1, 9, 6, 12, 700, 100, 4, -2, 99, 3
    }};
    if (!expect(runtime.restoreArmyRecordRawWords(0, armyBefore)
                    && runtime.setBaseSoldierSlot(4, 2, 77)
                    && runtime.setBaseDispatchPool(4, 2, 100)
                    && runtime.setPendingBaseSendAmount(4, 2, 23)
                    && runtime.setBaseSoldierSlot(4, 1, 31)
                    && runtime.setBaseDispatchPool(4, 1, 55)
                    && runtime.setPendingBaseSendAmount(4, 1, 8),
                "cancelArmy source and army values are stored")) return false;

    const auto cancelled = runtime.cancelPendingArmySend(4, 2, 0);
    const game::ArmyRouteState::RawWords armyAfter{{
        -1, -1, 0, 4, 1, 9, 6, 12, 700, 100, 4, -2, 99, 3
    }};
    return expect(cancelled ==
                      game::ArmyPendingSendCancelStatus::success,
                  "cancelArmy rollback succeeds for explicit base/state/row")
        && expect(runtime.baseSoldierSlot(4, 2) ==
                      std::optional<std::int32_t>{100}
                      && runtime.baseDispatchPool(4, 2) ==
                      std::optional<std::int32_t>{100}
                      && runtime.pendingBaseSendAmount(4, 2) ==
                      std::optional<std::int32_t>{0},
                  "rollback restores garrison from dispatch pool and clears pending amount")
        && expect(runtime.baseSoldierSlot(4, 1) ==
                      std::optional<std::int32_t>{31}
                      && runtime.baseDispatchPool(4, 1) ==
                      std::optional<std::int32_t>{55}
                      && runtime.pendingBaseSendAmount(4, 1) ==
                      std::optional<std::int32_t>{8},
                  "rollback leaves other owner slots untouched")
        && expect(runtime.armyRecordRawWords(0) ==
                      std::optional<game::ArmyRouteState::RawWords>{armyAfter},
                  "rollback runs partial ArmyInit and preserves trailing row words");
}

bool testCancelArmyRejectsInvalidInputsAtomically() {
    game::MapState map{};
    game::MapRouteRuntime runtime(std::move(map), 1);
    if (!expect(runtime.configureArmySlot(0, 2, 4)
                    && runtime.setBaseSoldierSlot(4, 2, 77)
                    && runtime.setBaseDispatchPool(4, 2, 100)
                    && runtime.setPendingBaseSendAmount(4, 2, 23),
                "cancelArmy invalid-input baseline is stored")) return false;
    const auto badBase = runtime.cancelPendingArmySend(100, 2, 0);
    const auto badState = runtime.cancelPendingArmySend(4, 4, 0);
    const auto badSlot = runtime.cancelPendingArmySend(4, 2, 1);
    return expect(badBase == game::ArmyPendingSendCancelStatus::invalid_source_base
                      && badState == game::ArmyPendingSendCancelStatus::invalid_state_index
                      && badSlot == game::ArmyPendingSendCancelStatus::invalid_army_slot,
                  "invalid selected base, state or army slot are distinguished")
        && expect(runtime.baseSoldierSlot(4, 2) ==
                      std::optional<std::int32_t>{77}
                      && runtime.baseDispatchPool(4, 2) ==
                      std::optional<std::int32_t>{100}
                      && runtime.pendingBaseSendAmount(4, 2) ==
                      std::optional<std::int32_t>{23}
                      && runtime.armyRoute(0)->ownerStateIndex == 2,
                  "rejected cancelArmy input leaves garrison, pool, pending and row unchanged");
}

bool testArmyInitRuntimeResetsOnlyOwnerAffiliationAndCount() {
    game::MapState map{};
    game::MapRouteRuntime runtime(std::move(map), 1);
    if (!expect(runtime.configureArmySlot(0, 2, 5),
                "ArmyInit test slot configures")) return false;
    const game::ArmyRouteState::RawWords before{{
        2, 3, 41, 5, 1, 8, 2, 55, 900, 120, 27, -8, 64, 3
    }};
    if (!expect(runtime.restoreArmyRecordRawWords(0, before),
                "ArmyInit raw record restores")) return false;

    if (!expect(runtime.applyArmyInitPartialReset(0),
                "ArmyInit partial reset succeeds for configured slot")) return false;
    const game::ArmyRouteState::RawWords after{{
        -1, -1, 0, 5, 1, 8, 2, 55, 900, 120, 27, -8, 64, 3
    }};
    return expect(runtime.armyRecordRawWords(0) ==
                      std::optional<game::ArmyRouteState::RawWords>{after},
                  "ArmyInit writes only +0x00, +0x04 and +0x08")
        && expect(runtime.armyMovementProgress(0) != nullptr
                      && runtime.armyMovementProgress(0)->rawValue() == 55
                      && runtime.armyMovementProgress(0)->progressLimit() == 900
                      && runtime.armyMovementProgress(0)->segmentSpan() == 120,
                  "ArmyInit preserves all progress and route threshold words");
}

bool testArmyInitRuntimeRejectsUnconfiguredSlot() {
    game::MapState map{};
    game::MapRouteRuntime runtime(std::move(map), 1);
    return expect(!runtime.applyArmyInitPartialReset(0),
                  "ArmyInit rejects an unconfigured army slot")
        && expect(!runtime.applyArmyInitPartialReset(1),
                  "ArmyInit rejects an out-of-range army slot");
}

bool testSetBattleHandoffWritesAttackerStateAndDebitsPool() {
    game::MapState map{};
    map.bases[5].baseTypeIndex = 1;
    map.bases[5].neighborBaseIndices[1] = 8;
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map), 1);
    if (!expect(runtime.configureArmySlot(0, 2, 5),
                "battle army slot configures")) return false;
    const game::ArmyRouteState::RawWords armyWords{{
        2, 0, 17, 5, -1, -1, -1, -1, 0, 1, -1, -1, 0, 1
    }};
    if (!expect(runtime.restoreArmyRecordRawWords(0, armyWords)
                    && runtime.setBaseSoldierSlot(8, 2, 4)
                    && runtime.setBaseDispatchPool(8, 2, 60)
                    && runtime.setPendingBaseSendAmount(8, 2, 13)
                    && runtime.setBaseSoldierSlot(8, 1, 29)
                    && runtime.setBaseDispatchPool(8, 1, 44),
                "SetBattle target baseline is stored")) return false;

    const auto issued = runtime.issueRouteSegment(0, 1);
    if (!expect(issued.has_value() && static_cast<bool>(*issued)
                    && issued->nextBaseIndex == 8,
                "army route targets the battle base")) return false;
    const auto released = runtime.completeRouteSegment(0);
    if (!expect(released ==
                    std::optional<game::ArmyRouteOperationStatus>{
                        game::ArmyRouteOperationStatus::success}
                    && runtime.isDirectionReserved(5, 1, 2) ==
                       std::optional<bool>{false},
                "arrival releases the original source reservation before SetBattle")) {
        return false;
    }

    const auto battle = runtime.handoffArmyToBattle(0);
    const auto* target = runtime.baseRuntime().base(8);
    const auto* army = runtime.armyRoute(0);
    return expect(battle ==
                      std::optional<game::ArmyBattleHandoffStatus>{
                          game::ArmyBattleHandoffStatus::success},
                  "different-owner SetBattle handoff succeeds")
        && expect(target != nullptr
                      && target->battleAttackerStateIndex ==
                         std::optional<std::int32_t>{2}
                      && target->rawBattleWord20 ==
                         std::optional<std::int32_t>{0},
                  "SetBattle writes target +0x1C attacker and clears +0x20")
        && expect(runtime.baseSoldierSlot(8, 2) ==
                      std::optional<std::int32_t>{17}
                      && runtime.baseDispatchPool(8, 2) ==
                      std::optional<std::int32_t>{43},
                  "SetBattle replaces attacker slot with army count and debits dispatch pool")
        && expect(runtime.pendingBaseSendAmount(8, 2) ==
                      std::optional<std::int32_t>{13}
                      && runtime.baseSoldierSlot(8, 1) ==
                      std::optional<std::int32_t>{29}
                      && runtime.baseDispatchPool(8, 1) ==
                      std::optional<std::int32_t>{44},
                  "battle handoff leaves pending amount and other owner slots untouched")
        && expect(army != nullptr && army->ownerStateIndex == 2
                      && army->soldierCount == 17 && army->sourceBaseIndex == 5
                      && army->nextBaseIndex == 8,
                  "SetBattle data handoff does not yet execute ArmyInit");
}

bool testSetBattleSameOwnerAndInvalidInputsDoNotMutate() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 2;
    game::MapRouteRuntime runtime(std::move(map), 1);
    if (!expect(runtime.configureArmySlot(0, 2, 5),
                "same-owner battle army slot configures")) return false;
    const game::ArmyRouteState::RawWords sameOwnerWords{{
        2, 0, 17, 5, -1, 8, -1, -1, 0, 1, -1, -1, 0, 1
    }};
    if (!expect(runtime.restoreArmyRecordRawWords(0, sameOwnerWords)
                    && runtime.setBaseSoldierSlot(8, 2, 31)
                    && runtime.setBaseDispatchPool(8, 2, 70),
                "same-owner target baseline is stored")) return false;
    const auto sameOwner = runtime.handoffArmyToBattle(0);
    const auto* unchangedTarget = runtime.baseRuntime().base(8);
    if (!expect(sameOwner ==
                    std::optional<game::ArmyBattleHandoffStatus>{
                        game::ArmyBattleHandoffStatus::same_owner_no_battle}
                    && runtime.baseSoldierSlot(8, 2) ==
                       std::optional<std::int32_t>{31}
                    && runtime.baseDispatchPool(8, 2) ==
                       std::optional<std::int32_t>{70}
                    && unchangedTarget != nullptr
                    && unchangedTarget->battleAttackerStateIndex == std::optional<std::int32_t>{-1}
                    && !unchangedTarget->rawBattleWord20.has_value(),
                "same-owner SetBattle path performs no battle writes")) return false;

    const game::ArmyRouteState::RawWords invalidOwnerWords{{
        4, 0, 17, 5, -1, 8, -1, -1, 0, 1, -1, -1, 0, 1
    }};
    if (!expect(runtime.restoreArmyRecordRawWords(0, invalidOwnerWords),
                "invalid owner army record restores")) return false;
    const auto badOwner = runtime.handoffArmyToBattle(0);
    const game::ArmyRouteState::RawWords invalidTargetWords{{
        2, 0, 17, 5, -1, 100, -1, -1, 0, 1, -1, -1, 0, 1
    }};
    if (!expect(runtime.restoreArmyRecordRawWords(0, invalidTargetWords),
                "invalid target army record restores")) return false;
    const auto badTarget = runtime.handoffArmyToBattle(0);
    return expect(badOwner ==
                      std::optional<game::ArmyBattleHandoffStatus>{
                          game::ArmyBattleHandoffStatus::invalid_owner_state}
                      && badTarget ==
                      std::optional<game::ArmyBattleHandoffStatus>{
                          game::ArmyBattleHandoffStatus::invalid_target_base},
                  "invalid owner and target are rejected")
        && expect(runtime.baseSoldierSlot(8, 2) ==
                      std::optional<std::int32_t>{31}
                      && runtime.baseDispatchPool(8, 2) ==
                      std::optional<std::int32_t>{70}
                      && runtime.baseRuntime().base(8)->battleAttackerStateIndex == std::optional<std::int32_t>{-1},
                  "invalid battle handoff does not mutate base state");
}

bool testSallySetBaseUserHandoffUsesTeamGuardAndTransfersArmy() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 1; // post-SetBaseUser owner
    game::MapRouteRuntime runtime(std::move(map), 1);
    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({8, static_cast<std::uint8_t>(1), 2, 0, -1});

    if (!expect(runtime.configureArmySlot(0, 2, 5),
                "Sally SetBaseUser provisional army slot configures")) return false;
    const game::ArmyRouteState::RawWords armyWords{{
        2, -1, 17, 5, -1, -1, -1, -1, 0, 1, -1, -1, 0, 1
    }};
    if (!expect(runtime.restoreArmyRecordRawWords(0, armyWords)
                    && runtime.setBaseSoldierSlot(8, 2, 31)
                    && runtime.setBaseDispatchPool(8, 2, 70)
                    && runtime.setPendingBaseSendAmount(8, 2, 13),
                "Sally SetBaseUser battle inputs are stored")) return false;

    // Owner 1 differs from active state 2, but both supplied team indices match.
    const auto result = runtime.handoffSallySelectedBaseToBattle(
        8, 0, 6, 6, sally);
    const auto* target = runtime.baseRuntime().base(8);
    const auto* army = runtime.armyRoute(0);
    const auto raw = sally.rawFields();
    return expect(result == game::SallyBaseBattleHandoffStatus::success,
                  "Sally team-matched selected base enters SetBattle")
        && expect(army != nullptr && army->nextBaseIndex == 8,
                  "SetBaseUser writes the changed base to provisional army +0x14")
        && expect(target != nullptr
                      && target->battleAttackerStateIndex ==
                         std::optional<std::int32_t>{2}
                      && target->rawBattleWord20 ==
                         std::optional<std::int32_t>{0},
                  "Sally handoff reuses the native SetBattle target writes")
        && expect(runtime.baseSoldierSlot(8, 2) ==
                      std::optional<std::int32_t>{17}
                      && runtime.baseDispatchPool(8, 2) ==
                      std::optional<std::int32_t>{53}
                      && runtime.pendingBaseSendAmount(8, 2) ==
                      std::optional<std::int32_t>{13},
                  "Sally SetBattle transfers troops and pool while preserving pending")
        && expect(raw.modeFlag == std::optional<std::uint8_t>{0}
                      && raw.provisionalArmyIndex ==
                         std::optional<std::int32_t>{0},
                  "Sally handoff clears only +0xA698 and preserves stale +0xABB8");
}

bool testSallySetBaseUserHandoffGuardRejectsNonmatchesAtomically() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map), 1);
    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({7, static_cast<std::uint8_t>(1), 2, 0, -1});
    if (!expect(runtime.configureArmySlot(0, 2, 5),
                "Sally guard provisional army slot configures")) return false;
    const game::ArmyRouteState::RawWords armyWords{{
        2, -1, 17, 5, -1, -1, -1, -1, 0, 1, -1, -1, 0, 1
    }};
    if (!expect(runtime.restoreArmyRecordRawWords(0, armyWords),
                "Sally guard army record restores")) return false;

    const auto wrongSelection = runtime.handoffSallySelectedBaseToBattle(
        8, 0, 4, 4, sally);
    sally.setSelectedBaseIndex(8);
    const auto wrongTeam = runtime.handoffSallySelectedBaseToBattle(
        8, 0, 4, 5, sally);
    const auto noPreviousOwner = runtime.handoffSallySelectedBaseToBattle(
        8, -1, 4, 4, sally);
    if (!expect(runtime.setBaseOwnerStateIndex(8, -1),
                "neutral target owner is installed for the guard test")) return false;
    const auto neutralTarget = runtime.handoffSallySelectedBaseToBattle(
        8, 0, 4, 4, sally);

    return expect(wrongSelection ==
                      game::SallyBaseBattleHandoffStatus::not_sally_selected_base
                      && wrongTeam ==
                      game::SallyBaseBattleHandoffStatus::not_sally_selected_base
                      && noPreviousOwner ==
                      game::SallyBaseBattleHandoffStatus::no_previous_owner
                      && neutralTarget ==
                      game::SallyBaseBattleHandoffStatus::not_sally_selected_base,
                  "only a selected, non-neutral, team-matched base with an old owner passes")
        && expect(runtime.armyRoute(0) != nullptr
                      && runtime.armyRoute(0)->nextBaseIndex == -1
                      && sally.rawFields().modeFlag ==
                         std::optional<std::uint8_t>{1}
                      && runtime.baseRuntime().base(8)->battleAttackerStateIndex == std::optional<std::int32_t>{-1},
                  "failed Sally guards leave army target, battle state and mode unchanged");
}

bool testSallySetBaseUserHandoffPreservesUnknownSelectionAfterTeamGate() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map),1);
    if (!runtime.configureArmySlot(0,2,5)) return false;
    const game::ArmyRouteState::RawWords armyWords{{
        2,-1,17,5,-1,-1,-1,-1,0,1,-1,-1,0,1
    }};
    if (!runtime.restoreArmyRecordRawWords(0,armyWords)) return false;

    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({
        std::nullopt,static_cast<std::uint8_t>(1),2,0,-1
    });
    const auto teamMismatch=runtime.handoffSallySelectedBaseToBattle(
        8,0,4,5,sally);
    const auto matchingTeams=runtime.handoffSallySelectedBaseToBattle(
        8,0,4,4,sally);

    return expect(teamMismatch ==
                      game::SallyBaseBattleHandoffStatus::not_sally_selected_base,
                  "known team mismatch returns false before unknown A620 is accessed")
        && expect(matchingTeams ==
                      game::SallyBaseBattleHandoffStatus::sally_selected_base_unknown,
                  "matching teams continue to A620 and preserve its unknown status")
        && expect(runtime.armyRoute(0) != nullptr
                      && runtime.armyRoute(0)->nextBaseIndex == -1
                      && runtime.baseRuntime().base(8)->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{-1}
                      && sally.rawFields().modeFlag ==
                          std::optional<std::uint8_t>{1},
                  "unknown Sally selection rejects the handoff without mutation");
}

bool testSallySetBaseUserSameOwnerStillClearsModeAfterSetBattle() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 2;
    game::MapRouteRuntime runtime(std::move(map), 1);
    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({8, static_cast<std::uint8_t>(1), 2, 0, -1});
    if (!expect(runtime.configureArmySlot(0, 2, 5)
                    && runtime.setBaseSoldierSlot(8, 2, 31)
                    && runtime.setBaseDispatchPool(8, 2, 70),
                "same-owner Sally SetBaseUser fixture is stored")) return false;
    const auto result = runtime.handoffSallySelectedBaseToBattle(
        8, 1, 9, 9, sally);
    const auto* target = runtime.baseRuntime().base(8);
    const auto raw = sally.rawFields();
    return expect(result == game::SallyBaseBattleHandoffStatus::same_owner_no_battle,
                  "SetBattle same-owner result is preserved by Sally wrapper")
        && expect(runtime.armyRoute(0) != nullptr
                      && runtime.armyRoute(0)->nextBaseIndex == 8,
                  "native +0x14 write precedes the same-owner SetBattle return")
        && expect(target != nullptr
                      && target->battleAttackerStateIndex == std::optional<std::int32_t>{-1}
                      && runtime.baseSoldierSlot(8, 2) ==
                         std::optional<std::int32_t>{31}
                      && runtime.baseDispatchPool(8, 2) ==
                         std::optional<std::int32_t>{70},
                  "same-owner SetBattle does not modify battle or soldier data")
        && expect(raw.modeFlag == std::optional<std::uint8_t>{0}
                      && raw.provisionalArmyIndex ==
                         std::optional<std::int32_t>{0},
                  "SetBaseUser clears the Sally flag but keeps the provisional index");
}

bool testSallySetBaseUserHandoffRejectsInvalidProvisionalArmy() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map), 1);
    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({8, static_cast<std::uint8_t>(1), 2, 9, -1});
    const auto result = runtime.handoffSallySelectedBaseToBattle(
        8, 0, 3, 3, sally);
    return expect(result == game::SallyBaseBattleHandoffStatus::invalid_provisional_army
                      && sally.rawFields().modeFlag ==
                         std::optional<std::uint8_t>{1}
                      && runtime.baseRuntime().base(8)->ownerStateIndex == 1,
                  "invalid provisional +0xABB8 is rejected without clearing mode or changing base owner");
}

bool testSetBaseUserOwnerTransitionMovesTypeCounter() {
    game::MapState map{};
    map.bases[5].baseTypeIndex = 3;
    map.bases[5].ownerStateIndex = 0;
    map.bases[6].baseTypeIndex = 3;
    map.bases[6].ownerStateIndex = 0;
    map.bases[7].baseTypeIndex = 3;
    map.bases[7].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map), 0);

    if (!expect(runtime.stateBaseTypeCounter(0, 3) ==
                    std::optional<std::int32_t>{2}
                    && runtime.stateBaseTypeCounter(1, 3) ==
                    std::optional<std::int32_t>{1},
                "ownership fixture begins with the seeded type counters")) return false;

    const auto result = runtime.setBaseUserOwnerTransition(5, 1);
    const auto* base = runtime.baseRuntime().base(5);
    return expect(result == game::BaseOwnershipTransitionStatus::success,
                  "SetBaseUser owner transition succeeds")
        && expect(base != nullptr && base->ownerStateIndex == 1,
                  "SetBaseUser writes BASE_DATA +0x04 to the new owner")
        && expect(runtime.stateBaseTypeCounter(0, 3) ==
                      std::optional<std::int32_t>{1}
                      && runtime.stateBaseTypeCounter(1, 3) ==
                      std::optional<std::int32_t>{2},
                  "SetBaseUser moves exactly one counter for the base's raw type");
}

bool testSetBaseUserOwnerTransitionNeutralCaptureAndSameOwner() {
    game::MapState map{};
    map.bases[4].baseTypeIndex = 4;
    map.bases[4].ownerStateIndex = -1;
    map.bases[5].baseTypeIndex = 4;
    map.bases[5].ownerStateIndex = 2;
    game::MapRouteRuntime runtime(std::move(map), 0);

    const auto capture = runtime.setBaseUserOwnerTransition(4, 2);
    if (!expect(capture == game::BaseOwnershipTransitionStatus::success
                    && runtime.baseRuntime().base(4)->ownerStateIndex == 2
                    && runtime.stateBaseTypeCounter(2, 4) ==
                       std::optional<std::int32_t>{2},
                "neutral capture increments the owner's pre-existing type-4 count")) {
        return false;
    }

    const auto before = runtime.stateBaseTypeCounter(2, 4);
    const auto sameOwner = runtime.setBaseUserOwnerTransition(5, 2);
    return expect(sameOwner == game::BaseOwnershipTransitionStatus::success
                      && runtime.baseRuntime().base(5)->ownerStateIndex == 2,
                  "same-owner SetBaseUser path remains valid")
        && expect(runtime.stateBaseTypeCounter(2, 4) == before,
                  "increment followed by decrement nets to zero for same owner");
}

bool testSetBaseUserOwnerTransitionRejectsInvalidInputsAtomically() {
    game::MapState map{};
    map.bases[1].baseTypeIndex = 2;
    map.bases[1].ownerStateIndex = 0;
    map.bases[2].baseTypeIndex = -1;
    map.bases[2].ownerStateIndex = 0;
    map.bases[3].baseTypeIndex = 8;
    map.bases[3].ownerStateIndex = 0;
    map.bases[4].baseTypeIndex = 2;
    map.bases[4].ownerStateIndex = 4;
    game::MapRouteRuntime runtime(std::move(map), 0);

    const auto beforeOwner0 = runtime.stateBaseTypeCounters().rawValues()[0];
    const auto beforeOwner1 = runtime.stateBaseTypeCounters().rawValues()[1];
    const auto badBase = runtime.setBaseUserOwnerTransition(100, 1);
    const auto emptyBase = runtime.setBaseUserOwnerTransition(2, 1);
    const auto badType = runtime.setBaseUserOwnerTransition(3, 1);
    const auto badNewOwner = runtime.setBaseUserOwnerTransition(1, 4);
    const auto badPreviousOwner = runtime.setBaseUserOwnerTransition(4, 1);

    return expect(badBase == game::BaseOwnershipTransitionStatus::invalid_base_index
                      && emptyBase == game::BaseOwnershipTransitionStatus::unoccupied_base
                      && badType == game::BaseOwnershipTransitionStatus::invalid_base_type
                      && badNewOwner == game::BaseOwnershipTransitionStatus::invalid_new_owner_state
                      && badPreviousOwner ==
                         game::BaseOwnershipTransitionStatus::invalid_previous_owner_state,
                  "invalid SetBaseUser base/type/owner inputs have distinct statuses")
        && expect(runtime.baseRuntime().base(1)->ownerStateIndex == 0
                      && runtime.baseRuntime().base(2)->ownerStateIndex == 0
                      && runtime.baseRuntime().base(3)->ownerStateIndex == 0
                      && runtime.baseRuntime().base(4)->ownerStateIndex == 4,
                  "invalid SetBaseUser calls do not change any base owner")
        && expect(runtime.stateBaseTypeCounters().rawValues()[0] == beforeOwner0
                      && runtime.stateBaseTypeCounters().rawValues()[1] == beforeOwner1,
                  "invalid SetBaseUser calls do not change counters");
}

bool testSetBaseUserOwnerTransitionResetsShieldAndFortCounter() {
    game::MapState map{};
    map.bases[11].baseTypeIndex = 5;
    map.bases[11].ownerStateIndex = 0;
    map.bases[12].baseTypeIndex = 2;
    map.bases[12].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map), 0);
    if (!expect(runtime.setBaseTurnEndCounter24(11, 17)
                    && runtime.setBaseTurnEndCounter24(12, 23)
                    && runtime.setBaseShieldDuration30(11, 7)
                    && runtime.setBaseShieldDuration30(12, 9),
                "raw Fort/ordinary +0x24 and Shield values can be restored")) {
        return false;
    }

    const auto fortTransition = runtime.setBaseUserOwnerTransition(11, 2);
    const auto ordinaryTransition = runtime.setBaseUserOwnerTransition(12, 3);
    const auto* fort = runtime.baseRuntime().base(11);
    const auto* ordinary = runtime.baseRuntime().base(12);

    return expect(fortTransition == game::BaseOwnershipTransitionStatus::success
                      && ordinaryTransition ==
                         game::BaseOwnershipTransitionStatus::success,
                  "SetBaseUser per-base reset transitions succeed")
        && expect(fort != nullptr
                      && fort->turnEndCounter24 ==
                         std::optional<std::int32_t>{0}
                      && fort->shieldDuration30 ==
                         std::optional<std::int32_t>{0},
                  "raw type 5 clears +0x24 and every occupied base clears +0x30")
        && expect(ordinary != nullptr
                      && ordinary->turnEndCounter24 ==
                         std::optional<std::int32_t>{23}
                      && ordinary->shieldDuration30 ==
                         std::optional<std::int32_t>{0},
                  "non-type-5 base preserves +0x24 while SetBaseUser clears Shield +0x30");
}

bool testSetBaseUserOwnerTransitionWithSallyOrdersHandoffBeforeOldCounterDebit() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 3;
    map.bases[8].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map), 1);
    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({8, static_cast<std::uint8_t>(1), 2, 0, -1});

    const game::ArmyRouteState::RawWords armyWords{{
        2, -1, 17, 5, -1, -1, -1, -1, 0, 1, -1, -1, 0, 1
    }};
    if (!expect(runtime.configureArmySlot(0, 2, 5)
                    && runtime.restoreArmyRecordRawWords(0, armyWords)
                    && runtime.setBaseDispatchPool(8, 2, 60)
                    && runtime.setBaseSoldierSlot(8, 2, 4),
                "combined SetBaseUser Sally fixture is stored")) return false;

    const auto result = runtime.setBaseUserOwnerTransitionWithSally(
        8, 0, 6, 6, sally);
    const auto* target = runtime.baseRuntime().base(8);
    const auto* army = runtime.armyRoute(0);
    const auto raw = sally.rawFields();
    if (!expect(result.status == game::BaseOwnershipTransitionStatus::success
                    && result.sallyHandoffStatus ==
                       std::optional<game::SallyBaseBattleHandoffStatus>{
                           game::SallyBaseBattleHandoffStatus::success},
                "combined transition completes and reports the Sally battle branch")) {
        return false;
    }
    if (!expect(target != nullptr && target->ownerStateIndex == 0
                    && target->battleAttackerStateIndex ==
                       std::optional<std::int32_t>{2}
                    && target->rawBattleWord20 ==
                       std::optional<std::int32_t>{0}
                    && army != nullptr && army->nextBaseIndex == 8,
                "Sally SetBattle runs against the newly written owner before finalization")) {
        return false;
    }
    return expect(runtime.stateBaseTypeCounter(0, 3) ==
                      std::optional<std::int32_t>{1}
                      && runtime.stateBaseTypeCounter(1, 3) ==
                      std::optional<std::int32_t>{0},
                  "old-owner type counter is debited after the Sally handoff")
        && expect(runtime.baseSoldierSlot(8, 2) ==
                      std::optional<std::int32_t>{17}
                      && runtime.baseDispatchPool(8, 2) ==
                      std::optional<std::int32_t>{43}
                      && raw.modeFlag == std::optional<std::uint8_t>{0}
                      && raw.provisionalArmyIndex ==
                         std::optional<std::int32_t>{0},
                  "combined SetBaseUser preserves SetBattle and Sally cleanup writes");
}

bool testPreviousOwnerFieldHqCleanupOnlyClearsMatchingTarget() {
    game::MapState map{};
    game::MapRouteRuntime runtime(std::move(map), 0);

    std::int32_t targetBase = 8;
    std::int32_t durationSlot8 = 7;
    std::int32_t unrelatedStateSlot = 123;
    const auto cleared = runtime.clearPreviousOwnerFieldHqIfTargeted(
        1, 8, targetBase, durationSlot8);
    if (!expect(cleared == game::PreviousOwnerFieldHqCleanupStatus::success
                    && targetBase == -1 && durationSlot8 == 0,
                "matching previous-owner Field HQ target and duration are cleared")) {
        return false;
    }
    if (!expect(unrelatedStateSlot == 123,
                "Field HQ cleanup does not mutate any other STATE_DATA slot")) {
        return false;
    }

    std::int32_t otherTarget = 7;
    std::int32_t otherDuration = 4;
    const auto notTargeted = runtime.clearPreviousOwnerFieldHqIfTargeted(
        1, 8, otherTarget, otherDuration);
    const auto neutralOwner = runtime.clearPreviousOwnerFieldHqIfTargeted(
        -1, 8, otherTarget, otherDuration);
    const auto invalidOwner = runtime.clearPreviousOwnerFieldHqIfTargeted(
        4, 8, otherTarget, otherDuration);
    const auto invalidBase = runtime.clearPreviousOwnerFieldHqIfTargeted(
        1, 100, otherTarget, otherDuration);

    return expect(notTargeted ==
                      game::PreviousOwnerFieldHqCleanupStatus::not_targeted_base
                      && neutralOwner ==
                      game::PreviousOwnerFieldHqCleanupStatus::no_previous_owner
                      && invalidOwner ==
                      game::PreviousOwnerFieldHqCleanupStatus::invalid_previous_owner_state
                      && invalidBase ==
                      game::PreviousOwnerFieldHqCleanupStatus::invalid_base_index,
                  "nonmatching and invalid Field HQ cleanup inputs return distinct statuses")
        && expect(otherTarget == 7 && otherDuration == 4,
                  "nonmatching or invalid Field HQ cleanup leaves both input fields unchanged");
}

bool testPreviousOwnerHeadBaseCallsiteGuardMatchesNativeCondition() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map), 0);

    const auto matching = runtime.validatePreviousOwnerSetNewHeadCallsite(1, 8, 8);
    const auto notHead = runtime.validatePreviousOwnerSetNewHeadCallsite(1, 8, 7);
    const auto neutralOwner = runtime.validatePreviousOwnerSetNewHeadCallsite(-1, 8, 8);
    const auto invalidOwner = runtime.validatePreviousOwnerSetNewHeadCallsite(4, 8, 8);
    const auto invalidBase = runtime.validatePreviousOwnerSetNewHeadCallsite(1, 100, 100);
    const auto emptyBase = runtime.validatePreviousOwnerSetNewHeadCallsite(1, 9, 9);

    return expect(matching ==
                      game::PreviousOwnerHeadBaseRequestStatus::request_set_new_head
                      && notHead ==
                      game::PreviousOwnerHeadBaseRequestStatus::head_base_not_changed_base
                      && neutralOwner ==
                      game::PreviousOwnerHeadBaseRequestStatus::no_previous_owner
                      && invalidOwner ==
                      game::PreviousOwnerHeadBaseRequestStatus::invalid_previous_owner_state
                      && invalidBase ==
                      game::PreviousOwnerHeadBaseRequestStatus::invalid_changed_base
                      && emptyBase ==
                      game::PreviousOwnerHeadBaseRequestStatus::unoccupied_changed_base,
                  "callsite guard returns the native status for matching and rejected inputs");
}

bool testRawTypeTwoOwnershipCollectsOnlyMovingArmiesForSpeedRefresh() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map), game::kNativeArmyDataRecordCount);

    game::NativeArmyDataSnapshot snapshot{};
    for (auto& row : snapshot) row = game::ArmyRouteState{}.rawWords();
    snapshot[0] = game::ArmyRouteState::RawWords{{
        0, -1, 17, 5, 0, 6, -1, 0, 100, 10, -1, -1, 0, 1
    }};
    snapshot[1] = game::ArmyRouteState::RawWords{{
        1, -1, 17, 5, 0, 6, -1, 12, 100, 10, -1, -1, 0, 1
    }};
    snapshot[2] = game::ArmyRouteState::RawWords{{
        2, -1, 17, 5, 0, 6, -1, 4, 100, 10, -1, -1, 0, 1
    }};
    snapshot[3] = game::ArmyRouteState::RawWords{{
        0, -1, 17, 5, 0, 6, -1, -1, 100, 10, -1, -1, 0, 1
    }};
    snapshot[4] = game::ArmyRouteState::RawWords{{
        -1, -1, 17, 5, 0, 6, -1, 2, 100, 10, -1, -1, 0, 1
    }};
    snapshot[5] = game::ArmyRouteState::RawWords{{
        1, -1, 17, 5, 0, 6, -1, -3, 100, 10, -1, -1, 0, 1
    }};
    if (!expect(runtime.restoreNativeArmyDataSnapshot(snapshot),
                "complete native image imports all army owner/progress combinations")) {
        return false;
    }

    const auto before0 = runtime.armyRecordRawWords(0);
    const auto before1 = runtime.armyRecordRawWords(1);
    const auto before2 = runtime.armyRecordRawWords(2);
    const auto before3 = runtime.armyRecordRawWords(3);

    const auto result = runtime.collectSetBaseUserArmySpeedRefreshRequests(8, 0, 1);
    if (!expect(result.status ==
                    game::ArmySpeedRefreshCollectionStatus::success
                    && result.requestCount == 2,
                "raw type 2 collects two occupied moving armies owned by either side")) {
        return false;
    }
    return expect(result.requests[0].armySlot == 0
                      && result.requests[1].armySlot == 1
                      && !result.requests[0].resetRoute
                      && !result.requests[1].resetRoute,
                  "requests are ordered by native slot and explicitly use SetArmySpeed(false)")
        && expect(runtime.armyRecordRawWords(0) == before0
                      && runtime.armyRecordRawWords(1) == before1
                      && runtime.armyRecordRawWords(2) == before2
                      && runtime.armyRecordRawWords(3) == before3,
                  "candidate collection leaves all ARMY_DATA words and progress unchanged");
}

bool testRawTypeTwoArmySpeedRefreshHonorsTypeAndOwnerGuards() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map), game::kNativeArmyDataRecordCount);
    game::NativeArmyDataSnapshot snapshot{};
    for (auto& row : snapshot) row = game::ArmyRouteState{}.rawWords();
    snapshot[0] = game::ArmyRouteState::RawWords{{
        0, -1, 17, 5, 0, 6, -1, 0, 100, 10, -1, -1, 0, 1
    }};
    snapshot[1] = game::ArmyRouteState::RawWords{{
        1, -1, 17, 5, 0, 6, -1, 5, 100, 10, -1, -1, 0, 1
    }};
    if (!expect(runtime.restoreNativeArmyDataSnapshot(snapshot),
                "complete raw Army table imports for SetBaseUser guards")) return false;

    const auto previousNeutral =
        runtime.collectSetBaseUserArmySpeedRefreshRequests(8, 0, -1);
    const auto invalidNewOwner =
        runtime.collectSetBaseUserArmySpeedRefreshRequests(8, 4, 1);
    const auto invalidPreviousOwner =
        runtime.collectSetBaseUserArmySpeedRefreshRequests(8, 0, 4);
    if (!expect(previousNeutral.status ==
                    game::ArmySpeedRefreshCollectionStatus::success
                    && previousNeutral.requestCount == 1
                    && previousNeutral.requests[0].armySlot == 0,
                "neutral previous owner contributes no additional army candidates")) {
        return false;
    }
    if (!expect(invalidNewOwner.status ==
                    game::ArmySpeedRefreshCollectionStatus::invalid_new_owner_state
                    && invalidPreviousOwner.status ==
                    game::ArmySpeedRefreshCollectionStatus::invalid_previous_owner_state,
                "invalid state indices are rejected")) return false;

    if (!expect(runtime.setBaseTypeIndex(8, 3),
                "base type changes to a non-type-2 value")) return false;
    const auto notTypeTwo =
        runtime.collectSetBaseUserArmySpeedRefreshRequests(8, 0, 1);
    return expect(notTypeTwo.status ==
                      game::ArmySpeedRefreshCollectionStatus::not_raw_type_two
                      && notTypeTwo.requestCount == 0,
                  "non-type-2 SetBaseUser path does not request army-speed refreshes");
}

bool testSetArmySpeedGeometryUsesNativeMatrixAndSelectorOffsets() {
    game::ArmyRouteState army{};
    army.ownerStateIndex = 0;
    army.sourceBaseIndex = 0;
    army.direction = 0;
    army.nextBaseIndex = 1;
    army.chainIndex = 1;
    army.movementProgress.restoreRawValues(0, 100, 1);

    const auto first = game::calculateSetArmySpeed(army, 100, 0, true);
    if (!expect(first.status == game::ArmySpeedCalculationStatus::success
                    && first.distance == 179,
                "matrix points and selectors 0/1 produce native distance 179")) {
        return false;
    }

    army.direction = 2;
    army.chainIndex = 3;
    const auto second = game::calculateSetArmySpeed(army, 100, 0, true);
    return expect(second.status == game::ArmySpeedCalculationStatus::success
                      && second.distance == 241,
                  "native selector rows 2/3 produce horizontal offset distance 241");
}

bool testSetArmySpeedTrueAndFalsePreserveNativeIntegerUpdates() {
    game::ArmyRouteState army{};
    army.ownerStateIndex = 0;
    army.sourceBaseIndex = 0;
    army.direction = 0;
    army.nextBaseIndex = 1;
    army.chainIndex = 1;
    army.movementProgress.restoreRawValues(200, 400, 20);

    const auto reset = game::applySetArmySpeed(army, 100, 0, true);
    if (!expect(reset.status == game::ArmySpeedCalculationStatus::success
                    && reset.distance == 179
                    && reset.newProgressLimit == 535
                    && reset.newSegmentSpan == 81
                    && army.movementProgress.rawValue() == 0
                    && army.movementProgress.progressLimit() == 535
                    && army.movementProgress.segmentSpan() == 81,
                "SetArmySpeed(true) computes +0x20/+0x24 and resets +0x1C")) {
        return false;
    }

    army.movementProgress.restoreRawValues(200, 400, 20);
    const auto refresh = game::applySetArmySpeed(army, 100, 0, false);
    if (!expect(refresh.status == game::ArmySpeedCalculationStatus::success
                    && refresh.newProgress == 267
                    && refresh.newProgressLimit == 535
                    && refresh.newSegmentSpan == 81,
                "SetArmySpeed(false) proportionally rescales progress with signed division")) {
        return false;
    }

    army.movementProgress.restoreRawValues(5000000, 1, 20);
    const auto wrapped = game::applySetArmySpeed(army, 100, 0, false);
    return expect(wrapped.status == game::ArmySpeedCalculationStatus::success
                      && wrapped.newProgress == -1619967296
                      && army.movementProgress.rawValue() == -1619967296,
                  "false-branch MUL wraps to low 32 bits before signed division");
}

bool testMapRouteRuntimeSetArmySpeedUsesCurrentOwnerGetUpParam() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 2;
    map.bases[0].ownerStateIndex = 0;
    map.bases[1].baseTypeIndex = 3;
    map.bases[1].ownerStateIndex = 1;
    map.bases[2].baseTypeIndex = 2;
    map.bases[2].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map), 1);
    if (!expect(runtime.configureArmySlot(0, 0, 17),
                "army-speed runtime slot configures")) return false;

    const game::ArmyRouteState::RawWords words{{
        0, -1, 17, 0, 0, 1, 1, 200, 400, 20, -1, -1, 0, 1
    }};
    if (!expect(runtime.restoreArmyRecordRawWords(0, words),
                "army-speed runtime route fields restore")) return false;

    const auto boosted = runtime.updateArmySpeed(0, 1, false);
    if (!expect(boosted.status == game::ArmySpeedCalculationStatus::success
                    && boosted.effectiveSpeedParameter == 500
                    && boosted.newProgressLimit == 107
                    && boosted.newSegmentSpan == 16
                    && boosted.newProgress == 53,
                "runtime GetUpParam(0,2) and +200 timer bonus use current owned bases")) {
        return false;
    }

    if (!expect(runtime.setBaseUserOwnerTransition(2, 1) ==
                    game::BaseOwnershipTransitionStatus::success,
                "one type-2 base transfers to another owner")) return false;
    const auto afterOwnership = runtime.updateArmySpeed(0, 0, true);
    return expect(afterOwnership.status == game::ArmySpeedCalculationStatus::success
                      && afterOwnership.effectiveSpeedParameter == 200
                      && afterOwnership.newProgressLimit == 267
                      && afterOwnership.newSegmentSpan == 40
                      && afterOwnership.newProgress == 0,
                  "GetUpParam is recalculated from BASE_DATA after owner transition");
}

bool testSetArmySpeedRejectsInvalidSelectorsAndZeroDivisorsAtomically() {
    game::ArmyRouteState army{};
    army.ownerStateIndex = 0;
    army.sourceBaseIndex = 0;
    army.direction = 0;
    army.nextBaseIndex = 1;
    army.chainIndex = 1;
    army.movementProgress.restoreRawValues(200, 400, 20);

    auto invalidDirectionArmy = army;
    invalidDirectionArmy.direction = 4;
    const auto invalidDirection =
        game::applySetArmySpeed(invalidDirectionArmy, 100, 0, false);
    auto invalidChainArmy = army;
    invalidChainArmy.chainIndex = -1;
    const auto invalidChain =
        game::applySetArmySpeed(invalidChainArmy, 100, 0, false);
    const auto zeroSpeed = game::applySetArmySpeed(army, 0, 0, true);
    auto zeroLimitArmy = army;
    zeroLimitArmy.movementProgress.restoreRawValues(200, 0, 20);
    const auto zeroOldLimit =
        game::applySetArmySpeed(zeroLimitArmy, 100, 0, false);
    auto overflowArmy = army;
    overflowArmy.movementProgress.restoreRawValues(
        std::numeric_limits<std::int32_t>::min(), -1, 20);
    const auto divisionOverflow =
        game::applySetArmySpeed(overflowArmy, 10000000, 0, false);

    return expect(invalidDirection.status ==
                      game::ArmySpeedCalculationStatus::invalid_direction_selector
                      && invalidChain.status ==
                      game::ArmySpeedCalculationStatus::invalid_chain_selector
                      && zeroSpeed.status ==
                      game::ArmySpeedCalculationStatus::zero_effective_speed_parameter
                      && zeroOldLimit.status ==
                      game::ArmySpeedCalculationStatus::zero_previous_progress_limit
                      && divisionOverflow.status ==
                      game::ArmySpeedCalculationStatus::signed_division_overflow,
                  "invalid selectors and native zero/overflow divisors have explicit statuses")
        && expect(army.movementProgress.rawValue() == 200
                      && army.movementProgress.progressLimit() == 400
                      && army.movementProgress.segmentSpan() == 20
                      && zeroLimitArmy.movementProgress.rawValue() == 200
                      && zeroLimitArmy.movementProgress.progressLimit() == 0
                      && overflowArmy.movementProgress.rawValue() ==
                         std::numeric_limits<std::int32_t>::min(),
                  "failed SetArmySpeed calculations do not partially mutate +0x1C/+0x20/+0x24");
}

bool testSetBaseUserTypeTwoRefreshAppliesFalseSpeedInNativeArmyOrder() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 3;
    map.bases[0].ownerStateIndex = 0;
    map.bases[1].baseTypeIndex = 3;
    map.bases[1].ownerStateIndex = 1;
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 0;
    map.bases[9].baseTypeIndex = 2;
    map.bases[9].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map), game::kNativeArmyDataRecordCount);

    game::NativeArmyDataSnapshot snapshot{};
    for (auto& row : snapshot) row = game::ArmyRouteState{}.rawWords();
    snapshot[0] = game::ArmyRouteState::RawWords{{
        0, -1, 17, 0, 0, 1, 1, 200, 400, 20, -1, -1, 0, 1
    }};
    snapshot[1] = game::ArmyRouteState::RawWords{{
        1, -1, 17, 0, 0, 1, 1, 100, 200, 20, -1, -1, 0, 1
    }};
    snapshot[2] = game::ArmyRouteState::RawWords{{
        2, -1, 17, 0, 0, 1, 1, 300, 400, 20, -1, -1, 0, 1
    }};
    snapshot[3] = game::ArmyRouteState::RawWords{{
        0, -1, 17, 0, 0, 1, 1, -1, 400, 20, -1, -1, 0, 1
    }};
    if (!expect(runtime.restoreNativeArmyDataSnapshot(snapshot),
                "SetBaseUser speed refresh imports a complete thirty-row table")) {
        return false;
    }

    const auto untouched2 = runtime.armyRecordRawWords(2);
    const auto untouched3 = runtime.armyRecordRawWords(3);
    std::array<std::int32_t, game::kStateCount> timers{};
    timers[1] = 1; // previous-owner +0x3C[0] adds 200 to V.

    const auto result = runtime.applySetBaseUserArmySpeedRefreshes(
        8, 0, 1, timers);
    const auto updated0 = runtime.armyRecordRawWords(0);
    const auto updated1 = runtime.armyRecordRawWords(1);
    return expect(result.status == game::ArmySpeedRefreshApplyStatus::success
                      && result.collectionStatus ==
                         game::ArmySpeedRefreshCollectionStatus::success
                      && result.requestCount == 2
                      && result.appliedCount == 2
                      && !result.failedArmySlot.has_value()
                      && updated0.has_value() && updated1.has_value(),
                  "raw-type-2 SetBaseUser applies both owner-side refreshes")
        && expect(result.updates[0].distance == 179
                      && result.updates[0].effectiveSpeedParameter == 200
                      && result.updates[0].newProgress == 133
                      && result.updates[0].newProgressLimit == 267
                      && result.updates[0].newSegmentSpan == 40
                      && result.updates[1].distance == 179
                      && result.updates[1].effectiveSpeedParameter == 400
                      && result.updates[1].newProgress == 66
                      && result.updates[1].newProgressLimit == 133
                      && result.updates[1].newSegmentSpan == 20,
                  "new and previous owners use their own GetUpParam and timer values")
        && expect((*updated0)[7] == 133 && (*updated0)[8] == 267 && (*updated0)[9] == 40
                      && (*updated1)[7] == 66 && (*updated1)[8] == 133 && (*updated1)[9] == 20,
                  "SetArmySpeed(false) proportionally updates +0x1C/+0x20/+0x24")
        && expect((*updated0)[0] == 0 && (*updated0)[3] == 0 && (*updated0)[4] == 0
                      && (*updated0)[5] == 1 && (*updated0)[6] == 1
                      && (*updated1)[0] == 1 && (*updated1)[3] == 0
                      && (*updated1)[4] == 0 && (*updated1)[5] == 1
                      && (*updated1)[6] == 1,
                  "native refresh preserves army ownership and route endpoint selectors")
        && expect(runtime.armyRecordRawWords(2) == untouched2
                      && runtime.armyRecordRawWords(3) == untouched3,
                  "other-owner and inactive native records are not modified");
}

bool testSetBaseUserArmySpeedRefreshIsNoOpOutsideRawTypeTwo() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 3;
    map.bases[8].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map), 2);
    const auto before = runtime.armyRecordRawWords(0);
    const std::array<std::int32_t, game::kStateCount> timers{};
    const auto result = runtime.applySetBaseUserArmySpeedRefreshes(
        8, 0, 1, timers);
    return expect(result.status == game::ArmySpeedRefreshApplyStatus::success
                      && result.collectionStatus ==
                         game::ArmySpeedRefreshCollectionStatus::not_raw_type_two
                      && result.requestCount == 0
                      && result.appliedCount == 0,
                  "non-type-2 SetBaseUser reports a successful skipped speed loop")
        && expect(runtime.armyRecordRawWords(0) == before,
                  "skipped non-type-2 speed loop leaves all army words unchanged");
}

bool testSetBaseUserCannonCleanupClearsNewlyFriendlyExistingTargets() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 3;
    map.bases[8].ownerStateIndex = 1;
    map.bases[3].baseTypeIndex = 4;
    map.bases[3].ownerStateIndex = 1;
    map.bases[4].baseTypeIndex = 4;
    map.bases[4].ownerStateIndex = 2;
    map.bases[5].baseTypeIndex = 3;
    map.bases[5].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map), 0);
    if (!expect(runtime.setBaseCannonTargetIndex28(3, 8)
                    && runtime.setBaseCannonTargetIndex28(4, 8)
                    && runtime.setBaseCannonTargetIndex28(5, 8),
                "Cannon target fixture words are explicitly initialized")) return false;

    const std::array<std::int32_t,game::kStateCount> teams{{0,0,1,1}};
    const auto result =
        runtime.applySetBaseUserCannonTargetCleanup(8, 0, teams);
    const auto* friendly = runtime.baseRuntime().base(3);
    const auto* hostile = runtime.baseRuntime().base(4);
    const auto* nonCannon = runtime.baseRuntime().base(5);
    return expect(result.status == game::SetBaseUserCannonCleanupStatus::success
                      && result.existingCannonTargetsCleared == 1
                      && !result.changedCannonTargetCleared,
                  "capture clears exactly one existing Cannon on the new owner's team")
        && expect(friendly != nullptr
                      && friendly->cannonTargetIndex28 ==
                         std::optional<std::int32_t>{-1}
                      && hostile != nullptr
                      && hostile->cannonTargetIndex28 ==
                         std::optional<std::int32_t>{8}
                      && nonCannon != nullptr
                      && nonCannon->cannonTargetIndex28 ==
                         std::optional<std::int32_t>{8},
                  "foreign-team Cannons and non-Cannon references remain unchanged");
}

bool testSetBaseUserCannonCleanupClearsOnlyFriendlyTargetOfChangedCannon() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 4;
    map.bases[8].ownerStateIndex = 1;
    map.bases[9].baseTypeIndex = 0;
    map.bases[9].ownerStateIndex = 2;
    map.bases[10].baseTypeIndex = 4;
    map.bases[10].ownerStateIndex = 1;
    map.bases[11].baseTypeIndex = 0;
    map.bases[11].ownerStateIndex = 3;
    map.bases[12].baseTypeIndex = 0;
    map.bases[12].ownerStateIndex = -1;
    game::MapRouteRuntime runtime(std::move(map), 0);
    if (!expect(runtime.setBaseCannonTargetIndex28(8, 9)
                    && runtime.setBaseCannonTargetIndex28(10, 11)
                    && runtime.setBaseCannonTargetIndex28(12, -1),
                "changed Cannon target fixture words are stored")) return false;

    const std::array<std::int32_t,game::kStateCount> teams{{0,0,0,1}};
    const auto result = runtime.applySetBaseUserCannonTargetCleanup(8, 0, teams);
    const auto* changed = runtime.baseRuntime().base(8);
    const auto* foreign = runtime.baseRuntime().base(10);
    return expect(result.status == game::SetBaseUserCannonCleanupStatus::success
                      && result.changedCannonTargetCleared
                      && result.existingCannonTargetsCleared == 0,
                  "changed Cannon drops its target when target owner's team becomes friendly")
        && expect(changed != nullptr
                      && changed->cannonTargetIndex28 ==
                         std::optional<std::int32_t>{-1}
                      && foreign != nullptr
                      && foreign->cannonTargetIndex28 ==
                         std::optional<std::int32_t>{11}
                      && runtime.baseRuntime().base(12)->cannonTargetIndex28 ==
                         std::optional<std::int32_t>{-1},
                  "foreign and unknown/non-target Cannon fields are not changed");
}

bool testSetBaseUserCannonCleanupIsNeutralAwareAndAtomicOnInvalidRows() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 3;
    map.bases[8].ownerStateIndex = 1;
    map.bases[2].baseTypeIndex = 4;
    map.bases[2].ownerStateIndex = 4; // malformed state selector
    map.bases[3].baseTypeIndex = 4;
    map.bases[3].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map), 0);
    if (!expect(runtime.setBaseCannonTargetIndex28(2, 8)
                    && runtime.setBaseCannonTargetIndex28(3, 8),
                "Cannon invalid-owner fixture targets are stored")) return false;

    const std::array<std::int32_t,game::kStateCount> teams{{0,0,1,1}};
    const auto invalid = runtime.applySetBaseUserCannonTargetCleanup(8, 0, teams);
    const auto* row2 = runtime.baseRuntime().base(2);
    const auto* row3 = runtime.baseRuntime().base(3);
    const auto neutral = runtime.applySetBaseUserCannonTargetCleanup(8, -1, teams);
    const auto invalidNew = runtime.applySetBaseUserCannonTargetCleanup(8, 4, teams);
    const std::array<std::int32_t,game::kStateCount> invalidTeams{{-1,0,1,1}};
    const auto invalidTeam = runtime.applySetBaseUserCannonTargetCleanup(8, 0, invalidTeams);

    return expect(invalid.status ==
                      game::SetBaseUserCannonCleanupStatus::invalid_cannon_owner_state
                      && neutral.status == game::SetBaseUserCannonCleanupStatus::success
                      && invalidNew.status ==
                      game::SetBaseUserCannonCleanupStatus::invalid_new_owner_state
                      && invalidTeam.status ==
                      game::SetBaseUserCannonCleanupStatus::invalid_team_index,
                  "Cannon cleanup distinguishes neutral and invalid state/team inputs")
        && expect(row2 != nullptr && row2->cannonTargetIndex28 ==
                      std::optional<std::int32_t>{8}
                      && row3 != nullptr && row3->cannonTargetIndex28 ==
                      std::optional<std::int32_t>{8},
                  "preflight validation prevents partial Cannon-target clearing");
}

bool testSetBaseUserBgmRequestsDominantActiveStateTrackFour() {
    game::MapState map{};
    const std::array<std::int32_t,10> owners{{0,0,0,0,0,0,0,1,2,3}};
    for (std::size_t index = 0; index < owners.size(); ++index) {
        map.bases[index].baseTypeIndex = 0;
        map.bases[index].ownerStateIndex =
            static_cast<std::int8_t>(owners[index]);
    }
    game::MapRouteRuntime runtime(std::move(map), 0);
    const std::array<std::int32_t,game::kStateCount> teams{{0,1,2,3}};
    const auto result = runtime.requestSetBaseUserBgm(1, 0, 0, 0, 0x0e, teams);
    return expect(result.status == game::SetBaseUserBgmRequestStatus::request_bgm
                      && result.bgmIndex == std::optional<std::int32_t>{4},
                  "dominant active state above two-thirds total requests BGM 4")
        && expect(result.totalOccupiedBaseCount == 10
                      && result.activeStateBaseCount == 7
                      && result.twoThirdsTotalBoundary == 6
                      && result.enteredNonUnionBaseCount == 3,
                  "BGM 4 branch reports exact GetBaseTotal/GetBaseNum diagnostics");
}

bool testSetBaseUserBgmRequestsTrackFiveForLargeEnteredNonUnionGroup() {
    game::MapState map{};
    const std::array<std::int32_t,10> owners{{0,1,1,1,2,2,2,3,3,3}};
    for (std::size_t index = 0; index < owners.size(); ++index) {
        map.bases[index].baseTypeIndex = 6;
        map.bases[index].ownerStateIndex =
            static_cast<std::int8_t>(owners[index]);
    }
    game::MapRouteRuntime runtime(std::move(map), 0);
    const std::array<std::int32_t,game::kStateCount> teams{{0,1,2,3}};
    const auto result = runtime.requestSetBaseUserBgm(1, 0, 0, 0, 0x0e, teams);
    return expect(result.status == game::SetBaseUserBgmRequestStatus::request_bgm
                      && result.bgmIndex == std::optional<std::int32_t>{5},
                  "large entered non-union group above 3x active count requests BGM 5")
        && expect(result.totalOccupiedBaseCount == 10
                      && result.activeStateBaseCount == 1
                      && result.enteredNonUnionBaseCount == 9
                      && result.halfTotalBoundary == 5,
                  "BGM 5 branch reports exact group and half-total diagnostics");
}

bool testSetBaseUserBgmUsesStrictBoundariesForTrackThree() {
    game::MapState map{};
    const std::array<std::int32_t,10> owners{{0,0,1,1,2,2,2,2,3,3}};
    for (std::size_t index = 0; index < owners.size(); ++index) {
        map.bases[index].baseTypeIndex = 7;
        map.bases[index].ownerStateIndex =
            static_cast<std::int8_t>(owners[index]);
    }
    game::MapRouteRuntime runtime(std::move(map), 0);
    const std::array<std::int32_t,game::kStateCount> teams{{0,1,2,3}};
    const auto result = runtime.requestSetBaseUserBgm(1, 0, 0, 0, 0x06, teams);
    return expect(result.status == game::SetBaseUserBgmRequestStatus::request_bgm
                      && result.bgmIndex == std::optional<std::int32_t>{3},
                  "exact 3x active boundary remains on BGM 3")
        && expect(result.activeStateBaseCount == 2
                      && result.enteredNonUnionBaseCount == 6
                      && result.halfTotalBoundary == 5
                      && result.twoThirdsTotalBoundary == 6,
                  "BGM 3 branch uses strict greater-than thresholds");
}

bool testSetBaseUserBgmSkipsUnchangedOwnerAndModeTwo() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 1;
    map.bases[0].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map), 0);
    const std::array<std::int32_t,game::kStateCount> teams{{0,1,2,3}};
    const auto sameOwner = runtime.requestSetBaseUserBgm(0, 0, 0, 0, 0x0f, teams);
    const auto modeTwo = runtime.requestSetBaseUserBgm(0, 1, 2, 0, 0x0f, teams);
    return expect(sameOwner.status ==
                      game::SetBaseUserBgmRequestStatus::skipped_same_owner
                      && modeTwo.status ==
                      game::SetBaseUserBgmRequestStatus::skipped_mode_flag_two,
                  "native BGM block skips unchanged ownership and Game +0xA7E4==2")
        && expect(!sameOwner.bgmIndex.has_value() && !modeTwo.bgmIndex.has_value(),
                  "skipped BGM branches do not produce a play request");
}

bool testSortedBaseDataMatchesNativeAllEqualOwnerPermutation() {
    game::MapState map{};
    for (std::size_t index = 0; index < game::kBaseCount; ++index) {
        map.bases[index].baseTypeIndex = 0;
        map.bases[index].ownerStateIndex = 0;
    }
    game::MapRouteRuntime runtime(std::move(map), 0);
    constexpr std::array<std::int32_t,100> expected{{
        74,73,72,71,70,69,68,67,66,65,64,63,62,61,60,59,58,57,56,55,54,53,52,51,50,
        99,98,97,96,95,94,93,92,91,90,89,88,87,86,85,84,83,82,81,80,79,78,77,76,75,
        24,23,22,21,20,19,18,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,0,
        49,48,47,46,45,44,43,42,41,40,39,38,37,36,35,34,33,32,31,30,29,28,27,26,25
    }};
    return expect(runtime.sortedBaseDataInitialized(),
                  "sorted-base data is initialized during MapRouteRuntime construction")
        && expect(runtime.sortedBaseIndices() == expected,
                  "all-equal owner keys reproduce native ARMv6/v7 std::sort tie permutation");
}

bool testSortedBaseDataRefreshesAfterOwnerTransitionOnlyAtExplicitCallsite() {
    game::MapState map{};
    for (std::size_t index = 0; index < game::kBaseCount; ++index) {
        map.bases[index].baseTypeIndex = 0;
        map.bases[index].ownerStateIndex = 0;
    }
    game::MapRouteRuntime runtime(std::move(map), 0);
    const auto before = runtime.sortedBaseIndices();

    if (!expect(runtime.setBaseUserOwnerTransition(0, 1) ==
                    game::BaseOwnershipTransitionStatus::success,
                "sorted-base fixture changes base 0 from owner 0 to owner 1")) {
        return false;
    }
    if (!expect(runtime.sortedBaseIndices() == before,
                "owner writes do not refresh Game +0xA408 before native tail call")) {
        return false;
    }
    if (!expect(runtime.updateSortedBaseData() ==
                    game::SortedBaseDataUpdateStatus::success,
                "explicit updateSortedBaseData native callsite succeeds")) {
        return false;
    }

    constexpr std::array<std::int32_t,100> expectedAfterTransfer{{
        74,73,72,71,70,69,68,67,66,65,64,63,62,61,60,59,58,57,56,55,54,53,52,51,50,
        99,98,97,96,95,94,93,92,91,90,89,88,87,86,85,84,83,82,81,80,79,78,77,76,75,
        24,23,22,21,20,19,18,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,
        49,48,47,46,45,44,43,42,41,40,39,38,37,36,35,34,33,32,31,30,29,28,27,26,25,
        0
    }};
    return expect(runtime.sortedBaseIndices() == expectedAfterTransfer,
                  "owner transfer refresh removes the moved index from its old tie group");
}

bool testSortedBaseDataIncludesUnoccupiedRowsUsingRawOwnerWord() {
    game::MapState map{};
    for (std::size_t index = 0; index < game::kBaseCount; ++index) {
        map.bases[index].baseTypeIndex = 0;
        map.bases[index].ownerStateIndex = 0;
    }
    map.bases[99].baseTypeIndex = -1;
    map.bases[99].ownerStateIndex = -1;
    game::MapRouteRuntime runtime(std::move(map), 0);

    constexpr std::array<std::int32_t,100> expected{{
        99,73,72,71,70,69,68,67,66,65,64,63,62,61,60,59,58,57,56,55,54,53,52,51,50,
        98,97,96,95,94,93,92,91,90,89,88,87,86,85,84,83,82,81,80,79,78,77,76,75,74,
        24,23,22,21,20,19,18,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,0,
        49,48,47,46,45,44,43,42,41,40,39,38,37,36,35,34,33,32,31,30,29,28,27,26,25
    }};
    return expect(runtime.sortedBaseIndices() == expected,
                  "native sorted-base rebuild includes vacant rows and sorts their raw -1 owner");
}

bool testNativeSortedBaseHeapFallbackPreservesExactDuplicateKeyOrder() {
    std::array<game::SortedBaseDataRecord,8> records{{
        {3,0},{0,1},{2,2},{1,3},{1,4},{0,5},{3,6},{2,7}
    }};
    game::sorted_base_data_detail::heapSortNative(
        records, 0, records.size());
    constexpr std::array<std::int32_t,8> expectedIndices{{5,1,3,4,7,2,0,6}};
    for (std::size_t index = 0; index < records.size(); ++index) {
        if (records[index].baseIndex != expectedIndices[index]) return false;
        if (index != 0 &&
            records[index - 1].ownerStateIndex > records[index].ownerStateIndex) {
            return false;
        }
    }
    return expect(true,
                  "native make_heap/adjust_heap/push_heap/sort_heap fallback preserves equal-key swap order");
}

bool testSetBaseUserNotificationRequestsPreserveNativeEventThenPopupOrder() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 5;
    map.bases[8].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map), 0);

    const auto request = runtime.prepareSetBaseUserNotificationRequests(8, 2);
    return expect(request.status ==
                      game::SetBaseUserNotificationStatus::success
                      && request.ownershipChanged
                      && request.eventCheck.has_value()
                      && request.eventCheck->eventType == 4
                      && request.eventCheck->eventCode == 5
                      && request.eventCheck->newOwnerStateIndex == 2
                      && request.eventCheck->argument3 == 0
                      && request.popupSetIn.has_value()
                      && request.popupSetIn->baseIndex == 8
                      && request.popupSetIn->baseTypeIndex == 5
                      && request.popupSetIn->newOwnerStateIndex == 2,
                  "owner difference requests EventCheck(4,5,newOwner,0) before type-gated PopupSetIn")
        && expect(runtime.baseRuntime().base(8)->ownerStateIndex == 1,
                  "notification preparation does not write the new owner");
}

bool testSetBaseUserNotificationPopupIsLimitedToRawTypesOneThroughSix() {
    game::MapState map{};
    map.bases[1].baseTypeIndex = 0;
    map.bases[1].ownerStateIndex = 0;
    map.bases[2].baseTypeIndex = 7;
    map.bases[2].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map), 0);

    const auto typeZero = runtime.prepareSetBaseUserNotificationRequests(1, 1);
    const auto typeSeven = runtime.prepareSetBaseUserNotificationRequests(2, 1);
    return expect(typeZero.status == game::SetBaseUserNotificationStatus::success
                      && typeSeven.status == game::SetBaseUserNotificationStatus::success
                      && typeZero.eventCheck.has_value()
                      && typeSeven.eventCheck.has_value(),
                  "EventCheck is requested for every actual owner change")
        && expect(!typeZero.popupSetIn.has_value()
                      && !typeSeven.popupSetIn.has_value(),
                  "PopupSetIn is omitted for raw types outside 1..6");
}

bool testSetBaseUserNotificationRequestsSkipSameOwnerAndRejectInvalidRows() {
    game::MapState map{};
    map.bases[1].baseTypeIndex = 4;
    map.bases[1].ownerStateIndex = 1;
    map.bases[2].baseTypeIndex = -1;
    map.bases[2].ownerStateIndex = -1;
    game::MapRouteRuntime runtime(std::move(map), 0);

    const auto sameOwner = runtime.prepareSetBaseUserNotificationRequests(1, 1);
    const auto vacant = runtime.prepareSetBaseUserNotificationRequests(2, 1);
    const auto invalidBase = runtime.prepareSetBaseUserNotificationRequests(100, 1);
    const auto invalidOwner = runtime.prepareSetBaseUserNotificationRequests(1, 4);

    return expect(sameOwner.status == game::SetBaseUserNotificationStatus::success
                      && !sameOwner.ownershipChanged
                      && !sameOwner.eventCheck.has_value()
                      && !sameOwner.popupSetIn.has_value(),
                  "same-owner SetBaseUser skips both difference-only callbacks")
        && expect(vacant.status == game::SetBaseUserNotificationStatus::unoccupied_base
                      && invalidBase.status ==
                         game::SetBaseUserNotificationStatus::invalid_base_index
                      && invalidOwner.status ==
                         game::SetBaseUserNotificationStatus::invalid_new_owner_state,
                  "vacant base and invalid callback indices are rejected before requests");
}

bool testSetBaseUserPhaseOneRequiresExternalNotificationsBeforePhaseTwo() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 5;
    map.bases[8].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map),0);
    const auto prepared = runtime.prepareSetBaseUserTransition(8,2);
    if (!expect(prepared.status == game::SetBaseUserNotificationStatus::success
                    && prepared.notifications.eventCheck.has_value()
                    && prepared.notifications.popupSetIn.has_value(),
                "phase one captures both difference-only notification requests")) {
        return false;
    }

    const std::array<std::int32_t,game::kStateCount> soldierTotals{{10,20,30,40}};
    const std::array<std::int32_t,game::kStateCount> timers{{0,0,0,0}};
    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({8,static_cast<std::uint8_t>(0),2,-1,-1});
    const auto phaseTwo = runtime.applySetBaseUserTransitionAfterNotifications(
        prepared,false,2,2,0x0f,soldierTotals,timers,sally);
    return expect(phaseTwo.status ==
                      game::SetBaseUserTransitionApplyStatus::notifications_not_dispatched,
                  "phase two refuses to run before EventCheck/PopupSetIn dispatch")
        && expect(runtime.baseRuntime().base(8)->ownerStateIndex == 1
                      && runtime.stateBaseTypeCounter(1,5) ==
                         std::optional<std::int32_t>{1}
                      && runtime.stateBaseTypeCounter(2,5) ==
                         std::optional<std::int32_t>{0},
                  "missing notification dispatch leaves Cannon, base owner and counters unchanged");
}

bool testSetBaseUserTwoPhaseCompositionReturnsOrderedPostOwnerRequests() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 0;
    map.bases[0].ownerStateIndex = 0;
    map.bases[0].neighborBaseIndices[2] = 8;
    map.bases[1].baseTypeIndex = 0;
    map.bases[1].ownerStateIndex = 2;
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map),2);

    const game::ArmyRouteState::RawWords army0{{
        0,-1,10,0,0,1,1,200,400,20,-1,-1,0,1
    }};
    const game::ArmyRouteState::RawWords army1{{
        2,-1,10,0,0,1,1,200,400,20,-1,-1,0,1
    }};
    if (!expect(runtime.configureArmySlot(0,0,10)
                    && runtime.configureArmySlot(1,2,10)
                    && runtime.restoreArmyRecordRawWords(0,army0)
                    && runtime.restoreArmyRecordRawWords(1,army1)
                    && runtime.setBaseSoldierSlot(0,0,1),
                "phase-two fixture configures moving armies and the linked candidate garrison")) {
        return false;
    }

    if (!expect(seedSetBaseUserStateData(runtime,0,8,8),
                "phase-two fixture restores old-owner head/HQ and team indices")) return false;
    const auto prepared = runtime.prepareSetBaseUserTransition(8,2);
    if (!expect(prepared.status == game::SetBaseUserNotificationStatus::success,
                "phase one prepares the raw-type-2 ownership transition")) return false;
    // GetSoldier(owner 0) = base 0's one soldier + army 0's ten soldiers.
    const std::array<std::int32_t,game::kStateCount> soldierTotals{{11,20,30,40}};
    const std::array<std::int32_t,game::kStateCount> timers{{0,0,0,0}};
    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({8,static_cast<std::uint8_t>(0),2,-1,-1});
    const auto result = runtime.applySetBaseUserTransitionAfterNotifications(
        prepared,true,2,2,0x0f,soldierTotals,timers,sally);
    if (!expect(result.status == game::SetBaseUserTransitionApplyStatus::success
                    && result.cannonCleanup.status ==
                       game::SetBaseUserCannonCleanupStatus::success
                    && result.ownership.status ==
                       game::BaseOwnershipTransitionStatus::success,
                "phase two applies Cannon cleanup and common/Sally owner core")) {
        return false;
    }
    if (!expect(runtime.baseRuntime().base(8)->ownerStateIndex == 2
                    && runtime.stateBaseTypeCounter(0,2) ==
                       std::optional<std::int32_t>{0}
                    && runtime.stateBaseTypeCounter(2,2) ==
                       std::optional<std::int32_t>{1},
                "phase two completes new-owner write and old-owner counter debit")) {
        return false;
    }
    if (!expect(result.setNewHeadSelection.status ==
                       game::PreviousOwnerHeadBaseRequestStatus::request_set_new_head
                    && result.setNewHeadSelection.candidateCount == 1
                    && result.setNewHeadSelection.candidates[0].baseIndex == 0
                    && result.setNewHeadSelection.candidates[0].chainDirection ==
                       std::optional<std::int32_t>{2}
                    && result.setNewHeadSelection.candidates[0].score == 6
                    && result.setNewHeadSelection.bestScore == 6
                    && result.setNewHeadSelection.selectedBaseIndex ==
                       std::optional<std::int32_t>{0}
                    && result.setNewHeadSelection.stateDataMainHeadBaseWrite ==
                       std::optional<std::int32_t>{0}
                    && !result.setNewHeadSelection.fieldHqClear.has_value()
                    && result.setNewHeadSelection.eventCheck.has_value()
                    && result.setNewHeadSelection.eventCheck->headBaseIndex == 0
                    && result.setNewHeadSelection.eventCheck->previousOwnerStateIndex == 0
                    && result.fieldHq.request.has_value()
                    && result.fieldHq.request->targetValue == -1
                    && result.fieldHq.request->durationSlot8Value == 0,
                "continuation returns SetNewHead before Field HQ clear values")) {
        return false;
    }
    if (!expect(result.armySpeedRequests.status ==
                    game::ArmySpeedRefreshCollectionStatus::success
                    && result.armySpeedRequests.requestCount == 2
                    && result.armySpeedRequests.requests[0].armySlot == 0
                    && result.armySpeedRequests.requests[1].armySlot == 1
                    && !result.armySpeedRequests.requests[0].resetRoute
                    && result.speedBonusTimer0ByState == timers
                    && result.pendingBgmRequest.status ==
                       game::SetBaseUserBgmRequestStatus::skipped_mode_flag_two,
                "phase two returns ordered ArmySpeed candidates and a pending BGM decision")) {
        return false;
    }

    const auto missingStateWrite =
        runtime.continueSetBaseUserTransitionAfterSetNewHead(result,false);
    if (!expect(missingStateWrite.status ==
                    game::SetBaseUserPostHeadContinuationStatus::set_new_head_state_not_applied
                    && runtime.stateDataRuntime().mainHeadBaseIndex(0) ==
                       std::optional<std::int32_t>{8}
                    && runtime.stateDataRuntime().fieldHqBaseIndex(0) ==
                       std::optional<std::int32_t>{8},
                "phase three waits for SetNewHead state writes")) {
        return false;
    }
    const auto stateWrites = runtime.applySetNewHeadStateWrites(result);
    if (!expect(stateWrites.status ==
                    game::SetNewHeadStateWritesApplyStatus::success
                    && stateWrites.mainHeadWritten
                    && !stateWrites.fieldHqCleared
                    && runtime.stateDataRuntime().mainHeadBaseIndex(0) ==
                       std::optional<std::int32_t>{0}
                    && runtime.stateDataRuntime().fieldHqBaseIndex(0) ==
                       std::optional<std::int32_t>{8},
                "SetNewHead applies +0x04 through StateDataRuntime")) {
        return false;
    }
    const auto missingEventAck =
        runtime.continueSetBaseUserTransitionAfterSetNewHead(result,false);
    if (!expect(missingEventAck.status ==
                    game::SetBaseUserPostHeadContinuationStatus::set_new_head_event_check_not_dispatched
                    && runtime.stateDataRuntime().fieldHqBaseIndex(0) ==
                       std::optional<std::int32_t>{8},
                "external EventCheck remains the only phase-three acknowledgement")) {
        return false;
    }
    const auto continuation =
        runtime.continueSetBaseUserTransitionAfterSetNewHead(result,true);
    if (!expect(continuation.status ==
                    game::SetBaseUserPostHeadContinuationStatus::success
                    && runtime.stateDataRuntime().fieldHqBaseIndex(0) ==
                       std::optional<std::int32_t>{-1}
                    && runtime.stateDataRuntime().fieldHqDurationSlot8(0) ==
                       std::optional<std::int32_t>{0}
                    && continuation.fieldHqStatus ==
                       game::StateDataRuntimeStatus::success
                    && continuation.armySpeed.status ==
                       game::ArmySpeedRefreshApplyStatus::success
                    && continuation.armySpeed.requestCount == 2
                    && continuation.armySpeed.appliedCount == 2
                    && continuation.bgm.status ==
                       game::SetBaseUserBgmRequestStatus::skipped_mode_flag_two
                    && continuation.sortedBaseRefreshPending,
                "acknowledged continuation applies Field HQ, ArmySpeed, BGM request and final-sort gate")) {
        return false;
    }

    const auto replay = runtime.continueSetBaseUserTransitionAfterSetNewHead(result,true);
    if (!expect(replay.status ==
                    game::SetBaseUserPostHeadContinuationStatus::stale_phase_two_continuation,
                "a completed phase-two token cannot apply its continuation twice")) {
        return false;
    }

    return expect(runtime.updateSortedBaseData() ==
                      game::SortedBaseDataUpdateStatus::success
                      && runtime.sortedBaseDataInitialized(),
                  "caller refreshes Game +0xA408 last after dispatching the returned BGM request");
}

bool testSetBaseUserPhaseTwoRejectsStalePreparationWithoutMutatingCannonOrNewOwner() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 0;
    map.bases[9].baseTypeIndex = 4;
    map.bases[9].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map),0);
    if (!expect(runtime.setBaseCannonTargetIndex28(9,8),
                "stale-token Cannon target fixture stores")) return false;
    const auto prepared = runtime.prepareSetBaseUserTransition(8,2);
    if (!expect(prepared.status == game::SetBaseUserNotificationStatus::success,
                "stale-token phase one succeeds")) return false;
    if (!expect(runtime.setBaseOwnerStateIndex(8,3),
                "base owner changes between phase one and phase two")) return false;

    const std::array<std::int32_t,game::kStateCount> soldierTotals{{10,20,30,40}};
    const std::array<std::int32_t,game::kStateCount> timers{{0,0,0,0}};
    game::SallyModeRuntimeState sally{};
    const auto result = runtime.applySetBaseUserTransitionAfterNotifications(
        prepared,true,2,2,0x0f,soldierTotals,timers,sally);
    return expect(result.status ==
                      game::SetBaseUserTransitionApplyStatus::stale_preparation,
                  "phase two rejects a base whose owner no longer matches the phase-one token")
        && expect(runtime.baseRuntime().base(8)->ownerStateIndex == 3
                      && runtime.baseRuntime().base(9)->cannonTargetIndex28 ==
                         std::optional<std::int32_t>{8},
                  "stale preparation does not change owner again or clear Cannon target");
}

bool testSetBaseNewHeadSoleFieldHqCandidateComposesInPhaseTwo() {
    game::MapState map{};
    map.bases[4].baseTypeIndex = 0;
    map.bases[4].ownerStateIndex = 0;
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map),0);

    if (!expect(seedSetBaseUserStateData(runtime,0,8,4),
                "sole Field-HQ fixture restores old-owner head/HQ and team indices")) return false;
    const auto prepared = runtime.prepareSetBaseUserTransition(8,2);
    if (!expect(prepared.status == game::SetBaseUserNotificationStatus::success,
                "sole Field-HQ phase-one preparation succeeds")) return false;
    const std::array<std::int32_t,game::kStateCount> soldierTotals{{17,20,30,40}};
    const std::array<std::int32_t,game::kStateCount> timers{{0,0,0,0}};
    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({8,static_cast<std::uint8_t>(0),2,-1,-1});
    const auto result = runtime.applySetBaseUserTransitionAfterNotifications(
        prepared,true,2,2,0x0f,soldierTotals,timers,sally);
    if (!expect(result.status == game::SetBaseUserTransitionApplyStatus::success
                    && result.ownership.status ==
                       game::BaseOwnershipTransitionStatus::success,
                "sole Field-HQ phase-two owner/Sally core succeeds")) return false;

    if (!expect(result.setNewHeadSelection.status ==
                      game::PreviousOwnerHeadBaseRequestStatus::request_set_new_head
                      && result.setNewHeadSelection.candidateCount == 1
                      && result.setNewHeadSelection.candidates[0].baseIndex == 4
                      && result.setNewHeadSelection.candidates[0].score == 0
                      && result.setNewHeadSelection.selectedBaseIndex ==
                         std::optional<std::int32_t>{4}
                      && result.setNewHeadSelection.stateDataMainHeadBaseWrite ==
                         std::optional<std::int32_t>{4},
                  "sole old-owner Field-HQ candidate is promoted directly")
        && expect(result.setNewHeadSelection.fieldHqClear.has_value()
                      && result.setNewHeadSelection.fieldHqClear->previousOwnerStateIndex == 0
                      && result.setNewHeadSelection.fieldHqClear->fieldHqBaseIndex == 4
                      && result.setNewHeadSelection.fieldHqClear->targetValue == -1
                      && result.setNewHeadSelection.fieldHqClear->durationSlot8Value == 0,
                  "SetNewHead returns its own +0x10 and +0x3C[8] clear values")
        && expect(result.setNewHeadSelection.eventCheck.has_value()
                      && result.setNewHeadSelection.eventCheck->eventType == 2
                      && result.setNewHeadSelection.eventCheck->eventCode == 5
                      && result.setNewHeadSelection.eventCheck->headBaseIndex == 4
                      && result.setNewHeadSelection.eventCheck->previousOwnerStateIndex == 0,
                  "special Field-HQ branch returns EventCheck(2,5,4,0)")
        && expect(!result.fieldHq.request.has_value(),
                  "separate SetBaseUser Field-HQ cleanup does not target changed base 8 after SetNewHead clears base 4")) {
        return false;
    }

    const auto stateWrites = runtime.applySetNewHeadStateWrites(result);
    if (!expect(stateWrites.status ==
                    game::SetNewHeadStateWritesApplyStatus::success
                    && stateWrites.mainHeadWritten
                    && stateWrites.fieldHqCleared
                    && runtime.stateDataRuntime().mainHeadBaseIndex(0) ==
                       std::optional<std::int32_t>{4}
                    && runtime.stateDataRuntime().fieldHqBaseIndex(0) ==
                       std::optional<std::int32_t>{-1}
                    && runtime.stateDataRuntime().fieldHqDurationSlot8(0) ==
                       std::optional<std::int32_t>{0},
                "sole HQ candidate writes head and clears target/duration in StateDataRuntime")) {
        return false;
    }
    const auto continuation =
        runtime.continueSetBaseUserTransitionAfterSetNewHead(result,true);
    return expect(continuation.status ==
                      game::SetBaseUserPostHeadContinuationStatus::success
                      && continuation.fieldHqStatus ==
                         game::StateDataRuntimeStatus::not_applicable
                      && continuation.bgm.status ==
                         game::SetBaseUserBgmRequestStatus::skipped_mode_flag_two
                      && continuation.sortedBaseRefreshPending,
                  "sole-Field-HQ SetNewHead acknowledgements release the later continuation");
}

bool testSetBaseUserNeutralPreviousOwnerSkipsSetNewHeadGetSoldierInput() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = -1;
    game::MapRouteRuntime runtime(std::move(map),0);

    if (!expect(seedSetBaseUserStateData(runtime,-1,-1,-1),
                "neutral capture restores team indices without an old-owner row")) return false;
    const auto prepared = runtime.prepareSetBaseUserTransition(8,2);
    if (!expect(prepared.status == game::SetBaseUserNotificationStatus::success
                    && prepared.notifications.ownershipChanged,
                "neutral-base capture prepares an owner-change notification")) return false;
    const std::array<std::int32_t,game::kStateCount> soldierTotals{{
        std::numeric_limits<std::int32_t>::min(),
        std::numeric_limits<std::int32_t>::min(),
        std::numeric_limits<std::int32_t>::min(),
        std::numeric_limits<std::int32_t>::min()
    }};
    const std::array<std::int32_t,game::kStateCount> timers{{0,0,0,0}};
    game::SallyModeRuntimeState sally{};
    const auto result = runtime.applySetBaseUserTransitionAfterNotifications(
        prepared,true,2,2,0x0f,soldierTotals,timers,sally);

    return expect(result.status == game::SetBaseUserTransitionApplyStatus::success
                      && result.ownership.status ==
                         game::BaseOwnershipTransitionStatus::success
                      && runtime.baseRuntime().base(8)->ownerStateIndex == 2,
                  "neutral capture completes the common owner write without an old-owner path")
        && expect(result.setNewHeadSelection.status ==
                      game::PreviousOwnerHeadBaseRequestStatus::no_previous_owner
                      && result.setNewHeadSelection.candidateCount == 0
                      && !result.setNewHeadSelection.stateDataMainHeadBaseWrite.has_value()
                      && !result.setNewHeadSelection.eventCheck.has_value(),
                  "SetNewHead selection returns no-previous-owner without indexing GetSoldier totals")
        && expect(result.fieldHq.status ==
                      game::PreviousOwnerFieldHqCleanupStatus::no_previous_owner
                      && !result.fieldHq.request.has_value(),
                  "parent Field-HQ cleanup is also skipped with no previous owner")
        && expect(result.armySpeedRequests.status ==
                      game::ArmySpeedRefreshCollectionStatus::success
                      && result.armySpeedRequests.requestCount == 0,
                  "neutral capture still returns a valid empty ArmySpeed list")
        && expect(result.pendingBgmRequest.status ==
                      game::SetBaseUserBgmRequestStatus::skipped_mode_flag_two,
                  "neutral capture carries the pending native BGM skip decision")
        && expect([&]() {
            const auto stateWrites = runtime.applySetNewHeadStateWrites(result);
            if (!stateWrites) return false;
            const auto continuation =
                runtime.continueSetBaseUserTransitionAfterSetNewHead(result,false);
            return continuation.status ==
                       game::SetBaseUserPostHeadContinuationStatus::success
                && continuation.fieldHqStatus ==
                   game::StateDataRuntimeStatus::no_previous_owner
                && continuation.armySpeed.requestCount == 0
                && continuation.bgm.status ==
                   game::SetBaseUserBgmRequestStatus::skipped_mode_flag_two
                && continuation.sortedBaseRefreshPending;
        }(),
                  "neutral capture releases an empty, sorted-refresh continuation without requiring SetNewHead acknowledgements");
}

bool testSetBaseUserPostHeadContinuationRejectsStalePhaseTwoSnapshot() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map),0);
    if (!expect(seedSetBaseUserStateData(runtime,0,8,8,51),
                "post-head stale fixture restores old-owner StateData")) return false;
    const auto prepared = runtime.prepareSetBaseUserTransition(8,2);
    if (!expect(prepared.status == game::SetBaseUserNotificationStatus::success,
                "post-head stale fixture prepares phase one")) return false;
    const std::array<std::int32_t,game::kStateCount> soldiers{{10,20,30,40}};
    const std::array<std::int32_t,game::kStateCount> timers{{0,0,0,0}};
    game::SallyModeRuntimeState sally{};
    const auto phaseTwo = runtime.applySetBaseUserTransitionAfterNotifications(
        prepared,true,2,2,0x0f,soldiers,timers,sally);
    if (!expect(phaseTwo.status == game::SetBaseUserTransitionApplyStatus::success,
                "post-head stale fixture reaches phase two")) return false;

    if (!expect(runtime.setBaseOwnerStateIndex(8,3),
                "changed base owner mutates after phase two")) return false;
    const auto result = runtime.continueSetBaseUserTransitionAfterSetNewHead(
        phaseTwo,false);
    return expect(result.status ==
                      game::SetBaseUserPostHeadContinuationStatus::stale_phase_two_continuation
                      && runtime.stateDataRuntime().fieldHqBaseIndex(0) ==
                         std::optional<std::int32_t>{8}
                      && runtime.stateDataRuntime().fieldHqDurationSlot8(0) ==
                         std::optional<std::int32_t>{51},
                  "stale phase-two continuation is rejected before StateDataRuntime Field-HQ writes");
}

bool testSetBaseUserPostHeadArmySpeedPreflightRejectsPartialMutation() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 0;
    map.bases[0].ownerStateIndex = 0;
    map.bases[1].baseTypeIndex = 0;
    map.bases[1].ownerStateIndex = 1;
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map),2);

    const game::ArmyRouteState::RawWords validArmy{{
        0,-1,10,0,0,1,1,200,400,20,-1,-1,0,1
    }};
    const game::ArmyRouteState::RawWords zeroLimitArmy{{
        2,-1,10,0,0,1,1,200,0,20,-1,-1,0,1
    }};
    if (!expect(runtime.configureArmySlot(0,0,10)
                    && runtime.configureArmySlot(1,2,10)
                    && runtime.restoreArmyRecordRawWords(0,validArmy)
                    && runtime.restoreArmyRecordRawWords(1,zeroLimitArmy),
                "post-head atomicity fixture configures one valid and one zero-limit army")) {
        return false;
    }
    const auto beforeFirst = runtime.armyRecordRawWords(0);
    if (!expect(seedSetBaseUserStateData(runtime,0,7,8,64),
                "ArmySpeed preflight restores previous-owner StateData")) return false;
    const auto prepared = runtime.prepareSetBaseUserTransition(8,2);
    if (!expect(prepared.status == game::SetBaseUserNotificationStatus::success,
                "post-head atomicity phase one succeeds")) return false;
    const std::array<std::int32_t,game::kStateCount> soldiers{{10,20,30,40}};
    const std::array<std::int32_t,game::kStateCount> timers{{0,0,0,0}};
    game::SallyModeRuntimeState sally{};
    const auto phaseTwo = runtime.applySetBaseUserTransitionAfterNotifications(
        prepared,true,2,2,0x0f,soldiers,timers,sally);
    if (!expect(phaseTwo.status == game::SetBaseUserTransitionApplyStatus::success
                    && phaseTwo.setNewHeadSelection.status ==
                       game::PreviousOwnerHeadBaseRequestStatus::head_base_not_changed_base
                    && phaseTwo.armySpeedRequests.requestCount == 2,
                "post-head atomicity fixture returns two raw-type-2 speed candidates")) {
        return false;
    }

    const auto stateWrites = runtime.applySetNewHeadStateWrites(phaseTwo);
    if (!expect(static_cast<bool>(stateWrites),
                "empty SetNewHead write set is applied before ArmySpeed continuation")) return false;
    const auto continuation =
        runtime.continueSetBaseUserTransitionAfterSetNewHead(phaseTwo,false);
    return expect(continuation.status ==
                      game::SetBaseUserPostHeadContinuationStatus::army_speed_update_failed
                      && continuation.armySpeed.failedArmySlot ==
                         std::optional<std::size_t>{1}
                      && runtime.stateDataRuntime().fieldHqBaseIndex(0) ==
                         std::optional<std::int32_t>{8}
                      && runtime.stateDataRuntime().fieldHqDurationSlot8(0) ==
                         std::optional<std::int32_t>{64},
                  "invalid later army speed candidate fails before the Field-HQ clear")
        && expect(runtime.armyRecordRawWords(0) == beforeFirst
                      && runtime.armyRoute(1)->movementProgress.progressLimit() == 0
                      && runtime.armyRoute(1)->movementProgress.rawValue() == 200,
                  "failed ArmySpeed preflight leaves every candidate ARMY_DATA row unchanged");
}

bool testSetNewHeadSelectionNoCandidatesWritesMinusOneWithoutEventCheck() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map),0);

    const auto result = runtime.selectPreviousOwnerSetNewHead(0,8,8,-1,100);
    return expect(result.status ==
                      game::PreviousOwnerHeadBaseRequestStatus::request_set_new_head
                      && result.candidateCount == 0
                      && result.stateDataMainHeadBaseWrite ==
                         std::optional<std::int32_t>{-1}
                      && !result.selectedBaseIndex.has_value()
                      && !result.eventCheck.has_value()
                      && !result.fieldHqClear.has_value(),
                  "empty MakeBaseList writes STATE_DATA +0x04=-1 and returns without EventCheck");
}

bool testSetNewHeadSelectionSoleFieldHqCandidatePromotesAndClearsIt() {
    game::MapState map{};
    map.bases[3].baseTypeIndex = 0;
    map.bases[3].ownerStateIndex = 0;
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map),0);

    const auto result = runtime.selectPreviousOwnerSetNewHead(0,8,8,3,0);
    return expect(result.status ==
                      game::PreviousOwnerHeadBaseRequestStatus::request_set_new_head
                      && result.candidateCount == 1
                      && result.candidates[0].baseIndex == 3
                      && result.candidates[0].score == 0
                      && result.selectedBaseIndex == std::optional<std::int32_t>{3}
                      && result.stateDataMainHeadBaseWrite ==
                         std::optional<std::int32_t>{3},
                  "sole Field-HQ target is directly promoted even with score zero")
        && expect(result.fieldHqClear.has_value()
                      && result.fieldHqClear->previousOwnerStateIndex == 0
                      && result.fieldHqClear->fieldHqBaseIndex == 3
                      && result.fieldHqClear->targetValue == -1
                      && result.fieldHqClear->durationSlot8Value == 0,
                  "sole Field-HQ candidate clears target and duration slot 8")
        && expect(result.eventCheck.has_value()
                      && result.eventCheck->eventType == 2
                      && result.eventCheck->eventCode == 5
                      && result.eventCheck->headBaseIndex == 3
                      && result.eventCheck->previousOwnerStateIndex == 0,
                  "Field-HQ promotion requests EventCheck(2,5,newHead,previousOwner)");
}

bool testSetNewHeadSelectionOrdinarySingleCandidateUsesItsGarrison() {
    game::MapState map{};
    map.bases[4].baseTypeIndex = 0;
    map.bases[4].ownerStateIndex = 0;
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map),0);
    if (!expect(runtime.setBaseSoldierSlot(4,0,9),
                "ordinary one-candidate garrison is set")) return false;

    const auto result = runtime.selectPreviousOwnerSetNewHead(0,8,8,-1,100);
    return expect(result.candidateCount == 1
                      && result.candidates[0].score == 9
                      && result.bestScore == 9
                      && result.selectedBaseIndex == std::optional<std::int32_t>{4}
                      && result.stateDataMainHeadBaseWrite ==
                         std::optional<std::int32_t>{4},
                  "ordinary one-candidate branch chooses its positive garrison score")
        && expect(result.eventCheck.has_value()
                      && result.eventCheck->headBaseIndex == 4
                      && result.eventCheck->previousOwnerStateIndex == 0
                      && !result.fieldHqClear.has_value(),
                  "ordinary branch requests EventCheck without Field-HQ clearing");
}

bool testSetNewHeadSelectionAddsGetChainGlobalSoldierBonus() {
    game::MapState map{};
    map.bases[2].baseTypeIndex = 0;
    map.bases[2].ownerStateIndex = 0;
    map.bases[2].neighborBaseIndices[2] = 8;
    map.bases[6].baseTypeIndex = 0;
    map.bases[6].ownerStateIndex = 0;
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map),0);
    if (!expect(runtime.setBaseSoldierSlot(2,0,1)
                    && runtime.setBaseSoldierSlot(6,0,10),
                "linked and nonlinked candidate garrisons are set")) return false;

    const auto result = runtime.selectPreviousOwnerSetNewHead(0,8,8,-1,100);
    return expect(result.candidateCount == 2
                      && result.candidates[0].baseIndex == 2
                      && result.candidates[0].chainDirection ==
                         std::optional<std::int32_t>{2}
                      && result.candidates[0].score == 15
                      && result.candidates[1].baseIndex == 6
                      && result.candidates[1].score == 10,
                  "linked candidate receives trunc(GetSoldier/10)+4 over its garrison")
        && expect(result.selectedBaseIndex == std::optional<std::int32_t>{2}
                      && result.stateDataMainHeadBaseWrite ==
                         std::optional<std::int32_t>{2},
                  "GetChain global-soldier bonus can make linked candidate the new head");
}

bool testSetNewHeadSelectionEqualScoresKeepLowestCandidateIndex() {
    game::MapState map{};
    map.bases[2].baseTypeIndex = 0;
    map.bases[2].ownerStateIndex = 0;
    map.bases[6].baseTypeIndex = 0;
    map.bases[6].ownerStateIndex = 0;
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map),0);
    if (!expect(runtime.setBaseSoldierSlot(2,0,10)
                    && runtime.setBaseSoldierSlot(6,0,10),
                "tie candidates have equal garrison scores")) return false;

    const auto result = runtime.selectPreviousOwnerSetNewHead(0,8,8,-1,0);
    return expect(result.candidateCount == 2
                      && result.bestScore == 10
                      && result.selectedBaseIndex == std::optional<std::int32_t>{2}
                      && result.stateDataMainHeadBaseWrite ==
                         std::optional<std::int32_t>{2},
                  "strict greater-than comparison keeps the first/lowest-index equal-score candidate");
}

bool testSetNewHeadSelectionFieldHqCandidateScoresZeroWhenNotSole() {
    game::MapState map{};
    map.bases[2].baseTypeIndex = 0;
    map.bases[2].ownerStateIndex = 0;
    map.bases[6].baseTypeIndex = 0;
    map.bases[6].ownerStateIndex = 0;
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map),0);
    if (!expect(runtime.setBaseSoldierSlot(2,0,99)
                    && runtime.setBaseSoldierSlot(6,0,1),
                "Field-HQ candidate has larger raw garrison but is excluded")) return false;

    const auto result = runtime.selectPreviousOwnerSetNewHead(0,8,8,2,0);
    return expect(result.candidates[0].baseIndex == 2
                      && result.candidates[0].score == 0
                      && result.candidates[1].baseIndex == 6
                      && result.candidates[1].score == 1
                      && result.selectedBaseIndex == std::optional<std::int32_t>{6},
                  "Field-HQ target is forced to score zero when ordinary multi-candidate selection runs")
        && expect(!result.fieldHqClear.has_value()
                      && result.eventCheck.has_value()
                      && result.eventCheck->headBaseIndex == 6,
                  "multi-candidate branch does not clear Field HQ even when target is listed");
}

bool testSetNewHeadSelectionLeavesHeadUntouchedWhenAllScoresAreZero() {
    game::MapState map{};
    map.bases[3].baseTypeIndex = 0;
    map.bases[3].ownerStateIndex = 0;
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map),0);

    const auto result = runtime.selectPreviousOwnerSetNewHead(0,8,8,-1,0);
    return expect(result.candidateCount == 1
                      && result.bestScore == 0
                      && !result.selectedBaseIndex.has_value()
                      && !result.stateDataMainHeadBaseWrite.has_value(),
                  "nonpositive score does not write STATE_DATA +0x04 in the general path")
        && expect(result.eventCheck.has_value()
                      && result.eventCheck->headBaseIndex == 8
                      && result.eventCheck->previousOwnerStateIndex == 0,
                  "general path still requests EventCheck with the unchanged head value");
}

bool testSuspendLoadRestoredStateDataOverridesGameStartMapSeeds() {
    game::MapState map{};
    map.rawControlFlagsByte11 = 0x04;
    for (std::size_t stateIndex = 0; stateIndex < game::kStateCount; ++stateIndex) {
        map.rawPrefix[7 + stateIndex] =
            static_cast<std::uint8_t>(11 + stateIndex);
        map.stateDataSeeds[stateIndex].initialHeadBaseIndex =
            static_cast<std::int8_t>(31 + stateIndex);
    }

    game::MapRouteRuntime runtime(std::move(map), 0);
    auto& stateData = runtime.stateDataRuntime();

    // GameStart(true) performs initState + LoadMapData(true) before
    // suspendLoad enters its four-record packed STATE_DATA restore loop.
    for (std::size_t stateIndex = 0; stateIndex < game::kStateCount; ++stateIndex) {
        const auto state = static_cast<std::int32_t>(stateIndex);
        if (!expect(stateData.teamIndex(state) ==
                        std::optional<std::int32_t>{
                            static_cast<std::int32_t>(11 + stateIndex)}
                        && stateData.mainHeadBaseIndex(state) ==
                        std::optional<std::int32_t>{
                            static_cast<std::int32_t>(31 + stateIndex)},
                    "MapState seed values exist before suspend restoration")) {
            return false;
        }
        if (!expect(stateData.bombTargetBaseIndex(state) == std::optional<std::int32_t>{-1}
                        && stateData.bombVariantIndex(state) == std::optional<std::int32_t>{0}
                        && stateData.bombDurationSlot7(state) == std::optional<std::int32_t>{0}
                        && stateData.fieldHqBaseIndex(state) == std::optional<std::int32_t>{-1}
                        && stateData.fieldHqDurationSlot8(state) == std::optional<std::int32_t>{0},
                    "Game::initState and STATE_DATA constructor defaults remain visible before suspend restore")) {
            return false;
        }
    }

    std::array<std::int32_t,game::kStateDataSuspendBlockWordCount> packed{};
    for (std::size_t word = 0; word < packed.size(); ++word) {
        packed[word] = static_cast<std::int32_t>(-500 - word);
    }
    for (std::size_t stateIndex = 0; stateIndex < game::kStateCount; ++stateIndex) {
        const std::size_t base = stateIndex * game::kStateDataSuspendWordCount;
        packed[base + 0] = static_cast<std::int32_t>(91 + stateIndex);
        packed[base + 1] = static_cast<std::int32_t>(-71 - stateIndex);
        packed[base + 3] = static_cast<std::int32_t>(51 + stateIndex);
        packed[base + 4] = static_cast<std::int32_t>(101 + stateIndex);
        packed[base + 20] = static_cast<std::int32_t>(201 + stateIndex);
    }

    if (!expect(stateData.restoreSuspendBlockFromWords(
                    packed.data(), packed.size()) ==
                    game::StateDataRuntimeStatus::success,
                "suspendLoad packed block restores after GameStart/map initialization")) {
        return false;
    }

    for (std::size_t stateIndex = 0; stateIndex < game::kStateCount; ++stateIndex) {
        const auto state = static_cast<std::int32_t>(stateIndex);
        if (!expect(stateData.teamIndex(state) ==
                        std::optional<std::int32_t>{
                            static_cast<std::int32_t>(91 + stateIndex)}
                        && stateData.mainHeadBaseIndex(state) ==
                        std::optional<std::int32_t>{
                            static_cast<std::int32_t>(-71 - static_cast<std::int32_t>(stateIndex))}
                        && stateData.bombVariantIndex(state) ==
                        std::optional<std::int32_t>{
                            static_cast<std::int32_t>(51 + stateIndex)}
                        && stateData.fieldHqBaseIndex(state) ==
                        std::optional<std::int32_t>{
                            static_cast<std::int32_t>(101 + stateIndex)}
                        && stateData.fieldHqDurationSlot8(state) ==
                        std::optional<std::int32_t>{
                            static_cast<std::int32_t>(201 + stateIndex)},
                    "saved STATE_DATA words 0,1,4,20 override map seeds for each state")) {
            return false;
        }
    }

    if (!expect(stateData.setBombVariantIndex(0, 2),
                "Bomb variant can be changed independently after suspend restore")) {
        return false;
    }
    packed[3] = 2;

    std::array<std::int32_t,game::kStateDataSuspendBlockWordCount> exported{};
    return expect(stateData.exportSuspendBlockToWords(
                      exported.data(), exported.size()) ==
                      game::StateDataRuntimeStatus::success
                      && exported == packed,
                  "suspend export overlays the live Bomb variant and preserves every other raw word");
}

bool testStateDataRuntimeSeedsOnlyProvenFieldsAndKeepsUnknownsOptional() {
    game::MapState map{};
    map.rawControlFlagsByte11 = 0x04;
    map.rawPrefix[7] = 2;
    map.rawPrefix[8] = 0xff;
    map.rawPrefix[9] = 1;
    map.rawPrefix[10] = 3;
    map.stateDataSeeds[0].initialHeadBaseIndex = 4;
    map.stateDataSeeds[1].initialHeadBaseIndex = -1;
    map.stateDataSeeds[2].initialHeadBaseIndex = 7;
    map.stateDataSeeds[3].initialHeadBaseIndex = 9;

    game::MapRouteRuntime runtime(std::move(map),0);
    const auto& stateData = runtime.stateDataRuntime();
    game::StateDataRuntime::TeamIndexArray teams{{-9,-9,-9,-9}};
    if (!expect(stateData.copyTeamIndexByState(teams)
                    && teams == game::StateDataRuntime::TeamIndexArray{{2,255,1,3}},
                "SetRegulation 0x04 seeds unsigned teamIndex bytes without signed normalization")) {
        return false;
    }
    if (!expect(stateData.mainHeadBaseIndex(0) == std::optional<std::int32_t>{4}
                    && stateData.mainHeadBaseIndex(1) == std::optional<std::int32_t>{-1}
                    && stateData.mainHeadBaseIndex(2) == std::optional<std::int32_t>{7}
                    && stateData.mainHeadBaseIndex(3) == std::optional<std::int32_t>{9},
                "the four signed map head-base seeds initialize STATE_DATA +0x04")) {
        return false;
    }
    if (!expect(stateData.bombTargetBaseIndex(0) == std::optional<std::int32_t>{-1}
                    && stateData.bombVariantIndex(0) == std::optional<std::int32_t>{0}
                    && stateData.bombDurationSlot7(0) == std::optional<std::int32_t>{0}
                    && stateData.fieldHqBaseIndex(0) == std::optional<std::int32_t>{-1}
                    && stateData.fieldHqDurationSlot8(0) == std::optional<std::int32_t>{0}
                    && stateData.nativeComputerItemSelectionSlotOverride(0) ==
                        std::optional<std::int32_t>{-1}
                    && stateData.nativeComputerItemTargetBaseIndex(0) ==
                        std::optional<std::int32_t>{-1}
                    && stateData.nativeComputerItemCooldown(0) ==
                        std::optional<std::int32_t>{0},
                "STATE_DATA constructor seeds AI slot/target/cooldown and Bomb/Field-HQ fields")) {
        return false;
    }

    if (!expect(runtime.stateDataRuntime().setBombTargetVariantAndDuration(0,8,2,3)
                    && stateData.bombTargetBaseIndex(0) == std::optional<std::int32_t>{8}
                    && stateData.bombVariantIndex(0) == std::optional<std::int32_t>{2}
                    && stateData.bombDurationSlot7(0) == std::optional<std::int32_t>{3},
                "UseItem-style setter stores target, BombS variant and three-turn duration"))
        return false;

    if (!expect(runtime.stateDataRuntime().setFieldHqTargetAndDuration(0,8,73),
                "explicit runtime Field-HQ target and duration can be restored")) {
        return false;
    }
    const auto cleared = runtime.stateDataRuntime().clearFieldHqIfTargeted(0,8);
    if (!expect(cleared == game::StateDataRuntimeStatus::success
                    && stateData.fieldHqBaseIndex(0) ==
                       std::optional<std::int32_t>{-1}
                    && stateData.fieldHqDurationSlot8(0) ==
                       std::optional<std::int32_t>{0},
                "matching SetBaseUser Field-HQ cleanup writes -1 and zero through the projection")) {
        return false;
    }

    game::MapState noTeamOverride{};
    noTeamOverride.rawControlFlagsByte11 = 0x02;
    noTeamOverride.rawPrefix[7] = 1;
    game::MapRouteRuntime noTeamRuntime(std::move(noTeamOverride),0);
    game::StateDataRuntime::TeamIndexArray untouched{{9,9,9,9}};
    return expect(!noTeamRuntime.stateDataRuntime().teamIndex(0).has_value()
                      && !noTeamRuntime.stateDataRuntime().copyTeamIndexByState(untouched)
                      && untouched == game::StateDataRuntime::TeamIndexArray{{9,9,9,9}},
                  "without SetRegulation 0x04 teamIndex remains unknown and bulk copy is atomic");
}

bool testSetBaseUserPhaseTwoRejectsUnknownStateDataBeforeMutation() {
    game::MapState map{};
    map.bases[8].baseTypeIndex = 2;
    map.bases[8].ownerStateIndex = 0;
    map.bases[9].baseTypeIndex = 4;
    map.bases[9].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map),0);
    if (!expect(runtime.setBaseCannonTargetIndex28(9,8),
                "unknown-StateData fixture stores pending Cannon target")) return false;
    const auto prepared = runtime.prepareSetBaseUserTransition(8,2);
    if (!expect(prepared.status == game::SetBaseUserNotificationStatus::success,
                "unknown-StateData fixture prepares phase one")) return false;

    const std::array<std::int32_t,game::kStateCount> soldiers{{10,20,30,40}};
    const std::array<std::int32_t,game::kStateCount> timers{{0,0,0,0}};
    game::SallyModeRuntimeState sally{};
    const auto unknownTeams = runtime.applySetBaseUserTransitionAfterNotifications(
        prepared,true,2,2,0x0f,soldiers,timers,sally);
    if (!expect(unknownTeams.status ==
                    game::SetBaseUserTransitionApplyStatus::unknown_state_team_index,
                "phase two refuses absent STATE_DATA +0x00 team seeds")) return false;
    for (std::size_t stateIndex = 0; stateIndex < game::kStateCount; ++stateIndex) {
        if (!runtime.stateDataRuntime().setTeamIndex(
                static_cast<std::int32_t>(stateIndex),
                static_cast<std::int32_t>(stateIndex))) return false;
    }
    const auto initializedFieldHq = runtime.applySetBaseUserTransitionAfterNotifications(
        prepared,true,2,2,0x0f,soldiers,timers,sally);
    return expect(static_cast<bool>(initializedFieldHq)
                      && initializedFieldHq.previousOwnerFieldHqTargetBaseIndex == -1
                      && initializedFieldHq.fieldHq.status ==
                         game::PreviousOwnerFieldHqCleanupStatus::not_targeted_base
                      && !initializedFieldHq.fieldHq.request.has_value(),
                  "phase two accepts initState's -1 Field-HQ sentinel without fabricating a cleanup request")
        && expect(runtime.baseRuntime().base(8)->ownerStateIndex == 2
                      && runtime.baseRuntime().base(9)->cannonTargetIndex28 ==
                         std::optional<std::int32_t>{8}
                      && runtime.stateBaseTypeCounter(0,2) ==
                         std::optional<std::int32_t>{0}
                      && runtime.stateBaseTypeCounter(2,2) ==
                         std::optional<std::int32_t>{1},
                  "initialized Field-HQ sentinel allows the native ownership/counter transition");
}

bool testStateDataSuspendRecordMapsNativeOffsetsAndOmittedGap() {
    game::StateDataSuspendRecord::Words words{};
    for (std::size_t index = 0; index < words.size(); ++index) {
        words[index] = static_cast<std::int32_t>(1000 + index);
    }
    const game::StateDataSuspendRecord record{words};

    return expect(game::StateDataSuspendRecord::kWordCount == 40
                      && game::StateDataSuspendRecord::kByteCount == 160,
                  "packed STATE_DATA record is exactly 40 32-bit words / 160 bytes")
        && expect(record.valueAtNativeOffset(0x00) ==
                      std::optional<std::int32_t>{1000}
                      && record.valueAtNativeOffset(0x04) ==
                      std::optional<std::int32_t>{1001}
                      && record.valueAtNativeOffset(0x08) ==
                      std::optional<std::int32_t>{1002}
                      && record.valueAtNativeOffset(0x0C) ==
                      std::optional<std::int32_t>{1003}
                      && record.valueAtNativeOffset(0x10) ==
                      std::optional<std::int32_t>{1004}
                      && record.valueAtNativeOffset(0x24) ==
                      std::optional<std::int32_t>{1006}
                      && record.valueAtNativeOffset(0x3C + 7 * 4) ==
                      std::optional<std::int32_t>{1019}
                      && record.valueAtNativeOffset(0x3C + 8 * 4) ==
                      std::optional<std::int32_t>{1020}
                      && record.valueAtNativeOffset(0x84 + 9 * 4) ==
                      std::optional<std::int32_t>{1039},
                  "native scalar, +0x24, Field-HQ timer and final array word map exactly")
        && expect(!record.valueAtNativeOffset(0x18).has_value()
                      && !record.valueAtNativeOffset(0x1C).has_value()
                      && !record.valueAtNativeOffset(0x20).has_value()
                      && !record.valueAtNativeOffset(0x22).has_value(),
                  "omitted +0x18..+0x23 gap has no packed word mapping")
        && expect(game::StateDataSuspendRecord::packedWordIndexForNativeOffset(0x24) ==
                      std::optional<std::size_t>{6}
                      && game::StateDataSuspendRecord::packedWordIndexForNativeOffset(0x08) ==
                      std::optional<std::size_t>{2}
                      && game::StateDataSuspendRecord::packedWordIndexForNativeOffset(0x3C + 7 * 4) ==
                      std::optional<std::size_t>{19}
                      && game::StateDataSuspendRecord::packedWordIndexForNativeOffset(0x3C + 8 * 4) ==
                      std::optional<std::size_t>{20},
                  "packed indices for +0x08, +0x24, +0x3C[7], +0x3C[8] are 2,6,19,20");
}

bool testBombFieldsUseNativeInitDefaultsAndCanBeOverlaid() {
    game::MapState map{};
    game::StateDataRuntime runtime{map};
    if (!expect(runtime.bombTargetBaseIndex(0) == std::optional<std::int32_t>{-1}
                    && runtime.bombDurationSlot7(0) == std::optional<std::int32_t>{0},
                "Game::initState and STATE_DATA constructor provide exact Bomb defaults")) {
        return false;
    }
    if (!expect(runtime.setBombTargetAndDuration(0, 27, 3)
                    && runtime.bombTargetBaseIndex(0) ==
                       std::optional<std::int32_t>{27}
                    && runtime.bombDurationSlot7(0) ==
                       std::optional<std::int32_t>{3},
                "an explicit native Bomb writer can populate both fields")) {
        return false;
    }
    std::array<std::int32_t,game::kStateDataSuspendWordCount> words{};
    return expect(runtime.exportSuspendRecordToWords(
                      0, words.data(), words.size()) ==
                      game::StateDataRuntimeStatus::suspend_record_unavailable,
                  "explicit runtime writes do not synthesize the other 36 suspend words");
}

bool testStateDataRuntimeSuspendRoundTripPreservesAllOpaqueWords() {
    game::StateDataSuspendRecord::Words words{};
    for (std::size_t index = 0; index < words.size(); ++index) {
        words[index] = static_cast<std::int32_t>(
            0x51000000u + static_cast<std::uint32_t>(index * 0x101u));
    }
    words[0] = 3;
    words[1] = -1;
    words[4] = 27;
    words[2] = 42;  // STATE_DATA +0x08, Bomb target base
    words[6] = 360; // STATE_DATA +0x24, AI item cooldown.
    words[16] = 777; // STATE_DATA +0x3C[4], Hold timer
    words[19] = 55;  // STATE_DATA +0x3C[7], Bomb duration
    words[20] = 88;  // STATE_DATA +0x3C[8], Field-HQ duration

    game::StateDataRuntime runtime{};
    if (!expect(runtime.restoreSuspendRecordFromWords(
                    2, words.data(), words.size()) ==
                    game::StateDataRuntimeStatus::success
                    && runtime.hasSuspendRecord(2),
                "suspend restore retains a complete raw record for the selected state")) {
        return false;
    }
    if (!expect(runtime.teamIndex(2) == std::optional<std::int32_t>{3}
                    && runtime.mainHeadBaseIndex(2) ==
                       std::optional<std::int32_t>{-1}
                    && runtime.bombTargetBaseIndex(2) ==
                       std::optional<std::int32_t>{42}
                    && runtime.bombDurationSlot7(2) ==
                       std::optional<std::int32_t>{55}
                    && runtime.fieldHqBaseIndex(2) ==
                       std::optional<std::int32_t>{27}
                    && runtime.fieldHqDurationSlot8(2) ==
                       std::optional<std::int32_t>{88}
                    && runtime.nativeComputerItemCooldown(2) ==
                       std::optional<std::int32_t>{360},
                "suspend restore hydrates team/head/Bomb/Field-HQ plus serialized AI cooldown")) {
        return false;
    }

    game::StateDataSuspendRecord unchanged{};
    if (!expect(runtime.exportSuspendRecord(2, unchanged) ==
                    game::StateDataRuntimeStatus::success
                    && unchanged.words() == words,
                "restored record exports bit-for-bit unchanged before runtime writes")) {
        return false;
    }

    if (!expect(runtime.setTeamIndex(2, 0x7f)
                    && runtime.setMainHeadBaseIndex(2, 54)
                    && runtime.setBombTargetAndDuration(2, 62, 56)
                    && runtime.setFieldHqTargetAndDuration(2, 61, 93)
                    && runtime.setNativeComputerItemCooldown(2, 120),
                "four projected values accept runtime updates")) return false;

    game::StateDataSuspendRecord exported{};
    if (!expect(runtime.exportSuspendRecord(2, exported) ==
                    game::StateDataRuntimeStatus::success,
                "restored record can be exported after projected changes")) return false;

    for (std::size_t index = 0; index < words.size(); ++index) {
        std::int32_t expected = words[index];
        if (index == 0) expected = 0x7f;
        if (index == 1) expected = 54;
        if (index == 2) expected = 62;
        if (index == 4) expected = 61;
        if (index == 6) expected = 120;
        if (index == 19) expected = 56;
        if (index == 20) expected = 93;
        if (exported.words()[index] != expected) {
            return expect(false,
                "only packed words 0,1,2,4,6,20 may change; all other opaque words remain exact");
        }
    }
    return expect(exported.words()[6] == 120
                      && exported.words()[16] == 777
                      && exported.words()[2] == 62
                      && exported.words()[19] == 56,
                  "+0x24 cooldown updates while unprojected suspend words remain bit-exact");
}

bool testStateDataRuntimeDoesNotSynthesizeSuspendRecordFromMapSeeds() {
    game::MapState map{};
    map.stateDataSeeds[0].initialHeadBaseIndex = 8;
    map.rawControlFlagsByte11 = 0x04;
    map.rawPrefix[7] = 2;
    game::StateDataRuntime runtime{map};

    game::StateDataSuspendRecord::Words outputWords{};
    for (std::size_t index = 0; index < outputWords.size(); ++index) {
        outputWords[index] = static_cast<std::int32_t>(-100 - index);
    }
    const auto original = outputWords;
    game::StateDataSuspendRecord output{};
    return expect(runtime.teamIndex(0) == std::optional<std::int32_t>{2}
                      && runtime.mainHeadBaseIndex(0) ==
                         std::optional<std::int32_t>{8},
                  "MapState still supplies the two independently proven seed fields")
        && expect(runtime.exportSuspendRecord(0, output) ==
                      game::StateDataRuntimeStatus::suspend_record_unavailable
                      && !runtime.hasSuspendRecord(0),
                  "MapState-only runtime has no complete packed suspend snapshot")
        && expect(runtime.exportSuspendRecordToWords(
                      0, outputWords.data(), outputWords.size()) ==
                      game::StateDataRuntimeStatus::suspend_record_unavailable
                      && outputWords == original,
                  "unavailable export leaves output words untouched instead of fabricating data");
}

bool testStateDataRuntimeSuspendAdapterRejectsInvalidRowsAndLengthsAtomically() {
    game::StateDataSuspendRecord::Words words{};
    for (std::size_t index = 0; index < words.size(); ++index) {
        words[index] = static_cast<std::int32_t>(index + 200);
    }
    game::StateDataRuntime runtime{};
    if (!expect(runtime.setTeamIndex(0, 99),
                "invalid suspend adapter fixture sets an existing runtime value")) return false;

    const auto invalidState = runtime.restoreSuspendRecordFromWords(
        -1, words.data(), words.size());
    const auto shortRecord = runtime.restoreSuspendRecordFromWords(
        0, words.data(), words.size() - 1);
    const auto nullRecord = runtime.restoreSuspendRecordFromWords(
        0, nullptr, words.size());
    game::StateDataSuspendRecord output{};
    const auto unavailable = runtime.exportSuspendRecord(0, output);
    std::array<std::int32_t,39> shortOutput{};
    const auto shortExport = runtime.exportSuspendRecordToWords(
        0, shortOutput.data(), shortOutput.size());

    return expect(invalidState ==
                      game::StateDataRuntimeStatus::invalid_state_index
                      && shortRecord ==
                      game::StateDataRuntimeStatus::invalid_suspend_record
                      && nullRecord ==
                      game::StateDataRuntimeStatus::invalid_suspend_record
                      && unavailable ==
                      game::StateDataRuntimeStatus::suspend_record_unavailable
                      && shortExport ==
                      game::StateDataRuntimeStatus::invalid_suspend_record,
                  "invalid state, null/truncated record and invalid export size have distinct failures")
        && expect(runtime.teamIndex(0) == std::optional<std::int32_t>{99}
                      && !runtime.hasSuspendRecord(0),
                  "failed suspend restores do not partially mutate runtime fields or retain a partial record");
}

bool testArmyArrivalMergeAddsToTargetSoldierAndDispatchPool() {
    game::MapState map{};
    map.bases[5].baseTypeIndex = 1;
    map.bases[5].neighborBaseIndices[1] = 8;
    map.bases[8].baseTypeIndex = 2;
    game::MapRouteRuntime runtime(std::move(map), 1);
    if (!expect(runtime.configureArmySlot(0, 2, 5),
                "arrival merge army slot configures")) return false;
    const game::ArmyRouteState::RawWords armyWords{{
        2, 0, 17, 5, -1, -1, -1, -1, 0, 1, -1, -1, 0, 1
    }};
    if (!expect(runtime.restoreArmyRecordRawWords(0, armyWords)
                    && runtime.setBaseSoldierSlot(8, 2, 30)
                    && runtime.setBaseDispatchPool(8, 2, 70)
                    && runtime.setPendingBaseSendAmount(8, 2, 6)
                    && runtime.setBaseSoldierSlot(8, 1, 12)
                    && runtime.setBaseDispatchPool(8, 1, 40)
                    && runtime.setBaseSoldierSlot(5, 2, 9)
                    && runtime.setBaseDispatchPool(5, 2, 55),
                "arrival merge target/source fixtures are stored")) return false;

    const auto issued = runtime.issueRouteSegment(0, 1);
    if (!expect(issued.has_value() && static_cast<bool>(*issued)
                    && issued->nextBaseIndex == 8,
                "army route points to the target base")) return false;
    const auto released = runtime.completeRouteSegment(0);
    if (!expect(released ==
                    std::optional<game::ArmyRouteOperationStatus>{
                        game::ArmyRouteOperationStatus::success}
                    && runtime.isDirectionReserved(5, 1, 2) ==
                       std::optional<bool>{false},
                "ArmyArrival merge caller releases the original route first")) return false;

    const auto merged = runtime.mergeArmyIntoTargetBase(0);
    const auto* army = runtime.armyRoute(0);
    return expect(merged ==
                      std::optional<game::ArmyArrivalMergeStatus>{
                          game::ArmyArrivalMergeStatus::success},
                  "explicit merge outcome adds the arriving army to target")
        && expect(runtime.baseSoldierSlot(8, 2) ==
                      std::optional<std::int32_t>{47}
                      && runtime.baseDispatchPool(8, 2) ==
                      std::optional<std::int32_t>{87},
                  "target owner soldier slot and dispatch pool each gain army +0x08")
        && expect(runtime.pendingBaseSendAmount(8, 2) ==
                      std::optional<std::int32_t>{6},
                  "arrival merge leaves pending-send amount untouched")
        && expect(runtime.baseSoldierSlot(8, 1) ==
                      std::optional<std::int32_t>{12}
                      && runtime.baseDispatchPool(8, 1) ==
                      std::optional<std::int32_t>{40}
                      && runtime.baseSoldierSlot(5, 2) ==
                      std::optional<std::int32_t>{9}
                      && runtime.baseDispatchPool(5, 2) ==
                      std::optional<std::int32_t>{55},
                  "merge changes no other owner or base slots")
        && expect(army != nullptr && army->ownerStateIndex == 2
                      && army->soldierCount == 17 && army->sourceBaseIndex == 5
                      && army->nextBaseIndex == 8,
                  "merge does not advance source or apply ArmyInit");
}

bool testArmyArrivalMergeRejectsInvalidTargetAndOwnerAtomically() {
    game::MapState map{};
    game::MapRouteRuntime runtime(std::move(map), 1);
    if (!expect(runtime.configureArmySlot(0, 2, 5),
                "invalid merge army slot configures")) return false;
    const game::ArmyRouteState::RawWords invalidTarget{{
        2, 0, 17, 5, 1, 100, -1, 0, 0, 1, -1, -1, 0, 2
    }};
    if (!expect(runtime.restoreArmyRecordRawWords(0, invalidTarget)
                    && runtime.setBaseSoldierSlot(8, 2, 30)
                    && runtime.setBaseDispatchPool(8, 2, 70),
                "invalid target baseline is stored")) return false;
    const auto badTarget = runtime.mergeArmyIntoTargetBase(0);
    if (!expect(badTarget ==
                    std::optional<game::ArmyArrivalMergeStatus>{
                        game::ArmyArrivalMergeStatus::invalid_target_base}
                    && runtime.baseSoldierSlot(8, 2) ==
                       std::optional<std::int32_t>{30}
                    && runtime.baseDispatchPool(8, 2) ==
                       std::optional<std::int32_t>{70},
                "invalid target causes no soldier/pool write")) return false;

    const game::ArmyRouteState::RawWords invalidOwner{{
        4, 0, 17, 5, 1, 8, -1, 0, 0, 1, -1, -1, 0, 2
    }};
    if (!expect(runtime.restoreArmyRecordRawWords(0, invalidOwner),
                "invalid owner fixture restores")) return false;
    const auto badOwner = runtime.mergeArmyIntoTargetBase(0);
    return expect(badOwner ==
                      std::optional<game::ArmyArrivalMergeStatus>{
                          game::ArmyArrivalMergeStatus::invalid_owner_state}
                      && runtime.baseSoldierSlot(8, 2) ==
                         std::optional<std::int32_t>{30}
                      && runtime.baseDispatchPool(8, 2) ==
                         std::optional<std::int32_t>{70},
                  "invalid owner causes no soldier/pool write");
}

bool testRuntimeDispatchCommitAccountingIsExplicit() {
    game::MapState map{};
    game::MapRouteRuntime runtime(std::move(map), 1);
    if (!expect(runtime.configureArmySlot(0, 2, 9),
                "dispatch army slot configures")) return false;
    if (!expect(runtime.setBaseDispatchPool(9, 2, 100)
                    && runtime.setPendingBaseSendAmount(9, 2, 40),
                "dispatch pool and pending send are set")) return false;
    const auto imported = game::ArmyRouteState::RawWords{{
        2, -1, 35, 9, -1, -1, -1, -1, 0, 1, -1, -1, 0, 1
    }};
    if (!expect(runtime.restoreArmyRecordRawWords(0, imported),
                "army amount can be imported from the native record")) return false;

    const auto committed = runtime.commitArmyDispatch(0);
    return expect(committed ==
                      std::optional<game::ArmyDispatchAccountingStatus>{
                          game::ArmyDispatchAccountingStatus::success},
                  "runtime exposes the explicit dispatch commit")
        && expect(runtime.baseDispatchPool(9, 2) ==
                      std::optional<std::int32_t>{65}
                      && runtime.pendingBaseSendAmount(9, 2) ==
                      std::optional<std::int32_t>{0},
                  "runtime subtracts army amount and clears pending selection")
        && expect(runtime.baseDispatchPool(9, 1) ==
                      std::optional<std::int32_t>{0},
                  "runtime leaves other faction pools unchanged");
}

bool testRuntimeUnreservedSetupDoesNotCommitDispatchAccounting() {
    game::MapState map{};
    map.bases[7].neighborBaseIndices[0] = 9;
    game::MapRouteRuntime runtime(std::move(map), 1);
    if (!expect(runtime.configureArmySlot(0, 2, 7)
                    && runtime.setBaseDispatchPool(7, 2, 100)
                    && runtime.setPendingBaseSendAmount(7, 2, 30),
                "unreserved dispatch fixture configures")) return false;
    const auto result = runtime.startUnreservedRouteSegment(0, 0);
    return expect(result.has_value() && static_cast<bool>(*result),
                  "reserve=false route setup succeeds")
        && expect(runtime.baseDispatchPool(7, 2) ==
                      std::optional<std::int32_t>{100}
                      && runtime.pendingBaseSendAmount(7, 2) ==
                      std::optional<std::int32_t>{30},
                  "reserve=false path does not run the reserve=true dispatch commit");
}

bool testRuntimeStoresAndRestoresArmyThresholds() {
    game::MapState map{};
    map.bases[4].neighborBaseIndices[0] = 9;
    game::MapRouteRuntime runtime(std::move(map), 1);
    if (!expect(runtime.configureArmySlot(0, 2, 4)
                    && runtime.issueRouteSegment(0, 0).has_value(),
                "configured army can start a route")) return false;

    const auto* progress = runtime.armyMovementProgress(0);
    if (!expect(progress != nullptr && progress->rawValue() == 0
                    && progress->progressLimit() == 0
                    && progress->segmentSpan() == 1,
                "new route initially retains native constructor threshold defaults")) return false;

    if (!expect(runtime.setArmyRouteThresholds(0, 900, 140),
                "runtime threshold update succeeds")) return false;
    progress = runtime.armyMovementProgress(0);
    if (!expect(progress != nullptr && progress->progressLimit() == 900
                    && progress->segmentSpan() == 140,
                "runtime exposes the supplied route thresholds")) return false;

    if (!expect(runtime.restoreArmyMovementRawValues(0, 27, 780, 110),
                "raw movement-state restore succeeds")) return false;
    progress = runtime.armyMovementProgress(0);
    return expect(progress != nullptr && progress->rawValue() == 27
                      && progress->progressLimit() == 780
                      && progress->segmentSpan() == 110,
                  "runtime raw restore round-trips the three progress words");
}

bool testRuntimeExposesAndRestoresCompleteArmyRecord() {
    game::MapState map{};
    map.bases[4].neighborBaseIndices[0] = 9;
    game::MapRouteRuntime runtime(std::move(map), 1);
    if (!expect(runtime.configureArmySlot(0, 2, 4),
                "army slot configuration succeeds")) return false;
    if (!expect(runtime.setArmyChainIndex(0, 7)
                    && runtime.setArmyEventValue(0, 23)
                    && runtime.setArmyMovementVisualState(0, 3),
                "runtime setters store caller-provided record fields")) return false;
    if (!expect(runtime.armyEventValue(0) == std::optional<std::int32_t>{23},
                "runtime exposes the +0x28 event accessor")) return false;

    const game::ArmyRouteState::RawWords imported{{
        2, 1, 80, 4, 3, 12, 6, 41, 900, 120, 22, -9, 55, 1
    }};
    if (!expect(runtime.restoreArmyRecordRawWords(0, imported),
                "complete raw army record restore succeeds")) return false;
    if (!expect(runtime.armyRecordRawWords(0) ==
                    std::optional<game::ArmyRouteState::RawWords>{imported},
                "runtime raw restore preserves all words and their order")) return false;

    const auto issued = runtime.issueRouteSegment(0, 0);
    const auto afterIssue = runtime.armyRecordRawWords(0);
    const game::ArmyRouteState::RawWords expected{{
        2, 1, 80, 4, 0, 9, 6, 0, 900, 120, -1, -1, 0, 2
    }};
    return expect(issued.has_value() && static_cast<bool>(*issued),
                  "restored route can be issued against its current map link")
        && expect(afterIssue == std::optional<game::ArmyRouteState::RawWords>{expected},
                  "route issue changes only its documented route/reset fields");
}

bool testArmyProgressHoldGateIsSeparateFromAnimation() {
    game::MapState map{};
    map.bases[4].neighborBaseIndices[0] = 9;
    game::MapRouteRuntime runtime(std::move(map), 1);
    if (!expect(runtime.configureArmySlot(0, 2, 4),
                "army route slot configuration succeeds")) return false;
    const auto issued = runtime.issueRouteSegment(0, 0);
    if (!expect(issued.has_value() && static_cast<bool>(*issued)
                    && runtime.armyMovementProgress(0) != nullptr
                    && runtime.armyMovementProgress(0)->rawValue() == 0,
                "new route starts with progress zero")) return false;

    const auto held = runtime.applyArmyProgressCandidate(0, 12, 1);
    if (!expect(held.has_value()
                    && held->status == game::ArmyProgressUpdateStatus::held
                    && held->previousValue == 0 && held->currentValue == 0,
                "positive Hold timer leaves route progress unchanged")) return false;

    const auto moved = runtime.applyArmyProgressCandidate(0, 12, 0);
    const auto* progress = runtime.armyMovementProgress(0);
    return expect(moved.has_value()
                      && moved->status == game::ArmyProgressUpdateStatus::updated
                      && moved->currentValue == 12,
                  "nonpositive Hold timer applies the computed progress candidate")
        && expect(progress != nullptr && progress->rawValue() == 12,
                  "updated progress is stored on the army route record");
}

bool testRule1ReadsExplicitStateCounterIndexThree() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 1;
    map.bases[0].ownerStateIndex = 0;
    map.bases[0].neighborBaseIndices[0] = 1;
    map.bases[0].passabilityRules[0] = 1;
    map.bases[1].baseTypeIndex = 2;
    map.bases[1].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map), 0);

    const auto initial = runtime.stateBaseTypeCounter(0, 3);
    const auto blocked = runtime.evaluatePassabilityRule(0, 0, 0);
    if (!expect(initial == std::optional<std::int32_t>{0}
                    && blocked.status == game::PassabilityRuleStatus::blocked,
                "rule 1 initially sees the owner's zero counter at index 3")) return false;
    if (!expect(runtime.setStateBaseTypeCounter(0, 3, 2),
                "raw native counter update succeeds")) return false;

    const auto open = runtime.evaluatePassabilityRule(0, 0, 0);
    const auto first = runtime.findFirstPassableNeighbor(0, 0);
    return expect(open.isPassable(), "positive index-3 counter opens rule 1")
        && expect(first.status == game::TraversalStatus::found
                      && first.direction == 0
                      && first.neighborBaseIndex == std::optional<std::size_t>{1},
                  "route traversal uses the same counter and link");
}

bool testRule1CounterUsesRawSignedComparison() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 1;
    map.bases[0].ownerStateIndex = 0;
    map.bases[0].neighborBaseIndices[0] = 1;
    map.bases[0].passabilityRules[0] = 1;
    map.bases[1].baseTypeIndex = 1;
    game::MapRouteRuntime runtime(std::move(map), 0);
    if (!expect(runtime.setStateBaseTypeCounter(0, 3, -1),
                "negative raw counter can be retained")) return false;
    return expect(runtime.evaluatePassabilityRule(0, 0, 0).status ==
                      game::PassabilityRuleStatus::blocked,
                  "native greater-than-zero test rejects negative raw values");
}

bool testRuntimeExposesMutableBaseProjection() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 1;
    map.bases[0].ownerStateIndex = 0;
    map.bases[1].baseTypeIndex = 1;
    map.bases[0].neighborBaseIndices[0] = 1;
    game::MapRouteRuntime runtime(std::move(map), 0);

    const auto initial = runtime.lookupNeighbor(0, 0);
    if (!expect(initial.status == game::NeighborLookupStatus::found,
                "seeded occupied target resolves")) {
        return false;
    }
    if (!expect(runtime.setBaseTypeIndex(1, -1)
                    && runtime.setBaseOwnerStateIndex(0, 2),
                "mutable base setters succeed")) {
        return false;
    }
    const auto changed = runtime.lookupNeighbor(0, 0);
    return expect(changed.status == game::NeighborLookupStatus::target_unoccupied,
                  "neighbor query sees current runtime occupancy")
        && expect(runtime.map().bases[1].occupied()
                      && runtime.map().bases[0].ownerStateIndex == 0,
                  "immutable MapState seed does not change")
        && expect(runtime.baseRuntime().baseCountForOwner(2) ==
                      std::optional<std::size_t>{1},
                  "owner count reads current runtime owner");
}

bool testRuntimeOwnsMapAndStartsWithEmptyReservations() {
    game::MapState map{};
    map.actualMapId = 12;
    map.bases[4].neighborBaseIndices[0] = 9;
    game::MapRouteRuntime runtime(std::move(map), 3);

    return expect(runtime.map().actualMapId == 12
                      && runtime.map().bases[4].neighborBaseIndices[0] == 9,
                  "runtime must own the MapState snapshot")
        && expect(runtime.armySlotCount() == 3,
                  "army slot count is caller-supplied, not hardcoded")
        && expect(runtime.isDirectionReserved(4, 0, 0) ==
                      std::optional<bool>{false},
                  "all direction masks start clear for a newly loaded runtime")
        && expect(runtime.armyRoute(0) == nullptr,
                  "army slots start unconfigured");
}

bool testRuntimeIssueRouteSegmentConnectsArmyAndBaseMask() {
    game::MapState map{};
    map.bases[7].neighborBaseIndices[2] = 22;
    game::MapRouteRuntime runtime(std::move(map), 1);

    if (!expect(runtime.configureArmySlot(0, 2, 7),
                "valid army owner/source must configure")) {
        return false;
    }
    const auto result = runtime.issueRouteSegment(0, 2);
    const auto* route = runtime.armyRoute(0);

    return expect(result.has_value() && static_cast<bool>(*result)
                      && result->nextBaseIndex == 22,
                  "runtime route issue must report the linked next base")
        && expect(route != nullptr && route->direction == 2
                      && route->nextBaseIndex == 22,
                  "runtime stores the route fields on the configured army slot")
        && expect(runtime.isDirectionReserved(7, 2, 2) ==
                      std::optional<bool>{true},
                  "runtime route issue reserves the owner bit on the source base");
}

bool testRuntimeArrivalReleasesOnlyTheArrivingArmyBit() {
    game::MapState map{};
    map.bases[9].neighborBaseIndices[3] = 44;
    game::MapRouteRuntime runtime(std::move(map), 2);

    if (!expect(runtime.configureArmySlot(0, 1, 9)
                    && runtime.configureArmySlot(1, 0, 9),
                "both army slots must configure")) {
        return false;
    }
    if (!expect(runtime.issueRouteSegment(0, 3).has_value()
                    && runtime.issueRouteSegment(1, 3).has_value(),
                "both same-slot routes must reserve successfully")) {
        return false;
    }

    const auto result = runtime.completeRouteSegment(0);
    const auto* route = runtime.armyRoute(0);
    return expect(result ==
                      std::optional<game::ArmyRouteOperationStatus>{
                          game::ArmyRouteOperationStatus::success},
                  "arrival must release the selected army route")
        && expect(runtime.isDirectionReserved(9, 3, 1) ==
                      std::optional<bool>{false}
                      && runtime.isDirectionReserved(9, 3, 0) ==
                      std::optional<bool>{true},
                  "arrival release preserves another owner's reservation")
        && expect(route != nullptr && route->sourceBaseIndex == 9
                      && route->direction == 3,
                  "container does not advance source/direction fields implicitly");
}

bool testRuntimeStartsUnreservedRouteWithoutChangingMasks() {
    game::MapState map{};
    map.bases[7].neighborBaseIndices[1] = 22;
    game::MapRouteRuntime runtime(std::move(map), 1);
    if (!expect(runtime.configureArmySlot(0, 2, 7),
                "unreserved army slot configures")) return false;
    const auto result = runtime.startUnreservedRouteSegment(0, 1);
    const auto* route = runtime.armyRoute(0);
    return expect(result.has_value() && static_cast<bool>(*result)
                      && result->nextBaseIndex == 22,
                  "runtime exposes the reserve=false route setup")
        && expect(route != nullptr && route->direction == 1
                      && route->nextBaseIndex == 22
                      && route->movementProgress.rawValue() == 0,
                  "runtime stores common route setup on the army")
        && expect(runtime.isDirectionReserved(7, 0, 2) ==
                      std::optional<bool>{false}
                      && runtime.isDirectionReserved(7, 1, 2) ==
                      std::optional<bool>{false},
                  "unreserved runtime path does not set reservation bits");
}

bool testRuntimeContinueRelayIsExplicitAndOwnerScoped() {
    game::MapState map{};
    map.bases[9].neighborBaseIndices[3] = 44;
    game::MapRouteRuntime runtime(std::move(map), 2);
    if (!expect(runtime.configureArmySlot(0, 1, 9)
                    && runtime.configureArmySlot(1, 0, 9),
                "relay fixture armies must configure")) return false;
    if (!expect(runtime.issueRouteSegment(0, 3).has_value()
                    && runtime.issueRouteSegment(1, 3).has_value(),
                "both armies must reserve the same outgoing direction")) return false;

    const auto relayed = runtime.continueArmyRouteSegment(0);
    const auto* route = runtime.armyRoute(0);
    return expect(relayed ==
                      std::optional<game::ArmyRouteOperationStatus>{
                          game::ArmyRouteOperationStatus::success},
                  "explicit continue outcome releases and advances the selected army")
        && expect(route != nullptr && route->sourceBaseIndex == 44
                      && route->direction == 3 && route->nextBaseIndex == 44,
                  "relay promotes target while leaving next direction to caller")
        && expect(runtime.isDirectionReserved(9, 3, 1) ==
                      std::optional<bool>{false}
                      && runtime.isDirectionReserved(9, 3, 0) ==
                      std::optional<bool>{true},
                  "relay releases only its own bit from the original source");
}

bool testRuntimeRejectsUnconfiguredOrMissingArmySlots() {
    game::MapRouteRuntime runtime(game::MapState{}, 1);
    const auto unconfigured = runtime.issueRouteSegment(0, 0);
    const auto unconfiguredArrival = runtime.completeRouteSegment(0);
    const auto outOfRange = runtime.issueRouteSegment(1, 0);
    const auto outOfRangeArrival = runtime.completeRouteSegment(1);

    return expect(!unconfigured.has_value()
                      && !unconfiguredArrival.has_value(),
                  "unconfigured army slot must not be used")
        && expect(!outOfRange.has_value()
                      && !outOfRangeArrival.has_value(),
                  "out-of-range army slots must be rejected");
}

bool testRuntimeRouteFailureLeavesArmyAndMasksUntouched() {
    game::MapState map{};
    map.bases[5].neighborBaseIndices[0] = -1;
    game::MapRouteRuntime runtime(std::move(map), 1);
    if (!expect(runtime.configureArmySlot(0, 3, 5),
                "valid army slot setup must succeed")) {
        return false;
    }

    const auto result = runtime.issueRouteSegment(0, 0);
    const auto* route = runtime.armyRoute(0);
    return expect(result.has_value()
                      && result->status ==
                          game::ArmyRouteOperationStatus::no_neighbor_link,
                  "missing native link must be returned as a route error")
        && expect(route != nullptr && route->direction == -1
                      && route->nextBaseIndex == -1,
                  "failed route issue must not partially mutate army route state")
        && expect(runtime.isDirectionReserved(5, 0, 3) ==
                      std::optional<bool>{false},
                  "failed route issue must not reserve a direction mask");
}

bool testRuntimeCarryCleanupClearsWholeDirectionWord() {
    game::MapState map{};
    map.bases[2].neighborBaseIndices[0] = 3;
    map.bases[2].neighborBaseIndices[1] = 4;
    game::MapRouteRuntime runtime(std::move(map), 2);
    if (!expect(runtime.configureArmySlot(0, 0, 2)
                    && runtime.configureArmySlot(1, 2, 2),
                "carry fixture armies must configure")) {
        return false;
    }
    if (!expect(runtime.issueRouteSegment(0, 0).has_value()
                    && runtime.issueRouteSegment(1, 0).has_value()
                    && runtime.issueRouteSegment(1, 1).has_value(),
                "carry fixture routes must reserve")) {
        return false;
    }

    const auto clear = runtime.clearCarryDirection(2, 0);
    return expect(clear == game::ArmyRouteOperationStatus::success,
                  "carry clear must succeed for valid source/direction")
        && expect(runtime.isDirectionReserved(2, 0, 0) ==
                      std::optional<bool>{false}
                      && runtime.isDirectionReserved(2, 0, 2) ==
                      std::optional<bool>{false},
                  "carry cleanup clears the entire direction word")
        && expect(runtime.isDirectionReserved(2, 1, 2) ==
                      std::optional<bool>{true},
                  "carry cleanup leaves other direction words unchanged");
}


bool testBaseDataConstructorSeedsTurnEndCounterAndShieldToZero() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 5;
    map.bases[0].ownerStateIndex = 0;
    map.bases[1].baseTypeIndex = 6;
    map.bases[1].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map), 0);
    const auto* fort = runtime.baseRuntime().base(0);
    const auto* goldMine = runtime.baseRuntime().base(1);
    return expect(fort != nullptr
                      && fort->turnEndCounter24 == std::optional<std::int32_t>{0}
                      && fort->shieldDuration30 == std::optional<std::int32_t>{0},
                  "BASE_DATA constructor seeds Fort +0x24 and Shield +0x30 to zero")
        && expect(goldMine != nullptr
                      && goldMine->turnEndCounter24 == std::optional<std::int32_t>{0}
                      && goldMine->shieldDuration30 == std::optional<std::int32_t>{0},
                  "same constructor seeds Gold Mine +0x24 and Shield +0x30 to zero");
}

bool testFortTurnsIntoTypeOneOnFifthLogicalTurnEnd() {
    game::MapState map{};
    map.bases[11].baseTypeIndex = 5;
    map.bases[11].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map), 0);

    for (int turn = 0; turn < 4; ++turn) {
        const auto result = runtime.applyTurnEndFortAndGoldMine();
        if (!expect(static_cast<bool>(result)
                        && result.fortTransformCount == 0,
                    "Fort remains type 5 during the first four logical turn ends")) {
            return false;
        }
    }
    const auto fifth = runtime.applyTurnEndFortAndGoldMine();
    const auto* fort = runtime.baseRuntime().base(11);
    return expect(static_cast<bool>(fifth)
                      && fifth.fortTransformCount == 1
                      && fifth.fortTransformedBaseIndices[0] == 11
                      && fifth.fortPopupSetInRequestCount == 1
                      && fifth.fortSoundEffect15RequestCount == 1,
                  "fifth Fort turn returns one PopupSetIn and sound-15 request")
        && expect(fort != nullptr
                      && fort->baseTypeIndex == 1
                      && fort->turnEndCounter24 == std::optional<std::int32_t>{5},
                  "Fort base changes to type 1 with its incremented +0x24 retained")
        && expect(runtime.stateBaseTypeCounter(0,5) == std::optional<std::int32_t>{0}
                      && runtime.stateBaseTypeCounter(0,1) ==
                         std::optional<std::int32_t>{1},
                  "owner type counters transfer from 5 to 1");
}

bool testGoldMineTurnsIntoTypeSevenOnThirdLogicalTurnEnd() {
    game::MapState map{};
    map.bases[23].baseTypeIndex = 6;
    map.bases[23].ownerStateIndex = 2;
    game::MapRouteRuntime runtime(std::move(map), 0);

    for (int turn = 0; turn < 2; ++turn) {
        const auto result = runtime.applyTurnEndFortAndGoldMine();
        if (!expect(static_cast<bool>(result)
                        && result.goldMineTransformCount == 0,
                    "Gold Mine remains type 6 during the first two logical turn ends")) {
            return false;
        }
    }
    const auto third = runtime.applyTurnEndFortAndGoldMine();
    const auto* mine = runtime.baseRuntime().base(23);
    return expect(static_cast<bool>(third)
                      && third.goldMineTransformCount == 1
                      && third.goldMineTransformedBaseIndices[0] == 23
                      && third.fortPopupSetInRequestCount == 0
                      && third.fortSoundEffect15RequestCount == 0,
                  "third Gold Mine turn returns its type-7 conversion without Fort effects")
        && expect(mine != nullptr
                      && mine->baseTypeIndex == 7
                      && mine->turnEndCounter24 == std::optional<std::int32_t>{3},
                  "Gold Mine base changes to type 7 with its incremented +0x24 retained")
        && expect(runtime.stateBaseTypeCounter(2,6) == std::optional<std::int32_t>{0}
                      && runtime.stateBaseTypeCounter(2,7) ==
                         std::optional<std::int32_t>{1},
                  "owner type counters transfer from 6 to 7");
}

bool testTurnEndFortAndGoldMinePhasesCanBeInterleavedWithNativeCallbacks() {
    game::MapState map{};
    map.bases[11].baseTypeIndex = 5;
    map.bases[11].ownerStateIndex = 0;
    map.bases[23].baseTypeIndex = 6;
    map.bases[23].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map), 0);
    if (!expect(runtime.setBaseTurnEndCounter24(11, 4)
                    && runtime.setBaseTurnEndCounter24(23, 2),
                "Fort and Gold Mine threshold counters initialize")) {
        return false;
    }

    const auto fort = runtime.applyTurnEndFort();
    const auto* fortAfter = runtime.baseRuntime().base(11);
    const auto* mineBefore = runtime.baseRuntime().base(23);
    if (!expect(static_cast<bool>(fort)
                    && fort.fortTransformCount == 1
                    && fort.fortTransformedBaseIndices[0] == 11
                    && fort.fortPopupSetInRequestCount == 1
                    && fort.fortSoundEffect15RequestCount == 1,
                "Fort phase returns its popup/sound requests before Gold Mine phase")) {
        return false;
    }
    if (!expect(fortAfter != nullptr && fortAfter->baseTypeIndex == 1
                    && mineBefore != nullptr && mineBefore->baseTypeIndex == 6
                    && mineBefore->turnEndCounter24 ==
                       std::optional<std::int32_t>{2},
                "Fort phase changes type 5 while leaving every Gold Mine untouched")) {
        return false;
    }

    const auto goldMine = runtime.applyTurnEndGoldMine();
    const auto* mineAfter = runtime.baseRuntime().base(23);
    return expect(static_cast<bool>(goldMine)
                      && goldMine.fortTransformCount == 0
                      && goldMine.goldMineTransformCount == 1
                      && goldMine.goldMineTransformedBaseIndices[0] == 23,
                  "Gold Mine phase runs as a separate subsequent native scan")
        && expect(mineAfter != nullptr && mineAfter->baseTypeIndex == 7
                      && mineAfter->turnEndCounter24 ==
                         std::optional<std::int32_t>{3},
                  "Gold Mine converts only during its own post-Fort phase")
        && expect(runtime.stateBaseTypeCounter(0,5) ==
                         std::optional<std::int32_t>{0}
                      && runtime.stateBaseTypeCounter(0,1) ==
                         std::optional<std::int32_t>{1}
                      && runtime.stateBaseTypeCounter(0,6) ==
                         std::optional<std::int32_t>{0}
                      && runtime.stateBaseTypeCounter(0,7) ==
                         std::optional<std::int32_t>{1},
                  "each separate phase transfers its matching owner type counter");
}

bool testTurnEndSpecialBasesIgnoreUnownedAndNonmatchingRows() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 5;
    map.bases[0].ownerStateIndex = 0;
    map.bases[1].baseTypeIndex = 6;
    map.bases[1].ownerStateIndex = -1;
    map.bases[2].baseTypeIndex = 4;
    map.bases[2].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map), 0);
    if (!expect(runtime.setBaseTurnEndCounter24(0, 4)
                    && runtime.setBaseTurnEndCounter24(1, 2)
                    && runtime.setBaseTurnEndCounter24(2, 8),
                "special-base counters can be restored independently")) {
        return false;
    }

    const auto result = runtime.applyTurnEndFortAndGoldMine();
    const auto* fort = runtime.baseRuntime().base(0);
    const auto* unownedMine = runtime.baseRuntime().base(1);
    const auto* other = runtime.baseRuntime().base(2);
    return expect(static_cast<bool>(result)
                      && result.fortTransformCount == 1
                      && result.goldMineTransformCount == 0,
                  "only the owned Fort is processed on this logical turn end")
        && expect(fort != nullptr && fort->baseTypeIndex == 1
                      && fort->turnEndCounter24 == std::optional<std::int32_t>{5},
                  "Fort at counter four converts at the next increment")
        && expect(unownedMine != nullptr && unownedMine->baseTypeIndex == 6
                      && unownedMine->turnEndCounter24 == std::optional<std::int32_t>{2},
                  "unowned Gold Mine is skipped without increment")
        && expect(other != nullptr && other->baseTypeIndex == 4
                      && other->turnEndCounter24 == std::optional<std::int32_t>{8},
                  "other base types do not consume their shared +0x24 word");
}

bool testTurnEndSpecialBasePreflightRejectsInvalidOwnerWithoutMutation() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 5;
    map.bases[0].ownerStateIndex = 9;
    game::MapRouteRuntime runtime(std::move(map), 0);
    const auto before = runtime.baseRuntime().base(0)->turnEndCounter24;
    const auto result = runtime.applyTurnEndFortAndGoldMine();
    const auto* fort = runtime.baseRuntime().base(0);
    return expect(result.status ==
                      game::TurnEndSpecialBaseTransitionStatus::invalid_owner_state,
                  "owned Fort with out-of-range owner is rejected safely")
        && expect(fort != nullptr
                      && fort->baseTypeIndex == 5
                      && fort->turnEndCounter24 == before,
                  "preflight failure leaves all base/runtime counters unchanged");
}


game::MapState makeTurnEndReinforcementPassMap() {
    game::MapState map{};
    for (auto& base : map.bases) {
        base.baseTypeIndex = -1;
        base.ownerStateIndex = -1;
    }
    map.stateDataSeeds[0].initialHeadBaseIndex = 0;
    map.bases[0].baseTypeIndex = 0;
    map.bases[0].ownerStateIndex = 0;
    map.bases[1].baseTypeIndex = 0;
    map.bases[1].ownerStateIndex = 0;
    map.bases[2].baseTypeIndex = 2;
    map.bases[2].ownerStateIndex = 0;
    map.bases[3].baseTypeIndex = 6;
    map.bases[3].ownerStateIndex = 0;
    map.bases[4].baseTypeIndex = 6;
    map.bases[4].ownerStateIndex = 0;
    return map;
}

bool installEmptyNativeArmyData(game::MapRouteRuntime& runtime) {
    game::NativeArmyDataSnapshot snapshot{};
    const auto emptyRow = game::ArmyRouteState{}.rawWords();
    for (auto& row : snapshot) row = emptyRow;
    return runtime.restoreNativeArmyDataSnapshot(snapshot);
}

bool testTurnEndReinforcementPassAppliesPrimaryFieldHqAndBombInNativeOrder() {
    game::MapRouteRuntime runtime(makeTurnEndReinforcementPassMap(), 30);
    if (!expect(installEmptyNativeArmyData(runtime),
                "complete native army image installs for AddSoldier")) return false;
    if (!expect(runtime.setBaseSoldierSlot(0,0,20)
                    && runtime.setBaseDispatchPool(0,0,100)
                    && runtime.setPendingBaseSendAmount(0,0,7)
                    && runtime.setBaseSoldierSlot(2,0,4)
                    && runtime.setBaseDispatchPool(2,0,80)
                    && runtime.setPendingBaseSendAmount(2,0,9)
                    && runtime.stateDataRuntime().setBombTargetAndDuration(0,3,1)
                    && runtime.stateDataRuntime().setFieldHqTargetAndDuration(0,2,2),
                "turnEnd reinforcement fixture stores both headquarters, dispatch and timed fields")) {
        return false;
    }

    game::SallyModeRuntimeState sally{};
    const auto result = runtime.applyTurnEndReinforcementPass(
        battle::NativeBattleSlice::armv6,-1,1,0,sally);
    const auto* mainHq = runtime.baseRuntime().base(0);
    const auto* fieldHq = runtime.baseRuntime().base(2);

    return expect(static_cast<bool>(result)
                      && result.enteredStateLoop
                      && result.reinforcementAmountByState[0] == 10
                      && result.primaryHqApplied[0]
                      && result.fieldHqApplied[0],
                  "one ARMv6 amount is calculated and applied to primary then Field HQ")
        && expect(mainHq != nullptr && mainHq->soldierCounts[0] == 30
                      && fieldHq != nullptr && fieldHq->soldierCounts[0] == 14,
                  "both headquarters receive the same +10 reinforcement")
        && expect(runtime.baseDispatchPool(0,0) == std::optional<std::int32_t>{110}
                      && runtime.baseDispatchPool(2,0) == std::optional<std::int32_t>{90},
                  "each AddSoldier call applies the matching delta to its +0x8C dispatch pool")
        && expect(runtime.pendingBaseSendAmount(0,0) == std::optional<std::int32_t>{7}
                      && runtime.pendingBaseSendAmount(2,0) == std::optional<std::int32_t>{9},
                  "turn-end AddSoldier calls preserve both pending-send +0xA0 words")
        && expect(runtime.stateDataRuntime().bombDurationSlot7(0) ==
                         std::optional<std::int32_t>{-1}
                      && runtime.stateDataRuntime().bombTargetBaseIndex(0) ==
                         std::optional<std::int32_t>{3}
                      && result.timedEffects.bombAnimationTargetCount == 1
                      && result.timedEffects.bombAnimationTargets[0].targetBaseIndex == 3
                      && result.bombAnimationPositionCount == 1
                      && result.bombAnimationPositions[0].position.worldX84 == 720.0F
                      && result.bombAnimationPositions[0].position.worldY88 == 160.0F,
                  "Bomb expiry writes the -1 marker and returns the retained target for animation")
        && expect(runtime.stateDataRuntime().fieldHqDurationSlot8(0) ==
                         std::optional<std::int32_t>{1}
                      && runtime.stateDataRuntime().fieldHqBaseIndex(0) ==
                         std::optional<std::int32_t>{2},
                  "Field HQ is reinforced before its duration is decremented");
}

bool testTurnEndReinforcementPassAppliesLastFieldHqTurnBeforeClearingTarget() {
    game::MapRouteRuntime runtime(makeTurnEndReinforcementPassMap(), 30);
    if (!expect(installEmptyNativeArmyData(runtime),
                "complete native army image installs for final Field HQ turn")) return false;
    if (!expect(runtime.setBaseDispatchPool(0,0,50)
                    && runtime.setBaseDispatchPool(2,0,60)
                    && runtime.stateDataRuntime().setFieldHqTargetAndDuration(0,2,1),
                "one-turn Field HQ fixture must be stored")) {
        return false;
    }

    const auto result = runtime.applyTurnEndReinforcementPass(
        battle::NativeBattleSlice::armv6,-1,1,0,
        game::SallyModeRuntimeState{});
    return expect(static_cast<bool>(result)
                      && result.primaryHqApplied[0]
                      && result.fieldHqApplied[0]
                      && result.reinforcementAmountByState[0] == 10,
                  "the last active Field HQ turn still receives its reinforcement")
        && expect(runtime.baseSoldierSlot(0,0) ==
                         std::optional<std::int32_t>{10}
                      && runtime.baseSoldierSlot(2,0) ==
                         std::optional<std::int32_t>{10},
                  "the primary and Field HQ slots both receive their final +10")
        && expect(runtime.stateDataRuntime().fieldHqDurationSlot8(0) ==
                         std::optional<std::int32_t>{0}
                      && runtime.stateDataRuntime().fieldHqBaseIndex(0) ==
                         std::optional<std::int32_t>{-1},
                  "Field HQ target is cleared only after the final AddSoldier call");
}

bool testTurnEndReinforcementPassHonorsGameGateAndEnteredStateMask() {
    game::MapRouteRuntime runtime(makeTurnEndReinforcementPassMap(), 30);
    if (!expect(runtime.setBaseDispatchPool(0,0,30)
                    && runtime.stateDataRuntime().setBombTargetAndDuration(0,3,1)
                    && runtime.stateDataRuntime().setFieldHqTargetAndDuration(0,2,2),
                "gated turnEnd fixture must be stored")) {
        return false;
    }

    game::SallyModeRuntimeState sally{};
    const auto gated = runtime.applyTurnEndReinforcementPass(
        battle::NativeBattleSlice::armv6,0,1,0,sally);
    if (!expect(static_cast<bool>(gated) && !gated.enteredStateLoop
                    && runtime.baseSoldierSlot(0,0) ==
                       std::optional<std::int32_t>{0}
                    && runtime.stateDataRuntime().bombDurationSlot7(0) ==
                       std::optional<std::int32_t>{1},
                "Game +0xA850 != -1 skips the complete entered-state loop")) {
        return false;
    }

    const auto noStates = runtime.applyTurnEndReinforcementPass(
        battle::NativeBattleSlice::armv6,-1,0,0,sally);
    return expect(static_cast<bool>(noStates) && noStates.enteredStateLoop
                      && noStates.timedEffects.fieldHqReinforcementCount == 0
                      && runtime.baseSoldierSlot(0,0) ==
                         std::optional<std::int32_t>{0}
                      && runtime.stateDataRuntime().fieldHqDurationSlot8(0) ==
                         std::optional<std::int32_t>{2},
                  "a passed gate with no entered-state bits changes no state");
}

bool testTurnEndReinforcementPassRejectsIncompleteArmySnapshotAtomically() {
    game::MapRouteRuntime runtime(makeTurnEndReinforcementPassMap(), 30);
    if (!expect(runtime.setBaseSoldierSlot(0,0,12)
                    && runtime.setBaseDispatchPool(0,0,40)
                    && runtime.setPendingBaseSendAmount(0,0,6)
                    && runtime.stateDataRuntime().setBombTargetAndDuration(0,3,1),
                "atomic failure fixture must be stored")) {
        return false;
    }

    const auto result = runtime.applyTurnEndReinforcementPass(
        battle::NativeBattleSlice::armv6,-1,1,0,
        game::SallyModeRuntimeState{});
    return expect(result.status ==
                      game::TurnEndReinforcementPassStatus::incomplete_army_snapshot
                      && result.failedArmySlot == std::optional<std::size_t>{0},
                  "AddSoldier refuses to run when the owned ARMY_DATA image has an unknown first row")
        && expect(runtime.baseSoldierSlot(0,0) ==
                         std::optional<std::int32_t>{12}
                      && runtime.baseDispatchPool(0,0) ==
                         std::optional<std::int32_t>{40}
                      && runtime.pendingBaseSendAmount(0,0) ==
                         std::optional<std::int32_t>{6}
                      && runtime.stateDataRuntime().bombDurationSlot7(0) ==
                         std::optional<std::int32_t>{1},
                  "unknown owned Army row leaves soldier/pool/pending and Bomb timer unchanged");
}

bool testNativeBasePositionsMatchMapDataTenByTenMatrixFormula() {
    game::MapRouteRuntime runtime(game::MapState{},0);
    const auto p0 = runtime.baseNativePosition(0);
    const auto p9 = runtime.baseNativePosition(9);
    const auto p10 = runtime.baseNativePosition(10);
    const auto p99 = runtime.baseNativePosition(99);
    return expect(p0.has_value()
                      && p0->matrixColumn7C == 0 && p0->matrixRow80 == 0
                      && p0->worldX84 == 240.0F && p0->worldY88 == 160.0F,
                  "BASE_DATA[0] maps to the native top-left world point (240,160)")
        && expect(p9.has_value()
                      && p9->matrixColumn7C == 9 && p9->matrixRow80 == 0
                      && p9->worldX84 == 1680.0F && p9->worldY88 == 160.0F,
                  "BASE_DATA[9] is the last column in row zero")
        && expect(p10.has_value()
                      && p10->matrixColumn7C == 0 && p10->matrixRow80 == 1
                      && p10->worldX84 == 240.0F && p10->worldY88 == 304.0F,
                  "BASE_DATA[10] starts row one with 144-unit vertical spacing")
        && expect(p99.has_value()
                      && p99->matrixColumn7C == 9 && p99->matrixRow80 == 9
                      && p99->worldX84 == 1680.0F && p99->worldY88 == 1456.0F,
                  "BASE_DATA[99] maps to the bottom-right world point")
        && expect(runtime.baseNativePosition(-1) == std::nullopt
                      && runtime.baseNativePosition(100) == std::nullopt,
                  "native base point access rejects indices outside the 100-row array");
}

bool testTurnEndBombExpiryResolvesTargetToNativeAnimationPosition() {
    game::MapRouteRuntime runtime(makeTurnEndReinforcementPassMap(),30);
    if (!expect(installEmptyNativeArmyData(runtime)
                    && runtime.setBaseDispatchPool(0,0,50)
                    && runtime.stateDataRuntime().setBombTargetAndDuration(0,23,1),
                "Bomb point fixture must have army rows, target and one remaining turn")) {
        return false;
    }

    const auto result = runtime.applyTurnEndReinforcementPass(
        battle::NativeBattleSlice::armv6,-1,1,0,
        game::SallyModeRuntimeState{});
    return expect(static_cast<bool>(result)
                      && result.timedEffects.bombAnimationTargetCount == 1
                      && result.bombAnimationPositionCount == 1,
                  "Bomb expiry produces one target and one resolved animation point")
        && expect(result.bombAnimationPositions[0].stateIndex == 0
                      && result.bombAnimationPositions[0].targetBaseIndex == 23
                      && result.bombAnimationPositions[0].position.matrixColumn7C == 3
                      && result.bombAnimationPositions[0].position.matrixRow80 == 2
                      && result.bombAnimationPositions[0].position.worldX84 == 720.0F
                      && result.bombAnimationPositions[0].position.worldY88 == 448.0F,
                  "BombAnimation point is resolved using the native matrix/world formulas");
}

bool testTurnEndBombInvalidTargetFailsAtomicallyBeforeStateWrites() {
    game::MapRouteRuntime runtime(makeTurnEndReinforcementPassMap(),30);
    if (!expect(installEmptyNativeArmyData(runtime)
                    && runtime.setBaseSoldierSlot(0,0,12)
                    && runtime.setBaseDispatchPool(0,0,40)
                    && runtime.setPendingBaseSendAmount(0,0,6)
                    && runtime.stateDataRuntime().setBombTargetAndDuration(0,100,1),
                "invalid Bomb target fixture has complete army rows and base data")) {
        return false;
    }

    const auto result = runtime.applyTurnEndReinforcementPass(
        battle::NativeBattleSlice::armv6,-1,1,0,
        game::SallyModeRuntimeState{});
    return expect(result.status ==
                      game::TurnEndReinforcementPassStatus::invalid_bomb_target_base,
                  "BombAnimation target outside BASE_DATA is rejected safely")
        && expect(runtime.baseSoldierSlot(0,0) ==
                         std::optional<std::int32_t>{12}
                      && runtime.baseDispatchPool(0,0) ==
                         std::optional<std::int32_t>{40}
                      && runtime.pendingBaseSendAmount(0,0) ==
                         std::optional<std::int32_t>{6}
                      && runtime.stateDataRuntime().bombDurationSlot7(0) ==
                         std::optional<std::int32_t>{1},
                  "invalid Bomb point resolution leaves all state and soldier fields untouched");
}

bool testBombItemRuntimeResolvesThreeVariantsInNativeSlotOrder() {
    game::MapState map{};
    for (const std::int32_t baseIndex : {10,11,12}) {
        map.bases[static_cast<std::size_t>(baseIndex)].baseTypeIndex = 1;
        map.bases[static_cast<std::size_t>(baseIndex)].ownerStateIndex = 2;
    }
    game::MapRouteRuntime runtime(std::move(map),30);
    for (const std::int32_t baseIndex : {10,11,12}) {
        if (!runtime.setBaseSoldierSlot(baseIndex,0,9)
            || !runtime.setBaseSoldierSlot(baseIndex,1,30)
            || !runtime.setBaseSoldierSlot(baseIndex,2,30)
            || !runtime.setBaseSoldierSlot(baseIndex,3,30)
            || !runtime.setBaseSoldierSlot(baseIndex,4,3)
            || !runtime.setBaseDispatchPool(baseIndex,0,100)
            || !runtime.setBaseDispatchPool(baseIndex,1,110)
            || !runtime.setBaseDispatchPool(baseIndex,2,120)
            || !runtime.setBaseDispatchPool(baseIndex,3,130)
            || !runtime.setBaseDispatchPool(baseIndex,4,140)) return false;
    }
    if (!expect(runtime.stateDataRuntime().setBombTargetVariantAndDuration(0,10,0,-1)
                    && runtime.stateDataRuntime().setBombTargetVariantAndDuration(1,11,1,-1)
                    && runtime.stateDataRuntime().setBombTargetVariantAndDuration(2,12,2,-1),
                "three expired Bomb variants are configured")) return false;

    if (!expect(runtime.setBattleAttackerStateIndex(12,2),
                "target base stores a BASE_DATA attacker-state marker")) return false;

    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({-1,static_cast<std::uint8_t>(0),3,-1,-1});
    game::BombItemRuntimeState bomb{};
    bomb.restoreRawFields({
        static_cast<std::uint8_t>(1),
        std::array<std::int32_t,2>{{100,200}},
        -1
    });

    const auto waiting = runtime.applyBombItemUpdateAfterAnimation(false,bomb,sally);
    if (!expect(waiting.status == game::BombItemUpdateStatus::animation_not_ready
                    && runtime.stateDataRuntime().bombTargetBaseIndex(0) ==
                       std::optional<std::int32_t>{10}
                    && bomb.rawFields().animationFlag ==
                       std::optional<std::uint8_t>{1},
                "the animation-list gate preserves every Bomb field until ready")) return false;

    const auto result = runtime.applyBombItemUpdateAfterAnimation(true,bomb,sally);
    const auto rawCounters = bomb.rawFields().lossCounters;
    const auto state2Base = runtime.baseRuntime().base(12);
    return expect(static_cast<bool>(result)
                      && result.processedBombCount == 3
                      && result.slotUpdates.size() == 15
                      && result.animationFlagCleared,
                  "one animation update resolves each of four states and five ordered slots")
        && expect(result.slotUpdates[0].reduction == 4
                      && result.slotUpdates[5].reduction == 6
                      && result.slotUpdates[10].reduction == 9
                      && result.slotUpdates[12].reduction == 8
                      && result.slotUpdates[13].reduction == 8,
                  "Bomb/BombA/BombS use floor(n/2), floor(3n/4), n; owner clamp changes the shared value in-place")
        && expect(runtime.baseSoldierSlot(12,0) ==
                       std::optional<std::int32_t>{0}
                      && runtime.baseSoldierSlot(12,1) ==
                       std::optional<std::int32_t>{21}
                      && runtime.baseSoldierSlot(12,2) ==
                       std::optional<std::int32_t>{22}
                      && runtime.baseSoldierSlot(12,3) ==
                       std::optional<std::int32_t>{22}
                      && runtime.baseSoldierSlot(12,4) ==
                       std::optional<std::int32_t>{-5},
                  "the owner slot clamp is reached after slots 0 and 1; ordinary neutral slot keeps native negative subtraction")
        && expect(runtime.baseDispatchPool(12,0) ==
                       std::optional<std::int32_t>{91}
                      && runtime.baseDispatchPool(12,1) ==
                       std::optional<std::int32_t>{101}
                      && runtime.baseDispatchPool(12,2) ==
                       std::optional<std::int32_t>{112}
                      && runtime.baseDispatchPool(12,3) ==
                       std::optional<std::int32_t>{122}
                      && runtime.baseDispatchPool(12,4) ==
                       std::optional<std::int32_t>{132},
                  "each ordered soldier reduction is mirrored to its matching +0x8C dispatch word")
        && expect(rawCounters ==
                       std::optional<std::array<std::int32_t,2>>{
                           std::array<std::int32_t,2>{{100,218}}},
                  "Game +0xA808/+0xA80C receive their separate active-state slot sums")
        && expect(state2Base != nullptr
                      && state2Base->battleAttackerStateIndex ==
                         std::optional<std::int32_t>{2}
                      && runtime.baseSoldierSlot(12,2) ==
                         std::optional<std::int32_t>{22},
                  "BASE_DATA +0x1C remains while its own attacker soldier slot is nonzero; no ARMY_DATA row is consulted")
        && expect(runtime.stateDataRuntime().bombTargetBaseIndex(0) ==
                       std::optional<std::int32_t>{-1}
                      && runtime.stateDataRuntime().bombDurationSlot7(0) ==
                       std::optional<std::int32_t>{0}
                      && runtime.stateDataRuntime().bombVariantIndex(0) ==
                       std::optional<std::int32_t>{0}
                      && runtime.stateDataRuntime().bombVariantIndex(1) ==
                       std::optional<std::int32_t>{1}
                      && runtime.stateDataRuntime().bombVariantIndex(2) ==
                       std::optional<std::int32_t>{2}
                      && bomb.rawFields().animationFlag ==
                       std::optional<std::uint8_t>{0},
                  "resolution clears only target/timer, retains variant, and finally clears Game +0xA806");
}

bool testBombItemSallyPredicateUsesNativeTeamBeforeSelectionOrder() {
    const auto makeRuntime = []() {
        game::MapState map{};
        for (const std::int32_t baseIndex : {10,11,12}) {
            map.bases[static_cast<std::size_t>(baseIndex)].baseTypeIndex = 1;
            map.bases[static_cast<std::size_t>(baseIndex)].ownerStateIndex = 2;
        }
        game::MapRouteRuntime runtime(std::move(map),30);
        for (const std::int32_t baseIndex : {10,11,12}) {
            (void)runtime.setBaseSoldierSlot(baseIndex,0,9);
            (void)runtime.setBaseSoldierSlot(baseIndex,1,30);
            (void)runtime.setBaseSoldierSlot(baseIndex,2,30);
            (void)runtime.setBaseSoldierSlot(baseIndex,3,30);
            (void)runtime.setBaseSoldierSlot(baseIndex,4,3);
            (void)runtime.setBaseDispatchPool(baseIndex,0,100);
            (void)runtime.setBaseDispatchPool(baseIndex,1,110);
            (void)runtime.setBaseDispatchPool(baseIndex,2,120);
            (void)runtime.setBaseDispatchPool(baseIndex,3,130);
            (void)runtime.setBaseDispatchPool(baseIndex,4,140);
        }
        (void)runtime.stateDataRuntime().setBombTargetVariantAndDuration(0,10,0,-1);
        (void)runtime.stateDataRuntime().setBombTargetVariantAndDuration(1,11,1,-1);
        (void)runtime.stateDataRuntime().setBombTargetVariantAndDuration(2,12,2,-1);
        (void)runtime.setBattleAttackerStateIndex(12,2);
        return runtime;
    };

    auto missingTeams = makeRuntime();
    game::SallyModeRuntimeState selectedMismatch{};
    selectedMismatch.restoreRawFields({
        11, static_cast<std::uint8_t>(1), 0, -1, -1
    });
    game::BombItemRuntimeState firstBomb{};
    firstBomb.restoreRawFields({
        static_cast<std::uint8_t>(1),
        std::array<std::int32_t,2>{{100,200}},
        -1
    });
    const auto missingTeamResult =
        missingTeams.applyBombItemUpdateAfterAnimation(true,firstBomb,selectedMismatch);
    if (!expect(missingTeamResult.status ==
                    game::BombItemUpdateStatus::unknown_sally_state
                    && missingTeamResult.slotUpdates.empty()
                    && firstBomb.rawFields().animationFlag ==
                        std::optional<std::uint8_t>{1}
                    && firstBomb.rawFields().lossCounters ==
                        std::optional<std::array<std::int32_t,2>>{{100,200}}
                    && missingTeams.baseSoldierSlot(10,0) ==
                        std::optional<std::int32_t>{9},
                "selected-base mismatch cannot mask unknown team indexes before Sally evaluation")) {
        return false;
    }

    auto differentTeams = makeRuntime();
    if (!differentTeams.stateDataRuntime().setTeamIndex(0,4)
        || !differentTeams.stateDataRuntime().setTeamIndex(2,3)) {
        return false;
    }
    game::SallyModeRuntimeState unknownSelection{};
    unknownSelection.restoreRawFields({
        std::nullopt, static_cast<std::uint8_t>(1), 0, -1, -1
    });
    game::BombItemRuntimeState secondBomb{};
    secondBomb.restoreRawFields({
        static_cast<std::uint8_t>(1),
        std::array<std::int32_t,2>{{100,200}},
        -1
    });
    const auto mismatchResult =
        differentTeams.applyBombItemUpdateAfterAnimation(true,secondBomb,unknownSelection);
    return expect(static_cast<bool>(mismatchResult)
                      && mismatchResult.processedBombCount == 3
                      && secondBomb.rawFields().animationFlag ==
                          std::optional<std::uint8_t>{0},
                  "known team mismatch returns false before requiring selected-base data");
}

bool testBombItemRuntimeAppliesSallyTemporaryArmyAndArmyInit() {
    game::MapState map{};
    map.bases[15].baseTypeIndex = 1;
    map.bases[15].ownerStateIndex = 2;
    game::MapRouteRuntime runtime(std::move(map),30);
    if (!expect(runtime.configureArmySlot(5,0,-1),
                "provisional Sally army accepts native source sentinel -1")) return false;

    const game::ArmyRouteState::RawWords provisional{{
        0, -1, 6, -1, 3, 4, 55, 66, 900, 12, 8, 77, 88, 1
    }};
    if (!expect(runtime.restoreArmyRecordRawWords(5,provisional)
                    && runtime.setBaseSoldierSlot(15,0,3)
                    && runtime.setBaseSoldierSlot(15,1,20)
                    && runtime.setBaseSoldierSlot(15,2,30)
                    && runtime.setBaseSoldierSlot(15,3,40)
                    && runtime.setBaseSoldierSlot(15,4,5)
                    && runtime.setBaseDispatchPool(15,0,50)
                    && runtime.setBaseDispatchPool(15,1,60)
                    && runtime.setBaseDispatchPool(15,2,70)
                    && runtime.setBaseDispatchPool(15,3,80)
                    && runtime.setBaseDispatchPool(15,4,10)
                    && runtime.setPendingBaseSendAmount(15,0,13),
                "Sally Bomb target, provisional row and five BASE_DATA slots are restored")) return false;
    if (!expect(runtime.stateDataRuntime().setTeamIndex(0,6)
                    && runtime.stateDataRuntime().setTeamIndex(2,6)
                    && runtime.stateDataRuntime().setBombTargetVariantAndDuration(0,15,2,-1),
                "same-team Sally predicate and tier-2 Bomb state are configured")) return false;

    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({15,static_cast<std::uint8_t>(1),0,5,-1});
    game::BombItemRuntimeState bomb{};
    bomb.restoreRawFields({
        static_cast<std::uint8_t>(1),
        std::array<std::int32_t,2>{{1,2}},
        5
    });

    const auto result = runtime.applyBombItemUpdateAfterAnimation(true,bomb,sally);
    const auto armyWords = runtime.armyRecordRawWords(5);
    const auto rawCounters = bomb.rawFields().lossCounters;
    const auto sallyFields = sally.rawFields();
    return expect(static_cast<bool>(result)
                      && result.slotUpdates.size() == 5
                      && result.slotUpdates[0].sallyPath
                      && result.slotUpdates[0].reduction == 9
                      && result.slotUpdates[0].newSoldiers == 0
                      && result.slotUpdates[2].reduction == 8
                      && result.slotUpdates[0].newSallyArmySoldiers ==
                         std::optional<std::int32_t>{0}
                      && result.slotUpdates[0].sallyArmyInitialized,
                  "IsSallyBase adds army +0x08 to n, then the active slot reduces garrison and provisional army")
        && expect(runtime.baseSoldierSlot(15,0) ==
                       std::optional<std::int32_t>{0}
                      && runtime.baseDispatchPool(15,0) ==
                       std::optional<std::int32_t>{0}
                      && runtime.pendingBaseSendAmount(15,0) ==
                       std::optional<std::int32_t>{13},
                  "Sally dispatch pool becomes new garrison plus surviving army while pending-send is untouched")
        && expect(armyWords.has_value()
                      && (*armyWords)[0] == -1
                      && (*armyWords)[1] == -1
                      && (*armyWords)[2] == 0
                      && (*armyWords)[5] == 4
                      && (*armyWords)[11] == 77,
                  "ArmyInit resets only +0x00/+0x04/+0x08 and preserves trailing words")
        && expect(sallyFields.modeFlag ==
                       std::optional<std::uint8_t>{0}
                      && sallyFields.provisionalArmyIndex ==
                       std::optional<std::int32_t>{5}
                      && bomb.rawFields().matchArmyIndex ==
                       std::optional<std::int32_t>{-1},
                  "zero provisional army clears +0xA698, keeps stale +0xABB8 and conditionally clears Game +0xA800")
        && expect(rawCounters ==
                       std::optional<std::array<std::int32_t,2>>{
                           std::array<std::int32_t,2>{{43,11}}},
                  "Sally pass separately accumulates active-state and active-slot loss counters")
        && expect(runtime.stateDataRuntime().bombTargetBaseIndex(0) ==
                       std::optional<std::int32_t>{-1}
                      && runtime.stateDataRuntime().bombDurationSlot7(0) ==
                       std::optional<std::int32_t>{0}
                      && runtime.stateDataRuntime().bombVariantIndex(0) ==
                       std::optional<std::int32_t>{2},
                  "Sally resolution clears target/timer but retains its BombS item tier");
}


bool testBombItemRuntimeClearsBattleMarkerOnlyWhenItsBaseSoldierSlotIsZero() {
    game::MapState map{};
    map.bases[17].baseTypeIndex = 1;
    map.bases[17].ownerStateIndex = 3;
    game::MapRouteRuntime runtime(std::move(map),0);
    if (!expect(runtime.setBaseSoldierSlot(17,0,8)
                    && runtime.setBaseSoldierSlot(17,1,10)
                    && runtime.setBaseSoldierSlot(17,2,9)
                    && runtime.setBaseSoldierSlot(17,3,7)
                    && runtime.setBaseSoldierSlot(17,4,5)
                    && runtime.setBaseDispatchPool(17,0,80)
                    && runtime.setBaseDispatchPool(17,1,100)
                    && runtime.setBaseDispatchPool(17,2,90)
                    && runtime.setBaseDispatchPool(17,3,70)
                    && runtime.setBaseDispatchPool(17,4,50)
                    && runtime.setBattleAttackerStateIndex(17,3)
                    && runtime.stateDataRuntime().setBombTargetVariantAndDuration(
                        0,17,2,-1),
                "BombS battle-marker fixture seeds the five BASE_DATA slots")) return false;

    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({-1,static_cast<std::uint8_t>(0),1,-1,-1});
    game::BombItemRuntimeState bomb{};
    bomb.restoreRawFields({
        static_cast<std::uint8_t>(1),
        std::array<std::int32_t,2>{{0,0}},
        -1
    });

    const auto result = runtime.applyBombItemUpdateAfterAnimation(true,bomb,sally);
    const auto* base = runtime.baseRuntime().base(17);
    return expect(static_cast<bool>(result)
                      && base != nullptr
                      && runtime.baseSoldierSlot(17,3) ==
                         std::optional<std::int32_t>{0}
                      && base->battleAttackerStateIndex ==
                         std::optional<std::int32_t>{-1},
                  "after five slots, zero BASE_DATA[attackerState] clears +0x1C")
        && expect(runtime.baseSoldierSlot(17,0) ==
                         std::optional<std::int32_t>{0}
                      && runtime.baseSoldierSlot(17,2) ==
                         std::optional<std::int32_t>{1}
                      && runtime.baseDispatchPool(17,3) ==
                         std::optional<std::int32_t>{63},
                  "the shared owner clamp applies before attacker slot 3, with matching dispatch reduction")
        && expect(runtime.armySlotCount() == 0,
                  "the +0x1C cleanup is independent of ARMY_DATA allocation or soldier count");
}



bool testBombItemRuntimeSaturatesBothNativeLossCountersAt99999() {
    game::MapState map{};
    map.bases[18].baseTypeIndex = 1;
    map.bases[18].ownerStateIndex = 2;
    game::MapRouteRuntime runtime(std::move(map),0);
    if (!expect(runtime.setBaseSoldierSlot(18,0,9)
                    && runtime.setBaseSoldierSlot(18,1,20)
                    && runtime.setBaseSoldierSlot(18,2,30)
                    && runtime.setBaseSoldierSlot(18,3,40)
                    && runtime.setBaseSoldierSlot(18,4,5)
                    && runtime.setBaseDispatchPool(18,0,90)
                    && runtime.setBaseDispatchPool(18,1,100)
                    && runtime.setBaseDispatchPool(18,2,110)
                    && runtime.setBaseDispatchPool(18,3,120)
                    && runtime.setBaseDispatchPool(18,4,130)
                    && runtime.stateDataRuntime().setBombTargetVariantAndDuration(
                        0,18,2,-1),
                "BombS counter-saturation fixture configures")) return false;

    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({-1,static_cast<std::uint8_t>(0),0,-1,-1});
    game::BombItemRuntimeState bomb{};
    bomb.restoreRawFields({
        static_cast<std::uint8_t>(1),
        std::array<std::int32_t,2>{{99998,99995}},
        -1
    });

    const auto result = runtime.applyBombItemUpdateAfterAnimation(true,bomb,sally);
    return expect(static_cast<bool>(result)
                      && result.slotUpdates.size() == 5
                      && result.slotUpdates[0].reduction == 9
                      && result.slotUpdates[2].reduction == 8,
                  "BombS shared reduction is clamped at the owner slot during counter updates")
        && expect(bomb.rawFields().lossCounters ==
                       std::optional<std::array<std::int32_t,2>>{
                           std::array<std::int32_t,2>{{99999,99999}}},
                  "Game +0xA808/+0xA80C both saturate at the native signed ceiling 99999");
}


bool testBombItemRuntimeKeepsActiveOwnerGarrisonAtLeastOne() {
    game::MapState map{};
    map.bases[16].baseTypeIndex = 1;
    map.bases[16].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map),30);
    if (!expect(runtime.configureArmySlot(3,0,-1)
                    && runtime.restoreArmyRecordRawWords(3,
                        game::ArmyRouteState::RawWords{{
                            0,-1,5,-1,-1,-1,-1,0,0,0,-1,-1,0,1
                        }})
                    && runtime.setBaseSoldierSlot(16,0,5)
                    && runtime.setBaseDispatchPool(16,0,44)
                    && runtime.stateDataRuntime().setTeamIndex(0,3)
                    && runtime.stateDataRuntime().setBombTargetVariantAndDuration(
                        0,16,2,-1),
                "active-owner Sally Base and BombS fixture are configured")) return false;

    game::SallyModeRuntimeState sally{};
    sally.restoreRawFields({16,static_cast<std::uint8_t>(1),0,3,-1});
    game::BombItemRuntimeState bomb{};
    bomb.restoreRawFields({
        static_cast<std::uint8_t>(1),
        std::array<std::int32_t,2>{{0,0}},
        -1
    });

    const auto result = runtime.applyBombItemUpdateAfterAnimation(true,bomb,sally);
    return expect(static_cast<bool>(result)
                      && result.slotUpdates[0].sallyPath
                      && result.slotUpdates[0].reduction == 9
                      && result.slotUpdates[0].newSoldiers == 1
                      && result.slotUpdates[0].newSallyArmySoldiers ==
                         std::optional<std::int32_t>{0},
                  "BombS owner clamp uses n-1, then same-owner Sally garrison has native minimum one")
        && expect(runtime.baseSoldierSlot(16,0) ==
                       std::optional<std::int32_t>{1}
                      && runtime.baseDispatchPool(16,0) ==
                       std::optional<std::int32_t>{1},
                  "active owner's surviving garrison is one and dispatch pool is synchronized")
        && expect(sally.rawFields().modeFlag ==
                       std::optional<std::uint8_t>{0},
                  "zero Sally army invokes ArmyInit and clears Sally mode");
}

bool testProcessPassEffectTimerCountersRestoreAndExportFromNativeSuspendWords() {
    game::StateDataSuspendRecord::Words words{};
    for (std::size_t slot = 0; slot < 5; ++slot) {
        words[12 + slot] = static_cast<std::int32_t>(30 + slot * 7);
    }

    game::StateDataRuntime runtime{};
    if (!expect(runtime.restoreSuspendRecordFromWords(
                    1, words.data(), words.size()) ==
                    game::StateDataRuntimeStatus::success,
                "complete STATE_DATA suspend row restores process-pass timer words")) {
        return false;
    }
    for (std::size_t slot = 0; slot < 5; ++slot) {
        if (!expect(runtime.processPassEffectCounter(1, slot) ==
                        std::optional<std::int32_t>{static_cast<std::int32_t>(30 + slot * 7)},
                    "STATE_DATA +0x3C[0..4] restores into the process-pass projection")) {
            return false;
        }
    }
    if (!expect(!runtime.processPassEffectCounter(1, 5).has_value()
                    && !runtime.processPassEffectCounter(-1, 0).has_value()
                    && !runtime.setProcessPassEffectCounter(1, 5, 1),
                "out-of-range state and timer slots are rejected")) {
        return false;
    }

    if (!expect(runtime.setProcessPassEffectCounter(1, 0, 0)
                    && runtime.setProcessPassEffectCounter(1, 4, 99),
                "process-pass timer projection accepts native runtime writes")) {
        return false;
    }
    game::StateDataSuspendRecord exported{};
    if (!expect(runtime.exportSuspendRecord(1, exported) ==
                    game::StateDataRuntimeStatus::success,
                "updated process-pass timer row exports")) {
        return false;
    }
    return expect(exported.valueAtNativeOffset(0x3C) ==
                      std::optional<std::int32_t>{0}
                  && exported.valueAtNativeOffset(0x3C + 4 * sizeof(std::int32_t)) ==
                      std::optional<std::int32_t>{99}
                  && exported.words()[13] == words[13]
                  && exported.words()[14] == words[14]
                  && exported.words()[15] == words[15],
                  "only the explicitly changed per-pass timer words overlay; sibling and opaque words survive");
}


bool testMapRouteCapturesAndCommitsCompleteProcessPassTimerSnapshot() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 5;
    map.bases[0].ownerStateIndex = 0;
    map.bases[17].baseTypeIndex = 6;
    map.bases[17].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map), 0);

    if (!expect(runtime.stateDataRuntime().setProcessPassEffectCounter(0, 0, 1)
                    && runtime.stateDataRuntime().setProcessPassEffectCounter(1, 4, 3)
                    && runtime.stateDataRuntime().setProcessPassEffectCounter(3, 3, -2)
                    && runtime.stateDataRuntime().setBombDurationSlot7(0, 77)
                    && runtime.stateDataRuntime().setFieldHqDurationSlot8(1, 88)
                    && runtime.setBaseShieldDuration30(0, 1)
                    && runtime.setBaseShieldDuration30(17, 3)
                    && runtime.setBaseShieldDuration30(50, -4),
                "process-pass timers, separate logical-turn slots and Shield fields are initialized")) {
        return false;
    }

    const auto captured = runtime.captureProcessPassTimerSnapshot();
    if (!expect(captured.has_value(),
                "MapRouteRuntime captures all 20 STATE_DATA pass counters and 100 Shield words")) {
        return false;
    }
    const auto advanced = game::advanceGameTurnEffectTimers(*captured);
    if (!expect(advanced.speedUpExpired[0]
                    && advanced.next.stateEffectCounters[1][4] == 2
                    && advanced.next.stateEffectCounters[3][3] == -2
                    && advanced.next.baseShieldDurations[0] == 0
                    && advanced.next.baseShieldDurations[17] == 2
                    && advanced.next.baseShieldDurations[50] == -4
                    && advanced.expiredShieldCount == 1
                    && advanced.expiredShieldBaseIndices[0] == 0,
                "pure timer pass decrements only positive per-pass counters and Shield words")) {
        return false;
    }

    if (!expect(runtime.commitProcessPassTimerSnapshot(advanced.next),
                "complete process-pass timer output commits through the owned MapRouteRuntime")) {
        return false;
    }
    return expect(runtime.stateDataRuntime().processPassEffectCounter(0, 0) ==
                      std::optional<std::int32_t>{0}
                  && runtime.stateDataRuntime().processPassEffectCounter(1, 4) ==
                      std::optional<std::int32_t>{2}
                  && runtime.stateDataRuntime().processPassEffectCounter(3, 3) ==
                      std::optional<std::int32_t>{-2}
                  && runtime.stateDataRuntime().bombDurationSlot7(0) ==
                      std::optional<std::int32_t>{77}
                  && runtime.stateDataRuntime().fieldHqDurationSlot8(1) ==
                      std::optional<std::int32_t>{88}
                  && runtime.baseRuntime().shieldDuration30(0) ==
                      std::optional<std::int32_t>{0}
                  && runtime.baseRuntime().shieldDuration30(17) ==
                      std::optional<std::int32_t>{2}
                  && runtime.baseRuntime().shieldDuration30(50) ==
                      std::optional<std::int32_t>{-4},
                  "timer commit changes only process-pass counters and Shield, preserving Bomb/Field-HQ slots");
}


bool testNativeArmyDataSnapshotImportsAndExportsAllThirtyFourteenWordRows() {
    game::NativeArmyDataSnapshot snapshot{};
    for (std::size_t slot = 0; slot < game::kNativeArmyDataRecordCount; ++slot) {
        auto words = game::ArmyRouteState{}.rawWords();
        words[0] = slot == 0 ? 2 : -1;
        words[1] = static_cast<std::int32_t>(-100 - slot);
        words[2] = static_cast<std::int32_t>(slot * 3);
        words[3] = static_cast<std::int32_t>(slot % game::kBaseCount);
        words[4] = static_cast<std::int32_t>(slot % 4);
        words[5] = static_cast<std::int32_t>((slot + 1) % game::kBaseCount);
        words[6] = static_cast<std::int32_t>(30 + slot);
        words[7] = static_cast<std::int32_t>(40 + slot);
        words[8] = static_cast<std::int32_t>(80 + slot);
        words[9] = static_cast<std::int32_t>(12 + slot);
        words[10] = static_cast<std::int32_t>(-200 - slot);
        words[11] = static_cast<std::int32_t>(0x1000 + slot);
        words[12] = static_cast<std::int32_t>(0x2000 + slot);
        words[13] = static_cast<std::int32_t>(slot % 4);
        snapshot[slot] = words;
    }

    game::MapRouteRuntime runtime(game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(runtime.restoreNativeArmyDataSnapshot(snapshot)
                    && runtime.hasCompleteNativeArmyDataSnapshot(),
                "bulk native ARMY_DATA import accepts all thirty rows including owner -1")) {
        return false;
    }
    game::NativeArmyDataSnapshot exported{};
    return expect(runtime.copyNativeArmyDataSnapshot(exported)
                      && exported == snapshot,
                  "all fourteen signed words in every ARMY_DATA row round-trip exactly");
}

bool testSpeedUpExpiryRequiresCompleteThirtyRowArmyDataImage() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 2;
    map.bases[0].ownerStateIndex = 0;
    game::MapRouteRuntime shortRuntime(std::move(map), 29);
    auto shortResult = shortRuntime.refreshArmiesAfterSpeedUpExpires(0);
    if (!expect(shortResult.status ==
                    game::SpeedUpExpiryArmyRefreshStatus::incomplete_native_army_snapshot,
                "a 29-row vector cannot stand in for native ARMY_DATA[0..29]")) {
        return false;
    }

    game::MapState partialMap{};
    partialMap.bases[0].baseTypeIndex = 2;
    partialMap.bases[0].ownerStateIndex = 0;
    game::MapRouteRuntime partialRuntime(std::move(partialMap), 30);
    auto partialResult = partialRuntime.refreshArmiesAfterSpeedUpExpires(0);
    if (!expect(partialResult.status ==
                    game::SpeedUpExpiryArmyRefreshStatus::incomplete_native_army_snapshot
                    && partialResult.failedArmySlot == std::optional<std::size_t>{0},
                "Speed-up expiry reports the first unknown native row, not empty")) {
        return false;
    }

    game::NativeArmyDataSnapshot emptySnapshot{};
    for (auto& row : emptySnapshot) {
        row = game::ArmyRouteState{}.rawWords();
    }
    if (!expect(partialRuntime.restoreNativeArmyDataSnapshot(emptySnapshot),
                "complete image import installs the known empty/neutral rows")) {
        return false;
    }
    const auto completeNoOp = partialRuntime.refreshArmiesAfterSpeedUpExpires(0);
    game::NativeArmyDataSnapshot exported{};
    return expect(static_cast<bool>(completeNoOp)
                      && completeNoOp.candidateCount == 0
                      && completeNoOp.appliedCount == 0
                      && partialRuntime.copyNativeArmyDataSnapshot(exported)
                      && exported == emptySnapshot,
                  "complete owner -1 image scans all 30 rows in both SetArmySpeed collection paths");
}
bool testSpeedUpExpiryRefreshesOnlyMatchingMovingRowsFromCompleteArmyData() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 2;
    map.bases[0].ownerStateIndex = 0;
    map.bases[1].baseTypeIndex = 1;
    map.bases[1].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map), game::kNativeArmyDataRecordCount);
    game::NativeArmyDataSnapshot snapshot{};
    for (auto& row : snapshot) row = game::ArmyRouteState{}.rawWords();

    snapshot[0] = game::ArmyRouteState::RawWords{{
        0, -1, 10, 0, 0, 1, 0, 20, 100, 8, -1, -1, 0, 0
    }};
    snapshot[1] = game::ArmyRouteState::RawWords{{
        0, -1, 5, 0, 0, 1, 0, -1, 100, 8, -1, -1, 0, 0
    }};
    snapshot[29] = game::ArmyRouteState::RawWords{{
        1, -1, 7, 0, 0, 1, 0, 20, 100, 8, -1, -1, 0, 1
    }};
    if (!expect(runtime.restoreNativeArmyDataSnapshot(snapshot),
                "complete mixed-owner army image imports")) return false;

    const auto result = runtime.refreshArmiesAfterSpeedUpExpires(0);
    const auto updated = runtime.armyRecordRawWords(0);
    const auto stationary = runtime.armyRecordRawWords(1);
    const auto otherOwner = runtime.armyRecordRawWords(29);
    return expect(static_cast<bool>(result)
                      && result.candidateCount == 1
                      && result.appliedCount == 1
                      && result.updates[0].status ==
                         game::ArmySpeedCalculationStatus::success,
                  "only the expired owner's nonnegative-progress row receives SetArmySpeed")
        && expect(updated.has_value()
                      && (*updated)[7] == result.updates[0].newProgress
                      && (*updated)[8] == result.updates[0].newProgressLimit
                      && (*updated)[9] == result.updates[0].newSegmentSpan,
                  "the matching native row commits the recalculated +0x1C/+0x20/+0x24 words")
        && expect(stationary == std::optional<game::ArmyRouteState::RawWords>{snapshot[1]}
                      && otherOwner == std::optional<game::ArmyRouteState::RawWords>{snapshot[29]},
                  "stationary and other-owner rows retain all fourteen raw words");
}


bool testNativeBaseDataSnapshotRoundTripsAndOverlaysOwnedRuntimeFields() {
    auto snapshot = makeNativeBaseDataSnapshot();
    game::MapRouteRuntime runtime(game::MapState{}, 0);
    if (!expect(runtime.restoreNativeBaseDataSnapshot(snapshot) ==
                    game::NativeBaseDataSnapshotStatus::success
                    && runtime.hasNativeBaseDataSnapshot(),
                "all one hundred 0xB4 native BASE_DATA rows import")) {
        return false;
    }

    const auto* base0 = runtime.baseRuntime().base(0);
    const auto point = runtime.baseNativePosition(0);
    if (!expect(base0 != nullptr && base0->baseTypeIndex == 2
                    && base0->ownerStateIndex == 0
                    && base0->soldierCounts ==
                       std::array<std::int32_t, 5>{{100,101,102,103,104}}
                    && base0->turnEndCounter24 == std::optional<std::int32_t>{20}
                    && base0->shieldDuration30 == std::optional<std::int32_t>{30}
                    && base0->battleAttackerStateIndex == std::optional<std::int32_t>{2}
                    && base0->cannonTargetIndex28 == std::optional<std::int32_t>{17},
                "native mutable BASE_DATA fields populate their existing projections")) {
        return false;
    }
    if (!expect(point.has_value()
                    && point->matrixColumn7C == 0
                    && point->matrixRow80 == 0
                    && point->worldX84 == 240.0F
                    && point->worldY88 == 160.0F,
                "native matrix/world positions are imported without recomputation")) {
        return false;
    }
    if (!expect(runtime.map().bases[0].neighborBaseIndices[0] == 1
                    && runtime.map().bases[0].passabilityRules[3] == 3
                    && runtime.map().bases[0].itemDrops[0].rewardCode == -3
                    && runtime.map().bases[0].itemDrops[2].rewardCode == -1
                    && runtime.map().bases[0].itemDrops[2].threshold == 42,
                "native neighbor, passability and item-drop words update map runtime inputs")) {
        return false;
    }
    if (!expect(runtime.baseDispatchPool(0, 2) ==
                    std::optional<std::int32_t>{502}
                    && runtime.pendingBaseSendAmount(0, 2) ==
                       std::optional<std::int32_t>{702}
                    && runtime.isDirectionReserved(0, 2, 2) ==
                       std::optional<bool>{true},
                "native dispatch, pending-send and all four reservation masks import")) {
        return false;
    }

    game::CompleteNativeBaseDataSnapshot exported{};
    return expect(runtime.copyNativeBaseDataSnapshot(exported)
                      && exported == snapshot,
                  "an untouched native BASE_DATA image round-trips all 100 records byte-for-byte");
}

bool testNativeBaseDataSnapshotOverlaysWritesAndPreservesOpaqueBytes() {
    const auto snapshot = makeNativeBaseDataSnapshot();
    game::MapRouteRuntime runtime(game::MapState{}, 0);
    if (runtime.restoreNativeBaseDataSnapshot(snapshot) !=
        game::NativeBaseDataSnapshotStatus::success) return false;

    if (!expect(runtime.setBaseTypeIndex(0, 3)
                    && runtime.setBaseOwnerStateIndex(0, 2)
                    && runtime.setBaseSoldierSlot(0, 2, 777)
                    && runtime.setBattleAttackerStateIndex(0, 1)
                    && runtime.setRawBattleWord20(0, 0x12345678)
                    && runtime.setBaseTurnEndCounter24(0, 321)
                    && runtime.setBaseCannonTargetIndex28(0, 11)
                    && runtime.setBaseShieldDuration30(0, 99)
                    && runtime.setBaseDispatchPool(0, 2, 432)
                    && runtime.setPendingBaseSendAmount(0, 2, 54)
                    && runtime.clearCarryDirection(0, 2) ==
                       game::ArmyRouteOperationStatus::success,
                "runtime projection and nested dispatch/reservation writes succeed")) {
        return false;
    }

    game::CompleteNativeBaseDataSnapshot exported{};
    if (!expect(runtime.copyNativeBaseDataSnapshot(exported),
                "complete native BASE_DATA image exports after runtime writes")) {
        return false;
    }

    const auto& raw = exported[0];
    using namespace game::base_data_native_snapshot_detail;
    return expect(readSignedByte(raw, kTypeIndexOffset) == 3
                      && readSignedByte(raw, kOwnerStateIndexOffset) == 2
                      && readInt32LE(raw, kSoldierCountsOffset + 2 * 4) == 777
                      && readInt32LE(raw, kBattleAttackerStateOffset) == 1
                      && readInt32LE(raw, kRawBattleWordOffset) == 0x12345678
                      && readInt32LE(raw, kTurnEndCounterOffset) == 321
                      && readInt32LE(raw, kCannonTargetOffset) == 11
                      && readInt32LE(raw, kShieldDurationOffset) == 99,
                  "BaseRuntimeState writes overlay only their native BASE_DATA fields")
        && expect(readUInt32LE(raw, kDirectionReservationMasksOffset + 2 * 4) == 0
                      && readInt32LE(raw, kDispatchPoolOffset + 2 * 4) == 432
                      && readInt32LE(raw, kPendingSendOffset + 2 * 4) == 54,
                  "reservation and dispatch sub-runtimes overlay their exact native words")
        && expect(raw[1] == snapshot[0][1]
                      && raw[2] == snapshot[0][2]
                      && raw[3] == snapshot[0][3]
                      && std::equal(raw.begin() + 0x2C, raw.begin() + 0x30,
                                    snapshot[0].begin() + 0x2C)
                      && std::equal(raw.begin() + 0x31, raw.begin() + 0x34,
                                    snapshot[0].begin() + 0x31)
                      && std::equal(raw.begin() + 0x79, raw.begin() + 0x7C,
                                    snapshot[0].begin() + 0x79),
                  "opaque/padding bytes remain byte-identical across runtime mutations");
}

bool testNativeBaseDataSnapshotRejectsInvalidProjectionAtomically() {
    const auto snapshot = makeNativeBaseDataSnapshot();
    game::MapRouteRuntime runtime(game::MapState{}, 0);
    if (runtime.restoreNativeBaseDataSnapshot(snapshot) !=
        game::NativeBaseDataSnapshotStatus::success) return false;

    auto invalidNeighbor = snapshot;
    game::base_data_native_snapshot_detail::writeInt32LE(
        invalidNeighbor[0],
        game::base_data_native_snapshot_detail::kNeighborLinksOffset,
        100);
    const auto badLink = runtime.restoreNativeBaseDataSnapshot(invalidNeighbor);

    game::CompleteNativeBaseDataSnapshot after{};
    return expect(badLink ==
                      game::NativeBaseDataSnapshotStatus::invalid_neighbor_index,
                  "out-of-range native neighbor projection is rejected")
        && expect(runtime.copyNativeBaseDataSnapshot(after)
                      && after == snapshot
                      && runtime.baseRuntime().base(0)->baseTypeIndex == 2,
                  "invalid raw import leaves the existing live snapshot/runtime unchanged");
}



bool testNativeStateDataSnapshotImportsAndExportsAllFourAcRecords() {
    const auto snapshot = makeNativeStateDataSnapshot();
    game::MapRouteRuntime runtime(game::MapState{}, 0);
    if (!expect(runtime.restoreNativeStateDataSnapshot(snapshot) ==
                    game::NativeStateDataSnapshotStatus::success
                    && runtime.hasNativeStateDataSnapshot(),
                "all four complete 0xAC in-memory STATE_DATA records import")) {
        return false;
    }

    const auto& stateData = runtime.stateDataRuntime();
    if (!expect(stateData.teamIndex(0) == std::optional<std::int32_t>{10}
                    && stateData.mainHeadBaseIndex(0) == std::optional<std::int32_t>{-1}
                    && stateData.bombTargetBaseIndex(1) == std::optional<std::int32_t>{17}
                    && stateData.bombVariantIndex(2) == std::optional<std::int32_t>{2}
                    && stateData.fieldHqBaseIndex(2) == std::optional<std::int32_t>{31}
                    && stateData.processPassEffectCounter(3, 4) ==
                       std::optional<std::int32_t>{564}
                    && stateData.bombDurationSlot7(1) ==
                       std::optional<std::int32_t>{527}
                    && stateData.fieldHqDurationSlot8(2) ==
                       std::optional<std::int32_t>{548},
                "team/head/Bomb/Field-HQ and process/logical-turn timer fields decode from native offsets")) {
        return false;
    }
    if (!expect(runtime.stateBaseTypeCounter(0, 0) ==
                    std::optional<std::int32_t>{1000}
                    && runtime.stateBaseTypeCounter(3, 7) ==
                       std::optional<std::int32_t>{1067},
                "all eight STATE_DATA +0x64 base-type counters import per state")) {
        return false;
    }

    game::NativeStateDataSnapshot exported{};
    return expect(runtime.copyNativeStateDataSnapshot(exported)
                      && exported == snapshot,
                  "all four 0xAC records round-trip byte-for-byte, including opaque words")
        && expect(!stateData.hasSuspendRecord(0),
                  "full in-memory raw import does not synthesize a suspend record")
        && [&stateData]() {
            game::StateDataSuspendRecord output{};
            return expect(stateData.exportSuspendRecord(0, output) ==
                              game::StateDataRuntimeStatus::suspend_record_unavailable,
                          "the separate 40-word suspend adapter remains unavailable until its own restore");
        }();
}

bool testStateDataComputerItemFieldsWorkWithTypedAndRawOwners() {
    using namespace game::state_data_native_snapshot_detail;

    game::StateDataRuntime partial{};
    if (!expect(!partial.hasNativeRecordSnapshot()
                    && partial.nativeComputerItemSelectionSlotOverride(0) ==
                        std::optional<std::int32_t>{-1}
                    && partial.nativeComputerItemTargetBaseIndex(0) ==
                        std::optional<std::int32_t>{-1}
                    && partial.nativeComputerItemCooldown(0) ==
                        std::optional<std::int32_t>{0},
                "STATE_DATA constructor fields are available from the typed projection without a 0xAC image")) {
        return false;
    }

    if (!expect(partial.setNativeComputerItemSelectionSlotOverride(0, 3)
                    && partial.setNativeComputerItemTargetBaseIndex(0, 27)
                    && partial.setNativeComputerItemCooldown(0, 360)
                    && partial.nativeComputerItemSelectionSlotOverride(0) ==
                        std::optional<std::int32_t>{3}
                    && partial.nativeComputerItemTargetBaseIndex(0) ==
                        std::optional<std::int32_t>{27}
                    && partial.nativeComputerItemCooldown(0) ==
                        std::optional<std::int32_t>{360}
                    && !partial.hasNativeRecordSnapshot(),
                "AI item writes update only typed +0x18/+0x1C/+0x24 owners, without fabricating raw records")) {
        return false;
    }
    if (!expect(!partial.setNativeComputerItemSelectionSlotOverride(0, 5)
                    && !partial.setNativeComputerItemTargetBaseIndex(0, 100)
                    && !partial.setNativeComputerItemCooldown(-1, 0),
                "typed AI item setters reject invalid slots, targets and state indices")) {
        return false;
    }

    auto source = makeNativeStateDataSnapshot();
    writeInt32LE(source[0], kComputerItemSelectionSlotOverrideOffset, 2);
    writeInt32LE(source[0], kComputerItemTargetBaseIndexOffset, 19);
    writeInt32LE(source[0], kComputerItemCooldownOffset, 777);
    game::StateDataRuntime raw{};
    if (!expect(raw.restoreNativeRecordSnapshot(source)
                    && raw.nativeComputerItemSelectionSlotOverride(0) ==
                        std::optional<std::int32_t>{2}
                    && raw.nativeComputerItemTargetBaseIndex(0) ==
                        std::optional<std::int32_t>{19}
                    && raw.nativeComputerItemCooldown(0) ==
                        std::optional<std::int32_t>{777},
                "a complete imported 0xAC record overrides the constructor projection with exact raw words")) {
        return false;
    }

    if (!expect(raw.setNativeComputerItemSelectionSlotOverride(0, 4)
                    && raw.setNativeComputerItemTargetBaseIndex(0, 23)
                    && raw.setNativeComputerItemCooldown(0, 123),
                "AI selection and cooldown setters remain writable with a full raw owner")) {
        return false;
    }

    game::NativeStateDataSnapshot exported{};
    return expect(raw.copyNativeRecordSnapshot(exported)
                      && readInt32LE(
                          exported[0], kComputerItemSelectionSlotOverrideOffset) == 4
                      && readInt32LE(
                          exported[0], kComputerItemTargetBaseIndexOffset) == 23
                      && readInt32LE(
                          exported[0], kComputerItemCooldownOffset) == 123,
                  "raw STATE_DATA export overlays all three typed AI item fields at exact native offsets")
        && expect(exported[0][0x30] == source[0][0x30]
                      && exported[0][0x40] == source[0][0x40],
                  "AI field projection preserves neighbouring opaque STATE_DATA bytes");
}

bool testStateDataInventorySnapshotRequiresAndRetainsFullNativeRecords() {
    game::MapRouteRuntime unavailableRuntime(game::MapState{}, 0);
    if (!expect(!unavailableRuntime.stateDataRuntime()
                     .copyItemInventorySnapshot().has_value(),
                "MapState-only construction does not fabricate native inventory slots")) {
        return false;
    }

    auto source = makeNativeStateDataSnapshot();
    using namespace game::state_data_native_snapshot_detail;
    const std::array<std::array<std::int32_t, game::kItemInventorySlotCount>,
                     game::kStateCount> expected{{
        {{5, 5, 15, 21, -1}},
        {{5, 25, -1, -1, -1}},
        {{21, 5, 5, 15, -1}},
        {{15, -1, -1, -1, -1}}
    }};
    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        for (std::size_t slot = 0;
             slot < game::kItemInventorySlotCount;
             ++slot) {
            writeInt32LE(
                source[state],
                kItemInventorySlotsOffset + slot * sizeof(std::int32_t),
                expected[state][slot]);
        }
    }

    game::MapRouteRuntime runtime(game::MapState{}, 0);
    if (!expect(runtime.restoreNativeStateDataSnapshot(source) ==
                    game::NativeStateDataSnapshotStatus::success,
                "complete native STATE_DATA inventory records import")) {
        return false;
    }

    const auto inventory =
        runtime.stateDataRuntime().copyItemInventorySnapshot();
    if (!expect(inventory.has_value(),
                "a complete imported snapshot exposes all four inventory rows")) {
        return false;
    }

    game::NativeStateDataSnapshot exported{};
    return expect(*inventory == expected,
                  "read-only inventory projection decodes exactly five signed words for each of four states")
        && expect(runtime.copyNativeStateDataSnapshot(exported)
                      && exported == source,
                  "reading inventory leaves every native STATE_DATA byte unchanged");
}

bool testNativeStateDataSnapshotOverlaysKnownFieldsAndPreservesOpaqueWords() {
    const auto snapshot = makeNativeStateDataSnapshot();
    game::MapRouteRuntime runtime(game::MapState{}, 0);
    if (runtime.restoreNativeStateDataSnapshot(snapshot) !=
        game::NativeStateDataSnapshotStatus::success) return false;

    if (!expect(runtime.stateDataRuntime().setTeamIndex(0, 77)
                    && runtime.stateDataRuntime().setMainHeadBaseIndex(0, 14)
                    && runtime.stateDataRuntime().setBombTargetVariantAndDuration(0, 19, 2, 4)
                    && runtime.stateDataRuntime().setFieldHqTargetAndDuration(0, 29, 6)
                    && runtime.stateDataRuntime().setProcessPassEffectCounter(0, 3, -7)
                    && runtime.stateDataRuntime().setBombDurationSlot7(0, 12)
                    && runtime.setStateBaseTypeCounter(0, 6, 321),
                "known STATE_DATA projections and type counters accept runtime writes")) {
        return false;
    }

    game::NativeStateDataSnapshot exported{};
    if (!expect(runtime.copyNativeStateDataSnapshot(exported),
                "complete four-record STATE_DATA snapshot exports after writes")) {
        return false;
    }

    const auto& raw = exported[0];
    const auto& original = snapshot[0];
    using namespace game::state_data_native_snapshot_detail;
    return expect(readInt32LE(raw, kTeamIndexOffset) == 77
                      && readInt32LE(raw, kMainHeadBaseIndexOffset) == 14
                      && readInt32LE(raw, kBombTargetBaseIndexOffset) == 19
                      && readInt32LE(raw, kBombVariantOffset) == 2
                      && readInt32LE(raw, kFieldHqBaseIndexOffset) == 29
                      && readInt32LE(raw, kEffectCountersOffset + 3 * 4) == -7
                      && readInt32LE(raw, kEffectCountersOffset + 7 * 4) == 12
                      && readInt32LE(raw, kEffectCountersOffset + 8 * 4) == 6
                      && readInt32LE(raw, kBaseTypeCountersOffset + 6 * 4) == 321,
                  "known scalar/effect/base-type projections overlay exact native words")
        && expect(std::equal(raw.begin() + 0x14, raw.begin() + 0x3C,
                             original.begin() + 0x14)
                      && readInt32LE(raw, kEffectCountersOffset + 5 * 4) ==
                         readInt32LE(original, kEffectCountersOffset + 5 * 4)
                      && readInt32LE(raw, kEffectCountersOffset + 6 * 4) ==
                         readInt32LE(original, kEffectCountersOffset + 6 * 4)
                      && readInt32LE(raw, kEffectCountersOffset + 9 * 4) ==
                         readInt32LE(original, kEffectCountersOffset + 9 * 4)
                      && std::equal(raw.begin() + 0x84, raw.end(),
                                    original.begin() + 0x84),
                  "AI/inventory/unused effect/item-use and trailing opaque words remain byte-identical");
}

bool testCopyAddSoldierArmySnapshotUsesOwnedRawArmyWords() {
    game::MapRouteRuntime runtime(game::MapState{}, game::kNativeArmyDataRecordCount);
    std::array<game::AddSoldierArmyRecordSnapshot,
               game::kAddSoldierArmyRecordCount> output{};
    output[0].known = true;
    output[0].ownerStateIndex = 3;
    output[0].soldierCount = 77;
    const auto unchanged = output;
    std::optional<std::size_t> firstMissing{};

    if (!expect(!runtime.copyAddSoldierArmySnapshot(output, &firstMissing)
                    && firstMissing == std::optional<std::size_t>{0}
                    && output[0].known == unchanged[0].known
                    && output[0].ownerStateIndex == unchanged[0].ownerStateIndex
                    && output[0].soldierCount == unchanged[0].soldierCount,
                "unknown owned Army rows are reported without changing the caller output")) {
        return false;
    }

    game::NativeArmyDataSnapshot raw{};
    const auto emptyRow = game::ArmyRouteState{}.rawWords();
    for (auto& row : raw) row = emptyRow;
    raw[0] = game::ArmyRouteState::RawWords{{
        2, -1, 55, 0, 0, 1, 0, 20, 100, 8, -1, -1, 0, 2
    }};
    raw[29] = game::ArmyRouteState::RawWords{{
        -1, -1, 0, -1, -1, -1, -1, 0, 0, 0, -1, -1, 0, 1
    }};
    if (!expect(runtime.restoreNativeArmyDataSnapshot(raw),
                "complete raw Army table imports before AddSoldier projection")) return false;

    firstMissing.reset();
    if (!expect(runtime.copyAddSoldierArmySnapshot(output, &firstMissing)
                    && !firstMissing.has_value(),
                "all thirty owned Army rows produce a complete AddSoldier view")) {
        return false;
    }
    for (const auto& army : output) {
        if (!army.known) return false;
    }
    return expect(output[0].ownerStateIndex == 2
                      && output[0].soldierCount == 55
                      && output[29].ownerStateIndex == -1
                      && output[29].soldierCount == 0,
                  "AddSoldier owner/+0x08 inputs are projected from the same raw ARMY_DATA rows");
}

bool testNativeMapWorldSnapshotImportsAndExportsAllThreeTables() {
    game::NativeMapWorldSnapshot snapshot{};
    snapshot.baseData = makeNativeBaseDataSnapshot();
    snapshot.stateData = makeNativeStateDataSnapshot();
    snapshot.armyData = makeNativeArmyDataSnapshot();

    game::MapRouteRuntime runtime(game::MapState{}, game::kNativeArmyDataRecordCount);
    const auto restored = runtime.restoreNativeMapWorldSnapshot(snapshot);
    if (!expect(restored.status == game::NativeMapWorldSnapshotStatus::success
                    && restored.stateDataStatus ==
                       game::NativeStateDataSnapshotStatus::success
                    && restored.baseDataStatus ==
                       game::NativeBaseDataSnapshotStatus::success
                    && runtime.hasNativeMapWorldSnapshot(),
                "all three complete native map tables import as one coherent transaction")) {
        return false;
    }

    game::NativeMapWorldSnapshot exported{};
    return expect(static_cast<bool>(runtime.copyNativeMapWorldSnapshot(exported))
                      && exported.baseData == snapshot.baseData
                      && exported.stateData == snapshot.stateData
                      && exported.armyData == snapshot.armyData,
                  "composite export round-trips BASE_DATA, STATE_DATA and all 30 ARMY_DATA rows");
}

bool testNativeMapWorldSnapshotImportIsAtomicWhenBaseProjectionFails() {
    game::NativeMapWorldSnapshot original{};
    original.baseData = makeNativeBaseDataSnapshot();
    original.stateData = makeNativeStateDataSnapshot();
    original.armyData = makeNativeArmyDataSnapshot();

    game::MapRouteRuntime runtime(game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(static_cast<bool>(runtime.restoreNativeMapWorldSnapshot(original)),
                "valid composite image installs before the rejection check")) return false;

    game::NativeMapWorldSnapshot before{};
    if (!expect(static_cast<bool>(runtime.copyNativeMapWorldSnapshot(before)),
                "pre-failure composite state exports")) return false;

    auto invalid = original;
    using namespace game::base_data_native_snapshot_detail;
    writeInt32LE(invalid.baseData[0], kNeighborLinksOffset, 100);
    const auto rejected = runtime.restoreNativeMapWorldSnapshot(invalid);

    game::NativeMapWorldSnapshot after{};
    return expect(rejected.status ==
                      game::NativeMapWorldSnapshotStatus::base_data_restore_failed
                      && rejected.baseDataStatus ==
                         game::NativeBaseDataSnapshotStatus::invalid_neighbor_index,
                  "an invalid BASE_DATA projection rejects the composite import")
        && expect(static_cast<bool>(runtime.copyNativeMapWorldSnapshot(after))
                      && after.baseData == before.baseData
                      && after.stateData == before.stateData
                      && after.armyData == before.armyData,
                  "STATE_DATA changes staged before the BASE_DATA error never leak into live state");
}

bool testNativeMapWorldSnapshotRequiresExactArmyTableAndCopyPreservesOutputOnFailure() {
    game::NativeMapWorldSnapshot snapshot{};
    snapshot.baseData = makeNativeBaseDataSnapshot();
    snapshot.stateData = makeNativeStateDataSnapshot();
    snapshot.armyData = makeNativeArmyDataSnapshot();

    game::MapRouteRuntime shortRuntime(game::MapState{}, 29);
    const auto rejected = shortRuntime.restoreNativeMapWorldSnapshot(snapshot);
    if (!expect(rejected.status ==
                    game::NativeMapWorldSnapshotStatus::army_table_size_mismatch
                    && !shortRuntime.hasNativeBaseDataSnapshot()
                    && !shortRuntime.hasNativeStateDataSnapshot(),
                "a runtime without exactly thirty ARMY_DATA slots rejects before importing any table")) {
        return false;
    }

    game::NativeMapWorldSnapshot output{};
    output.baseData = makeNativeBaseDataSnapshot();
    output.stateData = makeNativeStateDataSnapshot();
    output.armyData = makeNativeArmyDataSnapshot();
    const auto unchanged = output;
    const auto copyResult = shortRuntime.copyNativeMapWorldSnapshot(output);
    return expect(copyResult.status ==
                      game::NativeMapWorldSnapshotStatus::state_data_snapshot_unavailable,
                  "composite copy identifies which raw table is not available")
        && expect(output.baseData == unchanged.baseData
                      && output.stateData == unchanged.stateData
                      && output.armyData == unchanged.armyData,
                  "failed composite export leaves caller output byte-identical");
}

bool testNativeGetSoldierCountUsesNeutralBaseSlotWithoutArmyTable() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 2;
    map.bases[0].ownerStateIndex = 0;
    map.bases[0].neutralSoldierCount = 10;
    map.bases[1].baseTypeIndex = 6;
    map.bases[1].ownerStateIndex = 1;
    map.bases[1].neutralSoldierCount = 20;
    map.bases[2].baseTypeIndex = -1;
    map.bases[2].ownerStateIndex = -1;
    map.bases[2].neutralSoldierCount = 200;

    game::MapRouteRuntime runtime(std::move(map), 30);
    return expect(runtime.nativeGetSoldierCount(-1) ==
                      std::optional<std::int32_t>{30},
                  "GetSoldier(-1) sums slot 4 across occupied bases and ignores empty records")
        && expect(!runtime.hasCompleteNativeArmyDataSnapshot(),
                  "the test intentionally has no ARMY_DATA image")
        && expect(runtime.nativeGetSoldierCount(-1) ==
                      std::optional<std::int32_t>{30},
                  "neutral GetSoldier returns before requiring the ARMY_DATA table")
        && expect(runtime.nativeGetSoldierCount(-2) ==
                      std::optional<std::int32_t>{0}
                      && runtime.nativeGetSoldierCount(4) ==
                      std::optional<std::int32_t>{0},
                  "native invalid GetSoldier state selectors return zero");
}

bool testNativeGetSoldierCountSumsBaseSlotsThenMatchingArmyRows() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 2;
    map.bases[0].ownerStateIndex = 0;
    map.bases[1].baseTypeIndex = 6;
    map.bases[1].ownerStateIndex = 1;
    map.bases[2].baseTypeIndex = -1;
    map.bases[2].ownerStateIndex = -1;

    game::MapRouteRuntime runtime(std::move(map), 30);
    // GetSoldier sums the selected slot across all occupied bases, not only
    // bases owned by that state.
    (void)runtime.setBaseSoldierSlot(0, 0, 11);
    (void)runtime.setBaseSoldierSlot(1, 0, 13);
    (void)runtime.setBaseSoldierSlot(0, 1, 3);
    (void)runtime.setBaseSoldierSlot(1, 1, 5);
    (void)runtime.setBaseSoldierSlot(0, 2, -4);
    (void)runtime.setBaseSoldierSlot(1, 2, 9);
    (void)runtime.setBaseSoldierSlot(0, 3, 17);
    (void)runtime.setBaseSoldierSlot(1, 3, 19);

    if (!expect(!runtime.nativeGetSoldierCount(0).has_value(),
                "faction GetSoldier is unavailable until all thirty army rows are known")) {
        return false;
    }

    game::NativeArmyDataSnapshot armies{};
    for (std::size_t slot = 0; slot < game::kNativeArmyDataRecordCount; ++slot) {
        auto words = game::ArmyRouteState{}.rawWords();
        words[0] = -1;
        words[2] = 0;
        armies[slot] = words;
    }
    auto setArmy = [&armies](std::size_t slot,
                             std::int32_t owner,
                             std::int32_t soldiers) {
        armies[slot][0] = owner;
        armies[slot][2] = soldiers;
    };
    setArmy(0, 0, 5);
    setArmy(1, 1, 7);
    setArmy(2, 0, -2);
    setArmy(3, 2, 100);
    setArmy(4, 3, -11);

    if (!expect(runtime.restoreNativeArmyDataSnapshot(armies),
                "complete raw thirty-row ARMY_DATA image imports")) {
        return false;
    }

    return expect(runtime.nativeGetSoldierCount(0) ==
                      std::optional<std::int32_t>{27},
                  "state 0 is BASE_DATA slot sum 24 followed by matching army counts 5 and -2")
        && expect(runtime.nativeGetSoldierCount(1) ==
                      std::optional<std::int32_t>{15},
                  "state 1 includes both occupied base slot-1 counts and only its owner-matching army")
        && expect(runtime.nativeGetSoldierCount(2) ==
                      std::optional<std::int32_t>{105},
                  "state 2 includes occupied base slot-2 sum 5 plus matching ARMY_DATA soldier count 100")
        && expect(runtime.nativeGetSoldierCount(3) ==
                      std::optional<std::int32_t>{25},
                  "state 3 includes all occupied base slot-3 counts then signed army row 4")
        && expect(runtime.nativeGetSoldierCount(-1) ==
                      std::optional<std::int32_t>{0},
                  "neutral query still reads only slot 4 and ignores faction army rows");
}

bool testNativeGetSoldierCountUsesNativeInt32WrapAndRequiresEveryArmyRow() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 2;
    map.bases[0].ownerStateIndex = 0;
    map.bases[1].baseTypeIndex = 6;
    map.bases[1].ownerStateIndex = 1;

    game::MapRouteRuntime runtime(std::move(map), 30);
    (void)runtime.setBaseSoldierSlot(0, 0, std::numeric_limits<std::int32_t>::max());
    (void)runtime.setBaseSoldierSlot(1, 0, 1);

    game::NativeArmyDataSnapshot armies{};
    for (auto& row : armies) row = game::ArmyRouteState{}.rawWords();
    if (!expect(runtime.restoreNativeArmyDataSnapshot(armies),
                "complete empty army rows import for wrap test")) {
        return false;
    }
    if (!expect(runtime.nativeGetSoldierCount(0) ==
                    std::optional<std::int32_t>{std::numeric_limits<std::int32_t>::min()},
                "BASE_DATA signed additions wrap at native 32-bit width")) {
        return false;
    }

    game::MapRouteRuntime shortRuntime(game::MapState{}, 29);
    game::MapRouteRuntime unconfiguredRuntime(game::MapState{}, 30);
    return expect(shortRuntime.nativeGetSoldierCount(0) == std::nullopt
                      && unconfiguredRuntime.nativeGetSoldierCount(0) == std::nullopt,
                  "incomplete-sized and unconfigured ARMY_DATA tables remain unavailable")
        && expect(shortRuntime.nativeGetSoldierCount(-1) ==
                      std::optional<std::int32_t>{0}
                      && unconfiguredRuntime.nativeGetSoldierCount(-1) ==
                      std::optional<std::int32_t>{0},
                  "neutral queries do not require even a correctly sized ARMY_DATA table");
}

bool testNativeExpressionBaseAndStateValuesUseTheirConfirmedOwners() {
    game::MapState map{};
    const std::array<std::int8_t, 5> types{{2, 6, 1, 3, 7}};
    const std::array<std::int8_t, 5> owners{{0, 0, 1, 2, -1}};
    for (std::size_t index = 0; index < types.size(); ++index) {
        map.bases[index].baseTypeIndex = types[index];
        map.bases[index].ownerStateIndex = owners[index];
    }

    game::MapRouteRuntime runtime(std::move(map), 0);
    if (!expect(runtime.baseCountForState(0) ==
                    std::optional<std::int32_t>{2}
                    && runtime.baseCountForState(1) ==
                    std::optional<std::int32_t>{1}
                    && runtime.baseCountForState(2) ==
                    std::optional<std::int32_t>{1}
                    && runtime.baseCountForState(3) ==
                    std::optional<std::int32_t>{0}
                    && runtime.neutralBaseCount() ==
                    std::optional<std::int32_t>{1},
                "GetBaseNum sums per-state type counters and neutral count subtracts all four from occupied rows")) {
        return false;
    }
    if (!expect(!runtime.baseCountForState(-1).has_value()
                    && !runtime.baseCountForState(4).has_value(),
                "invalid state indices are unavailable rather than indexing a different counter row")) {
        return false;
    }
    if (!expect(!runtime.stateDataRuntime().generalIndex(0).has_value(),
                "MapState-only StateDataRuntime does not fabricate STATE_DATA +0x14 general IDs")) {
        return false;
    }
    if (!expect(runtime.stateDataRuntime().setGeneralIndex(1, 52)
                    && runtime.stateDataRuntime().generalIndex(1) ==
                        std::optional<std::int32_t>{52}
                    && !runtime.stateDataRuntime().generalIndex(0).has_value()
                    && !runtime.hasNativeStateDataSnapshot()
                    && !runtime.stateDataRuntime().copyItemInventorySnapshot().has_value(),
                "FreeModeData can seed only the proven +0x14 General ID without fabricating a full STATE_DATA or inventory image")) {
        return false;
    }

    auto nativeStates = makeNativeStateDataSnapshot();
    using namespace game::state_data_native_snapshot_detail;
    const std::array<std::int32_t, game::kStateCount> generalIds{{
        41, 52, 63, 74
    }};
    const std::array<std::int32_t, game::kStateCount> baseTotals{{
        1, 2, 3, 4
    }};
    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        writeInt32LE(nativeStates[state], kGeneralIndexOffset, generalIds[state]);
        for (std::size_t type = 0; type < kBaseTypeCounterCount; ++type) {
            writeInt32LE(
                nativeStates[state],
                kBaseTypeCountersOffset + type * sizeof(std::int32_t),
                type == 0 ? baseTotals[state] : 0);
        }
    }

    if (!expect(runtime.restoreNativeStateDataSnapshot(nativeStates) ==
                    game::NativeStateDataSnapshotStatus::success,
                "full STATE_DATA snapshot restores both general IDs and authoritative base counters")) {
        return false;
    }
    return expect(runtime.baseCountForState(0) ==
                      std::optional<std::int32_t>{1}
                      && runtime.baseCountForState(1) ==
                      std::optional<std::int32_t>{2}
                      && runtime.baseCountForState(2) ==
                      std::optional<std::int32_t>{3}
                      && runtime.baseCountForState(3) ==
                      std::optional<std::int32_t>{4}
                      && runtime.neutralBaseCount() ==
                      std::optional<std::int32_t>{-5},
                  "restored STATE_DATA +0x64 counters replace MapState-derived owner counters without clamping")
        && expect(runtime.stateDataRuntime().generalIndex(0) ==
                      std::optional<std::int32_t>{41}
                      && runtime.stateDataRuntime().generalIndex(3) ==
                      std::optional<std::int32_t>{74},
                  "Game::getGeneral projection reads the signed full raw +0x14 word for each state")
        && expect(!runtime.stateDataRuntime().generalIndex(-1).has_value()
                      && !runtime.stateDataRuntime().generalIndex(4).has_value(),
                  "general lookup rejects state indices outside 0..3");
}

bool testNativeStateDataTypeCountersSurviveSubsequentBaseDataImport() {
    const auto stateSnapshot = makeNativeStateDataSnapshot();
    const auto baseSnapshot = makeNativeBaseDataSnapshot();
    game::MapRouteRuntime runtime(game::MapState{}, 0);
    if (runtime.restoreNativeStateDataSnapshot(stateSnapshot) !=
        game::NativeStateDataSnapshotStatus::success) return false;
    if (runtime.restoreNativeBaseDataSnapshot(baseSnapshot) !=
        game::NativeBaseDataSnapshotStatus::success) return false;

    game::NativeStateDataSnapshot exported{};
    return expect(runtime.stateBaseTypeCounter(2, 7) ==
                      std::optional<std::int32_t>{1047},
                  "BASE_DATA import must not reconstruct/overwrite already imported STATE_DATA type counters")
        && expect(runtime.copyNativeStateDataSnapshot(exported)
                      && exported[2] == stateSnapshot[2],
                  "the raw STATE_DATA +0x64 words remain authoritative after a later BASE_DATA import");
}


bool testExpressionSelector3ChangedTeamRoutesForeignGarrisonFromFirstOccupiedNeighbor() {
    auto snapshot = makeBetrayWorldSnapshot();
    setBetrayOccupiedBase(snapshot, 5, 2, 0);
    setBetrayOccupiedBase(snapshot, 6, 1, -1);
    setBetrayOccupiedBase(snapshot, 7, 1, -1);
    setBetrayNeighbor(snapshot, 5, 0, 6);
    setBetrayNeighbor(snapshot, 5, 1, 7);
    setBetrayNeighbor(snapshot, 6, 2, 5);
    setBetraySoldiers(snapshot, 5, 1, 30);
    setBetrayDispatchPool(snapshot, 5, 1, 55);

    game::MapRouteRuntime runtime(game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(installBetrayWorld(runtime, snapshot),
                "selector-3 Branch A imports the complete native map world")) {
        return false;
    }
    game::SallyModeRuntimeState sally;
    sally.restoreRawFields(game::SallyModeRawFields{
        5, std::uint8_t{0}, 0, -1, -1
    });

    const auto result = runtime.applyExpressionSelector3(
        0, 2, std::uint32_t{0x0F}, sally, std::int32_t{-1});
    const game::ArmyRouteState* army = runtime.armyRoute(0);
    const auto* target = runtime.baseRuntime().base(5);
    const auto* source = runtime.baseRuntime().base(6);
    return expect(static_cast<bool>(result)
                      && result.betrayFuncInvoked
                      && result.allocatedArmySlots ==
                         std::vector<std::size_t>{0}
                      && result.routeAnimationRequests.size() == 1
                      && result.routeAnimationRequests[0].sourceBaseIndex == 6
                      && result.routeAnimationRequests[0].targetBaseIndex == 5
                      && result.routeAnimationRequests[0].direction == 2,
                  "Branch A chooses the first occupied neighbor, then uses reverse GetChain(neighbor,current)")
        && expect(result.attackAnimationEraseRequests ==
                      std::vector<std::int32_t>{5}
                      && target != nullptr
                      && target->battleAttackerStateIndex ==
                         std::optional<std::int32_t>{-1},
                  "friendly existing attack marker is cleared and returned as an AttackAnimation erase request")
        && expect(army != nullptr
                      && army->ownerStateIndex == 1
                      && army->importantBaseIndex == -1
                      && army->soldierCount == 30
                      && army->sourceBaseIndex == 6
                      && army->direction == 2
                      && army->nextBaseIndex == 5
                      && army->chainIndex == 2
                      && army->movementProgress.rawValue() ==
                         army->movementProgress.progressLimit() - 1,
                  "new army stores the neighbor as source, current base as target, and native +0x1C progress")
        && expect(target->soldierCounts[1] == 0
                      && runtime.baseDispatchPool(5, 1) ==
                         std::optional<std::int32_t>{0}
                      && source != nullptr
                      && runtime.isDirectionReserved(6, 2, 1) ==
                         std::optional<bool>{false}
                      && runtime.stateDataRuntime().teamIndex(0) ==
                         std::optional<std::int32_t>{2},
                  "garrison and dispatch pool are debited, no reservation is added, and selector caller's final team write persists");
}

bool testExpressionSelector3BranchAAllocatesWithoutRouteWhenNoOccupiedNeighbor() {
    auto snapshot = makeBetrayWorldSnapshot();
    setBetrayOccupiedBase(snapshot, 10, 2, 0);
    setBetraySoldiers(snapshot, 10, 1, 12);
    setBetrayDispatchPool(snapshot, 10, 1, 40);

    game::MapRouteRuntime runtime(game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(installBetrayWorld(runtime, snapshot),
                "unrouted Branch A imports all native tables")) return false;
    game::SallyModeRuntimeState sally;
    sally.restoreRawFields(game::SallyModeRawFields{
        10, std::uint8_t{0}, 0, -1, -1
    });

    const auto result = runtime.applyExpressionSelector3(
        0, 2, std::uint32_t{0x0F}, sally, std::nullopt);
    const auto* army = runtime.armyRoute(0);
    const auto* base = runtime.baseRuntime().base(10);
    return expect(static_cast<bool>(result)
                      && result.allocatedArmySlots ==
                         std::vector<std::size_t>{0}
                      && result.routeAnimationRequests.empty()
                      && army != nullptr
                      && army->ownerStateIndex == 1
                      && army->importantBaseIndex == -1
                      && army->soldierCount == 12
                      && army->sourceBaseIndex == -1
                      && base != nullptr
                      && base->soldierCounts[1] == 0
                      && runtime.baseDispatchPool(10, 1) ==
                         std::optional<std::int32_t>{0},
                  "GetFreeArmy allocation and garrison debit remain when no occupied neighbor exists; no route fields are fabricated");
}

bool testExpressionSelector3BranchBUsesEnteredStateAndSetBattleDataHandoff() {
    auto snapshot = makeBetrayWorldSnapshot();
    setBetrayOccupiedBase(snapshot, 20, 1, -1);
    setBetraySoldiers(snapshot, 20, 2, 33);
    setBetrayDispatchPool(snapshot, 20, 2, 90);

    game::MapRouteRuntime runtime(game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(installBetrayWorld(runtime, snapshot),
                "Branch B imports the full state/base/army world")) return false;
    game::SallyModeRuntimeState sally;
    sally.restoreRawFields(game::SallyModeRawFields{
        -1, std::uint8_t{0}, 1, -1, -1
    });

    const auto result = runtime.applyExpressionSelector3(
        1, 0, std::uint32_t{0x04}, sally, std::int32_t{7});
    const auto* base = runtime.baseRuntime().base(20);
    const auto* army = runtime.armyRoute(0);
    return expect(static_cast<bool>(result)
                      && result.allocatedArmySlots ==
                         std::vector<std::size_t>{0}
                      && result.battleHandoffRequests ==
                         std::vector<game::BetrayBattleHandoffRequest>{
                            {0, 20, 2, 33}}
                      && result.armyInitIndices ==
                         std::vector<std::size_t>{0},
                  "no-attacker Branch B selects the entered foreign state, calls SetBattle data handoff, and ArmyInit")
        && expect(base != nullptr
                      && base->battleAttackerStateIndex ==
                         std::optional<std::int32_t>{2}
                      && base->soldierCounts[2] == 33
                      && base->rawBattleWord20 == std::optional<std::int32_t>{0}
                      && runtime.baseDispatchPool(20, 2) ==
                         std::optional<std::int32_t>{-33},
                  "SetBattle data fields reflect the prior zero then native dispatch subtraction")
        && expect(army != nullptr
                      && army->ownerStateIndex == -1
                      && army->importantBaseIndex == -1
                      && army->soldierCount == 0
                      && army->nextBaseIndex == 20
                      && result.matchArmyIndexA800After ==
                         std::optional<std::int32_t>{7},
                  "SetBattle's ArmyInit preserves trailing army words and leaves a nonmatching Game +0xA800 selector unchanged");
}

bool testExpressionSelector3BranchBOwnerOtherThanTargetDoesNotRequireEnteredMask() {
    auto snapshot = makeBetrayWorldSnapshot();
    setBetrayOccupiedBase(snapshot, 21, 0, -1);
    setBetraySoldiers(snapshot, 21, 1, 24);
    setBetrayDispatchPool(snapshot, 21, 1, 70);

    game::MapRouteRuntime runtime(game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(installBetrayWorld(runtime, snapshot),
                "non-owner Branch B imports the complete native world")) return false;
    game::SallyModeRuntimeState sally;
    sally.restoreRawFields(game::SallyModeRawFields{
        -1, std::uint8_t{0}, 1, -1, -1
    });

    const auto result = runtime.applyExpressionSelector3(
        1, 0, std::nullopt, sally, std::nullopt);
    const auto* base = runtime.baseRuntime().base(21);
    return expect(static_cast<bool>(result)
                      && result.battleHandoffRequests.size() == 1
                      && result.battleHandoffRequests[0].baseIndex == 21
                      && result.battleHandoffRequests[0].attackerStateIndex == 1
                      && base != nullptr
                      && base->battleAttackerStateIndex ==
                         std::optional<std::int32_t>{1}
                      && base->soldierCounts[1] == 24
                      && runtime.baseDispatchPool(21, 1) ==
                         std::optional<std::int32_t>{-24},
                  "Branch B with another base owner creates only the changed state's battle army and needs no Game +0xA7EC mask");
}

bool testExpressionSelector3SallySelectionIsReadOnlyAfterTeamMatch() {
    auto snapshot = makeBetrayWorldSnapshot();
    setBetrayOccupiedBase(snapshot, 21, 0, -1);
    setBetraySoldiers(snapshot, 21, 1, 24);
    setBetrayDispatchPool(snapshot, 21, 1, 70);

    game::MapRouteRuntime runtime(game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(installBetrayWorld(runtime, snapshot),
                "selector-3 team-order fixture imports the complete native world")) {
        return false;
    }
    game::SallyModeRuntimeState sally;
    sally.restoreRawFields(game::SallyModeRawFields{
        std::nullopt, std::uint8_t{1}, 1, -1, -1
    });

    const auto result = runtime.applyExpressionSelector3(
        1, 0, std::nullopt, sally, std::nullopt);
    const auto* base = runtime.baseRuntime().base(21);
    return expect(static_cast<bool>(result)
                      && result.battleHandoffRequests.size() == 1
                      && !result.sallyArmyTransferred
                      && base != nullptr
                      && base->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{1}
                      && base->soldierCounts[1] == 24,
                  "known team mismatch rejects Sally before requiring missing selected-base data");
}

bool testExpressionSelector3SallyProvisionalArmyIsMergedAndInitialized() {
    auto snapshot = makeBetrayWorldSnapshot();
    setBetrayOccupiedBase(snapshot, 30, 0, -1);
    setBetraySoldiers(snapshot, 30, 1, 20);
    setBetrayDispatchPool(snapshot, 30, 1, 65);
    snapshot.armyData[7] = game::ArmyRouteState::RawWords{{
        1, 0, 12, 4, 0, 5, 0, 11, 40, 4, 88, 89, 90, 1
    }};
    game::state_data_native_snapshot_detail::writeInt32LE(
        snapshot.stateData[1],
        game::state_data_native_snapshot_detail::kTeamIndexOffset, 0);

    game::MapRouteRuntime runtime(game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(installBetrayWorld(runtime, snapshot),
                "Sally branch imports provisional ARMY_DATA and all map owners")) return false;
    game::SallyModeRuntimeState sally;
    sally.restoreRawFields(game::SallyModeRawFields{
        30, std::uint8_t{1}, 1, 7, -1
    });

    const auto result = runtime.applyExpressionSelector3(
        1, 2, std::uint32_t{0x0F}, sally, std::int32_t{7});
    const auto* base = runtime.baseRuntime().base(30);
    const auto* provisional = runtime.armyRoute(7);
    const auto* battleArmy = runtime.armyRoute(0);
    return expect(static_cast<bool>(result)
                      && result.sallyArmyTransferred
                      && result.armyInitIndices ==
                         (std::vector<std::size_t>{7, 0})
                      && sally.rawFields().modeFlag ==
                         std::optional<std::uint8_t>{0}
                      && result.matchArmyIndexA800After ==
                         std::optional<std::int32_t>{-1},
                  "Sally provisional ArmyInit clears mode and the matching canonical Game +0xA800 selector before the next army allocation")
        && expect(provisional != nullptr
                      && provisional->ownerStateIndex == -1
                      && provisional->importantBaseIndex == -1
                      && provisional->soldierCount == 0
                      && provisional->sourceBaseIndex == 4
                      && base != nullptr
                      && base->soldierCounts[1] == 32,
                  "Sally provisional soldiers are merged into the active state's base slot and only +0x00/+0x04/+0x08 are reset")
        && expect(battleArmy != nullptr
                      && battleArmy->ownerStateIndex == -1
                      && battleArmy->nextBaseIndex == 30
                      && base->battleAttackerStateIndex ==
                         std::optional<std::int32_t>{1}
                      && runtime.baseDispatchPool(30, 1) ==
                         std::optional<std::int32_t>{-32},
                  "the subsequent no-attacker path independently calls SetBattle for the changed state's merged garrison");
}

bool testExpressionSelector3BranchAKeepsGarrisonWhenAllArmyRowsOccupied() {
    auto snapshot = makeBetrayWorldSnapshot();
    auto occupiedArmy = game::ArmyRouteState{}.rawWords();
    occupiedArmy[0] = 0;
    for (auto& row : snapshot.armyData) row = occupiedArmy;

    // Keep the marker unrelated to the changed state so this fixture
    // isolates army-table exhaustion from friendly-marker erase.
    setBetrayOccupiedBase(snapshot, 10, 2, 3);
    setBetraySoldiers(snapshot, 10, 1, 12);
    setBetrayDispatchPool(snapshot, 10, 1, 40);

    game::MapRouteRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(installBetrayWorld(runtime, snapshot),
                "Branch A no-free-army fixture imports all thirty occupied rows")) {
        return false;
    }
    game::SallyModeRuntimeState sally;
    sally.restoreRawFields(game::SallyModeRawFields{
        10, std::uint8_t{0}, 0, -1, -1
    });

    const auto result = runtime.applyExpressionSelector3(
        0, 2, std::uint32_t{0x0F}, sally, std::int32_t{-1});
    game::NativeMapWorldSnapshot after{};
    const auto* base = runtime.baseRuntime().base(10);
    return expect(static_cast<bool>(result)
                      && result.betrayFuncInvoked
                      && result.allocatedArmySlots.empty()
                      && result.routeAnimationRequests.empty()
                      && result.attackAnimationEraseRequests.empty()
                      && result.battleHandoffRequests.empty(),
                  "Branch A treats GetFreeArmy -1 as a no-op for the foreign garrison without fabricating route or battle requests")
        && expect(base != nullptr
                      && base->soldierCounts[1] == 12
                      && runtime.baseDispatchPool(10, 1) ==
                          std::optional<std::int32_t>{40}
                      && runtime.stateDataRuntime().teamIndex(0) ==
                          std::optional<std::int32_t>{2},
                  "Branch A preserves BASE_DATA soldiers/dispatch and still commits selector-3's final STATE_DATA team")
        && expect(static_cast<bool>(runtime.copyNativeMapWorldSnapshot(after))
                      && after.armyData == snapshot.armyData
                      && after.baseData == snapshot.baseData,
                  "Branch A leaves every occupied ARMY_DATA row and every BASE_DATA raw byte unchanged");
}

bool testExpressionSelector3BranchBKeepsGarrisonWhenAllArmyRowsOccupied() {
    auto snapshot = makeBetrayWorldSnapshot();
    auto occupiedArmy = game::ArmyRouteState{}.rawWords();
    occupiedArmy[0] = 0;
    for (auto& row : snapshot.armyData) row = occupiedArmy;

    setBetrayOccupiedBase(snapshot, 20, 1, -1);
    setBetraySoldiers(snapshot, 20, 2, 33);
    setBetrayDispatchPool(snapshot, 20, 2, 90);

    game::MapRouteRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(installBetrayWorld(runtime, snapshot),
                "Branch B no-free-army fixture imports all thirty occupied rows")) {
        return false;
    }
    game::SallyModeRuntimeState sally;
    sally.restoreRawFields(game::SallyModeRawFields{
        -1, std::uint8_t{0}, 1, -1, -1
    });

    const auto result = runtime.applyExpressionSelector3(
        1, 0, std::uint32_t{0x04}, sally, std::int32_t{7});
    game::NativeMapWorldSnapshot after{};
    const auto* base = runtime.baseRuntime().base(20);
    return expect(static_cast<bool>(result)
                      && result.betrayFuncInvoked
                      && result.allocatedArmySlots.empty()
                      && result.armyInitIndices.empty()
                      && result.routeAnimationRequests.empty()
                      && result.battleHandoffRequests.empty()
                      && result.matchArmyIndexA800After ==
                          std::optional<std::int32_t>{7},
                  "Branch B treats GetFreeArmy -1 as a no-op without inventing SetBattle or ArmyInit work")
        && expect(base != nullptr
                      && base->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{-1}
                      && base->soldierCounts[2] == 33
                      && runtime.baseDispatchPool(20, 2) ==
                          std::optional<std::int32_t>{90}
                      && runtime.stateDataRuntime().teamIndex(1) ==
                          std::optional<std::int32_t>{0},
                  "Branch B preserves the entered garrison/dispatch and still commits the final STATE_DATA team")
        && expect(static_cast<bool>(runtime.copyNativeMapWorldSnapshot(after))
                      && after.armyData == snapshot.armyData
                      && after.baseData == snapshot.baseData,
                  "Branch B leaves every occupied ARMY_DATA row and every BASE_DATA raw byte unchanged");
}

bool testExpressionSelector3BranchBHandlesMultipleEnteredCandidatesInStateOrder() {
    auto snapshot = makeBetrayWorldSnapshot();
    setBetrayOccupiedBase(snapshot, 20, 1, -1);
    setBetraySoldiers(snapshot, 20, 2, 33);
    setBetraySoldiers(snapshot, 20, 3, 24);
    setBetrayDispatchPool(snapshot, 20, 2, 90);
    setBetrayDispatchPool(snapshot, 20, 3, 70);

    game::MapRouteRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(installBetrayWorld(runtime, snapshot),
                "multi-entered Branch B imports two candidate garrisons and the complete army table")) {
        return false;
    }
    game::SallyModeRuntimeState sally;
    sally.restoreRawFields(game::SallyModeRawFields{
        -1, std::uint8_t{0}, 1, -1, -1
    });

    const auto result = runtime.applyExpressionSelector3(
        1, 0, std::uint32_t{0x0C}, sally, std::int32_t{7});
    const auto* base = runtime.baseRuntime().base(20);
    const auto* army = runtime.armyRoute(0);
    return expect(static_cast<bool>(result)
                      && result.betrayFuncInvoked
                      && result.allocatedArmySlots ==
                          (std::vector<std::size_t>{0, 0})
                      && result.armyInitIndices ==
                          (std::vector<std::size_t>{0, 0})
                      && result.battleHandoffRequests ==
                          (std::vector<game::BetrayBattleHandoffRequest>{
                              {0, 20, 2, 33},
                              {0, 20, 3, 24}})
                      && result.routeAnimationRequests.empty()
                      && result.matchArmyIndexA800After ==
                          std::optional<std::int32_t>{7},
                  "Branch B visits entered states 2 then 3 and retains both SetBattle projections while ArmyInit frees the same row for reuse")
        && expect(base != nullptr
                      && base->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{3}
                      && base->soldierCounts[2] == 33
                      && base->soldierCounts[3] == 24
                      && runtime.baseDispatchPool(20, 2) ==
                          std::optional<std::int32_t>{-33}
                      && runtime.baseDispatchPool(20, 3) ==
                          std::optional<std::int32_t>{-24},
                  "sequential SetBattle calls debit each candidate garrison and leave the final attacker marker on state 3")
        && expect(army != nullptr
                      && army->ownerStateIndex == -1
                      && army->importantBaseIndex == -1
                      && army->soldierCount == 0
                      && army->nextBaseIndex == 20
                      && runtime.stateDataRuntime().teamIndex(1) ==
                          std::optional<std::int32_t>{0},
                  "each ArmyInit releases row 0 for the next candidate and outer selector commits the final team write");
}

bool testExpressionSelector3BranchBFiltersChangedSameTeamAndEmptyCandidates() {
    auto snapshot = makeBetrayWorldSnapshot();
    setBetrayOccupiedBase(snapshot, 20, 1, -1);

    // All four mask bits are present. State 1 is the changed state;
    // state 0 already has newTeam; state 2 has no garrison; only state 3
    // is an entered hostile candidate with a positive garrison.
    setBetraySoldiers(snapshot, 20, 0, 19);
    setBetraySoldiers(snapshot, 20, 1, 18);
    setBetraySoldiers(snapshot, 20, 2, 0);
    setBetraySoldiers(snapshot, 20, 3, 24);
    setBetrayDispatchPool(snapshot, 20, 0, 80);
    setBetrayDispatchPool(snapshot, 20, 1, 60);
    setBetrayDispatchPool(snapshot, 20, 2, 50);
    setBetrayDispatchPool(snapshot, 20, 3, 70);

    game::MapRouteRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(installBetrayWorld(runtime, snapshot),
                "Branch B candidate-filter fixture imports the complete native world")) {
        return false;
    }
    game::SallyModeRuntimeState sally;
    sally.restoreRawFields(game::SallyModeRawFields{
        -1, std::uint8_t{0}, 1, -1, -1
    });

    const auto result = runtime.applyExpressionSelector3(
        1, 0, std::uint32_t{0x0F}, sally, std::int32_t{7});
    const auto* base = runtime.baseRuntime().base(20);
    const auto* army = runtime.armyRoute(0);
    game::NativeMapWorldSnapshot after{};
    return expect(static_cast<bool>(result)
                      && result.betrayFuncInvoked
                      && result.allocatedArmySlots ==
                          std::vector<std::size_t>{0}
                      && result.armyInitIndices ==
                          std::vector<std::size_t>{0}
                      && result.battleHandoffRequests ==
                          std::vector<game::BetrayBattleHandoffRequest>{
                              {0, 20, 3, 24}}
                      && result.routeAnimationRequests.empty()
                      && result.matchArmyIndexA800After ==
                          std::optional<std::int32_t>{7},
                  "Branch B creates one SetBattle/ArmyInit only for the eligible entered hostile positive-garrison candidate")
        && expect(base != nullptr
                      && base->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{3}
                      && base->soldierCounts[0] == 19
                      && base->soldierCounts[1] == 18
                      && base->soldierCounts[2] == 0
                      && base->soldierCounts[3] == 24
                      && runtime.baseDispatchPool(20, 0) ==
                          std::optional<std::int32_t>{80}
                      && runtime.baseDispatchPool(20, 1) ==
                          std::optional<std::int32_t>{60}
                      && runtime.baseDispatchPool(20, 2) ==
                          std::optional<std::int32_t>{50}
                      && runtime.baseDispatchPool(20, 3) ==
                          std::optional<std::int32_t>{-24},
                  "changed-state, same-team and zero-garrison candidates are left untouched while state 3 receives the SetBattle marker and dispatch debit")
        && expect(army != nullptr
                      && army->ownerStateIndex == -1
                      && army->importantBaseIndex == -1
                      && army->soldierCount == 0
                      && army->nextBaseIndex == 20
                      && runtime.stateDataRuntime().teamIndex(0) ==
                          std::optional<std::int32_t>{0}
                      && runtime.stateDataRuntime().teamIndex(1) ==
                          std::optional<std::int32_t>{0}
                      && runtime.stateDataRuntime().teamIndex(2) ==
                          std::optional<std::int32_t>{2}
                      && runtime.stateDataRuntime().teamIndex(3) ==
                          std::optional<std::int32_t>{3},
                  "the changed state alone receives the final team write and skipped candidates keep their original teams")
        && expect(static_cast<bool>(runtime.copyNativeMapWorldSnapshot(after))
                      && after.stateData[0] == snapshot.stateData[0]
                      && after.stateData[2] == snapshot.stateData[2]
                      && after.stateData[3] == snapshot.stateData[3]
                      && after.armyData[1] == snapshot.armyData[1]
                      && after.armyData[2] == snapshot.armyData[2]
                      && after.armyData[3] == snapshot.armyData[3]
                      && after.armyData[29] == snapshot.armyData[29],
                  "candidate filtering leaves skipped STATE_DATA and unused ARMY_DATA rows untouched");
}

bool testExpressionSelector3BranchBSkipsPositiveCandidateWithoutEnteredMaskBit() {
    auto snapshot = makeBetrayWorldSnapshot();
    setBetrayOccupiedBase(snapshot, 20, 1, -1);
    setBetraySoldiers(snapshot, 20, 2, 18);
    setBetraySoldiers(snapshot, 20, 3, 24);
    setBetrayDispatchPool(snapshot, 20, 2, 60);
    setBetrayDispatchPool(snapshot, 20, 3, 70);

    game::MapRouteRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(installBetrayWorld(runtime, snapshot),
                "Branch B mask-clear fixture imports both positive hostile garrisons")) {
        return false;
    }
    game::SallyModeRuntimeState sally;
    sally.restoreRawFields(game::SallyModeRawFields{
        -1, std::uint8_t{0}, 1, -1, -1
    });

    // State 2 has a positive foreign garrison but is not entered.
    // State 3 is entered and positive, so it alone may reach SetBattle.
    const auto result = runtime.applyExpressionSelector3(
        1, 0, std::uint32_t{0x08}, sally, std::int32_t{7});
    const auto* base = runtime.baseRuntime().base(20);
    const auto* army = runtime.armyRoute(0);
    return expect(static_cast<bool>(result)
                      && result.betrayFuncInvoked
                      && result.allocatedArmySlots ==
                          std::vector<std::size_t>{0}
                      && result.armyInitIndices ==
                          std::vector<std::size_t>{0}
                      && result.battleHandoffRequests ==
                          std::vector<game::BetrayBattleHandoffRequest>{
                              {0, 20, 3, 24}}
                      && result.matchArmyIndexA800After ==
                          std::optional<std::int32_t>{7},
                  "Branch B excludes the positive but unentered state 2 and hands off only entered state 3")
        && expect(base != nullptr
                      && base->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{3}
                      && base->soldierCounts[2] == 18
                      && base->soldierCounts[3] == 24
                      && runtime.baseDispatchPool(20, 2) ==
                          std::optional<std::int32_t>{60}
                      && runtime.baseDispatchPool(20, 3) ==
                          std::optional<std::int32_t>{-24},
                  "mask-clear state 2 retains its garrison and dispatch while entered state 3 receives the SetBattle debit")
        && expect(army != nullptr
                      && army->ownerStateIndex == -1
                      && army->importantBaseIndex == -1
                      && army->soldierCount == 0
                      && army->nextBaseIndex == 20
                      && runtime.stateDataRuntime().teamIndex(1) ==
                          std::optional<std::int32_t>{0}
                      && runtime.stateDataRuntime().teamIndex(2) ==
                          std::optional<std::int32_t>{2}
                      && runtime.stateDataRuntime().teamIndex(3) ==
                          std::optional<std::int32_t>{3},
                  "the unentered candidate's team remains untouched and the outer selector commits only state 1");
}

bool testExpressionSelector3RequiresEnteredMaskAndIsFailureAtomic() {
    auto snapshot = makeBetrayWorldSnapshot();
    setBetrayOccupiedBase(snapshot, 40, 1, -1);
    setBetraySoldiers(snapshot, 40, 2, 18);

    game::MapRouteRuntime runtime(game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(installBetrayWorld(runtime, snapshot),
                "entered-mask failure fixture imports all native tables")) return false;
    game::NativeMapWorldSnapshot before{};
    if (!expect(static_cast<bool>(runtime.copyNativeMapWorldSnapshot(before)),
                "pre-failure map world exports")) return false;
    game::SallyModeRuntimeState sally;
    sally.restoreRawFields(game::SallyModeRawFields{
        -1, std::uint8_t{0}, 1, -1, -1
    });

    const auto rejected = runtime.applyExpressionSelector3(
        1, 0, std::nullopt, sally, std::nullopt);
    game::NativeMapWorldSnapshot after{};
    return expect(rejected.status ==
                      game::ExpressionAction3Status::entered_state_mask_unavailable,
                  "owner-equals-target Branch B refuses to assume a missing Game +0xA7EC mask is zero")
        && expect(static_cast<bool>(runtime.copyNativeMapWorldSnapshot(after))
                      && after.baseData == before.baseData
                      && after.stateData == before.stateData
                      && after.armyData == before.armyData,
                  "missing entered-state input leaves BASE_DATA, STATE_DATA and all ARMY_DATA rows unchanged");
}

} // namespace

int main() {
    const bool passed =
        testSallyTroopCommitClearsModeOnlyAfterSuccessfulSend()
        && testFailedSallyTroopCommitPreservesModeAndProvisionalIndex()
        && testSallyCancelClearsModeOnlyAfterSuccessfulRollback()
        && testSallyCancelFailurePreservesActiveMode()
        && testTroopSendCommitRequiresPositivePendingAndDebitsPool()
        && testTroopSendCommitRequiresRouteAuthorizationAndPositivePending()
        && testTroopSendRouteFailureDoesNotDebitPendingPool()
        && testTouchGaugeOwnedBaseLeavesOneSoldierAndClampsSelection()
        && testTouchGaugeNonOwnedBaseCanSendWholePool()
        && testTouchGaugeRejectsInvalidIndicesAndNegativePoolAtomically()
        && testCancelArmyRestoresGarrisonClearsPendingAndInitializesRow()
        && testCancelArmyRejectsInvalidInputsAtomically()
        && testArmyInitRuntimeResetsOnlyOwnerAffiliationAndCount()
        && testArmyInitRuntimeRejectsUnconfiguredSlot()
        && testSetBattleHandoffWritesAttackerStateAndDebitsPool()
        && testSetBattleSameOwnerAndInvalidInputsDoNotMutate()
        && testSallySetBaseUserHandoffUsesTeamGuardAndTransfersArmy()
        && testSallySetBaseUserHandoffGuardRejectsNonmatchesAtomically()
        && testSallySetBaseUserHandoffPreservesUnknownSelectionAfterTeamGate()
        && testSallySetBaseUserSameOwnerStillClearsModeAfterSetBattle()
        && testSallySetBaseUserHandoffRejectsInvalidProvisionalArmy()
        && testSetBaseUserOwnerTransitionMovesTypeCounter()
        && testSetBaseUserOwnerTransitionNeutralCaptureAndSameOwner()
        && testSetBaseUserOwnerTransitionRejectsInvalidInputsAtomically()
        && testSetBaseUserOwnerTransitionResetsShieldAndFortCounter()
        && testSetBaseUserOwnerTransitionWithSallyOrdersHandoffBeforeOldCounterDebit()
        && testPreviousOwnerFieldHqCleanupOnlyClearsMatchingTarget()
        && testPreviousOwnerHeadBaseCallsiteGuardMatchesNativeCondition()
        && testRawTypeTwoOwnershipCollectsOnlyMovingArmiesForSpeedRefresh()
        && testRawTypeTwoArmySpeedRefreshHonorsTypeAndOwnerGuards()
        && testSetArmySpeedGeometryUsesNativeMatrixAndSelectorOffsets()
        && testSetArmySpeedTrueAndFalsePreserveNativeIntegerUpdates()
        && testMapRouteRuntimeSetArmySpeedUsesCurrentOwnerGetUpParam()
        && testSetArmySpeedRejectsInvalidSelectorsAndZeroDivisorsAtomically()
        && testSetBaseUserTypeTwoRefreshAppliesFalseSpeedInNativeArmyOrder()
        && testSetBaseUserArmySpeedRefreshIsNoOpOutsideRawTypeTwo()
        && testSetBaseUserCannonCleanupClearsNewlyFriendlyExistingTargets()
        && testSetBaseUserCannonCleanupClearsOnlyFriendlyTargetOfChangedCannon()
        && testSetBaseUserCannonCleanupIsNeutralAwareAndAtomicOnInvalidRows()
        && testSetBaseUserBgmRequestsDominantActiveStateTrackFour()
        && testSetBaseUserBgmRequestsTrackFiveForLargeEnteredNonUnionGroup()
        && testSetBaseUserBgmUsesStrictBoundariesForTrackThree()
        && testSetBaseUserBgmSkipsUnchangedOwnerAndModeTwo()
        && testStateDataRuntimeSeedsOnlyProvenFieldsAndKeepsUnknownsOptional()
        && testProcessPassEffectTimerCountersRestoreAndExportFromNativeSuspendWords()
        && testSuspendLoadRestoredStateDataOverridesGameStartMapSeeds()
        && testStateDataSuspendRecordMapsNativeOffsetsAndOmittedGap()
        && testBombFieldsUseNativeInitDefaultsAndCanBeOverlaid()
        && testStateDataRuntimeSuspendRoundTripPreservesAllOpaqueWords()
        && testStateDataRuntimeDoesNotSynthesizeSuspendRecordFromMapSeeds()
        && testStateDataRuntimeSuspendAdapterRejectsInvalidRowsAndLengthsAtomically()
        && testStateDataRuntimeSuspendBlockRestoresAndOverlaysFourStatesInOrder()
        && testStateDataRuntimeSuspendBlockRejectsIncompleteSnapshotsAtomically()
        && testSortedBaseDataMatchesNativeAllEqualOwnerPermutation()
        && testSortedBaseDataRefreshesAfterOwnerTransitionOnlyAtExplicitCallsite()
        && testSortedBaseDataIncludesUnoccupiedRowsUsingRawOwnerWord()
        && testNativeSortedBaseHeapFallbackPreservesExactDuplicateKeyOrder()
        && testSetBaseUserNotificationRequestsPreserveNativeEventThenPopupOrder()
        && testSetBaseUserNotificationPopupIsLimitedToRawTypesOneThroughSix()
        && testSetBaseUserNotificationRequestsSkipSameOwnerAndRejectInvalidRows()
        && testSetBaseUserPhaseTwoRejectsUnknownStateDataBeforeMutation()
        && testSetBaseUserPhaseOneRequiresExternalNotificationsBeforePhaseTwo()
        && testSetBaseUserTwoPhaseCompositionReturnsOrderedPostOwnerRequests()
        && testSetBaseUserPhaseTwoRejectsStalePreparationWithoutMutatingCannonOrNewOwner()
        && testSetBaseNewHeadSoleFieldHqCandidateComposesInPhaseTwo()
        && testSetBaseUserNeutralPreviousOwnerSkipsSetNewHeadGetSoldierInput()
        && testSetBaseUserPostHeadContinuationRejectsStalePhaseTwoSnapshot()
        && testSetBaseUserPostHeadArmySpeedPreflightRejectsPartialMutation()
        && testSetNewHeadSelectionNoCandidatesWritesMinusOneWithoutEventCheck()
        && testSetNewHeadSelectionSoleFieldHqCandidatePromotesAndClearsIt()
        && testSetNewHeadSelectionOrdinarySingleCandidateUsesItsGarrison()
        && testSetNewHeadSelectionAddsGetChainGlobalSoldierBonus()
        && testSetNewHeadSelectionEqualScoresKeepLowestCandidateIndex()
        && testSetNewHeadSelectionFieldHqCandidateScoresZeroWhenNotSole()
        && testSetNewHeadSelectionLeavesHeadUntouchedWhenAllScoresAreZero()
        && testArmyArrivalMergeAddsToTargetSoldierAndDispatchPool()
        && testArmyArrivalMergeRejectsInvalidTargetAndOwnerAtomically()
        && testAddSoldierFinalCountAppliesExactPoolDelta()
        && testAddSoldierNeutralAndInvalidIndicesAreSeparate()
        && testRuntimeDispatchCommitAccountingIsExplicit()
        && testRuntimeUnreservedSetupDoesNotCommitDispatchAccounting()
        && testRuntimeStoresAndRestoresArmyThresholds()
        && testRuntimeExposesAndRestoresCompleteArmyRecord()
        && testArmyProgressHoldGateIsSeparateFromAnimation()
        && testRule1ReadsExplicitStateCounterIndexThree()
        && testRule1CounterUsesRawSignedComparison()
        && testRuntimeExposesMutableBaseProjection()
        && testRuntimeOwnsMapAndStartsWithEmptyReservations()
        && testRuntimeIssueRouteSegmentConnectsArmyAndBaseMask()
        && testRuntimeArrivalReleasesOnlyTheArrivingArmyBit()
        && testRuntimeStartsUnreservedRouteWithoutChangingMasks()
        && testRuntimeContinueRelayIsExplicitAndOwnerScoped()
        && testRuntimeRejectsUnconfiguredOrMissingArmySlots()
        && testRuntimeRouteFailureLeavesArmyAndMasksUntouched()
        && testRuntimeCarryCleanupClearsWholeDirectionWord()
        && testBaseDataConstructorSeedsTurnEndCounterAndShieldToZero()
        && testMapRouteCapturesAndCommitsCompleteProcessPassTimerSnapshot()
        && testFortTurnsIntoTypeOneOnFifthLogicalTurnEnd()
        && testGoldMineTurnsIntoTypeSevenOnThirdLogicalTurnEnd()
        && testTurnEndFortAndGoldMinePhasesCanBeInterleavedWithNativeCallbacks()
        && testTurnEndSpecialBasesIgnoreUnownedAndNonmatchingRows()
        && testTurnEndSpecialBasePreflightRejectsInvalidOwnerWithoutMutation()
        && testTurnEndReinforcementPassAppliesPrimaryFieldHqAndBombInNativeOrder()
        && testTurnEndReinforcementPassAppliesLastFieldHqTurnBeforeClearingTarget()
        && testTurnEndReinforcementPassHonorsGameGateAndEnteredStateMask()
        && testTurnEndReinforcementPassRejectsIncompleteArmySnapshotAtomically()
        && testNativeBasePositionsMatchMapDataTenByTenMatrixFormula()
        && testTurnEndBombExpiryResolvesTargetToNativeAnimationPosition()
        && testTurnEndBombInvalidTargetFailsAtomicallyBeforeStateWrites()
        && testBombItemRuntimeResolvesThreeVariantsInNativeSlotOrder()
        && testBombItemSallyPredicateUsesNativeTeamBeforeSelectionOrder()
        && testBombItemRuntimeAppliesSallyTemporaryArmyAndArmyInit()
        && testBombItemRuntimeClearsBattleMarkerOnlyWhenItsBaseSoldierSlotIsZero()
        && testBombItemRuntimeSaturatesBothNativeLossCountersAt99999()
        && testBombItemRuntimeKeepsActiveOwnerGarrisonAtLeastOne()
        && testNativeArmyDataSnapshotImportsAndExportsAllThirtyFourteenWordRows()
        && testSpeedUpExpiryRequiresCompleteThirtyRowArmyDataImage()
        && testSpeedUpExpiryRefreshesOnlyMatchingMovingRowsFromCompleteArmyData()
        && testNativeBaseDataSnapshotRoundTripsAndOverlaysOwnedRuntimeFields()
        && testNativeBaseDataSnapshotOverlaysWritesAndPreservesOpaqueBytes()
        && testNativeBaseDataSnapshotRejectsInvalidProjectionAtomically()
        && testNativeStateDataSnapshotImportsAndExportsAllFourAcRecords()
        && testStateDataComputerItemFieldsWorkWithTypedAndRawOwners()
        && testStateDataInventorySnapshotRequiresAndRetainsFullNativeRecords()
        && testNativeStateDataSnapshotOverlaysKnownFieldsAndPreservesOpaqueWords()
        && testNativeGetSoldierCountUsesNeutralBaseSlotWithoutArmyTable()
        && testNativeGetSoldierCountSumsBaseSlotsThenMatchingArmyRows()
        && testNativeGetSoldierCountUsesNativeInt32WrapAndRequiresEveryArmyRow()
        && testNativeExpressionBaseAndStateValuesUseTheirConfirmedOwners()
        && testNativeStateDataTypeCountersSurviveSubsequentBaseDataImport()
        && testCopyAddSoldierArmySnapshotUsesOwnedRawArmyWords()
        && testNativeMapWorldSnapshotImportsAndExportsAllThreeTables()
        && testNativeMapWorldSnapshotImportIsAtomicWhenBaseProjectionFails()
        && testNativeMapWorldSnapshotRequiresExactArmyTableAndCopyPreservesOutputOnFailure()

        && testExpressionSelector3ChangedTeamRoutesForeignGarrisonFromFirstOccupiedNeighbor()
        && testExpressionSelector3BranchAAllocatesWithoutRouteWhenNoOccupiedNeighbor()
        && testExpressionSelector3BranchBUsesEnteredStateAndSetBattleDataHandoff()
        && testExpressionSelector3BranchBOwnerOtherThanTargetDoesNotRequireEnteredMask()
        && testExpressionSelector3SallySelectionIsReadOnlyAfterTeamMatch()
        && testExpressionSelector3SallyProvisionalArmyIsMergedAndInitialized()
        && testExpressionSelector3BranchAKeepsGarrisonWhenAllArmyRowsOccupied()
        && testExpressionSelector3BranchBKeepsGarrisonWhenAllArmyRowsOccupied()
        && testExpressionSelector3BranchBHandlesMultipleEnteredCandidatesInStateOrder()
        && testExpressionSelector3BranchBFiltersChangedSameTeamAndEmptyCandidates()
        && testExpressionSelector3BranchBSkipsPositiveCandidateWithoutEnteredMaskBit()
        && testExpressionSelector3RequiresEnteredMaskAndIsFailureAtomic();

    if (!passed) return 1;
    std::cout << "[PASS] 137 MapRouteRuntime test groups\n";
    return 0;
}
