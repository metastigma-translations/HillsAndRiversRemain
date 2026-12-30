#pragma once

#include "binary_plist_string_table.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hills_and_rivers::resources {

enum class EventTextTableLoadStatus {
    not_attempted,
    loaded,
    io_error,
    invalid_plist
};

struct EventTextLocalizationLoadReport {
    EventTextTableLoadStatus game{EventTextTableLoadStatus::not_attempted};
    EventTextTableLoadStatus commonSentence{EventTextTableLoadStatus::not_attempted};
    EventTextTableLoadStatus storyText{EventTextTableLoadStatus::not_attempted};
    EventTextTableLoadStatus freeText{EventTextTableLoadStatus::not_attempted};
    EventTextTableLoadStatus tutorial{EventTextTableLoadStatus::not_attempted};
    EventTextTableLoadStatus epilogue{EventTextTableLoadStatus::not_attempted};
    EventTextTableLoadStatus chara{EventTextTableLoadStatus::not_attempted};

    [[nodiscard]] bool gameLoaded() const noexcept {
        return game == EventTextTableLoadStatus::loaded;
    }

    [[nodiscard]] bool commonSentenceLoaded() const noexcept {
        return commonSentence == EventTextTableLoadStatus::loaded;
    }

    [[nodiscard]] bool freeTextLoaded() const noexcept {
        return freeText == EventTextTableLoadStatus::loaded;
    }

    [[nodiscard]] bool tutorialLoaded() const noexcept {
        return tutorial == EventTextTableLoadStatus::loaded;
    }

    [[nodiscard]] bool epilogueLoaded() const noexcept {
        return epilogue == EventTextTableLoadStatus::loaded;
    }

    [[nodiscard]] bool charaLoaded() const noexcept {
        return chara == EventTextTableLoadStatus::loaded;
    }

    [[nodiscard]] bool anyLoaded() const noexcept {
        return gameLoaded() || commonSentenceLoaded() ||
               storyText == EventTextTableLoadStatus::loaded ||
               freeTextLoaded() || tutorialLoaded() || epilogueLoaded() ||
               charaLoaded();
    }
};

enum class EventTextStringLookupStatus {
    not_requested,
    resolved,
    unsupported_table_selector,
    table_not_loaded,
    key_not_found
};

struct EventTextStringLookupResult {
    EventTextStringLookupStatus status{
        EventTextStringLookupStatus::not_requested};
    std::int32_t tableSelector{-1};
    std::int32_t resourceKey{-1};
    std::optional<std::string_view> value{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == EventTextStringLookupStatus::resolved &&
               value.has_value();
    }
};

enum class EventTextSpeakerLookupStatus {
    resolved,
    no_name,
    name_id_unavailable,
    table_not_loaded,
    key_not_found
};

struct EventTextSpeakerLookupResult {
    EventTextSpeakerLookupStatus status{
        EventTextSpeakerLookupStatus::name_id_unavailable};
    std::int32_t nameId{-1};
    std::optional<std::string_view> value{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == EventTextSpeakerLookupStatus::resolved &&
               value.has_value();
    }
};

// Selector identities are paired ARMv6/ARMv7-confirmed in EventText::getText():
// 0=Game, 1=CommonSentence, 2=StoryTxt%02d (mapIndex),
// 3=FreeTxt%02d (mapIndex-1), 4=Tutorial, 5=Epilogue.
// Other native selector values remain explicit unsupported results.
class EventTextLocalizationCatalog final {
public:
    [[nodiscard]] EventTextLocalizationLoadReport loadEnglishDirectory(
        const std::filesystem::path& englishLprojDirectory,
        std::int32_t mapIndex) {
        report_ = {};
        report_.game = loadFile(
            game_, englishLprojDirectory / "Game.strings");
        report_.commonSentence = loadFile(
            commonSentence_, englishLprojDirectory / "CommonSentence.strings");

        if (mapIndex >= 0 && mapIndex <= 99) {
            char filename[32]{};
            std::snprintf(filename, sizeof(filename),
                          "StoryTxt%02d.strings", mapIndex);
            report_.storyText = loadFile(
                storyText_, englishLprojDirectory / filename);
        }

        // Native selector 3 formats FreeTxt%02d with EventText.mapIndex - 1.
        // For Free Map index 32 this is FreeTxt31.strings, not FreeTxt32.strings.
        if (mapIndex >= 1 && mapIndex <= 99) {
            char filename[32]{};
            std::snprintf(filename, sizeof(filename),
                          "FreeTxt%02d.strings", mapIndex - 1);
            report_.freeText = loadFile(
                freeText_, englishLprojDirectory / filename);
        }

        report_.tutorial = loadFile(
            tutorial_, englishLprojDirectory / "Tutorial.strings");
        report_.epilogue = loadFile(
            epilogue_, englishLprojDirectory / "Epilogue.strings");
        // EventText::getName formats "Name%d" then calls
        // NSBundle::localizedStringForKey:value:table: with table "Chara".
        report_.chara = loadFile(
            chara_, englishLprojDirectory / "Chara.strings");
        return report_;
    }

    [[nodiscard]] EventTextTableLoadStatus loadGameBytes(
        const std::vector<std::uint8_t>& bytes) {
        report_.game = loadBytes(game_, bytes);
        return report_.game;
    }

    [[nodiscard]] EventTextTableLoadStatus loadCommonSentenceBytes(
        const std::vector<std::uint8_t>& bytes) {
        report_.commonSentence = loadBytes(commonSentence_, bytes);
        return report_.commonSentence;
    }

    [[nodiscard]] EventTextTableLoadStatus loadStoryTextBytes(
        const std::vector<std::uint8_t>& bytes) {
        report_.storyText = loadBytes(storyText_, bytes);
        return report_.storyText;
    }

    [[nodiscard]] EventTextTableLoadStatus loadFreeTextBytes(
        const std::vector<std::uint8_t>& bytes) {
        report_.freeText = loadBytes(freeText_, bytes);
        return report_.freeText;
    }

    [[nodiscard]] EventTextTableLoadStatus loadTutorialBytes(
        const std::vector<std::uint8_t>& bytes) {
        report_.tutorial = loadBytes(tutorial_, bytes);
        return report_.tutorial;
    }

    [[nodiscard]] EventTextTableLoadStatus loadEpilogueBytes(
        const std::vector<std::uint8_t>& bytes) {
        report_.epilogue = loadBytes(epilogue_, bytes);
        return report_.epilogue;
    }

    [[nodiscard]] EventTextTableLoadStatus loadCharaBytes(
        const std::vector<std::uint8_t>& bytes) {
        report_.chara = loadBytes(chara_, bytes);
        return report_.chara;
    }

    [[nodiscard]] const EventTextLocalizationLoadReport& loadReport() const noexcept {
        return report_;
    }

    [[nodiscard]] EventTextStringLookupResult lookup(
        std::int32_t tableSelector,
        std::int32_t resourceKey) const {
        const BinaryPlistStringTable* table = nullptr;
        EventTextTableLoadStatus loadStatus =
            EventTextTableLoadStatus::not_attempted;

        switch (tableSelector) {
        case 0:
            table = &game_;
            loadStatus = report_.game;
            break;
        case 1:
            table = &commonSentence_;
            loadStatus = report_.commonSentence;
            break;
        case 2:
            table = &storyText_;
            loadStatus = report_.storyText;
            break;
        case 3:
            table = &freeText_;
            loadStatus = report_.freeText;
            break;
        case 4:
            table = &tutorial_;
            loadStatus = report_.tutorial;
            break;
        case 5:
            table = &epilogue_;
            loadStatus = report_.epilogue;
            break;
        default:
            return {
                EventTextStringLookupStatus::unsupported_table_selector,
                tableSelector, resourceKey, std::nullopt
            };
        }

        if (loadStatus != EventTextTableLoadStatus::loaded || table == nullptr) {
            return {
                EventTextStringLookupStatus::table_not_loaded,
                tableSelector, resourceKey, std::nullopt
            };
        }

        if (resourceKey < 0) {
            return {
                EventTextStringLookupStatus::key_not_found,
                tableSelector, resourceKey, std::nullopt
            };
        }

        const auto value = table->find(std::to_string(resourceKey));
        if (!value.has_value()) {
            return {
                EventTextStringLookupStatus::key_not_found,
                tableSelector, resourceKey, std::nullopt
            };
        }

        return {
            EventTextStringLookupStatus::resolved,
            tableSelector, resourceKey, value
        };
    }

    // Native EventText::getName() converts the final name ID to the key
    // "Name%d" and resolves it through the Chara.strings table. The image
    // atlas lookup is separate and remains a presentation resource.
    [[nodiscard]] EventTextSpeakerLookupResult lookupSpeakerName(
        std::optional<std::int32_t> nameId) const {
        if (!nameId.has_value()) {
            return {
                EventTextSpeakerLookupStatus::name_id_unavailable,
                -1, std::nullopt
            };
        }
        if (*nameId < 0) {
            return {
                EventTextSpeakerLookupStatus::no_name,
                *nameId, std::nullopt
            };
        }
        if (report_.chara != EventTextTableLoadStatus::loaded) {
            return {
                EventTextSpeakerLookupStatus::table_not_loaded,
                *nameId, std::nullopt
            };
        }
        const auto value = chara_.find(std::to_string(*nameId));
        if (!value.has_value()) {
            return {
                EventTextSpeakerLookupStatus::key_not_found,
                *nameId, std::nullopt
            };
        }
        return {
            EventTextSpeakerLookupStatus::resolved,
            *nameId, value
        };
    }

private:
    [[nodiscard]] static EventTextTableLoadStatus loadFile(
        BinaryPlistStringTable& table,
        const std::filesystem::path& path) {
        const auto status = table.loadFile(path);
        if (status == BinaryPlistStringTableStatus::success) {
            return EventTextTableLoadStatus::loaded;
        }
        return status == BinaryPlistStringTableStatus::io_error
            ? EventTextTableLoadStatus::io_error
            : EventTextTableLoadStatus::invalid_plist;
    }

    [[nodiscard]] static EventTextTableLoadStatus loadBytes(
        BinaryPlistStringTable& table,
        const std::vector<std::uint8_t>& bytes) {
        const auto status = table.loadBytes(bytes);
        if (status == BinaryPlistStringTableStatus::success) {
            return EventTextTableLoadStatus::loaded;
        }
        return status == BinaryPlistStringTableStatus::io_error
            ? EventTextTableLoadStatus::io_error
            : EventTextTableLoadStatus::invalid_plist;
    }

    BinaryPlistStringTable game_{};
    BinaryPlistStringTable commonSentence_{};
    BinaryPlistStringTable storyText_{};
    BinaryPlistStringTable freeText_{};
    BinaryPlistStringTable tutorial_{};
    BinaryPlistStringTable epilogue_{};
    BinaryPlistStringTable chara_{};
    EventTextLocalizationLoadReport report_{};
};

} // namespace hills_and_rivers::resources
