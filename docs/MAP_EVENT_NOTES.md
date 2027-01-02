# Map event directory — mode prefix and 256-read cursor trace


> **Correction, 2026-12-09 — supersedes the earlier mode-prefix/cursor sections below.**
>
> The parser control byte is not at section offset 0x920. It is at:
>
> - dataEnd = 0x59B + 4 × (u8[0x597] × u8[0x598])
> - controlOffset = dataEnd
> - payloadOffset = controlOffset + 1
>
> For the common 15×15 case, controlOffset is 0x91F and payloadOffset is 0x920. ARMv7 retains r1 = dataEnd after the two skip loops, reads the signed control byte through string::operator[](r1), and stores dataEnd + 1 as the payload cursor. ARMv6 independently performs the same operation. The low two bits of the signed control byte select the parser branch; its unsigned value is the prefix bound in that branch. The first BE16 at 0x920 is payload data, not a mode byte or control word.
>
> **Modes 0–2 and the terminating mode-3 case are now decoded.** The prefix group width is 4 for mode 0, 1 for mode 1, 2 for mode 2, and 3 for mode 3. Each prefix entry is one unsigned length byte followed by that many payload bytes; the cursor advances by length + 1. The native progress counter advances by the selected group width per iteration except in the mode-3 branch. Mode 3 with a control value greater than 3 is a special failure: its branch resets the counter to 2 before reading the third entry, then increments it to 3, so every subsequent iteration returns the progress counter to 3 and cannot reach a bound of 7 or 11. The byte cursor nevertheless advances after every entry by length+1; this is a counter stall, not a frozen cursor. For map.dat sections 6–9 it eventually requests an index beyond the bounded section string before the counter condition can terminate. The 256 chained signed-BE16 reads follow only when the prefix loop terminates; each read advances the next cursor by signed_value + 2. The reads are emitted as 32 groups of eight. The final cursor is passed directly to Script::LoadMapEvent.
>
> The corrected mode census across the supplied packs is:
>
> | Pack | Sections | Mode 0 | Mode 1 | Mode 2 | Mode 3 |
> |---|---:|---:|---:|---:|---:|
> | map.dat | 13 | 2 | 4 | 2 | 5 |
> | trial_map.dat | 12 | 2 | 3 | 2 | 5 |
> | tgs2009_map.dat | 13 | 2 | 3 | 3 | 5 |
> | freemap.dat | 40 | 38 | 1 | 1 | 0 |
>
> All 66 terminating sections complete all 256 reads in bounds and their event payloads parse completely to section end. This includes all 44 mode-0 sections, all 11 mode-1 sections, all 8 mode-2 sections, and the three mode-3 sections with control byte 3. Across those 66 sections there are 548 event descriptors and 12,955 nested strings. Event descriptor type-byte values: 0 = 32, 1 = 50, 2 = 85, 3 = 40, 4 = 338, 5 = 3.
>
> All mode-1 and mode-2 sections, plus the three mode-3 sections whose control byte is exactly 3, complete their prefix and cursor traversal. Twelve mode-3 sections have control byte 7 or 11; the native branch counter stalls at 3 and cannot satisfy those bounds if the section is selected. Fresh-story startup selects map.dat section 1, control 0x05 (mode 1), and is now decoded: it reaches event count 6 and its event records parse to section end.
>
> The nested event descriptor and Script command analyses later in this file remain useful as native code analysis, but their former sample section offsets/event-count examples must not be reused unless regenerated from a corrected cursor trace.


Status: native prefix modes 0–2 and mode-3/control-3 are implemented in a bounds-checked tracer. The control byte is at dataEnd (0x91F for the 15×15 case), not 0x920. Sixty-six sections complete the cursor walk and nested event parsing to section end. Twelve mode-3/control-7-or-11 sections enter a native prefix loop whose progress counter stalls at 3 while its byte cursor continues advancing across three length-prefixed entries per pass. Fresh-story map.dat section 1 (mode 1) is decoded and has six events.

## Native call path

| Routine | ARMv7 address | Confirmed role |
|---|---:|---|
| MapData::LoadMapData(bool) | 0x6c1e4 | Selects the mode branch, computes the cursor, and calls the script event loader |
| FileManager::GetBuffTo2Byte(std::string const&, int) | 0x77cc8 | Reads a signed 16-bit big-endian value |
| Script::LoadMapEvent(std::string const&, int) | 0x74010 | Receives the section string and computed event-data offset |

GetBuffTo2Byte uses a signed-byte load for the first byte and combines it with the second byte as the low eight bits. Treat the result as signed big-endian int16, not unsigned length.

## Post-span control byte and mode-0 cursor

Let the product of the two extent bytes be N:

- dataEnd = 0x59B + 4 × N
- control byte offset = dataEnd
- payload cursor = dataEnd + 1

The native code reads the signed byte at dataEnd and applies the low-two-bit mask to select the parser branch. It also retains the unsigned byte value as the prefix bound. The first BE16 at dataEnd + 1 is payload data, not a mode byte or control word.

For mode 0, the prefix loop advances its counter by four entries per iteration. Each entry consists of an unsigned length byte followed by that many bytes; the cursor advances by length + 1. In all supplied mode-0 records, the control value is 0, 4, 8, or 12 and therefore matches complete four-entry groups.

After the prefix, the native loader performs 256 chained signed-BE16 reads, emitted as 32 groups of eight. GetBuffTo2Byte sign-extends the first byte and combines it with the unsigned second byte. After each read, the next cursor is read_offset + signed_value + 2. The final cursor is passed directly to Script::LoadMapEvent, where the event-count byte is read.

Modes 1–3 are decoded above. The only supplied mode-3 sections that fail to terminate are those with raw control values 7 or 11; their counter remains at 3 and the 256-read cursor table is not reached.

## Script::LoadMapEvent — confirmed outer behavior

At ARMv7 0x74010, Script::LoadMapEvent receives the offset computed by LoadMapData. At 0x741F4–0x74204 it reads one unsigned byte at exactly that offset, stores it at Script +0xB1C, and branches to the zero-event return at 0x7454C when the byte is zero. Only a nonzero count reaches the event descriptor/nested-record loader.

The nonzero-event descriptor and nested-command wire boundaries are documented below. Their byte-level field semantics and command-specific argument layouts are still only partially decoded; do not interpret the cursor deltas as script event lengths.

## Verified section examples — corrected

The corrected mode census across the supplied archive is:

| Pack | Sections | Mode 0 | Mode 1 | Mode 2 | Mode 3 |
|---|---:|---:|---:|---:|---:|
| map.dat | 13 | 2 | 4 | 2 | 5 |
| trial_map.dat | 12 | 2 | 3 | 2 | 5 |
| tgs2009_map.dat | 13 | 2 | 3 | 3 | 5 |
| freemap.dat | 40 | 38 | 1 | 1 | 0 |

All 66 terminating sections complete their native prefix logic, all 256 chained signed-BE16 reads, and Script::LoadMapEvent's event parsing. The nested parser consumes every byte through the end of each section; no trailing bytes remain in these 66 records.

Event-count distribution across the 66 terminating sections:

| Event count | Number of sections |
|---:|---:|
| 2 | 3 |
| 5 | 5 |
| 6 | 25 |
| 7 | 5 |
| 8 | 14 |
| 9 | 1 |
| 11 | 3 |
| 12 | 1 |
| 14 | 1 |
| 15 | 3 |
| 16 | 1 |
| 17 | 1 |
| 19 | 1 |
| 23 | 1 |
| 32 | 1 |

Total: 548 event descriptors and 12,955 nested strings. Signed event-type byte distribution across those descriptors: type 0 = 32, type 1 = 50, type 2 = 85, type 3 = 40, type 4 = 338, type 5 = 3. These are numeric native values; names are not inferred from frequency.

Fresh-story section 1 (1-based) of map.dat has control 0x05/mode 1, five prefix entries, event count 6, and a nested payload that consumes the section exactly. The corresponding trial_map.dat section also has event count 6; tgs2009_map.dat section 1 has event count 5. The mode-0 scenario sections 3 and 4 in each pack have event counts 6 and 8 respectively.

The 40 Free Map sections all terminate: 38 are mode 0, section 30 is mode 2/control 14, and section 32 is mode 1/control 13. Their event payloads all parse exactly to section end. Across the three scenario packs, 11 mode-1 sections and 8 mode-2 sections also terminate, as do the three mode-3/control-3 sections (section 2 in each pack). The remaining 12 scenario sections use mode 3 with control 7 or 11; the native loop counter stalls at 3, so the subsequent table/event offset is not reached.

### Fresh-story section remains pending

Fresh-story startup selects map.dat section 1 (1-based). Its control byte is 0x05 at section offset 0x91F, selecting mode 1. The first BE16 at 0x920 is 0x000C, but it is payload. The mode-1 prefix consumes five one-entry iterations. The corrected 256-read cursor reaches event-count byte 6, and the six event records parse to section end. The former claim that this section exits bounds before read four is withdrawn.

## EventDataInit — event-type byte dispatch

For each event index, Script::LoadMapEvent calls Script::EventDataInit(index) at ARMv7 address 0x73EC4.

EventDataInit selects the corresponding string from the vector at Script +0xB2C and reads its signed byte at record offset +1. It dispatches only numeric values 0..5:

| Record byte +1 | Native behavior in EventDataInit |
|---:|---|
| 0 | Calls IsEventAppear(index); if true, calls ReserveScript(index) immediately during LoadMapEvent initialization |
| 1 | Calls IsEventAppear(index); if true, stores the event index in the single deferred-start slot Script +0x118 |
| 2 | Returns without additional mutation in this helper |
| 3 | Copies record byte +18 to byte +20, then clears byte +18 |
| 4 | Returns without additional mutation in this helper |
| 5 | Copies record byte +18 to byte +21, clears byte +18, reads a signed BE16 at record offsets +19..+20 and writes it back at +22..+23, then clears byte +24 |
| other / negative | Returns without additional mutation in this helper |

The dispatch values are kept numeric. The available code does not establish human-readable names for these event categories.

### Appearance check

Script::IsEventAppear(int) is at ARMv7 address 0x73C90. For the selected event string:

1. It reads a signed byte at record offset +6.
2. If that byte is zero, the event is considered to appear immediately.
3. Otherwise it reads signed values at record offsets +7 and +0, then calls Script::ConditionCheck with the event string and selector value 8.

The condition expression itself is not decoded here. The exact source fields and call path are confirmed; their game-level meaning is not.

### Related target lookup

Script::GetTargetEvent(int,int,int) is at ARMv7 address 0x73D18. It scans the loaded event list, skips events that fail IsEventAppear, compares the event type at byte +1 to the requested type, then compares signed byte +18 with the requested value. It returns the first matching event index or -1.

This establishes that byte +18 is an input to event target matching for at least one path. EventDataInit types 3 and 5 move that byte into other slots and clear it, so any future event parser must preserve the original bytes before applying those mutations.

## Event types 0 and 1 — immediate queueing and deferred start slot

The complete EventDataInit load path for types 0 and 1 is now traced in both ARM slices. The numeric types remain unnamed; the distinction below is strictly their native scheduling behavior.

### LoadMapEvent ordering

Native entry points:
- ARMv7 Script::LoadMapEvent: 0x74010;
- ARMv6 Script::LoadMapEvent: 0x75854.

After the event descriptors and nested command vectors have been decoded into the Script event list, LoadMapEvent prepares the runtime controller state before iterating the descriptors:
1. Calls Script::ScriptStackClear (ARMv7 0x741D0; ARMv6 0x75A14).
2. Writes -1 to Script +0x11C.
3. Calls Script::ScriptInit (ARMv7 0x741E4; ARMv6 0x75A28).
4. Loops through the decoded event records and calls EventDataInit for each one (ARMv7 call site 0x74324; ARMv6 0x75B68).

ScriptStackClear clears all 16 pending event queue entries at Script +0xC8 to -1, sets Script +0x108 to -1, Script +0x110 to -1, and Script +0x118 to -1. Both slices implement the same order. Therefore the type-0 and type-1 actions below happen only after the pending queue and deferred-start slot have first been reset for the newly loaded map-event list.

### Type 0 — immediate reservation

EventDataInit reads the signed type byte at descriptor +1. For type 0 it calls IsEventAppear(eventIndex); when true it directly calls ReserveScript(eventIndex). It does not write Script +0x118.

In the supplied 66 terminating sections there are **32 type-0 records**:
- map.dat: 8 (sections 1, 2, 3, 4, 5, 10, 12, 13);
- trial_map.dat: 7 (sections 1, 2, 3, 4, 5, 10, 12);
- tgs2009_map.dat: 6 (sections 2, 3, 4, 5, 10, 12);
- freemap.dat: 11 (sections 10, 19, 26, 30, 31, 32, 33, 34, 35, 37, 40).

For all 32:
- descriptor +6 = 0 and +7 = 0, so IsEventAppear takes its immediate-success branch;
- +18, +19 and +20 are all zero;
- +4 = 1 and +5 = 1;
- nested command totals: 197, with per-event counts 6 (18 records), 1 (5), 12 (4), 9 (3), 7 (1), and 2 (1);
- the signed descriptor byte +0 distribution is 0=19, 1=9, 2=1, 5=1, 8=1, 20=1. These values remain opaque.

Thus every supplied type-0 descriptor passes its appearance gate and EventDataInit calls ReserveScript during list initialization. ReserveScript has two distinct paths in both ARM slices: if Script+0x108 already contains an active event, it scans the sixteen slots at +0xC8 and writes the event index into the first -1 slot; it does not compare the new index with existing entries, so duplicate indices are allowed. If Script+0x108 is -1, it takes a direct-activation path instead of touching the queue: it sets +0x10C=0, +0x110=-1, +0x11C=-1 and +0x108=eventIndex (ARMv7 common initialization 0x70C5C–0x70C80; ARMv6 0x72484–0x724A8). LoadMapEvent calls ScriptStackClear immediately before its EventDataInit loop, so the first appearing type-0 descriptor becomes the active event directly; later type-0 descriptors are queued while it remains active. Direct activation does not dispatch the nested commands inline in EventDataInit; ordinary Script/EventCtrl processing dispatches them later.

### Type 1 — deferred start reservation

For type 1, EventDataInit calls IsEventAppear(eventIndex); only when true it stores the current event index to Script +0x118:
- ARMv7 conditional store: 0x73F44;
- ARMv6 conditional store: 0x75788.

The slot is a single 32-bit integer, not a queue. When several type-1 descriptors all pass during one LoadMapEvent pass, each later store would replace the earlier pending index. This is native slot behavior; the supplied event lists happen to contain at most one type-1 descriptor per section.

In the supplied 66 terminating sections there are **50 type-1 records**:
- map.dat: 9 (sections 1, 2, 3, 4, 5, 10, 11, 12, 13);
- trial_map.dat: 8 (sections 1, 2, 3, 4, 5, 10, 11, 12);
- tgs2009_map.dat: 9 (sections 1, 2, 3, 4, 5, 10, 11, 12, 13);
- freemap.dat: 24 (sections 11, 12, 17–26, 28–38, 40; exact section membership is listed in the census output and retained as numeric resource indexes).

For all 50:
- descriptor +6 = 0 and +7 = 0, so their appearance check succeeds immediately;
- +18, +19 and +20 are all zero;
- +4 = 1 and +5 = 1;
- nested command totals: 1,559. The per-event count distribution is 3=11, 37=6, 4=6, 26=3, 67=3, 145=3, 21=3, 50=2, and one each of 46, 44, 16, 8, 7, 38, 31, 42, 29, 36, 45, 27 and 34;
- unique 30-byte descriptors: 31;
- descriptor +0 frequency: 1=22, 0=7, 5=6, 6=6, 3=3, 2=2, 40=1, 7=1, 8=1, and 4=1. These values remain opaque.

### Script +0x118 — complete native access and persistence map

The Script subobject starts at Game +0x04. Direct accesses to its +0x118 word in the retained ARMv7/ARMv6 code identify five routines:

| Routine | ARMv7 | ARMv6 | Native access |
|---|---:|---:|---|
| EventDataInit | 0x73F44 | 0x75788 | Conditional store of the current event index for type 1 |
| ScriptStackClear | entry 0x6E68C; store 0x6E7A8 | entry 0x6FE84; store 0x6FFA0 | Store -1 |
| RunStartScript | 0x70CD8 / 0x70CF0 | 0x72504 / 0x7251C | Load pending index; after reservation, store -1 |
| getSuspendSaveData | 0x713A8 | 0x72BD4 | Adds 0x118 to the Script base and pushes the word into the returned integer vector |
| setSuspendSaveData | 0x70F60 | 0x7278C | Loads serialized word 3 (byte offset +12) and restores it to Script +0x118 |

The +0x118 save/load pair is symmetric: the getter serializes the Script word as integer-vector element 3 (zero-based), and the setter restores it from input pointer +0x0C. This is the suspend snapshot, not evidence that every ordinary StorySlot save format carries this field.

No other direct read or write of the Script +0x118 field was found in the complete ARMv7/ARMv6 disassemblies. Other machine instructions using displacement 0x118 belong to unrelated objects/classes and are not Script references.

### RunStartScript — the only runtime consumer

RunStartScript is:
- ARMv7: 0x70CD0;
- ARMv6: 0x724FC.

Its behavior is:
1. Read Script +0x118.
2. If the word is not -1, call ReserveScript(index), then write -1 back to +0x118.
3. Set byte Script +0xB48 to 1.
4. Return 1.

It does not dispatch the nested command list or call ScriptFunc itself; it submits the pending event to the same 16-slot ReserveScript queue. Script/event processing remains in the later EventCtrl path. The semantics of byte +0xB48 are not assigned here.

The nine direct Game::RunStartScript call sites (each pair is ARMv7 / ARMv6) are:
- Game::toStartAnimation: 0x151C4 / 0x15C9C. The local caller checks Game +0xA7E4 == 1.
- Game::updateStageAnimation: 0x17178 / 0x17D20. Called when the stage animation completes, except when the mode selector equals 5.
- Game::updateMapView: 0x17288 / 0x17E38. Called in the selected map-view transition branch.
- Game::updateFadeIn: two sites, 0x173A0 / 0x17F5C and 0x173E4 / 0x17FA0, under different numeric transition-state branches.
- Game::suspendLoad: four restore branches, 0x392BC / 0x3A48C, 0x394AC / 0x3A67C, 0x39534 / 0x3A704, and 0x39630 / 0x3A838.

The callers show that the deferred index is released at several transition/resume points, not during the initial EventDataInit call. This records call paths, not a player-facing name for type 1 or a guarantee that every resource mode reaches each caller. Exact per-caller transition meanings remain numeric unless separately established.

### Script +0xB48 — RunStartScript completion-mode byte

The byte at Script +0xB48 has exactly three direct references in each retained executable slice:

| Operation | ARMv7 | ARMv6 | Native instruction |
|---|---:|---:|---|
| Constructor initializes byte to 0 | 0x712A0 | 0x72ACC | `strb r9,[Script,#0xB48]`, with r9=0 |
| RunStartScript writes 1 | 0x70CF8 | 0x72524 | `strb r0,[Script,#0xB48]`, with r0=1 |
| ScriptFunc reads byte | 0x73BE4 | 0x75428 | `ldrb` from Script +0xB48 |

No other direct read or write of this Script member was found in the complete ARMv7/ARMv6 disassemblies. The similarly encoded ARMv6 instruction at 0x39C24 is an unrelated PC-relative literal load, not a Script +0xB48 access.

**Initialization does not clear it.** Script::ScriptInit is ARMv7 0x6D814 / ARMv6 0x6F00C. It resets the timer flag byte +0x0C, values +0x120, +0x13C, +0x150, +0x10, +0x194, +0x198, +0x764, +0x760, +0x75C and +0xB44, and calls ShakeInit; it does not write +0xB48. ScriptStackClear is ARMv7 entry 0x6E68C / ARMv6 entry 0x6FE84. It clears the sixteen-entry queue and sets +0x108, +0x110 and +0x118 to -1, but does not touch +0xB48. Consequently, once RunStartScript sets the byte to 1, neither of these two initialization helpers resets it. A newly constructed Script starts at zero.

RunStartScript sets +0xB48 to 1 on every call, even when +0x118 is -1 and no pending event is transferred to ReserveScript. The assignment is unconditional after the optional reservation branch. This means +0xB48 is not merely a “pending type-1 event” bit.

**The byte changes ScriptFunc behavior, not EventCtrl admission.**

ScriptFunc is ARMv7 0x73840 / ARMv6 0x75088. Its entry checks the active event index at +0x108 and the current operation state at +0x110. It returns immediately for no active event and for states 36, 0, 24 or 18. For other states, the control flow reads +0xB48:

- When +0xB48 is zero, ScriptFunc branches directly to ScriptFuncEnd (ARMv7 0x73BD8–0x73BE0; ARMv6 0x7541C–0x75424).
- When +0xB48 is nonzero, it does not take that immediate ScriptFuncEnd path. It checks the current state: values 28 and 29 go through Script::wait() (ARMv7 0x6D85C / ARMv6 0x6F054); other values proceed to the current command-index / per-event command-limit comparison at ARMv7 0x73BC4–0x73BD4 and ARMv6 0x75408–0x75418. If commands remain, it dispatches the next nested command; if the event command limit has been reached, it still calls ScriptFuncEnd.

Thus +0xB48 is a gate on ScriptFunc's continuation/completion branch: zero ends the active script function on that path; nonzero permits the normal wait/cursor-limit path. It is not a global pause bit and does not itself block EventCtrl.

EventCtrl is ARMv7 0x73BF8 / ARMv6 0x7543C. In both slices it calls ScriptFunc, then MessageFunc, calls SelectFunc only when Script +0x110 equals 36, and proceeds to ShakeFunc, MapScrollFunc, EffectFunc, FadeFunc and ToneFunc. EventCtrl does not read +0xB48 and has no separate +0xB48-based admission or early-return check.

The byte is therefore named only by its numeric offset here. The exact source-level intention for the initial-zero versus RunStartScript-set state is not recovered; do not rename it to a type-1 pending flag or a wall-clock/start-animation timer. Its observed native effect is precisely the ScriptFunc branch behavior described above.

## RunStartScript callers — exact transition gates and EventCtrl ordering

All nine direct Game::RunStartScript call sites (five in ordinary Game methods, four in suspendLoad) have now been checked against the surrounding ARMv6/ARMv7 control flow. This section distinguishes the direct calls from additional paths that reach RunStartScript indirectly through Game::toStartAnimation.

### Ordinary Game transition call sites

**1. Game::toStartAnimation — the common mode-1 start-animation entry**

- ARMv7 direct RunStartScript call: 0x151C4; ARMv6: 0x15C9C.
- Gate: Game +0xA7E4 must equal exactly 1.
- On the passing path it calls RunStartScript first, opens/loads the start YAS animation, makes it visible, plays it, then sets process 8 (ARMv7 setProcess call at 0x15210; ARMv6 corresponding call at 0x15CE8).
- For other selector values it skips RunStartScript but still enters the start animation.
- RunStartScript's unconditional Script +0xB48 write occurs before process8 begins.

This method has several indirect callers:
- Game::updateMapView reaches toStartAnimation through its fallback branch at ARMv7 0x1729C / ARMv6 0x17E4C.
- Game::updatePreEvent reaches it at ARMv7 0x175E0 / ARMv6 0x181A8 after EventText has completed and the local branch selects the start-animation path.
- Game::singleTapEndSelectHeadBase calls it at ARMv7 0x2DAD0 / ARMv6 0x2EA6C only after a valid new head base has been selected and Game +0xA7E4 == 1.
- Game::updateWaitBaseSelect calls it at ARMv7 0xBC4B0 / ARMv6 0xBDF70 after the entered-state/head-base completion check described below.

These are not additional direct RunStartScript call sites. They pass through the same single internal selector-1 gate in toStartAnimation.

**2. Game::updateStageAnimation — completed stage YAS transition**

- ARMv7: RunStartScript 0x17178; ARMv6: 0x17D20.
- Runs from process 3 after GameScene has already run EventCtrl and passed the isRun guard.
- While the stage animation has not reached its completed phase, it updates Game +0xA890 through the transition sequence. At the final phase it makes the next animation visible/plays it, then on completion closes the animation and disposes its texture.
- It sets process 1 before the optional RunStartScript call.
- Gate: Game +0xA7E4 != 5. Selector 5 skips RunStartScript; all other selector values pass through this callsite.
- The YAS animation update is then called before the method returns.

The process transition and A890 progress are local to this animation routine. Do not equate A890 with Script +0x10 or the separate logical-turn countdown Game +0xA744.

**3. Game::updateMapView — selected map-view transition**

- ARMv7: RunStartScript 0x17288; ARMv6: 0x17E38.
- An early byte gate at Game +0x43A1 must be nonzero.
- The mode selector Game +0xA7E4 must be 1 or 5 to enter the direct call branch; other values take a separate map/stage-animation route.
- The stage index Game +0xA7E0 must be in 29..36, and the bit 1 << (stageIndex - 29) must intersect mask 0xBF. If so, it sets process 1 and calls RunStartScript.
- If the 29..36 mask test does not pass, the code goes through toStartAnimation; that method only calls RunStartScript for selector 1. Therefore selector 5 can reach this fallback animation without the indirect RunStartScript call.
- Other branches test additional stage-index ranges/masks and may choose process 5 / BaseSelectInfo instead; those branches do not make a direct RunStartScript call.

This makes the distinction explicit: the direct MapView call and the toStartAnimation fallback are not identical eligibility paths.

**4–5. Game::updateFadeIn — two call sites with separate mode gates**

Both calls are reached from process 2 after Game +0xA890 advances beyond 37; the routine resets +0xA890 to zero before choosing the mode branch.

- Selector 3: ARMv7 RunStartScript at 0x173A0; ARMv6 0x17F5C. It calls RunStartScript and then sets process 9.
- Selector 2: ARMv7 RunStartScript at 0x173E4; ARMv6 0x17FA0. It plays BGM selector 3, sets process 1, then calls RunStartScript.
- Selector 1 does not call RunStartScript in this routine. It prepares the selected MapView and sets process 4; later MapView branch conditions decide what follows.
- Other selector values leave via other initialization paths and do not reach either direct call.

The branch order is native: selector 3 queues before process 9 is stored; selector 2 stores process 1 before queueing.

### Additional indirect start-animation callers

These callers reach the selector-1-gated Game::toStartAnimation method rather than invoking RunStartScript directly:

- Game::updatePreEvent (process 1), ARMv7 entry 0x1754C / ARMv6 0x18114. It calls EventText::update() and returns until Game byte +0xBE0 becomes nonzero. If Game +0xA7E4 == 1, it checks stage-index masks and can choose BaseSelectInfo / process 5; otherwise, or when the relevant start-animation mask path is selected, it calls toStartAnimation. The inner method still requires selector 1 before it releases the pending type-1 event.
- Game::singleTapEndSelectHeadBase (ARMv7 entry 0x2D9A4; ARMv6 entry 0x2E940). It selects the valid tapped head base. Only after selectPlayerHeadBase succeeds and selector Game +0xA7E4 == 1 does it call toStartAnimation. Selector 5 has a different WaitBaseSelect / process 7 branch.
- Game::updateWaitBaseSelect (ARMv7 entry 0xBC3BC / ARMv6 0xBDE7C). It updates WaitBaseSelect, then for each of four states checks isEntryState(i); for entered states it counts STATE_DATA[i].headBase values >= 0. When that count reaches Game::GetEntryNum(), it calls toStartAnimation. Again, only selector 1 causes the nested RunStartScript call.
- Game::updateMapView's nonqualifying 29..36 branch calls toStartAnimation as described above; selector 1 can therefore release the deferred event there, selector 5 cannot.

The +0xBE0 byte's original source-level label, the meaning of individual stage-mask bits, and the design names of the transition categories remain unresolved; the numeric branch conditions above are the verified facts.

### Four suspendLoad restore call sites

These are reached from Game::suspendLoad, not from the ordinary GameScene per-process switch. The Script suspend data is restored earlier in this method (setSuspendSaveData call ARMv7 0x3926C / ARMv6 0x3A43C), then the saved Game process at Game +0xA844 chooses a restore branch.

| Saved process / branch | ARMv7 RunStartScript | ARMv6 RunStartScript | Work around the call |
|---|---:|---:|---|
| Saved process 18 special pre-branch | 0x392BC | 0x3A48C | RunStartScript, restores the embedded Result view and sets Game process 18; it returns to the same Game scene and is handled before the ordinary process jump table. |
| Saved process 1 | 0x394AC | 0x3A67C | Sets process 1, then RunStartScript. Afterwards selector 0 proceeds through the restored path; nonzero selector checks stage IDs 29..36 against mask 0xBF. A failed gate performs GameStart(false), GameSceneInit, sets process 2 and plays BGM 3. |
| Saved process 5 or 6 | 0x39534 | 0x3A704 | Calls RunStartScript, sets process 5, displays BaseSelectInfo, and plays BGM selector 3. |
| Saved process 7–9, 12–17, or values above the ordinary jump table | 0x39630 | 0x3A838 | Calls RunStartScript, then checks Game +0xA87C: value 4 shows FullItemMessage; otherwise sets dialog mode 0. It then restores process 9 and the associated base/army state. Process 18 is already handled by the special pre-branch and does not reach this row. |

Saved process values 0, 2, 3 and 4 take GameStart(false)/GameSceneInit restoration paths without RunStartScript. Saved process values 10 and 11 route to Result/GameOver; values 19, 20 and 21 route to GameOver, Ending and Congraturation respectively, without the generic RunStart call. Values outside the process jump table follow the generic default branch only where the native surrounding bound logic allows that path; do not treat the setter's maximum accepted value as proof of a valid switch case.

### Relative order against EventCtrl

GameScene's normal order is:
1. updateFlagAnimation and updateDialog;
2. except process 8, call Script::EventCtrl();
3. call Script::isRun() and, if a script is active, return unless process is 20;
4. dispatch the current Game process handler (including updatePreEvent=1, updateFadeIn=2, updateStageAnimation=3, updateMapView=4, updateWaitBaseSelect=7, updateGamePlay=9).

Therefore a RunStartScript call made inside one of those process handlers happens **after that GameScene invocation's EventCtrl call**. RunStartScript puts the deferred event into ReserveScript but does not execute it inline. The earliest ordinary command dispatch is the next GameScene update's EventCtrl call.

For Game::toStartAnimation specifically, RunStartScript is called before the method sets process 8. On subsequent GameScene updates, process 8 takes the early updateStartAnimation path and bypasses EventCtrl/isRun entirely. When the YAS animation ends, updateStartAnimation sets process 9. The next eligible GameScene update then enters the ordinary EventCtrl path and processes the reserved event.

The four suspendLoad calls likewise only reserve the restored event; suspendLoad itself does not call EventCtrl or ScriptFunc. The next GameScene update processes the reservation according to the restored process and the normal dialog/script guards.

This ordering explains when a deferred type-1 event becomes eligible for ScriptFunc execution, without assigning user-facing names to its descriptor type or claiming that every save/map path was exercised live.


## Suspend round-trip — complete Script queue and deferred event restoration

The pending type-1 index has now been checked through the outer Game suspend vector, the Script getter/setter, and the first post-resume scene update. Both ARM slices preserve the active event, the 16 pending-event queue entries, and the separate +0x118 deferred-start slot.

### The Script snapshot is included in the outer Game snapshot

Game::suspendSave(bool) calls Script::getSuspendSaveData() with Script at Game +0x04, then copies the returned vector into the outer Game suspend integer vector:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Game::suspendSave entry | 0x2BBAC | 0x2CAEC |
| Script::getSuspendSaveData call | 0x2C5EC | 0x2D52C |
| Copy Script vector into outer Game vector | 0x2C608 | 0x2D548 |

Therefore +0x118 is part of the actual Game suspend payload, not merely a standalone helper field.

### What the Script vector saves

The getter begins with:
- element 0: Script +0x108, active event index;
- element 1: the saved command cursor derived from Script +0x10C;
- element 2: Script +0x11C;
- element 3: Script +0x118, the deferred type-1 index.

It also serializes controller fields and arrays, including all sixteen pending-event queue words in the half-open Script range [+0xC8, +0x108). In the getter the source range is established at ARMv7 0x715D4–0x715E8 and ARMv6 0x72E04–0x72E1C; the loop walks the queue slots and appends their values to the vector (ARMv7 through 0x71850; ARMv6 through 0x72F80).

### setSuspendSaveData restores all sixteen queue entries

Script::setSuspendSaveData() restores the active event/cursor and +0x118 first:
- ARMv7 entry 0x70F34; writes +0x108, +0x10C, +0x11C and +0x118 at 0x70F40–0x70F60.
- ARMv6 entry 0x72760; matching stores at 0x7276C–0x7278C.

It then restores the other controller arrays, including the 20 substitution integers at Script +0x78..+0xC4, and copies the full queue range back into Script [+0xC8, +0x108):
- ARMv7 queue destination loop: 0x710A8–0x710D8.
- ARMv6 queue destination loop: 0x728D4–0x72900.

The destination loop terminates exactly at Script +0x108, so it restores 16 words from +0xC8 through +0x104. The queue is not omitted and is not left as whatever the preliminary map load happened to create.

### Restore order inside suspendLoad

The resume object is new, and startResumeGame(int) calls GameSceneInit, createTexture and then suspendLoad. Within suspendLoad:
1. It reconstructs saved map/stage inputs and calls GameStart(true) (ARMv7 0x38AE0; ARMv6 0x39CB0). This loads the selected map/event resource, runs LoadMapEvent, clears Script state, and executes EventDataInit for the newly loaded section.
2. After that initialization, suspendLoad calls Script::setSuspendSaveData (ARMv7 0x3926C; ARMv6 0x3A43C).
3. It immediately calls Script::getSuspendSaveData again (ARMv7 0x39278; ARMv6 0x3A448), reads the restored vector size and advances the outer payload cursor by that exact number of integers (ARMv7 0x39280–0x39294; matching ARMv6 code follows 0x3A448).
4. It then dispatches on the saved Game process at Game +0xA844.

Thus the type-0/type-1 events created by EventDataInit during the preliminary GameStart(true) are provisional. The saved active-event state, all 16 queue entries and saved +0x118 value are applied afterwards. In particular, the saved queue replaces the queue populated by that preliminary map load.

### Which saved process releases the restored +0x118 index

| Saved Game process | RunStartScript | Result for restored +0x118 |
|---|---|---|
| 18 | Yes: ARMv7 0x392BC / ARMv6 0x3A48C | Transfers the pending event to ReserveScript, then restores Result pre-suspend data and prepares the Result view through toResultScene(). |
| 1 | Yes: ARMv7 0x394AC / ARMv6 0x3A67C | First transfers the pending event. Selector 0 keeps this branch. For nonzero selector, the saved stage index must be 29..36 and its bit must intersect mask 0xBF. If that test fails, the branch calls GameStart(false), GameSceneInit and setProcess(2), reinitializing Script after the earlier RunStartScript call. |
| 5 or 6 | Yes: ARMv7 0x39534 / ARMv6 0x3A704 | Transfers the pending event, then restores process 5 and BaseSelectInfo. |
| 7–9, 12–17, including saved process 8 | Yes: ARMv7 0x39630 / ARMv6 0x3A838 | Transfers the pending event, restores dialog state, then sets process 9. A saved process 8 does not remain in the special process-8 start-animation path after this generic restore. |
| 0, 2, 3 or 4 | No | This branch calls GameStart(false), GameSceneInit and sets the restart/fade path. The earlier saved Script state is replaced by the newly loaded Script event state; this branch does not release the saved +0x118 index. |
| 10, 11, 19, 20 or 21 | No | These branches route to Result, GameOver, Ending or Congraturation handling without calling RunStartScript in suspendLoad. The restored +0x118 value is not released by this branch itself. |

The process-1 mask-failure case is a real exception: RunStartScript first transfers the saved +0x118 index, but a subsequent GameStart(false) reloads and reinitializes Script, so the early reservation does not survive that complete restore branch.

### First EventCtrl pass after resume

Manager::update() applies the queued scene change and then invokes the virtual update method of the currently mapped scene in the same Manager::update call:
- ARMv7: startChangeScene call 0xE03CC; current-scene lookup 0xE03D8; virtual update call 0xE03F4.
- ARMv6: matching addresses 0xE21CC, 0xE21D8 and 0xE21F4.

The new Game scene is installed before that virtual update call. Therefore the first post-resume Game::update may occur in the same Manager::update invocation that called startResumeGame; it is not inherently deferred to the next drawView callback.

There is still a Game-level gate: Game::update calls GameScene only when signed Game +0xABC0 is greater than 15; otherwise it only calls loadMapTexture. Once GameScene is reached, it calls EventCtrl first, then isRun, then process dispatch. Process 8 is the sole early special path that bypasses EventCtrl, but the generic suspendLoad branch converts saved process 8 to process 9 before returning.

RunStartScript only transfers the restored +0x118 index into ReserveScript; it does not execute ScriptFunc. At the first eligible EventCtrl pass, a restored active event at Script +0x108 is advanced first. The released type-1 event waits in the restored queue behind it. If there is no active event, ReserveScript may make the deferred event active immediately. Further queued events are promoted through ScriptFuncEnd as usual.

This establishes the static suspend ordering and queue preservation in both architectures. It is not a live runtime capture, and it does not prove that every saved process branch occurs in normal play.


### Type 0 / type 1 scheduling distinction

For a map's decoded event list:
- type 0: appearance-success → ReserveScript immediately during LoadMapEvent's EventDataInit loop;
- type 1: appearance-success → store one index in Script +0x118 → later RunStartScript call → ReserveScript → clear +0x118.

All 82 supplied type-0/type-1 descriptors have immediate appearance (+6=0). Neither group demonstrates a conditional appearance gate. The type-1 slot has only one pending index, and the current corpus has no section with multiple type-1 records. Nested command payload semantics are outside this bounded scheduling trace; their full raw records remain available in the parser/data archive.

### Suspend-save / resume round-trip for type-1 pending event

The pending event index at Script +0x118 is part of the actual Script suspend vector; the complete instruction-level trace is in [SCRIPT_SUSPEND_RESTORE_NOTES.md](SCRIPT_SUSPEND_RESTORE_NOTES.md).

- Game::suspendSave calls Script::getSuspendSaveData (ARMv7 0x2C5EC; ARMv6 0x2D52C) and copies the full returned vector into the outer save payload. The first four vector fields are Script +0x108, normalized max(+0x10C-1,0), +0x11C, and +0x118. The pending type-1 index is vector element 3 / byte offset +12.
- Game::suspendLoad restores the saved Game stage index, calls GameStart(true) and initially reloads map/event data, then calls Script::setSuspendSaveData (ARMv7 0x3926C; ARMv6 0x3A43C). The setter restores vector word 3 into Script +0x118 at ARMv7 0x70F60 / ARMv6 0x7278C. Its subsequent getSuspendSaveData call is only used to measure vector size.
- Ordinary suspendLoad restore branches then call RunStartScript. That transfers a pending index through ReserveScript and clears +0x118. ReserveScript activates it immediately when +0x108 is -1; otherwise it appends the pending event to the 16-entry queue while preserving the existing active event. The first ordinary GameScene EventCtrl/ScriptFunc pass occurs later, not inline in RunStartScript.
- Saved process 18 restores the embedded Result view but retains the Game scene at process 18. GameScene still calls EventCtrl before isRun/process dispatch (ARMv7 0x38810/0x38818; ARMv6 0x399D4/0x399DC); therefore a restored active event and any deferred +0x118 event queued behind it execute through EventCtrl while process 18 remains selected. Game::updateResult is held back by isRun until the Script queue drains. Exact Result vector and Result completion path are in docs/SCRIPT_SUSPEND_RESTORE_NOTES.md.
- Saved process 1 has a fallback branch: after RunStartScript, a failed nonzero-selector stage-mask check calls GameStart(false), which reloads the same stage and calls ScriptStackClear, clearing the first reservation. In the supplied data all type-1 records are immediate (+6=0), so EventDataInit can re-derive +0x118 during that reload; the event then awaits a later normal RunStartScript caller. Do not generalize this fallback to successful process-1 resumes or other saved processes.
- Saved processes 0, 2–4, 10–11 and 19–21 do not call RunStartScript immediately; do not claim immediate activation for them.



### Process 18 does run EventCtrl while the embedded Result display is active

The Result exit timing and next-map Script replacement are traced in docs/SCRIPT_SUSPEND_RESTORE_NOTES.md.

The subsequent non-final Story introduction sequence is also traced there: new map type0 reservations get the first eligible EventCtrl before process0 IntroductionText; process0 completion selects process2; selector0 FadeIn selects process4 and initializes MapView; selector0 updateMapView selects process3 and opens the stage YAS animation; when StageAnimation ends, updateStageAnimation sets process1 and calls RunStartScript (ARMv7 0x17178 / ARMv6 0x17D20), releasing the new type1 slot. Story selector0 then reaches toStartAnimation from updatePreEvent without an additional release because toStartAnimation's internal RunStartScript gate is selector1-only. Addresses and both-slice evidence are in SCRIPT_SUSPEND_RESTORE_NOTES.md. Result::show sets +0xC89/+0xC8A to zero; embedded toNextStage sets +0xC8B=1; updateFadeOut increments +0xC90 until >36, sets +0xC89=1, and Game::updateResult observes it through the exact alias Game +0x3165 = Result +0xC89. For a non-final Story stage, updateResult increments Game +0xA7E0, then GameStart(false) calls LoadMapData(true) synchronously. LoadMapEvent/ScriptStackClear therefore replaces the previous Script list during that call; type0 events reserve immediately, type1 repopulates +0x118. The current update's EventCtrl already ran before updateResult, so new records first dispatch on the following eligible GameScene update. Final stage9 goes to process21 without map reload/ScriptStackClear.

The process-18 draw switch does **not** follow the common Script overlay path. ARMv7 GameSceneDraw calls Result::draw at 0x3E528 and branches to epilogue 0x3E640, bypassing Script::DrawEventCtrl at 0x3E59C and Game::drawDialog at 0x3E5B4. ARMv6 GameSceneDraw (entry 0x3F708, reached from Game::draw at 0x3F9B0) calls Result::draw at 0x3F83C and branches to epilogue 0x3F954, bypassing Script::DrawEventCtrl at 0x3F8B0 and Game::drawDialog at 0x3F8C8. Thus Script can execute during process18, but the normal Script event overlay is not drawn on this branch. See docs/SCRIPT_SUSPEND_RESTORE_NOTES.md.

Game::toResultScene does not replace Manager's current scene. It sets Game process 18 and calls Result::show on the Result subobject at Game +0x24DC:
- ARMv7 toResultScene entry 0x34AB4; setProcess(18) call 0x34DA4; Result::show call 0x34D58.
- ARMv6 entry 0x35BA0; setProcess(18) call 0x35DA4; Result::show call 0x35E38.

The subsequent GameScene path is ordinary for process18 (only process8 bypasses EventCtrl):
- ARMv7 GameScene entry 0x387C8; EventCtrl at 0x38810; isRun at 0x38818; process18 updateResult branch at 0x38974.
- ARMv6 entry 0x3998C; EventCtrl at 0x399D4; isRun at 0x399DC; process18 table branch to updateResult at 0x39B38.

Thus EventCtrl/ScriptFunc is called before the active-script gate. While the restored Script event is active, GameScene returns before updateResult, but the Result display remains on process18 and EventCtrl gets subsequent update opportunities. If a saved active event exists, it runs/replays first and the released +0x118 event waits behind it in the Script queue; if none exists, the deferred event is activated by ReserveScript. The queue is advanced through ScriptFuncEnd as usual. The outer GameScene dialog guard may defer entry to EventCtrl for an update, but process18 itself is not a bypass.

When the Script controller becomes idle, a later process18 update reaches Game::updateResult and Result::update. Result::toNextStage advances the Result transition; for Story selector0, a non-final stage increments Game +0xA7E0 and calls GameStart(false), whose next LoadMapEvent/ScriptStackClear replaces the old Script event state with the newly loaded map's EventDataInit state. At the final Story stage (index9), updateResult switches to process21/Congraturation instead of reloading the map. Details, including Result's own four-word suspend vector and its separate +0xC74 reward-item field, are in docs/SCRIPT_SUSPEND_RESTORE_NOTES.md.

This statically proves exact suspend-vector preservation and the different active-versus-queued resume behavior in both ARM slices. It is not a live device resume capture.





The same serializer also rewinds the active nested-command cursor for replay. It saves max(Script +0x10C - 1, 0) as vector element 1; the setter restores that value directly. The Script vector omits +0x110 (operation state) and +0x114 (opcode-28 wait remainder). LoadMapEvent's ScriptStackClear leaves +0x110=-1, and the ordinary RunStartScript branches set +0xB48=1; ScriptFunc therefore dispatches the saved cursor index. For a command that advanced +0x10C before yielding, that index is the same command that last yielded, so it is reinitialized after resume. Examples include generalMessageScript, effectScript wait, fade/flash/tone/shake/map-scroll wait paths, and waitScript; opcode28 therefore restarts its full 2×argument update-pass count rather than resuming the old remainder. Detailed state-by-state evidence and porting caveats are in [SCRIPT_SUSPEND_RESTORE_NOTES.md](SCRIPT_SUSPEND_RESTORE_NOTES.md).

## EventCheck — event search, type dispatch, and deferred reservation

`Scene::Game::EventCheck(int,int,int,int)` is an adapter to the embedded Script object. It adds 4 to the Game pointer and forwards all four arguments unchanged:

| Slice | Game wrapper | Script dispatcher |
|---|---:|---:|
| ARMv7 | `0x14758` | `0x73DAC` |
| ARMv6 | `0x15200` | `0x755F0` |

Script::EventCheck calls GetTargetEvent(0, eventType, descriptorByte18): the native routine hardcodes search start index 0. Its four external arguments are (eventType, descriptorByte18, predicateValue, auxiliaryValue). It considers only records that pass IsEventAppear, compares the signed descriptor byte +1 with eventType, then compares signed descriptor byte +18 with descriptorByte18. If a candidate does not satisfy its type-specific check, the search resumes at the next event record. The type-specific handlers receive different values: CheckBaseEvent gets descriptorByte18, predicateValue and auxiliaryValue; CheckAreaEvent gets the candidate event index and predicateValue (army index), and does not read auxiliaryValue.

The event type selects a distinct check routine:

| Event type | Check routine |
|---:|---|
| 2 | `CheckBaseEvent` |
| 3 | `CheckAreaEvent` |
| 4 | `CheckExtraEvent` |
| 5 | `CheckTimerEvent` |

For type 4, `CheckExtraEvent` switches on its selector argument. Selector 1 (ARMv7 branch `0x6F8B0`, ARMv6 branch `0x710E0`) reads a two-byte value beginning at descriptor offset +19 through `FileManager::GetBuffTo2Byte`. That helper assembles a signed big-endian 16-bit value from the signed first byte and unsigned second byte. The branch returns true immediately for `0x270F`; otherwise it compares the value for equality with `Scene::Game::getTurnCount()`, which reads `Game +0xA7F8`. The third EventCheck argument is not used by this selector-1 branch. Selector 0 is a different branch: it reads the signed byte +19 and compares it with the third argument. Keep these selectors separate.

If the type-specific check succeeds, `Script::EventCheck` next tests `Scene::Game::hasWinner()`. When no winner exists, it calls `ReserveScript(eventIndex)`; otherwise it returns without reserving the event. `ReserveScript` first checks Script+0x108. When an active event exists, it scans the 16 integer slots at Script+0xC8 and stores the index in the first -1 slot; it does not deduplicate against existing indices. When there is no active event (`+0x108 == -1`), it takes the direct-activation branch: initializes Script+0x10C=0, +0x110=-1, +0x11C=-1 and +0x108=eventIndex rather than inserting it in the queue. If an active event exists but all sixteen queue slots are occupied, a separate fallback path (including Tutorial-specific handling) applies. Thus ReserveScript is not synonymous with enqueue; its effect depends on whether a script is currently active.

### Confirmed turnEnd trigger

Both ARM slices show that `Scene::Game::turnEnd()` calls the Game wrapper with **`EventCheck(4,1,0,0)`**. Because `turnEnd()` performs this check before incrementing `Game +0xA7F8`, the ordinary numeric comparison uses the pre-increment displayed turn count:

- ARMv7 call site: `0x1D550`; ARMv6 call site: `0x1E1F0`.
- The wrapper forwards the arguments unchanged to Script::EventCheck.
- Thus the search requires an appearing event with descriptor byte +1 = 4 and signed byte +18 = 1. The Extra Event selector is 1. Its signed BE16 value at descriptor offsets +19..+20 must equal `Game +0xA7F8` (the value returned by `getTurnCount()`), unless it is the special sentinel `0x270F`, which passes unconditionally. The third EventCheck argument, 0, is not read by this selector-1 path.
- On success, and only while no winner exists, the selected script is reserved for later EventCtrl processing.

This corrects the former argument order `EventCheck(0,4,1,0)`. Do not describe the turnEnd call as event type 0. A concrete nonzero bundled match is present in map.dat section 11; its descriptor and command list are documented in the following subsection.




## Bundled turnEnd-compatible event — map.dat section 11

The original reduced source archive contains a real event record satisfying the turnEnd() predicate. This is a static byte-level match, not a live runtime capture.

**Source and parse boundaries**

- map.dat SHA-256: b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177.
- One-based section 11 is zero-based section index 10, selected by the native MapData::readPackData selector-2 branch (fixed map.dat index 10). It is not one of the sequential Story sections selected through indices 0–9.
- File bounds: [0x1622B, 0x17856), section size 5,675 bytes.
- The section has 15×15 extents. Its control byte is 0x02 at section offset 0x91F; mode 2 consumes two one-byte prefix entries beginning at 0x920.
- The corrected 256-read cursor reaches event-count byte 0x1314, whose value is 11. All eleven 30-byte descriptors and their nested records parse exactly to section end; no trailing bytes remain.

**Matching descriptor**

Event index 5 (zero-based) starts at section offset 0x1492; its 30-byte descriptor is:

\`\`\`
060401040101000100008000000000000000010000000000000000000000
\`\`\`

The signed fields used by the native trigger are:

| Descriptor field | Value | Effect |
|---|---:|---|
| +1 (event type) | 4 | Candidate for the type-4 search |
| +6 (appearance condition) | 0 | IsEventAppear returns true immediately |
| +18 | 1 | Matches the second argument of GetTargetEvent |
| +19..+20 (signed BE16) | 0 | Matches Game +0xA7F8 == 0 under Extra Event selector 1 |
| +30 (signed BE16 nested count, immediately after descriptor) | 9 | Nine nested commands follow |

It is the first event in this section satisfying the type-4 / byte-+18-equals-1 search: the earlier type-4 descriptors have different byte-+18 values. turnEnd() calls EventCheck(4,1,0,0) before incrementing Game +0xA7F8; the ARMv7 call setup at 0x1D540–0x1D550 and ARMv6 setup at 0x1E1DC–0x1E1F0 agree. The wrapper forwards these values, and Script::EventCheck performs GetTargetEvent(0,4,1). For event type 4, argument 1 selects Extra Event selector 1; that branch reads signed BE16 at descriptor +19..+20 and compares it with getTurnCount(), except sentinel 0x270F, which passes unconditionally. When the check succeeds and there is no winner, the native path reserves event index 5 through ReserveScript.

This confirms that a supplied event record is eligible at displayed turn count zero. It does not by itself prove a live playthrough reached this branch or that a user saw the resulting dialog.

**Nine nested commands**

Each command below is shown as the resulting native command string (marker/opcode followed by its payload). The meanings are limited to handlers already established elsewhere in this note.

| Command index | Raw command bytes | Native operation |
|---:|---|---|
| 0 | 29 | Opcode 41: shared command-cursor advance; no dedicated handler |
| 1 | 12 00 0B 02 02 00 07 00 00 01 00 | Opcode 18: effect selector 11, placement mode 2, signed STATE_DATA index 0. Mode 2 resolves state 0's head-base index and starts the base-point YAS effect. Byte +10 is zero, so this command does not request the state-18 completion wait. |
| 2 | 13 00 | Opcode 19: shared command-cursor advance; no dedicated handler |
| 3 | 1C 0A | Opcode 28: wait value 10, stored as 20 Script wait-update passes |
| 4 | 00 0B A9 00 14 01 01 | Opcode 0: queues addEventText(20,11,1,0) |
| 5 | 1C 05 | Opcode 28: wait value 5, stored as 10 Script wait-update passes |
| 6 | 00 0C A9 00 14 01 01 | Opcode 0: queues addEventText(20,12,1,0) |
| 7 | 24 00 04 00 08 00 00 02 14 | Opcode 36: stores signed BE16 branch targets 4 and 8. The selection arrives separately through Game/UI state; choice labels are not established by this record. |
| 8 | 2A | Opcode 42: ends the current script function and may restore a saved parent script |

The opcode-28 counts are Script/EventCtrl update passes, not established wall-clock seconds or rendered frames. The message command's field 1 is the message lookup key; field 2 participates in name lookup. Do not assign player-facing labels to the two opcode-36 choices from the numeric branch targets alone.

The same descriptor predicate is present in the corresponding section 11 records of trial_map.dat and tgs2009_map.dat; their nested-command payloads are not needed to establish this map.dat example.

## ConditionCheck — numeric condition-type dispatch

Script::ConditionCheck(int, std::string const&, int, int) is at ARMv7 address 0x73408. IsEventAppear passes the signed event byte at record offset +7 as the condition-type selector and uses expression start offset 8.

The native dispatcher has six recognized numeric types:

| Condition type | Confirmed native behavior |
|---:|---|
| 0 | Resolves expression variables and compares the resulting signed values using an operator code |
| 1 | Reads a signed BE16 argument and tests a Script::EventFlag value; the top bit of a second byte is compared with the returned flag state |
| 2 | Calls Scene::Game::getItemCount(int,int) and compares the returned count with a stored byte |
| 3 | Routes to Scene::Game::isBaseUser, isHeadBase, or isEmptyBase, selected by a subcode in the condition data |
| 4 | Calls Scene::Game::isHeadEmpty(int) and combines the result with a stored boolean-like byte |
| 5 | Calls Scene::Game::isEntryState(int) and combines the result with a stored boolean-like byte |

For condition type 0, the code resolves an expression value using a signed character code at event offset +8 and a signed BE16 operand beginning at +9. The operation selector is the signed byte at +11:

| Operator byte | Comparison |
|---:|---|
| 0 | equal |
| 1 | not equal |
| 2 | less than |
| 3 | greater than |
| 4 | less than or equal |
| 5 | greater than or equal |

A signed byte at +12 controls an optional second expression-variable lookup. When it equals 1, the signed variable code at +13 is resolved using a signed BE32 operand beginning at +14; otherwise the signed BE32 operand at +14 is used directly. The dispatcher then compares the two resolved values with the operator at +11.

The comparison operand order is important. Let A be the first resolved value (the GetExpressionVariable result loaded into r8) and B be the second resolved value (the optional second GetExpressionVariable result or signed BE32 literal loaded into r0). The native switch evaluates B op A, not A op B. This is confirmed by the identical ARMv7 sequence at 0x734B8–0x73538 and ARMv6 sequence at 0x74CFC–0x74D80: opcode2 is true for B < A, opcode3 for B > A, opcode4 for B <= A, and opcode5 for B >= A. Equality/inequality are symmetric. Therefore, for the common variable-first/literal-second form, operator4 means literal <= variable (variable >= literal), while operator5 means literal >= variable (variable <= literal). Always preserve this operand order when describing thresholds; a label such as “variable <= literal” would reverse the native predicate.

For condition type 1, the function reads a signed BE16 bit index at the start of its condition payload (event descriptor +8..+9) and the signed selector byte at payload offset +2 (descriptor +10). It calls:

`Script::EventFlag(groupSelector, bitIndex, operation)`

with:
- `groupSelector = descriptor[+10] & 0x7F`;
- `bitIndex = signed_BE16(descriptor[+8..+9])`;
- `operation = 3` (the native `flopCheck` operation).

It then compares the returned 0/1 flag state with the high bit of descriptor byte +10. **The literal 3 is the operation argument, not the group selector.** This correction is cross-checked against the ARMv6 call at 0x74DCC and ARMv7 call at 0x735C8; both set r3=3, r1=byte&0x7F, and r2=the BE16 value before calling EventFlag.

The type-2 through type-5 operand layouts are detailed in the following subsection; keep condition categories numeric rather than assigning unproven scenario names.

The category dispatcher is bounded at 0..5. For a top-level category value greater than 5, both executable slices take the default branch and return 1 (ARMv7 compare at 0x73420, default return at 0x73778; ARMv6 compare at 0x74C68, default return at 0x74FC0). This applies to callers such as opcode-37 ifScript as well as IsEventAppear: an unsupported category does not return false; it is treated as a true condition. Preserve this native default when tracing raw script bytes.

No human-readable names are assigned to condition types. They are numeric script opcodes whose exact game meaning may be broader than the one consumer seen here.


## ConditionCheck operand layouts for types 2–5

The ARMv7 branch bodies were checked against the called Game methods, so the argument order below is not inferred from names alone. The payload base is the signed expression offset passed to ConditionCheck (8 in the IsEventAppear path).

### Type 2 — item-count threshold

The condition payload uses three bytes:

| Payload offset | Type | Argument |
|---:|---|---|
| +0 | s8 | STATE_DATA index; -1 selects the global item count |
| +1 | u8 | Item code passed to GetItemCount |
| +2 | u8 | Comparison threshold |

Call sequence:
- `Scene::Game::getItemCount(stateIndex, itemCode)` at ARMv7 0x187CC.
- When stateIndex is -1, the two-argument overload delegates to `getItemCount(itemCode)`, which counts matching item codes across all four STATE_DATA inventories.
- Otherwise it counts matching entries in the selected STATE_DATA inventory.
- ConditionCheck returns true only when the returned count is strictly greater than payload[+2].

The strict comparison is visible at 0x735F8–0x73600 (`cmp count, threshold`; true only for greater-than).

### Type 3 — base predicate selector

The condition payload uses three bytes:

| Payload offset | Type | Role |
|---:|---|---|
| +0 | u8 | Base index for subtypes 0 and 2; second argument to isHeadBase for subtype 1 |
| +1 | s8 | Subtype selector: 0, 1, or 2 |
| +2 | u8 | Owner/state argument or expected boolean, depending on subtype |

Dispatch:

- Subtype 0: calls `isBaseUser(baseIndex=payload[0], ownerState=payload[2]-1)`. The subtraction by one is performed by native code before the call. A payload value of 0 therefore maps to ownerState -1.
- Subtype 1: calls `isHeadBase(stateIndex=payload[2], baseIndex=payload[0])`. This argument order is independently confirmed by the callee at 0xFDE0: it indexes STATE_DATA with argument 1 and compares that record's +0x04 head-base field with argument 2.
- Subtype 2: calls `isEmptyBase(baseIndex=payload[0])`, then compares the result with the expected boolean `payload[2] == 1`.

Other signed subtype values return **true** from this branch: the native default target is the common return block that writes 1 to r0 (ARMv7 0x73778; ARMv6 0x74FC0). The portable implementation must preserve this surprising native default rather than treating an unsupported subtype as false. The bytes are preserved as raw numeric fields; do not rename the subtype selector or owner argument to a faction/territory concept without more consumers.

The three callees were checked directly in both ARM slices:

| Predicate | ARMv7 body | ARMv6 body | Exact data comparison |
|---|---:|---:|---|
| `isBaseUser(baseIndex, ownerState)` | 0x10270 | 0x10C4C | BASE_DATA +0x04 ownerStateIndex equals argument 2; no occupancy gate |
| `isHeadBase(stateIndex, baseIndex)` | 0xFDE0 | 0x107B8 | STATE_DATA +0x04 mainHeadBaseIndex equals argument 2 |
| `isEmptyBase(baseIndex)` | 0x1024C | 0x10C28 | BASE_DATA +0x00 baseTypeIndex equals -1 |

ConditionCheck category-3 branch sites: ARMv7 0x73608 (calls at 0x73670, 0x73680, 0x73690); ARMv6 0x74E50 (calls at 0x74EB8, 0x74EC8, 0x74ED8). The signed subtype byte is at descriptor +9; payload +8 and +10 are unsigned bytes.

Subtype 2 compares `isEmptyBase` with the boolean `payload[+2] == 1`. Its native branch clamps payload values greater than 1 to false; it does not treat arbitrary nonzero values as true.

The predicates are therefore directly supportable from the portable owner fields: BaseRuntimeRecord.ownerStateIndex/baseTypeIndex and StateDataRuntime.mainHeadBaseIndex. Invalid base/state indices that would reach native checked boost::array indexing must remain explicit portable unknown/fallback rather than indexing outside the owner arrays.

### Type 4 — head-presence predicate

The payload uses two bytes:

| Payload offset | Type | Role |
|---:|---|---|
| +0 | u8 | STATE_DATA index |
| +1 | u8 | Expected head-present boolean: 0 = no head base, 1 = head base present |

Calls `Scene::Game::isHeadEmpty(stateIndex)` at ARMv7 0xFDB8 / ARMv6 0x10790. The callee indexes the four-element STATE_DATA array and returns 1 exactly when its +0x04 head-base field equals -1 (ARMv7 0xFDC8–0xFDD8; ARMv6 0x107A0–0x107B0).

**Both ConditionCheck implementations were re-decoded directly from the supplied universal executable and have identical control flow:**

- ARMv7 category-4 entry: 0x736B8. It reads state index +8 and expected byte +9, calls `isHeadEmpty` at 0x736FC, then tests the returned value at 0x73700. If head-empty is zero, the branch at 0x7375C returns 1 only when expected byte == 1. If head-empty is nonzero, the branch at 0x7376C computes 1 - expected and the unsigned-borrow clamp at 0x73770 forces zero when expected > 1.
- ARMv6 category-4 entry: 0x74F00. It calls `isHeadEmpty` at 0x74F44 and branches at 0x74F48. The corresponding expected==1 branch is 0x74FA4; the head-empty branch computes 1 - expected at 0x74FB4 and clamps expected > 1 to zero at 0x74FB8.

Therefore the exact portable predicate is: expected byte must be 0 or 1, and it must equal **head presence** (`mainHeadBaseIndex != -1`). Equivalently, for valid boolean bytes only, `isHeadEmpty(stateIndex) != expectedByte`. The unguarded inequality alone is not equivalent for values > 1; those always return false in the native instructions.

### Type 5 — entry-state predicate

The payload uses two bytes:

| Payload offset | Type | Role |
|---:|---|---|
| +0 | u8 | STATE_DATA / entry-state bit index |
| +1 | u8 | Expected boolean (0 or 1) |

Calls `Scene::Game::isEntryState(index)` at ARMv7 0xE85C. The callee reads the bitfield at Game +0xA7EC, shifts by the supplied index, and returns that bit. ConditionCheck compares the result with payload[+1].


## Nested event record layout — native wire structure

The nonzero-event branch in Script::LoadMapEvent at ARMv7 0x742D8–0x74548 confirms the nested record boundaries. The supplied corpus contains nonzero event lists; map.dat section 11 above is a concrete parsed example that exercises this loader path.

When the event-count byte is nonzero, the loader repeats for each event:

1. Copy exactly 30 bytes into the event descriptor string stored in Script +0xB2C.
2. Read a signed BE16 nested-string count at descriptor offset +30. Store it in the integer vector at Script +0xB20.
3. Resize the per-event vector of strings at Script +0xB38 to that count.
4. For each nested record:
   - read one unsigned marker byte;
   - read one signed length byte;
   - resize the destination std::string to length + 1;
   - copy the marker into destination string byte 0;
   - copy exactly length payload bytes from source offset +2 into destination string bytes +1 onward;
   - advance the source cursor by 2 + length.

Thus the nested-record wire layout is:

| Relative offset | Type | Meaning |
|---:|---|---|
| +0 | u8 | Marker byte; retained as byte 0 of the resulting std::string |
| +1 | s8 | Payload byte count |
| +2 | length bytes | Opaque payload bytes copied to resulting std::string starting at byte 1 |

A zero length is valid: the resulting string still contains its one marker byte. Negative signed lengths are not valid for this loader path and are rejected by the read-only parser instead of being reinterpreted as large unsigned lengths.

Each event record is therefore 30 fixed bytes + 2 bytes for its nested count + the sum of its nested records (2 + signed_length each). The native copy/advance instructions show no per-record padding. The supplied archive currently has no nonzero event-count example at the corrected offsets, so this layout is not cross-validated against a real nonempty event list.

### Read-only parser

`tools/inspect_map_events.py` combines the native prefix/cursor tracer with a bounds-checked parser for the event count, 30-byte descriptors, signed BE16 nested counts, and marker/length/payload subrecords. For the 66 terminating sections, it parses 548 event descriptors and 12,955 nested strings and consumes every section exactly. Its JSON metadata reports the signed control byte, selector, prefix-byte count/grouping, table start, and event offset.

Run:

    python tools/inspect_map_events.py map.dat --section 11
    python tools/inspect_map_events.py tgs2009_map.dat --section 11 --json
    python -m unittest discover -s tests -v

Eight event-parser tests cover multiple events, nested strings, zero-length payloads, malformed/truncated counts and lengths, mode-prefix metadata, and opaque tail preservation. The full GitHub Actions suite also includes native C++ progression/resource and battle reference tests.

## Nested marker byte — Script::ScriptFunc command dispatch

The first byte of every nested std::string is not an arbitrary tag. Script::ScriptFunc() at ARMv7 0x73840 uses it as a numeric command opcode. It selects the current event's nested string using Script +0x108 (active event index) and Script +0x10C (nested command index), then dispatches byte 0 through a 43-entry jump table for values 0..42. The full nested string, including the marker byte, is passed to the selected handler.

| Opcode | Native handler / behavior |
|---:|---|
| 0 | Script::messageScript |
| 1 | Script::generalMessageScript |
| 2 | Script::sentenceScript |
| 3 | Script::expressionScript |
| 4 | Script::flagScript |
| 5 | Script::substituteScript |
| 6 | Script::timerScript |
| 7 | Script::itemScript |
| 8 | Script::entryScript |
| 9 | Script::setBaseTypeScript |
| 10 | Script::setBaseSoldierScript |
| 11 | Script::setBaseUserScript |
| 12 | Script::baseChainScript |
| 13 | Script::forbiddenScript |
| 14 | Script::winInfoScript |
| 15 | No dedicated handler in this dispatch; advance to next nested command |
| 16 | No dedicated handler in this dispatch; advance to next nested command |
| 17 | No dedicated handler in this dispatch; advance to next nested command |
| 18 | Script::effectScript |
| 19 | No dedicated handler in this dispatch; advance to next nested command |
| 20 | Script::fadeScript |
| 21 | Script::flashScript |
| 22 | Script::toneScript |
| 23 | Script::shakeScript |
| 24 | Script::mapScrollScript |
| 25 | Script::mapFillScript |
| 26 | Script::mapWriteScript |
| 27 | No dedicated handler in this dispatch; advance to next nested command |
| 28 | Script::waitScript |
| 29 | Increment Script +0x10C (nested command index) by one and return from this ScriptFunc call |
| 30 | (3,3), (3,5), (2,4), (4,4) | Appends four independent records to first vector (+0xA3E0); no lookup/erase |
| 31 | Script::bgmPlayScript |
| 32 | Script::sePlayScript |
| 33 | Script::stopBgmScript |
| 34 | No dedicated handler in this dispatch; advance to next nested command |
| 35 | Script::skipGotoScript |
| 36 | Script::yesNoScript |
| 37 | Script::ifScript |
| 38 | Script::gotoScript |
| 39 | Any supplied pair `(x,y)` | Appends one fixed-geometry record to first vector (+0xA3E0); no whitelist/lookup/erase |
| 40 | Script::gameEndScript |
| 41 | No dedicated handler in this dispatch; advance to next nested command |
| 42 | Script::ScriptFuncEnd; finishes the current script function |

For marker values 15, 16, 17, 19, 27, 34, and 41 the table targets the shared cursor-advance path at 0x73BB8; no separate handler is called. Values greater than 42 take the default path at 0x73BA0, which logs an invalid command marker before advancing.

### ARMv6/ARMv7 cross-check of the dispatch table

The final command slots were checked against the actual `Script::ScriptFunc()` instructions in both Mach-O slices, rather than inferred from the later section headings:

| Slot | ARMv7 jump-table entry → target | ARMv6 jump-table entry → target | Target |
|---:|---|---|---|
| 34 | 0x73948 → 0x73BB8 | 0x7518C → 0x753FC | Shared command advance |
| 35 | 0x7394C → 0x73B38 | 0x75190 → 0x7537C | `skipGotoScript` |
| 36 | 0x73950 → 0x73B48 | 0x75194 → 0x7538C | `yesNoScript` |
| 37 | 0x73954 → 0x73B58 | 0x75198 → 0x7539C | `ifScript` |
| 38 | 0x73958 → 0x73B68 | 0x7519C → 0x753AC | `gotoScript` |
| 39 | Any supplied pair `(x,y)` | Appends one fixed-geometry record to first vector (+0xA3E0); no whitelist/lookup/erase |
| 40 | 0x73960 → 0x73B88 | 0x751A4 → 0x753CC | `gameEndScript` |
| 41 | 0x73964 → 0x73BB8 | 0x751A8 → 0x753FC | Shared command advance |
| 42 | 0x73968 → 0x73BD8 | 0x751AC → 0x7541C | `ScriptFuncEnd` |

The indexed dispatch instruction and table begin at ARMv7 0x738B8 / 0x738C0 and ARMv6 0x750FC / 0x75104 respectively. Both architectures use the same slot-to-handler mapping. In particular, slot 34 is not `skipGotoScript`, slot 40 is not a shared advance, and only slot 41 is the shared advance in this final range. The detailed headings below have been aligned to this native table.

This table establishes the role of the nested string's leading marker and the numeric dispatch target for each command. The argument layouts and native behavior of the handlers analysed so far are documented in the following sections; the fixed 30-byte event descriptor and its nested command list are separate layers and must not be conflated.




## Event flag storage and opcode 4 (flagScript)

The shared native implementation is \`Script::EventFlag(int group,int bitIndex,int operation)\`:
- ARMv7: \`0x700C4\`;
- ARMv6: \`0x718FC\`.

The call arguments and bit-storage layout match in both slices. EventFlag rejects group indices outside 0..2, negative bit indices, and bit indices at or above the selected group's word count × 32. For a valid index it computes the 32-bit word and bit mask from \`bitIndex / 32\` and \`bitIndex % 32\`.

| Numeric group | Script-relative storage | Native array type | Capacity |
|---:|---:|---|---:|
| 0 | +0x14 | \`boost::array<int,8>\` | 256 bits |
| 1 | +0x34 | \`boost::array<int,1>\` | 32 bits |
| 2 | +0x38 | \`boost::array<int,16>\` | 512 bits |

The operation argument is a separate numeric field:

| Operation | Native helper | Effect |
|---:|---|---|
| 0 | \`flopClear\` | Clear the selected bit |
| 1 | \`flopSet\` | Set the selected bit |
| 2 | \`flopXor\` | Toggle the selected bit |
| 3 | \`flopCheck\` | Return 1 when the selected bit is set, otherwise 0 |

The native helpers use the same group-to-array mapping and bit mask in ARMv6/ARMv7. An unsupported operation returns zero without applying one of the four helpers.

**Save behavior:** after an EventFlag call for group 2 with any operation other than 3, the native common tail copies all 16 words at Script +0x38 into \`SaveData::Skip +0x28\` and calls \`SaveData::Skip::save()\`. The operation-3 check does not trigger this copy/save branch. Groups 0 and 1 do not take this EventFlag-specific save path. This describes the observed call path; it does not assert that every other save mechanism omits those flags.

### Opcode 4 — direct flag mutation from event commands

\`Script::flagScript(std::string const&)\` is:
- ARMv7: \`0x701FC\`;
- ARMv6: \`0x71A34\`.

Its five-byte command string is read as follows:

| Command offset | Type | EventFlag argument |
|---:|---|---|
| +1 | s8 | group selector |
| +2..+3 | signed BE16 | bit index |
| +4 | s8 | operation |

The handler passes these three values, unchanged, to \`EventFlag(group,bitIndex,operation)\`, ignores the returned value, and returns synchronously to ScriptFunc.

### Census of the supplied event commands

The 66 sections that complete the native cursor path contain 1,290 opcode-4 commands:

| Group | Clear (0) | Set (1) | XOR (2) | Check (3) | Total |
|---:|---:|---:|---:|---:|---:|
| 0 | 552 | 641 | 0 | 0 | 1,193 |
| 1 | 0 | 0 | 0 | 0 | 0 |
| 2 | 0 | 97 | 0 | 0 | 97 |
| **Total** | **552** | **738** | **0** | **0** | **1,290** |

Observed command bit indices are 0..70 in group 0 and 1..57 in group 2; every observed value is inside its native capacity. These are corpus observations, not the complete set of values accepted by the executable.

The 75 event descriptors that use a conditional appearance check all select ConditionCheck category 1. In every supplied example the group selector is 0; the stored bit index is one of 0..7, 11, 12, or 13. The high-bit expected state is 1 in 49 records and 0 in 26. The 75 checks therefore read group-0 flags; the corpus also contains group-0 and group-2 direct mutations. Group 1 and group-2 condition reads are supported by native code but are not demonstrated by this particular event-descriptor sample.

This ties the command writer and condition reader to the same three native flag arrays without assigning story-specific names to individual bits. The numeric bit IDs remain data, not inferred labels.


## Command argument layout — opcode 5 (substituteScript)

Script::substituteScript(std::string const&) is:
- ARMv7: 0x6F2C8;
- ARMv6: 0x70AD4.

The handler reads these command-string fields:

| String offset | Type | Native use |
|---:|---|---|
| +1 | u8 | BASE_DATA index |
| +2 | s8 | Soldier-word selector |
| +3 | u8 | Destination slot in the Script substitution array |
| +4 onward | — | Not read by this handler |

The destination slot at +3 is checked against 19 before any BASE_DATA lookup. Values 0..19 are accepted; values above 19 return synchronously without a write. The handler then obtains BASE_DATA[byte+1] and computes a signed integer according to byte +2:

- Selector 4: sum all five soldier words at BASE_DATA +0x08, +0x0C, +0x10, +0x14, and +0x18.
- Selector -1: read only the neutral soldier word at BASE_DATA +0x18. This path skips the Sally check.
- Any other selector: read the 32-bit word at BASE_DATA +0x08 + 4*selector. This is not locally range-checked by the native handler; preserve the signed value and bounds-check it in a portable implementation before reading the record.

For selector 4, the handler proceeds to the Sally check. For another selector other than -1, it proceeds to that check only when the selector equals Game +0xA7E8 (the active state). When the check is reached and Game::IsSallyBase(baseIndex) returns true, the handler adds the provisional Sally army's ARMY_DATA +0x08 soldier count, using Game +0xABB8 as the army index. The Sally mode/army lifecycle and its normal activation precondition are documented in ARMY_DATA_NOTES.md and GAME_SALLY_MODE_LIFECYCLE_AUDIT.md.

The computed value is stored in the 20-element integer array at Script +0x78, at index byte +3. This is the same array read by GetExpressionVariable type 6 (ARMv7 0x70240; ARMv6 0x71A78) and updated by expressionScript action selector 6. The earlier type-6/action-6 text above incorrectly labelled this as Game +0x78; it is Script +0x78. The array read/write path is therefore explicit: opcode 5 supplies a stored integer that expression-variable type 6 can later retrieve.

The handler returns 0 without changing Script +0x10C itself, so the common ScriptFunc postamble advances the cursor once. Byte +4 is not inspected.

### Real command-string census

The 66 terminating sections contain 12 opcode-5 strings:
- map.dat section 11: four;
- trial_map.dat section 11: four;
- tgs2009_map.dat section 11: four;
- freemap.dat: none.

All 12 resulting command strings are four bytes:
- `05 16 00 00`: six occurrences;
- `05 0C 00 00`: six occurrences.

Thus every observed command uses destination Script slot 0 and selector 0, reading soldier slot zero from BASE_DATA index 22 or 12 respectively. The selected base indices are data, not inferred faction or house names. No observed command exercises selector 4, selector -1, another soldier-word selector, or the Sally addition path; those branches above are established from the native code, not claimed as corpus examples.

## Command argument layout — opcode 6 (timerScript)

Script::timerScript(std::string const&) is:
- ARMv7: 0x6E1D4;
- ARMv6: 0x6F9D0.

The signed byte at command offset +1 selects the operation:

| Selector +1 | Native mutation |
|---:|---|
| 0 | Set bit 0 of Script +0x0C. Read signed byte +2; set bit 1 when it is nonzero, otherwise clear bit 1. Read signed BE16 at +3 and store that value multiplied by 30 at Script +0x10. |
| 1 | Clear bit 0 of Script +0x0C; preserve bit 1 and Script +0x10. |
| 2 | Set bit 0 of Script +0x0C; preserve bit 1 and Script +0x10. |
| Other | No timer-state mutation. |

The operation returns 0 for every selector; it does not change Script +0x10C, so ScriptFunc's common postamble advances the nested command cursor once.

The two bits have named native readers:
- Script::isTimerOn() returns Script +0x0C bit 0 (ARMv7 0x6DA34; ARMv6 0x6F230).
- Script::isTimerCountUp() returns Script +0x0C bit 1 (ARMv7 0x6DA40; ARMv6 0x6F23C).

Thus for selector 0, any nonzero signed byte +2 selects the count-up bit; zero clears it. Do not silently interpret the signed operand as a positive-only boolean. The BE16 operand is multiplied by 30 using integer arithmetic; it is not itself a wall-clock duration.

### CheckTimerEvent consumer

Event type 5 dispatches to Script::CheckTimerEvent:
- ARMv7: 0x6F730;
- ARMv6: 0x70F5C.

The event descriptor is mutated in place by this consumer. The observed gate and interval path are:

1. If signed descriptor byte +24 is nonzero, return false immediately.
2. Read signed BE16 at descriptor +22 as the current target value.
3. Read the Script timer value at Script +0x10 and the count direction from bit 1 of Script +0x0C.
4. When bit 1 is set, compare the target with the signed integer quotient of Script +0x10 divided by 30; the predicate passes when target <= quotient.
5. When bit 1 is clear, compare target with the signed integer value (Script +0x10 + 29) / 30; for the ordinary nonnegative timer domain this is the ceiling in 30-unit steps. The predicate passes when target >= that value.
6. If descriptor byte +21 is zero, set descriptor +24 to 1 and return true. This is the non-interval/one-shot path.
7. If descriptor byte +21 is nonzero, read signed BE16 interval at +19. With count-up bit set, add the interval to the target; the native terminal-boundary check compares the result with 0xA44B and sets +24 when the boundary is exceeded. With count-up bit clear, subtract the interval and set +24 if the result becomes negative. The updated value is written back as signed BE16 at descriptor +22 and the function returns true.

The bit-1 direction branch, target comparison, descriptor +21/+24 controls, and interval mutation are present in both ARM slices. The timer is not an autonomous wall-clock; its stored value is advanced by Game::TurnEndFunc as documented in the following subsection. No exact wall-clock duration is claimed.

### Real command-string census

The 66 terminating sections contain three opcode-6 strings:
- map.dat section 11: one;
- trial_map.dat section 11: one;
- tgs2009_map.dat section 11: one;
- freemap.dat: none.

All three resulting command strings are exactly `06 00 00 00 02`. They select operation 0, set timer-on bit 0, clear count-up bit 1, and store 2 × 30 = 60 at Script +0x10. The corpus does not demonstrate selector 1, selector 2, unsupported selectors, or count-up=true. The sampled payload is real production data, but its eventual UI display and live event timing have not been captured.




### Native timer event lifecycle — exact field alias and bundled trigger chain

The Script object is an embedded subobject of Scene::Game beginning at Game +0x04. This is directly visible in the Scene::Game::EventCheck(int,int,int,int) wrapper: it adds 4 to the Game pointer and forwards the four arguments unchanged to Script::EventCheck (ARMv7 wrapper 0x14758; ARMv6 wrapper 0x15200). Therefore:

- Script +0x0C is the timer flag byte at Game +0x10;
- **Script +0x10 is the same 32-bit field as Game +0x14**, not a separate timer counter.

The TurnEndFunc() timer block proves how this field advances:
- ARMv7 Scene::Game::TurnEndFunc() entry 0x25658; timer block 0x258EC–0x25980.
- ARMv6 entry 0x264AC; timer block 0x2672C–0x267D4.
- The function first calls Script::isTimerOn(). If bit 0 is clear, it skips the timer mutation and type-5 EventCheck.
- If timer-on is set, it calls isTimerCountUp(). With bit 1 set, it increments Game +0x14 by one and clamps against Script::getTimerMax(). With bit 1 clear, it subtracts one and clamps at zero.
- After storing the updated Game +0x14 value, it calls EventCheck(5,0,0,0): ARMv7 call 0x25980; ARMv6 call 0x267D4. The call is made once on each eligible TurnEndFunc invocation while timer-on is set, after the increment/decrement. The check is not made on the timer-off path.

TurnEndFunc() itself is called from updateGamePlay() only when GameScene reaches process 9 and its existing script/dialog gates permit that process. The dispatcher calls EventCtrl before checking isRun(). When a type-5 event is reserved during TurnEndFunc, that already-entered updateGamePlay pass completes; the active script then blocks later process-9 passes until it finishes. This is why the timer is measured in eligible TurnEndFunc passes, not every theoretical renderer callback.

**The supplied section-11 data provides a matching timer setup and timer event:**

| Pack | Event index (zero-based) | Section-relative descriptor offset | Descriptor / command facts |
|---|---:|---:|---|
| map.dat | 4 | 0x146C | Type 4; byte +6 = 0; byte +18 = 0; signed byte +19 = 5; one nested command 06 00 00 00 02 |
| trial_map.dat | 4 | 0x146C | Same descriptor and command |
| tgs2009_map.dat | 4 | 0x1475 | Same descriptor and command |
| map.dat | 6 | 0x14E6 | Type 5; byte +6 = 0; byte +18 = 0; +19..+20 = 0; nested count 4 |
| trial_map.dat | 6 | 0x14E6 | Same descriptor and four commands |
| tgs2009_map.dat | 6 | 0x14F2 | Same descriptor and four commands |

Both type-5 records pass through EventDataInit before checking. The type-5 initialization shown above sets:
- descriptor +21 from the original +18 byte (zero in these records);
- descriptor +18 to zero;
- signed BE16 descriptor +22..+23 from the signed BE16 at +19..+20 (zero in these records);
- descriptor +24 to zero.

This is why the CheckTimerEvent target is zero in this sample. The earlier stale description saying EventDataInit copied a BE16 from descriptor offset 0 was incorrect; both ARM slices read at +19 and write at +22 (ARMv7 0x73FDC–0x73FF4; ARMv6 0x75818–0x75838).

The type-4 setup record is matched by the actual UseItem caller:
- Game::UseItem(itemID,stateIndex) first computes the category itemID % 10.
- Before its category switch, it calls EventCheck(4,0,itemID,0). ARMv7 call setup 0x21C44–0x21C54; ARMv6 0x22A38–0x22A48. The third argument is the raw itemID; the stateIndex is not passed to this EventCheck.
- Extra Event selector 0 compares the signed descriptor byte +19 with that third argument. Thus the section-11 type-4 descriptor with +19 = 5 matches raw itemID == 5. itemID % 10 == 5 is the Shield category; upgraded item IDs with the same category but a different raw ID do not match this exact descriptor.
- The matching event contains only opcode 6 timerScript: 06 00 00 00 02. It turns timer-on on, selects count-down (bit 1 clear), and sets Game +0x14 / Script +0x10 to 60. The UseItem call is the proven native trigger signature for this event. **Correction:** selector-2 fixed-section runtime selection is established by `startTutorial()` (A7E4=2) → `GameStart(false)` → `LoadMapData(true)` → `MapData::readPackData` selector 2 → map.dat fixed zero-based index 10 (1-based section 11); see GAME_MAP_ZOOM_PINCH_NOTES.md section 8 and GAME_SALLY_MODE_LIFECYCLE_AUDIT.md section 43.

The matching type-5 record is a one-shot threshold check because initialized descriptor +21 is zero. Its four nested commands are:

| Command index | Raw command | Native operation |
|---:|---|---|
| 0 | 1C 0A | Opcode 28 wait: 10 × 2 = 20 Script/EventCtrl wait-update passes |
| 1 | 00 16 A0 00 14 01 01 | Opcode 0 queues addEventText(0,22,1,20) |
| 2 | 1C 0A | Another 20 Script/EventCtrl wait-update passes |
| 3 | 28 00 | Opcode 40 gameEndScript, selector/value 0 |

For this count-down/target-zero fixture, after each timer-on TurnEndFunc pass the checker compares target 0 against (Game +0x14 + 29) / 30. While the counter is positive, the quotient is at least 1 and the event does not match. On the pass which decrements the counter from 1 to 0, the quotient becomes 0, so the one-shot type-5 descriptor matches; CheckTimerEvent sets +24 to 1 and returns true. EventCheck then reserves the event if no winner exists. The script body is advanced by EventCtrl on a later GameScene update, not inline in the TurnEndFunc call that found it.

Consequently, the data contains a consistent numeric chain: raw item ID 5 can trigger the one-command timer setup event; its timer counts down by one per eligible process-9 TurnEndFunc pass; at zero the one-shot type-5 event reserves a four-command follow-up. This proves update-pass scheduling and descriptor behavior, not a live presentation capture. The ×30 configuration scale plus the app's configured 1/30-second EAGL interval makes 60 a nominal two-second timer under uninterrupted process-9 callbacks, but script gates, scene processes and delayed callbacks can extend wall-clock time. Do not model this as a guaranteed real-time two-second deadline.

## Event types 2 and 3 — CheckBaseEvent and CheckAreaEvent

The two non-timer spatial/event predicates are now traced from EventCheck through their ARMv6/ARMv7 implementations and real section data. The event type numbers remain numeric; they are not renamed as story-specific event categories.

### Shared argument mapping

Scene::Game::EventCheck(eventType,descriptorByte18,predicateValue,auxiliaryValue) adds 4 to the Game pointer and forwards all four parameters unchanged to the embedded Script object (Game wrappers: ARMv7 0x14758, ARMv6 0x15200). Script::EventCheck starts its target scan at event index 0.

For event type 2:
- The candidate descriptor is passed to CheckBaseEvent.
- Its +18 value is the descriptorByte18 filter/selector.
- predicateValue is interpreted as a BASE_DATA index and converted to a 10×10 base-grid point.
- auxiliaryValue is consumed by the selector-specific ownership or packed-nibble comparisons.

For event type 3:
- The candidate descriptor and its matching event index are passed to CheckAreaEvent.
- predicateValue is interpreted as an ARMY_DATA index.
- auxiliaryValue is not read by CheckAreaEvent in either slice.

### Type 2 — CheckBaseEvent

Native functions:
- ARMv7: Script::CheckBaseEvent at 0x6FCE4 (to 0x700BC).
- ARMv6: Script::CheckBaseEvent at 0x7151C (to 0x718F4).

The ARMv6 and ARMv7 instruction sequences have the same rectangle construction and selector dispatch.

**Base-index to grid-point conversion**

The third EventCheck argument is a linear BASE_DATA index. The routine computes signed integer quotient and remainder by 10 (truncation toward zero), then maps the base to the center point of its 3×3 logical cell:

| Coordinate | Native formula |
|---|---|
| grid X | 3 * (baseIndex % 10) + 1 |
| grid Y | 3 * trunc(baseIndex / 10) + 1 |

The descriptor uses signed bytes:
- +2 = rectangle start X;
- +3 = rectangle start Y;
- +4 = rectangle width;
- +5 = rectangle height.

Both coordinates must satisfy half-open bounds:
- startX <= gridX < startX + width;
- startY <= gridY < startY + height.

A failed rectangle test returns false before selector handling.

**Descriptor +18 selector behavior**

After the rectangle test, the handler switches on the signed descriptor +18 value. The matching EventCheck argument has already required this byte to equal descriptorByte18.

| Descriptor +18 | Native predicate after rectangle match |
|---:|---|
| 3 | Read signed bytes +19 and +20. Compare +19 with the high nibble of auxiliaryValue and +20 with its low nibble. A field value of 5 is a wildcard for that nibble. Both nibbles must match or be wildcard. |
| 4 or 5 | Read signed byte +19. Value 4 is wildcard; otherwise it must equal auxiliaryValue. Descriptor +20 is not read by this branch. |
| 6 | Evaluate an owner filter across every non-empty base in the same rectangle. Descriptor +19 is the owner filter; value 4 substitutes auxiliaryValue. Every occupied base found inside the rectangle must pass Game::isBaseUser(baseIndex,ownerFilter). A mismatch returns false; if the full 100-base scan completes, it returns true (including the no-occupied-base case). |
| Other values | Return true after the rectangle match; no additional selector-specific predicate is applied. |

Game::isBaseUser(baseIndex,ownerState) at ARMv7 0x10270 / ARMv6 0x10C4C simply compares BASE_DATA[baseIndex] +0x04 with ownerState and returns equality. In the +18=6 branch the native code tests all 100 base slots, skips isEmptyBase() entries, and checks only bases whose mapped grid point lies inside the same descriptor rectangle.

**Direct caller examples**

The native call sites show that the third argument is a base index selected by the caller, while the fourth argument depends on the caller's context:
- SetNewHead: EventCheck(2,5,STATE_DATA[state].headBase,stateIndex) — ARMv7 0x149CC / ARMv6 0x15474.
- ComputerMoveHead: EventCheck(2,5,selectedBase,stateIndex) — ARMv7 0x196BC / ARMv6 0x1A2F8.
- turnEnd: head-base and Field HQ target checks use EventCheck(2,1,baseIndex,stateIndex) and EventCheck(2,1,fieldHQTarget,0) — ARMv7 0x1D7CC / 0x1D8AC; ARMv6 0x1E46C / 0x1E54C.
- SetArmyMove: EventCheck(2,2,STATE_DATA[state].+0x0C,stateIndex) — ARMv7 0x22E28 / ARMv6 0x23C2C.
- BattleFunc: before ArmyArrival, calls EventCheck(2,2,ARMY_DATA[armyIndex].+0x14,0) — ARMv7 0x2F1D8 / ARMv6 0x30194.
- SetComputerBase: EventCheck(2,5,headBase,stateIndex) — ARMv7 0x2F7A0 / ARMv6 0x30768.
- DamageCalculate also calls type 2 with descriptor-byte filters 4, 6, and 5 during the post-battle/capture path — ARMv7 0x2EB90, 0x2EBC4, 0x2EC08; ARMv6 0x2FB3C, 0x2FB70, 0x2FBB4.

This is why the fourth argument must not be assigned one global meaning: the same predicate accepts a state index at some call sites, zero at others, and a packed nibble value on the selector-3 route. The supplied corpus contains no type-2 selector-3 record, so that packed-nibble branch has no bundled record exercising it.

### Type 3 — CheckAreaEvent

Native functions:
- ARMv7: Script::CheckAreaEvent at 0x6FB18 (to 0x6FCDC).
- ARMv6: Script::CheckAreaEvent at 0x7134C (to 0x71510).

The native method receives the matching event index and the ARMY_DATA index to test.

**Spatial test**

1. Read signed descriptor bytes +2 and +3, subtract one from each, and call Script::getEventPos(x-1,y-1). The helper resolves the event anchor using the script's native base-position interpolation; retain its returned map-space point rather than replacing it with a base index or screen coordinate.
2. Call Game::GetArmyPoint(armyIndex). This returns the current interpolated point of that travelling ARMY_DATA row using its route/progress state; see docs/ARMY_DATA_NOTES.md.
3. Subtract the event anchor from the current army point to obtain relative X and Y.
4. Read signed descriptor +4 and +5. The relative point must be inside the half-open rectangle:
   - 0 <= relativeX < descriptor[+4] * Game::getChipWidth();
   - 0 <= relativeY < descriptor[+5] * Game::getChipHeight().

A negative relative coordinate or a coordinate at/after either extent fails the area test.

**Army filter and side effects**

- Signed descriptor +19 is an army-owner filter. Value 4 is wildcard; otherwise it must equal Game::getArmyUser(armyIndex).
- If this owner check fails, the routine calls Game::setArmyEvent(armyIndex,-1) and returns false.
- If signed descriptor +20 equals 1, it reads Game::getArmyEvent(armyIndex). An equality with the current event index changes the return result to false to suppress a repeat match for the same event.
- On the geometry/owner-qualified path, it calls Game::setArmyEvent(armyIndex,eventIndex) and Game::setEventArmy(armyIndex) before returning the result. The writes still occur when the +20 duplicate check changes the return result to false; this is the literal native ordering.
- If the spatial test fails, it clears the army's event attribution through setArmyEvent(armyIndex,-1) and returns false.

The +20==1 duplicate-suppression branch is supported by code, but no supplied type-3 descriptor uses it (all forty records have +20=0).

**Direct caller**

The only direct type-3 Game::EventCheck call site in the retained code is in Scene::Game::BattleFunc's 30-entry army processing loop:
- ARMv7 call at 0x2F174;
- ARMv6 call at 0x30130.

It invokes EventCheck(3,0,armyIndex,0) with the current loop index from local stack slot +0x8C. The matching data records all have descriptor +18=0. The type-3 predicate therefore ties the scripted area to a moving army's position and owner during BattleFunc processing; it is not the turn timer or a generic render callback.

### Real-data census — 125 spatial event descriptors

The 66 sections that terminate the native event parser contain 85 type-2 and 40 type-3 descriptors.

**Type 2 — 85 descriptors**

- map.dat, trial_map.dat, and tgs2009_map.dat: 11 each (five in section 10 and six in section 11), 33 total.
- freemap.dat: sections 10 (5), 12 (12), 19 (7), 22 (2), 23 (2), 25 (11), 30 (9), 31 (1), 32 (1), and 33 (2), 52 total.
- Descriptor +18 values: 1=6, 2=6, 4=68, 6=5. There are no bundled examples of selector 3 or 5.
- For +18=4, descriptor +19 is 4 (wildcard auxiliary value) in 37 records; it is 0 in 19, 1 in 8, 2 in 2, and 3 in 2.
- For +18=6, all five records have descriptor +19=4 and therefore use the caller's auxiliary value as owner filter.
- Descriptor +20 is zero in all 85 records.
- 52 records appear immediately (+6=0). The other 33 use appearance-condition category 1 (+6=1, +7=1): all read a group-0 event flag; 24 require it clear and 9 require it set. Their bit indices are 0–7, 11, 12, and 13.
- Rectangle dimensions (+4 width, +5 height) occur as: 1×1 (71 records), 16×10 (5), 10×22 (4), 13×10 (4), and 16×13 (1).

**Type 3 — 40 descriptors**

- All forty are in freemap.dat: section 17 (24), section 19 (8), and section 33 (8).
- Descriptor +18 is zero in all records.
- Descriptor +19 owner filters: 0=12, 1=12, 2=8, 3=8.
- Descriptor +20 is zero in all records, so the duplicate-event suppression branch is not exercised by these records.
- All forty use appearance-condition category 1 and require a group-0 flag to be set. Bit indices are 0 (8 records), 1 (10), 2 (6), 3 (6), 4 (2), 5 (4), and 6 (4).
- Rectangle dimensions: 1×1 (24), 2×1 (8), 3×1 (4), and 1×3 (4).
- Nested command counts: 28 commands (8 records), 30 commands (23), and 33 commands (9).

These are static file/ARM findings. The corpus proves the wire values and native predicate, but it does not demonstrate a live playthrough through each Free Map scenario or prove a player-facing name for any numeric event field.


## Command argument layout — opcode 7 (itemScript)

Opcode 7 dispatches to `Script::itemScript(std::string const&)`:
- ARMv7 entry `0x6EB8C`, last instruction `0x6F0E8`;
- ARMv6 entry `0x70390`, last instruction `0x708EC`.

The instruction bodies have matching basic-block order and control flow. Corresponding PCs across this function differ by `+0x804`. Argument extraction is at ARMv7 `0x6EBA8–0x6EBC4` / ARMv6 `0x703AC–0x703C8`; the signed control-byte test is at ARMv7 `0x6EBC8–0x6EBE4` / ARMv6 `0x703CC–0x703E8`.

The handler reads three command bytes after the opcode:

| Command string offset | Type | Confirmed native use |
|---:|---|---|
| +1 | s8 | STATE_DATA selector. Selector 4 loops over all four states (indices 0–3); any other selector starts at that one state and sets the loop bound to selector+1. |
| +2 | s8 | Exact item value compared with and written into the five-slot inventory. Value 90 has a special path. |
| +3 | s8 | Signed mutation count/control. Zero is a no-op; positive and negative values select distinct scan/mutation directions. |

For each selected state, the handler accesses the five-integer array at `STATE_DATA +0x28`. The empty-slot sentinel is `-1`.

**Positive control — insert item values.** The handler scans slot indices 0 through 4 in ascending order. For each slot, it checks whether the current value is `-1`. An empty slot receives the command's item value and the remaining positive count is decremented. The scan stops when the count reaches zero or after all five slots have been checked. Occupied slots are never overwritten. The native positive path begins at ARMv7 `0x6ECAC` / ARMv6 `0x704B0`.

**Negative control — remove exact item values.** The handler scans slot indices 0 through 4 in ascending order and compares each value with the command's item value. On an exact match, it writes `-1` to that slot and increments the negative remaining count toward zero. It stops when the requested number of matches has been removed or after all five slots have been checked. The ordinary negative path begins at ARMv7 `0x6EC18` / ARMv6 `0x7041C`.

A zero control performs no inventory mutation. For non-special values, these branches therefore implement bounded slot insertion/removal, not a numeric quantity stored in an item slot. A positive count can fill multiple currently empty slots; a negative count can clear multiple exact-value matches. If there are insufficient empty slots/matches, the routine stops at the five-slot boundary without replacing unrelated contents.

**Special value 90:** positive control logs an error and returns without changing inventory. The non-positive path has a separate slot-selection branch; do not silently fold value 90 into the ordinary exact-value insertion/removal description.

Relevant consumers of the same inventory:
- `Scene::Game::getItemCount(stateIndex,itemValue)` (ARMv7 `0x187CC`) counts exact-value matches across the five slots; state index -1 selects the aggregate count across all four states.
- `Scene::Game::GetItemIndex(stateIndex,itemValue)` (ARMv7 `0xFE44`) also examines those five slots but uses the item value's last decimal digit when comparing item classes. This is separate from exact-value counting; do not normalize stored values when parsing opcode 7.

The same branch behavior is present in both ARM slices; the map-31 startup example and its five concrete item values are recorded in `docs/FREEMAP_STARTUP_EVENT_TRACE_NOTES.md`, section 4.1.
## Command argument layout — opcode 8 (entryScript)

Opcode 8 dispatches to `Script::entryScript(std::string const&)` at ARMv7 address 0x6D884.

| Command string offset | Type | Meaning |
|---:|---|---|
| +1 | s8 | Entry-state bit index |

The handler:
1. Reads the current 32-bit entry-state bitfield at `Game +0xA7EC`.
2. Computes `1 << signed_byte(+1)`.
3. ORs that bit into the existing field and writes the result back to `Game +0xA7EC`.
4. Returns 0; it does not clear a bit.

The read-side consumer is `Scene::Game::isEntryState(int)` at ARMv7 0xE85C, which tests the same bitfield using the supplied index. ConditionCheck type 5 also calls this read-side method. Therefore opcode 8 is a one-way bit-set operation for the entry-state field.


## Command argument layout — opcode 9 (setBaseTypeScript)

Opcode 9 dispatches to Script::setBaseTypeScript(std::string const&) at ARMv7 address 0x6E8C4.

| Command string offset | Type | Confirmed native use |
|---:|---|---|
| +1 | s8 | STATE_DATA selector; -1 means use the explicit base index at +2 |
| +2 | s8 | Explicit BASE_DATA index, used only when +1 is -1 |
| +3 | s8 | New base_type_index to store in BASE_DATA |

Selection:
- If byte +1 is -1, the routine takes the BASE_DATA index from signed byte +2.
- Otherwise it indexes STATE_DATA[byte +1] and reads that record's head-base index at STATE_DATA +0x04. If that field is -1, it logs an error and returns without changing the map.
- The selected BASE_DATA record is then addressed by the resolved base index.

The routine writes signed byte +3 to BASE_DATA[baseIndex] +0x00, the base_type_index field recovered from the map loader and gameplay getters. The same load/store sequence is present in ARMv6 at 0x70134–0x7013C (handler entry 0x700C0) and ARMv7 at 0x6E938–0x6E940 (handler entry 0x6E8C4): `ldrsb` reads command byte +3 and `str` writes it to BASE_DATA +0x00. There is no 0..7 type-range check in either handler.

When the new type is not -1, the handler returns after that store. When the new type is -1, it takes a cleanup path:
- sets BASE_DATA +0x1C and +0x28 to -1 and +0x30 to 0;
- if Game +0xA624 equals the removed base index, replaces that Game field with the head-base index from STATE_DATA selected by Game +0xA7E8;
- scans all four STATE_DATA entries and clears several references equal to the removed base index. The directly observed fields include STATE_DATA +0x04, +0x08, and +0x10; some related 10-element arrays are also reset by the same branch.

The routine's selection logic and the BASE_DATA +0 write are fully traced. I am keeping the other per-base and STATE_DATA cleanup offsets numeric until their readers/writers are mapped; they should not yet be named as destination, transport, or ownership fields.


## Command argument layout — opcode 10 (setBaseSoldierScript)

Opcode 10 dispatches to `Script::setBaseSoldierScript(std::string const&)` at ARMv7 `0x6F3B4` / ARMv6 `0x70BC8`. ScriptFunc callsites are ARMv7 `0x73A14` and ARMv6 `0x75258` (section 30 of `GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`).

| Command string offset | Type | Confirmed native use |
|---:|---|---|
| +1 | s8 | STATE_DATA selector; -1 means use the explicit base index at +2 |
| +2 | s8 | Explicit BASE_DATA index, used only when +1 is -1 |
| +3..+4 | s16 BE | Soldier-value argument read by FileManager::GetBuffTo2Byte |
| +5 | s8 | Selects one of two mutation paths |

Base selection matches opcode 9:
- If byte +1 is -1, signed byte +2 is the BASE_DATA index.
- Otherwise the handler reads the head-base index at STATE_DATA[byte +1] +0x04. A value of -1 logs an error and returns.
- If Game +0xA7E4 equals 2, the handler returns without changing soldier data.

When byte +5 is nonzero, the handler calls `Scene::Game::AddSoldier(baseIndex, BASE_DATA[baseIndex].owner_state_index, value)`. The paired calls are ARMv7 `0x6F468` and ARMv6 `0x70C7C`; this route bypasses the setter's direct `IsSallyBase`/provisional-row branch.

When byte +5 is zero:
- The BE16 value must be in the range 1..999. The native code subtracts one and rejects the command if the result is unsigned-greater than `0x3E6`, which excludes zero and values above 999.
- It calls `Scene::Game::IsSallyBase(baseIndex)` (ARMv7 `0x6F488`; ARMv6 `0x70C9C`). When false, the full requested value is committed. When true, the handler reads the provisional row through `Game +0xABB8`, stores `min(current ARMY_DATA +0x08, value-1)` back to that row, and computes the remainder `value - resulting ARMY_DATA +0x08` for the base update.
- If that resulting provisional soldier count is zero, it calls `ArmyInit(Game +0xABB8)` (ARMv7 `0x6F50C`; ARMv6 `0x70D20`) and then clears `Game +0xA698` (stores `0x6F518` / `0x70D2C`). It does not clear the scalar `+0xABB8`.
- The final BASE_DATA write depends on `owner_state_index`:
  - owner `-1`: writes to soldier `BASE_DATA +0x18` and dispatch `BASE_DATA +0x9C`;
  - owner `0..3`: writes to soldier `BASE_DATA +0x08 + 4*owner` and dispatch `BASE_DATA +0x8C + 4*owner`.
- No pending-send word at `BASE_DATA +0xA0..+0xB3` is read or written. Paired store addresses and the zero-count branch are in lifecycle audit section 30.

The first field family +0x08..+0x18 is consumed by `GetBaseSoldier()`. That getter selects the slot matching owner_state_index, or slot 4 for a neutral base. For a Sally base belonging to the currently selected state, it adds the active ARMY_DATA soldier value to the stored BASE_DATA value. The second family `+0x8C..+0x9F` is identified as the five-slot dispatch pool in `BASE_DATA_NATIVE_SNAPSHOT.md`; this handler writes the matching dispatch slot alongside the soldier slot. The five pending-send words start separately at `+0xA0` and are untouched here.

Do not merge the +5 branches into one generic soldier setter: one delegates to AddSoldier, while the other performs a bounded direct update and has special Sally-base arithmetic.


## Command argument layout — opcode 11 (setBaseUserScript)

Opcode 11 dispatches to Script::setBaseUserScript(std::string const&) at ARMv7 address 0x6F138.

| Command string offset | Type | Confirmed native use |
|---:|---|---|
| +1 | s8 | STATE_DATA selector; -1 means use the explicit base index at +2 |
| +2 | s8 | Explicit BASE_DATA index, used only when +1 is -1 |
| +3 | s8 | New owner/state selector passed to AddSoldier and SetBaseUser |
| +4 | s8 | Nonzero enables the optional STATE_DATA head-base assignment |

Base selection matches opcodes 9 and 10:
- If byte +1 is -1, signed byte +2 supplies the BASE_DATA index.
- Otherwise the handler reads the head-base index at STATE_DATA[byte +1] +0x04. If that field is -1, it logs an error and returns.
- The selected BASE_DATA record's current owner_state_index is read at +0x04.

Before changing ownership, the handler obtains the base's current soldier value:
- if the base is owned, it reads BASE_DATA +0x08 + 4*owner_state_index;
- if the base is neutral (owner_state_index -1), it reads BASE_DATA +0x18.

It then calls Scene::Game::AddSoldier(baseIndex, newOwnerState, currentSoldierValue), followed by Scene::Game::SetBaseUser(baseIndex, newOwnerState). This call order is explicit in the instructions at ARMv7 0x6F1E0–0x6F204: soldier transfer precedes the owner-state change.

After SetBaseUser, the handler clears soldier-value slots for all owner indices other than the command's byte +3. It tests the selected index against 0, 1, 2, 3, and 4 and clears the corresponding BASE_DATA fields +0x08, +0x0C, +0x10, +0x14, or +0x18 for every nonmatching slot. It also sets BASE_DATA +0x1C to -1.

If byte +4 is nonzero and the base's old owner_state_index was not -1, the handler writes this base index into STATE_DATA[byte +3] +0x04 (the head-base field). A neutral base does not take this optional head-base assignment path.

This confirms the order and data movement for a base-owner change. The two-argument overload `Scene::Game::SetBaseUser(int,int)` is a coordinate adapter, not a second ownership algorithm:

- ARMv7: `SetBaseUser(int,int)` at 0x2D890; ARMv6: 0x2E824.
- Input argument 1 is the flat BASE_DATA index; argument 2 is passed through unchanged as the new owner selector.
- It computes signed quotient `y = index / 10` and signed remainder `x = index - y*10` (division truncated toward zero), then tail-branches to `SetBaseUser(x,y,newOwner)`.
- The three-argument implementation reconstructs the BASE_DATA array index as `y*10 + x`, then performs the actual ownership transition.

The wrapper's divide/remainder sequence is byte-for-byte equivalent in ARMv6 and ARMv7. Therefore the script's `SetBaseUser(baseIndex,newOwner)` call does not use a different ownership path; it converts the flat record index to the 10×10 matrix coordinates expected by the core overload. Preserve byte +3 as a signed numeric owner/state selector and do not rewrite it into a display faction name at the resource-parser layer.


## Command argument layout — opcode 12 (baseChainScript)

Opcode 12 dispatches to Script::baseChainScript(std::string const&) at ARMv7 address 0x71FB4.

| Command string offset | Type | Confirmed native use |
|---:|---|---|
| +1 | s8 | Source BASE_DATA index |
| +2 | u8 | Direction slot 0..3 on the source base |
| +3 | u8 | Sixth argument to ArmyCarry; copied to ARMY_DATA +0x14 only in ArmyCarry's arrival branch |
| +4 | u8 | Value written to the two 32-bit directional fields at BASE_DATA +0x44 + 4*direction |
| +5 | s8 | Desired target BASE_DATA index; -1 means clear the source link |
| +6 | u8 | Direction slot 0..3 on the target base |
| +7 | s8 | Fifth argument to ArmyCarry; -1 selects ArmyArrival, other values are passed to ArmyVanish |

### Existing source link

The handler reads the source base's neighbor slot at BASE_DATA[source] +0x34 + 4*(byte[+2]).

- If that value is -1, there is no existing source link to process.
- Otherwise it calls GetChain(existingNeighbor, sourceBase). GetChain returns a reverse direction only when the target's corresponding neighbor slot points back to the requested base and the target BASE_DATA record is occupied.
- If the reverse link exists and the requested target (+5) and target direction (+6) are exactly that existing neighbor/reverse-direction pair, the handler skips the detach/carry operation; this is the unchanged-link case.
- Otherwise it calls ArmyCarry(sourceBase, sourceDirection, oldNeighbor, reverseDirection, signed_byte[+7], unsigned_byte[+3]), then clears the old neighbor's reverse link at BASE_DATA[oldNeighbor] +0x34 + 4*reverseDirection.

A missing reverse link is not treated as a reciprocal edge: the handler does not invent a reverse index. The map data and command logic therefore retain directed link slots and must not enforce graph symmetry globally.

### ArmyCarry — active army side effect

ArmyCarry is Scene::Game::ArmyCarry(int,int,int,int,int,int) at ARMv7 0x2CB90. It scans the 30-element ARMY_DATA array at Game +0x9D50 and looks for an active record matching either orientation of the supplied link tuple:

| ARMY_DATA offset | Compared argument in the forward match |
|---:|---|
| +0x0C | source base |
| +0x10 | source direction |
| +0x14 | target base |
| +0x18 | target direction |

The reverse match swaps source/target and their directions. In either orientation, the record must be active (ARMY_DATA +0 != -1).

Once a matching army is found:
- if argument 5 (script byte +7, signed) is -1, ArmyCarry copies argument 6 (script byte +3, unsigned) into ARMY_DATA +0x14 and calls ArmyArrival(armyIndex);
- otherwise it calls ArmyVanish(armyIndex, argument5);
- it clears the direction-occupancy value at BASE_DATA[source] +0x54 + 4*sourceDirection.

ArmyArrival performs the normal arrival/path/soldier update path. ArmyVanish calls ArmyInit to clear the active army record and may add a splash effect when its second argument is positive. These are native side effects; byte +7 is therefore a branch/vanish parameter, not a base index or direction.

If no active ARMY_DATA entry matches either orientation, ArmyCarry makes no army-record change. The surrounding baseChainScript still performs its link-slot operations.

### Requested target link

After handling the old source link, the handler processes byte +5 as the requested target:

- If byte +5 equals the old source neighbor, it returns through the unchanged-link exit.
- If byte +5 is -1, it clears BASE_DATA[source] +0x34 + 4*sourceDirection and writes byte +4 to the corresponding BASE_DATA +0x44 passability-rule slot.
- Otherwise it reads BASE_DATA[target] +0x34 + 4*targetDirection. If that target slot has a valid reverse chain, it calls ArmyCarry(target, targetDirection, oldTargetNeighbor, reverseDirection, byte[+7], byte[+3]) and clears the old target neighbor's reverse slot.
- It then writes the requested pair of neighbor references:
  - BASE_DATA[target] +0x34 + 4*targetDirection = sourceBase
  - BASE_DATA[source] +0x34 + 4*sourceDirection = targetBase
- It writes byte +4 into both matching passability fields:
  - BASE_DATA[target] +0x44 + 4*targetDirection
  - BASE_DATA[source] +0x44 + 4*sourceDirection

The command therefore can detach an old pair, optionally process an army travelling over that pair, and establish a new pair with a shared passability-rule value. The actual direction codes remain numeric 0..3; the command does not assign compass labels.

### Special map rewrite path

After selected detach/link updates, the handler calls Scene::Game::mapReWrite(int,int,int,bool) only when:
- Game +0xA7E4 equals 1;
- Game +0xA7E0 equals 23;
- the relevant base index is not -1.

It passes matrix coordinates read from BASE_DATA +0x7C/+0x80 and a boolean selecting the rewrite path. This updates the special map presentation/layout path; it is not part of the core BASE_DATA neighbor-link storage.


## Command argument layout — opcode 13 (forbiddenScript)

Opcode 13 dispatches to Script::forbiddenScript(std::string const&) at ARMv7 address 0x6E4B0.

| Command string offset | Type | Confirmed native use |
|---:|---|---|
| +1 | s8 | Zero clears the bit; any nonzero value sets it |
| +2 | s8 | BASE_DATA index |

The handler resolves BASE_DATA[byte[+2]], reads its 32-bit field at +0x2C, then:
- if signed byte +1 is zero, clears bit 0x02 with BIC;
- if signed byte +1 is nonzero, sets bit 0x02 with ORR.

The result is stored back at BASE_DATA +0x2C. The confirmed consumer is Scene::Game::ComputerInroad() at 0x23BD0: after IsPassable succeeds for a neighboring-base candidate, ComputerInroad tests the candidate's +0x2C bit 0x02 and skips that candidate when set. ComputerFunc() calls ComputerInroad before ComputerSendArmy/ComputerRetreat during the computer-turn update. Thus this opcode marks a base as excluded from the computer player's inroad selection; it does not remove the neighbor link or change IsPassable itself. The same +0x2C word also contains ItemDrop's independent one-shot bit 0x01. Preserve this field as a 32-bit bitfield, not a boolean. See MAP_RECORD_NOTES.md for the four directional reader sites.

## Command argument layout — opcode 14 (winInfoScript)

Opcode 14 dispatches to Script::winInfoScript(std::string const&) at ARMv7 address 0x6F0F0.

| Command string offset | Type | Confirmed native use |
|---:|---|---|
| +1 | u8 | Win-info / win-requirement message selector |

The handler:
1. Reads unsigned byte +1 and stores it in Game +0xA7F4.
2. Reads the current mode/scenario coordinates from Game +0xA7E4 and Game +0xA7E0.
3. Calls Scene::WarInfo::setWinRequirementsNo(modeX, modeY, selector) on the WarInfo object at Game +0x1464.

WarInfo::setWinRequirementsNo at ARMv7 0x8CC80:
- calls Event::Map::getMessageId(modeX, modeY, selector);
- passes the resolved message ID and the same coordinates to WarInfo::getText;
- creates/replaces the text texture at WarInfo +0x124 via ipl::Texture::createText.

Thus opcode 14 selects the text displayed in the WarInfo win-requirements area; the actual text is resolved through the event-map message table, not embedded in the command. The command handler stores the selector globally at Game +0xA7F4 and rebuilds the corresponding UI text.

### SDL Free Map implementation boundary (2027-01-01)

The SDL host handles opcode14 by storing the unsigned command byte in GameEngineState's `rawWordA7F4` projection, then resolving the same `(Game+0xA7E4, Game+0xA7E0, Game+0xA7F4)` tuple through `resolveEventTextMessage()` and the existing EventText localization tables. For a fresh Free Map GameStart, the host seeds the native initial selector100. The confirmed map32 vector maps `(mode=1,map=32,index=100)` to `(tableSelector=0,resourceKey=70)`, so the initial win-requirements string is taken from the loaded English `Game.strings` table. Opcode14 updates this selector and triggers a new lookup. The SDL overlay is a pragmatic presentation placement, not a reconstruction of native WarInfo texture geometry or `WarInfo::getText` formatting. Unknown creator vectors, empty vector rows, and unavailable localized keys remain hidden rather than being replaced with guessed text. Regression coverage verifies selector100→`{0,70}` and the explicit unsupported/empty cases; Windows x86/x64 builds the same lookup test.


## Command argument layout — opcode 18 (effectScript)

Opcode 18 dispatches to Script::effectScript(std::string const&) at ARMv7 address 0x72E64.

| Command string offset | Type | Confirmed native use |
|---:|---|---|
| +2 | s8 | Numeric effect selector |
| +4 | s8 | Placement/target mode selector |
| +5 | u8 | First effect argument; in map-coordinate branches it is matrix X |
| +6 | u8 | Second effect argument; in map-coordinate branches it is matrix Y |
| +10 | s8 | Nonzero enters Script wait/control state 18 after the effect handler path |

The handler ignores effect selectors <=9. For selectors >9, byte +4 selects the placement branch:

- Mode 1 returns without starting an effect.
- Mode 0 is the direct map-coordinate path.
- Mode 2 is a separate base/state path; only effect selector 11 is handled in this branch.
- Other mode values do not match the implemented 0/1/2 branches.

### Mode 0 — direct coordinates

The mode-0 branch uses unsigned bytes +5 and +6 as map matrix coordinates for the position lookup.

Recognized selector values:
- Selector 10 calls Script::playCannonEffect(byte[+5], byte[+6]).
- Selector 11 locates the BASE_DATA entry whose matrix_x/matrix_y at +0x7C/+0x80 match byte[+5]/byte[+6]. It loads the YAS animation resource lazily into the Script-owned animation object at Script +0x7C0, converts that base's hit-test origin (+0x84/+0x88) with Game::toLocalPoint, sets the animation position, makes it visible, and plays it.
- Selector 16 calls Script::playLava(byte[+5], byte[+6]).
- Selectors 18..23 initialize the generic effect path and store selector-17 (values 1..6) at Script +0x768. The handler also resolves a local position and initializes the corresponding effect state. Their six visual names are not assigned here.
- Other selectors above 9 have no identified dedicated effect branch in the observed code.

### Mode 2 — STATE_DATA head-base target

For effect selector 11, mode 2 reads byte +5 as a signed STATE_DATA index, then reads that state's head-base index at STATE_DATA +0x04. It resolves that BASE_DATA record's hit-test origin (+0x84/+0x88), converts it with Game::toLocalPoint, sets the same Script-owned YAS animation's position, makes it visible, and starts playback.

Byte +6 is not consumed by this mode-2 branch. The selected STATE_DATA index is signed; do not treat it as an unsigned matrix coordinate.

### Script wait flag

After the effect-specific branch, the handler reads signed byte +10. When it is nonzero, it:
- stores 18 at Script +0x110 (script wait/control state);
- increments Script +0x10C (current nested command index);
- returns 1 to the command dispatcher.

When byte +10 is zero, it returns 0. A nonzero value requests the state-18 completion gate; this is not a fixed-duration wait. The update, release, and rendering paths for state 18 are traced below.

The selector values and mode branches above are taken directly from the comparisons and calls in effectScript. The visual/game-facing names of generic selector values 18..23 remain unavailable because the referenced atlas is absent from the reduced archive; the wait flag requests release when the associated effect path completes.

### State 18 consumer — effect completion, not a timed wait

Script::EventCtrl() at ARMv7 0x73BF8 calls Script::EffectFunc() at 0x733A8 on its update path. EffectFunc checks Script +0x110:

- When the value is not 18, it returns without processing this effect wait.
- When the value is 18 and Script +0x75C is 0, it calls Script::updateBasePointEffect().
- When the value is 18 and Script +0x75C is 1, it calls Script::updateBaseCursorEffect().
- Other values of Script +0x75C do not take either update branch in this function.

updateBasePointEffect() is ARMv7 0x7080C / ARMv6 0x7203C:
1. Calls `yas::Animation::update()` on the Script-owned animation at +0x7C0.
2. Calls `yas::Animation::isPlayEnd()`.
3. When playback has ended, stores -1 in Script +0x110, releasing the effect wait.

Its render-side consumer, `drawBasePointEffect()` (ARMv7 0x70F08 / ARMv6 0x720D8), draws that same animation only while state +0x110 is 18 and mode +0x75C is zero.

updateBaseCursorEffect() is ARMv7 0x73348 / ARMv6 0x74B8C:
1. Reads the 32-bit value at Game +0xA690 and tests whether it is exactly divisible by 10. The multiply/shift sequence uses the signed divide-by-10 magic constant `0x66666667`, then compares the original value with quotient × 10.
2. If divisible by 10, toggles Script +0x764 between 0 and 1 (`flag = 1 - flag`).
3. Increments Script +0x760 on every call.
4. When the incremented counter is greater than 60, sets the vector end pointer at Script +0x770 equal to its begin pointer at +0x76C (clearing the pending marker positions), then stores -1 in Script +0x110.

The generic selector 18..23 branch uses a `std::vector<ipl::Vector2>` at Script +0x76C (begin/end/capacity at +0x76C/+0x770/+0x774), appends the resolved local marker position, lazily loads **`base_flash.png`** into the texture object at +0x778, initializes +0x760 to zero and +0x75C to one, and stores the marker subtype `selector - 17` (1..6) at +0x768. The `NSString` constant passed to `Texture::load()` resolves to the 14-byte path `base_flash.png` in the executable's constant-string data. ScriptInit resets +0x764 and +0x760 to zero and +0x75C to -1.

The render-side consumer is `Script::drawBaseCursorEffect()`, ARMv7 0x719A0 / ARMv6 0x731CC. It draws only while state +0x110 is 18, mode +0x75C is 1, and visibility flag +0x764 is zero. It iterates the Vector2 positions at +0x76C and draws 128×128 tiles from `base_flash.png` through the texture object at +0x778. Subtype +0x768 selects one of six 128×128 cells in the 512×512 atlas: zero-based tile index `subtype - 1`, column `index % 4`, row `index / 4`. The reduced source ZIP does not contain `base_flash.png`, so the six cells can be enumerated but their visual/game-facing names cannot be validated from this archive.

EventCtrl calls EffectFunc once per EventCtrl invocation; while state is 18 and mode is 1, that reaches updateBaseCursorEffect once per invocation. Therefore the cutoff is the 61st such update call (counter becomes 61), not a proven number of milliseconds or rendered frames. The modulo-10 test uses Game +0xA690; its real-world unit and update cadence are not assigned here.

The ARMv6 implementation matches the ARMv7 logic: same state/mode branches, modulo-10 toggle, counter threshold, vector clear, and drawing gate.

This is separate from opcode 28: Script::wait() only decrements Script +0x114 when +0x110 equals 28.

## Command argument layout — opcode 20 (fadeScript)

Opcode 20 dispatches to Script::fadeScript(std::string const&) at ARMv7 address 0x6D8AC.

| Command string offset | Type | Confirmed native use |
|---:|---|---|
| +1 | u8 | Fade direction/control; stored at Script +0x120. Value 1 selects the outgoing/reverse direction; other values take the forward direction |
| +2 | u8 | Drawing-style selector 0–3; stored at Script +0x124 and passed to drawSpecialFade |
| +3 | u8 | Red component for style 0; copied to Script +0x128 only when byte +2 is zero |
| +4 | u8 | Green component for style 0; copied to Script +0x12C only when byte +2 is zero |
| +5 | u8 | Blue component for style 0; copied to Script +0x130 only when byte +2 is zero |
| +6 | u8 | Duration parameter; doubled and stored at Script +0x138 |

The handler:
1. Stores byte +1 at Script +0x120 and byte +2 at +0x124.
2. If byte +2 is nonzero, clears Script +0x128, +0x12C and +0x130.
3. If byte +2 is zero, copies bytes +3, +4 and +5 to those three fields.
4. Resets Script +0x134 to zero.
5. Stores byte[+6] * 2 at Script +0x138.
6. Increments Script +0x10C (nested command index), stores 20 at Script +0x110, and returns 1.

### FadeFunc update and release

Script::EventCtrl() calls Script::FadeFunc() at ARMv7 0x6D7A8 in its update path.

FadeFunc:
- returns immediately when Script +0x120 equals -1;
- compares the progress counter at +0x134 with the target at +0x138;
- increments +0x134 by one per call while progress is below the target;
- at the target, if +0x120 equals 1, resets +0x120 to -1;
- if Script +0x110 is still 20, resets it to -1, allowing the nested command stream to continue.

Thus byte +6 controls a count of update passes equal to twice its value. This is not directly labelled as milliseconds or rendered frames; the proven unit is calls to FadeFunc through EventCtrl.

### Fade rendering consumer

`Script::DrawEventCtrl()` is called from the game draw path and has the same order in both executable slices:
1. Draw tone when Script +0x150 is not -1.
2. Draw fade when Script +0x120 is not -1.
3. Draw flash only when the countdown at Script +0x13C is odd.

`Script::drawFade()` forwards the following fields to `Scene::Base::drawSpecialFade` (ARMv7 0xCA14; ARMv6 0xD374):
- style = Script +0x124 (opcode byte +2);
- progress = Script +0x134;
- duration = Script +0x138;
- three colour components = Script +0x128/+0x12C/+0x130 (opcode bytes +3..+5);
- outgoing-direction flag = (Script +0x120 == 1).

The helper dispatches style values 0–3. Style 0 draws a full-screen colour rectangle over the 320×480 logical surface. Its alpha is `progress * 255 / duration` for the forward direction and `255 - progress * 255 / duration` when byte +1 is 1. At the end of the forward direction it leaves the opaque colour fill active; the outgoing direction reaches zero and FadeFunc disables the overlay.

Styles 1, 2 and 3 enter separate hard-coded rectangle-pattern drawing paths in the same helper. They use progress/duration to drive those patterns; the command handler clears the three RGB fields whenever style (+2) is nonzero. Their exact geometric meaning is not named by the executable and is deliberately left numeric. ARMv6 and ARMv7 have the same style dispatch and direction test.

The byte +1 field is therefore not the drawing-style selector: it controls fade direction and completion release. Byte +2 chooses the drawing style; only style 0 preserves the supplied RGB bytes.


## Command argument layout — opcode 21 (flashScript)

Opcode 21 dispatches to Script::flashScript(std::string const&) at ARMv7 address 0x6D92C.

| Command string offset | Type | Confirmed native use |
|---:|---|---|
| +1 | u8 | Red channel input; logical shift right by 1, then stored at Script +0x140 |
| +2 | u8 | Green channel input; logical shift right by 1, then stored at Script +0x144 |
| +3 | u8 | Blue channel input; logical shift right by 1, then stored at Script +0x148 |
| +4 | u8 | Flash duration multiplier; shifted left by 2 and stored at Script +0x13C |
| +5 | u8 | Alpha channel; copied unchanged to Script +0x14C |

The handler then increments Script +0x10C (nested-command index), stores 21 at Script +0x110, and returns 1 to Script::ScriptFunc.

### Color and drawing path

Script::DrawEventCtrl() at ARMv7 0x70E9C checks the low bit of Script +0x13C:
- if the countdown is even, it returns without drawing the flash;
- if the countdown is odd, it calls Script::drawFlash().

Script::drawFlash() at 0x70D88 calls ipl::Graphic::fillRect(Rgba const&, float, float, float, float) with:
- color pointer = Script +0x140;
- origin = (0, 0);
- rectangle width = 320.0;
- rectangle height = 480.0.

The Rgba object is four 32-bit slots at Script +0x140..+0x14C. The fillRect implementation at 0x6B1E0 reads those four values and copies their low bytes into the OpenGL color array, confirming that the stored low-byte values are the red, green, blue, and alpha channels. The first three are halved by flashScript before storage; alpha is not.

### Duration and state release

Script::EventCtrl() at ARMv7 0x73BF8 decrements Script +0x13C once per call, clamping the result at zero. After storing the new value, it checks:
- new countdown == 1;
- Script +0x110 == 21.

When both are true it subtracts 22 from the state, changing 21 to -1. Thus the proven countdown starts at byte[+4] × 4 and advances in EventCtrl update passes; drawing is enabled only on odd countdown values. Do not equate these update passes with milliseconds or rendered frames without a separate scheduling trace.

### Interaction with the command dispatcher

The flash handler itself advances the nested-command index and returns 1, so that invocation of Script::ScriptFunc ends. State 21 is not one of ScriptFunc's unconditional early-return states (unlike 18, 24, 28/29, 0, and 36). On the next call, the general branch checks Script +0xB48: a nonzero byte continues command dispatch, while zero routes to ScriptFuncEnd(). That end routine sets Script +0x110 to -1 and ends the event scene. Therefore state 21 is a flash/countdown marker, not a standalone unconditional script wait gate like state 18 or wait state 28.


## Command argument layout — opcode 22 (toneScript)

Opcode 22 dispatches to Script::toneScript(std::string const&) at ARMv7 address 0x6D990.

| Command string offset | Type | Confirmed native use |
|---:|---|---|
| +1 | u8 | Tone direction/state selector, stored at Script +0x150. Zero fades the overlay out; nonzero fades it in. |
| +2 | u8 | Duration in ToneFunc update passes, stored at Script +0x154. |
| +3 | u8 | Red channel, stored at Script +0x158. |
| +4 | u8 | Green channel, stored at Script +0x15C. |
| +5 | u8 | Blue channel, stored at Script +0x160. |
| +6 | u8 | Maximum alpha, stored at Script +0x164. |
| +7 | s8 | Wait flag. Nonzero requests Script state 22; zero does not wait. |

The handler also resets Script +0x168 (progress) to zero. If signed byte +7 is nonzero, it increments Script +0x10C, stores 22 at Script +0x110, and returns 1. If byte +7 is zero, it returns 0 so Script::ScriptFunc can advance the nested-command index through its common path.

### ToneFunc update and alpha interpolation

Script::EventCtrl() calls Script::ToneFunc() at ARMv7 0x70960 once per update pass.

ToneFunc:
- returns when Script +0x150 is -1 (tone overlay disabled);
- returns when progress (+0x168) is already >= duration (+0x154);
- otherwise increments progress by one;
- when the increment reaches the duration:
  - if tone selector (+0x150) is zero, sets +0x150 to -1, disabling the completed fade-out;
  - if Script +0x110 is 22, sets it to -1, releasing the optional command wait;
  - if Game +0xA7E4 equals 3, calls Scene::Game::toEndEpilogueMode().

A nonzero tone selector is not cleared at completion. It leaves the overlay active at its maximum alpha until another command changes or disables it. The zero selector clears the tone state at the end of its fade-out.

### Tone drawing

Script::DrawEventCtrl() at ARMv7 0x70E9C calls Script::drawTone() whenever Script +0x150 is not -1.

drawTone() at 0x70DC0:
1. Copies the RGB values at Script +0x158/+0x15C/+0x160 and the maximum alpha at +0x164 into a temporary Rgba.
2. Computes `scaled_alpha = max_alpha * progress / duration`.
3. If tone selector (+0x150) is zero, uses `alpha = max_alpha - scaled_alpha`; otherwise uses `alpha = scaled_alpha`.
4. Draws only when the resulting alpha is greater than zero.
5. Calls ipl::Graphic::fillRect over the full 320×480 rectangle at origin (0,0).

The Rgba slots are passed as four 32-bit values; Graphic::fillRect uses their low bytes as the actual OpenGL color channels. RGB is copied unchanged, while alpha is recalculated each draw pass.

### State 22 and script flow

State 22 is not processed by Script::wait() and is not one of ScriptFunc's unconditional early-return states. The explicit wait flag only sets the state; ToneFunc clears it when the progress counter reaches the duration. As with flash state 21, the general ScriptFunc path also checks Script +0xB48 to decide whether to dispatch another nested command or end the event scene. Do not model state 22 as a simple fixed-time wait without preserving that surrounding branch.


## Command argument layout — opcode 23 (shakeScript)

Opcode 23 dispatches to Script::shakeScript(std::string const&) at ARMv7 address 0x6E7D8.

| Command string offset | Type | Confirmed native use |
|---:|---|---|
| +1 | s8 | Shake motion mode, stored at Script +0x16C |
| +2 | s8 | Shake waveform/type selector, stored at +0x170 |
| +3 | u8 | Duration input; doubled and stored at +0x180 |
| +4 | s8 | X displacement/amplitude, stored at +0x184 |
| +5 | u8 | X waveform parameter, stored at +0x18C |
| +6 | s8 | Y displacement/amplitude, stored at +0x188 |
| +7 | u8 | Y waveform parameter, stored at +0x190 |
| +8 | u8 | Optional script-wait flag |
| +9 | u8 | Stored at +0x174; assigned/zeroed but no direct load exists in the retained ARMv6/ARMv7 Script routines |

The handler resets progress at Script +0x17C, clears current offsets at +0x04/+0x08, and stores the command arguments listed above. If byte +1 is -1, it also resets the waveform tick counter at +0x178 to zero.

The duration is exactly byte[+3] * 2 update passes. The wait flag is independent:
- byte +8 == 0: the command does not set state 23 and returns 0 to the dispatcher;
- byte +8 != 0 and byte +3 != 0: increments Script +0x10C, stores 23 at +0x110, and returns 1;
- byte +8 != 0 and byte +3 == 0: logs an error and returns 0; there is no finite duration with which to release the wait.

### ShakeFunc — motion modes and termination

Script::EventCtrl() calls Script::ShakeFunc() at ARMv7 0x6DDC8 once per EventCtrl update pass. When the stored motion mode at +0x16C is -1, ShakeFunc returns without changing the offsets.

ShakeFunc increments the signed 32-bit tick counter at Script +0x178 before calculating offsets. The native sequence is:

`tick = old_tick + 1`; when that result reaches `0x7FFFFFFF`, the stored tick wraps to zero. This is a 31-bit counter modulo `0x7FFFFFFF`, **not** a counter cycling through 0, 1, 2, 3. The separate progress counter at +0x17C is used for duration interpolation and is incremented later in the update. ARMv6 and ARMv7 contain the same arithmetic sequence at 0x6F5C0 and 0x6DDC8 respectively.

The motion mode at +0x16C and waveform selector at +0x170 are independent:

| Motion mode (+1 / Script +0x16C) | Confirmed behavior |
|---:|---|
| -1 | Inactive; ShakeFunc returns without updating offsets |
| 0 | With nonzero duration, scales each signed amplitude by progress / duration, then runs the selected waveform. At duration completion it changes to mode 1 and clears the duration field. |
| 1 | Uses the signed X/Y amplitudes at +0x184/+0x188 without duration scaling. A nonzero duration ends through ShakeInit. |
| 2 | Scales the signed X/Y amplitudes by (duration - progress) / duration, producing linear decay. A nonzero duration ends through ShakeInit. |
| Other values (including 3) | Zeroes the working amplitudes before waveform selection; they are not the random mode. |

For waveform selector (+2 / Script +0x170):
- 0 selects the periodic path described below.
- 3 selects random offsets, `Random(2*amplitude + 1) - amplitude`, independently for X and Y.
- Other values do not generate a new waveform value; the common tail still multiplies the stored offsets by 0.5.

### Exact waveform-selector-0 path

The +5 and +7 command bytes are unsigned per-axis periods, stored at Script +0x18C and +0x190. For each axis, with already mode-scaled signed amplitude `A`, period `P`, and updated tick `T`, the code computes:

- `Q = max(1, floor(P / 4))`
- `r = T % P`

The two axes do **not** use the same curve in their first quarter. The native branches are:

| Phase | X calculation | Y calculation |
|---|---|---|
| `r <= Q` | `trunc0(A * (2*Q - r) / Q)`, stored at +0x04 | `trunc0(A * r / Q)`, stored at +0x08 |
| `Q < r <= 2*Q` | `A - trunc0(A * (r-Q) / Q)`, but stored at +0x08 and later overwritten by the Y calculation | `A - trunc0(A * (r-Q) / Q)`, stored at +0x08 |
| `2*Q < r <= 3*Q` | `trunc0(A * (2*Q - r) / Q)`, stored at +0x04 | `trunc0(A * (2*Q - r) / Q)`, stored at +0x08 |
| `r > 3*Q` | `trunc0(A * (r-3*Q) / Q) - A`, stored at +0x04 | `trunc0(A * (r-3*Q) / Q) - A`, stored at +0x08 |

`trunc0` means signed integer division truncated toward zero, matching the native `__divsi3` helper. The order of division and subtraction is significant: in the second quarter the native code divides `A*(r-Q)` first, then subtracts that quotient from `A`. Replacing it with one division of an algebraically rearranged numerator can change values for non-divisible signed inputs.

The X second-quarter store is a real register/field quirk: the X branch writes that intermediate value into Script +0x08 rather than +0x04. The immediately following Y branch overwrites +0x08. Therefore X (+0x04) retains its previous value for that update; the Y result becomes the final +0x08 value.

After both axis calculations, the common tail converts them to float and multiplies both stored offsets by 0.5.

The native code has no explicit zero-period check before its signed remainder calls. The reference model rejects a zero period rather than inventing behavior for a native divide-by-zero input.

A read-only golden-reference implementation is provided in `tools/shake_waveform_model.py`. Its tests cover the 31-bit counter wrap, separate X/Y first-quarter curves, the X second-quarter store quirk, second-quarter truncation order, signed division toward zero, and a complete sample period. This is an analysis aid, not the game runtime.

A read-only golden-reference implementation is provided in `tools/shake_waveform_model.py`; its tests cover the counter wrap, quarter boundaries, signed truncation, the X second-quarter store behavior, distinct X/Y first-quarter curves, and signed truncation order. This is an analysis aid, not the game runtime.

The command byte +9 is stored at Script +0x174, but there is no direct load of this Script member in the retained ARMv6 or ARMv7 Script routines. In both slices, the only direct member references are the zeroing store in ShakeInit and the assignment store in shakeScript. No consumer is proven by the supplied binary; treat it as an unused/legacy field unless indirect use is independently demonstrated.

### Shake completion and camera/map integration

When progress reaches the configured nonzero duration:
- motion mode 0 changes to mode 1, clears +0x180, and retains the last computed displacement;
- motion modes 1, 2, and 3 call ShakeInit(), which sets mode +0x16C to -1, clears +0x174, and zeros the X/Y offsets at +0x04/+0x08.

If Script +0x110 is 23 at that completion point, ShakeFunc clears it to -1. Thus the optional wait in shakeScript is released by ShakeFunc reaching the duration boundary, not by Script::wait().

The Script object passed by Scene::Game is embedded at Game +0x04. Therefore Script +0x04/+0x08 are the same storage as Game +0x08/+0x0C. Scene::Game::drawMap() at ARMv7 0x29D8C reads Game +0x08 and +0x0C while calculating the map's rendered position. The shake is applied as a map-view displacement, not as a fullscreen overlay.


## Command argument layout — opcode 24 (mapScrollScript)

Opcode 24 dispatches to Script::mapScrollScript(std::string const&) at ARMv7 address 0x71C08.

| Command string offset | Type | Confirmed native use |
|---:|---|---|
| +1 | s8 | Target selector: STATE_DATA index, -1 for explicit map-grid coordinates, or 4 for the no-op return |
| +2 | u8 | Matrix X coordinate when byte +1 is -1 |
| +3 | u8 | Matrix Y coordinate when byte +1 is -1 |

Target selection:
- If byte +1 is 4, the handler immediately returns 0 without starting a scroll.
- If byte +1 is -1, it scans the 100 BASE_DATA records for the matrix coordinate pair (+2,+3), compares against BASE_DATA +0x7C/+0x80, and uses the matched base's map-position values at +0x84/+0x88.
- Otherwise it indexes STATE_DATA[byte +1], reads its head-base index at STATE_DATA +0x04, and uses that BASE_DATA record's map-position values at +0x84/+0x88. In the intended state-selection path, byte +1 is one of 0..3.

The chosen world position is converted with Scene::Game::worldToViewPos(). The handler stores:
- destination view position at Script +0x744/+0x748;
- normalized movement direction at Script +0x74C/+0x750.

It then increments Script +0x10C, stores 24 at Script +0x110, and returns 1. State 24 is an early-return state in Script::ScriptFunc, so later nested commands are held until MapScrollFunc finishes the move.

### MapScrollFunc — motion and completion

Script::EventCtrl() calls Script::MapScrollFunc() at ARMv7 0x7083C on each update pass. It only acts while Script +0x110 equals 24.

The function:
1. Reads the normalized direction at Script +0x74C/+0x750.
2. Multiplies the direction by the native step constant 0.06.
3. Adds that step to the current map-view position at Game +0xA648/+0xA64C.
4. Checks progress toward the stored destination at Script +0x744/+0x748.
5. When the target is reached or the movement would pass it, snaps Game +0xA648/+0xA64C to the exact destination, clears Script +0x110 to -1, and calls Scene::Game::limitScroll().

The movement speed is therefore a fixed 0.06 map-view units per MapScrollFunc update pass, not a duration read from the command. The command completes according to distance and the per-update movement step.

### Special scenario coordinates

After calculating the destination/direction, the handler checks Game +0xA7E0. For values 32 or 34 it zeroes the X movement component and replaces the target X with the current Game +0xA648 value. In those two scenario modes this path scrolls only along the other axis.


## Command argument layout — opcode 25 (mapFillScript)

Opcode 25 dispatches to Script::mapFillScript(std::string const&) at ARMv7 address 0x6E48C. It reads two unsigned bytes and forwards them unchanged:

| Command string offset | Type | Native use |
|---:|---|---|
| +2 | u8 | First map-fill key/selector argument |
| +3 | u8 | Second map-fill key/selector argument |

The handler calls Scene::Game::mapFill(byte[+2], byte[+3]) at ARMv7 0x2A9F0 and returns 0. It does not set a Script wait state or mutate BASE_DATA directly.

### Scene::Game::mapFill — scenario-specific override records

The callee switches on Game +0xA7E0 (scenario/mode ID) and operates on the first live OverrideMapChip vector beginning at Game +0xA3E0. Game has a second adjacent vector header at +0xA3EC, but this two-argument mapFill function's selector table and erase/insert/clear paths address only +0xA3E0. The second vector is reached by the separate mapReWrite overload path; do not infer its selector behavior from this function. ARMv6 (entry 0x2B908) and ARMv7 (entry 0x2A9F0) have matching switch tables.

Each OverrideMapChip record is 40 bytes:
- +0x00: key pair of two 32-bit integers;
- +0x08: source CGRect;
- +0x18: destination CGRect.

The constructor at ARMv7 0x3E728 copies those three components. Scene::Game::drawOverrideMap() at 0x20124 iterates the vector, uses the source CGRect for Texture::uv(), and draws the destination CGRect with the map-overlay texture at Game +0x53AC. The key pair is therefore the lookup identity for a visual map-overlay record; its two values remain numeric.

Confirmed scenario branches:

| Game +0xA7E0 | Behavior |
|---:|---|
| 20 or 35 | Searches the first vector at Game +0xA3E0 for key pair (+2,+3). If found, erases that OverrideMapChip; if absent, leaves the vector unchanged. |
| 29 | Searches the first vector at Game +0xA3E0. If the key is present, erases it and returns. If absent, adds a predefined OverrideMapChip only for numeric pairs (3,1), (3,7), (1,4), or (5,4). |
| 39 | Any supplied pair `(x,y)` | Appends one fixed-geometry record to first vector (+0xA3E0); no whitelist/lookup/erase |
| Other IDs | No mutation in this function. |

For selector 29, the four accepted pairs select four hard-coded source/destination rectangle combinations. Their exact `CGRect` components are assembled from floating-point literals by `Scene::Game::mapFill` at ARMv7 0x2A9F0 and ARMv6 0x2B908. The constructor receives the source rectangle first and the destination rectangle second; `drawOverrideMap` uses the source for `Texture::uv()` and the destination for placement.

| Command key pair | Source CGRect (x, y, width, height) | Destination CGRect (x, y, width, height) |
|---|---|---|
| (3,1) | (16, 176, 96, 320) | (736, 352, 96, 320) |
| (3,7) | (144, 208, 96, 288) | (736, 960, 96, 288) |
| (1,4) | (288, 224, 192, 64) | (448, 768, 192, 64) |
| (5,4) | (288, 352, 160, 64) | (960, 768, 160, 64) |

The two executable slices use the same rectangle values and pair-to-rectangle mapping. The numeric placements are now known; the game-facing names or narrative meanings of the four regions are still not established. Preserve the tuples as numeric data rather than inventing semantic labels.

The operation is a toggle/remove/add of visual override records under specific scenario IDs. It is not a general flood-fill or terrain edit, and it does not update the native BASE_DATA neighbor, passability, or base-type fields.


## Command argument layout — opcode 26 (mapWriteScript)

Opcode 26 dispatches to Script::mapWriteScript(std::string const&) at ARMv7 address 0x6E468.

| Command string offset | Type | Native use |
|---:|---|---|
| +2 | u8 | First map-rewrite selector/key |
| +3 | u8 | Second map-rewrite selector/key |

The handler forwards both bytes unchanged to Scene::Game::mapReWrite(int,int) at ARMv7 0x351E8, then returns 0. It does not set a Script wait state and does not directly write BASE_DATA.

### Scenario dispatch

mapReWrite switches on Game +0xA7E0. The recognised scenario IDs are 5, 7, 9, 18, 19, 20, 21, 26, 30, 33, 36, and 39. Other IDs take the default path and return without a map rewrite.

The function has two distinct presentation-data mechanisms:

1. Selectors 5 and 7 update the pair-keyed texture map at Game +0x5110 (`unordered_map<pair<int,int>, shared_ptr<ipl::Texture>>`) and then set the byte at Game +0xA88C to 1. The paired ARMv6/ARMv7 callers use these exact keys, resources and callsites:
   - **Selector 5:** ignores the command's supplied `(x,y)`, uses fixed map key `(2,1)`, and loads `map_st06_2_1_02.pvr` through `ipl::loadPvrPtr(NSString*)`. ARMv7: branch `0x352EC`, loader call `0x3532C`, flag write `0x35370`; ARMv6: branch `0x363F0`, loader call `0x36430`, flag write `0x36474`. The CFString/cstring pair is ARMv7 `0x101D6C -> 0xF6ED8` and ARMv6 `0x103D6C -> 0xF8ED8`; both cstrings resolve to `map_st06_2_1_02.pvr`.
   - **Selector 7:** uses the supplied signed `(x,y)` pair as the map key, formats `map_st08_%d_%d_02.pvr` with those same two values via `+[NSString stringWithFormat:]`, then loads the resulting NSString through `ipl::loadPvrPtr(NSString*)`. ARMv7: branch `0x35378`, format call `0x353C8`, loader call `0x353D8`, flag write `0x3545C`; ARMv6: branch `0x3647C`, format call `0x364CC`, loader call `0x364DC`, flag write in the common successful tail at `0x36560`. The format CFString/cstring pair is ARMv7 `0x101D7C -> 0xF6EEC` and ARMv6 `0x103D7C -> 0xF8EEC`; both cstrings resolve to `map_st08_%d_%d_02.pvr`.
2. Scenarios 9, 18, 19, 20, 21, 26, 30, 33, 36, and 39 construct 40-byte `Scene::OverrideMapChip` records. The record's key pair is at +0x00, source CGRect at +0x08, and destination CGRect at +0x18. Their destination container is scenario/pair-branch specific; do not assume every mapReWrite chip goes to the first `+0xA3E0` vector.

   - **Selector 9, key (9,4):** both ARM slices construct one record and push it to the **second** vector at Game `+0xA3EC`. ARMv7 branch begins `0x35464`, checks x==9 and y==4 at `0x3546C/0x35484`, calls `Scene::OverrideMapChip::OverrideMapChip` at `0x35510`, then calls the second-vector `push_back` at `0x355E8`. ARMv6 branch begins `0x36568`, checks at `0x36570/0x36588`, calls the constructor at `0x36614`, then the same second-vector push path at `0x366EC`.
   - The selector-9 `(9,4)` record has source CGRect `(16,16,96,192)` and destination CGRect `(1696,672,96,192)`. Both literal pools independently confirm these float values: ARMv7 targets `0x3620C` (16), `0x3623C` (96), `0x361C0` (192), `0x361C4` (1696), `0x36208` (672); ARMv6 targets `0x37320` (16), `0x37350` (96), `0x372CC` (192), `0x372D0` (1696), `0x3731C` (672).
   - **Selector 9, key (0,2):** both ARM slices construct a distinct record and push it to the **second** vector at Game `+0xA3EC`. ARMv7 branch begins `0x35530`, checks y==2 at `0x35534`, calls the chip constructor at `0x355C8`, then pushes at `0x355E8`. ARMv6 branch begins `0x36634`, checks y==2 at `0x36638`, calls the constructor at `0x366CC`, then pushes at `0x366EC`.
   - The selector-9 `(0,2)` record has source CGRect `(16,304,96,192)` and destination CGRect `(256,384,96,192)`. ARMv7 literal targets: `0x361C8` (304), `0x3620C` (16), `0x3623C` (96), `0x361C0` (192), `0x36228` (256), and `0x36248` (384). ARMv6 literal targets: `0x372D4` (304), `0x37320` (16), `0x37350` (96), `0x372CC` (192), `0x3733C` (256), and `0x3735C` (384).
   - **Selector 9, key (0,9):** both ARM slices construct its distinct record and push it to the **second** vector at Game `+0xA3EC`. ARMv7 branch begins `0x35764`, checks y==9 at `0x35768`, calls `Scene::OverrideMapChip::OverrideMapChip` at `0x35808`, then follows the second-vector push at `0x355E8`. ARMv6 branch begins `0x36868`, checks y==9 at `0x3686C`, calls the constructor at `0x3690C`, then follows the second-vector push at `0x366EC`.
   - The selector-9 `(0,9)` record has source CGRect `(304,144,192,352)` and destination CGRect `(256,1216,192,352)`. ARMv7 literal targets: `0x361DC` (144), `0x361C8` (304), `0x361C0` (192), `0x36210` (352), `0x36228` (256), and `0x36204` (1216). ARMv6 literal targets: `0x372E8` (144), `0x372D4` (304), `0x372CC` (192), `0x37324` (352), `0x3733C` (256), and `0x37318` (1216).
   - **Selector 9, key (1,7):** both ARM slices dispatch on `x==1`, then check `y==7`, construct a distinct record and push it to the **second** vector at Game `+0xA3EC`. ARMv7 dispatch branches at `0x36B44` to `0x355F0`, checks `y==7` at `0x355F4`, calls `Scene::OverrideMapChip::OverrideMapChip` at `0x35690`, and joins the second-vector push at `0x355E8`. ARMv6 dispatch branches at `0x37C58` to `0x366F4`, checks `y==7` at `0x366F8`, calls the constructor at `0x36794`, and joins the push at `0x366EC`.
   - The selector-9 `(1,7)` record has source CGRect `(32,32,224,448)` and destination CGRect `(416,960,224,448)`. ARMv7 literal targets: `0x36230` (224), `0x361CC` (448), `0x36238` (416), and `0x361D0` (960); immediate float bits `0x42000000` supply 32 in both source x/y. ARMv6 literal targets: `0x37344` (224), `0x372D8` (448), `0x3734C` (416), and `0x372DC` (960), with the same immediate 32 values.
   - **Selector 9, key (6,9):** both ARM slices dispatch on `x==6`, then check `y==9`, construct a distinct record and push it to the **second** vector at Game `+0xA3EC`. ARMv7 dispatch branches at `0x36B4C` to `0x356B0`, checks `y==9` at `0x356B4`, calls `Scene::OverrideMapChip::OverrideMapChip` at `0x35744`, and joins the second-vector push at `0x355E4`. ARMv6 dispatch branches at `0x37C60` to `0x367B4`, checks `y==9` at `0x367B8`, calls the constructor at `0x36848`, and joins the push at `0x366E8`.
   - The selector-9 `(6,9)` record has source CGRect `(320,32,96,320)` and destination CGRect `(1216,1248,96,320)`. ARMv7 literal targets: `0x361D4` (320), `0x3623C` (96), `0x36204` (1216), and `0x361D8` (1248); immediate float bits `0x42000000` supply 32 in both source x/y. ARMv6 literal targets: `0x372E0` (320), `0x37350` (96), `0x37318` (1216), and `0x372E4` (1248), with the same immediate 32 values.
   - **Selector 9, key (7,9):** both ARM slices dispatch on `x==7`, then check `y==9`, construct a distinct record and push it to the **second** vector at Game `+0xA3EC`. ARMv7 dispatch branches at `0x36B5C` to `0x35828`, checks `y==9` at `0x3582C`, calls `Scene::OverrideMapChip::OverrideMapChip` at `0x358C0`, and joins the second-vector push at `0x355E4`. ARMv6 dispatch branches at `0x37C70` to `0x3692C`, checks `y==9` at `0x36930`, calls the constructor at `0x369C4`, and joins the push at `0x366E8`.
   - The selector-9 `(7,9)` record has source CGRect `(240,16,256,96)` and destination CGRect `(1216,1472,256,96)`. ARMv7 literal targets: `0x361FC` (240), `0x3620C` (16), `0x36228` (256), `0x3623C` (96), `0x36204` (1216), and `0x361E0` (1472). ARMv6 literal targets: `0x37310` (240), `0x37320` (16), `0x3733C` (256), `0x37350` (96), `0x37318` (1216), and `0x372EC` (1472).

All six accepted selector-9 key pairs are now individually projected: `(9,4)`, `(0,2)`, `(0,9)`, `(1,7)`, `(6,9)`, and `(7,9)`.

   The pair-keyed texture map at Game `+0x5110` remains a separate owner. The selector-5/7 texture path is described above.

The texture map at Game +0x5110 is separate from the OverrideMapChip vector at Game +0xA3E0. Do not merge opcode 26 with opcode 25: opcode 25 calls the separate Game::mapFill() helper, while opcode 26 calls Game::mapReWrite().

The selector-18 key (6,1) path has an independently confirmed first-vector ownership and toggle contract in both slices:
- ARMv7: `mem_find` begins at `0x35918` after vector begin/end are read from Game `+0xA3E0/+0xA3E4`. On a missing key, the branch verifies `x==6` at `0x3593C` and `y==1` at `0x35948`, constructs at `0x359E4`, and joins the first-vector append path at `0x355E8`. A found key branches to the erase path at `0x35B00`.
- ARMv6: the corresponding `mem_find` call is `0x36A1C`; the missing-key checks are `0x36A40` and `0x36A4C`; constructor `0x36AE8`; first-vector append joins at `0x366EC`; found keys branch to erase at `0x36C04`.

The CGRect mapping matches in both architectures. The constructor receives source CGRect `(0,0,352,96)` and destination CGRect `(768,320,352,96)`. ARMv7 literal targets are `0x36210` (352), `0x3623C` (96), `0x36224` (768), and `0x361D4` (320). ARMv6 literal targets are `0x37324` (352), `0x37350` (96), `0x37338` (768), and **`0x372E0` (320)**. The last target comes from the ARM-state PC rule at the LDR instruction `0x36A94`: PC is `0x36A9C`, immediate offset is `+0x844`, so target is `0x372E0`; the word there is `0x43A00000` (float 320.0). The previously written `0x373E0` address added an erroneous extra `0x1000` and is not the LDR target.


### Selector-18 portable first-vector toggle

`core/game/override_map_rewrite_projection.hpp` now returns a dedicated `chip_toggle_projection` for exactly selector `18`, key `(6,1)`. The projection is marked `toggle_first_match`, targets `first_at_a3e0`, and carries the native 40-byte record:
- source CGRect: `(0,0,352,96)`;
- destination CGRect: `(768,320,352,96)`.

`OverrideMapRewriteRuntime::applyTwoArgument()` mirrors the paired ARM `mem_find`/branch order: it searches the supplied pair in the first vector first and erases the first match even when the pair is not one of the insertion keys. Only after a miss does it gate insertion to `(6,1)`; a missing unsupported pair is a no-op. The second vector and opcode-25 `OverrideMapRuntime` remain independent. Native tests cover exact projection, missing-key insertion, first-match removal (including a duplicate), removal of an existing unsupported pair, no-op for a missing unsupported pair, and preservation of the second vector.

The generic `scenario_chip_effect_not_projected` test must not include selector 18: selector 18 now has a dedicated `chip_toggle_projection` even for a supplied pair that is not insertable, because native lookup happens before the insertion-key gate. On the first post-change CI run (push run #49171933396, HEAD `7947dad2dd71d610920831735a8e60110545c57f`), Python and SDL3 passed and all native steps through the mapReWrite projection executable built; that executable failed only because its old generic selector list still expected selector 18 to be unprojected. This is a test-classification defect, not evidence against the lookup-first implementation. The generic negative list continues to include selector 19 until its own first-vector record projection is implemented.

### Selector-19 first-vector lookup, toggle and independent record geometry

The paired ARMv6/ARMv7 disassembly confirms that selector 19 operates on the **first** OverrideMapChip vector at Game `+0xA3E0`, not the selector-9 second vector at `+0xA3EC`. It performs `ipl::mem_find` on the supplied two-int key before checking either insertion key. A found key branches to `std::vector::erase`; only a miss reaches the two accepted-key paths. Thus a previously existing arbitrary pair is removable, while a missing pair is inserted only for `(7,1)` or `(8,1)`.

- **ARMv7 lookup/toggle:** vector begin/end offsets are loaded with `movw lr,#0xA3E0` at `0x35AB8` and `movw r12,#0xA3E4` at `0x35ABC`; `mem_find` is called at `0x35AE0`. The result/end comparison is at `0x35AF4`; equality (miss) branches to the insertion gates at `0x35B08`, while a hit calls erase at `0x35B00` and returns through `0x36C0C`. Pair `(7,1)` is checked at `0x35B0C` / `0x35B18` and constructs at `0x35BB0`. The alternate `x==8` dispatch is at `0x36B74`, reaching the `y==1` check at `0x35BCC` and constructor at `0x35C58`. Both append through the first-vector `push_back` call at `0x355E8`.
- **ARMv6 lookup/toggle:** the `Game +0xA3E0` and `+0xA3E4` offsets are loaded from literal words at `0x372F0` (`0x0000A3E0`) and `0x372F4` (`0x0000A3E4`); the loads are at `0x36BAC` and `0x36BB8`. `mem_find` is called at `0x36BE4`. The end comparison is at `0x36BF8`; equality (miss) branches to insertion at `0x36C0C`, while a hit is erased at `0x36C04` and returns through `0x37D20`. Pair `(7,1)` is checked at `0x36C10` / `0x36C1C` and constructs at `0x36CB4`. The alternate `x==8` dispatch is at `0x37C88`, reaching the `y==1` check at `0x36CD0` and constructor at `0x36D5C`. Both append through the first-vector `push_back` call at `0x366EC`.

Each constructor writes its own 40-byte `OverrideMapChip` record. The CGRect arguments are read in constructor order (source pointer in r2, destination pointer in r3); the two accepted keys do **not** share geometry:

| Selector-19 key | Source CGRect | Destination CGRect |
|---|---|---|
| `(7,1)` | `(0,0,96,480)` | `(1376,352,96,480)` |
| `(8,1)` | `(96,0,96,192)` | `(1536,224,96,192)` |

The literal words were recalculated from each ARM-state PC-relative LDR (`PC = instruction address + 8`) and decoded as little-endian IEEE-754 floats. Every value agrees across the two slices:

| Key | Slice | LDR instruction → literal target | Word → float |
|---|---|---|---|
| `(7,1)` | ARMv7 | `0x35B30→0x3623C`, `0x35B44→0x36254`, `0x35B50→0x361E4`, `0x35B58→0x36210` | `0x42C00000→96`, `0x43F00000→480`, `0x44AC0000→1376`, `0x43B00000→352` |
| `(7,1)` | ARMv6 | `0x36C34→0x37350`, `0x36C48→0x37368`, `0x36C58→0x372F8`, `0x36C68→0x37324` | `0x42C00000→96`, `0x43F00000→480`, `0x44AC0000→1376`, `0x43B00000→352` |
| `(8,1)` | ARMv7 | `0x35BD4→0x3623C`, `0x35BF0→0x361C0`, `0x35C08→0x361E8`, `0x35C18→0x36230` | `0x42C00000→96`, `0x43400000→192`, `0x44C00000→1536`, `0x43600000→224` |
| `(8,1)` | ARMv6 | `0x36CD8→0x37350`, `0x36CF8→0x372CC`, `0x36D0C→0x372FC`, `0x36D20→0x37344` | `0x42C00000→96`, `0x43400000→192`, `0x44C00000→1536`, `0x43600000→224` |

Binary authority: the archived `Hills and Rivers Remain.zip` SHA-256 is `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`; its universal Mach-O `国破れて山河` SHA-256 is `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`. The paired disassemblies were regenerated directly from those ARMv6 and ARMv7 slices for this check.

### Selector-20 first-vector append records and independent geometry

Project-facing mapReWrite selector labels are kept distinct from the raw internal dispatch index: the method loads Game `+0xA7E0`, subtracts 5 and indexes its switch table. For this late selector group, the selector-20 label reaches the native `x==2` branch at ARMv7 `0x35C70` / ARMv6 `0x36D74`; do not equate a switch-table slot number with the project-facing selector label.

Selector 20 accepts exactly two numeric pairs: `(2,2)` and `(4,2)`. Unlike selectors 18 and 19, this branch does **not** call `mem_find` or erase a prior record. Each matching pair constructs its own 40-byte record and appends it to the **first** live OverrideMapChip vector at Game `+0xA3E0`. Repeated calls therefore append repeated records; an unsupported pair takes the default branch and does not mutate either vector.

- **ARMv7, key `(2,2)`:** selector dispatch reaches `0x35C70`; x==2 is checked at `0x35C78`, y==2 at `0x35C88`; the constructor is called at `0x35D20`. Its pair-key and record are passed to first-vector `push_back` at `0x355E8`.
- **ARMv6, key `(2,2)`:** corresponding branch `0x36D74`; x==2 at `0x36D7C`, y==2 at `0x36D8C`; constructor `0x36E24`; first-vector `push_back` at `0x366EC`.
- **ARMv7, key `(4,2)`:** x==4 dispatch reaches `0x35D40`; y==2 is checked at `0x35D44`; constructor `0x35DD4`; first-vector `push_back` at `0x355E8`.
- **ARMv6, key `(4,2)`:** x==4 dispatch reaches `0x36E44`; y==2 is checked at `0x36E48`; constructor `0x36ED8`; first-vector `push_back` at `0x366EC`.

The constructor receives the source CGRect through r2 and the destination CGRect through r3. The four rectangle fields are recovered from the actual stack addresses passed to the constructor, not by assuming every loaded literal belongs to the same rectangle:

| Selector-20 key | Source CGRect | Destination CGRect |
|---|---|---|
| `(2,2)` | `(0,0,96,448)` | `(576,512,96,448)` |
| `(4,2)` | `(160,0,96,128)` | `(896,512,96,128)` |

Literal cross-check (`PC = LDR address + 8`; words are little-endian IEEE-754 floats):

| Key | Slice | LDR instruction → literal target | Word → float |
|---|---|---|---|
| `(2,2)` | ARMv7 | `0x35CA0→0x3623C`, `0x35CB0→0x361EC`, `0x35CC0→0x361CC` | `0x42C00000→96`, `0x44100000→576`, `0x43E00000→448`; MOV immediate `0x44000000→512` |
| `(2,2)` | ARMv6 | `0x36DA8→0x37350`, `0x36DC0→0x372D8`, `0x36DC4→0x37300` | `0x42C00000→96`, `0x43E00000→448`, `0x44100000→576`; MOV immediate `0x44000000→512` |
| `(4,2)` | ARMv7 | `0x35D4C→0x3624C`, `0x35D60→0x36244`, `0x35D78→0x3623C` | `0x43200000→160`, `0x44600000→896`, `0x42C00000→96`; MOV immediates `0x43000000→128`, `0x44000000→512` |
| `(4,2)` | ARMv6 | `0x36E50→0x37360`, `0x36E70→0x37358`, `0x36E74→0x37350` | `0x43200000→160`, `0x44600000→896`, `0x42C00000→96`; MOV immediates `0x43000000→128`, `0x44000000→512` |

Both slices therefore agree on all eight CGRect values. This selector-20 path is an append-only first-vector behavior; do not apply the selector-18/19 toggle semantics to it.

### Selector-21 five first-vector append records

Selector 21 accepts exactly five key pairs: `(2,0)`, `(0,2)`, `(1,4)`, `(2,4)`, and `(4,1)`. The paired ARMv6/ARMv7 paths construct one distinct 40-byte record for each exact pair and append it to the **first** OverrideMapChip vector at Game `+0xA3E0`. These branches do not search for an existing key and do not erase; repeated matching calls append another record. Any other pair follows the default/no-mutation path.

The source and destination pointers passed to `OverrideMapChip::OverrideMapChip(pair, source, destination)` were traced through the stack addresses in r2 and r3. The five independent CGRects are:

| Selector-21 key | Source CGRect | Destination CGRect |
|---|---|---|
| `(2,0)` | `(0,0,96,224)` | `(576,256,96,224)` |
| `(0,2)` | `(96,0,256,96)` | `(320,480,256,96)` |
| `(1,4)` | `(96,96,96,128)` | `(416,672,96,128)` |
| `(2,4)` | `(192,96,96,128)` | `(576,672,96,128)` |
| `(4,1)` | `(384,0,128,96)` | `(800,320,128,96)` |

Branch/constructor crosswalk:

| Key | ARMv7 checks → constructor → first-vector append | ARMv6 checks → constructor → first-vector append |
|---|---|---|
| `(2,0)` | x==2 `0x35DFC`, y==0 `0x35E14` → `0x35EAC` → `0x355E8` | x==2 `0x36F00`, y==0 `0x36F18` → `0x36FB0` → `0x366EC` |
| `(0,2)` | x==0 dispatch `0x36B94–0x36B98`, y==2 `0x35ED0` → `0x35F5C` → `0x355E8` | x==0 dispatch `0x37CA8–0x37CAC`, y==2 `0x36FD4` → `0x37060` → `0x366EC` |
| `(1,4)` | x==1 dispatch `0x36B9C–0x36BA0`, y==4 `0x35F80` → `0x36014` → `0x355E8` | x==1 dispatch `0x37CB0–0x37CB4`, y==4 `0x37084` → `0x37118` → `0x366EC` |
| `(2,4)` | x==2/y!=0 route `0x36BA4–0x36BA8`, y==4 `0x36038` → `0x360C4` → `0x355E8` | x==2/y!=0 route `0x37CB8–0x37CBC`, y==4 `0x3713C` → `0x371C8` → `0x366EC` |
| `(4,1)` | x==4 route `0x36BAC–0x36BB0`, y==1 `0x360E8` → `0x36184` → `0x355E8` | x==4 route `0x37CC0–0x37CC4`, y==1 `0x371EC` → `0x37288` → `0x366EC` |

For each row, the source CGRect is the four consecutive float words at the r2 pointer and the destination CGRect is the four words at r3. The literal pools were decoded with the ARM-state PC rule (`PC = LDR address + 8`); the resulting words agree across slices:

| Key | Slice | LDR instruction → literal target | Word → float |
|---|---|---|---|
| `(2,0)` | ARMv7 | `0x35E2C→0x3623C`, `0x35E40→0x36230`, `0x35E4C→0x361EC`, `0x35E5C→0x36228` | `0x42C00000→96`, `0x43600000→224`, `0x44100000→576`, `0x43800000→256` |
| `(2,0)` | ARMv6 | `0x36F30→0x37350`, `0x36F44→0x37344`, `0x36F54→0x37300`, `0x36F64→0x3733C` | `0x42C00000→96`, `0x43600000→224`, `0x44100000→576`, `0x43800000→256` |
| `(0,2)` | ARMv7 | `0x35EDC→0x3623C`, `0x35EF4→0x36228`, `0x35F08→0x361D4`, `0x35F1C→0x36254` | `0x42C00000→96`, `0x43800000→256`, `0x43A00000→320`, `0x43F00000→480` |
| `(0,2)` | ARMv6 | `0x36FE4→0x37350`, `0x36FF8→0x3733C`, `0x37008→0x372E0`, `0x37024→0x37368` | `0x42C00000→96`, `0x43800000→256`, `0x43A00000→320`, `0x43F00000→480` |
| `(1,4)` | ARMv7 | `0x35F88→0x3623C`, `0x35FA0→0x36238`, `0x35FC8→0x36208` | `0x42C00000→96`, `0x43D00000→416`, `0x44280000→672`; MOV immediate `0x43000000→128` |
| `(1,4)` | ARMv6 | `0x3708C→0x37350`, `0x370AC→0x3734C`, `0x370D0→0x3731C` | `0x42C00000→96`, `0x43D00000→416`, `0x44280000→672`; MOV immediate `0x43000000→128` |
| `(2,4)` | ARMv7 | `0x36040→0x361C0`, `0x36054→0x3623C`, `0x36068→0x361EC`, `0x36084→0x36208` | `0x43400000→192`, `0x42C00000→96`, `0x44100000→576`, `0x44280000→672`; MOV immediate `0x43000000→128` |
| `(2,4)` | ARMv6 | `0x37144→0x372CC`, `0x37158→0x37350`, `0x3716C→0x37300`, `0x3718C→0x3731C` | `0x43400000→192`, `0x42C00000→96`, `0x44100000→576`, `0x44280000→672`; MOV immediate `0x43000000→128` |
| `(4,1)` | ARMv7 | `0x360F8→0x36248`, `0x36118→0x3623C`, `0x36128→0x3622C`, `0x36130→0x361D4` | `0x43C00000→384`, `0x42C00000→96`, `0x44480000→800`, `0x43A00000→320`; MOV immediate `0x43000000→128` |
| `(4,1)` | ARMv6 | `0x371FC→0x3735C`, `0x37220→0x37350`, `0x3722C→0x37340`, `0x3723C→0x372E0` | `0x43C00000→384`, `0x42C00000→96`, `0x44480000→800`, `0x43A00000→320`; MOV immediate `0x43000000→128` |

The five complete CGRect pairs agree exactly between the archived ARMv6 and ARMv7 executable slices. Binary authority remains the archived ZIP SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62` and universal Mach-O `国破れて山河` SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.

### Selector-26 first-vector append records and independent geometry

The project-facing two-argument selector label is `26`. In the native dispatcher, `Game +0xA7E0` contains raw value `25`; the method subtracts 5 and indexes its switch table, so this is table slot 20 (ARMv7 entry `0x352B0` → `0x36308`; ARMv6 entry `0x363B4` → `0x3741C`). Keep that raw dispatch value distinct from the project-facing selector label passed to the portable projection.

Selector 26 accepts exactly two pairs: `(8,0)` and `(0,8)`. Both branches construct independent 40-byte `OverrideMapChip` records and append to the **first** live vector at Game `+0xA3E0`. There is no `mem_find` or `erase` on either path; repeated calls append duplicate records. Other pairs do not mutate the vector.

- **ARMv7, key `(8,0)`:** x==8 at `0x36310`, y==0 at `0x36320`; constructor at `0x363BC`; append uses first-vector `push_back` at `0x355E8`.
- **ARMv7, key `(0,8)`:** shared x==0 gate at `0x36BB8` / `0x36BBC` branches to the second path at `0x363DC`; y==8 is checked at `0x363E0`; constructor at `0x3646C`; append uses `0x355E8`.
- **ARMv6, key `(8,0)`:** x==8 at `0x37424`, y==0 at `0x37434`; constructor at `0x374D0`; append uses first-vector `push_back` at `0x366EC`.
- **ARMv6, key `(0,8)`:** shared x==0 gate at `0x37CCC` / `0x37CD0` branches to the second path at `0x374F0`; y==8 is checked at `0x374F4`; constructor at `0x37580`; append uses `0x366EC`.

Both constructors pass the source CGRect in r2 and destination CGRect in r3. The exact records are:

| Selector-26 key | Source CGRect | Destination CGRect |
|---|---|---|
| `(8,0)` | `(32,16,240,208)` | `(1408,176,240,208)` |
| `(0,8)` | `(16,288,240,208)` | `(240,1216,240,208)` |

Literal cross-check (`PC = LDR address + 8`; words are little-endian IEEE-754 floats; the immediate source-x value for `(8,0)` is noted separately):

| Key | Slice | LDR instruction → literal target | Word → float |
|---|---|---|---|
| `(8,0)` | ARMv7 | `0x36328→0x3620C`, `0x3633C→0x361FC`, `0x36350→0x36200`, `0x36360→0x361F4`, `0x36368→0x361F8` | `0x41800000→16`, `0x43700000→240`, `0x43500000→208`, `0x44B00000→1408`, `0x43300000→176`; MOV at `0x36354`: `0x42000000→32` |
| `(8,0)` | ARMv6 | `0x3743C→0x37320`, `0x37450→0x37310`, `0x37464→0x37314`, `0x37474→0x37308`, `0x37484→0x3730C` | `0x41800000→16`, `0x43700000→240`, `0x43500000→208`, `0x44B00000→1408`, `0x43300000→176`; MOV at `0x37460`: `0x42000000→32` |
| `(0,8)` | ARMv7 | `0x363E8→0x36234`, `0x363F4→0x3620C`, `0x363FC→0x361FC`, `0x36410→0x36200`, `0x36428→0x36204` | `0x43900000→288`, `0x41800000→16`, `0x43700000→240`, `0x43500000→208`, `0x44980000→1216` |
| `(0,8)` | ARMv6 | `0x374FC→0x37348`, `0x37508→0x37320`, `0x37514→0x37310`, `0x3752C→0x37314`, `0x3753C→0x37318` | `0x43900000→288`, `0x41800000→16`, `0x43700000→240`, `0x43500000→208`, `0x44980000→1216` |

The stack-to-constructor trace and each PC-relative literal target produce exactly the same two source/destination CGRects on ARMv6 and ARMv7. These records are append-only first-vector entries; do not model selector 26 as the selector 18/19 lookup-toggle path or reuse selector 20/21 geometry.

### Selector-30 first-vector append records and independent geometry

The project-facing two-argument selector label is `30`. In the native dispatcher, `Game +0xA7E0` is read and reduced by 5 before indexing the jump table. The `x==3` selector-30 entry is ARMv7 jump-table slot 24 at `0x352C0` → `0x3648C`; ARMv6 slot 24 is `0x363C4` → `0x375A0`. Keep the project-facing label 30 distinct from raw Game selector value 29 / table index 24.

Selector 30 accepts exactly **four** pairs: `(3,3)`, `(3,5)`, `(2,4)`, and `(4,4)`. Each pair constructs its own 40-byte `OverrideMapChip` record and appends to the **first** live vector at Game `+0xA3E0`. These paths do not call `mem_find` or `erase`; repeated matching calls append duplicate records. Other pairs reach the selector's native no-op branch.

- **ARMv7, key `(3,3)`:** x==3 compare at `0x36490–0x36494`; y==3 at `0x364A0–0x364A4`; constructor at `0x3653C`. The built record's vector owner is prepared as `Game +0xA300 +0xE0 = Game +0xA3E0` at `0x3654C–0x36550`, then branches to shared first-vector `push_back` at `0x355E8`.
- **ARMv6, key `(3,3)`:** x==3 at `0x375A4–0x375A8`; y==3 at `0x375B4–0x375B8`; constructor at `0x37650`. The first-vector owner is prepared at `0x37660–0x37664`, then branches to `push_back` at `0x366EC`.
- **ARMv7, key `(3,5)`:** x==3 shares the initial gate; y!=3 branches to the second y-check at `0x36C00–0x36C08`, where y==5 selects construction block `0x3655C`; constructor at `0x365E0`. First-vector owner is prepared at `0x365F0–0x365F4`; branch to `push_back` at `0x365FC` → `0x355E8`.
- **ARMv6, key `(3,5)`:** x==3 shares the initial gate; y!=3 branches to `0x37D14–0x37D1C`, where y==5 selects construction block `0x37670`; constructor at `0x376F4`. First-vector owner is prepared at `0x37704–0x37708`; branch to `push_back` at `0x37710` → `0x366EC`.
- **ARMv7, key `(2,4)`:** common x==2 gate at `0x36BC8–0x36BD0` reaches the branch at `0x36600`; y==4 is checked at `0x36604`; constructor at `0x366A0`. First-vector owner is prepared at `0x366A8–0x366B4`; shared append call path `0x355E8`.
- **ARMv6, key `(2,4)`:** common x==2 gate at `0x37CDC–0x37CE4` reaches `0x37714`; y==4 at `0x37718`; constructor at `0x377B4`. First-vector owner is prepared at `0x377B8–0x377C8`; shared append path `0x366EC`.
- **ARMv7, key `(4,4)`:** common x==4 gate at `0x36BD4–0x36BD8` reaches `0x366C0`; y==4 at `0x366C4`; constructor at `0x36754`. First-vector owner is prepared at `0x36758–0x36768`; shared append path `0x355E8`.
- **ARMv6, key `(4,4)`:** common x==4 gate at `0x37CEC–0x37CF0` reaches `0x377D4`; y==4 at `0x377D8`; constructor at `0x37868`. First-vector owner is prepared at `0x3786C–0x3787C`; shared append path `0x366EC`.

The constructor gets the source CGRect through r2 and destination CGRect through r3. Stack-to-constructor tracing confirms four different records:

| Selector-30 key | Source CGRect | Destination CGRect |
|---|---|---|
| `(3,3)` | `(0,0,32,128)` | `(768,672,32,128)` |
| `(3,5)` | `(32,0,32,160)` | `(768,800,32,160)` |
| `(2,4)` | `(352,16,128,64)` | `(640,768,128,64)` |
| `(4,4)` | `(336,112,160,64)` | `(800,768,160,64)` |

Literal cross-check (`PC = LDR address + 8`; all words are little-endian IEEE-754 floats; immediate MOV values are noted separately):

| Key | Slice | LDR instruction → literal target | Word → float / immediates |
|---|---|---|---|
| `(3,3)` | ARMv7 | `0x364D4→0x36224`, `0x364EC→0x36208` | `0x44400000→768`, `0x44280000→672`; MOV immediates `0x42000000→32`, `0x43000000→128`, plus `0→0` |
| `(3,3)` | ARMv6 | `0x375EC→0x37338`, `0x37608→0x3731C` | `0x44400000→768`, `0x44280000→672`; MOV immediates `0x42000000→32`, `0x43000000→128`, plus `0→0` |
| `(3,5)` | ARMv7 | `0x36578→0x3624C`, `0x36590→0x36224`, `0x365A0→0x3622C` | `0x43200000→160`, `0x44400000→768`, `0x44480000→800`; MOV immediates `0x42000000→32`, `0→0` |
| `(3,5)` | ARMv6 | `0x37690→0x37360`, `0x376A4→0x37338`, `0x376B8→0x37340` | `0x43200000→160`, `0x44400000→768`, `0x44480000→800`; MOV immediates `0x42000000→32`, `0→0` |
| `(2,4)` | ARMv7 | `0x3660C→0x3620C`, `0x36618→0x36210`, `0x36634→0x36220`, `0x36644→0x36214`, `0x36650→0x36224` | `0x41800000→16`, `0x43B00000→352`, `0x42800000→64`, `0x44200000→640`, `0x44400000→768`; MOV immediate `0x43000000→128` |
| `(2,4)` | ARMv6 | `0x37720→0x37320`, `0x3772C→0x37324`, `0x3774C→0x37334`, `0x37758→0x37328`, `0x37768→0x37338` | `0x41800000→16`, `0x43B00000→352`, `0x42800000→64`, `0x44200000→640`, `0x44400000→768`; MOV immediate `0x43000000→128` |
| `(4,4)` | ARMv7 | `0x366CC→0x36218`, `0x366D8→0x3621C`, `0x366E0→0x3624C`, `0x366F4→0x36220`, `0x36700→0x3622C`, `0x36714→0x36224` | `0x42E00000→112`, `0x43A80000→336`, `0x43200000→160`, `0x42800000→64`, `0x44480000→800`, `0x44400000→768` |
| `(4,4)` | ARMv6 | `0x377E0→0x3732C`, `0x377EC→0x37330`, `0x377F4→0x37360`, `0x3780C→0x37334`, `0x37814→0x37340`, `0x3782C→0x37338` | `0x42E00000→112`, `0x43A80000→336`, `0x43200000→160`, `0x42800000→64`, `0x44480000→800`, `0x44400000→768` |

The literal targets and stack-passed CGRect values match between ARMv6 and ARMv7. All four are append-only first-vector records; do not model selector 30 as the selector 18/19 lookup-toggle path or reuse selector 20/21/26 geometry.

### Selector-33 first-vector append records

The project-facing two-argument selector label is `33`. The native dispatcher reads raw `Game +0xA7E0 = 32`, subtracts 5 and selects jump-table slot 27: ARMv7 entry `0x352CC → 0x36774`; ARMv6 entry `0x363D0 → 0x37888`.

The complete reachable control flow accepts exactly `(1,1)` and `(5,1)`. The first path compares x==1 at ARMv7 `0x3677C` / ARMv6 `0x37890`, then y==1 at `0x3678C` / `0x378A0`. A miss in the x==1 test reaches the shared selector-33 x==5 gate at ARMv7 `0x36BE4` / ARMv6 `0x37CF8`; a hit enters the second path at `0x3683C` / `0x37950`, where y==1 is checked at `0x36840` / `0x37954`. All other input pairs branch to this selector entry's no-op epilogues (`0x36C0C` ARMv7 / `0x37D20` ARMv6). The nearby x==4/y==5 block in the surrounding disassembly is not reachable from this jump-table entry and is not a selector-33 key.

Both accepted keys construct a distinct 40-byte `OverrideMapChip` and append to the **first** live vector at Game `+0xA3E0`. There is no `mem_find` or `erase`; repeated calls append duplicate records.

- **ARMv7, key `(1,1)`:** constructor `0x3681C`; source/destination CGRect stack pointers are passed as r2/r3; first-vector owner is computed at `0x36830–0x36834` (`Game +0xA300 +0xE0`); branch to shared first-vector `push_back` at `0x36838 → 0x355E8`.
- **ARMv6, key `(1,1)`:** constructor `0x37930`; first-vector owner at `0x37944–0x37948`; branch to `0x3794C → 0x366EC`.
- **ARMv7, key `(5,1)`:** constructor `0x368C8`; first-vector owner at `0x368D8–0x368DC`; branch to `0x368E4 → 0x355E8`.
- **ARMv6, key `(5,1)`:** constructor `0x379DC`; first-vector owner at `0x379EC–0x379F0`; branch to `0x379F8 → 0x366EC`.

Stack-to-constructor tracing gives the two independent CGRects:

| Selector-33 key | Source CGRect | Destination CGRect |
|---|---|---|
| `(1,1)` | `(0,0,512,256)` | `(256,256,512,256)` |
| `(5,1)` | `(0,256,512,256)` | `(800,256,512,256)` |

Literal cross-check (`PC = LDR address + 8`; words are little-endian IEEE-754 floats; remaining values in each CGRect are immediate MOV/zero stores):

| Key | Slice | LDR instruction → literal target | Word → float |
|---|---|---|---|
| `(1,1)` | ARMv7 | `0x367B4 → 0x36228` | `0x43800000 → 256` |
| `(1,1)` | ARMv6 | `0x378D0 → 0x3733C` | `0x43800000 → 256` |
| `(5,1)` | ARMv7 | `0x36858 → 0x36228`, `0x36868 → 0x3622C` | `0x43800000 → 256`, `0x44480000 → 800` |
| `(5,1)` | ARMv6 | `0x37970 → 0x3733C`, `0x37988 → 0x37340` | `0x43800000 → 256`, `0x44480000 → 800` |

The accepted-key gates, constructor sites, vector owner computation, push-back paths and PC-relative literals agree across ARMv6 and ARMv7. Selector 33 is an append-only **first-vector** path; do not combine it with selector 9's second vector or with selectors 18/19 lookup-toggle behavior.

### Selector-36 first-vector append records

The project-facing two-argument selector label is `36`. The native dispatcher reads raw `Game +0xA7E0 = 35`, subtracts 5 and selects jump-table slot 30: ARMv7 entry `0x352D8 → 0x368E8`; ARMv6 entry `0x363DC → 0x379FC`.

The complete reachable control flow accepts exactly `(1,3)` and `(4,5)`. For `(1,3)`, x==1 is checked at ARMv7 `0x368F0` / ARMv6 `0x37A04`, then y==3 at `0x36900` / `0x37A14`. A miss reaches the shared x==4 gate at ARMv7 `0x36BF4` / ARMv6 `0x37D08`; the second path at `0x369BC` / `0x37AD0` compares y==5 at `0x369C0` / `0x37AD4`. Other pairs reach the selector entry's no-op epilogues at ARMv7 `0x36C0C` / ARMv6 `0x37D20`.

Both accepted pairs construct distinct 40-byte `OverrideMapChip` records and append to the **first** live vector at Game `+0xA3E0`. There is no `mem_find` or `erase`; repeated matching calls append duplicate records.

- **ARMv7, key `(1,3)`:** constructor `0x3699C`; source/destination CGRect stack pointers are passed as r2/r3; first-vector owner is computed at `0x369B0–0x369B4` (`Game +0xA300 +0xE0`); branch to shared first-vector `push_back` at `0x369B8 → 0x355E8`.
- **ARMv6, key `(1,3)`:** constructor `0x37AB0`; first-vector owner at `0x37AC4–0x37AC8`; branch to `0x37ACC → 0x366EC`.
- **ARMv7, key `(4,5)`:** constructor `0x36A50`; first-vector owner at `0x36A60–0x36A64`; branch to `0x36A6C → 0x355E8`.
- **ARMv6, key `(4,5)`:** constructor `0x37B64`; first-vector owner at `0x37B74–0x37B78`; branch to `0x37B80 → 0x366EC`.

Stack-to-constructor tracing gives the two independent CGRects:

| Selector-36 key | Source CGRect | Destination CGRect |
|---|---|---|
| `(1,3)` | `(32,224,96,288)` | `(416,384,96,288)` |
| `(4,5)` | `(0,32,512,96)` | `(928,896,512,96)` |

Literal cross-check (`PC = LDR address + 8`; words are little-endian IEEE-754 floats; other values in each CGRect are immediate MOV/zero stores):

| Key | Slice | LDR instruction → literal target | Word → float |
|---|---|---|---|
| `(1,3)` | ARMv7 | `0x36908→0x36230`, `0x3691C→0x3623C`, `0x36930→0x36234`, `0x36940→0x36238`, `0x36948→0x36248` | `0x43600000→224`, `0x42C00000→96`, `0x43900000→288`, `0x43D00000→416`, `0x43C00000→384` |
| `(1,3)` | ARMv6 | `0x37A1C→0x37344`, `0x37A30→0x37350`, `0x37A44→0x37348`, `0x37A54→0x3734C`, `0x37A64→0x3735C` | `0x43600000→224`, `0x42C00000→96`, `0x43900000→288`, `0x43D00000→416`, `0x43C00000→384` |
| `(4,5)` | ARMv7 | `0x369EC→0x3623C`, `0x369F8→0x36240`, `0x36A10→0x36244` | `0x42C00000→96`, `0x44680000→928`, `0x44600000→896` |
| `(4,5)` | ARMv6 | `0x37B04→0x37350`, `0x37B10→0x37354`, `0x37B28→0x37358` | `0x42C00000→96`, `0x44680000→928`, `0x44600000→896` |

The accepted-key gates, constructor sites, vector-owner setup, push-back paths and PC-relative literals agree across ARMv6 and ARMv7. Selector 36 is an append-only **first-vector** path; do not combine it with selector 9's second vector or selectors 18/19 lookup-toggle behavior.

### Selector-39 supplied-key first-vector append record

The project-facing two-argument selector label is `39`. The native dispatcher reads `Game +0xA7E0 = 39`, subtracts 5 and selects jump-table slot 34. The ARMv7 table entry is at `0x352E8 → 0x36A70`; the ARMv6 entry is at `0x363EC → 0x37B84`. This is the final in-range table slot (the compare is against 34); the immediately following code is not this selector's dispatch target.

This branch has **no x/y whitelist**. It forwards the supplied two-int pair unchanged into a new 40-byte `OverrideMapChip` record, creates a fixed pair of CGRects, and appends the record to the **first** live vector at Game `+0xA3E0`. It does not call `mem_find` or `erase`; repeated calls with the same pair append duplicates. This corrects the earlier provisional attribution of a vector-clear operation to selector 39: the actual selector-39 table target is the record-construction path at `0x36A70` / `0x37B84`, not an adjacent control-flow block.

- **ARMv7:** source CGRect pointer is passed in r2 as `sp+1320`, destination CGRect pointer in r3 as `sp+1304`; constructor call at `0x36B18`. The first-vector owner is computed as `Game +0xA300 +0xE0 = Game +0xA3E0` at `0x36B28–0x36B34`; shared first-vector `push_back` call at `0x36B38`.
- **ARMv6:** the same source/destination stack offsets are passed in r2/r3; constructor call at `0x37C2C`. The first-vector owner is computed at `0x37C3C–0x37C48`; `push_back` call at `0x37C4C`.

Stack writes and constructor arguments establish the exact fixed geometry:

| Selector-39 record | Source CGRect | Destination CGRect |
|---|---|---|
| Supplied pair `(x,y)` | `(0,384,160,128)` | `(704,480,160,128)` |

Literal cross-check (`PC = LDR address + 8`; words are little-endian IEEE-754 floats; the remaining zero and 128 values are immediate stores):

| Slice | LDR instruction → literal target | Word → float |
|---|---|---|
| ARMv7 | `0x36A74→0x36248`, `0x36A94→0x3624C`, `0x36AB0→0x36250`, `0x36AC4→0x36254` | `0x43C00000→384`, `0x43200000→160`, `0x44300000→704`, `0x43F00000→480` |
| ARMv6 | `0x37B88→0x3735C`, `0x37BA8→0x37360`, `0x37BC8→0x37364`, `0x37BDC→0x37368` | `0x43C00000→384`, `0x43200000→160`, `0x44300000→704`, `0x43F00000→480` |

The r2/r3 stack-pointer trace, all four PC-relative literal targets and the first-vector owner calculation agree across ARMv6 and ARMv7. Selector 39 is therefore an **unconditional supplied-key append** with fixed geometry, not a vector clear or a whitelist-gated chip selector.

### Selector-23 four-argument horizontal/vertical static-map toggle

The separate native overload is `Scene::Game::mapReWrite(int x, int y, int mapKind, bool removeExisting)` (ARMv7 entry `0x2A23C`; ARMv6 entry `0x2B124`). It is reached only with Game mode `+0xA7E0 = 23` while the map-mode guard at `+0xA7E4` equals 1.

The third argument chooses the orientation and the live vector:
- `mapKind == 3`: horizontal map, static table `createHorizonReWriteMap` (ARMv7 `0x28828`, ARMv6 `0x29704`), first live vector Game `+0xA3E0`.
- `mapKind == 1`: vertical map, static table `createVerticalReWriteMap` (ARMv7 `0x2765C`, ARMv6 `0x28520`), second live vector Game `+0xA3EC`.
- Other third-argument values fall outside the two validated map branches.

The bool determines lookup/toggle behavior in the selected vector:
- `removeExisting == false`: search by supplied `(x,y)`; if already present, no mutation; if absent, obtain that key's static-map record and append it.
- `removeExisting == true`: search by supplied `(x,y)`; if found, erase the first match; if absent, no mutation.
- The horizontal and vertical vectors are independent, including when both maps contain the same key (for example `(0,0)`).

The ARMv7 dispatcher tests the third argument at `0x2A58C` (values 1 and 3 route to separate branches); ARMv6 performs the paired branch at `0x2B474–0x2B490`. Horizontal lookup uses first-vector begin/end `+0xA3E0/+0xA3E4`; vertical lookup uses second-vector begin/end `+0xA3EC/+0xA3F0`. In either branch, false skips an existing record and appends only on a miss; true erases only a found record. The selected static-map creator is lazy-initialized, then the code indexes its `unordered_map<pair<int,int>, OverrideMapChip>` and pushes the mapped 40-byte record to the chosen vector.

Both ARMv6 and ARMv7 static map creators were traced through the pair-key `unordered_map::operator[]` calls and CGRect-construction lambdas. They contain exactly 25 horizontal and 22 vertical entries. All 47 keys and all 8 float fields per record match across both architectures:

**Horizontal map — 25 records; first vector `+0xA3E0`**

| Key | Source CGRect (x,y,w,h) | Destination CGRect (x,y,w,h) |
|---|---|---|
| (`0,0`) | (`0,0,128,64`) | (`320,192,128,64`) |
| (`1,0`) | (`128,0,128,64`) | (`480,192,128,64`) |
| (`2,0`) | (`256,0,128,64`) | (`640,192,128,64`) |
| (`3,0`) | (`384,0,128,64`) | (`800,192,128,64`) |
| (`4,0`) | (`0,64,128,64`) | (`960,192,128,64`) |
| (`2,1`) | (`0,128,96,64`) | (`657,352,96,64`) |
| (`3,1`) | (`96,128,96,64`) | (`817,352,96,64`) |
| (`4,1`) | (`192,128,96,64`) | (`977,352,96,64`) |
| (`0,2`) | (`0,192,96,64`) | (`337,480,96,64`) |
| (`1,2`) | (`96,192,96,64`) | (`497,480,96,64`) |
| (`3,2`) | (`192,192,96,64`) | (`817,480,96,64`) |
| (`4,2`) | (`288,192,96,64`) | (`977,480,96,64`) |
| (`0,3`) | (`0,256,96,64`) | (`337,640,96,64`) |
| (`1,3`) | (`96,256,96,64`) | (`497,640,96,64`) |
| (`2,3`) | (`192,256,96,64`) | (`657,640,96,64`) |
| (`3,3`) | (`288,256,96,64`) | (`817,640,96,64`) |
| (`4,3`) | (`384,256,96,64`) | (`977,640,96,64`) |
| (`0,4`) | (`0,320,96,64`) | (`337,768,96,64`) |
| (`1,4`) | (`96,320,96,64`) | (`497,768,96,64`) |
| (`3,4`) | (`192,320,96,64`) | (`817,768,96,64`) |
| (`4,4`) | (`288,320,96,64`) | (`977,768,96,64`) |
| (`0,5`) | (`0,448,128,64`) | (`320,928,128,64`) |
| (`1,5`) | (`128,448,128,64`) | (`480,928,128,64`) |
| (`3,5`) | (`256,448,128,64`) | (`800,928,128,64`) |
| (`4,5`) | (`384,448,128,64`) | (`960,928,128,64`) |

**Vertical map — 22 records; second vector `+0xA3EC`**

| Key | Source CGRect (x,y,w,h) | Destination CGRect (x,y,w,h) |
|---|---|---|
| (`0,0`) | (`0,0,64,96`) | (`273,256,64,96`) |
| (`1,0`) | (`64,0,64,96`) | (`433,256,64,96`) |
| (`2,0`) | (`128,0,64,96`) | (`593,256,64,96`) |
| (`3,0`) | (`192,0,64,96`) | (`753,256,64,96`) |
| (`4,0`) | (`256,0,64,96`) | (`913,256,64,96`) |
| (`5,0`) | (`320,0,64,96`) | (`1073,256,64,96`) |
| (`0,1`) | (`256,96,64,128`) | (`273,384,64,128`) |
| (`1,1`) | (`320,96,64,128`) | (`433,384,64,128`) |
| (`2,1`) | (`384,96,64,128`) | (`593,384,64,128`) |
| (`5,1`) | (`448,96,64,128`) | (`1073,384,64,128`) |
| (`0,2`) | (`192,256,64,128`) | (`273,544,64,128`) |
| (`1,2`) | (`256,256,64,128`) | (`433,544,64,128`) |
| (`3,2`) | (`320,256,64,128`) | (`753,544,64,128`) |
| (`4,2`) | (`384,256,64,128`) | (`913,544,64,128`) |
| (`5,2`) | (`448,256,64,128`) | (`1073,544,64,128`) |
| (`0,3`) | (`0,384,64,128`) | (`273,672,64,128`) |
| (`4,3`) | (`64,384,64,128`) | (`913,672,64,128`) |
| (`5,3`) | (`128,384,64,128`) | (`1073,672,64,128`) |
| (`0,4`) | (`256,416,64,96`) | (`273,832,64,96`) |
| (`1,4`) | (`320,416,64,96`) | (`433,832,64,96`) |
| (`2,4`) | (`384,416,64,96`) | (`593,832,64,96`) |
| (`3,4`) | (`448,416,64,96`) | (`753,832,64,96`) |

**Default-constructor parity is now confirmed:** an unknown pair in the selected static map uses native `unordered_map::operator[]`, which default-constructs a 40-byte `OverrideMapChip` and appends it when `removeExisting=false`. Its embedded pair and both CGRects are all zero on ARMv6 and ARMv7.

| Slice | Source local constant (record +0x08) | Destination local constant (record +0x18) | 16 bytes at each target |
|---|---|---|---|
| ARMv7 | `__ZZN5Scene15OverrideMapChipC4EvE5C.202` at `0xFDCA8` | `__ZZN5Scene15OverrideMapChipC4EvE5C.203` at `0xFDC98` | `0,0,0,0` |
| ARMv6 | `__ZZN5Scene15OverrideMapChipC4EvE5C.202` at `0xFFCA8` | `__ZZN5Scene15OverrideMapChipC4EvE5C.203` at `0xFFC98` | `0,0,0,0` |

The default constructor explicitly writes key words at record offsets `+0x00/+0x04` to zero, then copies the two 16-byte local constants to `+0x08` and `+0x18`. ARMv7 source address calculation: `LDR 0x3E6E4 -> literal 0x3E720 = 0x000BF5B0`; `ADD 0x3E6F0` uses PC `0x3E6F8`, yielding `0xFDCA8`. Destination: `LDR 0x3E70C -> literal 0x3E724 = 0x000BF580`; `ADD 0x3E710` uses PC `0x3E718`, yielding `0xFDC98`. ARMv6 source: `LDR 0x3FA14 -> literal 0x3FA50 = 0x000C0280`; `ADD 0x3FA20` uses PC `0x3FA28`, yielding `0xFFCA8`. Destination: `LDR 0x3FA3C -> literal 0x3FA54 = 0x000C0250`; `ADD 0x3FA40` uses PC `0x3FA48`, yielding `0xFFC98`. Both 16-byte constant ranges were checked in the actual `__TEXT,__const` section and contain four zero words. Thus the default record is byte-for-byte zero on both slices.

For an unknown key `(x,y)`, `removeExisting=false` first searches the selected live vector by the caller-supplied key. If absent, it appends the zero default record, whose embedded key remains `(0,0)`; subsequent calls with the same unknown nonzero pair still miss that caller-key search and append another zero record. With `removeExisting=true`, native searches by the supplied key and erases a found match; if absent it does nothing and does not consult the static map. The portable projection/runtime model this behavior: lookup uses the original caller pair, while the mapped default record is all-zero.

**Portable implementation checkpoint — CI #2674:** `core/game/override_map_rewrite_four_argument_projection.hpp` projects all 25 horizontal and 22 vertical records. `OverrideMapRewriteRuntime::applyFourArgument(x,y,mapKind,removeExisting)` handles both known static records and the all-zero default fallback. Native tests verify all 47 known keys, both live-vector owners, insert-if-missing / erase-if-found, same-key independence between the two vectors, repeated unknown-pair zero-record appends, removal of an existing caller-key match and no-op on a missing removal. Exact-SHA CI [#2674](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49182999602) passed native 117/117, Python 7/7 and SDL3 8/8; mapReWrite tests passed 45 projection groups and 30 runtime groups.



### Confirmed OverrideMapChip key gates

The two command bytes are compared as numeric key values. The following project-facing selector labels and pair gates are visible in the scenario branches. The native dispatcher reads the internal Game +0xA7E0 mode value and indexes its jump table separately; do not confuse the table slot with the selector label:

| Project-facing selector label | Accepted command pair(s) | Confirmed behavior |
|---:|---|---|
| 9 | (9,4), (0,2), (0,9), (1,7), (6,9), (7,9) | Constructs a predefined 40-byte chip for the exact key and appends it to the second vector (+0xA3EC) |
| 18 | (6,1) | Searches the first vector (+0xA3E0); if the key exists, erases it; otherwise constructs and appends the predefined chip |
| 19 | (7,1), (8,1) | If the key already exists, erases its record; otherwise adds the matching predefined record |
| 20 | (2,2), (4,2) | Appends the corresponding predefined record to the first vector (+0xA3E0); no lookup/erase |
| 21 | (2,0), (0,2), (1,4), (2,4), (4,1) | Appends the corresponding predefined record to the first vector (+0xA3E0); no lookup/erase |
| 26 | (8,0), (0,8) | Appends each independent predefined record to the first vector (+0xA3E0); no lookup/erase |
| 30 | (3,3), (3,5), (2,4), (4,4) | Appends four independent records to first vector (+0xA3E0); no lookup/erase |
| 33 | (1,1), (5,1) | Appends both independent records to first vector (+0xA3E0); no lookup/erase |
| 36 | (1,3), (4,5) | Appends both independent records to first vector (+0xA3E0); no lookup/erase |
| 39 | Any supplied pair `(x,y)` | Appends one fixed-geometry record to first vector (+0xA3E0); no whitelist/lookup/erase |

For scenarios 18 and 19, the search is performed by the two-value key in the existing OverrideMapChip vector. A found key is erased; an absent key is only inserted when it matches one of the listed pairs. The other scenario branches construct their static source/destination rectangles only on the listed numeric conditions.

These records alter the map's visual overlay layer. They do not update BASE_DATA base types, ownership, neighbor references, or passability rules. The numeric pairs should remain numeric in the parser; their game-facing names are not proven by this function.

## Command argument layout — opcode 28 (waitScript)

The opcode-28 branch at Script::ScriptFunc's jump table calls `Script::waitScript(std::string const&)` at ARMv7 0x6DA08.

For the nested command string:

| String offset | Type | Meaning |
|---:|---|---|
| +0 | u8 | Opcode 28 |
| +1 | u8 | Wait value |

The handler:
1. Reads the unsigned byte at string offset +1.
2. Increments Script +0x10C (current nested command index) by one.
3. Stores 28 at Script +0x110 (script wait/control state).
4. Stores `wait_value * 2` at Script +0x114.
5. Returns 1 to the command dispatcher.

The handler does not read other command-string bytes. The consumer is Script::wait() at ARMv7 0x6D85C: when Script +0x110 equals 28, it subtracts one from Script +0x114 on each call. When the decremented value becomes <=0, it stores -1 in Script +0x110, clearing the wait state. Script::EventCtrl() at 0x73BF8 calls Script::ScriptFunc() once, and Scene::Game::GameScene() at 0x387C8 invokes EventCtrl() in its update path. Therefore the stored value is a countdown in EventCtrl/Script wait-update passes. I am not equating that count with rendered frames or milliseconds without separately proving the GameScene scheduling cadence.



## Command argument layout — opcode 30 (bgmFadeScript)

Opcode 30 dispatches to Script::bgmFadeScript(std::string const&) at ARMv7 address 0x6E428.

| Command string offset | Type | Confirmed native use |
|---:|---|---|
| +1 | s8 | Gate: the handler acts only when this byte is exactly 1 |
| +2 | — | Not read by this handler |
| +3 | s8 | BGM index passed to Manager::playBgm(int) |

The handler:
1. Reads command byte +1 as signed.
2. Masks it to an unsigned byte and compares it with 1. Any value other than exactly 1 returns 0 immediately.
3. Passes signed byte +3 to Manager::playBgm().
4. Returns 0.

The following signed comparison against 9 is present after the exact-equals-1 test; it is redundant on the surviving path, since the value is already 1. No command duration, volume value, fade direction, or Script wait state is read or written. Byte +2 is unused in this function.

### Manager::playBgm — actual audio transition

Manager::playBgm(int) at ARMv7 0xE0434 is the shared implementation also called by opcode 31 (bgmPlayScript).

The function:
- returns without changing tracks if the requested index equals the current ID stored at Manager +0x3C;
- returns for a negative index;
- returns when the Manager +0x40 availability/guard byte is nonzero;
- stops the currently playing BackGroundMusic object, if one exists;
- stores the requested track ID at Manager +0x3C;
- selects a resource name from a local 10-entry string table and constructs a new ipl::BackGroundMusic object;
- sets its volume from CommonConfig::instance() and starts playback.

The Manager's BGM resource table has 10 entries, indexed by the signed track ID. The native Manager code rejects negative IDs but has no explicit upper-bound branch before indexing this 10-entry table; valid command data therefore needs to use the table's 0..9 range.

The playback call is BackGroundMusic::play(true). In BackGroundMusic::Impl::play(bool) at ARMv7 0x8C98, that boolean is stored at Impl +0x54. SatisfyQueueBuffer() checks the same byte at 0x8BDC when the stream reaches its end, confirming that true enables repeat/loop handling. It is not a fade-duration parameter.

The currently playing track is stopped through BackGroundMusic::stop() before the new object is installed. Manager::stopBgm() at 0xDFF8 similarly stops the active stream, if playing, and resets the current ID at Manager +0x3C to -1.

### Why the symbol name is not a fade specification

Despite the native method name bgmFadeScript, this handler does not calculate or pass a fade envelope. The traced path performs a gated call to Manager::playBgm(trackID); Manager stops the previous stream, sets the configured BGM volume on the new stream, and starts it in repeat mode. No gradual volume change is visible in this command or in the called Manager::playBgm path. Do not model byte +1 as a fade duration or byte +2 as a volume parameter.

The command does not set Script +0x110, does not increment the nested command index itself, and returns 0 through the ordinary ScriptFunc command-dispatch path. It is not a Script wait state.


## Command argument layout — opcode 31 (bgmPlayScript)

Opcode 31 dispatches to Script::bgmPlayScript(std::string const&) at ARMv7 address 0x6E404.

| Command string offset | Type | Native use |
|---:|---|---|
| +1 | s8 | BGM track ID passed unchanged to Manager::playBgm(int) |

The handler always calls Manager::instance()->playBgm(signed_byte[+1]) and returns 0. It does not set a Script wait state. The same Manager implementation is described under opcode 30: it ignores a request for the already-selected track, rejects negative IDs or a nonzero Manager +0x40 guard byte, stops an existing stream, replaces it with a new BackGroundMusic object, applies the configured BGM volume, and starts playback with repeat enabled.

Unlike opcode 30, opcode 31 does not inspect a command gate byte or take its track ID from +3. It uses +1 directly.

## Command argument layout — opcode 32 (sePlayScript)

Opcode 32 dispatches to Script::sePlayScript(std::string const&) at ARMv7 address 0x6E27C.

| Command string offset | Type | Native use |
|---:|---|---|
| +1 | s8 | Command-level sound selector, mapped through a 35-entry native jump table |

The table maps the command selector to the numeric SoundEffect index passed to Manager::playSe(int):

| Command byte +1 | Manager::playSe index |
|---:|---:|
| 0 | 0 |
| 1 | 1 |
| 2–3 | 2 |
| 4 | 3 |
| 5 | 4 |
| 6–7 | 5 |
| 8 | 6 |
| 9 | 7 |
| 10–11 | 8 |
| 12–13 | 9 |
| 14–15 | 10 |
| 16 | 11 |
| 17 | 12 |
| 18 | 13 |
| 19–20 | 14 |
| 21 | 15 |
| 22–23 | 16 |
| 24 | 17 |
| 25–26 | 18 |
| 27–28 | 20 |
| 29 | 23 |
| 30 | 24 |
| 31 | 25 |
| 32 | 19 |
| 33 | 21 |
| 34 | 22 |

Several command selectors are aliases for the same SoundEffect index; do not treat command byte +1 as a direct array index. The routine forwards the mapped numeric index to Manager::playSe() and returns 0.

Manager::playSe(int) at ARMv7 0xDF0FC:
- selects a shared_ptr<ipl::SoundEffect> from the manager's sound-effect collection at Manager +0x28, using index × 8 as the byte offset;
- sets that effect's volume from CommonConfig::instance() (the first configuration float);
- calls SoundEffect::play(false), so this path does not request looping.

The Manager method itself has no visible index-range validation before indexing the collection. The script dispatch table supplies mapped indices 0..25 for its defined command selectors 0..34. Values outside 0..34 do not receive a defined selector assignment in the jump table and should be treated as unsupported input rather than assigned a guessed sound.

The command does not increment a Script wait counter or set Script +0x110; it returns through the ordinary command-dispatch path.

## Command argument layout — opcode 33 (stopBgmScript)

Opcode 33 dispatches to Script::stopBgmScript(std::string const&) at ARMv7 address 0x6E264.

The handler reads no command-string arguments. It calls Manager::instance()->stopBgm() and returns 0.

Manager::stopBgm() at ARMv7 0xDFF8:
- returns if the shared_ptr to the current BackGroundMusic object at Manager +0x34 is empty;
- checks BackGroundMusic::isPlaying() and returns if the stream is not playing;
- otherwise calls BackGroundMusic::stop() and stores -1 in the current BGM ID at Manager +0x3C.

The handler does not alter a Script wait state. This is an explicit stop command, separate from opcode 30/31 track replacement.


## Command argument layout — opcode 35 (skipGotoScript)

Opcode 35 dispatches to Script::skipGotoScript(std::string const&) at ARMv7 address 0x6E198.

| Command string offset | Type | Native use |
|---:|---|---|
| +1 | s8 | Skip permission switch |
| +2..+3 | s16 BE | Absolute nested-command index to use when skip is enabled |

The handler:
- if signed byte +1 is zero, stores -1 in Script +0x11C, disabling the skip target;
- otherwise reads a signed BE16 value at command-string offset +2 and stores it unchanged at Script +0x11C;
- returns 0, without advancing Script +0x10C or setting a wait state.

### Skip permission and execution are separate

Script::isSkipable() at ARMv7 0x6DA5C returns true exactly when Script +0x11C is not -1. This is a query for whether a skip target has been configured; it does not perform the jump.

Script::skip() at 0x6DA6C performs the actual skip only when Script +0x11C is not -1:
1. Copies the configured target from +0x11C into the current nested-command index at +0x10C.
2. Clears Script +0x110 to -1.
3. Clears the skip target at +0x11C to -1.
4. Restores the saved map-view position from Script +0x754/+0x758 to Game +0xA648/+0xA64C.
5. Calls Script::ScriptInit().

ScriptInit resets the script's timer, fade/tone state, shake state, and several effect fields; it does not overwrite the already-selected command index at +0x10C. The next command-dispatch pass therefore resumes from the target configured by opcode 35.

The BE16 target is stored and used without the minus-one adjustment seen in gotoScript and randomGotoScript. Preserve this distinction: opcode 35 configures a skip destination; the separate Script::skip() method consumes it when the player/system actually requests skipping.


## Command argument layout — opcode 36 (yesNoScript)

Opcode 36 dispatches to Script::yesNoScript(std::string const&) at ARMv7 address 0x6E160.

| Command string offset | Type | Native use |
|---:|---|---|
| +1..+2 | s16 BE | Target nested-command index for one answer branch; stored at Script +0x73C |
| +3..+4 | s16 BE | Target nested-command index for the other answer branch; stored at Script +0x740 |

The handler performs two FileManager::GetBuffTo2Byte reads at offsets 1 and 3, stores the signed results at +0x73C and +0x740 respectively, and returns 0. It does not choose an answer or set Script state 36 itself.

### SelectFunc — branch selection

Script::EventCtrl() calls Script::SelectFunc() only when Script +0x110 equals 36. SelectFunc at ARMv7 0x6D764 then checks Game +0xE98:
- if that byte is zero, it returns without selecting a branch;
- otherwise it clears Game +0xA87C, reads the selection value at Game +0xE8C, and computes the target field from that value.

The pointer calculation is Script +0x73C + (1 - selection) * 4:
- selection 0 reads Script +0x740;
- selection 1 reads Script +0x73C.

It then stores the selected value into the current nested-command index at Script +0x10C and clears Script +0x110 to -1. Thus the two BE16 values are branch targets, and the selection is delivered separately through Game state before SelectFunc is invoked.

No text labels or semantic names for the two choices are encoded by this command handler. Preserve the selection value as numeric 0/1; do not assume which branch should be labelled Yes or No without tracing the UI text/selection producer.


## Command argument layout — opcode 37 (ifScript)

Opcode 37 dispatches to `Script::ifScript(std::string const&)` at ARMv7 address 0x737AC.

| Command string offset | Type | Confirmed native use |
|---:|---|---|
| +1 | s8 | Condition category passed to `Script::ConditionCheck` |
| +2..+3 | s16 BE | Branch target command index; the handler subtracts one before storing it |
| +4 onward | category-specific | Operands consumed by `ConditionCheck`; layouts are documented in the ConditionCheck section above |

The handler also retrieves the first byte of the active event descriptor:
1. Reads the active event index from Script +0x108.
2. Uses that index to select the corresponding 30-byte descriptor string from the array at Script +0xB2C.
3. Reads the signed first byte of that descriptor.
4. Calls `Script::ConditionCheck(category, commandString, 4, descriptorByte0)`, where category is signed byte +1 and offset 4 is the start of this command's condition operands.

The fourth argument is passed on the stack, but the inspected ARMv7 implementation of `ConditionCheck` does not read it in any of its six category branches. Its semantic role is therefore unresolved; do not treat it as a proven expression-variable token.

Branch behavior:
- If ConditionCheck returns nonzero, the handler reads the signed BE16 target at command-string offset +2, subtracts one, and stores the result in Script +0x10C.
- If ConditionCheck returns zero, it leaves Script +0x10C unchanged.
- It returns 0 in both cases. The shared ScriptFunc continuation then increments Script +0x10C by one. Consequently, a true condition resumes at the encoded target, while a false condition advances to the next nested command.

The target is therefore encoded in the same inclusive-index form as `gotoScript`: the handler stores target - 1 because the common dispatcher performs the subsequent +1. Do not copy the raw BE16 value directly into Script +0x10C.

The six condition categories (0–5), category-0 comparison operators, and operand readers for categories 2–5 are covered in the earlier `ConditionCheck` section. Opcode 37 itself is a branch wrapper around that shared evaluator; it does not duplicate the comparison logic.


## Command argument layout — opcode 38 (gotoScript)

Opcode 38 dispatches to `Script::gotoScript(std::string const&)` at ARMv7 address 0x6E138.

| Command string offset | Type | Native use |
|---:|---|---|
| +1..+2 | s16 BE | Absolute nested-command target index |

The handler reads a signed BE16 value at command-string offset +1, subtracts one, and stores the result in Script +0x10C (current nested-command index). It returns 0 and does not set a wait state. The shared ScriptFunc continuation then increments Script +0x10C by one, so execution resumes at the encoded target index.

This differs from opcode 35's user-skip target: opcode 38 immediately changes the command index during command dispatch, while opcode 35 only configures Script +0x11C for a later player/system skip request.

## Command argument layout — opcode 39 (randomGotoScript)

Opcode 39 dispatches to `Script::randomGotoScript(std::string const&)` at ARMv7 address 0x6E0F0.

| Command string offset | Type | Native use |
|---:|---|---|
| +1 | u8 | Number/range bound passed to `Common::Random::operator()(int)` |
| +2 onward | repeated s16 BE | Candidate nested-command target indices |

The handler:
1. Reads byte +1 as unsigned and passes it as the bound to `Common::Random::operator()(int)`.
2. Receives a random index. The native Random implementation returns 0 when the bound is <=0; for a positive bound N it returns a value in 0..N-1.
3. Computes the selected target's byte offset as `2 * (randomIndex + 1)`.
4. Reads a signed BE16 target at that offset.
5. Subtracts one and stores the result in Script +0x10C.
6. Returns 0; the common ScriptFunc continuation increments the stored index by one.

Thus, for a positive bound N, the handler chooses one of N BE16 target entries at offsets +2, +4, ..., +2N. If the bound byte is zero, Random returns zero and the first target at +2 is selected. The handler itself does not validate that the command string contains enough bytes for the selected table entry; valid script data must provide the target table expected by the bound.

Unlike opcode 38, opcode 39 does not use a fixed target at +1: it selects one target from the BE16 table using the shared MT19937-based Random helper. Neither handler sets a Script wait/control state.


## Command argument layout — opcode 40 (gameEndScript)

Opcode 40 dispatches to `Script::gameEndScript(std::string const&)` at ARMv7 address 0x6E7B0.

| Command string offset | Type | Native use |
|---:|---|---|
| +1 | s8 | Value stored as the game's end/winner-result selector |

The handler:
1. Reads signed byte +1.
2. Stores it in the parent Game object at +0xA850.
3. Calls Script::ScriptStackClear().
4. Returns 1 to Script::ScriptFunc.

The dispatcher treats a nonzero handler return as an immediate exit from the current ScriptFunc call, so the common command-index increment is not performed.

Script::ScriptStackClear() at ARMv7 0x6E68C:
- fills all 16 entries in the script-call stack array at Script +0xC8..+0x104 with -1;
- sets Script +0x108 (current nested-command index), +0x110 (control/wait state), and +0x118 (saved/start script state) to -1.

The Game-side consumer `Scene::Game::hasWinner()` at 0xE884 returns true exactly when Game +0xA850 is not -1. This proves that opcode 40 sets the game's end-result/winner-present field and clears the active script stack. The exact interpretation of the signed selector values beyond the -1/no-result sentinel is not established by this handler alone; preserve the signed byte as a numeric result value.

## Command argument layout — opcode 41 (shared command advance)

Opcode 41 has no dedicated handler. Its jump-table entry targets the shared cursor-advance block at ARMv7 0x73BB8, which increments Script +0x10C by one and proceeds through the normal end-of-command check. It reads no command-string operands. Opcode 40 is `Script::gameEndScript` and is documented in the preceding section.

## Command argument layout — opcode 42 (ScriptFuncEnd)

Opcode 42 dispatches directly to `Script::ScriptFuncEnd()` at ARMv7 address 0x70D00.

This command reads no command-string operands. ScriptFuncEnd:
1. Clears Script +0x198.
2. Sets Script +0x108 and +0x110 to -1.
3. Checks the first entry of the 16-element saved-script stack at Script +0xC8.
4. If that entry is not -1, calls `Script::ReserveScript(savedScriptIndex)`, shifts the remaining saved-script entries down by one slot, and resets the final slot to -1.
5. Calls `Scene::Game::endEventScene()`.

ReserveScript checks for an available slot in the 16-element script stack and restores the requested script context. Therefore opcode 42 ends the current event-scene script and can resume a previously saved parent script when one exists. It is distinct from opcode 40: opcode 40 sets the Game +0xA850 end-result value and clears all saved script entries; opcode 42 ends the current event and attempts to pop/restore the saved script context.

## Command argument layout — opcode 0 (messageScript)

Opcode 0 dispatches to `Script::messageScript(std::string const&)` at ARMv7 0x6F6E0. It forwards four bytes from the nested command string to `Scene::Game::addEventText(int,int,int,int)` at 0x146C4:

| Command string offset | Type | EventData field |
|---:|---|---|
| +3 | u8 | field 0 |
| +1 | u8 | field 1 |
| +6 | s8 | field 2 |
| +4 | u8 | field 3 |

The exact call order is `addEventText(byte[+3], byte[+1], signed(byte[+6]), byte[+4])`. Scene::EventText::add at ARMv7 0x85004 copies these four 32-bit arguments, in the same order, into one 16-byte `Scene::EventData` record.

### Confirmed downstream consumers

The complete four-word `Scene::EventText::EventData` field map, two direct producers, lifecycle and ARMv6/ARMv7 address table are now documented in [EVENT_TEXT_DATA_LIFECYCLE_NOTES.md](EVENT_TEXT_DATA_LIFECYCLE_NOTES.md). In summary: field 0 selects left/right/message rendering; field 1 selects message text and participates as the secondary selector in map-specific name overrides; field 2 is the primary `getNameId` selector and name/portrait texture-cache key; field 3 feeds the face-atlas sub-rectangle calculation for name IDs <=6. The crucial call order is `getName(field2, field1)`. Keep this EventData separate from the DAT event descriptor and nested command record. The raw suspend copy remains four words per record as documented in `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 10.



## Command argument layout — opcode 1 (generalMessageScript)

Script::generalMessageScript(std::string const&) is present in both executable slices:
- ARMv7: 0x6F654
- ARMv6: 0x70E80

The handler obtains the selected state from command byte +4, then reads that state's STATE_DATA +0x14 value as generalId. It does not derive this value from the command itself.

The four arguments passed to Scene::Game::addEventText(int,int,int,int) are:

| addEventText argument | Native value |
|---:|---|
| 1 | unsigned command byte +3 |
| 2 | unsigned command byte +1 + generalId |
| 3 | generalId + 1 |
| 4 | unsigned command byte [+6 + generalId] + generalOffset[generalId] |

generalOffset is a read-only 32-bit lookup addressed through the static table base at VA 0xFE614 in both slices. Its first eight words are 0, 5, 10, 15, 24, 29, 34, 20. The handler indexes this table directly with generalId; the table contents are recorded as numeric offsets only. This does not establish a display name, message category, or allowed generalId domain. Preserve the command's dynamic [+6 + generalId] access and do not replace it with a fixed field offset.

The addEventText call sites are ARMv7 0x6F6B8 and ARMv6 0x70EE4. The downstream EventText path is the same one already established for opcode 0:
- EventData field 1 (the second addEventText argument) is passed to Event::Map::getMessageId(mapX,mapY,field1);
- field 2 (the third argument) participates in Event::Map::getNameId(mapX,mapY,field2);
- fields 0 and 3 remain positional values whose full game-facing semantics are not assigned here.

After queuing the dialogue event, the handler sets Script +0x110 to 0, increments Script +0x10C exactly once, and returns 1. The nonzero return makes ScriptFunc return immediately without applying its common cursor increment. Thus this handler advances the nested-command index by one and yields after submitting the EventText data; it is not the synchronous-return path used by opcode 0.

### Real command-string census

The 66 sections that terminate the native cursor walk contain 605 opcode-1 command strings:
- freemap.dat: 597;
- tgs2009_map.dat: 8;
- map.dat and trial_map.dat: none.

**Correction: the command string is 13 bytes, not 14.** The stored nested subrecord has a 14-byte wire extent for these records: marker byte, signed-length byte, and 12 payload bytes. Script::LoadMapEvent constructs the std::string as marker + payload; it does not include the length byte. Therefore command-string offsets must be measured from that 13-byte resulting string, not from the raw nested subrecord. tools/inspect_map_events.py correctly models this as marker + payload; no parser change is required.

The 605 opcode-1 resulting command strings have these confirmed distributions:
- length: 13 bytes for all 605;
- command byte +1: 11:57, 26:164, 41:32, 61:132, 75:132, 121:64, 138:24;
- command byte +3: 0 in 428 records, 1 in 177 records;
- command byte +4 (selected STATE_DATA index): 0:221, 1:137, 2:125, 3:122;
- command byte +2 is not read by this handler; +5 is also not read by this handler.

The resulting field-3 expression is the native dynamic lookup: cmd[6 + generalId] + generalOffset[generalId]. The 12-word generalOffset table is [0,5,10,15,24,29,34,20,21,22,23,22] (ARMv7 base 0xFE614, ARMv6 base 0x100614). Conditional field-3 results across the 605 command strings, if generalId is the row index shown, are:

| generalId | Dynamic command byte | Added offset | Resulting EventData field 3 values (frequency) |
|---:|---|---:|---|
| 0 | cmd[6] | 0 | 0:58, 1:132, 2:375, 4:40 |
| 1 | cmd[7] | 5 | 5:58, 6:132, 7:375, 9:40 |
| 2 | cmd[8] | 10 | 10:1, 11:189, 12:252, 13:163 |
| 3 | cmd[9] | 15 | 15:190, 17:335, 19:80 |
| 4 | cmd[10] | 24 | 24:1, 25:189, 26:415 |
| 5 | cmd[11] | 29 | 29:1, 30:189, 31:415 |
| 6 | cmd[12] | 34 | 34:133, 35:189, 36:283 |

This table is conditional on the runtime STATE_DATA[state].+0x14 value; it must not be interpreted as every row being used for every command. In the supplied tgs2009_map.dat section 13, the section's SetRegulation bit 0x02 seeds state general IDs [0,10,9,8], and the eight opcode-1 commands select state indices 0–3 twice each. Thus the six records for states 1–3 calculate indexes cmd[16], cmd[15], and cmd[14] from a 13-byte string, outside its logical length. The native handler has no local bounds check here. Preserve this as a real native data/code mismatch; do not silently clamp, pad, or invent bytes to make the read valid.

For opcode 0, field 3 is the unsigned command byte +4. Across 1,550 opcode-0 records its observed domain and histogram are: {0:573, 1:25, 2:93, 3:31, 4:66, 5:67, 6:6, 7:16, 8:4, 9:5, 10:48, 11:19, 12:11, 15:57, 16:1, 17:53, 18:9, 19:15, 20:154, 21:33, 22:13, 23:32, 24:24, 25:12, 26:20, 29:18, 30:16, 31:12, 34:32, 35:18, 36:67}.

The registered `Event::Map::getNameId()` dictionary is now fully decoded, and the actual DAT corpus join is recorded in `EVENT_NAME_ID_CORPUS_AUDIT.md`: 839 opcode-0 records have proven runtime Story/Tutorial/Free Map keys (838 vector hits plus one `field2=-1` sentinel); all are in range. Of 597 Free Map opcode-1 records, 24 are fully resolved from section33's seeded general IDs and 573 remain symbolic because `FreeModeData +0x10` supplies the user's selected generals. Network selector5 is not normalized to Free Map mode1, and archive-only trial/TGS sections are not assigned current runtime map keys.

## Command argument layout — opcode 2 (sentenceScript)

Script::sentenceScript(std::string const&) is:
- ARMv7: 0x6F5FC;
- ARMv6: 0x70E20.

The handler does not read the supplied std::string pointer or any command operands. Its behavior is controlled by Game state:

1. It increments Script +0x10C by one immediately on entry.
2. It reads Game +0xA7E4. If this selector is not 0, it skips the Story-ending check.
3. For selector 0, it reads Game +0xA7E0; the ending check continues only when the stage index equals 9.
4. It calls Scene::Game::isOwnOnlyAlive() const (ARMv7 0xF6C4; ARMv6 0x10090).
5. If that method returns true, it calls Scene::Game::toEndingProcess() (the call sites are ARMv7 0x6F648 and ARMv6 0x70E6C).
6. It returns 0 in all paths.

isOwnOnlyAlive() reads the four boolean ruin-state flags at Game +0xA810. It returns true only when exactly one of the four states has a zero ruin flag (is not marked ruined) and that remaining state index equals Game +0xA7E8. This is a state-derived terminal condition; it does not inspect the command payload.

**Cursor behavior is important:** because sentenceScript increments Script +0x10C itself and returns 0, the common ScriptFunc postamble increments the same cursor once more. One opcode-2 command therefore advances the nested-command index by two positions. This double advance is present in both slices: ARMv7 postamble 0x73B94–0x73BC0, ARMv6 postamble 0x753D8–0x75404. The handler is synchronous (return 0), so the dispatcher may continue in that same EventCtrl call at the resulting cursor.

### Real command-string census

There are 40 opcode-2 strings in the 66 terminating sections:
- map.dat: 11;
- trial_map.dat: 10;
- tgs2009_map.dat: 12;
- freemap.dat: 7.

All 40 sampled strings are 20 bytes including the marker. Their bytes vary between records, but the native handler does not inspect them. Preserve the complete raw strings; this analysis does not assign meanings to the unused payload bytes or claim that 20 bytes is a required length for unsupplied data.

The handler's Story selector/stage/sole-survivor gate is distinct from the raw contents of the command record. In non-Story selectors and in Story stages other than index 9, the handler still performs the same internal cursor increment, returns 0, and therefore receives the common second increment.

## Command argument layout — opcode 3 (expressionScript)

Opcode 3 dispatches to `Script::expressionScript(std::string const&)` at ARMv7 0x703A0. The handler first computes a signed integer value, then applies a numeric action selected from the command bytes.

### Value source

| Command string offset | Type | Confirmed use |
|---:|---|---|
| +5 | s8 | Value-source selector |
| +6 | s8 | Variable type when selector at +5 equals 1 |
| +7..+10 | s32 BE | Literal value, or second argument to GetExpressionVariable |
| +4 | s8 | Post-resolution mode; value 3 applies randomization |
| +1 | s8 | Numeric expression action selector |
| +2..+3 | s16 BE | Action-specific selector/index |

When byte +5 is 1, the handler reads signed byte +6 as a variable type, reads signed BE32 at +7, and calls `Script::GetExpressionVariable(type, argument)`. For every other byte +5 value, it uses the signed BE32 at +7 directly as the expression value.

When signed byte +4 is 3, it replaces the value with `Common::Random(value + 1)`. The Common::Random implementation returns values from 0 through bound-1, so this mode selects an integer from 0 through the original value inclusive, provided the original value is nonnegative and the bound is valid.

### GetExpressionVariable selector map

`Script::GetExpressionVariable(char type, int argument)` at ARMv7 0x70240 dispatches on signed type 0..6:

| Type | Accepted argument | Native value source |
|---:|---|---|
| 0 | 0 | `Game::getAliveStateCount()` |
| 0 | 1 | `Game::getTurnCount()` |
| 0 | 2 | signed Script +0x10 timer value divided by 30 using signed integer division (truncate toward zero) |
| 1 | 0 | `Game::getNeutralBaseCount()` |
| 1 | 1..4 | `Game::getBaseCount(argument - 1)` |
| 2 | 0..4 | `Game::getSoldierCount(argument - 1)`; argument 0 maps to -1, which the callee uses for neutral soldier count |
| 3 | passed through | `Game::getTeam(argument)` |
| 4 | passed through | `Game::getGeneral(argument)` |
| 5 | 0 | `Game::getEventArmyUser()`, if an event army exists |
| 5 | 1 | `Game::getEventArmySoldier()`, if an event army exists |
| 5 | 2 | `Game::getEventArmyDestBase()`, if an event army exists |
| 6 | 0..19 | Script's 20-element integer array beginning at Script +0x78 |

Unsupported type/argument combinations return 0. Type 5 also returns 0 when there is no active event army.

### Action selector and confirmed effects

The signed byte at command offset +1 selects a numeric action. The handler's branch table recognizes values 0..6:

| Action selector | Confirmed effect in the native branch |
|---:|---|
| 0 | Requires BE16 selector +2 == 2; byte +4 == 0 sets Script +0x10 to value×30, while +4 == 1, 2 or 3 subtracts value×30 from the existing field; the result is range-checked and reset to zero if invalid |
| 1 | No state mutation in this helper; returns through the common exit |
| 2 | No state mutation in this helper; returns through the common exit |
| 3 | Uses BE16 selector +2 as a STATE_DATA index; if its first 32-bit field differs from the resolved value, calls `Game::BetrayFunc(stateIndex, value)`, then stores the value in that field |
| 4 | Uses BE16 selector +2 as a STATE_DATA index and writes the resolved value to that record at +0x14 |
| 5 | Enters the active event-army branch and updates an ARMY_DATA record; its internal byte+4 submodes remain numeric/opaque |
| 6 | Uses the BE16 selector at +2 as an index 0..19 into the Script +0x78 integer array; signed byte +4 chooses assignment/add/subtract behavior (0 and 3 assign, 1 adds, 2 subtracts) |

Action selectors outside 0..6 return without changing the state. Some branches are conditional on valid STATE_DATA or active event-army state.

The data movement and called methods above are confirmed by the ARMv7 instructions. I have not assigned names to the remaining ARMY_DATA fields or to the Script +0x10 cursor beyond the operation demonstrated in this function.

## Read-only tracer

`tools/inspect_map_event_directory.py` parses all terminating prefix forms: mode 0 uses groups of four, mode 1 groups of one, mode 2 groups of two, and mode 3/control-3 groups of three. It explicitly rejects mode-3/control-7-or-11 because the native loop does not advance. It then traces the 256 chained signed-BE16 cursor reads. It reports:
- signed/unsigned control byte, low-two-bit mode selector, and mode-0 prefix-byte count;
- each prefix entry's offset, payload length, and next offset;
- start of the BE16 table and signed control word;
- all 256 BE16 read positions and signed deltas in JSON mode;
- final event offset and event-count byte.

Run:

    python tools/inspect_map_event_directory.py map.dat --section 11
    python tools/inspect_map_event_directory.py map.dat --section 8 --json
    python tools/inspect_map_event_directory.py freemap.dat --section 12 --json
    python -m unittest discover -s tests -v

The tests use synthetic sections to verify the corrected control-byte offset, mode-0 prefix groups of four, prefix bounds, a valid 256-read path, signed relative movement, final event offset, nested-parser metadata, opaque tail preservation, and cursor bounds. The full GitHub Actions validation workflow runs `python -m unittest discover -s tests -v`.

## ARMv7 call-site audit — DAT readers and opaque tails

The ARMv7 call-site cross-reference gives a bounded reader map:

- `MapData::readPackData(int) const` at 0x6BEEC has one in-image caller, `MapData::LoadMapData(bool)` at 0x6C390.
- `FileManager::ReadBuffPackData(std::string const&, int, int)` at 0x77D80 has five call sites: 0x6BF9C, 0x6BFF8, 0x6C060, 0x6C0B8, and 0x6C110. All five are inside `MapData::readPackData`.
- `MapData::LoadMapData(bool)` is called from `Scene::Game::LoadMapData(bool)` at 0x37BDC.
- The only call to `Script::LoadMapEvent(std::string const&, int)` at 0x74010 is at 0x6D0F0 inside `MapData::LoadMapData`. It receives the loader's local resource string and final cursor offset; that local string is destroyed before `MapData::LoadMapData` returns.
- The only direct `ReadResourceData` caller outside `MapData::readPackData` is `StoryStageData::load` at 0xBDCE4, a separate story-stage path.
- `Scene::Game::loadOverrideMap` and `Scene::Game::loadMapTexture` use texture/PVR loading paths, not `ReadBuffPackData` or the local map-section string.

No second ARMv7 reader for the skipped 15×15 spans or the opaque bytes after zero event-count positions was found in this call-site audit. This is a bounded negative finding for the inspected ARMv7 executable, not proof that the bytes are unused in every version or platform. Preserve them unchanged and do not assign semantics without new evidence. Resource selector names and the missing `MapInfo` payload are documented in DAT_FORMAT_NOTES.md.

## Runtime selection of the DAT section — fresh story versus saved story

The direct ARMv7 call chain narrows the cursor-table discrepancy:

1. `Scene::Game::startStoryGame()` at 0x3A420 writes zero to `Game +0xA7E0` for a fresh story. If `SaveData::Story +0x360` indicates an active current slot, it instead calls `Scene::Game::loadSaveData()` at 0x14AC4, which copies `SaveData::Story +0x364` into `Game +0xA7E0`.
2. `startStoryGame()` calls `Scene::Game::GameStart(bool)`. At 0x37F30, `GameStart` passes literal 1 to `Scene::Game::LoadMapData(bool)`, irrespective of its own boolean argument.
3. `Scene::Game::LoadMapData(bool)` at 0x37A7C constructs and initializes a local MapData object. `MapData::Initialize()` clears MapData +0x00. The caller copies `Game +0xA7E0` into MapData +0x04, then calls `MapData::LoadMapData(bool)`.
4. `MapData::LoadMapData(bool)` at 0x6C390 loads MapData +0x00 as the selector argument to the sole direct call of `MapData::readPackData(int) const`. No intervening write changes MapData +0x00, so this call selects resource selector 0 (`map.dat`).
5. The same readPackData path passes MapData +0x04 to `ReadBuffPackData` as a zero-based section index. For a fresh story that value is zero, which selects the first indexed section.

The saved-story path has a separate unresolved encoding detail: `Scene::Game::createSaveData()` writes `Game +0xA7E0 + 1` to the current StorySlot field at +4; `loadSaveData()` copies StorySlot +4 back to Game +0xA7E0 without subtracting one. This may encode progression state, but the reason is not established by these instructions alone. Preserve the observed +1 / direct-restore behavior without “correcting” it.

For the fresh story, the selected `map.dat` section is the first section, file range 0x3C–0x1699. Its cursor trace reaches offsets 0x920 (value 12), 0x92E (value 1667), and 0xFB3 (value -32446), after which the next cursor becomes -0x6F09. The bounded inspector therefore rejects the fourth read. This is now a selected-runtime-path discrepancy, not merely an out-of-bounds result from an arbitrary unselected section. The exact native cursor path still needs to be reconciled before changing the parser; see DAT_FORMAT_NOTES.md.

## Next bounded task
## ARMv6/ARMv7 cursor-path comparison

The same cursor implementation was independently checked in the ARMv6 and ARMv7 slices. Both versions:

- read width and height from section offsets 0x597 and 0x598;
- start the two-pass skip loop at 0x59B;
- advance by two bytes for each of two width×height passes;
- add one byte and arrive at mode offset 0x920;
- read the signed control byte at dataEnd, use its low two bits as the parser selector, and in mode 0 use its unsigned value as the four-entry prefix bound;
- call the same signed-BE16 reader implementation within their respective slices;
- read eight signed BE16 values per group, update the cursor by `value + 2`, and repeat until the group counter reaches 256.

The relevant entry points are ARMv7 `MapData::LoadMapData` 0x6C1E4 / first table read 0x6D0D4 / group loop 0x6D1C0–0x6D2DC, and ARMv6 `MapData::LoadMapData` 0x6D9B0 / first table read 0x6E898 / group loop 0x6E9A4–0x6EAC4. `GetBuffTo2Byte` is ARMv7 0x77CC8 and ARMv6 0x79524; both sign-extend the first byte and combine it with the following low byte.

The first sections of map.dat, trial_map.dat, and tgs2009_map.dat share the same 15×15 extents and control byte 0x05 at 0x91F (mode 1). The first BE16 payload word at 0x920 is 0x000C. The former negative-fourth-cursor conclusion is withdrawn: after the corrected mode-1 prefix, the full 256-read walk terminates and the first map.dat section has six events.

The historical negative-cursor result came from treating the first payload word at 0x920 as the mode byte. That interpretation is withdrawn; keep the corrected parser and its explicit rejection of the genuine mode-3/control-7-or-11 non-advancing cases.

## Next bounded task

The ARMv7 call-site audit above found no second reader for the skipped spans or opaque tails. The earlier negative fourth-cursor result is withdrawn. ARMv6 and ARMv7 agree on the corrected control-byte location and the terminating mode-1 walk for the first sections; map.dat section 1 parses six events to section end. The unresolved resource issue is the separate no-extension MapInfo required by selector 3, which is absent from the reduced archive.

The bundled nonzero event lists now provide real-section coverage: 66 terminating sections contain 548 descriptors and 12,955 nested command records, including the turnEnd-compatible record in map.dat section 11 above. Selector 3 still needs its missing standalone MapInfo resource for a real-file test; English.lproj/MapInfo.strings is not a substitute. See DAT_FORMAT_NOTES.md for the selector map and archive availability check.


## EventCtrl scheduling and the active-script gate

The turn-end reservation path was followed through the ARMv7 Script dispatcher and checked against the matching ARMv6 routines.

- Script::ReserveScript (0x709CC) distinguishes an idle script controller (Script +0x108 == -1) from an already-active script. When idle, the selected event becomes the active event; otherwise it is placed in the first free slot of the 16-entry queue at Script +0xC8. If no queue slot is available, the separate fallback path is used.
- Script::isRun() (0x6D734) is a direct test of the active-event field: it returns true exactly when Script +0x108 != -1.
- Script::EventCtrl() (0x73BF8) calls, in order, ScriptFunc, MessageFunc, optional SelectFunc when Script +0x110 == 36, then ShakeFunc, MapScrollFunc, EffectFunc, FadeFunc, ToneFunc, and its final counter update.
- ScriptFunc() (0x73840) advances the active event's current command according to its opcode and per-command wait state. On completion it calls ScriptFuncEnd().
- ScriptFuncEnd() (0x70D00) clears the active-event field, takes queue slot 0 if occupied, passes that event back through ReserveScript to activate it, shifts the remaining queue entries down, clears slot 15, and calls Game::endEventScene().

The call ordering in GameScene() is consequential: EventCtrl() runs before isRun(). A turn-end event detected from inside process-9 updateGamePlay() therefore cannot have its command body processed by the EventCtrl() call that already occurred earlier in that same scene update. If the event was reserved while idle, isRun() sees the newly active event later in the same GameScene() invocation; process 9 has already entered updateGamePlay() and completes that current invocation, but the next ordinary GameScene update processes the event through EventCtrl before the process switch. If another script was already active, the new event waits in the 16-slot queue and is activated by ScriptFuncEnd when the current script completes.

For processes other than 20, GameScene() returns after EventCtrl whenever isRun() is true. Thus an active or newly activated event prevents subsequent process-9 updates, including further TurnEndFunc() timer decrements, until the script controller becomes idle. Process 20 is the explicit exception and continues dispatching while a script is running. The supplied corpus does contain concrete nonzero event lists, including type-4 and type-5 timer records in fixed map.dat section 11; this static data/dispatch match is not a live runtime capture.

ARMv7 addresses: EventCtrl 0x73BF8, ScriptFunc 0x73840, ScriptFuncEnd 0x70D00, isRun 0x6D734, ReserveScript 0x709CC, GameScene guard/calls 0x38808–0x38830. ARMv6 contains the corresponding control flow and was checked for the same behavior.

## Script command stepping and wait-state behavior

The ARMv7 Script::ScriptFunc() dispatcher (0x73840) and the matching ARMv6 dispatcher (0x75088) show that event duration is not simply one update per command.

- The active event index is read from Script +0x108. The current command cursor is stored at Script +0x10C; the current execution/wait state is at Script +0x110.
- For ordinary command states, ScriptFunc obtains the command record for the active event and dispatches on its first byte. The jump table covers opcode values 0–42. Named handlers are visible for message/general-message/sentence/expression/flag/substitute/timer/item/entry/base operations/chain/forbidden/win-info/effect/fade/flash/tone/shake/map-scroll/map-fill/map-write/wait/BGM and SE operations/stop-BGM/skip-goto/yes-no/if/goto/random-goto/game-end. Several table values branch into the shared postamble without a dedicated handler in this dispatcher; their semantics remain unassigned here.
- A handler result of zero means the command completed synchronously: ScriptFunc increments +0x10C and can dispatch the next command in the same EventCtrl call. A nonzero result returns from ScriptFunc, leaving the command/state for a later update. Thus multiple immediate commands can be consumed in one scene update, while asynchronous commands can span many updates.
- The waitScript handler (ARMv7 0x6DA08; ARMv6 counterpart in the same Script slice) increments the command cursor, sets state +0x110 to 28, stores twice its first argument byte in +0x114, and returns nonzero. Script::wait() (ARMv7 0x6D85C; ARMv6 0x6F054) decrements that counter on subsequent ScriptFunc calls while state is 28; when the post-decrement value is <= 0 it changes state to -1. The next EventCtrl update can then resume command dispatch. The observed count is update calls, not seconds.
- Other states have explicit gates: states 0 and 36 return immediately; state 24 returns immediately; state 18 waits for the byte flag at +0xB48; states 28/29 take the wait helper path. Do not assign broader meanings to these state numbers without tracing their writers/readers.
- After each synchronous command, ScriptFunc compares the incremented command cursor with the per-active-event limit loaded through the pointer at Script +0xB20. When the limit is reached, it calls ScriptFuncEnd. That routine clears active event/state, promotes queue entry 0 if present (through ReserveScript), shifts the remaining 15 entries, and calls Game::endEventScene.

This is static dispatcher behavior in both ARM slices. It establishes how immediate and waiting commands affect the script pause, but not the exact duration of a real scenario event: no nonzero event table from the supplied completed examples has been confirmed. In particular, do not convert wait counts into wall-clock seconds or assume every opcode's argument/side effects are fully understood.

ARMv7 addresses: ScriptFunc 0x73840, wait 0x6D85C, waitScript 0x6DA08, ScriptFuncEnd 0x70D00. ARMv6: ScriptFunc 0x75088, wait 0x6F054; corresponding handlers were checked in the ARMv6 slice.


## Base ownership transition cross-reference

The full ARMv6/ARMv7 ownership-transfer audit is in `GAME_BASE_OWNERSHIP_TRANSITIONS_NOTES.md`. It covers `SetBaseUser()` per-state type-counter updates, `GetBaseNum()` aggregation, Shield/Cannon/Fort/Field-HQ cleanup, Sally handoff, Stable-triggered speed recalculation, and the AI neutral type-0 capture path in `SetComputerBase()`.
Script opcode 11 remains a distinct path: it transfers the soldier count with AddSoldier before SetBaseUser, then clears non-selected owner soldier slots and resets the base's transient +0x1C field.


### Native prefix-loop widths and mode-3 non-advancing case

The branch-specific counter updates are directly visible in both slices:

| Selector | Entries read per loop | Counter update |
|---:|---:|---|
| 0 | 4 | +4 |
| 1 | 1 | +1 |
| 2 | 2 | +2 |
| 3 | 3 | special: counter is reset to 2, then incremented to 3 |

ARMv7 mode-3 path: selector compare at 0x6D318; second entry path at 0x6D33C; the code stores 2 to the loop counter at 0x6D364, reads the third entry, increments that stored value to 3 at 0x6D39C, then branches back to the loop comparison at 0x6D3A0 → 0x6D0AC. On the next iteration the first entry temporarily increments the counter to 4, but the second-entry path resets it to 2 again. It therefore returns to 3 on every completed iteration.

ARMv6 confirms the same structure: selector compare at 0x6EB18; second entry path at 0x6EB20; counter reset to 2 at 0x6EB4C; third-entry increment to 3 at 0x6EB80; loop branch at 0x6EB84 → 0x6E870. The native prefix loop cannot reach control bounds 7 or 11 in the supplied mode-3 sections. This is a static non-termination condition if one of those sections is passed through this loader; it is not evidence that every such section is selected during ordinary gameplay.


## Story progression reachability of the mode-3 stall

The non-advancing mode-3 records are not merely unused test sections. The supplied native story path statically selects map.dat sections by the same zero-based stage index:

- ARMv7 Game::LoadMapData(bool) at 0x37A7C copies Game +0xA7E0 into the temporary MapData section-index field at +0x04 (0x37B60–0x37B7C), then calls MapData::LoadMapData with its bool argument.
- ARMv7 GameStart(bool) at 0x37F10 unconditionally calls LoadMapData(true) at 0x37F30–0x37F34. The ARMv6 equivalent is GameStart at 0x39064 and the call at 0x39080–0x39088; it also passes 1.
- The only direct call to Game::LoadMapData(bool) in each slice is this GameStart call. Thus the event/prefix parser's bool gate is true on this route.
- In the Story branch of updateResult, Game +0xA7E0 is compared with 9; if it is not 9, the code increments it and calls GameStart(false). ARMv7: updateResult 0x386A4, index check 0x386E8–0x386F4, increment 0x38744–0x38748, GameStart call 0x38754–0x38758. ARMv6: updateResult 0x39854, check 0x39898–0x398A4, increment 0x398F0–0x398FC, GameStart call 0x39904–0x39908.
- The same Game +0xA7E0 is used as the stage index by StoryStageData::getGeneral/getItem during initState. The story stage data contains ten rows, matching the 0..9 progression range.

Consequently, the sequential Story path selects map.dat sections 1 through 10 (1-based) as stage indices 0 through 9. In the supplied map.dat:
- section 6 / stage index 5: control 0x07, mode 3;
- section 7 / stage index 6: control 0x07, mode 3;
- section 8 / stage index 7: control 0x07, mode 3;
- section 9 / stage index 8: control 0x0B, mode 3;
- section 10 / stage index 9: control 0x0D, mode 1.

The first four of these are exactly the mode-3/control-7-or-11 records whose native progress counter cannot advance beyond 3. The byte cursor does advance: on the supplied map.dat it reaches the first index strictly beyond the section string at section-relative offsets 0x249E (section 6), 0x268F (section 7), 0x2AAE (section 8) and 0x2EEB (section 9). These are static bounded replays of the length-byte cursor, not claims about the value returned by an out-of-range native string access. The prefix count cannot satisfy its exit condition, and the subsequent 256 signed-BE16 reads / Script::LoadMapEvent are not reached by a valid in-bounds prefix parse. Do not silently repair this in the compatibility parser; retain a clearly surfaced validation error until a runtime capture or different native/data pair explains the discrepancy.


## TurnEndFunc Script timer substep — portable projection

The Script timer at Script +0x10 (the same word as Game +0x14) is updated at the tail of TurnEndFunc only while Script +0x0C bit 0 is set. Bit 1 chooses the direction: set means increment and clamp only when the incremented signed value exceeds `Script::getTimerMax()`; clear means decrement and clamp negative results to zero. The getter is a constant-return method in both native slices: ARMv7 `0x6DA50` loads the word at `0x6DA58`; ARMv6 `0x6F24C` loads the word at `0x6F254`. Both literal pools contain bytes `CA 40 13 00` (little-endian signed int32 `0x001340CA`, decimal 1,261,770). There is no `this`-field read or runtime input. After storing the updated value, TurnEndFunc requests EventCheck(5,0,0,0). With bit 0 clear, neither the value nor the type-5 event path is touched.

The `core/game/game_script_timer_pass.hpp` helper exposes that transition using the raw flag byte, current timer word and the paired-slice constant `kNativeScriptTimerMaximum = 0x001340CA`. It returns an EventCheck request flag, not a live Script callback. The helper does not implement timerScript command parsing, type-5 CheckTimerEvent descriptor mutation, queue reservation or EventCtrl execution. Six strict tests cover timer-off, count-up, max boundary, count-down/zero, flag-bit isolation and signed 32-bit wrap.


## TurnEndFunc Script timer helper — CI verified

`core/game/game_script_timer_pass.hpp` and six test groups passed CI #1515 on exact code/test SHA `033d8a11ded6f737b54deb851e4937d2b71f6e26`. The helper represents Script timer flags, count direction, caller-supplied maximum and type-5 EventCheck request. It does not execute EventCheck, mutate the type-5 descriptor, reserve an event or run EventCtrl. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48659989721.


## Portable Script EventCheck and reservation queue — first implementation checkpoint

`core/script/script_event_runtime.hpp` adds a narrow portable projection of the native Script event dispatcher and queue. `ScriptEventQueueRuntime` models Script +0x108 active event, the 16 pending indices at +0xC8..+0x104, the idle activation writes to +0x10C/+0x110/+0x11C, and the ScriptFuncEnd queue[0] promotion/left shift. `resetForMapLoad()` clears the fields written by ScriptStackClear but deliberately preserves +0x10C, which is not in that routine's confirmed write set.

`ScriptEventRuntime::eventCheck()` scans descriptor projections from index 0. For every candidate it first asks the injected IsEventAppear service, then matches signed descriptor +1 and +18, runs the confirmed type predicate, checks the injected hasWinner result, and only then calls ReserveScript. A failed predicate continues the search; a successful predicate with a winner does not reserve.

Implemented locally from the paired-slice evidence:

- Event type 4 selector 0: signed byte +19 equals EventCheck argument 3.
- Event type 4 selector 1: signed BE16 +19 equals Game::getTurnCount(), or sentinel 0x270F matches unconditionally.
- Event type 5: fired byte +24 gates repeat checks; target signed BE16 +22 is compared with timer/30 for count-up or (timer+29)/30 for count-down; one-shot +21==0 sets +24; interval mode reads signed BE16 +19 and updates +22, setting +24 at the count-up 0xA44B or count-down negative terminal.
- Event types 2/3 remain injected predicates. IsEventAppear and hasWinner also remain required injected inputs.

Queue capacity is exactly 16. The normal path activates immediately when +0x108 is -1; otherwise it writes the first free -1 slot. A full queue returns `queue_full_fallback_required` without overwriting an occupied entry. Native fallback/Tutorial behavior is intentionally not fabricated. ScriptFunc/EventCtrl execution, EventText, audio, resource loading, and the live Script/Game object remain outside this projection.

Native CI step `Run native Game Script timer tests` passed with 18 Script timer/EventCheck test groups on source/test SHA `bee1b6f631d228a0c0f1ff4301743f97f7509bc8` in workflow [48802413009](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48802413009). The complete workflow passed: 399 native groups, Python 52/52 and SDL3 CTest 3/3. All three GitHub Actions jobs concluded success.



## Script suspend component cross-reference

The complete native Script integer snapshot is a fixed 72-word vector, not just the first four active/pending event fields. The exact field offsets, signed-byte and float ×100 conversions, all 16 queue slots, setter restoration map, and outer payload location (elements 4132–4203) are documented in `docs/SCRIPT_SUSPEND_RESTORE_NOTES.md` and `docs/GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 9. The event command parser, dispatch opcode table and EventCtrl scheduling analysis in this file remain unchanged; do not infer semantics for raw Script field groups solely from their presence in the suspend snapshot.


## Outer suspend EventText / Result / OverrideMap cross-reference

The branch after the Script 72-word component is process-dependent: saved process 18 carries a four-word Result component only; non-18 branches carry a variable EventText block followed by two count-prefixed OverrideMap coordinate streams. The exact 16-byte EventData/four-word record format, 8-byte OverrideMapChip pair format, branch predicates, outer offsets and ARMv6/ARMv7 getter/setter addresses are in `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 10. The four EventData words remain semantically raw here; `Scene::EventText::EventData` is a different object from the DAT event-descriptor/command corpus described in this file. Do not merge the two formats.




**Portable replay execution checkpoint — CI #2677:** the plan is now executable through `GameEngineRuntime::executeSuspendOverrideMapReplay(plan, host)`. The engine passes its existing `OverrideMapRuntime` and `OverrideMapRewriteRuntime` owners to `executeGameSuspendOverrideMapReplayPlan`; it does not merge their separate state containers. The executor performs the requested first/second owner clears before replay, dispatches every plan action in the stored order (mapFill, two-argument mapReWrite or four-argument mapReWrite), then invokes the explicit host `updateSortedBaseData()` callback if requested. The plan now retains `savedScenarioSelector` so replay calls use the restored selector.

Native tests cover selector 23 horizontal then vertical replay, selector 29's per-pair `mapFill → mapReWrite` sequence, ordinary selector-9 two-argument replay in serialized stream order, vector clears and the sorted-base callback occurring after all replay actions. The executor is an explicit portable API; this commit does **not** claim that a production `Scene::Game::suspendLoad` or GameApplication resume path calls it automatically. Exact-SHA CI [#2677](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49183815369) passed native 119/119, Python 7/7 and SDL3 8/8. The new executor target passed all 4 groups; mapReWrite remained 45 projection and 30 runtime groups.

**One-call GameEngine restore facade — CI #2679:** `GameEngineRuntime::restoreSuspendOverrideMapFromPayload(payload, savedScenarioSelector, host)` now combines payload-to-plan decoding and replay execution. It returns plan status plus an optional execution result. When the saved process follows the Result-only branch (process 18), it returns `result_branch_has_no_override_map` before clearing either owner or invoking `updateSortedBaseData`. For non-18 branches it executes through the separate mapFill/mapReWrite owners in native order. Two added native groups verify a valid selector-23 payload to horizontal/vertical replay and process-18 no-mutation rejection. Exact-SHA CI [#2679](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49184122689) passed native 119/119, Python 7/7 and SDL3 8/8; the replay executor target passed 6 groups.

## EventText record lifecycle cross-reference

`Scene::EventText::EventData` is a 16-byte four-int presentation record. Its producers, complete traced field roles, map-specific name overrides, face-coordinate call, vector lifecycle and ARMv6/ARMv7 method addresses are in [EVENT_TEXT_DATA_LIFECYCLE_NOTES.md](EVENT_TEXT_DATA_LIFECYCLE_NOTES.md). Do not confuse these records with the separate 30-byte DAT descriptors and their nested command strings.


## EventData name-ID dictionary cross-reference

The complete ARMv6/ARMv7 `Event::Map::getNameId()` key-routing logic and all registered integer vectors are documented in [EVENT_NAME_ID_MAPPING_NOTES.md](EVENT_NAME_ID_MAPPING_NOTES.md). This is separate from the `Event::Data` message dictionary used by `getMessageId()`. The next data task is joining every actual opcode-0/opcode-1 EventData producer to its runtime mode, map index, active state/generalId and selected `field2` vector element.


## EventData name-ID corpus audit cross-reference

See [EVENT_NAME_ID_CORPUS_AUDIT.md](EVENT_NAME_ID_CORPUS_AUDIT.md) for per-domain results. The 839 opcode-0 runtime records have validated vector indexes, post-lookup override distributions and low/high face-branch counts. The only fully seeded opcode-1 group is Free Map ID32; the other 573 records depend on TeamConfig's selected `FreeModeData +0x10` general IDs. The TGS section13 records remain archive-only and preserve the known out-of-string dynamic field3 behavior.


## ConditionCheck type-2 source resolution — GetSoldierCount native body — 2026-12-12

The original universal Mach-O from the project Library was inspected in both ARM slices (executable SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`). The symbol addresses are:

- ARMv6: `Game::GetSoldier(int) const = 0x13B24`; `Game::getSoldierCount(int) const = 0x13E98`; `Game::GetBaseSoldier(int) const = 0x11FC8`.
- ARMv7: `Game::GetSoldier(int) const = 0x130DC`; `Game::getSoldierCount(int) const = 0x13450`; `Game::GetBaseSoldier(int) const = 0x115D4`.

In both slices, `getSoldierCount(int) const` is a one-instruction tail-branch to `GetSoldier(int) const`. The ExpressionVariable type-2 caller subtracts one from its argument and calls this thunk: ARMv6 0x71B2C..0x71B3C; ARMv7 0x702F4..0x70304.

`GetSoldier(state)` maps state -1 to BASE_DATA slot 4 (+0x18) and states 0..3 to slots 0..3. It scans occupied BASE_DATA rows 0..99 in order, skipping only type +0x00 == -1, summing the selected signed slot irrespective of base owner. For state -1 it returns immediately after this pass and does not scan ARMY_DATA. For states 0..3 it then scans all 30 ARMY_DATA rows in order and adds +0x08 when +0x00 owner matches the state. Native 32-bit accumulation wraps. This resolves the formerly open method equivalence precisely; it is not the per-base GetBaseSoldier method.

Implementation contract and source checksum are recorded in `docs/CONDITION_CHECK_EXPRESSION_VARIABLE_RUNTIME_NOTES.md`.


## ConditionCheck type-2 portable integration — verified implementation — 2026-12-12

The exact GetSoldierCount aggregate is now exposed by `MapRouteRuntime::nativeGetSoldierCount(stateIndex)` and wired into expression type 2.

- `stateIndex == -1`: BASE_DATA slot 4 (+0x18), all occupied rows 0..99, then return without ARMY_DATA.
- `stateIndex == 0..3`: matching BASE_DATA slot across occupied rows, followed by every ARMY_DATA +0x08 whose +0x00 owner matches the state.
- Both passes retain signed native 32-bit addition order. Invalid state returns zero; missing rows in a valid faction ARMY_DATA table remain unavailable instead of being treated as empty.
- Expression arguments 0..4 map to native states -1..3. The engine EventCheck and Free Map EventDataInit both use this owner calculation. Free Map initial army data is supplied through an optional `GameEngineHost::scriptInitialArmyDataSnapshot()` and installed into both bootstrap and long-lived MapRouteRuntime.

CI [#2189](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48928132090) passed exact SHA `7f33e0067ff4970559fb08040851c0c21207b399`: native progression, Python and SDL3 platform jobs all succeeded. Full implementation trace, source checksum and tests are in `docs/CONDITION_CHECK_EXPRESSION_VARIABLE_RUNTIME_NOTES.md`.


## ConditionCheck type-0 argument 0 — GetAliveStateCount native owner

The native `Scene::Game::getAliveStateCount() const` body is now traced in both ARM slices:
- ARMv6: 0x1029C.
- ARMv7: 0xF8C8.

It loops over exactly four states. State i contributes one only when Game +0xA7EC bit i is set and `boost::array<bool,4>[i]` at Game +0xA810+i is false. Category-0 GetExpressionVariable type 0 argument 0 calls this function directly (ARMv6 0x71ACC..0x71AD4; ARMv7 0x70294..0x7029C). It is not a base/army counter.

The four bools are ruin-state flags:
- `SetGameEnd()` ARMv6 0x167B8 / ARMv7 0x15CA4 sets a selected false flag to true when `GetSoldier(i)==0`; it does not clear it.
- `GameStart(false)` ARMv6 0x39064 / ARMv7 0x37F10 clears exactly four bytes [Game +0xA810, Game +0xA814). `GameStart(true)` skips the clear.
- `suspendSave(bool)` serializes the four bools; `suspendLoad()` calls GameStart(true), then restores the four saved values. The resumed ruin state therefore survives the GameStart call.

This establishes that alive-state count requires both the existing +0xA7EC mask and a complete four-bool ruin-state image. It must remain unavailable when the ruin flags have not been seeded/restored, rather than assuming all states alive. The complete owner and snapshot requirements are in `docs/CONDITION_CHECK_EXPRESSION_VARIABLE_RUNTIME_NOTES.md`.


## Correction: GetExpressionVariable type 0 / argument 2 reads Script +0x10 — 2026-12-12

The earlier selector-table row labeled this source “Game +0x10”. That was an incorrect base-object label. The original universal Mach-O was retrieved from the existing Library archive and the same function was inspected in both ARM slices.

Binary provenance:
- Archive `Hills and Rivers Remain.zip`, SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Main universal Mach-O, SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.

Exact instructions:
- ARMv7 `Script::GetExpressionVariable(char,int)`, entry `0x70240`: after preserving `this` in r5 and branching to type 0 / argument 2, the body executes `ldr r9, [r0, #0x10]` at `0x702AC`. At this point r0 is the Script object pointer. The following signed multiply/shift/add/subtract sequence computes division by 30, with signed behavior matching C++ integer division truncated toward zero.
- ARMv6 paired entry `0x71A78`: corresponding `ldr r9, [r0, #0x10]` at `0x71AE4`, followed by the same signed divide-by-30 sequence.
- The Game wrapper provides an independent pointer-offset check: ARMv7 `Scene::Game::EventCheck` at `0x14758` adds 4 to the Game pointer before calling `Script::EventCheck`. Thus Script is embedded at Game +0x04 in this wrapper; Script +0x10 is Game +0x14 when expressed relative to that Game pointer, not Game +0x10.
- `Script::isTimerOn()` and `Script::isTimerCountUp()` read byte Script +0x0C. That byte is the timer flags and is not the value used by this expression. `Scene::Game::TurnEndFunc` reads/writes Game +0x14 (the same Script +0x10 word) as the timer value.

Implementation implication: the correct owner is the already represented optional `GameEngineState::scriptTimerValueA714` field, whose comment aliases Game +0x14 / Script +0x10. The missing integration was only passing that initial optional value into the EventDataInit expression inputs; runtime EventCheck can use the current GameEngineState value directly. Do not divide Script +0x0C timer flags by 30 and do not invent a separate Game +0x10 word.


## Script +0x78 substitution array — reader, writers, and fresh/suspend lifecycle — 2026-12-12

The 20-element signed integer array occupies Script offsets `+0x78..+0xC7` (20 × 4 bytes). Its lifecycle has now been checked in both ARMv6 and ARMv7, including the fresh Game allocation path and suspend serialization.

### Reader: GetExpressionVariable type 6

`Script::GetExpressionVariable(char type, int argument)`:
- ARMv7 entry `0x70240`; type-6 branch at `0x70378..0x70390`.
- ARMv6 entry `0x71A78`; corresponding type-6 branch at `0x71BB0..`.

The branch accepts argument indexes 0..19, forms `Script + 0x78`, indexes the 20-element `boost::array<int,20>`, and loads the signed 32-bit word. An index above 19 takes the function's native zero-return path; a negative signed argument also fails the unsigned upper-bound check and returns zero. This reader is the same one invoked by expressionScript when its RHS requests another expression variable.

### Writer 1: opcode 5 substituteScript

`Script::substituteScript(std::string const&)`:
- ARMv7 entry `0x6F2C8`; array store at `0x6F398..0x6F3A4`.
- ARMv6 entry `0x70AD4`; paired body in the same relative structure.

The four-byte command string is decoded as:
- +1 unsigned BASE_DATA index;
- +2 signed soldier-word selector;
- +3 unsigned destination slot; `>19` returns synchronously before the BASE_DATA read.

The signed selector behavior and Sally addition are as documented in the opcode-5 section above. The computed signed soldier value is stored at `Script +0x78[destination]`. The checked-in DAT corpus has twelve opcode-5 strings, all targeting slot zero with selector zero; there are no observed opcode-5 strings in the Free Map DAT. Other selector branches and Sally additions are established by disassembly but are not claimed as corpus examples.

### Writer 2: expressionScript action selector 6

`Script::expressionScript(std::string const&)`:
- ARMv7 entry `0x703A0`; action-6 branch begins at `0x7077C` and stores at `0x707EC`.
- ARMv6 entry `0x71BD8`; action-6 branch begins at `0x71FA8` and reaches the matching array store before `0x7201C`.

The command is decoded in this order:
1. If signed byte +5 equals 1, signed byte +6 is the expression-variable type and BE32 at +7 is its argument; the result comes from `GetExpressionVariable(type, argument)`. Otherwise the BE32 at +7 is used as the immediate RHS.
2. Signed byte +4 is checked before the outer action dispatch. When it equals 3, the RHS is replaced by `Common::Random(rhs + 1)`. This randomization is part of the native action-6 operation-3 path too; a portable implementation must use an injected native-compatible RNG or leave that command unavailable.
3. BE16 at +2 selects the destination index. The action-6 branch accepts indexes 0..19 and returns synchronously for larger values.
4. Signed byte +1 selects the outer expression action. Only value 6 accesses the substitution array. Its signed byte +4 operation table is:

| Operation +4 | Native effect |
|---:|---|
| 0 | Assign the resolved/randomized RHS to the selected slot |
| 1 | Add RHS to the existing slot |
| 2 | Subtract RHS from the existing slot |
| 3 | Assign the randomized RHS (the earlier `Common::Random(rhs+1)` step runs before dispatch) |
| Other | No write |

The add/subtract operations read the old slot before storing the result. A portable implementation must not read an untouched/unknown slot as zero. The native operation uses 32-bit integer add/subtract; the portable projection should model the same 32-bit result without introducing C++ signed-overflow undefined behavior.

### Fresh-object initialization: unknown, not zero

The constructor and fresh-start paths do **not** establish zero for these twenty words:

- The Scene factory obtains a Game block with `operator new` (allocation size `0xAC44`) and calls `Scene::Game::Game()`; no zero-fill of the entire Game block is performed at that allocation site.
- `Scene::Base::Base()` at ARMv7 `0xC818` only installs the vtable pointer.
- Both ARM Script constructors were inspected. Neither writes the substitution-array range `Script +0x78..+0xC7`.
- `Script::ScriptInit()` was inspected and likewise has no store into that range.
- Fresh `GameStart(false)` follows ScriptInit and does not add a write to these twenty words.

Consequently, a fresh Game can contain untouched, indeterminate values in the native substitution array until a writer or saved-data restore supplies them. A portable runtime must not initialise the entire array to twenty zeroes. Represent untouched slots as unknown; a successful opcode-5 or expression-action-6 write makes only the selected slot known.

### Suspend save/load: all twenty words persist

The existing Script suspend vector includes every slot:
- `Script::getSuspendSaveData() const`: ARMv7 entry `0x712CC`; it pushes the words from `Script +0x78) up to but excluding `Script +0xC8` into the saved integer vector (20 words).
- `Script::setSuspendSaveData(int*)`: ARMv7 entry `0x70F34`; the copy loop at `0x71028..0x71054` restores the twenty words to the same range.
- Paired ARMv6 methods are `getSuspendSaveData()` at `0x72AF8` and `setSuspendSaveData(int*)` at `0x72760`; the same 20-word range is copied.
- `Game::suspendLoad()` calls `GameStart(true)) before `Script::setSuspendSaveData()` (ARMv7 call at `0x3926C`; ARMv6 at `0x3A43C`). Thus the saved array overwrites any transient state created by the preliminary GameStart/map-load path.

Portable ownership rule: use twenty optional signed words. Fresh state begins with all slots unavailable. A verified suspend restore can provide a complete twenty-word image. Opcode 5 and expression action 6 mark only their proven destination slots as known. Save/snapshot round-trips must preserve the optional-known mask as well as values until the real native save adapter is wired; do not fabricate unknown values.



## GetExpressionVariable type 5 — current Event Army owner — paired ARMv6/ARMv7 trace — 2026-12-12

The current-event-army expression source is the dedicated Game scalar `Game +0xA800`. It is not the Sally provisional-army index at `Game +0xABB8`, nor the Sally teleporter index at `Game +0xABBC`.

### Native field and accessors

| Operation | ARMv6 | ARMv7 | Observed operation |
|---|---:|---:|---|
| `Game::hasEventArmy() const` | `0xF1E8` | `0xE870` | signed word `Game +0xA800`; true exactly when value != -1 |
| `Game::setEventArmy(int)` | `0xF214` | `0xE898` | stores the supplied signed word at `Game +0xA800` |
| `Game::getEventArmyUser() const` | `0x10478` | `0xFAA0` | `ARMY_DATA[index] +0x00` |
| `Game::getEventArmySoldier() const` | `0x10454` | `0xFA7C` | `ARMY_DATA[index] +0x08` |
| `Game::getEventArmyDestBase() const` | `0x10430` | `0xFA58` | `ARMY_DATA[index] +0x14` |
| `Script::GetExpressionVariable(char,int)` | `0x71A78` | `0x70240` | type-5 dispatch |

Both architecture slices construct the ARMY_DATA table address as `Game +0x9D50` (instruction sequence uses `+40192` then `+80`). It is a 30-element array of 0x38-byte records. The three getters load the signed table index from `Game +0xA800`, call `boost::array<ARMY_DATA,30>::operator[]`, then load the field at the offsets above. The getters themselves contain no explicit bounds check. The portable runtime must never emulate an invalid index as a host out-of-bounds read.

`hasEventArmy` adds one to the stored index and returns true for any value other than -1. In the type-5 branch, `GetExpressionVariable` checks this first. When false (index exactly -1), all type-5 arguments return native zero. When true, signed argument 0 selects user, 1 selects soldier count, and 2 selects destination base; all other arguments take the native default-zero path. Thus for an active index, a valid 0..2 selector needs the corresponding complete ARMY_DATA row word. An unknown index or absent row remains unavailable in the portable projection. Do not turn unavailable into zero.

### Who writes and clears Game +0xA800

- `Game::GameStart(bool)`: ARMv6 entry `0x39064`, ARMv7 entry `0x37F10`. After `LoadMapData(true)` succeeds, the fresh-start branch (`resume == false`) stores -1 to `Game +0xA800`. The `resume == true` branch skips this reset, preserving the value that `suspendLoad` restores.
- `Script::CheckAreaEvent(string&,int,int,int)`: ARMv6 entry `0x7134C`, ARMv7 entry `0x6FB18`. Its successful area-match branch calls `Game::setEventArmy(armyIndex)`: ARMv6 call at `0x714E4`, ARMv7 at `0x6FCB0`. The selected index is the function's incoming fourth native argument (r3, forwarded from `Script::EventCheck`'s current army value). The setter runs on the successful predicate path before `hasWinner`/queue reservation completes.
- The failed area-check branch calls `setArmyEvent(index,-1)` for that ARMY_DATA row, but does **not** call `setEventArmy`; a previously selected Game +0xA800 value therefore remains unchanged.
- `Game::ArmyInit(int)`: ARMv6 entry `0x10390`, ARMv7 entry `0xF9B8`. It resets the selected ARMY_DATA record's +0x00 and +0x04 words to -1 and +0x08 to 0; when `Game +0xA800 == armyIndex`, it additionally writes -1 to the Game scalar. Other ARMY_DATA words, including +0x14, are not reset by this routine.
- `Game::suspendSave(bool)`: ARMv6 entry `0x2CAEC`, ARMv7 entry `0x2BBAC`. Both append the signed word at `Game +0xA800` to the suspend integer vector (ARMv6 load/address at `0x2CE74`, push at `0x2CE78`; ARMv7 at `0x2BF34`/ `0x2BF38`).
- `Game::suspendLoad()`: ARMv6 entry `0x39BB8`, ARMv7 entry `0x389E8`. Both restore the saved scalar from the same vector element to `Game +0xA800` (ARMv6 store at `0x39D48`, ARMv7 at `0x38B78`).

### Portable contract and integration point

1. Preserve `Game +0xA800` as `optional<int32_t>`; unknown is not the same as the known fresh-start sentinel -1. The host/save adapter may supply the initial value; do not infer -1 merely because a runtime object was constructed.
2. Type 5: unknown selector → unavailable; known -1 → zero for every argument; active selector with argument outside 0..2 → zero; active selector with argument 0..2 → corresponding signed row field only when index is in 0..29 and the row is owned.
3. `Script::CheckAreaEvent` changes the selector only after its predicate succeeds. The engine's type-3 EventCheck integration should commit `request.predicateValue` to `Game +0xA800` when `matchedEventIndex` proves that success, before returning winner/queue outcomes. A failed, unavailable, or non-matching check must leave the previous selector unchanged.
4. Mirror `ArmyInit(index)` as one engine operation: perform the existing partial ARMY_DATA row reset when that row is owned, then clear the event-army selector to -1 only when it equals the initialized index. Do not conflate this with Sally +0xABB8.
5. The same resolver input must feed Free Map EventDataInit and live GameEngine EventCheck/action-6 RHS evaluation; suspend copy/restore must carry the Game scalar alongside the other native Game globals.

The current portable expression resolver intentionally leaves type-5 arguments 0..2 unavailable because `GameEngineState` does not yet own `Game +0xA800`. The next implementation adds that optional scalar and the three optional row values from the existing `MapRouteRuntime::armyRoute(index)` owner, plus the type-3 writer and ArmyInit match-clear lifecycle. The binary trace is complete; runtime integration is not yet claimed here.


## Script::expressionScript outer selector 5 — current EventArmy mutation — paired ARMv6/ARMv7 trace — 2026-12-12

The outer `expressionScript` selector byte (+0x01) value 5 is a separate command family from selector 6 (the Script +0x78 twenty-word substitution array). It operates on the current Game event-army selected by `Game +0xA800`. It must not be conflated with `substituteScript` opcode 5, nor with Sally's provisional row selector at Game +0xABB8.

### Entry points and command fields

- `Script::expressionScript(std::string const&)`: ARMv7 entry `0x703A0`; ARMv6 entry `0x71BD8`.
- Outer selector 5 dispatch: ARMv7 `0x70578`; ARMv6 `0x71DA8`.
- The common parser reads the unsigned BE16 subselector from command bytes +0x02..+0x03, signed operation byte +0x04, signed RHS-mode byte +0x05, and when variable mode is one the signed expression type at +0x06 plus signed BE32 argument at +0x07..+0x0A. Otherwise RHS is the signed BE32 immediate at +0x07..+0x0A.
- The common operation-3 path calls Script-local `Common::Random(rhs + 1)` before outer-selector dispatch. Therefore a selector-5 route-reversal command still consumes the same RNG draw when its encoded operation is 3, even though its route branch does not use the resulting RHS.

### Current army gate and fixed native table

Selector 5 first checks `Game::hasEventArmy()`, which is true exactly when `Game +0xA800 != -1`. If the selector is -1, the branch returns without mutating an army. Otherwise it indexes the fixed 30-element `ARMY_DATA` table at `Game +0x9D50` using that signed current selector. The three selector-5 field operations target the row selected by this Game scalar.

The portable implementation must guard 0..29 rather than reproduce an unchecked native array access. Unknown current selector, an out-of-range active selector, or an unowned required row must remain unavailable; do not silently substitute row zero or a default army.

### Subselector 0 — ARMY_DATA +0x00 owner

The native branch changes the selected row's signed owner word (+0x00):
- operation 0 and operation 3: assign RHS, capped at an upper bound of 3;
- operation 1: add RHS to the current owner and cap the result at an upper bound of 3;
- operation 2: subtract RHS and clamp the result to a lower bound of 0.

The observed branches do not add a separate lower clamp to operations 0/1. This subselector does not call `ArmyInit`.

### Subselector 1 — ARMY_DATA +0x08 soldiers and 999 global cap

- operation 0 or 3 assigns RHS to the selected row's +0x08 soldier count;
- operation 1 adds RHS and caps this row's intermediate result at 999;
- operation 2 subtracts RHS using native 32-bit arithmetic.
- After storing the row's soldier count, native code calls `Game::GetSoldier(army.ownerStateIndex)`. This sums occupied BASE_DATA soldier slots for that state and all ARMY_DATA +0x08 values with the same owner. If the total is at least 1000, the selected row is reduced by the excess so the resulting total is 999. The implementation uses the equivalent native arithmetic `total - 999` (the disassembly sequence loads `GetSoldier()-996`, then subtracts three).
- If the final selected-row soldier count remains positive, the command ends without ArmyInit.
- If the final count is zero or negative, native code releases only this army owner's reservation bit from the source BASE_DATA direction word: `BASE_DATA[sourceBase +0x54 + 4*direction]`, mask `1 << ARMY_DATA.ownerStateIndex`. This is the same operation as releasing the selected army route segment's source/direction/owner reservation, not clearing the entire direction word.
- It then calls `Game::ArmyInit(Game +0xA800)`. ArmyInit partially resets the row (+0x00/+0x04 to -1, +0x08 to 0) and clears the Game current selector to -1 only when it matches the initialized row.

### Subselector 2 — reverse ARMY_DATA route

This branch reverses the selected route. The common expression parser and operation-3 RNG prelude have already run, but the route field transformation itself does not use the computed RHS:
- +0x04 is written to -1;
- +0x0C (source base) receives the previous +0x14 (next base);
- +0x10 (direction) receives the previous +0x18 (chain index);
- +0x14 (next base) receives the previous +0x0C (source base);
- +0x18 (chain index) receives the previous +0x10 (direction);
- +0x1C (movement progress) receives old +0x20 (progress limit) minus old +0x1C (progress);
- +0x20 and every other field not listed above remain unchanged.

Subselectors outside 0, 1, and 2 perform no selected-row mutation.

### Portable implementation boundary

The existing `ScriptExpressionAction6CommandHost` handles outer selector 6 only. Outer selector 5 is not the `substituteScript` opcode-5 command and currently falls through the generic Script command fallback; it remains a separate implementation task.

The available portable owners are:
- current EventArmy selector: `BombItemRuntimeState::matchArmyIndex`, the canonical owner of Game +0xA800 (do not create a duplicate `GameEngineState` member);
- selected row: `MapRouteRuntime::armyRoute(index)` / `armyRecordRawWords(index)`;
- native global soldier cap query: `MapRouteRuntime::nativeGetSoldierCount(ownerStateIndex)`, which mirrors Game::GetSoldier for a complete required projection;
- route reservation release: `MapRouteRuntime::completeRouteSegment(index)`, which clears the selected army owner's source/direction reservation bit;
- partial row reset and current selector clear: `GameEngineRuntime::applyNativeArmyInit(index)`.

The next implementation must preserve parser/RNG order, exact signed wrap/clamp behavior, use the canonical +0xA800 owner, and make the post-command type-5 expression read observe the changed row. The row mutation, reservation release and ArmyInit must not be partially committed when any required owner/input is unavailable.


## Type-5 runtime implementation correction — CI #2287

The earlier portable-gap paragraph under the GetExpressionVariable type-5 notes is historical and superseded. Type 5 is implemented and CI-verified on SHA `57018eff6e72f7a372bc1480429281a62d8feac5` (workflow #2287). Its canonical Game +0xA800 owner is `BombItemRuntimeState::matchArmyIndex`; do not introduce a duplicate `GameEngineState` scalar. The current portable next task is the separate `Script::expressionScript` outer selector 5 operation documented above.

## Script::expressionScript outer selector 5 — portable implementation verified — CI #2301 — 2026-12-12

Outer selector 5 is now implemented and routed independently from selector 6 and opcode-5 `substituteScript`.

Implementation:
- `ScriptExpressionAction5CommandHost` parses the native opcode-3 expression bytes, resolves the RHS before dispatch, and preserves the common operation-3 Script RNG prelude even for route reversal.
- Subselector 0 mutates the selected ARMY_DATA +0x00 owner with the native set/add/subtract rules and caps.
- Subselector 1 mutates +0x08 soldiers, applies the state-wide `Game::GetSoldier` 999 cap, and when the result is <=0 releases the selected route owner's direction bit before the native partial `ArmyInit` and matching +0xA800 clear.
- Subselector 2 reverses the selected route fields and reflects progress as old +0x20 minus old +0x1C, retaining all other raw words.
- The router dispatches selector 5 to its own host. It shares the same mutable `ScriptExpressionVariableInputs` object with selector 6, and refreshes it after a successful row mutation, so the following expression command sees the updated type-5 values without a stale copy.
- GameEngine's adapter uses `BombItemRuntimeState::matchArmyIndex` as the sole Game +0xA800 owner, `MapRouteRuntime::armyRecordRawWords`, `nativeGetSoldierCount`, `completeRouteSegment` and `applyNativeArmyInit`. No second +0xA800 state was introduced.

Verification:
- `tests/cpp/test_script_expression_action6.cpp`: `[PASS] 20 expressionScript action-5/action-6 command groups`.
- `tests/cpp/test_game_engine_runtime.cpp`: `[PASS] 74 GameEngineRuntime test groups`.
- The GameScene zero-soldier regression proves that only the selected owner's reservation bit is removed while another army's bit on the same direction remains.
- A separate GameScene regression starts with the valid reservation bit already clear and confirms the native mask-clear is idempotent: selector 5 still completes ArmyInit and clears the current selector.
- A sequential GameScene regression runs outer selector 5 followed by selector 6 with RHS `GetExpressionVariable(5,0)`; selector 6 stores the updated owner value, proving the mutable expression inputs are refreshed.
- CI [#2301](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48976379968) passed the exact current `main` SHA `552f375220821f97806a9ac6a97dda83d49b6aad`: native progression, Python and SDL3 platform jobs all succeeded.

The earlier "Portable implementation boundary" above is historical and superseded by this verified implementation. The native ARMv6/ARMv7 trace remains the source of truth for field semantics.


## Bundled first-Story SetGameEnd event containing opcode 40

The supplied first Story `map.dat` section (file range `[0x3C,0x1699)`, SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`) contains a concrete event record that connects the native `SetGameEnd()` EventCheck call to Script opcode 40.

- Event-count byte: section offset `0x1237`, value 6.
- Event index 4 descriptor: `0504010e0101000000000000000000000000040000000000000000000000`.
- Descriptor type byte +1 = 4; appearance byte +6 = 0; EventCheck selector byte +18 = 4; state match byte +19 = 0.
- Its four nested command records are: opcode 28 payload `0A`; opcode 0 payload `195B02000100`; opcode 30 payload `00010014`; opcode 40 payload `03`. The opcode-40 record starts at section offset `0x150D` (file offset `0x1549`).

In both ARM slices, `Scene::Game::SetGameEnd()` checks each entered state. For state 0 it requires A7EC bit 0 set, A810 ruin flag 0 clear and `GetSoldier(0)==0`; it then sets the ruin flag and calls `EventCheck(4,4,0,0)` (V7 `0x15D1C`, V6 `0x16830`). EventCheck's type-4 selector-4 branch matches descriptor +18 = 4 and +19 = the requested state index, and the event's appearance check succeeds immediately. With no winner (A850=-1), EventCheck reserves this event for later EventCtrl processing. See GAME_SALLY_MODE_LIFECYCLE_AUDIT.md, section 40, for the complete paired call chain and the remaining Sally overlap boundary.

This is static code/data reachability evidence, not a live playthrough or device capture.


## Section 11 event 3 — conditional Shield grant through the Sally-specific base-13 check

The full raw section-11 nested-record walk identifies event index 3 (descriptor section offset 0x1418):

`04020a040101000000000000000000000000040000000000000000000000`

It is a type-2 CheckBaseEvent with rectangle (10,4), size 1×1, immediate appearance (+6=0), selector +18=4 and wildcard auxiliary +19=4. By the native base-index-to-grid-center formula, this rectangle matches BASE_DATA index 13 only.

Nested command index 3 at section offset 0x1445 is opcode 7, payload `00 05 01`: state selector 0, inventory value 5, positive one-item control. The positive itemScript branch writes value 5 to the first free slot in STATE_DATA[0]'s five-slot inventory.

The matching caller is the Sally-specific branch of `DamageCalculate(int)`:
- it first checks BASE_DATA[index].owner == Game +0xA7E8 and `IsSallyBase(index)`;
- then, for the matching base index 13, calls `EventCheck(2,4,baseIndex,BASE_DATA[baseIndex].+0x1C)`: ARMv7 `0x2EB90`, ARMv6 `0x2FB3C`;
- that branch calls `ArmyInit(Game +0xABB8)` and clears A698 immediately before EventCheck: ARMv7 ArmyInit `0x2EB38`, A698 store `0x2EB4C`; ARMv6 ArmyInit `0x2FAE4`, A698 store `0x2FAF8`.

The event is therefore a conditional post-Sally-settlement Shield grant, not a starting inventory seed and not proof that opcode 7 executes while A698 is active. The Tutorial state-0 starting inventory is independently initialized to five -1 slots by initState selector 2; exact paired addresses are in GAME_SALLY_MODE_LIFECYCLE_AUDIT.md section 44.


## Shield raw item 5 EventCheck call order

The raw item-5 application path calls `EventCheck(4,0,itemId,0)` at the very start of `Game::UseItem`, before its item-category switch: ARMv7 `0x21C54`, ARMv6 `0x22A48`. For item ID 5, this is the section-11 type-4 timer descriptor match documented above. The category-5 Shield branch then configures the Shield base effect and ItemEffect positions (V7 `0x2221C–0x2233C`, V6 `0x23010–0x23130`), with no A698/ABB8 access, ArmyInit or cancelArmy. See GAME_SALLY_MODE_LIFECYCLE_AUDIT.md section 45.


## Section 11 type-5 timer EventCheck timing

The native poll is called from `TurnEndFunc()` after the Script timer +0x14 update/clamp:
- ARMv7: isTimerOn `0x258EC`; isTimerCountUp `0x258FC`; timer word store `0x25968`; `EventCheck(5,0,0,0)` call `0x25980`.
- ARMv6: isTimerOn `0x26740`; isTimerCountUp `0x26750`; timer word store `0x267BC`; `EventCheck(5,0,0,0)` call `0x267D4`.

This poll is inside the process-9 `updateGamePlay()` call chain and precedes its final A850 gate. The type-5 descriptor/command contents for Tutorial section 11 are documented above; this section adds the exact poll timing, not a claim that the event has actually fired in a live session.


## Complete Tutorial section-11 event census and Sally-reset classification

The selector-2 Tutorial path loads map.dat fixed pack index 10 (section 11). The original section is file range `[0x1622B,0x17856)`, length `0x162B`. Event count is 11 at section offset `0x1314`; the native-format parse of all descriptors and nested records ends at exactly section cursor `0x162B` with no unparsed tail.

The remaining critical record is event index 1 at section offset `0x1375`:
- descriptor `020207040101000000000000000000000000040000000000000000000000`;
- type 2 CheckBaseEvent, one-cell rectangle (7,4) which maps to BASE_DATA index 12, immediate appearance, selector +18=4 and auxiliary +19=0;
- nested opcode 11 payload `FF 17 00 00`: set the explicit base index 23 to owner/state 0 (head-base flag 0).

This event cannot create a new Sally reset while A698 is active. The only native `EventCheck(2,4,index,BASE_DATA[index].+0x1C)` call is in the Sally-specific `DamageCalculate` path (V7 `0x2EB90`, V6 `0x2FB3C`). That path requires the damaged base owner to equal active state A7E8 and `IsSallyBase(index)` to pass (V7 entry checks `0x2DF38–0x2DF54`, V6 `0x2EEE4–0x2EF00`). Both alternative cleanup branches call ArmyInit(ABB8) and write A698=0 before the shared EventCheck (V7 ArmyInit/store pairs `0x2EAB8/0x2EAC8` and `0x2EB38/0x2EB4C`; V6 `0x2FA64/0x2FA78` and `0x2FAE4/0x2FAF8`). Event 1 therefore reserves after Sally is already cleared for the base-12 settlement. Its later SetBaseUser target is base 23; the SetBaseUser Sally branch additionally requires IsSallyBase(target), which fails when the original Sally source index was 12 (V7 IsSallyBase/SetBattle/A698-clear `0x2D138/0x2D174/0x2D180`; V6 `0x2E0B0/0x2E0EC/0x2E0F8`).

The other section-11 records do not supply a mandatory active-Sally reset:
- Event 2 contains opcode 3 expressionScript payload `04 00 00 00 02 00 00 00 00 07`; it writes STATE_DATA[0].+0x14 = 7, not A698/ABB8.
- Events 7–10 contain opcode 10 setBaseSoldierScript, but that handler returns immediately when Game +0xA7E4 == 2 (Tutorial selector 2): V7 `0x6F3B4–0x6F3DC`, V6 `0x70BC8–0x70BF0`. Their base-soldier mutation is therefore disabled in this mode.
- Events 0 and 5 contain waits, text/effect and yes/no presentation commands; event 4 is timerScript; event 6 is the type-5 wait/message/wait/opcode-40 winner sequence. The event index 3 Shield grant remains classified in the preceding section.

See GAME_SALLY_MODE_LIFECYCLE_AUDIT.md section 48 for the full 11-entry index/selector/command census and the final conditional-overlap boundary.


## Story mode-3 cursor clarification — progress counter stalls, section cursor advances

The previous description “non-advancing prefix loop” refers only to the loop's progress counter. The string cursor at sp+0x30 advances through three length-prefixed entries on every mode-3 pass. It must not be described as a frozen cursor. Exact paired PCs, the independent Game+A828 → MapData+0x10 scan gate, raw section lengths/control bytes, and per-section first out-of-bounds index are recorded in docs/MAP_STORY_MODE3_CURSOR_STALL_NOTES.md.


## Mode-3 terminating control and pack comparison boundary

The three packs share a terminating mode-3/control-3 section 2: one three-entry group advances the counter to 3, then the 256 chained signed-BE16 reads stay in bounds and end at cursor 0x14A3. The control-7/11 sections 6–9 use the same mode-3 branch but cannot satisfy its counter bound. Section 9 differs across map.dat versus trial_map.dat/tgs2009_map.dat in only two payload bytes at 0x2734/0x2735 inside the same 28-byte entry; its length byte and parser cursor are unchanged. The universal Mach-O has exact literals for map.dat/freemap.dat but not trial_map.dat/tgs2009_map.dat, so those latter files are comparison evidence, not a proven runtime input. Full byte-level records: docs/MAP_STORY_MODE3_CURSOR_STALL_NOTES.md.


## Story mode-3 section 9 — concrete opcode-24 coordinate delta

The corrected Story mode-3 diagnostic trace identifies the two previously noted section-relative differences at 0x2734/0x2735 as arguments to a real Script command, not as prefix-table bytes.

- Section 9 has 11 CP932-compatible name entries; the corrected 256-delta table begins at 0x1409 and the event directory begins at 0x2505.
- Event index 1 (zero-based) begins at 0x2553, descriptor type byte +1 is 1, and its signed nested-command count is 101.
- Nested command index 90 (zero-based) begins at 0x2731. Its marker/opcode is 0x18 (24), signed length is 6.
- map.dat command: `18 06 FF 08 06 08 00 01`.
- trial_map.dat/tgs2009_map.dat command: `18 06 FF 19 13 08 00 01`.

Opcode 24 is `Script::mapScrollScript`. Its payload byte +1 is signed target selector -1, which selects explicit matrix coordinates; bytes +2/+3 are X/Y. Thus map.dat requests BASE_DATA's 10×10 matrix coordinate (8,6), while the two comparison packs request (25,19), which cannot match any of the 100 BASE_DATA rows. The handler then finds the matching BASE_DATA matrix coordinate and takes its world/map position as the scroll destination. The remaining bytes `08 00 01` are not read by the confirmed handler. Next: resolve the corresponding BASE_DATA record(s) and resulting map-view target. See `docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md`.


The 10×10 BASE_DATA mapping is `x=index%10`, `y=index/10`; `world_x=160*x+240`, `world_y=144*y+160`. The map.dat pair (8,6) resolves to index 68 and world point (1520,1024). The trial/tgs pair (25,19) has no match. The handler's no-match path loads zero for both world coordinates and still calls `worldToViewPos`, so the variant command feeds (0,0) into the view transform. This is not a 30×30 map-tile coordinate. See `docs/MAP_SCROLLSCRIPT_BASE_TARGET_RESOLUTION.md` for exact V6/V7 PCs and all explicit selector -1 targets in sections 6–9.


## mapScrollScript state selectors 0..3

The four state base indexes are read as signed bytes from section offsets 0x19–0x1C into `STATE_DATA[0..3].baseIndex`. `mapScrollScript` selectors 0..3 read the selected state's +0x04 base index, then the BASE_DATA row's world point +0x84/+0x88. Selector 4 returns without changing the scroll target; selector -1 uses the separate 10×10 matrix lookup. Full values and every command occurrence in sections 6–9: `docs/MAP_SCROLLSCRIPT_STATE_SELECTOR_RESOLUTION.md`.


## mapScrollScript view transform and scroll animation

Story startup selects `Scene::Matrix[0]` by writing zero to Game+0xA7E0. The mapScrollScript caller reads map-view scale at Game+42564, adds a scale-dependent anchor to the selected BASE_DATA world point, then calls `worldToViewPos`. It stores the returned vector at Script+0x744/+0x748, the normalized direction at +0x74C/+0x750, increments +0x10C and sets the scroll duration +0x110 to 24. ARMv6 pre-call anchor is `(304s,224s)`; ARMv7 is `(64+304s,64+224s)`. This raw input difference is not yet a proven final camera difference because the two worldToViewPos bodies differ. Full evidence: `docs/MAP_SCROLLSCRIPT_VIEW_TRANSFORM_NOTES.md`.
