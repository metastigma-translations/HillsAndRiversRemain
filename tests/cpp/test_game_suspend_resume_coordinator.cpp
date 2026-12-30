#include "../../core/engine/game_suspend_resume_coordinator.hpp"
#include <cassert>
#include <cstdint>
#include <vector>
using namespace hills_and_rivers;
namespace {
game::GameSuspendPayload makePayload(
    std::int32_t process, std::int32_t mapIndex = 9, bool textureRequest = false)
{
    std::vector<std::int32_t> words(game::kGameSuspendFixedWordCount, 0);
    words[2] = mapIndex;
    words[3] = process;
    words[37] = 90;
    // Outer payload camera auxiliary words 4127..4129:
    // Game+A644 scale, Game+A648 scroll X, Game+A64C scroll Y in hundredths.
    words[game::kGameSuspendCameraAuxOffset + 0u] = 150;
    words[game::kGameSuspendCameraAuxOffset + 1u] = 1234;
    words[game::kGameSuspendCameraAuxOffset + 2u] = -567;
    words[game::kGameSuspendCameraAuxOffset + 3u] = 0x12345678;
    words[game::kGameSuspendCameraAuxOffset + 4u] = 2;
    if (process == game::kGameSuspendResultProcess) {
        words.insert(words.end(), {7, 1, 0, 1});
    } else if (textureRequest) {
        words.insert(words.end(), {0, 2, 2, 1, 0});
    } else {
        words.insert(words.end(), {0, 0, 0});
    }
    const auto decoded = game::GameSuspendPayload::decode(words.data(), words.size());
    assert(decoded.has_value());
    return *decoded;
}
std::vector<std::uint8_t> encodeLittleEndianBytes(
    const game::GameSuspendPayload& payload)
{
    std::vector<std::uint8_t> bytes;
    bytes.reserve(payload.words().size() * sizeof(std::int32_t));
    for (const std::int32_t word : payload.words()) {
        const std::uint32_t bits = static_cast<std::uint32_t>(word);
        bytes.push_back(static_cast<std::uint8_t>(bits & 0xFFu));
        bytes.push_back(static_cast<std::uint8_t>((bits >> 8u) & 0xFFu));
        bytes.push_back(static_cast<std::uint8_t>((bits >> 16u) & 0xFFu));
        bytes.push_back(static_cast<std::uint8_t>((bits >> 24u) & 0xFFu));
    }
    return bytes;
}
engine::GameEngineRuntime makeRuntime(
    bool withScriptOwner = true,
    bool withMapBaseline = true)
{
    engine::GameEngineRuntime runtime(game::MapState{}, game::kNativeArmyDataRecordCount);
    if (withScriptOwner) {
        runtime.restoreNativeScriptEventSnapshot(script::ScriptEventRuntimeSnapshot{});
    }
    if (withMapBaseline) {
        // This import represents the completed map-load BASE_DATA owner. The
        // coordinator must retrieve this snapshot from MapRouteRuntime itself.
        const game::CompleteNativeBaseDataSnapshot mapLoadBaseData{};
        assert(runtime.mapRuntime().restoreNativeBaseDataSnapshot(mapLoadBaseData) ==
               game::NativeBaseDataSnapshotStatus::success);
    }
    return runtime;
}
bool testNonResultRestoreComposesOwnedState() {
    const auto payload = makePayload(9);
    auto runtime = makeRuntime();
    const auto prepared = engine::prepareGameSuspendResumeBeforeGameStart(runtime, payload);
    assert(prepared);
    assert(runtime.state().mapIndexA7E0 == 9);
    assert(runtime.state().processSelector == 9);
    assert(!runtime.state().turnCountA7F8.has_value());
    runtime.applyNativeGameStart(true);
    const auto restored = engine::restoreGameSuspendAfterGameStart(
        runtime, *prepared.plan);
    assert(restored && restored.worldTables);
    assert(restored.scriptStatus ==
           script::ScriptSubstitutionSuspendRestoreStatus::restored);
    assert(restored.eventTextStatus ==
           script::GameSuspendEventTextRestoreStatus::restored);
    assert(restored.overrideMapReplay.has_value());
    assert(restored.overrideMapReplay->sortedBaseUpdateStatus ==
           std::optional<game::SortedBaseDataUpdateStatus>{
               game::SortedBaseDataUpdateStatus::success});
    assert(runtime.state().resultTierHistoryA854[0] == 90);
    assert(restored.cameraAuxiliaryCaptured);
    assert((restored.cameraAuxiliaryRawWords ==
            std::array<std::int32_t, game::kGameSuspendCameraAuxWordCount>{
                {150, 1234, -567, 0x12345678, 2}}));
    assert(runtime.state().cameraScaleA644 == 1.5F);
    assert(runtime.state().mapViewPositionA648 == 12.34F);
    assert(runtime.state().mapViewPositionA64C == -5.67F);
    assert(!restored.resultProjection.has_value());
    return true;
}
bool testResultTailDoesNotRestoreEventTextOrOverrideMap() {
    const auto payload = makePayload(game::kGameSuspendResultProcess);
    auto runtime = makeRuntime();
    const auto prepared = engine::prepareGameSuspendResumeBeforeGameStart(runtime, payload);
    assert(prepared);
    runtime.applyNativeGameStart(true);
    const auto restored = engine::restoreGameSuspendAfterGameStart(
        runtime, *prepared.plan);
    assert(restored);
    assert(restored.resultProjection.has_value());
    assert(restored.resultProjection->preSuspendSaveValueC74 == 7);
    assert(runtime.state().cameraScaleA644 == 1.5F);
    assert(runtime.state().mapViewPositionA648 == 12.34F);
    assert(runtime.state().mapViewPositionA64C == -5.67F);
    assert(!restored.eventTextStatus.has_value());
    assert(!restored.overrideMapReplay.has_value());
    return true;
}
bool testUnboundTextureRequestDoesNotPublishPartialRestore() {
    const auto payload = makePayload(9, 5, true);
    auto runtime = makeRuntime();
    game::CompleteNativeBaseDataSnapshot baseBefore{};
    assert(runtime.mapRuntime().copyNativeBaseDataSnapshot(baseBefore));
    const auto prepared = engine::prepareGameSuspendResumeBeforeGameStart(runtime, payload);
    assert(prepared);
    runtime.applyNativeGameStart(true);
    const auto restored = engine::restoreGameSuspendAfterGameStart(
        runtime, *prepared.plan);
    assert(restored.status ==
           engine::GameSuspendResumeRestoreStatus::override_map_action_unavailable);
    game::CompleteNativeBaseDataSnapshot baseAfter{};
    assert(runtime.mapRuntime().copyNativeBaseDataSnapshot(baseAfter));
    assert(baseAfter == baseBefore);
    assert(runtime.mapRuntime().hasNativeBaseDataSnapshot());
    assert(!runtime.state().turnCountA7F8.has_value());
    assert(runtime.eventTextRuntime().recordCount() == 0);
    return true;
}
bool testMissingScriptOwnerFailsBeforePublishingWorld() {
    const auto payload = makePayload(9);
    auto runtime = makeRuntime(false);
    const auto prepared = engine::prepareGameSuspendResumeBeforeGameStart(runtime, payload);
    assert(prepared);
    runtime.applyNativeGameStart(true);
    const auto restored = engine::restoreGameSuspendAfterGameStart(
        runtime, *prepared.plan);
    assert(restored.status ==
           engine::GameSuspendResumeRestoreStatus::script_snapshot_unavailable);
    assert(runtime.mapRuntime().hasNativeBaseDataSnapshot());
    assert(runtime.eventTextRuntime().recordCount() == 0);
    return true;
}

bool testMissingMapLoadBaselineIsRejected() {
    const auto payload = makePayload(9);
    auto runtime = makeRuntime(true, false);
    const auto prepared = engine::prepareGameSuspendResumeBeforeGameStart(runtime, payload);
    assert(prepared);
    runtime.applyNativeGameStart(true);
    const auto restored = engine::restoreGameSuspendAfterGameStart(
        runtime, *prepared.plan);
    assert(restored.status ==
           engine::GameSuspendResumeRestoreStatus::map_baseline_unavailable);
    assert(!runtime.mapRuntime().hasNativeBaseDataSnapshot());
    assert(runtime.eventTextRuntime().recordCount() == 0);
    return true;
}
bool testMapSelectorDriftIsRejected() {
    const auto payload = makePayload(9);
    auto runtime = makeRuntime();
    const auto prepared = engine::prepareGameSuspendResumeBeforeGameStart(runtime, payload);
    assert(prepared);
    runtime.state().mapIndexA7E0 = 8;
    runtime.applyNativeGameStart(true);
    const auto restored = engine::restoreGameSuspendAfterGameStart(
        runtime, *prepared.plan);
    assert(restored.status ==
           engine::GameSuspendResumeRestoreStatus::resume_selector_mismatch);
    assert(runtime.mapRuntime().hasNativeBaseDataSnapshot());
    assert(runtime.eventTextRuntime().recordCount() == 0);
    return true;
}
bool testProcessSelectorDriftIsRejected() {
    const auto payload = makePayload(9);
    auto runtime = makeRuntime();
    const auto prepared = engine::prepareGameSuspendResumeBeforeGameStart(runtime, payload);
    assert(prepared);
    runtime.state().processSelector = 8;
    runtime.applyNativeGameStart(true);
    const auto restored = engine::restoreGameSuspendAfterGameStart(
        runtime, *prepared.plan);
    assert(restored.status ==
           engine::GameSuspendResumeRestoreStatus::resume_selector_mismatch);
    assert(runtime.mapRuntime().hasNativeBaseDataSnapshot());
    assert(runtime.eventTextRuntime().recordCount() == 0);
    return true;
}

bool testLittleEndianByteEntryPointUsesExistingCodec() {
    const auto payload = makePayload(9);
    const auto bytes = encodeLittleEndianBytes(payload);
    auto runtime = makeRuntime();
    const auto prepared = engine::prepareGameSuspendResumeBeforeGameStart(
        runtime, bytes.data(), bytes.size());
    assert(prepared);
    assert(prepared.payloadError == game::GameSuspendPayloadError::none);
    assert(prepared.plan->payload.words() == payload.words());
    assert(runtime.state().mapIndexA7E0 == 9);
    assert(runtime.state().processSelector == 9);
    runtime.applyNativeGameStart(true);
    const auto restored = engine::restoreGameSuspendAfterGameStart(
        runtime, *prepared.plan);
    assert(restored && restored.worldTables);
    assert(runtime.state().resultTierHistoryA854[0] == 90);
    assert(restored.overrideMapReplay.has_value());
    return true;
}
bool testMalformedByteEntryPointDoesNotMutateRuntime() {
    const std::array<std::uint8_t, 3> malformed{{0x01u, 0x02u, 0x03u}};
    auto runtime = makeRuntime();
    const auto mapIndexBefore = runtime.state().mapIndexA7E0;
    const auto processBefore = runtime.state().processSelector;
    const auto prepared = engine::prepareGameSuspendResumeBeforeGameStart(
        runtime, malformed.data(), malformed.size());
    assert(prepared.status ==
           engine::GameSuspendResumePrepareStatus::invalid_payload_bytes);
    assert(prepared.payloadError ==
           game::GameSuspendPayloadError::byte_count_not_word_aligned);
    assert(runtime.state().mapIndexA7E0 == mapIndexBefore);
    assert(runtime.state().processSelector == processBefore);
    return true;
}
bool testNullByteEntryPointReportsCodecError() {
    auto runtime = makeRuntime();
    const auto mapIndexBefore = runtime.state().mapIndexA7E0;
    const auto processBefore = runtime.state().processSelector;
    const auto prepared = engine::prepareGameSuspendResumeBeforeGameStart(
        runtime, static_cast<const std::uint8_t*>(nullptr), 0);
    assert(prepared.status ==
           engine::GameSuspendResumePrepareStatus::invalid_payload_bytes);
    assert(prepared.payloadError == game::GameSuspendPayloadError::null_source);
    assert(runtime.state().mapIndexA7E0 == mapIndexBefore);
    assert(runtime.state().processSelector == processBefore);
    return true;
}
} // namespace
int main() {
    const bool success =
        testNonResultRestoreComposesOwnedState() &&
        testResultTailDoesNotRestoreEventTextOrOverrideMap() &&
        testUnboundTextureRequestDoesNotPublishPartialRestore() &&
        testMissingScriptOwnerFailsBeforePublishingWorld() &&
        testMissingMapLoadBaselineIsRejected() &&
        testMapSelectorDriftIsRejected() &&
        testProcessSelectorDriftIsRejected() &&
        testLittleEndianByteEntryPointUsesExistingCodec() &&
        testMalformedByteEntryPointDoesNotMutateRuntime() &&
        testNullByteEntryPointReportsCodecError();
    if (success) {
        return 0;
    }
    return 1;
}
