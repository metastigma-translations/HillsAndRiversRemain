# Battle resolution — native formula and capture lifecycle

Status: the ordinary battle round, Sally settlement branches, the GetUpParam lookup table (independently addressed but byte-identical in both ARMv6 and ARMv7 slices), GetUnionParam partner gates/averaging, and casualty-loss partner selection are traced across ARMv6 and ARMv7. Eighteen deterministic C++ tests cover the arithmetic, owned-base coefficient aggregation, both distinct partner-selection rules, and loss-application kernels, including an explicitly seeded test-engine sequence; they do not model the original time-based seed or the full Game/DamageCalculate state machine.

## 1. When a battle round runs

An arriving hostile army is handed from `ArmyArrival()` to `SetBattle()` (see `ARMY_DATA_NOTES.md` for the preceding route/arrival lifecycle).

`SetBattle(BASE_DATA&, int armyIndex)`:
1. Resolves the selected `ARMY_DATA` record and reads its owner at +0x00.
2. Compares that owner with the destination BASE_DATA owner at +0x04. If they are equal, it does not start a hostile battle.
3. Stores the attacking state index in destination `BASE_DATA +0x1C`.
4. Copies the arriving army's troop count at `ARMY_DATA +0x08` into the matching attacker slot `BASE_DATA +0x08 + 4*attackerState`.
5. Clears `BASE_DATA +0x20` (this word remains semantically unidentified).
6. Subtracts the committed troop count from the attacker's dispatch pool at `BASE_DATA +0x8C + 4*attackerState`.
7. Creates and starts the destination's attack animation, then calls `ArmyInit(armyIndex)` to release the travelling army record. The same synchronous consume-then-free behavior applies when `SetBaseUser()` calls `SetBattle(base, Game +0xABB8)` from its Sally predicate branch; the caller clears `Game +0xA698` immediately after SetBattle returns. Exact paired call sites and the complete direct ArmyInit caller census are in `GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 8.

The battle is not resolved at the instant of SetBattle. `BattleFunc()` checks the `AttackAnimationList`; once the relevant `AttackAnimation::isPlayEnd()` returns true, it calls `DamageCalculate(baseIndex)` and then `attackAnimationControl(baseIndex)`.

`attackAnimationControl()` checks `BASE_DATA +0x1C`:
- when it is -1, it stops and erases the finished attack animation;
- while it still contains an attacker state, it erases the old animation, recalculates both coalition totals/scales, adds a new animation, and starts it.

Therefore an ordinary battle is a sequence of animation → one DamageCalculate pass → next animation. The sequence ends when DamageCalculate clears the attacker marker or a special Sally Base branch settles the encounter. The animation boundary, not every rendered frame or logical player turn, is the trigger for one damage pass.

## 2. Attacker and defender troop totals

`GetTotalSoldier(baseIndex, attacking)` selects the anchor state:
- `attacking == true`: `BASE_DATA +0x1C`, the current attacker;
- `attacking == false`: `BASE_DATA +0x04`, the base owner.

For a non-neutral anchor, the helper starts with that state's soldier slot and adds the slots of other states for which `IsUnion(anchor, other)` is true. `IsUnion()` rejects identical indices and -1, then compares the first 32-bit identity word of the two STATE_DATA records. This is a same-team identifier test, not a recursive alliance traversal.

For a neutral defender (owner -1), GetTotalSoldier(false) returns the neutral slot at BASE_DATA +0x18. GetTotalSoldier(true) returns zero when there is no attacker marker.

Thus define:
- `A_total = GetTotalSoldier(baseIndex, true)`;
- `D_total = GetTotalSoldier(baseIndex, false)`.

These are coalition totals at the battle base, not whole-map army totals.

## 3. Battle sample count and side coefficients

DamageCalculate first copies the five soldier slots at BASE_DATA +0x08..+0x18 into a temporary five-element array and sums them. These five slots include faction indices 0..3 and neutral slot 4.

For an active player's owned Sally Base, if `IsSallyBase(baseIndex)` is true, the temporary slot for that active state additionally includes the current army's `ARMY_DATA +0x08` count (army index is held at `Game +0xABB8`). This Sally-specific addition happens before the sample count is calculated.

The shared number of casualty trials is:

```text
N = max(5, floor(total_of_five_temporary_slots / 5))
```

The division is integer division. The code uses a signed multiply-high sequence equivalent to division by five; ARMv6 and ARMv7 use the same constant and shift sequence. The same N is used for both sides.

Each side's participant cap is:

```text
A_cap = min(N, A_total)
D_cap = min(N, D_total)
```

The initial side coefficient is its cap multiplied by `GetUnionParam(baseIndex, anchorState, 1)`:
- attacker anchor: BASE_DATA +0x1C;
- defender anchor: BASE_DATA +0x04;
- neutral anchor -1: GetUnionParam returns 100.

### What GetUnionParam(..., 1) represents

`GetUpParam(state, 1)` starts at 100 and adds a static table contribution for every BASE_DATA record owned by that state. The lookup index is `baseTypeIndex * 3 + 1`, where the base type is the first word of the BASE_DATA record. So the coefficient depends on the state’s owned base mix, not just the current battle base.

#### Static lookup table extraction (checkpoint 1)

The table pointer and indexing arithmetic have now been independently recovered from both universal-binary slices. The `GetUpParam` implementation is structurally the same in ARMv6 and ARMv7. The slice-local pointers resolve to byte-identical 24-word tables in the original executable:

- It validates the state index (first explicit argument) against 0..3. An invalid state logs and returns 0.
- It scans the 100 BASE_DATA records at stride 0xB4, skips records whose first word (`baseTypeIndex`) is -1, and includes only records whose owner at +0x04 equals the requested state.
- For each included base, it computes `baseTypeIndex * 3 + selector`, loads one signed 32-bit table word, and adds it to the accumulator.
- The accumulator starts at 100 when selector is nonzero and at 0 when selector is zero. `GetSolPow()` passes selector 1 in both slices (ARMv7 0x18E8C–0x18E90; ARMv6 0x19ABC–0x19AC0), so battle's `GetUpParam(state,1)` starts at 100.

Table pointer derivation:

| Slice | `GetUpParam` | PC-relative literal load | Literal word | `add lr,pc,r12` target |
|---|---:|---:|---:|---:|
| ARMv7 | 0x18DD8 | 0x18E2C reads 0x18E70 | 0x000E5524 | `__TEXT` VA 0x000FE35C (slice file offset 0x2ED35C) |
| ARMv6 | 0x19A08 | 0x19A5C reads 0x19AA0 | 0x000E68F4 | `__TEXT` VA 0x0010035C (slice file offset 0x10035C) |

Both targets fall in the mapped `__TEXT` segment's unsectioned gap rather than in a named `__const` section. The 24 little-endian signed words at those addresses were read directly and compared; they are identical.

The table is laid out as three consecutive signed 32-bit values per base type. The following eight rows correspond to the eight per-base-type counter slots rebuilt by `LoadMapData()`. The middle column is the value used by selector 1:

| `baseTypeIndex` | selector 0 | selector 1 | selector 2 |
|---:|---:|---:|---:|
| 0 | 50 | 0 | 0 |
| 1 | 50 | 50 | 0 |
| 2 | 50 | 0 | 100 |
| 3 | 50 | 0 | 0 |
| 4 | 50 | 0 | 0 |
| 5 | 50 | 0 | 0 |
| 6 | 50 | 0 | 0 |
| 7 | 50 | 0 | 0 |

**Correction to the earlier table transcription:** the earlier ARMv7 column was misread from a nearby address and incorrectly differed from ARMv6. The original Mach-O bytes at the two correctly resolved targets are identical. For selector 1, the per-type additions in both slices are `[0,50,0,0,0,0,0,0]`. Keep the two slice profiles in code to preserve their separate call/literal addressing, but do not assign different coefficient values to them.

The exact 24-word windows were read from the original executable, whose SHA-256 is recorded in the handoff (`fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`). The eight-row layout matches the eight per-base-type counter slots rebuilt by `LoadMapData()`.

#### Cross-check against every supplied map pack

The four indexed map packs in the original archive were scanned using the documented 0x31 marker and the 100 × 14-byte BASE_DATA input area beginning at section offset 0x1F. All 78 sections passed the structural check (map.dat 13, trial_map.dat 12, tgs2009_map.dat 13, freemap.dat 40); all 7,800 record positions were inspected. There are 2,628 occupied records and no type index 7 in the supplied seed data. The observed domain is 0..6:

| Resource | Sections | Occupied BASE_DATA seeds | Type-index totals (0..6) |
|---|---:|---:|---|
| map.dat | 13 | 390 | 0:333, 1:15, 2:18, 3:11, 4:6, 5:3, 6:4 |
| trial_map.dat | 12 | 370 | 0:313, 1:15, 2:18, 3:11, 4:6, 5:3, 6:4 |
| tgs2009_map.dat | 13 | 390 | 0:331, 1:17, 2:18, 3:11, 4:6, 5:3, 6:4 |
| freemap.dat | 40 | 1,478 | 0:1,164, 1:79, 2:87, 3:47, 4:65, 5:13, 6:23 |
| **Total** | **78** | **2,628** | **0:2,141, 1:126, 2:141, 3:80, 4:83, 5:22, 6:35** |

The resource SHA-256 values are: map.dat `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`; trial_map.dat `4a525f3b33e4b13f96411016e296b9fa6f31c619dfded0069dd3219c4c8be37c`; tgs2009_map.dat `aff37299e0fa4bf6711b60a5853d0853b6f659a3532f9315bc77a3cba09630ca`; freemap.dat `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.

This confirms that every supplied seed record uses a table row within 0..6; the extracted row 7 is present but unused by these map seeds. This is only the seed-resource domain, not a runtime invariant.

#### Script mutation caveat: opcode 9 can write an unchecked signed type

The native command dispatcher maps opcode 9 to `Script::setBaseTypeScript(std::string const&)`. The handler is present in both slices (ARMv7 0x6E8C4; ARMv6 0x700C0). It loads the command's signed byte at string offset +3 with `ldrsb` and stores that value directly to `BASE_DATA[baseIndex] +0x00`. The only check after the store is whether the new value equals -1; -1 enters the field-cleanup path, while every other signed-byte value returns without a type-range validation. The command argument layout and cleanup behavior are detailed in `docs/MAP_EVENT_NOTES.md` under opcode 9.

Therefore type 7 can be assigned at runtime even though it is absent from all bundled seed records. Values greater than 7 are also not blocked by this handler, while the extracted lookup window has only eight rows. `GetUpParam` itself has no type bounds check, so a scripted value outside 0..7 can lead to an out-of-window table read if that base is later included in the calculation. This is a native-code risk/behavior, not permission for the portable implementation to perform an unchecked read. Preserve the observed data separately from a safe, explicit invalid-type policy.




`GetUnionParam(baseIndex, state, selector)` — both slices (ARMv7 0x196CC–0x19930; ARMv6 0x1A308–0x1A570) implement the same partner loop and integer average. The selector is forwarded unchanged to every `GetUpParam` call; battle uses selector 1.

The native control flow is:

1. A state index outside -1..3 logs and returns 0. State -1 is the neutral anchor and returns 100 immediately, before reading a base record or a lookup table.
2. For a state 0..3, initialize the sum with `GetUpParam(state, selector)` and the divisor to 1.
3. Visit partner indices 0, 1, 2, and 3 in that order. A candidate is included only if **all** of these checks pass, in this order:
   - `isRuinState(partner)` is false. The underlying four-byte boolean array is at Game +0xA810. `isRuinState(int)` returns that exact array element (ARMv7 0xF7D0; ARMv6 0x101A0). `SetGameEnd()` sets the element when that state has no soldiers (ARMv7 0x15CA4; ARMv6 0x167B8).
   - The corresponding bit is set in the entered-state mask at Game +0xA7EC: partner 0 uses 0x01, partner 1 uses 0x02, partner 2 uses 0x04, and partner 3 uses 0x08. `Game::LoadMapData()` copies MapData +0x0C into this field (ARMv7 0x37A7C; ARMv6 0x38BA4). `Script::entryScript()` can subsequently OR in `1 << stateIndex` (ARMv7 0x6D88C; ARMv6 0x6F07C). The same mask/ruin combination is used by `getAliveState()` and `getAliveStateCount()`.
   - The candidate's soldier slot on this exact battle base is positive: BASE_DATA +0x08 for partner 0, +0x0C for partner 1, +0x10 for partner 2, or +0x14 for partner 3. Zero and negative values fail the native `<= 0` test.
   - `IsUnion(state, partner)` succeeds. ARMv7 0x10044 and ARMv6 0x10A1C both return false when the two state indices are equal or either is -1; otherwise they compare the first word of the corresponding STATE_DATA records, i.e. `teamIndex` at STATE_DATA +0x00.
4. For every included partner, add `GetUpParam(partner, selector)` to the sum and increment the divisor.
5. Return signed integer division `sum / divisor` (the ARM `__divsi3` path truncates toward zero).

Thus a same-team state is not automatically included: it must also be entered, not ruined, and have troops at the battle base. A positive soldier count alone is insufficient. The average weights each included state equally; it is not weighted by its soldier count. The four ruined-state flags, the entered-state mask, and the per-base soldier slots are separate gates.

This is not a new architecture-specific formula: the partner order, mask bits, offsets, predicates and division are the same in ARMv6 and ARMv7. Only the underlying `GetUpParam` tables differ, as recorded above. The portable helper therefore needs an explicit slice profile plus the native entered-mask, ruin-flag, team-index and battle-base soldier inputs; it must not infer alliance membership from team alone.

## 4. Item modifiers and four combat ratings

DamageCalculate creates two ratings for each side, initially both equal to that side's cap × GetUnionParam result:

- attacker offense;
- attacker defense;
- defender offense;
- defender defense.

The effects are read from each side's own STATE_DATA counter array at `+0x3C`:
- index 1, Battle: if positive, adds 100 to both offense and defense ratings for that side;
- index 2, Offense: if positive, multiplies that side's offense rating by 3;
- index 3, Defense: if positive, multiplies that side's defense rating by 3.

The attacking side's effects are read from the attacker state stored at BASE_DATA +0x1C; the defending side's from the current base owner at +0x04. A neutral defender (-1) has no STATE_DATA modifier lookup. The +100 is applied before the ×3 operations; the machine code performs integer additions and multiplications.

## 5. Integer casualty probability and random draws

The chance that the attacker loses one trial is:

```text
p_attacker = floor(
    100 * defender_offense
        / (defender_offense + attacker_defense)
)
```

The chance that the defender loses one trial is:

```text
p_defender = floor(
    100 * attacker_offense
        / (attacker_offense + defender_defense)
)
```

These are integer percentages. The division is the native signed integer divide helper, so the positive result is truncated downward; there is no floating-point probability in this path.

DamageCalculate performs two separate loops, one for each side. Each loop runs N trials. For each trial:
1. call `Common::Random::operator()(100)`;
2. increment that side's casualty count when the returned value is less than that side's integer percentage.

The result is a stochastic number of casualties per side, not a fixed damage quantity and not a direct percentage of the army.

### Random generator output

`Common::Random::operator()(n)` returns 0 when n <= 0. Otherwise it calls the Boost Mersenne Twister engine, shifts the 32-bit output right by four bits, and returns the remainder modulo n:

```text
(mt19937_output >> 4) % n
```

For n=100 the observed range is 0..99; for n=255 it is 0..254. The modulo operation is part of the native behavior (and therefore has modulo bias). Replacing it with `std::rand()`, a floating-point distribution, or a different uniform-integer helper would not reproduce this random stream.

### RNG object ownership and cross-system draw consumption

The operator contract is shared by both slices, but the game does **not** use one process-wide `Common::Rand` object. The executable contains six translation-unit-local objects, each separately seeded by its own static initializer using `time(0)`. All 20 direct random call sites in `Scene::Game`, including `DamageCalculate`, resolve to the same Game-local object; the direct callers in MapData, Script, TeamConfig and StoryStageData resolve to four different objects. A sixth object owned by Random.mm is initialized but was not among the 30 direct operator call sites inspected. `GameOver::createGeneral` also constructs a separate stack-local MT19937 generator.

Thus the battle stream can be advanced by other `Scene::Game` paths (AI actions, item drops, bombardment and related decisions), but not directly by random calls made through the separate MapData/Script/TeamConfig/StoryStageData objects. Indirect calls into a Game method can of course advance the Game-local stream. Object identities, seed sites, and the complete direct-call address list for both slices are recorded in [BATTLE_RNG_STREAM_NOTES.md](BATTLE_RNG_STREAM_NOTES.md). The remaining replay problem is to recover the guards, bounds, and chronological execution of the 20 Game-local call sites; the MT engine identity alone is insufficient.

## 6. Applying casualties to faction slots

### Native casualty partner selection

The coalition total and the set that actually receives proportional losses are related but different:

- `GetTotalSoldier(baseIndex, attacking)` starts with the side's anchor slot and adds every other state for which `IsUnion(anchor, partner)` succeeds. That full direct same-team set contributes to `side_total`; the `Game +0xA7EC` entered-state mask is not part of this total-membership test.
- `DamageCalculate` then checks candidate state indices 0, 1, 2, 3 in order. A candidate is a casualty-share recipient only when its bit `(1 << candidate)` is set in `Game +0xA7EC` and `IsUnion(loss_anchor, candidate)` succeeds.
- `IsUnion` rejects the anchor itself and either state index -1; otherwise it compares the two `STATE_DATA +0x00` team-index words. Thus an entered same-team partner gets a share, while a same-team partner with a clear entered bit still contributes to the coalition total but does not receive a proportional share.
- The casualty-loss selection blocks do **not** read the ruined-state mask at `Game +0xA810` and do not test for a positive partner soldier count as a selection gate. A zero soldier slot naturally yields a zero share through the proportional arithmetic. These are deliberately different predicates from `GetUnionParam`, which additionally tests ruined state and positive soldiers at the battle base.
- The neutral anchor (-1) bypasses the four faction-partner blocks and loses from the separate fifth soldier slot at `BASE_DATA +0x18`.

The four unrolled entered-mask / `IsUnion` pairs are visible at ARMv7 0x2E57C–0x2E5A0 (candidate 0), 0x2E64C–0x2E668 (candidate 1), 0x2E714–0x2E730 (candidate 2), and 0x2E7DC–0x2E7F8 (candidate 3). The corresponding ARMv6 pairs are 0x2F534–0x2F54C, 0x2F5FC–0x2F614, 0x2F6C0–0x2F6DC, and 0x2F788–0x2F7A4. Both slices use the same bit order and predicates.

A separate active-state calculation sits before the faction loss-partner blocks; it is not a gate on them. After the casualty loop has produced a positive count for the current side, native code compares `Game +0xA7E8` (active state) with that side's anchor (`BASE_DATA +0x04` for the defender side or `BASE_DATA +0x1C` for the attacker side). When the indices match, or `IsUnion(anchor, activeState)` succeeds, and that side's `GetTotalSoldier` value is positive, it stores:

```text
active_state_share = floor(temp_soldiers[active_state] * side_casualties / side_total)
```

in local stack slot `sp+0xA0`. The numerator comes from the same five-slot temporary array used for N; when the earlier Sally predicate adds the active army, that contribution is present in this slot. This is a separate active-state share calculation: it does not select the partners that receive proportional loss shares and is not an additional BASE_DATA soldier slot to debit.

The check and calculation are at ARMv7 0x2E460–0x2E4C0 and ARMv6 0x2F40C–0x2F46C. The downstream two-int `Game +0xA808` accumulator and its result-score use are now resolved in section 18; element `[0]` is not an unrestricted enemy-kill count.

The casualty count for a side is allocated across the faction slots that form that side's coalition at this base. For an included union partner, the native proportional share is calculated with integer arithmetic:

```text
share = floor(partner_slot_soldiers * side_casualties / side_total)
actual_share = min(partner_slot_soldiers, share)
```

The same actual loss is subtracted from:
- that faction's BASE_DATA soldier slot;
- its matching dispatch-pool slot at BASE_DATA +0x8C..+0x9C.

The code tracks how much of the side casualty count has been assigned to union partners. The remaining amount is applied to the side's anchor slot (attacker state, defender owner, or the neutral slot when the defender is neutral), with zero-floor handling. Thus the loss is not simply divided equally among allies, and it is not implemented as `newSlot = floor(oldSlot * rate)`.

The native routine also has a minimum-one safeguard: after a side's slot reduction, if the anchor slot is zero while GetTotalSoldier still reports troops in that coalition, it restores that slot to 1 and sets the matching dispatch pool to the pending-send amount at BASE_DATA +0xA0 + 1. This is a special observed invariant; do not silently replace it with a generic proportional formula.

Sally Base processing has a separate settlement branch after the defender coalition is eliminated. The current army count contributes to the temporary N input; pending-send `!= 0` transfers the raw pending word to the soldier/dispatch slots and skips ordinary capture events, while pending-send `== 0` performs army/Game cleanup before ordinary capture. See the Sally section below.

## 7. Round result and ownership transition

After distributing the two casualty counts, DamageCalculate recomputes coalition totals.

### Attacker coalition is eliminated

If `GetTotalSoldier(baseIndex, true) == 0`, the attack fails. DamageCalculate cleans up the battle state and sets BASE_DATA +0x1C to -1. It does not enter the standard ItemDrop/ownership-transfer sequence.

### Both sides still have soldiers

When the attacker coalition remains positive and the defender coalition is also positive, BASE_DATA +0x20 is cleared to zero while the +0x1C attacker marker remains active. BattleFunc/attackAnimationControl then schedules another attack animation, so another damage pass follows when that animation finishes.

### Defender coalition is eliminated — ordinary non-Sally base

For the ordinary capture path, when the attacker remains and the defender coalition reaches zero, the order in ARMv7 is:

| Order | Operation | ARMv7 address |
|---:|---|---:|
| 1 | play sound effect 4 | 0x2EB68 |
| 2 | ItemDrop(baseIndex) | 0x2EB74 |
| 3 | EventCheck(baseIndex, 2, 4, attackerState) | 0x2EB90 |
| 4 | set BASE_DATA +0x1C to -1 | 0x2EB98..0x2EB9C |
| 5 | SetBaseUser(baseIndex, attackerState) | 0x2EBA8 |
| 6 | EventCheck(baseIndex, 2, 6, attackerState) | 0x2EBC4 |
| 7 | if STATE_DATA[attackerState] +0x04 is -1, assign this base index as its headBaseIndex | 0x2EBD4..0x2EBFC |
| 8 | in that first-head case, EventCheck(baseIndex, 2, 5, attackerState) | 0x2EC08 |

The corresponding ARMv6 sequence is 0x2FB20, 0x2FB3C, 0x2FB44..0x2FB48, 0x2FB58, 0x2FB70, 0x2FB7C..0x2FBA4, and 0x2FBB4. The order and arguments match.

The attack state is saved locally before +0x1C is cleared, then that same state is passed to SetBaseUser and the EventCheck calls. The head-base assignment is independently confirmed by the established STATE_DATA +0x04 semantics: it stores a BASE_DATA index, and -1 means no head base has yet been selected.

## 8. ItemDrop reward path

The standard ordinary-capture path calls `ItemDrop(baseIndex)` after `Sound(4)` and before `EventCheck(2,4)`, while BASE_DATA +0x1C still contains the attacker/recipient state.

**Paired native implementations:** ARMv6 `Scene::Game::ItemDrop(int)` at VA `0x161DC`; ARMv7 at `0x156E4`. Both slices have the same ordering and full-inventory behavior.

- Reads the recipient state from BASE_DATA +0x1C and returns immediately when BASE_DATA +0x2C bit0 is already set.
- Checks the three drop thresholds at BASE_DATA +0x70, +0x74 and +0x78 in order. Each check calls Game-local `Common::Random(255)`; success is the strict comparison `threshold > roll`. It short-circuits on the first successful tier, so it consumes one, two or three MT draws. The native Random(255) result is in 0..254. If all three checks fail, no reward is selected and the +0x2C guard remains clear.
- On a selected tier, sets bit0 of BASE_DATA +0x2C, then scans the recipient's five STATE_DATA inventory slots (+0x28..+0x38) for the first value equal to -1. The selected reward code is read from BASE_DATA +0x64 + 4*tier.
- **Full inventory correction:** when all five slots are occupied, the native scan sets its local slot sentinel to 5 and branches around the inventory store. It does **not** write the reward into STATE_DATA +0x3C. The one-shot guard is still set; the active-player full-inventory indicator Game +0xA880 is set to 1.
- When the recipient matches active Game state +0xA7E8, ItemDrop plays SE6, sets Game +0xA880 to 0 (slot available) or 1 (full), stores the reward in Game +0xA884, calls `setDialogMode(3)` and `ItemGet::show(rewardCode,4)`. When Game +0xA7E4 == 5, it additionally calls `sendStateData()`. A remote recipient still receives the inventory mutation but no local-player ItemGet presentation request.

Portable implementation:
- `GameEngineRuntime::runNativeItemDrop` executes the same threshold/guard/inventory logic on the Game-local MT stream and returns the presentation requests without claiming to have played sound or rendered ItemGet.
- `MapRouteRuntime::commitNativeItemDrop` writes slots0–4 only; slot5 is a no-store sentinel. A regression test seeds STATE_DATA +0x3C with a sentinel and proves it is unchanged when the inventory is full.
- `GameEngineRuntime::dispatchBattleCaptureEventCheck24` now calls this engine-owned ItemDrop after the caller acknowledges Sound(4), then dispatches EventCheck(2,4). The caller no longer supplies an ItemDrop-completed boolean. Success, no-reward and already-processed are valid native returns; unavailable raw tables/RNG block EventCheck and leave BASE_DATA +0x1C untouched.

The exact user-facing meaning of the three threshold tiers remains unassigned. The ordering is the important native fact: ItemDrop reads the attacker marker before DamageCalculate clears it and changes the base owner.

## 9. Sally Base exception and remaining limits

Do not apply the ordinary capture sequence mechanically to every base.

When the target is a Sally Base, DamageCalculate first includes the current ARMY_DATA troop count in the active player's temporary soldier slot only when the base owner equals the active state and IsSallyBase succeeds. This changes the temporary five-slot sum used to calculate N; it does not add the army to `GetTotalSoldier()` coalition totals or to the casualty-allocation slots.

### Confirmed Sally settlement branches

Both ARM slices enter the Sally handling only after the attacker coalition remains alive and the defender coalition total reaches zero. The first gate checks `IsSallyBase(baseIndex)`; a non-Sally base proceeds directly to ordinary capture. For a Sally Base, the code reads:
- active state index from `Game +0xA7E8`;
- that state's pending-send word from `BASE_DATA +0xA0 + 4*activeState`;
- current base owner from `BASE_DATA +0x04`;
- current army record index from `Game +0xABB8`.

**Important correction: the native test is against zero, not against positivity.** At ARMv7 0x2EA50–0x2EA54 (ARMv6 0x2F9FC–0x2FA00), `pending == 0` takes the alternate path; every nonzero value takes the transfer path. The code does not perform a signed-positive check here. Do not describe this gate as `pending > 0`, and do not silently normalize a negative nonzero value.

#### Nonzero pending-send word: settle without ordinary capture events

ARMv7 0x2EA58–0x2EAE0; ARMv6 0x2FA04–0x2FA8C:
1. If the current owner differs from the active state, call `SetBaseUser(baseIndex, activeState)`; otherwise skip it.
2. Assign the raw pending-send word to the active state's soldier slot: `BASE_DATA +0x08 + 4*activeState = BASE_DATA +0xA0 + 4*activeState`.
3. Assign that soldier-slot value to the active state's dispatch pool: `BASE_DATA +0x8C + 4*activeState = BASE_DATA +0x08 + 4*activeState`. This is a direct overwrite, not an addition to the prior pool.
4. Write zero to the pending-send word (the store uses r4, proven zero by the preceding GetTotalSoldier()==0 branch; see GAME_SALLY_MODE_LIFECYCLE_AUDIT.md, section 28).
5. Call `ArmyInit(Game +0xABB8)`.
6. Reset Game byte fields +0xA698, +0xA61C, and +0xA6C8 to zero; write -1 to Game +0xA6AC. Their semantic names remain unknown.
7. Clear `BASE_DATA +0x20` to zero.

This branch jumps to the later battle cleanup at ARMv7 0x2EC40 / ARMv6 0x2FBEC and **bypasses** the ordinary sound → ItemDrop → EventCheck → attacker-marker clear → SetBaseUser capture sequence.

#### Zero pending-send word: clean up the army, then use ordinary capture

The zero path first reaches a second IsSallyBase call (ARMv7 0x2EEC4; ARMv6 0x2FE70), followed by the branch selecting ordinary capture or the cleanup block. If it is Sally, the alternate cleanup block is ARMv7 0x2EAE4–0x2EB5C / ARMv6 0x2FA90–0x2FB08:
1. If the current owner differs from the active state, call `SetBaseUser(baseIndex, activeState)`.
2. Leave the pending-send word at zero.
3. Call `ArmyInit(Game +0xABB8)`.
4. Apply the same three byte resets and Game +0xA6AC = -1.
5. Clear `BASE_DATA +0x20` to zero.

Unlike the nonzero transfer branch, this block falls through into the ordinary capture sequence at ARMv7 0x2EB60 / ARMv6 0x2FB0C: sound effect 4, ItemDrop, EventCheck(2,4), clear +0x1C, SetBaseUser, EventCheck(2,6), and the conditional head-base/EventCheck(2,5) step. A non-Sally base reaches that same ordinary sequence without the Sally cleanup block.

#### What the army contributes to battle losses

The current army's `ARMY_DATA +0x08` is read into the active player's temporary soldier slot only when the target base owner equals `Game +0xA7E8` and `IsSallyBase(baseIndex)` is true. That temporary five-slot sum is used to calculate shared `N = max(5, floor(sum/5))`.

The casualty allocation itself is different: coalition totals are obtained through `GetTotalSoldier()` from the BASE_DATA soldier slots, and the loss-application instructions update BASE_DATA soldier slots (+0x08..+0x18) and their dispatch-pool slots (+0x8C..+0x9C). In the inspected DamageCalculate body there is no store of a casualty amount to `ARMY_DATA +0x08`. Therefore the current army count affects the temporary sample-count input, but is not itself a proportional casualty-allocation slot. At settlement, `ArmyInit` clears the army record; the nonzero pending branch separately transfers the pending amount to the base soldier/dispatch slots.

#### Empty/stale army-index limits

`ArmyInit(int)` is at ARMv7 0xF9B8 and ARMv6 0x10390. It directly indexes the 30-entry ARMY_DATA array, then sets the selected record's +0x00 and +0x04 words to -1 and +0x08 to zero. It also compares separate Game scalar +0xA800 with the supplied index and clears +0xA800 if equal. It does **not** clear Game +0xABB8. No explicit -1/range guard is visible in ArmyInit itself; the valid-index argument for its Sally callers comes from the guarded lifecycle below, not from ArmyInit.

#### Why the Sally caller normally has a valid index

`IsSallyBase(baseIndex)` is a transient selection predicate, not a permanent base type. ARMv7 0x11534 / ARMv6 0x11F1C return true only when:
- Game byte +0xA698 is nonzero;
- the base's owner at BASE_DATA +0x04 is not -1;
- the owner state's first STATE_DATA word (`teamIndex`) matches the active state's teamIndex from Game +0xA7E8;
- Game +0xA620 equals this base index.

The normal manual entry that enables +0xA698 is `singleTapEnd(CGPoint const&)`. It calls `GetFreeArmy()`, stores the return in +0xABB8, and checks for -1 before it initializes the row. If the allocator returns -1, that branch exits without enabling Sally mode. For a valid slot it initializes ARMY_DATA[index] (+0x00 active state, +0x04=-1, +0x08=0), then enables +0xA698 and records the selected base in +0xA620. ARMv7 addresses: ABB8 store/check 0x302D8–0x302DC; row initialization 0x30308–0x30354; +0xA698=1 at 0x30420 and +0xA620=baseIndex at 0x30430. ARMv6 corresponding sequence: 0x31298–0x31430, with +0xA698=1 at 0x313E8 and selected-base assignment at 0x313F4.

An ARMv7 direct-reference census for +0xA698 found only that successful manual-send path writing a nonzero value; the other direct stores are clears. The matching ARMv6 manual path also activates the byte only after the -1 test and row setup. This establishes the normal precondition for the no-check ABB8 array access made after `IsSallyBase()` succeeds.

#### Stale index and lifecycle limits

The index is not guaranteed to be cleared whenever the army row is reset:
- `troop(direction)` commits the manual army using +0xABB8 and clears +0xA698, but may leave the integer in +0xABB8. This is stale/inactive state; IsSallyBase then returns false.
- The Teleporter selection path transfers +0xABB8 to +0xABBC, sets +0xABB8=-1, and clears +0xA698. `teleportArmyArrival()` later consumes +0xABBC and calls ArmyInit on that index.
- Other observed Sally cleanup paths (cancel, Bomb/Bombard, Betray, SetBaseUser, DamageCalculate settlement, and Script::setBaseSoldierScript) clear the Sally byte as part of the relevant ArmyInit/cleanup flow.
- ArmyInit only conditionally clears +0xA800, not +0xABB8. Therefore a stale integer in +0xABB8 after a deactivation is expected and must not be treated as an active army without +0xA698 and the rest of the Sally predicate.

Suspend nuance: suspendSave checks +0xA698; when active it edits the temporary saved BASE_DATA/ARMY_DATA copies using +0xA620 and +0xABB8 (including setting the saved army record's +0x00/+0x04 to -1). The +0xABB8 scalar itself is not present in the observed serialized copy, and no direct scalar restore was found in suspendLoad. Do not claim active Sally mode is round-tripped by this path.

Thus the normal activation route explains why DamageCalculate can use +0xABB8 after IsSallyBase without a second sentinel check. The residual limit is temporal: the full control-flow invariant that no intervening path frees/reassigns the row while +0xA698 remains set has not been exhaustively proven. Do not treat arbitrary or stale +0xABB8 values as safe array indices outside the Sally-gated path.

### Remaining limits

- The exact meaning of Game +0xA698/+0xA61C/+0xA6C8/+0xA6AC remains unresolved. Their direct stores and the paired Sally field references in DamageCalculate are enumerated in GAME_SALLY_MODE_LIFECYCLE_AUDIT.md, section 28.
- The allowed runtime domain of the pending-send word (especially negative nonzero values) is not established. The machine-code branch is simply `!= 0`.
- The normal Sally activation path guarantees a valid allocator result before setting +0xA698; stale +0xABB8 values can remain after the mode is disabled. A fully exhaustive temporal proof against every intervening invalidation path is not yet established.
- BASE_DATA +0x20 remains an opaque word.
- EventCheck action numbers 2/4, 2/5, and 2/6 are recorded in observed call order only.
- Exact random parity still requires the same initial Game-local MT state and the same executed sequence of positive-bound calls. The six translation-unit-local Common::Rand instances and 30 direct call sites are mapped in [BATTLE_RNG_STREAM_NOTES.md](BATTLE_RNG_STREAM_NOTES.md); all 20 Game-local call-site bounds/gates, GameStart/retry/resume behavior and the static `updateGamePlay()` ordering are now documented there. Still missing are a live original-process seed/state capture and observation of the actual branch choices/process-pass history for a complete battle replay.
- The isolated arithmetic kernels and tests are documented below. They include the byte-identical GetUpParam coefficients at both slice-local addresses, per-state owned-base aggregation, GetUnionParam's native partner gates and signed-integer average, explicit invalid-index rejection, seeded MT engine order, and stateful soldier/dispatch loss application.

Other limits:
- BASE_DATA +0x20 is still a raw field. DamageCalculate writes zero in multiple branches, but no semantic reader has been confirmed.
- EventCheck action numbers 2/4, 2/5, and 2/6 are recorded in observed call order only; their higher-level script meanings are not renamed here.
- `core/battle/battle_math.hpp` retains separate ARMv6/ARMv7 profile selection, but both profiles now contain the same 24 coefficients confirmed in the original Mach-O. `getUpParamForState()` safely aggregates the selected column over owned records. All supplied map seed records use types 0..6, but script opcode 9 can store any signed-byte type other than -1 without a range check. The original GetUpParam also has no table-index bounds check. The portable helper rejects matching types outside the extracted 0..7 window rather than reproducing an out-of-bounds read.
- Random parity requires the same Game-local MT state and exact call sequence. Separate MapData, Script, TeamConfig, and StoryStageData Common::Rand objects do not directly advance that stream; other Scene::Game call sites do.
- The isolated arithmetic kernels and tests are documented below. They include the shared GetUpParam values, GetUnionParam partner averaging, an explicitly seeded MT test sequence, and stateful soldier/dispatch loss application.

## 10. Portable arithmetic kernels and deterministic reference tests

The portable C++17 reference is `core/battle/battle_math.hpp`, with eighteen native tests in `tests/cpp/test_battle_math.cpp` and fixture boundaries in `docs/BATTLE_TEST_FIXTURES.md`. These use deliberately chosen deterministic values; they are formula/state-transition probes, **not** claims that the values occurred in a recorded match.

The tests cover:

- `casualtyTrialCount`: five-slot sum divided by five with the native minimum N=5, and an explicit temporary Sally army contribution only when the caller has already established the native predicate.
- `getUpParamForState`: select the slice-local profile, scan all 100 records, ignore empty type -1 entries, filter by the requested owner state, and sum `table[baseTypeIndex * 3 + selector]` onto the native selector-dependent initial value (100 for selector 1). The two profiles intentionally hold identical coefficients because the original executable's two resolved table windows are byte-identical.
- `getUnionParamForState`: resolve `GetUnionParam(baseIndex, state, selector)` from the extracted GetUpParam profile and caller-supplied native state inputs. It preserves neutral/invalid-state returns, the 0..3 partner order, ruin/entered-mask/positive-base-soldier/IsUnion gates, and the native signed-integer average.
- `participantCap` and `initialSideRating`: `min(N, coalitionTotal)`, then multiply by the resolved `GetUnionParam(..., 1)` coefficient. Call `getUnionParamForState` to calculate that coefficient from the native inputs.
- `applyItemRatingModifiers`: positive Battle adds 100 to both ratings before positive Offense/Defense counters independently multiply the corresponding rating by three.
- `attackerCasualtyChancePercent` and `defenderCasualtyChancePercent`: preserve the native integer ratios and truncation.
- `nativeRandomRollFromOutput` / `nativeRandomValue`: reproduce `(output >> 4) % n`; the engine overload consumes one output for positive n and no output for n <= 0.
- `tryRollBattleTrials`: using an explicitly seeded test engine, consume N outputs for side slot 0 followed by N outputs for side slot 1. The tests verify 3/1 casualties for N=5 and chances 40%/60%, the next draw after ten outputs, and draw consumption at 0% chance.
- `resolveCasualtyLossPartnerSelection`: derive all direct same-team coalition members for `GetTotalSoldier`, then derive the loss-recipient subset by intersecting `IsUnion(anchor, partner)` with the entered-state mask; keep this distinct from `GetUnionParam`'s ruin/soldier gates.
- `tryApplyCoalitionLosses`: distribute individually floored partner shares, debit matching soldier and dispatch slots, apply the anchor remainder, reproduce the minimum-one fallback and its pending-send + 1 dispatch overwrite, and keep the neutral fifth soldier slot separate.

The lower-level tryApplyCoalitionLosses() kernel still receives its partner masks as explicit inputs; resolveCasualtyLossPartnerSelection() reproduces their native construction from the anchor, team-index words, and entered-state mask. The Game-aware applyBattleRoundCasualties() overload now owns the separate active-state share and Game +0xA808 bookkeeping after both side-loss kernels have produced the staged post-round BASE_DATA image. It also retains the Sally temporary-ARMY_DATA amount in the calculation result so the second counter can exclude the surviving temporary army row. This is a bounded round transaction, not the complete DamageCalculate state machine or RNG/animation owner.

Important random-state boundary: the Game-owned Common::Rand object is seeded by its own static initializer through `time(0)`; this is not the Random.mm-local object. The six per-translation-unit objects and the separate GameOver stack-local generator are documented in [BATTLE_RNG_STREAM_NOTES.md](BATTLE_RNG_STREAM_NOTES.md). The fixed seed 5489 is only a reproducible test-engine seed. Exact Game-local state after startup and the chronological sequence of guarded calls remain unmodeled, so the existing tests are not a full replay fixture.

Not implemented by this layer: Sally settlement/ownership side effects, ItemDrop/EventCheck, animation gates, the complete DamageCalculate RNG/ratings state machine, or live Game/Scene callback dispatch. The Game-aware round-application overload now updates the two Game +0xA808 result counters atomically with soldier/dispatch writes; it does not turn the portable contracts into a full combat simulator.

## 11. ARMv6 / ARMv7 entry points

| Routine | ARMv6 | ARMv7 |
|---|---:|---:|
| `SetBattle(BASE_DATA&, int)` | 0x2C168 | 0x2B240 |
| `DamageCalculate(int)` | 0x2EEA8 | 0x2DEFC |
| `BattleFunc()` | 0x2FE9C | 0x2EEE0 |
| `GetTotalSoldier(int,bool) const` | 0x11450 | 0x10A70 |
| `GetUnionParam(int,int,int) const` | 0x1A308 | 0x196CC |
| `GetUpParam(int,int) const` | 0x19A08 | 0x18DD8 |
| `IsUnion(int,int) const` | 0x10A1C | 0x10044 |
| `Common::Random::operator()(int)` | 0x3FF9C | 0x3EC68 |
| `ItemDrop(int)` | 0x161DC | 0x156E4 |
| `attackAnimationControl(int)` | 0x27E14 | 0x26F64 |

BattleFunc's four DamageCalculate call sites after animation completion:

| ARMv6 | ARMv7 |
|---:|---:|
| 0x302C8 | 0x2F30C |
| 0x30320 | 0x2F364 |
| 0x3046C | 0x2F4B0 |
| 0x304D0 | 0x2F514 |

The battle sample divisor, integer buff operations, random operator, proportional-loss arithmetic, marker cleanup, standard capture call order, and ItemDrop-before-ownership-change sequence match in the two architecture slices.

## 12. MapRouteRuntime casualty application boundary

`core/game/battle_runtime.hpp` adds `applyBattleCasualtiesAtBase`, a narrow runtime adapter over the stateful loss kernel described in section 10.

The caller supplies the already-resolved battle base, side anchor, entered-state mask and casualty count. The adapter:
- reads the current BASE_DATA five-slot soldier state and the four faction dispatch/pending-send values;
- uses the existing team-index / entered-mask resolver to form direct coalition membership and the eligible partner-loss subset;
- computes the direct coalition side total from the anchor and every same-team member;
- applies the tested loss kernel to a staged state copy;
- commits only changed soldier and dispatch values, preserving all pending-send values.

The adapter keeps neutral slot four separate and preserves the native minimum-one fallback. It rejects missing team indices instead of assuming faction index equals team index. It does not choose attacker/defender, compute N/ratings/chances, consume Game RNG, update the now-decoded Game-level `+0xA808` result counters (see section 18), or perform Sally settlement/capture side effects.

Five integration groups are in `tests/cpp/test_battle_runtime.cpp`. CI #1415 passed 232 native test groups and 52 Python tests. The two-sided DamageCalculate calculation remains the next bounded implementation step.

## 13. Calculation-only two-sided DamageCalculate pass

core/game/battle_runtime.hpp now provides calculateBattleRound, which composes the already-tested arithmetic helpers for one battle base. It reads the live base type/owner pairs and the five battle-base soldier slots from MapRouteRuntime, but accepts all Game/STATE_DATA-only inputs explicitly: attacker state, entered mask, ruined flags, per-state Battle/Offense/Defense counters, Sally temporary army bonus, executable slice and caller-owned engine.

The calculation returns shared N, both side totals/caps, both GetUnionParam values, both starting ratings, both post-modifier rating pairs, integer casualty chances, partner-selection masks and the two casualty counts. It preserves native draw order: N attacker trials followed by N defender trials. It does not mutate MapRouteRuntime or choose/seed the Game RNG.

Nine BattleRuntime integration groups cover the base-local application adapter and calculation pass. Both ARMv6 and ARMv7 table differences are exercised. CI #1418 passed 236 native groups and 52 Python tests for main SHA 92951d59b1f2cfa8c10af59a79c97fbd14e10716.

The next bounded implementation is atomic application of both side casualty results from the same pre-round snapshot, with overlap rejection and stale-snapshot checks. Native capture/settlement/loop effects remain outside.

## 14. Atomic application of both casualty sides

The portable battle runtime now has applyBattleRoundCasualties. The calculation result carries the exact pre-round snapshot of the 100 base type/owner inputs, four team indices, and the target base's soldier, dispatch and pending-send slots. Application validates that these inputs remain unchanged.

Both attacker and defender loss kernels are applied independently to copies of the same pre-round BattleLossState. The result is merged only if the sides' faction slot sets do not overlap; same-team attacker/defender overlap is explicitly rejected instead of inventing an update order. The combined soldier/dispatch writes commit only after both kernels and all checks succeed. Pending-send values remain unchanged; neutral slot 4 and the minimum-one dispatch fallback are retained.

Three new integration groups test the dual-side transaction, stale-input rejection and overlapping-coalition rejection. CI #1421 passed 239 native groups and 52 Python tests for main SHA eb99aedc01c93fe6cc28da4d6abf2cf81f019d9a. The portable transaction is atomic, but it does not claim a native order for the unsupported overlap case and does not perform round-end lifecycle side effects.

The next bounded implementation is a read-only post-loss outcome classification using the native GetTotalSoldier coalition totals and the already documented branch order.

## 15. Read-only post-casualty outcome classification

core/game/battle_runtime.hpp now provides evaluateBattleRoundOutcome. It requires the active SetBattle attacker marker and current BASE_DATA owner, then computes both GetTotalSoldier totals from the five soldier slots and STATE_DATA team identities. All direct same-team partners contribute; entered-state and ruined-state masks are not applied to these totals. A neutral defender uses soldier slot four.

The branch precedence matches the native DamageCalculate note: attacker total zero takes the attack-failed branch first; otherwise a positive defender total means battle continues; otherwise defender elimination requires settlement. The projection is read-only and does not clear +0x1C/+0x20 or execute Sally/capture/ItemDrop/EventCheck/ArmyInit effects.

Three new BattleRuntime tests cover branch precedence (including both sides at zero), defender settlement-required, neutral defender and invalid/missing inputs. CI #1423 passed 242 native groups and 52 Python tests for main SHA ed51c34eeca59002eed3164e6de0d5d73cbeeb46.

Next: apply only the exact non-settlement base writes (+0x1C=-1 on attacker elimination, +0x20=0 when both sides remain) after a stale-result check. Do not infer additional battle cleanup; defender elimination stays settlement-required.

## 16. Non-settlement base-field outcome transition

The runtime now exposes applyBattleRoundOutcomeBaseFlags. It revalidates the prior read-only outcome (same active marker, current owner and both current GetTotalSoldier totals) before applying either non-settlement base field.

- If the attacker coalition is eliminated, it sets only BASE_DATA +0x1C to -1.
- If the battle continues, it sets only BASE_DATA +0x20 to zero and preserves +0x1C.
- If the defender coalition is eliminated, it returns settlement-required with no field writes.

The setters are explicit projections in BaseRuntimeState/MapRouteRuntime; no unmodeled Game cleanup is inferred. Four integration tests cover the two writes, settlement deferral and stale-result rejection. CI #1425 passed 246 native groups and 52 Python tests for main SHA c83ac25cf36f48828d255d5e86fc2d999b356e5e.

Next: a read-only ordered settlement planner with explicit Sally gate results and raw pending-send value. See docs/BATTLE_RUNTIME_INTEGRATION_NOTES.md.

## 17. Ordered defender settlement request planner

core/game/battle_runtime.hpp now provides buildBattleSettlementPlan. It is a read-only request planner: it validates a current defender-eliminated outcome and emits an ordered fixed-capacity action array. It does not execute Sound, ItemDrop, EventCheck, SetBaseUser, ArmyInit or Game writes.

The plan keeps the first and zero-path second IsSallyBase predicates explicit caller inputs and preserves raw pending semantics:
- non-Sally uses the ordinary capture sequence;
- Sally pending != 0 (negative included) optionally changes owner, copies pending directly into the active soldier slot and then overwrites dispatch from that soldier value, writes zero to pending, ArmyInit, resets the observed raw Game fields, clears +0x20, and bypasses ordinary capture events;
- Sally pending == 0 plus true second predicate does ArmyInit/Game cleanup/+0x20 clear before ordinary capture;
- false second predicate falls through to ordinary capture.

Five integration groups verify exact ordering and argument payloads, including negative nonzero pending. CI #1427 passed 251 native groups and 52 Python tests for main SHA 2bdcde30ca3d5517f28876d73cf75e83ff1d7e2b.

Next: apply the internal runtime writes for the Sally nonzero-pending branch after the caller has completed optional SetBaseUser(active); do not clear Game +0xABB8 and do not invent semantics for +0xA61C/+0xA6C8/+0xA6AC.


## Turn-end reinforcement reuses the architecture-specific GetUpParam selector-0 aggregator

The existing `getUpParamForState(slice,state,selector,bases)` helper now has a second consumer beyond battle calculations: `core/game/turn_end_reinforcement.hpp` calls it with selector 0 to reproduce the primary-HQ/Field-HQ reinforcement amount in `turnEnd()`.

The ARMv6 and ARMv7 selector-0 pointers are slice-local but resolve to identical coefficients: every base type contributes 50. A portable runtime adapter in `MapRouteRuntime` constructs the BASE_DATA type/owner input from current mutable runtime rows and reads the live owner type-6 count from `StateBaseTypeCounters`. It then applies the documented integer formula `(trunc(GetUpParam0/100)+3)*(goldMineCount+2)/2`, with signed division truncating toward zero.

The four new `TurnEndReinforcementCalculation` groups validate both architecture tables, exact 50-percent Gold Mine increments, a Gold Mine ownership transfer, and invalid input rejection. CI #1525 passed on code/test SHA `e83cd96386b116cd219995f1e4a4c04990abff7a`: 325 native C++ groups, 52 Python tests and SDL3 CTest 3/3. The helper computes the amount only; it is not the AddSoldier implementation and does not commit BASE_DATA soldier/dispatch values.

## 18. Game +0xA808 soldier-result accumulators

**Status: Confirmed in both ARMv6 and ARMv7 slices.** This closes the downstream identity that section 6 previously left unknown. These values are not raw enemy-kill counts and are not an additional BASE_DATA soldier array.

`Game +0xA808` is a `boost::array<int,2>`:

- element `[0]` is accumulated opposing-loss credit for the active state;
- element `[1]` is the active state's accumulated own battle losses.

### Native update in DamageCalculate

The active-state proportional share is the existing local `sp+0xA0` calculation described in section 6. After both sides' losses have been applied, native code builds `sp+0xA4` as the losses in slots outside the active state's coalition: the neutral fifth slot, plus faction slots 0–3 whose state is neither the active state nor allied to it (`!IsUnion(activeState, slot)`). Each included contribution is the pre-round temporary soldier value minus the post-round BASE_DATA soldier value.

The two counters are updated independently and saturated at 99,999:

```text
opposing_loss_credit = min(opposing_coalition_losses, active_state_share)
element[0] = min(element[0] + opposing_loss_credit, 99999)

active_state_losses = pre_round_temp_soldiers[activeState]
                      - post_round_BASE_DATA_soldiers[activeState]
                      - (Sally active ? ARMY_DATA[Game+0xABB8].soldiers : 0)
element[1] = min(element[1] + active_state_losses, 99999)
```

The Sally subtraction reads the temporary army row's `ARMY_DATA +0x08` soldier count. It prevents surviving temporary Sally-army soldiers from being mistaken for BASE_DATA casualties. `active_state_share` is `floor(temp_soldiers[activeState] * side_casualties / side_total)`, computed only when the active state belongs to that side and the side total is positive. Thus element `[0]` credits only opposing losses that can be paired with the active state's proportional casualty share; it is not the full enemy casualty count. Element `[1]` separately accumulates active-state losses, excluding surviving temporary Sally-army soldiers from the post-round BASE_DATA difference.

### Result calculation and serialization

`calcSoldierPoint()` reads `[0]` as the numerator and `[1]` as the denominator. The ARM instructions form `40 * element[0]` and `10 * element[1]`; the denominator is replaced by 10 when it is below 10. Signed integer division truncates toward zero, one is added, and only the upper bound is clamped to 10:

```text
soldier_point = min(1 + trunc0(40 * element[0] / max(10 * element[1], 10)), 10)
```

For normal nonnegative counters this is equivalently `min(1 + trunc0(4 * element[0] / max(element[1], 1)), 10)`. The function itself has no lower clamp. `toResultScene()` adds `calcSoldierPoint()` to `calcTimePoint()` before deriving the result grade/medal value. `sendTurnEnd()` appends both array elements, in index order, to its outgoing `vector<int>`.

### Paired-slice address map

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `calcSoldierPoint()` | `0xF608–0xF698` | `0xFFD4–0x10064` |
| Active-state share stored at `sp+0xA0` | `0x2E460–0x2E4C0` | `0x2F40C–0x2F46C` |
| `DamageCalculate()` writes element `[0]` | `0x2EDAC–0x2EE0C` | `0x2FD58–0x2FDB8` |
| `DamageCalculate()` writes element `[1]` | `0x2EE10–0x2EEA0` | `0x2FDBC–0x2FE4C` |
| `GameStart(false)` zeroes both elements | `0x37FA4–0x37FD4` | `0x390F8–0x39128` |
| `toResultScene()` calls/reads result inputs | `0x34BF8–0x34C70` | `0x35CE4–0x35D60` |
| `sendTurnEnd()` appends both elements | `0xCAC60–0xCAC94` | `0xCC828–0xCC85C` |

### Native total-point and result-tier composition

The paired Scene::Game::toResultScene() implementations calculate the time score first, then the soldier score, and combine them with a 32-bit ARM ADD:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| calcTimePoint() call | 0x34BFC | 0x35CE8 |
| calcSoldierPoint() call | 0x34C08 | 0x35CF4 |
| wrapped total time + soldier | 0x34C14 | 0x35D00 |
| wrapped total - 1 | 0x34C18 | 0x35D04 |
| signed divide-by-five sequence | 0x34C20–0x34C30 | 0x35D0C–0x35D1C |
| 3 - quotient | 0x34C34 | 0x35D20 |

The divide-by-five sequence uses the signed magic multiplier 0x66666667, an arithmetic sign correction and a final arithmetic shift. It is equivalent to signed division by five with truncation toward zero. The category expression is:

resultTier = 3 - trunc0(wrap32(wrap32(timePoint + soldierPoint) - 1) / 5)

Both the addition and subtraction are 32-bit wrapping operations. There is no lower or upper clamp on this derived tier. The normal score bands are totals 1–5 → 3, 6–10 → 2, 11–15 → 1, 16–20 → 0, and 21–25 → -1. Signed truncation also matters outside the normal nonnegative score range: -1 / 5 becomes zero, not -1.

When Game +0xA7E4 == 0, toResultScene() stores this tier in the ten-element array at Game +0xA854, indexed by Game +0xA7E0. Other +0xA7E4 values skip that write. The method then switches the process selector to 18 and calls Scene::Result::show() on the embedded Result object at Game +0x24DC, passing time points, soldier points and the derived tier. Result::show() stores these at Result +0xC6C, +0xC70 and +0xC68, respectively. The callee entry is ARMv7 0x538F8 and ARMv6 0x54C70.

### Result time text projection

The raw Game +0xA7FC value is also converted to two integers before Result::show() calls Result::getTimeText(int,int). The caller derives the displayed minute and second components using signed integer arithmetic:

- total minutes = trunc0(raw A7FC / 1800); minute field = total minutes minus 60 times trunc0(total minutes / 60).
- total seconds = trunc0(raw A7FC / 30); second field = total seconds minus 60 times trunc0(total seconds / 60).

These correspond to the ARMv7 magic-divide sequences at toResultScene() 0x34CC4–0x34CF8 and 0x34D00–0x34D50, and the equivalent ARMv6 sequences at 0x35DAC–0x35DE0 and 0x35DE8–0x35E34. Result::show() forwards those two stack arguments to getTimeText() at ARMv7 0x539DC and ARMv6 0x54D50; the paired getTimeText entries are ARMv7 0x50B58 and ARMv6 0x51EB8.

getTimeText() asks Result::getText() for the key kMinutesSeconds, formats the two values independently, and replaces the [min] and [sec] tokens in that localized template. When ipl::Localize::getLocale() returns zero the numeric format is %d; the nonzero branch uses %02d. The CFString objects were read directly from __DATA,__cfstring: ARMv7 kMinutesSeconds 0x101FCC, [min] 0x101FDC, [sec] 0x101FEC, %d 0x101F9C and %02d 0x101FFC; ARMv6 equivalents are 0x103FCC, 0x103FDC, 0x103FEC, 0x103F9C and 0x103FFC. The locale branch is explicit at ARMv7 0x50B84 (zero → %d, nonzero → %02d) and ARMv6 0x51EE4 with the same branch outcome. The numeric projection deliberately does not hard-code localized wording or emulate NSString replacement.

For nonnegative raw time values, this is a wrapping mm:ss display: minutes and seconds are each reduced modulo 60, and hours are not passed to Result::getTimeText(). For example raw A7FC 20,999 yields 11 minutes and 39 seconds; 108,000 yields 00:00 at the one-hour boundary. No clamp is applied to negative raw input; signed division truncates toward zero as in the ARM code.

### Game-owned result-tier history (Game +0xA854[10])

Game::GameC2 zeros the whole ten-word array in the constructor: the fill covers Game +0xA854 through +0xA87B (ARMv7 0x3393C, ARMv6 0x34A28). The array is also part of the fixed outer-suspend prefix, not the process-18 Result tail: elements 37–46 / NSData bytes +0x94..+0xB8 are copied from and restored to Game +0xA854[10] without arithmetic (save V7 0x2C090 / V6 0x2CFD0; restore V7 0x38D2C / V6 0x39EFC).

toResultScene() writes the newly computed result tier to A854[current A7E0] only after checking A7E4 == 0. The mode gate is V7 0x34C80/0x34C84 and V6 0x35D6C/0x35D70; the current stage-index load is V7 0x34C98 / V6 0x35D84; the indexed store is V7 0x34CA4 / V6 0x35D90. This is a per-Story-stage result history. Other modes still calculate and pass the same three Result values but skip this array write. Story launch and progression constrain the stage cursor to 0..9; the portable adapter rejects missing or out-of-range indices rather than permitting an out-of-bounds array write.

Portable ownership is represented by GameEngineState::resultTierHistoryA854. Its zero initialization matches the native Game constructor; GameEngineGlobalsSnapshot copies the entire array, and GameSuspendResultTierHistoryProjection decodes fixed-prefix words 37–46. GameEngineRuntime::restoreResultTierHistoryFromSuspendPayload() restores it losslessly. calcResultPointProjectionAndRecordStoryTier() mirrors only the numeric projection and the conditional Story history write; it does not set process 18, invoke Result::show(), or fabricate a Result scene owner.

The formulas and control flow agree across the universal executable slices. Original executable SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.

**Portable implementation — CI #2722, 2026-12-14:** BattleRoundCalculationResult now retains the exact temporary Sally army bonus used in shared N. The Game-aware applyBattleRoundCasualties(runtime, round, activeStateIndex, sallyMode, bombItem) overload computes both counters from the staged post-round BASE_DATA image before commit, then commits the counter pair together with BASE_DATA soldier and dispatch-pool writes. The active state comes from Game +0xA7E8; element [0] uses the non-allied plus neutral loss delta clipped by the active state's proportional share; element [1] subtracts post-round BASE_DATA losses and, for the selected same-team Sally base only, the surviving ARMY_DATA +0x08 row. Unknown counters, Sally inputs, changed Sally army rows, stale snapshots and invalid indices reject before mutation. GameEngineRuntime::applyBattleRoundCasualties() binds the operation to its owned Game +0xA7E8, BombItemRuntimeState and SallyModeRuntimeState. GameStart(false) initializes both counters to {0,0} while GameStart(true) preserves the suspend-restored values. The existing Game suspend prefix already carries elements 16/17 into BombItemRuntimeState.lossCounters, so no new payload words or format are needed. Regression coverage: 47 BattleRuntime groups and 82 GameEngineRuntime groups; exact-SHA CI #2722 passed Python, native progression and SDL3.

**Remaining boundaries:** full-state captured battle fixtures, exact Game-local MT19937 state/replay, and live Scene::Game/animation/EventCheck callback ownership remain separate requirements. The new transaction consumes a calculated round; it does not claim to implement the full native DamageCalculate or process-9 loop.
