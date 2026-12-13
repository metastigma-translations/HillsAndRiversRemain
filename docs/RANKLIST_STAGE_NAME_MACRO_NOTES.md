# RankList stage-number and stage-name macro expansion

Date: 2026-12-13

## Source identity

Original universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
Both ARMv7 and ARMv6 were disassembled independently. Addresses below are slice-relative VAs, not runtime/ASLR addresses.

Original English `System.strings` values:

| Key | Exact value |
|---|---|
| `kStageNoMacro` | `Stage [num]` |
| `kStageNameMacro` | ` : [stagename]` |

## Confirmed function and selector map

| Role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Scene::RankList::createStageNames()` entry | `0xD0184` | `0xD1DEC` |
| `Text::getSystemText(kStageNoMacro)` call | `0xD01C0` | `0xD1E28` |
| `NSString stringWithFormat:` call for stage number | `0xD01E8` | `0xD1E50` |
| replacement of `[num]` in `Stage [num]` | `0xD01FC` | `0xD1E64` |
| `Text::getSystemText(kStageNameMacro)` call | `0xD0588` | `0xD21F0` |
| first `Text::getMapText(0)` call | `0xD0594` | `0xD21FC` |
| first replacement of `[stagename]` | `0xD05B0` | `0xD2218` |

Objective-C selector references, verified in each slice's `__objc_selrefs`:

| Selector | ARMv7 | ARMv6 |
|---|---:|---:|
| `stringWithFormat:` | `0x1005D8` | `0x1025D8` |
| `stringByReplacingOccurrencesOfString:withString:` | `0x1005DC` | `0x1025DC` |

## CFString identities

| Literal | ARMv7 CFString | ARMv7 C string | ARMv6 CFString | ARMv6 C string |
|---|---:|---:|---:|---:|
| `kStageNoMacro` | `0x10316C` | `0xF9914` | `0x10516C` | `0xFB914` |
| `kStageNameMacro` | `0x10317C` | `0xF9924` | `0x10517C` | `0xFB924` |
| `[num]` | `0x101FAC` | `0xF76EC` | `0x103FAC` | `0xF96EC` |
| `%d` | `0x101F9C` | `0xF76E8` | `0x103F9C` | `0xF96E8` |
| `[stagename]` | `0x10231C` | `0xF7D60` | `0x10431C` | `0xF9D60` |

The `__cfstring` entries confirm the exact literal lengths: 13 (`kStageNoMacro`), 15 (`kStageNameMacro`), 5 (`[num]`), 2 (`%d`) and 11 (`[stagename]`).

## Confirmed expansion sequence

`createStageNames()` constructs ten stage labels (stage indices 0 through 9) and the associated texture rows.

### Stage number label

1. Load `System.strings:kStageNoMacro`, whose original value is `Stage [num]`.
2. Send `stringWithFormat:` to the NSString class reference with format `%d` and an integer stage number.
3. Replace exact token `[num]` in the localized `Stage [num]` value via `stringByReplacingOccurrencesOfString:withString:`.
4. The disassembly repeats the same pattern with integer values 1 through 10 for the ten displayed entries.

### Stage name suffix

1. Load `System.strings:kStageNameMacro`, whose original value is ` : [stagename]`.
2. Call `Text::getMapText(i)` for stage indices `i = 0..9`.
3. Replace exact token `[stagename]` with that returned map-name string using `stringByReplacingOccurrencesOfString:withString:`.
4. The resulting label is passed to `ipl::Texture::createText` for the corresponding stage row.

The first stage-name callsites are shown in the table above. The same getSystemText → getMapText → replacement pattern repeats for indices 1 through 9; ARMv7 final index 9 callsites are `0xD0868` (`getSystemText`), `0xD0874` (`getMapText(9)`) and `0xD0888` (replacement). ARMv6 equivalents are `0xD24D0`, `0xD24DC` and `0xD24F0`.

## Evidence classification

**Confirmed — static:** original `System.strings` values, both architecture-specific function entries, CFString object/C-string identities, Objective-C selectors, integer formatting path and repeated map-name replacement for indices 0–9.

**Not claimed:** live execution/rendering on a device, whether every one of the ten labels is visible in every game mode, or the meaning of any other `[stagename]` occurrence. A separate static xref also exists in `Scene::MapDetail::touchEnd()` and remains to be classified.

## Related notes

- `docs/STAGE_CONFIG_MACRO_TEXT_NOTES.md` documents the separate StageConfig `[num]` consumers (`kCountMacro`, `kStateMacro`).
- `docs/RESULT_CHARACTER_REPLACE_TEXT_NOTES.md` documents Result's `[personname]` and `[personname2]` consumers.
- `docs/ITEM_MACRO_EXPANSION_NOTES.md` documents item help substitutions.


## Native MapDetail stage-popup [stagename] consumer — ARMv6/ARMv7

Date: 2026-12-13

### Source resources and exact values

Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.

The exact source resources in the original English app bundle are:

| Resource | SHA-256 | Key | Exact value |
|---|---|---|---|
| `System.strings` | `9bf8ff0aa4b03c8174e0b58e75e9f163f3550ff80db5ec0a6d51ba215e506a66` | `kPlayStage?` | `Play Story Mode\r\nStage [num]:\r\n[stagename]?` |
| `System.strings` | same | `kScenarioStage?` | `Play Scenario\r\nStage [num]:\r\n[stagename]?` |
| `Map.strings` | `992caa5efe0344f07c9da1344d7ed16b17009f7708e4b31e53ca9315b6d871e7` | `00`–`39` | Forty map-name values |

The English `Map.strings` dictionary has 52 entries: 40 numeric map-name keys (`00`–`39`) and 12 `Lite00`–`Lite11` entries. The popup path below consumes the numeric key family. It does not call `Text::getMapText`.

### Paired native references

`Scene::MapDetail::touchEnd(CGPoint,CGPoint,int)` entry: ARMv7 `0x63294`; ARMv6 `0x649E4`.

| Operation | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `NSBundle mainBundle` for the first lookup | `0x635F8` | `0x64D4C` |
| `localizedStringForKey:value:table:` — System title key | `0x63654` | `0x64DA8` |
| second `NSBundle mainBundle` | `0x63664` | `0x64DB8` |
| `NSString stringWithFormat:` using `%02d` and `MapDetail+0x310` | `0x6369C` | `0x64DF0` |
| `localizedStringForKey:value:table:` — Map name | `0x636BC` | `0x64E10` |
| replace `[stagename]` with the Map.strings result | `0x636E0` | `0x64E34` |
| `NSString stringWithFormat:` using `%d` and the display number | `0x63724` | `0x64E78` |
| replace `[num]` with the formatted display number | `0x6373C` | `0x64E90` |
| `Scene::MessageWindow::show(NSString*)` | `0x6374C` | `0x64E9C` |

### Confirmed argument and replacement sequence

1. The method reads the selected map index from `MapDetail+0x310`.
2. It calls `NSBundle mainBundle` and looks up a System-table key:
   - index `<= 9`: `kPlayStage?`;
   - index `> 9`: `kScenarioStage?`.
   The `value:` fallback is the empty CFString; the explicit `table:` argument is `System`.
3. It calls `NSBundle mainBundle` again. The index at `MapDetail+0x310` is formatted using `%02d`, producing a two-digit key. That key is looked up in table `Map`, again with an empty-string fallback. This resolves the localized map name from the numeric `00`–`39` entry.
4. The result from `Map.strings` replaces exact token `[stagename]` in the previously localized System template.
5. The displayed number is calculated separately:
   - if index `<= 9`, the value is `index + 1`;
   - otherwise, the code calls `originalFreeMapNo(index)` and subtracts 9 from its return value.
   The result is formatted with `%d` and replaces exact token `[num]` in the System template.
6. The completed NSString is passed to `MessageWindow::show(NSString*)`.

### CFString / selector identity

| Literal or role | ARMv7 | ARMv6 |
|---|---:|---:|
| `kPlayStage?` | `0x1022DC` | `0x1042DC` |
| `kScenarioStage?` | `0x1022EC` | `0x1042EC` |
| `System` table | `0x1022FC` | `0x1042FC` |
| `Map` table | `0x10230C` | `0x10430C` |
| `[stagename]` | `0x10231C` | `0x10431C` |
| `%02d` | `0x101FFC` | `0x103FFC` |
| `%d` | `0x101F9C` | `0x103F9C` |
| `[num]` | `0x101FAC` | `0x103FAC` |
| empty fallback | `0x10187C` | `0x10387C` |

Selector references in `__objc_selrefs`:

| Selector | ARMv7 | ARMv6 |
|---|---:|---:|
| `mainBundle` | `0x100528` | `0x102528` |
| `stringWithFormat:` | `0x1005D8` | `0x1025D8` |
| `stringByReplacingOccurrencesOfString:withString:` | `0x1005DC` | `0x1025DC` |
| `localizedStringForKey:value:table:` | `0x1005E0` | `0x1025E0` |

### Evidence boundary

**Confirmed statically:** the selected System table key; the `System` and `Map` table names; the two-digit Map.strings lookup; both exact replacements; the number calculation branch; and the final MessageWindow consumer. The ARMv6 and ARMv7 call sequences and CFString identities agree.

**Not claimed:** a live device display, actual user interaction, or frame/callback timing. This is a static native resource and argument-flow result.

This path is distinct from `RankList::createStageNames()`: RankList uses `System.strings:kStageNameMacro` and `Text::getMapText(i)`; MapDetail performs direct NSBundle lookups against `System.strings` and `Map.strings`.

## Separate Lite.strings PlayStage? entry — not the System stage-title path

The source Lite.strings key PlayStage? contains Play / [stagename] ?, but the executable has no standalone PlayStage? key or CFString and no Lite table identifier. The byte substring appears only inside the different System key kPlayStage? used by MapDetail; its paired calls remain the already-closed System lookup documented above. See docs/LITE_PLAY_STAGE_MACRO_AUDIT.md for the bounded negative result. Do not merge the Lite source key with the System kPlayStage? key.
