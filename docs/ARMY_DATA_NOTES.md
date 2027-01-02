# ARMY_DATA — army record and movement lifecycle

Status: the fixed 14-word runtime layout and the normal send → route-segment → arrival/relay/merge path are traced in ARMv6 and ARMv7. The ComputerInroad source/direction scoring, selected-amount formula, and its interaction with SetArmyMove are separately documented in [COMPUTER_AI_NOTES.md](COMPUTER_AI_NOTES.md). Other AI candidate models, the complete battle-damage/game-state replay, and the meanings of raw words +0x2C/+0x30 are not all recovered.

## Record layout and array

`ARMY_DATA` is a fixed 0x38-byte record containing fourteen 32-bit words. `Scene::Game` owns an array of 30 records beginning at `Game +0x9D50`.

| Offset | Runtime field | Evidence-backed meaning |
|---:|---|---|
| +0x00 | `ownerStateIndex` | Owner/state index. Used for base soldier slots, directional reservation bits, ownership and union checks. |
| +0x04 | `importantBaseIndex` | The BASE_DATA index selected by `GetImportantBase(state)` in `ComputerSendArmy`. It is stored in the AI army record and used by `ArmyArrival` as the return/relay target. Manual player-created army records set it to -1. |
| +0x08 | `soldierCount` | Troop quantity carried by this army. |
| +0x0C | `sourceBaseIndex` | BASE_DATA index from which the current route segment starts. On a relay, the prior destination is promoted to the new source. |
| +0x10 | `directionIndex` | Selected numeric neighbor slot, 0..3, on the current source base. |
| +0x14 | `targetBaseIndex` | Next BASE_DATA index for the current route segment, read from the selected source-base neighbor link. |
| +0x18 | `chainIndex` | Numeric connection/chain slot returned by `GetChain(source,target)`; used to choose the middle segment geometry. It is not a map index. |
| +0x1C | `progress` | Current movement progress value advanced by BattleFunc during gameplay updates. |
| +0x20 | `progressLimit` | Total progress threshold for arrival. BattleFunc calls ArmyArrival after progress exceeds this value. |
| +0x24 | `segmentSpan` | Progress span for the source-exit and target-entry portions of the path. GetArmyPath/GetArmyPoint use it to divide the trajectory into three portions. |
| +0x28 | `armyEventValue` | Integer passed through the explicit `setArmyEvent/getArmyEvent` accessors. SetArmyMove resets it to -1. Its broader event semantics are not decoded here. |
| +0x2C | raw word | Constructor initializes -1; SetArmyMove also resets it to -1. No gameplay meaning is established. Preserve it. |
| +0x30 | raw word | Constructor initializes 0; SetArmyMove resets it to 0. No gameplay meaning is established. Preserve it. |
| +0x34 | `movementVisualState` | Small selector/state constrained to 0..3 and consumed by drawArmy for the army's movement presentation. SetArmyMove initially passes the army owner to SetArmyAnim, but BattleFunc later changes this value at path-segment boundaries based on route geometry. It is not a stable owner or direction field. |

**Correction (2026-12-30):** the earlier `sourceBaseOwnerSnapshot` attribution was wrong. In both ARM slices, `ComputerSendArmy(state)` calls `GetImportantBase(state)`, retains that returned BASE_DATA index, and stores it in ARMY_DATA +0x04 (ARMv7 store at `0x23784`; ARMv6 at `0x245A0`). The manual player path leaves +0x04 at -1. `ArmyArrival` compares +0x04 with the current target index at +0x14; when they differ and the target is friendly with no active battle, it calls `GetBasePath(target,+0x04,owner)` and may relay the army toward this important base (ARMv7 `0x2C9E0–0x2CA40`; ARMv6 `0x2D958–0x2D9B8`). Thus +0x04 is a selected important-base index, not an owner snapshot.

## Constructor, allocation, and partial reset

The `ARMY_DATA::ARMY_DATA()` constructor sets the fourteen words to:

| Offset | Initial value |
|---:|---:|
| +0x00 | -1 |
| +0x04 | -1 |
| +0x08 | 0 |
| +0x0C | -1 |
| +0x10 | -1 |
| +0x14 | -1 |
| +0x18 | -1 |
| +0x1C | -1 |
| +0x20 | 0 |
| +0x24 | 1 |
| +0x28 | -1 |
| +0x2C | -1 |
| +0x30 | 0 |
| +0x34 | 1 |

Paired constructor evidence: C2 entry ARMv7 `0x6B3F4` / ARMv6 `0x6CBAC`; C1 thunks `0x6B43C` / `0x6CBF4`. All fourteen consecutive word stores are ARMv7 `0x6B400..0x6B434` and ARMv6 `0x6CBB8..0x6CBEC` in `+0x04` increments. Exact offset-to-store mapping is in `GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 33.

The Game C2 constructor default-constructs the `boost::array<ARMY_DATA,30>` at `Game +0x9D50`. Its element stride is `0x38`; the constructor loop visits three batches of ten rows (`start+0x000`, `start+0x230`, `start+0x460`) across the `0x690`-byte array. Paired loop/call addresses are in lifecycle audit section 33.

`GetFreeArmy()` scans records 0..29 and returns the first whose +0x00 is -1; it returns -1 when none is free. The slot is therefore considered allocated by its owner word, not by whether every other field is clean.

`GetArmy(state)` counts records whose +0x00 equals the requested state and whose +0x1C movement progress is nonnegative. It does not merely count all records with a matching owner.

Important: `ArmyInit(index)` is a partial reset, not the full constructor. It sets row +0x00=-1, +0x04=-1 and +0x08=0 (ARMv7 stores `0xF9E0/0xFA04/0xFA14`; ARMv6 `0x103B8/0x103D8/0x103EC`). It separately compares `Game +0xA800` with the row index and conditionally sets `+0xA800=-1` (`0xF9F4` ARMv7 / `0x103C8` ARMv6). This scalar is **not** `Game +0xABB8`. `ArmyInit` does not read or write `+0xABB8` or `+0xA698`, and leaves all remaining ARMY_DATA words `+0x0C..+0x34` untouched. It also does not clear reservation masks. Exact paired instruction order and negative references are recorded in `GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 34. A newly allocated slot must therefore have relevant route fields populated by the creation/send path; stale trailing values after ArmyInit are not evidence of an active army.

See [GAME_SALLY_MODE_LIFECYCLE_AUDIT.md](GAME_SALLY_MODE_LIFECYCLE_AUDIT.md) for the full cleanup/transfer matrix, the ARMv6/ARMv7 direct-store census, suspend behavior and the important distinction between UIKit touch cancellation and explicit `cancelArmy()` rollback.

## Game +0xABB8 — transient Sally-army index

`Game +0xABB8` is a raw index into the 30-record ARMY_DATA array during the manual selected-base/Sally flow. Do not treat it as a permanent “currently alive army” pointer.

### Initialization and manual activation

- `Scene::Game::Game()` C2 initializes both `Game +0xABB8` and the adjacent Teleporter handoff index `Game +0xABBC` to -1. C2 entries: ARMv7 `0x32400`, ARMv6 `0x334D0`; C1 thunks: ARMv7 `0x33BC4`, ARMv6 `0x34CB0`. Stores: ARMv7 ABB8 `0x338FC`, ABBC `0x33904`; ARMv6 ABB8 `0x349E8`, ABBC `0x349F0` (literal pool `0x34368=0xABB8`). The Game constructor body has no direct A698 initialization; the first explicit zero reset is in `GameSceneInit()` (lifecycle audit section 31).
- `singleTapEnd(CGPoint const&)` calls `GetFreeArmy()`, stores its result in `+0xABB8`, then tests it against -1. When it is -1, this path exits before initializing an army row or enabling Sally mode.
- For a valid result 0..29, the selected row is initialized for the manual send (owner +0x00 = active state, source snapshot +0x04 = -1, troop amount +0x08 = 0), and the send setup continues. Only after that setup does the function set byte `Game +0xA698 = 1` and save the selected base index to `Game +0xA620`. ARMv7 stores +0xABB8 at 0x302D8 and tests it at 0x302D0–0x302DC; the row setup is at 0x30308–0x30354; the Sally flag and selected base are written at 0x30420 and 0x30430. ARMv6 has the corresponding sequence in `singleTapEnd` at 0x31298–0x31430, including the flag set at 0x313E8 and selected-base write at 0x313F4.

### The Sally predicate is a transient mode check

`IsSallyBase(baseIndex)` is not a permanent base-type test. It returns true only when all of the following hold:
1. byte `Game +0xA698` is nonzero;
2. `BASE_DATA[baseIndex] +0x04` (owner state) is not -1;
3. the first STATE_DATA word (`teamIndex`) for the active state at `Game +0xA7E8` equals the `teamIndex` for that base's owner;
4. `Game +0xA620` equals the supplied `baseIndex`.

Entry points: ARMv7 0x11534; ARMv6 0x11F1C. Thus a different base, a neutral base, an enemy-team base, or a call after the Sally byte is cleared does not satisfy this predicate.

An ARMv7 direct-reference census of byte `+0xA698` found one nonzero store: the successful manual-send setup in `singleTapEnd`. The other direct stores found in the retained code clear the byte; the ARMv6 manual-send path has the same nonzero activation. In particular, the -1 allocation branch does not set the flag. This is the normal-flow reason that code inside an `IsSallyBase()`-guarded block can use +0xABB8 without repeating the -1 test.

### Deactivation, transfer, and stale inactive values

- `troop(direction)` commits the manual army through `SetArmyMove(+0xABB8,...)` and clears `+0xA698`; the raw +0xABB8 index is not necessarily cleared at that point. With the mode byte zero, a leftover value is stale/inactive and is not sufficient to make `IsSallyBase()` true.
- When the Teleporter target selection succeeds, `singleTapEndSelectItemBase()` copies `+0xABB8` to `+0xABBC`, writes -1 to `+0xABB8`, and clears `+0xA698`. `teleportArmyArrival()` later consumes +0xABBC, calls `ArmyInit(+0xABBC)`, and resets +0xABBC to -1.
- Other Sally/army cleanup paths (including cancel, Bomb, Bombard, Betray, ownership changes, battle settlement, and the script soldier setter) call `ArmyInit(+0xABB8)` and clear the Sally byte on their observed zero/cleanup paths.
- `ArmyInit()` itself does not clear +0xABB8. It only clears the separate +0xA800 scalar when that scalar equals the freed row. Therefore +0xABB8 may retain an old in-range number after the corresponding ARMY_DATA row has been reset; callers must use the Sally-mode gate or the surrounding state, not the integer alone.

### Suspend boundary

In `suspendSave()`, when +0xA698 is nonzero, the code uses +0xABB8 to normalize the **temporary saved copy** of the selected ARMY_DATA row (saved +0x00 and +0x04 become -1), and it adjusts the selected base's saved soldier/dispatch/pending fields. The scalar +0xABB8 itself is not written into the observed suspend payload. No direct +0xABB8 scalar restore was found in `suspendLoad()`. This does not establish that an in-progress Sally/manual army can resume as the same active mode after a suspend; only the copied array normalization is proven.

## Creating and sending an army

### Manual player path

The player input path `Scene::Game::singleTapEnd(CGPoint const&)` obtains a free army slot and initializes the active owner, the source-base index, and the empty auxiliary source-owner snapshot (-1). The gauge path fills +0x08 with the selected troop amount and partitions the source BASE_DATA soldier count between the remaining garrison and the army.

The normal `troop(direction)` action only proceeds when:
- the active base has a positive pending send amount in its BASE_DATA +0xA0 slot;
- `IsTroops()` accepts the selected direction and its reservation/passability conditions.

It then calls `SetArmyMove(armyIndex,direction,true)`.

### Computer-player path

`Scene::Game::ComputerSendArmy(stateIndex)` chooses a free record and a candidate source/direction/target. It writes:
- +0x00 = acting faction/state;
- +0x04 = the selected `importantBase` BASE_DATA index returned by `GetImportantBase(state)`;
- +0x08 = selected troop quantity;
- +0x0C = source BASE_DATA index;
then calls `SetArmyMove(...,true)`.

This explains why +0x04 is a saved source-base affiliation value, while +0x00 is the moving army's own faction.

### SetArmyMove — initialize one route segment

`Scene::Game::SetArmyMove(int armyIndex,int direction,bool reserve)` performs the common segment setup:

1. Resolves the army record from the 30-entry array and reads its source base from +0x0C.
2. Validates the numeric direction 0..3 and reads the corresponding neighbor link at `BASE_DATA +0x34 + 4*direction`. An absent link is rejected.
3. Stores the chosen direction at army +0x10 and the linked target BASE_DATA index at +0x14.
4. Calls `GetChain(source,target)` and stores its numeric connection slot at +0x18.
5. Resets +0x28=-1, +0x2C=-1, and +0x30=0.
6. Calls `SetArmySpeed(armyIndex,true)`, which resets progress +0x1C=0 and calculates +0x20/+0x24 from route geometry and the current speed parameter.
7. Calls `SetArmyAnim()`, initially passing the owner state into the +0x34 selector.
8. When `reserve == true`, sets bit `1 << ownerStateIndex` in the source base's directional mask at `BASE_DATA +0x54 + 4*direction` and calls `EventCheck(source,2,direction,0)`.
9. Subtracts this army's +0x08 amount from the source base's dispatch pool at `BASE_DATA +0x8C + 4*owner` and clears the pending send amount at `BASE_DATA +0xA0 + 4*owner`.

The reservation flag controls the route-mask/EventCheck branch. The method is also used in contexts where that branch is not requested; do not assume every call writes a reservation bit.

## Path geometry and progress

`GetArmyPath(ARMY_DATA const&)` returns the endpoints of the currently active part of the trajectory. The path has three pieces:

1. Source-base center to the exit edge of the source base.
2. Middle route segment from the source exit to the target entry, selected with +0x18 chain geometry.
3. Target-base entry edge to target-base center.

The progress thresholds are stored in the army record:
- `+0x1C`: current progress;
- `+0x24`: length/span of the first and last path portions;
- `+0x20`: end-of-route threshold.

GetArmyPath switches segments using the comparisons against +0x24 and +0x20−+0x24. `GetArmyPoint()` interpolates the actual point along the selected endpoints using +0x1C. These are native progress units, not proven seconds or literal turns.

`SetArmySpeed(index,true)` starts a route: it sets +0x1C to zero and derives +0x20/+0x24 from route geometry and the owner's speed parameter. If the owner has a positive Speed-up effect at STATE_DATA +0x3C[0], the speed parameter is increased by 200 before the timing is computed.

`SetArmySpeed(index,false)` recalculates the timing for a changed speed while preserving proportional progress: the old +0x1C is scaled against the new and old +0x20 thresholds, then +0x24 is recalculated. Therefore a speed update does not simply restart the army at the source.

## Update and arrival lifecycle

`BattleFunc()` iterates the 30 records during the `updateCharacter()` gameplay update. It skips records with +0x00=-1 or negative +0x1C. For active movement it:
- compares progress with +0x24 and +0x20 boundaries;
- updates +0x34 when the route changes segment, using path orientation/geometry (including the +0x18 chain slot);
- advances +0x1C;
- calls `ArmyArrival(index)` when +0x1C exceeds +0x20.

Thus the movement advances in gameplay-update calls; this trace does not convert it to wall-clock time.

`ArmyArrival(index)` resolves the current target from +0x14 and first releases the source-base direction reservation bit for this army's owner. It then distinguishes three broad outcomes:

- **Continue/relay:** if the army can proceed through a suitable outgoing link from the target base, it changes +0x0C to the just-reached +0x14 target and calls SetArmyMove again for the next direction. That creates a new route segment and reservation.
- **Merge/stop:** when no further relay is selected, the army's troop count at +0x08 is merged into the appropriate target-base soldier slot and dispatch pool, then ArmyInit frees the record.
- **Enter battle:** if the target base already has a different active attacker at BASE_DATA +0x1C and the incoming army is hostile/non-union, ArmyArrival calls SetBattle rather than merging the army as an ordinary arrival. SetBattle copies the army owner and troop count into the target's battle state. Full battle-round arithmetic, casualty distribution, animation gating, and ordinary capture/reward order are documented in [BATTLE_RESOLUTION_NOTES.md](BATTLE_RESOLUTION_NOTES.md).

The saved +0x04 source-owner affiliation is consulted with +0x00 and the destination base owner during relay/alliance decisions. It must not be discarded as padding until the related arrival logic is ported and tested.

## Persistence

The outer suspend vector stores the complete fourteen-word ARMY_DATA record for each of the 30 rows, in the same `+0x00..+0x34` field order. The 30 × `0x38` staging copy is followed by a row loop which appends every word; the restore loop copies all fourteen words back to the corresponding live row.

- `30 × 0x38 = 0x690` bytes;
- source array: `Game +0x9D50` through `Game +0xA3E0`;
- outer vector elements: 3707–4126 (NSData bytes `+0x39EC..+0x407B`);
- `suspendSave(bool)`: ARMv7 `0x2BBAC`, ARMv6 `0x2CAEC`;
- staging copy: ARMv7 `0x2BC68–0x2BC8C`, ARMv6 `0x2CBA8–0x2CBCC`;
- `suspendLoad()`: ARMv7 `0x389E8`, ARMv6 `0x39BB8`; restore loop V7 `0x39120–0x3918C`, V6 `0x3A2F0–0x3A35C`.

One exception is applied to the **temporary save snapshot** when `Game +0xA698 != 0`: the row at `Game +0xABB8` is rewritten in the staged copy so `ARMY_DATA +0x00` and `+0x04` are both -1. The live ARMY_DATA row is not modified by these two stores. The subsequent fourteen-word payload loop saves the normalized values; `suspendLoad()` restores them without further normalization. The provisional index `Game +0xABB8` itself is not serialized as a scalar.

The ordinary 72-byte StorySlot save projection does not serialize the ARMY_DATA array. See `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 7, for complete outer-vector indexes and paired instruction addresses.
## ARMv6 / ARMv7 entry points

| Method | ARMv6 | ARMv7 |
|---|---:|---:|
| `ARMY_DATA::ARMY_DATA()` | 0x6CBAC | 0x6B3F4 |
| `ArmyInit(int)` | 0x10390 | 0xF9B8 |
| `GetArmy(int)` | 0x1049C | 0xFAC4 |
| `GetFreeArmy()` | 0x10610 | 0xFC38 |
| `GetArmyPath(ARMY_DATA const&)` | 0x11838 | 0x10E54 |
| `GetArmyPoint(ARMY_DATA const&)` | 0x11A08 | 0x11024 |
| `SetArmyAnim(int,int,int)` | 0x1423C | 0x137E4 |
| `cancelArmy()` | 0x19114 | 0x1850C |
| `SetArmySpeed(int,bool)` | 0x2275C | 0x21964 |
| `SetArmyMove(int,int,bool)` | 0x23AF8 | 0x22CF4 |
| `ComputerSendArmy(int)` | 0x242E8 | 0x234CC |
| `BattleFunc()` | 0x2FE9C | 0x2EEE0 |
| `ArmyArrival(int)` | 0x2D8AC | 0x2C934 |
| `ArmyCarry(int,int,int,int,int,int)` | 0x2DB08 | 0x2CB90 |
| `singleTapEnd(CGPoint const&)` | 0x30DF8 | 0x2FE30 |
| `updateCharacter()` | 0x30504 | 0x2F544 |

The field arithmetic, segment boundaries, arrival handoff, and reservation ownership agree in both executable slices. ComputerInroad is now additionally traced in [COMPUTER_AI_NOTES.md](COMPUTER_AI_NOTES.md); note its confirmed double debit of the source dispatch pool before/inside SetArmyMove. The meanings of raw +0x2C and +0x30 remain unresolved.

## Modeling cautions

- Keep inactive ARMY_DATA records as raw 14-word records. ArmyInit does not clear every word.
- Allocation/free status is keyed by +0x00; active movement additionally requires +0x1C >= 0.
- +0x04 is the AI-selected important-base index; the manual player path leaves it at -1.
- +0x18 is a numeric connection slot, not the next base.
- +0x1C/+0x20/+0x24 are progress and segment thresholds, not time units in seconds/turns.
- +0x34 is an animation/orientation selector which can change during movement; do not permanently assign it the faction or direction.
- Keep +0x2C and +0x30 raw until further readers/writers prove semantics.
- Do not infer the full combat-damage formula from SetBattle/ArmyArrival; that is the next separate combat-analysis task.


## SetArmySpeed(int,bool) — ARMv7 geometry inputs (first confirmed checkpoint)

The supplied source archive was re-hashed before inspection (SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`). The ARMv7 symbol `Scene::Game::SetArmySpeed(int,bool)` begins at VA/file-disassembly address `0x21964`.

At entry, the routine resolves the army row from the native 30-row ARMY_DATA table. It reads:
- `ARMY_DATA +0x0C` and calls `GetBasePoint(index,false)` for the first endpoint;
- `ARMY_DATA +0x14` and calls `GetBasePoint(index,false)` for the second endpoint;
- `ARMY_DATA +0x10` as a direction/table selector;
- `ARMY_DATA +0x18` as another route/chain selector used in the geometry path.

The endpoint coordinates enter VFP single-precision add/subtract/square operations, followed by float-to-integer conversion, double-precision square root, and conversion back to a signed integer distance. The routine then calls `GetUpParam(armyOwner,2)`; if the owner's `STATE_DATA +0x3C[0]` value is positive, it adds 200 to that speed parameter.

**Open:** this checkpoint does not yet claim the exact route-distance expression, the integer scaling/clamp formula, or the rounding semantics of the progress update. Those require the full ARMv6 comparison and a careful read of the branch-specific integer instructions. The ARMv7 instruction window is at `0x21964–0x21BB0`; the archive itself is not copied into the repository.


## SetArmySpeed(int,bool) — ARMv6/ARMv7 integer-update parity

Both supplied executable slices have the same integer-update sequence:
- ARMv6 symbol: `0x2275C` through `0x229A4`.
- ARMv7 symbol: `0x21964` through `0x21BB0`.

Let `D` be the signed integer distance produced by the geometry block, and let `V = GetUpParam(armyOwner,2) + (STATE_DATA[armyOwner].+0x3C[0] > 0 ? 200 : 0)`.

The code computes the new movement limit `L` as follows:
1. `R = trunc_s32((31200 + 400*D) / 192)`. The compiler implements division by 192 using signed `SMULL` with magic constant `0x2AAAAAAB`, followed by arithmetic shift/sign correction.
2. `Q = trunc_s32((100*R) / V)`, via the signed `__divsi3` helper.
3. `L = max(3,Q)`; the compare against 2 selects the quotient only when it is strictly greater than 2, otherwise the literal 3 is stored to ARMY_DATA `+0x20`.

For the boolean argument:
- `true`: write ARMY_DATA `+0x1C = 0`, then write `+0x20 = L`.
- `false`: read old `+0x20`, compute the low 32 bits of `oldProgress * L` with ARM `MUL`, divide that signed 32-bit result by the old `+0x20` using `__divsi3`, store the quotient to `+0x1C`, and write `+0x20 = L`.

Both branches then compute:
`new +0x24 = max(1, trunc_s32((39*L)/(D+78)))`.
The numerator is built with 32-bit shifts/add/subtract; the denominator is `D+78`; signed `__divsi3` truncates toward zero. The compare against zero selects the quotient only when positive, otherwise the literal 1.

Important safety boundary: the native function has no visible pre-division guard for `V == 0`, old `+0x20 == 0` on the false branch, or `D+78 == 0`. The portable implementation must not invoke undefined division; it should surface an explicit invalid-input status for those cases rather than silently substitute a value. ARM `MUL` keeps only the low 32 bits before the signed division, so a wider mathematical product would not be equivalent.

This establishes the integer update after `D` is available. The route geometry that produces `D`, the exact GetBasePoint coordinate source/table mapping, and safe handling of native zero divisors remain the next blockers before wiring a production helper.


## SetArmySpeed geometry and integer updates — implemented, ARMv6/ARMv7 parity

The ARMv6 symbol is `0x2275C–0x229A4`; ARMv7 is `0x21964–0x21BB0`. Both versions agree on the calculation below.

### Geometry input D

`MapData::indexToMatrix(i)` yields `matrixX=i%10`, `matrixY=i/10`. The loader sets BASE_DATA +0x84 to `160*matrixX+240` and +0x88 to `144*matrixY+160`. `GetBasePoint(i,false)` returns those coordinates plus common Game +0x08/+0x0C offsets; the common terms cancel between endpoints.

The signed (x,y) selector table at row +8/+12 is shared by ARMv6 and ARMv7:
- 0: (32,-9)
- 1: (32,72)
- 2: (-9,32)
- 3: (72,32)

ARMY_DATA +0x10 selects the source vector and +0x18 selects the target vector. Thus `D=floor(sqrt((sourceX-targetX)^2+(sourceY-targetY)^2))`. The maximum squared distance over all 100 matrix cells and selector offsets is 4,209,570, below 2^24, so the native VFP single-precision square sum is exact; converting it to integer and then taking double-precision square root/truncation is equivalent to integer floor square root.

### Speed and progress formula

`GetUpParam(owner,2)=100+100*(number of occupied raw-type-2 bases owned by owner)`. The native function then adds 200 when that owner's STATE_DATA +0x3C[0] is positive. Let the result be `V`:
- `R=trunc_s32((31200+400*D)/192)`;
- `L=max(3,trunc_s32((100*R)/V))`, stored at ARMY_DATA +0x20;
- bool true writes +0x1C=0;
- bool false writes +0x1C=`trunc_s32(low32(oldProgress*L)/old+0x20)`;
- both branches write +0x24=`max(1,trunc_s32((39*L)/(D+78)))`.

ARM MUL keeps only the low 32 product bits; signed `__divsi3` truncates toward zero. Geometry ensures D+78 is positive. Native does not guard V==0 or old +0x20==0 for false; the portable implementation reports errors instead of invoking undefined division.

Implementation: `core/game/army_movement_speed.hpp`; the runtime wrapper `MapRouteRuntime::updateArmySpeed` calculates GetUpParam(owner,2) from current BaseRuntimeState and takes the STATE_DATA +0x3C[0] timer explicitly. The raw-type-2 SetBaseUser loop is applied by `applySetBaseUserArmySpeedRefreshes` after the owner/Sally/SetNewHead/Field-HQ stages, with each state's timer supplied explicitly.


## SetArmySpeed(false) on Speed-up expiry — portable runtime connection

`MapRouteRuntime::refreshArmiesAfterSpeedUpExpires(stateIndex)` now implements the documented TurnEndFunc scan for the faction whose STATE_DATA +0x3C[0] counter has just changed from positive to zero. It scans native ARMY_DATA rows 0..29 in row order, requires owner +0x00 == stateIndex and nonnegative progress +0x1C, then invokes `updateArmySpeed(slot, 0, false)` for each candidate. The existing update path derives `GetUpParam(owner,2)` from current BaseRuntimeState and removes the +200 Speed-up contribution while preserving proportional progress.

The method is caller-triggered by the matching GameTurnEffectTimerPass.speedUpExpired[stateIndex] result; it does not own the timer. It reports candidate/applied counts and the failed row. As native SetArmySpeed is a sequence of individual calls, successful earlier rows remain updated if a later record fails validation. Four strict tests cover candidate filters, scan limit, invalid/no-candidate cases and partial sequence behavior. CI #1520 passed: 315 native groups, 52 Python tests and SDL3 CTest 3/3 for code/test SHA `f21708400bd0c27c4c62b5e2d227fa469f2ba3d4`.


## Direct ArmyInit callsite census

The exhaustive ARMv6/ARMv7 scan contains 24 direct BL sites per slice. The full paired addresses and lifecycle classification are in GAME_SALLY_MODE_LIFECYCLE_AUDIT.md, section 35. The callsite groups are: updateGameEnd (12 instruction sites, collectively indices 0..29), ArmyVanish, updateBombItem, cancelArmy, BombardFunc, SetBattle, BetrayFunc, teleportArmyArrival, ArmyArrival, DamageCalculate (two branch alternatives), Script::setBaseSoldierScript, and Script::expressionScript.

Important index distinction:
- Sally provisional-row resets use Game +0xABB8 only on the documented zero/rollback/battle branches.
- Teleporter arrival uses Game +0xABBC.
- Script expressionScript releases the separate Game +0xA800 row.
- ArmyArrival and ArmyVanish consume ordinary row indexes passed/scanned from movement state.
- updateGameEnd bulk-resets all thirty rows but has no direct Game +0xA698 or +0xABB8 access.

ArmyInit itself remains the three-word partial reset described above. The census does not upgrade it into a full fourteen-word constructor or imply that it clears Sally's byte/index.


## Sally provisional row progress sentinel and moving-army filters

The normal Sally activation path `singleTapEnd()` selects a free army slot and explicitly stores its active-state owner, source snapshot -1, pending amount 0, source base, and **progress +0x1C = -1**. ARMv7 progress store `0x303A4`; ARMv6 `0x3136C`. This rewrite is essential because the partial `ArmyInit()` routine does not clear every trailing field, including +0x1C.

The normal `BattleFunc()` army loop first skips owner -1, then skips every record with progress +0x1C < 0 (V7 `0x2EF64–0x2EF78`, V6 `0x2FF20–0x2FF34`). Thus an active Sally provisional row does not enter ordinary moving-army, arrival or battle processing. The same invariant is used by the five TurnEndFunc speed-expiry scan cases before they call SetArmySpeed; see GAME_SALLY_MODE_LIFECYCLE_AUDIT.md section 47.

Keep +0x1C=-1 distinct from ArmyInit's free-slot marker at +0x00=-1: Sally owns/reserves the row but deliberately keeps it outside the moving-route domain until `troop()` commits it through SetArmyMove.
