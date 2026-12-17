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

1. Preserve `this` and convert the incoming `GameStart(bool)` argument to an 8-bit value (`uxtb r6,r1)): ARMv7 `0x00037F24`; ARMv6 `0x00039078`.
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

