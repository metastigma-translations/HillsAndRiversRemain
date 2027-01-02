#include "game_application.hpp"
#if defined(__APPLE__)
#include "../apple/nsuserdefaults_game_suspend_store.hpp"
#endif
#include "../../core/game/state_data_runtime.hpp"
#include "../../core/game/base_runtime_state.hpp"
#include "../../core/game/free_map_item_inventory_runtime.hpp"
#include "../../core/resources/story_resource.hpp"

#include <utility>

namespace hills_and_rivers::platform::sdl3 {
namespace {

[[nodiscard]] bool seedFreshFreeMapStateData(
    game::StateDataRuntime& stateData,
    const game::MapState& map,
    bool hasCompleteRawSnapshot,
    std::int32_t difficultyIndex) noexcept {
    if (difficultyIndex < 0 || difficultyIndex > 4) return false;

    // Free Map's Game::initState(int) selector-1 branch sets +0x00 to the
    // state row and initializes +0x18/+0x24. +0x1C remains the STATE_DATA
    // constructor's -1 target sentinel. Preserve a supplied full raw image;
    // these projections are only the substitute for its missing 0xAC bytes.
    if (!hasCompleteRawSnapshot) {
        const std::int32_t initialComputerItemCooldown =
            120 * (4 - difficultyIndex);
        for (std::size_t stateIndex = 0;
             stateIndex < game::kStateCount; ++stateIndex) {
            const auto row = static_cast<std::int32_t>(stateIndex);
            if (!stateData.setTeamIndex(row, row) ||
                !stateData.setNativeComputerItemSelectionSlotOverride(row, -1) ||
                !stateData.setNativeComputerItemTargetBaseIndex(row, -1) ||
                !stateData.setNativeComputerItemCooldown(
                    row, initialComputerItemCooldown)) {
                return false;
            }
        }
    }

    // MapData::SetRegulation is later than initState and takes precedence for
    // +0x00 when section[0]=='1' and section[0x0B] bit 0x04 is set.
    const auto& prefix = map.rawPrefix;
    if (prefix[0] == 0x31u && (prefix[0x0B] & 0x04u) != 0u) {
        for (std::size_t stateIndex = 0;
             stateIndex < game::kStateCount; ++stateIndex) {
            if (!stateData.setTeamIndex(
                    static_cast<std::int32_t>(stateIndex),
                    static_cast<std::int32_t>(prefix[7u + stateIndex]))) {
                return false;
            }
        }
    }
    return true;
}

} // namespace


GameApplication::GameApplication(
    std::int32_t gameSceneId,
    game::MapState initialMap,
    std::size_t armySlotCount,
    engine::GameEngineHost& gameHost,
    engine::ManagerRuntimeHost& managerHost,
    GamePlatformServices& platformServices,
    std::filesystem::path saveDataSkipPreferenceDirectory,
    std::shared_ptr<engine::GameSuspendPreferenceDataStore>
        gameSuspendPreferenceStore)
    : saveDataSkipServices_(std::move(saveDataSkipPreferenceDirectory)),
      gameHost_(gameHost),
      configuredGameSuspendPreferenceStore_(std::move(gameSuspendPreferenceStore)),
      gameRuntime_(std::move(initialMap), armySlotCount),
      gameScene_(std::make_shared<engine::GameEngineScene>(
          gameRuntime_, gameHost)),
      host_(manager_, managerHost, platformServices),
      gameSceneId_(gameSceneId) {
#if defined(__APPLE__)
    // Native iOS stores the outer suspend NSData in NSUserDefaults. On Apple
    // platforms provide that backend by default; tests/hosts may still inject
    // another implementation through the constructor.
    if (!configuredGameSuspendPreferenceStore_) {
        configuredGameSuspendPreferenceStore_ =
            apple::makeNSUserDefaultsGameSuspendPreferenceDataStore();
    }
#endif
    gameSceneRegistered_ = manager_.registerScene(gameSceneId_, gameScene_);
    if (gameSceneRegistered_) {
        manager_.setActiveSceneId(gameSceneId_);
    } else {
        constructionError_ = "failed to register the initial Game scene";
    }

    // Native Manager loads SaveData::Skip before EventCtrl. Do the same while
    // constructing the application so the Free Map factory can seed its first
    // Script snapshot before EventDataInit runs.
    saveDataSkipLoadStatus_ = saveDataSkipServices_.loadAndBind(gameHost_);
    saveDataSkipServiceBound_ =
        saveDataSkipLoadStatus_ == script::SaveDataSkipLoadStatus::loaded ||
        saveDataSkipLoadStatus_ == script::SaveDataSkipLoadStatus::defaults_used;
}

GameApplicationCreateResult GameApplication::createFromFreeMapFile(
    const std::filesystem::path& freemapPath,
    std::size_t actualMapId,
    std::int32_t gameSceneId,
    std::size_t armySlotCount,
    engine::GameEngineHost& gameHost,
    engine::ManagerRuntimeHost& managerHost,
    GamePlatformServices& platformServices,
    std::filesystem::path saveDataSkipPreferenceDirectory,
    std::shared_ptr<engine::GameSuspendPreferenceDataStore>
        gameSuspendPreferenceStore) {
    GameApplicationCreateResult result{};

    resources::FreeMapScenario scenario;
    result.scenarioError = scenario.loadFromFile(freemapPath, actualMapId);
    if (!scenario.loaded()) {
        result.error = GameApplicationCreateError::resource_load_failed;
        return result;
    }

    const game::MapStateCopyResult copied = game::copyMapState(scenario);
    result.mapStateError = copied.error;
    if (!copied) {
        result.error = GameApplicationCreateError::map_state_copy_failed;
        return result;
    }

    script::ScriptEventMapLoadResult scriptEvents =
        script::loadFreeMapScriptEvents(copied.state);
    result.scriptEventError = scriptEvents.error;
    if (!scriptEvents) {
        result.error = GameApplicationCreateError::script_event_data_parse_failed;
        return result;
    }

    // GameApplication owns the store and persistence host. Construct it before
    // the initial Script state is sampled and before EventDataInit mutates the
    // descriptor queues, so startup hydration and command-time saves use the
    // same persistent object.
    std::unique_ptr<GameApplication> application =
        std::make_unique<GameApplication>(
            gameSceneId, copied.state, armySlotCount,
            gameHost, managerHost, platformServices,
            std::move(saveDataSkipPreferenceDirectory),
            std::move(gameSuspendPreferenceStore));
    result.saveDataSkipLoadStatus = application->saveDataSkipLoadStatus();
    if (result.saveDataSkipLoadStatus !=
            script::SaveDataSkipLoadStatus::loaded &&
        result.saveDataSkipLoadStatus !=
            script::SaveDataSkipLoadStatus::defaults_used) {
        result.error = GameApplicationCreateError::save_data_skip_load_failed;
        return result;
    }
    if (!application->gameSceneRegistered()) {
        result.error = GameApplicationCreateError::game_scene_registration_failed;
        return result;
    }

    // Manager loads SaveData::Skip before EventCtrl. The application-owned
    // service supplies all 25 group words to the initial Script snapshot.
    const auto initialEventFlagState = gameHost.scriptInitialEventFlagState();
    if (initialEventFlagState.has_value()) {
        scriptEvents.snapshot.eventFlags = *initialEventFlagState;
    }

    const std::optional<std::uint32_t> enteredStateMaskA7EC =
        gameHost.scriptEnteredStateMaskA7EC();
    // The initial Game/save owner must distinguish fresh GameStart(false)
    // from suspendLoad's restored ruin flags. Missing owner remains unknown.
    const std::optional<std::array<bool, 4>> initialRuinStateFlagsA810 =
        gameHost.scriptRuinStateFlagsA810();
    const std::optional<std::int32_t> initialScriptTimerValueA714 =
        gameHost.scriptInitialTimerValueA714();
    const auto initialSallyModeRawFields =
        gameHost.scriptInitialSallyModeRawFields();
    const auto initialEventArmyIndexA800 =
        gameHost.scriptInitialEventArmyIndexA800();
    // EventDataInit runs before GameApplication owns its MapRouteRuntime.
    // Seed the temporary owner from this MapState, then overlay the exact
    // native four-row STATE_DATA image when the application/save adapter has
    // one. The same raw image is installed into the long-lived MapRouteRuntime
    // below so bootstrap and runtime EventCheck read the same inventory.
    const auto initialBaseDataSnapshot =
        gameHost.scriptInitialBaseDataSnapshot();
    const auto initialStateDataSnapshot =
        gameHost.scriptInitialStateDataSnapshot();
    const auto initialArmyDataSnapshot =
        gameHost.scriptInitialArmyDataSnapshot();
    game::MapRouteRuntime initialMapRoute(copied.state, armySlotCount);
    if (initialBaseDataSnapshot.has_value()) {
        result.baseDataSnapshotStatus =
            initialMapRoute.restoreNativeBaseDataSnapshot(
                *initialBaseDataSnapshot);
        if (result.baseDataSnapshotStatus !=
            game::NativeBaseDataSnapshotStatus::success) {
            result.error =
                GameApplicationCreateError::native_base_data_snapshot_restore_failed;
            return result;
        }
    }
    if (initialArmyDataSnapshot.has_value() &&
        !initialMapRoute.restoreNativeArmyDataSnapshot(
            *initialArmyDataSnapshot)) {
        result.error =
            GameApplicationCreateError::native_army_data_snapshot_restore_failed;
        return result;
    }
    if (initialStateDataSnapshot.has_value()) {
        result.stateDataSnapshotStatus =
            initialMapRoute.restoreNativeStateDataSnapshot(
                *initialStateDataSnapshot);
        if (result.stateDataSnapshotStatus !=
            game::NativeStateDataSnapshotStatus::success) {
            result.error =
                GameApplicationCreateError::native_state_data_snapshot_restore_failed;
            return result;
        }
    }
    if (!seedFreshFreeMapStateData(
            initialMapRoute.stateDataRuntime(), copied.state,
            initialStateDataSnapshot.has_value(),
            game::kNativeFreeMapDefaultDifficultyIndex)) {
        result.error =
            GameApplicationCreateError::native_state_data_snapshot_restore_failed;
        return result;
    }
    const game::StateDataRuntime& initialStateData =
        initialMapRoute.stateDataRuntime();
    const auto initialItemInventories =
        initialStateData.copyItemInventorySnapshot();
    const game::BaseRuntimeState& initialBaseRuntime =
        initialMapRoute.baseRuntime();
    script::ScriptEventMainHeadBaseIndices mainHeadBaseIndices{};
    for (std::size_t stateIndex = 0;
         stateIndex < game::kStateCount;
         ++stateIndex) {
        mainHeadBaseIndices[stateIndex] =
            initialStateData.mainHeadBaseIndex(
                static_cast<std::int32_t>(stateIndex));
    }
    script::ScriptEventBasePredicateInputs basePredicateInputs{};
    script::ScriptExpressionVariableInputs initialExpressionVariables{};
    initialExpressionVariables.turnCountA7F8 =
        gameHost.scriptInitialTurnCountA7F8();
    initialExpressionVariables.scriptTimerValueA714 =
        initialScriptTimerValueA714;
    initialExpressionVariables.eventArmyIndexA800 =
        initialEventArmyIndexA800;
    if (initialEventArmyIndexA800.has_value() &&
        *initialEventArmyIndexA800 >= 0 &&
        *initialEventArmyIndexA800 <
            static_cast<std::int32_t>(game::kNativeArmyDataRecordCount)) {
        const game::ArmyRouteState* eventArmy = initialMapRoute.armyRoute(
            static_cast<std::size_t>(*initialEventArmyIndexA800));
        if (eventArmy != nullptr) {
            initialExpressionVariables.eventArmyArguments[0] =
                eventArmy->ownerStateIndex;
            initialExpressionVariables.eventArmyArguments[1] =
                eventArmy->soldierCount;
            initialExpressionVariables.eventArmyArguments[2] =
                eventArmy->nextBaseIndex;
        }
    }
    initialExpressionVariables.aliveStateCount =
        script::evaluateGetAliveStateCount(
            enteredStateMaskA7EC, initialRuinStateFlagsA810);
    initialExpressionVariables.neutralBaseCount =
        initialMapRoute.neutralBaseCount();
    initialExpressionVariables.soldierCountByExpressionArgument[0] =
        initialMapRoute.nativeGetSoldierCount(-1);
    for (std::size_t stateIndex = 0;
         stateIndex < game::kStateCount;
         ++stateIndex) {
        initialExpressionVariables.baseCountByState[stateIndex] =
            initialMapRoute.baseCountForState(
                static_cast<std::int32_t>(stateIndex));
        initialExpressionVariables.soldierCountByExpressionArgument[stateIndex + 1u] =
            initialMapRoute.nativeGetSoldierCount(
                static_cast<std::int32_t>(stateIndex));
        initialExpressionVariables.teamIndexByState[stateIndex] =
            initialStateData.teamIndex(static_cast<std::int32_t>(stateIndex));
        initialExpressionVariables.generalIndexByState[stateIndex] =
            initialStateData.generalIndex(static_cast<std::int32_t>(stateIndex));
    }
    // SetRegulation bit 0x02 overwrites STATE_DATA +0x14 with these four
    // unsigned prefix bytes; it takes precedence over an older raw snapshot.
    if (copied.state.rawPrefix[0] == static_cast<std::uint8_t>('1') &&
        (copied.state.rawPrefix[0x0B] & 0x02u) != 0u) {
        for (std::size_t stateIndex = 0;
             stateIndex < game::kStateCount;
             ++stateIndex) {
            initialExpressionVariables.generalIndexByState[stateIndex] =
                static_cast<std::int32_t>(
                    copied.state.rawPrefix[3u + stateIndex]);
        }
    }
    for (std::size_t baseIndex = 0;
         baseIndex < game::kBaseCount;
         ++baseIndex) {
        const game::BaseRuntimeRecord* base =
            initialBaseRuntime.base(static_cast<std::int32_t>(baseIndex));
        if (base != nullptr) {
            basePredicateInputs.ownerStateIndices[baseIndex] =
                static_cast<std::int32_t>(base->ownerStateIndex);
            basePredicateInputs.baseTypeIndices[baseIndex] =
                static_cast<std::int32_t>(base->baseTypeIndex);
        }
    }
    // GameStart(false) sets the Free Map mode selector before EventDataInit.
    // The EventDataInit queue overflow path shares the same ReserveScript owner.
    application->gameRuntime().state().dialogExceptionValue = 1;
    const script::ScriptEventMapInitResult initializedEvents =
        script::initializeFreeMapScriptEvents(
            scriptEvents.snapshot, gameHost.scriptEventPredicateHost(),
            enteredStateMaskA7EC, &mainHeadBaseIndices,
            &basePredicateInputs,
            initialItemInventories.has_value()
                ? &*initialItemInventories : nullptr,
            &initialExpressionVariables,
            application->gameRuntime().state().dialogExceptionValue);
    result.scriptEventInitError = initializedEvents.error;
    if (!initializedEvents) {
        result.error = GameApplicationCreateError::script_event_init_failed;
        return result;
    }

    if (initialStateDataSnapshot.has_value()) {
        result.stateDataSnapshotStatus =
            application->gameRuntime().mapRuntime().restoreNativeStateDataSnapshot(
                *initialStateDataSnapshot);
        if (result.stateDataSnapshotStatus !=
            game::NativeStateDataSnapshotStatus::success) {
            result.error =
                GameApplicationCreateError::native_state_data_snapshot_restore_failed;
            return result;
        }
    }
    if (initialBaseDataSnapshot.has_value()) {
        result.baseDataSnapshotStatus =
            application->gameRuntime().mapRuntime().restoreNativeBaseDataSnapshot(
                *initialBaseDataSnapshot);
        if (result.baseDataSnapshotStatus !=
            game::NativeBaseDataSnapshotStatus::success) {
            result.error =
                GameApplicationCreateError::native_base_data_snapshot_restore_failed;
            return result;
        }
    }
    if (initialArmyDataSnapshot.has_value() &&
        !application->gameRuntime().mapRuntime().restoreNativeArmyDataSnapshot(
            *initialArmyDataSnapshot)) {
        result.error =
            GameApplicationCreateError::native_army_data_snapshot_restore_failed;
        return result;
    }
    if (!seedFreshFreeMapStateData(
            application->gameRuntime().mapRuntime().stateDataRuntime(),
            application->gameRuntime().mapRuntime().map(),
            initialStateDataSnapshot.has_value(),
            game::kNativeFreeMapDefaultDifficultyIndex)) {
        result.error =
            GameApplicationCreateError::native_state_data_snapshot_restore_failed;
        return result;
    }
    // This factory represents a successful fresh GameStart(false) in Free
    // Map mode: native reset values are A7F8=0 (turn count) and A850=-1
    // (no winner). Resume/start paths that use GameStart(true) restore these
    // fields through their own payload phase instead.
    application->gameRuntime().state().turnCountA7F8 = 0;
    application->gameRuntime().state().stateLoopGateA850 = -1;

    // This factory creates the native Free Map mode, whose Game +0xA7E4
    // selector is exactly 1; the generic GameEngineRuntime default remains
    // separate for Story/other launch paths.

    // FreeModeData/StageConfig construct the selected level as index1
    // (Normal). The standalone viewer presents the numeric StageConfig
    // selector after this factory returns and before inventory generation.
    application->gameRuntime().state().difficultyIndexA7F0 =
        game::kNativeFreeMapDefaultDifficultyIndex;
    // Seed StageConfig's native unmodified item-count default after
    // TeamConfig's per-map FixCondition override. The standalone StageConfig
    // screen may change it before the native SetFreeItem pass.
    application->gameRuntime().state().freeMapInitialItemCountA82C =
        game::nativeDefaultFreeMapInitialItemCount(actualMapId);
    application->gameRuntime().state().enteredStateMaskA7EC =
        enteredStateMaskA7EC;
    application->gameRuntime().state().ruinStateFlagsA810 =
        initialRuinStateFlagsA810;
    application->gameRuntime().state().scriptTimerValueA714 =
        initialScriptTimerValueA714;
    // A newly constructed Game has no outstanding BombAnimation pass. Seed
    // the Game-wide +0xA806 gate and its two updateBombItem accumulator words
    // to their empty starting state; later logical turnEnd owns setting the
    // gate and updateBombItem owns the counter mutations/clear.
    (void)application->gameRuntime().bombItemRuntimeState().setAnimationFlag(0);
    (void)application->gameRuntime().bombItemRuntimeState().setLossCounters(
        std::array<std::int32_t, 2>{{0, 0}});
    if (initialEventArmyIndexA800.has_value()) {
        (void)application->gameRuntime().bombItemRuntimeState()
            .setMatchArmyIndex(*initialEventArmyIndexA800);
    }
    if (initialSallyModeRawFields.has_value()) {
        application->gameRuntime().sallyModeRuntimeState().restoreRawFields(
            *initialSallyModeRawFields);
        // SallyModeRawFields.activeStateIndex is the same native Game
        // +0xA7E8 word consumed by IsTroops and the troop(direction) gate.
        // Keep the Game global and Sally projection on one authoritative value.
        application->gameRuntime().state().activeStateIndexA7E8 =
            initialSallyModeRawFields->activeStateIndex;
    }

    // MapData::SetRegulation bit 0x02 overrides the four runtime general IDs
    // from section bytes +3..+6. Without this exact native gate, leave all
    // user-selected TeamConfig general IDs unknown rather than inventing them.
    // A native STATE_DATA snapshot (for example one supplied by a
    // TeamConfig/SaveData owner) already contains the authoritative General
    // words. Mirror known +0x14 values into the Game-side Script/router
    // projection; leave missing rows unknown.
    for (std::size_t stateIndex = 0;
         stateIndex < game::kStateCount; ++stateIndex) {
        const auto generalId =
            application->gameRuntime().mapRuntime().stateDataRuntime()
                .generalIndex(static_cast<std::int32_t>(stateIndex));
        if (generalId.has_value()) {
            application->gameRuntime().state().stateGeneralIdsA14[stateIndex] =
                *generalId;
        }
    }

    const auto& rawPrefix =
        application->gameRuntime().mapRuntime().map().rawPrefix;
    if (rawPrefix[0] == 0x31u && (rawPrefix[11] & 0x02u) != 0u) {
        for (std::size_t stateIndex = 0; stateIndex < 4u; ++stateIndex) {
            const std::int32_t generalId =
                static_cast<std::int32_t>(rawPrefix[3u + stateIndex]);
            application->gameRuntime().state().stateGeneralIdsA14[stateIndex] =
                generalId;
            // SetRegulation is later than startFreeGame/FreeModeData and
            // therefore owns the final STATE_DATA +0x14 values. Store that
            // exact field in StateDataRuntime even when no complete 0xAC
            // raw image has been supplied by this SDL host.
            if (!application->gameRuntime().mapRuntime()
                     .stateDataRuntime().setGeneralIndex(
                         static_cast<std::int32_t>(stateIndex), generalId)) {
                result.error =
                    GameApplicationCreateError::native_state_data_snapshot_restore_failed;
                return result;
            }
        }
    }

    application->gameRuntime().restoreNativeScriptEventSnapshot(scriptEvents.snapshot);

    result.application = std::move(application);
    result.error = GameApplicationCreateError::none;
    return result;
}


GameApplicationCreateResult GameApplication::createFromStoryFiles(
    const std::filesystem::path& mapDatPath,
    const std::filesystem::path& stageDatPath,
    std::size_t storyStageIndex,
    std::int32_t playerGeneralId,
    std::int32_t gameSceneId,
    std::size_t armySlotCount,
    engine::GameEngineHost& gameHost,
    engine::ManagerRuntimeHost& managerHost,
    GamePlatformServices& platformServices,
    std::filesystem::path saveDataSkipPreferenceDirectory,
    std::shared_ptr<engine::GameSuspendPreferenceDataStore>
        gameSuspendPreferenceStore) {
    GameApplicationCreateResult result{};

    // Story and Free Map are separate native resources with separate section
    // counts. Do not route map.dat through FreeMapScenario.
    resources::StoryMapResource storyMap;
    result.storyMapResourceError = storyMap.loadFromFile(mapDatPath);
    if (result.storyMapResourceError !=
        resources::StoryMapResourceError::none) {
        result.error = GameApplicationCreateError::resource_load_failed;
        return result;
    }
    if (storyStageIndex >= storyMap.sectionCount()) {
        result.error = GameApplicationCreateError::map_state_copy_failed;
        return result;
    }

    const auto parsedSection = storyMap.parseSection(storyStageIndex);
    if (!parsedSection) {
        result.error = GameApplicationCreateError::map_state_copy_failed;
        return result;
    }
    const game::MapStateCopyResult copied =
        game::copyMapState(storyStageIndex, parsedSection.section);
    result.mapStateError = copied.error;
    if (!copied) {
        result.error = GameApplicationCreateError::map_state_copy_failed;
        return result;
    }

    resources::StoryStageDataError stageError{};
    const resources::StoryStageData storyStage =
        resources::StoryStageData::loadFromFile(stageDatPath, stageError);
    result.storyStageDataError = stageError;
    if (stageError != resources::StoryStageDataError::none) {
        result.error = GameApplicationCreateError::resource_load_failed;
        return result;
    }
    if (storyStage.stage(storyStageIndex) == nullptr) {
        result.error = GameApplicationCreateError::resource_load_failed;
        return result;
    }
    if (playerGeneralId < 0 ||
        playerGeneralId >= static_cast<std::int32_t>(
            game::native_free_map_item_detail::kGeneralIdCount)) {
        result.error = GameApplicationCreateError::native_state_data_snapshot_restore_failed;
        return result;
    }

    script::ScriptEventMapLoadResult scriptEvents =
        script::loadFreeMapScriptEvents(
            copied.state,
            script::ScriptEventMapPrefixPolicy::story_mode3_compatibility);
    result.storyMode3CompatibilityRecoveryUsed =
        scriptEvents.directory.storyMode3CompatibilityRecovery;
    result.scriptEventError = scriptEvents.error;
    if (!scriptEvents) {
        result.error = GameApplicationCreateError::script_event_data_parse_failed;
        return result;
    }

    std::unique_ptr<GameApplication> application =
        std::make_unique<GameApplication>(
            gameSceneId, copied.state, armySlotCount,
            gameHost, managerHost, platformServices,
            std::move(saveDataSkipPreferenceDirectory),
            std::move(gameSuspendPreferenceStore));
    result.saveDataSkipLoadStatus = application->saveDataSkipLoadStatus();
    if (result.saveDataSkipLoadStatus !=
            script::SaveDataSkipLoadStatus::loaded &&
        result.saveDataSkipLoadStatus !=
            script::SaveDataSkipLoadStatus::defaults_used) {
        result.error = GameApplicationCreateError::save_data_skip_load_failed;
        return result;
    }
    if (!application->gameSceneRegistered()) {
        result.error = GameApplicationCreateError::game_scene_registration_failed;
        return result;
    }

    const auto initialEventFlags = gameHost.scriptInitialEventFlagState();
    if (initialEventFlags.has_value()) {
        scriptEvents.snapshot.eventFlags = *initialEventFlags;
    }

    // Story initState(0) uses the selected player's General from its in-memory
    // current-state source. Other state selectors are read from stage.dat;
    // selector values remain 1, 2 and 3 (the native getter uses selector-1).
    game::MapRouteRuntime initialMapRoute(copied.state, armySlotCount);
    game::StateDataRuntime& initialStateData =
        initialMapRoute.stateDataRuntime();
    if (!initialStateData.setGeneralIndex(0, playerGeneralId)) {
        result.error =
            GameApplicationCreateError::native_state_data_snapshot_restore_failed;
        return result;
    }
    const resources::StoryStageRecord* stageRecord =
        storyStage.stage(storyStageIndex);

    // Story stage.dat stores a five-slot item row alongside each of its
    // three non-player General selectors. Keep the player row empty until
    // the native player item-selection flow is connected; do not synthesize
    // inventory or borrow Free Map's SetFreeItem random generator.
    game::StateDataItemInventorySnapshot storyInventories{};
    for (auto& row : storyInventories) row.fill(-1);
    for (std::size_t stateIndex = 1u;
         stateIndex < game::kStateCount;
         ++stateIndex) {
        const resources::StoryStageSelectorData& selector =
            stageRecord->selectors[stateIndex - 1u];
        if (!initialStateData.setGeneralIndex(
                static_cast<std::int32_t>(stateIndex),
                selector.generalIndex)) {
            result.error =
                GameApplicationCreateError::native_state_data_snapshot_restore_failed;
            return result;
        }
        for (std::size_t slot = 0u;
             slot < game::kItemInventorySlotCount;
             ++slot) {
            storyInventories[stateIndex][slot] = selector.itemValues[slot];
        }
    }
    if (!initialStateData.setItemInventorySnapshot(storyInventories)) {
        result.error =
            GameApplicationCreateError::native_state_data_snapshot_restore_failed;
        return result;
    }

    script::ScriptEventMainHeadBaseIndices mainHeadBaseIndices{};
    for (std::size_t stateIndex = 0;
         stateIndex < game::kStateCount;
         ++stateIndex) {
        mainHeadBaseIndices[stateIndex] =
            initialStateData.mainHeadBaseIndex(
                static_cast<std::int32_t>(stateIndex));
    }
    script::ScriptEventBasePredicateInputs basePredicateInputs{};
    for (std::size_t baseIndex = 0;
         baseIndex < game::kBaseCount;
         ++baseIndex) {
        const game::BaseRuntimeRecord* base =
            initialMapRoute.baseRuntime().base(
                static_cast<std::int32_t>(baseIndex));
        if (base != nullptr) {
            basePredicateInputs.ownerStateIndices[baseIndex] =
                static_cast<std::int32_t>(base->ownerStateIndex);
            basePredicateInputs.baseTypeIndices[baseIndex] =
                static_cast<std::int32_t>(base->baseTypeIndex);
        }
    }
    script::ScriptExpressionVariableInputs expressionVariables{};
    expressionVariables.turnCountA7F8 = 0;
    expressionVariables.neutralBaseCount =
        initialMapRoute.neutralBaseCount();
    expressionVariables.aliveStateCount =
        script::evaluateGetAliveStateCount(
            std::nullopt, std::nullopt);
    expressionVariables.soldierCountByExpressionArgument[0] =
        initialMapRoute.nativeGetSoldierCount(-1);
    for (std::size_t stateIndex = 0;
         stateIndex < game::kStateCount;
         ++stateIndex) {
        expressionVariables.baseCountByState[stateIndex] =
            initialMapRoute.baseCountForState(
                static_cast<std::int32_t>(stateIndex));
        expressionVariables.soldierCountByExpressionArgument[stateIndex + 1u] =
            initialMapRoute.nativeGetSoldierCount(
                static_cast<std::int32_t>(stateIndex));
        expressionVariables.teamIndexByState[stateIndex] =
            initialStateData.teamIndex(
                static_cast<std::int32_t>(stateIndex));
        expressionVariables.generalIndexByState[stateIndex] =
            initialStateData.generalIndex(
                static_cast<std::int32_t>(stateIndex));
    }

    // First Story section EventDataInit reserves its unconditional type-0
    // script immediately and stores type-1 in the deferred-start slot. No
    // Free Map mask, StageConfig or initial-item generation is applied here.
    const script::ScriptEventMapInitResult initializedEvents =
        script::initializeFreeMapScriptEvents(
            scriptEvents.snapshot, nullptr, std::nullopt,
            &mainHeadBaseIndices, &basePredicateInputs, &storyInventories,
            &expressionVariables, 0);
    result.scriptEventInitError = initializedEvents.error;
    if (!initializedEvents) {
        result.error = GameApplicationCreateError::script_event_init_failed;
        return result;
    }

    auto& runtime = application->gameRuntime();
    auto& state = runtime.state();
    auto& runtimeStateData = runtime.mapRuntime().stateDataRuntime();
    if (!runtimeStateData.setGeneralIndex(0, playerGeneralId)) {
        result.error =
            GameApplicationCreateError::native_state_data_snapshot_restore_failed;
        return result;
    }
    if (!runtimeStateData.setItemInventorySnapshot(storyInventories)) {
        result.error =
            GameApplicationCreateError::native_state_data_snapshot_restore_failed;
        return result;
    }
    for (std::size_t stateIndex = 1u;
         stateIndex < game::kStateCount;
         ++stateIndex) {
        const std::int32_t nativeGeneral =
            stageRecord->selectors[stateIndex - 1u].generalIndex;
        if (!runtimeStateData.setGeneralIndex(
                static_cast<std::int32_t>(stateIndex), nativeGeneral)) {
            result.error =
                GameApplicationCreateError::native_state_data_snapshot_restore_failed;
            return result;
        }
    }

    state.dialogExceptionValue = 0; // Scene::Game::startStoryGame selector.
    state.activeStateIndexA7E8 = 0;
    state.processSelector = 0;      // IntroductionText is the Story entry process.
    state.mapIndexA7E0 = static_cast<std::int32_t>(storyStageIndex);
    state.rawWordA890 = 0;
    state.scriptTimerFlagsA710 = std::uint8_t{0};
    state.scriptTimerValueA714 = 0;
    state.cameraScaleA644 = 0.5F;
    state.stateGeneralIdsA14[0] = playerGeneralId;
    for (std::size_t stateIndex = 1u;
         stateIndex < game::kStateCount;
         ++stateIndex) {
        state.stateGeneralIdsA14[stateIndex] =
            stageRecord->selectors[stateIndex - 1u].generalIndex;
    }
    // The confirmed fresh Story call is GameStart(false); apply its shared
    // owned runtime reset, including the four native Game +0xA810 ruin flags.
    runtime.applyNativeGameStart(false);
    (void)runtime.bombItemRuntimeState().setAnimationFlag(0);
    runtime.restoreNativeScriptEventSnapshot(scriptEvents.snapshot);

    result.application = std::move(application);
    result.error = GameApplicationCreateError::none;
    return result;
}

GameApplication::~GameApplication() {
    shutdown();
    if (saveDataSkipServiceBound_) {
        gameHost_.unbindSaveDataSkipPersistenceHost(
            &saveDataSkipServices_.persistenceHost());
        saveDataSkipServiceBound_ = false;
    }
}

engine::GameSuspendResumePrepareResult
GameApplication::prepareOuterSuspendResume(
    const std::uint8_t* littleEndianBytes,
    std::size_t byteCount) {
    if (pendingOuterSuspendResumePlan_.has_value()) {
        engine::GameSuspendResumePrepareResult result{};
        result.status =
            engine::GameSuspendResumePrepareStatus::resume_plan_already_pending;
        return result;
    }
    auto result = engine::prepareGameSuspendResumeBeforeGameStart(
        gameRuntime_, littleEndianBytes, byteCount);
    if (result.plan.has_value()) {
        pendingOuterSuspendResumePlan_ = *result.plan;
    }
    return result;
}

GameApplicationSuspendResumePrepareResult
GameApplication::prepareOuterSuspendResumeFromManagerRequest(
    engine::ManagerRuntime& manager,
    engine::GameSuspendPreferenceDataStore& preferenceStore) {
    GameApplicationSuspendResumePrepareResult result{};
    const auto nativeMode = manager.pendingGameResumeMode();
    if (!nativeMode.has_value()) {
        result.status =
            GameApplicationSuspendResumePrepareStatus::manager_resume_request_unavailable;
        return result;
    }

    engine::GameSuspendResumeMode mode{};
    if (*nativeMode == engine::ManagerRuntime::kStoryResumeMode) {
        mode = engine::GameSuspendResumeMode::story;
    } else if (*nativeMode == engine::ManagerRuntime::kFreeMapResumeMode) {
        mode = engine::GameSuspendResumeMode::free_map;
    } else {
        result.status =
            GameApplicationSuspendResumePrepareStatus::invalid_resume_mode;
        return result;
    }

    result = prepareOuterSuspendResumeFromPreferences(
        preferenceStore, mode);
    result.resumeMode = mode;
    return result;
}

GameApplicationSuspendResumePrepareResult
GameApplication::prepareOuterSuspendResumeFromManagerRequest(
    engine::ManagerRuntime& manager) {
    if (!configuredGameSuspendPreferenceStore_) {
        GameApplicationSuspendResumePrepareResult result{};
        result.status =
            GameApplicationSuspendResumePrepareStatus::preference_store_unavailable;
        return result;
    }
    return prepareOuterSuspendResumeFromManagerRequest(
        manager, configuredGameSuspendPreferenceStore_);
}

GameApplicationSuspendResumePrepareResult
GameApplication::prepareOuterSuspendResumeFromManagerRequest(
    engine::ManagerRuntime& manager,
    std::shared_ptr<engine::GameSuspendPreferenceDataStore> preferenceStore) {
    GameApplicationSuspendResumePrepareResult result{};
    const auto nativeMode = manager.pendingGameResumeMode();
    if (!nativeMode.has_value()) {
        result.status =
            GameApplicationSuspendResumePrepareStatus::manager_resume_request_unavailable;
        return result;
    }

    engine::GameSuspendResumeMode mode{};
    if (*nativeMode == engine::ManagerRuntime::kStoryResumeMode) {
        mode = engine::GameSuspendResumeMode::story;
    } else if (*nativeMode == engine::ManagerRuntime::kFreeMapResumeMode) {
        mode = engine::GameSuspendResumeMode::free_map;
    } else {
        result.status =
            GameApplicationSuspendResumePrepareStatus::invalid_resume_mode;
        return result;
    }

    result = prepareOuterSuspendResumeFromPreferences(
        std::move(preferenceStore), mode);
    result.resumeMode = mode;
    return result;
}

GameApplicationSuspendResumePrepareResult
GameApplication::prepareOuterSuspendResumeFromPreferences(
    std::shared_ptr<engine::GameSuspendPreferenceDataStore> preferenceStore,
    engine::GameSuspendResumeMode mode) {
    if (!preferenceStore) {
        GameApplicationSuspendResumePrepareResult result{};
        result.status =
            GameApplicationSuspendResumePrepareStatus::preference_store_unavailable;
        result.resumeMode = mode;
        return result;
    }

    auto result = prepareOuterSuspendResumeFromPreferences(
        *preferenceStore, mode);
    if (result) {
        // The reference overload records the active pointer/key. Keep the
        // actual object alive until successful post-map completion.
        pendingOuterSuspendPreferenceStoreOwner_ = std::move(preferenceStore);
        pendingOuterSuspendPreferenceStore_ =
            pendingOuterSuspendPreferenceStoreOwner_.get();
    }
    return result;
}

GameApplicationSuspendResumePrepareResult
GameApplication::prepareOuterSuspendResumeFromPreferences(
    engine::GameSuspendPreferenceDataStore& preferenceStore,
    engine::GameSuspendResumeMode mode) {
    GameApplicationSuspendResumePrepareResult result{};
    if (pendingOuterSuspendResumePlan_.has_value()) {
        result.status =
            GameApplicationSuspendResumePrepareStatus::resume_plan_already_pending;
        return result;
    }

    result.preferenceKey = engine::gameSuspendPreferenceKey(mode);
    if (result.preferenceKey.empty()) {
        result.status =
            GameApplicationSuspendResumePrepareStatus::invalid_resume_mode;
        return result;
    }

    result.resumeMode = mode;
    // Scene::Game::startResumeGame(int) stores its 0/1 mode in Game +0xA7E4
    // before suspendLoad chooses the matching NSUserDefaults key.
    gameRuntime_.state().dialogExceptionValue =
        static_cast<std::int32_t>(mode);

    engine::GameSuspendPreferenceReadResult storedData{};
    try {
        storedData = preferenceStore.readDataForKey(result.preferenceKey);
    } catch (...) {
        result.status =
            GameApplicationSuspendResumePrepareStatus::preference_read_failed;
        return result;
    }

    if (storedData.status ==
        engine::GameSuspendPreferenceReadStatus::not_found) {
        result.status =
            GameApplicationSuspendResumePrepareStatus::preference_not_found;
        return result;
    }
    if (storedData.status !=
        engine::GameSuspendPreferenceReadStatus::found) {
        result.status =
            GameApplicationSuspendResumePrepareStatus::preference_read_failed;
        return result;
    }

    result.preparation = prepareOuterSuspendResume(
        storedData.bytes.data(), storedData.bytes.size());
    result.status = result.preparation
        ? GameApplicationSuspendResumePrepareStatus::ready
        : GameApplicationSuspendResumePrepareStatus::payload_prepare_failed;
    if (result) {
        // NSUserDefaults storage is owned by the caller and must remain alive
        // until the successful post-map phase below clears this native key.
        pendingOuterSuspendPreferenceStore_ = &preferenceStore;
        pendingOuterSuspendPreferenceKey_ = result.preferenceKey;
    }
    return result;
}

engine::GameSuspendResumeRestoreResult
GameApplication::restoreOuterSuspendResumeAfterGameStart() {
    if (!pendingOuterSuspendResumePlan_.has_value()) {
        engine::GameSuspendResumeRestoreResult result{};
        result.status =
            engine::GameSuspendResumeRestoreStatus::resume_plan_unavailable;
        return result;
    }
    auto result = engine::restoreGameSuspendAfterGameStart(
        gameRuntime_, *pendingOuterSuspendResumePlan_);
    if (result) {
        // Native Scene::Game::startResumeGame() clears the selected defaults
        // key after suspendLoad() returns. In the portable two-phase path,
        // wait until the staged post-map restore has committed successfully;
        // failures retain both the plan and key so map-load can be retried.
        if (pendingOuterSuspendPreferenceStore_ != nullptr &&
            pendingOuterSuspendPreferenceKey_.has_value()) {
            pendingOuterSuspendPreferenceStore_->removeObjectForKey(
                *pendingOuterSuspendPreferenceKey_);
            (void)pendingOuterSuspendPreferenceStore_->synchronize();
            pendingOuterSuspendPreferenceStore_ = nullptr;
            pendingOuterSuspendPreferenceKey_.reset();
            pendingOuterSuspendPreferenceStoreOwner_.reset();
        }
        pendingOuterSuspendResumePlan_.reset();
    }
    return result;
}

bool GameApplication::start(const ApplicationConfig& config) {
    if (!gameSceneRegistered_) {
        return false;
    }
    if (saveDataSkipLoadStatus_ != script::SaveDataSkipLoadStatus::loaded &&
        saveDataSkipLoadStatus_ != script::SaveDataSkipLoadStatus::defaults_used) {
        constructionError_ = "failed to load SaveData::Skip preference blob";
        return false;
    }
    // The constructor performs the load/bind before the first frame; this
    // guard keeps direct construction and repeated start() calls explicit.
    return platformApplication_.start(config, host_);
}

bool GameApplication::iterate() {
    return platformApplication_.iterate();
}

bool GameApplication::run(const ApplicationConfig& config) {
    if (!start(config)) {
        return false;
    }

    while (platformApplication_.iterate()) {
    }

    platformApplication_.shutdown();
    return true;
}

void GameApplication::shutdown() noexcept {
    platformApplication_.shutdown();
}

bool GameApplication::running() const noexcept {
    return platformApplication_.running();
}

SDL_Window* GameApplication::window() const noexcept {
    return platformApplication_.window();
}

const std::string& GameApplication::lastError() const noexcept {
    if (!constructionError_.empty()) {
        return constructionError_;
    }
    return platformApplication_.lastError();
}

} // namespace hills_and_rivers::platform::sdl3
