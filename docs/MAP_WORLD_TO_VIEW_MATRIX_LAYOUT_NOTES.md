# Story world-to-view transform — Matrix receiver layout and initial map scale

Date: 2026-12-15

## Source identity

- Universal Mach-O: `HillsAndRiversRemain_game`, extracted from the project ZIP whose SHA-256 is `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Paired disassemblies: `armv6.dis` and `armv7.dis` from the same archive.
- Addresses below are slice-relative Mach-O VM addresses, not file offsets.

## Confirmed: Story map-view scale is initialized to exactly 0.5

`Scene::Game::GameSceneInit()` writes IEEE-754 binary32 `0x3F000000` (0.5f) to Game offset `+42564` (decimal), i.e. `Game + 42496 + 68`. This is the scale field later read by `Script::mapScrollScript`.

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| GameSceneInit entry | 0x391A0 | 0x38034 |
| materialize 0.5f | 0x391DC: `mov r1,#0x3F000000` | 0x38070: `mov r1,#0x3F000000` |
| destination address calculation | 0x391C8–0x391CC: Game + 42496 + 68 | 0x38054–0x38058: Game + 42496 + 68 |
| scale store | 0x391E0 | 0x38078 |
| exact stored bits | `00 00 00 3F` | `00 00 00 3F` |

This establishes the initial Story map-view scale at GameSceneInit. It does not by itself prove the scale remains 0.5 after later zoom/input processing.

## Confirmed: all six stage geometry getters use the same selected Matrix object

Story startup writes zero to `Game+0xA7E0`, selecting Matrix index 0. The getters read that selector and index the same global `boost::array<Scene::Matrix,40>`:

- `getStageWidth()`: first pointer in the selected Matrix (`Matrix +0x00`) → `boost::array<int,11>` → selected index.
- `getStageHeight()`: second pointer (`Matrix +0x04`) → `boost::array<int,11>` → selected index.
- `getStageScrollMaxX()`: first pointer → `boost::array<float,11>`.
- `getStageScrollMaxY()`: second pointer → `boost::array<float,11>`.
- `getStageScrollOffsetMaxX()`: first pointer → a separate `boost::array<float,11>`.
- `getStageScrollOffsetMaxY()`: second pointer → a separate `boost::array<float,11>`.

Therefore `Scene::Matrix` is an 8-byte pair of pointers to the X/Y geometry arrays; it is not itself the 11-value geometry table. The selected index is the independent Game field at +0xA7E0.

| Evidence | ARMv6 | ARMv7 |
|---|---:|---:|
| Game selector load in getter | 0xF930, literal resolves to Game+0xA7E0 | 0xEFA0, immediate `movw r9,#0xA7E0` |
| Matrix[40] global base used by getter | 0x1082A8 | 0x1062A8 |
| width getter | 0xF9C0 | 0xF028 |
| height getter | 0xF924 | 0xEF90 |
| scrollMaxX getter | 0xFB1C | 0xF174 |
| scrollMaxY getter | 0xFADC | 0xF138 |
| scrollOffsetMaxX getter | 0xFA9C | 0xF0FC |
| scrollOffsetMaxY getter | 0xFA5C | 0xF0C0 |

The Matrix array bases are in each slice's BSS. The getter code proves the receiver layout and pointer selection, but these addresses alone do not reveal the runtime pointer values installed into Matrix[0].

## Transform structure and remaining work

The paired `worldToViewPos(float, Vector2 const&)` functions call the six getters above, divide the world input by the selected width/height, then apply VFP arithmetic using the selected scroll maxima, scroll offsets and the float argument. ARMv7 has the VFP operations decoded in the current disassembly; ARMv6's corresponding VFP words are represented as `.long` in the existing listing and must be decoded from raw instruction bytes before asserting algebraic equivalence.

The next evidence step is to trace the global initialization/data population that installs the two pointers in `Scene::Matrix[0]`, recover the four 11-element float tables and two 11-element integer tables, and then decode/compare both architecture-specific transforms. Only after that can the final Story camera target for the resolved BASE_DATA world points be calculated.

## Evidence boundary

Confirmed here: initial Story scale = 0.5f; Matrix selector = Game+0xA7E0; Matrix[0] getter receiver layout; getter-to-table type/length and the six paired function entries.

Not yet confirmed: Matrix[0] runtime pointer values; actual 11 table contents; whether later runtime zoom changes the initial 0.5f; complete V6/V7 algebraic equivalence; final numeric camera target.
