# Map ID 36 / section 37 — structural event checkpoint

Date: 2026-12-18

## Source and reproducibility

Source: the supplied original \`freemap.dat\`, SHA-256
\`791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089\`
(329,995 bytes; source identity recorded in \`docs/SOURCE_MATERIALS.md\`).

Free Map section numbers are one-based: Map ID 36 uses section 37. The section was parsed with the repository's current-main tools:

- \`tools/inspect_map_pack.py\` — blob \`82ce90cce04eb35cfb128000328bb63e82e8e2ab\`
- \`tools/inspect_map_event_directory.py\` — blob \`a29f53fa87f25f2bf35d07005b896cfa1d3a1b8d\`
- \`tools/inspect_map_events.py\` — blob \`5250bd9f204d6d9f8fe1a731ae035ca73f4e59ab\`

All three blobs match the versions on \`main\` at the time of this trace. The directory tracer and nested-event parser were both run against the original \`freemap.dat\`; their JSON outputs agree on the section and event-count offsets.

## Confirmed section bounds and native cursor path

- Section file bounds: \`[0x490FE,0x4AAAF)\`; size \`0x19B1\` (6,577 bytes).
- Dimension factors at section offsets \`0x597/0x598\`: \`15,30\`.
- Post-span control byte: section offset \`0x0CA3\`, value \`0x0C\`. Its low two bits select mode 0; the unsigned count is twelve prefix entries.
- Prefix records begin at \`0x0CA4\` and end at \`0x0D1C\`. Native mode-0 grouping is three groups of four entries.
- The 256-entry chained signed-BE16 cursor table begins at \`0x0D1C\`; its first signed value is \`+26\`, producing the first next cursor \`0x0D38\`.
- All 256 chained reads complete. The final cursor and event-count byte offset are both \`0x15E4\`; event count is \`5\`.
- The nested event parser consumes through section offset \`0x19B1\`, exactly the exclusive section end. Trailing bytes: \`0\`.

### Prefix entry offsets

| Entry | Group | Section offset | Length | Next offset |
|---:|---:|---:|---:|---:|
| 0 | 0 | \`0x0CA4\` | 0 | \`0x0CA5\` |
| 1 | 0 | \`0x0CA5\` | 6 | \`0x0CAC\` |
| 2 | 0 | \`0x0CAC\` | 8 | \`0x0CB5\` |
| 3 | 0 | \`0x0CB5\` | 12 | \`0x0CC2\` |
| 4 | 1 | \`0x0CC2\` | 8 | \`0x0CCB\` |
| 5 | 1 | \`0x0CCB\` | 6 | \`0x0CD2\` |
| 6 | 1 | \`0x0CD2\` | 4 | \`0x0CD7\` |
| 7 | 1 | \`0x0CD7\` | 10 | \`0x0CE2\` |
| 8 | 2 | \`0x0CE2\` | 12 | \`0x0CEF\` |
| 9 | 2 | \`0x0CEF\` | 14 | \`0x0CFE\` |
| 10 | 2 | \`0x0CFE\` | 14 | \`0x0D0D\` |
| 11 | 2 | \`0x0D0D\` | 14 | \`0x0D1C\` |

## Confirmed event directory

The parser found five descriptors. Descriptor offsets below are section-relative; file offsets are derived by adding the section base \`0x490FE\`. The \`+18..+20\` column records the raw three bytes only; caller/selector meaning has not yet been re-established for Map36.

| Event | Type | Descriptor section offset | Descriptor file offset | Nested commands | Descriptor \`+18..+20\` | Native command-string SHA-256 |
|---:|---:|---:|---:|---:|---|---|
| 0 | 0 | \`0x15E5\` | \`0x4A6E3\` | 6 | \`00 00 00\` | \`9bc0fa4f9dd5537164d911f7aa88fe0defc2100be3ff4d5b4c555925eb9a00d2\` |
| 1 | 1 | \`0x162E\` | \`0x4A72C\` | 34 | \`00 00 00\` | \`445c5bb52244185a813f6fa22222c1f2a6b3a073a8d9a45d7a29eee80a6edfc8\` |
| 2 | 4 | \`0x16FF\` | \`0x4A7FD\` | 7 | \`04 00 00\` | \`9c615f60aff1b125455981ecafe77841280779bd777d98098563d7950cf36da3\` |
| 3 | 4 | \`0x174D\` | \`0x4A84B\` | 39 | \`04 01 00\` | \`90bd68882b2aff049abbb4d93bfdcbff2838cdabc4393af0ac3243bb90b6a54f\` |
| 4 | 4 | \`0x183C\` | \`0x4A93A\` | 51 | \`05 04 00\` | \`f6c27e000d9a74b839304022e5f0f6cfcdd6193502cf0276e8b676526db0a547\` |

The event-count byte is at section offset \`0x15E4\` (file offset \`0x4A6E2\)); the first descriptor immediately follows at \`0x15E5\`. For every nested record, the native command string is \`marker + payload\`; the signed-length wire byte is excluded, matching the native \`LoadMapEvent\` construction documented in the shared event notes. Hashes above cover the concatenated native command strings, not the wire headers.

## Evidence boundary

**Confirmed**
- Original source identity, section bounds, dimension factors, mode/control byte, twelve prefix entries, complete 256-read cursor walk, event count, all five descriptor locations/types/counts, and exact consumption to section end.
- Event index 2 and 3 have raw descriptor bytes \`+18..+20 = 04 00 00 / 04 01 00\`; event index 4 has \`05 04 00\`. These are preserved as bytes, not yet promoted to a caller proof.
- Event0/event1 native command streams each contain six/34 records respectively; their first resulting native command string is \`25 01 00 02 00 38 02\`. This is a raw decode only; startup order and state/flag meaning remain unassigned here.

**Open**
- Native caller and exact argument/guard path for the three type-4 records, in both ARMv6 and ARMv7.
- Whether event0/type0 is reserved immediately and when event1/type1 is released; do not infer scheduling from descriptor index or copy Map35's special startup route.
- Command-level control flow and state mutations for the 6-, 34-, 7-, 39- and 51-command streams.
- Runtime state values, localized message names, player-facing meanings and live timing/presentation.

## Next bounded native action

Audit the type-4 caller routes for Map36 events2–4, starting from the selector/filter bytes preserved above. Trace the relevant \`EventCheck\` call sites and all selector-specific gates in both ARMv6 and ARMv7; record exact PCs, arguments, state ownership and negative callsite results. Only after caller matching, decode the three corresponding nested bodies. Keep the two startup records separate until their scheduling is independently proven.

No Stage 0–3 research percentage change is implied by this structural checkpoint.


## 4. Native caller routes for all three type-4 descriptors (paired ARMv6 / ARMv7)

The descriptors are not assigned a route from their event index. Their raw selector fields are matched against the native Scene::Game::EventCheck arguments and the selector-specific reads already traced in docs/MAP35_TRIGGER_EVENT_TRACE_NOTES.md §2. The same executable supplies the callers for every Free Map section, so the callsite proof is map-independent; the descriptor match below is Map36-specific.

### 4.1 Events2 and3 — selector4, SetGameEnd state slots0 and1

- Event2 is type4, descriptor section offset 0x16FF / file offset 0x4A7FD; descriptor bytes +18..+20 = 04 00 00. Its selector is4 and signed +19 is0.
- Event3 is type4, descriptor section offset 0x174D / file offset 0x4A84B; descriptor bytes +18..+20 = 04 01 00. Its selector is4 and signed +19 is1.
- Selector4 compares signed descriptor byte +19 exactly with EventCheck argument3; it does not read descriptor +20. Thus the records match SetGameEnd state slots0 and1 respectively. This is the selector4 predicate from the paired native selector audit in the Map35 note, not an assumption based on the record index.

| Route | ARMv7 | ARMv6 | Native call arguments |
|---|---:|---:|---|
| Scene::Game::SetGameEnd() entry | 0x15CA4 | 0x167B8 | — |
| State0 EventCheck BL | 0x15D1C | 0x16830 | (4,4,0,0) |
| State1 EventCheck BL | 0x15DA0 | 0x168B4 | (4,4,1,1) |

The disassembly immediately before the state0 calls sets r1=4, copies it to r2, sets r3 from the state index held in r6 (zero in that block), and writes that same state index to [sp]. The state1 block performs the same setup with r3=1 and [sp]=1. In each architecture, the second parameter is selector4 and the third is the state index.

These calls are inside the existing per-state SetGameEnd gates: the corresponding Game+0xA7EC state bit is enabled, the corresponding completion slot is still false, and GetSoldier(state)==0. The completion slot is set before its selector4 call. Therefore event2 is only eligible on the state0 gate and event3 only on the state1 gate; descriptor match alone does not mean either event is queued on every SetGameEnd invocation.

The function checks state0 before state1. This establishes native check order only; it does not, by itself, prove when the queued scripts begin execution.

### 4.2 Event4 — selector5, SetBaseUser owner-change branch

- Event4 is type4, descriptor section offset 0x183C / file offset 0x4A93A; descriptor bytes +18..+20 = 05 04 00.
- Selector5 reads signed byte +19 only. Value4 is the wildcard; byte +20 is not read. The record therefore passes the selector-specific filter for the selector5 call. This is the same native selector5 rule established in the Map35 paired selector audit.

| Route | ARMv7 | ARMv6 | Native call arguments |
|---|---:|---:|---|
| Scene::Game::SetBaseUser(int,int,int) entry | 0x2CE2C | 0x2DDA4 | (this,x,y,newOwner) |
| old/new owner comparison | 0x2CF10 | 0x2DE88 | compare loaded existing-owner value with saved newOwner |
| EventCheck BL | 0x2CF38 | 0x2DEB0 | (4,5,newOwner,0) |

At the comparison, the existing owner is loaded from the selected BASE_DATA record and newOwner is reloaded from [sp,#8]. Equality takes the non-trigger branch. When they differ, the caller sets r1=4, r2=5, places newOwner in r3, stores zero as the fourth argument at [sp], and calls EventCheck. Both ARM slices show the same argument tuple and branch shape.

There is also a preceding sentinel guard: the dword loaded from the start of the selected BASE_DATA record is tested against -1; that branch bypasses this EventCheck. Preserve this additional native guard rather than describing every call to SetBaseUser as an event4 trigger.

### 4.3 Route conclusion and remaining boundary

**Confirmed:** all three Map36 type4 descriptors have matching native routes in both architecture slices:

- event2 → selector4, SetGameEnd state0;
- event3 → selector4, SetGameEnd state1;
- event4 → selector5, SetBaseUser old/new-owner-different branch, subject to the preceding BASE_DATA sentinel guard.

The selector4 caller-side state/completion/soldier gates and selector5's old/new comparison are part of the trigger definition. Do not collapse these into unconditional event triggers.

**Still open:** the 7-, 39- and 51-command bodies have not yet been decoded; the actual runtime values of the caller gates and newOwner at each occurrence are unknown. Event0/type0 and event1/type1 startup scheduling remains a separate question.



## 5. Event2 — seven-command selector4 / state0 end script

Descriptor: section offset 0x16FF, file offset 0x4A7FD; type4; selector4; signed +19=0. Section 4 establishes the SetGameEnd state0 caller and both architecture gates.

The seven native command strings are preserved in order (wire-length byte excluded):

| Index | Native string hex | Decode |
|---:|---|---|
| 0 | 16 01 08 00 00 00 80 01 | toneScript: selector1 (fade in), duration8, RGB(0,0,128), maximum alpha1, wait flag1. |
| 1 | 00 1F A9 00 1F 01 06 | messageScript → addEventText(0,31,6,31). |
| 2 | 16 00 08 00 00 80 01 | toneScript: selector0 (fade out), duration8, RGB(0,0,128), maximum alpha1, wait flag0. |
| 3 | 1C 0A | waitScript(10), which stores 20 Script wait-update passes. |
| 4 | 00 01 5B 02 00 01 00 | messageScript → addEventText(2,1,0,0). |
| 5 | 1E 00 01 00 1E | bgmFadeScript with gate byte +1=0; this invocation is a no-op and does not call Manager::playBgm. |
| 6 | 28 01 | gameEndScript signed result1; stores 1 in Game+0xA850 and clears the Script stack. |

### 5.1 Control flow and wait behavior

This is a linear seven-command stream: no ifScript/gotoScript branch and no back-edge. Commands0 and3 are the yielding handlers:

- Command0's nonzero tone wait flag increments Script+0x10C, sets Script+0x110=22 and returns1. ToneFunc advances the fade on EventCtrl update passes; on completion it clears state22 and releases command dispatch.
- Command2's command string is seven bytes. Native toneScript reads signed byte +7 for the wait flag; the std::string terminator at that position is zero, so this fade-out does not yield. It leaves the overlay active in fade-out mode while command3 starts the separate wait.
- Command3 increments the nested cursor and sets Script+0x110=28 with Script+0x114=10×2=20. Script::wait decrements the countdown once per wait update. EventCtrl continues calling ToneFunc during those waits, so the eight-pass tone fade-out can complete while the longer 20-pass script wait is still active. These are native update-pass counts, not seconds or asserted rendered frames.

### 5.2 Side-effect boundary

- The two EventText tuples above are exact numeric addEventText arguments. Their localized text/name labels are not assigned here.
- The BGM command is present but inactive: byte+1 is zero, while bgmFadeScript only enters its Manager::playBgm call when that gate equals1. Byte+2 is unused.
- gameEndScript writes signed value1 to Game+0xA850 and calls ScriptStackClear. Preserve the numeric result; this handler alone does not establish a player-facing win/loss label.

Paired command-handler checks against the original Mach-O:

| Handler | ARMv7 entry | ARMv6 entry |
|---|---:|---:|
| toneScript | 0x6D990 | 0x6F18C |
| messageScript | 0x6F6E0 | 0x70F0C |
| waitScript | 0x6DA08 | 0x6F204 |
| bgmFadeScript | 0x6E428 | 0x6FC20 |
| gameEndScript | 0x6E7B0 | 0x6FFA8 |

The paired handlers read the same command offsets and implement the same state changes in both slices. Detailed generic operand and consumer behavior is in docs/MAP_EVENT_NOTES.md (opcode sections 0,1,22,28,30,40).

**Confirmed:** event2 runs the tone-in/message/tone-out/wait/message/no-op-BGM/result1 sequence under the SetGameEnd state0 gate.

**Open:** whether this SetGameEnd gate is ever true for a live Map36 session; which text records the two numeric EventText tuples resolve to at runtime; and whether other simultaneous presentation state overlaps these tone updates.



## 6. Event3 — 39-command selector4 / state1 script

Descriptor: section offset 0x174D, file offset 0x4A84B; type4; selector4; signed +19=1. Section4 establishes its SetGameEnd state1 caller and both architecture gates.

The following table is the exact native command-string sequence, using marker+payload (wire signed-length byte excluded). EventText rows retain numeric tuples only.

| Index | Native string hex | Decode |
|---:|---|---|
| 0 | 1C 0A | waitScript(10) → 20 Script wait-update passes. |
| 1 | 00 00 5B 02 00 01 00 | messageScript → addEventText(2,0,0,0). |
| 2 | 1E 00 01 00 1E | bgmFadeScript gate byte +1=0; no Manager::playBgm call. |
| 3 | 25 01 00 05 00 39 02 | ifScript category1; true target5; payload bit index57, group2, expected state clear. |
| 4 | 23 01 00 25 | skipGotoScript enable1, target command index37; configures a later skip, not an immediate branch. |
| 5 | 1F 02 | bgmPlayScript → request Manager::playBgm(2). |
| 6 | 1C 0A | waitScript(10) → 20 update passes. |
| 7 | 00 7B 1F 01 23 01 07 | messageScript → addEventText(1,123,7,35). |
| 8 | 1C 05 | waitScript(5) → 10 update passes. |
| 9 | 00 7C A9 00 1A 01 05 | messageScript → addEventText(0,124,5,26). |
| 10 | 1C 0A | waitScript(10) → 20 update passes. |
| 11 | 00 7D A9 00 1F 01 06 | messageScript → addEventText(0,125,6,31). |
| 12 | 1C 0A | waitScript(10) → 20 update passes. |
| 13 | 00 7E 1F 01 23 01 07 | messageScript → addEventText(1,126,7,35). |
| 14 | 1C 05 | waitScript(5) → 10 update passes. |
| 15 | 00 7F A9 00 1F 01 06 | messageScript → addEventText(0,127,6,31). |
| 16 | 1C 0A | waitScript(10) → 20 update passes. |
| 17 | 00 80 A9 00 1D 01 06 | messageScript → addEventText(0,128,6,29). |
| 18 | 1C 0A | waitScript(10) → 20 update passes. |
| 19 | 00 81 A9 00 1A 01 05 | messageScript → addEventText(0,129,5,26). |
| 20 | 1C 0A | waitScript(10) → 20 update passes. |
| 21 | 00 82 1F 01 23 01 07 | messageScript → addEventText(1,130,7,35). |
| 22 | 1C 0A | waitScript(10) → 20 update passes. |
| 23 | 14 00 00 00 00 00 0F | fadeScript: control0, style0, RGB(0,0,0), duration15×2=30 FadeFunc update passes; handler yields in state20. |
| 24 | 1C 0A | waitScript(10) → 20 update passes after the preceding fade releases. |
| 25 | 14 01 00 00 00 00 0F | fadeScript: control1 (reverse/outgoing direction), style0, RGB(0,0,0), duration30 FadeFunc update passes; yields in state20. |
| 26 | 1C 0A | waitScript(10) → 20 update passes after the second fade releases. |
| 27 | 00 83 A9 00 18 01 05 | messageScript → addEventText(0,131,5,24). |
| 28 | 1C 05 | waitScript(5) → 10 update passes. |
| 29 | 00 84 1F 01 22 01 07 | messageScript → addEventText(1,132,7,34). |
| 30 | 1C 05 | waitScript(5) → 10 update passes. |
| 31 | 00 85 A9 00 1A 01 05 | messageScript → addEventText(0,133,5,26). |
| 32 | 1C 05 | waitScript(5) → 10 update passes. |
| 33 | 00 86 1F 01 22 01 07 | messageScript → addEventText(1,134,7,34). |
| 34 | 1C 0A | waitScript(10) → 20 update passes. |
| 35 | 1E 00 01 00 14 | bgmFadeScript gate byte +1=0; no Manager::playBgm call. |
| 36 | 04 02 00 39 01 | flagScript: group2, bit57, operation1 (flopSet). |
| 37 | 28 00 | gameEndScript signed result0; stores Game+0xA850=0 and clears the Script stack. |
| 38 | 2A | ScriptFuncEnd; structurally present after gameEndScript, but not reached during ordinary sequential execution because command37 returns1 and clears the stack. |

### 6.1 Conditional and skip paths

Command3 is category1, not category0. Its payload is 00 39 02: signed BE16 bit index 0x0039 (57), group selector 0x02 (group2), high bit clear (expected EventFlag result0). ConditionCheck category1 calls EventFlag(group2,57,3) and compares the returned bit state to the high bit; therefore command3 is true exactly when group2 bit57 is clear.

The ifScript target is BE16 value5. When true, ifScript stores target−1 and the shared ScriptFunc cursor increment lands at command5; command4 is skipped. When false (bit57 already set), execution falls through to command4.

Command4 is opcode35. Its permission byte is1 and its BE16 destination is 0x0025 (command index37). It stores 37 in Script+0x11C as a future skip destination; it does not jump immediately. Thus the already-set bit57 branch enables skipping this script to its terminal gameEnd command. The bit-clear branch does not configure this skip target.

Command36 later sets group2 bit57 with EventFlag operation1. The native group2 mutation tail copies the group2 flag words to SaveData::Skip and calls save(); this is the same persistence path documented for opcode4/EventFlag in docs/MAP_EVENT_NOTES.md. Consequently, on normal completion this event leaves bit57 set. No symbolic name is assigned to that bit.

### 6.2 Message, wait, fade and audio side effects

- There are thirteen opcode0 EventText submissions. Their exact addEventText(field0,field1,field2,field3) numeric tuples are preserved in the table; no localized text or narrative label is inferred.
- The two opcode30 bgmFadeScript records (commands2 and35) have gate byte0. The native handler calls Manager::playBgm only when that byte equals1; both commands are therefore no-ops.
- Command5 directly requests Manager::playBgm(2) through opcode31. The command's request is confirmed; actual audible transition remains subject to Manager's already-selected-track and availability guards.
- All opcode28 waits use twice the encoded byte in Script update passes. Opcode20's fade handler sets the same control state20 but FadeFunc releases it after twice the duration byte. These are native update-pass counts, not seconds or assumed rendered frames.
- Command23 (control0) runs before command24's wait; command25 (control1) runs after that wait; command26 follows the second fade. This is a linear sequence, not overlapping fade commands.
- Command37 sets the numeric game-end result0 and clears the script stack. Command38 is therefore unreachable on the normal completion path. No human-facing win/loss interpretation is assigned to numeric result0.

### 6.3 Paired native handler verification

The original universal Mach-O was disassembled independently for both architecture slices. These handlers consume the same operand positions and show the same state transitions:

| Handler | ARMv7 | ARMv6 |
|---|---:|---:|
| ifScript | 0x737AC | 0x74FF4 |
| skipGotoScript | 0x6E198 | 0x6F994 |
| bgmPlayScript | 0x6E404 | 0x6FBFC |
| flagScript | 0x701FC | 0x71A34 |
| fadeScript | 0x6D8AC | 0x6F0A8 |
| waitScript | 0x6DA08 | 0x6F204 |
| messageScript | 0x6F6E0 | 0x70F0C |
| gameEndScript | 0x6E7B0 | 0x6FFA8 |
| ScriptFuncEnd | 0x70D00 | 0x7252C |

The ifScript ARMv7/ARMv6 bodies call the corresponding ConditionCheck and store target−1 only for a nonzero result. The paired skipGotoScript bodies either store -1 when permission is zero or store the BE16 target unchanged. The paired fadeScript bodies both store control/style/RGB, reset progress, store duration×2, increment the command cursor, set state20, and return1. The paired opcode31 and opcode4 handlers pass their signed group/track fields unchanged to Manager/EventFlag. Generic condition, fade, wait, EventFlag persistence and terminal opcode40 semantics are documented in docs/MAP_EVENT_NOTES.md.

**Confirmed:** event3 is a 39-record linear stream with one conditional edge. If group2 bit57 is clear, command4 is bypassed; if it is already set, command4 configures a later skip destination of command37. Both paths reach the BGM2 request and presentation sequence, then command36 sets and saves group2 bit57, and command37 ends the script with numeric result0.

**Open:** runtime entry value of group2 bit57, whether the conditional skip is exercised in a live session, actual Manager playback outcome, localized EventText content, and runtime state of the caller's SetGameEnd gate.

