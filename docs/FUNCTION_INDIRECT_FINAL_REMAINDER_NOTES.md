# Final BLX-register census closure — ARMv6 / ARMv7

Mach-O SHA-256: fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de
STABS function catalogue SHA-256: f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a
Independent instruction cross-check: LLVM 17.0.0 llvm-objdump; complete BL/BLX PC sets match in both slices.

## 1. SplashAnimationList completion predicate — cmf0 member-function dispatch

| Evidence | ARMv6 | ARMv7 |
|---|---:|---:|
| SplashAnimationList::update entry | 0x000DE900 | 0x000DCB5C |
| member-pointer literal load | 0x000DE928 | 0x000DCB84 |
| non-lazy pointer load | 0x000DE934 | 0x000DCB90 |
| __nl_symbol_ptr slot | 0x00101070 | 0x000FF070 |
| slot value / target | 0x00079E18 | 0x000785B4 |
| cmf0 operator entry | 0x000DEF24 | 0x000DD180 |
| indirect call | 0x000DEF50 (BLX r2) | 0x000DD1AC (BLX r2) |
| remove_if call | 0x000DE940 | 0x000DCB9C |
| vector erase call | 0x000DE950 | 0x000DCBAC |

Each non-lazy pointer slot contains the exact N_FUN entry for yas::Animation::isPlayEnd() const, source Classes/Scene/GameDetail/SplashAnimationList.mm. Its member-function representation is an eight-byte pair: function address followed by zero this-adjustment. cmf0 takes its direct-member branch, preserves the incoming Animation object as this, loads the first pair word and invokes it through BLX.

SplashAnimationList::update() first updates animations via ipl::for_each, then supplies this cmf0 predicate to ipl::remove_if, and erases [new_end,old_end) from the vector at this +0x48. The target body loads yas::Animation +0x08, compares it with 5 and returns true exactly for state 5. Thus the indirect call removes finished animations; it is not virtual dispatch or an unresolved callback.

## 2. Startup entry — correction of the former dyld-helper label

| Evidence | ARMv6 | ARMv7 |
|---|---:|---:|
| start entry | 0x000028F8 | 0x00002090 |
| BLX site | 0x00002928 | 0x000020C0 |
| register | r12 | r12 |
| __nl_symbol_ptr slot | 0x00101100 | 0x000FF100 |
| slot contents | 0x00002964 | 0x000020FC |
| resolved target | _main | _main |

The start sequence computes the non-lazy symbol-pointer slot, reads its value into r12 and executes BLX r12. The slot contents point to _main, source main.m, in both slices.

The earlier “unattributed dyld binding-helper” label is withdrawn. This call is start → _main; it does not call dyld_stub_binding_helper. That helper entry begins later, at ARMv6 0x00002944 and ARMv7 0x000020DC. The subsequent BX in start is a separate tail transfer, not a BLX-register site. start has a Mach-O symbol but no retained STABS N_FUN record, which explains the earlier unattributed owner lookup.

## 3. Complete static BLX-register accounting

| Proven dispatch category | ARMv6 | ARMv7 |
|---|---:|---:|
| TeamConfig caller-supplied callback | 15 | 15 |
| Ordinary object-vtable dispatch | 19 | 19 |
| Boost.Function manager/invoker and bound-member dispatch | 18 | 18 |
| shared-count / error-info reference operations | 8 | 8 |
| Scene::Base deleting-destructor cleanup | 1 | 1 |
| ALUT WAVE/AU codec dispatch | 2 | 2 |
| SplashAnimationList cmf0 completion predicate | 1 | 1 |
| Mach-O start → _main entry dispatch | 1 | 1 |
| **Total classified BLX-register sites** | **65** | **65** |
| **Unclassified BLX-register sites** | **0** | **0** |

The ALUT site's exact WAVE/AU field selection, five codec pointers, endian helper and codec argument ABI are in ALUT_LOADFILE_DISPATCH_NOTES.md.

This closes the complete static census of BLX-register instructions in both retained __TEXT,__text slices. It does not claim exhaustive coverage of BX tail transfers, Objective-C runtime dispatch, runtime-loaded code or non-ARM code paths.


## Congraturation begin/end vtable targets

The two Congraturation entries in the 19-site object-vtable BLX group are now fully resolved across five selector values. Selector field `Congraturation+0x890` selects RankList, TotalRank, AddScenario, AddEpilogue or AllSRankClear; the five embedded constructors establish the receiver vptrs, and all ten raw begin/end slot words match their exact child-class STABS methods in ARMv6/ARMv7. Selector -1 returns early; >4 takes the zero-receiver invalid fallback. Detailed paired evidence is in `docs/FUNCTION_CONGRATURATION_TOUCH_BLX_TARGET_NOTES.md`. This refines target provenance but does not change the global 65/65 classification total.
