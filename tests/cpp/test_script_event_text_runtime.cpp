#include "../../core/script/script_event_text_runtime.hpp"

#include <array>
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

bool testShowStoresModeAndMapWithoutClearingRecords() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 23);
    runtime.addEventText({{{0, 7, -1, 4}}});
    runtime.addEventText({{{1, 9, 3, 5}}});

    const auto countBefore = runtime.recordCount();
    runtime.show(5, 23);
    return expect(countBefore == 2 && runtime.recordCount() == 2,
                  "EventText::show does not clear or reconstruct the EventData vector")
        && expect(runtime.modeSelector() == 5 && runtime.mapIndex() == 23,
                  "show stores the current native mode selector and map index")
        && expect(runtime.currentRecordCursor() == 2,
                  "show selects vector.size() as the next/current record cursor")
        && expect(runtime.cachedNameFaceKey() == 3,
                  "same map index does not invalidate the cached face/name key");
}

bool testShowInvalidatesNameCacheOnlyWhenMapIndexChanges() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 8);
    runtime.addEventText({{{1, 2, 7, 3}}});
    runtime.show(3, 8);
    const auto sameMapKey = runtime.cachedNameFaceKey();
    runtime.show(3, 9);
    return expect(sameMapKey == 7 && runtime.cachedNameFaceKey() == -1,
                  "changing map index invalidates the cached name/face key")
        && expect(runtime.recordCount() == 1
                      && runtime.currentRecordCursor() == 1,
                  "map change leaves records intact and moves cursor to existing vector size");
}

bool testAddAppendsFourRawWordsAndRunsChangeOnBack() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 29);
    runtime.addEventText({{{1, 20, 6, 12}}});
    const auto record = runtime.record(0);
    return expect(record == std::optional<script::NativeEventDataRecord>{
                      script::NativeEventDataRecord{{1, 20, 6, 12}}},
                  "addEventText stores the exact four int32 EventData words")
        && expect(runtime.recordCapacity() >= 1
                      && runtime.currentRecordCursor() == 0,
                  "push_back preserves vector storage and change(back()) selects the appended record")
        && expect(runtime.cachedWords() ==
                      script::NativeEventDataRecord{{1, 20, 6, 12}}
                      && runtime.cachedNameFaceKey() == 6,
                  "change(back()) mirrors the raw words and field-2 name cache key");
}

bool testTouchSeekBarSelectsWithoutMutatingOrResizingVector() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 32);
    runtime.addEventText({{{0, 11, -1, 2}}});
    runtime.addEventText({{{1, 12, 8, 3}}});
    const auto before = runtime.records();
    const auto count = runtime.recordCount();
    const auto selected = runtime.touchSeekBar(0);
    const auto after = runtime.records();

    return expect(static_cast<bool>(selected)
                      && selected.selectedIndex == 0
                      && runtime.currentRecordCursor() == 0,
                  "touchSeekBar selects the requested EventData vector element")
        && expect(runtime.recordCount() == count && before == after,
                  "touchSeekBar does not edit or resize the selected raw record vector")
        && expect(runtime.cachedWords() ==
                      script::NativeEventDataRecord{{0, 11, -1, 2}}
                      && runtime.cachedNameFaceKey() == -1,
                  "selecting a record runs change() and refreshes the four raw cached words");
}

bool testTouchSeekBarRejectsInvalidIndexWithoutMutation() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 32);
    runtime.addEventText({{{0, 1, 2, 3}}});
    const auto before = runtime.cachedWords();
    const auto selected = runtime.touchSeekBar(1);
    return expect(selected.status ==
                      script::ScriptEventTextStatus::record_index_out_of_range,
                  "seek-bar index outside the logical EventData vector is rejected")
        && expect(runtime.currentRecordCursor() == 0
                      && runtime.cachedWords() == before
                      && runtime.recordCount() == 1,
                  "invalid selection cannot mutate the native record cache or vector");
}

bool testEndClearsLogicalSizeButRetainsCapacityCursorAndCache() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 33);
    runtime.addEventText({{{1, 2, 9, 4}}});
    runtime.show(1, 33);
    const auto capacity = runtime.recordCapacity();
    const auto cursor = runtime.currentRecordCursor();
    const auto cached = runtime.cachedWords();
    const auto key = runtime.cachedNameFaceKey();

    runtime.end();
    return expect(runtime.recordCount() == 0
                      && runtime.recordCapacity() == capacity,
                  "EventText::end sets logical size to zero without releasing vector capacity")
        && expect(runtime.currentRecordCursor() == cursor
                      && runtime.cachedWords() == cached
                      && runtime.cachedNameFaceKey() == key,
                  "end does not reset cursor + cache fields outside its native write set");
}

bool testSkipableFlagIsOwnedAndSnapshotRestored() {
    script::ScriptEventTextRuntime source;
    source.show(1, 29);
    source.setSkipable(true);
    source.addEventText({{{0, 4, 2, 1}}});
    const auto snapshot = source.copyState();

    script::ScriptEventTextRuntime restored;
    restored.restoreState(snapshot);
    return expect(snapshot.skipable && restored.skipable(),
                  "EventText skip flag mirrors the imported Script::isSkipable value")
        && expect(restored.recordCount() == 1
                      && restored.record(0) ==
                          std::optional<script::NativeEventDataRecord>{
                              script::NativeEventDataRecord{{0, 4, 2, 1}}},
                  "skip flag round-trip preserves the corresponding raw EventData record");
}

bool testEventTextRuntimeImplementsInjectedTextCommandSink() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 29);
    script::ScriptEventTextArguments arguments{{0, 4, -1, 7}};
    runtime.addEventText(arguments);
    return expect(runtime.recordCount() == 1
                      && runtime.record(0) ==
                          std::optional<script::NativeEventDataRecord>{
                              script::NativeEventDataRecord{{0, 4, -1, 7}}},
                  "ScriptEventTextRuntime can directly receive opcode 0/1 sink arguments");
}

bool testEventTextResolvesCurrentNameIdAndMapOverride() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 29);
    runtime.addEventText({{{1, 20, 10, 12}}});

    const auto resolution = runtime.resolveCurrentNameId();
    const auto raw = runtime.record(0);
    return expect(resolution.has_value()
                      && resolution->rawLookup.status ==
                          events::EventNameIdLookupStatus::resolved
                      && resolution->rawLookup.selectedKey ==
                          std::optional<events::EventNameIdKey>{
                              events::EventNameIdKey{1, 29}}
                      && resolution->rawLookup.nameId ==
                          std::optional<std::int32_t>{9}
                      && resolution->finalNameId ==
                          std::optional<std::int32_t>{12}
                      && resolution->overrideApplied,
                  "current EventText record resolves map-29 raw ID 9 and its native 9-to-12 override")
        && expect(raw == std::optional<script::NativeEventDataRecord>{
                            script::NativeEventDataRecord{{1, 20, 10, 12}}}
                      && runtime.cachedWords() ==
                          script::NativeEventDataRecord{{1, 20, 10, 12}},
                  "name-ID resolution is derived and leaves the four raw EventData words untouched");
}

bool testEventTextCurrentResolutionTracksSeekBarSelection() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 9);
    runtime.addEventText({{{0, 7, 8, 0}}});  // Free Map (1,9): raw vector ID 7 -> final 13
    runtime.addEventText({{{1, 8, 9, 0}}});  // Free Map (1,9): raw vector ID 8 -> final 15

    const auto current = runtime.resolveCurrentNameId();
    const auto firstByIndex = runtime.resolveNameIdAt(0);
    if (!expect(current.has_value()
                    && current->finalNameId == std::optional<std::int32_t>{15}
                    && firstByIndex.has_value()
                    && firstByIndex->finalNameId == std::optional<std::int32_t>{13},
                "per-record name-ID derivation uses field2 first and field1 override separately")) {
        return false;
    }

    const auto selected = runtime.touchSeekBar(0);
    const auto afterSelection = runtime.resolveCurrentNameId();
    return expect(static_cast<bool>(selected)
                      && selected.selectedIndex == std::optional<std::size_t>{0}
                      && afterSelection.has_value()
                      && afterSelection->rawLookup.nameId ==
                          std::optional<std::int32_t>{7}
                      && afterSelection->finalNameId ==
                          std::optional<std::int32_t>{13},
                  "current name-ID resolution follows the record selected by touchSeekBar");
}

bool testEventTextPreservesUnregisteredNetworkNameIdKey() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(5, 32);
    runtime.addEventText({{{0, 100, 1, 0}}});

    const auto resolution = runtime.resolveCurrentNameId();
    return expect(resolution.has_value()
                      && resolution->rawLookup.status ==
                          events::EventNameIdLookupStatus::unregistered_key
                      && resolution->rawLookup.selectedKey ==
                          std::optional<events::EventNameIdKey>{
                              events::EventNameIdKey{5, 32}}
                      && !resolution->rawLookup.nameId.has_value()
                      && !resolution->finalNameId.has_value(),
                  "EventText selector 5 keeps the absent (5,32) key instead of aliasing Free Map (1,32)");
}

bool testEventTextNegativeField2ReturnsNoNameBeforeDictionaryLookup() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(5, 32);
    runtime.addEventText({{{0, 100, -1, 0}}});

    const auto resolution = runtime.resolveCurrentNameId();
    return expect(resolution.has_value()
                      && resolution->rawLookup.status ==
                          events::EventNameIdLookupStatus::no_name
                      && resolution->rawLookup.nameId ==
                          std::optional<std::int32_t>{-1}
                      && resolution->finalNameId ==
                          std::optional<std::int32_t>{-1},
                  "negative EventData field2 returns the native no-name sentinel before missing mode-5 lookup");
}

bool testEventTextNameIdResolutionRequiresCurrentOwnedRecordAndModeMap() {
    script::ScriptEventTextRuntime runtime;
    if (!expect(!runtime.resolveCurrentNameId().has_value()
                    && !runtime.resolveNameIdAt(0).has_value(),
                "uninitialized EventText has no lookup context or current record")) {
        return false;
    }

    runtime.show(1, 29);
    if (!expect(!runtime.resolveCurrentNameId().has_value(),
                "show cursor at vector end is not a valid EventData record")) {
        return false;
    }

    runtime.addEventText({{{0, 4, 10, 0}}});
    const auto beforeEnd = runtime.resolveCurrentNameId();
    runtime.end();
    return expect(beforeEnd.has_value()
                      && beforeEnd->finalNameId ==
                          std::optional<std::int32_t>{12}
                      && !runtime.resolveCurrentNameId().has_value(),
                  "logical EventText::end removes lookup eligibility without resetting the native cursor");
}

bool testEventTextResolvesLowNameFaceCoordinatesWithSignedDelta() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 0);
    runtime.addEventText({{{0, 7, 2, 0}}}); // Free Map key (1,0): field2 2 -> name ID 1.

    const auto resolution = runtime.resolveCurrentFaceCoordinates();
    return expect(resolution.has_value()
                      && resolution->nameId.finalNameId ==
                          std::optional<std::int32_t>{1}
                      && resolution->faceCoordinates.status ==
                          events::EventFaceCoordinateStatus::resolved
                      && resolution->faceCoordinates.lowNameIdBranch
                      && resolution->faceCoordinates.delta ==
                          std::optional<std::int64_t>{-5}
                      && resolution->faceCoordinates.gridColumn ==
                          std::optional<std::int64_t>{-1}
                      && resolution->faceCoordinates.gridRow ==
                          std::optional<std::int64_t>{-2}
                      && resolution->faceCoordinates.rect.has_value()
                      && resolution->faceCoordinates.rect->x ==
                          -events::kEventFaceWidth
                      && resolution->faceCoordinates.rect->y ==
                          -2.0F * events::kEventFaceHeight,
                  "current EventText record derives the low-ID face rectangle with native signed arithmetic");
}

bool testEventTextFaceCoordinatesUsePostOverrideNameId() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 29);
    runtime.addEventText({{{1, 20, 10, -33}}}); // raw ID 9 -> overridden ID 12.

    const auto resolution = runtime.resolveCurrentFaceCoordinates();
    return expect(resolution.has_value()
                      && resolution->nameId.rawLookup.nameId ==
                          std::optional<std::int32_t>{9}
                      && resolution->nameId.finalNameId ==
                          std::optional<std::int32_t>{12}
                      && resolution->faceCoordinates.status ==
                          events::EventFaceCoordinateStatus::resolved
                      && !resolution->faceCoordinates.lowNameIdBranch
                      && resolution->faceCoordinates.delta ==
                          std::optional<std::int64_t>{5}
                      && resolution->faceCoordinates.gridColumn ==
                          std::optional<std::int64_t>{1}
                      && resolution->faceCoordinates.gridRow ==
                          std::optional<std::int64_t>{2}
                      && resolution->faceCoordinates.rect->x ==
                          events::kEventFaceWidth
                      && resolution->faceCoordinates.rect->y ==
                          2.0F * events::kEventFaceHeight,
                  "face coordinates consume the post-override name ID and high-ID branch ignores field3");
}

bool testEventTextFaceCoordinatesFollowSeekBarCurrentRecord() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 9);
    runtime.addEventText({{{0, 0, 8, 1}}}); // raw 7 -> final 13.
    runtime.addEventText({{{1, 0, 9, 2}}}); // raw 8 -> final 15.

    const auto current = runtime.resolveCurrentFaceCoordinates();
    if (!expect(current.has_value()
                    && current->nameId.finalNameId ==
                        std::optional<std::int32_t>{15}
                    && current->faceCoordinates.delta ==
                        std::optional<std::int64_t>{8},
                "the appended current record resolves through map-9 name override 8-to-15")) {
        return false;
    }

    const auto selected = runtime.touchSeekBar(0);
    const auto selectedFace = runtime.resolveCurrentFaceCoordinates();
    return expect(static_cast<bool>(selected)
                      && selected.selectedIndex == std::optional<std::size_t>{0}
                      && selectedFace.has_value()
                      && selectedFace->nameId.finalNameId ==
                          std::optional<std::int32_t>{13}
                      && selectedFace->faceCoordinates.delta ==
                          std::optional<std::int64_t>{6},
                  "face-coordinate accessor follows the selected EventText record rather than the newest append");
}

bool testEventTextFaceResolutionDistinguishesNoNameFromMissingKey() {
    script::ScriptEventTextRuntime noNameRuntime;
    noNameRuntime.show(5, 32);
    noNameRuntime.addEventText({{{0, 100, -1, 8}}});
    const auto noName = noNameRuntime.resolveCurrentFaceCoordinates();

    script::ScriptEventTextRuntime missingRuntime;
    missingRuntime.show(5, 32);
    missingRuntime.addEventText({{{0, 100, 1, 8}}});
    const auto missing = missingRuntime.resolveCurrentFaceCoordinates();

    return expect(noName.has_value()
                      && noName->nameId.rawLookup.status ==
                          events::EventNameIdLookupStatus::no_name
                      && noName->faceCoordinates.status ==
                          events::EventFaceCoordinateStatus::no_name
                      && !noName->faceCoordinates.rect.has_value(),
                  "negative field2 propagates the native no-name result without a face rectangle")
        && expect(missing.has_value()
                      && missing->nameId.rawLookup.status ==
                          events::EventNameIdLookupStatus::unregistered_key
                      && missing->faceCoordinates.status ==
                          events::EventFaceCoordinateStatus::name_id_unavailable
                      && !missing->faceCoordinates.rect.has_value(),
                  "unregistered Network dictionary key does not collapse into the no-name sentinel");
}

} // namespace

int main() {
    const bool passed =
        testShowStoresModeAndMapWithoutClearingRecords()
        && testShowInvalidatesNameCacheOnlyWhenMapIndexChanges()
        && testAddAppendsFourRawWordsAndRunsChangeOnBack()
        && testTouchSeekBarSelectsWithoutMutatingOrResizingVector()
        && testTouchSeekBarRejectsInvalidIndexWithoutMutation()
        && testEndClearsLogicalSizeButRetainsCapacityCursorAndCache()
        && testEventTextRuntimeImplementsInjectedTextCommandSink()
        && testSkipableFlagIsOwnedAndSnapshotRestored()
        && testEventTextResolvesCurrentNameIdAndMapOverride()
        && testEventTextCurrentResolutionTracksSeekBarSelection()
        && testEventTextPreservesUnregisteredNetworkNameIdKey()
        && testEventTextNegativeField2ReturnsNoNameBeforeDictionaryLookup()
        && testEventTextNameIdResolutionRequiresCurrentOwnedRecordAndModeMap()
        && testEventTextResolvesLowNameFaceCoordinatesWithSignedDelta()
        && testEventTextFaceCoordinatesUsePostOverrideNameId()
        && testEventTextFaceCoordinatesFollowSeekBarCurrentRecord()
        && testEventTextFaceResolutionDistinguishesNoNameFromMissingKey();
    if (!passed) return 1;
    std::cout << "[PASS] 17 Script EventText runtime tests\n";
}
