#include "../../core/game/game_suspend_result_projection.hpp"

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

game::GameSuspendPayload makePayload(
    std::int32_t process,
    const std::array<std::int32_t, 4>& resultWords) {
    std::vector<std::int32_t> words(game::kGameSuspendFixedWordCount, 0);
    words[3] = process;
    if (process == game::kGameSuspendResultProcess) {
        words.insert(words.end(), resultWords.begin(), resultWords.end());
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

bool testProcess18ResultWordsMapToNativeFields() {
    const auto payload = makePayload(
        game::kGameSuspendResultProcess, {{-1234567, 2, -1, 7}});
    game::GameSuspendResultProjectionStatus status{};
    const auto projection =
        game::decodeGameSuspendResultProjection(payload, &status);
    if (!expect(projection.has_value()
                    && status == game::GameSuspendResultProjectionStatus::success,
                "process-18 Result[4] component produces a typed projection")) {
        return false;
    }

    return expect(projection->rawWords ==
                        std::array<std::int32_t, 4>{{-1234567, 2, -1, 7}}
                    && projection->preSuspendSaveValueC74 == -1234567
                    && projection->saveFlagC94
                    && projection->setThreeResultFlagsC80C88C89
                    && projection->resultFlagC9C,
                  "all four words map to their native Result restore destinations with byte normalization");
}

bool testZeroThirdWordMeansDoNotSetButAlsoDoNotClearThreeFlags() {
    const auto payload = makePayload(
        game::kGameSuspendResultProcess, {{55, 0, 0, -4}});
    const auto projection = game::decodeGameSuspendResultProjection(payload);
    if (!expect(projection.has_value(), "zero-flag Result projection decodes")) {
        return false;
    }

    return expect(!projection->saveFlagC94
                    && !projection->setThreeResultFlagsC80C88C89
                    && projection->resultFlagC9C
                    && projection->rawWords[2] == 0,
                  "zero third word encodes no write to C80/C88/C89 rather than a clear operation");
}

bool testNon18BranchHasNoResultProjection() {
    const auto payload = makePayload(9, {{1, 1, 1, 1}});
    game::GameSuspendResultProjectionStatus status{};
    const auto projection = game::decodeGameSuspendResultProjection(payload, &status);
    return expect(!projection.has_value()
                    && status ==
                        game::GameSuspendResultProjectionStatus::result_component_not_present,
                  "non-18 EventText/OverrideMap branch cannot be mistaken for Result state");
}

} // namespace

int main() {
    const bool success =
        testProcess18ResultWordsMapToNativeFields()
        && testZeroThirdWordMeansDoNotSetButAlsoDoNotClearThreeFlags()
        && testNon18BranchHasNoResultProjection();
    if (success) {
        std::cout << "[PASS] 3 Result suspend projection test groups\n";
        return 0;
    }
    return 1;
}
