#include "../../core/script/free_map_event_loader.hpp"

#include <algorithm>
#include <cstdint>
#include <iostream>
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

void appendBe16(std::vector<std::uint8_t>& bytes, std::uint16_t value) {
    bytes.push_back(static_cast<std::uint8_t>(value >> 8u));
    bytes.push_back(static_cast<std::uint8_t>(value & 0xFFu));
}

game::MapState makeMap(std::uint8_t control,
                       std::vector<std::uint8_t> tail) {
    game::MapState map{};
    map.rawControlByte = control;
    map.controlByteOffset = 0x5A0u;
    map.bytesAfterControl = std::move(tail);
    return map;
}

std::vector<std::uint8_t> makeEventTail(
    std::uint8_t control,
    const std::vector<std::uint8_t>& eventPayload) {
    std::vector<std::uint8_t> tail;
    for (std::size_t i = 0; i < control; ++i) {
        tail.push_back(0); // empty length-prefixed mode entry
    }
    tail.resize(tail.size() + script::kNativeMapEventCursorReadCount * 2u, 0);
    tail.insert(tail.end(), eventPayload.begin(), eventPayload.end());
    return tail;
}

std::vector<std::uint8_t> makeEventPayloadWithOneCommand() {
    std::vector<std::uint8_t> payload;
    payload.push_back(1); // event count
    std::vector<std::uint8_t> descriptor(script::kNativeMapEventDescriptorSize, 0);
    descriptor[1] = 4;
    descriptor[18] = 0;
    payload.insert(payload.end(), descriptor.begin(), descriptor.end());
    appendBe16(payload, 1); // nested command count
    payload.push_back(0x2A); // marker
    payload.push_back(3); // signed payload length
    payload.push_back(0x41);
    payload.push_back(0x42);
    payload.push_back(0x43);
    return payload;
}

bool testLoadsDescriptorsAndLosslessNestedCommandStrings() {
    const auto eventPayload = makeEventPayloadWithOneCommand();
    const auto tail = makeEventTail(0x15, eventPayload);
    const auto map = makeMap(0x15, tail);
    const auto loaded = script::loadFreeMapScriptEvents(map);

    if (!expect(static_cast<bool>(loaded), "valid native event directory and payload parse")) {
        return false;
    }
    const auto& metadata = loaded.directory;
    const auto& snapshot = loaded.snapshot;
    const auto nativeString =
        snapshot.nestedCommandsByEvent[0][0].nativeStringBytes();
    return expect(metadata.rawControlByte == 0x15
                      && metadata.modeSelector == 1
                      && metadata.prefixEntryCount == 21
                      && metadata.prefixGroupWidth == 1,
                  "selector-1 prefix uses 21 one-entry records")
        && expect(metadata.prefixEndOffset == 21
                      && metadata.eventCountOffset == 21 + 512
                      && metadata.eventPayloadEndOffset == tail.size()
                      && metadata.trailingBytes == 0,
                  "all 256 chained BE16 cursor reads land exactly at the event payload")
        && expect(metadata.sectionEventCountOffset ==
                      map.controlByteOffset + 1u + metadata.eventCountOffset,
                  "section-relative event-count offset includes the control-byte boundary")
        && expect(snapshot.rawMapEventControlByte == 0x15
                      && snapshot.rawMapEventDirectoryBytes == tail
                      && snapshot.rawPrefixEntries.size() == 21,
                  "the full directory tail and every length-prefixed record are preserved")
        && expect(snapshot.descriptorTable.descriptors.size() == 1
                      && snapshot.descriptorTable.descriptors[0][1] == 4
                      && snapshot.descriptorTable.descriptors[0][18] == 0,
                  "the complete 30-byte descriptor remains byte-exact")
        && expect(snapshot.nestedCommandsByEvent.size() == 1
                      && snapshot.nestedCommandsByEvent[0].size() == 1,
                  "nested command count remains attached to its event descriptor")
        && expect(snapshot.nestedCommandsByEvent[0][0].markerByte == 0x2A
                      && snapshot.nestedCommandsByEvent[0][0].signedPayloadLength == 3
                      && snapshot.nestedCommandsByEvent[0][0].payloadBytes ==
                          std::vector<std::uint8_t>({0x41, 0x42, 0x43}),
                  "nested marker, signed length and payload are preserved")
        && expect(snapshot.nestedCommandsByEvent[0][0].rawWireBytes ==
                      std::vector<std::uint8_t>({0x2A, 0x03, 0x41, 0x42, 0x43})
                      && nativeString == std::vector<std::uint8_t>({0x2A, 0x41, 0x42, 0x43}),
                  "raw wire record is retained and native string excludes the length byte");
}

bool testParsesEmptyModeZeroEventList() {
    const auto tail = makeEventTail(0, {0});
    const auto loaded = script::loadFreeMapScriptEvents(makeMap(0, tail));
    return expect(static_cast<bool>(loaded), "empty mode-zero event list parses")
        && expect(loaded.directory.prefixGroupWidth == 4
                      && loaded.directory.prefixEntryCount == 0
                      && loaded.directory.eventCount == 0
                      && loaded.snapshot.descriptorTable.descriptors.empty()
                      && loaded.snapshot.nestedCommandsByEvent.empty(),
                  "mode-zero uses four-entry grouping and retains an empty descriptor list");
}

bool testRejectsNativeNonAdvancingModeThreePrefix() {
    const auto loaded = script::loadFreeMapScriptEvents(makeMap(7, {0}));
    return expect(loaded.error ==
                      script::ScriptEventMapLoadError::native_nonadvancing_mode3_prefix,
                  "mode-3 control > 3 stays an explicit native non-advancing error");
}

bool testRejectsTruncatedPrefixPayloadAndCursorTable() {
    const auto prefix = script::loadFreeMapScriptEvents(makeMap(1, {5, 0x11}));
    const auto cursor = script::loadFreeMapScriptEvents(makeMap(0, {0}));
    return expect(prefix.error ==
                      script::ScriptEventMapLoadError::truncated_prefix_entry_payload,
                  "length-prefixed mode record cannot read beyond the section tail")
        && expect(cursor.error ==
                      script::ScriptEventMapLoadError::truncated_cursor_table_read,
                  "all 256 signed cursor reads must be present");
}

bool testRejectsCursorUnderflowAndMissingEventCount() {
    std::vector<std::uint8_t> badCursor(512, 0);
    badCursor[0] = 0x80;
    badCursor[1] = 0x00; // signed BE16 -32768
    const auto underflow = script::loadFreeMapScriptEvents(makeMap(0, badCursor));
    const auto missing = script::loadFreeMapScriptEvents(
        makeMap(0, std::vector<std::uint8_t>(512, 0)));
    return expect(underflow.error ==
                      script::ScriptEventMapLoadError::cursor_target_out_of_range,
                  "negative chained cursor target is rejected")
        && expect(missing.error ==
                      script::ScriptEventMapLoadError::missing_event_count,
                  "event-count byte must follow the 256 cursor reads");
}

bool testRejectsTruncatedDescriptorAndNegativeNestedCount() {
    std::vector<std::uint8_t> shortDescriptor(512, 0);
    shortDescriptor.push_back(1);
    const auto truncated = script::loadFreeMapScriptEvents(
        makeMap(0, shortDescriptor));

    std::vector<std::uint8_t> negativeCount(512, 0);
    negativeCount.push_back(1);
    negativeCount.resize(negativeCount.size() + 30, 0);
    appendBe16(negativeCount, 0xFFFF);
    const auto negative = script::loadFreeMapScriptEvents(
        makeMap(0, negativeCount));
    return expect(truncated.error ==
                      script::ScriptEventMapLoadError::truncated_event_descriptor,
                  "30-byte descriptor and signed BE16 subcount are required")
        && expect(negative.error ==
                      script::ScriptEventMapLoadError::negative_nested_command_count,
                  "negative signed BE16 nested count is rejected");
}

bool testRejectsTruncatedAndNegativeNestedCommands() {
    std::vector<std::uint8_t> prefix(512, 0);
    prefix.push_back(1);
    prefix.resize(prefix.size() + 30, 0);
    appendBe16(prefix, 1);
    const auto shortHeader = script::loadFreeMapScriptEvents(makeMap(0, prefix));

    auto negativeLength = prefix;
    negativeLength.push_back(0x2A);
    negativeLength.push_back(0xFF);
    const auto negative = script::loadFreeMapScriptEvents(
        makeMap(0, negativeLength));

    auto shortPayload = prefix;
    shortPayload.push_back(0x2A);
    shortPayload.push_back(2);
    shortPayload.push_back(0x41);
    const auto truncated = script::loadFreeMapScriptEvents(
        makeMap(0, shortPayload));

    return expect(shortHeader.error ==
                      script::ScriptEventMapLoadError::truncated_nested_command_header,
                  "nested command marker and length bytes are bounds-checked")
        && expect(negative.error ==
                      script::ScriptEventMapLoadError::negative_nested_command_length,
                  "negative signed nested payload lengths are rejected")
        && expect(truncated.error ==
                      script::ScriptEventMapLoadError::truncated_nested_command_payload,
                  "nested payload cannot overrun the section tail");
}


bool testEventDataInitReservesAndMutatesNativeDescriptorTypes() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 42;
    snapshot.queue.activeEventIndex = 99;
    snapshot.queue.operationState = 18;
    snapshot.queue.deferredStartIndex = 77;
    snapshot.queue.pendingEventIndices[0] = 88;

    auto type0 = script::ScriptEventDescriptorRaw{};
    type0[1] = 0;
    type0[6] = 0;
    auto type1First = script::ScriptEventDescriptorRaw{};
    type1First[1] = 1;
    type1First[6] = 0;
    auto type1Last = script::ScriptEventDescriptorRaw{};
    type1Last[1] = 1;
    type1Last[6] = 0;
    auto type3 = script::ScriptEventDescriptorRaw{};
    type3[1] = 3;
    type3[18] = 0x44;
    auto type5 = script::ScriptEventDescriptorRaw{};
    type5[1] = 5;
    type5[18] = 0x55;
    type5[19] = 0x12;
    type5[20] = 0x34;
    type5[24] = 0x66;
    auto type2 = script::ScriptEventDescriptorRaw{};
    type2[1] = 2;
    auto type4 = script::ScriptEventDescriptorRaw{};
    type4[1] = 4;
    snapshot.descriptorTable.descriptors = {
        type0, type1First, type1Last, type3, type5, type2, type4
    };

    const auto initialized = script::initializeFreeMapScriptEvents(snapshot);
    return expect(static_cast<bool>(initialized),
                  "Free Map EventDataInit completes for recovered immediate-appearance records")
        && expect(initialized.processedDescriptorCount == 7
                      && initialized.immediateReservations == 1
                      && initialized.deferredStartWrites == 2
                      && initialized.type3Mutations == 1
                      && initialized.type5Mutations == 1,
                  "all six native numeric type branches are counted separately")
        && expect(snapshot.queue.activeEventIndex == 0
                      && snapshot.queue.commandCursor == std::optional<std::int32_t>{0}
                      && snapshot.queue.deferredStartIndex == 2
                      && snapshot.queue.operationState == -1
                      && snapshot.queue.pendingEventIndices[0] == -1,
                  "type 0 reserves immediately and the last passing type 1 wins the single deferred slot")
        && expect(snapshot.descriptorTable.descriptors[3][18] == 0
                      && snapshot.descriptorTable.descriptors[3][20] == 0x44,
                  "type 3 copies +18 to +20 and clears +18")
        && expect(snapshot.descriptorTable.descriptors[4][18] == 0
                      && snapshot.descriptorTable.descriptors[4][21] == 0x55
                      && snapshot.descriptorTable.descriptors[4][22] == 0x12
                      && snapshot.descriptorTable.descriptors[4][23] == 0x34
                      && snapshot.descriptorTable.descriptors[4][24] == 0,
                  "type 5 moves +18 to +21, copies BE16 +19..20 to +22..23 and clears +24");
}

bool testEventDataInitPreservesUntouchedCommandCursor() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 5;
    snapshot.queue.commandCursor = 17;
    snapshot.queue.operationState = 18;
    snapshot.queue.deferredStartIndex = 8;
    snapshot.queue.pendingEventIndices[0] = 3;
    auto type4 = script::ScriptEventDescriptorRaw{};
    type4[1] = 4;
    snapshot.descriptorTable.descriptors.push_back(type4);

    const auto initialized = script::initializeFreeMapScriptEvents(snapshot);
    return expect(static_cast<bool>(initialized), "type-4-only map initializes")
        && expect(snapshot.queue.activeEventIndex == -1
                      && snapshot.queue.pendingEventIndices[0] == -1
                      && snapshot.queue.operationState == -1
                      && snapshot.queue.deferredStartIndex == -1,
                  "ScriptStackClear state is reset before EventDataInit")
        && expect(snapshot.queue.commandCursor == std::optional<std::int32_t>{17},
                  "the current command cursor is preserved because ScriptStackClear does not write +0x10C");
}

bool testEventDataInitRejectsConditionalAppearanceAtomically() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 9;
    snapshot.queue.commandCursor = 23;
    auto conditionalType0 = script::ScriptEventDescriptorRaw{};
    conditionalType0[1] = 0;
    conditionalType0[6] = 1;
    snapshot.descriptorTable.descriptors.push_back(conditionalType0);

    const auto initialized = script::initializeFreeMapScriptEvents(snapshot);
    return expect(initialized.error ==
                      script::ScriptEventMapInitError::conditional_appearance_requires_native_predicate,
                  "nonzero +6 appearance predicates stay explicitly unsupported without ConditionCheck inputs")
        && expect(snapshot.queue.activeEventIndex == 9
                      && snapshot.queue.commandCursor == std::optional<std::int32_t>{23}
                      && snapshot.descriptorTable.descriptors[0] == conditionalType0,
                  "unsupported appearance conditions do not partially mutate the source snapshot");
}

bool testEventDataInitRejectsFullQueueWithoutOverwriting() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    for (std::size_t i = 0; i < 18; ++i) {
        auto type0 = script::ScriptEventDescriptorRaw{};
        type0[1] = 0;
        type0[6] = 0;
        snapshot.descriptorTable.descriptors.push_back(type0);
    }

    const auto initialized = script::initializeFreeMapScriptEvents(snapshot);
    return expect(initialized.error ==
                      script::ScriptEventMapInitError::reserve_script_queue_full_fallback_required,
                  "the native queue-full fallback remains an explicit boundary")
        && expect(snapshot.queue.activeEventIndex == -1
                      && snapshot.descriptorTable.descriptors.size() == 18
                      && snapshot.queue.pendingEventIndices[0] == -1,
                  "queue-full failure leaves the original runtime snapshot untouched");
}

} // namespace

int main() {
    const bool passed =
        testLoadsDescriptorsAndLosslessNestedCommandStrings()
        && testParsesEmptyModeZeroEventList()
        && testRejectsNativeNonAdvancingModeThreePrefix()
        && testRejectsTruncatedPrefixPayloadAndCursorTable()
        && testRejectsCursorUnderflowAndMissingEventCount()
        && testRejectsTruncatedDescriptorAndNegativeNestedCount()
        && testRejectsTruncatedAndNegativeNestedCommands()
        && testEventDataInitReservesAndMutatesNativeDescriptorTypes()
        && testEventDataInitPreservesUntouchedCommandCursor()
        && testEventDataInitRejectsConditionalAppearanceAtomically()
        && testEventDataInitRejectsFullQueueWithoutOverwriting();
    if (!passed) return 1;
    std::cout << "[PASS] 11 Free Map Script event loader/init test groups\n";
    return 0;
}
