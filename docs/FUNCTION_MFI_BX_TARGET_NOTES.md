# BX tail-transfer targets: Boost member-function-pointer thunks

Date: 2026-12-14

## Source identity

- Original archive SHA-256: a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62.
- Universal Mach-O SHA-256: fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de.
- Function-catalogue SHA-256: f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a.
- The four sites are the non-LR BX members classified as Boost _mfi member-function-pointer dispatch in FUNCTION_BX_TAIL_TRANSFER_NOTES.md. They are tail transfers, not BLX-register instructions.

## 1. Game integer callback — cmf1

| Evidence | ARMv6 | ARMv7 |
|---|---:|---:|
| BX tail transfer | 0x43B94 | 0x42878 |
| _mfi adapter entry | 0x43B5C | 0x42840 |
| enclosing bind_t operator entry | 0x43B98 | 0x4287C |
| bind_t → _mfi BL call | 0x43BB8 | 0x4289C |
| member-pointer table address | 0x105998 | 0x103998 |
| raw pair (function, adjustment) | (0x13A84, 0) | (0x1303C, 0) |
| exact STABS function | Scene::Game::GetColIdx(int) const | Scene::Game::GetColIdx(int) const |

The pair is stored in __DATA,__const in both slices. The second word is zero; the _mfi adapter selects the direct member-function branch and finishes with BX r12. The caller is the bound Game integer callback, not a vtable dispatch. The existing member-pointer/callsite reconstruction is independently documented in BOOST_FUNCTION_INDIRECT_CALL_NOTES.md section 4.

## 2. Config bool callback — mf1

| Evidence | ARMv6 | ARMv7 |
|---|---:|---:|
| BX tail transfer | 0x92234 | 0x908B0 |
| _mfi adapter entry | 0x921FC | 0x90878 |
| enclosing bind_t operator entry | 0x92238 | 0x908BC |
| bind_t → _mfi BL call | 0x92248 | 0x908C4 |

This _mfi<Scene::Config,bool> adapter is one template thunk shared by three bound callback objects created by Config::createSwitch. All three member-pointer pairs are in __DATA,__const and have zero adjustment:

| Switch callback | Creator callsite V6 / V7 | Pair table V6 / V7 | Pair target V6 / V7 |
|---|---|---|---|
| BGM | 0x91170 / 0x8F7F0 | 0x1060D8 / 0x1040D8 | 0x91BAC / 0x90228 — Scene::Config::changeBgmSwitch(bool) |
| SE | 0x91224 / 0x8F8A4 | 0x1060D0 / 0x1040D0 | 0x91B84 / 0x90200 — Scene::Config::changeSeSwitch(bool) |
| rotate | 0x912DC / 0x8F95C | 0x1060C8 / 0x1040C8 | 0x91B64 / 0x901E0 — Scene::Config::changeRotateSwitch(bool) |

The adapter's concrete destination is selected by the bound object passed to the generic thunk. The full proven target set is exactly these three methods; it would be incorrect to name only one as the unique target of the shared BX instruction.

## 3. Mutable Animation callback — mf0

| Evidence | ARMv6 | ARMv7 |
|---|---:|---:|
| BX tail transfer | 0xDEBC4 | 0xDCE20 |
| _mfi adapter entry | 0xDEBA0 | 0xDCDFC |
| SplashAnimationList::update callsite to ipl::for_each | 0xDE924 | 0xDCB80 |
| non-lazy pointer slot | 0x101074 | 0xFF074 |
| slot value / target | 0x79F4C | 0x786E8 |
| exact STABS function | yas::Animation::update() | yas::Animation::update() |

The update method loads the address of the non-lazy symbol-pointer slot PC-relatively, loads its value into r1, sets r2 to zero, and invokes ipl::for_each on the vector at SplashAnimationList +0x48. The range wrapper forwards the two-word member pointer to std::for_each. The mf0 thunk selects the direct-member path and tail-transfers through BX r2. The target pair is therefore (yas::Animation::update(), 0), not a guessed virtual slot.

## 4. Const Animation callback — cmf0

| Evidence | ARMv6 | ARMv7 |
|---|---:|---:|
| BX tail transfer | 0xDEDA0 | 0xDCFFC |
| _mfi adapter entry | 0xDED7C | 0xDCFD8 |
| SplashAnimationList::draw() const callsite to ipl::for_each | 0xDE8A8 | 0xDCB04 |
| non-lazy pointer slot | 0x101078 | 0xFF078 |
| slot value / target | 0x7AB80 | 0x7932C |
| exact STABS function | yas::Animation::draw() const | yas::Animation::draw() const |

draw() const loads this target slot, passes r2=0, and traverses the same vector through the const overload of ipl::for_each. The cmf0 thunk selects the direct-member path and tail-transfers through BX r2.

This site is distinct from the separate cmf0<bool, yas::Animation> predicate at V6 0xDEF24 / V7 0xDD180, whose known target is yas::Animation::isPlayEnd() const. Do not conflate the two template instantiations or callback roles.

## 5. Result

All four Boost _mfi non-LR BX transfer groups now have direct, source-backed target provenance:

- Game cmf1: one concrete target, GetColIdx.
- Config mf1: three concrete bound targets, BGM/SE/rotate switches.
- Animation mf0: update().
- Animation cmf0: draw() const.

All member-pointer adjustment words are zero. The Config thunk is intentionally recorded as a three-target set because it is shared by three bound objects. This resolves the concrete destinations of these four BX wrappers without adding them to the BL/BLX call graph or assuming that the unrelated vtable BX sites have fixed dynamic targets.

Static ARMv6/ARMv7 evidence only; no runtime callback sequence or UI behavior is asserted.
