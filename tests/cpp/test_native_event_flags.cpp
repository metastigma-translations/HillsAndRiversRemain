#include "../../core/events/native_event_flags.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <string>

using namespace hills_and_rivers::events;

namespace {
bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

bool testCapacitiesAndNativeOperations() {
    EventFlagState state{};
    const auto set = executeEventFlag(state, 0, 7, 1);
    const auto checkSet = executeEventFlag(state, 0, 7, 3);
    const auto toggle = executeEventFlag(state, 0, 7, 2);
    const auto clear = executeEventFlag(state, 0, 7, 0);
    const auto checkClear = executeEventFlag(state, 0, 7, 3);

    return expect(kEventFlagWordCounts == std::array<std::size_t, 3>{{8, 1, 16}} &&
                      kEventFlagBitCounts == std::array<std::size_t, 3>{{256, 32, 512}},
                  "native group capacities are 256, 32 and 512 bits")
        && expect(set.validAddress && set.mutationApplied && set.stateChanged &&
                      set.nativeReturnValue == 0,
                  "operation 1 sets a clear bit and returns zero")
        && expect(checkSet.nativeReturnValue == 1 && !checkSet.requiresSkipSave,
                  "operation 3 returns one for a set bit")
        && expect(toggle.stateChanged && state.group0[0] == 0,
                  "operation 2 toggles the selected bit")
        && expect(clear.mutationApplied && !clear.stateChanged,
                  "operation 0 clears an already-clear bit")
        && expect(checkClear.nativeReturnValue == 0,
                  "operation 3 returns zero for a clear bit");
}

bool testGroupsAreIndependentAndWordIndexingIsCorrect() {
    EventFlagState state{};
    const auto g0 = executeEventFlag(state, 0, 31, 1);
    const auto g1 = executeEventFlag(state, 1, 31, 1);
    const auto g2a = executeEventFlag(state, 2, 31, 1);
    const auto g2b = executeEventFlag(state, 2, 32, 1);
    return expect(g0.mutationApplied && g1.mutationApplied &&
                      g2a.mutationApplied && g2b.mutationApplied,
                  "all group/bit writes are accepted")
        && expect(state.group0[0] == 0x80000000u &&
                      state.group1[0] == 0x80000000u &&
                      state.group2[0] == 0x80000000u && state.group2[1] == 1u,
                  "groups are independent and bit 32 moves to the next word")
        && expect(executeEventFlag(state, 0, 31, 3).nativeReturnValue == 1 &&
                      executeEventFlag(state, 1, 31, 3).nativeReturnValue == 1 &&
                      executeEventFlag(state, 2, 31, 3).nativeReturnValue == 1 &&
                      executeEventFlag(state, 2, 32, 3).nativeReturnValue == 1,
                  "all four bits can be read back");
}

bool testLastValidBitAndBoundsRejection() {
    EventFlagState state{};
    const auto g0 = executeEventFlag(state, 0, 255, 1);
    const auto g1 = executeEventFlag(state, 1, 31, 1);
    const auto g2 = executeEventFlag(state, 2, 511, 1);
    const auto badGroup = executeEventFlag(state, 3, 0, 1);
    const auto badNegativeGroup = executeEventFlag(state, -1, 0, 1);
    const auto badNegativeIndex = executeEventFlag(state, 0, -1, 1);
    const auto badG0 = executeEventFlag(state, 0, 256, 1);
    const auto badG1 = executeEventFlag(state, 1, 32, 1);
    const auto badG2 = executeEventFlag(state, 2, 512, 1);
    return expect(g0.validAddress && state.group0[7] == 0x80000000u,
                  "group 0 accepts bit 255")
        && expect(g1.validAddress && state.group1[0] == 0x80000000u,
                  "group 1 accepts bit 31")
        && expect(g2.validAddress && state.group2[15] == 0x80000000u,
                  "group 2 accepts bit 511")
        && expect(!badGroup.validAddress && !badNegativeGroup.validAddress &&
                      !badNegativeIndex.validAddress,
                  "invalid group and negative index inputs are rejected")
        && expect(!badG0.validAddress && !badG1.validAddress && !badG2.validAddress,
                  "each group rejects its first out-of-range bit");
}

bool testGroupTwoSkipPersistenceContract() {
    EventFlagState state{};
    const auto clear = executeEventFlag(state, 2, 9, 0);
    const auto set = executeEventFlag(state, 2, 9, 1);
    const auto toggle = executeEventFlag(state, 2, 9, 2);
    const auto check = executeEventFlag(state, 2, 9, 3);
    const auto group0 = executeEventFlag(state, 0, 9, 1);
    const auto group1 = executeEventFlag(state, 1, 9, 1);
    return expect(clear.requiresSkipSave && set.requiresSkipSave && toggle.requiresSkipSave,
                  "group 2 mutation paths request SaveData::Skip persistence")
        && expect(!check.requiresSkipSave,
                  "group 2 check path does not request persistence")
        && expect(!group0.requiresSkipSave && !group1.requiresSkipSave,
                  "group 0 and group 1 mutations do not use the group-2 save tail");
}

bool testUnsupportedOperationMatchesNativeCommonTail() {
    EventFlagState state{};
    const auto group2 = executeEventFlag(state, 2, 3, 4);
    const auto negative = executeEventFlag(state, 2, 4, -1);
    const auto group0 = executeEventFlag(state, 0, 3, 4);
    return expect(group2.validAddress && !group2.recognizedOperation &&
                      !group2.mutationApplied && group2.nativeReturnValue == 0 &&
                      group2.requiresSkipSave,
                  "unsupported group-2 operation does not mutate but reaches save tail")
        && expect(negative.validAddress && negative.requiresSkipSave,
                  "signed negative non-check operation also reaches group-2 save tail")
        && expect(group0.validAddress && !group0.requiresSkipSave,
                  "unsupported group-0 operation does not request Skip persistence");
}
} // namespace

int main() {
    const bool passed =
        testCapacitiesAndNativeOperations()
        && testGroupsAreIndependentAndWordIndexingIsCorrect()
        && testLastValidBitAndBoundsRejection()
        && testGroupTwoSkipPersistenceContract()
        && testUnsupportedOperationMatchesNativeCommonTail();
    if (!passed) return 1;
    std::cout << "[PASS] 5 native event flag tests\n";
    return 0;
}
