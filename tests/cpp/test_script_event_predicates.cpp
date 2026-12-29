#include "../../core/script/script_event_predicates.hpp"

#include <cstddef>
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
        && testUnknownAndInvalidBaseInputsRemainExplicit();
    if (passed) {
        std::cout << "All CheckBaseEvent predicate tests passed\n";
    }
    return passed ? 0 : 1;
}
