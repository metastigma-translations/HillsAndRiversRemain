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
| State1 EventCheck BL | 0x15DA0 | 0x168B4 | (4,4,1,0) |

The disassembly shows the state index in the third argument register and the `GetSoldier(state)` return in the fourth stack argument. The preceding guard requires `GetSoldier(state)==0`, so the fourth argument is zero for both calls: `(4,4,0,0)` and `(4,4,1,0)`. It is not a second copy of the state index. The corresponding stores/call arguments are visible immediately before ARMv7 `0x15D1C/0x15DA0` and ARMv6 `0x16830/0x168B4`.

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
| 0 | 16 01 08 00 00 00 80 01 | toneScript: selector1 (fade in), duration8, RGB(0,0,0), maximum alpha128, wait flag1. |
| 1 | 00 1F A9 00 1F 01 06 | messageScript → addEventText(0,31,6,31). |
| 2 | 16 00 08 00 00 00 80 01 | toneScript: selector0 (fade out), duration8, RGB(0,0,0), maximum alpha128, wait flag1. |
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



## 7. Event4 — 51-command selector5 / SetBaseUser owner-change script

Descriptor: section offset 0x183C, file offset 0x4A93A; type4; descriptor +18..+20 = 05 04 00. Section4 establishes the selector5 SetBaseUser route, old/new-owner-different branch, and preceding BASE_DATA sentinel guard.

### 7.1 Native category-0 comparison order used by this body

The category-0 conditions use the variable-first / immediate-second encoding. Let A be the GetExpressionVariable result and B the second operand (here, a signed BE32 literal). The ARMv6 and ARMv7 ConditionCheck bodies evaluate B op A:

- operator4 is true when B <= A;
- operator5 is true when B >= A.

So the four predicates below must be read with the literal on the left of the comparison. In this event, operator4 threshold22 means baseCount >=22; operator5 threshold4 means baseCount <=4. This order is independently confirmed by the native compare/conditional-move sequences at ARMv7 0x734B8–0x73538 and ARMv6 0x74CFC–0x74D80. The shared clarification and corrections to the previously traced Map33–Map35 threshold prose are recorded in docs/MAP_EVENT_NOTES.md and the corresponding map trace notes.

### 7.2 Complete control-flow graph

Opcode37 ifScript stores target−1 only when ConditionCheck is nonzero; ScriptFunc's shared cursor increment then resumes at the encoded target. Opcode38 gotoScript uses the same target−1/common-increment rule. Opcode41 is the shared cursor advance; each one-byte 29 record is therefore a no-op advance, not a bespoke branch handler.

| Index | Native string hex | Condition / operation | True path / next command |
|---:|---|---|---|
| 0 | 29 | Opcode41 shared advance. | 1 |
| 1 | 25 00 00 32 01 00 00 04 00 00 00 00 00 0F | Category0: A=GetExpressionVariable(type1,arg0), neutral-base count; B=15; operator4 tests 15 <= A (count >=15). | True → 50; false → 2. |
| 2 | 29 | Shared advance. | 3 |
| 3 | 25 01 00 0D 00 07 80 | Category1: group0 bit7 expected set. | True → 13; false → 4. |
| 4 | 25 01 00 0D 00 0E 80 | Category1: group0 bit14 expected set. | True → 13; false → 5. |
| 5 | 25 00 00 07 01 00 01 04 00 00 00 00 00 16 | Category0: A=GetExpressionVariable(type1,arg1), state0 base count; B=22; operator4 tests 22 <= A (count >=22). | True → 7; false → 6. |
| 6 | 26 00 0D | Opcode38 gotoScript target13. | 13 |
| 7 | 16 01 06 00 00 00 80 01 | toneScript direction1, duration6, RGB(0,0,0), maximum alpha128, wait flag1. | 8 after ToneFunc releases state22. |
| 8 | 00 42 A9 00 1E 01 06 | messageScript → addEventText(0,66,6,30). | 9 |
| 9 | 16 00 06 00 00 00 80 01 | toneScript direction0, duration6, RGB(0,0,0), maximum alpha128, wait flag1. | 10 after ToneFunc releases state22. |
| 10 | 04 00 00 0E 01 | flagScript: group0 bit14 operation1 (set). | 11 |
| 11 | 04 00 00 15 00 | flagScript: group0 bit21 operation0 (clear). | 12 |
| 12 | 26 00 31 | gotoScript target49. | 49 |
| 13 | 29 | Shared advance. | 14 |
| 14 | 29 | Shared advance. | 15 |
| 15 | 29 | Shared advance. | 16 |
| 16 | 25 01 00 1A 00 0A 80 | Category1: group0 bit10 expected set. | True → 26; false → 17. |
| 17 | 25 01 00 1A 00 11 80 | Category1: group0 bit17 expected set. | True → 26; false → 18. |
| 18 | 25 00 00 14 01 00 02 04 00 00 00 00 00 16 | Category0: A=GetExpressionVariable(type1,arg2), state1 base count; B=22; operator4 tests 22 <= A (count >=22). | True → 20; false → 19. |
| 19 | 26 00 1A | gotoScript target26. | 26 |
| 20 | 16 01 06 00 00 00 80 01 | toneScript direction1, duration6, RGB(0,0,0), maximum alpha128, wait flag1. | 21 after wait release. |
| 21 | 00 41 A9 00 19 01 05 | messageScript → addEventText(0,65,5,25). | 22 |
| 22 | 16 00 06 00 00 00 80 01 | toneScript direction0, duration6, RGB(0,0,0), maximum alpha128, wait flag1. | 23 after wait release. |
| 23 | 04 00 00 11 01 | flagScript: group0 bit17 operation1 (set). | 24 |
| 24 | 04 00 00 18 00 | flagScript: group0 bit24 operation0 (clear). | 25 |
| 25 | 26 00 31 | gotoScript target49. | 49 |
| 26 | 29 | Shared advance. | 27 |
| 27 | 25 01 00 25 00 07 80 | Category1: group0 bit7 expected set. | True → 37; false → 28. |
| 28 | 25 01 00 25 00 15 80 | Category1: group0 bit21 expected set. | True → 37; false → 29. |
| 29 | 25 00 00 1F 01 00 01 05 00 00 00 00 00 04 | Category0: A=GetExpressionVariable(type1,arg1), state0 base count; B=4; operator5 tests 4 >= A (count <=4). | True → 31; false → 30. |
| 30 | 26 00 25 | gotoScript target37. | 37 |
| 31 | 16 01 06 00 00 00 80 01 | toneScript direction1, duration6, RGB(0,0,0), maximum alpha128, wait flag1. | 32 after wait release. |
| 32 | 00 50 A9 00 1F 01 06 | messageScript → addEventText(0,80,6,31). | 33 |
| 33 | 16 00 06 00 00 00 80 01 | toneScript direction0, duration6, RGB(0,0,0), maximum alpha128, wait flag1. | 34 after wait release. |
| 34 | 04 00 00 0E 00 | flagScript: group0 bit14 operation0 (clear). | 35 |
| 35 | 04 00 00 15 01 | flagScript: group0 bit21 operation1 (set). | 36 |
| 36 | 26 00 31 | gotoScript target49. | 49 |
| 37 | 29 | Shared advance. | 38 |
| 38 | 29 | Shared advance. | 39 |
| 39 | 29 | Shared advance. | 40 |
| 40 | 25 01 00 31 00 0A 80 | Category1: group0 bit10 expected set. | True → 49; false → 41. |
| 41 | 25 01 00 31 00 18 80 | Category1: group0 bit24 expected set. | True → 49; false → 42. |
| 42 | 25 00 00 2C 01 00 02 05 00 00 00 00 00 04 | Category0: A=GetExpressionVariable(type1,arg2), state1 base count; B=4; operator5 tests 4 >= A (count <=4). | True → 44; false → 43. |
| 43 | 26 00 31 | gotoScript target49. | 49 |
| 44 | 16 01 06 00 00 00 80 01 | toneScript direction1, duration6, RGB(0,0,0), maximum alpha128, wait flag1. | 45 after wait release. |
| 45 | 00 4F A9 00 1A 01 05 | messageScript → addEventText(0,79,5,26). | 46 |
| 46 | 16 00 06 00 00 00 80 01 | toneScript direction0, duration6, RGB(0,0,0), maximum alpha128, wait flag1. | 47 after wait release. |
| 47 | 04 00 00 10 00 | flagScript: group0 bit16 operation0 (clear). | 48 |
| 48 | 04 00 00 18 01 | flagScript: group0 bit24 operation1 (set). | 49 |
| 49 | 29 | Shared advance. | 50 |
| 50 | 2A | ScriptFuncEnd. | End current event scene; resumes a saved parent script if the native stack contains one. |

### 7.3 Branch graph and mutually exclusive effects

The body is forward-only. Its phase ordering is:

1. **Neutral-base guard:** command1 ends the event at command50 when literal15 <= neutral-base count. Otherwise the state checks proceed.
2. **First presentation pass, state0 first:** commands3/4 require group0 bits7 and14 both clear. Command5 enters body A only when state0 base count is at least22. If it does not enter, command6 skips to the state1 block.
3. **First presentation pass, state1:** commands16/17 require group0 bits10 and17 both clear. Command18 enters body B only when state1 base count is at least22. A successful body exits through command49.
4. **Second presentation pass, state0:** commands27/28 require group0 bits7 and21 both clear. Command29 enters body C only when state0 base count is at most4. If it does not enter, command30 skips to the state1 block.
5. **Second presentation pass, state1:** commands40/41 require group0 bits10 and24 both clear. Command42 enters body D only when state1 base count is at most4. Every path reaches command49 then command50.

Bodies A/B/C/D are mutually exclusive because each successful body jumps to command49, then ScriptFuncEnd. The short-circuit command1 also ends before any presentation body. No command target points backward; the script has no loop.

### 7.4 Side effects and native handler checks

Each selected body performs one tone-in / EventText / tone-out sequence and then two group0 EventFlag writes. Exact EventText tuples are:
- A (state0 first pass): (0,66,6,30).
- B (state1 first pass): (0,65,5,25).
- C (state0 second pass): (0,80,6,31).
- D (state1 second pass): (0,79,5,26).

All four tone pairs use duration6 and alpha1; both tone commands have wait flag1, so each tone occupies six ToneFunc update passes and holds Script state22 until ToneFunc releases it. There are no explicit opcode28 waits and no BGM commands. The four EventText field tuples are numeric only; no localized text labels are inferred.

Group0 flag writes:
- A sets bit14 and clears bit21.
- B sets bit17 and clears bit24.
- C clears bit14 and sets bit21.
- D clears bit16 and sets bit24.

The D-body's clear of bit16 (not bit17) is the literal native command at index47. Preserve this asymmetry rather than normalizing it to the bit17 write in body B. These are group0 mutations; the special EventFlag-to-SaveData::Skip copy/save tail is only taken for group2 non-check operations, so no group2-specific persistence claim applies to this script.

The original universal Mach-O handler bodies were checked in both slices:
| Handler | ARMv7 | ARMv6 |
|---|---:|---:|
| ifScript | 0x737AC | 0x74FF4 |
| gotoScript | 0x6E138 | 0x6F934 |
| toneScript | 0x6D990 | 0x6F18C |
| messageScript | 0x6F6E0 | 0x70F0C |
| flagScript | 0x701FC | 0x71A34 |
| ConditionCheck | 0x73408 | 0x74C50 |
| GetExpressionVariable | 0x70240 | 0x71A78 |
| EventFlag | 0x700C4 | 0x718FC |
| ScriptFuncEnd | 0x70D00 | 0x7252C |

Both architecture slices use the same field offsets, category comparisons, flag writes, cursor adjustments and tone wait behavior. The exact comparator operand order is confirmed by the category0 condition body in §7.1 and the shared native note.

**Confirmed:** all 51 event4 commands are accounted for; every branch target is forward; the body has four mutually exclusive presentation paths plus a neutral-base short-circuit. The literal thresholds resolve as neutral count >=15; state0/state1 base count >=22 in the first pass; and state0/state1 base count <=4 in the second pass.

**Open:** runtime values of neutral and state base counts, the four group0 marker bits at call time, whether any branch is selected in an actual session, localized EventText text, and the player-facing meaning of the four flag pairs.


## 8. Startup scheduling for event0/type0 and event1/type1 — native order

This section establishes scheduling and reservation order only. It does not derive order from descriptor index or command count.

### 8.1 Map36 descriptor-specific appearance facts

The section37 descriptor parser returns these exact 30-byte records:

| Event index | Type byte +1 | Descriptor bytes +0..+7 | +6 | +7 | Nested commands |
|---:|---:|---|---:|---:|---:|
| 0 | 0 | 00 00 00 00 01 01 00 00 | 0 | 0 | 6 |
| 1 | 1 | 01 01 00 01 01 01 00 00 | 0 | 0 | 34 |

Native Script::IsEventAppear reads descriptor byte +6 and returns success immediately when it is zero (ARMv7 entry 0x73C90; ARMv6 entry 0x754D4). Therefore both Map36 startup records pass the appearance gate without entering ConditionCheck; descriptor byte +7 is preserved as zero but is not consulted on this branch.

### 8.2 EventDataInit iteration and immediate/deferred effects

Script::LoadMapEvent iterates the event vector in descriptor index order and invokes EventDataInit(index) after ScriptStackClear and ScriptInit have reset the queue and pending slot. Paired entry/call evidence is documented in docs/MAP_EVENT_NOTES.md:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Script::LoadMapEvent entry | 0x74010 | 0x75854 |
| ScriptStackClear call from LoadMapEvent | 0x741D0 | 0x75A14 |
| ScriptInit call from LoadMapEvent | 0x741E4 | 0x75A28 |
| EventDataInit(index) loop call | 0x74324 | 0x75B68 |
| EventDataInit entry | 0x73EC4 | 0x75708 |
| IsEventAppear(index) entry | 0x73C90 | 0x754D4 |
| type-1 store to Script +0x118 | 0x73F44 | 0x75788 |

The native type dispatch is distinct:
- event0/type0 passes IsEventAppear(0) and calls ReserveScript(0) immediately from EventDataInit;
- event1/type1 passes IsEventAppear(1) and stores 1 into the single deferred-start slot Script +0x118. It does not call ReserveScript in this loop.

Because event0 is visited before event1 in this section's descriptor vector, the type0 reservation precedes the type1 deferred store. ReserveScript(0) does not execute the command body inline; when the Script controller is idle (Script +0x108 == -1), it makes event0 the active event. The type1 index remains pending in +0x118.

### 8.3 Map36's RunStartScript caller and the mask predicate

For Free Map, Game +0xA7E4 == 1. Map36 satisfies the direct MapView startup predicate:
- Game::updateMapView has a direct RunStartScript call at ARMv7 0x17288, ARMv6 0x17E38.
- The caller first requires the MapView continuation byte at Game +0x43A1 to be nonzero and the mode selector Game +0xA7E4 to be 1 or 5.
- It then checks that the map ID in Game +0xA7E0 is 29..36 and tests 1 << (mapID - 29) against mask 0xBF (ARMv7 range/mask at 0x17258–0x17278; ARMv6 0x17E08–0x17E28).
- For map ID36, 36 - 29 = 7; bit7 (0x80) is set in 0xBF, so the direct branch selects process1 and calls RunStartScript.
- RunStartScript reads Script +0x118, calls ReserveScript(1) because the slot is 1, clears +0x118 to -1, sets byte Script +0xB48 to 1, then returns. It does not execute the 34 nested commands inline.

Since event0 has already been made active by ReserveScript(0), ReserveScript(1) appends event1 behind event0 in the normal 16-slot event queue. This is not a descriptor-index assumption; it follows from the immediate/deferred calls and the active-versus-queued behavior of ReserveScript in both architecture slices.

### 8.4 EventCtrl and start-animation ordering

For Map IDs29–34 and36, the MapView RunStartScript path runs before the later updatePreEvent → toStartAnimation transition. The normal GameScene update calls the Script EventCtrl/isRun path before advancing the process handler. Consequently, the already-active type0 event is dispatched first; after its ScriptFuncEnd, queued event1 is promoted and dispatched next. The Script-active gate keeps the process continuation from progressing while either event remains active. Both Map36 startup events therefore receive their ordinary EventCtrl execution opportunity before the later start-YAS transition.

The later toStartAnimation method has a separate selector-1 gate: its RunStartScript call is ARMv7 0x151C4, ARMv6 0x15C9C. For Map36 the deferred +0x118 slot has already been cleared by the earlier MapView call, so this second call does not reserve event1 a second time. It still performs RunStartScript's unconditional Script +0xB48 = 1 write. The YAS process8 path follows the already-drained Map36 startup pair.

### 8.5 Confirmed / inferred / open boundary

**Confirmed**
- Map36 event0/type0 descriptor +6=0; EventDataInit immediately reserves index0.
- Map36 event1/type1 descriptor +6=0; EventDataInit stores index1 in Script+0x118.
- Map36 map ID36 sets mask0xBF bit7; updateMapView calls RunStartScript at V7 0x17288 / V6 0x17E38.
- RunStartScript reserves the deferred index1 behind the already-active event0 and clears +0x118.
- Event0 is first in the active Script controller; Event1 follows it. Both are advanced through EventCtrl before the later YAS transition.

**Open**
- The actual runtime values of Game+0x43A1, Game+0xA7E4 and Game+0xA7E0 on a live session have not been observed; the Map36-specific route is established for the documented Free Map selector/map ID path.
- The six- and 34-command bodies are still to be decoded separately. Their event names, localized text labels, and authored narrative intent remain unassigned.

## 9. Event0 — six-command type0 startup body

Event0 is the immediate type0 startup record. Section8 proves that it is reserved as the active Script event during LoadMapEvent's EventDataInit pass; event1/type1 is placed behind it later by RunStartScript.

The exact six native strings (marker+payload; wire signed-length byte excluded) are:

| Index | Native string hex | Native decode and reachability |
|---:|---|---|
| 0 | 25 01 00 02 00 38 02 | Opcode37 ifScript, category1, target2; condition EventFlag(group2, bit56, flopCheck=3) == 0. If bit56 is clear, target2 bypasses command1. If bit56 is set, execution falls through to command1. |
| 1 | 23 01 00 05 | Opcode35 skipGotoScript: permission1, absolute skip destination5. Configures Script+0x11C; it does not jump immediately. Reachable only when event bit56 was already set at command0. |
| 2 | 1F 02 | Opcode31 bgmPlayScript: request Manager::playBgm(2). |
| 3 | 02 00 6E C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00 | Opcode2 sentenceScript. The handler ignores every supplied payload byte; it does not decode 0x6EC8 or assign an effect/resource meaning. |
| 4 | 1C 0F | Opcode28 waitScript(15), which would initialize 30 Script wait-update passes if dispatched. It is not reached during ordinary sequential execution in this event. |
| 5 | 2A | Opcode42 ScriptFuncEnd: ends this startup event function and lets the Script controller promote the already-queued event1. |

### 9.1 Condition and skip configuration

Command0 uses category1 condition bytes 00 38 02: signed BE16 bit index 0x0038 (56), group selector 0x02, high/expected-state bit clear. Category1 invokes EventFlag(2,56,3), then compares the returned state to the encoded expected zero. Thus command0 is true exactly when group2 bit56 is clear.

ifScript (ARMv7 0x737AC; ARMv6 0x74FF4) stores target−1 only for a true condition; the shared ScriptFunc cursor advance then lands on index2. If bit56 is already set, index0 falls through to command1. skipGotoScript (ARMv7 0x6E198; ARMv6 0x6F994) sees permission1 and stores the BE16 target5 unchanged at Script+0x11C. This is a skip destination for the separate Script::skip() action, not an immediate goto. It is not evidence that a player actually presses a skip control.

### 9.2 sentenceScript cursor effect makes command4 unreachable

Command3's leading marker is opcode2, which dispatches to Script::sentenceScript(std::string const&) (ARMv7 0x6F5FC; ARMv6 0x70E20). The native handler:
- increments Script+0x10C by one on entry;
- reads Game+0xA7E4; for any nonzero selector it skips the Story-only ending checks;
- for selector0, it checks stage index9 and then isOwnOnlyAlive() before possibly calling toEndingProcess();
- returns0 in every path and does not read the command string or any of its 19 payload bytes.

Map36's documented Free Map selector is Game+0xA7E4 == 1, so this sentenceScript takes the non-Story path. Its own cursor increment advances from command3 to command4; because the handler returns0, the common ScriptFunc postamble advances once more to command5. The paired postamble is ARMv7 0x73B94–0x73BC0 and ARMv6 0x753D8–0x75404. Consequently command4 (waitScript 15) is skipped and command5 ScriptFuncEnd is dispatched next. The wait's encoded value15 must not be reported as an executed 30-pass delay.

### 9.3 Resulting event0 behavior

**Confirmed for Free Map selector1:**
- group2 bit56 clear: command1 is bypassed; command2 requests BGM2; command3 sentenceScript double-advances the cursor over command4; command5 ends event0.
- group2 bit56 set: command1 configures a skip destination5; absent an actual skip action, command2 and command3 still execute and command4 is still bypassed; command5 ends event0.
- Both branches reach the already queued event1 after ScriptFuncEnd. Event0 itself does not mutate group2 bit56.
- The BGM2 request is confirmed at command-dispatch level; actual playback remains subject to Manager's native current-track/availability behavior.

Paired handler entries used here: ifScript V7/V6 0x737AC/0x74FF4; skipGotoScript 0x6E198/0x6F994; bgmPlayScript 0x6E404/0x6FBFC; sentenceScript 0x6F5FC/0x70E20; ScriptFuncEnd 0x70D00/0x7252C; EventFlag 0x700C4/0x718FC.

**Open:** live entry value of group2 bit56; whether any skip action is actually requested; actual audible result of BGM2; event1's separate 34-command sequence; localized names and authored narrative intent.

## 10. Event1 — 34-command deferred type1 startup body

Section8 establishes the queue route: EventDataInit stores event1 in Script+0x118; the Map36 updateMapView RunStartScript call reserves it behind the active event0. Event1 is therefore dispatched only after event0 reaches ScriptFuncEnd.

### 10.1 Full command stream

The strings below are the resulting native strings (marker+payload, with the signed-length wire byte excluded). EventText arguments use the native order (u8 cmd[+3], u8 cmd[+1], s8 cmd[+6], u8 cmd[+4]).

| Index | Native string hex | Decode / effect |
|---:|---|---|
| 0 | 25 01 00 02 00 38 02 | Opcode37 ifScript category1; group2 bit56 expected clear; true target2. When bit56 is clear, bypasses command1. |
| 1 | 23 01 00 21 | Opcode35 skipGotoScript permission1, stores skip destination33; reached only when bit56 is already set. |
| 2 | 29 | Opcode41 shared command advance; no operands. |
| 3 | 1C 0A | waitScript(10) = 20 Script/EventCtrl wait-update passes. |
| 4 | 00 6F A9 00 1D 01 06 | addEventText(0,111,6,29). |
| 5 | 1C 05 | waitScript(5) = 10 wait-update passes. |
| 6 | 00 70 1F 01 18 01 05 | addEventText(1,112,5,24). |
| 7 | 1C 0A | waitScript(10) = 20 wait-update passes. |
| 8 | 00 71 A9 00 1D 01 06 | addEventText(0,113,6,29). |
| 9 | 1C 05 | waitScript(5) = 10 wait-update passes. |
| 10 | 00 72 1F 01 18 01 05 | addEventText(1,114,5,24). |
| 11 | 1C 05 | waitScript(5) = 10 wait-update passes. |
| 12 | 00 73 A9 00 1D 01 06 | addEventText(0,115,6,29). |
| 13 | 1C 05 | waitScript(5) = 10 wait-update passes. |
| 14 | 00 74 1F 01 19 01 05 | addEventText(1,116,5,25). |
| 15 | 1C 05 | waitScript(5) = 10 wait-update passes. |
| 16 | 00 75 A9 00 1D 01 06 | addEventText(0,117,6,29). |
| 17 | 1C 05 | waitScript(5) = 10 wait-update passes. |
| 18 | 00 76 1F 01 19 01 05 | addEventText(1,118,5,25). |
| 19 | 1C 05 | waitScript(5) = 10 wait-update passes. |
| 20 | 20 0E | Opcode32 sePlayScript selector14; native selector map routes it to Manager::playSe(10). |
| 21 | 15 CB 00 00 02 80 | Opcode21 flashScript: input RGBA=(203,0,0,128); stored/drawn color=(101,0,0,128); duration=2×4=8 EventCtrl update passes. |
| 22 | 1C 0A | waitScript(10) = 20 wait-update passes. Flash countdown continues during this wait and expires before the wait count reaches zero. |
| 23 | 00 77 1F 01 1A 01 05 | addEventText(1,119,5,26). |
| 24 | 1C 05 | waitScript(5) = 10 wait-update passes. |
| 25 | 00 78 A9 00 1D 01 06 | addEventText(0,120,6,29). |
| 26 | 1C 05 | waitScript(5) = 10 wait-update passes. |
| 27 | 00 79 1F 01 1A 01 05 | addEventText(1,121,5,26). |
| 28 | 1C 05 | waitScript(5) = 10 wait-update passes. |
| 29 | 00 7A 5B 02 1E 01 FF | addEventText(2,122,-1,30). Field2 is signed byte -1, not unsigned 255. |
| 30 | 1C 0F | waitScript(15) = 30 wait-update passes. |
| 31 | 1E 00 01 00 14 | Opcode30 bgmFadeScript gate +1=0; no Manager::playBgm call. |
| 32 | 04 02 00 38 01 | Opcode4 flagScript: EventFlag group2, bit56, operation1 (set). The group2 mutation tail copies the group2 words into SaveData::Skip and calls save(). |
| 33 | 2A | Opcode42 ScriptFuncEnd; finishes this type1 event function. |

There are twelve opcode0 EventText submissions. The exact numeric tuples are preserved above; no localized text or narrative label is assigned. There are fourteen opcode28 waits (sum 190 wait-update passes), plus the eight-pass flash countdown. These are native Script/EventCtrl counts, not seconds or asserted rendered frames.

### 10.2 Condition, skip availability and one-time flag

Command0 uses payload 00 38 02: group2, signed bit index56, expected bit state clear. It tests EventFlag(2,56,3). When the bit is clear it branches to command2 and leaves the skip target disabled. When the bit is already set, it falls through to command1, which stores destination33 in Script+0x11C. The skip target is only made available; an actual Script::skip action is a separate input path and is not proven to happen.

Command32 sets this same group2 bit56 with EventFlag operation1. The group2 mutation path persists the updated group2 words via SaveData::Skip/save. Thus after normal completion the bit is set. If command1's configured skip is actually invoked, Script::skip jumps directly to command33 and bypasses both the presentation body and the bit-setting command32; the skip mechanism itself does not set bit56.

Combined with event0, both startup events consult the same bit56. Event0 does not mutate it; event1 is the one that sets/saves it at normal completion. On a later Map36 startup where bit56 is already set, both event scripts can configure their skip destinations (event0 target5; event1 target33). That establishes the native state/skip relation, not the authored meaning of the bit.

### 10.3 Flash and sound behavior

Opcode32 selector14 maps to SoundEffect index10 (not index14). Manager::playSe obtains the shared SoundEffect at Manager+0x28 using index×8, applies the first CommonConfig volume, then calls SoundEffect::play(false), so this is a non-looping sound request. The resource/display name for index10 is not inferred.

Opcode21 stores red 203>>1=101, green0, blue0 and alpha128 in Script+0x140..+0x14C. It stores duration2<<2=8 at Script+0x13C, advances the command index and returns1 with Script+0x110=21. DrawEventCtrl calls the full-screen 320×480 fillRect only on odd countdown values. EventCtrl decrements the countdown once per update; the state21 completion check clears state21 when the countdown reaches1. State21 is not one of ScriptFunc's blocking wait states, so command22 can begin on the next ScriptFunc dispatch; its waitScript(10) then holds Script state28 for20 passes while the independent eight-pass flash countdown completes. Do not equate either counter with wall-clock time or rendered frame count.

Opcode30 at command31 is inactive because its gate byte +1 is zero. Command32 is the only flag mutation in this startup script and it sets group2 bit56; command33 then finishes the script.

### 10.4 Paired native handler verification

| Handler | ARMv7 | ARMv6 |
|---|---:|---:|
| ifScript | 0x737AC | 0x74FF4 |
| skipGotoScript | 0x6E198 | 0x6F994 |
| shared command advance | 0x73BB8 | 0x753FC |
| waitScript | 0x6DA08 | 0x6F204 |
| messageScript | 0x6F6E0 | 0x70F0C |
| sePlayScript | 0x6E27C | 0x6FA74 |
| flashScript | 0x6D92C | 0x6F128 |
| bgmFadeScript | 0x6E428 | 0x6FC20 |
| flagScript | 0x701FC | 0x71A34 |
| ScriptFuncEnd | 0x70D00 | 0x7252C |
| Manager::playSe | 0xDF0FC | 0xE0EC8 |

The paired slices use the same command offsets, skip target, wait multiplier, selector14→sound index10 mapping, flash channel/duration transform, bgm gate and group2 flag mutation. Generic native argument/consumer behavior is documented in docs/MAP_EVENT_NOTES.md sections for opcodes0,4,21,28,30,32,35,37 and42.

**Confirmed:** all 34 nested commands are accounted for. The body presents twelve numeric EventText records with waits, one non-looping SoundEffect index10 request, one eight-update red flash, an inactive BGM fade, then sets/saves group2 bit56 and ends. All branches are forward-only; command1 only configures skip target33 when bit56 was already set.

**Open:** runtime entry value of group2 bit56; whether a skip action occurs; actual sound audibility; localized text and SoundEffect resource name; authored narrative purpose of bit56 and the sequence.
