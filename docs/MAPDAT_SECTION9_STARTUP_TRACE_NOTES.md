# map.dat section9 — diagnostic event0/event1 command trace

Date: 2026-12-19

## Evidence classification and stock-parser boundary

**Diagnostic / counterfactual reconstruction only.** The mode-3 event directory and command bytes below were parsed from the intended section layout, not reached by a successful in-bounds native loader path. The original paired ARMv6/ARMv7 parser has control byte `0x0B` and progress bound11, but each complete mode-3 pass ends with progress counter3. Its byte cursor continues independently until the first invalid logical-string access. Consequently, this note does not claim that either descriptor is reserved or any nested command executes in the stock game.

Source identity:
- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- `map.dat` SHA-256: `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`.
- `map.dat` section9 bounds: `[0xF891,0x12767)`; size `0x2ED6`; section SHA-256 `8dee6e11cdfa21e32f93bb91c75916d32fa75bff53390cafdafddf719a93907f`.
- `tgs2009_map.dat` section9 bounds `[0xF83E,0x12714)`; `trial_map.dat` bounds `[0xF8D4,0x127AA)`. Both have section SHA-256 `61d057d3b45e1a614df48d1e1aac4f3e443f63ab781720648152b285d6539a6e`.
- The map.dat and tgs/trial event0 bodies are byte-identical. Event1 differs only in the two coordinate bytes of command90; tgs2009/trial event1 bodies are byte-identical to each other.
- Dimensions30×30; data-end/control offset `0x13AB`; control `0x0B`; eleven CP932 prefix names; cursor-table begins `0x1409`.
- After 256 chained signed-BE16 cursor reads, the diagnostic event-count byte is at `0x2505`, value11. The eleven reconstructed descriptors and nested records consume exactly through `0x2ED6`, with zero trailing bytes.
- The first length-prefixed mode3 read beyond the logical string occurs at section-relative cursor `0x2EEB`, iteration193 / entry3. The string length is `0x2ED6`; the requested index is `0x15` (21 bytes) beyond its logical end. The matching SDK mutable `std::string::operator[](size_t)` contains no logical-length check and returns a computed data pointer; the following LDRB's physical memory result is unknown. Do not infer a deterministic byte, guaranteed crash, or C++ out_of_range exception.

The descriptor/event-directory values and command streams are therefore **intended-format diagnostics**, not native execution evidence.

## 1. Event0 / type0 — 7 commands

Descriptor section offset `0x2506`, map.dat file offset `0x11D97`, 30 bytes:
`00 00 03 0C 01 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00`.

Nested stream starts at section offset `0x2526` / file offset `0x11DB7`; ends at section offset `0x2553` / file offset `0x11DE4`. Native marker+payload SHA-256:
`afb1e04efefaf2c39c534a32c8ef821bf18a39c4f3e2d18613d351f80628969f`.

| # | Section offset | map.dat file offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | `0x2526` | `0x011DB7` | `0D 02 01 0C` | `0D 01 0C` |
| 1 | `0x252A` | `0x011DBB` | `25 06 01 00 03 00 1D 02` | `25 01 00 03 00 1D 02` |
| 2 | `0x2532` | `0x011DC3` | `23 03 01 00 06` | `23 01 00 06` |
| 3 | `0x2537` | `0x011DC8` | `1F 01 02` | `1F 02` |
| 4 | `0x253A` | `0x011DCB` | `02 12 00 00 C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00` | `02 00 00 C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00` |
| 5 | `0x254E` | `0x011DDF` | `1C 01 0F` | `1C 0F` |
| 6 | `0x2551` | `0x011DE2` | `2A 00` | `2A` |

### Event0 semantics

- Command0 opcode13 `forbiddenScript`: byte+1 is1 (set), byte+2 is BASE_DATA index12. It sets bit0x02 in `BASE_DATA[12]+0x2C`. The confirmed consumer is `Scene::Game::ComputerInroad()`, which skips a neighboring-base candidate when this bit is set. This does not remove a road/link or alter `IsPassable`.
- Command1 opcode37 `ifScript`: category1, true target3, EventFlag group2/bit29 expected clear. If bit29 is clear, the handler branches directly to command3 (BGM2) and bypasses command2. If set, it falls through.
- Command2 opcode35 `skipGotoScript`: on the bit-set path configures skip target6. It records a target; it does not itself execute a skip.
- Command3 opcode31 requests BGM track2.
- Command4 opcode2 `sentenceScript` ignores its payload, increments Script+0x10C itself, then the common dispatcher increments it a second time. From command4 it resumes at command6, bypassing command5's wait15 and executing ScriptFuncEnd.
- Command5 opcode28 wait15 is bypassed by the synchronous double cursor advance.
- Command6 opcode42 ScriptFuncEnd.
- There is no opcode0 messageScript in this event. A configured skip target alone does not prove a visible skip button or a user skip.

### Event0 branch

- group2/bit29 clear → branch to command3 (BGM2), so skip target is not configured.
- group2/bit29 set → command2 configures target6, then command3 requests BGM2; sentenceScript still advances to command6.

## 2. Event1 / type1 — 101 commands

Descriptor section offset `0x2553`, map.dat file offset `0x11DE4`, 30 bytes:
`01 01 04 0C 01 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00`.

Nested stream starts at section offset `0x2573` / file offset `0x11E04`; ends at section offset `0x276C` / file offset `0x120FD`. Native marker+payload SHA-256:
- map.dat: `d4c11588a5df10ec0a5c57714657741ecd8332e0cd666a49897bb1c1547b85a4`.
- tgs2009_map.dat and trial_map.dat: `6180538d0067f8b72ea004c42899620f051352c462d363d4566845d5716899d6`.

| # | Section offset | map.dat file offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | `0x2573` | `0x011E04` | `25 06 01 00 02 00 1D 02` | `25 01 00 02 00 1D 02` |
| 1 | `0x257B` | `0x011E0C` | `23 03 01 00 64` | `23 01 00 64` |
| 2 | `0x2580` | `0x011E11` | `29 00` | `29` |
| 3 | `0x2582` | `0x011E13` | `1C 01 0A` | `1C 0A` |
| 4 | `0x2585` | `0x011E16` | `29 00` | `29` |
| 5 | `0x2587` | `0x011E18` | `18 06 03 00 00 05 00 01` | `18 03 00 00 05 00 01` |
| 6 | `0x258F` | `0x011E20` | `1C 01 0A` | `1C 0A` |
| 7 | `0x2592` | `0x011E23` | `29 00` | `29` |
| 8 | `0x2594` | `0x011E25` | `29 00` | `29` |
| 9 | `0x2596` | `0x011E27` | `12 0B 00 0B 02 02 03 18 00 00 00 01 00` | `12 00 0B 02 02 03 18 00 00 00 01 00` |
| 10 | `0x25A3` | `0x011E34` | `13 01 00` | `13 00` |
| 11 | `0x25A6` | `0x011E37` | `1C 01 0A` | `1C 0A` |
| 12 | `0x25A9` | `0x011E3A` | `00 06 01 A9 00 05 01 01` | `00 01 A9 00 05 01 01` |
| 13 | `0x25B1` | `0x011E42` | `1C 01 14` | `1C 14` |
| 14 | `0x25B4` | `0x011E45` | `29 00` | `29` |
| 15 | `0x25B6` | `0x011E47` | `18 06 01 00 00 05 00 01` | `18 01 00 00 05 00 01` |
| 16 | `0x25BE` | `0x011E4F` | `1C 01 0A` | `1C 0A` |
| 17 | `0x25C1` | `0x011E52` | `29 00` | `29` |
| 18 | `0x25C3` | `0x011E54` | `29 00` | `29` |
| 19 | `0x25C5` | `0x011E56` | `12 0B 00 0B 02 02 01 03 00 00 00 01 00` | `12 00 0B 02 02 01 03 00 00 00 01 00` |
| 20 | `0x25D2` | `0x011E63` | `13 01 00` | `13 00` |
| 21 | `0x25D5` | `0x011E66` | `1C 01 0A` | `1C 0A` |
| 22 | `0x25D8` | `0x011E69` | `00 06 02 A9 00 11 01 02` | `00 02 A9 00 11 01 02` |
| 23 | `0x25E0` | `0x011E71` | `1C 01 0A` | `1C 0A` |
| 24 | `0x25E3` | `0x011E74` | `00 06 03 1F 01 17 01 03` | `00 03 1F 01 17 01 03` |
| 25 | `0x25EB` | `0x011E7C` | `1C 01 05` | `1C 05` |
| 26 | `0x25EE` | `0x011E7F` | `00 06 04 A9 00 11 01 02` | `00 04 A9 00 11 01 02` |
| 27 | `0x25F6` | `0x011E87` | `1E 04 00 01 00 14` | `1E 00 01 00 14` |
| 28 | `0x25FC` | `0x011E8D` | `29 00` | `29` |
| 29 | `0x25FE` | `0x011E8F` | `18 06 00 00 00 05 00 01` | `18 00 00 00 05 00 01` |
| 30 | `0x2606` | `0x011E97` | `1F 01 07` | `1F 07` |
| 31 | `0x2609` | `0x011E9A` | `1C 01 0A` | `1C 0A` |
| 32 | `0x260C` | `0x011E9D` | `29 00` | `29` |
| 33 | `0x260E` | `0x011E9F` | `29 00` | `29` |
| 34 | `0x2610` | `0x011EA1` | `12 0B 00 0B 02 02 00 00 00 00 00 01 00` | `12 00 0B 02 02 00 00 00 00 00 01 00` |
| 35 | `0x261D` | `0x011EAE` | `13 01 00` | `13 00` |
| 36 | `0x2620` | `0x011EB1` | `1C 01 0A` | `1C 0A` |
| 37 | `0x2623` | `0x011EB4` | `00 06 05 A9 00 03 01 04` | `00 05 A9 00 03 01 04` |
| 38 | `0x262B` | `0x011EBC` | `1C 01 05` | `1C 05` |
| 39 | `0x262E` | `0x011EBF` | `00 06 06 1F 01 22 01 05` | `00 06 1F 01 22 01 05` |
| 40 | `0x2636` | `0x011EC7` | `1C 01 05` | `1C 05` |
| 41 | `0x2639` | `0x011ECA` | `00 06 07 A9 00 03 01 04` | `00 07 A9 00 03 01 04` |
| 42 | `0x2641` | `0x011ED2` | `1C 01 05` | `1C 05` |
| 43 | `0x2644` | `0x011ED5` | `00 06 08 1F 01 22 01 05` | `00 08 1F 01 22 01 05` |
| 44 | `0x264C` | `0x011EDD` | `1C 01 05` | `1C 05` |
| 45 | `0x264F` | `0x011EE0` | `00 06 09 1F 01 22 01 06` | `00 09 1F 01 22 01 06` |
| 46 | `0x2657` | `0x011EE8` | `1C 01 0F` | `1C 0F` |
| 47 | `0x265A` | `0x011EEB` | `20 01 18` | `20 18` |
| 48 | `0x265D` | `0x011EEE` | `15 05 FF FF 00 02 80` | `15 FF FF 00 02 80` |
| 49 | `0x2664` | `0x011EF5` | `14 06 00 00 FF FF 00 01` | `14 00 00 FF FF 00 01` |
| 50 | `0x266C` | `0x011EFD` | `14 06 01 00 FF FF 00 14` | `14 01 00 FF FF 00 14` |
| 51 | `0x2674` | `0x011F05` | `1C 01 05` | `1C 05` |
| 52 | `0x2677` | `0x011F08` | `00 06 0A A9 00 02 01 04` | `00 0A A9 00 02 01 04` |
| 53 | `0x267F` | `0x011F10` | `1C 01 0A` | `1C 0A` |
| 54 | `0x2682` | `0x011F13` | `29 00` | `29` |
| 55 | `0x2684` | `0x011F15` | `18 06 03 00 00 14 00 01` | `18 03 00 00 14 00 01` |
| 56 | `0x268C` | `0x011F1D` | `1C 01 05` | `1C 05` |
| 57 | `0x268F` | `0x011F20` | `29 00` | `29` |
| 58 | `0x2691` | `0x011F22` | `29 00` | `29` |
| 59 | `0x2693` | `0x011F24` | `12 0B 00 0B 02 02 03 00 00 00 00 01 00` | `12 00 0B 02 02 03 00 00 00 00 01 00` |
| 60 | `0x26A0` | `0x011F31` | `13 01 00` | `13 00` |
| 61 | `0x26A3` | `0x011F34` | `1C 01 0A` | `1C 0A` |
| 62 | `0x26A6` | `0x011F37` | `00 06 0B A9 00 07 01 01` | `00 0B A9 00 07 01 01` |
| 63 | `0x26AE` | `0x011F3F` | `1C 01 0A` | `1C 0A` |
| 64 | `0x26B1` | `0x011F42` | `18 06 01 00 00 14 00 01` | `18 01 00 00 14 00 01` |
| 65 | `0x26B9` | `0x011F4A` | `1C 01 05` | `1C 05` |
| 66 | `0x26BC` | `0x011F4D` | `29 00` | `29` |
| 67 | `0x26BE` | `0x011F4F` | `29 00` | `29` |
| 68 | `0x26C0` | `0x011F51` | `12 0B 00 0B 02 02 01 03 00 00 00 01 00` | `12 00 0B 02 02 01 03 00 00 00 01 00` |
| 69 | `0x26CD` | `0x011F5E` | `13 01 00` | `13 00` |
| 70 | `0x26D0` | `0x011F61` | `1C 01 0A` | `1C 0A` |
| 71 | `0x26D3` | `0x011F64` | `00 06 0C A9 00 11 01 02` | `00 0C A9 00 11 01 02` |
| 72 | `0x26DB` | `0x011F6C` | `1C 01 0A` | `1C 0A` |
| 73 | `0x26DE` | `0x011F6F` | `29 00` | `29` |
| 74 | `0x26E0` | `0x011F71` | `18 06 00 00 00 14 00 01` | `18 00 00 00 14 00 01` |
| 75 | `0x26E8` | `0x011F79` | `29 00` | `29` |
| 76 | `0x26EA` | `0x011F7B` | `29 00` | `29` |
| 77 | `0x26EC` | `0x011F7D` | `1C 01 0A` | `1C 0A` |
| 78 | `0x26EF` | `0x011F80` | `00 06 0D 1F 01 14 01 07` | `00 0D 1F 01 14 01 07` |
| 79 | `0x26F7` | `0x011F88` | `1C 01 05` | `1C 05` |
| 80 | `0x26FA` | `0x011F8B` | `00 06 0E A9 00 03 01 04` | `00 0E A9 00 03 01 04` |
| 81 | `0x2702` | `0x011F93` | `1C 01 0A` | `1C 0A` |
| 82 | `0x2705` | `0x011F96` | `00 06 0F 1F 01 17 01 03` | `00 0F 1F 01 17 01 03` |
| 83 | `0x270D` | `0x011F9E` | `1C 01 05` | `1C 05` |
| 84 | `0x2710` | `0x011FA1` | `00 06 10 A9 00 12 01 02` | `00 10 A9 00 12 01 02` |
| 85 | `0x2718` | `0x011FA9` | `1C 01 0F` | `1C 0F` |
| 86 | `0x271B` | `0x011FAC` | `00 06 11 1F 01 23 01 06` | `00 11 1F 01 23 01 06` |
| 87 | `0x2723` | `0x011FB4` | `1C 01 0F` | `1C 0F` |
| 88 | `0x2726` | `0x011FB7` | `00 06 12 A9 00 14 01 07` | `00 12 A9 00 14 01 07` |
| 89 | `0x272E` | `0x011FBF` | `1C 01 0F` | `1C 0F` |
| 90 | `0x2731` | `0x011FC2` | `18 06 FF 08 06 08 00 01` | `18 FF 08 06 08 00 01` |
| 91 | `0x2739` | `0x011FCA` | `1C 01 0A` | `1C 0A` |
| 92 | `0x273C` | `0x011FCD` | `29 00` | `29` |
| 93 | `0x273E` | `0x011FCF` | `12 0B 00 16 00 00 08 06 00 00 00 01 00` | `12 00 16 00 00 08 06 00 00 00 01 00` |
| 94 | `0x274B` | `0x011FDC` | `13 01 00` | `13 00` |
| 95 | `0x274E` | `0x011FDF` | `1C 01 0A` | `1C 0A` |
| 96 | `0x2751` | `0x011FE2` | `00 06 13 A9 02 00 01 00` | `00 13 A9 02 00 01 00` |
| 97 | `0x2759` | `0x011FEA` | `1C 01 0A` | `1C 0A` |
| 98 | `0x275C` | `0x011FED` | `18 06 00 19 13 08 00 01` | `18 00 19 13 08 00 01` |
| 99 | `0x2764` | `0x011FF5` | `04 04 02 00 1D 01` | `04 02 00 1D 01` |
| 100 | `0x276A` | `0x011FFB` | `2A 00` | `2A` |

### Event1 branch and terminal flag

- Command0 opcode37 checks group2/bit29 expected clear, category1, true target2. If clear, execution branches to command2 and bypasses command1. If bit29 is set, the check is false and command1 is reached.
- Command1 opcode35 configures skip target100. This is separate from the conditional branch; the target is consumed only if the independent user-skip path requests it.
- Command99 opcode4 sets EventFlag group2/bit29 (operation1/set). Command100 opcode42 ends the Script function.
- **Inference only:** event0 and event1 test the same persistent bit, and event1 sets it at the end of the ordinary body. This is consistent with a completion/skip-enable marker for a later traversal, but the user-facing meaning is unknown. Keep it as group2/bit29.

### Event1 native-command census

Opcode counts across 101 records:
- opcode0 messageScript: 19;
- opcode4 flagScript: 1;
- opcode18 effectScript: 6;
- opcode19 shared cursor-advance path: 6;
- opcode20 fadeScript: 2;
- opcode21 flashScript: 1;
- opcode24 mapScrollScript: 8;
- opcode28 waitScript: 33;
- opcode30 bgmFadeScript: 1;
- opcode31 bgmPlayScript: 1;
- opcode32 sePlayScript: 1;
- opcode35 skipGotoScript: 1;
- opcode37 ifScript: 1;
- opcode41 shared cursor-advance path: 19;
- opcode42 ScriptFuncEnd: 1.

### EventText records

The 19 opcode0 records pass numeric `addEventText(field0,field1,field2,field3)` tuples in this order; localized text and portrait assets are not decoded:
- command12 (0,1,1,5); command22 (0,2,2,17); command24 (1,3,3,23); command26 (0,4,2,17);
- command37 (0,5,4,3); command39 (1,6,5,34); command41 (0,7,4,3); command43 (1,8,5,34); command45 (1,9,6,34);
- command52 (0,10,4,2); command62 (0,11,1,7); command71 (0,12,2,17); command78 (1,13,7,20);
- command80 (0,14,4,3); command82 (1,15,3,23); command84 (0,16,2,18); command86 (1,17,6,35);
- command88 (0,18,7,20); command96 (2,19,0,0).

The native call order is `addEventText(cmd[+3], cmd[+1], signed(cmd[+6]), cmd[+4])`. These are EventData tuples, not translated dialogue or speaker identities.

### YAS and other effect records

Six opcode18 records:
- command9: selector11/mode2, STATE_DATA[3], wait flag1 — YAS base-point animation for state3.
- command19: selector11/mode2, STATE_DATA[1], wait flag1.
- command34: selector11/mode2, STATE_DATA[0], wait flag1.
- command59: selector11/mode2, STATE_DATA[3], wait flag1.
- command68: selector11/mode2, STATE_DATA[1], wait flag1.
- command93: selector22/mode0, map-grid coordinates(8,6), wait flag1. Selector22 enters generic effect slot5 (selector minus17); the visual name is not established by the available atlas.
Each nonzero +10 field enters Script state18; this is a completion gate, not a fixed-duration opcode28 wait.

### Map-scroll records

Eight opcode24 records:
- command5: STATE_DATA[3] head-base.
- command15: STATE_DATA[1] head-base.
- command29: STATE_DATA[0] head-base.
- command55: STATE_DATA[3] head-base.
- command64: STATE_DATA[1] head-base.
- command74: STATE_DATA[0] head-base.
- command90: explicit map-grid coordinates (selector -1).
- command98: STATE_DATA[0] head-base; the later bytes are not additional target arguments because selector0 chooses the STATE_DATA path.

Command90 is the three-pack divergence documented separately:
- map.dat wire `18 06 FF 08 06 08 00 01`: coordinates (8,6), which resolve through the 10×10 BASE_DATA matrix to BASE_DATA[68] / world point (1520,1024).
- tgs2009_map.dat and trial_map.dat wire `18 06 FF 19 13 08 00 01`: coordinates (25,19), which match no 10×10 row; the confirmed handler falls back to world point (0,0).
- The changed payload bytes are at section-relative offsets `0x2734` and `0x2735`; wire length and parser cursor are unchanged. This is static asset comparison, not proof which pack variant was loaded at runtime.

MapScrollFunc advances the view by 0.06 map-view units per eligible update pass until each destination is reached. Distance and current view position determine actual pass count.

### Wait, fade, flash, sound and music

- Thirty-three opcode28 waits have configured values totaling310; waitScript multiplies each by2, for **620 Script/EventCtrl wait-update passes**. Individual command:value pairs are `3:10, 6:10, 11:10, 13:20, 16:10, 21:10, 23:10, 25:5, 31:10, 36:10, 38:5, 40:5, 42:5, 44:5, 46:15, 51:5, 53:10, 56:5, 61:10, 63:10, 65:5, 70:10, 72:10, 77:10, 79:5, 81:10, 83:5, 85:15, 87:15, 89:15, 91:10, 95:10, 97:10`. These counts exclude the separate state18 effect gates and distance-dependent map scrolls; do not convert them to seconds or rendered frames.
- Command47 opcode32 sePlayScript receives command selector24, which the native 35-entry table maps to Manager::playSe index17. The command does not create a wait state or loop.
- Command48 opcode21 flashScript has input RGB(255,255,0), alpha128 and duration byte2; the handler halves RGB to(127,127,0), uses an 8-pass countdown (duration×4), and draws the full-screen rectangle only on odd countdown values.
- Command49 opcode20 fadeScript uses direction0, style0, RGB(255,255,0), duration1. Style0 draws a full-screen colour fill; duration is2 FadeFunc update passes. On this forward path the opaque fill remains active at completion while state20 is released.
- Command50 opcode20 uses direction1, style0, RGB(255,255,0), duration20 (40 FadeFunc update passes). This reverse fade reaches zero and disables the overlay at completion.
- Command27 opcode30 bgmFadeScript has gate byte+1=0, so it is a no-op; its +3 value is not a fade duration.
- Command30 opcode31 requests BGM track7.
- Event0 separately requests BGM track2 at its command3.
- No opcode22 toneScript or opcode23 shakeScript occurs in this event body.

### Static command order

The diagnostic command stream proceeds through: group2/bit29 gate and optional skip setup; 33 fixed-duration waits; six effect commands (five YAS state targets and one generic selector22 effect); eight map-scroll commands; 19 EventText submissions; one SE request; one flash; two sequential fades; one no-op BGM-fade; BGM track7; terminal group2/bit29 set; ScriptFuncEnd. The table above is authoritative for exact ordering and offsets.

## 3. Paired ARMv6/ARMv7 handlers

| Opcode | Handler | ARMv6 | ARMv7 |
|---:|---|---:|---:|
| 0 | messageScript | 0x70F0C | 0x6F6E0 |
| 2 | sentenceScript | 0x70E20 | 0x6F5FC |
| 4 | flagScript | 0x71A34 | 0x701FC |
| 13 | forbiddenScript | 0x6FCA8 | 0x6E4B0 |
| 18 | effectScript | 0x746A0 | 0x72E64 |
| 20 | fadeScript | 0x6F0A8 | 0x6D8AC |
| 21 | flashScript | 0x6F128 | 0x6D92C |
| 24 | mapScrollScript | 0x73434 | 0x71C08 |
| 28 | waitScript | 0x6F204 | 0x6DA08 |
| 30 | bgmFadeScript | 0x6FC20 | 0x6E428 |
| 31 | bgmPlayScript | 0x6FBFC | 0x6E404 |
| 32 | sePlayScript | 0x6FA74 | 0x6E27C |
| 35 | skipGotoScript | 0x6F994 | 0x6E198 |
| 37 | ifScript | 0x74FF4 | 0x737AC |
| 41 | shared cursor advance | 0x753FC | 0x73BB8 |
| 42 | ScriptFuncEnd | 0x7252C | 0x70D00 |

Opcode19 in this event follows the shared cursor-advance path; it is not toneScript (toneScript is opcode22). Dispatch table and semantics are paired across both executable slices.

## 4. Reachability and open evidence

**Confirmed native control-flow facts:** the section9 mode3 progress counter ends every three-entry pass at3 against bound11; the byte cursor eventually requests index0x2EEB from a string of length0x2ED6. The matching SDK mutable operator[] has no logical bounds check; if it returns, the following LDRB touches memory beyond the logical string.

**Not established:** the physical byte at that adjacent address; whether the LDRB faults; the allocator's physical size class/neighbor allocation; any successful native prefix-loop exit; EventDataInit/ReserveScript/RunStartScript/EventCtrl execution; actual event-time STATE_DATA/BASE_DATA, flags, visible dialogues, YAS/BGM/SE playback or camera position. Do not use the reconstructed commands as a runtime transcript.

**Next bounded task:** revisit the section9 working-string allocation and allocator evidence, separating requested block size from malloc zone rounding. Static analysis may tighten the request size and address geometry, but a real device/LLDB heap capture remains necessary to determine the physical neighboring byte or whether the LDRB faults. Do not introduce a loader bypass or claim a deterministic result.
