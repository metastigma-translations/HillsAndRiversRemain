# EAGLView timer interval and nominal game-update cadence

This note closes the static side of the displayed-seconds conversion. The original executable explicitly configures a repeating NSTimer at 1/30 second in both ARMv7 and ARMv6. It does not prove that the operating-system run loop delivers every timer callback on time under load or while blocked.

## 1. App startup explicitly sets 1/30 second

`-[shogunAppDelegate startGame]` obtains its EAGLView instance and sends:

1. `setAnimationInterval:` with the 64-bit IEEE-754 value `0x3FA1111111111111`;
2. `startAnimation`.

That bit pattern is exactly the double value (1/30 = 0.03333333333333333) seconds.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `-[shogunAppDelegate startGame]` | `0x26D8` | `0x2F40` |
| literal double passed in r2/r3 | pool `0x2728–0x272C` | pool `0x2F90–0x2F94` |
| `-[EAGLView setAnimationInterval:]` | `0x362C` | `0x3E9C` |
| `-[EAGLView startAnimation]` | `0x36EC` | `0x3F5C` |

The literal is represented as low word `0x11111111`, high word `0x3FA11111`; the same pair appears in both slices. `setAnimationInterval:` stores the two argument words together as an eight-byte field on the EAGLView object.

## 2. startAnimation creates a repeating NSTimer

`-[EAGLView startAnimation]` reads the stored eight-byte interval and passes it as the `timeInterval` argument to Objective-C selector:

`scheduledTimerWithTimeInterval:target:selector:userInfo:repeats:`

The remaining arguments identify the same EAGLView as target, `updateView` as callback selector, nil userInfo, and `repeats = 1` (YES). The returned timer is stored through `setAnimationTimer:`.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| repeating timer creation call | `0x3788` | `0x3FF4` |
| store returned timer on EAGLView | `0x379C` | `0x4008` |
| interval source | EAGLView's saved 64-bit field | same |

The timer is not an inferred FPS setting: the code passes the explicit 1/30-second double into NSTimer's scheduled-timer factory and sets the repeats argument to true.

## 3. One timer callback reaches one Manager::update

`-[EAGLView updateView]` first checks the stored animationTimer property. If it is null, it returns without rendering; if non-null, it sends `drawView` to the same EAGLView.

`-[EAGLView drawView]` then calls `Manager::update()` once, followed by `Manager::draw()` once. The Game update path is reached underneath Manager::update via the previously documented Scene::Game virtual update / GameScene dispatch.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `-[EAGLView updateView]` | `0x37D4` | `0x4040` |
| `updateView → drawView` message | `0x37F8` | `0x4064` |
| `-[EAGLView drawView]` | `0x3C90` | `0x4500` |
| single `Manager::update()` call | `0x3CFC` | `0x456C` |
| subsequent `Manager::draw()` call | `0x3D0C` | `0x457C` |

Thus the configured nominal cadence is:
- 30 repeating NSTimer callbacks per second;
- at most one drawView per callback;
- one Manager update per drawView;
- one `Game::update()` path per Manager update, subject to the process/script gates already documented. Within that update, `updateGamePlay()` is normally process 9, but selector 5 also calls it from item-screen processes 12–16; see `GAME_UPDATE_DISPATCH_NOTES.md`, section 12.

## 4. Relationship to item durations

The item macro tables in `ITEM_MACRO_EXPANSION_NOTES.md` and effect-counter writes in `GAME_ITEM_TIMER_AND_COMBAT_EFFECTS_NOTES.md` are internally consistent with this timer:

| Effect | Internal timer addition | Help text | Nominal interval |
|---|---:|---:|---:|
| Speed-up/Battle/Offense/Defense | 600 / 900 / 1200 updates | 20 / 30 / 40 sec | 30 updates/sec |
| Hold | 450 / 600 / 750 updates | 15 / 20 / 25 sec | 30 updates/sec |
| Shield | 900 / 1200 / 1500 updates | 30 / 40 / 50 sec | 30 updates/sec |

This explains why the game stores timer amounts in `updateGamePlay()` update counts while the UI prints integer seconds: the app configures its repeating animation/update timer at 1/30 second. In selector 5 those GamePlay passes can also occur in item-screen processes 12–16, not only process 9.

## 5. Runtime caveat — configured rate is not a real-time guarantee

The disassembly proves the configured NSTimer interval and the one-update-per-callback call chain. It does not prove an exact delivery schedule under:
- a busy or blocked run loop;
- rendering stalls or other main-thread work;
- app suspension/backgrounding;
- script/dialog gates that skip ordinary process dispatch;
- timer callback delays or coalescing by the operating system.

The game's effect counter decrements only when an admitted `updateGamePlay()` route reaches `TurnEndFunc()`: normally process 9, and additionally the selector-5 item-screen routes documented in `GAME_UPDATE_DISPATCH_NOTES.md`, section 12. Therefore its effective wall-clock duration can exceed the nominal help value if callbacks or eligible process updates are delayed/skipped. Do not model the counter as a continuously running wall-clock timer independent of GameScene/process gating.

## 6. Cross-reference

- `GAME_UPDATE_DISPATCH_NOTES.md`: Manager/Scene/Game/GameScene process routing and active-script gates.
- `GAME_ITEM_TIMER_AND_COMBAT_EFFECTS_NOTES.md`: effect counter fields, targets, additions and expiry.
- `ITEM_MACRO_EXPANSION_NOTES.md`: exact `[sec]` replacements and nominal UI values.

## Timer configuration versus admitted gameplay cadence — 2026-12-12

The configured NSTimer interval is nominally 30 Hz. No runtime trace in the current evidence set measures actual callback delivery or jitter; therefore it is not valid to report 30 actual Game updates per second.

Even when `drawView` is entered, a GamePlay invocation is conditional on the independent gates documented in `GAME_UPDATE_DISPATCH_NOTES.md` sections 11–12: Manager `+0x40`, Game `+0xABC0`, the dialog-state exception for `+0xA7E4 == 5`, process 8's early return, and active Script/`isRun()`. `EventCtrl()` runs before the active-Script gate. Process 9 is the ordinary GamePlay route; selector 5 also calls `updateGamePlay()` from item-screen processes 12–16.

The cadence of touch callbacks is a separate OS delivery path. Static disassembly identifies handlers and their state mutations, but does not measure their interleaving with timer callbacks. Some touch actions can commit synchronously: active Sally `touchEnd` calls `singleTapEnd()` and may reach `troop()` / `SetArmyMove()` before the callback returns. That does not call `updateGamePlay()` or `TurnEndFunc()`; ordinary pending taps/long-press counters still rely on a later admitted GamePlay pass. Any exact wall-clock replay still requires native runtime instrumentation.

The static call graph also gives a useful upper bound: among the five recovered direct GamePlay edges, one GameScene process dispatch selects at most one edge; each GamePlay has one direct TurnEndFunc call. Thus one delivered EAGLView timer callback yields zero or one recovered GamePlay/TurnEndFunc entry, subject to Manager/GameScene gates. This is not a measured callback frequency and does not imply 30 actual updates per second. Exact call-path reasoning is in `GAME_UPDATE_DISPATCH_NOTES.md`, section 13.
