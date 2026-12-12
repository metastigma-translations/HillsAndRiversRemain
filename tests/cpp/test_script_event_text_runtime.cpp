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
        && testSkipableFlagIsOwnedAndSnapshotRestored();
    if (!passed) return 1;
    std::cout << "[PASS] 8 Script EventText runtime tests\n";
}
