#pragma once

// Portable projection of Scene::Game::mapReWrite(x,y,mapKind,removeExisting)
// for selector 23. Horizontal and vertical static maps own different vectors.

#include "override_map_rewrite_projection.hpp"

#include <array>
#include <cstdint>

namespace hills_and_rivers::game {

inline constexpr std::array<OverrideMapChipRecord, 25>
    kSelector23HorizontalMap{{
    OverrideMapChipRecord{
        {{0, 0}},
        {0.0F, 0.0F, 128.0F, 64.0F},
        {320.0F, 192.0F, 128.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{1, 0}},
        {128.0F, 0.0F, 128.0F, 64.0F},
        {480.0F, 192.0F, 128.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{2, 0}},
        {256.0F, 0.0F, 128.0F, 64.0F},
        {640.0F, 192.0F, 128.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{3, 0}},
        {384.0F, 0.0F, 128.0F, 64.0F},
        {800.0F, 192.0F, 128.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{4, 0}},
        {0.0F, 64.0F, 128.0F, 64.0F},
        {960.0F, 192.0F, 128.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{2, 1}},
        {0.0F, 128.0F, 96.0F, 64.0F},
        {657.0F, 352.0F, 96.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{3, 1}},
        {96.0F, 128.0F, 96.0F, 64.0F},
        {817.0F, 352.0F, 96.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{4, 1}},
        {192.0F, 128.0F, 96.0F, 64.0F},
        {977.0F, 352.0F, 96.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{0, 2}},
        {0.0F, 192.0F, 96.0F, 64.0F},
        {337.0F, 480.0F, 96.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{1, 2}},
        {96.0F, 192.0F, 96.0F, 64.0F},
        {497.0F, 480.0F, 96.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{3, 2}},
        {192.0F, 192.0F, 96.0F, 64.0F},
        {817.0F, 480.0F, 96.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{4, 2}},
        {288.0F, 192.0F, 96.0F, 64.0F},
        {977.0F, 480.0F, 96.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{0, 3}},
        {0.0F, 256.0F, 96.0F, 64.0F},
        {337.0F, 640.0F, 96.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{1, 3}},
        {96.0F, 256.0F, 96.0F, 64.0F},
        {497.0F, 640.0F, 96.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{2, 3}},
        {192.0F, 256.0F, 96.0F, 64.0F},
        {657.0F, 640.0F, 96.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{3, 3}},
        {288.0F, 256.0F, 96.0F, 64.0F},
        {817.0F, 640.0F, 96.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{4, 3}},
        {384.0F, 256.0F, 96.0F, 64.0F},
        {977.0F, 640.0F, 96.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{0, 4}},
        {0.0F, 320.0F, 96.0F, 64.0F},
        {337.0F, 768.0F, 96.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{1, 4}},
        {96.0F, 320.0F, 96.0F, 64.0F},
        {497.0F, 768.0F, 96.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{3, 4}},
        {192.0F, 320.0F, 96.0F, 64.0F},
        {817.0F, 768.0F, 96.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{4, 4}},
        {288.0F, 320.0F, 96.0F, 64.0F},
        {977.0F, 768.0F, 96.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{0, 5}},
        {0.0F, 448.0F, 128.0F, 64.0F},
        {320.0F, 928.0F, 128.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{1, 5}},
        {128.0F, 448.0F, 128.0F, 64.0F},
        {480.0F, 928.0F, 128.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{3, 5}},
        {256.0F, 448.0F, 128.0F, 64.0F},
        {800.0F, 928.0F, 128.0F, 64.0F}}
    },
    OverrideMapChipRecord{
        {{4, 5}},
        {384.0F, 448.0F, 128.0F, 64.0F},
        {960.0F, 928.0F, 128.0F, 64.0F}}
    }
}};

inline constexpr std::array<OverrideMapChipRecord, 22>
    kSelector23VerticalMap{{
    OverrideMapChipRecord{
        {{0, 0}},
        {0.0F, 0.0F, 64.0F, 96.0F},
        {273.0F, 256.0F, 64.0F, 96.0F}}
    },
    OverrideMapChipRecord{
        {{1, 0}},
        {64.0F, 0.0F, 64.0F, 96.0F},
        {433.0F, 256.0F, 64.0F, 96.0F}}
    },
    OverrideMapChipRecord{
        {{2, 0}},
        {128.0F, 0.0F, 64.0F, 96.0F},
        {593.0F, 256.0F, 64.0F, 96.0F}}
    },
    OverrideMapChipRecord{
        {{3, 0}},
        {192.0F, 0.0F, 64.0F, 96.0F},
        {753.0F, 256.0F, 64.0F, 96.0F}}
    },
    OverrideMapChipRecord{
        {{4, 0}},
        {256.0F, 0.0F, 64.0F, 96.0F},
        {913.0F, 256.0F, 64.0F, 96.0F}}
    },
    OverrideMapChipRecord{
        {{5, 0}},
        {320.0F, 0.0F, 64.0F, 96.0F},
        {1073.0F, 256.0F, 64.0F, 96.0F}}
    },
    OverrideMapChipRecord{
        {{0, 1}},
        {256.0F, 96.0F, 64.0F, 128.0F},
        {273.0F, 384.0F, 64.0F, 128.0F}}
    },
    OverrideMapChipRecord{
        {{1, 1}},
        {320.0F, 96.0F, 64.0F, 128.0F},
        {433.0F, 384.0F, 64.0F, 128.0F}}
    },
    OverrideMapChipRecord{
        {{2, 1}},
        {384.0F, 96.0F, 64.0F, 128.0F},
        {593.0F, 384.0F, 64.0F, 128.0F}}
    },
    OverrideMapChipRecord{
        {{5, 1}},
        {448.0F, 96.0F, 64.0F, 128.0F},
        {1073.0F, 384.0F, 64.0F, 128.0F}}
    },
    OverrideMapChipRecord{
        {{0, 2}},
        {192.0F, 256.0F, 64.0F, 128.0F},
        {273.0F, 544.0F, 64.0F, 128.0F}}
    },
    OverrideMapChipRecord{
        {{1, 2}},
        {256.0F, 256.0F, 64.0F, 128.0F},
        {433.0F, 544.0F, 64.0F, 128.0F}}
    },
    OverrideMapChipRecord{
        {{3, 2}},
        {320.0F, 256.0F, 64.0F, 128.0F},
        {753.0F, 544.0F, 64.0F, 128.0F}}
    },
    OverrideMapChipRecord{
        {{4, 2}},
        {384.0F, 256.0F, 64.0F, 128.0F},
        {913.0F, 544.0F, 64.0F, 128.0F}}
    },
    OverrideMapChipRecord{
        {{5, 2}},
        {448.0F, 256.0F, 64.0F, 128.0F},
        {1073.0F, 544.0F, 64.0F, 128.0F}}
    },
    OverrideMapChipRecord{
        {{0, 3}},
        {0.0F, 384.0F, 64.0F, 128.0F},
        {273.0F, 672.0F, 64.0F, 128.0F}}
    },
    OverrideMapChipRecord{
        {{4, 3}},
        {64.0F, 384.0F, 64.0F, 128.0F},
        {913.0F, 672.0F, 64.0F, 128.0F}}
    },
    OverrideMapChipRecord{
        {{5, 3}},
        {128.0F, 384.0F, 64.0F, 128.0F},
        {1073.0F, 672.0F, 64.0F, 128.0F}}
    },
    OverrideMapChipRecord{
        {{0, 4}},
        {256.0F, 416.0F, 64.0F, 96.0F},
        {273.0F, 832.0F, 64.0F, 96.0F}}
    },
    OverrideMapChipRecord{
        {{1, 4}},
        {320.0F, 416.0F, 64.0F, 96.0F},
        {433.0F, 832.0F, 64.0F, 96.0F}}
    },
    OverrideMapChipRecord{
        {{2, 4}},
        {384.0F, 416.0F, 64.0F, 96.0F},
        {593.0F, 832.0F, 64.0F, 96.0F}}
    },
    OverrideMapChipRecord{
        {{3, 4}},
        {448.0F, 416.0F, 64.0F, 96.0F},
        {753.0F, 832.0F, 64.0F, 96.0F}}
    }
}};

[[nodiscard]] inline OverrideMapRewriteProjection
projectSelectorTwentyThreeFourArgumentMapRewrite(
    std::int32_t x,
    std::int32_t y,
    std::int32_t mapKind,
    bool removeExisting)
{
    const std::array<std::int32_t, 2> key{{x, y}};
    const OverrideMapChipRecord* matchingRecord = nullptr;
    OverrideMapLiveVectorOwner vectorOwner =
        OverrideMapLiveVectorOwner::first_at_a3e0;

    if (mapKind == 3) {
        vectorOwner = OverrideMapLiveVectorOwner::first_at_a3e0;
        for (const auto& record : kSelector23HorizontalMap) {
            if (record.key == key) {
                matchingRecord = &record;
                break;
            }
        }
    } else if (mapKind == 1) {
        vectorOwner = OverrideMapLiveVectorOwner::second_at_a3ec;
        for (const auto& record : kSelector23VerticalMap) {
            if (record.key == key) {
                matchingRecord = &record;
                break;
            }
        }
    } else {
        return {
            OverrideMapRewriteProjectionStatus::selector_has_no_native_case,
            std::nullopt,
            std::nullopt
        };
    }

    if (matchingRecord == nullptr) {
        // Native unordered_map::operator[] default-constructs a chip for an
        // unknown key. That architecture-sensitive record is not parity-safe
        // yet, so expose the boundary instead of fabricating its rectangles.
        return {
            OverrideMapRewriteProjectionStatus::four_argument_static_map_key_not_found,
            std::nullopt,
            std::nullopt
        };
    }

    return {
        OverrideMapRewriteProjectionStatus::chip_toggle_projection,
        std::nullopt,
        OverrideMapChipProjection{
            vectorOwner,
            *matchingRecord,
            removeExisting
                ? OverrideMapChipMutation::erase_if_found
                : OverrideMapChipMutation::insert_if_missing,
            !removeExisting
        }
    };
}

} // namespace hills_and_rivers::game
