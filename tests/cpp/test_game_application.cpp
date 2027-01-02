#include "../../platform/sdl3/game_application.hpp"
#include "../../platform/sdl3/free_map_view_host.hpp"
#include "../../platform/sdl3/save_data_skip_file_store.hpp"
#include "../../platform/sdl3/audio_volume_preference_store.hpp"
#include "../../core/game/native_base_cursor_effect.hpp"
#include "../../core/game/story_campaign_progression.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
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

bool testStoryCampaignResultAcknowledgementRoutes() {
    using game::StoryCampaignResultAction;
    return expect(
            game::resolveStoryCampaignResultAction(true, false, 0, 10) ==
                StoryCampaignResultAction::next_stage,
            "a Story victory before the final section requests the next stage")
        && expect(
            game::resolveStoryCampaignResultAction(true, false, 8, 10) ==
                StoryCampaignResultAction::next_stage,
            "stage index 8 still advances to the tenth Story section")
        && expect(
            game::resolveStoryCampaignResultAction(true, true, 9, 10) ==
                StoryCampaignResultAction::campaign_complete,
            "native Congraturation acknowledgement finishes the campaign")
        && expect(
            game::resolveStoryCampaignResultAction(true, false, 9, 10) ==
                StoryCampaignResultAction::show_congratulations,
            "the last Story result enters native process 21 before campaign exit")
        && expect(
            game::resolveStoryCampaignResultAction(false, false, 3, 10) ==
                StoryCampaignResultAction::exit_after_result,
            "GameOver acknowledgement exits without advancing the campaign")
        && expect(
            game::resolveStoryCampaignResultAction(true, false, 10, 10) ==
                StoryCampaignResultAction::invalid_stage,
            "an invalid Story stage is never used to construct the next map");
}

struct RecordingServices final : platform::sdl3::GamePlatformServices {
    std::vector<std::string>& calls;

    explicit RecordingServices(std::vector<std::string>& log) : calls(log) {}

    void onPlatformEvent(const platform::sdl3::PlatformEvent&) override {
        calls.push_back("platform.event");
    }
    void cancelTransientInput() override { calls.push_back("platform.cancel"); }
    void onSurfaceRestored(SDL_Window*) override { calls.push_back("platform.restore"); }
};

struct RecordingManagerHost final : engine::ManagerRuntimeHost {
    std::vector<std::string>& calls;

    explicit RecordingManagerHost(std::vector<std::string>& log) : calls(log) {}

    void startChangeScene(engine::ManagerRuntime&, std::int32_t sceneId) override {
        calls.push_back("manager.transition:" + std::to_string(sceneId));
    }
    void updateFps() override { calls.push_back("manager.fps"); }
};

struct RecordingAppearanceHost final
    : script::ScriptEventPredicateHost {
    std::vector<std::optional<bool>> results;
    mutable std::vector<std::size_t> calls;

    [[nodiscard]] std::optional<bool> isEventAppearing(
        std::size_t eventIndex,
        const script::ScriptEventDescriptorState& descriptor) const override {
        calls.push_back(eventIndex);
        if (!descriptor.rawDescriptorBytes.has_value() ||
            eventIndex >= results.size()) {
            return std::nullopt;
        }
        return results[eventIndex];
    }

    [[nodiscard]] std::optional<bool> checkOtherEventPredicate(
        std::size_t,
        const script::ScriptEventDescriptorState&,
        const script::ScriptEventCheckRequest&) const override {
        return std::nullopt;
    }
};

struct RecordingGameHost final : engine::GameEngineHost {
    std::vector<std::string>& calls;
    script::ScriptEventPredicateHost* appearanceHost{nullptr};
    std::optional<std::uint32_t> enteredStateMask{};
    std::optional<game::NativeStateDataSnapshot> nativeStateDataSnapshot{};
    std::optional<game::CompleteNativeBaseDataSnapshot> nativeBaseDataSnapshot{};
    std::optional<game::NativeArmyDataSnapshot> nativeArmyDataSnapshot{};
    std::optional<game::SallyModeRawFields> initialSallyModeRawFields{};
    std::optional<std::array<bool, 4>> ruinStateFlags{};
    std::optional<std::int32_t> initialScriptTimerValue{};

    explicit RecordingGameHost(std::vector<std::string>& log) : calls(log) {}

    script::ScriptEventPredicateHost* scriptEventPredicateHost() override {
        return appearanceHost;
    }
    std::optional<std::uint32_t> scriptEnteredStateMaskA7EC() const override {
        return enteredStateMask;
    }
    std::optional<game::NativeStateDataSnapshot>
    scriptInitialStateDataSnapshot() const override {
        return nativeStateDataSnapshot;
    }
    std::optional<game::CompleteNativeBaseDataSnapshot>
    scriptInitialBaseDataSnapshot() const override {
        return nativeBaseDataSnapshot;
    }
    std::optional<game::NativeArmyDataSnapshot>
    scriptInitialArmyDataSnapshot() const override {
        return nativeArmyDataSnapshot;
    }
    std::optional<game::SallyModeRawFields>
    scriptInitialSallyModeRawFields() const override {
        return initialSallyModeRawFields;
    }
    std::optional<std::array<bool, 4>>
    scriptRuinStateFlagsA810() const override {
        return ruinStateFlags;
    }
    std::optional<std::int32_t>
    scriptInitialTimerValueA714() const override {
        return initialScriptTimerValue;
    }

    void updateFlagAnimation() override { calls.push_back("game.flags"); }
    bool updateDialog() override {
        calls.push_back("game.dialog");
        return false;
    }
    void loadMapTexture() override { calls.push_back("game.texture"); }
    void updateStartAnimation() override { calls.push_back("game.start"); }
    void eventCtrl() override { calls.push_back("game.event"); }
    bool scriptIsRunning() const override {
        const_cast<RecordingGameHost*>(this)->calls.push_back("game.script");
        return false;
    }
    void drawCurrentScene() override { calls.push_back("game.draw"); }
};

bool callsAre(const std::vector<std::string>& actual,
              std::initializer_list<const char*> expected) {
    if (actual.size() != expected.size()) return false;
    std::size_t i = 0;
    for (const char* item : expected) {
        if (actual[i++] != item) return false;
    }
    return true;
}

void writeBe16(std::vector<std::uint8_t>& bytes,
               std::size_t offset, std::uint16_t value) {
    bytes[offset] = static_cast<std::uint8_t>(value >> 8u);
    bytes[offset + 1] = static_cast<std::uint8_t>(value);
}

void writeBe32(std::vector<std::uint8_t>& bytes,
               std::size_t offset, std::uint32_t value) {
    bytes[offset] = static_cast<std::uint8_t>(value >> 24u);
    bytes[offset + 1] = static_cast<std::uint8_t>(value >> 16u);
    bytes[offset + 2] = static_cast<std::uint8_t>(value >> 8u);
    bytes[offset + 3] = static_cast<std::uint8_t>(value);
}

std::vector<std::uint8_t> makeFreeMapSection(
    std::size_t mapId,
    bool seedTeamIndexes,
    std::uint8_t eventType = 4,
    std::uint8_t appearanceCondition = 0,
    std::uint8_t conditionType = 0,
    std::uint8_t conditionIndex = 0,
    std::uint8_t conditionExpected = 0,
    std::array<std::int8_t, game::kStateCount> headBaseSeeds = {{5, 7, 9, 11}},
    std::uint8_t conditionThreshold = 0,
    std::uint8_t expressionOperator = 0,
    std::int32_t expressionImmediate = 0,
    std::uint8_t eventCount = 1,
    std::optional<std::uint8_t> secondEventType = std::nullopt) {
    constexpr std::uint8_t extentWidth = 2;
    constexpr std::uint8_t extentHeight = 1;
    constexpr std::size_t spanSize =
        static_cast<std::size_t>(extentWidth) * extentHeight * 2u;
    const std::size_t controlOffset =
        resources::kFreeMapSkippedSpanStart + spanSize * 2u;
    std::vector<std::uint8_t> eventTail;
    for (std::size_t i = 0; i < 0x15u; ++i) {
        eventTail.push_back(0); // 21 empty mode-prefix entries
    }
    eventTail.resize(eventTail.size() + 256u * 2u, 0); // 256 zero BE16 deltas
    eventTail.push_back(eventCount);
    const auto immediate = static_cast<std::uint32_t>(expressionImmediate);
    for (std::size_t eventIndex = 0; eventIndex < eventCount; ++eventIndex) {
        std::vector<std::uint8_t> eventDescriptor(30u, 0);
        eventDescriptor[1] =
            eventIndex == 1u && secondEventType.has_value()
                ? *secondEventType : eventType;
        eventDescriptor[6] = appearanceCondition;
        eventDescriptor[7] = conditionType;
        eventDescriptor[8] = conditionIndex;
        eventDescriptor[9] = conditionExpected;
        eventDescriptor[10] = conditionThreshold;
        eventDescriptor[11] = expressionOperator;
        eventDescriptor[14] = static_cast<std::uint8_t>(immediate >> 24u);
        eventDescriptor[15] = static_cast<std::uint8_t>((immediate >> 16u) & 0xFFu);
        eventDescriptor[16] = static_cast<std::uint8_t>((immediate >> 8u) & 0xFFu);
        eventDescriptor[17] = static_cast<std::uint8_t>(immediate & 0xFFu);
        eventDescriptor[18] = 0;
        eventTail.insert(
            eventTail.end(), eventDescriptor.begin(), eventDescriptor.end());

        // Keep the first descriptor's original opaque command fixture.
        // The extra descriptors are valid zero-command records so this helper
        // can model many event indexes inside the one section actually loaded.
        if (eventIndex == 0u) {
            eventTail.push_back(0);
            eventTail.push_back(1); // one nested command
            eventTail.push_back(0x2A); // command marker
            eventTail.push_back(3); // signed command payload length
            eventTail.push_back(static_cast<std::uint8_t>(mapId));
            eventTail.push_back(0xEE);
            eventTail.push_back(0xB7);
        } else {
            eventTail.push_back(0);
            eventTail.push_back(0); // zero nested commands
        }
    }
    std::vector<std::uint8_t> bytes(controlOffset + 1u + eventTail.size(), 0);

    for (std::size_t index = 0; index < resources::kFreeMapBaseDataCount; ++index) {
        bytes[resources::kFreeMapBaseDataOffset +
              index * resources::kFreeMapBaseDataRecordSize] = 0xFF;
    }

    bytes[0] = 0x31;
    bytes[7] = 1;
    bytes[8] = 3;
    bytes[9] = 3;
    bytes[10] = 7;
    bytes[11] = seedTeamIndexes ? 0x04u : 0u;
    for (std::size_t stateIndex = 0;
         stateIndex < headBaseSeeds.size();
         ++stateIndex) {
        bytes[25 + stateIndex] =
            static_cast<std::uint8_t>(headBaseSeeds[stateIndex]);
    }

    const std::size_t baseOffset =
        resources::kFreeMapBaseDataOffset + 7u * resources::kFreeMapBaseDataRecordSize;
    bytes[baseOffset] = 3;       // base type
    bytes[baseOffset + 1] = 2;   // owner state
    bytes[baseOffset + 2] = 24;  // neutral soldier count
    bytes[baseOffset + 3] = 8;   // neighbor slot zero
    bytes[baseOffset + 7] = 0x40; // direction zero passability = 1

    bytes[resources::kFreeMapBaseDataEnd] = extentWidth;
    bytes[resources::kFreeMapBaseDataEnd + 1] = extentHeight;
    bytes[resources::kFreeMapSkippedSpanStart] = 0xA1;
    bytes[resources::kFreeMapSkippedSpanStart + 1] = 0xA2;
    bytes[resources::kFreeMapSkippedSpanStart + spanSize] = 0xB1;
    bytes[resources::kFreeMapSkippedSpanStart + spanSize + 1] = 0xB2;
    bytes[controlOffset] = 0x15;
    std::copy(eventTail.begin(), eventTail.end(),
              bytes.begin() + static_cast<std::ptrdiff_t>(controlOffset + 1u));
    return bytes;
}

game::CompleteNativeBaseDataSnapshot makeNativeBaseDataSnapshot() {
    game::CompleteNativeBaseDataSnapshot snapshot{};
    for (auto& record : snapshot) {
        game::base_data_native_snapshot_detail::writeSignedByte(record, 0x00, 0);
        game::base_data_native_snapshot_detail::writeSignedByte(record, 0x04, -1);
        for (std::size_t direction = 0; direction < 4; ++direction) {
            game::base_data_native_snapshot_detail::writeUInt32LE(
                record, 0x34u + direction * 4u, 0);
            game::base_data_native_snapshot_detail::writeUInt32LE(
                record, 0x44u + direction * 4u, 0);
        }
        for (std::size_t drop = 0; drop < 3; ++drop) {
            game::base_data_native_snapshot_detail::writeUInt32LE(
                record, 0x64u + drop * 4u, 0);
            game::base_data_native_snapshot_detail::writeUInt32LE(
                record, 0x70u + drop * 4u, 0);
        }
    }

    auto& selected = snapshot[7];
    game::base_data_native_snapshot_detail::writeSignedByte(selected, 0x00, 3);
    game::base_data_native_snapshot_detail::writeSignedByte(selected, 0x04, 2);
    for (std::size_t slot = 0; slot < 5; ++slot) {
        game::base_data_native_snapshot_detail::writeUInt32LE(
            selected, 0x08u + slot * 4u,
            static_cast<std::uint32_t>((slot + 1u) * 10u));
    }
    return snapshot;
}
    
game::CompleteNativeBaseDataSnapshot makeMap32BattleCaptureBaseDataSnapshot() {
    using namespace game::base_data_native_snapshot_detail;
    game::CompleteNativeBaseDataSnapshot snapshot{};
    for (auto& base : snapshot) {
        writeSignedByte(base, kTypeIndexOffset, -1);
        writeSignedByte(base, kOwnerStateIndexOffset, -1);
        writeInt32LE(base, kBattleAttackerStateOffset, -1);
        writeInt32LE(base, kRawBattleWordOffset, 0);
        writeUInt32LE(base, kItemDropGuardOffset, 0u);
        for (std::size_t slot = 0; slot < game::kBaseSoldierSlotCount; ++slot) {
            writeInt32LE(base,
                kSoldierCountsOffset + slot * sizeof(std::int32_t), 0);
        }
        for (std::size_t direction = 0; direction < 4; ++direction) {
            writeInt32LE(base,
                kNeighborLinksOffset + direction * sizeof(std::int32_t), -1);
            writeUInt32LE(base,
                kPassabilityRulesOffset + direction * sizeof(std::uint32_t), 0u);
            writeUInt32LE(base,
                kDirectionReservationMasksOffset +
                    direction * sizeof(std::uint32_t), 0u);
        }
        for (std::size_t drop = 0; drop < 3; ++drop) {
            writeInt32LE(base,
                kItemDropCodesOffset + drop * sizeof(std::int32_t), -1);
            writeInt32LE(base,
                kItemDropThresholdsOffset + drop * sizeof(std::int32_t), 0);
        }
        for (std::size_t slot = 0; slot < game::kBaseDispatchSlotCount; ++slot) {
            writeInt32LE(base,
                kDispatchPoolOffset + slot * sizeof(std::int32_t), 100);
            writeInt32LE(base,
                kPendingSendOffset + slot * sizeof(std::int32_t), -1);
        }
    }

    constexpr std::size_t battleBaseIndex = 11u;
    auto& target = snapshot[battleBaseIndex];
    writeSignedByte(target, kTypeIndexOffset, 1);
    writeSignedByte(target, kOwnerStateIndexOffset, 1);
    writeInt32LE(target, kBattleAttackerStateOffset, 0);
    writeInt32LE(target, kRawBattleWordOffset, 0);
    writeUInt32LE(target, kItemDropGuardOffset, 0u);
    for (std::size_t slot = 0; slot < game::kBaseSoldierSlotCount; ++slot) {
        const std::int32_t soldiers =
            slot == 0u ? 20 : (slot == 1u ? 1 : 0);
        writeInt32LE(target,
            kSoldierCountsOffset + slot * sizeof(std::int32_t), soldiers);
    }
    return snapshot;
}

game::NativeStateDataSnapshot makeMap32BattleCaptureStateDataSnapshot() {
    using namespace game::state_data_native_snapshot_detail;
    game::NativeStateDataSnapshot snapshot{};
    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        auto& raw = snapshot[state];
        writeInt32LE(raw, kTeamIndexOffset, static_cast<std::int32_t>(state));
        writeInt32LE(raw, kMainHeadBaseIndexOffset, -1);
        writeInt32LE(raw, kFieldHqBaseIndexOffset, -1);
        for (std::size_t slot = 0; slot < game::kItemInventorySlotCount; ++slot) {
            writeInt32LE(raw,
                kItemInventorySlotsOffset + slot * sizeof(std::int32_t), -1);
        }
    }
    return snapshot;
}

game::NativeArmyDataSnapshot makeEmptyNativeArmyDataSnapshot() {
    game::NativeArmyDataSnapshot snapshot{};
    const auto emptyRow = game::ArmyRouteState{}.rawWords();
    for (auto& row : snapshot) row = emptyRow;
    return snapshot;
}

script::ScriptEventRuntimeSnapshot makeMap32BattleCaptureScriptSnapshot() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.descriptorTable.descriptors.resize(12);

    script::ScriptEventDescriptorRaw event10{};
    event10[0] = 0x08;
    event10[1] = 0x02;
    event10[2] = 0x04;
    event10[3] = 0x04;
    event10[4] = 0x01;
    event10[5] = 0x01;
    event10[6] = 0x01;
    event10[7] = 0x01;
    event10[18] = 0x04;
    event10[19] = 0x00;
    snapshot.descriptorTable.descriptors[10] = event10;

    script::ScriptEventDescriptorRaw event11{};
    event11[0] = 0x09;
    event11[1] = 0x02;
    event11[2] = 0x10;
    event11[3] = 0x04;
    event11[4] = 0x01;
    event11[5] = 0x01;
    event11[6] = 0x01;
    event11[7] = 0x01;
    event11[9] = 0x05;
    event11[18] = 0x04;
    event11[19] = 0x00;
    snapshot.descriptorTable.descriptors[11] = event11;
    snapshot.queue.activeEventIndex = -1;
    snapshot.queue.deferredStartIndex = -1;
    return snapshot;
}


std::vector<std::uint8_t> makeFreeMapDat(
    bool seedTeamIndexes = true,
    std::uint8_t eventType = 4,
    std::uint8_t appearanceCondition = 0,
    std::uint8_t conditionType = 0,
    std::uint8_t conditionIndex = 0,
    std::uint8_t conditionExpected = 0,
    std::array<std::int8_t, game::kStateCount> headBaseSeeds = {{5, 7, 9, 11}},
    std::uint8_t conditionThreshold = 0,
    std::uint8_t expressionOperator = 0,
    std::int32_t expressionImmediate = 0,
    std::uint8_t eventCount = 1) {
    constexpr std::size_t fixedHeaderSize = 8;
    constexpr std::size_t offsetSize = 4;
    std::vector<std::vector<std::uint8_t>> sections;
    sections.reserve(resources::kFreeMapSectionCount);
    for (std::size_t id = 0; id < resources::kFreeMapSectionCount; ++id) {
        sections.push_back(makeFreeMapSection(
            id, seedTeamIndexes, eventType, appearanceCondition,
            conditionType, conditionIndex, conditionExpected,
            headBaseSeeds, conditionThreshold,
            expressionOperator, expressionImmediate, eventCount));
    }

    const std::size_t headerSize =
        fixedHeaderSize + sections.size() * offsetSize;
    std::size_t totalSize = headerSize;
    for (const auto& section : sections) totalSize += section.size();
    std::vector<std::uint8_t> bytes(totalSize, 0);

    writeBe16(bytes, 0, 1);
    writeBe16(bytes, 2, static_cast<std::uint16_t>(sections.size()));
    writeBe32(bytes, 4, static_cast<std::uint32_t>(headerSize));

    std::size_t cursor = headerSize;
    for (std::size_t id = 0; id < sections.size(); ++id) {
        cursor += sections[id].size();
        writeBe32(bytes, fixedHeaderSize + id * offsetSize,
                  static_cast<std::uint32_t>(cursor));
        const std::size_t start = cursor - sections[id].size();
        std::copy(sections[id].begin(), sections[id].end(),
                  bytes.begin() + static_cast<std::ptrdiff_t>(start));
    }
    return bytes;
}

std::vector<std::uint8_t> makeStoryDat() {
    constexpr std::size_t fixedHeaderSize = 8u;
    constexpr std::size_t offsetSize = 4u;
    std::vector<std::vector<std::uint8_t>> sections;
    sections.reserve(resources::kStoryMapSectionCount);
    for (std::size_t id = 0; id < resources::kStoryMapSectionCount; ++id) {
        sections.push_back(makeFreeMapSection(
            id, false, 0, 0, 0, 0, 0,
            {{5, 7, 9, 11}}, 0, 0, 0, 2, 1));
    }

    const std::size_t headerSize =
        fixedHeaderSize + sections.size() * offsetSize;
    std::size_t totalSize = headerSize;
    for (const auto& section : sections) totalSize += section.size();
    std::vector<std::uint8_t> bytes(totalSize, 0);
    writeBe16(bytes, 0, 1u);
    writeBe16(bytes, 2,
        static_cast<std::uint16_t>(sections.size()));
    writeBe32(bytes, 4, static_cast<std::uint32_t>(headerSize));

    std::size_t cursor = headerSize;
    for (std::size_t id = 0; id < sections.size(); ++id) {
        const std::size_t start = cursor;
        cursor += sections[id].size();
        writeBe32(bytes, fixedHeaderSize + id * offsetSize,
            static_cast<std::uint32_t>(cursor));
        std::copy(
            sections[id].begin(), sections[id].end(),
            bytes.begin() + static_cast<std::ptrdiff_t>(start));
    }
    return bytes;
}

std::vector<std::uint8_t> makeStoryStageDat() {
    std::vector<std::uint8_t> bytes(
        resources::kStoryStagePrefixSize + 240u, 0xFFu);
    bytes[0] = 11u;
    bytes[1] = 0xFFu;
    bytes[2] = 10u;
    for (std::size_t slot = 0; slot < 5u; ++slot) {
        bytes[3u + slot] = static_cast<std::uint8_t>(slot);
        bytes[8u + slot] = static_cast<std::uint8_t>(slot + 5u);
        bytes[13u + slot] = static_cast<std::uint8_t>(slot + 10u);
    }
    return bytes;
}

game::NativeStateDataSnapshot makeStateDataSnapshotWithInventory(
    const game::StateDataItemInventorySnapshot& inventories) {
    using namespace game::state_data_native_snapshot_detail;
    game::NativeStateDataSnapshot snapshot{};
    constexpr std::array<std::int32_t, game::kStateCount> headBases{{
        5, 7, 9, 11
    }};
    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        auto& raw = snapshot[state];
        writeInt32LE(raw, kMainHeadBaseIndexOffset, headBases[state]);
        for (std::size_t slot = 0;
             slot < game::kItemInventorySlotCount;
             ++slot) {
            writeInt32LE(
                raw,
                game::state_data_native_snapshot_detail::kItemInventorySlotsOffset
                    + slot * sizeof(std::int32_t),
                inventories[state][slot]);
        }
    }
    return snapshot;
}

std::vector<std::uint8_t> makeOuterSuspendBytes(
    std::int32_t mapIndex,
    std::int32_t processSelector)
{
    std::vector<std::int32_t> words(game::kGameSuspendFixedWordCount, 0);
    words[2] = mapIndex;
    words[3] = processSelector;
    words[37] = 321;
    words.insert(words.end(), {0, 0, 0});
    std::vector<std::uint8_t> bytes;
    bytes.reserve(words.size() * sizeof(std::int32_t));
    for (const std::int32_t word : words) {
        const std::uint32_t bits = static_cast<std::uint32_t>(word);
        bytes.push_back(static_cast<std::uint8_t>(bits & 0xFFu));
        bytes.push_back(static_cast<std::uint8_t>((bits >> 8u) & 0xFFu));
        bytes.push_back(static_cast<std::uint8_t>((bits >> 16u) & 0xFFu));
        bytes.push_back(static_cast<std::uint8_t>((bits >> 24u) & 0xFFu));
    }
    return bytes;
}

struct TempFile {
    std::filesystem::path path;

    TempFile() {
        const auto stamp = std::chrono::steady_clock::now()
            .time_since_epoch().count();
        path = std::filesystem::temp_directory_path()
            / ("hrm_game_application_" + std::to_string(stamp) + ".dat");
    }

    ~TempFile() {
        std::error_code ignored;
        std::filesystem::remove(path, ignored);
    }

    [[nodiscard]] bool write(const std::vector<std::uint8_t>& bytes) const {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        if (!output) return false;
        output.write(reinterpret_cast<const char*>(bytes.data()),
                     static_cast<std::streamsize>(bytes.size()));
        output.flush();
        return static_cast<bool>(output);
    }
};

bool testGameApplicationOwnsTwoPhaseSuspendResumeBridge() {
    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    platform::sdl3::GameApplication app(
        4, game::MapState{}, game::kNativeArmyDataRecordCount,
        gameHost, managerHost, platformServices);

    app.gameRuntime().restoreNativeScriptEventSnapshot(
        script::ScriptEventRuntimeSnapshot{});
    if (!expect(!app.gameRuntime().mapRuntime().hasNativeBaseDataSnapshot(),
                "GameApplication begins before the resume map-load baseline exists")) {
        return false;
    }

    const auto bytes = makeOuterSuspendBytes(9, 9);
    const auto prepared = app.prepareOuterSuspendResume(
        bytes.data(), bytes.size());
    if (!expect(static_cast<bool>(prepared),
                "GameApplication prepares an already-read little-endian suspend blob")) {
        return false;
    }
    if (!expect(app.gameRuntime().state().mapIndexA7E0 ==
                    std::optional<std::int32_t>{9}
                && app.gameRuntime().state().processSelector == 9
                && app.hasPendingOuterSuspendResume(),
                "application pre-phase publishes selectors and retains its own resume plan")) {
        return false;
    }
    const auto duplicatePrepare = app.prepareOuterSuspendResume(
        bytes.data(), bytes.size());
    if (!expect(duplicatePrepare.status ==
                    engine::GameSuspendResumePrepareStatus::resume_plan_already_pending
                && app.hasPendingOuterSuspendResume()
                && app.gameRuntime().state().mapIndexA7E0 ==
                    std::optional<std::int32_t>{9},
                "application rejects overlapping prepares without replacing the active plan")) {
        return false;
    }

    // The real caller owns the GameStart(true)/map-load lifecycle boundary.
    // Before the map-load image exists, restore must refuse publication and
    // retain the application-owned plan for a later retry.
    app.gameRuntime().applyNativeGameStart(true);
    const auto beforeMapLoad = app.restoreOuterSuspendResumeAfterGameStart();
    if (!expect(beforeMapLoad.status ==
                    engine::GameSuspendResumeRestoreStatus::map_baseline_unavailable
                && app.hasPendingOuterSuspendResume()
                && !app.gameRuntime().mapRuntime().hasNativeBaseDataSnapshot()
                && app.gameRuntime().eventTextRuntime().recordCount() == 0,
                "post-GameStart restore waits for the real map-load BASE_DATA owner")) {
        return false;
    }
    // This fixture represents the completed map-load import after GameStart.
    const game::CompleteNativeBaseDataSnapshot mapLoadBaseData{};
    if (!expect(app.gameRuntime().mapRuntime().restoreNativeBaseDataSnapshot(
                    mapLoadBaseData) == game::NativeBaseDataSnapshotStatus::success,
                "post-GameStart map load populates the application-owned BASE_DATA image")) {
        return false;
    }
    const auto restored = app.restoreOuterSuspendResumeAfterGameStart();
    return expect(static_cast<bool>(restored) && restored.worldTables,
                  "GameApplication completes two-phase restore through its owned GameEngineRuntime")
        && expect(app.gameRuntime().state().resultTierHistoryA854[0] == 321,
                  "GameApplication publishes the restored Game result-history owner")
        && expect(restored.overrideMapReplay.has_value(),
                  "GameApplication completes the saved OverrideMap replay path")
        && expect(!app.hasPendingOuterSuspendResume(),
                  "successful restore consumes the application-owned resume plan")
        && expect(app.restoreOuterSuspendResumeAfterGameStart().status ==
                      engine::GameSuspendResumeRestoreStatus::resume_plan_unavailable,
                  "the same application resume plan cannot be consumed twice");
}

struct RecordingGameSuspendPreferenceStore final
    : engine::GameSuspendPreferenceDataStore {
    engine::GameSuspendPreferenceReadResult response{};
    std::vector<std::string> requestedKeys{};
    std::vector<std::string> removedKeys{};
    std::vector<std::string> operations{};
    bool synchronizeResult{true};

    engine::GameSuspendPreferenceReadResult readDataForKey(
        std::string_view key) override {
        requestedKeys.emplace_back(key);
        return response;
    }

    void removeObjectForKey(std::string_view key) noexcept override {
        removedKeys.emplace_back(key);
        operations.emplace_back("remove:" + std::string(key));
    }

    [[nodiscard]] bool synchronize() noexcept override {
        operations.emplace_back("synchronize");
        return synchronizeResult;
    }
};

struct GameApplicationResumeManagerHost final
    : engine::ManagerRuntimeHost {
    std::vector<std::string>& calls;
    platform::sdl3::GameApplication*& application;
    std::optional<std::int32_t> callbackMode{};
    std::optional<std::int32_t> acknowledgedMode{};
    std::optional<platform::sdl3::GameApplicationSuspendResumePrepareResult>
        prepareResult{};

    GameApplicationResumeManagerHost(
        std::vector<std::string>& log,
        platform::sdl3::GameApplication*& app)
        : calls(log), application(app) {}

    void startChangeScene(
        engine::ManagerRuntime&, std::int32_t sceneId) override {
        calls.push_back("manager.transition:" + std::to_string(sceneId));
    }

    void startGameResumeScene(
        engine::ManagerRuntime& manager,
        std::int32_t sceneId,
        std::int32_t resumeMode) override {
        calls.push_back(
            "manager.resume-transition:" + std::to_string(sceneId) +
            ":" + std::to_string(resumeMode));
        callbackMode = resumeMode;
        if (application == nullptr) return;

        prepareResult =
            application->prepareOuterSuspendResumeFromManagerRequest(manager);
        if (static_cast<bool>(*prepareResult)) {
            acknowledgedMode = manager.consumePendingGameResumeMode();
        }
    }

    void updateFps() override {
        calls.push_back("manager.fps");
    }
};

bool testGameApplicationLoadsNativeStoryAndFreeSuspendKeys() {
    {
        std::vector<std::string> calls;
        RecordingGameSuspendPreferenceStore store;
        store.response.status =
            engine::GameSuspendPreferenceReadStatus::found;
        store.response.bytes = makeOuterSuspendBytes(9, 9);
        RecordingServices platformServices(calls);
        RecordingManagerHost managerHost(calls);
        RecordingGameHost gameHost(calls);
        platform::sdl3::GameApplication app(
            4, game::MapState{}, game::kNativeArmyDataRecordCount,
            gameHost, managerHost, platformServices);

        const auto loaded = app.prepareOuterSuspendResumeFromPreferences(
            store, engine::GameSuspendResumeMode::story);
        if (!expect(static_cast<bool>(loaded)
                    && loaded.preferenceKey ==
                        engine::kStoryGameSuspendPreferenceKey
                    && store.requestedKeys ==
                        std::vector<std::string>{"story_suspend_data.dat"},
                    "Story resume reads the exact native NSUserDefaults key")) {
            return false;
        }
        if (!expect(app.gameRuntime().state().dialogExceptionValue == 0
                    && app.hasPendingOuterSuspendResume(),
                    "Story resume mode is installed in Game +0xA7E4 before restore preparation")) {
            return false;
        }
    }

    {
        std::vector<std::string> calls;
        RecordingGameSuspendPreferenceStore store;
        store.response.status =
            engine::GameSuspendPreferenceReadStatus::found;
        store.response.bytes = makeOuterSuspendBytes(12, 9);
        RecordingServices platformServices(calls);
        RecordingManagerHost managerHost(calls);
        RecordingGameHost gameHost(calls);
        platform::sdl3::GameApplication app(
            4, game::MapState{}, game::kNativeArmyDataRecordCount,
            gameHost, managerHost, platformServices);

        const auto loaded = app.prepareOuterSuspendResumeFromPreferences(
            store, engine::GameSuspendResumeMode::free_map);
        if (!expect(static_cast<bool>(loaded)
                    && loaded.preferenceKey ==
                        engine::kFreeGameSuspendPreferenceKey
                    && store.requestedKeys ==
                        std::vector<std::string>{"free_suspend_data.dat"},
                    "Free resume reads the exact native NSUserDefaults key")) {
            return false;
        }
        if (!expect(app.gameRuntime().state().dialogExceptionValue == 1
                    && app.hasPendingOuterSuspendResume(),
                    "Free resume mode is installed in Game +0xA7E4 before restore preparation")) {
            return false;
        }
    }

    return true;
}

bool testGameApplicationClearsPreferenceOnlyAfterSuccessfulPostMapRestore() {
    for (const engine::GameSuspendResumeMode mode : {
             engine::GameSuspendResumeMode::story,
             engine::GameSuspendResumeMode::free_map}) {
        std::vector<std::string> calls;
        RecordingGameSuspendPreferenceStore store;
        store.response.status =
            engine::GameSuspendPreferenceReadStatus::found;
        store.response.bytes = makeOuterSuspendBytes(9, 9);
        // Native ignores synchronize's BOOL; exercise a false value explicitly.
        store.synchronizeResult = false;

        RecordingServices platformServices(calls);
        RecordingManagerHost managerHost(calls);
        RecordingGameHost gameHost(calls);
        platform::sdl3::GameApplication app(
            4, game::MapState{}, game::kNativeArmyDataRecordCount,
            gameHost, managerHost, platformServices);

        const auto prepared =
            app.prepareOuterSuspendResumeFromPreferences(store, mode);
        const std::string expectedKey = mode ==
                engine::GameSuspendResumeMode::story
            ? "story_suspend_data.dat"
            : "free_suspend_data.dat";
        if (!expect(static_cast<bool>(prepared)
                    && prepared.preferenceKey == expectedKey
                    && store.operations.empty()
                    && app.hasPendingOuterSuspendResume(),
                    "preparing preference bytes does not clear native suspend storage")) {
            return false;
        }

        app.gameRuntime().restoreNativeScriptEventSnapshot(
            script::ScriptEventRuntimeSnapshot{});
        app.gameRuntime().applyNativeGameStart(true);
        const auto beforeMapLoad =
            app.restoreOuterSuspendResumeAfterGameStart();
        if (!expect(beforeMapLoad.status ==
                        engine::GameSuspendResumeRestoreStatus::map_baseline_unavailable
                    && app.hasPendingOuterSuspendResume()
                    && store.operations.empty(),
                    "failed post-map preflight retains saved NSData and does not synchronize")) {
            return false;
        }

        const game::CompleteNativeBaseDataSnapshot mapLoadBaseData{};
        if (!expect(app.gameRuntime().mapRuntime().restoreNativeBaseDataSnapshot(
                        mapLoadBaseData) ==
                        game::NativeBaseDataSnapshotStatus::success,
                    "test map load publishes BASE_DATA before retrying preference-backed resume")) {
            return false;
        }

        const auto restored = app.restoreOuterSuspendResumeAfterGameStart();
        if (!expect(static_cast<bool>(restored)
                    && restored.worldTables
                    && !app.hasPendingOuterSuspendResume(),
                    "successful post-map restore consumes the pending application plan")) {
            return false;
        }
        if (!expect(store.requestedKeys ==
                        std::vector<std::string>{expectedKey}
                    && store.removedKeys ==
                        std::vector<std::string>{expectedKey}
                    && store.operations ==
                        std::vector<std::string>{
                            "remove:" + expectedKey, "synchronize"},
                    "successful restore removes the exact Story/Free key then synchronizes exactly once")) {
            return false;
        }

        const auto secondRestore = app.restoreOuterSuspendResumeAfterGameStart();
        if (!expect(secondRestore.status ==
                        engine::GameSuspendResumeRestoreStatus::resume_plan_unavailable
                    && store.operations.size() == 2u,
                    "a consumed resume plan cannot clear the same stored key twice")) {
            return false;
        }
    }
    return true;
}

bool testGameApplicationOwnsSharedPreferenceStoreThroughRestoreRetry() {
    std::vector<std::string> calls;
    auto preferenceStore =
        std::make_shared<RecordingGameSuspendPreferenceStore>();
    preferenceStore->response.status =
        engine::GameSuspendPreferenceReadStatus::found;
    preferenceStore->response.bytes = makeOuterSuspendBytes(9, 9);
    std::weak_ptr<RecordingGameSuspendPreferenceStore> weakStore =
        preferenceStore;

    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    platform::sdl3::GameApplication app(
        4, game::MapState{}, game::kNativeArmyDataRecordCount,
        gameHost, managerHost, platformServices);

    app.gameRuntime().restoreNativeScriptEventSnapshot(
        script::ScriptEventRuntimeSnapshot{});
    engine::ManagerRuntime manager;
    if (!expect(manager.startResumeGame(
                    engine::ManagerRuntime::kStoryResumeMode) ==
                    engine::ManagerResumeGameRequestStatus::requested,
                "Manager queues Story resume before shared-store prepare")) {
        return false;
    }

    const auto prepared = app.prepareOuterSuspendResumeFromManagerRequest(
        manager,
        std::static_pointer_cast<engine::GameSuspendPreferenceDataStore>(
            preferenceStore));
    if (!expect(static_cast<bool>(prepared)
                && prepared.preferenceKey == "story_suspend_data.dat"
                && app.hasPendingOuterSuspendResume(),
                "owning Manager overload prepares Story suspend bytes")) {
        return false;
    }

    preferenceStore.reset();
    if (!expect(!weakStore.expired(),
                "GameApplication retains shared preference owner after caller releases it")) {
        return false;
    }

    app.gameRuntime().applyNativeGameStart(true);
    const auto beforeMapLoad = app.restoreOuterSuspendResumeAfterGameStart();
    if (!expect(beforeMapLoad.status ==
                    engine::GameSuspendResumeRestoreStatus::map_baseline_unavailable
                && app.hasPendingOuterSuspendResume()
                && !weakStore.expired(),
                "failed post-map preflight retains both pending plan and store ownership")) {
        return false;
    }

    const game::CompleteNativeBaseDataSnapshot mapLoadBaseData{};
    if (!expect(app.gameRuntime().mapRuntime().restoreNativeBaseDataSnapshot(
                    mapLoadBaseData) ==
                    game::NativeBaseDataSnapshotStatus::success,
                "map-load fixture provides required BASE_DATA before retry")) {
        return false;
    }
    const auto restored = app.restoreOuterSuspendResumeAfterGameStart();
    if (!expect(static_cast<bool>(restored)
                && restored.worldTables
                && !app.hasPendingOuterSuspendResume(),
                "post-map retry completes and consumes the application plan")) {
        return false;
    }
    if (!expect(weakStore.expired(),
                "successful post-map clear releases the retained preference store owner")) {
        return false;
    }

    const auto nullStore = app.prepareOuterSuspendResumeFromPreferences(
        std::shared_ptr<engine::GameSuspendPreferenceDataStore>{},
        engine::GameSuspendResumeMode::story);
    return expect(nullStore.status ==
                      platform::sdl3::GameApplicationSuspendResumePrepareStatus::preference_store_unavailable
                  && !app.hasPendingOuterSuspendResume(),
                  "null owning store is rejected explicitly");
}

bool testGameApplicationUsesItsConfiguredPreferenceStoreForManagerResume() {
    std::vector<std::string> calls;
    auto store = std::make_shared<RecordingGameSuspendPreferenceStore>();
    store->response.status =
        engine::GameSuspendPreferenceReadStatus::found;
    store->response.bytes = makeOuterSuspendBytes(12, 9);
    std::weak_ptr<RecordingGameSuspendPreferenceStore> weakStore = store;

    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    platform::sdl3::GameApplication app(
        4, game::MapState{}, game::kNativeArmyDataRecordCount,
        gameHost, managerHost, platformServices, {}, store);

    store.reset();
    if (!expect(!weakStore.expired(),
                "GameApplication owns the configured Foundation preference provider")) {
        return false;
    }
    if (!expect(app.manager().startResumeGame(
                    engine::ManagerRuntime::kFreeMapResumeMode) ==
                    engine::ManagerResumeGameRequestStatus::requested,
                "application Manager queues Free Map resume")) {
        return false;
    }

    const auto prepared =
        app.prepareOuterSuspendResumeFromManagerRequest(app.manager());
    const auto retained = weakStore.lock();
    if (!expect(static_cast<bool>(prepared)
                && prepared.resumeMode ==
                    std::optional<engine::GameSuspendResumeMode>{
                        engine::GameSuspendResumeMode::free_map}
                && prepared.preferenceKey == "free_suspend_data.dat"
                && app.hasPendingOuterSuspendResume()
                && retained != nullptr
                && retained->requestedKeys ==
                    std::vector<std::string>{"free_suspend_data.dat"},
                "Manager resume uses the application-owned preference provider and native key")) {
        return false;
    }

    const auto acknowledged = app.manager().consumePendingGameResumeMode();
    return expect(acknowledged ==
                      std::optional<std::int32_t>{
                          engine::ManagerRuntime::kFreeMapResumeMode}
                  && !app.manager().pendingGameResumeMode().has_value()
                  && !weakStore.expired(),
                  "scene owner can acknowledge Manager mode while application retains the provider");
}

#if !defined(__APPLE__)
bool testGameApplicationWithoutConfiguredPreferenceStoreRejectsManagerResume() {
    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    platform::sdl3::GameApplication app(
        4, game::MapState{}, game::kNativeArmyDataRecordCount,
        gameHost, managerHost, platformServices);

    (void)app.manager().startResumeGame(
        engine::ManagerRuntime::kStoryResumeMode);
    const auto result =
        app.prepareOuterSuspendResumeFromManagerRequest(app.manager());
    return expect(result.status ==
                      platform::sdl3::GameApplicationSuspendResumePrepareStatus::preference_store_unavailable
                  && !app.hasPendingOuterSuspendResume()
                  && app.manager().pendingGameResumeMode() ==
                      std::optional<std::int32_t>{
                          engine::ManagerRuntime::kStoryResumeMode},
                  "missing application-owned provider fails without consuming Manager's resume request");
}
#endif

#if defined(__APPLE__)
bool testGameApplicationAutomaticallyOwnsApplePreferenceStore() {
    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    platform::sdl3::GameApplication app(
        4, game::MapState{}, game::kNativeArmyDataRecordCount,
        gameHost, managerHost, platformServices);
    return expect(app.hasConfiguredGameSuspendPreferenceStore(),
                  "Apple GameApplication automatically owns its Foundation NSUserDefaults provider");
}
#endif

bool testGameApplicationPreparesFromPendingManagerResumeMode() {
    for (const std::int32_t nativeMode : {
             engine::ManagerRuntime::kStoryResumeMode,
             engine::ManagerRuntime::kFreeMapResumeMode}) {
        std::vector<std::string> calls;
        RecordingServices platformServices(calls);
        RecordingManagerHost managerHost(calls);
        RecordingGameHost gameHost(calls);
        platform::sdl3::GameApplication app(
            4, game::MapState{}, game::kNativeArmyDataRecordCount,
            gameHost, managerHost, platformServices);
        engine::ManagerRuntime manager;
        RecordingGameSuspendPreferenceStore store;
        store.response.status =
            engine::GameSuspendPreferenceReadStatus::found;
        store.response.bytes = makeOuterSuspendBytes(12, 9);

        if (!expect(manager.startResumeGame(nativeMode) ==
                        engine::ManagerResumeGameRequestStatus::requested,
                    "Manager queues a native resume mode before Game scene startup")) {
            return false;
        }
        const auto prepared =
            app.prepareOuterSuspendResumeFromManagerRequest(manager, store);
        const std::string expectedKey = nativeMode ==
                engine::ManagerRuntime::kStoryResumeMode
            ? "story_suspend_data.dat"
            : "free_suspend_data.dat";
        const auto expectedMode = nativeMode ==
                engine::ManagerRuntime::kStoryResumeMode
            ? engine::GameSuspendResumeMode::story
            : engine::GameSuspendResumeMode::free_map;
        if (!expect(static_cast<bool>(prepared)
                    && prepared.resumeMode ==
                        std::optional<engine::GameSuspendResumeMode>{expectedMode}
                    && prepared.preferenceKey == expectedKey
                    && store.requestedKeys == std::vector<std::string>{expectedKey},
                    "GameApplication uses the pending Manager mode to select the native NSData preference")) {
            return false;
        }
        if (!expect(app.gameRuntime().state().dialogExceptionValue == nativeMode
                    && app.hasPendingOuterSuspendResume()
                    && manager.pendingGameResumeMode() ==
                        std::optional<std::int32_t>{nativeMode},
                    "preparation publishes Game +0xA7E4 but leaves Manager mode pending for explicit acknowledgement")) {
            return false;
        }
        const auto acknowledged = manager.consumePendingGameResumeMode();
        if (!expect(acknowledged == std::optional<std::int32_t>{nativeMode}
                    && !manager.pendingGameResumeMode().has_value(),
                    "Game-scene owner explicitly consumes the Manager mode after successful preparation")) {
            return false;
        }
    }
    return true;
}

bool testManagerSceneTransitionPreparesTheApplicationResumeSession() {
    for (const std::int32_t nativeMode : {
             engine::ManagerRuntime::kStoryResumeMode,
             engine::ManagerRuntime::kFreeMapResumeMode}) {
        std::vector<std::string> calls;
        RecordingServices platformServices(calls);
        RecordingGameHost gameHost(calls);
        auto store = std::make_shared<RecordingGameSuspendPreferenceStore>();
        store->response.status =
            engine::GameSuspendPreferenceReadStatus::found;
        store->response.bytes = makeOuterSuspendBytes(12, 8);
        platform::sdl3::GameApplication* applicationPointer = nullptr;
        GameApplicationResumeManagerHost managerHost(
            calls, applicationPointer);
        platform::sdl3::GameApplication app(
            4, game::MapState{}, game::kNativeArmyDataRecordCount,
            gameHost, managerHost, platformServices, {}, store);
        applicationPointer = &app;

        if (!expect(app.manager().startResumeGame(nativeMode) ==
                        engine::ManagerResumeGameRequestStatus::requested,
                    "application Manager queues the native Game-resume request")) {
            return false;
        }
        const auto frame = app.manager().runFrame(managerHost);
        const std::string expectedKey = nativeMode ==
                engine::ManagerRuntime::kStoryResumeMode
            ? "story_suspend_data.dat"
            : "free_suspend_data.dat";
        const auto expectedMode = nativeMode ==
                engine::ManagerRuntime::kStoryResumeMode
            ? engine::GameSuspendResumeMode::story
            : engine::GameSuspendResumeMode::free_map;

        if (!expect(frame.update.status == engine::ManagerUpdateStatus::updated
                    && frame.update.sceneChangeStarted
                    && frame.draw.status == engine::ManagerDrawStatus::drawn,
                    "the queued Game scene transition continues through the Manager frame")) {
            return false;
        }
        if (!expect(managerHost.callbackMode ==
                        std::optional<std::int32_t>{nativeMode}
                    && managerHost.prepareResult.has_value()
                    && static_cast<bool>(*managerHost.prepareResult)
                    && managerHost.prepareResult->resumeMode ==
                        std::optional<engine::GameSuspendResumeMode>{expectedMode}
                    && managerHost.prepareResult->preferenceKey == expectedKey
                    && store->requestedKeys ==
                        std::vector<std::string>{expectedKey},
                    "typed Manager callback invokes GameApplication and reads the selected native preference")) {
            return false;
        }
        if (!expect(managerHost.acknowledgedMode ==
                        std::optional<std::int32_t>{nativeMode}
                    && !app.manager().pendingGameResumeMode().has_value()
                    && app.manager().pendingSceneId() ==
                        engine::ManagerRuntime::kNoPendingScene
                    && app.hasPendingOuterSuspendResume()
                    && app.gameRuntime().state().dialogExceptionValue == nativeMode,
                    "successful app prepare is acknowledged once and retains the two-phase plan")) {
            return false;
        }
        if (!expect(!calls.empty()
                    && calls.front() ==
                        "manager.resume-transition:4:" + std::to_string(nativeMode),
                    "resume callback executes before the Game scene update")) {
            return false;
        }
    }
    return true;
}

bool testGameApplicationManagerResumePreparationRequiresPendingRequest() {
    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    platform::sdl3::GameApplication app(
        4, game::MapState{}, game::kNativeArmyDataRecordCount,
        gameHost, managerHost, platformServices);
    engine::ManagerRuntime manager;
    RecordingGameSuspendPreferenceStore store;
    store.response.status = engine::GameSuspendPreferenceReadStatus::found;
    store.response.bytes = makeOuterSuspendBytes(4, 9);

    const auto result =
        app.prepareOuterSuspendResumeFromManagerRequest(manager, store);
    return expect(result.status ==
                      platform::sdl3::GameApplicationSuspendResumePrepareStatus::manager_resume_request_unavailable
                  && store.requestedKeys.empty()
                  && !app.hasPendingOuterSuspendResume(),
                  "GameApplication refuses Manager-coupled preparation without a pending native resume mode");
}

bool testGameApplicationPreferenceResumeFailuresAreExplicit() {
    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    platform::sdl3::GameApplication app(
        4, game::MapState{}, game::kNativeArmyDataRecordCount,
        gameHost, managerHost, platformServices);
    RecordingGameSuspendPreferenceStore store;

    store.response.status =
        engine::GameSuspendPreferenceReadStatus::not_found;
    const auto missing = app.prepareOuterSuspendResumeFromPreferences(
        store, engine::GameSuspendResumeMode::free_map);
    if (!expect(missing.status ==
                    platform::sdl3::GameApplicationSuspendResumePrepareStatus::preference_not_found
                && missing.preferenceKey ==
                    engine::kFreeGameSuspendPreferenceKey
                && app.gameRuntime().state().dialogExceptionValue == 1
                && !app.hasPendingOuterSuspendResume(),
                "missing Free suspend NSData is reported without fabricating a payload")) {
        return false;
    }

    store.response.status = engine::GameSuspendPreferenceReadStatus::failure;
    const auto failedRead = app.prepareOuterSuspendResumeFromPreferences(
        store, engine::GameSuspendResumeMode::story);
    if (!expect(failedRead.status ==
                    platform::sdl3::GameApplicationSuspendResumePrepareStatus::preference_read_failed
                && app.gameRuntime().state().dialogExceptionValue == 0
                && !app.hasPendingOuterSuspendResume(),
                "preference read failure is distinct from a missing value")) {
        return false;
    }

    store.response.status = engine::GameSuspendPreferenceReadStatus::found;
    store.response.bytes = {1u, 2u, 3u};
    const auto malformed = app.prepareOuterSuspendResumeFromPreferences(
        store, engine::GameSuspendResumeMode::story);
    return expect(malformed.status ==
                      platform::sdl3::GameApplicationSuspendResumePrepareStatus::payload_prepare_failed
                  && malformed.preparation.status ==
                      engine::GameSuspendResumePrepareStatus::invalid_payload_bytes
                  && malformed.preparation.payloadError ==
                      game::GameSuspendPayloadError::byte_count_not_word_aligned
                  && !app.hasPendingOuterSuspendResume(),
                  "malformed preference bytes preserve the exact existing codec error");
}

bool testGameApplicationPreferenceReadDoesNotReplacePendingResume() {
    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    platform::sdl3::GameApplication app(
        4, game::MapState{}, game::kNativeArmyDataRecordCount,
        gameHost, managerHost, platformServices);
    const auto bytes = makeOuterSuspendBytes(9, 9);
    const auto direct = app.prepareOuterSuspendResume(bytes.data(), bytes.size());
    if (!expect(static_cast<bool>(direct),
                "existing byte entry point prepares the original pending session")) {
        return false;
    }
    RecordingGameSuspendPreferenceStore store;
    store.response.status = engine::GameSuspendPreferenceReadStatus::found;
    store.response.bytes = makeOuterSuspendBytes(4, 9);
    const auto duplicate = app.prepareOuterSuspendResumeFromPreferences(
        store, engine::GameSuspendResumeMode::free_map);
    return expect(duplicate.status ==
                      platform::sdl3::GameApplicationSuspendResumePrepareStatus::resume_plan_already_pending
                  && store.requestedKeys.empty()
                  && app.gameRuntime().state().dialogExceptionValue == 0
                  && app.gameRuntime().state().mapIndexA7E0 ==
                      std::optional<std::int32_t>{9},
                  "a preference read cannot overwrite or re-mode an existing pending resume");
}

bool testGameApplicationSuspendPreparationRejectsMalformedBytesWithoutMutation() {
    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    platform::sdl3::GameApplication app(
        4, game::MapState{}, game::kNativeArmyDataRecordCount,
        gameHost, managerHost, platformServices);
    const auto mapIndexBefore = app.gameRuntime().state().mapIndexA7E0;
    const auto processBefore = app.gameRuntime().state().processSelector;
    const std::array<std::uint8_t, 3> malformed{{1u, 2u, 3u}};
    const auto prepared = app.prepareOuterSuspendResume(
        malformed.data(), malformed.size());
    return expect(prepared.status ==
                      engine::GameSuspendResumePrepareStatus::invalid_payload_bytes
                  && !app.hasPendingOuterSuspendResume(),
                  "GameApplication rejects malformed outer-suspend bytes")
        && expect(prepared.payloadError ==
                      game::GameSuspendPayloadError::byte_count_not_word_aligned,
                  "GameApplication preserves the exact payload-codec error")
        && expect(app.gameRuntime().state().mapIndexA7E0 == mapIndexBefore
                  && app.gameRuntime().state().processSelector == processBefore,
                  "malformed bytes cannot partially mutate the app-owned Game state");
}

bool testConstructorRegistersTheInitialGameScene() {
    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    platform::sdl3::GameApplication app(
        4, game::MapState{}, 0, gameHost, managerHost, platformServices);

    return expect(app.gameSceneRegistered(),
                  "GameApplication registers its initial GameEngineScene")
        && expect(app.gameScene() != nullptr
                  && app.manager().containsScene(4)
                  && app.manager().sceneCount() == 1,
                  "Manager owns the shared GameEngineScene instance")
        && expect(app.manager().activeSceneId() == 4 && app.gameSceneId() == 4,
                  "the configured scene ID becomes the active scene")
        && expect(app.gameRuntime().state().processSelector == 0,
                  "the bootstrap keeps GameEngineRuntime's explicit default process state")
        && expect(!app.running() && app.window() == nullptr,
                  "construction does not initialize SDL or create a window");
}

bool testOwnedGameSceneRunsThroughManager() {
    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    platform::sdl3::GameApplication app(
        4, game::MapState{}, 0, gameHost, managerHost, platformServices);

    const auto selected = app.gameRuntime().setProcessSelector(8);
    if (!expect(selected == engine::ProcessSelectorStatus::success,
                "the bootstrap-owned Game runtime accepts process 8")) {
        return false;
    }

    const auto frame = app.manager().runFrame(managerHost);
    return expect(frame.update.status == engine::ManagerUpdateStatus::updated
                  && frame.draw.status == engine::ManagerDrawStatus::drawn,
                  "the initial registered Game scene updates and draws")
        && expect(app.gameScene()->lastUpdate().has_value()
                  && app.gameScene()->lastUpdate()->disposition ==
                     engine::SceneUpdateDisposition::start_animation,
                  "the owned GameEngineScene exposes the inner Game update result")
        && expect(callsAre(calls, {"game.flags", "game.dialog", "game.start",
                                   "manager.fps", "game.draw"}),
                  "GameApplication ownership preserves the outer Manager frame order");
}

bool testManagerSceneRemovalIsReportedByTheOwnedBootstrap() {
    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    platform::sdl3::GameApplication app(
        4, game::MapState{}, 0, gameHost, managerHost, platformServices);

    const bool removed = app.manager().unregisterScene(4);
    const auto frame = app.manager().runFrame(managerHost);

    return expect(removed, "the current scene can be removed by the Manager owner")
        && expect(frame.update.status == engine::ManagerUpdateStatus::scene_missing
                  && frame.draw.status == engine::ManagerDrawStatus::scene_missing,
                  "removing the scene produces an explicit missing-scene result")
        && expect(calls.empty(),
                  "no game update, FPS callback or draw is fabricated after removal");
}

bool testFactoryLoadsAndOwnsInitialFreeMapProjection() {
    TempFile file;
    if (!expect(file.write(makeFreeMapDat()),
                "synthetic 40-section freemap.dat must be written")) {
        return false;
    }

    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);

    auto created = platform::sdl3::GameApplication::createFromFreeMapFile(
        file.path, 23, 4, 2, gameHost, managerHost, platformServices);
    if (!expect(static_cast<bool>(created),
                "factory must load the requested actual map section")) {
        return false;
    }

    std::error_code ignored;
    std::filesystem::remove(file.path, ignored);

    const auto& engineRuntime = created.application->gameRuntime();
    const auto& runtime = engineRuntime.mapRuntime();
    const auto& map = runtime.map();
    const auto& stateData = runtime.stateDataRuntime();
    const auto soldierCount = runtime.baseSoldierSlot(7, 4);
    const auto* base = runtime.baseRuntime().base(7);
    const auto state2Type3Count = runtime.stateBaseTypeCounter(2, 3);
    const auto scriptEvents =
        created.application->gameRuntime().copyNativeScriptEventSnapshot();

    return expect(engineRuntime.state().dialogExceptionValue == 1,
                  "Free Map factory seeds native Game selector +0xA7E4 to 1")
        && expect(engineRuntime.state().difficultyIndexA7F0 ==
                      std::optional<std::int32_t>{
                          game::kNativeFreeMapDefaultDifficultyIndex},
                  "FreeModeData/StageConfig default difficulty is Normal (index 1)")
        && expect(stateData.nativeComputerItemSelectionSlotOverride(0) ==
                      std::optional<std::int32_t>{-1}
                      && stateData.nativeComputerItemTargetBaseIndex(0) ==
                      std::optional<std::int32_t>{-1}
                      && stateData.nativeComputerItemCooldown(0) ==
                      std::optional<std::int32_t>{360},
                  "fresh Free Map initializes AI item slot/target sentinels and 120*(4-1) cooldown")
        && expect(created.scenarioError == resources::FreeMapScenarioError::none
                  && created.mapStateError == game::MapStateCopyError::none,
                  "scenario loading and MapState copy errors are clear")
        && expect(map.actualMapId == 23
                  && map.bases[7].baseTypeIndex == 3
                  && map.bases[7].ownerStateIndex == 2,
                  "the selected actual-map record is loaded into the runtime")
        && expect(soldierCount == std::optional<std::int32_t>{24},
                  "native neutral soldier slot initializes from the section")
        && expect(base != nullptr && base->occupied()
                  && base->baseTypeIndex == 3 && base->ownerStateIndex == 2,
                  "BaseRuntimeState is constructed from the loaded MapState")
        && expect(map.stateDataSeeds[0].initialHeadBaseIndex == 5
                  && map.stateDataSeeds[3].initialHeadBaseIndex == 11,
                  "the four native state head-base seeds survive bootstrap")
        && expect(stateData.mainHeadBaseIndex(0) == std::optional<std::int32_t>{5}
                  && stateData.mainHeadBaseIndex(1) == std::optional<std::int32_t>{7}
                  && stateData.mainHeadBaseIndex(2) == std::optional<std::int32_t>{9}
                  && stateData.mainHeadBaseIndex(3) == std::optional<std::int32_t>{11},
                  "GameApplication seeds all four STATE_DATA +0x04 runtime fields")
        && expect(stateData.teamIndex(0) == std::optional<std::int32_t>{1}
                  && stateData.teamIndex(1) == std::optional<std::int32_t>{3}
                  && stateData.teamIndex(2) == std::optional<std::int32_t>{3}
                  && stateData.teamIndex(3) == std::optional<std::int32_t>{7},
                  "SetRegulation bit 0x04 seeds STATE_DATA +0x00 from prefix bytes 7..10")
        && expect(stateData.bombTargetBaseIndex(0) == std::optional<std::int32_t>{-1}
                  && stateData.bombDurationSlot7(0) == std::optional<std::int32_t>{0}
                  && stateData.fieldHqBaseIndex(0) == std::optional<std::int32_t>{-1}
                  && stateData.fieldHqDurationSlot8(0) == std::optional<std::int32_t>{0},
                  "map bootstrap preserves native initState Bomb/Field-HQ targets and timer defaults")
        && expect(state2Type3Count == std::optional<std::int32_t>{1}
                  && runtime.baseRuntime().occupiedBaseCount() == 1,
                  "MapRouteRuntime builds the native owner/type base counters")
        && expect(runtime.sortedBaseDataInitialized()
                  && runtime.sortedBaseIndices().size() == resources::kFreeMapBaseDataCount,
                  "MapRouteRuntime performs its initial sorted-base refresh")
        && expect(map.skippedSpan0.size() == 4
                  && map.skippedSpan0[0] == 0xA1
                  && map.skippedSpan1.size() == 4
                  && map.skippedSpan1[0] == 0xB1,
                  "opaque section spans are copied into owned MapState vectors")
        && expect(map.bytesAfterControl.size() == 21u + 512u + 1u + 32u + 5u
                  && map.bytesAfterControl[0] == 0
                  && map.bytesAfterControl[21u + 512u] == 1,
                  "complete native event directory and payload survive closing the source file")
        && expect(created.scriptEventError == script::ScriptEventMapLoadError::none
                  && created.scriptEventInitError == script::ScriptEventMapInitError::none,
                  "the Free Map event loader and EventDataInit stages both succeed")
        && expect(scriptEvents.has_value()
                  && scriptEvents->descriptorTable.descriptors.size() == 1
                  && scriptEvents->descriptorTable.descriptors[0][1] == 4
                  && scriptEvents->nestedCommandsByEvent.size() == 1
                  && scriptEvents->nestedCommandsByEvent[0].size() == 1
                  && scriptEvents->nestedCommandsByEvent[0][0].markerByte == 0x2A
                  && scriptEvents->nestedCommandsByEvent[0][0].payloadBytes ==
                      std::vector<std::uint8_t>({23, 0xEE, 0xB7})
                  && scriptEvents->queue.activeEventIndex == -1
                  && scriptEvents->queue.deferredStartIndex == -1,
                  "GameApplication installs parsed descriptors/commands after native map-load queue initialization");
}



bool testStoryFactoryLoadsMapStageAndSchedulesOpeningEvents() {
    TempFile mapFile;
    TempFile stageFile;
    if (!expect(mapFile.write(makeStoryDat()),
                "13-section Story map.dat fixture must be written")
        || !expect(stageFile.write(makeStoryStageDat()),
                   "ten-row Story stage.dat fixture must be written")) {
        return false;
    }

    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);

    auto created = platform::sdl3::GameApplication::createFromStoryFiles(
        mapFile.path, stageFile.path, 0u, 7, 4, 0u,
        gameHost, managerHost, platformServices);
    if (!expect(static_cast<bool>(created),
                "Story factory must construct the first campaign stage")) {
        return false;
    }

    const auto& runtime = created.application->gameRuntime();
    const auto& mapRuntime = runtime.mapRuntime();
    const auto& stateData = mapRuntime.stateDataRuntime();
    const auto storyInventories = stateData.copyItemInventorySnapshot();
    const auto events = runtime.copyNativeScriptEventSnapshot();
    if (!expect(events.has_value(),
                "Story factory must retain its initialized Script event snapshot")) {
        return false;
    }

    return expect(created.storyMapResourceError ==
                      resources::StoryMapResourceError::none
                  && created.storyStageDataError ==
                      resources::StoryStageDataError::none,
                  "Story map.dat and stage.dat resources load independently of Free Map")
        && expect(mapRuntime.map().actualMapId == 0,
                  "the first Story stage selects map.dat section zero")
        && expect(runtime.state().ruinStateFlagsA810 ==
                      std::optional<std::array<bool, 4>>{
                          std::array<bool, 4>{{false, false, false, false}}}
                  && runtime.state().rawWordA7F4 ==
                      std::optional<std::int32_t>{100}
                  && runtime.state().rawWordA7FC ==
                      std::optional<std::int32_t>{0}
                  && runtime.state().rawWordsA814 ==
                      std::optional<std::array<std::int32_t, 5>>{
                          std::array<std::int32_t, 5>{{0, 0, 0, 0, 0}}}
                  && runtime.state().rawByteA828 ==
                      std::optional<std::uint8_t>{0}
                  && runtime.state().rawWordAC3C ==
                      std::optional<std::int32_t>{0}
                  && runtime.state().rawWordAC40 ==
                      std::optional<std::int32_t>{60}
                  && runtime.state().turnCountA7F8 ==
                      std::optional<std::int32_t>{0}
                  && runtime.state().stateLoopGateA850 ==
                      std::optional<std::int32_t>{-1}
                  && runtime.turnEndCountdownRuntime().value() == 0
                  && runtime.bombItemRuntimeState().rawFields().matchArmyIndex ==
                      std::optional<std::int32_t>{-1}
                  && runtime.bombItemRuntimeState().rawFields().lossCounters ==
                      std::optional<std::array<std::int32_t, 2>>{
                          std::array<std::int32_t, 2>{{0, 0}}},
                  "fresh Story GameStart(false) applies the native false-start reset matrix")
        && expect(!runtime.state().enteredStateMaskA7EC.has_value(),
                  "Story does not inherit the unrelated Free Map participant mask")
        && expect(runtime.state().dialogExceptionValue ==
                      std::optional<std::int32_t>{0}
                  && runtime.state().activeStateIndexA7E8 ==
                      std::optional<std::int32_t>{0}
                  && runtime.state().mapIndexA7E0 ==
                      std::optional<std::int32_t>{0}
                  && runtime.state().processSelector == 0
                  && runtime.state().turnCountA7F8 ==
                      std::optional<std::int32_t>{0},
                  "fresh Story starts at selector zero, state zero, stage zero and process zero")
        && expect(stateData.generalIndex(0) ==
                      std::optional<std::int32_t>{7}
                  && stateData.generalIndex(1) ==
                      std::optional<std::int32_t>{11}
                  && stateData.generalIndex(2) ==
                      std::optional<std::int32_t>{-1}
                  && stateData.generalIndex(3) ==
                      std::optional<std::int32_t>{10},
                  "player-selected General and three native stage.dat General selectors reach runtime STATE_DATA")
        && expect(storyInventories.has_value()
                  && (*storyInventories)[0] ==
                      std::array<std::int32_t, game::kItemInventorySlotCount>{{-1, -1, -1, -1, -1}}
                  && (*storyInventories)[1] ==
                      std::array<std::int32_t, game::kItemInventorySlotCount>{{0, 1, 2, 3, 4}}
                  && (*storyInventories)[2] ==
                      std::array<std::int32_t, game::kItemInventorySlotCount>{{5, 6, 7, 8, 9}}
                  && (*storyInventories)[3] ==
                      std::array<std::int32_t, game::kItemInventorySlotCount>{{10, 11, 12, 13, 14}},
                  "the three Story stage.dat five-slot inventories populate StateData without inventing player items")
        && expect(events->descriptorTable.descriptors.size() == 2u
                  && events->descriptorTable.descriptors[0][1] == 0u
                  && events->descriptorTable.descriptors[1][1] == 1u,
                  "first Story section retains its type-0 and type-1 opening descriptors")
        && expect(events->queue.activeEventIndex == 0
                  && events->queue.deferredStartIndex == 1,
                  "Story EventDataInit immediately reserves type-0 and defers type-1 until RunStartScript")
        && expect(events->nestedCommandsByEvent.size() == 2u
                  && events->nestedCommandsByEvent[0].size() == 1u
                  && events->nestedCommandsByEvent[1].empty(),
                  "both first-section event command vectors survive Story bootstrap");
}

bool testStoryFactoryRejectsFortySectionFreeMapContainer() {
    TempFile mapFile;
    TempFile stageFile;
    if (!expect(mapFile.write(makeFreeMapDat()),
                "40-section Free Map fixture must be written")
        || !expect(stageFile.write(makeStoryStageDat()),
                   "Story stage.dat fixture must be written")) {
        return false;
    }

    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    auto created = platform::sdl3::GameApplication::createFromStoryFiles(
        mapFile.path, stageFile.path, 0u, 7, 4, 0u,
        gameHost, managerHost, platformServices);

    return expect(!static_cast<bool>(created),
                  "Story factory must reject the Free Map DAT container")
        && expect(created.error ==
                      platform::sdl3::GameApplicationCreateError::resource_load_failed
                  && created.storyMapResourceError ==
                      resources::StoryMapResourceError::wrong_story_section_count,
                  "a 40-section freemap.dat fails with the distinct Story section-count error");
}

bool testFactoryImportsInitialNativeBaseDataForSubstituteScript() {
    TempFile file;
    if (!expect(file.write(makeFreeMapDat()),
                "BASE_DATA bootstrap fixture writes freemap.dat")) {
        return false;
    }

    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    gameHost.nativeBaseDataSnapshot = makeNativeBaseDataSnapshot();

    auto created = platform::sdl3::GameApplication::createFromFreeMapFile(
        file.path, 23, 4, 30, gameHost, managerHost, platformServices);
    if (!expect(static_cast<bool>(created),
                "Free Map factory accepts the supplied complete BASE_DATA snapshot")) {
        return false;
    }
    const auto& runtime = created.application->gameRuntime().mapRuntime();
    const auto* base = runtime.baseRuntime().base(7);
    return expect(runtime.hasNativeBaseDataSnapshot()
                      && created.baseDataSnapshotStatus ==
                          game::NativeBaseDataSnapshotStatus::success,
                  "the full raw BASE_DATA image is installed in the persistent MapRouteRuntime")
        && expect(base != nullptr
                      && base->baseTypeIndex == 3
                      && base->ownerStateIndex == 2
                      && base->soldierCounts ==
                          std::array<std::int32_t, 5>{{10, 20, 30, 40, 50}},
                  "BASE_DATA owner and all five signed soldier words are available to substituteScript");
}

bool testFactoryPassesConditionalAppearanceThroughGameHost() {
    TempFile file;
    if (!expect(file.write(makeFreeMapDat(true, 0, 1)),
                "conditional-appearance fixture writes")) {
        return false;
    }

    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    RecordingAppearanceHost predicateHost;
    predicateHost.results = {true};
    gameHost.appearanceHost = &predicateHost;

    auto created = platform::sdl3::GameApplication::createFromFreeMapFile(
        file.path, 23, 4, 2, gameHost, managerHost, platformServices);
    if (!expect(static_cast<bool>(created),
                "Free Map factory accepts a conditional descriptor when IsEventAppear returns true")) {
        return false;
    }
    const auto snapshot =
        created.application->gameRuntime().copyNativeScriptEventSnapshot();
    return expect(predicateHost.calls == std::vector<std::size_t>{0},
                  "Free Map factory asks the supplied GameEngineHost predicate for the conditional record")
        && expect(snapshot.has_value()
                      && snapshot->queue.activeEventIndex == 0,
                  "the predicate result reaches the engine-owned EventDataInit queue");
}

bool testFactoryUsesStateDataHeadPresenceForConditionType4() {
    TempFile file;
    const std::array<std::int8_t, game::kStateCount> headSeeds{{
        -1, 7, 9, 11
    }};
    if (!expect(file.write(makeFreeMapDat(
                    true, 0, 1, 4, 0, 0, headSeeds)),
                "category-4 STATE_DATA head fixture writes")) {
        return false;
    }

    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);

    auto created = platform::sdl3::GameApplication::createFromFreeMapFile(
        file.path, 23, 4, 2, gameHost, managerHost, platformServices);
    if (!expect(static_cast<bool>(created),
                "Free Map factory accepts category-4 predicate from initial STATE_DATA")) {
        return false;
    }

    const auto snapshot =
        created.application->gameRuntime().copyNativeScriptEventSnapshot();
    const auto& stateData =
        created.application->gameRuntime().mapRuntime().stateDataRuntime();
    return expect(snapshot.has_value()
                      && snapshot->queue.activeEventIndex == 0,
                  "initial STATE_DATA head-absent result reserves the type-0 event")
        && expect(stateData.mainHeadBaseIndex(0) ==
                      std::optional<std::int32_t>{-1}
                      && stateData.mainHeadBaseIndex(1) ==
                      std::optional<std::int32_t>{7},
                  "the EventDataInit predicate and long-lived MapRouteRuntime use the same MapState head-base seeds")
        && expect(calls.empty(),
                  "category-4 bootstrap does not need the injected appearance host");
}

bool testFactoryUsesGameEntryMaskForConditionType5() {
    TempFile file;
    if (!expect(file.write(makeFreeMapDat(
                    true, 0, 1, 5, 31, 1)),
                "category-5 entry-mask fixture writes")) {
        return false;
    }

    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    gameHost.enteredStateMask = std::uint32_t{1} << 31u;

    auto created = platform::sdl3::GameApplication::createFromFreeMapFile(
        file.path, 23, 4, 2, gameHost, managerHost, platformServices);
    if (!expect(static_cast<bool>(created),
                "Free Map factory accepts category-5 appearance from Game +0xA7EC")) {
        return false;
    }

    const auto snapshot =
        created.application->gameRuntime().copyNativeScriptEventSnapshot();
    return expect(snapshot.has_value()
                      && snapshot->queue.activeEventIndex == 0,
                  "category-5 mask comparison reserves the initial type-0 event")
        && expect(created.application->gameRuntime().state().enteredStateMaskA7EC ==
                      gameHost.enteredStateMask,
                  "the same Game +0xA7EC value is retained in engine-owned Game state")
        && expect(gameHost.enteredStateMask.has_value()
                      && calls.empty(),
                  "category-5 bootstrap does not need the injected appearance or presentation host");
}

bool testFactoryUsesSameNativeStateDataInventoryForEventInitAndRuntime() {
    TempFile file;
    if (!expect(file.write(makeFreeMapDat(
                    true, 0, 1, 2, 0, 42,
                    {{5, 7, 9, 11}}, 1)),
                "category-2 raw-inventory bootstrap fixture writes")) {
        return false;
    }

    game::StateDataItemInventorySnapshot inventories{{
        {{42, 42, -1, -1, -1}},
        {{7, -1, -1, -1, -1}},
        {{-1, -1, -1, -1, -1}},
        {{-1, -1, -1, -1, -1}}
    }};
    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    gameHost.nativeStateDataSnapshot =
        makeStateDataSnapshotWithInventory(inventories);
    RecordingAppearanceHost predicateHost;
    predicateHost.results = {std::nullopt};
    gameHost.appearanceHost = &predicateHost;

    auto created = platform::sdl3::GameApplication::createFromFreeMapFile(
        file.path, 23, 4, 2, gameHost, managerHost, platformServices);
    if (!expect(static_cast<bool>(created),
                "Free Map factory accepts category-2 appearance from imported STATE_DATA inventory")) {
        return false;
    }

    const auto& mapRuntime = created.application->gameRuntime().mapRuntime();
    const auto inventory =
        mapRuntime.stateDataRuntime().copyItemInventorySnapshot();
    const auto scriptSnapshot =
        created.application->gameRuntime().copyNativeScriptEventSnapshot();
    return expect(mapRuntime.hasNativeStateDataSnapshot()
                      && inventory == std::optional<game::StateDataItemInventorySnapshot>{
                          inventories},
                  "the same full raw inventory image is installed in long-lived MapRouteRuntime")
        && expect(created.application->gameRuntime().state().stateGeneralIdsA14[0] ==
                      std::optional<std::int32_t>{0}
                      && created.application->gameRuntime().state().stateGeneralIdsA14[3] ==
                      std::optional<std::int32_t>{0},
                  "Game-side General IDs are hydrated from the authoritative raw STATE_DATA +0x14 words")
        && expect(scriptSnapshot.has_value()
                      && scriptSnapshot->queue.activeEventIndex == 0,
                  "EventDataInit counts the imported state-0 item matches and reserves the event")
        && expect(predicateHost.calls.empty(),
                  "category-2 bootstrap evaluates the owned inventory without injected predicate fallback");
}

bool testFactoryWithoutNativeInventorySnapshotRetainsCategory2HostFallback() {
    TempFile file;
    if (!expect(file.write(makeFreeMapDat(
                    true, 0, 1, 2, 0, 42,
                    {{5, 7, 9, 11}}, 0)),
                "category-2 missing-inventory bootstrap fixture writes")) {
        return false;
    }

    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    RecordingAppearanceHost predicateHost;
    predicateHost.results = {true};
    gameHost.appearanceHost = &predicateHost;

    auto created = platform::sdl3::GameApplication::createFromFreeMapFile(
        file.path, 23, 4, 2, gameHost, managerHost, platformServices);
    if (!expect(static_cast<bool>(created),
                "missing raw inventory remains supported through the injected native predicate service")) {
        return false;
    }

    const auto snapshot =
        created.application->gameRuntime().copyNativeScriptEventSnapshot();
    return expect(!created.application->gameRuntime().mapRuntime()
                       .hasNativeStateDataSnapshot()
                      && snapshot.has_value()
                      && snapshot->queue.activeEventIndex == 0,
                  "host fallback reserves the initial event without inventing a native inventory")
        && expect(!created.application->gameRuntime().state().stateGeneralIdsA14[0].has_value()
                       && !created.application->gameRuntime().mapRuntime()
                              .stateDataRuntime().generalIndex(0).has_value(),
                   "the factory leaves Game/STATE_DATA General IDs unknown when neither raw data nor SetRegulation supplies them")
        && expect(predicateHost.calls == std::vector<std::size_t>{0},
                  "the application appearance host is called exactly once for the missing inventory");
}

bool testFactoryRejectsUnknownConditionalAppearance() {
    TempFile file;
    if (!expect(file.write(makeFreeMapDat(true, 1, 1)),
                "unknown-appearance fixture writes")) {
        return false;
    }

    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    RecordingAppearanceHost predicateHost;
    predicateHost.results = {std::nullopt};
    gameHost.appearanceHost = &predicateHost;

    auto created = platform::sdl3::GameApplication::createFromFreeMapFile(
        file.path, 23, 4, 2, gameHost, managerHost, platformServices);
    return expect(created.error ==
                      platform::sdl3::GameApplicationCreateError::script_event_init_failed
                      && created.scriptEventInitError ==
                          script::ScriptEventMapInitError::unknown_appearance_result
                      && created.application == nullptr,
                  "unknown IsEventAppear is reported as an explicit Free Map initialization failure")
        && expect(predicateHost.calls == std::vector<std::size_t>{0},
                  "the failed bootstrap actually evaluated the injected predicate");
}

bool testFactoryCategoryZeroGetSoldierNeutralNeedsNoArmySnapshot() {
    TempFile file;
    if (!expect(file.write(makeFreeMapDat(
                    true, 0, 1, 0, 2, 0, {{5, 7, 9, 11}}, 0, 3, 20)),
                "neutral GetSoldier fixture writes")) {
        return false;
    }

    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);

    auto created = platform::sdl3::GameApplication::createFromFreeMapFile(
        file.path, 23, 4, 0, gameHost, managerHost, platformServices);
    if (!expect(static_cast<bool>(created),
                "Free Map category-0 type-2 argument 0 resolves without ARMY_DATA")) {
        return false;
    }
    const auto snapshot =
        created.application->gameRuntime().copyNativeScriptEventSnapshot();
    return expect(snapshot.has_value()
                      && snapshot->queue.activeEventIndex == 0,
                  "BASE_DATA neutral soldier slot 24 compares greater than 20 and reserves the event")
        && expect(created.application->gameRuntime().mapRuntime()
                      .nativeGetSoldierCount(-1) ==
                      std::optional<std::int32_t>{24},
                  "the long-lived MapRouteRuntime retains the same neutral GetSoldier result")
        && expect(!created.application->gameRuntime().mapRuntime()
                       .hasCompleteNativeArmyDataSnapshot(),
                  "neutral GetSoldier does not require the thirty-row army table");
}

bool testFactoryCategoryZeroGetSoldierFactionUsesInitialArmySnapshot() {
    TempFile file;
    if (!expect(file.write(makeFreeMapDat(
                    true, 0, 1, 0, 2, 0, {{5, 7, 9, 11}}, 3, 3, 30)),
                "faction GetSoldier fixture writes")) {
        return false;
    }

    game::NativeArmyDataSnapshot armies{};
    for (auto& row : armies) {
        row = game::ArmyRouteState{}.rawWords();
        row[0] = -1;
        row[2] = 0;
    }
    armies[0][0] = 2;
    armies[0][2] = 40; // expression argument 3 maps to GetSoldier(state 2).

    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    gameHost.nativeArmyDataSnapshot = armies;

    auto created = platform::sdl3::GameApplication::createFromFreeMapFile(
        file.path, 23, 4, game::kNativeArmyDataRecordCount,
        gameHost, managerHost, platformServices);
    if (!expect(static_cast<bool>(created),
                "Free Map category-0 type-2 argument 3 resolves from supplied ARMY_DATA")) {
        return false;
    }
    const auto snapshot =
        created.application->gameRuntime().copyNativeScriptEventSnapshot();
    const auto soldierCount =
        created.application->gameRuntime().mapRuntime().nativeGetSoldierCount(2);
    return expect(snapshot.has_value()
                      && snapshot->queue.activeEventIndex == 0,
                  "matching owner-2 army count 40 compares greater than 30 and reserves the event")
        && expect(soldierCount == std::optional<std::int32_t>{40}
                      && created.application->gameRuntime().mapRuntime()
                          .hasCompleteNativeArmyDataSnapshot(),
                  "the same complete raw thirty-row army image is installed in the long-lived MapRouteRuntime");
}

bool testFactoryCategoryZeroGetSoldierMissingArmyUsesPredicateHostFallback() {
    TempFile file;
    if (!expect(file.write(makeFreeMapDat(
                    true, 0, 1, 0, 2, 0, {{5, 7, 9, 11}}, 3, 3, 30)),
                "missing army GetSoldier fixture writes")) {
        return false;
    }

    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    RecordingAppearanceHost predicateHost;
    predicateHost.results = {true};
    gameHost.appearanceHost = &predicateHost;

    auto created = platform::sdl3::GameApplication::createFromFreeMapFile(
        file.path, 23, 4, 30, gameHost, managerHost, platformServices);
    return expect(static_cast<bool>(created)
                      && predicateHost.calls == std::vector<std::size_t>{0},
                  "unavailable faction GetSoldier source remains delegated to IsEventAppear host")
        && expect(!created.application->gameRuntime().mapRuntime()
                       .hasCompleteNativeArmyDataSnapshot(),
                  "bootstrap does not synthesize thirty empty army rows to force a numeric result");
}

bool testFactoryCategoryZeroGetExpressionVariableTypeZeroArgumentTwoUsesScriptTimerValue() {
    const auto makeTimerExpressionFixture = [] {
        return makeFreeMapDat(
            true,
            0,  // type-0 EventDataInit candidate
            1,  // nonzero IsEventAppear condition
            0,  // ConditionCheck category 0
            0,  // GetExpressionVariable type 0
            0,  // signed BE16 argument high byte
            {{5, 7, 9, 11}},
            2,  // signed BE16 argument low byte: GetExpressionVariable arg 2
            3,  // signed greater-than comparison
            1); // immediate right operand
    };

    // Script +0x10 = 90 -> signed 90/30 = 3; 3 > 1 reserves type 0.
    TempFile trueFile;
    if (!expect(trueFile.write(makeTimerExpressionFixture()),
                "type-0/argument-2 true fixture writes")) {
        return false;
    }
    std::vector<std::string> trueCalls;
    RecordingServices truePlatform(trueCalls);
    RecordingManagerHost trueManager(trueCalls);
    RecordingGameHost trueHost(trueCalls);
    trueHost.initialScriptTimerValue = 90;
    auto trueCreated = platform::sdl3::GameApplication::createFromFreeMapFile(
        trueFile.path, 23, 4, 0, trueHost, trueManager, truePlatform);
    if (!expect(static_cast<bool>(trueCreated),
                "known Script +0x10 resolves the native EventDataInit expression")) {
        return false;
    }
    const auto trueSnapshot =
        trueCreated.application->gameRuntime().copyNativeScriptEventSnapshot();
    if (!expect(trueSnapshot.has_value()
                    && trueSnapshot->queue.activeEventIndex == 0
                    && trueCreated.application->gameRuntime().state()
                           .scriptTimerValueA714 == std::optional<std::int32_t>{90},
                "the 90/30 value reserves the event and is retained by the long-lived GameEngine")) {
        return false;
    }

    // Script +0x10 = 30 -> 1; 1 > 1 is false and native false is final.
    TempFile falseFile;
    if (!expect(falseFile.write(makeTimerExpressionFixture()),
                "type-0/argument-2 false fixture writes")) {
        return false;
    }
    std::vector<std::string> falseCalls;
    RecordingServices falsePlatform(falseCalls);
    RecordingManagerHost falseManager(falseCalls);
    RecordingGameHost falseHost(falseCalls);
    falseHost.initialScriptTimerValue = 30;
    RecordingAppearanceHost hostTrue;
    hostTrue.results = {true};
    falseHost.appearanceHost = &hostTrue;
    auto falseCreated = platform::sdl3::GameApplication::createFromFreeMapFile(
        falseFile.path, 23, 4, 0, falseHost, falseManager, falsePlatform);
    if (!expect(static_cast<bool>(falseCreated),
                "known false native timer expression completes bootstrap")) {
        return false;
    }
    const auto falseSnapshot =
        falseCreated.application->gameRuntime().copyNativeScriptEventSnapshot();
    if (!expect(falseSnapshot.has_value()
                    && falseSnapshot->queue.activeEventIndex == -1
                    && falseHost.appearanceHost != nullptr
                    && hostTrue.calls.empty(),
                "native 30/30 result is false and cannot be replaced by injected host true")) {
        return false;
    }

    // Without a Game/save timer image the built-in source stays unavailable.
    // The existing injected whole-predicate path remains usable.
    TempFile unknownFile;
    if (!expect(unknownFile.write(makeTimerExpressionFixture()),
                "unknown type-0/argument-2 fixture writes")) {
        return false;
    }
    std::vector<std::string> unknownCalls;
    RecordingServices unknownPlatform(unknownCalls);
    RecordingManagerHost unknownManager(unknownCalls);
    RecordingGameHost unknownHost(unknownCalls);
    RecordingAppearanceHost fallbackTrue;
    fallbackTrue.results = {true};
    unknownHost.appearanceHost = &fallbackTrue;
    auto unknownCreated = platform::sdl3::GameApplication::createFromFreeMapFile(
        unknownFile.path, 23, 4, 0, unknownHost, unknownManager, unknownPlatform);
    if (!expect(static_cast<bool>(unknownCreated),
                "missing initial timer value uses the injected appearance fallback")) {
        return false;
    }
    const auto unknownSnapshot =
        unknownCreated.application->gameRuntime().copyNativeScriptEventSnapshot();
    return expect(fallbackTrue.calls == std::vector<std::size_t>{0}
                      && unknownSnapshot.has_value()
                      && unknownSnapshot->queue.activeEventIndex == 0,
                  "unknown Script +0x10 remains unavailable rather than defaulting to zero");
}

bool testFactoryCategoryZeroGetAliveStateCountUsesRuinFlags() {
    TempFile file;
    if (!expect(file.write(makeFreeMapDat(
                    true, 1, 1, 0, 0, 0, {{5, 7, 9, 11}}, 0, 3, 1, 40)),
                "alive-state count EventDataInit fixture writes")) {
        return false;
    }

    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    gameHost.enteredStateMask = 0x07u;
    gameHost.ruinStateFlags =
        std::array<bool, 4>{{false, true, false, true}};

    auto created = platform::sdl3::GameApplication::createFromFreeMapFile(
        file.path, 23, 4, 0, gameHost, managerHost, platformServices);
    if (!expect(static_cast<bool>(created),
                "Free Map category0/type0/argument0 resolves from the initial Game ruin state")) {
        return false;
    }
    const auto snapshot =
        created.application->gameRuntime().copyNativeScriptEventSnapshot();
    return expect(snapshot.has_value()
                      && snapshot->descriptorTable.descriptors.size() == 40
                      && snapshot->queue.activeEventIndex == -1
                      && snapshot->queue.deferredStartIndex == 39,
                  "two live selected states compare greater than one and leave the final type-1 deferred slot")
        && expect(created.application->gameRuntime().state().enteredStateMaskA7EC ==
                      std::optional<std::uint32_t>{0x07u}
                      && created.application->gameRuntime().state().ruinStateFlagsA810 ==
                          gameHost.ruinStateFlags,
                  "the initial mask and four ruin bytes are retained by the long-lived GameEngine");
}

bool testFactoryCategoryZeroGetAliveStateCountFalseIsFinal() {
    TempFile file;
    if (!expect(file.write(makeFreeMapDat(
                    true, 1, 1, 0, 0, 0, {{5, 7, 9, 11}}, 0, 3, 0, 40)),
                "zero-alive-state EventDataInit fixture writes")) {
        return false;
    }

    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    gameHost.enteredStateMask = 0x03u;
    gameHost.ruinStateFlags =
        std::array<bool, 4>{{true, true, false, false}};
    RecordingAppearanceHost hostTrue;
    hostTrue.results = {true};
    gameHost.appearanceHost = &hostTrue;

    auto created = platform::sdl3::GameApplication::createFromFreeMapFile(
        file.path, 23, 4, 0, gameHost, managerHost, platformServices);
    if (!expect(static_cast<bool>(created),
                "native false alive-state expression is a successful EventDataInit")) {
        return false;
    }
    const auto snapshot =
        created.application->gameRuntime().copyNativeScriptEventSnapshot();
    return expect(snapshot.has_value()
                      && snapshot->descriptorTable.descriptors.size() == 40
                      && snapshot->queue.activeEventIndex == -1
                      && snapshot->queue.deferredStartIndex == -1,
                  "zero alive selected states fail the native greater-than-zero comparison for every deferred record")
        && expect(hostTrue.calls.empty(),
                  "external IsEventAppear true cannot override the native alive-state count false");
}

bool testFactoryCategoryZeroGetAliveStateCountWithoutRuinSnapshotUsesHostFallback() {
    TempFile file;
    if (!expect(file.write(makeFreeMapDat(
                    true, 1, 1, 0, 0, 0, {{5, 7, 9, 11}}, 0, 3, 0, 40)),
                "unknown alive-state EventDataInit fixture writes forty descriptors")) {
        return false;
    }

    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    gameHost.enteredStateMask = 0x01u;
    RecordingAppearanceHost hostTrue;
    hostTrue.results.assign(40, std::optional<bool>{true});
    gameHost.appearanceHost = &hostTrue;

    auto created = platform::sdl3::GameApplication::createFromFreeMapFile(
        file.path, 23, 4, 0, gameHost, managerHost, platformServices);
    if (!expect(static_cast<bool>(created),
                "unknown alive-state inputs successfully use the injected appearance host")) {
        return false;
    }

    const auto snapshot =
        created.application->gameRuntime().copyNativeScriptEventSnapshot();
    if (!expect(snapshot.has_value()
                    && snapshot->descriptorTable.descriptors.size() == 40,
                "the selected DAT section actually contains forty event descriptors")) {
        return false;
    }
    if (!expect(hostTrue.calls.size() == 40
                    && hostTrue.calls.front() == 0
                    && hostTrue.calls.back() == 39,
                "all forty unknown category-0 conditions call IsEventAppear in event-index order")) {
        return false;
    }
    return expect(snapshot->queue.activeEventIndex == -1
                      && snapshot->queue.deferredStartIndex == 39,
                  "the final passing type-1 record owns the single deferred-start slot")
        && expect(!created.application->gameRuntime().state()
                       .ruinStateFlagsA810.has_value(),
                  "Free Map bootstrap preserves missing ruin-state ownership as unknown");
}

bool testFactorySeedsFreshFreeMapTeamIndicesFromInitState() {
    TempFile file;
    if (!expect(file.write(makeFreeMapDat(false)),
                "synthetic Free Map DAT without the SetRegulation override must be written")) {
        return false;
    }

    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    auto created = platform::sdl3::GameApplication::createFromFreeMapFile(
        file.path, 23, 4, 2, gameHost, managerHost, platformServices);
    if (!expect(static_cast<bool>(created),
                "factory must still create a session without the team-index override")) {
        return false;
    }

    const auto& stateData =
        created.application->gameRuntime().mapRuntime().stateDataRuntime();
    return expect(stateData.mainHeadBaseIndex(2) ==
                      std::optional<std::int32_t>{9},
                  "the unconditional +0x04 map seed remains available")
        && expect(stateData.teamIndex(0) == std::optional<std::int32_t>{0}
                  && stateData.teamIndex(1) == std::optional<std::int32_t>{1}
                  && stateData.teamIndex(2) == std::optional<std::int32_t>{2}
                  && stateData.teamIndex(3) == std::optional<std::int32_t>{3},
                  "fresh Free Map Game::initState writes each StateData row's team index")
        && expect(created.application->gameRuntime().state().difficultyIndexA7F0 ==
                      std::optional<std::int32_t>{1}
                  && stateData.nativeComputerItemSelectionSlotOverride(0) ==
                      std::optional<std::int32_t>{-1}
                  && stateData.nativeComputerItemTargetBaseIndex(0) ==
                      std::optional<std::int32_t>{-1}
                  && stateData.nativeComputerItemCooldown(0) ==
                      std::optional<std::int32_t>{360},
                  "fresh Free Map initializes Normal difficulty and its AI item selection/cooldown words")
        && expect(stateData.bombTargetBaseIndex(2) == std::optional<std::int32_t>{-1}
                  && stateData.bombDurationSlot7(2) == std::optional<std::int32_t>{0}
                  && stateData.fieldHqBaseIndex(2) == std::optional<std::int32_t>{-1}
                  && stateData.fieldHqDurationSlot8(2) == std::optional<std::int32_t>{0},
                  "Bomb/Field-HQ defaults remain independent of team regulation");
}

bool testFactorySeedsInitialSallyModeGlobals() {
    TempFile file;
    if (!expect(file.write(makeFreeMapDat()),
                "Sally globals fixture writes freemap.dat")) {
        return false;
    }

    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    gameHost.initialSallyModeRawFields =
        game::SallyModeRawFields{7, 1, 3, 5, std::nullopt};

    auto created = platform::sdl3::GameApplication::createFromFreeMapFile(
        file.path, 23, 4, 30, gameHost, managerHost, platformServices);
    if (!expect(static_cast<bool>(created),
                "Free Map factory accepts the optional initial Sally Game owner fields")) {
        return false;
    }

    const auto& fields =
        created.application->gameRuntime().sallyModeRuntimeState().rawFields();
    return expect(fields.selectedBaseIndex == std::optional<std::int32_t>{7}
                      && fields.modeFlag == std::optional<std::uint8_t>{1}
                      && fields.activeStateIndex == std::optional<std::int32_t>{3}
                      && fields.provisionalArmyIndex ==
                          std::optional<std::int32_t>{5},
                  "Free Map bootstrap preserves Game +0xA620/+0xA698/+0xA7E8/+0xABB8 without fabricating missing fields");
}

bool testFactoryRejectsInvalidNativeBaseDataSnapshot() {
    TempFile file;
    if (!expect(file.write(makeFreeMapDat()),
                "invalid BASE_DATA fixture writes freemap.dat")) {
        return false;
    }

    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    auto invalidSnapshot = makeNativeBaseDataSnapshot();
    game::base_data_native_snapshot_detail::writeUInt32LE(
        invalidSnapshot[7], 0x34, 999u);
    gameHost.nativeBaseDataSnapshot = invalidSnapshot;

    const auto created = platform::sdl3::GameApplication::createFromFreeMapFile(
        file.path, 23, 4, 30, gameHost, managerHost, platformServices);
    return expect(!created
                      && created.error ==
                          platform::sdl3::GameApplicationCreateError::native_base_data_snapshot_restore_failed
                      && created.baseDataSnapshotStatus ==
                          game::NativeBaseDataSnapshotStatus::invalid_neighbor_index
                      && created.application == nullptr,
                  "invalid host-supplied BASE_DATA is rejected with its exact validation status");
}

bool testFactorySeedsLoadedSaveDataSkipGroup2BeforeEventCtrl() {
    TempFile file;
    if (!expect(file.write(makeFreeMapDat()),
                "SaveData::Skip bootstrap fixture writes freemap.dat")) {
        return false;
    }

    const std::filesystem::path preferenceRoot =
        file.path.string() + ".preferences";
    std::error_code fileError{};
    std::filesystem::remove_all(preferenceRoot, fileError);

    game::SaveDataSkipSnapshot saved{};
    saved.introductionMarkers[9] = true;
    saved.group2Words = {{
        0x80000001u, 2u, 3u, 4u, 5u, 6u, 7u, 8u,
        9u, 10u, 11u, 12u, 13u, 14u, 15u, 0xFEDCBA98u
    }};
    const auto bytes = saved.encodeLittleEndianBytes();
    platform::sdl3::Sdl3SaveDataSkipFileStore writer(preferenceRoot);
    if (!expect(writer.writeAndSynchronize(
                    game::kSaveDataSkipPreferenceKey,
                    bytes.data(), bytes.size()),
                "native direct_flag.dat fixture is written through the SDL3 file store")) {
        std::filesystem::remove_all(preferenceRoot, fileError);
        return false;
    }

    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    auto created = platform::sdl3::GameApplication::createFromFreeMapFile(
        file.path, 23, 4, 2, gameHost, managerHost, platformServices,
        preferenceRoot);
    if (!expect(static_cast<bool>(created)
                    && created.saveDataSkipLoadStatus ==
                        script::SaveDataSkipLoadStatus::loaded
                    && gameHost.scriptEventFlagPersistenceHost() != nullptr,
                "GameApplication owns, loads and binds SaveData::Skip before Free Map EventDataInit")) {
        std::filesystem::remove_all(preferenceRoot, fileError);
        return false;
    }

    const auto scriptSnapshot =
        created.application->gameRuntime().copyNativeScriptEventSnapshot();
    if (!expect(scriptSnapshot.has_value()
                    && scriptSnapshot->eventFlags.group2 == saved.group2Words,
                "all sixteen loaded group-2 words seed the owned Script snapshot before EventCtrl")) {
        std::filesystem::remove_all(preferenceRoot, fileError);
        return false;
    }

    auto updated = saved.group2Words;
    updated[3] = 0xAABBCCDDu;
    auto* persistence = gameHost.resolvedScriptEventFlagPersistenceHost();
    if (!expect(persistence != nullptr
                    && persistence->saveSkipGroup2Words(updated),
                "the bound GameEngineHost service persists subsequent group-2 mutations")) {
        std::filesystem::remove_all(preferenceRoot, fileError);
        return false;
    }

    platform::sdl3::Sdl3SaveDataSkipServices reloaded(preferenceRoot);
    const bool introMarkerSaved = created.application->markIntroductionSkip(10u);
    const auto reloadStatus = reloaded.load();
    const bool persisted = introMarkerSaved
        && reloadStatus == script::SaveDataSkipLoadStatus::loaded
        && reloaded.persistenceHost().snapshot().introductionMarkers[9]
        && reloaded.persistenceHost().snapshot().introductionMarkers[10]
        && reloaded.persistenceHost().snapshot().group2Words == updated;
    std::filesystem::remove_all(preferenceRoot, fileError);
    return expect(persisted,
                  "one shared direct_flag.dat retains Introduction markers while GameEngine saves group2");
}

bool testFactoryRejectsMalformedSaveDataSkipBeforeEventDataInit() {
    TempFile file;
    if (!expect(file.write(makeFreeMapDat()),
                "malformed Skip fixture writes freemap.dat")) {
        return false;
    }

    const std::filesystem::path preferenceRoot =
        file.path.string() + ".malformed-preferences";
    std::error_code fileError{};
    std::filesystem::remove_all(preferenceRoot, fileError);
    std::filesystem::create_directories(preferenceRoot, fileError);
    if (fileError) return false;
    {
        std::ofstream output(
            preferenceRoot / game::kSaveDataSkipPreferenceKey,
            std::ios::binary | std::ios::trunc);
        const std::array<std::uint8_t, 17> shortBlob{};
        output.write(reinterpret_cast<const char*>(shortBlob.data()),
                     static_cast<std::streamsize>(shortBlob.size()));
    }

    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    auto created = platform::sdl3::GameApplication::createFromFreeMapFile(
        file.path, 23, 4, 2, gameHost, managerHost, platformServices,
        preferenceRoot);
    const bool rejected =
        !created
        && created.error ==
            platform::sdl3::GameApplicationCreateError::save_data_skip_load_failed
        && created.saveDataSkipLoadStatus ==
            script::SaveDataSkipLoadStatus::malformed_blob
        && created.application == nullptr
        && gameHost.resolvedScriptEventFlagPersistenceHost() == nullptr;
    std::filesystem::remove_all(preferenceRoot, fileError);
    return expect(rejected,
                  "malformed direct_flag.dat stops application creation before the first Script EventDataInit");
}

bool testFactoryPreservesResourceAndMapIdErrors() {
    TempFile file;
    if (!expect(file.write(makeFreeMapDat()),
                "synthetic 40-section freemap.dat must be written")) {
        return false;
    }

    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);

    auto invalidId = platform::sdl3::GameApplication::createFromFreeMapFile(
        file.path, resources::kFreeMapSectionCount, 4, 0,
        gameHost, managerHost, platformServices);

    const auto missingPath = file.path.string() + ".missing";
    auto missingFile = platform::sdl3::GameApplication::createFromFreeMapFile(
        missingPath, 0, 4, 0, gameHost, managerHost, platformServices);

    return expect(!invalidId
                  && invalidId.error ==
                     platform::sdl3::GameApplicationCreateError::resource_load_failed
                  && invalidId.scenarioError ==
                     resources::FreeMapScenarioError::invalid_map_id
                  && invalidId.application == nullptr,
                  "invalid actual map ID returns its exact loader error")
        && expect(!missingFile
                  && missingFile.error ==
                     platform::sdl3::GameApplicationCreateError::resource_load_failed
                  && missingFile.scenarioError ==
                     resources::FreeMapScenarioError::resource_load_failed
                  && missingFile.application == nullptr,
                  "missing freemap.dat returns an explicit resource error");
}

bool testFreeMapViewHostFullInventoryReplacementFlow() {
    const auto makeFullInventory = [] {
        game::StateDataItemInventorySnapshot inventory{};
        for (auto& row : inventory) row.fill(-1);
        inventory[0] = {{1, 4, 8, 12, 16}};
        return inventory;
    };
    const auto makeDropRequest = [] {
        engine::NativeItemDropResult result{};
        result.status = engine::NativeItemDropStatus::success;
        result.activeOwnerPresentationRequested = true;
        result.activeStateMatchKnown = true;
        result.inventoryStateIndex = 0;
        result.inventoryFull = true;
        result.requestedDialogMode = 3;
        result.requestedItemGetStyle = 4;
        result.requestedGameA880 = 1;
        result.requestedGameA884 = 25;
        result.requestedSendStateData = true;
        return result;
    };
    const auto sendKey = [](platform::sdl3::FreeMapViewHost& host,
                            SDL_Keycode key) {
        platform::sdl3::PlatformEvent event{};
        event.type = platform::sdl3::PlatformEventType::key_down;
        event.code = key;
        host.onPlatformEvent(event);
    };

    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    script::ScriptEventRuntimeSnapshot initialScriptEvents{};
    runtime.restoreNativeScriptEventSnapshot(initialScriptEvents);
    platform::sdl3::FreeMapViewHost host;
    if (!expect(runtime.mapRuntime().stateDataRuntime().setGeneralIndex(0, 0)
                    && host.setEnteredStateMaskA7EC(0x01u),
                "the already-started Free Map fixture owns active State 0 and its General")
        || !expect(host.attachRuntime(runtime),
                "ItemDrop replacement host attaches after active participant setup")
        || !expect(runtime.mapRuntime().stateDataRuntime()
                       .setItemInventorySnapshot(makeFullInventory()),
                   "the active player's five-slot inventory is installed")) {
        return false;
    }

    const auto drop = makeDropRequest();
    if (!expect(host.presentNativeItemDrop(drop) && host.itemGetVisible(),
                "native ItemDrop request opens the ItemGet presentation")) {
        return false;
    }

    sendKey(host, SDLK_RETURN);
    if (!expect(!host.itemGetVisible() && host.itemFullMessageVisible()
                    && !host.itemReplacementVisible(),
                "dismissing ItemGet advances to the native FullItemMessage stage")) {
        return false;
    }

    sendKey(host, SDLK_RETURN);
    if (!expect(!host.itemFullMessageVisible() && host.itemReplacementVisible()
                    && host.itemReplacementSelectedSlot() == 0,
                "dismissing FullItemMessage opens ReplaceItem with raw slot0 selected")) {
        return false;
    }

    sendKey(host, SDLK_DOWN);
    sendKey(host, SDLK_DOWN);
    if (!expect(host.itemReplacementSelectedSlot() == 2,
                "ReplaceItem keyboard selection moves through the five raw slots")) {
        return false;
    }

    sendKey(host, SDLK_RETURN);
    const auto replaced =
        runtime.mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
    const game::StateDataItemInventorySlots expectedRow{{
        1, 4, 25, 12, 16
    }};
    if (!expect(!host.itemReplacementVisible()
                    && replaced.has_value()
                    && (*replaced)[0] == expectedRow,
                "confirming ReplaceItem commits the reward into the selected raw slot only")) {
        return false;
    }

    engine::GameEngineRuntime cancelRuntime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    script::ScriptEventRuntimeSnapshot cancelScriptEvents{};
    cancelRuntime.restoreNativeScriptEventSnapshot(cancelScriptEvents);
    platform::sdl3::FreeMapViewHost cancelHost;
    if (!expect(cancelRuntime.mapRuntime().stateDataRuntime().setGeneralIndex(0, 0)
                    && cancelHost.setEnteredStateMaskA7EC(0x01u),
                "the cancellation fixture owns an active participant and General")
        || !expect(cancelHost.attachRuntime(cancelRuntime),
                "the cancellation host attaches independently after participant setup")
        || !expect(cancelRuntime.mapRuntime().stateDataRuntime()
                       .setItemInventorySnapshot(makeFullInventory()),
                   "the cancellation inventory fixture is installed")
        || !expect(cancelHost.presentNativeItemDrop(drop),
                   "the cancellation flow accepts the same native ItemDrop result")) {
        return false;
    }
    sendKey(cancelHost, SDLK_RETURN);
    sendKey(cancelHost, SDLK_RETURN);
    if (!expect(cancelHost.itemReplacementVisible(),
                "the cancellation flow reaches ReplaceItem")) {
        return false;
    }
    sendKey(cancelHost, SDLK_ESCAPE);
    const auto cancelled =
        cancelRuntime.mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
    return expect(!cancelHost.itemReplacementVisible()
                      && cancelled.has_value()
                      && *cancelled == makeFullInventory(),
                  "cancelling ReplaceItem leaves all five original inventory slots unchanged");
}

bool testFreeMapViewHostStageConfigGatesInventoryAndStartup() {
    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    runtime.state().difficultyIndexA7F0 = 1;

    script::ScriptEventRuntimeSnapshot scriptEvents{};
    scriptEvents.queue.activeEventIndex = 0;
    scriptEvents.queue.commandCursor = 0;
    scriptEvents.queue.operationState = -1;
    scriptEvents.queue.deferredStartIndex = 1;
    scriptEvents.queue.scriptFuncContinuationGateB48 = 0;
    runtime.restoreNativeScriptEventSnapshot(scriptEvents);

    platform::sdl3::FreeMapViewHost host;
    if (!expect(host.enableStageConfigScreen(),
                "the standalone viewer can opt into StageConfig before attach")
        || !expect(host.attachRuntime(runtime),
                   "the StageConfig-enabled Free Map host attaches")
        || !expect(host.stageConfigVisible()
                       && !host.participantSetupVisible()
                       && host.scriptIsRunning()
                       && runtime.state().difficultyIndexA7F0 ==
                           std::optional<std::int32_t>{1}
                       && runtime.state().freeMapInitialItemCountA82C ==
                           std::optional<std::int32_t>{2},
                   "fresh StageConfig opens with native defaults and gates startup")) {
        return false;
    }

    const auto inventoryBefore =
        runtime.mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
    const auto queueBefore = runtime.copyNativeScriptEventSnapshot();
    if (!expect(!inventoryBefore.has_value()
                    && !runtime.mapRuntime().stateDataRuntime()
                            .hasItemInventoryProjection(),
                "the unconfirmed StageConfig has not generated any inventory projection")
        || !expect(queueBefore.has_value()
                    && queueBefore->queue.deferredStartIndex == 1
                    && queueBefore->queue.pendingEventIndices[0] == -1
                    && queueBefore->queue.scriptFuncContinuationGateB48 == 0,
                   "the startup event queue remains untouched until StageConfig confirmation")) {
        return false;
    }

    platform::sdl3::PlatformEvent easier{};
    easier.type = platform::sdl3::PlatformEventType::key_down;
    easier.code = SDLK_LEFT;
    host.onPlatformEvent(easier);

    platform::sdl3::PlatformEvent fewerItems{};
    fewerItems.type = platform::sdl3::PlatformEventType::key_down;
    fewerItems.code = SDLK_DOWN;
    host.onPlatformEvent(fewerItems);

    if (!expect(host.stageConfigVisible()
                    && runtime.state().difficultyIndexA7F0 ==
                        std::optional<std::int32_t>{1}
                    && runtime.state().freeMapInitialItemCountA82C ==
                        std::optional<std::int32_t>{2},
                "adjustments remain staged and do not mutate the Game before confirmation")) {
        return false;
    }

    platform::sdl3::PlatformEvent confirmStage{};
    confirmStage.type = platform::sdl3::PlatformEventType::key_down;
    confirmStage.code = SDLK_RETURN;
    host.onPlatformEvent(confirmStage);

    if (!expect(!host.stageConfigVisible()
                    && host.participantSetupVisible()
                    && runtime.state().difficultyIndexA7F0 ==
                        std::optional<std::int32_t>{0}
                    && runtime.state().freeMapInitialItemCountA82C ==
                        std::optional<std::int32_t>{1},
                "StageConfig confirmation commits the selected difficulty and item count")) {
        return false;
    }

    platform::sdl3::PlatformEvent chooseGeneral{};
    chooseGeneral.type = platform::sdl3::PlatformEventType::key_down;
    chooseGeneral.code = SDLK_UP;
    host.onPlatformEvent(chooseGeneral);

    platform::sdl3::PlatformEvent start{};
    start.type = platform::sdl3::PlatformEventType::key_down;
    start.code = SDLK_RETURN;
    host.onPlatformEvent(start);

    const auto finalInventory =
        runtime.mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
    const auto finalQueue = runtime.copyNativeScriptEventSnapshot();
    const game::StateDataItemInventorySlots emptyRow{{
        -1, -1, -1, -1, -1
    }};
    return expect(!host.participantSetupVisible(),
                  "participant confirmation closes the General picker")
        && expect(finalInventory.has_value()
                      && (*finalInventory)[0][0] >= 0
                      && (*finalInventory)[0][0] < 30
                      && (*finalInventory)[0][1] == -1
                      && (*finalInventory)[0][2] == -1
                      && (*finalInventory)[0][3] == -1
                      && (*finalInventory)[0][4] == -1
                      && (*finalInventory)[1] == emptyRow
                      && (*finalInventory)[2] == emptyRow
                      && (*finalInventory)[3] == emptyRow,
                  "the selected one-item StageConfig count reaches the native SetFreeItem pass")
        && expect(finalQueue.has_value()
                      && finalQueue->queue.pendingEventIndices[0] == 1
                      && finalQueue->queue.deferredStartIndex == -1
                      && finalQueue->queue.scriptFuncContinuationGateB48 == 1,
                  "RunStartScript runs only after StageConfig and participant confirmation");
}

bool testFreeMapViewHostRunsNativeStartScriptBeforeProcessNine() {
    engine::GameEngineRuntime runtime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    script::ScriptEventRuntimeSnapshot scriptEvents{};
    scriptEvents.queue.activeEventIndex = 0;
    scriptEvents.queue.commandCursor = 0;
    scriptEvents.queue.operationState = -1;
    scriptEvents.queue.deferredStartIndex = 1;
    scriptEvents.queue.scriptFuncContinuationGateB48 = 0;
    runtime.restoreNativeScriptEventSnapshot(scriptEvents);

    platform::sdl3::FreeMapViewHost host;
    if (!expect(host.attachRuntime(runtime),
                "SDL Free Map runtime attaches before participant selection")
        || !expect(host.participantSetupVisible()
                       && host.scriptIsRunning()
                       && !runtime.state().enteredStateMaskA7EC.has_value(),
                   "the default startup gate shows participant selection and keeps Game +0xA7EC unknown")) {
        return false;
    }

    const auto gated = runtime.copyNativeScriptEventSnapshot();
    if (!expect(gated.has_value()
                    && gated->queue.activeEventIndex == 0
                    && gated->queue.deferredStartIndex == 1
                    && gated->queue.scriptFuncContinuationGateB48 == 0,
                "RunStartScript and its queue mutations do not run before participant confirmation")) {
        return false;
    }

    platform::sdl3::PlatformEvent selectPlayerGeneral{};
    selectPlayerGeneral.type = platform::sdl3::PlatformEventType::key_down;
    selectPlayerGeneral.code = SDLK_UP;
    host.onPlatformEvent(selectPlayerGeneral);

    platform::sdl3::PlatformEvent addAiParticipant{};
    addAiParticipant.type = platform::sdl3::PlatformEventType::key_down;
    addAiParticipant.code = SDLK_2;
    host.onPlatformEvent(addAiParticipant);

    platform::sdl3::PlatformEvent selectAiGeneralState{};
    selectAiGeneralState.type = platform::sdl3::PlatformEventType::key_down;
    selectAiGeneralState.code = SDLK_TAB;
    host.onPlatformEvent(selectAiGeneralState);

    platform::sdl3::PlatformEvent selectAiGeneral{};
    selectAiGeneral.type = platform::sdl3::PlatformEventType::key_down;
    selectAiGeneral.code = SDLK_DOWN;
    host.onPlatformEvent(selectAiGeneral);

    platform::sdl3::PlatformEvent start{};
    start.type = platform::sdl3::PlatformEventType::key_down;
    start.code = SDLK_RETURN;
    host.onPlatformEvent(start);

    const auto after = runtime.copyNativeScriptEventSnapshot();
    game::NativeStateDataSnapshot noRawStateData{};
    const auto inventory =
        runtime.mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
    const auto firstTwoAreDistinctItems = [](const game::StateDataItemInventorySlots& row) {
        return row[0] >= 0 && row[0] < 30 &&
            row[1] >= 0 && row[1] < 30 && row[0] != row[1] &&
            row[2] == -1 && row[3] == -1 && row[4] == -1;
    };
    const game::StateDataItemInventorySlots emptyInventory{{
        -1, -1, -1, -1, -1
    }};
    if (!expect(!host.participantSetupVisible()
                      && runtime.state().enteredStateMaskA7EC ==
                          std::optional<std::uint32_t>{0x03u},
                  "Enter commits active State 1 and the selected AI participant bit into the owned Game state")
        || !expect(runtime.state().stateGeneralIdsA14[0] ==
                      std::optional<std::int32_t>{0}
                      && runtime.state().stateGeneralIdsA14[1] ==
                      std::optional<std::int32_t>{6}
                      && runtime.mapRuntime().stateDataRuntime().generalIndex(0) ==
                      std::optional<std::int32_t>{0}
                      && runtime.mapRuntime().stateDataRuntime().generalIndex(1) ==
                      std::optional<std::int32_t>{6},
                  "participant setup publishes each chosen General ID through Game and the typed STATE_DATA +0x14 owner")
        || !expect(!runtime.mapRuntime().copyNativeStateDataSnapshot(noRawStateData)
                      && inventory.has_value(),
                  "SetFreeItem populates the five-slot inventory without fabricating the other raw STATE_DATA bytes")
        || !expect(firstTwoAreDistinctItems((*inventory)[0])
                      && firstTwoAreDistinctItems((*inventory)[1])
                      && (*inventory)[2] == emptyInventory
                      && (*inventory)[3] == emptyInventory
                      && runtime.state().freeMapInitialItemCountA82C ==
                          std::optional<std::int32_t>{2},
                  "the two entered states receive two unique weighted IDs; unentered rows stay empty and Game +0xA82C is two")
        || !expect(after.has_value()
                      && after->queue.activeEventIndex == 0
                      && after->queue.pendingEventIndices[0] == 1
                      && after->queue.deferredStartIndex == -1
                      && after->queue.scriptFuncContinuationGateB48 == 1,
                  "only after participant/General selection and item generation does RunStartScript queue deferred type-1 and enable +0xB48")
        || !expect(runtime.state().processSelector == 9,
                  "the process-9 handler remains registered while participant setup gates gameplay")) {
        return false;
    }

    // Exercise the same native process-9 composition used by the SDL update
    // handler. Remove the startup Script gate, provide the full empty
    // ARMY_DATA owner, and place the A744 countdown one pass before turnEnd.
    script::ScriptEventRuntimeSnapshot idleScript{};
    idleScript.queue.activeEventIndex = -1;
    idleScript.queue.operationState = -1;
    idleScript.queue.deferredStartIndex = -1;
    idleScript.queue.pendingEventIndices.fill(-1);
    idleScript.queue.scriptFuncContinuationGateB48 = 1;
    runtime.restoreNativeScriptEventSnapshot(idleScript);
    const auto emptyArmies = host.scriptInitialArmyDataSnapshot();
    if (!expect(emptyArmies.has_value()
                    && runtime.mapRuntime().restoreNativeArmyDataSnapshot(
                           *emptyArmies),
                "the Free Map process-9 pass receives the concrete thirty-row empty ARMY_DATA owner")) {
        return false;
    }
    runtime.state().enteredStateMaskA7EC = 0x01u;
    runtime.state().dialogExceptionValue = 1;
    runtime.state().activeStateIndexA7E8 = 0;
    runtime.state().difficultyIndexA7F0 = 0;
    runtime.state().turnCountA7F8 = 0;
    runtime.state().stateLoopGateA850 = -1;
    runtime.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{false, false, false, false}};
    runtime.sallyModeRuntimeState().restoreRawFields(
        game::SallyModeRawFields{0, 0u, 0, -1, -1});
    runtime.turnEndCountdownRuntime().restoreSuspendValue(1);

    const auto gameplay = runtime.runGamePlayProcess9(
        battle::NativeBattleSlice::armv7, false, host);
    const auto& bombFields = runtime.bombItemRuntimeState().rawFields();
    return expect(static_cast<bool>(gameplay),
                  "the SDL Free Map GamePlayProcess9 host completes the native process-9 sequence")
        && expect(gameplay.turnEnd.status ==
                      game::TurnEndFuncPassStatus::success
                      && gameplay.turnEnd.logicalTurnEndExecuted
                      && gameplay.logicalTurnEndCalled,
                  "the process-9 composition crosses A744 zero and invokes logical turnEnd")
        && expect(runtime.state().turnCountA7F8 ==
                      std::optional<std::int32_t>{1}
                      && runtime.turnEndCountdownRuntime().value() == 0,
                  "logical turnEnd increments Game +0xA7F8 while TurnEndFunc completes its countdown pass")
        && expect(runtime.state().scriptTimerFlagsA710 ==
                      std::optional<std::uint8_t>{0}
                      && runtime.state().scriptTimerValueA714 ==
                      std::optional<std::int32_t>{0},
                  "fresh Free Map Script timer flags/value are owned as zero for TurnEndFunc")
        && expect(bombFields.animationFlag == std::optional<std::uint8_t>{0}
                      && bombFields.lossCounters ==
                          std::optional<std::array<std::int32_t, 2>>{
                              std::array<std::int32_t, 2>{{0, 0}}},
                  "the unconditional post-lava Bomb stage runs with a known idle BombItem state");
}

bool testNativeBaseCursorEffectAtlasSelectorMapping() {
    struct ExpectedTile {
        std::int32_t subtype;
        std::int32_t sourceX;
        std::int32_t sourceY;
    };
    constexpr std::array<ExpectedTile, 6> expected{{
        {1, 128, 0},
        {2, 256, 0},
        {3, 384, 0},
        {4, 0, 128},
        {5, 128, 128},
        {6, 256, 128}
    }};
    for (const ExpectedTile& item : expected) {
        const auto tile =
            game::nativeBaseCursorEffectTileForSubtype(item.subtype);
        if (!expect(tile.has_value() &&
                        tile->sourceX == item.sourceX &&
                        tile->sourceY == item.sourceY &&
                        tile->width == 128 && tile->height == 128,
                    "native base-cursor subtype resolves to its exact 128x128 atlas cell")) {
            return false;
        }
    }
    return expect(!game::nativeBaseCursorEffectTileForSubtype(0).has_value() &&
                      !game::nativeBaseCursorEffectTileForSubtype(7).has_value(),
                  "base_flash atlas rejects subtypes outside the native 1..6 range");
}

bool testFreeMapViewHostProjectsMap32ScrollAndCursorEffects() {
    game::MapState mapState{};
    mapState.actualMapId = 32;
    mapState.stateDataSeeds[0].initialHeadBaseIndex = 63;
    engine::GameEngineRuntime runtime(mapState, 0);

    script::ScriptEventRuntimeSnapshot scriptEvents{};
    scriptEvents.queue.activeEventIndex = 0;
    scriptEvents.queue.commandCursor = 0;
    scriptEvents.queue.operationState = -1;
    scriptEvents.queue.deferredStartIndex = 1;
    runtime.restoreNativeScriptEventSnapshot(scriptEvents);

    platform::sdl3::FreeMapViewHost host;
    if (!expect(host.setEnteredStateMaskA7EC(0x01u),
                "Map32 script test supplies the active-player bit before EventDataInit")
        || !expect(host.attachRuntime(runtime),
                "Map32 visual-command test binds the real Free Map runtime")) {
        return false;
    }

    auto snapshot = runtime.copyNativeScriptEventSnapshot();
    if (!expect(snapshot.has_value(), "Map32 Script snapshot is available")) {
        return false;
    }
    // Event0 has finished; the deferred type-1 Event1 is now active at its
    // real command index 18 (the first of its two map-scroll instructions).
    snapshot->queue.activeEventIndex = 1;
    snapshot->queue.commandCursor = 18;

    snapshot->queue.commandCursor = 17;
    const auto mismatchedScroll = host.executeCommand(
        1, 18, 24u, std::vector<std::uint8_t>{24u, 0xFFu, 3u, 2u},
        *snapshot);
    if (!expect(!mismatchedScroll.has_value()
                    && snapshot->queue.operationState == -1
                    && !host.mapScrollActive(),
                "SDL map-scroll refuses to run when Script+0x10C is not its command index")) {
        return false;
    }

    snapshot->queue.commandCursor = 18;
    const auto explicitScroll = host.executeCommand(
        1, 18, 24u, std::vector<std::uint8_t>{24u, 0xFFu, 3u, 2u},
        *snapshot);
    if (!expect(explicitScroll.has_value() && *explicitScroll == 1
                    && snapshot->queue.operationState == 24
                    && snapshot->queue.commandCursor == 19
                    && host.pendingMapScrollTargetBase() ==
                        std::optional<std::int32_t>{23},
                "Map32 mapScrollScript selector -1 resolves matrix (3,2) to BASE_DATA[23] and yields in state24")) {
        return false;
    }

    for (int pass = 0;
         pass < 16 && snapshot->queue.operationState == 24;
         ++pass) {
        host.mapScrollFunc(*snapshot);
    }
    if (!expect(snapshot->queue.operationState == -1
                    && !host.mapScrollActive()
                    && std::fabs(host.cameraOffsetX()) < 0.001F
                    && std::fabs(host.cameraOffsetY() - 392.0F) < 0.001F,
                "Free Map ID32 scroll preserves X and pans its projection to the explicit (3,2) world target")) {
        return false;
    }

    snapshot->queue.commandCursor = 20;
    const std::vector<std::uint8_t> firstCursorEffect{
        18u, 0u, 18u, 0u, 0u, 1u, 1u, 0u, 0u, 0u, 0u, 1u
    };
    const auto firstEffect = host.executeCommand(
        1, 20, 18u, firstCursorEffect, *snapshot);
    if (!expect(firstEffect.has_value() && *firstEffect == 0
                    && host.cursorEffectMarkerCount() == 1
                    && host.cursorEffectSubtype() == 1,
                "Map32 effectScript selector18/mode0 stores the first generic cursor marker without waiting")) {
        return false;
    }

    ++(*snapshot->queue.commandCursor); // ScriptFunc's common synchronous postamble.
    const std::vector<std::uint8_t> secondCursorEffect{
        18u, 1u, 18u, 0u, 0u, 5u, 1u, 0u, 0u, 0u, 1u, 1u
    };
    const auto secondEffect = host.executeCommand(
        1, 21, 18u, secondCursorEffect, *snapshot);
    if (!expect(secondEffect.has_value() && *secondEffect == 1
                    && snapshot->queue.operationState == 18
                    && snapshot->queue.commandCursor == 22
                    && host.cursorEffectMarkerCount() == 2,
                "Map32 second cursor marker enables the state18 completion wait after advancing the Script cursor")) {
        return false;
    }

    if (!expect(host.cursorEffectFrameVisible(),
                "base-cursor atlas starts in ScriptInit's visible phase")) {
        return false;
    }
    for (int pass = 0; pass < 9; ++pass) {
        host.effectFunc(*snapshot);
    }
    if (!expect(host.cursorEffectFrameVisible(),
                "base-cursor atlas remains visible until its ten-update blink boundary")) {
        return false;
    }
    host.effectFunc(*snapshot);
    if (!expect(!host.cursorEffectFrameVisible(),
                "base-cursor atlas toggles off on the tenth EventCtrl update")) {
        return false;
    }
    for (int pass = 0; pass < 10; ++pass) {
        host.effectFunc(*snapshot);
    }
    if (!expect(host.cursorEffectFrameVisible(),
                "base-cursor atlas toggles back on after the next ten updates")) {
        return false;
    }
    for (int pass = 20; pass < 60; ++pass) {
        host.effectFunc(*snapshot);
    }
    if (!expect(snapshot->queue.operationState == 18
                    && host.cursorEffectMarkerCount() == 2,
                "native generic cursor-effect wait remains active through 60 EventCtrl update calls")) {
        return false;
    }
    host.effectFunc(*snapshot);
    if (!expect(snapshot->queue.operationState == -1
                    && host.cursorEffectMarkerCount() == 0
                    && !host.cursorEffectFrameVisible(),
                "61st generic cursor-effect update clears both markers and releases Script state18")) {
        return false;
    }

    snapshot->queue.commandCursor = 25; // WaitScript commands 22–24 have completed.
    const auto stateHeadScroll = host.executeCommand(
        1, 25, 24u, std::vector<std::uint8_t>{24u, 0u, 0u, 0u},
        *snapshot);
    if (!expect(stateHeadScroll.has_value() && *stateHeadScroll == 1
                    && host.pendingMapScrollTargetBase() ==
                        std::optional<std::int32_t>{63},
                "Map32 selector0 resolves the real Section33 STATE_DATA[0] head-base index63")) {
        return false;
    }
    for (int pass = 0;
         pass < 16 && snapshot->queue.operationState == 24;
         ++pass) {
        host.mapScrollFunc(*snapshot);
    }
    return expect(snapshot->queue.operationState == -1
                      && std::fabs(host.cameraOffsetX()) < 0.001F
                      && std::fabs(host.cameraOffsetY() + 184.0F) < 0.001F,
                  "Map32 selector0 scroll completes at BASE_DATA[63] world point (720,1024), preserving horizontal position");
}

bool testFreeMapViewHostAcceptsOnlyFourParticipantBits() {
    platform::sdl3::FreeMapViewHost host;
    if (!expect(!host.scriptEnteredStateMaskA7EC().has_value(),
                "Free Map does not invent an entered-state mask by default")) {
        return false;
    }
    if (!expect(host.setEnteredStateMaskA7EC(0x05u)
                    && host.scriptEnteredStateMaskA7EC() ==
                        std::optional<std::uint32_t>{0x05u},
                "explicit Free Map participant bits are provided to Game startup")) {
        return false;
    }
    return expect(!host.setEnteredStateMaskA7EC(0x02u)
                    && host.scriptEnteredStateMaskA7EC() ==
                        std::optional<std::uint32_t>{0x05u},
                  "a participant mask without the active player is rejected")
        && expect(!host.setEnteredStateMaskA7EC(0x10u)
                    && host.scriptEnteredStateMaskA7EC() ==
                        std::optional<std::uint32_t>{0x05u},
                  "unsupported participant bits are rejected without replacing the accepted mask");
}

bool testFreeMapViewHostOffersOnlyMapSpecificGeneralPieces() {
    const auto selectGeneral = [](std::size_t mapId, std::size_t upPresses) {
        game::MapState map{};
        map.actualMapId = mapId;
        engine::GameEngineRuntime runtime(
            std::move(map), game::kNativeArmyDataRecordCount);
        script::ScriptEventRuntimeSnapshot scriptEvents{};
        scriptEvents.queue.activeEventIndex = 0;
        scriptEvents.queue.commandCursor = 0;
        scriptEvents.queue.operationState = -1;
        scriptEvents.queue.deferredStartIndex = 1;
        scriptEvents.queue.scriptFuncContinuationGateB48 = 0;
        runtime.restoreNativeScriptEventSnapshot(scriptEvents);

        platform::sdl3::FreeMapViewHost host;
        if (!host.attachRuntime(runtime) || !host.participantSetupVisible()) {
            return std::optional<std::int32_t>{};
        }
        for (std::size_t press = 0; press < upPresses; ++press) {
            platform::sdl3::PlatformEvent up{};
            up.type = platform::sdl3::PlatformEventType::key_down;
            up.code = SDLK_UP;
            host.onPlatformEvent(up);
        }
        platform::sdl3::PlatformEvent start{};
        start.type = platform::sdl3::PlatformEventType::key_down;
        start.code = SDLK_RETURN;
        host.onPlatformEvent(start);
        if (host.participantSetupVisible()) {
            return std::optional<std::int32_t>{};
        }
        return runtime.state().stateGeneralIdsA14[0];
    };

    const auto map29General = selectGeneral(29u, 10u);
    const auto map30General = selectGeneral(30u, 10u);
    const auto map31General = selectGeneral(31u, 10u);
    const auto map34General = selectGeneral(34u, 10u);
    const auto ordinaryMapGeneral = selectGeneral(32u, 10u);
    return expect(map29General == std::optional<std::int32_t>{11},
                  "Map29 Free Map setup exposes its map-specific General Piece ID11")
        && expect(map30General == std::optional<std::int32_t>{7}
                      && map31General == std::optional<std::int32_t>{7}
                      && map34General == std::optional<std::int32_t>{7},
                  "Map30, Map31 and Map34 expose their map-specific General Piece ID7")
        && expect(ordinaryMapGeneral == std::optional<std::int32_t>{0},
                  "ordinary Map32 setup does not expose map-specific Pieces and cycles the nine common Generals");
}

bool testGameEngineComputerAvoidBombMovesBombedBaseAway() {
    game::MapState map{};
    map.actualMapId = 32;
    constexpr std::array<std::size_t, 3> aiBaseIndexes{{10u, 11u, 12u}};
    for (const std::size_t baseIndex : aiBaseIndexes) {
        map.bases[baseIndex].baseTypeIndex = 0;
        map.bases[baseIndex].ownerStateIndex = 1;
    }
    map.bases[11].neighborBaseIndices[0] = 10;
    map.bases[11].neighborBaseIndices[1] = 12;

    engine::GameEngineRuntime runtime(
        std::move(map), game::kNativeArmyDataRecordCount);
    using namespace game::state_data_native_snapshot_detail;
    auto stateData = makeMap32BattleCaptureStateDataSnapshot();
    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        writeInt32LE(stateData[state], kBombTargetBaseIndexOffset, -1);
        writeInt32LE(
            stateData[state],
            kEffectCountersOffset + 7u * sizeof(std::int32_t), 0);
    }
    writeInt32LE(stateData[1], kGeneralIndexOffset, 5);
    writeInt32LE(stateData[1], kMainHeadBaseIndexOffset, 11);
    writeInt32LE(stateData[0], kBombTargetBaseIndexOffset, 11);
    writeInt32LE(
        stateData[0],
        kEffectCountersOffset + 7u * sizeof(std::int32_t), 1);
    const auto stateRestore =
        runtime.mapRuntime().restoreNativeStateDataSnapshot(stateData);
    if (!expect(stateRestore == game::NativeStateDataSnapshotStatus::success,
                "AI fixture imports the complete native STATE_DATA snapshot")) {
        return false;
    }
    if (!expect(runtime.mapRuntime().setBaseSoldierSlot(11, 1, 10)
                    && runtime.mapRuntime().setBaseDispatchPool(11, 1, 100),
                "AI fixture seeds the bombed-base garrison and dispatch pool")) {
        return false;
    }

    game::NativeArmyDataSnapshot armies{};
    const auto emptyArmy = game::ArmyRouteState{}.rawWords();
    for (auto& row : armies) row = emptyArmy;
    // A provisional Sally row belongs to this state but has progress -1.
    // Native GetArmy excludes it from the in-flight army count.
    armies[1][0] = 1;
    armies[1][2] = 50;
    armies[1][7] = -1;
    if (!expect(runtime.mapRuntime().restoreNativeArmyDataSnapshot(armies),
                "AI fixture restores thirty ARMY_DATA records including one inactive Sally provisional row")) {
        return false;
    }

    runtime.state().difficultyIndexA7F0 = 4;
    runtime.state().enteredStateMaskA7EC = 0x02u;
    runtime.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{false, false, false, false}};
    runtime.seedGameLocalRandom(5489u);
    script::ScriptEventRuntimeSnapshot scriptSnapshot{};
    scriptSnapshot.queue.activeEventIndex = -1;
    scriptSnapshot.queue.deferredStartIndex = -1;
    runtime.restoreNativeScriptEventSnapshot(scriptSnapshot);

    platform::sdl3::FreeMapViewHost eventHost;
    const auto result =
        runtime.runNativeComputerAvoidBomb(1, eventHost);
    if (!expect(static_cast<bool>(result),
                "ComputerAvoidBomb completes from Game-owned inputs (status " +
                    std::to_string(static_cast<int>(result.status)) + ")")) {
        return false;
    }

    const auto* army = runtime.mapRuntime().armyRoute(0);
    const auto sourceSoldiers = runtime.mapRuntime().baseSoldierSlot(11, 1);
    const auto sourceDispatch = runtime.mapRuntime().baseDispatchPool(11, 1);
    const auto reserved = runtime.mapRuntime().isDirectionReserved(11, 0, 1);
    const auto pending = runtime.mapRuntime().pendingBaseSendAmount(11, 1);
    return expect(result.randomThreshold == 26 && result.randomRoll == 25,
                  "native general row +0x10 and difficulty gate consume one Random(100)")
        && expect(result.evacuationCount == 1
                      && result.evacuations[0].armySlot == 0
                      && result.evacuations[0].sourceBaseIndex == 11
                      && result.evacuations[0].targetBaseIndex == 10
                      && result.evacuations[0].direction == 0
                      && result.evacuations[0].soldierCount == 9,
                  "equal nearest neighbors retain direction 0 and evacuate all but one soldier")
        && expect(army != nullptr && army->ownerStateIndex == 1
                      && army->importantBaseIndex == -1
                      && army->soldierCount == 9
                      && army->sourceBaseIndex == 11
                      && army->nextBaseIndex == 10,
                  "the native ARMY_DATA owner/target/count/source fields and route are committed")
        && expect(runtime.mapRuntime().armyRoute(1) != nullptr
                      && runtime.mapRuntime().armyRoute(1)->ownerStateIndex == 1
                      && runtime.mapRuntime().armyRoute(1)->movementProgress.rawValue() == -1,
                  "GetArmy excludes the existing inactive Sally provisional row (owner matches, progress is -1)")
        && expect(sourceSoldiers == std::optional<std::int32_t>{1},
                  "the bombed source retains exactly one soldier")
        && expect(sourceDispatch == std::optional<std::int32_t>{82},
                  "ComputerAvoidBomb preserves the caller debit plus SetArmyMove debit")
        && expect(reserved == std::optional<bool>{true}
                      && pending == std::optional<std::int32_t>{0},
                  "SetArmyMove reserves the selected direction and clears pending-send");
}

bool testFreeMapViewHostRunsBattleRoundAndCaptureFromInput() {
    game::MapState map{};
    map.actualMapId = 32;
    map.bases[11].baseTypeIndex = 1;
    map.bases[11].ownerStateIndex = 1;
    engine::GameEngineRuntime runtime(
        std::move(map), game::kNativeArmyDataRecordCount);

    auto baseData = makeMap32BattleCaptureBaseDataSnapshot();
    // Force tier0 to win on seed5489's first Random(255)=230 so the
    // real capture -> ItemDrop bridge asks the host to present the reward.
    using namespace game::base_data_native_snapshot_detail;
    writeInt32LE(
        baseData[11], kItemDropCodesOffset + 0u * sizeof(std::int32_t), 25);
    writeInt32LE(
        baseData[11], kItemDropThresholdsOffset + 0u * sizeof(std::int32_t), 231);

    auto stateData = makeMap32BattleCaptureStateDataSnapshot();
    // Full five-slot active inventory forces Game +0xA880=1 and therefore
    // exercises the native ItemGet -> FullItemMessage -> ReplaceItem path.
    using namespace game::state_data_native_snapshot_detail;
    const std::array<std::int32_t, game::kItemInventorySlotCount>
        fullInventory{{1, 4, 8, 12, 16}};
    for (std::size_t slot = 0; slot < fullInventory.size(); ++slot) {
        writeInt32LE(
            stateData[0],
            kItemInventorySlotsOffset + slot * sizeof(std::int32_t),
            fullInventory[slot]);
    }
    const auto armyData = makeEmptyNativeArmyDataSnapshot();
    const auto baseRestore =
        runtime.mapRuntime().restoreNativeBaseDataSnapshot(baseData);
    if (!expect(baseRestore == game::NativeBaseDataSnapshotStatus::success,
                "battle fixture restores BASE_DATA (status " +
                    std::to_string(static_cast<int>(baseRestore)) + ")")) {
        return false;
    }
    const auto stateRestore =
        runtime.mapRuntime().restoreNativeStateDataSnapshot(stateData);
    if (!expect(stateRestore == game::NativeStateDataSnapshotStatus::success,
                "battle fixture restores STATE_DATA (status " +
                    std::to_string(static_cast<int>(stateRestore)) + ")")) {
        return false;
    }
    if (!expect(runtime.mapRuntime().restoreNativeArmyDataSnapshot(armyData),
                "battle fixture restores the complete ARMY_DATA table")) {
        return false;
    }

    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        if (!runtime.mapRuntime().stateDataRuntime().setTeamIndex(
                static_cast<std::int32_t>(state), static_cast<std::int32_t>(state)) ||
            !runtime.mapRuntime().stateDataRuntime().setMainHeadBaseIndex(
                static_cast<std::int32_t>(state), -1)) {
            return false;
        }
    }
    runtime.state().activeStateIndexA7E8 = 0;
    runtime.state().enteredStateMaskA7EC = 0x01u;
    runtime.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{false, false, false, false}};
    runtime.state().stateLoopGateA850 = -1;
    runtime.state().turnCountA7F8 = 0;
    runtime.state().dialogExceptionValue = 0;
    runtime.applyNativeGameStart(false);
    runtime.sallyModeRuntimeState().restoreRawFields(
        {-1, static_cast<std::uint8_t>(0), 0, -1, -1});
    runtime.restoreNativeScriptEventSnapshot(
        makeMap32BattleCaptureScriptSnapshot());

    const auto attackerGarrison = runtime.mapRuntime().baseSoldierSlot(11, 0);
    const auto defenderGarrison = runtime.mapRuntime().baseSoldierSlot(11, 1);
    if (!expect(attackerGarrison == std::optional<std::int32_t>{20}
                    && defenderGarrison == std::optional<std::int32_t>{1},
                "the battle fixture contains twenty attackers against one actual defending soldier")) {
        return false;
    }

    platform::sdl3::FreeMapViewHost host;
    if (!expect(host.setEnteredStateMaskA7EC(0x01u)
                    && host.attachRuntime(runtime),
                "Free Map host attaches after its explicit active-player mask is supplied")) {
        return false;
    }
    // attachRuntime seeds the Game-local stream from the host's time-based seed.
    // Reinstall the full active inventory after startup setup, which may call
    // SetFreeItem for the entered player.
    game::StateDataItemInventorySnapshot fullStateInventory{};
    for (auto& row : fullStateInventory) row.fill(-1);
    fullStateInventory[0] = fullInventory;
    if (!expect(runtime.mapRuntime().stateDataRuntime().setItemInventorySnapshot(
                    fullStateInventory),
                "the full five-item inventory is restored after startup setup")) {
        return false;
    }
    if (!expect(host.selectBaseByIndex(11),
                "the active battle base can be selected without a renderer")) {
        return false;
    }

    platform::sdl3::PlatformEvent advance{};
    advance.type = platform::sdl3::PlatformEventType::key_down;
    advance.code = SDLK_R;
    host.onPlatformEvent(advance);
    const auto battleOutcome = game::evaluateBattleRoundOutcome(
        runtime.mapRuntime(), 11);
    if (!expect(static_cast<bool>(battleOutcome)
                    && battleOutcome.outcome ==
                        game::BattleRoundOutcomeKind::defender_eliminated_requires_settlement
                    && host.statusText().find("press C") != std::string::npos,
                "R applies one battle round and exposes defender-elimination settlement; host='" +
                    host.statusText() + "', outcomeStatus=" +
                    std::to_string(static_cast<int>(battleOutcome.status)) +
                    ", outcome=" +
                    std::to_string(static_cast<int>(battleOutcome.outcome)))) {
        return false;
    }

    platform::sdl3::PlatformEvent settle{};
    settle.type = platform::sdl3::PlatformEventType::key_down;
    settle.code = SDLK_C;
    // Give ItemDrop a deterministic first Random(255)=230 after the battle
    // round so its threshold231 fixture selects tier0.
    runtime.seedGameLocalRandom(5489u);
    host.onPlatformEvent(settle);

    const bool capturedStatus =
        host.statusText().find("Base captured by state 0") != std::string::npos;
    const bool itemGetOpened =
        host.itemGetVisible() && host.itemFullMessageVisible() == false;
    const auto requestedCaptureBgm = host.lastRequestedBgmTrack();
    const bool captureBgmDeferred =
        !requestedCaptureBgm.has_value() ||
        (host.pendingBgmPlaybackTrack() == requestedCaptureBgm &&
         !host.lastStartedBgmTrack().has_value());
    host.updateAudio();
    const bool captureBgmRemainsPending =
        !requestedCaptureBgm.has_value() ||
        (host.pendingBgmPlaybackTrack() == requestedCaptureBgm &&
         !host.lastStartedBgmTrack().has_value());

    platform::sdl3::PlatformEvent dismissItemGet{};
    dismissItemGet.type = platform::sdl3::PlatformEventType::key_down;
    dismissItemGet.code = SDLK_RETURN;
    host.onPlatformEvent(dismissItemGet);
    const bool fullMessageOpened = host.itemFullMessageVisible();

    platform::sdl3::PlatformEvent dismissFullMessage{};
    dismissFullMessage.type = platform::sdl3::PlatformEventType::key_down;
    dismissFullMessage.code = SDLK_RETURN;
    host.onPlatformEvent(dismissFullMessage);
    const bool replaceItemOpened = host.itemReplacementVisible();

    platform::sdl3::PlatformEvent chooseThirdSlot{};
    chooseThirdSlot.type = platform::sdl3::PlatformEventType::key_down;
    chooseThirdSlot.code = SDLK_DOWN;
    host.onPlatformEvent(chooseThirdSlot);
    chooseThirdSlot.code = SDLK_DOWN;
    host.onPlatformEvent(chooseThirdSlot);
    platform::sdl3::PlatformEvent confirmReplacement{};
    confirmReplacement.type = platform::sdl3::PlatformEventType::key_down;
    confirmReplacement.code = SDLK_RETURN;
    host.onPlatformEvent(confirmReplacement);

    const auto replacedInventory =
        runtime.mapRuntime().stateDataRuntime().copyItemInventorySnapshot();
    const auto* captured = runtime.mapRuntime().baseRuntime().base(11);
    const auto scripts = runtime.copyNativeScriptEventSnapshot();
    const game::StateDataItemInventorySlots expectedItems{{
        1, 4, 25, 12, 16
    }};
    return expect(captured != nullptr && captured->ownerStateIndex == 0,
                  "C completes SetBaseUser and transfers Map32 base11 to the surviving attacker")
        && expect(captured != nullptr
                      && captured->battleAttackerStateIndex ==
                          std::optional<std::int32_t>{-1},
                  "the capture pipeline clears the battle marker only after EventCheck(2,4)")
        && expect(capturedStatus,
                  "the Windows host reports the completed capture before the ItemGet sequence")
        && expect(itemGetOpened && fullMessageOpened && replaceItemOpened,
                  "the real capture pipeline opens ItemGet, FullItemMessage and ReplaceItem in order")
        && expect(captureBgmDeferred && captureBgmRemainsPending,
                  "a captured BGM request stays pending, not falsely marked playing, until SDL audio exists")
        && expect(replacedInventory.has_value()
                      && (*replacedInventory)[0] == expectedItems,
                  "the active capture reward replaces only the selected raw STATE_DATA slot")
        && expect(scripts.has_value()
                      && scripts->queue.activeEventIndex == 10,
                  "the same host Script queue reserves Map32 Event10 during the capture callback");
}


bool testFreeMapViewHostAutomaticallyAdvancesAndSettlesBattlesOnCadence() {
    game::MapState map{};
    map.actualMapId = 32;
    map.bases[11].baseTypeIndex = 1;
    map.bases[11].ownerStateIndex = 1;
    engine::GameEngineRuntime runtime(
        std::move(map), game::kNativeArmyDataRecordCount);

    if (!expect(runtime.mapRuntime().restoreNativeBaseDataSnapshot(
                    makeMap32BattleCaptureBaseDataSnapshot()) ==
                    game::NativeBaseDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeStateDataSnapshot(
                    makeMap32BattleCaptureStateDataSnapshot()) ==
                    game::NativeStateDataSnapshotStatus::success
                && runtime.mapRuntime().restoreNativeArmyDataSnapshot(
                    makeEmptyNativeArmyDataSnapshot()),
                "automatic battle fixture imports the complete native BASE/STATE/ARMY tables")) {
        return false;
    }

    for (std::size_t state = 0; state < game::kStateCount; ++state) {
        if (!runtime.mapRuntime().stateDataRuntime().setTeamIndex(
                static_cast<std::int32_t>(state), static_cast<std::int32_t>(state)) ||
            !runtime.mapRuntime().stateDataRuntime().setMainHeadBaseIndex(
                static_cast<std::int32_t>(state), -1)) {
            return false;
        }
    }
    runtime.state().activeStateIndexA7E8 = 0;
    runtime.state().enteredStateMaskA7EC = 0x01u;
    runtime.state().ruinStateFlagsA810 =
        std::array<bool, game::kStateCount>{{false, false, false, false}};
    runtime.state().stateLoopGateA850 = -1;
    runtime.state().turnCountA7F8 = 0;
    runtime.state().dialogExceptionValue = 0;
    runtime.applyNativeGameStart(false);
    runtime.sallyModeRuntimeState().restoreRawFields(
        {-1, static_cast<std::uint8_t>(0), 0, -1, -1});
    runtime.restoreNativeScriptEventSnapshot(
        makeMap32BattleCaptureScriptSnapshot());

    platform::sdl3::FreeMapViewHost host;
    if (!expect(host.setEnteredStateMaskA7EC(0x01u)
                    && host.attachRuntime(runtime),
                "automatic battle host attaches with the active-player entry mask")) {
        return false;
    }
    runtime.seedGameLocalRandom(5489u);

    const auto start = host.automaticBattleClockMs();
    const auto before = runtime.mapRuntime().baseSoldierSlot(11, 1);
    if (!expect(host.automaticBattlesEnabled()
                    && before == std::optional<std::int32_t>{1}
                    && !host.updateAutomaticBattles(
                        start + platform::sdl3::FreeMapViewHost::
                            kAutomaticBattleRoundIntervalMs - 1u)
                    && runtime.mapRuntime().baseSoldierSlot(11, 1) == before,
                "automatic battle mode waits for the full one-second test interval")) {
        return false;
    }

    const bool updated = host.updateAutomaticBattles(
        start + platform::sdl3::FreeMapViewHost::
            kAutomaticBattleRoundIntervalMs);
    const auto* captured = runtime.mapRuntime().baseRuntime().base(11);
    const auto scripts = runtime.copyNativeScriptEventSnapshot();
    if (!expect(updated && captured != nullptr &&
                    captured->ownerStateIndex == 0 &&
                    captured->battleAttackerStateIndex ==
                        std::optional<std::int32_t>{-1},
                "one automatic tick applies DamageCalculate and completes the native Map32 capture pipeline")) {
        return false;
    }

    return expect(scripts.has_value()
                    && scripts->queue.activeEventIndex == 10,
                  "automatic settlement dispatches Map32 Event10 through the existing Script queue")
        && expect(host.selectedBase() == -1,
                  "automatic battle scanning restores the player's previous map selection")
        && expect(host.statusText().find("Automatic battle at base 11") !=
                      std::string::npos,
                  "the host reports the automatic battle result visibly")
        && expect(!host.updateAutomaticBattles(
                      start + platform::sdl3::FreeMapViewHost::
                          kAutomaticBattleRoundIntervalMs),
                  "the same clock tick cannot apply a duplicate battle round");
}

bool testFreeMapViewHostPreservesBgmRequestWithoutFakingPlayback() {
    platform::sdl3::FreeMapViewHost host;
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 8;
    const auto play = host.executeCommand(
        0, 8, 31u, std::vector<std::uint8_t>{31u, 2u}, snapshot);
    if (!expect(play.has_value() && *play == 0,
                "native bgmPlayScript returns zero so ScriptFunc advances normally")
        || !expect(host.lastRequestedBgmTrack() == std::optional<std::int32_t>{2},
                   "Map32 event 0's BGM command preserves its signed track-2 request")
        || !expect(host.statusText().find("could not start") !=
                       std::string::npos
                       && host.statusText().find("scenario.m4a") !=
                           std::string::npos,
                   "the host attempts the native track directly from its loose resource root")
        || !expect(!host.pendingBgmPlaybackTrack().has_value() &&
                       !host.lastStartedBgmTrack().has_value(),
                   "a failed direct BGM start is neither left pending nor reported as playing")) {
        return false;
    }

    // Map32 Event1 command26 is {30,0,1,0,20}: the native exact-equals-one
    // gate is clear, so it must not alter the current BGM request.
    snapshot.queue.commandCursor = 26;
    const auto gatedOff = host.executeCommand(
        1, 26, 30u, std::vector<std::uint8_t>{30u, 0u, 1u, 0u, 20u},
        snapshot);
    if (!expect(gatedOff.has_value() && *gatedOff == 0
                    && host.lastRequestedBgmTrack() == std::optional<std::int32_t>{2},
                "Map32 bgmFadeScript gate0 returns synchronously without changing the BGM request")) {
        return false;
    }

    const auto gatedOn = host.executeCommand(
        1, 26, 30u, std::vector<std::uint8_t>{30u, 1u, 0u, 3u},
        snapshot);
    return expect(gatedOn.has_value() && *gatedOn == 0
                      && host.lastRequestedBgmTrack() == std::optional<std::int32_t>{3},
                  "bgmFadeScript gate1 forwards signed byte+3 as a BGM request")
        && expect(host.statusText().find("native handler has no fade envelope") !=
                      std::string::npos,
                  "the adapter preserves the native no-fade semantics when audio is unavailable")
        && expect(host.executeCommand(
                      1, 26, 33u, std::vector<std::uint8_t>{33u}, snapshot) == 0
                      && !host.lastRequestedBgmTrack().has_value(),
                  "stopBgmScript clears the selected track and returns synchronously");
}

bool testNativeAudioVolumePreferenceStore() {
    const auto root = std::filesystem::temp_directory_path() /
        ("hrr-audio-volume-" +
         std::to_string(std::chrono::steady_clock::now()
             .time_since_epoch().count()));
    platform::sdl3::Sdl3AudioVolumePreferenceStore store(root);

    if (!expect(!store.load().has_value(),
                "missing audio preference starts from native default")) {
        return false;
    }
    if (!expect(store.save(0.725F),
                "audio preference is written to the user settings directory")) {
        return false;
    }
    const auto loaded = store.load();
    if (!expect(loaded.has_value() && *loaded == 0.725F,
                "saved shared audio volume round-trips exactly")) {
        std::error_code error;
        std::filesystem::remove_all(root, error);
        return false;
    }

    if (!expect(store.save(1.25F) &&
                    store.load().has_value() &&
                    *store.load() == 1.0F,
                "persisted audio volume is clamped to unity")) {
        std::error_code error;
        std::filesystem::remove_all(root, error);
        return false;
    }

    {
        std::ofstream malformed(
            root / platform::sdl3::Sdl3AudioVolumePreferenceStore::
                kPreferenceFileName,
            std::ios::binary | std::ios::trunc);
        malformed << "version=1\nvolume=nan\n";
    }
    if (!expect(!store.load().has_value(),
                "non-finite preference data is ignored")) {
        std::error_code error;
        std::filesystem::remove_all(root, error);
        return false;
    }

    std::error_code error;
    std::filesystem::remove_all(root, error);
    return expect(!error,
                  "temporary audio preference test directory is removed");
}

bool testFreeMapAudioSettingsControl() {
    platform::sdl3::FreeMapViewHost host;
    if (!expect(host.nativeAudioVolume() == 0.5F
                    && !host.audioSettingsVisible(),
                "Free Map audio settings start closed at native 0.5 volume")) {
        return false;
    }

    platform::sdl3::PlatformEvent open{};
    open.type = platform::sdl3::PlatformEventType::key_down;
    open.code = SDLK_V;
    host.onPlatformEvent(open);
    if (!expect(host.audioSettingsVisible(),
                "V opens the Free Map audio settings panel")) {
        return false;
    }

    platform::sdl3::PlatformEvent increase{};
    increase.type = platform::sdl3::PlatformEventType::key_down;
    increase.code = SDLK_RIGHT;
    host.onPlatformEvent(increase);
    if (!expect(host.nativeAudioVolume() == 0.55F,
                "Right increases the shared audio volume by native five-percent UI steps")) {
        return false;
    }

    platform::sdl3::PlatformEvent maximum{};
    maximum.type = platform::sdl3::PlatformEventType::key_down;
    maximum.code = SDLK_END;
    host.onPlatformEvent(maximum);
    if (!expect(host.nativeAudioVolume() == 1.0F,
                "End sets the shared audio volume to unity")) {
        return false;
    }

    platform::sdl3::PlatformEvent decrease{};
    decrease.type = platform::sdl3::PlatformEventType::key_down;
    decrease.code = SDLK_LEFT;
    host.onPlatformEvent(decrease);
    if (!expect(host.nativeAudioVolume() == 0.95F,
                "Left decreases the shared audio volume from unity")) {
        return false;
    }

    platform::sdl3::PlatformEvent close{};
    close.type = platform::sdl3::PlatformEventType::key_down;
    close.code = SDLK_ESCAPE;
    host.onPlatformEvent(close);
    if (!expect(!host.audioSettingsVisible()
                    && host.nativeAudioVolume() == 0.95F,
                "Escape closes audio settings without changing the selected volume")) {
        return false;
    }

    open.repeat = false;
    host.onPlatformEvent(open);
    if (!expect(host.audioSettingsVisible(),
                "V can reopen audio settings")) {
        return false;
    }
    host.onPlatformEvent(open);
    return expect(!host.audioSettingsVisible(),
                  "V toggles the audio settings panel closed");
}

} // namespace

int main() {
    const bool passed =
        testStoryCampaignResultAcknowledgementRoutes()
        && testGameApplicationOwnsTwoPhaseSuspendResumeBridge()
        && testGameApplicationLoadsNativeStoryAndFreeSuspendKeys()
        && testGameApplicationClearsPreferenceOnlyAfterSuccessfulPostMapRestore()
        && testGameApplicationOwnsSharedPreferenceStoreThroughRestoreRetry()
        && testGameApplicationUsesItsConfiguredPreferenceStoreForManagerResume()
#if defined(__APPLE__)
        && testGameApplicationAutomaticallyOwnsApplePreferenceStore()
#else
        && testGameApplicationWithoutConfiguredPreferenceStoreRejectsManagerResume()
#endif
        && testGameApplicationPreparesFromPendingManagerResumeMode()
        && testManagerSceneTransitionPreparesTheApplicationResumeSession()
        && testGameApplicationManagerResumePreparationRequiresPendingRequest()
        && testGameApplicationPreferenceResumeFailuresAreExplicit()
        && testGameApplicationPreferenceReadDoesNotReplacePendingResume()
        && testGameApplicationSuspendPreparationRejectsMalformedBytesWithoutMutation()
        && testConstructorRegistersTheInitialGameScene()
        && testOwnedGameSceneRunsThroughManager()
        && testManagerSceneRemovalIsReportedByTheOwnedBootstrap()
        && testFactoryLoadsAndOwnsInitialFreeMapProjection()
        && testStoryFactoryLoadsMapStageAndSchedulesOpeningEvents()
        && testStoryFactoryRejectsFortySectionFreeMapContainer()
        && testFactoryImportsInitialNativeBaseDataForSubstituteScript()
        && testFactoryPassesConditionalAppearanceThroughGameHost()
        && testFactoryUsesStateDataHeadPresenceForConditionType4()
        && testFactoryUsesGameEntryMaskForConditionType5()
        && testFactoryUsesSameNativeStateDataInventoryForEventInitAndRuntime()
        && testFactoryWithoutNativeInventorySnapshotRetainsCategory2HostFallback()
        && testFactoryCategoryZeroGetSoldierNeutralNeedsNoArmySnapshot()
        && testFactoryCategoryZeroGetSoldierFactionUsesInitialArmySnapshot()
        && testFactoryCategoryZeroGetSoldierMissingArmyUsesPredicateHostFallback()
        && testFactoryCategoryZeroGetAliveStateCountUsesRuinFlags()
        && testFactoryCategoryZeroGetExpressionVariableTypeZeroArgumentTwoUsesScriptTimerValue()
        && testFactoryCategoryZeroGetAliveStateCountFalseIsFinal()
        && testFactoryCategoryZeroGetAliveStateCountWithoutRuinSnapshotUsesHostFallback()
        && testFactoryRejectsUnknownConditionalAppearance()
        && testFactorySeedsFreshFreeMapTeamIndicesFromInitState()
        && testFactorySeedsInitialSallyModeGlobals()
        && testFactorySeedsLoadedSaveDataSkipGroup2BeforeEventCtrl()
        && testFactoryRejectsMalformedSaveDataSkipBeforeEventDataInit()
        && testFactoryRejectsInvalidNativeBaseDataSnapshot()
        && testFactoryPreservesResourceAndMapIdErrors()
        && testFreeMapViewHostFullInventoryReplacementFlow()
        && testFreeMapViewHostStageConfigGatesInventoryAndStartup()
        && testFreeMapViewHostRunsNativeStartScriptBeforeProcessNine()
        && testFreeMapViewHostAcceptsOnlyFourParticipantBits()
        && testFreeMapViewHostOffersOnlyMapSpecificGeneralPieces()
        && testGameEngineComputerAvoidBombMovesBombedBaseAway()
        && testFreeMapViewHostRunsBattleRoundAndCaptureFromInput()
        && testFreeMapViewHostAutomaticallyAdvancesAndSettlesBattlesOnCadence()
        && testFreeMapViewHostPreservesBgmRequestWithoutFakingPlayback()
        && testFreeMapAudioSettingsControl()
        && testNativeAudioVolumePreferenceStore()
        && testNativeBaseCursorEffectAtlasSelectorMapping()
        && testFreeMapViewHostProjectsMap32ScrollAndCursorEffects();

    if (!passed) return 1;
    std::cout << "[PASS] 48 GameApplication bootstrap, Story campaign and Free Map startup test groups\n";
}
