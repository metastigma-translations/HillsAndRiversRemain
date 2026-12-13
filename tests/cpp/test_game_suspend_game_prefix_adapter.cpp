#include "../../core/engine/game_suspend_game_prefix_adapter.hpp"

#include <cstddef>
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

game::GameSuspendPayload makePayload(std::int32_t processSelector) {
    std::vector<std::int32_t> words(game::kGameSuspendFixedWordCount, 0);
    words[0] = 1;
    words[1] = 0;
    words[2] = 23;          // A7E0
    words[3] = processSelector; // A844
    words[4] = static_cast<std::int32_t>(0xA5000005u); // A7EC
    words[5] = 4;            // A7F0
    words[6] = -0x1111;      // raw A7F4
    words[7] = 2;            // A7E8
    words[8] = 77;           // A7F8
    words[9] = -0x2222;      // raw A7FC
    words[10] = 1;           // A850
    words[11] = 6;           // Manager BGM
    words[12] = 4;           // normalized A87C projection
    words[13] = -0x3333;     // raw A884
    words[14] = -1;          // A800
    words[15] = 0x102;       // byte A804; low byte is retained
    words[16] = 1234;        // A808[0]
    words[17] = -5678;       // A808[1]
    words[18] = -0x4444;     // raw A624
    words[19] = 1;
    words[20] = 0;
    words[21] = 2;
    words[22] = -1;
    for (std::size_t i = 0; i < 5; ++i) words[23 + i] = 100 + static_cast<std::int32_t>(i);
    words[28] = 345;         // A744
    words[29] = -0x5555;      // A82C
    words[30] = 7;           // A828 nonzero -> 1
    words[31] = -0x6666;     // A84C
    for (std::size_t i = 0; i < 5; ++i) words[32 + i] = 200 + static_cast<std::int32_t>(i);
    for (std::size_t i = 0; i < 10; ++i) words[37 + i] = 300 + static_cast<std::int32_t>(i);

    if (processSelector == game::kGameSuspendResultProcess) {
        words.insert(words.end(), {0, 1, 0, 1});
    } else {
        words.push_back(0);
        words.push_back(0);
        words.push_back(0);
    }
    const auto decoded = game::GameSuspendPayload::decode(
        words.data(), words.size());
    if (!decoded.has_value()) return {};
    return *decoded;
}

bool testGamePrefixDecodesAllKnownPositionsAndPreservesRawWords() {
    const auto payload = makePayload(9);
    engine::GameSuspendGamePrefixStatus status{};
    const auto prefix = engine::decodeGameSuspendGamePrefix(payload, &status);
    if (!expect(prefix.has_value()
                    && status == engine::GameSuspendGamePrefixStatus::success,
                "47-word fixed Game prefix decodes with the native header marker")) {
        return false;
    }

    return expect(prefix->rawWords[0] == 1
                    && prefix->rawWords[1] == 0
                    && prefix->mapIndexA7E0 == 23
                    && prefix->processSelectorA844 == 9
                    && prefix->enteredStateMaskA7EC == 0xA5000005u
                    && prefix->difficultyIndexA7F0 == 4
                    && prefix->rawWordA7F4 == -0x1111
                    && prefix->activeStateIndexA7E8 == 2
                    && prefix->turnCountA7F8 == 77
                    && prefix->rawWordA7FC == -0x2222
                    && prefix->stateLoopGateA850 == 1
                    && prefix->managerBgmSelector == 6
                    && prefix->normalizedWordA87C == 4
                    && prefix->rawWordA884 == -0x3333
                    && prefix->matchArmyIndexA800 == -1
                    && prefix->normalizedByteA804 == 1u
                    && prefix->lossCountersA808 ==
                        std::array<std::int32_t, 2>{{1234, -5678}}
                    && prefix->ruinStateFlagsA810 ==
                        std::array<bool, 4>{{true, false, true, true}}
                    && prefix->rawArrayA814[4] == 104
                    && prefix->turnEndCountdownA744 == 345
                    && prefix->rawWordA82C == -0x5555
                    && prefix->normalizedByteA828 == 1u
                    && prefix->rawWordA84C == -0x6666
                    && prefix->rawArrayA830[4] == 204
                    && prefix->rawArrayA854[9] == 309,
                  "known scalar offsets are mapped and unknown words/arrays remain raw");
}

bool testPreAndPostGameStartPhasesUpdateOnlyOwnedFields() {
    const auto payload = makePayload(9);
    const auto prefix = engine::decodeGameSuspendGamePrefix(payload);
    if (!expect(prefix.has_value(), "valid prefix is available")) return false;

    engine::GameEngineGlobalsSnapshot globals{};
    globals.game.mapIndexA7E0 = -1;
    globals.game.processSelector = 3;
    globals.game.enteredStateMaskA7EC = 0u;
    globals.game.turnCountA7F8 = 12;
    globals.sallyMode.activeStateIndex = 0;
    globals.bombItem.matchArmyIndex = 8;
    globals.bombItem.lossCounters = std::array<std::int32_t, 2>{{8, 9}};
    globals.turnEndCountdownA744 = 10;

    engine::applyGameSuspendPrefixBeforeGameStart(globals, *prefix);
    if (!expect(globals.game.mapIndexA7E0 == std::optional<std::int32_t>{23}
                    && globals.game.processSelector == 9
                    && globals.game.enteredStateMaskA7EC ==
                        std::optional<std::uint32_t>{0u}
                    && globals.game.turnCountA7F8 ==
                        std::optional<std::int32_t>{12},
                "pre-GameStart phase restores map and process only")) {
        return false;
    }

    engine::applyGameSuspendPrefixAfterGameStart(globals, *prefix);
    return expect(globals.game.enteredStateMaskA7EC ==
                        std::optional<std::uint32_t>{0xA5000005u}
                    && globals.game.difficultyIndexA7F0 ==
                        std::optional<std::int32_t>{4}
                    && globals.game.rawWordA7F4 ==
                        std::optional<std::int32_t>{-0x1111}
                    && globals.game.activeStateIndexA7E8 ==
                        std::optional<std::int32_t>{2}
                    && globals.game.turnCountA7F8 ==
                        std::optional<std::int32_t>{77}
                    && globals.game.rawWordA7FC ==
                        std::optional<std::int32_t>{-0x2222}
                    && globals.game.stateLoopGateA850 ==
                        std::optional<std::int32_t>{1}
                    && globals.game.ruinStateFlagsA810 ==
                        std::optional<std::array<bool, 4>>{
                            std::array<bool, 4>{{true, false, true, true}}}
                    && globals.sallyMode.activeStateIndex ==
                        std::optional<std::int32_t>{2}
                    && globals.bombItem.matchArmyIndex ==
                        std::optional<std::int32_t>{-1}
                    && globals.bombItem.lossCounters ==
                        std::optional<std::array<std::int32_t, 2>>{
                            std::array<std::int32_t, 2>{{1234, -5678}}}
                    && globals.turnEndCountdownA744 == 345,
                  "post-GameStart phase updates only existing GameEngine/Bomb/Sally owners");
}

bool testProcessEightResumeOverridesSavedManagerBgm() {
    const auto processNine = engine::decodeGameSuspendGamePrefix(makePayload(9));
    const auto processEight = engine::decodeGameSuspendGamePrefix(makePayload(8));
    if (!expect(processNine.has_value() && processEight.has_value(),
                "both process branches decode")) {
        return false;
    }
    return expect(processNine->bgmSelectorForResume() == 6
                    && processEight->bgmSelectorForResume() == 3,
                  "process 8 substitutes native BGM selector 3; other processes retain Manager value");
}

bool testLeadingLiteralWordsRemainRawAndAreNotTreatedAsVersionFields() {
    auto words = std::vector<std::int32_t>(game::kGameSuspendFixedWordCount, 0);
    words[0] = 99;
    words[1] = -13;
    words[3] = 9;
    words.insert(words.end(), {0, 0, 0});
    const auto payload = game::GameSuspendPayload::decode(
        words.data(), words.size());
    if (!expect(payload.has_value(), "structurally valid payload with arbitrary leading raw words decodes")) {
        return false;
    }
    const auto decoded = engine::decodeGameSuspendGamePrefix(*payload);
    return expect(decoded.has_value()
                    && decoded->rawWords[0] == 99
                    && decoded->rawWords[1] == -13,
                  "the two native save-side literals are retained without invented version validation");
}

} // namespace

int main() {
    const bool success =
        testGamePrefixDecodesAllKnownPositionsAndPreservesRawWords()
        && testPreAndPostGameStartPhasesUpdateOnlyOwnedFields()
        && testProcessEightResumeOverridesSavedManagerBgm()
        && testLeadingLiteralWordsRemainRawAndAreNotTreatedAsVersionFields();
    if (success) {
        std::cout << "[PASS] 4 Game suspend scalar prefix adapter test groups\n";
        return 0;
    }
    return 1;
}
