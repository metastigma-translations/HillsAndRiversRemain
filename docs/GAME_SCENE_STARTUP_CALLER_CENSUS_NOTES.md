# Game-scene startup direct-call census — ARMv6 / ARMv7

Date: 2026-12-17

## Source identity and method

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Both original 32-bit ARM slices were extracted from the retained Library archive and parsed independently.
- STABS inventory: 4,251 `N_FUN` functions in ARMv6 and 4,251 in ARMv7; all 4,251 symbol/source-path keys pair across the slices.
- Direct-call scan: 24,935 BL/BLX instruction PCs per architecture; every PC matches the LLVM 17.0.0 disassembly exactly (zero missing and zero extra call PCs).
- Caller counts below are exact-address-resolved direct ARM `BL` edges to the named `N_FUN` function entry. They do not include BLX-register/vtable dispatch, Objective-C dispatch, or tail transfers. An absent direct edge is not proof that no indirect path exists.

## Confirmed: complete direct-call census

Function-entry addresses:

| Native function | ARMv7 entry | ARMv6 entry |
|---|---:|---:|
| `Scene::Game::GameSceneInit()` | `0x00038034` | `0x000391A0` |
| `Scene::Game::createTexture()` | `0x000163A4` | `0x00016EE0` |
| `Scene::Game::GameStart(bool)` | `0x00037F10` | `0x00039064` |
| `Scene::Game::LoadMapData(bool)` | `0x00037A7C` | `0x00038BA4` |

### GameSceneInit

Exactly **11 direct BL callsites per architecture**:

| Caller | ARMv7 call PC | ARMv6 call PC |
|---|---:|---:|
| `retryGameStart()` | `0x000381EC` | `0x0003936C` |
| `startEpilogue()` | `0x000382E8` | `0x00039488` |
| `updateResult()` | `0x000387A0` | `0x00039950` |
| `suspendLoad()` — site 1 | `0x000393E0` | `0x0003A5B0` |
| `suspendLoad()` — site 2 | `0x00039420` | `0x0003A5F0` |
| `suspendLoad()` — site 3 | `0x00039500` | `0x0003A6D0` |
| `startTutorial()` | `0x00039C60` | `0x0003AE68` |
| `startNetworkGame(FreeModeData const&)` | `0x0003A088` | `0x0003B298` |
| `startFreeGame(FreeModeData const&)` | `0x0003A384` | `0x0003B5AC` |
| `startStoryGame()` | `0x0003A484` | `0x0003B6C8` |
| `startResumeGame(int)` | `0x0003A6B0` | `0x0003B908` |

Every listed instruction is an unconditional ARM `BL` (`condition=al`).

### createTexture

Exactly **4 direct BL callsites per architecture**:

| Caller | ARMv7 call PC | ARMv6 call PC |
|---|---:|---:|
| `updateIntroduction()` | `0x00017614` | `0x000181E0` |
| `startTutorial()` | `0x00039C68` | `0x0003AE70` |
| `startNetworkGame(FreeModeData const&)` | `0x0003A090` | `0x0003B2A0` |
| `startResumeGame(int)` | `0x0003A6B8` | `0x0003B910` |

This is a direct-call census only. In particular, Story, Free Map and Epilogue have no direct `createTexture()` edge from their named mode-entry methods; the separate `updateIntroduction()` edge must be traced in its own lifecycle context. Do not infer that these modes have no texture initialization.

### GameStart

Exactly **11 direct BL callsites per architecture**:

| Caller | ARMv7 call PC | ARMv6 call PC |
|---|---:|---:|
| `retryGameStart()` | `0x000381A0` | `0x00039320` |
| `startEpilogue()` | `0x000382E0` | `0x00039480` |
| `updateResult()` | `0x00038758` | `0x00039908` |
| `suspendLoad()` — site 1 | `0x00038AE0` | `0x00039CB0` |
| `suspendLoad()` — site 2 | `0x000393D8` | `0x0003A5A8` |
| `suspendLoad()` — site 3 | `0x00039418` | `0x0003A5E8` |
| `suspendLoad()` — site 4 | `0x000394F8` | `0x0003A6C8` |
| `startTutorial()` | `0x00039C58` | `0x0003AE60` |
| `startNetworkGame(FreeModeData const&)` | `0x0003A080` | `0x0003B290` |
| `startFreeGame(FreeModeData const&)` | `0x0003A37C` | `0x0003B5A4` |
| `startStoryGame()` | `0x0003A47C` | `0x0003B6C0` |

Every listed instruction is an unconditional ARM `BL` (`condition=al`). The direct-call census contains **no** `GameStart(bool)` edge from `startResumeGame(int)`; its GameStart calls are inside `suspendLoad()`.

### LoadMapData

Exactly **1 direct BL callsite per architecture**:

| Caller | ARMv7 call PC | ARMv6 call PC |
|---|---:|---:|
| `GameStart(bool)` | `0x00037F34` | `0x00039088` |

Thus the named Game-level `LoadMapData(bool)` has one direct native caller, `GameStart(bool)`, in each supplied slice. This does not describe the separate `MapData::LoadMapData(bool)` resource-reader method.

## Confirmed observations from the census

1. The direct caller sets and multiplicities match between ARMv6 and ARMv7 for all four targets.
2. `GameSceneInit()` and `GameStart(bool)` each have 11 direct calls per slice, but their caller sets are not identical: `startResumeGame(int)` directly calls `GameSceneInit()`, while its GameStart calls occur under `suspendLoad()`.
3. `createTexture()` has four direct callers per slice; the named mode-entry callers are Tutorial, Network and Resume, plus `updateIntroduction()`.
4. The Game-level map-load entry has a single direct caller per slice: `GameStart(bool)`.
5. `suspendLoad()` contains multiple distinct callsites to both `GameSceneInit()` and `GameStart(bool)`; flattening it to a single “resume calls GameStart once” edge would discard branch structure.

## Open — next native proof required

- Decode each call site's branch gates and register/stack argument setup, especially the four `suspendLoad()` GameStart sites and three GameSceneInit sites.
- Trace the factory key-4 Game construction into `Manager::startGame(Scene::Base*) const`; determine the exact virtual/indirect startup callback and distinguish fresh Story/Free/Network transitions from an already-live Game retry/re-entry.
- Reconcile the direct `createTexture()` call from `updateIntroduction()` with the mode-specific entry sequence; do not infer mode texture setup from the direct caller census alone.
- Record call ordering and argument values for each normal mode, retry, Result transition and Resume path, separately for both slices.
- Keep live device execution and runtime object identity Open unless runtime evidence is obtained.

## Reproduction artifacts

The census was built from the original ZIP and universal Mach-O using the repository's `tools/inspect_macho_function_catalog.py` and `tools/inspect_macho_callgraph.py`. The latter consumed both full LLVM 17.0.0 architecture disassemblies and reported exact parity: all 24,935 BL/BLX instruction PCs matched in ARMv6 and ARMv7, with zero disassembly mismatches. Output CSV/XZ and the raw disassemblies were retained in the analysis workspace; they are not committed as new repository artifacts.


## Confirmed: Manager → new Game object → startup dispatch

The native factory/dispatch link is now closed in both ARM slices.

### Scene factory creates the Game before dispatch

`Manager::sceneFactory(int) const` is entered at ARMv7 `0x000DF1A8` and ARMv6 `0x000E0F74`. Its switch is on the requested **scene ID**, separate from the Game startup mode:

- Scene ID 0 constructs `Scene::Boot`.
- Scene ID 1 constructs `Scene::Title`.
- Scene ID 2 constructs `Scene::Free`.
- Scene ID 3 constructs `Scene::NetworkMenu`.
- Scene ID 4 allocates and constructs a new `Scene::Game`.

For Scene ID 4, ARMv7 loads allocation size `0xAC44` at `0x000DF2EC`–`0x000DF308`, then calls `Scene::Game::Game()`. ARMv6 performs the corresponding allocation and constructor call at `0x000E10B8`–`0x000E10D4`. After the Game constructor returns, the factory calls `Manager::startGame(Scene::Base*) const`:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Game allocation / construct branch | `0x000DF2EC`–`0x000DF308` | `0x000E10B8`–`0x000E10D4` |
| `Manager::startGame(Game*)` BL | `0x000DF368` | `0x000E1134` |

A whole-disassembly search finds exactly one direct BL to `Manager::startGame(Scene::Base*) const` in each slice, at those factory PCs. The call occurs after Game C1 construction and before the newly created shared pointer is committed to the Manager's scene map.

### Factory entry routes

The factory's two direct callers remain exactly the ones recorded in `docs/FUNCTION_MANAGER_VTABLE_TARGET_NOTES.md`:

| Caller | ARMv7 factory BL | ARMv6 factory BL |
|---|---:|---:|
| `Manager::init()` | `0x000E0188` | `0x000E1F88` |
| `Manager::startChangeScene(int)` | `0x000E0318` | `0x000E2118` |

`Manager::init()` initializes current scene ID `Manager+0x04` to 0, so its factory route constructs Boot, not Game. `Manager::startChangeScene(int)` stores its requested scene ID into `Manager+0x04` and passes that ID to `sceneFactory`; a transition to scene ID 4 therefore follows the new-Game constructor and startup helper path above. This identifies the original fresh-Game boundary; it is not an SDL foreground/resume callback.

### Manager::startGame dispatch contract

Entries: ARMv7 `0x000DF040`; ARMv6 `0x000E0E0C`. Input registers are `r0=Manager*`, `r1=Game*`.

The helper reads byte `Manager+0x41`:

- If nonzero, it loads `Manager+0x44` into `r1` and directly calls `Game::startResumeGame(int)` (ARMv7 BL `0x000DF060`; ARMv6 BL `0x000E0E2C`). It returns without entering the normal startup-mode switch.
- If zero, it loads `Manager+0x44` and performs an unsigned switch for values 0–5:

| `Manager+0x44` | Action | ARMv7 dispatch PC | ARMv6 dispatch PC |
|---:|---|---:|---:|
| 0 | `Game::startStoryGame()` | `0x000DF090` | `0x000E0E5C` |
| 1 | `Game::startFreeGame(FreeModeData const&)` | `0x000DF09C` | `0x000E0E68` |
| 2 | `Game::startTutorial()` | `0x000DF0A4` | `0x000E0E70` |
| 3 | `Game::startEpilogue()` | `0x000DF0AC` | `0x000E0E78` |
| 4 | no Game start call; helper returns | `0x000DF088` → return | `0x000E0E54` → return |
| 5 | `Game::startNetworkGame(FreeModeData const&)` | `0x000DF0B4` | `0x000E0E80` |

Values greater than 5 also return without a start call. The two data-taking modes pass `r1 = Manager + 0x48` (instruction `add r1,r2,#72` at ARMv7 `0x000DF098` / ARMv6 `0x000E0E64` and repeated for Network at `0x000DF0B4` / `0x000E0E80`). Keep this **Manager startup selector** distinct from Game's `+0xA7E4` resource-mode field; they are different fields and the shared numeric value 4 does not make them the same selector.

This proves that normal fresh-game startup is chosen by Manager fields before the factory publishes the new Game scene. Resume uses a separate flag and entry point, not the normal mode switch.

## Confirmed: GameStart(bool) always calls LoadMapData(true)

Entries: ARMv7 `0x00037F10`; ARMv6 `0x00039064`.

Both slices use the same order:

1. Preserve `this` and convert the incoming `GameStart(bool)` argument to an 8-bit value (`uxtb r6,r1`): ARMv7 `0x00037F24`; ARMv6 `0x00039078`.
2. Call `initState()`: ARMv7 `0x00037F28`; ARMv6 `0x0003907C`.
3. Explicitly set `r1=1` and call Game-level `LoadMapData(bool)`: ARMv7 `0x00037F30`–`0x00037F34`; ARMv6 `0x00039084`–`0x00039088`. Thus this call's argument is always true, regardless of the incoming GameStart bool.
4. If LoadMapData returns zero, GameStart takes the early return (ARMv7 branch `0x00037F3C` → `0x00038028`; ARMv6 `0x00039090` → `0x0003917C`).
5. On successful load, the saved bool is compared with zero (ARMv7 `0x00037F40`; ARMv6 `0x00039094`). A zero/false value executes the additional GameStart reset/initialization block (ARMv7 `0x00037F48`–`0x00038008`; ARMv6 `0x0003909C`–`0x0003915C`). A nonzero/true value skips that block and joins at ARMv7 `0x0003800C` / ARMv6 `0x00039160`.
6. Both successful paths converge on `ChangeBaseUser::clearQueue()` (ARMv7 BL `0x00038020`; ARMv6 BL `0x00039174`) before returning 1.

Therefore `GameStart(false)` and `GameStart(true)` are not synonyms for passing false/true to the map loader. Both call `LoadMapData(true)`; the GameStart flag selects whether the later reset block is executed.

### Native mode-entry arguments observed

- Story: `startStoryGame()` supplies 0 to GameStart (ARMv7 setup `0x0003A430`, call `0x0003A47C`; ARMv6 setup/call `0x0003B674` / `0x0003B6C0`).
- Free Map: `startFreeGame()` supplies 0 (ARMv7 `0x0003A374`–`0x0003A37C`; ARMv6 `0x0003B59C`–`0x0003B5A4`).
- Tutorial: supplies 0 (ARMv7 `0x00039C40` then `0x00039C58`; ARMv6 `0x0003AE54` then `0x0003AE60`).
- Epilogue: supplies 0 (ARMv7 `0x000382D4` then `0x000382E0`; ARMv6 `0x00039448` then `0x00039480`).
- Network: at the final GameStart call it loads a literal into r10 and moves r10 to r1 (ARMv7 `0x0003A008`–`0x0003A080`; ARMv6 `0x0003B218`–`0x0003B290`). The literal words are `0x000BC6B4` (ARMv7) and `0x000BD4A4` (ARMv6). GameStart's `uxtb` therefore sees nonzero low bytes `0xB4` / `0xA4`. The source-level reason for this non-canonical bool representation remains **Open**; do not normalize it in a reimplementation without resolving the native provenance.
- Resume: `startResumeGame(int)` does not directly call GameStart; it calls `suspendLoad()`, whose four distinct GameStart sites remain to be decoded separately.

## Correction: createTexture also has two tail-transfer callers

The original four-entry table above is an exact **BL-only** census, not the full direct control-flow-entry census for `createTexture()`. The disassembly has two additional unconditional tail branches:

| Caller | ARMv7 tail-B PC | ARMv6 tail-B PC |
|---|---:|---:|
| `startEpilogue()` | `0x000382F4` | `0x00039494` |
| `startFreeGame(FreeModeData const&)` | `0x0003A3F8` | `0x0003B620` |

Both are unconditional `B` transfers after restoring the caller's saved registers, so `createTexture()` returns directly to the original caller's caller. The complete identified direct-entry set is therefore four BL callers plus these two tail-B callers per architecture. The earlier wording that implied Free Map/Epilogue had no direct startup transfer to `createTexture()` is corrected: they do not BL it, but they do tail-branch to it. Story still reaches its separate `updateIntroduction()` BL path; Tutorial, Network and Resume use their listed BL paths.



## Confirmed: complete Manager-to-Game Resume entry chain

The Resume route has now been traced from the Manager request through the new Game object and into the native suspend loader. ARMv6 and ARMv7 agree on ordering and branch conditions.

### Manager request and scene-4 transition

Manager::startResumeGame(int) stores its mode argument in Manager+0x44, sets byte Manager+0x41 to 1, and requests scene ID 4 through Manager::setNextScene(4):

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Store mode argument to Manager+0x44 | 0x000E0010 | 0x000E1E10 |
| Set Manager+0x41 = 1 | 0x000E0014 | 0x000E1E14 |
| Request scene ID 4 | 0x000E0018–0x000E001C | 0x000E1E18–0x000E1E1C |

This Resume flag is consumed by Manager::startGame(Game*); it is not the normal mode selector. The new Game is created by the already documented factory-key-4 path. Manager::startGame sees Manager+0x41 != 0 and passes Manager+0x44 to Game::startResumeGame(int).

### Game-level Resume entry and ordering

Game::startResumeGame(int) accepts only mode values 0 or 1. It stores the argument in Game +0xA7E4, checks that the argument is not greater than 1, then executes the following order:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Function entry | 0x0003A674 | 0x0003B8CC |
| Compare mode against 1 | 0x0003A67C | 0x0003B8D8 |
| Store mode in Game+0xA7E4 | 0x0003A688 | 0x0003B8E0 |
| Assert path when mode > 1 | 0x0003A68C → 0x0003A6AC | 0x0003B8E4 → 0x0003B904 |
| GameSceneInit() | 0x0003A6B0 | 0x0003B908 |
| createTexture() | 0x0003A6B8 | 0x0003B910 |
| suspendLoad() | 0x0003A6C0 | 0x0003B918 |
| clearSuspendSaveData() | 0x0003A6C8 | 0x0003B920 |

The clear call is unconditional after suspendLoad() returns normally. If the stored NSData lookup returns null, suspendLoad() takes its early epilogue return; the caller then still reaches clearSuspendSaveData(). The original key selection is tied to Game +0xA7E4: 0 selects story_suspend_data.dat, 1 selects free_suspend_data.dat (see suspend serialization note §11.26). No filesystem path is involved.

### First phase inside suspendLoad: map identity, process selector, then GameStart(true)

Entries: ARMv7 0x000389E8; ARMv6 0x00039BB8.

Before the first GameStart call, the routine selects the Story/Free preference key using Game +0xA7E4, obtains the NSData bytes pointer, and rejects a null result:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Test Game+0xA7E4 for key selection | 0x00038A3C | 0x00039C10 |
| Null-data test | 0x00038A8C–0x00038A90 | 0x00039C5C–0x00039C60 |
| Restore Game+0xA7E0 from bytes+0x08 | 0x00038AA8–0x00038AB4 | 0x00039C78–0x00039C84 |
| Restore Game+0xA844 from bytes+0x0C | 0x00038ABC–0x00038ACC | 0x00039C90–0x00039C9C |
| Clear Game+0xA84C | 0x00038AC8–0x00038AD4 | 0x00039C94–0x00039CA4 |
| Set r1=1; call GameStart(true) | 0x00038ADC–0x00038AE0 | 0x00039CAC–0x00039CB0 |

Thus the first GameStart is reached only when the preference data pointer is non-null. It is explicitly passed true. GameStart then initializes the selected map through its already-confirmed initState() → LoadMapData(true) path, and skips its additional false-start reset block. The suspend routine subsequently restores the remaining saved Game, Script and world state.

### Saved process dispatch and the three conditional GameStart(false) callsites

After decoding the payload, suspendLoad() loads the restored process selector from Game +0xA844 and dispatches values 0–21. The paired table dispatch PCs are ARMv7 0x00039368 and ARMv6 0x0003A538.

The three additional GameStart sites are not three independent Resume modes; they are continuations selected by the saved Game process:

| Saved Game+0xA844 | Native continuation | GameStart(false) | GameSceneInit | Next process write |
|---:|---|---:|---:|---:|
| 1 | Restart IntroductionText path | V7 0x393D8 / V6 0x3A5A8 | V7 0x393E0 / V6 0x3A5B0 | 0 at V7 0x393EC / V6 0x3A5BC |
| 3, 4, 5 | Reinitialize Game scene, then process 2 | V7 0x39418 / V6 0x3A5E8 | V7 0x39420 / V6 0x3A5F0 | 2 at V7 0x3942C / V6 0x3A5FC |
| 2 | Resume script continuation; reinitialize only under the gate below | V7 0x394F8 / V6 0x3A6C8 | V7 0x39500 / V6 0x3A6D0 | 2 at V7 0x3950C / V6 0x3A6DC |

All three secondary GameStart calls set r1=0 immediately before the call. For saved selector 2, the code first sets process 1 and calls Script::RunStartScript() (V7 0x394A4–0x394AC; V6 0x3A674–0x3A67C). Only then does it decide whether the additional false-start initialization is needed:

1. If Game +0xA7E4 == 0 (Story), it skips the secondary GameStart(false) and keeps the Script continuation.
2. If +0xA7E4 != 0, it reads Game +0xA7E0, subtracts 29, and checks whether the result is in unsigned range 0–7.
3. An index outside 29–36 takes the secondary GameStart(false) path.
4. For indices 29–36, it tests the corresponding bit in mask 0xBF (decimal 191). A set bit skips reinitialization; a clear bit takes GameStart(false) → GameSceneInit → setProcess(2). Within this range the clear-bit exception is map index 35 (offset 6).

The relevant gates are paired:
- ARMv7: read/compare Game+0xA7E4 at 0x000394B4–0x000394C0; range and mask at 0x000394C4–0x000394E4; false-start branch begins at 0x000394E8.
- ARMv6: 0x0003A680–0x0003A690; range and mask at 0x0003A694–0x0003A6B4; false-start branch begins at 0x0003A6B8.

For saved selectors 3, 4 or 5, the false GameStart and GameSceneInit occur unconditionally before a separate A7E4/map-index gate. That later gate only chooses between Game playBgm(3) and Manager playBgm(2); it does not suppress the initialization calls.

The remaining process table routes selectors 6/7 through Script::RunStartScript and process 5 / BaseSelectInfo, selectors 11/12 through the Result condition path, 19 to GameOver, 20 to Ending, and 21 to Congraturation. The other selector values go through the common Script continuation. None of those branches reaches the three secondary GameStart callsites above.

### Resume facts now established

- A normal Resume creates a new Game object through scene ID 4; it does not reuse the previous Game object.
- The mode argument (0 Story / 1 Free) is passed Manager → Game and stored into the new Game's +0xA7E4 before GameSceneInit/createTexture/suspendLoad.
- The first GameStart(true) occurs only after NSData is found; it loads the saved map identity before the remainder of the payload is restored.
- The saved process selector at Game+0xA844 decides whether a second GameStart(false) + GameSceneInit is required. The exact gates are above.
- clearSuspendSaveData() follows the suspend loader unconditionally on normal return.

## Open

- The source-level reason for the selector-2 Free-mode map-index whitelist (29–36 with mask 0xBF) is not recoverable from these branches alone. Do not assign player-facing meaning to the exception at map index 35 without tracing its resource/process consumers.
- The semantic labels and exact Script lifecycle effects for all saved process selectors still need to be cross-checked against the process dispatch/update routines. This note uses numeric selectors where that semantic proof is not part of this call path.
- Live runtime Resume behavior remains unclaimed; these findings are static ARMv6/ARMv7 disassembly evidence.

## Confirmed: saved-process 2 is the native FadeIn → MapView → Free-map entry routing

The numeric selector is directly grounded in GameScene process dispatch:

| Process selector | Handler | ARMv7 entry | ARMv6 entry |
|---:|---|---:|---:|
| 1 | `Game::updatePreEvent()` | `0x0001754C` | `0x00018114` |
| 2 | `Game::updateFadeIn()` | `0x00017314` | `0x00017ED0` |
| 3 | `Game::updateStageAnimation()` | `0x000170C0` | `0x00017C68` |
| 4 | `Game::updateMapView()` | `0x00017188` | `0x00017D38` |
| 5 | `Game::updateBaseSelectInfo()` | `0x00015160` | `0x00015C30` |

### The same 0xBF predicate has a concrete downstream consumer

In `updateMapView()`, after MapView::forward and the `Game+0x43A1` gate, the Free/Network branch tests `Game+0xA7E0`:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Mode tests for A7E4 == 1 or 5 | `0x171F8–0x17208` | `0x17DA8–0x17DB8` |
| Load map ID from A7E0 | `0x17258–0x1725C` | `0x17E08–0x17E0C` |
| Subtract 29 / compare 7 | `0x17260–0x17264` | `0x17E10–0x17E14` |
| Shift and test mask 0xBF | `0x1726C–0x17278` | `0x17E1C–0x17E28` |
| On a set bit: set process 1 | `0x1727C` | `0x17E2C` |
| Then call Script::RunStartScript | `0x17288` | `0x17E38` |

For map IDs 29–36, the set bits in 0xBF select the process-1 Script continuation; map ID 35 (offset 6, whose bit is clear) does not take this first route.

When the first predicate fails, this method calls `Manager::playBgm(3)` and tests a second mask using mapID - 10:
- ARMv7: second mask load/test at `0x172B4–0x172CC`; literal `0x2A06FFC3` is at `0x1730C`.
- ARMv6: second mask load/test at `0x17E64–0x17E7C`; matching literal `0x2A06FFC3` is at `0x17EC8`.
- A set bit in this second mask also selects process 1 and calls RunStartScript. For map ID 35, offset 25 is set in 0x2A06FFC3, so ID 35 does reach process 1, but only through this secondary route after BGM 3.
- If neither route selects process 1, the remaining branch uses mask `0x07686C00` for map IDs 0–26; a match tail-branches to `toStartAnimation()`. Otherwise it sets process 5 and calls `BaseSelectInfo::show()`.

### Process 1 chooses the actual Free-map UI continuation

`updatePreEvent()` first updates EventText and checks the byte at `Game+0xBE0`. When the continuation is admitted and `Game+0xA7E4 == 1` (Free Map), it applies:
- For map IDs 0–26: test `1 << mapID` against `0x07686C00`; a set bit tail-branches to `toStartAnimation()`, otherwise show BaseSelectInfo.
- For map IDs 29–36: test `1 << (mapID - 29)` against `0xBF`; a set bit tail-branches to `toStartAnimation()`, otherwise show BaseSelectInfo.
- IDs outside these ranges take the BaseSelectInfo route.

Exact paired branch spans:
- ARMv7 `updatePreEvent`: A7E4/map-ID test `0x17570–0x17598`; 29–36 range/mask `0x175BC–0x175D4`; set-bit tail branch to `toStartAnimation` at `0x175D8–0x175E0`; BaseSelectInfo process-5/show route at `0x175A0–0x175B8`.
- ARMv6: `0x18138–0x18160`; range/mask `0x18184–0x1819C`; tail branch `0x181A0–0x181A8`; BaseSelectInfo route `0x18168–0x18180`.

For disputed map ID 35, 35 - 29 = 6 and bit 6 is clear in 0xBF. Its first `updateMapView` mask therefore fails; the second `0x2A06FFC3` mask passes at offset 25, so MapView continuation sets process 1 and starts Script. When process 1 reaches the Free-map test, the 29–36 `0xBF` mask still fails. Native code sets process 5 and shows BaseSelectInfo instead of calling `toStartAnimation()`.

For IDs 29–34 and 36, bit 0–5 or bit 7 is set in 0xBF: the MapView route selects process 1, and updatePreEvent subsequently takes `toStartAnimation()`. The YAS animation entry is ARMv7 `0x151A4` / ARMv6 `0x15C7C`; for Free Map it calls RunStartScript, opens/loads the animation, makes it visible, plays it, and sets process 8. BaseSelectInfo is not that animation: `BaseSelectInfo::show()` instead obtains a system text and passes it to TextWindow::show (ARMv7 entry `0xAE1E8`, ARMv6 `0xAFC28`). Process-5 `updateBaseSelectInfo()` updates that TextWindow and, when its completion byte at `Game+0x3818` is nonzero, writes -1 to `Game+0xA7DC` and switches to process 6 (ARMv7 `0x15160–0x151A0`; ARMv6 `0x15C30–0x15C70`).

### Relationship to the Resume reinitialization gate

The saved-process-2 Resume branch tests exactly the same primary predicate as the process-1 and process-4 native Free-map paths:
- If Game+0xA7E4 is Story (0), it does not take this Free-map reinitialization branch.
- In Free mode, IDs 29–34 and 36 pass 0xBF and Resume preserves the restored Script/FadeIn continuation without the secondary GameStart(false).
- IDs outside 29–36, and ID 35, fail 0xBF; Resume calls GameStart(false), GameSceneInit(), and restores process 2. That re-enters FadeIn → MapView → the native map-specific continuation above, rather than treating every Free map as the same start animation.

This closes the native control-flow consequence of the map-35 exception. The original source-level/design reason for choosing this exact set and the special text shown by BaseSelectInfo are still Open.

## Confirmed resource cross-check: Free Map sections 30–38

The original `freemap.dat` SHA-256 is `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`. Parser sections are 1-based; these are map IDs 29–36 mapped to sections 30–37.

| Game map ID | DAT section | Section mode / control | Event count | Numeric event-type counts |
|---:|---:|---:|---:|---|
| 29 | 30 | 2 / 14 | 14 | 0:1, 1:1, 2:9, 4:3 |
| 30 | 31 | 0 / 12 | 6 | 0:1, 1:1, 2:1, 4:3 |
| 31 | 32 | 1 / 13 | 6 | 0:1, 1:1, 2:1, 4:3 |
| 32 | 33 | 0 / 12 | 16 | 0:1, 1:1, 2:2, 3:8, 4:4 |
| 33 | 34 | 0 / 12 | 5 | 0:1, 1:1, 4:3 |
| 34 | 35 | 0 / 12 | 5 | 0:1, 1:1, 4:3 |
| **35** | **36** | **0 / 12** | **8** | **1:1, 4:7** |
| 36 | 37 | 0 / 12 | 5 | 0:1, 1:1, 4:3 |

Event type labels remain numeric. Existing EventDataInit evidence says types 0 and 1 schedule/defer Script entries, type 2 and 4 do not mutate in EventDataInit, and type 4 is later searched via EventCheck / CheckExtraEvent. Map ID 35 event list is notably different (one type-1 and seven type-4 descriptors, no type-0/2/3 descriptors), but the native code does not directly test event-type counts when applying 0xBF. Treat this as a correlation, not proof of the mask authoring rationale.

## Remaining Open questions

- Recover the BaseSelectInfo system-text key and identify its exact localized text/resource consumer in both slices.
- Trace the producer of `Game+0x3818` and all writes/reads of `Game+0xA7DC`; do not name either field until a native consumer proves it.
- Identify which specific Free-map event/descriptor or mode flag corresponds to the map-ID grouping; the type-4-heavy Map ID 35 data is only a lead.
- Complete the other saved process selector continuations after the startup boundary; keep numeric labels until direct consumers are proved.

## Confirmed: BaseSelectInfo dismissal latch and pending neutral-base candidate

### Game+0x3818 is the mirrored TextWindow touch-end latch

The Game embeds Scene::BaseSelectInfo at Game+0x37BC. Its TextWindow subobject begins at BaseSelectInfo+0x04. Therefore BaseSelectInfo+0x5C aliases Game+0x3818, while BaseSelectInfo+0x58 aliases TextWindow+0x54.

| Native operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Game C2 constructs BaseSelectInfo at Game+0x37BC | 0x3262C–0x3263C | 0x3370C (BaseSelectInfo constructor) |
| BaseSelectInfo::show() entry | 0xAE1E8 | 0xAFC28 |
| show() resets BaseSelectInfo+0x5C | 0xAE1F8 | 0xAFC38 |
| show() calls Text::getSystemText(kSelectHeadBase) | 0xAE204 | 0xAFC44 |
| show() calls TextWindow::show(text,false) | 0xAE214 | 0xAFC54 |
| TextWindow::show() resets TextWindow+0x54 | 0xDB89C | 0xDD630 |
| TextWindow::touchEnd() sets TextWindow+0x54 = 1 | 0xDB48C | 0xDD220 |
| TextWindow::update() | 0xDB444 (empty return) | 0xDD1D8 (empty return) |
| BaseSelectInfo::update() copies TextWindow+0x54 to BaseSelectInfo+0x5C | 0xAE248–0xAE24C | 0xAFC88–0xAFC8C |
| Game::updateBaseSelectInfo() reads Game+0x3818 | 0x1517C | 0x15C4C |
| updateBaseSelectInfo() clears Game+A7DC to -1 and advances to process 6 | 0x15194–0x151A0 | 0x15C68–0x15C70 |

The CFString reference resolves to kSelectHeadBase. The retained English.lproj/System.strings value is: **“Choose your headquarters. (From among the neutral bases.)”**

Confirmed behavior: show() resets the latch; TextWindow touchEnd sets it; BaseSelectInfo::update mirrors it; Game process 5 observes it, clears the pending A7DC candidate to -1, then advances to process 6. Thus Game+0x3818 is not an independent timer/counter. It is the copied TextWindow touch-end latch that dismisses the neutral-headquarters prompt.

### Game+0xA7DC is the pending neutral-base candidate index

Game::drawUseBase() reads Game+A7DC for its selection marker except while process 16, where it reads the separate Game+A888 field. The singleTapEndSelectHeadBase(CGPoint const&) path obtains a BASE_DATA index from the tapped point and compares it with the current A7DC candidate:

- If the tapped BASE_DATA index equals the already stored A7DC candidate, it calls selectPlayerHeadBase(index).
- Otherwise it accepts a new candidate only when the BASE_DATA owner word at +0x04 is -1 (neutral) and the raw first word at +0x00 is zero; it stores that index in Game+A7DC and plays SE5.
- Game::updateBaseSelectInfo() resets A7DC to -1 after the embedded TextWindow's touch-end latch is observed.

Paired evidence:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Game::drawUseBase() entry; selects A7DC except process 16 | 0x16DF4–0x16E1C | 0x1797C–0x179A4 (A7DC literal at 0x17B0C) |
| singleTapEndSelectHeadBase() entry | 0x2D9A4 | 0x2E940 |
| derive candidate from point via getBaseIndex() | 0x2DA34 | corresponding call in the same routine |
| compare candidate with A7DC / decide select vs new candidate | 0x2DAA0–0x2DAB4 | 0x2EA34–0x2EA50 |
| store accepted neutral candidate in A7DC | 0x2DB58 | 0x2EAF4 |
| play SE5 after candidate store | 0x2DB60 | 0x2EAFC |
| selectPlayerHeadBase(int) entry | 0x2D8C8 | 0x2E85C |

selectPlayerHeadBase() copies the selected base's soldier/dispatch data and calls SetBaseUser(candidateIndex, activeState) (ARMv7 0x2D964; ARMv6 0x2E8F8). The paired singleTapEndSelectHeadBase body also rereads A7DC at several points while resolving the current candidate.

### A7DC initialization and persistence boundary

**Open — initial value:** the paired Game constructor bodies were checked for explicit writes to offset +0xA7DC; none was found. The identified constructor bulk fills cover [Game+0xA830, Game+0xA844) and [Game+0xA854, Game+0xA87C), neither of which overlaps A7DC. Do not assume a constructor sentinel of -1 merely because process-5 dismissal later writes -1. The initial bit pattern/source remains Open, including any unidentified alias or allocator-derived value.

**Confirmed limited save/load finding:** A7DC is not one of the mapped first 47 Game scalar-prefix words in GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md. The saved prefix maps A7E0, A844, A7EC, A7F0, A7F4, A7E8, A7F8, A7FC, A850 and the other enumerated fields, but not A7DC. The copied BASE_DATA and ARMY_DATA source spans also do not cover Game+A7DC. This establishes that A7DC is absent from the known mapped suspend fields/ranges; it is not a claim that every possible indirect writer or undocumented serializer path has been disproven.

### Confirmed / Open summary

- **Confirmed:** A7DC holds the pending/highlighted neutral-base candidate index consumed by drawUseBase and singleTapEndSelectHeadBase.
- **Confirmed:** process-5 TextWindow dismissal mirrors its touch-end latch through Game+3818; then A7DC is cleared and process 6 begins.
- **Confirmed:** a candidate is committed through selectPlayerHeadBase → SetBaseUser only when the candidate index matches the stored A7DC value.
- **Open:** initial A7DC value before the first candidate; any generic/indirect alias writes not in the identified paths; whether its exclusion from mapped suspend payload is intentional or merely transient state.

## Confirmed: process-6 input defers head-base selection as a single tap

### Touch-end records the candidate point and arms a deferred tap

Game::touchEndSelectHeadBase(CGPoint,CGPoint,int) entries are ARMv7 0x13E44 and ARMv6 0x148B8. Both slices set byte Game+0xA638 to 1, copy the two incoming CGPoint values to Game+0xA628 and Game+0xA62C, check the existing A684/A681 gates, and use Game+0xA6A8 as the pending-tap counter.

- If no tap is pending (A6A8 < 0), touch-end initializes the counter to zero.
- If a tap is already pending but its count is still below getDoubleTapDuration(), touch-end resets the counter to -1 and routes to doubleTapEnd() (map zoom).
- Otherwise the normal selection remains deferred to updateBaseSelect().

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| touchEndSelectHeadBase entry | 0x13E44 | 0x148B8 |
| set Game+0xA638 = 1 | 0x13E64 | 0x148DC |
| write stored points Game+0xA628/+0xA62C | 0x13E6C–0x13E8C | 0x148D8–0x14900 |
| pending-tap counter read | 0x13EBC | 0x1492C–0x14930 |
| quick double-tap path resets -1 and calls doubleTapEnd | 0x13EE8–0x13EF8 | 0x14958–0x1496C |

### Process 6 expires the tap and calls the head-base action

Game::updateBaseSelect() is the process-6 update handler (entries ARMv7 0x2DE50 / ARMv6 0x2EDF4). It increments Game+0xA6A8 while nonnegative, obtains getDoubleTapDuration(), compares the counter as float, and proceeds only when it is strictly greater than the threshold. It resets A6A8 to -1, copies the saved point from Game+0xA628/+0xA62C and calls singleTapEndSelectHeadBase().

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| process-6 updater entry | 0x2DE50 | 0x2EDF4 |
| A6A8 read/increment | 0x2DE7C–0x2DE88 | 0x2EE20–0x2EE2C |
| getDoubleTapDuration call | 0x2DE98 | 0x2EE40 |
| strict greater-than test | 0x2DEA4–0x2DEAC | 0x2EE44–0x2EE50 |
| reset A6A8 to -1 | 0x2DED0 | 0x2EE70 |
| call singleTapEndSelectHeadBase | 0x2DEE0 | 0x2EE84 |

The complete direct-BL caller set for singleTapEndSelectHeadBase contains exactly one callsite per slice: this updateBaseSelect() call. This matches process-6 touch routing: Begin records the points, Move/End use dedicated head-base handlers, and the deferred process update invokes the action when the tap window expires.

**Terminology correction:** confirming a pending neutral-base candidate is not the quick double-tap path. A quick second release before the adaptive threshold takes doubleTapEnd() and zooms. Candidate creation and confirmation occur on separate deferred single-tap expirations: one expiration stores/highlights A7DC; a later independent single-tap expiration on the same base matches A7DC and commits it.

## Confirmed: candidate commit transfers neutral garrison, then changes owner

Game::selectPlayerHeadBase(int) entries are ARMv7 0x2D8C8 and ARMv6 0x2E85C. It uses active state Game+0xA7E8 and the selected BASE_DATA row:

1. Copy neutral soldier slot BASE_DATA+0x18 into the active state's soldier slot BASE_DATA+0x08+4*activeState (ARMv7 0x2D90C–0x2D914; ARMv6 0x2E8A0–0x2E8A8).
2. Copy the active-state soldier amount into its matching dispatch-pool slot BASE_DATA+0x8C+4*activeState (ARMv7 0x2D938–0x2D948; ARMv6 0x2E8CC–0x2E8DC).
3. Clear the neutral soldier slot BASE_DATA+0x18 to zero (ARMv7 0x2D958; ARMv6 0x2E8EC).
4. Call the flat-index adapter SetBaseUser(baseIndex,activeState) (ARMv7 0x2D964; ARMv6 0x2E8F8). Adapter entries are V7 0x2D890 / V6 0x2E824; it computes y=baseIndex/10, x=baseIndex-y*10, then tail-branches to SetBaseUser(x,y,newOwner) (V7 0x2CE2C / V6 0x2DDA4).
5. Store baseIndex in active STATE_DATA+0x04 (ARMv7 0x2D97C; ARMv6 0x2E910) and Game+0xA624 (ARMv7 0x2D984; ARMv6 0x2E918).

The selected candidate was admitted only when BASE_DATA+0x04 was -1 and raw type BASE_DATA+0x00 was 0. For this neutral type-0 transfer, SetBaseUser takes its owner-changed path and requests EventCheck(4,5,newOwner,0). Its PopupSetIn branch is limited to raw types 1–6, so PopupSetIn is not requested for this type-0 candidate. The remaining counter, Shield, ownership and sorted-base behavior belongs to the shared SetBaseUser body described in GAME_BASE_OWNERSHIP_TRANSITION_NOTES.md and GAME_BASE_OWNERSHIP_TRANSITIONS_NOTES.md; do not duplicate or simplify that common routine here.

### Mode-specific continuation after head-base commit

- If Game+0xA7E4 == 1 (Free Map), singleTapEndSelectHeadBase calls toStartAnimation() (ARMv7 0x2DAD0; ARMv6 0x2EA6C).
- If Game+0xA7E4 == 5 (Network), selectPlayerHeadBase calls sendHeadBase() (ARMv7 0x2D998; ARMv6 0x2E92C); the caller then shows the WaitBaseSelect TextWindow and changes to process 7 (ARMv7 0x2DA98–0x2DB08; ARMv6 0x2EA98–0x2EAA4).
- WaitBaseSelect::show() obtains text via Text::Network::getText() and displays it with TextWindow::show(text,false). The visible resource key/text and actual network packet semantics of sendHeadBase() are not established by this callsite alone. In the inspected sendHeadBase body, the only non-array operation is Network::Session::instance(); do not claim that this body itself proves a packet was transmitted.

## Game+A624 initial value: architecture-specific constructor difference and common GameSceneInit seed

Game+A624 must not be conflated with the separate pending-candidate field Game+A7DC.

### Confirmed ARMv7 constructor store

ARMv7 `Scene::Game::Game()` reaches its initialization block at 0x3399C–0x339D8:

- `0x3399C`: `mov r0,#1`.
- `0x339A0`: `movw r1,#0xA624`.
- `0x339B4`: `sub r2,lr,#1`; the prior `0x3398C` sets `lr=0`, so r2 is -1.
- `0x339D4`: `str r2,[r9,r1]`, where r9 is the Game object.

Therefore the ARMv7 C2 constructor explicitly initializes Game+A624 to -1.

### ARMv6 constructor comparison

The paired ARMv6 `Scene::Game::Game()` body was checked from its C2 entry through its epilogue. It does not contain the corresponding `movw #0xA624` / direct store. Its identified constructor bulk initialization includes other, non-overlapping ranges (including the separately documented fills near Game+0xA830..0xA844); no identified fill spans A624. Thus an ARMv6 constructor value of -1 is **not confirmed**. Do not copy the ARMv7 constructor result to ARMv6 by assumption.

### Both architectures overwrite A624 in GameSceneInit before process 2

`GameSceneInit()` calls `initBase()` and `WarInfo::init()`, initializes the scene/camera fields, then reads `STATE_DATA[0]+0x04` and copies that value into Game+A624 before `setDialogMode(0)` and `setProcess(2)`:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Boost array access for STATE_DATA[0] | `0x38110` | `0x3927C` |
| load `STATE_DATA[0]+0x04` | `0x3811C` | `0x39288` |
| store Game+A624 | `0x38124` | `0x39290` (destination literal `0xA624` at `0x392C0`) |
| set process 2 | `0x38134` | `0x392A0` |

Both slices therefore establish A624 from the first STATE_DATA record before entering the Game's normal FadeIn process. ARMv7 has the additional earlier -1 constructor sentinel; ARMv6's pre-GameSceneInit bit pattern remains Open. The later GameSceneInit write is confirmed in both.

### Consequence for the field audit

- **Confirmed:** Game+A624 is the current head-base / base-selection index consumed by `drawUseBase()` and `updateItemCursor()`; `GameSceneInit()` seeds it from STATE_DATA[0]+0x04; `selectPlayerHeadBase()` and accepted owned-base selection paths can update it.
- **Confirmed:** only ARMv7's inspected Game C2 constructor provides an explicit -1 sentinel before GameSceneInit.
- **Open:** ARMv6 A624's pre-GameSceneInit value; any indirect/bulk constructor alias outside the identified write ranges; complete A624 consumer provenance in longTap/item-cursor paths.
- Do not use A624's ARMv7 sentinel to infer an initial value for A7DC. They are distinct fields with different evidence.

## Confirmed: Free Map head-base selection starts `b_start_001.yas` and enters process 8

`Game::toStartAnimation()` is the common native entry reached after the first or resumed Free Map head-base selection. The resource target and call sequence are independently resolved from the ARMv6 and ARMv7 PC-relative references.

### Exact YAS filename in both executable slices

| Slice | PC-relative load / literal | add-to-PC instruction | Computed string VA |
|---|---|---|---|
| ARMv7 | LDR at `0x151CC`; literal at `0x15214` = `0x000E186C` | `0x151D4` | `0x000F6A48` |
| ARMv6 | LDR at `0x15CA0`; literal at `0x15CF0` = `0x000E2D90` | `0x15CB0` | `0x000F8A48` |

Both string VAs resolve in the corresponding Mach-O slice to the exact NUL-terminated filename **`b_start_001.yas`**. The original archive contains `English.lproj/b_start_001.yas` (3,512 bytes; SHA-256 `aea5f617de9ddabb526a169561c18c34bd81a7a8a99ad8d70f97f9eadbf24d62`) and `English.lproj/b_start_001.png` (17,674 bytes; SHA-256 `3c3245837f8b76e9917f690cecdd92e77423e4acd9eff12428db4251563df0e5`). The PNG header is Apple CgBI, 256×128, RGBA; it was not treated as an ordinary desktop PNG.

The YAS parser validates the file exactly: version field 1, 39 frames, 2 name slots (`name[0]` empty and `name[1]` = `b_start_001.png`), 58 texture records, 312 frame references, and a single frame-duration value of 1. Parser result: Validation OK. This is static resource/metadata validation, not proof of a live GPU upload.

### Exact `toStartAnimation()` sequence

The animation object is embedded at `Game+0x45DC` (`0x4500 + 0xDC`). Both slices execute the same sequence:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `toStartAnimation()` entry | `0x151A4` | `0x15C7C` |
| compare `Game+0xA7E4` with Free Map selector 1 | `0x151B8` | `0x15C90` |
| conditional `Script::RunStartScript()` | `0x151C4` | `0x15C9C` |
| `yas::Animation::open("b_start_001.yas")` | `0x151DC` | `0x15CB4` |
| `yas::Animation::loadTexture(nullptr)` | `0x151E8` | `0x15CC0` |
| `yas::Animation::setVisible(true)` | `0x151F4` | `0x15CCC` |
| `yas::Animation::play(1)` | `0x15200` | `0x15CD8` |
| `Game::setProcess(8)` | `0x15210` | `0x15CE8` |

`RunStartScript()` is called only when `Game+0xA7E4 == 1`; other modes skip it but still open/play the same YAS. In the Free Map path, Script::RunStartScript checks Script `+0x118`; when the pending ID is not -1 it calls `ReserveScript(id)`, clears `+0x118` to -1, and sets Script byte `+0xB48` to 1. Entries: ARMv7 `0x70CD0` (reserve `0x70CE8`, clear `0x70CF0`, set byte `0x70CFC`); ARMv6 `0x724FC` (reserve `0x72514`, clear `0x7251C`, set byte `0x72528`).

### Process 8 is an animation-only gate before process 9

GameScene checks process 8 before the ordinary `Script::EventCtrl()` / `Script::isRun()` path and dispatches directly to `updateStartAnimation()`. Thus the Free Map pending Script entry has been reserved, but EventCtrl does not advance it during the start animation.

`updateStartAnimation()` uses the same embedded Animation at Game `+0x45DC`:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `updateStartAnimation()` entry | `0x17038` | `0x17BD8` |
| `Animation::isPlayEnd()` | `0x17050` | `0x17BF0` |
| unfinished path: `Animation::update()` | `0x170B8` | `0x17C58` |
| completed path: `Animation::disposeTexture()` | `0x17060` | `0x17C00` |
| set Game process 9 | `0x1706C` | `0x17C0C` |
| reset Game `+0xA6A8` to -1 | `0x1707C` | `0x17C1C` |
| call `Game::playBgm(3)` | `0x17084` | `0x17C24` |

After setting process 9, an additional network-only branch checks `Game+0xA7E4 == 5`; when `Game::isHost()` is false it calls `sendFrameRateData()` (ARMv7 `0x170AC`, ARMv6 `0x17C4C`). It does not alter the Free Map selector-1 route.

The process-8 GameScene early dispatch bypasses EventCtrl/isRun for the entire animation. After `isPlayEnd()` becomes true, the current updateStartAnimation invocation disposes the YAS texture and changes the process to 9, then returns. The timing of the previously reserved Free Map Script event is map-path dependent; see the immediately following type-0/type-1 ordering section. The ordinary process-9 switch tail is ARMv7 `0x38914` / ARMv6 `0x39AD8`, dispatching `updateGamePlay()`.

### Confirmed / Open

- **Confirmed:** Free Map selector 1 uses `b_start_001.yas`; both ARM slices resolve the same filename and identical open/loadTexture(null)/visible/play/process8 ordering.
- **Confirmed:** the retained YAS resource has 39 validated frames and one referenced PNG name `b_start_001.png`; every frame duration is 1. No wall-clock duration is inferred.
- **Confirmed:** Free Map RunStartScript reserves the deferred Script ID before process 8; process 8 bypasses EventCtrl/isRun; animation completion sets process 9, where the deferred script gets its next EventCtrl opportunity.
- **Open:** live Animation::open success, CgBI texture upload success, actual frame presentation, and runtime seconds elapsed are not evidenced by static code/resource parsing alone.

## Confirmed: actual Free Map type-0/type-1 ordering for map IDs 29–36

The freemap.dat event descriptors were parsed from the original archive (SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`). The 40 parser sections are 1-based; Game map ID = section number - 1. Each type-1 descriptor in this range has descriptor +6 = 0 and +7 = 0, so IsEventAppear() takes its unconditional-success branch.

| Game map ID | DAT section | Immediate type-0 index | Deferred type-1 index (+0x118) | Type-1 command count | First opcode |
|---:|---:|---:|---:|---:|---:|
| 29 | 30 | 1 | 0 | 38 | 37 |
| 30 | 31 | 1 | 2 | 31 | 37 |
| 31 | 32 | 2 | 1 | 42 | 7 |
| 32 | 33 | 0 | 1 | 29 | 37 |
| 33 | 34 | 0 | 1 | 36 | 37 |
| 34 | 35 | 0 | 1 | 45 | 37 |
| **35** | **36** | **none** | **5** | **27** | **37** |
| 36 | 37 | 0 | 1 | 34 | 37 |
| **37** | **38** | **none** | **4** | **3** | **28** |

### Correction to the process-8 Script timing statement

It is not generally true that the deferred Free Map type-1 event waits until after b_start_001.yas for its first EventCtrl opportunity. The mask-selected maps and map-35 exception use different call paths:

- **Map IDs 29–34 and 36:** updateMapView() directly calls RunStartScript() at ARMv7 0x17288 / ARMv6 0x17E38 while selecting process 1, before the later updatePreEvent() → toStartAnimation() path. Each section contains one type-0 record and one type-1 record. EventDataInit immediately reserves the type-0 index; the type-1 index stays in Script+0x118. The MapView RunStartScript call appends that deferred index behind the already-active type-0 event. The normal GameScene EventCtrl/isRun gate therefore drains type 0 and then type 1 before process 1 can proceed to toStartAnimation(). The subsequent RunStartScript call inside toStartAnimation() sees +0x118 already cleared; it still sets Script+0xB48 to 1, but does not reserve a second type-1 event. The YAS therefore plays after these startup events have completed.
- **Map ID 35:** section 36 has no type-0 event, and its sole type-1 descriptor is event index 5. The 0xBF mask prevents the MapView direct RunStartScript path; updatePreEvent selects BaseSelectInfo/process 5. After the player chooses a neutral headquarters, toStartAnimation() is the first RunStartScript caller for this fresh-map path. It reserves event 5, then enters process 8. Process 8 bypasses EventCtrl/isRun until the YAS ends; the next GameScene invocation is the first EventCtrl opportunity for event 5.
- **Map ID 37:** section 38 has no type-0 event; its sole type-1 descriptor is event index4 and descriptor +6=0. EventDataInit stores 4 in Script+0x118. The first MapView mask (0xBF over mapID−29) excludes mapID37; the fallback path first requests BGM3, then checks bit `(mapID−10)` in mask `0x2A06FFC3`. For mapID37 the tested bit is27 (`0x08000000`), which is set, so updateMapView selects process1 and calls RunStartScript (ARMv7 `0x17288`, ARMv6 `0x17E38`). RunStartScript reserves event4 and clears +0x118. This is a separate mask route from Map IDs29–36; actual runtime continuation-byte/mode values remain conditions, not observed live state.

Thus the previous statement that the next post-YAS GameScene update processes the reserved Free Map event applies to the **map-35 route**, not to the 29–34/36 mask-selected route. The type-0/type-1 queue ordering is native: type 0 calls ReserveScript during EventDataInit; type 1 is stored in the separate single pending slot and only later passed to ReserveScript by RunStartScript.

### Map ID 35: first deferred Script command

The sole type-1 descriptor is event index 5 (30-byte descriptor begins `08 01 0D 00 01 01 ...`; descriptor byte +6 is zero). Its first nested command is:

- opcode marker: `37` = Script::ifScript;
- command payload: `05 00 07 00 00 00`;
- category (+1): 5;
- BE16 branch target (+2..+3): 7;
- condition operands (+4,+5): index 0, expected value 0.

Opcode 37 passes category 5 into ConditionCheck; category 5 calls Scene::Game::isEntryState(index) and compares its result with the expected byte. Therefore this first command tests **isEntryState(0) == 0**. When true, ifScript branches to nested-command index 7 (the handler stores target-1 because ScriptFunc applies the shared +1 cursor increment); otherwise it proceeds to nested-command index 1. This is a confirmed condition/branch, not an assigned player-facing meaning for map 35.

The other mask-selected maps have the first opcodes shown in the table; their type-0 immediate event may be dispatched before the deferred type-1 event. Do not equate the type-1 event's first command with the first Script command overall on those maps.

### Confirmed / Open

- **Confirmed:** for IDs 29–34/36, the immediate type-0 reservation precedes the deferred type-1 reservation in the active Script queue; both can run before the YAS start animation.
- **Confirmed:** for ID35, the sole type-1 event index5 is released by toStartAnimation(), is held behind the process-8 animation gate, and first reaches EventCtrl after the YAS ends.
- **Confirmed:** map35 event5 starts with ifScript(category 5, target 7, isEntryState(0)==0).
- **Open:** the full semantics and user-visible purpose of the map35 nested command path after index 7; exact command-by-command behavior of the other map sections remains map-specific.
## Completed native event trace: Free Map ID 35 startup event and ID 29 immediate event

Original resource used for both traces: freemap.dat SHA-256 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089 (329,995 bytes). All section/event/nested-command data below was reparsed directly from this archive with the repository's inspect_map_pack.py, inspect_map_event_directory.py, and inspect_map_events.py wire layouts. Both native consumers are cross-checked against the paired ARMv6/ARMv7 notes in MAP_EVENT_NOTES.md.

### Map ID 35 — section 36, deferred type-1 event index 5

- File section bounds: [0x4707B, 0x490FE). Section size: 0x2083.
- Script event-count byte: section offset 0x1A36, value 8.
- Event index 5 descriptor: section offset 0x1C75 / file offset 0x48CF0.
- Descriptor bytes: 08010d000101000000000000000000000000000000000000000000000000.
- Event type = 1; appearance byte +6 = 0; nested command count = 27. The type-1 event is stored into Script+0x118 by EventDataInit and released by RunStartScript after the player selects a neutral HQ.

The complete 27-command record was parsed as:

| Index | Raw command bytes (marker + payload) | Native decode |
|---:|---|---|
| 0 | 25 05 00 07 00 00 00 | ifScript: category 5; target 7; isEntryState(0) == 0 |
| 1 | 25 02 00 03 00 00 00 | ifScript: category 2; target 3; GetItemCount(state 0,item 0) > 0 |
| 2 | 26 00 06 | gotoScript target 6 |
| 3 | 07 00 00 FF | itemScript(state 0,item 0,control -1) |
| 4 | 07 00 01 01 | itemScript(state 0,item 1,control +1) |
| 5 | 26 00 01 | gotoScript target 1 |
| 6 | 25 05 00 0D 01 00 00 | ifScript: category 5; target 13; isEntryState(1) == 0 |
| 7 | 25 02 00 09 01 00 00 | ifScript: category 2; target 9; GetItemCount(state 1,item 0) > 0 |
| 8 | 26 00 0C | gotoScript target 12 |
| 9 | 07 01 00 FF | itemScript(state 1,item 0,control -1) |
| 10 | 07 01 01 01 | itemScript(state 1,item 1,control +1) |
| 11 | 26 00 07 | gotoScript target 7 |
| 12 | 25 05 00 13 02 00 00 | ifScript: category 5; target 19; isEntryState(2) == 0 |
| 13 | 25 02 00 0F 02 00 00 | ifScript: category 2; target 15; GetItemCount(state 2,item 0) > 0 |
| 14 | 26 00 12 | gotoScript target 18 |
| 15 | 07 02 00 FF | itemScript(state 2,item 0,control -1) |
| 16 | 07 02 01 01 | itemScript(state 2,item 1,control +1) |
| 17 | 26 00 0D | gotoScript target 13 |
| 18 | 25 05 00 18 03 00 00 | ifScript: category 5; target 24; isEntryState(3) == 0 |
| 19 | 25 02 00 15 03 00 00 | ifScript: category 2; target 21; GetItemCount(state 3,item 0) > 0 |
| 20 | 26 00 18 | gotoScript target 24 |
| 21 | 07 03 00 FF | itemScript(state 3,item 0,control -1) |
| 22 | 07 03 01 01 | itemScript(state 3,item 1,control +1) |
| 23 | 26 00 13 | gotoScript target 19 |
| 24 | 1C 0A | waitScript(10) |
| 25 | 00 D9 5B 02 00 01 00 | messageScript; addEventText(2,217,0,0) |
| 26 | 1C 0A | waitScript(10) |

### Map ID 35 — reconstructed control flow and effect

Condition category 5 calls Game::isEntryState(index) and compares the result with the command's expected byte. Category 2 calls Game::getItemCount(stateIndex,itemCode) and is true only for a count strictly greater than the threshold byte (zero here). Opcode 37 stores target-1; opcode 38 stores target-1; the common ScriptFunc postamble increments the cursor, so the encoded targets in the table are the actual next nested-command indices.

The event implements four per-state inventory conversion loops:

1. Check isEntryState(0). If false, jump to command 6 and skip state 0. If true, while state 0 has at least one exact item value 0, itemScript removes one value 0 and inserts one value 1, then loops back to the count check.
2. Apply the same structure to state 1, commands 6–11.
3. Apply the same structure to state 2, commands 12–17.
4. Apply the same structure to state 3, commands 18–23.

The conversion is exact-value inventory mutation over each state's five STATE_DATA+0x28 slots; it is not a global count and it does not touch unentered states. ItemScript control -1 removes one matching item; control +1 inserts one of the specified value. The repeated strict count predicate ensures that every matching item 0 is converted to item 1 before moving to the next state.

After the four loops the event yields for 10 Script wait passes, adds EventText numeric tuple (field0=2, field1=217, field2=0, field3=0), then yields for another 10 passes. The opcode-0 argument order is independently confirmed by the native messageScript caller: addEventText(byte[+3],byte[+1],signed(byte[+6]),byte[+4]). This analysis intentionally keeps the message resource key numeric; the localized visible text is not assigned here.

The event has 27 nested commands and no explicit opcode-42 terminator. It ends at the native nested-command-list boundary after command 26; do not insert a synthetic ScriptFuncEnd into the parsed resource.

**Resume/startup relevance:** this event is deferred type 1, not the immediate type-0 event. For map ID 35 there is no type-0 descriptor, and the 0xBF routing sends the player through BaseSelectInfo. Only after neutral HQ selection does toStartAnimation() call RunStartScript, reserve event index 5, and enter process 8. EventCtrl cannot execute this conversion during process 8; the first eligible EventCtrl pass is after b_start_001.yas reaches isPlayEnd and Game switches to process 9.

### Map ID 29 — section 30, immediate type-0 event index 1

- File section bounds: [0x3BFAE, 0x3DBAC). Section size: 0x1BFE.
- Script event-count byte: section offset 0x161E, value 14.
- Event index 1 descriptor: section offset 0x1711 / file offset 0x3D6BF.
- Descriptor bytes: 010013000101000000000000000000000000000000000000000000000000.
- Event type = 0; appearance byte +6 = 0; nested command count = 6. EventDataInit immediately reserves event index 1 while iterating the descriptor list. The deferred type-1 event is event index 0 and is released later by RunStartScript, therefore event index 1 is queued/active before event index 0.

| Index | Raw command bytes (marker + payload) | Native decode |
|---:|---|---|
| 0 | 25 01 00 02 00 2B 02 | ifScript: category 1; target 2; EventFlag group 2, bit 43, operation 3 (check), expected clear |
| 1 | 23 01 00 05 | skipGoto: enable=1; configure Script+0x11C target 5 |
| 2 | 1F 02 | bgmPlayScript selector 2 |
| 3 | 02 00 6E C8 00 03 00 00 00 F0 F0 01 FF FF 00 00 00 00 00 | sentenceScript; handler consumes no payload bytes |
| 4 | 1C 0F | waitScript(15) |
| 5 | 2A | ScriptFuncEnd |

### Map ID 29 — reconstructed branch and effect

Command 0 calls ConditionCheck category 1. Its three operands are BE16 bit index 0x002B=43 and selector byte 0x02: low seven bits choose EventFlag group 2; high bit is zero, so the returned flag is compared against expected state 0. The native call is EventFlag(2,43,3), where operation 3 is read-only flopCheck. The bit is in Script group-2 storage (+0x38, word 1 bit 11); that group is also included in the SaveData::Skip direct_flag.dat snapshot, but operation 3 does not invoke the group-2 save tail.

- If group-2 bit 43 is clear, the condition is true and ifScript branches directly to nested-command index 2, bypassing skipGoto.
- If group-2 bit 43 is set, the condition is false and execution falls through to skipGoto, which stores enabled=1 and target 5 in Script+0x11C. This is a skip-target configuration, not an immediate goto.
- Command 2 requests BGM selector 2.
- Command 3 is sentenceScript. In Free Map selector 1 it skips the Story-only ending check. The handler increments Script+0x10C itself and returns 0; the common ScriptFunc postamble increments it again. Starting at command index 3, the double increment moves directly to index 5, so waitScript(15) at index 4 is not executed.
- Command 5 then calls ScriptFuncEnd and ends the immediate event.

Thus this type-0 event does not provide a 15-pass delay in Free Map ID 29, despite containing a waitScript(15) record. Its confirmed effects are the conditional skip-target write and the BGM selector-2 request; the flag's story/player-facing label and whether the skip target is consumed before/after this event ends remain Open.

Because the type-0 event is immediately reserved and runs before deferred type-1 event index 0 is released, it is the first Script controller work on map ID 29. This is the concrete event-order counterpart to map ID 35, whose only startup event is deferred type 1 and waits behind the start YAS gate.

### Finished scope and remaining Open items

- **Completed:** parsed and decoded all 27 nested commands of map ID 35 event 5; recovered all four state-gated conversion loops and the terminal wait/EventText/wait sequence.
- **Completed:** parsed and decoded all six nested commands of map ID 29 immediate event 1; resolved the group-2 bit-43 branch and the sentenceScript double-advance that bypasses the stored wait.
- **Open:** localized text behind map35 EventText tuple (2,217,0,0); user-facing semantic label of group-2 bit 43; downstream type-1 event index 0 on map29 after the immediate event; live runtime confirmation.


Detailed per-map startup event trace: see `docs/FREEMAP_STARTUP_EVENT_TRACE_NOTES.md`.
