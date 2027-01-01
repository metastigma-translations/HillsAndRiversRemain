#pragma once

// Platform-neutral execution shell for the recovered GameScene control flow.
// SDL, graphics, audio and storage belong in adapters; game rules stay in core.

#include "../game/map_route_runtime.hpp"
#include "../game/base_soldier_power_runtime.hpp"
#include "../game/computer_ai_runtime.hpp"
#include "../game/free_map_item_inventory_runtime.hpp"
#include "../game/ordinary_item_use_runtime.hpp"
#include "../game/shield_item_use_runtime.hpp"
#include "../game/draft_item_use_runtime.hpp"
#include "../game/hold_item_use_runtime.hpp"
#include "../game/field_hq_item_use_runtime.hpp"
#include "../game/bomb_item_use_runtime.hpp"
#include "../game/battle_func_movement_pass.hpp"
#include "../game/native_cannon_target_runtime.hpp"
#include "../game/native_cannon_bombard_runtime.hpp"
#include "../game/army_arrival_runtime.hpp"
#include "../battle/native_mt19937.hpp"
#include "../game/battle_runtime.hpp"
#include "../game/game_suspend_result_tier_history_projection.hpp"
#include "../game/override_map_runtime.hpp"
#include "../game/override_map_rewrite_runtime.hpp"
#include "../game/game_suspend_override_map_replay_executor.hpp"
#include "../game/turn_end_func_runtime.hpp"
#include "../game/logical_turn_end_runtime.hpp"
#include "../script/script_event_runtime.hpp"
#include "../script/script_event_controller.hpp"
#include "../script/script_event_text_command.hpp"
#include "../script/script_event_text_runtime.hpp"
#include "../script/save_data_skip_persistence_host.hpp"
#include "../events/native_event_flags.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <utility>

namespace hills_and_rivers::engine {

// Narrow host seam for the confirmed process-9 sequence after TurnEndFunc,
// SetGameEnd and BombardFunc. The caller invokes this stage at the native
// updateLavaAnimation -> updateBombItem -> WarInfo::update insertion point.
class GamePlayPostLavaHost {
public:
    virtual ~GamePlayPostLavaHost() = default;
    virtual void updateLavaAnimation() = 0;
    virtual void updateBombAnimation() = 0;
    virtual bool bombAnimationHasPendingEffects() const = 0;
    virtual void updateWarInfo() = 0;
};

// Host seam for the confirmed outer process-9 GamePlay call order. This is
// deliberately not registered automatically: every callback must be bound
// to the actual Game/presentation owner before process 9 can report success.
class GamePlayProcess9Host : public game::LogicalTurnEndHost,
                             public GamePlayPostLavaHost {
public:
    ~GamePlayProcess9Host() override = default;

    // Outer GamePlay operations.
    virtual void updateCharacter() = 0;
    virtual void updateComputer() = 0;
    virtual bool setGameEnd() = 0;
    virtual void bombardFunc() = 0;
    // Clears the platform's pending end-of-game notifications. This is the
    // presentation seam corresponding to ChangeBaseUser::clearQueue; adapters
    // must not claim native deque parity unless they actually own that queue.
    virtual void clearGameEndNotifications() = 0;

    // Remaining TurnEndFunc tail services. Script::getTimerMax is the
    // native ARMv6/ARMv7 constant implemented by the core timer helper.
    virtual void writeScriptTimerValue(std::int32_t value) = 0;
    virtual void eventCheckTimerTypeFive() = 0;
    virtual void sendTurnEnd() = 0;
};

enum class GamePlayProcess9Status {
    success,
    turn_end_failed,
    game_end_failed,
    bomb_stage_failed
};

struct GamePlayProcess9Result {
    GamePlayProcess9Status status{GamePlayProcess9Status::turn_end_failed};
    game::TurnEndFuncPassResult turnEnd{};
    game::LogicalTurnEndResult logicalTurnEnd{};
    game::BombItemUpdateResult bomb{};
    bool logicalTurnEndCalled{false};
    bool computerUpdateCalled{false};
    bool turnEndReturnedForNetworkClient{false};
    bool gameEndTransitionScheduled{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == GamePlayProcess9Status::success;
    }
};

inline constexpr std::int32_t kNativeProcessDispatchLast = 22;
inline constexpr std::int32_t kNativeSetProcessLast = 23;
inline constexpr std::size_t kNativeProcessDispatchCount =
    static_cast<std::size_t>(kNativeProcessDispatchLast + 1);

enum class ProcessSelectorStatus {
    success,
    out_of_range
};

enum class ProcessHandlerStatus {
    not_called,
    completed,
    yielded,
    failed
};

enum class SceneUpdateDisposition {
    texture_loading,
    dialog_blocked,
    start_animation,
    script_blocked,
    invalid_process_selector,
    process_handler_missing,
    process_completed,
    process_yielded,
    process_failed
};

struct GameEngineState {
    // Raw Game +0xABC0 gate: Game::update enters GameScene only when > 15.
    std::int32_t gameSceneGateValue{16};
    // Raw Game +0xA7E4 value: updateDialog's nonzero return is bypassed only at 5.
    // This single field is also the logical turnEnd AddSoldier mode selector.
    std::int32_t dialogExceptionValue{0};
    // Raw Game +0xA844 process selector.
    std::int32_t processSelector{0};
    // Game +0xA87C is the EventText dialog mode consumed by Game::skip().
    // EventText appends enter mode 7; Game::skip clears it after EventText::skip.
    std::optional<std::int32_t> dialogModeA87C{};
    // EventText::skipEnd sets Game +0xBE3; Game::updateDialog consumes the
    // latch and calls Game::skip. Kept distinct from the dialog-mode field.
    bool eventTextSkipEndLatchBE3{false};
    // Game-owned MapView values restored from the five-word outer camera
    // auxiliary block: scale A644 and normalized scroll position A648/A64C.
    std::optional<float> cameraScaleA644{};
    std::optional<float> mapViewPositionA648{};
    std::optional<float> mapViewPositionA64C{};
    // Game +0xA890 is read by fade/start transitions; leave it unknown until
    // an owning native path (for example GameSceneInit/updateGameEnd) writes it.
    std::optional<std::int32_t> rawWordA890{};
    // Raw Game +0xA7E0 map/stage index, seeded from the owned MapState.
    std::optional<std::int32_t> mapIndexA7E0{};
    // Game +0xA82C is the Free Map SetFreeItem pass count copied from
    // FreeModeData +0x08 on a fresh start. Resume's pre-restore read is not
    // modelled as a known value here.
    std::optional<std::int32_t> freeMapInitialItemCountA82C{};
    // Free Map difficulty and the active STATE_DATA index are restored from
    // separate words in the outer suspend prefix, after GameStart(true).
    std::optional<std::int32_t> difficultyIndexA7F0{};
    std::optional<std::int32_t> activeStateIndexA7E8{};
    // Game +0xA888: base target selected by the native no-argument ComputerUseItem pass.
    std::optional<std::int32_t> itemUseTargetBaseA888{};
    // Game +0xA7F4: WinInfo message-vector selector written by opcode14
    // (winInfoScript). Fresh Free Map GameStart initializes it to 100.
    std::optional<std::int32_t> rawWordA7F4{};
    // Game +0xA7FC remains a raw serialized word without an assigned owner.
    std::optional<std::int32_t> rawWordA7FC{};
    // Raw words written by the confirmed GameStart(false) reset block.
    // Keep source-level names unassigned where the native field is still raw.
    std::optional<std::array<std::int32_t, 5>> rawWordsA814{};
    std::optional<std::uint8_t> rawByteA828{};
    std::optional<std::int32_t> rawWordAC3C{};
    std::optional<std::int32_t> rawWordAC40{};
    // Game::GameC2 clears [Game+0xA854, Game+0xA87C); suspend persists this
    // ten-word result-tier history verbatim at fixed-prefix words 37..46.
    std::array<std::int32_t, game::kGameSuspendResultTierHistoryWordCount>
        resultTierHistoryA854{};

    // Native Game::update increments this signed counter before its scene gate.
    // It is the left operand in ComputerUseItem(state,accumulator)'s cadence gate.
    std::int32_t gameUpdateCounterA690{0};             // Game +0xA690
    // Additional native Game globals consumed by TurnEndFunc/turnEnd().
    // Keep unavailable values optional; never fabricate a zero default.
    std::optional<std::int32_t> turnCountA7F8{};       // Game +0xA7F8
    // Also supplies hasWinner(): native hasWinner() is true exactly when
    // Game +0xA850 is not -1.
    std::optional<std::int32_t> stateLoopGateA850{};   // Game +0xA850
    std::optional<std::uint32_t> enteredStateMaskA7EC{}; // Game +0xA7EC
    // Four Game +0xA810 ruin flags. Optional distinguishes an unowned Game /
    // suspend snapshot from a fresh GameStart(false) all-false initialization.
    std::optional<std::array<bool, 4>> ruinStateFlagsA810{};
    // Script subobject is embedded at Game +0x04, so these fields are also
    // directly addressable as Game +0x10/+0x14. getTimerMax is the native
    // paired-slice constant owned by game_script_timer_pass.hpp.
    std::optional<std::uint8_t> scriptTimerFlagsA710{}; // Script +0x0C
    std::optional<std::int32_t> scriptTimerValueA714{}; // Script +0x10
    // Four native STATE_DATA[0..3] +0x14 general IDs; unknown until a
    // TeamConfig selection or section regulation override supplies them.
    std::array<std::optional<std::int32_t>, 4> stateGeneralIdsA14{};
};

// Sidecar continuation for EventCheck work interrupted after Game +0xA810
// was already written. This is runtime orchestration state, not a native Game
// field or a suspend-payload word.
struct NativeSetGameEndPendingEventCheck {
    std::int32_t stateIndex{-1};
    std::int32_t selector{4};
};

// Snapshot of the selected Game globals and the bounded embedded-Script
// projection owned by the portable engine. It is not a byte image of either
// native object; map-owned BASE/STATE/ARMY tables use their separate composite type.
struct GameEngineGlobalsSnapshot {
    GameEngineState game{};
    std::int32_t turnEndCountdownA744{0};
    game::BombItemRuntimeRawFields bombItem{};
    game::SallyModeRawFields sallyMode{};
    std::optional<script::ScriptEventRuntimeSnapshot> scriptEvents{};
    script::ScriptEventTextSnapshot eventText{};
    game::OverrideMapRuntime::Snapshot mapFillOverrides{};
    game::OverrideMapRewriteRuntime::Snapshot mapRewriteOverrides{};
    // Separate Scene::Game translation-unit static Common::Rand stream.
    // This belongs to the portable process snapshot, not the native Game
    // object or its fixed-prefix suspend payload.
    std::optional<battle::NativeMt19937Snapshot> gameLocalRandom{};
    std::optional<NativeSetGameEndPendingEventCheck>
        pendingSetGameEndEventCheck{};
    bool process9SetGameEndPhasePending{false};
};

struct SceneUpdateResult {
    SceneUpdateDisposition disposition{
        SceneUpdateDisposition::invalid_process_selector};
    std::int32_t processSelector{-1};
    ProcessHandlerStatus handlerStatus{ProcessHandlerStatus::not_called};
};

enum class BattleFuncExecutionStatus {
    success,
    movement_pass_failed,
    script_event_check_failed,
    get_base_path_failed
};

enum class ComputerAvoidBombStatus {
    success,
    state_not_entered,
    state_ruined,
    invalid_state_index,
    difficulty_unavailable,
    general_id_unavailable,
    invalid_general_id,
    game_random_unavailable,
    army_snapshot_unavailable,
    bomb_state_unavailable,
    base_state_unavailable,
    dispatch_pool_unavailable,
    neighbor_state_unavailable,
    passability_state_unavailable,
    route_setup_failed,
    chain_state_unavailable,
    speed_timer_unavailable,
    speed_update_failed,
    script_event_unavailable,
    script_event_failed,
    dispatch_commit_failed
};

struct ComputerAvoidBombEvacuation {
    std::size_t armySlot{0};
    std::int32_t bombOwnerState{-1};
    std::int32_t sourceBaseIndex{-1};
    std::int32_t targetBaseIndex{-1};
    std::int32_t direction{-1};
    std::int32_t soldierCount{0};
};

struct ComputerAvoidBombResult {
    ComputerAvoidBombStatus status{ComputerAvoidBombStatus::success};
    std::int32_t stateIndex{-1};
    std::int32_t difficultyIndex{-1};
    std::int32_t generalId{-1};
    std::int32_t randomThreshold{0};
    std::int32_t randomRoll{-1};
    std::array<ComputerAvoidBombEvacuation, game::kStateCount> evacuations{};
    std::size_t evacuationCount{0};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ComputerAvoidBombStatus::success;
    }
};

enum class ComputerMoveHeadStatus {
    success,
    invalid_state_index,
    important_base_failed,
    main_head_unavailable,
    field_hq_unavailable,
    main_head_write_failed,
    script_event_unavailable,
    script_event_failed
};

struct ComputerMoveHeadResult {
    ComputerMoveHeadStatus status{ComputerMoveHeadStatus::success};
    std::int32_t stateIndex{-1};
    std::int32_t selectedBaseIndex{-1};
    std::optional<std::int32_t> previousMainHeadBaseIndex{};
    std::optional<std::int32_t> fieldHqBaseIndex{};
    bool mainHeadWritten{false};
    bool eventCheckRequired{false};
    std::optional<script::ScriptEventCheckResult> eventCheck{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ComputerMoveHeadStatus::success;
    }
};

enum class ComputerSendArmyStatus {
    success,
    invalid_state_index,
    entered_state_mask_unavailable,
    state_not_entered,
    active_state_unavailable,
    active_state_is_computer_state,
    ruin_flags_unavailable,
    state_ruined,
    difficulty_unavailable,
    army_snapshot_unavailable,
    main_head_unavailable,
    team_index_unavailable,
    candidate_path_unavailable,
    important_base_failed,
    no_important_base,
    source_state_unavailable,
    passability_unavailable,
    neighbor_state_unavailable,
    no_source_route,
    source_garrison_unavailable,
    game_random_unavailable,
    direction_reservation_unavailable,
    invalid_amount,
    route_setup_failed,
    chain_state_unavailable,
    speed_timer_unavailable,
    speed_update_failed,
    script_event_unavailable,
    script_event_failed,
    dispatch_commit_failed
};

struct ComputerSendArmyResult {
    ComputerSendArmyStatus status{ComputerSendArmyStatus::success};
    std::int32_t stateIndex{-1};
    std::int32_t difficultyIndex{-1};
    std::size_t freeArmySlot{0};
    std::int32_t inFlightArmyCount{0};
    std::array<std::int32_t, game::kBaseCount> importantBaseCandidates{};
    std::size_t importantBaseCandidateCount{0};
    std::int32_t importantBaseIndex{-1};
    std::int32_t sourceBaseIndex{-1};
    std::int32_t outerNeighborDirection{-1};
    std::int32_t pathDirection{-1};
    std::int32_t pathMetric{100};
    std::int32_t randomBound{0};
    std::int32_t randomLoss{0};
    std::int32_t dispatchedSoldiers{0};
    std::int32_t targetBaseIndex{-1};
    bool randomDrawConsumed{false};
    bool directionReservationWasClear{false};
    bool routeCommitted{false};
    std::optional<script::ScriptEventCheckResult> routeEventCheck{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ComputerSendArmyStatus::success;
    }
};

enum class ComputerRetreatStatus {
    success,
    invalid_state_index,
    entered_state_mask_unavailable,
    state_not_entered,
    active_state_unavailable,
    active_state_is_computer_state,
    ruin_flags_unavailable,
    state_ruined,
    difficulty_unavailable,
    general_id_unavailable,
    invalid_general_id,
    base_snapshot_unavailable,
    army_snapshot_unavailable,
    source_state_unavailable,
    source_garrison_unavailable,
    base_power_unavailable,
    team_index_unavailable,
    passability_unavailable,
    destination_power_unavailable,
    game_random_unavailable,
    route_setup_failed,
    chain_state_unavailable,
    speed_timer_unavailable,
    speed_update_failed,
    script_event_unavailable,
    script_event_failed,
    dispatch_commit_failed
};

struct ComputerRetreatSend {
    std::size_t armySlot{0};
    std::int32_t sourceBaseIndex{-1};
    std::int32_t destinationBaseIndex{-1};
    std::int32_t direction{-1};
    std::int32_t sourceSoldiersBefore{0};
    std::int32_t sourcePower{0};
    std::int32_t destinationPower{0};
    std::int32_t randomBound{200};
    std::int32_t randomRoll{-1};
    std::int32_t randomThreshold{0};
    std::int32_t soldierAmount{0};
    std::optional<std::int32_t> dispatchPoolBefore{};
    std::optional<std::int32_t> dispatchPoolAfter{};
    std::optional<script::ScriptEventCheckResult> eventCheck{};
    bool routeCommitted{false};
    bool sortedArmyRefreshPending{true};
};

struct ComputerRetreatResult {
    ComputerRetreatStatus status{ComputerRetreatStatus::success};
    game::NativeBaseSolPowStatus basePowerStatus{
        game::NativeBaseSolPowStatus::success};
    std::int32_t stateIndex{-1};
    std::int32_t generalId{-1};
    std::int32_t difficultyIndex{-1};
    std::int32_t randomThreshold{0};
    std::array<std::int32_t, game::kBaseCount> ownedBaseCandidates{};
    std::size_t ownedBaseCandidateCount{0};
    std::int32_t randomGateCount{0};
    std::array<std::int32_t, game::kBaseCount> randomRolls{};
    std::size_t randomDrawCount{0};
    std::array<ComputerRetreatSend, game::kBaseCount> sends{};
    std::size_t sendCount{0};
    std::int32_t finalInFlightArmyCount{0};
    bool sortedArmyRefreshPending{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ComputerRetreatStatus::success;
    }
};


enum class ComputerFuncHeadBombStatus {
    success,
    countdown_gate_not_reached,
    invalid_state_index,
    difficulty_unavailable,
    entered_state_mask_unavailable,
    state_not_entered,
    active_state_unavailable,
    active_state_is_computer_state,
    ruin_flags_unavailable,
    state_ruined,
    move_head_failed,
    avoid_bomb_failed
};

struct ComputerFuncHeadBombResult {
    ComputerFuncHeadBombStatus status{
        ComputerFuncHeadBombStatus::countdown_gate_not_reached};
    std::int32_t stateIndex{-1};
    std::int32_t difficultyIndex{-1};
    std::int32_t countdownValue{0};
    std::int32_t requiredCountdownValue{0};
    std::optional<ComputerMoveHeadResult> moveHead{};
    std::optional<ComputerAvoidBombResult> avoidBomb{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ComputerFuncHeadBombStatus::success ||
            status == ComputerFuncHeadBombStatus::countdown_gate_not_reached;
    }
};
enum class ComputerInroadStatus {
    success,
    invalid_state_index,
    entered_state_mask_unavailable,
    state_not_entered,
    ruin_flags_unavailable,
    state_ruined,
    active_state_unavailable,
    active_state_is_computer_state,
    difficulty_unavailable,
    general_id_unavailable,
    invalid_general_id,
    base_snapshot_unavailable,
    army_snapshot_unavailable,
    base_state_unavailable,
    team_index_unavailable,
    passability_unavailable,
    base_power_unavailable,
    game_random_unavailable,
    script_event_unavailable,
    route_setup_failed,
    chain_state_unavailable,
    speed_timer_unavailable,
    speed_update_failed,
    script_event_failed,
    dispatch_commit_failed
};

struct ComputerInroadResult {
    ComputerInroadStatus status{ComputerInroadStatus::success};
    game::NativeBaseSolPowStatus basePowerStatus{
        game::NativeBaseSolPowStatus::success};
    std::int32_t stateIndex{-1};
    std::int32_t generalId{-1};
    std::int32_t difficultyIndex{-1};
    std::int32_t inFlightArmyCount{0};
    std::optional<std::size_t> freeArmySlot{};
    bool entryBlockedByArmyLimit{false};
    bool noFreeArmySlot{false};
    std::int32_t accumulatedAttackGarrison{0};
    std::array<std::int32_t, game::kBaseCount> candidateBaseIndices{};
    std::array<std::int32_t, game::kBaseCount> candidateScores{};
    std::size_t candidateCount{0};
    std::int32_t selectedSourceBase{-1};
    std::int32_t selectedTargetBase{-1};
    std::int32_t selectedDirection{-1};
    std::int32_t selectedSourceScore{0};
    std::int32_t selectedRouteSurplus{0};
    std::int32_t destinationPower{0};
    std::int32_t randomBound{0};
    std::int32_t randomRoll{0};
    bool randomDrawConsumed{false};
    std::int32_t soldierAmount{0};
    std::optional<std::int32_t> dispatchPoolBefore{};
    std::optional<std::int32_t> dispatchPoolAfter{};
    std::optional<std::int32_t> destinationBaseIndex{};
    std::optional<game::ArmySpeedCalculationResult> speed{};
    std::optional<script::ScriptEventCheckResult> eventCheck{};
    bool dispatched{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ComputerInroadStatus::success;
    }
};


enum class ComputerUseItemCombatBonusStatus {
    success,
    invalid_state_index,
    difficulty_unavailable,
    invalid_difficulty,
    effect_timer_unavailable,
    native_state_data_unavailable,
    soldier_total_unavailable,
    zero_soldier_total,
    division_overflow,
    game_random_unavailable,
    selected_slot_write_failed
};

enum class ComputerUseItemSelectionStatus {
    success,
    state_data_unavailable,
    inventory_unavailable,
    invalid_selected_inventory_slot,
    target_base_unavailable,
    item_availability_unavailable,
    difficulty_unavailable,
    invalid_difficulty,
    game_random_unavailable,
    state_update_failed
};

enum class ComputerUseItemSelectionKind {
    none,
    ordinary_item_pending,
    teleporter_pending
};

struct ComputerUseItemSelectionCandidate {
    std::int32_t stateIndex{-1};
    std::int32_t itemId{-1};
    std::int32_t itemCategory{-1};
    std::int32_t inventorySlot{-1};
    std::int32_t targetBaseIndex{-1};
};

struct ComputerUseItemSelectionResult {
    ComputerUseItemSelectionStatus status{
        ComputerUseItemSelectionStatus::success};
    ComputerUseItemSelectionKind kind{ComputerUseItemSelectionKind::none};
    std::array<ComputerUseItemSelectionCandidate, game::kStateCount>
        candidates{};
    std::size_t candidateCount{0};
    std::array<std::int32_t, game::kStateCount> cooldownAfter{{0, 0, 0, 0}};
    std::int32_t randomCandidateIndex{-1};
    std::int32_t selectedStateIndex{-1};
    std::int32_t selectedItemId{-1};
    std::int32_t selectedItemCategory{-1};
    std::int32_t selectedInventorySlot{-1};
    std::int32_t selectedTargetBaseIndex{-1};
    std::int32_t selectedCooldown{-1};
    bool randomDrawConsumed{false};
    bool selectionOverridesCleared{false};
    bool itemApplicationPending{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ComputerUseItemSelectionStatus::success;
    }
};

struct ComputerUseItemCombatBonusResult {
    ComputerUseItemCombatBonusStatus status{
        ComputerUseItemCombatBonusStatus::success};
    std::int32_t stateIndex{-1};
    std::int32_t accumulatedAttackGarrison{0};
    std::int32_t difficultyIndex{-1};
    std::array<std::int32_t, 3> effectCounters{{0, 0, 0}}; // categories 3, 2, 1
    std::int32_t candidateItemCategory{-1};
    std::int32_t candidateItemId{-1};
    std::int32_t candidateInventorySlot{-1};
    std::int32_t soldierTotal{0};
    std::int32_t scaledNumerator{0};
    std::int32_t thresholdBeforeDeductions{0};
    std::int32_t randomThreshold{0};
    std::int32_t randomRoll{-1};
    game::NativeGetItemIndexStatus lastLookupStatus{
        game::NativeGetItemIndexStatus::native_state_data_unavailable};
    game::NativeGetItemIndexStatus finalLookupStatus{
        game::NativeGetItemIndexStatus::native_state_data_unavailable};
    bool candidateAvailable{false};
    bool randomDrawConsumed{false};
    bool slotOverrideWritten{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ComputerUseItemCombatBonusStatus::success;
    }
};

enum class ComputerUseItemHoldArmyCountStatus {
    success,
    invalid_state_index,
    state_data_unavailable,
    effect_timer_unavailable,
    army_snapshot_unavailable,
    game_random_unavailable,
    selected_slot_write_failed
};

enum class ComputerUseItemHoldArmyCountDecision {
    none,
    effect_active,
    no_hold_item,
    selection_override_active,
    cooldown_active,
    random_threshold_rejected,
    selected
};

struct ComputerUseItemHoldArmyCountResult {
    ComputerUseItemHoldArmyCountStatus status{
        ComputerUseItemHoldArmyCountStatus::success};
    ComputerUseItemHoldArmyCountDecision decision{
        ComputerUseItemHoldArmyCountDecision::none};
    std::int32_t stateIndex{-1};
    std::int32_t holdEffectCounter{0};
    std::int32_t itemId{-1};
    std::int32_t inventorySlot{-1};
    std::int32_t armyCount{0};
    std::int32_t randomThreshold{0};
    std::int32_t randomRoll{-1};
    game::NativeGetItemIndexStatus itemLookupStatus{
        game::NativeGetItemIndexStatus::native_state_data_unavailable};
    game::NativeGetItemIndexStatus finalLookupStatus{
        game::NativeGetItemIndexStatus::native_state_data_unavailable};
    bool randomDrawConsumed{false};
    bool selectedSlotWritten{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ComputerUseItemHoldArmyCountStatus::success;
    }
};

enum class ComputerUseItemHoldStatus {
    success,
    invalid_state_index,
    native_state_data_unavailable,
    manager_fps_unavailable,
    difficulty_unavailable,
    invalid_difficulty,
    turn_count_unavailable,
    entered_state_mask_unavailable,
    ruin_flags_unavailable,
    army_snapshot_unavailable,
    team_index_unavailable,
    hold_effect_counter_unavailable,
    game_random_unavailable,
    selected_slot_write_failed
};

enum class ComputerUseItemHoldDecision {
    none,
    skipped_by_native_cadence,
    skipped_turn_count_gate,
    no_hold_item,
    selection_override_active,
    cooldown_active,
    random_threshold_rejected,
    selected
};

enum class ComputerUseItemTeleporterStatus {
    success,
    invalid_state_index,
    state_data_unavailable,
    base_data_unavailable,
    soldier_data_unavailable,
    battle_power_unavailable,
    game_random_unavailable,
    state_update_failed
};

enum class ComputerUseItemTeleporterDecision {
    none,
    no_teleporter_item,
    selection_override_active,
    cooldown_active,
    no_owned_source,
    source_garrison_too_small,
    no_valid_destination,
    item_not_usable,
    selected
};

struct ComputerUseItemTeleporterResult {
    ComputerUseItemTeleporterStatus status{
        ComputerUseItemTeleporterStatus::success};
    ComputerUseItemTeleporterDecision decision{
        ComputerUseItemTeleporterDecision::none};
    std::int32_t stateIndex{-1};
    std::int32_t itemId{-1};
    std::int32_t inventorySlot{-1};
    std::int32_t sourceBaseIndex{-1};
    std::int32_t destinationBaseIndex{-1};
    std::int32_t sourceSoldierCount{0};
    std::int32_t sourcePower{0};
    std::int32_t sourcePowerHalf{0};
    std::int32_t selectedTargetScore{0};
    std::size_t validDestinationCount{0};
    std::size_t neutralTieBreakCount{0};
    std::int32_t lastNeutralTieRoll{-1};
    game::NativeGetItemIndexStatus itemLookupStatus{
        game::NativeGetItemIndexStatus::native_state_data_unavailable};
    bool randomDrawConsumed{false};
    bool selectedSlotWritten{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ComputerUseItemTeleporterStatus::success;
    }
};

enum class ComputerUseItemTargetBranchDecision {
    not_checked,
    no_item,
    blocked_by_prior_selection,
    cooldown_active,
    no_owned_bases,
    no_target,
    probability_rejected,
    item_not_usable,
    selected
};

enum class ComputerUseItemTargetSelectionStatus {
    success,
    invalid_state_index,
    state_data_unavailable,
    base_data_unavailable,
    army_data_unavailable,
    team_data_unavailable,
    soldier_data_unavailable,
    battle_power_unavailable,
    passability_unavailable,
    game_random_unavailable,
    state_update_failed
};

struct ComputerUseItemTargetBranchResult {
    ComputerUseItemTargetBranchDecision decision{
        ComputerUseItemTargetBranchDecision::not_checked};
    std::int32_t category{-1};
    std::int32_t itemId{-1};
    std::int32_t inventorySlot{-1};
    std::int32_t candidateBaseIndex{-1};
    std::int32_t targetBaseIndex{-1};
    std::int32_t direction{-1};
    std::int32_t score{0};
    std::int32_t supportingPower{0};
    std::int32_t defendingPower{0};
    std::int32_t randomLimit{0};
    std::int32_t randomRoll{-1};
    std::size_t candidateBaseCount{0};
    std::size_t passableEdgeCount{0};
    bool randomDrawConsumed{false};
    bool selectedSlotWritten{false};
    bool targetWritten{false};
};

struct ComputerUseItemTargetSelectionPassResult {
    ComputerUseItemTargetSelectionStatus status{
        ComputerUseItemTargetSelectionStatus::success};
    std::int32_t stateIndex{-1};
    // Native overloaded order: category 9/8, Shield 5, Bomb 7.
    std::array<ComputerUseItemTargetBranchResult, 3> branches{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ComputerUseItemTargetSelectionStatus::success;
    }
};

struct ComputerUseItemHoldResult {
    ComputerUseItemHoldStatus status{ComputerUseItemHoldStatus::success};
    ComputerUseItemHoldDecision decision{ComputerUseItemHoldDecision::none};
    std::int32_t stateIndex{-1};
    std::int32_t managerFramesPerSecond{0};
    std::int32_t gameUpdateCounter{0};
    std::int32_t cadenceDivisor{0};
    std::int32_t cadenceRemainder{0};
    std::int32_t turnCount{-1};
    std::int32_t difficultyIndex{-1};
    std::int32_t holdInventorySlot{-1};
    bool invocationCadencePassed{false};
    game::NativeGetItemIndexStatus itemLookupStatus{
        game::NativeGetItemIndexStatus::native_state_data_unavailable};
    std::uint32_t qualifyingStateMask{0};
    std::array<std::int32_t, game::kStateCount> holdCounters{{0, 0, 0, 0}};
    std::array<std::int32_t, game::kStateCount> inFlightArmyCounts{{0, 0, 0, 0}};
    std::int32_t qualifyingInFlightArmyCount{0};
    std::int32_t randomRoll{-1};
    bool randomDrawConsumed{false};
    bool slotOverrideWritten{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ComputerUseItemHoldStatus::success;
    }
};

struct BattleFuncExecutionResult {
    BattleFuncExecutionStatus status{
        BattleFuncExecutionStatus::movement_pass_failed};
    game::BattleFuncMovementPassResult movement{};
    std::array<script::ScriptEventCheckResult,
        3 * game::kNativeArmyDataRecordCount> eventChecks{};
    std::array<game::ArmyArrivalResult,
        game::kNativeArmyDataRecordCount> arrivals{};
    std::array<game::ArmyArrivalRouteAnimationRequest,
        game::kNativeArmyDataRecordCount> routeAnimationRequests{};
    std::size_t eventCheckCount{0};
    std::size_t arrivalCount{0};
    std::size_t routeAnimationCount{0};
    std::optional<std::size_t> failedEventCheckIndex{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == BattleFuncExecutionStatus::success;
    }
};

enum class ManualArmySendStatus {
    success,
    active_state_unavailable,
    invalid_source_base,
    source_not_sally_base,
    source_team_unavailable,
    army_table_unavailable,
    no_free_army_slot,
    sally_mode_already_active,
    sally_mode_unavailable,
    invalid_provisional_army,
    touch_gauge_failed,
    invalid_direction,
    route_not_authorized,
    no_pending_soldier_selection,
    main_head_base_unavailable,
    speed_bonus_timer_unavailable,
    route_setup_failed,
    route_chain_unavailable,
    route_speed_update_failed,
    event_check_unavailable,
    event_check_failed,
    dispatch_commit_failed
};

struct ManualArmySendResult {
    ManualArmySendStatus status{ManualArmySendStatus::invalid_source_base};
    std::int32_t sourceBaseIndex{-1};
    std::int32_t activeStateIndex{-1};
    std::int32_t armySlot{-1};
    std::int32_t selectedSoldierCount{0};
    std::int32_t targetBaseIndex{-1};
    std::int32_t direction{-1};
    std::int32_t chainIndex{-1};
    std::int32_t progressLimit{0};
    std::int32_t segmentSpan{0};
    bool tutorialStartArmyMoveRequired{false};
    std::optional<script::ScriptEventCheckResult> routeEventCheck{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ManualArmySendStatus::success;
    }
};

struct ManualArmySendSelectionResult {
    ManualArmySendStatus status{ManualArmySendStatus::touch_gauge_failed};
    game::TouchGaugeSelectionResult selection{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ManualArmySendStatus::success &&
            static_cast<bool>(selection);
    }
};

enum class NativeItemDropStatus {
    success,
    no_reward,
    already_processed,
    invalid_base,
    attacker_state_unavailable,
    native_base_data_unavailable,
    native_state_data_unavailable,
    game_random_unavailable,
    game_random_draw_failed,
    map_mutation_failed,
    game_random_restore_failed
};

struct NativeItemDropResult {
    NativeItemDropStatus status{NativeItemDropStatus::invalid_base};
    std::int32_t baseIndex{-1};
    std::int32_t inventoryStateIndex{-1};
    std::int32_t rewardTier{-1};
    std::int32_t rewardCode{-1};
    std::array<std::int32_t, 3> randomRolls{{-1, -1, -1}};
    std::size_t randomRollCount{0};
    std::int32_t inventorySlot{-1};
    bool inventoryFull{false};
    bool overflowEffectCounterWordWritten{false};
    bool baseDropGuardSet{false};
    bool activeStateMatchKnown{false};
    bool activeOwnerPresentationRequested{false};
    std::optional<std::int32_t> requestedSoundEffect{};
    std::optional<std::int32_t> requestedDialogMode{};
    std::optional<std::int32_t> requestedItemGetStyle{};
    std::optional<std::int32_t> requestedGameA880{};
    std::optional<std::int32_t> requestedGameA884{};
    bool requestedSendStateData{false};
    bool gameRandomRestoredAfterFailure{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeItemDropStatus::success ||
            status == NativeItemDropStatus::no_reward ||
            status == NativeItemDropStatus::already_processed;
    }
};

enum class BattleCaptureEventCheck24Status {
    success,
    invalid_plan,
    callbacks_not_dispatched,
    item_drop_failed,
    stale_runtime_state,
    event_check_failed,
    set_base_user_preparation_failed
};

struct BattleCaptureEventCheck24Result {
    BattleCaptureEventCheck24Status status{
        BattleCaptureEventCheck24Status::invalid_plan};
    std::int32_t oldBattleAttackerMarker{-1};
    NativeItemDropResult itemDrop{};
    script::ScriptEventCheckResult eventCheck{};
    game::BattleCaptureSetBaseUserPreparationResult setBaseUserPreparation{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == BattleCaptureEventCheck24Status::success;
    }
};

enum class NativeDamageCalculateInputStatus {
    success,
    invalid_battle_base,
    entered_state_mask_unavailable,
    ruin_state_flags_unavailable,
    sally_mode_unavailable,
    sally_active_state_unavailable,
    sally_team_index_unavailable,
    sally_provisional_army_unavailable,
    sally_provisional_army_mismatch,
    battle_effect_counter_unavailable
};

struct NativeDamageCalculateInputs {
    std::uint32_t enteredStateMask{0};
    std::array<bool, game::kStateCount> ruinedStates{};
    std::array<game::BattleEffectCounters, game::kStateCount>
        itemCountersByState{};
    std::int32_t temporarySallyArmyBonus{0};
};

struct NativeDamageCalculateInputsResult {
    NativeDamageCalculateInputStatus status{
        NativeDamageCalculateInputStatus::invalid_battle_base};
    NativeDamageCalculateInputs inputs{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeDamageCalculateInputStatus::success;
    }
};

enum class NativeDamageCalculateRoundStatus {
    success,
    settlement_required,
    invalid_battle_base,
    round_inputs_unavailable,
    attacker_marker_unavailable,
    game_random_unavailable,
    round_calculation_failed,
    casualty_application_failed,
    outcome_unavailable_after_application,
    outcome_transition_failed,
    game_random_restore_failed
};

struct NativeDamageCalculateRoundResult {
    NativeDamageCalculateRoundStatus status{
        NativeDamageCalculateRoundStatus::invalid_battle_base};
    NativeDamageCalculateInputStatus inputStatus{
        NativeDamageCalculateInputStatus::success};
    std::int32_t battleBaseIndex{-1};
    std::int32_t attackerStateIndex{-1};
    game::BattleRoundCalculationResult calculation{};
    game::BattleRoundApplicationResult application{};
    game::BattleRoundOutcomeResult outcome{};
    game::BattleRoundOutcomeTransitionResult outcomeTransition{};
    bool gameRandomRestoredAfterFailure{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeDamageCalculateRoundStatus::success ||
            status == NativeDamageCalculateRoundStatus::settlement_required;
    }
};

enum class NativeBattleSettlementPlanStatus {
    success,
    invalid_outcome,
    battle_base_unavailable,
    sally_mode_unknown,
    active_state_unavailable,
    active_state_mismatch,
    owner_team_unavailable,
    active_team_unavailable,
    sally_state_unavailable,
    native_base_data_unavailable,
    pending_send_unavailable,
    provisional_army_unavailable,
    provisional_army_owner_mismatch,
    attacker_main_head_base_unavailable,
    planner_failed
};

struct NativeBattleSettlementPlanResult {
    NativeBattleSettlementPlanStatus status{
        NativeBattleSettlementPlanStatus::invalid_outcome};
    game::BattleSettlementPlan plan{};
    std::optional<bool> firstIsSallyBase{};
    std::optional<bool> zeroPendingIsSallyBaseRecheck{};
    std::int32_t activeStateIndex{-1};
    std::int32_t rawPendingSendWord{0};
    std::int32_t provisionalArmyIndex{-1};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeBattleSettlementPlanStatus::success;
    }
};

enum class NativeBattleSallySettlementStatus {
    success,
    not_applicable,
    invalid_plan,
    transfer_failed,
    cleanup_failed,
    match_army_clear_failed
};

struct NativeBattleSallySettlementResult {
    NativeBattleSallySettlementStatus status{
        NativeBattleSallySettlementStatus::invalid_plan};
    game::SallyPendingTransferApplicationResult transfer{};
    game::SallyZeroPendingCleanupResult zeroCleanup{};
    bool gameMatchArmyCleared{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeBattleSallySettlementStatus::success;
    }
};

struct GameEngineFrameResult {
    SceneUpdateResult update{};
    bool drawCalled{false};
};

enum class NativeUpdateGameEndStatus {
    success,
    missing_army_data_slot
};

struct NativeUpdateGameEndResult {
    NativeUpdateGameEndStatus status{NativeUpdateGameEndStatus::missing_army_data_slot};
    std::size_t resetCount{0};
    std::optional<std::size_t> firstMissingArmySlot{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeUpdateGameEndStatus::success;
    }
};

enum class NativeFadeOutStatus {
    progressing,
    result_route_selected,
    game_over_route_selected,
    progress_unavailable,
    winner_unavailable,
    active_state_unavailable,
    progress_overflow
};

struct NativeFadeOutPassResult {
    NativeFadeOutStatus status{NativeFadeOutStatus::progress_unavailable};
    std::optional<std::int32_t> progressBefore{};
    std::optional<std::int32_t> progressAfter{};
    std::optional<std::int32_t> destinationProcess{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeFadeOutStatus::progressing ||
               status == NativeFadeOutStatus::result_route_selected ||
               status == NativeFadeOutStatus::game_over_route_selected;
    }

    [[nodiscard]] bool completed() const noexcept {
        return status == NativeFadeOutStatus::result_route_selected ||
               status == NativeFadeOutStatus::game_over_route_selected;
    }
};

enum class NativeSetGameEndStatus {
    success,
    entered_state_mask_unavailable,
    ruin_flags_unavailable,
    soldier_total_unavailable,
    event_check_failed
};

struct NativeSetGameEndStateResult {
    bool entered{false};
    bool alreadyRuined{false};
    std::optional<std::int32_t> soldierCount{};
    std::optional<script::ScriptEventCheckResult> selector4EventCheck{};
    std::optional<script::ScriptEventCheckResult> selector7EventCheck{};
};

struct NativeSetGameEndResult {
    NativeSetGameEndStatus status{NativeSetGameEndStatus::entered_state_mask_unavailable};
    std::array<NativeSetGameEndStateResult, game::kStateCount> states{};
    std::optional<std::int32_t> failedStateIndex{};
    std::optional<std::int32_t> failedSelector{};
    std::size_t newlyRuinedStateCount{0};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeSetGameEndStatus::success;
    }
};

// The host is the seam to the platform and presentation layers. A future SDL3
// adapter implements these operations; no SDL header leaks into the game core.
class GameEngineHost {
public:
    virtual ~GameEngineHost() = default;

    virtual void updateFlagAnimation() = 0;
    // Game::updateItemEffect is an independent per-Game-update owner. The
    // platform presentation adapter advances the borrowed Hold/Shield YAS
    // cursors here; the engine remains authoritative for BASE/STATE/ARMY data.
    virtual void updateNativeItemEffectPresentation() {}
    // Mirrors updateDialog(): true means the native routine requested an early return.
    virtual bool updateDialog() = 0;
    virtual void loadMapTexture() = 0;
    virtual void updateStartAnimation() = 0;
    virtual void eventCtrl() = 0;
    virtual bool scriptIsRunning() const = 0;
    // When both native Script seams are supplied and an owned Script snapshot
    // exists, GameEngineRuntime executes its Script/EventCtrl coordinator at
    // the native call point. Existing hosts retain their legacy eventCtrl()
    // implementation by leaving these optional services unbound.
    virtual script::ScriptCommandExecutionHost* scriptCommandExecutionHost() {
        return nullptr;
    }
    virtual script::ScriptEventControllerServices* scriptEventControllerServices() {
        return nullptr;
    }
    virtual script::ScriptSentenceEndingHost* scriptSentenceEndingHost() {
        return nullptr;
    }
    // The Script translation unit owns a separate Common::Rand MT stream.
    // The host exposes only its next raw output; expressionScript performs
    // the native bound transform and never borrows Game's RNG stream.
    virtual script::ScriptCommonRandomHost* scriptCommonRandomHost() {
        return nullptr;
    }
    // Initial Script +0x10 timer value (Game +0x14 with the embedded Script
    // subobject) is needed by GetExpressionVariable type 0 / argument 2.
    // Unknown until the Game/save owner imports it.
    [[nodiscard]] virtual std::optional<std::int32_t>
    scriptInitialTimerValueA714() const {
        return std::nullopt;
    }
    // Free Map bootstrap uses IsEventAppear for descriptors whose +6
    // condition byte is nonzero. No service is needed for the native +6==0
    // unconditional-appearance path.
    virtual script::ScriptEventPredicateHost* scriptEventPredicateHost() {
        return nullptr;
    }
    // The optional native Game +0xA7EC entry-state mask is read by
    // ConditionCheck category 5. No zero/default mask is fabricated.
    [[nodiscard]] virtual std::optional<std::uint32_t>
    scriptEnteredStateMaskA7EC() const {
        return std::nullopt;
    }
    // Current native Game +0xA810 ruin flags. A fresh GameStart(false) owner
    // supplies four false values; a resume owner supplies the four values
    // restored by suspendLoad(). Missing Game/suspend ownership stays unknown.
    [[nodiscard]] virtual std::optional<std::array<bool, 4>>
    scriptRuinStateFlagsA810() const {
        return std::nullopt;
    }
    // Initial Game +0xA7F8 is supplied only when the application owner has
    // observed it; EventDataInit category 0 otherwise remains host-delegated.
    [[nodiscard]] virtual std::optional<std::int32_t>
    scriptInitialTurnCountA7F8() const {
        return std::nullopt;
    }
    // The full four-row STATE_DATA image is owned by the application/save
    // adapter. Without it, inventory-dependent EventDataInit uses the
    // injected predicate host rather than treating an unknown inventory empty.
    [[nodiscard]] virtual std::optional<game::NativeStateDataSnapshot>
    scriptInitialStateDataSnapshot() const {
        return std::nullopt;
    }
    // The complete 100-record BASE_DATA image owns the five raw soldier words
    // and base owner used by substituteScript. Without it, only the map-seeded
    // neutral slot is considered known.
    [[nodiscard]] virtual std::optional<game::CompleteNativeBaseDataSnapshot>
    scriptInitialBaseDataSnapshot() const {
        return std::nullopt;
    }
    // The full thirty-row ARMY_DATA image is owned by the application/save
    // adapter. Without it, faction GetSoldierCount expression values remain
    // unavailable; neutral state -1 needs only BASE_DATA and stays calculable.
    [[nodiscard]] virtual std::optional<game::NativeArmyDataSnapshot>
    scriptInitialArmyDataSnapshot() const {
        return std::nullopt;
    }
    // Current Game +0xA800 event-army selector, imported from fresh GameStart
    // or the restored Game suspend owner. Unknown is not the fresh -1 sentinel.
    [[nodiscard]] virtual std::optional<std::int32_t>
    scriptInitialEventArmyIndexA800() const {
        return std::nullopt;
    }
    // The four Game globals used by IsSallyBase/substituteScript remain
    // optional until the initial Game/save owner imports them.
    [[nodiscard]] virtual std::optional<game::SallyModeRawFields>
    scriptInitialSallyModeRawFields() const {
        return std::nullopt;
    }
    // Group-2 EventFlag mutations persist the sixteen Script words through
    // SaveData::Skip. Group 0/1 and group-2 check operations need no service.
    virtual script::ScriptEventFlagPersistenceHost*
    scriptEventFlagPersistenceHost() {
        return boundScriptEventFlagPersistenceHost_;
    }

    // Keep an embedder's non-null virtual override first; when it leaves the
    // service unbound, fall back to the application-owned SaveData::Skip host.
    [[nodiscard]] script::ScriptEventFlagPersistenceHost*
    resolvedScriptEventFlagPersistenceHost() {
        script::ScriptEventFlagPersistenceHost* host =
            scriptEventFlagPersistenceHost();
        return host != nullptr ? host : boundScriptEventFlagPersistenceHost_;
    }

    void bindScriptEventFlagPersistenceHost(
        script::ScriptEventFlagPersistenceHost* persistenceHost,
        std::optional<events::EventFlagState> initialFlags) noexcept {
        boundScriptEventFlagPersistenceHost_ = persistenceHost;
        boundSaveDataSkipPersistenceHost_ = nullptr;
        initialEventFlagState_ = std::move(initialFlags);
    }

    void bindSaveDataSkipPersistenceHost(
        script::SaveDataSkipPersistenceHost* persistenceHost,
        std::optional<events::EventFlagState> initialFlags) noexcept {
        boundScriptEventFlagPersistenceHost_ = persistenceHost;
        boundSaveDataSkipPersistenceHost_ = persistenceHost;
        initialEventFlagState_ = std::move(initialFlags);
    }

    // Application teardown clears only the service it installed; an
    // independently supplied host remains owned by its embedder.
    void unbindSaveDataSkipPersistenceHost(
        script::ScriptEventFlagPersistenceHost* expected) noexcept {
        if (boundScriptEventFlagPersistenceHost_ == expected) {
            boundScriptEventFlagPersistenceHost_ = nullptr;
            initialEventFlagState_.reset();
        }
        if (boundSaveDataSkipPersistenceHost_ == expected) {
            boundSaveDataSkipPersistenceHost_ = nullptr;
        }
    }

    [[nodiscard]] virtual std::optional<events::EventFlagState>
    scriptInitialEventFlagState() const {
        return initialEventFlagState_;
    }

    [[nodiscard]] virtual bool markIntroductionSkip(std::size_t index) {
        return boundSaveDataSkipPersistenceHost_ != nullptr &&
            boundSaveDataSkipPersistenceHost_->markIntroductionSkip(index);
    }

    virtual void drawCurrentScene() = 0;

private:
    script::ScriptEventFlagPersistenceHost* boundScriptEventFlagPersistenceHost_{nullptr};
    script::SaveDataSkipPersistenceHost* boundSaveDataSkipPersistenceHost_{nullptr};
    std::optional<events::EventFlagState> initialEventFlagState_{};
};


enum class ComputerArmyUpdateStatus {
    success,
    skipped_script_running,
    skipped_dialog,
    skipped_network_mode,
    entered_state_mask_unavailable,
    active_state_unavailable,
    ruin_flags_unavailable,
    head_bomb_failed,
    inroad_failed,
    send_army_failed,
    retreat_failed,
    computer_item_preselection_failed
};

struct ComputerArmyStateUpdateResult {
    std::int32_t stateIndex{-1};
    bool eligible{false};
    std::optional<ComputerFuncHeadBombResult> headAndBomb{};
    std::optional<ComputerInroadResult> inroad{};
    std::optional<ComputerSendArmyResult> sendArmy{};
    std::optional<ComputerRetreatResult> retreat{};
    std::optional<ComputerUseItemHoldResult> holdPreselection{};
    std::optional<ComputerUseItemCombatBonusResult> combatBonus{};
    std::optional<ComputerUseItemHoldArmyCountResult> holdArmyCountPreselection{};
    std::optional<ComputerUseItemTargetSelectionPassResult> targetItems{};
    std::optional<ComputerUseItemTeleporterResult> teleporterSelection{};
};

struct ComputerArmyUpdateResult {
    ComputerArmyUpdateStatus status{ComputerArmyUpdateStatus::success};
    std::array<ComputerArmyStateUpdateResult, game::kStateCount> states{};
    std::size_t updatedStateCount{0};
    std::int32_t failedStateIndex{-1};
    std::optional<ComputerUseItemSelectionResult> itemSelectionPass{};
    bool noArgumentSelectionSkippedByWinner{false};
    // The selection/cooldown pass can now run, but ItemUsed/process-13 and the
    // category-6 Teleporter transaction still require a presentation owner.
    bool itemUseDeferred{true};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ComputerArmyUpdateStatus::success ||
            status == ComputerArmyUpdateStatus::skipped_script_running ||
            status == ComputerArmyUpdateStatus::skipped_dialog ||
            status == ComputerArmyUpdateStatus::skipped_network_mode;
    }
};

enum class NativeItemUseBeginStatus {
    started,
    item_use_already_pending,
    script_event_running,
    invalid_state_index,
    active_state_unavailable,
    state_is_not_active,
    state_is_active,
    inventory_unavailable,
    invalid_inventory_slot,
    empty_inventory_slot,
    item_category_not_connected,
    army_data_unavailable,
    item_unavailable,
    general_id_unavailable,
    team_data_unavailable,
    manual_sally_send_unavailable,
    teleporter_pending_amount_unavailable,
    teleporter_destination_unavailable,
    teleporter_no_free_army_slot,
    teleporter_team_data_unavailable,
    teleporter_source_garrison_unavailable,
    teleporter_dispatch_pool_unavailable,
    invalid_process_selector
};

struct NativeItemUseBeginResult {
    NativeItemUseBeginStatus status{NativeItemUseBeginStatus::invalid_state_index};
    std::int32_t itemId{-1};
    std::int32_t itemCategory{-1};
    std::int32_t inventorySlot{-1};
    std::int32_t stateIndex{-1};
    std::int32_t generalId{-1};
    std::int32_t baseIndex{-1};
    std::int32_t sourceBaseIndex{-1};
    std::int32_t armySlot{-1};
    std::int32_t soldierAmount{0};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeItemUseBeginStatus::started;
    }
};

enum class NativeTeleporterDestinationCommitStatus {
    success,
    no_pending_teleporter,
    invalid_sally_state,
    invalid_provisional_army,
    pending_amount_unavailable,
    no_pending_amount,
    invalid_source_base,
    invalid_destination_base,
    destination_unavailable,
    dispatch_pool_unavailable,
    insufficient_dispatch_pool,
    army_record_unavailable,
    army_record_write_failed,
    dispatch_debit_failed,
    sally_transfer_failed,
    process_selector_failed
};

struct NativeTeleporterDestinationCommitResult {
    NativeTeleporterDestinationCommitStatus status{
        NativeTeleporterDestinationCommitStatus::no_pending_teleporter};
    std::int32_t itemId{-1};
    std::int32_t inventorySlot{-1};
    std::int32_t stateIndex{-1};
    std::int32_t sourceBaseIndex{-1};
    std::int32_t destinationBaseIndex{-1};
    std::int32_t armySlot{-1};
    std::int32_t soldierAmount{0};
    std::int32_t dispatchPoolBefore{0};
    std::int32_t dispatchPoolAfter{0};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeTeleporterDestinationCommitStatus::success;
    }
};

enum class NativeTeleporterArrivalStatus {
    success_merged,
    success_battle_started,
    no_pending_teleporter,
    army_record_unavailable,
    invalid_army_owner,
    invalid_destination,
    destination_team_unavailable,
    army_snapshot_unavailable,
    add_soldier_failed,
    battle_handoff_failed,
    army_init_failed,
    sally_cleanup_failed
};

struct NativeTeleporterArrivalResult {
    NativeTeleporterArrivalStatus status{
        NativeTeleporterArrivalStatus::no_pending_teleporter};
    std::int32_t stateIndex{-1};
    std::int32_t destinationBaseIndex{-1};
    std::int32_t armySlot{-1};
    std::int32_t soldierAmount{0};
    std::optional<game::NativeAddSoldierResult> addSoldier{};
    std::optional<game::ArmyBattleHandoffStatus> battleHandoff{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeTeleporterArrivalStatus::success_merged ||
            status == NativeTeleporterArrivalStatus::success_battle_started;
    }
};

struct NativeTeleporterEffectRequest {
    std::int32_t itemId{-1};
    std::int32_t inventorySlot{-1};
    std::int32_t stateIndex{-1};
    std::int32_t sourceBaseIndex{-1};
    std::int32_t destinationBaseIndex{-1};
    std::int32_t armySlot{-1};
    std::int32_t soldierAmount{0};
};

enum class NativeItemUsedPassStatus {
    presenting,
    completed,
    no_pending_item,
    inventory_unavailable,
    selected_item_changed,
    teleporter_state_unavailable,
    script_event_failed,
    ordinary_effect_failed,
    shield_effect_failed,
    draft_effect_failed,
    hold_effect_failed,
    field_hq_effect_failed,
    bomb_effect_failed
};

struct NativeItemUsedPassResult {
    NativeItemUsedPassStatus status{
        NativeItemUsedPassStatus::no_pending_item};
    std::int32_t itemId{-1};
    std::int32_t itemCategory{-1};
    std::int32_t inventorySlot{-1};
    std::int32_t stateIndex{-1};
    std::int32_t generalId{-1};
    std::int32_t updatePassCount{0};
    std::optional<script::ScriptEventCheckResult> eventCheck{};
    std::optional<game::NativeOrdinaryItemUseResult> ordinaryEffect{};
    std::optional<game::NativeShieldItemUseResult> shieldEffect{};
    std::optional<game::NativeDraftItemUseResult> draftEffect{};
    std::optional<game::NativeHoldItemUseResult> holdEffect{};
    std::optional<game::NativeFieldHqItemUseResult> fieldHqEffect{};
    std::optional<game::NativeBombItemUseResult> bombEffect{};
    std::optional<NativeTeleporterEffectRequest> teleporterEffect{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeItemUsedPassStatus::presenting ||
            status == NativeItemUsedPassStatus::completed;
    }
};

struct NativeItemEffectPresentationRequest {
    std::uint64_t generation{0};
    std::int32_t selector{-1};
    std::int32_t stateIndex{-1};
    std::int32_t baseIndex{-1};
};

struct PendingNativeItemUse {
    std::int32_t itemId{-1};
    std::int32_t inventorySlot{-1};
    std::int32_t stateIndex{-1};
    std::int32_t generalId{-1};
    std::int32_t baseIndex{-1};
    std::int32_t updatePassCount{0};
    // AI category-6 uses an independently selected STATE_DATA +0x1C source
    // and +0x20 destination. Manual Sally Teleporter keeps this empty and
    // obtains its source from Game +0xA620.
    std::optional<std::int32_t> teleporterSourceBaseIndex{};
};

class GameEngineRuntime : public script::ScriptEventTextSink,
                          private game::GameSuspendOverrideMapReplayHost {
public:
    using ProcessHandler =
        std::function<ProcessHandlerStatus(GameEngineRuntime&, GameEngineHost&)>;

    explicit GameEngineRuntime(
        game::MapState initialMap = game::MapState{},
        std::size_t armySlotCount = 0)
        : mapRuntime_(std::move(initialMap), armySlotCount) {
        const std::size_t mapIndex = mapRuntime_.map().actualMapId;
        if (mapIndex <= static_cast<std::size_t>(
                std::numeric_limits<std::int32_t>::max())) {
            state_.mapIndexA7E0 = static_cast<std::int32_t>(mapIndex);
        }

        // Scene::Game::Game() explicitly initializes the two independent
        // temporary army indices: Sally provisional +0xABB8 and Teleporter
        // resolution +0xABBC. The rest of the Sally-mode fields are not
        // constructor defaults and remain unknown until their owning path.
        game::SallyModeRawFields initialSallyFields{};
        initialSallyFields.provisionalArmyIndex = -1;
        initialSallyFields.teleporterArmyIndex = -1;
        sallyModeRuntimeState_.restoreRawFields(initialSallyFields);
    }

    [[nodiscard]] GameEngineState& state() noexcept { return state_; }
    [[nodiscard]] const GameEngineState& state() const noexcept { return state_; }
    [[nodiscard]] bool hasPendingSetGameEndEventCheck() const noexcept {
        return pendingSetGameEndEventCheck_.has_value();
    }
    [[nodiscard]] bool hasPendingProcess9SetGameEndPhase() const noexcept {
        return process9SetGameEndPhasePending_ ||
               pendingSetGameEndEventCheck_.has_value();
    }

    [[nodiscard]] game::MapRouteRuntime& mapRuntime() noexcept {
        return mapRuntime_;
    }
    [[nodiscard]] const game::MapRouteRuntime& mapRuntime() const noexcept {
        return mapRuntime_;
    }

    [[nodiscard]] game::NativeBaseSolPowResult getNativeBaseSolPow(
        std::int32_t baseIndex,
        std::int32_t stateIndex,
        battle::NativeBattleSlice slice) const noexcept {
        return game::getNativeBaseSolPow(
            mapRuntime_, sallyModeRuntimeState_,
            state_.enteredStateMaskA7EC,
            state_.activeStateIndexA7E8,
            baseIndex, stateIndex, slice);
    }

    // Native GetImportantBase(state) score pass over the exact owner-ordered
    // MakeBaseList candidate sequence. This computes a target only; the
    // preceding ComputerMoveHead head-base/event transition remains separate.
    [[nodiscard]] game::NativeImportantBaseResult runNativeGetImportantBase(
        std::int32_t stateIndex,
        battle::NativeBattleSlice slice) const noexcept {
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(game::kStateCount)) {
            game::NativeImportantBaseResult result{};
            result.status =
                game::NativeImportantBaseStatus::invalid_state_index;
            result.stateIndex = stateIndex;
            return result;
        }
        const auto generalId =
            mapRuntime_.stateDataRuntime().generalIndex(stateIndex);
        if (!generalId.has_value()) {
            game::NativeImportantBaseResult result{};
            result.status =
                game::NativeImportantBaseStatus::missing_general_index;
            result.stateIndex = stateIndex;
            return result;
        }
        if (!state_.difficultyIndexA7F0.has_value()) {
            game::NativeImportantBaseResult result{};
            result.status =
                game::NativeImportantBaseStatus::missing_difficulty;
            result.stateIndex = stateIndex;
            result.generalId = *generalId;
            return result;
        }
        return game::getNativeImportantBase(
            mapRuntime_, sallyModeRuntimeState_,
            state_.enteredStateMaskA7EC, state_.activeStateIndexA7E8,
            stateIndex, *generalId, *state_.difficultyIndexA7F0, slice);
    }

    // Full native ComputerMoveHead(state) sequence from both ARM slices:
    // MakeBaseList -> GetImportantBase -> compare Field-HQ +0x10 and -1 ->
    // write STATE_DATA +0x04 -> EventCheck(2,5,selectedBase,state).
    // The head write intentionally precedes EventCheck; native code does not
    // roll it back if EventCheck cannot reserve/queue the event.
    [[nodiscard]] ComputerMoveHeadResult runNativeComputerMoveHead(
        std::int32_t stateIndex,
        battle::NativeBattleSlice slice,
        const script::ScriptEventPredicateHost& eventHost) {
        ComputerMoveHeadResult result{};
        result.stateIndex = stateIndex;
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(game::kStateCount)) {
            result.status = ComputerMoveHeadStatus::invalid_state_index;
            return result;
        }

        result.previousMainHeadBaseIndex =
            mapRuntime_.stateDataRuntime().mainHeadBaseIndex(stateIndex);
        result.fieldHqBaseIndex =
            mapRuntime_.stateDataRuntime().fieldHqBaseIndex(stateIndex);
        if (!result.previousMainHeadBaseIndex.has_value()) {
            result.status = ComputerMoveHeadStatus::main_head_unavailable;
            return result;
        }
        if (!result.fieldHqBaseIndex.has_value()) {
            result.status = ComputerMoveHeadStatus::field_hq_unavailable;
            return result;
        }

        const auto important = runNativeGetImportantBase(stateIndex, slice);
        if (!important) {
            result.status = ComputerMoveHeadStatus::important_base_failed;
            return result;
        }
        result.selectedBaseIndex = important.selectedBaseIndex;

        // Native skips both the main-head write and EventCheck when GetImportantBase
        // returns -1 or when its result is already the state's Field-HQ base.
        if (result.selectedBaseIndex == -1 ||
            result.selectedBaseIndex == *result.fieldHqBaseIndex) {
            return result;
        }

        if (!mapRuntime_.stateDataRuntime().setMainHeadBaseIndex(
                stateIndex, result.selectedBaseIndex)) {
            result.status = ComputerMoveHeadStatus::main_head_write_failed;
            return result;
        }
        result.mainHeadWritten = true;

        if (!scriptEventSnapshot_.has_value()) {
            result.status = ComputerMoveHeadStatus::script_event_unavailable;
            return result;
        }
        result.eventCheckRequired = true;
        script::ScriptEventCheckRequest request{};
        request.eventType = 2;
        request.descriptorSelector = 5;
        request.predicateValue = result.selectedBaseIndex;
        request.auxiliaryValue = stateIndex;
        result.eventCheck = runScriptEventCheck(request, eventHost);

        switch (result.eventCheck->status) {
        case script::ScriptEventCheckStatus::reserved_active:
        case script::ScriptEventCheckStatus::queued:
        case script::ScriptEventCheckStatus::not_found:
        case script::ScriptEventCheckStatus::winner_present:
            return result;
        default:
            result.status = ComputerMoveHeadStatus::script_event_failed;
            return result;
        }
    }

    // One native BattleFunc movement pass using this Game's +0xA7E4 mode
    // selector and its owned BASE/STATE/ARMY tables. EventCheck, ArmyArrival
    // and the segment-origin GetArmyPath selection remain ordered outputs for
    // the Game/process owner to dispatch.
    [[nodiscard]] game::BattleFuncMovementPassResult runBattleFuncMovementPass(
        bool networkIsServer) {
        return game::runBattleFuncMovementPass(
            mapRuntime_, state_.dialogExceptionValue, networkIsServer);
    }

    // Begin the native singleTapEnd/Sally selection phase. Only the three
    // ARMY_DATA words written by the original caller are changed; stale route
    // and history words from a prior ArmyInit are preserved.
    [[nodiscard]] ManualArmySendResult beginManualArmySend(
        std::int32_t selectedBaseIndex) {
        ManualArmySendResult result{};
        result.sourceBaseIndex = selectedBaseIndex;
        if (!state_.activeStateIndexA7E8.has_value()) {
            result.status = ManualArmySendStatus::active_state_unavailable;
            return result;
        }
        const std::int32_t activeState = *state_.activeStateIndexA7E8;
        result.activeStateIndex = activeState;
        if (activeState < 0 ||
            activeState >= static_cast<std::int32_t>(game::kStateCount) ||
            selectedBaseIndex < 0 ||
            selectedBaseIndex >= static_cast<std::int32_t>(game::kBaseCount)) {
            result.status = ManualArmySendStatus::invalid_source_base;
            return result;
        }

        const auto* source = mapRuntime_.baseRuntime().base(selectedBaseIndex);
        if (source == nullptr || !source->occupied()) {
            result.status = ManualArmySendStatus::invalid_source_base;
            return result;
        }

        const auto& currentSally = sallyModeRuntimeState_.rawFields();
        if (currentSally.modeFlag.has_value() && *currentSally.modeFlag != 0) {
            result.status = ManualArmySendStatus::sally_mode_already_active;
            return result;
        }

        const auto ownerTeam =
            mapRuntime_.stateDataRuntime().teamIndex(source->ownerStateIndex);
        const auto activeTeam =
            mapRuntime_.stateDataRuntime().teamIndex(activeState);
        if (source->ownerStateIndex == -1 ||
            !ownerTeam.has_value() || !activeTeam.has_value()) {
            result.status = ManualArmySendStatus::source_team_unavailable;
            return result;
        }
        if (*ownerTeam != *activeTeam) {
            result.status = ManualArmySendStatus::source_not_sally_base;
            return result;
        }

        game::NativeArmyDataSnapshot armies{};
        if (!mapRuntime_.copyNativeArmyDataSnapshot(armies)) {
            result.status = ManualArmySendStatus::army_table_unavailable;
            return result;
        }

        std::int32_t freeSlot = -1;
        for (std::size_t index = 0; index < armies.size(); ++index) {
            if (armies[index][0] == -1) {
                freeSlot = static_cast<std::int32_t>(index);
                break;
            }
        }
        if (freeSlot < 0) {
            result.status = ManualArmySendStatus::no_free_army_slot;
            return result;
        }

        auto row = armies[static_cast<std::size_t>(freeSlot)];
        row[0] = activeState;
        row[1] = -1;
        row[2] = 0;
        if (!mapRuntime_.restoreArmyRecordRawWords(
                static_cast<std::size_t>(freeSlot), row)) {
            result.status = ManualArmySendStatus::invalid_provisional_army;
            return result;
        }

        game::SallyModeRawFields nextSally = currentSally;
        nextSally.selectedBaseIndex = selectedBaseIndex;
        nextSally.modeFlag = 1;
        nextSally.activeStateIndex = activeState;
        nextSally.provisionalArmyIndex = freeSlot;
        sallyModeRuntimeState_.restoreRawFields(nextSally);

        result.status = ManualArmySendStatus::success;
        result.armySlot = freeSlot;
        return result;
    }

    // Apply one UI-selected integer to the native touchGauge partition. This
    // changes the selected base's soldier slot, BASE_DATA +0xA0 and ARMY_DATA
    // +0x08; it does not yet reserve a road or debit dispatchPool +0x8C.
    [[nodiscard]] ManualArmySendSelectionResult selectManualArmySendAmount(
        std::int32_t requestedAmount) noexcept {
        ManualArmySendSelectionResult result{};
        const auto& sally = sallyModeRuntimeState_.rawFields();
        if (!sally.modeFlag.has_value() ||
            !sally.selectedBaseIndex.has_value() ||
            !sally.activeStateIndex.has_value() ||
            !sally.provisionalArmyIndex.has_value()) {
            result.status = ManualArmySendStatus::sally_mode_unavailable;
            return result;
        }
        if (*sally.modeFlag == 0) {
            result.status = ManualArmySendStatus::sally_mode_unavailable;
            return result;
        }
        if (*sally.provisionalArmyIndex < 0) {
            result.status = ManualArmySendStatus::invalid_provisional_army;
            return result;
        }

        result.selection = mapRuntime_.applyTouchGaugeSelection(
            *sally.selectedBaseIndex,
            *sally.activeStateIndex,
            static_cast<std::size_t>(*sally.provisionalArmyIndex),
            requestedAmount);
        result.status = result.selection
            ? ManualArmySendStatus::success
            : ManualArmySendStatus::touch_gauge_failed;
        return result;
    }

    // Complete Game::troop(direction) and SetArmyMove(..., reserve=true):
    // IsTroops -> pending amount -> reserve route -> GetChain/SetArmySpeed ->
    // EventCheck(2,2,mainHeadBase,state) -> dispatch debit/clear -> +0xA698=0.
    // The map is staged until EventCheck completes so unknown predicates never
    // leave a half-created route or debit the source garrison.
    [[nodiscard]] ManualArmySendResult commitManualArmySend(
        std::int32_t direction,
        const script::ScriptEventPredicateHost& eventHost) {
        ManualArmySendResult result{};
        result.direction = direction;
        const auto& sally = sallyModeRuntimeState_.rawFields();
        if (!sally.modeFlag.has_value() ||
            !sally.selectedBaseIndex.has_value() ||
            !sally.activeStateIndex.has_value() ||
            !sally.provisionalArmyIndex.has_value()) {
            result.status = ManualArmySendStatus::sally_mode_unavailable;
            return result;
        }
        if (*sally.modeFlag == 0 || *sally.provisionalArmyIndex < 0) {
            result.status = ManualArmySendStatus::invalid_provisional_army;
            return result;
        }

        const std::int32_t sourceBaseIndex = *sally.selectedBaseIndex;
        const std::int32_t activeState = *sally.activeStateIndex;
        const std::size_t armySlot =
            static_cast<std::size_t>(*sally.provisionalArmyIndex);
        result.sourceBaseIndex = sourceBaseIndex;
        result.activeStateIndex = activeState;
        result.armySlot = static_cast<std::int32_t>(armySlot);

        if (direction < 0 ||
            direction >= static_cast<std::int32_t>(game::kMapDirectionSlotCount)) {
            result.status = ManualArmySendStatus::invalid_direction;
            return result;
        }
        if (!state_.activeStateIndexA7E8.has_value() ||
            *state_.activeStateIndexA7E8 != activeState) {
            result.status = ManualArmySendStatus::active_state_unavailable;
            return result;
        }

        const game::IsTroopsResult authorization =
            mapRuntime_.checkIsTroops(
                sourceBaseIndex, activeState,
                *state_.activeStateIndexA7E8, direction, 0);
        if (!authorization) {
            result.status = ManualArmySendStatus::route_not_authorized;
            return result;
        }

        const auto pending = mapRuntime_.pendingBaseSendAmount(
            sourceBaseIndex, activeState);
        if (!pending.has_value() || *pending <= 0) {
            result.status = ManualArmySendStatus::no_pending_soldier_selection;
            return result;
        }
        result.selectedSoldierCount = *pending;

        const auto mainHeadBase =
            mapRuntime_.stateDataRuntime().mainHeadBaseIndex(activeState);
        if (!mainHeadBase.has_value()) {
            result.status = ManualArmySendStatus::main_head_base_unavailable;
            return result;
        }
        const auto speedTimer =
            mapRuntime_.stateDataRuntime().processPassEffectCounter(
                activeState, 0u);
        if (!speedTimer.has_value()) {
            result.status = ManualArmySendStatus::speed_bonus_timer_unavailable;
            return result;
        }

        const game::BaseRuntimeRecord* source =
            mapRuntime_.baseRuntime().base(sourceBaseIndex);
        if (source == nullptr || !source->occupied()) {
            result.status = ManualArmySendStatus::invalid_source_base;
            return result;
        }
        result.tutorialStartArmyMoveRequired =
            source->baseTypeIndex == 5;

        game::MapRouteRuntime stagedMap = mapRuntime_;
        auto routeWords = stagedMap.armyRecordRawWords(armySlot);
        if (!routeWords.has_value()) {
            result.status = ManualArmySendStatus::invalid_provisional_army;
            return result;
        }
        // SetArmyMove takes the source from Game +0xA620 and stores it in
        // ARMY_DATA +0x0C before validating/reserving the selected direction.
        (*routeWords)[3] = sourceBaseIndex;
        if (!stagedMap.restoreArmyRecordRawWords(armySlot, *routeWords)) {
            result.status = ManualArmySendStatus::invalid_provisional_army;
            return result;
        }
        const auto route = stagedMap.issueRouteSegment(armySlot, direction);
        if (!route.has_value() || !static_cast<bool>(*route)) {
            result.status = ManualArmySendStatus::route_setup_failed;
            return result;
        }
        result.targetBaseIndex = route->nextBaseIndex;

        const game::ChainDirectionResult chain =
            stagedMap.findChainDirection(sourceBaseIndex, route->nextBaseIndex);
        const std::int32_t chainIndex = chain.direction.has_value()
            ? static_cast<std::int32_t>(*chain.direction)
            : -1;
        if (!stagedMap.setArmyChainIndex(armySlot, chainIndex)) {
            result.status = ManualArmySendStatus::route_chain_unavailable;
            return result;
        }
        result.chainIndex = chainIndex;

        const game::ArmySpeedCalculationResult speed =
            stagedMap.updateArmySpeed(armySlot, *speedTimer, true);
        if (!speed) {
            result.status = ManualArmySendStatus::route_speed_update_failed;
            return result;
        }
        result.progressLimit = speed.newProgressLimit;
        result.segmentSpan = speed.newSegmentSpan;

        if (!scriptEventSnapshot_.has_value()) {
            result.status = ManualArmySendStatus::event_check_unavailable;
            return result;
        }

        const auto previousScriptSnapshot = scriptEventSnapshot_;
        script::ScriptEventCheckRequest eventRequest{};
        eventRequest.eventType = 2;
        eventRequest.descriptorSelector = 2;
        eventRequest.predicateValue = *mainHeadBase;
        eventRequest.auxiliaryValue = activeState;
        const auto eventResult = runScriptEventCheck(eventRequest, eventHost);
        result.routeEventCheck = eventResult;

        const bool eventCheckCompleted =
            eventResult.status == script::ScriptEventCheckStatus::reserved_active ||
            eventResult.status == script::ScriptEventCheckStatus::queued ||
            eventResult.status == script::ScriptEventCheckStatus::not_found ||
            eventResult.status == script::ScriptEventCheckStatus::winner_present;
        if (!eventCheckCompleted) {
            scriptEventSnapshot_ = previousScriptSnapshot;
            result.status = ManualArmySendStatus::event_check_failed;
            return result;
        }

        const auto dispatch = stagedMap.commitArmyDispatch(armySlot);
        if (!dispatch.has_value() ||
            *dispatch != game::ArmyDispatchAccountingStatus::success) {
            scriptEventSnapshot_ = previousScriptSnapshot;
            result.status = ManualArmySendStatus::dispatch_commit_failed;
            return result;
        }

        mapRuntime_ = std::move(stagedMap);
        if (!sallyModeRuntimeState_.clearModeFlagAfterManualSend()) {
            // The mode flag was validated above; retain a guarded failure path
            // rather than claiming the native Game +0xA698 write occurred.
            result.status = ManualArmySendStatus::sally_mode_unavailable;
            return result;
        }

        result.status = ManualArmySendStatus::success;
        return result;
    }

    // One bounded ComputerFunc substep. The caller owns outer AI cadence and
    // ComputerMoveHead/MakeBaseList ordering; this method owns the actual
    // Bomb-target scan, Game-local RNG draw, army row, source debits and route.
    [[nodiscard]] ComputerAvoidBombResult runNativeComputerAvoidBomb(
        std::int32_t stateIndex,
        const script::ScriptEventPredicateHost& eventHost) {
        ComputerAvoidBombResult result{};
        result.stateIndex = stateIndex;
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(game::kStateCount)) {
            result.status = ComputerAvoidBombStatus::invalid_state_index;
            return result;
        }

        const std::uint32_t stateBit =
            std::uint32_t{1} << static_cast<unsigned int>(stateIndex);
        if (!state_.enteredStateMaskA7EC.has_value() ||
            ((*state_.enteredStateMaskA7EC & stateBit) == 0u)) {
            result.status = ComputerAvoidBombStatus::state_not_entered;
            return result;
        }
        if (!state_.ruinStateFlagsA810.has_value() ||
            (*state_.ruinStateFlagsA810)[static_cast<std::size_t>(stateIndex)]) {
            result.status = ComputerAvoidBombStatus::state_ruined;
            return result;
        }
        if (!state_.difficultyIndexA7F0.has_value()) {
            result.status = ComputerAvoidBombStatus::difficulty_unavailable;
            return result;
        }
        result.difficultyIndex = *state_.difficultyIndexA7F0;
        if (result.difficultyIndex < 0 || result.difficultyIndex > 4) {
            result.status = ComputerAvoidBombStatus::difficulty_unavailable;
            return result;
        }

        const auto generalId =
            mapRuntime_.stateDataRuntime().generalIndex(stateIndex);
        if (!generalId.has_value()) {
            result.status = ComputerAvoidBombStatus::general_id_unavailable;
            return result;
        }
        result.generalId = *generalId;
        // Exact m_generalDat row+0x10 values. Keep the column unnamed: this
        // is not proven to be a user-facing escape/defense percentage.
        static constexpr std::array<std::int32_t, 12> kGeneralDataPlus10{{
            3, 2, 1, 4, 5, 6, 0, 3, 2, 1, 5, 0
        }};
        if (result.generalId < 0 ||
            result.generalId >= static_cast<std::int32_t>(
                kGeneralDataPlus10.size())) {
            result.status = ComputerAvoidBombStatus::invalid_general_id;
            return result;
        }
        result.randomThreshold = 5 * result.difficultyIndex +
            kGeneralDataPlus10[static_cast<std::size_t>(result.generalId)];

        if (!mapRuntime_.hasCompleteNativeArmyDataSnapshot()) {
            result.status = ComputerAvoidBombStatus::army_snapshot_unavailable;
            return result;
        }
        for (std::size_t bombState = 0;
             bombState < game::kStateCount; ++bombState) {
            if (!mapRuntime_.stateDataRuntime().bombTargetBaseIndex(
                    static_cast<std::int32_t>(bombState)).has_value() ||
                !mapRuntime_.stateDataRuntime().bombDurationSlot7(
                    static_cast<std::int32_t>(bombState)).has_value()) {
                result.status = ComputerAvoidBombStatus::bomb_state_unavailable;
                return result;
            }
        }

        // Every reached native invocation consumes exactly one Random(100)
        // output before looking at Bomb records or owned-base candidates.
        const auto roll = gameLocalRandomValue(100);
        if (!roll.has_value()) {
            result.status = ComputerAvoidBombStatus::game_random_unavailable;
            return result;
        }
        result.randomRoll = *roll;
        if (result.randomRoll >= result.randomThreshold) return result;

        const auto findArmyCounts = [](
            const game::MapRouteRuntime& map,
            std::int32_t ownerState,
            std::optional<std::size_t>& freeSlot,
            std::int32_t& ownerArmyCount) -> bool {
            freeSlot.reset();
            ownerArmyCount = 0;
            if (!map.hasCompleteNativeArmyDataSnapshot()) return false;
            for (std::size_t slot = 0;
                 slot < game::kNativeArmyDataRecordCount; ++slot) {
                const game::ArmyRouteState* army = map.armyRoute(slot);
                if (army == nullptr) return false;
                if (army->ownerStateIndex == -1 && !freeSlot.has_value()) {
                    freeSlot = slot;
                }
                if (army->ownerStateIndex == ownerState &&
                    army->movementProgress.rawValue() >= 0) {
                    ++ownerArmyCount;
                }
            }
            return true;
        };

        // Bomb-owner states are visited in native order 0,1,2,3. Each
        // successful send commits before the next owner is examined.
        for (std::size_t bombState = 0;
             bombState < game::kStateCount; ++bombState) {
            const std::int32_t bombOwner = static_cast<std::int32_t>(bombState);
            const auto target =
                mapRuntime_.stateDataRuntime().bombTargetBaseIndex(bombOwner);
            const auto countdown =
                mapRuntime_.stateDataRuntime().bombDurationSlot7(bombOwner);
            if (!target.has_value() || !countdown.has_value()) {
                result.status = ComputerAvoidBombStatus::bomb_state_unavailable;
                return result;
            }
            if (*target < 0 || *countdown != 1) continue;

            // MakeBaseList(state) is the ascending owner-equality scan. The
            // Bomb target must be among that state's owned bases.
            std::int32_t sourceBase = -1;
            for (std::size_t baseIndex = 0;
                 baseIndex < game::kBaseCount; ++baseIndex) {
                const game::BaseRuntimeRecord* base =
                    mapRuntime_.baseRuntime().base(
                        static_cast<std::int32_t>(baseIndex));
                if (base == nullptr) {
                    result.status = ComputerAvoidBombStatus::base_state_unavailable;
                    return result;
                }
                if (base->ownerStateIndex == stateIndex &&
                    static_cast<std::int32_t>(baseIndex) == *target) {
                    sourceBase = static_cast<std::int32_t>(baseIndex);
                    break;
                }
            }
            if (sourceBase < 0) continue;

            std::optional<std::size_t> freeArmySlot{};
            std::int32_t ownerArmyCount = 0;
            if (!findArmyCounts(
                    mapRuntime_, stateIndex, freeArmySlot, ownerArmyCount)) {
                result.status = ComputerAvoidBombStatus::army_snapshot_unavailable;
                return result;
            }
            if (!freeArmySlot.has_value() ||
                ownerArmyCount > result.difficultyIndex) {
                continue;
            }

            const auto sourceSoldiers =
                mapRuntime_.baseSoldierSlot(sourceBase, stateIndex);
            if (!sourceSoldiers.has_value()) {
                result.status = ComputerAvoidBombStatus::base_state_unavailable;
                return result;
            }
            if (*sourceSoldiers <= 1) continue;

            std::int32_t bestDirection = -1;
            std::int32_t bestDistanceSquared = 200;
            for (std::int32_t direction = 0;
                 direction < static_cast<std::int32_t>(
                     game::kMapDirectionSlotCount);
                 ++direction) {
                const auto passability = mapRuntime_.evaluatePassabilityRule(
                    sourceBase, stateIndex, direction);
                if (passability.status ==
                    game::PassabilityRuleStatus::needs_state_counter) {
                    result.status =
                        ComputerAvoidBombStatus::passability_state_unavailable;
                    return result;
                }
                if (!passability.isPassable()) continue;
                if (!passability.neighbor.neighborBaseIndex.has_value()) continue;

                const auto reserved = mapRuntime_.isDirectionReserved(
                    sourceBase, direction, stateIndex);
                if (!reserved.has_value()) {
                    result.status = ComputerAvoidBombStatus::neighbor_state_unavailable;
                    return result;
                }
                if (*reserved) continue;

                const std::int32_t neighborIndex =
                    static_cast<std::int32_t>(
                        *passability.neighbor.neighborBaseIndex);
                const game::BaseRuntimeRecord* neighbor =
                    mapRuntime_.baseRuntime().base(neighborIndex);
                if (neighbor == nullptr || !neighbor->occupied()) continue;

                const std::int32_t neighborOwner = neighbor->ownerStateIndex;
                bool friendlyOrUnion = neighborOwner == stateIndex;
                if (!friendlyOrUnion && neighborOwner >= 0 &&
                    neighborOwner < static_cast<std::int32_t>(game::kStateCount)) {
                    const auto ownerTeam =
                        mapRuntime_.stateDataRuntime().teamIndex(neighborOwner);
                    const auto activeTeam =
                        mapRuntime_.stateDataRuntime().teamIndex(stateIndex);
                    if (!ownerTeam.has_value() || !activeTeam.has_value()) {
                        result.status =
                            ComputerAvoidBombStatus::neighbor_state_unavailable;
                        return result;
                    }
                    friendlyOrUnion = *ownerTeam == *activeTeam;
                }
                if (!friendlyOrUnion) continue;

                const std::int32_t sourceRow = sourceBase / 10;
                const std::int32_t sourceColumn = sourceBase - sourceRow * 10;
                const std::int32_t neighborRow = neighborIndex / 10;
                const std::int32_t neighborColumn =
                    neighborIndex - neighborRow * 10;
                const std::int32_t rowDelta = sourceRow - neighborRow;
                const std::int32_t columnDelta =
                    sourceColumn - neighborColumn;
                const std::int32_t distanceSquared =
                    rowDelta * rowDelta + columnDelta * columnDelta;
                if (bestDirection < 0
                    ? distanceSquared <= 199
                    : distanceSquared < bestDistanceSquared) {
                    bestDirection = direction;
                    bestDistanceSquared = distanceSquared;
                }
            }
            if (bestDirection < 0) continue;

            const std::int32_t amount = *sourceSoldiers - 1;
            game::MapRouteRuntime stagedMap = mapRuntime_;
            auto words = stagedMap.armyRecordRawWords(*freeArmySlot);
            const auto dispatchPool =
                stagedMap.baseDispatchPool(sourceBase, stateIndex);
            if (!words.has_value() || !dispatchPool.has_value()) {
                result.status = ComputerAvoidBombStatus::dispatch_pool_unavailable;
                return result;
            }
            // Native caller pre-debits both fields; SetArmyMove's common
            // dispatch commit then performs the second +0x8C debit.
            (*words)[0] = stateIndex;
            (*words)[1] = -1;
            (*words)[2] = amount;
            (*words)[3] = sourceBase;
            if (!stagedMap.restoreArmyRecordRawWords(*freeArmySlot, *words) ||
                !stagedMap.setBaseSoldierSlot(
                    sourceBase, stateIndex, *sourceSoldiers - amount) ||
                !stagedMap.setBaseDispatchPool(
                    sourceBase, stateIndex, *dispatchPool - amount)) {
                result.status = ComputerAvoidBombStatus::dispatch_pool_unavailable;
                return result;
            }

            const auto route =
                stagedMap.issueRouteSegment(*freeArmySlot, bestDirection);
            if (!route.has_value() || !static_cast<bool>(*route)) {
                result.status = ComputerAvoidBombStatus::route_setup_failed;
                return result;
            }
            const auto chain =
                stagedMap.findChainDirection(sourceBase, route->nextBaseIndex);
            const std::int32_t chainIndex =
                chain.direction.has_value()
                    ? static_cast<std::int32_t>(*chain.direction) : -1;
            if (!stagedMap.setArmyChainIndex(*freeArmySlot, chainIndex)) {
                result.status = ComputerAvoidBombStatus::chain_state_unavailable;
                return result;
            }

            const auto speedTimer =
                stagedMap.stateDataRuntime().processPassEffectCounter(
                    stateIndex, 0u);
            if (!speedTimer.has_value()) {
                result.status = ComputerAvoidBombStatus::speed_timer_unavailable;
                return result;
            }
            const auto speed =
                stagedMap.updateArmySpeed(*freeArmySlot, *speedTimer, true);
            if (!speed) {
                result.status = ComputerAvoidBombStatus::speed_update_failed;
                return result;
            }

            if (!scriptEventSnapshot_.has_value()) {
                result.status = ComputerAvoidBombStatus::script_event_unavailable;
                return result;
            }
            const auto previousScriptSnapshot = scriptEventSnapshot_;
            const auto mainHead =
                stagedMap.stateDataRuntime().mainHeadBaseIndex(stateIndex);
            if (!mainHead.has_value()) {
                result.status = ComputerAvoidBombStatus::script_event_unavailable;
                return result;
            }
            script::ScriptEventCheckRequest eventRequest{};
            eventRequest.eventType = 2;
            eventRequest.descriptorSelector = 2;
            eventRequest.predicateValue = *mainHead;
            eventRequest.auxiliaryValue = stateIndex;
            const auto eventResult = runScriptEventCheck(eventRequest, eventHost);
            const bool eventCompleted =
                eventResult.status == script::ScriptEventCheckStatus::reserved_active ||
                eventResult.status == script::ScriptEventCheckStatus::queued ||
                eventResult.status == script::ScriptEventCheckStatus::not_found ||
                eventResult.status == script::ScriptEventCheckStatus::winner_present;
            if (!eventCompleted) {
                scriptEventSnapshot_ = previousScriptSnapshot;
                result.status = ComputerAvoidBombStatus::script_event_failed;
                return result;
            }

            const auto dispatchCommit =
                stagedMap.commitArmyDispatch(*freeArmySlot);
            if (!dispatchCommit.has_value() ||
                *dispatchCommit != game::ArmyDispatchAccountingStatus::success) {
                scriptEventSnapshot_ = previousScriptSnapshot;
                result.status = ComputerAvoidBombStatus::dispatch_commit_failed;
                return result;
            }

            mapRuntime_ = std::move(stagedMap);
            result.evacuations[result.evacuationCount++] =
                ComputerAvoidBombEvacuation{
                    *freeArmySlot, bombOwner, sourceBase,
                    route->nextBaseIndex, bestDirection, amount
                };
        }

        return result;
    }

    // Native ComputerFunc's conditional prefix, after updateComputer has
    // admitted this entered, non-active, non-ruined state:
    //   if (Game +0xA744 == 1 + 10*(5 - Game +0xA7F0)):
    //       ComputerMoveHead(state);
    //       ComputerAvoidBomb(state);
    // No RNG draw or Script event occurs when the countdown gate is not met.
    // The outer updateComputer script/dialog/network guards and the later
    // Inroad/SendArmy/Retreat/UseItem stages remain caller-owned.
    [[nodiscard]] ComputerFuncHeadBombResult
    runNativeComputerFuncHeadAndBomb(
        std::int32_t stateIndex,
        battle::NativeBattleSlice slice,
        const script::ScriptEventPredicateHost& eventHost) {
        ComputerFuncHeadBombResult result{};
        result.stateIndex = stateIndex;
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(game::kStateCount)) {
            result.status = ComputerFuncHeadBombStatus::invalid_state_index;
            return result;
        }

        if (!state_.difficultyIndexA7F0.has_value() ||
            *state_.difficultyIndexA7F0 < 0 ||
            *state_.difficultyIndexA7F0 > 4) {
            result.status = ComputerFuncHeadBombStatus::difficulty_unavailable;
            return result;
        }
        result.difficultyIndex = *state_.difficultyIndexA7F0;
        result.countdownValue = turnEndCountdownRuntime_.value();
        result.requiredCountdownValue =
            1 + 10 * (5 - result.difficultyIndex);

        if (!state_.enteredStateMaskA7EC.has_value()) {
            result.status =
                ComputerFuncHeadBombStatus::entered_state_mask_unavailable;
            return result;
        }
        const std::uint32_t enteredBit =
            std::uint32_t{1} << static_cast<unsigned int>(stateIndex);
        if ((*state_.enteredStateMaskA7EC & enteredBit) == 0u) {
            result.status = ComputerFuncHeadBombStatus::state_not_entered;
            return result;
        }
        if (!state_.activeStateIndexA7E8.has_value()) {
            result.status =
                ComputerFuncHeadBombStatus::active_state_unavailable;
            return result;
        }
        if (*state_.activeStateIndexA7E8 == stateIndex) {
            result.status =
                ComputerFuncHeadBombStatus::active_state_is_computer_state;
            return result;
        }
        if (!state_.ruinStateFlagsA810.has_value()) {
            result.status =
                ComputerFuncHeadBombStatus::ruin_flags_unavailable;
            return result;
        }
        if ((*state_.ruinStateFlagsA810)[static_cast<std::size_t>(stateIndex)]) {
            result.status = ComputerFuncHeadBombStatus::state_ruined;
            return result;
        }

        if (result.countdownValue != result.requiredCountdownValue) {
            result.status =
                ComputerFuncHeadBombStatus::countdown_gate_not_reached;
            return result;
        }

        // Preserve the native call order. EventCheck(2,5) from MoveHead may
        // reserve Script work, but the current ComputerFunc continues into
        // ComputerAvoidBomb in the same GamePlay pass.
        result.moveHead = runNativeComputerMoveHead(stateIndex, slice, eventHost);
        if (!*result.moveHead) {
            result.status = ComputerFuncHeadBombStatus::move_head_failed;
            return result;
        }
        result.avoidBomb = runNativeComputerAvoidBomb(stateIndex, eventHost);
        if (!*result.avoidBomb) {
            result.status = ComputerFuncHeadBombStatus::avoid_bomb_failed;
            return result;
        }

        result.status = ComputerFuncHeadBombStatus::success;
        return result;
    }


    // Native ComputerInroad(state,int&): build the ascending positive-garrison
    // candidate list, accumulate garrisons at bases with an active attack
    // marker, score each passable edge with GetBaseSolPow and the raw
    // m_generalDat[generalId]+0x0C weight, then select/send one army.
    //
    // The returned accumulator is intentionally exposed: the following
    // ComputerUseItem(state,int) call consumes it. Caller cadence and the
    // separate ComputerSendArmy/Retreat/UseItem stages remain separate.
    [[nodiscard]] ComputerInroadResult runNativeComputerInroad(
        std::int32_t stateIndex,
        battle::NativeBattleSlice slice,
        const script::ScriptEventPredicateHost& eventHost) {
        using battle::battle_math_detail::wrapAdd;
        using battle::battle_math_detail::wrapMultiply;
        using battle::battle_math_detail::wrapSubtract;

        ComputerInroadResult result{};
        result.stateIndex = stateIndex;
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(game::kStateCount)) {
            result.status = ComputerInroadStatus::invalid_state_index;
            return result;
        }
        const std::uint32_t stateBit =
            std::uint32_t{1} << static_cast<unsigned int>(stateIndex);
        if (!state_.enteredStateMaskA7EC.has_value()) {
            result.status =
                ComputerInroadStatus::entered_state_mask_unavailable;
            return result;
        }
        if ((*state_.enteredStateMaskA7EC & stateBit) == 0u) {
            result.status = ComputerInroadStatus::state_not_entered;
            return result;
        }
        if (!state_.ruinStateFlagsA810.has_value()) {
            result.status = ComputerInroadStatus::ruin_flags_unavailable;
            return result;
        }
        if ((*state_.ruinStateFlagsA810)[static_cast<std::size_t>(stateIndex)]) {
            result.status = ComputerInroadStatus::state_ruined;
            return result;
        }
        if (!state_.activeStateIndexA7E8.has_value()) {
            result.status = ComputerInroadStatus::active_state_unavailable;
            return result;
        }
        if (*state_.activeStateIndexA7E8 == stateIndex) {
            result.status = ComputerInroadStatus::active_state_is_computer_state;
            return result;
        }
        if (!state_.difficultyIndexA7F0.has_value() ||
            *state_.difficultyIndexA7F0 < 0 ||
            *state_.difficultyIndexA7F0 > 4) {
            result.status = ComputerInroadStatus::difficulty_unavailable;
            return result;
        }
        result.difficultyIndex = *state_.difficultyIndexA7F0;

        const auto generalId =
            mapRuntime_.stateDataRuntime().generalIndex(stateIndex);
        if (!generalId.has_value()) {
            result.status = ComputerInroadStatus::general_id_unavailable;
            return result;
        }
        result.generalId = *generalId;
        if (result.generalId < 0 || result.generalId >= 12) {
            result.status = ComputerInroadStatus::invalid_general_id;
            return result;
        }
        if (!mapRuntime_.hasNativeBaseDataSnapshot()) {
            result.status = ComputerInroadStatus::base_snapshot_unavailable;
            return result;
        }
        if (!mapRuntime_.hasCompleteNativeArmyDataSnapshot()) {
            result.status = ComputerInroadStatus::army_snapshot_unavailable;
            return result;
        }
        const auto activeTeam =
            mapRuntime_.stateDataRuntime().teamIndex(stateIndex);
        if (!activeTeam.has_value()) {
            result.status = ComputerInroadStatus::team_index_unavailable;
            return result;
        }

        // GetFreeArmy() is the first owner==-1 ARMY_DATA row; GetArmy(state)
        // counts the same owner only while +0x1C movement progress is >=0.
        for (std::size_t slot = 0;
             slot < game::kNativeArmyDataRecordCount;
             ++slot) {
            const game::ArmyRouteState* army = mapRuntime_.armyRoute(slot);
            if (army == nullptr) {
                result.status = ComputerInroadStatus::army_snapshot_unavailable;
                return result;
            }
            if (army->ownerStateIndex == -1 && !result.freeArmySlot.has_value()) {
                result.freeArmySlot = slot;
            }
            if (army->ownerStateIndex == stateIndex &&
                army->movementProgress.rawValue() >= 0) {
                ++result.inFlightArmyCount;
            }
        }
        if (!result.freeArmySlot.has_value()) {
            result.noFreeArmySlot = true;
            return result;
        }
        if (result.inFlightArmyCount > result.difficultyIndex) {
            result.entryBlockedByArmyLimit = true;
            return result;
        }

        static constexpr std::array<std::int32_t, 12> kGeneralDataPlus0C{{
            5, 10, 15, 24, 29, 34, 20, 21, 22, 23, 22, 0
        }};
        const std::int32_t generalWeight =
            kGeneralDataPlus0C[static_cast<std::size_t>(result.generalId)];

        struct Candidate {
            std::int32_t baseIndex{-1};
            std::int32_t sourceSoldiers{0};
            std::int32_t sourcePower{0};
            std::size_t listPosition{0};
        };
        std::array<Candidate, game::kBaseCount> candidates{};
        std::size_t scoreCandidateCount = 0;

        // MakeBaseList(state): positive garrisons in ascending BASE_DATA order.
        // Active-attack bases contribute to the output reference accumulator,
        // but do not participate in this ComputerInroad route-score pass.
        for (std::size_t baseIndex = 0;
             baseIndex < game::kBaseCount;
             ++baseIndex) {
            const std::int32_t index = static_cast<std::int32_t>(baseIndex);
            const game::BaseRuntimeRecord* base =
                mapRuntime_.baseRuntime().base(index);
            if (base == nullptr) {
                result.status = ComputerInroadStatus::base_state_unavailable;
                return result;
            }
            if (!base->occupied()) continue;
            const auto soldiers =
                mapRuntime_.baseSoldierSlot(index, stateIndex);
            if (!soldiers.has_value()) {
                result.status = ComputerInroadStatus::base_state_unavailable;
                return result;
            }
            if (*soldiers <= 0) continue;

            const std::size_t listPosition = result.candidateCount;
            result.candidateBaseIndices[result.candidateCount++] = index;
            if (!base->battleAttackerStateIndex.has_value()) {
                result.status = ComputerInroadStatus::base_state_unavailable;
                return result;
            }
            if (*base->battleAttackerStateIndex != -1) {
                result.accumulatedAttackGarrison = wrapAdd(
                    result.accumulatedAttackGarrison, *soldiers);
                continue;
            }

            const auto sourcePower = getNativeBaseSolPow(
                index, stateIndex, slice);
            if (!sourcePower) {
                result.status = ComputerInroadStatus::base_power_unavailable;
                result.basePowerStatus = sourcePower.status;
                return result;
            }
            if (sourcePower.value <= 0) continue;

            candidates[scoreCandidateCount++] =
                Candidate{index, *soldiers, sourcePower.value, listPosition};
        }

        // Score every passable direction before source/direction selection.
        for (std::size_t candidateIndex = 0;
             candidateIndex < scoreCandidateCount;
             ++candidateIndex) {
            const Candidate& candidate = candidates[candidateIndex];
            std::int32_t score = 0;
            for (std::int32_t direction = 0;
                 direction < static_cast<std::int32_t>(
                     game::kMapDirectionSlotCount);
                 ++direction) {
                const auto passability =
                    mapRuntime_.evaluatePassabilityRule(
                        candidate.baseIndex, stateIndex, direction);
                if (passability.status ==
                        game::PassabilityRuleStatus::needs_state_counter ||
                    passability.status ==
                        game::PassabilityRuleStatus::invalid_base_index ||
                    passability.status ==
                        game::PassabilityRuleStatus::source_unoccupied ||
                    passability.status ==
                        game::PassabilityRuleStatus::invalid_direction ||
                    passability.status ==
                        game::PassabilityRuleStatus::invalid_owner_state) {
                    result.status = ComputerInroadStatus::passability_unavailable;
                    return result;
                }
                if (!passability.isPassable()) continue;
                if (!passability.neighbor.neighborBaseIndex.has_value()) {
                    result.status = ComputerInroadStatus::passability_unavailable;
                    return result;
                }
                const std::int32_t neighborIndex = static_cast<std::int32_t>(
                    *passability.neighbor.neighborBaseIndex);
                const game::BaseRuntimeRecord* neighbor =
                    mapRuntime_.baseRuntime().base(neighborIndex);
                if (neighbor == nullptr || !neighbor->occupied()) {
                    result.status = ComputerInroadStatus::base_state_unavailable;
                    return result;
                }
                const auto neighborFlags =
                    mapRuntime_.nativeBaseFlagsWord2C(neighborIndex);
                if (!neighborFlags.has_value()) {
                    result.status = ComputerInroadStatus::base_snapshot_unavailable;
                    return result;
                }
                if ((*neighborFlags & 0x02u) != 0u) continue;

                const std::int32_t neighborOwner = neighbor->ownerStateIndex;
                if (neighborOwner < -1 ||
                    neighborOwner >= static_cast<std::int32_t>(game::kStateCount)) {
                    result.status = ComputerInroadStatus::base_state_unavailable;
                    return result;
                }
                if (neighborOwner >= 0) {
                    const auto neighborTeam =
                        mapRuntime_.stateDataRuntime().teamIndex(neighborOwner);
                    if (!neighborTeam.has_value()) {
                        result.status = ComputerInroadStatus::team_index_unavailable;
                        return result;
                    }
                    if (*neighborTeam == *activeTeam) continue;
                }

                const auto ownerPower = getNativeBaseSolPow(
                    neighborIndex, neighborOwner, slice);
                if (!ownerPower) {
                    result.status = ComputerInroadStatus::base_power_unavailable;
                    result.basePowerStatus = ownerPower.status;
                    return result;
                }
                const auto statePower = getNativeBaseSolPow(
                    neighborIndex, stateIndex, slice);
                if (!statePower) {
                    result.status = ComputerInroadStatus::base_power_unavailable;
                    result.basePowerStatus = statePower.status;
                    return result;
                }
                // delta = sourcePower - (ownerPower - actingStatePower)
                const std::int32_t ownerMinusState = wrapSubtract(
                    ownerPower.value, statePower.value);
                const std::int32_t delta = wrapSubtract(
                    candidate.sourcePower, ownerMinusState);

                std::int32_t adjustment = 0;
                if (neighborOwner == -1) {
                    adjustment = std::max<std::int32_t>(0, delta);
                } else {
                    const std::int32_t weight = delta > 0
                        ? std::max<std::int32_t>(
                            150, wrapAdd(100, generalWeight))
                        : std::max<std::int32_t>(
                            150, wrapSubtract(200, generalWeight));
                    adjustment = wrapMultiply(delta, weight) / 100;
                }
                score = wrapAdd(score, adjustment);
            }
            result.candidateScores[candidate.listPosition] = score;
        }

        // Select the highest-scoring source which has a legal IsTroops route.
        // Strict comparisons preserve the earliest source and direction on ties.
        std::int32_t bestScore = 0;
        for (std::size_t candidateIndex = 0;
             candidateIndex < scoreCandidateCount;
             ++candidateIndex) {
            const Candidate& candidate = candidates[candidateIndex];
            const std::int32_t candidateScore =
                result.candidateScores[candidate.listPosition];
            if (candidateScore <= bestScore) continue;

            std::int32_t bestDirection = -1;
            std::int32_t bestSurplus = 1;
            std::int32_t bestTarget = -1;
            for (std::int32_t direction = 0;
                 direction < static_cast<std::int32_t>(
                     game::kMapDirectionSlotCount);
                 ++direction) {
                const auto troops = mapRuntime_.checkIsTroops(
                    candidate.baseIndex, stateIndex,
                    *state_.activeStateIndexA7E8, direction, 1);
                if (troops.status == game::IsTroopsStatus::unknown_hold_timer ||
                    troops.status ==
                        game::IsTroopsStatus::unknown_passability_counter ||
                    troops.status ==
                        game::IsTroopsStatus::invalid_source_base ||
                    troops.status ==
                        game::IsTroopsStatus::invalid_state_index ||
                    troops.status ==
                        game::IsTroopsStatus::invalid_active_state ||
                    troops.status == game::IsTroopsStatus::invalid_direction ||
                    troops.status ==
                        game::IsTroopsStatus::unknown_source_garrison) {
                    result.status = ComputerInroadStatus::passability_unavailable;
                    return result;
                }
                if (!troops) continue;

                const auto passability =
                    mapRuntime_.evaluatePassabilityRule(
                        candidate.baseIndex, stateIndex, direction);
                if (!passability.isPassable() ||
                    !passability.neighbor.neighborBaseIndex.has_value()) {
                    result.status = ComputerInroadStatus::passability_unavailable;
                    return result;
                }
                const std::int32_t neighborIndex = static_cast<std::int32_t>(
                    *passability.neighbor.neighborBaseIndex);
                const game::BaseRuntimeRecord* neighbor =
                    mapRuntime_.baseRuntime().base(neighborIndex);
                if (neighbor == nullptr || !neighbor->occupied()) {
                    result.status = ComputerInroadStatus::base_state_unavailable;
                    return result;
                }
                const auto neighborFlags =
                    mapRuntime_.nativeBaseFlagsWord2C(neighborIndex);
                if (!neighborFlags.has_value()) {
                    result.status = ComputerInroadStatus::base_snapshot_unavailable;
                    return result;
                }
                if ((*neighborFlags & 0x02u) != 0u) continue;

                const std::int32_t neighborOwner = neighbor->ownerStateIndex;
                if (neighborOwner < -1 ||
                    neighborOwner >= static_cast<std::int32_t>(game::kStateCount)) {
                    result.status = ComputerInroadStatus::base_state_unavailable;
                    return result;
                }
                if (neighborOwner >= 0) {
                    const auto neighborTeam =
                        mapRuntime_.stateDataRuntime().teamIndex(neighborOwner);
                    if (!neighborTeam.has_value()) {
                        result.status = ComputerInroadStatus::team_index_unavailable;
                        return result;
                    }
                    if (*neighborTeam == *activeTeam) continue;
                }

                const std::int32_t destinationSlot =
                    neighborOwner == -1
                        ? static_cast<std::int32_t>(game::kStateCount)
                        : neighborOwner;
                const auto destinationSoldiers =
                    mapRuntime_.baseSoldierSlot(neighborIndex, destinationSlot);
                if (!destinationSoldiers.has_value()) {
                    result.status = ComputerInroadStatus::base_state_unavailable;
                    return result;
                }
                const std::int32_t rawSurplus =
                    wrapSubtract(candidate.sourceSoldiers, *destinationSoldiers);
                const std::int32_t surplus = neighborOwner == -1
                    ? rawSurplus
                    : wrapMultiply(3, rawSurplus) / 2;
                if (surplus > bestSurplus) {
                    bestSurplus = surplus;
                    bestDirection = direction;
                    bestTarget = neighborIndex;
                }
            }

            if (bestDirection >= 0) {
                bestScore = candidateScore;
                result.selectedSourceBase = candidate.baseIndex;
                result.selectedTargetBase = bestTarget;
                result.selectedDirection = bestDirection;
                result.selectedSourceScore = candidateScore;
                result.selectedRouteSurplus = bestSurplus;
            }
        }

        if (result.selectedSourceBase < 0 ||
            result.selectedTargetBase < 0 ||
            result.selectedDirection < 0) {
            return result;
        }

        const Candidate* selectedCandidate = nullptr;
        for (std::size_t i = 0; i < scoreCandidateCount; ++i) {
            if (candidates[i].baseIndex == result.selectedSourceBase) {
                selectedCandidate = &candidates[i];
                break;
            }
        }
        if (selectedCandidate == nullptr) {
            result.status = ComputerInroadStatus::base_state_unavailable;
            return result;
        }
        const game::BaseRuntimeRecord* destination =
            mapRuntime_.baseRuntime().base(result.selectedTargetBase);
        if (destination == nullptr) {
            result.status = ComputerInroadStatus::base_state_unavailable;
            return result;
        }
        const auto destinationPower = getNativeBaseSolPow(
            result.selectedTargetBase, destination->ownerStateIndex, slice);
        if (!destinationPower) {
            result.status = ComputerInroadStatus::base_power_unavailable;
            result.basePowerStatus = destinationPower.status;
            return result;
        }
        result.destinationPower = destinationPower.value;

        // Native signed divisions are kept at their original truncation points.
        const std::int32_t difficulty = result.difficultyIndex;
        std::int32_t randomBound = wrapAdd(
            result.destinationPower, wrapMultiply(2, difficulty));
        randomBound = wrapAdd(
            randomBound,
            wrapMultiply(difficulty, result.destinationPower) / 8);
        if (!destination->battleAttackerStateIndex.has_value()) {
            result.status = ComputerInroadStatus::base_state_unavailable;
            return result;
        }
        if (*destination->battleAttackerStateIndex == stateIndex) {
            const auto destinationGarrison =
                mapRuntime_.baseSoldierSlot(result.selectedTargetBase, stateIndex);
            if (!destinationGarrison.has_value()) {
                result.status = ComputerInroadStatus::base_state_unavailable;
                return result;
            }
            randomBound = wrapSubtract(randomBound, *destinationGarrison);
        }
        result.randomBound = randomBound;
        const std::int32_t q = randomBound / (difficulty + 1);
        const auto randomValue = gameLocalRandomValue(q);
        if (!randomValue.has_value()) {
            result.status = ComputerInroadStatus::game_random_unavailable;
            return result;
        }
        result.randomRoll = *randomValue;
        result.randomDrawConsumed = q > 0;
        const std::int32_t rawAmount = wrapSubtract(
            wrapAdd(randomBound, q / 2), result.randomRoll);
        result.soldierAmount = std::min(
            std::max<std::int32_t>(2, rawAmount),
            wrapSubtract(selectedCandidate->sourceSoldiers, 1));
        if (result.soldierAmount <= 0) return result;

        // SetArmyMove rechecks the reservation after Random(q). A rejected
        // reserved direction still consumes the random output above.
        const auto reserved = mapRuntime_.isDirectionReserved(
            result.selectedSourceBase, result.selectedDirection, stateIndex);
        if (!reserved.has_value()) {
            result.status = ComputerInroadStatus::passability_unavailable;
            return result;
        }
        if (*reserved) return result;

        const auto dispatchPool = mapRuntime_.baseDispatchPool(
            result.selectedSourceBase, stateIndex);
        const auto mainHead =
            mapRuntime_.stateDataRuntime().mainHeadBaseIndex(stateIndex);
        const auto speedTimer =
            mapRuntime_.stateDataRuntime().processPassEffectCounter(stateIndex, 0u);
        if (!dispatchPool.has_value()) {
            result.status = ComputerInroadStatus::base_state_unavailable;
            return result;
        }
        if (!mainHead.has_value() || !scriptEventSnapshot_.has_value()) {
            result.status = ComputerInroadStatus::script_event_unavailable;
            return result;
        }
        if (!speedTimer.has_value()) {
            result.status = ComputerInroadStatus::speed_timer_unavailable;
            return result;
        }
        result.dispatchPoolBefore = *dispatchPool;

        game::MapRouteRuntime stagedMap = mapRuntime_;
        auto armyWords = stagedMap.armyRecordRawWords(*result.freeArmySlot);
        if (!armyWords.has_value()) {
            result.status = ComputerInroadStatus::army_snapshot_unavailable;
            return result;
        }
        (*armyWords)[0] = stateIndex;
        (*armyWords)[1] = -1;
        (*armyWords)[2] = result.soldierAmount;
        (*armyWords)[3] = result.selectedSourceBase;
        if (!stagedMap.restoreArmyRecordRawWords(
                *result.freeArmySlot, *armyWords) ||
            !stagedMap.setBaseSoldierSlot(
                result.selectedSourceBase, stateIndex,
                wrapSubtract(selectedCandidate->sourceSoldiers, result.soldierAmount)) ||
            !stagedMap.setBaseDispatchPool(
                result.selectedSourceBase, stateIndex,
                wrapSubtract(*dispatchPool, result.soldierAmount))) {
            result.status = ComputerInroadStatus::dispatch_commit_failed;
            return result;
        }

        const auto route = stagedMap.issueRouteSegment(
            *result.freeArmySlot, result.selectedDirection);
        if (!route.has_value() || !static_cast<bool>(*route)) {
            result.status = ComputerInroadStatus::route_setup_failed;
            return result;
        }
        const auto chain = stagedMap.findChainDirection(
            result.selectedSourceBase, route->nextBaseIndex);
        const std::int32_t chainIndex = chain.direction.has_value()
            ? static_cast<std::int32_t>(*chain.direction) : -1;
        if (!stagedMap.setArmyChainIndex(*result.freeArmySlot, chainIndex)) {
            result.status = ComputerInroadStatus::chain_state_unavailable;
            return result;
        }
        const auto speed = stagedMap.updateArmySpeed(
            *result.freeArmySlot, *speedTimer, true);
        if (!speed) {
            result.status = ComputerInroadStatus::speed_update_failed;
            return result;
        }
        result.speed = speed;
        result.destinationBaseIndex = route->nextBaseIndex;

        const auto previousScriptSnapshot = scriptEventSnapshot_;
        script::ScriptEventCheckRequest eventRequest{};
        eventRequest.eventType = 2;
        eventRequest.descriptorSelector = 2;
        eventRequest.predicateValue = *mainHead;
        eventRequest.auxiliaryValue = stateIndex;
        const auto eventResult = runScriptEventCheck(eventRequest, eventHost);
        result.eventCheck = eventResult;
        const bool eventCompleted =
            eventResult.status == script::ScriptEventCheckStatus::reserved_active ||
            eventResult.status == script::ScriptEventCheckStatus::queued ||
            eventResult.status == script::ScriptEventCheckStatus::not_found ||
            eventResult.status == script::ScriptEventCheckStatus::winner_present;
        if (!eventCompleted) {
            scriptEventSnapshot_ = previousScriptSnapshot;
            result.status = ComputerInroadStatus::script_event_failed;
            return result;
        }

        // ComputerInroad pre-debits +0x8C. SetArmyMove's common commit then
        // debits the same pool again; preserve this caller-specific native write.
        const auto committed = stagedMap.commitArmyDispatch(*result.freeArmySlot);
        if (!committed.has_value() ||
            *committed != game::ArmyDispatchAccountingStatus::success) {
            scriptEventSnapshot_ = previousScriptSnapshot;
            result.status = ComputerInroadStatus::dispatch_commit_failed;
            return result;
        }
        result.dispatchPoolAfter = stagedMap.baseDispatchPool(
            result.selectedSourceBase, stateIndex);
        mapRuntime_ = std::move(stagedMap);
        result.dispatched = true;
        result.status = ComputerInroadStatus::success;
        return result;
    }

    // Game-owned ComputerSendArmy(state) implementation from the paired
    // ARMv6/ARMv7 trace. It deliberately builds its own candidate list:
    // this list is not MakeBaseList's owner-only list used by ComputerMoveHead.
    [[nodiscard]] ComputerSendArmyResult runNativeComputerSendArmy(
        std::int32_t stateIndex,
        battle::NativeBattleSlice slice,
        const script::ScriptEventPredicateHost& eventHost) {
        ComputerSendArmyResult result{};
        result.stateIndex = stateIndex;
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(game::kStateCount)) {
            result.status = ComputerSendArmyStatus::invalid_state_index;
            return result;
        }

        if (!state_.enteredStateMaskA7EC.has_value()) {
            result.status =
                ComputerSendArmyStatus::entered_state_mask_unavailable;
            return result;
        }
        const std::uint32_t enteredBit =
            std::uint32_t{1} << static_cast<unsigned int>(stateIndex);
        if ((*state_.enteredStateMaskA7EC & enteredBit) == 0u) {
            result.status = ComputerSendArmyStatus::state_not_entered;
            return result;
        }
        if (!state_.activeStateIndexA7E8.has_value()) {
            result.status = ComputerSendArmyStatus::active_state_unavailable;
            return result;
        }
        const std::int32_t activeState = *state_.activeStateIndexA7E8;
        if (activeState == stateIndex) {
            result.status =
                ComputerSendArmyStatus::active_state_is_computer_state;
            return result;
        }
        if (!state_.ruinStateFlagsA810.has_value()) {
            result.status = ComputerSendArmyStatus::ruin_flags_unavailable;
            return result;
        }
        if ((*state_.ruinStateFlagsA810)[static_cast<std::size_t>(stateIndex)]) {
            result.status = ComputerSendArmyStatus::state_ruined;
            return result;
        }
        if (!state_.difficultyIndexA7F0.has_value() ||
            *state_.difficultyIndexA7F0 < 0 ||
            *state_.difficultyIndexA7F0 > 4) {
            result.status = ComputerSendArmyStatus::difficulty_unavailable;
            return result;
        }
        result.difficultyIndex = *state_.difficultyIndexA7F0;

        if (!mapRuntime_.hasCompleteNativeArmyDataSnapshot()) {
            result.status = ComputerSendArmyStatus::army_snapshot_unavailable;
            return result;
        }

        // GetFreeArmy(): first ARMY_DATA row whose +0x00 owner is -1.
        // GetArmy(state): count owner matches whose +0x1C movement progress
        // is nonnegative. Inactive Sally provisional rows are not counted.
        std::optional<std::size_t> freeSlot{};
        for (std::size_t slot = 0;
             slot < game::kNativeArmyDataRecordCount; ++slot) {
            const game::ArmyRouteState* army = mapRuntime_.armyRoute(slot);
            if (army == nullptr) {
                result.status = ComputerSendArmyStatus::army_snapshot_unavailable;
                return result;
            }
            if (army->ownerStateIndex == -1 && !freeSlot.has_value()) {
                freeSlot = slot;
            }
            if (army->ownerStateIndex == stateIndex &&
                army->movementProgress.rawValue() >= 0) {
                ++result.inFlightArmyCount;
            }
        }
        if (!freeSlot.has_value() ||
            result.inFlightArmyCount > result.difficultyIndex) {
            return result;
        }
        result.freeArmySlot = *freeSlot;

        const auto activeMainHead =
            mapRuntime_.stateDataRuntime().mainHeadBaseIndex(stateIndex);
        const auto activeTeam =
            mapRuntime_.stateDataRuntime().teamIndex(stateIndex);
        if (!activeMainHead.has_value()) {
            result.status = ComputerSendArmyStatus::main_head_unavailable;
            return result;
        }
        if (!activeTeam.has_value()) {
            result.status = ComputerSendArmyStatus::team_index_unavailable;
            return result;
        }

        // Native ComputerSendArmy first pass. Do not substitute
        // ComputerMoveHead's owner-only MakeBaseList.
        for (std::size_t baseIndex = 0;
             baseIndex < game::kBaseCount;
             ++baseIndex) {
            const game::BaseRuntimeRecord* base =
                mapRuntime_.baseRuntime().base(
                    static_cast<std::int32_t>(baseIndex));
            if (base == nullptr) {
                result.status = ComputerSendArmyStatus::source_state_unavailable;
                return result;
            }
            if (!base->occupied()) continue;

            const std::int32_t owner = base->ownerStateIndex;
            bool appendCandidate = false;
            if (owner != stateIndex) {
                bool unionOwner = false;
                if (owner >= 0) {
                    if (owner >= static_cast<std::int32_t>(game::kStateCount)) {
                        result.status =
                            ComputerSendArmyStatus::team_index_unavailable;
                        return result;
                    }
                    const auto ownerTeam =
                        mapRuntime_.stateDataRuntime().teamIndex(owner);
                    if (!ownerTeam.has_value()) {
                        result.status =
                            ComputerSendArmyStatus::team_index_unavailable;
                        return result;
                    }
                    unionOwner = *ownerTeam == *activeTeam;
                }
                if (!unionOwner) {
                    appendCandidate = true;
                } else if (*activeMainHead == -1) {
                    appendCandidate = true;
                } else {
                    const auto path = mapRuntime_.findBasePath(
                        static_cast<std::int32_t>(baseIndex),
                        *activeMainHead, stateIndex);
                    if (path.status == game::NativeBasePathStatus::found &&
                        path.direction >= 0) {
                        appendCandidate = true;
                    } else if (path.status != game::NativeBasePathStatus::no_path) {
                        result.status =
                            ComputerSendArmyStatus::candidate_path_unavailable;
                        return result;
                    }
                }
            } else if (*activeMainHead == -1) {
                appendCandidate = true;
            } else {
                const auto path = mapRuntime_.findBasePath(
                    static_cast<std::int32_t>(baseIndex),
                    *activeMainHead, stateIndex);
                if (path.status == game::NativeBasePathStatus::found &&
                    path.direction >= 0) {
                    appendCandidate = true;
                } else if (path.status != game::NativeBasePathStatus::no_path) {
                    result.status =
                        ComputerSendArmyStatus::candidate_path_unavailable;
                    return result;
                }
            }

            if (appendCandidate) {
                result.importantBaseCandidates[
                    result.importantBaseCandidateCount++] =
                    static_cast<std::int32_t>(baseIndex);
            }
        }

        const auto generalId =
            mapRuntime_.stateDataRuntime().generalIndex(stateIndex);
        if (!generalId.has_value()) {
            result.status = ComputerSendArmyStatus::important_base_failed;
            return result;
        }
        const auto important = game::getNativeImportantBase(
            mapRuntime_, sallyModeRuntimeState_,
            state_.enteredStateMaskA7EC, state_.activeStateIndexA7E8,
            stateIndex, *generalId, result.difficultyIndex, slice,
            &result.importantBaseCandidates,
            result.importantBaseCandidateCount);
        if (!important) {
            result.status = ComputerSendArmyStatus::important_base_failed;
            return result;
        }
        result.importantBaseIndex = important.selectedBaseIndex;
        if (result.importantBaseIndex < 0) return result;

        // Second pass. The outer neighbor direction is only a passability and
        // head-base gate; GetBasePath's direction is the one passed to IsTroops
        // and stored in ARMY_DATA's eventual route.
        std::int32_t bestMetric = 100;
        for (std::size_t sourceIndex = 0;
             sourceIndex < game::kBaseCount;
             ++sourceIndex) {
            const auto* source =
                mapRuntime_.baseRuntime().base(
                    static_cast<std::int32_t>(sourceIndex));
            if (source == nullptr) {
                result.status = ComputerSendArmyStatus::source_state_unavailable;
                return result;
            }
            if (!source->occupied() ||
                source->battleAttackerStateIndex !=
                    std::optional<std::int32_t>{-1} ||
                static_cast<std::int32_t>(sourceIndex) ==
                    result.importantBaseIndex) {
                continue;
            }

            for (std::int32_t outerDirection = 0;
                 outerDirection <
                    static_cast<std::int32_t>(game::kMapDirectionSlotCount);
                 ++outerDirection) {
                const game::PassabilityRuleResult outer =
                    mapRuntime_.evaluatePassabilityRule(
                        static_cast<std::int32_t>(sourceIndex),
                        stateIndex, outerDirection);
                if (outer.status ==
                    game::PassabilityRuleStatus::needs_state_counter) {
                    result.status =
                        ComputerSendArmyStatus::passability_unavailable;
                    return result;
                }
                if (!outer.isPassable()) continue;
                if (!outer.neighbor.neighborBaseIndex.has_value()) {
                    // Native has an outgoing neighbor in this passable branch;
                    // a malformed/missing link cannot be interpreted as owner -1.
                    result.status =
                        ComputerSendArmyStatus::neighbor_state_unavailable;
                    return result;
                }
                const std::int32_t neighborIndex =
                    static_cast<std::int32_t>(*outer.neighbor.neighborBaseIndex);
                const auto* neighbor =
                    mapRuntime_.baseRuntime().base(neighborIndex);
                if (neighbor == nullptr || !neighbor->occupied()) {
                    result.status =
                        ComputerSendArmyStatus::neighbor_state_unavailable;
                    return result;
                }

                const std::int32_t neighborOwner = neighbor->ownerStateIndex;
                if (neighborOwner != -1) {
                    if (neighborOwner < 0 ||
                        neighborOwner >= static_cast<std::int32_t>(
                            game::kStateCount)) {
                        result.status =
                            ComputerSendArmyStatus::neighbor_state_unavailable;
                        return result;
                    }
                    const auto neighborHead =
                        mapRuntime_.stateDataRuntime().mainHeadBaseIndex(
                            neighborOwner);
                    if (!neighborHead.has_value()) {
                        result.status =
                            ComputerSendArmyStatus::neighbor_state_unavailable;
                        return result;
                    }
                    if (*neighborHead != *activeMainHead) continue;
                }

                const auto path = mapRuntime_.findBasePath(
                    static_cast<std::int32_t>(sourceIndex),
                    result.importantBaseIndex, stateIndex);
                if (path.status == game::NativeBasePathStatus::no_path) continue;
                if (path.status != game::NativeBasePathStatus::found ||
                    path.direction < 0) {
                    result.status =
                        ComputerSendArmyStatus::candidate_path_unavailable;
                    return result;
                }
                const auto troops = mapRuntime_.checkIsTroops(
                    static_cast<std::int32_t>(sourceIndex), stateIndex,
                    activeState, path.direction, 1);
                if (!troops) continue;

                // GetBasePath writes Game +0xA890 = distance(destination)+1.
                // Strictly smaller metric preserves earlier source/direction.
                if (path.pathLength < bestMetric) {
                    bestMetric = path.pathLength;
                    result.sourceBaseIndex =
                        static_cast<std::int32_t>(sourceIndex);
                    result.outerNeighborDirection = outerDirection;
                    result.pathDirection = path.direction;
                    result.pathMetric = path.pathLength;
                }
            }
        }

        if (result.sourceBaseIndex < 0) return result;

        const auto* selectedSource =
            mapRuntime_.baseRuntime().base(result.sourceBaseIndex);
        if (selectedSource == nullptr || !selectedSource->occupied()) {
            result.status = ComputerSendArmyStatus::source_state_unavailable;
            return result;
        }
        const auto sourceSoldiers =
            mapRuntime_.baseSoldierSlot(result.sourceBaseIndex, stateIndex);
        if (!sourceSoldiers.has_value()) {
            result.status = ComputerSendArmyStatus::source_garrison_unavailable;
            return result;
        }
        const std::int32_t available = *sourceSoldiers -
            (selectedSource->ownerStateIndex == stateIndex ? 1 : 0);
        result.randomBound =
            (available * (5 - result.difficultyIndex)) / 5;
        const auto randomLoss = gameLocalRandomValue(result.randomBound);
        if (!randomLoss.has_value()) {
            result.status = ComputerSendArmyStatus::game_random_unavailable;
            return result;
        }
        result.randomDrawConsumed = result.randomBound > 0;
        result.randomLoss = *randomLoss;
        result.dispatchedSoldiers = available - result.randomLoss;
        if (result.dispatchedSoldiers <= 0) {
            result.status = ComputerSendArmyStatus::invalid_amount;
            return result;
        }

        // Native repeats the selected direction reservation check after the
        // random draw. A reserved route therefore still consumes that draw.
        const auto reservation = mapRuntime_.isDirectionReserved(
            result.sourceBaseIndex, result.pathDirection, stateIndex);
        if (!reservation.has_value()) {
            result.status =
                ComputerSendArmyStatus::direction_reservation_unavailable;
            return result;
        }
        if (*reservation) return result;
        result.directionReservationWasClear = true;

        // Native ComputerSendArmy does not pre-debit BASE_DATA +0x8C. Stage the
        // row and garrison; commitArmyDispatch below performs the sole debit.
        game::MapRouteRuntime stagedMap = mapRuntime_;
        auto words = stagedMap.armyRecordRawWords(result.freeArmySlot);
        if (!words.has_value()) {
            result.status = ComputerSendArmyStatus::army_snapshot_unavailable;
            return result;
        }
        (*words)[0] = stateIndex;
        (*words)[1] = result.importantBaseIndex;
        (*words)[2] = result.dispatchedSoldiers;
        (*words)[3] = result.sourceBaseIndex;
        if (!stagedMap.restoreArmyRecordRawWords(result.freeArmySlot, *words) ||
            !stagedMap.setBaseSoldierSlot(
                result.sourceBaseIndex, stateIndex,
                *sourceSoldiers - result.dispatchedSoldiers)) {
            result.status = ComputerSendArmyStatus::source_garrison_unavailable;
            return result;
        }

        const auto route = stagedMap.issueRouteSegment(
            result.freeArmySlot, result.pathDirection);
        if (!route.has_value() || !static_cast<bool>(*route)) {
            result.status = ComputerSendArmyStatus::route_setup_failed;
            return result;
        }
        result.targetBaseIndex = route->nextBaseIndex;

        const auto chain = stagedMap.findChainDirection(
            result.sourceBaseIndex, result.targetBaseIndex);
        const std::int32_t chainIndex = chain.direction.has_value()
            ? static_cast<std::int32_t>(*chain.direction) : -1;
        if (!stagedMap.setArmyChainIndex(result.freeArmySlot, chainIndex)) {
            result.status = ComputerSendArmyStatus::chain_state_unavailable;
            return result;
        }
        const auto speedTimer =
            stagedMap.stateDataRuntime().processPassEffectCounter(
                stateIndex, 0u);
        if (!speedTimer.has_value()) {
            result.status = ComputerSendArmyStatus::speed_timer_unavailable;
            return result;
        }
        if (!stagedMap.updateArmySpeed(
                result.freeArmySlot, *speedTimer, true)) {
            result.status = ComputerSendArmyStatus::speed_update_failed;
            return result;
        }
        if (!scriptEventSnapshot_.has_value()) {
            result.status = ComputerSendArmyStatus::script_event_unavailable;
            return result;
        }
        const auto previousScriptSnapshot = scriptEventSnapshot_;
        if (!activeMainHead.has_value()) {
            scriptEventSnapshot_ = previousScriptSnapshot;
            result.status = ComputerSendArmyStatus::script_event_unavailable;
            return result;
        }
        script::ScriptEventCheckRequest eventRequest{};
        eventRequest.eventType = 2;
        eventRequest.descriptorSelector = 2;
        eventRequest.predicateValue = *activeMainHead;
        eventRequest.auxiliaryValue = stateIndex;
        result.routeEventCheck = runScriptEventCheck(eventRequest, eventHost);
        const bool eventCompleted =
            result.routeEventCheck->status ==
                script::ScriptEventCheckStatus::reserved_active ||
            result.routeEventCheck->status ==
                script::ScriptEventCheckStatus::queued ||
            result.routeEventCheck->status ==
                script::ScriptEventCheckStatus::not_found ||
            result.routeEventCheck->status ==
                script::ScriptEventCheckStatus::winner_present;
        if (!eventCompleted) {
            scriptEventSnapshot_ = previousScriptSnapshot;
            result.status = ComputerSendArmyStatus::script_event_failed;
            return result;
        }

        const auto dispatch =
            stagedMap.commitArmyDispatch(result.freeArmySlot);
        if (!dispatch.has_value() ||
            *dispatch != game::ArmyDispatchAccountingStatus::success) {
            scriptEventSnapshot_ = previousScriptSnapshot;
            result.status = ComputerSendArmyStatus::dispatch_commit_failed;
            return result;
        }

        mapRuntime_ = std::move(stagedMap);
        result.routeCommitted = true;
        result.status = ComputerSendArmyStatus::success;
        return result;
    }


    // Native ComputerRetreat(state): walk the owner's MakeBaseList entries in
    // order, apply one Random(200) gate per eligible source before inspecting
    // its +0x1C marker, then evacuate an attacked/overmatched source to the
    // strongest passable, unreserved same-owner/union neighbor. A successful
    // send leaves one soldier at the source and uses SetArmyMove's single
    // dispatch-pool debit. updateSortedArmyData has no portable projection yet;
    // that presentation refresh is surfaced explicitly in the result.
    [[nodiscard]] ComputerRetreatResult runNativeComputerRetreat(
        std::int32_t stateIndex,
        battle::NativeBattleSlice slice,
        const script::ScriptEventPredicateHost& eventHost) {
        using battle::battle_math_detail::wrapAdd;

        ComputerRetreatResult result{};
        result.stateIndex = stateIndex;
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(game::kStateCount)) {
            result.status = ComputerRetreatStatus::invalid_state_index;
            return result;
        }
        if (!state_.enteredStateMaskA7EC.has_value()) {
            result.status =
                ComputerRetreatStatus::entered_state_mask_unavailable;
            return result;
        }
        const std::uint32_t enteredBit =
            std::uint32_t{1} << static_cast<unsigned int>(stateIndex);
        if ((*state_.enteredStateMaskA7EC & enteredBit) == 0u) {
            result.status = ComputerRetreatStatus::state_not_entered;
            return result;
        }
        if (!state_.activeStateIndexA7E8.has_value()) {
            result.status = ComputerRetreatStatus::active_state_unavailable;
            return result;
        }
        if (*state_.activeStateIndexA7E8 == stateIndex) {
            result.status =
                ComputerRetreatStatus::active_state_is_computer_state;
            return result;
        }
        if (!state_.ruinStateFlagsA810.has_value()) {
            result.status = ComputerRetreatStatus::ruin_flags_unavailable;
            return result;
        }
        if ((*state_.ruinStateFlagsA810)[static_cast<std::size_t>(stateIndex)]) {
            result.status = ComputerRetreatStatus::state_ruined;
            return result;
        }
        if (!state_.difficultyIndexA7F0.has_value() ||
            *state_.difficultyIndexA7F0 < 0 ||
            *state_.difficultyIndexA7F0 > 4) {
            result.status = ComputerRetreatStatus::difficulty_unavailable;
            return result;
        }
        result.difficultyIndex = *state_.difficultyIndexA7F0;
        if (!mapRuntime_.hasNativeBaseDataSnapshot()) {
            result.status = ComputerRetreatStatus::base_snapshot_unavailable;
            return result;
        }
        if (!mapRuntime_.hasCompleteNativeArmyDataSnapshot()) {
            result.status = ComputerRetreatStatus::army_snapshot_unavailable;
            return result;
        }

        const auto generalId =
            mapRuntime_.stateDataRuntime().generalIndex(stateIndex);
        if (!generalId.has_value()) {
            result.status = ComputerRetreatStatus::general_id_unavailable;
            return result;
        }
        result.generalId = *generalId;
        if (result.generalId < 0 || result.generalId >= 12) {
            result.status = ComputerRetreatStatus::invalid_general_id;
            return result;
        }
        const auto activeTeam =
            mapRuntime_.stateDataRuntime().teamIndex(stateIndex);
        if (!activeTeam.has_value()) {
            result.status = ComputerRetreatStatus::team_index_unavailable;
            return result;
        }

        static constexpr std::array<std::int32_t, 12> kGeneralDataPlus10{{
            3, 2, 1, 4, 5, 6, 0, 3, 2, 1, 5, 0
        }};
        result.randomThreshold =
            kGeneralDataPlus10[static_cast<std::size_t>(result.generalId)];

        // MakeBaseList(state): exactly the BASE_DATA owner-equality walk,
        // ascending 0..99. This list is fixed for this invocation.
        for (std::size_t baseIndex = 0;
             baseIndex < game::kBaseCount;
             ++baseIndex) {
            const auto* base = mapRuntime_.baseRuntime().base(
                static_cast<std::int32_t>(baseIndex));
            if (base == nullptr) {
                result.status = ComputerRetreatStatus::source_state_unavailable;
                return result;
            }
            if (base->ownerStateIndex == stateIndex && base->occupied()) {
                result.ownedBaseCandidates[result.ownedBaseCandidateCount++] =
                    static_cast<std::int32_t>(baseIndex);
            }
        }

        for (std::size_t candidateIndex = 0;
             candidateIndex < result.ownedBaseCandidateCount;
             ++candidateIndex) {
            const std::int32_t sourceBaseIndex =
                result.ownedBaseCandidates[candidateIndex];

            // GetFreeArmy/GetArmy are reacquired for every source. A previous
            // successful retreat can therefore close the limit for later bases.
            std::optional<std::size_t> freeArmySlot{};
            std::int32_t inFlightArmyCount = 0;
            for (std::size_t slot = 0;
                 slot < game::kNativeArmyDataRecordCount;
                 ++slot) {
                const auto* army = mapRuntime_.armyRoute(slot);
                if (army == nullptr) {
                    result.status =
                        ComputerRetreatStatus::army_snapshot_unavailable;
                    return result;
                }
                if (army->ownerStateIndex == -1 &&
                    !freeArmySlot.has_value()) {
                    freeArmySlot = slot;
                }
                if (army->ownerStateIndex == stateIndex &&
                    army->movementProgress.rawValue() >= 0) {
                    ++inFlightArmyCount;
                }
            }
            result.finalInFlightArmyCount = inFlightArmyCount;
            if (!freeArmySlot.has_value() ||
                inFlightArmyCount > result.difficultyIndex) {
                // Both native admission failures occur before Random(200).
                continue;
            }

            // This draw intentionally precedes the source +0x1C attacker test.
            ++result.randomGateCount;
            const auto randomRoll = gameLocalRandomValue(200);
            if (!randomRoll.has_value()) {
                result.status = ComputerRetreatStatus::game_random_unavailable;
                return result;
            }
            if (result.randomDrawCount < result.randomRolls.size()) {
                result.randomRolls[result.randomDrawCount++] = *randomRoll;
            }
            if (*randomRoll >= result.randomThreshold) continue;

            const auto* source =
                mapRuntime_.baseRuntime().base(sourceBaseIndex);
            if (source == nullptr ||
                !source->battleAttackerStateIndex.has_value()) {
                result.status = ComputerRetreatStatus::source_state_unavailable;
                return result;
            }
            const std::int32_t attackerState =
                *source->battleAttackerStateIndex;
            if (attackerState == -1) continue;
            if (attackerState < 0 ||
                attackerState >= static_cast<std::int32_t>(game::kStateCount)) {
                result.status = ComputerRetreatStatus::source_state_unavailable;
                return result;
            }

            const auto sourceSoldiers =
                mapRuntime_.baseSoldierSlot(sourceBaseIndex, stateIndex);
            if (!sourceSoldiers.has_value()) {
                result.status = ComputerRetreatStatus::source_garrison_unavailable;
                return result;
            }
            if (*sourceSoldiers <= 1) continue;

            const auto sourcePower =
                getNativeBaseSolPow(sourceBaseIndex, stateIndex, slice);
            if (!sourcePower) {
                result.status = ComputerRetreatStatus::base_power_unavailable;
                result.basePowerStatus = sourcePower.status;
                return result;
            }
            const std::int32_t threatenedBalance =
                wrapAdd(sourcePower.value, *sourceSoldiers);
            if (threatenedBalance >= 0) continue;

            std::int32_t bestDirection = -1;
            std::int32_t bestDestination = -1;
            std::int32_t bestPower = 0;
            for (std::int32_t direction = 0;
                 direction < static_cast<std::int32_t>(
                     game::kMapDirectionSlotCount);
                 ++direction) {
                const auto passability =
                    mapRuntime_.evaluatePassabilityRule(
                        sourceBaseIndex, stateIndex, direction);
                if (passability.status ==
                        game::PassabilityRuleStatus::needs_state_counter ||
                    passability.status ==
                        game::PassabilityRuleStatus::invalid_base_index ||
                    passability.status ==
                        game::PassabilityRuleStatus::source_unoccupied ||
                    passability.status ==
                        game::PassabilityRuleStatus::invalid_direction ||
                    passability.status ==
                        game::PassabilityRuleStatus::invalid_owner_state) {
                    result.status =
                        ComputerRetreatStatus::passability_unavailable;
                    return result;
                }
                if (!passability.isPassable()) continue;
                if (!passability.neighbor.neighborBaseIndex.has_value()) {
                    result.status =
                        ComputerRetreatStatus::passability_unavailable;
                    return result;
                }

                const auto reserved = mapRuntime_.isDirectionReserved(
                    sourceBaseIndex, direction, stateIndex);
                if (!reserved.has_value()) {
                    result.status =
                        ComputerRetreatStatus::passability_unavailable;
                    return result;
                }
                if (*reserved) continue;

                const std::int32_t destinationBaseIndex =
                    static_cast<std::int32_t>(
                        *passability.neighbor.neighborBaseIndex);
                const auto* destination =
                    mapRuntime_.baseRuntime().base(destinationBaseIndex);
                if (destination == nullptr || !destination->occupied()) {
                    result.status =
                        ComputerRetreatStatus::source_state_unavailable;
                    return result;
                }

                if (destination->ownerStateIndex != stateIndex) {
                    const auto unionOwner =
                        game::base_soldier_power_detail::isNativeUnion(
                            mapRuntime_, destination->ownerStateIndex,
                            stateIndex);
                    if (!unionOwner.has_value()) {
                        result.status =
                            ComputerRetreatStatus::team_index_unavailable;
                        return result;
                    }
                    if (!*unionOwner) continue;
                }

                const auto destinationPower =
                    getNativeBaseSolPow(destinationBaseIndex, stateIndex, slice);
                if (!destinationPower) {
                    result.status =
                        ComputerRetreatStatus::destination_power_unavailable;
                    result.basePowerStatus = destinationPower.status;
                    return result;
                }
                if (destinationPower.value > bestPower) {
                    bestPower = destinationPower.value;
                    bestDirection = direction;
                    bestDestination = destinationBaseIndex;
                }
            }

            if (bestDirection < 0 || bestDestination < 0) continue;

            const auto dispatchPoolBefore =
                mapRuntime_.baseDispatchPool(sourceBaseIndex, stateIndex);
            const auto mainHead =
                mapRuntime_.stateDataRuntime().mainHeadBaseIndex(stateIndex);
            const auto speedTimer =
                mapRuntime_.stateDataRuntime().processPassEffectCounter(
                    stateIndex, 0u);
            if (!dispatchPoolBefore.has_value()) {
                result.status = ComputerRetreatStatus::source_state_unavailable;
                return result;
            }
            if (!mainHead.has_value() || !scriptEventSnapshot_.has_value()) {
                result.status = ComputerRetreatStatus::script_event_unavailable;
                return result;
            }
            if (!speedTimer.has_value()) {
                result.status = ComputerRetreatStatus::speed_timer_unavailable;
                return result;
            }

            const std::int32_t soldierAmount = *sourceSoldiers - 1;
            game::MapRouteRuntime stagedMap = mapRuntime_;
            auto armyWords = stagedMap.armyRecordRawWords(*freeArmySlot);
            if (!armyWords.has_value()) {
                result.status = ComputerRetreatStatus::army_snapshot_unavailable;
                return result;
            }
            (*armyWords)[0] = stateIndex;
            (*armyWords)[1] = -1;
            (*armyWords)[2] = soldierAmount;
            (*armyWords)[3] = sourceBaseIndex;
            if (!stagedMap.restoreArmyRecordRawWords(
                    *freeArmySlot, *armyWords) ||
                !stagedMap.setBaseSoldierSlot(
                    sourceBaseIndex, stateIndex, 1)) {
                result.status = ComputerRetreatStatus::source_garrison_unavailable;
                return result;
            }

            const auto route = stagedMap.issueRouteSegment(
                *freeArmySlot, bestDirection);
            if (!route.has_value() || !static_cast<bool>(*route)) {
                result.status = ComputerRetreatStatus::route_setup_failed;
                return result;
            }
            const auto chain = stagedMap.findChainDirection(
                sourceBaseIndex, route->nextBaseIndex);
            const std::int32_t chainIndex = chain.direction.has_value()
                ? static_cast<std::int32_t>(*chain.direction) : -1;
            if (!stagedMap.setArmyChainIndex(*freeArmySlot, chainIndex)) {
                result.status = ComputerRetreatStatus::chain_state_unavailable;
                return result;
            }
            if (!stagedMap.updateArmySpeed(
                    *freeArmySlot, *speedTimer, true)) {
                result.status = ComputerRetreatStatus::speed_update_failed;
                return result;
            }

            const auto previousScriptSnapshot = scriptEventSnapshot_;
            script::ScriptEventCheckRequest eventRequest{};
            eventRequest.eventType = 2;
            eventRequest.descriptorSelector = 2;
            eventRequest.predicateValue = *mainHead;
            eventRequest.auxiliaryValue = stateIndex;
            const auto eventResult = runScriptEventCheck(eventRequest, eventHost);
            const bool eventCompleted =
                eventResult.status ==
                    script::ScriptEventCheckStatus::reserved_active ||
                eventResult.status == script::ScriptEventCheckStatus::queued ||
                eventResult.status == script::ScriptEventCheckStatus::not_found ||
                eventResult.status == script::ScriptEventCheckStatus::winner_present;
            if (!eventCompleted) {
                scriptEventSnapshot_ = previousScriptSnapshot;
                result.status = ComputerRetreatStatus::script_event_failed;
                return result;
            }

            const auto committed =
                stagedMap.commitArmyDispatch(*freeArmySlot);
            if (!committed.has_value() ||
                *committed != game::ArmyDispatchAccountingStatus::success) {
                scriptEventSnapshot_ = previousScriptSnapshot;
                result.status = ComputerRetreatStatus::dispatch_commit_failed;
                return result;
            }

            ComputerRetreatSend& send = result.sends[result.sendCount++];
            send.armySlot = *freeArmySlot;
            send.sourceBaseIndex = sourceBaseIndex;
            send.destinationBaseIndex = route->nextBaseIndex;
            send.direction = bestDirection;
            send.sourceSoldiersBefore = *sourceSoldiers;
            send.sourcePower = sourcePower.value;
            send.destinationPower = bestPower;
            send.randomRoll = *randomRoll;
            send.randomThreshold = result.randomThreshold;
            send.soldierAmount = soldierAmount;
            send.dispatchPoolBefore = dispatchPoolBefore;
            send.dispatchPoolAfter =
                stagedMap.baseDispatchPool(sourceBaseIndex, stateIndex);
            send.eventCheck = eventResult;
            send.routeCommitted = true;
            send.sortedArmyRefreshPending = true;
            result.sortedArmyRefreshPending = true;

            mapRuntime_ = std::move(stagedMap);
        }

        result.finalInFlightArmyCount = 0;
        for (std::size_t slot = 0;
             slot < game::kNativeArmyDataRecordCount;
             ++slot) {
            const auto* army = mapRuntime_.armyRoute(slot);
            if (army == nullptr) {
                result.status = ComputerRetreatStatus::army_snapshot_unavailable;
                return result;
            }
            if (army->ownerStateIndex == stateIndex &&
                army->movementProgress.rawValue() >= 0) {
                ++result.finalInFlightArmyCount;
            }
        }
        result.status = ComputerRetreatStatus::success;
        return result;
    }


    // Automatic Free Map AI update. Native per-state order is the
    // A744-gated ComputerFunc prefix, Inroad, SendArmy, Retreat, then
    // ComputerUseItem(state, accumulator). The parameterless ComputerUseItem()
    // selection/cooldown pass follows the state loop only while A850 == -1.
    [[nodiscard]] ComputerArmyUpdateResult runNativeComputerArmyUpdate(
        bool scriptIsRunning,
        battle::NativeBattleSlice slice,
        const script::ScriptEventPredicateHost& eventHost,
        std::int32_t managerFramesPerSecond = 1) {
        ComputerArmyUpdateResult result{};

        if (scriptIsRunning) {
            result.status =
                ComputerArmyUpdateStatus::skipped_script_running;
            return result;
        }
        if (state_.dialogModeA87C.has_value() &&
            *state_.dialogModeA87C != 0) {
            result.status = ComputerArmyUpdateStatus::skipped_dialog;
            return result;
        }
        if (state_.dialogExceptionValue == game::kGameNetworkModeSelector) {
            result.status = ComputerArmyUpdateStatus::skipped_network_mode;
            return result;
        }
        if (!state_.enteredStateMaskA7EC.has_value()) {
            result.status =
                ComputerArmyUpdateStatus::entered_state_mask_unavailable;
            return result;
        }
        if (!state_.activeStateIndexA7E8.has_value() ||
            *state_.activeStateIndexA7E8 < 0 ||
            *state_.activeStateIndexA7E8 >=
                static_cast<std::int32_t>(game::kStateCount)) {
            result.status =
                ComputerArmyUpdateStatus::active_state_unavailable;
            return result;
        }
        if (!state_.ruinStateFlagsA810.has_value()) {
            result.status = ComputerArmyUpdateStatus::ruin_flags_unavailable;
            return result;
        }

        const std::int32_t activeState = *state_.activeStateIndexA7E8;
        const std::uint32_t enteredMask = *state_.enteredStateMaskA7EC;

        // Native updateComputer performs its parameterless item/cooldown pass
        // before entering the per-state ComputerFunc loop. A selected item can
        // therefore set +0x24 and affect that same update's Hold/category
        // lookup. A850 != -1 skips only this overload, not the state loop.
        if (state_.stateLoopGateA850.has_value()) {
            if (*state_.stateLoopGateA850 == -1) {
                result.itemSelectionPass =
                    runNativeComputerUseItemSelectionPass();
                result.itemUseDeferred =
                    !static_cast<bool>(*result.itemSelectionPass) ||
                    result.itemSelectionPass->itemApplicationPending;
            } else {
                result.noArgumentSelectionSkippedByWinner = true;
            }
        }
        for (std::size_t index = 0; index < game::kStateCount; ++index) {
            const std::uint32_t stateBit =
                std::uint32_t{1} << static_cast<unsigned int>(index);
            if ((enteredMask & stateBit) == 0u ||
                static_cast<std::int32_t>(index) == activeState ||
                (*state_.ruinStateFlagsA810)[index]) {
                continue;
            }

            ComputerArmyStateUpdateResult& stateResult = result.states[index];
            stateResult.stateIndex = static_cast<std::int32_t>(index);
            stateResult.eligible = true;

            stateResult.headAndBomb = runNativeComputerFuncHeadAndBomb(
                stateResult.stateIndex, slice, eventHost);
            if (!*stateResult.headAndBomb) {
                result.status = ComputerArmyUpdateStatus::head_bomb_failed;
                result.failedStateIndex = stateResult.stateIndex;
                return result;
            }

            stateResult.inroad = runNativeComputerInroad(
                stateResult.stateIndex, slice, eventHost);
            if (!*stateResult.inroad) {
                result.status = ComputerArmyUpdateStatus::inroad_failed;
                result.failedStateIndex = stateResult.stateIndex;
                return result;
            }

            stateResult.sendArmy = runNativeComputerSendArmy(
                stateResult.stateIndex, slice, eventHost);
            if (!*stateResult.sendArmy) {
                result.status = ComputerArmyUpdateStatus::send_army_failed;
                result.failedStateIndex = stateResult.stateIndex;
                return result;
            }

            stateResult.retreat = runNativeComputerRetreat(
                stateResult.stateIndex, slice, eventHost);
            if (!*stateResult.retreat) {
                result.status = ComputerArmyUpdateStatus::retreat_failed;
                result.failedStateIndex = stateResult.stateIndex;
                return result;
            }

            // This overload is called once per entered computer state. Its
            // Hold + combat-bonus branch is cadence-gated by Game +0xA690 and
            // the integer FPS projection at Manager +0x138.
            stateResult.holdPreselection =
                runNativeComputerUseItemHoldPreselection(
                    stateResult.stateIndex, managerFramesPerSecond);
            if (stateResult.holdPreselection->invocationCadencePassed) {
                // ComputerUseItem continues into categories 3/2/1 even when
                // Hold did not select anything. GetItemIndex itself observes
                // a prior +0x18 choice and leaves that earlier candidate intact.
                stateResult.combatBonus =
                    runNativeComputerUseItemCombatBonus(
                        stateResult.stateIndex,
                        stateResult.inroad->accumulatedAttackGarrison);

                // The second category-4 branch follows categories 3/2/1:
                // Random(100) < 5*GetArmy(state) when Hold's effect timer is 0.
                stateResult.holdArmyCountPreselection =
                    runNativeComputerUseItemHoldArmyCountPreselection(
                        stateResult.stateIndex);
                if (!*stateResult.holdArmyCountPreselection) {
                    result.status =
                        ComputerArmyUpdateStatus::computer_item_preselection_failed;
                    result.failedStateIndex = stateResult.stateIndex;
                    return result;
                }

                // Native order after the accelerated category-4 branch: category
                // 9/8 target selection, Shield, Bomb, then Teleporter.
                stateResult.targetItems =
                    runNativeComputerUseItemTargetPreselection(
                        stateResult.stateIndex, slice);
                if (!*stateResult.targetItems) {
                    result.status =
                        ComputerArmyUpdateStatus::computer_item_preselection_failed;
                    result.failedStateIndex = stateResult.stateIndex;
                    return result;
                }
                stateResult.teleporterSelection =
                    runNativeComputerUseItemTeleporterPreselection(
                        stateResult.stateIndex, slice);
            }

            ++result.updatedStateCount;
        }

        result.status = ComputerArmyUpdateStatus::success;
        return result;
    }

    // Native parameterless ComputerUseItem() selection pass:
    // decrement all four cooldowns, collect selected slots passing IsItemUse,
    // draw one state only for a non-empty candidate list, reset its cooldown,
    // publish Game +0xA888, and clear all four +0x18 overrides.
    //
    // ItemUsed::show/process13 and the category-6 Teleporter army transaction
    // are intentionally represented as pending outcomes, not executed here.
    [[nodiscard]] ComputerUseItemSelectionResult
    runNativeComputerUseItemSelectionPass() {
        ComputerUseItemSelectionResult result{};
        auto& stateData = mapRuntime_.stateDataRuntime();
        const auto inventory = stateData.copyItemInventorySnapshot();
        if (!inventory.has_value()) {
            result.status =
                ComputerUseItemSelectionStatus::inventory_unavailable;
            return result;
        }

        std::array<std::int32_t, game::kStateCount> selectedSlots{};
        std::array<std::int32_t, game::kStateCount> oldCooldowns{};
        std::array<std::int32_t, game::kStateCount> targetBases{};
        for (std::size_t index = 0; index < game::kStateCount; ++index) {
            const auto stateIndex = static_cast<std::int32_t>(index);
            const auto slot =
                stateData.nativeComputerItemSelectionSlotOverride(stateIndex);
            const auto cooldown = stateData.nativeComputerItemCooldown(stateIndex);
            if (!slot.has_value() || !cooldown.has_value()) {
                result.status =
                    ComputerUseItemSelectionStatus::state_data_unavailable;
                return result;
            }
            selectedSlots[index] = *slot;
            oldCooldowns[index] = *cooldown;
            targetBases[index] = -1;
            if (*slot == -1) continue;
            if (*slot < 0 ||
                *slot >= static_cast<std::int32_t>(
                    game::kItemInventorySlotCount)) {
                result.status =
                    ComputerUseItemSelectionStatus::invalid_selected_inventory_slot;
                return result;
            }
            const auto targetBase =
                stateData.nativeComputerItemTargetBaseIndex(stateIndex);
            if (!targetBase.has_value()) {
                result.status =
                    ComputerUseItemSelectionStatus::target_base_unavailable;
                return result;
            }
            targetBases[index] = *targetBase;
            const std::int32_t itemId =
                (*inventory)[index][static_cast<std::size_t>(*slot)];
            const auto availability = game::nativeIsItemUse(
                mapRuntime_, itemId, stateIndex, *targetBase,
                state_.activeStateIndexA7E8);
            if (availability.status == game::NativeIsItemUseStatus::available) {
                auto& candidate = result.candidates[result.candidateCount++];
                candidate.stateIndex = stateIndex;
                candidate.itemId = itemId;
                candidate.itemCategory = itemId % 10;
                candidate.inventorySlot = *slot;
                candidate.targetBaseIndex = *targetBase;
            } else if (availability.status !=
                       game::NativeIsItemUseStatus::unavailable) {
                result.status =
                    ComputerUseItemSelectionStatus::item_availability_unavailable;
                return result;
            }
        }

        std::int32_t selectedCandidateIndex = -1;
        if (result.candidateCount > 0) {
            if (!state_.difficultyIndexA7F0.has_value()) {
                result.status =
                    ComputerUseItemSelectionStatus::difficulty_unavailable;
                return result;
            }
            if (*state_.difficultyIndexA7F0 < 0 ||
                *state_.difficultyIndexA7F0 > 4) {
                result.status =
                    ComputerUseItemSelectionStatus::invalid_difficulty;
                return result;
            }
            if (!copyGameLocalRandomSnapshot().has_value()) {
                result.status =
                    ComputerUseItemSelectionStatus::game_random_unavailable;
                return result;
            }
            const auto randomIndex = gameLocalRandomValue(
                static_cast<std::int32_t>(result.candidateCount));
            if (!randomIndex.has_value()) {
                result.status =
                    ComputerUseItemSelectionStatus::game_random_unavailable;
                return result;
            }
            selectedCandidateIndex = *randomIndex;
            if (selectedCandidateIndex < 0 ||
                selectedCandidateIndex >=
                    static_cast<std::int32_t>(result.candidateCount)) {
                result.status =
                    ComputerUseItemSelectionStatus::game_random_unavailable;
                return result;
            }
            result.randomCandidateIndex = selectedCandidateIndex;
            result.randomDrawConsumed = true;
        }

        // All inputs are validated before writes. The native routine decrements
        // every state's cooldown even when there is no candidate.
        for (std::size_t index = 0; index < game::kStateCount; ++index) {
            result.cooldownAfter[index] =
                oldCooldowns[index] > 0 ? oldCooldowns[index] - 1 : 0;
        }
        if (selectedCandidateIndex >= 0) {
            const auto& selected = result.candidates[
                static_cast<std::size_t>(selectedCandidateIndex)];
            result.selectedStateIndex = selected.stateIndex;
            result.selectedItemId = selected.itemId;
            result.selectedItemCategory = selected.itemCategory;
            result.selectedInventorySlot = selected.inventorySlot;
            result.selectedTargetBaseIndex = selected.targetBaseIndex;
            result.selectedCooldown =
                4 * (4 - *state_.difficultyIndexA7F0);
            result.cooldownAfter[
                static_cast<std::size_t>(selected.stateIndex)] =
                    result.selectedCooldown;
            result.kind = selected.itemCategory == 6
                ? ComputerUseItemSelectionKind::teleporter_pending
                : ComputerUseItemSelectionKind::ordinary_item_pending;
            result.itemApplicationPending = true;
        }

        for (std::size_t index = 0; index < game::kStateCount; ++index) {
            const auto stateIndex = static_cast<std::int32_t>(index);
            if (!stateData.setNativeComputerItemCooldown(
                    stateIndex, result.cooldownAfter[index]) ||
                !stateData.setNativeComputerItemSelectionSlotOverride(
                    stateIndex, -1)) {
                result.status =
                    ComputerUseItemSelectionStatus::state_update_failed;
                return result;
            }
        }
        result.selectionOverridesCleared = true;
        if (selectedCandidateIndex >= 0) {
            state_.itemUseTargetBaseA888 = result.selectedTargetBaseIndex;
        }
        return result;
    }

    // Native ComputerUseItem(state,accumulator) category-4 Hold preselection.
    // The outer gate uses Game +0xA690 modulo
    // (int(Manager +0x138) * (5 - difficulty)); the manager FPS operand is
    // supplied by the concrete ManagerRuntimeHost, not inferred from SDL ticks.
    [[nodiscard]] ComputerUseItemHoldResult
    runNativeComputerUseItemHoldPreselection(
        std::int32_t stateIndex,
        std::int32_t managerFramesPerSecond) {
        ComputerUseItemHoldResult result{};
        result.stateIndex = stateIndex;
        result.managerFramesPerSecond = managerFramesPerSecond;

        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(game::kStateCount)) {
            result.status = ComputerUseItemHoldStatus::invalid_state_index;
            return result;
        }
        if (managerFramesPerSecond <= 0) {
            result.status = ComputerUseItemHoldStatus::manager_fps_unavailable;
            return result;
        }
        if (!state_.difficultyIndexA7F0.has_value()) {
            result.status = ComputerUseItemHoldStatus::difficulty_unavailable;
            return result;
        }
        result.difficultyIndex = *state_.difficultyIndexA7F0;
        if (result.difficultyIndex < 0 || result.difficultyIndex > 4) {
            result.status = ComputerUseItemHoldStatus::invalid_difficulty;
            return result;
        }

        result.gameUpdateCounter = state_.gameUpdateCounterA690;
        const std::int64_t cadenceDivisor =
            static_cast<std::int64_t>(managerFramesPerSecond) *
            (5 - result.difficultyIndex);
        if (cadenceDivisor <= 0 ||
            cadenceDivisor > std::numeric_limits<std::int32_t>::max()) {
            result.status = ComputerUseItemHoldStatus::manager_fps_unavailable;
            return result;
        }
        result.cadenceDivisor = static_cast<std::int32_t>(cadenceDivisor);
        result.cadenceRemainder = static_cast<std::int32_t>(
            static_cast<std::int64_t>(result.gameUpdateCounter) %
            cadenceDivisor);
        if (result.cadenceRemainder != 0) {
            result.decision =
                ComputerUseItemHoldDecision::skipped_by_native_cadence;
            return result;
        }
        result.invocationCadencePassed = true;

        // Native GetItemIndex(state,4) follows the outer cadence gate and
        // precedes the Game +0xA7F8 turn-count check.
        const auto holdItem = game::getNativeItemIndex(
            mapRuntime_, stateIndex, 4);
        result.itemLookupStatus = holdItem.status;
        if (!holdItem) {
            if (holdItem.status ==
                game::NativeGetItemIndexStatus::selected_slot_override_active) {
                result.decision =
                    ComputerUseItemHoldDecision::selection_override_active;
            } else if (holdItem.status ==
                       game::NativeGetItemIndexStatus::cooldown_active) {
                result.decision =
                    ComputerUseItemHoldDecision::cooldown_active;
            } else if (holdItem.status ==
                       game::NativeGetItemIndexStatus::item_not_found) {
                result.decision = ComputerUseItemHoldDecision::no_hold_item;
            } else {
                result.status =
                    ComputerUseItemHoldStatus::native_state_data_unavailable;
            }
            return result;
        }
        result.holdInventorySlot = holdItem.inventorySlot;

        if (!state_.turnCountA7F8.has_value()) {
            result.status = ComputerUseItemHoldStatus::turn_count_unavailable;
            return result;
        }
        result.turnCount = *state_.turnCountA7F8;
        if (result.turnCount <= 5) {
            result.decision =
                ComputerUseItemHoldDecision::skipped_turn_count_gate;
            return result;
        }
        if (!state_.enteredStateMaskA7EC.has_value()) {
            result.status =
                ComputerUseItemHoldStatus::entered_state_mask_unavailable;
            return result;
        }
        if (!state_.ruinStateFlagsA810.has_value()) {
            result.status = ComputerUseItemHoldStatus::ruin_flags_unavailable;
            return result;
        }
        if (!mapRuntime_.hasCompleteNativeArmyDataSnapshot()) {
            result.status = ComputerUseItemHoldStatus::army_snapshot_unavailable;
            return result;
        }

        const std::uint32_t enteredMask = *state_.enteredStateMaskA7EC;
        const auto& ruinedStates = *state_.ruinStateFlagsA810;
        auto& stateData = mapRuntime_.stateDataRuntime();

        // GetArmy(otherState) counts all 30 ARMY_DATA records with matching
        // owner and nonnegative +0x1C movement progress. The surrounding
        // STATE_DATA gates exclude unentered, ruined, allied and already-held
        // states before that count contributes to Random(difficulty).
        for (std::size_t index = 0; index < game::kStateCount; ++index) {
            const std::uint32_t stateBit =
                std::uint32_t{1} << static_cast<unsigned int>(index);
            const std::int32_t otherState = static_cast<std::int32_t>(index);
            if ((enteredMask & stateBit) == 0u ||
                otherState == stateIndex || ruinedStates[index]) {
                continue;
            }

            const auto allied = game::native_important_base_detail::isUnion(
                mapRuntime_, otherState, stateIndex);
            if (!allied.has_value()) {
                result.status = ComputerUseItemHoldStatus::team_index_unavailable;
                return result;
            }
            if (*allied) continue;

            const auto holdCounter =
                stateData.processPassEffectCounter(otherState, 4u);
            if (!holdCounter.has_value()) {
                result.status =
                    ComputerUseItemHoldStatus::hold_effect_counter_unavailable;
                return result;
            }
            result.holdCounters[index] = *holdCounter;
            if (*holdCounter != 0) continue;

            result.qualifyingStateMask |= stateBit;
            for (std::size_t armySlot = 0;
                 armySlot < game::kNativeArmyDataRecordCount; ++armySlot) {
                const game::ArmyRouteState* army =
                    mapRuntime_.armyRoute(armySlot);
                if (army == nullptr) {
                    result.status =
                        ComputerUseItemHoldStatus::army_snapshot_unavailable;
                    return result;
                }
                if (army->ownerStateIndex == otherState &&
                    army->movementProgress.rawValue() >= 0) {
                    ++result.inFlightArmyCounts[index];
                    ++result.qualifyingInFlightArmyCount;
                }
            }
        }

        // Native calls Random(difficulty) even when the accumulated army count
        // is zero. Common::Random(0) returns zero without advancing the MT state.
        const auto randomRoll = gameLocalRandomValue(result.difficultyIndex);
        if (!randomRoll.has_value()) {
            result.status = ComputerUseItemHoldStatus::game_random_unavailable;
            return result;
        }
        result.randomRoll = *randomRoll;
        result.randomDrawConsumed = result.difficultyIndex > 0;
        if (result.qualifyingInFlightArmyCount <= result.randomRoll) {
            result.decision =
                ComputerUseItemHoldDecision::random_threshold_rejected;
            return result;
        }

        if (!stateData.setNativeComputerItemSelectionSlotOverride(
                stateIndex, result.holdInventorySlot)) {
            result.status =
                ComputerUseItemHoldStatus::selected_slot_write_failed;
            return result;
        }
        result.slotOverrideWritten = true;
        result.decision = ComputerUseItemHoldDecision::selected;
        return result;
    }

    // Native ComputerUseItem(state,accumulator) category-3/2/1 combat-bonus
    // selection substep. This does not model the preceding category-4 Hold
    // branch, other item categories, or the parameterless item application.
    [[nodiscard]] ComputerUseItemCombatBonusResult
    runNativeComputerUseItemCombatBonus(
        std::int32_t stateIndex,
        std::int32_t accumulatedAttackGarrison) {
        using battle::battle_math_detail::wrapMultiply;
        using battle::battle_math_detail::wrapSubtract;

        ComputerUseItemCombatBonusResult result{};
        result.stateIndex = stateIndex;
        result.accumulatedAttackGarrison = accumulatedAttackGarrison;
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(game::kStateCount)) {
            result.status =
                ComputerUseItemCombatBonusStatus::invalid_state_index;
            return result;
        }
        if (!state_.difficultyIndexA7F0.has_value()) {
            result.status =
                ComputerUseItemCombatBonusStatus::difficulty_unavailable;
            return result;
        }
        result.difficultyIndex = *state_.difficultyIndexA7F0;
        if (result.difficultyIndex < 0 || result.difficultyIndex > 4) {
            result.status =
                ComputerUseItemCombatBonusStatus::invalid_difficulty;
            return result;
        }

        // Native checks category3, then2, then1. Each later available item
        // replaces the prior candidate, so category1 has final priority.
        static constexpr std::array<std::int32_t, 3> kItemCategories{{3, 2, 1}};
        for (std::size_t index = 0; index < kItemCategories.size(); ++index) {
            const std::int32_t category = kItemCategories[index];
            const auto timer =
                mapRuntime_.stateDataRuntime().processPassEffectCounter(
                    stateIndex, static_cast<std::size_t>(category));
            if (!timer.has_value()) {
                result.status =
                    ComputerUseItemCombatBonusStatus::effect_timer_unavailable;
                return result;
            }
            result.effectCounters[index] = *timer;
            if (*timer != 0) continue;

            const auto itemIndex = game::getNativeItemIndex(
                mapRuntime_, stateIndex, category);
            result.lastLookupStatus = itemIndex.status;
            if (itemIndex.status ==
                game::NativeGetItemIndexStatus::native_state_data_unavailable) {
                result.status =
                    ComputerUseItemCombatBonusStatus::native_state_data_unavailable;
                return result;
            }
            if (!itemIndex) continue;

            result.candidateAvailable = true;
            result.candidateItemCategory = category;
            result.candidateItemId = itemIndex.storedItemId;
            result.candidateInventorySlot = itemIndex.inventorySlot;
        }

        // No category candidate means native code returns before GetSoldier or
        // Random(100); the Game-local MT stream must remain untouched.
        if (!result.candidateAvailable) return result;

        const auto soldierTotal =
            mapRuntime_.nativeGetSoldierCount(stateIndex);
        if (!soldierTotal.has_value()) {
            result.status =
                ComputerUseItemCombatBonusStatus::soldier_total_unavailable;
            return result;
        }
        result.soldierTotal = *soldierTotal;
        if (result.soldierTotal == 0) {
            result.status =
                ComputerUseItemCombatBonusStatus::zero_soldier_total;
            return result;
        }

        const std::int32_t multiplier =
            40 + 4 * result.difficultyIndex;
        result.scaledNumerator = wrapMultiply(
            accumulatedAttackGarrison, multiplier);
        if (result.scaledNumerator == (-2147483647 - 1) &&
            result.soldierTotal == -1) {
            result.status =
                ComputerUseItemCombatBonusStatus::division_overflow;
            return result;
        }
        result.thresholdBeforeDeductions =
            result.scaledNumerator / result.soldierTotal;
        result.randomThreshold = result.thresholdBeforeDeductions;
        for (const std::int32_t timer : result.effectCounters) {
            if (timer > 0) {
                result.randomThreshold =
                    wrapSubtract(result.randomThreshold, 10);
            }
        }

        const auto randomRoll = gameLocalRandomValue(100);
        if (!randomRoll.has_value()) {
            result.status =
                ComputerUseItemCombatBonusStatus::game_random_unavailable;
            return result;
        }
        result.randomRoll = *randomRoll;
        result.randomDrawConsumed = true;
        if (result.randomThreshold <= result.randomRoll) return result;

        // Native repeats GetItemIndex with the selected raw item ID and stores
        // its return value (including -1) directly at STATE_DATA +0x18.
        const auto finalLookup = game::getNativeItemIndex(
            mapRuntime_, stateIndex, result.candidateItemId);
        result.finalLookupStatus = finalLookup.status;
        const std::int32_t selectedSlot = finalLookup
            ? finalLookup.inventorySlot : -1;
        if (!mapRuntime_.stateDataRuntime()
                 .setNativeComputerItemSelectionSlotOverride(
                     stateIndex, selectedSlot)) {
            result.status =
                ComputerUseItemCombatBonusStatus::selected_slot_write_failed;
            return result;
        }
        result.slotOverrideWritten = true;
        return result;
    }

    // Native accelerated category-4 Hold branch at ARMv7 0x1A82C:
    // when the Hold effect counter is zero, a remaining Hold item is selected
    // with probability min(100, 5*GetArmy(state)); GetArmy counts only rows
    // whose owner matches the state and whose movement progress is nonnegative.
    [[nodiscard]] ComputerUseItemHoldArmyCountResult
    runNativeComputerUseItemHoldArmyCountPreselection(
        std::int32_t stateIndex) {
        ComputerUseItemHoldArmyCountResult result{};
        result.stateIndex = stateIndex;
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(game::kStateCount)) {
            result.status =
                ComputerUseItemHoldArmyCountStatus::invalid_state_index;
            return result;
        }

        auto& stateData = mapRuntime_.stateDataRuntime();
        const auto holdCounter =
            stateData.processPassEffectCounter(stateIndex, 4u);
        if (!holdCounter.has_value()) {
            result.status =
                ComputerUseItemHoldArmyCountStatus::effect_timer_unavailable;
            return result;
        }
        result.holdEffectCounter = *holdCounter;
        if (*holdCounter != 0) {
            result.decision =
                ComputerUseItemHoldArmyCountDecision::effect_active;
            return result;
        }

        const auto item = game::getNativeItemIndex(
            mapRuntime_, stateIndex, 4);
        result.itemLookupStatus = item.status;
        if (!item) {
            if (item.status ==
                game::NativeGetItemIndexStatus::selected_slot_override_active) {
                result.decision =
                    ComputerUseItemHoldArmyCountDecision::selection_override_active;
            } else if (item.status ==
                game::NativeGetItemIndexStatus::cooldown_active) {
                result.decision =
                    ComputerUseItemHoldArmyCountDecision::cooldown_active;
            } else if (item.status ==
                game::NativeGetItemIndexStatus::item_not_found) {
                result.decision =
                    ComputerUseItemHoldArmyCountDecision::no_hold_item;
            } else {
                result.status =
                    ComputerUseItemHoldArmyCountStatus::state_data_unavailable;
            }
            return result;
        }
        result.itemId = item.storedItemId;
        result.inventorySlot = item.inventorySlot;

        // Native GetArmy is a full 30-row scan. Require the exact backing
        // table before consuming its preceding Random(100) draw.
        if (!mapRuntime_.hasCompleteNativeArmyDataSnapshot()) {
            result.status =
                ComputerUseItemHoldArmyCountStatus::army_snapshot_unavailable;
            return result;
        }
        for (std::size_t armySlot = 0;
             armySlot < game::kNativeArmyDataRecordCount;
             ++armySlot) {
            const game::ArmyRouteState* army =
                mapRuntime_.armyRoute(armySlot);
            if (army == nullptr) {
                result.status =
                    ComputerUseItemHoldArmyCountStatus::army_snapshot_unavailable;
                return result;
            }
            if (army->ownerStateIndex == stateIndex &&
                army->movementProgress.rawValue() >= 0) {
                ++result.armyCount;
            }
        }

        const auto roll = gameLocalRandomValue(100);
        if (!roll.has_value()) {
            result.status =
                ComputerUseItemHoldArmyCountStatus::game_random_unavailable;
            return result;
        }
        result.randomRoll = *roll;
        result.randomDrawConsumed = true;
        result.randomThreshold = result.armyCount * 5;
        if (*roll >= result.randomThreshold) {
            result.decision =
                ComputerUseItemHoldArmyCountDecision::random_threshold_rejected;
            return result;
        }

        // Match the native second GetItemIndex call and its raw +0x18 store.
        const auto finalItem = game::getNativeItemIndex(
            mapRuntime_, stateIndex, result.itemId);
        result.finalLookupStatus = finalItem.status;
        const std::int32_t selectedSlot = finalItem
            ? finalItem.inventorySlot : -1;
        if (!stateData.setNativeComputerItemSelectionSlotOverride(
                stateIndex, selectedSlot)) {
            result.status =
                ComputerUseItemHoldArmyCountStatus::selected_slot_write_failed;
            return result;
        }
        result.selectedSlotWritten = true;
        result.decision = ComputerUseItemHoldArmyCountDecision::selected;
        return result;
    }

    // Native ComputerUseItem(state,accumulator) target-bearing branches
    // preceding category 6: category 9 then 8 (Field-HQ/Draft target scoring),
    // category 5 (incoming-army Shield), and category 7 (Bomb target scoring).
    // All candidate lists preserve MakeBaseList's ascending BASE_DATA order.
    [[nodiscard]] ComputerUseItemTargetSelectionPassResult
    runNativeComputerUseItemTargetPreselection(
        std::int32_t stateIndex,
        battle::NativeBattleSlice slice) {
        using battle::battle_math_detail::wrapAdd;
        using battle::battle_math_detail::wrapMultiply;
        using battle::battle_math_detail::wrapSubtract;

        ComputerUseItemTargetSelectionPassResult result{};
        result.stateIndex = stateIndex;
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(game::kStateCount)) {
            result.status =
                ComputerUseItemTargetSelectionStatus::invalid_state_index;
            return result;
        }

        auto& stateData = mapRuntime_.stateDataRuntime();
        const auto requesterTeam = stateData.teamIndex(stateIndex);
        if (!requesterTeam.has_value()) {
            result.status =
                ComputerUseItemTargetSelectionStatus::team_data_unavailable;
            return result;
        }

        std::array<std::int32_t, game::kBaseCount> ownedBases{};
        std::size_t ownedBaseCount = 0;
        for (std::size_t index = 0; index < game::kBaseCount; ++index) {
            const auto baseIndex = static_cast<std::int32_t>(index);
            const game::BaseRuntimeRecord* base =
                mapRuntime_.baseRuntime().base(baseIndex);
            if (base == nullptr) {
                result.status =
                    ComputerUseItemTargetSelectionStatus::base_data_unavailable;
                return result;
            }
            if (base->ownerStateIndex == stateIndex) {
                ownedBases[ownedBaseCount++] = baseIndex;
            }
        }

        const auto baseTypes =
            game::base_soldier_power_detail::copyBaseTypeOwnerRecords(
                mapRuntime_);
        if (!baseTypes.has_value()) {
            result.status =
                ComputerUseItemTargetSelectionStatus::base_data_unavailable;
            return result;
        }

        const auto solPower = [&](
            std::int32_t soldiers,
            std::int32_t powerState) -> std::optional<std::int32_t> {
            return battle::getSolPowForState(
                slice, soldiers, powerState, *baseTypes);
        };
        const auto basePower = [&](
            std::int32_t baseIndex,
            std::int32_t ownerState) -> std::optional<std::int32_t> {
            const game::NativeBaseSolPowResult power =
                getNativeBaseSolPow(baseIndex, ownerState, slice);
            if (!power) return std::nullopt;
            return power.value;
        };
        const auto passableNeighbor = [&](
            std::int32_t baseIndex,
            std::int32_t direction,
            bool& missingInput) -> std::optional<std::int32_t> {
            const game::PassabilityRuleResult passability =
                mapRuntime_.evaluatePassabilityRule(
                    baseIndex, stateIndex, direction);
            // Rule 0 requires a linked occupied row. Rule 1 is the native
            // STATE_DATA counter gate and may pass independently of lookup.
            if (passability.status ==
                game::PassabilityRuleStatus::needs_state_counter) {
                missingInput = true;
                return std::nullopt;
            }
            if (passability.status ==
                    game::PassabilityRuleStatus::invalid_base_index ||
                passability.status ==
                    game::PassabilityRuleStatus::invalid_direction ||
                passability.status ==
                    game::PassabilityRuleStatus::invalid_owner_state) {
                missingInput = true;
                return std::nullopt;
            }
            if (!passability.isPassable()) return std::nullopt;
            // The caller subsequently reads BASE_DATA's neighbor word even
            // for rule 1. If that selected edge has no valid occupied row,
            // keep the target unavailable instead of fabricating its index.
            if (!passability.neighbor.neighborBaseIndex.has_value()) {
                missingInput = true;
                return std::nullopt;
            }
            return static_cast<std::int32_t>(
                *passability.neighbor.neighborBaseIndex);
        };
        // Branch 0: request category 9, then category 8. Category 8 replaces
        // category 9 when both exist, matching the native stack overwrite.
        ComputerUseItemTargetBranchResult& fieldHqDraft = result.branches[0];
        fieldHqDraft.category = -1;
        const auto category9 = game::getNativeItemIndex(
            mapRuntime_, stateIndex, 9);
        if (category9.status ==
                game::NativeGetItemIndexStatus::native_state_data_unavailable ||
            category9.status ==
                game::NativeGetItemIndexStatus::invalid_state_index) {
            result.status =
                ComputerUseItemTargetSelectionStatus::state_data_unavailable;
            return result;
        }
        bool hasCategory9 = static_cast<bool>(category9);
        if (hasCategory9) {
            fieldHqDraft.category = 9;
            fieldHqDraft.itemId = category9.storedItemId;
            fieldHqDraft.inventorySlot = category9.inventorySlot;
        } else if (category9.status ==
                       game::NativeGetItemIndexStatus::selected_slot_override_active) {
            fieldHqDraft.decision =
                ComputerUseItemTargetBranchDecision::blocked_by_prior_selection;
        } else if (category9.status ==
                       game::NativeGetItemIndexStatus::cooldown_active) {
            fieldHqDraft.decision =
                ComputerUseItemTargetBranchDecision::cooldown_active;
        }

        const auto category8 = game::getNativeItemIndex(
            mapRuntime_, stateIndex, 8);
        if (category8.status ==
                game::NativeGetItemIndexStatus::native_state_data_unavailable ||
            category8.status ==
                game::NativeGetItemIndexStatus::invalid_state_index) {
            result.status =
                ComputerUseItemTargetSelectionStatus::state_data_unavailable;
            return result;
        }
        if (category8) {
            fieldHqDraft.category = 8;
            fieldHqDraft.itemId = category8.storedItemId;
            fieldHqDraft.inventorySlot = category8.inventorySlot;
        }
        const bool hasFieldHqDraft = hasCategory9 || static_cast<bool>(category8);
        if (hasFieldHqDraft) {
            if (ownedBaseCount == 0) {
                fieldHqDraft.decision =
                    ComputerUseItemTargetBranchDecision::no_owned_bases;
            } else {
                fieldHqDraft.candidateBaseCount = ownedBaseCount;
                std::int32_t bestScore = 0;
                std::int32_t bestBase = -1;
                for (std::size_t position = 0;
                     position < ownedBaseCount; ++position) {
                    const std::int32_t candidateBase = ownedBases[position];
                    std::int32_t adjacentThreatPower = 0;
                    for (std::int32_t direction = 0;
                         direction < static_cast<std::int32_t>(
                             game::kMapDirectionSlotCount);
                         ++direction) {
                        bool missingInput = false;
                        const auto neighbor = passableNeighbor(
                            candidateBase, direction, missingInput);
                        if (missingInput) {
                            result.status =
                                ComputerUseItemTargetSelectionStatus::passability_unavailable;
                            return result;
                        }
                        if (!neighbor.has_value()) continue;
                        ++fieldHqDraft.passableEdgeCount;
                        const game::BaseRuntimeRecord* neighborBase =
                            mapRuntime_.baseRuntime().base(*neighbor);
                        if (neighborBase == nullptr) {
                            result.status =
                                ComputerUseItemTargetSelectionStatus::base_data_unavailable;
                            return result;
                        }
                        // Native category-9/8 scoring ignores neutral and
                        // allied neighbors; only a non-neutral hostile owner
                        // contributes GetBaseSolPow(neighbor,owner).
                        if (neighborBase->ownerStateIndex == -1) continue;
                        const auto ownerTeam = stateData.teamIndex(
                            neighborBase->ownerStateIndex);
                        if (!ownerTeam.has_value()) {
                            result.status =
                                ComputerUseItemTargetSelectionStatus::team_data_unavailable;
                            return result;
                        }
                        if (*ownerTeam == *requesterTeam) continue;
                        const auto neighborPower = basePower(
                            *neighbor, neighborBase->ownerStateIndex);
                        if (!neighborPower.has_value()) {
                            result.status =
                                ComputerUseItemTargetSelectionStatus::battle_power_unavailable;
                            return result;
                        }
                        adjacentThreatPower =
                            wrapAdd(adjacentThreatPower, *neighborPower);
                    }

                    const auto garrison = mapRuntime_.baseRuntime().soldierSlot(
                        candidateBase, stateIndex);
                    if (!garrison.has_value()) {
                        result.status =
                            ComputerUseItemTargetSelectionStatus::soldier_data_unavailable;
                        return result;
                    }
                    const auto ownPower = solPower(*garrison, stateIndex);
                    if (!ownPower.has_value()) {
                        result.status =
                            ComputerUseItemTargetSelectionStatus::battle_power_unavailable;
                        return result;
                    }
                    const std::int32_t score =
                        wrapSubtract(adjacentThreatPower, *ownPower);
                    if (score > bestScore) {
                        bestScore = score;
                        bestBase = candidateBase;
                    }
                }
                fieldHqDraft.score = bestScore;
                fieldHqDraft.supportingPower = bestScore;
                if (bestBase < 0) {
                    fieldHqDraft.decision =
                        ComputerUseItemTargetBranchDecision::no_target;
                } else {
                    const auto roll = gameLocalRandomValue(100);
                    if (!roll.has_value()) {
                        result.status =
                            ComputerUseItemTargetSelectionStatus::game_random_unavailable;
                        return result;
                    }
                    fieldHqDraft.randomRoll = *roll;
                    fieldHqDraft.randomLimit = bestScore;
                    fieldHqDraft.randomDrawConsumed = true;
                    if (*roll >= bestScore) {
                        fieldHqDraft.decision =
                            ComputerUseItemTargetBranchDecision::probability_rejected;
                    } else {
                        // Native category-9/8 writes the selected owned
                        // MakeBaseList row itself to STATE_DATA +0x1C.
                        const std::int32_t targetBase = bestBase;
                        const auto availability = game::nativeIsItemUse(
                            mapRuntime_, fieldHqDraft.itemId, stateIndex,
                            targetBase, state_.activeStateIndexA7E8);
                        if (availability.status ==
                            game::NativeIsItemUseStatus::unavailable) {
                            fieldHqDraft.decision =
                                ComputerUseItemTargetBranchDecision::item_not_usable;
                        } else if (!availability) {
                            result.status =
                                ComputerUseItemTargetSelectionStatus::state_data_unavailable;
                            return result;
                        } else {
                            const auto finalItem = game::getNativeItemIndex(
                                mapRuntime_, stateIndex, fieldHqDraft.itemId);
                            const std::int32_t selectedSlot = finalItem
                                ? finalItem.inventorySlot : -1;
                            if (!stateData.setNativeComputerItemSelectionSlotOverride(
                                    stateIndex, selectedSlot) ||
                                !stateData.setNativeComputerItemTargetBaseIndex(
                                    stateIndex, targetBase)) {
                                result.status =
                                    ComputerUseItemTargetSelectionStatus::state_update_failed;
                                return result;
                            }
                            fieldHqDraft.candidateBaseIndex = bestBase;
                            fieldHqDraft.targetBaseIndex = targetBase;
                            fieldHqDraft.selectedSlotWritten = true;
                            fieldHqDraft.targetWritten = true;
                            fieldHqDraft.decision =
                                ComputerUseItemTargetBranchDecision::selected;
                        }
                    }
                }
            }
        } else if (fieldHqDraft.decision ==
                       ComputerUseItemTargetBranchDecision::not_checked) {
            fieldHqDraft.decision =
                ComputerUseItemTargetBranchDecision::no_item;
        }

        // Branch 1: Shield. Score the incoming hostile, moving ARMY_DATA
        // targeting each owned base against that base's selected-state power.
        ComputerUseItemTargetBranchResult& shield = result.branches[1];
        shield.category = 5;
        const auto shieldItem = game::getNativeItemIndex(
            mapRuntime_, stateIndex, 5);
        if (shieldItem.status ==
                game::NativeGetItemIndexStatus::native_state_data_unavailable ||
            shieldItem.status ==
                game::NativeGetItemIndexStatus::invalid_state_index) {
            result.status =
                ComputerUseItemTargetSelectionStatus::state_data_unavailable;
            return result;
        }
        if (shieldItem) {
            shield.itemId = shieldItem.storedItemId;
            shield.inventorySlot = shieldItem.inventorySlot;
            if (ownedBaseCount == 0) {
                shield.decision =
                    ComputerUseItemTargetBranchDecision::no_owned_bases;
            } else if (!mapRuntime_.hasCompleteNativeArmyDataSnapshot()) {
                result.status =
                    ComputerUseItemTargetSelectionStatus::army_data_unavailable;
                return result;
            } else {
                shield.candidateBaseCount = ownedBaseCount;
                std::int32_t bestScore = 0;
                std::int32_t bestBase = -1;
                for (std::size_t position = 0;
                     position < ownedBaseCount; ++position) {
                    const std::int32_t candidateBase = ownedBases[position];
                    std::int32_t hostileArmyPower = 0;
                    for (std::size_t armySlot = 0;
                         armySlot < game::kNativeArmyDataRecordCount;
                         ++armySlot) {
                        const game::ArmyRouteState* army =
                            mapRuntime_.armyRoute(armySlot);
                        if (army == nullptr) {
                            result.status =
                                ComputerUseItemTargetSelectionStatus::army_data_unavailable;
                            return result;
                        }
                        if (army->ownerStateIndex < 0 ||
                            army->movementProgress.rawValue() < 0 ||
                            army->ownerStateIndex == stateIndex ||
                            army->nextBaseIndex != candidateBase) {
                            continue;
                        }
                        const auto allied =
                            game::native_important_base_detail::isUnion(
                                mapRuntime_, army->ownerStateIndex, stateIndex);
                        if (!allied.has_value()) {
                            result.status =
                                ComputerUseItemTargetSelectionStatus::team_data_unavailable;
                            return result;
                        }
                        if (*allied) continue;
                        const auto armyPower = solPower(
                            army->soldierCount, army->ownerStateIndex);
                        if (!armyPower.has_value()) {
                            result.status =
                                ComputerUseItemTargetSelectionStatus::battle_power_unavailable;
                            return result;
                        }
                        hostileArmyPower = wrapAdd(
                            hostileArmyPower, *armyPower);
                    }
                    const auto garrison =
                        mapRuntime_.baseRuntime().soldierSlot(
                            candidateBase, stateIndex);
                    if (!garrison.has_value()) {
                        result.status =
                            ComputerUseItemTargetSelectionStatus::soldier_data_unavailable;
                        return result;
                    }
                    const auto ownPower = solPower(*garrison, stateIndex);
                    if (!ownPower.has_value()) {
                        result.status =
                            ComputerUseItemTargetSelectionStatus::battle_power_unavailable;
                        return result;
                    }
                    const std::int32_t score =
                        wrapSubtract(hostileArmyPower, *ownPower);
                    if (score > bestScore) {
                        bestScore = score;
                        bestBase = candidateBase;
                        shield.supportingPower = hostileArmyPower;
                        shield.defendingPower = *ownPower;
                    }
                }
                shield.score = bestScore;
                if (bestBase < 0) {
                    shield.decision =
                        ComputerUseItemTargetBranchDecision::no_target;
                } else {
                    const auto roll = gameLocalRandomValue(100);
                    if (!roll.has_value()) {
                        result.status =
                            ComputerUseItemTargetSelectionStatus::game_random_unavailable;
                        return result;
                    }
                    shield.randomRoll = *roll;
                    shield.randomLimit = bestScore;
                    shield.randomDrawConsumed = true;
                    if (*roll >= bestScore) {
                        shield.decision =
                            ComputerUseItemTargetBranchDecision::probability_rejected;
                    } else if (!stateData.setNativeComputerItemSelectionSlotOverride(
                                   stateIndex, shieldItem.inventorySlot) ||
                               !stateData.setNativeComputerItemTargetBaseIndex(
                                   stateIndex, bestBase)) {
                        result.status =
                            ComputerUseItemTargetSelectionStatus::state_update_failed;
                        return result;
                    } else {
                        shield.candidateBaseIndex = bestBase;
                        shield.targetBaseIndex = bestBase;
                        shield.selectedSlotWritten = true;
                        shield.targetWritten = true;
                        shield.decision =
                            ComputerUseItemTargetBranchDecision::selected;
                    }
                }
            }
        } else if (shieldItem.status ==
                       game::NativeGetItemIndexStatus::selected_slot_override_active) {
            shield.decision =
                ComputerUseItemTargetBranchDecision::blocked_by_prior_selection;
        } else if (shieldItem.status ==
                       game::NativeGetItemIndexStatus::cooldown_active) {
            shield.decision =
                ComputerUseItemTargetBranchDecision::cooldown_active;
        } else {
            shield.decision = ComputerUseItemTargetBranchDecision::no_item;
        }

        // Branch 2: Bomb. The native +0x2C accumulator is shared across
        // every MakeBaseList row. A stronger hostile/neutral neighbor records
        // its source row + direction; a still-stronger own GetSolPow value
        // replaces that candidate and uses direction 3 as the native fallback.
        ComputerUseItemTargetBranchResult& bomb = result.branches[2];
        bomb.category = 7;
        const auto bombItem = game::getNativeItemIndex(
            mapRuntime_, stateIndex, 7);
        if (bombItem.status ==
                game::NativeGetItemIndexStatus::native_state_data_unavailable ||
            bombItem.status ==
                game::NativeGetItemIndexStatus::invalid_state_index) {
            result.status =
                ComputerUseItemTargetSelectionStatus::state_data_unavailable;
            return result;
        }
        if (bombItem) {
            bomb.itemId = bombItem.storedItemId;
            bomb.inventorySlot = bombItem.inventorySlot;
            if (ownedBaseCount == 0) {
                bomb.decision =
                    ComputerUseItemTargetBranchDecision::no_owned_bases;
            } else {
                bomb.candidateBaseCount = ownedBaseCount;
                if (!state_.difficultyIndexA7F0.has_value() ||
                    *state_.difficultyIndexA7F0 < 0 ||
                    *state_.difficultyIndexA7F0 > 4) {
                    result.status =
                        ComputerUseItemTargetSelectionStatus::state_data_unavailable;
                    return result;
                }
                std::int32_t strongestPower = 0;
                std::int32_t selectedDirection = -1;
                std::int32_t selectedBase = -1;
                for (std::size_t position = 0;
                     position < ownedBaseCount; ++position) {
                    const std::int32_t candidateBase = ownedBases[position];
                    for (std::int32_t direction = 0;
                         direction < static_cast<std::int32_t>(
                             game::kMapDirectionSlotCount);
                         ++direction) {
                        bool missingInput = false;
                        const auto neighbor = passableNeighbor(
                            candidateBase, direction, missingInput);
                        if (missingInput) {
                            result.status =
                                ComputerUseItemTargetSelectionStatus::passability_unavailable;
                            return result;
                        }
                        if (!neighbor.has_value()) continue;
                        ++bomb.passableEdgeCount;
                        const game::BaseRuntimeRecord* neighborBase =
                            mapRuntime_.baseRuntime().base(*neighbor);
                        if (neighborBase == nullptr) {
                            result.status =
                                ComputerUseItemTargetSelectionStatus::base_data_unavailable;
                            return result;
                        }

                        std::optional<std::int32_t> neighborPower;
                        if (neighborBase->ownerStateIndex == -1) {
                            neighborPower = mapRuntime_.baseRuntime().soldierSlot(
                                *neighbor, 4);
                        } else {
                            const auto ownerTeam = stateData.teamIndex(
                                neighborBase->ownerStateIndex);
                            if (!ownerTeam.has_value()) {
                                result.status =
                                    ComputerUseItemTargetSelectionStatus::team_data_unavailable;
                                return result;
                            }
                            if (*ownerTeam != *requesterTeam) {
                                neighborPower = basePower(
                                    *neighbor, neighborBase->ownerStateIndex);
                            }
                        }
                        if (neighborBase->ownerStateIndex == -1 ||
                            neighborPower.has_value()) {
                            if (!neighborPower.has_value()) {
                                result.status =
                                    ComputerUseItemTargetSelectionStatus::battle_power_unavailable;
                                return result;
                            }
                            if (*neighborPower > strongestPower) {
                                strongestPower = *neighborPower;
                                selectedDirection = direction;
                                selectedBase = candidateBase;
                            }
                        }
                    }

                    const auto garrison = mapRuntime_.baseRuntime().soldierSlot(
                        candidateBase, stateIndex);
                    if (!garrison.has_value()) {
                        result.status =
                            ComputerUseItemTargetSelectionStatus::soldier_data_unavailable;
                        return result;
                    }
                    // Native compares the candidate's raw selected-state
                    // GetSolPow against the same global max accumulator; it
                    // does not subtract own power from neighbor power.
                    const auto ownPower = solPower(*garrison, stateIndex);
                    if (!ownPower.has_value()) {
                        result.status =
                            ComputerUseItemTargetSelectionStatus::battle_power_unavailable;
                        return result;
                    }
                    if (*ownPower > strongestPower) {
                        strongestPower = *ownPower;
                        selectedBase = candidateBase;
                        selectedDirection = 3;
                    }
                }

                bomb.score = strongestPower;
                bomb.supportingPower = strongestPower;
                bomb.direction = selectedDirection;
                bomb.candidateBaseIndex = selectedBase;
                if (selectedBase < 0 || selectedDirection < 0) {
                    bomb.decision =
                        ComputerUseItemTargetBranchDecision::no_target;
                } else {
                    const std::int32_t randomLimit =
                        wrapSubtract(strongestPower,
                            wrapMultiply(3, *state_.difficultyIndexA7F0));
                    bomb.randomLimit = randomLimit;
                    const auto roll = gameLocalRandomValue(30);
                    if (!roll.has_value()) {
                        result.status =
                            ComputerUseItemTargetSelectionStatus::game_random_unavailable;
                        return result;
                    }
                    bomb.randomRoll = *roll;
                    bomb.randomDrawConsumed = true;
                    if (*roll >= randomLimit) {
                        bomb.decision =
                            ComputerUseItemTargetBranchDecision::probability_rejected;
                    } else {
                        const auto target = mapRuntime_.lookupNeighbor(
                            selectedBase, selectedDirection);
                        if (!target || !target.neighborBaseIndex.has_value()) {
                            bomb.decision =
                                ComputerUseItemTargetBranchDecision::no_target;
                        } else {
                            const std::int32_t targetBase =
                                static_cast<std::int32_t>(*target.neighborBaseIndex);
                            const auto availability = game::nativeIsItemUse(
                                mapRuntime_, bombItem.storedItemId, stateIndex,
                                targetBase, state_.activeStateIndexA7E8);
                            if (availability.status ==
                                game::NativeIsItemUseStatus::unavailable) {
                                bomb.decision =
                                    ComputerUseItemTargetBranchDecision::item_not_usable;
                            } else if (!availability) {
                                result.status =
                                    ComputerUseItemTargetSelectionStatus::state_data_unavailable;
                                return result;
                            } else {
                                const auto finalItem = game::getNativeItemIndex(
                                    mapRuntime_, stateIndex, 7);
                                const std::int32_t selectedSlot = finalItem
                                    ? finalItem.inventorySlot : -1;
                                if (!stateData.setNativeComputerItemSelectionSlotOverride(
                                        stateIndex, selectedSlot) ||
                                    !stateData.setNativeComputerItemTargetBaseIndex(
                                        stateIndex, targetBase)) {
                                    result.status =
                                        ComputerUseItemTargetSelectionStatus::state_update_failed;
                                    return result;
                                }
                                bomb.targetBaseIndex = targetBase;
                                bomb.selectedSlotWritten = true;
                                bomb.targetWritten = true;
                                bomb.decision =
                                    ComputerUseItemTargetBranchDecision::selected;
                            }
                        }
                    }
                }
            }
        } else if (bombItem.status ==
                       game::NativeGetItemIndexStatus::selected_slot_override_active) {
            bomb.decision =
                ComputerUseItemTargetBranchDecision::blocked_by_prior_selection;
        } else if (bombItem.status ==
                       game::NativeGetItemIndexStatus::cooldown_active) {
            bomb.decision =
                ComputerUseItemTargetBranchDecision::cooldown_active;
        } else {
            bomb.decision = ComputerUseItemTargetBranchDecision::no_item;
        }

        return result;
    }

    // Category-6 portion of ComputerUseItem(state,accumulator). Native
    // MakeBaseList order is the ascending BASE_DATA row order for this state.
    // The strongest owned source (>11 soldiers) is selected first, then all
    // 100 rows are checked with IsTeleport and the original target score rules.
    [[nodiscard]] ComputerUseItemTeleporterResult
    runNativeComputerUseItemTeleporterPreselection(
        std::int32_t stateIndex,
        battle::NativeBattleSlice slice) {
        using battle::battle_math_detail::wrapMultiply;
        using battle::battle_math_detail::wrapSubtract;

        ComputerUseItemTeleporterResult result{};
        result.stateIndex = stateIndex;
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(game::kStateCount)) {
            result.status = ComputerUseItemTeleporterStatus::invalid_state_index;
            return result;
        }

        const auto item = game::getNativeItemIndex(mapRuntime_, stateIndex, 6);
        result.itemLookupStatus = item.status;
        if (!item) {
            if (item.status ==
                game::NativeGetItemIndexStatus::item_not_found) {
                result.decision =
                    ComputerUseItemTeleporterDecision::no_teleporter_item;
                return result;
            }
            if (item.status ==
                game::NativeGetItemIndexStatus::selected_slot_override_active) {
                result.decision =
                    ComputerUseItemTeleporterDecision::selection_override_active;
                return result;
            }
            if (item.status ==
                game::NativeGetItemIndexStatus::cooldown_active) {
                result.decision =
                    ComputerUseItemTeleporterDecision::cooldown_active;
                return result;
            }
            result.status =
                ComputerUseItemTeleporterStatus::state_data_unavailable;
            return result;
        }
        result.itemId = item.storedItemId;
        result.inventorySlot = item.inventorySlot;

        // ComputerMoveHead calls MakeBaseList before ComputerUseItem. Rebuild
        // its owner-ordered sequence from the complete native base projection.
        std::int32_t sourceBase = -1;
        std::int32_t sourceSoldiers = std::numeric_limits<std::int32_t>::min();
        for (std::size_t index = 0; index < game::kBaseCount; ++index) {
            const auto baseIndex = static_cast<std::int32_t>(index);
            const game::BaseRuntimeRecord* base =
                mapRuntime_.baseRuntime().base(baseIndex);
            if (base == nullptr) {
                result.status =
                    ComputerUseItemTeleporterStatus::base_data_unavailable;
                return result;
            }
            if (!base->occupied() || base->ownerStateIndex != stateIndex) {
                continue;
            }
            const auto soldiers =
                mapRuntime_.baseRuntime().soldierSlot(baseIndex, stateIndex);
            if (!soldiers.has_value()) {
                result.status =
                    ComputerUseItemTeleporterStatus::soldier_data_unavailable;
                return result;
            }
            // Strict greater-than preserves the first MakeBaseList row on ties.
            if (*soldiers > sourceSoldiers) {
                sourceSoldiers = *soldiers;
                sourceBase = baseIndex;
            }
        }
        if (sourceBase < 0) {
            result.decision = ComputerUseItemTeleporterDecision::no_owned_source;
            return result;
        }
        result.sourceBaseIndex = sourceBase;
        result.sourceSoldierCount = sourceSoldiers;
        if (sourceSoldiers <= 11) {
            result.decision =
                ComputerUseItemTeleporterDecision::source_garrison_too_small;
            return result;
        }

        const auto baseTypes =
            game::base_soldier_power_detail::copyBaseTypeOwnerRecords(
                mapRuntime_);
        if (!baseTypes.has_value()) {
            result.status =
                ComputerUseItemTeleporterStatus::base_data_unavailable;
            return result;
        }
        const auto sourcePower = battle::getSolPowForState(
            slice, sourceSoldiers, stateIndex, *baseTypes);
        if (!sourcePower.has_value()) {
            result.status =
                ComputerUseItemTeleporterStatus::battle_power_unavailable;
            return result;
        }
        result.sourcePower = *sourcePower;
        // Native ADD {r4,r2,r2,LSR #31}; ASR #1 implements signed
        // division by two with truncation toward zero, not rounding up.
        result.sourcePowerHalf = result.sourcePower / 2;

        const auto enteredMask = state_.enteredStateMaskA7EC;
        const auto ruinedStates = state_.ruinStateFlagsA810;

        const auto getTotalSoldier = [this](
            std::int32_t baseIndex,
            bool useBattleAttacker) -> std::optional<std::int32_t> {
            const game::BaseRuntimeRecord* base =
                mapRuntime_.baseRuntime().base(baseIndex);
            if (base == nullptr) return std::nullopt;
            if (useBattleAttacker &&
                !base->battleAttackerStateIndex.has_value()) {
                return std::nullopt;
            }
            const std::int32_t anchorState = useBattleAttacker
                ? *base->battleAttackerStateIndex
                : static_cast<std::int32_t>(base->ownerStateIndex);
            if (anchorState == -1) {
                if (useBattleAttacker) return 0;
                return mapRuntime_.baseRuntime().soldierSlot(baseIndex, 4);
            }
            if (anchorState < 0 ||
                anchorState >= static_cast<std::int32_t>(game::kStateCount)) {
                return std::nullopt;
            }
            auto total =
                mapRuntime_.baseRuntime().soldierSlot(baseIndex, anchorState);
            if (!total.has_value()) return std::nullopt;
            const auto anchorTeam =
                mapRuntime_.stateDataRuntime().teamIndex(anchorState);
            if (!anchorTeam.has_value()) return std::nullopt;
            for (std::int32_t partner = 0;
                 partner < static_cast<std::int32_t>(game::kStateCount);
                 ++partner) {
                if (partner == anchorState) continue;
                const auto partnerTeam =
                    mapRuntime_.stateDataRuntime().teamIndex(partner);
                if (!partnerTeam.has_value()) return std::nullopt;
                if (*partnerTeam != *anchorTeam) continue;
                const auto soldiers =
                    mapRuntime_.baseRuntime().soldierSlot(baseIndex, partner);
                if (!soldiers.has_value()) return std::nullopt;
                *total = battle::battle_math_detail::wrapAdd(*total, *soldiers);
            }
            return total;
        };

        std::int32_t bestScore = 0;
        std::int32_t selectedDestination = -1;
        const std::int32_t sourcePowerHalf = result.sourcePowerHalf;
        for (std::int32_t destination = 0;
             destination < static_cast<std::int32_t>(game::kBaseCount);
             ++destination) {
            const auto teleport = game::nativeIsTeleport(
                mapRuntime_, stateIndex, sourceBase, destination);
            if (teleport.status ==
                game::NativeIsTeleportStatus::base_data_unavailable) {
                result.status =
                    ComputerUseItemTeleporterStatus::base_data_unavailable;
                return result;
            }
            if (!teleport) continue;
            ++result.validDestinationCount;

            const game::BaseRuntimeRecord* base =
                mapRuntime_.baseRuntime().base(destination);
            if (base == nullptr) {
                result.status =
                    ComputerUseItemTeleporterStatus::base_data_unavailable;
                return result;
            }

            if (base->ownerStateIndex == -1) {
                // Neutral destination score = GetSolPow(source) - population.
                const auto population =
                    mapRuntime_.baseRuntime().soldierSlot(destination, 4);
                if (!population.has_value()) {
                    result.status =
                        ComputerUseItemTeleporterStatus::soldier_data_unavailable;
                    return result;
                }
                const std::int32_t score =
                    wrapSubtract(result.sourcePower, *population);
                if (score > bestScore) {
                    bestScore = score;
                    selectedDestination = destination;
                } else if (score == bestScore) {
                    // The original Random(2) tie draw is consumed only for
                    // equal neutral-destination scores, in BASE_DATA order.
                    ++result.neutralTieBreakCount;
                    const auto tieRoll = gameLocalRandomValue(2);
                    if (!tieRoll.has_value()) {
                        result.status =
                            ComputerUseItemTeleporterStatus::game_random_unavailable;
                        return result;
                    }
                    result.randomDrawConsumed = true;
                    result.lastNeutralTieRoll = *tieRoll;
                    if (*tieRoll == 0) {
                        selectedDestination = destination;
                    }
                }
                continue;
            }

            // IsTeleport only admits an owned destination when that same base
            // has an active battle marker; compare battle and defender powers.
            if (!base->battleAttackerStateIndex.has_value()) {
                result.status =
                    ComputerUseItemTeleporterStatus::battle_power_unavailable;
                return result;
            }
            const std::int32_t attackerState =
                *base->battleAttackerStateIndex;
            if (attackerState == -1) continue;
            if (attackerState < 0 ||
                attackerState >= static_cast<std::int32_t>(game::kStateCount) ||
                !enteredMask.has_value() || !ruinedStates.has_value()) {
                result.status =
                    ComputerUseItemTeleporterStatus::battle_power_unavailable;
                return result;
            }

            battle::UnionParamContext unionContext{};
            unionContext.enteredStateMask = *enteredMask;
            for (std::size_t state = 0; state < game::kStateCount; ++state) {
                const auto team =
                    mapRuntime_.stateDataRuntime().teamIndex(
                        static_cast<std::int32_t>(state));
                const auto soldiers =
                    mapRuntime_.baseRuntime().soldierSlot(
                        destination, static_cast<std::int32_t>(state));
                if (!team.has_value() || !soldiers.has_value()) {
                    result.status =
                        ComputerUseItemTeleporterStatus::battle_power_unavailable;
                    return result;
                }
                unionContext.states[state].teamIndex = *team;
                unionContext.states[state].ruined = (*ruinedStates)[state];
                unionContext.baseSoldiers[state] = *soldiers;
            }

            const auto attackerUnion = battle::getUnionParamForState(
                slice, destination, attackerState, 1, *baseTypes, unionContext);
            const auto attackerTotal =
                getTotalSoldier(destination, true);
            const auto defenderUnion = battle::getUnionParamForState(
                slice, destination, stateIndex, 1, *baseTypes, unionContext);
            const auto defenderTotal =
                getTotalSoldier(destination, false);
            if (!attackerUnion.has_value() || !attackerTotal.has_value() ||
                !defenderUnion.has_value() || !defenderTotal.has_value()) {
                result.status =
                    ComputerUseItemTeleporterStatus::battle_power_unavailable;
                return result;
            }
            const std::int32_t attackerProduct =
                wrapMultiply(*attackerUnion, *attackerTotal);
            const std::int32_t defenderProduct =
                wrapMultiply(*defenderUnion, *defenderTotal);
            const std::int32_t attackerPower = attackerProduct / 100;
            const std::int32_t defenderPower = defenderProduct / 100;
            const std::int32_t score =
                wrapSubtract(attackerPower, defenderPower);
            if (score > bestScore && score < sourcePowerHalf) {
                bestScore = score;
                selectedDestination = destination;
            }
        }

        result.selectedTargetScore = bestScore;
        if (selectedDestination < 0) {
            result.decision =
                ComputerUseItemTeleporterDecision::no_valid_destination;
            return result;
        }

        const auto availability = game::nativeIsItemUse(
            mapRuntime_, item.storedItemId, stateIndex, sourceBase,
            state_.activeStateIndexA7E8);
        if (availability.status == game::NativeIsItemUseStatus::unavailable) {
            result.decision =
                ComputerUseItemTeleporterDecision::item_not_usable;
            return result;
        }
        if (!availability) {
            result.status =
                ComputerUseItemTeleporterStatus::state_data_unavailable;
            return result;
        }

        auto& stateData = mapRuntime_.stateDataRuntime();
        if (!stateData.setNativeComputerItemSelectionSlotOverride(
                stateIndex, item.inventorySlot) ||
            !stateData.setNativeComputerItemTargetBaseIndex(
                stateIndex, sourceBase) ||
            !stateData.setNativeComputerTeleporterDestinationBaseIndex(
                stateIndex, selectedDestination)) {
            result.status =
                ComputerUseItemTeleporterStatus::state_update_failed;
            return result;
        }
        result.destinationBaseIndex = selectedDestination;
        result.selectedSlotWritten = true;
        result.decision = ComputerUseItemTeleporterDecision::selected;
        return result;
    }

    // Full native ordering for the modeled BattleFunc movement tail:
    // movement -> EventCheck(3,0,army,0) -> EventCheck(2,2,target,0)
    // -> ArmyArrival(army). EventCheck uses the same engine-owned descriptors,
    // queue, Game globals and ScriptEvent runtime as ordinary GameScene passes.
    [[nodiscard]] BattleFuncExecutionResult runBattleFuncMovementAndArrivals(
        bool networkIsServer,
        const script::ScriptEventPredicateHost& eventHost) {
        BattleFuncExecutionResult result{};
        result.movement = runBattleFuncMovementPass(networkIsServer);
        if (!result.movement) {
            result.status = BattleFuncExecutionStatus::movement_pass_failed;
            return result;
        }

        for (std::size_t requestIndex = 0;
             requestIndex < result.movement.eventCheckCount;
             ++requestIndex) {
            const auto& movementRequest =
                result.movement.eventChecks[requestIndex];
            script::ScriptEventCheckRequest eventRequest{};
            eventRequest.eventType = movementRequest.eventType;
            eventRequest.descriptorSelector = movementRequest.selector;
            eventRequest.predicateValue = movementRequest.argument3;
            eventRequest.auxiliaryValue = movementRequest.argument4;

            const auto eventResult = runScriptEventCheck(
                eventRequest, eventHost);
            result.eventChecks[result.eventCheckCount++] = eventResult;

            // "not_found" and "winner_present" are ordinary completed native
            // EventCheck outcomes. Unknown predicates, missing state and
            // queue-full fallbacks are not silently treated as a dispatched
            // callback because they require a separate native owner.
            const bool completedEventCheck =
                eventResult.status == script::ScriptEventCheckStatus::reserved_active ||
                eventResult.status == script::ScriptEventCheckStatus::queued ||
                eventResult.status == script::ScriptEventCheckStatus::not_found ||
                eventResult.status == script::ScriptEventCheckStatus::winner_present;
            if (!completedEventCheck) {
                result.status = BattleFuncExecutionStatus::script_event_check_failed;
                result.failedEventCheckIndex = requestIndex;
                return result;
            }

            if (movementRequest.eventType == 2 &&
                movementRequest.selector == 2) {
                const auto arrival = resolveArmyArrival(
                    movementRequest.armySlot, true);
                result.arrivals[result.arrivalCount++] = arrival;
                if (arrival.status == game::ArmyArrivalStatus::invalid_army_slot ||
                    arrival.status == game::ArmyArrivalStatus::invalid_army_owner ||
                    arrival.status == game::ArmyArrivalStatus::invalid_target_base ||
                    arrival.status == game::ArmyArrivalStatus::invalid_target_owner ||
                    arrival.status == game::ArmyArrivalStatus::unknown_target_battle_marker ||
                    arrival.status == game::ArmyArrivalStatus::invalid_existing_attacker ||
                    arrival.status == game::ArmyArrivalStatus::unknown_team_index ||
                    arrival.status == game::ArmyArrivalStatus::invalid_important_base ||
                    arrival.status == game::ArmyArrivalStatus::get_base_path_failed ||
                    arrival.status == game::ArmyArrivalStatus::invalid_path_direction ||
                    arrival.status == game::ArmyArrivalStatus::unknown_direction_reservation ||
                    arrival.status == game::ArmyArrivalStatus::route_release_failed ||
                    arrival.status == game::ArmyArrivalStatus::battle_handoff_failed ||
                    arrival.status == game::ArmyArrivalStatus::merge_failed ||
                    arrival.status == game::ArmyArrivalStatus::army_init_failed ||
                    arrival.status == game::ArmyArrivalStatus::progress_commit_failed ||
                    arrival.status == game::ArmyArrivalStatus::event_check_not_dispatched ||
                    arrival.status == game::ArmyArrivalStatus::route_speed_timer_unavailable ||
                    arrival.status == game::ArmyArrivalStatus::route_chain_unavailable ||
                    arrival.status == game::ArmyArrivalStatus::route_speed_update_failed ||
                    arrival.status == game::ArmyArrivalStatus::route_dispatch_unavailable ||
                    arrival.status == game::ArmyArrivalStatus::get_base_path_required) {
                    result.status = BattleFuncExecutionStatus::movement_pass_failed;
                    return result;
                }

                if (result.arrivals[result.arrivalCount - 1u].status ==
                    game::ArmyArrivalStatus::get_base_path_failed) {
                    result.status = BattleFuncExecutionStatus::get_base_path_failed;
                    return result;
                }

                game::ArmyArrivalResult& completedArrival =
                    result.arrivals[result.arrivalCount - 1u];
                if (completedArrival.routeStartEventCheck.has_value()) {
                    const auto& routeCheck = *completedArrival.routeStartEventCheck;
                    script::ScriptEventCheckRequest routeRequest{};
                    routeRequest.eventType = routeCheck.eventType;
                    routeRequest.descriptorSelector = routeCheck.selector;
                    routeRequest.predicateValue = routeCheck.argument3;
                    routeRequest.auxiliaryValue = routeCheck.argument4;
                    const auto routeEventResult =
                        runScriptEventCheck(routeRequest, eventHost);
                    result.eventChecks[result.eventCheckCount++] =
                        routeEventResult;
                    const bool routeEventCompleted =
                        routeEventResult.status ==
                            script::ScriptEventCheckStatus::reserved_active ||
                        routeEventResult.status ==
                            script::ScriptEventCheckStatus::queued ||
                        routeEventResult.status ==
                            script::ScriptEventCheckStatus::not_found ||
                        routeEventResult.status ==
                            script::ScriptEventCheckStatus::winner_present;
                    if (!routeEventCompleted) {
                        result.status =
                            BattleFuncExecutionStatus::script_event_check_failed;
                        result.failedEventCheckIndex =
                            result.movement.eventCheckCount + result.routeAnimationCount;
                        return result;
                    }

                    const auto accounting =
                        mapRuntime_.commitArmyDispatch(movementRequest.armySlot);
                    if (!accounting.has_value() ||
                        *accounting != game::ArmyDispatchAccountingStatus::success) {
                        result.status = BattleFuncExecutionStatus::movement_pass_failed;
                        return result;
                    }
                    completedArrival.dispatchAccountingCommitted = true;
                    completedArrival.status =
                        game::ArmyArrivalStatus::route_relay_started;
                    if (completedArrival.routeAnimation.has_value()) {
                        result.routeAnimationRequests[result.routeAnimationCount++] =
                            *completedArrival.routeAnimation;
                    }
                }
            }
        }

        result.status = BattleFuncExecutionStatus::success;
        return result;
    }

    [[nodiscard]] game::ArmyPendingSendCancelStatus
    cancelManualArmySend() noexcept {
        const auto& sally = sallyModeRuntimeState_.rawFields();
        if (!sally.selectedBaseIndex.has_value() ||
            !sally.activeStateIndex.has_value() ||
            !sally.provisionalArmyIndex.has_value() ||
            *sally.provisionalArmyIndex < 0) {
            return game::ArmyPendingSendCancelStatus::invalid_army_slot;
        }

        game::MapRouteRuntime stagedMap = mapRuntime_;
        game::SallyModeRuntimeState stagedSally{};
        stagedSally.restoreRawFields(sally);
        const std::size_t armySlot =
            static_cast<std::size_t>(*sally.provisionalArmyIndex);
        const auto cancelled = stagedMap.cancelPendingSallyArmySend(
            *sally.selectedBaseIndex,
            *sally.activeStateIndex,
            armySlot,
            stagedSally);
        if (cancelled != game::ArmyPendingSendCancelStatus::success) {
            return cancelled;
        }

        mapRuntime_ = std::move(stagedMap);
        sallyModeRuntimeState_.restoreRawFields(stagedSally.rawFields());
        const auto bombFields = bombItemRuntimeState_.rawFields();
        if (bombFields.matchArmyIndex.has_value() &&
            *bombFields.matchArmyIndex == static_cast<std::int32_t>(armySlot)) {
            (void)bombItemRuntimeState_.setMatchArmyIndex(-1);
        }
        return game::ArmyPendingSendCancelStatus::success;
    }

    // Complete one arrival only after EventCheck(2,2,targetBase,0) has
    // returned. ArmyInit's Game +0xA800 side effect is owned here, alongside
    // the map-table operation that resets ARMY_DATA +0/+4/+8.
    [[nodiscard]] game::ArmyArrivalResult resolveArmyArrival(
        std::size_t armySlot,
        bool arrivalEventCheckDispatched,
        std::optional<std::int32_t> getBasePathDirection = std::nullopt) {
        if (!arrivalEventCheckDispatched) {
            return game::resolveArmyArrival(
                mapRuntime_, armySlot, false, getBasePathDirection);
        }

        const game::ArmyRouteState* army = mapRuntime_.armyRoute(armySlot);
        if (army == nullptr) {
            return game::resolveArmyArrival(
                mapRuntime_, armySlot, true, getBasePathDirection);
        }

        if (!getBasePathDirection.has_value()) {
            const auto words = army->rawWords();
            const std::int32_t importantBase = words[1];
            const std::int32_t targetBase = words[5];
            const std::int32_t ownerState = words[0];
            const game::BaseRuntimeRecord* target =
                mapRuntime_.baseRuntime().base(targetBase);
            const bool targetHasNoBattle =
                target != nullptr &&
                target->battleAttackerStateIndex.has_value() &&
                *target->battleAttackerStateIndex == -1;
            const auto targetAlliance = target != nullptr
                ? game::army_arrival_detail::isSameOrAllied(
                    mapRuntime_.stateDataRuntime(),
                    ownerState,
                    static_cast<std::int32_t>(target->ownerStateIndex))
                : game::army_arrival_detail::AllianceStatus::opposed;
            const bool returnToImportantBase =
                targetHasNoBattle &&
                targetAlliance == game::army_arrival_detail::AllianceStatus::allied &&
                importantBase != -1 &&
                importantBase != targetBase;
            if (returnToImportantBase) {
                const auto path = mapRuntime_.findBasePath(
                    targetBase, importantBase, ownerState);
                if (path.status == game::NativeBasePathStatus::found) {
                    getBasePathDirection = path.direction;
                    state_.rawWordA890 = path.pathLength;
                } else if (path.status ==
                           game::NativeBasePathStatus::no_path) {
                    getBasePathDirection = -1;
                } else {
                    game::ArmyArrivalResult failed{};
                    failed.armySlot = armySlot;
                    failed.status = game::ArmyArrivalStatus::get_base_path_failed;
                    failed.armyOwnerStateIndex = ownerState;
                    failed.targetBaseIndex = targetBase;
                    failed.importantBaseIndex = importantBase;
                    return failed;
                }
            }
        }

        game::ArmyArrivalResult result = game::resolveArmyArrival(
            mapRuntime_, armySlot, arrivalEventCheckDispatched,
            getBasePathDirection);
        if (result.armyInitialized) {
            auto fields = bombItemRuntimeState_.rawFields();
            if (fields.matchArmyIndex.has_value() &&
                *fields.matchArmyIndex == static_cast<std::int32_t>(armySlot)) {
                fields.matchArmyIndex = -1;
                bombItemRuntimeState_.restoreRawFields(fields);
            }
        }
        return result;
    }

    // Apply an already calculated DamageCalculate round against this engine's
    // owned BASE_DATA, active-state Game global and Game +0xA808 counters.
    // Missing active-state/counter/Sally snapshots are rejected atomically.
    [[nodiscard]] game::BattleRoundApplicationResult applyBattleRoundCasualties(
        const game::BattleRoundCalculationResult& round) noexcept
    {
        if (!state_.activeStateIndexA7E8.has_value()) {
            game::BattleRoundApplicationResult result{};
            result.status =
                game::BattleRoundApplicationStatus::unknown_active_state;
            return result;
        }
        return game::applyBattleRoundCasualties(
            mapRuntime_, round, *state_.activeStateIndexA7E8,
            sallyModeRuntimeState_, bombItemRuntimeState_);
    }

    // Build the defender-elimination settlement directly from this Game's
    // owned Sally globals, BASE_DATA pending-send word, ARMY_DATA row,
    // STATE_DATA team/head-base fields. No caller-supplied Sally booleans or
    // pending-send values can accidentally route a Sally transfer through
    // ordinary ItemDrop/EventCheck(2,4).
    [[nodiscard]] NativeBattleSettlementPlanResult
    buildNativeBattleSettlementPlan(
        const game::BattleRoundOutcomeResult& outcome) const noexcept {
        NativeBattleSettlementPlanResult result{};
        if (!outcome ||
            outcome.outcome !=
                game::BattleRoundOutcomeKind::defender_eliminated_requires_settlement) {
            result.status = NativeBattleSettlementPlanStatus::invalid_outcome;
            return result;
        }

        const game::BaseRuntimeRecord* base =
            mapRuntime_.baseRuntime().base(outcome.baseIndex);
        if (base == nullptr || !base->occupied()) {
            result.status =
                NativeBattleSettlementPlanStatus::battle_base_unavailable;
            return result;
        }

        const auto& sally = sallyModeRuntimeState_.rawFields();
        if (!sally.modeFlag.has_value()) {
            result.status = NativeBattleSettlementPlanStatus::sally_mode_unknown;
            return result;
        }

        bool firstIsSallyBase = false;
        bool zeroPendingRecheck = false;
        std::int32_t activeStateIndex =
            state_.activeStateIndexA7E8.value_or(-1);
        std::int32_t pendingSendWord = 0;
        std::int32_t provisionalArmyIndex = -1;

        if (*sally.modeFlag != 0 && base->ownerStateIndex != -1) {
            if (!state_.activeStateIndexA7E8.has_value() ||
                *state_.activeStateIndexA7E8 < 0 ||
                *state_.activeStateIndexA7E8 >=
                    static_cast<std::int32_t>(game::kStateCount)) {
                result.status =
                    NativeBattleSettlementPlanStatus::active_state_unavailable;
                return result;
            }
            activeStateIndex = *state_.activeStateIndexA7E8;
            if (!sally.activeStateIndex.has_value()) {
                result.status =
                    NativeBattleSettlementPlanStatus::sally_state_unavailable;
                return result;
            }
            if (*sally.activeStateIndex != activeStateIndex) {
                result.status =
                    NativeBattleSettlementPlanStatus::active_state_mismatch;
                return result;
            }

            const auto ownerTeam =
                mapRuntime_.stateDataRuntime().teamIndex(base->ownerStateIndex);
            if (!ownerTeam.has_value()) {
                result.status =
                    NativeBattleSettlementPlanStatus::owner_team_unavailable;
                return result;
            }
            const auto activeTeam =
                mapRuntime_.stateDataRuntime().teamIndex(activeStateIndex);
            if (!activeTeam.has_value()) {
                result.status =
                    NativeBattleSettlementPlanStatus::active_team_unavailable;
                return result;
            }
            const auto firstPredicate =
                sallyModeRuntimeState_.evaluateIsSallyBase(
                    outcome.baseIndex, base->ownerStateIndex,
                    ownerTeam, activeTeam);
            if (!firstPredicate.has_value()) {
                result.status =
                    NativeBattleSettlementPlanStatus::sally_state_unavailable;
                return result;
            }
            firstIsSallyBase = *firstPredicate;

            if (firstIsSallyBase) {
                // BASE_DATA's +0xA0 pending-send array is part of the native
                // raw image. BaseDispatchRuntime's constructor zeros are not
                // evidence that the game supplied a zero pending value.
                if (!mapRuntime_.hasNativeBaseDataSnapshot()) {
                    result.status =
                        NativeBattleSettlementPlanStatus::native_base_data_unavailable;
                    return result;
                }
                const auto pending =
                    mapRuntime_.pendingBaseSendAmount(
                        outcome.baseIndex, activeStateIndex);
                if (!pending.has_value()) {
                    result.status =
                        NativeBattleSettlementPlanStatus::pending_send_unavailable;
                    return result;
                }
                pendingSendWord = *pending;

                if (!sally.provisionalArmyIndex.has_value() ||
                    *sally.provisionalArmyIndex < 0 ||
                    *sally.provisionalArmyIndex >=
                        static_cast<std::int32_t>(
                            game::kNativeArmyDataRecordCount)) {
                    result.status =
                        NativeBattleSettlementPlanStatus::provisional_army_unavailable;
                    return result;
                }
                provisionalArmyIndex = *sally.provisionalArmyIndex;
                const auto army = mapRuntime_.armyRecordRawWords(
                    static_cast<std::size_t>(provisionalArmyIndex));
                if (!army.has_value()) {
                    result.status =
                        NativeBattleSettlementPlanStatus::provisional_army_unavailable;
                    return result;
                }
                if ((*army)[0] != activeStateIndex) {
                    result.status =
                        NativeBattleSettlementPlanStatus::provisional_army_owner_mismatch;
                    return result;
                }

                // No owner/Sally mutation occurs between the two native
                // IsSallyBase checks on the zero-pending path.
                if (pendingSendWord == 0) {
                    const auto zeroPredicate =
                        sallyModeRuntimeState_.evaluateIsSallyBase(
                            outcome.baseIndex, base->ownerStateIndex,
                            ownerTeam, activeTeam);
                    if (!zeroPredicate.has_value()) {
                        result.status =
                            NativeBattleSettlementPlanStatus::sally_state_unavailable;
                        return result;
                    }
                    zeroPendingRecheck = *zeroPredicate;
                }
            }
        }

        const auto attackerHeadBase =
            mapRuntime_.stateDataRuntime().mainHeadBaseIndex(
                outcome.attackerStateIndex);
        if (!attackerHeadBase.has_value()) {
            result.status =
                NativeBattleSettlementPlanStatus::attacker_main_head_base_unavailable;
            return result;
        }

        result.plan = game::buildBattleSettlementPlan(
            mapRuntime_, outcome, firstIsSallyBase, zeroPendingRecheck,
            activeStateIndex, pendingSendWord, provisionalArmyIndex,
            *attackerHeadBase);
        if (!result.plan) {
            result.status = NativeBattleSettlementPlanStatus::planner_failed;
            return result;
        }

        result.firstIsSallyBase = firstIsSallyBase;
        if (firstIsSallyBase && pendingSendWord == 0) {
            result.zeroPendingIsSallyBaseRecheck = zeroPendingRecheck;
        }
        result.activeStateIndex = activeStateIndex;
        result.rawPendingSendWord = pendingSendWord;
        result.provisionalArmyIndex = provisionalArmyIndex;
        result.status = NativeBattleSettlementPlanStatus::success;
        return result;
    }

    // Apply the internal Sally settlement prefix only after the caller has
    // completed the plan's optional SetBaseUser(base, activeState) transition.
    // The underlying transaction validates that owner/mode boundary and all
    // raw fields before writing. ArmyInit's Game +0xA800 match clear is mirrored
    // here only when that owned selector is known to name the same row.
    [[nodiscard]] NativeBattleSallySettlementResult
    applyNativeBattleSallySettlement(
        const game::BattleSettlementPlan& plan) noexcept {
        NativeBattleSallySettlementResult result{};
        if (!plan) {
            result.status = NativeBattleSallySettlementStatus::invalid_plan;
            return result;
        }

        switch (plan.branch) {
        case game::BattleSettlementBranch::sally_nonzero_pending_transfer:
            result.transfer =
                game::applySallyNonzeroPendingSettlementTransfer(
                    mapRuntime_, sallyModeRuntimeState_, plan);
            if (!result.transfer) {
                result.status = NativeBattleSallySettlementStatus::transfer_failed;
                return result;
            }
            break;
        case game::BattleSettlementBranch::sally_zero_pending_cleanup_then_capture:
            result.zeroCleanup =
                game::applySallyZeroPendingSettlementCleanup(
                    mapRuntime_, sallyModeRuntimeState_, plan);
            if (!result.zeroCleanup) {
                result.status = NativeBattleSallySettlementStatus::cleanup_failed;
                return result;
            }
            break;
        case game::BattleSettlementBranch::ordinary_capture:
            result.status = NativeBattleSallySettlementStatus::not_applicable;
            return result;
        }

        const auto matchArmy = bombItemRuntimeState_.rawFields().matchArmyIndex;
        if (matchArmy.has_value() && *matchArmy == plan.currentArmyIndex) {
            if (!bombItemRuntimeState_.setMatchArmyIndex(-1)) {
                result.status =
                    NativeBattleSallySettlementStatus::match_army_clear_failed;
                return result;
            }
            result.gameMatchArmyCleared = true;
        }

        result.status = NativeBattleSallySettlementStatus::success;
        return result;
    }

    // Native ordinary DamageCalculate settlement order:
    // Sound(4) -> ItemDrop -> EventCheck(2,4,base,old BASE_DATA+0x1C)
    // -> prepare SetBaseUser (which clears +0x1C only after EventCheck).
    // Sound(4) remains an external presentation callback; this method runs
    // the engine-owned native ItemDrop between that acknowledgement and
    // EventCheck. Sally transfer branches remain separate.
    [[nodiscard]] BattleCaptureEventCheck24Result
    dispatchBattleCaptureEventCheck24(
        const game::BattleSettlementPlan& plan,
        bool captureSound4Dispatched,
        const script::ScriptEventPredicateHost& eventHost)
    {
        BattleCaptureEventCheck24Result result{};
        if (!plan ||
            (plan.branch != game::BattleSettlementBranch::ordinary_capture &&
             plan.branch !=
                 game::BattleSettlementBranch::sally_zero_pending_cleanup_then_capture) ||
            plan.baseIndex < 0 ||
            plan.baseIndex >= static_cast<std::int32_t>(game::kBaseCount) ||
            plan.attackerStateIndex < 0 ||
            plan.attackerStateIndex >= static_cast<std::int32_t>(game::kStateCount) ||
            plan.ownerBeforeSettlement != plan.defenderStateIndex ||
            plan.actionCount > plan.actions.size()) {
            result.status = BattleCaptureEventCheck24Status::invalid_plan;
            return result;
        }

        const auto matches = [&plan](std::size_t index,
                                     game::BattleSettlementActionKind kind,
                                     std::int32_t arg0,
                                     std::int32_t arg1 = 0,
                                     std::int32_t arg2 = 0,
                                     std::int32_t arg3 = 0) noexcept {
            if (index >= plan.actionCount) return false;
            const auto& action = plan.actions[index];
            return action.kind == kind && action.arg0 == arg0 &&
                action.arg1 == arg1 && action.arg2 == arg2 &&
                action.arg3 == arg3;
        };

        std::size_t captureStart = 0;
        if (plan.branch ==
            game::BattleSettlementBranch::sally_zero_pending_cleanup_then_capture) {
            if (plan.activeStateIndex < 0 ||
                plan.activeStateIndex >= static_cast<std::int32_t>(game::kStateCount) ||
                plan.rawPendingSendWord != 0 ||
                plan.currentArmyIndex < 0 ||
                plan.currentArmyIndex >= static_cast<std::int32_t>(
                    game::kNativeArmyDataRecordCount)) {
                result.status = BattleCaptureEventCheck24Status::invalid_plan;
                return result;
            }
            if (plan.ownerBeforeSettlement != plan.activeStateIndex) {
                if (!matches(captureStart,
                             game::BattleSettlementActionKind::set_base_user,
                             plan.baseIndex, plan.activeStateIndex)) {
                    result.status = BattleCaptureEventCheck24Status::invalid_plan;
                    return result;
                }
                ++captureStart;
            }
            if (!matches(captureStart++,
                         game::BattleSettlementActionKind::army_init,
                         plan.currentArmyIndex) ||
                !matches(captureStart++,
                         game::BattleSettlementActionKind::write_game_byte,
                         0xA698, 0) ||
                !matches(captureStart++,
                         game::BattleSettlementActionKind::write_game_byte,
                         0xA61C, 0) ||
                !matches(captureStart++,
                         game::BattleSettlementActionKind::write_game_byte,
                         0xA6C8, 0) ||
                !matches(captureStart++,
                         game::BattleSettlementActionKind::write_game_word,
                         0xA6AC, -1) ||
                !matches(captureStart++,
                         game::BattleSettlementActionKind::write_base_word,
                         plan.baseIndex, 0x20, 0)) {
                result.status = BattleCaptureEventCheck24Status::invalid_plan;
                return result;
            }
        }

        if (plan.actionCount < captureStart + 6u ||
            !matches(captureStart,
                     game::BattleSettlementActionKind::play_capture_sound, 4) ||
            !matches(captureStart + 1,
                     game::BattleSettlementActionKind::item_drop,
                     plan.baseIndex) ||
            !matches(captureStart + 2,
                     game::BattleSettlementActionKind::event_check,
                     plan.baseIndex, 2, 4, plan.attackerStateIndex) ||
            !matches(captureStart + 3,
                     game::BattleSettlementActionKind::write_base_word,
                     plan.baseIndex, 0x1C, -1) ||
            !matches(captureStart + 4,
                     game::BattleSettlementActionKind::set_base_user,
                     plan.baseIndex, plan.attackerStateIndex) ||
            !matches(captureStart + 5,
                     game::BattleSettlementActionKind::event_check,
                     plan.baseIndex, 2, 6, plan.attackerStateIndex)) {
            result.status = BattleCaptureEventCheck24Status::invalid_plan;
            return result;
        }
        if (!captureSound4Dispatched) {
            result.status = BattleCaptureEventCheck24Status::callbacks_not_dispatched;
            return result;
        }

        const game::BaseRuntimeRecord* base =
            mapRuntime_.baseRuntime().base(plan.baseIndex);
        std::array<std::int32_t, game::kStateCount> currentTeams{};
        const std::int32_t expectedCurrentOwner =
            plan.branch == game::BattleSettlementBranch::ordinary_capture
                ? plan.ownerBeforeSettlement
                : plan.activeStateIndex;
        if (base == nullptr || !base->occupied() ||
            base->ownerStateIndex != expectedCurrentOwner ||
            base->baseTypeIndex != plan.baseTypeIndex ||
            !base->battleAttackerStateIndex.has_value() ||
            *base->battleAttackerStateIndex != plan.attackerStateIndex ||
            !base->rawBattleWord20.has_value() ||
            !mapRuntime_.stateDataRuntime().copyTeamIndexByState(currentTeams) ||
            currentTeams != plan.teamIndexByState) {
            result.status = BattleCaptureEventCheck24Status::stale_runtime_state;
            return result;
        }
        for (std::size_t slot = 0; slot < plan.battleSoldierSlots.size(); ++slot) {
            const auto soldiers = mapRuntime_.baseSoldierSlot(
                plan.baseIndex, static_cast<std::int32_t>(slot));
            if (!soldiers.has_value() ||
                *soldiers != plan.battleSoldierSlots[slot]) {
                result.status = BattleCaptureEventCheck24Status::stale_runtime_state;
                return result;
            }
        }

        if (plan.branch ==
            game::BattleSettlementBranch::ordinary_capture) {
            const auto currentOutcome =
                game::evaluateBattleRoundOutcome(mapRuntime_, plan.baseIndex);
            if (!currentOutcome ||
                currentOutcome.outcome !=
                    game::BattleRoundOutcomeKind::defender_eliminated_requires_settlement ||
                currentOutcome.attackerStateIndex != plan.attackerStateIndex ||
                currentOutcome.defenderStateIndex != plan.defenderStateIndex) {
                result.status = BattleCaptureEventCheck24Status::stale_runtime_state;
                return result;
            }
        } else {
            const auto& sally = sallyModeRuntimeState_.rawFields();
            const auto pending = mapRuntime_.pendingBaseSendAmount(
                plan.baseIndex, plan.activeStateIndex);
            const auto army = mapRuntime_.armyRecordRawWords(
                static_cast<std::size_t>(plan.currentArmyIndex));
            if (!sally.modeFlag.has_value() || *sally.modeFlag != 0 ||
                !sally.selectedBaseIndex.has_value() ||
                *sally.selectedBaseIndex != plan.baseIndex ||
                !sally.activeStateIndex.has_value() ||
                *sally.activeStateIndex != plan.activeStateIndex ||
                !sally.provisionalArmyIndex.has_value() ||
                *sally.provisionalArmyIndex != plan.currentArmyIndex ||
                sally.rawByteA61C != std::optional<std::uint8_t>{0} ||
                sally.rawByteA6C8 != std::optional<std::uint8_t>{0} ||
                sally.rawWordA6AC != std::optional<std::int32_t>{-1} ||
                !pending.has_value() || *pending != 0 ||
                !army.has_value() || (*army)[0] != -1 ||
                (*army)[1] != -1 || (*army)[2] != 0 ||
                *base->rawBattleWord20 != 0) {
                result.status = BattleCaptureEventCheck24Status::stale_runtime_state;
                return result;
            }
        }

        result.oldBattleAttackerMarker =
            *base->battleAttackerStateIndex;

        // ItemDrop is the next native call after Sound(4). Its Game-local
        // Random(255) checks and BASE_DATA +0x2C / STATE_DATA writes are
        // engine-owned; never substitute a caller-supplied "completed" flag.
        result.itemDrop = runNativeItemDrop(plan.baseIndex);
        if (!static_cast<bool>(result.itemDrop) ||
            result.itemDrop.baseIndex != plan.baseIndex) {
            result.status = BattleCaptureEventCheck24Status::item_drop_failed;
            return result;
        }

        // ItemDrop commits a staged MapRouteRuntime; reacquire the BASE_DATA
        // projection and verify that +0x1C is still the pre-check auxiliary.
        base = mapRuntime_.baseRuntime().base(plan.baseIndex);
        if (base == nullptr ||
            !base->battleAttackerStateIndex.has_value() ||
            *base->battleAttackerStateIndex != result.oldBattleAttackerMarker) {
            result.status = BattleCaptureEventCheck24Status::stale_runtime_state;
            return result;
        }

        script::ScriptEventCheckRequest request{};
        request.eventType = 2;
        request.descriptorSelector = 4;
        request.predicateValue = plan.baseIndex;
        request.auxiliaryValue = result.oldBattleAttackerMarker;
        result.eventCheck = runScriptEventCheck(request, eventHost);

        switch (result.eventCheck.status) {
        case script::ScriptEventCheckStatus::reserved_active:
        case script::ScriptEventCheckStatus::queued:
        case script::ScriptEventCheckStatus::not_found:
        case script::ScriptEventCheckStatus::winner_present:
            break;
        default:
            result.status = BattleCaptureEventCheck24Status::event_check_failed;
            return result;
        }

        result.setBaseUserPreparation =
            game::prepareBattleCaptureSetBaseUserTransition(
                mapRuntime_, plan, true, &sallyModeRuntimeState_);
        if (!result.setBaseUserPreparation) {
            result.status =
                BattleCaptureEventCheck24Status::set_base_user_preparation_failed;
            return result;
        }

        result.status = BattleCaptureEventCheck24Status::success;
        return result;
    }

    // The original Scene::Game Common::Rand is a translation-unit-local
    // static BSS object, seeded once by its static initializer from time(0).
    // The application adapter must provide that actual seed or a captured
    // 0x1384-byte native state dump; no deterministic default is fabricated.
    void seedGameLocalRandom(std::uint32_t nativeInitializerSeed) noexcept {
        gameLocalRandomEngine_.emplace(nativeInitializerSeed);
    }

    [[nodiscard]] bool restoreGameLocalRandomSnapshot(
        const battle::NativeMt19937Snapshot& snapshot) noexcept {
        battle::NativeMt19937 candidate{0U};
        if (!candidate.restore(snapshot)) return false;
        gameLocalRandomEngine_ = std::move(candidate);
        return true;
    }

    [[nodiscard]] bool restoreGameLocalRandomFromLittleEndianBytes(
        const std::uint8_t* bytes, std::size_t byteCount) noexcept {
        battle::NativeMt19937 candidate{0U};
        if (!candidate.restoreFromLittleEndianBytes(bytes, byteCount)) {
            return false;
        }
        gameLocalRandomEngine_ = std::move(candidate);
        return true;
    }

    [[nodiscard]] std::optional<battle::NativeMt19937Snapshot>
    copyGameLocalRandomSnapshot() const noexcept {
        if (!gameLocalRandomEngine_.has_value()) return std::nullopt;
        return gameLocalRandomEngine_->snapshot();
    }

    [[nodiscard]] bool writeGameLocalRandomLittleEndianBytes(
        std::uint8_t* bytes, std::size_t byteCount) const noexcept {
        return gameLocalRandomEngine_.has_value() &&
            gameLocalRandomEngine_->writeLittleEndianBytes(bytes, byteCount);
    }

    // Exact Common::Random::operator()(n) wrapper: n<=0 returns zero without
    // advancing the Game stream; a positive n consumes exactly one MT output.
    [[nodiscard]] std::optional<std::int32_t> gameLocalRandomValue(
        std::int32_t exclusiveUpperBound) noexcept {
        if (exclusiveUpperBound <= 0) return 0;
        if (!gameLocalRandomEngine_.has_value()) return std::nullopt;
        return battle::nativeRandomValue(
            *gameLocalRandomEngine_, exclusiveUpperBound);
    }

    [[nodiscard]] std::optional<std::uint32_t>
    nextGameLocalRandomRawOutput() noexcept {
        if (!gameLocalRandomEngine_.has_value()) return std::nullopt;
        return (*gameLocalRandomEngine_)();
    }

    [[nodiscard]] game::NativeCannonTargetResult
    runNativeGetBombardTarget(std::int32_t sourceBaseIndex) {
        return game::nativeGetBombardTarget(
            mapRuntime_,
            sourceBaseIndex,
            [this](std::int32_t bound) {
                return gameLocalRandomValue(bound);
            });
    }

    // Scene::Game::turnEndBombard scans all 100 BASE_DATA rows in ascending
    // order (the native implementation unrolls this as four consecutive
    // records per iteration). Only raw type-4 Cannon rows use +0x24/+0x28.
    [[nodiscard]] game::NativeCannonTurnEndResult
    runNativeCannonTurnEndTargetPass() {
        lastNativeCannonTurnEndResult_ =
            game::runNativeCannonTurnEndTargetPass(
                mapRuntime_,
                [this](std::int32_t bound) {
                    return gameLocalRandomValue(bound);
                });
        return *lastNativeCannonTurnEndResult_;
    }

    [[nodiscard]] const std::optional<game::NativeCannonTurnEndResult>&
    lastNativeCannonTurnEndResult() const noexcept {
        return lastNativeCannonTurnEndResult_;
    }

    [[nodiscard]] game::NativeCannonBombardPassResult
    runNativeCannonBombardResolvePass(battle::NativeBattleSlice slice) {
        const auto randomBefore = copyGameLocalRandomSnapshot();
        lastNativeCannonBombardResult_ =
            game::runNativeCannonBombardResolvePass(
                mapRuntime_,
                state_.enteredStateMaskA7EC,
                state_.activeStateIndexA7E8,
                sallyModeRuntimeState_,
                bombItemRuntimeState_,
                slice,
                [this](std::int32_t bound) {
                    return gameLocalRandomValue(bound);
                });
        if (!*lastNativeCannonBombardResult_ &&
            lastNativeCannonBombardResult_->totalRandomDraws > 0u) {
            if (!randomBefore.has_value() ||
                !restoreGameLocalRandomSnapshot(*randomBefore)) {
                lastNativeCannonBombardResult_->status =
                    game::NativeCannonBombardStatus::game_random_restore_failed;
                return *lastNativeCannonBombardResult_;
            }
            lastNativeCannonBombardResult_->gameRandomRestoredAfterFailure = true;
        }
        return *lastNativeCannonBombardResult_;
    }

    [[nodiscard]] const std::optional<game::NativeCannonBombardPassResult>&
    lastNativeCannonBombardResult() const noexcept {
        return lastNativeCannonBombardResult_;
    }

    // Native Scene::Game::SetFreeItem(state) clears the five raw inventory
    // slots, skips non-entered states, then performs Game +0xA82C weighted
    // selections from the selected General's exact 30-entry row. Selected
    // weights are zeroed between passes, preventing duplicate item IDs.
    [[nodiscard]] game::NativeFreeMapItemGenerationResult
    runNativeFreeMapSetFreeItemPass() {
        game::NativeFreeMapItemGenerationResult result{};
        if (!state_.freeMapInitialItemCountA82C.has_value()) {
            result.status =
                game::NativeFreeMapItemGenerationStatus::item_count_unavailable;
            return result;
        }
        if (!state_.enteredStateMaskA7EC.has_value()) {
            result.status =
                game::NativeFreeMapItemGenerationStatus::entered_state_mask_unavailable;
            return result;
        }

        std::array<std::optional<std::int32_t>, game::kStateCount> generalIds{};
        for (std::size_t stateIndex = 0;
             stateIndex < game::kStateCount; ++stateIndex) {
            generalIds[stateIndex] =
                mapRuntime_.stateDataRuntime().generalIndex(
                    static_cast<std::int32_t>(stateIndex));
        }

        const auto randomBefore = copyGameLocalRandomSnapshot();
        result = game::generateNativeFreeMapItemInventory(
            generalIds,
            *state_.enteredStateMaskA7EC,
            *state_.freeMapInitialItemCountA82C,
            [this](std::int32_t bound) {
                return gameLocalRandomValue(bound);
            });
        if (!result) {
            if (result.totalRandomDrawCount > 0) {
                if (!randomBefore.has_value() ||
                    !restoreGameLocalRandomSnapshot(*randomBefore)) {
                    result.status =
                        game::NativeFreeMapItemGenerationStatus::game_random_restore_failed;
                    return result;
                }
                result.gameRandomRestoredAfterFailure = true;
            }
            return result;
        }

        if (!mapRuntime_.stateDataRuntime().setItemInventorySnapshot(
                result.inventory)) {
            if (result.totalRandomDrawCount > 0) {
                if (!randomBefore.has_value() ||
                    !restoreGameLocalRandomSnapshot(*randomBefore)) {
                    result.status =
                        game::NativeFreeMapItemGenerationStatus::game_random_restore_failed;
                    return result;
                }
                result.gameRandomRestoredAfterFailure = true;
            }
            result.status =
                game::NativeFreeMapItemGenerationStatus::inventory_commit_failed;
            return result;
        }
        return result;
    }

    // Native Scene::Game::ItemDrop(int): the Game-local Common::Rand stream
    // attempts up to three ordered Random(255) threshold checks. BASE_DATA
    // +0x2C bit0 is a one-shot guard. A successful tier stores its reward ID
    // in the attacker's first empty STATE_DATA inventory slot; when all five
    // are occupied, the native slot scan returns sentinel 5 and skips the
    // inventory write. Game +0xA880 requests the full-inventory ItemGet UI.
    // Sound/dialog are returned as requests, never falsely executed.
    [[nodiscard]] NativeItemDropResult runNativeItemDrop(
        std::int32_t baseIndex) {
        NativeItemDropResult result{};
        result.baseIndex = baseIndex;
        if (baseIndex < 0 ||
            baseIndex >= static_cast<std::int32_t>(game::kBaseCount)) {
            result.status = NativeItemDropStatus::invalid_base;
            return result;
        }
        if (!mapRuntime_.hasNativeBaseDataSnapshot()) {
            result.status =
                NativeItemDropStatus::native_base_data_unavailable;
            return result;
        }
        if (!mapRuntime_.stateDataRuntime().hasNativeRecordSnapshot()) {
            result.status =
                NativeItemDropStatus::native_state_data_unavailable;
            return result;
        }

        const game::BaseRuntimeRecord* base =
            mapRuntime_.baseRuntime().base(baseIndex);
        if (base == nullptr ||
            !base->battleAttackerStateIndex.has_value() ||
            *base->battleAttackerStateIndex < 0 ||
            *base->battleAttackerStateIndex >=
                static_cast<std::int32_t>(game::kStateCount)) {
            result.status =
                NativeItemDropStatus::attacker_state_unavailable;
            return result;
        }
        result.inventoryStateIndex = *base->battleAttackerStateIndex;

        const auto guardWord = mapRuntime_.nativeItemDropGuardWord(baseIndex);
        if (!guardWord.has_value()) {
            result.status =
                NativeItemDropStatus::native_base_data_unavailable;
            return result;
        }
        if ((*guardWord & 1u) != 0u) {
            result.status = NativeItemDropStatus::already_processed;
            result.baseDropGuardSet = true;
            return result;
        }

        const auto inventories =
            mapRuntime_.stateDataRuntime().copyItemInventorySnapshot();
        if (!inventories.has_value()) {
            result.status =
                NativeItemDropStatus::native_state_data_unavailable;
            return result;
        }

        const auto randomBefore = copyGameLocalRandomSnapshot();
        if (!randomBefore.has_value()) {
            result.status = NativeItemDropStatus::game_random_unavailable;
            return result;
        }

        const auto& rewards =
            mapRuntime_.map().bases[static_cast<std::size_t>(baseIndex)].itemDrops;
        for (std::size_t tier = 0; tier < rewards.size(); ++tier) {
            const auto roll = gameLocalRandomValue(255);
            if (!roll.has_value() || *roll < 0 || *roll > 254) {
                if (!restoreGameLocalRandomSnapshot(*randomBefore)) {
                    result.status =
                        NativeItemDropStatus::game_random_restore_failed;
                    return result;
                }
                result.gameRandomRestoredAfterFailure = true;
                result.status = NativeItemDropStatus::game_random_draw_failed;
                return result;
            }
            result.randomRolls[tier] = *roll;
            ++result.randomRollCount;
            if (static_cast<std::int32_t>(rewards[tier].threshold) > *roll) {
                result.rewardTier = static_cast<std::int32_t>(tier);
                result.rewardCode =
                    static_cast<std::int32_t>(rewards[tier].rewardCode);
                break;
            }
        }

        if (result.rewardTier < 0) {
            result.status = NativeItemDropStatus::no_reward;
            return result;
        }

        const auto& ownerInventory =
            (*inventories)[static_cast<std::size_t>(result.inventoryStateIndex)];
        std::size_t inventorySlot = game::kItemInventorySlotCount;
        for (std::size_t slot = 0;
             slot < game::kItemInventorySlotCount;
             ++slot) {
            if (ownerInventory[slot] == -1) {
                inventorySlot = slot;
                break;
            }
        }
        result.inventorySlot = static_cast<std::int32_t>(inventorySlot);
        result.inventoryFull = inventorySlot == game::kItemInventorySlotCount;
        result.overflowEffectCounterWordWritten = false; // Native slot 5 skips the inventory store.

        if (!mapRuntime_.commitNativeItemDrop(
                baseIndex, result.inventoryStateIndex,
                inventorySlot, result.rewardCode)) {
            if (!restoreGameLocalRandomSnapshot(*randomBefore)) {
                result.status =
                    NativeItemDropStatus::game_random_restore_failed;
                return result;
            }
            result.gameRandomRestoredAfterFailure = true;
            result.status = NativeItemDropStatus::map_mutation_failed;
            return result;
        }

        result.baseDropGuardSet = true;
        result.activeStateMatchKnown = state_.activeStateIndexA7E8.has_value();
        result.activeOwnerPresentationRequested =
            result.activeStateMatchKnown &&
            *state_.activeStateIndexA7E8 == result.inventoryStateIndex;
        if (result.activeOwnerPresentationRequested) {
            result.requestedSoundEffect = 6;
            result.requestedDialogMode = 3;
            result.requestedItemGetStyle = 4;
            result.requestedGameA880 = result.inventoryFull ? 1 : 0;
            result.requestedGameA884 = result.rewardCode;
            result.requestedSendStateData = state_.dialogExceptionValue == 5;
        }
        result.status = NativeItemDropStatus::success;
        return result;
    }

    // Assemble the inputs needed by DamageCalculate from this Game's owned
    // globals and STATE_DATA. The entered mask and ruin flags remain explicit
    // Game-owned values; unknown values fail closed instead of becoming zero.
    // STATE_DATA +0x3C slots 1..3 provide Battle/Offense/Defense counters.
    [[nodiscard]] NativeDamageCalculateInputsResult
    buildNativeDamageCalculateInputs(
        std::int32_t battleBaseIndex) const noexcept {
        NativeDamageCalculateInputsResult result{};
        const game::BaseRuntimeRecord* base =
            mapRuntime_.baseRuntime().base(battleBaseIndex);
        if (base == nullptr || !base->occupied()) {
            result.status = NativeDamageCalculateInputStatus::invalid_battle_base;
            return result;
        }
        if (!state_.enteredStateMaskA7EC.has_value()) {
            result.status =
                NativeDamageCalculateInputStatus::entered_state_mask_unavailable;
            return result;
        }
        if (!state_.ruinStateFlagsA810.has_value()) {
            result.status =
                NativeDamageCalculateInputStatus::ruin_state_flags_unavailable;
            return result;
        }

        result.inputs.enteredStateMask = *state_.enteredStateMaskA7EC;
        result.inputs.ruinedStates = *state_.ruinStateFlagsA810;

        const auto& sally = sallyModeRuntimeState_.rawFields();
        if (!sally.modeFlag.has_value()) {
            result.status =
                NativeDamageCalculateInputStatus::sally_mode_unavailable;
            return result;
        }
        if (*sally.modeFlag != 0u && base->ownerStateIndex != -1) {
            if (!sally.activeStateIndex.has_value() ||
                !state_.activeStateIndexA7E8.has_value() ||
                *sally.activeStateIndex != *state_.activeStateIndexA7E8) {
                result.status =
                    NativeDamageCalculateInputStatus::sally_active_state_unavailable;
                return result;
            }
            const auto ownerTeam =
                mapRuntime_.stateDataRuntime().teamIndex(base->ownerStateIndex);
            const auto activeTeam =
                mapRuntime_.stateDataRuntime().teamIndex(*sally.activeStateIndex);
            if (!ownerTeam.has_value() || !activeTeam.has_value()) {
                result.status =
                    NativeDamageCalculateInputStatus::sally_team_index_unavailable;
                return result;
            }
            const auto isSallyBase =
                sallyModeRuntimeState_.evaluateIsSallyBase(
                    battleBaseIndex, base->ownerStateIndex,
                    ownerTeam, activeTeam);
            if (!isSallyBase.has_value()) {
                result.status =
                    NativeDamageCalculateInputStatus::sally_mode_unavailable;
                return result;
            }
            if (*isSallyBase) {
                if (!sally.provisionalArmyIndex.has_value() ||
                    *sally.provisionalArmyIndex < 0 ||
                    *sally.provisionalArmyIndex >=
                        static_cast<std::int32_t>(
                            game::kNativeArmyDataRecordCount)) {
                    result.status =
                        NativeDamageCalculateInputStatus::sally_provisional_army_unavailable;
                    return result;
                }
                const auto army = mapRuntime_.armyRecordRawWords(
                    static_cast<std::size_t>(*sally.provisionalArmyIndex));
                if (!army.has_value() ||
                    (*army)[0] != *sally.activeStateIndex ||
                    (*army)[2] < 0) {
                    result.status =
                        NativeDamageCalculateInputStatus::sally_provisional_army_mismatch;
                    return result;
                }
                result.inputs.temporarySallyArmyBonus = (*army)[2];
            }
        }

        for (std::size_t stateIndex = 0;
             stateIndex < game::kStateCount;
             ++stateIndex) {
            const std::int32_t state = static_cast<std::int32_t>(stateIndex);
            const auto battle =
                mapRuntime_.stateDataRuntime().processPassEffectCounter(state, 1u);
            const auto offense =
                mapRuntime_.stateDataRuntime().processPassEffectCounter(state, 2u);
            const auto defense =
                mapRuntime_.stateDataRuntime().processPassEffectCounter(state, 3u);
            if (!battle.has_value() ||
                !offense.has_value() ||
                !defense.has_value()) {
                result.status =
                    NativeDamageCalculateInputStatus::battle_effect_counter_unavailable;
                return result;
            }
            result.inputs.itemCountersByState[stateIndex] = {
                *battle, *offense, *defense
            };
        }

        result.status = NativeDamageCalculateInputStatus::success;
        return result;
    }

    // SDL/gameplay callers use this entry point at a deliberate combat action
    // boundary. It consumes only inputs owned by Game/STATE_DATA and preserves
    // the native calculation/application implementation below.
    [[nodiscard]] NativeDamageCalculateRoundResult
    runNativeDamageCalculateRoundFromOwnedState(
        std::int32_t battleBaseIndex,
        battle::NativeBattleSlice slice) {
        const auto inputs = buildNativeDamageCalculateInputs(battleBaseIndex);
        if (!inputs) {
            NativeDamageCalculateRoundResult result{};
            result.battleBaseIndex = battleBaseIndex;
            result.status =
                NativeDamageCalculateRoundStatus::round_inputs_unavailable;
            result.inputStatus = inputs.status;
            return result;
        }
        return runNativeDamageCalculateRound(
            battleBaseIndex,
            inputs.inputs.enteredStateMask,
            inputs.inputs.ruinedStates,
            inputs.inputs.itemCountersByState,
            inputs.inputs.temporarySallyArmyBonus,
            slice);
    }

    // One complete portable DamageCalculate arithmetic/RNG pass using the
    // engine-owned Game-local MT stream. Callers still supply the recovered
    // Game/STATE_DATA inputs and remain responsible for native call scheduling.
    // No RNG draw occurs when the stream has not been seeded/restored.
    [[nodiscard]] std::optional<game::BattleRoundCalculationResult>
    calculateNativeBattleRound(
        std::int32_t battleBaseIndex,
        std::int32_t attackerStateIndex,
        std::uint32_t enteredStateMask,
        const std::array<bool, game::kStateCount>& ruinedStates,
        const std::array<game::BattleEffectCounters, game::kStateCount>& itemCountersByState,
        std::int32_t temporarySallyArmyBonus,
        battle::NativeBattleSlice slice) {
        if (!gameLocalRandomEngine_.has_value()) return std::nullopt;
        return game::calculateBattleRound(
            mapRuntime_, battleBaseIndex, attackerStateIndex, enteredStateMask,
            ruinedStates, itemCountersByState, temporarySallyArmyBonus,
            slice, *gameLocalRandomEngine_);
    }

    // One caller-driven DamageCalculate(int) pass. This must be invoked at
    // the native AttackAnimation::isPlayEnd() boundary, not on every frame.
    // The attacker is read from the live BASE_DATA +0x1C marker; caller-owned
    // Game/STATE_DATA battle inputs remain explicit until their complete
    // native owners are connected. Terminal defender loss is returned for
    // Sally/ordinary settlement and deliberately does not clear +0x1C here.
    [[nodiscard]] NativeDamageCalculateRoundResult
    runNativeDamageCalculateRound(
        std::int32_t battleBaseIndex,
        std::uint32_t enteredStateMask,
        const std::array<bool, game::kStateCount>& ruinedStates,
        const std::array<game::BattleEffectCounters, game::kStateCount>& itemCountersByState,
        std::int32_t temporarySallyArmyBonus,
        battle::NativeBattleSlice slice) {
        NativeDamageCalculateRoundResult result{};
        result.battleBaseIndex = battleBaseIndex;

        const game::BaseRuntimeRecord* base =
            mapRuntime_.baseRuntime().base(battleBaseIndex);
        if (base == nullptr || !base->occupied()) {
            result.status =
                NativeDamageCalculateRoundStatus::invalid_battle_base;
            return result;
        }
        if (!base->battleAttackerStateIndex.has_value() ||
            *base->battleAttackerStateIndex < 0 ||
            *base->battleAttackerStateIndex >=
                static_cast<std::int32_t>(game::kStateCount)) {
            result.status =
                NativeDamageCalculateRoundStatus::attacker_marker_unavailable;
            return result;
        }
        result.attackerStateIndex = *base->battleAttackerStateIndex;

        const auto randomBefore = copyGameLocalRandomSnapshot();
        if (!randomBefore.has_value()) {
            result.status = NativeDamageCalculateRoundStatus::game_random_unavailable;
            return result;
        }

        const auto calculated = calculateNativeBattleRound(
            battleBaseIndex, result.attackerStateIndex, enteredStateMask,
            ruinedStates, itemCountersByState, temporarySallyArmyBonus, slice);
        if (!calculated.has_value() || !static_cast<bool>(*calculated)) {
            if (!restoreGameLocalRandomSnapshot(*randomBefore)) {
                result.status =
                    NativeDamageCalculateRoundStatus::game_random_restore_failed;
                return result;
            }
            result.gameRandomRestoredAfterFailure = true;
            if (calculated.has_value()) result.calculation = *calculated;
            result.status =
                NativeDamageCalculateRoundStatus::round_calculation_failed;
            return result;
        }
        result.calculation = *calculated;

        result.application = applyBattleRoundCasualties(result.calculation);
        if (!static_cast<bool>(result.application)) {
            if (!restoreGameLocalRandomSnapshot(*randomBefore)) {
                result.status =
                    NativeDamageCalculateRoundStatus::game_random_restore_failed;
                return result;
            }
            result.gameRandomRestoredAfterFailure = true;
            result.status =
                NativeDamageCalculateRoundStatus::casualty_application_failed;
            return result;
        }

        result.outcome = game::evaluateBattleRoundOutcome(
            mapRuntime_, battleBaseIndex);
        if (!static_cast<bool>(result.outcome)) {
            result.status =
                NativeDamageCalculateRoundStatus::outcome_unavailable_after_application;
            return result;
        }
        if (result.outcome.outcome ==
            game::BattleRoundOutcomeKind::defender_eliminated_requires_settlement) {
            result.status = NativeDamageCalculateRoundStatus::settlement_required;
            return result;
        }

        const auto transition = game::applyBattleRoundOutcomeBaseFlags(
            mapRuntime_, result.outcome);
        result.outcomeTransition = transition;
        if (!static_cast<bool>(transition)) {
            result.status =
                NativeDamageCalculateRoundStatus::outcome_transition_failed;
            return result;
        }

        result.status = NativeDamageCalculateRoundStatus::success;
        return result;
    }

    // Native calcSoldierPoint() reads both Game +0xA808 counters. The
    // value is unavailable until the Game/suspend owner supplies both words.
    [[nodiscard]] std::optional<std::int32_t> calcSoldierPoint() const noexcept {
        const auto& counters = bombItemRuntimeState_.rawFields().lossCounters;
        if (!counters.has_value()) return std::nullopt;
        return battle::calcSoldierPointFromCounters(*counters);
    }

    // Native calcTimePoint() counts every BASE_DATA row with
    // baseTypeIndex != -1 and combines it with the imported raw Game +0xA7FC.
    // Unknown Game scalar or incomplete base rows remain unavailable.
    [[nodiscard]] std::optional<std::int32_t> calcTimePoint() const noexcept {
        if (!state_.rawWordA7FC.has_value()) return std::nullopt;
        std::int32_t occupiedBaseCount = 0;
        for (std::size_t index = 0; index < game::kBaseCount; ++index) {
            const game::BaseRuntimeRecord* base =
                mapRuntime_.baseRuntime().base(static_cast<std::int32_t>(index));
            if (base == nullptr) return std::nullopt;
            if (base->baseTypeIndex != -1) ++occupiedBaseCount;
        }
        return battle::calcTimePointFromNativeInputs(
            *state_.rawWordA7FC, occupiedBaseCount);
    }

    // Mirrors toResultScene(): calculate time points first, then soldier
    // points, then perform the native 32-bit sum and result-tier calculation.
    // Unknown component inputs keep the complete Result projection unavailable.
    [[nodiscard]] std::optional<battle::NativeResultPointProjection>
    calcResultPointProjection() const noexcept {
        const auto timePoint = calcTimePoint();
        if (!timePoint.has_value()) return std::nullopt;
        const auto soldierPoint = calcSoldierPoint();
        if (!soldierPoint.has_value()) return std::nullopt;
        return battle::projectNativeResultPoints(*timePoint, *soldierPoint);
    }

    // Native Result time formatting uses the raw Game +0xA7FC value. Keep
    // this presentation-independent numeric pair separate from localized text.
    [[nodiscard]] std::optional<battle::NativeResultTimeParts>
    calcResultTimeParts() const noexcept {
        if (!state_.rawWordA7FC.has_value()) return std::nullopt;
        return battle::projectNativeResultTimeParts(*state_.rawWordA7FC);
    }

    // Restore only the fixed-prefix Game +0xA854 history. The process-18
    // Result tail is a different component and is not touched here.
    [[nodiscard]] bool restoreResultTierHistoryFromSuspendPayload(
        const game::GameSuspendPayload& payload,
        game::GameSuspendResultTierHistoryProjectionStatus* status = nullptr) noexcept {
        const auto projection =
            game::decodeGameSuspendResultTierHistoryProjection(payload, status);
        if (!projection.has_value()) return false;
        state_.resultTierHistoryA854 = projection->values;
        return true;
    }

    // Mirrors the conditional side effect in toResultScene(). The point
    // calculation remains available in every mode, but only Story mode
    // (A7E4 == 0) writes its tier to Game +0xA854[Game +0xA7E0].
    [[nodiscard]] std::optional<battle::NativeResultPointProjection>
    calcResultPointProjectionAndRecordStoryTier() noexcept {
        const auto projection = calcResultPointProjection();
        if (!projection.has_value()) return std::nullopt;
        if (state_.dialogExceptionValue != 0) return projection;
        if (!state_.mapIndexA7E0.has_value()) return std::nullopt;
        const std::int32_t mapIndex = *state_.mapIndexA7E0;
        if (mapIndex < 0 ||
            mapIndex >= static_cast<std::int32_t>(
                state_.resultTierHistoryA854.size())) {
            return std::nullopt;
        }
        state_.resultTierHistoryA854[static_cast<std::size_t>(mapIndex)] =
            projection->resultTier;
        return projection;
    }

    [[nodiscard]] game::OverrideMapRuntime& overrideMapRuntime() noexcept {
        return overrideMapRuntime_;
    }
    [[nodiscard]] const game::OverrideMapRuntime& overrideMapRuntime() const noexcept {
        return overrideMapRuntime_;
    }

    [[nodiscard]] game::OverrideMapRewriteRuntime& overrideMapRewriteRuntime() noexcept {
        return overrideMapRewriteRuntime_;
    }
    [[nodiscard]] const game::OverrideMapRewriteRuntime& overrideMapRewriteRuntime() const noexcept {
        return overrideMapRewriteRuntime_;
    }

    // Executes the already-decoded outer-suspend OverrideMap replay plan
    // through this engine's separate mapFill/mapReWrite owners. The native
    // sorted-base update remains an explicit host callback; no suspendLoad
    // path invokes this method automatically yet.
    [[nodiscard]] game::GameSuspendOverrideMapReplayExecutionResult
    executeSuspendOverrideMapReplay(
        const game::GameSuspendOverrideMapReplayPlan& plan,
        game::GameSuspendOverrideMapReplayHost& host) {
        return game::executeGameSuspendOverrideMapReplayPlan(
            plan, overrideMapRuntime_, overrideMapRewriteRuntime_, host);
    }

    // Convenience entry for a decoded outer GameSuspendPayload: reject
    // process/result branches without OverrideMap, otherwise build and execute
    // the replay plan against this engine's existing two portable owners.
    [[nodiscard]] game::GameSuspendOverrideMapReplayRestoreResult
    restoreSuspendOverrideMapFromPayload(
        const game::GameSuspendPayload& payload,
        game::GameSuspendOverrideMapReplayHost& host) {
        return game::executeGameSuspendOverrideMapReplayFromPayload(
            payload,
            overrideMapRuntime_,
            overrideMapRewriteRuntime_,
            host);
    }

    // Engine-owned payload overload: sorted-base refresh runs through this
    // engine's MapRouteRuntime after the two OverrideMap owners are replayed.
    // The external save/load owner must still supply the decoded payload.
    [[nodiscard]] game::GameSuspendOverrideMapReplayRestoreResult
    restoreSuspendOverrideMapFromPayload(
        const game::GameSuspendPayload& payload) {
        lastSuspendSortedBaseUpdateStatus_.reset();
        auto result = game::executeGameSuspendOverrideMapReplayFromPayload(
            payload,
            overrideMapRuntime_,
            overrideMapRewriteRuntime_,
            *this);
        result.sortedBaseUpdateStatus = lastSuspendSortedBaseUpdateStatus_;
        return result;
    }



    // GameStart(false) applies the confirmed native reset after
    // initState() and a successful LoadMapData(true). GameStart(true) leaves
    // all suspend-restored fields untouched.
    void applyNativeGameStart(bool resume) noexcept {
        if (!resume) {
            state_.rawWordA7F4 = 100;
            state_.activeStateIndexA7E8 =
                state_.activeStateIndexA7E8.value_or(0);
            state_.turnCountA7F8 = 0;
            state_.rawWordA7FC = 0;
            state_.stateLoopGateA850 = -1;
            state_.rawWordsA814 =
                std::array<std::int32_t, 5>{{0, 0, 0, 0, 0}};
            state_.rawWordAC3C = 0;
            state_.rawWordAC40 = 60;
            // initState() clears Game+A828 only outside Free selector 1 and
            // Network selector 5. Story (selector 0) therefore writes zero.
            if (state_.dialogExceptionValue != 1 &&
                state_.dialogExceptionValue != 5) {
                state_.rawByteA828 = std::uint8_t{0};
            }
            // GameStart(false) writes Game+A744=0. Keep it separate from
            // the displayed turn counter at A7F8.
            turnEndCountdownRuntime_.seedFromGameStart(false);
            // GameStart(false) performs std::fill(false) over all four
            // Game+A810 ruin flags.
            state_.ruinStateFlagsA810 =
                std::array<bool, 4>{{false, false, false, false}};
            pendingSetGameEndEventCheck_.reset();
            process9SetGameEndPhasePending_ = false;
            (void)bombItemRuntimeState_.setMatchArmyIndex(-1);
            (void)bombItemRuntimeState_.setLossCounters({{0, 0}});
        }
    }

    // Game::ArmyInit resets the owned row's +0x00/+0x04/+0x08 words. Its
    // separate Game +0xA800 write occurs only when that row is selected.
    void applyNativeArmyInit(std::int32_t armyIndex) noexcept {
        if (armyIndex < 0 ||
            armyIndex >= static_cast<std::int32_t>(
                game::kNativeArmyDataRecordCount)) {
            return;
        }
        (void)mapRuntime_.applyArmyInitPartialReset(
            static_cast<std::size_t>(armyIndex));
        if (bombItemRuntimeState_.rawFields().matchArmyIndex == armyIndex) {
            (void)bombItemRuntimeState_.setMatchArmyIndex(-1);
        }
    }

    // Mirrors the complete state-write tail of native updateGameEnd():
    // ArmyInit indices 0..29 in ascending order, Game +0xA890=0, then
    // process selector 11. Preflight every row so an incomplete portable
    // snapshot cannot be half-reset. Native updateGameEnd does not clear
    // Game +0xA698 or Game +0xABB8; preserve the stale Sally flag/index.
    [[nodiscard]] NativeUpdateGameEndResult
    applyNativeUpdateGameEnd() noexcept {
        NativeUpdateGameEndResult result{};
        for (std::size_t armySlot = 0;
             armySlot < game::kNativeArmyDataRecordCount; ++armySlot) {
            if (mapRuntime_.armyRoute(armySlot) == nullptr) {
                result.status = NativeUpdateGameEndStatus::missing_army_data_slot;
                result.firstMissingArmySlot = armySlot;
                return result;
            }
        }

        for (std::size_t armySlot = 0;
             armySlot < game::kNativeArmyDataRecordCount; ++armySlot) {
            applyNativeArmyInit(static_cast<std::int32_t>(armySlot));
            ++result.resetCount;
        }
        state_.rawWordA890 = 0;
        state_.processSelector = 11;
        result.status = NativeUpdateGameEndStatus::success;
        return result;
    }

    // Process 11 / updateFadeOut advances Game +0xA890 once per Game update.
    // The native routine holds while the incremented value is <= 38; at 39 it
    // routes to Result (18) when winner == active state, otherwise GameOver (19).
    // We require all three raw inputs rather than inventing a default route.
    [[nodiscard]] NativeFadeOutPassResult advanceNativeFadeOutPass() noexcept {
        NativeFadeOutPassResult result{};
        if (!state_.rawWordA890.has_value()) {
            result.status = NativeFadeOutStatus::progress_unavailable;
            return result;
        }
        if (!state_.stateLoopGateA850.has_value() ||
            *state_.stateLoopGateA850 == -1) {
            result.status = NativeFadeOutStatus::winner_unavailable;
            return result;
        }
        if (!state_.activeStateIndexA7E8.has_value() ||
            *state_.activeStateIndexA7E8 < 0 ||
            *state_.activeStateIndexA7E8 >=
                static_cast<std::int32_t>(game::kStateCount)) {
            result.status = NativeFadeOutStatus::active_state_unavailable;
            return result;
        }
        const std::int32_t before = *state_.rawWordA890;
        if (before == std::numeric_limits<std::int32_t>::max()) {
            result.status = NativeFadeOutStatus::progress_overflow;
            return result;
        }
        const std::int32_t after = before + 1;
        result.progressBefore = before;
        result.progressAfter = after;
        state_.rawWordA890 = after;
        if (after <= 38) {
            result.status = NativeFadeOutStatus::progressing;
            return result;
        }

        const bool activeStateWon =
            *state_.stateLoopGateA850 == *state_.activeStateIndexA7E8;
        const std::int32_t destination = activeStateWon ? 18 : 19;
        state_.processSelector = destination;
        result.destinationProcess = destination;
        result.status = activeStateWon
            ? NativeFadeOutStatus::result_route_selected
            : NativeFadeOutStatus::game_over_route_selected;
        return result;
    }

    // Raw Game globals used by the post-lava Bomb item stage. A live Game
    // adapter must hydrate/commit these projections from its owning snapshot.
    [[nodiscard]] game::BombItemRuntimeState& bombItemRuntimeState() noexcept {
        return bombItemRuntimeState_;
    }
    [[nodiscard]] const game::BombItemRuntimeState&
    bombItemRuntimeState() const noexcept {
        return bombItemRuntimeState_;
    }
    [[nodiscard]] game::SallyModeRuntimeState& sallyModeRuntimeState() noexcept {
        return sallyModeRuntimeState_;
    }
    [[nodiscard]] const game::SallyModeRuntimeState&
    sallyModeRuntimeState() const noexcept {
        return sallyModeRuntimeState_;
    }

    // Owned raw EventText records are available as the injected sink for
    // Script::messageScript/generalMessageScript handlers. Localization,
    // rendering and text-page animation remain presentation services.
    [[nodiscard]] script::ScriptEventTextRuntime& eventTextRuntime() noexcept {
        return eventTextRuntime_;
    }
    [[nodiscard]] const script::ScriptEventTextRuntime& eventTextRuntime() const noexcept {
        return eventTextRuntime_;
    }

    // Game::addEventText(int,int,int,int): only the first message in a dialog
    // scene calls EventText::show(mode,map) and switches process to 7. The
    // ScriptEventTextCommandHost imports Script::isSkipable before this append.
    void setSkipable(bool skipable) override {
        eventTextRuntime_.setSkipable(skipable);
    }
    void addEventText(
        const script::ScriptEventTextArguments& arguments) override {
        if (state_.processSelector != 7) {
            if (state_.mapIndexA7E0.has_value()) {
                eventTextRuntime_.show(
                    state_.dialogExceptionValue, *state_.mapIndexA7E0);
            }
            state_.processSelector = 7;
            state_.dialogModeA87C = 7;
        }
        eventTextRuntime_.addEventText(arguments);
    }

    [[nodiscard]] GameEngineGlobalsSnapshot copyNativeGameGlobals() const {
        return {
            state_,
            turnEndCountdownRuntime_.value(),
            bombItemRuntimeState_.rawFields(),
            sallyModeRuntimeState_.rawFields(),
            scriptEventSnapshot_,
            eventTextRuntime_.copyState(),
            overrideMapRuntime_.snapshot(),
            overrideMapRewriteRuntime_.snapshot(),
            copyGameLocalRandomSnapshot(),
            pendingSetGameEndEventCheck_,
            process9SetGameEndPhasePending_
        };
    }

    bool restoreNativeGameGlobals(
        const GameEngineGlobalsSnapshot& snapshot) {
        std::optional<battle::NativeMt19937> restoredGameRandom{};
        if (snapshot.gameLocalRandom.has_value()) {
            restoredGameRandom.emplace(0U);
            if (!restoredGameRandom->restore(*snapshot.gameLocalRandom)) {
                return false;
            }
        }
        state_ = snapshot.game;
        turnEndCountdownRuntime_.restoreSuspendValue(
            snapshot.turnEndCountdownA744);
        bombItemRuntimeState_.restoreRawFields(snapshot.bombItem);
        sallyModeRuntimeState_.restoreRawFields(snapshot.sallyMode);
        scriptEventSnapshot_ = snapshot.scriptEvents;
        eventTextRuntime_.restoreState(snapshot.eventText);
        overrideMapRuntime_.restoreSnapshot(snapshot.mapFillOverrides);
        overrideMapRewriteRuntime_.restoreSnapshot(snapshot.mapRewriteOverrides);
        gameLocalRandomEngine_ = std::move(restoredGameRandom);
        pendingSetGameEndEventCheck_ = snapshot.pendingSetGameEndEventCheck;
        process9SetGameEndPhasePending_ =
            snapshot.process9SetGameEndPhasePending;
        return true;
    }

    // The Script snapshot is deliberately bounded: it contains the exact
    // 16-slot reservation state and the loaded 30-byte event descriptors,
    // not the full embedded Script object or nested command/resource vectors.
    void restoreNativeScriptEventSnapshot(
        const script::ScriptEventRuntimeSnapshot& snapshot) {
        scriptEventSnapshot_ = snapshot;
    }

    [[nodiscard]] std::optional<script::ScriptEventRuntimeSnapshot>
    copyNativeScriptEventSnapshot() const {
        return scriptEventSnapshot_;
    }

    // Mirrors Script::RunStartScript against the engine-owned queue/deferred
    // state. No nested command is executed here; EventCtrl remains external.
    [[nodiscard]] std::optional<script::ScriptRunStartResult>
    runNativeScriptStart(
        const script::ScriptTutorialMessageHost* tutorialHost = nullptr) {
        if (!scriptEventSnapshot_.has_value()) {
            return std::nullopt;
        }
        script::ScriptEventQueueRuntime queue{};
        queue.restoreState(scriptEventSnapshot_->queue);
        const script::ScriptRunStartResult result =
            queue.runStartScript(state_.dialogExceptionValue, tutorialHost);
        if (result) {
            scriptEventSnapshot_->queue = queue.copyState();
        }
        return result;
    }

    // EventText::skipEnd is the release-inside action from the original Skip
    // Button. Game::updateDialog consumes the resulting +0xBE3 latch and enters
    // Game::skip; this composition keeps the latch observable for tests.
    void finishEventTextSkipButtonPress() noexcept {
        eventTextRuntime_.skipEnd();
        state_.eventTextSkipEndLatchBE3 = true;
    }

    [[nodiscard]] std::optional<script::ScriptSkipResult>
    runNativeScriptSkip(script::ScriptSkipExecutionHost& host) {
        if (!scriptEventSnapshot_.has_value()) {
            return std::nullopt;
        }
        return script::executeScriptSkip(*scriptEventSnapshot_, host);
    }

    // Game::skip() performs the EventText history step only while Game +0xA87C
    // equals 7, clears that mode, then always invokes Script::skip(). Restore
    // map-view coordinates are required only when Script has a real destination:
    // a -1 target is a native no-op, but it does not suppress the preceding
    // EventText::skip() history step.
    [[nodiscard]] std::optional<script::ScriptSkipResult>
    runNativeGameSkip(script::ScriptSkipExecutionHost& host) {
        // Game::updateDialog consumes EventText::skipEnd's +0xBE3 latch before
        // entering Game::skip. Keep it separate from +0xA87C dialog mode.
        state_.eventTextSkipEndLatchBE3 = false;
        // Game::skip calls EventText::skip first when dialog mode 7 is active,
        // clears that mode, and only then calls Script::skip unconditionally.
        // The EventText step therefore remains observable even when this
        // portable runtime has not imported a Script snapshot yet.
        if (state_.dialogModeA87C.has_value() &&
            *state_.dialogModeA87C == 7) {
            (void)eventTextRuntime_.skipToNextRecord();
            state_.dialogModeA87C = 0;
        }
        return runNativeScriptSkip(host);
    }

    // Performs one bounded native ScriptFunc dispatch step. The injected host
    // executes only command handlers actually implemented by the portable
    // integration; return-zero handlers receive the native common cursor +1.
    [[nodiscard]] std::optional<script::ScriptFuncStepResult>
    runNativeScriptFuncStep(script::ScriptCommandExecutionHost* host = nullptr) {
        if (!scriptEventSnapshot_.has_value()) {
            return std::nullopt;
        }
        return script::runScriptFuncStep(*scriptEventSnapshot_, host);
    }

    // Builds the expression sources from the same authoritative Game and
    // MapRoute owners used by runtime EventCheck. Script type-6 slots are
    // copied from the current Script snapshot, not from stale host input.
    // Build the exact BASE_DATA soldier words, STATE_DATA team indexes,
    // Game Sally globals and current ARMY_DATA +0x08 rows used by
    // substituteScript. Only BASE_DATA +0x18 is known from a Free Map seed;
    // soldier slots 0..3 require the imported complete raw BASE_DATA image.
    [[nodiscard]] script::ScriptSubstituteInputs
    currentScriptSubstituteInputs() const {
        script::ScriptSubstituteInputs inputs{};
        const bool fullBaseSnapshot =
            mapRuntime_.hasNativeBaseDataSnapshot();
        for (std::size_t baseIndex = 0;
             baseIndex < game::kBaseCount;
             ++baseIndex) {
            const game::BaseRuntimeRecord* base =
                mapRuntime_.baseRuntime().base(
                    static_cast<std::int32_t>(baseIndex));
            if (base == nullptr) continue;
            inputs.baseOwnerStateIndices[baseIndex] =
                static_cast<std::int32_t>(base->ownerStateIndex);
            for (std::size_t slot = 0;
                 slot < game::kBaseSoldierSlotCount;
                 ++slot) {
                if (slot != 4u && !fullBaseSnapshot) continue;
                inputs.baseSoldierCounts[baseIndex][slot] =
                    base->soldierCounts[slot];
            }
        }

        for (std::size_t stateIndex = 0;
             stateIndex < game::kStateCount;
             ++stateIndex) {
            inputs.stateTeamIndices[stateIndex] =
                mapRuntime_.stateDataRuntime().teamIndex(
                    static_cast<std::int32_t>(stateIndex));
        }

        const auto& sally = sallyModeRuntimeState_.rawFields();
        inputs.activeStateIndex = sally.activeStateIndex;
        inputs.selectedBaseIndex = sally.selectedBaseIndex;
        inputs.sallyModeFlag = sally.modeFlag;
        inputs.provisionalArmyIndex = sally.provisionalArmyIndex;

        for (std::size_t armyIndex = 0;
             armyIndex < game::kNativeArmyDataRecordCount;
             ++armyIndex) {
            const game::ArmyRouteState* army =
                mapRuntime_.armyRoute(armyIndex);
            if (army != nullptr) {
                inputs.armySoldierCounts[armyIndex] = army->soldierCount;
            }
        }
        return inputs;
    }

    [[nodiscard]] script::ScriptExpressionVariableInputs
    currentScriptExpressionVariableInputs() {
        script::ScriptExpressionVariableInputs inputs{};
        if (scriptEventSnapshot_.has_value()) {
            inputs.scriptSubstitutionSlots =
                scriptEventSnapshot_->scriptSubstitutionSlots;
        }
        const auto eventArmyIndexA800 =
            bombItemRuntimeState_.rawFields().matchArmyIndex;
        inputs.eventArmyIndexA800 = eventArmyIndexA800;
        if (eventArmyIndexA800.has_value() &&
            *eventArmyIndexA800 >= 0 &&
            *eventArmyIndexA800 <
                static_cast<std::int32_t>(game::kNativeArmyDataRecordCount)) {
            const game::ArmyRouteState* eventArmy = mapRuntime_.armyRoute(
                static_cast<std::size_t>(*eventArmyIndexA800));
            if (eventArmy != nullptr) {
                inputs.eventArmyArguments[0] = eventArmy->ownerStateIndex;
                inputs.eventArmyArguments[1] = eventArmy->soldierCount;
                inputs.eventArmyArguments[2] = eventArmy->nextBaseIndex;
            }
        }
        inputs.turnCountA7F8 = state_.turnCountA7F8;
        inputs.scriptTimerValueA714 = state_.scriptTimerValueA714;
        inputs.aliveStateCount = script::evaluateGetAliveStateCount(
            state_.enteredStateMaskA7EC, state_.ruinStateFlagsA810);
        inputs.neutralBaseCount = mapRuntime_.neutralBaseCount();
        inputs.soldierCountByExpressionArgument[0] =
            mapRuntime_.nativeGetSoldierCount(-1);
        for (std::size_t stateIndex = 0;
             stateIndex < game::kStateCount;
             ++stateIndex) {
            inputs.baseCountByState[stateIndex] =
                mapRuntime_.baseCountForState(
                    static_cast<std::int32_t>(stateIndex));
            inputs.soldierCountByExpressionArgument[stateIndex + 1u] =
                mapRuntime_.nativeGetSoldierCount(
                    static_cast<std::int32_t>(stateIndex));
            inputs.teamIndexByState[stateIndex] =
                mapRuntime_.stateDataRuntime().teamIndex(
                    static_cast<std::int32_t>(stateIndex));
            inputs.generalIndexByState[stateIndex] =
                state_.stateGeneralIdsA14[stateIndex].has_value()
                    ? state_.stateGeneralIdsA14[stateIndex]
                    : mapRuntime_.stateDataRuntime().generalIndex(
                          static_cast<std::int32_t>(stateIndex));
        }
        return inputs;
    }

    // Coordinates the native ScriptFunc → MessageFunc → conditional
    // SelectFunc → Shake/MapScroll/Effect/Fade/Tone EventCtrl sequence against
    // the engine-owned Script snapshot. Individual command/update effects stay
    // injected services.
    [[nodiscard]] std::optional<script::ScriptEventControllerResult>
    runNativeEventCtrl(
        script::ScriptCommandExecutionHost& commandHost,
        script::ScriptEventControllerServices& services,
        std::size_t maxSynchronousSteps =
            script::kDefaultScriptFuncSynchronousStepBudget,
        script::ScriptSentenceEndingHost* sentenceEndingHost = nullptr,
        script::ScriptEventFlagPersistenceHost* flagPersistenceHost = nullptr,
        script::ScriptCommonRandomHost* commonRandomHost = nullptr) {
        if (!scriptEventSnapshot_.has_value()) {
            return std::nullopt;
        }
        lastNativeExpressionAction3Error_.reset();
        nativeExpressionAction3Results_.clear();
        nativeExpressionAction3Results_.reserve(maxSynchronousSteps);

        class EngineEventCtrlServices final
            : public script::ScriptEventControllerServices {
        public:
            EngineEventCtrlServices(
                GameEngineRuntime& runtime,
                script::ScriptEventControllerServices& downstream)
                : runtime_(runtime), downstream_(downstream) {}

            void endEventScene(
                script::ScriptEventRuntimeSnapshot& snapshot) override {
                // ScriptFuncEnd's confirmed local effect is EventText::end().
                // Other Game dialog-mode and presentation effects remain host-owned.
                runtime_.eventTextRuntime().end();
                runtime_.state().dialogModeA87C = 0;
                downstream_.endEventScene(snapshot);
            }
            void messageFunc(
                script::ScriptEventRuntimeSnapshot& snapshot) override {
                downstream_.messageFunc(snapshot);
            }
            void selectFunc(
                script::ScriptEventRuntimeSnapshot& snapshot) override {
                downstream_.selectFunc(snapshot);
            }
            void shakeFunc(
                script::ScriptEventRuntimeSnapshot& snapshot) override {
                downstream_.shakeFunc(snapshot);
            }
            void mapScrollFunc(
                script::ScriptEventRuntimeSnapshot& snapshot) override {
                downstream_.mapScrollFunc(snapshot);
            }
            void effectFunc(
                script::ScriptEventRuntimeSnapshot& snapshot) override {
                downstream_.effectFunc(snapshot);
            }
            void fadeFunc(
                script::ScriptEventRuntimeSnapshot& snapshot) override {
                downstream_.fadeFunc(snapshot);
            }
            void toneFunc(
                script::ScriptEventRuntimeSnapshot& snapshot) override {
                downstream_.toneFunc(snapshot);
            }

        private:
            GameEngineRuntime& runtime_;
            script::ScriptEventControllerServices& downstream_;
        };

        script::ScriptSkipTargetCommandHost skipTargetHost;
        script::ScriptWaitCommandHost waitCommandHost;
        script::ScriptSentenceCommandHost sentenceCommandHost(
            state_.dialogExceptionValue, state_.mapIndexA7E0,
            sentenceEndingHost);
        script::ScriptEventFlagCommandHost flagCommandHost(
            flagPersistenceHost);
        script::ScriptIfCommandHost ifCommandHost;
        script::ScriptMapFillCommandHost mapFillCommandHost(
            overrideMapRuntime_, state_.mapIndexA7E0);
        script::ScriptExpressionVariableInputs expressionInputs =
            currentScriptExpressionVariableInputs();

        class EngineExpressionAction3RuntimeHost final
            : public script::ScriptExpressionAction3RuntimeHost {
        public:
            explicit EngineExpressionAction3RuntimeHost(
                GameEngineRuntime& runtime) noexcept
                : runtime_(runtime) {}

            [[nodiscard]] bool applyExpressionSelector3(
                std::int32_t stateIndex,
                std::int32_t expectedOldTeam,
                std::int32_t newTeam) noexcept override {
                if (stateIndex < 0 ||
                    stateIndex >= static_cast<std::int32_t>(game::kStateCount)) {
                    return false;
                }
                const auto currentTeam =
                    runtime_.mapRuntime().stateDataRuntime().teamIndex(stateIndex);
                if (!currentTeam.has_value() ||
                    *currentTeam != expectedOldTeam) {
                    return false;
                }

                game::BetrayFuncResult result =
                    runtime_.mapRuntime().applyExpressionSelector3(
                        stateIndex,
                        newTeam,
                        runtime_.state().enteredStateMaskA7EC,
                        runtime_.sallyModeRuntimeState(),
                        runtime_.bombItemRuntimeState().rawFields().matchArmyIndex);
                runtime_.nativeExpressionAction3Results_.push_back(
                    std::move(result));
                const game::BetrayFuncResult& committed =
                    runtime_.nativeExpressionAction3Results_.back();
                if (!committed) return false;

                // MapRouteRuntime stages this Game-owned scalar alongside its
                // ARM-derived ArmyInit requests; keep +0xA800 in its own owner.
                if (committed.matchArmyIndexA800After.has_value()) {
                    (void)runtime_.bombItemRuntimeState().setMatchArmyIndex(
                        *committed.matchArmyIndexA800After);
                }
                return true;
            }

            void refreshExpressionVariableInputs(
                script::ScriptExpressionVariableInputs& inputs) override {
                inputs = runtime_.currentScriptExpressionVariableInputs();
            }

        private:
            GameEngineRuntime& runtime_;
        } expressionAction3RuntimeHost(*this);
        script::ScriptExpressionAction3CommandHost expressionAction3Host(
            expressionInputs, expressionAction3RuntimeHost, commonRandomHost);

        class EngineExpressionAction4RuntimeHost final
            : public script::ScriptExpressionAction4RuntimeHost {
        public:
            explicit EngineExpressionAction4RuntimeHost(
                GameEngineRuntime& runtime) noexcept
                : runtime_(runtime) {}

            [[nodiscard]] bool setStateGeneralIndex(
                std::int32_t stateIndex, std::int32_t value) noexcept override {
                if (stateIndex < 0 ||
                    stateIndex >= static_cast<std::int32_t>(game::kStateCount)) {
                    return false;
                }
                if (!runtime_.mapRuntime().stateDataRuntime().setGeneralIndex(
                        stateIndex, value)) {
                    return false;
                }
                runtime_.state().stateGeneralIdsA14[
                    static_cast<std::size_t>(stateIndex)] = value;
                return true;
            }

            void refreshExpressionVariableInputs(
                script::ScriptExpressionVariableInputs& inputs) override {
                inputs = runtime_.currentScriptExpressionVariableInputs();
            }

        private:
            GameEngineRuntime& runtime_;
        } expressionAction4RuntimeHost(*this);
        script::ScriptExpressionAction4CommandHost expressionAction4Host(
            expressionInputs, expressionAction4RuntimeHost, commonRandomHost);

        class EngineExpressionAction5RuntimeHost final
            : public script::ScriptExpressionAction5RuntimeHost {
        public:
            explicit EngineExpressionAction5RuntimeHost(
                GameEngineRuntime& runtime) noexcept
                : runtime_(runtime) {}

            [[nodiscard]] std::optional<std::int32_t>
            currentEventArmyIndex() const noexcept override {
                return runtime_.bombItemRuntimeState().rawFields().matchArmyIndex;
            }

            [[nodiscard]] std::optional<script::ScriptExpressionAction5ArmyWords>
            armyRecordRawWords(std::size_t armyIndex) const noexcept override {
                return runtime_.mapRuntime().armyRecordRawWords(armyIndex);
            }

            [[nodiscard]] std::optional<std::int32_t>
            nativeGetSoldierCount(std::int32_t ownerStateIndex) const noexcept override {
                return runtime_.mapRuntime().nativeGetSoldierCount(ownerStateIndex);
            }

            [[nodiscard]] bool commitArmyMutation(
                std::size_t armyIndex,
                const script::ScriptExpressionAction5ArmyWords& words,
                bool initializeArmy) noexcept override {
                if (armyIndex >= game::kNativeArmyDataRecordCount ||
                    runtime_.bombItemRuntimeState().rawFields().matchArmyIndex !=
                        static_cast<std::int32_t>(armyIndex) ||
                    runtime_.mapRuntime().armyRoute(armyIndex) == nullptr) {
                    return false;
                }

                // Validate the full reservation key before writing the row.
                // completeRouteSegment then has no remaining failure branch:
                // it clears only the selected source/direction/owner bit.
                if (initializeArmy &&
                    (words[0] < 0 ||
                     words[0] >= static_cast<std::int32_t>(game::kStateCount) ||
                     words[3] < 0 ||
                     words[3] >= static_cast<std::int32_t>(game::kBaseCount) ||
                     words[4] < 0 ||
                     words[4] >= static_cast<std::int32_t>(
                         game::kDirectionReservationCount))) {
                    return false;
                }

                if (!runtime_.mapRuntime().restoreArmyRecordRawWords(
                        armyIndex, words)) {
                    return false;
                }
                if (initializeArmy) {
                    const auto released =
                        runtime_.mapRuntime().completeRouteSegment(armyIndex);
                    if (!released.has_value() ||
                        *released != game::ArmyRouteOperationStatus::success) {
                        return false;
                    }
                    runtime_.applyNativeArmyInit(
                        static_cast<std::int32_t>(armyIndex));
                }
                return true;
            }

            void refreshExpressionVariableInputs(
                script::ScriptExpressionVariableInputs& inputs) override {
                inputs = runtime_.currentScriptExpressionVariableInputs();
            }

        private:
            GameEngineRuntime& runtime_;
        } expressionAction5RuntimeHost(*this);

        script::ScriptExpressionAction5CommandHost expressionAction5Host(
            expressionInputs, expressionAction5RuntimeHost, commonRandomHost);
        script::ScriptExpressionAction6CommandHost expressionAction6Host(
            expressionInputs, commonRandomHost);
        const script::ScriptSubstituteInputs substituteInputs =
            currentScriptSubstituteInputs();
        script::ScriptSubstituteCommandHost substituteCommandHost(
            substituteInputs);
        script::ScriptEventTextCommandRouter router(
            state_.stateGeneralIdsA14, *this, commandHost,
            &skipTargetHost, &waitCommandHost, &sentenceCommandHost,
            &flagCommandHost, &expressionAction6Host,
            &substituteCommandHost, &expressionAction5Host,
            &expressionAction4Host, &expressionAction3Host,
            &mapFillCommandHost, &ifCommandHost);
        EngineEventCtrlServices engineServices(*this, services);
        auto result = script::runScriptEventController(
            *scriptEventSnapshot_, router, engineServices,
            maxSynchronousSteps);
        const script::ScriptEventFlagCommandError flagError =
            router.lastFlagCommandError();
        if (flagError == script::ScriptEventFlagCommandError::none) {
            lastNativeEventFlagCommandError_.reset();
        } else {
            lastNativeEventFlagCommandError_ = flagError;
        }
        lastNativeExpressionAction3Error_ =
            router.lastExpressionAction3Error();
        lastNativeExpressionAction4Error_ =
            router.lastExpressionAction4Error();
        lastNativeExpressionAction5Error_ =
            router.lastExpressionAction5Error();
        lastNativeExpressionAction6Error_ =
            router.lastExpressionAction6Error();
        lastNativeSubstituteCommandError_ =
            router.lastSubstituteCommandError();
        lastNativeMapFillCommandError_.reset();
        if (mapFillCommandHost.lastError() !=
            script::ScriptMapFillCommandError::none) {
            lastNativeMapFillCommandError_ = mapFillCommandHost.lastError();
        }
        lastNativeMapFillCommandResult_ = mapFillCommandHost.lastResult();
        return result;
    }

    [[nodiscard]] const std::optional<script::ScriptEventControllerResult>&
    lastNativeEventCtrlResult() const noexcept {
        return lastNativeEventCtrlResult_;
    }

    // Retains the exact reason an opcode-4 mutation could not complete its
    // SaveData::Skip tail; callers need not infer it from the generic
    // ScriptFunc command-handler-unavailable status.
    [[nodiscard]] const std::optional<script::ScriptEventFlagCommandError>&
    lastNativeEventFlagCommandError() const noexcept {
        return lastNativeEventFlagCommandError_;
    }

    [[nodiscard]] const std::optional<script::ScriptExpressionAction3Error>&
    lastNativeExpressionAction3Error() const noexcept {
        return lastNativeExpressionAction3Error_;
    }

    // Retains every selector-3 projection produced in this synchronous
    // EventCtrl pass; multiple nested commands must not drop earlier requests.
    [[nodiscard]] const std::vector<game::BetrayFuncResult>&
    nativeExpressionAction3Results() const noexcept {
        return nativeExpressionAction3Results_;
    }

    [[nodiscard]] const game::BetrayFuncResult*
    lastNativeExpressionAction3Result() const noexcept {
        return nativeExpressionAction3Results_.empty()
            ? nullptr : &nativeExpressionAction3Results_.back();
    }

    [[nodiscard]] const std::optional<script::ScriptExpressionAction4Error>&
    lastNativeExpressionAction4Error() const noexcept {
        return lastNativeExpressionAction4Error_;
    }

    [[nodiscard]] const std::optional<script::ScriptExpressionAction5Error>&
    lastNativeExpressionAction5Error() const noexcept {
        return lastNativeExpressionAction5Error_;
    }

    [[nodiscard]] const std::optional<script::ScriptExpressionAction6Error>&
    lastNativeExpressionAction6Error() const noexcept {
        return lastNativeExpressionAction6Error_;
    }

    [[nodiscard]] const std::optional<script::ScriptSubstituteCommandError>&
    lastNativeSubstituteCommandError() const noexcept {
        return lastNativeSubstituteCommandError_;
    }

    [[nodiscard]] const std::optional<script::ScriptMapFillCommandError>&
    lastNativeMapFillCommandError() const noexcept {
        return lastNativeMapFillCommandError_;
    }
    [[nodiscard]] const std::optional<game::OverrideMapRuntimeResult>&
    lastNativeMapFillCommandResult() const noexcept {
        return lastNativeMapFillCommandResult_;
    }

    // EventCheck's Game-owned inputs come from this engine's existing raw
    // globals. IsEventAppear and type-2/3 predicates remain required host calls.
    [[nodiscard]] script::ScriptEventCheckResult runScriptEventCheck(
        const script::ScriptEventCheckRequest& request,
        const script::ScriptEventPredicateHost& host) {
        script::ScriptEventCheckResult unavailable{};
        if (!scriptEventSnapshot_.has_value()) {
            unavailable.status =
                script::ScriptEventCheckStatus::script_snapshot_unavailable;
            return unavailable;
        }

        auto descriptors = script::decodeScriptEventDescriptorTable(
            scriptEventSnapshot_->descriptorTable);
        script::ScriptEventRuntime runtime{};
        runtime.queue().restoreState(scriptEventSnapshot_->queue);

        script::ScriptEventCheckRequest nativeRequest = request;
        nativeRequest.dialogExceptionValue = state_.dialogExceptionValue;
        nativeRequest.hasWinner = state_.stateLoopGateA850.has_value()
            ? std::optional<bool>{*state_.stateLoopGateA850 != -1}
            : std::nullopt;
        nativeRequest.turnCount = state_.turnCountA7F8;
        nativeRequest.timerFlags = state_.scriptTimerFlagsA710;
        nativeRequest.timerValue = state_.scriptTimerValueA714;

        script::ScriptEventMainHeadBaseIndices mainHeadBaseIndices{};
        for (std::size_t stateIndex = 0;
             stateIndex < game::kStateCount;
             ++stateIndex) {
            mainHeadBaseIndices[stateIndex] =
                mapRuntime_.stateDataRuntime().mainHeadBaseIndex(
                    static_cast<std::int32_t>(stateIndex));
        }

        script::ScriptEventBasePredicateInputs basePredicateInputs{};
        for (std::size_t baseIndex = 0;
             baseIndex < game::kBaseCount;
             ++baseIndex) {
            const game::BaseRuntimeRecord* base =
                mapRuntime_.baseRuntime().base(
                    static_cast<std::int32_t>(baseIndex));
            if (base != nullptr) {
                basePredicateInputs.ownerStateIndices[baseIndex] =
                    static_cast<std::int32_t>(base->ownerStateIndex);
                basePredicateInputs.baseTypeIndices[baseIndex] =
                    static_cast<std::int32_t>(base->baseTypeIndex);
            }
        }

        const auto itemInventories =
            mapRuntime_.stateDataRuntime().copyItemInventorySnapshot();
        const script::ScriptExpressionVariableInputs expressionVariables =
            currentScriptExpressionVariableInputs();
        nativeRequest.enteredStateMaskA7EC = state_.enteredStateMaskA7EC;
        nativeRequest.teamIndexByState = expressionVariables.teamIndexByState;
        for (std::size_t stateIndex = 0;
             stateIndex < game::kStateCount;
             ++stateIndex) {
            nativeRequest.soldierCountByState[stateIndex] =
                expressionVariables.soldierCountByExpressionArgument[
                    stateIndex + 1u];
        }
        auto result = runtime.eventCheck(
            descriptors, nativeRequest, host, &scriptEventSnapshot_->eventFlags,
            state_.enteredStateMaskA7EC, &mainHeadBaseIndices,
            &basePredicateInputs,
            itemInventories.has_value() ? &*itemInventories : nullptr,
            &expressionVariables);

        // CheckAreaEvent writes Game +0xA800 on a successful type-3 match,
        // before EventCheck performs hasWinner/ReserveScript. Therefore keep
        // this side effect even when the matched event is suppressed later.
        if (request.eventType == 3 && result.matchedEventIndex.has_value()) {
            (void)bombItemRuntimeState_.setMatchArmyIndex(request.predicateValue);
        }

        // Native CheckTimerEvent may mutate +0x22/+0x24 before the subsequent
        // hasWinner/ReserveScript gate. Commit those bytes even for winner or
        // queue-full outcomes, while retaining every other raw descriptor byte.
        if (!script::commitScriptEventDescriptorTable(
                scriptEventSnapshot_->descriptorTable, descriptors)) {
            result.status =
                script::ScriptEventCheckStatus::descriptor_commit_failed;
            return result;
        }
        scriptEventSnapshot_->queue = runtime.queue().copyState();
        return result;
    }

    // SetGameEnd: for each entered faction that has not already been marked
    // ruined, query native GetSoldier. A zero total writes A810 before polling
    // ExtraEvent selectors 4 then 7. If a reservation fails after that write,
    // retain a sidecar continuation so the next Game::update resumes the exact
    // failed selector instead of skipping the now-ruined faction.
    [[nodiscard]] NativeSetGameEndResult runNativeSetGameEndPass(
        const script::ScriptEventPredicateHost& host) {
        NativeSetGameEndResult result{};
        if (!state_.enteredStateMaskA7EC.has_value()) {
            result.status =
                NativeSetGameEndStatus::entered_state_mask_unavailable;
            return result;
        }
        if (!state_.ruinStateFlagsA810.has_value()) {
            result.status = NativeSetGameEndStatus::ruin_flags_unavailable;
            return result;
        }

        auto& ruinFlags = *state_.ruinStateFlagsA810;
        const auto accepted = [](script::ScriptEventCheckStatus status) {
            return status == script::ScriptEventCheckStatus::reserved_active ||
                   status == script::ScriptEventCheckStatus::queued ||
                   status == script::ScriptEventCheckStatus::not_found ||
                   status == script::ScriptEventCheckStatus::winner_present;
        };
        const auto runSelector = [&](std::size_t stateIndex,
                                     std::int32_t selector) {
            NativeSetGameEndPendingEventCheck pending{};
            pending.stateIndex = static_cast<std::int32_t>(stateIndex);
            pending.selector = selector;
            pendingSetGameEndEventCheck_ = pending;

            script::ScriptEventCheckRequest request{};
            request.eventType = 4;
            request.descriptorSelector = selector;
            request.predicateValue = selector == 4
                ? static_cast<std::int32_t>(stateIndex) : 0;
            request.auxiliaryValue = 0;
            const auto eventCheck = runScriptEventCheck(request, host);
            auto& stateResult = result.states[stateIndex];
            if (selector == 4) {
                stateResult.selector4EventCheck = eventCheck;
            } else {
                stateResult.selector7EventCheck = eventCheck;
            }
            // Type-4 ExtraEvent has no CheckTimerEvent +0x24 mutation.
            // A retry that now finds no matching descriptor is a completed
            // EventCheck outcome; queue saturation itself is handled by the
            // native ReserveScript direct-activation fallback.

            const bool eventCheckCompleted = accepted(eventCheck.status);
            if (!eventCheckCompleted) {
                result.status = NativeSetGameEndStatus::event_check_failed;
                result.failedStateIndex =
                    static_cast<std::int32_t>(stateIndex);
                result.failedSelector = selector;
                return false;
            }

            if (selector == 4) {
                pending.selector = 7;
                pendingSetGameEndEventCheck_ = pending;
            } else {
                pendingSetGameEndEventCheck_.reset();
            }
            return true;
        };

        std::size_t firstStateToCheck = 0u;
        if (pendingSetGameEndEventCheck_.has_value()) {
            const auto pending = *pendingSetGameEndEventCheck_;
            if (pending.stateIndex < 0 ||
                pending.stateIndex >=
                    static_cast<std::int32_t>(game::kStateCount) ||
                (pending.selector != 4 && pending.selector != 7)) {
                result.status = NativeSetGameEndStatus::event_check_failed;
                result.failedStateIndex = pending.stateIndex;
                result.failedSelector = pending.selector;
                return result;
            }
            const auto stateIndex =
                static_cast<std::size_t>(pending.stateIndex);
            const std::uint32_t stateBit =
                std::uint32_t{1} << static_cast<std::uint32_t>(stateIndex);
            if (((*state_.enteredStateMaskA7EC & stateBit) == 0u) ||
                !ruinFlags[stateIndex]) {
                result.status = NativeSetGameEndStatus::event_check_failed;
                result.failedStateIndex = pending.stateIndex;
                result.failedSelector = pending.selector;
                return result;
            }

            auto& stateResult = result.states[stateIndex];
            stateResult.entered = true;
            stateResult.alreadyRuined = true;
            if (pending.selector == 4 &&
                !runSelector(stateIndex, 4)) {
                return result;
            }
            // If selector 4 was already accepted on an earlier frame, retry
            // only selector 7; never enqueue the successful selector twice.
            if (!runSelector(stateIndex, 7)) {
                return result;
            }
            firstStateToCheck = stateIndex + 1u;
        }

        for (std::size_t stateIndex = firstStateToCheck;
             stateIndex < game::kStateCount;
             ++stateIndex) {
            auto& stateResult = result.states[stateIndex];
            const std::uint32_t stateBit =
                std::uint32_t{1} << static_cast<std::uint32_t>(stateIndex);
            stateResult.entered =
                (*state_.enteredStateMaskA7EC & stateBit) != 0u;
            stateResult.alreadyRuined = ruinFlags[stateIndex];
            if (!stateResult.entered || stateResult.alreadyRuined) {
                continue;
            }

            const auto soldiers = mapRuntime_.nativeGetSoldierCount(
                static_cast<std::int32_t>(stateIndex));
            if (!soldiers.has_value()) {
                result.status = NativeSetGameEndStatus::soldier_total_unavailable;
                result.failedStateIndex =
                    static_cast<std::int32_t>(stateIndex);
                return result;
            }
            stateResult.soldierCount = *soldiers;
            if (*soldiers != 0) {
                continue;
            }

            ruinFlags[stateIndex] = true;
            ++result.newlyRuinedStateCount;

            if (!runSelector(stateIndex, 4)) {
                return result;
            }
            // A successful selector 4 advances the continuation to selector 7.
            if (!runSelector(stateIndex, 7)) {
                return result;
            }
        }

        result.status = NativeSetGameEndStatus::success;
        return result;
    }

    [[nodiscard]] game::GameTurnCountdownRuntime&
    turnEndCountdownRuntime() noexcept {
        return turnEndCountdownRuntime_;
    }
    [[nodiscard]] const game::GameTurnCountdownRuntime&
    turnEndCountdownRuntime() const noexcept {
        return turnEndCountdownRuntime_;
    }

    // Runs the caller-driven TurnEndFunc coordinator against this engine's
    // owned MapRouteRuntime and +0xA744 countdown. The host still owns logical
    // turn-end, complete ARMY_DATA speed refresh, Script write/EventCheck and
    // network send callbacks.
    [[nodiscard]] game::TurnEndFuncPassResult runTurnEndFuncPass(
        bool networkIsServer,
        const game::TurnEndFuncScriptRawFields& scriptRaw,
        game::TurnEndFuncHost& host) {
        return game::runTurnEndFuncPass(
            mapRuntime_,
            turnEndCountdownRuntime_,
            state_.dialogExceptionValue,
            networkIsServer,
            scriptRaw,
            host);
    }

    // Run logical turnEnd() from this engine's owned Game globals, map tables,
    // Bomb and Sally projections. The external host supplies only real Script,
    // audio, BombAnimation, Bombard and PopupSetIn services.
    [[nodiscard]] game::LogicalTurnEndResult runLogicalTurnEnd(
        battle::NativeBattleSlice slice,
        game::LogicalTurnEndHost& host)
    {
        game::LogicalTurnEndGameFields gameFields{
            state_.turnCountA7F8,
            state_.stateLoopGateA850,
            state_.enteredStateMaskA7EC,
            state_.dialogExceptionValue
        };
        class NativeCannonTurnEndBridge final
            : public game::LogicalTurnEndHost {
        public:
            NativeCannonTurnEndBridge(
                GameEngineRuntime& runtime,
                game::LogicalTurnEndHost& downstream) noexcept
                : runtime_(runtime), downstream_(downstream) {}

            void playSoundEffect(std::int32_t effectIndex) override {
                downstream_.playSoundEffect(effectIndex);
            }

            void eventCheck(
                std::int32_t eventType,
                std::int32_t selector,
                std::int32_t argument3,
                std::int32_t argument4) override {
                downstream_.eventCheck(
                    eventType, selector, argument3, argument4);
            }

            void ensureBombAnimationTextureLoaded() override {
                downstream_.ensureBombAnimationTextureLoaded();
            }

            void setBombAnimationPositions(
                const std::array<game::BombAnimationPositionRequest,
                                 game::kStateCount>& positions,
                std::size_t count) override {
                downstream_.setBombAnimationPositions(positions, count);
            }

            void playBombAnimation() override {
                downstream_.playBombAnimation();
            }

            void turnEndBombard(game::MapRouteRuntime& mapRuntime) override {
                const auto cannonResult =
                    runtime_.runNativeCannonTurnEndTargetPass();
                if (cannonResult) {
                    downstream_.turnEndBombard(mapRuntime);
                }
            }

            [[nodiscard]] bool turnEndBombardSucceeded() const noexcept override {
                const auto& result =
                    runtime_.lastNativeCannonTurnEndResult();
                return result.has_value() && static_cast<bool>(*result);
            }

            void popupSetIn(
                std::int32_t popupType,
                std::int32_t baseIndex,
                std::int32_t stateIndex) override {
                downstream_.popupSetIn(popupType, baseIndex, stateIndex);
            }

        private:
            GameEngineRuntime& runtime_;
            game::LogicalTurnEndHost& downstream_;
        } cannonBridge(*this, host);

        auto result = game::runLogicalTurnEnd(
            mapRuntime_,
            gameFields,
            bombItemRuntimeState_,
            sallyModeRuntimeState_,
            slice,
            cannonBridge);
        // turnEnd() increments +0xA7F8 before the unconditional Bombard/Fort/
        // Gold-Mine tail. Preserve that write even if a later host phase fails.
        state_.turnCountA7F8 = gameFields.turnCountA7F8;
        return result;
    }

    // Native setProcess accepts 0..23, although GameScene's switch dispatches
    // only 0..22. Preserve that distinction instead of silently tightening it.
    [[nodiscard]] ProcessSelectorStatus setProcessSelector(
        std::int32_t process) noexcept {
        if (process < 0 || process > kNativeSetProcessLast) {
            return ProcessSelectorStatus::out_of_range;
        }
        state_.processSelector = process;
        return ProcessSelectorStatus::success;
    }

    // A handler is registered only when its process implementation exists.
    // In particular, an absent handler is reported, never treated as success.
    [[nodiscard]] bool registerProcessHandler(
        std::int32_t process,
        ProcessHandler handler) {
        if (process < 0 || process > kNativeProcessDispatchLast || !handler) {
            return false;
        }
        processHandlers_[static_cast<std::size_t>(process)] = std::move(handler);
        return true;
    }

    [[nodiscard]] bool unregisterProcessHandler(
        std::int32_t process) noexcept {
        if (process < 0 || process > kNativeProcessDispatchLast) {
            return false;
        }
        processHandlers_[static_cast<std::size_t>(process)] = {};
        return true;
    }

    // One Game::update / GameScene pass. Game +0xA690 advances once at the
    // beginning of every update callback, before the texture/GameScene gate.
    [[nodiscard]] SceneUpdateResult update(GameEngineHost& host) {
        const std::int64_t nextUpdateCounter =
            static_cast<std::int64_t>(state_.gameUpdateCounterA690) + 1;
        state_.gameUpdateCounterA690 =
            nextUpdateCounter > 2147483644LL
                ? 0
                : static_cast<std::int32_t>(nextUpdateCounter);

        if (state_.gameSceneGateValue <= 15) {
            host.loadMapTexture();
            return {SceneUpdateDisposition::texture_loading, -1,
                    ProcessHandlerStatus::not_called};
        }

        // The Game/save owner is authoritative for the four ruin bytes. Do
        // not clear an already restored snapshot when this adapter has none.
        const auto currentRuinFlags = host.scriptRuinStateFlagsA810();
        if (currentRuinFlags.has_value()) {
            state_.ruinStateFlagsA810 = currentRuinFlags;
        }

        host.updateFlagAnimation();
        host.updateNativeItemEffectPresentation();

        if (host.updateDialog() && state_.dialogExceptionValue != 5) {
            return {SceneUpdateDisposition::dialog_blocked,
                    state_.processSelector,
                    ProcessHandlerStatus::not_called};
        }

        // Process 8 is a special start-animation path. It bypasses EventCtrl
        // and the active-script gate entirely.
        if (state_.processSelector == 8) {
            host.updateStartAnimation();
            return {SceneUpdateDisposition::start_animation, 8,
                    ProcessHandlerStatus::not_called};
        }

        bool ranNativeEventCtrl = false;
        script::ScriptCommandExecutionHost* commandHost =
            host.scriptCommandExecutionHost();
        script::ScriptEventControllerServices* eventCtrlServices =
            host.scriptEventControllerServices();
        if (scriptEventSnapshot_.has_value() &&
            commandHost != nullptr && eventCtrlServices != nullptr) {
            lastNativeEventCtrlResult_ = runNativeEventCtrl(
                *commandHost, *eventCtrlServices,
                script::kDefaultScriptFuncSynchronousStepBudget,
                host.scriptSentenceEndingHost(),
                host.resolvedScriptEventFlagPersistenceHost(),
                host.scriptCommonRandomHost());
            ranNativeEventCtrl = lastNativeEventCtrlResult_.has_value();
        }

        if (!ranNativeEventCtrl) {
            lastNativeEventCtrlResult_.reset();
            host.eventCtrl();
        }

        // EventCtrl may advance scripts before this test. If the portable
        // coordinator ran, its engine-owned active index is the native isRun
        // source; otherwise preserve the externally supplied host predicate.
        const bool scriptRunning = ranNativeEventCtrl
            ? scriptEventSnapshot_->queue.activeEventIndex != -1
            : host.scriptIsRunning();
        if (scriptRunning && state_.processSelector != 20) {
            return {SceneUpdateDisposition::script_blocked,
                    state_.processSelector,
                    ProcessHandlerStatus::not_called};
        }

        const std::int32_t process = state_.processSelector;
        if (process < 0 || process > kNativeProcessDispatchLast) {
            return {SceneUpdateDisposition::invalid_process_selector, process,
                    ProcessHandlerStatus::not_called};
        }

        ProcessHandler& handler =
            processHandlers_[static_cast<std::size_t>(process)];
        if (!handler) {
            return {SceneUpdateDisposition::process_handler_missing, process,
                    ProcessHandlerStatus::not_called};
        }

        const ProcessHandlerStatus status = handler(*this, host);
        switch (status) {
        case ProcessHandlerStatus::completed:
            return {SceneUpdateDisposition::process_completed, process, status};
        case ProcessHandlerStatus::yielded:
            return {SceneUpdateDisposition::process_yielded, process, status};
        case ProcessHandlerStatus::failed:
            return {SceneUpdateDisposition::process_failed, process, status};
        case ProcessHandlerStatus::not_called:
            break;
        }
        return {SceneUpdateDisposition::process_failed, process,
                ProcessHandlerStatus::failed};
    }

    // Caller-driven process-9 body in native order. The host supplies the
    // remaining native Game/Script/presentation owners; this method is not
    // registered as a GameScene handler until those owners are concrete.
    //
    // updateCharacter() includes the preceding BattleFunc/AttackAnimation
    // work. updateComputer() is omitted only for Game mode selector 5.
    // TurnEndFunc's Network-client early return does not abort updateGamePlay:
    // SetGameEnd/Bombard/Lava/Bomb/WarInfo continue afterward.
    [[nodiscard]] GamePlayProcess9Result runGamePlayProcess9(
        battle::NativeBattleSlice slice,
        bool networkIsServer,
        GamePlayProcess9Host& host)
    {
        GamePlayProcess9Result result{};
        // If a prior frame stopped inside SetGameEnd, its preceding native
        // process-9 prefix (character/AI/TurnEndFunc) has already completed.
        // Resume at the failed EventCheck and continue with Bombard only after
        // the host confirms that the pending SetGameEnd continuation finished.
        if (!process9SetGameEndPhasePending_ &&
            !pendingSetGameEndEventCheck_.has_value()) {
            host.updateCharacter();

            const bool networkMode =
                state_.dialogExceptionValue == game::kGameNetworkModeSelector;
            if (!networkMode) {
                host.updateComputer();
                result.computerUpdateCalled = true;
            }

            // TurnEndFunc owns the countdown and per-pass timer tail. Its exact-zero
            // callback is bridged back into this engine's logical turnEnd owner;
            // every external sound/Script/BombAnimation/Bombard/Popup operation
            // remains a required pure-virtual GamePlayProcess9Host service.
            const game::TurnEndFuncScriptRawFields scriptRaw{
                state_.scriptTimerFlagsA710,
                state_.scriptTimerValueA714
            };

            class TurnEndBridge final : public game::TurnEndFuncHost {
            public:
                TurnEndBridge(
                    GameEngineRuntime& runtime,
                    battle::NativeBattleSlice nativeSlice,
                    GamePlayProcess9Host& processHost,
                    GamePlayProcess9Result& processResult) noexcept
                    : runtime_(runtime),
                      nativeSlice_(nativeSlice),
                      processHost_(processHost),
                      processResult_(processResult) {}

                [[nodiscard]] bool executeLogicalTurnEnd() override {
                    processResult_.logicalTurnEndCalled = true;
                    processResult_.logicalTurnEnd =
                        runtime_.runLogicalTurnEnd(nativeSlice_, processHost_);
                    return static_cast<bool>(processResult_.logicalTurnEnd);
                }

                void writeScriptTimerValue(std::int32_t value) override {
                    runtime_.state().scriptTimerValueA714 = value;
                    processHost_.writeScriptTimerValue(value);
                }

                void eventCheckTimerTypeFive() override {
                    processHost_.eventCheckTimerTypeFive();
                }

                void sendTurnEnd() override {
                    processHost_.sendTurnEnd();
                }

            private:
                GameEngineRuntime& runtime_;
                battle::NativeBattleSlice nativeSlice_;
                GamePlayProcess9Host& processHost_;
                GamePlayProcess9Result& processResult_;
            } turnEndHost(*this, slice, host, result);

            result.turnEnd = runTurnEndFuncPass(networkIsServer, scriptRaw, turnEndHost);
            if (result.turnEnd.status ==
                game::TurnEndFuncPassStatus::skipped_network_client) {
                result.turnEndReturnedForNetworkClient = true;
            } else if (result.turnEnd.status !=
                       game::TurnEndFuncPassStatus::success) {
                result.status = GamePlayProcess9Status::turn_end_failed;
                return result;
            }


        }

        if (!host.setGameEnd() ||
            pendingSetGameEndEventCheck_.has_value()) {
            process9SetGameEndPhasePending_ = true;
            result.status = GamePlayProcess9Status::game_end_failed;
            return result;
        }
        process9SetGameEndPhasePending_ = false;
        host.bombardFunc();
        result.bomb = runGamePlayPostLavaStage(host);
        switch (result.bomb.status) {
        case game::BombItemUpdateStatus::success:
        case game::BombItemUpdateStatus::not_active:
        case game::BombItemUpdateStatus::animation_not_ready:
            result.status = GamePlayProcess9Status::success;
            break;
        default:
            result.status = GamePlayProcess9Status::bomb_stage_failed;
            break;
        }

        // updateGamePlay's winner gate is its final transition tail. Keep it
        // after Bomb/WarInfo; do not jump to process 10 from setGameEnd().
        // The native ChangeBaseUser deque is not modelled by this runtime, so
        // the host clears only its own pending presentation notifications.
        if (result.status == GamePlayProcess9Status::success &&
            state_.stateLoopGateA850.has_value() &&
            *state_.stateLoopGateA850 != -1) {
            host.clearGameEndNotifications();
            state_.rawWordA890 = 0;
            state_.processSelector = 10;
            result.gameEndTransitionScheduled = true;
        }
        return result;
    }

    // Executes only the confirmed post-lava slice of updateGamePlay(). The
    // process-9 owner remains responsible for the preceding TurnEndFunc,
    // SetGameEnd and BombardFunc calls and for invoking this stage at the
    // exact native point before WarInfo::update().
    [[nodiscard]] game::BombItemUpdateResult runGamePlayPostLavaStage(
        GamePlayPostLavaHost& host)
    {
        host.updateLavaAnimation();

        game::BombItemUpdateResult result{};
        const auto animationFlag =
            bombItemRuntimeState_.rawFields().animationFlag;
        if (!animationFlag.has_value()) {
            result.status = game::BombItemUpdateStatus::unknown_animation_flag;
        } else if (*animationFlag == 0) {
            result.status = game::BombItemUpdateStatus::not_active;
        } else {
            // Native updateBombItem() owns this ordering: update the
            // animation, inspect its pending list, then resolve troop state.
            host.updateBombAnimation();
            const bool animationHasPendingEffects =
                host.bombAnimationHasPendingEffects();
            result = mapRuntime_.applyBombItemUpdateAfterAnimation(
                animationHasPendingEffects,
                bombItemRuntimeState_,
                sallyModeRuntimeState_);
        }

        // WarInfo::update() follows updateBombItem() even when its native
        // Game +0xA806 gate is zero or its animation list is still empty.
        host.updateWarInfo();
        return result;
    }

    // Native drawView calls Manager::update before Manager::draw. Drawing
    // still happens when the GameScene pass is blocked by a dialog or script.
    void draw(GameEngineHost& host) {
        host.drawCurrentScene();
    }

    [[nodiscard]] GameEngineFrameResult runFrame(GameEngineHost& host) {
        GameEngineFrameResult frame{};
        frame.update = update(host);
        draw(host);
        frame.drawCalled = true;
        return frame;
    }

    [[nodiscard]] const std::optional<PendingNativeItemUse>&
    pendingNativeItemUse() const noexcept {
        return pendingNativeItemUse_;
    }

    [[nodiscard]] const std::optional<NativeItemEffectPresentationRequest>&
    nativeItemEffectPresentationRequest() const noexcept {
        return nativeItemEffectPresentationRequest_;
    }

    // Begin the regular ItemSelect -> ItemUsed path for the active faction.
    // Timed categories0..4, per-base Shield5, delayed Bomb7, Field HQ8 and
    // Draft9 are connected; Hold requires native team IDs for all factions.
    [[nodiscard]] NativeItemUseBeginResult beginNativeItemUse(
        std::int32_t stateIndex,
        std::int32_t inventorySlot,
        std::int32_t selectedBaseIndex) {
        NativeItemUseBeginResult result{};
        result.stateIndex = stateIndex;
        result.inventorySlot = inventorySlot;
        result.baseIndex = selectedBaseIndex;

        if (pendingNativeItemUse_.has_value()) {
            result.status = NativeItemUseBeginStatus::item_use_already_pending;
            return result;
        }
        if (scriptEventSnapshot_.has_value() &&
            scriptEventSnapshot_->queue.activeEventIndex != -1) {
            result.status = NativeItemUseBeginStatus::script_event_running;
            return result;
        }
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(game::kStateCount)) {
            result.status = NativeItemUseBeginStatus::invalid_state_index;
            return result;
        }
        if (!state_.activeStateIndexA7E8.has_value()) {
            result.status = NativeItemUseBeginStatus::active_state_unavailable;
            return result;
        }
        if (*state_.activeStateIndexA7E8 != stateIndex) {
            result.status = NativeItemUseBeginStatus::state_is_not_active;
            return result;
        }

        const auto inventory =
            mapRuntime_.stateDataRuntime().copyItemInventorySnapshot();
        if (!inventory.has_value()) {
            result.status = NativeItemUseBeginStatus::inventory_unavailable;
            return result;
        }
        if (inventorySlot < 0 ||
            inventorySlot >= static_cast<std::int32_t>(
                game::kItemInventorySlotCount)) {
            result.status = NativeItemUseBeginStatus::invalid_inventory_slot;
            return result;
        }

        const std::int32_t itemId =
            (*inventory)[static_cast<std::size_t>(stateIndex)]
                       [static_cast<std::size_t>(inventorySlot)];
        if (itemId < 0) {
            result.status = NativeItemUseBeginStatus::empty_inventory_slot;
            return result;
        }
        result.itemId = itemId;
        result.itemCategory = itemId % 10;
        if (result.itemCategory < 0 ||
            (result.itemCategory > 5 && result.itemCategory != 7 &&
             result.itemCategory != 8 && result.itemCategory != 9)) {
            result.status = NativeItemUseBeginStatus::item_category_not_connected;
            return result;
        }
        if ((result.itemCategory == 0 || result.itemCategory == 9) &&
            !mapRuntime_.hasCompleteNativeArmyDataSnapshot()) {
            result.status = NativeItemUseBeginStatus::army_data_unavailable;
            return result;
        }
        if (result.itemCategory == 4 &&
            !game::nativeHoldItemUseTeamDataAvailable(mapRuntime_)) {
            result.status = NativeItemUseBeginStatus::team_data_unavailable;
            return result;
        }

        const auto availability = game::nativeIsItemUse(
            mapRuntime_, itemId, stateIndex, selectedBaseIndex,
            state_.activeStateIndexA7E8);
        if (!availability) {
            result.status = NativeItemUseBeginStatus::item_unavailable;
            return result;
        }
        const auto generalId =
            mapRuntime_.stateDataRuntime().generalIndex(stateIndex);
        if (!generalId.has_value() || *generalId < 0 || *generalId >= 12) {
            result.status = NativeItemUseBeginStatus::general_id_unavailable;
            return result;
        }
        result.generalId = *generalId;

        if (setProcessSelector(13) != ProcessSelectorStatus::success) {
            result.status = NativeItemUseBeginStatus::invalid_process_selector;
            return result;
        }
        state_.itemUseTargetBaseA888 = selectedBaseIndex;
        pendingNativeItemUse_ = PendingNativeItemUse{
            itemId, inventorySlot, stateIndex, *generalId,
            selectedBaseIndex, 0
        };
        result.status = NativeItemUseBeginStatus::started;
        return result;
    }

    // The parameterless ComputerUseItem() selection pass chooses a
    // non-active faction's stored slot and target. Native ComputerUseItem
    // sends ordinary categories through process13/ItemUsed::show; category6
    // has a separate GetFreeArmy/IsTeleport transaction and is deliberately
    // not accepted here.
    [[nodiscard]] NativeItemUseBeginResult
    beginNativeComputerItemUse(
        const ComputerUseItemSelectionResult& selection) {
        NativeItemUseBeginResult result{};
        result.stateIndex = selection.selectedStateIndex;
        result.inventorySlot = selection.selectedInventorySlot;
        result.itemId = selection.selectedItemId;
        result.itemCategory = selection.selectedItemCategory;
        result.baseIndex = selection.selectedTargetBaseIndex;

        if (pendingNativeItemUse_.has_value()) {
            result.status = NativeItemUseBeginStatus::item_use_already_pending;
            return result;
        }
        if (!selection || !selection.itemApplicationPending ||
            selection.kind != ComputerUseItemSelectionKind::ordinary_item_pending) {
            result.status = NativeItemUseBeginStatus::item_category_not_connected;
            return result;
        }
        if (scriptEventSnapshot_.has_value() &&
            scriptEventSnapshot_->queue.activeEventIndex != -1) {
            result.status = NativeItemUseBeginStatus::script_event_running;
            return result;
        }
        if (result.stateIndex < 0 ||
            result.stateIndex >= static_cast<std::int32_t>(game::kStateCount)) {
            result.status = NativeItemUseBeginStatus::invalid_state_index;
            return result;
        }
        if (!state_.activeStateIndexA7E8.has_value()) {
            result.status = NativeItemUseBeginStatus::active_state_unavailable;
            return result;
        }
        if (*state_.activeStateIndexA7E8 == result.stateIndex) {
            result.status = NativeItemUseBeginStatus::state_is_active;
            return result;
        }
        if (result.inventorySlot < 0 ||
            result.inventorySlot >= static_cast<std::int32_t>(
                game::kItemInventorySlotCount)) {
            result.status = NativeItemUseBeginStatus::invalid_inventory_slot;
            return result;
        }

        const auto inventory =
            mapRuntime_.stateDataRuntime().copyItemInventorySnapshot();
        if (!inventory.has_value()) {
            result.status = NativeItemUseBeginStatus::inventory_unavailable;
            return result;
        }
        const std::int32_t currentItem =
            (*inventory)[static_cast<std::size_t>(result.stateIndex)]
                       [static_cast<std::size_t>(result.inventorySlot)];
        if (currentItem != result.itemId ||
            currentItem < 0 ||
            currentItem % 10 != result.itemCategory) {
            result.status = currentItem < 0
                ? NativeItemUseBeginStatus::empty_inventory_slot
                : NativeItemUseBeginStatus::inventory_unavailable;
            return result;
        }
        if (result.itemCategory < 0 ||
            result.itemCategory > 9 ||
            result.itemCategory == 6) {
            result.status = NativeItemUseBeginStatus::item_category_not_connected;
            return result;
        }
        if ((result.itemCategory == 0 || result.itemCategory == 9) &&
            !mapRuntime_.hasCompleteNativeArmyDataSnapshot()) {
            result.status = NativeItemUseBeginStatus::army_data_unavailable;
            return result;
        }
        if (result.itemCategory == 4 &&
            !game::nativeHoldItemUseTeamDataAvailable(mapRuntime_)) {
            result.status = NativeItemUseBeginStatus::team_data_unavailable;
            return result;
        }

        const auto availability = game::nativeIsItemUse(
            mapRuntime_, result.itemId, result.stateIndex,
            result.baseIndex, state_.activeStateIndexA7E8);
        if (!availability) {
            result.status = NativeItemUseBeginStatus::item_unavailable;
            return result;
        }
        const auto generalId =
            mapRuntime_.stateDataRuntime().generalIndex(result.stateIndex);
        if (!generalId.has_value() || *generalId < 0 || *generalId >= 12) {
            result.status = NativeItemUseBeginStatus::general_id_unavailable;
            return result;
        }
        result.generalId = *generalId;

        if (setProcessSelector(13) != ProcessSelectorStatus::success) {
            result.status = NativeItemUseBeginStatus::invalid_process_selector;
            return result;
        }
        state_.itemUseTargetBaseA888 = result.baseIndex;
        pendingNativeItemUse_ = PendingNativeItemUse{
            result.itemId, result.inventorySlot, result.stateIndex,
            *generalId, result.baseIndex, 0
        };
        result.status = NativeItemUseBeginStatus::started;
        return result;
    }

    // AI ComputerUseItem category 6 uses a dedicated GetFreeArmy/IsTeleport
    // transaction and then follows the ordinary ItemUsed/process13 path.
    // The source is STATE_DATA +0x1C; the destination is the otherwise opaque
    // STATE_DATA +0x20 word read by the native no-argument overload.
    [[nodiscard]] NativeItemUseBeginResult
    beginNativeComputerTeleporterItemUse(
        const ComputerUseItemSelectionResult& selection) {
        NativeItemUseBeginResult result{};
        result.stateIndex = selection.selectedStateIndex;
        result.inventorySlot = selection.selectedInventorySlot;
        result.itemId = selection.selectedItemId;
        result.itemCategory = selection.selectedItemCategory;
        result.sourceBaseIndex = selection.selectedTargetBaseIndex;

        if (pendingNativeItemUse_.has_value()) {
            result.status = NativeItemUseBeginStatus::item_use_already_pending;
            return result;
        }
        if (!selection || !selection.itemApplicationPending ||
            selection.kind != ComputerUseItemSelectionKind::teleporter_pending ||
            result.itemCategory != 6) {
            result.status = NativeItemUseBeginStatus::item_category_not_connected;
            return result;
        }
        if (scriptEventSnapshot_.has_value() &&
            scriptEventSnapshot_->queue.activeEventIndex != -1) {
            result.status = NativeItemUseBeginStatus::script_event_running;
            return result;
        }
        if (result.stateIndex < 0 ||
            result.stateIndex >= static_cast<std::int32_t>(game::kStateCount)) {
            result.status = NativeItemUseBeginStatus::invalid_state_index;
            return result;
        }
        if (!state_.activeStateIndexA7E8.has_value() ||
            *state_.activeStateIndexA7E8 < 0 ||
            *state_.activeStateIndexA7E8 >=
                static_cast<std::int32_t>(game::kStateCount)) {
            result.status = NativeItemUseBeginStatus::active_state_unavailable;
            return result;
        }
        if (*state_.activeStateIndexA7E8 == result.stateIndex) {
            result.status = NativeItemUseBeginStatus::state_is_active;
            return result;
        }
        if (result.inventorySlot < 0 ||
            result.inventorySlot >= static_cast<std::int32_t>(
                game::kItemInventorySlotCount)) {
            result.status = NativeItemUseBeginStatus::invalid_inventory_slot;
            return result;
        }

        const auto inventory =
            mapRuntime_.stateDataRuntime().copyItemInventorySnapshot();
        if (!inventory.has_value()) {
            result.status = NativeItemUseBeginStatus::inventory_unavailable;
            return result;
        }
        const std::int32_t currentItem =
            (*inventory)[static_cast<std::size_t>(result.stateIndex)]
                       [static_cast<std::size_t>(result.inventorySlot)];
        if (currentItem != result.itemId || currentItem < 0 ||
            currentItem % 10 != 6) {
            result.status = currentItem < 0
                ? NativeItemUseBeginStatus::empty_inventory_slot
                : NativeItemUseBeginStatus::inventory_unavailable;
            return result;
        }
        if (!mapRuntime_.hasCompleteNativeArmyDataSnapshot()) {
            result.status = NativeItemUseBeginStatus::army_data_unavailable;
            return result;
        }

        const auto& stateData = mapRuntime_.stateDataRuntime();
        const auto sourceWord =
            stateData.nativeComputerItemTargetBaseIndex(result.stateIndex);
        const auto destinationWord =
            stateData.nativeComputerTeleporterDestinationBaseIndex(
                result.stateIndex);
        if (!sourceWord.has_value()) {
            result.status = NativeItemUseBeginStatus::item_unavailable;
            return result;
        }
        if (!destinationWord.has_value()) {
            result.status =
                NativeItemUseBeginStatus::teleporter_destination_unavailable;
            return result;
        }
        const std::int32_t sourceBaseIndex = *sourceWord;
        const std::int32_t destinationBaseIndex = *destinationWord;
        result.sourceBaseIndex = sourceBaseIndex;
        result.baseIndex = destinationBaseIndex;
        if (sourceBaseIndex != selection.selectedTargetBaseIndex ||
            sourceBaseIndex < 0 ||
            sourceBaseIndex >= static_cast<std::int32_t>(game::kBaseCount) ||
            destinationBaseIndex < 0 ||
            destinationBaseIndex >= static_cast<std::int32_t>(game::kBaseCount)) {
            result.status = NativeItemUseBeginStatus::item_unavailable;
            return result;
        }

        const auto generalId =
            stateData.generalIndex(result.stateIndex);
        if (!generalId.has_value() || *generalId < 0 ||
            *generalId >= static_cast<std::int32_t>(
                game::native_free_map_item_detail::kGeneralIdCount)) {
            result.status = NativeItemUseBeginStatus::general_id_unavailable;
            return result;
        }

        const auto availability = game::nativeIsItemUse(
            mapRuntime_, result.itemId, result.stateIndex,
            sourceBaseIndex, state_.activeStateIndexA7E8);
        if (!availability) {
            result.status = NativeItemUseBeginStatus::item_unavailable;
            return result;
        }
        const game::NativeIsTeleportResult teleport = game::nativeIsTeleport(
            mapRuntime_, result.stateIndex,
            sourceBaseIndex, destinationBaseIndex);
        if (!teleport) {
            result.status = NativeItemUseBeginStatus::item_unavailable;
            return result;
        }

        const auto* source =
            mapRuntime_.baseRuntime().base(sourceBaseIndex);
        const auto* destination =
            mapRuntime_.baseRuntime().base(destinationBaseIndex);
        if (source == nullptr || destination == nullptr ||
            !source->occupied() ||
            source->ownerStateIndex != result.stateIndex) {
            result.status = NativeItemUseBeginStatus::item_unavailable;
            return result;
        }
        const auto sourceGarrison =
            mapRuntime_.baseRuntime().soldierSlot(
                sourceBaseIndex, result.stateIndex);
        const auto sourceDispatchPool =
            mapRuntime_.baseDispatchPool(sourceBaseIndex, result.stateIndex);
        if (!sourceGarrison.has_value() || *sourceGarrison <= 1) {
            result.status =
                NativeItemUseBeginStatus::teleporter_source_garrison_unavailable;
            return result;
        }
        if (!sourceDispatchPool.has_value()) {
            result.status =
                NativeItemUseBeginStatus::teleporter_dispatch_pool_unavailable;
            return result;
        }

        // Match GetTotalSoldier(base, useBattleAttacker): when the selected
        // owner is -1, return zero for the battle-attacker form or BASE_DATA
        // +0x18 for the owner form. Otherwise include the selected owner's
        // garrison first, then each other faction only when IsUnion(owner,state)
        // is true. IsUnion deliberately does not include the owner itself.
        const auto wrapInt32 = [](std::uint32_t bits) noexcept {
            std::int32_t value{};
            static_assert(sizeof(value) == sizeof(bits));
            std::memcpy(&value, &bits, sizeof(value));
            return value;
        };
        const auto getTotalSoldier = [this, destinationBaseIndex, &wrapInt32](
            bool useBattleAttacker) -> std::optional<std::int32_t> {
            const auto* base =
                mapRuntime_.baseRuntime().base(destinationBaseIndex);
            if (base == nullptr) return std::nullopt;
            if (useBattleAttacker &&
                !base->battleAttackerStateIndex.has_value()) {
                return std::nullopt;
            }
            const std::int32_t ownerState = useBattleAttacker
                ? *base->battleAttackerStateIndex
                : static_cast<std::int32_t>(base->ownerStateIndex);
            if (ownerState == -1) {
                if (useBattleAttacker) return 0;
                return mapRuntime_.baseRuntime().soldierSlot(
                    destinationBaseIndex, 4);
            }
            if (ownerState < 0 ||
                ownerState >= static_cast<std::int32_t>(game::kStateCount)) {
                return std::nullopt;
            }
            auto total = mapRuntime_.baseRuntime().soldierSlot(
                destinationBaseIndex, ownerState);
            if (!total.has_value()) return std::nullopt;
            const auto ownerTeam =
                mapRuntime_.stateDataRuntime().teamIndex(ownerState);
            if (!ownerTeam.has_value()) return std::nullopt;
            for (std::int32_t stateIndex = 0;
                 stateIndex < static_cast<std::int32_t>(game::kStateCount);
                 ++stateIndex) {
                if (stateIndex == ownerState) continue;
                const auto team =
                    mapRuntime_.stateDataRuntime().teamIndex(stateIndex);
                if (!team.has_value()) return std::nullopt;
                if (*team != *ownerTeam) continue;
                const auto soldiers = mapRuntime_.baseRuntime().soldierSlot(
                    destinationBaseIndex, stateIndex);
                if (!soldiers.has_value()) return std::nullopt;
                const std::uint32_t sumBits =
                    static_cast<std::uint32_t>(*total) +
                    static_cast<std::uint32_t>(*soldiers);
                total = wrapInt32(sumBits);
            }
            return total;
        };

        std::optional<std::int32_t> rawAmount;
        if (destination->ownerStateIndex != -1) {
            const auto attackerTotal = getTotalSoldier(true);
            const auto destinationGarrison =
                mapRuntime_.baseRuntime().soldierSlot(
                    destinationBaseIndex, result.stateIndex);
            if (!attackerTotal.has_value() ||
                !destinationGarrison.has_value()) {
                result.status =
                    NativeItemUseBeginStatus::teleporter_team_data_unavailable;
                return result;
            }
            // Native signed division truncates toward zero.
            rawAmount = std::min(*destinationGarrison / 2, *attackerTotal);
        } else {
            const auto neutralPopulation = getTotalSoldier(false);
            const auto destinationGarrison =
                mapRuntime_.baseRuntime().soldierSlot(
                    destinationBaseIndex, result.stateIndex);
            if (!neutralPopulation.has_value() ||
                !destinationGarrison.has_value()) {
                result.status =
                    NativeItemUseBeginStatus::teleporter_source_garrison_unavailable;
                return result;
            }
            const std::uint32_t tripleBits =
                static_cast<std::uint32_t>(*neutralPopulation) * 3u;
            const std::int32_t triple =
                wrapInt32(tripleBits);
            rawAmount = std::min(
                triple / 2, *destinationGarrison / 3);
        }
        result.soldierAmount = std::max<std::int32_t>(1, *rawAmount);

        const auto sallyBefore = sallyModeRuntimeState_.rawFields();
        if (!sallyBefore.teleporterArmyIndex.has_value()) {
            result.status = NativeItemUseBeginStatus::teleporter_pending_amount_unavailable;
            return result;
        }
        if (*sallyBefore.teleporterArmyIndex != -1) {
            result.status = NativeItemUseBeginStatus::item_use_already_pending;
            return result;
        }

        std::optional<std::size_t> freeArmySlot;
        for (std::size_t slot = 0;
             slot < game::kNativeArmyDataRecordCount; ++slot) {
            const auto* army = mapRuntime_.armyRoute(slot);
            if (army == nullptr) {
                result.status = NativeItemUseBeginStatus::army_data_unavailable;
                return result;
            }
            if (army->ownerStateIndex == -1) {
                freeArmySlot = slot;
                break;
            }
        }
        if (!freeArmySlot.has_value()) {
            result.status = NativeItemUseBeginStatus::teleporter_no_free_army_slot;
            return result;
        }
        result.armySlot = static_cast<std::int32_t>(*freeArmySlot);

        auto stagedMap = mapRuntime_;
        auto armyWords = stagedMap.armyRecordRawWords(*freeArmySlot);
        if (!armyWords.has_value()) {
            result.status = NativeItemUseBeginStatus::army_data_unavailable;
            return result;
        }
        (*armyWords)[0] = result.stateIndex;          // ARMY_DATA +0x00
        (*armyWords)[2] = result.soldierAmount;       // ARMY_DATA +0x08
        (*armyWords)[3] = sourceBaseIndex;            // ARMY_DATA +0x0C
        (*armyWords)[5] = destinationBaseIndex;       // ARMY_DATA +0x14
        (*armyWords)[7] = -3;                         // ARMY_DATA +0x1C
        if (!stagedMap.restoreArmyRecordRawWords(*freeArmySlot, *armyWords) ||
            !stagedMap.setBaseSoldierSlot(
                sourceBaseIndex, result.stateIndex,
                *sourceGarrison - result.soldierAmount) ||
            !stagedMap.setBaseDispatchPool(
                sourceBaseIndex, result.stateIndex,
                *sourceDispatchPool - result.soldierAmount)) {
            result.status =
                NativeItemUseBeginStatus::teleporter_dispatch_pool_unavailable;
            return result;
        }

        auto stagedSally = sallyModeRuntimeState_;
        stagedSally.setTeleporterArmyIndex(
            static_cast<std::int32_t>(*freeArmySlot));
        if (setProcessSelector(13) != ProcessSelectorStatus::success) {
            result.status = NativeItemUseBeginStatus::invalid_process_selector;
            return result;
        }
        mapRuntime_ = std::move(stagedMap);
        sallyModeRuntimeState_ = stagedSally;
        state_.itemUseTargetBaseA888 = destinationBaseIndex;
        pendingNativeItemUse_ = PendingNativeItemUse{
            result.itemId, result.inventorySlot, result.stateIndex,
            *generalId, destinationBaseIndex, 0,
            std::optional<std::int32_t>{sourceBaseIndex}
        };
        result.generalId = *generalId;
        result.status = NativeItemUseBeginStatus::started;
        return result;
    }

    // Manual Teleporter has two native routes. A positive prepared Sally
    // army enters process16 and waits for a destination; without one, native
    // Game::updateItemSelect shows the dismiss-only mode-8 TextWindow in
    // process15 and does not consume the inventory item.
    [[nodiscard]] NativeItemUseBeginResult
    beginNativeTeleporterDestinationSelection(
        std::int32_t stateIndex,
        std::int32_t inventorySlot) {
        NativeItemUseBeginResult result{};
        result.stateIndex = stateIndex;
        result.inventorySlot = inventorySlot;

        if (pendingNativeItemUse_.has_value()) {
            result.status = NativeItemUseBeginStatus::item_use_already_pending;
            return result;
        }
        if (scriptEventSnapshot_.has_value() &&
            scriptEventSnapshot_->queue.activeEventIndex != -1) {
            result.status = NativeItemUseBeginStatus::script_event_running;
            return result;
        }
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(game::kStateCount)) {
            result.status = NativeItemUseBeginStatus::invalid_state_index;
            return result;
        }
        if (!state_.activeStateIndexA7E8.has_value()) {
            result.status = NativeItemUseBeginStatus::active_state_unavailable;
            return result;
        }
        if (*state_.activeStateIndexA7E8 != stateIndex) {
            result.status = NativeItemUseBeginStatus::state_is_not_active;
            return result;
        }

        const auto inventory =
            mapRuntime_.stateDataRuntime().copyItemInventorySnapshot();
        if (!inventory.has_value()) {
            result.status = NativeItemUseBeginStatus::inventory_unavailable;
            return result;
        }
        if (inventorySlot < 0 ||
            inventorySlot >= static_cast<std::int32_t>(
                game::kItemInventorySlotCount)) {
            result.status = NativeItemUseBeginStatus::invalid_inventory_slot;
            return result;
        }

        const std::int32_t itemId =
            (*inventory)[static_cast<std::size_t>(stateIndex)]
                       [static_cast<std::size_t>(inventorySlot)];
        result.itemId = itemId;
        result.itemCategory = itemId < 0 ? -1 : itemId % 10;
        if (itemId < 0) {
            result.status = NativeItemUseBeginStatus::empty_inventory_slot;
            return result;
        }
        if (result.itemCategory != 6) {
            result.status = NativeItemUseBeginStatus::item_category_not_connected;
            return result;
        }

        // Match the active-state category-6 IsItemUse gate before either
        // process-15 prompt or process-16 Sally destination selection.
        bool activeTeleporterGate = false;
        for (std::size_t baseIndex = 0;
             baseIndex < game::kBaseCount; ++baseIndex) {
            const auto* base = mapRuntime_.baseRuntime().base(
                static_cast<std::int32_t>(baseIndex));
            if (base == nullptr || base->ownerStateIndex != stateIndex) continue;
            const auto pool = mapRuntime_.baseDispatchPool(
                static_cast<std::int32_t>(baseIndex), stateIndex);
            if (!pool.has_value()) {
                result.status = NativeItemUseBeginStatus::item_unavailable;
                return result;
            }
            if (*pool > 1) {
                activeTeleporterGate = true;
                break;
            }
        }
        if (!activeTeleporterGate) {
            result.status = NativeItemUseBeginStatus::item_unavailable;
            return result;
        }

        const auto& sally = sallyModeRuntimeState_.rawFields();
        if (!sally.modeFlag.has_value()) {
            result.status = NativeItemUseBeginStatus::manual_sally_send_unavailable;
            return result;
        }

        const auto startProcess15Prompt = [&]() {
            if (setProcessSelector(15) != ProcessSelectorStatus::success) {
                result.status = NativeItemUseBeginStatus::invalid_process_selector;
                return;
            }
            state_.itemUseTargetBaseA888 = -1;
            state_.dialogModeA87C = 8;
            result.baseIndex = -1;
            result.status = NativeItemUseBeginStatus::started;
        };

        // No Sally mode: this is the native process-15 fallback. It only
        // displays the TextWindow; no pending item-use transaction or army is
        // created, and the original inventory slot remains untouched.
        if (*sally.modeFlag == 0u) {
            startProcess15Prompt();
            return result;
        }

        if (!sally.activeStateIndex.has_value() ||
            *sally.activeStateIndex != stateIndex ||
            !sally.selectedBaseIndex.has_value() ||
            !sally.provisionalArmyIndex.has_value() ||
            *sally.provisionalArmyIndex < 0 ||
            !sally.teleporterArmyIndex.has_value() ||
            *sally.teleporterArmyIndex != -1) {
            result.status = NativeItemUseBeginStatus::manual_sally_send_unavailable;
            return result;
        }

        const std::int32_t sourceBase = *sally.selectedBaseIndex;
        result.baseIndex = sourceBase;
        const auto pendingAmount =
            mapRuntime_.pendingBaseSendAmount(sourceBase, stateIndex);
        if (!pendingAmount.has_value()) {
            result.status =
                NativeItemUseBeginStatus::teleporter_pending_amount_unavailable;
            return result;
        }
        if (*pendingAmount <= 0) {
            // Native updateItemSelect rolls back the prepared army before
            // displaying mode 8 when the pending-send gauge is not positive.
            const auto cancelled = cancelManualArmySend();
            if (cancelled != game::ArmyPendingSendCancelStatus::success) {
                result.status = NativeItemUseBeginStatus::manual_sally_send_unavailable;
                return result;
            }
            startProcess15Prompt();
            return result;
        }

        const auto* provisional = mapRuntime_.armyRoute(
            static_cast<std::size_t>(*sally.provisionalArmyIndex));
        if (provisional == nullptr ||
            provisional->ownerStateIndex != stateIndex ||
            provisional->soldierCount != *pendingAmount) {
            result.status = NativeItemUseBeginStatus::manual_sally_send_unavailable;
            return result;
        }

        const auto generalId =
            mapRuntime_.stateDataRuntime().generalIndex(stateIndex);
        if (!generalId.has_value() || *generalId < 0 || *generalId >= 12) {
            result.status = NativeItemUseBeginStatus::general_id_unavailable;
            return result;
        }
        if (setProcessSelector(16) != ProcessSelectorStatus::success) {
            result.status = NativeItemUseBeginStatus::invalid_process_selector;
            return result;
        }

        state_.itemUseTargetBaseA888 = -1;
        state_.dialogModeA87C = 9;
        pendingNativeItemUse_ = PendingNativeItemUse{
            itemId, inventorySlot, stateIndex, *generalId, sourceBase, 0
        };
        result.generalId = *generalId;
        result.status = NativeItemUseBeginStatus::started;
        return result;
    }

    // Process16's map click commits the chosen Teleporter destination. The
    // native order is: validate IsTeleport, write ARMY_DATA +0x14, debit the
    // source +0x8C pool, clear its +0xA0 pending amount, then transfer
    // provisional +0xABB8 to teleporter +0xABBC and leave process16 for the
    // shared ItemUsed presentation in process13.
    [[nodiscard]] NativeTeleporterDestinationCommitResult
    commitNativeTeleporterDestination(std::int32_t destinationBaseIndex) {
        NativeTeleporterDestinationCommitResult result{};
        if (!pendingNativeItemUse_.has_value() ||
            pendingNativeItemUse_->itemId % 10 != 6 ||
            state_.processSelector != 16) {
            result.status =
                NativeTeleporterDestinationCommitStatus::no_pending_teleporter;
            return result;
        }

        const PendingNativeItemUse pending = *pendingNativeItemUse_;
        result.itemId = pending.itemId;
        result.inventorySlot = pending.inventorySlot;
        result.stateIndex = pending.stateIndex;
        result.sourceBaseIndex = pending.baseIndex;
        result.destinationBaseIndex = destinationBaseIndex;

        const auto& sallyFields = sallyModeRuntimeState_.rawFields();
        if (!sallyFields.modeFlag.has_value() ||
            *sallyFields.modeFlag == 0 ||
            !sallyFields.activeStateIndex.has_value() ||
            *sallyFields.activeStateIndex != pending.stateIndex ||
            !sallyFields.selectedBaseIndex.has_value() ||
            *sallyFields.selectedBaseIndex != pending.baseIndex ||
            !sallyFields.provisionalArmyIndex.has_value() ||
            *sallyFields.provisionalArmyIndex < 0 ||
            !sallyFields.teleporterArmyIndex.has_value() ||
            *sallyFields.teleporterArmyIndex != -1) {
            result.status =
                NativeTeleporterDestinationCommitStatus::invalid_sally_state;
            return result;
        }

        if (destinationBaseIndex < 0 ||
            destinationBaseIndex >= static_cast<std::int32_t>(game::kBaseCount)) {
            result.status =
                NativeTeleporterDestinationCommitStatus::invalid_destination_base;
            return result;
        }
        const auto* destination =
            mapRuntime_.baseRuntime().base(destinationBaseIndex);
        if (destination == nullptr) {
            result.status =
                NativeTeleporterDestinationCommitStatus::invalid_destination_base;
            return result;
        }
        if (!destination->occupied() ||
            destinationBaseIndex == pending.baseIndex) {
            result.status =
                NativeTeleporterDestinationCommitStatus::destination_unavailable;
            return result;
        }
        // Equivalent to native IsTeleport for the fields owned by the loaded
        // Free Map projection: friendly active-state bases are accepted even
        // under attack; neutral bases require BASE_DATA +0x1C == -1; other
        // faction bases are rejected.
        if (destination->ownerStateIndex != pending.stateIndex) {
            if (!destination->battleAttackerStateIndex.has_value() ||
                *destination->battleAttackerStateIndex != -1 ||
                destination->ownerStateIndex != -1) {
                result.status =
                    NativeTeleporterDestinationCommitStatus::destination_unavailable;
                return result;
            }
        }

        const auto pendingAmount =
            mapRuntime_.pendingBaseSendAmount(pending.baseIndex,
                                              pending.stateIndex);
        if (!pendingAmount.has_value()) {
            result.status =
                NativeTeleporterDestinationCommitStatus::pending_amount_unavailable;
            return result;
        }
        if (*pendingAmount <= 0) {
            result.status =
                NativeTeleporterDestinationCommitStatus::no_pending_amount;
            return result;
        }
        const auto armyIndex = static_cast<std::size_t>(
            *sallyFields.provisionalArmyIndex);
        const auto* provisional = mapRuntime_.armyRoute(armyIndex);
        const auto words = mapRuntime_.armyRecordRawWords(armyIndex);
        if (provisional == nullptr || !words.has_value() ||
            provisional->ownerStateIndex != pending.stateIndex ||
            provisional->soldierCount != *pendingAmount) {
            result.status =
                NativeTeleporterDestinationCommitStatus::army_record_unavailable;
            return result;
        }
        result.armySlot = static_cast<std::int32_t>(armyIndex);
        result.soldierAmount = *pendingAmount;

        const auto pool = mapRuntime_.baseDispatchPool(
            pending.baseIndex, pending.stateIndex);
        if (!pool.has_value()) {
            result.status =
                NativeTeleporterDestinationCommitStatus::dispatch_pool_unavailable;
            return result;
        }
        result.dispatchPoolBefore = *pool;
        if (*pool < *pendingAmount) {
            result.status =
                NativeTeleporterDestinationCommitStatus::insufficient_dispatch_pool;
            return result;
        }
        result.dispatchPoolAfter = *pool - *pendingAmount;

        game::MapRouteRuntime stagedMap = mapRuntime_;
        game::SallyModeRuntimeState stagedSally = sallyModeRuntimeState_;
        auto stagedWords = *words;
        stagedWords[5] = destinationBaseIndex; // ARMY_DATA +0x14
        if (!stagedMap.restoreArmyRecordRawWords(armyIndex, stagedWords)) {
            result.status =
                NativeTeleporterDestinationCommitStatus::army_record_write_failed;
            return result;
        }
        if (!stagedMap.setBaseDispatchPool(
                pending.baseIndex, pending.stateIndex,
                result.dispatchPoolAfter) ||
            !stagedMap.setPendingBaseSendAmount(
                pending.baseIndex, pending.stateIndex, 0)) {
            result.status =
                NativeTeleporterDestinationCommitStatus::dispatch_debit_failed;
            return result;
        }
        if (!stagedSally.transferProvisionalArmyToTeleporter() ||
            stagedSally.rawFields().teleporterArmyIndex !=
                std::optional<std::int32_t>{result.armySlot}) {
            result.status =
                NativeTeleporterDestinationCommitStatus::sally_transfer_failed;
            return result;
        }
        if (setProcessSelector(13) != ProcessSelectorStatus::success) {
            result.status =
                NativeTeleporterDestinationCommitStatus::process_selector_failed;
            return result;
        }

        mapRuntime_ = std::move(stagedMap);
        sallyModeRuntimeState_ = stagedSally;
        state_.itemUseTargetBaseA888 = destinationBaseIndex;
        pendingNativeItemUse_->baseIndex = destinationBaseIndex;
        result.status = NativeTeleporterDestinationCommitStatus::success;
        return result;
    }

    // Complete the native Teleporter arrival after its ItemEffect animation.
    // Friendly/union/in-progress destinations merge through AddSoldier;
    // neutral or hostile unengaged destinations hand the temporary army to
    // SetBattle. The ArmyInit partial reset and +0xABBC clear follow either
    // successful branch.
    [[nodiscard]] NativeTeleporterArrivalResult
    resolveNativeTeleporterArrival() {
        NativeTeleporterArrivalResult result{};
        const auto armyIndexValue =
            sallyModeRuntimeState_.rawFields().teleporterArmyIndex;
        if (!armyIndexValue.has_value() || *armyIndexValue < 0 ||
            *armyIndexValue >=
                static_cast<std::int32_t>(game::kNativeArmyDataRecordCount)) {
            result.status =
                NativeTeleporterArrivalStatus::no_pending_teleporter;
            return result;
        }
        const std::size_t armyIndex =
            static_cast<std::size_t>(*armyIndexValue);
        const auto* army = mapRuntime_.armyRoute(armyIndex);
        const auto* baseData = army == nullptr
            ? nullptr
            : mapRuntime_.baseRuntime().base(army->nextBaseIndex);
        if (army == nullptr) {
            result.status =
                NativeTeleporterArrivalStatus::army_record_unavailable;
            return result;
        }
        result.armySlot = *armyIndexValue;
        result.stateIndex = army->ownerStateIndex;
        result.soldierAmount = army->soldierCount;
        result.destinationBaseIndex = army->nextBaseIndex;
        if (result.stateIndex < 0 ||
            result.stateIndex >= static_cast<std::int32_t>(game::kStateCount)) {
            result.status = NativeTeleporterArrivalStatus::invalid_army_owner;
            return result;
        }
        if (baseData == nullptr || !baseData->occupied()) {
            result.status = NativeTeleporterArrivalStatus::invalid_destination;
            return result;
        }

        bool mergeAtDestination =
            baseData->ownerStateIndex == result.stateIndex;
        if (!mergeAtDestination &&
            baseData->battleAttackerStateIndex.has_value() &&
            *baseData->battleAttackerStateIndex != -1) {
            mergeAtDestination = true;
        }
        if (!mergeAtDestination && baseData->ownerStateIndex != -1) {
            const auto movingTeam =
                mapRuntime_.stateDataRuntime().teamIndex(result.stateIndex);
            const auto destinationTeam =
                mapRuntime_.stateDataRuntime().teamIndex(
                    baseData->ownerStateIndex);
            if (!movingTeam.has_value() || !destinationTeam.has_value()) {
                result.status =
                    NativeTeleporterArrivalStatus::destination_team_unavailable;
                return result;
            }
            mergeAtDestination = *movingTeam == *destinationTeam;
        }

        game::MapRouteRuntime stagedMap = mapRuntime_;
        game::SallyModeRuntimeState stagedSally = sallyModeRuntimeState_;
        if (mergeAtDestination) {
            std::array<game::AddSoldierArmyRecordSnapshot,
                       game::kAddSoldierArmyRecordCount> armySnapshot{};
            if (!stagedMap.copyAddSoldierArmySnapshot(armySnapshot)) {
                result.status =
                    NativeTeleporterArrivalStatus::army_snapshot_unavailable;
                return result;
            }
            const auto added = stagedMap.applyNativeAddSoldier(
                result.destinationBaseIndex,
                result.stateIndex,
                result.soldierAmount,
                state_.dialogExceptionValue,
                stagedSally,
                armySnapshot);
            result.addSoldier = added;
            if (!added) {
                result.status =
                    NativeTeleporterArrivalStatus::add_soldier_failed;
                return result;
            }
        } else {
            const auto handoff = stagedMap.handoffArmyToBattle(armyIndex);
            result.battleHandoff = handoff;
            if (!handoff.has_value() ||
                *handoff != game::ArmyBattleHandoffStatus::success) {
                result.status =
                    NativeTeleporterArrivalStatus::battle_handoff_failed;
                return result;
            }
        }

        if (!stagedMap.applyArmyInitPartialReset(armyIndex)) {
            result.status = NativeTeleporterArrivalStatus::army_init_failed;
            return result;
        }
        if (!stagedSally.clearTeleporterArmyAfterArrival()) {
            result.status = NativeTeleporterArrivalStatus::sally_cleanup_failed;
            return result;
        }

        mapRuntime_ = std::move(stagedMap);
        sallyModeRuntimeState_ = stagedSally;
        state_.itemUseTargetBaseA888.reset();
        if (setProcessSelector(9) != ProcessSelectorStatus::success) {
            result.status = NativeTeleporterArrivalStatus::sally_cleanup_failed;
            return result;
        }
        result.status = mergeAtDestination
            ? NativeTeleporterArrivalStatus::success_merged
            : NativeTeleporterArrivalStatus::success_battle_started;
        return result;
    }

    // ItemUsed::update increments +0x11D4 and signals completion only when the
    // new value is >30: the effect therefore begins on update pass 31. Item
    // consumption follows the exact +0xABBC/active-state predicate before the
    // UseItem EventCheck and category effect.
    [[nodiscard]] bool cancelPendingNativeItemUse() noexcept {
        if (!pendingNativeItemUse_.has_value()) return false;
        pendingNativeItemUse_.reset();
        (void)setProcessSelector(9);
        return true;
    }

    [[nodiscard]] NativeItemUsedPassResult advanceNativeItemUsedPass(
        const script::ScriptEventPredicateHost& eventHost) {
        NativeItemUsedPassResult result{};
        if (!pendingNativeItemUse_.has_value()) return result;

        PendingNativeItemUse& pending = *pendingNativeItemUse_;
        ++pending.updatePassCount;
        result.itemId = pending.itemId;
        result.itemCategory = pending.itemId % 10;
        result.inventorySlot = pending.inventorySlot;
        result.stateIndex = pending.stateIndex;
        result.generalId = pending.generalId;
        result.updatePassCount = pending.updatePassCount;
        if (pending.updatePassCount <= 30) {
            result.status = NativeItemUsedPassStatus::presenting;
            return result;
        }

        const auto inventory =
            mapRuntime_.stateDataRuntime().copyItemInventorySnapshot();
        if (!inventory.has_value()) {
            result.status = NativeItemUsedPassStatus::inventory_unavailable;
            return result;
        }
        const std::int32_t currentItem =
            (*inventory)[static_cast<std::size_t>(pending.stateIndex)]
                       [static_cast<std::size_t>(pending.inventorySlot)];
        if (currentItem != pending.itemId) {
            result.status = NativeItemUsedPassStatus::selected_item_changed;
            return result;
        }

        const auto teleporterArmy =
            sallyModeRuntimeState_.rawFields().teleporterArmyIndex;
        if (!teleporterArmy.has_value() ||
            !state_.activeStateIndexA7E8.has_value()) {
            result.status =
                NativeItemUsedPassStatus::teleporter_state_unavailable;
            return result;
        }
        const bool clearInventorySlot =
            *teleporterArmy == -1 ||
            pending.stateIndex != *state_.activeStateIndexA7E8;

        const game::MapRouteRuntime previousMap = mapRuntime_;
        const auto previousScriptSnapshot = scriptEventSnapshot_;
        const auto previousBombFields = bombItemRuntimeState_.rawFields();
        if (clearInventorySlot &&
            !mapRuntime_.stateDataRuntime().setItemInventorySlot(
                pending.stateIndex,
                static_cast<std::size_t>(pending.inventorySlot), -1)) {
            result.status = NativeItemUsedPassStatus::inventory_unavailable;
            return result;
        }

        // updateItemUsed consumes the original raw slot before UseItem enters
        // EventCheck(4,0,itemID,0). Expose that write to EventCheck predicates.
        const script::ScriptEventCheckRequest request{
            4, 0, pending.itemId, 0
        };
        result.eventCheck = runScriptEventCheck(request, eventHost);
        const auto eventStatus = result.eventCheck->status;
        const bool eventCheckCompleted =
            eventStatus == script::ScriptEventCheckStatus::reserved_active ||
            eventStatus == script::ScriptEventCheckStatus::queued ||
            eventStatus == script::ScriptEventCheckStatus::not_found ||
            eventStatus == script::ScriptEventCheckStatus::winner_present;
        if (!eventCheckCompleted) {
            mapRuntime_ = previousMap;
            if (previousScriptSnapshot.has_value()) {
                restoreNativeScriptEventSnapshot(*previousScriptSnapshot);
            }
            bombItemRuntimeState_.restoreRawFields(previousBombFields);
            result.status = NativeItemUsedPassStatus::script_event_failed;
            return result;
        }

        if (result.itemCategory == 6) {
            const auto& sally = sallyModeRuntimeState_.rawFields();
            std::optional<std::int32_t> sourceBaseIndex =
                pending.teleporterSourceBaseIndex;
            if (!sourceBaseIndex.has_value()) {
                // Manual Sally Teleporter prepared its provisional army before
                // ItemUsed and moved it to +0xABBC at destination selection.
                if (!sally.selectedBaseIndex.has_value() ||
                    !sally.provisionalArmyIndex.has_value() ||
                    *sally.provisionalArmyIndex != -1) {
                    mapRuntime_ = previousMap;
                    if (previousScriptSnapshot.has_value()) {
                        restoreNativeScriptEventSnapshot(*previousScriptSnapshot);
                    }
                    bombItemRuntimeState_.restoreRawFields(previousBombFields);
                    result.status =
                        NativeItemUsedPassStatus::teleporter_state_unavailable;
                    return result;
                }
                sourceBaseIndex = sally.selectedBaseIndex;
            }
            if (!teleporterArmy.has_value() || *teleporterArmy < 0 ||
                !state_.itemUseTargetBaseA888.has_value() ||
                *state_.itemUseTargetBaseA888 != pending.baseIndex ||
                *sourceBaseIndex < 0 ||
                *sourceBaseIndex >= static_cast<std::int32_t>(game::kBaseCount)) {
                mapRuntime_ = previousMap;
                if (previousScriptSnapshot.has_value()) {
                    restoreNativeScriptEventSnapshot(*previousScriptSnapshot);
                }
                bombItemRuntimeState_.restoreRawFields(previousBombFields);
                result.status =
                    NativeItemUsedPassStatus::teleporter_state_unavailable;
                return result;
            }
            const auto* teleporter =
                mapRuntime_.armyRoute(static_cast<std::size_t>(*teleporterArmy));
            if (teleporter == nullptr ||
                teleporter->ownerStateIndex != pending.stateIndex ||
                (pending.teleporterSourceBaseIndex.has_value() &&
                 teleporter->sourceBaseIndex != *sourceBaseIndex) ||
                teleporter->nextBaseIndex != pending.baseIndex ||
                teleporter->soldierCount <= 0) {
                mapRuntime_ = previousMap;
                if (previousScriptSnapshot.has_value()) {
                    restoreNativeScriptEventSnapshot(*previousScriptSnapshot);
                }
                bombItemRuntimeState_.restoreRawFields(previousBombFields);
                result.status =
                    NativeItemUsedPassStatus::teleporter_state_unavailable;
                return result;
            }

            result.teleporterEffect = NativeTeleporterEffectRequest{
                pending.itemId,
                pending.inventorySlot,
                pending.stateIndex,
                *sourceBaseIndex,
                pending.baseIndex,
                *teleporterArmy,
                teleporter->soldierCount
            };
            pendingNativeItemUse_.reset();
            if (setProcessSelector(14) != ProcessSelectorStatus::success) {
                mapRuntime_ = previousMap;
                if (previousScriptSnapshot.has_value()) {
                    restoreNativeScriptEventSnapshot(*previousScriptSnapshot);
                }
                bombItemRuntimeState_.restoreRawFields(previousBombFields);
                result.teleporterEffect.reset();
                result.status =
                    NativeItemUsedPassStatus::teleporter_state_unavailable;
                return result;
            }
            result.status = NativeItemUsedPassStatus::completed;
            return result;
        } else if (result.itemCategory == 4) {
            const auto holdEffect = game::applyNativeHoldItemUse(
                mapRuntime_, pending.stateIndex, pending.itemId);
            result.holdEffect = holdEffect;
            if (!holdEffect) {
                mapRuntime_ = previousMap;
                if (previousScriptSnapshot.has_value()) {
                    restoreNativeScriptEventSnapshot(*previousScriptSnapshot);
                }
                bombItemRuntimeState_.restoreRawFields(previousBombFields);
                result.status = NativeItemUsedPassStatus::hold_effect_failed;
                return result;
            }
        } else if (result.itemCategory == 5) {
            const auto shieldEffect = game::applyNativeShieldItemUse(
                mapRuntime_, pending.stateIndex,
                pending.baseIndex, pending.itemId);
            result.shieldEffect = shieldEffect;
            if (!shieldEffect) {
                mapRuntime_ = previousMap;
                if (previousScriptSnapshot.has_value()) {
                    restoreNativeScriptEventSnapshot(*previousScriptSnapshot);
                }
                bombItemRuntimeState_.restoreRawFields(previousBombFields);
                result.status = NativeItemUsedPassStatus::shield_effect_failed;
                return result;
            }
        } else if (result.itemCategory == 7) {
            const auto bombEffect = game::applyNativeBombItemUse(
                mapRuntime_, pending.stateIndex, pending.baseIndex,
                pending.itemId);
            result.bombEffect = bombEffect;
            if (!bombEffect) {
                mapRuntime_ = previousMap;
                if (previousScriptSnapshot.has_value()) {
                    restoreNativeScriptEventSnapshot(*previousScriptSnapshot);
                }
                bombItemRuntimeState_.restoreRawFields(previousBombFields);
                result.status = NativeItemUsedPassStatus::bomb_effect_failed;
                return result;
            }
        } else if (result.itemCategory == 8) {
            const auto fieldHqEffect = game::applyNativeFieldHqItemUse(
                mapRuntime_, pending.stateIndex, pending.baseIndex,
                pending.itemId);
            result.fieldHqEffect = fieldHqEffect;
            if (!fieldHqEffect) {
                mapRuntime_ = previousMap;
                if (previousScriptSnapshot.has_value()) {
                    restoreNativeScriptEventSnapshot(*previousScriptSnapshot);
                }
                bombItemRuntimeState_.restoreRawFields(previousBombFields);
                result.status = NativeItemUsedPassStatus::field_hq_effect_failed;
                return result;
            }
        } else if (result.itemCategory == 9) {
            const auto draftEffect = game::applyNativeDraftItemUse(
                mapRuntime_, pending.stateIndex, pending.baseIndex,
                pending.itemId, state_.dialogExceptionValue,
                sallyModeRuntimeState_);
            result.draftEffect = draftEffect;
            if (!draftEffect) {
                mapRuntime_ = previousMap;
                if (previousScriptSnapshot.has_value()) {
                    restoreNativeScriptEventSnapshot(*previousScriptSnapshot);
                }
                bombItemRuntimeState_.restoreRawFields(previousBombFields);
                result.status = NativeItemUsedPassStatus::draft_effect_failed;
                return result;
            }
        } else {
            const auto ordinaryEffect = game::applyNativeOrdinaryItemUse(
                mapRuntime_, pending.stateIndex, pending.itemId);
            result.ordinaryEffect = ordinaryEffect;
            if (!ordinaryEffect) {
                mapRuntime_ = previousMap;
                if (previousScriptSnapshot.has_value()) {
                    restoreNativeScriptEventSnapshot(*previousScriptSnapshot);
                }
                bombItemRuntimeState_.restoreRawFields(previousBombFields);
                result.status = NativeItemUsedPassStatus::ordinary_effect_failed;
                return result;
            }
        }

        // Game::UseItem receives the category selector (itemId % 10).
        // Categories 0..4 collect all owned BASE_DATA positions; categories
        // 8 and 9 call ItemEffect::setPosition for the selected base.
        if ((result.itemCategory >= 0 && result.itemCategory <= 4) ||
            result.itemCategory == 8 || result.itemCategory == 9) {
            ++nativeItemEffectPresentationGeneration_;
            if (nativeItemEffectPresentationGeneration_ == 0u) {
                ++nativeItemEffectPresentationGeneration_;
            }
            const std::int32_t presentationBase =
                (result.itemCategory == 8 || result.itemCategory == 9)
                    ? pending.baseIndex : -1;
            nativeItemEffectPresentationRequest_ =
                NativeItemEffectPresentationRequest{
                    nativeItemEffectPresentationGeneration_,
                    result.itemCategory,
                    result.stateIndex,
                    presentationBase
                };
        }

        pendingNativeItemUse_.reset();
        (void)setProcessSelector(9);
        result.status = NativeItemUsedPassStatus::completed;
        return result;
    }

private:
    void updateSortedBaseData() override {
        lastSuspendSortedBaseUpdateStatus_ = mapRuntime_.updateSortedBaseData();
    }

    std::optional<game::SortedBaseDataUpdateStatus>
        lastSuspendSortedBaseUpdateStatus_{};

    GameEngineState state_{};
    // This is the process-local Game::Common::Rand object, not a Game field.
    // applyNativeGameStart(false/true) deliberately leaves it untouched.
    std::optional<battle::NativeMt19937> gameLocalRandomEngine_{};
    std::optional<game::NativeCannonTurnEndResult>
        lastNativeCannonTurnEndResult_{};
    std::optional<game::NativeCannonBombardPassResult>
        lastNativeCannonBombardResult_{};
    game::MapRouteRuntime mapRuntime_;
    game::OverrideMapRuntime overrideMapRuntime_{};
    game::OverrideMapRewriteRuntime overrideMapRewriteRuntime_{};
    game::BombItemRuntimeState bombItemRuntimeState_{};
    game::SallyModeRuntimeState sallyModeRuntimeState_{};
    game::GameTurnCountdownRuntime turnEndCountdownRuntime_{};
    std::optional<script::ScriptEventRuntimeSnapshot> scriptEventSnapshot_{};
    std::optional<NativeSetGameEndPendingEventCheck>
        pendingSetGameEndEventCheck_{};
    bool process9SetGameEndPhasePending_{false};
    script::ScriptEventTextRuntime eventTextRuntime_{};
    std::optional<script::ScriptEventControllerResult> lastNativeEventCtrlResult_{};
    std::optional<script::ScriptEventFlagCommandError>
        lastNativeEventFlagCommandError_{};
    std::optional<script::ScriptExpressionAction3Error>
        lastNativeExpressionAction3Error_{};
    std::vector<game::BetrayFuncResult> nativeExpressionAction3Results_{};
    std::optional<script::ScriptExpressionAction4Error>
        lastNativeExpressionAction4Error_{};
    std::optional<script::ScriptExpressionAction5Error>
        lastNativeExpressionAction5Error_{};
    std::optional<script::ScriptExpressionAction6Error>
        lastNativeExpressionAction6Error_{};
    std::optional<script::ScriptSubstituteCommandError>
        lastNativeSubstituteCommandError_{};
    std::optional<script::ScriptMapFillCommandError>
        lastNativeMapFillCommandError_{};
    std::optional<game::OverrideMapRuntimeResult>
        lastNativeMapFillCommandResult_{};
    std::optional<PendingNativeItemUse> pendingNativeItemUse_{};
    std::uint64_t nativeItemEffectPresentationGeneration_{0};
    std::optional<NativeItemEffectPresentationRequest>
        nativeItemEffectPresentationRequest_{};
    std::array<ProcessHandler, kNativeProcessDispatchCount> processHandlers_{};
};

} // namespace hills_and_rivers::engine
