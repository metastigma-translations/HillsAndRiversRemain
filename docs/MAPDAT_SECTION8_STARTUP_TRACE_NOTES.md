# map.dat section8 — diagnostic startup event0/event7 native trace

Date: 2026-12-19

## Evidence classification and source identity

**Diagnostic / counterfactual reconstruction only.** The original ARMv6/ARMv7 mode-3 parser still stalls at progress counter3 for control byte `0x07`. The following event directory and command bodies are decoded from intended section bounds; they are not evidence that the stock executable reserves or executes these events.

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- `map.dat` SHA-256: `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`.
- Section8 bounds in `map.dat`: `[0xCE52,0xF891)`; size `0x2A3F`; SHA-256 `275d73552caa906fae57a37b4db0531a40c6f1ac87de8f7a40e5107b2d43af57`.
- Identical section8 bytes and SHA occur in `tgs2009_map.dat` (bounds `[0xCDFF,0xF83E)`) and `trial_map.dat` (bounds `[0xCE95,0xF8D4)`).
- Dimensions 30×30; data-end offset `0x13AB`; mode3 control `0x07`; seven CP932 prefix names; cursor table starts `0x13DB`.
- After 256 chained signed-BE16 cursor reads, the event-count byte is at `0x209F`, value 9. All nine descriptors and nested records consume exactly through section-relative `0x2A3F`, with zero trailing bytes.
- Prefix names (raw CP932 table): empty, ヴィオラ, フロスト兵, アラン, ダモン, サキ, 報告兵.
- Event index0 is type0 with eight commands; event index7 is type1 with 32 commands.

Wire bytes retain marker + signed-length byte + payload. Native command strings are marker + payload after the wire-length byte is stripped. Table offsets are section-relative and absolute in original `map.dat`.

## 1. Event0 / type0 — 8 commands

Descriptor section offset `0x20A0`, map.dat file offset `0xEEF2`:
`00 00 07 0B 01 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00`.

Native command concatenation SHA-256:
`470a4d18e11fc7756602b8122df5bce9d1bac783ac92a353c8bb2c8a63483b0a`.

| # | Section offset | map.dat file offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | `0x20C0` | `0x00EF12` | `09 03 FF 4A FF` | `09 FF 4A FF` |
| 1 | `0x20C5` | `0x00EF17` | `09 03 FF 55 FF` | `09 FF 55 FF` |
| 2 | `0x20CA` | `0x00EF1C` | `25 06 01 00 04 00 19 02` | `25 01 00 04 00 19 02` |
| 3 | `0x20D2` | `0x00EF24` | `23 03 01 00 07` | `23 01 00 07` |
| 4 | `0x20D7` | `0x00EF29` | `1F 01 02` | `1F 02` |
| 5 | `0x20DA` | `0x00EF2C` | `02 12 00 00 C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00` | `02 00 00 C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00` |
| 6 | `0x20EE` | `0x00EF40` | `1C 01 0F` | `1C 0F` |
| 7 | `0x20F1` | `0x00EF43` | `2A 00` | `2A` |

### Event0 semantics

- Commands0 and1 are opcode9 `setBaseTypeScript`. Both have selector byte+1 = -1, so byte+2 is an explicit BASE_DATA index. Byte+3 is signed -1. They set `BASE_DATA[74].base_type_index = -1` and `BASE_DATA[85].base_type_index = -1`, respectively, and therefore take the handler's native removed-base cleanup path. That path also resets numeric fields at BASE_DATA +0x1C/+0x28 to -1 and +0x30 to zero, conditionally repairs Game +0xA624, and clears matching STATE_DATA references. Do not assign player-facing names to bases74/85 or to the remaining cleared fields.
- Command2 is opcode37 `ifScript`: category1, true target4, EventFlag group2/bit25 expected clear. If bit25 is clear, the handler branches directly to command4 and bypasses command3. If set, it falls through.
- Command3 is opcode35 `skipGotoScript`: on the bit-set path, configures user-skip target7. This only records the target; it does not immediately jump.
- Command4 is opcode31 and requests BGM track2.
- Command5 is opcode2 `sentenceScript`; it ignores its payload, increments Script+0x10C itself, then the common dispatcher increments it a second time. From command5, the resulting cursor lands on command7, bypassing command6's wait15 and executing the explicit ScriptFuncEnd. The handler's Story-ending test is not met for intended stage index7 (the terminal Story index is9).
- Command6 is opcode28 wait15, but the normal path double-advance bypasses it.
- Command7 is opcode42 ScriptFuncEnd.
- Event0 has no opcode0 messageScript. A configured skip target alone does not establish that a visible button was offered or that a user skip occurred.

### Event0 branch summary

- group2/bit25 clear → command2 branches to BGM2 at command4; skip target is not configured.
- group2/bit25 set → command3 configures skip target7, then BGM2; sentenceScript still moves synchronously to command7.
- The end-of-script result is not evidence that this diagnostic event ever ran in the stock game.

## 2. Event7 / type1 — 32 commands

Descriptor section offset `0x26B6`, map.dat file offset `0xF508`:
`01 01 08 0B 01 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00`.

Native command concatenation SHA-256:
`f52e5b03cf2fa3134a76d4997c7fd86ef24608cf18492ae77df03c92704a2e68`.

| # | Section offset | map.dat file offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | `0x26D6` | `0x00F528` | `25 06 01 00 02 00 19 02` | `25 01 00 02 00 19 02` |
| 1 | `0x26DE` | `0x00F530` | `23 03 01 00 1F` | `23 01 00 1F` |
| 2 | `0x26E3` | `0x00F535` | `29 00` | `29` |
| 3 | `0x26E5` | `0x00F537` | `29 00` | `29` |
| 4 | `0x26E7` | `0x00F539` | `1C 01 0A` | `1C 0A` |
| 5 | `0x26EA` | `0x00F53C` | `18 06 01 00 00 08 00 01` | `18 01 00 00 08 00 01` |
| 6 | `0x26F2` | `0x00F544` | `1C 01 0A` | `1C 0A` |
| 7 | `0x26F5` | `0x00F547` | `29 00` | `29` |
| 8 | `0x26F7` | `0x00F549` | `29 00` | `29` |
| 9 | `0x26F9` | `0x00F54B` | `12 0B 00 0B 02 02 01 06 00 00 00 01 00` | `12 00 0B 02 02 01 06 00 00 00 01 00` |
| 10 | `0x2706` | `0x00F558` | `13 01 00` | `13 00` |
| 11 | `0x2709` | `0x00F55B` | `1C 01 0A` | `1C 0A` |
| 12 | `0x270C` | `0x00F55E` | `00 06 01 A9 00 0F 01 01` | `00 01 A9 00 0F 01 01` |
| 13 | `0x2714` | `0x00F566` | `1C 01 05` | `1C 05` |
| 14 | `0x2717` | `0x00F569` | `00 06 02 1F 01 17 01 02` | `00 02 1F 01 17 01 02` |
| 15 | `0x271F` | `0x00F571` | `1C 01 05` | `1C 05` |
| 16 | `0x2722` | `0x00F574` | `00 06 03 A9 00 10 01 01` | `00 03 A9 00 10 01 01` |
| 17 | `0x272A` | `0x00F57C` | `1C 01 0F` | `1C 0F` |
| 18 | `0x272D` | `0x00F57F` | `29 00` | `29` |
| 19 | `0x272F` | `0x00F581` | `18 06 00 00 00 08 00 01` | `18 00 00 00 08 00 01` |
| 20 | `0x2737` | `0x00F589` | `1C 01 0A` | `1C 0A` |
| 21 | `0x273A` | `0x00F58C` | `29 00` | `29` |
| 22 | `0x273C` | `0x00F58E` | `29 00` | `29` |
| 23 | `0x273E` | `0x00F590` | `12 0B 00 0B 02 02 00 12 00 00 00 01 00` | `12 00 0B 02 02 00 12 00 00 00 01 00` |
| 24 | `0x274B` | `0x00F59D` | `13 01 00` | `13 00` |
| 25 | `0x274E` | `0x00F5A0` | `1C 01 0A` | `1C 0A` |
| 26 | `0x2751` | `0x00F5A3` | `00 06 04 A9 00 02 01 03` | `00 04 A9 00 02 01 03` |
| 27 | `0x2759` | `0x00F5AB` | `1C 01 0F` | `1C 0F` |
| 28 | `0x275C` | `0x00F5AE` | `00 06 05 5B 02 00 01 00` | `00 05 5B 02 00 01 00` |
| 29 | `0x2764` | `0x00F5B6` | `1E 04 00 01 00 14` | `1E 00 01 00 14` |
| 30 | `0x276A` | `0x00F5BC` | `04 04 02 00 19 01` | `04 02 00 19 01` |
| 31 | `0x2770` | `0x00F5C2` | `2A 00` | `2A` |

### Event7 semantics and static flow

- Command0 opcode37 checks EventFlag group2/bit25 expected clear, with true target2. If clear, execution jumps to command2 and bypasses command1. If bit25 is set, the check is false and command1 is reached.
- Command1 opcode35 configures skip target31. This is the separate user-skip destination, consumed only through the already-documented EventText→Game::skip→Script::skip input path.
- Commands2,3,7,8,18,21,22,24 are opcode41 shared command-cursor advances; they have no dedicated state/effect handler.
- Command4,6,11,13,15,17,20,25,27 are opcode28 waits. Their input values are 10,10,10,5,5,15,10,10,15; each is doubled by native waitScript, for a combined **180 Script/EventCtrl wait-update passes**. This count excludes the state18 YAS completion gates and distance-dependent map-scroll completion. Do not convert it to wall-clock time or rendered frames.
- Command5 opcode24 selects STATE_DATA[1]'s head-base and enters Script state24; MapScrollFunc advances the view by 0.06 map-view units per eligible update pass until the destination is reached.
- Command9 opcode18 is effect selector11/mode2, targeting STATE_DATA[1], wait flag1. It resolves that state's head-base and starts the YAS base-point animation, holding Script in state18 until animation completion.
- Command19 opcode24 selects STATE_DATA[0]'s head-base and starts the second state24 map scroll.
- Command23 opcode18 is selector11/mode2 targeting STATE_DATA[0], wait flag1; it starts the second YAS base-point animation and waits for completion.
- Opcode0 messageScript emits these five exact `addEventText(field0,field1,field2,field3)` tuples (localized message/name/portrait resources are not decoded):
  - command12: (0,1,1,15)
  - command14: (1,2,2,23)
  - command16: (0,3,1,16)
  - command26: (0,4,3,2)
  - command28: (2,5,0,0)
  Native argument order is `addEventText(cmd[+3], cmd[+1], signed(cmd[+6]), cmd[+4])`.
- Command29 opcode30 `bgmFadeScript` has gate byte+1 equal to0. Its handler acts only when that byte equals1; therefore this command is a synchronous no-op. Byte+3 value20 is ignored; the function does not implement a fade envelope.
- Command30 opcode4 sets EventFlag group2/bit25 (operation1). The group2 flag mutation takes the native SaveData::Skip persistence tail; this is the persistence mechanism, not a proof of the current device preference value.
- Command31 opcode42 ends the Script function.

### Event7 branch summary

The entry gate and terminal setter use the same persistent group2/bit25:
- bit25 clear → branch to command2, bypass the skip-target setup, then execute the ordinary body and set bit25 at command30.
- bit25 set → configure skip target31 at command1; the ordinary path still reaches the final setter if no skip request consumes the target.
- **Inference only:** bit25 may function as a persistent completion/skip-enable marker across traversals, as seen in other map startup pairs. Its user-facing meaning is unknown; do not rename the bit.

## 3. Paired ARMv6/ARMv7 handler map

| Opcode | Handler | ARMv6 | ARMv7 |
|---:|---|---:|---:|
| 0 | messageScript | 0x70F0C | 0x6F6E0 |
| 2 | sentenceScript | 0x70E20 | 0x6F5FC |
| 4 | flagScript | 0x71A34 | 0x701FC |
| 9 | setBaseTypeScript | 0x700C0 | 0x6E8C4 |
| 13 | forbiddenScript | 0x6FCA8 | 0x6E4B0 |
| 18 | effectScript | 0x746A0 | 0x72E64 |
| 24 | mapScrollScript | 0x73434 | 0x71C08 |
| 28 | waitScript | 0x6F204 | 0x6DA08 |
| 30 | bgmFadeScript | 0x6FC20 | 0x6E428 |
| 31 | bgmPlayScript | 0x6FBFC | 0x6E404 |
| 35 | skipGotoScript | 0x6F994 | 0x6E198 |
| 37 | ifScript | 0x74FF4 | 0x737AC |
| 41 | shared cursor advance | 0x753FC | 0x73BB8 |
| 42 | ScriptFuncEnd | 0x7252C | 0x70D00 |

ARMv6/ARMv7 use the same 0..42 nested-command dispatch table: Script::ScriptFunc is ARMv6 `0x75088`, ARMv7 `0x73840`.

## 4. Open evidence and next task

Open: stock loader reachability / actual reservation and execution of section8 mode3 records; current on-device group2/bit25; real BASE_DATA[74]/[85] and STATE_DATA values; actual user skip input; localized EventText text/portrait resources; YAS resource contents/presentation; live BGM availability and map-scroll path.

Section9 event0/type0 and event1/type1 command records are decoded in `docs/MAPDAT_SECTION9_STARTUP_TRACE_NOTES.md`. The next bounded task is the section9 working-string allocation / malloc request-size audit; the physical heap neighbor and LDRB result remain unknown without live runtime evidence.
