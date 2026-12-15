# Script::mapScrollScript — BASE_DATA matrix target and fallback

Date: 2026-12-15

## Source identity

- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Story section-9 event payload and three-pack hashes are in `docs/MAP_STORY_MODE3_INTENDED_PARSE_MANIFEST.json`.
- BASE_DATA layout and the index-to-matrix/world-point stores are independently recorded in `docs/MAP_RECORD_NOTES.md`, section "BASE_DATA matrix and world positions +0x7C..+0x88".

## 1. Coordinate domain — 10×10 BASE_DATA matrix, not the map's 30×30 tile grid

`MapData::indexToMatrix(int)` maps each of the 100 BASE_DATA slots:

```
matrix_x = index % 10
matrix_y = index / 10
world_x  = 160 * matrix_x + 240
world_y  = 144 * matrix_y + 160
```

All 100 records receive these values regardless of base occupancy:
- BASE_DATA +0x7C = matrix_x (0..9)
- BASE_DATA +0x80 = matrix_y (0..9)
- BASE_DATA +0x84 = world_x float
- BASE_DATA +0x88 = world_y float

Architecture-paired MapData stores:
| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| `indexToMatrix` call | 0x6E078 | 0x6C8B4 |
| matrix column store (+0x7C) | 0x6E088 | 0x6C8C4 |
| matrix row store (+0x80) | 0x6E08C | 0x6C8C8 |
| world X float store (+0x84) | 0x6E0F4 | 0x6C920 |
| world Y float store (+0x88) | 0x6E100 | 0x6C93C |

The section dimensions 21×21 or 30×30 are unrelated to this separate 10×10 BASE_DATA slot matrix. Therefore an explicit pair such as (25,19) is not a map-tile coordinate accepted by this handler.

## 2. mapScrollScript explicit-coordinate branch

Function entry: ARMv6 0x73434; ARMv7 0x71C08.

The signed selector is payload byte +1:
- selector 4: immediate return (no scroll update);
- selector -1 (0xFF): explicit BASE_DATA matrix coordinate;
- selectors 0..3: use STATE_DATA[selector].baseIndex and then look up that BASE_DATA record.

For selector -1, the handler reads unsigned X/Y from payload bytes +2/+3 and scans all 100 BASE_DATA records. The record array starts at Game+0x5700, ends at Game+0x9D50, and each record is 180 bytes (0xB4). It compares X with +0x7C and Y with +0x80. On a match, it loads the record's world point from +0x84/+0x88 and calls `Scene::Game::worldToViewPos`.

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| explicit selector branch | 0x7345C | 0x71C30 |
| load X/Y | 0x73540 / 0x73544 | 0x71D1C / 0x71D20 |
| BASE_DATA scan start | 0x73550 | 0x71D28 |
| compare matrix X/Y | 0x73578 / 0x73558 | 0x71D54 / 0x71D34 |
| matched world X/Y loads | 0x73568 / 0x73564 | 0x71D44 / 0x71D40 |
| no-match fallback | 0x73588 / 0x7358C | 0x71D64 / 0x71D68 |
| `worldToViewPos` call | 0x735E4 | 0x71DC0 |

The no-match path loads a literal float 0.0 and copies it to the second coordinate register:
- ARMv6 VLDR at 0x73588 reads the zero literal at 0x737CC; VMOV at 0x7358C copies it.
- ARMv7 VLDR at 0x71D64 reads the zero literal at 0x71FB0; VMOV at 0x71D68 copies it.

It then joins the same `worldToViewPos` path. Thus an invalid explicit coordinate does not leave the camera target untouched; it feeds world point **(0.0, 0.0)** into the view transform.

## 3. Section 9 variant delta — actual runtime effect

The corrected Story mode-3 parse places the opcode-24 command at section-relative 0x2731, event index 1, nested command index 90:

| Pack | Command | Explicit BASE_DATA matrix | Result |
|---|---|---|---|
| map.dat | `18 06 FF 08 06 08 00 01` | (8,6) | matches BASE_DATA index 68; world point (1520,1024) |
| trial_map.dat | `18 06 FF 19 13 08 00 01` | (25,19) | no BASE_DATA match; fallback world point (0,0) |
| tgs2009_map.dat | `18 06 FF 19 13 08 00 01` | (25,19) | no BASE_DATA match; fallback world point (0,0) |

The valid index is `6*10+8 = 68`. Its world point is:
- X = `160*8+240 = 1520`
- Y = `144*6+160 = 1024`

No BASE_DATA row can have matrix (25,19), because the indexToMatrix domain is exactly columns/rows 0..9. The two bytes previously noted at section offsets 0x2734/0x2735 therefore change the command from a valid target (base slot 68) to the no-match origin fallback.

This is not a direct camera pixel coordinate: `worldToViewPos` transforms the selected world point using the current Game view state, and the resulting vector is written to the Game scroll target fields.

## 4. Other explicit-coordinate mapScrollScript commands in sections 6–9

The same recovered event parser finds these selector -1 commands:

| Pack section | Event / command (zero-based) | Command offset | X,Y | BASE_DATA index | World point |
|---:|---:|---:|---:|---:|---:|
| 6 | event 2 / command 20 | 0x1CC4 | (5,5) | 55 | (1040,880) |
| 6 | event 9 / command 18 | 0x2389 | (5,5) | 55 | (1040,880) |
| 8 | event 2 / command 4 | 0x21B0 | (4,7) | 74 | (880,1168) |
| 8 | event 2 / command 117 | 0x245B | (4,7) | 74 | (880,1168) |
| 9 | event 1 / command 90 | 0x2731 | (8,6) | 68 | (1520,1024) |

Section 7 has no selector -1 mapScrollScript command in the parsed event directory. All selector -1 commands in canonical map.dat sections 6–9 are valid 10×10 BASE_DATA matrix targets. The trial/tgs section-9 replacement is the only out-of-domain pair found in this scoped comparison.

## 5. Next bounded step

Audit the other mapScrollScript selector branch: selectors 0..3 load `STATE_DATA[selector].baseIndex` from +0x04, then use that BASE_DATA row's +0x84/+0x88 world point. Trace how the four state base indexes are initialized for Story sections 6–9 and map each command to its actual destination. Selector 4 returns without changing the scroll target.


## 6. State selectors 0..3 are now resolved

The four state base indexes are signed bytes at section offsets 0x19–0x1C, copied into `STATE_DATA[0..3].baseIndex`. Values for sections 6–9 are:
- section 6: `[10,25,62,-1]`
- section 7: `[0,64,63,32]`
- section 8: `[65,23,-1,-1]`
- section 9: `[98,9,12,84]`

The selector 0..3 branch of `mapScrollScript` indexes that state record, reads +0x04, then uses the corresponding BASE_DATA world point +0x84/+0x88. Selector 4 returns without updating scroll. Full per-command mapping and world points: `docs/MAP_SCROLLSCRIPT_STATE_SELECTOR_RESOLUTION.md`. The next unresolved layer is the `worldToViewPos` transform and subsequent scroll-target writes.


The returned vector is stored at Script +0x744/+0x748, compared with the current map-view position at Game map-view +0x48/+0x4C, and converted into a normalized direction at Script +0x74C/+0x750. The scroll counter at Script +0x10C advances and duration +0x110 is set to 24. Full transform inputs and the V6/V7 pre-call offset difference: `docs/MAP_SCROLLSCRIPT_VIEW_TRANSFORM_NOTES.md`.
