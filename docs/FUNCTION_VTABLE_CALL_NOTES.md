# Indirect-call analysis — vtable dispatch group

## Confirmed classification

A second distinct BLX-register group consists of **19 vtable-based dispatch sites per architecture**. In these sequences, the code first obtains an object pointer, loads the object's first word as a vtable pointer, loads a function pointer at a fixed vtable byte offset, and branches through that pointer with `BLX`.

The group is separate from the caller-supplied `TeamConfig::getTeamParameter` function-pointer callback group (15 sites per architecture) documented in `FUNCTION_INDIRECT_CALL_NOTES.md`.

| Owning method | ARMv6 BLX PC(s) | ARMv7 BLX PC(s) | Vtable byte offset(s) |
|---|---|---|---|
| `Scene::Game::dialogTouchBegin` | `0xF5D8` | `0xEC54` | `+0x14` |
| `Scene::Game::dialogTouchEnd` | `0xF728` | `0xED9C` | `+0x1C` |
| `Scene::Game::childTouchBegin` | `0x150AC` | `0x14614` | `+0x14` |
| `Scene::Game::childTouchEnd` | `0x161BC` | `0x156C8` | `+0x1C` |
| `Scene::Menu::childTouchBegin` | `0x8C750` | `0x8ADFC` | `+0x14` |
| `Scene::Menu::childTouchEnd` | `0x8C610` | `0x8ACBC` | `+0x1C` |
| `Scene::Explain::childTouchBegin` | `0x92A40` | `0x910B4` | `+0x14` |
| `Scene::Explain::childTouchEnd` | `0x92B2C` | `0x911A0` | `+0x1C` |
| `Scene::Congraturation::touchBegin` | `0xD17AC` | `0xCFB4C` | `+0x14` |
| `Scene::Congraturation::touchEnd` | `0xD16B0` | `0xCFA50` | `+0x1C` |
| `Scene::Explain::changePage` | `0x933F4` | `0x91A68` | `+0x40` |
| `Scene::Free::update` | `0x5F594`, `0x5F5AC` | `0x5DF2C`, `0x5DF44` | `+0x38` |
| `Scene::Free::update` | `0x5F630` | `0x5DFC8` | `+0x3C` |
| `Scene::Free::multiBuyFadeOut` | `0x5BCD8` | `0x5A644` | `+0x3C` |
| `Manager::touchBegin` | `0xE1488` | `0xDF6AC` | `+0x14` |
| `Manager::touchEnd` | `0xE13B8` | `0xDF5DC` | `+0x1C` |
| `Manager::draw` | `0xE11E8` | `0xDF40C` | `+0x0C` |
| `Manager::update` | `0xE21F4` | `0xE03F4` | `+0x08` |

There are seven distinct vtable offsets in this group: `0x08`, `0x0C`, `0x14`, `0x1C`, `0x38`, `0x3C`, and `0x40`.

## Receiver provenance

### Manager → Scene::Base — all four virtual slots resolved across the sceneFactory domain

The Manager map is `unordered_map<int, shared_ptr<Scene::Base>>`, stored at `Manager+0x0C`. Its only two direct population paths are `Manager::init()` and `Manager::startChangeScene(int)`; both call `Manager::sceneFactory(int) const` and assign that returned shared pointer into a map entry. The factory has exactly five concrete constructor branches: key 0 Boot, 1 Title, 2 Free, 3 NetworkMenu and 4 Game. Its only two direct callsites in each complete `__TEXT,__text` slice are V6 `0xE1F88 / 0xE2118` and V7 `0xE0188 / 0xE0318`. Thus the Manager scene-map receiver domain is these five factory classes, not every embedded `Scene::*` vtable in the Mach-O.

The four virtual methods load the selected map `shared_ptr<Scene::Base>`, call `operator->()`, load the returned object's vptr and invoke these fixed slots:

| Manager method | Slot | BLX V6 / V7 | Five concrete target methods |
|---|---:|---|---|
| `Manager::update()` | +0x08 | 0xE21F4 / 0xE03F4 | Boot::update, Title::update, Free::update, NetworkMenu::update, Game::update |
| `Manager::draw() const` | +0x0C | 0xE11E8 / 0xDF40C | Boot::draw, Title::draw, Free::draw, NetworkMenu::draw, Game::draw |
| `Manager::touchBegin` | +0x14 | 0xE1488 / 0xDF6AC | Base::touchBegin for Boot; Title/Free/NetworkMenu/Game::touchBegin |
| `Manager::touchEnd` | +0x1C | 0xE13B8 / 0xDF5DC | Base::touchEnd for Boot; Title/Free/NetworkMenu/Game::touchEnd |

All twenty vtable words have been read directly from the five concrete `__ZTV` tables in each architecture slice. Their exact target addresses, raw bytes, symbol/address-point identities, factory keys, C1/C2 constructor entries and per-site vptr/slot/BLX PCs are in `docs/FUNCTION_MANAGER_VTABLE_TARGET_NOTES.md`. This replaces the earlier open statement that only the Manager receiver type was known.

### Scene::Free — +0x38/+0x3C targets resolved

The `Scene::Free::Free()` C2 constructor installs the actual vptr at object offset zero: vtable symbol `__ZTVN5Scene4FreeE` is V6/V7 `0x105C30 / 0x103C30`; its +8 address point is `0x105C38 / 0x103C38`. The constructor's vptr stores are V6 `0x61B54` and V7 `0x60454`.

Direct raw reads of that vtable resolve slot +0x38 to `Scene::Free::dispType() const` (V6/V7 `0x62238 / 0x60B14`) and +0x3C to `Scene::Free::setDispType(int)` (`0x62248 / 0x60B20`). All four Free callsites are now concrete: two +0x38 queries in `update()`, a +0x3C setter with argument 0 in `update()`, and a +0x3C setter with argument 3 in `multiBuyFadeOut()` after `initMapState()`. The first query gates the second; the second result is decremented and enters a bounded switch-like branch. Exact raw bytes and paired PCs: `docs/FUNCTION_FREE_VTABLE_TARGET_NOTES.md`.

### Scene touch-control objects

The Game, Menu, Explain and Congraturation touch handlers all have the same proven dispatch shape:

- A branch-selected object pointer is formed from the owning scene state or a saved local.
- The first word at that pointer is loaded as the vtable pointer.
- Slot `+0x14` is used by the corresponding begin handler and slot `+0x1C` by the end handler.
- The chosen slot is loaded into a general register and invoked with `BLX`; the object pointer is passed as `this` in `r0`.

Game dialog `touchBegin` and `touchEnd` select their receiver through the `Game+0xA87C` selector branch; `Game+0x4188` is only the TextWindow object used for selector 8/9, not the universal receiver. For selector 3, both handlers form intermediate `Game+0xE90`, add `+0x0C`, and load the vptr at the embedded `Scene::ItemGet` object `Game+0xE9C`. The ItemGet constructor establishes that vptr. In both slices, begin slot `+0x14` resolves to `Scene::ItemGet::touchBegin` (V6/V7 `0x99284 / 0x978CC`) and end slot `+0x1C` resolves to `Scene::ItemGet::touchEnd` (`0x99534 / 0x97B78`). Other selector-specific slot contents are not inferred from this one branch. Game child touch, Menu child touch, Explain child touch and Congraturation touch select their receiver from method-specific branch paths; their receiver classes and slot targets remain separately bounded.



### Game dialog begin/end — selector-specific receiver map

Both `Scene::Game::dialogTouchBegin` and `dialogTouchEnd` branch on `Game+0xA87C`; neither has a single fixed receiver. Their constructor-established receiver/vptr map is:

| Selector | Effective receiver | Class | Vptr V6 / V7 |
|---|---|---|---|
| 3 | `Game+0xE90 + 0x0C = Game+0xE9C` | `Scene::ItemGet` | `0x106214 / 0x104214` |
| 4 | `Game+0xDB4` | `Scene::EventMessageWindow` | `0x106BB0 / 0x104BB0` |
| 5 | `Game+0xBC4` | `Scene::EventText` | `0x105EB0 / 0x103EB0` |
| 6 | `Game+0x11E8` | `Scene::FullItemMessage` | `0x106868 / 0x104868` |
| 7 | `Game+0x123C` | `Scene::ReplaceItem` | `0x1068BC / 0x1048BC` |
| 8 or 9 | `Game+0x4188` | `Scene::TextWindow` | `0x106C04 / 0x104C04` |

The `Game+0x4188` address belongs to the selector-8/9 TextWindow branch only. It must not be used as the common receiver for dialog begin/end. For selector 3, the exact BLX target words remain `+0x14 → ItemGet::touchBegin` and `+0x1C → ItemGet::touchEnd`, with raw values and slot addresses listed above. Other branch-specific begin/end slot words are not inferred.

### Scene::Congraturation::touchBegin / touchEnd receiver selection

Both methods use the selector field `Congraturation+0x890`; selector -1 returns early. Selectors 0–4 select five constructor-backed embedded receivers: RankList (`+0x04`), TotalRank (`+0x5E8`), AddScenario (`+0x688`), AddEpilogue (`+0x6E0`) and AllSRankClear (`+0x734`). Their constructors establish the paired V6/V7 vptrs. Both methods have all raw slot words recovered: `touchBegin` uses +0x14 and `touchEnd` +0x1C, with each selector resolving to the correspondingly named child method. Selectors greater than 4 set the receiver to zero before the common vptr load and are recorded as invalid-state fallback, not as a class. Full switch PCs, vptr stores, raw slot addresses and targets: `docs/FUNCTION_CONGRATURATION_TOUCH_BLX_TARGET_NOTES.md`.

### Scene::Explain child-touch begin/end — all receiver branches and raw slots resolved

Both methods read `Explain+0x8E4`. Selectors 0/1/>5 use ExplainOverview (+0x04), selector 2 ExplainRule (+0x9C), 3 ExplainControl (+0x134), 4 ExplainMode (+0x1E0) and 5 ExplainSpecialBase (+0x28C). The five child C2 constructors establish the actual vptrs; the raw begin +0x14 and end +0x1C words are resolved to all ten exact class methods in ARMv6/ARMv7. Unlike Menu, out-of-range selectors fall back to ExplainOverview rather than a null receiver. Full constructor entries/store PCs, dispatch PCs, raw bytes and targets: `docs/FUNCTION_EXPLAIN_CHILD_TOUCH_BLX_TARGET_NOTES.md`.

### Scene::Explain::changePage — all five +0x40 targets resolved

`Scene::Explain::changePage(int)` compares the requested selector with `Explain+0x8E4` and returns immediately when unchanged. Otherwise it stores the new selector and uses the same receiver branches as Explain child touch: 0/1/>5 → ExplainOverview (+0x04), 2 → ExplainRule (+0x9C), 3 → ExplainControl (+0x134), 4 → ExplainMode (+0x1E0), 5 → ExplainSpecialBase (+0x28C). Each selected vptr's raw +0x40 word resolves to that class's exact `show()` method in both ARM slices. After `show()`, the method calls Button::up() on all six navigation buttons, then lowers the button indexed by the stored selector. The six-element Boost.Array operator[] bounds check asserts on selector >5 (file `/Library/boost_1_46_1/boost/array.hpp`, line 121, expression `i < N && "out of range"`); the earlier fallback to ExplainOverview does not normalize that index. Exact slot bytes, show() addresses, button order and assertion strings: `docs/FUNCTION_EXPLAIN_CHANGE_PAGE_VTABLE_NOTES.md`.

## What this closes — and what it does not

The vtable-load sequence proves the classification of these 19 sites per architecture as vtable-based dispatch rather than arbitrary function-pointer calls. For the Manager group, the receiver is explicitly a `Scene::Base*`; for Free it is the current scene object; for touch/control and Explain page changes, it is the branch-selected object pointer. The Game dialog selector-3 begin/end slots are concrete ItemGet targets; all Game/Menu/Explain/Congraturation child begin/end selector routes now have constructor-backed receivers and exact raw slot targets. Remaining dynamic vtable questions such as Explain::changePage +0x40 and the Manager/Free target names remain open.

The 19-site vtable group is only one part of the full BLX-register census. `FUNCTION_INDIRECT_FINAL_REMAINDER_MANIFEST.json` accounts for **65/65** BLX-register instructions per slice, with **zero unclassified**. The other 46 sites are classified in the TeamConfig callback, Boost.Function/member-pointer, shared-count/error-info, deleting-destructor, ALUT, animation-predicate and startup-entry notes. “Unclassified” must not be used to mean “concrete dynamic target not yet recovered”: those are separate states.

## Next bounded vtable-target work

The four Manager virtual sites are now resolved across the complete five-class sceneFactory domain. The next bounded vtable target work is the remaining Game dialog begin/end receiver slots: `Game+0xA87C` selectors 4–7 and 8/9 already have constructor-backed vptr maps, but their raw +0x14/+0x1C words are not assigned from the selector-3 ItemGet pair. Read those branch-specific `__DATA,__const` words independently, match each to STABS and preserve the TextWindow-only selector 8/9 boundary. The Boost.Function/type-erasure family remains separate in `BOOST_FUNCTION_INDIRECT_CALL_NOTES.md` and its manifest.


### Scene::Menu child-touch receiver selection

The four Menu touch handlers share selector field `Menu+0xDC4`. Valid selectors 1/2/5 use the embedded `Scene::MessageWindow` at `Menu+0xB80`; selector 3 uses `Scene::Config` at `Menu+0x04`; selector 4 uses `Scene::Explain` at `Menu+0x290`. Their constructor-established vptrs are recorded in `docs/FUNCTION_MENU_CHILD_TOUCH_BX_TARGET_NOTES.md`. This is a branch-selected receiver set, not one universal receiver. The two BX methods' +0x18/+0x20 target words are fully resolved there; this receiver map alone does not assign begin/end +0x14/+0x1C slot words.


### Scene::Menu child-touch begin/end — selector-specific BLX slots resolved

Both `Scene::Menu::childTouchBegin` and `childTouchEnd` read `Menu+0xDC4` and use the same five-way receiver table: selectors 1/2/5 → MessageWindow (`Menu+0xB80`), selector 3 → Config (`Menu+0x04`), selector 4 → Explain (`Menu+0x290`). The invalid raw selector path selects a null receiver, logs, then reaches the unguarded common vptr load. The raw begin slot `+0x14` and end slot `+0x1C` are now resolved for all three concrete receiver classes in both ARM slices; all six words match exact STABS function entries. Full paired addresses and raw bytes: `docs/FUNCTION_MENU_CHILD_TOUCH_BLX_TARGET_NOTES.md`. This is separate from the already-resolved move/cancel slots `+0x18/+0x20`.

### Scene::Game child-touch begin/end — all nine receiver branches and raw slots resolved

Both methods read `Game+0xA844`. The branch table is not interchangeable with Game child move/cancel: begin selector 6 writes two input words to Game +0xA628/+0xA62C, while end selector 6 calls `touchEndSelectHeadBase`; selector 4 calls MapView directly and selector 16 calls the corresponding direct Item Base helper. The shared virtual receiver branches are selectors 0 → IntroductionText, 5 → BaseSelectInfo, 12 → ItemSelect, 13 → ItemUsed, 17 → Menu, 18 → Result, 19 → GameOver, 20 → Ending and 21 → Congraturation. All nine constructor-established vptrs and all eighteen raw +0x14/+0x1C words match exact child-class STABS entries in ARMv6/ARMv7. Selectors 9/10/15 use a zero-receiver diagnostic path; the begin method also uses it for >22, whereas end returns for >22. Detailed selector routes, constructor vptr stores, raw words and PCs: `docs/FUNCTION_GAME_CHILD_TOUCH_BLX_TARGET_NOTES.md`.

### Scene::Explain child-touch receiver selection

All four Explain touch handlers share selector field `Explain+0x8E4`: selectors 0/1/>5 use ExplainOverview at +0x04, selector 2 ExplainRule at +0x9C, selector 3 ExplainControl at +0x134, selector 4 ExplainMode at +0x1E0, and selector 5 ExplainSpecialBase at +0x28C. Constructor-established vptrs are recorded in `docs/FUNCTION_EXPLAIN_CHILD_TOUCH_BX_TARGET_NOTES.md`. This is a branch-selected receiver set. The BX move/cancel +0x18/+0x20 slot words are resolved there; do not infer begin/end BLX +0x14/+0x1C contents from them.


### Scene::Congraturation::touchBegin / touchEnd — all receiver branches and raw slots resolved

Both callbacks use `Congraturation+0x890`, with selector -1 returning early and selectors 0–4 selecting RankList (+0x04), TotalRank (+0x5E8), AddScenario (+0x688), AddEpilogue (+0x6E0) and AllSRankClear (+0x734). Each embedded constructor establishes its own vptr. Raw +0x14 begin and +0x1C end words are resolved to the corresponding child-class methods in both slices. Selectors >4 take a zero-receiver fallback and are not assigned a concrete target. Full PC, constructor, vptr and slot tables: `docs/FUNCTION_CONGRATURATION_TOUCH_BLX_TARGET_NOTES.md`.
