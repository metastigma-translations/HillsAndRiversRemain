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
