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

script::ScriptEventDescriptorRaw makeCondition2(
    std::int32_t stateIndex,
    std::uint8_t itemValue,
    std::uint8_t threshold) {
    script::ScriptEventDescriptorRaw descriptor{};
    descriptor[6] = 1;
    descriptor[7] = 2;
    descriptor[8] = static_cast<std::uint8_t>(stateIndex);
    descriptor[9] = itemValue;
    descriptor[10] = threshold;
    return descriptor;
}

void writeBe16(
    script::ScriptEventDescriptorRaw& descriptor,
    std::size_t offset,
    std::int32_t value) {
    const auto bits = static_cast<std::uint16_t>(value);
    descriptor[offset] = static_cast<std::uint8_t>(bits >> 8u);
    descriptor[offset + 1u] = static_cast<std::uint8_t>(bits & 0xFFu);
}

void writeBe32(
    script::ScriptEventDescriptorRaw& descriptor,
    std::size_t offset,
    std::int32_t value) {
    const auto bits = static_cast<std::uint32_t>(value);
    descriptor[offset] = static_cast<std::uint8_t>(bits >> 24u);
    descriptor[offset + 1u] = static_cast<std::uint8_t>((bits >> 16u) & 0xFFu);
    descriptor[offset + 2u] = static_cast<std::uint8_t>((bits >> 8u) & 0xFFu);
    descriptor[offset + 3u] = static_cast<std::uint8_t>(bits & 0xFFu);
}

script::ScriptEventDescriptorRaw makeCondition0(
    std::int32_t firstType,
    std::int32_t firstArgument,
    std::int32_t operation,
    std::int32_t secondImmediate,
    std::int32_t secondVariableEnabled = 0,
    std::int32_t secondType = 0,
    std::int32_t secondArgument = 0) {
    script::ScriptEventDescriptorRaw descriptor{};
    descriptor[6] = 1;
    descriptor[7] = 0;
    descriptor[8] = static_cast<std::uint8_t>(firstType);
    writeBe16(descriptor, 9, firstArgument);
    descriptor[11] = static_cast<std::uint8_t>(operation);
    descriptor[12] = static_cast<std::uint8_t>(secondVariableEnabled);
    descriptor[13] = static_cast<std::uint8_t>(secondType);
    writeBe32(descriptor, 14,
              secondVariableEnabled == 1 ? secondArgument : secondImmediate);
    return descriptor;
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

bool testCondition0ResolverUsesConfirmedGameAndMapRouteOwners() {
    script::ScriptExpressionVariableInputs inputs{};
    inputs.turnCountA7F8 = 19;
    inputs.neutralBaseCount = -2;
    inputs.baseCountByState = {{
        std::optional<std::int32_t>{2},
        std::optional<std::int32_t>{3},
        std::optional<std::int32_t>{5},
        std::optional<std::int32_t>{7}
    }};
    inputs.teamIndexByState = {{
        std::optional<std::int32_t>{10},
        std::optional<std::int32_t>{20},
        std::optional<std::int32_t>{30},
        std::optional<std::int32_t>{40}
    }};
    inputs.generalIndexByState = {{
        std::optional<std::int32_t>{100},
        std::optional<std::int32_t>{200},
        std::optional<std::int32_t>{300},
        std::optional<std::int32_t>{400}
    }};

    return expect(script::resolveScriptExpressionVariable(0, 1, inputs) ==
                      std::optional<std::int32_t>{19},
                  "expression type 0 argument 1 reads Game::getTurnCount")
        && expect(script::resolveScriptExpressionVariable(1, 0, inputs) ==
                      std::optional<std::int32_t>{-2}
                      && script::resolveScriptExpressionVariable(1, 4, inputs) ==
                      std::optional<std::int32_t>{7},
                  "expression type 1 reads neutral and per-state GetBaseNum sources")
        && expect(script::resolveScriptExpressionVariable(3, 2, inputs) ==
                      std::optional<std::int32_t>{30}
                      && script::resolveScriptExpressionVariable(4, 0, inputs) ==
                      std::optional<std::int32_t>{100},
                  "expression types 3 and 4 read STATE_DATA team/general IDs")
        && expect(script::resolveScriptExpressionVariable(1, 5, inputs) ==
                      std::optional<std::int32_t>{0}
                      && script::resolveScriptExpressionVariable(7, 0, inputs) ==
                      std::optional<std::int32_t>{0},
                  "documented unsupported expression selectors return native zero");
}

bool testCondition0ImplementsAllSixSignedComparators() {
    script::ScriptExpressionVariableInputs inputs{};
    inputs.baseCountByState[1] = 5;

    const std::array<script::ScriptEventDescriptorRaw, 6> descriptors{{
        makeCondition0(1, 2, 0, 5),
        makeCondition0(1, 2, 1, 4),
        makeCondition0(1, 2, 2, 6),
        makeCondition0(1, 2, 3, 4),
        makeCondition0(1, 2, 4, 5),
        makeCondition0(1, 2, 5, 5)
    }};
    for (std::size_t operation = 0; operation < descriptors.size(); ++operation) {
        const auto result =
            script::evaluateConditionCheckType0(descriptors[operation], &inputs);
        if (!expect(result == std::optional<bool>{true},
                    "category-0 comparator " + std::to_string(operation) +
                        " implements its native signed relation")) {
            return false;
        }
    }

    const auto notEqualFalse = script::evaluateConditionCheckType0(
        makeCondition0(1, 2, 1, 5), &inputs);
    const auto lessFalse = script::evaluateConditionCheckType0(
        makeCondition0(1, 2, 2, 4), &inputs);
    return expect(notEqualFalse == std::optional<bool>{false}
                      && lessFalse == std::optional<bool>{false},
                  "category-0 comparisons also preserve false outcomes");
}

bool testCondition0SecondVariableLookupRequiresByteExactlyOne() {
    script::ScriptExpressionVariableInputs inputs{};
    inputs.teamIndexByState[1] = 20;
    inputs.generalIndexByState[0] = 100;

    const auto resolvedRight = script::evaluateConditionCheckType0(
        makeCondition0(3, 1, 2, 0, 1, 4, 0), &inputs);
    const auto immediateRight = script::evaluateConditionCheckType0(
        makeCondition0(3, 1, 3, 10, 2, 6, 0), &inputs);
    const auto missingSecondVariable = script::evaluateConditionCheckType0(
        makeCondition0(3, 1, 2, 0, 1, 6, 0), &inputs);

    return expect(resolvedRight == std::optional<bool>{true},
                  "byte +12 == 1 resolves the second type-4 variable")
        && expect(immediateRight == std::optional<bool>{true},
                  "byte +12 == 2 does not resolve type 6 and instead compares the immediate signed BE32")
        && expect(!missingSecondVariable.has_value(),
                  "an unavailable second variable stays unknown rather than becoming zero");
}

bool testCondition0ReadsSignedBE16AndBE32Operands() {
    script::ScriptExpressionVariableInputs inputs{};
    inputs.turnCountA7F8 = -5;
    const auto signedImmediate = script::evaluateConditionCheckType0(
        makeCondition0(0, 1, 3, -6), &inputs);
    const auto signedFirstArgument = script::evaluateConditionCheckType0(
        makeCondition0(1, 0, 2, -4), &inputs);
    inputs.neutralBaseCount = -5;
    const auto negativeFirstValue = script::evaluateConditionCheckType0(
        makeCondition0(1, 0, 2, -4), &inputs);

    return expect(signedImmediate == std::optional<bool>{true},
                  "the second immediate operand is decoded as signed big-endian int32")
        && expect(!signedFirstArgument.has_value(),
                  "missing neutral-base input is not silently decoded as zero")
        && expect(negativeFirstValue == std::optional<bool>{true},
                  "the first signed BE16 resolver operand and signed values are preserved");
}

bool testCondition0KnownButUnavailableOwnersDelegateToPredicateHost() {
    script::ScriptExpressionVariableInputs inputs{};
    const auto aliveCount = script::evaluateConditionCheckType0(
        makeCondition0(0, 0, 0, 0), &inputs);
    const auto gamePlusTen = script::evaluateConditionCheckType0(
        makeCondition0(0, 2, 0, 0), &inputs);
    const auto soldierCount = script::evaluateConditionCheckType0(
        makeCondition0(2, 0, 0, 0), &inputs);
    const auto eventArmy = script::evaluateConditionCheckType0(
        makeCondition0(5, 0, 0, 0), &inputs);
    const auto scriptArray = script::evaluateConditionCheckType0(
        makeCondition0(6, 0, 0, 0), &inputs);

    return expect(!aliveCount.has_value()
                      && !gamePlusTen.has_value()
                      && !soldierCount.has_value()
                      && !eventArmy.has_value()
                      && !scriptArray.has_value(),
                  "unowned expression variables remain explicit unknowns for whole-predicate host fallback");
}

bool testCondition0RequiresItsRawGateAndValidOperator() {
    script::ScriptExpressionVariableInputs inputs{};
    inputs.turnCountA7F8 = 1;
    auto unconditional = makeCondition0(0, 1, 0, 1);
    unconditional[6] = 0;
    auto wrongCategory = makeCondition0(0, 1, 0, 1);
    wrongCategory[7] = 1;
    const auto invalidOperation = script::evaluateConditionCheckType0(
        makeCondition0(0, 1, 6, 1), &inputs);

    return expect(!script::evaluateConditionCheckType0(
                      unconditional, &inputs).has_value()
                      && !script::evaluateConditionCheckType0(
                          wrongCategory, &inputs).has_value(),
                  "GetExpressionVariable is called only for nonzero +6 category-0 descriptors")
        && expect(!invalidOperation.has_value(),
                  "unrecognized comparison operations remain delegated rather than guessed");
}

bool testCondition2CountsExactItemsInOneStateInventory() {
    game::StateDataItemInventorySnapshot inventories{{
        {{42, 42, 12, 21, -1}},
        {{42, 12, -1, -1, -1}},
        {{21, 21, -1, -1, -1}},
        {{-1, -1, -1, -1, -1}}
    }};
    const auto item42MoreThanOne =
        script::evaluateConditionCheckType2(makeCondition2(0, 42, 1), &inventories);
    const auto item12MoreThanOne =
        script::evaluateConditionCheckType2(makeCondition2(0, 12, 1), &inventories);
    const auto item21MoreThanTwo =
        script::evaluateConditionCheckType2(makeCondition2(0, 21, 2), &inventories);
    const auto item42WrongDigitClass =
        script::evaluateConditionCheckType2(makeCondition2(0, 2, 0), &inventories);

    return expect(item42MoreThanOne == std::optional<bool>{true}
                      && item12MoreThanOne == std::optional<bool>{false}
                      && item21MoreThanTwo == std::optional<bool>{false},
                  "category 2 counts full exact item IDs in only the selected five-slot state")
        && expect(item42WrongDigitClass == std::optional<bool>{false},
                  "category 2 does not use GetItemIndex's last-digit item-class comparison");
}

bool testCondition2GlobalSelectorAggregatesAllFourStates() {
    game::StateDataItemInventorySnapshot inventories{{
        {{42, 42, -1, -1, -1}},
        {{42, -1, -1, -1, -1}},
        {{12, 42, -1, -1, -1}},
        {{42, 12, -1, -1, -1}}
    }};
    const auto globalFour = script::evaluateConditionCheckType2(
        makeCondition2(-1, 42, 4), &inventories);
    const auto globalFive = script::evaluateConditionCheckType2(
        makeCondition2(-1, 42, 5), &inventories);
    const auto rawMinusOne = script::evaluateConditionCheckType2(
        makeCondition2(-1, 12, 2), &inventories);

    return expect(globalFour == std::optional<bool>{true}
                      && globalFive == std::optional<bool>{false},
                  "signed STATE_DATA selector -1 aggregates exact matches over all twenty slots")
        && expect(rawMinusOne == std::optional<bool>{false},
                  "global count remains exact-value rather than last-digit class count");
}

bool testCondition2UsesStrictGreaterThanAndKnownEmptyInventory() {
    game::StateDataItemInventorySnapshot inventories{{
        {{-1, -1, -1, -1, -1}},
        {{7, 7, -1, -1, -1}},
        {{-1, -1, -1, -1, -1}},
        {{-1, -1, -1, -1, -1}}
    }};
    const auto emptyGreaterThanZero = script::evaluateConditionCheckType2(
        makeCondition2(0, 7, 0), &inventories);
    const auto countEqualsThreshold = script::evaluateConditionCheckType2(
        makeCondition2(1, 7, 2), &inventories);
    const auto countExceedsThreshold = script::evaluateConditionCheckType2(
        makeCondition2(1, 7, 1), &inventories);

    return expect(emptyGreaterThanZero == std::optional<bool>{false},
                  "a known empty inventory produces a real zero count")
        && expect(countEqualsThreshold == std::optional<bool>{false}
                      && countExceedsThreshold == std::optional<bool>{true},
                  "category 2 uses strict count greater-than threshold, not greater-or-equal");
}

bool testCondition2MissingOrInvalidInventoryInputsRemainUnavailable() {
    game::StateDataItemInventorySnapshot inventories{};
    const auto noInventory = script::evaluateConditionCheckType2(
        makeCondition2(0, 1, 0), nullptr);
    const auto invalidPositive = script::evaluateConditionCheckType2(
        makeCondition2(4, 1, 0), &inventories);
    const auto invalidNegative = script::evaluateConditionCheckType2(
        makeCondition2(-2, 1, 0), &inventories);
    auto wrongCategory = makeCondition2(0, 1, 0);
    wrongCategory[7] = 3;
    auto unconditional = makeCondition2(0, 1, 0);
    unconditional[6] = 0;

    return expect(!noInventory.has_value(),
                  "missing raw STATE_DATA inventory is unknown, not zero")
        && expect(!invalidPositive.has_value() && !invalidNegative.has_value(),
                  "only STATE_DATA selector -1 or 0..3 is evaluated natively")
        && expect(!script::evaluateConditionCheckType2(
                      wrongCategory, &inventories).has_value()
                      && !script::evaluateConditionCheckType2(
                          unconditional, &inventories).has_value(),
                  "non-category-2 and +6==0 descriptors are not intercepted");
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

script::ScriptEventDescriptorRaw makeCondition3(
    std::uint8_t baseIndex,
    std::uint8_t subtype,
    std::uint8_t ownerOrStateArgument) {
    script::ScriptEventDescriptorRaw descriptor{};
    descriptor[6] = 1;
    descriptor[7] = 3;
    descriptor[8] = baseIndex;
    descriptor[9] = subtype;
    descriptor[10] = ownerOrStateArgument;
    return descriptor;
}

bool testCondition3SubtypeZeroComparesRawOwnerEvenWhenBaseIsEmpty() {
    script::ScriptEventBasePredicateInputs bases{};
    // This represents an unoccupied base whose raw BASE_DATA owner word is 2.
    // The native isBaseUser callee does not test occupancy.
    bases.ownerStateIndices[6] = 2;
    bases.baseTypeIndices[6] = -1;

    const auto ownerTwo = script::evaluateConditionCheckType3(
        makeCondition3(6, 0, 3), &bases, nullptr);
    const auto ownerMinusOne = script::evaluateConditionCheckType3(
        makeCondition3(6, 0, 0), &bases, nullptr);
    const auto mismatch = script::evaluateConditionCheckType3(
        makeCondition3(6, 0, 2), &bases, nullptr);

    return expect(ownerTwo == std::optional<bool>{true}
                      && ownerMinusOne == std::optional<bool>{false}
                      && mismatch == std::optional<bool>{false},
                  "subtype 0 compares raw ownerStateIndex to unsigned payload byte minus one")
        && expect(bases.baseTypeIndices[6] == std::optional<std::int32_t>{-1}
                      && bases.ownerStateIndices[6] == std::optional<std::int32_t>{2},
                  "subtype 0 uses owner state even when baseTypeIndex denotes an empty base");
}

bool testCondition3SubtypeOneUsesStateHeadAndTreatsBaseAsComparisonValue() {
    script::ScriptEventMainHeadBaseIndices heads{};
    heads[0] = -1;
    heads[1] = 7;
    heads[2] = 42;
    heads[3] = 99;

    const auto matchStateOne = script::evaluateConditionCheckType3(
        makeCondition3(7, 1, 1), nullptr, &heads);
    const auto mismatchStateOne = script::evaluateConditionCheckType3(
        makeCondition3(8, 1, 1), nullptr, &heads);
    const auto matchStateTwo = script::evaluateConditionCheckType3(
        makeCondition3(42, 1, 2), nullptr, &heads);
    const auto noHead = script::evaluateConditionCheckType3(
        makeCondition3(255, 1, 0), nullptr, &heads);

    return expect(matchStateOne == std::optional<bool>{true}
                      && mismatchStateOne == std::optional<bool>{false}
                      && matchStateTwo == std::optional<bool>{true},
                  "subtype 1 compares STATE_DATA mainHeadBaseIndex[state] with payload base value")
        && expect(noHead == std::optional<bool>{false},
                  "subtype 1 compares the native -1 no-head sentinel without indexing BASE_DATA");
}

bool testCondition3SubtypeTwoUsesExactEmptySentinelAndBooleanExpected() {
    script::ScriptEventBasePredicateInputs bases{};
    bases.baseTypeIndices[4] = -1;
    bases.baseTypeIndices[5] = 0;
    bases.baseTypeIndices[6] = 7;

    const auto emptyExpectedEmpty = script::evaluateConditionCheckType3(
        makeCondition3(4, 2, 1), &bases, nullptr);
    const auto occupiedExpectedPresent = script::evaluateConditionCheckType3(
        makeCondition3(5, 2, 0), &bases, nullptr);
    const auto nonEmptyTypeSeven = script::evaluateConditionCheckType3(
        makeCondition3(6, 2, 0), &bases, nullptr);
    const auto emptyExpectedPresent = script::evaluateConditionCheckType3(
        makeCondition3(4, 2, 0), &bases, nullptr);
    const auto expectedTwo = script::evaluateConditionCheckType3(
        makeCondition3(4, 2, 2), &bases, nullptr);
    const auto expected255 = script::evaluateConditionCheckType3(
        makeCondition3(5, 2, 255), &bases, nullptr);

    return expect(emptyExpectedEmpty == std::optional<bool>{true}
                      && occupiedExpectedPresent == std::optional<bool>{true}
                      && nonEmptyTypeSeven == std::optional<bool>{true}
                      && emptyExpectedPresent == std::optional<bool>{false},
                  "subtype 2 tests baseTypeIndex == -1 and compares the resulting empty boolean")
        && expect(expectedTwo == std::optional<bool>{false}
                      && expected255 == std::optional<bool>{false},
                  "subtype-2 expected bytes above one follow the native clamp-to-false branch");
}

bool testCondition3UnknownSignedSubtypeReturnsNativeTrueDefault() {
    const auto unknownPositive = script::evaluateConditionCheckType3(
        makeCondition3(255, 99, 255), nullptr, nullptr);
    const auto unknownNegative = script::evaluateConditionCheckType3(
        makeCondition3(255, 0xFF, 255), nullptr, nullptr);

    return expect(unknownPositive == std::optional<bool>{true}
                      && unknownNegative == std::optional<bool>{true},
                  "unrecognized signed subtype values take the paired ARM native default return true");
}

bool testCondition3UnavailableAndOutOfRangeOwnerInputsDelegate() {
    script::ScriptEventBasePredicateInputs bases{};
    bases.ownerStateIndices[99] = 3;
    bases.baseTypeIndices[99] = -1;
    script::ScriptEventMainHeadBaseIndices heads{};
    heads[0] = -1;

    const auto missingOwner = script::evaluateConditionCheckType3(
        makeCondition3(2, 0, 1), &bases, &heads);
    const auto outOfRangeBase = script::evaluateConditionCheckType3(
        makeCondition3(100, 0, 1), &bases, &heads);
    const auto missingBaseType = script::evaluateConditionCheckType3(
        makeCondition3(2, 2, 1), &bases, &heads);
    const auto outOfRangeState = script::evaluateConditionCheckType3(
        makeCondition3(7, 1, 4), &bases, &heads);
    const auto noHeadSnapshot = script::evaluateConditionCheckType3(
        makeCondition3(7, 1, 1), &bases, nullptr);

    return expect(!missingOwner.has_value()
                      && !outOfRangeBase.has_value()
                      && !missingBaseType.has_value()
                      && !outOfRangeState.has_value()
                      && !noHeadSnapshot.has_value(),
                  "missing owner arrays/values and BASE_DATA[100]/STATE_DATA[4] overflow remain host-delegated")
        && expect(script::evaluateConditionCheckType3(
                      makeCondition3(99, 0, 4), &bases, nullptr) ==
                      std::optional<bool>{true}
                      && script::evaluateConditionCheckType3(
                          makeCondition3(99, 2, 1), &bases, nullptr) ==
                      std::optional<bool>{true},
                  "the final native BASE_DATA index 99 remains a valid array element");
}

bool testCondition3RequiresItsRawAppearanceGateAndNumericCategory() {
    script::ScriptEventBasePredicateInputs bases{};
    bases.ownerStateIndices[0] = 0;
    auto unconditional = makeCondition3(0, 0, 1);
    unconditional[6] = 0;
    auto wrongCategory = makeCondition3(0, 0, 1);
    wrongCategory[7] = 5; // ConditionCheck category, not subtype (+9).

    return expect(!script::evaluateConditionCheckType3(
                      unconditional, &bases, nullptr).has_value()
                      && !script::evaluateConditionCheckType3(
                          wrongCategory, &bases, nullptr).has_value(),
                  "category 3 helper does not override +6 zero or handle other ConditionCheck categories");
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
        testCondition0ResolverUsesConfirmedGameAndMapRouteOwners()
        && testCondition0ImplementsAllSixSignedComparators()
        && testCondition0SecondVariableLookupRequiresByteExactlyOne()
        && testCondition0ReadsSignedBE16AndBE32Operands()
        && testCondition0KnownButUnavailableOwnersDelegateToPredicateHost()
        && testCondition0RequiresItsRawGateAndValidOperator()
        && testCondition2CountsExactItemsInOneStateInventory()
        && testCondition2GlobalSelectorAggregatesAllFourStates()
        && testCondition2UsesStrictGreaterThanAndKnownEmptyInventory()
        && testCondition2MissingOrInvalidInventoryInputsRemainUnavailable()
        && testCondition1ComparesGroupZeroOneAndTwoFlagBits()
        && testCondition1ExpectedHighBitMatchesSetAndClearStates()
        && testCondition1InvalidFlagAddressesUseNativeZeroReturn()
        && testCondition1IsReadOnlyAndNeverRunsPersistenceTail()
        && testCondition5ReadsEntryMaskBitsZeroAndThirtyOne()
        && testCondition5ComparesNativeBitReturnToRawExpectedByte()
        && testCondition5UnknownInputsAndUnprovenShiftRangeDelegate()
        && testCondition4UsesFourStateHeadPresenceAndBothSentinels()
        && testCondition4ClampsNonBooleanExpectedBytesToFalse()
        && testCondition4MissingAndOutOfRangeStateInputsDelegate()
        && testCondition3SubtypeZeroComparesRawOwnerEvenWhenBaseIsEmpty()
        && testCondition3SubtypeOneUsesStateHeadAndTreatsBaseAsComparisonValue()
        && testCondition3SubtypeTwoUsesExactEmptySentinelAndBooleanExpected()
        && testCondition3UnknownSignedSubtypeReturnsNativeTrueDefault()
        && testCondition3UnavailableAndOutOfRangeOwnerInputsDelegate()
        && testCondition3RequiresItsRawAppearanceGateAndNumericCategory()
        && testNonCategoryOneAndUnconditionalDescriptorsDelegate();
    if (!passed) return 1;
    std::cout << "[PASS] 27 Script ConditionCheck predicate groups\n";
}
