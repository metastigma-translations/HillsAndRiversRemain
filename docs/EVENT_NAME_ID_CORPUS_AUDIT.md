# EventData DAT corpus join — name-ID lookup results

Last updated: 2026-12-12

## Scope and input hashes

This checkpoint joins the existing native-confirmed DAT nested-command parser, `EventText::addEventText()` argument construction, and the complete `Event::Map::getNameId()` dictionary. It does not re-open the marker/length/payload parser or the EventData four-word lifecycle.

Original bundle resources used:

| Resource | Size | SHA-256 |
|---|---:|---|
| `map.dat` | 105,397 | `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177` |
| `freemap.dat` | 329,995 | `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089` |
| `trial_map.dat` | 99,671 | `4a525f3b33e4b13f96411016e296b9fa6f31c619dfded0069dd3219c4c8be37c` |
| `tgs2009_map.dat` | 106,114 | `aff37299e0fa4bf6711b60a5853d0853b6f659a3532f9315bc77a3cba09630ca` |

The parser corpus contains 66 terminating sections, 548 event descriptors, 12,955 nested command records, 1,550 opcode-0 (`messageScript`) strings, and 605 opcode-1 (`generalMessageScript`) strings. Twelve additional mode-3/control-7-or-11 sections do not reach EventData parsing because of the already-documented native non-advancing prefix loop.

## 1. Which parsed sections have a proven runtime mode/map key

The lookup join only assigns a runtime tuple when the resource selector and section index are established by the current `MapData::readPackData()` / Game launch paths:

| Pack section | Runtime interpretation | Mode / mapIndex | EventData op0 count | op1 count |
|---|---|---:|---:|---:|
| `map.dat` 1–5 | Story stages 0–4 | `(0, section-1)` | 164 total | 0 |
| `map.dat` 10 | Story stage 9 (static path; earlier supplied sections 6–9 remain blocked) | `(0,9)` | 143 | 0 |
| `map.dat` 11 | fixed Tutorial pack entry | `(2,0)` | 13 | 0 |
| `freemap.dat` 1–40 | Free Map actual IDs 0–39 | `(1, section-1)` | 519 total | 597 |

Not joined to a live selector in this checkpoint:

- `map.dat` section 12 has no established current selector/launch path; section 13 is the fixed selector-4 branch, for which no normal mode-entry writer is established.
- `trial_map.dat` (325 opcode-0 records) and `tgs2009_map.dat` (352 opcode-0 plus 8 opcode-1 records) are present in the archive but are not selected by the current `MapData::readPackData()` resource switch. Their records remain archive-only here, not assigned a current `(mode,mapIndex)`.
- Epilogue selector 3 expects the separate no-extension `MapInfo` resource, absent from the reduced archive. No EventData corpus is assigned to it.
- Network selector 5 reads `freemap.dat`, but `getNameId()` receives mode 5 unchanged and has no registered mode-5 vectors. Do not silently use the Free Map mode-1 table for Network.

## 2. Opcode 0 — 839 records joined to registered lookup vectors

Of the 1,550 opcode-0 records, 839 belong to the proven Story, Tutorial, or Free Map runtime domains above: 320 in `map.dat` and 519 in `freemap.dat`. The exact per-record calculation uses:

```text
field0 = u8(cmd[3])
field1 = u8(cmd[1])
field2 = s8(cmd[6])
field3 = u8(cmd[4])
rawNameId = getNameId(mode, mapIndex, field2)
finalNameId = EventText::getName(field2, field1)  # includes the existing map overrides
```

Validation result across those 839 records:

- 838 nonnegative `field2` values index a registered vector successfully.
- 1 record has `field2 = -1`; native `getNameId()` returns the no-name sentinel `-1` before vector lookup.
- No nonnegative `field2` index is outside its selected name-ID vector.
- The 711 remaining opcode-0 records are archive-only/unmapped by current selector evidence: 34 in `map.dat` sections 12–13, 325 in `trial_map.dat`, and 352 in `tgs2009_map.dat`.

The one negative-index record is `freemap.dat`, one-based section 37 / Free Map ID 36, event 1, nested subrecord 29. Its file byte offset is `0x4A7E4`; command bytes are `00 7A 5B 02 1E 01 FF`. The signed byte at command `+6` is -1, so `getNameId()` returns -1 without accessing `(1,36)` vector storage.

### 2.1 Raw and post-override name-ID distributions

| Raw `getNameId()` result | Count | Final `getName()` result | Count |
|---:|---:|---:|---:|
| -1 | 377 | -1 | 377 |
| 0 | 112 | 0 | 112 |
| 1 | 47 | 1 | 47 |
| 2 | 22 | 2 | 22 |
| 3 | 51 | 3 | 51 |
| 4 | 42 | 4 | 42 |
| 5 | 31 | 5 | 31 |
| 6 | 51 | 6 | 51 |
| 7 | 52 | 7 | 49 |
| 8 | 21 | 8 | 19 |
| 9 | 3 | 9 | 3 |
| 10 | 15 | 10 | 12 |
| 11 | 11 | 11 | 9 |
| 12 | 4 | 12 | 4 |
| — | — | 13 | 3 |
| — | — | 14 | 3 |
| — | — | 15 | 4 |

The post-lookup override counts are exactly:

| EventText mapIndex | Native condition | Raw → final | Records |
|---:|---|---:|---:|
| 9 | raw ID 7 / 10 / 8 | 7→13 / 10→14 / 8→15 | 3 / 3 / 2 |
| 31 | EventData field1 is 115 or 113 | raw ID 11→15 | 2 |

No other override changes the 839 joined opcode-0 records.

### 2.2 Face-atlas branch reached by the resolved IDs

Using the final post-override ID passed to `getFaceCoord(field3,nameId)`, the 839 records divide into:

| Result | Records |
|---|---:|
| no name (`nameId = -1`) | 377 |
| low-name branch (`0..6`) | 356 |
| high-name grid branch (`>6`) | 106 |

All 356 low-name records in this corpus produce nonnegative `delta = field3 - offsetByNameId[nameId]`; the signed-negative arithmetic capability remains a code-level edge case but is not exercised by these 356 records.

## 3. Opcode 1 — 24 fully resolved, 573 runtime-variable, 8 archive-only

Opcode 1 uses the active state selected by unsigned `cmd[4]` and obtains `generalId` from `STATE_DATA[state] +0x14`. The native call arguments are:

```text
field0 = u8(cmd[3])
field1 = u8(cmd[1]) + generalId
field2 = generalId + 1
field3 = u8(cmd[6 + generalId]) + generalOffset[generalId]
```

The `generalOffset` array is `[0,5,10,15,24,29,34,20,21,22,23,22]`. The marker-plus-payload `std::string` is 13 bytes for all 605 opcode-1 records; the signed payload-length byte is excluded.

### 3.1 Free Map section 33 / actual ID 32 — the 24 fully resolved records

This section's SetRegulation header has bit `0x02` set (`section[11] = 0x07`). It copies section bytes 3–6 into the four `STATE_DATA +0x14` values: `[6,4,2,3]`. The opcode-1 commands in this section select only state 0 and state 1, so their `generalId` values are concretely 6 and 4. The selected name-ID vector is `(mode=1,mapIndex=32)`, length 12.

| File offset | Event | Nested index | State | gID | Command bytes (hex) | EventData fields `(f0,f1,f2,f3)` | Vector index / length | Raw/final name ID |
|---:|---:|---:|---:|---:|---|---|---:|---:|
| `0x43138` | 5 | 9 | 0 | 6 | `018aa900000102020204020202` | `(0,144,7,36)` | `7 / 12` | 6 |
| `0x43169` | 5 | 17 | 0 | 6 | `018aa900000104040202020202` | `(0,144,7,36)` | `7 / 12` | 6 |
| `0x4319D` | 5 | 26 | 0 | 6 | `018aa900000102020204020202` | `(0,144,7,36)` | `7 / 12` | 6 |
| `0x4321A` | 6 | 9 | 0 | 6 | `018aa900000102020204020202` | `(0,144,7,36)` | `7 / 12` | 6 |
| `0x4324B` | 6 | 17 | 0 | 6 | `018aa900000104040202020202` | `(0,144,7,36)` | `7 / 12` | 6 |
| `0x4327F` | 6 | 26 | 0 | 6 | `018aa900000102020204020202` | `(0,144,7,36)` | `7 / 12` | 6 |
| `0x4335F` | 8 | 9 | 1 | 4 | `018aa900010102020204020202` | `(0,142,5,26)` | `5 / 12` | 4 |
| `0x43390` | 8 | 17 | 1 | 4 | `018aa900010104040202020202` | `(0,142,5,26)` | `5 / 12` | 4 |
| `0x433C4` | 8 | 26 | 1 | 4 | `018aa900010102020204020202` | `(0,142,5,26)` | `5 / 12` | 4 |
| `0x43441` | 9 | 9 | 1 | 4 | `018aa900010102020204020202` | `(0,142,5,26)` | `5 / 12` | 4 |
| `0x43472` | 9 | 17 | 1 | 4 | `018aa900010104040202020202` | `(0,142,5,26)` | `5 / 12` | 4 |
| `0x434A6` | 9 | 26 | 1 | 4 | `018aa900010102020204020202` | `(0,142,5,26)` | `5 / 12` | 4 |
| `0x435D3` | 12 | 9 | 0 | 6 | `018aa900000102020204020202` | `(0,144,7,36)` | `7 / 12` | 6 |
| `0x43604` | 12 | 17 | 0 | 6 | `018aa900000104040202020202` | `(0,144,7,36)` | `7 / 12` | 6 |
| `0x43638` | 12 | 26 | 0 | 6 | `018aa900000102020204020202` | `(0,144,7,36)` | `7 / 12` | 6 |
| `0x436B5` | 13 | 9 | 1 | 4 | `018aa900010102020204020202` | `(0,142,5,26)` | `5 / 12` | 4 |
| `0x436E6` | 13 | 17 | 1 | 4 | `018aa900010104040202020202` | `(0,142,5,26)` | `5 / 12` | 4 |
| `0x4371A` | 13 | 26 | 1 | 4 | `018aa900010102020204020202` | `(0,142,5,26)` | `5 / 12` | 4 |
| `0x43797` | 14 | 9 | 0 | 6 | `018aa900000102020204020202` | `(0,144,7,36)` | `7 / 12` | 6 |
| `0x437C8` | 14 | 17 | 0 | 6 | `018aa900000104040202020202` | `(0,144,7,36)` | `7 / 12` | 6 |
| `0x437FC` | 14 | 26 | 0 | 6 | `018aa900000102020204020202` | `(0,144,7,36)` | `7 / 12` | 6 |
| `0x43879` | 15 | 9 | 1 | 4 | `018aa900010102020204020202` | `(0,142,5,26)` | `5 / 12` | 4 |
| `0x438AA` | 15 | 17 | 1 | 4 | `018aa900010104040202020202` | `(0,142,5,26)` | `5 / 12` | 4 |
| `0x438DE` | 15 | 26 | 1 | 4 | `018aa900010102020204020202` | `(0,142,5,26)` | `5 / 12` | 4 |

All 24 are in-range lookups and have no `getName()` override. Their low-name face coordinate resolves identically to grid cell `(x=0,y=1)` after applying the name-specific offset: `36 - 34 = 2` for name ID 6 and `26 - 24 = 2` for name ID 4.

### 3.2 The other 573 Free Map opcode-1 records depend on the selected FreeModeData generals

Only the section33 group above has SetRegulation bit `0x02` among the Free Map sections containing opcode-1. For the other 573 records, the section header does not overwrite `STATE_DATA +0x14`; `startFreeGame()` copies the four selected general IDs from `FreeModeData +0x10`, whose values are assembled from the TeamConfig selection. Those are runtime inputs, not values encoded in these nested command strings.

For these 573 records the exact join is therefore symbolic but complete:

```text
g = selected STATE_DATA[stateIndex].generalId
field1 = cmd[1] + g
field2 = g + 1
field3 = cmd[6 + g] + generalOffset[g]

# These mode-1 vectors are the common 12-entry sequence for all map IDs
# that actually contain opcode-1 records (none are map IDs 29 or 31).
rawNameId = g                    if 0 <= g <= 10
rawNameId = -1                   if g == -1
rawNameId = invalid vector index if g >= 11
```

The 13-byte resulting command string only contains `cmd[6+g]` for `0 <= g <= 6`. For `g >= 7`, the fourth EventData argument reads beyond the string's logical length; the native handler has no local string bounds check. `generalOffset[g]` is a 12-word table, so its independent index is also invalid outside 0–11. The actual chosen gID for each of these records cannot be replaced with a constant without a concrete TeamConfig/FreeModeData selection.

Two already-known `getName()` override families are conditional on that selected gID:

- Free Map ID 7 has one opcode-1 command whose `cmd[1]` is 11; if the selected gID is 4 or 6, `field1` becomes 15 or 17 and the native override forces name ID 17.
- Free Map ID 9 has 13 opcode-1 records; if the selected gID produces raw name ID 7, 10 or 8, `getName()` remaps the result to 13, 14 or 15 respectively.

Free Map ID 8 has no opcode-1 command whose `cmd[1] + g` can meet its 8/6 override for `g` in 0–10. No opcode-1 records occur on map IDs 29 or 31, so their special overrides do not affect this corpus.

### 3.3 Archive-only TGS section 13

`tgs2009_map.dat` section 13 contains eight opcode-1 records. Its SetRegulation bit `0x02` seeds general IDs `[0,10,9,8]`; two commands select each state. The two state-0 records use a valid `cmd[6]` access. The six records for states 1–3 attempt `cmd[16]`, `cmd[15]`, or `cmd[14]` from a 13-byte resulting string, beyond its logical extent. This matches the already documented native read/code mismatch. These eight records are archive-only here and are not assigned a current `MapData::readPackData()` mode/map key.

## 4. Network selector 5 reaches EventText but has no registered lookup keys



Network uses the same freemap.dat resource but sets Game +0xA7E4 = 5. The selector is forwarded unchanged to EventText. In both ARM slices, Game::GameScene() (V7 0x387C8 / V6 0x3998C) allows selector 5 past the updateDialog() early-return and calls Script::EventCtrl() unless Game process is 8. EventCtrl executes ScriptFunc; opcode 0 and opcode 1 handlers both call Game::addEventText(). The adapter forwards mode 5 and the selected map ID to EventText::show(), and EventText::add()/change() resolve the message/name dictionaries. See EVENT_TEXT_DATA_LIFECYCLE_NOTES.md section 11.



The Event::Map constructor initializes both the name-ID vector table and the Event::Data message table, then calls the Story 0–9, Free Map, Tutorial and Epilogue creators; there is no mode-5 registration. For selector 5, getMessageId() and getNameId() form direct key (5,mapId) and call the corresponding unordered_map::at(). No Free Map (1,99) fallback is selected. EventText::show() itself calls getMessage(100), so a negative name selector does not bypass the missing message-table key.



This proves a static missing-key lookup hazard on the common Network EventText path. It does not constitute a live network capture or observed exception, and it does not prove that every map/session triggers a message command. The 519 freemap opcode-0 and 597 freemap opcode-1 records in this report remain joined under Free Map selector 1 only. They are not resolved as Network mode 5.



Do not normalize selector 5 to 1, use (1,99), or claim the Free Map vectors resolve Network records.

## 5. Remaining proof boundary

Completed: all 839 opcode-0 records in the proven runtime domains are joined to exact vector results and post-lookup overrides; all 24 records with map-seeded opcode-1 general IDs are fully resolved; the other 573 runtime opcode-1 records have exact formulas and their only missing inputs are the user-selected FreeModeData general IDs. The eight TGS archive opcode-1 records are classified with their proven seed values and out-of-string reads.

Next: if required, trace which actual Network freemap sections and EventData predicates can dispatch opcode 0/1, then validate the missing-key path in a live runtime capture. Do not reparse or rename the DAT records, re-extract the name-ID vectors, rejoin Free Map records under selector 5, or repeat the face-coordinate arithmetic.

Static data/code evidence only; this report does not claim a live Network or Free Map dialogue capture.
