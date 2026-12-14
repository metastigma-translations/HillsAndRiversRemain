# Boost function1 indirect dispatch and bound member targets

This note closes one bounded indirect-call family from the paired ARMv6/ARMv7 inventory. It separates the outer `boost::function1` type-erasure mechanism from the inner `boost::_mfi` member-function-pointer invocation.

## 1. Object and dispatch layout

The retained ARM code establishes this `boost::function1` object layout:

| Offset | Meaning | Evidence |
|---:|---|---|
| `+0x00` | Pointer/tagged pointer to a two-word descriptor table | `operator()`, `clear()`, `move_assign()` load it from `this` |
| `+0x04` | Three-word `function_buffer` holding the bound callable | `operator()` passes this buffer to the invoker; manager paths read/write it |

The descriptor contains two function pointers:

- word 0: `functor_manager<bind_t<...>>::manage(...)`
- word 1: `function_obj_invoker1<bind_t<...>>::invoke(...)` (or `void_function_obj_invoker1` for the void signature)

The low tag bit on the descriptor pointer is tested/masked by the template code. For ordinary bound callables in these five groups, the untagged table addresses listed below are used.

### The three operations are distinct

**Invocation.** `boost::function1::operator()` checks the empty state, reads the invoker pointer from descriptor word 1 and calls it with the three-word function buffer plus the one runtime argument. The invoker then calls the stored `bind_t::operator()` directly.

**Clear.** `boost::function1::clear()` reads descriptor word 0 and calls the manager with operation code 2. The manager releases the heap-backed callable when required, then the wrapper clears its descriptor pointer.

**Move assignment.** `boost::function1::move_assign()` transfers the descriptor pointer. When the descriptor is not the inline-storage tag, it calls descriptor word 0 with operation code 1 to move the stored callable between buffers; the source descriptor is cleared. `swap()` uses three `move_assign()` calls.

These operations explain 15 of the 65 BLX-register instructions per slice: five invocation, five clear, and five move-assignment sites. They are Boost type-erasure manager/invoker dispatches, not object-vtable slots.

## 2. Descriptor tables recovered from Mach-O data

The following two-word pairs were read directly from the architecture-specific `__DATA,__data` addresses. Both words resolve to the exact STABS function entry shown.

| Function signature | ARMv7 table → manager / invoker | ARMv6 table → manager / invoker |
|---|---|---|
| `bool(CGRect const&)` | `0x101240 → 0x45404 / 0x42830` | `0x103240 → 0x46720 / 0x43B4C` |
| `int(int)` | `0x101248 → 0x45330 / 0x428A8` | `0x103248 → 0x4664C / 0x43BC4` |
| `bool(ipl::Vector2&)` | `0x100F68 → 0x4525C / 0x42920` | `0x102F68 → 0x46578 / 0x43C3C` |
| `bool(int)` | `0x100B04 → 0x45528 / 0x429DC` | `0x102B04 → 0x46844 / 0x43CF8` |
| `void(bool)` | `0x1015DC → 0x90994 / 0x908CC` | `0x1035DC → 0x92318 / 0x92250` |

The demangled STABS names identify the expected `functor_manager<bind_t<...>>::manage` and `function_obj_invoker1<bind_t<...>>::invoke` instantiations; the `void(bool)` row uses `void_function_obj_invoker1`.

## 3. Outer function1 BLX sites

The 15 sites below are the complete outer wrapper group. ARMv6 and ARMv7 agree on the operation class and type signature at each paired site.

| Operation | Signature | ARMv6 BLX PC | ARMv7 BLX PC |
|---|---|---:|---:|
| `clear` | `bool(CGRect const&)` | `0x40428` | `0x3F0F4` |
| `clear` | `int(int)` | `0x40470` | `0x3F13C` |
| `clear` | `void(bool)` | `0x404B8` | `0x3F184` |
| `clear` | `bool(ipl::Vector2&)` | `0x40500` | `0x3F1CC` |
| `clear` | `bool(int)` | `0x40548` | `0x3F214` |
| `move_assign` | `int(int)` | `0x43DDC` | `0x42AC0` |
| `move_assign` | `bool(int)` | `0x44110` | `0x42DF4` |
| `move_assign` | `bool(CGRect const&)` | `0x44444` | `0x43128` |
| `move_assign` | `void(bool)` | `0x9240C` | `0x90A88` |
| `move_assign` | `bool(ipl::Vector2&)` | `0xDAEC4` | `0xD9160` |
| `operator()` | `bool(CGRect const&)` | `0x7D690` | `0x7BE38` |
| `operator()` | `bool(int)` | `0x8B1F0` | `0x898C8` |
| `operator()` | `int(int)` | `0xA00C4` | `0x9E6A4` |
| `operator()` | `void(bool)` | `0xD4D30` | `0xD3050` |
| `operator()` | `bool(ipl::Vector2&)` | `0xDB20C` | `0xD94A8` |

The wrappers dispatch to the descriptor manager/invoker pointer. The remaining receiver-specific bound target is reached by the `_mfi` layer below.

## 4. Bound member-function targets recovered through boost::bind

The construction sites call `boost::bind` with a member-function pointer object and a bound `this` pointer. Each member-function pointer is an eight-byte pair in `__DATA,__const`:

- word 0: concrete function address
- word 1: zero this-adjustment/virtual-encoding word

The `bind_t` object stores this pair at its beginning, followed by its bound argument list at `+0x08). The `_mfi` adapter reads the member pointer and invokes the first word. The zero second word and the resulting direct target resolve these callbacks as non-virtual member functions; they are not another vtable dispatch.

### Game and Config callback construction

| Creator and bind callsite | Member-pointer table | Stored pair (function, adjustment) | Resolved target |
|---|---:|---|---|
| Game constructor, rectangle callback 1 — ARMv6 `0x33FC8`, ARMv7 `0x32EF8` | `0x1059C0 / 0x1039C0` | `0x4C4CC / 0x00000000` (V6), `0x4B1AC / 0` (V7) | `Scene::Game::inViewRect(CGRect const&) const` |
| Game constructor, rectangle callback 2 — `0x34064 / 0x32F94` | `0x1059B8 / 0x1039B8` | same pair | same target |
| Game constructor, rectangle callback 3 — `0x34100 / 0x33030` | `0x1059B0 / 0x1039B0` | same pair | same target |
| Game constructor, rectangle callback 4 — `0x3419C / 0x330CC` | `0x1059A8 / 0x1039A8` | same pair | same target |
| Game constructor, rectangle callback 5 — `0x34238 / 0x33168` | `0x1059A0 / 0x1039A0` | same pair | same target |
| Game constructor, integer callback — `0x342D8 / 0x33208` | `0x105998 / 0x103998` | `0x13A84 / 0` (V6), `0x1303C / 0` (V7) | `Scene::Game::GetColIdx(int) const` |
| Game::updateFadeIn, vector callback — `0x18040 / 0x17484` | `0x105990 / 0x103990` | `0xF2A4 / 0` (V6), `0xE928 / 0` (V7) | `Scene::Game::checkScrollLimit(ipl::Vector2&) const` |
| Game::touchEndSelectItemBase — `0x15E6C / 0x1538C` | `0x105960 / 0x103960` | `0x1A6D4 / 0` (V6), `0x19A94 / 0` (V7) | `Scene::Game::IsItemUse(int,int,int) const` |
| Game::touchEnd — `0x31740 / 0x30758` | `0x105958 / 0x103958` | same pair | same target |
| Config::createSwitch, BGM switch — `0x91170 / 0x8F7F0` | `0x1060D8 / 0x1040D8` | `0x91BAC / 0` (V6), `0x90228 / 0` (V7) | `Scene::Config::changeBgmSwitch(bool)` |
| Config::createSwitch, SE switch — `0x91224 / 0x8F8A4` | `0x1060D0 / 0x1040D0` | `0x91B84 / 0` (V6), `0x90200 / 0` (V7) | `Scene::Config::changeSeSwitch(bool)` |
| Config::createSwitch, rotate switch — `0x912DC / 0x8F95C` | `0x1060C8 / 0x1040C8` | `0x91B64 / 0` (V6), `0x901E0 / 0` (V7) | `Scene::Config::changeRotateSwitch(bool)` |

For the `IsItemUse` callback, the stored `bind_t` is a `cmf3` adapter: the function1 exposes one runtime int argument, while the other two method arguments are retained in the `bind_t` argument list. For the other Game callbacks, the function1 runtime argument supplies the sole member-function argument.

The Game methods belong to `/Users/install/Desktop/sqex_har_120214_2122/Classes/Scene/Game.mm`; the Config switch methods belong to `/Users/install/Desktop/sqex_har_120214_2122/Classes/Scene/Config.mm`.

## 5. The three inner member-pointer BLX sites

The `_mfi` adapters themselves contain three BLX-register instructions, distinct from the 15 outer `function1` manager/invoker calls:

| Adapter | ARMv6 BLX PC | ARMv7 BLX PC | Concrete bound target established above |
|---|---:|---:|---|
| `cmf1<bool,Scene::Game,CGRect const&>::call` | `0x43B28` | `0x4280C` | `Scene::Game::inViewRect(CGRect const&) const` |
| `cmf1<bool,Scene::Game,ipl::Vector2&>::call` | `0x43C18` | `0x428FC` | `Scene::Game::checkScrollLimit(ipl::Vector2&) const` |
| `cmf3<bool,Scene::Game,int,int,int>::call` | `0x43C90` | `0x42974` | `Scene::Game::IsItemUse(int,int,int) const` |

In the `cmf1` paths, the indirect target is loaded from the bound member-function pointer before `BLX r12`; the adapter passes the retained `Scene::Game*` as `this`. In the `cmf3` path, the bound pointer and the three integer arguments are unpacked before `BLX r9`.

These three targets are directly corroborated by the member-pointer pairs in the static data tables. The second word in each pair is zero, so the member-pointer call does not use a virtual-vtable encoding or a nonzero `this` adjustment.

## 6. Classification totals and remaining work

The 65 BLX-register sites per slice now break down as follows:

| Proven category | Sites per slice |
|---|---:|
| Caller-supplied TeamConfig callback | 15 |
| Object-vtable dispatch | 19 |
| Boost function1 manager/invoker plus inner bound-member dispatch | 18 |
| **This checkpoint's classified total** | **52** |
| **Later additions documented after this checkpoint** | **11** (shared-count/error-info, exception cleanup and ALUT codecs) |
| **Cumulative total at this checkpoint** | **63 of 65** |
| Two sites subsequently resolved | Animation cmf0 and start→_main |

This closes the actual bind_t member-function targets for the Game/Config callable set. The cmf0 site is subsequently resolved to yas::Animation::isPlayEnd() const; shared-count/exception and ALUT paths are documented in their own notes. The final static BLX-register census is now 65/65 per architecture.

The full function signatures, descriptor-table addresses and member-pointer word pairs are also represented in `docs/BOOST_FUNCTION_INDIRECT_CALL_MANIFEST.json`. The subsequent refcount/exception and ALUT loader classifications are documented separately in `FUNCTION_REFCOUNT_INDIRECT_CALL_NOTES.md` and `ALUT_LOADFILE_DISPATCH_NOTES.md`.


## 7. Additional BX member-pointer target closure

The four non-LR BX tail wrappers are now independently resolved through their incoming member-function pointers: Game integer callback → `GetColIdx`, Config bool callback → one of the three BGM/SE/rotate switch setters, mutable Animation callback → `yas::Animation::update()`, and const Animation callback → `yas::Animation::draw() const`. Their BX PCs, exact member-pointer tables/non-lazy pointer slots, pair values and paired ARMv6/ARMv7 targets are in `docs/FUNCTION_MFI_BX_TARGET_NOTES.md`. This is a separate BX census result and does not change the earlier 65-site BLX-register totals in this note.


## 8. BX manager entry points closed

The five `boost::function1<T>::assign_to_own()` BX r3 transfers are now connected to the exact word-0 manager functions in the five descriptor pairs from section 2. Each source descriptor's low tag bit is tested; the non-inline path masks the tag and loads word 0 before tail dispatch. All manager destinations match exact retained STABS function entries in both slices. Full assign_to_own PCs, table addresses and function signatures: `docs/FUNCTION_BOOST_MANAGER_BX_TARGET_NOTES.md`. These BX transfers are outside the 65-instruction BLX-register census above.
