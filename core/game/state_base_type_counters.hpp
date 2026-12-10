#pragma once
#include "map_state.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::game {

inline constexpr std::size_t kStateBaseTypeCounterCount = 8;
// Numeric STATE_DATA counter index used by native IsPassable rule 1.
// Its gameplay label remains unspecified.
inline constexpr std::size_t kPassabilityRule1CounterIndex = 3;

class StateBaseTypeCounters {
public:
    using StateCounters = std::array<std::int32_t, kStateBaseTypeCounterCount>;
    using Storage = std::array<StateCounters, kStateCount>;

    StateBaseTypeCounters() = default;

    // MapData::LoadMapData initializes these counters by scanning occupied
    // BASE_DATA rows and incrementing the owner's entry for each base type.
    explicit StateBaseTypeCounters(const MapState& map) noexcept {
        for (const resources::BaseDataSeed& base : map.bases) {
            if (!base.occupied() ||
                base.ownerStateIndex < 0 ||
                base.ownerStateIndex >= static_cast<std::int8_t>(kStateCount) ||
                base.baseTypeIndex < 0 ||
                base.baseTypeIndex >=
                    static_cast<std::int8_t>(kStateBaseTypeCounterCount)) {
                continue;
            }
            ++values_[static_cast<std::size_t>(base.ownerStateIndex)]
                     [static_cast<std::size_t>(base.baseTypeIndex)];
        }
    }

    [[nodiscard]] std::optional<std::int32_t> value(
        std::int32_t ownerStateIndex,
        std::int32_t counterIndex) const noexcept {
        if (ownerStateIndex < 0 ||
            ownerStateIndex >= static_cast<std::int32_t>(kStateCount) ||
            counterIndex < 0 ||
            counterIndex >= static_cast<std::int32_t>(kStateBaseTypeCounterCount)) {
            return std::nullopt;
        }
        return values_[static_cast<std::size_t>(ownerStateIndex)]
                      [static_cast<std::size_t>(counterIndex)];
    }

    // Preserve the raw native signed integer; do not clamp negative values.
    [[nodiscard]] bool setValue(
        std::int32_t ownerStateIndex,
        std::int32_t counterIndex,
        std::int32_t rawValue) noexcept {
        if (ownerStateIndex < 0 ||
            ownerStateIndex >= static_cast<std::int32_t>(kStateCount) ||
            counterIndex < 0 ||
            counterIndex >= static_cast<std::int32_t>(kStateBaseTypeCounterCount)) {
            return false;
        }
        values_[static_cast<std::size_t>(ownerStateIndex)]
               [static_cast<std::size_t>(counterIndex)] = rawValue;
        return true;
    }

    [[nodiscard]] const Storage& rawValues() const noexcept { return values_; }

private:
    Storage values_{};
};

} // namespace hills_and_rivers::game
