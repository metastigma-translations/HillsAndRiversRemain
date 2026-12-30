# Game update and process dispatch

This note describes how the native application reaches the game's per-process update routines. It is based on the retained ARMv6 and ARMv7 executable slices. It does not infer a fixed frame rate, turn duration, or movement time from the rendering callback.

## 1. Render callback → manager → current scene

| Function | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `-[EAGLView drawView]` | `0x3C90` | `0x4500` |
| `Manager::update()` | `0xE03A8` | `0xE21A8` |
| `Scene::Game::update()` | `0x3A76C` | `0x3B9DC` |
| `Scene::Game::GameScene()` | `0x387C8` | `0x3998C` |
| `Scene::Game::setProcess(int)` | `0x12C8C` | `0x136C4` |
| `Scene::Game::updateGamePlay()` | `0x30B2C` | `0x31B5C` |

`-[EAGLView drawView]` configures the OpenGL viewport/clear, calls `Manager::update()`, then calls `Manager::draw()`. The direct call is at ARMv7 `0x3CFC` and ARMv6 `0x456C`. Within one `drawView` invocation, update therefore precedes draw and is reached once.

`Manager::update()` performs these steps:

1. Returns immediately when Manager byte `+0x40` is nonzero.
2. Checks pending scene ID at Manager `+0x11C`; if it is not -1, calls `startChangeScene(id)`, then resets the field to -1.
3. Looks up the current scene in the scene map, dereferences its shared pointer, and calls the virtual function pointer at vtable offset `+0x08` once.
4. Calls `Manager::updateFps()`.

For the Game scene, that virtual update reaches `Scene::Game::update()`. The callback chain proves an update per `drawView` callback; it does **not** prove the callback frequency (60 Hz or otherwise). Do not convert per-update counters into seconds without independent timing evidence.

## 2. Game::update chooses texture loading or GameScene

At entry, `Scene::Game::update()` increments the signed integer at `Game +0xA690`. It contains a signed-range reset branch; the field's higher-level meaning is not established by this routine alone.

It then reads `Game +0xABC0`:

- if the signed value is **greater than 15**, it branches to `GameScene()`;
- otherwise it calls `loadMapTexture()`.

The branch is ARMv7 `0x3A78C–0x3A79C` and ARMv6 `0x3B9FC–0x3BA0C`. This is a strict signed `> 15` condition, not `>= 15`. The semantic name of `Game +0xABC0` is not recovered; do not call it a frame counter, delay, or timer based on this branch alone.

## 2.1 Game +0xA690 also drives ComputerUseItem cadence

Paired ARMv6/ARMv7 `Scene::Game::ComputerUseItem(state,accumulator)` consumes the update counter described above. Before `GetItemIndex(state,4)`, it obtains `Manager::instance()` +0x138, converts the stored FPS float to a signed integer, calculates `int(FPS) * (5 - Game +0xA7F0)`, and gates the Hold/category4 and category3/2/1 branch on signed remainder `Game +0xA690 % divisor == 0`. The routine entries are ARMv7 `0x1A324` and ARMv6 `0x1AF74`.

`Manager::update()` calls the active scene update before `Manager::updateFps()`, so the Game item-cadence gate consumes the previous Manager FPS sample. `Manager::updateFps()` stores the refreshed value at Manager +0x138 after the current scene update. The SDL host mirrors that ownership/order by passing its previous one-second FPS sample into the next process9 AI update; this is a platform FPS estimate, not original-device frame timing.

Both ARMv6 and ARMv7 `Scene::Game::Game()` constructors explicitly write zero to Game +0xA690; the portable `GameEngineState` default therefore matches the native fresh-Game value. `Scene::Game::update()` increments Game +0xA690 once per update before the map-texture/GameScene gate, and the portable `GameEngineRuntime::update()` mirrors that increment and wrap behavior. Hold preselection applies the exact modulo gate using the previous Manager FPS sample. See `docs/COMPUTER_AI_NOTES.md` §8.11 for the integrated per-state/no-argument `updateComputer()` order and the live STATE_DATA ownership boundary.

## 3. GameScene pre-dispatch guards

When `GameScene()` is reached, it performs the following sequence:

1. `updateFlagAnimation()`.
2. `updateDialog()`.
3. If `updateDialog()` returns nonzero, the routine returns unless `Game +0xA7E4 == 5`.
4. It reads the process selector at `Game +0xA844`.
5. If process is 8, it calls `updateStartAnimation()` and returns immediately. This special path bypasses both `Script::EventCtrl()` and `Script::isRun()`.
6. For other processes, it calls `Script::EventCtrl()`, then `Script::isRun()`.
7. If the script is still running, the routine returns unless process is 20. Process 20 is deliberately allowed to continue through the dispatch while the script is running.

These guards explain why the presence of a running script does not uniformly pause the Game scene. Process 8 bypasses the script check; process 20 is the only ordinary switch value allowed through a still-running script.

## 4. Native process table

The switch reads `Game +0xA844`, accepts values 0 through 22, and dispatches as follows. ARMv6 and ARMv7 contain the same table and branch layout.

| Process | Native update routine |
|---:|---|
| 0 | `updateIntroduction()` |
| 1 | `updatePreEvent()` |
| 2 | `updateFadeIn()` |
| 3 | `updateStageAnimation()` |
| 4 | `updateMapView()` |
| 5 | `updateBaseSelectInfo()` |
| 6 | `updateBaseSelect()` |
| 7 | `updateWaitBaseSelect()` |
| 8 | `updateStartAnimation()` (normally handled by the earlier special case) |
| 9 | `updateGamePlay()` |
| 10 | `updateGameEnd()` |
| 11 | `updateFadeOut()` |
| 12 | `updateItemSelect()` |
| 13 | `updateItemUsed()` |
| 14 | `updateItemEffect()` |
| 15 | `updateSelectItemBase()` |
| 16 | `updateSelectItemBase()` |
| 17 | `updateMenu()` |
| 18 | `updateResult()` |
| 19 | `updateGameOver()` |
| 20 | `updateEnding()` |
| 21 | `Scene::Congraturation::update()` |
| 22 | `updateWinAnimation()` |

The process selector is not a vague gameplay mode: it is a concrete dispatch index. In ordinary process 9, `GameScene()` reaches `updateGamePlay()`. Therefore the native path to a GamePlay pass is:

```
EAGLView::drawView
  -> Manager::update
     -> current Scene virtual update (vtable +0x08)
        -> Game::update
           -> if Game+0xABC0 > 15: GameScene
              -> dialog/script guards pass
                 -> process Game+0xA844 == 9
                    -> updateGamePlay
  -> Manager::draw
```

This outer path combines with the already documented internal `updateGamePlay()` order in `docs/BATTLE_RNG_STREAM_NOTES.md`: character/battle processing first, then computer AI (except mode 5), turn-end processing, game-end check, and the per-update bombard/item/visual updates.

## 5. Setter bound does not match switch bound

`setProcess(int)` stores its argument when the unsigned comparison says it is `<= 23`; larger values assert. The `GameScene()` switch, however, only has cases 0–22 and sends any selector greater than 22 to an assertion path.

Thus value 23 is accepted by the setter but not dispatched by the switch. No normal process meaning for 23 has been established. Keep this as an observed bound mismatch; do not invent a missing 23rd process or assume the value is reachable.

## 6. What this chronology does and does not establish

Confirmed:
- A Game scene update is called through the scene virtual update slot once per `Manager::update()`.
- `Manager::update()` is called by `EAGLView::drawView` before drawing.
- `Game::update()` reaches `GameScene()` only on the `Game +0xABC0 > 15` branch.
- GameScene's dialog/script guards and process selector determine whether process 9 reaches `updateGamePlay()`.
- The same control flow and process table are present in ARMv6 and ARMv7.

Not established:
- The actual frequency of `drawView` callbacks on device.
- Whether rendering is synchronized to a particular refresh rate in every supported device/configuration.
- Exact mapping from UIKit touch callbacks to every Game input handler.
- That one GamePlay pass equals a turn, a second, or a completed army move.
- The semantic name of `Game +0xABC0`.

For the unresolved touch/action dispatch, continue from the Objective-C event handlers and their calls into Manager/current Scene. Do not equate the render callback with a fixed simulation timestep before that path is fully established.


## 7. EventCtrl scheduling and process-9 pause

GameScene() calls Script::EventCtrl() and then Script::isRun() before dispatching the process selector. EventCtrl() advances the current Script command and related message/selection/effect/fade controllers; it does not merely poll the event queue.

The active-script test is exact: Script::isRun() returns true iff Script +0x108 != -1 (ARMv7 0x6D734). For a true result, GameScene() returns without reaching the process switch unless Game +0xA844 == 20. Process 20 is the only explicit exception.

A turn-end EventCheck is called from inside process-9 updateGamePlay(), after the current update's EventCtrl/isRun guard has already passed. If it reserves an event while Script is idle, the active-event field becomes nonnegative during that process-9 call; that current updateGamePlay() invocation is not unwound. On the next GameScene update, EventCtrl advances the event and the subsequent isRun check blocks process 9 while the event remains active. If another event is already active, the new event is queued and becomes active when ScriptFuncEnd completes the current event. The pause therefore delays later process-9 passes and the +0xA744 TurnEndFunc countdown; it does not retroactively cancel the pass that detected the event.

See MAP_EVENT_NOTES.md, “EventCtrl scheduling and the active-script gate”, for the traced queue promotion and controller order. This is confirmed static control flow in both ARM slices, not a runtime observation of a bundled turn-end event.

## 8. Script command stepping and pause duration

ScriptFunc does not impose a one-command-per-frame rule. For ordinary states it dispatches the current opcode; a handler returning zero is treated as synchronously complete, so ScriptFunc increments Script +0x10C and may execute the next command during the same EventCtrl call. A nonzero handler result returns early and leaves the active event running for later updates.

The explicit wait command is a verified example. Its handler advances the command cursor, sets state Script +0x110 = 28, stores 2 * argument_byte_1 at Script +0x114, and returns nonzero. While state 28 is active, Script::wait() decrements +0x114 on each later ScriptFunc call; at post-decrement <= 0 it sets the state to -1. The next scene update can then resume the next command. These are update-call counts, not seconds.

ScriptFunc also has explicit early-return gates for states 0, 18, 24, 36 and a wait-helper path for 28/29. State 18 is gated by byte +0xB48. Their broader meanings are not assigned here. The command dispatch jump table spans opcode bytes 0–42; named command handlers and still-unassigned entries are documented in MAP_EVENT_NOTES.md. When the per-event command limit loaded through +0xB20 is reached, ScriptFunc calls ScriptFuncEnd, which clears the active state and promotes the first queued event if present.

Therefore an active event can pause process 9 for a variable number of GameScene updates: several synchronous commands may run in one EventCtrl call, while waits and asynchronous command handlers keep isRun() true across subsequent calls. No concrete event duration is claimed without a real nonzero event record.


## 7. Portable process-9 composition checkpoint — CI verified

`GameEngineRuntime::runGamePlayProcess9()` is a caller-driven host shell over the already-tested operation blocks. `GamePlayProcess9Host` requires explicit callbacks for `updateCharacter()`, `updateComputer()`, logical `turnEnd()`/Speed-up/Script/network operations, `SetGameEnd()`, `BombardFunc()`, `updateLavaAnimation()`, `BombAnimation::update()` plus its collection/list gate, and `WarInfo::update()`.

The shell preserves the native `updateGamePlay()` sequence:

1. `updateCharacter()` — host boundary for the preceding BattleFunc/AttackAnimation work.
2. `updateComputer()` unless Game +0xA7E4 mode selector is 5.
3. `TurnEndFunc()` through `runTurnEndFuncPass()`.
4. `SetGameEnd()`.
5. The separate per-update `BombardFunc()`.
6. `updateLavaAnimation()` → conditional BombAnimation update/list gate and portable five-slot resolver → `WarInfo::update()`.

A Network client returns early from `TurnEndFunc()` but does not abort the enclosing GamePlay method; the shell continues with `SetGameEnd`, `BombardFunc`, Lava, Bomb-item and WarInfo stages. Unknown required TurnEnd or Bomb inputs produce explicit failure dispositions rather than false success. The Bomb substage still invokes `WarInfo::update()` after its native early-return or validation result.

**Integration boundary:** this shell is not registered in `GameEngineRuntime`'s process-handler table and is not a live `Scene::Game::updateGamePlay()` implementation. The host callbacks remain injected; no production Game/STATE_DATA/BASE_DATA/ARMY_DATA snapshot-and-commit adapter exists. In particular, Speed-up expiry still requires a complete 30-row ARMY_DATA view; the network tail still needs native sorted base+army refresh and the real send operation; the logical `turnEnd()` body, battle/AI routines, SetGameEnd, BombardFunc and BombAnimation presentation services are not implemented as live owners.

CI run [48778371256](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48778371256) passed on exact source/test SHA `4a82088766eec0f1fda92dc87cfef78323471e70`: 368 native C++ test groups total, including 18 GameEngineRuntime groups and 107 MapRouteRuntime groups; Python 52/52; SDL3 CTest 3/3.



## 8. SDL host ownership does not yet include GamePlay state/services

Direct header inspection confirms the current boundary:

- `GamePlatformServices` in `platform/sdl3/game_application_host.hpp` exposes only `onPlatformEvent`, `cancelTransientInput`, and `onSurfaceRestored`. `GameApplicationHost` forwards those platform/lifecycle calls and dispatches `ManagerRuntime::runFrame()`.
- `GameApplication` in `platform/sdl3/game_application.hpp/.cpp` owns `GameEngineRuntime`, `GameEngineScene`, `ManagerRuntime`, `GameApplicationHost` and SDL `Application`. It receives `GameEngineHost`, `ManagerRuntimeHost` and `GamePlatformServices` as externally owned references. It does not own a native Game model or a process-9 data adapter.
- `GameEngineScene` only forwards `update()` and `draw()` to `GameEngineRuntime`.
- `GameEngineHost` still exposes only flag animation, dialog, map texture, start animation, EventCtrl, Script-running state and current-scene drawing. It has no GamePlay/Battle/AI/turnEnd/SetGameEnd/Bombard/BombAnimation/WarInfo methods and no concrete live-object adapter.
- Separately, `GameEngineRuntime` now owns a selected `GameEngineGlobalsSnapshot` for the Game fields used by the implemented runtime: +0xABC0/+0xA7E4/+0xA844, optional +0xA7F8/+0xA850/+0xA7EC, +0xA744 countdown, BombItem and Sally raw projections. The same +0xA7E4 value remains shared with the outer dialog exception gate. This is a selected-field snapshot, not the complete Game object byte image.
- Map-owned BASE_DATA/STATE_DATA/ARMY_DATA remain in the separate lossless `NativeMapWorldSnapshot`; neither snapshot includes Script object bytes/queue or presentation objects.

Therefore `GamePlayProcess9Host` and `LogicalTurnEndHost` remain injected contracts, not implementations supplied by SDL. A live handler cannot yet be registered: GameApplication owns the portable runtime but no native Game/Script owner, sound/animation resource manager, Bombard implementation or PopupSetIn service. Do not overload `GamePlatformServices` with game rules: it is deliberately limited to SDL input/lifecycle.

## 9. Logical turnEnd is now composed at the TurnEndFunc zero boundary

The process-9 shell no longer treats logical turnEnd as an opaque void callback. `TurnEndFuncHost::executeLogicalTurnEnd()` returns a success disposition; the engine's internal `TurnEndBridge` invokes `GameEngineRuntime::runLogicalTurnEnd(slice, GamePlayProcess9Host&)` only when Game +0xA744 decrements to exactly zero.

A successful logical-turn coordinator runs before the process-pass timer snapshot is recaptured, so the subsequent STATE_DATA +0x3C[0..4]/BASE_DATA +0x30 loop sees the post-turnEnd state. A failed logical-turn preflight returns `logical_turn_end_failed` and prevents the process-pass timer commit, Speed-up SetArmySpeed, Script timer write/EventCheck(5), countdown rollover/network send and the remaining outer GamePlay tail. A Network client still returns from TurnEndFunc without invoking logical turnEnd; the surrounding GamePlay method continues with its following stages.

The bridge uses the same injected pure-virtual LogicalTurnEndHost operations for SE3/EventCheck, BombAnimation, turnEndBombard and PopupSetIn. This is portable runtime composition, not a live implementation of those services or a registered GameScene process 9.

## 10. Engine-owned Script timer raw words

GameEngineState holds optional Game +0x10 (Script +0x0C) timer flags and Game +0x14 (Script +0x10) timer value. The process-9 owner builds `TurnEndFuncScriptRawFields` internally from these values, not from a per-call temporary struct supplied by an outside caller.

`Script::getTimerMax()` remains a required optional host query and is called only if the timer is on and count-up is selected. Timer-off does not require +0x14 or a maximum; countdown needs +0x14 but no maximum; count-up without a maximum fails before countdown mutation. Network clients return from TurnEndFunc before querying the maximum.

When EventCheck(5) is due, Game +0x14 is updated in engine state and passed to the host's Script write operation before the type-5 EventCheck. This is a selected raw-field projection, not ownership of the complete Script object/queue.

## 11. Process/input admission gates and Game-local RNG chronology — 2026-12-12

This section consolidates the already mapped native call order. It is a static control-flow result, not a measured frame trace.

### Admission order for a Game::updateGamePlay pass

1. The nominal EAGLView timer callback enters `drawView`, which calls `Manager::update()`. Manager field `+0x40` is an early suppression gate: when set, Manager returns before forwarding update to the active scene. This proves update suppression, not draw suppression.
2. `Game::update()` checks raw `Game +0xABC0`. Values `<=15` take the `loadMapTexture()` path and return before the GameScene gameplay update. The offset remains numeric; this note does not assign it a semantic name.
3. `GameScene::update()` performs `updateFlagAnim()`, then `updateDialog()`. If the dialog remains active and `Game +0xA7E4 != 5`, the method returns. Value 5 is a dialog-gate exception only; it is not sufficient by itself to admit process 9.
4. The next gate checks `Game +0xA844`. Process 8 calls `updateStartAnimation()` and returns before `EventCtrl` or gameplay.
5. For other processes, `EventCtrl()` runs before `isRun()`. This ordering matters: Script/event work can advance before the active-Script return gate is evaluated.
6. If `isRun()` indicates an active Script and the current process is not 20, GameScene returns. Process 20 bypasses only this active-Script early return; it does not call `updateGamePlay()`.
7. The process switch dispatches process 9 to `Game::updateGamePlay()` as the ordinary route. Four additional calls are made from item-screen handlers in selector 5; see section 12. Reaching process 20 is not equivalent to a GamePlay invocation.

The gates are sequential: passing the dialog exception does not bypass process 8 or the active-Script gate; passing the Script gate does not turn process 20 into process 9.

### Input callbacks versus simulation passes

UIKit/EAGLView touch delivery follows a separate callback route through Manager and the scene's touch handlers. The retained touch-wrapper/Manager/Game-touch call census contains no direct call to `Game::updateGamePlay()` or `TurnEndFunc()`. However, not all input effects are deferred: when Sally/manual-send mode is active, process-9/15 `touchEnd()` synchronously calls `singleTapEnd()`, which can validate and commit a troop route via `troop()` → `SetArmyMove()` in that same input callback; see `INPUT_DISPATCH_NOTES.md`, section 12. Ordinary single-tap and long-press counters can instead be consumed/advanced by a later admitted GamePlay pass. Child-control handlers also receive their own process-specific event callbacks.

Do not infer that a touch event itself produces a GamePlay/TurnEndFunc pulse, nor that an admitted timer update must immediately follow a touch. Input callbacks can execute synchronous action handlers without entering the GamePlay update body. Callback interleaving and real delivery timing require runtime observation.

### RNG consequences and limits

- An active Script can prevent process 9 and the selector-5 item-screen handlers after `EventCtrl()` has already run. Script processing therefore can continue while `Game::updateGamePlay()` is withheld.
- Script's `Common::Random` instance is separate from the Game-local static `Common::Random` instance. Script draws during `EventCtrl` must not be added to the Game-local MT stream.
- The process-9 gate is not the only gameplay-draw gate: selector-5 item-screen handlers in processes 12–16 can also reach the `updateGamePlay()` draw sites (section 12). The Game-local stream can also be consumed outside GamePlay by map-loading paths such as `LoadMapData` / conditional `SetComputerBase`.
- Process 20, process 8, dialog returns and the Script gate have the control-flow effects stated above; no additional RNG side effects are inferred unless a draw call is present on that branch.
- The NSTimer is configured with a nominal 30 Hz interval. That configuration is not a measurement of callback delivery, GameScene update frequency, or process-9 frequency.

Exact per-function offsets and call edges remain in the preceding update-dispatch and input sections; this synthesis records their cross-function ordering and RNG implications.


## 12. Four selector-5 item-screen callers of `updateGamePlay()`

A complete ARMv6/ARMv7 reference scan finds four additional direct `BL` callsites into `Scene::Game::updateGamePlay()`. Each is guarded by `Game +0xA7E4 == 5` (Network selector) within an item-screen update method. These are separate from the ordinary process-9 tail branch in GameScene.

| Calling method | GameScene process | ARMv7 entry / compare / call | ARMv6 entry / compare / call | Work after GamePlay |
|---|---:|---|---|---|
| `updateItemSelect()` | 12 | entry `0x312E8`; selector compare `0x31304`; call `0x3130C` | entry `0x32394`; literal `0x325B8=0xA7E4`, compare `0x323B0`; call `0x323B8` | `ItemSelect::update()` |
| `updateItemUsed()` | 13 | entry `0x31228`; selector compare `0x3123C`; call `0x31244` | entry `0x322BC`; literal `0x3237C=0xA7E4`, compare `0x322D0`; call `0x322D8` | `ItemUsed::update()` |
| `updateItemEffect()` | 14 | entry `0x30FB4`; selector compare `0x3100C`; call `0x3101C` | entry `0x32030`; literal `0x322A0=0xA7E4`, compare `0x32088`; call `0x32098` | Mode-specific `ItemEffect` update/teleport path |
| `updateSelectItemBase()` | 15 and 16 | entry `0x30EC0`; selector compare `0x30EDC`; call `0x30EE4` | entry `0x31F30`; literal `0x32024=0xA7E4`, compare `0x31F4C`; call `0x31F54` | Base selection, double-tap and zoom; when selector is not 5 this branch calls `updateFlagAnimation()` instead |

The ordinary process-9 GameScene route is the switch tail branch: ARMv7 `0x38914`, ARMv6 `0x39AD8`. The two switch entries for processes 15 and 16 share the `updateSelectItemBase()` target. Each alternate item-screen call compares the selector against exactly 5; on a non-5 value it skips `updateGamePlay()` and continues local item UI work. Thus the complete direct-call census contains five edges per slice: process-9 switch tail plus the four selector-5 item-screen calls.

All five routes remain behind the common GameScene admission gates. Selector 5 bypasses the `updateDialog()`-return guard, but it does not bypass the active-Script return: only process 20 is exempt, and process 20 is not a GamePlay caller. `EventCtrl()` runs before `isRun()`, so completion of the active Script during EventCtrl can admit the current item handler in the same GameScene update. Process 8 remains an early animation return and has no GamePlay call.

In selector 5, `updateGamePlay()` therefore runs before the local item UI update for processes 12–16, not just for process 9. The GamePlay body still skips `updateComputer()` for selector 5; `TurnEndFunc()` has its own Network client/server early gate, but a client early return from TurnEndFunc does not abort the enclosing GamePlay method's later stages. Game RNG draws and +0xA744 advancement must therefore be counted per admitted GamePlay invocation, not inferred from the process number alone.

No direct `updateGamePlay()` call originates in the UIKit touch wrappers in the retained reference census. Touch callbacks may change selection or process-driving state, but their delivery is separate from the timer/update route; no device callback interleaving or actual frame cadence is measured here.


## 13. Per-callback upper bound — zero or one admitted GamePlay/TurnEndFunc pass in the recovered direct routes

The paired ARMv6/ARMv7 call graph establishes the following **static upper bound** for one delivered \`-[EAGLView updateView]\` timer callback:

1. If EAGLView's animationTimer property is null, \`updateView\` returns without calling \`drawView\`. Otherwise it sends \`drawView\` once.
2. One \`drawView\` invocation calls \`Manager::update()\` once, followed by \`Manager::draw()\` once (section 1).
3. One \`Manager::update()\` invokes the current scene's virtual update slot at vtable offset +0x08 once, unless Manager byte \`+0x40\` suppresses the update.
4. One Game scene virtual update reaches \`Game::update()\`; it enters \`GameScene()\` only when signed \`Game +0xABC0 > 15\`.
5. One \`GameScene()\` invocation applies the dialog/process-8/Script gates and selects a single process-table arm. For the five recovered direct GamePlay edges (section 12), the selected arm can be either process 9's switch tail or exactly one of the selector-5 item-screen handlers for processes 12–16. These alternatives are mutually exclusive within that one process dispatch; the call-site census contains five direct edges per slice, not five sequential calls.

Therefore, **within the retained direct-call routes**, one delivered EAGLView timer callback can reach zero or one \`Game::updateGamePlay()\` invocation. Each such GamePlay invocation has one direct \`TurnEndFunc()\` call (ARMv7 \`0x30DCC\`; ARMv6 \`0x31DFC\`). The corresponding TurnEndFunc entry can still return before decrementing \`Game +0xA744\` when selector 5 identifies a Network client.

This is an upper bound derived from the recovered call graph, not a measured frequency and not proof that every possible indirect/reentrant callback path outside the enumerated direct edges is absent. The native NSTimer is configured to repeat at 1/30 second; actual callback delivery, jitter, missed/coalesced callbacks, main-run-loop stalls and app suspension have not been measured. Thus the defensible statement is **0..1 recovered GamePlay/TurnEndFunc entries per delivered timer callback**, not 30 actual simulation passes per second.

UIKit touch callbacks remain a separate route. They do not directly call GamePlay in the retained reference census, but some actions (notably Sally `touchEnd` → `singleTapEnd` → `troop` → `SetArmyMove`) commit synchronously. This is not a GamePlay/TurnEndFunc pass and does not change the 0..1 timer-callback upper bound above. No exact ordering/interleaving between touch delivery and timer delivery is claimed.


## 7. Process-9 → process-10 → process-11 end-game transition

Paired native disassembly confirms the actual transition chain; process 11 is **not** the selector that dispatches `updateGameEnd()`.

- GameScene process 10 dispatches `updateGameEnd()` (ARMv7 `0x38920`, ARMv6 `0x39AE4`). Process 11 dispatches `updateFadeOut()` (ARMv7 `0x3892C`, ARMv6 `0x39AF0`).
- At the end of `updateGamePlay()`, after `SetGameEnd()`, the ordinary per-pass Bombard/item work and the conditional ChangeBaseUser update, the routine tests `Game +0xA850`. A value other than -1 causes queue clear, `Game +0xA890=0`, then `setProcess(10)`: ARMv7 `0x30E18–0x30E48`; ARMv6 `0x31E48–0x31E78`.
- Process 10's `updateGameEnd()` performs the recorded 30-row ArmyInit reset, writes `Game +0xA890=0`, then selects process 11: ARMv7 `0x12D0C–0x12D24`; ARMv6 `0x1374C–0x13764`.

The local process-9 transition branch is gated by A850 != -1, not by an observed A698 test. This is not yet proof that A850 can be active simultaneously with Sally mode. See section 36 of `GAME_SALLY_MODE_LIFECYCLE_AUDIT.md` for the exact guard boundary and the next required A850 writer/lifecycle audit.


## 8. Process-9 script command timing

ARMv6/ARMv7 disassembly confirms that GameScene runs Script EventCtrl before its process switch for process 9. EventCtrl calls ScriptFunc first. ScriptFunc's process gate excludes selectors 0, 18, 24 and 36, but not 9. Its opcode-40 jump-table entry calls gameEndScript; that handler writes the signed command byte +1 to Game +0xA850, clears all Script parent slots and sets Script +0x108 to -1. The immediately following isRun() therefore returns false, allowing GameScene to dispatch process 9 to updateGamePlay() in the same GameScene call. Exact paired instruction addresses are listed in lifecycle audit section 38.

This proves the opcode-40 → process-9 update ordering, not the Sally overlap after the intervening updateGamePlay operations. See lifecycle section 38 for the still-open same-pass reset audit.


## 9. A698 cleanup is conditional, not a mandatory process-9 tail reset

In the same-process tail after opcode 40, SetGameEnd and ChangeBaseUser::update/clearQueue have no A698 operation; ChangeBaseUser only advances or drains a popup deque. BombardFunc and updateBombItem clear A698 only in their gated zero-provisional-troop branches. A nonzero ARMY_DATA[Game+0xABB8].+0x08 branches around each A698 store. The native longTapGauge path explicitly writes a computed pending amount into that provisional row while A698 is active. Paired addresses and the remaining reachability boundary are in lifecycle audit section 39.


## 10. Process-9 timer event poll and turn-end child order

Within `TurnEndFunc()`, the Script timer is updated before the type-5 event poll: `isTimerOn` V7 `0x258EC` / V6 `0x26740`; `isTimerCountUp` V7 `0x258FC` / V6 `0x26750`; timer +0x14 store V7 `0x25968` / V6 `0x267BC`; then `EventCheck(5,0,0,0)` V7 `0x25980` / V6 `0x267D4`. This occurs before updateGamePlay's final A850 process-transition test.

The logical `turnEnd()` call sequence is followed by `turnEndBombard` → `turnEndFort` → `turnEndGoldMine` in both slices (V7 calls `0x1D9CC/0x1D9D4/0x1D9DC`; V6 `0x1E66C/0x1E674/0x1E67C`). None of these symbol-bounded bodies contains an ArmyInit/cancelArmy call. See lifecycle audit section 46 for function address spans and the correction of the earlier false Fort lead.

The remaining same-pass edge is TurnEndFunc's four SetArmySpeed calls over army rows and the separate updateComputer helper path.


## 11. Sally sentinel in process-9 BattleFunc, TurnEndFunc and updateComputer

The Tutorial/selector-2 Sally row is not a moving army: `singleTapEnd()` writes ARMY_DATA +0x1C=-1 at V7 `0x303A4` / V6 `0x3136C`. BattleFunc skips negative-progress rows before processing the row's route or battle fields (V7 `0x2EF70–0x2EF78`, V6 `0x2FF2C–0x2FF34`). TurnEndFunc's five SetArmySpeed call sites likewise require owner == selected state and progress +0x1C >=0; paired call list is in lifecycle section 47. SetArmySpeed only updates +0x1C/+0x20/+0x24.

`updateComputer()` still runs other entered, non-ruined states after A850 is set: its A850 test only skips the no-argument ComputerUseItem overload (V7 `0x25520–0x25538`, V6 `0x26364–0x2637C`), then the state loop continues. That loop skips the active state A7E8 and ruined states. The per-state AI therefore does not run for the Sally-owned active state; other states may still run their AI. The audited no-argument/per-state ComputerUseItem functions and per-state AI helpers do not directly write A698/ABB8 or call ArmyInit/cancelArmy; AI Teleporter setup uses ABBC, distinct from ABB8.

The remaining same-pass reset is conditional: an ordinary already-moving army can enter BattleFunc and, if its battle resolves at the selected Sally source, follow DamageCalculate's Sally settlement/clear branch before the final A850 test. It is not a mandatory reset on every process-9 pass. See lifecycle section 47.


## 12. Tutorial section-11 scripts do not impose a mandatory A698 reset

The full raw section-11 parse contains 11 records. Its type-2 selector-4 events 1 (base12) and 3 (base13) are only admitted by `DamageCalculate()`'s Sally-specific `EventCheck(2,4,index,BASE_DATA[index].+0x1C)` at V7 `0x2EB90` / V6 `0x2FB3C`. Entry requires owner == active state and `IsSallyBase(index)`; both alternative branches clear A698 and ArmyInit(ABB8) before the EventCheck (V7 `0x2EAB8/0x2EAC8`, `0x2EB38/0x2EB4C`; V6 `0x2FA64/0x2FA78`, `0x2FAE4/0x2FAF8`). Event 1's opcode11 targets base23, while its matching damage base is 12; it is not an independent active-Sally cleanup.

Events 7–10 use opcode10 setBaseSoldierScript, which returns immediately for Tutorial selector2 (V7 `0x6F3B4–0x6F3DC`, V6 `0x70BC8–0x70BF0`). Event 2's expressionScript writes STATE_DATA[0].+0x14; events 0/5 are presentation/control, event4 starts the timer, and event6 has opcode40 but no Sally cleanup command. Full index census is in lifecycle section48 and MAP_EVENT_NOTES.

Combined with the negative mandatory-reset checks in section11, the remaining A698 reset before the final A850 gate is conditional: an ordinary moving army must reach and settle battle against the selected Sally source in the same process-9 update, or Bomb/Bombard must leave provisional count zero. With positive provisional troops and no such battle, the Tutorial timer event can dispatch opcode40 and the same GameScene invocation reaches the A850 gate with A698 still nonzero. This is static reachability, not a live runtime capture.

## Fresh Free Map `Game+0xABC0` initialization and first tile-texture pass — 2026-12-27

### Zero initialization on both ARM slices

The exact field is initialized by both the `Game` constructor and the per-map loader. The per-map write is the decisive fresh-start reset:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::Game::Game()` writes zero to `this+0xABC0` | `0x33838` builds offset / `0x33844` store | `0x34924` loads literal / `0x34934` store |
| `Scene::Game::LoadMapData(bool)` writes zero to `this+0xABC0` | `0x37AF8` builds offset / `0x37B08` store | `0x38C20` loads literal / `0x38C34` store |

ARMv7 `LoadMapData` uses `movw lr,#0xABC0`, `mov r3,#0`, then `str r3,[r9,lr]`. ARMv6 loads the literal `0x0000ABC0` from address `0x3902C`, sets `r3=0`, then stores it through `[r9,lr]`. The constructor's ARMv6 literal at `0x3435C` is also `0x0000ABC0`. These are explicit stores to the Game object, not assumptions about allocator-zeroed memory.

### Fresh Free Map reaches the reset before its first update

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::Game::startFreeGame(FreeModeData const&)` entry | `0x3A0D8` | `0x3B300` |
| `startFreeGame` calls `GameStart(false)` | `0x3A37C` | `0x3B5A4` |
| `Scene::Game::GameStart(bool)` entry | `0x37F10` | `0x39064` |
| `GameStart` calls `LoadMapData(true)` | `0x37F34` | `0x39088` |
| `Scene::Game::LoadMapData(bool)` entry | `0x37A7C` | `0x38BA4` |

`startFreeGame` therefore enters `GameStart(false)`, and `GameStart` unconditionally submits `LoadMapData(true)` before returning to `GameSceneInit()` and `loadStageTexture()`. The `Game+0xABC0=0` reset occurs near the beginning of `LoadMapData`, before the map section is consumed and before the first normal `Game::update()` callback.

### First-update branch and per-call increment

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::Game::update()` entry | `0x3A76C` | `0x3B9DC` |
| Read `Game+0xABC0` and compare against 15 | `0x3A78C–0x3A790` | `0x3B9FC–0x3BA00` |
| Branch to `loadMapTexture()` when value is at most 15 | `0x3A798` | `0x3BA08` |
| Otherwise branch to `GameScene()` | `0x3A79C` | `0x3BA0C` |
| `loadMapTexture()` increments `Game+0xABC0` on normal return | load at `0x3A634`, store at `0x3A63C` | load at `0x3B884`, store at `0x3B88C` |

Consequently, a fresh Free Map reaches its first `Game::update()` with `Game+0xABC0==0`; the `<=15` gate selects `loadMapTexture()`. Each normally returning call increments the field once. The normal static control path therefore makes sixteen tile-loading passes at counter values 0 through 15; after the sixteenth increment the value is 16 and the next `Game::update()` selects `GameScene()`.

The increment is at the shared normal-return epilogue of `loadMapTexture()`. This statement does not assert that absent/corrupt PVR payloads return normally, nor does it claim a live frame capture. The already recorded `drawView → Manager::update → Game::update` dispatch establishes the host callback path; these instructions establish the per-callback branch.

### Direct-writer conclusion and boundary

- **Confirmed:** both Game construction and `Game::LoadMapData(bool)` explicitly write zero to `Game+0xABC0` in ARMv6 and ARMv7.
- **Confirmed:** fresh `startFreeGame → GameStart(false) → LoadMapData(true)` reaches the second reset before `Game::update`; the first update therefore enters `loadMapTexture`, not `GameScene`.
- **Confirmed:** `loadMapTexture` increments the field once at its normal-return epilogue; the `Game::update` threshold is signed `>15` for switching to `GameScene`.
- **Inferred from static control flow:** sixteen normal-return loading passes occur, one per update callback at values0..15. This is not a live runtime capture.
- **Open:** whether every requested per-tile resource is present and `loadPvrPtr` returns normally; exact ID23 `getMapFileName()` argument order/coordinates and generated filenames are the next task.
