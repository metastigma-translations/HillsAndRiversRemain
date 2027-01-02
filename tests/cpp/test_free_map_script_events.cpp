#include "../../core/script/free_map_event_loader.hpp"

#include <algorithm>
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

void appendBe16(std::vector<std::uint8_t>& bytes, std::uint16_t value) {
    bytes.push_back(static_cast<std::uint8_t>(value >> 8u));
    bytes.push_back(static_cast<std::uint8_t>(value & 0xFFu));
}

game::MapState makeMap(std::uint8_t control,
                       std::vector<std::uint8_t> tail,
                       std::size_t actualMapId = 0u) {
    game::MapState map{};
    map.actualMapId = actualMapId;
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

class ScriptEventInitPredicateHost final
    : public script::ScriptEventPredicateHost {
public:
    explicit ScriptEventInitPredicateHost(
        std::vector<std::optional<bool>> values)
        : appearance(std::move(values)) {}

    [[nodiscard]] std::optional<bool> isEventAppearing(
        std::size_t eventIndex,
        const script::ScriptEventDescriptorState& descriptor) const override {
        calls.push_back(eventIndex);
        eventTypes.push_back(descriptor.eventType);
        if (!descriptor.rawDescriptorBytes.has_value()) return std::nullopt;
        sawRawDescriptor = true;
        if (eventIndex >= appearance.size()) return std::nullopt;
        return appearance[eventIndex];
    }

    [[nodiscard]] std::optional<bool> checkOtherEventPredicate(
        std::size_t,
        const script::ScriptEventDescriptorState&,
        const script::ScriptEventCheckRequest&) const override {
        return std::nullopt;
    }

    std::vector<std::optional<bool>> appearance;
    mutable std::vector<std::size_t> calls;
    mutable std::vector<std::int8_t> eventTypes;
    mutable bool sawRawDescriptor{false};
};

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

bool testStoryMode3CompatibilityRecoveryIsNarrowAndBounded() {
    const auto eventPayload = makeEventPayloadWithOneCommand();
    const auto sevenEntryTail = makeEventTail(7u, eventPayload);
    const auto section6 = makeMap(7u, sevenEntryTail, 5u);
    const auto recovered6 = script::loadFreeMapScriptEvents(
        section6, script::ScriptEventMapPrefixPolicy::story_mode3_compatibility);

    const auto section7 = makeMap(7u, sevenEntryTail, 6u);
    const auto section8 = makeMap(7u, sevenEntryTail, 7u);
    const auto recovered7 = script::loadFreeMapScriptEvents(
        section7, script::ScriptEventMapPrefixPolicy::story_mode3_compatibility);
    const auto recovered8 = script::loadFreeMapScriptEvents(
        section8, script::ScriptEventMapPrefixPolicy::story_mode3_compatibility);

    const auto elevenEntryTail = makeEventTail(11u, eventPayload);
    const auto section9 = makeMap(11u, elevenEntryTail, 8u);
    const auto recovered9 = script::loadFreeMapScriptEvents(
        section9, script::ScriptEventMapPrefixPolicy::story_mode3_compatibility);

    const auto freeMap7 = makeMap(7u, sevenEntryTail, 0u);
    const auto invalidSection = makeMap(11u, elevenEntryTail, 7u);
    const auto defaultSection6 = script::loadFreeMapScriptEvents(section6);
    const auto freeMapResult = script::loadFreeMapScriptEvents(
        freeMap7, script::ScriptEventMapPrefixPolicy::story_mode3_compatibility);
    const auto invalidStoryResult = script::loadFreeMapScriptEvents(
        invalidSection, script::ScriptEventMapPrefixPolicy::story_mode3_compatibility);

    return expect(static_cast<bool>(recovered6) &&
                      recovered6.directory.storyMode3CompatibilityRecovery &&
                      recovered6.directory.prefixEntryCount == 7u &&
                      recovered6.directory.prefixGroupWidth == 3u &&
                      recovered6.directory.prefixEndOffset == 7u &&
                      recovered6.directory.eventCount == 1u &&
                      recovered6.directory.eventPayloadEndOffset == sevenEntryTail.size() &&
                      recovered6.snapshot.rawPrefixEntries.size() == 7u &&
                      recovered6.snapshot.descriptorTable.descriptors.size() == 1u,
                  "Story section6 control7 uses seven prefix entries and a bounded 256-read directory parse")
        && expect(static_cast<bool>(recovered7) &&
                      recovered7.directory.storyMode3CompatibilityRecovery &&
                      recovered7.directory.prefixEntryCount == 7u &&
                      recovered7.directory.eventCount == 1u,
                  "Story section7 control7 uses the same bounded compatibility path")
        && expect(static_cast<bool>(recovered8) &&
                      recovered8.directory.storyMode3CompatibilityRecovery &&
                      recovered8.directory.prefixEntryCount == 7u &&
                      recovered8.directory.eventCount == 1u,
                  "Story section8 control7 uses the same bounded compatibility path")
        && expect(static_cast<bool>(recovered9) &&
                      recovered9.directory.storyMode3CompatibilityRecovery &&
                      recovered9.directory.prefixEntryCount == 11u &&
                      recovered9.directory.prefixEndOffset == 11u &&
                      recovered9.directory.eventCount == 1u &&
                      recovered9.directory.eventPayloadEndOffset == elevenEntryTail.size(),
                  "Story section9 control11 consumes exactly eleven entries before the same checked directory parser")
        && expect(defaultSection6.error ==
                      script::ScriptEventMapLoadError::native_nonadvancing_mode3_prefix,
                  "default parser keeps the stock native mode3 stall explicit")
        && expect(freeMapResult.error ==
                      script::ScriptEventMapLoadError::native_nonadvancing_mode3_prefix,
                  "Free Map remains unable to opt into Story-only mode3 recovery")
        && expect(invalidStoryResult.error ==
                      script::ScriptEventMapLoadError::native_nonadvancing_mode3_prefix,
                  "Story compatibility recovery rejects mismatched section/control pairs");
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
    snapshot.queue.skipTarget11C = 99;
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
                      && snapshot.queue.skipTarget11C == -1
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

bool testReserveScriptActivationClearsSkipTargetOnly() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.skipTarget11C = 9;
    snapshot.queue.deferredStartIndex = 12;
    script::ScriptEventQueueRuntime queue{};
    queue.restoreState(snapshot.queue);
    const auto reserved = queue.reserveScript(4);
    const auto state = queue.copyState();
    return expect(static_cast<bool>(reserved)
                      && state.activeEventIndex == 4
                      && state.commandCursor == std::optional<std::int32_t>{0}
                      && state.skipTarget11C == -1,
                  "idle ReserveScript initializes command cursor and clears the skip target")
        && expect(state.deferredStartIndex == 12,
                  "ReserveScript activation does not clear unrelated deferred +0x118 state");
}

bool testReserveScriptActivationPreservesEarlierDeferredTypeOne() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    auto deferredType1 = script::ScriptEventDescriptorRaw{};
    deferredType1[1] = 1;
    deferredType1[6] = 0;
    auto immediateType0 = script::ScriptEventDescriptorRaw{};
    immediateType0[1] = 0;
    immediateType0[6] = 0;
    snapshot.descriptorTable.descriptors = {deferredType1, immediateType0};

    const auto initialized = script::initializeFreeMapScriptEvents(snapshot);
    if (!expect(static_cast<bool>(initialized),
                "type-1 followed by type-0 map events initializes")) {
        return false;
    }
    return expect(snapshot.queue.activeEventIndex == 1
                      && snapshot.queue.commandCursor == 0,
                  "the later type-0 event activates immediately")
        && expect(snapshot.queue.deferredStartIndex == 0,
                  "ReserveScript activation does not clear the earlier deferred type-1 +0x118 slot");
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

bool testEventDataInitConditionalType0ReservesWhenAppearing() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    auto type0 = script::ScriptEventDescriptorRaw{};
    type0[1] = 0;
    type0[6] = 0x7F;
    snapshot.descriptorTable.descriptors.push_back(type0);
    ScriptEventInitPredicateHost host({true});

    const auto initialized =
        script::initializeFreeMapScriptEvents(snapshot, &host);
    return expect(static_cast<bool>(initialized)
                      && initialized.immediateReservations == 1
                      && snapshot.queue.activeEventIndex == 0
                      && snapshot.queue.commandCursor == std::optional<std::int32_t>{0},
                  "conditional type-0 true follows the native immediate ReserveScript path")
        && expect(host.calls == std::vector<std::size_t>{0}
                      && host.eventTypes == std::vector<std::int8_t>{0}
                      && host.sawRawDescriptor,
                  "IsEventAppear receives the decoded descriptor with its original raw bytes");
}

bool testEventDataInitConditionalType1DefersWhenAppearing() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    auto type1 = script::ScriptEventDescriptorRaw{};
    type1[1] = 1;
    type1[6] = 0x01;
    snapshot.descriptorTable.descriptors.push_back(type1);
    ScriptEventInitPredicateHost host({true});

    const auto initialized =
        script::initializeFreeMapScriptEvents(snapshot, &host);
    return expect(static_cast<bool>(initialized)
                      && initialized.immediateReservations == 0
                      && initialized.deferredStartWrites == 1
                      && snapshot.queue.activeEventIndex == -1
                      && snapshot.queue.deferredStartIndex == 0,
                  "conditional type-1 true writes the single deferred-start slot")
        && expect(host.calls == std::vector<std::size_t>{0}
                      && host.eventTypes == std::vector<std::int8_t>{1},
                  "type-1 appearance uses the same injected native predicate");
}

bool testEventDataInitConditionType0ExpressionResolvesBaseVariableForImmediateReservation() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    auto type0 = script::ScriptEventDescriptorRaw{};
    type0[1] = 0;
    type0[6] = 1;
    type0[7] = 0; // ConditionCheck category 0.
    type0[8] = 1; // GetExpressionVariable type 1.
    type0[9] = 0; // GetBaseNum argument 0 = neutral base count.
    type0[10] = 0;
    type0[11] = 3; // greater-than.
    type0[12] = 0; // second operand is immediate.
    type0[14] = 0;
    snapshot.descriptorTable.descriptors.push_back(type0);

    script::ScriptExpressionVariableInputs expression{};
    expression.neutralBaseCount = 2;
    ScriptEventInitPredicateHost host({std::nullopt});
    const auto initialized = script::initializeFreeMapScriptEvents(
        snapshot, &host, std::nullopt, nullptr, nullptr, nullptr, &expression);

    return expect(static_cast<bool>(initialized)
                      && initialized.immediateReservations == 1
                      && snapshot.queue.activeEventIndex == 0,
                  "category 0 resolves native neutral-base count and reserves a passing type-0 event")
        && expect(host.calls.empty(),
                  "owned expression variable bypasses the injected IsEventAppear host");
}

bool testEventDataInitConditionType0ExpressionSupportsSecondGeneralLookupAndDeferredStart() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    auto type1 = script::ScriptEventDescriptorRaw{};
    type1[1] = 1;
    type1[6] = 1;
    type1[7] = 0;
    type1[8] = 3; // GetTeam
    type1[9] = 0;
    type1[10] = 2; // state 2
    type1[11] = 2; // less-than
    type1[12] = 1; // second variable lookup is enabled exactly by byte 1.
    type1[13] = 4; // GetGeneral
    type1[17] = 1; // argument 1
    snapshot.descriptorTable.descriptors.push_back(type1);

    script::ScriptExpressionVariableInputs expression{};
    expression.teamIndexByState[2] = 10;
    expression.generalIndexByState[1] = 20;
    ScriptEventInitPredicateHost host({std::nullopt});
    const auto initialized = script::initializeFreeMapScriptEvents(
        snapshot, &host, std::nullopt, nullptr, nullptr, nullptr, &expression);

    return expect(static_cast<bool>(initialized)
                      && initialized.deferredStartWrites == 1
                      && snapshot.queue.deferredStartIndex == 0,
                  "category-0 compares GetTeam and GetGeneral results before writing a type-1 deferred start")
        && expect(host.calls.empty(),
                  "the two known STATE_DATA expression sources are resolved without host fallback");
}

bool testEventDataInitConditionType0FalseIsFinalAndUnknownUsesHostFallback() {
    script::ScriptEventRuntimeSnapshot falseSnapshot{};
    auto falseEvent = script::ScriptEventDescriptorRaw{};
    falseEvent[1] = 0;
    falseEvent[6] = 1;
    falseEvent[7] = 0;
    falseEvent[8] = 0;
    falseEvent[9] = 0;
    falseEvent[10] = 1; // GetExpressionVariable type 0, argument 1: turn count.
    falseEvent[11] = 2; // signed less-than.
    falseEvent[17] = 4; // immediate signed BE32 value 4 at +14..+17.
    falseSnapshot.descriptorTable.descriptors.push_back(falseEvent);

    script::ScriptExpressionVariableInputs expression{};
    expression.turnCountA7F8 = 5;
    const auto directFalse = script::evaluateConditionCheckType0(
        falseEvent, &expression);
    if (!expect(directFalse == std::optional<bool>{false},
                "category-0 descriptor decodes turn count 5 < immediate BE32 4 as false")) {
        return false;
    }

    ScriptEventInitPredicateHost hostTrue({true});
    const auto falseResult = script::initializeFreeMapScriptEvents(
        falseSnapshot, &hostTrue, std::nullopt, nullptr, nullptr, nullptr, &expression);
    if (!expect(static_cast<bool>(falseResult),
                "false category-0 EventDataInit is a successful initialization")) {
        return false;
    }
    if (!expect(falseSnapshot.queue.activeEventIndex == -1,
                "native category-0 false suppresses the type-0 reservation")) {
        return false;
    }
    if (!expect(hostTrue.calls.empty(),
                "native category-0 false is final and cannot be overridden by host true")) {
        return false;
    }

    script::ScriptEventRuntimeSnapshot unknownSnapshot{};
    auto unknownEvent = falseEvent;
    unknownEvent[9] = 0;
    unknownEvent[10] = 0; // GetExpressionVariable type 0, argument 0: unowned alive-state count.
    unknownSnapshot.descriptorTable.descriptors.push_back(unknownEvent);
    ScriptEventInitPredicateHost hostFallback({true});
    const auto fallback = script::initializeFreeMapScriptEvents(
        unknownSnapshot, &hostFallback, std::nullopt, nullptr, nullptr, nullptr, &expression);
    return expect(static_cast<bool>(fallback)
                      && unknownSnapshot.queue.activeEventIndex == 0
                      && hostFallback.calls == std::vector<std::size_t>{0},
                  "an unowned valid category-0 source remains delegated to the injected predicate host");
}

bool testEventDataInitConditionType1UsesOwnedFlagsForType0Reservation() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.eventFlags.group0[0] = 1u << 11u;
    auto type0 = script::ScriptEventDescriptorRaw{};
    type0[1] = 0;
    type0[6] = 1;
    type0[7] = 1;
    type0[8] = 0;
    type0[9] = 11;
    type0[10] = 0x80; // group 0, expected set.
    snapshot.descriptorTable.descriptors.push_back(type0);
    ScriptEventInitPredicateHost host({std::nullopt});

    const auto initialized =
        script::initializeFreeMapScriptEvents(snapshot, &host);
    return expect(static_cast<bool>(initialized)
                      && initialized.immediateReservations == 1
                      && snapshot.queue.activeEventIndex == 0,
                  "ConditionCheck category 1 reads Script group-0 bit 11 and reserves type 0")
        && expect(host.calls.empty(),
                  "native EventFlag condition does not require or call the appearance host");
}

bool testEventDataInitConditionType1UsesOwnedFlagsForType1DeferredSlot() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    auto type1 = script::ScriptEventDescriptorRaw{};
    type1[1] = 1;
    type1[6] = 1;
    type1[7] = 1;
    type1[8] = 0;
    type1[9] = 11;
    type1[10] = 0; // group 0, expected clear; default state is clear.
    snapshot.descriptorTable.descriptors.push_back(type1);
    ScriptEventInitPredicateHost host({std::nullopt});

    const auto initialized =
        script::initializeFreeMapScriptEvents(snapshot, &host);
    return expect(static_cast<bool>(initialized)
                      && initialized.deferredStartWrites == 1
                      && snapshot.queue.deferredStartIndex == 0
                      && snapshot.queue.activeEventIndex == -1,
                  "ConditionCheck category 1 compares a clear group-0 bit and writes type-1 deferred start")
        && expect(host.calls.empty(),
                  "type-1 native EventFlag condition bypasses the external predicate host");
}

bool testEventDataInitConditionType1UsesAllFlagGroupsAndNativeInvalidAddresses() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.eventFlags.group0[7] = 0x80000000u; // bit 255
    snapshot.eventFlags.group1[0] = 0x80000000u; // bit 31
    snapshot.eventFlags.group2[15] = 0x80000000u; // bit 511
    const auto originalFlags = snapshot.eventFlags;

    auto makeType0 = [](std::uint16_t bitIndex, std::uint8_t groupAndExpected) {
        auto descriptor = script::ScriptEventDescriptorRaw{};
        descriptor[1] = 0;
        descriptor[6] = 1;
        descriptor[7] = 1;
        descriptor[8] = static_cast<std::uint8_t>(bitIndex >> 8u);
        descriptor[9] = static_cast<std::uint8_t>(bitIndex & 0xFFu);
        descriptor[10] = groupAndExpected;
        return descriptor;
    };

    // Three valid group boundaries and three native zero-return cases:
    // invalid group 3, group-0 bit 256, and signed bit index -1.
    snapshot.descriptorTable.descriptors = {
        makeType0(255, 0x80),  // group 0, expected set
        makeType0(31, 0x81),   // group 1, expected set
        makeType0(511, 0x82),  // group 2, expected set
        makeType0(0, 0x03),    // invalid group 3, expected clear
        makeType0(256, 0x00),  // invalid group-0 bit, expected clear
        makeType0(0xFFFF, 0x80) // signed bit -1, expected set -> false
    };
    ScriptEventInitPredicateHost host(
        std::vector<std::optional<bool>>(6, std::nullopt));

    const auto initialized =
        script::initializeFreeMapScriptEvents(snapshot, &host);
    return expect(static_cast<bool>(initialized)
                      && initialized.processedDescriptorCount == 6
                      && initialized.immediateReservations == 5
                      && snapshot.queue.activeEventIndex == 0,
                  "ConditionCheck category 1 reads all three groups at their upper valid boundaries and applies native invalid-address zero")
        && expect(snapshot.queue.pendingEventIndices[0] == 1
                      && snapshot.queue.pendingEventIndices[1] == 2
                      && snapshot.queue.pendingEventIndices[2] == 3
                      && snapshot.queue.pendingEventIndices[3] == 4
                      && snapshot.queue.pendingEventIndices[4] == -1,
                  "only the negative-index/expected-set descriptor is suppressed")
        && expect(host.calls.empty(),
                  "category-1 flag evaluation never delegates to the injected predicate host")
        && expect(snapshot.eventFlags.group0 == originalFlags.group0
                      && snapshot.eventFlags.group1 == originalFlags.group1
                      && snapshot.eventFlags.group2 == originalFlags.group2,
                  "all category-1 EventFlag checks are read-only across all 25 Script words");
}

bool testEventDataInitConditionType3UsesBaseAndStateOwnerRecords() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    script::ScriptEventBasePredicateInputs bases{};
    script::ScriptEventMainHeadBaseIndices heads{};

    // Empty base 6 retains raw owner 2; subtype 0 must compare it without
    // an occupied-base gate. Base 8 is empty; base 9 is occupied.
    bases.ownerStateIndices[6] = 2;
    bases.baseTypeIndices[6] = -1;
    bases.baseTypeIndices[8] = -1;
    bases.baseTypeIndices[9] = 3;
    heads[1] = 7;

    auto makeDescriptor = [](std::uint8_t eventType,
                             std::uint8_t baseIndex,
                             std::uint8_t subtype,
                             std::uint8_t ownerOrState) {
        auto descriptor = script::ScriptEventDescriptorRaw{};
        descriptor[1] = eventType;
        descriptor[6] = 1;
        descriptor[7] = 3; // ConditionCheck category.
        descriptor[8] = baseIndex;
        descriptor[9] = subtype; // Category-3 subtype selector.
        descriptor[10] = ownerOrState;
        return descriptor;
    };
    snapshot.descriptorTable.descriptors = {
        makeDescriptor(0, 6, 0, 3),   // raw owner 2 == 3-1 -> immediate.
        makeDescriptor(1, 7, 1, 1),   // StateData[1].head == 7 -> deferred.
        makeDescriptor(0, 8, 2, 1),   // baseType -1 -> empty -> immediate.
        makeDescriptor(0, 9, 2, 1),   // baseType 3 -> nonempty -> false.
        makeDescriptor(0, 255, 0xFF, 0), // unknown subtype -> native true.
        makeDescriptor(0, 100, 0, 1)  // outside BASE_DATA[100] -> host.
    };

    ScriptEventInitPredicateHost host({
        std::nullopt, std::nullopt, std::nullopt,
        std::nullopt, std::nullopt, true
    });
    const auto initialized = script::initializeFreeMapScriptEvents(
        snapshot, &host, std::nullopt, &heads, &bases);

    return expect(static_cast<bool>(initialized)
                      && initialized.processedDescriptorCount == 6
                      && initialized.immediateReservations == 4
                      && initialized.deferredStartWrites == 1
                      && snapshot.queue.activeEventIndex == 0
                      && snapshot.queue.pendingEventIndices[0] == 2
                      && snapshot.queue.pendingEventIndices[1] == 4
                      && snapshot.queue.pendingEventIndices[2] == 5
                      && snapshot.queue.pendingEventIndices[3] == -1
                      && snapshot.queue.deferredStartIndex == 1,
                  "EventDataInit applies category-3 subtype 0/1/2, preserves native default true, and schedules type-0/type-1 correctly")
        && expect(host.calls == std::vector<std::size_t>{5},
                  "only the BASE_DATA index outside 0..99 delegates to the injected predicate host");
}

bool testEventDataInitConditionType4UsesInitialStateDataForBothEventTypes() {
    script::ScriptEventRuntimeSnapshot snapshot{};

    script::ScriptEventMainHeadBaseIndices headBases{};
    headBases[0] = -1;
    headBases[1] = 7;
    headBases[2] = -1;
    headBases[3] = 12;

    auto makeDescriptor = [](std::uint8_t eventType,
                             std::uint8_t stateIndex,
                             std::uint8_t expected) {
        auto descriptor = script::ScriptEventDescriptorRaw{};
        descriptor[1] = eventType;
        descriptor[6] = 1;
        descriptor[7] = 4;
        descriptor[8] = stateIndex;
        descriptor[9] = expected;
        return descriptor;
    };
    snapshot.descriptorTable.descriptors = {
        makeDescriptor(0, 0, 0), // no head, expect absent -> immediate.
        makeDescriptor(1, 1, 1), // head present, expect present -> deferred.
        makeDescriptor(0, 2, 1), // no head, expect present -> suppressed.
        makeDescriptor(0, 1, 2), // non-boolean expected byte -> native false.
        makeDescriptor(0, 4, 0)  // outside STATE_DATA extent -> injected host.
    };
    ScriptEventInitPredicateHost host({
        std::nullopt, std::nullopt, std::nullopt, std::nullopt, true
    });

    const auto initialized = script::initializeFreeMapScriptEvents(
        snapshot, &host, std::nullopt, &headBases);
    return expect(static_cast<bool>(initialized)
                      && initialized.processedDescriptorCount == 5
                      && initialized.immediateReservations == 2
                      && initialized.deferredStartWrites == 1
                      && snapshot.queue.activeEventIndex == 0
                      && snapshot.queue.pendingEventIndices[0] == 4
                      && snapshot.queue.pendingEventIndices[1] == -1
                      && snapshot.queue.deferredStartIndex == 1,
                  "category 4 drives type-0 immediate and type-1 deferred scheduling from the initial four STATE_DATA records")
        && expect(host.calls == std::vector<std::size_t>{4},
                  "only an out-of-range STATE_DATA index is delegated to the injected predicate host");
}

bool testEventDataInitConditionType5UsesEntryMaskForImmediateAndDeferredEvents() {
    script::ScriptEventRuntimeSnapshot snapshot{};

    auto type0 = script::ScriptEventDescriptorRaw{};
    type0[1] = 0;
    type0[6] = 1;
    type0[7] = 5;
    type0[8] = 31;
    type0[9] = 1; // Game +0xA7EC bit 31 is set.

    auto type1 = script::ScriptEventDescriptorRaw{};
    type1[1] = 1;
    type1[6] = 1;
    type1[7] = 5;
    type1[8] = 0;
    type1[9] = 0; // Game +0xA7EC bit 0 is clear.

    auto hostFallback = script::ScriptEventDescriptorRaw{};
    hostFallback[1] = 0;
    hostFallback[6] = 1;
    hostFallback[7] = 5;
    hostFallback[8] = 32; // Outside the proven 32-bit mask range.
    hostFallback[9] = 1;
    snapshot.descriptorTable.descriptors = {
        type0, type1, hostFallback
    };

    ScriptEventInitPredicateHost host({std::nullopt, std::nullopt, true});
    const std::uint32_t entryMask = std::uint32_t{1} << 31u;
    const auto initialized =
        script::initializeFreeMapScriptEvents(snapshot, &host, entryMask);

    return expect(static_cast<bool>(initialized)
                      && initialized.immediateReservations == 2
                      && initialized.deferredStartWrites == 1
                      && snapshot.queue.activeEventIndex == 0
                      && snapshot.queue.pendingEventIndices[0] == 2
                      && snapshot.queue.deferredStartIndex == 1,
                  "category 5 uses Game entry bits for type-0/type-1 scheduling and delegates an out-of-range bit")
        && expect(host.calls == std::vector<std::size_t>{2},
                  "only the unproven bit-index path is delegated to the injected predicate host");
}

bool testEventDataInitConditionType2UsesOwnedInventoryForImmediateAndDeferredEvents() {
    script::ScriptEventRuntimeSnapshot snapshot{};

    auto type0 = script::ScriptEventDescriptorRaw{};
    type0[1] = 0;
    type0[6] = 1;
    type0[7] = 2;
    type0[8] = 0;
    type0[9] = 42;
    type0[10] = 1; // Two copies in state 0: 2 > 1.

    auto type1 = script::ScriptEventDescriptorRaw{};
    type1[1] = 1;
    type1[6] = 1;
    type1[7] = 2;
    type1[8] = 0xFF; // Signed STATE_DATA selector -1 aggregates all four rows.
    type1[9] = 7;
    type1[10] = 2; // Three copies globally: 3 > 2.

    snapshot.descriptorTable.descriptors = {type0, type1};
    game::StateDataItemInventorySnapshot inventories{{
        {{42, 42, 7, -1, -1}},
        {{7, 7, -1, -1, -1}},
        {{-1, -1, -1, -1, -1}},
        {{-1, -1, -1, -1, -1}}
    }};
    ScriptEventInitPredicateHost host({std::nullopt, std::nullopt});

    const auto initialized = script::initializeFreeMapScriptEvents(
        snapshot, &host, std::nullopt, nullptr, nullptr, &inventories);
    return expect(static_cast<bool>(initialized)
                      && initialized.immediateReservations == 1
                      && initialized.deferredStartWrites == 1
                      && snapshot.queue.activeEventIndex == 0
                      && snapshot.queue.deferredStartIndex == 1,
                  "category 2 uses exact local/global item counts for immediate and deferred scheduling")
        && expect(host.calls.empty(),
                  "owned category-2 inventory bypasses the injected IsEventAppear host");
}

bool testEventDataInitConditionType2FalseDoesNotCallHostOrReserve() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    auto type0 = script::ScriptEventDescriptorRaw{};
    type0[1] = 0;
    type0[6] = 1;
    type0[7] = 2;
    type0[8] = 1;
    type0[9] = 42;
    type0[10] = 2; // State 1 has one 42: 1 is not greater than 2.
    snapshot.descriptorTable.descriptors.push_back(type0);

    game::StateDataItemInventorySnapshot inventories{{
        {{42, -1, -1, -1, -1}},
        {{42, -1, -1, -1, -1}},
        {{-1, -1, -1, -1, -1}},
        {{-1, -1, -1, -1, -1}}
    }};
    ScriptEventInitPredicateHost host({true});

    const auto initialized = script::initializeFreeMapScriptEvents(
        snapshot, &host, std::nullopt, nullptr, nullptr, &inventories);
    return expect(static_cast<bool>(initialized)
                      && initialized.processedDescriptorCount == 1
                      && initialized.immediateReservations == 0
                      && snapshot.queue.activeEventIndex == -1,
                  "native strict greater-than false result suppresses the type-0 event")
        && expect(host.calls.empty(),
                  "native false is final and is not overridden by host true");
}

bool testEventDataInitConditionType2UnavailableInventoryUsesHostFallback() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    auto type0 = script::ScriptEventDescriptorRaw{};
    type0[1] = 0;
    type0[6] = 1;
    type0[7] = 2;
    type0[8] = 4; // Not a valid STATE_DATA row.
    type0[9] = 42;
    type0[10] = 0;
    snapshot.descriptorTable.descriptors.push_back(type0);

    game::StateDataItemInventorySnapshot inventories{};
    ScriptEventInitPredicateHost host({true});
    const auto initialized = script::initializeFreeMapScriptEvents(
        snapshot, &host, std::nullopt, nullptr, nullptr, &inventories);
    if (!expect(static_cast<bool>(initialized)
                    && initialized.immediateReservations == 1
                    && snapshot.queue.activeEventIndex == 0
                    && host.calls == std::vector<std::size_t>{0},
                "invalid state row stays unavailable and delegates to the injected predicate host")) {
        return false;
    }

    script::ScriptEventRuntimeSnapshot missingSnapshot{};
    missingSnapshot.descriptorTable.descriptors.push_back(type0);
    ScriptEventInitPredicateHost missingHost({true});
    const auto fallback = script::initializeFreeMapScriptEvents(
        missingSnapshot, &missingHost);
    return expect(static_cast<bool>(fallback)
                      && fallback.immediateReservations == 1
                      && missingSnapshot.queue.activeEventIndex == 0,
                  "without a complete raw inventory snapshot the appearance decision uses the injected host");
}

bool testEventDataInitConditionType1FalseSuppressesCandidate() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    auto type0 = script::ScriptEventDescriptorRaw{};
    type0[1] = 0;
    type0[6] = 1;
    type0[7] = 1;
    type0[8] = 0;
    type0[9] = 11;
    type0[10] = 0x80; // Expected set, actual group-0 bit is clear.
    snapshot.descriptorTable.descriptors.push_back(type0);
    ScriptEventInitPredicateHost host({std::nullopt});

    const auto initialized =
        script::initializeFreeMapScriptEvents(snapshot, &host);
    return expect(static_cast<bool>(initialized)
                      && initialized.processedDescriptorCount == 1
                      && initialized.immediateReservations == 0
                      && snapshot.queue.activeEventIndex == -1,
                  "a false native EventFlag condition suppresses immediate type-0 reservation")
        && expect(host.calls.empty(),
                  "a native false result is not misreported as an unknown host predicate");
}

bool testEventDataInitUsesKnownType6SlotForConditionalType0() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.scriptSubstitutionSlots[4] = -42;
    auto descriptor = script::ScriptEventDescriptorRaw{};
    descriptor[1] = 0;
    descriptor[6] = 1;
    descriptor[7] = 0;
    descriptor[8] = 6;
    descriptor[9] = 0;
    descriptor[10] = 4;
    descriptor[11] = 0; // equality.
    descriptor[12] = 0; // immediate second operand.
    descriptor[14] = 0xFF;
    descriptor[15] = 0xFF;
    descriptor[16] = 0xFF;
    descriptor[17] = 0xD6; // -42.
    snapshot.descriptorTable.descriptors.push_back(descriptor);
    ScriptEventInitPredicateHost host({std::nullopt});

    const auto initialized =
        script::initializeFreeMapScriptEvents(snapshot, &host);
    return expect(static_cast<bool>(initialized)
                      && initialized.immediateReservations == 1
                      && snapshot.queue.activeEventIndex == 0,
                  "Free Map EventDataInit resolves type-6 slot 4 and reserves the matching type-0 event")
        && expect(host.calls.empty(),
                  "known Script +0x78 value is authoritative and bypasses the external appearance host");
}

bool testEventDataInitKeepsUnknownType6SlotOnHostFallback() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    auto descriptor = script::ScriptEventDescriptorRaw{};
    descriptor[1] = 0;
    descriptor[6] = 1;
    descriptor[7] = 0;
    descriptor[8] = 6;
    descriptor[9] = 0;
    descriptor[10] = 4; // untouched Script slot.
    descriptor[11] = 0;
    descriptor[12] = 0;
    descriptor[17] = 42;
    snapshot.descriptorTable.descriptors.push_back(descriptor);
    ScriptEventInitPredicateHost host({true});

    const auto initialized =
        script::initializeFreeMapScriptEvents(snapshot, &host);
    return expect(static_cast<bool>(initialized)
                      && initialized.immediateReservations == 1
                      && snapshot.queue.activeEventIndex == 0,
                  "unknown Script +0x78 slot can still be resolved by the injected native predicate host")
        && expect(host.calls == std::vector<std::size_t>{0},
                  "unknown type-6 state invokes the appearance host exactly once");
}

bool testEventDataInitConditionalFalseSkipsBothEventTypes() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    auto type0 = script::ScriptEventDescriptorRaw{};
    type0[1] = 0;
    type0[6] = 1;
    auto type1 = script::ScriptEventDescriptorRaw{};
    type1[1] = 1;
    type1[6] = 2;
    snapshot.descriptorTable.descriptors = {type0, type1};
    ScriptEventInitPredicateHost host({false, false});

    const auto initialized =
        script::initializeFreeMapScriptEvents(snapshot, &host);
    return expect(static_cast<bool>(initialized)
                      && initialized.processedDescriptorCount == 2
                      && initialized.immediateReservations == 0
                      && initialized.deferredStartWrites == 0,
                  "false appearance results successfully suppress both type-0 and type-1 records")
        && expect(snapshot.queue.activeEventIndex == -1
                      && snapshot.queue.deferredStartIndex == -1
                      && host.calls == std::vector<std::size_t>({0, 1}),
                  "suppressed records do not reserve or overwrite the deferred slot");
}

bool testEventDataInitUnknownAppearanceIsFailureAtomic() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 9;
    snapshot.queue.commandCursor = 23;
    snapshot.queue.deferredStartIndex = 77;
    snapshot.queue.pendingEventIndices[3] = 88;
    auto unconditionalType0 = script::ScriptEventDescriptorRaw{};
    unconditionalType0[1] = 0;
    unconditionalType0[6] = 0;
    auto unknownType1 = script::ScriptEventDescriptorRaw{};
    unknownType1[1] = 1;
    unknownType1[6] = 1;
    auto laterType3 = script::ScriptEventDescriptorRaw{};
    laterType3[1] = 3;
    laterType3[18] = 0x55;
    snapshot.descriptorTable.descriptors = {
        unconditionalType0, unknownType1, laterType3
    };
    const auto original = snapshot;
    ScriptEventInitPredicateHost host({std::nullopt});

    const auto initialized =
        script::initializeFreeMapScriptEvents(snapshot, &host);
    return expect(initialized.error ==
                      script::ScriptEventMapInitError::unknown_appearance_result,
                  "an unknown IsEventAppear result is distinct from a missing host")
        && expect(snapshot.queue.activeEventIndex == original.queue.activeEventIndex
                      && snapshot.queue.commandCursor == original.queue.commandCursor
                      && snapshot.queue.deferredStartIndex == original.queue.deferredStartIndex
                      && snapshot.queue.pendingEventIndices ==
                          original.queue.pendingEventIndices
                      && snapshot.descriptorTable.descriptors ==
                          original.descriptorTable.descriptors,
                  "unknown appearance discards all candidate queue and descriptor mutations");
}

bool testEventDataInitConditionalQueueFullUsesNativeFallbackAndRemainsAtomicForUnknowns() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 99;
    snapshot.queue.commandCursor = 123;
    for (std::size_t index = 0; index < 18; ++index) {
        auto type0 = script::ScriptEventDescriptorRaw{};
        type0[1] = 0;
        type0[6] = 1;
        snapshot.descriptorTable.descriptors.push_back(type0);
    }
    ScriptEventInitPredicateHost host(
        std::vector<std::optional<bool>>(18, std::optional<bool>{true}));

    const auto initialized =
        script::initializeFreeMapScriptEvents(snapshot, &host);
    return expect(static_cast<bool>(initialized)
                      && initialized.queueFullFallbacks == 1,
                  "the eighteenth immediate reservation uses native direct activation after ScriptStackClear")
        && expect(snapshot.queue.activeEventIndex == 17
                      && snapshot.queue.commandCursor == std::optional<std::int32_t>{0}
                      && snapshot.queue.operationState == -1
                      && snapshot.queue.skipTarget11C == -1
                      && snapshot.queue.pendingEventIndices[0] == 1
                      && snapshot.queue.pendingEventIndices.back() == 16
                      && host.calls.size() == 18,
                  "the fallback replaces event 0 after the first sixteen queue slots fill, preserving events 1 through 16");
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

bool testEventDataInitUsesNativeFallbackWhenQueueFillsDuringMapLoad() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    for (std::size_t index = 0; index < 18; ++index) {
        auto type0 = script::ScriptEventDescriptorRaw{};
        type0[1] = 0;
        type0[6] = 0;
        snapshot.descriptorTable.descriptors.push_back(type0);
    }

    const auto initialized = script::initializeFreeMapScriptEvents(snapshot);
    return expect(static_cast<bool>(initialized)
                      && initialized.queueFullFallbacks == 1
                      && initialized.immediateReservations == 18,
                  "map EventDataInit completes after the eighteenth reservation uses the full-queue fallback")
        && expect(snapshot.queue.activeEventIndex == 17
                      && snapshot.queue.commandCursor == std::optional<std::int32_t>{0}
                      && snapshot.queue.pendingEventIndices[0] == 1
                      && snapshot.queue.pendingEventIndices.back() == 16,
                  "direct activation of event 17 retains events 1 through 16 in the native pending queue");
}

bool testEventDataInitQueueFallbackWritesTutorialB44ForNativeModeTwo() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    for (std::size_t index = 0; index < 18; ++index) {
        auto type0 = script::ScriptEventDescriptorRaw{};
        type0[1] = 0;
        type0[6] = 0;
        snapshot.descriptorTable.descriptors.push_back(type0);
    }

    const auto initialized = script::initializeFreeMapScriptEvents(
        snapshot, nullptr, std::nullopt, nullptr, nullptr, nullptr, nullptr, 2);
    return expect(static_cast<bool>(initialized)
                    && initialized.queueFullFallbacks == 1
                    && snapshot.queue.activeEventIndex == 17
                    && snapshot.queue.tutorialEventIndexB44 == 17,
                "mode-2 EventDataInit uses direct activation and preserves the native +0xB44 event index")
        && expect(snapshot.queue.pendingEventIndices.front() == 1
                    && snapshot.queue.pendingEventIndices.back() == 16,
                "the Tutorial EventDataInit fallback preserves the sixteen queued event indices");
}

bool testReserveScriptTutorialQueueFullSidePathMatchesNativeMessageTable() {
    const auto makeFullQueue = []() {
        script::ScriptEventQueueRuntime queue{};
        script::ScriptEventQueueSnapshot state{};
        state.activeEventIndex = 99;
        for (std::size_t slot = 0; slot < state.pendingEventIndices.size(); ++slot) {
            state.pendingEventIndices[slot] = static_cast<std::int32_t>(100u + slot);
        }
        queue.restoreState(state);
        return queue;
    };

    auto message4 = makeFullQueue();
    const auto event0 = message4.reserveScript(0, 2);
    const auto state0 = message4.copyState();
    if (!expect(event0.queueFullFallbackUsed
                    && event0.tutorialMessageNo == 4
                    && state0.tutorialEventIndexB44 == 0,
                "Tutorial ReserveScript event 0 stores +0xB44 and sets WarInfo message 4")) {
        return false;
    }

    auto message12 = makeFullQueue();
    const auto event1 = message12.reserveScript(1, 2);
    if (!expect(event1.tutorialMessageNo == 12
                    && message12.copyState().tutorialEventIndexB44 == 1,
                "Tutorial event 1 maps to WarInfo message 12")) {
        return false;
    }

    auto message16 = makeFullQueue();
    const auto event3 = message16.reserveScript(3, 2);
    if (!expect(event3.tutorialMessageNo == 16
                    && message16.copyState().tutorialEventIndexB44 == 3,
                "Tutorial event 3 maps to WarInfo message 16")) {
        return false;
    }

    auto message8 = makeFullQueue();
    const auto event5 = message8.reserveScript(5, 2);
    if (!expect(event5.tutorialMessageNo == 8
                    && message8.copyState().tutorialEventIndexB44 == 5,
                "Tutorial event 5 maps to WarInfo message 8")) {
        return false;
    }

    const std::array<std::int32_t, 5> excluded{{2, 7, 8, 9, 10}};
    for (const std::int32_t index : excluded) {
        auto queue = makeFullQueue();
        auto seeded = queue.copyState();
        seeded.tutorialEventIndexB44 = 77;
        queue.restoreState(seeded);
        const auto result = queue.reserveScript(index, 2);
        const auto after = queue.copyState();
        if (!expect(result.queueFullFallbackUsed
                        && !result.tutorialMessageNo.has_value()
                        && after.tutorialEventIndexB44 == 77,
                    "Tutorial event indices 2/7/8/9/10 bypass the +0xB44/WarInfo branch")) {
            return false;
        }
    }

    auto otherMode = makeFullQueue();
    const auto nonTutorial = otherMode.reserveScript(0, 0);
    return expect(!nonTutorial.tutorialMessageNo.has_value()
                    && !otherMode.copyState().tutorialEventIndexB44.has_value(),
                "the Tutorial side path is gated strictly by Game +0xA7E4 == 2")
        && expect(state0.activeEventIndex == 0
                    && state0.commandCursor == std::optional<std::int32_t>{0}
                    && state0.pendingEventIndices.front() == 100
                    && state0.pendingEventIndices.back() == 115,
                "Tutorial notification does not alter the generic direct-activation queue semantics");
}

class RecordingTutorialMessageHost final
    : public script::ScriptTutorialMessageHost {
public:
    void setTutorialMessageNo(std::int32_t messageNo) const override {
        messageNumbers.push_back(messageNo);
        if (queue != nullptr) {
            activeIndexAtCallback = queue->state().activeEventIndex;
        }
    }

    script::ScriptEventQueueRuntime* queue{};
    mutable std::vector<std::int32_t> messageNumbers{};
    mutable std::optional<std::int32_t> activeIndexAtCallback{};
};

bool testReserveScriptTutorialMessageCallbackRunsBeforeDirectActivation() {
    script::ScriptEventQueueRuntime queue{};
    script::ScriptEventQueueSnapshot snapshot{};
    snapshot.activeEventIndex = 99;
    snapshot.pendingEventIndices.fill(100);
    queue.restoreState(snapshot);
    RecordingTutorialMessageHost host;
    host.queue = &queue;

    const auto reserved = queue.reserveScript(3, 2, &host);
    return expect(reserved.status ==
                      script::ScriptEventQueueStatus::activated_queue_full_fallback
                    && reserved.tutorialMessageNo == 16,
                  "Tutorial queue overflow returns the native message number for event 3")
        && expect(host.messageNumbers == std::vector<std::int32_t>{16}
                    && host.activeIndexAtCallback == 99,
                  "WarInfo::setTutorialMessageNo is invoked before ReserveScript replaces the active script")
        && expect(queue.state().activeEventIndex == 3
                    && queue.state().pendingEventIndices.front() == 100
                    && queue.state().pendingEventIndices.back() == 100,
                  "Tutorial callback preserves the queue-full direct-activation result");
}

class RecordingScriptCommandHost final : public script::ScriptCommandExecutionHost {
public:
    std::optional<std::int32_t> handlerResult{0};
    std::optional<std::int32_t> cursorBeforeReturn{};
    std::optional<std::int32_t> operationBeforeReturn{};
    std::vector<std::uint8_t> lastCommandBytes{};
    std::size_t calls{0};

    [[nodiscard]] std::optional<std::int32_t> executeCommand(
        std::int32_t eventIndex,
        std::int32_t commandIndex,
        std::uint8_t opcode,
        const std::vector<std::uint8_t>& nativeCommandBytes,
        script::ScriptEventRuntimeSnapshot& snapshot) override {
        ++calls;
        lastEventIndex = eventIndex;
        lastCommandIndex = commandIndex;
        lastOpcode = opcode;
        lastCommandBytes = nativeCommandBytes;
        if (cursorBeforeReturn.has_value()) {
            snapshot.queue.commandCursor = cursorBeforeReturn;
        }
        if (operationBeforeReturn.has_value()) {
            snapshot.queue.operationState = *operationBeforeReturn;
        }
        return handlerResult;
    }

    std::int32_t lastEventIndex{-1};
    std::int32_t lastCommandIndex{-1};
    std::uint8_t lastOpcode{0};
};

script::ScriptEventNestedCommandRaw makeNestedCommand(
    std::uint8_t opcode,
    std::vector<std::uint8_t> payload = {}) {
    script::ScriptEventNestedCommandRaw command{};
    command.markerByte = opcode;
    command.signedPayloadLength = static_cast<std::int8_t>(payload.size());
    command.payloadBytes = std::move(payload);
    command.rawWireBytes.push_back(opcode);
    command.rawWireBytes.push_back(static_cast<std::uint8_t>(command.payloadBytes.size()));
    command.rawWireBytes.insert(command.rawWireBytes.end(),
                                command.payloadBytes.begin(),
                                command.payloadBytes.end());
    return command;
}

script::ScriptEventRuntimeSnapshot makeActiveScript(
    std::vector<script::ScriptEventNestedCommandRaw> commands) {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;
    snapshot.nestedCommandsByEvent.push_back(std::move(commands));
    return snapshot;
}


class RecordingScriptSkipHost final : public script::ScriptSkipExecutionHost {
public:
    std::vector<std::string> calls{};
    float restoredX{0.0f};
    float restoredY{0.0f};
    bool mutateOtherState{true};

    void restoreMapViewPosition(float x, float y) override {
        calls.push_back("restore-map-view");
        restoredX = x;
        restoredY = y;
    }

    void scriptInit(script::ScriptEventRuntimeSnapshot& snapshot) override {
        calls.push_back("script-init");
        if (mutateOtherState) {
            snapshot.queue.waitRemainder114.reset();
        }
    }
};

bool testScriptSkipUsesExactTargetAndNativeCallOrder() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 3;
    snapshot.queue.operationState = 18;
    snapshot.queue.skipTarget11C = 7;
    snapshot.skipMapViewX754 = 125.5f;
    snapshot.skipMapViewY758 = -32.25f;
    snapshot.queue.waitRemainder114 = 9;
    RecordingScriptSkipHost host{};

    const auto result = script::executeScriptSkip(snapshot, host);
    return expect(static_cast<bool>(result)
                      && result.status == script::ScriptSkipStatus::skipped
                      && result.targetCommandIndex == 7,
                  "Script::skip uses the configured BE16 target as the exact command index")
        && expect(snapshot.queue.commandCursor == 7
                      && snapshot.queue.operationState == -1
                      && snapshot.queue.skipTarget11C == -1
                      && !snapshot.queue.waitRemainder114.has_value(),
                  "skip selects the cursor, clears operation/target, then applies ScriptInit")
        && expect(host.calls == std::vector<std::string>({
                      "restore-map-view", "script-init"})
                      && host.restoredX == 125.5f
                      && host.restoredY == -32.25f,
                  "map-view restoration precedes ScriptInit and uses the saved float32 coordinates");
}

bool testScriptSkipPreservesNegativeTargetsOtherThanMinusOne() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.skipTarget11C = -2;
    snapshot.skipMapViewX754 = 1.0f;
    snapshot.skipMapViewY758 = 2.0f;
    RecordingScriptSkipHost host{};

    const auto result = script::executeScriptSkip(snapshot, host);
    return expect(result.status == script::ScriptSkipStatus::skipped
                      && result.targetCommandIndex == -2
                      && snapshot.queue.commandCursor == -2
                      && snapshot.queue.skipTarget11C == -1,
                  "the native signed target is used unchanged; only -1 is the no-target sentinel")
        && expect(host.calls.size() == 2,
                  "negative non-sentinel skip target still performs the native restore sequence");
}

bool testScriptSkipWithoutTargetIsANoop() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 11;
    snapshot.queue.operationState = 28;
    snapshot.queue.skipTarget11C = -1;
    snapshot.skipMapViewX754 = 4.0f;
    snapshot.skipMapViewY758 = 5.0f;
    const auto before = snapshot;
    RecordingScriptSkipHost host{};

    const auto result = script::executeScriptSkip(snapshot, host);
    return expect(result.status == script::ScriptSkipStatus::no_skip_target
                      && result.targetCommandIndex == std::nullopt
                      && snapshot.queue.commandCursor == before.queue.commandCursor
                      && snapshot.queue.operationState == before.queue.operationState,
                  "no skip target leaves all Script state unchanged")
        && expect(host.calls.empty(),
                  "Script::skip does not restore map view or run ScriptInit without a target");
}

bool testScriptSkipRequiresBothSavedMapViewCoordinatesAtomically() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 4;
    snapshot.queue.operationState = 24;
    snapshot.queue.skipTarget11C = 16;
    snapshot.skipMapViewX754 = 8.0f;
    RecordingScriptSkipHost host{};
    const auto before = snapshot;

    const auto result = script::executeScriptSkip(snapshot, host);
    return expect(result.status ==
                      script::ScriptSkipStatus::map_view_position_unavailable,
                  "the map-view restore requires both native saved coordinates")
        && expect(snapshot.queue.commandCursor == before.queue.commandCursor
                      && snapshot.queue.operationState == before.queue.operationState
                      && snapshot.queue.skipTarget11C == before.queue.skipTarget11C,
                  "missing map-view input fails without partial Script mutation")
        && expect(host.calls.empty(),
                  "missing coordinates do not invoke either native skip side effect");
}

bool testScriptFuncIdleEarlyGatesAndContinuationEnd() {
    script::ScriptEventRuntimeSnapshot idle{};
    const auto idleResult = script::runScriptFuncStep(idle);
    auto blocked = makeActiveScript({makeNestedCommand(31)});
    blocked.queue.operationState = 18;
    blocked.queue.scriptFuncContinuationGateB48 = 0;
    const auto blockedResult = script::runScriptFuncStep(blocked);

    auto ending = makeActiveScript({makeNestedCommand(31)});
    ending.queue.pendingEventIndices[0] = 7;
    ending.queue.scriptFuncContinuationGateB48 = 0;
    const auto endResult = script::runScriptFuncStep(ending);
    return expect(idleResult.status == script::ScriptFuncStepStatus::idle_no_active_event,
                  "ScriptFunc returns immediately with no active event")
        && expect(blockedResult.status ==
                      script::ScriptFuncStepStatus::blocked_by_operation_state
                      && blocked.queue.activeEventIndex == 0,
                  "operation states 18/24/36/0 gate before the continuation-byte end path")
        && expect(endResult.status == script::ScriptFuncStepStatus::active_script_ended
                      && endResult.endResult.has_value()
                      && endResult.endResult->endEventSceneRequested
                      && ending.queue.activeEventIndex == 7
                      && ending.queue.commandCursor == std::optional<std::int32_t>{0}
                      && ending.queue.pendingEventIndices[0] == -1,
                  "B48=0 invokes ScriptFuncEnd and promotes the first queued event");
}

bool testScriptFuncWaitState28ConsumesOnlyItsNativeWaitRemainder() {
    auto snapshot = makeActiveScript({makeNestedCommand(31)});
    snapshot.queue.operationState = 28;
    snapshot.queue.waitRemainder114 = 2;
    const auto first = script::runScriptFuncStep(snapshot);
    const auto remainderAfterFirst = snapshot.queue.waitRemainder114;
    const auto stateAfterFirst = snapshot.queue.operationState;
    const auto second = script::runScriptFuncStep(snapshot);
    const auto remainderAfterSecond = snapshot.queue.waitRemainder114;
    const auto stateAfterSecond = snapshot.queue.operationState;
    const auto after = script::runScriptFuncStep(snapshot);
    return expect(first.status == script::ScriptFuncStepStatus::wait_step_completed
                      && remainderAfterFirst == 1
                      && stateAfterFirst == 28,
                  "state 28 decrements Script +0x114 once per ScriptFunc call")
        && expect(second.status == script::ScriptFuncStepStatus::wait_step_completed
                      && remainderAfterSecond == 0
                      && stateAfterSecond == -1,
                  "state 28 clears the operation state when the post-decrement reaches zero")
        && expect(after.status == script::ScriptFuncStepStatus::command_handler_unavailable
                      && snapshot.queue.commandCursor == 0,
                  "the next ScriptFunc call resumes the current command without advancing it early");
}

bool testScriptFuncPreservesUnprovenWaitState29() {
    auto snapshot = makeActiveScript({makeNestedCommand(31)});
    snapshot.queue.operationState = 29;
    snapshot.queue.waitRemainder114 = 17;
    const auto result = script::runScriptFuncStep(snapshot);
    return expect(result.status ==
                      script::ScriptFuncStepStatus::wait_state_29_requires_host,
                  "state 29 is kept outside the proven state-28 wait countdown")
        && expect(snapshot.queue.operationState == 29
                      && snapshot.queue.waitRemainder114 == 17
                      && snapshot.queue.commandCursor == 0,
                  "state 29 does not invent a wait-counter mutation");
}

bool testScriptFuncHandlesReservedOpcodes29And42AndInvalidMarkers() {
    auto snapshot = makeActiveScript({
        makeNestedCommand(41), makeNestedCommand(29), makeNestedCommand(0xFE)
    });
    const auto reserved = script::runScriptFuncStep(snapshot);
    const auto cursorAfterReserved = snapshot.queue.commandCursor;
    const auto opcode29 = script::runScriptFuncStep(snapshot);
    const auto cursorAfterOpcode29 = snapshot.queue.commandCursor;
    const auto invalid = script::runScriptFuncStep(snapshot);
    const auto cursorAfterInvalid = snapshot.queue.commandCursor;
    auto ending = makeActiveScript({makeNestedCommand(42)});
    const auto end = script::runScriptFuncStep(ending);
    return expect(reserved.status ==
                      script::ScriptFuncStepStatus::shared_command_advanced
                      && cursorAfterReserved == 1,
                  "reserved table slot 41 uses the shared synchronous cursor advance")
        && expect(opcode29.status ==
                      script::ScriptFuncStepStatus::opcode29_advanced_and_yielded
                      && cursorAfterOpcode29 == 2,
                  "opcode 29 advances the cursor and returns from ScriptFunc")
        && expect(invalid.status ==
                      script::ScriptFuncStepStatus::invalid_opcode_advanced
                      && cursorAfterInvalid == 3,
                  "unknown markers above opcode 42 use the invalid-marker advance path")
        && expect(end.status == script::ScriptFuncStepStatus::active_script_ended
                      && ending.queue.activeEventIndex == -1
                      && end.endResult->endEventSceneRequested,
                  "opcode 42 finishes the active script function");
}

bool testScriptFuncDelegatesHandlersAndAppliesNativeReturnConvention() {
    auto snapshot = makeActiveScript({makeNestedCommand(38, {0, 4})});
    RecordingScriptCommandHost host{};
    host.cursorBeforeReturn = 3; // models a handler storing target-1 for goto
    host.handlerResult = 0;
    const auto synchronous = script::runScriptFuncStep(snapshot, &host);
    if (!expect(synchronous.status ==
                    script::ScriptFuncStepStatus::synchronous_command_completed
                    && snapshot.queue.commandCursor == 4,
                "return-zero handler receives the common +1 even when it wrote a branch target")) {
        return false;
    }

    // The goto-like host wrote cursor 3 and the common postamble advanced
    // it to 4, so provide valid intervening nested slots before command 4.
    for (std::size_t index = 1; index < 4; ++index) {
        snapshot.nestedCommandsByEvent[0].push_back(makeNestedCommand(15));
    }
    snapshot.nestedCommandsByEvent[0].push_back(makeNestedCommand(0x02, {0xAA}));
    snapshot.queue.commandCursor = 4;
    host.cursorBeforeReturn = 8;
    host.handlerResult = 1;
    const auto yielded = script::runScriptFuncStep(snapshot, &host);
    return expect(yielded.status == script::ScriptFuncStepStatus::command_handler_yielded
                      && snapshot.queue.commandCursor == 8,
                  "nonzero handler return yields and skips the common cursor postamble")
        && expect(host.calls == 2
                      && host.lastEventIndex == 0
                      && host.lastCommandIndex == 4
                      && host.lastOpcode == 2
                      && host.lastCommandBytes == std::vector<std::uint8_t>({0x02, 0xAA}),
                  "the handler receives the complete native marker-plus-payload command string");
}

bool testScriptFuncRejectsMissingInputsWithoutMutatingQueue() {
    auto noCursor = makeActiveScript({makeNestedCommand(31)});
    noCursor.queue.commandCursor.reset();
    const auto missingCursor = script::runScriptFuncStep(noCursor);

    auto badEvent = makeActiveScript({makeNestedCommand(31)});
    badEvent.queue.activeEventIndex = 2;
    const auto missingEvent = script::runScriptFuncStep(badEvent);

    auto hostMissing = makeActiveScript({makeNestedCommand(31)});
    const auto unsupported = script::runScriptFuncStep(hostMissing);
    return expect(missingCursor.status ==
                      script::ScriptFuncStepStatus::command_cursor_unavailable,
                  "an unknown nested-command cursor is not treated as zero")
        && expect(missingEvent.status ==
                      script::ScriptFuncStepStatus::active_event_index_out_of_range,
                  "active event indexes are checked against the owned nested-command table")
        && expect(unsupported.status ==
                      script::ScriptFuncStepStatus::command_handler_unavailable
                      && hostMissing.queue.commandCursor == 0,
                  "unimplemented opcode handlers are an explicit non-mutating boundary");
}

} // namespace

int main() {
    const bool passed =
        testLoadsDescriptorsAndLosslessNestedCommandStrings()
        && testParsesEmptyModeZeroEventList()
        && testRejectsNativeNonAdvancingModeThreePrefix()
        && testStoryMode3CompatibilityRecoveryIsNarrowAndBounded()
        && testRejectsTruncatedPrefixPayloadAndCursorTable()
        && testRejectsCursorUnderflowAndMissingEventCount()
        && testRejectsTruncatedDescriptorAndNegativeNestedCount()
        && testRejectsTruncatedAndNegativeNestedCommands()
        && testEventDataInitReservesAndMutatesNativeDescriptorTypes()
        && testReserveScriptActivationClearsSkipTargetOnly()
        && testReserveScriptActivationPreservesEarlierDeferredTypeOne()
        && testEventDataInitPreservesUntouchedCommandCursor()
        && testEventDataInitConditionalType0ReservesWhenAppearing()
        && testEventDataInitConditionalType1DefersWhenAppearing()
        && testEventDataInitConditionType1UsesOwnedFlagsForType0Reservation()
        && testEventDataInitConditionType1UsesOwnedFlagsForType1DeferredSlot()
        && testEventDataInitConditionType1UsesAllFlagGroupsAndNativeInvalidAddresses()
        && testEventDataInitConditionType3UsesBaseAndStateOwnerRecords()
        && testEventDataInitConditionType4UsesInitialStateDataForBothEventTypes()
        && testEventDataInitConditionType5UsesEntryMaskForImmediateAndDeferredEvents()
        && testEventDataInitConditionType2UsesOwnedInventoryForImmediateAndDeferredEvents()
        && testEventDataInitConditionType2FalseDoesNotCallHostOrReserve()
        && testEventDataInitConditionType2UnavailableInventoryUsesHostFallback()
        && testEventDataInitConditionType0ExpressionResolvesBaseVariableForImmediateReservation()
        && testEventDataInitConditionType0ExpressionSupportsSecondGeneralLookupAndDeferredStart()
        && testEventDataInitConditionType0FalseIsFinalAndUnknownUsesHostFallback()
        && testEventDataInitUsesKnownType6SlotForConditionalType0()
        && testEventDataInitKeepsUnknownType6SlotOnHostFallback()
        && testEventDataInitConditionType1FalseSuppressesCandidate()
        && testEventDataInitConditionalFalseSkipsBothEventTypes()
        && testEventDataInitUnknownAppearanceIsFailureAtomic()
        && testEventDataInitConditionalQueueFullUsesNativeFallbackAndRemainsAtomicForUnknowns()
        && testEventDataInitRejectsConditionalAppearanceAtomically()
        && testEventDataInitUsesNativeFallbackWhenQueueFillsDuringMapLoad()
        && testEventDataInitQueueFallbackWritesTutorialB44ForNativeModeTwo()
        && testReserveScriptTutorialQueueFullSidePathMatchesNativeMessageTable()
        && testReserveScriptTutorialMessageCallbackRunsBeforeDirectActivation()
        && testScriptSkipUsesExactTargetAndNativeCallOrder()
        && testScriptSkipPreservesNegativeTargetsOtherThanMinusOne()
        && testScriptSkipWithoutTargetIsANoop()
        && testScriptSkipRequiresBothSavedMapViewCoordinatesAtomically()
        && testScriptFuncIdleEarlyGatesAndContinuationEnd()
        && testScriptFuncWaitState28ConsumesOnlyItsNativeWaitRemainder()
        && testScriptFuncPreservesUnprovenWaitState29()
        && testScriptFuncHandlesReservedOpcodes29And42AndInvalidMarkers()
        && testScriptFuncDelegatesHandlersAndAppliesNativeReturnConvention()
        && testScriptFuncRejectsMissingInputsWithoutMutatingQueue();
    if (!passed) return 1;
    std::cout << "[PASS] 47 Free Map Script event loader/init/ScriptFunc/skip test groups\n";
    return 0;
}
