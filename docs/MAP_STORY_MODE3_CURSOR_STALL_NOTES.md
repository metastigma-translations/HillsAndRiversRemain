# Story map.dat sections 6–9 — mode-3 counter stall, advancing byte cursor and independent MapData flags

Date: 2026-12-15

## Source identity and scope

- Original project ZIP SHA-256: a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62.
- Original universal Mach-O SHA-256: fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de.
- Extracted map.dat SHA-256: b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177 (105,397 bytes, 13 sections).
- Every instruction address below was checked against the paired ARMv6/ARMv7 disassemblies of that original Mach-O. Raw section bytes and per-section hashes were read from the ZIP entry.
- This note records static binary/data behavior. It does not claim a live device capture, a specific crash, or a deterministic exception after an out-of-range string access.

## 1. Independent fields in the Story loader

| Value | Producer / copy route | Consumer and role |
|---|---|---|
| Game +0xA7E4 | Story launch selector is 0 | Copied to temporary MapData +0x00; MapData::readPackData() chooses the resource pack. Selector 0 chooses map.dat. |
| Game +0xA7E0 | Story stage cursor is zero-based 0–9 | Copied to MapData +0x04; passed as the zero-based section index to FileManager::ReadBuffPackData. Story stage index 5 selects one-based section 6. |
| Game +0xA828 byte → MapData +0x10 byte | FreeModeData-derived optional-scan flag; Game::LoadMapData copies it as a byte | Controls a separate optional pre-scan in MapData::LoadMapData(bool), from section offset 31 to 0x589. It does not select prefix mode 3. |
| section[dataEnd] | Raw final control byte after the 100 BASE_DATA records and two skipped spans | Low 2 bits select the prefix parser branch; all 8 bits supply the loop-counter bound. The four Story sections here have 0x07 or 0x0B: both select mode 3, with bounds 7 or 11. |

The byte at section +0x0B is another independent header field. MapData::SetRegulation stores it in the bitfield at MapData +0x50A0; bit 0 clears MapData byte +0x10. It is not the final parser control byte at dataEnd.

### 1.1 Story path and the optional-scan gate

The fresh Story path selects Game +0xA7E4 = 0 and initializes Game +0xA7E0 = 0. Game::initState() then clears Game +0xA828 whenever the selector at Game +0xA7E4 is neither 1 nor 5. Selector 0 therefore clears the optional-scan flag before map loading.

Paired Game::initState() instructions:

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Function entry | 0x1C544 | 0x1B8D4 |
| Load/test selector Game +0xA7E4 | 0x1C554–0x1C55C | 0x1B8E0–0x1B8EC |
| Compare against 5 if not 1 | 0x1C560 | 0x1B8F0 |
| Load byte-field offset 0xA828 | literal/load at 0x1C5A0 / 0x1C568 | 0x1B8F4 |
| Zero value and conditional byte store | 0x1C564–0x1C56C | 0x1B8F8–0x1B8FC |

Thus Story selector 0 reaches Game::LoadMapData with Game +0xA828 = 0. That byte is copied to MapData +0x10; SetRegulation may also clear it when header byte +0x0B has bit 0 set. The optional scan is skipped for the ordinary Story selector-0 path. This does not bypass the separate prefix parser.

### 1.2 Game → temporary MapData field copies

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Game::LoadMapData(bool) entry | 0x38BA4 | 0x37A7C |
| Game +0xA7E4 → MapData +0x00 | 0x38C7C–0x38C8C | 0x37B54–0x37B64 |
| Game +0xA7E0 → MapData +0x04 | 0x38C9C–0x38CA4 | 0x37B74–0x37B7C |
| Game +0xA7EC → MapData +0x0C | 0x38CA8–0x38CB0 | 0x37B80–0x37B88 |
| byte Game +0xA828 → MapData +0x10 | 0x38CB4–0x38CC0 | 0x37B8C–0x37B98 |
| Game +0xA84C → MapData +0x1C | 0x38CC4–0x38CD0 | 0x37B9C–0x37BAC |
| call MapData::LoadMapData(bool) | 0x38D04 | 0x37BDC |

Story GameStart(bool) calls initState() and then Game::LoadMapData(true) with literal 1:

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| GameStart(bool) entry | 0x39064 | 0x37F10 |
| call initState() | 0x3907C | 0x37F28 |
| set bool argument to 1 | 0x39084 | 0x37F30 |
| call LoadMapData(true) | 0x39088 | 0x37F34 |

### 1.3 Header byte +0x0B and optional scan

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| MapData::SetRegulation entry | 0x6D158 | 0x6B994 |
| Read signed byte section +0x0B | 0x6D354 | 0x6BB98 |
| Test bit 0 | 0x6D360 | 0x6BBA0 |
| Store raw unsigned header byte at MapData +0x50A0 | 0x6D364 | 0x6BBAC |
| Clear MapData +0x10 when bit 0 is set | 0x6D36C–0x6D370 | 0x6BBA8–0x6BBB0 |

For map.dat sections 6–9, raw header byte +0x0B is 0x06. Its bit 0 is clear, so SetRegulation does not clear the optional-scan flag. The Story path has already set the incoming flag to zero in Game::initState.

MapData::LoadMapData(bool) checks bool and then MapData +0x10 before the optional scan:

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| call SetRegulation | 0x6DC24 | 0x6C454 |
| check bool argument | 0x6DC28–0x6DC30 | 0x6C45C–0x6C460 |
| read MapData +0x10 | 0x6DD20 | 0x6C554 |
| compare flag with zero | 0x6DD28 | 0x6C55C |
| zero-flag branch that skips scan | 0x6DD2C → 0x6DFD4 | 0x6C560 → 0x6C810 |
| initialize optional scan at section offset 31 | 0x6DD30 onward | 0x6C564 onward |

The optional scan branch starts its string cursor at section offset 31 and scans a fixed range ending before 0x589. It is independent of the final control byte at dataEnd, which is read later.

## 2. Section framing and actual control bytes

The indexed pack reader copies a half-open range [start,end) into a local section string. The 14-byte BASE_DATA record area ends at relative offset 0x597. Dimensions are read from bytes 0x597 and 0x598; two 450-byte spans are skipped. The parser-control location is:

dataEnd = 0x59B + 4 × (u8[0x597] × u8[0x598])

The parser reads the signed control byte at dataEnd, masks its low two bits for the mode, masks all eight bits for the bound, and sets the prefix cursor to dataEnd+1.

| map.dat section (1-based) | File range [start,end) | Section length | Grid | dataEnd | Raw control | Mode (= control & 3) | Bound | Prefix start |
|---:|---|---:|---:|---:|---:|---:|---:|---:|
| 6 | [0x8395, 0xA832) | 9,373 (0x249D) | 21×21 | 0xC7F | 0x07 | 3 | 7 | 0xC80 |
| 7 | [0xA832, 0xCE52) | 9,760 (0x2620) | 21×21 | 0xC7F | 0x07 | 3 | 7 | 0xC80 |
| 8 | [0xCE52, 0xF891) | 10,815 (0x2A3F) | 30×30 | 0x13AB | 0x07 | 3 | 7 | 0x13AC |
| 9 | [0xF891, 0x12767) | 11,990 (0x2ED6) | 30×30 | 0x13AB | 0x0B | 3 | 11 | 0x13AC |

The 15×15 formula result 0x91F/0x920 does not apply to these records.

## 3. Exact native mode-3 counter and cursor behavior

The native mode-3 loop reads three length-prefixed entries per iteration. Each entry is one unsigned length byte followed by that many bytes; the cursor update is cursor = cursor + 1 + length.

The loop state is held in distinct stack slots:

| State | Stack location | ARMv6 setup | ARMv7 setup |
|---|---|---:|---:|
| Prefix progress counter | sp+0x08 | 0x6E83C initialized to 0 | 0x6D078 initialized to 0 |
| Full unsigned control bound | sp+0xF8 | 0x6E848 store | 0x6D088 store |
| Mode selector (low two bits) | sp+0x44 | 0x6E844/0x6E84C | 0x6D07C/0x6D084 |
| Prefix byte cursor | sp+0x30 | 0x6E81C/0x6E824 | 0x6D058/0x6D060 |
| SjLj cleanup/unwind state | sp+0x16C | separate stores | separate stores |

Do not label sp+0x16C as the prefix counter. It is updated around string operations and unwind cleanup, while the actual loop comparison reads sp+0x08.

### 3.1 Loop condition

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Loop comparison entry | 0x6E870 | 0x6D0AC |
| Load progress counter [sp+0x08] | 0x6E870 | 0x6D0AC |
| Load unsigned bound [sp+0xF8] | 0x6E874 | 0x6D0B0 |
| Compare counter against bound | 0x6E878 | 0x6D0B4 |
| Continue if counter < bound | 0x6E87C → 0x6E858 | 0x6D0B8 → 0x6D094 |
| Exit prefix loop when counter >= bound | 0x6E880 | 0x6D0BC |

### 3.2 Three-entry mode-3 update

For every successful three-entry group:

1. First entry: read its length byte, advance the byte cursor by length+1, and increment the progress counter by one.
2. Second entry: read its length byte and advance the byte cursor by length+1, but overwrite the progress counter with literal 2.
3. Third entry: read its length byte, advance the byte cursor by length+1, and increment the overwritten progress counter to 3.
4. Branch back to the loop comparison.

The first group starts from zero and leaves the counter at 3. Every subsequent group also leaves the counter at 3. Its intermediate first-entry value is 4, but the second entry resets it to 2 before the third entry increments it back to 3. The progress condition can therefore never satisfy bounds 7 or 11.

Paired instruction PCs:

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Compare mode against 1 | 0x6EB08 | 0x6D318 |
| Second-entry path | 0x6EB18–0x6EB20 | 0x6D334–0x6D33C |
| Reset progress counter to 2 | 0x6EB40 / 0x6EB4C | 0x6D358 / 0x6D364 |
| Third-entry progress increment | 0x6EB78 / 0x6EB80 | 0x6D394 / 0x6D39C |
| Branch back to loop comparison | 0x6EB84 → 0x6E870 | 0x6D3A0 → 0x6D0AC |

Important precision: the progress counter stalls at 3, but the byte cursor does not stall. It advances across all three variable-length entries on every pass.

## 4. Prefix bytes from the four actual map.dat sections

The following trace replays the native length-byte cursor arithmetic from the section's payload start. It uses the actual raw bytes and shows the first two complete three-entry groups:

| Section | Iteration | Entry 1 (offset,length → next) | Entry 2 | Entry 3 | Cursor after group |
|---:|---:|---|---|---|---:|
| 6 | 1 | 0xC80, 0 → 0xC81 | 0xC81, 12 → 0xC8E | 0xC8E, 6 → 0xC95 | 0xC95 |
| 6 | 2 | 0xC95, 12 → 0xCA2 | 0xCA2, 8 → 0xCAB | 0xCAB, 8 → 0xCB4 | 0xCB4 |
| 7 | 1 | 0xC80, 0 → 0xC81 | 0xC81, 6 → 0xC88 | 0xC88, 8 → 0xC91 | 0xC91 |
| 7 | 2 | 0xC91, 12 → 0xC9E | 0xC9E, 14 → 0xCAD | 0xCAD, 8 → 0xCB6 | 0xCB6 |
| 8 | 1 | 0x13AC, 0 → 0x13AD | 0x13AD, 8 → 0x13B6 | 0x13B6, 10 → 0x13C1 | 0x13C1 |
| 8 | 2 | 0x13C1, 6 → 0x13C8 | 0x13C8, 6 → 0x13CF | 0x13CF, 4 → 0x13D4 | 0x13D4 |
| 9 | 1 | 0x13AC, 0 → 0x13AD | 0x13AD, 8 → 0x13B6 | 0x13B6, 8 → 0x13BF | 0x13BF |
| 9 | 2 | 0x13BF, 14 → 0x13CE | 0x13CE, 6 → 0x13D5 | 0x13D5, 6 → 0x13DC | 0x13DC |

## 5. First prefix index beyond each section string

Since the progress counter never reaches the control bound, the length-byte cursor continues through the section contents. A bounded replay of the actual section bytes identifies where the next string index first becomes greater than the section size:

| Section | Counter bound | Section size | First index strictly greater than size | Delta | Loop iteration / entry | Length-byte reads before that request |
|---:|---:|---:|---:|---:|---|---:|
| 6 | 7 | 0x249D | 0x249E | +1 | 200 / entry 2 | 598 (one request was exactly at size) |
| 7 | 7 | 0x2620 | 0x268F | +0x6F | 244 / entry 3 | 731 |
| 8 | 7 | 0x2A3F | 0x2AAE | +0x6F | 214 / entry 3 | 641 |
| 9 | 11 | 0x2ED6 | 0x2EEB | +0x15 | 193 / entry 3 | 578 |

For section 6 the cursor first reaches exactly the string size at iteration 200, entry 1. The bounded replay treats the size position as the string terminator (zero length); the next request is the first index strictly beyond the string. This is a static byte/cursor calculation, not a claim about a particular runtime exception or returned value for an out-of-range access. Sections 7–9 first request an index already greater than the section size.

No explicit prefix-loop exit or recovery branch was found for these bounds. The progress condition remains unmet; once the next index exceeds the local string size, the normal in-bounds prefix parse has ended. The downstream 256 signed-BE16 reads and Script::LoadMapEvent are not reached by a valid in-bounds prefix parse. Do not infer the result of the invalid native string access.

## 6. Cross-pack comparison

Corresponding sections 6–9 were extracted from all three supplied scenario packs:

| Pack | Whole-pack SHA-256 | Section 6 control / SHA | Section 7 control / SHA | Section 8 control / SHA | Section 9 control / SHA |
|---|---|---|---|---|---|
| map.dat | b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177 | 0x07 / 331ce123ab9574278836bfb67d41aa215011242beb27db0d96358c8479a08ae1 | 0x07 / a99c8b44a3ebb4859be2f5acd5c5cd76817273928bc3e73f77c617b6c9c89f86 | 0x07 / 275d73552caa906fae57a37b4db0531a40c6f1ac87de8f7a40e5107b2d43af57 | 0x0B / 8dee6e11cdfa21e32f93bb91c75916d32fa75bff53390cafdafddf719a93907f |
| trial_map.dat | 4a525f3b33e4b13f96411016e296b9fa6f31c619dfded0069dd3219c4c8be37c | same as map.dat | same as map.dat | same as map.dat | 0x0B / 61d057d3b45e1a614df48d1e1aac4f3e443f63ab781720648152b285d6539a6e |
| tgs2009_map.dat | aff37299e0fa4bf6711b60a5853d0853b6f659a3532f9315bc77a3cba09630ca | same as map.dat | same as map.dat | same as map.dat | 0x0B / 61d057d3b45e1a614df48d1e1aac4f3e443f63ab781720648152b285d6539a6e |

Sections 6–8 are byte-identical across all three packs. Section 9 differs in map.dat, but has the same size, dimensions, dataEnd, control byte 0x0B and first strictly out-of-range cursor index 0x2EEB in all three packs. The pack comparison therefore does not identify a simple one-file corruption that explains the mode-3 counter behavior.

For all four corresponding sections in all three packs, the bounded cursor replay reaches the same first strictly out-of-range indices/iterations listed above.

## 7. Result and safe boundary

- Story index 5–8 selects one-based map.dat sections 6–9 respectively.
- Their control bytes 0x07/0x07/0x07/0x0B all select prefix mode 3 and bounds 7/7/7/11.
- The counter is initialized to zero, then after the first group becomes 3; every completed subsequent mode-3 group also ends at 3.
- The byte cursor advances by each entry's length+1 and eventually requests an index beyond the section string. It is therefore inaccurate to say that the cursor does not advance; the progress counter is what stalls.
- The optional MapData+0x10 scan is a separate field and is disabled by the Story selector-0 initialization. It is not the mode-3 parser selector.
- The 256 signed-BE16 reads and Script::LoadMapEvent are after the prefix loop; there is no valid counter exit for these four records.
- This is a static parser/data incompatibility or native progression blocker in the supplied executable/data pair. No compatibility patch or forced fallback is justified by this evidence alone.

## 8. Reproduction

The original ZIP was extracted from the project Library. The universal Mach-O hash was checked against the retained source manifest. The four map.dat section boundaries were read from the big-endian section offset table; section dimensions, header byte +0x0B, control byte at dataEnd, prefix bytes and raw section hashes were read directly from the extracted pack. The length-byte cursor replay was performed independently for the corresponding sections 6–9 of map.dat, trial_map.dat and tgs2009_map.dat. Both ARM disassemblies were checked for the counter setup, low-bit mode selector, unsigned bound, cursor slot, loop compare, per-entry cursor additions, counter reset and branch back to the loop condition.


## 9. Mode-3/control-3 terminating baseline and exact section-9 payload difference

A terminating mode-3 control case exists in section 2 of each of the three scenario packs. It has the same 21×21 dimensions and dataEnd 0xC7F as sections 6–7, but its final control byte is 0x03. Thus the low bits still select mode 3, while the full counter bound is exactly 3.

| Pack | Section | Section length | Section SHA-256 | dataEnd | Control | First three prefix entries | Cursor after prefix |
|---|---:|---:|---|---:|---:|---|---:|
| map.dat | 2 | 6,108 (0x17DC) | 9627b42d2d2068a5d66d20740c9337a9280bfb76c10def6c48729a10398bc377 | 0xC7F | 0x03 | (0xC80,len 0), (0xC81,len 6), (0xC88,len 12) | 0xC95 |
| trial_map.dat | 2 | 6,108 (0x17DC) | same | 0xC7F | 0x03 | same | 0xC95 |
| tgs2009_map.dat | 2 | 6,108 (0x17DC) | same | 0xC7F | 0x03 | same | 0xC95 |

For this control case the counter follows 0 → 1 → 2 → 3 and reaches the bound 3 after one three-entry group. The subsequent 256 chained signed-BE16 reads complete within the section; the final cursor is 0x14A3, still below the 0x17DC section length. This confirms that the mode-3 branch can terminate when its bound is 3. The failure in sections 6–9 is specifically the mismatch between this same counter update and larger bounds 7/11.

### 9.1 Section 9 differs in two payload bytes only

A byte-by-byte comparison of section 9 across the three scenario packs found exactly two differing positions between map.dat and the other two packs. trial_map.dat and tgs2009_map.dat are byte-identical for this section.

| Relative section offset | map.dat | trial_map.dat / tgs2009_map.dat | Role in prefix trace |
|---:|---:|---:|---|
| 0x2734 | 0x08 | 0x19 | Payload byte |
| 0x2735 | 0x06 | 0x13 | Payload byte |

Both bytes lie inside the same 28-byte entry payload: the length byte is at 0x2723 and equals 0x1C in all three packs; its payload occupies 0x2724–0x273F. The changed bytes are therefore not prefix length bytes and do not alter the mode-3 cursor path. The section length, 30×30 dimensions, dataEnd 0x13AB, control byte 0x0B, all prefix length bytes, and the first beyond-section index 0x2EEB remain identical.

No semantic name is assigned to these two changed payload bytes. They are retained as an opaque payload difference, not a parser-mode/version marker.

### 9.2 Exact pack-name literal scan in the universal Mach-O

A byte scan of the entire original universal Mach-O found the exact literal map.dat four times (two occurrences in each architecture slice) and freemap.dat twice (one per slice). It found zero exact occurrences of trial_map.dat or tgs2009_map.dat. This is a bounded negative string result, not proof that a filename can never be composed dynamically; however, no direct literal-selection path for those two additional packs is established by the retained binary.

The three-pack section comparison remains useful for isolating archive data differences, but trial_map.dat and tgs2009_map.dat should not be treated as proven runtime inputs for this executable.


## 10. Prefix payload consumer boundary

A separate paired disassembly audit now confirms that the mode-3 prefix loop reads only each entry's one-byte length prefix and advances the cursor by `1 + length`; it does not read or decode the payload body. After a valid prefix exit, the next consumers are the chained 256 signed-BE16 map-cell reads and then `Script::LoadMapEvent`, called with the post-grid cursor. That Script call is not supplied any of the prefix entry starts. The record schema and semantic owner therefore remain unknown; no "event script" or other type label is assigned.

Section 9 group 150 entry 2 is the 28-byte span at length byte 0x2723, payload 0x2724–0x273F:
`01 0F 00 06 12 A9 00 14 01 07 1C 01 0F 18 06 FF 08 06 08 00 01 1C 01 0A 29 00 12 0B`.
The two pack-difference bytes at 0x2734/0x2735 are payload bytes (map.dat `08 06`; trial_map.dat/tgs2009_map.dat `19 13`); the length byte remains 0x1C. Full paired instruction PCs and the strict evidence boundary: `docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md`.


## 12. Full native caller census — no direct MapData/Script event-loader bypass

The paired executable disassembly was searched for direct branch-and-link references to the three loader symbols. Each has one direct in-image caller in each architecture slice:

| Edge | ARMv7 callsite | ARMv7 target | ARMv6 callsite | ARMv6 target |
|---|---:|---:|---:|---:|
| GameStart(bool) → Scene::Game::LoadMapData(bool) | 0x37F34 | 0x37A7C | 0x39088 | 0x38BA4 |
| Scene::Game::LoadMapData(bool) → MapData::LoadMapData(bool) | 0x37BDC | 0x6C1E4 | 0x38D04 | 0x6D9B0 |
| MapData::LoadMapData(bool) → Script::LoadMapEvent(std::string const&,int) | 0x6D0F0 | 0x118440 | 0x6E8B4 | 0x119455 |

The symbol addresses in the final row are the disassembly labels for the corresponding Script::LoadMapEvent entry; the addresses above the arrow are the unique direct BL callsites.

### Consequence for sections 6–9

The only in-image direct route from the ordinary Game map loader into MapData::LoadMapData passes through the common prefix parser. Within that function, Script::LoadMapEvent is called only after:
1. the prefix loop has exited;
2. the 256 chained signed-BE16 cursor reads have completed;
3. the event-count byte has been read and the parser reaches its descriptor/event handling path.

The disassembly contains no second direct caller of MapData::LoadMapData and no second direct caller of Script::LoadMapEvent that could feed these section records into the Script queue while bypassing the stalled prefix loop. This is a direct-callsite census, not proof about arbitrary external code, runtime memory patching or indirect control flow outside the supplied image.

For raw control bytes 0x07/0x0B, the mode-3 counter invariant remains independent of all returned prefix length bytes: each completed triple leaves the counter at3. Even when the unchecked string access happens to return a byte and execution continues, that byte updates only the string cursor; it cannot raise the progress counter to bounds7/11. Therefore no valid in-bounds prefix exit or alternate direct loader route is present in the supplied stock executable/data pair.

### Keep the two recovered representations separate

- **Native execution evidence:** the progress counter remains3 against bound7/11; the byte cursor continues; the first out-of-logical-string index and subsequent heap behavior are separately documented above. A valid event directory is not delivered to Script by this path.
- **Diagnostic format reconstruction:** docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md consumes exactly7/11 name-prefix entries, reconstructs the intended 256-delta table and event directory, and validates exact section-end consumption. This is strong evidence for the intended resource layout, but it does not create a second runtime loader or make those event bodies natively reachable.
- **Live evidence:** no original iOS process/LLDB capture is included here. Do not claim that a particular invalid heap byte, exception, crash, watchdog, or event execution occurred.

The literal resource scan separately establishes map.dat as the only scenario-map filename directly present in both binary slices; the trial/tgs packs remain comparison fixtures unless a dynamic resource-selection path is independently found.

## 11. Correction — mode-3 control is the exact name-prefix count

The earlier interpretation of section 9 group 150 entry 2 as an opaque prefix record is withdrawn. The native mode-3 loop stalls its progress counter at 3 and consequently reads later event bytes as if they were more prefix entries. A bounded diagnostic parse that consumes exactly the control byte's number of length-prefixed entries yields CP932-compatible Japanese speaker/name strings, then 256 chained signed-BE16 cursor reads, then a complete event directory ending exactly at section end.

The confirmed name tables, cursor/event offsets, exact-end results across sections 6–9 and all three pack variants, and the recovered section-9 opcode-24 map-scroll coordinate difference are in `docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md`. This supersedes the earlier "opaque payload" statement in section 10.
