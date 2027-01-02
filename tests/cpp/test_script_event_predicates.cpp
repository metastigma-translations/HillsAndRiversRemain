#include "../../core/script/script_event_predicates.hpp"

#include <cstddef>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <string>

using namespace hills_and_rivers;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

script::ScriptEventDescriptorState makeDescriptor(
    std::int32_t selector,
    std::int8_t left = 15,
    std::int8_t top = 0,
    std::int8_t width = 8,
    std::int8_t height = 4,
    std::int8_t byte19 = 4,
    std::int8_t byte20 = 5)
{
    script::ScriptEventDescriptorRaw raw{};
    raw[1] = 2;
    raw[2] = static_cast<std::uint8_t>(left);
    raw[3] = static_cast<std::uint8_t>(top);
    raw[4] = static_cast<std::uint8_t>(width);
    raw[5] = static_cast<std::uint8_t>(height);
    raw[6] = 0;
    raw[18] = static_cast<std::uint8_t>(selector);
    raw[19] = static_cast<std::uint8_t>(byte19);
    raw[20] = static_cast<std::uint8_t>(byte20);
    return script::decodeScriptEventDescriptor(raw);
}

game::MapRouteRuntime makeMapRuntime(std::int8_t owner5 = 0,
                                     std::int8_t owner6 = 0) {
    game::MapState map{};
    map.bases[5].baseTypeIndex = 1;
    map.bases[5].ownerStateIndex = owner5;
    map.bases[6].baseTypeIndex = 1;
    map.bases[6].ownerStateIndex = owner6;
    map.bases[12].baseTypeIndex = 1;
    map.bases[12].ownerStateIndex = 2;
    return game::MapRouteRuntime(map, game::kNativeArmyDataRecordCount);
}

script::ScriptEventCheckRequest request(
    std::int32_t selector,
    std::int32_t baseIndex = 5,
    std::int32_t auxiliary = 0)
{
    script::ScriptEventCheckRequest value{};
    value.eventType = 2;
    value.descriptorSelector = selector;
    value.predicateValue = baseIndex;
    value.auxiliaryValue = auxiliary;
    return value;
}

bool testSetArmyMoveSelectorTwoUsesBaseRectangleOnly() {
    auto runtime = makeMapRuntime();
    const auto descriptor = makeDescriptor(2);
    const auto checked = script::evaluateCheckBaseEvent(
        descriptor, request(2, 5, 0), runtime);
    const auto outside = script::evaluateCheckBaseEvent(
        makeDescriptor(2, 17, 0, 2, 4), request(2, 5, 0), runtime);
    return expect(checked.matched == std::optional<bool>{true}
                      && checked.gridX == std::optional<std::int32_t>{16}
                      && checked.gridY == std::optional<std::int32_t>{1},
                  "SetArmyMove/ArmyArrival selector two matches the 3x3-grid base center")
        && expect(outside.matched == std::optional<bool>{false},
                  "type-2 predicate rejects a base outside the half-open descriptor rectangle");
}

bool testRectangleBoundsAreHalfOpen() {
    auto runtime = makeMapRuntime();
    const auto inside = script::evaluateCheckBaseEvent(
        makeDescriptor(2, 16, 1, 1, 1), request(2, 5, 0), runtime);
    const auto rightEdge = script::evaluateCheckBaseEvent(
        makeDescriptor(2, 15, 1, 1, 1), request(2, 5, 0), runtime);
    const auto bottomEdge = script::evaluateCheckBaseEvent(
        makeDescriptor(2, 16, 0, 1, 1), request(2, 5, 0), runtime);
    return expect(inside.matched == std::optional<bool>{true},
                  "the rectangle includes its top-left coordinate")
        && expect(rightEdge.matched == std::optional<bool>{false},
                  "the rectangle excludes its right edge")
        && expect(bottomEdge.matched == std::optional<bool>{false},
                  "the rectangle excludes its bottom edge");
}

bool testSelectorThreeComparesBothNibblesWithWildcardFive() {
    auto runtime = makeMapRuntime();
    const auto exact = script::evaluateCheckBaseEvent(
        makeDescriptor(3, 15, 0, 8, 4, 3, 5),
        request(3, 5, 0x35), runtime);
    const auto highMismatch = script::evaluateCheckBaseEvent(
        makeDescriptor(3, 15, 0, 8, 4, 2, 5),
        request(3, 5, 0x35), runtime);
    const auto lowMismatch = script::evaluateCheckBaseEvent(
        makeDescriptor(3, 15, 0, 8, 4, 3, 4),
        request(3, 5, 0x35), runtime);
    return expect(exact.matched == std::optional<bool>{true},
                  "selector three matches the high and low auxiliary nibbles")
        && expect(highMismatch.matched == std::optional<bool>{false},
                  "selector three rejects a mismatched high nibble")
        && expect(lowMismatch.matched == std::optional<bool>{false},
                  "selector three rejects a mismatched low nibble");
}

bool testSelectorsFourAndFiveUseByteNineteenWildcard() {
    auto runtime = makeMapRuntime();
    const auto wildcard4 = script::evaluateCheckBaseEvent(
        makeDescriptor(4, 15, 0, 8, 4, 4, 0),
        request(4, 5, 2), runtime);
    const auto exact4 = script::evaluateCheckBaseEvent(
        makeDescriptor(4, 15, 0, 8, 4, 2, 0),
        request(4, 5, 2), runtime);
    const auto mismatch5 = script::evaluateCheckBaseEvent(
        makeDescriptor(5, 15, 0, 8, 4, 3, 0),
        request(5, 5, 2), runtime);
    return expect(wildcard4.matched == std::optional<bool>{true},
                  "selector four accepts byte nineteen value four as wildcard")
        && expect(exact4.matched == std::optional<bool>{true},
                  "selector four accepts an exact auxiliary owner/state value")
        && expect(mismatch5.matched == std::optional<bool>{false},
                  "selector five rejects a non-wildcard mismatch");
}

bool testSelectorSixChecksEveryOccupiedBaseInsideRectangle() {
    auto allied = makeMapRuntime(0, 0);
    const auto allMatch = script::evaluateCheckBaseEvent(
        makeDescriptor(6, 15, 0, 8, 4, 0, 0),
        request(6, 5, 2), allied);
    auto mismatch = makeMapRuntime(0, 1);
    const auto oneMismatch = script::evaluateCheckBaseEvent(
        makeDescriptor(6, 15, 0, 8, 4, 0, 0),
        request(6, 5, 2), mismatch);
    const auto auxiliaryWildcard = script::evaluateCheckBaseEvent(
        makeDescriptor(6, 15, 0, 8, 4, 4, 0),
        request(6, 5, 0), mismatch);
    return expect(allMatch.matched == std::optional<bool>{true},
                  "selector six accepts when every occupied base belongs to the owner filter")
        && expect(oneMismatch.matched == std::optional<bool>{false},
                  "selector six rejects when any occupied base inside the rectangle differs")
        && expect(auxiliaryWildcard.matched == std::optional<bool>{false},
                  "selector six substitutes auxiliaryValue when byte nineteen is four");
}

script::ScriptEventDescriptorState makeAreaDescriptor(
    std::int8_t eventX = 3,
    std::int8_t eventY = 1,
    std::int8_t width = 1,
    std::int8_t height = 1,
    std::int8_t ownerFilter = 4,
    std::int8_t duplicateFlag = 0)
{
    script::ScriptEventDescriptorRaw raw{};
    raw[1] = 3;
    raw[2] = static_cast<std::uint8_t>(eventX);
    raw[3] = static_cast<std::uint8_t>(eventY);
    raw[4] = static_cast<std::uint8_t>(width);
    raw[5] = static_cast<std::uint8_t>(height);
    raw[6] = 0;
    raw[18] = 0;
    raw[19] = static_cast<std::uint8_t>(ownerFilter);
    raw[20] = static_cast<std::uint8_t>(duplicateFlag);
    return script::decodeScriptEventDescriptor(raw);
}

game::MapRouteRuntime makeMovingArmyRuntime() {
    game::MapState map{};
    map.actualMapId = 0;
    map.bases[0].baseTypeIndex = 1;
    map.bases[0].ownerStateIndex = 0;
    map.bases[1].baseTypeIndex = 1;
    map.bases[1].ownerStateIndex = 1;
    game::MapRouteRuntime runtime(map, game::kNativeArmyDataRecordCount);

    game::NativeArmyDataSnapshot armies{};
    const auto fresh = game::ArmyRouteState{}.rawWords();
    for (auto& row : armies) row = fresh;
    (void)runtime.restoreNativeArmyDataSnapshot(armies);

    auto row = runtime.armyRecordRawWords(0).value();
    row[0] = 0;
    row[1] = -1;
    row[2] = 5;
    row[3] = 0;
    row[4] = 0;
    row[5] = 1;
    row[6] = 1;
    row[7] = 15;
    row[8] = 30;
    row[9] = 10;
    row[10] = -1;
    row[11] = -1;
    row[12] = 0;
    row[13] = 1;
    (void)runtime.restoreArmyRecordRawWords(0, row);
    return runtime;
}

script::ScriptEventCheckRequest areaRequest(std::int32_t armyIndex = 0) {
    script::ScriptEventCheckRequest value{};
    value.eventType = 3;
    value.descriptorSelector = 0;
    value.predicateValue = armyIndex;
    value.auxiliaryValue = 0;
    return value;
}

bool testCheckAreaEventUsesNativeGetEventPosAndGetArmyPoint() {
    auto runtime = makeMovingArmyRuntime();
    const auto checked = script::evaluateCheckAreaEvent(
        17, makeAreaDescriptor(), areaRequest(),
        runtime, std::optional<std::int32_t>{0});
    return expect(checked.matched == std::optional<bool>{true},
                  "type-3 descriptor contains the actual GetArmyPoint in its native one-chip area")
        && expect(checked.armyPoint.has_value()
                      && std::fabs(checked.armyPoint->x - 352.0F) < 0.0001F
                      && std::fabs(checked.armyPoint->y - 191.5F) < 0.0001F,
                  "CheckAreaEvent uses the owned army's middle-segment GetArmyPoint")
        && expect(checked.eventPosition.has_value()
                      && std::fabs(checked.eventPosition->x - 346.666656F) < 0.0001F
                      && std::fabs(checked.eventPosition->y - 160.0F) < 0.0001F,
                  "descriptor +2/+3 are adjusted by one and passed to native getEventPos")
        && expect(checked.chipDimensions.has_value()
                      && checked.chipDimensions->width == 41
                      && checked.chipDimensions->height == 34,
                  "event rectangle dimensions come from StageMatrix[Game +0xA7E0]");
}

bool testCheckAreaEventOwnerFailureClearsArmyEvent() {
    auto runtime = makeMovingArmyRuntime();
    (void)runtime.setArmyEventValue(0, 7);
    const auto checked = script::evaluateCheckAreaEvent(
        17, makeAreaDescriptor(3, 1, 1, 1, 1, 0), areaRequest(),
        runtime, std::optional<std::int32_t>{0});
    return expect(checked.matched == std::optional<bool>{false},
                  "type-3 owner filter rejects an army owned by another state")
        && expect(checked.armyEventValueWrite == std::optional<std::int32_t>{-1},
                  "owner mismatch clears ARMY_DATA +0x28 to -1")
        && expect(!checked.eventArmyIndexWrite.has_value(),
                  "owner mismatch does not set Game +0xA800");
}

bool testCheckAreaEventGeometryFailureClearsArmyEvent() {
    auto runtime = makeMovingArmyRuntime();
    (void)runtime.setArmyEventValue(0, 7);
    const auto checked = script::evaluateCheckAreaEvent(
        17, makeAreaDescriptor(0, 1, 1, 1, 4, 0), areaRequest(),
        runtime, std::optional<std::int32_t>{0});
    return expect(checked.matched == std::optional<bool>{false},
                  "a moving army outside the half-open chip rectangle is rejected")
        && expect(checked.armyEventValueWrite == std::optional<std::int32_t>{-1}
                      && !checked.eventArmyIndexWrite.has_value(),
                  "geometry failure clears +0x28 but does not update Game +0xA800");
}

bool testCheckAreaEventDuplicateSuppressionStillWritesAttribution() {
    auto runtime = makeMovingArmyRuntime();
    (void)runtime.setArmyEventValue(0, 17);
    const auto checked = script::evaluateCheckAreaEvent(
        17, makeAreaDescriptor(3, 1, 1, 1, 4, 1), areaRequest(),
        runtime, std::optional<std::int32_t>{0});
    return expect(checked.matched == std::optional<bool>{false},
                  "descriptor +20 duplicate marker suppresses the event result")
        && expect(checked.armyEventValueWrite == std::optional<std::int32_t>{17}
                      && checked.eventArmyIndexWrite ==
                         std::optional<std::int32_t>{0},
                  "duplicate suppression still writes ArmyEvent and Game +0xA800 attribution");
}

bool testCheckAreaEventRequiresKnownMapStageGeometry() {
    auto runtime = makeMovingArmyRuntime();
    const auto checked = script::evaluateCheckAreaEvent(
        17, makeAreaDescriptor(), areaRequest(), runtime, std::nullopt);
    return expect(!checked.matched.has_value()
                      && !checked.armyEventValueWrite.has_value()
                      && !checked.eventArmyIndexWrite.has_value(),
                  "unknown Game +0xA7E0 does not invent chip dimensions or mutate event state");
}

bool testUnknownAndInvalidBaseInputsRemainExplicit() {
    auto runtime = makeMapRuntime();
    const auto outside = script::evaluateCheckBaseEvent(
        makeDescriptor(2), request(2, 100, 0), runtime);
    const auto wrongType = script::evaluateCheckBaseEvent(
        makeDescriptor(2), [] {
            script::ScriptEventCheckRequest r{};
            r.eventType = 3;
            r.descriptorSelector = 2;
            r.predicateValue = 5;
            return r;
        }(), runtime);
    const auto noRaw = script::evaluateCheckBaseEvent(
        script::ScriptEventDescriptorState{}, request(2, 5, 0), runtime);
    return expect(outside.matched == std::optional<bool>{false},
                  "out-of-range BASE_DATA index safely rejects")
        && expect(!wrongType.matched.has_value(),
                  "non-type-two requests are delegated")
        && expect(!noRaw.matched.has_value(),
                  "synthetic descriptors without raw bytes remain unavailable");
}

} // namespace

int main() {
    const bool passed =
        testSetArmyMoveSelectorTwoUsesBaseRectangleOnly()
        && testRectangleBoundsAreHalfOpen()
        && testSelectorThreeComparesBothNibblesWithWildcardFive()
        && testSelectorsFourAndFiveUseByteNineteenWildcard()
        && testSelectorSixChecksEveryOccupiedBaseInsideRectangle()
        && testCheckAreaEventUsesNativeGetEventPosAndGetArmyPoint()
        && testCheckAreaEventOwnerFailureClearsArmyEvent()
        && testCheckAreaEventGeometryFailureClearsArmyEvent()
        && testCheckAreaEventDuplicateSuppressionStillWritesAttribution()
        && testCheckAreaEventRequiresKnownMapStageGeometry()
        && testUnknownAndInvalidBaseInputsRemainExplicit();
    if (passed) {
        std::cout << "All CheckBaseEvent predicate tests passed\n";
    }
    return passed ? 0 : 1;
}
