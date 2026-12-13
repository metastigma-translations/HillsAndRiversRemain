# CommonConfig::load — EAGLView startup callsite

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Original universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- ARMv6 and ARMv7 code slices were independently disassembled.

## Confirmed direct caller

`CommonConfig::load()` has one direct in-image BL callsite in each slice, both inside `-[EAGLView initWithCoder:]`:

| Role | ARMv7 | ARMv6 |
|---|---:|---:|
| `-[EAGLView initWithCoder:]` entry | `0x38C4` | `0x4130` |
| `Manager::init()` call | `0x3B60` | `0x43CC` |
| `Manager::setView(EAGLView*)` call | `0x3B70` | `0x43DC` |
| `SaveData::Orientation::instance()` | `0x3B74` | `0x43E0` |
| `SaveData::Orientation::load()` | `0x3B78` | `0x43E4` |
| `CommonConfig::instance()` | `0x3B7C` | `0x43E8` |
| **`CommonConfig::load()`** | **`0x3B80`** | **`0x43EC`** |

The paired method body entries are `EAGLView::initWithCoder` V7 `0x38C4` and V6 `0x4130`. The `CommonConfig::load()` call occurs after `Manager::init()`, `Manager::setView()`, and the separate `SaveData::Orientation::load()` call. It is not called by `Manager::init()` itself.

Immediately after the load call, the same initializer obtains the singleton again and reads its loaded fields: V7 `0x3B90` / V6 `0x43FC` reads `CommonConfig+0x04` (BGM Boolean) and copies it to the audio-enable global; V7 `0x3BB4` / V6 `0x4420` reads `CommonConfig+0x05` (SE Boolean) and copies it to the sound-effect enable global. The orientation-specific branch continues through `SaveData::Orientation` and is not conflated with those two audio fields.

## Direct-call census and scope

A complete search of the retained ARMv7 and ARMv6 `__TEXT,__text` disassemblies found one unique direct BL instruction targeting `CommonConfig::load()` in each slice: the two callsites above. The disassembly text view is repeated later in the generated listing; duplicates at the same VA were deduplicated.

**Confirmed:** `CommonConfig::load()` is part of `EAGLView` initialization in both architectures and executes after manager/view setup and the Orientation SaveData load. Its loaded BGM and SE fields are then consumed immediately by the initializer.

**Not claimed:** that `-[EAGLView initWithCoder:]` ran in a live device session during this analysis; runtime launch frequency; or any persistence semantics beyond the direct `NSUserDefaults` reads already documented in `COMMON_CONFIG_USER_DEFAULTS_PREFERENCE_NOTES.md`.

## Next bounded step

Trace the sole direct `CommonConfig::save()` callsite in `Scene::Config::touchEnd()` in both slices. Confirm its exact guard, the identity of the associated button from `createButton()`, and whether the save call is on the Back-button exit branch or another touch path. Then examine any other save routes only if a direct xref exists.