#pragma once

#include "indexed_dat.hpp"
#include "free_map_section.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <utility>
#include <vector>

namespace hills_and_rivers::resources {

inline constexpr std::size_t kStoryStageCount = 10;
inline constexpr std::size_t kStoryStageSelectorCount = 3;
inline constexpr std::size_t kStoryStageItemCount = 5;
inline constexpr std::size_t kStoryStageRecordSize = 18;
inline constexpr std::size_t kStoryStagePrefixSize =
    kStoryStageCount * kStoryStageRecordSize;
inline constexpr std::size_t kStoryMapSectionCount = 13;

struct StoryStageSelectorData {
    std::int32_t generalIndex{-1};
    std::array<std::int32_t, kStoryStageItemCount> itemValues{{
        -1, -1, -1, -1, -1
    }};
};

struct StoryStageRecord {
    std::array<StoryStageSelectorData, kStoryStageSelectorCount> selectors{};
    std::array<std::uint8_t, kStoryStageRecordSize> rawBytes{};
};

enum class StoryStageDataError {
    none,
    file_open_failed,
    file_read_failed,
    truncated_native_prefix
};

// StoryStageData::load consumes exactly ten 18-byte records. The trailing 240
// bytes in the supplied stage.dat are retained verbatim but not interpreted.
class StoryStageData {
public:
    [[nodiscard]] static StoryStageData parse(
        const std::uint8_t* bytes, std::size_t size,
        StoryStageDataError& error) {
        StoryStageData result{};
        error = StoryStageDataError::none;
        if (bytes == nullptr || size < kStoryStagePrefixSize) {
            error = StoryStageDataError::truncated_native_prefix;
            return result;
        }

        for (std::size_t stageIndex = 0;
             stageIndex < kStoryStageCount; ++stageIndex) {
            const std::size_t offset =
                stageIndex * kStoryStageRecordSize;
            StoryStageRecord& stage = result.stages_[stageIndex];
            for (std::size_t byte = 0;
                 byte < kStoryStageRecordSize; ++byte) {
                stage.rawBytes[byte] = bytes[offset + byte];
            }

            // Native disk order is three signed General bytes first.
            for (std::size_t selector = 0;
                 selector < kStoryStageSelectorCount; ++selector) {
                stage.selectors[selector].generalIndex =
                    readSignedByte(bytes[offset + selector]);
            }
            // Then five signed item bytes for selector 1, then selector 2,
            // then selector 3. Native runtime expands each byte to int32.
            for (std::size_t selector = 0;
                 selector < kStoryStageSelectorCount; ++selector) {
                const std::size_t itemStart =
                    kStoryStageSelectorCount +
                    selector * kStoryStageItemCount;
                for (std::size_t item = 0;
                     item < kStoryStageItemCount; ++item) {
                    stage.selectors[selector].itemValues[item] =
                        readSignedByte(bytes[offset + itemStart + item]);
                }
            }
        }

        result.trailingData_.assign(
            bytes + kStoryStagePrefixSize, bytes + size);
        result.valid_ = true;
        return result;
    }

    [[nodiscard]] static StoryStageData loadFromFile(
        const std::filesystem::path& path,
        StoryStageDataError& error) {
        std::ifstream input(path, std::ios::binary);
        if (!input) {
            error = StoryStageDataError::file_open_failed;
            return {};
        }
        std::vector<std::uint8_t> bytes(
            (std::istreambuf_iterator<char>{input}),
            std::istreambuf_iterator<char>{});
        if (input.bad()) {
            error = StoryStageDataError::file_read_failed;
            return {};
        }
        return parse(bytes.data(), bytes.size(), error);
    }

    [[nodiscard]] const StoryStageRecord* stage(
        std::size_t index) const noexcept {
        return valid_ && index < stages_.size() ? &stages_[index] : nullptr;
    }

    [[nodiscard]] std::size_t stageCount() const noexcept {
        return valid_ ? stages_.size() : 0u;
    }

    [[nodiscard]] const std::vector<std::uint8_t>& trailingData() const noexcept {
        return trailingData_;
    }

private:
    [[nodiscard]] static std::int32_t readSignedByte(
        std::uint8_t value) noexcept {
        return value < 0x80u
            ? static_cast<std::int32_t>(value)
            : static_cast<std::int32_t>(value) - 0x100;
    }

    std::array<StoryStageRecord, kStoryStageCount> stages_{};
    std::vector<std::uint8_t> trailingData_{};
    bool valid_{false};
};

enum class StoryMapResourceError {
    none,
    file_open_failed,
    file_read_failed,
    invalid_indexed_container,
    no_story_sections,
    wrong_story_section_count
};

// Story map.dat has thirteen indexed sections. Unlike freemap.dat, it must not
// be passed through FreeMapResource, whose contract is exactly forty sections.
class StoryMapResource {
public:
    [[nodiscard]] StoryMapResourceError loadFromFile(
        const std::filesystem::path& path) {
        close();
        std::ifstream input(path, std::ios::binary);
        if (!input) {
            error_ = StoryMapResourceError::file_open_failed;
            return error_;
        }
        try {
            bytes_.assign(
                std::istreambuf_iterator<char>(input),
                std::istreambuf_iterator<char>());
        } catch (...) {
            close();
            error_ = StoryMapResourceError::file_read_failed;
            return error_;
        }
        if (input.bad()) {
            close();
            error_ = StoryMapResourceError::file_read_failed;
            return error_;
        }

        view_ = IndexedDatView::parse(bytes_.data(), bytes_.size());
        if (!view_.valid()) {
            close();
            error_ = StoryMapResourceError::invalid_indexed_container;
            return error_;
        }
        if (view_.sectionCount() == 0u) {
            close();
            error_ = StoryMapResourceError::no_story_sections;
            return error_;
        }
        if (view_.sectionCount() != kStoryMapSectionCount) {
            close();
            error_ = StoryMapResourceError::wrong_story_section_count;
            return error_;
        }
        error_ = StoryMapResourceError::none;
        return error_;
    }

    void close() noexcept {
        view_ = IndexedDatView{};
        std::vector<std::uint8_t>().swap(bytes_);
        error_ = StoryMapResourceError::none;
    }

    [[nodiscard]] bool loaded() const noexcept {
        return error_ == StoryMapResourceError::none && view_.valid();
    }

    [[nodiscard]] StoryMapResourceError error() const noexcept {
        return error_;
    }

    [[nodiscard]] std::size_t sectionCount() const noexcept {
        return loaded() ? view_.sectionCount() : 0u;
    }

    [[nodiscard]] ByteView section(std::size_t index) const noexcept {
        return loaded() ? view_.section(index) : ByteView{};
    }

    [[nodiscard]] FreeMapSectionParseResult parseSection(
        std::size_t index) const noexcept {
        return parseFreeMapSection(section(index));
    }

private:
    std::vector<std::uint8_t> bytes_{};
    IndexedDatView view_{};
    StoryMapResourceError error_{StoryMapResourceError::none};
};

} // namespace hills_and_rivers::resources
