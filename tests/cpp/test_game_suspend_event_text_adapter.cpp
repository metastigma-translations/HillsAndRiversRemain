#include "../../core/script/game_suspend_event_text_adapter.hpp"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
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
    const std::vector<script::NativeEventDataRecord>& records) {
    std::vector<std::int32_t> words(game::kGameSuspendFixedWordCount, 0);
    words[3] = 9;
    words.push_back(static_cast<std::int32_t>(
        records.size() * script::kNativeEventDataWordCount));
    for (const auto& record : records) {
        words.insert(words.end(), record.begin(), record.end());
    }
    words.push_back(0); // empty first OverrideMap coordinate stream
    words.push_back(0); // empty second OverrideMap coordinate stream
    const auto decoded = game::GameSuspendPayload::decode(
        words.data(), words.size());
    if (!decoded.has_value()) return {};
    return *decoded;
}

game::GameSuspendPayload makeProcess18Payload() {
    std::vector<std::int32_t> words(game::kGameSuspendFixedWordCount, 0);
    words[3] = game::kGameSuspendResultProcess;
    words.insert(words.end(), {7, 1, 0, 1});
    const auto decoded = game::GameSuspendPayload::decode(
        words.data(), words.size());
    if (!decoded.has_value()) return {};
    return *decoded;
}

bool testNon18EventTextRecordsRestoreLosslessly() {
    const std::vector<script::NativeEventDataRecord> expected{{
        {{0x101, 0x202, 0x303, 0x404}},
        {{-1, 0x55667788, -1234567, 0x7FFFFFFF}},
        {{0, 0, 0, 0}}
    }};
    const auto payload = makeNon18Payload(expected);
    script::ScriptEventTextSnapshot snapshot{};
    snapshot.records = {{{9, 8, 7, 6}}};
    snapshot.modeSelector = 1;
    snapshot.mapIndex = 23;
    snapshot.currentRecordCursor = 7u;
    snapshot.cachedWords = {{-10, -20, -30, -40}};
    snapshot.cachedNameFaceKey = 91;
    snapshot.skipable = true;

    const auto status =
        script::restoreEventTextRecordsFromGameSuspendPayload(snapshot, payload);

    return expect(status == script::GameSuspendEventTextRestoreStatus::restored
                    && snapshot.records == expected
                    && snapshot.modeSelector == std::optional<std::int32_t>{1}
                    && snapshot.mapIndex == std::optional<std::int32_t>{23}
                    && snapshot.currentRecordCursor == std::optional<std::size_t>{7u}
                    && snapshot.cachedWords ==
                        script::NativeEventDataRecord{{-10, -20, -30, -40}}
                    && snapshot.cachedNameFaceKey == 91
                    && snapshot.skipable,
                  "non-18 EventText restores all four raw words per record without changing metadata");
}

bool testEmptyEventTextVectorRestoresAsEmpty() {
    const auto payload = makeNon18Payload({});
    script::ScriptEventTextSnapshot snapshot{};
    snapshot.records = {{{1, 2, 3, 4}}};
    snapshot.currentRecordCursor = 1u;
    snapshot.mapIndex = 29;

    const auto status =
        script::restoreEventTextRecordsFromGameSuspendPayload(snapshot, payload);

    return expect(status == script::GameSuspendEventTextRestoreStatus::restored
                    && snapshot.records.empty()
                    && snapshot.currentRecordCursor ==
                        std::optional<std::size_t>{1u}
                    && snapshot.mapIndex == std::optional<std::int32_t>{29},
                  "zero-record EventText snapshot clears only the records vector");
}

bool testProcess18ResultBranchDoesNotTouchEventText() {
    const auto payload = makeProcess18Payload();
    script::ScriptEventTextSnapshot snapshot{};
    snapshot.records = {{{4, 3, 2, 1}}};
    snapshot.modeSelector = 5;
    snapshot.mapIndex = 12;

    const auto status =
        script::restoreEventTextRecordsFromGameSuspendPayload(snapshot, payload);

    return expect(status ==
                    script::GameSuspendEventTextRestoreStatus::result_branch_has_no_event_text
                    && snapshot.records ==
                        std::vector<script::NativeEventDataRecord>{
                            script::NativeEventDataRecord{{4, 3, 2, 1}}}
                    && snapshot.modeSelector == std::optional<std::int32_t>{5}
                    && snapshot.mapIndex == std::optional<std::int32_t>{12},
                  "process 18 keeps the embedded Result branch exclusive from EventText");
}

} // namespace

int main() {
    const bool success =
        testNon18EventTextRecordsRestoreLosslessly()
        && testEmptyEventTextVectorRestoresAsEmpty()
        && testProcess18ResultBranchDoesNotTouchEventText();
    if (success) {
        std::cout << "[PASS] 3 EventText suspend payload adapter test groups\n";
        return 0;
    }
    return 1;
}
