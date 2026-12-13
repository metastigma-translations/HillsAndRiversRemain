# Save.strings key 4 — Items acquired count macro (source checkpoint)

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Resource: `Payload/国破れて山河.app/English.lproj/Save.strings`.
- File size: 201 bytes.
- Save.strings SHA-256: `6d4eb0704a8906811f8aba0312488664c63045aba8cc2ccb4fabe09a45d920a2`.
- Format: binary property list; five string entries.

## First independently confirmed fact

The exact resource entry is:

| Key | Exact value | Token bytes |
|---:|---|---|
| `4` | `Items acquired: [num]` | `[num]` = five ASCII bytes |

The other four source entries are:

| Key | Exact value |
|---:|---|
| `0` | `Save data so far?` |
| `1` | `Overwrite this saved data?` |
| `2` | `Continue without saving?` |
| `3` | `Proceed to the next stage?` |

This checkpoint records the original resource bytes and exact decoded value only. It does **not** yet assign a native caller, count argument, replacement function, or output sink to key 4.

## Next bounded native question

In ARMv6 and ARMv7, find the actual lookup for key `4` from the `Save` localization table; then trace the source of the integer passed to the `[num]` replacement and the final text/texture consumer. Keep this distinct from the already-documented `suspendSave/suspendLoad` serialization of STATE_DATA and Script vectors: those are persistence payload paths, not evidence that the `Save.strings` confirmation/count text is consumed.


## First confirmed native caller — Save::updateItemCount()

Paired ARMv6/ARMv7 disassembly identifies `Scene::Save::updateItemCount()` as a direct caller of `Text::getSaveText(4)`.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::Save::updateItemCount()` entry | `0xC1DBC` | `0xC38DC` |
| selected save-slot index read (`Save+0x36C`) | `0xC1DCC` | `0xC38EC` |
| selected `SaveData::StorySlot` lookup | `0xC1DF0` | `0xC3910` |
| item array base (`StorySlot+0x08`) | `0xC1DFC` | `0xC391C` |
| `Text::getSaveText(4)` call | `0xC1E78` | `0xC3998` |
| final `ipl::Texture::createText` call | `0xC1EDC` | `0xC39FC` |
| destination texture | `Save+0x184` | `Save+0x184` |

### Numeric argument owner

The method reads the currently selected `SaveData::StorySlot` using index `Save+0x36C` and obtains its five-integer item array at `StorySlot+0x08`. It builds the count in r4 as follows:

- item slot 0 contributes 1 when its value is not `-1`, otherwise 0;
- item slots 1, 2, 3 and 4 each contribute 1 when their value is not `-1`.

Thus the integer forwarded by this method is the number of occupied item entries in the selected StorySlot's five-slot item array, with `-1` treated as empty. This is a field-derived count, not the current save-slot number.

The count is loaded from r4 into r3 for the next Objective-C message send (V7 `0xC1E94`; V6 `0xC39B4`). The NSString returned by `Text::getSaveText(4)` is retained across the formatting/replacement sends and the result is passed to `ipl::Texture::createText` for `Save+0x184`.

**Confirmed at this checkpoint:** Save UI method → `Text::getSaveText(4)`; five-slot occupied-entry count as the numeric input; output texture sink. The concrete `localizedStringForKey:value:table:` arguments inside `Text::getSaveText`, the selector identities for the two intervening Objective-C sends, exact `[num]` replacement argument order, and any downstream draw consumer remain the next analysis step. Do not infer the result merely from the helper's name.
