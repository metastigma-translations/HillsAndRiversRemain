# Game touch-gauge routing and repeat state

Last updated: 2026-12-11

## Scope and evidence status

This note isolates the three previously undocumented Game-relative fields `+0xA61C`, `+0xA6AC`, and `+0xA6C8`. ARMv6 and ARMv7 control flow for the gauge hit path, touch-end routing, and per-update repeat logic was compared directly in the supplied universal Mach-O.

- **Confirmed:** the field interactions and repeat-counter branch behavior described below, in both ARM slices.
- **Confirmed:** `longTapGauge()` changes the selected Sally gauge's pending troops, the matching temporary ARMY_DATA soldier count, and the selected base's remaining garrison.
- **Open:** source-level C++ member names; complete ARMv6 constructor/retry reset-range mapping; exact runtime cadence in wall-clock time; the independent meaning of the neighboring `Game +0xA6B0` multiplier.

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

## 7. Next adjacent open fields

The same `updateGamePlay()` region continues into `Game +0xA6CC` and `Game +0xA6D0` after the repeat-counter gate. Their increment, clamp, sentinel, and process interactions are a separate bounded follow-up. Also open: complete ARMv6 reset-store mapping for `+0xA61C/+0xA6C8`, and the semantic name/value source of `+0xA6B0`.
