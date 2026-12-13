# CommonConfig::save — Config Back-button caller

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Original universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- ARMv6 and ARMv7 were independently disassembled.

## Confirmed direct caller and guard

`CommonConfig::save() const` has one direct in-image BL caller per architecture, inside `Scene::Config::touchEnd(CGPoint,CGPoint,int)`:

| Role | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::Config::touchEnd` entry | `0x90250` | `0x91BD4` |
| `Control::Button::isDown()` on `Config+0x1BC` | `0x902D4` | `0x91C58` |
| `Control::Button::inRange(CGPoint)` on `Config+0x1BC` | `0x902EC` | `0x91C70` |
| set `Config+0x288 = 1` | `0x90300` | `0x91C84` |
| `Manager::playSe(26)` | `0x9030C` | `0x91C90` |
| `CommonConfig::instance()` | `0x90310` | `0x91C94` |
| **`CommonConfig::save()`** | **`0x90314`** | **`0x91C98`** |
| dispose `ipl::Texture` at `Config+0x04` | `0x90320` | `0x91CA4` |

The save path is guarded by both conditions:

1. `Control::Button::isDown()` returns nonzero for the button object at `this + 444` (`this + 0x1BC`).
2. `Control::Button::inRange()` returns nonzero for the touch point passed to `touchEnd`.

If either condition fails, control branches to the switch-handling path; it does not reach `CommonConfig::save()`.

## Identity of the saved button

`Scene::Config::createButton()` initializes the same `Config+0x1BC` button:

| Role | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::Config::createButton()` entry | `0x8FA40` | `0x913C0` |
| `Manager::getTexture(std::string const&)` | `0x8FAC8` | `0x91448` |
| store returned texture at `Config+0x1BC` | `0x8FAD4` | `0x91454` |
| `Control::Button::rect(CGRect)` on `Config+0x1BC` | `0x8FB5C` | `0x914DC` |
| set normal coordinate | `0x8FB8C` | `0x9150C` |
| set down coordinate | `0x8FBC0` | `0x91540` |

The filename passed through the method's PC-relative string construction and `std::string` constructor to `Manager::getTexture` is exactly `freemap_back_button.png` in both slices (C-string dump locations V7 `0xF63D0`, V6 `0xF83D0`). The returned texture is stored at `+0x1BC`, the same object on which `touchEnd` calls `isDown` and `inRange`. This identifies the saved path as the Config Back-button hit branch, not one of the three switches.

## Relationship to the three switch callbacks

The other branches in `Scene::Config::touchEnd` dispatch `Control::Switch::touchEnd` to the switch objects at `Config+0x210`, `Config+0x238` and `Config+0x260`. Their callbacks update `CommonConfig` fields and call `Manager::updateFixOrientation`, `Manager::updateSeEnable` or `Manager::updateBgmEnable` (and `updateVolume` where appropriate). Those switch callbacks do not directly call `CommonConfig::save()`.

Thus the native code separates immediate in-app effect propagation from preference saving: switch callbacks update the live managers; the sole direct save call occurs when the Back-button object is down and the touch is inside its bounds, just before the Config texture is disposed and the handler exits.

## Direct-call census and evidence boundary

A complete search of the retained ARMv7 and ARMv6 text disassemblies found one unique direct BL callsite targeting `CommonConfig::save()` per slice: V7 `0x90314`, V6 `0x91C98`. The disassembly text view is repeated elsewhere in the generated listing; duplicates at the same VA were deduplicated.

**Confirmed statically:** the caller, both hit-test guards, the `freemap_back_button.png` texture associated with the same `Control::Button` object, the call to `save()` and the subsequent texture disposal are all paired in ARMv6/ARMv7.

**Not claimed:** a live Back-button tap, an observed on-device preference write, a call to `NSUserDefaults synchronize`, or immediate disk persistence. The native evidence proves that the typed `NSUserDefaults` setters in `CommonConfig::save()` are invoked on this guarded Config Back-button path.
