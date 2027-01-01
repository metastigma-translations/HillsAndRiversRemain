# Game touch-gauge routing and repeat state

Last updated: 2026-12-11

## Scope and evidence status

This note isolates the three previously undocumented Game-relative fields `+0xA61C`, `+0xA6AC`, and `+0xA6C8`. ARMv6 and ARMv7 control flow for the gauge hit path, touch-end routing, and per-update repeat logic was compared directly in the supplied universal Mach-O.

- **Confirmed:** the field interactions and repeat-counter branch behavior described below, in both ARM slices.
- **Confirmed:** `longTapGauge()` changes the selected Sally gauge's pending troops, the matching temporary ARMY_DATA soldier count, and the selected base's remaining garrison.
- **Open:** source-level C++ member names; exact runtime cadence in wall-clock time; the actual runtime/default provenance of `Game +0xA6B0` (its consumer formula is now confirmed in section 9).

Do not rename these fields in code or translate their update counts into seconds.

## 1. `Game +0xA61C` — gauge-drag routing latch

`touchMove()` checks the current point against `touchGaugeRect()`. On the accepted gauge hit path (after the `+0xA682` and `+0xA683` gesture-block checks), native code performs this sequence:

1. Store `-1` in signed `Game +0xA6AC`.
2. Store byte `1` in `Game +0xA61C`.
3. Call `touchGauge(currentPoint)`.

ARMv7: `touchGaugeRect` hit test at `0x20984–0x209A4`, writes at `0x209A8–0x209B8`, call at `0x209DC`. ARMv6: hit test at `0x216E4–0x21704`, writes at `0x21708–0x2171C`, call at `0x2173C`.

The later map-scroll branch requires `Game +0xA6AC < 0`, `Game +0xA61C == 0`, and `Game +0xA682 == 0`. Therefore, when the moving touch has entered the gauge, `+0xA61C` prevents that same movement from being reinterpreted as a map pan.

`touchEnd()` also reads `+0xA61C` when `+0xA6AC` is negative. If `+0xA61C == 0`, it follows the ordinary tap-end path. Otherwise it resets `+0xA6AC` to `-1` and writes the saved raw `Game +0xA681` byte into `+0xA61C`. This is a raw state transfer; the higher-level name of `+0xA681` is deliberately not inferred here.

Paired addresses: ARMv7 reads `+0xA6AC` at `0x30914`, reads `+0xA61C` at `0x30924`, resets `+0xA6AC` at `0x30940`, and writes the saved byte to `+0xA61C` at `0x30950`. ARMv6 equivalents are `0x318FC`, `0x3190C`, `0x31928`, and `0x31938`.

## 2. `Game +0xA6AC` — signed longTapGauge repeat counter

`Scene::Game::updateGamePlay()` advances this signed counter as part of the selected-gauge repeat path:

- If `+0xA6C8 != 0`, a negative `+0xA6AC` is first clamped to zero.
- If `+0xA6C8 == 0` and `+0xA6AC < 0`, the counter path is skipped and the neighboring `Game +0xA6CC` field is reset to zero.
- Otherwise the counter is incremented by one and stored back.
- `longTapGauge()` is called only when the **post-increment** value is even (the low bit is clear).
- After the callback, when `+0xA6C8 == 0`, a still-negative counter again exits the repeat path.

Thus this is an update-pass counter/sentinel, not a millisecond or second duration. For a counter starting at zero, the callback's parity gate first permits a call when the counter reaches two, then on every second subsequent eligible `updateGamePlay()` invocation, subject to the other state gates. `updateGamePlay()` calls are not proven to have a fixed wall-clock frequency.

`touchMove()` resets the counter to `-1` on an accepted gauge hit. `touchEnd()` also resets it to `-1` on the gauge/non-ordinary-tap route. The `+0xA6C8` latch controls whether that negative sentinel is rebased to zero on the next update pass.

Paired addresses: ARMv7 update sequence `0x30BFC–0x30C74` (counter clamp `0x30C20–0x30C24`, increment/store `0x30C40–0x30C4C`, parity-gated `longTapGauge()` call `0x30C58`). ARMv6 equivalents are `0x31C34–0x31CA4` (clamp `0x31C50–0x31C54`, increment/store `0x31C70–0x31C7C`, call `0x31C88`).

## 3. `Game +0xA6C8` — gauge repeat rebase latch

`touchGauge()` recomputes a candidate selected troop amount and stores a boolean in `+0xA6C8`. The comparison is specifically against `dispatchPool - 1`, held in the local register `r3` in both slices:

- When the selected base owner is the active state, the candidate amount is clamped to `dispatchPool - 1`.
- When the selected base is not owned by the active state, the candidate amount is clamped to `dispatchPool`.
- **In both branches**, the flag comparison is against `dispatchPool - 1`, not against a freshly chosen branch-specific clamp value.
- `+0xA6C8` is set to `1` only when the final nonnegative selected amount equals that `dispatchPool - 1` value; otherwise it is set to `0`.

This distinction matters for a non-active-owned selected base: its legal amount can reach the full dispatch pool while the latch comparison still tests the one-less threshold. Do not simplify this field to a generic “gauge is at maximum” flag.

`touchEnd()` clears `+0xA6C8` in the branch where its initial read of `Game +0xA681` is zero. If that `+0xA681` byte is nonzero, it clears `+0xA681` and exits through a separate branch without executing the `+0xA6C8` clear. This is **not** a copy from `+0xA681` into `+0xA6C8`.

`updateGamePlay()` uses a nonzero `+0xA6C8` to rebase a negative `+0xA6AC` counter to zero. A zero latch leaves a negative counter as the inactive sentinel and bypasses the repeat callback.

Paired addresses: ARMv7 compare/byte store in `touchGauge()` at `0x207F4–0x20804`; `touchEnd()` reads `+0xA681` at `0x308E4`, clears it on the nonzero branch at `0x308F4`, and writes zero to `+0xA6C8` on the zero branch at `0x30908`. ARMv6 equivalents are `touchGauge()` `0x21534–0x2154C`; `touchEnd()` reads `+0xA681` at `0x318CC`, clears it on the nonzero branch at `0x318DC`, and writes zero to `+0xA6C8` on the zero branch at `0x318F0`.

## 4. What `longTapGauge()` actually changes

`longTapGauge()` is not a visual-only animation callback. It first requires `Game +0xA698 != 0`, then resolves the selected base `Game +0xA620`, active state `Game +0xA7E8`, its BASE_DATA dispatch pool (`+0x8C`), pending amount (`+0xA0`), and provisional army index `Game +0xABB8`.

It computes a repeat increment using the dispatch pool and the separate Game multiplier at `+0xA6B0`, adds/clamps that amount into the selected base's pending-send value, mirrors the pending amount into the provisional `ARMY_DATA +0x08`, and adjusts the selected base's remaining `BASE_DATA +0x08` garrison. It preserves the native active-owner `dispatchPool - 1` restriction and the non-active-owner cap branch. The semantic name of `+0xA6B0` is outside this note and remains open.

Function ranges: ARMv7 `longTapGauge()` `0x11778–0x118C4`; ARMv6 `0x12184–0x122D4`. In both slices the callback is only reached through the even post-increment counter gate described above.

## 5. Reset and initialization evidence

ARMv7 explicitly writes zero to `+0xA61C` and `+0xA6C8` in three lifecycle blocks:

| Lifecycle block | `+0xA61C` zero | `+0xA6C8` zero |
|---|---:|---:|
| Game constructor | `0x3397C` | `0x33984` |
| `retryGameStart()` reset after `GameStart(false)` | `0x381C0` | `0x381C8` |
| GameOver restart path after `GameStart(false)` | `0x38770` | `0x38778` |

No direct `+0xA6AC` scalar initialization is present in those ARMv7 reset blocks; its observed runtime sentinel writes are the touch-move/touch-end `-1` stores and the update-pass negative-to-zero clamp. This does not exclude a constructor-wide range fill or an indirect alias outside the inspected reset blocks. The corresponding ARMv6 functional readers/writers match, but its constructor/retry reset writes have not yet been exhaustively mapped to the same direct field stores; that reset detail remains open.

## 6. Paired-slice address map

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `touchGauge()` | `0x2070C` | `0x21450` |
| `touchMove()` | `0x20878` | `0x215D8` |
| `touchEnd()` | `0x30564` | `0x3154C` |
| Gauge hit sets `+0xA6AC=-1`, `+0xA61C=1` | `0x209A8–0x209B8` | `0x21708–0x2171C` |
| Gauge amount writes `+0xA6C8` | `0x207F4–0x20804` | `0x21534–0x2154C` |
| Gauge-scroll latch check | `0x20AAC–0x20AD4` | `0x2180C–0x21834` |
| Touch-end latch and repeat-counter routing | `0x308E0–0x30950` | `0x318C4–0x31938` |
| `updateGamePlay()` | `0x30B2C` | `0x31B5C` |
| Repeat counter/rebase/parity path | `0x30BFC–0x30C74` | `0x31C34–0x31CA4` |
| `longTapGauge()` | `0x11778–0x118C4` | `0x12184–0x122D4` |

Original universal executable: `Hills and Rivers Remain` archive / Mach-O SHA evidence remains recorded in `docs/SOURCE_MATERIALS.md`. This note records static instruction evidence only; it is not a live-device capture.

## 7. Closed follow-up — `Game +0xA6CC` phase and `Game +0xA6D0` direction

These two fields are one gauge-animation phase oscillator. Full paired-slice behavior, rendering consumers and reset addresses are documented in section 8. `+0xA6CC` remains in the inclusive range 0..4; `+0xA6D0` is constrained by a native assertion to `+1` or `-1`. The update cadence is gated by `(Game +0xA690 & 3) == 0`.

The `Game +0xA6B0` consumer formula and the paired ARM reads are now closed in section 9. Its raw value provenance remains open: no direct writer/default seed was found in the retained executable's constructor, scene initialization, GameStart/retry, or suspend serialization paths. Preserve the value as unknown; do not silently initialize it to zero.

**Next bounded field group:** `Game +0xA681`, `+0xA682`, and `+0xA683`, the byte flags read by touchBegin/touchMove/touchEnd and used around the gauge-drag branch. Classify their exact predicates, setters, reset paths and combined state transitions in both ARM slices; do not infer names from the branch alone.

## 8. Gauge animation oscillator — `Game +0xA6CC` and `Game +0xA6D0`

**Status: Confirmed in both ARMv6 and ARMv7.** The two words are a paired visual phase state used by the gauge animation and the Sally active-state character-count drawing. They do not alter army movement, soldier allocation, or the longTapGauge repeat threshold.

### 8.1 State and transition

- `Game +0xA6CC` is the current integer phase, constrained by the update logic to 0..4.
- `Game +0xA6D0` is the signed direction selector. The native assertion accepts exactly `+1` or `-1`.
- The oscillator advances only when `(Game +0xA690 & 3) == 0`; on other `updateGamePlay()` calls, both words are left unchanged.

When `+0xA6D0 == +1`, the code increments `+0xA6CC`. If the result exceeds 4, it clamps the stored phase to 4 and changes direction to -1. When `+0xA6D0 == -1`, it decrements the phase. If the result is below zero, it resets the phase to the low two bits read from `+0xA690` (which are zero at this gated point) and changes direction to +1.

The resulting steady cycle at eligible oscillator ticks is `0 → 1 → 2 → 3 → 4 → 4 → 3 → 2 → 1 → 0 → 0 → ...`. The repeated 4 and 0 values are real consequences of the clamp/underflow-and-reset branches; do not simplify this into a five-step wraparound or a four-state modulo counter.

An earlier branch in the same updateGamePlay tail can independently set `+0xA6CC = 0`: when the `+0xA6C8` repeat latch is clear and `+0xA6AC` remains negative, the gauge repeat path is bypassed and the phase is zeroed. This does not itself change `+0xA6D0`.

### 8.2 Rendering consumers

`drawGaugeFrame(float,float,float,float) const` reads `+0xA6CC`, forms `32*phase - 2*phase` (= `30*phase`), converts that integer to float, and passes it as the source coordinate to `Texture::uv()` for the gauge-frame texture at Game `+0x5448`. Thus the phase selects successive 30-unit strips in the gauge-frame texture.

`drawCharacterCount() const` also reads `+0xA6CC` while Sally mode is active. It draws the selected base's pending-send number through `NumberTexture::draw()` and incorporates `phase/10 * 6` into the floating draw-scale argument. This is a second presentation consumer of the same phase, not another independent counter.

Paired reader addresses:

| Consumer | ARMv7 | ARMv6 |
|---|---:|---:|
| `drawGaugeFrame()` reads `+0xA6CC` | `0x16D6C–0x16D90` | literal-backed load `0x178E8–0x178FC` (pool word at `0x1796C`) |
| `drawCharacterCount()` reads `+0xA6CC` | `0x26F04–0x26F24` | literal-backed load `0x27D90–0x27DA4` (pool word at `0x27E10`) |

`drawGaugeFrame()` symbol entries are ARMv7 `0x16D5C` and ARMv6 `0x178D8`. `drawCharacterCount()` entries are ARMv7 `0x26DF0` and ARMv6 `0x27C80`.

### 8.3 Update and direction addresses

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `updateGamePlay()` entry | `0x30B2C` | `0x31B5C` |
| Read/assert `+0xA6D0 ∈ {+1,-1}` | `0x30C78–0x30CA8` | `0x31CA8–0x31CDC` |
| `+0xA690 & 3` cadence gate | `0x30CAC–0x30CB8` | `0x31CDC–0x31CE8` |
| Up-count, clamp at 4, direction→-1 | `0x30CC4–0x30CE4` | `0x31CF4–0x31D14` |
| Down-count, underflow reset, direction→+1 | `0x30CEC–0x30D10` | `0x31D1C–0x31D40` |
| Prior negative-repeat branch zeros `+0xA6CC` | `0x30D14–0x30D1C` | `0x31D44–0x31D4C` |

The `+0xA6D0` read and write are in the same oscillator routine. ARMv6 addresses use literal-pool offsets: `0x31EF8` resolves to `+0xA6D0`; `0x31F10` resolves to `+0xA6CC`. ARMv7 materializes the offsets directly with `movw`.

### 8.4 Constructor, retry and GameOver reset

Both slices initialize the oscillator to phase zero and positive direction in the Game constructor and again in `retryGameStart()`:

| Reset | ARMv7 | ARMv6 | Stored values |
|---|---:|---:|---|
| Game constructor | `0x33968–0x339A4` | `0x34A50–0x34A90` | `+0xA6CC=0`, `+0xA6D0=1` |
| `retryGameStart()` | `0x381A4–0x381E0` | `0x39324–0x39358` | `+0xA6CC=0`, `+0xA6D0=1` |

The GameOver restart route delegates to `retryGameStart()` in both slices, so it inherits the same reset rather than introducing a third independent field writer. No other direct writer to `+0xA6D0` was found in the retained Game code. The exact offsets are assigned by the address-building instructions in the reset blocks; do not confuse adjacent `+0xA61C/+0xA6C8` byte stores with the separate 32-bit `+0xA6CC/+0xA6D0` words.

### 8.5 Timing boundary

`Game::update()` increments `Game +0xA690` once per Game update callback; the documented update chain is render callback → Manager update → Scene::Game update. The oscillator itself advances only when the low two bits of that counter equal zero while process-9 `updateGamePlay()` reaches this code. This proves an update-pass cadence gate, not a wall-clock duration or a guaranteed number of milliseconds per visual phase. Do not convert the phase cycle into seconds.


## 9. `Game +0xA6B0` — repeat multiplier consumed by `longTapGauge()`

**Status: consumer formula confirmed in ARMv6 and ARMv7. Raw value provenance remains Open.** This is a 32-bit Game field read twice by `longTapGauge()`. No direct store to this offset was found in either retained architecture slice.

### 9.1 Native calculation

Let:

- `M` = raw 32-bit value read from `Game +0xA6B0`;
- `D` = selected BASE_DATA row's active-state dispatch pool at `+0x8C + 4*activeState`;
- `P` = that row's current pending-send value at `+0xA0 + 4*activeState`;
- `S` = that row's current active-state soldier count at `+0x08 + 4*activeState`.

The native code first derives `q = trunc_s32(D / 5)` using the signed multiply-high sequence with magic constant `0x66666667`. It then forms the low 32 bits of the repeat increment and pending candidate:

```text
q = trunc_s32(D / 5)
delta = low32(M * q)
candidate = low32(P + delta)
```

The dispatch pool is compared against `candidate` using a signed ARM `BGT` condition. When `D > candidate`, the candidate is kept. Otherwise the native owner rule applies:

```text
if D > candidate:
    newPending = candidate
else if BASE_DATA.ownerStateIndex == activeState:
    newPending = D - 1
else:
    newPending = D
```

The chosen `newPending` is written back to BASE_DATA pending-send `+0xA0` and copied to the provisional Sally row `ARMY_DATA[Game+0xABB8] +0x08`.

The same `delta` is then subtracted from the selected base's soldier slot:

```text
newSoldiers = low32(S - delta)
```

The native floor depends on ownership:

- when `BASE_DATA.ownerStateIndex == activeState`, values `<= 0` are replaced by `1`;
- otherwise, negative values are replaced by `0`.

This means `+0xA6B0` is an arithmetic multiplier for the repeated troop-gauge adjustment, not the gauge-animation phase or the repeat timer. The pending-send clamp and remaining-garrison floor are separate native branches and must not be collapsed into one generic cap.

### 9.2 Paired instruction evidence

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `longTapGauge()` entry | `0x11778` | `0x12184` |
| First read of `Game +0xA6B0` | `0x117B8` offset materialization; `0x117DC` load | literal-pool word `0x122E8`, load `0x121E8` |
| `q = trunc_s32(D/5)` | `0x117D0–0x117D8` | `0x121DC–0x121E4` |
| `delta` and `candidate` low-word MLA | `0x117E0` | `0x121EC` |
| Candidate compare and owner-specific pending clamp | `0x117E4–0x11804` | `0x121F0–0x12210` |
| Copy pending amount into `ARMY_DATA +0x08` | `0x11840–0x11850` | `0x1224C–0x1225C` |
| Second read of `Game +0xA6B0` | `0x1184C–0x1185C` | literal-pool word `0x122E8`, load `0x12258–0x12264` |
| Subtract `delta` from base soldiers | `0x1186C–0x11874` (`MLS`) | `0x12274–0x12284` (`MUL` + `RSB`) |
| Active-owner minimum-one floor | `0x11878–0x1189C` | `0x12288–0x122AC` |
| Non-active-owner minimum-zero floor | `0x118A0–0x118B8` | `0x122B0–0x122C8` |

The divisor constant is `0x66666667` in both slices (ARMv7 literal `0x118C8`, ARMv6 literal `0x122E0`). ARMv7 uses `MLS` for the garrison subtraction; ARMv6 uses the equivalent `MUL` then reverse-subtract sequence. Both compute the same low-word product/subtraction.

### 9.3 Writer, initialization and persistence audit

- ARMv7's only direct `Game +0xA6B0` references in the supplied executable are the two loads in `longTapGauge()` (`0x117B8/0x117DC` and `0x1184C/0x1185C`).
- ARMv6 uses one literal-pool word `0x122E8 = 0x0000A6B0`, referenced by the two loads in `longTapGauge()` (`0x121E8` and `0x12264`). No other `0xA6B0` literal or direct member reference was found in that slice.
- The Game constructors write the neighboring gauge state (`+0xA61C`, `+0xA6C8`, `+0xA6CC`, `+0xA6D0`) but do not write `+0xA6B0`. Their two nearby `std::fill` ranges target Game `+0xA854..+0xA87C` and `+0xA830..+0xA844`; neither contains `+0xA6B0`.
- `GameStart(false)`, `retryGameStart()`, and `GameSceneInit()` contain no direct `+0xA6B0` store in either slice. Retry/GameOver reset the other touch/gauge members without resetting this multiplier.
- `suspendSave()` copies BASE_DATA and ARMY_DATA arrays and appends an explicit list of Game scalar/array values to the save vector; no `+0xA6B0` read or serialized word is present. `suspendLoad()` has no corresponding restore. The exact Game save list is separate from the 40-word STATE_DATA record described in `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`.

**Conclusion:** the native consumer and arithmetic role are confirmed, but the actual runtime value, its intended valid range, and any source outside the retained executable's direct Game code remain unknown. Do not substitute zero, one, or a guessed difficulty multiplier in the portable runtime. Keep it as a required/unknown raw Game input until its provenance is established.


## 10. Native map-cell and directional-arrow hit regions

**Status: Confirmed for ARMv7; SDL3 pointer routing connected.** The previous SDL map selector used an arbitrary 18-output-pixel radius around each base center. That did not match the native hit geometry and could select a base when the pointer was outside its BASE_DATA cell.

### 10.1 BASE_DATA::contain

`BASE_DATA::contain(const CGPoint&)` at ARMv7 `0x6B45C` first rejects a row whose type byte at `+0x00` is `-1`. It then builds a CoreGraphics rectangle from the raw position words `+0x84/+0x88`, with width and height both `128.0f`, and passes that rectangle and the transformed touch point to `CGRectContainsPoint`.

The SDL adapter now performs the same test in map-local coordinates. It inverts the renderer's `toScreen()` map projection, then scans the 100 BASE_DATA rows in index order and selects the first occupied row whose `[+0x84,+0x88,128,128]` rectangle contains the point. No nearest-center fallback remains in ordinary selection or Teleporter destination selection.

### 10.2 Four directional arrow regions

`Game::isTapUpArrow`, `Game::isTapDownArrow`, `Game::isTapLeftArrow` and `Game::isTapRightArrow` are ARMv7 entries `0x20550`, `0x204C0`, `0x20434` and `0x203A4`. Their callers in `singleTapEnd()` test the four arrows before the ordinary destination-base path, in Up, Down, Left, Right order. The corresponding direction arguments are native slots 0, 1, 2 and 3.

The four 64×64 tap rectangles are built from the selected BASE_DATA `+0x84/+0x88` origin using these offsets:

| Tap region | X offset | Y offset | Extent | Direction slot |
|---|---:|---:|---:|---:|
| Up | +32 | -64 | 64×64 | 0 |
| Down | +32 | +80 | 64×64 | 1 |
| Left | -32 | +32 | 64×64 | 2 |
| Right | +88 | +32 | 64×64 | 3 |

The SDL adapter now checks these four regions before `BASE_DATA::contain`, resolves the tapped direction against the same four native neighbor slots, and commits the existing Sally send directly through that direction. Four visible direction arrows are drawn around the selected source; unavailable neighbor slots are rendered muted. Keyboard Up/Down remains the troop-count adjustment path.

### 10.3 Current integration boundary

`Game::toWorldPoint()` at ARMv7 `0x13980` is the native coordinate-conversion entry. The SDL viewer uses the inverse of its own `toScreen()` transform so rendering and hit testing share one coordinate space. `isSelectDestBase()` remains a higher-level gate around the destination matrix/chain selection path; the portable implementation combines native BASE_DATA containment with the already-confirmed GetChain-equivalent `findChainDirection()` lookup rather than pretending the SDL projection is a byte-for-byte replacement for the native Scene::Matrix conversion.

Regression coverage is in `tests/cpp/test_native_base_hit_test.cpp`, built as `test_native_base_hit_test` by CMake and the Windows x86/x64 workflow. The test exercises the 128×128 base rectangle, the four arrow hit regions, empty rows and non-finite pointer coordinates.
