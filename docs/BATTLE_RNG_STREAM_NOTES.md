# Native battle RNG stream map

Status: the Game-local engine, its seed receiver, all 20 Game direct call sites, per-update major-call order, start/retry/resume gates and two-bank memory layout are statically mapped in both ARMv6 and ARMv7. The native MT engine and battle arithmetic are implemented and tested. Exact replay of an original battle is still blocked on a live seed/state capture and any remaining external input/frame-cadence decisions; static mapping alone is not a captured native run.

## 1. Random operator contract

`Common::Random::operator()(int)` is at ARMv7 VA `0x3EC68` and ARMv6 VA `0x3FF9C`.

Both slices implement the same contract:

- If the requested bound `n <= 0`, return 0 without consuming an MT output.
- If `n > 0`, call the Boost MT19937 engine exactly once.
- Transform the returned unsigned 32-bit word as `(output >> 4) % n`.

This preserves the native modulo behavior, including its bias. Replacing it with `std::rand`, a floating-point distribution, rejection sampling, or another uniform-integer helper would change both values and consumption.

The engine parameters are the standard MT19937 parameters (32-bit word, 624-word state, recurrence offset 397, twist mask 0x9908B0DF, and the original Boost tempering constants visible in the template symbol).

## 2. There is no single process-wide Common::Rand object

The executable contains six distinct local-linkage BSS objects whose demangled name is `Common::Rand`. Each object is separately seeded by its own static initializer. The initializer calls `time(0)` and passes the returned time value to the corresponding Boost MT19937 `seed` routine.

| Translation unit / owning code | ARMv7 RNG object | ARMv6 RNG object | ARMv7 seed call | ARMv6 seed call |
|---|---:|---:|---:|---:|
| Scene::Game | 0x104EF0 | 0x106EF0 | 0x4FBAC | 0x50ED0 |
| MapData | 0x1064B8 | 0x1084B8 | 0x6D668 | 0x6EE4C |
| Random.mm | 0x107840 | 0x109840 | 0x6D708 | 0x6EEF4 |
| Script | 0x108BC8 | 0x10ABC8 | 0x77CA0 | 0x794F4 |
| Scene::TeamConfig | 0x10FF90 | 0x111F90 | 0xB8F0C | 0xBA970 |
| StoryStageData | 0x111394 | 0x113394 | 0xBE06C | 0xBFB50 |

The ARMv6 addresses for these objects are consistently ARMv7 address + 0x2000. The object symbols have local linkage: the repeated name is not evidence that these are aliases of one exported singleton. Each has its own MT state and its own startup seed operation.

The fact that each initializer calls `time(0)` does not prove that the six seed values differ. Static initializers may run within the same second. What is proven is that the objects and their engine states are separate.

### 2.1 Game-local static seed and native capture points

The Game stream's seed initializer is now tied to the same BSS object used by the 20 Game call sites. This was checked by resolving the ARM PC-relative literal loads, rather than assigning a seed function to a translation unit from its nearby labels alone.

**ARMv7:**

- `0x4FB94` sets `r0 = 0` and `0x4FB98` calls `time(0)`.
- `0x4FBA4` stores the returned word at `[sp + 0x60]`. `0x4FBA0` has set `r1 = sp + 0x60`, so `r1` points to that seed word at the seed call.
- `0x4FB9C` loads the relative value from literal address `0x500CC`. Its word is `0x000B5340`. `0x4FBA8` forms `r0 = PC + r12` with ARM PC equal to `0x4FBB0`, yielding `r0 = 0x104EF0`.
- `0x4FBAC` calls `boost::random::mersenne_twister::seed(unsigned int const&)`. The receiver exactly matches the Game `Common::Rand` BSS symbol at `0x104EF0` and the receiver derived independently from the Game call sites.

**ARMv6:**

- `0x50EB8` sets `r0 = 0` and `0x50EBC` calls `time(0)`.
- `0x50EC8` stores the returned word at `[sp + 0x60]`. `0x50EC4` sets `r1 = sp + 0x60`.
- `0x50EC0` loads the relative value from literal address `0x513F4`, whose word is `0x000B601C`. `0x50ECC` forms `r0 = PC + r12` with ARM PC equal to `0x50ED4`, yielding `r0 = 0x106EF0`.
- `0x50ED0` calls the same Boost seed function. The receiver matches the ARMv6 Game `Common::Rand` symbol at `0x106EF0` and the ARMv6 Game call-site receivers.

At entry to either seed call, the exact 32-bit seed passed by the original process is `*(uint32_t *)r1`; `r0` is the engine address. It is the value returned by this initializer's `time(0)` call. Separate `time(0)` calls for other translation units must still be treated independently; equal timestamps are possible.

**Debugger capture procedure (not yet run against the original app):**

1. Launch the original app under LLDB with a breakpoint set before static initialization at the seed call: ARMv7 `image-slide + 0x4FBAC` or ARMv6 `image-slide + 0x50ED0`. Account for the Mach-O ASLR slide.
2. On the breakpoint, record `r0`, `r1`, `pc`, `lr` and read one 32-bit word at `r1`. Verify that `r0` equals `image-slide + 0x104EF0` (ARMv7) or `image-slide + 0x106EF0` (ARMv6). This captures the process's actual time-derived seed before Boost applies it.
3. For an exact snapshot at a chosen battle boundary, break at `Common::Random::operator()(int)` entry (`0x3EC68` ARMv7 / `0x3FF9C` ARMv6). There, `r0` is the Game engine, `r1` is the requested bound, and `lr` identifies the caller return site. Save the complete engine block beginning at `r0`: the Boost implementation reads/writes state words through index 1247 and stores its index at `r0 + 0x1380`, so capture `0x1384` bytes (`1249` 32-bit words), not merely 624 words plus a counter.
4. A seed-only replay must reproduce every earlier positive-bound Game-stream draw since process initialization. A captured engine block at the target boundary avoids having to infer that complete prefix, provided the battle's subsequent call bounds and branch decisions are also reproduced.

The seed/receiver relationship and register-level capture method above are statically verified in both slices. **No LLDB session or live runtime seed/state dump has been performed yet.** The existing seed-5489 fixture remains a deterministic test seed, not a captured native run.

### 2.2 Native Boost MT19937 memory layout

The engine block captured above is a two-bank implementation, not a single 624-word array plus a cursor:

| Offset from engine `r0` | Size | Meaning |
|---:|---:|---|
| `0x0000` | `624 * 4 = 0x9C0` | Bank A, 624 32-bit words |
| `0x09C0` | `624 * 4 = 0x9C0` | Bank B, 624 32-bit words |
| `0x1380` | `4` | Current word index |
| total | `0x1384` | Complete engine object extent used by the generator |

The disassembly establishes the bank alternation:

- `seed()` writes the initial 624 words into Bank A and stores index `624` at `r0 + 0x1380`.
- In `operator()()`, index `624` selects `twist(0)`. That path uses Bank A as input and fills Bank B at offsets `0x09C0..0x137F`; the index remains `624`, so the next output is read from absolute word index 624.
- The index increments once for every generated word. When it reaches `1248`, `operator()()` selects `twist(1)`. That path uses Bank B to refill Bank A and resets the index to zero.
- Thus the engine alternates between the two 624-word banks. A snapshot containing only Bank A and a cursor cannot resume a stream captured while Bank B is active.

The total extent is `0x9C0 + 0x9C0 + 4 = 0x1384` bytes, or 1,249 32-bit words. The dump procedure in section 2.1 captures both banks and the index. This is a verified static layout; no live process memory dump has yet been obtained.

## 3. Direct Common::Random call-site ownership

There are 30 direct calls to `Common::Random::operator()(int)` in each architecture slice. Their `this` pointers resolve to five of the six objects above.

### Scene::Game — one stream, 20 direct call sites

All 20 direct calls use the Game translation unit's `Common::Rand` object (ARMv7 `0x104EF0`, ARMv6 `0x106EF0`).

| Function | ARMv7 call-site VAs | ARMv6 call-site VAs | Count |
|---|---|---|---:|
| `GetBombardTarget(int)` | 0x10A10 | 0x113EC | 1 |
| `SetFreeItem(int)` | 0x12924 | 0x13364 | 1 |
| `ItemDrop(int)` | 0x1571C, 0x1573C, 0x1575C | 0x16214, 0x16234, 0x16254 | 3 |
| `ComputerUseItem()` | 0x1A064 | 0x1ACA8 | 1 |
| `ComputerUseItem(int,int)` | 0x1A5FC, 0x1A7E4, 0x1A880, 0x1ABF0, 0x1AE1C, 0x1B1A8, 0x1B4BC | 0x1B24C, 0x1B434, 0x1B4D0, 0x1B83C, 0x1BA68, 0x1BDF4, 0x1C140 | 7 |
| `BombardFunc()` | 0x1C074 | 0x1CCEC | 1 |
| `ComputerRetreat(int)` | 0x23474 | 0x24288 | 1 |
| `ComputerSendArmy(int)` | 0x23740 | 0x2455C | 1 |
| `ComputerInroad(int,int&)` | 0x24A48 | 0x25870 | 1 |
| `ComputerAvoidBomb(int)` | 0x24C74 | 0x25AA4 | 1 |
| `DamageCalculate(int)` | 0x2E43C | 0x2F3E8 | 1 |
| `SetComputerBase(int,bool)` | 0x2F6A8 | 0x30670 | 1 |
| **Total** | | | **20** |

The call-site receiver was resolved from the ARM load/add sequences to the owning local BSS object, not inferred merely from function or source-file names. In ARMv6, two receiver values are passed through stack spills before the call; their address provenance was traced back to the same Game-local object.

### Other direct streams

| Owning code | ARMv7 call-site VAs | ARMv6 call-site VAs | Object (ARMv7 / ARMv6) | Count |
|---|---|---|---|---:|
| `MapData::LoadMapData(bool)` | 0x6C654 | 0x6DE20 | 0x1064B8 / 0x1084B8 | 1 |
| `Script::ShakeFunc()` | 0x6DFF0, 0x6E010 | 0x6F7E8, 0x6F808 | 0x108BC8 / 0x10ABC8 | 2 |
| `Script::randomGotoScript(string const&)` | 0x6E110 | 0x6F90C | 0x108BC8 / 0x10ABC8 | 1 |
| `Script::expressionScript(string const&)` | 0x7041C | 0x71C54 | 0x108BC8 / 0x10ABC8 | 1 |
| `Scene::TeamConfig::update()` | 0xB5264, 0xB52BC | 0xB6D00, 0xB6D58 | 0x10FF90 / 0x111F90 | 2 |
| `StoryStageData::itemGet(int,int)` | 0xBDBA8, 0xBDBD0, 0xBDBF8 | 0xBF690, 0xBF6B8, 0xBF6E0 | 0x111394 / 0x113394 | 3 |
| **Total outside Scene::Game** | | | | **10** |

The six `Common::Rand` objects are all independently initialized, but the object owned by `Random.mm` (`0x107840` / `0x109840`) was not among the receiver addresses for these 30 direct operator call sites. Do not call it dead or unused: the current finding is only that no direct call among this enumerated set uses it.

## 4. A separate stack-local generator in GameOver

`Scene::GameOver::createGeneral(int,int)` constructs a separate MT19937 engine on its stack, seeds it from a fresh `time(0)` value for that invocation, and wraps it in a `boost::variate_generator` using an integer uniform range from zero to the last vector index.

- ARMv7 function begins at 0xBF3DC; the time call is at 0xBF488 and the MT seed call at 0xBF4B4.
- ARMv6 function begins at 0xC0EE0; the corresponding time/seed sequence is around 0xC0F8C–0xC0FB8.

This is not one of the six static `Common::Rand` objects and does not advance the Game-local battle stream.

## 5. What can alter the battle RNG sequence

`DamageCalculate` calls the Game-local RNG, so its MT state is also advanced by the other 19 direct Game call sites listed above whenever their guarded code paths execute. These include item-drop rolls, bombard target selection, bombardment, AI item decisions, retreat/send/inroad/avoid-bomb decisions, and computer-base selection.

The direct calls owned by `MapData`, `Script`, `TeamConfig`, and `StoryStageData` advance separate MT objects. They do not directly shift the Game-local engine. However, an indirect call from one of those subsystems into a `Scene::Game` method that itself uses the Game-local object can still advance the battle stream.

Therefore the old shorthand “all game systems share one global MT stream” is incorrect. The supported model is multiple translation-unit-local streams, with a Game-owned stream shared by battle and other Game routines.

## 6. First caller paths with guards and bounds confirmed

The first five direct Game-local call sites (counting the three separate `ItemDrop` instructions) now have concrete consumption rules:

| Caller / ARMv7 site | Bound `n` | Draw condition and count |
|---|---:|---|
| `DamageCalculate(int)`, 0x2E43C | 100 | The same call site is inside the inner trial loop. The enclosing side loop runs side 0 and then side 1, each for the computed `N` trials: `2 * N` MT outputs per ordinary successful `DamageCalculate` invocation. |
| `ItemDrop(int)`, 0x1571C | 255 | No draw if BASE_DATA +0x2C bit 0 is already set. Otherwise this first threshold roll is always made. |
| `ItemDrop(int)`, 0x1573C | 255 | Reached only if the first threshold does not select an item. |
| `ItemDrop(int)`, 0x1575C | 255 | Reached only if neither of the first two threshold rolls selects an item. If the third threshold also fails, the function exits without setting the item-drop flag. |
| `GetBombardTarget(int)`, 0x10A10 | current target-list count (`Game +0xA894`) | If the list count is <= 0, return -1 without a draw. Otherwise draw one index from the non-empty target list. |

For `ItemDrop`, the three threshold comparisons are strictly `threshold > randomValue`: a successful first or second comparison short-circuits the later rolls. The flag at BASE_DATA +0x2C bit 0 is tested before all three calls and is set only after an item slot has been selected.

For `DamageCalculate`, the side selector starts at 0 and the outer loop increments it until it reaches 2. Within each side pass, the loop counter advances once per `n=100` call. Thus the battle trial count and side order—not a hidden second random call site—explain the `2N` engine advances.

The ARMv6 call-site addresses are respectively 0x2F3E8, 0x16214/0x16234/0x16254, and 0x113EC. The same n values, early exits and branch structure are present in ARMv6. Only the addresses differ.

## 7. Remaining direct Game-local RNG call sites: guards and bounds

The remaining 15 direct call sites have now been mapped at the branch/argument level in both slices. A callsite can execute repeatedly inside its enclosing loop; counts below are per reached call instruction, not a promise that a whole method always draws a fixed number of values.

| Caller / ARMv7 call VA | ARMv6 call VA | Bound passed as n | Native path condition / repeat behavior |
|---|---:|---|---|
| `SetFreeItem(int)` / 0x12924 | 0x13364 | Remaining sum of the 30-entry local weight array | After clearing the five item slots to -1, the function checks the supplied state's entered bit in Game +0xA7EC. A clear bit returns without reaching the draw. When entered, it builds the 30 weights and loops up to Game +0xA82C. For a new Free Map start this limit is copied from StageConfig::initItemCount through TeamConfig/FreeModeData +0x08; map IDs 11/18/31 can conditionally override it to 0/4/5, fallback is 2. See `docs/GAME_A82C_INITIALIZATION_NOTES.md`. Each pass draws from the remaining total weight, stores the selected item, zeroes that item's weight, and subtracts it from the residual total. Suspend save/load persists the field as vector entry 29. The Random wrapper consumes no MT output if a residual total is <=0. |
| `ComputerUseItem()` / 0x1A064 | 0x1ACA8 | Number of gathered candidate states | Builds a local candidate list from the four state slots using the native item-usability checks. The code tests the final count and returns without a draw when it is <=0; otherwise it draws one candidate index. `updateComputer()` calls this overload when Game +0xA850 equals -1, before the per-state ComputerFunc pass. |
| `ComputerUseItem(int,int)` / 0x1A5FC | 0x1B24C | Game +0xA7F0 | One draw when this site is reached; if the field is <=0, the Random wrapper returns 0 without advancing MT. This site follows the accumulated army-strength calculation. |
| same / 0x1A7E4 | 0x1B434 | 100 | Reached on the relevant item-use branch. It can be reached as the enclosing state/item logic iterates; it is not a guaranteed once-per-invocation draw. |
| same / 0x1A880 | 0x1B4D0 | 100 | Reached only when the preceding `GetItemIndex(state, slot)` result is not -1. |
| same / 0x1ABF0 | 0x1B83C | 100 | Reached only when the first scored base candidate is not the -1 sentinel. |
| same / 0x1AE1C | 0x1BA68 | 100 | Reached only when the second scored base candidate is not the -1 sentinel. |
| same / 0x1B1A8 | 0x1BDF4 | 30 | Reached only when the route/destination candidate index is not -1. |
| same / 0x1B4BC | 0x1C140 | 2 | Reached only on an exact equality/tie between the two compared scores; the non-tie branch skips the random call. |
| `BombardFunc()` / 0x1C074 | 0x1CCEC | 100 | The function exits immediately when the byte at Game +0xA804 is zero. Its map-index-39 special branch can also exit before the ordinary bombard loop. In the active ordinary path, the call is inside a loop whose count is held in the local stack slot `sp+0x7C`; one n=100 draw is made per reached iteration. |
| `ComputerRetreat(int)` / 0x23474 | 0x24288 | 200 | For each MakeBaseList candidate, the routine first requires `GetArmy(state) <= Game+0xA7F0` and `GetFreeArmy() != -1`. It then consumes one draw and tests `random < generalData[STATE_DATA[state].generalId].field(+0x10)` **before** checking source BASE_DATA +0x1C or any passable/reservation/destination conditions. Thus an available-army candidate can consume a draw even when it later fails the attack/route gates; no draw occurs above the army limit or without a free row. Details: `docs/COMPUTER_AI_NOTES.md`. |
| `ComputerSendArmy(int)` / 0x23740 | 0x2455C | `q = trunc_toward_zero(available * (5 - Game+0xA7F0) / 5)`, where `available` is the source active-state soldier slot minus one only when the source owner equals the active state; full path and candidate gates are in `docs/COMPUTER_SEND_ARMY_NOTES.md` | The method selects one source/direction before reaching the call. No valid important base or no selected source/direction means no call. Otherwise exactly one Random call is made; `q <= 0` returns 0 without advancing MT, and `q > 0` consumes one Game-local MT output. The reservation-mask check happens after this draw. |
| `ComputerInroad(int,int&)` / 0x24A48 | 0x25870 | `q = trunc_toward_zero(m / (d + 1))`; see `docs/COMPUTER_AI_NOTES.md` for the preceding destination-power formula for `m` and `d = Game +0xA7F0` | Reached once after a winning source/direction is selected. If `q <= 0`, Random returns 0 without consuming MT; otherwise exactly one Game-local MT output is consumed. The route-score, source/direction gates, and final amount clamp are now documented in `COMPUTER_AI_NOTES.md`. |
| `ComputerAvoidBomb(int)` / 0x24C74 | 0x25AA4 | 100 | Exactly one positive-bound draw at function entry on every reached invocation. It computes `threshold = 5*(Game+0xA7F0) + m_generalDat[STATE_DATA[state].generalId].int32_at(+0x10)` and continues only when `random < threshold`; `random >= threshold` returns before Bomb/base scans. No other Random call exists in this function. Its caller `ComputerFunc` invokes `ComputerMoveHead` then `ComputerAvoidBomb` only when `Game+0xA744 == 1 + 10 * (5 - Game+0xA7F0)`; both ARM slices implement `2*(5-difficulty) + 8*(5-difficulty) + 1`, not a factor of 9. See `docs/GAME_TURN_STATE_NOTES.md` for the full countdown and per-difficulty values. See `docs/COMPUTER_AVOID_BOMB_NOTES.md` for Bomb-target matching, four-direction evacuation selection and the confirmed caller/helper dispatch-pool double debit. |
| `SetComputerBase(int,bool)` / 0x2F6A8 | 0x30670 | Candidate-vector size | Scans all 100 bases and adds a base only when owner at BASE_DATA +0x04 is -1 and type at +0x00 is 0. It tests `vector.empty()` before calling Random(size), so an empty candidate set consumes no MT output; otherwise one draw selects the candidate. |

### AI call ordering visible in the update path

`updateComputer()` first checks the script/process guards. If Game +0xA850 is -1, it calls the no-argument `ComputerUseItem()` before processing the entered-state AI slots.

For each state whose entered bit and per-state update conditions pass, `ComputerFunc(state)` runs the following direct sequence:

1. Optional `ComputerMoveHead(state)` then `ComputerAvoidBomb(state)`, only under `Game+0xA744 == 1 + 10*(5 - Game+0xA7F0)`. This is a one-value-per-cycle AI checkpoint: 51/41/31/21/11 for difficulty indices 0/1/2/3/4. The Game +0xA744 rollover/countdown is fully traced in `docs/GAME_TURN_STATE_NOTES.md`.
2. `ComputerInroad(state, ...)`.
3. `ComputerSendArmy(state)`.
4. `ComputerRetreat(state)`.
5. `ComputerUseItem(state, ...)`; this routine may additionally call `SetFreeItem(state)`, which has its own residual-weight draw loop.

This gives the order within a ComputerFunc invocation. Its position in the GamePlay pass is now connected to the render/scene process chain in [GAME_UPDATE_DISPATCH_NOTES.md](GAME_UPDATE_DISPATCH_NOTES.md): BattleFunc/DamageCalculate and capture ItemDrop precede updateComputer; the per-state AI follows inside updateComputer; TurnEndFunc, SetGameEnd and per-update BombardFunc follow it. Conditional SetComputerBase draws can additionally occur during GameStart/LoadMapData. This establishes the internal update chronology but not the wall-clock cadence of drawView or the complete ordering of user input events.

ARMv6 uses the paired addresses in the table and has the same branch decisions and passed bounds at these sites. The differences are code addresses, not a different random-consumption formula.

## 8. Higher-level update and start ordering

### Game start / retry / resume

`GameStart(bool)` (ARMv7 0x37F10, ARMv6 0x38F44) calls `initState()` and then `LoadMapData(true)`. It does not reseed the static Game-local Common::Rand object. On the `LoadMapData` path where the Game mode is 1 and the map/game-state guard at `Game +0xA404` is positive, it can call `SetComputerBase(state, setHeadBase)` in state order 0, 1, 2, 3. Each state call additionally requires its entered-state bit, requires it not be the current state, and passes `setHeadBase = (STATE_DATA[state].headBaseIndex == -1)`. `SetComputerBase` scans all 100 bases for neutral-owned type-0 candidates; when the candidate vector is non-empty it consumes exactly one Game-local draw with the vector size as n, then assigns the selected base. Thus fresh start, retry, or resume can advance the existing Game RNG during map initialization, but only on those gates and only for states with at least one candidate.

`retryGameStart()` (ARMv7 0x38144) calls `GameStart(false)` then `GameSceneInit()`; it does not reseed the Game-local engine. `startResumeGame(int)` calls `suspendLoad()`; its initial `GameStart(true)` can still run the conditional `LoadMapData` / `SetComputerBase` path, but it does not write Game +0xA744 (see `GAME_TURN_STATE_NOTES.md`, sections 2 and 11). The saved countdown is restored later, and certain saved-process fallback branches can call `GameStart(false)` after that restore. Do not equate resume with either “no RNG draws” or “RNG reset”.

### What the suspend snapshot does not contain

`suspendSave(bool)` copies explicit Game-owned fields and arrays (including the 100 × 0xB4 BASE_DATA array, ARMY_DATA, and other state vectors) into its save payload. The Game-local `Common::Rand` engine is a separate translation-unit-local static BSS object at ARMv7 0x104EF0 (ARMv6 0x106EF0), not a member of the Game instance or one of the copied Game arrays. The inspected suspend-save path does not serialize this BSS object or its 624-word MT state. `suspendLoad()` restores the Game-owned save fields but has no call to the Game RNG seed routine and no direct restoration of the Game-local MT state. Therefore an in-process suspend/resume normally leaves the static MT engine where it was, with a possible additional draw from conditional `SetComputerBase` during the `GameStart` map reload. The same applies to `retryGameStart()`: it resets Game scene state but not the static BSS RNG object. A fresh process runs static initialization again and seeds the object via `time(0)`; this is not a deterministic replay seed.

The ordinary `SaveData::Story` 72-byte staging projection likewise contains no Game-local static RNG state. This finding is a scope statement about the inspected native save paths; it does not assume how a process may be terminated or restored by the operating system.

### Per-update ordering around combat and AI

The `updateGamePlay()` function is ARMv7 0x30B2C and ARMv6 0x31B5C. Its `TurnEndFunc()` call is at ARMv7 0x30DCC and ARMv6 0x31DFC (both addresses are independently listed in `docs/MAP_RECORD_NOTES.md`). It calls the major Game paths in this order:

1. `updateCharacter()` (ARMv7 0x30D4C), which calls `BattleFunc()` at 0x2F578 before updating the AttackAnimationList. Any `DamageCalculate` calls and capture-branch `ItemDrop` calls reached by this BattleFunc pass therefore precede the AI pass in this `updateGamePlay` invocation.
2. `updateComputer()` at 0x30DC4, unless `Game +0xA7E4 == 5`. It returns immediately while Script is running or when Game +0xA87C is nonzero. When Game +0xA850 == -1 it first calls the no-argument `ComputerUseItem()`; then it visits entered state slots in order 0, 1, 2, 3. Each per-state `ComputerFunc(state)` requires the state to be different from the current state and its ruined-state flag at Game +0xA810 to be false.
3. `TurnEndFunc()` at 0x30DCC.
4. `SetGameEnd()` at 0x30DD4.
5. The separate per-update `BombardFunc()` at 0x30DDC, followed by lava, bomb-item, and WarInfo updates.

This is the call order inside one `updateGamePlay()` pass, not a claim that every called method performs its full action each frame. `TurnEndFunc` advances the Game +0xA744 update-pass countdown and invokes `turnEnd()` only when the post-decrement value is exactly zero; the counter's -7→400 rollover, 400-step countdown, fresh-start sequence and Network server/client guards are now documented in `docs/GAME_TURN_STATE_NOTES.md`. `turnEnd()` then calls `turnEndBombard()` at ARMv7 0x1D9CC. The latter is a different path from the per-update `BombardFunc()`.

`turnEndBombard()` scans the 100 BASE_DATA entries in groups of four. For each record whose type at BASE_DATA +0x00 is 4, it increments +0x24; if the incremented signed value is positive, it resets +0x24 to zero and calls `GetBombardTarget(baseIndex)`. It may therefore call the target selector multiple times during one turn-end operation—once for each qualifying bombard base. Each call advances Game-local MT only when that base's target candidate list is non-empty; otherwise `GetBombardTarget` returns -1 without an operator draw. For the ordinary initialized +0x24 value of zero, the increment is positive, so each type-4 base reaches the target-selection call when `turnEndBombard` runs.

The AI function order within one reached `ComputerFunc(state)` remains: optional `ComputerMoveHead` then `ComputerAvoidBomb`; `ComputerInroad`; `ComputerSendArmy`; `ComputerRetreat`; `ComputerUseItem(state,...)`. The exact +0xA744 countdown and the difficulty-scaled head/avoid checkpoint are now known (see `docs/GAME_TURN_STATE_NOTES.md`); the remaining chronology work is native runtime cadence/RNG capture and any turn-state paths outside this counter.

## 9. Remaining work before an exact battle replay

The Game-local RNG object ownership, all 20 direct call-site bounds/gates, GameStart/retry/resume behavior, and the internal `updateGamePlay()` order are documented above. The AI routines now covered by native reference notes are ComputerInroad/ComputerRetreat (`COMPUTER_AI_NOTES.md`), ComputerSendArmy (`COMPUTER_SEND_ARMY_NOTES.md`), GetImportantBase (`GET_IMPORTANT_BASE_NOTES.md`) and ComputerAvoidBomb (`COMPUTER_AVOID_BOMB_NOTES.md`). ComputerInroad and ComputerAvoidBomb both have a confirmed pre-debit plus SetArmyMove dispatch-pool debit; ComputerSendArmy and ComputerRetreat rely on the one debit inside SetArmyMove. This does **not** make exact battle replay available.

### Game +0xA82C: Free Map source, suspend persistence, and resume ordering

`SetFreeItem(int)` (ARMv7 entry VA `0x127B8`) reads Game +0xA82C at `0x128F8–0x12900` and uses it as the maximum number of residual-weight item-selection passes. ARMv6 reads the same object word through a literal-pool load: the literal at `0x13668` is `0x0000A82C`, loaded at `0x13334`. The two executable slices agree on the field offset and use.

#### Fresh Free Map initialization

The initial value for a **new Free Map session** is now traced end-to-end in [GAME_A82C_INITIALIZATION_NOTES.md](GAME_A82C_INITIALIZATION_NOTES.md):

1. `StageConfig::show(mapID)` calls `StageConfig::initItemCount(mapID)`.
2. `initItemCount` asks `FixCondition::getDispInitItem(mapID)`. The helper returns optional overrides for map ID 11 → 0, 18 → 4, and 31 → 5. The override is applied only when the optional is engaged and an additional global-pointer guard is non-null; otherwise StageConfig +0xB00 is set to 2.
3. `StageConfig::updateCharacterSelect()` passes +0xB00 to `TeamConfig::setStageConfig`, which stores it at `TeamConfig +0x1DC`, i.e. embedded `FreeModeData +0x08`.
4. `Scene::Game::startFreeGame(FreeModeData const&)` copies FreeModeData +0x08 to Game +0xA82C, checks the value is <=5, then calls `GameStart(false)`.
5. Only after that copy does selector-1 `initState(int)` reach `SetFreeItem(state)`.

Thus the ordinary new Free Map path initializes the SetFreeItem loop limit before its first read. Keep the optional/global-pointer gate; do not state that map IDs 11/18/31 always use their override regardless of the guard.

Other top-level selectors examined:
- selector 0 Story uses StoryStageData in `initState(int)` and does not call SetFreeItem there;
- selector 2 Tutorial and selector 5 Network do not take the SetFreeItem branch;
- selector 1 Free Map copies FreeModeData +0x08 as described;
- selector 4 also reaches SetFreeItem inside `initState(int)`, but no distinct top-level entry that freshly establishes selector 4 was identified. Its route remains open.

#### Suspend vector serialization and restore

The field is explicitly added to the integer vector assembled by `Scene::Game::suspendSave(bool)`:

- ARMv7 `suspendSave` entry `0x2BBAC`; at `0x2C018` the code forms `Game + 0xA800 + 44` (= `Game + 0xA82C`) and calls `std::vector<int>::push_back(int const&)` at `0x2C020`.
- ARMv6 `suspendSave` entry `0x2CAEC`; the corresponding push is at `0x2CF58–0x2CF60`.

Counting the vector entries from its beginning, including the two leading metadata integers (1 and 0), the nearby sequence is:
- entry 28: `Game +0xA744`;
- entry 29: `Game +0xA82C`;
- entry 30: the byte at `Game +0xA828`, widened to an integer;
- entry 31: `Game +0xA84C`.

The load path restores +0xA82C through a computed destination:
- ARMv7 `suspendLoad` entry `0x389E8`: `0x38C78` loads base offset `0xA744`; `0x38C7C` adds 232 (`0xE8`) to form `0xA82C`; `0x38C94` loads the saved integer and `0x38C9C` stores it through the computed address.
- ARMv6 `suspendLoad` entry `0x39BB8`: equivalent calculation at `0x39E48–0x39E4C`, load at `0x39E64`, store at `0x39E6C`.

#### Resume order: GameStart happens before restoring vector entry 29

The resume path does **not** operate on the prior Game object. Manager's scene-ID-4 path releases the prior scene-map entry, allocates a new `Scene::Game` object with `operator new(0xAC44)`, and runs its constructor before invoking `startResumeGame(int)` on the new object. `startResumeGame` sets `Game +0xA7E4` from its argument (asserted 0 or 1), then calls `suspendLoad()`. The constructor's explicit fills are `[Game +0xA830, Game +0xA844)` = -1 and `[Game +0xA854, Game +0xA87C)` = 0; it does not initialize `Game +0xA82C`.

Inside `suspendLoad`, the code calls `GameStart(true)` before restoring the saved scalar fields:

- ARMv7 GameStart call at `0x38AE0`;
- ARMv6 GameStart call at `0x39CB0`.

Under selector 1, this pre-restore `GameStart(true)` pass reaches `SetFreeItem`, which reads the new object's `Game +0xA82C` before vector entry 29 is restored. Because the constructor does not initialize that word, the read is allocator-provided/statistically indeterminate. It is **not** the prior Game object's value and is **not** the saved snapshot value. The later vector entry-29 restore writes the saved integer to Game +0xA82C through the computed destination above. The native ordering and new-object lifecycle are documented in [GAME_A82C_INITIALIZATION_NOTES.md](GAME_A82C_INITIALIZATION_NOTES.md), section 6.1. Do not model the early value as zero, previous-session state, or the saved value; do not reorder the restoration before GameStart.

The complete Free Map start source, other selector paths and resume ordering are recorded in [GAME_A82C_INITIALIZATION_NOTES.md](GAME_A82C_INITIALIZATION_NOTES.md).

### Remaining bounded analysis

1. Establish what can and cannot be reproduced for the Game-local MT stream at runtime. The six translation-unit streams, all 20 Game-local call-site bounds/gates, `updateGamePlay()` internal order, start/retry/resume behavior and all traced AI draw calls are documented. The Game-local engine is seeded from `time(0)`, its BSS state is not in Story/suspend saves, and a seeded unit-test fixture (5489) is not an observed original runtime state. A native-observed seed/state/output fixture or a defensible capture method is still required before claiming exact replay.
2. Finish any turn-state paths outside Game +0xA744 and map which input/event/process transitions gate each `updateGamePlay()` pass. The +0xA744 countdown, logical `turnEnd()` boundary and difficulty-scaled AI checkpoint are resolved in `docs/GAME_TURN_STATE_NOTES.md`; the render→Manager→GameScene process chain and process table are in `docs/GAME_UPDATE_DISPATCH_NOTES.md`. Keep drawView callback frequency explicitly unknown until runtime evidence exists.
3. Finish the remaining turn-state reconstruction and exhaustive Sally invalidation audit, then capture full-state native battle fixtures to validate DamageCalculate and state transitions against actual game data.
4. Keep general-data +0x0C/+0x10 as raw field names unless direct source/UI linkage is found. Their complete 12×0x14 table and all current consumers are documented in `docs/GENERAL_DATA_TABLE_NOTES.md`; `GeneralParameter::active/escape/item` are separate static lookup maps used by TeamConfig's presentation helper and are not proven aliases for these raw columns. Do not infer labels such as aggression or escape tendency from the consumers alone.

Do not reopen the Game +0xA82C vector-index/resume lifecycle or the Game +0xA7E4 selector-4 writer audit: those have separate dedicated findings in `docs/GAME_A82C_INITIALIZATION_NOTES.md` sections 6.1 and 8–9.

Do not merge the translation-unit streams, assume that separate `time(0)` calls produce different values, or replace the native `(output >> 4) % n` mapping.


## 10. Replay boundary and raw native snapshot handoff

The statically verifiable boundary is now explicit:

| Capability | Evidence / result | Remaining limitation |
|---|---|---|
| MT19937 recurrence and two-bank twist | `NativeMt19937` matches `std::mt19937` for 20,000 draws and at all 624/1,248-word bank boundaries. | This validates the algorithm, not a game's actual time-derived seed. |
| Native object memory shape | Snapshot is exactly `0x1384` bytes: Bank A `0x0000..0x09BF`, Bank B `0x09C0..0x137F`, cursor at `0x1380`. | No live process dump has been captured. |
| Replay from a known engine state | Snapshot import/export accepts the raw little-endian `0x1384` block and validates its cursor transactionally. | It requires a real native dump at a known battle boundary. |
| Game draw transform | Native bound gate and `(output >> 4) % n` are mapped; `n<=0` consumes no output and `n>0` consumes exactly one. | Call bounds/branches after a chosen boundary must still be replayed. |
| Game startup/retry/resume | `GameStart`, `retryGameStart` and `startResumeGame` do not reseed the static Game stream. `LoadMapData` may consume conditional `SetComputerBase` draws in state order. | Exact draw prefix depends on map candidates, entered-state bits and the stream's prior process history. |
| Suspend/save | The static BSS RNG is not part of Game-owned suspend vectors or Story staging; in-process resume does not restore/reseed it. | A process restart creates a new time-seeded stream; this is not portable deterministic continuation. |

**What can be reproduced now:** any deterministic MT continuation for which a valid seed or complete native snapshot is supplied, together with the sequence of positive bounds. The battle trial helper's algorithmic draw count is already tested. **What cannot yet be claimed:** an exact original battle replay, because there is no LLDB-captured runtime seed/state and the full process history/frame/input conditions before that boundary are not a fixture.

`NativeMt19937::restoreFromLittleEndianBytes()` accepts the raw LLDB memory block; `writeLittleEndianBytes()` emits the same native little-endian layout for byte comparison. Regression tests cover cursor positions 0, 623, 624, 625, 1247, 1248 and later-bank boundaries, as well as short/null dumps and invalid cursor rejection. The synthetic seed 5489 remains only a deterministic algorithm fixture.

The next static subtask is to classify which Game process/input states admit another `updateGamePlay()` pass and which suspend/script/dialog paths defer or suppress it. The live draw cadence remains outside static proof: `NSTimer` is configured at a nominal 30 Hz, but delivery jitter and callback scheduling require runtime observation. Do not equate timer configuration to measured update frequency.

## 11. Process/input gates and the RNG stream boundary

The cross-function admission order for `Game::updateGamePlay()` is now consolidated in `GAME_UPDATE_DISPATCH_NOTES.md` section 11. The important RNG distinction is:

- `EventCtrl()` precedes `isRun()`. An active Script may therefore make progress while the process-9 call to `updateGamePlay()` is withheld.
- Script's `Common::Random` state is a separate object from the Game-local static generator. Script draws during EventCtrl are not Game-stream draws.
- Process 9 is the sole **switch arm** in the ordinary GameScene process table that routes directly to `updateGamePlay()`. It is not the only caller: selector-5 item-screen handlers in processes 12–16 also call GamePlay (see `GAME_UPDATE_DISPATCH_NOTES.md`, section 12). Process 20 bypasses only the active-Script early return and does not call `updateGamePlay()`.
- The process-9 gate and selector-5 item-screen gates do not prove that the Game-local RNG is globally idle. `LoadMapData` and conditional `SetComputerBase` work can draw outside GamePlay as well.
- Touch callbacks are a separate route; they mutate state for a later admitted GamePlay pass—normally process 9, or the selector-5 item-screen routes in processes 12–16—but do not directly invoke `updateGamePlay()`.
- The nominal NSTimer 30 Hz setting is not measured callback or gameplay cadence.

These gates make the known Game-local draw chronology more precise, but do not remove the live-capture blocker: there is still no native LLDB seed/state dump, and no exact original battle replay is claimed. The raw `0x1384`-byte snapshot import/export added in the preceding section is ready to consume such a dump when one exists.

## 12. Synchronous Sally touch actions do not advance the Game-local MT stream

**Source:** supplied universal Mach-O SHA-256 \`fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de\`. The call-edge census below was checked in both ARMv7 and ARMv6 slices against the 20 Game-local RNG call sites in section 3.

### Accepted manual-send route

When Sally/manual-send mode is active, the process-9/15 \`touchEnd()\` path invokes \`singleTapEnd()\` synchronously. The paired caller sites are ARMv7 \`0x30A34\` and ARMv6 \`0x31A1C\`.

\`singleTapEnd()\` has two accepted direction routes:
- direct arrow hit → \`troop(direction)\`: ARMv7 \`0x30040\`; ARMv6 \`0x31008\`;
- accepted \`isSelectDestBase()\` optional tuple → \`troop(direction)\`: ARMv7 \`0x30104\`; ARMv6 \`0x310CC\`.

If the destination result is absent/invalid, the same synchronous method calls \`cancelArmy()\`: ARMv7 \`0x30118\`; ARMv6 \`0x310E0\`.

\`troop()\` rechecks \`IsTroops(source=A620, active=A7E8, direction, 0)\` (ARMv7 \`0x22EB4\`, ARMv6 \`0x23CB8\`), then requires a strictly positive pending-send word at \`BASE_DATA +0xA0 + 4*activeState\`. On the accepted path it may call the type-5 helper \`sendStartArmyMove\` (ARMv7 \`0x22F18\`, ARMv6 \`0x23D1C\`), calls \`SetArmyMove(Game +0xABB8, direction, true)\` (ARMv7 \`0x22F30\`, ARMv6 \`0x23D34\`), then clears byte \`Game +0xA698\` after the move setup.

### Direct callees and draw-site comparison

The direct calls inside \`SetArmyMove()\` were enumerated. In ARMv7 they are ARMY_DATA/BASE_DATA accessors (\`0x22D28, 0x22D38, 0x22D70, 0x22D84, 0x22DF0, 0x22E34, 0x22E5C\`), \`playSe\` (\`0x22D64\`), \`GetChain\` (\`0x22DA0\`), \`SetArmySpeed\` (\`0x22DC4\`), \`SetArmyAnim\` (\`0x22DD8\`), and \`Game::EventCheck\` (\`0x22E28\`). ARMv6 has the matching calls at \`0x23B2C, 0x23B3C, 0x23B68, 0x23B74, 0x23B88, 0x23BA4, 0x23BC8, 0x23BDC, 0x23BF4, 0x23C2C, 0x23C38, 0x23C60\`. The only additional diagnostic call is \`NSLog\` at V7 \`0x22D54\` / V6 \`0x23B58\`.

The inspected direct callees \`GetChain\`, \`SetArmySpeed\`, and \`SetArmyAnim\` resolve to base/army/state accessors, \`GetBasePoint\`, \`GetUpParam\`, arithmetic helpers, or logging; none calls a Game-local \`Common::Random::operator()(int)\` site. The \`IsTroops()\` path calls \`IsPassable()\` and BASE_DATA/STATE_DATA accessors only. \`isSelectDestBase()\` uses base-index/destination-vector/world-point helpers, tuple construction and BASE_DATA accessors; no Game RNG call is present in its body or inspected direct callees.

The alternative \`cancelArmy()\` path calls \`sendDisposeArmy\`, BASE_DATA accessors, \`ArmyInit\`, and then tail-calls \`updateSortedArmyData()\`. Its paired explicit calls are V7 \`0x1853C, 0x18578, 0x18590, 0x185B8, 0x185D8, 0x185F0\`; V6 \`0x19144, 0x19188, 0x19198, 0x191C0, 0x191E0, 0x191F8\`. The inspected \`ArmyInit\` only uses ARMY_DATA row accessors; \`sendDisposeArmy\` resolves the Network singleton; \`updateSortedArmyData\` copies/sorts army backup data. No Game-local RNG operator call is present in these routines.

### EventCheck is a queue boundary, not synchronous Script execution

\`SetArmyMove\` calls the Game wrapper \`EventCheck\` at ARMv7 \`0x22E28\` / ARMv6 \`0x23C2C\`. The wrapper delegates to \`Script::EventCheck\` at V7 \`0x14770\` / V6 \`0x15218\`.

The paired \`Script::EventCheck\` entries are V7 \`0x73DAC\` and V6 \`0x755F0\`. After target and event-condition checks, a matched event tail-branches to \`Script::ReserveScript\` at V7 \`0x73EB4\` / V6 \`0x756F8\`. \`ReserveScript\` (entries V7 \`0x709CC\`, V6 \`0x721F4\`) updates the Script-owned event queue and may set the WarInfo tutorial message. It does not call \`ScriptFunc\` or \`EventCtrl\` in this routine. The later \`Script::EventCtrl\` update path calls \`ScriptFunc\` separately at V7 \`0x73C08\` / V6 \`0x7544C\`; that is outside the synchronous touch/SetArmyMove call chain.

Script's \`Common::Rand\` object is a different translation-unit-local MT stream from the Game object listed in section 2. A later Script command may therefore consume Script RNG, but that does not shift the Game-local stream used by \`DamageCalculate\`.

### Confirmed result and scope

- **Confirmed negative:** neither the synchronous Sally \`touchEnd → singleTapEnd → troop → SetArmyMove\` route nor the invalid-destination \`cancelArmy\` route reaches any of the 20 direct Game-local RNG call sites listed in section 3, when the mapped direct callees above are followed.
- **Confirmed queue boundary:** the SetArmyMove EventCheck edge can reserve a Script event, but does not execute ScriptFunc synchronously. Any subsequent Script processing occurs through the separate EventCtrl/update path and has a separate RNG object.
- **Not established:** whether a later admitted GamePlay update, AI pass, item path, map-load path, or a later Script/update transition draws from its respective stream. Also not established are actual touch/timer interleaving, NSTimer delivery cadence, indirect/reentrant behavior outside the recovered direct edges, or a live original-process RNG state.

This closes the **static synchronous-input → Game-local RNG census** only. It does not close native Game RNG capture or exact battle replay; the live LLDB seed/state dump remains a separate requirement.


## 13. Process GameEngineRuntime integration — separate from native suspend

The portable engine now has an explicit owner for the process-lifetime Scene::Game MT stream:

- GameEngineRuntime::seedGameLocalRandom(seed) accepts the actual 32-bit value returned by the native Game static initializer's time(0) call. It does not choose a fallback seed.
- restoreGameLocalRandomFromLittleEndianBytes() accepts the full native 0x1384-byte two-bank memory image; import validates the cursor before replacing the current engine state. restoreGameLocalRandomSnapshot() provides the equivalent typed entry.
- gameLocalRandomValue(n) exposes the native Common::Random::operator()(n) contract: n<=0 returns zero without requiring or advancing an MT engine; n>0 requires an initialized stream, consumes exactly one output and returns (output >> 4) % n.
- calculateNativeBattleRound() passes the owned stream into the existing game::calculateBattleRound() formula/RNG pass. It remains unavailable before a true seed or captured state is supplied. Explicit battle/Game/STATE_DATA inputs are still required; this facade does not own the native GamePlay call schedule.
- GameEngineGlobalsSnapshot includes the optional Game-local process RNG snapshot. Restoring a malformed cursor is rejected before any other Game globals or runtime owners are mutated. The regression verifies the previous dialog selector and both MT banks/cursor remain unchanged after rejection. A snapshot with no Game RNG state leaves the engine's RNG unknown rather than inventing state.
- applyNativeGameStart(false) and applyNativeGameStart(true) do not reseed or clear this stream. The original Common::Rand object is static BSS outside the Game instance; GameStart/retry/resume do not call its seed routine.

This is a portable process snapshot contract only. It does not add the MT block to GameSuspendPayload, SaveData::Story or the native fixed-prefix suspend vectors. The binary evidence in section 9 says the original suspendSave/suspendLoad paths do not serialize or restore the static BSS generator. An in-process resume therefore continues its current stream, while a new process obtains a fresh time-derived seed from static initialization.

Regression testGameLocalMt19937IntegratesWithBattleCalculationAndGlobalsSnapshot() in tests/cpp/test_game_engine_runtime.cpp checks: unseeded positive-bound battle calculation remains unavailable; nonpositive bounds return zero even before engine initialization and consume no output; a full engine-owned battle calculation agrees with the existing calculation driven by std::mt19937; GameStart(false) preserves the stream; portable process snapshot restores the exact continuation; malformed cursor rejection is transactional; and the raw little-endian block preserves both banks and the current cursor. Exact-SHA CI #2746 passed Python, native progression and SDL3.

Remaining replay blocker: no original-process LLDB seed/state capture has been performed. Exact replay still needs the actual game-local seed or a boundary snapshot plus the exact preceding process/update/input conditions and subsequent positive-bound call sequence. The engine integration does not turn the synthetic test seed 5489 into a captured match.
