#include "../../core/script/script_event_runtime.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace hills_and_rivers;

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

void writeBe16(
    script::ScriptEventDescriptorRaw& descriptor,
    std::size_t offset,
    std::uint16_t value) {
    descriptor[offset] = static_cast<std::uint8_t>(value >> 8u);
    descriptor[offset + 1u] = static_cast<std::uint8_t>(value & 0xFFu);
}

void writeBe32(
    script::ScriptEventDescriptorRaw& descriptor,
    std::size_t offset,
    std::uint32_t value) {
    descriptor[offset] = static_cast<std::uint8_t>(value >> 24u);
    descriptor[offset + 1u] = static_cast<std::uint8_t>((value >> 16u) & 0xFFu);
    descriptor[offset + 2u] = static_cast<std::uint8_t>((value >> 8u) & 0xFFu);
    descriptor[offset + 3u] = static_cast<std::uint8_t>(value & 0xFFu);
}

script::ScriptEventDescriptorRaw makeType6FirstOperandCondition(
    std::int32_t slot,
    std::int32_t immediate,
    std::int8_t comparison = 0) {
    script::ScriptEventDescriptorRaw descriptor{};
    descriptor[6] = 1;
    descriptor[7] = 0; // ConditionCheck category 0.
    descriptor[8] = 6; // First GetExpressionVariable type.
    writeBe16(descriptor, 9, static_cast<std::uint16_t>(slot));
    descriptor[11] = static_cast<std::uint8_t>(comparison);
    descriptor[12] = 0; // The second operand is an immediate signed BE32.
    writeBe32(descriptor, 14, static_cast<std::uint32_t>(immediate));
    return descriptor;
}

bool testFreshType6SlotsStayUnknownAndInvalidIndexesReturnNativeZero() {
    script::ScriptExpressionVariableInputs inputs{};
    for (std::size_t slot = 0;
         slot < script::kNativeScriptSubstitutionSlotCount;
         ++slot) {
        if (!expect(!inputs.scriptSubstitutionSlots[slot].has_value(),
                    "fresh Script substitution slot " + std::to_string(slot) +
                        " is unavailable, not zero")) {
            return false;
        }
    }

    return expect(!script::resolveScriptExpressionVariable(6, 0, inputs).has_value()
                      && !script::resolveScriptExpressionVariable(6, 19, inputs).has_value(),
                  "valid but untouched type-6 slots remain unavailable")
        && expect(script::resolveScriptExpressionVariable(6, -1, inputs) ==
                      std::optional<std::int32_t>{0}
                      && script::resolveScriptExpressionVariable(6, 20, inputs) ==
                      std::optional<std::int32_t>{0},
                  "negative and >=20 type-6 indexes use the native zero-return path");
}

bool testType6ReturnsOnlyTheSelectedKnownSignedWord() {
    script::ScriptExpressionVariableInputs inputs{};
    inputs.scriptSubstitutionSlots[0] = -1;
    inputs.scriptSubstitutionSlots[7] =
        std::numeric_limits<std::int32_t>::min();
    inputs.scriptSubstitutionSlots[19] =
        std::numeric_limits<std::int32_t>::max();

    return expect(script::resolveScriptExpressionVariable(6, 0, inputs) ==
                      std::optional<std::int32_t>{-1},
                  "type-6 index zero returns its signed stored value")
        && expect(script::resolveScriptExpressionVariable(6, 7, inputs) ==
                      std::optional<std::int32_t>{
                          std::numeric_limits<std::int32_t>::min()},
                  "type-6 reader preserves INT32_MIN without unsigned conversion")
        && expect(script::resolveScriptExpressionVariable(6, 19, inputs) ==
                      std::optional<std::int32_t>{
                          std::numeric_limits<std::int32_t>::max()},
                  "type-6 reader accepts the final signed slot 19")
        && expect(!script::resolveScriptExpressionVariable(6, 8, inputs).has_value(),
                  "a different untouched slot remains unknown despite neighboring known values");
}

bool testCompleteSuspendVectorRestoresExactlyWords31Through50() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.scriptSubstitutionSlots[0] = -100;
    std::vector<std::int32_t> words(
        script::kNativeScriptSuspendWordCount, 0x55555555);
    for (std::size_t slot = 0;
         slot < script::kNativeScriptSubstitutionSlotCount;
         ++slot) {
        words[script::kNativeScriptSubstitutionSuspendFirstWord + slot] =
            static_cast<std::int32_t>(-700 + static_cast<std::int32_t>(slot * 37u));
    }

    const auto restored =
        script::restoreScriptSubstitutionSlotsFromSuspendVector(snapshot, words);
    if (!expect(restored ==
                    script::ScriptSubstitutionSuspendRestoreStatus::restored,
                "a complete 72-word native Script suspend component restores")) {
        return false;
    }

    for (std::size_t slot = 0;
         slot < script::kNativeScriptSubstitutionSlotCount;
         ++slot) {
        const auto expected =
            words[script::kNativeScriptSubstitutionSuspendFirstWord + slot];
        if (!expect(snapshot.scriptSubstitutionSlots[slot] ==
                        std::optional<std::int32_t>{expected},
                    "suspend slot " + std::to_string(slot) +
                        " is restored from local vector word " +
                        std::to_string(
                            script::kNativeScriptSubstitutionSuspendFirstWord + slot))) {
            return false;
        }
    }

    return true;
}

bool testPartialSuspendVectorCannotPartiallyMarkSlotsKnown() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.scriptSubstitutionSlots[2] = 1234;
    snapshot.scriptSubstitutionSlots[19] = -9876;
    const auto original = snapshot.scriptSubstitutionSlots;

    std::vector<std::int32_t> shortWords(
        script::kNativeScriptSuspendWordCount - 1u, 42);
    const auto shortResult =
        script::restoreScriptSubstitutionSlotsFromSuspendVector(snapshot, shortWords);

    std::vector<std::int32_t> longWords(
        script::kNativeScriptSuspendWordCount + 1u, 43);
    const auto longResult =
        script::restoreScriptSubstitutionSlotsFromSuspendVector(snapshot, longWords);

    return expect(shortResult ==
                      script::ScriptSubstitutionSuspendRestoreStatus::invalid_suspend_vector_size
                      && longResult ==
                      script::ScriptSubstitutionSuspendRestoreStatus::invalid_suspend_vector_size,
                  "both truncated and oversized Script vectors are rejected")
        && expect(snapshot.scriptSubstitutionSlots == original,
                  "invalid suspend input leaves every value and known/unknown bit unchanged");
}

bool testGameSnapshotCopyPreservesPartialKnownMask() {
    script::ScriptEventRuntimeSnapshot original{};
    original.scriptSubstitutionSlots[1] = -12;
    original.scriptSubstitutionSlots[18] = 0;
    const auto copied = original;

    return expect(copied.scriptSubstitutionSlots == original.scriptSubstitutionSlots,
                  "Script snapshot copy preserves known values including known zero")
        && expect(!copied.scriptSubstitutionSlots[0].has_value()
                      && !copied.scriptSubstitutionSlots[19].has_value(),
                  "Script snapshot copy preserves untouched slots as unavailable");
}

bool testConditionType0UsesType6ForTheFirstOperand() {
    script::ScriptExpressionVariableInputs inputs{};
    inputs.scriptSubstitutionSlots[4] = -125;

    const auto equal = script::evaluateConditionCheckType0(
        makeType6FirstOperandCondition(4, -125), &inputs);
    const auto notEqual = script::evaluateConditionCheckType0(
        makeType6FirstOperandCondition(4, -124, 1), &inputs);
    const auto missing = script::evaluateConditionCheckType0(
        makeType6FirstOperandCondition(5, 0), &inputs);

    return expect(equal == std::optional<bool>{true}
                      && notEqual == std::optional<bool>{true},
                  "ConditionCheck category 0 resolves a known Script +0x78 value as signed int32")
        && expect(!missing.has_value(),
                  "ConditionCheck category 0 keeps an untouched type-6 source unavailable for host fallback");
}

bool testConditionType0UsesType6ForTheSecondOperand() {
    script::ScriptExpressionVariableInputs inputs{};
    inputs.turnCountA7F8 = 77;
    inputs.scriptSubstitutionSlots[3] = 77;

    auto descriptor = script::ScriptEventDescriptorRaw{};
    descriptor[6] = 1;
    descriptor[7] = 0;
    descriptor[8] = 0; // type 0, argument 1 => turn count.
    writeBe16(descriptor, 9, 1);
    descriptor[11] = 0; // equality.
    descriptor[12] = 1; // Enable second GetExpressionVariable.
    descriptor[13] = 6; // type-6 source.
    writeBe32(descriptor, 14, 3); // slot index 3.

    const auto matched =
        script::evaluateConditionCheckType0(descriptor, &inputs);
    inputs.scriptSubstitutionSlots[3] = 76;
    const auto mismatched =
        script::evaluateConditionCheckType0(descriptor, &inputs);
    inputs.scriptSubstitutionSlots[3].reset();
    const auto unavailable =
        script::evaluateConditionCheckType0(descriptor, &inputs);

    return expect(matched == std::optional<bool>{true}
                      && mismatched == std::optional<bool>{false},
                  "second expression operand can read Script type-6 slot with signed comparison")
        && expect(!unavailable.has_value(),
                  "unknown second type-6 operand remains unavailable instead of becoming zero");
}

} // namespace

int main() {
    const bool passed =
        testFreshType6SlotsStayUnknownAndInvalidIndexesReturnNativeZero()
        && testType6ReturnsOnlyTheSelectedKnownSignedWord()
        && testCompleteSuspendVectorRestoresExactlyWords31Through50()
        && testPartialSuspendVectorCannotPartiallyMarkSlotsKnown()
        && testGameSnapshotCopyPreservesPartialKnownMask()
        && testConditionType0UsesType6ForTheFirstOperand()
        && testConditionType0UsesType6ForTheSecondOperand();
    if (!passed) return 1;
    std::cout << "[PASS] 7 Script type-6 substitution reader/suspend groups\n";
}
