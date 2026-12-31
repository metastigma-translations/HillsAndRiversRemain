# Bomb item runtime — ordered five-slot resolution

Status: portable data/runtime resolver implemented; CI result is recorded in `docs/RESEARCH_STATUS.md`. This is not the live Game/update or BombAnimation renderer integration.

## Native entry and prerequisites

The original universal Mach-O contains matching ARMv6 and ARMv7 control flow.

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| `Scene::Game::updateBombItem()` entry | `0x16A48` | `0x15F28` |
| Game +0xA806 gate, `BombAnimation::update()`, animation-list gate | `0x16A5C–0x16A84` | `0x15F3C–0x15F64` |
| STATE_DATA target/timer checks and target BASE_DATA lookup | `0x16AA8–0x16AE4` | `0x15F88–0x15FC4` |
| Sally temporary addition to reduction seed | `0x16AF0–0x16B34` | `0x15FD8–0x16014` |
| Variant arithmetic | `0x16B3C–0x16B84` | `0x16018–0x16060` |
| Owner-slot clamp | `0x16B84–0x16BC0` | `0x16064–0x160A0` |
| Game +0xA808 counter | `0x16BC0–0x16C20` | `0x160A0–0x16100` |
| Game +0xA80C counter and active-slot/Sally branch | `0x16C24–0x16DD8` | `0x16104–0x162B8` |
| Provisional army `ArmyInit` and Sally-flag clear | `0x16DB4–0x16DD4` | `0x16294–0x162B4` |
| Five-slot loop completion | `0x16DD8–0x16DE4` | `0x162B8–0x162C4` |
| BASE_DATA +0x1C attacker-slot check | `0x16DE8–0x16E0C` | `0x162C8–0x162EC` |
| Bomb target/timer clear and Game +0xA806 completion | `0x16E10–0x16E4C` | `0x162F0–0x1632C` |
| Ordinary soldier/dispatch subtraction path | `0x16E50–0x16E70` | `0x16330–0x16350` |

The resolver is entered only while Game +0xA806 is nonzero. The native method updates BombAnimation first and then checks its animation collection/list. An empty list returns early and leaves +0xA806 unchanged. The portable API therefore takes an explicit `animationHasPendingEffects` input; its caller must already have performed the BombAnimation update and supply the observed queue/list gate.

## Data flow

For each of four STATE_DATA rows, in state order 0..3, native code resolves only when:

- STATE_DATA +0x08 (Bomb target BASE_DATA index) is not -1;
- STATE_DATA +0x3C[7] (Bomb timer) equals -1, the expired-but-awaiting-resolution sentinel.

The initial reduction input is the target's BASE_DATA soldier slot 0 (+0x08). Only when Game +0xA7E8 is 0 and `IsSallyBase(target)` succeeds does native code add the provisional army's ARMY_DATA +0x08 from Game +0xABB8. That army amount contributes to the temporary arithmetic input; it is not a sixth BASE_DATA slot.

STATE_DATA +0x0C selects the shared reduction amount:

- tier 0: ARM 32-bit sign-adjust then arithmetic shift, which is floor(n/2) for ordinary nonnegative troop counts;
- tier 1: calculate 3n in the ARM word, conditionally add 3 when the product is negative, then arithmetic shift by two; this is floor(3n/4) for ordinary nonnegative values;
- tier 2: n;
- other selectors leave the initialized reduction at zero.

The method then walks BASE_DATA soldier slots 0,1,2,3,4 in that order. Physical slot 4 maps to owner index -1. When the current mapped slot is the target base's owner slot, the shared reduction is clamped to min(d,n-1) before that slot is mutated. Later slots use the clamped value; earlier slots have already consumed the original value. This must not be rewritten as five independent percentages or per-slot multiplication.

## Counters

The two Game integers at +0xA808 and +0xA80C are preserved as raw counters; their higher-level semantic meaning is not established by the binary trace.

- +0xA808 receives the current shared d on each slot iteration when active state equals the STATE_DATA row currently being resolved.
- +0xA80C receives d on the one iteration where active state equals the physical slot index.
- Both counters use native 32-bit addition followed by a signed upper clamp at 99999.

## Soldier and dispatch writes

For ordinary slots, native code directly subtracts d from the matching BASE_DATA soldier slot and BASE_DATA +0x8C dispatch-pool word. There is no generic zero floor; a result may become negative.

The exception is the active physical slot when `IsSallyBase(target)` is true:

1. Subtract d from its current garrison.
2. If the base owner is the active state, clamp the result to at least 1. If the selected Sally base is owned by a different same-team state, clamp the result to at least zero.
3. Subtract d from provisional ARMY_DATA +0x08 and clamp a negative result to zero.
4. Store the new garrison and new provisional-army amount.
5. Overwrite the active state's dispatch pool with new garrison + new provisional-army amount.
6. If provisional army +0x08 reaches zero, call ArmyInit(Game +0xABB8), then clear Game byte +0xA698.

ArmyInit is a partial reset: only ARMY_DATA +0x00=-1, +0x04=-1, +0x08=0 are written. Its own Game +0xA800 match field is cleared only when it equals the freed army index. The Bomb callsite does not clear Game +0xABB8, so the scalar may remain stale after +0xA698 becomes zero. This Sally path does not write BASE_DATA +0xA0 pending-send.

## Battle marker and completion

After the five-slot loop, BASE_DATA +0x1C is read as the attacking state index. If it is not -1, native code reads this same base's soldier slot at +0x08 + 4*attackerState. If that soldier slot equals zero, it writes -1 to +0x1C. This is **not** an ARMY_DATA lookup and does not initialize an army.

The current STATE_DATA Bomb target +0x08 is then set to -1 and effect timer +0x3C[7] to zero. Variant +0x0C remains unchanged. After the four-state loop, Game +0xA806 is cleared to zero.

## Portable implementation

The core implementation is `MapRouteRuntime::applyBombItemUpdateAfterAnimation(bool, BombItemRuntimeState&, SallyModeRuntimeState&)` in `core/game/map_route_runtime.hpp`.

- `BombItemRuntimeState` in `core/game/bomb_item_runtime.hpp` retains Game +0xA806, the two +0xA808/+0xA80C integers, and Game +0xA800, all as explicit raw values.
- `StateDataRuntime` retains Bomb target, variant +0x0C and timer slot 7, including suspend restore/export.
- `BaseRuntimeState` retains five soldier slots and the native -1 default for BASE_DATA +0x1C.
- `BaseDispatchRuntime` owns the five +0x8C..+0x9C dispatch-pool words.
- `SallyModeRuntimeState` supplies the active/selected/mode/provisional-index globals; the caller must supply valid STATE_DATA teamIndex values and a configured provisional army row when Sally is active.

The operation stages a copy of the runtime and commits only after every required input is known and validated. Unknown team/army/counter state returns a status instead of inventing a value or partially mutating the data.

### Deliberate host boundary

This method does not call `BombAnimation::update()`, load BombAnimation assets, play animation, or connect itself to the original `Scene::Game::update()` callback. The host must:
1. update the BombAnimation object;
2. determine the same native animation-list/queue gate;
3. pass that gate, the live Bomb Game fields, and Sally globals to this method.

The current `turnEnd()` runtime remains separate: it decrements Bomb timer slot 7, produces Bomb target animation-position requests, and does not perform the later five-slot resolution pass.

## GamePlay call-site placement — paired ARMv6/ARMv7 confirmation

`Scene::Game::updateBombItem()` is called from the process-9 body `Scene::Game::updateGamePlay()`, not from the outer `Scene::Game::update()` dispatcher.

The exact order around the call is identical in both slices:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| conditional `updateComputer()` call (skipped for mode selector 5) | `0x30DC0–0x30DC4` | `0x31DF0–0x31DF4` |
| `TurnEndFunc()` | `0x30DCC` | `0x31DFC` |
| `SetGameEnd()` | `0x30DD4` | `0x31E04` |
| `BombardFunc()` | `0x30DDC` | `0x31E0C` |
| `updateLavaAnimation()` | `0x30DE4` | `0x31E14` |
| `updateBombItem()` | `0x30DEC` | `0x31E1C` |
| following `WarInfo::update()` | `0x30DF8` | `0x31E28` |

Inside `updateBombItem()`, the method first checks Game +0xA806. If nonzero, it calls `BombAnimation::update()` (ARMv7 `0x15F54`; ARMv6 `0x16A74`), then reads the animation collection/list gate (ARMv7 `0x15F58–0x15F64`; ARMv6 `0x16A78–0x16A84`). An empty collection returns before the STATE_DATA loop and leaves +0xA806 set.

**Live Free Map integration (2026-12-31):** the SDL host registers process 9 and calls `GameEngineRuntime::runGamePlayProcess9()`. That owner executes `TurnEndFunc`; its `TurnEndBridge` invokes `runLogicalTurnEnd()` at the native exact-zero boundary; after the TurnEndFunc tail it calls `SetGameEnd`, `BombardFunc`, then `runGamePlayPostLavaStage()`. The post-lava stage calls `updateLavaAnimation()`, updates BombAnimation, checks the animation-list gate, resolves the five STATE_DATA/B​ASE_DATA troop slots and then calls `updateWarInfo()`. `FreeMapViewHost` loads `c_hit_001.yas` and advances its one-shot child once per process-9 update; the 19th tick clears the pending animation gate and permits the casualty pass. This is a live Free Map composition, not a complete production `Scene::Game`: `updateLavaAnimation()` and `updateWarInfo()` are currently no-op SDL services, and the original `cannon_001.png` atlas is absent, so BombAnimation sprite rendering remains a marker. Do not move this operation into the generic `GameEngineRuntime::update()` frame tail or into `TurnEndFunc()`.

## GamePlay post-lava host stage — CI verified

`GameEngineRuntime` now owns `BombItemRuntimeState` and `SallyModeRuntimeState` alongside its `MapRouteRuntime`, and exposes `runGamePlayPostLavaStage(GamePlayPostLavaHost&)`.

The stage executes the native local order:

1. `updateLavaAnimation()`.
2. Read Game +0xA806. If unknown, report `unknown_animation_flag`; if zero, skip BombAnimation update and resolution.
3. When nonzero, call `BombAnimation::update()`, then ask the host whether the animation collection/list is nonempty.
4. Pass that gate and the owned Bomb/Sally projections into `MapRouteRuntime::applyBombItemUpdateAfterAnimation()`.
5. Always call the following `WarInfo::update()` after the Bomb branch, including when +0xA806 is zero or the animation list is empty.

Four additional `GameEngineRuntime` test groups cover inactive +0xA806, the empty-list early return, successful five-slot resolution before WarInfo, and unknown raw +0xA806. GitHub Actions run [48770765235](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48770765235) passed on source/test SHA `8fb4271aef247f5acc197e564bdf78b552fc74c7`: 356 native C++ test groups total (13 GameEngineRuntime groups; 105 MapRouteRuntime groups), Python 52/52, SDL3 CTest 3/3.

**Remaining boundary:** the Free Map process-9 handler and its owned `GamePlayProcess9Host` adapter are now registered and execute this stage in native order. This does not claim complete production parity: the Free Map host still supplies no-op `updateLavaAnimation()` and `WarInfo::update()`, uses marker geometry when the original atlas is absent, and the complete raw 0xAC STATE_DATA image remains unavailable.

## Regression coverage

The MapRouteRuntime test executable contains dedicated checks for:
- all three Bomb variants and shared owner-clamp order;
- direct ordinary slot subtraction, including a negative neutral slot;
- +0xA808/+0xA80C accumulation;
- Sally temporary-army addition, both owner-specific garrison bounds (allied-owner zero floor and active-owner minimum one), dispatch recomposition, ArmyInit partial reset, +0xA800 conditional clear and +0xA698 clear while preserving +0xABB8;
- +0xA808/+0xA80C accumulation and saturation at 99999;
- BASE_DATA +0x1C cleanup based on the corresponding BASE_DATA soldier slot, independently of ARMY_DATA;
- queue-gate early return, Bomb target/timer clear, retained variant and final +0xA806 clear.
