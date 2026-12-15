# Story world-to-view transform — Matrix index table and initial map scale

Date: 2026-12-15

## Source identity

- Universal Mach-O: `HillsAndRiversRemain_game`, extracted from project ZIP SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Paired disassemblies: `armv6.dis` and `armv7.dis` from that archive.
- Addresses are slice-relative Mach-O VM addresses, not file offsets.

## 1. Confirmed Story map-view scale at GameSceneInit

`Scene::Game::GameSceneInit()` stores IEEE-754 binary32 `0x3F000000` (0.5f) at Game offset +42564 (42496+68). This is the scale read by `Script::mapScrollScript`.

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| GameSceneInit entry | 0x391A0 | 0x38034 |
| materialize 0.5f | 0x391DC | 0x38070 |
| Game+42496+68 address calculation | 0x391C8–0x391CC | 0x38054–0x38058 |
| scale store | 0x391E0 | 0x38078 |
| stored bits | `00 00 00 3F` | `00 00 00 3F` |

This proves the initial GameSceneInit scale, not that later zoom input cannot change it.

## 2. Correction: Scene::Matrix is a pair of integer table indices, not pointers

The six `Scene::Game` getters all read the selected entry from the same `boost::array<Scene::Matrix,40>` using `Game+0xA7E0`:

- `getStageWidth()` loads the first 32-bit field of Matrix[index] and uses it as an index into an 11-element integer array.
- `getStageHeight()` loads the second 32-bit field and uses it as an index into another 11-element integer array.
- `getStageScrollMaxX/Y()` use the first/second field as indices into the corresponding 11-element float arrays.
- `getStageScrollOffsetMaxX/Y()` use the first/second field as indices into a second pair of 11-element float arrays.

Thus `Scene::Matrix` is an 8-byte pair of integer indices `(xIndex,yIndex)`. It does not contain pointers to the tables. The earlier pointer-pair interpretation was incorrect and is superseded by this constructor/static-initializer-backed result.

## 3. All 40 Matrix index pairs recovered; ARMv6 and ARMv7 match

The anonymous-namespace static initializer writes the complete 0x140-byte array as 40 pairs of 32-bit integers. The array base is:

| Slice | Matrix[40] global base | initializer PC that forms base | first two stores |
|---|---:|---:|---|
| ARMv6 | 0x1082A8 | 0x511FC | 0x51210 / 0x51214 |
| ARMv7 | 0x1062A8 | 0x4FED8 | 0x4FEEC / 0x4FEF0 |

The initializer sets constants `r1=10`, `r2=7`, `lr=5`, `r0=9`, `r12=6`, `r9=8`, then stores both words for all 40 entries. The 40 pairs below were independently reconstructed from every store in each slice; the lists are identical.

| Matrix index | xIndex | yIndex |
| 0 | 5 | 5 |
| 1 | 7 | 7 |
| 2 | 5 | 5 |
| 3 | 7 | 7 |
| 4 | 7 | 7 |
| 5 | 7 | 7 |
| 6 | 7 | 7 |
| 7 | 10 | 10 |
| 8 | 10 | 10 |
| 9 | 10 | 10 |
| 10 | 7 | 7 |
| 11 | 10 | 10 |
| 12 | 10 | 10 |
| 13 | 7 | 7 |
| 14 | 7 | 7 |
| 15 | 10 | 10 |
| 16 | 7 | 7 |
| 17 | 7 | 7 |
| 18 | 10 | 10 |
| 19 | 7 | 10 |
| 20 | 5 | 5 |
| 21 | 10 | 10 |
| 22 | 10 | 10 |
| 23 | 6 | 6 |
| 24 | 10 | 7 |
| 25 | 9 | 9 |
| 26 | 7 | 7 |
| 27 | 8 | 6 |
| 28 | 10 | 10 |
| 29 | 7 | 9 |
| 30 | 5 | 9 |
| 31 | 10 | 10 |
| 32 | 7 | 7 |
| 33 | 9 | 7 |
| 34 | 7 | 10 |
| 35 | 9 | 7 |
| 36 | 5 | 10 |
| 37 | 8 | 8 |
| 38 | 9 | 10 |
| 39 | 7 | 5 |

**Story selects index 0**, because `startStoryGame()` writes zero to `Game+0xA7E0`. Therefore the Story matrix selector resolves to `Matrix[0]=(5,5)` on both architectures.

## 4. Getter evidence and table contract

| Getter | ARMv6 | ARMv7 | Selected Matrix field | Consumer table |
|---|---:|---:|---|---|
| `getStageWidth()` | 0xF9C0 | 0xF028 | +0x00 | `boost::array<int,11>` |
| `getStageHeight()` | 0xF924 | 0xEF90 | +0x04 | `boost::array<int,11>` |
| `getStageScrollMaxX()` | 0xFB1C | 0xF174 | +0x00 | `boost::array<float,11>` |
| `getStageScrollMaxY()` | 0xFADC | 0xF138 | +0x04 | `boost::array<float,11>` |
| `getStageScrollOffsetMaxX()` | 0xFA9C | 0xF0FC | +0x00 | `boost::array<float,11>` |
| `getStageScrollOffsetMaxY()` | 0xFA5C | 0xF0C0 | +0x04 | `boost::array<float,11>` |

The getters also prove that Matrix is indexed by the Game field at +0xA7E0. The width/height integer tables and four float tables are separate global arrays; their numeric contents still need to be recovered and compared.

## 5. Remaining transform work

Confirmed:
- Story selects Matrix index 0.
- Matrix[0] = (5,5), on ARMv6 and ARMv7.
- The full 40-entry index-pair array is identical across both slices.
- GameSceneInit initially sets map scale to 0.5f on both slices.
- All six getters select 11-element integer/float tables using the corresponding Matrix index.

Still open:
- numeric contents of the two 11-element integer tables and four 11-element float tables;
- whether later zoom processing changes scale before a given Story mapScrollScript event;
- explicit decoding of the ARMv6 VFP instruction words;
- final numeric camera target and complete V6/V7 transform comparison.

Next: recover the six table contents from their actual data initializers/sections, then evaluate the same resolved BASE_DATA world points through both transforms.
