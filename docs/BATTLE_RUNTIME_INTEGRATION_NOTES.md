# Battle casualty runtime integration

Date: 2026-12-10

Status: native-profile round calculation/application, outcome classification, non-settlement transitions, engine-owned settlement planning, both Sally pending branches and their runtime mutation adapters, GameEngine ItemDrop, and ordinary/Sally-zero-pending EventCheck(2,4) continuation are implemented. The live AttackAnimation/Game callback owner and actual audio/UI callback dispatch remain external.
## Owned DamageCalculate inputs — 2026-12-30

`GameEngineRuntime::buildNativeDamageCalculateInputs(baseIndex)` assembles the one-round inputs from the state already owned by the Game runtime:

- Game +0xA7EC entered-state mask and +0xA810 ruin flags are read from `GameEngineState`. Either missing value is a typed failure; the builder never assumes an all-participants mask or clears a ruin flag.
- STATE_DATA +0x3C slots 1, 2 and 3 supply Battle, Offense and Defense counters for each of the four states. Missing counters fail the preflight.
- When Sally mode is active for this battle base, the builder validates the active Game/Sally state, owner/active team indexes and provisional ARMY_DATA row, then obtains the temporary Sally soldier bonus from that row. Non-Sally rounds use zero only after the native mode gate is positively known to be inactive.
- `runNativeDamageCalculateRoundFromOwnedState(baseIndex, slice)` feeds this owned snapshot into the existing transactional round implementation. It does not accept a second caller-authored copy of the same Game/STATE_DATA values.

The Windows/application owner has not yet supplied the real Free Map entered-state mask (+0xA7EC), so this is not yet a live UI-triggered round. That is a startup/participant-state integration gap, not a reason to default the mask or return to broad binary research. The next implementation step is to connect the game's participant/start configuration to the Game-owned mask, then expose a deliberate combat action in the Windows host. It must still be called at the actual battle-round boundary; a UI key must not be presented as native AttackAnimation timing.

Regression `testOwnedBattleInputsDriveDamageCalculateRound` checks the owned mask, four ruin values, all four states' Battle/Offense/Defense counters, a full calculation/application/outcome pass, and the explicit missing-mask failure path.
## Windows Free Map combat control — 2026-12-30

- `hnr_sdl3_free_map_viewer` accepts `--entered-state-mask <decimal|0x00..0x0F>`. The host validates four supported bits and requires State 1 (bit0) as active player; this explicit path supplies the value before `GameApplication::createFromFreeMapFile()` so EventDataInit uses it. Without the option, the application opens a participant setup screen after loading the map, starts at State 1 only, lets keys 2–4 toggle other states, and waits for Enter before writing Game +0xA7EC or calling `RunStartScript`. Process 9 and Script EventCtrl are gated during this screen. The default UI path is suitable for the current Map32 startup path; map sections whose EventDataInit appearance predicates themselves require the mask should use the CLI option so the mask exists before factory initialization.
- Occupied bases with a nonnegative `BASE_DATA +0x1C` marker receive a `BATTLE` ring. Selecting one displays its attacker state, owner state and current soldier slots; it does not try to begin a Sally send from an already engaged base.
- Pressing `R` on a selected battle base advances exactly one portable DamageCalculate round through `runNativeDamageCalculateRoundFromOwnedState()` using the ARMv7 combat profile. This is an explicit Windows-port phase-step control, not a claim that native AttackAnimation timing has been reconstructed or that the round runs each frame. SDL3 spells this keycode `SDLK_R`.
- If the round requires defender-elimination settlement, the selected base is latched as settlement-pending and further `R` actions are blocked. Press `C` to run the existing ordered capture/SetBaseUser pipeline; the attempt is locked after its first mutating stage so ItemDrop or ownership writes cannot be repeated.
- `testFreeMapViewHostAcceptsOnlyFourParticipantBits` checks absent-by-default, explicit mask propagation and rejection of unsupported bits. The GameEngineRuntime regression exercises the owned-state round itself.
- `C` connects the ordinary and Sally-zero-pending capture phases: (optional Sally cleanup) → Windows system `MessageBeep` fallback for Sound(4) → `dispatchBattleCaptureEventCheck24()` (ItemDrop, EventCheck(2,4), marker reset, SetBaseUser preparation) → EventCheck(4,5)/PopupSetIn → SetBaseUser phase two → SetNewHead STATE_DATA writes and optional EventCheck(2,5) → phase-three Field-HQ/ArmySpeed and sorted-base refresh → BGM request queue → EventCheck(2,6) → optional attacker head-base assignment/EventCheck(2,5).
- Sally nonzero-pending transfer follows its distinct owner-handoff + army-transfer path and does not fabricate the ordinary Sound/EventCheck sequence.
- The Windows system beep is a temporary substitute, not the original game's Sound(4) asset. Native BGM track requests are stored in `queuedBgmRequests()` for a future audio backend; the viewer still has no BGM playback backend. The UI does not claim that queued music has played.
- If any stage fails after mutation begins, the base is latched as settlement-attempted and duplicate retry is blocked. This preserves ItemDrop/owner mutations from accidental replay; unresolved mid-sequence failures remain visible in the status text.






Native binary correction (2026-12-12): the Sally nonzero-pending DamageCalculate branch stores 0 to BASE_DATA +0xA0 + 4*activeState, not -1. The portable planner and runtime write now use zero, and both direct and end-to-end transfer tests assert it. Paired ARMv6/ARMv7 evidence is in GAME_SALLY_MODE_LIFECYCLE_AUDIT.md, section 28.


## Engine-owned DamageCalculate round and Map32 capture EventCheck bridge — 2026-12-30

`GameEngineRuntime::runNativeDamageCalculateRound` now composes the existing calculation/application/outcome layers into one caller-driven native round:
- Reads the attacker state from the live battle base's `BASE_DATA +0x1C` marker. It does not accept a second attacker index that could disagree with the owner field.
- Uses the engine-owned Game-local MT stream to call `calculateNativeBattleRound`, then applies both sides through the existing atomic `applyBattleRoundCasualties` transaction.
- If calculation or casualty application fails before commit, restores the pre-round Game RNG snapshot so a rejected portable round does not consume random draws.
- Re-evaluates native coalition totals after application. Attacker elimination clears only `+0x1C`; a continuing battle clears `+0x20` and keeps the marker; defender elimination returns `settlement_required` without changing either settlement field.
- Inputs still supplied by the animation/Game caller are explicit: entered-state mask, four ruin flags, STATE_DATA battle-effect counters, temporary Sally army bonus and ARMv6/ARMv7 calculation profile. The method is a single `DamageCalculate` pass and must be called only at the native `AttackAnimation::isPlayEnd()` boundary, not every rendered frame.

`GameEngineRuntime::dispatchBattleCaptureEventCheck24` now bridges the ordinary capture path:
- Requires the plan's exact `Sound(4) → ItemDrop → EventCheck(2,4) → BASE_DATA +0x1C=-1 → SetBaseUser → EventCheck(2,6)` action prefix and a caller acknowledgement for Sound(4). The bridge itself runs `runNativeItemDrop(baseIndex)`; it no longer accepts an ItemDrop-completed boolean.
- Revalidates the live base, original owner, attacker marker, raw `+0x20`, post-loss outcome, all five soldier slots and four team indices before dispatch.
- Passes the exact pre-reset `BASE_DATA +0x1C` value as `ScriptEventCheckRequest::auxiliaryValue`; it does not normalize or replace it with a default.
- Calls the engine-owned `runScriptEventCheck`. The SDL FreeMapViewHost's existing type-2 predicate uses `evaluateCheckBaseEvent`, so Map32 descriptors use their real grid rectangle and +19 auxiliary filter.
- Accepts only native completion states (`reserved_active`, `queued`, `not_found`, `winner_present`). Queue-full/unknown predicate/unknown winner failures leave `+0x1C` untouched. After EventCheck returns, the existing `prepareBattleCaptureSetBaseUserTransition` prepares SetBaseUser and clears +0x1C at the confirmed point.
- The returned `BattleCaptureEventCheck24Result` contains the exact `NativeItemDropResult`. `success`, `no_reward` and `already_processed` are valid ItemDrop outcomes; raw-table/RNG/mutation failures stop before EventCheck and do not clear +0x1C. ItemGet SE/dialog/Game+0xA880/+0xA884 are returned as presentation requests, not falsely executed by the core.
- Sally nonzero-pending transfer remains a separate terminal branch and is not accepted by this EventCheck bridge. Sally zero-pending cleanup is now accepted only after its ordered cleanup prefix has actually completed; the bridge validates the resulting owner, raw Sally fields, pending value, ArmyInit row and +0x20 before ItemDrop/EventCheck.

## Engine-owned battle settlement plan derivation — 2026-12-30

`GameEngineRuntime::buildNativeBattleSettlementPlan(outcome)` now derives the ordered settlement branch from the engine's owned state instead of asking the caller to supply `IsSallyBase` results, active-state index, pending-send word, provisional army index or attacker main-head base:
- It reads Game +0xA698/+0xA620/+0xA7E8/+0xABB8 through `SallyModeRuntimeState` and `GameEngineState`, the target BASE_DATA owner, both STATE_DATA team indices, the active state's BASE_DATA pending-send word, the selected ARMY_DATA row owner, and the attacker's STATE_DATA +0x04 main-head base.
- The first `IsSallyBase(baseIndex)` predicate keeps its native short-circuit order. Non-Sally/owner-neutral paths do not require Sally army or pending-send inputs. An active Sally mode with unresolved active/team/selected-base data returns a typed error; it never falls through to ordinary capture.
- Sally pending is consumed as a raw signed word. Every nonzero value, including negative values, selects `sally_nonzero_pending_transfer` and its plan excludes ordinary Sound(4), ItemDrop and EventCheck(2,4).
- When pending is exactly zero, the plan performs the second `IsSallyBase` recheck and preserves whether it selects the Sally cleanup prefix before the ordinary capture tail.
- Before reading the pending word, the builder now requires the imported full native BASE_DATA image. `BaseDispatchRuntime` constructor zeros are not treated as proof of a native zero pending word; absence returns `native_base_data_unavailable`.
- Four regression groups cover inactive ordinary capture, negative nonzero Sally transfer (and bypass), zero-pending Sally cleanup plus ordinary capture, and fail-closed handling of unknown Sally/raw BASE_DATA inputs.



## Engine-owned Sally settlement application and zero-pending capture continuation — 2026-12-30

- GameEngineRuntime::applyNativeBattleSallySettlement(plan) now consumes only the two Sally plan branches and delegates to the existing state-validated transfer/cleanup transactions. The caller must complete the plan's optional SetBaseUser(base, activeState) owner transition first; an absent or wrong owner is rejected by the lower-level transaction.
- On both branches, the adapter mirrors the native ArmyInit Game +0xA800 match-index clear only when the owned selector is known and exactly equals plan.currentArmyIndex. An unrelated or unknown selector is not replaced with a default.
- Nonzero pending-send preserves its raw signed word (including negative values), writes it to the active soldier slot then overwrites dispatch from that soldier value, clears pending to zero, applies ArmyInit/raw Game cleanup and clears BASE_DATA +0x20. It bypasses the ordinary Sound(4)/ItemDrop/EventCheck(2,4) sequence and retains the battle attacker marker.
- Zero pending performs ArmyInit/raw Game cleanup and clears +0x20, then the capture bridge recognizes the completed cleanup prefix. It validates the active owner, cleared Sally state, zero pending, reset army row and +0x20 before running native ItemDrop and EventCheck(2,4); only after EventCheck returns does SetBaseUser preparation clear BASE_DATA +0x1C.
- End-to-end GameEngineRuntime groups now exercise inactive ordinary capture, negative nonzero Sally transfer, zero-pending Sally cleanup followed by Map32 Event10, and fail-closed missing-input cases. The native progression target is expected to report 102 GameEngineRuntime groups.
- These are portable runtime mutations/requests. Sound(4), SetBaseUser notifications/PopupSetIn, EventText presentation callbacks and live AttackAnimation scheduling still require their real application owner; no acknowledgement is described as actual dispatch.

Map32 regression coverage uses the real section-33 descriptor fields:
- Base11 grid (4,4) with EventFlag group0 bit0 clear selects Event10 (index10).
- Base15 grid (16,4) with EventFlag group0 bit5 clear selects Event11 (index11).
- Both descriptors require selector4 and auxiliary +19=0. The test passes old marker 0 through unchanged; an old marker value 2 produces `not_found`, then the native ordinary path still clears +0x1C after that completed nonmatching EventCheck.
- Tests also prove that Sound(4) acknowledgement is required before ItemDrop/EventCheck; the integrated ItemDrop fixture returns native `no_reward` after exactly three Game-local Random(255) draws and EventCheck still reserves Event10/11. When ItemDrop prerequisites are unavailable, EventCheck is not run and +0x1C remains intact.
- The standalone ItemDrop suite covers all three short-circuit reward tiers, no reward, pre-existing guard, remote recipient, missing raw snapshots/RNG and full inventory. The full-inventory case proves the adjacent STATE_DATA +0x3C sentinel is preserved.

CI for commit `96b69187ee01aeb6934b6692c2ed4d8c1392cb10` passed: Windows x64/MSVC configure/build, all 5 CTest tests, native progression (`[PASS] 98 GameEngineRuntime test groups`) and Python tests. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52662881047. Windows viewer artifact `18203603071`; PE32+ x86-64 executable 2,975,232 bytes, SHA-256 `a9d4ff548d718998d7292d1e7b5de64a35a2d6a57f2003da0638f5eb362cf94f`. This confirms compilation/tests, not a live playthrough.

**Still open — live engine callback owner:** the repository has no production `Scene::Game`, `Manager`, `AttackAnimation` or concrete `GamePlayProcess9Host::updateCharacter()` implementation. The round method is callable but not yet invoked by a live animation-end callback. Sound(4) is still a caller-owned acknowledgement; ItemDrop's reward/guard/inventory effects now run in the engine, but ItemGet SE/dialog/Game-global presentation requests are not dispatched. SetBaseUser EventCheck/PopupSetIn notifications, SetNewHead, BGM and later capture callbacks also still need their real owners. Do not invent a fake portable callback dispatcher.


## Confirmed existing components

- `core/battle/battle_math.hpp` exposes `resolveCasualtyLossPartnerSelection` and `tryApplyCoalitionLosses`.
- The loss kernel uses a five-slot soldier snapshot (four faction slots plus neutral), four faction dispatch-pool slots, and four pending-send slots.
- Direct same-team partners all contribute to the side total. The entered-state mask selects which same-team partners receive proportional shares. The native casualty-loss partner selection does not use the ruined-state mask or a positive-soldier selection gate.
- The loss kernel debits the same amount from the matching soldier slot and dispatch pool. The native minimum-one fallback restores one anchor soldier when the anchor would reach zero while a coalition member remains; its dispatch value becomes pendingSend + 1.
- A neutral anchor uses soldier slot 4 and does not debit a faction dispatch pool.
- `MapRouteRuntime` already owns `BaseRuntimeState`, `BaseDispatchRuntime`, and `StateDataRuntime`. It exposes access to soldier slots, dispatch pool, pending-send values, and the optional teamIndex values.
- `MapRouteRuntime::handoffArmyToBattle` projects the preceding SetBattle handoff (attacker marker, troop slot and dispatch-pool debit). It is not the later DamageCalculate casualty application.

## Implementation boundary

Add a caller-driven, one-base adapter that:
1. accepts the battle base index, explicit side anchor state (-1 or 0..3), entered-state mask, and already-calculated casualty count;
2. rejects an invalid or unoccupied base and missing teamIndex data instead of guessing;
3. snapshots all five soldier slots and all four faction dispatch/pending-send slots;
4. resolves the native coalition membership using the existing helper and computes side total from the anchor plus every direct same-team partner;
5. runs `tryApplyCoalitionLosses` on a staged copy;
6. commits only changed soldier and dispatch values after every input and output has been validated, leaving pending-send values unchanged.

## Explicit non-goals

This adapter must not claim to implement full DamageCalculate. It does not choose attacker/defender anchors, compute N or ratings, consume MT draws, schedule the native RNG stream, update the now-decoded Game +0xA808 result accumulators (opposing-loss credit and active-state casualties; see `docs/BATTLE_RESOLUTION_NOTES.md`, section 18), decide battle termination, invoke ArmyInit, or perform capture/Script/EventCheck side effects. These remain separate integration work.

The separate 160-word STATE_DATA suspend adapter remains caller-cursor-only until an actual outer suspend-vector owner is introduced.

## Implemented adapter — 2026-12-10

`core/game/battle_runtime.hpp` now implements `applyBattleCasualtiesAtBase` as specified above.

Confirmed behavior of the adapter:
- The side anchor is explicit; attacker/defender selection is not inferred.
- Faction-side coalition membership uses the existing team-index equality resolver; the caller-provided entered mask only selects which same-team partners receive loss shares.
- All five soldier slots and four faction dispatch/pending-send slots are read before mutation. The loss kernel runs against a staged value snapshot.
- Only changed soldier and dispatch slots are committed. Pending-send slots are never written by this adapter.
- Missing team identity, invalid/empty base, invalid anchor/casualty count, unavailable inputs and invalid loss snapshots return a status without partially changing the base.
- Neutral anchor uses soldier slot 4 and does not use or debit a faction dispatch pool.
- The new adapter does not calculate trial count, coefficients, modifiers, percentages or RNG, and does not perform native battle lifecycle/capture side effects.

Five integration groups are in `tests/cpp/test_battle_runtime.cpp`. CI #1415 passed with 232 native test groups and 52 Python tests. The immediately following bounded task is the calculation-only two-sided DamageCalculate pass; the exact boundaries are recorded in `docs/HANDOFF.md`.

## Implemented calculation-only round — 2026-12-10

Added calculateBattleRound to core/game/battle_runtime.hpp.

The caller supplies:
- battle base index and attacker state index;
- entered-state mask and four ruined-state flags;
- each state's Battle/Offense/Defense counters;
- optional Sally temporary army bonus, already gated by the caller;
- explicit ARMv6 or ARMv7 profile;
- the exact caller-owned deterministic engine.

The function reads current MapRouteRuntime base type/owner and five battle-base soldier slots; calculates the shared N, direct coalition totals, participant caps, both GetUnionParam values, side base ratings, native-order item modifiers, integer casualty chances and attacker-then-defender trial loops. It returns all intermediate values and two casualty counts without mutating MapRouteRuntime. It rejects missing team indices and base types outside the extracted GetUpParam table window before consuming RNG.

Four additional test groups exercise both slice profiles, shared N/coalition denominators, the Sally bonus's N-only contribution, the exact 2N engine draw order, invalid-input preflight, and non-mutation. CI #1418 passed 236 native groups and 52 Python tests; test_battle_runtime reports 9 integration groups.

It is not full DamageCalculate/Game integration: it does not own native game flags, derive the Sally predicate, capture the time-based Game MT state/call chronology, apply casualties, update the now-decoded Game +0xA808 result counters, schedule animations or perform Sally/capture/ItemDrop/EventCheck/ArmyInit side effects.

## Next implementation contract — atomic application of both sides

Use the calculation result's pre-round inputs to stage both loss kernels independently from the same initial battle-base state, then commit the combined result only when both sides validate. Require non-overlapping faction slot sets in this first implementation; same-team attacker/defender overlap stays explicitly unsupported. Verify the base, map-wide base type/owner inputs, team indices, battle-base soldiers, dispatch pools and pending-send values have not changed since calculation. Preserve pending-send values and the neutral fifth slot. Do not claim or infer a native write order; the transaction is a portable atomic application boundary for disjoint sides.

## Implemented atomic two-sided casualty transaction — 2026-12-10

Added applyBattleRoundCasualties to core/game/battle_runtime.hpp.

BattleRoundCalculationResult retains:
- target base's five soldier slots;
- target base's four dispatch-pool and four pending-send values;
- all four teamIndex values;
- all 100 base type/owner pairs used to derive GetUpParam.

The application transaction verifies the complete snapshot is still current, including all map-wide type/owner inputs. It also checks the active battle base owner, rejects overlapping attacker/defender faction slot sets, then runs each side's tryApplyCoalitionLosses from a separate copy of the same pre-round state. Only after both results and the disjoint merge validate does it commit changed soldier and dispatch slots. Pending-send values are verified unchanged. Neutral defender slot 4 and the minimum-one fallback are preserved. A stale snapshot, invalid calculation, loss-kernel failure or overlap causes no writes.

The transaction intentionally does not claim native sequential write behavior for overlapping same-team attackers/defenders; those are explicitly unsupported and rejected. It does not update the battle marker, +0x20, or any capture/Sally/animation/script side effects.

Three additional tests cover disjoint dual-side losses, stale-snapshot rejection and overlap rejection. CI #1421 passed 239 native test groups and 52 Python tests; test_battle_runtime reports 12 integration groups.

## Next implementation contract — read-only post-loss outcome classification

Use the active SetBattle attacker marker and current BASE_DATA owner. Recompute the native GetTotalSoldier values from the current five soldier slots: anchor plus all direct same-team partners. Do not use entered-state or ruined-state filters for this total. Return the native branch classification in order: attacker == 0 → attacker eliminated; otherwise defender > 0 → battle continues; otherwise defender eliminated / settlement required. Do not mutate +0x1C/+0x20 or perform Sally/capture/Script/EventCheck side effects. Keep unknown data explicit.

## Implemented read-only post-casualty outcome classifier — 2026-12-10

Added evaluateBattleRoundOutcome to core/game/battle_runtime.hpp.

It requires the target base's active SetBattle attacker marker, a valid owner state (-1 or 0..3), all five soldier slots, and all four known team-index values. It calculates GetTotalSoldier for attacker and defender as the anchor soldier slot plus every direct same-team partner. It intentionally does not use entered-state or ruined-state gates for these totals.

Native branch order:
1. attacker total == 0 → attacker eliminated;
2. otherwise defender total > 0 → battle continues;
3. otherwise defender total == 0 → defender eliminated; settlement is required.

The result includes both totals and classification. It is read-only: it does not clear +0x1C, clear +0x20, transfer ownership or execute Sally/ordinary capture. Neutral defender uses soldier slot 4. Missing marker/team inputs, invalid state and negative/overflowing totals are explicit failures.

Three integration groups in test_battle_runtime.cpp cover attacker-eliminated precedence (including both totals zero), defender-eliminated settlement-required, neutral defender and invalid/missing state. CI #1423 passed 242 native groups and 52 Python tests; test_battle_runtime reports 15 integration groups.

## Next implementation contract — base-only non-settlement outcome flags

Apply only native-confirmed base-field writes after revalidating the read-only result:
- attacker eliminated: BASE_DATA +0x1C = -1;
- battle continues: BASE_DATA +0x20 = 0 while +0x1C remains active;
- defender eliminated: no write; report settlement required.

Do not infer the remaining Game/Army cleanup from the high-level branch description. Sally/ordinary capture remains separate.

## Implemented non-settlement outcome field transition — 2026-12-10

Added two explicit base-field setters in BaseRuntimeState and MapRouteRuntime:
- setBattleAttackerStateIndex(base, -1..3), for the active attacker marker at BASE_DATA +0x1C;
- setRawBattleWord20(base, rawValue), for BASE_DATA +0x20.

Added applyBattleRoundOutcomeBaseFlags(runtime, priorOutcome). It re-runs evaluateBattleRoundOutcome and checks the base index, attacker/defender indices, outcome and both side totals against the supplied result before mutating.

Confirmed writes:
- attacker eliminated: +0x1C = -1; +0x20 and soldier/dispatch fields are left unchanged by this adapter;
- battle continues: +0x20 = 0; +0x1C remains active;
- defender eliminated: return settlement_required and perform no writes.

Four new tests cover attacker failure, continuation, settlement deferral and stale-result rejection. CI #1425 passed 246 native groups and 52 Python tests; test_battle_runtime reports 19 integration groups.

## Next implementation contract — read-only ordered settlement request

Create a bounded action sequence for defender-eliminated outcomes only. Explicit caller inputs must include the first IsSallyBase result, the zero-branch recheck result, active state, raw pending-send word, current owner, current army index and attacker head-base value. Keep the pending test exactly != 0: negative nonzero values enter the transfer branch.

The planner must return the correct order for:
- ordinary capture;
- Sally nonzero pending transfer (including its skip of all ordinary capture events);
- Sally zero pending cleanup followed by ordinary capture;
- zero pending where the second IsSallyBase recheck is false, which goes directly to ordinary capture.

No callback or Game/BASE_DATA write is executed by the planner. Keep raw unknown Game fields identified only by their offsets and values.

## Implemented ordered settlement request planner — 2026-12-10

Added buildBattleSettlementPlan(runtime, outcome, firstIsSallyBaseResult, zeroPendingIsSallyBaseRecheckResult, activeStateIndex, rawPendingSendWord, currentArmyIndex, attackerHeadBaseIndex).

The planner:
- accepts only a current defender-eliminated outcome and re-evaluates it against MapRouteRuntime to reject stale totals/owner/marker;
- accepts the two IsSallyBase branch results explicitly rather than inferring them from a partial Game model;
- preserves raw pending-send != 0 semantics, including negative values;
- emits an ordered action array for ordinary capture, Sally nonzero transfer, Sally zero-pending cleanup then ordinary capture, or failed zero-path recheck then ordinary capture;
- preserves optional SetBaseUser(active) only when owner differs, direct pending→soldier and soldier→dispatch overwrites, pending=0, ArmyInit, raw Game transient resets and +0x20=0;
- emits ordinary sound/ItemDrop/EventCheck/marker clear/SetBaseUser/head-base/EventCheck ordering only on branches that reach ordinary capture;
- invokes no callbacks and mutates no state.

Five new integration groups cover ordinary order, negative nonzero pending transfer and ordinary-event bypass, zero-pending successful/failed recheck branches, head-base conditional, and stale/invalid Game inputs. CI #1427 passed 251 native groups and 52 Python tests; test_battle_runtime reports 24 integration groups.

## Next implementation contract — apply Sally nonzero-pending internal writes

Implement the internal runtime projection for the nonzero transfer branch after the optional SetBaseUser(active) has been completed by its caller. Require current base owner == active state. Validate the plan/current pending and all affected runtime values first; then stage and atomically apply:
- active soldier slot = exact raw pending-send value;
- active dispatch-pool slot = that soldier value (overwrite, not addition);
- pending-send slot = 0;
- ArmyInit partial reset on the supplied 30-row army slot;
- Sally mode byte +0xA698 = 0;
- BASE_DATA +0x20 = 0.

Do not clear stale +0xABB8. Return raw Game +0xA61C=0, +0xA6C8=0 and +0xA6AC=-1 as caller-owned actions; their semantics remain unknown. Do not execute sound, ItemDrop, EventCheck, ordinary capture or further SetBaseUser from this transfer transaction.


## Implemented Sally nonzero-pending internal transfer — 2026-12-10

Added \`applySallyNonzeroPendingSettlementTransfer\` to \`core/game/battle_runtime.hpp\`.

After the caller has completed the optional \`SetBaseUser(active)\` owner transition, this adapter revalidates the settlement plan, owner, attacker marker, Sally mode/base/active/provisional-army identity, raw pending word and army owner. It then projects the exact branch-local runtime writes:
- active soldier slot = the raw pending word, including negative nonzero values;
- matching dispatch pool = the same soldier value by overwrite;
- pending-send slot = 0;
- the supplied army row receives the documented partial \`ArmyInit\` reset of its first three words only;
- Sally mode +0xA698 = 0 and \`BASE_DATA +0x20 = 0\`;
- raw Game fields +0xA61C=0, +0xA6C8=0 and +0xA6AC=-1 are retained as raw projections; +0xABB8 remains unchanged.

The adapter does not invoke ordinary capture callbacks. Its tests verify owner-transition gating, raw negative pending transfer, stale pending rejection and mismatched Sally army rejection. Commit \`7a10c29605fabf332c9ac471fd3f939a202d84f2\` introduced this implementation; that commit's CI #1429 failed and the following compatibility fix \`05ee73e9aa6acfbb17c6d725882eaa5ee96b6697\` passed CI #1430. A new CI run for the subsequent zero-pending implementation is still required.

## Implemented Sally zero-pending cleanup — 2026-12-10

Added \`applySallyZeroPendingSettlementCleanup\`.

This adapter accepts only the planner's \`sally_zero_pending_cleanup_then_capture\` branch with raw pending word exactly zero. After caller-owned \`SetBaseUser(active)\`, it rechecks the owner, active attacker marker, known Sally mode, selected base, active state, provisional army index, actual pending slot and army-row owner. It applies only:
- the existing partial \`ArmyInit\` reset on the supplied army row;
- Sally mode +0xA698 = 0;
- raw Sally settlement projections +0xA61C=0, +0xA6C8=0 and +0xA6AC=-1;
- \`BASE_DATA +0x20 = 0\`.

Because pending is already zero, soldier, dispatch and pending slots are deliberately left unchanged. The provisional army index +0xABB8 is preserved. Ordinary capture remains caller-owned and is not executed by this helper.

Four new integration groups cover successful internal cleanup, missing owner transition, stale nonzero pending after planning, and mismatched Sally army identity. The target now reports 32 BattleRuntime integration groups. CI for the zero-pending implementation is pending; do not treat the prior CI #1430 as verification of commit \`163d9af2ac5a5c5a75060b9854fcaf9df72edf65\`.

## Connected ordinary battle capture to SetBaseUser phase one — 2026-12-10

Added \`prepareBattleCaptureSetBaseUserTransition\` to \`core/game/battle_runtime.hpp\`. The BattleSettlementPlan now captures the five battle-base soldier slots, four STATE_DATA team indices and base type at planning time. The adapter verifies this snapshot and the ordered ordinary-capture action subsequence, including the optional Sally-zero prefix.

The adapter requires an explicit caller acknowledgement that Sound(4), ItemDrop and EventCheck(2,4) have already been dispatched. It then:
- validates the current occupied base, owner, attacker marker, raw +0x20 presence, base type, team-index identity and all five soldier slots;
- for Sally zero-pending, requires active owner already installed, Sally mode/transient fields cleared, pending still zero, ArmyInit's first three words reset, and BASE_DATA +0x20 already zero;
- prepares the existing read-only \`MapRouteRuntime::prepareSetBaseUserTransition(base,attacker)\` token;
- only after successful preparation clears BASE_DATA +0x1C to -1 and returns the SetBaseUser notification requests.

The helper does not dispatch callbacks, apply the owner transition, or run the later EventCheck(2,6)/optional head assignment/EventCheck(2,5). The caller must still execute the returned SetBaseUser EventCheck(4,5) then PopupSetIn requests before calling the existing phase-two apply method. Five new BattleRuntime integration groups bring that target to 37 groups. Implementation commit: \`1cf77ac546d3de7811ffa65797187081c1139f52\`. CI #1435 passed for source commit `1cf77ac546d3de7811ffa65797187081c1139f52`: 264 native test groups (37 BattleRuntime integration groups) and 52 Python tests; both jobs succeeded. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48614122783.

## Connected battle capture through SetBaseUser completion — 2026-12-10

Extended \`core/game/battle_runtime.hpp\` from phase-one preparation through SetBaseUser's existing phase-two and phase-three APIs.

- \`applyBattleCaptureSetBaseUserAfterNotifications\` accepts only the prepared battle token after the caller has confirmed SetBaseUser EventCheck(4,5) and optional PopupSetIn. It rechecks the cleared +0x1C marker and unchanged previous owner/base type before invoking \`applySetBaseUserTransitionAfterNotifications\`.
- After the caller applies the returned SetNewHead STATE_DATA writes and dispatches its optional SetNewHead EventCheck, the existing \`continueSetBaseUserTransitionAfterSetNewHead\` performs Field-HQ/ArmySpeed and returns its BGM request plus the pending sorted-base refresh.
- \`completeBattleCaptureAfterSetBaseUser\` verifies phase-two/phase-three generations and identities, requires acknowledgement if a BGM request is actually required, updates SortedBaseData, then exposes battle EventCheck(2,6).
- \`applyBattleCaptureAttackerHeadBaseAfterEventCheck26\` requires caller acknowledgement of EventCheck(2,6), confirms the attacker's main-head value is still the planned snapshot, applies STATE_DATA +0x04 = captured base only when the plan recorded -1, then returns EventCheck(2,5).

The helper does not dispatch UI/game callbacks. The current native integration tests cover the ordinary capture path through SetBaseUser phase two, phase three, BGM skip/acknowledgement, sorted refresh, EventCheck(2,6), optional attacker head write and EventCheck(2,5). Three groups were added; BattleRuntime now reports 40 groups. Implementation checkpoint: \`f05c99b4f1e59fe5079a704cdb50a294271b2206\`. CI validation has been requested for the current main tree; no passing result is attributed yet.

## Next implementation contract — verify the Sally zero-pending capture path through SetBaseUser phase two/three, then connect the runtime to the game-loop callback owner. The portable core must keep all external EventCheck/PopupSetIn/audio acknowledgements explicit.


## Test-fixture correction before CI rerun — 2026-12-10

CI #1440 compiled the new adapters and failed one integration assertion in the positive phase-two test. The cause was the test's default-unknown Sally mode byte: the existing SetBaseUser owner transition correctly refuses to treat an unknown \`Game +0xA698\` as inactive. The new ordinary-capture fixtures now explicitly seed the known inactive Sally state (\`modeFlag=0\`, active state 2, provisional/teleporter -1), matching existing MapRouteRuntime integration-test conventions. No production validation was relaxed. Corrected test commit: \`52056afd06d79953f8890e1d20a46d4b53d865aa\`. CI rerun is pending.


## Capture continuation fixture team-index correction — 2026-12-10

The second CI rerun still failed at the positive SetBaseUser phase-two assertion. Inspection of the existing Cannon cleanup contract showed that STATE_DATA team indices used by SetBaseUser must be valid faction indices 0..3. The new battle calculation fixtures had used arbitrary team identifiers 9/7 (valid for coalition-equality math tests but not for SetBaseUser Cannon cleanup). The end-to-end capture fixture now uses team indices 0/1 while preserving two distinct coalitions; no battle formula or production behavior changed. The phase-two test assertion also prints the underlying SetBaseUser apply status on failure. Fix commit: \`247e81fa528e018ea36da9ca8ace11cb9c79f756\`. CI #1462 confirmed that raw base type 2 invokes the separate SetBaseUser ArmySpeed refresh, which this Sally test was not intended to exercise. The fixture now uses raw base type 1 and explicitly configures the provisional army slot; this isolates the Sally nonzero branch from the independent type-2 ArmySpeed path. Fix commit: `800dce12fd26c3f74f6335a17a28fc73a1471a56`. CI #1464 then showed the new custom map did not have the battle attacker marker that `makeBattleOutcomeRuntime()` normally seeds through its `handoffArmyToBattle()` setup. The end-to-end fixture now explicitly seeds `battleAttackerStateIndex=2`, matching the confirmed outcome input; no production logic changed. Test correction commit: `a4ad19e900e103fa5cfd7307cb5fd4cde5e79482`. CI #1466 showed the attacker coalition's soldier slots 2 and 3 had also remained zero in the custom fixture, so the outcome correctly classified the attacker as eliminated. The fixture now sets attacker slots 2=17 and 3=5 (slot 4=0), with defender slots 0/1 remaining zero. Test correction commit: `a88c9e99db568c2d3bec22d1a4fc13acae84e707`. CI #1468 passed the new nonzero transfer itself; only its final counter assertion still read type index 2 after the fixture had moved to raw base type 1. Both final expected counter indices are now 1. Test correction commit: `1e476fd32aaf68023a100b7e96aafcac4774f0e2`. CI #1470 passed: 270 native test groups, including 43 BattleRuntime groups, and 52 Python tests; both jobs succeeded. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48621603156.


## Sally zero-pending complete-capture validation — next task

The ordinary capture chain now has passing coverage through SetBaseUser phase two, SetNewHead writes, phase three Field-HQ/ArmySpeed continuation, BGM acknowledgement, SortedBaseData refresh, battle EventCheck(2,6), optional attacker main-head write and EventCheck(2,5). Remaining integration gap: exercise the Sally zero-pending prefix in that same chain. The test must preserve the branch's two owner transitions and their counters/notifications rather than using a direct raw owner setter as a shortcut. Keep each external EventCheck/PopupSetIn/audio acknowledgement explicit.


## Sally SetBaseUser mode-clear ordering correction — 2026-12-10

A source-level trace of \`MapRouteRuntime::setBaseUserOwnerTransitionWithSally\` confirmed that its Sally handoff clears Game +0xA698 after the common owner write and SetBattle attempt, including \`same_owner_no_battle\`. The two battle-runtime Sally helpers are now plan-aware:
- if the settlement plan contains \`SetBaseUser(base, activeState)\`, the helper requires that this owner transition has already run and modeFlag is already 0;
- if the base was already owned by activeState and no SetBaseUser action was planned, modeFlag must remain active until the battle helper performs its own cleanup.

The new test utility runs the real \`setBaseUserOwnerTransitionWithSally\` contract and verifies the expected same-owner SetBattle result plus modeFlag clear, instead of faking the transition with \`setBaseOwnerStateIndex\`. A separate zero-pending test covers the already-active/no-SetBaseUser case and confirms that the internal cleanup itself clears the still-active mode. Source fix: \`bcfa5146c2c627b4e2ae518db2a181505bb0c0c3\`; zero-branch test addition: \`090f86ac10c24919e256c169a672269911144359\`. CI is pending for this combined state.


## Sally stale-pending test expectation correction — 2026-12-10

CI #1452 exposed two assertions that expected \`modeFlag=1\` after a planned \`SetBaseUser(active)\` had already run. The actual owner transition correctly cleared the flag to 0; the stale-pending rejection must preserve that post-transition value, whereas a separate test that deliberately omits the owner transition must preserve the still-active value 1. The four expectations are now aligned with those two different points in the native sequence. No runtime code changed in this test-only correction: \`d34977981c2a77bece15fdc61791304b213d3908\`. CI #1453 passed: 268 native groups (41 BattleRuntime groups) and 52 Python tests.


## Sally zero-pending path through full ordinary capture — verified

Added \`testSallyZeroPendingCompletesBothOwnerTransitionsAndBattleCapture\`. CI #1456 passed on test commit \`0d9e49542f80f1dde709afc00d97e053a198cf25\`: 269 native groups, including 42 BattleRuntime groups, and 52 Python tests. The test proves the complete owner/counter path 0→1→2, Sally mode clear and zero ArmyInit cleanup, then the second SetBaseUser and battle post-capture sequence through EventCheck(2,5).


## Sally zero-pending end-to-end owner/capture test — 2026-12-10

Added \`testSallyZeroPendingCompletesBothOwnerTransitionsAndBattleCapture\`. It initializes a valid Sally army for active state 1, an attacker in state 2 and a base initially owned by state 0. The test drives the real first SetBaseUser phase-two owner/Sally path (0→1, including the same-owner/no-battle Sally handoff and mode clear), its SetNewHead/phase-three/sorted refresh, then zero-pending ArmyInit cleanup, the ordinary capture bridge and second SetBaseUser (1→2). It checks both type-counter debits/credits, both notification barriers, the phase-three/BGM gate, sorted refresh, EventCheck(2,6), conditional attacker head assignment and EventCheck(2,5). Test target count is now 42 BattleRuntime groups. Source test commit: \`0d9e49542f80f1dde709afc00d97e053a198cf25\`. CI #1456 passed: 269 native test groups (42 BattleRuntime) and 52 Python tests; both jobs succeeded. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48619603204.


## Current verified boundary after CI #1456

The Sally zero-pending branch now has one end-to-end portable integration test through both SetBaseUser ownership transitions and the battle capture continuation. It proves state0→state1→state2 owner/counter changes, Sally SetBattle same-owner/no-battle handling and mode clear, zero-pending ArmyInit cleanup, the external pre-capture callback barrier, second SetBaseUser notifications and phase-two/three, BGM skip path, SortedBaseData refresh, EventCheck(2,6), conditional attacker head assignment and EventCheck(2,5).

The test treats callback acknowledgement booleans as caller-provided inputs; it does not dispatch real native sound/UI/event callbacks. Next implementation must locate an actual game-loop callback owner before connecting the portable request objects to live engine calls. Do not invent a callback dispatcher in the portable core.


## Sally nonzero-pending full handoff test — 2026-12-10

Added \`testSallyNonzeroPendingCompletesHandoffAndBypassesCapture\`. It drives the plan's SetBaseUser(active) through the existing notification/phase-two/phase-three path, verifies the Sally SetBattle same-owner/no-battle outcome and owner type-counter transfer, then applies the raw nonzero pending transfer. It checks pending=0, soldier/dispatch overwrite (including a negative raw word), partial ArmyInit, +0x20 clear, preserved +0xABB8 and attacker marker, and verifies that the plan contains no Sound/ItemDrop/EventCheck or second capture transition. The BattleRuntime test target now reports 43 integration groups. Test commit: \`29ecf78d087b42dbe91a65d0234e5786e13f17e3\`. CI #1459 showed the initial test fixture had not zeroed defender soldier slots 0 and 1, so it did not describe an eliminated defender. The fixture now explicitly zeros those two slots in commit `71cd1f2032042578180c5bc78cced029bda4a670`; CI rerun pending.

## Game-loop callback owner investigation — 2026-12-10

The current repository tree at \`17bb72585467703ccac595fd30fd922b5bfac8e9\` is complete (136 entries; recursive tree not truncated). All 20 \`.cpp\` files are under \`tests/cpp/\`; there are no production C++ translation units, no \`src/\`, \`engine/\`, \`runtime/\` or \`game/\` implementation directories, and no Objective-C/Objective-C++ game-source file to modify. The portable core is implemented in headers and tested by those native test binaries.

There are useful native call-graph notes, but they are not source integration points:
- \`GAME_UPDATE_DISPATCH_NOTES.md\` traces \`-[EAGLView drawView]\` → \`Manager::update()\` → current scene virtual update → \`Scene::Game::update()\` → \`GameScene()\`; it also documents EventCtrl/isRun/process gating. It explicitly does not establish a fixed callback frequency.
- \`MAP_EVENT_NOTES.md\` documents \`Scene::Game::EventCheck(int,int,int,int)\` as an adapter to the embedded Script object (+0x04), forwarding all four arguments to Script::EventCheck; it describes search and deferred reservation, not an available C++ implementation to patch.
- \`INPUT_DISPATCH_NOTES.md\` traces Objective-C touch callbacks through EAGLView and Manager into the current scene, again as disassembly documentation.

Therefore live Sound, ItemDrop, EventCheck, PopupSetIn and BGM dispatch cannot be wired from this repository alone. Do not fabricate a portable callback owner. The next required integration input is the actual game/engine source or a binding layer that owns \`Scene::Game\`, Manager/current-scene dispatch and those native callback functions. Until then continue only verifiable portable contracts and native tests; the existing boolean callback acknowledgements must remain documented as caller-provided, not as live engine execution.



## Game-owned ComputerAvoidBomb evacuation — 2026-12-30

`GameEngineRuntime::runNativeComputerAvoidBomb(state,eventHost)` now implements the bounded `ComputerAvoidBomb(state)` substep from the existing ARMv6/ARMv7 trace. It does not pretend to be the complete `ComputerFunc` or automatically run on every process-9 frame.

- The caller-selected state must be in Game +0xA7EC and not ruined in +0xA810. Difficulty comes from Game +0xA7F0; the raw general ID comes from the same owned STATE_DATA +0x14 record used by the game.
- The exact compiled-in 12-row `m_generalDat` raw +0x10 column is used without assigning it a user-facing semantic label: `[3,2,1,4,5,6,0,3,2,1,5,0]`. The step computes `5*d + row[+0x10]`, consumes exactly one Game-local `Random(100)` draw on each reached invocation, and continues the scan only for the native strict comparison `roll < threshold`.
- Bomb-owner states are scanned 0..3. Each one uses its STATE_DATA +0x08 target and +0x3C[7] countdown; only countdown exactly 1 proceeds. The candidate must be an occupied base owned by the selected acting state.
- The army limit and free-slot helpers now follow `docs/ARMY_DATA_NOTES.md`: `GetFreeArmy()` selects the first ARMY_DATA row whose +0x00 owner is -1; `GetArmy(state)` counts only rows whose +0x00 owner matches and whose movement progress +0x1C is nonnegative. An allocated Sally provisional row with +0x1C=-1 is not counted as a moving army.
- The evacuation direction scan preserves numeric order 0..3, native passability, per-owner outgoing reservation, same-owner/IsUnion destination eligibility and squared 10×10 BASE_DATA-index distance. Strictly smaller distance replaces the current best, so earlier directions win ties.
- A successful move initializes the selected ARMY_DATA row (+0x00/+0x04/+0x08/+0x0C), leaves one soldier at the bombed source, pre-debits the source dispatch pool, sets up/reserves the route, calculates chain and army speed, dispatches EventCheck(2,2), then performs SetArmyMove's second dispatch-pool debit and clears pending-send. The duplicate debit is the confirmed ComputerAvoidBomb caller/helper sequence and is intentionally not normalized to the single-debit ComputerSendArmy path.
- Windows viewer input: `1`–`4` select the acting AI state, `A` runs one explicit ComputerAvoidBomb step. Status differentiates a failed native random gate from a passed gate with no eligible evacuation. This is a manual substep control for validation; it is not the native ComputerFunc/updateComputer cadence.
- `testGameEngineComputerAvoidBombMovesBombedBaseAway` uses a seeded Game-local stream and two equidistant neighbors. It checks the exact threshold/roll, direction-0 tie choice, nine-soldier evacuation, ARMY_DATA and reservation writes, the remaining one-soldier garrison, dispatch pool 82 after the two nine-soldier debits, pending-send clear, and exclusion of an inactive Sally row from GetArmy.

Verification: CI [#52818844909](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52818844909) passed on implementation HEAD `f699e531d6b40a38d56589a787223e40ef391e2a`: Python, native progression, Windows/MSVC x64 build and Windows CTest 7/7. Windows viewer artifact [18268298073](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52818844909/artifacts/18268298073) was uploaded.


## Native GetImportantBase / ComputerMoveHead / ComputerFunc prefix — 2026-12-30

`core/game/computer_ai_runtime.hpp` now implements the isolated native `GetImportantBase(state)` score pass. It builds the same `MakeBaseList(state)` owner-equality scan over BASE_DATA indices 0..99 in ascending order, uses `getNativeBaseSolPow()` for candidate and neighbor powers, preserves the exact raw `m_generalDat` +0x0C column and the two static weight tables, computes the native independent signed divisions, and uses strict-greater score replacement so the earliest candidate wins ties. Invalid base types, unknown team/power/passability inputs fail closed rather than becoming zero.

`GameEngineRuntime::runNativeGetImportantBase(state,slice)` obtains General ID, difficulty, and all map/state inputs from the owned runtime. `runNativeComputerMoveHead(state,slice,eventHost)` then follows the confirmed ARMv6/ARMv7 sequence:

1. `MakeBaseList(state)` / `GetImportantBase(state)`.
2. Compare selected base against `STATE_DATA[state] +0x10` (Field-HQ base). If the result is -1 or equals Field-HQ, stop without a main-head write or EventCheck.
3. Otherwise store `STATE_DATA[state] +0x04 = selectedBase` first.
4. Dispatch `EventCheck(2,5,selectedBase,state)` after the store. A later EventCheck failure does not roll back the preceding main-head write, matching the native call order.

`GameEngineRuntime::runNativeComputerFuncHeadAndBomb(state,slice,eventHost)` adds the next caller-visible prefix: after the selected state has passed the entered/non-active/non-ruined checks, compare the live `TurnEndFunc` countdown owner (`turnEndCountdownRuntime_`, Game +0xA744) to `1 + 10*(5 - Game +0xA7F0)`. The exact required values for difficulty 0..4 are `51, 41, 31, 21, 11`. On mismatch, neither MoveHead nor AvoidBomb runs and the Game-local MT snapshot remains unchanged. On match the method invokes `ComputerMoveHead` then `ComputerAvoidBomb` in that order; EventCheck(2,5) reserved by MoveHead does not abort the current ComputerFunc before the Bomb step.

Windows viewer controls: `1`–`4` select the computer state; `M` runs the MoveHead step alone for diagnosis; `A` runs the A744-gated ComputerFunc prefix (MoveHead → AvoidBomb); `B` invokes the Bomb step alone for diagnosis. `A` is an explicit manual validation action, not an automatic updateComputer scheduler or an A744 countdown simulation.

Regression `testNativeGetImportantBaseUsesNativeScoreAndMakeBaseListTieOrder` checks owner-order candidate list, neutral-neighbor score 17/17 and stable first-candidate tie selection, then tests main-head +0x04 write before EventCheck(2,5), and the Field-HQ equality skip. The same test checks the A744 difficulty-2 gate at 31: the matching prefix performs MoveHead followed by one Bomb Random(100) draw; at countdown30 it performs neither call and preserves the full Game-local MT snapshot.

Remaining AI owner boundary: native `updateComputer` still belongs to the absent production GamePlay/process-9 owner. Its outer Script-running/Game +0xA87C guards and entered/non-active/non-ruined state iteration must be called in native order. The full `ComputerFunc` tail after this prefix (`ComputerInroad`, `ComputerSendArmy`, `ComputerRetreat`, per-state `ComputerUseItem`), its no-argument pre-loop item path when Game +0xA850 == -1, and `updateSortedArmyData()` are not yet integrated. Do not equate the manual prefix action with a full automatic computer turn.

Remaining AI integration boundary: this bounded method consumes the current STATE_DATA +0x04 main-head value but does not execute the preceding `ComputerMoveHead`/`MakeBaseList` stage. Its Bomb-target membership scan is equivalent to looking for that one target in the owner-equality list, but the main-head update/EventCheck side effects are still caller-owned. The portable route runtime also has no `updateSortedArmyData()` projection yet; the new ARMY_DATA route is committed and available by slot, but native sorted draw-order parity remains open. Wire the native outer `updateComputer`/`ComputerFunc` scheduling, its `Game +0xA744 == 1 + 10*(5-difficulty)` optional head/avoid gate, script/process/A87C guards and the preceding `ComputerMoveHead` before enabling this automatically. `ComputerInroad`, `ComputerSendArmy` and `ComputerRetreat` still depend on their separate GetBaseSolPow/GetImportantBase score paths; do not substitute a generic strategy score or run this single substep as a whole AI turn.

## Current verified portable battle status — 2026-12-10

CI #1470 passed at source/test commit \`1e476fd32aaf68023a100b7e96aafcac4774f0e2\`: 270 native test groups, including 43 BattleRuntime integration groups, and 52 Python tests; both jobs succeeded. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48621603156.

Both Sally branches are now covered end-to-end through their distinct native sequence:
- zero pending: first SetBaseUser owner transition when required, Sally same-owner/no-battle handoff and mode clear, zero ArmyInit cleanup, ordinary capture callbacks as caller acknowledgements, second SetBaseUser transition, SetNewHead/phase-three/BGM/sorted refresh, EventCheck(2,6), optional main-head update and EventCheck(2,5);
- nonzero pending: first SetBaseUser and Sally handoff, phase-three/sorted refresh, exact pending transfer into soldier/dispatch (negative raw value included), partial ArmyInit and state cleanup, with ordinary capture callbacks and second SetBaseUser explicitly absent.

Live engine callback execution is still not implemented because no production game-loop/Scene::Game source or binding owner exists in this repository. Do not reinterpret the portable test acknowledgement booleans as proof of engine dispatch.

## Selector-3 presentation owner recheck — confirmed Open — 2026-12-12

A follow-up inspection for selector-3 effects confirms the existing game-loop callback boundary recorded above remains unchanged. In the current production tree:
- `GameEngineHost` is an injected abstract interface; it provides EventCtrl/script services, optional initial data snapshots and scene drawing, but no AttackAnimationList, SetArmyAnim or SetBattle entry points.
- `GamePlayProcess9Host::updateCharacter()` is one abstract call for the native BattleFunc/AttackAnimation portion, not an exposed sub-operation or concrete owner.
- `GameEngineScene` only forwards update/draw; `GameApplication` receives the host by reference; SDL3 platform services handle platform events/input/surface rather than native game presentation.
- Concrete GameEngine/GamePlay implementations are recording fakes in `tests/cpp`; no production Scene::Game/Game binding or animation-list owner is present.

Therefore the selector-3 request objects are portable projections only. Do not synthesize a portable presentation dispatcher or equate BASE_DATA +0x1C marker clearing with AttackAnimationList::erase_key. Actual Game/Scene source or its binding layer is required before this boundary can be integrated.



## Implemented native Game +0xA808 battle-result counters — 2026-12-14

The two Game +0xA808 result words are now part of the portable two-sided battle casualty transaction.

- BattleRoundCalculationResult retains temporarySallyArmyBonus, the exact provisional-ARMY_DATA contribution used in shared N.
- The Game-aware applyBattleRoundCasualties() overload takes the active state, Sally projection and BombItemRuntimeState. It stages both side losses from one pre-round snapshot, computes the counter deltas from the combined post-round BASE_DATA image, and commits counters only after all soldier/dispatch writes succeed. A counter-owner rejection rolls the staged map writes back.
- Element [0] is min(opposingCoalitionLosses, activeStateShare). Opposing losses are summed from faction slots outside the active state's team plus neutral slot 4; the share is calculated only if active state belongs to one side and that side total is positive.
- Element [1] is pre-round temporary active soldiers minus post-round active BASE_DATA soldiers, with the remaining provisional Sally ARMY_DATA +0x08 count subtracted only on the selected same-team Sally base.
- The provisional Sally row must still match the value stored in the calculation result. Missing counters, mode state, active state or ArmyData are rejected rather than defaulted.
- GameEngineRuntime::applyBattleRoundCasualties() obtains active state from Game +0xA7E8 and uses its engine-owned BombItem/Sally state. GameStart(false) resets both counters to zero; GameStart(true) preserves values restored by suspend.
- The existing suspend prefix stores Game +0xA808[0] and [1] as vector elements 16 and 17 and restores them into BombItemRuntimeState.lossCounters; no new codec layout is needed.

Three new BattleRuntime tests cover normal counter deltas, Sally's surviving army subtraction and atomic rejection of unknown/stale raw inputs. The target now reports 47 BattleRuntime integration groups. CI #2721 passed the implementation tests and CI #2722 passed the follow-up GameStart lifecycle change (Python, native and SDL3).

The next unresolved work is not the arithmetic: it is full-state captured battle fixtures, exact Game-local RNG chronology/replay, and the live Scene::Game callback owner. The portable round method consumes a precomputed BattleRoundCalculationResult; it does not claim to replace the entire native DamageCalculate or process-9 loop.
