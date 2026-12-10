# Base ownership transition: SetBaseUser, counters and type-dependent cleanup

This note records the native ownership-transition routine and its important callers. ARMv6 and ARMv7 implement the same transition semantics. The routine is more than an owner-field assignment: it updates per-state base-type counts, clears ownership-sensitive effects/targets, repairs Sally state, and may recalculate moving-army speeds.

## 1. Core routine and owner field

| Routine | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::Game::SetBaseUser(int x,int y,int newOwner)` | `0x2CE2C` | `0x2DDA4` |
| flat-index adapter `SetBaseUser(int baseIndex,int newOwner)` | `0x2D890` | `0x2E824` |
| `GetBaseNum(int state)` | `0x1363C` | `0x14094` |

The flat-index adapter converts the BASE_DATA index into the 10×10 map coordinates and tail-branches to the three-argument implementation. The core routine reads the selected BASE_DATA record's base type at `+0x00` and old owner/state at `+0x04`; the new owner is the third argument. Its entry assertion accepts signed values -1..4, but the subsequent count update indexes the four-element STATE_DATA array directly with the new-owner value and has no local neutral/sentinel handling. Normal non-script callers supply 0..3; script opcode 11 forwards signed command byte +3 unchanged. Do not treat -1 or 4 as safe owner selectors based only on the assertion; actual scenario opcode-11 values require a complete data audit.

The main transition writes the new owner to `BASE_DATA +0x04`. When old and new owner differ, it calls `EventCheck(4,5,newOwner,0)` and, for raw base types 1–6, `PopupSetIn(baseIndex,baseType,newOwner)`. The same-owner path skips this event/popup step but still reaches common bookkeeping/cleanup code, so callers should not use it as a guaranteed no-op. See the earlier detailed companion note `GAME_BASE_OWNERSHIP_TRANSITION_NOTES.md` for exact branch addresses.

## 2. Per-state base-type counters

Each STATE_DATA record has eight 32-bit type counters at `STATE_DATA +0x64..+0x83`:

`baseTypeCount[8] = STATE_DATA +0x64`

On a normal ownership transfer:
1. the new owner's counter for this base's type is incremented;
2. `BASE_DATA +0x04` is written with the new owner;
3. when the old owner is a valid state, its counter for the same base type is decremented.

The native update is type-indexed; it does not rebuild all counts by scanning BASE_DATA at every capture. `SetBaseUser()` does not directly move or rewrite the five soldier-count slots at `BASE_DATA +0x08..+0x18`; callers such as script opcode 11 or AI neutral capture perform garrison transfer separately.

`GetBaseNum(state)` reads and sums all eight slots (indices 0–7) for that state. It validates that the requested state index is at most 3; invalid indices log and return zero. `getNeutralBaseCount()` is independently computed as total occupied bases minus the four player-state totals.

The map section parser also rebuilds these counters while loading the 100 BASE_DATA records. This is why the counters are maintained incrementally during later ownership changes.

## 3. Cleanup and side effects during SetBaseUser

### Always-cleared per-base Shield

The routine writes zero to the changed base's `BASE_DATA +0x30` Shield timer. A Shield does not survive a change of ownership. This is unconditional in the common transition tail.

### Type-4 Cannon/Bombard target references

When the changed base participates in a relevant ownership relationship, the routine scans the other BASE_DATA records for type-4 Cannon/Bombard sources whose pending target at `+0x28` points to the changed base. Matching references are set to -1. This prevents a pending bombard target from continuing to refer to a base after its ownership relationship changes.

The check is relationship-sensitive; do not simplify it into “all cannons targeting this base are always cleared” without preserving the owner/STATE_DATA comparison in the native loop.

### Type-5 Fort transient progress

If the changed base's type is 5, its `BASE_DATA +0x24` turn-progress field is reset to zero. A Fort transferred to another owner therefore does not inherit the previous owner's partial five-turn conversion progress.

### Field HQ target and timer

When the old owner is valid and its `STATE_DATA +0x10` Field HQ target equals the changed base index:
- the target field is set to -1;
- the old owner's `STATE_DATA +0x3C[8]` Field HQ timer is set to zero.

This is conditional on the old owner's actual target matching the changed base. The routine also checks whether the changed base was the old owner's head base and calls `SetNewHead(oldOwner, baseIndex)` when required.

### Sally base handoff

For an old-owned base, the routine calls `IsSallyBase(baseIndex)`. If true:
- it obtains the provisional Sally army using `Game +0xABB8`;
- writes the changed base index to that ARMY_DATA row's destination `+0x14`;
- calls `SetBattle(base, provisionalArmyIndex)`;
- clears the active Sally byte `Game +0xA698`.

This is a specific capture/ownership-transition handoff. It is separate from the explicit `cancelArmy()` rollback and from suspendSave's snapshot normalization described in `GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`.

### Type-2 Stable and moving-army speed recalculation

When the changed base has type 2 (Stable), the routine scans the 30 ARMY_DATA slots. For each active moving army (owner not -1 and route progress `ARMY_DATA +0x1C >= 0`), it checks whether the army owner is either the new owner or the old owner. Matching armies receive `SetArmySpeed(armyIndex,false)`.

The `false` form recalculates route timing while preserving proportional progress; it does not restart the army at its source. This is why transferring a Stable updates moving armies belonging to both sides of the ownership transition.

## 4. Computer automatic capture of neutral bases

`Scene::Game::SetComputerBase(int state,bool)` is at ARMv7 `0x2F58C` and ARMv6 `0x30554`.

The routine:
1. scans all 100 BASE_DATA records;
2. collects records whose owner at `+0x04` is -1 and whose base type at `+0x00` is 0;
3. if the candidate list is nonempty, selects one candidate with `Common::Random::operator()(candidateCount)`;
4. transfers the neutral garrison from `BASE_DATA +0x18` into the new state's soldier slot `BASE_DATA +0x08 + 4*state`;
5. clears the neutral soldier slot `BASE_DATA +0x18`;
6. calls the flat-index `SetBaseUser(baseIndex,state)` adapter at ARMv7 `0x2F75C` (ARMv6 corresponding call at `0x30724`).

If the bool argument is true, the routine additionally stores the captured base index in the new state's head-base field `STATE_DATA +0x04` and calls `EventCheck(2,5,newOwner,baseIndex)`. If false, those optional head-base/event operations are skipped.

This is an AI capture of an unowned type-0 base, not the general human scripted ownership-change opcode. Script opcode 11 has its own preceding `AddSoldier()` call and post-transition cleanup of non-selected soldier slots; see `MAP_EVENT_NOTES.md`.

## 5. Sorted base data and global follow-up

After the ownership transition and its type-dependent cleanup, the routine reaches `updateSortedBaseData()`. Its later global logic also evaluates union/base-count conditions and may change BGM; do not treat that music selection as part of the per-base data transfer itself.

## 6. Portable implementation requirements

- Keep per-state base-type counters as eight slots and update the old/new owner counts by the changed base's actual type.
- Update the BASE_DATA owner field in the same transition.
- Clear the changed base's Shield timer on ownership change.
- Preserve the Cannon/Bombard target-reference relationship checks and -1 sentinel.
- Reset Fort +0x24 when a type-5 base changes owner.
- Clear the old owner's Field HQ target/timer only when that target equals the transferred base.
- Preserve head-base reassignment behavior.
- Handle the Sally provisional-army handoff before clearing its active mode.
- When a type-2 Stable changes owner, recalculate route timing for active moving armies of both old and new owners without resetting their progress.
- For AI neutral-base capture, transfer the neutral garrison into the new owner's slot and clear the neutral slot before calling SetBaseUser.
- Do not infer persistence behavior from these runtime writes; suspend and StorySlot serialization are separate code paths.

## 7. Call-site inventory: ownership is changed by several distinct game paths

The direct calls to the flat-index adapter are not limited to AI neutral capture. The ARMv7 and ARMv6 call-site inventories match in role:

| Caller / path | ARMv7 call | ARMv6 call | Observed purpose |
|---|---:|---:|---|
| `selectPlayerHeadBase(int)` | `0x2D964` | `0x2E8F8` | Transfers a selected neutral base to the active player after moving its neutral garrison into the player's soldier slot and clearing the neutral slot; then updates the selected head-base fields. |
| `updateBaseSelect()` Sally branch | `0x2EA6C` | `0x2FA18` | Ownership adjustment in the Sally/manual base-selection path, followed by garrison transfer and ArmyInit/temporary-state cleanup. |
| `updateBaseSelect()` army-init branch | `0x2EB14` | `0x2FAC0` | Ownership adjustment before ArmyInit and cleanup of the temporary selection/send state. |
| `updateBaseSelect()` battle-result branch | `0x2EBAC` | `0x2FB58` | Assigns the resolved battle base to the result owner after sound, ItemDrop and EventCheck handling; resets the base's transient `+0x1C` field. |
| `SetComputerBase(int,bool)` | `0x2F75C` | `0x30724` | AI randomly captures an unowned type-0 base after transferring its neutral garrison. |
| `Script::setBaseUserScript()` opcode 11 | `0x6F200` | `0x70A0C` | Scenario-script ownership change; AddSoldier runs before SetBaseUser, followed by clearing non-selected soldier slots and resetting `BASE_DATA +0x1C`. |

The caller matters: SetBaseUser owns the common counter and ownership-sensitive cleanup, while the caller may first move garrisons, reset other transient fields, assign a head base, or queue an event. A portable implementation should preserve both layers rather than collapsing all capture flows into one identical sequence.


### Battle-result capture ordering in updateBaseSelect

The battle-result branch performs work on both sides of the common ownership call. It plays the capture/battle sound, runs `ItemDrop(baseIndex)`, and calls `EventCheck(2,4,baseIndex,baseTransientValue)`. It then sets the base's transient `BASE_DATA +0x1C` to -1 and calls `SetBaseUser(baseIndex,resultOwner)`. After the owner changes, it calls `EventCheck(2,6,baseIndex,resultOwner)`. If the result owner's `STATE_DATA +0x04` head-base field is still -1, it assigns the captured base there and calls `EventCheck(2,5,baseIndex,resultOwner)`. ARMv7 sequence: `0x2EB60–0x2EC08`; ARMv6 matching branch: `0x2FB0C–0x2FBB4` (the three SetBaseUser call sites are listed above). This order is significant: the common ownership routine runs after the pre-capture event and transient reset, but before the post-capture events and optional head-base assignment.


The companion file `GAME_BASE_OWNERSHIP_TRANSITION_NOTES.md` preserves the earlier instruction-level breakdown, including exact Cannon team-index comparisons, BGM count-selection thresholds, and per-operation ARMv6/ARMv7 address anchors. Keep both notes together until the details are consolidated without losing the low-level trace.
