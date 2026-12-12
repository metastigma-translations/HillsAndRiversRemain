#include "../../core/script/script_event_runtime.hpp"

#include <cstdint>
#include <iostream>
#include <optional>
#include <string>

namespace {

using namespace hills_and_rivers;

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

script::ScriptEventDescriptorRaw makeCondition1(
    std::int32_t bitIndex,
    std::uint8_t group,
    bool expectedSet) {
    script::ScriptEventDescriptorRaw descriptor{};
    descriptor[6] = 1; // IsEventAppear condition gate is nonzero.
    descriptor[7] = 1; // ConditionCheck category 1.
    const std::uint16_t bits = static_cast<std::uint16_t>(bitIndex);
    descriptor[8] = static_cast<std::uint8_t>(bits >> 8u);
    descriptor[9] = static_cast<std::uint8_t>(bits & 0xFFu);
    descriptor[10] = static_cast<std::uint8_t>(
        (group & 0x7Fu) | (expectedSet ? 0x80u : 0u));
    return descriptor;
}

bool testCondition1ComparesGroupZeroOneAndTwoFlagBits() {
    events::EventFlagState flags{};
    (void)events::executeEventFlag(flags, 0, 13, 1);
    (void)events::executeEventFlag(flags, 1, 31, 1);
    (void)events::executeEventFlag(flags, 2, 511, 1);

    const auto group0 = script::evaluateConditionCheckType1(
        makeCondition1(13, 0, true), flags);
    const auto group1 = script::evaluateConditionCheckType1(
        makeCondition1(31, 1, true), flags);
    const auto group2 = script::evaluateConditionCheckType1(
        makeCondition1(511, 2, true), flags);
    return expect(group0 == std::optional<bool>{true},
                  "condition type 1 reads group 0 using the native check operation")
        && expect(group1 == std::optional<bool>{true},
                  "condition type 1 reads group 1 using the native check operation")
        && expect(group2 == std::optional<bool>{true},
                  "condition type 1 reads group 2 using the native check operation");
}

bool testCondition1ExpectedHighBitMatchesSetAndClearStates() {
    events::EventFlagState flags{};
    (void)events::executeEventFlag(flags, 0, 7, 1);

    const auto expectsSetAndSet = script::evaluateConditionCheckType1(
        makeCondition1(7, 0, true), flags);
    const auto expectsClearAndSet = script::evaluateConditionCheckType1(
        makeCondition1(7, 0, false), flags);
    const auto expectsClearAndClear = script::evaluateConditionCheckType1(
        makeCondition1(8, 0, false), flags);
    const auto expectsSetAndClear = script::evaluateConditionCheckType1(
        makeCondition1(8, 0, true), flags);

    return expect(expectsSetAndSet == std::optional<bool>{true}
                      && expectsClearAndSet == std::optional<bool>{false},
                  "descriptor +10 high bit requires the returned flag to be set")
        && expect(expectsClearAndClear == std::optional<bool>{true}
                      && expectsSetAndClear == std::optional<bool>{false},
                  "descriptor +10 high bit clear requires the returned flag to be zero");
}

bool testCondition1InvalidFlagAddressesUseNativeZeroReturn() {
    events::EventFlagState flags{};
    const auto invalidGroupExpectedClear =
        script::evaluateConditionCheckType1(makeCondition1(0, 3, false), flags);
    const auto invalidGroupExpectedSet =
        script::evaluateConditionCheckType1(makeCondition1(0, 3, true), flags);
    const auto invalidBitExpectedClear =
        script::evaluateConditionCheckType1(makeCondition1(512, 2, false), flags);
    const auto negativeBitExpectedClear =
        script::evaluateConditionCheckType1(makeCondition1(-1, 0, false), flags);

    return expect(invalidGroupExpectedClear == std::optional<bool>{true}
                      && invalidGroupExpectedSet == std::optional<bool>{false},
                  "invalid native group returns EventFlag zero, then compares against descriptor high bit")
        && expect(invalidBitExpectedClear == std::optional<bool>{true}
                      && negativeBitExpectedClear == std::optional<bool>{true},
                  "out-of-range and negative signed BE16 indexes preserve native zero-return comparison");
}

bool testCondition1IsReadOnlyAndNeverRunsPersistenceTail() {
    events::EventFlagState flags{};
    flags.group0[0] = 0x80000001u;
    flags.group1[0] = 0x80000000u;
    flags.group2[15] = 0xFEDCBA98u;
    const auto original = flags;

    const auto result = script::evaluateConditionCheckType1(
        makeCondition1(511, 2, true), flags);

    return expect(result == std::optional<bool>{true},
                  "group-2 condition reads the final native word")
        && expect(flags.group0 == original.group0
                      && flags.group1 == original.group1
                      && flags.group2 == original.group2,
                  "condition evaluation cannot mutate any Script EventFlag word");
}

script::ScriptEventDescriptorRaw makeCondition4(
    std::uint8_t stateIndex,
    std::uint8_t expectedHeadPresent) {
    script::ScriptEventDescriptorRaw descriptor{};
    descriptor[6] = 1;
    descriptor[7] = 4;
    descriptor[8] = stateIndex;
    descriptor[9] = expectedHeadPresent;
    return descriptor;
}

bool testCondition4UsesFourStateHeadPresenceAndBothSentinels() {
    script::ScriptEventMainHeadBaseIndices headBases{};
    headBases[0] = -1;
    headBases[1] = 7;
    headBases[2] = -1;
    headBases[3] = 11;

    const auto state0NoHead = script::evaluateConditionCheckType4(
        makeCondition4(0, 0), &headBases);
    const auto state0ExpectedHead = script::evaluateConditionCheckType4(
        makeCondition4(0, 1), &headBases);
    const auto state1ExpectedNoHead = script::evaluateConditionCheckType4(
        makeCondition4(1, 0), &headBases);
    const auto state1HasHead = script::evaluateConditionCheckType4(
        makeCondition4(1, 1), &headBases);
    const auto state2NoHead = script::evaluateConditionCheckType4(
        makeCondition4(2, 0), &headBases);
    const auto state3HasHead = script::evaluateConditionCheckType4(
        makeCondition4(3, 1), &headBases);

    return expect(state0NoHead == std::optional<bool>{true}
                      && state1HasHead == std::optional<bool>{true}
                      && state2NoHead == std::optional<bool>{true}
                      && state3HasHead == std::optional<bool>{true},
                  "category 4 reads head presence independently for all four STATE_DATA records")
        && expect(state0ExpectedHead == std::optional<bool>{false}
                      && state1ExpectedNoHead == std::optional<bool>{false},
                  "a present/absent head mismatch returns false for either sentinel branch");
}

bool testCondition4ClampsNonBooleanExpectedBytesToFalse() {
    script::ScriptEventMainHeadBaseIndices headBases{};
    headBases[0] = -1; // isHeadEmpty = 1
    headBases[1] = 12; // isHeadEmpty = 0

    const auto emptyExpectedTwo = script::evaluateConditionCheckType4(
        makeCondition4(0, 2), &headBases);
    const auto emptyExpected255 = script::evaluateConditionCheckType4(
        makeCondition4(0, 255), &headBases);
    const auto presentExpectedTwo = script::evaluateConditionCheckType4(
        makeCondition4(1, 2), &headBases);

    return expect(emptyExpectedTwo == std::optional<bool>{false}
                      && emptyExpected255 == std::optional<bool>{false}
                      && presentExpectedTwo == std::optional<bool>{false},
                  "native category-4 subtract/unsigned-borrow clamp rejects every expected byte above one");
}

bool testCondition4MissingAndOutOfRangeStateInputsDelegate() {
    script::ScriptEventMainHeadBaseIndices headBases{};
    headBases[0] = -1;
    headBases[1] = 9;
    headBases[2] = std::nullopt;
    headBases[3] = 5;

    const auto missingValue = script::evaluateConditionCheckType4(
        makeCondition4(2, 0), &headBases);
    const auto outOfRangeState = script::evaluateConditionCheckType4(
        makeCondition4(4, 0), &headBases);
    const auto missingArray = script::evaluateConditionCheckType4(
        makeCondition4(0, 0), nullptr);
    auto unconditional = makeCondition4(0, 0);
    unconditional[6] = 0;
    auto wrongCategory = makeCondition4(0, 0);
    wrongCategory[7] = 5;

    return expect(!missingValue.has_value()
                      && !outOfRangeState.has_value()
                      && !missingArray.has_value(),
                  "unknown owner data and STATE_DATA indexes outside 0..3 retain the injected-host path")
        && expect(!script::evaluateConditionCheckType4(
                      unconditional, &headBases).has_value()
                      && !script::evaluateConditionCheckType4(
                          wrongCategory, &headBases).has_value(),
                  "category 4 does not override IsEventAppear's +6 zero fast path or other condition types");
}

script::ScriptEventDescriptorRaw makeCondition5(
    std::uint8_t bitIndex,
    std::uint8_t expectedValue) {
    script::ScriptEventDescriptorRaw descriptor{};
    descriptor[6] = 1;
    descriptor[7] = 5;
    descriptor[8] = bitIndex;
    descriptor[9] = expectedValue;
    return descriptor;
}

bool testCondition5ReadsEntryMaskBitsZeroAndThirtyOne() {
    constexpr std::uint32_t mask = (std::uint32_t{1} << 0u) |
        (std::uint32_t{1} << 31u);
    const auto bitZeroSet = script::evaluateConditionCheckType5(
        makeCondition5(0, 1), mask);
    const auto bitThirtyOneSet = script::evaluateConditionCheckType5(
        makeCondition5(31, 1), mask);
    const auto bitOneClear = script::evaluateConditionCheckType5(
        makeCondition5(1, 0), mask);

    return expect(bitZeroSet == std::optional<bool>{true}
                      && bitThirtyOneSet == std::optional<bool>{true},
                  "ConditionCheck category 5 reads the lowest and highest bits of Game +0xA7EC")
        && expect(bitOneClear == std::optional<bool>{true},
                  "ConditionCheck category 5 returns true when a clear entry bit is expected clear");
}

bool testCondition5ComparesNativeBitReturnToRawExpectedByte() {
    constexpr std::uint32_t mask = std::uint32_t{1} << 4u;
    const auto setExpectedSet = script::evaluateConditionCheckType5(
        makeCondition5(4, 1), mask);
    const auto setExpectedClear = script::evaluateConditionCheckType5(
        makeCondition5(4, 0), mask);
    const auto clearExpectedSet = script::evaluateConditionCheckType5(
        makeCondition5(5, 1), mask);
    const auto expectedNonBoolean = script::evaluateConditionCheckType5(
        makeCondition5(5, 2), mask);

    return expect(setExpectedSet == std::optional<bool>{true}
                      && setExpectedClear == std::optional<bool>{false}
                      && clearExpectedSet == std::optional<bool>{false},
                  "category 5 compares the native 0/1 bit result against the descriptor payload byte")
        && expect(expectedNonBoolean == std::optional<bool>{false},
                  "payload values above one cannot equal the native 0/1 return");
}

bool testCondition5UnknownInputsAndUnprovenShiftRangeDelegate() {
    auto missingGate = makeCondition5(0, 1);
    missingGate[6] = 0;
    auto wrongCategory = makeCondition5(0, 1);
    wrongCategory[7] = 4;
    const auto missingMask = script::evaluateConditionCheckType5(
        makeCondition5(0, 1), std::nullopt);
    const auto outOfRange = script::evaluateConditionCheckType5(
        makeCondition5(32, 0), std::uint32_t{0xFFFFFFFFu});

    return expect(!missingMask.has_value() && !outOfRange.has_value(),
                  "missing Game mask and bit indices outside the proven 32-bit range remain unavailable")
        && expect(!script::evaluateConditionCheckType5(
                      missingGate, std::uint32_t{1}).has_value()
                      && !script::evaluateConditionCheckType5(
                          wrongCategory, std::uint32_t{1}).has_value(),
                  "zero +6 and other ConditionCheck categories are not handled by type 5");
}

bool testNonCategoryOneAndUnconditionalDescriptorsDelegate() {
    events::EventFlagState flags{};
    auto category0 = makeCondition1(0, 0, false);
    category0[7] = 0;
    auto category2 = makeCondition1(0, 0, false);
    category2[7] = 2;
    auto unconditional = makeCondition1(0, 0, false);
    unconditional[6] = 0;

    return expect(!script::evaluateConditionCheckType1(category0, flags).has_value()
                      && !script::evaluateConditionCheckType1(category2, flags).has_value(),
                  "condition categories other than 1 remain delegated to the injected host")
        && expect(!script::evaluateConditionCheckType1(unconditional, flags).has_value(),
                  "zero +6 remains IsEventAppear's unconditional path, not a condition-type read");
}

} // namespace

int main() {
    const bool passed =
        testCondition1ComparesGroupZeroOneAndTwoFlagBits()
        && testCondition1ExpectedHighBitMatchesSetAndClearStates()
        && testCondition1InvalidFlagAddressesUseNativeZeroReturn()
        && testCondition1IsReadOnlyAndNeverRunsPersistenceTail()
        && testCondition5ReadsEntryMaskBitsZeroAndThirtyOne()
        && testCondition5ComparesNativeBitReturnToRawExpectedByte()
        && testCondition5UnknownInputsAndUnprovenShiftRangeDelegate()
        && testCondition4UsesFourStateHeadPresenceAndBothSentinels()
        && testCondition4ClampsNonBooleanExpectedBytesToFalse()
        && testCondition4MissingAndOutOfRangeStateInputsDelegate()
        && testNonCategoryOneAndUnconditionalDescriptorsDelegate();
    if (!passed) return 1;
    std::cout << "[PASS] 11 Script ConditionCheck predicate groups\n";
}
