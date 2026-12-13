#pragma once

// Caller-driven import of the three world-table sections in the native Game
// suspend vector. Game globals, Script/EventText/OverrideMap and Result remain
// separate components and are deliberately not restored by this adapter.

#include "game_suspend_payload.hpp"
#include "map_route_runtime.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace hills_and_rivers::game {

inline constexpr std::array<std::size_t, 35>
    kNativeBaseDataSuspendWordOffsets{{
        0x00, 0x04,
        0x08, 0x0C, 0x10, 0x14, 0x18,
        0x8C, 0x90, 0x94, 0x98, 0x9C,
        0xA0, 0xA4, 0xA8, 0xAC, 0xB0,
        0x1C, 0x20, 0x24, 0x28, 0x2C, 0x30,
        0x34, 0x38, 0x3C, 0x40,
        0x44, 0x48, 0x4C, 0x50,
        0x54, 0x58, 0x5C, 0x60
    }};

static_assert(kNativeBaseDataSuspendWordOffsets.size() == 35u,
              "native suspend BASE_DATA projection must contain 35 words");
static_assert(
    kGameSuspendBaseDataWordCount ==
        kBaseCount * kNativeBaseDataSuspendWordOffsets.size(),
    "native suspend BASE_DATA block must contain 100 projected records");
static_assert(
    kGameSuspendArmyDataWordCount ==
        kNativeArmyDataRecordCount * ArmyRouteState::RawWords{}.size(),
    "native suspend ARMY_DATA block must contain 30 complete 14-word records");

enum class GameSuspendRuntimeRestoreStatus {
    success,
    invalid_payload_layout,
    state_data_restore_failed,
    base_data_restore_failed,
    army_data_restore_failed
};

struct GameSuspendRuntimeRestoreResult {
    GameSuspendRuntimeRestoreStatus status{
        GameSuspendRuntimeRestoreStatus::invalid_payload_layout};
    StateDataRuntimeStatus stateDataStatus{
        StateDataRuntimeStatus::success};
    NativeBaseDataSnapshotStatus baseDataStatus{
        NativeBaseDataSnapshotStatus::success};
    bool armyDataRestored{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == GameSuspendRuntimeRestoreStatus::success;
    }
};

// Apply only the native STATE_DATA, BASE_DATA and ARMY_DATA suspend segments.
// The caller must pass the complete raw BASE_DATA image produced by the
// preceding native map initialization. suspendLoad restores only 35 words per
// BASE_DATA row; the ten words at +0x64..+0x88 are not present in the vector
// and must remain whatever the initialized map supplied.
//
// The operation stages a complete MapRouteRuntime copy and publishes it only
// after all three table sections restore successfully. It does not restore
// the Game scalar prefix, camera, Script, Result/EventText, OverrideMap, scene
// process, platform persistence or presentation callbacks.
[[nodiscard]] inline GameSuspendRuntimeRestoreResult
restoreGameSuspendWorldTables(
    const GameSuspendPayload& payload,
    MapRouteRuntime& runtime,
    const CompleteNativeBaseDataSnapshot& initializedBaseDataAfterMapLoad)
{
    GameSuspendRuntimeRestoreResult result{};
    const auto& words = payload.words();
    const GameSuspendWordRange stateRange = payload.stateDataRange();
    const GameSuspendWordRange baseRange = payload.baseDataRange();
    const GameSuspendWordRange armyRange = payload.armyDataRange();

    if (stateRange.offset != kGameSuspendStateDataOffset ||
        stateRange.count != kGameSuspendStateDataWordCount ||
        baseRange.offset != kGameSuspendBaseDataOffset ||
        baseRange.count != kGameSuspendBaseDataWordCount ||
        armyRange.offset != kGameSuspendArmyDataOffset ||
        armyRange.count != kGameSuspendArmyDataWordCount ||
        words.size() < kGameSuspendFixedWordCount ||
        stateRange.endOffset() > words.size() ||
        baseRange.endOffset() > words.size() ||
        armyRange.endOffset() > words.size()) {
        result.status = GameSuspendRuntimeRestoreStatus::invalid_payload_layout;
        return result;
    }

    MapRouteRuntime staged = runtime;

    result.stateDataStatus = staged.restoreSuspendStateDataBlock(
        words.data() + stateRange.offset, stateRange.count);
    if (result.stateDataStatus != StateDataRuntimeStatus::success) {
        result.status = GameSuspendRuntimeRestoreStatus::state_data_restore_failed;
        return result;
    }

    // Start from the caller's post-LoadMapData baseline so the ten omitted
    // words per BASE_DATA row are preserved exactly. Overlay only the 35
    // fields which the original suspendLoad() reads and writes.
    CompleteNativeBaseDataSnapshot restoredBaseData =
        initializedBaseDataAfterMapLoad;
    for (std::size_t baseIndex = 0; baseIndex < kBaseCount; ++baseIndex) {
        const std::size_t rowStart =
            baseRange.offset + baseIndex * kNativeBaseDataSuspendWordOffsets.size();
        for (std::size_t packedWord = 0;
             packedWord < kNativeBaseDataSuspendWordOffsets.size();
             ++packedWord) {
            base_data_native_snapshot_detail::writeInt32LE(
                restoredBaseData[baseIndex],
                kNativeBaseDataSuspendWordOffsets[packedWord],
                words[rowStart + packedWord]);
        }
    }

    result.baseDataStatus =
        staged.restoreNativeBaseDataSnapshot(restoredBaseData);
    if (result.baseDataStatus != NativeBaseDataSnapshotStatus::success) {
        result.status = GameSuspendRuntimeRestoreStatus::base_data_restore_failed;
        return result;
    }

    NativeArmyDataSnapshot restoredArmyData{};
    constexpr std::size_t kArmyWordsPerRecord =
        ArmyRouteState::RawWords{}.size();
    for (std::size_t armyIndex = 0;
         armyIndex < kNativeArmyDataRecordCount;
         ++armyIndex) {
        const std::size_t rowStart =
            armyRange.offset + armyIndex * kArmyWordsPerRecord;
        for (std::size_t wordIndex = 0;
             wordIndex < kArmyWordsPerRecord;
             ++wordIndex) {
            restoredArmyData[armyIndex][wordIndex] = words[rowStart + wordIndex];
        }
    }

    if (!staged.restoreNativeArmyDataSnapshot(restoredArmyData)) {
        result.status = GameSuspendRuntimeRestoreStatus::army_data_restore_failed;
        return result;
    }

    runtime = std::move(staged);
    result.armyDataRestored = true;
    result.status = GameSuspendRuntimeRestoreStatus::success;
    return result;
}

} // namespace hills_and_rivers::game
