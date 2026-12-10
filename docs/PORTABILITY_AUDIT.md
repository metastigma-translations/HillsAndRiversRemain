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

Confirmed:

- OpenGL ES is linked.
- The native texture wrapper exposes load, loadPvr, bind, draw, UV/coordinate and filtering methods.
- A PVRLoader class exposes LoadFromFile, LoadFromMemory, Submit and buffer management methods.
- The game uses a custom Texture class and image/text texture creation helpers.
- The supplied PNG assets can support early UI/resource inspection.

Not yet confirmed:

- Whether all original PVR formats can be decoded with a single implementation.
- Whether YAS is exclusively animation data or a broader container.
- Exact texture pixel formats, compression modes, mipmap rules and UV conventions.
- The complete rendering order and blend/state requirements.

A portable renderer should be chosen only after those constraints are documented. Do not choose an engine solely from the presence of OpenGL ES in the original binary.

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
- **Resource layer:** YAS/DAT/plist readers, PNG and later PVR decoder, asset catalog.
- **Renderer:** scene drawing, texture management, text/layout and animation playback.
- **Input:** pointer/touch abstraction, drag, long-press, pinch/zoom, keyboard/gamepad mapping.
- **Platform adapter:** window/lifecycle, filesystem, preferences, save path, clock and controller support.
- **Optional services:** audio, online sessions, ranking and legacy purchase compatibility.

Keep simulation code independent from UIKit, Objective-C, OpenGL ES and platform-specific file APIs.
