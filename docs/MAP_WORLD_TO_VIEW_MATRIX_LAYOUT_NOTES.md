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

## 5. All six 11-element table contents recovered; raw data identical in both slices

The table bases are resolved from the six getter literal-pool calculations. Each table contains exactly 11 32-bit entries (44 bytes). The raw 44-byte spans were extracted from the corresponding ARMv6 and ARMv7 Mach-O slices and compared byte-for-byte; each pair is identical.

| Table | ARMv6 base | ARMv7 base | Values at indices 0..10 | SHA-256 of raw 44 bytes |
|---|---:|---:|---|---|
| Stage width (int) | 0x103250 | 0x101250 | `0,0,0,0,0,1247,1407,1567,1727,1877,2047` | `448d73c33695e7e529de67b0630012df5d882decdb5556d6f8686815049f6d18` |
| Stage height (int) | 0xFFBE0 | 0xFDBE0 | `0,0,0,0,0,1023,1215,1311,1471,1599,1759` | `0fb4b0d9ad7f31452d0c2a68a0d7d823199cfc75445c021ee1934ab445dbf926` |
| Scroll max X (float) | 0x10327C | 0x10127C | `0,0,0,0,0,-3.2,-3.85,-4.5,-5.2,-5.86,-6.53` | `d928c491ccdfcd1c073026481093e57eccc9096b1adb888db193bf4433717b32` |
| Scroll max Y (float) | 0xFFC64 | 0xFDC64 | `0,0,0,0,0,4.48,5.6,6.2,7.2,7.94,9` | `44b0ffbc2e2e6c5d3690f5353c79a68325f5f8408556256f7cb82a0413122e2d` |
| Scroll offset max X (float) | 0xFFC38 | 0xFDC38 | `0,0,0,0,0,4.2,4.84,5.5,6.21,7,7.53` | `04e80c9e856f8b909dab9e83cc0b0563b5e0a56d821489345fe1972cbff2ee95` |
| Scroll offset max Y (float) | 0xFFC0C | 0xFDC0C | `0,0,0,0,0,5.6,6.6,7.2,8.2,9,10` | `eb48a744752c9eed1e13ff1cdf161b168983fc51a41efdd3cd267aa6f1052402` |

Since Story selects Matrix[0]=(5,5), its selected geometry is:

- Stage width = 1247
- Stage height = 1023
- Scroll max X = -3.2
- Scroll max Y = 4.48
- Scroll offset max X = 4.2
- Scroll offset max Y = 5.6

The zero entries at indices 0–4 are present in all six arrays and are not omitted. The values above are binary32 where the table type is float; decimal display is rounded, while the SHA-256 values preserve the exact raw bytes.

## 6. Remaining transform work

Confirmed:
- Story selects Matrix index 0.
- Matrix[0] = (5,5), on ARMv6 and ARMv7.
- The full 40-entry index-pair array is identical across both slices.
- GameSceneInit initially sets map scale to 0.5f on both slices.
- All six getters select 11-element integer/float tables using the corresponding Matrix index.

Still open:
- complete VFP algebra / mapping from the recovered geometry values to final x/y output;
- whether later zoom processing changes scale before a given Story mapScrollScript event;
- explicit decoding of the ARMv6 VFP instruction words;
- final numeric camera target and complete V6/V7 transform comparison.

Next: decode the ARMv6 VFP instruction words and reconstruct the exact formula; then evaluate the same resolved BASE_DATA world points through both transforms.
