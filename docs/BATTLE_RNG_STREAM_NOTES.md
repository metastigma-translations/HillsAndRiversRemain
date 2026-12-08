# Native battle RNG stream map

Status: the RNG object ownership and direct call-site grouping have been traced from the supplied universal Mach-O executable in both ARMv6 and ARMv7. Exact battle replay is not yet implemented: all call-site guards, runtime bounds and chronological ordering still need to be modeled.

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
| `SetFreeItem(int)` / 0x12924 | 0x13364 | Remaining sum of the 30-entry local weight array | After clearing the five item slots to -1, the function checks the supplied state's entered bit in Game +0xA7EC. A clear bit returns without reaching the draw. When entered, it builds the 30 weights and loops up to the value read from Game +0xA82C. Each pass draws from the remaining total weight, stores the selected item, zeroes that item's weight, and subtracts it from the residual total. The meaning/source of +0xA82C is not decoded yet. The Random wrapper consumes no MT output if a residual total is <=0. |
| `ComputerUseItem()` / 0x1A064 | 0x1ACA8 | Number of gathered candidate states | Builds a local candidate list from the four state slots using the native item-usability checks. The code tests the final count and returns without a draw when it is <=0; otherwise it draws one candidate index. `updateComputer()` calls this overload when Game +0xA850 equals -1, before the per-state ComputerFunc pass. |
| `ComputerUseItem(int,int)` / 0x1A5FC | 0x1B24C | Game +0xA7F0 | One draw when this site is reached; if the field is <=0, the Random wrapper returns 0 without advancing MT. This site follows the accumulated army-strength calculation. |
| same / 0x1A7E4 | 0x1B434 | 100 | Reached on the relevant item-use branch. It can be reached as the enclosing state/item logic iterates; it is not a guaranteed once-per-invocation draw. |
| same / 0x1A880 | 0x1B4D0 | 100 | Reached only when the preceding `GetItemIndex(state, slot)` result is not -1. |
| same / 0x1ABF0 | 0x1B83C | 100 | Reached only when the first scored base candidate is not the -1 sentinel. |
| same / 0x1AE1C | 0x1BA68 | 100 | Reached only when the second scored base candidate is not the -1 sentinel. |
| same / 0x1B1A8 | 0x1BDF4 | 30 | Reached only when the route/destination candidate index is not -1. |
| same / 0x1B4BC | 0x1C140 | 2 | Reached only on an exact equality/tie between the two compared scores; the non-tie branch skips the random call. |
| `BombardFunc()` / 0x1C074 | 0x1CCEC | 100 | The function exits immediately when the byte at Game +0xA804 is zero. Its map-index-39 special branch can also exit before the ordinary bombard loop. In the active ordinary path, the call is inside a loop whose count is held in the local stack slot `sp+0x7C`; one n=100 draw is made per reached iteration. |
| `ComputerRetreat(int)` / 0x23474 | 0x24288 | 200 | Inside the base-list scan, the path first requires a free army (`GetFreeArmy() != -1`) and `GetArmy(state) <= Game+0xA7F0`; further base/path/reservation checks govern the rest of the candidate logic. A qualifying loop pass reaches one draw. It is not a fixed one-draw-per-method rule. |
| `ComputerSendArmy(int)` / 0x23740 | 0x2455C | Dynamic signed integer derived from the selected base's owner-specific soldier slot and `(5 - Game+0xA7F0)`, divided by 3 | The method scans up to 100 bases. If no target survives candidate evaluation (target remains -1), it returns without reaching the call. Otherwise it reaches the random call once; a non-positive computed bound returns 0 without advancing MT. |
| `ComputerInroad(int,int&)` / 0x24A48 | 0x25870 | Dynamic signed integer computed by the route-scoring/division path immediately before the call | One call whenever this particular candidate-evaluation path reaches the instruction. A non-positive bound consumes no MT output. The full route-scoring gate and loop interaction are still being reconstructed; do not treat it as one guaranteed draw per ComputerInroad invocation. |
| `ComputerAvoidBomb(int)` / 0x24C74 | 0x25AA4 | 100 | One draw at function entry. Its direct caller is `ComputerFunc(int)`; that caller invokes `ComputerMoveHead(int)` followed by `ComputerAvoidBomb(int)` only when `Game+0xA744 == 1 + 9 * (5 - Game+0xA7F0)`. |
| `SetComputerBase(int,bool)` / 0x2F6A8 | 0x30670 | Candidate-vector size | Scans all 100 bases and adds a base only when owner at BASE_DATA +0x04 is -1 and type at +0x00 is 0. It tests `vector.empty()` before calling Random(size), so an empty candidate set consumes no MT output; otherwise one draw selects the candidate. |

### AI call ordering visible in the update path

`updateComputer()` first checks the script/process guards. If Game +0xA850 is -1, it calls the no-argument `ComputerUseItem()` before processing the entered-state AI slots.

For each state whose entered bit and per-state update conditions pass, `ComputerFunc(state)` runs the following direct sequence:

1. Optional `ComputerMoveHead(state)` then `ComputerAvoidBomb(state)`, only under the Game +0xA744 equality above.
2. `ComputerInroad(state, ...)`.
3. `ComputerSendArmy(state)`.
4. `ComputerRetreat(state)`.
5. `ComputerUseItem(state, ...)`; this routine may additionally call `SetFreeItem(state)`, which has its own residual-weight draw loop.

This gives the order within a ComputerFunc invocation, not the global order of all turn/update systems. BombardFunc, SetComputerBase, item drops, and DamageCalculate must still be placed relative to this AI pass using their actual update callers before a complete chronological RNG replay can be claimed.

ARMv6 uses the paired addresses in the table and has the same branch decisions and passed bounds at these sites. The differences are code addresses, not a different random-consumption formula.

## 8. Remaining work before an exact battle replay

The six translation-unit-local streams, 30 direct call sites, and caller-level bounds/early exits for all 20 Game-local sites are now documented. This is still not an exact replay. The remaining bounded analysis is:

1. Trace the higher-level update/turn call graph to order `ComputerFunc`, `BombardFunc`, `ItemDrop`, `SetComputerBase`, and `DamageCalculate` on a real ordinary battle path.
2. Verify whether Game-local MT state is reset, copied, persisted, or left untouched by fresh start, save/load, suspend/resume, retry, and battle restart.
3. Recover the exact source/value of Game +0xA82C and finish the route-scoring gates for `ComputerInroad`.
4. Only then add a serialized MT-state or native-observed output fixture. Seed 5489 remains a reproducible unit-test seed, not a reconstruction of the original `time(0)` seed.

Do not merge the translation-unit streams, assume that separate calls to `time(0)` produce different values, or replace the native modulo path.

The stream ownership and static seeding paths are now known, but exact replay is not yet established. The next bounded analysis is to trace the guards, argument `n`, and dynamic execution conditions for the 20 Game-local call sites, then determine which can run between the Game initializer and a given `DamageCalculate` pair of N-trial loops.

In particular:

1. Recover every bound and branch condition at the 20 sites, including the seven calls within `ComputerUseItem(int,int)`.
2. Establish the ordering of AI/item/bombard operations relative to `BattleFunc` and `DamageCalculate`.
3. Check whether save/load, retry, or game restart paths reseed, copy, or preserve the Game-local engine state.
4. Only then add a serialized MT-state or native-observed output fixture. Seed 5489 remains a reproducible unit-test seed, not a reconstruction of the original `time(0)` seed.

Do not merge the translation-unit streams, assume that separate calls to `time(0)` produce different values, or replace the native modulo path.
