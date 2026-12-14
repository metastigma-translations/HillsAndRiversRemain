# BX tail-transfer targets: Boost.Function manager dispatch

Date: 2026-12-14

## Source identity

- Original archive SHA-256: a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62.
- Universal Mach-O SHA-256: fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de.
- Function-catalogue SHA-256: f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a.
- The five sites are the Boost.Function manager subset of the non-LR BX census in FUNCTION_BX_TAIL_TRANSFER_NOTES.md.

## Confirmed common dispatch shape

Each function1<T>::assign_to_own(const function1<T>&) method performs these native steps on the non-inline-storage branch:

1. Load the source function1 descriptor pointer from source object +0x00.
2. Store the descriptor pointer into the destination function1 object.
3. If descriptor tag bit 0 is set, copy the three-word inline function buffer and return without a manager call.
4. Otherwise clear the low tag bit from the descriptor pointer, load descriptor word 0 (the manager function pointer), prepare source and destination function-buffer arguments, and tail-transfer through BX r3.

The five audited methods have the identical instruction sequence at the respective paired PCs. The manager pointer is descriptor word 0; descriptor word 1 is the corresponding function_obj_invoker1 target. Both words were read directly from the original Mach-O __DATA,__data.

## Paired dispatch and manager table

| function1 signature | assign_to_own entry V6 / V7 | BX PC V6 / V7 | descriptor table V6 / V7 | manager word V6 / V7 | invoker word V6 / V7 | Exact manager target |
|---|---|---|---|---|---|---|
| bool(CGRect const&) | 0x40558 / 0x3F224 | 0x40598 / 0x3F264 | 0x103240 / 0x101240 | 0x46720 / 0x45404 | 0x43B4C / 0x42830 | functor_manager<bind_t<bool, cmf1<bool, Scene::Game, CGRect const&>, list2<value<Game*>, arg<1>>>>::manage |
| int(int) | 0x4059C / 0x3F268 | 0x405DC / 0x3F2A8 | 0x103248 / 0x101248 | 0x4664C / 0x45330 | 0x43BC4 / 0x428A8 | functor_manager<bind_t<int, cmf1<int, Scene::Game, int>, list2<value<Game*>, arg<1>>>>::manage |
| bool(int) | 0x407C4 / 0x3F490 | 0x40804 / 0x3F4D0 | 0x102B04 / 0x100B04 | 0x46844 / 0x45528 | 0x43CF8 / 0x429DC | functor_manager<bind_t<bool, cmf3<bool, Scene::Game, int, int, int>, list4<value<Game*>, arg<1>, value<int>, value<int>>>>::manage |
| void(bool) | 0x920E8 / 0x90764 | 0x92128 / 0x907A4 | 0x1035DC / 0x1015DC | 0x92318 / 0x90994 | 0x92250 / 0x908CC | functor_manager<bind_t<void, mf1<void, Scene::Config, bool>, list2<value<Config*>, arg<1>>>>::manage |
| bool(ipl::Vector2&) | 0xDADC8 / 0xD9064 | 0xDAE08 / 0xD90A4 | 0x102F68 / 0x100F68 | 0x46578 / 0x4525C | 0x43C3C / 0x42920 | functor_manager<bind_t<bool, cmf1<bool, Scene::Game, ipl::Vector2&>, list2<value<Game*>, arg<1>>>>::manage |

All five raw descriptor pairs were independently read and matched the values above in both slices. Every manager/invoker word exactly equals a retained STABS N_FUN function entry.

## Concrete caller corroboration

The complete paired direct-call-site CSV includes these direct callers of the assign_to_own methods:

- bool(CGRect const&): multiple copy/assignment sites in AttackAnimation, AttackAnimationList, yas::Animation, ItemEffect, CannonAnimation, BombAnimation and SplashAnimationList.
- int(int): boost::function<int(int)>::operator= — V6 call 0x43FD8; V7 call 0x42CBC.
- bool(int): boost::function<bool(int)>::operator= — V6 call 0x4430C; V7 call 0x42FF0.
- void(bool): boost::function<void(bool)>::operator= — V6 call 0x92608; V7 call 0x90C84.
- bool(ipl::Vector2&): boost::function<bool(ipl::Vector2&)>::operator= — V6 call 0xDB0C0; V7 call 0xD935C.

The assign_to_own receiver signature selects the matching descriptor-table family. Its manager target is not guessed from the callsite name; it is loaded from the actual descriptor's first word and matches the exact function catalogue entry.

## Result

All five Boost.Function manager BX groups now have exact paired destinations. Together with the four Boost _mfi member-pointer BX groups closed in FUNCTION_MFI_BX_TARGET_NOTES.md, this resolves all nine non-LR BX groups outside the 23 object-vtable dispatches and the one unowned startup transfer.

This does not assign concrete runtime classes to the 23 object-vtable BX sites. Those remain dependent on the actual receiver vtable. Static ARMv6/ARMv7 evidence only; no runtime execution is claimed.
