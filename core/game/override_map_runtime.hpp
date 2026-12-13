#pragma once

// Platform-neutral state owner for the native Scene::Game::mapFill path.
// Rectangles are retained as presentation data; this module does not draw.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace hills_and_rivers::game {

struct OverrideMapRect {
    float x{0.0F};
    float y{0.0F};
    float width{0.0F};
    float height{0.0F};
};

struct OverrideMapChipRecord {
    std::array<std::int32_t, 2> key{};
    OverrideMapRect source{};
    OverrideMapRect destination{};
};

static_assert(sizeof(OverrideMapChipRecord) == 40u,
              "native OverrideMapChip projection must remain 40 bytes");

enum class OverrideMapRuntimeStatus {
    removed,
    added,
    cleared,
    key_not_found,
    unsupported_key,
    unsupported_scenario
};

struct OverrideMapRuntimeResult {
    OverrideMapRuntimeStatus status{
        OverrideMapRuntimeStatus::unsupported_scenario};
    std::array<std::int32_t, 2> key{};
    std::size_t countBefore{0};
    std::size_t countAfter{0};
    bool stateChanged{false};
    std::optional<OverrideMapChipRecord> affectedRecord{};
};

class OverrideMapRuntime {
public:
    using Snapshot = std::vector<OverrideMapChipRecord>;

    [[nodiscard]] const Snapshot& chips() const noexcept {
        return chips_;
    }

    [[nodiscard]] Snapshot snapshot() const {
        return chips_;
    }

    void restoreSnapshot(Snapshot snapshot) {
        chips_ = std::move(snapshot);
    }

    [[nodiscard]] OverrideMapRuntimeResult applyMapFill(
        std::int32_t scenarioId,
        std::uint8_t firstKey,
        std::uint8_t secondKey) {
        const std::array<std::int32_t, 2> key{{
            static_cast<std::int32_t>(firstKey),
            static_cast<std::int32_t>(secondKey)
        }};
        OverrideMapRuntimeResult result{};
        result.key = key;
        result.countBefore = chips_.size();

        if (scenarioId == 20 || scenarioId == 35) {
            return eraseFirstMatching(key, result);
        }

        if (scenarioId == 29) {
            return toggleScenarioTwentyNineKey(key, result);
        }

        if (scenarioId == 39) {
            result.status = OverrideMapRuntimeStatus::cleared;
            result.stateChanged = !chips_.empty();
            chips_.clear();
            result.countAfter = chips_.size();
            return result;
        }

        result.status = OverrideMapRuntimeStatus::unsupported_scenario;
        result.countAfter = chips_.size();
        return result;
    }

private:
    [[nodiscard]] OverrideMapRuntimeResult eraseFirstMatching(
        const std::array<std::int32_t, 2>& key,
        OverrideMapRuntimeResult result) {
        for (auto it = chips_.begin(); it != chips_.end(); ++it) {
            if (it->key == key) {
                result.affectedRecord = *it;
                chips_.erase(it);
                result.status = OverrideMapRuntimeStatus::removed;
                result.stateChanged = true;
                result.countAfter = chips_.size();
                return result;
            }
        }
        result.status = OverrideMapRuntimeStatus::key_not_found;
        result.countAfter = chips_.size();
        return result;
    }

    [[nodiscard]] static std::optional<OverrideMapChipRecord>
    scenarioTwentyNineRecord(const std::array<std::int32_t, 2>& key) noexcept {
        if (key == std::array<std::int32_t, 2>{{3, 1}}) {
            return OverrideMapChipRecord{
                key,
                {16.0F, 176.0F, 96.0F, 320.0F},
                {736.0F, 352.0F, 96.0F, 320.0F}
            };
        }
        if (key == std::array<std::int32_t, 2>{{3, 7}}) {
            return OverrideMapChipRecord{
                key,
                {144.0F, 208.0F, 96.0F, 288.0F},
                {736.0F, 960.0F, 96.0F, 288.0F}
            };
        }
        if (key == std::array<std::int32_t, 2>{{1, 4}}) {
            return OverrideMapChipRecord{
                key,
                {288.0F, 224.0F, 192.0F, 64.0F},
                {448.0F, 768.0F, 192.0F, 64.0F}
            };
        }
        if (key == std::array<std::int32_t, 2>{{5, 4}}) {
            return OverrideMapChipRecord{
                key,
                {288.0F, 352.0F, 160.0F, 64.0F},
                {960.0F, 768.0F, 160.0F, 64.0F}
            };
        }
        return std::nullopt;
    }

    [[nodiscard]] OverrideMapRuntimeResult toggleScenarioTwentyNineKey(
        const std::array<std::int32_t, 2>& key,
        OverrideMapRuntimeResult result) {
        for (auto it = chips_.begin(); it != chips_.end(); ++it) {
            if (it->key == key) {
                result.affectedRecord = *it;
                chips_.erase(it);
                result.status = OverrideMapRuntimeStatus::removed;
                result.stateChanged = true;
                result.countAfter = chips_.size();
                return result;
            }
        }

        const auto record = scenarioTwentyNineRecord(key);
        if (!record.has_value()) {
            result.status = OverrideMapRuntimeStatus::unsupported_key;
            result.countAfter = chips_.size();
            return result;
        }

        chips_.push_back(*record);
        result.status = OverrideMapRuntimeStatus::added;
        result.stateChanged = true;
        result.affectedRecord = *record;
        result.countAfter = chips_.size();
        return result;
    }

    Snapshot chips_{};
};

} // namespace hills_and_rivers::game
