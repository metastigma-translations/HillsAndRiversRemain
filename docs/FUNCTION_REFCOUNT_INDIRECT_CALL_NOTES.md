# Boost shared-count and exception error-info indirect calls

This checkpoint classifies nine more BLX-register sites per architecture from the remaining shared-pointer and exception/refcount paths. The review reads vtable contents from the original Mach-O __DATA,__const section and checks the same slot/target shape in ARMv6 and ARMv7.

## 1. boost::shared_ptr control-block dispatch

Two indirect sites are inside boost::detail::sp_counted_base::release() and weak_release():

| Method | ARMv6 method / BLX site | ARMv7 method / BLX site | Receiver slot | Operation resolved from derived vtables |
|---|---:|---:|---:|---|
| release() | 0x4A37C / 0x4A3C4 | 0x49060 / 0x490A8 | vptr +0x08 | derived sp_counted_impl_*::dispose() |
| weak_release() | 0x4A32C / 0x4A370 | 0x49010 / 0x49054 | vptr +0x0C | sp_counted_base::destroy() |

The two callsites have different meanings. release() decrements the strong count stored at control-block +0x04; if the old count was 1, it dispatches the derived dispose() implementation. It then invokes weak_release(). weak_release() decrements the weak count at +0x08; if the old count was 1, it dispatches the base destroy() method.

The base sp_counted_base vtable itself has a null/pure slot at vptr +0x08 and sp_counted_base::destroy() at vptr +0x0C. Derived control-block tables override the +0x08 slot with the managed-object disposal method and preserve the +0x0C destroy entry.

### Actual derived vtables read from Mach-O

The following vtable symbols were read directly from __DATA,__const. The dispose and destroy values below are the words at vptr +0x08 and vptr +0x0C, respectively.

| Control-block dynamic type | ARMv6 vtable | ARMv6 dispose | ARMv7 vtable | ARMv7 dispose | Destroy target |
|---|---:|---:|---:|---:|---|
| sp_counted_impl_p<BackGroundMusic::Impl> | 0x1057EC | 0x8E54 | 0x1037EC | 0x85A0 | base destroy |
| sp_counted_impl_p<SoundEffect::Impl> | 0x105838 | 0xA644 | 0x103838 | 0x9D78 | base destroy |
| sp_counted_impl_p<ipl::Texture> | 0x1059D0 | 0x47340 | 0x1039D0 | 0x46024 | base destroy |
| sp_counted_impl_p<ipl::BackGroundMusic> | 0x106C50 | 0xE51DC | 0x104C50 | 0xE33C8 | base destroy |
| sp_counted_impl_pd<ipl::SoundEffect, sp_ms_deleter<...>> | 0x106C78 | 0xE6DD0 | 0x104C78 | 0xE4FAC | base destroy |
| sp_counted_impl_p<Scene::Base> | 0x106CA8 | 0xE3AA0 | 0x104CA8 | 0xE1C8C | base destroy |

The exact resolved destroy address is sp_counted_base::destroy: ARMv6 0x8418, ARMv7 0x7B5C. This matches the raw word at vptr +0x0C in every listed derived control-block vtable. It is not a guessed common implementation: the six vtable entries were read and resolved individually.

## 2. Scene::Base deleting-destructor cleanup in shared_count construction

One more site is in the exception cleanup path of boost::detail::shared_count::shared_count<Scene::Base>(Scene::Base*):

| Architecture | Constructor | BLX site | Load sequence |
|---|---:|---:|---|
| ARMv6 | 0xE3CC8 | 0xE3D9C | raw object → vptr → slot +0x04 |
| ARMv7 | 0xE1EB4 | 0xE1F88 | raw object → vptr → slot +0x04 |

The exception landing path reads the original Scene::Base*, loads its vptr, loads the word at vptr +0x04, passes the object as this, and calls it. The standalone Scene::Base vtable has the deleting destructor (D0) at this slot:

| Vtable | ARMv6 target | ARMv7 target |
|---|---:|---:|
| Scene::Base | 0x105860 → 0xD334 | 0x103860 → 0xC9D4 |
| Scene::Game (derived example) | 0x105904 → 0x34CB4 | 0x103904 → 0x33BC8 |

This is a cleanup dispatch on the original polymorphic Scene object in the constructor's exception path. It is not one of the sp_counted_base control-block slots and is not part of the normal strong-reference decrement sequence.

## 3. error_info_container virtual reference protocol

The exception code uses a separate boost::exception_detail::refcount_ptr<error_info_container> wrapper. The call sequences show a small virtual protocol on its dynamically typed error_info_container object. The three virtual offsets remain distinguishable:

| Operation evidenced by caller | ARMv6 BLX site | ARMv7 BLX site | Loaded slot |
|---|---:|---:|---:|
| refcount_ptr<error_info_container>::release() | 0x3FAD4 | 0x3E7A4 | vptr +0x10 |
| copy_boost_exception() copy/clone path | 0x4AFF4 | 0x49CD8 | vptr +0x14 |
| copy_boost_exception() post-copy reference operation | 0x4B02C | 0x49D10 | vptr +0x0C |
| copy_boost_exception() second post-copy reference operation | 0x4B0D4 | 0x49DB8 | vptr +0x0C |
| error_info_injector<out_of_range> copy constructor | 0x4C7BC | 0x4B49C | vptr +0x0C |
| error_info_injector<bad_function_call> copy constructor | 0x7CB78 | 0x7B320 | vptr +0x0C |

The caller sequences distinguish the operations without inventing source-level names for the dynamic interface's exact target functions:

- The injector copy constructors copy the source's +0x0C container pointer into the destination, then call slot +0x0C on the pointed-to object. Both constructors use the same path.
- copy_boost_exception() invokes slot +0x14 with a stack destination, the source container and operation value 2. It then transfers/releases temporary refcount_ptr values; the two slot +0x0C calls act on the returned container references.
- refcount_ptr::release() invokes slot +0x10. It tests the returned integer and clears the stored pointer only on the nonzero branch.

The object vptr is dynamically loaded; no uniquely named `error_info_container` implementation vtable or concrete target symbol is retained in the symbol inventory. The caller-visible interface operations can nevertheless be identified: +0x0C is `add_ref() const`, +0x10 is `bool release() const`, and +0x14 is `clone() const` returning `refcount_ptr<error_info_container>` by value. The concrete implementation target for each remains unavailable in this binary.

## 4. Updated 65-site accounting

The preceding checkpoint had 52 classified sites per slice. This analysis closes nine more:

| Classification | Sites per slice |
|---|---:|
| TeamConfig caller-supplied callback | 15 |
| Ordinary object-vtable dispatch | 19 |
| Boost.Function manager/invoker and bound-member dispatch | 18 |
| Boost shared-count dispose/destroy and error-info reference protocol | 8 |
| Scene::Base deleting-destructor cleanup in shared_count constructor | 1 |
| **Classified total** | **61** |
| **Remaining unclassified** | **4** |

The four remaining sites per architecture are now bounded:

| Remaining path | ARMv6 | ARMv7 |
|---|---:|---:|
| dyld binding-helper BLX, unattributed to an STABS function | 0x2928 | 0x20C0 |
| ALUT _loadFile dispatch site 1 | 0xBA80 | 0xB184 |
| ALUT _loadFile dispatch site 2 | 0xBCAC | 0xB3B0 |
| _mfi::cmf0<bool, yas::Animation> callback | 0xDEF50 | 0xDD1AC |

The listed addresses are static instruction sites, not runtime call frequencies. The vtable targets above were read from the original ARMv6/ARMv7 __DATA,__const sections and resolved against each slice's retained STABS symbols.

Input provenance: Mach-O SHA-256 fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de; function catalogue SHA-256 f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a.

## Next bounded indirect-call analysis

Resolve the two ALUT _loadFile sites and the cmf0<yas::Animation> site independently, including their loaded pointer provenance. Keep the unattributed dyld binding-helper call separate: without an owning STABS function, do not infer an application-level caller.


## Final census correction

The former four-site remainder table above is now historical and fully resolved. The two ALUT sites are detailed in ALUT_LOADFILE_DISPATCH_NOTES.md. The cmf0 site resolves to SplashAnimationList → yas::Animation::isPlayEnd() const. The former “unattributed dyld binding-helper” site is actually Mach-O start → _main; the dyld helper begins after start. The final count is 65 of 65 BLX-register sites per ARM slice and zero unclassified. See FUNCTION_INDIRECT_FINAL_REMAINDER_NOTES.md.


## Object-vtable BX follow-up — final shared-count/deleter receiver closure

The BX instruction sites nested in the shared-count/deleter methods are now resolved separately from the BLX-register sites described above:

- `sp_counted_base::destroy()` (V6/V7 BX 0x8428 / 0x7B6C) loads +0x04 from one of six constructor-installed control-block vtables. Each raw word is an exact concrete `sp_counted_impl_*` destructor; see `docs/FUNCTION_BOOST_SHARED_COUNT_BX_TARGET_NOTES.md`.
- `boost::get_deleter<sp_ms_deleter<SoundEffect>>()` (V6/V7 BX 0xE2D5C / 0xE0F5C) is called only from the `make_shared<SoundEffect>` path examined in that note; the same path creates the matching `sp_counted_impl_pd<SoundEffect*, sp_ms_deleter<SoundEffect>>` object and its +0x10 raw word resolves to the exact typed get_deleter method.
- `sp_counted_impl_p<Scene::Base>::dispose()` (V6/V7 BX 0xE3AB4 / 0xE1CA0) reads the managed Scene* at control-block +0x38 and tail-transfers through the Scene object's +0x04 destructor slot. Manager::sceneFactory bounds the dynamic Scene to Boot, Title, Free, NetworkMenu and Game, and all five raw words are exact STABS destructor entries.

These are three of the 23 object-vtable BX census sites. Their closure brings that separate subset to 23/23; it does not change the 65/65 BLX-register classification or the nine-site count in this document's shared-count/error-info BLX subsection.


## 5. Recovered interface-slot contract — ARMv6 / ARMv7

The virtual declaration order in Boost.Exception's `error_info_container` interface places the following operations at these 32-bit vtable address-point offsets. The first three entries are not invoked by the six dynamic callsites below; they are included to make the slot numbering explicit.

| Vtable offset | Interface operation | Signature / result | In-image call evidence |
|---:|---|---|---|
| +0x00 | `diagnostic_information` | `char const* diagnostic_information(char const*) const` | No callsite in this six-site group |
| +0x04 | `get` | `shared_ptr<error_info_base> get(type_info_ const&) const` | No callsite in this six-site group |
| +0x08 | `set` | `void set(shared_ptr<error_info_base> const&, type_info_ const&)` | No callsite in this six-site group |
| +0x0C | `add_ref` | `void add_ref() const` | Four BLX sites |
| +0x10 | `release` | `bool release() const` | One BLX site |
| +0x14 | `clone` | `refcount_ptr<error_info_container> clone() const` | One BLX site |

The operation names/signatures are consistent with the header declaration sequence in Boost.Exception. The game binary embeds the original include path string `/Library/boost_1_46_1/boost/exception/exception.hpp`; a current public source view is useful only as an interface-shape cross-check, not as a substitute for the retained 1.46.1 source file. The concrete methods are pure virtual at the interface layer and are not themselves the runtime targets.

### 5.1 Six dynamic callsites — exact role and ABI evidence

| Operation | Caller / path | ARMv6 slot load → BLX | ARMv7 slot load → BLX | Receiver / ABI |
|---|---|---|---|---|
| `release() const` | `refcount_ptr<error_info_container>::release()` | 0x3FAD0 → 0x3FAD4 | 0x3E7A0 → 0x3E7A4 | Stored non-null container pointer; bool return is tested, and the wrapper clears its stored pointer only when nonzero |
| `clone() const` | `copy_boost_exception()` | 0x4AFE8 → 0x4AFF4 | 0x49CCC → 0x49CD8 | Source `data_` container pointer; `r0` is the hidden-return buffer (`sp+0x48`), `r1` is this; the cloned `refcount_ptr` is returned by value |
| `add_ref() const` | `copy_boost_exception()`, clone-result reference path 1 | 0x4B028 → 0x4B02C | 0x49D0C → 0x49D10 | Non-null clone-result container pointer |
| `add_ref() const` | `copy_boost_exception()`, clone-result reference path 2 | 0x4B0CC → 0x4B0D4 | 0x49DB0 → 0x49DB8 | Non-null container pointer after copy/ownership transfer |
| `add_ref() const` | `error_info_injector<std::out_of_range>` copy constructor | 0x4C7B4 → 0x4C7BC | 0x4B494 → 0x4B49C | Source `data_` at injector +0x0C is copied to destination +0x0C; null skips the BLX |
| `add_ref() const` | `error_info_injector<boost::bad_function_call>` copy constructor | 0x7CB70 → 0x7CB78 | 0x7B318 → 0x7B320 | Same source-to-destination pointer copy and null guard |

**Correction to the previous analysis:** in `copy_boost_exception()`, `mov r2,#2` at V6 0x4AFE4 / V7 0x49CC8 is followed by a store to `[sp,#0x18]`. It updates the SjLj cleanup state. It is not a third C++ argument to `clone()`. The clone call receives the hidden result buffer in r0 and the container object as this in r1.

### 5.2 Constructor and non-null producer audit

The two in-image `error_info_injector` construction paths start with an empty `boost::exception::data_` pointer:

| Exception type | Constructor from exception value V6 / V7 | Zero store to injector +0x0C V6 / V7 | Copy constructor add_ref BLX V6 / V7 |
|---|---|---|---|
| `std::out_of_range` | 0x4C504 / 0x4B1E4 | 0x4C524 / 0x4B208 | 0x4C7BC / 0x4B49C |
| `boost::bad_function_call` | 0x7D48C / 0x7BC34 | 0x7D4AC / 0x7BC58 | 0x7CB78 / 0x7B320 |

The copy constructors do not populate a new container. They copy the source's +0x0C pointer, test it for null and call `add_ref()` only for a non-null value. `copy_boost_exception()` likewise checks the source `boost::exception` data pointer before invoking `clone()`; it then shares/copies the returned `refcount_ptr` state through the two observed `add_ref()` sites.

A bounded binary inventory found:
- The only retained Boost.Exception header path string is `/Library/boost_1_46_1/boost/exception/exception.hpp`.
- No `boost/exception/info.hpp` path or `error_info_container_impl` type string is present.
- The paired STABS function catalog contains the refcount wrapper, `copy_boost_exception`, injector/clone_impl constructors and clone/rethrow/destructor support, but no concrete `error_info_container` implementation constructor or method family.
- No concrete `error_info_container` derived vtable address point can be assigned from the retained `__DATA,__const` and STABS inventory.

**Bounded conclusion:** the six BLX instructions and the three interface operations are now classified, but the concrete dynamic vtable targets are not recoverable from this Mach-O. No in-image producer of a non-null `data_` container was found; the two actual exception-value constructors initialize it to null and the visible copy paths only preserve or clone an already non-null pointer. A non-null container supplied by an absent/external producer remains possible, so this is not a proof that the conditional virtual paths can never execute in another build or runtime state. No live exception/heap capture is claimed.

The separate global BLX-register instruction accounting remains **65/65 classified per architecture, zero unclassified**. This subsection records six dynamic callsites, not six additional instructions beyond that census.
