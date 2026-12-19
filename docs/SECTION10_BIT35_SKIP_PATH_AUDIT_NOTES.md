# map.dat section10 — group2/bit35 and user-skip caller audit

Date: 2026-12-19

## Scope and source identity

This checkpoint closes the static archive/callsite audit following the section10 event1 command trace:
1. Search the original DAT archive for additional EventFlag(group2, bit35) writers/clearers.
2. Identify the paired ARMv6/ARMv7 native call path that consumes a configured Script skip destination.

Original inputs:
- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- `map.dat` SHA-256: `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`.

## 1. Original archive EventFlag(group2, bit35) census

An independent bounded parser scanned each section whose prefix/cursor/event records consumed exactly to section end:

| DAT | Pack sections | Valid sections scanned | Mode-3 sections not decoded |
|---|---:|---:|---|
| `freemap.dat` | 40 | 40 | none |
| `map.dat` | 13 | 9 | 6, 7, 8 (control `0x07`), 9 (control `0x0B`) |
| `tgs2009_map.dat` | 13 | 9 | 6, 7, 8 (control `0x07`), 9 (control `0x0B`) |
| `trial_map.dat` | 12 | 8 | 6, 7, 8 (control `0x07`), 9 (control `0x0B`) |
| **Total** | **78** | **66** | **12** |

The valid sections contained **548 events and 12,955 nested commands**. For each nested record, only the signed wire-length byte was stripped; native marker+payload bytes were preserved. Group and bit operands were decoded as signed big-endian integers.

### Confirmed writer

There is one unique writer record, repeated byte-for-byte in section10 of three DAT variants:

| DAT | Section / event / command | Section-relative wire offset | Wire bytes | Native bytes | Operation |
|---|---|---:|---|---|---:|
| `map.dat` | 10 / event1 / command143 | `0x2EDD` | `04 04 02 00 23 01` | `04 02 00 23 01` | 1 (set) |
| `tgs2009_map.dat` | 10 / event1 / command143 | `0x2EDD` | same | same | 1 (set) |
| `trial_map.dat` | 10 / event1 / command143 | `0x2EDD` | same | same | 1 (set) |

No parsed group2/bit35 operation0 (clear) or operation2 writer was found. The three rows are duplicate assets, not three distinct program locations.

### Confirmed readers

Only two unique category-1 checks were found; each is repeated unchanged in the same three DAT variants:

| DAT | Section / event / command | Section-relative wire offset | Wire bytes | Native bytes | Target | Expected |
|---|---|---:|---|---|---:|---|
| `map.dat` | 10 / event0 / command6 | `0x2B84` | `25 06 01 00 08 00 23 02` | `25 01 00 08 00 23 02` | 8 | clear |
| `map.dat` | 10 / event1 / command4 | `0x2BF3` | `25 06 01 00 06 00 23 02` | `25 01 00 06 00 23 02` | 6 | clear |

Thus the parseable archive has no separate section10-external group2/bit35 writer or reader. Event1 command143 is the only parsed writer; event0 command6 and event1 command4 are the only parsed checks.

**Coverage boundary:** native mode-3 sections6–9 do not reach the post-prefix/cursor event directory. Those twelve sections are excluded from the census; diagnostic reconstructed directories are not native execution evidence. This note does not claim that they contain no additional writer or reader.

## 2. Paired ARMv6/ARMv7 user-skip path

### Skip-target configuration is not the skip itself

Opcode35 dispatches through `Script::skipGotoScript(const std::string&)`:
- ARMv7 function `0x6E198`; callsite from `Script::ScriptFunc()`: `0x73B40`.
- ARMv6 function `0x6F994`; callsite from `Script::ScriptFunc()`: `0x75384`.

This configures the destination in `Script+0x11C`; it does not consume that destination or perform the jump.

### Button eligibility and touch request

`Game::addEventText()` asks `Script::isSkipable()` and stores its result at `Game+0xD80`, which aliases embedded `EventText+0x1B4`:
- ARMv7: `Game::addEventText` `0x146C4`; `isSkipable` call `0x14728`; byte store `0x14740`.
- ARMv6: `Game::addEventText` `0x15164`; `isSkipable` call `0x151C8`; byte store `0x151E0`.

`EventText::touchBegin()` checks this enabled byte and button bounds before calling `Control::Button::down()`: ARMv7 `0x84B3C`, ARMv6 `0x86448`.

On touch end, the skip button must still be down and the release coordinate must be inside its range. Only then does `EventText::touchEnd()` call `EventText::skipEnd()`:
- ARMv7: `touchEnd` `0x84C04`, `skipEnd` call `0x84D08`.
- ARMv6: `touchEnd` `0x86510`, `skipEnd` call `0x86614`.

`EventText::skipEnd()` calls `Manager::changeMultiTapEnable(true)`, writes `1` to `EventText+0x17`, and writes `0` to `EventText+0x1B4` (disabling the button). Function addresses: ARMv7 `0x82620`; ARMv6 `0x83EF0`.

### The latch is the Game field consumed by updateDialog

The embedded `EventText` begins at `Game+0xBCC` (`Game+0xBC0` plus 12). Therefore:

`EventText+0x17 == Game+0xBCC+0x17 == Game+0xBE3`.

`Game::updateDialog()` updates the embedded EventText, then reads `Game+0xBE3`. If nonzero it calls `Game::skip()`:
- ARMv7: EventText update `0x178C0`; latch read `0x178C8`; `Game::skip` call `0x178D8`.
- ARMv6: EventText update `0x18490`; latch read `0x18498`; `Game::skip` call `0x184A8`.

This establishes the dataflow from the EventText touch-release latch to the Game update loop.

### Game::skip and Script::skip

`Game::skip()` checks `Game+0xA87C`. When the current dialog mode equals 7, it calls `EventText::skip()` and resets that mode field to zero. It then calls `Script::skip()` unconditionally:
- ARMv7: `Game::skip` starts `0x14630`; `EventText::skip` call `0x14654`; `Script::skip` call `0x14664`.
- ARMv6: `Game::skip` starts `0x150CC`; `EventText::skip` call `0x150F0`; `Script::skip` call `0x15100`.

`Script::skip()` is guarded by `Script+0x11C`:
- If the value is `-1`, it returns without changing the execution cursor.
- Otherwise it copies the configured destination to `Script+0x10C`, clears `Script+0x110` and `Script+0x11C` to `-1`, updates the associated Game cursor words, then calls `Script::ScriptInit()`.

Paired addresses: ARMv7 `0x6DA6C`; ARMv6 `0x6F268`. A configured destination and the separate EventText user-input latch are both required.

## 3. Direct and indirect caller census

The paired call-site catalogue and native disassembly agree:

| Target function | ARMv6 direct caller / call PC | ARMv7 direct caller / call PC |
|---|---|---|
| `Script::skip()` | `Scene::Game::skip` / `0x15100` | `Scene::Game::skip` / `0x14664` |
| `Scene::Game::skip()` | `Scene::Game::updateDialog` / `0x184A8` | `Scene::Game::updateDialog` / `0x178D8` |
| `Scene::EventText::skip()` | `Scene::Game::skip` / `0x150F0` | `Scene::Game::skip` / `0x14654` |
| `Scene::EventText::skipEnd()` | `Scene::EventText::touchEnd` / `0x86614` | `Scene::EventText::touchEnd` / `0x84D08` |

No other direct callers of these four targets occur in either slice's direct-call census. The indirect-call inventory contains no indirect-call sites originating in these functions.

Do not confuse `Script::skipGotoScript()` (opcode35 target configuration) with `Script::skip()` (the guarded jump consumer). The former's only direct caller is `Script::ScriptFunc()`; the latter's only direct caller is `Scene::Game::skip()`.

## 4. Consequences and open evidence

**Confirmed static consequences**
- Section10 event0 and event1 both test group2/bit35 for clear.
- Section10 event1 command143 sets group2/bit35.
- Group2 words are persisted by `SaveData::Skip` through the `direct_flag.dat` preference path and restored during `Script::LoadMapEvent`; this proves the persistence mechanism, not the current value on a device.
- Opcode35 configures a skip destination. The actual consumer is reached by the EventText touch-request → Game::updateDialog → Game::skip → Script::skip chain above.

**Open**
- Current on-device `direct_flag.dat` contents and live group2/bit35 value.
- Whether a player actually presses/releases the skip button in a live session.
- The stock Story path through section9 and a live transition into section10.
- Additional group2/bit35 records in the twelve native mode-3 sections excluded above.
- Runtime EventText visibility, presentation timing and localized text resources.

## 5. Next bounded native task

Continue the selected section7 diagnostic/counterfactual trace in `docs/RESEARCH_STATUS.md`: decode map.dat section7 event0/type0 (6 commands) and event1/type1 (64 commands) to confirmed paired ARMv6/ARMv7 handlers. Preserve exact wire/native records and offsets. Keep every result labelled Diagnostic / counterfactual: section7's stock mode-3 loop remains stalled at control `0x07`; do not claim native reservation or execution.
