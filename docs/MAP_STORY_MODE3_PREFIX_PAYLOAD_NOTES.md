# Story mode-3 recovery — name prefix, cursor table, and map-scroll command

Date: 2026-12-15

> **Correction to the previous checkpoint:** the earlier interpretation of section 9 group 150 entry 2 as an opaque prefix payload was wrong. The native mode-3 loop had already lost alignment by that point. With the correct control-count prefix, offset 0x2723 is inside event 1's 91st nested command, not a prefix record. The earlier note is superseded by this one.

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- map.dat SHA-256: `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`.
- trial_map.dat SHA-256: `4a525f3b33e4b13f96411016e296b9fa6f31c619dfded0069dd3219c4c8be37c`.
- tgs2009_map.dat SHA-256: `aff37299e0fa4bf6711b60a5853d0853b6f659a3532f9315bc77a3cba09630ca`.

## 1. Mode-3 prefix is a CP932 name table

The unsigned control byte at `dataEnd = 0x59B + 4 × width × height` is the exact number of length-prefixed name entries. Each entry is one unsigned length byte followed by that many CP932-compatible bytes. The first entry is empty; the remaining entries decode as Japanese speaker/character names.

| map.dat section (1-based) | Control / entry count | Decoded entries in order | Cursor-table start |
|---:|---:|---|---:|
| 6 | 7 | empty; ユリウス士官; アラン; クロード将軍; ヴィオラ; ディーン; サンディア参謀 | 0xCC3 |
| 7 | 7 | empty; アラン; ディーン; クロード将軍; サンディア参謀; ヴィオラ; フロスト兵 | 0xCC1 |
| 8 | 7 | empty; ヴィオラ; フロスト兵; アラン; ダモン; サキ; 報告兵 | 0x13DB |
| 9 | 11 | empty; ディーン; ヴィオラ; フロスト部隊長; アラン; ？？？; ゼルギウス; ユリウス兵; フロスト兵; サキ; ダモン | 0x1409 |

The same name entries and cursor-table starts occur in the corresponding sections of map.dat, trial_map.dat and tgs2009_map.dat.

## 2. Counterfactual bounded parse validates the intended boundary

The native mode-3 branch remains defective: its progress variable is reset to 2 and then becomes 3 on every three-entry pass. It never reaches control 7 or 11, even though its byte cursor continues advancing. Thus the original executable does not reach the following table for these sections.

As a format-validation experiment, consuming exactly the control byte's number of prefix entries (7 or 11) produces the following deterministic layout in all three packs:

| Section | Prefix count | 256-delta table start | Event-count offset | Event count | Parsed end | Section size |
|---:|---:|---:|---:|---:|---:|---:|
| 6 | 7 | 0xCC3 | 0x1AE5 | 10 | 0x249D | 0x249D |
| 7 | 7 | 0xCC1 | 0x1E9F | 7 | 0x2620 | 0x2620 |
| 8 | 7 | 0x13DB | 0x209F | 9 | 0x2A3F | 0x2A3F |
| 9 | 11 | 0x1409 | 0x2505 | 11 | 0x2ED6 | 0x2ED6 |

From each table start, all 256 signed-BE16 cursor deltas remain in bounds. The resulting event-count byte, all 30-byte descriptors, signed nested-command counts, and every nested command record parse exactly to section end with zero trailing bytes. This independent exact-end validation across four sections and three pack variants strongly confirms that the control byte is the name-entry count and that the table begins immediately after those names. It is a diagnostic reconstruction of the intended data layout, not a claim that the native mode-3 loop successfully performs it.

## 3. Section 9's two changed bytes are a map-scroll target

After the corrected cursor trace, section 9's event directory begins at 0x2505 with 11 events. The second descriptor (zero-based event index 1) starts at 0x2553, has descriptor type byte +1 = 1, and contains 101 nested commands.

Its nested command ordinal 90 (zero-based) begins at section-relative offset 0x2731:

| Pack | Raw command | Opcode | Payload |
|---|---|---:|---|
| map.dat | `18 06 FF 08 06 08 00 01` | 24 | `FF 08 06 08 00 01` |
| trial_map.dat | `18 06 FF 19 13 08 00 01` | 24 | `FF 19 13 08 00 01` |
| tgs2009_map.dat | `18 06 FF 19 13 08 00 01` | 24 | `FF 19 13 08 00 01` |

The existing ARMv6/ARMv7 opcode-24 audit in `docs/MAP_EVENT_NOTES.md` establishes:
- command byte +1 is a signed target selector;
- selector -1 chooses explicit map-grid coordinates from bytes +2 and +3;
- those bytes are X then Y;
- the handler scans the 100 BASE_DATA records for a matching 10×10 matrix coordinate and uses that record's world point (+0x84/+0x88) as the scroll destination. This matrix is distinct from the map section's 21×21/30×30 tile dimensions.

Therefore the two changed bytes at section-relative offsets 0x2734 and 0x2735 are not arbitrary payload changes:
- map.dat target BASE_DATA matrix: **(8, 6)**, which resolves to base slot 68 and world point (1520, 1024);
- trial_map.dat / tgs2009_map.dat target pair: **(25, 19)**, which is outside the 10×10 BASE_DATA matrix and therefore takes the handler's zero-world-point fallback (0,0).

The remaining payload bytes `08 00 01` are not read by the confirmed opcode-24 handler path. Do not assign semantics to them.

The previous "group 150 / entry 2" framing was an artefact of letting the broken native mode-3 loop consume event bytes as though they were more prefix records. Correct framing identifies this command as event index 1, nested command 90.

## 4. Next bounded question

Resolve the matching BASE_DATA record(s) for matrix coordinates (8,6) and (25,19), then trace the selected record's map-position values into `worldToViewPos` and the Game map-scroll destination. Keep the three-pack comparison separate from runtime file-selection claims: the executable has no exact filename literals for trial_map.dat or tgs2009_map.dat, so those remain comparison fixtures, not proven runtime inputs.


## 5. Resolved BASE_DATA target and invalid-coordinate fallback

The BASE_DATA matrix is 10×10: `indexToMatrix(i)` stores `i%10` at +0x7C and `i/10` at +0x80, while world positions are `160*x+240` and `144*y+160`. Thus map.dat's (8,6) is slot 68 and world point (1520,1024). Trial/tgs (25,19) cannot match any row. The explicit branch scans all 100 rows (stride 0xB4); after no match it loads literal 0.0 into both world-coordinate registers and still calls `worldToViewPos`. Full V6/V7 PCs and the other explicit targets in sections 6–9: `docs/MAP_SCROLLSCRIPT_BASE_TARGET_RESOLUTION.md`.


## 6. Section-9 event index 1 is deferred through RunStartScript, not Game::EventCheck

The corrected parse identifies the opcode-24 map-scroll command at section-relative 0x2731 as nested command 90 (zero-based) of event index 1 (zero-based). The 30-byte descriptor begins at 0x2553; its signed event-type byte at +1 is **1**, and its appearance byte at +6 is **0**.

**Confirmed scheduling path:**

1. During `Script::LoadMapEvent`, `EventDataInit(1)` reads descriptor byte +1. For value 1 it calls `IsEventAppear(1)`; descriptor +6 = 0 takes the immediate-success appearance branch. It stores event index 1 in the single deferred slot `Script +0x118` (ARMv7 store 0x73F44; ARMv6 store 0x75788). It does not call `ReserveScript` at this point.
2. On the ordinary Story selector-0 transition, `Game::updateStageAnimation()` is the release caller: when process 3 completes its stage animation it sets the Game process selector to 1, then calls `Game::RunStartScript()`. Its `Game +0xA7E4 != 5` gate passes for Story selector 0 (ARMv7 call 0x17178; ARMv6 0x17D20).
3. `RunStartScript()` reads `Script +0x118`; for the pending value 1 it calls `ReserveScript(1)`, clears +0x118 to -1, then sets `Script +0xB48 = 1`. It does not execute the nested command list inline.
4. The next eligible `GameScene()` update calls `EventCtrl()` before `Script::isRun()` and before process dispatch. The reserved event is therefore first advanced with the Game process selector already set to **1**. The first nested command is not executed by EventDataInit, updateStageAnimation, or RunStartScript themselves.

**Why Game::EventCheck is not the trigger for this record:** the descriptor byte +1 is 1, while the paired `Script::EventCheck` dispatcher uses type-specific checks for event types 2, 3, 4 and 5. For example, `SetArmyMove` invokes `EventCheck(2,2,...)`; that search cannot match this type-1 descriptor. The correct section-9 event scheduling path is EventDataInit → Script +0x118 → Game::updateStageAnimation → Game::RunStartScript → ReserveScript → next EventCtrl.

**Still open for the event-time camera result:** prove the values of `Game +0xABC0` and `Game +0xA87C` at the EventCtrl/command-90 window, and determine whether the active process-1 touch route can reach any pinch/zoom helper. Do not substitute the process-6/16 bypass result for process 1 without a process-1 child-touch proof. The scale remains dynamic until those gates and the event-time input path are closed.
