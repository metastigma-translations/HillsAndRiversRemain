# Game +0xA82C — Free Map initialization and resume ordering

This note resolves the fresh Free Map source of `Game +0xA82C`, which is read by `SetFreeItem(int)` as the maximum number of residual-weight item-selection passes. It also records the distinct suspend-resume ordering. ARMv6 and ARMv7 agree on the relevant field copies and branches.

## 1. FreeModeData layout and constructor defaults

`FreeModeData` is the configuration value passed through Manager/TeamConfig into the Game scene. Its constructor writes:

| Field | Default |
|---:|---:|
| +0x00 | -1 |
| +0x04 | 0 (byte) |
| +0x08 | 0 (int32) |
| +0x0C | 1 (int32) |

The two integer arrays beginning at +0x10 and +0x30 are filled with -1.

| Constructor | ARMv7 | ARMv6 |
|---|---:|---:|
| `FreeModeData::FreeModeData()` | `0xAE478` | `0xAFEC0` |

The default +0x08 value of zero is not necessarily the value passed to a new Free Map game: StageConfig writes the selected map's initial item count into this field before the Game scene starts.

## 2. StageConfig obtains the initial item count

The relevant StageConfig members are:

- `StageConfig +0xB08`: selected map ID, set by `StageConfig::show(mapID)`;
- `StageConfig +0xB00`: initial item count;
- `StageConfig +0xB0E`: byte indicating whether the count came from the optional FixCondition override.

When StageConfig is shown, it calls `initStateCount(mapID)`, `initSpecialBase(mapID)`, and `initItemCount(mapID)`, then creates its text/texture UI.

| Function | ARMv7 | ARMv6 |
|---|---:|---:|
| `StageConfig::show(int)` | `0x94934` | `0x962D4` |
| `StageConfig::initItemCount(int)` | `0x947C4` | `0x96164` |
| `FixCondition::getDispInitItem(int)` | `0xD966C` | `0xDB3D8` |

`initItemCount(mapID)` calls `FixCondition::getDispInitItem(mapID)`. The helper returns an optional integer for only these map IDs:

| Map ID | Optional value |
|---:|---:|
| 11 | 0 |
| 18 | 4 |
| 31 | 5 |
| all other IDs | no value |

The caller accepts the override when the Boost optional is engaged. It also executes a second non-null test, but that test is against a static code address rather than a mutable game-state pointer (resolved below); in the supplied executable slices that address is nonzero. The effective runtime condition is therefore the optional-present byte. When engaged, it stores the returned value in `StageConfig +0xB00` and sets `StageConfig +0xB0E = 1`.

When the optional is empty, it stores `2` in `StageConfig +0xB00` and sets `StageConfig +0xB0E = 0`.

The name `initItemCount` is the native method name, and `createInitItemCountText()` reads +0xB00 to build the displayed text. `StageConfig::updateCount(value, 2)` also updates +0xB00 and regenerates this text. The map-specific values are therefore unconditional for an engaged optional in the supplied binary; the fallback value 2 applies when the helper returns no value.

### StageConfig's second test is a static function-address check

The second load in `StageConfig::initItemCount` does not read a StoryStageData member. Correct PC-relative arithmetic gives the same function address in both architecture slices:

| Step | ARMv7 | ARMv6 |
|---|---:|---:|
| optional-present test | `0x94828–0x94830` | `0x961C8–0x961D0` |
| first LDR (literal-pool read) | `0x94834` | `0x961D4` |
| literal-pool word address | `0x948D4` | `0x96274` |
| literal-pool value | `0x0006CDBC` | `0x0006D41C` |
| second LDR instruction | `0x94838` | `0x961D8` |
| effective load address | `0x1015FC` | `0x1035FC` |
| word stored at that address | `0x00060BAC` | `0x000622D8` |
| resolved symbol | `boost::optional_detail::optional_base<int>::is_initialized()` | same method in the ARMv6 slice |

The effective addresses are each `StoryStageData::instance()` object's base plus `0x68C`, but the word at that offset is a code pointer to `optional_base<int>::is_initialized()`; it is not a StoryStageData flag/value. Both words are nonzero in the supplied executable. The ARM code compares the loaded address with zero and does not call through it. Thus this extra test is statically true in both slices; it is not an independent runtime condition. The real conditional is the optional-present byte immediately before it. The earlier reading of this load as a pointer/field whose value varies with StoryStageData was incorrect and is superseded by this address-and-symbol resolution.

### Count display/update path

| Function | ARMv7 | ARMv6 |
|---|---:|---:|
| `StageConfig::updateCount(int,int)` | `0x932E0` | `0x94A7C` |
| `StageConfig::createInitItemCountText()` | `0x93218` | `0x949B4` |

When the second argument to `updateCount` is 2, the method stores the first argument to +0xB00 and recreates the initial-item-count text. The method itself does not clamp the value; the Game entry point later asserts that the transferred FreeModeData value is at most 5.

## 3. StageConfig → TeamConfig → FreeModeData

When character selection completes, `StageConfig::updateCharacterSelect()` calls `TeamConfig::setStageConfig(int,int,int,int)`.

| Function | ARMv7 | ARMv6 |
|---|---:|---:|
| `StageConfig::updateCharacterSelect()` | `0x938C8` | `0x95260` |
| `TeamConfig::setStageConfig(int,int,int,int)` | `0xAE5A4` | `0xAFFF0` |

The embedded FreeModeData begins at `TeamConfig +0x1D4`. The caller passes `StageConfig +0xB00` as the third integer argument. The setter stores that argument at `TeamConfig +0x1DC`, exactly `FreeModeData +0x08`.

Other relevant mappings in the setter:
- third argument → `TeamConfig +0x1DC = FreeModeData +0x08`;
- fourth stack argument, `StageConfig +0xB04` (difficulty/level selection), → `TeamConfig +0x1E0 = FreeModeData +0x0C`;
- first argument → `TeamConfig +0x220`;
- second argument is converted to a byte at `TeamConfig +0x1D8`.

The selected initial item count is therefore copied as a value through the configuration object; it is not recomputed by Game::startFreeGame.

### Additional pre-launch override in TeamConfig::gameStart()

A second writer to the same configuration field is present after the StageConfig → TeamConfig transfer:

- `TeamConfig::gameStart()` obtains the map ID and calls `FixCondition::getInitItem(mapID)`.
- When that lookup yields a value, the returned integer is written to `TeamConfig +0x1DC`. The additional pointer comparison is against a static nonzero link-time address, so it does not add a runtime game-state gate.
- `TeamConfig +0x1DC` is exactly the embedded `FreeModeData +0x08` field.
- This call occurs in the TeamConfig launch path, after the earlier `setStageConfig()` transfer; it can therefore replace the value previously copied from `StageConfig +0xB00` before `startFreeGame()` reads the FreeModeData object.

This is a distinct lookup from `FixCondition::getDispInitItem(mapID)`, which is called by `StageConfig::initItemCount()` to prepare the displayed/configured StageConfig value. Do not conflate the two method names or assume they return the same optional value. The later TeamConfig write means the source passed to `startFreeGame()` is the final value currently stored at `FreeModeData +0x08`, not necessarily the untouched StageConfig value.

The second helper's return table and the TeamConfig call/store sites are now resolved directly in both disassemblies:

| Item | ARMv7 | ARMv6 |
|---|---:|---:|
| `TeamConfig::gameStart()` | `0xB3D04` | `0xB57AC` |
| `FixCondition::getInitItem(int)` | `0xD9624` | `0xDB390` |
| call to `getInitItem` | `0xB3F20` | `0xB59C8` |
| optional-present test | `0xB3F24–0xB3F2C` | `0xB59CC–0xB59D4` |
| redundant static-address null test | `0xB3F30–0xB3F3C` | `0xB59D8–0xB59E4` |
| final store to `TeamConfig +0x1DC` | `0xB3F58` | `0xB5A00` |

`FixCondition::getInitItem(mapID)` returns a Boost optional with these exact values:

| Map ID | Optional result |
|---:|---:|
| 11 | 0 |
| 18 | 3 |
| 31 | 0 |
| all other IDs | none |

This is **not** the same table as `FixCondition::getDispInitItem(mapID)` in section 2: that helper returns 11 → 0, 18 → 4, 31 → 5. In other words, the item-count value displayed/configured by StageConfig can differ from the value later copied into FreeModeData by TeamConfig::gameStart. For map 18, StageConfig's display/config path offers 4, while the later TeamConfig override returns 3 whenever its optional is engaged.

The TeamConfig caller checks the optional-present byte, then performs a second non-null test against the address of `boost::optional_detail::optional_base<int>::is_initialized() const`. That function address is nonzero in both slices, so the effective runtime gate is the optional-present byte; the code does not invoke `is_initialized()` here. When the optional is engaged it calls `optional<int>::get()` and writes the returned int to `TeamConfig +0x1DC`; when it is empty the store is skipped and the earlier value from `setStageConfig()` is preserved. Per-slice code addresses differ naturally, but both resolve to the same Boost method; this is not evidence of a dynamic game-state flag.

The ARMv7 instruction sequence is: call at `0xB3F20`, test optional flag at `0xB3F24–0xB3F2C`, test the global pointer at `0xB3F30–0xB3F3C`, obtain the optional value at `0xB3F4C`, then write it at `0xB3F58`. ARMv6 has the matching sequence at `0xB59C8`, `0xB59CC–0xB59D4`, `0xB59D8–0xB59E4`, `0xB59F4`, and `0xB5A00`.

### Address-level resolution of TeamConfig's second test

The second null check in `TeamConfig::gameStart()` also resolves to a static link-time symbol in each slice, not to mutable game-state storage:

| Step | ARMv7 | ARMv6 |
|---|---:|---:|
| first LDR (literal-pool read) | `0xB3F30` | `0xB59D8` |
| literal-pool word address | `0xB4948` | `0xB63F0` |
| literal-pool word | `0x0004D6EC` | `0x0004DC44` |
| second LDR instruction | `0xB3F34` | `0xB59DC` |
| effective PC-relative load address | `0x00101628` | `0x00103628` |
| containing Mach-O section | `__DATA,__data` | `__DATA,__data` |
| resolved target word | `0x00060BAC` | `0x000622D8` |
| resolved function symbol | `__ZNK5boost15optional_detail13optional_baseIiE14is_initializedEv` | `__ZNK5boost15optional_detail13optional_baseIiE14is_initializedEv` |
| demangled target | `boost::optional_detail::optional_base<int>::is_initialized() const` | `boost::optional_detail::optional_base<int>::is_initialized() const` |

Both TeamConfig PC-relative indexed loads resolve to the **same function** as the StageConfig check:
- ARMv7: `0x00101628 → 0x00060BAC`, `boost::optional_detail::optional_base<int>::is_initialized() const`.
- ARMv6: `0x00103628 → 0x000622D8`, the same demangled Boost optional member function at its ARMv6 address.

The previous ARMv6 destructor interpretation was an adjacent-word error. The word at `0x00103624` is `0x000476BC` (`std::invalid_argument::~invalid_argument())); the actual load address is `0x00103628`, whose word is `0x000622D8`. Likewise, these effective addresses are in `__DATA,__data`, not `__nl_symbol_ptr` or `__mod_init_func`.

Therefore both StageConfig and TeamConfig perform a non-null comparison against the address of `boost::optional_detail::optional_base<int>::is_initialized() const`. The disassembly does **not** call that function at this site; it loads its function address and compares the address to zero. Since the linked function address is nonzero in both slices, this does not add a runtime game-state condition beyond the optional-present byte. The most that can safely be said about the source is that the compiled expression has become a function-address test rather than a call to `is_initialized()`; the exact original C++ spelling or reason for retaining the redundant test is not recoverable from the final linked binary alone.




## 4. FreeModeData → Game +0xA82C on a new Free Map start

| Function | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::Game::startFreeGame(FreeModeData const&)` | `0x3A0D8` | `0x3B300` |

The function sets the Game mode selector `Game +0xA7E4 = 1`, then copies these configuration members:

| FreeModeData source | Game destination | Meaning established by the source chain |
|---:|---:|---|
| +0x00 | +0xA7E0 | map ID/index |
| +0x0C | +0xA7F0 | Free Map difficulty/level |
| +0x04 | +0xA828 (byte) | configuration byte; not renamed here |
| +0x08 | +0xA82C (int32) | final FreeModeData initial-item-count value after any TeamConfig::gameStart override |

The copy of +0x08 is explicit:
- ARMv7: load `[FreeModeData +0x08]` at `0x3A128`, store to the computed Game +0xA82C address at `0x3A12C`.
- ARMv6: load `[FreeModeData +0x08]` at `0x3B350`, store to the computed Game +0xA82C address at `0x3B354`.

The function asserts:
- map ID at +0x00 is at most 39;
- difficulty at +0x0C is at most 4;
- initial item count at +0x08 is at most 5.

After these copies and checks, it initializes the player STATE_DATA records, clears the prior suspend snapshot, and calls `GameStart(false)`; only then does the initial `initState(int)` processing reach `SetFreeItem(state)` under selector 1. Thus on a **new Free Map start**, +0xA82C has received the final FreeModeData +0x08 value before the first SetFreeItem read. That value is initially populated from StageConfig +0xB00 and may be conditionally overridden by TeamConfig::gameStart as described above.

## 5. Other top-level launch paths

The other examined Game entry points set different selectors:

| Entry point | ARMv7 | ARMv6 | Selector written | SetFreeItem in initState(int)? |
|---|---:|---:|---:|---|
| `startStoryGame()` | `0x3A420` | `0x3B664` | 0 | No; StoryStageData branch |
| `startTutorial()` | `0x39C20` | `0x3AE28` | 2 | No |
| `startEpilogue()` | `0x382B4` | `0x39454` | 3 | No; dedicated epilogue initialization branch |
| `startFreeGame(FreeModeData const&)` | `0x3A0D8` | `0x3B300` | 1 | Yes, after +0xA82C is copied |
| `startNetworkGame(FreeModeData const&)` | `0x39C78` | `0x3AE88` | 5 | No |
| `startResumeGame(int)` | `0x3A674` | `0x3B8CC` | caller argument 0 or 1 | GameSceneInit then suspendLoad; argument asserted <=1 |

The complete named Game mode entry set is now traced in both slices: Story writes selector 0, Free Map writes 1, Tutorial writes 2, Epilogue writes 3, and Network writes 5. `startEpilogue()` also clears the Story section/active-state selectors before calling GameStart; its numeric selector 3 takes the dedicated initialization branch, not SetFreeItem. `startResumeGame(int)` writes its argument to +0xA7E4 but asserts that the argument is <=1, so it only accepts Story/Free resume selectors.

The per-state `initState(int)` switch contains SetFreeItem calls for numeric selectors 1 and 4 (ARMv7 call at `0x1B870`; ARMv6 equivalent at `0x1C4D0`). The normal Free Map entry selector 1 is sourced above. The selector-4 case is present in the switch and shares selector 1's SetFreeItem call, but **no direct writer of selector 4 was found** among the A7E4 setter references in either supplied architecture slice. All identified top-level writers use 0, 1, 2, 3 or 5; the only caller-argument writer (`startResumeGame`) is range-checked to 0/1. Therefore no normal launch/re-entry route to selector 4 is established. Treat it as a retained/dormant switch branch unless a bulk or indirect write outside the direct-reference set is demonstrated; do not invent a selector-4 mode name.

## 6. Suspend resume: GameStart happens before the saved +0xA82C is restored

The suspend persistence path remains symmetric:

- `suspendSave` pushes Game +0xA82C as integer vector entry 29.
- `suspendLoad` restores entry 29 to Game +0xA82C through the computed destination `Game + (0xA744 + 0xE8)`.
- ARMv7 `suspendLoad` entry: `0x389E8`; ARMv6 entry: `0x39BB8`.

There is one ordering detail important for replay:

1. `Scene::Game::startResumeGame(int)` sets `Game +0xA7E4` from its argument (which is asserted to be 0 or 1), then calls `suspendLoad()`.
2. `suspendLoad()` reconstructs selected map/state inputs and calls `GameStart(true)` before restoring the saved arrays and scalar fields.
3. That GameStart/initState pass therefore happens before the saved +0xA82C vector entry 29 is written back. Under selector 1, initState(int) reaches SetFreeItem during this earlier GameStart.
4. The later suspendLoad restoration writes the saved +0xA82C value to the Game object.

The ordering matches in both ARM slices (ARMv7 GameStart call at `0x38AE0`, ARMv6 at `0x39CB0`; the computed +0xA82C restore is later in each function). The Game object is **newly created by the scene manager before `startResumeGame` is called**; this is not a call into an already-live Game instance. The manager path and constructor evidence are detailed in section 6.1 below. Therefore the pre-restore `SetFreeItem` reads +0xA82C from the newly allocated object's storage before suspendLoad restores vector entry 29. The saved value is reinstated later; it is not the source of the earlier read.

### 6.1. The resume route allocates a new Game object before loading the snapshot

The object-lifetime path is explicit in the Manager and scene-factory code in both executable slices:

| Step | Native method / instruction | ARMv7 | ARMv6 |
|---|---|---:|---:|
| Request resume | `Manager::startResumeGame(int)`; stores requested selector at Manager +0x44, sets resume flag +0x41, and queues scene ID 4 | `0xE000C–0xE001C` | `0xE1E0C–0xE1E1C` |
| Apply queued scene change | `Manager::update()` calls `startChangeScene` when pending scene ID +0x11C is not -1 | `0xE03A8`, call `0xE03CC` | `0xE21A8`, call `0xE21CC` |
| Drop current scene entry | `Manager::startChangeScene(int)` resets the currently mapped scene's shared_ptr and erases its map entry before adding the requested scene | `0xE0218`; reset/erase `0xE02D0–0xE02DC` | `0xE2018`; reset/erase `0xE20D0–0xE20DC` |
| Create scene ID 4 | `Manager::sceneFactory(int) const` switch dispatches case 4 | `0xDF1A8`; case target `0xDF2EC` | `0xE0F74`; case target `0xE10B8` |
| Allocate Game storage | `operator new(0xAC44)` | size immediate at `0xDF2EC`; call `0xDF2F8` | size literal at `0xE118C` (`0x0000AC44) load at `0xE10BC`, call `0xE10C4` |
| Construct Game | `Scene::Game::Game()` C1 entry, which branches to C2 | call `0xDF308`; C1 `0x33BC4` → C2 `0x32400` | call `0xE10D4`; C1 `0x34CB0` → C2 `0x334D0` |
| Invoke resume on the new scene | `Manager::startGame(Scene::Base*) const` sees Manager +0x41 and calls `Game::startResumeGame(Manager +0x44)` | `0xDF040`, call `0xDF060` | `0xE0E0C`, call `0xE0E2C` |
| Enter Game resume body | `Scene::Game::startResumeGame(int)` then calls `GameSceneInit`, `createTexture`, and `suspendLoad` | `0x3A674` | `0x3B8CC` |

This establishes allocation of a new `Scene::Game` object for the resume scene. The manager does not simply invoke `startResumeGame` on the prior scene object.

The Game constructors also do not initialize +0xA82C in their explicit bulk fills:

| Constructor operation | ARMv7 | ARMv6 | Exact Game-relative range |
|---|---:|---:|---|
| Fill with 0 | call `0x3393C` | call `0x34A28` | [`+0xA854`, `+0xA87C`) |
| Fill with -1 | call `0x33960` | call `0x34A4C` | [`+0xA830`, `+0xA844`) |

The first range is formed from Game +0xA800 plus 0x54 through 0x7C; the second from Game +0xA800 plus 0x30 through 0x44. **Neither includes Game +0xA82C.** The two slices agree on the ranges and fill values.

Combining this with the suspendLoad ordering above gives the exact boundary:

1. Scene ID 4 causes allocation of a fresh 0xAC44-byte Game object.
2. Game's constructor performs the two fills shown above but leaves +0xA82C outside both ranges; no direct constructor write to +0xA82C has been found.
3. Manager calls `startResumeGame(1)` for a Free Map resume; its body reaches `suspendLoad()`.
4. `suspendLoad()` calls `GameStart(true)` before restoring integer vector entry 29.
5. Under selector 1, that pre-restore GameStart reaches `SetFreeItem`, which reads the new Game object's current +0xA82C value.
6. Only later does suspendLoad restore the saved +0xA82C from entry 29.

**Interpretation:** on the native Free Map resume path, the first pre-restore SetFreeItem reads storage in the newly allocated Game object that the examined constructor paths do not initialize. Its actual integer value depends on the allocator/reused memory contents and cannot be recovered as a fixed constant from this static binary trace. Do not model it as zero, do not assume it equals the previous session's saved value, and do not claim a specific number of items are generated on that early pass. The saved value is restored afterward. This is a confirmed ordering/initialization gap in the executable path, not proof by itself of a visible gameplay failure or a source-level intent.

## 7. Exact conclusion and remaining boundary

Confirmed for a new Free Map session:
- +0xA82C is the final initial-item-count value carried in FreeModeData +0x08: normally populated from StageConfig +0xB00, but conditionally replaceable by TeamConfig::gameStart through FixCondition::getInitItem(mapID).
- StageConfig's `getDispInitItem` values for IDs 11/18/31 are 0/4/5 when the optional is engaged; fallback is 2 when it is empty. TeamConfig::gameStart has a separate `getInitItem` override for the same IDs with values 0/3/0; it overwrites FreeModeData +0x08 whenever that optional is engaged. The extra static-address null tests in both callers are nonzero in the supplied executable slices and do not alter this behavior.
- startFreeGame copies the field before GameStart and asserts its value is <=5.
- the first selector-1 SetFreeItem call therefore reads an explicitly initialized value.

Confirmed for suspend resume:
- the saved field is restored symmetrically as vector entry 29;
- GameStart occurs before that restoration and reaches SetFreeItem for selector 1. Section 6.1 proves this is a newly allocated Game object whose constructor does not initialize +0xA82C in its inspected writes; the pre-restore read is therefore allocator-provided/unspecified, not the saved value.

Still open:
- any indirect/bulk writer that could set numeric selector 4 despite the absence of a direct A7E4 writer in either slice; the current named entry paths do not set it, and startResumeGame accepts only 0/1;
- the source-level reason for the redundant StageConfig static function-address check, which is statically nonzero in both slices and does not gate the optional override;
- any source-level member name beyond the native StageConfig method `initItemCount` and the traced FreeModeData/Game offsets.



## 8. Complete direct-writer census for Game +0xA7E4

The selector word at `Game +0xA7E4` was searched as an exact member offset in both executable slices. ARMv7 uses `movw reg,#0xA7E4` references; ARMv6 primarily loads the same value from PC-relative literal-pool words. The exact-offset reference census finds six direct stores through the Game receiver in each slice. All six correspond to named mode-entry functions:

| Entry point | Selector value | ARMv7 store | ARMv6 store | Setter behavior |
|---|---:|---:|---:|---|
| `startStoryGame()` | 0 | `0x3A434` | `0x3B67C` | Fresh Story path; StoryStageData branch |
| `startFreeGame(FreeModeData const&)` | 1 | `0x3A0F8` | `0x3B324` | Copies FreeModeData fields, including the final initial-item count at +0xA82C |
| `startTutorial()` | 2 | `0x39C38` | `0x3AE40` | Tutorial initialization |
| `startEpilogue()` | 3 | `0x382D0` | `0x39470` | Epilogue initialization |
| `startNetworkGame(FreeModeData const&)` | 5 | `0x39C94` | `0x3AEAC` | Network initialization |
| `startResumeGame(int)` | caller argument | `0x3A688` | `0x3B8E0` | Copies argument after asserting it is <= 1 |

The selector-4 branch is **not** a hidden seventh named mode setter. The only dynamic setter copies the caller's argument, and its strict accepted range is 0–1. The other five stores use the fixed constants shown above. The corresponding store instructions and register setup agree across ARMv6 and ARMv7.

The wider exact-offset reference scan contains many reads of +0xA7E4 in Game, Script and scene/UI consumers. A few literal-pool references occur in other object contexts or are followed by a different offset being loaded into the same register; they are not additional stores to the Game selector. In the retained slices, no other direct store through the Game +0xA7E4 offset was found.

### What the census rules out—and what it does not

Confirmed:
- The complete set of **direct, exact-offset stores** to Game +0xA7E4 is the six-entry table above in both slices.
- No direct named or anonymous exact-offset store writes selector 4.
- `initState(int)` still contains selector 4 as a supported switch case and routes it to `SetFreeItem`; that switch case is not evidence that a launch path sets it.
- `suspendLoad` restores the saved Game fields individually and does not restore +0xA7E4 as a bulk snapshot word; `startResumeGame` sets the selector before it calls `suspendLoad`.

Remaining boundary:
- This census does not mathematically exclude an alias-based store or an unrecognized bulk copy whose destination spans +0xA7E4. No such Game-object copy is present in the inspected mode-entry, constructor, `initState`, or suspend-resume paths, but a whole-binary proof against every possible indirect pointer write would require resolving all generic memory-copy destinations.
- Therefore the correct conclusion is **“no direct writer for selector 4 is present in either slice or in any named launch/resume entry”**, not “selector 4 is impossible under every conceivable runtime memory mutation.”

Do not create a player-facing mode name for selector 4. Keep it as a native switch case with no direct entry writer established.

Keep +0xA82C separate from Game +0xA7F0 (difficulty). It is an initial-item-count limit for SetFreeItem in the Free Map configuration path, not an AI difficulty parameter.


## 9. Bulk-memory and template-range audit for Game +0xA7E4

The exact-offset writer census in section 8 is now cross-checked against the bulk-memory and template-copy/fill operations in the relevant Game methods in both ARM slices. This is specifically an audit of destinations: a memcpy whose **source** is inside Game does not write back to the Game object.

### 9.1 Game-owned memcpy call sites

| Method / data flow | ARMv7 call VA | ARMv6 call VA | Destination | Source / size |
|---|---:|---:|---|---|
| `Game::createSaveData()` | `0x14AB8` | `0x15564` | `SaveData::Story` singleton +`0x360` (decimal 864) | 72-byte stack-local StorySlot projection |
| `Game::suspendSave(bool)` | `0x2BC64` | `0x2CBA4` | stack-local suspend staging buffer | `Game +0x5700`, `0x4650` bytes |
| `Game::suspendSave(bool)` | `0x2BC8C` | `0x2CBCC` | stack-local suspend staging buffer | `Game +0x9D50`, `0x690` bytes (30 × 0x38-byte ARMY_DATA) |
| `Game::LoadMapData(bool)` | `0x37BBC` | `0x38CE4` | temporary MapData +`0x764` | `Game +0x5450`, `0x2B0` bytes |
| `Game::LoadMapData(bool)` | `0x37C0C` | `0x38D34` | `Game +0x5700` | temporary MapData +`0xA14`, `0x4650` bytes |
| `Game::LoadMapData(bool)` | `0x37C1C` | `0x38D44` | `Game +0x5450` | temporary MapData +`0x764`, `0x2B0` bytes |
| `Game::LoadMapData(bool)` | `0x37C4C` | `0x38D74` | `Game +0xA898` | temporary MapData +`0x444`, `0x190` bytes |
| `Game::LoadMapData(bool)` | `0x37C6C` | `0x38D94` | `Game +0xAA28` | temporary MapData +`0x5D4`, `0x190` bytes |

The two copies in `suspendSave` are outbound serialization: their Game ranges are **sources** and the destination is local staging memory. The StorySlot copy in `createSaveData` is also outbound: the stack-local 72-byte projection is copied into the SaveData singleton, not into Game.

The five `LoadMapData` operations are the only direct memcpy destinations back into the Game object found in that method. Their exact Game destination intervals are:

- `[Game +0x5450, Game +0x5700)`;
- `[Game +0x5700, Game +0x9D50)`;
- `[Game +0xA898, Game +0xAA28)`;
- `[Game +0xAA28, Game +0xABB8)`.

The first copy at `0x37BBC/0x38CE4` is the opposite direction: it copies the Game interval `[+0x5450,+0x5700)` into temporary MapData. None of the four Game destination intervals intersects `Game +0xA7E4`. In particular, the large `+0x5700` copy ends at `+0x9D50`; the later MapData copies begin only at `+0xA898`. They do not form one contiguous write spanning the selector.

### 9.2 Constructor, GameStart, and initState template fills

| Method / fill | ARMv7 call VA | ARMv6 call VA | Exact destination range | Fill value / data |
|---|---:|---:|---|---|
| `Game::Game()` | `0x3393C` | `0x34A28` | `[Game +0xA854, Game +0xA87C)` | zero |
| `Game::Game()` | `0x33960` | `0x34A4C` | `[Game +0xA830, Game +0xA844)` | -1 |
| `Game::GameStart(bool)` | `0x37FF0` | `0x39144` | `[Game +0xA810, Game +0xA814)` | four bool entries set from the local GameStart argument |
| `Game::GameStart(bool)` | `0x38008` | `0x3915C` | `[Game +0xA814, Game +0xA828)` | five int entries set from the local GameStart argument |
| `Game::initState(int)` | `0x1B8BC` | `0x1C51C` | `[STATE_DATA[state] +0x28, STATE_DATA[state] +0x3C)` | five inventory words |
| `Game::DamageCalculate(int)` | `0x2DF7C` | `0x2EF28` | stack-local five-int temporary array | zero |
| `Game::drawSelectableBase() const` | `0x27218, 0x27390, 0x274D4, 0x275C8` | `0x280C8, 0x28240, 0x28384, 0x2848C` | stack-local 16-byte vertex/color buffers | local float/color value |

The two constructor fill ranges lie on opposite sides of the gap containing `+0xA7E4`; neither touches it. GameStart's adjacent bool/int fills begin at `+0xA810), also after the selector. The `initState(int)` fill is addressed from a STATE_DATA row returned by `boost::array<STATE_DATA,4>::operator[]`, not from the Game object. The DamageCalculate and drawSelectableBase fills target stack locals.

The `ipl::copy` calls in `suspendSave` use `std::back_insert_iterator<std::vector<int>>` destinations. They append values from Game arrays/fields to the outgoing snapshot vector; they are not a reverse copy into Game. No direct `memmove`, `memset`, or `bzero` call was found in the inspected `Scene::Game` methods.

### 9.3 Adjacent save/load field is not the mode selector

`Game::loadSaveData()` restores the story map ID to `Game +0xA7E0` from the SaveData::StorySlot field. It separately reads the active-state selector at `Game +0xA7E8` to choose a STATE_DATA row for inventory restoration. The restore does not write `Game +0xA7E4`; the ordinary StorySlot projection does not contain that mode selector. The `Game +0xA7E0` map ID and `Game +0xA7E8` active-state index must not be mistaken for stores to the intervening mode selector word at `+0xA7E4`.

### 9.4 Conclusion and remaining proof boundary

Across ARMv6 and ARMv7:

- all Game-owned direct memcpy calls in `createSaveData`, `suspendSave`, and `LoadMapData` have been classified by source and destination;
- none of their Game destination intervals intersects `Game +0xA7E4`;
- all template fills in the constructor, GameStart, initState, DamageCalculate, and drawSelectableBase have known destinations that exclude the selector;
- the suspend serializer copies out of Game, and suspendLoad restores fields individually rather than copying a contiguous Game object image back over the selector.

Together with the six exact-offset stores in section 8, this rules out a selector-4 writer through the identified bulk-memory and template-fill paths. It is not a mathematical proof against every conceivable hand-written alias pointer or unknown indirect helper elsewhere in the program; no such destination was identified in the traced mode-entry, constructor, initState, LoadMapData, or suspend paths.

The TeamConfig static comparison is now also settled as far as the linked binary permits: both ARMv6 and ARMv7 compare against the address of the same `boost::optional_detail::optional_base<int>::is_initialized() const` function, without calling it. It is a nonzero function-address comparison and adds no runtime gate. The original C++ spelling or source-level reason for retaining that redundant comparison is **not recoverable from the final linked executable alone**; do not invent a design rationale.
