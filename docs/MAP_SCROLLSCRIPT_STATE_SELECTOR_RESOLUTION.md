# Script::mapScrollScript — state selectors 0..3 resolved

Date: 2026-12-15

## 1. State base indexes come from the section header

`MapData::LoadMapData(bool)` reads four signed bytes from the loaded section at offsets 0x19–0x1C and stores them as `STATE_DATA[0..3].baseIndex` (field +0x04). This happens before the mode-specific prefix loop. The Game load path copies the resulting state records for use by Script.

The values are identical in map.dat, trial_map.dat and tgs2009_map.dat for the four Story sections:

| Section | Raw bytes 0x19–0x1C | selector 0 | selector 1 | selector 2 | selector 3 |
|---:|---|---:|---:|---:|---:|
| 6 | `0A 19 3E FF` | 10 | 25 | 62 | -1 |
| 7 | `00 40 3F 20` | 0 | 64 | 63 | 32 |
| 8 | `41 17 FF FF` | 65 | 23 | -1 | -1 |
| 9 | `62 09 0C 54` | 98 | 9 | 12 | 84 |

The bytes are sign-extended; `0xFF` is the -1 sentinel. No selector command in these four event directories references a state whose baseIndex is -1.

## 2. mapScrollScript selector contract

The selector is the signed byte at command payload +1:

- `0..3`: fetch `STATE_DATA[selector].baseIndex` from +0x04, index the 100-entry BASE_DATA array, then load world X/Y from BASE_DATA +0x84/+0x88.
- `4`: immediate return; no scroll-target update.
- `-1`: use explicit 10×10 BASE_DATA matrix coordinates in payload +2/+3; search all 100 records; on no match, feed world point (0,0) into `worldToViewPos`.

The state-selector branch does not interpret payload +2/+3 as coordinates. This matters in section 9: command 98 has selector 0 and payload bytes beginning `19 13`, but it targets STATE_DATA[0] → BASE_DATA 98, not matrix coordinate (25,19).

## 3. Resolved selector targets

For each BASE_DATA index:
`matrix_x = index % 10`, `matrix_y = index / 10`;
`world_x = 160*matrix_x + 240`, `world_y = 144*matrix_y + 160`.

| Section | Selector | BASE_DATA index | Matrix | World point |
|---:|---:|---:|---:|---:|
| 6 | 0 | 10 | (0,1) | (240,304) |
| 6 | 1 | 25 | (5,2) | (1040,448) |
| 6 | 2 | 62 | (2,6) | (560,1024) |
| 6 | 3 | -1 | none | no valid target |
| 7 | 0 | 0 | (0,0) | (240,160) |
| 7 | 1 | 64 | (4,6) | (880,1024) |
| 7 | 2 | 63 | (3,6) | (720,1024) |
| 7 | 3 | 32 | (2,3) | (560,592) |
| 8 | 0 | 65 | (5,6) | (1040,1024) |
| 8 | 1 | 23 | (3,2) | (720,448) |
| 8 | 2 | -1 | none | no valid target |
| 8 | 3 | -1 | none | no valid target |
| 9 | 0 | 98 | (8,9) | (1520,1456) |
| 9 | 1 | 9 | (9,0) | (1680,160) |
| 9 | 2 | 12 | (2,1) | (560,304) |
| 9 | 3 | 84 | (4,8) | (880,1312) |

The -1 state entries are not used by any selector 0..3 command found in the parsed event directories; do not infer runtime behavior for an invalid selector target from these cases.

## 4. Every mapScrollScript command in sections 6–9

Event and command indexes below are zero-based. The explicit -1 rows resolve through the separate matrix-coordinate branch documented in `docs/MAP_SCROLLSCRIPT_BASE_TARGET_RESOLUTION.md`.

| Section | Event | Command | Offset | Selector | Resolved target |
|---:|---:|---:|---:|---:|---|
| 6 | 1 | 25 | 0x1BDB | 2 | BASE_DATA 62 → (560,1024) |
| 6 | 1 | 37 | 0x1C15 | 0 | BASE_DATA 10 → (240,304) |
| 6 | 2 | 20 | 0x1CC4 | -1 | matrix (5,5) → BASE_DATA 55 → (1040,880) |
| 6 | 2 | 47 | 0x1D4F | 0 | BASE_DATA 10 → (240,304) |
| 6 | 2 | 60 | 0x1D98 | 0 | BASE_DATA 10 → (240,304) |
| 6 | 9 | 18 | 0x2389 | -1 | matrix (5,5) → BASE_DATA 55 → (1040,880) |
| 6 | 9 | 45 | 0x2414 | 0 | BASE_DATA 10 → (240,304) |
| 6 | 9 | 58 | 0x245D | 0 | BASE_DATA 10 → (240,304) |
| 7 | 1 | 30 | 0x1FBB | 2 | BASE_DATA 63 → (720,1024) |
| 7 | 1 | 44 | 0x2007 | 0 | BASE_DATA 0 → (240,160) |
| 7 | 2 | 53 | 0x21B7 | 1 | BASE_DATA 64 → (880,1024) |
| 7 | 2 | 65 | 0x21FE | 4 | immediate return / no scroll |
| 8 | 2 | 4 | 0x21B0 | -1 | matrix (4,7) → BASE_DATA 74 → (880,1168) |
| 8 | 2 | 77 | 0x237E | 0 | BASE_DATA 65 → (1040,1024) |
| 8 | 2 | 117 | 0x245B | -1 | matrix (4,7) → BASE_DATA 74 → (880,1168) |
| 8 | 2 | 124 | 0x2484 | 0 | BASE_DATA 65 → (1040,1024) |
| 8 | 7 | 5 | 0x26EA | 1 | BASE_DATA 23 → (720,448) |
| 8 | 7 | 19 | 0x272F | 0 | BASE_DATA 65 → (1040,1024) |
| 9 | 1 | 5 | 0x2587 | 3 | BASE_DATA 84 → (880,1312) |
| 9 | 1 | 15 | 0x25B6 | 1 | BASE_DATA 9 → (1680,160) |
| 9 | 1 | 29 | 0x25FE | 0 | BASE_DATA 98 → (1520,1456) |
| 9 | 1 | 55 | 0x2684 | 3 | BASE_DATA 84 → (880,1312) |
| 9 | 1 | 64 | 0x26B1 | 1 | BASE_DATA 9 → (1680,160) |
| 9 | 1 | 74 | 0x26E0 | 0 | BASE_DATA 98 → (1520,1456) |
| 9 | 1 | 90 | 0x2731 | -1 | matrix (8,6) → BASE_DATA 68 → (1520,1024) |
| 9 | 1 | 98 | 0x275C | 0 | BASE_DATA 98 → (1520,1456) |

All selector 0..3 destinations are identical across the three pack variants because header bytes 0x19–0x1C are identical. The only observed variant difference in this scoped selector audit remains the explicit selector -1 command at section 9 offset 0x2731.

## 5. Next bounded step

Trace `Scene::Game::worldToViewPos` and the subsequent map-view/scroll target writes. Determine which view-state terms (zoom, viewport center, current map offset) are applied to the world points above, and whether the no-match world origin is clamped or retained. Keep this separate from the resolved BASE_DATA world points.


## 6. View-transform boundary

Every resolved BASE_DATA world point is passed through `mapScrollScript`'s scale-dependent anchor and then `worldToViewPos`. Story selects `Scene::Matrix[0]`; the current map-view scale is read from Game+42564. The caller stores the returned view target at Script+0x744/+0x748, direction at +0x74C/+0x750 and a 24-frame duration at +0x110. ARMv6 and ARMv7 currently show a +64-unit pre-call offset difference on V7; the final view-target difference remains unproven until both transforms and matrix tables are evaluated. See `docs/MAP_SCROLLSCRIPT_VIEW_TRANSFORM_NOTES.md`.
