#pragma once

#include "map_state.hpp"
#include "state_data_suspend_record.hpp"
#include "state_data_native_snapshot.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace hills_and_rivers::game {

inline constexpr std::size_t kStateDataSuspendBlockWordCount =
    kStateCount * kStateDataSuspendWordCount;
inline constexpr std::size_t kStateDataSuspendBlockBytes =
    kStateDataSuspendBlockWordCount * sizeof(std::int32_t);

struct StateDataRuntimeRecord {
    // STATE_DATA +0x00. Free Map initState seeds the row index; a later
    // SetRegulation +0x04 override replaces it. Other paths remain unknown.
    std::optional<std::int32_t> teamIndex{};
    // STATE_DATA +0x04. The map section always provides one signed byte per state.
    std::optional<std::int32_t> mainHeadBaseIndex{};
    // Constructor / initState item-selection fields. The complete native
    // raw image, when imported, remains authoritative for all three words.
    std::optional<std::int32_t> computerItemSelectionSlotOverride{-1}; // +0x18
    std::optional<std::int32_t> computerItemTargetBaseIndex{-1};       // +0x1C
    // AI Teleporter's independently selected destination; not serialized in the suspend gap.
    std::optional<std::int32_t> computerTeleporterDestinationBaseIndex{}; // +0x20
    std::optional<std::int32_t> computerItemCooldown{0};                // +0x24
    // Game::initState(int) writes Bomb +0x08 and Field-HQ +0x10 to -1.
    // STATE_DATA construction zeros the +0x3C effect array; slots [7]/[8]
    // therefore begin at zero. Suspend restore overlays the saved raw words.
    std::optional<std::int32_t> bombTargetBaseIndex{-1};
    // STATE_DATA +0x0C; item tier 0/1/2, seeded by the constructor and
    // retained after resolution. UseItem writes the selected Bomb tier.
    std::optional<std::int32_t> bombVariantIndex{0};
    std::optional<std::int32_t> bombDurationSlot7{0};
    std::optional<std::int32_t> fieldHqBaseIndex{-1};
    std::optional<std::int32_t> fieldHqDurationSlot8{0};
    // STATE_DATA +0x3C[0..4]: process-pass Speed-up/Battle/Offense/Defense/Hold timers.
    // These are independent of logical-turn Bomb slot 7 and Field-HQ slot 8.
    std::array<std::optional<std::int32_t>, 5> processPassEffectCounters{{
        0, 0, 0, 0, 0
    }};
    // STATE_DATA +0x84..+0xA8: ten per-category item-use counters. The
    // native STATE_DATA constructor fills this complete word range with 13.
    std::array<std::optional<std::int32_t>, 10> itemUseCounters{{
        13, 13, 13, 13, 13, 13, 13, 13, 13, 13
    }};
};

enum class StateDataRuntimeStatus {
    success,
    no_previous_owner,
    not_applicable,
    invalid_state_index,
    unknown_field,
    main_head_value_mismatch,
    field_hq_target_mismatch,
    suspend_record_unavailable,
    invalid_suspend_record
};

// Narrow four-state projection of STATE_DATA fields used by ownership,
// AI item selection (+0x18/+0x1C/+0x24), head selection, process-pass timers
// +0x3C[0..4], and logical-turn Bomb/Field-HQ timers +0x3C[7..8]. All other
// words/elements remain opaque and are retained only through exact raw or
// packed suspend records.
class StateDataRuntime {
public:
    using Storage = std::array<StateDataRuntimeRecord,kStateCount>;
    using TeamIndexArray = std::array<std::int32_t,kStateCount>;

    StateDataRuntime() = default;

    explicit StateDataRuntime(const MapState& map) noexcept {
        for (std::size_t stateIndex = 0; stateIndex < kStateCount; ++stateIndex) {
            records_[stateIndex].mainHeadBaseIndex =
                static_cast<std::int32_t>(
                    map.stateDataSeeds[stateIndex].initialHeadBaseIndex);
        }

        // SetRegulation control bit 0x04 copies unsigned section bytes 7..10
        // into STATE_DATA[0..3] +0x00. Without that override, leave teamIndex
        // unknown rather than assuming state index == team index.
        if ((map.rawControlFlagsByte11 & 0x04u) != 0) {
            for (std::size_t stateIndex = 0; stateIndex < kStateCount; ++stateIndex) {
                records_[stateIndex].teamIndex =
                    static_cast<std::int32_t>(map.rawPrefix[7 + stateIndex]);
            }
        }
        // Bomb and Field-HQ target/duration defaults come from StateData
        // construction plus Game::initState(int); suspend restore can override.
    }

    // Game::getGeneral(stateIndex) returns STATE_DATA +0x14. Its value may
    // be supplied by FreeModeData/SetRegulation before the complete 0xAC
    // STATE_DATA image exists; retain that typed field separately instead of
    // fabricating the other raw words. Full native/suspend records remain
    // authoritative when present.
    [[nodiscard]] std::optional<std::int32_t> generalIndex(
        std::int32_t stateIndex) const noexcept {
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return std::nullopt;
        }
        const std::size_t index = static_cast<std::size_t>(stateIndex);
        if (nativeRecordsAvailable_) {
            return state_data_native_snapshot_detail::readInt32LE(
                nativeRecords_[index],
                state_data_native_snapshot_detail::kGeneralIndexOffset);
        }
        const auto& suspendRecord = suspendRecords_[index];
        if (suspendRecord.has_value()) {
            return suspendRecord->valueAtNativeOffset(0x14);
        }
        return generalIndices_[index];
    }

    [[nodiscard]] std::optional<std::int32_t> teamIndex(
        std::int32_t stateIndex) const noexcept {
        const auto* record = state(stateIndex);
        return record == nullptr ? std::nullopt : record->teamIndex;
    }

    [[nodiscard]] std::optional<std::int32_t> mainHeadBaseIndex(
        std::int32_t stateIndex) const noexcept {
        const auto* record = state(stateIndex);
        return record == nullptr ? std::nullopt : record->mainHeadBaseIndex;
    }

    [[nodiscard]] std::optional<std::int32_t> bombTargetBaseIndex(
        std::int32_t stateIndex) const noexcept {
        const auto* record = state(stateIndex);
        return record == nullptr ? std::nullopt : record->bombTargetBaseIndex;
    }

    [[nodiscard]] std::optional<std::int32_t> bombVariantIndex(
        std::int32_t stateIndex) const noexcept {
        const auto* record = state(stateIndex);
        return record == nullptr ? std::nullopt : record->bombVariantIndex;
    }

    [[nodiscard]] std::optional<std::int32_t> bombDurationSlot7(
        std::int32_t stateIndex) const noexcept {
        const auto* record = state(stateIndex);
        return record == nullptr ? std::nullopt : record->bombDurationSlot7;
    }

    [[nodiscard]] std::optional<std::int32_t> fieldHqBaseIndex(
        std::int32_t stateIndex) const noexcept {
        const auto* record = state(stateIndex);
        return record == nullptr ? std::nullopt : record->fieldHqBaseIndex;
    }

    [[nodiscard]] std::optional<std::int32_t> fieldHqDurationSlot8(
        std::int32_t stateIndex) const noexcept {
        const auto* record = state(stateIndex);
        return record == nullptr ? std::nullopt : record->fieldHqDurationSlot8;
    }

    [[nodiscard]] std::optional<std::int32_t> processPassEffectCounter(
        std::int32_t stateIndex, std::size_t slot) const noexcept {
        const auto* record = state(stateIndex);
        if (record == nullptr || slot >= record->processPassEffectCounters.size()) {
            return std::nullopt;
        }
        return record->processPassEffectCounters[slot];
    }

    // Restore one exact 40-word record from suspendLoad. Serialized scalar
    // fields, including AI cooldown +0x24, are seeded from their native
    // offsets. The omitted +0x18/+0x1C gap retains constructor/initState
    // sentinels. The complete packed record preserves every other word.
    [[nodiscard]] StateDataRuntimeStatus restoreSuspendRecord(
        std::int32_t stateIndex,
        const StateDataSuspendRecord& packedRecord) noexcept {
        auto* record = mutableState(stateIndex);
        if (record == nullptr) return StateDataRuntimeStatus::invalid_state_index;

        record->teamIndex = packedRecord.teamIndex();
        record->mainHeadBaseIndex = packedRecord.mainHeadBaseIndex();
        // These two words are omitted from the suspend record; a newly
        // constructed STATE_DATA / initState row initializes them to -1.
        record->computerItemSelectionSlotOverride = -1;
        record->computerItemTargetBaseIndex = -1;
        record->bombTargetBaseIndex = packedRecord.valueAtNativeOffset(0x08);
        record->bombVariantIndex = packedRecord.valueAtNativeOffset(0x0C);
        // The serialized suspend record carries +0x24, but its in-memory
        // gaps +0x18/+0x1C are not present and retain their constructor values.
        record->computerItemCooldown = packedRecord.valueAtNativeOffset(0x24);
        record->bombDurationSlot7 = packedRecord.valueAtNativeOffset(0x3C + 7 * sizeof(std::int32_t));
        record->fieldHqBaseIndex = packedRecord.fieldHqBaseIndex();
        record->fieldHqDurationSlot8 = packedRecord.fieldHqDurationSlot8();
        for (std::size_t slot = 0;
             slot < record->processPassEffectCounters.size(); ++slot) {
            record->processPassEffectCounters[slot] =
                packedRecord.valueAtNativeOffset(
                    0x3C + slot * sizeof(std::int32_t));
        }
        suspendRecords_[static_cast<std::size_t>(stateIndex)] = packedRecord;
        generalIndices_[static_cast<std::size_t>(stateIndex)] =
            packedRecord.valueAtNativeOffset(0x14);
        if (nativeRecordsAvailable_) {
            const auto general = packedRecord.valueAtNativeOffset(0x14);
            if (general.has_value()) {
                state_data_native_snapshot_detail::writeInt32LE(
                    nativeRecords_[static_cast<std::size_t>(stateIndex)],
                    state_data_native_snapshot_detail::kGeneralIndexOffset,
                    *general);
            }
            if (record->computerItemCooldown.has_value()) {
                state_data_native_snapshot_detail::writeInt32LE(
                    nativeRecords_[static_cast<std::size_t>(stateIndex)],
                    state_data_native_snapshot_detail::kComputerItemCooldownOffset,
                    *record->computerItemCooldown);
            }
        }
        return StateDataRuntimeStatus::success;
    }

    [[nodiscard]] StateDataRuntimeStatus restoreSuspendRecordFromWords(
        std::int32_t stateIndex,
        const std::int32_t* words,
        std::size_t wordCount) noexcept {
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return StateDataRuntimeStatus::invalid_state_index;
        }
        const auto packedRecord =
            StateDataSuspendRecord::fromWords(words, wordCount);
        if (!packedRecord.has_value()) {
            return StateDataRuntimeStatus::invalid_suspend_record;
        }
        return restoreSuspendRecord(stateIndex, *packedRecord);
    }

    // Export is deliberately unavailable for MapState-only records: the
    // runtime does not know the unprojected packed words and must not invent them.
    // For restored records, all projected scalars, including +0x24 cooldown,
    // and the five process-pass timer values overlay.
    [[nodiscard]] StateDataRuntimeStatus exportSuspendRecord(
        std::int32_t stateIndex,
        StateDataSuspendRecord& output) const noexcept {
        const auto* record = state(stateIndex);
        if (record == nullptr) return StateDataRuntimeStatus::invalid_state_index;
        const auto& saved = suspendRecords_[static_cast<std::size_t>(stateIndex)];
        if (!saved.has_value()) {
            return StateDataRuntimeStatus::suspend_record_unavailable;
        }
        if (!record->teamIndex.has_value() ||
            !record->mainHeadBaseIndex.has_value() ||
            !record->bombTargetBaseIndex.has_value() ||
            !record->bombVariantIndex.has_value() ||
            !record->computerItemCooldown.has_value() ||
            !record->bombDurationSlot7.has_value() ||
            !record->fieldHqBaseIndex.has_value() ||
            !record->fieldHqDurationSlot8.has_value()) {
            return StateDataRuntimeStatus::unknown_field;
        }
        for (const auto& counter : record->processPassEffectCounters) {
            if (!counter.has_value()) return StateDataRuntimeStatus::unknown_field;
        }

        StateDataSuspendRecord next = *saved;
        (void)next.setValueAtNativeOffset(0x00, *record->teamIndex);
        (void)next.setValueAtNativeOffset(0x04, *record->mainHeadBaseIndex);
        (void)next.setValueAtNativeOffset(0x08, *record->bombTargetBaseIndex);
        (void)next.setValueAtNativeOffset(0x0C, *record->bombVariantIndex);
        (void)next.setValueAtNativeOffset(0x24, *record->computerItemCooldown);
        (void)next.setValueAtNativeOffset(0x3C + 7 * sizeof(std::int32_t), *record->bombDurationSlot7);
        (void)next.setValueAtNativeOffset(0x10, *record->fieldHqBaseIndex);
        (void)next.setValueAtNativeOffset(0x3C + 8 * sizeof(std::int32_t),
                                          *record->fieldHqDurationSlot8);
        for (std::size_t slot = 0;
             slot < record->processPassEffectCounters.size(); ++slot) {
            (void)next.setValueAtNativeOffset(
                0x3C + slot * sizeof(std::int32_t),
                *record->processPassEffectCounters[slot]);
        }
        output = next;
        return StateDataRuntimeStatus::success;
    }

    [[nodiscard]] StateDataRuntimeStatus exportSuspendRecordToWords(
        std::int32_t stateIndex,
        std::int32_t* destination,
        std::size_t wordCount) const noexcept {
        if (destination == nullptr ||
            wordCount != StateDataSuspendRecord::kWordCount) {
            return StateDataRuntimeStatus::invalid_suspend_record;
        }
        StateDataSuspendRecord packedRecord{};
        const auto status = exportSuspendRecord(stateIndex, packedRecord);
        if (status != StateDataRuntimeStatus::success) return status;
        if (!packedRecord.copyWordsTo(destination, wordCount)) {
            return StateDataRuntimeStatus::invalid_suspend_record;
        }
        return StateDataRuntimeStatus::success;
    }

    [[nodiscard]] bool hasSuspendRecord(
        std::int32_t stateIndex) const noexcept {
        const auto* record = state(stateIndex);
        return record != nullptr &&
            suspendRecords_[static_cast<std::size_t>(stateIndex)].has_value();
    }

    // Block-level cursor adapter for the four consecutive STATE_DATA rows.
    // The caller supplies the current vector cursor; no global payload offset
    // or per-block length prefix exists in the native suspend stream.
    [[nodiscard]] StateDataRuntimeStatus restoreSuspendBlockFromWords(
        const std::int32_t* words,
        std::size_t wordCount) noexcept {
        if (words == nullptr ||
            wordCount != kStateDataSuspendBlockWordCount) {
            return StateDataRuntimeStatus::invalid_suspend_record;
        }

        StateDataRuntime staged = *this;
        for (std::size_t stateIndex = 0; stateIndex < kStateCount; ++stateIndex) {
            const auto status = staged.restoreSuspendRecordFromWords(
                static_cast<std::int32_t>(stateIndex),
                words + stateIndex * kStateDataSuspendWordCount,
                kStateDataSuspendWordCount);
            if (status != StateDataRuntimeStatus::success) return status;
        }
        *this = staged;
        return StateDataRuntimeStatus::success;
    }

    // The output cursor is written only after every state has a retained raw
    // record and every four-field overlay can be produced successfully.
    [[nodiscard]] StateDataRuntimeStatus exportSuspendBlockToWords(
        std::int32_t* destination,
        std::size_t wordCount) const noexcept {
        if (destination == nullptr ||
            wordCount != kStateDataSuspendBlockWordCount) {
            return StateDataRuntimeStatus::invalid_suspend_record;
        }

        std::array<std::int32_t,kStateDataSuspendBlockWordCount> stagedWords{};
        for (std::size_t stateIndex = 0; stateIndex < kStateCount; ++stateIndex) {
            StateDataSuspendRecord packedRecord{};
            const auto status = exportSuspendRecord(
                static_cast<std::int32_t>(stateIndex), packedRecord);
            if (status != StateDataRuntimeStatus::success) return status;
            if (!packedRecord.copyWordsTo(
                    stagedWords.data() + stateIndex * kStateDataSuspendWordCount,
                    kStateDataSuspendWordCount)) {
                return StateDataRuntimeStatus::invalid_suspend_record;
            }
        }

        for (std::size_t index = 0; index < kStateDataSuspendBlockWordCount; ++index) {
            destination[index] = stagedWords[index];
        }
        return StateDataRuntimeStatus::success;
    }

    // Script::expressionScript selector 4 and FreeModeData initialization write
    // STATE_DATA +0x14. Keep this proven field available even before a complete
    // raw/suspend record exists; when either backing image is present, mirror
    // the same value into it as well.
    [[nodiscard]] bool setGeneralIndex(
        std::int32_t stateIndex, std::int32_t value) noexcept {
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return false;
        }
        const std::size_t index = static_cast<std::size_t>(stateIndex);
        auto& suspendRecord = suspendRecords_[index];
        std::optional<StateDataSuspendRecord> stagedSuspend;
        if (suspendRecord.has_value()) {
            stagedSuspend = *suspendRecord;
            if (!stagedSuspend->setValueAtNativeOffset(0x14, value)) {
                return false;
            }
        }

        if (nativeRecordsAvailable_) {
            state_data_native_snapshot_detail::writeInt32LE(
                nativeRecords_[index],
                state_data_native_snapshot_detail::kGeneralIndexOffset,
                value);
        }
        generalIndices_[index] = value;
        if (stagedSuspend.has_value()) {
            suspendRecord = *stagedSuspend;
        }
        return true;
    }

    [[nodiscard]] bool setTeamIndex(
        std::int32_t stateIndex, std::int32_t value) noexcept {
        auto* record = mutableState(stateIndex);
        if (record == nullptr) return false;
        record->teamIndex = value;
        return true;
    }

    [[nodiscard]] bool setMainHeadBaseIndex(
        std::int32_t stateIndex, std::int32_t value) noexcept {
        auto* record = mutableState(stateIndex);
        if (record == nullptr) return false;
        record->mainHeadBaseIndex = value;
        return true;
    }

    [[nodiscard]] bool setBombTargetBaseIndex(
        std::int32_t stateIndex, std::int32_t value) noexcept {
        auto* record = mutableState(stateIndex);
        if (record == nullptr) return false;
        record->bombTargetBaseIndex = value;
        return true;
    }

    [[nodiscard]] bool setBombVariantIndex(
        std::int32_t stateIndex, std::int32_t value) noexcept {
        auto* record = mutableState(stateIndex);
        if (record == nullptr) return false;
        record->bombVariantIndex = value;
        return true;
    }

    [[nodiscard]] bool setBombDurationSlot7(
        std::int32_t stateIndex, std::int32_t value) noexcept {
        auto* record = mutableState(stateIndex);
        if (record == nullptr) return false;
        record->bombDurationSlot7 = value;
        return true;
    }

    [[nodiscard]] bool setBombTargetAndDuration(
        std::int32_t stateIndex, std::int32_t target, std::int32_t duration) noexcept {
        auto* record = mutableState(stateIndex);
        if (record == nullptr) return false;
        record->bombTargetBaseIndex = target;
        record->bombDurationSlot7 = duration;
        return true;
    }

    [[nodiscard]] bool setBombTargetVariantAndDuration(
        std::int32_t stateIndex,
        std::int32_t target,
        std::int32_t variant,
        std::int32_t duration) noexcept {
        auto* record = mutableState(stateIndex);
        if (record == nullptr) return false;
        record->bombTargetBaseIndex = target;
        record->bombVariantIndex = variant;
        record->bombDurationSlot7 = duration;
        return true;
    }

    [[nodiscard]] bool setFieldHqBaseIndex(
        std::int32_t stateIndex, std::int32_t value) noexcept {
        auto* record = mutableState(stateIndex);
        if (record == nullptr) return false;
        record->fieldHqBaseIndex = value;
        return true;
    }

    [[nodiscard]] bool setFieldHqDurationSlot8(
        std::int32_t stateIndex, std::int32_t value) noexcept {
        auto* record = mutableState(stateIndex);
        if (record == nullptr) return false;
        record->fieldHqDurationSlot8 = value;
        return true;
    }

    [[nodiscard]] bool setProcessPassEffectCounter(
        std::int32_t stateIndex,
        std::size_t slot,
        std::int32_t value) noexcept {
        auto* record = mutableState(stateIndex);
        if (record == nullptr ||
            slot >= record->processPassEffectCounters.size()) {
            return false;
        }
        record->processPassEffectCounters[slot] = value;
        return true;
    }

    [[nodiscard]] std::optional<std::int32_t> itemUseCounter(
        std::int32_t stateIndex,
        std::size_t category) const noexcept {
        const auto* record = state(stateIndex);
        if (record == nullptr || category >= record->itemUseCounters.size()) {
            return std::nullopt;
        }
        return record->itemUseCounters[category];
    }

    [[nodiscard]] bool setItemUseCounter(
        std::int32_t stateIndex,
        std::size_t category,
        std::int32_t value) noexcept {
        auto* record = mutableState(stateIndex);
        if (record == nullptr || category >= record->itemUseCounters.size()) {
            return false;
        }
        if (nativeRecordsAvailable_) {
            state_data_native_snapshot_detail::writeInt32LE(
                nativeRecords_[static_cast<std::size_t>(stateIndex)],
                state_data_native_snapshot_detail::kItemUseCountersOffset +
                    category * sizeof(std::int32_t),
                value);
        }
        record->itemUseCounters[category] = value;
        return true;
    }

    [[nodiscard]] bool setFieldHqTargetAndDuration(
        std::int32_t stateIndex,
        std::int32_t targetBaseIndex,
        std::int32_t durationSlot8) noexcept {
        auto* record = mutableState(stateIndex);
        if (record == nullptr) return false;
        record->fieldHqBaseIndex = targetBaseIndex;
        record->fieldHqDurationSlot8 = durationSlot8;
        return true;
    }

    // Applies the native SetNewHead writes after verifying the values observed
    // by phase two. Both fields are preflighted before either is changed.
    [[nodiscard]] StateDataRuntimeStatus applySetNewHeadWrites(
        std::int32_t stateIndex,
        std::int32_t expectedMainHeadBaseIndex,
        std::optional<std::int32_t> mainHeadWrite,
        std::int32_t expectedFieldHqBaseIndex,
        std::optional<std::int32_t> fieldHqClearTarget) noexcept {
        auto* record = mutableState(stateIndex);
        if (record == nullptr) return StateDataRuntimeStatus::invalid_state_index;
        if (!record->mainHeadBaseIndex.has_value() ||
            !record->fieldHqBaseIndex.has_value()) {
            return StateDataRuntimeStatus::unknown_field;
        }
        if (*record->mainHeadBaseIndex != expectedMainHeadBaseIndex) {
            return StateDataRuntimeStatus::main_head_value_mismatch;
        }
        if (*record->fieldHqBaseIndex != expectedFieldHqBaseIndex) {
            return StateDataRuntimeStatus::field_hq_target_mismatch;
        }
        if (fieldHqClearTarget.has_value() &&
            (*fieldHqClearTarget != expectedFieldHqBaseIndex ||
             *fieldHqClearTarget < 0 ||
             !mainHeadWrite.has_value())) {
            return StateDataRuntimeStatus::field_hq_target_mismatch;
        }

        if (mainHeadWrite.has_value()) {
            record->mainHeadBaseIndex = *mainHeadWrite;
        }
        if (fieldHqClearTarget.has_value()) {
            record->fieldHqBaseIndex = -1;
            record->fieldHqDurationSlot8 = 0;
        }
        return StateDataRuntimeStatus::success;
    }

    // Used by SetBaseUser's changed-base cleanup. The duration's previous
    // value need not be known: native code writes zero whenever the target matches.
    [[nodiscard]] StateDataRuntimeStatus clearFieldHqIfTargeted(
        std::int32_t previousOwnerStateIndex,
        std::int32_t changedBaseIndex) noexcept {
        if (previousOwnerStateIndex == -1) {
            return StateDataRuntimeStatus::no_previous_owner;
        }
        auto* record = mutableState(previousOwnerStateIndex);
        if (record == nullptr) return StateDataRuntimeStatus::invalid_state_index;
        if (!record->fieldHqBaseIndex.has_value()) {
            return StateDataRuntimeStatus::unknown_field;
        }
        if (*record->fieldHqBaseIndex != changedBaseIndex) {
            return StateDataRuntimeStatus::field_hq_target_mismatch;
        }
        record->fieldHqBaseIndex = -1;
        record->fieldHqDurationSlot8 = 0;
        return StateDataRuntimeStatus::success;
    }

    [[nodiscard]] bool copyTeamIndexByState(
        TeamIndexArray& output) const noexcept {
        TeamIndexArray next{};
        for (std::size_t stateIndex = 0; stateIndex < kStateCount; ++stateIndex) {
            if (!records_[stateIndex].teamIndex.has_value()) return false;
            next[stateIndex] = *records_[stateIndex].teamIndex;
        }
        output = next;
        return true;
    }

    [[nodiscard]] const Storage& rawRecords() const noexcept {
        return records_;
    }

    [[nodiscard]] bool hasNativeRecordSnapshot() const noexcept {
        return nativeRecordsAvailable_;
    }

    // Typed owners for the three per-faction AI selection words. A full
    // 0xAC raw record is authoritative; otherwise the fresh Free Map path
    // uses the constructor/initState values and mirrors all writes here.
    [[nodiscard]] std::optional<std::int32_t>
    nativeComputerItemSelectionSlotOverride(
        std::int32_t stateIndex) const noexcept {
        const auto* record = state(stateIndex);
        if (record == nullptr) return std::nullopt;
        if (nativeRecordsAvailable_) {
            return state_data_native_snapshot_detail::readInt32LE(
                nativeRecords_[static_cast<std::size_t>(stateIndex)],
                state_data_native_snapshot_detail::
                    kComputerItemSelectionSlotOverrideOffset);
        }
        return record->computerItemSelectionSlotOverride;
    }

    [[nodiscard]] std::optional<std::int32_t>
    nativeComputerItemCooldown(
        std::int32_t stateIndex) const noexcept {
        const auto* record = state(stateIndex);
        if (record == nullptr) return std::nullopt;
        if (nativeRecordsAvailable_) {
            return state_data_native_snapshot_detail::readInt32LE(
                nativeRecords_[static_cast<std::size_t>(stateIndex)],
                state_data_native_snapshot_detail::kComputerItemCooldownOffset);
        }
        const auto& suspendRecord =
            suspendRecords_[static_cast<std::size_t>(stateIndex)];
        if (suspendRecord.has_value()) {
            const auto saved = suspendRecord->valueAtNativeOffset(0x24);
            if (saved.has_value()) return saved;
        }
        return record->computerItemCooldown;
    }

    [[nodiscard]] std::optional<std::int32_t>
    nativeComputerItemTargetBaseIndex(
        std::int32_t stateIndex) const noexcept {
        const auto* record = state(stateIndex);
        if (record == nullptr) return std::nullopt;
        if (nativeRecordsAvailable_) {
            return state_data_native_snapshot_detail::readInt32LE(
                nativeRecords_[static_cast<std::size_t>(stateIndex)],
                state_data_native_snapshot_detail::
                    kComputerItemTargetBaseIndexOffset);
        }
        return record->computerItemTargetBaseIndex;
    }

    // Scene::Game::ComputerUseItem() reads STATE_DATA +0x20 as the
    // Teleporter destination BASE_DATA index after a category-6 candidate
    // wins. This word remains opaque to the general STATE_DATA projection:
    // expose it only when an imported raw/suspend record actually supplies it.
    [[nodiscard]] std::optional<std::int32_t>
    nativeComputerTeleporterDestinationBaseIndex(
        std::int32_t stateIndex) const noexcept {
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return std::nullopt;
        }
        const std::size_t index = static_cast<std::size_t>(stateIndex);
        if (nativeRecordsAvailable_) {
            return state_data_native_snapshot_detail::readInt32LE(
                nativeRecords_[index], 0x20u);
        }
        const auto& suspendRecord = suspendRecords_[index];
        if (suspendRecord.has_value()) {
            const auto saved = suspendRecord->valueAtNativeOffset(0x20u);
            if (saved.has_value()) return saved;
        }
        return state(stateIndex)->computerTeleporterDestinationBaseIndex;
    }

    [[nodiscard]] bool setNativeComputerItemCooldown(
        std::int32_t stateIndex, std::int32_t cooldown) noexcept {
        auto* record = mutableState(stateIndex);
        if (record == nullptr) return false;

        std::optional<StateDataSuspendRecord> stagedSuspend;
        auto& suspendRecord =
            suspendRecords_[static_cast<std::size_t>(stateIndex)];
        if (suspendRecord.has_value()) {
            stagedSuspend = *suspendRecord;
            if (!stagedSuspend->setValueAtNativeOffset(0x24, cooldown)) {
                return false;
            }
        }
        if (nativeRecordsAvailable_) {
            state_data_native_snapshot_detail::writeInt32LE(
                nativeRecords_[static_cast<std::size_t>(stateIndex)],
                state_data_native_snapshot_detail::kComputerItemCooldownOffset,
                cooldown);
        }
        record->computerItemCooldown = cooldown;
        if (stagedSuspend.has_value()) suspendRecord = *stagedSuspend;
        return true;
    }

    [[nodiscard]] bool setNativeComputerItemSelectionSlotOverride(
        std::int32_t stateIndex, std::int32_t inventorySlot) noexcept {
        auto* record = mutableState(stateIndex);
        if (record == nullptr ||
            inventorySlot < -1 ||
            inventorySlot >= static_cast<std::int32_t>(kItemInventorySlotCount)) {
            return false;
        }
        if (nativeRecordsAvailable_) {
            state_data_native_snapshot_detail::writeInt32LE(
                nativeRecords_[static_cast<std::size_t>(stateIndex)],
                state_data_native_snapshot_detail::
                    kComputerItemSelectionSlotOverrideOffset,
                inventorySlot);
        }
        record->computerItemSelectionSlotOverride = inventorySlot;
        return true;
    }

    [[nodiscard]] bool setNativeComputerItemTargetBaseIndex(
        std::int32_t stateIndex, std::int32_t targetBaseIndex) noexcept {
        auto* record = mutableState(stateIndex);
        if (record == nullptr ||
            targetBaseIndex < -1 ||
            targetBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            return false;
        }
        if (nativeRecordsAvailable_) {
            state_data_native_snapshot_detail::writeInt32LE(
                nativeRecords_[static_cast<std::size_t>(stateIndex)],
                state_data_native_snapshot_detail::
                    kComputerItemTargetBaseIndexOffset,
                targetBaseIndex);
        }
        record->computerItemTargetBaseIndex = targetBaseIndex;
        return true;
    }

    [[nodiscard]] bool setNativeComputerTeleporterDestinationBaseIndex(
        std::int32_t stateIndex, std::int32_t destinationBaseIndex) noexcept {
        auto* record = mutableState(stateIndex);
        if (record == nullptr ||
            destinationBaseIndex < -1 ||
            destinationBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            return false;
        }
        if (nativeRecordsAvailable_) {
            state_data_native_snapshot_detail::writeInt32LE(
                nativeRecords_[static_cast<std::size_t>(stateIndex)],
                state_data_native_snapshot_detail::
                    kComputerTeleporterDestinationBaseIndexOffset,
                destinationBaseIndex);
        }
        // The 40-word suspend format omits +0x18..+0x23. Do not fabricate a
        // packed value; retain this runtime-owned word only for the live session.
        record->computerTeleporterDestinationBaseIndex = destinationBaseIndex;
        return true;
    }

    // A native suspend restore provides four complete 40-word packed records,
    // but deliberately does not fabricate the three in-memory words at +0x18
    // through +0x20. Keep this availability separate from a full 0xAC image.
    [[nodiscard]] bool hasCompleteSuspendRecordSet() const noexcept {
        for (const auto& record : suspendRecords_) {
            if (!record.has_value()) return false;
        }
        return true;
    }

    // Return a raw field only when that exact native offset is part of the
    // retained 40-word suspend record. Unserialized gaps remain unavailable.
    [[nodiscard]] std::optional<std::int32_t> suspendRecordValueAtNativeOffset(
        std::int32_t stateIndex,
        std::size_t nativeOffset) const noexcept {
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return std::nullopt;
        }
        const auto& record = suspendRecords_[static_cast<std::size_t>(stateIndex)];
        if (!record.has_value()) return std::nullopt;
        return record->valueAtNativeOffset(nativeOffset);
    }

    // The five item IDs at STATE_DATA +0x28..+0x38 have an independent
    // typed owner. A complete raw 0xAC snapshot remains authoritative when
    // present; fresh Free Map SetFreeItem may populate only these five words
    // without fabricating the other STATE_DATA fields.
    [[nodiscard]] std::optional<StateDataItemInventorySnapshot>
    copyItemInventorySnapshot() const noexcept {
        if (!nativeRecordsAvailable_) return itemInventoryProjection_;

        StateDataItemInventorySnapshot snapshot{};
        using namespace state_data_native_snapshot_detail;
        for (std::size_t stateIndex = 0;
             stateIndex < kStateDataInventoryStateCount;
             ++stateIndex) {
            for (std::size_t slot = 0;
                 slot < kItemInventorySlotCount;
                 ++slot) {
                snapshot[stateIndex][slot] = readInt32LE(
                    nativeRecords_[stateIndex],
                    kItemInventorySlotsOffset + slot * sizeof(std::int32_t));
            }
        }
        return snapshot;
    }

    [[nodiscard]] bool hasItemInventoryProjection() const noexcept {
        return nativeRecordsAvailable_ || itemInventoryProjection_.has_value();
    }

    // Install all four five-slot arrays atomically. -1 is the empty-slot
    // sentinel; nonnegative IDs are kept losslessly because other native
    // producers (for example ItemDrop) can write tiered IDs above 29. The
    // fresh-start SetFreeItem generator itself is bounded to candidates 0..29.
    // When a complete raw image exists, mirror the values into +0x28..+0x38.
    [[nodiscard]] bool setItemInventorySnapshot(
        const StateDataItemInventorySnapshot& snapshot) noexcept {
        for (const auto& row : snapshot) {
            for (const std::int32_t itemId : row) {
                if (itemId < -1) return false;
            }
        }

        if (nativeRecordsAvailable_) {
            using namespace state_data_native_snapshot_detail;
            for (std::size_t stateIndex = 0;
                 stateIndex < kStateDataInventoryStateCount;
                 ++stateIndex) {
                for (std::size_t slot = 0;
                     slot < kItemInventorySlotCount;
                     ++slot) {
                    writeInt32LE(
                        nativeRecords_[stateIndex],
                        kItemInventorySlotsOffset + slot * sizeof(std::int32_t),
                        snapshot[stateIndex][slot]);
                }
            }
        }
        itemInventoryProjection_ = snapshot;
        return true;
    }

    // Native ItemDrop and SetFreeItem write one exact item ID into
    // STATE_DATA +0x28..+0x38. They can update the typed inventory owner even
    // when the rest of the 0xAC raw record is still unavailable.
    [[nodiscard]] bool setItemInventorySlot(
        std::int32_t stateIndex,
        std::size_t slot,
        std::int32_t itemId) noexcept {
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(kStateDataInventoryStateCount) ||
            slot >= kItemInventorySlotCount ||
            itemId < -1 ||
            (!nativeRecordsAvailable_ && !itemInventoryProjection_.has_value())) {
            return false;
        }

        if (nativeRecordsAvailable_) {
            state_data_native_snapshot_detail::writeInt32LE(
                nativeRecords_[static_cast<std::size_t>(stateIndex)],
                state_data_native_snapshot_detail::kItemInventorySlotsOffset +
                    slot * sizeof(std::int32_t),
                itemId);
        }
        if (itemInventoryProjection_.has_value()) {
            (*itemInventoryProjection_)[static_cast<std::size_t>(stateIndex)][slot] =
                itemId;
        }
        return true;
    }

    // Import all four complete 0xAC in-memory STATE_DATA records. This is
    // deliberately separate from the 40-word suspend-vector adapter below:
    // offsets/opaque words absent from suspend are preserved in nativeRecords_.
    [[nodiscard]] bool restoreNativeRecordSnapshot(
        const NativeStateDataSnapshot& snapshot) noexcept {
        StateDataRuntime staged = *this;
        using namespace state_data_native_snapshot_detail;

        for (std::size_t stateIndex = 0; stateIndex < kStateCount; ++stateIndex) {
            const NativeStateDataRecord& raw = snapshot[stateIndex];
            StateDataRuntimeRecord& record = staged.records_[stateIndex];
            staged.generalIndices_[stateIndex] =
                readInt32LE(raw, kGeneralIndexOffset);
            record.teamIndex = readInt32LE(raw, kTeamIndexOffset);
            record.mainHeadBaseIndex = readInt32LE(raw, kMainHeadBaseIndexOffset);
            record.bombTargetBaseIndex = readInt32LE(raw, kBombTargetBaseIndexOffset);
            record.bombVariantIndex = readInt32LE(raw, kBombVariantOffset);
            record.fieldHqBaseIndex = readInt32LE(raw, kFieldHqBaseIndexOffset);
            record.computerItemSelectionSlotOverride =
                readInt32LE(raw, kComputerItemSelectionSlotOverrideOffset);
            record.computerItemTargetBaseIndex =
                readInt32LE(raw, kComputerItemTargetBaseIndexOffset);
            record.computerItemCooldown =
                readInt32LE(raw, kComputerItemCooldownOffset);

            for (std::size_t slot = 0;
                 slot < record.processPassEffectCounters.size(); ++slot) {
                record.processPassEffectCounters[slot] = readInt32LE(
                    raw, kEffectCountersOffset + slot * sizeof(std::int32_t));
            }
            record.bombDurationSlot7 = readInt32LE(
                raw, kEffectCountersOffset + 7 * sizeof(std::int32_t));
            record.fieldHqDurationSlot8 = readInt32LE(
                raw, kEffectCountersOffset + 8 * sizeof(std::int32_t));
            for (std::size_t category = 0;
                 category < record.itemUseCounters.size(); ++category) {
                record.itemUseCounters[category] = readInt32LE(
                    raw, kItemUseCountersOffset +
                        category * sizeof(std::int32_t));
            }
        }

        staged.nativeRecords_ = snapshot;
        staged.itemInventoryProjection_.reset();
        staged.nativeRecordsAvailable_ = true;
        *this = std::move(staged);
        return true;
    }

    // Copy starts from the original in-memory records and overlays only fields
    // represented by StateDataRuntime. The eight base-type counters at +0x64
    // are owned by MapRouteRuntime::StateBaseTypeCounters and are overlaid by
    // that outer adapter. Every other in-memory word remains byte-identical.
    [[nodiscard]] bool copyNativeRecordSnapshot(
        NativeStateDataSnapshot& output) const noexcept {
        if (!nativeRecordsAvailable_) return false;
        using namespace state_data_native_snapshot_detail;
        NativeStateDataSnapshot staged = nativeRecords_;

        for (std::size_t stateIndex = 0; stateIndex < kStateCount; ++stateIndex) {
            const StateDataRuntimeRecord& record = records_[stateIndex];
            if (!record.teamIndex.has_value() ||
                !record.mainHeadBaseIndex.has_value() ||
                !record.bombTargetBaseIndex.has_value() ||
                !record.bombVariantIndex.has_value() ||
                !record.fieldHqBaseIndex.has_value() ||
                !record.computerItemSelectionSlotOverride.has_value() ||
                !record.computerItemTargetBaseIndex.has_value() ||
                !record.computerItemCooldown.has_value() ||
                !record.bombDurationSlot7.has_value() ||
                !record.fieldHqDurationSlot8.has_value()) {
                return false;
            }
            for (const auto& counter : record.processPassEffectCounters) {
                if (!counter.has_value()) return false;
            }
            for (const auto& counter : record.itemUseCounters) {
                if (!counter.has_value()) return false;
            }

            NativeStateDataRecord& raw = staged[stateIndex];
            writeInt32LE(raw, kTeamIndexOffset, *record.teamIndex);
            writeInt32LE(raw, kMainHeadBaseIndexOffset, *record.mainHeadBaseIndex);
            writeInt32LE(raw, kBombTargetBaseIndexOffset, *record.bombTargetBaseIndex);
            writeInt32LE(raw, kBombVariantOffset, *record.bombVariantIndex);
            writeInt32LE(raw, kFieldHqBaseIndexOffset, *record.fieldHqBaseIndex);
            writeInt32LE(
                raw, kComputerItemSelectionSlotOverrideOffset,
                *record.computerItemSelectionSlotOverride);
            writeInt32LE(
                raw, kComputerItemTargetBaseIndexOffset,
                *record.computerItemTargetBaseIndex);
            writeInt32LE(
                raw, kComputerItemCooldownOffset, *record.computerItemCooldown);
            for (std::size_t slot = 0;
                 slot < record.processPassEffectCounters.size(); ++slot) {
                writeInt32LE(
                    raw, kEffectCountersOffset + slot * sizeof(std::int32_t),
                    *record.processPassEffectCounters[slot]);
            }
            writeInt32LE(raw,
                kEffectCountersOffset + 7 * sizeof(std::int32_t),
                *record.bombDurationSlot7);
            writeInt32LE(raw,
                kEffectCountersOffset + 8 * sizeof(std::int32_t),
                *record.fieldHqDurationSlot8);
            for (std::size_t category = 0;
                 category < record.itemUseCounters.size(); ++category) {
                writeInt32LE(
                    raw,
                    kItemUseCountersOffset + category * sizeof(std::int32_t),
                    *record.itemUseCounters[category]);
            }
        }

        output = staged;
        return true;
    }

private:
    [[nodiscard]] const StateDataRuntimeRecord* state(
        std::int32_t stateIndex) const noexcept {
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return nullptr;
        }
        return &records_[static_cast<std::size_t>(stateIndex)];
    }

    [[nodiscard]] StateDataRuntimeRecord* mutableState(
        std::int32_t stateIndex) noexcept {
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return nullptr;
        }
        return &records_[static_cast<std::size_t>(stateIndex)];
    }

    Storage records_{};
    std::array<std::optional<std::int32_t>, kStateCount> generalIndices_{};
    std::array<std::optional<StateDataSuspendRecord>,kStateCount> suspendRecords_{};
    NativeStateDataSnapshot nativeRecords_{};
    std::optional<StateDataItemInventorySnapshot> itemInventoryProjection_{};
    bool nativeRecordsAvailable_{false};
};

} // namespace hills_and_rivers::game
