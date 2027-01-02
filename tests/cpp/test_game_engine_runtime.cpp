#include "../../core/engine/game_engine_runtime.hpp"
#include "../../core/game/native_map_view_transform.hpp"
#include "../../core/script/script_event_predicates.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <optional>
#include <random>
#include <string>
#include <utility>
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

game::NativeArmyDataSnapshot emptyNativeArmySnapshot() {
    game::NativeArmyDataSnapshot snapshot{};
    const auto emptyRow = game::ArmyRouteState{}.rawWords();
    for (auto& row : snapshot) row = emptyRow;
    return snapshot;
}
game::CompleteNativeBaseDataSnapshot makeComputerInroadBaseDataSnapshot(
    std::uint32_t targetFlags = 0u,
    std::int32_t sourceSoldiers = 20,
    std::int32_t neutralSoldiers = 1,
    std::int32_t sourceDispatchPool = 100) {
    using namespace game::base_data_native_snapshot_detail;
    game::CompleteNativeBaseDataSnapshot snapshot{};
    for (auto& raw : snapshot) {
        writeSignedByte(raw, kTypeIndexOffset, -1);
        writeSignedByte(raw, kOwnerStateIndexOffset, -1);
        writeInt32LE(raw, kBattleAttackerStateOffset, -1);
        writeInt32LE(raw, kRawBattleWordOffset, 0);
        writeUInt32LE(raw, kItemDropGuardOffset, 0u);
        writeInt32LE(raw, kTurnEndCounterOffset, 0);
        writeInt32LE(raw, kCannonTargetOffset, -1);
        writeInt32LE(raw, kShieldDurationOffset, 0);
        writeInt32LE(raw, kMatrixColumnOffset, 0);
        writeInt32LE(raw, kMatrixRowOffset, 0);
        writeFloat32LE(raw, kWorldXOffset, 0.0F);
        writeFloat32LE(raw, kWorldYOffset, 0.0F);
        for (std::size_t slot = 0; slot < game::kBaseSoldierSlotCount; ++slot) {
            writeInt32LE(raw, kSoldierCountsOffset + slot * 4u, 0);
        }
        for (std::size_t direction = 0; direction < 4u; ++direction) {
            writeInt32LE(raw, kNeighborLinksOffset + direction * 4u, -1);
            writeInt32LE(raw, kPassabilityRulesOffset + direction * 4u, 0);
            writeUInt32LE(raw, kDirectionReservationMasksOffset + direction * 4u, 0u);
        }
        for (std::size_t drop = 0; drop < 3u; ++drop) {
            writeInt32LE(raw, kItemDropCodesOffset + drop * 4u, -1);
            writeInt32LE(raw, kItemDropThresholdsOffset + drop * 4u, 0);
        }
        for (std::size_t slot = 0; slot < game::kBaseDispatchSlotCount; ++slot) {
            writeInt32LE(raw, kDispatchPoolOffset + slot * 4u, 100);
            writeInt32LE(raw, kPendingSendOffset + slot * 4u, -1);
        }
    }

    auto& source = snapshot[0];
    writeSignedByte(source, kTypeIndexOffset, 1);
    writeSignedByte(source, kOwnerStateIndexOffset, 0);
    writeInt32LE(source, kBattleAttackerStateOffset, -1);
    writeInt32LE(source, kSoldierCountsOffset, sourceSoldiers);
    writeInt32LE(source, kNeighborLinksOffset, 1);
    writeInt32LE(source, kPassabilityRulesOffset, 0);
    writeInt32LE(source, kDispatchPoolOffset, sourceDispatchPool);

    auto& target = snapshot[1];
    writeSignedByte(target, kTypeIndexOffset, 1);
    writeSignedByte(target, kOwnerStateIndexOffset, -1);
    writeInt32LE(target, kBattleAttackerStateOffset, -1);
    writeInt32LE(target, kSoldierCountsOffset + 4u * 4u, neutralSoldiers);
    writeUInt32LE(target, kItemDropGuardOffset, targetFlags);
    return snapshot;
}

game::NativeStateDataSnapshot makeComputerInroadStateDataSnapshot() {
    using namespace game::state_data_native_snapshot_detail;
    game::NativeStateDataSnapshot snapshot{};
    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        writeInt32LE(snapshot[state], kTeamIndexOffset,
            static_cast<std::int32_t>(state));
        writeInt32LE(snapshot[state], kMainHeadBaseIndexOffset, -1);
        writeInt32LE(snapshot[state], kFieldHqBaseIndexOffset, -1);
        writeInt32LE(snapshot[state], kGeneralIndexOffset, 1);
        for (std::size_t counter = 0; counter < kEffectCounterCount; ++counter) {
            writeInt32LE(snapshot[state],
                kEffectCountersOffset + counter * 4u, 0);
        }
        for (std::size_t counter = 0; counter < kBaseTypeCounterCount; ++counter) {
            writeInt32LE(snapshot[state],
                kBaseTypeCountersOffset + counter * 4u, 0);
        }
    }
    return snapshot;
}

game::CompleteNativeBaseDataSnapshot makeComputerRetreatBaseDataSnapshot() {
    using namespace game::base_data_native_snapshot_detail;
    auto snapshot = makeComputerInroadBaseDataSnapshot(0u, 2, 1, 100);
    auto& source = snapshot[0];
    writeInt32LE(source, kBattleAttackerStateOffset, 1);
    writeInt32LE(source, kSoldierCountsOffset + sizeof(std::int32_t), 100);
    writeInt32LE(source, kNeighborLinksOffset + sizeof(std::int32_t), 2);
    writeInt32LE(source, kPassabilityRulesOffset + sizeof(std::int32_t), 0);

    auto& firstFriendly = snapshot[1];
    writeSignedByte(firstFriendly, kOwnerStateIndexOffset, 0);
    writeInt32LE(firstFriendly, kSoldierCountsOffset, 5);

    auto& secondFriendly = snapshot[2];
    writeSignedByte(secondFriendly, kTypeIndexOffset, 1);
    writeSignedByte(secondFriendly, kOwnerStateIndexOffset, 0);
    writeInt32LE(secondFriendly, kBattleAttackerStateOffset, -1);
    writeInt32LE(secondFriendly, kSoldierCountsOffset, 5);
    return snapshot;
}

game::NativeStateDataSnapshot makeComputerRetreatStateDataSnapshot() {
    auto snapshot = makeComputerInroadStateDataSnapshot();
    using namespace game::state_data_native_snapshot_detail;
    writeInt32LE(snapshot[0], kGeneralIndexOffset, 5);
    return snapshot;
}



game::CompleteNativeBaseDataSnapshot makeScriptSubstituteBaseDataSnapshot(
    std::size_t selectedBaseIndex = 7u) {
    game::CompleteNativeBaseDataSnapshot snapshot{};
    for (auto& record : snapshot) {
        game::base_data_native_snapshot_detail::writeSignedByte(record, 0x00, -1);
        game::base_data_native_snapshot_detail::writeSignedByte(record, 0x04, -1);
        for (std::size_t direction = 0; direction < 4; ++direction) {
            game::base_data_native_snapshot_detail::writeUInt32LE(
                record, 0x34u + direction * 4u, 0xFFFFFFFFu);
            game::base_data_native_snapshot_detail::writeUInt32LE(
                record, 0x44u + direction * 4u, 0);
        }
        for (std::size_t drop = 0; drop < 3; ++drop) {
            game::base_data_native_snapshot_detail::writeUInt32LE(
                record, 0x64u + drop * 4u, 0);
            game::base_data_native_snapshot_detail::writeUInt32LE(
                record, 0x70u + drop * 4u, 0);
        }
    }

    auto& selected = snapshot[selectedBaseIndex];
    game::base_data_native_snapshot_detail::writeSignedByte(selected, 0x00, 3);
    game::base_data_native_snapshot_detail::writeSignedByte(selected, 0x04, 2);
    for (std::size_t slot = 0; slot < 5; ++slot) {
        game::base_data_native_snapshot_detail::writeUInt32LE(
            selected, 0x08u + slot * 4u,
            static_cast<std::uint32_t>((slot + 1u) * 10u));
    }
    return snapshot;
}

game::CompleteNativeBaseDataSnapshot makeNativeItemDropBaseDataSnapshot(
    std::int32_t attackerState,
    const std::array<std::uint8_t, 3>& thresholds,
    const std::array<std::int32_t, 3>& rewardCodes,
    std::uint32_t initialGuard = 0u,
    std::size_t selectedBaseIndex = 7u) {
    auto snapshot = makeScriptSubstituteBaseDataSnapshot(selectedBaseIndex);
    auto& base = snapshot[selectedBaseIndex];
    game::base_data_native_snapshot_detail::writeInt32LE(
        base, game::base_data_native_snapshot_detail::kBattleAttackerStateOffset,
        attackerState);
    game::base_data_native_snapshot_detail::writeUInt32LE(
        base, game::base_data_native_snapshot_detail::kItemDropGuardOffset,
        initialGuard);
    for (std::size_t tier = 0; tier < 3; ++tier) {
        game::base_data_native_snapshot_detail::writeInt32LE(
            base, game::base_data_native_snapshot_detail::kItemDropCodesOffset +
                tier * sizeof(std::int32_t),
            rewardCodes[tier]);
        game::base_data_native_snapshot_detail::writeInt32LE(
            base, game::base_data_native_snapshot_detail::kItemDropThresholdsOffset +
                tier * sizeof(std::int32_t),
            thresholds[tier]);
    }
    return snapshot;
}

game::NativeStateDataSnapshot makeScriptSubstituteStateDataSnapshot();

game::NativeStateDataSnapshot makeNativeItemDropStateDataSnapshot(
    const game::StateDataItemInventorySnapshot& inventories) {
    auto snapshot = makeScriptSubstituteStateDataSnapshot();
    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        for (std::size_t slot = 0; slot < game::kItemInventorySlotCount; ++slot) {
            game::state_data_native_snapshot_detail::writeInt32LE(
                snapshot[state],
                game::state_data_native_snapshot_detail::kItemInventorySlotsOffset +
                    slot * sizeof(std::int32_t),
                inventories[state][slot]);
        }
    }
    return snapshot;
}

game::NativeStateDataSnapshot makeScriptSubstituteStateDataSnapshot() {
    game::NativeStateDataSnapshot snapshot{};
    for (auto& state : snapshot) {
        game::state_data_native_snapshot_detail::writeUInt32LE(
            state, game::state_data_native_snapshot_detail::kTeamIndexOffset, 1u);
    }
    return snapshot;
}

game::NativeArmyDataSnapshot makeScriptSubstituteArmyDataSnapshot() {
    auto snapshot = emptyNativeArmySnapshot();
    snapshot[5][0] = 2;
    snapshot[5][2] = 20;
    return snapshot;
}

game::NativeMapWorldSnapshot makeEngineExpressionSelector3WorldSnapshot() {
    using namespace game::base_data_native_snapshot_detail;
    using namespace game::state_data_native_snapshot_detail;

    game::NativeMapWorldSnapshot snapshot{};
    for (auto& raw : snapshot.baseData) {
        writeSignedByte(raw, kTypeIndexOffset, -1);
        writeSignedByte(raw, kOwnerStateIndexOffset, -1);
        writeInt32LE(raw, kBattleAttackerStateOffset, -1);
        writeInt32LE(raw, kRawBattleWordOffset, 0);
        for (std::size_t slot = 0; slot < game::kBaseSoldierSlotCount; ++slot) {
            writeInt32LE(
                raw, kSoldierCountsOffset + slot * sizeof(std::int32_t), 0);
        }
        for (std::size_t direction = 0;
             direction < game::kDirectionReservationCount; ++direction) {
            writeInt32LE(
                raw, kNeighborLinksOffset + direction * sizeof(std::int32_t), -1);
            writeUInt32LE(
                raw,
                kDirectionReservationMasksOffset
                    + direction * sizeof(std::uint32_t),
                0u);
        }
        for (std::size_t slot = 0; slot < game::kBaseDispatchSlotCount; ++slot) {
            writeInt32LE(
                raw, kDispatchPoolOffset + slot * sizeof(std::int32_t), 100);
            writeInt32LE(
                raw, kPendingSendOffset + slot * sizeof(std::int32_t), 77);
        }
    }

    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        writeInt32LE(
            snapshot.stateData[state], kTeamIndexOffset,
            static_cast<std::int32_t>(state));
        writeInt32LE(snapshot.stateData[state], kEffectCountersOffset, 0);
    }

    const auto emptyArmy = game::ArmyRouteState{}.rawWords();
    for (auto& row : snapshot.armyData) row = emptyArmy;

    auto& target = snapshot.baseData[20];
    writeSignedByte(target, kTypeIndexOffset, 1);
    writeSignedByte(target, kOwnerStateIndexOffset, 1);
    writeInt32LE(target, kBattleAttackerStateOffset, -1);
    writeInt32LE(
        target, kSoldierCountsOffset + 2u * sizeof(std::int32_t), 33);
    writeInt32LE(
        target, kDispatchPoolOffset + 2u * sizeof(std::int32_t), 90);

    auto& secondTarget = snapshot.baseData[21];
    writeSignedByte(secondTarget, kTypeIndexOffset, 1);
    writeSignedByte(secondTarget, kOwnerStateIndexOffset, 2);
    writeInt32LE(secondTarget, kBattleAttackerStateOffset, -1);
    writeInt32LE(
        secondTarget, kSoldierCountsOffset + 3u * sizeof(std::int32_t), 24);
    writeInt32LE(
        secondTarget, kDispatchPoolOffset + 3u * sizeof(std::int32_t), 80);
    return snapshot;
}

struct RecordingHost final : engine::GameEngineHost {
    mutable std::vector<std::string> calls;
    bool dialogActive{false};
    bool scriptRunning{false};
    std::size_t itemEffectPresentationUpdates{0u};

    void updateFlagAnimation() override { calls.push_back("flags"); }
    void updateNativeItemEffectPresentation() override {
        ++itemEffectPresentationUpdates;
    }
    bool updateDialog() override {
        calls.push_back("dialog");
        return dialogActive;
    }
    void loadMapTexture() override { calls.push_back("texture"); }
    void updateStartAnimation() override { calls.push_back("start"); }
    void eventCtrl() override { calls.push_back("event"); }
    bool scriptIsRunning() const override {
        calls.push_back("script");
        return scriptRunning;
    }
    void drawCurrentScene() override { calls.push_back("draw"); }
};

template <typename Host>
bool callsAre(const Host& host, std::initializer_list<const char*> expected) {
    if (host.calls.size() != expected.size()) return false;
    std::size_t index = 0;
    for (const char* item : expected) {
        if (host.calls[index++] != item) return false;
    }
    return true;
}

bool testTextureGateUsesStrictGreaterThanFifteenAndStillDraws() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingHost host;
    if (!expect(runtime.state().gameUpdateCounterA690 == 0,
                "Game constructor initializes native update counter +0xA690 to zero")) {
        return false;
    }
    runtime.state().gameSceneGateValue = 15;

    const auto frame = runtime.runFrame(host);
    if (!expect(frame.update.disposition ==
                    engine::SceneUpdateDisposition::texture_loading
                && runtime.state().gameUpdateCounterA690 == 1,
                "Game +0xA690 advances before the first texture-loading gate")) {
        return false;
    }
    const bool frameDrawOrder =
        frame.drawCalled && callsAre(host, {"texture", "draw"});
    host.calls.clear();
    runtime.state().gameUpdateCounterA690 = 2147483644;
    const auto rollover = runtime.update(host);
    return expect(rollover.disposition ==
                      engine::SceneUpdateDisposition::texture_loading
                  && runtime.state().gameUpdateCounterA690 == 0,
                  "Game +0xA690 resets to zero when its increment exceeds 2147483644")
        && expect(frameDrawOrder,
                  "manager draw follows the texture-loading update");
}

bool testNativeItemEffectPresentationTicksOncePerGameUpdate() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingHost host;

    runtime.state().gameSceneGateValue = 15;
    const auto textureGate = runtime.update(host);
    if (!expect(textureGate.disposition ==
                    engine::SceneUpdateDisposition::texture_loading &&
                host.itemEffectPresentationUpdates == 0u,
                "texture-loading Game::update does not enter the GameScene ItemEffect owner")) {
        return false;
    }

    runtime.state().gameSceneGateValue = 16;
    host.dialogActive = true;
    const auto dialogBlocked = runtime.update(host);
    if (!expect(dialogBlocked.disposition ==
                    engine::SceneUpdateDisposition::dialog_blocked &&
                host.itemEffectPresentationUpdates == 1u,
                "native ItemEffect advances before the dialog early return")) {
        return false;
    }

    host.dialogActive = false;
    if (!runtime.registerProcessHandler(
            0, [](engine::GameEngineRuntime&, engine::GameEngineHost&) {
                return engine::ProcessHandlerStatus::completed;
            })) {
        return false;
    }
    const auto normal = runtime.update(host);
    return expect(normal.disposition ==
                      engine::SceneUpdateDisposition::process_completed &&
                  host.itemEffectPresentationUpdates == 2u,
                  "one native ItemEffect update occurs on every admitted Game::update");
}

bool testNormalGameSceneOrderAndRegisteredHandler() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingHost host;
    if (!expect(runtime.setProcessSelector(9) ==
                    engine::ProcessSelectorStatus::success,
                "process 9 can be selected")) return false;

    const bool registered = runtime.registerProcessHandler(
        9, [&host](engine::GameEngineRuntime&, engine::GameEngineHost&) {
            host.calls.push_back("process9");
            return engine::ProcessHandlerStatus::completed;
        });
    if (!expect(registered, "a concrete process handler registers")) return false;

    const auto frame = runtime.runFrame(host);
    return expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::process_completed
                      && frame.update.processSelector == 9,
                  "process 9 handler runs and reports completion")
        && expect(callsAre(host, {"flags", "dialog", "event", "script",
                                  "process9", "draw"}),
                  "native flag/dialog/EventCtrl/isRun/process/draw order is retained");
}

bool testDialogBlocksExceptModeFive() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingHost host;
    host.dialogActive = true;
    runtime.state().dialogExceptionValue = 0;

    const auto blocked = runtime.runFrame(host);
    if (!expect(blocked.update.disposition ==
                    engine::SceneUpdateDisposition::dialog_blocked
                    && callsAre(host, {"flags", "dialog", "draw"}),
                "an active dialog blocks the process switch except mode five")) {
        return false;
    }

    host.calls.clear();
    runtime.state().dialogExceptionValue = 5;
    const bool registered = runtime.registerProcessHandler(
        0, [&host](engine::GameEngineRuntime&, engine::GameEngineHost&) {
            host.calls.push_back("process0");
            return engine::ProcessHandlerStatus::completed;
        });
    if (!expect(registered, "process 0 handler registers for the dialog exception")) {
        return false;
    }
    const auto allowed = runtime.runFrame(host);
    return expect(allowed.update.disposition ==
                      engine::SceneUpdateDisposition::process_completed,
                  "dialog return is bypassed when the native exception selector is five")
        && expect(callsAre(host, {"flags", "dialog", "event", "script",
                                  "process0", "draw"}),
                  "mode-five dialog path continues through EventCtrl and dispatch");
}

bool testProcessEightBypassesEventControllerAndScriptGate() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingHost host;
    host.scriptRunning = true;
    const auto selector = runtime.setProcessSelector(8);
    if (!expect(selector == engine::ProcessSelectorStatus::success,
                "process 8 selector is accepted")) return false;

    const auto frame = runtime.runFrame(host);
    return expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::start_animation,
                  "process 8 runs its special start-animation path")
        && expect(callsAre(host, {"flags", "dialog", "start", "draw"}),
                  "process 8 bypasses EventCtrl and the script-running check");
}

bool testActiveScriptBlocksOrdinaryProcessAfterEventCtrl() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingHost host;
    host.scriptRunning = true;
    const auto selector = runtime.setProcessSelector(9);
    const bool registered = runtime.registerProcessHandler(
        9, [&host](engine::GameEngineRuntime&, engine::GameEngineHost&) {
            host.calls.push_back("process9");
            return engine::ProcessHandlerStatus::completed;
        });
    if (!expect(selector == engine::ProcessSelectorStatus::success && registered,
                "process 9 selection and registration succeed")) return false;

    const auto frame = runtime.runFrame(host);
    return expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::script_blocked,
                  "an active script blocks process 9")
        && expect(callsAre(host, {"flags", "dialog", "event", "script", "draw"}),
                  "EventCtrl and isRun happen before the process-9 pause");
}

bool testProcessTwentyRunsWhileScriptIsActive() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingHost host;
    host.scriptRunning = true;
    const auto selector = runtime.setProcessSelector(20);
    const bool registered = runtime.registerProcessHandler(
        20, [&host](engine::GameEngineRuntime&, engine::GameEngineHost&) {
            host.calls.push_back("process20");
            return engine::ProcessHandlerStatus::yielded;
        });
    if (!expect(selector == engine::ProcessSelectorStatus::success && registered,
                "process 20 selection and registration succeed")) return false;

    const auto frame = runtime.runFrame(host);
    return expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::process_yielded
                      && frame.update.handlerStatus ==
                         engine::ProcessHandlerStatus::yielded,
                  "process 20 remains dispatchable while a script is running")
        && expect(callsAre(host, {"flags", "dialog", "event", "script",
                                  "process20", "draw"}),
                  "the process-20 exception retains the ordinary dispatch order");
}

bool testSetterAcceptsTwentyThreeButSwitchDoesNotDispatchIt() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingHost host;
    const auto set = runtime.setProcessSelector(23);
    const auto registered = runtime.registerProcessHandler(
        23, [](engine::GameEngineRuntime&, engine::GameEngineHost&) {
            return engine::ProcessHandlerStatus::completed;
        });
    const auto frame = runtime.runFrame(host);

    return expect(set == engine::ProcessSelectorStatus::success,
                  "native setProcess upper bound includes value 23")
        && expect(!registered,
                  "the GameScene dispatch table has no registerable process 23")
        && expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::invalid_process_selector
                      && frame.update.processSelector == 23,
                  "process 23 is reported as outside the 0..22 switch")
        && expect(callsAre(host, {"flags", "dialog", "event", "script", "draw"}),
                  "the invalid switch value is reached only after native pre-dispatch guards");
}

bool testMissingProcessHandlerIsNotReportedAsSuccess() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingHost host;
    const auto selector = runtime.setProcessSelector(1);
    if (!expect(selector == engine::ProcessSelectorStatus::success,
                "process 1 selector is accepted")) return false;

    const auto frame = runtime.runFrame(host);
    return expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::process_handler_missing
                      && frame.update.handlerStatus ==
                         engine::ProcessHandlerStatus::not_called,
                  "unimplemented process 1 is explicitly reported as missing")
        && expect(callsAre(host, {"flags", "dialog", "event", "script", "draw"}),
                  "a missing process handler does not fabricate game behavior");
}

bool testProcessHandlerUsesEngineOwnedMapRuntime() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingHost host;
    const auto selector = runtime.setProcessSelector(9);
    const bool registered = runtime.registerProcessHandler(
        9, [](engine::GameEngineRuntime& active, engine::GameEngineHost&) {
            return active.mapRuntime().setBaseSoldierSlot(7, 2, 41)
                       ? engine::ProcessHandlerStatus::completed
                       : engine::ProcessHandlerStatus::failed;
        });
    if (!expect(selector == engine::ProcessSelectorStatus::success && registered,
                "process 9 handler registers against the engine runtime")) return false;

    const auto frame = runtime.runFrame(host);
    return expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::process_completed,
                  "a process handler can execute against the engine's live map runtime")
        && expect(runtime.mapRuntime().baseSoldierSlot(7, 2) ==
                      std::optional<std::int32_t>{41},
                  "the engine owns the same MapRouteRuntime mutated by its process handler");
}


struct RecordingGamePlayPostLavaHost final : engine::GamePlayPostLavaHost {
    mutable std::vector<std::string> calls;
    bool pendingEffects{false};

    void updateLavaAnimation() override { calls.push_back("lava"); }
    void updateBombAnimation() override { calls.push_back("bomb-animation"); }
    bool bombAnimationHasPendingEffects() const override {
        calls.push_back("bomb-list");
        return pendingEffects;
    }
    void updateWarInfo() override { calls.push_back("war-info"); }
};

bool postLavaCallsAre(
    const RecordingGamePlayPostLavaHost& host,
    std::initializer_list<const char*> expected)
{
    if (host.calls.size() != expected.size()) return false;
    std::size_t index = 0;
    for (const char* item : expected) {
        if (host.calls[index++] != item) return false;
    }
    return true;
}

bool configurePostLavaBombFixture(engine::GameEngineRuntime& runtime) {
    constexpr std::int32_t baseIndex = 17;
    constexpr std::int32_t soldiers[5] = {8, 6, 6, 6, 3};
    for (std::int32_t slot = 0; slot < 5; ++slot) {
        if (!runtime.mapRuntime().setBaseSoldierSlot(
                baseIndex, slot, soldiers[slot])
            || !runtime.mapRuntime().setBaseDispatchPool(
                baseIndex, slot, 80 + slot * 10)) {
            return false;
        }
    }

    if (!runtime.mapRuntime().stateDataRuntime()
             .setBombTargetVariantAndDuration(0, baseIndex, 0, -1)) {
        return false;
    }

    runtime.bombItemRuntimeState().restoreRawFields({
        static_cast<std::uint8_t>(1),
        std::array<std::int32_t, 2>{{10, 20}},
        -1
    });
    runtime.sallyModeRuntimeState().restoreRawFields({
        -1, static_cast<std::uint8_t>(0), 0, -1, -1
    });
    return true;
}

bool testPostLavaBombStageSkipsAnimationWhenFlagIsInactive() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.bombItemRuntimeState().restoreRawFields({
        static_cast<std::uint8_t>(0),
        std::array<std::int32_t, 2>{{10, 20}},
        -1
    });
    RecordingGamePlayPostLavaHost host;
    host.pendingEffects = true;

    const auto result = runtime.runGamePlayPostLavaStage(host);
    return expect(result.status == game::BombItemUpdateStatus::not_active,
                  "zero Game +0xA806 skips BombAnimation update and resolution")
        && expect(postLavaCallsAre(host, {"lava", "war-info"}),
                  "updateLavaAnimation and WarInfo retain order around the inactive Bomb method");
}

bool testPostLavaBombStageKeepsAnimationListGateAndWarInfoOrder() {
    game::MapState map{};
    map.bases[17].baseTypeIndex = 1;
    map.bases[17].ownerStateIndex = 0;
    engine::GameEngineRuntime runtime(std::move(map), 0);
    if (!expect(configurePostLavaBombFixture(runtime),
                "post-lava Bomb fixture must initialize soldiers, pools and raw globals")) {
        return false;
    }
    RecordingGamePlayPostLavaHost host;
    host.pendingEffects = false;

    const auto result = runtime.runGamePlayPostLavaStage(host);
    return expect(result.status == game::BombItemUpdateStatus::animation_not_ready,
                  "an empty animation list preserves the native early return")
        && expect(postLavaCallsAre(host,
                                  {"lava", "bomb-animation", "bomb-list", "war-info"}),
                  "BombAnimation update/list checks happen between Lava and WarInfo")
        && expect(runtime.bombItemRuntimeState().rawFields().animationFlag ==
                       std::optional<std::uint8_t>{1}
                      && runtime.mapRuntime().stateDataRuntime().bombTargetBaseIndex(0) ==
                         std::optional<std::int32_t>{17},
                  "empty queue retains +0xA806 and the pending STATE_DATA target");
}

bool testPostLavaBombStageResolvesBeforeWarInfoWhenAnimationIsReady() {
    game::MapState map{};
    map.bases[17].baseTypeIndex = 1;
    map.bases[17].ownerStateIndex = 0;
    engine::GameEngineRuntime runtime(std::move(map), 0);
    if (!expect(configurePostLavaBombFixture(runtime),
                "ready post-lava Bomb fixture must initialize all five physical slots")) {
        return false;
    }
    RecordingGamePlayPostLavaHost host;
    host.pendingEffects = true;

    const auto result = runtime.runGamePlayPostLavaStage(host);
    return expect(result.status == game::BombItemUpdateStatus::success
                      && result.processedBombCount == 1
                      && result.slotUpdates.size() == 5,
                  "ready Bomb animation commits one four-state scan with five slot updates")
        && expect(postLavaCallsAre(host,
                                  {"lava", "bomb-animation", "bomb-list", "war-info"}),
                  "Bomb resolution completes before the following WarInfo update")
        && expect(runtime.mapRuntime().baseSoldierSlot(17, 0) ==
                       std::optional<std::int32_t>{4}
                      && runtime.mapRuntime().baseSoldierSlot(17, 1) ==
                         std::optional<std::int32_t>{2}
                      && runtime.mapRuntime().baseSoldierSlot(17, 4) ==
                         std::optional<std::int32_t>{-1}
                      && runtime.mapRuntime().stateDataRuntime().bombTargetBaseIndex(0) ==
                         std::optional<std::int32_t>{-1}
                      && runtime.mapRuntime().stateDataRuntime().bombDurationSlot7(0) ==
                         std::optional<std::int32_t>{0}
                      && runtime.bombItemRuntimeState().rawFields().animationFlag ==
                         std::optional<std::uint8_t>{0},
                  "native ordered troop changes and final Bomb flag/STATE_DATA clears are committed");
}

bool testPostLavaBombStageRunsWarInfoWhenAnimationFlagIsUnknown() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingGamePlayPostLavaHost host;

    const auto result = runtime.runGamePlayPostLavaStage(host);
    return expect(result.status ==
                      game::BombItemUpdateStatus::unknown_animation_flag,
                  "unknown raw animation flag is reported rather than assumed inactive")
        && expect(postLavaCallsAre(host, {"lava", "war-info"}),
                  "the following WarInfo update remains ordered even for unknown portable input");
}

struct RecordingLogicalTurnEndHost final : game::LogicalTurnEndHost {
    std::vector<std::string> calls;
    std::array<game::BombAnimationPositionRequest,game::kStateCount> positions{};
    std::size_t positionCount{0};

    void playSoundEffect(std::int32_t effectIndex) override {
        calls.push_back("sound-" + std::to_string(effectIndex));
    }
    void eventCheck(
        std::int32_t eventType,
        std::int32_t selector,
        std::int32_t argument3,
        std::int32_t argument4) override {
        calls.push_back("event-" + std::to_string(eventType) + "-"
                        + std::to_string(selector) + "-"
                        + std::to_string(argument3) + "-"
                        + std::to_string(argument4));
    }
    void ensureBombAnimationTextureLoaded() override {
        calls.push_back("bomb-texture");
    }
    void setBombAnimationPositions(
        const std::array<game::BombAnimationPositionRequest,game::kStateCount>& value,
        std::size_t count) override {
        positions = value;
        positionCount = count;
        calls.push_back("bomb-positions-" + std::to_string(count));
    }
    void playBombAnimation() override {
        calls.push_back("bomb-play");
    }
    void turnEndBombard(game::MapRouteRuntime&) override {
        calls.push_back("bombard");
    }
    void popupSetIn(
        std::int32_t popupType,
        std::int32_t baseIndex,
        std::int32_t stateIndex) override {
        calls.push_back("popup-" + std::to_string(popupType) + "-"
                        + std::to_string(baseIndex) + "-"
                        + std::to_string(stateIndex));
    }
};

bool testLogicalTurnEndComposesEntryEnteredStateBombAnimationAndSpecialBases() {
    game::MapState map{};
    map.stateDataSeeds[0].initialHeadBaseIndex = 0;
    map.bases[0].baseTypeIndex = 0;
    map.bases[0].ownerStateIndex = 0;
    map.bases[1].baseTypeIndex = 0;
    map.bases[1].ownerStateIndex = 0;
    map.bases[11].baseTypeIndex = 5;
    map.bases[11].ownerStateIndex = 0;
    map.bases[23].baseTypeIndex = 6;
    map.bases[23].ownerStateIndex = 0;

    engine::GameEngineRuntime runtime(
        std::move(map), game::kNativeArmyDataRecordCount);
    const auto armySnapshot = emptyNativeArmySnapshot();
    if (!expect(runtime.mapRuntime().restoreNativeArmyDataSnapshot(armySnapshot)
                    && runtime.mapRuntime().setBaseSoldierSlot(0, 0, 10)
                    && runtime.mapRuntime().setBaseDispatchPool(0, 0, 40)
                    && runtime.mapRuntime().setBaseSoldierSlot(1, 0, 5)
                    && runtime.mapRuntime().setBaseDispatchPool(1, 0, 30)
                    && runtime.mapRuntime().setBaseTurnEndCounter24(11, 4)
                    && runtime.mapRuntime().setBaseTurnEndCounter24(23, 2)
                    && runtime.mapRuntime().stateDataRuntime()
                           .setBombTargetAndDuration(0, 23, 1)
                    && runtime.mapRuntime().stateDataRuntime()
                           .setFieldHqTargetAndDuration(0, 1, 1),
                "logical turnEnd fixture installs full Army, HQs, Bomb/Field-HQ timers and special-base counters")) {
        return false;
    }
    runtime.bombItemRuntimeState().restoreRawFields({
        static_cast<std::uint8_t>(0),
        std::array<std::int32_t,2>{{0,0}},
        -1
    });
    runtime.sallyModeRuntimeState().restoreRawFields({
        -1, static_cast<std::uint8_t>(0), 0, -1, -1
    });
    runtime.state().turnCountA7F8 = 7;
    runtime.state().stateLoopGateA850 = -1;
    runtime.state().enteredStateMaskA7EC = std::uint32_t{1};
    runtime.state().dialogExceptionValue = 0;

    RecordingLogicalTurnEndHost host;
    const auto result = runtime.runLogicalTurnEnd(
        battle::NativeBattleSlice::armv6, host);

    const auto* fort = runtime.mapRuntime().baseRuntime().base(11);
    const auto* goldMine = runtime.mapRuntime().baseRuntime().base(23);
    const auto bombFields = runtime.bombItemRuntimeState().rawFields();
    return expect(result.status == game::LogicalTurnEndStatus::success
                      && result.turnCountBefore == 7
                      && result.turnCountAfter == 8
                      && runtime.state().turnCountA7F8 == std::optional<std::int32_t>{8},
                  "engine-owned Game +0xA7F8 increments exactly once after entry EventCheck")
        && expect(result.enteredStatePass.enteredStateLoop
                      && result.enteredStatePass.bombAnimationPositionCount == 1
                      && result.enteredStatePass.primaryHqApplied[0]
                      && result.enteredStatePass.fieldHqApplied[0]
                      && runtime.mapRuntime().stateDataRuntime()
                             .bombDurationSlot7(0) == std::optional<std::int32_t>{-1}
                      && runtime.mapRuntime().stateDataRuntime()
                             .fieldHqDurationSlot8(0) == std::optional<std::int32_t>{0}
                      && runtime.mapRuntime().stateDataRuntime()
                             .fieldHqBaseIndex(0) == std::optional<std::int32_t>{-1},
                  "entered-state pass expires Bomb and applies final Field-HQ reinforcement before clearing")
        && expect(result.bombAnimationStarted
                      && bombFields.animationFlag == std::optional<std::uint8_t>{1}
                      && host.positionCount == 1
                      && host.positions[0].targetBaseIndex == 23
                      && host.positions[0].position.worldX84 == 720.0F
                      && host.positions[0].position.worldY88 == 448.0F,
                  "nonempty Bomb target vector is handed to BombAnimation before setting Game +0xA806")
        && expect(host.calls == std::vector<std::string>{
                      "sound-3", "event-4-1-0-0", "bomb-texture",
                      "bomb-positions-1", "bomb-play", "bombard",
                      "popup-1--1--1", "sound-15"},
                  "native order is SE3/EventCheck/increment, BombAnimation, Bombard, Fort popup+SE15, then Gold Mine")
        && expect(fort != nullptr && fort->baseTypeIndex == 1
                      && fort->turnEndCounter24 == std::optional<std::int32_t>{5}
                      && result.fortPhase.fortTransformCount == 1
                      && result.goldMinePhase.goldMineTransformCount == 1,
                  "Fort conversion completes before its PopupSetIn/sound callback and Gold Mine")
        && expect(goldMine != nullptr && goldMine->baseTypeIndex == 7
                      && goldMine->turnEndCounter24 == std::optional<std::int32_t>{3},
                  "Gold Mine transforms in the final unconditional phase")
        && expect(runtime.mapRuntime().baseSoldierSlot(0, 0) >
                         std::optional<std::int32_t>{10}
                      && runtime.mapRuntime().baseSoldierSlot(1, 0) >
                         std::optional<std::int32_t>{5},
                  "same entered-state reinforcement amount reaches primary and Field HQ");
}

bool testLogicalTurnEndRunsBombardAndSpecialBasesWhenStateGateIsClosed() {
    game::MapState map{};
    map.bases[11].baseTypeIndex = 5;
    map.bases[11].ownerStateIndex = 0;
    map.bases[23].baseTypeIndex = 6;
    map.bases[23].ownerStateIndex = 0;
    engine::GameEngineRuntime runtime(std::move(map), 0);
    if (!expect(runtime.mapRuntime().setBaseTurnEndCounter24(11, 4)
                    && runtime.mapRuntime().setBaseTurnEndCounter24(23, 2),
                "closed-gate fixture restores special-base counters")) return false;
    runtime.state().turnCountA7F8 = -3;
    runtime.state().stateLoopGateA850 = 0;
    runtime.state().enteredStateMaskA7EC = std::uint32_t{1};
    runtime.state().dialogExceptionValue = 0;

    RecordingLogicalTurnEndHost host;
    const auto result = runtime.runLogicalTurnEnd(
        battle::NativeBattleSlice::armv7, host);
    const auto* fort = runtime.mapRuntime().baseRuntime().base(11);
    const auto* goldMine = runtime.mapRuntime().baseRuntime().base(23);

    return expect(result.status == game::LogicalTurnEndStatus::success
                      && !result.enteredStatePass.enteredStateLoop
                      && !result.bombAnimationStarted
                      && result.turnCountBefore == -3
                      && result.turnCountAfter == -2
                      && runtime.state().turnCountA7F8 == std::optional<std::int32_t>{-2},
                  "A850 closed skips entered-state effects but engine-owned A7F8 still increments")
        && expect(host.calls == std::vector<std::string>{
                      "sound-3", "event-4-1-0-0", "bombard",
                      "popup-1--1--1", "sound-15"},
                  "entry sound/EventCheck and unconditional Bombard/Fort callbacks still execute")
        && expect(fort != nullptr && fort->baseTypeIndex == 1
                      && goldMine != nullptr && goldMine->baseTypeIndex == 7,
                  "closed state gate does not suppress Fort or Gold Mine processors");
}

bool testLogicalTurnEndRejectsIncompleteArmyBeforeAnyEntryCallback() {
    game::MapState map{};
    map.stateDataSeeds[0].initialHeadBaseIndex = 0;
    map.bases[0].baseTypeIndex = 0;
    map.bases[0].ownerStateIndex = 0;
    engine::GameEngineRuntime runtime(std::move(map), 30);
    runtime.state().turnCountA7F8 = 21;
    runtime.state().stateLoopGateA850 = -1;
    runtime.state().enteredStateMaskA7EC = std::uint32_t{1};
    runtime.state().dialogExceptionValue = 0;
    RecordingLogicalTurnEndHost host;

    const auto result = runtime.runLogicalTurnEnd(
        battle::NativeBattleSlice::armv6, host);
    return expect(result.status == game::LogicalTurnEndStatus::entered_state_pass_failed
                      && result.enteredStatePass.status ==
                         game::TurnEndReinforcementPassStatus::incomplete_army_snapshot
                      && result.enteredStatePass.failedArmySlot ==
                         std::optional<std::size_t>{0},
                  "primary-HQ AddSoldier rejects an unknown owned Army table")
        && expect(runtime.state().turnCountA7F8 == std::optional<std::int32_t>{21}
                      && host.calls.empty()
                      && runtime.mapRuntime().baseSoldierSlot(0, 0) ==
                         std::optional<std::int32_t>{0},
                  "failed entered-state preflight performs no entry callbacks, counter increment or soldier write");
}

struct RecordingEngineTurnEndHost final : game::TurnEndFuncHost {
    std::vector<std::string> calls;
    [[nodiscard]] bool executeLogicalTurnEnd() override {
        calls.push_back("turn-end");
        return true;
    }
    void writeScriptTimerValue(std::int32_t value) override {
        calls.push_back("script-value-" + std::to_string(value));
    }
    void eventCheckTimerTypeFive() override { calls.push_back("event-check-5"); }
    void sendTurnEnd() override { calls.push_back("send-turn-end"); }
};

bool testEngineOwnsAndRunsTurnEndFuncOnItsMapRuntime() {
    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    runtime.state().dialogExceptionValue = 0;
    runtime.turnEndCountdownRuntime().restoreSuspendValue(1);
    auto armySnapshot = emptyNativeArmySnapshot();
    armySnapshot[0] = game::ArmyRouteState::RawWords{{
        0, -1, 17, 0, 0, 1, 0, 20, 100, 8, -1, -1, 0, 0
    }};
    if (!expect(runtime.mapRuntime().restoreNativeArmyDataSnapshot(armySnapshot)
                    && runtime.mapRuntime().stateDataRuntime()
                           .setProcessPassEffectCounter(0, 0, 1),
                "engine-owned MapRoute timer and complete army image initialize")) {
        return false;
    }
    RecordingEngineTurnEndHost host;
    const game::TurnEndFuncScriptRawFields script{
        static_cast<std::uint8_t>(0x03), 9
    };

    const auto result = runtime.runTurnEndFuncPass(false, script, host);
    const auto refreshedArmy = runtime.mapRuntime().armyRecordRawWords(0);
    return expect(result.status == game::TurnEndFuncPassStatus::success
                      && result.logicalTurnEndExecuted
                      && result.speedUpArmyRefreshResults[0].status ==
                         game::SpeedUpExpiryArmyRefreshStatus::success
                      && result.speedUpArmyRefreshResults[0].candidateCount == 1
                      && result.speedUpArmyRefreshResults[0].appliedCount == 1
                      && runtime.turnEndCountdownRuntime().value() == 0
                      && runtime.mapRuntime().stateDataRuntime()
                             .processPassEffectCounter(0, 0) ==
                         std::optional<std::int32_t>{0},
                  "GameEngineRuntime owns countdown, timer commit and direct Army refresh on its own MapRouteRuntime")
        && expect(refreshedArmy.has_value()
                      && (*refreshedArmy)[8] > armySnapshot[0][8],
                  "direct expiry integration mutates the selected native ARMY_DATA row")
        && expect(host.calls.size() == 3
                      && host.calls[0] == "turn-end"
                      && host.calls[1] == "script-value-10"
                      && host.calls[2] == "event-check-5",
                  "engine facade no longer delegates SetArmySpeed to a host no-op callback");
}

struct RecordingGamePlayProcess9Host final : engine::GamePlayProcess9Host {
    mutable std::vector<std::string> calls;
    std::array<game::BombAnimationPositionRequest,game::kStateCount> positions{};
    std::size_t positionCount{0};
    bool pendingBombEffects{false};
    bool gameEndSucceeds{true};
    void* gameEndCallbackContext{nullptr};
    bool (*gameEndCallback)(void*){nullptr};
    void updateCharacter() override { calls.push_back("character"); }
    void updateComputer() override { calls.push_back("computer"); }
    bool setGameEnd() override {
        calls.push_back("set-game-end");
        return gameEndCallback != nullptr
            ? gameEndCallback(gameEndCallbackContext)
            : gameEndSucceeds;
    }
    void bombardFunc() override { calls.push_back("bombard"); }
    void clearGameEndNotifications() override {
        calls.push_back("clear-game-end-notifications");
    }

    void playSoundEffect(std::int32_t effectIndex) override {
        calls.push_back("sound-" + std::to_string(effectIndex));
    }
    void eventCheck(
        std::int32_t eventType,
        std::int32_t selector,
        std::int32_t argument3,
        std::int32_t argument4) override {
        calls.push_back("event-" + std::to_string(eventType) + "-"
                        + std::to_string(selector) + "-"
                        + std::to_string(argument3) + "-"
                        + std::to_string(argument4));
    }
    void ensureBombAnimationTextureLoaded() override {
        calls.push_back("bomb-texture");
    }
    void setBombAnimationPositions(
        const std::array<game::BombAnimationPositionRequest,game::kStateCount>& value,
        std::size_t count) override {
        positions = value;
        positionCount = count;
        calls.push_back("bomb-positions-" + std::to_string(count));
    }
    void playBombAnimation() override { calls.push_back("bomb-play"); }
    void turnEndBombard(game::MapRouteRuntime&) override {
        calls.push_back("turn-end-bombard");
    }
    void popupSetIn(
        std::int32_t popupType,
        std::int32_t baseIndex,
        std::int32_t stateIndex) override {
        calls.push_back("popup-" + std::to_string(popupType) + "-"
                        + std::to_string(baseIndex) + "-"
                        + std::to_string(stateIndex));
    }

    void writeScriptTimerValue(std::int32_t value) override {
        calls.push_back("script-value-" + std::to_string(value));
    }
    void eventCheckTimerTypeFive() override { calls.push_back("event-check-5"); }
    void sendTurnEnd() override { calls.push_back("send-turn-end"); }

    void updateLavaAnimation() override { calls.push_back("lava"); }
    void updateBombAnimation() override { calls.push_back("bomb-animation"); }
    bool bombAnimationHasPendingEffects() const override {
        calls.push_back("bomb-list");
        return pendingBombEffects;
    }
    void updateWarInfo() override { calls.push_back("war-info"); }
};

bool testProcess9ShellComposesTurnEndAndPostLavaStagesInNativeOrder() {
    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    runtime.state().dialogExceptionValue = 0;
    runtime.state().turnCountA7F8 = 7;
    runtime.state().stateLoopGateA850 = 0;
    runtime.state().enteredStateMaskA7EC = std::uint32_t{1};
    runtime.state().scriptTimerFlagsA710 = static_cast<std::uint8_t>(0x03);
    runtime.state().scriptTimerValueA714 = 9;
    runtime.turnEndCountdownRuntime().restoreSuspendValue(1);
    runtime.bombItemRuntimeState().restoreRawFields({
        static_cast<std::uint8_t>(0),
        std::array<std::int32_t, 2>{{0, 0}},
        -1
    });
    if (!expect(runtime.mapRuntime().restoreNativeArmyDataSnapshot(
                    emptyNativeArmySnapshot())
                    && runtime.mapRuntime().stateDataRuntime()
                           .setProcessPassEffectCounter(0, 0, 1),
                "process-9 fixture imports the complete army image and one expiring Speed-up counter")) {
        return false;
    }
    RecordingGamePlayProcess9Host host;
    const auto result = runtime.runGamePlayProcess9(
        battle::NativeBattleSlice::armv6, false, host);
    return expect(result.status == engine::GamePlayProcess9Status::success
                      && result.computerUpdateCalled
                      && result.turnEnd.logicalTurnEndExecuted
                      && result.logicalTurnEndCalled
                      && result.logicalTurnEnd.status == game::LogicalTurnEndStatus::success
                      && result.logicalTurnEnd.turnCountBefore == 7
                      && result.logicalTurnEnd.turnCountAfter == 8
                      && runtime.state().turnCountA7F8 == std::optional<std::int32_t>{8}
                      && runtime.state().scriptTimerValueA714 ==
                         std::optional<std::int32_t>{10}
                      && result.turnEndReturnedForNetworkClient == false
                      && result.turnEnd.speedUpArmyRefreshResults[0].status ==
                         game::SpeedUpExpiryArmyRefreshStatus::success
                      && result.bomb.status == game::BombItemUpdateStatus::not_active
                      && result.gameEndTransitionScheduled
                      && runtime.state().processSelector == 10
                      && runtime.state().rawWordA890 ==
                         std::optional<std::int32_t>{0},
                  "process-9 shell finishes Bomb/WarInfo before scheduling native process 10")
        && expect(host.calls == std::vector<std::string>{
                      "character", "computer", "sound-3", "event-4-1-0-0",
                      "turn-end-bombard", "script-value-10", "event-check-5",
                      "set-game-end", "bombard", "lava", "war-info",
                      "clear-game-end-notifications"},
                  "process-9 shell clears its presentation notifications only after the native GamePlay tail");
}

bool testProcess9SetGameEndFailureStopsBeforeBombardAndTransition() {
    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    runtime.state().dialogExceptionValue = 0;
    runtime.state().processSelector = 9;
    runtime.state().turnCountA7F8 = 7;
    runtime.state().stateLoopGateA850 = 0;
    runtime.state().enteredStateMaskA7EC = std::uint32_t{1};
    runtime.state().scriptTimerFlagsA710 = static_cast<std::uint8_t>(0x03);
    runtime.state().scriptTimerValueA714 = 9;
    runtime.state().rawWordA890 = 17;
    runtime.turnEndCountdownRuntime().restoreSuspendValue(1);
    runtime.bombItemRuntimeState().restoreRawFields({
        static_cast<std::uint8_t>(0),
        std::array<std::int32_t, 2>{{0, 0}},
        -1
    });
    if (!expect(runtime.mapRuntime().restoreNativeArmyDataSnapshot(
                    emptyNativeArmySnapshot())
                && runtime.mapRuntime().stateDataRuntime()
                       .setProcessPassEffectCounter(0, 0, 1),
                "SetGameEnd failure fixture imports complete army rows and timer state")) {
        return false;
    }

    RecordingGamePlayProcess9Host host;
    host.gameEndSucceeds = false;
    const auto result = runtime.runGamePlayProcess9(
        battle::NativeBattleSlice::armv6, false, host);

    return expect(result.status == engine::GamePlayProcess9Status::game_end_failed
                      && !result.gameEndTransitionScheduled
                      && result.logicalTurnEndCalled
                      && result.turnEnd.logicalTurnEndExecuted
                      && runtime.state().processSelector == 9
                      && runtime.state().rawWordA890 ==
                         std::optional<std::int32_t>{17},
                  "SetGameEnd failure leaves process 9 and its fade counter unchanged")
        && expect(host.calls == std::vector<std::string>{
                      "character", "computer", "sound-3", "event-4-1-0-0",
                      "turn-end-bombard", "script-value-10", "event-check-5",
                      "set-game-end"},
                  "SetGameEnd failure stops before BombardFunc, Lava/Bomb/WarInfo and notification clearing");
}

bool testProcess9NoWinnerDoesNotScheduleGameEndTransition() {
    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    runtime.state().dialogExceptionValue = 0;
    runtime.state().processSelector = 9;
    runtime.state().turnCountA7F8 = 4;
    runtime.state().stateLoopGateA850 = -1;
    runtime.state().enteredStateMaskA7EC = std::uint32_t{0};
    runtime.state().scriptTimerFlagsA710 = static_cast<std::uint8_t>(0);
    runtime.state().rawWordA890 = 17;
    runtime.turnEndCountdownRuntime().restoreSuspendValue(1);
    runtime.bombItemRuntimeState().restoreRawFields({
        static_cast<std::uint8_t>(0),
        std::array<std::int32_t, 2>{{0, 0}},
        -1
    });
    if (!runtime.mapRuntime().restoreNativeArmyDataSnapshot(
            emptyNativeArmySnapshot())) return false;
    RecordingGamePlayProcess9Host host;
    const auto result = runtime.runGamePlayProcess9(
        battle::NativeBattleSlice::armv7, false, host);
    return expect(static_cast<bool>(result)
                      && !result.gameEndTransitionScheduled
                      && runtime.state().processSelector == 9
                      && runtime.state().rawWordA890 ==
                         std::optional<std::int32_t>{17},
                  "A850=-1 leaves the normal process-9 loop and A890 untouched")
        && expect(std::find(host.calls.begin(), host.calls.end(),
                            "clear-game-end-notifications") == host.calls.end(),
                  "the no-winner path does not clear pending end notifications");
}

bool testNativeFadeOutUsesTheThirtyNinthIncrementAndWinnerIdentity() {
    engine::GameEngineRuntime winner(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    winner.state().processSelector = 11;
    winner.state().rawWordA890 = 37;
    winner.state().stateLoopGateA850 = 2;
    winner.state().activeStateIndexA7E8 = 2;
    const auto held = winner.advanceNativeFadeOutPass();
    if (!expect(static_cast<bool>(held)
                    && held.status == engine::NativeFadeOutStatus::progressing
                    && held.progressBefore == std::optional<std::int32_t>{37}
                    && held.progressAfter == std::optional<std::int32_t>{38}
                    && winner.state().processSelector == 11,
                "fade-out remains in process 11 while the incremented A890 is 38")) {
        return false;
    }
    const auto resultRoute = winner.advanceNativeFadeOutPass();
    if (!expect(static_cast<bool>(resultRoute)
                    && resultRoute.status ==
                       engine::NativeFadeOutStatus::result_route_selected
                    && resultRoute.progressAfter ==
                       std::optional<std::int32_t>{39}
                    && resultRoute.destinationProcess == 18
                    && winner.state().processSelector == 18,
                "the 39th fade-out increment selects Result when A850 equals A7E8")) {
        return false;
    }

    engine::GameEngineRuntime loser(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    loser.state().rawWordA890 = 38;
    loser.state().stateLoopGateA850 = 3;
    loser.state().activeStateIndexA7E8 = 2;
    const auto gameOverRoute = loser.advanceNativeFadeOutPass();
    if (!expect(static_cast<bool>(gameOverRoute)
                    && gameOverRoute.status ==
                       engine::NativeFadeOutStatus::game_over_route_selected
                    && gameOverRoute.destinationProcess == 19
                    && loser.state().processSelector == 19,
                "the 39th fade-out increment selects GameOver when A850 differs from A7E8")) {
        return false;
    }

    engine::GameEngineRuntime incomplete(game::MapState{}, 0);
    incomplete.state().rawWordA890 = 38;
    incomplete.state().stateLoopGateA850 = 0;
    const auto missingActive = incomplete.advanceNativeFadeOutPass();
    return expect(!static_cast<bool>(missingActive)
                      && missingActive.status ==
                         engine::NativeFadeOutStatus::active_state_unavailable
                      && incomplete.state().rawWordA890 ==
                         std::optional<std::int32_t>{38}
                      && incomplete.state().processSelector == 0,
                  "unknown active state is rejected before the terminal fade tick mutates the scene");
}

bool testProcess9ShellContinuesAfterNetworkClientTurnEndReturn() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().dialogExceptionValue = game::kGameNetworkModeSelector;
    runtime.state().scriptTimerFlagsA710 = static_cast<std::uint8_t>(0x03);
    runtime.state().scriptTimerValueA714 = 9;
    runtime.turnEndCountdownRuntime().restoreSuspendValue(1);
    runtime.bombItemRuntimeState().restoreRawFields({
        static_cast<std::uint8_t>(0),
        std::array<std::int32_t, 2>{{0, 0}},
        -1
    });
    RecordingGamePlayProcess9Host host;
    const auto result = runtime.runGamePlayProcess9(
        battle::NativeBattleSlice::armv6, false, host);
    return expect(runtime.state().scriptTimerValueA714 ==
                         std::optional<std::int32_t>{9}
                      && result.status == engine::GamePlayProcess9Status::success
                      && !result.computerUpdateCalled
                      && result.turnEndReturnedForNetworkClient
                      && runtime.turnEndCountdownRuntime().value() == 1,
                  "Network mode skips updateComputer and TurnEndFunc client returns without countdown mutation")
        && expect(host.calls == std::vector<std::string>{
                      "character", "set-game-end", "bombard", "lava", "war-info"},
                  "native GamePlay continues with SetGameEnd/Bombard/Lava after client TurnEndFunc return");
}

bool testProcess9ShellStopsInsteadOfClaimingSuccessOnUnknownTurnEndInputs() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().dialogExceptionValue = 0;
    runtime.turnEndCountdownRuntime().restoreSuspendValue(1);
    RecordingGamePlayProcess9Host host;
    const auto result = runtime.runGamePlayProcess9(
        battle::NativeBattleSlice::armv6, false, host);
    return expect(result.status == engine::GamePlayProcess9Status::turn_end_failed
                      && result.turnEnd.status ==
                         game::TurnEndFuncPassStatus::unknown_script_timer_flags,
                  "unknown required Script fields keep process-9 orchestration incomplete")
        && expect(host.calls == std::vector<std::string>{"character", "computer"}
                      && runtime.turnEndCountdownRuntime().value() == 1,
                  "failed TurnEndFunc preflight prevents later process-9 callbacks and countdown mutation");
}

bool testProcess9ShellStopsWhenLogicalTurnEndPreflightFails() {
    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    runtime.state().dialogExceptionValue = 0;
    runtime.state().stateLoopGateA850 = 0;
    runtime.state().enteredStateMaskA7EC = std::uint32_t{0};
    runtime.turnEndCountdownRuntime().restoreSuspendValue(1);
    auto armySnapshot = emptyNativeArmySnapshot();
    if (!runtime.mapRuntime().restoreNativeArmyDataSnapshot(armySnapshot)) return false;
    RecordingGamePlayProcess9Host host;
    runtime.state().scriptTimerFlagsA710 = static_cast<std::uint8_t>(0);
    const auto result = runtime.runGamePlayProcess9(
        battle::NativeBattleSlice::armv6, false, host);
    return expect(result.status == engine::GamePlayProcess9Status::turn_end_failed
                      && result.logicalTurnEndCalled
                      && result.logicalTurnEnd.status ==
                         game::LogicalTurnEndStatus::unknown_turn_count
                      && result.turnEnd.status ==
                         game::TurnEndFuncPassStatus::logical_turn_end_failed
                      && runtime.turnEndCountdownRuntime().value() == 0,
                  "missing Game +0xA7F8 fails inside zero-boundary logical turnEnd after countdown decrement")
        && expect(host.calls == std::vector<std::string>{"character", "computer"},
                  "failed logical turnEnd emits no entry effects and prevents Script timer/SetGameEnd/Bombard/Lava tail")
        && expect(runtime.mapRuntime().stateDataRuntime().processPassEffectCounter(0, 0) ==
                      std::optional<std::int32_t>{0},
                  "process-pass timer decrements do not run after logical turnEnd fails");
}

bool testProcess9ShellReportsUnknownBombStateAfterWarInfoAndNeverClaimsSuccess() {
    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    runtime.state().dialogExceptionValue = 0;
    runtime.state().turnCountA7F8 = 0;
    runtime.state().stateLoopGateA850 = 0;
    runtime.state().enteredStateMaskA7EC = std::uint32_t{0};
    runtime.state().scriptTimerFlagsA710 = static_cast<std::uint8_t>(0);
    runtime.turnEndCountdownRuntime().restoreSuspendValue(1);
    if (!runtime.mapRuntime().restoreNativeArmyDataSnapshot(
            emptyNativeArmySnapshot())) return false;
    RecordingGamePlayProcess9Host host;
    const auto result = runtime.runGamePlayProcess9(
        battle::NativeBattleSlice::armv6, false, host);
    return expect(result.status == engine::GamePlayProcess9Status::bomb_stage_failed
                      && result.bomb.status ==
                         game::BombItemUpdateStatus::unknown_animation_flag,
                  "an unknown Bomb animation flag makes the overall process-9 shell fail explicitly")
        && expect(host.calls == std::vector<std::string>{
                      "character", "computer", "sound-3", "event-4-1-0-0",
                      "turn-end-bombard", "set-game-end", "bombard",
                      "lava", "war-info"},
                  "WarInfo still executes after Bomb data validation fails");
}
bool testProcess9ScriptTimerOffDoesNotRequireTheScriptTimerValue() {
    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    runtime.state().dialogExceptionValue = 0;
    runtime.state().turnCountA7F8 = 4;
    runtime.state().stateLoopGateA850 = 0;
    runtime.state().enteredStateMaskA7EC = std::uint32_t{0};
    runtime.state().scriptTimerFlagsA710 = static_cast<std::uint8_t>(0);
    runtime.state().scriptTimerValueA714.reset();
    runtime.bombItemRuntimeState().restoreRawFields({
        static_cast<std::uint8_t>(0),
        std::array<std::int32_t, 2>{{0, 0}},
        -1
    });
    runtime.turnEndCountdownRuntime().restoreSuspendValue(1);
    if (!runtime.mapRuntime().restoreNativeArmyDataSnapshot(
            emptyNativeArmySnapshot())) return false;
    RecordingGamePlayProcess9Host host;

    const auto result = runtime.runGamePlayProcess9(
        battle::NativeBattleSlice::armv6, false, host);
    return expect(result.status == engine::GamePlayProcess9Status::success
                      && result.turnEnd.status == game::TurnEndFuncPassStatus::success
                      && result.turnEnd.scriptTimer.status ==
                         game::GameScriptTimerPassStatus::timer_off
                      && !result.turnEnd.scriptTimer.eventCheckRequested
                      && !runtime.state().scriptTimerValueA714.has_value(),
                  "timer-off pass preserves an unknown Script value without requesting a timer update");
}

bool testProcess9CountUpUsesNativeMaximumForBothSlicesAndBoundaryValues() {
    static_assert(game::kNativeScriptTimerMaximum == 1261770);
    const std::array slices{
        battle::NativeBattleSlice::armv6,
        battle::NativeBattleSlice::armv7
    };
    for (const auto slice : slices) {
        for (const bool startAtMaximum : {false, true}) {
            engine::GameEngineRuntime runtime(
                game::MapState{}, game::kNativeArmyDataRecordCount);
            runtime.state().dialogExceptionValue = 0;
            runtime.state().scriptTimerFlagsA710 = static_cast<std::uint8_t>(0x03);
            runtime.state().scriptTimerValueA714 =
                startAtMaximum ? game::kNativeScriptTimerMaximum
                               : game::kNativeScriptTimerMaximum - 1;
            runtime.turnEndCountdownRuntime().restoreSuspendValue(2);
            runtime.bombItemRuntimeState().restoreRawFields({
                static_cast<std::uint8_t>(0),
                std::array<std::int32_t, 2>{{0, 0}},
                -1
            });
            RecordingGamePlayProcess9Host host;

            const auto result = runtime.runGamePlayProcess9(slice, false, host);
            if (!expect(result.status == engine::GamePlayProcess9Status::success
                            && result.turnEnd.status ==
                               game::TurnEndFuncPassStatus::success
                            && result.turnEnd.scriptTimer.timerAfter ==
                               game::kNativeScriptTimerMaximum
                            && runtime.state().scriptTimerValueA714 ==
                               std::optional<std::int32_t>{
                                   game::kNativeScriptTimerMaximum},
                        "count-up applies the same recovered native timer cap for both ARM slices")) {
                return false;
            }
            if (!expect(result.turnEnd.scriptTimer.clampedToMaximum == startAtMaximum,
                        "only an increment strictly beyond 1,261,770 takes the native clamp branch")) {
                return false;
            }
        }
    }
    return true;
}
bool testNativeGameGlobalsSnapshotRoundTripsTurnEndBombAndSallyFields() {
    engine::GameEngineRuntime source(game::MapState{}, 30);
    source.state().gameSceneGateValue = 11;
    source.state().dialogExceptionValue = game::kGameNetworkModeSelector;
    source.state().processSelector = 9;
    source.state().turnCountA7F8 = -17;
    source.state().stateLoopGateA850 = -1;
    source.state().enteredStateMaskA7EC = 0xA5A50003u;
    source.state().scriptTimerFlagsA710 = static_cast<std::uint8_t>(0x03);
    source.state().scriptTimerValueA714 = 321;
    source.turnEndCountdownRuntime().restoreSuspendValue(-6);
    source.bombItemRuntimeState().restoreRawFields({
        static_cast<std::uint8_t>(1),
        std::array<std::int32_t, 2>{{123, 456}},
        17
    });
    source.sallyModeRuntimeState().restoreRawFields({
        14, static_cast<std::uint8_t>(1), 2, 6, 8,
        static_cast<std::uint8_t>(0xA1), static_cast<std::uint8_t>(0xB2), -33
    });

    const auto captured = source.copyNativeGameGlobals();
    engine::GameEngineRuntime restored(game::MapState{}, 30);
    restored.restoreNativeGameGlobals(captured);
    const auto roundTrip = restored.copyNativeGameGlobals();

    return expect(roundTrip.game.gameSceneGateValue == 11
                      && roundTrip.game.dialogExceptionValue == game::kGameNetworkModeSelector
                      && roundTrip.game.processSelector == 9
                      && roundTrip.game.turnCountA7F8 == std::optional<std::int32_t>{-17}
                      && roundTrip.game.stateLoopGateA850 == std::optional<std::int32_t>{-1}
                      && roundTrip.game.enteredStateMaskA7EC == std::optional<std::uint32_t>{0xA5A50003u}
                      && roundTrip.game.scriptTimerFlagsA710 ==
                         std::optional<std::uint8_t>{0x03}
                      && roundTrip.game.scriptTimerValueA714 ==
                         std::optional<std::int32_t>{321},
                  "selected Game globals include Script +0x0C/+0x10 timer raw fields and the shared +0xA7E4 selector")
        && expect(roundTrip.turnEndCountdownA744 == -6,
                  "Game +0xA744 is included alongside logical turnEnd globals")
        && expect(roundTrip.bombItem.animationFlag == std::optional<std::uint8_t>{1}
                      && roundTrip.bombItem.lossCounters ==
                         std::optional<std::array<std::int32_t, 2>>{{123, 456}}
                      && roundTrip.bombItem.matchArmyIndex == std::optional<std::int32_t>{17},
                  "Bomb Game globals +0xA806/+0xA808/+0xA80C/+0xA800 round-trip without defaults")
        && expect(roundTrip.sallyMode.selectedBaseIndex == std::optional<std::int32_t>{14}
                      && roundTrip.sallyMode.modeFlag == std::optional<std::uint8_t>{1}
                      && roundTrip.sallyMode.activeStateIndex == std::optional<std::int32_t>{2}
                      && roundTrip.sallyMode.provisionalArmyIndex == std::optional<std::int32_t>{6}
                      && roundTrip.sallyMode.teleporterArmyIndex == std::optional<std::int32_t>{8}
                      && roundTrip.sallyMode.rawByteA61C == std::optional<std::uint8_t>{0xA1}
                      && roundTrip.sallyMode.rawByteA6C8 == std::optional<std::uint8_t>{0xB2}
                      && roundTrip.sallyMode.rawWordA6AC == std::optional<std::int32_t>{-33},
                  "selected Sally Game globals retain all optional/raw fields");
}




bool testGameLocalMt19937IntegratesWithBattleCalculationAndGlobalsSnapshot() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 0;
    map.bases[0].ownerStateIndex = 2;
    map.bases[1].baseTypeIndex = 0;
    map.bases[1].ownerStateIndex = 0;
    map.bases[2].baseTypeIndex = 0;
    map.bases[2].ownerStateIndex = 1;

    engine::GameEngineRuntime runtime(std::move(map), 0);
    constexpr std::array<std::int32_t, game::kStateCount> teams{{7, 7, 9, 7}};
    constexpr std::array<std::int32_t, game::kBaseSoldierSlotCount> soldiers{{
        50, 20, 10, 5, 0
    }};
    for (std::size_t state = 0; state < teams.size(); ++state) {
        if (!runtime.mapRuntime().stateDataRuntime().setTeamIndex(
                static_cast<std::int32_t>(state), teams[state])) return false;
    }
    for (std::size_t slot = 0; slot < soldiers.size(); ++slot) {
        if (!runtime.mapRuntime().setBaseSoldierSlot(
                0, static_cast<std::int32_t>(slot), soldiers[slot])) return false;
    }

    std::array<bool, game::kStateCount> ruined{};
    std::array<game::BattleEffectCounters, game::kStateCount> effects{};
    effects[0] = {1, 1, 0};
    effects[2] = {0, 0, 1};

    if (!expect(!runtime.calculateNativeBattleRound(
                    0, 0, 0x02U, ruined, effects, 0,
                    battle::NativeBattleSlice::armv7).has_value(),
                "Game battle calculation stays unavailable until the real Game-local seed/state is supplied")) {
        return false;
    }
    if (!expect(runtime.gameLocalRandomValue(0) == std::optional<std::int32_t>{0}
                    && runtime.gameLocalRandomValue(-1) == std::optional<std::int32_t>{0}
                    && !runtime.gameLocalRandomValue(100).has_value(),
                "Common::Random returns zero without an RNG for nonpositive bounds and refuses positive draws")) {
        return false;
    }

    runtime.seedGameLocalRandom(5489U);
    std::mt19937 reference(5489U);
    if (!expect(runtime.gameLocalRandomValue(0) == std::optional<std::int32_t>{0},
                "native Random(0) returns zero without requiring or consuming a draw")) {
        return false;
    }
    if (!expect(runtime.nextGameLocalRandomRawOutput() ==
                    std::optional<std::uint32_t>{reference()},
                "Game-local raw MT output matches the reference stream")) {
        return false;
    }

    // Start from the same seed for a paired complete battle-calculation pass.
    runtime.seedGameLocalRandom(5489U);
    reference.seed(5489U);
    const auto nativeRound = runtime.calculateNativeBattleRound(
        0, 0, 0x02U, ruined, effects, 0,
        battle::NativeBattleSlice::armv7);
    const auto referenceRound = game::calculateBattleRound(
        runtime.mapRuntime(), 0, 0, 0x02U, ruined, effects, 0,
        battle::NativeBattleSlice::armv7, reference);
    if (!expect(nativeRound.has_value() && *nativeRound &&
                    referenceRound,
                "GameEngineRuntime routes a complete DamageCalculate pass through its owned native MT engine")) {
        return false;
    }
    if (!expect(nativeRound->trialCount == referenceRound.trialCount &&
                    nativeRound->attackerCasualtyChancePercent ==
                        referenceRound.attackerCasualtyChancePercent &&
                    nativeRound->defenderCasualtyChancePercent ==
                        referenceRound.defenderCasualtyChancePercent &&
                    nativeRound->casualties.side0 == referenceRound.casualties.side0 &&
                    nativeRound->casualties.side1 == referenceRound.casualties.side1,
                "the engine-owned Game stream reproduces the same battle trial results as std::mt19937")) {
        return false;
    }

    // Native GameStart(false) resets Game-owned battle counters/flags, but it
    // does not reseed the process-static Common::Rand stream.
    runtime.applyNativeGameStart(false);
    const auto captured = runtime.copyNativeGameGlobals();
    if (!expect(captured.gameLocalRandom.has_value(),
                "portable process snapshot includes the separately owned Game-local RNG")) {
        return false;
    }

    engine::GameEngineRuntime restored(game::MapState{}, 0);
    if (!expect(restored.restoreNativeGameGlobals(captured),
                "valid Game globals plus process RNG snapshot restore")) {
        return false;
    }
    const auto beforeInvalidRestore = restored.copyGameLocalRandomSnapshot();
    restored.state().dialogExceptionValue = 17;
    auto invalidGlobals = captured;
    invalidGlobals.gameLocalRandom->index = battle::kNativeMt19937FinalIndex + 1U;
    const bool invalidRestoreRejected =
        !restored.restoreNativeGameGlobals(invalidGlobals);
    const auto afterInvalidRestore = restored.copyGameLocalRandomSnapshot();
    if (!expect(invalidRestoreRejected
                    && restored.state().dialogExceptionValue == 17
                    && beforeInvalidRestore.has_value()
                    && afterInvalidRestore.has_value()
                    && beforeInvalidRestore->index == afterInvalidRestore->index
                    && beforeInvalidRestore->words == afterInvalidRestore->words,
                "invalid Game RNG cursor rejects the entire globals restore without partial state changes")) {
        return false;
    }

    const auto liveNext = runtime.nextGameLocalRandomRawOutput();
    const auto restoredNext = restored.nextGameLocalRandomRawOutput();
    const auto referenceNext = reference();
    if (!expect(liveNext == restoredNext &&
                    liveNext == std::optional<std::uint32_t>{referenceNext},
                "GameStart(false) preserves the Game stream and globals snapshot restores the exact continuation")) {
        return false;
    }

    std::array<std::uint8_t, battle::kNativeMt19937SnapshotByteCount> dump{};
    if (!expect(runtime.writeGameLocalRandomLittleEndianBytes(
                    dump.data(), dump.size()),
                "GameEngineRuntime exports the complete native 0x1384 RNG block")) {
        return false;
    }
    engine::GameEngineRuntime rawRestored(game::MapState{}, 0);
    if (!expect(rawRestored.restoreGameLocalRandomFromLittleEndianBytes(
                    dump.data(), dump.size()),
                "GameEngineRuntime imports a complete native RNG memory block")) {
        return false;
    }
    const auto rawRestoredSnapshot = rawRestored.copyGameLocalRandomSnapshot();
    const auto rawOriginalSnapshot = runtime.copyGameLocalRandomSnapshot();
    return expect(rawRestoredSnapshot.has_value() &&
                      rawOriginalSnapshot.has_value() &&
                      rawRestoredSnapshot->index == rawOriginalSnapshot->index &&
                      rawRestoredSnapshot->words == rawOriginalSnapshot->words,
                  "engine-level raw memory import preserves both banks and the current cursor");
}

struct RecordingGameEngineScriptEventHost final
    : script::ScriptEventPredicateHost {
    std::vector<std::optional<bool>> appearance{};
    mutable std::vector<std::size_t> appearanceCalls{};
    mutable bool sawRawDescriptorBytes{false};
    mutable bool sawAppearanceBytes{false};
    bool allowMissingRawDescriptor{false};
    std::optional<bool> otherPredicate{true};
    mutable std::vector<std::int32_t> tutorialMessageNumbers{};

    void setTutorialMessageNo(std::int32_t messageNo) const override {
        tutorialMessageNumbers.push_back(messageNo);
    }

    [[nodiscard]] std::optional<bool> isEventAppearing(
        std::size_t eventIndex,
        const script::ScriptEventDescriptorState& descriptor) const override {
        appearanceCalls.push_back(eventIndex);
        if (!descriptor.rawDescriptorBytes.has_value() &&
            !allowMissingRawDescriptor) {
            return std::nullopt;
        }
        if (descriptor.rawDescriptorBytes.has_value()) {
            sawRawDescriptorBytes = true;
            sawAppearanceBytes =
                (*descriptor.rawDescriptorBytes)[6] == 1 &&
                (*descriptor.rawDescriptorBytes)[7] == 0;
        }
        if (eventIndex >= appearance.size()) return std::nullopt;
        return appearance[eventIndex];
    }

    [[nodiscard]] std::optional<bool> checkOtherEventPredicate(
        std::size_t,
        const script::ScriptEventDescriptorState&,
        const script::ScriptEventCheckRequest&) const override {
        return otherPredicate;
    }
};

game::NativeStateDataSnapshot makeStateDataWithItemInventories(
    const game::StateDataItemInventorySnapshot& inventories) {
    using namespace game::state_data_native_snapshot_detail;
    game::NativeStateDataSnapshot snapshot{};
    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        auto& raw = snapshot[state];
        writeInt32LE(raw, kMainHeadBaseIndexOffset, -1);
        for (std::size_t slot = 0;
             slot < game::kItemInventorySlotCount;
             ++slot) {
            writeInt32LE(
                raw,
                game::state_data_native_snapshot_detail::kItemInventorySlotsOffset
                    + slot * sizeof(std::int32_t),
                inventories[state][slot]);
        }
    }
    return snapshot;
}

script::ScriptEventDescriptorRaw makeNativeTimerEventDescriptor(
    std::int8_t eventType,
    std::int8_t selector,
    std::int16_t timerTarget,
    std::int8_t fired);

script::ScriptEventRuntimeSnapshot makeEngineCategoryZeroEvent(
    std::int32_t variableType,
    std::int32_t variableArgument,
    std::int32_t operation,
    std::int32_t immediate,
    std::int16_t timerTurn = 5) {
    script::ScriptEventRuntimeSnapshot snapshot{};
    auto raw = makeNativeTimerEventDescriptor(4, 1, 0, 0);
    raw[6] = 1;
    raw[7] = 0;
    raw[8] = static_cast<std::uint8_t>(variableType);
    const auto firstArgument = static_cast<std::uint16_t>(variableArgument);
    raw[9] = static_cast<std::uint8_t>(firstArgument >> 8u);
    raw[10] = static_cast<std::uint8_t>(firstArgument & 0xFFu);
    raw[11] = static_cast<std::uint8_t>(operation);
    raw[12] = 0;
    const auto second = static_cast<std::uint32_t>(immediate);
    raw[14] = static_cast<std::uint8_t>(second >> 24u);
    raw[15] = static_cast<std::uint8_t>((second >> 16u) & 0xFFu);
    raw[16] = static_cast<std::uint8_t>((second >> 8u) & 0xFFu);
    raw[17] = static_cast<std::uint8_t>(second & 0xFFu);
    raw[19] = 0;
    raw[20] = 5;
    const auto turn = static_cast<std::uint16_t>(timerTurn);
    raw[22] = static_cast<std::uint8_t>(turn >> 8u);
    raw[23] = static_cast<std::uint8_t>(turn & 0xFFu);
    snapshot.descriptorTable.descriptors.push_back(raw);
    return snapshot;
}

script::ScriptEventDescriptorRaw makeNativeTimerEventDescriptor(
    std::int8_t eventType,
    std::int8_t selector,
    std::int16_t timerTarget,
    std::int8_t fired) {
    script::ScriptEventDescriptorRaw raw{};
    raw.fill(0xA5);
    raw[1] = static_cast<std::uint8_t>(eventType);
    raw[6] = 0;
    raw[7] = 0;
    raw[18] = static_cast<std::uint8_t>(selector);
    raw[19] = 0;
    raw[20] = 2;
    raw[21] = 0;
    const auto targetBits = static_cast<std::uint16_t>(timerTarget);
    raw[22] = static_cast<std::uint8_t>(targetBits >> 8u);
    raw[23] = static_cast<std::uint8_t>(targetBits & 0xFFu);
    raw[24] = static_cast<std::uint8_t>(fired);
    return raw;
}

bool testNativeSetGameEndMarksDefeatedEnteredStateAndChecksSelectorsFourAndSeven() {
    using namespace game::base_data_native_snapshot_detail;

    auto bases = makeComputerInroadBaseDataSnapshot(0u, 0, 1, 100);
    writeInt32LE(bases[1], kSoldierCountsOffset + sizeof(std::int32_t), 10);
    auto states = makeComputerInroadStateDataSnapshot();

    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(runtime.mapRuntime().restoreNativeStateDataSnapshot(states) ==
                    game::NativeStateDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) ==
                    game::NativeBaseDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeArmyDataSnapshot(
                    emptyNativeArmySnapshot()),
                "SetGameEnd fixture imports STATE_DATA, BASE_DATA and all 30 ARMY_DATA rows")) {
        return false;
    }

    runtime.state().enteredStateMaskA7EC = 0x03u;
    runtime.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{false, false, false, false}};
    runtime.state().stateLoopGateA850 = -1;

    script::ScriptEventRuntimeSnapshot events{};
    events.queue.activeEventIndex = -1;
    events.queue.deferredStartIndex = -1;
    auto selector4 = makeNativeTimerEventDescriptor(4, 4, 0, 0);
    selector4[19] = 0;
    auto selector7 = makeNativeTimerEventDescriptor(4, 7, 0, 0);
    selector7[19] = 0;
    events.descriptorTable.descriptors = {selector4, selector7};
    runtime.restoreNativeScriptEventSnapshot(events);

    RecordingGameEngineScriptEventHost predicateHost;
    const auto result = runtime.runNativeSetGameEndPass(predicateHost);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    if (!expect(static_cast<bool>(result)
                    && result.newlyRuinedStateCount == 1u
                    && result.states[0].entered
                    && !result.states[0].alreadyRuined
                    && result.states[0].soldierCount ==
                        std::optional<std::int32_t>{0}
                    && result.states[0].selector4EventCheck.has_value()
                    && result.states[0].selector4EventCheck->status ==
                        script::ScriptEventCheckStatus::reserved_active
                    && result.states[0].selector7EventCheck.has_value()
                    && result.states[0].selector7EventCheck->status ==
                        script::ScriptEventCheckStatus::queued,
                "zero-soldier entered state is marked ruined before selector 4 and selector 7 reservations")) {
        return false;
    }
    return expect(runtime.state().ruinStateFlagsA810.has_value()
                      && (*runtime.state().ruinStateFlagsA810)[0]
                      && !(*runtime.state().ruinStateFlagsA810)[1]
                      && result.states[1].soldierCount ==
                          std::optional<std::int32_t>{10}
                      && !result.states[1].selector4EventCheck.has_value()
                      && !result.states[1].selector7EventCheck.has_value(),
                  "living entered state is retained and receives no death events")
        && expect(after.has_value()
                      && after->queue.activeEventIndex == 0
                      && after->queue.pendingEventIndices[0] == 1,
                  "selector 4 activates first and selector 7 is queued second in native order");
}

bool testNativeExtraEventSelectorSevenChecksOnlyEnteredDifferentTeamRivals() {
    using namespace game::base_data_native_snapshot_detail;
    using namespace game::state_data_native_snapshot_detail;

    auto bases = makeComputerInroadBaseDataSnapshot(0u, 0, 1, 100);
    writeInt32LE(bases[1], kSoldierCountsOffset + sizeof(std::int32_t), 10);
    auto states = makeComputerInroadStateDataSnapshot();

    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(runtime.mapRuntime().restoreNativeStateDataSnapshot(states) ==
                    game::NativeStateDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) ==
                    game::NativeBaseDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeArmyDataSnapshot(
                    emptyNativeArmySnapshot()),
                "selector-7 fixture imports complete state/base/army records")) {
        return false;
    }

    runtime.state().enteredStateMaskA7EC = 0x07u;
    runtime.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{false, false, false, false}};
    runtime.state().stateLoopGateA850 = -1;
    script::ScriptEventRuntimeSnapshot events{};
    events.queue.activeEventIndex = -1;
    events.queue.deferredStartIndex = -1;
    auto selector7 = makeNativeTimerEventDescriptor(4, 7, 0, 0);
    selector7[19] = 0;
    events.descriptorTable.descriptors.push_back(selector7);
    runtime.restoreNativeScriptEventSnapshot(events);

    RecordingGameEngineScriptEventHost predicateHost;
    script::ScriptEventCheckRequest request{};
    request.eventType = 4;
    request.descriptorSelector = 7;

    const auto enemyEliminated = runtime.runScriptEventCheck(request, predicateHost);
    if (!expect(enemyEliminated.status ==
                    script::ScriptEventCheckStatus::not_found,
                "selector 7 rejects an eliminated candidate while an entered different-team rival is also eliminated")) {
        return false;
    }

    writeInt32LE(states[2], kTeamIndexOffset, 0);
    if (!expect(runtime.mapRuntime().restoreNativeStateDataSnapshot(states) ==
                    game::NativeStateDataSnapshotStatus::success,
                "same-team rival data is committed")) {
        return false;
    }
    const auto allyEliminated = runtime.runScriptEventCheck(request, predicateHost);
    if (!expect(allyEliminated.status ==
                    script::ScriptEventCheckStatus::reserved_active,
                "selector 7 ignores an eliminated rival on the candidate's team")) {
        return false;
    }

    engine::GameEngineRuntime signedRuntime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(signedRuntime.mapRuntime().restoreNativeStateDataSnapshot(
                    makeComputerInroadStateDataSnapshot()) ==
                    game::NativeStateDataSnapshotStatus::success
                && signedRuntime.mapRuntime().restoreNativeBaseDataSnapshot(bases) ==
                    game::NativeBaseDataSnapshotStatus::success
                && signedRuntime.mapRuntime().restoreNativeArmyDataSnapshot(
                    emptyNativeArmySnapshot()),
                "selector-4 signed-byte fixture imports complete map data")) {
        return false;
    }
    signedRuntime.state().enteredStateMaskA7EC = 0x01u;
    signedRuntime.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{false, false, false, false}};
    signedRuntime.state().stateLoopGateA850 = -1;
    script::ScriptEventRuntimeSnapshot signedEvents{};
    signedEvents.queue.activeEventIndex = -1;
    signedEvents.queue.deferredStartIndex = -1;
    auto signedSelector4 = makeNativeTimerEventDescriptor(4, 4, 0, 0);
    signedSelector4[19] = 0xFFu;
    signedEvents.descriptorTable.descriptors.push_back(signedSelector4);
    signedRuntime.restoreNativeScriptEventSnapshot(signedEvents);

    script::ScriptEventCheckRequest signedRequest{};
    signedRequest.eventType = 4;
    signedRequest.descriptorSelector = 4;
    signedRequest.predicateValue = 255;
    const auto unsignedMismatch =
        signedRuntime.runScriptEventCheck(signedRequest, predicateHost);
    if (!expect(unsignedMismatch.status ==
                    script::ScriptEventCheckStatus::not_found,
                "selector 4 compares a signed descriptor byte, not its unsigned representation")) {
        return false;
    }
    signedRequest.predicateValue = -1;
    const auto signedMatch =
        signedRuntime.runScriptEventCheck(signedRequest, predicateHost);
    return expect(signedMatch.status ==
                      script::ScriptEventCheckStatus::reserved_active,
                  "selector 4 matches signed descriptor byte -1 against predicate -1");
}

bool testNativeSetGameEndResumesAfterUnknownWinnerState() {
    using namespace game::base_data_native_snapshot_detail;

    auto bases = makeComputerInroadBaseDataSnapshot(0u, 0, 1, 100);
    auto states = makeComputerInroadStateDataSnapshot();
    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(runtime.mapRuntime().restoreNativeStateDataSnapshot(states) ==
                    game::NativeStateDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) ==
                    game::NativeBaseDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeArmyDataSnapshot(
                    emptyNativeArmySnapshot()),
                "selector-4 continuation fixture imports complete state/base/army data")) {
        return false;
    }

    runtime.state().enteredStateMaskA7EC = 0x01u;
    runtime.state().stateLoopGateA850.reset();
    runtime.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{false, false, false, false}};

    script::ScriptEventRuntimeSnapshot events{};
    events.queue.activeEventIndex = 99;
    events.queue.pendingEventIndices.fill(99);
    auto selector4 = makeNativeTimerEventDescriptor(4, 4, 0, 0);
    selector4[19] = 0;
    auto selector7 = makeNativeTimerEventDescriptor(4, 7, 0, 0);
    selector7[19] = 0;
    events.descriptorTable.descriptors = {selector4, selector7};
    runtime.restoreNativeScriptEventSnapshot(events);

    RecordingGameEngineScriptEventHost predicateHost;
    const auto first = runtime.runNativeSetGameEndPass(predicateHost);
    const auto globalsAfterFailure = runtime.copyNativeGameGlobals();
    const auto afterFailure = runtime.copyNativeScriptEventSnapshot();
    if (!expect(!static_cast<bool>(first)
                    && first.status == engine::NativeSetGameEndStatus::event_check_failed
                    && first.failedStateIndex == 0
                    && first.failedSelector == 4
                    && first.states[0].selector4EventCheck.has_value()
                    && first.states[0].selector4EventCheck->status ==
                        script::ScriptEventCheckStatus::unknown_winner_state
                    && !first.states[0].selector7EventCheck.has_value(),
                "selector 4 stops only because the native winner input is unavailable")) {
        return false;
    }
    if (!expect((*runtime.state().ruinStateFlagsA810)[0]
                    && afterFailure.has_value()
                    && afterFailure->queue.activeEventIndex == 99
                    && globalsAfterFailure.pendingSetGameEndEventCheck.has_value()
                    && globalsAfterFailure.pendingSetGameEndEventCheck->selector == 4,
                "A810 and exact selector-4 continuation survive the unavailable winner input")) {
        return false;
    }

    engine::GameEngineRuntime restoredRuntime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(restoredRuntime.restoreNativeGameGlobals(globalsAfterFailure),
                "GameEngineGlobalsSnapshot restores the pending SetGameEnd continuation")) {
        return false;
    }
    if (!expect(restoredRuntime.mapRuntime().restoreNativeStateDataSnapshot(states) ==
                    game::NativeStateDataSnapshotStatus::success
                && restoredRuntime.mapRuntime().restoreNativeBaseDataSnapshot(bases) ==
                    game::NativeBaseDataSnapshotStatus::success
                && restoredRuntime.mapRuntime().restoreNativeArmyDataSnapshot(
                    emptyNativeArmySnapshot()),
                "the matching GameWorld STATE_DATA/BASE_DATA/ARMY_DATA snapshots are restored separately")) {
        return false;
    }
    const auto restoredEvents = restoredRuntime.copyNativeScriptEventSnapshot();
    if (!expect(restoredEvents.has_value()
                    && restoredRuntime.copyNativeGameGlobals()
                           .pendingSetGameEndEventCheck.has_value(),
                "the restored runtime retains both Script queue and pending selector state")) {
        return false;
    }

    restoredRuntime.state().stateLoopGateA850 = -1;
    auto releasedQueue = *restoredEvents;
    releasedQueue.queue.activeEventIndex = -1;
    releasedQueue.queue.pendingEventIndices.fill(-1);
    restoredRuntime.restoreNativeScriptEventSnapshot(releasedQueue);
    const auto resumed = restoredRuntime.runNativeSetGameEndPass(predicateHost);
    const auto afterResume = restoredRuntime.copyNativeScriptEventSnapshot();
    const auto globalsAfterResume = restoredRuntime.copyNativeGameGlobals();

    return expect(static_cast<bool>(resumed)
                    && resumed.states[0].selector4EventCheck.has_value()
                    && resumed.states[0].selector4EventCheck->status ==
                        script::ScriptEventCheckStatus::reserved_active
                    && resumed.states[0].selector7EventCheck.has_value()
                    && resumed.states[0].selector7EventCheck->status ==
                        script::ScriptEventCheckStatus::queued,
                "retry resumes selector 4 and then executes selector 7 in native order")
        && expect(afterResume.has_value()
                    && afterResume->queue.activeEventIndex == 0
                    && afterResume->queue.pendingEventIndices[0] == 1
                    && !globalsAfterResume.pendingSetGameEndEventCheck.has_value(),
                "both reservations complete and the selector continuation is cleared");
}
bool testNativeSetGameEndUsesReserveScriptFallbackForSelectorSeven() {
    using namespace game::base_data_native_snapshot_detail;

    auto bases = makeComputerInroadBaseDataSnapshot(0u, 0, 1, 100);
    auto states = makeComputerInroadStateDataSnapshot();
    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(runtime.mapRuntime().restoreNativeStateDataSnapshot(states) ==
                    game::NativeStateDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) ==
                    game::NativeBaseDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeArmyDataSnapshot(
                    emptyNativeArmySnapshot()),
                "selector-7 full-queue fixture imports complete state/base/army data")) {
        return false;
    }

    runtime.state().enteredStateMaskA7EC = 0x01u;
    runtime.state().stateLoopGateA850 = -1;
    runtime.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{false, false, false, false}};

    script::ScriptEventRuntimeSnapshot events{};
    events.queue.activeEventIndex = 99;
    events.queue.pendingEventIndices.fill(99);
    events.queue.pendingEventIndices[0] = -1;
    auto selector4 = makeNativeTimerEventDescriptor(4, 4, 0, 0);
    selector4[19] = 0;
    auto selector7 = makeNativeTimerEventDescriptor(4, 7, 0, 0);
    selector7[19] = 0;
    events.descriptorTable.descriptors = {selector4, selector7};
    runtime.restoreNativeScriptEventSnapshot(events);

    RecordingGameEngineScriptEventHost predicateHost;
    const auto result = runtime.runNativeSetGameEndPass(predicateHost);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    const auto globals = runtime.copyNativeGameGlobals();

    return expect(static_cast<bool>(result)
                    && result.states[0].selector4EventCheck.has_value()
                    && result.states[0].selector4EventCheck->status ==
                        script::ScriptEventCheckStatus::queued
                    && result.states[0].selector7EventCheck.has_value()
                    && result.states[0].selector7EventCheck->status ==
                        script::ScriptEventCheckStatus::reserved_active
                    && result.states[0].selector7EventCheck->queueFullFallbackUsed,
                "selector 4 fills the last slot and selector 7 uses the native direct-activation fallback")
        && expect(after.has_value()
                    && after->queue.activeEventIndex == 1
                    && after->queue.pendingEventIndices[0] == 0
                    && std::all_of(
                        after->queue.pendingEventIndices.begin() + 1,
                        after->queue.pendingEventIndices.end(),
                        [](std::int32_t value) { return value == 99; }),
                "selector 7 replaces the active script while preserving all sixteen pending words")
        && expect(!globals.pendingSetGameEndEventCheck.has_value(),
                "a native queue-full fallback completes SetGameEnd without retaining a retry continuation");
}
bool testNativeSetGameEndUsesReserveScriptFallbackForBothFullQueueSelectors() {
    using namespace game::base_data_native_snapshot_detail;

    auto bases = makeComputerInroadBaseDataSnapshot(0u, 0, 1, 100);
    auto states = makeComputerInroadStateDataSnapshot();
    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(runtime.mapRuntime().restoreNativeStateDataSnapshot(states) ==
                    game::NativeStateDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) ==
                    game::NativeBaseDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeArmyDataSnapshot(
                    emptyNativeArmySnapshot()),
                "two-fallback SetGameEnd fixture imports complete state/base/army data")) {
        return false;
    }

    runtime.state().enteredStateMaskA7EC = 0x01u;
    runtime.state().stateLoopGateA850 = -1;
    runtime.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{false, false, false, false}};

    script::ScriptEventRuntimeSnapshot events{};
    events.queue.activeEventIndex = 99;
    events.queue.pendingEventIndices.fill(99);
    auto selector4 = makeNativeTimerEventDescriptor(4, 4, 0, 0);
    selector4[19] = 0;
    auto selector7 = makeNativeTimerEventDescriptor(4, 7, 0, 0);
    selector7[19] = 0;
    events.descriptorTable.descriptors = {selector4, selector7};
    runtime.restoreNativeScriptEventSnapshot(events);

    RecordingGameEngineScriptEventHost predicateHost;
    const auto result = runtime.runNativeSetGameEndPass(predicateHost);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    const auto globals = runtime.copyNativeGameGlobals();

    return expect(static_cast<bool>(result)
                    && result.states[0].selector4EventCheck.has_value()
                    && result.states[0].selector4EventCheck->status ==
                        script::ScriptEventCheckStatus::reserved_active
                    && result.states[0].selector4EventCheck->queueFullFallbackUsed
                    && result.states[0].selector7EventCheck.has_value()
                    && result.states[0].selector7EventCheck->status ==
                        script::ScriptEventCheckStatus::reserved_active
                    && result.states[0].selector7EventCheck->queueFullFallbackUsed,
                "with all sixteen slots full, selectors 4 then 7 each use native direct activation")
        && expect(after.has_value()
                    && after->queue.activeEventIndex == 1
                    && after->queue.commandCursor == std::optional<std::int32_t>{0}
                    && after->queue.operationState == -1
                    && after->queue.skipTarget11C == -1
                    && std::all_of(
                        after->queue.pendingEventIndices.begin(),
                        after->queue.pendingEventIndices.end(),
                        [](std::int32_t value) { return value == 99; }),
                "selector 7 replaces selector 4 while every pending queue word remains untouched")
        && expect(!globals.pendingSetGameEndEventCheck.has_value(),
                "two native direct activations complete SetGameEnd without a retry continuation");
}


bool testProcess9ResumesAtSetGameEndWithoutRepeatingTurnEndPrefix() {
    using namespace game::base_data_native_snapshot_detail;

    auto bases = makeComputerInroadBaseDataSnapshot(0u, 0, 1, 100);
    auto states = makeComputerInroadStateDataSnapshot();
    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(runtime.mapRuntime().restoreNativeStateDataSnapshot(states) ==
                    game::NativeStateDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) ==
                    game::NativeBaseDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeArmyDataSnapshot(
                    emptyNativeArmySnapshot()),
                "process-9 continuation fixture imports complete state/base/army data")) {
        return false;
    }

    runtime.state().processSelector = 9;
    runtime.state().enteredStateMaskA7EC = 0x01u;
    runtime.state().stateLoopGateA850 = -1;
    runtime.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{false, false, false, false}};

    RecordingGameEngineScriptEventHost predicateHost;
    const auto firstAttempt = runtime.runNativeSetGameEndPass(predicateHost);
    const auto pendingAfterFailure = runtime.copyNativeGameGlobals();
    if (!expect(!static_cast<bool>(firstAttempt)
                    && firstAttempt.status ==
                        engine::NativeSetGameEndStatus::event_check_failed
                    && firstAttempt.failedSelector == 4
                    && pendingAfterFailure.pendingSetGameEndEventCheck.has_value()
                    && pendingAfterFailure.pendingSetGameEndEventCheck->selector == 4,
                "missing Script snapshot pauses after the SetGameEnd prefix and records selector 4")) {
        return false;
    }

    script::ScriptEventRuntimeSnapshot events{};
    events.queue.activeEventIndex = -1;
    events.queue.deferredStartIndex = -1;
    auto selector4 = makeNativeTimerEventDescriptor(4, 4, 0, 0);
    selector4[19] = 0;
    auto selector7 = makeNativeTimerEventDescriptor(4, 7, 0, 0);
    selector7[19] = 0;
    events.descriptorTable.descriptors = {selector4, selector7};
    runtime.restoreNativeScriptEventSnapshot(events);
    runtime.bombItemRuntimeState().restoreRawFields({
        static_cast<std::uint8_t>(0),
        std::array<std::int32_t, 2>{{0, 0}},
        -1
    });

    RecordingGamePlayProcess9Host host;
    struct ResumeContext {
        engine::GameEngineRuntime* runtime;
        RecordingGameEngineScriptEventHost* predicateHost;
    };
    ResumeContext context{&runtime, &predicateHost};
    host.gameEndCallbackContext = &context;
    host.gameEndCallback = [](void* opaque) {
        auto& resume = *static_cast<ResumeContext*>(opaque);
        return static_cast<bool>(
            resume.runtime->runNativeSetGameEndPass(*resume.predicateHost));
    };

    const auto resumed = runtime.runGamePlayProcess9(
        battle::NativeBattleSlice::armv7, false, host);
    const auto globalsAfterResume = runtime.copyNativeGameGlobals();

    return expect(static_cast<bool>(resumed)
                    && !resumed.logicalTurnEndCalled
                    && !resumed.computerUpdateCalled
                    && !resumed.gameEndTransitionScheduled
                    && runtime.state().processSelector == 9,
                "the resumed process-9 frame completes from SetGameEnd without replaying earlier native stages")
        && expect(host.calls == std::vector<std::string>{
                    "set-game-end", "bombard", "lava", "war-info"},
                  "continuation skips Character/Computer/TurnEndFunc and resumes at Bombard/Lava/WarInfo")
        && expect(!globalsAfterResume.pendingSetGameEndEventCheck.has_value(),
                  "successful resumed EventCheck pair clears its sidecar continuation");
}

bool testProcess9RejectsSuccessfulHostWithPendingSetGameEndContinuation() {
    using namespace game::base_data_native_snapshot_detail;

    auto bases = makeComputerInroadBaseDataSnapshot(0u, 0, 1, 100);
    auto states = makeComputerInroadStateDataSnapshot();
    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(runtime.mapRuntime().restoreNativeStateDataSnapshot(states) ==
                    game::NativeStateDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) ==
                    game::NativeBaseDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeArmyDataSnapshot(
                    emptyNativeArmySnapshot()),
                "pending SetGameEnd guard fixture imports complete state/base/army data")) {
        return false;
    }

    runtime.state().processSelector = 9;
    runtime.state().enteredStateMaskA7EC = 0x01u;
    runtime.state().stateLoopGateA850 = -1;
    runtime.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{false, false, false, false}};
    RecordingGameEngineScriptEventHost predicateHost;
    const auto pending = runtime.runNativeSetGameEndPass(predicateHost);
    if (!expect(!static_cast<bool>(pending)
                    && pending.status ==
                        engine::NativeSetGameEndStatus::event_check_failed
                    && runtime.hasPendingSetGameEndEventCheck(),
                "missing Script event data leaves a pending selector before process-9 retry")) {
        return false;
    }

    // Deliberately model a faulty adapter: it reports SetGameEnd success but
    // does not consume the runtime-owned pending EventCheck continuation.
    RecordingGamePlayProcess9Host lyingHost;
    lyingHost.gameEndSucceeds = true;
    const auto result = runtime.runGamePlayProcess9(
        battle::NativeBattleSlice::armv7, false, lyingHost);

    return expect(result.status == engine::GamePlayProcess9Status::game_end_failed
                    && !result.gameEndTransitionScheduled
                    && runtime.state().processSelector == 9
                    && runtime.hasPendingSetGameEndEventCheck(),
                "the engine rejects host success while the native continuation is still pending")
        && expect(lyingHost.calls == std::vector<std::string>{"set-game-end"},
                  "a false-positive SetGameEnd adapter cannot enter Bombard/Lava/WarInfo");
}

bool testProcess9RetriesMissingA810WithoutRepeatingTurnEndPrefix() {
    using namespace game::base_data_native_snapshot_detail;

    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(runtime.mapRuntime().restoreNativeArmyDataSnapshot(
                    emptyNativeArmySnapshot())
                && runtime.mapRuntime().stateDataRuntime()
                       .setProcessPassEffectCounter(0, 0, 1),
                "missing-A810 fixture imports the army table and process-pass timer snapshot")) {
        return false;
    }

    runtime.state().processSelector = 9;
    runtime.state().enteredStateMaskA7EC = 0x01u;
    runtime.state().turnCountA7F8 = 7;
    runtime.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{false, false, false, false}};
    // A non--1 gate lets the preceding logical turnEnd complete without
    // requiring the entered-state reinforcement data under test here.
    // The host changes it to -1 only at the SetGameEnd boundary below.
    runtime.state().stateLoopGateA850 = 0;
    runtime.state().scriptTimerFlagsA710 = static_cast<std::uint8_t>(0x03);
    runtime.state().scriptTimerValueA714 = 9;
    runtime.state().rawWordA890 = 17;
    runtime.turnEndCountdownRuntime().restoreSuspendValue(1);
    runtime.bombItemRuntimeState().restoreRawFields({
        static_cast<std::uint8_t>(0),
        std::array<std::int32_t, 2>{{0, 0}},
        -1
    });

    RecordingGameEngineScriptEventHost predicateHost;
    struct RetryContext {
        engine::GameEngineRuntime* runtime;
        RecordingGameEngineScriptEventHost* predicateHost;
        bool publishMissingInputs{false};
        bool setGameEndCallbackCalled{false};
        std::optional<engine::NativeSetGameEndStatus> setGameEndStatus{};
    };
    RetryContext context{&runtime, &predicateHost, false};
    RecordingGamePlayProcess9Host host;
    host.gameEndCallbackContext = &context;
    host.gameEndCallback = [](void* opaque) {
        auto& retry = *static_cast<RetryContext*>(opaque);
        if (retry.publishMissingInputs) {
            retry.runtime->state().ruinStateFlagsA810 =
                std::array<bool, game::kStateCount>{{false, false, false, false}};
            auto states = makeComputerInroadStateDataSnapshot();
            auto bases = makeComputerInroadBaseDataSnapshot(0u, 0, 1, 100);
            if (retry.runtime->mapRuntime().restoreNativeStateDataSnapshot(states) !=
                    game::NativeStateDataSnapshotStatus::success ||
                retry.runtime->mapRuntime().restoreNativeBaseDataSnapshot(bases) !=
                    game::NativeBaseDataSnapshotStatus::success ||
                !retry.runtime->mapRuntime().restoreNativeArmyDataSnapshot(
                    emptyNativeArmySnapshot())) {
                return false;
            }
            script::ScriptEventRuntimeSnapshot events{};
            events.queue.activeEventIndex = -1;
            events.queue.deferredStartIndex = -1;
            auto selector4 = makeNativeTimerEventDescriptor(4, 4, 0, 0);
            selector4[19] = 0;
            auto selector7 = makeNativeTimerEventDescriptor(4, 7, 0, 0);
            selector7[19] = 0;
            events.descriptorTable.descriptors = {selector4, selector7};
            retry.runtime->restoreNativeScriptEventSnapshot(events);
        } else {
            // TurnEndFunc already ran under the non--1 A850 gate above.
            // SetGameEnd now observes the ordinary no-winner sentinel but
            // lacks A810; the continuation restores A810 without rerunning
            // Character/AI/TurnEndFunc.
            retry.runtime->state().stateLoopGateA850 = -1;
            retry.runtime->state().ruinStateFlagsA810.reset();
        }
        retry.setGameEndCallbackCalled = true;
        const auto result =
            retry.runtime->runNativeSetGameEndPass(*retry.predicateHost);
        retry.setGameEndStatus = result.status;
        return static_cast<bool>(result);
    };

    const auto first = runtime.runGamePlayProcess9(
        battle::NativeBattleSlice::armv7, false, host);
    const bool phasePendingAfterFirst =
        runtime.hasPendingProcess9SetGameEndPhase();
    const std::string firstStatusDetail =
        "missing-A810 frame: process9=" +
        std::to_string(static_cast<int>(first.status)) +
        " turnEnd=" + std::to_string(static_cast<int>(first.turnEnd.status)) +
        " logical=" + std::to_string(static_cast<int>(first.logicalTurnEnd.status)) +
        " nativeSetGameEnd=" +
        (context.setGameEndStatus.has_value()
            ? std::to_string(static_cast<int>(*context.setGameEndStatus))
            : std::string("not-called"));
    const bool statusIsGameEndFailure = expect(
        first.status == engine::GamePlayProcess9Status::game_end_failed,
        firstStatusDetail);
    const bool logicalTurnEndRan = expect(first.logicalTurnEndCalled,
        "missing-A810 fixture must complete the preceding logical turnEnd");
    const bool computerUpdateRan = expect(first.computerUpdateCalled,
        "missing-A810 fixture must complete the preceding Computer update");
    const bool callbackWasReached = expect(context.setGameEndCallbackCalled,
        "process 9 must reach the SetGameEnd callback after its completed prefix");
    const bool retryPhaseSaved = expect(phasePendingAfterFirst,
        "failed SetGameEnd must persist process-9 continuation phase");
    const bool noSelectorContinuation = expect(
        !runtime.hasPendingSetGameEndEventCheck(),
        "missing A810 must fail before an individual EventCheck selector is pending");
    if (!statusIsGameEndFailure || !logicalTurnEndRan || !computerUpdateRan ||
        !callbackWasReached || !retryPhaseSaved || !noSelectorContinuation) {
        return false;
    }

    context.publishMissingInputs = true;
    const auto second = runtime.runGamePlayProcess9(
        battle::NativeBattleSlice::armv7, false, host);

    return expect(static_cast<bool>(second)
                    && !second.logicalTurnEndCalled
                    && !second.computerUpdateCalled
                    && !runtime.hasPendingProcess9SetGameEndPhase(),
                "the next frame retries missing A810 without rerunning Computer or TurnEndFunc")
        && expect(host.calls == std::vector<std::string>{
                    "character", "computer", "sound-3", "event-4-1-0-0",
                    "turn-end-bombard", "script-value-10", "event-check-5",
                    "set-game-end", "set-game-end", "bombard", "lava", "war-info"},
                  "only the first SetGameEnd failure runs Character/AI/TurnEndFunc; the retry continues with Bombard/Lava/WarInfo");
}

bool testNativeSetGameEndSkipsRuinedStatesAndFailsClosedOnMissingArmyRows() {
    engine::GameEngineRuntime alreadyRuined(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    alreadyRuined.state().enteredStateMaskA7EC = 0x01u;
    alreadyRuined.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{true, false, false, false}};
    script::ScriptEventRuntimeSnapshot emptyEvents{};
    alreadyRuined.restoreNativeScriptEventSnapshot(emptyEvents);
    RecordingGameEngineScriptEventHost predicateHost;
    const auto skipped = alreadyRuined.runNativeSetGameEndPass(predicateHost);
    if (!expect(static_cast<bool>(skipped)
                    && skipped.newlyRuinedStateCount == 0u
                    && skipped.states[0].entered
                    && skipped.states[0].alreadyRuined
                    && !skipped.states[0].soldierCount.has_value(),
                "already-ruined entered state is skipped without reading incomplete BASE/ARMY data")) {
        return false;
    }

    auto bases = makeComputerInroadBaseDataSnapshot(0u, 0, 1, 100);
    auto states = makeComputerInroadStateDataSnapshot();
    engine::GameEngineRuntime incomplete(game::MapState{}, 0);
    if (!expect(incomplete.mapRuntime().restoreNativeStateDataSnapshot(states) ==
                    game::NativeStateDataSnapshotStatus::success
                && incomplete.mapRuntime().restoreNativeBaseDataSnapshot(bases) ==
                    game::NativeBaseDataSnapshotStatus::success,
                "missing-army fixture retains complete BASE_DATA and STATE_DATA")) {
        return false;
    }
    incomplete.state().enteredStateMaskA7EC = 0x01u;
    incomplete.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{false, false, false, false}};
    const auto missing = incomplete.runNativeSetGameEndPass(predicateHost);
    return expect(!static_cast<bool>(missing)
                      && missing.status ==
                         engine::NativeSetGameEndStatus::soldier_total_unavailable
                      && missing.failedStateIndex == 0
                      && missing.newlyRuinedStateCount == 0u
                      && incomplete.state().ruinStateFlagsA810.has_value()
                      && !(*incomplete.state().ruinStateFlagsA810)[0],
                  "missing ARMY_DATA rows leave the ruin flag untouched instead of guessing zero soldiers");
}

bool testEngineScriptEventCheckCommitsOneShotIntoLosslessRawDescriptor() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().stateLoopGateA850 = -1;
    runtime.state().turnCountA7F8 = 0;
    runtime.state().scriptTimerFlagsA710 = static_cast<std::uint8_t>(0);
    runtime.state().scriptTimerValueA714 = 0;

    script::ScriptEventRuntimeSnapshot snapshot{};
    auto original =
        makeNativeTimerEventDescriptor(5, 0, 0, 0);
    original[6] = 1; // Force the injected ConditionCheck path.
    snapshot.descriptorTable.descriptors.push_back(original);
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    RecordingGameEngineScriptEventHost host;
    host.appearance = {true};
    script::ScriptEventCheckRequest request{};
    request.eventType = 5;
    request.descriptorSelector = 0;

    const auto result = runtime.runScriptEventCheck(request, host);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    if (!expect(result.status == script::ScriptEventCheckStatus::reserved_active
                    && result.matchedEventIndex == std::optional<std::size_t>{0}
                    && result.timerDescriptorMutated,
                "engine EventCheck reserves the first passing descriptor")) {
        return false;
    }
    if (!expect(after.has_value()
                    && after->queue.activeEventIndex == 0
                    && after->queue.commandCursor == std::optional<std::int32_t>{0},
                "the engine owns the same active queue state that EventCheck mutates")) {
        return false;
    }

    auto expected = original;
    expected[24] = 1;
    return expect(after->descriptorTable.descriptors.size() == 1
                      && after->descriptorTable.descriptors[0] == expected,
                  "one-shot +0x24 is committed while all other 29 raw descriptor bytes are preserved")
        && expect(host.appearanceCalls == std::vector<std::size_t>{0}
                      && host.sawRawDescriptorBytes
                      && host.sawAppearanceBytes,
                  "injected IsEventAppear receives the original raw +0x06/+0x07 descriptor bytes");
}


bool testEngineScriptEventCheckCommitsIntervalTargetAndOneShotToOwnedDescriptorTable() {
    engine::GameEngineRuntime source(game::MapState{}, 0);
    source.state().stateLoopGateA850 = -1;
    source.state().scriptTimerFlagsA710 = std::uint8_t{0};
    source.state().scriptTimerValueA714 = 0;

    script::ScriptEventRuntimeSnapshot initial{};
    auto timerDescriptor = makeNativeTimerEventDescriptor(5, 0, 0, 0);
    timerDescriptor[6] = 0; // Native IsEventAppear unconditional-success fast path.
    timerDescriptor[20] = 2; // Signed BE16 repeat interval = +2.
    timerDescriptor[21] = 1; // Repeating timer.
    // Count-down threshold is ceil(0 / 30) = 0. Target 0 passes, then the
    // native interval subtracts two, wraps target to -2 and marks +0x24 fired.
    auto opaqueDescriptor = makeNativeTimerEventDescriptor(4, 1, 0x1234, 0);
    opaqueDescriptor.fill(0xD7);
    initial.descriptorTable.descriptors = {
        timerDescriptor, opaqueDescriptor
    };
    source.restoreNativeScriptEventSnapshot(initial);

    RecordingGameEngineScriptEventHost predicateHost;
    script::ScriptEventCheckRequest request{};
    request.eventType = 5;
    request.descriptorSelector = 0;
    const auto checked = source.runScriptEventCheck(request, predicateHost);
    const auto live = source.copyNativeScriptEventSnapshot();
    if (!expect(checked.status == script::ScriptEventCheckStatus::reserved_active
                    && checked.matchedEventIndex == std::optional<std::size_t>{0}
                    && checked.timerDescriptorMutated,
                "the engine-owned type-5 repeating timer is matched and reserved")) {
        return false;
    }
    if (!expect(predicateHost.appearanceCalls.empty(),
                "raw descriptor +0x06 == 0 bypasses the injected IsEventAppear host")) {
        return false;
    }
    if (!expect(live.has_value()
                    && live->descriptorTable.descriptors.size() == 2
                    && live->queue.activeEventIndex == 0,
                "EventCheck commits the loaded descriptor table and queue into the engine-owned Script snapshot")) {
        return false;
    }

    auto expectedTimer = timerDescriptor;
    expectedTimer[22] = 0xFFu;
    expectedTimer[23] = 0xFEu;
    expectedTimer[24] = 1u;
    if (!expect(live->descriptorTable.descriptors[0] == expectedTimer
                    && live->descriptorTable.descriptors[1] == opaqueDescriptor,
                "only native timer +0x22/+0x24 bytes change; every other descriptor byte stays lossless")) {
        return false;
    }

    const auto globals = source.copyNativeGameGlobals();
    engine::GameEngineRuntime restored(game::MapState{}, 0);
    if (!expect(restored.restoreNativeGameGlobals(globals),
                "the Game globals snapshot accepts the owned mutated Script descriptor state")) {
        return false;
    }
    const auto afterRestore = restored.copyNativeScriptEventSnapshot();
    return expect(afterRestore.has_value()
                      && afterRestore->descriptorTable.descriptors ==
                          live->descriptorTable.descriptors
                      && afterRestore->queue.activeEventIndex == 0,
                  "mutated timer target/fired bytes and queue state survive GameEngine globals copy/restore");
}

bool testEngineScriptEventSnapshotRoundTripsThroughNativeGameGlobals() {
    engine::GameEngineRuntime source(game::MapState{}, 0);
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 7;
    snapshot.queue.pendingEventIndices[0] = 9;
    snapshot.queue.pendingEventIndices[1] = 11;
    snapshot.queue.commandCursor = 4;
    snapshot.queue.operationState = 18;
    snapshot.queue.deferredStartIndex = 13;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;
    snapshot.eventFlags.group0[7] = 0xA5A55A5Au;
    snapshot.eventFlags.group1[0] = 0x80000001u;
    snapshot.eventFlags.group2[15] = 0xFEDCBA98u;
    snapshot.scriptSubstitutionSlots[0] = -1234567;
    snapshot.scriptSubstitutionSlots[19] = 0;
    auto first = makeNativeTimerEventDescriptor(5, 2, 0x1234, 1);
    auto second = makeNativeTimerEventDescriptor(4, 1, 0x270F, 0);
    second[0] = 0x10;
    second[29] = 0xFE;
    snapshot.descriptorTable.descriptors = {first, second};
    source.state().enteredStateMaskA7EC = 0x0Bu;
    source.state().ruinStateFlagsA810 =
        std::array<bool, 4>{{false, true, false, true}};
    source.restoreNativeScriptEventSnapshot(snapshot);

    const auto globals = source.copyNativeGameGlobals();
    engine::GameEngineRuntime restored(game::MapState{}, 0);
    restored.restoreNativeGameGlobals(globals);
    const auto copied = restored.copyNativeScriptEventSnapshot();
    const auto restoredGlobals = restored.copyNativeGameGlobals();
    return expect(restoredGlobals.game.enteredStateMaskA7EC ==
                      std::optional<std::uint32_t>{0x0Bu}
                      && restoredGlobals.game.ruinStateFlagsA810 ==
                          std::optional<std::array<bool, 4>>{
                              std::array<bool, 4>{{false, true, false, true}}},
                  "GameEngineGlobalsSnapshot preserves the selected-state mask and four ruin bytes across suspend copy/restore")
        && expect(copied.has_value()
                      && copied->queue.activeEventIndex == 7
                      && copied->queue.pendingEventIndices[0] == 9
                      && copied->queue.pendingEventIndices[1] == 11
                      && copied->queue.commandCursor == std::optional<std::int32_t>{4}
                      && copied->queue.operationState == 18
                      && copied->queue.deferredStartIndex == 13,
                  "GameEngineGlobalsSnapshot preserves the complete bounded Script queue state")
        && expect(copied->descriptorTable.descriptors ==
                      snapshot.descriptorTable.descriptors,
                  "GameEngineGlobalsSnapshot preserves every raw byte of each 30-byte loaded descriptor")
        && expect(copied->eventFlags.group0 == snapshot.eventFlags.group0
                      && copied->eventFlags.group1 == snapshot.eventFlags.group1
                      && copied->eventFlags.group2 == snapshot.eventFlags.group2,
                  "GameEngineGlobalsSnapshot preserves all 25 native EventFlag words across suspend copy/restore")
        && expect(copied->scriptSubstitutionSlots ==
                      snapshot.scriptSubstitutionSlots
                      && copied->scriptSubstitutionSlots[0] ==
                          std::optional<std::int32_t>{-1234567}
                      && copied->scriptSubstitutionSlots[19] ==
                          std::optional<std::int32_t>{0}
                      && !copied->scriptSubstitutionSlots[1].has_value(),
                  "GameEngineGlobalsSnapshot preserves signed values, known zero and unknown Script +0x78 slots");
}

bool testEngineScriptEventWinnerAndQueueFullKeepNativeOneShotMutation() {
    auto makeRuntime = []() {
        engine::GameEngineRuntime runtime(game::MapState{}, 0);
        runtime.state().stateLoopGateA850 = -1;
        runtime.state().scriptTimerFlagsA710 = static_cast<std::uint8_t>(0);
        runtime.state().scriptTimerValueA714 = 0;
        script::ScriptEventRuntimeSnapshot snapshot{};
        snapshot.queue.activeEventIndex = 22;
        for (std::size_t slot = 0;
             slot < snapshot.queue.pendingEventIndices.size(); ++slot) {
            snapshot.queue.pendingEventIndices[slot] =
                static_cast<std::int32_t>(100 + slot);
        }
        snapshot.descriptorTable.descriptors.push_back(
            makeNativeTimerEventDescriptor(5, 0, 0, 0));
        runtime.restoreNativeScriptEventSnapshot(snapshot);
        return runtime;
    };

    auto runtime = makeRuntime();
    RecordingGameEngineScriptEventHost host;
    host.appearance = {true};
    script::ScriptEventCheckRequest request{};
    request.eventType = 5;
    request.descriptorSelector = 0;

    // Game +0xA850 != -1 is the native winner-present condition.
    runtime.state().stateLoopGateA850 = 0;
    const auto winner = runtime.runScriptEventCheck(request, host);
    auto after = runtime.copyNativeScriptEventSnapshot();
    if (!expect(winner.status == script::ScriptEventCheckStatus::winner_present
                    && after.has_value()
                    && after->descriptorTable.descriptors[0][24] == 1
                    && after->queue.activeEventIndex == 22,
                "one-shot descriptor mutation is retained even when hasWinner suppresses reservation")) {
        return false;
    }

    runtime = makeRuntime();
    runtime.state().stateLoopGateA850 = -1;
    runtime.state().dialogExceptionValue = 2;
    const auto full = runtime.runScriptEventCheck(request, host);
    after = runtime.copyNativeScriptEventSnapshot();
    bool queuedIndicesPreserved = after.has_value();
    if (after.has_value()) {
        for (std::size_t slot = 0;
             slot < after->queue.pendingEventIndices.size(); ++slot) {
            if (after->queue.pendingEventIndices[slot] !=
                static_cast<std::int32_t>(100u + slot)) {
                queuedIndicesPreserved = false;
                break;
            }
        }
    }
    return expect(full.status ==
                      script::ScriptEventCheckStatus::reserved_active
                      && full.queueFullFallbackUsed
                      && full.tutorialMessageNo == 4
                      && host.tutorialMessageNumbers == std::vector<std::int32_t>{4}
                      && after.has_value()
                      && after->queue.tutorialEventIndexB44 == 0
                      && after->descriptorTable.descriptors[0][24] == 1,
                  "one-shot descriptor mutation is committed before native direct activation")
        && expect(after->queue.activeEventIndex == 0
                      && after->queue.commandCursor == std::optional<std::int32_t>{0}
                      && after->queue.operationState == -1
                      && after->queue.skipTarget11C == -1,
                  "queue-full fallback replaces the active event and resets the native Script cursor/state")
        && expect(queuedIndicesPreserved,
                  "native direct activation leaves all sixteen queued indices untouched");
}

bool testEngineScriptEventCheckRequiresLoadedSnapshotAndOwnedWinnerState() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingGameEngineScriptEventHost host;
    script::ScriptEventCheckRequest request{};
    request.eventType = 4;
    request.descriptorSelector = 0;
    const auto noSnapshot = runtime.runScriptEventCheck(request, host);
    if (!expect(noSnapshot.status ==
                    script::ScriptEventCheckStatus::script_snapshot_unavailable,
                "EventCheck cannot invent a loaded descriptor list")) {
        return false;
    }

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.descriptorTable.descriptors.push_back(
        makeNativeTimerEventDescriptor(4, 0, 0, 0));
    runtime.restoreNativeScriptEventSnapshot(snapshot);
    runtime.state().stateLoopGateA850.reset();
    host.appearance = {true};
    const auto noWinnerState = runtime.runScriptEventCheck(request, host);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    return expect(noWinnerState.status ==
                      script::ScriptEventCheckStatus::unknown_winner_state
                      && after.has_value()
                      && after->queue.activeEventIndex == -1,
                  "missing Game +0xA850 does not default hasWinner to false or activate an event");
}


bool testEngineScriptEventTypeFourUsesOwnedTurnAndWinnerGlobals() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().turnCountA7F8 = 5;
    runtime.state().stateLoopGateA850 = -1;

    script::ScriptEventRuntimeSnapshot snapshot{};
    auto raw = makeNativeTimerEventDescriptor(4, 1, 0, 0);
    raw[19] = 0;
    raw[20] = 5;
    snapshot.descriptorTable.descriptors.push_back(raw);
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    RecordingGameEngineScriptEventHost host;
    host.appearance = {false}; // Raw +6==0 must win before this host result.
    script::ScriptEventCheckRequest request{};
    request.eventType = 4;
    request.descriptorSelector = 1;
    request.hasWinner = true; // deliberately conflicts with engine +0xA850
    request.turnCount = 99;   // deliberately conflicts with engine +0xA7F8

    const auto result = runtime.runScriptEventCheck(request, host);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    return expect(result.status == script::ScriptEventCheckStatus::reserved_active
                      && result.matchedEventIndex == std::optional<std::size_t>{0},
                  "type-four selector one matches using engine-owned displayed turn count")
        && expect(after.has_value() && after->queue.activeEventIndex == 0,
                  "engine +0xA850 == -1 supplies hasWinner=false despite caller's conflicting value")
        && expect(host.appearanceCalls.empty()
                      && !host.sawRawDescriptorBytes,
                  "native +6==0 appearance succeeds without invoking IsEventAppear host");
}


bool testEngineScriptEventCheckZeroAppearanceBypassesUnknownHost() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().stateLoopGateA850 = -1;
    runtime.state().turnCountA7F8 = 0;
    runtime.state().scriptTimerFlagsA710 = static_cast<std::uint8_t>(0);
    runtime.state().scriptTimerValueA714 = 0;

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.descriptorTable.descriptors.push_back(
        makeNativeTimerEventDescriptor(5, 0, 0, 0));
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    RecordingGameEngineScriptEventHost host;
    host.appearance = {std::nullopt};
    script::ScriptEventCheckRequest request{};
    request.eventType = 5;
    request.descriptorSelector = 0;

    const auto result = runtime.runScriptEventCheck(request, host);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    return expect(result.status == script::ScriptEventCheckStatus::reserved_active
                      && result.matchedEventIndex == std::optional<std::size_t>{0}
                      && after.has_value()
                      && after->descriptorTable.descriptors[0][24] == 1,
                  "raw +6==0 takes IsEventAppear's immediate-success branch despite a host nullopt")
        && expect(host.appearanceCalls.empty(),
                  "the host is not queried for an unconditional raw appearance descriptor");
}

bool testEngineScriptEventCheckConditionalAppearanceStillUsesHost() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().stateLoopGateA850 = -1;
    runtime.state().turnCountA7F8 = 5;

    script::ScriptEventRuntimeSnapshot snapshot{};
    auto raw = makeNativeTimerEventDescriptor(4, 1, 5, 0);
    raw[6] = 1;
    snapshot.descriptorTable.descriptors.push_back(raw);
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    script::ScriptEventCheckRequest request{};
    request.eventType = 4;
    request.descriptorSelector = 1;

    RecordingGameEngineScriptEventHost falseHost;
    falseHost.appearance = {false};
    const auto falseResult = runtime.runScriptEventCheck(request, falseHost);
    if (!expect(falseResult.status == script::ScriptEventCheckStatus::not_found
                    && falseHost.appearanceCalls == std::vector<std::size_t>{0}
                    && falseHost.sawRawDescriptorBytes
                    && falseHost.sawAppearanceBytes,
                "nonzero raw +6 calls IsEventAppear and honors a false host result")) {
        return false;
    }

    RecordingGameEngineScriptEventHost unknownHost;
    unknownHost.appearance = {std::nullopt};
    const auto unknownResult = runtime.runScriptEventCheck(request, unknownHost);
    return expect(unknownResult.status ==
                      script::ScriptEventCheckStatus::unknown_appearance_result,
                  "nonzero raw +6 preserves explicit unknown-predicate failure")
        && expect(unknownHost.appearanceCalls == std::vector<std::size_t>{0}
                      && unknownHost.sawRawDescriptorBytes,
                  "conditional appearance passes the raw descriptor to its host");
}

bool testEngineScriptEventCheckUsesOwnedFlagForConditionType1True() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().stateLoopGateA850 = -1;
    runtime.state().turnCountA7F8 = 5;

    script::ScriptEventRuntimeSnapshot snapshot{};
    auto raw = makeNativeTimerEventDescriptor(4, 1, 0, 0);
    raw[6] = 1;
    raw[7] = 1;
    raw[8] = 0;
    raw[9] = 11;
    raw[10] = 0x80; // group 0, expected set.
    raw[19] = 0;
    raw[20] = 5;
    snapshot.descriptorTable.descriptors.push_back(raw);
    snapshot.eventFlags.group0[0] = 1u << 11u;
    const auto originalFlags = snapshot.eventFlags;
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    RecordingGameEngineScriptEventHost host;
    host.appearance = {std::nullopt};
    script::ScriptEventCheckRequest request{};
    request.eventType = 4;
    request.descriptorSelector = 1;

    const auto result = runtime.runScriptEventCheck(request, host);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    return expect(result.status == script::ScriptEventCheckStatus::reserved_active
                      && result.matchedEventIndex == std::optional<std::size_t>{0},
                  "EventCheck category 1 reads the engine-owned group-0 bit and reserves the event")
        && expect(host.appearanceCalls.empty(),
                  "native ConditionCheck category 1 does not call an external appearance host")
        && expect(after.has_value()
                      && after->eventFlags.group0 == originalFlags.group0
                      && after->eventFlags.group1 == originalFlags.group1
                      && after->eventFlags.group2 == originalFlags.group2,
                  "EventCheck operation 3 leaves all 25 engine-owned EventFlag words unchanged");
}

bool testEngineScriptEventCheckConditionType1UsesGroup2AndNativeInvalidZero() {
    engine::GameEngineRuntime groupTwoRuntime(game::MapState{}, 0);
    groupTwoRuntime.state().stateLoopGateA850 = -1;
    groupTwoRuntime.state().turnCountA7F8 = 5;

    script::ScriptEventRuntimeSnapshot groupTwoSnapshot{};
    auto groupTwoRaw = makeNativeTimerEventDescriptor(4, 1, 0, 0);
    groupTwoRaw[6] = 1;
    groupTwoRaw[7] = 1;
    groupTwoRaw[8] = 0x01;
    groupTwoRaw[9] = 0xFF; // group-2 bit 511
    groupTwoRaw[10] = 0x82; // group 2, expected set.
    groupTwoRaw[19] = 0;
    groupTwoRaw[20] = 5;
    groupTwoSnapshot.descriptorTable.descriptors.push_back(groupTwoRaw);
    groupTwoSnapshot.eventFlags.group2[15] = 0x80000000u;
    const auto originalFlags = groupTwoSnapshot.eventFlags;
    groupTwoRuntime.restoreNativeScriptEventSnapshot(groupTwoSnapshot);

    RecordingGameEngineScriptEventHost groupTwoHost;
    groupTwoHost.appearance = {std::nullopt};
    script::ScriptEventCheckRequest request{};
    request.eventType = 4;
    request.descriptorSelector = 1;
    const auto groupTwoResult =
        groupTwoRuntime.runScriptEventCheck(request, groupTwoHost);
    const auto groupTwoAfter =
        groupTwoRuntime.copyNativeScriptEventSnapshot();
    if (!expect(groupTwoResult.status ==
                    script::ScriptEventCheckStatus::reserved_active
                    && groupTwoResult.matchedEventIndex ==
                        std::optional<std::size_t>{0}
                    && groupTwoHost.appearanceCalls.empty(),
                "engine EventCheck reads group-2 bit 511 directly without the predicate host")) {
        return false;
    }
    if (!expect(groupTwoAfter.has_value()
                    && groupTwoAfter->eventFlags.group0 == originalFlags.group0
                    && groupTwoAfter->eventFlags.group1 == originalFlags.group1
                    && groupTwoAfter->eventFlags.group2 == originalFlags.group2,
                "group-2 condition check leaves every EventFlag word unchanged")) {
        return false;
    }

    engine::GameEngineRuntime invalidRuntime(game::MapState{}, 0);
    invalidRuntime.state().stateLoopGateA850 = -1;
    invalidRuntime.state().turnCountA7F8 = 5;
    script::ScriptEventRuntimeSnapshot invalidSnapshot{};
    auto invalidRaw = makeNativeTimerEventDescriptor(4, 1, 0, 0);
    invalidRaw[6] = 1;
    invalidRaw[7] = 1;
    invalidRaw[8] = 0;
    invalidRaw[9] = 0; // valid bit index, invalid group selector follows.
    invalidRaw[10] = 0x03; // group 3, high bit clear => expect EventFlag zero.
    invalidRaw[19] = 0;
    invalidRaw[20] = 5;
    invalidSnapshot.descriptorTable.descriptors.push_back(invalidRaw);
    invalidRuntime.restoreNativeScriptEventSnapshot(invalidSnapshot);

    RecordingGameEngineScriptEventHost invalidHost;
    invalidHost.appearance = {std::nullopt};
    const auto invalidResult =
        invalidRuntime.runScriptEventCheck(request, invalidHost);
    return expect(invalidResult.status ==
                      script::ScriptEventCheckStatus::reserved_active
                      && invalidResult.matchedEventIndex ==
                          std::optional<std::size_t>{0},
                  "native invalid group returns EventFlag zero and matches expected-clear bit")
        && expect(invalidHost.appearanceCalls.empty(),
                  "invalid native group is still handled locally, not mistaken for unknown host state");
}

bool testGetAliveStateCountUsesOnlySelectedStatesAndRequiresOwnedRuinFlags() {
    const std::array<bool, 4> ruinFlags{{false, true, false, true}};
    return expect(script::evaluateGetAliveStateCount(
                      std::optional<std::uint32_t>{0x07u}, ruinFlags) ==
                      std::optional<std::int32_t>{2},
                  "alive count includes selected states 0 and 2 whose ruin flags are false")
        && expect(script::evaluateGetAliveStateCount(
                      std::optional<std::uint32_t>{0x02u}, ruinFlags) ==
                      std::optional<std::int32_t>{0},
                  "a selected ruined state is not counted alive")
        && expect(script::evaluateGetAliveStateCount(
                      std::optional<std::uint32_t>{0x01u}, std::nullopt) ==
                      std::nullopt,
                  "a nonempty selection mask with unknown ruin bytes remains unavailable")
        && expect(script::evaluateGetAliveStateCount(
                      std::optional<std::uint32_t>{0u}, std::nullopt) ==
                      std::optional<std::int32_t>{0}
                      && script::evaluateGetAliveStateCount(
                          std::optional<std::uint32_t>{0x10u}, std::nullopt) ==
                          std::optional<std::int32_t>{0},
                  "zero mask and mask bits above state 3 return zero without reading the ruin array")
        && expect(script::evaluateGetAliveStateCount(
                      std::nullopt, ruinFlags) == std::nullopt,
                  "a missing Game +0xA7EC mask is not fabricated");
}

bool testEngineScriptEventCheckCategoryZeroUsesAliveStateCountAndNativeFalseIsFinal() {
    script::ScriptEventCheckRequest request{};
    request.eventType = 4;
    request.descriptorSelector = 1;

    engine::GameEngineRuntime trueRuntime(game::MapState{}, 0);
    trueRuntime.state().stateLoopGateA850 = -1;
    trueRuntime.state().turnCountA7F8 = 5;
    trueRuntime.state().enteredStateMaskA7EC = 0x07u;
    trueRuntime.state().ruinStateFlagsA810 =
        std::array<bool, 4>{{false, true, false, true}};
    trueRuntime.restoreNativeScriptEventSnapshot(
        makeEngineCategoryZeroEvent(0, 0, 3, 1));
    RecordingGameEngineScriptEventHost unknownHost;
    unknownHost.appearance = {std::nullopt};
    const auto trueResult =
        trueRuntime.runScriptEventCheck(request, unknownHost);
    if (!expect(trueResult.status == script::ScriptEventCheckStatus::reserved_active
                    && trueResult.matchedEventIndex ==
                        std::optional<std::size_t>{0}
                    && unknownHost.appearanceCalls.empty(),
                "engine EventCheck type0/argument0 counts the two live mask-selected states")) {
        return false;
    }

    engine::GameEngineRuntime falseRuntime(game::MapState{}, 0);
    falseRuntime.state().stateLoopGateA850 = -1;
    falseRuntime.state().turnCountA7F8 = 5;
    falseRuntime.state().enteredStateMaskA7EC = 0x03u;
    falseRuntime.state().ruinStateFlagsA810 =
        std::array<bool, 4>{{true, true, false, false}};
    falseRuntime.restoreNativeScriptEventSnapshot(
        makeEngineCategoryZeroEvent(0, 0, 3, 0));
    RecordingGameEngineScriptEventHost hostTrue;
    hostTrue.appearance = {true};
    const auto falseResult =
        falseRuntime.runScriptEventCheck(request, hostTrue);
    return expect(falseResult.status == script::ScriptEventCheckStatus::not_found,
                  "zero alive states fail the native category-0 comparison")
        && expect(hostTrue.appearanceCalls.empty(),
                  "external host true cannot override a fully evaluated native alive-state false");
}

bool testEngineScriptEventCheckCategoryZeroUsesTurnAndPreservesNativeFalse() {
    script::ScriptEventCheckRequest request{};
    request.eventType = 4;
    request.descriptorSelector = 1;

    engine::GameEngineRuntime trueRuntime(game::MapState{}, 0);
    trueRuntime.state().stateLoopGateA850 = -1;
    trueRuntime.state().turnCountA7F8 = 5;
    trueRuntime.restoreNativeScriptEventSnapshot(
        makeEngineCategoryZeroEvent(0, 1, 3, 4));
    RecordingGameEngineScriptEventHost unknownHost;
    unknownHost.appearance = {std::nullopt};
    const auto trueResult =
        trueRuntime.runScriptEventCheck(request, unknownHost);
    if (!expect(trueResult.status == script::ScriptEventCheckStatus::reserved_active
                    && trueResult.matchedEventIndex ==
                        std::optional<std::size_t>{0}
                    && unknownHost.appearanceCalls.empty(),
                "engine EventCheck category 0 reads Game::getTurnCount without injected fallback")) {
        return false;
    }

    engine::GameEngineRuntime falseRuntime(game::MapState{}, 0);
    falseRuntime.state().stateLoopGateA850 = -1;
    falseRuntime.state().turnCountA7F8 = 5;
    falseRuntime.restoreNativeScriptEventSnapshot(
        makeEngineCategoryZeroEvent(0, 1, 2, 4));
    RecordingGameEngineScriptEventHost trueHost;
    trueHost.appearance = {true};
    const auto falseResult =
        falseRuntime.runScriptEventCheck(request, trueHost);
    return expect(falseResult.status == script::ScriptEventCheckStatus::not_found,
                  "native category-0 comparison false suppresses the event")
        && expect(trueHost.appearanceCalls.empty(),
                  "external host true cannot override a fully evaluated native category-0 false");
}

bool testExpressionVariableTypeZeroArgumentTwoUsesSignedScriptTimerDivision() {
    script::ScriptExpressionVariableInputs inputs{};
    inputs.scriptTimerValueA714 = 90;
    if (!expect(script::resolveScriptExpressionVariable(0, 2, inputs) ==
                    std::optional<std::int32_t>{3},
                "Script +0x10 value 90 resolves to signed 90/30 = 3")) {
        return false;
    }

    inputs.scriptTimerValueA714 = 29;
    if (!expect(script::resolveScriptExpressionVariable(0, 2, inputs) ==
                    std::optional<std::int32_t>{0},
                "positive values below thirty truncate to zero")) {
        return false;
    }
    inputs.scriptTimerValueA714 = -29;
    if (!expect(script::resolveScriptExpressionVariable(0, 2, inputs) ==
                    std::optional<std::int32_t>{0},
                "negative values above minus thirty truncate toward zero, not floor")) {
        return false;
    }
    inputs.scriptTimerValueA714 = -30;
    if (!expect(script::resolveScriptExpressionVariable(0, 2, inputs) ==
                    std::optional<std::int32_t>{-1},
                "negative exact multiples retain their negative quotient")) {
        return false;
    }
    inputs.scriptTimerValueA714 = std::numeric_limits<std::int32_t>::min();
    if (!expect(script::resolveScriptExpressionVariable(0, 2, inputs) ==
                    std::optional<std::int32_t>{
                        std::numeric_limits<std::int32_t>::min() / 30},
                "minimum signed Script timer value uses safe native signed division")) {
        return false;
    }
    inputs.scriptTimerValueA714 = std::numeric_limits<std::int32_t>::max();
    if (!expect(script::resolveScriptExpressionVariable(0, 2, inputs) ==
                    std::optional<std::int32_t>{
                        std::numeric_limits<std::int32_t>::max() / 30},
                "maximum signed Script timer value uses safe native signed division")) {
        return false;
    }

    inputs.scriptTimerValueA714.reset();
    return expect(script::resolveScriptExpressionVariable(0, 2, inputs) ==
                      std::nullopt,
                  "missing Game/save owner timer value remains unavailable instead of defaulting to zero");
}

bool testEngineScriptEventCheckCategoryZeroUsesOwnedScriptTimerValue() {
    script::ScriptEventCheckRequest request{};
    request.eventType = 4;
    request.descriptorSelector = 1;

    engine::GameEngineRuntime trueRuntime(game::MapState{}, 0);
    trueRuntime.state().stateLoopGateA850 = -1;
    trueRuntime.state().turnCountA7F8 = 5;
    trueRuntime.state().scriptTimerValueA714 = 90;
    trueRuntime.restoreNativeScriptEventSnapshot(
        makeEngineCategoryZeroEvent(0, 2, 3, 1));
    RecordingGameEngineScriptEventHost unknownHost;
    unknownHost.appearance = {std::nullopt};
    const auto trueResult =
        trueRuntime.runScriptEventCheck(request, unknownHost);
    if (!expect(trueResult.status == script::ScriptEventCheckStatus::reserved_active
                    && trueResult.matchedEventIndex ==
                        std::optional<std::size_t>{0}
                    && unknownHost.appearanceCalls.empty(),
                "runtime EventCheck evaluates signed Script +0x10 / 30 from the owned GameEngine state")) {
        return false;
    }

    engine::GameEngineRuntime falseRuntime(game::MapState{}, 0);
    falseRuntime.state().stateLoopGateA850 = -1;
    falseRuntime.state().turnCountA7F8 = 5;
    falseRuntime.state().scriptTimerValueA714 = 30;
    falseRuntime.restoreNativeScriptEventSnapshot(
        makeEngineCategoryZeroEvent(0, 2, 3, 1));
    RecordingGameEngineScriptEventHost hostTrue;
    hostTrue.appearance = {true};
    const auto falseResult =
        falseRuntime.runScriptEventCheck(request, hostTrue);
    if (!expect(falseResult.status == script::ScriptEventCheckStatus::not_found
                    && hostTrue.appearanceCalls.empty(),
                "native 30/30 == 1 makes 1 > 1 false, and host true cannot override it")) {
        return false;
    }

    engine::GameEngineRuntime unknownRuntime(game::MapState{}, 0);
    unknownRuntime.state().stateLoopGateA850 = -1;
    unknownRuntime.state().turnCountA7F8 = 5;
    unknownRuntime.state().scriptTimerValueA714.reset();
    unknownRuntime.restoreNativeScriptEventSnapshot(
        makeEngineCategoryZeroEvent(0, 2, 3, 1));
    RecordingGameEngineScriptEventHost fallbackHost;
    fallbackHost.appearance = {true};
    const auto fallbackResult =
        unknownRuntime.runScriptEventCheck(request, fallbackHost);
    return expect(fallbackResult.status ==
                      script::ScriptEventCheckStatus::reserved_active
                      && fallbackHost.appearanceCalls ==
                          std::vector<std::size_t>{0},
                  "unknown Script +0x10 uses the existing injected whole-predicate fallback");
}

bool testEngineScriptEventCheckCategoryZeroUsesMapBaseCounters() {
    game::MapState map{};
    const std::array<std::int8_t, 4> owners{{1, 1, 1, -1}};
    const std::array<std::int8_t, 4> types{{2, 3, 6, 4}};
    for (std::size_t index = 0; index < owners.size(); ++index) {
        map.bases[index].ownerStateIndex = owners[index];
        map.bases[index].baseTypeIndex = types[index];
    }

    script::ScriptEventCheckRequest request{};
    request.eventType = 4;
    request.descriptorSelector = 1;

    engine::GameEngineRuntime stateBaseRuntime(map, 0);
    stateBaseRuntime.state().stateLoopGateA850 = -1;
    stateBaseRuntime.state().turnCountA7F8 = 5;
    stateBaseRuntime.restoreNativeScriptEventSnapshot(
        makeEngineCategoryZeroEvent(1, 2, 3, 2)); // state 1 GetBaseNum = 3.
    RecordingGameEngineScriptEventHost stateHost;
    stateHost.appearance = {std::nullopt};
    const auto stateResult =
        stateBaseRuntime.runScriptEventCheck(request, stateHost);
    if (!expect(stateResult.status == script::ScriptEventCheckStatus::reserved_active
                    && stateHost.appearanceCalls.empty(),
                "GetBaseNum expression reads MapRouteRuntime's eight STATE_DATA type counters")) {
        return false;
    }

    engine::GameEngineRuntime neutralRuntime(map, 0);
    neutralRuntime.state().stateLoopGateA850 = -1;
    neutralRuntime.state().turnCountA7F8 = 5;
    neutralRuntime.restoreNativeScriptEventSnapshot(
        makeEngineCategoryZeroEvent(1, 0, 3, 0)); // one neutral base > 0.
    RecordingGameEngineScriptEventHost neutralHost;
    neutralHost.appearance = {std::nullopt};
    const auto neutralResult =
        neutralRuntime.runScriptEventCheck(request, neutralHost);
    return expect(neutralResult.status == script::ScriptEventCheckStatus::reserved_active
                      && neutralHost.appearanceCalls.empty(),
                  "getNeutralBaseCount uses occupied bases minus all four player base totals");
}

bool testEngineScriptEventCheckCategoryZeroUsesGetSoldierCountNativeAggregate() {
    script::ScriptExpressionVariableInputs expressionInputs{};
    for (std::size_t argument = 0; argument < 5; ++argument) {
        expressionInputs.soldierCountByExpressionArgument[argument] =
            static_cast<std::int32_t>(10u + argument * 10u);
    }
    for (std::int32_t argument = 0; argument < 5; ++argument) {
        if (!expect(script::resolveScriptExpressionVariable(
                        2, argument, expressionInputs) ==
                        std::optional<std::int32_t>{
                            10 + argument * 10},
                    "type-2 expression arguments map to the five owned GetSoldier states")) {
            return false;
        }
    }
    expressionInputs.soldierCountByExpressionArgument[2].reset();
    if (!expect(!script::resolveScriptExpressionVariable(
                    2, 2, expressionInputs).has_value()
                    && script::resolveScriptExpressionVariable(
                        2, 5, expressionInputs) ==
                        std::optional<std::int32_t>{0},
                "a valid but unowned GetSoldier source stays unavailable; out-of-range argument returns native zero")) {
        return false;
    }

    auto makeArmySnapshot = [] {
        game::NativeArmyDataSnapshot armies{};
        for (auto& row : armies) {
            row = game::ArmyRouteState{}.rawWords();
            row[0] = -1;
            row[2] = 0;
        }
        armies[0][0] = 0;
        armies[0][2] = 5;
        armies[1][0] = 1;
        armies[1][2] = 70;
        return armies;
    };

    game::MapState map{};
    map.bases[0].baseTypeIndex = 2;
    map.bases[0].ownerStateIndex = 0;
    map.bases[0].neutralSoldierCount = 10;
    map.bases[1].baseTypeIndex = 6;
    map.bases[1].ownerStateIndex = 1;
    map.bases[1].neutralSoldierCount = 20;

    script::ScriptEventCheckRequest request{};
    request.eventType = 4;
    request.descriptorSelector = 1;

    engine::GameEngineRuntime factionRuntime(map, game::kNativeArmyDataRecordCount);
    factionRuntime.state().stateLoopGateA850 = -1;
    factionRuntime.state().turnCountA7F8 = 5;
    (void)factionRuntime.mapRuntime().setBaseSoldierSlot(0, 0, 10);
    (void)factionRuntime.mapRuntime().setBaseSoldierSlot(1, 0, 20);
    const auto armySnapshot = makeArmySnapshot();
    if (!expect(factionRuntime.mapRuntime().restoreNativeArmyDataSnapshot(armySnapshot),
                "complete thirty-row ARMY_DATA image restores before type-2 EventCheck")) {
        return false;
    }
    factionRuntime.restoreNativeScriptEventSnapshot(
        makeEngineCategoryZeroEvent(2, 1, 3, 34)); // GetSoldier(0) = 10+20+5 = 35.

    RecordingGameEngineScriptEventHost factionHost;
    factionHost.appearance = {std::nullopt};
    const auto factionResult =
        factionRuntime.runScriptEventCheck(request, factionHost);
    if (!expect(factionResult.status == script::ScriptEventCheckStatus::reserved_active
                    && factionHost.appearanceCalls.empty(),
                "engine EventCheck type-2 argument 1 sums occupied base slot 0 plus matching owner-0 army rows")) {
        return false;
    }

    engine::GameEngineRuntime falseRuntime(map, game::kNativeArmyDataRecordCount);
    falseRuntime.state().stateLoopGateA850 = -1;
    falseRuntime.state().turnCountA7F8 = 5;
    (void)falseRuntime.mapRuntime().setBaseSoldierSlot(0, 0, 10);
    (void)falseRuntime.mapRuntime().setBaseSoldierSlot(1, 0, 20);
    if (!expect(falseRuntime.mapRuntime().restoreNativeArmyDataSnapshot(armySnapshot),
                "second engine runtime imports the complete army table")) {
        return false;
    }
    falseRuntime.restoreNativeScriptEventSnapshot(
        makeEngineCategoryZeroEvent(2, 1, 3, 35));
    RecordingGameEngineScriptEventHost falseHost;
    falseHost.appearance = {true};
    const auto falseResult =
        falseRuntime.runScriptEventCheck(request, falseHost);
    if (!expect(falseResult.status == script::ScriptEventCheckStatus::not_found
                    && falseHost.appearanceCalls.empty(),
                "native GetSoldierCount false is final and cannot be overridden by host true")) {
        return false;
    }

    game::MapState neutralMap{};
    neutralMap.bases[0].baseTypeIndex = 2;
    neutralMap.bases[0].neutralSoldierCount = 10;
    neutralMap.bases[1].baseTypeIndex = 6;
    neutralMap.bases[1].neutralSoldierCount = 20;
    engine::GameEngineRuntime neutralRuntime(neutralMap, 0);
    neutralRuntime.state().stateLoopGateA850 = -1;
    neutralRuntime.state().turnCountA7F8 = 5;
    neutralRuntime.restoreNativeScriptEventSnapshot(
        makeEngineCategoryZeroEvent(2, 0, 3, 29)); // neutral GetSoldier(-1)=30.
    RecordingGameEngineScriptEventHost neutralHost;
    neutralHost.appearance = {std::nullopt};
    const auto neutralResult =
        neutralRuntime.runScriptEventCheck(request, neutralHost);
    if (!expect(neutralResult.status == script::ScriptEventCheckStatus::reserved_active
                    && neutralHost.appearanceCalls.empty(),
                "neutral GetSoldierCount argument 0 sums BASE_DATA slot 4 without an ARMY_DATA table")) {
        return false;
    }

    engine::GameEngineRuntime incompleteRuntime(map, 30);
    incompleteRuntime.state().stateLoopGateA850 = -1;
    incompleteRuntime.state().turnCountA7F8 = 5;
    (void)incompleteRuntime.mapRuntime().setBaseSoldierSlot(0, 0, 10);
    (void)incompleteRuntime.mapRuntime().setBaseSoldierSlot(1, 0, 20);
    incompleteRuntime.restoreNativeScriptEventSnapshot(
        makeEngineCategoryZeroEvent(2, 1, 3, 10));
    RecordingGameEngineScriptEventHost fallbackHost;
    fallbackHost.appearance = {true};
    const auto fallbackResult =
        incompleteRuntime.runScriptEventCheck(request, fallbackHost);
    return expect(fallbackResult.status ==
                      script::ScriptEventCheckStatus::reserved_active
                      && fallbackHost.appearanceCalls == std::vector<std::size_t>{0},
                  "incomplete thirty-row ARMY_DATA state count remains delegated to the injected host");
}

bool testEngineScriptEventCheckCategoryZeroUsesTeamAndGeneralStateData() {
    game::MapState map{};
    map.rawControlFlagsByte11 = 0x04u;
    map.rawPrefix[7] = 10;
    map.rawPrefix[8] = 11;
    map.rawPrefix[9] = 12;
    map.rawPrefix[10] = 13;

    script::ScriptEventCheckRequest request{};
    request.eventType = 4;
    request.descriptorSelector = 1;

    engine::GameEngineRuntime teamRuntime(map, 0);
    teamRuntime.state().stateLoopGateA850 = -1;
    teamRuntime.state().turnCountA7F8 = 5;
    teamRuntime.restoreNativeScriptEventSnapshot(
        makeEngineCategoryZeroEvent(3, 2, 3, 11)); // team[2] == 12 > 11.
    RecordingGameEngineScriptEventHost teamHost;
    teamHost.appearance = {std::nullopt};
    const auto teamResult =
        teamRuntime.runScriptEventCheck(request, teamHost);
    if (!expect(teamResult.status == script::ScriptEventCheckStatus::reserved_active
                    && teamHost.appearanceCalls.empty(),
                "GetTeam expression reads the MapState-seeded STATE_DATA +0x00 value")) {
        return false;
    }

    engine::GameEngineRuntime generalRuntime(game::MapState{}, 0);
    generalRuntime.state().stateLoopGateA850 = -1;
    generalRuntime.state().turnCountA7F8 = 5;
    generalRuntime.state().stateGeneralIdsA14[1] = 100;
    generalRuntime.restoreNativeScriptEventSnapshot(
        makeEngineCategoryZeroEvent(4, 1, 3, 99)); // general[1] == 100 > 99.
    RecordingGameEngineScriptEventHost generalHost;
    generalHost.appearance = {std::nullopt};
    const auto generalResult =
        generalRuntime.runScriptEventCheck(request, generalHost);
    return expect(generalResult.status ==
                      script::ScriptEventCheckStatus::reserved_active
                      && generalHost.appearanceCalls.empty(),
                  "GetGeneral expression prefers the engine-owned regulation general ID");
}

bool testEngineScriptEventCheckConditionType3UsesOwnedBaseAndStateRecords() {
    const auto makeMap = []() {
        game::MapState map{};
        map.bases[6].baseTypeIndex = -1;
        map.bases[6].ownerStateIndex = 2; // Raw owner preserved while unoccupied.
        map.bases[8].baseTypeIndex = -1;
        map.bases[9].baseTypeIndex = 3;
        map.stateDataSeeds[1].initialHeadBaseIndex = 7;
        return map;
    };
    const auto makeSnapshot = [](
        std::uint8_t baseIndex,
        std::uint8_t subtype,
        std::uint8_t ownerOrState) {
        script::ScriptEventRuntimeSnapshot snapshot{};
        auto raw = makeNativeTimerEventDescriptor(4, 1, 0, 0);
        raw[6] = 1;
        raw[7] = 3;
        raw[8] = baseIndex;
        raw[9] = subtype;
        raw[10] = ownerOrState;
        raw[19] = 0;
        raw[20] = 5;
        snapshot.descriptorTable.descriptors.push_back(raw);
        return snapshot;
    };
    script::ScriptEventCheckRequest request{};
    request.eventType = 4;
    request.descriptorSelector = 1;

    engine::GameEngineRuntime subtype0Runtime(makeMap(), 0);
    subtype0Runtime.state().stateLoopGateA850 = -1;
    subtype0Runtime.state().turnCountA7F8 = 5;
    subtype0Runtime.restoreNativeScriptEventSnapshot(makeSnapshot(6, 0, 3));
    RecordingGameEngineScriptEventHost subtype0Host;
    subtype0Host.appearance = {std::nullopt};
    const auto subtype0 =
        subtype0Runtime.runScriptEventCheck(request, subtype0Host);
    if (!expect(subtype0.status ==
                    script::ScriptEventCheckStatus::reserved_active
                    && subtype0Host.appearanceCalls.empty(),
                "engine EventCheck subtype 0 compares unoccupied BASE_DATA raw owner state without host fallback")) {
        return false;
    }

    engine::GameEngineRuntime subtype1Runtime(makeMap(), 0);
    subtype1Runtime.state().stateLoopGateA850 = -1;
    subtype1Runtime.state().turnCountA7F8 = 5;
    subtype1Runtime.restoreNativeScriptEventSnapshot(makeSnapshot(7, 1, 1));
    RecordingGameEngineScriptEventHost subtype1Host;
    subtype1Host.appearance = {std::nullopt};
    const auto subtype1 =
        subtype1Runtime.runScriptEventCheck(request, subtype1Host);
    if (!expect(subtype1.status ==
                    script::ScriptEventCheckStatus::reserved_active
                    && subtype1Host.appearanceCalls.empty(),
                "engine EventCheck subtype 1 reads STATE_DATA head base from current MapRouteRuntime")) {
        return false;
    }

    engine::GameEngineRuntime subtype2Runtime(makeMap(), 0);
    subtype2Runtime.state().stateLoopGateA850 = -1;
    subtype2Runtime.state().turnCountA7F8 = 5;
    subtype2Runtime.restoreNativeScriptEventSnapshot(makeSnapshot(8, 2, 1));
    RecordingGameEngineScriptEventHost subtype2Host;
    subtype2Host.appearance = {std::nullopt};
    const auto subtype2 =
        subtype2Runtime.runScriptEventCheck(request, subtype2Host);
    if (!expect(subtype2.status ==
                    script::ScriptEventCheckStatus::reserved_active
                    && subtype2Host.appearanceCalls.empty(),
                "engine EventCheck subtype 2 uses BASE_DATA baseTypeIndex == -1")) {
        return false;
    }

    engine::GameEngineRuntime mismatchRuntime(makeMap(), 0);
    mismatchRuntime.state().stateLoopGateA850 = -1;
    mismatchRuntime.state().turnCountA7F8 = 5;
    mismatchRuntime.restoreNativeScriptEventSnapshot(makeSnapshot(6, 0, 2));
    RecordingGameEngineScriptEventHost mismatchHost;
    mismatchHost.appearance = {true};
    const auto mismatch = mismatchRuntime.runScriptEventCheck(request, mismatchHost);
    if (!expect(mismatch.status == script::ScriptEventCheckStatus::not_found
                    && mismatchHost.appearanceCalls.empty(),
                "a native subtype-0 owner mismatch is not overridden by host true")) {
        return false;
    }

    engine::GameEngineRuntime unknownSubtypeRuntime(makeMap(), 0);
    unknownSubtypeRuntime.state().stateLoopGateA850 = -1;
    unknownSubtypeRuntime.state().turnCountA7F8 = 5;
    unknownSubtypeRuntime.restoreNativeScriptEventSnapshot(
        makeSnapshot(255, 0xFF, 0));
    RecordingGameEngineScriptEventHost unknownSubtypeHost;
    unknownSubtypeHost.appearance = {std::nullopt};
    const auto unknownSubtype =
        unknownSubtypeRuntime.runScriptEventCheck(request, unknownSubtypeHost);
    if (!expect(unknownSubtype.status ==
                    script::ScriptEventCheckStatus::reserved_active
                    && unknownSubtypeHost.appearanceCalls.empty(),
                "unrecognized signed subtypes retain the paired ARM default return true")) {
        return false;
    }

    engine::GameEngineRuntime outOfRangeRuntime(makeMap(), 0);
    outOfRangeRuntime.state().stateLoopGateA850 = -1;
    outOfRangeRuntime.state().turnCountA7F8 = 5;
    outOfRangeRuntime.restoreNativeScriptEventSnapshot(makeSnapshot(100, 0, 1));
    RecordingGameEngineScriptEventHost fallbackHost;
    fallbackHost.appearance = {true};
    const auto fallback = outOfRangeRuntime.runScriptEventCheck(request, fallbackHost);
    return expect(fallback.status ==
                      script::ScriptEventCheckStatus::reserved_active
                      && fallbackHost.appearanceCalls == std::vector<std::size_t>{0},
                  "BASE_DATA index 100 stays delegated to the injected predicate host")
        && expect(outOfRangeRuntime.mapRuntime().baseRuntime().base(6)->ownerStateIndex == 2
                      && outOfRangeRuntime.mapRuntime().baseRuntime().base(6)->baseTypeIndex == -1
                      && outOfRangeRuntime.mapRuntime().stateDataRuntime()
                          .mainHeadBaseIndex(1) == std::optional<std::int32_t>{7},
                  "ConditionCheck category 3 is read-only against MapRouteRuntime BASE_DATA/STATE_DATA");
}

bool testEngineScriptEventCheckConditionType4UsesOwnedStateDataHeadPresence() {
    auto makeRuntime = [](std::int32_t stateZeroHead,
                          std::int32_t stateOneHead) {
        engine::GameEngineRuntime runtime(game::MapState{}, 0);
        runtime.state().stateLoopGateA850 = -1;
        runtime.state().turnCountA7F8 = 5;
        (void)runtime.mapRuntime().stateDataRuntime().setMainHeadBaseIndex(
            0, stateZeroHead);
        (void)runtime.mapRuntime().stateDataRuntime().setMainHeadBaseIndex(
            1, stateOneHead);
        return runtime;
    };
    const auto makeSnapshot = [](
        std::uint8_t stateIndex, std::uint8_t expectedHead) {
        script::ScriptEventRuntimeSnapshot snapshot{};
        auto raw = makeNativeTimerEventDescriptor(4, 1, 0, 0);
        raw[6] = 1;
        raw[7] = 4;
        raw[8] = stateIndex;
        raw[9] = expectedHead;
        raw[19] = 0;
        raw[20] = 5;
        snapshot.descriptorTable.descriptors.push_back(raw);
        return snapshot;
    };
    script::ScriptEventCheckRequest request{};
    request.eventType = 4;
    request.descriptorSelector = 1;

    auto emptyRuntime = makeRuntime(-1, 8);
    emptyRuntime.restoreNativeScriptEventSnapshot(makeSnapshot(0, 0));
    RecordingGameEngineScriptEventHost emptyHost;
    emptyHost.appearance = {std::nullopt};
    const auto emptyResult = emptyRuntime.runScriptEventCheck(request, emptyHost);
    if (!expect(emptyResult.status ==
                    script::ScriptEventCheckStatus::reserved_active
                    && emptyHost.appearanceCalls.empty(),
                "GameEngineRuntime reads STATE_DATA mainHeadBaseIndex == -1 as head-absent")) {
        return false;
    }

    auto presentRuntime = makeRuntime(-1, 8);
    presentRuntime.restoreNativeScriptEventSnapshot(makeSnapshot(1, 1));
    RecordingGameEngineScriptEventHost presentHost;
    presentHost.appearance = {std::nullopt};
    const auto presentResult =
        presentRuntime.runScriptEventCheck(request, presentHost);
    if (!expect(presentResult.status ==
                    script::ScriptEventCheckStatus::reserved_active
                    && presentHost.appearanceCalls.empty(),
                "GameEngineRuntime reads a nonnegative STATE_DATA head-base as head-present")) {
        return false;
    }

    auto mismatchRuntime = makeRuntime(-1, 8);
    mismatchRuntime.restoreNativeScriptEventSnapshot(makeSnapshot(0, 1));
    RecordingGameEngineScriptEventHost mismatchHost;
    mismatchHost.appearance = {true};
    const auto mismatch = mismatchRuntime.runScriptEventCheck(request, mismatchHost);
    if (!expect(mismatch.status == script::ScriptEventCheckStatus::not_found
                    && mismatchHost.appearanceCalls.empty(),
                "a native head-presence mismatch is not overridden by host true")) {
        return false;
    }

    auto invalidExpectedRuntime = makeRuntime(-1, 8);
    invalidExpectedRuntime.restoreNativeScriptEventSnapshot(makeSnapshot(0, 2));
    RecordingGameEngineScriptEventHost invalidExpectedHost;
    invalidExpectedHost.appearance = {true};
    const auto invalidExpected =
        invalidExpectedRuntime.runScriptEventCheck(request, invalidExpectedHost);
    if (!expect(invalidExpected.status ==
                    script::ScriptEventCheckStatus::not_found
                    && invalidExpectedHost.appearanceCalls.empty(),
                "native category 4 rejects expected bytes greater than one without host fallback")) {
        return false;
    }

    auto outOfRangeRuntime = makeRuntime(-1, 8);
    outOfRangeRuntime.restoreNativeScriptEventSnapshot(makeSnapshot(4, 0));
    RecordingGameEngineScriptEventHost fallbackHost;
    fallbackHost.appearance = {true};
    const auto fallback =
        outOfRangeRuntime.runScriptEventCheck(request, fallbackHost);
    return expect(fallback.status ==
                      script::ScriptEventCheckStatus::reserved_active
                      && fallbackHost.appearanceCalls == std::vector<std::size_t>{0},
                  "STATE_DATA index 4 remains delegated to the injected predicate host")
        && expect(outOfRangeRuntime.mapRuntime().stateDataRuntime()
                      .mainHeadBaseIndex(0) == std::optional<std::int32_t>{-1}
                      && outOfRangeRuntime.mapRuntime().stateDataRuntime()
                      .mainHeadBaseIndex(1) == std::optional<std::int32_t>{8},
                  "ConditionCheck category 4 is read-only and preserves owned STATE_DATA head values");
}

bool testEngineScriptEventCheckConditionType5UsesGameEntryMaskAndFallbacks() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().stateLoopGateA850 = -1;
    runtime.state().turnCountA7F8 = 5;
    runtime.state().enteredStateMaskA7EC = std::uint32_t{1} << 31u;

    script::ScriptEventRuntimeSnapshot snapshot{};
    auto raw = makeNativeTimerEventDescriptor(4, 1, 0, 0);
    raw[6] = 1;
    raw[7] = 5;
    raw[8] = 31;
    raw[9] = 1;
    raw[19] = 0;
    raw[20] = 5;
    snapshot.descriptorTable.descriptors.push_back(raw);
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    RecordingGameEngineScriptEventHost nativeHost;
    nativeHost.appearance = {std::nullopt};
    script::ScriptEventCheckRequest request{};
    request.eventType = 4;
    request.descriptorSelector = 1;
    const auto nativeResult = runtime.runScriptEventCheck(request, nativeHost);
    if (!expect(nativeResult.status ==
                    script::ScriptEventCheckStatus::reserved_active
                    && nativeHost.appearanceCalls.empty(),
                "GameEngineRuntime evaluates category 5 from its owned Game +0xA7EC mask without calling the host")) {
        return false;
    }

    auto mismatchSnapshot = snapshot;
    mismatchSnapshot.descriptorTable.descriptors[0][9] = 0;
    engine::GameEngineRuntime mismatchRuntime(game::MapState{}, 0);
    mismatchRuntime.state().stateLoopGateA850 = -1;
    mismatchRuntime.state().turnCountA7F8 = 5;
    mismatchRuntime.state().enteredStateMaskA7EC = std::uint32_t{1} << 31u;
    mismatchRuntime.restoreNativeScriptEventSnapshot(mismatchSnapshot);
    RecordingGameEngineScriptEventHost mismatchHost;
    mismatchHost.appearance = {true}; // Must not override native expected-clear mismatch.
    const auto mismatch = mismatchRuntime.runScriptEventCheck(request, mismatchHost);
    if (!expect(mismatch.status == script::ScriptEventCheckStatus::not_found
                    && mismatchHost.appearanceCalls.empty(),
                "a native set bit does not match expected-clear and cannot be overridden by host true")) {
        return false;
    }

    engine::GameEngineRuntime missingMaskRuntime(game::MapState{}, 0);
    missingMaskRuntime.state().stateLoopGateA850 = -1;
    missingMaskRuntime.state().turnCountA7F8 = 5;
    missingMaskRuntime.restoreNativeScriptEventSnapshot(snapshot);
    RecordingGameEngineScriptEventHost fallbackHost;
    fallbackHost.appearance = {true};
    const auto fallback = missingMaskRuntime.runScriptEventCheck(request, fallbackHost);
    if (!expect(fallback.status == script::ScriptEventCheckStatus::reserved_active
                    && fallbackHost.appearanceCalls == std::vector<std::size_t>{0},
                "an unavailable Game +0xA7EC value retains the injected appearance host path")) {
        return false;
    }

    engine::GameEngineRuntime outOfRangeRuntime(game::MapState{}, 0);
    outOfRangeRuntime.state().stateLoopGateA850 = -1;
    outOfRangeRuntime.state().turnCountA7F8 = 5;
    outOfRangeRuntime.state().enteredStateMaskA7EC = 0xFFFFFFFFu;
    auto outOfRangeSnapshot = snapshot;
    outOfRangeSnapshot.descriptorTable.descriptors[0][8] = 32;
    outOfRangeRuntime.restoreNativeScriptEventSnapshot(outOfRangeSnapshot);
    RecordingGameEngineScriptEventHost outOfRangeHost;
    outOfRangeHost.appearance = {std::nullopt};
    const auto outOfRange = outOfRangeRuntime.runScriptEventCheck(request, outOfRangeHost);

    const auto globals = runtime.copyNativeGameGlobals();
    engine::GameEngineRuntime restored(game::MapState{}, 0);
    restored.restoreNativeGameGlobals(globals);
    return expect(outOfRange.status ==
                      script::ScriptEventCheckStatus::unknown_appearance_result
                      && outOfRangeHost.appearanceCalls == std::vector<std::size_t>{0},
                  "index 32 remains an explicit host fallback instead of inventing mask shift semantics")
        && expect(restored.state().enteredStateMaskA7EC ==
                      std::optional<std::uint32_t>{std::uint32_t{1} << 31u},
                  "Game +0xA7EC is preserved in GameEngineGlobalsSnapshot copy/restore");
}

bool testEngineScriptEventCheckConditionType2UsesOwnedInventoryAndFallbacks() {
    const game::StateDataItemInventorySnapshot inventories{{
        {{42, 42, 7, -1, -1}},
        {{42, 7, -1, -1, -1}},
        {{42, -1, -1, -1, -1}},
        {{42, 42, -1, -1, -1}}
    }};
    const auto stateDataSnapshot =
        makeStateDataWithItemInventories(inventories);

    const auto makeConditionSnapshot = [](
        std::uint8_t stateIndex, std::uint8_t itemValue,
        std::uint8_t threshold) {
        script::ScriptEventRuntimeSnapshot snapshot{};
        auto raw = makeNativeTimerEventDescriptor(4, 1, 0, 0);
        raw[6] = 1;
        raw[7] = 2;
        raw[8] = stateIndex;
        raw[9] = itemValue;
        raw[10] = threshold;
        raw[19] = 0;
        raw[20] = 5;
        snapshot.descriptorTable.descriptors.push_back(raw);
        return snapshot;
    };

    script::ScriptEventCheckRequest request{};
    request.eventType = 4;
    request.descriptorSelector = 1;

    engine::GameEngineRuntime localRuntime(game::MapState{}, 0);
    localRuntime.state().stateLoopGateA850 = -1;
    localRuntime.state().turnCountA7F8 = 5;
    if (!expect(localRuntime.mapRuntime().restoreNativeStateDataSnapshot(
                    stateDataSnapshot) ==
                    game::NativeStateDataSnapshotStatus::success,
                "complete StateData source installs into the engine's existing MapRouteRuntime")) {
        return false;
    }
    localRuntime.restoreNativeScriptEventSnapshot(makeConditionSnapshot(0, 42, 1));
    RecordingGameEngineScriptEventHost localHost;
    localHost.appearance = {std::nullopt};
    const auto localResult = localRuntime.runScriptEventCheck(request, localHost);
    if (!expect(localResult.status ==
                    script::ScriptEventCheckStatus::reserved_active
                    && localHost.appearanceCalls.empty(),
                "engine EventCheck counts exact item 42 matches in one StateData row without host fallback")) {
        return false;
    }

    engine::GameEngineRuntime globalRuntime(game::MapState{}, 0);
    globalRuntime.state().stateLoopGateA850 = -1;
    globalRuntime.state().turnCountA7F8 = 5;
    (void)globalRuntime.mapRuntime().restoreNativeStateDataSnapshot(
        stateDataSnapshot);
    globalRuntime.restoreNativeScriptEventSnapshot(makeConditionSnapshot(0xFF, 42, 4));
    RecordingGameEngineScriptEventHost globalHost;
    globalHost.appearance = {std::nullopt};
    const auto globalResult = globalRuntime.runScriptEventCheck(request, globalHost);
    if (!expect(globalResult.status ==
                    script::ScriptEventCheckStatus::reserved_active
                    && globalHost.appearanceCalls.empty(),
                "engine EventCheck selector -1 aggregates exact inventory values across all four states")) {
        return false;
    }

    engine::GameEngineRuntime mismatchRuntime(game::MapState{}, 0);
    mismatchRuntime.state().stateLoopGateA850 = -1;
    mismatchRuntime.state().turnCountA7F8 = 5;
    (void)mismatchRuntime.mapRuntime().restoreNativeStateDataSnapshot(
        stateDataSnapshot);
    mismatchRuntime.restoreNativeScriptEventSnapshot(makeConditionSnapshot(0, 42, 2));
    RecordingGameEngineScriptEventHost mismatchHost;
    mismatchHost.appearance = {true};
    const auto mismatch = mismatchRuntime.runScriptEventCheck(request, mismatchHost);
    if (!expect(mismatch.status == script::ScriptEventCheckStatus::not_found
                    && mismatchHost.appearanceCalls.empty(),
                "strict greater-than false from an owned inventory is not overridden by host true")) {
        return false;
    }

    engine::GameEngineRuntime missingRuntime(game::MapState{}, 0);
    missingRuntime.state().stateLoopGateA850 = -1;
    missingRuntime.state().turnCountA7F8 = 5;
    missingRuntime.restoreNativeScriptEventSnapshot(makeConditionSnapshot(0, 42, 0));
    RecordingGameEngineScriptEventHost missingHost;
    missingHost.appearance = {true};
    const auto missing = missingRuntime.runScriptEventCheck(request, missingHost);
    if (!expect(missing.status == script::ScriptEventCheckStatus::reserved_active
                    && missingHost.appearanceCalls == std::vector<std::size_t>{0}
                    && !missingRuntime.mapRuntime().hasNativeStateDataSnapshot(),
                "without a complete raw inventory snapshot the engine delegates to its host")) {
        return false;
    }

    engine::GameEngineRuntime invalidStateRuntime(game::MapState{}, 0);
    invalidStateRuntime.state().stateLoopGateA850 = -1;
    invalidStateRuntime.state().turnCountA7F8 = 5;
    (void)invalidStateRuntime.mapRuntime().restoreNativeStateDataSnapshot(
        stateDataSnapshot);
    invalidStateRuntime.restoreNativeScriptEventSnapshot(
        makeConditionSnapshot(4, 42, 0));
    RecordingGameEngineScriptEventHost invalidStateHost;
    invalidStateHost.appearance = {true};
    const auto invalidState =
        invalidStateRuntime.runScriptEventCheck(request, invalidStateHost);
    return expect(invalidState.status ==
                      script::ScriptEventCheckStatus::reserved_active
                      && invalidStateHost.appearanceCalls == std::vector<std::size_t>{0},
                  "an out-of-range signed state selector remains delegated and is not treated as an empty row");
}

bool testEngineScriptEventCheckNativeConditionFalseOverridesHostTrue() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().stateLoopGateA850 = -1;
    runtime.state().turnCountA7F8 = 5;

    script::ScriptEventRuntimeSnapshot snapshot{};
    auto raw = makeNativeTimerEventDescriptor(4, 1, 0, 0);
    raw[6] = 1;
    raw[7] = 1;
    raw[8] = 0;
    raw[9] = 11;
    raw[10] = 0x80; // expected set, but the Script flag remains clear.
    raw[19] = 0;
    raw[20] = 5;
    snapshot.descriptorTable.descriptors.push_back(raw);
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    RecordingGameEngineScriptEventHost host;
    host.appearance = {true}; // Must not override the native category-1 result.
    script::ScriptEventCheckRequest request{};
    request.eventType = 4;
    request.descriptorSelector = 1;

    const auto result = runtime.runScriptEventCheck(request, host);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    return expect(result.status == script::ScriptEventCheckStatus::not_found,
                  "a clear EventFlag fails category-1 condition when descriptor expects set")
        && expect(host.appearanceCalls.empty(),
                  "a native false result is not replaced by a host true result")
        && expect(after.has_value()
                      && after->eventFlags.group0[0] == 0,
                  "a failed appearance condition does not mutate the Script-owned flag");
}

bool testExpressionVariableTypeFiveUsesOwnedCurrentEventArmy() {
    engine::GameEngineRuntime runtime(game::MapState{}, game::kNativeArmyDataRecordCount);
    game::NativeArmyDataSnapshot armySnapshot{};
    armySnapshot[6][0] = 3;   // ARMY_DATA +0x00 user
    armySnapshot[6][2] = 47;  // ARMY_DATA +0x08 soldier count
    armySnapshot[6][5] = 12;  // ARMY_DATA +0x14 destination base
    if (!expect(runtime.mapRuntime().restoreNativeArmyDataSnapshot(armySnapshot),
                "complete thirty-row ARMY_DATA image installs for type-5 reads")) {
        return false;
    }

    (void)runtime.bombItemRuntimeState().setMatchArmyIndex(6);
    auto inputs = runtime.currentScriptExpressionVariableInputs();
    if (!expect(script::resolveScriptExpressionVariable(5, 0, inputs) ==
                    std::optional<std::int32_t>{3}
                && script::resolveScriptExpressionVariable(5, 1, inputs) ==
                    std::optional<std::int32_t>{47}
                && script::resolveScriptExpressionVariable(5, 2, inputs) ==
                    std::optional<std::int32_t>{12},
                "type 5 resolves user/soldier/destination from the selected ARMY_DATA row")) {
        return false;
    }

    engine::GameEngineRuntime conditionRuntime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!conditionRuntime.mapRuntime().restoreNativeArmyDataSnapshot(armySnapshot)) {
        return false;
    }
    conditionRuntime.state().stateLoopGateA850 = -1;
    conditionRuntime.state().turnCountA7F8 = 5;
    (void)conditionRuntime.bombItemRuntimeState().setMatchArmyIndex(6);
    conditionRuntime.restoreNativeScriptEventSnapshot(
        makeEngineCategoryZeroEvent(5, 1, 0, 47));
    RecordingGameEngineScriptEventHost conditionHost;
    conditionHost.appearance = {false};
    script::ScriptEventCheckRequest conditionRequest{};
    conditionRequest.eventType = 4;
    conditionRequest.descriptorSelector = 1;
    const auto conditionResult =
        conditionRuntime.runScriptEventCheck(conditionRequest, conditionHost);
    if (!expect(conditionResult.status ==
                    script::ScriptEventCheckStatus::reserved_active
                && conditionResult.matchedEventIndex ==
                    std::optional<std::size_t>{0}
                && conditionHost.appearanceCalls.empty(),
                "live ConditionCheck type 0 resolves type-5 argument 1 from the owned current army")) {
        return false;
    }
    if (!expect(script::resolveScriptExpressionVariable(5, 3, inputs) ==
                    std::optional<std::int32_t>{0}
                && script::resolveScriptExpressionVariable(5, -1, inputs) ==
                    std::optional<std::int32_t>{0},
                "active event army retains native zero for unsupported signed arguments")) {
        return false;
    }

    (void)runtime.bombItemRuntimeState().setMatchArmyIndex(-1);
    inputs = runtime.currentScriptExpressionVariableInputs();
    if (!expect(script::resolveScriptExpressionVariable(5, 0, inputs) ==
                    std::optional<std::int32_t>{0}
                && script::resolveScriptExpressionVariable(5, 1, inputs) ==
                    std::optional<std::int32_t>{0}
                && script::resolveScriptExpressionVariable(5, 2, inputs) ==
                    std::optional<std::int32_t>{0},
                "known native -1 sentinel returns zero for every type-5 argument")) {
        return false;
    }

    runtime.bombItemRuntimeState().restoreRawFields({
        std::nullopt, std::nullopt, std::nullopt
    });
    inputs = runtime.currentScriptExpressionVariableInputs();
    if (!expect(!script::resolveScriptExpressionVariable(5, 0, inputs).has_value(),
                "unknown Game +0xA800 is not collapsed into the absent -1 sentinel")) {
        return false;
    }

    (void)runtime.bombItemRuntimeState().setMatchArmyIndex(31);
    inputs = runtime.currentScriptExpressionVariableInputs();
    if (!expect(!script::resolveScriptExpressionVariable(5, 0, inputs).has_value(),
                "an active index outside the native thirty-row table remains unavailable")) {
        return false;
    }

    engine::GameEngineRuntime missingRow(game::MapState{}, game::kNativeArmyDataRecordCount);
    (void)missingRow.bombItemRuntimeState().setMatchArmyIndex(6);
    const auto missingInputs = missingRow.currentScriptExpressionVariableInputs();
    if (!expect(!script::resolveScriptExpressionVariable(5, 1, missingInputs).has_value(),
                "an active selector with an unowned ARMY_DATA row remains unavailable")) {
        return false;
    }

    game::MapState sallyMap{};
    sallyMap.bases[15].baseTypeIndex = 1;
    sallyMap.bases[15].ownerStateIndex = 2;
    engine::GameEngineRuntime sallyRuntime(
        std::move(sallyMap), game::kNativeArmyDataRecordCount);
    const game::ArmyRouteState::RawWords provisional{{
        0, -1, 6, -1, 3, 4, 55, 66, 900, 12, 8, 77, 88, 1
    }};
    if (!expect(sallyRuntime.mapRuntime().configureArmySlot(5, 0, -1)
                    && sallyRuntime.mapRuntime().restoreArmyRecordRawWords(5, provisional)
                    && sallyRuntime.mapRuntime().setBaseSoldierSlot(15, 0, 3)
                    && sallyRuntime.mapRuntime().setBaseSoldierSlot(15, 1, 20)
                    && sallyRuntime.mapRuntime().setBaseSoldierSlot(15, 2, 30)
                    && sallyRuntime.mapRuntime().setBaseSoldierSlot(15, 3, 40)
                    && sallyRuntime.mapRuntime().setBaseSoldierSlot(15, 4, 5)
                    && sallyRuntime.mapRuntime().setBaseDispatchPool(15, 0, 50)
                    && sallyRuntime.mapRuntime().setBaseDispatchPool(15, 1, 60)
                    && sallyRuntime.mapRuntime().setBaseDispatchPool(15, 2, 70)
                    && sallyRuntime.mapRuntime().setBaseDispatchPool(15, 3, 80)
                    && sallyRuntime.mapRuntime().setBaseDispatchPool(15, 4, 10)
                    && sallyRuntime.mapRuntime().setPendingBaseSendAmount(15, 0, 13)
                    && sallyRuntime.mapRuntime().stateDataRuntime().setTeamIndex(0, 6)
                    && sallyRuntime.mapRuntime().stateDataRuntime().setTeamIndex(2, 6)
                    && sallyRuntime.mapRuntime().stateDataRuntime()
                        .setBombTargetVariantAndDuration(0, 15, 2, -1),
                "engine Bomb fixture owns the Sally provisional row and matching Game selector")) {
        return false;
    }
    sallyRuntime.bombItemRuntimeState().restoreRawFields({
        static_cast<std::uint8_t>(1), std::array<std::int32_t, 2>{{1, 2}}, 5
    });
    sallyRuntime.sallyModeRuntimeState().restoreRawFields({
        15, static_cast<std::uint8_t>(1), 0, 5, -1
    });
    const auto beforeBomb = sallyRuntime.currentScriptExpressionVariableInputs();
    if (!expect(script::resolveScriptExpressionVariable(5, 0, beforeBomb) ==
                    std::optional<std::int32_t>{0}
                && script::resolveScriptExpressionVariable(5, 1, beforeBomb) ==
                    std::optional<std::int32_t>{6},
                "type 5 reads the same Game +0xA800 and provisional ARMY_DATA before Bomb ArmyInit")) {
        return false;
    }
    RecordingGamePlayPostLavaHost bombHost;
    bombHost.pendingEffects = true;
    const auto bombResult = sallyRuntime.runGamePlayPostLavaStage(bombHost);
    const auto afterBomb = sallyRuntime.currentScriptExpressionVariableInputs();
    return expect(bombResult.status == game::BombItemUpdateStatus::success
                    && bombResult.armyInitIndices ==
                        std::vector<std::int32_t>{5}
                    && sallyRuntime.bombItemRuntimeState().rawFields().matchArmyIndex ==
                        std::optional<std::int32_t>{-1}
                    && script::resolveScriptExpressionVariable(5, 0, afterBomb) ==
                        std::optional<std::int32_t>{0},
                  "BombItem's real ArmyInit clears the one shared Game +0xA800 owner observed by type 5");
}

bool testEngineEventCheckTypeThreeWritesEventArmyBeforeWinnerGate() {
    script::ScriptEventRuntimeSnapshot eventSnapshot{};
    eventSnapshot.descriptorTable.descriptors.push_back(
        makeNativeTimerEventDescriptor(3, 0, 0, 0));
    script::ScriptEventCheckRequest request{};
    request.eventType = 3;
    request.descriptorSelector = 0;
    request.predicateValue = 6;

    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.restoreNativeScriptEventSnapshot(eventSnapshot);
    runtime.state().stateLoopGateA850 = -1;
    RecordingGameEngineScriptEventHost successHost;
    successHost.otherPredicate = true;
    const auto success = runtime.runScriptEventCheck(request, successHost);
    if (!expect(success.matchedEventIndex == std::optional<std::size_t>{0}
                && runtime.bombItemRuntimeState().rawFields().matchArmyIndex == std::optional<std::int32_t>{6},
                "successful type-3 CheckAreaEvent stores the supplied army selector")) {
        return false;
    }

    engine::GameEngineRuntime winnerRuntime(game::MapState{}, 0);
    winnerRuntime.restoreNativeScriptEventSnapshot(eventSnapshot);
    winnerRuntime.state().stateLoopGateA850 = 0;
    RecordingGameEngineScriptEventHost winnerHost;
    winnerHost.otherPredicate = true;
    const auto winner = winnerRuntime.runScriptEventCheck(request, winnerHost);
    if (!expect(winner.status == script::ScriptEventCheckStatus::winner_present
                && winnerRuntime.bombItemRuntimeState().rawFields().matchArmyIndex ==
                    std::optional<std::int32_t>{6},
                "type-3 event-army write occurs before the later hasWinner gate")) {
        return false;
    }

    engine::GameEngineRuntime failedRuntime(game::MapState{}, 0);
    failedRuntime.restoreNativeScriptEventSnapshot(eventSnapshot);
    failedRuntime.state().stateLoopGateA850 = -1;
    (void)failedRuntime.bombItemRuntimeState().setMatchArmyIndex(5);
    RecordingGameEngineScriptEventHost failedHost;
    failedHost.otherPredicate = false;
    const auto failed = failedRuntime.runScriptEventCheck(request, failedHost);
    if (!expect(failed.matchedEventIndex == std::nullopt
                && failedRuntime.bombItemRuntimeState().rawFields().matchArmyIndex ==
                    std::optional<std::int32_t>{5},
                "failed CheckAreaEvent leaves the previous current-army selector unchanged")) {
        return false;
    }

    engine::GameEngineRuntime unknownRuntime(game::MapState{}, 0);
    unknownRuntime.restoreNativeScriptEventSnapshot(eventSnapshot);
    unknownRuntime.state().stateLoopGateA850 = -1;
    (void)unknownRuntime.bombItemRuntimeState().setMatchArmyIndex(5);
    RecordingGameEngineScriptEventHost unknownHost;
    unknownHost.otherPredicate = std::nullopt;
    const auto unknown = unknownRuntime.runScriptEventCheck(request, unknownHost);
    return expect(unknown.status == script::ScriptEventCheckStatus::predicate_unavailable
                && unknownRuntime.bombItemRuntimeState().rawFields().matchArmyIndex ==
                    std::optional<std::int32_t>{5},
                  "unknown CheckAreaEvent result never fabricates a new selector");
}

bool testGameEngineResultTimePartsUseOwnedRawA7FCAndSnapshot() {
    engine::GameEngineRuntime runtime{};
    if (!expect(!runtime.calcResultTimeParts().has_value(),
                "unknown Game +0xA7FC does not fabricate Result time")) {
        return false;
    }

    runtime.state().rawWordA7FC = 20999;
    const auto parts = runtime.calcResultTimeParts();
    if (!expect(parts.has_value() && parts->minutes == 11 && parts->seconds == 39,
                "GameEngine exposes the native 11:39 components for raw A7FC 20999")) {
        return false;
    }

    const auto globals = runtime.copyNativeGameGlobals();
    engine::GameEngineRuntime restored{};
    restored.restoreNativeGameGlobals(globals);
    const auto restoredParts = restored.calcResultTimeParts();
    return expect(restoredParts.has_value()
                      && restoredParts->minutes == parts->minutes
                      && restoredParts->seconds == parts->seconds,
                  "raw A7FC snapshot restores the exact Result time components");
}

bool testGameEngineResultTierHistoryUsesStoryModeGateAndMapIndex() {
    auto makeOccupiedMap = [](std::size_t actualMapId) {
        game::MapState map{};
        map.actualMapId = actualMapId;
        for (std::size_t index = 0; index < 60; ++index) {
            map.bases[index].baseTypeIndex = 0;
            map.bases[index].ownerStateIndex = -1;
        }
        return map;
    };

    engine::GameEngineRuntime story(makeOccupiedMap(7), 0);
    story.state().rawWordA7FC = 20999;
    (void)story.bombItemRuntimeState().setLossCounters({{17, 24}});
    const auto storyProjection = story.calcResultPointProjectionAndRecordStoryTier();
    if (!expect(storyProjection.has_value()
                    && storyProjection->resultTier == 1
                    && story.state().resultTierHistoryA854[7] == 1,
                "Story result stores its tier at the current stage index")) {
        return false;
    }
    for (std::size_t index = 0; index < story.state().resultTierHistoryA854.size(); ++index) {
        if (index != 7 && story.state().resultTierHistoryA854[index] != 0) return false;
    }

    const auto globals = story.copyNativeGameGlobals();
    engine::GameEngineRuntime restored(makeOccupiedMap(0), 0);
    restored.restoreNativeGameGlobals(globals);
    if (!expect(restored.state().resultTierHistoryA854 ==
                    story.state().resultTierHistoryA854,
                "GameEngine globals snapshot preserves the full ten-word A854 history")) {
        return false;
    }

    engine::GameEngineRuntime nonStory(makeOccupiedMap(23), 0);
    nonStory.state().dialogExceptionValue = 1;
    nonStory.state().rawWordA7FC = 20999;
    (void)nonStory.bombItemRuntimeState().setLossCounters({{17, 24}});
    const auto nonStoryProjection = nonStory.calcResultPointProjectionAndRecordStoryTier();
    return expect(nonStoryProjection.has_value()
                    && nonStoryProjection->resultTier == 1
                    && nonStory.state().resultTierHistoryA854 ==
                        std::array<std::int32_t, 10>{},
                "non-Story modes calculate the result but do not index or mutate A854")
        && expect(nonStory.state().mapIndexA7E0 == std::optional<std::int32_t>{23},
                  "non-Story map IDs outside the Story 0..9 range remain valid");
}

bool testGameEngineRestoresResultTierHistoryFromEitherSuspendTail() {
    const std::array<std::int32_t, 10> expected{{
        -1, 0, 3, 4, 5, 6, 7, 8, 9, 10
    }};
    std::vector<std::int32_t> words(game::kGameSuspendFixedWordCount, 0);
    words[3] = 9;
    for (std::size_t index = 0; index < expected.size(); ++index) {
        words[game::kGameSuspendResultTierHistoryOffset + index] = expected[index];
    }
    words.insert(words.end(), {0, 0, 0});
    const auto payload = game::GameSuspendPayload::decode(words.data(), words.size());
    if (!expect(payload.has_value(),
                "valid non-18 suspend payload decodes before Engine history restore")) {
        return false;
    }

    engine::GameEngineRuntime runtime{};
    runtime.state().resultTierHistoryA854.fill(99);
    game::GameSuspendResultTierHistoryProjectionStatus status{};
    if (!expect(runtime.restoreResultTierHistoryFromSuspendPayload(*payload, &status)
                    && status == game::GameSuspendResultTierHistoryProjectionStatus::success
                    && runtime.state().resultTierHistoryA854 == expected,
                "GameEngine restores all ten A854 values losslessly from the fixed prefix")) {
        return false;
    }

    const auto before = runtime.state().resultTierHistoryA854;
    const bool restoredEmpty = runtime.restoreResultTierHistoryFromSuspendPayload(
        game::GameSuspendPayload{}, &status);
    return expect(!restoredEmpty
                    && status == game::GameSuspendResultTierHistoryProjectionStatus::fixed_prefix_unavailable
                    && runtime.state().resultTierHistoryA854 == before,
                  "incomplete suspend prefix leaves the engine's prior result history unchanged");
}

bool testGameEngineResultTierHistoryRejectsMissingOrInvalidStoryIndexAtomically() {
    auto makeOccupiedMap = [] {
        game::MapState map{};
        for (std::size_t index = 0; index < 60; ++index) {
            map.bases[index].baseTypeIndex = 0;
            map.bases[index].ownerStateIndex = -1;
        }
        return map;
    };

    engine::GameEngineRuntime missingIndex(makeOccupiedMap(), 0);
    missingIndex.state().mapIndexA7E0.reset();
    missingIndex.state().rawWordA7FC = 20999;
    (void)missingIndex.bombItemRuntimeState().setLossCounters({{17, 24}});
    if (!expect(!missingIndex.calcResultPointProjectionAndRecordStoryTier().has_value()
                    && missingIndex.state().resultTierHistoryA854 ==
                        std::array<std::int32_t, 10>{},
                "Story history write fails atomically when the stage cursor is unknown")) {
        return false;
    }

    engine::GameEngineRuntime invalidIndex(makeOccupiedMap(), 0);
    invalidIndex.state().mapIndexA7E0 = 10;
    invalidIndex.state().rawWordA7FC = 20999;
    (void)invalidIndex.bombItemRuntimeState().setLossCounters({{17, 24}});
    return expect(!invalidIndex.calcResultPointProjectionAndRecordStoryTier().has_value()
                    && invalidIndex.state().resultTierHistoryA854 ==
                        std::array<std::int32_t, 10>{},
                  "Story history write rejects index 10 without an out-of-bounds store");
}

bool testGameEngineNativeResultPointProjectionRequiresBothInputsAndSnapshotsThem() {
    auto makeOccupiedMap = [] {
        game::MapState map{};
        for (std::size_t index = 0; index < 60; ++index) {
            map.bases[index].baseTypeIndex = 0;
            map.bases[index].ownerStateIndex = -1;
        }
        return map;
    };

    engine::GameEngineRuntime missingTime(makeOccupiedMap(), 0);
    (void)missingTime.bombItemRuntimeState().setLossCounters({{17, 24}});
    if (!expect(!missingTime.calcResultPointProjection().has_value()
                    && missingTime.calcSoldierPoint() ==
                        std::optional<std::int32_t>{3},
                "known A808 soldier points remain available when A7FC time is unknown")) {
        return false;
    }

    engine::GameEngineRuntime missingSoldier(makeOccupiedMap(), 0);
    missingSoldier.state().rawWordA7FC = 20999;
    if (!expect(!missingSoldier.calcResultPointProjection().has_value()
                    && missingSoldier.calcTimePoint() ==
                        std::optional<std::int32_t>{10},
                "known A7FC time points remain available when A808 loss counters are unknown")) {
        return false;
    }

    engine::GameEngineRuntime runtime(makeOccupiedMap(), 0);
    runtime.state().rawWordA7FC = 20999;
    (void)runtime.bombItemRuntimeState().setLossCounters({{17, 24}});
    const auto projection = runtime.calcResultPointProjection();
    if (!expect(projection.has_value(),
                "complete native result inputs produce a projection")) {
        return false;
    }
    if (!expect(projection->timePoint == 10 && projection->soldierPoint == 3
                    && projection->combinedTotal == 13 && projection->resultTier == 1,
                "GameEngine combines the native time and soldier points before tiering")) {
        return false;
    }

    const auto globals = runtime.copyNativeGameGlobals();
    engine::GameEngineRuntime restored(makeOccupiedMap(), 0);
    restored.restoreNativeGameGlobals(globals);
    const auto restoredProjection = restored.calcResultPointProjection();
    return expect(restoredProjection.has_value()
                      && restoredProjection->timePoint == projection->timePoint
                      && restoredProjection->soldierPoint == projection->soldierPoint
                      && restoredProjection->combinedTotal == projection->combinedTotal
                      && restoredProjection->resultTier == projection->resultTier,
                  "native Game globals snapshot preserves all result-point inputs")
        && expect(restored.state().rawWordA7FC == std::optional<std::int32_t>{20999}
                    && restored.bombItemRuntimeState().rawFields().lossCounters ==
                        std::optional<std::array<std::int32_t, 2>>{{17, 24}},
                  "result projection round-trips the raw time word and both loss counters");
}

bool testGameEngineCalcTimePointUsesRawTurnWordAndOccupiedBaseRows() {
    game::MapState map{};
    for (std::size_t index = 0; index < 60; ++index) {
        map.bases[index].baseTypeIndex = 0;
        map.bases[index].ownerStateIndex = -1;
    }
    engine::GameEngineRuntime runtime(std::move(map), 0);
    if (!expect(!runtime.calcTimePoint().has_value(),
                "unknown Game +0xA7FC does not fabricate a time score")) {
        return false;
    }

    runtime.state().rawWordA7FC = 20999;
    if (!expect(runtime.calcTimePoint() == std::optional<std::int32_t>{10},
                "GetBaseTotal counts occupied rows even when their owner is neutral")) {
        return false;
    }

    runtime.state().rawWordA7FC = 21000;
    return expect(runtime.calcTimePoint() == std::optional<std::int32_t>{9},
                  "GameEngine time score follows the native 3500-point threshold");
}

bool testGameEngineCalcSoldierPointUsesOwnedSuspendCounters() {
    engine::GameEngineRuntime runtime{};
    if (!expect(!runtime.calcSoldierPoint().has_value(),
                "unknown Game +0xA808 counters do not fabricate a zero result")) {
        return false;
    }

    if (!runtime.bombItemRuntimeState().setLossCounters({{17, 24}})) return false;
    if (!expect(runtime.calcSoldierPoint() == std::optional<std::int32_t>{3},
                "GameEngine result point uses its owned A808 pair")) return false;

    const auto globals = runtime.copyNativeGameGlobals();
    engine::GameEngineRuntime restored{};
    restored.restoreNativeGameGlobals(globals);
    return expect(restored.calcSoldierPoint() == std::optional<std::int32_t>{3},
                  "native globals snapshot preserves the result-point inputs")
        && expect(restored.bombItemRuntimeState().rawFields().lossCounters ==
                      std::optional<std::array<std::int32_t, 2>>{{17, 24}},
                  "result-point reads the same restored two-word accumulator");
}

bool testGameStartAndArmyInitMaintainEventArmyLifecycle() {
    engine::GameEngineRuntime runtime(game::MapState{}, game::kNativeArmyDataRecordCount);
    game::NativeArmyDataSnapshot armySnapshot{};
    armySnapshot[5][0] = 2;
    armySnapshot[5][1] = 17;
    armySnapshot[5][2] = 9;
    armySnapshot[5][5] = 22;
    armySnapshot[6][0] = 3;
    armySnapshot[6][1] = 18;
    armySnapshot[6][2] = 47;
    armySnapshot[6][5] = 12;
    if (!expect(runtime.mapRuntime().restoreNativeArmyDataSnapshot(armySnapshot),
                "ArmyInit lifecycle test imports complete ARMY_DATA")) {
        return false;
    }
    (void)runtime.bombItemRuntimeState().setMatchArmyIndex(6);
    (void)runtime.bombItemRuntimeState().setLossCounters({{25, 30}});
    const std::array<bool, 4> restoredRuinFlags{{true, false, true, false}};
    const std::array<std::int32_t, game::kGameSuspendResultTierHistoryWordCount>
        storyResultHistory{{3, 2, 1, 0, -1, 2, 3, 1, 0, -1}};
    runtime.state().ruinStateFlagsA810 = restoredRuinFlags;
    runtime.state().resultTierHistoryA854 = storyResultHistory;
    runtime.applyNativeGameStart(true);
    if (!expect(runtime.bombItemRuntimeState().rawFields().matchArmyIndex == std::optional<std::int32_t>{6} &&
                    runtime.bombItemRuntimeState().rawFields().lossCounters ==
                        std::optional<std::array<std::int32_t, 2>>{{25, 30}} &&
                    runtime.state().ruinStateFlagsA810 ==
                        std::optional<std::array<bool, 4>>{restoredRuinFlags} &&
                    runtime.state().resultTierHistoryA854 == storyResultHistory,
                "GameStart(true) retains suspend-restored A800/A808, A810 and A854 history")) {
        return false;
    }
    runtime.applyNativeArmyInit(5);
    if (!expect(runtime.bombItemRuntimeState().rawFields().matchArmyIndex == std::optional<std::int32_t>{6}
                && runtime.mapRuntime().armyRoute(5)->ownerStateIndex == -1
                && runtime.mapRuntime().armyRoute(5)->importantBaseIndex == -1
                && runtime.mapRuntime().armyRoute(5)->soldierCount == 0
                && runtime.mapRuntime().armyRoute(5)->nextBaseIndex == 22,
                "ArmyInit resets only +0/+4/+8 and leaves a different current-army selector")) {
        return false;
    }
    runtime.applyNativeArmyInit(6);
    if (!expect(runtime.bombItemRuntimeState().rawFields().matchArmyIndex == std::optional<std::int32_t>{-1}
                && runtime.mapRuntime().armyRoute(6)->ownerStateIndex == -1
                && runtime.mapRuntime().armyRoute(6)->importantBaseIndex == -1
                && runtime.mapRuntime().armyRoute(6)->soldierCount == 0
                && runtime.mapRuntime().armyRoute(6)->nextBaseIndex == 12,
                "matching ArmyInit clears +0xA800 and preserves row +0x14")) {
        return false;
    }
    runtime.state().ruinStateFlagsA810 =
        std::array<bool, 4>{{true, true, true, true}};
    runtime.applyNativeGameStart(false);
    return expect(runtime.bombItemRuntimeState().rawFields().matchArmyIndex == std::optional<std::int32_t>{-1} &&
                      runtime.bombItemRuntimeState().rawFields().lossCounters ==
                          std::optional<std::array<std::int32_t, 2>>{{0, 0}},
                  "GameStart(false) sets the event-army sentinel and zeroes both A808 counters")
        && expect(runtime.state().ruinStateFlagsA810 ==
                      std::optional<std::array<bool, 4>>{
                          std::array<bool, 4>{{false, false, false, false}}},
                  "fresh GameStart(false) clears the complete native A810 ruin-flag array")
        && expect(runtime.state().ruinStateFlagsA810->size() == 4,
                  "fresh GameStart resets exactly four ruin flags")
        && expect(runtime.state().resultTierHistoryA854 == storyResultHistory,
                  "GameStart(false) preserves A854 Story history; only Game construction initializes the ten words");
}

bool testNativeGameEndArmyResetSweepsAllRowsAndPreservesSallyRawFields() {
    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    game::NativeArmyDataSnapshot snapshot{};
    for (std::size_t slot = 0; slot < snapshot.size(); ++slot) {
        snapshot[slot][0] = static_cast<std::int32_t>(slot % 4u);
        snapshot[slot][1] = static_cast<std::int32_t>(10u + slot);
        snapshot[slot][2] = static_cast<std::int32_t>(100u + slot);
        for (std::size_t word = 3; word < snapshot[slot].size(); ++word) {
            snapshot[slot][word] =
                static_cast<std::int32_t>(1000u + slot * 16u + word);
        }
    }
    if (!expect(runtime.mapRuntime().restoreNativeArmyDataSnapshot(snapshot),
                "bulk GameEnd reset imports all thirty native ARMY_DATA rows")) {
        return false;
    }

    (void)runtime.bombItemRuntimeState().setMatchArmyIndex(17);
    (void)runtime.bombItemRuntimeState().setLossCounters({{31, 47}});
    runtime.sallyModeRuntimeState().restoreRawFields({
        5, static_cast<std::uint8_t>(1), 0, 17, -1,
        static_cast<std::uint8_t>(7), static_cast<std::uint8_t>(9), 123
    });

    const auto reset = runtime.applyNativeUpdateGameEnd();
    if (!expect(static_cast<bool>(reset)
                    && reset.status == engine::NativeUpdateGameEndStatus::success
                    && reset.resetCount == game::kNativeArmyDataRecordCount
                    && !reset.firstMissingArmySlot.has_value(),
                "GameEnd ArmyInit sweep succeeds only after all thirty rows are known")) {
        return false;
    }

    for (std::size_t slot = 0; slot < snapshot.size(); ++slot) {
        const auto words = runtime.mapRuntime().armyRecordRawWords(slot);
        if (!words.has_value() ||
            (*words)[0] != -1 || (*words)[1] != -1 || (*words)[2] != 0) {
            return false;
        }
        for (std::size_t word = 3; word < snapshot[slot].size(); ++word) {
            if ((*words)[word] != snapshot[slot][word]) return false;
        }
    }

    const auto& sally = runtime.sallyModeRuntimeState().rawFields();
    return expect(
        runtime.bombItemRuntimeState().rawFields().matchArmyIndex ==
                std::optional<std::int32_t>{-1}
            && runtime.bombItemRuntimeState().rawFields().lossCounters ==
                std::optional<std::array<std::int32_t, 2>>{{31, 47}},
        "the matching A800 row marker clears while unrelated A808 counters persist")
        && expect(runtime.state().rawWordA890 ==
                          std::optional<std::int32_t>{0}
                      && runtime.state().processSelector == 11,
                  "updateGameEnd clears A890 and then selects process 11")
        && expect(sally.modeFlag == std::optional<std::uint8_t>{1}
                      && sally.provisionalArmyIndex ==
                          std::optional<std::int32_t>{17}
                      && sally.selectedBaseIndex ==
                          std::optional<std::int32_t>{5}
                      && sally.rawByteA61C ==
                          std::optional<std::uint8_t>{7}
                      && sally.rawByteA6C8 ==
                          std::optional<std::uint8_t>{9}
                      && sally.rawWordA6AC ==
                          std::optional<std::int32_t>{123},
                  "native bulk ArmyInit leaves A698/ABB8 and raw Sally fields untouched")
        && expect(runtime.mapRuntime().armyRoute(17)->ownerStateIndex == -1
                      && runtime.mapRuntime().armyRoute(17)->soldierCount == 0,
                  "the Sally index remains stale after its corresponding row is freed");
}

bool testNativeGameEndArmyResetRejectsIncompleteSnapshotAtomically() {
    engine::GameEngineRuntime runtime(game::MapState{}, 30);
    if (!runtime.mapRuntime().configureArmySlot(0, 1, 4)) return false;
    auto row = runtime.mapRuntime().armyRecordRawWords(0);
    if (!row.has_value()) return false;
    (*row)[2] = 77;
    (*row)[5] = 0x1234;
    if (!runtime.mapRuntime().restoreArmyRecordRawWords(0, *row)) return false;

    (void)runtime.bombItemRuntimeState().setMatchArmyIndex(0);
    runtime.sallyModeRuntimeState().restoreRawFields({
        4, static_cast<std::uint8_t>(1), 1, 0, -1
    });
    runtime.state().rawWordA890 = 44;
    runtime.state().processSelector = 10;
    const auto before = runtime.mapRuntime().armyRecordRawWords(0);
    const auto reset = runtime.applyNativeUpdateGameEnd();
    const auto after = runtime.mapRuntime().armyRecordRawWords(0);
    const auto& sally = runtime.sallyModeRuntimeState().rawFields();

    return expect(!static_cast<bool>(reset)
                      && reset.status ==
                          engine::NativeUpdateGameEndStatus::missing_army_data_slot
                      && reset.resetCount == 0
                      && reset.firstMissingArmySlot ==
                          std::optional<std::size_t>{1},
                  "bulk reset reports the first unknown ArmyInit slot without beginning the sweep")
        && expect(before == after && after.has_value()
                      && (*after)[0] == (*before)[0]
                      && (*after)[2] == 77
                      && (*after)[5] == 0x1234,
                  "incomplete ARMY_DATA snapshot is rejected without partial row mutation")
        && expect(runtime.state().rawWordA890 == std::optional<std::int32_t>{44}
                      && runtime.state().processSelector == 10,
                  "failed updateGameEnd preflight does not change A890 or process")
        && expect(runtime.bombItemRuntimeState().rawFields().matchArmyIndex ==
                      std::optional<std::int32_t>{0}
                      && sally.modeFlag == std::optional<std::uint8_t>{1}
                      && sally.provisionalArmyIndex ==
                          std::optional<std::int32_t>{0},
                  "incomplete bulk reset leaves A800 and active Sally raw fields unchanged");
}

bool testEngineScriptEventCheckUsesOwnedType6SubstitutionSlot() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().stateLoopGateA850 = -1;
    runtime.state().turnCountA7F8 = 5;

    script::ScriptEventRuntimeSnapshot snapshot{};
    auto raw = makeNativeTimerEventDescriptor(4, 1, 0, 0);
    raw[6] = 1;
    raw[7] = 0;  // ConditionCheck category 0.
    raw[8] = 6;  // GetExpressionVariable type 6.
    raw[9] = 0;
    raw[10] = 4; // Script substitution slot 4.
    raw[11] = 0; // equality.
    raw[12] = 0; // immediate second operand.
    raw[14] = 0;
    raw[15] = 0;
    raw[16] = 0;
    raw[17] = 42;
    raw[19] = 0;
    raw[20] = 5;
    snapshot.descriptorTable.descriptors.push_back(raw);
    snapshot.scriptSubstitutionSlots[4] = 42;
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    RecordingGameEngineScriptEventHost host;
    host.appearance = {false}; // Known native true must bypass this result.
    script::ScriptEventCheckRequest request{};
    request.eventType = 4;
    request.descriptorSelector = 1;

    const auto result = runtime.runScriptEventCheck(request, host);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    if (!expect(result.status == script::ScriptEventCheckStatus::reserved_active
                    && result.matchedEventIndex == std::optional<std::size_t>{0},
                "runtime EventCheck resolves condition category 0 from its Script-owned type-6 slot")) {
        return false;
    }
    return expect(host.appearanceCalls.empty(),
                  "a known Script substitution value is final and bypasses the host")
        && expect(after.has_value()
                      && after->scriptSubstitutionSlots ==
                          snapshot.scriptSubstitutionSlots,
                  "EventCheck leaves its source substitution slot unchanged");
}

bool testEngineEventCheckKeepsUnknownType6SlotOnPredicateHostFallback() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().stateLoopGateA850 = -1;
    runtime.state().turnCountA7F8 = 5;

    script::ScriptEventRuntimeSnapshot snapshot{};
    auto raw = makeNativeTimerEventDescriptor(4, 1, 0, 0);
    raw[6] = 1;
    raw[7] = 0;
    raw[8] = 6;
    raw[9] = 0;
    raw[10] = 4; // Slot remains unknown.
    raw[11] = 0;
    raw[12] = 0;
    raw[17] = 42;
    raw[19] = 0;
    raw[20] = 5;
    snapshot.descriptorTable.descriptors.push_back(raw);
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    RecordingGameEngineScriptEventHost host;
    host.appearance = {true};
    script::ScriptEventCheckRequest request{};
    request.eventType = 4;
    request.descriptorSelector = 1;

    const auto result = runtime.runScriptEventCheck(request, host);
    return expect(result.status == script::ScriptEventCheckStatus::reserved_active
                      && result.matchedEventIndex == std::optional<std::size_t>{0},
                  "unknown type-6 source does not become zero and can be resolved by the external predicate host")
        && expect(host.appearanceCalls == std::vector<std::size_t>{0},
                  "runtime EventCheck invokes the host exactly once for an untouched Script slot");
}

bool testScriptEventCheckWithoutRawBytesRetainsInjectedAppearance() {
    script::ScriptEventRuntime runtime{};
    script::ScriptEventDescriptorState descriptor{};
    descriptor.eventType = 4;
    descriptor.selector = 1;
    descriptor.signedWord19 = 0;
    std::vector<script::ScriptEventDescriptorState> descriptors{descriptor};

    RecordingGameEngineScriptEventHost host;
    host.allowMissingRawDescriptor = true;
    host.appearance = {true};
    script::ScriptEventCheckRequest request{};
    request.eventType = 4;
    request.descriptorSelector = 1;
    request.turnCount = 0;
    request.hasWinner = false;

    const auto result = runtime.eventCheck(descriptors, request, host);
    return expect(result.status == script::ScriptEventCheckStatus::reserved_active
                      && result.matchedEventIndex == std::optional<std::size_t>{0},
                  "synthetic descriptor projections without raw bytes retain host-driven appearance")
        && expect(host.appearanceCalls == std::vector<std::size_t>{0}
                      && !host.sawRawDescriptorBytes,
                  "raw-byte absence does not silently assume unconditional appearance");
}

bool testEngineRunStartScriptConsumesDeferredIndexAndSetsContinuationGate() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.deferredStartIndex = 9;
    snapshot.queue.commandCursor = 44;
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    const auto result = runtime.runNativeScriptStart();
    const auto after = runtime.copyNativeScriptEventSnapshot();
    return expect(result.has_value()
                      && result->status ==
                          script::ScriptRunStartStatus::deferred_event_activated
                      && result->eventIndex == std::optional<std::int32_t>{9}
                      && result->scriptFuncContinuationGateEnabled,
                  "RunStartScript activates the deferred event and opens the +0xB48 ScriptFunc continuation gate")
        && expect(after.has_value()
                      && after->queue.activeEventIndex == 9
                      && after->queue.commandCursor == std::optional<std::int32_t>{0}
                      && after->queue.deferredStartIndex == -1
                      && after->queue.scriptFuncContinuationGateB48 == 1,
                  "the engine commits the activated event, clears +0x118 and stores +0xB48=1");
}

bool testEngineRunStartScriptWithoutDeferredStillSetsContinuationGate() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 37;
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    const auto result = runtime.runNativeScriptStart();
    const auto after = runtime.copyNativeScriptEventSnapshot();
    return expect(result.has_value()
                      && result->status ==
                          script::ScriptRunStartStatus::started_without_deferred_event
                      && result->scriptFuncContinuationGateEnabled,
                  "RunStartScript still writes +0xB48 when +0x118 is already -1")
        && expect(after.has_value()
                      && after->queue.activeEventIndex == -1
                      && after->queue.commandCursor == std::optional<std::int32_t>{37}
                      && after->queue.deferredStartIndex == -1
                      && after->queue.scriptFuncContinuationGateB48 == 1,
                  "without a deferred event the existing command cursor is retained and the continuation gate is set");
}

bool testEngineRunStartScriptQueueFullUsesNativeDirectActivationFallback() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    for (std::size_t slot = 0; slot < snapshot.queue.pendingEventIndices.size(); ++slot) {
        snapshot.queue.pendingEventIndices[slot] = static_cast<std::int32_t>(slot + 1u);
    }
    snapshot.queue.deferredStartIndex = 3;
    snapshot.queue.scriptFuncContinuationGateB48 = 0;
    runtime.restoreNativeScriptEventSnapshot(snapshot);
    runtime.state().dialogExceptionValue = 2;
    struct TutorialRecorder final : script::ScriptTutorialMessageHost {
        explicit TutorialRecorder(engine::GameEngineRuntime& value) : runtime(&value) {}
        engine::GameEngineRuntime* runtime;
        mutable std::vector<std::int32_t> messages{};
        mutable std::optional<std::int32_t> activeIndexAtCallback{};
        void setTutorialMessageNo(std::int32_t messageNo) const override {
            messages.push_back(messageNo);
            const auto before = runtime->copyNativeScriptEventSnapshot();
            if (before.has_value()) activeIndexAtCallback = before->queue.activeEventIndex;
        }
    } tutorialHost{runtime};

    const auto result = runtime.runNativeScriptStart(&tutorialHost);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    return expect(result.has_value()
                      && result->status ==
                          script::ScriptRunStartStatus::deferred_event_activated
                      && result->queueFullFallbackUsed
                      && result->tutorialMessageNo == 16
                      && tutorialHost.messages == std::vector<std::int32_t>{16}
                      && tutorialHost.activeIndexAtCallback == 0
                      && result->scriptFuncContinuationGateEnabled,
                  "RunStartScript uses native direct activation when its queue is full")
        && expect(after.has_value()
                      && after->queue.activeEventIndex == 3
                      && after->queue.commandCursor == std::optional<std::int32_t>{0}
                      && after->queue.operationState == -1
                      && after->queue.skipTarget11C == -1
                      && after->queue.pendingEventIndices == snapshot.queue.pendingEventIndices
                      && after->queue.deferredStartIndex == -1
                      && after->queue.tutorialEventIndexB44 == 3
                      && after->queue.scriptFuncContinuationGateB48 == 1,
                  "fallback activates the deferred event, preserves queued indices, clears +0x118 and sets +0xB48");
}


class RecordingScriptFuncHost final : public script::ScriptCommandExecutionHost {
public:
    std::optional<std::int32_t> result{1};
    std::size_t calls{0};
    std::uint8_t lastOpcode{0};

    [[nodiscard]] std::optional<std::int32_t> executeCommand(
        std::int32_t,
        std::int32_t,
        std::uint8_t opcode,
        const std::vector<std::uint8_t>&,
        script::ScriptEventRuntimeSnapshot&) override {
        ++calls;
        lastOpcode = opcode;
        return result;
    }
};

bool testEngineOwnsScriptFuncStepAndCommitsHandlerYield() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;
    script::ScriptEventNestedCommandRaw command{};
    command.markerByte = 31;
    command.signedPayloadLength = 1;
    command.payloadBytes = {7};
    snapshot.nestedCommandsByEvent.push_back({command});
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    RecordingScriptFuncHost host{};
    const auto result = runtime.runNativeScriptFuncStep(&host);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    return expect(result.has_value()
                      && result->status ==
                          script::ScriptFuncStepStatus::command_handler_yielded
                      && host.calls == 1
                      && host.lastOpcode == 31,
                  "GameEngineRuntime dispatches the next nested command through the injected native handler contract")
        && expect(after.has_value()
                      && after->queue.activeEventIndex == 0
                      && after->queue.commandCursor == 0
                      && after->nestedCommandsByEvent[0][0].payloadBytes ==
                          std::vector<std::uint8_t>{7},
                  "the engine retains the handler's Script state and the original nested command bytes");
}



class NativeEventCtrlFallbackHost final : public script::ScriptCommandExecutionHost {
public:
    std::vector<std::string>& calls;
    explicit NativeEventCtrlFallbackHost(std::vector<std::string>& log) : calls(log) {}
    [[nodiscard]] std::optional<std::int32_t> executeCommand(
        std::int32_t,
        std::int32_t,
        std::uint8_t opcode,
        const std::vector<std::uint8_t>&,
        script::ScriptEventRuntimeSnapshot&) override {
        calls.push_back("fallback-command:" + std::to_string(opcode));
        return std::nullopt;
    }
};

class NativeEventCtrlServices final : public script::ScriptEventControllerServices {
public:
    std::vector<std::string>& calls;
    bool acknowledgeMessageOnNextPass{false};
    explicit NativeEventCtrlServices(std::vector<std::string>& log) : calls(log) {}
    void endEventScene(script::ScriptEventRuntimeSnapshot&) override {
        calls.push_back("end-event");
    }
    void messageFunc(script::ScriptEventRuntimeSnapshot& snapshot) override {
        calls.push_back("message");
        // Test seam for the confirmed Game::MessageFunc completion branch:
        // Game +0xBE1 is consumed and Script +0x110 becomes -1.
        if (acknowledgeMessageOnNextPass &&
            snapshot.queue.operationState == 0) {
            snapshot.queue.operationState = -1;
            acknowledgeMessageOnNextPass = false;
        }
    }
    void selectFunc(script::ScriptEventRuntimeSnapshot&) override {
        calls.push_back("select");
    }
    void shakeFunc(script::ScriptEventRuntimeSnapshot&) override {
        calls.push_back("shake");
    }
    void mapScrollFunc(script::ScriptEventRuntimeSnapshot&) override {
        calls.push_back("map-scroll");
    }
    void effectFunc(script::ScriptEventRuntimeSnapshot&) override {
        calls.push_back("effect");
    }
    void fadeFunc(script::ScriptEventRuntimeSnapshot&) override {
        calls.push_back("fade");
    }
    void toneFunc(script::ScriptEventRuntimeSnapshot&) override {
        calls.push_back("tone");
    }
};

class RecordingEventFlagPersistence final
    : public script::ScriptEventFlagPersistenceHost {
public:
    bool result{true};
    std::size_t calls{0};
    std::array<std::uint32_t, 16> lastWords{};

    [[nodiscard]] bool saveSkipGroup2Words(
        const std::array<std::uint32_t, 16>& words) override {
        ++calls;
        lastWords = words;
        return result;
    }
};

class RecordingScriptCommonRandom final
    : public script::ScriptCommonRandomHost {
public:
    std::vector<std::uint32_t> outputs;
    std::size_t cursor{0};

    [[nodiscard]] std::optional<std::uint32_t>
    nextScriptMt19937Output() override {
        if (cursor >= outputs.size()) return std::nullopt;
        return outputs[cursor++];
    }
};

class BoundNativeScriptGameHost final : public engine::GameEngineHost {
public:
    std::vector<std::string>& calls;
    NativeEventCtrlFallbackHost& commandHost;
    NativeEventCtrlServices& eventServices;
    script::ScriptEventFlagPersistenceHost* flagPersistenceHost{nullptr};
    script::ScriptCommonRandomHost* commonRandomHost{nullptr};
    std::optional<std::array<bool, 4>> currentRuinFlags{};

    BoundNativeScriptGameHost(
        std::vector<std::string>& log,
        NativeEventCtrlFallbackHost& command,
        NativeEventCtrlServices& services)
        : calls(log), commandHost(command), eventServices(services) {}

    void updateFlagAnimation() override { calls.push_back("flags"); }
    bool updateDialog() override {
        calls.push_back("dialog");
        return false;
    }
    void loadMapTexture() override { calls.push_back("texture"); }
    void updateStartAnimation() override { calls.push_back("start"); }
    void eventCtrl() override { calls.push_back("legacy-event"); }
    bool scriptIsRunning() const override {
        calls.push_back("legacy-isRun");
        return true;
    }
    script::ScriptCommandExecutionHost* scriptCommandExecutionHost() override {
        return &commandHost;
    }
    script::ScriptEventControllerServices* scriptEventControllerServices() override {
        return &eventServices;
    }
    script::ScriptEventFlagPersistenceHost*
    scriptEventFlagPersistenceHost() override {
        return flagPersistenceHost;
    }
    script::ScriptCommonRandomHost* scriptCommonRandomHost() override {
        return commonRandomHost;
    }
    std::optional<std::array<bool, 4>>
    scriptRuinStateFlagsA810() const override {
        return currentRuinFlags;
    }
    void drawCurrentScene() override { calls.push_back("draw"); }
};


bool testGameEngineUpdateImportsKnownRuinFlagsAndKeepsUnknownSnapshot() {
    std::vector<std::string> calls;
    NativeEventCtrlFallbackHost commandHost(calls);
    NativeEventCtrlServices services(calls);
    BoundNativeScriptGameHost host(calls, commandHost, services);
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().processSelector = 8;
    host.currentRuinFlags =
        std::array<bool, 4>{{false, true, false, true}};

    const auto first = runtime.update(host);
    if (!expect(first.disposition == engine::SceneUpdateDisposition::start_animation
                    && runtime.state().ruinStateFlagsA810 ==
                        host.currentRuinFlags,
                "GameEngine update imports a complete current ruin-state snapshot from the host")) {
        return false;
    }

    host.currentRuinFlags.reset();
    runtime.state().ruinStateFlagsA810 =
        std::array<bool, 4>{{true, false, true, false}};
    const auto second = runtime.update(host);
    return expect(second.disposition == engine::SceneUpdateDisposition::start_animation
                      && runtime.state().ruinStateFlagsA810 ==
                          std::optional<std::array<bool, 4>>{
                              std::array<bool, 4>{{true, false, true, false}}},
                  "an unavailable host snapshot never erases previously restored ruin flags");
}

bool testEngineEventCtrlResolvesGeneralMessageFromRegulationSeed() {
    std::vector<std::string> calls;
    NativeEventCtrlFallbackHost commandHost(calls);
    NativeEventCtrlServices services(calls);
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().dialogExceptionValue = 1;
    runtime.state().mapIndexA7E0 = 32;
    runtime.state().stateGeneralIdsA14 = {{
        std::optional<std::int32_t>{6},
        std::optional<std::int32_t>{4},
        std::optional<std::int32_t>{2},
        std::optional<std::int32_t>{3}
    }};

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;

    script::ScriptEventNestedCommandRaw generalMessage{};
    generalMessage.markerByte = 1;
    generalMessage.signedPayloadLength = 12;
    generalMessage.payloadBytes = {
        21, 0, 4, 2, 0, 0, 0, 20, 0, 0, 0, 0
    };
    generalMessage.rawWireBytes = {
        1, 12, 21, 0, 4, 2, 0, 0, 0, 20, 0, 0, 0, 0
    };
    snapshot.nestedCommandsByEvent.push_back({generalMessage});
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    const auto result = runtime.runNativeEventCtrl(commandHost, services);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    const auto record = runtime.eventTextRuntime().record(0);
    return expect(result.has_value() && static_cast<bool>(*result)
                      && result->lastScriptStep ==
                          script::ScriptFuncStepStatus::command_handler_yielded,
                  "opcode 1 is dispatched by the engine's EventCtrl coordinator and yields")
        && expect(record ==
                      std::optional<script::NativeEventDataRecord>{
                          script::NativeEventDataRecord{{4, 23, 3, 30}}},
                  "generalMessageScript reads selected STATE_DATA general 2 and builds native EventData [4,23,3,30]")
        && expect(runtime.eventTextRuntime().modeSelector() == 1
                      && runtime.eventTextRuntime().mapIndex() == 32
                      && !runtime.eventTextRuntime().skipable(),
                  "opcode 1 opens the Free Map dialog with the selected map and imports the current non-skipable flag")
        && expect(after.has_value()
                      && after->queue.operationState == 0
                      && after->queue.commandCursor == 1
                      && after->queue.activeEventIndex == 0,
                  "generalMessageScript resets operation state, increments its own cursor and leaves the event active");
}

bool testGameSceneUpdateRoutesOpcode25AndOwnsMapFillOverrides() {
    std::vector<std::string> calls;
    NativeEventCtrlFallbackHost commandHost(calls);
    NativeEventCtrlServices services(calls);
    BoundNativeScriptGameHost host(calls, commandHost, services);

    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().processSelector = 7;
    runtime.state().mapIndexA7E0 = 29;

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;
    script::ScriptEventNestedCommandRaw mapFill{};
    mapFill.markerByte = 25;
    mapFill.signedPayloadLength = 3;
    mapFill.payloadBytes = {0, 3, 1};
    mapFill.rawWireBytes = {25, 3, 0, 3, 1};
    snapshot.nestedCommandsByEvent.push_back({mapFill});
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    if (!expect(runtime.registerProcessHandler(
            7, [&calls](engine::GameEngineRuntime&, engine::GameEngineHost&) {
                calls.push_back("process7");
                return engine::ProcessHandlerStatus::completed;
            }), "process-seven handler registers for opcode-25 EventCtrl integration")) {
        return false;
    }

    const auto frame = runtime.runFrame(host);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    const auto& chips = runtime.overrideMapRuntime().chips();
    const auto commandResult = runtime.lastNativeMapFillCommandResult();

    return expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::process_completed
                      && frame.update.handlerStatus ==
                          engine::ProcessHandlerStatus::completed,
                  "GameScene update completes after opcode-25 mapFill command")
        && expect(chips.size() == 1
                      && chips[0].key == std::array<std::int32_t, 2>{{3, 1}}
                      && chips[0].source.x == 16.0F
                      && chips[0].destination.x == 736.0F,
                  "engine EventCtrl routes opcode 25 into its owned OverrideMapChip vector")
        && expect(commandResult.has_value()
                      && commandResult->status ==
                          game::OverrideMapRuntimeStatus::added
                      && !runtime.lastNativeMapFillCommandError().has_value(),
                  "GameEngineRuntime exposes the native mapFill result without reporting a handler error")
        && expect(after.has_value()
                      && after->queue.activeEventIndex == -1,
                  "opcode 25 remains synchronous and EventCtrl drains the active event");
}

bool testGameSceneUpdateRoutesOpcode4AndPersistsGroupTwo() {
    std::vector<std::string> calls;
    NativeEventCtrlFallbackHost commandHost(calls);
    NativeEventCtrlServices services(calls);
    BoundNativeScriptGameHost host(calls, commandHost, services);
    RecordingEventFlagPersistence persistence;
    host.flagPersistenceHost = &persistence;

    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().processSelector = 7;

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;
    script::ScriptEventNestedCommandRaw flag{};
    flag.markerByte = 4;
    flag.signedPayloadLength = 4;
    flag.payloadBytes = {2, 0x01, 0xFF, 1}; // group 2, bit 511, set.
    flag.rawWireBytes = {4, 4, 2, 0x01, 0xFF, 1};
    snapshot.nestedCommandsByEvent.push_back({flag});
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    if (!expect(runtime.registerProcessHandler(
            7, [&calls](engine::GameEngineRuntime&, engine::GameEngineHost&) {
                calls.push_back("process7");
                return engine::ProcessHandlerStatus::completed;
            }), "process-seven handler registers for opcode-4 EventCtrl integration")) {
        return false;
    }

    const auto frame = runtime.runFrame(host);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    const std::array<std::uint32_t, 16> expectedWords = [] {
        std::array<std::uint32_t, 16> words{};
        words[15] = 0x80000000u;
        return words;
    }();

    return expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::process_completed
                      && frame.update.handlerStatus ==
                          engine::ProcessHandlerStatus::completed,
                  "GameScene update completes after opcode-4 EventFlag command")
        && expect(after.has_value()
                      && after->eventFlags.group2 == expectedWords
                      && after->queue.activeEventIndex == -1,
                  "engine-owned Script snapshot commits group-2 flags and finishes its active event")
        && expect(persistence.calls == 1
                      && persistence.lastWords == expectedWords,
                  "GameEngineHost persistence service receives all sixteen updated group-2 words exactly once")
        && expect(callsAre(host, {
                      "flags", "dialog", "end-event", "message", "shake",
                      "map-scroll", "effect", "fade", "tone", "process7", "draw"
                  }),
                  "opcode 4 remains synchronous inside EventCtrl and preserves native update/process/draw order");
}

bool testEngineEventFlagReportsMissingSaveDataSkipHostAtomically() {
    std::vector<std::string> calls;
    NativeEventCtrlFallbackHost commandHost(calls);
    NativeEventCtrlServices services(calls);
    engine::GameEngineRuntime runtime(game::MapState{}, 0);

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;
    snapshot.eventFlags.group2[4] = 0x12345678u;
    const auto originalFlags = snapshot.eventFlags.group2;

    script::ScriptEventNestedCommandRaw flag{};
    flag.markerByte = 4;
    flag.signedPayloadLength = 4;
    flag.payloadBytes = {2, 0, 7, 1}; // group 2, bit 7, set.
    flag.rawWireBytes = {4, 4, 2, 0, 7, 1};
    snapshot.nestedCommandsByEvent.push_back({flag});
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    const auto result = runtime.runNativeEventCtrl(commandHost, services);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    return expect(result.has_value()
                      && result->status ==
                          script::ScriptEventControllerStatus::script_step_incomplete,
                  "missing persistence host is reported as an incomplete native EventCtrl command")
        && expect(runtime.lastNativeEventFlagCommandError() ==
                      std::optional<script::ScriptEventFlagCommandError>{
                          script::ScriptEventFlagCommandError::group_two_persistence_host_missing},
                  "GameEngineRuntime exposes the exact missing SaveData::Skip host reason")
        && expect(after.has_value()
                      && after->eventFlags.group2 == originalFlags
                      && after->queue.commandCursor == std::optional<std::int32_t>{0}
                      && after->queue.activeEventIndex == 0,
                  "failed group-2 persistence leaves both Script flag state and command cursor unchanged");
}


bool testGameSceneExpressionAction5ArmyInitReleasesOnlyItsReservationBit() {
    std::vector<std::string> calls;
    NativeEventCtrlFallbackHost commandHost(calls);
    NativeEventCtrlServices services(calls);
    BoundNativeScriptGameHost host(calls, commandHost, services);

    game::MapState initialMap{};
    initialMap.bases[5].neighborBaseIndices[2] = 9;
    engine::GameEngineRuntime runtime(
        std::move(initialMap), game::kNativeArmyDataRecordCount);
    game::NativeArmyDataSnapshot armySnapshot{};
    armySnapshot[6] = {{1, 0, 10, 5, 2, 9, 3, 10, 100, 4, 5, 6, 7, 1}};
    armySnapshot[7] = {{2, 0, 5, 5, 2, 9, 3, 10, 100, 4, 5, 6, 7, 1}};
    if (!expect(runtime.mapRuntime().restoreNativeArmyDataSnapshot(armySnapshot),
                "selector-5 integration imports a complete native thirty-row army table")) {
        return false;
    }
    const auto firstRoute = runtime.mapRuntime().issueRouteSegment(6, 2);
    const auto secondRoute = runtime.mapRuntime().issueRouteSegment(7, 2);
    if (!expect(firstRoute.has_value() && static_cast<bool>(*firstRoute)
                    && secondRoute.has_value() && static_cast<bool>(*secondRoute)
                    && runtime.mapRuntime().isDirectionReserved(5, 2, 1) ==
                        std::optional<bool>{true}
                    && runtime.mapRuntime().isDirectionReserved(5, 2, 2) ==
                        std::optional<bool>{true},
                "two armies reserve distinct owner bits on the same BASE_DATA direction")) {
        return false;
    }
    (void)runtime.bombItemRuntimeState().setMatchArmyIndex(6);

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;
    script::ScriptEventNestedCommandRaw expression{};
    expression.markerByte = 3;
    expression.signedPayloadLength = 10;
    expression.payloadBytes = {5, 0, 1, 0, 0, 0, 0, 0, 0, 0};
    expression.rawWireBytes = {3, 10, 5, 0, 1, 0, 0, 0, 0, 0, 0, 0};
    snapshot.nestedCommandsByEvent.push_back({expression});
    runtime.restoreNativeScriptEventSnapshot(snapshot);
    runtime.state().processSelector = 7;

    if (!expect(runtime.registerProcessHandler(
            7, [&calls](engine::GameEngineRuntime&, engine::GameEngineHost&) {
                calls.push_back("process7");
                return engine::ProcessHandlerStatus::completed;
            }), "process-seven handler registers for selector-5 current-army integration")) {
        return false;
    }
    const auto frame = runtime.runFrame(host);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    const auto* clearedArmy = runtime.mapRuntime().armyRoute(6);
    return expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::process_completed
                    && after.has_value()
                    && after->queue.activeEventIndex == -1,
                  "selector-5 zero-soldier command finishes through the GameScene EventCtrl path")
        && expect(clearedArmy != nullptr
                    && clearedArmy->ownerStateIndex == -1
                    && clearedArmy->importantBaseIndex == -1
                    && clearedArmy->soldierCount == 0
                    && runtime.bombItemRuntimeState().rawFields().matchArmyIndex ==
                        std::optional<std::int32_t>{-1},
                  "zero-soldier subselector 1 performs the native partial ArmyInit and clears canonical Game +0xA800")
        && expect(runtime.mapRuntime().isDirectionReserved(5, 2, 1) ==
                      std::optional<bool>{false}
                    && runtime.mapRuntime().isDirectionReserved(5, 2, 2) ==
                      std::optional<bool>{true},
                  "ArmyInit releases only the selected owner's reservation bit, preserving another army on the same direction")
        && expect(script::resolveScriptExpressionVariable(
                      5, 0, runtime.currentScriptExpressionVariableInputs()) ==
                      std::optional<std::int32_t>{0}
                    && !runtime.lastNativeExpressionAction5Error().has_value(),
                  "the next type-5 read observes the native absent selector after the real ArmyInit path");
}


bool testGameSceneExpressionAction5ArmyInitAllowsAlreadyClearReservationBit() {
    std::vector<std::string> calls;
    NativeEventCtrlFallbackHost commandHost(calls);
    NativeEventCtrlServices services(calls);
    BoundNativeScriptGameHost host(calls, commandHost, services);

    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    game::NativeArmyDataSnapshot armySnapshot{};
    armySnapshot[6] = {{1, 0, 10, 5, 2, 9, 3, 10, 100, 4, 5, 6, 7, 1}};
    if (!expect(runtime.mapRuntime().restoreNativeArmyDataSnapshot(armySnapshot),
                "already-clear reservation fixture imports the owned ARMY_DATA row")) {
        return false;
    }
    if (!expect(runtime.mapRuntime().isDirectionReserved(5, 2, 1) ==
                    std::optional<bool>{false},
                "the valid route key is known and its owner bit is initially clear")) {
        return false;
    }
    (void)runtime.bombItemRuntimeState().setMatchArmyIndex(6);

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;
    script::ScriptEventNestedCommandRaw expression{};
    expression.markerByte = 3;
    expression.signedPayloadLength = 10;
    expression.payloadBytes = {5, 0, 1, 0, 0, 0, 0, 0, 0, 0};
    expression.rawWireBytes = {3, 10, 5, 0, 1, 0, 0, 0, 0, 0, 0, 0};
    snapshot.nestedCommandsByEvent.push_back({expression});
    runtime.restoreNativeScriptEventSnapshot(snapshot);
    runtime.state().processSelector = 7;

    if (!expect(runtime.registerProcessHandler(
            7, [&calls](engine::GameEngineRuntime&, engine::GameEngineHost&) {
                calls.push_back("process7");
                return engine::ProcessHandlerStatus::completed;
            }), "process-seven handler registers for the idempotent reservation case")) {
        return false;
    }

    const auto frame = runtime.runFrame(host);
    const auto* clearedArmy = runtime.mapRuntime().armyRoute(6);
    return expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::process_completed
                    && clearedArmy != nullptr
                    && clearedArmy->ownerStateIndex == -1
                    && clearedArmy->importantBaseIndex == -1
                    && clearedArmy->soldierCount == 0
                    && runtime.bombItemRuntimeState().rawFields().matchArmyIndex ==
                        std::optional<std::int32_t>{-1},
                  "zero-soldier selector-5 command completes ArmyInit when the reservation bit was already clear")
        && expect(runtime.mapRuntime().isDirectionReserved(5, 2, 1) ==
                      std::optional<bool>{false}
                    && !runtime.lastNativeExpressionAction5Error().has_value(),
                  "idempotent owner-bit release retains known clear state and reports no command error");
}

bool testGameSceneExpressionAction4WritesOwnedStateDataGeneralIndex() {
    std::vector<std::string> calls;
    NativeEventCtrlFallbackHost commandHost(calls);
    NativeEventCtrlServices services(calls);
    BoundNativeScriptGameHost host(calls, commandHost, services);

    engine::GameEngineRuntime runtime(game::MapState{}, game::kNativeArmyDataRecordCount);
    game::NativeStateDataSnapshot stateData{};
    for (std::size_t stateIndex = 0; stateIndex < game::kStateCount; ++stateIndex) {
        game::state_data_native_snapshot_detail::writeInt32LE(
            stateData[stateIndex],
            game::state_data_native_snapshot_detail::kTeamIndexOffset,
            static_cast<std::int32_t>(stateIndex));
        game::state_data_native_snapshot_detail::writeInt32LE(
            stateData[stateIndex],
            game::state_data_native_snapshot_detail::kGeneralIndexOffset,
            1);
    }
    if (!expect(runtime.mapRuntime().restoreNativeStateDataSnapshot(stateData) ==
                    game::NativeStateDataSnapshotStatus::success,
                "selector-4 GameEngine fixture imports all four native STATE_DATA rows")) {
        return false;
    }

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;
    script::ScriptEventNestedCommandRaw expression{};
    expression.markerByte = 3;
    expression.signedPayloadLength = 10;
    expression.payloadBytes = {4, 0, 2, 0, 0, 0, 0, 0, 0, 11};
    expression.rawWireBytes = {3, 10, 4, 0, 2, 0, 0, 0, 0, 0, 0, 11};
    snapshot.nestedCommandsByEvent.push_back({expression});
    runtime.restoreNativeScriptEventSnapshot(snapshot);
    runtime.state().processSelector = 7;

    if (!expect(runtime.registerProcessHandler(
            7, [&calls](engine::GameEngineRuntime&, engine::GameEngineHost&) {
                calls.push_back("process7");
                return engine::ProcessHandlerStatus::completed;
            }), "process-seven handler registers for selector-4 STATE_DATA mutation")) {
        return false;
    }
    const auto frame = runtime.runFrame(host);
    game::NativeStateDataSnapshot written{};
    if (!expect(frame.update.disposition ==
                    engine::SceneUpdateDisposition::process_completed
                && runtime.mapRuntime().copyNativeStateDataSnapshot(written),
                "selector-4 command completes through live GameScene EventCtrl and exports raw STATE_DATA")) {
        return false;
    }
    return expect(runtime.mapRuntime().stateDataRuntime().generalIndex(2) ==
                      std::optional<std::int32_t>{11}
                    && runtime.state().stateGeneralIdsA14[2] ==
                      std::optional<std::int32_t>{11}
                    && game::state_data_native_snapshot_detail::readInt32LE(
                        written[2],
                        game::state_data_native_snapshot_detail::kGeneralIndexOffset) == 11
                    && !runtime.lastNativeExpressionAction4Error().has_value(),
                  "selector-4 updates the canonical raw +0x14 word, the Game mirror, and the exported native STATE_DATA image");
}


bool testGameSceneExpressionAction5RefreshesTypeFiveBeforeActionSixRhs() {
    std::vector<std::string> calls;
    NativeEventCtrlFallbackHost commandHost(calls);
    NativeEventCtrlServices services(calls);
    BoundNativeScriptGameHost host(calls, commandHost, services);

    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    game::NativeArmyDataSnapshot armySnapshot{};
    armySnapshot[6] = {{1, 0, 47, 8, 2, 12, 3, 10, 100, 4, 5, 6, 7, 1}};
    if (!expect(runtime.mapRuntime().restoreNativeArmyDataSnapshot(armySnapshot),
                "action-5/action-6 shared resolver test imports the active ARMY_DATA record")) {
        return false;
    }
    (void)runtime.bombItemRuntimeState().setMatchArmyIndex(6);

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;
    script::ScriptEventNestedCommandRaw changeOwner{};
    changeOwner.markerByte = 3;
    changeOwner.signedPayloadLength = 10;
    changeOwner.payloadBytes = {5, 0, 0, 0, 0, 0, 0, 0, 0, 3};
    changeOwner.rawWireBytes = {3, 10, 5, 0, 0, 0, 0, 0, 0, 0, 0, 3};
    script::ScriptEventNestedCommandRaw readOwner{};
    readOwner.markerByte = 3;
    readOwner.signedPayloadLength = 10;
    readOwner.payloadBytes = {6, 0, 4, 0, 1, 5, 0, 0, 0, 0};
    readOwner.rawWireBytes = {3, 10, 6, 0, 4, 0, 1, 5, 0, 0, 0, 0};
    snapshot.nestedCommandsByEvent.push_back({changeOwner, readOwner});
    runtime.restoreNativeScriptEventSnapshot(snapshot);
    runtime.state().processSelector = 7;

    if (!expect(runtime.registerProcessHandler(
            7, [&calls](engine::GameEngineRuntime&, engine::GameEngineHost&) {
                calls.push_back("process7");
                return engine::ProcessHandlerStatus::completed;
            }), "process-seven handler registers for sequential expression command integration")) {
        return false;
    }
    const auto frame = runtime.runFrame(host);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    if (!expect(frame.update.disposition ==
                    engine::SceneUpdateDisposition::process_completed
                && frame.update.handlerStatus ==
                    engine::ProcessHandlerStatus::completed,
                "sequential expressionScript actions finish the GameScene process")) {
        return false;
    }
    const game::ArmyRouteState* updatedArmy = runtime.mapRuntime().armyRoute(6);
    if (!expect(updatedArmy != nullptr && updatedArmy->ownerStateIndex == 3,
                "selector-5 command commits the selected ARMY_DATA +0x00 owner")) {
        return false;
    }
    if (!expect(!runtime.lastNativeExpressionAction5Error().has_value(),
                "selector-5 command completes without a retained runtime error")) {
        return false;
    }
    const auto liveInputs = runtime.currentScriptExpressionVariableInputs();
    if (!expect(script::resolveScriptExpressionVariable(5, 0, liveInputs) ==
                    std::optional<std::int32_t>{3},
                "the engine-owned type-5 resolver sees the post-selector-5 army owner")) {
        return false;
    }
    const auto action6Error = runtime.lastNativeExpressionAction6Error();
    if (action6Error.has_value()) {
        switch (*action6Error) {
        case script::ScriptExpressionAction6Error::expression_rhs_unavailable:
            return expect(false, "selector-6 recorded expression_rhs_unavailable");
        case script::ScriptExpressionAction6Error::script_command_cursor_mismatch:
            return expect(false, "selector-6 recorded script_command_cursor_mismatch");
        case script::ScriptExpressionAction6Error::script_command_cursor_unavailable:
            return expect(false, "selector-6 recorded script_command_cursor_unavailable");
        case script::ScriptExpressionAction6Error::command_too_short:
            return expect(false, "selector-6 recorded command_too_short");
        case script::ScriptExpressionAction6Error::wrong_opcode:
            return expect(false, "selector-6 recorded wrong_opcode");
        case script::ScriptExpressionAction6Error::destination_value_unknown:
            return expect(false, "selector-6 recorded destination_value_unknown");
        case script::ScriptExpressionAction6Error::script_rng_host_missing:
            return expect(false, "selector-6 recorded script_rng_host_missing");
        case script::ScriptExpressionAction6Error::script_rng_output_unavailable:
            return expect(false, "selector-6 recorded script_rng_output_unavailable");
        case script::ScriptExpressionAction6Error::script_command_cursor_overflow:
            return expect(false, "selector-6 recorded script_command_cursor_overflow");
        case script::ScriptExpressionAction6Error::not_handled:
        case script::ScriptExpressionAction6Error::none:
            return expect(false, "selector-6 router retained an unexpected non-command result");
        }
    }
    return expect(after.has_value()
                    && after->scriptSubstitutionSlots[4] ==
                        std::optional<std::int32_t>{3},
                  "selector-5 owner mutation refreshes the shared inputs before selector-6 resolves type-5 RHS");
}

bool testGameSceneUpdateRoutesExpressionAction6AndWritesScriptSlot() {
    std::vector<std::string> calls;
    NativeEventCtrlFallbackHost commandHost(calls);
    NativeEventCtrlServices services(calls);
    BoundNativeScriptGameHost host(calls, commandHost, services);

    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().processSelector = 7;

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;
    script::ScriptEventNestedCommandRaw expression{};
    expression.markerByte = 3;
    expression.signedPayloadLength = 10;
    expression.payloadBytes = {
        6, 0, 4, 0, 0, 0, 0, 0, 0, 42
    }; // action 6, destination 4, assign immediate 42.
    expression.rawWireBytes = {
        3, 10, 6, 0, 4, 0, 0, 0, 0, 0, 0, 42
    };
    snapshot.nestedCommandsByEvent.push_back({expression});
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    if (!expect(runtime.registerProcessHandler(
            7, [&calls](engine::GameEngineRuntime&, engine::GameEngineHost&) {
                calls.push_back("process7");
                return engine::ProcessHandlerStatus::completed;
            }), "process-seven handler registers for expression action-6 integration")) {
        return false;
    }

    const auto frame = runtime.runFrame(host);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    return expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::process_completed
                      && frame.update.handlerStatus ==
                          engine::ProcessHandlerStatus::completed,
                  "GameScene update completes after expressionScript action 6")
        && expect(after.has_value()
                      && after->scriptSubstitutionSlots[4] ==
                          std::optional<std::int32_t>{42}
                      && after->queue.activeEventIndex == -1,
                  "engine-owned EventCtrl writes the selected Script +0x78 slot and ends the event")
        && expect(callsAre(host, {
                      "flags", "dialog", "end-event", "message", "shake",
                      "map-scroll", "effect", "fade", "tone", "process7", "draw"
                  }),
                  "expression action 6 remains synchronous in the native GameScene update order");
}

bool testGameSceneExpressionAction6RandomUsesInjectedScriptStream() {
    std::vector<std::string> calls;
    NativeEventCtrlFallbackHost commandHost(calls);
    NativeEventCtrlServices services(calls);
    BoundNativeScriptGameHost host(calls, commandHost, services);
    RecordingScriptCommonRandom random;
    random.outputs = {0x12345670u, 0xDEADBEEFu};
    host.commonRandomHost = &random;

    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().processSelector = 7;

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;
    script::ScriptEventNestedCommandRaw expression{};
    expression.markerByte = 3;
    expression.signedPayloadLength = 10;
    expression.payloadBytes = {
        6, 0, 5, 3, 0, 0, 0, 0, 0, 10
    }; // action 6, destination 5, randomized assign(rhs=10).
    expression.rawWireBytes = {
        3, 10, 6, 0, 5, 3, 0, 0, 0, 0, 0, 10
    };
    snapshot.nestedCommandsByEvent.push_back({expression});
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    if (!expect(runtime.registerProcessHandler(
            7, [&calls](engine::GameEngineRuntime&, engine::GameEngineHost&) {
                calls.push_back("process7");
                return engine::ProcessHandlerStatus::completed;
            }), "process-seven handler registers for randomized expression action-6 integration")) {
        return false;
    }

    const auto frame = runtime.runFrame(host);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    const std::int32_t expected = static_cast<std::int32_t>(
        (0x12345670u >> 4u) % 11u);
    return expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::process_completed
                      && after.has_value()
                      && after->scriptSubstitutionSlots[5] ==
                          std::optional<std::int32_t>{expected},
                  "engine expression action 6 applies the native Script Common::Random transform")
        && expect(random.cursor == 1u,
                  "GameEngineHost Script RNG seam is consumed exactly once for a positive bound")
        && expect(!runtime.lastNativeExpressionAction6Error().has_value() ||
                      runtime.lastNativeExpressionAction6Error() ==
                          std::optional<script::ScriptExpressionAction6Error>{
                              script::ScriptExpressionAction6Error::none},
                  "successful randomized action does not retain an expression command error");
}

bool testGameSceneExpressionAction6MissingRandomHostFailsWithoutMutation() {
    std::vector<std::string> calls;
    NativeEventCtrlFallbackHost commandHost(calls);
    NativeEventCtrlServices services(calls);
    BoundNativeScriptGameHost host(calls, commandHost, services);

    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().processSelector = 7;

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;
    snapshot.scriptSubstitutionSlots[8] = 123;
    script::ScriptEventNestedCommandRaw expression{};
    expression.markerByte = 3;
    expression.signedPayloadLength = 10;
    expression.payloadBytes = {
        6, 0, 8, 3, 0, 0, 0, 0, 0, 10
    };
    expression.rawWireBytes = {
        3, 10, 6, 0, 8, 3, 0, 0, 0, 0, 0, 10
    };
    snapshot.nestedCommandsByEvent.push_back({expression});
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    const auto result = runtime.runNativeEventCtrl(commandHost, services);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    return expect(result.has_value()
                      && result->status ==
                          script::ScriptEventControllerStatus::script_step_incomplete,
                  "a positive randomized action without Script-local RNG does not falsely complete")
        && expect(runtime.lastNativeExpressionAction6Error() ==
                      std::optional<script::ScriptExpressionAction6Error>{
                          script::ScriptExpressionAction6Error::script_rng_host_missing},
                  "GameEngineRuntime exposes the exact missing Script RNG host error")
        && expect(after.has_value()
                      && after->scriptSubstitutionSlots[8] ==
                          std::optional<std::int32_t>{123}
                      && after->queue.commandCursor ==
                          std::optional<std::int32_t>{0}
                      && after->queue.activeEventIndex == 0,
                  "missing RNG host leaves destination value and Script cursor unchanged");
}

bool testEngineEventCtrlSubstituteSelectorThreeUsesOwnedSallyAndArmyRows() {
    std::vector<std::string> calls;
    NativeEventCtrlFallbackHost commandHost(calls);
    NativeEventCtrlServices services(calls);
    engine::GameEngineRuntime runtime(game::MapState{}, 30);

    const auto baseStatus = runtime.mapRuntime().restoreNativeBaseDataSnapshot(
        makeScriptSubstituteBaseDataSnapshot());
    const auto stateStatus = runtime.mapRuntime().restoreNativeStateDataSnapshot(
        makeScriptSubstituteStateDataSnapshot());
    const bool armyRestored = runtime.mapRuntime().restoreNativeArmyDataSnapshot(
        makeScriptSubstituteArmyDataSnapshot());
    runtime.sallyModeRuntimeState().restoreRawFields(
        game::SallyModeRawFields{7, 1, 3, 5, std::nullopt});

    if (!expect(baseStatus == game::NativeBaseDataSnapshotStatus::success
                    && stateStatus == game::NativeStateDataSnapshotStatus::success
                    && armyRestored,
                "GameEngineRuntime accepts complete BASE_DATA, STATE_DATA and ARMY_DATA source owners")) {
        return false;
    }

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;
    script::ScriptEventNestedCommandRaw substitute{};
    substitute.markerByte = 5;
    substitute.signedPayloadLength = 3;
    substitute.payloadBytes = {7, 3, 6}; // base 7, active state selector 3, destination 6.
    substitute.rawWireBytes = {5, 3, 7, 3, 6};
    snapshot.nestedCommandsByEvent.push_back({substitute});
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    const auto result = runtime.runNativeEventCtrl(commandHost, services);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    return expect(result.has_value()
                      && result->status ==
                          script::ScriptEventControllerStatus::completed,
                  "Script EventCtrl completes synchronously after substituteScript")
        && expect(after.has_value()
                      && after->scriptSubstitutionSlots[6] ==
                          std::optional<std::int32_t>{60}
                      && after->queue.activeEventIndex == -1,
                  "BASE_DATA slot 3 count 40 receives provisional ARMY_DATA[5].+0x08 count 20")
        && expect(std::none_of(
                      calls.begin(), calls.end(),
                      [](const std::string& call) {
                          return call == "fallback-command:5";
                      }),
                  "opcode 5 is handled by the dedicated writer, not generic command fallback")
        && expect(!runtime.lastNativeSubstituteCommandError().has_value(),
                  "successful Sally substitute has no retained command error");
}

bool testEngineEventCtrlExpressionAction3ChangedTeamUsesOwnedWorldMaskAndRng() {
    std::vector<std::string> calls;
    NativeEventCtrlFallbackHost commandHost(calls);
    NativeEventCtrlServices services(calls);
    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    const auto world = makeEngineExpressionSelector3WorldSnapshot();
    if (!expect(static_cast<bool>(
                    runtime.mapRuntime().restoreNativeMapWorldSnapshot(world)),
                "selector-3 EventCtrl fixture imports complete BASE/STATE/ARMY owners")) {
        return false;
    }

    runtime.state().enteredStateMaskA7EC = 0x04;
    (void)runtime.bombItemRuntimeState().setMatchArmyIndex(7);
    runtime.sallyModeRuntimeState().restoreRawFields(
        game::SallyModeRawFields{-1, std::uint8_t{0}, 1, -1, -1});

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;
    snapshot.scriptSubstitutionSlots[0] = 3;
    script::ScriptEventNestedCommandRaw expression{};
    expression.markerByte = 3;
    expression.signedPayloadLength = 10;
    // selector 3, state 1, Random operation, RHS = Script substitution slot 0.
    expression.payloadBytes = {3, 0, 1, 3, 1, 6, 0, 0, 0, 0};
    expression.rawWireBytes = {3, 10, 3, 0, 1, 3, 1, 6, 0, 0, 0, 0};
    snapshot.nestedCommandsByEvent.push_back({expression});
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    RecordingScriptCommonRandom random;
    random.outputs = {0u};
    const auto result = runtime.runNativeEventCtrl(
        commandHost, services,
        script::kDefaultScriptFuncSynchronousStepBudget,
        nullptr, nullptr, &random);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    const auto* base = runtime.mapRuntime().baseRuntime().base(20);
    const auto* army = runtime.mapRuntime().armyRoute(0);
    const auto& projection = runtime.lastNativeExpressionAction3Result();

    return expect(result.has_value()
                      && result->status ==
                          script::ScriptEventControllerStatus::completed,
                  "selector-3 expression completes through the live GameEngine EventCtrl router")
        && expect(random.cursor == 1,
                  "selector-3 resolves the expression RHS before consuming its Script-local RNG draw")
        && expect(after.has_value() && after->queue.activeEventIndex == -1,
                  "selector-3 command advances the owned Script queue")
        && expect(runtime.mapRuntime().stateDataRuntime().teamIndex(1) ==
                      std::optional<std::int32_t>{0},
                  "selector-3 writes the final team through the canonical STATE_DATA owner")
        && expect(base != nullptr
                      && base->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{2}
                      && base->soldierCounts[2] == 33
                      && runtime.mapRuntime().baseDispatchPool(20, 2) ==
                          std::optional<std::int32_t>{-33},
                  "GameEngine passes Game +0xA7EC into BetrayFunc's entered-state SetBattle branch")
        && expect(army != nullptr
                      && army->ownerStateIndex == -1
                      && runtime.bombItemRuntimeState().rawFields().matchArmyIndex ==
                          std::optional<std::int32_t>{7},
                  "ArmyInit updates the canonical ARMY_DATA row without clearing a nonmatching Game +0xA800 selector")
        && expect(projection != nullptr
                      && static_cast<bool>(*projection)
                      && projection->betrayFuncInvoked
                      && projection->battleHandoffRequests ==
                          std::vector<game::BetrayBattleHandoffRequest>{{0, 20, 2, 33}}
                      && projection->matchArmyIndexA800After ==
                          std::optional<std::int32_t>{7},
                  "GameEngine retains the complete Betray projection and its unexecuted SetBattle presentation request")
        && expect(!runtime.lastNativeExpressionAction3Error().has_value(),
                  "successful selector-3 EventCtrl has no retained command error");
}

bool testEngineEventCtrlExpressionAction3EqualTeamSkipsBetrayFunc() {
    std::vector<std::string> calls;
    NativeEventCtrlFallbackHost commandHost(calls);
    NativeEventCtrlServices services(calls);
    engine::GameEngineRuntime runtime(game::MapState{}, game::kNativeArmyDataRecordCount);
    const auto stateStatus = runtime.mapRuntime().restoreNativeStateDataSnapshot(
        makeScriptSubstituteStateDataSnapshot());
    if (!expect(stateStatus == game::NativeStateDataSnapshotStatus::success,
                "equal-team selector-3 fixture imports all STATE_DATA rows")) {
        return false;
    }

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;
    script::ScriptEventNestedCommandRaw expression{};
    expression.markerByte = 3;
    expression.signedPayloadLength = 10;
    expression.payloadBytes = {3, 0, 1, 0, 0, 0, 0, 0, 0, 1};
    expression.rawWireBytes = {3, 10, 3, 0, 1, 0, 0, 0, 0, 0, 0, 1};
    snapshot.nestedCommandsByEvent.push_back({expression});
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    const auto result = runtime.runNativeEventCtrl(commandHost, services);
    const auto& projection = runtime.lastNativeExpressionAction3Result();
    return expect(result.has_value()
                      && result->status ==
                          script::ScriptEventControllerStatus::completed,
                  "equal-team selector-3 command completes through EventCtrl without a full map world")
        && expect(runtime.mapRuntime().stateDataRuntime().teamIndex(1) ==
                      std::optional<std::int32_t>{1},
                  "equal-team selector-3 still performs its final STATE_DATA team store")
        && expect(projection != nullptr
                      && static_cast<bool>(*projection)
                      && !projection->betrayFuncInvoked
                      && projection->battleHandoffRequests.empty()
                      && projection->routeAnimationRequests.empty(),
                  "equal old/new team skips BetrayFunc and all Betray effects")
        && expect(!runtime.lastNativeExpressionAction3Error().has_value(),
                  "equal-team selector-3 has no retained runtime error");
}

bool testEngineEventCtrlRetainsEveryExpressionAction3PresentationRequest() {
    std::vector<std::string> calls;
    NativeEventCtrlFallbackHost commandHost(calls);
    NativeEventCtrlServices services(calls);
    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    const auto world = makeEngineExpressionSelector3WorldSnapshot();
    if (!expect(static_cast<bool>(
                    runtime.mapRuntime().restoreNativeMapWorldSnapshot(world)),
                "multi-selector-3 fixture imports both target bases and all native owners")) {
        return false;
    }

    runtime.state().enteredStateMaskA7EC = 0x0C;
    (void)runtime.bombItemRuntimeState().setMatchArmyIndex(7);
    runtime.sallyModeRuntimeState().restoreRawFields(
        game::SallyModeRawFields{-1, std::uint8_t{0}, 1, -1, -1});

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;

    script::ScriptEventNestedCommandRaw first{};
    first.markerByte = 3;
    first.signedPayloadLength = 10;
    first.payloadBytes = {3, 0, 1, 0, 0, 0, 0, 0, 0, 0};
    first.rawWireBytes = {3, 10, 3, 0, 1, 0, 0, 0, 0, 0, 0, 0};

    script::ScriptEventNestedCommandRaw second{};
    second.markerByte = 3;
    second.signedPayloadLength = 10;
    // Base 21 is owned by state 2, so changed state 3 takes the
    // independent owner!=changed-state SetBattle path.
    second.payloadBytes = {3, 0, 3, 0, 0, 0, 0, 0, 0, 0};
    second.rawWireBytes = {3, 10, 3, 0, 3, 0, 0, 0, 0, 0, 0, 0};

    snapshot.nestedCommandsByEvent.push_back({first, second});
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    const auto result = runtime.runNativeEventCtrl(commandHost, services);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    const auto& projections = runtime.nativeExpressionAction3Results();
    const auto* base20 = runtime.mapRuntime().baseRuntime().base(20);
    const auto* base21 = runtime.mapRuntime().baseRuntime().base(21);

    const bool bothRequestsMatch =
        projections.size() == 2u &&
        projections[0].battleHandoffRequests ==
            std::vector<game::BetrayBattleHandoffRequest>{{0, 20, 2, 33}} &&
        projections[1].battleHandoffRequests ==
            std::vector<game::BetrayBattleHandoffRequest>{{1, 21, 3, 24}};
    if (!bothRequestsMatch) {
        std::cerr << "[DEBUG] selector-3 retained projections: count="
                  << projections.size() << '\n';
        for (std::size_t i = 0; i < projections.size(); ++i) {
            const auto& item = projections[i];
            std::cerr << "[DEBUG] projection[" << i << "] status="
                      << static_cast<int>(item.status)
                      << " state=" << item.stateIndex
                      << " old=" << item.oldTeamIndex
                      << " new=" << item.newTeamIndex
                      << " betray=" << item.betrayFuncInvoked
                      << " allocated=" << item.allocatedArmySlots.size()
                      << " battle=" << item.battleHandoffRequests.size()
                      << " route=" << item.routeAnimationRequests.size()
                      << " erase=" << item.attackAnimationEraseRequests.size()
                      << '\n';
            for (const auto& request : item.battleHandoffRequests) {
                std::cerr << "[DEBUG] battle army=" << request.armySlot
                          << " base=" << request.baseIndex
                          << " state=" << request.attackerStateIndex
                          << " soldiers=" << request.soldierCount << '\n';
            }
        }
        if (base20 != nullptr) {
            std::cerr << "[DEBUG] base20 attacker="
                      << base20->battleAttackerStateIndex.value_or(-99) << '\n';
        }
        if (base21 != nullptr) {
            std::cerr << "[DEBUG] base21 attacker="
                      << base21->battleAttackerStateIndex.value_or(-99) << '\n';
        }
    }

    return expect(result.has_value()
                      && result->status ==
                          script::ScriptEventControllerStatus::completed
                      && after.has_value()
                      && after->queue.activeEventIndex == -1,
                  "two selector-3 commands execute synchronously in one EventCtrl pass")
        && expect(projections.size() == 2u
                      && static_cast<bool>(projections[0])
                      && static_cast<bool>(projections[1]),
                  "GameEngine retains both successful Betray projections instead of only the last")
        && expect(bothRequestsMatch,
                  "both SetBattle requests survive in command order for the future presentation host")
        && expect(runtime.mapRuntime().stateDataRuntime().teamIndex(1) ==
                      std::optional<std::int32_t>{0}
                      && runtime.mapRuntime().stateDataRuntime().teamIndex(2) ==
                      std::optional<std::int32_t>{2}
                       && runtime.mapRuntime().stateDataRuntime().teamIndex(3) ==
                      std::optional<std::int32_t>{0}
                      && base20 != nullptr
                      && base20->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{2}
                      && base21 != nullptr
                      && base21->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{3},
                  "both selector-3 ownership transitions commit through canonical STATE_DATA and BASE_DATA owners")
        && expect(runtime.lastNativeExpressionAction3Result() ==
                      &projections.back(),
                  "latest-result compatibility accessor identifies the last retained projection");
}

bool testEngineEventCtrlExpressionAction3MissingEnteredMaskIsFailureAtomic() {
    std::vector<std::string> calls;
    NativeEventCtrlFallbackHost commandHost(calls);
    NativeEventCtrlServices services(calls);
    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    const auto world = makeEngineExpressionSelector3WorldSnapshot();
    if (!expect(static_cast<bool>(
                    runtime.mapRuntime().restoreNativeMapWorldSnapshot(world)),
                "missing-mask selector-3 fixture imports complete map owners")) {
        return false;
    }
    runtime.bombItemRuntimeState().restoreRawFields(
        game::BombItemRuntimeRawFields{
            std::nullopt, std::nullopt, std::int32_t{7}});
    runtime.sallyModeRuntimeState().restoreRawFields(
        game::SallyModeRawFields{-1, std::uint8_t{0}, 1, -1, -1});

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;
    script::ScriptEventNestedCommandRaw expression{};
    expression.markerByte = 3;
    expression.signedPayloadLength = 10;
    expression.payloadBytes = {3, 0, 1, 0, 0, 0, 0, 0, 0, 0};
    expression.rawWireBytes = {3, 10, 3, 0, 1, 0, 0, 0, 0, 0, 0, 0};
    snapshot.nestedCommandsByEvent.push_back({expression});
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    const auto result = runtime.runNativeEventCtrl(commandHost, services);
    const auto* base = runtime.mapRuntime().baseRuntime().base(20);
    const auto* army = runtime.mapRuntime().armyRoute(0);
    const auto& projection = runtime.lastNativeExpressionAction3Result();
    return expect(result.has_value(),
                  "missing-mask selector-3 command reaches the GameEngine adapter")
        && expect(runtime.lastNativeExpressionAction3Error() ==
                      std::optional<script::ScriptExpressionAction3Error>{
                          script::ScriptExpressionAction3Error::betray_runtime_unavailable},
                  "missing required entered-state mask is reported as an unavailable Betray runtime")
        && expect(projection != nullptr && !static_cast<bool>(*projection),
                  "failed entered-state branch retains its exact failed MapRoute result")
        && expect(runtime.mapRuntime().stateDataRuntime().teamIndex(1) ==
                      std::optional<std::int32_t>{1}
                      && base != nullptr
                      && base->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{-1}
                      && runtime.mapRuntime().baseDispatchPool(20, 2) ==
                          std::optional<std::int32_t>{90}
                      && army != nullptr
                      && army->ownerStateIndex == -1
                      && runtime.bombItemRuntimeState().rawFields().matchArmyIndex ==
                          std::optional<std::int32_t>{7},
                  "missing entered-state mask preserves STATE_DATA, BASE_DATA, ARMY_DATA and Game +0xA800 atomically");
}

bool testEngineSubstituteCommandDoesNotInventMissingBaseSoldierSlots() {
    std::vector<std::string> calls;
    NativeEventCtrlFallbackHost commandHost(calls);
    NativeEventCtrlServices services(calls);
    engine::GameEngineRuntime runtime(game::MapState{}, 30);
    runtime.sallyModeRuntimeState().restoreRawFields(
        game::SallyModeRawFields{7, 0, 3, 5, std::nullopt});

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;
    script::ScriptEventNestedCommandRaw substitute{};
    substitute.markerByte = 5;
    substitute.signedPayloadLength = 3;
    substitute.payloadBytes = {7, 0, 2}; // Selector 0 needs the full raw BASE_DATA image.
    substitute.rawWireBytes = {5, 3, 7, 0, 2};
    snapshot.nestedCommandsByEvent.push_back({substitute});
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    const auto result = runtime.runNativeEventCtrl(commandHost, services);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    return expect(result.has_value()
                      && result->status ==
                          script::ScriptEventControllerStatus::script_step_incomplete,
                  "missing raw BASE_DATA selector value leaves ScriptFunc explicitly incomplete")
        && expect(runtime.lastNativeSubstituteCommandError() ==
                      std::optional<script::ScriptSubstituteCommandError>{
                          script::ScriptSubstituteCommandError::base_soldier_value_unavailable},
                  "engine reports the exact missing BASE_DATA soldier word")
        && expect(after.has_value()
                      && !after->scriptSubstitutionSlots[2].has_value()
                      && after->queue.commandCursor ==
                          std::optional<std::int32_t>{0}
                      && after->queue.activeEventIndex == 0,
                  "missing BASE_DATA slot does not turn its default C++ zero into a known Script value");
}

bool testGameSceneUpdateUsesEngineOwnedScriptEventCtrlAndTextQueue() {
    std::vector<std::string> calls;
    NativeEventCtrlFallbackHost commandHost(calls);
    NativeEventCtrlServices services(calls);
    BoundNativeScriptGameHost host(calls, commandHost, services);
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().processSelector = 0;
    runtime.state().dialogExceptionValue = 1;
    runtime.state().mapIndexA7E0 = 23;

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;
    script::ScriptEventNestedCommandRaw configureSkip{};
    configureSkip.markerByte = 35;
    configureSkip.signedPayloadLength = 3;
    configureSkip.payloadBytes = {1, 0, 5};
    configureSkip.rawWireBytes = {35, 3, 1, 0, 5};
    script::ScriptEventNestedCommandRaw sentence{};
    sentence.markerByte = 2;
    sentence.signedPayloadLength = 0;
    sentence.rawWireBytes = {2, 0};
    script::ScriptEventNestedCommandRaw skippedBySentence{};
    skippedBySentence.markerByte = 15;
    skippedBySentence.signedPayloadLength = 0;
    skippedBySentence.rawWireBytes = {15, 0};
    script::ScriptEventNestedCommandRaw message{};
    message.markerByte = 0;
    message.signedPayloadLength = 6;
    message.payloadBytes = {12, 0, 7, 0, 0, 0xFF};
    message.rawWireBytes = {0, 6, 12, 0, 7, 0, 0, 0xFF};
    snapshot.nestedCommandsByEvent.push_back({
        configureSkip, sentence, skippedBySentence, message
    });
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    if (!expect(runtime.registerProcessHandler(
            7, [&calls](engine::GameEngineRuntime&, engine::GameEngineHost&) {
                calls.push_back("process7");
                return engine::ProcessHandlerStatus::completed;
            }), "process zero handler registers")) {
        return false;
    }

    // Native messageScript yields into MessageFunc. First frame creates
    // the EventText record and leaves operationState=0; a later UI
    // acknowledgement is consumed by MessageFunc, then ScriptFuncEnd runs
    // on the following Game update before process 7 is dispatched.
    const auto messageFrame = runtime.runFrame(host);
    const auto waiting = runtime.copyNativeScriptEventSnapshot();
    if (!expect(messageFrame.update.disposition ==
                    engine::SceneUpdateDisposition::script_blocked
                    && waiting.has_value()
                    && waiting->queue.activeEventIndex == 0
                    && waiting->queue.operationState == 0
                    && runtime.eventTextRuntime().recordCount() == 1
                    && runtime.state().processSelector == 7,
                "native messageScript yields with an EventText record and waits in process 7")) {
        return false;
    }

    services.acknowledgeMessageOnNextPass = true;
    (void)runtime.runFrame(host);
    const auto acknowledged = runtime.copyNativeScriptEventSnapshot();
    if (!expect(acknowledged.has_value()
                    && acknowledged->queue.activeEventIndex == 0
                    && acknowledged->queue.operationState == -1,
                "MessageFunc acknowledgement clears the native text wait before ScriptFunc resumes")) {
        return false;
    }

    calls.clear();
    const auto frame = runtime.runFrame(host);
    const auto events = runtime.copyNativeScriptEventSnapshot();
    return expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::process_completed
                      && frame.update.handlerStatus ==
                          engine::ProcessHandlerStatus::completed,
                  "native EventCtrl completes the event on the frame after MessageFunc releases the text wait")
        && expect(runtime.eventTextRuntime().recordCount() == 0
                      && runtime.eventTextRuntime().cachedWords() ==
                          script::NativeEventDataRecord{{7, 12, -1, 0}},
                  "ScriptFuncEnd invokes Game::endEventScene: vector size clears but cached raw words survive")
        && expect(runtime.state().processSelector == 7
                      && runtime.eventTextRuntime().modeSelector() == 1
                      && runtime.eventTextRuntime().mapIndex() == 23
                      && runtime.eventTextRuntime().skipable()
                      && events.has_value()
                      && events->queue.skipTarget11C == 5,
                  "opcode 35 configures +0x11C, and opcode 0 imports isSkipable into the first process-7 EventText scene")
        && expect(events.has_value()
                      && events->queue.activeEventIndex == -1
                      && runtime.lastNativeEventCtrlResult().has_value()
                      && static_cast<bool>(*runtime.lastNativeEventCtrlResult())
                      && runtime.lastNativeEventCtrlResult()->endEventSceneCalled,
                  "ScriptFuncEnd completes the active event and the native controller reports a complete pass")
        && expect(callsAre(host, {
                      "flags", "dialog", "end-event", "message", "shake", "map-scroll",
                      "effect", "fade", "tone", "process7", "draw"
                  }),
                  "native GameScene update preserves EventCtrl and process/draw ordering without the legacy host eventCtrl/isRun callbacks");
}

bool testGameAddEventTextOnlyShowsOnFirstMessageInDialogProcess() {
    game::MapState initialMap{};
    initialMap.actualMapId = 23;
    engine::GameEngineRuntime runtime(initialMap, 0);
    runtime.state().dialogExceptionValue = 5;

    runtime.addEventText(script::ScriptEventTextArguments{{0, 1, 2, 3}});
    if (!expect(runtime.state().processSelector == 7
                    && runtime.eventTextRuntime().modeSelector() == 5
                    && runtime.eventTextRuntime().mapIndex() == 23,
                "first message opens EventText with the current mode/map and sets process seven")) {
        return false;
    }

    // Once process seven is active, a later add does not call show again even
    // if unrelated outer fields are changed by another host/test action.
    runtime.state().dialogExceptionValue = 3;
    runtime.state().mapIndexA7E0 = 9;
    runtime.addEventText(script::ScriptEventTextArguments{{1, 4, 5, 6}});
    return expect(runtime.eventTextRuntime().recordCount() == 2
                      && runtime.eventTextRuntime().modeSelector() == 5
                      && runtime.eventTextRuntime().mapIndex() == 23,
                  "subsequent Game::addEventText calls append without re-running EventText::show");
}


class RecordingEngineScriptSkipHost final : public script::ScriptSkipExecutionHost {
public:
    std::vector<std::string> calls{};
    float x{0.0f};
    float y{0.0f};
    void restoreMapViewPosition(float valueX, float valueY) override {
        calls.push_back("map-view");
        x = valueX;
        y = valueY;
    }
    void scriptInit(script::ScriptEventRuntimeSnapshot& snapshot) override {
        calls.push_back("script-init");
        snapshot.queue.waitRemainder114.reset();
    }
};

bool testGameEngineOwnsAndExecutesNativeScriptSkip() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 2;
    snapshot.queue.operationState = 18;
    snapshot.queue.skipTarget11C = 15;
    snapshot.skipMapViewX754 = 33.25f;
    snapshot.skipMapViewY758 = -14.5f;
    snapshot.queue.waitRemainder114 = 6;
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    RecordingEngineScriptSkipHost host{};
    const auto result = runtime.runNativeScriptSkip(host);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    return expect(result.has_value()
                      && result->status == script::ScriptSkipStatus::skipped
                      && result->targetCommandIndex == 15,
                  "GameEngineRuntime exposes the native Script::skip transition")
        && expect(after.has_value()
                      && after->queue.commandCursor == 15
                      && after->queue.operationState == -1
                      && after->queue.skipTarget11C == -1
                      && !after->queue.waitRemainder114.has_value(),
                  "skip and ScriptInit updates commit into the engine-owned Script snapshot")
        && expect(host.calls == std::vector<std::string>({"map-view", "script-init"})
                      && host.x == 33.25f
                      && host.y == -14.5f,
                  "the Game host receives the map-view restoration before ScriptInit");
}

bool testNativeMapViewTransformMatchesBothSliceStoryExampleAndInverts() {
    // The paired ARMv6/ARMv7 trace records the Story map example:
    // scale 0.5, pre-call world point (1672,1136) -> normalized view target
    // (-1.270409, 1.810342), using Matrix[0]=(5,5).
    const auto view = game::nativeWorldToMapViewPosition(
        0, 0.5F, 1672.0F, 1136.0F);
    if (!expect(view.has_value()
                    && std::fabs(view->x - (-1.270409F)) < 0.00001F
                    && std::fabs(view->y - 1.810342F) < 0.00001F,
                "native worldToViewPos reproduces the paired ARM Story example")) {
        return false;
    }

    const auto world = game::nativeMapViewToWorldPosition(
        0, 0.5F, view->x, view->y);
    if (!expect(world.has_value()
                    && std::fabs(world->x - 1672.0F) < 0.001F
                    && std::fabs(world->y - 1136.0F) < 0.001F,
                "native MapView inverse restores the saved world point")) {
        return false;
    }

    const auto secondMap = game::nativeWorldToMapViewPosition(
        20, 0.5F, 1672.0F, 1136.0F);
    return expect(secondMap.has_value(),
                  "all 40 native Scene::Matrix rows use the recovered 11-entry tables")
        && expect(!game::nativeMapViewToWorldPosition(40, 0.5F, 0.0F, 0.0F).has_value()
                      && !game::nativeMapViewToWorldPosition(0, 0.0F, 0.0F, 0.0F).has_value()
                      && !game::nativeMapViewToWorldPosition(0, 0.5F,
                                                              std::numeric_limits<float>::infinity(), 0.0F).has_value(),
                  "invalid map selectors, scales and non-finite view values fail closed");
}

bool testNativeGameSkipCombinesEventTextAndConfiguredScriptJump() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().dialogModeA87C = 7;
    runtime.addEventText(script::ScriptEventTextArguments{{10, 11, 12, 13}});
    runtime.addEventText(script::ScriptEventTextArguments{{20, 21, 22, 23}});
    runtime.addEventText(script::ScriptEventTextArguments{{30, 31, 32, 33}});
    (void)runtime.eventTextRuntime().touchSeekBar(0u);
    runtime.eventTextRuntime().setSkipable(true);
    runtime.finishEventTextSkipButtonPress();
    if (!expect(!runtime.eventTextRuntime().skipable()
                    && runtime.state().eventTextSkipEndLatchBE3,
                "native Skip Button release clears +0x1B4 and raises the +0xBE3 latch")) {
        return false;
    }

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 3;
    snapshot.queue.operationState = 18;
    snapshot.queue.skipTarget11C = 14;
    snapshot.queue.waitRemainder114 = 6;
    snapshot.skipMapViewX754 = 33.25f;
    snapshot.skipMapViewY758 = -14.5f;
    snapshot.visualEffects = script::ScriptVisualEffectSnapshot{};
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    RecordingEngineScriptSkipHost host{};
    const auto result = runtime.runNativeGameSkip(host);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    const auto cursor = runtime.eventTextRuntime().currentRecordCursor();
    return expect(result.has_value()
                      && result->status == script::ScriptSkipStatus::skipped
                      && result->targetCommandIndex == 14,
                  "Game::skip applies the configured Script destination after its EventText step")
        && expect(runtime.state().dialogModeA87C == 0
                      && !runtime.state().eventTextSkipEndLatchBE3
                      && !runtime.eventTextRuntime().skipable()
                      && cursor == std::optional<std::size_t>{1u}
                      && runtime.eventTextRuntime().recordCount() == 3u
                      && runtime.eventTextRuntime().cachedWords() ==
                          script::NativeEventDataRecord{{20, 21, 22, 23}},
                  "Game::skip advances one EventData record and clears dialog mode 7 without erasing history")
        && expect(after.has_value()
                      && after->queue.commandCursor == 14
                      && after->queue.operationState == -1
                      && after->queue.skipTarget11C == -1,
                  "the Script::skip command cursor, operation state and skip target are committed")
        && expect(host.calls == std::vector<std::string>({"map-view", "script-init"})
                      && host.x == 33.25f
                      && host.y == -14.5f,
                  "Game::skip restores the saved Game map-view coordinates before ScriptInit");
}

bool testNativeGameSkipAdvancesEventTextWithoutScriptSkipTarget() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().dialogModeA87C = 7;
    runtime.addEventText(script::ScriptEventTextArguments{{10, 11, 12, 13}});
    runtime.addEventText(script::ScriptEventTextArguments{{20, 21, 22, 23}});
    (void)runtime.eventTextRuntime().touchSeekBar(0u);
    runtime.eventTextRuntime().setSkipable(true);
    runtime.finishEventTextSkipButtonPress();

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 3;
    snapshot.queue.operationState = 18;
    snapshot.queue.skipTarget11C = -1;
    // The native Script::skip no-target return does not read the saved view.
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    RecordingEngineScriptSkipHost host{};
    const auto result = runtime.runNativeGameSkip(host);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    const auto cursor = runtime.eventTextRuntime().currentRecordCursor();
    return expect(result.has_value()
                      && result->status == script::ScriptSkipStatus::no_skip_target,
                  "Script::skip still reports its no-target status")
        && expect(runtime.state().dialogModeA87C == 0
                      && !runtime.state().eventTextSkipEndLatchBE3
                      && !runtime.eventTextRuntime().skipable()
                      && cursor == std::optional<std::size_t>{1u}
                      && runtime.eventTextRuntime().cachedWords() ==
                          script::NativeEventDataRecord{{20, 21, 22, 23}},
                  "Game::skip advances EventText and clears dialog mode before the no-target Script return")
        && expect(after.has_value()
                      && after->queue.commandCursor == 3
                      && after->queue.skipTarget11C == -1
                      && host.calls.empty(),
                  "no-target Script skip does not mutate its cursor or call map-view restoration");
}

bool testNativeGameSkipPreservesNativeEventTextOrderWithoutSavedView() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    runtime.state().dialogModeA87C = 7;
    runtime.addEventText(script::ScriptEventTextArguments{{10, 11, 12, 13}});
    runtime.addEventText(script::ScriptEventTextArguments{{20, 21, 22, 23}});
    (void)runtime.eventTextRuntime().touchSeekBar(0u);

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 3;
    snapshot.queue.operationState = 18;
    snapshot.queue.skipTarget11C = 14;
    runtime.restoreNativeScriptEventSnapshot(snapshot);

    RecordingEngineScriptSkipHost host{};
    const auto result = runtime.runNativeGameSkip(host);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    return expect(result.has_value()
                      && result->status ==
                          script::ScriptSkipStatus::map_view_position_unavailable,
                  "Game::skip reports missing native Script +0x754/+0x758 inputs")
        && expect(runtime.state().dialogModeA87C == 0
                      && runtime.eventTextRuntime().currentRecordCursor() ==
                          std::optional<std::size_t>{1u}
                      && runtime.eventTextRuntime().cachedWords() ==
                          script::NativeEventDataRecord{{20, 21, 22, 23}}
                      && runtime.eventTextRuntime().recordCount() == 2u,
                  "Game::skip commits its native EventText step before Script reports unavailable saved-view coordinates")
        && expect(after.has_value()
                      && after->queue.commandCursor == 3
                      && after->queue.skipTarget11C == 14
                      && host.calls.empty(),
                  "missing saved-view coordinates leave the Script snapshot and MapView host untouched");
}

bool testScriptSkipMapViewFloatsSurviveGameGlobalsSnapshotRoundTrip() {
    engine::GameEngineRuntime source(game::MapState{}, 0);
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.skipTarget11C = 20;
    snapshot.skipMapViewX754 = 7.25f;
    snapshot.skipMapViewY758 = -8.5f;
    source.restoreNativeScriptEventSnapshot(snapshot);
    const auto saved = source.copyNativeGameGlobals();

    engine::GameEngineRuntime restored(game::MapState{}, 0);
    restored.restoreNativeGameGlobals(saved);
    const auto roundTrip = restored.copyNativeScriptEventSnapshot();
    return expect(roundTrip.has_value()
                      && roundTrip->queue.skipTarget11C == 20
                      && roundTrip->skipMapViewX754 == 7.25f
                      && roundTrip->skipMapViewY758 == -8.5f,
                  "GameEngineGlobalsSnapshot preserves the skip target and Script map-view float inputs losslessly");
}

bool testNativeGameGlobalsSnapshotPreservesMapFillOverrideChips() {
    engine::GameEngineRuntime source(game::MapState{}, 0);
    const auto first = source.overrideMapRuntime().applyMapFill(29, 3, 1);
    const auto second = source.overrideMapRuntime().applyMapFill(29, 5, 4);
    if (!expect(first.status == game::OverrideMapRuntimeStatus::added
                    && second.status == game::OverrideMapRuntimeStatus::added,
                "mapFill creates two independent native OverrideMapChip records")) {
        return false;
    }

    const auto snapshot = source.copyNativeGameGlobals();
    engine::GameEngineRuntime restored(game::MapState{}, 0);
    restored.restoreNativeGameGlobals(snapshot);
    const auto& chips = restored.overrideMapRuntime().chips();
    return expect(chips.size() == 2
                      && chips[0].key == std::array<std::int32_t, 2>{{3, 1}}
                      && chips[1].key == std::array<std::int32_t, 2>{{5, 4}},
                  "GameEngineGlobalsSnapshot keeps the OverrideMapChip key order")
        && expect(chips[1].source.x == 288.0F
                      && chips[1].source.y == 352.0F
                      && chips[1].destination.x == 960.0F
                      && chips[1].destination.y == 768.0F,
                  "GameEngineGlobalsSnapshot preserves source and destination CGRect values");
}


bool testNativeGameGlobalsSnapshotPreservesSeparateMapRewriteVectors() {
    engine::GameEngineRuntime source(game::MapState{}, 0);
    const auto fillResult = source.overrideMapRuntime().applyMapFill(29, 3, 1);
    const auto rewriteResult =
        source.overrideMapRewriteRuntime().applyTwoArgument(9, 9, 4);
    if (!expect(fillResult.status == game::OverrideMapRuntimeStatus::added
                    && rewriteResult.status ==
                        game::OverrideMapRewriteRuntimeStatus::chip_added,
                "mapFill and mapReWrite populate their separate owners")) {
        return false;
    }

    auto rewriteSnapshot = source.overrideMapRewriteRuntime().snapshot();
    rewriteSnapshot.firstVector.push_back(game::OverrideMapChipRecord{
        {{7, 7}}, {1.0F, 2.0F, 3.0F, 4.0F}, {5.0F, 6.0F, 7.0F, 8.0F}
    });
    source.overrideMapRewriteRuntime().restoreSnapshot(rewriteSnapshot);

    const auto globals = source.copyNativeGameGlobals();
    engine::GameEngineRuntime restored(game::MapState{}, 0);
    restored.restoreNativeGameGlobals(globals);

    const auto& mapFillChips = restored.overrideMapRuntime().chips();
    const auto& rewrite = restored.overrideMapRewriteRuntime();
    return expect(mapFillChips.size() == 1u
                    && mapFillChips[0].key ==
                        std::array<std::int32_t, 2>{{3, 1}},
                  "the GameEngine snapshot keeps mapFill +0xA3E0 state separate")
        && expect(rewrite.firstVector().size() == 1u
                    && rewrite.firstVector()[0].key ==
                        std::array<std::int32_t, 2>{{7, 7}}
                    && rewrite.secondVector().size() == 1u
                    && rewrite.secondVector()[0].key ==
                        std::array<std::int32_t, 2>{{9, 4}}
                    && rewrite.secondVector()[0].source.x == 16.0F
                    && rewrite.secondVector()[0].source.y == 16.0F
                    && rewrite.secondVector()[0].destination.x == 1696.0F
                    && rewrite.secondVector()[0].destination.y == 672.0F,
                  "first/second mapReWrite vectors preserve their own 40-byte records through snapshot copy/restore");
}

bool testNativeGameGlobalsSnapshotPreservesEventTextQueueAndCache() {
    engine::GameEngineRuntime source(game::MapState{}, 0);
    auto& eventText = source.eventTextRuntime();
    eventText.show(5, 23);
    eventText.addEventText(script::ScriptEventTextArguments{{0, 7, -1, 4}});
    eventText.addEventText(script::ScriptEventTextArguments{{1, 9, 6, 8}});
    eventText.setSkipable(true);
    (void)eventText.touchSeekBar(0);
    const auto expected = eventText.copyState();

    const auto globals = source.copyNativeGameGlobals();
    engine::GameEngineRuntime restored(game::MapState{}, 0);
    restored.restoreNativeGameGlobals(globals);
    const auto actual = restored.eventTextRuntime().copyState();

    return expect(actual.records == expected.records
                      && actual.records.size() == 2,
                  "GameEngineGlobalsSnapshot preserves all four words of every EventData record")
        && expect(actual.modeSelector == 5 && actual.mapIndex == 23
                      && actual.currentRecordCursor == 0,
                  "the EventText mode/map/seek cursor are owned and restored")
        && expect(actual.cachedWords == script::NativeEventDataRecord{{0, 7, -1, 4}}
                      && actual.cachedNameFaceKey == -1
                      && actual.skipable,
                  "the last changed EventData cache words and field-2 key survive engine restore");
}




script::ScriptEventRuntimeSnapshot makeMap32BattleTriggerScriptSnapshot() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.descriptorTable.descriptors.resize(12);

    script::ScriptEventDescriptorRaw event10{};
    event10[0] = 0x08;
    event10[1] = 0x02;
    event10[2] = 0x04;
    event10[3] = 0x04;
    event10[4] = 0x01;
    event10[5] = 0x01;
    event10[6] = 0x01;
    event10[7] = 0x01; // ConditionCheck category 1.
    event10[18] = 0x04; // CheckBaseEvent selector 4.
    event10[19] = 0x00; // Exact old BASE_DATA +0x1C filter.
    snapshot.descriptorTable.descriptors[10] = event10;

    script::ScriptEventDescriptorRaw event11{};
    event11[0] = 0x09;
    event11[1] = 0x02;
    event11[2] = 0x10;
    event11[3] = 0x04;
    event11[4] = 0x01;
    event11[5] = 0x01;
    event11[6] = 0x01;
    event11[7] = 0x01; // ConditionCheck category 1.
    event11[9] = 0x05;  // EventFlag group 0, bit 5, expected clear.
    event11[18] = 0x04;
    event11[19] = 0x00;
    snapshot.descriptorTable.descriptors[11] = event11;
    return snapshot;
}

class Map32BattleEventPredicateHost final
    : public script::ScriptEventPredicateHost {
public:
    explicit Map32BattleEventPredicateHost(
        const game::MapRouteRuntime& runtime) noexcept
        : runtime_(runtime) {}

    [[nodiscard]] std::optional<bool> isEventAppearing(
        std::size_t,
        const script::ScriptEventDescriptorState& descriptor) const override {
        if (descriptor.rawDescriptorBytes.has_value() &&
            (*descriptor.rawDescriptorBytes)[6] == 0u) {
            return true;
        }
        return std::nullopt;
    }

    [[nodiscard]] std::optional<bool> checkOtherEventPredicate(
        std::size_t,
        const script::ScriptEventDescriptorState& descriptor,
        const script::ScriptEventCheckRequest& request) const override {
        if (request.eventType != 2) return std::nullopt;
        return script::evaluateCheckBaseEvent(
            descriptor, request, runtime_).matched;
    }

private:
    const game::MapRouteRuntime& runtime_;
};

bool prepareMap32OrdinaryBattleCapture(
    engine::GameEngineRuntime& runtime,
    std::int32_t baseIndex,
    std::int32_t attackerStateIndex) {
    constexpr std::array<std::int32_t, game::kStateCount> teams{{0, 1, 2, 3}};

    auto bases = makeNativeItemDropBaseDataSnapshot(
        attackerStateIndex, {{0, 0, 0}}, {{-1, -1, -1}}, 0u,
        static_cast<std::size_t>(baseIndex));
    auto& selectedBase = bases[static_cast<std::size_t>(baseIndex)];
    game::base_data_native_snapshot_detail::writeSignedByte(
        selectedBase, game::base_data_native_snapshot_detail::kTypeIndexOffset, 1);
    game::base_data_native_snapshot_detail::writeSignedByte(
        selectedBase, game::base_data_native_snapshot_detail::kOwnerStateIndexOffset, 1);
    game::base_data_native_snapshot_detail::writeInt32LE(
        selectedBase, game::base_data_native_snapshot_detail::kRawBattleWordOffset, 0);
    for (std::size_t slot = 0; slot < game::kBaseSoldierSlotCount; ++slot) {
        const std::int32_t amount =
            slot == static_cast<std::size_t>(attackerStateIndex) ? 20 : 0;
        game::base_data_native_snapshot_detail::writeInt32LE(
            selectedBase,
            game::base_data_native_snapshot_detail::kSoldierCountsOffset +
                slot * sizeof(std::int32_t),
            amount);
    }

    game::StateDataItemInventorySnapshot inventories{};
    for (auto& state : inventories) state.fill(-1);
    const auto stateData = makeNativeItemDropStateDataSnapshot(inventories);
    if (runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) !=
            game::NativeBaseDataSnapshotStatus::success ||
        runtime.mapRuntime().restoreNativeStateDataSnapshot(stateData) !=
            game::NativeStateDataSnapshotStatus::success) {
        return false;
    }

    for (std::size_t state = 0; state < teams.size(); ++state) {
        const auto index = static_cast<std::int32_t>(state);
        if (!runtime.mapRuntime().stateDataRuntime().setTeamIndex(
                index, teams[state]) ||
            !runtime.mapRuntime().stateDataRuntime().setMainHeadBaseIndex(
                index, -1)) {
            return false;
        }
    }
    runtime.seedGameLocalRandom(5489u);
    return true;
}

bool testBattleCaptureEventCheck24TriggersMap32Event10AndThenClearsMarker() {
    game::MapState map{};
    map.bases[11].baseTypeIndex = 1;
    map.bases[11].ownerStateIndex = 1;
    engine::GameEngineRuntime runtime(std::move(map), 1);
    if (!prepareMap32OrdinaryBattleCapture(runtime, 11, 0)) return false;

    runtime.state().stateLoopGateA850 = -1;
    runtime.restoreNativeScriptEventSnapshot(
        makeMap32BattleTriggerScriptSnapshot());
    const auto outcome = game::evaluateBattleRoundOutcome(
        runtime.mapRuntime(), 11);
    if (!expect(static_cast<bool>(outcome) &&
                    outcome.outcome == game::BattleRoundOutcomeKind::
                        defender_eliminated_requires_settlement,
                "Map32 base 11 fixture enters the ordinary defender-eliminated settlement")) {
        return false;
    }

    const auto plan = game::buildBattleSettlementPlan(
        runtime.mapRuntime(), outcome, false, false, 0, 0, -1, -1);
    if (!expect(static_cast<bool>(plan) &&
                    plan.branch == game::BattleSettlementBranch::ordinary_capture,
                "Map32 base 11 produces the ordered ordinary-capture plan")) {
        return false;
    }

    Map32BattleEventPredicateHost eventHost(runtime.mapRuntime());
    const auto blocked = runtime.dispatchBattleCaptureEventCheck24(
        plan, false, eventHost);
    const auto markerBeforeDispatch = runtime.mapRuntime().baseRuntime().base(11);
    if (!expect(blocked.status ==
                    engine::BattleCaptureEventCheck24Status::callbacks_not_dispatched
                    && markerBeforeDispatch != nullptr
                    && markerBeforeDispatch->battleAttackerStateIndex ==
                        std::optional<std::int32_t>{0},
                "EventCheck(2,4) and +0x1C reset remain blocked until Sound(4) is acknowledged")) {
        return false;
    }

    const auto dispatched = runtime.dispatchBattleCaptureEventCheck24(
        plan, true, eventHost);
    const auto after = runtime.copyNativeScriptEventSnapshot();
    const auto* baseAfter = runtime.mapRuntime().baseRuntime().base(11);
    return expect(static_cast<bool>(dispatched),
                  "ordinary battle capture dispatches EventCheck(2,4) before SetBaseUser preparation")
        && expect(dispatched.itemDrop.status ==
                          engine::NativeItemDropStatus::no_reward
                      && dispatched.itemDrop.randomRollCount == 3
                      && dispatched.oldBattleAttackerMarker == 0
                      && dispatched.eventCheck.status ==
                          script::ScriptEventCheckStatus::reserved_active
                      && dispatched.eventCheck.matchedEventIndex ==
                          std::optional<std::size_t>{10},
                  "native EventCheck arguments select Map32 Event10 for base11 with old +0x1C equal to zero")
        && expect(dispatched.setBaseUserPreparation.battleAttackerMarkerCleared
                      && baseAfter != nullptr
                      && baseAfter->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{-1},
                  "the attacker marker is cleared only after EventCheck(2,4) returns")
        && expect(after.has_value() && after->queue.activeEventIndex == 10,
                  "the native Script queue owns the reserved Map32 Event10 after battle capture dispatch");
}

bool testBattleCaptureEventCheck24TriggersMap32Event11ForBase15() {
    game::MapState map{};
    map.bases[15].baseTypeIndex = 1;
    map.bases[15].ownerStateIndex = 1;
    engine::GameEngineRuntime runtime(std::move(map), 1);
    if (!prepareMap32OrdinaryBattleCapture(runtime, 15, 0)) return false;

    runtime.state().stateLoopGateA850 = -1;
    runtime.restoreNativeScriptEventSnapshot(
        makeMap32BattleTriggerScriptSnapshot());
    const auto outcome = game::evaluateBattleRoundOutcome(
        runtime.mapRuntime(), 15);
    if (!outcome) return false;
    const auto plan = game::buildBattleSettlementPlan(
        runtime.mapRuntime(), outcome, false, false, 0, 0, -1, -1);
    if (!plan) return false;

    Map32BattleEventPredicateHost eventHost(runtime.mapRuntime());
    const auto dispatched = runtime.dispatchBattleCaptureEventCheck24(
        plan, true, eventHost);
    const auto* baseAfter = runtime.mapRuntime().baseRuntime().base(15);
    return expect(static_cast<bool>(dispatched),
                  "base15 ordinary capture traverses the same EventCheck/SetBaseUser bridge")
        && expect(dispatched.eventCheck.status ==
                      script::ScriptEventCheckStatus::reserved_active
                      && dispatched.eventCheck.matchedEventIndex ==
                          std::optional<std::size_t>{11},
                  "native CheckBaseEvent geometry selects Map32 Event11 only for base15")
        && expect(baseAfter != nullptr &&
                      baseAfter->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{-1},
                  "Map32 Event11 is queued before the attacker marker is reset");
}

bool testBattleCaptureEventCheck24PassesNonzeroOldMarkerWithoutNormalization() {
    game::MapState map{};
    map.bases[11].baseTypeIndex = 1;
    map.bases[11].ownerStateIndex = 1;
    engine::GameEngineRuntime runtime(std::move(map), 1);
    if (!prepareMap32OrdinaryBattleCapture(runtime, 11, 2)) return false;

    runtime.state().stateLoopGateA850 = -1;
    runtime.restoreNativeScriptEventSnapshot(
        makeMap32BattleTriggerScriptSnapshot());
    const auto outcome = game::evaluateBattleRoundOutcome(
        runtime.mapRuntime(), 11);
    if (!outcome) return false;
    const auto plan = game::buildBattleSettlementPlan(
        runtime.mapRuntime(), outcome, false, false, 2, 0, -1, -1);
    if (!plan) return false;

    Map32BattleEventPredicateHost eventHost(runtime.mapRuntime());
    const auto dispatched = runtime.dispatchBattleCaptureEventCheck24(
        plan, true, eventHost);
    const auto* baseAfter = runtime.mapRuntime().baseRuntime().base(11);
    return expect(static_cast<bool>(dispatched)
                      && dispatched.oldBattleAttackerMarker == 2,
                  "EventCheck(2,4) receives the exact signed old BASE_DATA +0x1C value")
        && expect(dispatched.eventCheck.status ==
                      script::ScriptEventCheckStatus::not_found
                      && !dispatched.eventCheck.matchedEventIndex.has_value(),
                  "Map32 Event10/11 +19=0 filters do not match an old attacker marker of 2")
        && expect(baseAfter != nullptr &&
                      baseAfter->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{-1},
                  "the ordinary capture sequence still clears +0x1C after a completed nonmatching EventCheck");
}


bool prepareNativeSallyBattleSettlement(
    engine::GameEngineRuntime& runtime,
    std::int32_t baseIndex,
    std::int32_t activeStateIndex,
    std::int32_t pendingSendWord) {
    auto armies = emptyNativeArmySnapshot();
    armies[5][0] = activeStateIndex;
    const auto activeTeam =
        runtime.mapRuntime().stateDataRuntime().teamIndex(activeStateIndex);
    if (!activeTeam.has_value() ||
        !runtime.mapRuntime().restoreNativeArmyDataSnapshot(armies) ||
        !runtime.mapRuntime().setPendingBaseSendAmount(
            baseIndex, activeStateIndex, pendingSendWord) ||
        !runtime.mapRuntime().stateDataRuntime().setTeamIndex(1, *activeTeam)) {
        return false;
    }
    runtime.state().activeStateIndexA7E8 = activeStateIndex;
    runtime.sallyModeRuntimeState().restoreRawFields({
        baseIndex, static_cast<std::uint8_t>(1), activeStateIndex, 5, -1
    });
    return true;
}

bool testEngineBuildsOrdinaryBattleSettlementFromOwnedInactiveSallyState() {
    game::MapState map{};
    map.bases[11].baseTypeIndex = 1;
    map.bases[11].ownerStateIndex = 1;
    engine::GameEngineRuntime runtime(std::move(map), 1);
    if (!prepareMap32OrdinaryBattleCapture(runtime, 11, 2)) return false;
    runtime.sallyModeRuntimeState().restoreRawFields({
        -1, static_cast<std::uint8_t>(0), 0, -1, -1
    });

    const auto outcome = game::evaluateBattleRoundOutcome(runtime.mapRuntime(), 11);
    const auto planned = runtime.buildNativeBattleSettlementPlan(outcome);
    return expect(static_cast<bool>(outcome) &&
                      outcome.outcome == game::BattleRoundOutcomeKind::
                          defender_eliminated_requires_settlement,
                  "ordinary settlement fixture reaches defender elimination")
        && expect(static_cast<bool>(planned)
                      && planned.firstIsSallyBase == std::optional<bool>{false}
                      && planned.plan.branch ==
                          game::BattleSettlementBranch::ordinary_capture
                      && planned.plan.actions[0].kind ==
                          game::BattleSettlementActionKind::play_capture_sound
                      && planned.plan.actions[1].kind ==
                          game::BattleSettlementActionKind::item_drop
                      && planned.plan.actions[2].kind ==
                          game::BattleSettlementActionKind::event_check,
                  "engine-owned inactive Sally state selects the ordinary capture sequence");
}

bool testEngineBuildsSallyNonzeroPendingSettlementWithoutOrdinaryCaptureEvents() {
    game::MapState map{};
    map.bases[11].baseTypeIndex = 1;
    map.bases[11].ownerStateIndex = 1;
    engine::GameEngineRuntime runtime(
        std::move(map), game::kNativeArmyDataRecordCount);
    if (!prepareMap32OrdinaryBattleCapture(runtime, 11, 2) ||
        !prepareNativeSallyBattleSettlement(runtime, 11, 0, -13)) {
        return false;
    }
    runtime.bombItemRuntimeState().restoreRawFields({
        static_cast<std::uint8_t>(0),
        std::array<std::int32_t, 2>{{0, 0}},
        5
    });

    const auto outcome = game::evaluateBattleRoundOutcome(runtime.mapRuntime(), 11);
    const auto planned = runtime.buildNativeBattleSettlementPlan(outcome);
    bool hasCaptureSound = false;
    bool hasOrdinaryTypeTwoEventCheck = false;
    if (planned) {
        for (std::size_t index = 0; index < planned.plan.actionCount; ++index) {
            const auto& action = planned.plan.actions[index];
            hasCaptureSound = hasCaptureSound ||
                action.kind == game::BattleSettlementActionKind::play_capture_sound;
            hasOrdinaryTypeTwoEventCheck = hasOrdinaryTypeTwoEventCheck ||
                (action.kind == game::BattleSettlementActionKind::event_check
                 && action.arg1 == 2 && action.arg2 == 4);
        }
    }
    if (!expect(static_cast<bool>(outcome) &&
                    outcome.outcome == game::BattleRoundOutcomeKind::
                        defender_eliminated_requires_settlement,
                "Sally transfer fixture reaches defender elimination")) {
        return false;
    }
    if (!expect(static_cast<bool>(planned)
                    && planned.firstIsSallyBase == std::optional<bool>{true}
                    && !planned.zeroPendingIsSallyBaseRecheck.has_value()
                    && planned.activeStateIndex == 0
                    && planned.rawPendingSendWord == -13
                    && planned.provisionalArmyIndex == 5
                    && planned.plan.branch ==
                        game::BattleSettlementBranch::sally_nonzero_pending_transfer,
                "engine-owned Sally predicate preserves negative nonzero pending-send")) {
        return false;
    }
    if (!expect(!hasCaptureSound && !hasOrdinaryTypeTwoEventCheck
                    && planned.plan.actions[0].kind ==
                        game::BattleSettlementActionKind::set_base_user
                    && planned.plan.actions[1].kind ==
                        game::BattleSettlementActionKind::copy_pending_send_to_soldier_slot
                    && planned.plan.actions[2].kind ==
                        game::BattleSettlementActionKind::overwrite_dispatch_from_soldier_slot,
                "Sally nonzero transfer includes owner handoff then bypasses ordinary capture callbacks")) {
        return false;
    }

    const auto ownerTransition =
        runtime.mapRuntime().setBaseUserOwnerTransitionWithSally(
            11, 0, 0, 0, runtime.sallyModeRuntimeState());
    if (!expect(static_cast<bool>(ownerTransition)
                    && ownerTransition.sallyHandoffStatus ==
                        std::optional<game::SallyBaseBattleHandoffStatus>{
                            game::SallyBaseBattleHandoffStatus::same_owner_no_battle},
                "the planned Sally SetBaseUser(active) handoff completes before its settlement prefix")) {
        return false;
    }

    const auto settled = runtime.applyNativeBattleSallySettlement(planned.plan);
    const auto armyAfter = runtime.mapRuntime().armyRecordRawWords(5);
    const auto pendingAfter = runtime.mapRuntime().pendingBaseSendAmount(11, 0);
    const auto soldierAfter = runtime.mapRuntime().baseSoldierSlot(11, 0);
    const auto dispatchAfter = runtime.mapRuntime().baseDispatchPool(11, 0);
    const auto* baseAfter = runtime.mapRuntime().baseRuntime().base(11);
    return expect(static_cast<bool>(settled)
                      && settled.transfer
                      && settled.gameMatchArmyCleared
                      && pendingAfter == std::optional<std::int32_t>{0}
                      && soldierAfter == std::optional<std::int32_t>{-13}
                      && dispatchAfter == std::optional<std::int32_t>{-13}
                      && armyAfter.has_value()
                      && (*armyAfter)[0] == -1 && (*armyAfter)[1] == -1
                      && (*armyAfter)[2] == 0
                      && runtime.bombItemRuntimeState().rawFields().matchArmyIndex ==
                          std::optional<std::int32_t>{-1}
                      && runtime.sallyModeRuntimeState().rawFields().modeFlag ==
                          std::optional<std::uint8_t>{0}
                      && baseAfter != nullptr
                      && baseAfter->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{2}
                      && baseAfter->rawBattleWord20 ==
                          std::optional<std::int32_t>{0},
                  "Sally nonzero transfer writes raw pending to soldiers/dispatch, runs ArmyInit and keeps +0x1C");
}

bool testEngineBuildsSallyZeroPendingSettlementWithSecondPredicateAndCaptureTail() {
    game::MapState map{};
    map.bases[11].baseTypeIndex = 1;
    map.bases[11].ownerStateIndex = 1;
    engine::GameEngineRuntime runtime(
        std::move(map), game::kNativeArmyDataRecordCount);
    if (!prepareMap32OrdinaryBattleCapture(runtime, 11, 0) ||
        !prepareNativeSallyBattleSettlement(runtime, 11, 1, 0)) {
        return false;
    }
    runtime.bombItemRuntimeState().restoreRawFields({
        static_cast<std::uint8_t>(0),
        std::array<std::int32_t, 2>{{0, 0}},
        5
    });
    runtime.state().stateLoopGateA850 = -1;
    runtime.restoreNativeScriptEventSnapshot(
        makeMap32BattleTriggerScriptSnapshot());

    const auto outcome = game::evaluateBattleRoundOutcome(runtime.mapRuntime(), 11);
    const auto planned = runtime.buildNativeBattleSettlementPlan(outcome);
    if (!expect(static_cast<bool>(planned)
                    && planned.plan.branch ==
                        game::BattleSettlementBranch::sally_zero_pending_cleanup_then_capture
                    && planned.firstIsSallyBase == std::optional<bool>{true}
                    && planned.zeroPendingIsSallyBaseRecheck ==
                        std::optional<bool>{true}
                    && planned.activeStateIndex == 1
                    && planned.rawPendingSendWord == 0,
                "zero pending performs the second owned IsSallyBase check and chooses Sally cleanup")) {
        return false;
    }

    const auto& actions = planned.plan.actions;
    const bool prefixMatches =
        planned.plan.actionCount >= 12u &&
        actions[0].kind == game::BattleSettlementActionKind::army_init &&
        actions[1].kind == game::BattleSettlementActionKind::write_game_byte &&
        actions[2].kind == game::BattleSettlementActionKind::write_game_byte &&
        actions[3].kind == game::BattleSettlementActionKind::write_game_byte &&
        actions[4].kind == game::BattleSettlementActionKind::write_game_word &&
        actions[5].kind == game::BattleSettlementActionKind::write_base_word &&
        actions[6].kind == game::BattleSettlementActionKind::play_capture_sound &&
        actions[7].kind == game::BattleSettlementActionKind::item_drop &&
        actions[8].kind == game::BattleSettlementActionKind::event_check;
    if (!expect(prefixMatches && actions[8].arg1 == 2 && actions[8].arg2 == 4,
                "Sally zero-pending cleanup is followed by the ordinary capture tail")) {
        return false;
    }

    const auto cleanup = runtime.applyNativeBattleSallySettlement(planned.plan);
    const auto armyAfter = runtime.mapRuntime().armyRecordRawWords(5);
    const auto pendingAfter = runtime.mapRuntime().pendingBaseSendAmount(11, 1);
    const auto* baseAfterCleanup = runtime.mapRuntime().baseRuntime().base(11);
    if (!expect(static_cast<bool>(cleanup)
                    && cleanup.zeroCleanup
                    && cleanup.gameMatchArmyCleared
                    && armyAfter.has_value() && (*armyAfter)[0] == -1
                    && (*armyAfter)[1] == -1 && (*armyAfter)[2] == 0
                    && pendingAfter == std::optional<std::int32_t>{0}
                    && baseAfterCleanup != nullptr
                    && baseAfterCleanup->rawBattleWord20 ==
                        std::optional<std::int32_t>{0}
                    && runtime.sallyModeRuntimeState().rawFields().modeFlag ==
                        std::optional<std::uint8_t>{0}
                    && runtime.bombItemRuntimeState().rawFields().matchArmyIndex ==
                        std::optional<std::int32_t>{-1},
                "engine-owned Sally cleanup applies ArmyInit, native raw resets and Game +0xA800 match clear")) {
        return false;
    }

    Map32BattleEventPredicateHost eventHost(runtime.mapRuntime());
    const auto dispatched = runtime.dispatchBattleCaptureEventCheck24(
        planned.plan, true, eventHost);
    const auto* baseAfter = runtime.mapRuntime().baseRuntime().base(11);
    const auto eventSnapshot = runtime.copyNativeScriptEventSnapshot();
    return expect(static_cast<bool>(dispatched)
                      && dispatched.itemDrop.status == engine::NativeItemDropStatus::no_reward
                      && dispatched.itemDrop.randomRollCount == 3
                      && dispatched.oldBattleAttackerMarker == 0
                      && dispatched.eventCheck.status ==
                          script::ScriptEventCheckStatus::reserved_active
                      && dispatched.eventCheck.matchedEventIndex ==
                          std::optional<std::size_t>{10},
                  "Sally zero-pending cleanup continues through native ItemDrop and Map32 EventCheck(2,4)")
        && expect(dispatched.setBaseUserPreparation.battleAttackerMarkerCleared
                      && baseAfter != nullptr
                      && baseAfter->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{-1}
                      && eventSnapshot.has_value()
                      && eventSnapshot->queue.activeEventIndex == 10,
                  "Map32 Event10 is reserved before the ordinary capture bridge clears +0x1C");
}

bool testEngineBattleSettlementRejectsUnknownSallyAndPendingInputs() {
    game::MapState map{};
    map.bases[11].baseTypeIndex = 1;
    map.bases[11].ownerStateIndex = 1;
    engine::GameEngineRuntime runtime(std::move(map), 1);
    if (!prepareMap32OrdinaryBattleCapture(runtime, 11, 2)) return false;
    const auto outcome = game::evaluateBattleRoundOutcome(runtime.mapRuntime(), 11);
    runtime.sallyModeRuntimeState().restoreRawFields({
        -1, std::nullopt, 0, -1, -1
    });
    const auto unknownMode = runtime.buildNativeBattleSettlementPlan(outcome);
    if (!expect(unknownMode.status ==
                    engine::NativeBattleSettlementPlanStatus::sally_mode_unknown,
                "unknown Sally mode is not silently treated as a normal base")) {
        return false;
    }

    game::MapState sallyMap{};
    sallyMap.bases[11].baseTypeIndex = 1;
    sallyMap.bases[11].ownerStateIndex = 1;
    engine::GameEngineRuntime missingPending(
        std::move(sallyMap), game::kNativeArmyDataRecordCount);
    auto stateData = makeScriptSubstituteStateDataSnapshot();
    if (!missingPending.mapRuntime().stateDataRuntime()
            .restoreNativeRecordSnapshot(stateData)) {
        return false;
    }
    auto armies = emptyNativeArmySnapshot();
    armies[5][0] = 0;
    if (!missingPending.mapRuntime().restoreNativeArmyDataSnapshot(armies) ||
        !missingPending.mapRuntime().stateDataRuntime().setTeamIndex(0, 0) ||
        !missingPending.mapRuntime().stateDataRuntime().setTeamIndex(1, 0) ||
        !missingPending.mapRuntime().stateDataRuntime().setTeamIndex(2, 2) ||
        !missingPending.mapRuntime().stateDataRuntime().setTeamIndex(3, 3) ||
        !missingPending.mapRuntime().setBattleAttackerStateIndex(11, 2) ||
        !missingPending.mapRuntime().setRawBattleWord20(11, 0) ||
        !missingPending.mapRuntime().setBaseSoldierSlot(11, 2, 20)) {
        return false;
    }
    missingPending.state().activeStateIndexA7E8 = 0;
    missingPending.sallyModeRuntimeState().restoreRawFields({
        11, static_cast<std::uint8_t>(1), 0, 5, -1
    });
    const auto missingPendingOutcome =
        game::evaluateBattleRoundOutcome(missingPending.mapRuntime(), 11);
    const auto missingPendingResult =
        missingPending.buildNativeBattleSettlementPlan(missingPendingOutcome);
    return expect(static_cast<bool>(missingPendingOutcome) &&
                      missingPendingOutcome.outcome ==
                          game::BattleRoundOutcomeKind::defender_eliminated_requires_settlement
                      && missingPendingResult.status ==
                          engine::NativeBattleSettlementPlanStatus::native_base_data_unavailable,
                  "Sally planning rejects default-zero pending words when the raw BASE_DATA image is absent");
}

bool testGameEngineRunsNativeDamageCalculateThroughCasualtiesAndOutcome() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 0;
    map.bases[0].ownerStateIndex = 2;
    map.bases[1].baseTypeIndex = 0;
    map.bases[1].ownerStateIndex = 0;
    map.bases[2].baseTypeIndex = 0;
    map.bases[2].ownerStateIndex = 1;
    engine::GameEngineRuntime runtime(std::move(map), 0);

    constexpr std::array<std::int32_t, game::kStateCount> teams{{7, 7, 9, 7}};
    constexpr std::array<std::int32_t, game::kBaseSoldierSlotCount> soldiers{{
        50, 20, 10, 5, 0
    }};
    for (std::size_t state = 0; state < teams.size(); ++state) {
        if (!runtime.mapRuntime().stateDataRuntime().setTeamIndex(
                static_cast<std::int32_t>(state), teams[state])) return false;
    }
    for (std::size_t slot = 0; slot < soldiers.size(); ++slot) {
        if (!runtime.mapRuntime().setBaseSoldierSlot(
                0, static_cast<std::int32_t>(slot), soldiers[slot])) return false;
    }
    if (!runtime.mapRuntime().setBattleAttackerStateIndex(0, 0) ||
        !runtime.mapRuntime().setRawBattleWord20(0, 77)) {
        return false;
    }

    runtime.state().activeStateIndexA7E8 = 0;
    runtime.state().enteredStateMaskA7EC = 0x02U;
    runtime.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{false, false, false, false}};
    runtime.applyNativeGameStart(false);
    runtime.sallyModeRuntimeState().restoreRawFields(
        {-1, static_cast<std::uint8_t>(0), 0, -1, -1});
    runtime.seedGameLocalRandom(5489U);

    std::array<bool, game::kStateCount> ruined{};
    std::array<game::BattleEffectCounters, game::kStateCount> effects{};
    effects[0] = {1, 1, 0};
    effects[2] = {0, 0, 1};
    const auto result = runtime.runNativeDamageCalculateRound(
        0, 0x02U, ruined, effects, 0,
        battle::NativeBattleSlice::armv7);
    const auto* baseAfter = runtime.mapRuntime().baseRuntime().base(0);
    if (!expect(static_cast<bool>(result) &&
                    static_cast<bool>(result.calculation) &&
                    static_cast<bool>(result.application) &&
                    static_cast<bool>(result.outcome) &&
                    baseAfter != nullptr,
                "GameEngineRuntime performs one DamageCalculate RNG round, applies casualties, and resolves coalition outcome")) {
        return false;
    }

    switch (result.outcome.outcome) {
    case game::BattleRoundOutcomeKind::attacker_eliminated:
        return expect(result.status ==
                          engine::NativeDamageCalculateRoundStatus::success
                          && static_cast<bool>(result.outcomeTransition)
                          && baseAfter->battleAttackerStateIndex ==
                              std::optional<std::int32_t>{-1}
                          && baseAfter->rawBattleWord20 ==
                              std::optional<std::int32_t>{77},
                      "attacker elimination clears only BASE_DATA +0x1C");
    case game::BattleRoundOutcomeKind::battle_continues:
        return expect(result.status ==
                          engine::NativeDamageCalculateRoundStatus::success
                          && static_cast<bool>(result.outcomeTransition)
                          && baseAfter->battleAttackerStateIndex ==
                              std::optional<std::int32_t>{0}
                          && baseAfter->rawBattleWord20 ==
                              std::optional<std::int32_t>{0},
                      "continuing battle clears BASE_DATA +0x20 and keeps its attacker marker");
    case game::BattleRoundOutcomeKind::defender_eliminated_requires_settlement:
        return expect(result.status ==
                          engine::NativeDamageCalculateRoundStatus::settlement_required
                          && baseAfter->battleAttackerStateIndex ==
                              std::optional<std::int32_t>{0}
                          && baseAfter->rawBattleWord20 ==
                              std::optional<std::int32_t>{77},
                      "defender elimination leaves both settlement fields untouched for the Sally/ordinary caller");
    }
    return false;
}

bool testOwnedBattleInputsDriveDamageCalculateRound() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 0;
    map.bases[0].ownerStateIndex = 2;
    map.bases[1].baseTypeIndex = 0;
    map.bases[1].ownerStateIndex = 0;
    map.bases[2].baseTypeIndex = 0;
    map.bases[2].ownerStateIndex = 1;
    engine::GameEngineRuntime runtime(std::move(map), 0);

    constexpr std::array<std::int32_t, game::kStateCount> teams{{7, 7, 9, 7}};
    constexpr std::array<std::int32_t, game::kBaseSoldierSlotCount> soldiers{{
        50, 20, 10, 5, 0
    }};
    for (std::size_t state = 0; state < teams.size(); ++state) {
        if (!runtime.mapRuntime().stateDataRuntime().setTeamIndex(
                static_cast<std::int32_t>(state), teams[state])) return false;
    }
    for (std::size_t slot = 0; slot < soldiers.size(); ++slot) {
        if (!runtime.mapRuntime().setBaseSoldierSlot(
                0, static_cast<std::int32_t>(slot), soldiers[slot])) return false;
    }
    if (!runtime.mapRuntime().setBattleAttackerStateIndex(0, 0) ||
        !runtime.mapRuntime().setRawBattleWord20(0, 77)) {
        return false;
    }

    runtime.state().activeStateIndexA7E8 = 0;
    runtime.state().enteredStateMaskA7EC = 0x02U;
    runtime.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{false, false, false, false}};
    runtime.applyNativeGameStart(false);
    runtime.sallyModeRuntimeState().restoreRawFields(
        {-1, static_cast<std::uint8_t>(0), 0, -1, -1});
    for (std::int32_t state = 0;
         state < static_cast<std::int32_t>(game::kStateCount);
         ++state) {
        if (!runtime.mapRuntime().stateDataRuntime().setProcessPassEffectCounter(
                state, 1u, state + 1) ||
            !runtime.mapRuntime().stateDataRuntime().setProcessPassEffectCounter(
                state, 2u, state + 2) ||
            !runtime.mapRuntime().stateDataRuntime().setProcessPassEffectCounter(
                state, 3u, state + 3)) {
            return false;
        }
    }

    const auto inputs = runtime.buildNativeDamageCalculateInputs(0);
    if (!expect(static_cast<bool>(inputs)
                    && inputs.inputs.enteredStateMask == 0x02U
                    && inputs.inputs.ruinedStates ==
                        std::array<bool, game::kStateCount>{{false, false, false, false}}
                    && inputs.inputs.temporarySallyArmyBonus == 0
                    && inputs.inputs.itemCountersByState[0].battle == 1
                    && inputs.inputs.itemCountersByState[0].offense == 2
                    && inputs.inputs.itemCountersByState[0].defense == 3
                    && inputs.inputs.itemCountersByState[3].battle == 4
                    && inputs.inputs.itemCountersByState[3].offense == 5
                    && inputs.inputs.itemCountersByState[3].defense == 6,
                "DamageCalculate inputs are assembled from Game masks, ruin flags and STATE_DATA process-pass counters")) {
        return false;
    }

    runtime.seedGameLocalRandom(5489U);
    const auto result = runtime.runNativeDamageCalculateRoundFromOwnedState(
        0, battle::NativeBattleSlice::armv7);
    if (!expect(static_cast<bool>(result)
                    && static_cast<bool>(result.calculation)
                    && static_cast<bool>(result.application)
                    && static_cast<bool>(result.outcome),
                "owned-state DamageCalculate entry executes a complete casualty round without caller-supplied duplicate inputs")) {
        return false;
    }

    game::MapState missingMaskMap{};
    missingMaskMap.bases[0].baseTypeIndex = 0;
    missingMaskMap.bases[0].ownerStateIndex = 2;
    engine::GameEngineRuntime missingMask(std::move(missingMaskMap), 0);
    missingMask.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{false, false, false, false}};
    missingMask.sallyModeRuntimeState().restoreRawFields(
        {-1, static_cast<std::uint8_t>(0), 0, -1, -1});
    const auto unavailable = missingMask.buildNativeDamageCalculateInputs(0);
    return expect(!static_cast<bool>(unavailable)
                    && unavailable.status ==
                        engine::NativeDamageCalculateInputStatus::entered_state_mask_unavailable,
                "owned-state battle setup refuses to invent Game +0xA7EC when its base and other inputs are valid");
}

bool testNativeComputerSendArmyUsesCustomTargetListAndOneDispatchDebit() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 0;
    map.bases[0].ownerStateIndex = 1;
    map.bases[0].neighborBaseIndices[0] = 1;
    map.bases[1].baseTypeIndex = 1;
    map.bases[1].ownerStateIndex = 2;
    map.bases[1].neighborBaseIndices[0] = 0;

    engine::GameEngineRuntime runtime(
        std::move(map), game::kNativeArmyDataRecordCount);
    using namespace game::state_data_native_snapshot_detail;
    game::NativeStateDataSnapshot stateData{};
    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        writeInt32LE(stateData[state], kTeamIndexOffset,
                     static_cast<std::int32_t>(state));
        writeInt32LE(stateData[state], kGeneralIndexOffset, 1);
        writeInt32LE(stateData[state], kMainHeadBaseIndexOffset, -1);
        writeInt32LE(stateData[state], kFieldHqBaseIndexOffset, -1);
    }
    writeInt32LE(
        stateData[1],
        kBaseTypeCountersOffset,
        1); // One owned type-0 base for the acting AI state.
    writeInt32LE(
        stateData[2],
        kBaseTypeCountersOffset + sizeof(std::int32_t),
        1); // One owned type-1 target base.
    if (!expect(runtime.mapRuntime().restoreNativeStateDataSnapshot(stateData) ==
                    game::NativeStateDataSnapshotStatus::success,
                "ComputerSendArmy fixture imports complete STATE_DATA/team/general/base counters")) {
        return false;
    }

    game::NativeArmyDataSnapshot armyData{};
    const auto emptyArmyRow = game::ArmyRouteState{}.rawWords();
    for (auto& row : armyData) row = emptyArmyRow;
    if (!expect(runtime.mapRuntime().restoreNativeArmyDataSnapshot(armyData),
                "ComputerSendArmy fixture restores thirty empty native ARMY_DATA rows")
        || !expect(runtime.mapRuntime().setBaseSoldierSlot(0, 1, 50)
                    && runtime.mapRuntime().setBaseDispatchPool(0, 1, 100)
                    && runtime.mapRuntime().setBaseSoldierSlot(1, 2, 1),
                   "ComputerSendArmy fixture seeds the source and hostile target garrisons")) {
        return false;
    }

    runtime.state().enteredStateMaskA7EC = 0x07u;
    runtime.state().activeStateIndexA7E8 = 0;
    runtime.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{false, false, false, false}};
    runtime.state().difficultyIndexA7F0 = 1;
    runtime.sallyModeRuntimeState().restoreRawFields(
        {-1, static_cast<std::uint8_t>(0), 0, -1, -1});
    script::ScriptEventRuntimeSnapshot idleScript{};
    idleScript.queue.activeEventIndex = -1;
    idleScript.queue.deferredStartIndex = -1;
    runtime.restoreNativeScriptEventSnapshot(idleScript);
    runtime.seedGameLocalRandom(5489u);
    RecordingGameEngineScriptEventHost eventHost;
    eventHost.otherPredicate = false;

    const auto result =
        runtime.runNativeComputerSendArmy(1, battle::NativeBattleSlice::armv7,
                                          eventHost);
    if (!expect(static_cast<bool>(result),
                "ComputerSendArmy completes from Game-owned state (status " +
                    std::to_string(static_cast<int>(result.status)) + ")")) {
        return false;
    }

    const auto* army = runtime.mapRuntime().armyRoute(0);
    const auto sourceGarrison = runtime.mapRuntime().baseSoldierSlot(0, 1);
    const auto sourceDispatch = runtime.mapRuntime().baseDispatchPool(0, 1);
    const auto pending = runtime.mapRuntime().pendingBaseSendAmount(0, 1);
    const auto reserved = runtime.mapRuntime().isDirectionReserved(0, 0, 1);
    return expect(result.importantBaseCandidateCount == 2
                      && result.importantBaseCandidates[0] == 0
                      && result.importantBaseCandidates[1] == 1
                      && result.importantBaseIndex == 1,
                  "ComputerSendArmy uses its native owner/union/reachability candidate list and selects the hostile target")
        && expect(result.sourceBaseIndex == 0
                      && result.pathDirection == 0
                      && result.pathMetric == 1
                      && result.outerNeighborDirection == 0,
                  "GetBasePath metric and outer IsPassable direction are distinct, with the path direction committed")
        && expect(result.randomBound == 39
                      && result.randomDrawConsumed
                      && result.dispatchedSoldiers == 14
                      && result.dispatchedSoldiers ==
                          (49 - result.randomLoss),
                  "native divide-by-five Random(q) amount uses the owner-held one-soldier reserve")
        && expect(army != nullptr
                      && army->ownerStateIndex == 1
                      && army->importantBaseIndex == 1
                      && army->soldierCount == result.dispatchedSoldiers
                      && army->sourceBaseIndex == 0
                      && army->nextBaseIndex == 1,
                  "ARMY_DATA carries the selected important target and the committed route")
        && expect(sourceGarrison ==
                      std::optional<std::int32_t>{50 - result.dispatchedSoldiers},
                  "ComputerSendArmy debits the source garrison once")
        && expect(sourceDispatch ==
                      std::optional<std::int32_t>{100 - result.dispatchedSoldiers},
                  "ComputerSendArmy does not pre-debit: SetArmyMove commits one dispatch-pool debit")
        && expect(pending == std::optional<std::int32_t>{0}
                      && reserved == std::optional<bool>{true}
                      && result.routeCommitted
                      && result.routeEventCheck.has_value()
                      && result.routeEventCheck->status ==
                          script::ScriptEventCheckStatus::not_found,
                  "route reservation, EventCheck(2,2), pending-send clear and dispatch commit complete in native order");
}

bool testNativeGetImportantBaseUsesNativeScoreAndMakeBaseListTieOrder() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 0;
    map.bases[0].ownerStateIndex = 0;
    map.bases[0].neighborBaseIndices[0] = 1;
    map.bases[1].baseTypeIndex = 1;
    map.bases[1].ownerStateIndex = -1;
    map.bases[2].baseTypeIndex = 0;
    map.bases[2].ownerStateIndex = 0;
    map.bases[2].neighborBaseIndices[0] = 3;
    map.bases[3].baseTypeIndex = 1;
    map.bases[3].ownerStateIndex = -1;

    engine::GameEngineRuntime runtime(
        std::move(map), game::kNativeArmyDataRecordCount);
    using namespace game::state_data_native_snapshot_detail;
    game::NativeStateDataSnapshot stateData{};
    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        writeInt32LE(
            stateData[state], kTeamIndexOffset,
            static_cast<std::int32_t>(state));
        writeInt32LE(stateData[state], kGeneralIndexOffset, 1);
        writeInt32LE(stateData[state], kMainHeadBaseIndexOffset, -1);
        writeInt32LE(stateData[state], kFieldHqBaseIndexOffset, -1);
    }
    writeInt32LE(
        stateData[0],
        kBaseTypeCountersOffset,
        2); // Two owned type-0 bases.
    if (!expect(runtime.mapRuntime().restoreNativeStateDataSnapshot(stateData) ==
                    game::NativeStateDataSnapshotStatus::success,
                "GetImportantBase fixture restores complete STATE_DATA including general/team/base counters")
        || !expect(runtime.mapRuntime().setBaseSoldierSlot(0, 0, 10)
                    && runtime.mapRuntime().setBaseSoldierSlot(2, 0, 10),
                   "GetImportantBase fixture seeds both candidate garrisons")) {
        return false;
    }

    runtime.state().enteredStateMaskA7EC = 0x01u;
    runtime.state().activeStateIndexA7E8 = 0;
    runtime.state().difficultyIndexA7F0 = 2;
    runtime.sallyModeRuntimeState().restoreRawFields(
        {-1, static_cast<std::uint8_t>(0), 0, -1, -1});

    const auto selected = runtime.runNativeGetImportantBase(
        0, battle::NativeBattleSlice::armv7);
    return expect(static_cast<bool>(selected),
                  "GetImportantBase computes from owned Game/STATE/BASE data (status " +
                      std::to_string(static_cast<int>(selected.status)) + ")")
        && expect(selected.generalId == 1
                      && selected.difficultyIndex == 2
                      && selected.ownedBaseCount == 2
                      && selected.candidateCount == 2,
                  "GetImportantBase uses the active state's raw general ID and eight-counter GetBaseNum")
        && expect(selected.candidateBaseIndices[0] == 0
                      && selected.candidateBaseIndices[1] == 2,
                  "MakeBaseList preserves ascending BASE_DATA owner-equality order")
        && expect(selected.candidateScores[0] == 17
                      && selected.candidateScores[1] == 17,
                  "GetImportantBase applies neighbor-type bias and neutral-owner power bonus")
        && expect(selected.selectedBaseIndex == 0,
                  "strict greater-than score comparison keeps the first MakeBaseList candidate on ties")
        && [&]() {
            runtime.state().stateLoopGateA850 = -1;
            runtime.state().turnCountA7F8 = 0;
            script::ScriptEventRuntimeSnapshot eventSnapshot{};
            eventSnapshot.descriptorTable.descriptors.push_back(
                makeNativeTimerEventDescriptor(2, 5, 0, 0));
            runtime.restoreNativeScriptEventSnapshot(eventSnapshot);
            RecordingGameEngineScriptEventHost eventHost;
            eventHost.otherPredicate = true;

            const auto moveHead = runtime.runNativeComputerMoveHead(
                0, battle::NativeBattleSlice::armv7, eventHost);
            const auto afterMove =
                runtime.mapRuntime().stateDataRuntime().mainHeadBaseIndex(0);
            const auto scriptAfterMove = runtime.copyNativeScriptEventSnapshot();
            if (!expect(static_cast<bool>(moveHead)
                            && moveHead.mainHeadWritten
                            && moveHead.selectedBaseIndex == 0
                            && moveHead.previousMainHeadBaseIndex ==
                                std::optional<std::int32_t>{-1}
                            && moveHead.fieldHqBaseIndex ==
                                std::optional<std::int32_t>{-1}
                            && moveHead.eventCheckRequired
                            && moveHead.eventCheck.has_value()
                            && moveHead.eventCheck->status ==
                                script::ScriptEventCheckStatus::reserved_active
                            && moveHead.eventCheck->matchedEventIndex ==
                                std::optional<std::size_t>{0}
                            && afterMove == std::optional<std::int32_t>{0}
                            && scriptAfterMove.has_value()
                            && scriptAfterMove->queue.activeEventIndex == 0,
                        "ComputerMoveHead stores +0x04 and dispatches EventCheck(2,5,base,state) in native order")) {
                return false;
            }

            if (!runtime.mapRuntime().stateDataRuntime().setFieldHqBaseIndex(0, 0)) {
                return false;
            }
            const auto fieldHqSkip = runtime.runNativeComputerMoveHead(
                0, battle::NativeBattleSlice::armv7, eventHost);
            if (!expect(static_cast<bool>(fieldHqSkip)
                            && !fieldHqSkip.mainHeadWritten
                            && !fieldHqSkip.eventCheckRequired
                            && !fieldHqSkip.eventCheck.has_value()
                            && runtime.mapRuntime().stateDataRuntime()
                                   .mainHeadBaseIndex(0) ==
                                std::optional<std::int32_t>{0},
                        "ComputerMoveHead skips the write and EventCheck when selected base equals STATE_DATA +0x10")) {
                return false;
            }

            // ComputerFunc state1 is non-active and entered. Its current
            // Game +0xA744 value is set to the exact difficulty-2 threshold 31.
            runtime.state().enteredStateMaskA7EC = 0x03u;
            runtime.state().activeStateIndexA7E8 = 0;
            runtime.state().ruinStateFlagsA810 =
                std::array<bool, game::kStateCount>{{false, false, false, false}};
            runtime.state().difficultyIndexA7F0 = 2;
            runtime.state().dialogModeA87C = 0;
            runtime.turnEndCountdownRuntime().restoreSuspendValue(31);

            game::NativeArmyDataSnapshot emptyArmies{};
            const auto emptyArmyRow = game::ArmyRouteState{}.rawWords();
            for (auto& row : emptyArmies) row = emptyArmyRow;
            if (!expect(runtime.mapRuntime().restoreNativeArmyDataSnapshot(emptyArmies),
                        "ComputerFunc prefix fixture restores complete empty ARMY_DATA")
                ) {
                return false;
            }

            script::ScriptEventRuntimeSnapshot idleScript{};
            idleScript.queue.activeEventIndex = -1;
            idleScript.queue.deferredStartIndex = -1;
            runtime.restoreNativeScriptEventSnapshot(idleScript);
            runtime.seedGameLocalRandom(5489u);

            const auto prefix = runtime.runNativeComputerFuncHeadAndBomb(
                1, battle::NativeBattleSlice::armv7, eventHost);
            if (!expect(static_cast<bool>(prefix)
                            && prefix.status ==
                                engine::ComputerFuncHeadBombStatus::success
                            && prefix.countdownValue == 31
                            && prefix.requiredCountdownValue == 31
                            && prefix.moveHead.has_value()
                            && prefix.moveHead->selectedBaseIndex == -1
                            && !prefix.moveHead->mainHeadWritten
                            && prefix.avoidBomb.has_value()
                            && prefix.avoidBomb->randomThreshold == 12
                            && prefix.avoidBomb->randomRoll == 25
                            && prefix.avoidBomb->evacuationCount == 0,
                        "matching A744 gate calls MoveHead first, then one Random(100) Bomb-avoidance scan")) {
                return false;
            }

            const auto randomBeforeMiss = runtime.copyGameLocalRandomSnapshot();
            runtime.turnEndCountdownRuntime().restoreSuspendValue(30);
            const auto missedGate = runtime.runNativeComputerFuncHeadAndBomb(
                1, battle::NativeBattleSlice::armv7, eventHost);
            const auto randomAfterMiss = runtime.copyGameLocalRandomSnapshot();
            return expect(static_cast<bool>(missedGate)
                              && missedGate.status ==
                                  engine::ComputerFuncHeadBombStatus::countdown_gate_not_reached
                              && missedGate.countdownValue == 30
                              && missedGate.requiredCountdownValue == 31
                              && !missedGate.moveHead.has_value()
                              && !missedGate.avoidBomb.has_value()
                              && randomBeforeMiss.has_value()
                              && randomAfterMiss.has_value()
                              && randomBeforeMiss->index == randomAfterMiss->index
                              && randomBeforeMiss->words == randomAfterMiss->words,
                          "A744 mismatch skips both ComputerFunc calls and consumes no Game-local RNG");
        }();
}

bool testNativeBaseSolPowUsesOwnedCoalitionAndSallyArmy() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 1;
    map.bases[0].ownerStateIndex = 0;
    map.bases[1].baseTypeIndex = 1;
    map.bases[1].ownerStateIndex = 0;
    map.bases[2].baseTypeIndex = 1;
    map.bases[2].ownerStateIndex = 1;
    engine::GameEngineRuntime runtime(
        std::move(map), game::kNativeArmyDataRecordCount);

    constexpr std::array<std::int32_t, game::kStateCount> teams{{7, 7, 8, 7}};
    for (std::size_t state = 0; state < teams.size(); ++state) {
        if (!runtime.mapRuntime().stateDataRuntime().setTeamIndex(
                static_cast<std::int32_t>(state), teams[state])) {
            return false;
        }
    }
    if (!runtime.mapRuntime().setBaseSoldierSlot(0, 0, 10) ||
        !runtime.mapRuntime().setBaseSoldierSlot(0, 1, 5) ||
        !runtime.mapRuntime().setBaseSoldierSlot(0, 2, 7) ||
        !runtime.mapRuntime().setBaseSoldierSlot(0, 3, 9) ||
        !runtime.mapRuntime().setBattleAttackerStateIndex(0, -1)) {
        return false;
    }

    runtime.state().enteredStateMaskA7EC = 0x03u;
    runtime.state().activeStateIndexA7E8 = 3;
    runtime.sallyModeRuntimeState().restoreRawFields(
        {-1, static_cast<std::uint8_t>(0), 3, -1, -1});

    const auto ownerCoalition = runtime.getNativeBaseSolPow(
        0, 0, battle::NativeBattleSlice::armv7);
    if (!expect(static_cast<bool>(ownerCoalition)
                    && ownerCoalition.initialSoldierCount == 10
                    && ownerCoalition.initialPower == 13
                    && ownerCoalition.value == 19,
                "GetBaseSolPow starts with owner GetSolPow(10)=13 and adds only entered same-team state1 GetSolPow(5)=6")) {
        return false;
    }

    if (!runtime.mapRuntime().setBattleAttackerStateIndex(0, 1)) return false;
    const auto underAttack = runtime.getNativeBaseSolPow(
        0, 0, battle::NativeBattleSlice::armv7);
    if (!expect(static_cast<bool>(underAttack)
                    && underAttack.attackerPower == 28
                    && underAttack.value == -9,
                "attacker coalition uses direct IsUnion partners even when state3 is not in the entered mask")) {
        return false;
    }

    if (!runtime.mapRuntime().setBattleAttackerStateIndex(0, -1)) return false;
    game::NativeArmyDataSnapshot armies = emptyNativeArmySnapshot();
    armies[2][0] = 0;
    armies[2][2] = 7;
    if (!runtime.mapRuntime().restoreNativeArmyDataSnapshot(armies)) return false;

    runtime.state().enteredStateMaskA7EC = 0x01u;
    runtime.state().activeStateIndexA7E8 = 0;
    runtime.sallyModeRuntimeState().restoreRawFields(
        {0, static_cast<std::uint8_t>(1), 0, 2, -1});
    const auto sally = runtime.getNativeBaseSolPow(
        0, 0, battle::NativeBattleSlice::armv6);
    if (!expect(static_cast<bool>(sally)
                    && sally.sallyArmyIncluded
                    && sally.initialSoldierCount == 17
                    && sally.value == 22,
                "GetBaseSoldier includes the active Sally provisional ARMY_DATA +0x08 count before GetSolPow")) {
        return false;
    }

    const auto missingMask = game::getNativeBaseSolPow(
        runtime.mapRuntime(), runtime.sallyModeRuntimeState(),
        std::nullopt, runtime.state().activeStateIndexA7E8,
        0, 0, battle::NativeBattleSlice::armv7);
    return expect(!static_cast<bool>(missingMask)
                    && missingMask.status ==
                        game::NativeBaseSolPowStatus::missing_entered_state_mask,
                  "GetBaseSolPow refuses to invent Game +0xA7EC when its coalition loop needs it");
}

bool testNativeItemDropUsesGameRandomGuardThresholdsAndRawInventory() {
    using Inventory = game::StateDataItemInventorySnapshot;
    const auto emptyInventories = [] {
        Inventory inventories{};
        for (auto& state : inventories) state.fill(-1);
        return inventories;
    };
    const auto install = [](
        engine::GameEngineRuntime& runtime,
        std::int32_t attacker,
        const std::array<std::uint8_t, 3>& thresholds,
        const std::array<std::int32_t, 3>& codes,
        const Inventory& inventories,
        std::uint32_t guard = 0u) {
        const auto baseStatus = runtime.mapRuntime().restoreNativeBaseDataSnapshot(
            makeNativeItemDropBaseDataSnapshot(attacker, thresholds, codes, guard));
        const auto stateStatus = runtime.mapRuntime().restoreNativeStateDataSnapshot(
            makeNativeItemDropStateDataSnapshot(inventories));
        return baseStatus == game::NativeBaseDataSnapshotStatus::success
            && stateStatus == game::NativeStateDataSnapshotStatus::success;
    };

    const std::array<std::int32_t, 3> codes{{17, 27, 37}};

    // MT seed 5489 produces native Random(255) values 230, 6, 90, 146...
    // The first tier with threshold > roll wins and stops further draws.
    engine::GameEngineRuntime tier0(game::MapState{}, 0);
    tier0.state().activeStateIndexA7E8 = 0;
    tier0.state().dialogExceptionValue = 5;
    if (!expect(install(tier0, 0, {{231, 7, 91}}, codes, emptyInventories())
                    ,
                "ItemDrop imports the complete native base and state tables")) {
        return false;
    }
    tier0.seedGameLocalRandom(5489u);
    const auto first = tier0.runNativeItemDrop(7);
    game::CompleteNativeBaseDataSnapshot writtenBases{};
    game::NativeStateDataSnapshot writtenStates{};
    if (!expect(static_cast<bool>(first)
                    && first.status == engine::NativeItemDropStatus::success
                    && first.rewardTier == 0
                    && first.rewardCode == 17
                    && first.randomRollCount == 1
                    && first.randomRolls[0] == 230
                    && first.inventorySlot == 0
                    && first.baseDropGuardSet
                    && first.activeOwnerPresentationRequested
                    && first.requestedSoundEffect == std::optional<std::int32_t>{6}
                    && first.requestedDialogMode == std::optional<std::int32_t>{3}
                    && first.requestedItemGetStyle == std::optional<std::int32_t>{4}
                    && first.requestedGameA880 == std::optional<std::int32_t>{0}
                    && first.requestedGameA884 == std::optional<std::int32_t>{17}
                    && first.requestedSendStateData
                    && tier0.mapRuntime().copyNativeBaseDataSnapshot(writtenBases)
                    && tier0.mapRuntime().copyNativeStateDataSnapshot(writtenStates)
                    && (game::base_data_native_snapshot_detail::readUInt32LE(
                            writtenBases[7],
                            game::base_data_native_snapshot_detail::kItemDropGuardOffset) & 1u) != 0u
                    && game::state_data_native_snapshot_detail::readInt32LE(
                            writtenStates[0],
                            game::state_data_native_snapshot_detail::kItemInventorySlotsOffset) == 17,
                "tier0 uses one Random(255), sets only guard bit0, stores the item and returns native active-owner UI requests")) {
        return false;
    }

    engine::GameEngineRuntime tier1(game::MapState{}, 0);
    if (!expect(install(tier1, 0, {{0, 7, 91}}, codes, emptyInventories()),
                "tier1 fixture imports native snapshots")) {
        return false;
    }
    tier1.seedGameLocalRandom(5489u);
    const auto second = tier1.runNativeItemDrop(7);
    if (!expect(static_cast<bool>(second)
                    && second.rewardTier == 1
                    && second.rewardCode == 27
                    && second.randomRollCount == 2
                    && second.randomRolls[0] == 230
                    && second.randomRolls[1] == 6,
                "tier1 is selected only after the first threshold fails and the second strictly exceeds its roll")) {
        return false;
    }

    engine::GameEngineRuntime tier2(game::MapState{}, 0);
    if (!expect(install(tier2, 0, {{0, 0, 91}}, codes, emptyInventories()),
                "tier2 fixture imports native snapshots")) {
        return false;
    }
    tier2.seedGameLocalRandom(5489u);
    const auto third = tier2.runNativeItemDrop(7);
    if (!expect(static_cast<bool>(third)
                    && third.rewardTier == 2
                    && third.rewardCode == 37
                    && third.randomRollCount == 3
                    && third.randomRolls[2] == 90,
                "tier2 is selected only after two failed checks and the third threshold exceeds roll90")) {
        return false;
    }

    engine::GameEngineRuntime none(game::MapState{}, 0);
    if (!expect(install(none, 0, {{0, 0, 0}}, codes, emptyInventories()),
                "no-drop fixture imports native snapshots")) {
        return false;
    }
    none.seedGameLocalRandom(5489u);
    const auto noDrop = none.runNativeItemDrop(7);
    const auto nextRoll = none.gameLocalRandomValue(255);
    if (!expect(static_cast<bool>(noDrop)
                    && noDrop.status == engine::NativeItemDropStatus::no_reward
                    && noDrop.randomRollCount == 3
                    && !noDrop.baseDropGuardSet
                    && nextRoll == std::optional<std::int32_t>{146},
                "three failed thresholds consume three Game-local outputs but do not set the one-shot guard")) {
        return false;
    }

    engine::GameEngineRuntime already(game::MapState{}, 0);
    if (!expect(install(already, 0, {{255, 0, 0}}, codes,
                        emptyInventories(), 0xA5u),
                "already-processed fixture imports pre-existing guard bits")) {
        return false;
    }
    already.seedGameLocalRandom(5489u);
    const auto beforeAlready = already.copyGameLocalRandomSnapshot();
    const auto guarded = already.runNativeItemDrop(7);
    battle::NativeMt19937 expectedAfterGuard{0u};
    if (!beforeAlready.has_value() ||
        !expectedAfterGuard.restore(*beforeAlready)) {
        return expect(false, "guarded ItemDrop captures the Game-local MT state");
    }
    const auto expectedNextAfterGuard =
        battle::nativeRandomValue(expectedAfterGuard, 255);
    const auto actualNextAfterGuard = already.gameLocalRandomValue(255);
    if (!expect(guarded.status == engine::NativeItemDropStatus::already_processed
                    && guarded.baseDropGuardSet
                    && guarded.randomRollCount == 0
                    && actualNextAfterGuard == expectedNextAfterGuard,
                "an existing BASE_DATA +0x2C bit0 returns without consuming Game RNG or altering other guard bits")) {
        return false;
    }

    Inventory fullInventories{};
    for (auto& state : fullInventories) {
        for (std::size_t slot = 0; slot < game::kItemInventorySlotCount; ++slot) {
            state[slot] = static_cast<std::int32_t>(40u + slot);
        }
    }
    engine::GameEngineRuntime full(game::MapState{}, 0);
    full.state().activeStateIndexA7E8 = 0;
    if (!expect(install(full, 0, {{231, 0, 0}}, codes, fullInventories),
                "full-inventory fixture imports all five native item words")) {
        return false;
    }
    if (!expect(full.mapRuntime().stateDataRuntime().setProcessPassEffectCounter(
                    0, 0u, 0x13572468),
                "full-inventory fixture seeds the adjacent STATE_DATA +0x3C word")) {
        return false;
    }
    full.seedGameLocalRandom(5489u);
    const auto fullResult = full.runNativeItemDrop(7);
    game::NativeStateDataSnapshot fullRaw{};
    if (!expect(static_cast<bool>(fullResult)
                    && fullResult.inventoryFull
                    && fullResult.inventorySlot == 5
                    && !fullResult.overflowEffectCounterWordWritten
                    && fullResult.requestedGameA880 == std::optional<std::int32_t>{1}
                    && fullResult.requestedGameA884 == std::optional<std::int32_t>{17}
                    && full.mapRuntime().copyNativeStateDataSnapshot(fullRaw)
                    && game::state_data_native_snapshot_detail::readInt32LE(
                            fullRaw[0], 0x3Cu) == 0x13572468
                    && game::state_data_native_snapshot_detail::readInt32LE(
                            fullRaw[0], game::state_data_native_snapshot_detail::kItemInventorySlotsOffset) == 40,
                "native slot5 sentinel requests the full-inventory ItemGet path but skips the adjacent STATE_DATA +0x3C store")) {
        return false;
    }

    Inventory nonActiveInventory = emptyInventories();
    engine::GameEngineRuntime remoteOwner(game::MapState{}, 0);
    remoteOwner.state().activeStateIndexA7E8 = 0;
    if (!expect(install(remoteOwner, 1, {{231, 0, 0}}, codes, nonActiveInventory),
                "non-active attacker inventory fixture imports native snapshots")) {
        return false;
    }
    remoteOwner.seedGameLocalRandom(5489u);
    const auto remote = remoteOwner.runNativeItemDrop(7);
    if (!expect(static_cast<bool>(remote)
                    && remote.inventoryStateIndex == 1
                    && !remote.activeOwnerPresentationRequested
                    && !remote.requestedSoundEffect.has_value()
                    && !remote.requestedDialogMode.has_value(),
                "a non-active attacker receives the raw inventory item without local-owner sound or ItemGet presentation")) {
        return false;
    }

    engine::GameEngineRuntime missing(game::MapState{}, 0);
    if (!expect(missing.mapRuntime().restoreNativeBaseDataSnapshot(
                    makeNativeItemDropBaseDataSnapshot(
                        0, {{231, 0, 0}}, codes)) ==
                    game::NativeBaseDataSnapshotStatus::success,
                "missing-state fixture still imports BASE_DATA")) {
        return false;
    }
    missing.seedGameLocalRandom(5489u);
    const auto beforeMissing = missing.copyGameLocalRandomSnapshot();
    const auto unavailable = missing.runNativeItemDrop(7);
    const auto afterMissing = missing.copyGameLocalRandomSnapshot();
    const bool randomUnchanged =
        beforeMissing.has_value() && afterMissing.has_value() &&
        beforeMissing->words == afterMissing->words &&
        beforeMissing->index == afterMissing->index;
    return expect(unavailable.status ==
                      engine::NativeItemDropStatus::native_state_data_unavailable
                    && unavailable.randomRollCount == 0
                    && randomUnchanged,
                  "ItemDrop preflights the complete native inventory before consuming random values");
}





bool testNativeIsTeleportDestinationPredicates() {
    using namespace game::base_data_native_snapshot_detail;

    auto bases = makeComputerInroadBaseDataSnapshot();
    // Friendly base0 is intentionally marked as under attack. IsTeleport
    // accepts the friendly branch before inspecting +0x1C.
    writeInt32LE(bases[0], kBattleAttackerStateOffset, 2);
    // Base1 is neutral and initially has no attacker marker.
    writeInt32LE(bases[1], kBattleAttackerStateOffset, -1);
    // Base2 is enemy-owned, but its battle marker is clear.
    writeSignedByte(bases[2], kTypeIndexOffset, 1);
    writeSignedByte(bases[2], kOwnerStateIndexOffset, 1);
    writeInt32LE(bases[2], kBattleAttackerStateOffset, -1);

    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) ==
                    game::NativeBaseDataSnapshotStatus::success,
                "IsTeleport fixture imports friendly, neutral and enemy destination records")) {
        return false;
    }
    const auto friendly = game::nativeIsTeleport(
        runtime.mapRuntime(), 0, 3, 0);
    const auto neutral = game::nativeIsTeleport(
        runtime.mapRuntime(), 0, 0, 1);
    const auto enemy = game::nativeIsTeleport(
        runtime.mapRuntime(), 0, 0, 2);
    if (!expect(static_cast<bool>(friendly)
                    && friendly.destinationOwnerStateIndex == 0
                    && friendly.destinationBattleAttackerStateIndex ==
                        std::optional<std::int32_t>{2}
                    && static_cast<bool>(neutral)
                    && neutral.destinationOwnerStateIndex == -1
                    && !static_cast<bool>(enemy),
                "friendly destination bypasses +0x1C marker, neutral destination requires -1 marker, enemy destination is rejected")) {
        return false;
    }

    auto blockedNeutral = bases;
    writeInt32LE(blockedNeutral[1], kBattleAttackerStateOffset, 1);
    if (runtime.mapRuntime().restoreNativeBaseDataSnapshot(blockedNeutral) !=
            game::NativeBaseDataSnapshotStatus::success) {
        return false;
    }
    const auto neutralUnderAttack = game::nativeIsTeleport(
        runtime.mapRuntime(), 0, 0, 1);
    if (!expect(!static_cast<bool>(neutralUnderAttack)
                    && neutralUnderAttack.status ==
                        game::NativeIsTeleportStatus::unavailable,
                "neutral destination with non--1 BASE_DATA +0x1C marker is rejected")) {
        return false;
    }

    const auto sameBase = game::nativeIsTeleport(
        runtime.mapRuntime(), 0, 0, 0);
    const auto emptyDestination = game::nativeIsTeleport(
        runtime.mapRuntime(), 0, 0, 3);
    const auto emptySameBase = game::nativeIsTeleport(
        runtime.mapRuntime(), 0, 3, 3);
    const auto invalidState = game::nativeIsTeleport(
        runtime.mapRuntime(), 4, 0, 1);
    if (!expect(sameBase.status ==
                    game::NativeIsTeleportStatus::same_source_and_destination
                    && emptyDestination.status ==
                    game::NativeIsTeleportStatus::destination_unoccupied
                    && emptySameBase.status ==
                    game::NativeIsTeleportStatus::destination_unoccupied
                    && invalidState.status ==
                    game::NativeIsTeleportStatus::invalid_state_index,
                "IsTeleport first requires an occupied destination, then rejects same base and invalid state")) {
        return false;
    }

    engine::GameEngineRuntime missing(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    const auto unknown = game::nativeIsTeleport(
        missing.mapRuntime(), 0, 0, 1);
    return expect(unknown.status ==
            game::NativeIsTeleportStatus::base_data_unavailable,
        "IsTeleport refuses to infer destination occupancy or battle marker without a complete native BASE_DATA snapshot");
}

bool testNativeIsItemUseAvailabilityPredicates() {
    using namespace game::base_data_native_snapshot_detail;
    using namespace game::state_data_native_snapshot_detail;

    const auto configure = [](
        engine::GameEngineRuntime& runtime,
        bool importBase = true) {
        auto bases = makeComputerInroadBaseDataSnapshot();
        auto states = makeComputerInroadStateDataSnapshot();
        // Keep the native Bomb target explicitly unused.
        for (std::size_t state = 0; state < game::kStateCount; ++state) {
            writeInt32LE(states[state], kBombTargetBaseIndexOffset, -1);
            writeInt32LE(states[state], kFieldHqBaseIndexOffset, -1);
            writeInt32LE(states[state], kMainHeadBaseIndexOffset, -1);
        }
        // Base1 is a second owned base for state0; base2 belongs to state1.
        writeSignedByte(bases[1], kOwnerStateIndexOffset, 0);
        writeInt32LE(bases[1], kSoldierCountsOffset, 2);
        writeSignedByte(bases[2], kTypeIndexOffset, 1);
        writeSignedByte(bases[2], kOwnerStateIndexOffset, 1);
        writeInt32LE(bases[2], kSoldierCountsOffset, 2);
        writeInt32LE(bases[2], kDispatchPoolOffset + 1u * 4u, 2);
        if (runtime.mapRuntime().restoreNativeStateDataSnapshot(states) !=
            game::NativeStateDataSnapshotStatus::success) return false;
        if (importBase &&
            runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) !=
            game::NativeBaseDataSnapshotStatus::success) return false;
        runtime.state().activeStateIndexA7E8 = 1;
        return true;
    };

    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(configure(runtime),
        "IsItemUse fixture imports native BASE_DATA and STATE_DATA")) return false;
    const auto& map = runtime.mapRuntime();
    const auto avail = [&](std::int32_t item, std::int32_t state,
                           std::int32_t base) {
        return game::nativeIsItemUse(
            map, item, state, base, runtime.state().activeStateIndexA7E8);
    };

    for (std::int32_t item = 0; item <= 4; ++item) {
        if (!expect(static_cast<bool>(avail(item, 0, -1)),
            "categories0..4 are unconditionally available in IsItemUse")) {
            return false;
        }
    }
    if (!expect(static_cast<bool>(avail(15, 0, 0))
                && !static_cast<bool>(avail(15, 0, 2))
                && static_cast<bool>(avail(19, 0, 1)),
        "Shield requires an occupied own base while Draft uses the same ownership gate")) {
        return false;
    }

    auto bomb = avail(7, 0, 2);
    if (!expect(static_cast<bool>(bomb),
        "Bomb is available on an occupied enemy base when no target is pending and owner is not union")) {
        return false;
    }
    auto states = makeComputerInroadStateDataSnapshot();
    writeInt32LE(states[0], kBombTargetBaseIndexOffset, 2);
    if (runtime.mapRuntime().restoreNativeStateDataSnapshot(states) !=
        game::NativeStateDataSnapshotStatus::success) return false;
    if (!expect(!static_cast<bool>(game::nativeIsItemUse(
            runtime.mapRuntime(), 7, 0, 2,
            runtime.state().activeStateIndexA7E8)),
        "Bomb is unavailable while STATE_DATA +0x08 already names a Bomb target")) {
        return false;
    }

    states = makeComputerInroadStateDataSnapshot();
    writeInt32LE(states[0], kBombTargetBaseIndexOffset, -1);
    writeInt32LE(states[0], kTeamIndexOffset, 3);
    writeInt32LE(states[1], kTeamIndexOffset, 3);
    if (runtime.mapRuntime().restoreNativeStateDataSnapshot(states) !=
        game::NativeStateDataSnapshotStatus::success) return false;
    if (!expect(!static_cast<bool>(game::nativeIsItemUse(
            runtime.mapRuntime(), 7, 0, 2,
            runtime.state().activeStateIndexA7E8)),
        "Bomb is unavailable against a union owner even when ownership differs")) {
        return false;
    }

    states = makeComputerInroadStateDataSnapshot();
    writeInt32LE(states[0], kMainHeadBaseIndexOffset, 0);
    if (runtime.mapRuntime().restoreNativeStateDataSnapshot(states) !=
        game::NativeStateDataSnapshotStatus::success) return false;
    if (!expect(static_cast<bool>(game::nativeIsItemUse(
            runtime.mapRuntime(), 18, 0, 1,
            runtime.state().activeStateIndexA7E8))
            && !static_cast<bool>(game::nativeIsItemUse(
                runtime.mapRuntime(), 18, 0, 0,
                runtime.state().activeStateIndexA7E8)),
        "Field HQ requires unused target and an own base different from primary head")) {
        return false;
    }
    states = makeComputerInroadStateDataSnapshot();
    writeInt32LE(states[0], kFieldHqBaseIndexOffset, 1);
    if (runtime.mapRuntime().restoreNativeStateDataSnapshot(states) !=
        game::NativeStateDataSnapshotStatus::success) return false;
    if (!expect(!static_cast<bool>(game::nativeIsItemUse(
            runtime.mapRuntime(), 18, 0, 1,
            runtime.state().activeStateIndexA7E8)),
        "Field HQ is unavailable when STATE_DATA +0x10 already has a target")) {
        return false;
    }

    if (!expect(static_cast<bool>(game::nativeIsItemUse(
            runtime.mapRuntime(), 26, 0, 0,
            runtime.state().activeStateIndexA7E8))
            && !static_cast<bool>(game::nativeIsItemUse(
                runtime.mapRuntime(), 26, 0, 2,
                runtime.state().activeStateIndexA7E8)),
        "non-active Teleporter requires the selected own base and soldier count >1")) {
        return false;
    }
    if (!expect(static_cast<bool>(game::nativeIsItemUse(
            runtime.mapRuntime(), 26, 1, 0,
            runtime.state().activeStateIndexA7E8)),
        "active Teleporter scans the full BASE_DATA table for an own dispatch pool >1")) {
        return false;
    }

    engine::GameEngineRuntime missing(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(configure(missing, false),
        "missing-snapshot fixture restores STATE_DATA but leaves BASE_DATA unknown")) {
        return false;
    }
    const auto activeUnknown = game::nativeIsItemUse(
        missing.mapRuntime(), 26, 1, 0,
        missing.state().activeStateIndexA7E8);
    return expect(activeUnknown.status ==
            game::NativeIsItemUseStatus::base_data_unavailable,
        "active Teleporter does not mistake default dispatch-pool zeros for a complete native BASE_DATA scan");
}

bool testNativeFreeMapItemWeightTableIs12By30AndBoundsChecked() {
    using namespace game::native_free_map_item_detail;

    if (!expect(kNativeItemWeights.size() == 12
                    && kNativeItemWeights[0].size() == 30,
                "SetFreeItem owns twelve General rows with thirty item candidates each")) {
        return false;
    }

    return expect(itemWeight(0, 0) == std::optional<std::int32_t>{10}
                      && itemWeight(0, 4) == std::optional<std::int32_t>{0}
                      && itemWeight(1, 0) == std::optional<std::int32_t>{20}
                      && itemWeight(3, 19) == std::optional<std::int32_t>{10}
                      && itemWeight(11, 11) == std::optional<std::int32_t>{5},
                  "native ARMv6/ARMv7 SetFreeItem weight rows expose their exact item weights")
        && expect(totalWeight(0) == std::optional<std::int32_t>{75}
                      && totalWeight(1) == std::optional<std::int32_t>{76},
                  "native Free Map row totals match the confirmed 12x30 weight table")
        && expect(!itemWeight(-1, 0).has_value()
                      && !itemWeight(12, 0).has_value()
                      && !itemWeight(0, -1).has_value()
                      && !itemWeight(0, 30).has_value()
                      && !totalWeight(12).has_value(),
                  "Free Map item weight access rejects General and item indices outside native table bounds");
}

bool testNativeFreeMapItemInventoryUsesWeightedSelectionWithoutReplacement() {
    std::array<std::optional<std::int32_t>, game::kStateCount> generals{{
        0, 1, std::nullopt, std::nullopt
    }};
    std::vector<std::int32_t> randomBounds;
    const auto generated = game::generateNativeFreeMapItemInventory(
        generals, 0x03u, 3,
        [&randomBounds](std::int32_t bound) -> std::optional<std::int32_t> {
            randomBounds.push_back(bound);
            return 0;
        });
    if (!expect(static_cast<bool>(generated),
                "native SetFreeItem succeeds with two entered states and valid General rows")) {
        return false;
    }

    const game::StateDataItemInventorySnapshot expected{{
        {{0, 1, 2, -1, -1}},
        {{0, 1, 2, -1, -1}},
        {{-1, -1, -1, -1, -1}},
        {{-1, -1, -1, -1, -1}}
    }};
    return expect(generated.inventory == expected,
                  "weighted picks write raw candidate IDs into the first slots and leave other slots at -1")
        && expect(randomBounds == std::vector<std::int32_t>{75, 65, 55, 76, 56, 51},
                  "each pass calls Game::Random with the residual sum after previously selected weights are zeroed")
        && expect(generated.randomDrawCounts ==
                      std::array<std::int32_t, game::kStateCount>{{3, 3, 0, 0}}
                      && generated.totalRandomDrawCount == 6
                      && generated.totalItemsGenerated == 6,
                  "only entered states consume exactly the configured number of weighted draws")
        && expect(generated.inventory[0][0] != generated.inventory[0][1]
                      && generated.inventory[0][1] != generated.inventory[0][2]
                      && generated.inventory[1][0] != generated.inventory[1][1]
                      && generated.inventory[1][1] != generated.inventory[1][2],
                  "zeroing selected residual weights prevents duplicate inventory item IDs")
        && expect(game::nativeDefaultFreeMapInitialItemCount(11u) == 0
                      && game::nativeDefaultFreeMapInitialItemCount(18u) == 3
                      && game::nativeDefaultFreeMapInitialItemCount(31u) == 0
                      && game::nativeDefaultFreeMapInitialItemCount(32u) == 2,
                  "fresh Free Map defaults include TeamConfig overrides for maps 11, 18 and 31");
}

bool testNativeFreeMapSetFreeItemUsesOwnedGameRandomAndPartialInventory() {
    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    runtime.seedGameLocalRandom(0x12345678u);
    runtime.state().enteredStateMaskA7EC = 0x01u;
    runtime.state().freeMapInitialItemCountA82C = 2;
    if (!expect(runtime.mapRuntime().stateDataRuntime().setGeneralIndex(0, 0),
                "SetFreeItem fixture supplies the player's General ID through the typed STATE_DATA owner")) {
        return false;
    }

    battle::NativeMt19937 expectedRandom{0x12345678u};
    const std::int32_t expectedFirstRoll =
        battle::nativeRandomValue(expectedRandom, 75);
    const auto firstItem = [&]() {
        std::int32_t cumulative = 0;
        for (std::int32_t item = 0; item < 30; ++item) {
            cumulative += *game::native_free_map_item_detail::itemWeight(0, item);
            if (expectedFirstRoll < cumulative) return item;
        }
        return -1;
    }();
    if (firstItem < 0) return false;
    const auto selectedWeight =
        game::native_free_map_item_detail::itemWeight(0, firstItem);
    if (!selectedWeight.has_value()) return false;
    const std::int32_t expectedSecondRoll = battle::nativeRandomValue(
        expectedRandom, 75 - *selectedWeight);

    const auto generated = runtime.runNativeFreeMapSetFreeItemPass();
    const auto inventory =
        runtime.mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
    const auto actualRandom = runtime.copyGameLocalRandomSnapshot();
    const auto expectedRandomSnapshot = expectedRandom.snapshot();
    game::NativeStateDataSnapshot noRawStateData{};
    return expect(static_cast<bool>(generated)
                      && generated.randomDrawCounts[0] == 2
                      && generated.randomRolls[0][0] == expectedFirstRoll
                      && generated.randomRolls[0][1] == expectedSecondRoll,
                  "Game::SetFreeItem uses Common::Random(total residual weight) for each selected slot")
        && expect(inventory.has_value()
                      && (*inventory)[0][0] == firstItem
                      && (*inventory)[0][1] >= 0
                      && (*inventory)[0][1] != firstItem
                      && (*inventory)[0][2] == -1
                      && (*inventory)[1] ==
                          game::StateDataItemInventorySlots{{-1, -1, -1, -1, -1}},
                  "the generated five-slot inventory is available even without a fabricated full STATE_DATA record")
        && expect(!runtime.mapRuntime().copyNativeStateDataSnapshot(noRawStateData),
                  "partial SetFreeItem ownership does not claim that the full raw 0xAC STATE_DATA image exists")
        && expect(actualRandom.has_value()
                      && actualRandom->words == expectedRandomSnapshot.words
                      && actualRandom->index == expectedRandomSnapshot.index,
                  "the weighted generation advances exactly the two expected Game-local MT draws");
}

bool testNativeOrdinaryItemUseCategoriesUpdateCountersAndDurations() {
    game::MapRouteRuntime noArmyRuntime(game::MapState{}, 0);
    const auto speedWithoutArmy =
        game::applyNativeOrdinaryItemUse(noArmyRuntime, 0, 0);
    if (!expect(speedWithoutArmy.status ==
                    game::NativeOrdinaryItemUseStatus::army_data_unavailable
                    && noArmyRuntime.stateDataRuntime().itemUseCounter(0, 0) ==
                        std::optional<std::int32_t>{13}
                    && noArmyRuntime.stateDataRuntime().processPassEffectCounter(0, 0) ==
                        std::optional<std::int32_t>{0},
                "Speed-up fails closed without the complete native ARMY_DATA owner and commits no timer/counter")) {
        return false;
    }

    game::MapRouteRuntime speedRuntime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!speedRuntime.restoreNativeArmyDataSnapshot(emptyNativeArmySnapshot())) {
        return false;
    }
    const auto speed = game::applyNativeOrdinaryItemUse(speedRuntime, 0, 0);
    if (!expect(static_cast<bool>(speed)
                    && speed.itemCategory == 0
                    && speed.itemTier == 0
                    && speed.effectTimerAfter == 600
                    && speed.speedUpdatedArmyCount == 0,
                "Speed-up updates its native timer and scans the complete army table without touching inactive armies")) {
        return false;
    }

    game::NativeStateDataSnapshot raw{};
    using namespace game::state_data_native_snapshot_detail;
    writeInt32LE(raw[0], kItemUseCountersOffset + 4u * sizeof(std::int32_t), 27);
    game::StateDataRuntime imported;
    if (!imported.restoreNativeRecordSnapshot(raw) ||
        imported.itemUseCounter(0, 4) != std::optional<std::int32_t>{27}) {
        return false;
    }

    game::MapRouteRuntime runtime(game::MapState{}, 0);
    if (!expect(runtime.stateDataRuntime().itemUseCounter(0, 0) ==
                    std::optional<std::int32_t>{13},
                "native STATE_DATA construction seeds all ten per-category item-use counters to 13")) {
        return false;
    }
    const auto firstBattle =
        game::applyNativeOrdinaryItemUse(runtime, 0, 21);
    if (!expect(static_cast<bool>(firstBattle)
                    && firstBattle.itemCategory == 1
                    && firstBattle.itemTier == 2
                    && firstBattle.timerAdded == 1200
                    && firstBattle.effectTimerAfter == 1200,
                "tier-2 Battle adds 1200 native update-count units to STATE_DATA +0x3D")) {
        return false;
    }
    const auto secondBattle =
        game::applyNativeOrdinaryItemUse(runtime, 0, 11);
    const auto offense =
        game::applyNativeOrdinaryItemUse(runtime, 0, 12);
    const auto defense =
        game::applyNativeOrdinaryItemUse(runtime, 0, 23);
    return expect(static_cast<bool>(secondBattle)
                      && secondBattle.effectTimerBefore == 1200
                      && secondBattle.effectTimerAfter == 1800
                      && secondBattle.itemUseCounterBefore == 14
                      && secondBattle.itemUseCounterAfter == 15,
                  "ordinary item reuse increments its native per-category counter and caps the duration at 1800")
        && expect(static_cast<bool>(offense)
                      && offense.itemCategory == 2
                      && offense.effectTimerAfter == 900
                      && offense.itemUseCounterAfter == 14,
                  "Offense updates only STATE_DATA +0x44 and its +0x8C usage count")
        && expect(static_cast<bool>(defense)
                      && defense.itemCategory == 3
                      && defense.effectTimerAfter == 1200
                      && defense.itemUseCounterAfter == 14,
                  "Defense updates only its native timer and category-use counter")
        && expect(!game::applyNativeOrdinaryItemUse(runtime, 0, 14)
                           && game::applyNativeOrdinaryItemUse(runtime, 0, 14).status ==
                               game::NativeOrdinaryItemUseStatus::unsupported_category,
                  "Hold/category4 remains outside the connected ordinary-item dispatcher")
        && expect(runtime.stateDataRuntime().itemUseCounter(0, 1) ==
                      std::optional<std::int32_t>{15}
                      && runtime.stateDataRuntime().processPassEffectCounter(0, 1) ==
                      std::optional<std::int32_t>{1800},
                  "the portable STATE_DATA owner retains the native usage count and capped duration")
        && expect(imported.itemUseCounter(0, 4) ==
                      std::optional<std::int32_t>{27},
                  "a complete raw STATE_DATA import hydrates the native +0x84 item-use counter block");
}

bool testGameEngineItemUsedCompletesOnPass31AndConsumesRawSlot() {
    game::MapState map{};
    map.bases[7].baseTypeIndex = 1;
    map.bases[7].ownerStateIndex = 0;
    engine::GameEngineRuntime runtime(std::move(map), 0);
    auto inventory = game::StateDataItemInventorySnapshot{};
    for (auto& row : inventory) row.fill(-1);
    inventory[0][2] = 11; // Battle, tier 1.
    inventory[0][3] = 5;  // Shield, tier 0.
    inventory[0][4] = 14; // Hold, intentionally not connected in the UI yet.
    if (!runtime.mapRuntime().stateDataRuntime().setGeneralIndex(0, 0) ||
        !runtime.mapRuntime().stateDataRuntime().setItemInventorySnapshot(inventory)) {
        return false;
    }
    runtime.state().activeStateIndexA7E8 = 0;
    runtime.state().enteredStateMaskA7EC = 0x01u;
    if (runtime.setProcessSelector(9) !=
        engine::ProcessSelectorStatus::success) {
        return false;
    }
    runtime.sallyModeRuntimeState().restoreRawFields({
        0, static_cast<std::uint8_t>(0), 0, -1, -1
    });
    script::ScriptEventRuntimeSnapshot scriptSnapshot{};
    runtime.restoreNativeScriptEventSnapshot(scriptSnapshot);

    const auto unsupported = runtime.beginNativeItemUse(0, 4, -1);
    if (!expect(unsupported.status ==
                    engine::NativeItemUseBeginStatus::team_data_unavailable
                    && runtime.state().processSelector == 9,
                "Hold remains unavailable without native four-state team IDs and does not enter process13")) {
        return false;
    }
    const auto begin = runtime.beginNativeItemUse(0, 2, -1);
    if (!expect(static_cast<bool>(begin)
                    && begin.itemId == 11
                    && begin.itemCategory == 1
                    && begin.generalId == 0
                    && runtime.state().processSelector == 13,
                "active player's selected raw inventory slot enters native process 13")) {
        return false;
    }

    const script::ScriptEventPredicateHost& noEventHost = []() -> const script::ScriptEventPredicateHost& {
        class EmptyEventHost final : public script::ScriptEventPredicateHost {
        public:
            std::optional<bool> isEventAppearing(
                std::size_t,
                const script::ScriptEventDescriptorState&) const override {
                return std::nullopt;
            }
            std::optional<bool> checkOtherEventPredicate(
                std::size_t,
                const script::ScriptEventDescriptorState&,
                const script::ScriptEventCheckRequest&) const override {
                return std::nullopt;
            }
        };
        static EmptyEventHost host;
        return host;
    }();

    for (int passIndex = 0; passIndex < 30; ++passIndex) {
        const auto pass = runtime.advanceNativeItemUsedPass(noEventHost);
        if (!expect(pass.status == engine::NativeItemUsedPassStatus::presenting
                        && pass.updatePassCount == passIndex + 1,
                    "ItemUsed remains in its presentation stage through update pass 30")) {
            return false;
        }
    }
    const auto beforeCompletion =
        runtime.mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
    if (!expect(beforeCompletion.has_value()
                    && (*beforeCompletion)[0][2] == 11
                    && (*beforeCompletion)[0][3] == 5
                    && runtime.state().processSelector == 13,
                "the raw item slot and process 13 remain unchanged before the strict >30 completion gate")) {
        return false;
    }

    const auto completed = runtime.advanceNativeItemUsedPass(noEventHost);
    auto after = runtime.mapRuntime().stateDataRuntime()
        .copyItemInventorySnapshot();
    if (!expect(completed.status ==
                    engine::NativeItemUsedPassStatus::completed
                    && completed.updatePassCount == 31
                    && completed.eventCheck.has_value()
                    && completed.eventCheck->status ==
                        script::ScriptEventCheckStatus::not_found,
                "the 31st update pass runs EventCheck(4,0,itemID,0) and completes the ItemUsed stage")
        || !expect(after.has_value() && (*after)[0][2] == -1
                       && (*after)[0][3] == 5,
                   "Battle consumes only its original raw slot; Shield remains in its own slot")
        || !expect(runtime.mapRuntime().stateDataRuntime().itemUseCounter(0, 1) ==
                       std::optional<std::int32_t>{14}
                       && runtime.mapRuntime().stateDataRuntime()
                              .processPassEffectCounter(0, 1) ==
                       std::optional<std::int32_t>{900},
                   "UseItem increments category1's constructor-seeded 13 counter and applies tier-1 Battle for 900")
        || !expect(runtime.state().processSelector == 9
                       && !runtime.pendingNativeItemUse().has_value(),
                   "successful UseItem returns the Game process selector to gameplay process 9")) {
        return false;
    }

    const auto shieldBegin = runtime.beginNativeItemUse(0, 3, 7);
    if (!expect(static_cast<bool>(shieldBegin)
                    && shieldBegin.itemId == 5
                    && shieldBegin.itemCategory == 5
                    && runtime.state().processSelector == 13,
                "an owned occupied base passes IsItemUse and starts Shield through process13")) {
        return false;
    }
    for (int passIndex = 0; passIndex < 30; ++passIndex) {
        const auto pass = runtime.advanceNativeItemUsedPass(noEventHost);
        if (!expect(pass.status == engine::NativeItemUsedPassStatus::presenting
                        && pass.updatePassCount == passIndex + 1,
                    "Shield uses the shared native ItemUsed presentation threshold")) {
            return false;
        }
    }
    const auto shieldCompleted = runtime.advanceNativeItemUsedPass(noEventHost);
    after = runtime.mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
    const auto* shieldBase = runtime.mapRuntime().baseRuntime().base(7);
    if (!expect(shieldCompleted.status ==
                    engine::NativeItemUsedPassStatus::completed
                    && shieldCompleted.shieldEffect.has_value()
                    && static_cast<bool>(*shieldCompleted.shieldEffect)
                    && shieldCompleted.shieldEffect->shieldDurationAfter == 900
                    && shieldCompleted.eventCheck.has_value()
                    && shieldCompleted.eventCheck->status ==
                        script::ScriptEventCheckStatus::not_found,
                "Shield ItemUsed completion reserves EventCheck first and applies its per-base 900 update-count barrier")
        || !expect(shieldBase != nullptr
                       && shieldBase->shieldDuration30 ==
                           std::optional<std::int32_t>{900},
                   "raw item ID5 writes BASE_DATA +0x30 rather than a STATE_DATA process timer")
        || !expect(after.has_value() && (*after)[0][3] == -1
                       && runtime.mapRuntime().stateDataRuntime().itemUseCounter(
                           0, 5) == std::optional<std::int32_t>{14},
                   "Shield consumes its original inventory slot and increments STATE_DATA category5 counter")
        || !expect(runtime.state().processSelector == 9
                       && !runtime.pendingNativeItemUse().has_value(),
                   "successful Shield application returns to gameplay process9")) {
        return false;
    }

    game::MapState stackedMap{};
    stackedMap.bases[7].baseTypeIndex = 1;
    stackedMap.bases[7].ownerStateIndex = 0;
    game::MapRouteRuntime stacked(std::move(stackedMap), 0);
    const auto shieldTier1 =
        game::applyNativeShieldItemUse(stacked, 0, 7, 15);
    const auto shieldTier2 =
        game::applyNativeShieldItemUse(stacked, 0, 7, 25);
    const auto* stackedBase = stacked.baseRuntime().base(7);
    return expect(static_cast<bool>(shieldTier1)
                      && shieldTier1.durationAdded == 1200
                      && shieldTier1.shieldDurationAfter == 1200
                      && static_cast<bool>(shieldTier2)
                      && shieldTier2.durationAdded == 1500
                      && shieldTier2.shieldDurationBefore == 1200
                      && shieldTier2.shieldDurationAfter == 1800,
                  "Shield IDs15/25 add 1200/1500 to the target base and cap the stacked barrier at 1800")
        && expect(stackedBase != nullptr
                      && stackedBase->shieldDuration30 ==
                          std::optional<std::int32_t>{1800}
                      && stacked.stateDataRuntime().itemUseCounter(0, 5) ==
                          std::optional<std::int32_t>{15},
                  "stacked Shield keeps the per-base duration capped and increments category5 use count");
}





bool testNativeBombItemUseInstallsTargetTierAndThreeTurnCountdown() {
    game::MapState map{};
    map.rawControlFlagsByte11 = 0x04u;
    map.rawPrefix[7] = 0u;
    map.rawPrefix[8] = 1u;
    map.rawPrefix[9] = 2u;
    map.rawPrefix[10] = 3u;
    map.bases[7].baseTypeIndex = 1;
    map.bases[7].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(std::move(map), 0);

    constexpr std::array<std::int32_t, 3> itemIds{{7, 17, 27}};
    for (std::size_t tier = 0; tier < itemIds.size(); ++tier) {
        if (tier != 0u &&
            !runtime.stateDataRuntime().setBombTargetVariantAndDuration(
                0, -1, 0, 0)) {
            return false;
        }
        const auto result =
            game::applyNativeBombItemUse(runtime, 0, 7, itemIds[tier]);
        if (!expect(static_cast<bool>(result)
                        && result.itemTier == static_cast<std::int32_t>(tier)
                        && result.logicalTurnsAdded == 3
                        && result.targetOwnerStateIndex == 1
                        && result.usingTeamIndex == 0
                        && result.targetTeamIndex == 1,
                    "Bomb IDs7/17/27 install an occupied hostile target after native union filtering")
            || !expect(runtime.stateDataRuntime().bombTargetBaseIndex(0) ==
                           std::optional<std::int32_t>{7}
                           && runtime.stateDataRuntime().bombVariantIndex(0) ==
                           std::optional<std::int32_t>{static_cast<std::int32_t>(tier)}
                           && runtime.stateDataRuntime().bombDurationSlot7(0) ==
                           std::optional<std::int32_t>{3},
                       "Bomb writes STATE_DATA +0x08 target, +0x0C tier and three-turn slot7 countdown")
            || !expect(runtime.stateDataRuntime().itemUseCounter(0, 7) ==
                           std::optional<std::int32_t>{
                               static_cast<std::int32_t>(14u + tier)},
                       "Bomb increments its category7 use counter")) {
            return false;
        }
    }

    game::MapState alliedMap{};
    alliedMap.rawControlFlagsByte11 = 0x04u;
    alliedMap.rawPrefix[7] = 2u;
    alliedMap.rawPrefix[8] = 2u;
    alliedMap.rawPrefix[9] = 1u;
    alliedMap.rawPrefix[10] = 0u;
    alliedMap.bases[7].baseTypeIndex = 1;
    alliedMap.bases[7].ownerStateIndex = 1;
    game::MapRouteRuntime allied(std::move(alliedMap), 0);
    const auto unionTarget = game::applyNativeBombItemUse(allied, 0, 7, 7);
    return expect(unionTarget.status ==
                      game::NativeBombItemUseStatus::target_is_union
                      && allied.stateDataRuntime().bombTargetBaseIndex(0) ==
                          std::optional<std::int32_t>{-1},
                  "Bomb refuses an allied target without mutating its pending target")
        && expect(!game::applyNativeBombItemUse(runtime, 0, 7, 7),
                  "a second Bomb is rejected while a countdown target is already pending");
}

bool testGameEngineBombItemUsedCompletesOnPass31() {
    game::MapState map{};
    map.rawControlFlagsByte11 = 0x04u;
    map.rawPrefix[7] = 0u;
    map.rawPrefix[8] = 1u;
    map.rawPrefix[9] = 2u;
    map.rawPrefix[10] = 3u;
    map.bases[7].baseTypeIndex = 1;
    map.bases[7].ownerStateIndex = 1;
    engine::GameEngineRuntime runtime(std::move(map), 0);

    auto inventory = game::StateDataItemInventorySnapshot{};
    for (auto& row : inventory) row.fill(-1);
    inventory[0][0] = 7;
    if (!runtime.mapRuntime().stateDataRuntime().setGeneralIndex(0, 1) ||
        !runtime.mapRuntime().stateDataRuntime().setItemInventorySnapshot(inventory)) {
        return false;
    }
    runtime.state().activeStateIndexA7E8 = 0;
    runtime.state().dialogExceptionValue = 1;
    if (runtime.setProcessSelector(9) !=
        engine::ProcessSelectorStatus::success) {
        return false;
    }
    runtime.sallyModeRuntimeState().restoreRawFields({
        -1, static_cast<std::uint8_t>(0), 0, -1, -1
    });
    script::ScriptEventRuntimeSnapshot scriptSnapshot{};
    runtime.restoreNativeScriptEventSnapshot(scriptSnapshot);

    const auto begin = runtime.beginNativeItemUse(0, 0, 7);
    if (!expect(static_cast<bool>(begin)
                    && begin.itemId == 7
                    && begin.itemCategory == 7
                    && runtime.state().processSelector == 13,
                "a valid non-union occupied base starts Bomb through process13")) {
        return false;
    }

    class EmptyBombEventHost final : public script::ScriptEventPredicateHost {
    public:
        std::optional<bool> isEventAppearing(
            std::size_t,
            const script::ScriptEventDescriptorState&) const override {
            return std::nullopt;
        }
        std::optional<bool> checkOtherEventPredicate(
            std::size_t,
            const script::ScriptEventDescriptorState&,
            const script::ScriptEventCheckRequest&) const override {
            return std::nullopt;
        }
    };
    static const EmptyBombEventHost noEventHost{};

    for (int passIndex = 0; passIndex < 30; ++passIndex) {
        const auto pass = runtime.advanceNativeItemUsedPass(noEventHost);
        if (!expect(pass.status == engine::NativeItemUsedPassStatus::presenting
                        && pass.updatePassCount == passIndex + 1,
                    "Bomb uses the common ItemUsed presentation through pass30")) {
            return false;
        }
    }
    const auto completed = runtime.advanceNativeItemUsedPass(noEventHost);
    const auto inventoryAfter =
        runtime.mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
    return expect(completed.status ==
                      engine::NativeItemUsedPassStatus::completed
                      && completed.updatePassCount == 31
                      && completed.eventCheck.has_value()
                      && completed.eventCheck->status ==
                          script::ScriptEventCheckStatus::not_found
                      && completed.bombEffect.has_value()
                      && static_cast<bool>(*completed.bombEffect)
                      && completed.bombEffect->logicalTurnsAdded == 3,
                  "the 31st pass reserves EventCheck(4,0,7,0) and arms the Bomb countdown")
        && expect(inventoryAfter.has_value() && (*inventoryAfter)[0][0] == -1,
                  "Bomb consumes its original inventory slot")
        && expect(runtime.mapRuntime().stateDataRuntime().bombTargetBaseIndex(0) ==
                      std::optional<std::int32_t>{7}
                      && runtime.mapRuntime().stateDataRuntime().bombVariantIndex(0) ==
                      std::optional<std::int32_t>{0}
                      && runtime.mapRuntime().stateDataRuntime().bombDurationSlot7(0) ==
                      std::optional<std::int32_t>{3},
                  "Bomb leaves the delayed target, tier and three-turn countdown in STATE_DATA")
        && expect(runtime.mapRuntime().stateDataRuntime().itemUseCounter(0, 7) ==
                      std::optional<std::int32_t>{14}
                      && runtime.state().processSelector == 9
                      && !runtime.pendingNativeItemUse().has_value(),
                  "Bomb increments category7 usage and returns to gameplay process9");
}


bool testNativeFieldHqItemUseSetsSecondaryTargetAndLogicalTurnDuration() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 1;
    map.bases[0].ownerStateIndex = 0;
    map.bases[7].baseTypeIndex = 1;
    map.bases[7].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map), 0);
    if (!runtime.stateDataRuntime().setMainHeadBaseIndex(0, 0)) {
        return false;
    }

    constexpr std::array<std::int32_t, 3> itemIds{{8, 18, 28}};
    constexpr std::array<std::int32_t, 3> expectedTurns{{3, 4, 5}};
    for (std::size_t tier = 0; tier < itemIds.size(); ++tier) {
        if (tier != 0u &&
            !runtime.stateDataRuntime().setFieldHqTargetAndDuration(0, -1, 0)) {
            return false;
        }
        const auto result =
            game::applyNativeFieldHqItemUse(runtime, 0, 7, itemIds[tier]);
        if (!expect(static_cast<bool>(result)
                        && result.logicalTurnsAdded == expectedTurns[tier]
                        && result.mainHeadBaseIndex == 0
                        && result.previousTargetBaseIndex == -1,
                    "Field HQ IDs8/18/28 install the second own base for3/4/5 logical turns")
            || !expect(runtime.stateDataRuntime().fieldHqBaseIndex(0) ==
                           std::optional<std::int32_t>{7}
                           && runtime.stateDataRuntime().fieldHqDurationSlot8(0) ==
                           std::optional<std::int32_t>{expectedTurns[tier]},
                       "Field HQ writes STATE_DATA +0x10 and +0x3C[8]")
            || !expect(runtime.stateDataRuntime().itemUseCounter(0, 8) ==
                           std::optional<std::int32_t>{
                               static_cast<std::int32_t>(14u + tier)},
                       "Field HQ increments only category8's item-use counter")) {
            return false;
        }
    }

    game::MapState invalidMap{};
    invalidMap.bases[0].baseTypeIndex = 1;
    invalidMap.bases[0].ownerStateIndex = 0;
    game::MapRouteRuntime invalid(std::move(invalidMap), 0);
    if (!invalid.stateDataRuntime().setMainHeadBaseIndex(0, 0)) {
        return false;
    }
    const auto primary = game::applyNativeFieldHqItemUse(invalid, 0, 0, 8);
    const auto occupied = game::applyNativeFieldHqItemUse(invalid, 0, 7, 8);
    return expect(primary.status ==
                      game::NativeFieldHqItemUseStatus::target_is_primary_headquarters,
                  "Field HQ cannot replace the faction's primary headquarters")
        && expect(occupied.status ==
                      game::NativeFieldHqItemUseStatus::target_base_unavailable
                      && invalid.stateDataRuntime().fieldHqBaseIndex(0) ==
                          std::optional<std::int32_t>{-1},
                  "Field HQ does not fabricate an unoccupied secondary base");
}

bool testGameEngineFieldHqItemUsedCompletesOnPass31() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 1;
    map.bases[0].ownerStateIndex = 0;
    map.bases[7].baseTypeIndex = 1;
    map.bases[7].ownerStateIndex = 0;
    engine::GameEngineRuntime runtime(std::move(map), 0);
    if (!runtime.mapRuntime().stateDataRuntime().setMainHeadBaseIndex(0, 0)) {
        return false;
    }

    auto inventory = game::StateDataItemInventorySnapshot{};
    for (auto& row : inventory) row.fill(-1);
    inventory[0][0] = 8; // Field HQ, base tier.
    if (!runtime.mapRuntime().stateDataRuntime().setGeneralIndex(0, 1) ||
        !runtime.mapRuntime().stateDataRuntime().setItemInventorySnapshot(inventory)) {
        return false;
    }
    runtime.state().activeStateIndexA7E8 = 0;
    runtime.state().dialogExceptionValue = 1;
    if (runtime.setProcessSelector(9) !=
        engine::ProcessSelectorStatus::success) {
        return false;
    }
    runtime.sallyModeRuntimeState().restoreRawFields({
        -1, static_cast<std::uint8_t>(0), 0, -1, -1
    });
    script::ScriptEventRuntimeSnapshot scriptSnapshot{};
    runtime.restoreNativeScriptEventSnapshot(scriptSnapshot);

    const auto begin = runtime.beginNativeItemUse(0, 0, 7);
    if (!expect(static_cast<bool>(begin)
                    && begin.itemId == 8
                    && begin.itemCategory == 8
                    && runtime.state().processSelector == 13,
                "a valid secondary friendly base starts Field HQ through process13")) {
        return false;
    }

    class EmptyFieldHqEventHost final : public script::ScriptEventPredicateHost {
    public:
        std::optional<bool> isEventAppearing(
            std::size_t,
            const script::ScriptEventDescriptorState&) const override {
            return std::nullopt;
        }
        std::optional<bool> checkOtherEventPredicate(
            std::size_t,
            const script::ScriptEventDescriptorState&,
            const script::ScriptEventCheckRequest&) const override {
            return std::nullopt;
        }
    };
    static const EmptyFieldHqEventHost noEventHost{};

    for (int passIndex = 0; passIndex < 30; ++passIndex) {
        const auto pass = runtime.advanceNativeItemUsedPass(noEventHost);
        if (!expect(pass.status == engine::NativeItemUsedPassStatus::presenting
                        && pass.updatePassCount == passIndex + 1,
                    "Field HQ uses the common ItemUsed presentation through pass30")) {
            return false;
        }
    }
    const auto completed = runtime.advanceNativeItemUsedPass(noEventHost);
    const auto inventoryAfter =
        runtime.mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
    return expect(completed.status ==
                      engine::NativeItemUsedPassStatus::completed
                      && completed.updatePassCount == 31
                      && completed.eventCheck.has_value()
                      && completed.eventCheck->status ==
                          script::ScriptEventCheckStatus::not_found
                      && completed.fieldHqEffect.has_value()
                      && static_cast<bool>(*completed.fieldHqEffect)
                      && completed.fieldHqEffect->logicalTurnsAdded == 3,
                  "the 31st pass reserves EventCheck(4,0,8,0) and installs three turns of Field HQ")
        && expect(inventoryAfter.has_value() && (*inventoryAfter)[0][0] == -1,
                  "Field HQ consumes its original inventory slot")
        && expect(runtime.mapRuntime().stateDataRuntime().fieldHqBaseIndex(0) ==
                      std::optional<std::int32_t>{7}
                      && runtime.mapRuntime().stateDataRuntime()
                             .fieldHqDurationSlot8(0) ==
                      std::optional<std::int32_t>{3},
                  "Field HQ leaves the secondary target and three logical-turn counter for turnEnd")
        && expect(runtime.mapRuntime().stateDataRuntime().itemUseCounter(0, 8) ==
                      std::optional<std::int32_t>{14}
                      && runtime.state().processSelector == 9
                      && !runtime.pendingNativeItemUse().has_value(),
                  "Field HQ increments category8 usage and returns to gameplay process9")
        && expect(runtime.nativeItemEffectPresentationRequest().has_value() && runtime.nativeItemEffectPresentationRequest()->selector == 8 && runtime.nativeItemEffectPresentationRequest()->stateIndex == 0 && runtime.nativeItemEffectPresentationRequest()->baseIndex == 7,
                   "Field HQ increments category8 usage and returns to gameplay process9 presentation request is selector/base-specific");
}


bool testNativeHoldItemUseTargetsOnlyEnemyTeamsAndCapsDuration() {
    game::MapState map{};
    map.rawControlFlagsByte11 = 0x04u;
    map.rawPrefix[7] = 0u;  // State 0 team 0.
    map.rawPrefix[8] = 0u;  // State 1 is allied.
    map.rawPrefix[9] = 1u;  // State 2 is hostile.
    map.rawPrefix[10] = 2u; // State 3 is hostile.
    game::MapRouteRuntime runtime(std::move(map), 0);

    constexpr std::array<std::int32_t, 3> itemIds{{4, 14, 24}};
    constexpr std::array<std::int32_t, 3> additions{{450, 600, 750}};
    for (std::size_t tier = 0; tier < itemIds.size(); ++tier) {
        const auto result =
            game::applyNativeHoldItemUse(runtime, 0, itemIds[tier]);
        const auto state0 = runtime.stateDataRuntime()
            .processPassEffectCounter(0, 4);
        const auto state1 = runtime.stateDataRuntime()
            .processPassEffectCounter(1, 4);
        const auto state2 = runtime.stateDataRuntime()
            .processPassEffectCounter(2, 4);
        const auto state3 = runtime.stateDataRuntime()
            .processPassEffectCounter(3, 4);
        if (!expect(static_cast<bool>(result)
                        && result.durationAdded == additions[tier]
                        && result.affectedStateMask == 0x0Cu
                        && result.affectedStateCount() == 2,
                    "Hold IDs4/14/24 affect only the two non-union factions")
            || !expect(state0 == std::optional<std::int32_t>{0}
                           && state1 == std::optional<std::int32_t>{0},
                       "Hold excludes the selected faction and its team ally")
            || !expect(state2 == std::optional<std::int32_t>{
                           tier == 0 ? 450 : 900}
                           && state3 == std::optional<std::int32_t>{
                           tier == 0 ? 450 : 900},
                       "Hold adds 450/600/750 to hostile STATE_DATA slot4 and caps at900")
            || !expect(runtime.stateDataRuntime().itemUseCounter(0, 4) ==
                           std::optional<std::int32_t>{
                               static_cast<std::int32_t>(14u + tier)},
                       "Hold increments only the selected faction's category4 use counter")) {
            return false;
        }
    }

    game::MapRouteRuntime unknownTeams(game::MapState{}, 0);
    const auto unavailable = game::applyNativeHoldItemUse(
        unknownTeams, 0, 4);
    return expect(unavailable.status ==
                      game::NativeHoldItemUseStatus::team_data_unavailable
                      && unknownTeams.stateDataRuntime()
                             .processPassEffectCounter(2, 4) ==
                          std::optional<std::int32_t>{0},
                  "Hold fails closed rather than inventing union membership when team IDs are missing");
}

bool testGameEngineHoldItemUsedCompletesOnPass31() {
    game::MapState map{};
    map.rawControlFlagsByte11 = 0x04u;
    map.rawPrefix[7] = 0u;
    map.rawPrefix[8] = 0u;
    map.rawPrefix[9] = 1u;
    map.rawPrefix[10] = 2u;
    engine::GameEngineRuntime runtime(std::move(map), 0);

    auto inventory = game::StateDataItemInventorySnapshot{};
    for (auto& row : inventory) row.fill(-1);
    inventory[0][0] = 4;
    if (!runtime.mapRuntime().stateDataRuntime().setGeneralIndex(0, 0) ||
        !runtime.mapRuntime().stateDataRuntime().setItemInventorySnapshot(inventory)) {
        return false;
    }
    runtime.state().activeStateIndexA7E8 = 0;
    runtime.state().dialogExceptionValue = 1;
    if (runtime.setProcessSelector(9) !=
        engine::ProcessSelectorStatus::success) {
        return false;
    }
    runtime.sallyModeRuntimeState().restoreRawFields({
        0, static_cast<std::uint8_t>(0), 0, -1, -1
    });
    script::ScriptEventRuntimeSnapshot scriptSnapshot{};
    runtime.restoreNativeScriptEventSnapshot(scriptSnapshot);

    const auto begin = runtime.beginNativeItemUse(0, 0, -1);
    if (!expect(static_cast<bool>(begin)
                    && begin.itemId == 4
                    && begin.itemCategory == 4
                    && runtime.state().processSelector == 13,
                "known native team IDs allow Hold to enter ItemUsed process13")) {
        return false;
    }

    class EmptyHoldEventHost final : public script::ScriptEventPredicateHost {
    public:
        std::optional<bool> isEventAppearing(
            std::size_t,
            const script::ScriptEventDescriptorState&) const override {
            return std::nullopt;
        }
        std::optional<bool> checkOtherEventPredicate(
            std::size_t,
            const script::ScriptEventDescriptorState&,
            const script::ScriptEventCheckRequest&) const override {
            return std::nullopt;
        }
    };
    static const EmptyHoldEventHost noEventHost{};

    for (int passIndex = 0; passIndex < 30; ++passIndex) {
        const auto pass = runtime.advanceNativeItemUsedPass(noEventHost);
        if (!expect(pass.status == engine::NativeItemUsedPassStatus::presenting
                        && pass.updatePassCount == passIndex + 1,
                    "Hold uses the shared native ItemUsed presentation threshold")) {
            return false;
        }
    }
    const auto completed = runtime.advanceNativeItemUsedPass(noEventHost);
    const auto inventoryAfter =
        runtime.mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
    return expect(completed.status ==
                      engine::NativeItemUsedPassStatus::completed
                      && completed.updatePassCount == 31
                      && completed.eventCheck.has_value()
                      && completed.eventCheck->status ==
                          script::ScriptEventCheckStatus::not_found
                      && completed.holdEffect.has_value()
                      && static_cast<bool>(*completed.holdEffect)
                      && completed.holdEffect->affectedStateMask == 0x0Cu,
                  "the 31st pass reserves EventCheck(4,0,4,0) and applies hostile-only Hold timers")
        && expect(inventoryAfter.has_value() && (*inventoryAfter)[0][0] == -1,
                  "Hold consumes its original raw inventory slot")
        && expect(runtime.mapRuntime().stateDataRuntime()
                      .processPassEffectCounter(2, 4) ==
                      std::optional<std::int32_t>{450}
                      && runtime.mapRuntime().stateDataRuntime()
                      .processPassEffectCounter(3, 4) ==
                      std::optional<std::int32_t>{450}
                      && runtime.mapRuntime().stateDataRuntime()
                      .processPassEffectCounter(1, 4) ==
                      std::optional<std::int32_t>{0},
                  "Hold changes only hostile states, not the selected faction or its ally")
        && expect(runtime.mapRuntime().stateDataRuntime().itemUseCounter(0, 4) ==
                      std::optional<std::int32_t>{14}
                      && runtime.state().processSelector == 9
                      && !runtime.pendingNativeItemUse().has_value(),
                  "Hold increments category4 use count and returns to gameplay process9");
}


bool testNativeDraftItemUseAddsSoldiersForAllThreeTiers() {
    game::MapState map{};
    map.bases[7].baseTypeIndex = 1;
    map.bases[7].ownerStateIndex = 0;
    game::MapRouteRuntime runtime(std::move(map), game::kNativeArmyDataRecordCount);

    game::NativeArmyDataSnapshot emptyArmies{};
    const auto emptyArmyRow = game::ArmyRouteState{}.rawWords();
    for (auto& row : emptyArmies) row = emptyArmyRow;
    if (!expect(runtime.restoreNativeArmyDataSnapshot(emptyArmies),
                "Draft fixture installs all thirty known empty ARMY_DATA rows")) {
        return false;
    }

    game::SallyModeRuntimeState sallyMode;
    sallyMode.restoreRawFields({0, static_cast<std::uint8_t>(0), 0, -1, -1});

    constexpr std::array<std::int32_t, 3> itemIds{{9, 19, 29}};
    constexpr std::array<std::int32_t, 3> expectedAdds{{10, 15, 20}};
    for (std::size_t tier = 0; tier < itemIds.size(); ++tier) {
        const auto oldGarrison = runtime.baseRuntime().soldierSlot(7, 0);
        const auto oldPool = runtime.baseDispatchPool(7, 0);
        const auto result = game::applyNativeDraftItemUse(
            runtime, 0, 7, itemIds[tier], 1, sallyMode);
        const auto newGarrison = runtime.baseRuntime().soldierSlot(7, 0);
        const auto newPool = runtime.baseDispatchPool(7, 0);
        if (!expect(static_cast<bool>(result)
                        && result.requestedSoldiers == expectedAdds[tier]
                        && result.soldiersAdded() == expectedAdds[tier]
                        && result.addSoldier.has_value()
                        && result.addSoldier->status ==
                            game::NativeAddSoldierStatus::success,
                    "Draft item IDs9/19/29 request native AddSoldier amounts10/15/20")
            || !expect(oldGarrison.has_value() && newGarrison.has_value()
                           && *newGarrison == *oldGarrison + expectedAdds[tier],
                       "Draft adds the selected tier's soldier amount to the owned base")
            || !expect(oldPool.has_value() && newPool.has_value()
                           && *newPool == *oldPool + expectedAdds[tier],
                       "AddSoldier moves the exact Draft soldier delta into the dispatch pool")
            || !expect(runtime.stateDataRuntime().itemUseCounter(0, 9) ==
                           std::optional<std::int32_t>{
                               static_cast<std::int32_t>(14u + tier)},
                       "Draft increments category9's independent native item-use counter")) {
            return false;
        }
    }

    game::MapState missingArmyMap{};
    missingArmyMap.bases[7].baseTypeIndex = 1;
    missingArmyMap.bases[7].ownerStateIndex = 0;
    game::MapRouteRuntime missingArmy(std::move(missingArmyMap), 0);
    const auto missing = game::applyNativeDraftItemUse(
        missingArmy, 0, 7, 9, 1, sallyMode);
    return expect(missing.status ==
                      game::NativeDraftItemUseStatus::army_data_unavailable
                      && missingArmy.baseRuntime().soldierSlot(7, 0) ==
                          std::optional<std::int32_t>{0},
                  "Draft fails closed without all thirty ARMY_DATA rows and leaves the garrison unchanged");
}

bool testGameEngineDraftItemUsedCompletesOnPass31() {
    game::MapState map{};
    map.bases[7].baseTypeIndex = 1;
    map.bases[7].ownerStateIndex = 0;
    engine::GameEngineRuntime runtime(
        std::move(map), game::kNativeArmyDataRecordCount);
    game::NativeArmyDataSnapshot emptyArmies{};
    const auto emptyArmyRow = game::ArmyRouteState{}.rawWords();
    for (auto& row : emptyArmies) row = emptyArmyRow;
    if (!runtime.mapRuntime().restoreNativeArmyDataSnapshot(emptyArmies)) {
        return false;
    }

    auto inventory = game::StateDataItemInventorySnapshot{};
    for (auto& row : inventory) row.fill(-1);
    inventory[0][0] = 9; // Draft, base tier.
    if (!runtime.mapRuntime().stateDataRuntime().setGeneralIndex(0, 0) ||
        !runtime.mapRuntime().stateDataRuntime().setItemInventorySnapshot(inventory)) {
        return false;
    }
    runtime.state().activeStateIndexA7E8 = 0;
    runtime.state().enteredStateMaskA7EC = 0x01u;
    if (runtime.setProcessSelector(9) !=
        engine::ProcessSelectorStatus::success) {
        return false;
    }
    runtime.sallyModeRuntimeState().restoreRawFields({
        0, static_cast<std::uint8_t>(0), 0, -1, -1
    });
    script::ScriptEventRuntimeSnapshot scriptSnapshot{};
    runtime.restoreNativeScriptEventSnapshot(scriptSnapshot);

    const auto begin = runtime.beginNativeItemUse(0, 0, 7);
    if (!expect(static_cast<bool>(begin)
                    && begin.itemId == 9
                    && begin.itemCategory == 9
                    && runtime.state().processSelector == 13,
                "an owned base passes IsItemUse and starts Draft through process13")) {
        return false;
    }

    class EmptyDraftEventHost final : public script::ScriptEventPredicateHost {
    public:
        std::optional<bool> isEventAppearing(
            std::size_t,
            const script::ScriptEventDescriptorState&) const override {
            return std::nullopt;
        }
        std::optional<bool> checkOtherEventPredicate(
            std::size_t,
            const script::ScriptEventDescriptorState&,
            const script::ScriptEventCheckRequest&) const override {
            return std::nullopt;
        }
    };
    static const EmptyDraftEventHost noEventHost{};

    for (int passIndex = 0; passIndex < 30; ++passIndex) {
        const auto pass = runtime.advanceNativeItemUsedPass(noEventHost);
        if (!expect(pass.status == engine::NativeItemUsedPassStatus::presenting
                        && pass.updatePassCount == passIndex + 1,
                    "Draft retains the common ItemUsed presentation through update pass30")) {
            return false;
        }
    }

    const auto oldPool = runtime.mapRuntime().baseDispatchPool(7, 0);
    const auto completed = runtime.advanceNativeItemUsedPass(noEventHost);
    const auto inventoryAfter =
        runtime.mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
    const auto garrison = runtime.mapRuntime().baseRuntime().soldierSlot(7, 0);
    const auto poolAfter = runtime.mapRuntime().baseDispatchPool(7, 0);
    return expect(completed.status ==
                      engine::NativeItemUsedPassStatus::completed
                      && completed.updatePassCount == 31
                      && completed.eventCheck.has_value()
                      && completed.eventCheck->status ==
                          script::ScriptEventCheckStatus::not_found
                      && completed.draftEffect.has_value()
                      && static_cast<bool>(*completed.draftEffect)
                      && completed.draftEffect->requestedSoldiers == 10
                      && completed.draftEffect->soldiersAdded() == 10,
                  "the 31st pass reserves EventCheck(4,0,9,0) and applies Draft via AddSoldier")
        && expect(inventoryAfter.has_value() && (*inventoryAfter)[0][0] == -1,
                  "Draft consumes its original inventory slot")
        && expect(garrison == std::optional<std::int32_t>{10},
                  "Draft adds ten soldiers to the selected owned base")
        && expect(oldPool.has_value() && poolAfter.has_value()
                      && *poolAfter == *oldPool + 10,
                  "Draft's AddSoldier update adds the same ten to the dispatch pool")
        && expect(runtime.mapRuntime().stateDataRuntime().itemUseCounter(0, 9) ==
                      std::optional<std::int32_t>{14},
                  "Draft increments category9's STATE_DATA item-use counter")
        && expect(runtime.state().processSelector == 9
                      && !runtime.pendingNativeItemUse().has_value(),
                  "successful Draft returns process13 to gameplay process9")
        && expect(runtime.nativeItemEffectPresentationRequest().has_value() && runtime.nativeItemEffectPresentationRequest()->selector == 9 && runtime.nativeItemEffectPresentationRequest()->stateIndex == 0 && runtime.nativeItemEffectPresentationRequest()->baseIndex == 7,
                   "successful Draft returns process13 to gameplay process9 presentation request is selector/base-specific");
}

bool testGameEngineItemUsedRetainsActiveInventoryForTeleporterArmy() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    auto inventory = game::StateDataItemInventorySnapshot{};
    for (auto& row : inventory) row.fill(-1);
    inventory[0][0] = 12; // Offense, tier 1.
    if (!runtime.mapRuntime().stateDataRuntime().setGeneralIndex(0, 0) ||
        !runtime.mapRuntime().stateDataRuntime().setItemInventorySnapshot(inventory)) {
        return false;
    }
    runtime.state().activeStateIndexA7E8 = 0;
    runtime.sallyModeRuntimeState().restoreRawFields({
        0, static_cast<std::uint8_t>(1), 0, -1, 4
    });
    script::ScriptEventRuntimeSnapshot scriptSnapshot{};
    runtime.restoreNativeScriptEventSnapshot(scriptSnapshot);

    const auto begin = runtime.beginNativeItemUse(0, 0, -1);
    class EmptyEventHost final : public script::ScriptEventPredicateHost {
    public:
        std::optional<bool> isEventAppearing(
            std::size_t,
            const script::ScriptEventDescriptorState&) const override {
            return std::nullopt;
        }
        std::optional<bool> checkOtherEventPredicate(
            std::size_t,
            const script::ScriptEventDescriptorState&,
            const script::ScriptEventCheckRequest&) const override {
            return std::nullopt;
        }
    } eventHost;
    if (!begin) return false;
    engine::NativeItemUsedPassResult result{};
    for (int passIndex = 0; passIndex < 31; ++passIndex) {
        result = runtime.advanceNativeItemUsedPass(eventHost);
        if (!result && result.status !=
                engine::NativeItemUsedPassStatus::presenting) {
            return false;
        }
    }
    const auto after =
        runtime.mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
    return expect(result.status == engine::NativeItemUsedPassStatus::completed
                      && after.has_value()
                      && (*after)[0][0] == 12,
                  "when +0xABBC is nonnegative and the item state is active, native updateItemUsed leaves the raw inventory slot intact");
}

bool testGameEngineManualTeleporterSelectionUseAndArrival() {
    using namespace game::base_data_native_snapshot_detail;
    using namespace game::state_data_native_snapshot_detail;

    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    const auto& constructorSally = runtime.sallyModeRuntimeState().rawFields();
    if (!expect(constructorSally.provisionalArmyIndex ==
                        std::optional<std::int32_t>{-1}
                    && constructorSally.teleporterArmyIndex ==
                        std::optional<std::int32_t>{-1},
                "Game constructor seeds both native temporary army indices to -1")) {
        return false;
    }

    auto bases = makeComputerInroadBaseDataSnapshot(0u, 20, 1, 100);
    auto states = makeComputerInroadStateDataSnapshot();
    auto armies = emptyNativeArmySnapshot();
    for (auto& row : states) {
        for (std::size_t slot = 0; slot < game::kItemInventorySlotCount; ++slot) {
            writeInt32LE(
                row, kItemInventorySlotsOffset + slot * sizeof(std::int32_t), -1);
        }
    }
    writeInt32LE(states[0], kItemInventorySlotsOffset, 6); // Teleporter.
    if (!expect(runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) ==
                    game::NativeBaseDataSnapshotStatus::success
                    && runtime.mapRuntime().restoreNativeStateDataSnapshot(states) ==
                    game::NativeStateDataSnapshotStatus::success
                    && runtime.mapRuntime().restoreNativeArmyDataSnapshot(armies),
                "manual Teleporter fixture imports complete BASE/STATE/ARMY owners")) {
        return false;
    }

    runtime.state().activeStateIndexA7E8 = 0;
    script::ScriptEventRuntimeSnapshot scriptSnapshot{};
    runtime.restoreNativeScriptEventSnapshot(scriptSnapshot);

    const auto manualBegin = runtime.beginManualArmySend(0);
    const auto amount = runtime.selectManualArmySendAmount(5);
    if (!expect(static_cast<bool>(manualBegin) && manualBegin.armySlot == 0
                    && static_cast<bool>(amount)
                    && amount.selection.selectedAmount == 5,
                "active state prepares a five-soldier provisional Sally army at source base0")) {
        return false;
    }

    const auto begin = runtime.beginNativeTeleporterDestinationSelection(0, 0);
    if (!expect(static_cast<bool>(begin)
                    && begin.itemId == 6
                    && begin.itemCategory == 6
                    && begin.baseIndex == 0
                    && runtime.state().processSelector == 16,
                "category6 item routes the active positive-pending Sally send to process16 (status " +
                    std::to_string(static_cast<int>(begin.status)) + ")")) {
        return false;
    }

    const auto committed = runtime.commitNativeTeleporterDestination(1);
    const auto pendingAfterCommit =
        runtime.mapRuntime().pendingBaseSendAmount(0, 0);
    const auto sourcePoolAfterCommit =
        runtime.mapRuntime().baseDispatchPool(0, 0);
    const auto& sallyAfterCommit = runtime.sallyModeRuntimeState().rawFields();
    if (!expect(static_cast<bool>(committed)
                    && committed.sourceBaseIndex == 0
                    && committed.destinationBaseIndex == 1
                    && committed.armySlot == 0
                    && committed.soldierAmount == 5
                    && committed.dispatchPoolBefore == 100
                    && committed.dispatchPoolAfter == 95
                    && pendingAfterCommit == std::optional<std::int32_t>{0}
                    && sourcePoolAfterCommit == std::optional<std::int32_t>{95}
                    && sallyAfterCommit.provisionalArmyIndex ==
                        std::optional<std::int32_t>{-1}
                    && sallyAfterCommit.teleporterArmyIndex ==
                        std::optional<std::int32_t>{0}
                    && runtime.state().processSelector == 13,
                "destination commit writes ARMY_DATA +0x14, debits source pool and transfers +0xABB8 to +0xABBC")) {
        return false;
    }

    class EmptyTeleporterEventHost final
        : public script::ScriptEventPredicateHost {
    public:
        std::optional<bool> isEventAppearing(
            std::size_t,
            const script::ScriptEventDescriptorState&) const override {
            return std::nullopt;
        }
        std::optional<bool> checkOtherEventPredicate(
            std::size_t,
            const script::ScriptEventDescriptorState&,
            const script::ScriptEventCheckRequest&) const override {
            return std::nullopt;
        }
    } eventHost;

    engine::NativeItemUsedPassResult used{};
    for (int pass = 0; pass < 30; ++pass) {
        used = runtime.advanceNativeItemUsedPass(eventHost);
        if (!expect(used.status ==
                        engine::NativeItemUsedPassStatus::presenting
                        && used.updatePassCount == pass + 1,
                    "manual Teleporter uses the shared ItemUsed presentation through pass30")) {
            return false;
        }
    }
    used = runtime.advanceNativeItemUsedPass(eventHost);
    const auto inventoryAfterUse =
        runtime.mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
    const auto effectArmy = runtime.mapRuntime().armyRoute(0);
    if (!expect(used.status == engine::NativeItemUsedPassStatus::completed
                    && used.updatePassCount == 31
                    && used.eventCheck.has_value()
                    && used.eventCheck->status ==
                        script::ScriptEventCheckStatus::not_found
                    && used.teleporterEffect.has_value()
                    && used.teleporterEffect->sourceBaseIndex == 0
                    && used.teleporterEffect->destinationBaseIndex == 1
                    && used.teleporterEffect->armySlot == 0
                    && used.teleporterEffect->soldierAmount == 5
                    && runtime.state().processSelector == 14
                    && !runtime.pendingNativeItemUse().has_value()
                    && inventoryAfterUse.has_value()
                    && (*inventoryAfterUse)[0][0] == 6
                    && effectArmy != nullptr
                    && effectArmy->nextBaseIndex == 1,
                "the 31st ItemUsed pass preserves the active Teleporter slot and enters process14 with its temporary army")) {
        return false;
    }

    const auto arrival = runtime.resolveNativeTeleporterArrival();
    const auto* destination =
        runtime.mapRuntime().baseRuntime().base(1);
    const auto& sallyAfterArrival =
        runtime.sallyModeRuntimeState().rawFields();
    return expect(static_cast<bool>(arrival)
                      && arrival.status ==
                          engine::NativeTeleporterArrivalStatus::success_battle_started
                      && arrival.destinationBaseIndex == 1
                      && arrival.soldierAmount == 5
                      && destination != nullptr
                      && destination->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{0}
                      && sallyAfterArrival.teleporterArmyIndex ==
                          std::optional<std::int32_t>{-1}
                      && runtime.state().processSelector == 9,
                  "process14 arrival starts the neutral-base battle, ArmyInit-cleans the temporary row and returns to process9");
}

bool testGameEngineManualTeleporterWithoutSallyUsesProcess15Prompt() {
    using namespace game::base_data_native_snapshot_detail;
    using namespace game::state_data_native_snapshot_detail;

    const auto configure = [](
        engine::GameEngineRuntime& runtime) {
        auto bases = makeComputerInroadBaseDataSnapshot(0u, 20, 1, 100);
        auto states = makeComputerInroadStateDataSnapshot();
        auto armies = emptyNativeArmySnapshot();
        for (auto& row : states) {
            for (std::size_t slot = 0;
                 slot < game::kItemInventorySlotCount; ++slot) {
                writeInt32LE(
                    row, kItemInventorySlotsOffset + slot * sizeof(std::int32_t),
                    -1);
            }
        }
        writeInt32LE(states[0], kItemInventorySlotsOffset, 6);
        if (runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) !=
                game::NativeBaseDataSnapshotStatus::success ||
            runtime.mapRuntime().restoreNativeStateDataSnapshot(states) !=
                game::NativeStateDataSnapshotStatus::success ||
            !runtime.mapRuntime().restoreNativeArmyDataSnapshot(armies)) {
            return false;
        }
        runtime.state().activeStateIndexA7E8 = 0;
        runtime.state().dialogModeA87C = 0;
        if (runtime.setProcessSelector(9) !=
            engine::ProcessSelectorStatus::success) {
            return false;
        }
        script::ScriptEventRuntimeSnapshot events{};
        runtime.restoreNativeScriptEventSnapshot(events);
        return true;
    };

    engine::GameEngineRuntime noSally(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(configure(noSally),
                "non-Sally Teleporter fixture imports complete native snapshots")) {
        return false;
    }
    noSally.sallyModeRuntimeState().restoreRawFields({
        0, static_cast<std::uint8_t>(0), 0, -1, -1
    });

    const auto prompt = noSally.beginNativeTeleporterDestinationSelection(0, 0);
    const auto inventoryAfterPrompt =
        noSally.mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
    if (!expect(static_cast<bool>(prompt)
                    && prompt.itemId == 6
                    && prompt.itemCategory == 6
                    && noSally.state().processSelector == 15
                    && noSally.state().dialogModeA87C ==
                        std::optional<std::int32_t>{8}
                    && !noSally.pendingNativeItemUse().has_value()
                    && inventoryAfterPrompt.has_value()
                    && (*inventoryAfterPrompt)[0][0] == 6,
                "without Sally mode, category6 displays mode8 in process15 without consuming or preparing an army")) {
        return false;
    }

    engine::GameEngineRuntime zeroPending(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(configure(zeroPending),
                "zero-pending Sally Teleporter fixture imports native snapshots")) {
        return false;
    }
    zeroPending.sallyModeRuntimeState().restoreRawFields({
        0, static_cast<std::uint8_t>(0), 0, -1, -1
    });
    const auto provisional = zeroPending.beginManualArmySend(0);
    const auto zeroAmount = zeroPending.selectManualArmySendAmount(0);
    if (!expect(static_cast<bool>(provisional)
                    && static_cast<bool>(zeroAmount)
                    && zeroAmount.selection.selectedAmount == 0,
                "zero-pending route creates its provisional Sally army and records a zero touch-gauge amount")) {
        return false;
    }

    const auto cancelledPrompt =
        zeroPending.beginNativeTeleporterDestinationSelection(0, 0);
    const auto& sallyAfterCancel =
        zeroPending.sallyModeRuntimeState().rawFields();
    const auto inventoryAfterCancel =
        zeroPending.mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
    const auto* rolledBackArmy =
        zeroPending.mapRuntime().armyRoute(
            static_cast<std::size_t>(provisional.armySlot));
    return expect(static_cast<bool>(cancelledPrompt)
                  && zeroPending.state().processSelector == 15
                  && zeroPending.state().dialogModeA87C ==
                      std::optional<std::int32_t>{8}
                  && sallyAfterCancel.modeFlag ==
                      std::optional<std::uint8_t>{0}
                  && sallyAfterCancel.provisionalArmyIndex ==
                      std::optional<std::int32_t>{provisional.armySlot}
                  && rolledBackArmy != nullptr
                  && rolledBackArmy->ownerStateIndex == -1
                  && rolledBackArmy->importantBaseIndex == -1
                  && rolledBackArmy->soldierCount == 0
                  && !zeroPending.pendingNativeItemUse().has_value()
                  && inventoryAfterCancel.has_value()
                  && (*inventoryAfterCancel)[0][0] == 6,
                  "nonpositive pending amount restores the Sally garrison, clears only mode +0xA698, partially resets ARMY_DATA, and opens process15 without consuming the item");
}

bool testNativeComputerUseItemSelectionPassAndCooldownLifecycle() {
    using namespace game::base_data_native_snapshot_detail;
    using namespace game::state_data_native_snapshot_detail;

    const auto configure = [](
        engine::GameEngineRuntime& runtime,
        bool provideCandidates) {
        auto bases = makeComputerInroadBaseDataSnapshot();
        auto states = makeComputerInroadStateDataSnapshot();
        // State 1 has a second occupied friendly base, so both states can
        // independently pass the Shield ownership predicate.
        writeSignedByte(bases[2], kTypeIndexOffset, 1);
        writeSignedByte(bases[2], kOwnerStateIndexOffset, 1);
        writeInt32LE(bases[2], kSoldierCountsOffset + 1u * 4u, 5);
        for (std::size_t state = 0; state < game::kStateCount; ++state) {
            writeInt32LE(states[state],
                kComputerItemSelectionSlotOverrideOffset, -1);
            writeInt32LE(states[state], kComputerItemCooldownOffset,
                state == 0 ? 2 : state == 2 ? 1 : state == 3 ? 3 : 0);
            writeInt32LE(states[state], kComputerItemTargetBaseIndexOffset, 0);
        }
        if (provideCandidates) {
            writeInt32LE(states[0],
                kComputerItemSelectionSlotOverrideOffset, 0);
            writeInt32LE(states[0], kComputerItemTargetBaseIndexOffset, 0);
            writeInt32LE(states[1],
                kComputerItemSelectionSlotOverrideOffset, 0);
            writeInt32LE(states[1], kComputerItemTargetBaseIndexOffset, 2);
            writeInt32LE(states[0], kItemInventorySlotsOffset, 15);
            writeInt32LE(states[1], kItemInventorySlotsOffset, 25);
        } else {
            // The one selected item points at an occupied neutral base and
            // therefore fails IsItemUse; it must still be cleared at exit.
            writeInt32LE(states[0],
                kComputerItemSelectionSlotOverrideOffset, 0);
            writeInt32LE(states[0], kComputerItemTargetBaseIndexOffset, 1);
            writeInt32LE(states[0], kItemInventorySlotsOffset, 15);
        }
        if (runtime.mapRuntime().restoreNativeStateDataSnapshot(states) !=
                game::NativeStateDataSnapshotStatus::success ||
            runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) !=
                game::NativeBaseDataSnapshotStatus::success) {
            return false;
        }
        runtime.state().activeStateIndexA7E8 = 1;
        runtime.state().difficultyIndexA7F0 = 0;
        runtime.seedGameLocalRandom(0u);
        return true;
    };

    engine::GameEngineRuntime selected(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(configure(selected, true),
        "ComputerUseItem selection fixture imports four STATE_DATA rows, two owned bases and seed0")) {
        return false;
    }
    const auto beforeRandom = selected.copyGameLocalRandomSnapshot();
    const auto selection = selected.runNativeComputerUseItemSelectionPass();
    const auto afterRandom = selected.copyGameLocalRandomSnapshot();
    game::NativeStateDataSnapshot selectedStates{};
    if (!expect(selected.mapRuntime().copyNativeStateDataSnapshot(
                    selectedStates),
                "selected ComputerUseItem pass exports all four updated STATE_DATA rows")) {
        return false;
    }
    if (!expect(static_cast<bool>(selection)
                    && selection.candidateCount == 2
                    && selection.candidates[0].stateIndex == 0
                    && selection.candidates[1].stateIndex == 1
                    && selection.randomDrawConsumed
                    && selection.randomCandidateIndex == 0
                    && selection.selectedStateIndex == 0
                    && selection.selectedItemId == 15
                    && selection.selectedItemCategory == 5
                    && selection.selectedInventorySlot == 0
                    && selection.selectedTargetBaseIndex == 0
                    && selection.kind ==
                        engine::ComputerUseItemSelectionKind::ordinary_item_pending
                    && selection.selectedCooldown == 16
                    && selection.cooldownAfter ==
                        std::array<std::int32_t, game::kStateCount>{{16, 0, 0, 2}}
                    && selection.selectionOverridesCleared
                    && selection.itemApplicationPending
                    && selected.state().itemUseTargetBaseA888 ==
                        std::optional<std::int32_t>{0}
                    && beforeRandom.has_value()
                    && afterRandom.has_value()
                    && beforeRandom->index != afterRandom->index,
                "two valid candidates are ordered by STATE_DATA index, Random(2)=0 selects state0, resets cooldown16 and publishes Game +0xA888")) {
        return false;
    }
    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        if (!expect(readInt32LE(selectedStates[state],
                    kComputerItemSelectionSlotOverrideOffset) == -1
                    && readInt32LE(selectedStates[state],
                    kComputerItemCooldownOffset) ==
                        selection.cooldownAfter[state],
                "ComputerUseItem clears each +0x18 slot and commits each cooldown")) {
            return false;
        }
    }

    engine::GameEngineRuntime empty(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(configure(empty, false),
        "no-candidate ComputerUseItem fixture imports a selected but unavailable Shield")) {
        return false;
    }
    const auto emptyBefore = empty.copyGameLocalRandomSnapshot();
    const auto emptyResult = empty.runNativeComputerUseItemSelectionPass();
    const auto emptyAfter = empty.copyGameLocalRandomSnapshot();
    game::NativeStateDataSnapshot emptyStates{};
    if (!expect(empty.mapRuntime().copyNativeStateDataSnapshot(emptyStates),
        "no-candidate ComputerUseItem pass exports StateData after cleanup")) {
        return false;
    }
    if (!expect(static_cast<bool>(emptyResult)
                    && emptyResult.candidateCount == 0
                    && !emptyResult.randomDrawConsumed
                    && emptyResult.kind ==
                        engine::ComputerUseItemSelectionKind::none
                    && !emptyResult.itemApplicationPending
                    && emptyResult.selectionOverridesCleared
                    && emptyResult.cooldownAfter ==
                        std::array<std::int32_t, game::kStateCount>{{1, 0, 0, 2}}
                    && emptyBefore.has_value()
                    && emptyAfter.has_value()
                    && emptyBefore->index == emptyAfter->index
                    && emptyBefore->words == emptyAfter->words
                    && empty.state().itemUseTargetBaseA888 ==
                        std::optional<std::int32_t>{},
                "empty candidate list still decrements cooldowns and clears +0x18 for all four rows without consuming RNG or changing Game +0xA888")) {
        return false;
    }

    engine::GameEngineRuntime partial(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    game::StateDataItemInventorySnapshot inventories{};
    for (auto& row : inventories) row.fill(-1);
    inventories[1][0] = 1; // AI State2, category-1 item (IsItemUse is unconditional).
    auto& partialStateData = partial.mapRuntime().stateDataRuntime();
    if (!expect(partialStateData.setItemInventorySnapshot(inventories)
                    && partialStateData.setNativeComputerItemSelectionSlotOverride(1, 0)
                    && partialStateData.setNativeComputerItemCooldown(1, 0)
                    && partialStateData.setGeneralIndex(1, 1),
                "typed-only Free Map fixture owns AI inventory, General and initial selection words")) {
        return false;
    }
    partial.state().activeStateIndexA7E8 = 0;
    partial.state().difficultyIndexA7F0 = 1;
    partial.state().stateLoopGateA850 = -1;
    partial.seedGameLocalRandom(0u);
    script::ScriptEventRuntimeSnapshot scriptSnapshot{};
    partial.restoreNativeScriptEventSnapshot(scriptSnapshot);

    const auto partialResult = partial.runNativeComputerUseItemSelectionPass();
    const auto partialCooldown =
        partialStateData.nativeComputerItemCooldown(1);
    const auto partialSlot =
        partialStateData.nativeComputerItemSelectionSlotOverride(1);
    const auto begin = partial.beginNativeComputerItemUse(partialResult);
    if (!expect(static_cast<bool>(partialResult)
                    && partialResult.candidateCount == 1
                    && partialResult.selectedStateIndex == 1
                    && partialResult.selectedItemId == 1
                    && partialResult.selectedItemCategory == 1
                    && partialResult.selectedInventorySlot == 0
                    && partialResult.selectedTargetBaseIndex == -1
                    && partialResult.selectedCooldown == 12
                    && partialResult.selectionOverridesCleared
                    && partialCooldown == std::optional<std::int32_t>{12}
                    && partialSlot == std::optional<std::int32_t>{-1}
                    && static_cast<bool>(begin)
                    && begin.stateIndex == 1
                    && begin.generalId == 1
                    && partial.state().processSelector == 13,
                "the AI selection result for a non-active state enters the same ItemUsed/process13 path")) {
        return false;
    }

    class EmptyAIItemEventHost final : public script::ScriptEventPredicateHost {
    public:
        std::optional<bool> isEventAppearing(
            std::size_t,
            const script::ScriptEventDescriptorState&) const override {
            return std::nullopt;
        }
        std::optional<bool> checkOtherEventPredicate(
            std::size_t,
            const script::ScriptEventDescriptorState&,
            const script::ScriptEventCheckRequest&) const override {
            return std::nullopt;
        }
    } noEventHost;
    engine::NativeItemUsedPassResult aiUse{};
    for (int pass = 0; pass < 30; ++pass) {
        aiUse = partial.advanceNativeItemUsedPass(noEventHost);
        if (!expect(aiUse.status == engine::NativeItemUsedPassStatus::presenting
                        && aiUse.stateIndex == 1
                        && aiUse.updatePassCount == pass + 1,
                    "AI ItemUsed presentation advances through update pass30")) {
            return false;
        }
    }
    aiUse = partial.advanceNativeItemUsedPass(noEventHost);
    const auto afterAIUse =
        partialStateData.copyItemInventorySnapshot();
    const auto castRequest = partial.nativeItemEffectPresentationRequest();
    game::NativeStateDataSnapshot noRawState{};
    return expect(aiUse.status == engine::NativeItemUsedPassStatus::completed
                      && aiUse.updatePassCount == 31
                      && aiUse.eventCheck.has_value()
                      && aiUse.eventCheck->status ==
                          script::ScriptEventCheckStatus::not_found
                      && aiUse.ordinaryEffect.has_value()
                      && static_cast<bool>(*aiUse.ordinaryEffect)
                      && afterAIUse.has_value()
                      && (*afterAIUse)[1][0] == -1
                      && partialStateData.itemUseCounter(1, 1) ==
                          std::optional<std::int32_t>{14}
                      && partialStateData.processPassEffectCounter(1, 1) ==
                          std::optional<std::int32_t>{600}
                      && partial.state().processSelector == 9
                      && !partial.pendingNativeItemUse().has_value()
                      && castRequest.has_value()
                      && castRequest->selector == 1
                      && castRequest->stateIndex == 1
                      && castRequest->baseIndex == -1
                      && castRequest->generation == 1u
                      && !partial.mapRuntime().copyNativeStateDataSnapshot(noRawState)
                      && !partialStateData.hasNativeRecordSnapshot(),
                  "the 31st AI ItemUsed pass consumes only its original typed slot, applies Battle for600 and returns to process9 without a fabricated raw STATE_DATA image");
}

bool testNativeComputerTeleporterOwnsItsArmyAndUsesProcess13ThenProcess14() {
    using namespace game::base_data_native_snapshot_detail;
    using namespace game::state_data_native_snapshot_detail;

    class EmptyAIItemEventHost final : public script::ScriptEventPredicateHost {
    public:
        std::optional<bool> isEventAppearing(
            std::size_t,
            const script::ScriptEventDescriptorState&) const override {
            return std::nullopt;
        }
        std::optional<bool> checkOtherEventPredicate(
            std::size_t,
            const script::ScriptEventDescriptorState&,
            const script::ScriptEventCheckRequest&) const override {
            return std::nullopt;
        }
    } noEventHost;

    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    auto bases = makeComputerInroadBaseDataSnapshot(0u, 20, 4, 100);
    // Computer State 2 owns source Base0 with twenty soldiers and dispatch100.
    writeSignedByte(bases[0], kOwnerStateIndexOffset, 1);
    writeInt32LE(bases[0], kSoldierCountsOffset, 0);
    writeInt32LE(bases[0], kSoldierCountsOffset + 4u, 20);
    writeInt32LE(bases[0], kDispatchPoolOffset + 4u, 100);
    // Neutral destination Base1 has population4 and State2 garrison9.
    writeInt32LE(bases[1], kSoldierCountsOffset + 4u, 9);
    writeInt32LE(bases[1], kSoldierCountsOffset + 4u * 4u, 4);
    writeInt32LE(bases[1], kBattleAttackerStateOffset, -1);

    auto states = makeComputerInroadStateDataSnapshot();
    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        writeInt32LE(states[state],
            kComputerItemSelectionSlotOverrideOffset, -1);
        writeInt32LE(states[state], kComputerItemCooldownOffset, 0);
        writeInt32LE(states[state], kComputerItemTargetBaseIndexOffset, -1);
        // Destination +0x20 starts unavailable/unselected; AI must populate it.
        writeInt32LE(states[state],
            kComputerTeleporterDestinationBaseIndexOffset, -1);
        for (std::size_t slot = 0; slot < game::kItemInventorySlotCount; ++slot) {
            writeInt32LE(states[state],
                kItemInventorySlotsOffset + slot * sizeof(std::int32_t), -1);
        }
    }
    writeInt32LE(states[1], kItemInventorySlotsOffset, 16); // Teleporter tier 6
    if (!expect(runtime.mapRuntime().restoreNativeStateDataSnapshot(states) ==
                    game::NativeStateDataSnapshotStatus::success
                    && runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) ==
                    game::NativeBaseDataSnapshotStatus::success
                    && runtime.mapRuntime().restoreNativeArmyDataSnapshot(
                        emptyNativeArmySnapshot()),
                "AI Teleporter fixture imports StateData, all BaseData rows and thirty empty Army rows")) {
        return false;
    }

    runtime.state().activeStateIndexA7E8 = 0;
    runtime.state().difficultyIndexA7F0 = 0;
    runtime.state().dialogExceptionValue = 1;
    runtime.seedGameLocalRandom(0u);
    runtime.restoreNativeScriptEventSnapshot(
        script::ScriptEventRuntimeSnapshot{});
    runtime.sallyModeRuntimeState().restoreRawFields(
        game::SallyModeRawFields{0, 0u, 0, -1, -1});

    // Native updateComputer's parameterless selection pass runs before
    // per-state ComputerUseItem(state,accumulator) writes +0x18/+0x1C/+0x20.
    const auto selectionBeforeTarget =
        runtime.runNativeComputerUseItemSelectionPass();
    const auto teleporterSelection =
        runtime.runNativeComputerUseItemTeleporterPreselection(
            1, battle::NativeBattleSlice::armv7);
    const auto selectedSource =
        runtime.mapRuntime().stateDataRuntime()
            .nativeComputerItemTargetBaseIndex(1);
    const auto selectedDestination =
        runtime.mapRuntime().stateDataRuntime()
            .nativeComputerTeleporterDestinationBaseIndex(1);
    const auto selectedSlot =
        runtime.mapRuntime().stateDataRuntime()
            .nativeComputerItemSelectionSlotOverride(1);
    const auto selection = runtime.runNativeComputerUseItemSelectionPass();
    const auto begin = runtime.beginNativeComputerTeleporterItemUse(selection);
    const auto sourceGarrison =
        runtime.mapRuntime().baseRuntime().soldierSlot(0, 1);
    const auto sourceDispatch =
        runtime.mapRuntime().baseDispatchPool(0, 1);
    const auto* allocated = runtime.mapRuntime().armyRoute(0);
    const auto rawArmy = runtime.mapRuntime().armyRecordRawWords(0);
    if (!expect(static_cast<bool>(selectionBeforeTarget)
                    && selectionBeforeTarget.candidateCount == 0
                    && !selectionBeforeTarget.itemApplicationPending
                    && static_cast<bool>(teleporterSelection)
                    && teleporterSelection.decision ==
                        engine::ComputerUseItemTeleporterDecision::selected
                    && teleporterSelection.sourceBaseIndex == 0
                    && teleporterSelection.destinationBaseIndex == 1
                    && teleporterSelection.sourceSoldierCount == 20
                    && teleporterSelection.sourcePowerHalf ==
                        teleporterSelection.sourcePower / 2
                    && selectedSource == std::optional<std::int32_t>{0}
                    && selectedDestination == std::optional<std::int32_t>{1}
                    && selectedSlot == std::optional<std::int32_t>{0}
                    && static_cast<bool>(selection)
                    && selection.candidateCount == 1
                    && selection.selectedStateIndex == 1
                    && selection.selectedItemId == 16
                    && selection.selectedItemCategory == 6
                    && selection.selectedTargetBaseIndex == 0
                    && selection.kind ==
                        engine::ComputerUseItemSelectionKind::teleporter_pending
                    && static_cast<bool>(begin)
                    && begin.stateIndex == 1
                    && begin.sourceBaseIndex == 0
                    && begin.baseIndex == 1
                    && begin.armySlot == 0
                    && begin.soldierAmount == 3
                    && runtime.state().processSelector == 13
                    && runtime.state().itemUseTargetBaseA888 ==
                        std::optional<std::int32_t>{1}
                    && runtime.sallyModeRuntimeState().rawFields()
                           .teleporterArmyIndex ==
                        std::optional<std::int32_t>{0}
                    && allocated != nullptr
                    && allocated->ownerStateIndex == 1
                    && allocated->sourceBaseIndex == 0
                    && allocated->nextBaseIndex == 1
                    && allocated->soldierCount == 3
                    && rawArmy.has_value()
                    && (*rawArmy)[7] == -3
                    && sourceGarrison == std::optional<std::int32_t>{17}
                    && sourceDispatch == std::optional<std::int32_t>{97},
                "AI Teleporter uses STATE_DATA +0x1C/+0x20, GetFreeArmy, native neutral amount min(3*population/2,garrison/3), and debits source garrison/dispatch")) {
        return false;
    }

    engine::NativeItemUsedPassResult itemUsed{};
    for (int pass = 0; pass < 30; ++pass) {
        itemUsed = runtime.advanceNativeItemUsedPass(noEventHost);
        if (!expect(itemUsed.status ==
                        engine::NativeItemUsedPassStatus::presenting
                        && itemUsed.updatePassCount == pass + 1,
                    "AI Teleporter advances through all thirty ItemUsed presentation passes")) {
            return false;
        }
    }
    itemUsed = runtime.advanceNativeItemUsedPass(noEventHost);
    const auto inventory =
        runtime.mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
    if (!expect(itemUsed.status == engine::NativeItemUsedPassStatus::completed
                    && itemUsed.updatePassCount == 31
                    && itemUsed.eventCheck.has_value()
                    && itemUsed.eventCheck->status ==
                        script::ScriptEventCheckStatus::not_found
                    && itemUsed.teleporterEffect.has_value()
                    && itemUsed.teleporterEffect->sourceBaseIndex == 0
                    && itemUsed.teleporterEffect->destinationBaseIndex == 1
                    && itemUsed.teleporterEffect->armySlot == 0
                    && itemUsed.teleporterEffect->soldierAmount == 3
                    && inventory.has_value()
                    && (*inventory)[1][0] == -1
                    && runtime.state().processSelector == 14
                    && !runtime.pendingNativeItemUse().has_value(),
                "AI ItemUsed consumes its non-active original slot on pass31 and enters the common Teleporter process14 effect")) {
        return false;
    }

    const auto arrival = runtime.resolveNativeTeleporterArrival();
    const auto* resetArmy = runtime.mapRuntime().armyRoute(0);
    const auto destination =
        runtime.mapRuntime().baseRuntime().base(1);
    return expect(static_cast<bool>(arrival)
                      && arrival.status ==
                          engine::NativeTeleporterArrivalStatus::success_battle_started
                      && arrival.stateIndex == 1
                      && arrival.destinationBaseIndex == 1
                      && arrival.soldierAmount == 3
                      && destination != nullptr
                      && destination->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{1}
                      && resetArmy != nullptr
                      && resetArmy->ownerStateIndex == -1
                      && runtime.sallyModeRuntimeState().rawFields()
                             .teleporterArmyIndex ==
                          std::optional<std::int32_t>{-1}
                      && !runtime.state().itemUseTargetBaseA888.has_value()
                      && runtime.state().processSelector == 9,
                  "shared process14 arrival hands the AI temporary army to SetBattle, ArmyInit-cleans the row and clears +0xABBC");

    // A typed Free Map record without imported raw/suspend +0x20 must not
    // manufacture a destination from zero-initialized memory.
    engine::GameEngineRuntime missingDestination(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    game::StateDataItemInventorySnapshot typedInventory{};
    for (auto& row : typedInventory) row.fill(-1);
    typedInventory[1][0] = 16;
    auto& typedState = missingDestination.mapRuntime().stateDataRuntime();
    auto typedBases = makeComputerInroadBaseDataSnapshot(0u, 20, 4, 100);
    writeSignedByte(typedBases[0], kOwnerStateIndexOffset, 1);
    writeInt32LE(typedBases[0], kSoldierCountsOffset, 0);
    writeInt32LE(typedBases[0], kSoldierCountsOffset + 4u, 20);
    if (!expect(typedState.setItemInventorySnapshot(typedInventory)
                    && typedState.setGeneralIndex(1, 1)
                    && typedState.setNativeComputerItemSelectionSlotOverride(1, 0)
                    && typedState.setNativeComputerItemCooldown(1, 0)
                    && typedState.setNativeComputerItemTargetBaseIndex(1, 0)
                    && missingDestination.mapRuntime().restoreNativeBaseDataSnapshot(
                        typedBases) == game::NativeBaseDataSnapshotStatus::success
                    && missingDestination.mapRuntime().restoreNativeArmyDataSnapshot(
                        emptyNativeArmySnapshot()),
                "missing-destination AI fixture owns inventory/source and complete map/army data without a raw STATE_DATA image")) {
        return false;
    }
    missingDestination.state().activeStateIndexA7E8 = 0;
    missingDestination.state().difficultyIndexA7F0 = 0;
    missingDestination.seedGameLocalRandom(0u);
    const auto missingSelection =
        missingDestination.runNativeComputerUseItemSelectionPass();
    const auto blocked =
        missingDestination.beginNativeComputerTeleporterItemUse(missingSelection);
    return expect(static_cast<bool>(missingSelection)
                      && missingSelection.kind ==
                          engine::ComputerUseItemSelectionKind::teleporter_pending
                      && blocked.status ==
                          engine::NativeItemUseBeginStatus::teleporter_destination_unavailable
                      && missingDestination.state().processSelector == 0
                      && missingDestination.mapRuntime().armyRoute(0)->ownerStateIndex == -1
                      && missingDestination.mapRuntime().baseRuntime()
                             .soldierSlot(0, 1) ==
                          std::optional<std::int32_t>{20},
                  "unknown STATE_DATA +0x20 destination leaves the AI Teleporter unapplied without inventing target0 or debiting its source");
}

bool testNativeComputerUseItemEarlierTargetBranchesAndPriority() {
    using namespace game::base_data_native_snapshot_detail;
    using namespace game::state_data_native_snapshot_detail;

    const auto prepare = [](
        engine::GameEngineRuntime& runtime,
        game::CompleteNativeBaseDataSnapshot bases,
        game::NativeStateDataSnapshot states,
        game::NativeArmyDataSnapshot armies) {
        runtime.state().activeStateIndexA7E8 = 0;
        runtime.state().enteredStateMaskA7EC = 0x07u;
        runtime.state().difficultyIndexA7F0 = 0;
        runtime.state().ruinStateFlagsA810 =
            std::array<bool, game::kStateCount>{{false, false, false, false}};
        runtime.seedGameLocalRandom(0u);
        runtime.sallyModeRuntimeState().restoreRawFields(
            game::SallyModeRawFields{0, 0u, 0, -1, -1});
        return runtime.mapRuntime().restoreNativeStateDataSnapshot(states) ==
                game::NativeStateDataSnapshotStatus::success
            && runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) ==
                game::NativeBaseDataSnapshotStatus::success
            && runtime.mapRuntime().restoreNativeArmyDataSnapshot(armies);
    };
    const auto prepareStateData = [] {
        auto states = makeComputerInroadStateDataSnapshot();
        for (std::size_t state = 0; state < game::kStateCount; ++state) {
            writeInt32LE(states[state],
                kComputerItemSelectionSlotOverrideOffset, -1);
            writeInt32LE(states[state], kComputerItemTargetBaseIndexOffset, -1);
            writeInt32LE(states[state],
                kComputerTeleporterDestinationBaseIndexOffset, -1);
            writeInt32LE(states[state], kComputerItemCooldownOffset, 0);
            writeInt32LE(states[state], kBombTargetBaseIndexOffset, -1);
            writeInt32LE(states[state], kFieldHqBaseIndexOffset, -1);
            for (std::size_t slot = 0; slot < game::kItemInventorySlotCount; ++slot) {
                writeInt32LE(states[state],
                    kItemInventorySlotsOffset + slot * sizeof(std::int32_t), -1);
            }
        }
        return states;
    };
    const auto prepareThreeBases = [] {
        auto bases = makeComputerInroadBaseDataSnapshot(0u, 10, 1, 100);
        writeSignedByte(bases[0], kTypeIndexOffset, 1);
        writeSignedByte(bases[0], kOwnerStateIndexOffset, 1);
        writeInt32LE(bases[0], kSoldierCountsOffset, 0);
        writeInt32LE(bases[0], kSoldierCountsOffset + 4u, 10);
        writeInt32LE(bases[0], kNeighborLinksOffset, 1);
        writeInt32LE(bases[0], kNeighborLinksOffset + 4u, 2);
        writeInt32LE(bases[0], kPassabilityRulesOffset, 0);
        writeInt32LE(bases[0], kPassabilityRulesOffset + 4u, 0);

        writeSignedByte(bases[1], kTypeIndexOffset, 1);
        writeSignedByte(bases[1], kOwnerStateIndexOffset, 1);
        writeInt32LE(bases[1], kSoldierCountsOffset + 4u, 1);
        writeInt32LE(bases[1], kBattleAttackerStateOffset, -1);

        writeSignedByte(bases[2], kTypeIndexOffset, 1);
        writeSignedByte(bases[2], kOwnerStateIndexOffset, 2);
        writeInt32LE(bases[2], kSoldierCountsOffset + 2u * 4u, 100000);
        writeInt32LE(bases[2], kBattleAttackerStateOffset, -1);
        return bases;
    };

    // Category 9 is checked before category 8; category 8 overwrites the
    // earlier candidate, and both are ahead of Shield, Bomb and Teleporter.
    engine::GameEngineRuntime draftRuntime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    auto draftStates = prepareStateData();
    writeInt32LE(draftStates[1], kItemInventorySlotsOffset, 19);
    writeInt32LE(draftStates[1], kItemInventorySlotsOffset + 4u, 18);
    writeInt32LE(draftStates[1], kItemInventorySlotsOffset + 8u, 5);
    writeInt32LE(draftStates[1], kItemInventorySlotsOffset + 12u, 17);
    writeInt32LE(draftStates[1], kItemInventorySlotsOffset + 16u, 16);
    if (!expect(prepare(draftRuntime, prepareThreeBases(), draftStates,
                        emptyNativeArmySnapshot()),
                "AI item target fixture restores Draft, Field-HQ, Shield, Bomb and Teleporter inventory")) {
        return false;
    }
    const auto draft = draftRuntime.runNativeComputerUseItemTargetPreselection(
        1, battle::NativeBattleSlice::armv7);
    const auto selectedSlot = draftRuntime.mapRuntime().stateDataRuntime()
        .nativeComputerItemSelectionSlotOverride(1);
    const auto selectedTarget = draftRuntime.mapRuntime().stateDataRuntime()
        .nativeComputerItemTargetBaseIndex(1);
    const auto blockedTeleporter =
        draftRuntime.runNativeComputerUseItemTeleporterPreselection(
            1, battle::NativeBattleSlice::armv7);
    if (!expect(static_cast<bool>(draft)
                    && draft.branches[0].decision ==
                        engine::ComputerUseItemTargetBranchDecision::selected
                    && draft.branches[0].category == 8
                    && draft.branches[0].itemId == 18
                    && draft.branches[0].inventorySlot == 1
                    && draft.branches[0].candidateBaseIndex == 0
                    && draft.branches[0].targetBaseIndex == 0
                    && draft.branches[0].randomDrawConsumed
                    && draft.branches[1].decision ==
                        engine::ComputerUseItemTargetBranchDecision::blocked_by_prior_selection
                    && draft.branches[2].decision ==
                        engine::ComputerUseItemTargetBranchDecision::blocked_by_prior_selection
                    && selectedSlot == std::optional<std::int32_t>{1}
                    && selectedTarget == std::optional<std::int32_t>{0}
                    && blockedTeleporter.decision ==
                        engine::ComputerUseItemTeleporterDecision::selection_override_active,
                "AI category 8 replaces category 9, writes the selected owned base and blocks later Shield/Bomb/Teleporter lookups")) {
        return false;
    }

    // Shield wins over Bomb when both are available, based on hostile moving
    // armies targeting each owned base minus that base's GetSolPow.
    engine::GameEngineRuntime shieldRuntime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    auto shieldStates = prepareStateData();
    writeInt32LE(shieldStates[1], kItemInventorySlotsOffset, 5);
    writeInt32LE(shieldStates[1], kItemInventorySlotsOffset + 4u, 17);
    auto shieldArmies = emptyNativeArmySnapshot();
    shieldArmies[0] = game::ArmyRouteState::RawWords{{
        2, 0, 100000, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    }};
    if (!expect(prepare(shieldRuntime, prepareThreeBases(), shieldStates,
                        shieldArmies),
                "AI Shield fixture restores one hostile army aimed at the owned base")) {
        return false;
    }
    const auto shield =
        shieldRuntime.runNativeComputerUseItemTargetPreselection(
            1, battle::NativeBattleSlice::armv7);
    const auto shieldSlot = shieldRuntime.mapRuntime().stateDataRuntime()
        .nativeComputerItemSelectionSlotOverride(1);
    const auto shieldTarget = shieldRuntime.mapRuntime().stateDataRuntime()
        .nativeComputerItemTargetBaseIndex(1);
    if (!expect(static_cast<bool>(shield)
                    && shield.branches[1].decision ==
                        engine::ComputerUseItemTargetBranchDecision::selected
                    && shield.branches[1].candidateBaseIndex == 0
                    && shield.branches[1].targetBaseIndex == 0
                    && shield.branches[1].randomDrawConsumed
                    && shield.branches[2].decision ==
                        engine::ComputerUseItemTargetBranchDecision::blocked_by_prior_selection
                    && shieldSlot == std::optional<std::int32_t>{0}
                    && shieldTarget == std::optional<std::int32_t>{0},
                "AI Shield selects the owned base threatened by a hostile moving army and prevents the later Bomb lookup")) {
        return false;
    }

    // Bomb chooses the owned base with the greatest hostile adjacent-base
    // GetSolPow margin, retaining the globally strongest direction.
    engine::GameEngineRuntime bombRuntime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    auto bombStates = prepareStateData();
    writeInt32LE(bombStates[1], kItemInventorySlotsOffset, 17);
    auto bombBases = prepareThreeBases();
    // Only Base0 belongs to the AI for this case; Base1 belongs to State1.
    writeSignedByte(bombBases[1], kOwnerStateIndexOffset, 0);
    writeInt32LE(bombBases[0], kNeighborLinksOffset, 2);
    writeInt32LE(bombBases[0], kNeighborLinksOffset + 4u, -1);
    if (!expect(prepare(bombRuntime, bombBases, bombStates,
                        emptyNativeArmySnapshot()),
                "AI Bomb fixture restores a single hostile adjacent target")) {
        return false;
    }
    const auto bomb = bombRuntime.runNativeComputerUseItemTargetPreselection(
        1, battle::NativeBattleSlice::armv7);
    const auto bombSlot = bombRuntime.mapRuntime().stateDataRuntime()
        .nativeComputerItemSelectionSlotOverride(1);
    const auto bombTarget = bombRuntime.mapRuntime().stateDataRuntime()
        .nativeComputerItemTargetBaseIndex(1);
    if (!expect(static_cast<bool>(bomb)
                    && bomb.branches[2].decision ==
                        engine::ComputerUseItemTargetBranchDecision::selected
                    && bomb.branches[2].candidateBaseIndex == 0
                    && bomb.branches[2].targetBaseIndex == 2
                    && bomb.branches[2].direction == 0
                    && bomb.branches[2].randomDrawConsumed
                    && bombSlot == std::optional<std::int32_t>{0}
                    && bombTarget == std::optional<std::int32_t>{2},
                "AI Bomb selects the strongest hostile adjacent base after its Random(30) gate and writes the directional target")) {
        return false;
    }

    // The native accumulator also allows a stronger own-base GetSolPow to
    // replace the hostile neighbor candidate; that path uses direction slot 3.
    engine::GameEngineRuntime ownPowerBombRuntime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    auto ownPowerBombStates = prepareStateData();
    writeInt32LE(ownPowerBombStates[1], kItemInventorySlotsOffset, 17);
    auto ownPowerBombBases = prepareThreeBases();
    writeSignedByte(ownPowerBombBases[1], kOwnerStateIndexOffset, 0);
    writeInt32LE(ownPowerBombBases[0], kSoldierCountsOffset + 4u, 5000);
    writeInt32LE(ownPowerBombBases[0], kNeighborLinksOffset, 2);
    writeInt32LE(ownPowerBombBases[0], kNeighborLinksOffset + 4u, -1);
    writeInt32LE(ownPowerBombBases[0], kNeighborLinksOffset + 3u * 4u, 2);
    writeInt32LE(ownPowerBombBases[2], kSoldierCountsOffset + 2u * 4u, 1);
    if (!expect(prepare(ownPowerBombRuntime, ownPowerBombBases,
                        ownPowerBombStates, emptyNativeArmySnapshot()),
                "Bomb own-power fallback fixture restores a large owned garrison and valid direction-3 target")) {
        return false;
    }
    const auto ownPowerBomb =
        ownPowerBombRuntime.runNativeComputerUseItemTargetPreselection(
            1, battle::NativeBattleSlice::armv7);
    const auto ownPowerBombTarget =
        ownPowerBombRuntime.mapRuntime().stateDataRuntime()
            .nativeComputerItemTargetBaseIndex(1);
    return expect(static_cast<bool>(ownPowerBomb)
                      && ownPowerBomb.branches[2].decision ==
                          engine::ComputerUseItemTargetBranchDecision::selected
                      && ownPowerBomb.branches[2].candidateBaseIndex == 0
                      && ownPowerBomb.branches[2].direction == 3
                      && ownPowerBomb.branches[2].targetBaseIndex == 2
                      && ownPowerBombTarget == std::optional<std::int32_t>{2},
                  "AI Bomb preserves the native own-power winner and reads its fourth neighbor slot");
}

bool testNativeComputerUseItemHoldArmyCountAcceleratedBranch() {
    using namespace game::state_data_native_snapshot_detail;

    const auto configure = [](
        engine::GameEngineRuntime& runtime,
        bool holdEffectActive) {
        auto states = makeComputerInroadStateDataSnapshot();
        for (std::size_t state = 0; state < game::kStateCount; ++state) {
            writeInt32LE(states[state],
                kComputerItemSelectionSlotOverrideOffset, -1);
            writeInt32LE(states[state], kComputerItemCooldownOffset, 0);
            for (std::size_t slot = 0;
                 slot < game::kItemInventorySlotCount; ++slot) {
                writeInt32LE(states[state],
                    kItemInventorySlotsOffset + slot * sizeof(std::int32_t), -1);
            }
        }
        writeInt32LE(states[1], kItemInventorySlotsOffset, 14);
        if (holdEffectActive) {
            writeInt32LE(states[1],
                kEffectCountersOffset + 4u * sizeof(std::int32_t), 2);
        }

        auto armies = emptyNativeArmySnapshot();
        // Exactly twenty moving armies belong to State1.
        for (std::size_t slot = 0; slot < 20; ++slot) {
            armies[slot][0] = 1;
            armies[slot][7] = 0; // ARMY_DATA +0x1C >= 0
        }
        // A stopped State1 army is excluded by GetArmy.
        armies[20][0] = 1;
        armies[20][7] = -3;
        // A moving army owned by another state is also excluded.
        armies[21][0] = 2;
        armies[21][7] = 4;

        return runtime.mapRuntime().restoreNativeStateDataSnapshot(states) ==
                game::NativeStateDataSnapshotStatus::success
            && runtime.mapRuntime().restoreNativeArmyDataSnapshot(armies);
    };

    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    runtime.seedGameLocalRandom(0u);
    if (!expect(configure(runtime, false),
                "accelerated Hold fixture restores typed inventory and all 30 ARMY_DATA rows")) {
        return false;
    }
    const auto accelerated =
        runtime.runNativeComputerUseItemHoldArmyCountPreselection(1);
    const auto selectedSlot = runtime.mapRuntime().stateDataRuntime()
        .nativeComputerItemSelectionSlotOverride(1);
    if (!expect(static_cast<bool>(accelerated)
                    && accelerated.decision ==
                        engine::ComputerUseItemHoldArmyCountDecision::selected
                    && accelerated.itemId == 14
                    && accelerated.inventorySlot == 0
                    && accelerated.armyCount == 20
                    && accelerated.randomThreshold == 100
                    && accelerated.randomDrawConsumed
                    && accelerated.selectedSlotWritten
                    && selectedSlot == std::optional<std::int32_t>{0},
                "accelerated Hold uses Random(100) < 5*GetArmy(state), counting only matching-owner armies with nonnegative movement")) {
        return false;
    }

    engine::GameEngineRuntime activeEffectRuntime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    activeEffectRuntime.seedGameLocalRandom(0u);
    if (!expect(configure(activeEffectRuntime, true),
                "active-Hold fixture restores the positive +0x4C effect counter")) {
        return false;
    }
    const auto activeEffect =
        activeEffectRuntime.runNativeComputerUseItemHoldArmyCountPreselection(1);
    const auto untouchedSlot =
        activeEffectRuntime.mapRuntime().stateDataRuntime()
            .nativeComputerItemSelectionSlotOverride(1);
    return expect(static_cast<bool>(activeEffect)
                      && activeEffect.decision ==
                          engine::ComputerUseItemHoldArmyCountDecision::effect_active
                      && !activeEffect.randomDrawConsumed
                      && !activeEffect.selectedSlotWritten
                      && untouchedSlot == std::optional<std::int32_t>{-1},
                  "accelerated Hold skips GetItemIndex and Random when STATE_DATA +0x4C is already active");
}

bool testNativeComputerUseItemCombatBonusSelectionAndStrictThreshold() {
    using namespace game::state_data_native_snapshot_detail;

    const auto configure = [](
        engine::GameEngineRuntime& runtime,
        bool selectionGateActive,
        bool setInFlightArmy) {
        auto bases = makeComputerInroadBaseDataSnapshot();
        auto states = makeComputerInroadStateDataSnapshot();
        for (std::size_t state = 0; state < game::kStateCount; ++state) {
            writeInt32LE(
                states[state], kComputerItemSelectionSlotOverrideOffset, -1);
            writeInt32LE(
                states[state], kComputerItemCooldownOffset, 0);
        }
        writeInt32LE(states[0], kItemInventorySlotsOffset + 0u * 4u, 11);
        writeInt32LE(states[0], kItemInventorySlotsOffset + 1u * 4u, 12);
        writeInt32LE(states[0], kItemInventorySlotsOffset + 2u * 4u, 13);
        if (selectionGateActive) {
            writeInt32LE(states[0], kComputerItemCooldownOffset, 1);
        }

        auto armies = emptyNativeArmySnapshot();
        if (setInFlightArmy) {
            armies[0][0] = 0;
            armies[0][2] = 5;
        }
        if (runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) !=
                game::NativeBaseDataSnapshotStatus::success ||
            runtime.mapRuntime().restoreNativeStateDataSnapshot(states) !=
                game::NativeStateDataSnapshotStatus::success ||
            !runtime.mapRuntime().restoreNativeArmyDataSnapshot(armies)) {
            return false;
        }
        runtime.state().difficultyIndexA7F0 = 0;
        runtime.seedGameLocalRandom(0u);
        return true;
    };

    engine::GameEngineRuntime accepted(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(configure(accepted, false, true),
                "ComputerUseItem combat-bonus fixture imports native STATE/BASE/ARMY and seed0")) {
        return false;
    }
    const auto acceptedResult =
        accepted.runNativeComputerUseItemCombatBonus(0, 10);
    const auto acceptedSoldiers =
        accepted.mapRuntime().nativeGetSoldierCount(0);
    game::NativeStateDataSnapshot acceptedStates{};
    const auto acceptedIndex = game::getNativeItemIndex(
        accepted.mapRuntime(), 0, 11);
    if (!expect(accepted.mapRuntime().copyNativeStateDataSnapshot(
                    acceptedStates),
                "accepted combat-bonus fixture exports the raw STATE_DATA result")) {
        return false;
    }
    const auto acceptedSlot = readInt32LE(
        acceptedStates[0], kComputerItemSelectionSlotOverrideOffset);
    if (!expect(static_cast<bool>(acceptedResult)
                    && acceptedResult.candidateAvailable
                    && acceptedResult.candidateItemCategory == 1
                    && acceptedResult.candidateItemId == 11
                    && acceptedResult.candidateInventorySlot == 0
                    && acceptedResult.soldierTotal == 25
                    && acceptedSoldiers == std::optional<std::int32_t>{25}
                    && acceptedResult.scaledNumerator == 400
                    && acceptedResult.thresholdBeforeDeductions == 16
                    && acceptedResult.randomThreshold == 16
                    && acceptedResult.randomRoll == 2
                    && acceptedResult.randomDrawConsumed
                    && acceptedResult.slotOverrideWritten
                    && acceptedSlot == 0,
                "categories3/2/1 select the later category1 item, use GetSoldier=25 and write slot0 when 16>Random(100)=2")) {
        return false;
    }
    if (!expect(acceptedIndex.status ==
                    game::NativeGetItemIndexStatus::selected_slot_override_active,
                "GetItemIndex rejects a later lookup after +0x18 receives the selected raw slot")) {
        return false;
    }

    engine::GameEngineRuntime equality(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(configure(equality, false, false),
                "strict-threshold fixture imports the same item categories without in-flight troops")) {
        return false;
    }
    const auto equalityResult =
        equality.runNativeComputerUseItemCombatBonus(0, 1);
    game::NativeStateDataSnapshot equalityStates{};
    if (!expect(equality.mapRuntime().copyNativeStateDataSnapshot(
                    equalityStates),
                "strict-threshold fixture exports STATE_DATA")) {
        return false;
    }
    if (!expect(static_cast<bool>(equalityResult)
                    && equalityResult.soldierTotal == 20
                    && equalityResult.thresholdBeforeDeductions == 2
                    && equalityResult.randomRoll == 2
                    && equalityResult.randomDrawConsumed
                    && !equalityResult.slotOverrideWritten
                    && readInt32LE(
                        equalityStates[0],
                        kComputerItemSelectionSlotOverrideOffset) == -1,
                "threshold equality fails strictly and leaves STATE_DATA +0x18 unchanged")) {
        return false;
    }

    engine::GameEngineRuntime gated(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(configure(gated, true, true),
                "positive GetItemIndex gate fixture imports otherwise eligible candidates")) {
        return false;
    }
    const auto randomBefore = gated.copyGameLocalRandomSnapshot();
    const auto gatedResult =
        gated.runNativeComputerUseItemCombatBonus(0, 10);
    const auto randomAfter = gated.copyGameLocalRandomSnapshot();
    return expect(static_cast<bool>(gatedResult)
                    && !gatedResult.candidateAvailable
                    && !gatedResult.randomDrawConsumed
                    && !gatedResult.slotOverrideWritten
                    && gatedResult.lastLookupStatus ==
                        game::NativeGetItemIndexStatus::cooldown_active
                    && randomBefore.has_value()
                    && randomAfter.has_value()
                    && randomBefore->index == randomAfter->index
                    && randomBefore->words == randomAfter->words,
                "positive raw STATE_DATA +0x24 gate blocks GetItemIndex and consumes no Game RNG");
}

bool testNativeComputerRetreatEvacuatesThreatenedBaseAndRetainsOneSoldier() {
    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    const auto baseData = makeComputerRetreatBaseDataSnapshot();
    if (!expect(runtime.mapRuntime().restoreNativeBaseDataSnapshot(baseData) ==
                    game::NativeBaseDataSnapshotStatus::success,
                "ComputerRetreat fixture restores the complete BASE_DATA table")
        || !expect(runtime.mapRuntime().restoreNativeStateDataSnapshot(
                       makeComputerRetreatStateDataSnapshot()) ==
                       game::NativeStateDataSnapshotStatus::success,
                   "ComputerRetreat fixture restores STATE_DATA team/general/effect fields")
        || !expect(runtime.mapRuntime().restoreNativeArmyDataSnapshot(
                       emptyNativeArmySnapshot()),
                   "ComputerRetreat fixture restores thirty empty ARMY_DATA rows")) {
        return false;
    }

    runtime.state().enteredStateMaskA7EC = 0x03u;
    runtime.state().activeStateIndexA7E8 = 1;
    runtime.state().difficultyIndexA7F0 = 0;
    runtime.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{false, false, false, false}};
    runtime.sallyModeRuntimeState().restoreRawFields(
        {-1, static_cast<std::uint8_t>(0), 0, -1, -1});
    script::ScriptEventRuntimeSnapshot idleScript{};
    idleScript.queue.activeEventIndex = -1;
    idleScript.queue.deferredStartIndex = -1;
    runtime.restoreNativeScriptEventSnapshot(idleScript);
    runtime.seedGameLocalRandom(0u);

    const auto sourcePower = runtime.getNativeBaseSolPow(
        0, 0, battle::NativeBattleSlice::armv7);
    if (!expect(static_cast<bool>(sourcePower)
                    && sourcePower.value + 2 < 0,
                "fixture source is below the native GetBaseSolPow + own-garrison retreat threshold")) {
        return false;
    }

    RecordingGameEngineScriptEventHost eventHost;
    const auto result = runtime.runNativeComputerRetreat(
        0, battle::NativeBattleSlice::armv7, eventHost);
    const auto sourceGarrison = runtime.mapRuntime().baseSoldierSlot(0, 0);
    const auto dispatchPool = runtime.mapRuntime().baseDispatchPool(0, 0);
    const auto reserved = runtime.mapRuntime().isDirectionReserved(0, 0, 0);
    const auto* army = runtime.mapRuntime().armyRoute(0);
    const auto script = runtime.copyNativeScriptEventSnapshot();

    return expect(static_cast<bool>(result)
                      && result.ownedBaseCandidateCount == 3
                      && result.sendCount == 1
                      && result.randomGateCount == 1
                      && result.randomDrawCount == 1
                      && result.randomRolls[0] == 2,
                  "Retreat visits its owner list in order, passes the raw +0x10 threshold and stops drawing after the army limit closes")
        && expect(result.sends[0].sourceBaseIndex == 0
                      && result.sends[0].destinationBaseIndex == 1
                      && result.sends[0].direction == 0
                      && result.sends[0].sourcePower == sourcePower.value
                      && result.sends[0].destinationPower > 0
                      && result.sends[0].randomThreshold == 6
                      && result.sends[0].soldierAmount == 1,
                  "Retreat selects the strongest friendly destination and preserves direction-0 on equal GetBaseSolPow scores")
        && expect(sourceGarrison == std::optional<std::int32_t>{1}
                      && dispatchPool == std::optional<std::int32_t>{99},
                  "ComputerRetreat leaves one soldier at the attacked source and relies on SetArmyMove for exactly one dispatch-pool debit")
        && expect(army != nullptr
                      && army->ownerStateIndex == 0
                      && army->importantBaseIndex == -1
                      && army->soldierCount == 1
                      && army->sourceBaseIndex == 0
                      && army->nextBaseIndex == 1
                      && army->chainIndex == 0
                      && reserved == std::optional<bool>{true},
                  "Retreat initializes the ARMY_DATA row, route chain and source reservation")
        && expect(result.sends[0].eventCheck.has_value()
                      && result.sends[0].eventCheck->status ==
                          script::ScriptEventCheckStatus::not_found
                      && script.has_value()
                      && result.finalInFlightArmyCount == 1,
                  "SetArmyMove's EventCheck(2,2) runs before the next owner-list army-limit check")
        && expect(result.sortedArmyRefreshPending
                      && result.sends[0].sortedArmyRefreshPending,
                  "the game-state send is committed while the still-unported updateSortedArmyData projection is explicitly surfaced");
}

bool testNativeComputerUseItemHoldPreselectionUsesOtherUnheldHostileArmies() {
    using namespace game::base_data_native_snapshot_detail;
    using namespace game::state_data_native_snapshot_detail;

    const auto configure = [](
        engine::GameEngineRuntime& runtime,
        std::int32_t turnCount,
        bool provideHostileArmy) {
        auto bases = makeComputerInroadBaseDataSnapshot();
        auto states = makeComputerInroadStateDataSnapshot();
        for (std::size_t state = 0; state < game::kStateCount; ++state) {
            writeInt32LE(
                states[state], kComputerItemSelectionSlotOverrideOffset, -1);
            writeInt32LE(states[state], kComputerItemCooldownOffset, 0);
            writeInt32LE(states[state], kEffectCountersOffset + 4u * 4u, 0);
        }

        // State 0 owns the Hold item in raw inventory slot 0. State 2 is allied
        // with state 0; state 3 is hostile but already has Hold active.
        writeInt32LE(states[0], kTeamIndexOffset, 0);
        writeInt32LE(states[1], kTeamIndexOffset, 1);
        writeInt32LE(states[2], kTeamIndexOffset, 0);
        writeInt32LE(states[3], kTeamIndexOffset, 3);
        writeInt32LE(states[0], kItemInventorySlotsOffset, 14);
        writeInt32LE(states[3], kEffectCountersOffset + 4u * 4u, 1);

        auto armies = emptyNativeArmySnapshot();
        armies[0][0] = 0; // the acting state's own army is excluded
        armies[1][0] = 1;
        armies[2][0] = 1; // two in-flight hostile armies contribute
        armies[3][0] = 2; // union army is excluded
        armies[4][0] = 3;
        armies[5][0] = 3;
        armies[6][0] = 3; // hostile state with Hold active is excluded
        for (std::size_t row = 0; row < armies.size(); ++row) {
            armies[row][7] = 0; // nonnegative ARMY_DATA +0x1C
        }
        if (!provideHostileArmy) {
            armies[1][0] = -1;
            armies[2][0] = -1;
        }

        if (runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) !=
                game::NativeBaseDataSnapshotStatus::success ||
            runtime.mapRuntime().restoreNativeStateDataSnapshot(states) !=
                game::NativeStateDataSnapshotStatus::success ||
            !runtime.mapRuntime().restoreNativeArmyDataSnapshot(armies)) {
            return false;
        }
        runtime.state().turnCountA7F8 = turnCount;
        runtime.state().difficultyIndexA7F0 = 2;
        runtime.state().activeStateIndexA7E8 = 0;
        runtime.state().enteredStateMaskA7EC = 0x0Fu;
        runtime.state().ruinStateFlagsA810 =
            std::array<bool, game::kStateCount>{{false, false, false, false}};
        runtime.seedGameLocalRandom(0u);
        return true;
    };

    engine::GameEngineRuntime offCadence(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(configure(offCadence, 6, true),
                "off-cadence Hold fixture imports eligible inventory and hostile armies")) {
        return false;
    }
    offCadence.state().gameUpdateCounterA690 = 1;
    const auto offCadenceRandomBefore = offCadence.copyGameLocalRandomSnapshot();
    const auto offCadenceResult =
        offCadence.runNativeComputerUseItemHoldPreselection(0, 1);
    const auto offCadenceRandomAfter = offCadence.copyGameLocalRandomSnapshot();
    game::NativeStateDataSnapshot offCadenceStates{};
    if (!expect(offCadence.mapRuntime().copyNativeStateDataSnapshot(
                    offCadenceStates),
                "off-cadence Hold preselection exports STATE_DATA")) {
        return false;
    }
    if (!expect(static_cast<bool>(offCadenceResult)
                    && !offCadenceResult.invocationCadencePassed
                    && offCadenceResult.decision ==
                        engine::ComputerUseItemHoldDecision::skipped_by_native_cadence
                    && offCadenceResult.gameUpdateCounter == 1
                    && offCadenceResult.managerFramesPerSecond == 1
                    && offCadenceResult.cadenceDivisor == 3
                    && offCadenceResult.cadenceRemainder == 1
                    && !offCadenceResult.randomDrawConsumed
                    && readInt32LE(
                        offCadenceStates[0], kComputerItemSelectionSlotOverrideOffset) == -1
                    && offCadenceRandomBefore.has_value()
                    && offCadenceRandomAfter.has_value()
                    && offCadenceRandomBefore->index == offCadenceRandomAfter->index
                    && offCadenceRandomBefore->words == offCadenceRandomAfter->words,
                "ComputerUseItem(state,int) is gated by A690 modulo FPS*(5-difficulty) before GetItemIndex or RNG")) {
        return false;
    }

    engine::GameEngineRuntime selected(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(configure(selected, 6, true),
                "Hold fixture imports raw state, army, turn, difficulty and Game RNG")) {
        return false;
    }
    const auto beforeRandom = selected.copyGameLocalRandomSnapshot();
    const auto result =
        selected.runNativeComputerUseItemHoldPreselection(0, 1);
    const auto afterRandom = selected.copyGameLocalRandomSnapshot();
    game::NativeStateDataSnapshot selectedStates{};
    if (!expect(selected.mapRuntime().copyNativeStateDataSnapshot(
                    selectedStates),
                "Hold preselection exports STATE_DATA after its slot write")) {
        return false;
    }
    const auto selectedSlot = readInt32LE(
        selectedStates[0], kComputerItemSelectionSlotOverrideOffset);
    if (!expect(static_cast<bool>(result)
                    && result.decision ==
                        engine::ComputerUseItemHoldDecision::selected
                    && result.turnCount == 6
                    && result.difficultyIndex == 2
                    && result.invocationCadencePassed
                    && result.cadenceDivisor == 3
                    && result.cadenceRemainder == 0
                    && result.holdInventorySlot == 0
                    && result.qualifyingStateMask == (1u << 1u)
                    && result.qualifyingInFlightArmyCount == 2
                    && result.inFlightArmyCounts ==
                        std::array<std::int32_t, game::kStateCount>{{0, 2, 0, 0}}
                    && result.randomRoll == 0
                    && result.randomDrawConsumed
                    && result.slotOverrideWritten
                    && selectedSlot == 0
                    && beforeRandom.has_value()
                    && afterRandom.has_value()
                    && beforeRandom->index != afterRandom->index,
                "Hold selects slot0 only when hostile unheld in-flight armies exceed Random(difficulty)")) {
        return false;
    }

    engine::GameEngineRuntime turnGated(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(configure(turnGated, 5, true),
                "turn-count Hold gate fixture imports otherwise eligible armies")) {
        return false;
    }
    const auto gatedRandomBefore = turnGated.copyGameLocalRandomSnapshot();
    const auto gated = turnGated.runNativeComputerUseItemHoldPreselection(0, 1);
    const auto gatedRandomAfter = turnGated.copyGameLocalRandomSnapshot();
    game::NativeStateDataSnapshot gatedStates{};
    if (!expect(turnGated.mapRuntime().copyNativeStateDataSnapshot(gatedStates),
                "turn-count Hold gate exports STATE_DATA")) {
        return false;
    }
    if (!expect(static_cast<bool>(gated)
                    && gated.decision ==
                        engine::ComputerUseItemHoldDecision::skipped_turn_count_gate
                    && !gated.randomDrawConsumed
                    && readInt32LE(
                        gatedStates[0], kComputerItemSelectionSlotOverrideOffset) == -1
                    && gatedRandomBefore.has_value()
                    && gatedRandomAfter.has_value()
                    && gatedRandomBefore->index == gatedRandomAfter->index
                    && gatedRandomBefore->words == gatedRandomAfter->words,
                "Hold preselection is closed through turn5 without touching Game RNG or +0x18")) {
        return false;
    }

    engine::GameEngineRuntime rejected(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(configure(rejected, 6, false),
                "Hold probability rejection fixture has no eligible hostile armies")) {
        return false;
    }
    const auto rejectedResult =
        rejected.runNativeComputerUseItemHoldPreselection(0, 1);
    game::NativeStateDataSnapshot rejectedStates{};
    if (!expect(rejected.mapRuntime().copyNativeStateDataSnapshot(rejectedStates),
                "rejected Hold preselection exports STATE_DATA")) {
        return false;
    }
    return expect(static_cast<bool>(rejectedResult)
                    && rejectedResult.decision ==
                        engine::ComputerUseItemHoldDecision::random_threshold_rejected
                    && rejectedResult.qualifyingInFlightArmyCount == 0
                    && rejectedResult.randomRoll == 0
                    && rejectedResult.randomDrawConsumed
                    && !rejectedResult.slotOverrideWritten
                    && readInt32LE(
                        rejectedStates[0], kComputerItemSelectionSlotOverrideOffset) == -1,
                "Hold still consumes Random(difficulty) with zero qualifying armies and uses strict total>roll");
}

bool testNativeComputerRetreatConsumesRandomBeforeAttackerMarker() {
    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    auto baseData = makeComputerRetreatBaseDataSnapshot();
    using namespace game::base_data_native_snapshot_detail;
    writeInt32LE(baseData[0], kBattleAttackerStateOffset, -1);
    if (!expect(runtime.mapRuntime().restoreNativeBaseDataSnapshot(baseData) ==
                    game::NativeBaseDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeStateDataSnapshot(
                       makeComputerRetreatStateDataSnapshot()) ==
                       game::NativeStateDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeArmyDataSnapshot(
                       emptyNativeArmySnapshot()),
                "ComputerRetreat random-order fixture imports native BASE/STATE/ARMY tables")) {
        return false;
    }

    runtime.state().enteredStateMaskA7EC = 0x03u;
    runtime.state().activeStateIndexA7E8 = 1;
    runtime.state().difficultyIndexA7F0 = 1;
    runtime.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{false, false, false, false}};
    runtime.sallyModeRuntimeState().restoreRawFields(
        {-1, static_cast<std::uint8_t>(0), 0, -1, -1});
    script::ScriptEventRuntimeSnapshot idleScript{};
    idleScript.queue.activeEventIndex = -1;
    idleScript.queue.deferredStartIndex = -1;
    runtime.restoreNativeScriptEventSnapshot(idleScript);
    runtime.seedGameLocalRandom(0u);
    const auto before = runtime.copyGameLocalRandomSnapshot();

    RecordingGameEngineScriptEventHost eventHost;
    const auto result = runtime.runNativeComputerRetreat(
        0, battle::NativeBattleSlice::armv7, eventHost);
    const auto after = runtime.copyGameLocalRandomSnapshot();

    return expect(static_cast<bool>(result)
                      && result.ownedBaseCandidateCount == 3
                      && result.randomGateCount == 3
                      && result.randomDrawCount == 3
                      && result.sendCount == 0,
                  "Random(200) is consumed for every eligible owned base before checking whether +0x1C is -1")
        && expect(before.has_value() && after.has_value()
                      && (before->index != after->index ||
                          before->words != after->words),
                  "non-attacked owned-base candidates still advance the Game-local MT stream");
}

bool testNativeComputerInroadScoresAndDispatchesOneArmy() {
    auto configure = [](
        engine::GameEngineRuntime& runtime,
        std::uint32_t targetFlags,
        std::int32_t sourceBattleMarker,
        game::NativeArmyDataSnapshot armies) -> bool {
        using namespace game::base_data_native_snapshot_detail;
        auto baseData = makeComputerInroadBaseDataSnapshot(targetFlags);
        writeInt32LE(baseData[0], kBattleAttackerStateOffset,
            sourceBattleMarker);
        if (runtime.mapRuntime().restoreNativeStateDataSnapshot(
                makeComputerInroadStateDataSnapshot()) !=
                game::NativeStateDataSnapshotStatus::success) {
            return false;
        }
        if (runtime.mapRuntime().restoreNativeBaseDataSnapshot(baseData) !=
                game::NativeBaseDataSnapshotStatus::success) {
            return false;
        }
        if (!runtime.mapRuntime().restoreNativeArmyDataSnapshot(armies)) {
            return false;
        }
        runtime.state().enteredStateMaskA7EC = 0x03u;
        runtime.state().activeStateIndexA7E8 = 1;
        runtime.state().difficultyIndexA7F0 = 2;
        runtime.state().ruinStateFlagsA810 =
            std::array<bool, game::kStateCount>{{false, false, false, false}};
        runtime.state().stateLoopGateA850 = -1;
        runtime.state().turnCountA7F8 = 0;
        runtime.sallyModeRuntimeState().restoreRawFields(
            {-1, static_cast<std::uint8_t>(0), 0, -1, -1});
        script::ScriptEventRuntimeSnapshot events{};
        events.queue.activeEventIndex = -1;
        events.queue.deferredStartIndex = -1;
        runtime.restoreNativeScriptEventSnapshot(events);
        runtime.seedGameLocalRandom(5489u);
        return true;
    };

    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(configure(runtime, 0u, -1, emptyNativeArmySnapshot()),
                "ComputerInroad fixture imports full BASE_DATA/STATE_DATA/ARMY_DATA and owned Game inputs")) {
        return false;
    }

    RecordingGameEngineScriptEventHost eventHost;
    const auto result = runtime.runNativeComputerInroad(
        0, battle::NativeBattleSlice::armv7, eventHost);
    const auto sourceGarrison = runtime.mapRuntime().baseSoldierSlot(0, 0);
    const auto dispatchPool = runtime.mapRuntime().baseDispatchPool(0, 0);
    const game::ArmyRouteState* army = runtime.mapRuntime().armyRoute(0);
    const auto script = runtime.copyNativeScriptEventSnapshot();

    return expect(static_cast<bool>(result)
                      && result.dispatched
                      && result.status == engine::ComputerInroadStatus::success,
                  "ComputerInroad completes its owned-state scoring and SetArmyMove send")
        && expect(result.candidateCount == 1u
                      && result.candidateBaseIndices[0] == 0
                      && result.candidateScores[0] > 0
                      && result.selectedSourceBase == 0
                      && result.selectedTargetBase == 1
                      && result.selectedDirection == 0
                      && result.selectedRouteSurplus > 1,
                  "ComputerInroad keeps BASE_DATA order and selects the only positive native route score")
        && expect(result.freeArmySlot == std::optional<std::size_t>{0u}
                      && result.inFlightArmyCount == 0
                      && result.soldierAmount > 0
                      && result.destinationPower == 1
                      && result.randomBound == 5
                      && result.randomDrawConsumed,
                  "GetFreeArmy/GetArmy, GetBaseSolPow amount formula and one Game-local Random(q) draw match the fixture")
        && expect(sourceGarrison ==
                          std::optional<std::int32_t>{20 - result.soldierAmount}
                      && dispatchPool ==
                          std::optional<std::int32_t>{100 - 2 * result.soldierAmount},
                  "ComputerInroad pre-debits the garrison and dispatch pool, then SetArmyMove debits +0x8C a second time")
        && expect(army != nullptr
                      && army->ownerStateIndex == 0
                      && army->importantBaseIndex == -1
                      && army->soldierCount == result.soldierAmount
                      && army->sourceBaseIndex == 0
                      && army->nextBaseIndex == 1
                      && army->chainIndex == 0,
                  "SetArmyMove writes the ARMY_DATA row, route reservation, next base and chain direction")
        && expect(result.eventCheck.has_value()
                      && result.eventCheck->status ==
                          script::ScriptEventCheckStatus::not_found
                      && script.has_value(),
                  "ComputerInroad invokes the shared EventCheck(2,2,mainHead,state) after route setup");
}

bool testNativeCannonTargetMaskAndTurnEndPass() {
    using namespace game::base_data_native_snapshot_detail;
    using namespace game::state_data_native_snapshot_detail;

    auto bases = makeComputerInroadBaseDataSnapshot();
    // Clear the two helper bases. The fixture then contains only explicit
    // positions from the recovered native Cannon mask.
    for (const std::size_t index : {0u, 1u}) {
        writeSignedByte(bases[index], kTypeIndexOffset, -1);
        writeSignedByte(bases[index], kOwnerStateIndexOffset, -1);
    }

    // A row-4 Cannon has these eight mask positions in native scan order:
    // 24, 34, 42, 43, 45, 46, 54, 64.
    writeSignedByte(bases[44], kTypeIndexOffset, 4);
    writeSignedByte(bases[44], kOwnerStateIndexOffset, 0);
    writeInt32LE(bases[44], kTurnEndCounterOffset, 0);
    writeInt32LE(bases[44], kCannonTargetOffset, 77);

    // Enemy, same-owner, allied, unowned, enemy, empty, enemy, enemy.
    writeSignedByte(bases[24], kTypeIndexOffset, 1);
    writeSignedByte(bases[24], kOwnerStateIndexOffset, 1);

    writeSignedByte(bases[34], kTypeIndexOffset, 1);
    writeSignedByte(bases[34], kOwnerStateIndexOffset, 0);

    writeSignedByte(bases[42], kTypeIndexOffset, 1);
    writeSignedByte(bases[42], kOwnerStateIndexOffset, 2);

    writeSignedByte(bases[43], kTypeIndexOffset, 1);
    writeSignedByte(bases[43], kOwnerStateIndexOffset, -1);

    writeSignedByte(bases[45], kTypeIndexOffset, 1);
    writeSignedByte(bases[45], kOwnerStateIndexOffset, 3);

    // Base46 remains empty.
    writeSignedByte(bases[54], kTypeIndexOffset, 1);
    writeSignedByte(bases[54], kOwnerStateIndexOffset, 1);

    writeSignedByte(bases[64], kTypeIndexOffset, 1);
    writeSignedByte(bases[64], kOwnerStateIndexOffset, -1);

    // This hostile base is outside the Cannon's 7x7 mask.
    writeSignedByte(bases[33], kTypeIndexOffset, 1);
    writeSignedByte(bases[33], kOwnerStateIndexOffset, 1);

    // A second top-edge Cannon demonstrates signed +0x24 gating: -2 -> -1
    // is retained and its previously stored +0x28 value must not be changed.
    writeSignedByte(bases[1], kTypeIndexOffset, 4);
    writeSignedByte(bases[1], kOwnerStateIndexOffset, 0);
    writeInt32LE(bases[1], kTurnEndCounterOffset, -2);
    writeInt32LE(bases[1], kCannonTargetOffset, 55);

    auto states = makeComputerInroadStateDataSnapshot();
    writeInt32LE(states[2], kTeamIndexOffset, 0);

    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(runtime.mapRuntime().restoreNativeStateDataSnapshot(states) ==
                    game::NativeStateDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) ==
                    game::NativeBaseDataSnapshotStatus::success,
                "Cannon fixture imports the native team and BASE_DATA records")) {
        return false;
    }
    runtime.seedGameLocalRandom(5489u);

    std::int32_t callbackCount = 0;
    std::int32_t callbackBound = 0;
    const auto selected = game::nativeGetBombardTarget(
        runtime.mapRuntime(), 44,
        [&callbackCount, &callbackBound](
            std::int32_t bound) -> std::optional<std::int32_t> {
            ++callbackCount;
            callbackBound = bound;
            return 2;
        });
    const std::array<std::int32_t, 3> expectedCandidates{{
        24, 45, 54
    }};
    if (!static_cast<bool>(selected) ||
        selected.candidateCount != expectedCandidates.size() ||
        !std::equal(expectedCandidates.begin(), expectedCandidates.end(),
                    selected.candidateBaseIndices.begin()) ||
        selected.randomBound != 3 || selected.randomRoll != 2 ||
        selected.selectedTargetBaseIndex != 54 ||
        !selected.randomDrawConsumed || callbackCount != 1 ||
        callbackBound != 3) {
        std::cerr << "[DEBUG] Cannon target status="
                  << static_cast<int>(selected.status)
                  << " candidates=" << selected.candidateCount << " [";
        for (std::size_t i = 0; i < selected.candidateCount; ++i) {
            if (i != 0u) std::cerr << ",";
            std::cerr << selected.candidateBaseIndices[i];
        }
        std::cerr << "] bound=" << selected.randomBound
                  << " roll=" << selected.randomRoll
                  << " selected=" << selected.selectedTargetBaseIndex
                  << " calls=" << callbackCount
                  << " callbackBound=" << callbackBound << "\\n";
    }
    if (!expect(static_cast<bool>(selected)
                    && selected.candidateCount == expectedCandidates.size()
                    && std::equal(
                        expectedCandidates.begin(), expectedCandidates.end(),
                        selected.candidateBaseIndices.begin())
                    && selected.randomBound == 3
                    && selected.randomRoll == 2
                    && selected.selectedTargetBaseIndex == 54
                    && selected.randomDrawConsumed
                    && callbackCount == 1
                    && callbackBound == 3,
                "GetBombardTarget scans the exact eight cells, excludes unowned rows and same-owner/allied/empty/outside-mask rows, then draws once")) {
        return false;
    }

    const auto pass = runtime.runNativeCannonTurnEndTargetPass();
    const auto* topEdge = runtime.mapRuntime().baseRuntime().base(1);
    const auto* cannon = runtime.mapRuntime().baseRuntime().base(44);
    if (!expect(static_cast<bool>(pass)
                    && pass.cannonSourceCount == 2u
                    && pass.targetSelectionCount == 1u
                    && pass.selectedTargetCount == 1u
                    && pass.sources[0].sourceBaseIndex == 1
                    && pass.sources[0].counterBefore == -2
                    && pass.sources[0].counterAfter == -1
                    && !pass.sources[0].targetSelectionTriggered
                    && pass.sources[1].sourceBaseIndex == 44
                    && pass.sources[1].counterBefore == 0
                    && pass.sources[1].counterAfter == 0
                    && pass.sources[1].targetSelectionTriggered,
                "turnEndBombard scans Cannon rows in ascending BASE_DATA order and applies the signed +0x24 gate")) {
        return false;
    }

    const auto randomState = runtime.copyGameLocalRandomSnapshot();
    const auto cannonTarget = cannon == nullptr
        ? std::optional<std::int32_t>{}
        : cannon->cannonTargetIndex28;
    const auto topTarget = topEdge == nullptr
        ? std::optional<std::int32_t>{}
        : topEdge->cannonTargetIndex28;
    return expect(topEdge != nullptr
                  && topEdge->turnEndCounter24 ==
                      std::optional<std::int32_t>{-1}
                  && topTarget == std::optional<std::int32_t>{55},
                  "nonpositive increment leaves Cannon target +0x28 untouched")
        && expect(cannon != nullptr
                  && cannon->turnEndCounter24 ==
                      std::optional<std::int32_t>{0}
                  && cannonTarget.has_value()
                  && *cannonTarget == pass.sources[1].target.selectedTargetBaseIndex
                  && cannonTarget != std::optional<std::int32_t>{77},
                  "positive counter resets to zero and commits the selected target to BASE_DATA +0x28")
        && expect(randomState.has_value()
                  && pass.sources[1].target.randomDrawConsumed
                  && pass.sources[1].target.randomBound == 3,
                  "engine-owned Cannon target selection consumes the native Game RNG once for the candidate vector");
}

bool testNativeComputerInroadHonorsTargetFlagsAndAttackAccumulator() {
    auto configure = [](
        engine::GameEngineRuntime& runtime,
        std::uint32_t targetFlags,
        std::int32_t sourceBattleMarker) -> bool {
        using namespace game::base_data_native_snapshot_detail;
        auto baseData = makeComputerInroadBaseDataSnapshot(targetFlags);
        writeInt32LE(baseData[0], kBattleAttackerStateOffset,
            sourceBattleMarker);
        if (runtime.mapRuntime().restoreNativeStateDataSnapshot(
                makeComputerInroadStateDataSnapshot()) !=
                game::NativeStateDataSnapshotStatus::success ||
            runtime.mapRuntime().restoreNativeBaseDataSnapshot(baseData) !=
                game::NativeBaseDataSnapshotStatus::success ||
            !runtime.mapRuntime().restoreNativeArmyDataSnapshot(
                emptyNativeArmySnapshot())) {
            return false;
        }
        runtime.state().enteredStateMaskA7EC = 0x03u;
        runtime.state().activeStateIndexA7E8 = 1;
        runtime.state().difficultyIndexA7F0 = 2;
        runtime.state().ruinStateFlagsA810 =
            std::array<bool, game::kStateCount>{{false, false, false, false}};
        runtime.state().stateLoopGateA850 = -1;
        runtime.state().turnCountA7F8 = 0;
        runtime.sallyModeRuntimeState().restoreRawFields(
            {-1, static_cast<std::uint8_t>(0), 0, -1, -1});
        script::ScriptEventRuntimeSnapshot events{};
        events.queue.activeEventIndex = -1;
        events.queue.deferredStartIndex = -1;
        runtime.restoreNativeScriptEventSnapshot(events);
        runtime.seedGameLocalRandom(5489u);
        return true;
    };

    engine::GameEngineRuntime excluded(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(configure(excluded, 0x02u, -1),
                "ComputerInroad target-flag fixture imports complete native state")) {
        return false;
    }
    const auto beforeExcluded = excluded.copyGameLocalRandomSnapshot();
    RecordingGameEngineScriptEventHost excludedHost;
    const auto excludedResult = excluded.runNativeComputerInroad(
        0, battle::NativeBattleSlice::armv7, excludedHost);
    const auto afterExcluded = excluded.copyGameLocalRandomSnapshot();
    if (!expect(static_cast<bool>(excludedResult)
                    && !excludedResult.dispatched
                    && excludedResult.selectedSourceBase == -1
                    && excludedResult.candidateScores[0] == 0
                    && beforeExcluded.has_value()
                    && afterExcluded.has_value()
                    && beforeExcluded->index == afterExcluded->index
                    && beforeExcluded->words == afterExcluded->words,
                "BASE_DATA +0x2C bit 0x02 excludes a target before selection and consumes no RNG")) {
        return false;
    }

    engine::GameEngineRuntime inBattle(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(configure(inBattle, 0u, 1),
                "ComputerInroad attack-marker fixture imports complete native state")) {
        return false;
    }
    const auto beforeBattle = inBattle.copyGameLocalRandomSnapshot();
    RecordingGameEngineScriptEventHost battleHost;
    const auto battleResult = inBattle.runNativeComputerInroad(
        0, battle::NativeBattleSlice::armv7, battleHost);
    const auto afterBattle = inBattle.copyGameLocalRandomSnapshot();
    return expect(static_cast<bool>(battleResult)
                      && !battleResult.dispatched
                      && battleResult.accumulatedAttackGarrison == 20
                      && battleResult.selectedSourceBase == -1
                      && beforeBattle.has_value()
                      && afterBattle.has_value()
                      && beforeBattle->index == afterBattle->index
                      && beforeBattle->words == afterBattle->words,
                  "bases with BASE_DATA +0x1C != -1 add their garrison to ComputerUseItem's accumulator and skip route scoring");
}


bool testNativeCannonBombardResolvesCasualtiesAndConsumesPendingTarget() {
    using namespace game::base_data_native_snapshot_detail;
    using namespace game::state_data_native_snapshot_detail;

    auto bases = makeComputerInroadBaseDataSnapshot();
    // Source Cannon 0 targets enemy base 1.
    writeSignedByte(bases[0], kTypeIndexOffset, 4);
    writeSignedByte(bases[0], kOwnerStateIndexOffset, 0);
    writeInt32LE(bases[0], kCannonTargetOffset, 1);
    writeInt32LE(bases[1], kTypeIndexOffset, 1);
    writeSignedByte(bases[1], kOwnerStateIndexOffset, 1);
    writeInt32LE(bases[1], kSoldierCountsOffset + 1u * 4u, 20);
    writeInt32LE(bases[1], kDispatchPoolOffset + 1u * 4u, 20);

    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    auto states = makeComputerInroadStateDataSnapshot();
    if (!expect(runtime.mapRuntime().restoreNativeStateDataSnapshot(states) ==
                    game::NativeStateDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) ==
                    game::NativeBaseDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeArmyDataSnapshot(
                    emptyNativeArmySnapshot()),
                "Cannon bombard fixture imports complete BASE/STATE/ARMY snapshots")) {
        return false;
    }

    runtime.state().activeStateIndexA7E8 = 0;
    runtime.state().enteredStateMaskA7EC = 0x0Fu;
    runtime.sallyModeRuntimeState().restoreRawFields({
        -1, static_cast<std::uint8_t>(0), 0, -1, -1
    });
    runtime.bombItemRuntimeState().restoreRawFields({
        static_cast<std::uint8_t>(0),
        std::array<std::int32_t, 2>{{0, 0}},
        -1
    });
    runtime.seedGameLocalRandom(5489u);

    const auto resolved = runtime.runNativeCannonBombardResolvePass(
        battle::NativeBattleSlice::armv7);
    const auto* source = runtime.mapRuntime().baseRuntime().base(0);
    const auto* target = runtime.mapRuntime().baseRuntime().base(1);
    const auto counters = runtime.bombItemRuntimeState().rawFields().lossCounters;
    const auto& details = resolved.targets[0];

    return expect(static_cast<bool>(resolved)
                  && resolved.pendingTargetCount == 1u
                  && resolved.resolvedTargetCount == 1u
                  && resolved.totalRandomDraws == 5u
                  && details.sampleCount == 5
                  && details.attackChancePercent == 40
                  && details.hitCount > 0
                  && details.targetGarrisonLoss == details.hitCount
                  && details.targetSoldiersAfter ==
                      details.targetSoldiersBefore - details.hitCount,
                  "native bombard resolves five Game-RNG trials using GetUpParam chance and applies the hit count")
        && expect(source != nullptr
                  && source->cannonTargetIndex28 ==
                      std::optional<std::int32_t>{-1}
                  && details.targetCleared,
                  "BombardFunc consumes the pending Cannon BASE_DATA +0x28 target")
        && expect(target != nullptr
                  && target->soldierCounts[1] ==
                      std::optional<std::int32_t>{details.targetSoldiersAfter}
                  && runtime.mapRuntime().baseDispatchPool(1, 1) ==
                      std::optional<std::int32_t>{
                          20 - details.targetGarrisonLoss},
                  "Cannon hits debit both the target garrison and dispatch pool")
        && expect(counters.has_value()
                  && (*counters)[0] == details.targetGarrisonLoss
                  && (*counters)[1] == 0,
                  "active Cannon owner loss is accumulated in Game +0xA808");
}

bool testNativeCannonBombardSpillsCasualtiesIntoActiveSallyArmy() {
    using namespace game::base_data_native_snapshot_detail;
    using namespace game::state_data_native_snapshot_detail;

    auto bases = makeComputerInroadBaseDataSnapshot();
    // The enemy Cannon targets an active-state Sally Base with only two
    // garrison soldiers and one soldier in the provisional ARMY_DATA row.
    writeSignedByte(bases[2], kTypeIndexOffset, 4);
    writeSignedByte(bases[2], kOwnerStateIndexOffset, 1);
    writeInt32LE(bases[2], kCannonTargetOffset, 1);
    writeSignedByte(bases[1], kTypeIndexOffset, 1);
    writeSignedByte(bases[1], kOwnerStateIndexOffset, 0);
    writeInt32LE(bases[1], kSoldierCountsOffset, 2);
    writeInt32LE(bases[1], kDispatchPoolOffset, 2);

    auto armies = emptyNativeArmySnapshot();
    armies[0][0] = 0;
    armies[0][2] = 1;

    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    auto states = makeComputerInroadStateDataSnapshot();
    if (!expect(runtime.mapRuntime().restoreNativeStateDataSnapshot(states) ==
                    game::NativeStateDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) ==
                    game::NativeBaseDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeArmyDataSnapshot(armies),
                "Sally Cannon fixture imports the active army and both base snapshots")) {
        return false;
    }

    runtime.state().activeStateIndexA7E8 = 0;
    runtime.state().enteredStateMaskA7EC = 0x0Fu;
    runtime.sallyModeRuntimeState().restoreRawFields({
        1, static_cast<std::uint8_t>(1), 0, 0, -1
    });
    runtime.bombItemRuntimeState().restoreRawFields({
        static_cast<std::uint8_t>(0),
        std::array<std::int32_t, 2>{{0, 0}},
        0
    });
    runtime.seedGameLocalRandom(5489u);

    const auto resolved = runtime.runNativeCannonBombardResolvePass(
        battle::NativeBattleSlice::armv7);
    const auto* target = runtime.mapRuntime().baseRuntime().base(1);
    const auto armyAfter = runtime.mapRuntime().armyRecordRawWords(0u);
    const auto& sally = runtime.sallyModeRuntimeState().rawFields();
    const auto counters = runtime.bombItemRuntimeState().rawFields().lossCounters;
    const auto& details = resolved.targets[0];

    return expect(static_cast<bool>(resolved)
                  && resolved.resolvedTargetCount == 1u
                  && details.targetWasSallyBase
                  && details.hitCount > 0
                  && details.targetGarrisonLoss == 1
                  && details.targetSallyArmyLoss == 1
                  && details.sallyArmyInitialized,
                  "Cannon casualties spill past the last standing Sally garrison soldier into its provisional army")
        && expect(target != nullptr
                  && target->soldierCounts[0] ==
                      std::optional<std::int32_t>{1}
                  && runtime.mapRuntime().baseDispatchPool(1, 0) ==
                      std::optional<std::int32_t>{1},
                  "Sally base and dispatch pool retain their native minimum of one")
        && expect(armyAfter.has_value()
                  && (*armyAfter)[0] == -1
                  && (*armyAfter)[2] == 0
                  && sally.modeFlag == std::optional<std::uint8_t>{0}
                  && sally.provisionalArmyIndex ==
                      std::optional<std::int32_t>{0}
                  && runtime.bombItemRuntimeState().rawFields().matchArmyIndex ==
                      std::optional<std::int32_t>{0},
                  "empty provisional Sally army receives ArmyInit cleanup and clears its Game match marker")
        && expect(counters.has_value()
                  && (*counters)[1] == details.targetSoldiersBefore -
                      details.targetSoldiersAfter,
                  "active defender loss counter includes both the garrison and Sally army casualties");
}

bool testNativeCannonBombardHandlesSallyBaseOwnedByAlliedState() {
    using namespace game::base_data_native_snapshot_detail;
    using namespace game::state_data_native_snapshot_detail;

    auto bases = makeComputerInroadBaseDataSnapshot();
    // Cannon state 2 attacks state 1's base. The active state 0 belongs to
    // state 1's team and has selected this allied-owned base as its Sally base.
    writeSignedByte(bases[2], kTypeIndexOffset, 4);
    writeSignedByte(bases[2], kOwnerStateIndexOffset, 2);
    writeInt32LE(bases[2], kCannonTargetOffset, 1);

    writeSignedByte(bases[1], kTypeIndexOffset, 1);
    writeSignedByte(bases[1], kOwnerStateIndexOffset, 1);
    writeInt32LE(bases[1], kSoldierCountsOffset, 4);
    writeInt32LE(bases[1], kSoldierCountsOffset + 1u * 4u, 2);
    writeInt32LE(bases[1], kDispatchPoolOffset, 4);
    writeInt32LE(bases[1], kDispatchPoolOffset + 1u * 4u, 2);

    auto states = makeComputerInroadStateDataSnapshot();
    writeInt32LE(states[1], kTeamIndexOffset, 0);

    auto armies = emptyNativeArmySnapshot();
    armies[0][0] = 0;
    armies[0][2] = 3;

    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(runtime.mapRuntime().restoreNativeStateDataSnapshot(states) ==
                    game::NativeStateDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) ==
                    game::NativeBaseDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeArmyDataSnapshot(armies),
                "allied-owner Sally Cannon fixture imports complete native snapshots")) {
        return false;
    }

    runtime.state().activeStateIndexA7E8 = 0;
    runtime.state().enteredStateMaskA7EC = 0x07u;
    runtime.sallyModeRuntimeState().restoreRawFields({
        1, static_cast<std::uint8_t>(1), 0, 0, -1
    });
    runtime.bombItemRuntimeState().restoreRawFields({
        static_cast<std::uint8_t>(0),
        std::array<std::int32_t, 2>{{0, 0}},
        0
    });

    const auto resolved = game::runNativeCannonBombardResolvePass(
        runtime.mapRuntime(),
        runtime.state().enteredStateMaskA7EC,
        runtime.state().activeStateIndexA7E8,
        runtime.sallyModeRuntimeState(),
        runtime.bombItemRuntimeState(),
        battle::NativeBattleSlice::armv7,
        [](std::int32_t) -> std::optional<std::int32_t> {
            return std::int32_t{0};
        });
    const auto* target = runtime.mapRuntime().baseRuntime().base(1);
    const auto armyAfter = runtime.mapRuntime().armyRecordRawWords(0u);
    const auto& sally = runtime.sallyModeRuntimeState().rawFields();
    const auto counters = runtime.bombItemRuntimeState().rawFields().lossCounters;
    const auto& details = resolved.targets[0];

    return expect(static_cast<bool>(resolved)
                  && resolved.resolvedTargetCount == 1u
                  && details.targetWasSallyBase
                  && details.sampleCount == 5
                  && details.hitCount == 5
                  && details.targetGarrisonLoss == 1
                  && details.targetSallyArmyLoss == 3
                  && details.sallyArmyInitialized
                  && details.alliedGarrisonLosses[0] == 4,
                  "Sally soldiers are counted for an allied-owned target and the active union slot receives its own minimum-zero loss path")
        && expect(target != nullptr
                  && target->soldierCounts[0] ==
                      std::optional<std::int32_t>{0}
                  && target->soldierCounts[1] ==
                      std::optional<std::int32_t>{1}
                  && runtime.mapRuntime().baseDispatchPool(1, 0) ==
                      std::optional<std::int32_t>{0}
                  && runtime.mapRuntime().baseDispatchPool(1, 1) ==
                      std::optional<std::int32_t>{1},
                  "active allied Sally dispatch pool is recomposed from zero garrison plus ArmyInit-zeroed army")
        && expect(armyAfter.has_value()
                  && (*armyAfter)[0] == -1
                  && (*armyAfter)[1] == -1
                  && (*armyAfter)[2] == 0
                  && sally.modeFlag == std::optional<std::uint8_t>{0}
                  && runtime.bombItemRuntimeState().rawFields().matchArmyIndex ==
                      std::optional<std::int32_t>{0},
                  "allied-owned Sally ArmyInit clears only the Sally flag and retains Game A800")
        && expect(counters.has_value()
                  && (*counters)[0] == 0
                  && (*counters)[1] == 4,
                  "A80C adds the active physical union garrison loss, not the owner-slot-plus-army aggregate");
}

bool testNativeCannonBombardAppliesEnteredUnionPartnerLosses() {
    using namespace game::base_data_native_snapshot_detail;
    using namespace game::state_data_native_snapshot_detail;

    auto bases = makeComputerInroadBaseDataSnapshot();
    writeSignedByte(bases[0], kTypeIndexOffset, 4);
    writeSignedByte(bases[0], kOwnerStateIndexOffset, 0);
    writeInt32LE(bases[0], kCannonTargetOffset, 1);
    writeSignedByte(bases[1], kTypeIndexOffset, 1);
    writeSignedByte(bases[1], kOwnerStateIndexOffset, 1);
    writeInt32LE(bases[1], kSoldierCountsOffset + 1u * 4u, 20);
    writeInt32LE(bases[1], kDispatchPoolOffset + 1u * 4u, 20);
    writeInt32LE(bases[1], kSoldierCountsOffset + 2u * 4u, 30);
    writeInt32LE(bases[1], kDispatchPoolOffset + 2u * 4u, 30);

    auto states = makeComputerInroadStateDataSnapshot();
    writeInt32LE(states[2], kTeamIndexOffset, 1);

    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(runtime.mapRuntime().restoreNativeStateDataSnapshot(states) ==
                    game::NativeStateDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) ==
                    game::NativeBaseDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeArmyDataSnapshot(
                    emptyNativeArmySnapshot()),
                "union Cannon fixture imports both target factions and full army table")) {
        return false;
    }

    runtime.state().activeStateIndexA7E8 = 2;
    runtime.state().enteredStateMaskA7EC = 0x07u;
    runtime.sallyModeRuntimeState().restoreRawFields({
        -1, static_cast<std::uint8_t>(0), 2, -1, -1
    });
    runtime.bombItemRuntimeState().restoreRawFields({
        static_cast<std::uint8_t>(0),
        std::array<std::int32_t, 2>{{0, 0}},
        -1
    });
    runtime.seedGameLocalRandom(5489u);

    const auto resolved = runtime.runNativeCannonBombardResolvePass(
        battle::NativeBattleSlice::armv7);
    const auto* target = runtime.mapRuntime().baseRuntime().base(1);
    const auto& details = resolved.targets[0];
    const auto counters = runtime.bombItemRuntimeState().rawFields().lossCounters;

    return expect(static_cast<bool>(resolved)
                  && resolved.resolvedTargetCount == 1u
                  && details.hitCount > 0
                  && details.alliedGarrisonLosses[2] == details.hitCount
                  && details.alliedStateCount == 1u,
                  "Cannon bombard applies the same hit count to an entered target-owner union partner")
        && expect(target != nullptr
                  && target->soldierCounts[1] ==
                      std::optional<std::int32_t>{
                          20 - details.targetGarrisonLoss}
                  && runtime.mapRuntime().baseDispatchPool(1, 1) ==
                      std::optional<std::int32_t>{
                          20 - details.targetGarrisonLoss}
                  && target->soldierCounts[2] ==
                      std::optional<std::int32_t>{
                          30 - details.alliedGarrisonLosses[2]}
                  && runtime.mapRuntime().baseDispatchPool(1, 2) ==
                      std::optional<std::int32_t>{
                          30 - details.alliedGarrisonLosses[2]},
                  "target-owner and entered allied garrisons and dispatch pools are all debited")
        && expect(counters.has_value()
                  && (*counters)[1] == details.alliedGarrisonLosses[2],
                  "active union partner losses increment Game +0xA80C");
}

bool testNativeCannonBombardFailureRestoresRngAndLeavesPendingTargetsUntouched() {
    using namespace game::base_data_native_snapshot_detail;

    auto bases = makeComputerInroadBaseDataSnapshot();
    writeSignedByte(bases[0], kTypeIndexOffset, 4);
    writeSignedByte(bases[0], kOwnerStateIndexOffset, 0);
    writeInt32LE(bases[0], kCannonTargetOffset, 1);
    writeSignedByte(bases[1], kTypeIndexOffset, 1);
    writeSignedByte(bases[1], kOwnerStateIndexOffset, 1);
    writeInt32LE(bases[1], kSoldierCountsOffset + 1u * 4u, 20);
    writeInt32LE(bases[1], kDispatchPoolOffset + 1u * 4u, 20);

    // A second Cannon comes after source 0 in native BASE_DATA order but
    // points at an unoccupied row. The first target therefore consumes RNG
    // in the staged pass before the second target forces an atomic failure.
    writeSignedByte(bases[2], kTypeIndexOffset, 4);
    writeSignedByte(bases[2], kOwnerStateIndexOffset, 0);
    writeInt32LE(bases[2], kCannonTargetOffset, 99);

    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!expect(runtime.mapRuntime().restoreNativeStateDataSnapshot(
                    makeComputerInroadStateDataSnapshot()) ==
                    game::NativeStateDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeBaseDataSnapshot(bases) ==
                    game::NativeBaseDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeArmyDataSnapshot(
                    emptyNativeArmySnapshot()),
                "atomic Cannon fixture imports complete native snapshots")) {
        return false;
    }

    runtime.state().activeStateIndexA7E8 = 0;
    runtime.state().enteredStateMaskA7EC = 0x0Fu;
    runtime.sallyModeRuntimeState().restoreRawFields({
        -1, static_cast<std::uint8_t>(0), 0, -1, -1
    });
    runtime.bombItemRuntimeState().restoreRawFields({
        static_cast<std::uint8_t>(0),
        std::array<std::int32_t, 2>{{0, 0}},
        -1
    });
    runtime.seedGameLocalRandom(5489u);

    const auto randomBefore = runtime.copyGameLocalRandomSnapshot();
    const auto bombard = runtime.runNativeCannonBombardResolvePass(
        battle::NativeBattleSlice::armv7);
    const auto randomAfter = runtime.copyGameLocalRandomSnapshot();
    const auto* source0 = runtime.mapRuntime().baseRuntime().base(0);
    const auto* source2 = runtime.mapRuntime().baseRuntime().base(2);
    const auto targetSoldiers = runtime.mapRuntime().baseSoldierSlot(1, 1);
    const auto targetPool = runtime.mapRuntime().baseDispatchPool(1, 1);

    return expect(bombard.status ==
                      game::NativeCannonBombardStatus::target_base_unavailable
                  && bombard.totalRandomDraws == 5u
                  && bombard.gameRandomRestoredAfterFailure
                  && randomBefore.has_value() && randomAfter.has_value()
                  && randomBefore->index == randomAfter->index
                  && randomBefore->words == randomAfter->words,
                  "failure after the first Cannon's five draws restores the exact Game MT19937 snapshot")
        && expect(source0 != nullptr && source2 != nullptr
                  && source0->cannonTargetIndex28 ==
                      std::optional<std::int32_t>{1}
                  && source2->cannonTargetIndex28 ==
                      std::optional<std::int32_t>{99}
                  && targetSoldiers == std::optional<std::int32_t>{20}
                  && targetPool == std::optional<std::int32_t>{20},
                  "a later invalid Cannon target leaves earlier staged casualties and +0x28 markers uncommitted");
}

bool testNativeComputerArmyUpdateRunsAutomaticallyAndHonorsAdmissionGates() {
    using namespace game::base_data_native_snapshot_detail;

    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    auto baseData = makeComputerInroadBaseDataSnapshot(0u);
    writeInt32LE(baseData[0], kBattleAttackerStateOffset, -1);
    if (!expect(runtime.mapRuntime().restoreNativeStateDataSnapshot(
                    makeComputerInroadStateDataSnapshot()) ==
                    game::NativeStateDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeBaseDataSnapshot(baseData) ==
                    game::NativeBaseDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeArmyDataSnapshot(
                    emptyNativeArmySnapshot()),
                "automatic AI fixture imports native BASE_DATA, STATE_DATA and ARMY_DATA")) {
        return false;
    }

    runtime.state().enteredStateMaskA7EC = 0x03u;
    runtime.state().activeStateIndexA7E8 = 1;
    runtime.state().difficultyIndexA7F0 = 2;
    runtime.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{false, false, false, false}};
    runtime.state().stateLoopGateA850 = -1;
    runtime.state().turnCountA7F8 = 0;
    runtime.sallyModeRuntimeState().restoreRawFields(
        {-1, static_cast<std::uint8_t>(0), 0, -1, -1});
    script::ScriptEventRuntimeSnapshot events{};
    events.queue.activeEventIndex = -1;
    events.queue.deferredStartIndex = -1;
    runtime.restoreNativeScriptEventSnapshot(events);
    runtime.seedGameLocalRandom(5489u);

    RecordingGameEngineScriptEventHost eventHost;
    const auto initialRandom = runtime.copyGameLocalRandomSnapshot();
    const auto initialGarrison = runtime.mapRuntime().baseSoldierSlot(0, 0);

    const auto scriptBlocked = runtime.runNativeComputerArmyUpdate(
        true, battle::NativeBattleSlice::armv7, eventHost);
    const auto afterScriptRandom = runtime.copyGameLocalRandomSnapshot();
    if (!expect(scriptBlocked.status ==
                    engine::ComputerArmyUpdateStatus::skipped_script_running
                && initialGarrison == runtime.mapRuntime().baseSoldierSlot(0, 0)
                && initialRandom.has_value() && afterScriptRandom.has_value()
                && initialRandom->index == afterScriptRandom->index
                && initialRandom->words == afterScriptRandom->words,
                "active Script blocks automatic AI without consuming RNG or changing garrisons")) {
        return false;
    }

    runtime.state().dialogModeA87C = 1;
    const auto dialogBlocked = runtime.runNativeComputerArmyUpdate(
        false, battle::NativeBattleSlice::armv7, eventHost);
    runtime.state().dialogModeA87C = 0;
    if (!expect(dialogBlocked.status ==
                    engine::ComputerArmyUpdateStatus::skipped_dialog
                && initialGarrison == runtime.mapRuntime().baseSoldierSlot(0, 0),
                "nonzero Game +0xA87C dialog mode blocks automatic AI")) {
        return false;
    }

    runtime.state().dialogExceptionValue = game::kGameNetworkModeSelector;
    const auto networkSkipped = runtime.runNativeComputerArmyUpdate(
        false, battle::NativeBattleSlice::armv7, eventHost);
    runtime.state().dialogExceptionValue = 0;
    if (!expect(networkSkipped.status ==
                    engine::ComputerArmyUpdateStatus::skipped_network_mode
                && initialGarrison == runtime.mapRuntime().baseSoldierSlot(0, 0),
                "network selector 5 omits the automatic computer update")) {
        return false;
    }

    const auto update = runtime.runNativeComputerArmyUpdate(
        false, battle::NativeBattleSlice::armv7, eventHost);
    if (!expect(static_cast<bool>(update)
                    && update.status ==
                        engine::ComputerArmyUpdateStatus::success
                    && update.updatedStateCount == 1
                    && update.itemUseDeferred
                    && update.itemSelectionPass.has_value()
                    && static_cast<bool>(*update.itemSelectionPass)
                    && update.itemSelectionPass->itemApplicationPending,
                "automatic AI update runs the per-state loop and the A850-gated no-argument item selection pass")) {
        return false;
    }

    const auto& stateZero = update.states[0];
    const auto& activeState = update.states[1];
    const auto* dispatchedArmy = runtime.mapRuntime().armyRoute(0);
    return expect(stateZero.eligible
                    && stateZero.headAndBomb.has_value()
                    && static_cast<bool>(*stateZero.headAndBomb)
                    && stateZero.inroad.has_value()
                    && static_cast<bool>(*stateZero.inroad)
                    && stateZero.inroad->dispatched
                    && stateZero.sendArmy.has_value()
                    && static_cast<bool>(*stateZero.sendArmy)
                    && stateZero.retreat.has_value()
                    && static_cast<bool>(*stateZero.retreat)
                    && stateZero.holdPreselection.has_value()
                    && static_cast<bool>(*stateZero.holdPreselection)
                    && stateZero.holdPreselection->invocationCadencePassed
                    && stateZero.holdPreselection->cadenceDivisor == 3
                    && stateZero.combatBonus.has_value()
                    && static_cast<bool>(*stateZero.combatBonus)
                    && !stateZero.combatBonus->candidateAvailable,
                "ComputerFunc runs Inroad, SendArmy, Retreat, then cadence-gated Hold and combat-bonus item selection")
        && expect(!activeState.eligible
                    && !activeState.inroad.has_value()
                    && !update.states[2].eligible
                    && !update.states[3].eligible,
                  "active state and states outside the entered mask are not processed")
        && expect(dispatchedArmy != nullptr
                    && dispatchedArmy->ownerStateIndex == 0
                    && dispatchedArmy->nextBaseIndex == 1,
                  "automatic process-level AI changes the owned ARMY_DATA route without a debug key")
        && [&runtime, &eventHost]() {
            runtime.state().stateLoopGateA850 = 2;
            const auto winnerUpdate = runtime.runNativeComputerArmyUpdate(
                false, battle::NativeBattleSlice::armv7, eventHost);
            return expect(static_cast<bool>(winnerUpdate)
                              && winnerUpdate.updatedStateCount == 1
                              && winnerUpdate.noArgumentSelectionSkippedByWinner
                              && !winnerUpdate.itemSelectionPass.has_value(),
                          "A850 winner skips only the no-argument item pass while per-state AI continues");
        }();
}

} // namespace

int main() {
    const bool passed =
        testTextureGateUsesStrictGreaterThanFifteenAndStillDraws()
        && testNativeItemEffectPresentationTicksOncePerGameUpdate()
        && testNormalGameSceneOrderAndRegisteredHandler()
        && testDialogBlocksExceptModeFive()
        && testProcessEightBypassesEventControllerAndScriptGate()
        && testActiveScriptBlocksOrdinaryProcessAfterEventCtrl()
        && testProcessTwentyRunsWhileScriptIsActive()
        && testSetterAcceptsTwentyThreeButSwitchDoesNotDispatchIt()
        && testMissingProcessHandlerIsNotReportedAsSuccess()
        && testProcessHandlerUsesEngineOwnedMapRuntime()
        && testPostLavaBombStageSkipsAnimationWhenFlagIsInactive()
        && testPostLavaBombStageKeepsAnimationListGateAndWarInfoOrder()
        && testPostLavaBombStageResolvesBeforeWarInfoWhenAnimationIsReady()
        && testPostLavaBombStageRunsWarInfoWhenAnimationFlagIsUnknown()
        && testLogicalTurnEndComposesEntryEnteredStateBombAnimationAndSpecialBases()
        && testLogicalTurnEndRunsBombardAndSpecialBasesWhenStateGateIsClosed()
        && testLogicalTurnEndRejectsIncompleteArmyBeforeAnyEntryCallback()
        && testEngineOwnsAndRunsTurnEndFuncOnItsMapRuntime()
        && testProcess9ShellComposesTurnEndAndPostLavaStagesInNativeOrder()
        && testProcess9SetGameEndFailureStopsBeforeBombardAndTransition()
        && testProcess9NoWinnerDoesNotScheduleGameEndTransition()
        && testNativeFadeOutUsesTheThirtyNinthIncrementAndWinnerIdentity()
        && testNativeSetGameEndMarksDefeatedEnteredStateAndChecksSelectorsFourAndSeven()
        && testNativeExtraEventSelectorSevenChecksOnlyEnteredDifferentTeamRivals()
        && testNativeSetGameEndResumesAfterUnknownWinnerState()
        && testNativeSetGameEndUsesReserveScriptFallbackForSelectorSeven()
        && testNativeSetGameEndUsesReserveScriptFallbackForBothFullQueueSelectors()
        && testProcess9ResumesAtSetGameEndWithoutRepeatingTurnEndPrefix()
        && testProcess9RejectsSuccessfulHostWithPendingSetGameEndContinuation()
        && testProcess9RetriesMissingA810WithoutRepeatingTurnEndPrefix()
        && testNativeSetGameEndSkipsRuinedStatesAndFailsClosedOnMissingArmyRows()
        && testProcess9ShellContinuesAfterNetworkClientTurnEndReturn()
        && testProcess9ShellStopsInsteadOfClaimingSuccessOnUnknownTurnEndInputs()
        && testProcess9ShellStopsWhenLogicalTurnEndPreflightFails()
        && testProcess9ShellReportsUnknownBombStateAfterWarInfoAndNeverClaimsSuccess()
        && testProcess9ScriptTimerOffDoesNotRequireTheScriptTimerValue()
        && testProcess9CountUpUsesNativeMaximumForBothSlicesAndBoundaryValues()
        && testNativeGameGlobalsSnapshotRoundTripsTurnEndBombAndSallyFields()
        && testGameLocalMt19937IntegratesWithBattleCalculationAndGlobalsSnapshot()
        && testEngineScriptEventCheckCommitsOneShotIntoLosslessRawDescriptor()
        && testEngineScriptEventCheckCommitsIntervalTargetAndOneShotToOwnedDescriptorTable()
        && testEngineScriptEventSnapshotRoundTripsThroughNativeGameGlobals()
        && testEngineScriptEventWinnerAndQueueFullKeepNativeOneShotMutation()
        && testEngineScriptEventCheckRequiresLoadedSnapshotAndOwnedWinnerState()
        && testEngineScriptEventTypeFourUsesOwnedTurnAndWinnerGlobals()
        && testEngineScriptEventCheckZeroAppearanceBypassesUnknownHost()
        && testEngineScriptEventCheckConditionalAppearanceStillUsesHost()
        && testEngineScriptEventCheckUsesOwnedFlagForConditionType1True()
        && testEngineScriptEventCheckConditionType1UsesGroup2AndNativeInvalidZero()
        && testEngineScriptEventCheckConditionType5UsesGameEntryMaskAndFallbacks()
        && testGetAliveStateCountUsesOnlySelectedStatesAndRequiresOwnedRuinFlags()
        && testEngineScriptEventCheckCategoryZeroUsesAliveStateCountAndNativeFalseIsFinal()
        && testGameEngineUpdateImportsKnownRuinFlagsAndKeepsUnknownSnapshot()
        && testEngineScriptEventCheckCategoryZeroUsesTurnAndPreservesNativeFalse()
        && testExpressionVariableTypeZeroArgumentTwoUsesSignedScriptTimerDivision()
        && testEngineScriptEventCheckCategoryZeroUsesOwnedScriptTimerValue()
        && testEngineScriptEventCheckCategoryZeroUsesMapBaseCounters()
        && testEngineScriptEventCheckCategoryZeroUsesGetSoldierCountNativeAggregate()
        && testEngineScriptEventCheckCategoryZeroUsesTeamAndGeneralStateData()
        && testEngineScriptEventCheckConditionType3UsesOwnedBaseAndStateRecords()
        && testEngineScriptEventCheckConditionType4UsesOwnedStateDataHeadPresence()
        && testEngineScriptEventCheckConditionType2UsesOwnedInventoryAndFallbacks()
        && testEngineScriptEventCheckNativeConditionFalseOverridesHostTrue()
        && testExpressionVariableTypeFiveUsesOwnedCurrentEventArmy()
        && testEngineEventCheckTypeThreeWritesEventArmyBeforeWinnerGate()
        && testGameEngineCalcTimePointUsesRawTurnWordAndOccupiedBaseRows()
        && testGameEngineCalcSoldierPointUsesOwnedSuspendCounters()
        && testGameEngineNativeResultPointProjectionRequiresBothInputsAndSnapshotsThem()
        && testGameEngineResultTimePartsUseOwnedRawA7FCAndSnapshot()
        && testGameEngineResultTierHistoryUsesStoryModeGateAndMapIndex()
        && testGameEngineResultTierHistoryRejectsMissingOrInvalidStoryIndexAtomically()
        && testGameEngineRestoresResultTierHistoryFromEitherSuspendTail()
        && testGameStartAndArmyInitMaintainEventArmyLifecycle()
        && testNativeGameEndArmyResetSweepsAllRowsAndPreservesSallyRawFields()
        && testNativeGameEndArmyResetRejectsIncompleteSnapshotAtomically()
        && testEngineScriptEventCheckUsesOwnedType6SubstitutionSlot()
        && testEngineEventCheckKeepsUnknownType6SlotOnPredicateHostFallback()
        && testScriptEventCheckWithoutRawBytesRetainsInjectedAppearance()
        && testEngineRunStartScriptConsumesDeferredIndexAndSetsContinuationGate()
        && testEngineRunStartScriptWithoutDeferredStillSetsContinuationGate()
        && testEngineRunStartScriptQueueFullUsesNativeDirectActivationFallback()
        && testEngineOwnsScriptFuncStepAndCommitsHandlerYield()
        && testGameEngineOwnsAndExecutesNativeScriptSkip()
        && testNativeMapViewTransformMatchesBothSliceStoryExampleAndInverts()
        && testNativeGameSkipCombinesEventTextAndConfiguredScriptJump()
        && testNativeGameSkipAdvancesEventTextWithoutScriptSkipTarget()
        && testNativeGameSkipPreservesNativeEventTextOrderWithoutSavedView()
        && testScriptSkipMapViewFloatsSurviveGameGlobalsSnapshotRoundTrip()
        && testNativeGameGlobalsSnapshotPreservesEventTextQueueAndCache()
        && testNativeGameGlobalsSnapshotPreservesMapFillOverrideChips()
        && testNativeGameGlobalsSnapshotPreservesSeparateMapRewriteVectors()
        && testGameSceneUpdateRoutesOpcode25AndOwnsMapFillOverrides()
        && testEngineEventCtrlResolvesGeneralMessageFromRegulationSeed()
        && testGameAddEventTextOnlyShowsOnFirstMessageInDialogProcess()
        && testGameSceneUpdateRoutesOpcode4AndPersistsGroupTwo()
        && testEngineEventFlagReportsMissingSaveDataSkipHostAtomically()
        && testGameSceneExpressionAction5ArmyInitReleasesOnlyItsReservationBit()
        && testGameSceneExpressionAction5ArmyInitAllowsAlreadyClearReservationBit()
        && testGameSceneExpressionAction4WritesOwnedStateDataGeneralIndex()
        && testGameSceneExpressionAction5RefreshesTypeFiveBeforeActionSixRhs()
        && testGameSceneUpdateRoutesExpressionAction6AndWritesScriptSlot()
        && testGameSceneExpressionAction6RandomUsesInjectedScriptStream()
        && testGameSceneExpressionAction6MissingRandomHostFailsWithoutMutation()
        && testEngineEventCtrlSubstituteSelectorThreeUsesOwnedSallyAndArmyRows()
        && testEngineEventCtrlExpressionAction3ChangedTeamUsesOwnedWorldMaskAndRng()
        && testEngineEventCtrlExpressionAction3EqualTeamSkipsBetrayFunc()
        && testEngineEventCtrlRetainsEveryExpressionAction3PresentationRequest()
        && testEngineEventCtrlExpressionAction3MissingEnteredMaskIsFailureAtomic()
        && testEngineSubstituteCommandDoesNotInventMissingBaseSoldierSlots()
        && testGameSceneUpdateUsesEngineOwnedScriptEventCtrlAndTextQueue()
        && testBattleCaptureEventCheck24TriggersMap32Event10AndThenClearsMarker()
        && testBattleCaptureEventCheck24TriggersMap32Event11ForBase15()
        && testBattleCaptureEventCheck24PassesNonzeroOldMarkerWithoutNormalization()
        && testEngineBuildsOrdinaryBattleSettlementFromOwnedInactiveSallyState()
        && testEngineBuildsSallyNonzeroPendingSettlementWithoutOrdinaryCaptureEvents()
        && testEngineBuildsSallyZeroPendingSettlementWithSecondPredicateAndCaptureTail()
        && testEngineBattleSettlementRejectsUnknownSallyAndPendingInputs()
        && testGameEngineRunsNativeDamageCalculateThroughCasualtiesAndOutcome()
        && testOwnedBattleInputsDriveDamageCalculateRound()
        && testNativeBaseSolPowUsesOwnedCoalitionAndSallyArmy()
        && testNativeComputerSendArmyUsesCustomTargetListAndOneDispatchDebit()
        && testNativeGetImportantBaseUsesNativeScoreAndMakeBaseListTieOrder()
        && testNativeComputerInroadScoresAndDispatchesOneArmy()
        && testNativeComputerInroadHonorsTargetFlagsAndAttackAccumulator()
        && testNativeCannonTargetMaskAndTurnEndPass()
        && testNativeCannonBombardResolvesCasualtiesAndConsumesPendingTarget()
        && testNativeCannonBombardSpillsCasualtiesIntoActiveSallyArmy()
        && testNativeCannonBombardAppliesEnteredUnionPartnerLosses()
        && testNativeCannonBombardHandlesSallyBaseOwnedByAlliedState()
        && testNativeCannonBombardFailureRestoresRngAndLeavesPendingTargetsUntouched()
        && testNativeComputerArmyUpdateRunsAutomaticallyAndHonorsAdmissionGates()
        && testNativeComputerRetreatEvacuatesThreatenedBaseAndRetainsOneSoldier()
        && testNativeFreeMapItemWeightTableIs12By30AndBoundsChecked()
        && testNativeFreeMapItemInventoryUsesWeightedSelectionWithoutReplacement()
        && testNativeFreeMapSetFreeItemUsesOwnedGameRandomAndPartialInventory()
        && testNativeOrdinaryItemUseCategoriesUpdateCountersAndDurations()
        && testNativeBombItemUseInstallsTargetTierAndThreeTurnCountdown()
        && testGameEngineBombItemUsedCompletesOnPass31()
        && testNativeFieldHqItemUseSetsSecondaryTargetAndLogicalTurnDuration()
        && testGameEngineFieldHqItemUsedCompletesOnPass31()
        && testNativeHoldItemUseTargetsOnlyEnemyTeamsAndCapsDuration()
        && testGameEngineHoldItemUsedCompletesOnPass31()
        && testNativeDraftItemUseAddsSoldiersForAllThreeTiers()
        && testGameEngineDraftItemUsedCompletesOnPass31()
        && testGameEngineItemUsedCompletesOnPass31AndConsumesRawSlot()
        && testGameEngineItemUsedRetainsActiveInventoryForTeleporterArmy()
        && testGameEngineManualTeleporterSelectionUseAndArrival()
        && testGameEngineManualTeleporterWithoutSallyUsesProcess15Prompt()
        && testNativeComputerUseItemSelectionPassAndCooldownLifecycle()
        && testNativeComputerTeleporterOwnsItsArmyAndUsesProcess13ThenProcess14()
        && testNativeComputerUseItemEarlierTargetBranchesAndPriority()
        && testNativeComputerUseItemHoldArmyCountAcceleratedBranch()
        && testNativeIsTeleportDestinationPredicates()
        && testNativeIsItemUseAvailabilityPredicates()
        && testNativeComputerUseItemCombatBonusSelectionAndStrictThreshold()
        && testNativeComputerUseItemHoldPreselectionUsesOtherUnheldHostileArmies()
        && testNativeComputerRetreatConsumesRandomBeforeAttackerMarker()
        && testNativeItemDropUsesGameRandomGuardThresholdsAndRawInventory();

    if (!passed) return 1;
    std::cout << "[PASS] 157 GameEngineRuntime test groups\n";
}
