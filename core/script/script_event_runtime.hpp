#pragma once

// Narrow portable projection of Script::EventCheck/ReserveScript. It models
// only the descriptor fields and queue state confirmed in both native slices.
// ScriptFunc/EventCtrl and the remaining event predicates stay host-owned.

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <vector>

#include "../events/native_event_flags.hpp"
#include "../game/map_state.hpp"
#include "../game/state_data_native_snapshot.hpp"

namespace hills_and_rivers::script {

inline constexpr std::size_t kNativeScriptEventQueueCapacity = 16;
inline constexpr std::size_t kNativeScriptEventDescriptorBytes = 30;
inline constexpr std::size_t kNativeScriptSubstitutionSlotCount = 20;
// Script type-5 uses the native fixed-size Game ARMY_DATA table.
inline constexpr std::size_t kNativeExpressionEventArmyRecordCount = 30;
inline constexpr std::size_t kNativeScriptSuspendWordCount = 72;
inline constexpr std::size_t kNativeScriptSubstitutionSuspendFirstWord = 31;
using ScriptEventDescriptorRaw =
    std::array<std::uint8_t, kNativeScriptEventDescriptorBytes>;

class ScriptTutorialMessageHost {
public:
    virtual ~ScriptTutorialMessageHost() = default;
    virtual void setTutorialMessageNo(std::int32_t messageNo) const = 0;
};
inline constexpr std::int32_t kScriptTimerUnitsPerEventStep = 30;
inline constexpr std::int32_t kScriptTimerCountUpTerminalBoundary = 0xA44B;
inline constexpr std::int16_t kScriptExtraEventAlwaysMatchTurn = 0x270F;
inline constexpr std::uint8_t kScriptTimerCountUpFlag = 0x02u;

struct ScriptEventQueueSnapshot {
    std::int32_t activeEventIndex{-1};
    std::array<std::int32_t, kNativeScriptEventQueueCapacity> pendingEventIndices{{
        -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1
    }};
    // Script +0x10C is not cleared by ScriptStackClear; unknown stays unknown
    // until the idle ReserveScript branch explicitly writes zero.
    std::optional<std::int32_t> commandCursor{};
    std::int32_t operationState{-1};       // Script +0x110
    std::int32_t deferredStartIndex{-1};   // Script +0x118
    std::int32_t skipTarget11C{-1};        // Script +0x11C; isSkipable iff != -1
    // Constructor seeds zero; RunStartScript sets one. ScriptInit and
    // ScriptStackClear do not reset this Script +0xB48 byte.
    std::uint8_t scriptFuncContinuationGateB48{0};
    // Script +0x114; written by opcode 28 and consumed only while +0x110 == 28.
    std::optional<std::int32_t> waitRemainder114{};
    // Script +0xB44: written only by ReserveScript's queue-full Tutorial path
    // when Game +0xA7E4 == 2 and the requested index is not 2/7/8/9/10.
    std::optional<std::int32_t> tutorialEventIndexB44{};
};

[[nodiscard]] inline bool isScriptSkipable(
    const ScriptEventQueueSnapshot& snapshot) noexcept {
    return snapshot.skipTarget11C != -1;
}

enum class ScriptEventQueueStatus {
    activated,
    queued,
    no_active_event,
    active_event_ended,
    queue_full_fallback_required,
    invalid_event_index,
    activated_queue_full_fallback
};

struct ScriptEventQueueResult {
    ScriptEventQueueStatus status{ScriptEventQueueStatus::invalid_event_index};
    std::optional<std::int32_t> eventIndex{};
    std::optional<std::size_t> queueSlot{};
    bool endEventSceneRequested{false};
    bool queueFullFallbackUsed{false};
    std::optional<std::int32_t> tutorialMessageNo{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ScriptEventQueueStatus::activated ||
               status == ScriptEventQueueStatus::queued ||
               status == ScriptEventQueueStatus::activated_queue_full_fallback ||
               status == ScriptEventQueueStatus::active_event_ended;
    }
};

enum class ScriptRunStartStatus {
    started_without_deferred_event,
    deferred_event_activated,
    deferred_event_queued,
    reserve_fallback_required,
    invalid_deferred_event,
};

struct ScriptRunStartResult {
    ScriptRunStartStatus status{ScriptRunStartStatus::invalid_deferred_event};
    std::optional<std::int32_t> eventIndex{};
    std::optional<std::size_t> queueSlot{};
    bool scriptFuncContinuationGateEnabled{false};
    bool queueFullFallbackUsed{false};
    std::optional<std::int32_t> tutorialMessageNo{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ScriptRunStartStatus::started_without_deferred_event ||
               status == ScriptRunStartStatus::deferred_event_activated ||
               status == ScriptRunStartStatus::deferred_event_queued;
    }
};

class ScriptEventQueueRuntime {
public:
    [[nodiscard]] const ScriptEventQueueSnapshot& state() const noexcept {
        return state_;
    }

    void restoreState(const ScriptEventQueueSnapshot& snapshot) noexcept {
        state_ = snapshot;
    }

    [[nodiscard]] ScriptEventQueueSnapshot copyState() const noexcept {
        return state_;
    }

    // RunStartScript releases the single deferred +0x118 event through the
    // normal ReserveScript queue. It clears +0x118 and sets +0xB48 to one even
    // when no deferred event was pending. A full queue uses ReserveScript's
    // native direct-activation fallback and retains the queued sixteen words.
    [[nodiscard]] ScriptRunStartResult runStartScript(
        std::optional<std::int32_t> dialogExceptionValue = std::nullopt,
        const ScriptTutorialMessageHost* tutorialHost = nullptr) noexcept {
        ScriptRunStartResult result{};
        const std::int32_t deferredIndex = state_.deferredStartIndex;
        if (deferredIndex == -1) {
            result.status = ScriptRunStartStatus::started_without_deferred_event;
        } else {
            const ScriptEventQueueResult reservation =
                reserveScript(deferredIndex, dialogExceptionValue, tutorialHost);
            result.eventIndex = deferredIndex;
            result.queueSlot = reservation.queueSlot;
            result.queueFullFallbackUsed = reservation.queueFullFallbackUsed;
            result.tutorialMessageNo = reservation.tutorialMessageNo;
            if (reservation.status ==
                ScriptEventQueueStatus::queue_full_fallback_required) {
                result.status = ScriptRunStartStatus::reserve_fallback_required;
                return result;
            }
            if (!reservation) {
                result.status = ScriptRunStartStatus::invalid_deferred_event;
                return result;
            }
            result.status =
                (reservation.status == ScriptEventQueueStatus::activated ||
                 reservation.status ==
                    ScriptEventQueueStatus::activated_queue_full_fallback)
                ? ScriptRunStartStatus::deferred_event_activated
                : ScriptRunStartStatus::deferred_event_queued;
        }

        state_.deferredStartIndex = -1;
        state_.scriptFuncContinuationGateB48 = 1;
        result.scriptFuncContinuationGateEnabled = true;
        return result;
    }

    // LoadMapEvent's setup sequence calls ScriptStackClear (queue, active
    // event, operation state and deferred-start word), then separately stores
    // -1 to Script +0x11C before ScriptInit. The current +0x10C cursor is not
    // in the ScriptStackClear write set and is deliberately preserved.
    void resetForMapLoad() noexcept {
        state_.activeEventIndex = -1;
        state_.pendingEventIndices.fill(-1);
        state_.operationState = -1;
        state_.deferredStartIndex = -1;
        state_.skipTarget11C = -1;
    }

    // ReserveScript: activate immediately when Script +0x108 is -1;
    // otherwise insert into the first -1 slot of the native 16-entry queue.
    // Once all sixteen slots are occupied, the paired native implementation
    // directly activates the new event and leaves all pending words untouched.
    [[nodiscard]] ScriptEventQueueResult reserveScript(
        std::int32_t eventIndex,
        std::optional<std::int32_t> dialogExceptionValue = std::nullopt,
        const ScriptTutorialMessageHost* tutorialHost = nullptr) noexcept {
        ScriptEventQueueResult result{};
        result.eventIndex = eventIndex;
        if (eventIndex < 0) {
            result.status = ScriptEventQueueStatus::invalid_event_index;
            return result;
        }

        if (state_.activeEventIndex == -1) {
            activate(eventIndex);
            result.status = ScriptEventQueueStatus::activated;
            return result;
        }

        for (std::size_t slot = 0; slot < state_.pendingEventIndices.size(); ++slot) {
            if (state_.pendingEventIndices[slot] != -1) continue;
            state_.pendingEventIndices[slot] = eventIndex;
            result.status = ScriptEventQueueStatus::queued;
            result.queueSlot = slot;
            return result;
        }

        // Tutorial mode (Game +0xA7E4 == 2) has a second, ordered side path
        // before generic activation. ARMv6/ARMv7 exclude event indices
        // 2,7,8,9,10 from the +0xB44 write. For all other indices they store
        // the event index; table branches map 0->4, 1->12, 3->16, 5->8 for
        // WarInfo::setTutorialMessageNo. Other indices have no message call.
        if (dialogExceptionValue == std::optional<std::int32_t>{2} &&
            eventIndex != 2 && eventIndex != 7 && eventIndex != 8 &&
            eventIndex != 9 && eventIndex != 10) {
            state_.tutorialEventIndexB44 = eventIndex;
            switch (eventIndex) {
            case 0: result.tutorialMessageNo = 4; break;
            case 1: result.tutorialMessageNo = 12; break;
            case 3: result.tutorialMessageNo = 16; break;
            case 5: result.tutorialMessageNo = 8; break;
            default: break;
            }
            if (result.tutorialMessageNo.has_value() && tutorialHost != nullptr) {
                tutorialHost->setTutorialMessageNo(*result.tutorialMessageNo);
            }
        }

        // Native queue-full fallback (ARMv6 ReserveScript 0x721F4,
        // ARMv7 0x709CC): bypass the pending array and replace the active
        // event. The existing sixteen queued indices are intentionally kept.
        // activate() writes the observed +0x108/+0x10C/+0x110/+0x11C fields.
        activate(eventIndex);
        result.status = ScriptEventQueueStatus::activated_queue_full_fallback;
        result.queueFullFallbackUsed = true;
        return result;
    }

    // ScriptFuncEnd: clear the active event, then promote queue[0] and shift
    // the remaining 15 words. EventCtrl execution/endEventScene is external.
    [[nodiscard]] ScriptEventQueueResult finishActiveScript() noexcept {
        ScriptEventQueueResult result{};
        if (state_.activeEventIndex == -1) {
            result.status = ScriptEventQueueStatus::no_active_event;
            return result;
        }

        const std::int32_t completed = state_.activeEventIndex;
        state_.activeEventIndex = -1;
        state_.operationState = -1;
        result.eventIndex = completed;
        result.endEventSceneRequested = true;

        const std::int32_t next = state_.pendingEventIndices[0];
        if (next == -1) {
            result.status = ScriptEventQueueStatus::active_event_ended;
            return result;
        }

        activate(next);
        for (std::size_t slot = 0;
             slot + 1 < state_.pendingEventIndices.size(); ++slot) {
            state_.pendingEventIndices[slot] =
                state_.pendingEventIndices[slot + 1];
        }
        state_.pendingEventIndices.back() = -1;
        result.status = ScriptEventQueueStatus::active_event_ended;
        result.queueSlot = 0;
        return result;
    }

private:
    void activate(std::int32_t eventIndex) noexcept {
        state_.activeEventIndex = eventIndex;
        state_.commandCursor = 0;
        state_.operationState = -1;
        // ReserveScript has no native Script +0x118 writer. The deferred type-1
        // slot is cleared only by ScriptStackClear or RunStartScript.
        state_.skipTarget11C = -1;
    }

    ScriptEventQueueSnapshot state_{};
};

struct ScriptEventDescriptorState {
    // When loaded from MapEvent, keep the full native 30-byte record available
    // to injected IsEventAppear and type-2/3 predicate implementations.
    std::optional<ScriptEventDescriptorRaw> rawDescriptorBytes{};
    std::int8_t eventType{};                 // descriptor +1
    std::int8_t selector{};                  // descriptor +18
    std::optional<std::int8_t> signedByte19{};      // type-4 selector 0
    std::optional<std::int16_t> signedWord19{};     // type-4 selector 1 / type-5 interval
    std::optional<std::int8_t> intervalEnabled21{}; // descriptor +21
    std::optional<std::int16_t> timerTarget22{};    // descriptor +22..+23
    std::optional<std::int8_t> timerFired24{};      // descriptor +24
};

struct ScriptEventDescriptorTableSnapshot {
    // LoadMapEvent copies exactly 30 bytes per descriptor; the following signed
    // BE16 nested-command count and command strings are separate resources.
    // Keeping raw bytes here preserves every field not yet projected.
    std::vector<ScriptEventDescriptorRaw> descriptors{};
};

// IsEventAppear passes descriptor +7 as ConditionCheck's numeric condition
// type and starts the condition payload at +8. Category 1 reads a signed BE16
// EventFlag index from +8..+9, the group selector from +10 low 7 bits, and the
// expected flag state from +10 high bit. Native EventFlag is called with
// operation 3 (check only).
[[nodiscard]] inline std::optional<bool> evaluateConditionCheckType1(
    const ScriptEventDescriptorRaw& descriptor,
    const events::EventFlagState& eventFlags) noexcept {
    if (descriptor[6] == 0u || descriptor[7] != 1u) {
        return std::nullopt;
    }

    const std::uint16_t rawIndex = static_cast<std::uint16_t>(
        (static_cast<std::uint16_t>(descriptor[8]) << 8u) |
        static_cast<std::uint16_t>(descriptor[9]));
    const std::int32_t bitIndex = rawIndex < 0x8000u
        ? static_cast<std::int32_t>(rawIndex)
        : static_cast<std::int32_t>(rawIndex) - 0x10000;
    const std::int32_t groupSelector =
        static_cast<std::int32_t>(descriptor[10] & 0x7Fu);
    const bool expectedSet = (descriptor[10] & 0x80u) != 0u;

    // EventFlag is a non-const legacy method. A copy guarantees the
    // operation-3 query cannot mutate engine-owned words.
    events::EventFlagState readOnlyFlags = eventFlags;
    const events::EventFlagResult checked = events::executeEventFlag(
        readOnlyFlags, groupSelector, bitIndex, 3);
    const bool actualSet = checked.nativeReturnValue != 0;
    return actualSet == expectedSet;
}

// IsEventAppear passes descriptor +7 == 2 to Game::getItemCount.
// +8 is a signed STATE_DATA selector (-1 = all four states; 0..3 = one row),
// +9 is an unsigned exact item value, and +10 is the strict greater-than
// threshold. This consumes only a complete imported native inventory snapshot.
[[nodiscard]] inline std::optional<bool> evaluateConditionCheckType2(
    const ScriptEventDescriptorRaw& descriptor,
    const game::StateDataItemInventorySnapshot* inventories) noexcept {
    if (descriptor[6] == 0u || descriptor[7] != 2u ||
        inventories == nullptr) {
        return std::nullopt;
    }

    const std::uint8_t rawStateIndex = descriptor[8];
    const std::int32_t stateIndex = rawStateIndex < 0x80u
        ? static_cast<std::int32_t>(rawStateIndex)
        : static_cast<std::int32_t>(rawStateIndex) - 0x100;
    const std::int32_t itemValue = static_cast<std::int32_t>(descriptor[9]);
    const std::int32_t threshold = static_cast<std::int32_t>(descriptor[10]);

    std::int32_t count = 0;
    if (stateIndex == -1) {
        for (const auto& inventory : *inventories) {
            for (const std::int32_t slotValue : inventory) {
                if (slotValue == itemValue) ++count;
            }
        }
    } else {
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(inventories->size())) {
            return std::nullopt;
        }
        for (const std::int32_t slotValue :
             (*inventories)[static_cast<std::size_t>(stateIndex)]) {
            if (slotValue == itemValue) ++count;
        }
    }

    return count > threshold;
}

// Read-only sources currently present in GameEngineRuntime/MapRouteRuntime
// plus the Script-owned substitution words. Missing values remain unavailable;
// the resolver does not invent unowned alive-state or event-army values.
struct ScriptExpressionVariableInputs {
    std::optional<std::int32_t> turnCountA7F8{};
    // GetExpressionVariable type 0 / argument 2 reads signed Script +0x10
    // and divides by 30. This is the same owned word exposed as Game +0x14
    // when Game embeds Script at +0x04; it is not the timer flag byte +0x0C.
    std::optional<std::int32_t> scriptTimerValueA714{};
    // Native GetAliveStateCount() counts only mask-selected states whose
    // four-byte Game +0xA810 ruin flag is false. Missing flags stay unknown.
    std::optional<std::int32_t> aliveStateCount{};
    std::optional<std::int32_t> neutralBaseCount{};
    std::array<std::optional<std::int32_t>, 4> baseCountByState{};
    // GetExpressionVariable type 2 argument 0..4 maps to GetSoldier(-1..3).
    // Missing faction values indicate that the complete 30-row ARMY_DATA
    // snapshot is not owned; the neutral value needs BASE_DATA only.
    std::array<std::optional<std::int32_t>, 5>
        soldierCountByExpressionArgument{};
    std::array<std::optional<std::int32_t>, 4> teamIndexByState{};
    std::array<std::optional<std::int32_t>, 4> generalIndexByState{};
    // GetExpressionVariable type 5 reads Game +0xA800. Known -1 means no
    // current event army; otherwise arguments 0..2 read ARMY_DATA +0/+8/+14.
    // Unknown Game ownership and an unowned active row remain unavailable.
    std::optional<std::int32_t> eventArmyIndexA800{};
    std::array<std::optional<std::int32_t>, 3> eventArmyArguments{};
    // GetExpressionVariable type 6, arguments 0..19, reads the matching
    // signed Script +0x78 word. A fresh untouched slot remains nullopt.
    std::array<std::optional<std::int32_t>, kNativeScriptSubstitutionSlotCount>
        scriptSubstitutionSlots{};
};

// Native Game::getAliveStateCount(): inspect only the four state bits
// represented by Game +0xA7EC and count selected entries whose ruin flag is
// false. A zero relevant mask returns zero without reading the ruin array;
// otherwise an absent mask/ruin snapshot remains unavailable.
[[nodiscard]] inline std::optional<std::int32_t> evaluateGetAliveStateCount(
    std::optional<std::uint32_t> enteredStateMaskA7EC,
    const std::optional<std::array<bool, 4>>& ruinStateFlagsA810) noexcept {
    if (!enteredStateMaskA7EC.has_value()) return std::nullopt;
    const std::uint32_t selected = *enteredStateMaskA7EC & 0x0Fu;
    if (selected == 0u) return std::int32_t{0};
    if (!ruinStateFlagsA810.has_value()) return std::nullopt;

    std::int32_t aliveCount = 0;
    for (std::size_t stateIndex = 0; stateIndex < 4u; ++stateIndex) {
        const std::uint32_t bit = std::uint32_t{1} <<
            static_cast<unsigned>(stateIndex);
        if ((selected & bit) != 0u &&
            !(*ruinStateFlagsA810)[stateIndex]) {
            ++aliveCount;
        }
    }
    return aliveCount;
}

namespace script_event_expression_detail {

[[nodiscard]] inline std::int32_t readSignedByte(
    std::uint8_t value) noexcept {
    return value < 0x80u
        ? static_cast<std::int32_t>(value)
        : static_cast<std::int32_t>(value) - 0x100;
}

[[nodiscard]] inline std::int32_t readSignedBigEndian16(
    const ScriptEventDescriptorRaw& descriptor,
    std::size_t offset) noexcept {
    const std::uint16_t bits = static_cast<std::uint16_t>(
        (static_cast<std::uint16_t>(descriptor[offset]) << 8u) |
        static_cast<std::uint16_t>(descriptor[offset + 1u]));
    return bits < 0x8000u
        ? static_cast<std::int32_t>(bits)
        : static_cast<std::int32_t>(bits) - 0x10000;
}

[[nodiscard]] inline std::int32_t readSignedBigEndian32(
    const ScriptEventDescriptorRaw& descriptor,
    std::size_t offset) noexcept {
    const std::uint32_t bits =
        (static_cast<std::uint32_t>(descriptor[offset]) << 24u) |
        (static_cast<std::uint32_t>(descriptor[offset + 1u]) << 16u) |
        (static_cast<std::uint32_t>(descriptor[offset + 2u]) << 8u) |
        static_cast<std::uint32_t>(descriptor[offset + 3u]);
    return bits < 0x80000000u
        ? static_cast<std::int32_t>(bits)
        : static_cast<std::int32_t>(
              static_cast<std::int64_t>(bits) - 0x100000000LL);
}

} // namespace script_event_expression_detail

// Mirrors the proven selector branches in Script::GetExpressionVariable.
// A numeric zero is returned for documented unsupported type/argument pairs;
// nullopt means that this valid source is not owned by the current runtime yet.
[[nodiscard]] inline std::optional<std::int32_t>
resolveScriptExpressionVariable(
    std::int32_t type,
    std::int32_t argument,
    const ScriptExpressionVariableInputs& inputs) noexcept {
    switch (type) {
    case 0:
        if (argument == 0) return inputs.aliveStateCount;
        if (argument == 1) return inputs.turnCountA7F8;
        if (argument == 2) {
            if (!inputs.scriptTimerValueA714.has_value()) return std::nullopt;
            // Native signed multiply/shift sequence is C++ signed integer
            // division by 30, which truncates toward zero on negative values.
            return *inputs.scriptTimerValueA714 / 30;
        }
        return std::int32_t{0};
    case 1:
        if (argument == 0) return inputs.neutralBaseCount;
        if (argument >= 1 && argument <= 4) {
            return inputs.baseCountByState[
                static_cast<std::size_t>(argument - 1)];
        }
        return std::int32_t{0};
    case 2:
        // The native GetExpressionVariable caller maps argument 0..4 to
        // Game::getSoldierCount(argument-1); invalid selectors return zero.
        if (argument >= 0 && argument <= 4) {
            return inputs.soldierCountByExpressionArgument[
                static_cast<std::size_t>(argument)];
        }
        return std::int32_t{0};
    case 3:
        if (argument >= 0 && argument < 4) {
            return inputs.teamIndexByState[static_cast<std::size_t>(argument)];
        }
        return std::nullopt;
    case 4:
        if (argument >= 0 && argument < 4) {
            return inputs.generalIndexByState[static_cast<std::size_t>(argument)];
        }
        return std::nullopt;
    case 5:
        if (!inputs.eventArmyIndexA800.has_value()) return std::nullopt;
        // Game::hasEventArmy() is true exactly when Game +0xA800 != -1.
        if (*inputs.eventArmyIndexA800 == -1) return std::int32_t{0};
        // The native GetExpressionVariable switch returns zero for every
        // unsupported signed argument, even when an army is active.
        if (argument < 0 || argument > 2) return std::int32_t{0};
        // Native getters index a fixed 30-row array without an explicit
        // bounds check. Guard the portable projection instead of emulating
        // an invalid native array access.
        if (*inputs.eventArmyIndexA800 < 0 ||
            *inputs.eventArmyIndexA800 >=
                static_cast<std::int32_t>(kNativeExpressionEventArmyRecordCount)) {
            return std::nullopt;
        }
        return inputs.eventArmyArguments[static_cast<std::size_t>(argument)];
    case 6:
        // Valid slots preserve unknown state; invalid indexes take the
        // native zero-return path before indexing the optional array.
        if (argument >= 0 &&
            argument < static_cast<std::int32_t>(kNativeScriptSubstitutionSlotCount)) {
            return inputs.scriptSubstitutionSlots[
                static_cast<std::size_t>(argument)];
        }
        return std::int32_t{0};
    default:
        return std::int32_t{0};
    }
}

// Native ConditionCheck category 0: two signed expression values are compared
// using the signed operator byte. Descriptor +12 enables the second variable
// lookup only when its signed value is exactly 1; otherwise +14..+17 is an
// immediate signed BE32 value.
[[nodiscard]] inline std::optional<bool> evaluateConditionCheckType0(
    const ScriptEventDescriptorRaw& descriptor,
    const ScriptExpressionVariableInputs* inputs) noexcept {
    if (descriptor[6] == 0u || descriptor[7] != 0u || inputs == nullptr) {
        return std::nullopt;
    }

    const std::int32_t firstType =
        script_event_expression_detail::readSignedByte(descriptor[8]);
    const std::int32_t firstArgument =
        script_event_expression_detail::readSignedBigEndian16(descriptor, 9);
    const auto firstValue = resolveScriptExpressionVariable(
        firstType, firstArgument, *inputs);
    if (!firstValue.has_value()) return std::nullopt;

    const std::int32_t operation =
        script_event_expression_detail::readSignedByte(descriptor[11]);
    if (operation < 0 || operation > 5) return std::nullopt;

    std::optional<std::int32_t> secondValue{};
    if (script_event_expression_detail::readSignedByte(descriptor[12]) == 1) {
        const std::int32_t secondType =
            script_event_expression_detail::readSignedByte(descriptor[13]);
        const std::int32_t secondArgument =
            script_event_expression_detail::readSignedBigEndian32(descriptor, 14);
        secondValue = resolveScriptExpressionVariable(
            secondType, secondArgument, *inputs);
        if (!secondValue.has_value()) return std::nullopt;
    } else {
        secondValue =
            script_event_expression_detail::readSignedBigEndian32(descriptor, 14);
    }

    switch (operation) {
    case 0: return *firstValue == *secondValue;
    case 1: return *firstValue != *secondValue;
    case 2: return *firstValue < *secondValue;
    case 3: return *firstValue > *secondValue;
    case 4: return *firstValue <= *secondValue;
    case 5: return *firstValue >= *secondValue;
    default: return std::nullopt;
    }
}

// IsEventAppear passes descriptor +7 == 5 to ConditionCheck for the
// Game::isEntryState(index) branch. The payload is two unsigned bytes:
 // +8 selects a bit in the Game +0xA7EC mask; +9 is compared directly to
 // the native 0/1 return value. The documented mask is 32 bits. Indices
 // outside 0..31 stay delegated rather than guessing ARM shift edge behavior.
[[nodiscard]] inline std::optional<bool> evaluateConditionCheckType5(
    const ScriptEventDescriptorRaw& descriptor,
    std::optional<std::uint32_t> enteredStateMaskA7EC) noexcept {
    if (descriptor[6] == 0u || descriptor[7] != 5u ||
        !enteredStateMaskA7EC.has_value()) {
        return std::nullopt;
    }

    const std::uint32_t bitIndex = descriptor[8];
    if (bitIndex >= 32u) {
        return std::nullopt;
    }

    const std::uint8_t actual = static_cast<std::uint8_t>(
        ((*enteredStateMaskA7EC >> bitIndex) & 1u) != 0u ? 1u : 0u);
    return actual == descriptor[9];
}

// Four optional STATE_DATA +0x04 values consumed by Game::isHeadEmpty.
// Keeping only these signed head-base indices avoids duplicating the wider
// StateDataRuntime representation in Script.
using ScriptEventMainHeadBaseIndices =
    std::array<std::optional<std::int32_t>, 4>;

inline constexpr std::size_t kNativeScriptBaseDataCount = 100;

// Minimal read-only owner projection required by ConditionCheck category 3.
// BASE_DATA +0x04 and +0x00 are retained independently: subtype 0 compares
// the raw owner state even when the record is unoccupied, while subtype 2
// checks whether baseTypeIndex is exactly -1.
struct ScriptEventBasePredicateInputs {
    std::array<std::optional<std::int32_t>,
               kNativeScriptBaseDataCount> ownerStateIndices{};
    std::array<std::optional<std::int32_t>,
               kNativeScriptBaseDataCount> baseTypeIndices{};
};

// IsEventAppear's ConditionCheck category 4 calls Game::isHeadEmpty(state):
// - descriptor +8: STATE_DATA index (0..3)
// - descriptor +9: expected head-presence byte (native only accepts 0 or 1)
//
// Paired ARMv6/ARMv7 branches return true exactly when the expected byte is
// boolean and equals (mainHeadBaseIndex != -1). Missing state or an index
// outside the four native STATE_DATA records remains delegated to the host.
[[nodiscard]] inline std::optional<bool> evaluateConditionCheckType4(
    const ScriptEventDescriptorRaw& descriptor,
    const ScriptEventMainHeadBaseIndices* mainHeadBaseIndices) noexcept {
    if (descriptor[6] == 0u || descriptor[7] != 4u ||
        mainHeadBaseIndices == nullptr) {
        return std::nullopt;
    }

    const std::size_t stateIndex = descriptor[8];
    if (stateIndex >= mainHeadBaseIndices->size()) {
        return std::nullopt;
    }
    const auto& mainHeadBaseIndex = (*mainHeadBaseIndices)[stateIndex];
    if (!mainHeadBaseIndex.has_value()) {
        return std::nullopt;
    }

    const std::uint8_t expectedHeadPresent = descriptor[9];
    if (expectedHeadPresent > 1u) {
        return false;
    }

    const bool headPresent = *mainHeadBaseIndex != -1;
    return headPresent == (expectedHeadPresent == 1u);
}

// IsEventAppear's ConditionCheck category 3:
// - +8: unsigned base index
// - +9: signed subtype (0/1/2)
// - +10: unsigned owner/state/expected argument
//
// The ARM default branch for unrecognized signed subtypes returns true.
// Array indexes outside the native BASE_DATA[100]/STATE_DATA[4] extents remain
// delegated to the injected host instead of causing a portable out-of-bounds
// read.
[[nodiscard]] inline std::optional<bool> evaluateConditionCheckType3(
    const ScriptEventDescriptorRaw& descriptor,
    const ScriptEventBasePredicateInputs* baseInputs,
    const ScriptEventMainHeadBaseIndices* mainHeadBaseIndices) noexcept {
    if (descriptor[6] == 0u || descriptor[7] != 3u) {
        return std::nullopt;
    }

    const std::uint8_t baseIndex = descriptor[8];
    const std::uint8_t ownerOrStateArgument = descriptor[10];
    const std::uint8_t rawSubtype = descriptor[9];
    const std::int32_t subtype = rawSubtype < 0x80u
        ? static_cast<std::int32_t>(rawSubtype)
        : static_cast<std::int32_t>(rawSubtype) - 0x100;

    switch (subtype) {
    case 0: {
        if (baseInputs == nullptr ||
            baseIndex >= kNativeScriptBaseDataCount) {
            return std::nullopt;
        }
        const auto& ownerState =
            baseInputs->ownerStateIndices[baseIndex];
        if (!ownerState.has_value()) {
            return std::nullopt;
        }
        // Native byte +10 is unsigned before subtracting one: 0 -> -1,
        // 1 -> 0, ... 255 -> 254.
        const std::int32_t expectedOwner =
            static_cast<std::int32_t>(ownerOrStateArgument) - 1;
        return *ownerState == expectedOwner;
    }
    case 1: {
        if (mainHeadBaseIndices == nullptr ||
            ownerOrStateArgument >= mainHeadBaseIndices->size()) {
            return std::nullopt;
        }
        const auto& mainHeadBaseIndex =
            (*mainHeadBaseIndices)[ownerOrStateArgument];
        if (!mainHeadBaseIndex.has_value()) {
            return std::nullopt;
        }
        // Native isHeadBase(stateIndex=+10, baseIndex=+8) only compares
        // STATE_DATA +0x04; +8 is not an array index in this subtype.
        return *mainHeadBaseIndex == static_cast<std::int32_t>(baseIndex);
    }
    case 2: {
        if (baseInputs == nullptr ||
            baseIndex >= kNativeScriptBaseDataCount) {
            return std::nullopt;
        }
        const auto& baseTypeIndex =
            baseInputs->baseTypeIndices[baseIndex];
        if (!baseTypeIndex.has_value()) {
            return std::nullopt;
        }
        if (ownerOrStateArgument > 1u) {
            // The paired native branches explicitly clamp expected > 1 false.
            return false;
        }
        const bool isEmpty = *baseTypeIndex == -1;
        const bool expectedEmpty = ownerOrStateArgument == 1u;
        return isEmpty == expectedEmpty;
    }
    default:
        // ARMv6 0x74FC0 / ARMv7 0x73778: native default writes r0 = 1.
        return true;
    }
}

struct ScriptEventNestedCommandRaw {
    std::uint8_t markerByte{0};
    std::int8_t signedPayloadLength{0};
    std::vector<std::uint8_t> payloadBytes{};
    // Exact marker/length/payload wire bytes, retained for lossless inspection.
    std::vector<std::uint8_t> rawWireBytes{};

    // Native std::string construction excludes the signed-length byte and
    // stores markerByte followed by payloadBytes.
    [[nodiscard]] std::vector<std::uint8_t> nativeStringBytes() const {
        std::vector<std::uint8_t> result;
        result.reserve(payloadBytes.size() + 1u);
        result.push_back(markerByte);
        result.insert(result.end(), payloadBytes.begin(), payloadBytes.end());
        return result;
    }
};

struct ScriptEventDirectoryMetadata {
    std::uint8_t rawControlByte{0};
    std::uint8_t modeSelector{0};
    std::size_t prefixEntryCount{0};
    std::size_t prefixGroupWidth{0};
    std::size_t prefixEndOffset{0};
    std::size_t cursorTableEndOffset{0};
    std::size_t eventCountOffset{0};
    std::size_t sectionEventCountOffset{0};
    std::size_t eventPayloadEndOffset{0};
    std::size_t trailingBytes{0};
    std::uint8_t eventCount{0};
    // True only when the Windows Story compatibility parser skipped the
    // stock ARM mode-3 counter stall using the validated Story section layout.
    bool storyMode3CompatibilityRecovery{false};
};


// Native Script fields at +0x120..+0x168, restored by the 72-word suspend
// component. The counters are update-function invocations, not wall-clock time.
struct ScriptVisualEffectSnapshot {
    std::int32_t fadeDirection120{-1};
    std::int32_t fadeStyle124{0};
    std::array<std::int32_t, 3> fadeRgb128{{0, 0, 0}};
    std::int32_t fadeProgress134{0};
    std::int32_t fadeDuration138{0};

    std::int32_t flashCountdown13C{0};
    std::array<std::int32_t, 4> flashRgba140{{0, 0, 0, 0}};

    std::int32_t toneDirection150{-1};
    std::int32_t toneDuration154{0};
    std::array<std::int32_t, 4> toneRgba158{{0, 0, 0, 0}};
    std::int32_t toneProgress168{0};
};

struct ScriptYesNoBranchTargets {
    // SelectFunc reads +0x740 for selection 0 and +0x73C for selection 1.
    std::int32_t selectionZeroTarget{-1};
    std::int32_t selectionOneTarget{-1};
};

struct ScriptEventRuntimeSnapshot {
    ScriptEventQueueSnapshot queue{};
    ScriptEventDescriptorTableSnapshot descriptorTable{};
    // yesNoScript stores the two signed BE16 branch targets at Script +0x73C/+0x740.
    // The branch values remain unknown until opcode 36 is actually executed.
    std::optional<ScriptYesNoBranchTargets> yesNoBranchTargets{};
    // Embedded Script::EventFlag storage at +0x14 (8 words), +0x34
    // (1 word), and +0x38 (16 words). Included in the owned Script snapshot
    // so engine copy/restore preserves all 800 numeric flag bits.
    events::EventFlagState eventFlags{};
    // The 19-word native visual-effect block at Script +0x120..+0x168.
    // Optional until a complete suspend block (or an equivalent native source)
    // has supplied all fade/flash/tone state.
    std::optional<ScriptVisualEffectSnapshot> visualEffects{};

    // Script +0x78..+0xC4, twenty signed substitution words. Native fresh
    // constructors/ScriptInit do not initialize this range, so default slots
    // stay unknown until a command writer or a validated suspend restore sets
    // them individually.
    std::array<std::optional<std::int32_t>, kNativeScriptSubstitutionSlotCount>
        scriptSubstitutionSlots{};
    // One nested command vector per loaded 30-byte event descriptor.
    std::vector<std::vector<ScriptEventNestedCommandRaw>> nestedCommandsByEvent{};
    // The full post-control directory tail and each length-prefixed mode entry
    // are owned so opaque/native-unassigned bytes are never discarded.
    std::vector<std::uint8_t> rawMapEventDirectoryBytes{};
    std::vector<std::vector<std::uint8_t>> rawPrefixEntries{};
    std::uint8_t rawMapEventControlByte{0};
    ScriptEventDirectoryMetadata eventDirectoryMetadata{};
    // Script +0x754/+0x758 are the saved map-view position restored by skip().
    // Keep them optional until the owning Game/Script adapter supplies them.
    std::optional<float> skipMapViewX754{};
    std::optional<float> skipMapViewY758{};
};

enum class ScriptSubstitutionSuspendRestoreStatus {
    restored,
    invalid_suspend_vector_size,
};

// The confirmed Script suspend component has exactly 72 words. Its twenty
// substitution words occupy local vector indices 31..50, corresponding to
// Script +0x78..+0xC4. Do not mark any slot known from a partial/truncated block.
[[nodiscard]] inline ScriptSubstitutionSuspendRestoreStatus
restoreScriptSubstitutionSlotsFromSuspendVector(
    ScriptEventRuntimeSnapshot& snapshot,
    const std::vector<std::int32_t>& suspendWords) noexcept {
    if (suspendWords.size() != kNativeScriptSuspendWordCount) {
        return ScriptSubstitutionSuspendRestoreStatus::invalid_suspend_vector_size;
    }

    std::array<std::optional<std::int32_t>, kNativeScriptSubstitutionSlotCount>
        restored{};
    for (std::size_t slot = 0;
         slot < kNativeScriptSubstitutionSlotCount;
         ++slot) {
        restored[slot] =
            suspendWords[kNativeScriptSubstitutionSuspendFirstWord + slot];
    }
    snapshot.scriptSubstitutionSlots = restored;
    return ScriptSubstitutionSuspendRestoreStatus::restored;
}

enum class ScriptSkipStatus {
    no_skip_target,
    skipped,
    map_view_position_unavailable,
};

struct ScriptSkipResult {
    ScriptSkipStatus status{ScriptSkipStatus::no_skip_target};
    std::optional<std::int32_t> targetCommandIndex{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ScriptSkipStatus::skipped ||
               status == ScriptSkipStatus::no_skip_target;
    }
};

class ScriptSkipExecutionHost {
public:
    virtual ~ScriptSkipExecutionHost() = default;

    // Script::skip first restores Script +0x754/+0x758 to Game +0xA648/+0xA64C.
    virtual void restoreMapViewPosition(float x, float y) = 0;

    // Then Script::ScriptInit runs. The current command cursor selected by skip
    // must survive this call; ScriptInit does not overwrite Script +0x10C.
    virtual void scriptInit(ScriptEventRuntimeSnapshot& snapshot) = 0;
};

// Applies the separate player/system skip action; configuring +0x11C through
// opcode 35 alone does not execute this operation. The BE16 command target is
// used exactly, with no minus-one adjustment.
[[nodiscard]] inline ScriptSkipResult executeScriptSkip(
    ScriptEventRuntimeSnapshot& snapshot,
    ScriptSkipExecutionHost& host) {
    ScriptSkipResult result{};
    const std::int32_t target = snapshot.queue.skipTarget11C;
    if (target == -1) {
        result.status = ScriptSkipStatus::no_skip_target;
        return result;
    }
    if (!snapshot.skipMapViewX754.has_value() ||
        !snapshot.skipMapViewY758.has_value()) {
        result.status = ScriptSkipStatus::map_view_position_unavailable;
        return result;
    }

    ScriptEventRuntimeSnapshot staged = snapshot;
    staged.queue.commandCursor = target;
    staged.queue.operationState = -1;
    staged.queue.skipTarget11C = -1;

    host.restoreMapViewPosition(
        *staged.skipMapViewX754, *staged.skipMapViewY758);
    host.scriptInit(staged);
    snapshot = std::move(staged);

    result.status = ScriptSkipStatus::skipped;
    result.targetCommandIndex = target;
    return result;
}

enum class ScriptFuncStepStatus {
    idle_no_active_event,
    blocked_by_operation_state,
    active_script_ended,
    command_cursor_unavailable,
    active_event_index_out_of_range,
    command_cursor_out_of_range,
    wait_counter_unavailable,
    wait_step_completed,
    wait_state_29_requires_host,
    shared_command_advanced,
    invalid_opcode_advanced,
    opcode29_advanced_and_yielded,
    command_handler_unavailable,
    synchronous_command_completed,
    command_handler_yielded,
};

struct ScriptFuncStepResult {
    ScriptFuncStepStatus status{ScriptFuncStepStatus::idle_no_active_event};
    std::optional<std::int32_t> eventIndex{};
    std::optional<std::int32_t> commandIndex{};
    std::optional<std::uint8_t> opcode{};
    std::optional<std::vector<std::uint8_t>> nativeCommandBytes{};
    std::optional<ScriptEventQueueResult> endResult{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status != ScriptFuncStepStatus::command_cursor_unavailable &&
               status != ScriptFuncStepStatus::active_event_index_out_of_range &&
               status != ScriptFuncStepStatus::command_cursor_out_of_range &&
               status != ScriptFuncStepStatus::wait_counter_unavailable &&
               status != ScriptFuncStepStatus::wait_state_29_requires_host &&
               status != ScriptFuncStepStatus::command_handler_unavailable;
    }
};

class ScriptCommandExecutionHost {
public:
    virtual ~ScriptCommandExecutionHost() = default;

    // Execute one native command using the complete retained command string.
    // The host may update Script snapshot fields (cursor/state/wait counter)
    // and external Game/world projections. Return 0 for native synchronous
    // completion (ScriptFunc applies its common +1 cursor postamble), nonzero
    // for a yield (the postamble is skipped). Return nullopt only when the
    // handler is unsupported; in that case the host must not mutate snapshot.
    [[nodiscard]] virtual std::optional<std::int32_t> executeCommand(
        std::int32_t eventIndex,
        std::int32_t commandIndex,
        std::uint8_t opcode,
        const std::vector<std::uint8_t>& nativeCommandBytes,
        ScriptEventRuntimeSnapshot& snapshot) = 0;
};

// Executes one bounded ScriptFunc micro-step. Synchronous commands return
// synchronous_command_completed; the caller may call again in the same
// EventCtrl pass. Async command handlers return nonzero and yield. EventCtrl,
// MessageFunc/SelectFunc and visual/audio update services remain external.
[[nodiscard]] inline ScriptFuncStepResult runScriptFuncStep(
    ScriptEventRuntimeSnapshot& snapshot,
    ScriptCommandExecutionHost* host = nullptr) {
    ScriptFuncStepResult result{};
    ScriptEventQueueSnapshot& queue = snapshot.queue;
    if (queue.activeEventIndex == -1) {
        result.status = ScriptFuncStepStatus::idle_no_active_event;
        return result;
    }
    result.eventIndex = queue.activeEventIndex;

    const std::int32_t operation = queue.operationState;
    if (operation == 36 || operation == 0 ||
        operation == 24 || operation == 18) {
        result.status = ScriptFuncStepStatus::blocked_by_operation_state;
        return result;
    }

    if (queue.scriptFuncContinuationGateB48 == 0u) {
        ScriptEventQueueRuntime queueRuntime{};
        queueRuntime.restoreState(queue);
        result.endResult = queueRuntime.finishActiveScript();
        queue = queueRuntime.copyState();
        result.status = ScriptFuncStepStatus::active_script_ended;
        return result;
    }

    if (operation == 28 || operation == 29) {
        if (operation == 29) {
            // The common dispatcher enters Script::wait() for state 29, but the
            // recovered portable contract only proves the +0x114 decrement for
            // state 28. Keep state 29 delegated until its own effect is proven.
            result.status = ScriptFuncStepStatus::wait_state_29_requires_host;
            return result;
        }
        if (!queue.waitRemainder114.has_value()) {
            result.status = ScriptFuncStepStatus::wait_counter_unavailable;
            return result;
        }
        --(*queue.waitRemainder114);
        if (*queue.waitRemainder114 <= 0) {
            queue.operationState = -1;
        }
        result.status = ScriptFuncStepStatus::wait_step_completed;
        return result;
    }

    if (!queue.commandCursor.has_value()) {
        result.status = ScriptFuncStepStatus::command_cursor_unavailable;
        return result;
    }
    if (queue.activeEventIndex < 0 ||
        static_cast<std::size_t>(queue.activeEventIndex) >=
            snapshot.nestedCommandsByEvent.size()) {
        result.status = ScriptFuncStepStatus::active_event_index_out_of_range;
        return result;
    }
    if (*queue.commandCursor < 0) {
        result.status = ScriptFuncStepStatus::command_cursor_out_of_range;
        return result;
    }

    const auto& commands = snapshot.nestedCommandsByEvent[
        static_cast<std::size_t>(queue.activeEventIndex)];
    const std::size_t cursor = static_cast<std::size_t>(*queue.commandCursor);
    if (cursor >= commands.size()) {
        ScriptEventQueueRuntime queueRuntime{};
        queueRuntime.restoreState(queue);
        result.endResult = queueRuntime.finishActiveScript();
        queue = queueRuntime.copyState();
        result.status = ScriptFuncStepStatus::active_script_ended;
        return result;
    }

    const ScriptEventNestedCommandRaw& command = commands[cursor];
    const std::uint8_t opcode = command.markerByte;
    result.commandIndex = *queue.commandCursor;
    result.opcode = opcode;
    const auto advanceCursor = [&]() {
        if (*queue.commandCursor == std::numeric_limits<std::int32_t>::max()) {
            result.status = ScriptFuncStepStatus::command_cursor_out_of_range;
            return false;
        }
        ++(*queue.commandCursor);
        return true;
    };

    // Seven reserved jump-table slots go to the common synchronous advance.
    if (opcode == 15u || opcode == 16u || opcode == 17u ||
        opcode == 19u || opcode == 27u || opcode == 34u || opcode == 41u) {
        result.status = advanceCursor()
            ? ScriptFuncStepStatus::shared_command_advanced
            : ScriptFuncStepStatus::command_cursor_out_of_range;
        return result;
    }

    if (opcode == 29u) {
        result.status = advanceCursor()
            ? ScriptFuncStepStatus::opcode29_advanced_and_yielded
            : ScriptFuncStepStatus::command_cursor_out_of_range;
        return result;
    }

    if (opcode == 42u) {
        ScriptEventQueueRuntime queueRuntime{};
        queueRuntime.restoreState(queue);
        result.endResult = queueRuntime.finishActiveScript();
        queue = queueRuntime.copyState();
        result.status = ScriptFuncStepStatus::active_script_ended;
        return result;
    }

    // Unknown opcodes are logged and then take the native shared advance path.
    if (opcode > 42u) {
        result.status = advanceCursor()
            ? ScriptFuncStepStatus::invalid_opcode_advanced
            : ScriptFuncStepStatus::command_cursor_out_of_range;
        return result;
    }

    if (host == nullptr) {
        result.status = ScriptFuncStepStatus::command_handler_unavailable;
        return result;
    }

    const std::int32_t eventIndex = *result.eventIndex;
    const std::int32_t commandIndex = *result.commandIndex;
    result.nativeCommandBytes = command.nativeStringBytes();
    const auto handlerResult = host->executeCommand(
        eventIndex, commandIndex, opcode, *result.nativeCommandBytes, snapshot);
    if (!handlerResult.has_value()) {
        result.status = ScriptFuncStepStatus::command_handler_unavailable;
        return result;
    }
    if (*handlerResult == 0) {
        if (!queue.commandCursor.has_value() ||
            *queue.commandCursor == std::numeric_limits<std::int32_t>::max()) {
            result.status = ScriptFuncStepStatus::command_cursor_out_of_range;
            return result;
        }
        ++(*queue.commandCursor);
        result.status = ScriptFuncStepStatus::synchronous_command_completed;
    } else {
        result.status = ScriptFuncStepStatus::command_handler_yielded;
    }
    return result;
}

namespace script_event_descriptor_detail {

[[nodiscard]] inline std::int8_t readSignedByte(
    const ScriptEventDescriptorRaw& raw,
    std::size_t offset) noexcept {
    std::int8_t value = 0;
    std::memcpy(&value, &raw[offset], sizeof(value));
    return value;
}

[[nodiscard]] inline std::int16_t readSignedBigEndian16(
    const ScriptEventDescriptorRaw& raw,
    std::size_t offset) noexcept {
    const std::uint16_t bits = static_cast<std::uint16_t>(
        (static_cast<std::uint16_t>(raw[offset]) << 8u) |
        static_cast<std::uint16_t>(raw[offset + 1]));
    std::int16_t value = 0;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

inline void writeSignedBigEndian16(
    ScriptEventDescriptorRaw& raw,
    std::size_t offset,
    std::int16_t value) noexcept {
    std::uint16_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    raw[offset] = static_cast<std::uint8_t>(bits >> 8u);
    raw[offset + 1] = static_cast<std::uint8_t>(bits & 0xFFu);
}

} // namespace script_event_descriptor_detail

[[nodiscard]] inline ScriptEventDescriptorState decodeScriptEventDescriptor(
    const ScriptEventDescriptorRaw& raw) noexcept {
    ScriptEventDescriptorState descriptor{};
    descriptor.rawDescriptorBytes = raw;
    descriptor.eventType = script_event_descriptor_detail::readSignedByte(raw, 1);
    descriptor.selector = script_event_descriptor_detail::readSignedByte(raw, 18);
    descriptor.signedByte19 = script_event_descriptor_detail::readSignedByte(raw, 19);
    descriptor.signedWord19 =
        script_event_descriptor_detail::readSignedBigEndian16(raw, 19);
    descriptor.intervalEnabled21 =
        script_event_descriptor_detail::readSignedByte(raw, 21);
    descriptor.timerTarget22 =
        script_event_descriptor_detail::readSignedBigEndian16(raw, 22);
    descriptor.timerFired24 =
        script_event_descriptor_detail::readSignedByte(raw, 24);
    return descriptor;
}

[[nodiscard]] inline std::vector<ScriptEventDescriptorState>
decodeScriptEventDescriptorTable(
    const ScriptEventDescriptorTableSnapshot& snapshot) {
    std::vector<ScriptEventDescriptorState> decoded;
    decoded.reserve(snapshot.descriptors.size());
    for (const auto& raw : snapshot.descriptors) {
        decoded.push_back(decodeScriptEventDescriptor(raw));
    }
    return decoded;
}

// EventCheck/CheckTimerEvent only writes the interval target BE16 at +22 and
// the one-shot/fired byte at +24. All other descriptor bytes remain opaque.
[[nodiscard]] inline bool commitScriptEventDescriptorTable(
    ScriptEventDescriptorTableSnapshot& snapshot,
    const std::vector<ScriptEventDescriptorState>& descriptors) noexcept {
    if (snapshot.descriptors.size() != descriptors.size()) return false;
    for (std::size_t index = 0; index < descriptors.size(); ++index) {
        auto& raw = snapshot.descriptors[index];
        if (descriptors[index].timerTarget22.has_value()) {
            script_event_descriptor_detail::writeSignedBigEndian16(
                raw, 22, *descriptors[index].timerTarget22);
        }
        if (descriptors[index].timerFired24.has_value()) {
            raw[24] = static_cast<std::uint8_t>(
                *descriptors[index].timerFired24);
        }
    }
    return true;
}

struct ScriptEventCheckRequest {
    std::int32_t eventType{};
    std::int32_t descriptorSelector{}; // signed descriptor +18
    std::int32_t predicateValue{};
    std::int32_t auxiliaryValue{};
    std::optional<bool> hasWinner{};
    std::optional<std::int32_t> turnCount{};
    std::optional<std::uint8_t> timerFlags{};
    std::optional<std::int32_t> timerValue{};
    // Owned Game inputs used by CheckExtraEvent selector 7.
    std::optional<std::uint32_t> enteredStateMaskA7EC{};
    std::array<std::optional<std::int32_t>, 4> soldierCountByState{};
    std::array<std::optional<std::int32_t>, 4> teamIndexByState{};
    // Game +0xA7E4, used only by ReserveScript's queue-full Tutorial side path.
    std::optional<std::int32_t> dialogExceptionValue{};
};

class ScriptEventPredicateHost : public ScriptTutorialMessageHost {
public:
    void setTutorialMessageNo(std::int32_t) const override {}
    virtual ~ScriptEventPredicateHost() = default;

    // IsEventAppear is evaluated before the event type and selector match.
    [[nodiscard]] virtual std::optional<bool> isEventAppearing(
        std::size_t eventIndex,
        const ScriptEventDescriptorState& descriptor) const = 0;

    // Types 2/3 and unmodelled type-4 selectors remain injected. Return nullopt
    // when the live predicate inputs/implementation are not available.
    [[nodiscard]] virtual std::optional<bool> checkOtherEventPredicate(
        std::size_t eventIndex,
        const ScriptEventDescriptorState& descriptor,
        const ScriptEventCheckRequest& request) const = 0;
};

enum class ScriptEventCheckStatus {
    reserved_active,
    queued,
    not_found,
    winner_present,
    queue_full_fallback_required,
    unknown_appearance_result,
    predicate_unavailable,
    unknown_winner_state,
    unknown_timer_state,
    incomplete_timer_descriptor,
    unsupported_event_type,
    script_snapshot_unavailable,
    descriptor_commit_failed
};

struct ScriptEventCheckResult {
    ScriptEventCheckStatus status{ScriptEventCheckStatus::not_found};
    std::optional<std::size_t> matchedEventIndex{};
    std::optional<std::size_t> queueSlot{};
    bool timerDescriptorMutated{false};
    bool queueFullFallbackUsed{false};
    std::optional<std::int32_t> tutorialMessageNo{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ScriptEventCheckStatus::reserved_active ||
               status == ScriptEventCheckStatus::queued;
    }
};

namespace script_event_detail {

[[nodiscard]] inline std::int16_t wrapSignedInt16(std::int32_t value) noexcept {
    const std::uint16_t bits =
        static_cast<std::uint16_t>(static_cast<std::uint32_t>(value) & 0xFFFFu);
    std::int16_t result = 0;
    static_assert(sizeof(result) == sizeof(bits),
                  "native signed BE16 storage requires 16-bit int16_t");
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

enum class PredicateStatus {
    matched,
    not_matched,
    unavailable,
    incomplete_descriptor,
    unknown_timer
};

struct PredicateResult {
    PredicateStatus status{PredicateStatus::not_matched};
    bool descriptorMutated{false};
};

[[nodiscard]] inline PredicateResult checkTimerEvent(
    ScriptEventDescriptorState& descriptor,
    const ScriptEventCheckRequest& request) noexcept {
    if (!request.timerFlags.has_value() || !request.timerValue.has_value()) {
        return {PredicateStatus::unknown_timer, false};
    }
    if (!descriptor.timerFired24.has_value() ||
        !descriptor.timerTarget22.has_value() ||
        !descriptor.intervalEnabled21.has_value()) {
        return {PredicateStatus::incomplete_descriptor, false};
    }
    if (*descriptor.timerFired24 != 0) {
        return {PredicateStatus::not_matched, false};
    }

    const bool countUp =
        (*request.timerFlags & kScriptTimerCountUpFlag) != 0;
    const std::int64_t timer = *request.timerValue;
    const std::int64_t threshold = countUp
        ? timer / kScriptTimerUnitsPerEventStep
        : (timer + (kScriptTimerUnitsPerEventStep - 1)) /
              kScriptTimerUnitsPerEventStep;
    const std::int64_t target = *descriptor.timerTarget22;
    const bool thresholdPassed = countUp
        ? target <= threshold
        : target >= threshold;
    if (!thresholdPassed) {
        return {PredicateStatus::not_matched, false};
    }

    if (*descriptor.intervalEnabled21 == 0) {
        descriptor.timerFired24 = 1;
        return {PredicateStatus::matched, true};
    }

    if (!descriptor.signedWord19.has_value()) {
        return {PredicateStatus::incomplete_descriptor, false};
    }
    const std::int32_t interval = *descriptor.signedWord19;
    const std::int32_t updatedTarget = static_cast<std::int32_t>(
        *descriptor.timerTarget22) + (countUp ? interval : -interval);
    if ((countUp && updatedTarget > kScriptTimerCountUpTerminalBoundary) ||
        (!countUp && updatedTarget < 0)) {
        descriptor.timerFired24 = 1;
    }
    descriptor.timerTarget22 = wrapSignedInt16(updatedTarget);
    return {PredicateStatus::matched, true};
}

[[nodiscard]] inline PredicateResult checkExtraEvent(
    const ScriptEventDescriptorState& descriptor,
    const ScriptEventCheckRequest& request) noexcept {
    if (descriptor.selector == 0 || descriptor.selector == 4) {
        if (!descriptor.signedByte19.has_value()) {
            return {PredicateStatus::incomplete_descriptor, false};
        }
        return {*descriptor.signedByte19 == request.predicateValue
                    ? PredicateStatus::matched
                    : PredicateStatus::not_matched,
                false};
    }

    if (descriptor.selector == 1) {
        if (!descriptor.signedWord19.has_value()) {
            return {PredicateStatus::incomplete_descriptor, false};
        }
        if (*descriptor.signedWord19 == kScriptExtraEventAlwaysMatchTurn) {
            return {PredicateStatus::matched, false};
        }
        if (!request.turnCount.has_value()) {
            return {PredicateStatus::unavailable, false};
        }
        return {*descriptor.signedWord19 == *request.turnCount
                    ? PredicateStatus::matched
                    : PredicateStatus::not_matched,
                false};
    }

    if (descriptor.selector == 7) {
        if (!descriptor.signedByte19.has_value()) {
            return {PredicateStatus::incomplete_descriptor, false};
        }
        const std::int32_t candidateState = *descriptor.signedByte19;
        if (candidateState < 0 ||
            candidateState >= static_cast<std::int32_t>(game::kStateCount)) {
            return {PredicateStatus::not_matched, false};
        }
        if (!request.enteredStateMaskA7EC.has_value()) {
            return {PredicateStatus::unavailable, false};
        }
        const auto isEntered = [&request](std::int32_t stateIndex) noexcept {
            const std::uint32_t bit =
                std::uint32_t{1} << static_cast<std::uint32_t>(stateIndex);
            return (*request.enteredStateMaskA7EC & bit) != 0u;
        };
        if (!isEntered(candidateState)) {
            return {PredicateStatus::not_matched, false};
        }

        const std::size_t candidate =
            static_cast<std::size_t>(candidateState);
        if (!request.soldierCountByState[candidate].has_value() ||
            !request.teamIndexByState[candidate].has_value()) {
            return {PredicateStatus::unavailable, false};
        }
        if (*request.soldierCountByState[candidate] != 0) {
            return {PredicateStatus::not_matched, false};
        }

        // Native isSameTeam is checked only against entered states 1..3;
        // state 0 is intentionally absent from that rival loop.
        for (std::size_t other = 1; other < game::kStateCount; ++other) {
            const std::int32_t otherState =
                static_cast<std::int32_t>(other);
            if (otherState == candidateState || !isEntered(otherState)) {
                continue;
            }
            if (!request.teamIndexByState[other].has_value() ||
                !request.soldierCountByState[other].has_value()) {
                return {PredicateStatus::unavailable, false};
            }
            if (*request.teamIndexByState[other] ==
                *request.teamIndexByState[candidate]) {
                continue;
            }
            if (*request.soldierCountByState[other] == 0) {
                return {PredicateStatus::not_matched, false};
            }
        }
        return {PredicateStatus::matched, false};
    }

    return {PredicateStatus::unavailable, false};
}

} // namespace script_event_detail

class ScriptEventRuntime {
public:
    [[nodiscard]] ScriptEventQueueRuntime& queue() noexcept { return queue_; }
    [[nodiscard]] const ScriptEventQueueRuntime& queue() const noexcept {
        return queue_;
    }

    // Mirrors Script::EventCheck's index-0 scan. It never advances an event
    // command or invokes EventCtrl; successful matches only reserve an index.
    [[nodiscard]] ScriptEventCheckResult eventCheck(
        std::vector<ScriptEventDescriptorState>& descriptors,
        const ScriptEventCheckRequest& request,
        const ScriptEventPredicateHost& host,
        const events::EventFlagState* eventFlags = nullptr,
        std::optional<std::uint32_t> enteredStateMaskA7EC = std::nullopt,
        const ScriptEventMainHeadBaseIndices* mainHeadBaseIndices = nullptr,
        const ScriptEventBasePredicateInputs* basePredicateInputs = nullptr,
        const game::StateDataItemInventorySnapshot* itemInventories = nullptr,
        const ScriptExpressionVariableInputs* expressionVariables = nullptr) noexcept {
        ScriptEventCheckResult result{};

        if (request.eventType < 2 || request.eventType > 5) {
            result.status = ScriptEventCheckStatus::unsupported_event_type;
            return result;
        }

        for (std::size_t eventIndex = 0; eventIndex < descriptors.size(); ++eventIndex) {
            auto& descriptor = descriptors[eventIndex];
            // IsEventAppear returns true before calling ConditionCheck when
            // the owned native descriptor byte +6 is zero. Only nonzero
            // conditions (or synthetic projections without raw bytes) need
            // the injected predicate service.
            const bool unconditionalAppearance =
                descriptor.rawDescriptorBytes.has_value() &&
                (*descriptor.rawDescriptorBytes)[6] == 0u;
            std::optional<bool> appears{};
            if (unconditionalAppearance) {
                appears = true;
            } else if (descriptor.rawDescriptorBytes.has_value()) {
                appears = evaluateConditionCheckType0(
                    *descriptor.rawDescriptorBytes, expressionVariables);
                if (!appears.has_value() && eventFlags != nullptr) {
                    appears = evaluateConditionCheckType1(
                        *descriptor.rawDescriptorBytes, *eventFlags);
                }
                if (!appears.has_value()) {
                    appears = evaluateConditionCheckType5(
                        *descriptor.rawDescriptorBytes,
                        enteredStateMaskA7EC);
                }
                if (!appears.has_value()) {
                    appears = evaluateConditionCheckType4(
                        *descriptor.rawDescriptorBytes, mainHeadBaseIndices);
                }
                if (!appears.has_value()) {
                    appears = evaluateConditionCheckType3(
                        *descriptor.rawDescriptorBytes,
                        basePredicateInputs, mainHeadBaseIndices);
                }
                if (!appears.has_value()) {
                    appears = evaluateConditionCheckType2(
                        *descriptor.rawDescriptorBytes, itemInventories);
                }
            }
            if (!appears.has_value()) {
                appears = host.isEventAppearing(eventIndex, descriptor);
            }
            if (!appears.has_value()) {
                result.status = ScriptEventCheckStatus::unknown_appearance_result;
                return result;
            }
            if (!*appears ||
                descriptor.eventType != request.eventType ||
                descriptor.selector != request.descriptorSelector) {
                continue;
            }

            script_event_detail::PredicateResult predicate{};
            switch (request.eventType) {
            case 2:
            case 3: {
                const auto matched =
                    host.checkOtherEventPredicate(eventIndex, descriptor, request);
                if (!matched.has_value()) {
                    result.status = ScriptEventCheckStatus::predicate_unavailable;
                    return result;
                }
                predicate.status = *matched
                    ? script_event_detail::PredicateStatus::matched
                    : script_event_detail::PredicateStatus::not_matched;
                break;
            }
            case 4:
                predicate = script_event_detail::checkExtraEvent(descriptor, request);
                break;
            case 5:
                predicate = script_event_detail::checkTimerEvent(descriptor, request);
                break;
            default:
                result.status = ScriptEventCheckStatus::unsupported_event_type;
                return result;
            }

            if (predicate.status == script_event_detail::PredicateStatus::not_matched) {
                continue;
            }
            result.matchedEventIndex = eventIndex;
            result.timerDescriptorMutated = predicate.descriptorMutated;

            if (predicate.status == script_event_detail::PredicateStatus::unavailable) {
                result.status = ScriptEventCheckStatus::predicate_unavailable;
                return result;
            }
            if (predicate.status == script_event_detail::PredicateStatus::incomplete_descriptor) {
                result.status = ScriptEventCheckStatus::incomplete_timer_descriptor;
                return result;
            }
            if (predicate.status == script_event_detail::PredicateStatus::unknown_timer) {
                result.status = ScriptEventCheckStatus::unknown_timer_state;
                return result;
            }

            if (!request.hasWinner.has_value()) {
                result.status = ScriptEventCheckStatus::unknown_winner_state;
                return result;
            }
            if (*request.hasWinner) {
                result.status = ScriptEventCheckStatus::winner_present;
                return result;
            }

            const auto reserved = queue_.reserveScript(
                static_cast<std::int32_t>(eventIndex),
                request.dialogExceptionValue, &host);
            result.queueSlot = reserved.queueSlot;
            result.queueFullFallbackUsed = reserved.queueFullFallbackUsed;
            result.tutorialMessageNo = reserved.tutorialMessageNo;
            switch (reserved.status) {
            case ScriptEventQueueStatus::activated:
                result.status = ScriptEventCheckStatus::reserved_active;
                break;
            case ScriptEventQueueStatus::queued:
                result.status = ScriptEventCheckStatus::queued;
                break;
            case ScriptEventQueueStatus::activated_queue_full_fallback:
                result.status = ScriptEventCheckStatus::reserved_active;
                break;
            case ScriptEventQueueStatus::queue_full_fallback_required:
                result.status =
                    ScriptEventCheckStatus::queue_full_fallback_required;
                break;
            default:
                result.status = ScriptEventCheckStatus::unsupported_event_type;
                break;
            }
            return result;
        }

        result.status = ScriptEventCheckStatus::not_found;
        return result;
    }

private:
    ScriptEventQueueRuntime queue_{};
};

} // namespace hills_and_rivers::script
