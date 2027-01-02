#pragma once

#include "script_event_text_command.hpp"
#include "../events/event_face_coordinates.hpp"
#include "../events/event_name_id_lookup.hpp"
#include "../events/event_text_message_lookup.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace hills_and_rivers::script {

inline constexpr std::size_t kNativeEventDataWordCount = 4;
inline constexpr std::size_t kNativeEventDataStrideBytes =
    kNativeEventDataWordCount * sizeof(std::int32_t);

using NativeEventDataRecord = std::array<std::int32_t, kNativeEventDataWordCount>;

struct ScriptEventTextFaceResolution {
    events::EventTextNameIdResolution nameId{};
    events::EventFaceCoordinateResult faceCoordinates{};
};

struct ScriptEventTextSnapshot {
    std::vector<NativeEventDataRecord> records{};
    std::optional<std::int32_t> modeSelector{};
    std::optional<std::int32_t> mapIndex{};
    std::optional<std::size_t> currentRecordCursor{};
    NativeEventDataRecord cachedWords{{-1, -1, -1, -1}};
    std::int32_t cachedNameFaceKey{-1};
    bool skipable{false};
};


enum class ScriptEventTextStatus {
    success,
    record_index_out_of_range,
};

struct ScriptEventTextResult {
    ScriptEventTextStatus status{ScriptEventTextStatus::success};
    std::optional<std::size_t> selectedIndex{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ScriptEventTextStatus::success;
    }
};

// Owns the raw Scene::EventText EventData vector and its native mode/map/
// cursor/cache words. Derived message/name/face lookups consume the raw words
// without changing the EventData representation or suspend snapshot. Localized
// strings come only from an explicitly loaded resource catalog; textures,
// animation and final rendering remain presentation-host responsibilities.
class ScriptEventTextRuntime final : public ScriptEventTextSink {
public:
    ScriptEventTextRuntime() noexcept {
        cachedWords_.fill(-1);
        cachedNameFaceKey_ = -1;
    }

    // Mirrors EventText::show(): keep the existing records, select their
    // current end position, store mode/map, and invalidate name cache only
    // when the map/stage index changes.
    void show(std::int32_t modeSelector, std::int32_t mapIndex) noexcept {
        if (!mapIndex_.has_value() || *mapIndex_ != mapIndex) {
            cachedNameFaceKey_ = -1;
        }
        modeSelector_ = modeSelector;
        mapIndex_ = mapIndex;
        currentRecordCursor_ = records_.size();
    }

    void setSkipable(bool skipable) override { skipable_ = skipable; }

    [[nodiscard]] bool skipable() const noexcept { return skipable_; }

    // EventText::skipEnd(): successful release inside the native Skip Button
    // restores multi-tap handling and clears EventText +0x1B4 eligibility.
    void skipEnd() noexcept { skipable_ = false; }

    // EventText::add(): append the exact four raw words and immediately apply
    // change(back()), which mirrors all four words and updates the name key.
    void addEventText(const ScriptEventTextArguments& arguments) override {
        NativeEventDataRecord record = arguments.fields;
        records_.push_back(record);
        (void)change(records_.size() - 1u);
    }

    // touchSeekBar selects an existing record and calls change(); it never
    // edits the selected EventData or changes the vector length.
    [[nodiscard]] ScriptEventTextResult touchSeekBar(
        std::size_t recordIndex) noexcept {
        return change(recordIndex);
    }

    // EventText::skip() advances the EventData cursor by one, selects the next
    // raw record when present, and leaves the vector itself untouched. At the
    // end it preserves the one-past-end cursor, matching the native +0xCC write
    // and end-of-record latch; the renderer can then stop showing a current row.
    [[nodiscard]] ScriptEventTextResult skipToNextRecord() noexcept {
        if (!currentRecordCursor_.has_value()) {
            return {ScriptEventTextStatus::record_index_out_of_range, std::nullopt};
        }
        const std::size_t next = *currentRecordCursor_ + 1u;
        currentRecordCursor_ = next;
        if (next >= records_.size()) {
            return {ScriptEventTextStatus::record_index_out_of_range, next};
        }
        return change(next);
    }

    // EventText::end(): set logical vector length to zero but retain capacity.
    void end() noexcept {
        // Native EventText::end only makes vector size zero; +0xCC and the
        // four cached last-record words are not written by this routine.
        records_.clear();
    }

    // EventText::update()/draw do not mutate the EventData vector; its
    // page cursor and localized presentation are owned by this runtime/host.
    [[nodiscard]] std::size_t recordCount() const noexcept {
        return records_.size();
    }
    [[nodiscard]] std::size_t recordCapacity() const noexcept {
        return records_.capacity();
    }
    [[nodiscard]] const std::vector<NativeEventDataRecord>& records() const noexcept {
        return records_;
    }
    [[nodiscard]] std::optional<NativeEventDataRecord> record(
        std::size_t index) const noexcept {
        if (index >= records_.size()) return std::nullopt;
        return records_[index];
    }
    [[nodiscard]] std::optional<std::size_t> currentRecordCursor() const noexcept {
        return currentRecordCursor_;
    }
    [[nodiscard]] std::optional<std::int32_t> modeSelector() const noexcept {
        return modeSelector_;
    }
    [[nodiscard]] std::optional<std::int32_t> mapIndex() const noexcept {
        return mapIndex_;
    }
    [[nodiscard]] const NativeEventDataRecord& cachedWords() const noexcept {
        return cachedWords_;
    }
    [[nodiscard]] std::int32_t cachedNameFaceKey() const noexcept {
        return cachedNameFaceKey_;
    }

    // Derive the native getNameId(mode,map,field2) result and the independent
    // getName(field2,field1) map override without mutating raw EventData or the
    // suspend snapshot. A missing record/context is distinct from a native
    // dictionary miss, which is returned inside the resolution status.
    [[nodiscard]] std::optional<events::EventTextNameIdResolution>
    resolveNameIdAt(std::size_t recordIndex) const noexcept {
        if (recordIndex >= records_.size() ||
            !modeSelector_.has_value() ||
            !mapIndex_.has_value()) {
            return std::nullopt;
        }
        const auto& record = records_[recordIndex];
        return events::resolveEventTextNameId(
            *modeSelector_, *mapIndex_, record[1], record[2]);
    }

    [[nodiscard]] std::optional<events::EventTextNameIdResolution>
    resolveCurrentNameId() const noexcept {
        if (!currentRecordCursor_.has_value()) {
            return std::nullopt;
        }
        return resolveNameIdAt(*currentRecordCursor_);
    }

    // Resolve EventData.field1 through the native message-vector lookup and
    // the table/key pair into an explicitly loaded localization catalog.
    // The returned string_view remains owned by the catalog, not this runtime.
    [[nodiscard]] std::optional<events::EventTextMessageResolution>
    resolveMessageAt(
        std::size_t recordIndex,
        const resources::EventTextLocalizationCatalog& localization) const {
        if (recordIndex >= records_.size() ||
            !modeSelector_.has_value() ||
            !mapIndex_.has_value()) {
            return std::nullopt;
        }
        return events::resolveEventTextMessage(
            *modeSelector_, *mapIndex_, records_[recordIndex][1], localization);
    }

    [[nodiscard]] std::optional<events::EventTextMessageResolution>
    resolveCurrentMessage(
        const resources::EventTextLocalizationCatalog& localization) const {
        if (!currentRecordCursor_.has_value()) {
            return std::nullopt;
        }
        return resolveMessageAt(*currentRecordCursor_, localization);
    }

    // Derive the native face-atlas rectangle from EventData word 3 and the
    // resolved post-override name ID. Missing dictionary keys remain distinct
    // from the native no-name sentinel; no texture/rendering state is created.
    [[nodiscard]] std::optional<ScriptEventTextFaceResolution>
    resolveFaceCoordinatesAt(std::size_t recordIndex) const noexcept {
        const auto nameId = resolveNameIdAt(recordIndex);
        if (!nameId.has_value()) {
            return std::nullopt;
        }
        return ScriptEventTextFaceResolution{
            *nameId,
            events::resolveEventFaceCoordinates(
                records_[recordIndex][3], nameId->finalNameId)
        };
    }

    [[nodiscard]] std::optional<ScriptEventTextFaceResolution>
    resolveCurrentFaceCoordinates() const noexcept {
        if (!currentRecordCursor_.has_value()) {
            return std::nullopt;
        }
        return resolveFaceCoordinatesAt(*currentRecordCursor_);
    }

    [[nodiscard]] ScriptEventTextSnapshot copyState() const {
        return {
            records_,
            modeSelector_,
            mapIndex_,
            currentRecordCursor_,
            cachedWords_,
            cachedNameFaceKey_,
            skipable_
        };
    }

    void restoreState(const ScriptEventTextSnapshot& snapshot) {
        records_ = snapshot.records;
        modeSelector_ = snapshot.modeSelector;
        mapIndex_ = snapshot.mapIndex;
        currentRecordCursor_ = snapshot.currentRecordCursor;
        cachedWords_ = snapshot.cachedWords;
        cachedNameFaceKey_ = snapshot.cachedNameFaceKey;
        skipable_ = snapshot.skipable;
    }

private:
    [[nodiscard]] ScriptEventTextResult change(
        std::size_t recordIndex) noexcept {
        if (recordIndex >= records_.size()) {
            return {ScriptEventTextStatus::record_index_out_of_range, std::nullopt};
        }
        currentRecordCursor_ = recordIndex;
        cachedWords_ = records_[recordIndex];
        cachedNameFaceKey_ = records_[recordIndex][2];
        return {ScriptEventTextStatus::success, recordIndex};
    }

    std::vector<NativeEventDataRecord> records_{};
    std::optional<std::int32_t> modeSelector_{};
    std::optional<std::int32_t> mapIndex_{};
    std::optional<std::size_t> currentRecordCursor_{};
    NativeEventDataRecord cachedWords_{{-1, -1, -1, -1}};
    std::int32_t cachedNameFaceKey_{-1};
    bool skipable_{false};
};

} // namespace hills_and_rivers::script
