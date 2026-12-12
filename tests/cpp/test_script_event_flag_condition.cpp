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
        && testNonCategoryOneAndUnconditionalDescriptorsDelegate();
    if (!passed) return 1;
    std::cout << "[PASS] 5 Script ConditionCheck type-1 EventFlag groups\n";
}
