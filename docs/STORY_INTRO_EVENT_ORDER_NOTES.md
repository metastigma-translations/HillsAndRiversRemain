# Story introduction and map-event scheduling after Result

This note follows the supplied non-final Story transition from the Result screen into the next map, through IntroductionText, map/fade setup, stage YAS animation, deferred type-1 release and process 1. The control-flow order was cross-checked in the retained ARMv7 and ARMv6 executable slices; command counts/bytes were checked against the actual DAT members in the supplied archive.

## 1. Result exit reloads the next map synchronously

For Story selector 0 at a non-final stage:

1. Result::update completes its fade-out and causes Game::updateResult to observe the embedded Result completion byte through Game +0x3165 (alias Result +0xC89).
2. Game::updateResult increments Game +0xA7E0, then calls GameStart(false). ARMv7 updateResult increment/call: 0x38744–0x38758; ARMv6: 0x398F0–0x39908.
3. GameStart(false) calls LoadMapData(true) synchronously. The bool passed to LoadMapData is literal 1 in both slices (ARMv7 GameStart 0x37F10, call at 0x37F30; ARMv6 GameStart 0x39064, call at 0x39080).
4. MapData loads the selected section and Script::LoadMapEvent decodes its event list. LoadMapEvent calls ScriptStackClear, ScriptInit, then EventDataInit for every descriptor.
5. During this initialization pass, successful type-0 descriptors call ReserveScript immediately; successful type-1 descriptors store their index in the single Script +0x118 pending slot. All supplied type-0 and type-1 descriptors have appearance byte +6 equal to zero.
6. Game::GameSceneInit is then called. It prepares the selected scene state and sets process 2. updateResult subsequently loads the map texture, sets process 0, and calls IntroductionText::show(Game +0xA7E0).

The new map's reservations are therefore made before process 0 is entered. EventDataInit does not execute nested commands inline. Also, updateResult itself is reached from a process-18 handler after that GameScene invocation's EventCtrl call has already happened, so the first new-map command dispatch is on the next eligible GameScene update.

The final Story stage is separate: when Game +0xA7E0 equals 9, updateResult takes process 21/Congraturation instead of incrementing the stage or calling GameStart/LoadMapData. The supplied mode-3/control-7-or-11 loader blocker in map.dat sections 6–9 remains a separate unresolved compatibility problem; the path described here is static control flow, not a live playthrough through those sections.

## 2. What the immediate type-0 scripts actually contain

The four supplied map packs contain 32 type-0 descriptors in the 66 sections whose native prefix/event cursors terminate. All 32 have descriptor byte +6 = 0, so their appearance check is immediate. The actual opcode census is:

| Opcode | Count | Native handler / known role |
|---:|---:|---|
| 2 | 25 | sentenceScript; checks the Story final-stage/sole-unruined-state Ending condition, independent of command payload |
| 4 | 4 | flagScript; direct EventFlag mutation |
| 9 | 22 | setBaseTypeScript; changes a BASE_DATA type |
| 28 | 25 | waitScript |
| 31 | 24 | bgmPlayScript |
| 33 | 3 | stopBgmScript |
| 35 | 25 | skipGotoScript; configures a skip destination |
| 37 | 25 | ifScript; conditional branch wrapper |
| 41 | 18 | shared command advance |
| 42 | 26 | ScriptFuncEnd |
| **Total** | **197** | **nested command records** |

No type-0 command in this corpus uses opcode 0 (messageScript) or opcode 1 (generalMessageScript). Therefore these immediate type-0 scripts do not themselves enqueue ordinary EventText messages through those two command handlers. They do perform conditional branches, flag/base-type changes, BGM changes, wait operations and script-end handling. They must not be described as replacing the Introduction narration with an EventText conversation.

The type-0 descriptor/command census by pack is:

| DAT member | Sections | Type-0 descriptors | Nested commands | SHA-256 |
|---|---|---:|---:|---|
| map.dat | 1–13 (four mode-3 sections stall before event parsing) | 8 | 55 | b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177 |
| trial_map.dat | 1–12 (four mode-3 sections stall) | 7 | 46 | 4a525f3b33e4b13f96411016e296b9fa6f31c619dfded0069dd3219c4c8be37c |
| tgs2009_map.dat | 1–13 (four mode-3 sections stall) | 6 | 37 | aff37299e0fa4bf6711b60a5853d0853b6f659a3532f9315bc77a3cba09630ca |
| freemap.dat | 1–40 (all terminate) | 11 | 59 | 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089 |
| **Total** | **78 indexed sections; 66 terminate** | **32** | **197** | |

Per-pack type-0 section membership:
- map.dat: 1, 2, 3, 4, 5, 10, 12, 13;
- trial_map.dat: 1, 2, 3, 4, 5, 10, 12;
- tgs2009_map.dat: 2, 3, 4, 5, 10, 12;
- freemap.dat: 10, 19, 26, 30, 31, 32, 33, 34, 35, 37, 40.

All five first Story sections in map.dat (sections 1–5, zero-based stage indexes 0–4) have one immediate type-0 record, and each includes exactly one waitScript command `1C 0F`. The stage-9 Story section (map.dat section 10) also has one immediate type-0 record and one `1C 0F`. Representative first-section script:

`25 01 00 02 00 01 02 | 23 01 00 08 | 29 | 29 | 29 | 1C 0F | 2A`

The commands remain numeric in the parser. Their known handler meanings are documented in MAP_EVENT_NOTES.md. In particular:
- opcode 37's signed BE16 branch target is encoded as target-1 because ScriptFunc applies the common +1 cursor increment after a synchronous return;
- opcode 35 only stores a skip target; the separate Script::skip() action consumes it;
- opcode 28 stores twice its argument in Script +0x114 and yields;
- opcode 42 ends the current event and clears/promotes the active Script context.

For the first Story section, opcode 37 may branch over the skip-configuration command depending on the group-0 flag check; both paths still reach the BGM/sentence/advance sequence and the wait command. The first Story type-0 event therefore has no opcode-0/1 message, but it does hold the script controller across its native wait interval.

## 3. Why IntroductionText waits for the type-0 event

The normal GameScene update order is:

1. updateFlagAnimation and updateDialog (the outer dialog guard can return early);
2. except process 8, Script::EventCtrl();
3. Script::isRun();
4. only if the script is idle (or process 20), dispatch the selected Game process handler.

Script::isRun() is exactly the test Script +0x108 != -1. EventCtrl therefore continues advancing the type-0 script while process 0 is selected, but the following isRun guard prevents updateIntroduction() from running while that script remains active.

The Story type-0 scripts in map.dat sections 1–5 each reach waitScript with value 15:
- the handler stores 15 × 2 = 30 at Script +0x114, sets Script +0x110 = 28, advances the command cursor and returns nonzero;
- subsequent ScriptFunc calls decrement +0x114 once per EventCtrl wait-update pass;
- when the post-decrement value reaches zero, Script::wait() clears the state to -1;
- the next ScriptFunc dispatch processes opcode 42, whose ScriptFuncEnd clears active event +0x108;
- on that GameScene update, the subsequent isRun check can now pass and process 0 may call updateIntroduction().

Thus the first five Story type-0 scripts hold IntroductionText behind one 30-pass wait plus the later ScriptFuncEnd pass. Count these as Script/EventCtrl update calls, not seconds or guaranteed rendered frames. A type-0 script that completes synchronously without yielding would not impose the same multi-update delay; the first five supplied Story records do contain the explicit wait.

## 4. IntroductionText process 0: update and draw are distinct from EventText

Game::updateIntroduction() calls IntroductionText::update(), then checks IntroductionText::isEnd(). If false it returns. If true, it calls Game::createTexture(), sets process 2 and resets Game +0xA890 to zero.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Game::updateIntroduction entry | 0x175E8 | 0x181B4 |
| IntroductionText::update call | 0x175FC | 0x181C8 |
| IntroductionText::isEnd call | 0x17604 | 0x181D0 |
| set process 2 | 0x1761C | 0x181E8 |

The draw path is not a single combined Introduction/EventText function:
- GameSceneDraw's process-0 branch calls IntroductionText::draw() (ARMv7 0x3E478; ARMv6 corresponding process-0 branch 0x3F78C).
- It then enters the common tail, which calls Script::DrawEventCtrl() (ARMv7 0x3E59C; ARMv6 0x3F8B0).
- If Game +0xA87C is nonzero, the common tail calls Game::drawDialog(). Dialog mode 7 calls EventText::draw(); other modes have their own dialogs.

Consequently, process 0 draws the Introduction narration and may also draw a separately active common dialog according to Game +0xA87C. Do not claim that Game::drawDialog is categorically absent during process 0. The type-0 opcode census above only shows that those type-0 commands do not themselves create opcode-0/1 EventText records.

Introduction.strings is a separate binary property-list resource from StoryTxt00.strings and StoryTxt01.strings. The supplied Introduction.strings has 17 numeric keys: 0–9, 29–34 and 36. IntroductionText::show(int) stores its argument and passes that same integer to loadText(int); this is confirmed by ARMv7 0x7D864–0x7D8C8. The dictionary's numeric keys should not be given an inferred story-stage mapping beyond the key values present in the resource. The StoryTxt dictionaries are separate event/dialogue resources, not interchangeable with Introduction.strings.

## 5. Process 0 → 2 → 4 → 3: map/fade and stage YAS setup

Once IntroductionText::isEnd() returns true, the next state transition is:

### Process 2 — updateFadeIn

Game +0xA890 is incremented once per eligible process-2 update. The routine returns while the incremented value is <=37; when it becomes 38 it resets the field and enters the mode-specific branch. For Story selector 0, it falls through to set process 4 and initializes MapView with the current stage index and native final-view position.

- ARMv7 updateFadeIn: entry 0x17314; process-4 setProcess call 0x1743C; MapView::init call 0x174E0.
- ARMv6 updateFadeIn: entry 0x17ED0; process-4 setProcess call 0x17FF8; MapView::init call 0x1809C.

The 38 is an exact count of eligible process-2 update calls for this fade transition, not seconds.

### Process 4 — updateMapView

For Story selector 0, with Game byte +0x43A1 nonzero, updateMapView:
- sets process 3;
- opens the stage animation selected by Game +0xA7E0;
- loads its texture into the Game YAS animation object.

Addresses: ARMv7 updateMapView entry 0x17188 and process-3 set 0x17218; ARMv6 entry 0x17D38 and process-3 set 0x17DCC. The corresponding animation open/load sites are ARMv7 0x17240/0x17250 and ARMv6 0x17DF0/0x17E00.

The nonzero +0x43A1 gate and the selector-0 branch are both native conditions; this is not a universal process-4 rule for every mode selector.

### Process 3 — updateStageAnimation

The stage YAS animation is stored at the Game animation member used by updateStageAnimation. While playback is not complete:
- Game +0xA890 counts the preparation/update phases up to 4;
- when the value reaches 4, it is set to 5, the animation is made visible and play(1) is called;
- the method continues calling Animation::update() while the animation remains active.

When the animation reports isPlayEnd():
- Game +0xA890 is decremented toward zero;
- at zero the animation is closed and its texture disposed;
- process 1 is selected;
- unless selector is 5, RunStartScript is called to transfer the pending type-1 event.

The exact Story selector-0 type-1 release is:
- ARMv7 updateStageAnimation entry 0x170C0; process1 at 0x1715C; RunStartScript at 0x17178.
- ARMv6 entry 0x17C68; process1 at 0x17D08; RunStartScript at 0x17D20.

This RunStartScript call happens inside the process-3 handler, after the current GameScene invocation's EventCtrl and isRun checks. It only reserves the pending event; it does not dispatch its commands inline. The first command dispatch is on the next eligible GameScene update.

## 6. Process 1: the type-1 event drains before EventText::update

The new map's type-1 event was stored in Script +0x118 during LoadMapEvent. Story selector 0 reaches RunStartScript from the stage-animation-completion branch above. It does not get a second release from toStartAnimation, because that routine calls RunStartScript only when Game +0xA7E4 equals 1.

Once RunStartScript moves the pending event into ReserveScript:
- Script::EventCtrl runs on the next eligible GameScene update;
- if the Script event remains active, isRun is true and GameScene returns before calling process-1 updatePreEvent;
- only after the Script event/queue drains can process 1 run updatePreEvent.

updatePreEvent calls EventText::update() and waits for Game byte +0xBE0 to indicate completion. For Story selector 0 it then calls toStartAnimation. That method opens/plays the start YAS animation and sets process 8; it does not call RunStartScript again for selector 0. The later process-8 updateStartAnimation waits for the YAS animation to finish, then sets process 9 and starts BGM selector 3.

Addresses:
- ARMv7 updatePreEvent entry 0x1754C; EventText::update 0x17560; branch to toStartAnimation 0x175E0.
- ARMv6 entry 0x18114; EventText::update 0x18128; branch 0x181A8.
- ARMv7 toStartAnimation entry 0x151A4; RunStartScript gate/call 0x151B0–0x151C4; set process 8 at 0x15210.
- ARMv6 entry 0x15C7C; RunStartScript gate/call 0x15C88–0x15C9C; set process 8 at 0x15CE8.
- ARMv7 updateStartAnimation entry 0x17038; on YAS completion it sets process 9 at 0x1706C.
- ARMv6 updateStartAnimation entry 0x17BD8; on YAS completion it sets process 9 at 0x17C0C.

The type-1 Story payloads in map.dat sections 1–5 are materially different from the immediate type-0 setup script: each has dialogue/message commands (opcode 0 and/or 1), wait commands and effect/branch commands. Their exact raw command strings remain in the DAT; their message IDs and localized text resolution remain the responsibility of EventText/Event::Map consumers documented in MAP_EVENT_NOTES.md. Do not substitute StoryTxt00/StoryTxt01 text for Introduction.strings or label raw message IDs without their map-specific lookup.

## 7. What this establishes and what remains separate

Confirmed statically in both executable slices:
- Result reload synchronously initializes the next map's Script event list before process 0.
- The immediate type-0 Story script reaches its own native wait/end path and blocks IntroductionText::update while Script::isRun is true.
- The type-0 corpus has no messageScript/generalMessageScript commands.
- Process 0 draws IntroductionText; the common tail separately draws Script overlays and a dialog selected by Game +0xA87C.
- After IntroductionText ends, Story selector 0 goes process 2 → process 4 → process 3.
- updateStageAnimation completion sets process 1 and calls RunStartScript to release the pending type-1 event.
- process 1's EventText::update waits behind the active Script controller; after the event queue drains, selector 0 proceeds to toStartAnimation/process 8 and then process 9.

Not established:
- A live Result-to-next-stage UI capture.
- A guaranteed elapsed wall-clock duration for the 30 wait passes or the 38 process-2 update passes.
- Player-facing labels for type-0/type-1 numeric event fields that remain undocumented.
- Behavior past map.dat sections 6–9 with the supplied executable/data because the native mode-3/control-7-or-11 prefix loop remains non-advancing.

Do not “fix” the mode-3 loader in this Story-sequence note, and do not collapse type-0 immediate reservation and type-1 deferred reservation into one load-time execution rule.


## 8. IntroductionText::loadText — verified localized-string call

The lookup is performed by `IntroductionText::loadText(int)` itself, not by the StoryTxt or HeadSelecting dialogue path. The call sequence is present in both executable slices.

### Confirmed argument construction

| Operation | ARMv7 | ARMv6 | Result |
|---|---:|---:|---|
| `NSString stringWithFormat:` | 0x7D538 | 0x7EDC0 | Builds a string using format `%d` and the integer parameter saved at `sp+0x08` |
| `NSBundle mainBundle` | 0x7D550 | 0x7EDD8 | Obtains the main application bundle |
| `localizedStringForKey:value:table:` | 0x7D574 | 0x7EDFC | Looks up the formatted key in the `Introduction` table |

The format literal is a constant NSString/CFString:
- ARMv7 CFString object 0x101F9C → cstring 0x0F76E8, length 2: `%d`.
- ARMv6 CFString object 0x103F9C → cstring 0x0F96E8, length 2: `%d`.

Therefore the key argument is the decimal representation of the unchanged integer passed to `loadText(int)`. This agrees with `IntroductionText::show(int)`, which forwards its stage/index argument unchanged.

The third Objective-C argument (`table:`) is the literal `Introduction`:
- ARMv7: stack argument points to CFString object 0x10249C → cstring 0x0F81C8, length 12.
- ARMv6: stack argument points to CFString object 0x10449C → cstring 0x0FA1C8, length 12.

This directly confirms that the active table is `Introduction`, not `HeadSelecting`.

### Correction: the `value:` fallback is not the previously reported single space

The register argument at the localized lookup call is a separate literal from the table argument. The `value:` register is prepared from the CFString object:
- ARMv7: 0x1028FC → cstring 0x0F8864, length 11: `kEntryState`.
- ARMv6: 0x1048FC → cstring 0x0FA864, length 11: `kEntryState`.

The call ABI places the formatted key in the first explicit argument register, this `kEntryState` CFString in the second (`value:`) argument register, and the `Introduction` CFString at the stack argument slot (`table:`). Thus the earlier statement that the fallback value is a single space is withdrawn; the binary constants point to `kEntryState` in both slices. Do not silently substitute a space in a compatibility implementation.

### Evidence classification

**Confirmed:** decimal `%d` key formatting; main-bundle lookup; table literal `Introduction`; `value:` literal `kEntryState`; matching ARMv6/ARMv7 string contents and call ordering.

**Open:** the remaining NSString processing after the localized lookup, including the precise line-splitting delimiter, per-line size calculation, font/texture creation, array ownership, and error/bounds handling. That is the next analysis target; it is not inferred from the selector or from the localized strings file alone.


### Confirmed line extraction after localization

After `localizedStringForKey:value:table:` returns the localized NSString, `loadText` builds a temporary `std::vector<NSString*>` by walking the NSString's native line ranges. The split is performed by Foundation's line-range API, not by a hand-coded newline scan and not by `componentsSeparatedByString:`.

| Operation | ARMv7 | ARMv6 | Confirmed behavior |
|---|---:|---:|---|
| `lineRangeForRange:` (one call site, reused by the loop) | 0x7D5F8 | 0x7EE80 | Returns the complete line range at the current cursor |
| `substringWithRange:` | 0x7D624 | 0x7EEAC | Extracts the line substring from the localized NSString |
| `copy` | 0x7D628 | 0x7EEB4 | Takes an owned copy of that substring |
| `autorelease` | 0x7D630 | 0x7EEBC | Returns the copied line to autorelease ownership before vector insertion |
| `std::vector<NSString*>::push_back` | 0x7D644 | 0x7EECC | Stores the line pointer in the temporary line vector |
| `length` on source string | 0x7D660 | 0x7EEE8 | Supplies total localized-string length for loop termination |

At the beginning of each iteration, the native call passes an `NSRange` whose location is the current byte-independent NSString character index and whose length is zero. On the first iteration the cursor is zero. `lineRangeForRange:` returns the range containing that zero-length position; `substringWithRange:` extracts that entire line range. The loop then sets the cursor to `range.location + range.length` and compares it with the original NSString's `length`. It repeats while the cursor is strictly less than that length. The returned line range itself determines the advance, so line terminator handling is delegated to Foundation; do not replace it with a guessed one-character delimiter or strip line endings unless the downstream texture path proves that.

The selector pointer addresses and instruction sequences agree in both slices. The ARMv7 line-range/substr/vector loop is 0x7D5CC–0x7D66C; the ARMv6 counterpart is 0x7EE54–0x7EEF4. The temporary vector's destructor is called on normal exit and on the exception unwind path (ARMv7 normal 0x7D800; ARMv6 normal 0x7F084), so the local vector owns its own storage while the NSString objects follow Objective-C copy/autorelease lifetime rules.

**Confirmed:** line extraction is based on `lineRangeForRange:` + `substringWithRange:`, stored as autoreleased copied NSString pointers in a temporary vector, with cursor advance by each returned NSRange length.

**Open:** downstream per-line layout/font parameters, texture creation and storage in the IntroductionText object, final rendering and resource lifetime of the resulting shared textures.

### Confirmed texture-vector replacement order

After the temporary NSString line vector has been built, loadText destroys the existing `boost::shared_ptr<ipl::Texture>` elements in the member vector at `IntroductionText +0x04` before sizing the vector for the new line count.

| Native operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Load old vector begin/end and call `std::_Destroy(begin,end)` over existing shared_ptr range | 0x7D67C–0x7D690 | 0x7EF04–0x7EF18 |
| Reset vector end pointer to its begin pointer (`this +0x08 = begin`) | 0x7D6B8–0x7D6C0 | 0x7EF40–0x7EF48 |
| Read temporary line-vector size and resize member texture vector | 0x7D6C4–0x7D6F0 | 0x7EF4C–0x7EF78 |
| Begin per-line texture creation/assignment loop | 0x7D724 | 0x7EFAC |

The old element range is destroyed before resize and before the first per-line `createTextPtr` call (ARMv7 0x7D768; ARMv6 0x7EFF0). This is a replacement sequence, not an in-place overwrite of live shared_ptrs. `std::_Destroy` releases each shared ownership; whether a particular Texture object is physically deleted at that moment depends on whether another shared owner exists.

**Confirmed:** identical destruction → logical-size reset → resize order in ARMv7 and ARMv6.

**Open:** whether resize reuses existing vector capacity or allocates a new buffer depends on runtime vector capacity; constructor/capacity state and allocator branch are not yet established here. Texture destruction timing beyond shared_ptr reference release is also not asserted without a complete ownership census.

### Confirmed system-font size passed to createTextTexture

The per-line call in `IntroductionText::loadText` passes integer **16** as the first text-rendering parameter in both executable slices. This is not inferred from the literal alone: `ipl::createTextPtr` forwards that integer to `Texture::createText`, which forwards it as the first integer argument to `ipl::createTextTexture`. Inside the latter, the integer is converted to `CGFloat` and passed to the Objective-C class method `UIFont.systemFontOfSize:`.

| Step | ARMv7 | ARMv6 |
|---|---:|---:|
| loadText immediate before `createTextPtr`: set first int to 16 | `mov r2,#16` at 0x7D764 | `mov r2,#16` at 0x7EFEC |
| Per-line `createTextPtr` call | 0x7D768 | 0x7EFF0 |
| `Texture::createText` wrapper | 0x58C30; forwards first int in r1 | 0x5A1BC; forwards first int in r1 |
| `createTextTexture` implementation | 0xB8FC | 0xC224 |
| Convert saved first int (`[sp+0x20]`) to CGFloat and prepare `systemFontOfSize:` argument | 0xBA18–0xBA24 | corresponding VFP sequence 0xC340–0xC350 |
| `UIFont.systemFontOfSize:` Objective-C message send | 0xBA34 | 0xC35C |

The selector is independently identified in `__DATA,__objc_selrefs`: ARMv7 slot 0x001005BC and ARMv6 slot 0x001025BC both resolve to `systemFontOfSize:`. In ARMv7, the instruction sequence loads the saved integer at `[sp+0x20]`, applies `vcvt.f32.s32`, puts that CGFloat in the message argument register and sends the selector. ARMv6 uses the matching selector and conversion/call sequence. Thus each extracted Introduction line is rendered using the system font at **16 points**.

**Confirmed:** the numeric 16 is the `UIFont.systemFontOfSize:` size argument in both slices; UIKit's CGFloat font-size unit is points.

**Open:** this does not establish glyph weight, family beyond UIKit's system font, line spacing, or the meaning of the second integer parameter. Those require tracing the remaining `createTextTexture` layout/drawing branches.


### Correction to the line-range call-site table

The prior table accidentally listed the `substringWithRange:` call as a second `lineRangeForRange:` call. That was an address-label error: the loop contains one `lineRangeForRange:` call site, which is revisited by the branch, followed by a separate `substringWithRange:` call. Correct paired addresses are ARMv7 0x7D5F8 / 0x7D624 and ARMv6 0x7EE80 / 0x7EEAC respectively.

### Confirmed per-line Texture construction and member-vector lifecycle

The temporary NSString line vector is consumed to populate the persistent texture vector at `IntroductionText +0x04`, a `std::vector<boost::shared_ptr<ipl::Texture>>`.

Before creating new textures, `loadText` destroys every existing shared_ptr in the member vector's current [begin,end) range and then resets its end pointer to begin. This releases the old textures through boost shared ownership (the Texture is disposed/deleted when its final owner is released). It then resizes the member vector to exactly the number of extracted NSString lines, value-initializing empty shared_ptr slots:
- ARMv7 destroy old entries: 0x7D690; reset end: 0x7D6C0; line-vector size: 0x7D6C8; texture-vector resize: 0x7D6F0.
- ARMv6 destroy old entries: 0x7EF18; reset end: 0x7EF48; line-vector size: 0x7EF50; texture-vector resize: 0x7EF78.

The per-line loop then:
1. loads the NSString pointer for the current line index;
2. calls `ipl::createTextPtr(line, 16, 1, rgb)`;
3. assigns the returned shared_ptr into the corresponding member-vector slot;
4. releases the temporary local shared_ptr after the assignment;
5. increments the line index and continues until it reaches the NSString line-vector size.

Call-site and store addresses:
- ARMv7: line loop 0x7D724–0x7D7D8; `createTextPtr` call 0x7D768; shared_ptr assignment 0x7D778.
- ARMv6: line loop 0x7EFAC–0x7F060; `createTextPtr` call 0x7EFF0; shared_ptr assignment 0x7F004.

The arguments are independently visible at both call sites: r1 is the current NSString line, r2 is the integer 16, r3 is the integer 1, and the first stack argument is the RGB reference. The mode value 1 is retained as a numeric selector here; its alignment/layout meaning is not assigned yet.

`ipl::createTextPtr` allocates a 72-byte `ipl::Texture`, constructs it, and calls `Texture::createText`:
- ARMv7 wrapper: entry 0x7DBBC, allocation 0x7DC1C–0x7DC30, createText call 0x7DC78.
- ARMv6 wrapper: entry 0x7F44C, allocation 0x7F4A8–0x7F4BC, createText call 0x7F508.

`Texture::createText` first calls `Texture::dispose()`, then forwards the NSString, font-size integer, mode integer, and RGB reference into `ipl::createTextTexture`:
- ARMv7: entry 0x58C30, dispose call 0x58C50, helper call 0x58C88.
- ARMv6: entry 0x5A1BC, dispose call 0x5A1DC, helper call 0x5A214.

Inside `ipl::createTextTexture`, the font-size integer is converted to float and passed to `UIFont.systemFontOfSize:`; the NSString is then measured with `sizeWithFont:`. For the IntroductionText call this is a native system font at size 16:
- ARMv7 `systemFontOfSize:` call 0xBA30; first `sizeWithFont:` stret call 0xBA44.
- ARMv6 `systemFontOfSize:` call 0xC35C; first `sizeWithFont:` stret call 0xC370.

This proves 16 is the font-size argument used to create the per-line UIFont, not the texture width or line count. Further measurement/layout calls and the interpretation of mode 1 remain under investigation. The helper subsequently computes power-of-two bitmap dimensions, allocates/fills RGBA backing storage, creates a CoreGraphics bitmap context, draws the line, creates a GL texture and uploads it; exact extent/placement rules are the next target.

**Confirmed:** member textures are destroyed/released before resize; the vector is resized to line count; every line gets a new shared Texture via createTextPtr(line,16,1,rgb); font parameter 16 reaches UIFont.systemFontOfSize:.

**Open:** mode-1 layout semantics, all measurement passes, bitmap dimension bounds/failure paths, text origin/baseline, RGBA color values, GL texture settings, and final draw/lifetime behavior.

### Confirmed bitmap dimensions, RGBA backing store and GL upload

`ipl::createTextTexture` converts measured text geometry into power-of-two bitmap dimensions. The width and height are handled independently. Each dimension is rounded upward to the first bucket in this sequence:

`32, 64, 128, 256, 512, 1024`

For each axis the branch thresholds are 31, 63, 127 and 255; values above 255 select 512 while the raw size is at most 512, otherwise 1024. The selected size is therefore a power-of-two allocation bucket, not the measured logical text extent. There is no separate error return or graceful “unsupported size” branch visible in these bucket comparisons; dimensions over 512 land in the 1024 bucket.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Width bucket selection | 0xBB08–0xBB60 | 0xC434–0xC48C |
| Height bucket selection | 0xBB78–0xBBC0 | 0xC49C–0xC4EC |
| Pixel buffer allocation | 0xBBF8 | 0xC528 |
| Zero-fill | 0xBC10 | 0xC53C |
| Device RGB color space | 0xBC1C | 0xC548 |
| Bitmap context creation | 0xBC44 | 0xC570 |
| Context push/save | 0xBC58/0xBC60 | 0xC584/0xC58C |

The pixel buffer is a `std::vector<uint8_t>` whose length is widthBucket × heightBucket × 4. The vector is filled with zero before drawing. The `CGBitmapContextCreate` call receives the allocated byte-vector data pointer, the two selected power-of-two dimensions, 8 bits per component, a row stride of four bytes per pixel, the DeviceRGB color space, and bitmap-info value 1. The temporary color-space object is released after context creation; the context is later restored, popped from the UIKit graphics stack and released.

After text drawing completes, the helper creates one OpenGL texture and uploads the complete RGBA byte vector:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Restore graphics state | 0xBF9C | 0xC8C4 |
| Pop UIGraphics context | 0xBFA0 | 0xC8CC |
| Release CGContext | 0xBFA8 | 0xC8D4 |
| glGenTextures(1, &id) | 0xBFB4 | 0xC8E0 |
| glBindTexture(GL_TEXTURE_2D, id) | 0xBFC0 | 0xC8EC |
| glTexImage2D upload | 0xBFF0 | 0xC91C |
| Write logical width/height to output references | 0xC060/0xC078 | 0xC998/0xC9B0 |

The upload uses target `GL_TEXTURE_2D` (0x0DE1), internal format `GL_RGBA` (0x1908), external format `GL_RGBA`, and type `GL_UNSIGNED_BYTE` (0x1401), with level 0 and border 0. The width/height supplied to GL are the power-of-two allocation dimensions. Separately, the helper writes the pre-bucket logical width and height through its output references; `Texture::createText` stores both logical and allocated dimensions in the resulting Texture object. The temporary byte vector is destroyed after the upload, so the GL texture no longer depends on the local vector's lifetime.

**Confirmed:** independent power-of-two dimension buckets; four-byte-per-pixel zero-initialized backing store; DeviceRGB/8-bit bitmap context; RGBA/unsigned-byte GL upload; logical dimensions separately returned from allocation dimensions. Both ARM slices use the same structure and thresholds.

**Open:** exact NSString measurement variants/line wrapping; the numeric layout mode 1 and its alternate mode 2; per-line draw origins/baselines and RGB conversion; texture filtering/wrap parameters and any GL error fallback; final IntroductionText draw sizing/position and texture release at object teardown.

### Confirmed numeric layout selector — mode 1 centers, mode 2 right-aligns

`IntroductionText::loadText` passes the third `createTextPtr` argument as **1** (ARMv7 `r3=1` at 0x7D750–0x7D768; ARMv6 `r3=1` at 0x7EFD8–0x7EFF0). The value is forwarded by `Texture::createText` into `createTextTexture` and saved in its stack argument at `[sp+0x194]`. The number 4 visible in the caller is only the intermediate value from which it calculates 1 (`4 - 3`); it is not the passed mode.

`createTextTexture` chooses the horizontal text origin using this selector:

| Mode value | Confirmed calculation | Resulting horizontal placement |
|---:|---|---|
| 1 | `abs(allocatedWidth - measuredTextWidth) / 2` | Centered within the allocated bitmap width |
| 2 | `allocatedWidth - measuredTextWidth` | Right-aligned to the allocated bitmap width |
| Other values | Initialized zero offset | Left origin (no alignment offset) |

ARMv7 evidence:
- Reads mode `[sp+0x194]` at 0xBD80, compares against 1 at 0xBD88, and branches to the alternate mode dispatch at 0xBDE4 if it is not 1.
- Mode-1 branch measures the string with the selected font and gets the width at 0xBDB4–0xBDC0. It subtracts this from allocated width `[sp+0xA0]` at 0xBDC4–0xBDCC, takes the absolute value at 0xBDD0–0xBDD4, divides by two at 0xBDD8–0xBDDC, then branches to the common offset store at 0xBE40.
- The alternate dispatch compares mode with 2 at 0xBDE8. If it is not 2, the preinitialized zero from 0xBD30 is selected at 0xBDEC–0xBDF0. Mode 2 measures the string and computes allocated width minus measured width at 0xBE30–0xBE38.
- The selected x offset is stored at `[sp+0xB0]` at 0xBE40. The draw-loop setup loads it at 0xBE5C, adds one at 0xBE68, converts it to CGFloat at 0xBE70–0xBE78, and stores the x coordinate at `[sp+0x84]` at 0xBE88. The following Objective-C drawing sequence consumes the prepared point.

ARMv6 confirms the same three branches and formulas:
- Reads mode `[sp+0x194]` at 0xC6AC and compares with 1 at 0xC6B4; the non-1 branch reaches the alternate dispatch at 0xC710.
- Mode 1 gets measured width and allocated width at 0xC6E0–0xC6E8, computes their difference at 0xC6F8, takes its absolute value at 0xC6FC–0xC700, and halves it at 0xC704–0xC708.
- Mode 2 is selected by the comparison at 0xC714; it computes allocated width minus measured width at 0xC754–0xC764. Other modes load the zero offset initialized by the earlier prologue.
- The selected x offset is stored at `[sp+0xB0]` at 0xC76C; the draw-loop loads and adds one at 0xC788–0xC794 and prepares the corresponding CGFloat point at 0xC798–0xC7B8 before the NSString drawing call.

The selector string `drawAtPoint:withFont:` is present in `__DATA,__objc_selrefs` at ARMv7 slot 0x001005A8 and ARMv6 slot 0x001025A8. The mode-derived offset is therefore a real text placement input, not a bucket-size choice. For the actual Introduction caller, mode 1 means horizontal centering. Preserve the integer arithmetic (absolute difference and half) and the later +1 point adjustment rather than replacing it with a rounded general-purpose alignment helper.

**Confirmed:** mode 1 is horizontal center; mode 2 is right alignment; other modes use zero horizontal offset. The caller passes mode 1. ARMv6 and ARMv7 branch structure/formulas agree.

**Open:** RGB source and conversion/alpha, vertical baseline semantics, line-wrap/truncation behavior across long NSString lines, full ARMv6/ARMv7 floating-coordinate equivalence, texture wrap state, and final scroll/update resource lifetime.

### Confirmed RGB-to-UIKit fill-color conversion

`createTextTexture` receives the fourth `createTextPtr` argument as a reference to a three-component `ipl::Rgb` value. The renderer reads three consecutive 32-bit components at offsets +0, +4 and +8. It converts each signed integer to `float`, divides each by the floating-point constant **255.0**, and supplies the results as red, green and blue. It supplies alpha **1.0** exactly (bit pattern `0x3F800000`).

| Stage | ARMv7 | ARMv6 |
|---|---:|---:|
| RGB +0/+4 loaded together | 0xBC90–0xBC98 (`ldm r1,{r2,r9}`) | 0xC5B0 (`ldm r1,{r2,r9}`) |
| RGB +8 loaded | 0xBC84 (`ldr r3,[lr,#8]`) | 0xC5B4 (`ldr r3,[lr,#8]`) |
| Divisor 255.0 literal | 0xC024 = `0x437F0000` | 0xC950 = `0x437F0000` |
| Alpha 1.0 supplied | 0xBC94–0xBCA8, `mov r0,#0x3F800000` and store at `[sp,#4]` | 0xC5C8–0xC5D8, same `mov` and store at `[sp,#4]` |
| Factory selector call | 0xBCD0 | 0xC5FC |
| Apply returned color with `set` | 0xBCE4 | 0xC610 |

ARMv7 conversion and Objective-C argument layout:
- The +8 component is converted with `vcvt.f32.s32` at 0xBC8C, divided by 255.0 at 0xBC9C, and placed in the first stack argument slot `[sp]` at 0xBCB8 (blue).
- The +0 component is converted at 0xBCB4 and divided at 0xBCC0; the resulting float is moved to r2 at 0xBCC8 (red).
- The +4 component is converted at 0xBCBC and divided at 0xBCC4; the result is moved to r3 at 0xBCCC (green).
- Alpha 1.0 is written to `[sp,#4]`, immediately after blue. This matches the four-argument `colorWithRed:green:blue:alpha:` Objective-C ABI.
- The call to `_objc_msgSend` is at 0xBCD0. The selector reference at `__DATA,__objc_selrefs` address 0x001005B4 resolves to `colorWithRed:green:blue:alpha:`. The returned object is retained in r0 and then sent selector `set` at 0xBCE4; selector ref 0x001005B0 resolves to `set`.

ARMv6 has the same source-field loads at 0xC5B0/0xC5B4, the same 255.0 literal at 0xC950 and alpha bit-pattern/store at 0xC5C8/0xC5D8. The corresponding factory and `set` message sends are 0xC5FC and 0xC610. Its Objective-C selector references resolve at 0x001025B4 (`colorWithRed:green:blue:alpha:`) and 0x001025B0 (`set`). The VFP instruction words in the ARMv6 listing are emitted as raw `.long` records by the current disassembler, but their surrounding register/stack setup, shared divisor literal, selector identities and call sequence match the ARMv7 implementation.

Calling `set` occurs after the bitmap context has been pushed and saved and before the NSString `drawAtPoint:withFont:` operation. Thus the converted `ipl::Rgb` is used as the current text drawing color for the per-line bitmap. The alpha argument is explicitly opaque; no per-line alpha parameter is read from the Rgb triplet.

**Confirmed:** RGB field order is +0 red, +4 green, +8 blue; all three signed 32-bit values are converted to float and normalized by 255.0; alpha is 1.0; `colorWithRed:green:blue:alpha:` is followed by `set`. The call pattern and selectors agree in ARMv6/ARMv7.

**Open:** the caller/source that initializes the `ipl::Rgb` object and its actual three values; any range clamp performed by UIKit after the call; and whether other IntroductionText paths reuse a different Rgb instance. The factory receiver's class-reference binding is left unnamed here rather than assuming a class name from the selector alone.
### Confirmed per-line filtering and IntroductionText draw order

`ipl::Texture::filter(int)` sets exactly two OpenGL texture parameters on the currently bound texture:

| Parameter | OpenGL enum | ARMv7 call | ARMv6 call |
|---|---:|---:|---:|
| `GL_TEXTURE_MAG_FILTER` | 0x2800 (10240) | 0x58984 | 0x59EF8 |
| `GL_TEXTURE_MIN_FILTER` | 0x2801 | 0x58994 | 0x59F08 |

The argument is passed unchanged to both calls. `IntroductionText::drawText(float)` binds each per-line Texture, then calls `filter(0x2601)` before drawing it. `0x2601` is `GL_LINEAR`. Thus these text textures receive linear minification and magnification filtering at draw time; it is not configured in `createTextTexture` itself.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `IntroductionText::drawText(float)` entry | 0x7CBEC | 0x7E454 |
| get shared_ptr / `Texture::bind()` | 0x7CC20/0x7CC28 | 0x7E48C/0x7E490 |
| `Texture::filter(GL_LINEAR)` | 0x7CC30 | 0x7E498 |
| `Texture::draw(float,float)` | 0x7CC74 | 0x7E4D8 |
| line loop and vector-size test | 0x7CC78–0x7CC84 | 0x7E4DC–0x7E4E8 |

`Texture::draw(float,float)` is a backing-store-size overload, not a logical-measurement overload: it loads allocated width from Texture +0x2C and allocated height from +0x30, then forwards x, y, width and height to `Texture::draw(float,float,float,float)`. The logical measured width and height are stored separately at +0x40 and +0x38 respectively. The underlying quad path calls `getCoord()` to build texture coordinates, sets `glTexCoordPointer` and `glVertexPointer`, and issues `glDrawElements`. It does not itself call `filter()` or change wrap parameters. The filtering call is explicitly made by the IntroductionText caller on every line draw.

`IntroductionText::drawGradationBoard()` also binds its Texture member at +0x10, calls `filter(0x2601)`, then draws the board across the full 320×480 logical area at (0,0). ARMv7: bind 0x7CBB8, filter 0x7CBC0, draw 0x7CBD8; ARMv6: bind 0x7E41C, filter 0x7E424, draw 0x7E43C. `loadGradationBoard()` loads this separate Texture lazily only while the +0x10 Texture ID is zero (ARMv7 0x7CB7C–0x7CBA0; ARMv6 0x7E3E0–0x7E400).

`IntroductionText::draw()` first rejects negative selected index at +0x58. On the active path it calls `ipl::Graphic::fillRect` for the background, then `drawText(scrollOffset)` using +0x5C, and finally `drawGradationBoard()`. The ordering is explicit:

- ARMv7: background fill 0x7CCD8 → per-line text 0x7CCE4 → gradation board tail branch 0x7CCF4.
- ARMv6: background fill 0x7E544 → per-line text 0x7E550 → gradation board tail branch 0x7E560.

For ARMv7 `drawText`, each line's backing texture is horizontally positioned using x = 240 − allocatedWidth/2, where allocatedWidth is read from Texture +0x2C. The rasterizer's mode-1 pass has already centered the individual NSString line inside that backing width using (allocatedWidth − measuredLineWidth)/2. These are two distinct centering operations: text inside the power-of-two bitmap, then the bitmap on the 480-point horizontal center. The draw y is suppliedScrollOffset + (lineIndex × 20); lineIndex starts at zero and the vertical step is exactly 20. The method increments its integer line position by 20 each iteration. The matching ARMv6 loop also increments its line-position accumulator by 20; VFP placement arithmetic should be retained separately as raw instruction evidence if a later parity test finds a discrepancy.

**Confirmed:** per-line text textures get `GL_LINEAR` min/mag filtering at draw time; `Texture::filter` does not set wrap S/T; `Texture::draw(float,float)` uses the allocated backing dimensions stored at +0x2C/+0x30; IntroductionText separately retains logical measured dimensions at +0x40/+0x38; IntroText draws background, text lines, then full-screen gradation board. Both slices have matching bind/filter/draw call ordering.

**Open:** wrap S/T state for text textures (no wrap parameter is set in `createTextTexture`, `filter`, or `Texture::draw`); exact RGB source/channel conversion and line baseline; full V6 float-coordinate parity; gradation asset identity/alpha; scroll/update behavior and drawing lifecycle.



### Confirmed touch begin/cancel field writes

`IntroductionText::touchBegin(CGPoint,CGPoint,int)` and `touchCancel()` make a small, identical set of member writes in both ARM slices. Preserve the member offsets as numeric state fields; their source-level names are not recovered.

| Action | Member write | ARMv7 | ARMv6 |
|---|---|---:|---:|
| touchBegin | `+0x60 = 0` | 0x7CAA4 | 0x7E308 |
| touchBegin | byte `+0x6C = 1` | 0x7CAA8 | 0x7E30C |
| touchCancel | `+0x70 = 5` | 0x7CAB4–0x7CAC4 | 0x7E318–0x7E324 |
| touchCancel | byte `+0x6D = 0` | 0x7CAC4–0x7CAC8 | 0x7E324–0x7E328 |
| touchCancel | byte `+0x6C = 0` | 0x7CAC8–0x7CACC | 0x7E328–0x7E32C |
| touchCancel | `+0x74 = -1` | 0x7CAC0–0x7CAD0 | 0x7E320–0x7E334 |

`+0x6C` is directly used as the “touch currently active” gate in `update()` and `touchMove()`: while nonzero, update does not advance its ordinary inertial/settling branch; `touchMove()` also checks the active state before applying the movement delta. The value 1 written by touchBegin and 0 written by touchEnd/touchCancel therefore behaves as an active-touch latch.

`touchCancel()` is not identical to `touchEnd()`: cancel explicitly sets the +0x70 settling/countdown field to 5 and disables the +0x74 double-tap timer with -1; touchEnd branches on movement distance and may start/check the double-tap window instead. Do not route cancellation through the touchEnd behavior.

**Confirmed:** identical field writes in ARMv6 and ARMv7. **Open:** the precise motion/settling meaning of +0x60/+0x64/+0x70 and the movement threshold/velocity integration are traced in the adjacent touchMove/touchEnd subsection.

### Confirmed touchEnd movement classification and double-tap window

`IntroductionText::touchEnd(CGPoint,CGPoint,int)` clears the active-touch latch and classifies the final drag using the signed float retained at +0x64. The threshold is a strict absolute-value comparison with 1.0:

- If `abs(+0x64) > 1.0`, touchEnd sets byte +0x6D=1, copies the current +0x64 float into +0x60, and then clears +0x64 to 0. This preserves the final movement delta in +0x60 for the subsequent update path.
- If `abs(+0x64) <= 1.0`, it sets +0x70=5 and byte +0x6D=0. The value exactly 1.0 is therefore classified as non-drag.
- In both branches it first writes byte +0x6C=0, ending the active-touch state.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| touchEnd entry | 0x7CD0C | 0x7E578 |
| clear active-touch +0x6C | 0x7CD3C | 0x7E5B0 |
| absolute-value compare against 1.0 | 0x7CD40–0x7CD48 | 0x7E58C–0x7E5B4 (VFP words emitted as `.long`) |
| moved: +0x6D=1, +0x60=+0x64, +0x64=0 | 0x7CD54–0x7CD64 | 0x7E5C0–0x7E5C8 plus adjacent VFP store at 0x7E5D0 |
| not moved: +0x70=5, +0x6D=0 | 0x7CD58 and 0x7CD68 | 0x7E5CC and 0x7E5D4 |

The separate double-tap window uses the integer update counter at +0x74:

1. If +0x74 is negative, touchEnd resets it to 0 and returns. If it is exactly 0, touchEnd returns without calling `doubleTapEnd`.
2. If it is positive, touchEnd calls `getDoubleTapDuration()` and compares the counter against the returned float duration.
3. If the count is greater than or equal to the duration, it returns; the double-tap condition is strict `elapsedCount < getDoubleTapDuration()`.
4. If the count is still below the duration, it sets +0x74=-1 and tail-calls `doubleTapEnd(CGPoint)`.

ARMv7 addresses: +0x74 negative reset/zero exits 0x7CD6C–0x7CD7C; duration call 0x7CD80; conversion/compare 0x7CD84–0x7CD98; timer disable and branch 0x7CD9C–0x7CDBC. ARMv6: reset/zero exits 0x7E5D8–0x7E5E8; duration call 0x7E5EC; VFP compare through 0x7E604; timer disable and branch 0x7E608–0x7E628.

`doubleTapEnd()` remains gated by the previously persisted `SaveData::Skip.boolFlags[IntroductionText.indexAtPlus0x58]` bit. Thus a quick second tap is not by itself sufficient to skip the Introduction: the current stage/index must already have been marked skippable by a previous natural completion.

**Confirmed:** drag threshold is strict >1.0; final drag delta is transferred +0x64→+0x60; non-drag sets +0x70=5 and +0x6D=0; double tap accepts only a positive elapsed counter strictly below the measured duration, then disables +0x74 with -1 before calling doubleTapEnd. ARMv6/ARMv7 behavior agrees.

**Open:** touchMove's full movement-delta and edge-bound behavior, +0x60 inertia integration/decay, +0x70 settling countdown and +0x78 end-bound latch; the actual semantic names of these fields remain numeric.
### Confirmed IntroductionText scroll completion and skip persistence

`IntroductionText::isEnd()` is intentionally minimal: it returns the unsigned byte at `this +0x7A` and performs no additional comparison. `IntroductionText::update()` owns the natural-scroll completion test and advances that byte after a separate one-update latch.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `IntroductionText::update()` entry | 0x7CDD0 | 0x7E640 |
| test completion latch byte +0x79 | 0x7CE1C–0x7CE24 | 0x7E68C–0x7E694 |
| set +0x7A=1 after latch | 0x7CE28–0x7CE30 | 0x7E698–0x7E6A0 |
| call `saveSkipData()` | 0x7CE34 | 0x7E6A4 |
| call `Manager::changeMultiTapEnable(true)` | 0x7CE38–0x7CE40 | 0x7E6A8–0x7E6B0 |
| `isEnd()` getter | 0x7CAD4 | 0x7E338 |
| `saveSkipData()` entry | 0x7CAF8 | 0x7E35C |

Before the latch path, update checks whether the per-line texture vector at +0x04 is empty. For a nonempty vector of N lines, it calculates `-21 × (N + 1)` using integer multiply/shift/add operations, converts that bound to float, and compares it with the current vertical offset at +0x5C. If the current offset is **strictly less** than the calculated bound, it sets byte +0x79 to 1 and exits the current update call:

- ARMv7: vector-size query 0x7CE5C–0x7CE60; `(N+1)*21` construction 0x7CE68–0x7CE7C; offset load 0x7CE64; float comparison 0x7CE84–0x7CE8C; latch store `+0x79=1` at 0x7CE94.
- ARMv6: vector-size query 0x7E6CC–0x7E6D0; matching integer construction 0x7E6D8–0x7E6EC; float compare 0x7E6F0–0x7E6FC; latch store at 0x7E704.

The next `update()` invocation observes +0x79 != 0, sets +0x7A=1, calls `saveSkipData()` and enables Manager multi-tap. This is a two-step completion path: crossing the scroll boundary sets the latch; the following update commits `isEnd` and skip persistence. The tested threshold is strict `<`, not `<=`. The factor 21 is the native computed line-count spacing bound; this note does not rename it to a font line-height or claim that each update equals a rendered frame.

`saveSkipData()` uses the stage/index field at IntroductionText +0x58 to access the corresponding entry in `SaveData::Skip`'s 40-element boolean array. If the entry is already true it returns without writing; otherwise it sets that entry to true and calls `SaveData::Skip::save()`:

- ARMv7: singleton at 0x7CB04; index load +0x58 at 0x7CB08; array access 0x7CB10; already-set early return 0x7CB18–0x7CB1C; set true at 0x7CB2C–0x7CB30; save call 0x7CB38.
- ARMv6: singleton 0x7E368; index load 0x7E36C; array access 0x7E374; already-set early return 0x7E378–0x7E380; set true 0x7E38C–0x7E394; save call 0x7E39C.

`doubleTapEnd(CGPoint)` is a separate early-completion path: it also looks up `SaveData::Skip.boolFlags[IntroductionText.indexAtPlus0x58]`, but returns without setting +0x7A if that saved skip entry is false. When it is already true, it sets +0x7A=1 and calls `Manager::changeMultiTapEnable(true)` without calling `saveSkipData()` again (ARMv7 0x7CB40–0x7CB74; ARMv6 0x7E3A4–0x7E3D8). Thus natural completion persists the current stage's skip entry; the double-tap path is gated by a previously persisted entry.

**Confirmed:** `isEnd()` reads only +0x7A; natural scroll completion tests `+0x5C < -21×(N+1)`, latches +0x79, then commits +0x7A and the SaveData::Skip.boolFlags[index = IntroductionText +0x58] bit on the next update. This and the separate saved-skip-gated doubleTapEnd path match in ARMv6 and ARMv7.

**Open:** how +0x5C is animated each update, what touch gestures set/cancel its motion, the exact meaning of bytes +0x6C/+0x6D/+0x78 and integer +0x70, and object teardown of the gradation/per-line textures.true
### Confirmed IntroductionText update step, boundary latch and settling transition

The remaining `IntroductionText::update()` body integrates the numeric fields +0x60, +0x6D, +0x70 and +0x78 after the active-touch gate. Keep the following names descriptive only: `offset` means +0x5C, `step` means +0x60, and `settleCount` means +0x70. These are not asserted source-level member names.

#### Main per-update offset and +0x78 boundary latch

When byte +0x6C is nonzero, update exits before changing the scroll offset or the step integrator. When +0x6C is zero, it:

1. Selects edge (E = 320) when byte +0x78 is zero, otherwise (E = 290) (literal 0x122).
2. Computes the candidate offset `candidate = oldOffset - step`.
3. The code compares `candidate` against E, but then immediately performs a second VFP compare using the old step (+0x60) against zero; that second compare overwrites the first compare's condition flags before the conditional store. Byte +0x78 is therefore set to 1 when the old step is strictly negative, irrespective of whether the candidate crossed E. This is a direction/sign latch, not a candidate-offset crossing test.
4. If the old step is negative, it re-reads +0x78 and the corresponding edge. Since the latch has just been set, the selected edge becomes 290. If `candidate > selectedEdge`, it clamps the offset to that edge and clears +0x60 to zero. Equality does not clamp. A nonnegative step skips this latch-set and upper-edge clamp path.
5. The resulting offset is stored at +0x5C.

The latch transition is therefore one-way in the observed update path: construction starts +0x78 at zero; update writes one on a strictly negative +0x60 step. It is not set by comparing candidate offset with 320/290. touchBegin, touchEnd and touchCancel do not clear it. The complete direct-reference inventory below confirms no other IntroductionText method writes +0x78 in the retained two slices.

#### +0x6D step-adjustment branch

After the candidate offset and edge handling:

- If byte +0x6D is zero, update skips the step-adjustment branch and proceeds to the +0x70 countdown.
- If +0x6D is nonzero, it compares the current +0x60 step with float 1.0.
  - For `step < 1.0`, it computes `newStep = step + candidateOffset`. If newStep remains strictly below 1.0, it stores the new step and continues to the countdown. If newStep is greater than or equal to 1.0, it takes the reset branch.
  - For `step > 1.0`, it computes `newStep = step - candidateOffset`. If newStep remains strictly above 1.0, it stores the new step and continues to the countdown. If newStep is less than or equal to 1.0, it takes the reset branch.
  - For `step == 1.0`, neither adjustment branch runs; it proceeds directly to the countdown.
- The reset branch writes +0x6D=0, +0x60=0 and +0x70=4, then exits this update call without decrementing the newly stored count.

These two adjustment formulas are asymmetric around 1.0 and use the newly computed +0x5C offset, not the raw finger delta +0x64. Preserve the float operation order and the strict/inclusive comparisons exactly; do not replace them with a generic friction or velocity-decay formula.

#### +0x70 countdown and the one-unit automatic step

When execution reaches the countdown block, it reads signed integer +0x70:
- If the count is zero or negative, it performs no decrement.
- If positive, it subtracts one and stores the result.
- When the post-decrement value becomes exactly zero, it writes float 1.0 (`0x3F800000`) into +0x60.

A count that was newly set to 4 by the +0x6D reset branch is not decremented on that same call, because the reset branch returns to the method exit. Subsequent inactive-touch updates count 4→3→2→1→0; on the 1→0 update +0x60 becomes 1.0. With +0x6D now zero, later updates use that step directly in `newOffset = oldOffset - step`. The update-pass counter is not assigned a wall-clock duration.

#### Exact ARM addresses

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| update entry | 0x7CDD0 | 0x7E640 |
| completion latch +0x79 branch / natural end bound | 0x7CE1C–0x7CE98 | 0x7E68C–0x7E708 |
| active-touch (+0x6C) skip | 0x7CE9C–0x7CEA4 | 0x7E70C–0x7E714 |
| choose 320/290 and calculate candidate +0x5C | 0x7CEA8–0x7CED0 | 0x7E718–0x7E740 |
| candidate-below-edge sets +0x78=1 | 0x7CED4–0x7CEE4 | 0x7E744–0x7E758 |
| negative-step edge recheck/clamp | 0x7CEF0–0x7CF28 | 0x7E760–0x7E79C |
| +0x6D nonzero step adjustment | 0x7CF2C–0x7CF84 | 0x7E79C–0x7E7F4 |
| +0x6D reset: +0x6D=0, +0x60=0, +0x70=4 | 0x7CF84–0x7CFA4 | 0x7E7F4–0x7E814 |
| +0x70 countdown and step=1.0 on zero | 0x7CFA8–0x7CFC4 | 0x7E818–0x7E834 |
| update return | 0x7CFD4 | 0x7E844 |

ARMv6 branch/control instructions and state stores agree with ARMv7. Several VFP operations in its listing are emitted as raw `.long` words; their byte intervals are retained above. The ARMv7 slice supplies the decoded float operations and exact arithmetic, while ARMv6 provides the corresponding instruction positions, comparison-flag branches and stores.

#### Confirmed / Open

**Confirmed:** active-touch skips the integrator; +0x5C is updated by subtracting +0x60; a strictly negative +0x60 step sets the one-way +0x78 latch, after which the selected edge is 290; negative steps alone receive the post-update edge clamp; +0x6D adjusts +0x60 asymmetrically around 1.0 and resets to +0x70=4; +0x70 decrements once per eligible update and sets +0x60=1.0 when it reaches zero. The candidate-vs-edge comparison flags are overwritten by the subsequent step-vs-zero comparison before the +0x78 conditional store. The same branch structure is present in ARMv6 and ARMv7.

**Open:** the source-level intent/name of +0x60/+0x6D/+0x70/+0x78; whether every touch-input caller supplies the nonempty pair vector assumed by touchMove; complete constructor/destructor ownership of the per-line vector and gradation texture; gradation asset identity/alpha and wrap S/T state. Preserve offsets and equations as recovered rather than substituting intuitive gesture terminology.


### Confirmed IntroductionText constructor/destructor ownership and GL texture release

The retained ARMv7/ARMv6 constructors show the member layout and initial values. Both slices agree:

| Member / subobject | Constructor action | ARMv7 | ARMv6 |
|---|---|---:|---:|
| Scene::Base base | Calls Base::Base() before derived members | 0x7D2AC | 0x7EB34 |
| Object vptr | Replaces the base vptr with IntroductionText vtable | 0x7D2D8 | 0x7EB5C |
| Per-line vector at +0x04 | Initializes begin/end/capacity pointers to empty/null state | 0x7D2C4–0x7D2D0 | 0x7EB50–0x7EB58 |
| Embedded Texture at +0x10 | Calls ipl::Texture::Texture() | 0x7D2E0 | 0x7EB68 |
| selected index +0x58 | Stores -1 | 0x7D334 | 0x7EBBC |
| double-tap counter +0x74 | Stores -1 | 0x7D344 | 0x7EBCC |
| scroll offset +0x5C | Stores float 320.0 (0x43A00000) | literal load/store 0x7D32C/0x7D34C | literal/store 0x7EBB8/0x7EBD4 |
| step +0x60 | Stores float 1.0 (0x3F800000) | 0x7D350 | 0x7EBD8 |
| touch delta +0x64 | Stores 0 | 0x7D354 | 0x7EBDC |
| integer counter +0x68 | Stores 0 | 0x7D358 | 0x7EBE0 |
| bytes +0x6D/+0x78/+0x7A/+0x6C/+0x79 | All initialized to 0 | 0x7D35C–0x7D374 | 0x7EBE4–0x7EBF8 |
| settle count +0x70 | Stores 0 | 0x7D360 | 0x7EBE8 |

The per-line vector is an ordinary std::vector<boost::shared_ptr<ipl::Texture>> occupying the member region beginning at +0x04. Its default constructor state is empty; it is populated later by loadText after destroying/resetting any previous elements. The object at +0x10 is a separate embedded ipl::Texture used by the full-screen gradation-board draw path; it is not one of the per-line shared_ptr elements.

#### Normal destruction order

The non-deleting destructor D2 is ARMv7 0x7D138 / ARMv6 0x7E9C0. On its normal path, both slices execute:

1. Call the embedded ipl::Texture::~Texture() for object +0x10 (ARMv7 0x7D1A4; ARMv6 0x7EA2C).
2. Call std::vector<boost::shared_ptr<ipl::Texture>>::~vector() for object +0x04 (ARMv7 0x7D1E8; ARMv6 0x7EA70).
3. Call Scene::Base::~Base() (ARMv7 0x7D21C; ARMv6 0x7EAA4).
4. Unregister the SjLj unwind context and return (ARMv7 0x7D224–0x7D238; ARMv6 0x7EAAC–0x7EAC0).

D1 is a thunk to D2: ARMv7 0x7D250 → 0x7D138; ARMv6 0x7EAD8 → 0x7E9C0.

The deleting destructor D0 follows the same embedded Texture → vector → Base destruction sequence and then calls scalar operator delete on the IntroductionText allocation:
- ARMv7 D0 entry 0x7D3A4; delete call 0x7D490.
- ARMv6 D0 entry 0x7EC2C; delete call 0x7ED18.

#### Exception/unwind paths

Both D2 implementations register a SjLj unwind context before member destruction. Their landing paths inspect the saved cleanup-state integer, may destroy the vector member, call the Base destructor and resume the active exception through __Unwind_SjLj_Resume:
- ARMv7 register 0x7D180; cleanup dispatch 0x7D1AC–0x7D20C; unregister on normal completion 0x7D224.
- ARMv6 register 0x7EA08; cleanup dispatch 0x7EA34–0x7EA94; unregister on normal completion 0x7EAAC.

The numeric cleanup-state branches are retained exactly in the disassembly. Do not simplify the exceptional path into an unconditional second vector destruction; the landing pad's state comparison controls which cleanup action is taken.

#### Texture destructor and actual GL-name disposal

ipl::Texture::~Texture() is a thunk to Texture::dispose() in both slices:
- ARMv7 D1 0x58BD4 → dispose 0x58B84.
- ARMv6 D1 0x5A15C → dispose 0x5A10C.

The dispose routine reads the GLuint texture name at Texture +0x00:
- if it is zero, it skips the GL deletion call;
- if it is nonzero, it calls glDeleteTextures(1, &Texture[0]);
- it then stores zero back into Texture +0x00.

Call sites:
- ARMv7 conditional GL deletion 0x58B8C–0x58BA4; clear ID 0x58BA8–0x58BAC.
- ARMv6 conditional GL deletion 0x5A114–0x5A12C; clear ID 0x5A130–0x5A134.

Consequences:
- Destroying the vector releases each per-line shared_ptr. The corresponding ipl::Texture object and GL name are deleted only when that shared_ptr decrement removes the final strong owner; no additional owner is established by this destructor trace.
- The embedded gradation Texture at +0x10 is destroyed directly as a member; its GL name is deleted if nonzero and then cleared.
- This identifies the ownership/release mechanism, but does not identify the gradation image filename or prove what its alpha channel contains.

**Confirmed:** member construction, default-empty text vector, direct gradation Texture member, normal destructor order, deleting-destructor deallocation, SjLj cleanup-state branches, and Texture::dispose GL deletion behavior match ARMv6 and ARMv7.

**Open:** exact gradation-board asset identity/alpha, whether other code temporarily shares the embedded +0x10 Texture (no such owner is established here), and the remaining font baseline/wrap and texture wrap S/T settings.
### Confirmed gradation-board resource, lazy load, and sampler state

The embedded Texture at IntroductionText +0x10 is loaded by `IntroductionText::loadGradationBoard()` from the exact bundle resource name `gradationboard.png`. The filename is referenced by a CFString object, not synthesized from the stage key:

| Evidence | ARMv7 | ARMv6 |
|---|---:|---:|
| loadGradationBoard entry | 0x7CB7C | 0x7E3E0 |
| CFString object passed to Texture::load | 0x10248C | 0x10448C |
| UTF-8 cstring payload | 0x0F81B4 | 0x0FA1B4 |
| CFString byte length | 0x12 (18) | 0x12 (18) |
| NSString passed to Texture::load | call 0x7CB9C | call 0x7E400 |

The C strings at the listed payload addresses are exactly `gradationboard.png`. The CFString descriptors point to those bytes and carry length 18 in both slices.

#### Lazy-load gate and show ordering

`loadGradationBoard()` reads the GLuint at `[this + 0x10]` (the embedded Texture object's first word). If that value is nonzero, it returns immediately. Otherwise it computes `this + 0x10`, passes the CFString above to `ipl::Texture::load(NSString*)`, and returns. There is no unconditional reload on every `show()` call.

`IntroductionText::show(stageIndex)` resets the per-show scroll/touch fields, calls `loadText(stageIndex)`, and then tail-branches to `loadGradationBoard()`:
- ARMv7 show entry 0x7D864; loadText call 0x7D8C8; tail branch 0x7D8D4.
- ARMv6 show entry 0x7F0EC; loadText call 0x7F150; tail branch 0x7F15C.

Thus per-line textures are rebuilt for the selected Introduction string first; the gradation image is loaded afterwards only when the embedded texture's GL name is still zero. Its asset is not selected by the numeric stage key itself.

#### Bundle read and image-upload path

`ipl::Texture::load` first calls `Texture::dispose()` on the existing embedded texture, then calls `ipl::createTexture(NSString*, int, width&, height&)`:
- ARMv7 Texture::load entry 0x58BD8; dispose call 0x58BEC; createTexture call 0x58C00.
- ARMv6 Texture::load entry 0x5A160; dispose call 0x5A174; createTexture call 0x5A188.

`createTexture` reads the named resource using `ipl::File::readAllFileBundle(NSString*)` (ARMv7 call 0xB7E4; ARMv6 0xC10C), constructs an image from the returned bundle data, and calls `ipl::createTextureFromImage` (ARMv7 0xB844; ARMv6 0xC16C). This establishes bundle lookup by the filename above; the reduced archive supplied for this project does **not** contain the image itself.

`Texture::load` passes integer 0x2601 to `createTexture`; however, `createTextureFromImage(UIImage*,int,width&,height&)` does not read its second integer argument in the retained ARMv7 body. Do not attribute the sampler configuration to that parameter. The effective min/mag setting used by this IntroductionText draw path is applied explicitly later by `drawGradationBoard()`.

#### Upload-time wrap and draw-time min/mag filters

`ipl::createTextureFromImage` uploads the decoded UIImage through an 8-bit RGBA bitmap and `glTexImage2D`, then sets both wrap axes:

| GL parameter | Value | Meaning | ARMv7 | ARMv6 |
|---|---|---|---:|---:|
| GL_TEXTURE_WRAP_S (0x2802) | GL_CLAMP_TO_EDGE (0x812F) | Clamp horizontal texture coordinates | 0xB6D8–0xB6E0 | 0xBFE4–0xBFF0 |
| GL_TEXTURE_WRAP_T (0x2803) | GL_CLAMP_TO_EDGE (0x812F) | Clamp vertical texture coordinates | 0xB6E8–0xB6F0 | 0xBFF4–0xC000 |

The paired calls occur in the generic UIImage-to-GL texture upload helper, so the clamp result applies to textures created through that helper, including this gradation image. It is not proof that the separate text-rasterization path sets wrap S/T: `Texture::createText` uses `createTextTexture` and its own upload route, whose reviewed code contains no wrap-S/T writes.

`drawGradationBoard()` then sets the minification and magnification filters explicitly to GL_LINEAR (0x2601) and draws the embedded texture over the logical 320×480 surface at origin (0,0):
- ARMv7: entry 0x7CBA8; bind 0x7CBB8; filter(0x2601) 0x7CBC0; draw(0,0,320,480) 0x7CBD8.
- ARMv6: entry 0x7E40C; bind 0x7E41C; filter(0x2601) 0x7E424; draw(0,0,320,480) 0x7E43C.

#### Archive availability and evidence boundary

The two available reduced ZIP archives (`Hills and Rivers Remain.zip` and `Hills and Rivers Remain_2.zip`) each contain 348 members. Neither contains a member named `gradationboard.png` or a path ending with that filename. Therefore the resource name, bundle lookup path, sampler state and draw rectangle are **Confirmed**, but the PNG's pixel data, intrinsic dimensions, alpha channel, edge transparency and visual content remain **Open**. Do not fabricate an alpha/gradation model from the filename.

**Confirmed:** exact CFString/name in both slices; lazy load only when the embedded GL id is zero; load occurs after loadText on show; bundle read path; wrap S/T clamp-to-edge in createTextureFromImage; explicit GL_LINEAR at draw; 320×480 rectangle.

**Open:** the PNG is absent from both reduced archives; its actual alpha/pixels and visual gradient are unavailable. The text-texture-specific wrap S/T path is separate and still needs its own native check. No extra shared_ptr owner of IntroductionText +0x10 was identified in this bounded lookup.

### Confirmed two-pass NSString processing, dimensions, and text GL upload state

This is the per-line text raster path only: `Texture::createText` calls `ipl::createTextTexture`; it does not use `createTextureFromImage` or the UIImage/gradation loader.

#### Pass 1 — measure and count the input lines

The first pass walks NSString line ranges and measures each extracted substring. The line-range query is made again at the same call instruction on each loop iteration; it is not a second callsite:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Pass-1 `lineRangeForRange:` | 0xB9E8 (loop returns to 0xB9B4) | 0xC310 (loop returns to 0xC2DC) |
| Pass-1 `substringWithRange:` | 0xBA14 | 0xC33C |
| `UIFont.systemFontOfSize:` using input fontSize | 0xBA34 | 0xC35C |
| `NSString.sizeWithFont:` measurement | 0xBA48 | 0xC370 |
| Pass-1 loop backedge while input remains | 0xBAE8 → 0xB9B4 | 0xC414 → 0xC2DC |

For each line, the returned NSRange is used to construct a substring; that substring is measured using the UIFont returned by `systemFontOfSize:`. The CGSize components are converted to unsigned integer dimensions before the per-line aggregation. The code tracks the maximum measured line width, accumulates the line-height contribution, and counts the number of extracted lines. The independent logical width and height outputs remain distinct from the GL backing-store allocation dimensions.

The width and height allocation buckets are selected independently using the same thresholds:

| Measured dimension | Allocated bucket |
|---:|---:|
| 0–31 | 32 |
| 32–63 | 64 |
| 64–127 | 128 |
| 128–255 | 256 |
| 256–511 | 512 |
| 512 or greater | 1024 |

The boundary at exactly 512 selects 1024: the native final comparison is strict `<512`, not `<=512`. The earlier thresholds use the corresponding inclusive `<=31`, `<=63`, `<=127`, and `<=255` branches. The ARMv7 instructions are 0xBAEC–0xBBC0 for width and 0xBB60–0xBBC0 for height; ARMv6 equivalents are 0xC418–0xC48C and 0xC48C–0xC4E8. The allocated dimensions are used for the zero-filled RGBA buffer and CGContext; logical measured dimensions are returned separately to `Texture::createText`.

#### Font-scaled vertical line increment

The signed line increment remains:

`lineAdvance = fontSize + trunc0(fontSize / 4)`

ARMv7 computes it at 0xBCF4–0xBD10 and stores it in local +0x78. ARMv6 uses 0xC614–0xC63C. For the actual IntroductionText call `createTextPtr(line,16,1,rgb)`, this is 20. The second pass below increments the Y cursor by this value once per line, rather than hardcoding 20 in the rasterizer.

#### Pass 2 — repeat line slicing and draw each line

After the bitmap context is configured, the rasterizer starts a second NSString traversal. This pass has its own line-range and substring callsites:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Pass-2 `lineRangeForRange:` | 0xBD50 | 0xC67C |
| Pass-2 `substringWithRange:` | 0xBD7C | 0xC6A8 |
| Pass-2 loop backedge while input remains | 0xBF94 → 0xBD24 | 0xC8C0 → 0xC650 |
| Per-line Y cursor increment by local +0x78 | 0xBF84–0xBF90 | 0xC8A8–0xC8B8 |

The horizontal alignment mode is evaluated during this second pass. For mode 1, the helper measures the line again with a system font and uses half the allocated-width remainder; for mode 2, it uses the full remainder; other modes use zero horizontal inset. The additional mode-1 `systemFontOfSize:` / `sizeWithFont:` callsites are ARMv7 0xBD9C / 0xBDB0 and ARMv6 0xC6C8 / 0xC6DC. Mode 2 uses ARMv7 0xBE08 / 0xBE1C and ARMv6 0xC734 / 0xC748. For the Story caller's mode 1, the integer half-difference rule already documented in this note remains the applicable path.

The per-line Y cursor is advanced by the font-scaled local +0x78 after each line. UIKit's `drawAtPoint:withFont:` call receives a point derived from the integer line cursor with a +1 inset on both axes; that is the text drawing origin, not a recovered glyph baseline. The font's internal ascent/descent/baseline behavior is delegated to UIKit and is not exposed as a separate numeric baseline constant by this function.

#### GL upload — text texture has no explicit wrap writes

After the bitmap context is restored/popped/released, the text path performs:

1. `glGenTextures(1, &id)`;
2. `glBindTexture(GL_TEXTURE_2D, id)`;
3. `glTexImage2D` with level 0, internal format `GL_RGBA` (0x1908), allocated width/height buckets, border 0, format `GL_RGBA` (0x1908), type `GL_UNSIGNED_BYTE` (0x1401), and the zero-backed RGBA pixel vector.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `glGenTextures` | 0xBFB4 | 0xC8E0 |
| `glBindTexture(GL_TEXTURE_2D, id)` | 0xBFC0 | 0xC8EC |
| `glTexImage2D` | 0xBFF0 | 0xC91C |

**Negative result:** there is no `glTexParameteri` call in either the primary `createTextTexture` body or its `Texture::createText` wrapper (ARMv7 wrapper 0x58C30–0x58CE8; ARMv6 wrapper 0x5A1BC–0x5A274). The wrapper stores the generated GL name and the returned logical/allocated dimensions but does not set wrap S/T. The separate `Texture::filter()` used by `drawText` changes only MIN_FILTER and MAG_FILTER to GL_LINEAR; it has no wrap-S/T write. The observed `GL_CLAMP_TO_EDGE` calls belong to the separate UIImage/PVR loaders and must not be copied onto this text-raster path.

Accordingly, the native text creation path itself does not explicitly override the GL texture's initial wrap parameters. This is distinct from the confirmed CLAMP_TO_EDGE state of textures created through `createTextureFromImage` and `Texture::loadPvr`.

**Confirmed:** two line traversals; exact pass-1/pass-2 NSString callsites in both slices; per-line font measurement; independent width/height bucket rules including the strict 512 boundary; font-size-derived line advance; repeated line drawing; RGBA/UNSIGNED_BYTE upload; and absence of text-path wrap-parameter writes.

#### Whole-binary GL texture-parameter audit — no later S/T mutation of IntroductionText line textures

A complete textual-disassembly reference scan of the retained ARMv7 and ARMv6 executable slices finds exactly three two-call regions for the imported glTexParameteri API (six call instructions per slice). No glTexParameterf, glTexParameteriv, or additional glTexParameteri callsite is present.

| Native path | ARMv7 calls | ARMv6 calls | Parameters |
|---|---|---|---|
| ipl::createTextureFromImage (UIImage upload) | 0xB6E0, 0xB6F0 | 0xBFF0, 0xC000 | WRAP_S (0x2802)=CLAMP_TO_EDGE (0x812F); WRAP_T (0x2803)=CLAMP_TO_EDGE (0x812F) |
| ipl::Texture::filter(int) | 0x58984, 0x58994 | 0x59EF8, 0x59F08 | MAG_FILTER (0x2800)=argument; MIN_FILTER (0x2801)=argument |
| ipl::Texture::loadPvr(NSString*) | 0x58DD0, 0x58DE0 | 0x5A35C, 0x5A36C | WRAP_S (0x2802)=CLAMP_TO_EDGE (0x812F); WRAP_T (0x2803)=CLAMP_TO_EDGE (0x812F) |

ARMv7 makes the PVR parameters explicit immediates at 0x58DC8–0x58DE0. ARMv6 loads the same target/pname/value triplets from the local literal pool: words at 0x5A3F8/0x5A410/0x5A414 and 0x5A3F8/0x5A418/0x5A414 resolve to GL_TEXTURE_2D/WRAP_S/CLAMP_TO_EDGE and GL_TEXTURE_2D/WRAP_T/CLAMP_TO_EDGE respectively. The paired instruction order and values match ARMv7. The generic UIImage path has the same S/T assignments in both slices.

The IntroductionText line textures take a separate route:
- IntroductionText::loadText creates each line through Texture::createText: ARMv7 call 0x7DC78; ARMv6 call 0x7F508.
- Texture::createText entries are ARMv7 0x58C30 / ARMv6 0x5A1BC. They call createTextTexture, store the returned GL name at Texture +0, allocated power-of-two backing width/height at +0x2C/+0x30, line count at +0x34, logical measured height (float) at +0x38, and logical measured width (unsigned integer) at +0x40. There is no glTexParameteri call in either wrapper.
- IntroductionText::drawText obtains each shared_ptr from the vector at this +0x04, calls Texture::bind, then Texture::filter(GL_LINEAR) and Texture::draw(float,float): ARMv7 bind/filter/draw calls 0x7CC28/0x7CC30/0x7CC74; ARMv6 0x7E490/0x7E498/0x7E4D8. These loop over the vector and do not route the line object to Texture::load, loadPvr, or createTextureFromImage.
- Texture::filter changes MAG then MIN only; Texture::draw(float,float) forwards allocated backing width/height from +0x2C/+0x30 to the four-float draw overload. Logical measurements are separate at +0x40/+0x38. The draw implementation uses texture-coordinate/vertex arrays and glDrawElements; it has no texture-parameter call.
- PVR loader callsites are in Game map/stage resource setup, while the UIImage helper is the generic image-upload path. Neither is called with the IntroductionText per-line vector object from the audited IntroductionText flow.

**Confirmed:** all GL texture-parameter callsites in both complete slices are accounted for. The only post-creation parameter operation reached by IntroductionText per-line textures is Texture::filter(GL_LINEAR), which sets MIN/MAG; neither it nor Texture::draw changes WRAP_S/T. No later native callsite mutates S/T for the line textures through the observed IntroductionText ownership/use path.

**Open boundary:** the resulting initial/default wrap state is not assigned by this binary path. Native code leaves the text texture's S/T parameters untouched; do not claim a specific resulting wrap value without a separately established context/state initialization path. This negative result is limited to the retained ARMv6/ARMv7 executable and direct API callsites found there.


**Open:** exact UIKit font glyph baseline/ascent/descent; behavior for zero-length/pathological dimensions beyond the observed bucket arithmetic; text asset pixel output (not captured); and whether external code can mutate a created text texture's wrap state after creation. Do not equate UIImage/PVR clamp settings with the text texture.
### Confirmed CGSize truncation and the four distinct Texture dimensions

The NSString.sizeWithFont return is a CGSize (two 32-bit float components) in the stret result buffer. The rasterizer converts each component to unsigned 32-bit integer before comparing/aggregating it. ARMv7 uses VCVT.U32.F32, which truncates toward zero (not nearest-integer rounding):
- Width component: stret result word in r2, vmov s2,r2 at 0xBA54, vcvt.u32.f32 s14,s2 at 0xBA58, integer staged at [sp,#0xB8] at 0xBA68.
- Height component: stret result word in r3, vmov s0,r3 at 0xBA8C, vcvt.u32.f32 s6,s0 at 0xBA90, then transferred to r9 at 0xBAA8.
- ARMv6 has the same two-component data flow around 0xC374–0xC3F4. The VFP conversion/move/store instructions at 0xC384–0xC390 and 0xC3B4–0xC3F4 are retained as raw .long words by the disassembler; the surrounding register/stack flow matches ARMv7. Do not silently substitute round-to-nearest.

The pass-1 aggregates are independent:
- maxLineWidth starts at zero and is updated with the larger truncated width for each extracted line (ARMv7 [sp,#0xC0], comparison/update 0xBABC–0xBACC; ARMv6 same local at 0xC0, 0xC3B4–0xC3E0).
- maxLineHeight starts at zero and is updated with the larger truncated height (ARMv7 [sp,#0xD0], 0xBAB0–0xBAB8; ARMv6 [sp,#0xD0], 0xC3EC–0xC3F4).
- lineCount is initialized to 1 (ARMv7 0xB9A4; ARMv6 0xC2CC). It increments only when the end of the processed NSRange is still strictly before the NSString length (ARMv7 0xBAD4–0xBAE8; ARMv6 0xC3FC–0xC414). Thus the native loop does not represent zero lines for a non-null empty NSString: it enters one line-extraction/measurement iteration, and lineCount starts at one. Exact CGSize values for an empty substring remain UIKit-dependent.
- Logical width output = maxLineWidth (ARMv7 store through output pointer at 0xBAF8; ARMv6 0xC420).
- Logical height output = lineCount * maxLineHeight (ARMv7 multiply/store 0xBB6C–0xBB74; ARMv6 0xC498–0xC4A0). This output is not lineCount * lineAdvance; lineAdvance is separately fontSize + trunc0(fontSize/4) and controls the second-pass drawing Y cursor.
- The line count is returned through a separate integer reference (ARMv7 0xBB00–0xBB04; ARMv6 0xC428–0xC430).

The helper also returns power-of-two backing dimensions separately. These are what it uses for CGBitmapContextCreate and glTexImage2D:
- Backing width = the bucket selected from maxLineWidth and is returned through the first size reference (ARMv7 store 0xC06C; ARMv6 0xC9A4).
- Backing height = the bucket selected from lineCount * maxLineHeight and is returned through the second size reference (ARMv7 0xC078; ARMv6 0xC9B0).

Texture::createText then maps the returned values to its fields as follows (the output order is verified by its reference setup and stores):

| Texture offset | Stored value | ARMv7 | ARMv6 |
|---:|---|---:|---:|
| +0x00 | GL texture name | 0x58CCC | 0x5A258 |
| +0x2C | Allocated backing width (POT bucket) | 0x58CC4 | 0x5A250 |
| +0x30 | Allocated backing height (POT bucket) | 0x58CB8 | 0x5A24C |
| +0x34 | Line count converted to float | 0x58CDC | 0x5A268 |
| +0x38 | Logical measured height | 0x58CC8 | 0x5A264 |
| +0x40 | Logical measured width | 0x58CBC | 0x5A248 |

These fields have different consumers:
- Texture::draw(float,float) loads +0x2C/+0x30 and uses the allocated backing width/height as the quad size (ARMv7 0x58B30–0x58B3C; ARMv6 0x5A0B4–0x5A0C0).
- IntroductionText::drawText itself reads +0x2C to horizontally center the backing texture at 240 − allocatedWidth/2 (ARMv7 0x7CC60; ARMv6 corresponding load is part of the raw VFP block at 0x7E4AC–0x7E4D4). It does not use +0x40 for this placement.
- The rasterizer's horizontal mode 1 independently centers the actual line drawing inside the allocated bitmap using half of allocatedWidth − truncatedLineWidth (ARMv7 0xBDC4–0xBDDC; ARMv6 0xC6E8–0xC70C). Mode 2 uses the full remainder; other modes use zero inset.
- Consequently, the line text is centered inside its backing bucket first, and that bucket is then centered on the 480-point surface. Calling +0x2C/+0x30 logical dimensions was incorrect and is withdrawn.

For zero-valued measurements, the native bucket comparisons still select 32 for any width/height ≤31. There is no special zero-width or zero-height early return in this bucket/upload path. For a non-null empty NSString, the line counter still starts at one and the line loop makes one extraction/measurement pass; the actual empty-substring CGSize remains a UIKit result and is not hardcoded here.

**Open:** UIKit's internal glyph ascent/descent/baseline is not exposed as a numeric member by this path. The code calls drawAtPoint:withFont: with a point formed from the integer line cursor plus one point on each axis; UIKit performs glyph placement internally. No claim is made about a universal font baseline beyond this explicit call origin.


### Whole-Mach-O Objective-C selector audit — UIKit owns the glyph metrics

The complete supplied universal Mach-O was scanned as a byte stream, covering both FAT slices, for the IntroductionText font/raster method-name strings and candidate numeric UIFont metric accessors. The three selectors used by the text-raster path are each present once in each slice:

| Selector | ARMv6 absolute file offset | ARMv7 absolute file offset | Role in IntroductionText path |
|---|---:|---:|---|
| systemFontOfSize: | 0xFBE54 | 0x2E8E54 | obtains the system UIFont from requested size 16 |
| sizeWithFont: | 0xFBE46 | 0x2E8E46 | returns CGSize for each NSString line |
| drawAtPoint:withFont: | 0xF8299 | 0x2E5299 | draws the substring at the CGPoint supplied by createTextTexture |

The same whole-file scan finds no byte-string occurrence in either slice for these candidate metric selectors:

- ascender
- descender
- leading
- lineHeight
- capHeight
- xHeight
- baseline
- fontDescriptor
- pointSize

The method sequence in createTextTexture therefore remains: systemFontOfSize: → sizeWithFont: for measurement, then drawAtPoint:withFont: for rasterization. The game passes a CGPoint derived from the integer line cursor plus one point on each axis. That is a drawing origin; it is not a native query for a glyph baseline. No separate UIFont ascent/descent/leading/lineHeight/baseline getter is invoked by this path, and the whole Mach-O contains no selector string for those candidate accessors.

**Confirmed negative result:** the retained game executable delegates actual font glyph ascent/descent/baseline and its placement relative to the passed CGPoint to UIKit/CoreText. Do not invent a numeric baseline or substitute an assumed UIFont metric in the port. The game-level origin and line cursor remain exactly as described in the rasterizer sections.

**Open:** UIKit's internal metric values and glyph rasterization are not present in the game Mach-O and were not captured from an executing UIKit runtime. Absence of the selector strings in these two slices does not reveal UIKit's internal implementation.

### Introduction.strings source structure — CRLF, empty paragraphs, and whitespace-only fragments

The actual bundled `English.lproj/Introduction.strings` binary plist was read from the supplied archive/materialized audit copy. Its SHA-256 is `4075e3af1c25e5ea55a077f3ce76478880b351548b7164fd4d38a354695dc183`; size 5,915 bytes; it contains the same 17 numeric keys previously recorded (0–9, 29–34, 36).

Every value uses CRLF (`0D 0A`) line separators: no bare LF was found. Across the 17 values there are 169 CRLF separators and therefore 186 CRLF-delimited fragments. Of these fragments, 22 are empty strings and 11 contain exactly two spaces. These are stored source-string properties, not invented visual blank-line labels.

| Key | UTF-16/string chars | CRLF separators | CRLF fragments | Empty fragments | Two-space fragments |
|---:|---:|---:|---:|---:|---:|
| 0 | 303 | 10 | 11 | 2 | 0 |
| 1 | 458 | 13 | 14 | 3 | 0 |
| 2 | 522 | 14 | 15 | 2 | 0 |
| 3 | 341 | 9 | 10 | 1 | 0 |
| 4 | 482 | 15 | 16 | 2 | 1 |
| 5 | 361 | 10 | 11 | 2 | 0 |
| 6 | 231 | 8 | 9 | 2 | 0 |
| 7 | 283 | 7 | 8 | 1 | 0 |
| 8 | 524 | 18 | 19 | 4 | 0 |
| 9 | 367 | 14 | 15 | 3 | 2 |
| 29 | 382 | 9 | 10 | 0 | 0 |
| 30 | 311 | 8 | 9 | 0 | 2 |
| 31 | 229 | 10 | 11 | 0 | 3 |
| 32 | 215 | 7 | 8 | 0 | 1 |
| 33 | 262 | 7 | 8 | 0 | 0 |
| 34 | 256 | 6 | 7 | 0 | 1 |
| 36 | 136 | 4 | 5 | 0 | 1 |
| **Total** | **5,681** | **169** | **186** | **22** | **11** |

Some strings also preserve single/trailing ASCII spaces on otherwise nonempty fragments; the source data was not trimmed before analysis. Keys 4, 9, 30, 31, 32, 34 and 36 have trailing/two-space fragments in the exact positions represented in the plist. Do not normalize these spaces or remove empty fragments in a compatibility parser unless native Foundation behavior is reproduced.

### How this interacts with the native line splitter

`loadText` passes the localized NSString to `createTextPtr` once per NSRange returned by `lineRangeForRange:` and extracts each substring with `substringWithRange:`. `createTextTexture` then has its own two passes over the line NSString. For an empty substring, the rasterizer's native control flow still starts lineCount at one, attempts the first line extraction/measurement, and routes the resulting integer dimensions through the ordinary minimum 32×32 backing bucket; it has no zero-width/zero-height early return. The actual `sizeWithFont:` CGSize for an empty substring remains a Foundation/UIKit runtime value and was not measured here.

**Confirmed:** exact source encoding, CRLF count, per-key fragment counts, empty fragments and whitespace-only fragments from the plist bytes.
**Inferred:** a native `lineRangeForRange:` traversal should preserve these CRLF-delimited paragraph fragments, including empty lines; exact NSRange results are still Foundation-defined and should not be equated to a Python split without a Foundation runtime comparison.
**Open:** exact empty/whitespace CGSize and texture pixels in the original UIKit runtime, and whether a given device/font build renders two-space fragments as an entirely transparent texture after UIKit rasterization.

### Foundation lineRangeForRange semantics applied to the actual Introduction.strings values

Apple's NSString contract states that lineRangeForRange: returns the complete line range including line-termination characters; Apple's getLineStart:end:contentsEnd:forRange: discussion specifies that CRLF is preferred as the longest sequence, ahead of the individual CR or LF characters. References: https://developer.apple.com/documentation/foundation/nsstring/linerange%28for%3A%29?language=objc and https://developer.apple.com/documentation/foundation/nsstring/getlinestart%28_%3Aend%3Acontentsend%3Afor%3A?language=objc.

The supplied 17 Introduction.strings values were independently enumerated with Swift Foundation 6.2 (Linux Corelibs Foundation) using NSString.lineRange(for: NSRange(location: cursor, length: 0)), advancing cursor to range.location + range.length exactly as the game does. The result matched the raw CRLF-fragment count for every key:

| Key | Foundation ranges | Range text exactly CRLF | Range text exactly two spaces | Final cursor equals NSString.length |
|---:|---:|---:|---:|---|
| 0 | 11 | 2 | 0 | yes |
| 1 | 14 | 3 | 0 | yes |
| 2 | 15 | 2 | 0 | yes |
| 3 | 10 | 1 | 0 | yes |
| 4 | 16 | 2 | 1 | yes |
| 5 | 11 | 2 | 0 | yes |
| 6 | 9 | 2 | 0 | yes |
| 7 | 8 | 1 | 0 | yes |
| 8 | 19 | 4 | 0 | yes |
| 9 | 15 | 3 | 2 | yes |
| 29 | 10 | 0 | 0 | yes |
| 30 | 9 | 0 | 2 | yes |
| 31 | 11 | 0 | 3 | yes |
| 32 | 8 | 0 | 1 | yes |
| 33 | 8 | 0 | 0 | yes |
| 34 | 7 | 0 | 1 | yes |
| 36 | 5 | 0 | 1 | yes |
| **Total** | **186** | **22** | **11** | **17/17** |

The Corelibs probe confirms that each blank paragraph is returned as a range whose substring is the two-character terminator `\r\n`, not as a zero-length NSString. The eleven two-space-only fragments are ordinary nonempty substrings. The strings contain no lone CR, lone LF, NEL, U+2028 or U+2029 delimiters; CRLF is the only hard line terminator present.

### Exact native loop effect and empty input

The target binary's loadText loop is a do/while-style range traversal: it initializes cursor=0, calls lineRangeForRange: before comparing cursor with NSString.length, copies the substring and pushes it into the temporary line vector, then sets cursor=range.location+range.length and repeats only while cursor < length.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| First lineRangeForRange: call | 0x7D5F8 | 0x7EE80 |
| substringWithRange: call | 0x7D624 | 0x7EEAC |
| Push copied substring into temporary vector | 0x7D644 | 0x7EECC |
| Advance cursor to range end | 0x7D658–0x7D65C | 0x7EEDC–0x7EEE0 |
| Read NSString.length | 0x7D660 | 0x7EEE8 |
| Compare cursor with length / loop backedge | 0x7D668–0x7D66C | 0x7EEF0–0x7EEF4 |
| Per-line createTextPtr call | 0x7D768 | 0x7EFF0 |

For a nonempty resource value, the Foundation line ranges consume the full string and the native second loop calls createTextPtr once per extracted substring. Thus the supplied 17 Introduction values are expected to produce 186 per-line createTextPtr/Texture creation attempts on the target Foundation implementation, including 22 CRLF-only blank-paragraph substrings and 11 two-space-only substrings. This is derived from the documented Apple range contract, the binary's use of that API, and the exact resource bytes; the 186-count runtime itself was not captured on device.

For a completely empty NSString, the code still calls lineRangeForRange: once before testing cursor < length. Swift Foundation returns NSRange {0,0} for that probe; the native code then extracts/pushes the empty substring, the cursor remains zero, and 0 < 0 is false, so it stops after one line entry. This reconciles the earlier createTextTexture lineCount=1 observation: an empty source does not yield zero texture entries in loadText's do/while traversal, but the actual empty-string CGSize and resulting texture pixels remain Foundation/UIKit-dependent.

**Confirmed:** Apple API semantics include line terminators and prefer the CRLF pair; exact target call order is do/while with the first extraction before the length comparison; the actual plist contains only CRLF hard line endings; a Swift Foundation 6.2 probe yields 186 nonzero line ranges, including blank-line terminator and whitespace-only fragments.
**Inferred:** the target iOS Foundation path should produce the same 186 ranges because it uses the documented NSString method and the exact same zero-length-at-cursor iteration; this count is not presented as a live device capture.
**Open:** exact target-device NSRange output, empty/CRLF-only/space-only CGSize values and resulting rendered alpha remain unmeasured.

### Per-key IntroductionText line count and native scroll completion bounds

`IntroductionText::show(index)` resets the scroll state before calling `loadText(index)`: ARMv7 stores offset +0x5C=320 at 0x7D8A8, step +0x60=1.0 at 0x7D8B8, and clears +0x6C/+0x6D/+0x70/+0x79/+0x7A (0x7D898–0x7D8A4 and 0x7D890); ARMv6 performs the matching stores at 0x7F120–0x7F144. Thus each introduction key starts at offset 320 with one-point decreasing scroll step and no active touch/settle/latch state.

The native update path already documented above uses `N = member texture-vector size`, and completion is a strict comparison `offset < -21*(N+1)`. With the initial offset 320 and step +1.0, the number of eligible process-0 IntroductionText::update calls that move the offset to the first value below the bound is:

`M = 320 + 21*(N+1) + 1 = 342 + 21*N`.

The update that first crosses the bound sets latch +0x79=1. The following update observes the latch, sets +0x7A=1, persists the skip bit and returns; Game::updateIntroduction then sees isEnd() and advances to process 2. Therefore completion requires M+1 eligible IntroductionText update calls from the initial state, assuming no touch/settle branch changes the step and every process-0 update reaches this method.

| Introduction key | N ranges / expected line textures | End bound | Offset-movement updates M | Completion updates M+1 |
|---:|---:|---:|---:|---:|
| 0 | 11 | -252 | 573 | 574 |
| 1 | 14 | -315 | 636 | 637 |
| 2 | 15 | -336 | 657 | 658 |
| 3 | 10 | -231 | 552 | 553 |
| 4 | 16 | -357 | 678 | 679 |
| 5 | 11 | -252 | 573 | 574 |
| 6 | 9 | -210 | 531 | 532 |
| 7 | 8 | -189 | 510 | 511 |
| 8 | 19 | -420 | 741 | 742 |
| 9 | 15 | -336 | 657 | 658 |
| 29 | 10 | -231 | 552 | 553 |
| 30 | 9 | -210 | 531 | 532 |
| 31 | 11 | -252 | 573 | 574 |
| 32 | 8 | -189 | 510 | 511 |
| 33 | 8 | -189 | 510 | 511 |
| 34 | 7 | -168 | 489 | 490 |
| 36 | 5 | -126 | 447 | 448 |

The 186 ranges are the sum across all 17 resource keys; a single show(index) loads only that key's N lines, not all 186. The longest supplied introduction (key 8) has 19 ranges and a 742-update completion path under the unperturbed native step; the shortest (key 36) has 5 ranges and a 490-update path.

**Evidence:** the initial values and strict scroll bound are Confirmed in both ARM slices. Per-key N values are derived from the exact plist plus Apple's documented NSString line-range contract and the Swift Foundation 6.2 cross-check; therefore the numeric scroll table is an Inferred target-iOS result, not a measured runtime trace.

**Timing limit:** these counts are IntroductionText::update invocations during eligible process-0 updates, not seconds or guaranteed render frames. Dialog/script gates, touches and other control paths can defer or alter that update cadence.

### Nested createTextTexture line split for each IntroductionText fragment

The outer `loadText` range result is then passed as a separate NSString to `createTextPtr(line,16,1,rgb)`, and `Texture::createText` calls `createTextTexture` on that per-line NSString. A second Swift Foundation 6.2 Corelibs probe applied the same zero-length-at-cursor `lineRange(for:)` traversal independently to every one of the 186 outer substrings:

- all 186 outer substrings are nonempty (including the 22 whose complete contents are CRLF);
- all 186 inner traversals return exactly one range and consume the substring to its length;
- no extracted fragment contains a second inner line range;
- the inner Foundation range count is 186 total, with zero multi-line fragments.

Thus, under the Apple Foundation line-range contract and the tested Corelibs behavior, each of the 186 per-line Texture objects has one measured NSString line. The native createTextTexture initializes lineCount=1 and increments it only when the current inner NSRange end is still less than the per-line NSString length; for these one-range fragments it therefore remains one. Texture +0x34 is consequently expected to hold 1.0 for every supplied Introduction line Texture, and the per-texture backing height bucket is selected from one line's measured height rather than from the total number of paragraphs in the full Introduction value.

The blank paragraphs are nonempty `\r\n` substrings, not empty NSString objects. The 11 two-space-only CRLF-delimited fragments comprise five substrings containing `  \r\n` and six final fragments containing only `  `; each is still one inner line in the Corelibs probe. Exact UIKit CGSize and pixel alpha for CRLF-only or whitespace-only substrings remain Open.

**Evidence classification:** the 186 outer resource fragments and the one-range-per-fragment Corelibs result are Confirmed for the supplied resource and tested Swift Foundation 6.2 runtime. `Texture +0x34 == 1.0` for every target iOS line texture is Inferred from the documented Apple NSString contract and the native createTextTexture counter logic; no target iOS runtime capture is available.

## StorySlot save timing cross-reference

The Story result flow's `createSaveData()` timing is now decoded in [GAME_MAP_ZOOM_PINCH_NOTES.md](GAME_MAP_ZOOM_PINCH_NOTES.md), section 9. `Result::show()` writes the next-stage cursor before `Game::updateResult()` increments the live cursor after the fade; StorySlot restore is therefore direct and must not subtract one. The final Story index 9 is not saved.
