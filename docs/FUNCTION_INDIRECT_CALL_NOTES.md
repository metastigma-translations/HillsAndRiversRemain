# Indirect-call analysis — TeamConfig callback dispatch

## Confirmed classification

The paired ARMv6/ARMv7 disassemblies establish one distinct indirect-call mechanism: `Scene::TeamConfig::getTeamParameter<int (*)(int)>(int, int (*)(int)) const` invokes a caller-supplied function pointer. These 15 static `BLX r10` instruction sites are not C++ virtual calls.

| Evidence | ARMv6 | ARMv7 |
|---|---:|---:|
| Function entry | `0xB98E8` | `0xB7E84` |
| Function size | 616 bytes | 616 bytes |
| `BLX r10` sites in this function | 15 | 15 |
| Attributed caller→callee direct call sites | 5 | 5 |
| Distinct callback targets among those callers | 3 | 3 |

The 15 call instructions have identical offsets within the function in both slices:

`+0x06C, +0x0B0, +0x0FC, +0x118, +0x134, +0x150, +0x16C, +0x188, +0x1AC, +0x1C8, +0x1E4, +0x200, +0x21C, +0x238, +0x254`.

All 15 words are `0xE12FFF3A` (`BLX r10`). The repeated sites are compiler-generated loop/remainder paths in this single function; they are not 15 separate callback meanings, nor do they imply 15 calls at runtime.

## Argument and record flow

At the function entry, the first argument is the `TeamConfig` object, the second is the requested team index, and the third is an `int (*)(int)` callback:

- `mov r6, r1` preserves the requested team index.
- `mov r10, r2` preserves the supplied function pointer for the indirect calls.
- `add r4, r0, #516` establishes the vector owner at `TeamConfig +0x204`, then Boost.Foreach traverses its `std::vector<Scene::Piece>`.
- The loop advances a record pointer by 20 bytes (`add r4, r4, #20`), matching the 20-byte `Scene::Piece` stride used in this loop.
- The predicate compares the signed word at `Piece +0x0C` with the requested team index.
- Only on a match does it load `Piece +0x08` into `r0` and execute `BLX r10`.
- The callback's integer return in `r0` is accumulated into the running total in `r8`; the function returns that total.

This establishes the generic operation without guessing source-level names for the two consumed Piece fields: sum the supplied callback applied to `Piece +0x08` for records whose `Piece +0x0C` equals the requested team index.

## All direct callback providers in the retained executable

The complete direct-call inventory has five callsites into this template in each architecture. Their call arguments resolve to three N_FUN entries through the non-lazy symbol pointer section.

| Consumer / callsite | Callback | ARMv6 pointer slot → function | ARMv7 pointer slot → function |
|---|---|---|---|
| `TeamConfig::getTeamRank(int) const` — `0xB3668` / `0xB1BD0` | `GeneralParameter::active(int)` | `0x101084 → 0xBE874` | `0xFF084 → 0xBCD88` |
| `TeamConfig::getTeamRank(int) const` — `0xB3680` / `0xB1BE8` | `GeneralParameter::escape(int)` | `0x101088 → 0xBE694` | `0xFF088 → 0xBCBA8` |
| `TeamConfig::drawTeamParameter(int, ipl::Vector2 const&) const` — `0xB3B24` / `0xB2088` | `GeneralParameter::active(int)` | `0x101084 → 0xBE874` | `0xFF084 → 0xBCD88` |
| `TeamConfig::drawTeamParameter(int, ipl::Vector2 const&) const` — `0xB3B3C` / `0xB20A0` | `GeneralParameter::escape(int)` | `0x101088 → 0xBE694` | `0xFF088 → 0xBCBA8` |
| `TeamConfig::drawTeamParameter(int, ipl::Vector2 const&) const` — `0xB3B54` / `0xB20B8` | `GeneralParameter::item(int)` | `0x10108C → 0xBE4B4` | `0xFF08C → 0xBC9C8` |

The target addresses resolve to these preserved function symbols and source path in both slices:

`/Users/install/Desktop/sqex_har_120214_2122/Classes/Scene/GameDetail/GeneralParameter.mm`

`getTeamRank` supplies the active and escape callbacks and adds the two returned aggregates before its rank-threshold branches. `drawTeamParameter` supplies active, escape and item callbacks in sequence; their returned aggregates are stored in three distinct stack slots at `sp+0xA0`, `sp+0xA4` and `sp+0xA8` before subsequent drawing calculations.

## Scope of the finding

This classifies 15 of the 65 BLX-register instruction sites per architecture (23.1%). The same three callback targets are observed at all five direct caller sites for this template. This is a static call-target provenance result, not a claim that the callback argument is globally restricted by the C++ type to those three functions in every possible runtime context. The other 50 attributed/unattributed indirect sites are not classified by this finding.

The callsite PC, function owner and callback addresses agree between ARMv6 and ARMv7 after applying the architecture-specific address mapping. See the raw per-site inventory in `FUNCTION_INDIRECT_CALLS_ARMV6_ARMV7.csv.xz` and the direct caller inventory in `FUNCTION_CALL_SITES_ARMV6_ARMV7.csv.xz`.

## Next bounded indirect-call group

Trace the touch-dispatch and scene-update candidates that load a function address from an object vtable immediately before `BLX`: `Scene::Game` dialog/child touch handlers, `Scene::Menu`, `Scene::Explain`, `Scene::Congraturation`, `Manager::touchBegin/touchEnd`, and the `Scene::Free::update` callsites. Record the exact receiver object, vtable slot and method signature only where the instruction sequence proves each part; keep the Boost type-erasure and shared-pointer virtual paths separate.
