# Base ownership transition: SetBaseUser side effects

This note follows the shared owner-change routine in both original executable slices. It records side effects which are easy to lose when porting only the obvious `BASE_DATA +0x04` owner write.

## 1. Entry and coordinate adapter

There are two overloads:

| Method | ARMv7 | ARMv6 | Role |
|---|---:|---:|---|
| `SetBaseUser(int,int,int)` | `0x2CE2C` | `0x2DDA4` | Core routine taking matrix coordinates x, y and new owner selector |
| `SetBaseUser(int,int)` | `0x2D890` | `0x2E824` | Adapter taking flat BASE_DATA index and new owner selector |

The two-argument adapter computes signed `y = index / 10` and `x = index - y*10`, then tail-calls the three-argument routine. The core reconstructs the flat index as `y*10 + x`. It asserts x/y are in 0..9 and the owner selector is in the signed range -1..4. It reads:
- `BASE_DATA +0x00`: raw base-type index;
- `BASE_DATA +0x04`: previous owner selector.

An unused base record whose type at +0x00 is -1 returns immediately without running the transfer path.

The owner counter array and all `STATE_DATA` lookups have four entries. Normal non-script call paths provide a real 0..3 state index: capture passes the stored attacker from `BASE_DATA +0x1C`, head-base selection passes `Game +0xA7E8`, and the AI path passes its selected state. Script opcode 11 forwards signed command byte +3 unchanged. The routine's entry assertion allows -1..4, but the subsequent count update indexes the four-element `STATE_DATA` array directly with that value and contains no local neutral/sentinel handling. Therefore -1 and 4 must not be treated as safe owner selectors based on the assertion; the actual opcode-11 values in supplied scenario data still require a complete data audit.

## 2. Difference-only event and popup

When previous owner and requested owner differ, the core:
1. calls `EventCheck(4,5,newOwner,0)`;
2. for raw base types 1 through 6, calls `PopupSetIn(baseIndex,baseType,newOwner)`.

If the requested owner is unchanged, it skips this event/popup step but continues through the remaining state normalization and derived-data refresh. Thus the absence of an ownership change does not mean this function is a no-op.

## 3. Cannon target cleanup (raw base type 4)

The transition prevents Cannons from retaining a target that has become friendly.

- If the requested owner is a real faction, it scans all 100 BASE_DATA records. For each raw type-4 Cannon whose pending target at `+0x28` equals the changed base index, it compares the new owner's teamIndex with the Cannon base owner's teamIndex. When they match, it clears the Cannon's `+0x28` target to -1.
- If the changed base itself is raw type 4 and its own `+0x28` target is present, the routine also checks the changed base's new owner's teamIndex against the current target base owner's teamIndex. If the target has a non-neutral owner and is now on the same team, the changed Cannon's target is cleared to -1.

This is a target-validity cleanup, not a troop movement or damage operation. It complements the normal bombard lifecycle in `MAP_RECORD_NOTES.md` (type-4 base, +0x24 turn-end gate, +0x28 selected target).

ARMv7 scan/clear blocks: `0x2CF78–0x2D00C` and `0x2D688–0x2D860` (unrolled four-record traversal). ARMv6: `0x2DEF0–0x2DF84` and `0x2E600–0x2E7D8`.

## 4. Base-type transition state

Before writing the new owner, the routine performs the following per-base cleanup:

- If the changed base's raw type is 5 (Fort), set its per-base `BASE_DATA +0x24` turn counter to zero. This restarts the Fort's five-logical-turn conversion interval for the new ownership. The same +0x24 field is type-specific and is also used by other turn-end logic; it is not one universal timer.
- Clear `BASE_DATA +0x30` to zero unconditionally on this nonempty-record path. Any previous Shield on the base is therefore removed when ownership is re-applied/transferred.

Then it updates faction base-type counters:
1. increment `STATE_DATA[newOwner] +0x64[baseType]`;
2. store `newOwner` to `BASE_DATA +0x04`;
3. if previous owner is not -1, decrement `STATE_DATA[previousOwner] +0x64[baseType]`.

The eight integers at STATE_DATA +0x64..+0x83 are the owned-base counts for raw base types 0..7. Map loading rebuilds them from BASE_DATA, and `GetBaseNum(state)` returns their sum. Updating the new count before the old count keeps the cached counts aligned with the transfer. When old and new owner are the same, the increment and decrement net to zero.

The field is not updated by rewriting the five soldier slots: `SetBaseUser` does not directly write `BASE_DATA +0x08..+0x18`. Callers such as opcode 11 (setBaseUserScript) transfer the soldier amount through `AddSoldier()` before calling this routine, then clear the non-selected soldier slots themselves. See `MAP_EVENT_NOTES.md`.

## 5. Sally handoff, old head base and Field HQ

After writing the new owner, the routine checks whether the old owner exists and whether `IsSallyBase(changedBaseIndex)` is true. If so, it:
- writes the changed base index into the provisional Sally army's `ARMY_DATA +0x14` target field;
- calls `SetBattle(changedBase, Game +0xABB8)`;
- clears the Sally mode byte `Game +0xA698`.

This is a synchronous handoff into battle state: `SetBaseUser` passes the provisional index to `SetBattle`, whose callee applies the BASE_DATA/presentation handoff and calls `ArmyInit(index)` before returning; the caller then clears `Game +0xA698`. The scalar `Game +0xABB8` itself can remain stale. Exact paired caller xrefs are in `GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 27; callee behavior is detailed in section 8.

For a valid previous owner:
- if that state's main head-base index at `STATE_DATA +0x04` equals the changed base, call `SetNewHead(previousOwner,changedBaseIndex)`;
- if its Field HQ target at `STATE_DATA +0x10` equals the changed base, set +0x10 to -1 and set Field HQ duration `STATE_DATA +0x3C[8]` to zero.

Therefore a transferred base cannot remain the previous owner's primary HQ or secondary Field HQ target. The target and duration are cleared together.

## 6. Recalculate moving-army timing for raw type 2

If the changed base's raw type index is 2, the routine scans the 30 ARMY_DATA records. For each occupied, actively moving army (`+0x00 != -1` and progress `+0x1C >= 0`), if its owner equals either the requested new owner or the previous owner, it calls:

`SetArmySpeed(armyIndex,false)`

This recalculates movement timing for both sides' armies without restarting their routes; `SetArmySpeed(false)` preserves proportional progress. The condition is keyed to raw base type 2. Keep that raw index distinct from a player-facing name until the map-type naming crosswalk is independently confirmed.

## 7. Final ownership-count music refresh

When the previous owner differs from the requested owner and `Game +0xA7E4 != 2`, the routine performs an additional count-based music selection before refreshing sorted base data.

It sums `GetBaseNum(state)` for entered state slots whose `IsUnion(activeState,state)` check is false. The active state itself also passes this non-union check because `IsUnion` rejects identical indices; therefore this aggregate is not simply “enemy bases only.” It separately reads the active state's own base count and `GetBaseTotal()`.

The resulting count thresholds select `playBgm(3)`, `playBgm(4)`, or `playBgm(5)`. This is a music/state-feedback branch, not a proven declaration of victory or defeat; the actual victory/defeat decisions are handled elsewhere.

Finally, `updateSortedBaseData()` is called to refresh sorted base data after this ownership transition.

## 8. ARMv6 / ARMv7 anchors

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Core owner transition entry | `0x2CE2C` | `0x2DDA4` |
| Flat-index adapter entry | `0x2D890` | `0x2E824` |
| Difference-only `EventCheck(4,5,newOwner,0)` | `0x2CF38` | `0x2DEB0` |
| Difference-only `PopupSetIn` call | `0x2CF58` | `0x2DED0` |
| Type-5 `+0x24=0` | `0x2D0C4–0x2D0D4` | `0x2E03C–0x2E04C` |
| Shield `+0x30=0` | `0x2D0E8` | `0x2E060` |
| New owner type-count increment | `0x2D0EC–0x2D110` | `0x2E064–0x2E088` |
| Write BASE_DATA owner +0x04 | `0x2D118–0x2D120` | `0x2E08C–0x2E098` |
| Sally → SetBattle handoff | `0x2D130–0x2D180` | `0x2E0A8–0x2E0F8` |
| Previous owner type-count decrement | `0x2D184–0x2D1A4` | `0x2E0FC–0x2E118` |
| Previous head-base check / SetNewHead | `0x2D1B4–0x2D1CC` | `0x2E12C–0x2E144` |
| Previous Field HQ target/timer clear | `0x2D1D4–0x2D228` | `0x2E14C–0x2E1A0` |
| Raw type-2 moving-army speed refresh | `0x2D22C–0x2D2BC` | `0x2E1A4–0x2E234` |
| Count-based BGM branch | `0x2D2C0–0x2D444` | `0x2E238–0x2E3BC` |
| Sorted-base refresh | `0x2D458` | `0x2E3D0` |

The core operation order and field offsets match between the ARMv6 and ARMv7 slices.


## Portable projection — previous-owner Field HQ cleanup

The documented SetBaseUser condition for the previous owner's Field HQ is exposed as `MapRouteRuntime::clearPreviousOwnerFieldHqIfTargeted`. The caller supplies the previous owner's raw STATE_DATA +0x10 target and +0x3C[8] duration references. When the target matches the changed base, only those values are written (-1 and 0 respectively); no other STATE_DATA slots are touched. This is separate from the SetNewHead path.


## Portable projection — previous-owner main head-base request

The documented callsite invokes `SetNewHead(previousOwner,changedBase)` only when the previous owner's STATE_DATA +0x04 main-head base index equals the changed base. `MapRouteRuntime::validatePreviousOwnerSetNewHeadCallsite` returns the exact guard status for that condition. The full replacement-selection algorithm and its STATE_DATA/Field-HQ/EventCheck output are implemented by `selectPreviousOwnerSetNewHead`; the two-phase SetBaseUser result carries that single complete selection result.


## Portable projection — raw-type-2 SetArmySpeed refresh candidates

The SetBaseUser raw-type-2 scan is represented by `MapRouteRuntime::collectSetBaseUserArmySpeedRefreshRequests`. It examines at most 30 native ARMY_DATA rows and returns slots with owner +0x00 other than -1, signed progress +0x1C >= 0, and owner equal to the requested new or previous owner. Each request explicitly carries `resetRoute=false`, mapping to `SetArmySpeed(index,false)`. Candidate collection does not invoke SetArmySpeed, mutate +0x1C, or alter route/reservation fields.


## Portable Cannon cleanup status — 2026-12-10

Both raw-type-4 +0x28 target-cleanup passes are now exposed by `MapRouteRuntime::applySetBaseUserCannonTargetCleanup`. The caller supplies the four STATE_DATA +0x00 teamIndex values. The helper clears existing Cannon rows that target the changed base when their owner becomes friendly, then clears the changed Cannon's own target if its real target owner is now friendly. Target words remain optional until sourced from runtime data. Relevant state/team/target inputs are preflighted before mutation, so malformed portable data cannot leave only part of the scan applied. This helper belongs before the common owner write, after the external EventCheck/PopupSetIn stage.


## Portable BGM selection projection — 2026-12-10

After the raw-type-2 SetArmySpeed loop, native SetBaseUser selects BGM only when old owner differs from new owner and Game +0xA7E4 is not 2. `requestSetBaseUserBgm` accepts the active state (+0xA7E8), entered-state mask (+0xA7EC) and STATE_DATA +0x00 team-index array explicitly.

GetBaseNum(state) is the wrapping sum of eight per-type counters; GetBaseTotal counts occupied BASE_DATA type words including neutral bases. The entered non-union group sums GetBaseNum for each entered mask bit where IsUnion(active,state) is false. Selection: active count > floor(2*total/3) => BGM 4; else group <= floor(total/2) => BGM 3; else group > 3*active => BGM 5; else BGM 3. The helper returns a track request and does not play audio.


## Final sorted-base refresh — ARMv6/ARMv7 first confirmed pass

**Confirmed — function and call order.** The final SetBaseUser call to `updateSortedBaseData()` is a tail branch at ARMv7 `0x2D458` and ARMv6 `0x2E3D0`. The function bodies begin at ARMv7 `0x118CC` and ARMv6 `0x122F0`. Both versions have the same data-flow structure.

**Confirmed — temporary record construction.** The function walks all 100 BASE_DATA rows in flat-index order. For each row it reads only the signed owner word at BASE_DATA `+0x04` and builds an 8-byte stack record:
- record `+0x00`: copied owner value;
- record `+0x04`: original flat base index 0..99.

The loop does not read BASE_DATA type `+0x00` and does not filter vacant/unoccupied records before adding them to the temporary array. The complete temporary array is 100 × 8 = 800 bytes.

**Confirmed — sort key.** The temporary records are sorted with the native `std::sort<BackupBaseData*>` call over `[sp, sp+0x320)` (100 records). ARMv6 and ARMv7 sorting helper code compares only the first 32-bit word of each record, using signed less-than/greater-than branches. Therefore the only proven key is signed `ownerStateIndex` ascending. No secondary comparison of the stored base index appears in the comparator path.

**Confirmed — output write.** After sorting, the function copies each record's `+0x04` original base index into the 100-word Game array at `Game +0xA408` (ARM object-relative offset; 0xA408 through 0xA597). This is an ordered list of flat BASE_DATA indices grouped by ascending owner value.

**Open — tie order and consumers.** `std::sort` is not stable and the comparator treats equal owner values as equivalent. Do not promise ascending base index within an owner group or stable input order. Next inspect the exact in-binary sort partition/insertion behavior for equal keys and all readers of Game +0xA408. Implement a portable projection only if the resulting tie order is required and can be reproduced; otherwise expose the owner-grouped index sequence with tie ordering explicitly unspecified, or keep the native helper caller-owned if exact parity requires the original implementation.


## updateSortedBaseData — exact native tie-order algorithm and consumers

### Paired symbols

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `updateSortedBaseData()` | `0x118CC` | `0x122F0` |
| `std::sort<BackupBaseData*>` | `0x41DC8` | `0x430FC` |
| introsort loop | `0x417F8` | `0x42B2C` |
| median-of-three | `0x3F3D8` | `0x4070C` |
| unguarded partition | `0x40B8C` | `0x41EC0` |
| insertion sort | `0x41AD0` | `0x42E04` |
| final insertion sort | `0x41D8C` | `0x430C0` |
| unguarded linear insert | `0x3F93C` | `0x40C70` |
| partial-sort fallback | `0x417D4` | `0x42B08` |
| fallback make-heap | `0x41320` | `0x42654` |
| fallback sort-heap | `0x41198` | `0x424CC` |

### Comparator and initial sequence

The input remains 100 records of exactly 8 bytes, initialized in base-index order as `{signed ownerStateIndex, baseIndex}`. The comparator examines only the signed first 32-bit word. The second word is payload and moves with the record; it is not a secondary sort key.

The ARMv6 and ARMv7 helper bodies use the same branch structure. The tie permutation is therefore reproducible from the specific native algorithm; it is not the unspecified output of an arbitrary host `std::sort`.

### Exact algorithm shape

1. `std::sort` computes depth limit `2 * floor(log2(100)) = 12`.
2. While a partition contains more than 16 records, the introsort loop decrements the depth and selects the median owner of records at `first`, `first + count/2`, and `last - 1`.
3. The partition scans from both ends. The left scan advances only while `owner < pivot`; the right scan retreats only while `owner > pivot`. When the cursors have not crossed, it swaps the complete 8-byte records, including when both owner keys equal the pivot. This is the operation that moves equal-owner records across one another.
4. The right partition is recursively processed, then the loop continues with the left partition. If the depth limit is exhausted, native code calls `partial_sort(first,last,last)`, which reduces to make-heap followed by sort-heap over the complete range.
5. The final insertion pass uses a threshold of 16 records. Linear insertion shifts a preceding record only when its signed owner is strictly greater than the inserted owner; equal keys are not shifted.

This specifies the target permutation for equal keys, including the depth-exhaustion heap path. A stable sort, a base-index secondary key, or a host-library `std::sort` call is not equivalent.

### All confirmed sorted-array callsites

| Caller | ARMv7 call | ARMv6 call | Placement |
|---|---:|---:|---|
| `TurnEndFunc()` | `0x25A44` | `0x26894` | before `updateSortedArmyData()` and `sendTurnEnd()` |
| `SetBaseUser(int,int,int)` | tail `0x2D458` | tail `0x2E3D0` | final call after the count-based BGM branch |
| `initBase()` | `0x372D4` | `0x383F0` | after base initialization, before sorted army data |
| `suspendLoad()` | `0x39328` | `0x3A4F8` | after suspend map data is restored |

### Confirmed readers of Game +0xA408

| Reader | ARMv7 entry | ARMv6 entry | Use |
|---|---:|---:|---|
| `drawBase()` | `0x34EAC` | `0x35FAC` | walks sorted indices and submits base drawing in that order |
| `drawGoldMineAnimation()` | `0x3A7A0` | `0x3BA18` | walks the list and submits eligible raw-type-6 animation draws in that order |
| `drawBuildFort()` | `0x3ABF0` | `0x3BE74` | walks the list and submits eligible raw-type-5 animation draws in that order |
| `drawBaseCount()` | `0x3B810` | `0x3CAA8` | builds the `BaseUser` vector in sorted-index order |

The consumers preserve traversal order; they do not sort equal-owner groups independently. Thus the exact tie permutation can affect rendering submission order and the constructed BaseUser order. It is a required compatibility detail, not merely an internal optimization.

**Implementation decision:** reproduce this specific ARMv6/ARMv7 introsort and fallback heap-sort in a fixed-size portable helper. Do not call the host standard-library sort and do not invent a stable or secondary key. Rebuild the 100 records from every row's current owner, including unoccupied rows, then store the resulting base indices in the same order as Game +0xA408.


## Portable pre-owner EventCheck / PopupSetIn request boundary

`MapRouteRuntime::prepareSetBaseUserNotificationRequests(baseIndex,newOwner)` exposes only the difference-gated callbacks that precede Cannon cleanup and the owner write. When the current BASE_DATA +0x04 differs from the requested owner, it returns `EventCheck(4,5,newOwner,0)` first, followed by `PopupSetIn(baseIndex,rawBaseType,newOwner)` only when raw type is 1..6. An unchanged owner returns success with neither request. The method is read-only and does not execute EventCheck, enqueue a popup, or mutate BASE_DATA. The external caller must execute the returned requests in the recorded order before `applySetBaseUserCannonTargetCleanup` and the common owner transition.


## Portable difference-only notification request

`MapRouteRuntime::prepareSetBaseUserNotificationRequests` models the pre-owner-write notification branch without calling engine UI/event code. A changed owner returns the fixed `EventCheck(4,5,newOwner,0)` request and, only for raw base types 1..6, a `PopupSetIn(baseIndex,baseType,newOwner)` request. The fields are explicit and ordered; an unchanged owner produces neither.

The caller must execute EventCheck first and PopupSetIn second (when present) before the already-implemented raw-type-4 Cannon cleanup and common owner write. The portable core does not claim that a callback ran merely because a request was prepared.


## Portable two-phase SetBaseUser composition

The phase-one request snapshot is `PreparedSetBaseUserTransition`; it captures base index, raw type, old owner and new owner, plus the already-documented EventCheck/PopupSetIn requests. The external engine must execute EventCheck first and PopupSetIn second where present.

Phase two is `applySetBaseUserTransitionAfterNotifications`. It refuses an unacknowledged callback boundary or a stale snapshot, then applies Cannon cleanup and the common owner/Sally writes in native order. Its result exposes the remainder as explicit continuation requests: SetNewHead, Field HQ target/timer clear, the raw-type-2 army-speed candidate set, BGM selection, and a required final sorted-base update. The caller must execute SetNewHead before applying Field HQ, ArmySpeed after both, BGM after ArmySpeed, and updateSortedBaseData last. No external callback is executed by the portable core.


## SetBaseUser two-phase integration verification

The ordered phase boundary is implemented by `prepareSetBaseUserTransition` and `applySetBaseUserTransitionAfterNotifications`. CI #1381 passed with 67 MapRouteRuntime test groups. The still-external `SetNewHead(previousOwner,changedBase)` call is the next incomplete native body; until its ARMv6/ARMv7 candidate-selection algorithm is proven, the portable runtime continues to return a request rather than choose a replacement base.


## SetNewHead — confirmed MakeBaseList candidate construction (ARMv6/ARMv7)

`SetNewHead(previousOwner,changedBase)` begins by calling `MakeBaseList(previousOwner)` in both executable slices:
- ARMv7 `MakeBaseList(int)`: `0x123D8`; call from `SetNewHead` at `0x14798`.
- ARMv6 `MakeBaseList(int)`: `0x12E0C`; call from `SetNewHead` at `0x15240`.

**Confirmed read/write set of MakeBaseList:**
- Initializes the candidate count at Game `+0xA894` to zero.
- Scans all 100 BASE_DATA rows in ascending flat index order, 0..99.
- For each row, compares only BASE_DATA `+0x04` (ownerStateIndex) with the supplied previous-owner index.
- On equality, appends that flat index to the 100-word Game array at `+0xA898` and increments Game `+0xA894`.
- The loop does not inspect BASE_DATA `+0x00` and applies no occupied/type filter. Any row whose raw owner word matches the requested owner is included.
- ARMv6 and ARMv7 use the same seven-record unrolled scan structure and produce the same ascending candidate order.

This is the input list consumed by SetNewHead's subsequent candidate scoring. It is not the separately maintained Game +0xA408 sorted-by-owner index list: MakeBaseList scans BASE_DATA directly and preserves numeric base-index order within its owner filter.

**Open:** the candidate score, the GetChain-dependent bonus, special handling of a sole Field-HQ-target candidate, winner tie behavior, STATE_DATA writes and EventCheck arguments are documented only after the remaining SetNewHead instructions are fully reconciled across both slices.


## SetNewHead — paired ARMv6/ARMv7 selection algorithm

### Function anchors

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `SetNewHead(previousOwner,changedBase)` | `0x1477C` | `0x15224` |
| `MakeBaseList(previousOwner)` | `0x123D8` | `0x12E0C` |
| `GetChain(candidate,changedBase)` | `0x10D14` | `0x116F8` |
| `GetSoldier(previousOwner)` | `0x130DC` | `0x13B24` |
| `GetSoldier/10` literal `0x66666667` | `0x14A08` | `0x154B4` |

Both slices have the same candidate scan, scoring branches, strict winner comparison, state writes and EventCheck arguments.

### Per-candidate score

After MakeBaseList constructs the ascending candidate index list at Game `+0xA898` (count at `+0xA894`), SetNewHead prepares one score word per candidate in Game `+0xAA28`.

For each candidate base index:
1. Compare candidate index with the previous owner's STATE_DATA `+0x10` Field-HQ target. If equal, store score **0** and skip the soldier and chain calculation.
2. Otherwise read the candidate's soldier slot for the previous owner: BASE_DATA `+0x08 + 4*previousOwner`.
3. Call `GetChain(candidate,changedBase)`. GetChain checks the candidate's four numeric neighbor words at BASE_DATA `+0x34,+0x38,+0x3C,+0x40` for the changed-base index; a matching direction is returned only when the target changed base is occupied (raw type `+0x00 != -1`). No match returns -1. SetNewHead tests only whether this return value is -1.
4. If GetChain found a direction, add `trunc(GetSoldier(previousOwner)/10) + 4` to that candidate's soldier slot count. The division is signed truncation toward zero, implemented by the same `0x66666667` multiply/high-word/shift sequence in both slices.

For a real previous owner (0..3), GetSoldier sums that owner's soldier slot across every occupied BASE_DATA row, then adds `ARMY_DATA +0x08` for each of the 30 army records whose owner word `+0x00` equals that state. It does not restrict army rows by movement/progress. This is a global faction soldier total, not just the candidate base's garrison.

### Winner selection and side effects

- **No candidates** (`Game +0xA894 == 0`): write -1 to previous owner's STATE_DATA `+0x04` and return. This path does not call EventCheck.
- **Exactly one candidate equal to previous owner's Field-HQ target** (candidate index equals STATE_DATA `+0x10`): select it directly and write it to STATE_DATA `+0x04`; clear STATE_DATA `+0x10` to -1 and `+0x3C[8]` to 0; then call `EventCheck(2,5,newHeadBase,previousOwner)`.
- **All other nonempty lists** (one non-Field-HQ candidate or multiple candidates): initialize best score to 0 and scan candidates in MakeBaseList order. Replace the selected head only when `candidateScore > bestScore`; equal scores do not replace the earlier candidate. Since MakeBaseList order is ascending flat base index, a score tie keeps the lowest base index. Scores of zero or less never trigger a STATE_DATA `+0x04` write; in that case its entry value remains unchanged.
- After this general scan, call `EventCheck(2,5,current STATE_DATA +0x04,previousOwner)`, whether or not a positive score caused a write.
- The general scan does not clear Field-HQ `+0x10` or duration `+0x3C[8]`. The only SetNewHead branch that clears those two fields is the exactly-one-candidate/Field-HQ-target special case above.

The two EventCheck calls pass the new/current head base as the third explicit argument and previousOwner as the fourth explicit argument. The event/UI callback itself remains outside the portable core.

### Callsite relationship

SetBaseUser calls SetNewHead only when the previous owner's STATE_DATA `+0x04` main-head index equals the changed base. This occurs after the new owner has been written and the previous owner's base-type counter has been debited. SetNewHead therefore builds its candidate list from the post-transfer BASE_DATA ownership words; the captured base is no longer in the previous owner's MakeBaseList result.

**Implementation contract:** expose the selection result as explicit STATE_DATA write requests plus an optional EventCheck request. Supply the already-native `GetSoldier(previousOwner)` aggregate explicitly until the portable runtime can prove that all 30 ARMY_DATA rows are represented. Do not silently treat an unconfigured army slot as empty.


## Portable SetNewHead selection projection — 2026-12-10

Added `MapRouteRuntime::selectPreviousOwnerSetNewHead` with an explicit caller-supplied `GetSoldier(previousOwner)` total. It returns MakeBaseList-ordered candidate scores, an optional STATE_DATA +0x04 write (including explicit -1 when no candidates exist), an optional special Field-HQ clear request and the EventCheck(2,5,head,previousOwner) request. The method is read-only and does not invoke EventCheck.

Seven native test groups cover: empty candidate list/no EventCheck; sole Field-HQ-target promotion/clear; ordinary single candidate; GetChain global-soldier bonus; equal-score lowest-index tie; Field-HQ zero-score exclusion in multi-candidate selection; and all-zero general path retaining +0x04 while still requesting EventCheck.


## SetNewHead selection wired into the SetBaseUser phase-two result — 2026-12-10

`applySetBaseUserTransitionAfterNotifications` accepts an explicit `getSoldierTotalByState[4]` input and returns the complete `setNewHeadSelection` result. It selects the previous owner's aggregate only when that owner is real; neutral capture does not index the array. The duplicate legacy call-request field has been removed; callers use the candidate scores, selected head, optional STATE_DATA/Field-HQ writes and EventCheck request from the single result.


## Phase-two linked SetNewHead path — tested — 2026-12-10

CI #1387 verifies the SetNewHead score and callback request through `applySetBaseUserTransitionAfterNotifications`, not only through the standalone selector. The surviving previous-owner base 0 links via direction 2 to the newly captured base 8; explicit GetSoldier total 11 and base garrison 1 produce score 6. The result selects base 0, requests STATE_DATA +0x04=0 and returns EventCheck(2,5,0,0). The separate parent SetBaseUser Field-HQ clear for changed base 8 remains present.


## STATE_DATA fields used by the SetBaseUser continuation — portable scope

The four state records live at Game +0x5450 with a native stride of 0xAC. The current SetBaseUser/SetNewHead continuation needs only these projections:

| STATE_DATA offset | Field used here | Initial/runtime provenance |
|---|---|---|
| +0x00 | teamIndex | SetRegulation copies unsigned section bytes 7..10 only when control bit 0x04 is set; otherwise the initial value is not supplied by the currently modeled MapState seed |
| +0x04 | main-head base index | MapData::LoadMapData loads four signed section bytes 25..28; the existing StateDataSeed preserves these values, including -1 |
| +0x10 | Field-HQ target base index | Mutated by the SetBaseUser/SetNewHead branches; no initial map-seed source is currently modeled |
| +0x3C[8] | Field-HQ duration slot 8 | Mutated with +0x10 by the SetBaseUser/SetNewHead cleanup; the underlying ten-int +0x3C array is serialized in suspend state, but no initial value is supplied by MapState |

The portable projection must preserve absence as `nullopt` for teamIndex when bit 0x04 did not seed it, and for +0x10/+0x3C[8] until a runtime writer or explicit restore supplies values. The signed +0x04 seed is a known field even when its value is -1. Other STATE_DATA words and the remaining +0x3C array elements stay opaque.

Paired native offsets and seed behavior are recorded in `MAP_RECORD_NOTES.md`; full +0x3C block persistence and 0xAC record stride are recorded in `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`.


## StateDataRuntime-backed SetBaseUser phase integration

The two-phase SetBaseUser apply now reads `STATE_DATA +0x00` team indices and previous-owner `+0x04` / `+0x10` values directly from the owned four-field StateDataRuntime. Any unknown field is reported before Cannon cleanup, counter updates or BASE_DATA owner mutation.

The SetNewHead result is applied by `MapRouteRuntime::applySetNewHeadStateWrites`: it validates the previously observed main-head/Field-HQ values, writes the optional +0x04 value, and on the sole-Field-HQ-candidate branch writes +0x10=-1 and +0x3C[8]=0 together. Phase three then validates the actual projection and applies the separate changed-base Field-HQ clear through `StateDataRuntime::clearFieldHqIfTargeted`. The external engine still owns EventCheck dispatch; it is the only remaining boolean acknowledgement in this continuation.
