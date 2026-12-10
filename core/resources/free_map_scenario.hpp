#pragma once

#include "free_map_resource.hpp"
#include "free_map_section.hpp"

#include <cstddef>
#include <filesystem>

namespace hills_and_rivers::resources {

enum class FreeMapScenarioError {
    none,
    not_loaded,
    resource_load_failed,
    invalid_map_id,
    section_parse_failed
};

// Owns freemap.dat for as long as the decoded section is exposed. The section
// contains non-owning views of opaque spans/trailing bytes, so this wrapper is
// deliberately non-copyable and non-movable.
class FreeMapScenario final {
public:
    FreeMapScenario() = default;

    FreeMapScenario(const FreeMapScenario&) = delete;
    FreeMapScenario& operator=(const FreeMapScenario&) = delete;
    FreeMapScenario(FreeMapScenario&&) = delete;
    FreeMapScenario& operator=(FreeMapScenario&&) = delete;

    [[nodiscard]] FreeMapScenarioError loadFromFile(
        const std::filesystem::path& path,
        std::size_t actualMapId)
    {
        close();

        resourceError_ = resource_.loadFromFile(path);
        if (resourceError_ != FreeMapResourceError::none) {
            error_ = FreeMapScenarioError::resource_load_failed;
            return error_;
        }

        if (actualMapId >= resource_.sectionCount()) {
            resource_.close();
            resourceError_ = FreeMapResourceError::not_loaded;
            error_ = FreeMapScenarioError::invalid_map_id;
            return error_;
        }

        const FreeMapSectionParseResult parsed =
            parseFreeMapSection(resource_.section(actualMapId));
        if (!parsed) {
            sectionError_ = parsed.error;
            resource_.close();
            resourceError_ = FreeMapResourceError::not_loaded;
            error_ = FreeMapScenarioError::section_parse_failed;
            return error_;
        }

        // Copy the projection only. Its ByteViews still point into resource_'s
        // buffer, which is not moved while this wrapper exists.
        section_ = parsed.section;
        mapId_ = actualMapId;
        loaded_ = true;
        resourceError_ = FreeMapResourceError::none;
        sectionError_ = FreeMapSectionError::none;
        error_ = FreeMapScenarioError::none;
        return error_;
    }

    void close() noexcept {
        // Invalidate borrowed views before releasing their owning buffer.
        section_ = FreeMapSectionData{};
        loaded_ = false;
        mapId_ = 0;
        resource_.close();
        resourceError_ = FreeMapResourceError::not_loaded;
        sectionError_ = FreeMapSectionError::none;
        error_ = FreeMapScenarioError::not_loaded;
    }

    [[nodiscard]] bool loaded() const noexcept {
        return loaded_ && resource_.loaded();
    }

    [[nodiscard]] FreeMapScenarioError error() const noexcept {
        return error_;
    }

    [[nodiscard]] FreeMapResourceError resourceError() const noexcept {
        return resourceError_;
    }

    [[nodiscard]] FreeMapSectionError sectionError() const noexcept {
        return sectionError_;
    }

    [[nodiscard]] std::size_t mapId() const noexcept {
        return loaded() ? mapId_ : 0;
    }

    [[nodiscard]] const FreeMapSectionData* section() const noexcept {
        return loaded() ? &section_ : nullptr;
    }

private:
    // Declaration order matters: section_ is destroyed before resource_.
    FreeMapResource resource_{};
    FreeMapSectionData section_{};
    std::size_t mapId_{0};
    FreeMapScenarioError error_{FreeMapScenarioError::not_loaded};
    FreeMapResourceError resourceError_{FreeMapResourceError::not_loaded};
    FreeMapSectionError sectionError_{FreeMapSectionError::none};
    bool loaded_{false};
};

} // namespace hills_and_rivers::resources
