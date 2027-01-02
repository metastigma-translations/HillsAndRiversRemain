# Settings.bundle preferences — CommonConfig NSUserDefaults mapping

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Original universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Universal ARMv7 and ARMv6 code slices were disassembled independently.
- `Info.plist`: 1,063 bytes, SHA-256 `7a440225f43c837ffcdc17175ae5daa5545347c77a5ec14e6a07ae44179deb2b`.
- `Info.plist` has no exact key or exact string-value match for `volume`, `bgm`, `se` or `fix_orientation` in its decoded XML-plist tree.

## Exact preference-key identities

| Key | ARMv7 C string | ARMv7 CFString | ARMv6 C string | ARMv6 CFString | Length |
|---|---:|---:|---:|---:|---:|
| `volume` | `0xF99B0` | `0x1031AC` | `0xFB9B0` | `0x1051AC` | 6 |
| `bgm` | `0xF99B8` | `0x1031BC` | `0xFB9B8` | `0x1051BC` | 3 |
| `se` | `0xF99BC` | `0x1031CC` | `0xFB9BC` | `0x1051CC` | 2 |
| `fix_orientation` | `0xF99C0` | `0x1031DC` | `0xFB9C0` | `0x1051DC` | 15 |

All four literals are present in each slice's `__TEXT,__cstring` and have corresponding `__cfstring` objects. These exact CFString objects are referenced from `CommonConfig` in both slices.

## Objective-C selectors

| Selector | ARMv7 `__objc_selrefs` | ARMv6 `__objc_selrefs` |
|---|---:|---:|
| `standardUserDefaults` | `0x10043C` | `0x10243C` |
| `dictionaryWithObjectsAndKeys:` | `0x100504` | `0x102504` |
| `numberWithBool:` | `0x100508` | `0x102508` |
| `setBool:forKey:` | `0x100624` | `0x102624` |
| `setFloat:forKey:` | `0x100628` | `0x102628` |
| `boolForKey:` | `0x10062C` | `0x10262C` |
| `floatForKey:` | `0x100630` | `0x102630` |
| `registerDefaults:` | `0x100634` | `0x102634` |
| `numberWithFloat:` | `0x100638` | `0x102638` |

## CommonConfig field layout and constructor defaults

`CommonConfig::CommonConfig()`:

| Role | ARMv7 | ARMv6 |
|---|---:|---:|
| Constructor body | `0xD30E0` | `0xD4DC8` |
| Float default store to `this+0x00` | `0xD30E8` | `0xD4DD0` |
| Boolean default store to `this+0x04` | `0xD30EC` | `0xD4DD4` |
| Boolean default store to `this+0x05` | `0xD30F0` | `0xD4DD8` |
| Boolean default store to `this+0x06` | `0xD30F4` | `0xD4DDC` |

The constructor stores float bit pattern `0x3F000000` (= `0.5f`) at `+0x00` and byte value `1` at each of `+0x04`, `+0x05`, and `+0x06`.

| CommonConfig offset | Typed value | Preference key |
|---:|---|---|
| `+0x00` | `float` volume | `volume` |
| `+0x04` | Boolean BGM enabled | `bgm` |
| `+0x05` | Boolean sound-effects enabled | `se` |
| `+0x06` | Boolean orientation fix | `fix_orientation` |

## Confirmed initialization and default registration

`CommonConfig::initialize() const` constructs a dictionary of `NSNumber` values paired with the four exact key CFStrings, then registers that dictionary with `NSUserDefaults`.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Function entry | `0xD31B0` | `0xD4E98` |
| `NSUserDefaults standardUserDefaults` | `0xD31D4` | `0xD4EBC` |
| `NSNumber numberWithFloat:` | `0xD322C` | `0xD4F14` |
| `NSNumber numberWithBool:` for BGM | `0xD3248` | `0xD4F30` |
| `NSNumber numberWithBool:` for SE | `0xD325C` | `0xD4F44` |
| `NSNumber numberWithBool:` for orientation | `0xD3278` | `0xD4F60` |
| `NSDictionary dictionaryWithObjectsAndKeys:` | `0xD32B8` | `0xD4FA0` |
| `NSUserDefaults registerDefaults:` | `0xD32C8` | `0xD4FB0` |

Exact key CFString address-materialization instructions in `initialize()`:

| Key | ARMv7 instruction | ARMv6 instruction |
|---|---:|---:|
| `volume` | `0xD3210` | `0xD4EF8` |
| `bgm` | `0xD3214` | `0xD4EFC` |
| `se` | `0xD3270` | `0xD4F58` |
| `fix_orientation` | `0xD328C` | `0xD4F70` |

This is explicit `NSUserDefaults` default registration for all four keys, not only a matching string literal.

## Confirmed load path

`CommonConfig::load()` calls `initialize()` first, then reads each value from `NSUserDefaults` using the typed key selector and stores it in the fields above.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Function entry | `0xD3308` | `0xD4FF0` |
| Call `initialize()` | `0xD3318` | `0xD5000` |
| `standardUserDefaults` | `0xD332C` | `0xD5014` |
| `floatForKey:` (`volume`) | `0xD3340` | `0xD5028` |
| `boolForKey:` (`bgm`) | `0xD3360` | `0xD5048` |
| `boolForKey:` (`se`) | `0xD3384` | `0xD506C` |
| `boolForKey:` (`fix_orientation`) | `0xD33A8` | `0xD5090` |

Exact key CFString address-materialization instructions in `load()`:

| Key | ARMv7 instruction | ARMv6 instruction |
|---|---:|---:|
| `volume` | `0xD3334` | `0xD501C` |
| `bgm` | `0xD3350` | `0xD5038` |
| `se` | `0xD3368` | `0xD5050` |
| `fix_orientation` | `0xD3390` | `0xD5078` |

After each read, `load()` stores the returned float or normalized Boolean to `CommonConfig +0x00/+0x04/+0x05/+0x06`. The Boolean results are normalized explicitly using `tst`, `moveq #0`, and `movne #1` before the field store.

## Confirmed save path

`CommonConfig::save() const` gets `NSUserDefaults standardUserDefaults` and sends the typed setters for the same four keys.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Function entry | `0xD3100` | `0xD4DE8` |
| `standardUserDefaults` | `0xD3120` | `0xD4E08` |
| `setFloat:forKey:` (`volume`) | `0xD3138` | `0xD4E20` |
| `setBool:forKey:` (`bgm`) | `0xD3158` | `0xD4E40` |
| `setBool:forKey:` (`se`) | `0xD3170` | `0xD4E58` |
| `setBool:forKey:` (`fix_orientation`) | `0xD3188` | `0xD4E70` |

Exact key CFString address-materialization instructions in `save()`:

| Key | ARMv7 instruction | ARMv6 instruction |
|---|---:|---:|
| `volume` | `0xD3128` | `0xD4E10` |
| `bgm` | `0xD314C` | `0xD4E34` |
| `se` | `0xD316C` | `0xD4E54` |
| `fix_orientation` | `0xD3184` | `0xD4E6C` |

The method sends the four setters; this note does not claim that a separate `synchronize` call occurs at each save.

## Native Config screen geometry and loose artwork

The original in-app `Scene::Config` is a separate 480×320 full-screen scene. It replaces the title movie while open; `sound_face.png` is the complete Config background, not a floating panel over the title animation. The Windows SDL3 implementation reads the original loose files from the expanded game directory beside the EXE:

- `sound_face.png` — full 480×320 Config background (`Scene::Config::drawBackground()`).
- `sound_seekbar.png` — volume slider artwork (`Scene::Config::createSlider()`).
- `English.lproj/sound_switch.png` — switch frame, ON/OFF labels and movable thumb atlas (`Scene::Config::createSwitch()`).
- `English.lproj/freemap_back_button.png` — two-state Return/Back button atlas, bound to `Config+0x1BC` and the guarded save path below.
- `English.lproj/Config.strings` — original labels and the two-line iPod-music advisory.

No ZIP is a runtime input. `resourceRoot` is the loose game resource directory beside the EXE; localized artwork and strings are under `English.lproj`. The Windows staging helper copies `Config.strings` alongside the other required localization resources.

Confirmed geometry from the original ARMv6/ARMv7 implementation:

| Element | Native geometry (x, y, w, h) | Evidence |
|---|---:|---|
| Volume slider | 225, 39, 238, 16 | `Scene::Config::createSlider()` |
| BGM switch hit box | 370, 74, 102, 37 | `Scene::Config::createSwitch()` + `Control::Switch::getTouchRect()` |
| SE switch hit box | 370, 172, 102, 37 | same |
| Orientation-lock switch hit box | 370, 225, 102, 37 | same |
| Back button | 382, 275, 90, 41 | `Scene::Config::createButton()` → `Control::Button::rect(CGRect)` |
| Switch knob drawing area | 64×27 | `Control::Switch::drawButton()` constants |
| Switch outer/touch area | 102×37 | `Control::Switch::drawFrame()` / `getTouchRect()` constants |

`Scene::Config::drawText()` places its labels at `(218,14)`, `(218,84)`, `(225,130)`, `(218,182)`, and `(218,235)`. The original English `Config.strings` dictionary supplies `Volume`, `Bgm`, `Priority`, `Se`, and `Rotate`; the Priority value contains the two-line notice about iPod playlist playback. The visual row order is Volume, BGM, the Priority advisory, SE, and Lock screen orientation. The Back artwork uses one 128×64 half of the 256×64 atlas and is drawn in the native 90×41 control rectangle. Windows remains landscape, so the orientation state is shown but cannot rotate the desktop viewport.

`Scene::Config` paired function entries: ARMv7 `createSlider 0x8F618`, `createSwitch 0x8F764`, `createButton 0x8FA40`, `drawText 0x8FDAC`, `drawBackground 0x8FE6C`; ARMv6 `0x90F98`, `0x910E4`, `0x913C0`, `0x9172C`, `0x917F0`, respectively.

## SDL3 Window display controls

The primary title window is created as resizable. The Story and Free Map windows use the resizable defaults in `ApplicationConfig`. `F11` and `Alt+Enter` toggle desktop fullscreen in both the title loop and the GameApplication loop. The title renderer retains its 480×320 logical presentation, so arbitrary window sizes and fullscreen aspect ratios are letterboxed rather than distorting the game canvas. Mouse and touch events are converted by `SDL_ConvertEventToRenderCoordinates()` before hit-testing, so the controls continue to line up with the pointer after the viewport changes.

## In-app Config scene and live Manager propagation

The separate in-game `Scene::Config` switch callbacks update `CommonConfig` fields and immediately call the corresponding `Manager` method(s):

| Callback | ARMv7 / ARMv6 entry | Field write V7 / V6 | Native update call V7 / V6 |
|---|---|---|---|
| `changeRotateSwitch(bool)` | `0x901E0 / 0x91B64` | `+0x06`: `0x901F0 / 0x91B74` | `Manager::updateFixOrientation`: `0x901F8 / 0x91B7C` |
| `changeSeSwitch(bool)` | `0x90200 / 0x91B84` | `+0x05`: `0x90210 / 0x91B94` | `Manager::updateSeEnable`: `0x90218 / 0x91B9C`; then updateVolume `0x90220 / 0x91BA4` |
| `changeBgmSwitch(bool)` | `0x90228 / 0x91BAC` | `+0x04`: `0x90238 / 0x91BBC` | `Manager::updateBgmEnable`: `0x90240 / 0x91BC4`; then updateVolume `0x90248 / 0x91BCC` |

Paired Manager method entries:

| Method | ARMv7 | ARMv6 |
|---|---:|---:|
| `Manager::updateFixOrientation()` | `0xDEF7C` | `0xE0D48` |
| `Manager::updateSeEnable()` | `0xDEFAC` | `0xE0D78` |
| `Manager::updateVolume()` | `0xDEFD0` | `0xE0D9C` |
| `Manager::updateBgmEnable()` | `0xDF144` | `0xE0F10` |

`updateVolume()` reads the `CommonConfig +0x00` float and passes it to `BackGroundMusic::setVolume(float)` (V7 `0xDEFF0`; V6 `0xE0DBC`). `updateSeEnable()` reads `+0x05` and copies the Boolean to the global sound-effect enable byte. `updateBgmEnable()` branches on `+0x04` and calls the background-music play/stop path. `updateFixOrientation()` reads `+0x06` and passes it to its Objective-C message path. This is the app's in-game Config scene; it is separate UI from the OS Settings.bundle preference pane.

## Lifecycle caller references

The only direct startup call to `CommonConfig::load()` is in `-[EAGLView initWithCoder:]`; see `COMMON_CONFIG_LOAD_STARTUP_CALLER_NOTES.md`. The only direct save call is on the Config Back-button hit path; see `COMMON_CONFIG_SAVE_BACK_BUTTON_CALLER_NOTES.md`.


## Evidence boundary and next step

**Confirmed statically:** the four Root.plist preference key names are present in both Mach-O slices; all four have exact C-string/CFString identities; `CommonConfig::initialize()` registers typed defaults through `NSUserDefaults`; `load()` reads all four with the matching typed selector; `save()` writes all four; the in-app Config scene updates the associated fields and Manager paths; Info.plist contains none of the four as an exact key/value.

**Open:** invocation/lifecycle callers of `CommonConfig::load()` and `CommonConfig::save()` have not yet been established from this bounded xref pass. No original-device Settings UI, preference-write callback, or live persistence test was captured. The note does not assume the OS Settings pane was opened.

Next bounded task: trace the callsites of `CommonConfig::load()` / `save()` and their ownership/lifecycle, then establish whether the in-app Config scene's UI changes are persisted by `save()` or only propagated live. Do not infer this from the existence of the method bodies.