#include "../../core/game/game_suspend_override_map_adapter.hpp"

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

game::GameSuspendPayload makeNon18Payload(
    const std::vector<game::OverrideMapCoordinate>& first,
    const std::vector<game::OverrideMapCoordinate>& second) {
    std::vector<std::int32_t> words(game::kGameSuspendFixedWordCount, 0);
    words[3] = 9;
    words.push_back(static_cast<std::int32_t>(4u * 1u)); // one EventText record
    words.insert(words.end(), {0x101, 0x202, 0x303, 0x404});
    words.push_back(static_cast<std::int32_t>(first.size() * 2u));
    for (const auto& pair : first) {
        words.push_back(pair[0]);
        words.push_back(pair[1]);
    }
    words.push_back(static_cast<std::int32_t>(second.size() * 2u));
    for (const auto& pair : second) {
        words.push_back(pair[0]);
        words.push_back(pair[1]);
    }
    const auto decoded = game::GameSuspendPayload::decode(
        words.data(), words.size());
    if (!decoded.has_value()) return {};
    return *decoded;
}

game::GameSuspendPayload makeProcess18Payload() {
    std::vector<std::int32_t> words(game::kGameSuspendFixedWordCount, 0);
    words[3] = game::kGameSuspendResultProcess;
    words.insert(words.end(), {0, 0, 0, 0});
    const auto decoded = game::GameSuspendPayload::decode(
        words.data(), words.size());
    if (!decoded.has_value()) return {};
    return *decoded;
}

bool testBothOverrideMapStreamsRestoreAsIndependentPairs() {
    const std::vector<game::OverrideMapCoordinate> first{{
        {{-1, 0}}, {{10, -20}}, {{0x12345678, -987654321}}
    }};
    const std::vector<game::OverrideMapCoordinate> second{{
        {{7, 9}}, {{-7, -9}}
    }};
    const auto payload = makeNon18Payload(first, second);

    game::GameSuspendOverrideMapSnapshot snapshot{};
    snapshot.first = {{{88, 99}}};
    snapshot.second = {{{66, 77}}};

    const auto status =
        game::restoreOverrideMapSnapshotFromGameSuspendPayload(snapshot, payload);

    return expect(status == game::GameSuspendOverrideMapRestoreStatus::restored
                    && snapshot.first == first
                    && snapshot.second == second
                    && snapshot.first.size() == 3u
                    && snapshot.second.size() == 2u,
                  "two separately counted OverrideMap streams preserve exact signed coordinate pairs");
}

bool testEmptyOverrideMapStreamsRestoreAsEmpty() {
    const auto payload = makeNon18Payload({}, {});
    game::GameSuspendOverrideMapSnapshot snapshot{};
    snapshot.first = {{{1, 2}}};
    snapshot.second = {{{3, 4}}};

    const auto status =
        game::restoreOverrideMapSnapshotFromGameSuspendPayload(snapshot, payload);

    return expect(status == game::GameSuspendOverrideMapRestoreStatus::restored
                    && snapshot.first.empty()
                    && snapshot.second.empty(),
                  "zero-length OverrideMap streams clear both vectors independently");
}

bool testProcess18ResultBranchHasNoOverrideMap() {
    const auto payload = makeProcess18Payload();
    game::GameSuspendOverrideMapSnapshot snapshot{};
    snapshot.first = {{{1, 2}}};
    snapshot.second = {{{3, 4}}};

    const auto status =
        game::restoreOverrideMapSnapshotFromGameSuspendPayload(snapshot, payload);

    return expect(status ==
                    game::GameSuspendOverrideMapRestoreStatus::result_branch_has_no_override_map
                    && snapshot.first ==
                        std::vector<game::OverrideMapCoordinate>{
                            game::OverrideMapCoordinate{{1, 2}}}
                    && snapshot.second ==
                        std::vector<game::OverrideMapCoordinate>{
                            game::OverrideMapCoordinate{{3, 4}}},
                  "process 18 keeps the mutually exclusive Result branch and leaves existing OverrideMap data untouched");
}

} // namespace

int main() {
    const bool success =
        testBothOverrideMapStreamsRestoreAsIndependentPairs()
        && testEmptyOverrideMapStreamsRestoreAsEmpty()
        && testProcess18ResultBranchHasNoOverrideMap();
    if (success) {
        std::cout << "[PASS] 3 OverrideMap suspend payload adapter test groups\n";
        return 0;
    }
    return 1;
}
