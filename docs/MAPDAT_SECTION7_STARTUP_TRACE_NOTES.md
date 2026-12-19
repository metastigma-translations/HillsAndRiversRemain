# map.dat section7 — diagnostic startup event0/event1 native trace

Date: 2026-12-19

## Evidence classification and source identity

**Diagnostic / counterfactual reconstruction only.** The stock ARMv6/ARMv7 mode-3 parser still stalls at progress counter3 against control7. The following event directory and command bodies are reconstructed from the intended section boundary using exactly seven CP932 name entries; they are not evidence that the original executable reserves or executes these events.

- `map.dat` SHA-256: `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`.
- Section7 bounds in `map.dat`: `[0xA832,0xCE52)`; size `0x2620`.
- Section SHA-256: `a99c8b44a3ebb4859be2f5acd5c5cd76817273928bc3e73f77c617b6c9c89f86`.
- The same section7 bytes and SHA occur in `tgs2009_map.dat` (`[0xA7DF,0xCDFF)`) and `trial_map.dat` (`[0xA875,0xCE95)`).
- Dimensions 21×21; dataEnd/control offset `0xC7F`; mode3 control `0x07`; prefix count 7.
- CP932 prefix names: empty, アラン, ディーン, クロード将軍, サンディア参謀, ヴィオラ, フロスト兵.
- Cursor table begins `0xCC1`; after 256 chained signed-BE16 deltas the event-count byte is at `0x1E9F`, value 7.
- Seven 30-byte descriptors and all nested records consume exactly through section-relative `0x2620`; trailing bytes 0.
- event0/type0 has 6 commands; event1/type1 has 64 commands.

Wire bytes retain marker + signed-length byte + payload. Native string is marker + payload after removing the wire-length byte. Offsets below are section-relative and absolute in the original `map.dat`.

## 1. Event0 / type0 — 6 commands

Descriptor section offset `0x1EA0`; bytes:
`00 00 09 06 01 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00`.

Native marker+payload SHA-256:
`3f74d0f8bcb59e83d3d29dcd51d6edcf5ef2276d76a90a2a5b828e69635fe959`.

| # | Section offset | File offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | `0x1EC0` | `0xC6F2` | `0D 02 01 20` | `0D 01 20` |
| 1 | `0x1EC4` | `0xC6F6` | `25 06 01 00 03 00 16 02` | `25 01 00 03 00 16 02` |
| 2 | `0x1ECC` | `0xC6FE` | `23 03 01 00 05` | `23 01 00 05` |
| 3 | `0x1ED1` | `0xC703` | `1F 01 02` | `1F 02` |
| 4 | `0x1ED4` | `0xC706` | `02 12 00 00 C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00` | `02 00 00 C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00` |
| 5 | `0x1EE8` | `0xC71A` | `2A 00` | `2A` |

### Event0 semantics

- Command0 opcode13 `forbiddenScript`: +1=1 sets `BASE_DATA[32] +0x2C` bit `0x02`. Native `ComputerInroad()` checks this bit and skips the neighboring-base candidate; the link itself is not removed. Handler ARMv6 `0x6FCA8`, ARMv7 `0x6E4B0`.
- Command1 opcode37 `ifScript`: category1, true target3, predicate EventFlag group2/bit22 expected clear. If clear, branch to command3 and bypass command2; if set, fall through.
- Command2 opcode35 `skipGotoScript`: configures skip target5 only on the group2/bit22-set path. It does not jump immediately. Handler ARMv6 `0x6F994`, ARMv7 `0x6E198`.
- Command3 opcode31 requests BGM track2 (ARMv6 `0x6FBFC`, ARMv7 `0x6E404`).
- Command4 opcode2 `sentenceScript` ignores its payload, increments Script+0x10C itself and returns synchronously; the common dispatcher adds a second increment. It therefore bypasses command5 and advances past this six-command list. The explicit ScriptFuncEnd record is not reached; the normal end-of-list path closes the script. Under the intended Story stage index6, the handler's final-stage index9 ending check is not met. ARMv6 `0x70E20`, ARMv7 `0x6F5FC`.
- Event0 has no opcode0 messageScript. A configured skip target is not evidence that a visible skip button appeared or that a user requested skip.
- Command5 opcode42 is ScriptFuncEnd, but is statically bypassed by command4's double cursor advance.

## 2. Event1 / type1 — 64 commands

Descriptor section offset `0x1EEA`; bytes:
`01 01 0A 06 01 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00`.

Native marker+payload SHA-256:
`e1a97ee49d87b8e6223066a2fb0ed07f6a52154929aacba940792928ada69998`.

| # | Section offset | File offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | `0x1F0A` | `0xC73C` | `1E 04 00 00 00 1E` | `1E 00 00 00 1E` |
| 1 | `0x1F10` | `0xC742` | `29 00` | `29` |
| 2 | `0x1F12` | `0xC744` | `03 0A 03 00 00 00 00 00 00 00 00 00` | `03 03 00 00 00 00 00 00 00 00 00` |
| 3 | `0x1F1E` | `0xC750` | `03 0A 03 00 03 00 00 00 00 00 00 00` | `03 03 00 03 00 00 00 00 00 00 00` |
| 4 | `0x1F2A` | `0xC75C` | `29 00` | `29` |
| 5 | `0x1F2C` | `0xC75E` | `03 0A 03 00 01 00 00 00 00 00 00 01` | `03 03 00 01 00 00 00 00 00 00 01` |
| 6 | `0x1F38` | `0xC76A` | `03 0A 03 00 02 00 00 00 00 00 00 01` | `03 03 00 02 00 00 00 00 00 00 01` |
| 7 | `0x1F44` | `0xC776` | `29 00` | `29` |
| 8 | `0x1F46` | `0xC778` | `25 06 01 00 0A 00 16 02` | `25 01 00 0A 00 16 02` |
| 9 | `0x1F4E` | `0xC780` | `23 03 01 00 3F` | `23 01 00 3F` |
| 10 | `0x1F53` | `0xC785` | `1C 01 14` | `1C 14` |
| 11 | `0x1F56` | `0xC788` | `12 0B 00 0B 02 02 00 00 00 00 00 01 00` | `12 00 0B 02 02 00 00 00 00 00 01 00` |
| 12 | `0x1F63` | `0xC795` | `13 01 00` | `13 00` |
| 13 | `0x1F66` | `0xC798` | `1C 01 14` | `1C 14` |
| 14 | `0x1F69` | `0xC79B` | `00 06 01 A9 00 00 01 01` | `00 01 A9 00 00 01 01` |
| 15 | `0x1F71` | `0xC7A3` | `1C 01 05` | `1C 05` |
| 16 | `0x1F74` | `0xC7A6` | `00 06 02 1F 01 05 01 02` | `00 02 1F 01 05 01 02` |
| 17 | `0x1F7C` | `0xC7AE` | `1C 01 05` | `1C 05` |
| 18 | `0x1F7F` | `0xC7B1` | `00 06 03 A9 00 02 01 01` | `00 03 A9 00 02 01 01` |
| 19 | `0x1F87` | `0xC7B9` | `1C 01 05` | `1C 05` |
| 20 | `0x1F8A` | `0xC7BC` | `00 06 04 1F 01 05 01 02` | `00 04 1F 01 05 01 02` |
| 21 | `0x1F92` | `0xC7C4` | `1C 01 05` | `1C 05` |
| 22 | `0x1F95` | `0xC7C7` | `00 06 05 A9 00 00 01 01` | `00 05 A9 00 00 01 01` |
| 23 | `0x1F9D` | `0xC7CF` | `1C 01 05` | `1C 05` |
| 24 | `0x1FA0` | `0xC7D2` | `00 06 06 1F 01 05 01 02` | `00 06 1F 01 05 01 02` |
| 25 | `0x1FA8` | `0xC7DA` | `1C 01 05` | `1C 05` |
| 26 | `0x1FAB` | `0xC7DD` | `00 06 07 A9 00 00 01 01` | `00 07 A9 00 00 01 01` |
| 27 | `0x1FB3` | `0xC7E5` | `1C 01 0F` | `1C 0F` |
| 28 | `0x1FB6` | `0xC7E8` | `29 00` | `29` |
| 29 | `0x1FB8` | `0xC7EA` | `1F 01 02` | `1F 02` |
| 30 | `0x1FBB` | `0xC7ED` | `18 06 02 00 00 08 00 01` | `18 02 00 00 08 00 01` |
| 31 | `0x1FC3` | `0xC7F5` | `1C 01 0A` | `1C 0A` |
| 32 | `0x1FC6` | `0xC7F8` | `12 0B 00 0B 02 02 02 12 00 00 00 01 00` | `12 00 0B 02 02 02 12 00 00 00 01 00` |
| 33 | `0x1FD3` | `0xC805` | `13 01 00` | `13 00` |
| 34 | `0x1FD6` | `0xC808` | `1C 01 0A` | `1C 0A` |
| 35 | `0x1FD9` | `0xC80B` | `00 06 08 A9 00 0C 01 03` | `00 08 A9 00 0C 01 03` |
| 36 | `0x1FE1` | `0xC813` | `1C 01 05` | `1C 05` |
| 37 | `0x1FE4` | `0xC816` | `00 06 09 1F 01 16 01 04` | `00 09 1F 01 16 01 04` |
| 38 | `0x1FEC` | `0xC81E` | `1C 01 05` | `1C 05` |
| 39 | `0x1FEF` | `0xC821` | `00 06 0A A9 00 0C 01 03` | `00 0A A9 00 0C 01 03` |
| 40 | `0x1FF7` | `0xC829` | `1C 01 0A` | `1C 0A` |
| 41 | `0x1FFA` | `0xC82C` | `00 06 0B 1F 01 0F 01 05` | `00 0B 1F 01 0F 01 05` |
| 42 | `0x2002` | `0xC834` | `1C 01 0F` | `1C 0F` |
| 43 | `0x2005` | `0xC837` | `29 00` | `29` |
| 44 | `0x2007` | `0xC839` | `18 06 00 00 00 08 00 01` | `18 00 00 00 08 00 01` |
| 45 | `0x200F` | `0xC841` | `1C 01 0A` | `1C 0A` |
| 46 | `0x2012` | `0xC844` | `12 0B 00 0B 02 02 00 00 00 00 00 01 00` | `12 00 0B 02 02 00 00 00 00 00 01 00` |
| 47 | `0x201F` | `0xC851` | `13 01 00` | `13 00` |
| 48 | `0x2022` | `0xC854` | `1C 01 0A` | `1C 0A` |
| 49 | `0x2025` | `0xC857` | `00 06 0C A9 00 00 01 01` | `00 0C A9 00 00 01 01` |
| 50 | `0x202D` | `0xC85F` | `1C 01 05` | `1C 05` |
| 51 | `0x2030` | `0xC862` | `00 06 0D 1F 01 05 01 02` | `00 0D 1F 01 05 01 02` |
| 52 | `0x2038` | `0xC86A` | `1C 01 05` | `1C 05` |
| 53 | `0x203B` | `0xC86D` | `00 06 0E A9 00 02 01 01` | `00 0E A9 00 02 01 01` |
| 54 | `0x2043` | `0xC875` | `1C 01 05` | `1C 05` |
| 55 | `0x2046` | `0xC878` | `00 06 0F 1F 01 08 01 02` | `00 0F 1F 01 08 01 02` |
| 56 | `0x204E` | `0xC880` | `1C 01 05` | `1C 05` |
| 57 | `0x2051` | `0xC883` | `00 06 10 A9 00 02 01 01` | `00 10 A9 00 02 01 01` |
| 58 | `0x2059` | `0xC88B` | `1C 01 0F` | `1C 0F` |
| 59 | `0x205C` | `0xC88E` | `00 06 11 5B 02 00 01 00` | `00 11 5B 02 00 01 00` |
| 60 | `0x2064` | `0xC896` | `1E 04 00 01 00 14` | `1E 00 01 00 14` |
| 61 | `0x206A` | `0xC89C` | `04 04 02 00 16 01` | `04 02 00 16 01` |
| 62 | `0x2070` | `0xC8A2` | `29 00` | `29` |
| 63 | `0x2072` | `0xC8A4` | `2A 00` | `2A` |

### Event1 semantics and static flow

- Commands2,3,5,6 are opcode3 `expressionScript` action3. They write STATE_DATA's first 32-bit field: indices0 and3 receive 0; indices1 and2 receive 1. If a target value differs, the handler calls `Game::BetrayFunc(stateIndex,value)` before storing the new value. The state indices and values remain numeric; no general names are inferred. Handler ARMv6 `0x71BD8`, ARMv7 `0x703A0`.
- Command8 opcode37 tests EventFlag group2/bit22 expected clear with true target10. If clear, execution branches over command9. If set, it falls through to command9, which configures skip target63. The branch and user-skip destination are separate mechanisms.
- Commands11,32,46 are opcode18 selector11/mode2, targeting STATE_DATA indices0,2,0 respectively, with wait flag1. Each resolves the state's head-base and starts the YAS base-point animation; Script enters state18 and resumes when `yas::Animation::isPlayEnd()` releases the wait. Handler ARMv6 `0x746A0`, ARMv7 `0x72E64`.
- Commands30 and44 are opcode24 mapScrollScript, targeting STATE_DATA[2] and STATE_DATA[0] head-bases. Script enters state24; MapScrollFunc advances the view by 0.06 map-view units per eligible update pass and releases the script at the destination. Handler ARMv6 `0x73434`, ARMv7 `0x71C08`.
- Opcode0 messageScript submits these 17 numeric addEventText(field0,field1,field2,field3) tuples; localized strings and portrait/name resolution are not decoded:
  - command14: (0,1,1,0); command16: (1,2,2,5); command18: (0,3,1,2); command20: (1,4,2,5); command22: (0,5,1,0); command24: (1,6,2,5); command26: (0,7,1,0).
  - command35: (0,8,3,12); command37: (1,9,4,22); command39: (0,10,3,12); command41: (1,11,5,15).
  - command49: (0,12,1,0); command51: (1,13,2,5); command53: (0,14,1,2); command55: (1,15,2,8); command57: (0,16,1,2); command59: (2,17,0,0).
  The call order is `addEventText(cmd[+3],cmd[+1],signed(cmd[+6]),cmd[+4])`.
- Opcode28 occurs at 22 command positions. The configured wait values sum to 195; each is doubled by the native handler, so the total is **390 Script/EventCtrl wait-update passes**. Individual values: cmd10=40, cmd13=40; cmd15/17/19/21/23/25=10 each; cmd27=30; cmd31=20; cmd34=20; cmd36=10; cmd38=10; cmd40=20; cmd42=30; cmd45=20; cmd48=20; cmd50/52/54/56=10 each; cmd58=30. These are update passes, not wall-clock seconds or proven rendered frames. Handler ARMv6 `0x6F204`, ARMv7 `0x6DA08`.
- Command29 opcode31 requests BGM track2.
- Commands0 and60 are opcode30 `bgmFadeScript`, but both have gate byte+1 equal to zero. The handler acts only when that byte is exactly1; both commands are therefore no-ops, and their byte+3 values are ignored. Handler ARMv6 `0x6FC20`, ARMv7 `0x6E428`.
- Command61 opcode4 sets EventFlag group2/bit22 (operation1). The group2 flag mutation follows the native SaveData::Skip persistence tail; this confirms the persistence mechanism, not the current value in a real device preference store. Handler ARMv6 `0x71A34`, ARMv7 `0x701FC`.
- Commands1,4,7,12,28,33,43,47 and62 use the opcode41 shared cursor-advance path (ARMv6 `0x753FC`, ARMv7 `0x73BB8`). Command63 opcode42 ends the Script function (ARMv6 `0x7541C`, ARMv7 `0x73BD8`).

### Event1 branch interpretation

The first command is a gate0 BGM request and is a no-op. Commands2/3/5/6 assign the four STATE_DATA values described above. Command8 checks group2/bit22: the first clear-bit path branches to command10 and runs the script without configuring a skip target; the set-bit path falls into command9 and configures target63. The body then performs the three base-point YAS effects, two head-base map scrolls, 17 EventText submissions, BGM2, the configured waits, and finally sets group2/bit22 at command61 before ending at command63.

**Inferred, not named:** the two startup records test the same group2/bit22 flag, and event1 sets it at the end of the ordinary path. On a subsequent traversal, event0 can configure target5 and event1 target63, while the initial clear-bit path bypasses those skip configurations. This is consistent with a persistent completion/skip-enable marker, but its game-facing name is unknown.

## 3. Paired ARMv6/ARMv7 dispatch map

| Opcode | Handler | ARMv6 | ARMv7 |
|---:|---|---:|---:|
| 0 | messageScript | 0x70F0C | 0x6F6E0 |
| 2 | sentenceScript | 0x70E20 | 0x6F5FC |
| 3 | expressionScript | 0x71BD8 | 0x703A0 |
| 4 | flagScript | 0x71A34 | 0x701FC |
| 13 | forbiddenScript | 0x6FCA8 | 0x6E4B0 |
| 18 | effectScript | 0x746A0 | 0x72E64 |
| 24 | mapScrollScript | 0x73434 | 0x71C08 |
| 28 | waitScript | 0x6F204 | 0x6DA08 |
| 30 | bgmFadeScript | 0x6FC20 | 0x6E428 |
| 31 | bgmPlayScript | 0x6FBFC | 0x6E404 |
| 35 | skipGotoScript | 0x6F994 | 0x6E198 |
| 37 | ifScript | 0x74FF4 | 0x737AC |
| 41 | shared cursor advance | 0x753FC | 0x73BB8 |
| 42 | ScriptFuncEnd | 0x7541C | 0x73BD8 |

The dispatch tables are identical across the slices: Script::ScriptFunc is ARMv6 `0x75088`, ARMv7 `0x73840`.

## 4. Open evidence and next task

Open: stock loader reachability / actual reservation and execution of mode3 section7; live group2/bit22 value; real STATE_DATA and BASE_DATA records; actual user skip input; localized EventText text/portrait resources; YAS resource contents/presentation; live BGM availability and map-scroll path.

Next bounded task: diagnostic/counterfactual `map.dat` section8 event0/type0 (8 commands) and event7/type1 (32 commands). Preserve exact wire/native records, offsets, paired handlers, branch/cursor semantics and the same warning: control7 mode3 still does not reach these reconstructed records in the stock executable.
