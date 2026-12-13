#include "../../core/game/game_suspend_runtime_adapter.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

using namespace hills_and_rivers;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

game::CompleteNativeBaseDataSnapshot makeInitializedBaseData() {
    using namespace game::base_data_native_snapshot_detail;
    game::CompleteNativeBaseDataSnapshot snapshot{};
    for (std::size_t base = 0; base < game::kBaseCount; ++base) {
        auto& raw = snapshot[base];
        for (std::size_t byte = 0; byte < raw.size(); ++byte) {
            raw[byte] = static_cast<std::uint8_t>(
                (base * 17u + byte * 29u + 0x53u) & 0xFFu);
        }

        writeInt32LE(raw, kTypeIndexOffset,
                     base == 0 ? 2 : (base == 1 ? 6 : -1));
        writeInt32LE(raw, kOwnerStateIndexOffset,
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
            writeInt32LE(raw,
                kNeighborLinksOffset + direction * sizeof(std::int32_t),
                base == 0 && direction == 0 ? 1 : -1);
            writeInt32LE(raw,
                kPassabilityRulesOffset + direction * sizeof(std::int32_t),
                static_cast<std::int32_t>(direction));
            writeUInt32LE(raw,
                kDirectionReservationMasksOffset
                    + direction * sizeof(std::uint32_t),
                static_cast<std::uint32_t>(1u << (direction % 4u)));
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
                     static_cast<std::int32_t>(base % 10u));
        writeInt32LE(raw, kMatrixRowOffset,
                     static_cast<std::int32_t>(base / 10u));
        writeFloat32LE(raw, kWorldXOffset,
                       static_cast<float>((base % 10u) * 160u + 240u));
        writeFloat32LE(raw, kWorldYOffset,
                       static_cast<float>((base / 10u) * 144u + 160u));

        for (std::size_t slot = 0; slot < game::kBaseDispatchSlotCount; ++slot) {
            writeInt32LE(raw,
                kDispatchPoolOffset + slot * sizeof(std::int32_t),
                static_cast<std::int32_t>(500 + base * 10u + slot));
            writeInt32LE(raw,
                kPendingSendOffset + slot * sizeof(std::int32_t),
                static_cast<std::int32_t>(700 + base * 10u + slot));
        }
    }
    return snapshot;
}

game::NativeArmyDataSnapshot makeSavedArmyData() {
    game::NativeArmyDataSnapshot snapshot{};
    const auto emptyRow = game::ArmyRouteState{}.rawWords();
    for (auto& row : snapshot) row = emptyRow;
    snapshot[0] = game::ArmyRouteState::RawWords{{
        0, -1, 25, 0, 0, 1, 0, 120, 400, 20, -1, -1, 0x1234, 0
    }};
    snapshot[7] = game::ArmyRouteState::RawWords{{
        2, -1, 75, 12, 3, 23, 2, -1, 240, 33, 91, 92, 0x5678, 2
    }};
    snapshot[29] = game::ArmyRouteState::RawWords{{
        -1, -1, 0, -1, -1, -1, -1, 0, 0, 0, -1, -1, 0, 1
    }};
    return snapshot;
}

std::vector<std::int32_t> makeSuspendPayloadWords(
    const game::CompleteNativeBaseDataSnapshot& savedBaseData,
    const game::NativeArmyDataSnapshot& savedArmyData) {
    using namespace game::base_data_native_snapshot_detail;
    std::vector<std::int32_t> words(game::kGameSuspendFixedWordCount, 0);
    words[3] = 9; // non-Result process uses EventText / OverrideMap tail.

    // Packed 40-word STATE_DATA records. The eight base-type counters occupy
    // packed words 22..29, not native in-memory word offsets 25..32.
    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        const std::size_t start =
            game::kGameSuspendStateDataOffset
            + state * game::kStateDataSuspendWordCount;
        words[start + 0] = static_cast<std::int32_t>(state);
        words[start + 1] = static_cast<std::int32_t>(20 + state);
        words[start + 2] = -1;
        words[start + 3] = static_cast<std::int32_t>(state % 3u);
        words[start + 4] = -1;
        words[start + 5] = static_cast<std::int32_t>(40 + state);
        words[start + 6] = static_cast<std::int32_t>(0x24000000u + state);
        for (std::size_t slot = 0; slot < 5; ++slot) {
            words[start + 7 + slot] =
                static_cast<std::int32_t>(100 + state * 5u + slot);
        }
        for (std::size_t slot = 0; slot < 10; ++slot) {
            words[start + 12 + slot] =
                static_cast<std::int32_t>(200 + state * 10u + slot);
        }
        for (std::size_t counter = 0;
             counter < game::kStateBaseTypeCounterCount;
             ++counter) {
            words[start + 22 + counter] =
                static_cast<std::int32_t>(900 + state * 20u + counter);
        }
        for (std::size_t counter = 0; counter < 10; ++counter) {
            words[start + 30 + counter] =
                static_cast<std::int32_t>(1200 + state * 10u + counter);
        }
    }

    // Only the exact 35 words consumed by the native BASE_DATA suspend loop
    // are put into the outer vector.
    std::size_t cursor = game::kGameSuspendBaseDataOffset;
    for (std::size_t base = 0; base < game::kBaseCount; ++base) {
        for (const std::size_t offset :
             game::kNativeBaseDataSuspendWordOffsets) {
            words[cursor++] = readInt32LE(savedBaseData[base], offset);
        }
    }

    cursor = game::kGameSuspendArmyDataOffset;
    constexpr std::size_t wordsPerArmy =
        game::ArmyRouteState::RawWords{}.size();
    for (std::size_t army = 0; army < game::kNativeArmyDataRecordCount; ++army) {
        for (std::size_t word = 0; word < wordsPerArmy; ++word) {
            words[cursor++] = savedArmyData[army][word];
        }
    }

    // Empty EventText and two empty OverrideMap streams are valid.
    words.push_back(0);
    words.push_back(0);
    words.push_back(0);
    return words;
}

bool testWorldTableRestoreKeepsPackedStateAndOnlyOverlays35BaseWords() {
    using namespace game::base_data_native_snapshot_detail;
    const auto initializedBase = makeInitializedBaseData();
    auto savedBase = initializedBase;
    auto& savedRow = savedBase[0];

    // These are serialized BASE_DATA words.
    writeInt32LE(savedRow, kTypeIndexOffset, 3);
    writeInt32LE(savedRow, kOwnerStateIndexOffset, 1);
    writeInt32LE(savedRow, kSoldierCountsOffset, 777);
    writeInt32LE(savedRow, kBattleAttackerStateOffset, -1);
    writeInt32LE(savedRow, kRawBattleWordOffset, 0x55667788);
    writeInt32LE(savedRow, kTurnEndCounterOffset, 91);
    writeInt32LE(savedRow, kCannonTargetOffset, 4);
    writeInt32LE(savedRow, kShieldDurationOffset, 12);
    writeInt32LE(savedRow, kNeighborLinksOffset, 2);
    writeInt32LE(savedRow, kPassabilityRulesOffset, 3);
    writeUInt32LE(savedRow, kDirectionReservationMasksOffset, 0xA5A50001u);
    writeInt32LE(savedRow, kDispatchPoolOffset, 444);
    writeInt32LE(savedRow, kPendingSendOffset, 555);

    // These ten words are not in the native suspend projection. Change them
    // in the notional saved source and prove that the initialized-map baseline
    // remains authoritative on resume.
    writeInt32LE(savedRow, kItemDropCodesOffset, 77);
    writeInt32LE(savedRow, kItemDropThresholdsOffset, 99);
    writeInt32LE(savedRow, kMatrixColumnOffset, 8);
    writeInt32LE(savedRow, kMatrixRowOffset, 8);
    writeFloat32LE(savedRow, kWorldXOffset, 1234.5F);
    writeFloat32LE(savedRow, kWorldYOffset, 2345.5F);

    const auto savedArmy = makeSavedArmyData();
    const auto words = makeSuspendPayloadWords(savedBase, savedArmy);
    const auto payload = game::GameSuspendPayload::decode(
        words.data(), words.size());
    if (!expect(payload.has_value(), "synthetic native suspend payload decodes")) {
        return false;
    }

    game::MapRouteRuntime runtime(game::MapState{}, game::kNativeArmyDataRecordCount);
    const auto restored = game::restoreGameSuspendWorldTables(
        *payload, runtime, initializedBase);
    if (!expect(static_cast<bool>(restored)
                    && restored.status == game::GameSuspendRuntimeRestoreStatus::success
                    && restored.stateDataStatus == game::StateDataRuntimeStatus::success
                    && restored.baseDataStatus == game::NativeBaseDataSnapshotStatus::success
                    && restored.armyDataRestored,
                "three world-table sections restore as one transaction")) {
        return false;
    }

    if (!expect(runtime.stateDataRuntime().teamIndex(2) ==
                    std::optional<std::int32_t>{2}
                    && runtime.stateDataRuntime().mainHeadBaseIndex(2) ==
                    std::optional<std::int32_t>{22}
                    && runtime.stateDataRuntime().generalIndex(2) ==
                    std::optional<std::int32_t>{42},
                "packed STATE_DATA scalar fields restore at their native slots")) {
        return false;
    }

    if (!expect(runtime.stateBaseTypeCounter(2, 0) ==
                    std::optional<std::int32_t>{940}
                    && runtime.stateBaseTypeCounter(2, 7) ==
                    std::optional<std::int32_t>{947},
                "packed words 22..29 synchronize the separate +0x64 counter owner")) {
        return false;
    }

    game::CompleteNativeBaseDataSnapshot restoredBase{};
    if (!expect(runtime.copyNativeBaseDataSnapshot(restoredBase),
                "restored BASE_DATA has a complete retained native image")) {
        return false;
    }
    const auto& restoredRow = restoredBase[0];
    if (!expect(readInt32LE(restoredRow, kTypeIndexOffset) == 3
                    && readInt32LE(restoredRow, kOwnerStateIndexOffset) == 1
                    && readInt32LE(restoredRow, kSoldierCountsOffset) == 777
                    && readInt32LE(restoredRow, kRawBattleWordOffset) == 0x55667788
                    && readInt32LE(restoredRow, kTurnEndCounterOffset) == 91
                    && readInt32LE(restoredRow, kCannonTargetOffset) == 4
                    && readInt32LE(restoredRow, kShieldDurationOffset) == 12
                    && readInt32LE(restoredRow, kNeighborLinksOffset) == 2
                    && readInt32LE(restoredRow, kDispatchPoolOffset) == 444
                    && readInt32LE(restoredRow, kPendingSendOffset) == 555,
                "the 35-word BASE_DATA projection is restored")) {
        return false;
    }

    if (!expect(readInt32LE(restoredRow, kItemDropCodesOffset) ==
                    readInt32LE(initializedBase[0], kItemDropCodesOffset)
                    && readInt32LE(restoredRow, kItemDropThresholdsOffset) ==
                    readInt32LE(initializedBase[0], kItemDropThresholdsOffset)
                    && readInt32LE(restoredRow, kMatrixColumnOffset) ==
                    readInt32LE(initializedBase[0], kMatrixColumnOffset)
                    && readInt32LE(restoredRow, kMatrixRowOffset) ==
                    readInt32LE(initializedBase[0], kMatrixRowOffset)
                    && readInt32LE(restoredRow, kWorldXOffset) ==
                    readInt32LE(initializedBase[0], kWorldXOffset)
                    && readInt32LE(restoredRow, kWorldYOffset) ==
                    readInt32LE(initializedBase[0], kWorldYOffset),
                "omitted BASE_DATA +0x64..+0x88 words remain from the initialized map")) {
        return false;
    }

    game::NativeArmyDataSnapshot restoredArmy{};
    if (!expect(runtime.copyNativeArmyDataSnapshot(restoredArmy)
                    && restoredArmy == savedArmy
                    && runtime.armyRecordRawWords(7) ==
                        std::optional<game::ArmyRouteState::RawWords>{savedArmy[7]},
                "all 30 fourteen-word ARMY_DATA records restore losslessly")) {
        return false;
    }

    return expect(!runtime.hasNativeStateDataSnapshot()
                    && runtime.stateDataRuntime().hasCompleteSuspendRecordSet(),
                  "packed suspend rows do not masquerade as full 0xAC STATE_DATA images");
}

bool testInvalidBaseBaselineFailsAtomicallyAfterStagingStateData() {
    using namespace game::base_data_native_snapshot_detail;
    const auto initializedBase = makeInitializedBaseData();
    const auto savedArmy = makeSavedArmyData();
    const auto words = makeSuspendPayloadWords(initializedBase, savedArmy);
    const auto payload = game::GameSuspendPayload::decode(
        words.data(), words.size());
    if (!expect(payload.has_value(), "atomicity fixture payload decodes")) return false;

    auto invalidBaseline = initializedBase;
    writeInt32LE(invalidBaseline[0], kPassabilityRulesOffset, 9);
    game::MapRouteRuntime runtime(game::MapState{}, game::kNativeArmyDataRecordCount);
    const auto beforeCount = runtime.baseCountForState(0);

    const auto result = game::restoreGameSuspendWorldTables(
        *payload, runtime, invalidBaseline);

    return expect(!static_cast<bool>(result)
                    && result.status ==
                        game::GameSuspendRuntimeRestoreStatus::base_data_restore_failed
                    && result.baseDataStatus ==
                        game::NativeBaseDataSnapshotStatus::invalid_passability_rule
                    && !runtime.stateDataRuntime().hasCompleteSuspendRecordSet()
                    && !runtime.hasNativeBaseDataSnapshot()
                    && !runtime.hasCompleteNativeArmyDataSnapshot()
                    && runtime.baseCountForState(0) == beforeCount,
                  "bad initialized BASE_DATA baseline rejects the entire staged restore");
}

} // namespace

int main() {
    const bool success =
        testWorldTableRestoreKeepsPackedStateAndOnlyOverlays35BaseWords()
        && testInvalidBaseBaselineFailsAtomicallyAfterStagingStateData();
    if (success) {
        std::cout << "[PASS] 2 Game suspend runtime adapter test groups\n";
        return 0;
    }
    return 1;
}
