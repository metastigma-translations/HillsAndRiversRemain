# ARMv6/ARMv7 BX tail-transfer census

Date: 2026-12-14

## Source identity and method

- Original archive SHA-256: a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62.
- Universal Mach-O SHA-256: fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de.
- Function-catalogue SHA-256: f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a.
- Both complete __TEXT,__text sections were scanned at 4-byte alignment for ARM BX Rm encodings.
- The complete BX instruction-PC sets were independently compared with LLVM 17.0.0 llvm-objdump --macho --arch=armv6|armv7 -d; both sets match exactly.

## Whole-slice counts

| BX census | ARMv6 | ARMv7 |
|---|---:|---:|
| All BX-register instructions | 814 | 802 |
| BX LR (return transfers) | 781 | 769 |
| BX through a non-LR register | 33 | 33 |
| Non-LR transfers attributed to STABS functions | 32 | 32 |
| Non-LR transfers outside retained STABS function spans | 1 | 1 |
| LLVM-disassembled BX PCs | 814 | 802 |
| Scanner/disassembly missing or extra PCs | 0 / 0 | 0 / 0 |

All 33 non-LR transfers in each slice are unconditional (AL). Register distribution is identical: BX r3 = 28, BX r12 = 3, and BX r2 = 2. Across the 32 STABS-attributed sites, each paired owner/register group has the same function-relative instruction offset in ARMv6 and ARMv7. The remaining site is the unowned startup start transfer (0x2938 / 0x20D0).

## Classification of the 33 non-LR transfers

### 1. Object-vtable slot tail dispatch — 23 per slice

These sites load a receiver's vtable pointer, load the selected slot, then tail-transfer through BX r3. The table records the observed slot offset, not a guessed concrete override target.

| Owner / operation | Vtable slot | ARMv6 BX | ARMv7 BX |
|---|---:|---:|---:|
| boost::detail::sp_counted_base::destroy() | +0x04 | 0x8428 | 0x7B6C |
| Scene::Game::dialogTouchMove() | +0x18 | 0xF674 | 0xECEC |
| Scene::Game::dialogTouchCancel() | +0x20 | 0xF7C4 | 0xEE34 |
| Scene::Game::childTouchCancel() | +0x20 | 0x14668 | 0x13C04 |
| Scene::Game::childTouchMove() | +0x18 | 0x14EB8 | 0x14424 |
| Scene::Free::restoreTransaction() | +0x24 | 0x5A69C | 0x590C4 |
| Scene::Menu::childTouchCancel() | +0x20 | 0x8C564 | 0x8AC10 |
| Scene::Menu::childTouchMove() | +0x18 | 0x8C6A4 | 0x8AD50 |
| Scene::Explain::childTouchMove() | +0x18 | 0x92AAC | 0x91120 |
| Scene::Explain::childTouchCancel() | +0x20 | 0x92B98 | 0x9120C |
| Scene::Explain::update() | +0x08 | 0x93650 | 0x91CC4 |
| Scene::Explain::draw() | +0x0C | 0x938D0 | 0x91F44 |
| Scene::Congraturation::touchMove() | +0x18 | 0xD1724 | 0xCFAC4 |
| Manager::connectFailed() | +0x34 | 0xE1218 | 0xDF43C |
| Manager::connected() | +0x30 | 0xE1244 | 0xDF468 |
| Manager::setDispType(int) | +0x3C | 0xE1278 | 0xDF49C |
| Manager::addRestoreTransaction(NSString*) | +0x2C | 0xE12A4 | 0xDF4C8 |
| Manager::addFailedTransaction(NSString*,NSString*) | +0x28 | 0xE12D8 | 0xDF4FC |
| Manager::addCompleteTransaction(NSString*) | +0x24 | 0xE130C | 0xDF530 |
| Manager::touchCancel() | +0x20 | 0xE1348 | 0xDF56C |
| Manager::touchMove() | +0x18 | 0xE1418 | 0xDF63C |
| boost::get_deleter<sp_ms_deleter<ipl::SoundEffect>>() | +0x10 | 0xE2D5C | 0xE0F5C |
| boost::detail::sp_counted_impl_p<Scene::Base>::dispose() | +0x04 | 0xE3AB4 | 0xE1CA0 |

### 2. Tagged Boost.Function manager tail dispatch — 5 per slice

All five sites have the same instruction shape: clear the low tag bit from the incoming manager/object pointer (bic r9, r3, #1), load the first word of the resulting descriptor (ldr r3, [r9]), then tail-transfer with bx r3. Each is at function-relative offset +0x40.

| Owner | ARMv6 BX | ARMv7 BX |
|---|---:|---:|
| boost::function1<bool, CGRect const&>::assign_to_own | 0x40598 | 0x3F264 |
| boost::function1<int, int>::assign_to_own | 0x405DC | 0x3F2A8 |
| boost::function1<bool, int>::assign_to_own | 0x40804 | 0x3F4D0 |
| boost::function1<void, bool>::assign_to_own | 0x92128 | 0x907A4 |
| boost::function1<bool, ipl::Vector2&>::assign_to_own | 0xDAE08 | 0xD90A4 |

The call target is read through the descriptor; this census does not infer a concrete target from the function-template name alone.

### 3. Boost _mfi member-function-pointer tail dispatch — 4 per slice

| Wrapper | BX register | ARMv6 BX | ARMv7 BX | Function-relative offset |
|---|---:|---:|---:|---:|
| boost::_mfi::cmf1<int, Scene::Game, int>::call<...> | r12 | 0x43B94 | 0x42878 | +0x38 |
| boost::_mfi::mf1<void, Scene::Config, bool>::operator() | r12 | 0x92234 | 0x908B0 | +0x38 |
| boost::_mfi::mf0<void, yas::Animation>::operator() | r2 | 0xDEBC4 | 0xDCE20 | +0x24 |
| boost::_mfi::cmf0<void, yas::Animation>::operator() | r2 | 0xDEDA0 | 0xDCFFC | +0x24 |

The wrappers compute/select a member-function target and finish with a non-linking BX. Exact dynamic member targets remain a separate pointer-table/caller provenance task.

### 4. Startup indirect transfer — 1 per slice

| Label | BX register | ARMv6 | ARMv7 |
|---|---:|---:|---:|
| Mach-O start (not attributed to an STABS function) | r12 | 0x2938 | 0x20D0 |

The preceding instructions resolve a PC-relative pointer and load the final branch target indirectly. The transfer is retained as a separate startup site; it is not assigned to a project function.

## Interpretation and next bounded work

- All 33 non-LR BX sites are control transfers, not returns. The 781/769 BX LR sites are counted separately.
- The 23 vtable-slot sites identify exact receiver-slot dispatches, but do not by themselves identify concrete targets because the runtime receiver class selects the vtable.
- All five Boost.Function manager sites now resolve to exact manager function entries through the descriptor's word-0 pointer in __DATA,__data. The five concrete bind_t/functor_manager types and paired table addresses are in docs/FUNCTION_BOOST_MANAGER_BX_TARGET_NOTES.md. They remain distinct from the descriptor word-1 invoker targets used by operator().
- The four Boost _mfi sites now have exact member-function target provenance: Game cmf1 → GetColIdx; Config mf1 → the three bound BGM/SE/rotate setters; Animation mf0 → update(); Animation cmf0 → draw() const. All member-pointer adjustment words are zero. Exact slot values and callsites: docs/FUNCTION_MFI_BX_TARGET_NOTES.md.
- The startup start transfer remains outside STABS ownership.

This is a static ARM-state census. It does not claim that every dynamic target or runtime receiver class has been resolved.


## Startup transfer target: imported _exit

The unowned startup BX is now symbolically resolved in both slices through the actual __DATA,__nl_symbol_ptr entry and LC_DYSYMTAB indirect-symbol table. ARMv6 calculates slot 0x1010FC; ARMv7 calculates 0xFF0FC. Both are slot index 56, indirect-symbol index 258 and nlist symbol 25241 named _exit. The on-disk pointer words are zero, so the result is an import-symbol identification, not a runtime-bound target address. Full PC-relative arithmetic and section metadata: docs/FUNCTION_STARTUP_BX_TARGET_NOTES.md. This is separate from the preceding startup BLX to _main.


## Fixed receiver closure: Scene::Free::restoreTransaction

Historical early checkpoint: the fixed `Scene::Free::restoreTransaction()` site (+0x24) was the first concrete target map. Later receiver-closure sections in this file supersede the intermediate BX coverage counts; the final authoritative status is **23/23 resolved, zero remain**.


## Partial concrete receiver map: Game dialogTouchMove / dialogTouchCancel

All six selector branches are now constructor-backed and the corrected order is selector 3 ItemGet (+0xE9C), 4 FullItemMessage (+0x11E8), 5 ReplaceItem (+0x123C), 6 EventMessageWindow (+0xDB4), 7 EventText (+0xBCC, via +0xBC0 then +0x0C), and 8/9 TextWindow (+0x4188). Both Game dialog BX instruction sites have exact +0x18/+0x20 targets for every selector. The previous labels for selectors 4–7 were rotated; the corrected raw slot tables are in `docs/FUNCTION_GAME_DIALOG_BX_TARGET_NOTES.md`.


Selector-3 Game dialog touch dispatch is now resolved: all four callbacks first compute the intermediate Game+0xE90 and then add 0x0C before loading the vptr, so the final receiver is the embedded ItemGet at Game+0xE9C. Its constructor-established vtable entries resolve begin/move/end/Base-cancel in slots +0x14/+0x18/+0x1C/+0x20. See docs/FUNCTION_GAME_DIALOG_BX_TARGET_NOTES.md.


The paired ARM immediate census finds 12 uses per slice of ADD #0xE90, and every path then adds +0x0C to reach Game+0xE9C. These are intermediate address calculations for the ItemGet object, not accesses to a separate E90 field. See docs/FUNCTION_GAME_DIALOG_BX_TARGET_NOTES.md.


The embedded ItemGet vtable has now been independently extracted and tied to selector-3's actual receiver: the callback branches compute Game+0xE90 then +0x0C before vptr dereference, yielding Game+0xE9C, where the ItemGet constructor installs the matching vptr. The four slot targets resolve begin/move/end/Base cancel in both slices; see docs/FUNCTION_GAME_DIALOG_BX_TARGET_NOTES.md.


## Paired Game dialog BLX cross-reference

The two Game dialog BLX-register vtable sites are distinct from the BX tail-transfer census above: `dialogTouchBegin` (V6/V7 `0xF5D8 / 0xEC54`, slot +0x14) and `dialogTouchEnd` (`0xF728 / 0xED9C`, slot +0x1C). For selector 3 both resolve through the same intermediate `Game+0xE90 +0x0C = Game+0xE9C` receiver to `Scene::ItemGet::touchBegin` / `touchEnd`; the raw slot words and effective addresses are in `docs/FUNCTION_GAME_DIALOG_BX_TARGET_NOTES.md`. This does not add either BLX instruction to the 33 non-LR BX-per-slice count.


## Game child-touch BX receiver map

The complete paired `Game::childTouchMove` / `Game::childTouchCancel` selector routes are recorded in `docs/FUNCTION_GAME_CHILD_TOUCH_BX_TARGET_NOTES.md`. Both callbacks use selector field Game+0xA844; nine embedded receiver classes have constructor-established vptrs and exact slot +0x18/+0x20 targets in both slices. Direct MapView calls, two direct Game helpers, early returns and null-sentinel branches are kept separate from vtable calls.

Historical intermediate checkpoint: ten of the 23 sites had complete constructor-backed maps at this point. Subsequent Explain, Manager and Boost shared-count/deleter closures are recorded below; final status is **23/23 resolved**.


## Scene::Menu child-touch receiver and target closure

The two Menu BX sites are now resolved for all valid raw selectors 1–5 using Menu+0xDC4. Selectors 1/2/5 choose the embedded MessageWindow at Menu+0xB80; selector 3 chooses Config at Menu+0x04; selector 4 chooses Explain at Menu+0x290. Constructor-established vptrs and raw slot +0x18/+0x20 words identify exact move/cancel targets in both slices. Invalid values select a null sentinel, log, then reach the common vptr-load block and are not assigned a class. Full paired PCs, constructor writes, slot addresses and raw words: `docs/FUNCTION_MENU_CHILD_TOUCH_BX_TARGET_NOTES.md`.


## Scene::Explain child-touch receiver and target closure

The Explain BX pair is now resolved for all selector routes using selector field Explain+0x8E4. Selectors 0/1/>5 choose ExplainOverview at Explain+0x04; selector 2 chooses ExplainRule at +0x9C; selector 3 ExplainControl at +0x134; selector 4 ExplainMode at +0x1E0; selector 5 ExplainSpecialBase at +0x28C. Constructor-established vptrs and raw slot +0x18/+0x20 words identify exact move/cancel targets in both slices; inherited Base::touchCancel entries are recorded by their actual raw words. The begin/end BLX methods share the receiver map, but their +0x14/+0x1C slot words remain separately unassigned. Full paired evidence: `docs/FUNCTION_EXPLAIN_CHILD_TOUCH_BX_TARGET_NOTES.md`.


## Scene::Congraturation::touchMove — five receiver branches and +0x18 targets resolved

`Scene::Congraturation::touchMove` reads `Congraturation+0x890`, returns early for selector -1, and selects the same five constructor-backed child objects as `touchBegin/touchEnd`: selectors 0–4 choose RankList (+0x04), TotalRank (+0x5E8), AddScenario (+0x688), AddEpilogue (+0x6E0) and AllSRankClear (+0x734). It then reads slot +0x18 and tail-transfers through BX r3. All five raw words match exact child-class `touchMove` STABS entries in ARMv6/ARMv7. Selector >4 takes a zero-receiver fallback into the common unguarded vptr load. Full branch PCs, vptrs, raw bytes and targets: `docs/FUNCTION_CONGRATURATION_TOUCHMOVE_BX_TARGET_NOTES.md`.

Historical intermediate checkpoint: Manager brought the object-vtable BX receiver count to 20/23. The final three Boost shared-count/deleter sites are resolved in the final closure section below.


## Scene::Explain::update / draw — selector-specific child receiver slots resolved

Both Explain object-vtable BX sites select the same embedded child receiver from `Explain+0x8E4`: selectors 0/1/>5 → ExplainOverview (+0x04), 2 → ExplainRule (+0x9C), 3 → ExplainControl (+0x134), 4 → ExplainMode (+0x1E0), 5 → ExplainSpecialBase (+0x28C). `update()` reads slot +0x08; `draw() const` reads slot +0x0C after direct background/frame/button drawing. All ten raw slot words match exact child-class STABS functions in ARMv6/ARMv7. Full branch PCs, vptrs, raw bytes and targets: `docs/FUNCTION_EXPLAIN_UPDATE_DRAW_BX_TARGET_NOTES.md`.

Historical intermediate checkpoint: this Explain::update/draw addition brought the census to 12/23 at that time. The Manager and Boost refcount closures below supersede it.


## Manager → Scene::Base — eight BX tail sites resolved across the five factory scenes

The Manager scene map at +0x0C returns a `shared_ptr<Scene::Base>`; all eight sites call `unordered_map::at(Manager+0x04)`, then `shared_ptr<Scene::Base>::operator->()`, load the returned vptr and tail-transfer through BX. The receiver domain remains the same five-class sceneFactory set already proven for the Manager BLX methods: Boot, Title, Free, NetworkMenu and Game.

The eight methods and slot offsets are:
- `connectFailed()` +0x34
- `connected()` +0x30
- `setDispType(int)` +0x3C
- `addRestoreTransaction(NSString*)` +0x2C
- `addFailedTransaction(NSString*,NSString*)` +0x28
- `addCompleteTransaction(NSString*)` +0x24
- `touchCancel()` +0x20
- `touchMove(vector<pair<CGPoint,CGPoint>> const&)` +0x18

The raw words for all eight slots were independently read from the five concrete scene vtables in ARMv6/ARMv7: forty values per slice, eighty total. This identifies inherited Base implementations and concrete overrides rather than inferring target names from the slot offset. Free overrides all eight; Title overrides touchMove/touchCancel; NetworkMenu overrides touchMove; Game overrides touchMove/touchCancel; the other listed targets inherit Base where the raw word confirms the Base entry. `touchCancel` additionally requires Manager+0x11C == -1. `touchMove` requires Manager+0x40 == 0 and Manager+0x11C == -1. The argument forwarding details are recorded per method in the dedicated note.

Full vptr/slot/BX PCs, guard instructions, raw bytes, decoded targets and exact STABS names: `docs/FUNCTION_MANAGER_BX_TARGET_NOTES.md` and machine-readable `docs/FUNCTION_MANAGER_BX_TARGET_MANIFEST.json`.

Historical intermediate checkpoint: the three Boost shared-count/deleter sites were the last receiver-dependent entries. Their exact closures and the final 23/23 count are in the next section.


## Final 23/23 closure — all object-vtable BX receiver and target sites resolved

The last three dynamic receiver paths are now independently resolved from the original Mach-O, constructor-installed vptrs, raw `__DATA,__const` words and exact STABS function entries:

1. `sp_counted_base::destroy()` loads slot +0x04 on the complete control-block object. Six concrete control-block vtables are present and constructor-backed: BackGroundMusic::Impl, SoundEffect::Impl, Texture, BackGroundMusic, the SoundEffect custom-deleter block, and Scene::Base. Each +0x04 word targets that exact derived control-block destructor.
2. `boost::get_deleter<sp_ms_deleter<SoundEffect>>()` loads slot +0x10 from the control block in a `make_shared<SoundEffect>` path. The path constructs `sp_counted_impl_pd<SoundEffect*, sp_ms_deleter<SoundEffect>>` before calling the wrapper; its raw +0x10 word is the exact typed `get_deleter(type_info const&)` target.
3. `sp_counted_impl_p<Scene::Base>::dispose()` loads the managed Scene* from control-block +0x38 and calls that object's vtable slot +0x04. Manager::sceneFactory bounds the receiver to Boot, Title, Free, NetworkMenu and Game; all five raw words match the corresponding exact STABS destructors.

Full vptr stores, call PCs, guard paths, raw bytes and target names: `docs/FUNCTION_BOOST_SHARED_COUNT_BX_TARGET_NOTES.md`; machine-readable table: `docs/FUNCTION_BOOST_SHARED_COUNT_BX_TARGET_MANIFEST.json`.

**Final object-vtable BX status: 23/23 receiver- and target-resolved, zero remaining** in ARMv6 and ARMv7. This 23-site count excludes the separate five Boost.Function manager, four Boost `_mfi` and one startup BX categories. The independent BLX-register instruction census remains 65/65 classified.
