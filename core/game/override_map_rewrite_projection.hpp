#pragma once

// Renderer-independent projection of the two native mapReWrite selectors
// that update Game +0x5110 (pair<int,int> -> shared_ptr<ipl::Texture>).
// This exposes the exact key/resource request; loading and ownership of the
// actual ipl::Texture remain platform services outside this portable header.

#include "override_map_runtime.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace hills_and_rivers::game {

enum class OverrideMapRewriteProjectionStatus {
    texture_resource_request,
    four_argument_selector_uses_separate_path,
    chip_record_projection,
    chip_toggle_projection,
    scenario_chip_effect_not_projected,
    four_argument_static_map_key_not_found,
    selector_has_no_native_case
};

struct OverrideMapTextureResourceRequest {
    std::array<std::int32_t, 2> textureMapKey{{0, 0}};
    std::string pvrResourceName{};
    bool setsGameMapRewriteFlagA88C{true};
};

enum class OverrideMapLiveVectorOwner {
    first_at_a3e0,
    second_at_a3ec
};

enum class OverrideMapChipMutation {
    append,
    toggle_first_match,
    insert_if_missing,
    erase_if_found
};

struct OverrideMapChipProjection {
    OverrideMapLiveVectorOwner destination{
        OverrideMapLiveVectorOwner::first_at_a3e0};
    OverrideMapChipRecord record{};
    OverrideMapChipMutation mutation{OverrideMapChipMutation::append};
    // Native selectors 18/19 search first; only their exact accepted pairs
    // are inserted when the lookup misses.
    bool insertIfMissing{true};
};

struct OverrideMapRewriteProjection {
    OverrideMapRewriteProjectionStatus status{
        OverrideMapRewriteProjectionStatus::selector_has_no_native_case};
    std::optional<OverrideMapTextureResourceRequest> textureRequest{};
    std::optional<OverrideMapChipProjection> chipProjection{};
};

// Project the two-argument Scene::Game::mapReWrite(int,int) texture-map
// branches. Selectors 5 and 7 are the only cases in this function that update
// the pair-keyed texture map at Game +0x5110.
//
// Native ARMv6 and ARMv7 agree:
// - selector 5 ignores the passed pair and writes fixed key (2,1) from
//   "map_st06_2_1_02.pvr";
// - selector 7 writes the passed signed pair and formats
//   "map_st08_%d_%d_02.pvr" from those values;
// - both set Game +0xA88C to 1 after assigning the texture.
// Other mapReWrite chip constructors and the separate four-argument
// selector-23 overload deliberately remain outside this projection.
[[nodiscard]] inline OverrideMapRewriteProjection
projectTwoArgumentMapRewrite(
    std::int32_t savedScenarioSelector,
    std::int32_t x,
    std::int32_t y)
{
    if (savedScenarioSelector == 5) {
        return {
            OverrideMapRewriteProjectionStatus::texture_resource_request,
            OverrideMapTextureResourceRequest{
                {{2, 1}}, "map_st06_2_1_02.pvr", true
            }
        };
    }

    if (savedScenarioSelector == 7) {
        return {
            OverrideMapRewriteProjectionStatus::texture_resource_request,
            OverrideMapTextureResourceRequest{
                {{x, y}},
                "map_st08_" + std::to_string(x) + "_" +
                    std::to_string(y) + "_02.pvr",
                true
            }
        };
    }

    if (savedScenarioSelector == 23) {
        return {
            OverrideMapRewriteProjectionStatus::four_argument_selector_uses_separate_path,
            std::nullopt,
            std::nullopt
        };
    }

    // Selector 18 is a key toggle over the first live OverrideMap vector
    // (Game +0xA3E0). A found pair is erased; a missing pair is inserted with
    // this exact 40-byte chip. This is separate from selector-9 second-vector
    // append behavior and from opcode-25/mapFill.
    if (savedScenarioSelector == 18) {
        const bool insertIfMissing = x == 6 && y == 1;
        OverrideMapChipRecord record{};
        record.key = {{x, y}};
        if (insertIfMissing) {
            record.source = {0.0F, 0.0F, 352.0F, 96.0F};
            record.destination = {768.0F, 320.0F, 352.0F, 96.0F};
        }
        return {
            OverrideMapRewriteProjectionStatus::chip_toggle_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::first_at_a3e0,
                record,
                OverrideMapChipMutation::toggle_first_match,
                insertIfMissing
            }
        };
    }

    // Selector 36 has two independent append-only first-vector records.
    // Native uses Game +0xA3E0 and never looks up/erases an existing key.
    if (savedScenarioSelector == 36 && x == 1 && y == 3) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::first_at_a3e0,
                OverrideMapChipRecord{
                    {{1, 3}},
                    {32.0F, 224.0F, 96.0F, 288.0F},
                    {416.0F, 384.0F, 96.0F, 288.0F}
                },
                OverrideMapChipMutation::append,
                true
            }
        };
    }

    if (savedScenarioSelector == 36 && x == 4 && y == 5) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::first_at_a3e0,
                OverrideMapChipRecord{
                    {{4, 5}},
                    {0.0F, 32.0F, 512.0F, 96.0F},
                    {928.0F, 896.0F, 512.0F, 96.0F}
                },
                OverrideMapChipMutation::append,
                true
            }
        };
    }

    // Selector 39 always appends one fixed-geometry chip, retaining the
    // caller-supplied pair without a key whitelist. Native uses first vector
    // Game +0xA3E0; repeated calls append duplicate records.
    if (savedScenarioSelector == 39) {
        OverrideMapChipRecord record{};
        record.key = {{x, y}};
        record.source = {0.0F, 384.0F, 160.0F, 128.0F};
        record.destination = {704.0F, 480.0F, 160.0F, 128.0F};
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::first_at_a3e0,
                record,
                OverrideMapChipMutation::append,
                true
            }
        };
    }

    // Selector 33 appends either of two distinct predefined records to
    // the first live OverrideMapChip vector (Game +0xA3E0). It has no
    // lookup/erase path; repeated accepted calls append duplicates.
    if (savedScenarioSelector == 33 && x == 1 && y == 1) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::first_at_a3e0,
                OverrideMapChipRecord{
                    {{1, 1}},
                    {0.0F, 0.0F, 512.0F, 256.0F},
                    {256.0F, 256.0F, 512.0F, 256.0F}
                },
                OverrideMapChipMutation::append,
                true
            }
        };
    }

    if (savedScenarioSelector == 33 && x == 5 && y == 1) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::first_at_a3e0,
                OverrideMapChipRecord{
                    {{5, 1}},
                    {0.0F, 256.0F, 512.0F, 256.0F},
                    {800.0F, 256.0F, 512.0F, 256.0F}
                },
                OverrideMapChipMutation::append,
                true
            }
        };
    }

    // Selector 30 appends three distinct predefined records to the first
    // live OverrideMapChip vector (Game +0xA3E0). There is no lookup/erase;
    // repeated accepted calls append duplicates.
    if (savedScenarioSelector == 30 && x == 3 && y == 3) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::first_at_a3e0,
                OverrideMapChipRecord{
                    {{3, 3}},
                    {0.0F, 0.0F, 32.0F, 128.0F},
                    {768.0F, 672.0F, 32.0F, 128.0F}
                },
                OverrideMapChipMutation::append,
                true
            }
        };
    }

    if (savedScenarioSelector == 30 && x == 3 && y == 5) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::first_at_a3e0,
                OverrideMapChipRecord{
                    {{3, 5}},
                    {32.0F, 0.0F, 32.0F, 160.0F},
                    {768.0F, 800.0F, 32.0F, 160.0F}
                },
                OverrideMapChipMutation::append,
                true
            }
        };
    }

    if (savedScenarioSelector == 30 && x == 2 && y == 4) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::first_at_a3e0,
                OverrideMapChipRecord{
                    {{2, 4}},
                    {352.0F, 16.0F, 128.0F, 64.0F},
                    {640.0F, 768.0F, 128.0F, 64.0F}
                },
                OverrideMapChipMutation::append,
                true
            }
        };
    }

    if (savedScenarioSelector == 30 && x == 4 && y == 4) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::first_at_a3e0,
                OverrideMapChipRecord{
                    {{4, 4}},
                    {336.0F, 112.0F, 160.0F, 64.0F},
                    {800.0F, 768.0F, 160.0F, 64.0F}
                },
                OverrideMapChipMutation::append,
                true
            }
        };
    }

    // Selector 26 appends two distinct predefined records to the first
    // live OverrideMapChip vector (Game +0xA3E0). There is no lookup/erase;
    // repeated accepted calls append duplicates.
    if (savedScenarioSelector == 26 && x == 8 && y == 0) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::first_at_a3e0,
                OverrideMapChipRecord{
                    {{8, 0}},
                    {32.0F, 16.0F, 240.0F, 208.0F},
                    {1408.0F, 176.0F, 240.0F, 208.0F}
                },
                OverrideMapChipMutation::append,
                true
            }
        };
    }

    if (savedScenarioSelector == 26 && x == 0 && y == 8) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::first_at_a3e0,
                OverrideMapChipRecord{
                    {{0, 8}},
                    {16.0F, 288.0F, 240.0F, 208.0F},
                    {240.0F, 1216.0F, 240.0F, 208.0F}
                },
                OverrideMapChipMutation::append,
                true
            }
        };
    }

    // Selector 21 has five independent append-only records in the first
    // vector (Game +0xA3E0). There is no lookup/erase on these native paths.
    if (savedScenarioSelector == 21 && x == 2 && y == 0) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::first_at_a3e0,
                OverrideMapChipRecord{
                    {{2, 0}},
                    {0.0F, 0.0F, 96.0F, 224.0F},
                    {576.0F, 256.0F, 96.0F, 224.0F}
                },
                OverrideMapChipMutation::append,
                true
            }
        };
    }

    if (savedScenarioSelector == 21 && x == 0 && y == 2) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::first_at_a3e0,
                OverrideMapChipRecord{
                    {{0, 2}},
                    {96.0F, 0.0F, 256.0F, 96.0F},
                    {320.0F, 480.0F, 256.0F, 96.0F}
                },
                OverrideMapChipMutation::append,
                true
            }
        };
    }

    if (savedScenarioSelector == 21 && x == 1 && y == 4) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::first_at_a3e0,
                OverrideMapChipRecord{
                    {{1, 4}},
                    {96.0F, 96.0F, 96.0F, 128.0F},
                    {416.0F, 672.0F, 96.0F, 128.0F}
                },
                OverrideMapChipMutation::append,
                true
            }
        };
    }

    if (savedScenarioSelector == 21 && x == 2 && y == 4) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::first_at_a3e0,
                OverrideMapChipRecord{
                    {{2, 4}},
                    {192.0F, 96.0F, 96.0F, 128.0F},
                    {576.0F, 672.0F, 96.0F, 128.0F}
                },
                OverrideMapChipMutation::append,
                true
            }
        };
    }

    if (savedScenarioSelector == 21 && x == 4 && y == 1) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::first_at_a3e0,
                OverrideMapChipRecord{
                    {{4, 1}},
                    {384.0F, 0.0F, 128.0F, 96.0F},
                    {800.0F, 320.0F, 128.0F, 96.0F}
                },
                OverrideMapChipMutation::append,
                true
            }
        };
    }

    // Selector 20 appends either of two predefined chips to the first
    // live vector (Game +0xA3E0). This native branch has no mem_find/erase:
    // repeated accepted calls append repeated records.
    if (savedScenarioSelector == 20 && x == 2 && y == 2) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::first_at_a3e0,
                OverrideMapChipRecord{
                    {{2, 2}},
                    {0.0F, 0.0F, 96.0F, 448.0F},
                    {576.0F, 512.0F, 96.0F, 448.0F}
                },
                OverrideMapChipMutation::append,
                true
            }
        };
    }

    if (savedScenarioSelector == 20 && x == 4 && y == 2) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::first_at_a3e0,
                OverrideMapChipRecord{
                    {{4, 2}},
                    {160.0F, 0.0F, 96.0F, 128.0F},
                    {896.0F, 512.0F, 96.0F, 128.0F}
                },
                OverrideMapChipMutation::append,
                true
            }
        };
    }

    // Selector 19 toggles predefined records in the first live OverrideMap
    // vector (Game +0xA3E0). Native lookup happens before the pair whitelist:
    // any existing supplied key is removable, but only (7,1) and (8,1) may
    // be inserted after a miss. These keys have distinct 40-byte geometries.
    if (savedScenarioSelector == 19) {
        const bool pairSevenOne = x == 7 && y == 1;
        const bool pairEightOne = x == 8 && y == 1;
        const bool insertIfMissing = pairSevenOne || pairEightOne;
        OverrideMapChipRecord record{};
        record.key = {{x, y}};
        if (pairSevenOne) {
            record.source = {0.0F, 0.0F, 96.0F, 480.0F};
            record.destination = {1376.0F, 352.0F, 96.0F, 480.0F};
        } else if (pairEightOne) {
            record.source = {96.0F, 0.0F, 96.0F, 192.0F};
            record.destination = {1536.0F, 224.0F, 96.0F, 192.0F};
        }
        return {
            OverrideMapRewriteProjectionStatus::chip_toggle_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::first_at_a3e0,
                record,
                OverrideMapChipMutation::toggle_first_match,
                insertIfMissing
            }
        };
    }

    // All six selector-9 key pairs accepted by the native dispatcher have
    // independent mappings in both ARM slices. Each constructs its own 40-byte
    // chip in Game's second live vector at +0xA3EC; no CGRect is generalized.
    if (savedScenarioSelector == 9 && x == 9 && y == 4) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::second_at_a3ec,
                OverrideMapChipRecord{
                    {{9, 4}},
                    {16.0F, 16.0F, 96.0F, 192.0F},
                    {1696.0F, 672.0F, 96.0F, 192.0F}
                }
            }
        };
    }

    if (savedScenarioSelector == 9 && x == 0 && y == 2) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::second_at_a3ec,
                OverrideMapChipRecord{
                    {{0, 2}},
                    {16.0F, 304.0F, 96.0F, 192.0F},
                    {256.0F, 384.0F, 96.0F, 192.0F}
                }
            }
        };
    }

    if (savedScenarioSelector == 9 && x == 0 && y == 9) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::second_at_a3ec,
                OverrideMapChipRecord{
                    {{0, 9}},
                    {304.0F, 144.0F, 192.0F, 352.0F},
                    {256.0F, 1216.0F, 192.0F, 352.0F}
                }
            }
        };
    }

    if (savedScenarioSelector == 9 && x == 1 && y == 7) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::second_at_a3ec,
                OverrideMapChipRecord{
                    {{1, 7}},
                    {32.0F, 32.0F, 224.0F, 448.0F},
                    {416.0F, 960.0F, 224.0F, 448.0F}
                }
            }
        };
    }

    if (savedScenarioSelector == 9 && x == 6 && y == 9) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::second_at_a3ec,
                OverrideMapChipRecord{
                    {{6, 9}},
                    {320.0F, 32.0F, 96.0F, 320.0F},
                    {1216.0F, 1248.0F, 96.0F, 320.0F}
                }
            }
        };
    }

    if (savedScenarioSelector == 9 && x == 7 && y == 9) {
        return {
            OverrideMapRewriteProjectionStatus::chip_record_projection,
            std::nullopt,
            OverrideMapChipProjection{
                OverrideMapLiveVectorOwner::second_at_a3ec,
                OverrideMapChipRecord{
                    {{7, 9}},
                    {240.0F, 16.0F, 256.0F, 96.0F},
                    {1216.0F, 1472.0F, 256.0F, 96.0F}
                }
            }
        };
    }

    switch (savedScenarioSelector) {
        case 9:
        case 20:
        case 21:
        case 26:
        case 30:
        case 33:
        case 36:
        case 39:
            return {
                OverrideMapRewriteProjectionStatus::scenario_chip_effect_not_projected,
                std::nullopt
            };
        default:
            return {
                OverrideMapRewriteProjectionStatus::selector_has_no_native_case,
                std::nullopt
            };
    }
}

} // namespace hills_and_rivers::game
