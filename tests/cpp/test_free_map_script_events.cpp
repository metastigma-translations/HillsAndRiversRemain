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

} // namespace

int main() {
    const bool passed =
        testLoadsDescriptorsAndLosslessNestedCommandStrings()
        && testParsesEmptyModeZeroEventList()
        && testRejectsNativeNonAdvancingModeThreePrefix()
        && testRejectsTruncatedPrefixPayloadAndCursorTable()
        && testRejectsCursorUnderflowAndMissingEventCount()
        && testRejectsTruncatedDescriptorAndNegativeNestedCount()
        && testRejectsTruncatedAndNegativeNestedCommands();
    if (!passed) return 1;
    std::cout << "[PASS] 7 Free Map Script event loader test groups\n";
    return 0;
}
