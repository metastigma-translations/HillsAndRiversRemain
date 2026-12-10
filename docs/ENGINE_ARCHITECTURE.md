# Engine architecture — implementation baseline

## Reference project

The project owner supplied CRO-U-metastigma-0.7.4 as an architectural example:
https://github.com/metastigma-translations/CRO-U-metastigma-0.7.4

Its useful patterns are:
- a C++17 game/core library separated from the application entry point;
- SDL3 as the cross-platform window, input, audio and filesystem boundary;
- renderer logic separated from graphics-device implementations through a virtual render-device interface;
- platform lifecycle and interrupted-input handling isolated into small, directly testable components;
- event scripts driven by an explicit runner/host boundary rather than direct platform calls from the interpreter.

CRO-U is a different game and its native game rules, scene classes, resource tables, timing assumptions and gameplay implementation are not transferable to Hills and Rivers Remain. The reference repository is GPL-2.0. This implementation uses its architecture as a design reference; no CRO-U source file or code fragment has been copied into this repository.

## Rules specific to Hills and Rivers Remain

The engine must follow the recovered ARMv6/ARMv7 control flow, not CRO-U's frame scheduler.

- EAGLView::drawView invokes Manager::update() and then Manager::draw().
- Scene::Game::update() enters GameScene() only when signed Game +0xABC0 > 15; otherwise it calls loadMapTexture().
- Inside GameScene(), updateFlagAnimation() precedes updateDialog(). A nonzero dialog result blocks the process switch except when Game +0xA7E4 == 5.
- Process 8 runs updateStartAnimation() and bypasses both Script::EventCtrl() and Script::isRun().
- Other processes run EventCtrl() before isRun(). A running script blocks the selected process except process 20.
- The switch dispatches process selectors 0..22. setProcess(int) accepts 0..23, so 23 is an observed setter/switch mismatch, not a 24th handler.
- The callback trace proves one Game update per drawView callback, but not a fixed callback frequency. No fixed 20 Hz simulation clock is introduced.

See GAME_UPDATE_DISPATCH_NOTES.md for the full native evidence and caveats.

## First implemented engine slice

core/engine/game_engine_runtime.hpp adds a platform-neutral GameEngineRuntime:

- It owns the existing MapRouteRuntime, making the map/base/army/state projections available to registered process handlers.
- GameEngineHost is the adapter seam for flag animation, dialog control, map texture loading, start animation, script/event control and drawing. The interface contains no SDL, OpenGL, Vulkan or platform headers.
- A process handler is registered only when an implementation exists. Missing handlers return process_handler_missing; the runtime never treats an absent process as a successful no-op.
- setProcessSelector() preserves the native 0..23 setter range, while dispatch rejects values outside the 0..22 switch.
- runFrame() performs one Game update pass and then calls draw, including when a dialog or event script blocks the process switch.

The first slice intentionally does not claim to implement any of the 23 native process bodies, the outer Manager scene map, the Objective-C application shell, rendering, audio or storage. The raw Game +0xA690 counter is also not projected yet; its signed-range reset behavior is a separate detail and must be implemented from its exact semantics rather than approximated.

## Planned engine layers

1. **Game core:** process state, resource ownership, map/army/battle/event/save runtimes. No direct platform dependencies.
2. **Platform application:** SDL3 lifecycle, window, input, filesystem and audio-device adapters. Background/focus/touch cancellation must be tested separately from game rules.
3. **Rendering:** a logical game-renderer interface with a first backend that reproduces the original 2D/OpenGL ES presentation; other backends can be added without changing simulation code.
4. **Scene/process implementation:** implement the native process bodies in recovered order, beginning with the strategic map/gameplay path and the already-tested map, army and battle kernels.
5. **Application packaging:** desktop first, then Android with the same core and assets.

The renderer/backend decision remains open until the logical draw contract and original PVR texture handling are brought together. SDL3 is the selected platform-layer direction; it is not yet a dependency of the portable core.


## Verification

CI #1475 passed on main SHA `0ff4be715b8fed4d1eaa9dcf20f1549c5978a2ab`: 279 native test groups including 9 GameEngineRuntime groups, and 52 Python tests. Both jobs succeeded: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48626025920.


## SDL3 platform adapter — first shell

The optional CMake target hnr_sdl3_platform is the first actual platform implementation. Configure with -DHNR_BUILD_SDL3_PLATFORM=ON; SDL3 is found from the system or fetched at the pinned release-3.4.20 tag used by the supplied CRO-U reference. The adapter can be omitted from portable-core-only builds.

platform/sdl3/sdl3_application.hpp and .cpp provide:
- SDL window/application startup and orderly shutdown;
- keyboard, mouse, touch, gamepad, resize and focus-gained event translation into platform event records;
- background/foreground tracking through an SDL event watch;
- transient gesture cancellation on background, focus loss, minimization and cancelled touch;
- surface-restored notification before the next host frame;
- exactly one host frame callback per SDL iteration, with no fixed tick or FPS assumption.

The host owns the actual engine update/draw call and GPU renderer. The platform adapter does not invent an input-to-game action mapping: it forwards typed input records for the game layer to interpret. It also distinguishes operating-system gesture cancellation from the game's explicit army/Sally rollback action; a platform interruption must not synthesize cancelArmy.

Eight SDL event-mapping tests run without opening a window. CI builds the adapter against SDL3 and runs those tests in a separate job. Physical-device lifecycle, gamepad behavior and graphics-context restoration still require later device validation.


## SDL3 shell build verification

CI #1478 passed on main SHA `dcbc5da957d34493e6c05976192c7803d41bef84`: the SDL3 static dependency configured with normal Linux window support, the application adapter and event-test executable compiled/linked, and CTest passed 1/1. The other jobs passed 279 native test groups and 52 Python tests. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48628286230.

The SDL3 Linux CI job installs the development dependencies listed in the [official SDL3 Linux build guide](https://wiki.libsdl.org/SDL3/README-linux). This is a compile/link/event-mapping check; it is not a physical window, renderer or mobile lifecycle test.


## Native texture format and first renderer requirements

The original binary has separate UIImage and PVR texture paths. The PVR path is described in PVR_TEXTURE_FORMAT_NOTES.md and parsed by core/resources/pvr_texture.hpp. The parser recognizes the exact PVR v2 subset accepted by ARMv6/ARMv7, including the 24/25 RGBA PVRTC mapping and 16-level mip layout. It does not decode or upload pixels.

The original ipl::Texture::draw submits a textured four-vertex quad using client vertex/UV arrays and a four-index triangle fan. Therefore the minimum logical renderer surface is grounded enough to include texture upload/ownership, sampler filter/wrap, UV rectangle/flips and textured quads. Blend/projection/scissor/render-target behavior is not yet a closed contract, and the archive contains no PVR files with which to validate a production texture. Do not select or implement a graphics backend from the quad call alone.


## PVR parser verification

CI #1481 passed for main SHA `43f2769e30db9c193a81ed99c72dd51cb28c5dae`: 286 native groups including the seven synthetic PVR parser groups, 52 Python tests and the independent SDL3 build/CTest job all succeeded. PVR test fixture provenance remains synthetic; the trimmed archive contains no real PVR payloads.


## Renderer binary evidence checkpoint

ARMv6/ARMv7 disassembly now confirms the Texture resource and geometry primitives: legacy PVR v2 compressed uploads for the two accepted RGBA PVRTC codes, UIImage/CoreGraphics RGBA upload, separate min/mag filtering, CLAMP_TO_EDGE wrap on the two image loaders, and a four-vertex textured triangle fan. See docs/RENDERER_NATIVE_PATH_AUDIT.md for exact routine addresses and instruction-derived behavior.

This still does not close the renderer contract. The source ZIP has no production PVR files; the portable parser has only synthetic fixtures; the global projection/viewport/blend/scissor/render-target/clear and scene draw ordering are not yet reconstructed. Do not treat the upload and quad primitives as a completed graphics backend.


## Native frame and draw-order checkpoint

The original ARMv6 and ARMv7 binaries now have a paired instruction-level trace of the outer EAGL framebuffer/presentation path, Manager's global GL baseline and active-scene dispatch, the Game scene projection gate/process switch, and Game::DrawGamePlay's ordered map/army/overlay calls. The exact addresses and state constants are recorded in docs/RENDERER_NATIVE_PATH_AUDIT.md sections 10–15.

This closes the native outer-frame sequence and the principal Game draw call order, but not the complete renderer. Individual helper state changes, matrix/client-array restoration, fade effects, non-Game scene drawing and physical visual parity remain open. The next step is a whole-binary GL state call-site census before choosing or coding the renderer backend.


## Active engine integration task

The SDL3 Application and GameEngineRuntime currently exist as separate tested pieces. Their missing connection is now the active implementation task: a concrete GameApplicationHost adapter must forward neutral platform events and lifecycle callbacks to a game-side service and invoke GameEngineRuntime::runFrame once per application iteration. It must not import graphics APIs into core, invent input command mappings, or register placeholder process handlers. A headless integration test will pin one-frame/one-update/one-draw behavior and explicit missing-handler reporting.


## GameApplicationHost bridge compile/test status

GameApplicationHost now connects SDL3 ApplicationHost to the platform-neutral GameEngineRuntime. It delegates input/lifecycle callbacks to GamePlatformServices and calls runFrame exactly once for each host frame callback. Four strict-warning headless integration tests cover forwarding, lifecycle, frame count, update/draw order and missing process handlers. CI #1489 compiled the adapter and the existing SDL event tests passed, but CTest could not start the new test executable because it was not included in the explicit build target list. The workflow target list has been corrected; bridge verification remains pending until CTest runs 2/2.


## Outer ManagerRuntime

`core/engine/manager_runtime.hpp` now models the outer scene owner independently of SDL. It owns registered `ManagedScene` instances by shared pointer, keeps active and pending scene IDs, and provides separate update/draw methods plus a combined frame method. A `ManagerRuntimeHost` owns the native `startChangeScene` transition operation and `updateFps` service; after the transition callback returns, the pending ID is cleared, then the active scene is looked up and updated. Draw is gated by pause and a pending transition.

`core/engine/game_engine_scene.hpp` adapts the existing GameEngineRuntime into this outer scene table. It calls GameEngineRuntime::update and GameEngineRuntime::draw separately, leaving ManagerRuntime in control of the native outer ordering. No SDL or renderer types enter the core. Seven strict C++ test groups exercise scene ownership, update/draw ordering, pending transition and pause gates, missing scenes and the GameEngineScene bridge.


## ManagerRuntime CI verification

CI #1491 passed on main SHA `9fb670c50881a50a385397729ba496c3036e4e9e`: 286 native test groups, 52 Python tests and SDL3 CTest 2/2. The 7 ManagerRuntime tests verify scene ownership, transition callback/update order, draw suppression while pending, pause behavior, missing-scene reporting and GameEngineScene update/draw integration. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48643101576.

The next adapter task is to make GameApplicationHost dispatch through ManagerRuntime rather than directly through GameEngineRuntime, thereby composing the entire outer scene and inner GameScene loops.


## Full frame composition

GameApplicationHost now targets the outer ManagerRuntime. Its frame callback dispatches Manager::update, including transition handling, the active ManagedScene update and FPS update, followed by Manager::draw. A registered GameEngineScene routes those virtual scene operations into GameEngineRuntime::update and draw. This gives the intended ownership chain SDL3 → ManagerRuntime → GameEngineScene → GameEngineRuntime without adding SDL or rendering types to core.


## Full frame composition verification

CI #1493 verified the full SDL3 → ManagerRuntime → GameEngineScene → GameEngineRuntime update/draw route on code SHA `5ed2c56ba4dfd12b0f26a74162829894922f82ec`. All 286 native test groups and 52 Python tests passed; the SDL3 job built both test executables and CTest passed 2/2. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48643588411.

The next application layer is a top-level GameApplication owner. Concrete GameEngineHost, ManagerRuntimeHost and GamePlatformServices implementations remain injected; the owner must not provide empty-success stand-ins.


## Top-level GameApplication bootstrap

`platform/sdl3/game_application.hpp/.cpp` now owns the full application composition and lifetime: GameEngineRuntime → shared GameEngineScene → ManagerRuntime → GameApplicationHost → SDL3 Application. The caller supplies the game-scene ID, initial MapState, army-slot count and explicit service implementations. Construction registers/selects that initial Game scene without initializing SDL or opening a window. The owner exposes start/iterate/run/shutdown and read-only frame diagnostics. Three headless tests verify scene ownership, dispatch through Manager and explicit removal/missing-scene behavior.


## Initial Free Map resource bootstrap

`GameApplication::createFromFreeMapFile` connects the existing indexed DAT/resource layer to the engine owner. It uses `FreeMapScenario` to validate and own the 40-section `freemap.dat`, selects the supplied actual map ID, then calls `game::copyMapState` to create an owned snapshot. Only after successful resource/section copy does it create the GameApplication and register its initial GameEngineScene. Because copyMapState materializes opaque spans/tail bytes into MapState vectors, the runtime no longer borrows memory from the temporary resource loader. This initializes only the data already represented by MapState and BaseRuntimeState; terrain interpretation, full STATE_DATA, EventData, resource catalogue and all other native loader side effects remain separate tasks.


## Current application composition — CI #1497 verified

The current tested frame chain is:

`SDL3 Application` → `GameApplicationHost` → `ManagerRuntime::runFrame` → registered `GameEngineScene` → `GameEngineRuntime::update/draw`.

`GameApplication` is the top-level owner of the runtime, scene, Manager, host bridge and SDL application. `createFromFreeMapFile()` uses the existing 40-section `FreeMapScenario` loader and copies one selected actual map ID to an owning `MapState` before releasing the loader.

CI #1497 passed on main SHA `4caa050474179c0b2d5e65555a3b79a20361e443`: 293 native groups, 52 Python tests and SDL3 CTest 3/3. The CI build creates a static platform library plus three test executables.

This is not yet a production application binary. There is no `game_app` CMake executable target or application main; all three service interfaces remain injected/abstract; no production process handlers or renderer are registered. The five GameApplication factory tests use synthetic DAT fixture data. The implementation is a verified composition/bootstrap layer, not a playable game.


## Current session bootstrap — Free Map to initialized runtime projections

The optional SDL3 static target includes GameApplication. Its factory loads a selected actual section from the 40-section Free Map DAT, copies the native-decoded fields and opaque spans/tail into an owned MapState, then owns the composition:

FreeMapScenario → MapState → GameEngineRuntime → MapRouteRuntime → GameEngineScene → ManagerRuntime → GameApplicationHost → SDL3 Application.

The MapRouteRuntime constructor performs the map initialization already implemented in the core:
- StateDataRuntime receives the four signed head-base seeds at STATE_DATA +0x04. Team indices at +0x00 are copied from unsigned prefix bytes 7..10 only when Free Map control-flags byte 11 has bit 0x04 set. Field HQ +0x10 and +0x3C[8] remain unknown until a valid suspend record or runtime writer supplies them.
- BaseRuntimeState receives only each BASE_DATA row's decoded type, owner and neutral soldier slot. Shield, Cannon target, turn counter and battle fields are not synthesized.
- StateBaseTypeCounters scans occupied rows and counts only valid state/type pairs.
- SortedBaseData performs its initial update during MapRouteRuntime construction.

These are source-confirmed constructor effects. GameApplication factory tests assert the projections via the application-owned runtime and verify that the team indices remain unknown when bit 0x04 is absent. CI #1500 passed on code/test commit `a2b2e1c2654513d032b955d5363c3514edae3748`: 293 native groups, 52 Python tests and SDL3 CTest 3/3. Synthetic fixtures do not replace a production device-session validation.

## Production executable gate

The repository still has no CMake game_app target or production main.cpp. This remains intentional until concrete GameEngineHost, ManagerRuntimeHost and GamePlatformServices behavior and a renderer can be supplied from implemented game operations. The runtime must continue reporting missing process handlers rather than registering empty-success placeholders. The next implementation slice is the first native process whose body and dependencies are already ported; renderer/device work remains a separate unresolved requirement for a visible game.
