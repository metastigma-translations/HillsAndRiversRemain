# Portability audit

## Application architecture

The binary shows a clear split:

1. **iOS shell** — Objective-C application delegate, UIKit lifecycle, EAGLView, StoreKit and reachability/network integration.
2. **Native game layer** — C++ namespaces and classes, including Scene:: and ipl::.
3. **Resource/data layer** — YAS animation/resource files, DAT map/scenario data, PNG assets and localized binary-plist dictionaries.
4. **Platform services** — OpenGL ES rendering, UIKit/CoreGraphics text and image handling, audio APIs, file bundle access, save data and online services.

The game logic is therefore not a UIKit-only application. A substantial C++ game implementation is embedded in the executable and can be reconstructed from its retained symbols and machine code.

## Linked frameworks and libraries

The ARMv7 executable links:

- Foundation
- UIKit
- OpenGLES
- QuartzCore
- AudioToolbox
- CoreGraphics
- OpenAL
- StoreKit
- SystemConfiguration
- CoreFoundation
- libstdc++.6
- libgcc_s.1
- libSystem
- libobjc

These are the original iOS dependencies, not proposed dependencies for the port.

## Retained Objective-C surface

The binary contains Objective-C metadata for:

- shogunAppDelegate
- EAGLView

The delegate handles app lifecycle, StoreKit transactions, product requests/restores, network reachability and game startup. EAGLView handles the OpenGL view lifecycle, framebuffer creation, rendering, touch input, accelerometer callbacks, suspend/resume and audio-related entry points.

These responsibilities should be replaced by portable application/platform adapters, not carried over as UIKit code.

## Native C++ code and symbol evidence

The binary preserves thousands of symbol records and many original source paths. The ARMv7 symbol metadata contains records for 151 distinct source files and 133 distinct header files under the original Classes tree. This is path/symbol metadata only; no source files are included.

Examples of gameplay methods retained in the symbol table:

- Scene::Game::turnEnd
- Scene::Game::SetArmyMove
- Scene::Game::BattleFunc
- Scene::Game::ComputerFunc
- Scene::Game::ComputerMoveHead
- Scene::Game::ComputerUseItem
- Scene::Game::LoadMapData
- Scene::Game::loadMapTexture
- Scene::Game::updateSeaRoute
- Scene::Game::SetGameEnd
- Scene::Game::createSaveData
- Scene::Game::loadSaveData

The method names suggest recoverable boundaries for turn processing, movement, battle resolution, computer AI, map loading, events, and save data. Actual behavior must be confirmed by examining the relevant ARM instructions and cross-references.

## Rendering and assets

### Confirmed by ARMv6/ARMv7 disassembly

- OpenGL ES is linked. The original ipl::Texture wrapper has separate UIImage/CoreGraphics and PVR v2 upload paths.
- The PVR v2 loader checks PVR!, accepts format bytes 24 and 25 on this path, maps them to RGBA PVRTC 2bpp/4bpp, infers a mip sequence from the declared compressed byte count, and uploads each level with glCompressedTexImage2D.
- Texture::loadPvr binds a GL texture and sets wrap S/T to GL_CLAMP_TO_EDGE; filtering is separate and writes the same supplied value to MAG_FILTER and MIN_FILTER.
- createTextureFromImage obtains CGImage dimensions, rasterizes to a four-byte-per-pixel bitmap buffer, uploads level 0 as RGBA/UNSIGNED_BYTE with glTexImage2D, and sets wrap S/T to GL_CLAMP_TO_EDGE.
- Texture::draw submits a two-component float UV array, a two-component float vertex array and a four-index GL_TRIANGLE_FAN. Two object bytes select UV permutation operations.
- The separate IntroductionText audit records per-line text rasterization/upload, gradation-board image loading, texture ownership, filtering and the whole-binary sampler-parameter audit.

Detailed instruction addresses, header offsets and disassembly scope are in [RENDERER_NATIVE_PATH_AUDIT.md](RENDERER_NATIVE_PATH_AUDIT.md), [PVR_TEXTURE_FORMAT_NOTES.md](PVR_TEXTURE_FORMAT_NOTES.md), and [STORY_INTRO_EVENT_ORDER_NOTES.md](STORY_INTRO_EVENT_ORDER_NOTES.md).

### Still open

- The trimmed app ZIP contains no PVR/PVRTC payload, so no production PVR asset or GPU upload has been validated.
- Only format codes 24/25 are proven for this PVRLoader routine; other possible resource paths are not ruled out.
- The CoreGraphics bitmap-info argument is observed as literal 8, but its symbolic meaning and resulting channel/alpha ordering have not been established here.
- Complete global renderer state and scene composition remain open: client-array enable/disable, projection/viewport, blend, scissor, culling, render targets, clear behavior and draw order.
- The full resource lifetime/sharing contract across all scene families is not closed.

A portable renderer should be chosen only after the remaining global state and scene-level draw order are documented. Do not choose an engine solely from the presence of OpenGL ES in the original binary.

## Audio

The archive intentionally contains no audio payloads. The binary still retains:

- ipl::BackGroundMusic
- ipl::SoundEffect
- AudioQueue callback/buffer methods
- OpenAL-related state and initialization symbols

Audio is not needed for the first resource and simulation milestones. Later, introduce a small audio adapter with a silent/null implementation for tests and desktop bring-up.

## StoreKit, network and online services

StoreKit purchase/restore and network/session symbols exist. Their exact role in unlocking maps, ranking or multiplayer needs to be audited.

For a portable release, separate:
- core offline game rules;
- optional online/network functionality;
- legacy purchases and downloadable content.

Do not silently emulate successful purchases or invent unavailable online services. First identify what content and progression are gated by those systems.

## Recommended portable boundaries

- **GameCore (C++):** map/state model, deterministic update loop, army movement, battles, AI, items, events, victory/defeat, save model.
- **Resource layer:** YAS/DAT/plist readers, a portable RGBA image decoder, the confirmed PVR v2 PVRTC subset/parser and an upload or decode backend, asset catalog.
- **Renderer:** scene drawing, texture management, text/layout and animation playback.
- **Input:** pointer/touch abstraction, drag, long-press, pinch/zoom, keyboard/gamepad mapping.
- **Platform adapter:** window/lifecycle, filesystem, preferences, save path, clock and controller support.
- **Optional services:** audio, online sessions, ranking and legacy purchase compatibility.

Keep simulation code independent from UIKit, Objective-C, OpenGL ES and platform-specific file APIs.


### Additional native renderer control-flow evidence — 2026-12-10

The following operations are now confirmed in both ARM slices and documented with addresses in docs/RENDERER_NATIVE_PATH_AUDIT.md:

- EAGLView creates an FBO/color renderbuffer pair, attaches the color renderbuffer, checks completeness and establishes a fixed 480×320 orthographic projection on success.
- Each drawView callback binds the drawable, sets the backing-size viewport, clears the color buffer, calls Manager update then Manager draw, and presents the color renderbuffer.
- Manager constructor sets ONE / ONE_MINUS_SRC_ALPHA blending, enables 2D texturing/blending and vertex/texture-coordinate client arrays, and selects opaque black as the clear color. Its destructor disables the matching capabilities and arrays.
- Manager::draw uses explicit gates and dispatches the active scene's virtual draw method. Scene::Game resets projection identity and then gates GameSceneDraw on +0xABC0 > 15.
- GameSceneDraw dispatches selectors 0..22 to native process-specific drawing routines. Game::DrawGamePlay's high-level sequence is recovered from map/base drawing through armies/animations and then HUD/UI.

This evidence closes the outer frame and major call-order path only. Per-helper state mutations, fade/effect geometry, scene composition beyond the primary Game path and device-side visual parity remain open.


## Direct GL import / clipping audit — 2026-12-10

A full call-site census of both retained Mach-O slices found 264 direct GL symbol-stub calls across 37 imported GL functions per slice, with exact agreement by API and containing function. There are 13 direct glClipPlanef calls and no direct glScissor import. The generic ipl clip helper uses clip planes 0 and 1; UI-specific callers generally set clip plane 0. Actual GL state is also modified inside Graphic::drawLine, Graphic::fillRect and Game::drawMap, so the Manager constructor baseline is not invariant across all draw calls.

See docs/RENDERER_NATIVE_PATH_AUDIT.md sections 16–19 for full direct-API counts, caller addresses and disassembly scope. The audit does not yet close every glEnable/glDisable argument, all helper restoration paths or exact visual parity.


## glEnable/glDisable and client-array argument classification — 2026-12-10

All 18 direct glEnable and 18 glDisable arguments have now been identified in both executable slices: GL_TEXTURE_2D (six enable/six disable), GL_BLEND (four/four), and GL_CLIP_PLANE0/1 (eight/eight). All 27 direct glEnableClientState and 27 glDisableClientState calls are classified as one Manager pair for GL_VERTEX_ARRAY, one Manager pair for GL_TEXTURE_COORD_ARRAY, and 25 GL_COLOR_ARRAY sites in other draw functions.

The caller list and path caveats (conditional ReplaceItem cleanup; separate NumberPicker/ChangeBaseUser branches) are in docs/RENDERER_NATIVE_PATH_AUDIT.md section 20. This is an argument-level audit and does not yet prove every state is restored on every return path.
