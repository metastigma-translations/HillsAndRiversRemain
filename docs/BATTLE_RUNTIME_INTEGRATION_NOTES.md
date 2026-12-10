# Battle casualty runtime integration

Date: 2026-12-10

Status: implementation contract established; adapter not yet implemented.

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

This adapter must not claim to implement full DamageCalculate. It does not choose attacker/defender anchors, compute N or ratings, consume MT draws, schedule the native RNG stream, update the unresolved Game +0xA808 active-state accumulator, decide battle termination, invoke ArmyInit, or perform capture/Script/EventCheck side effects. These remain separate integration work.

The separate 160-word STATE_DATA suspend adapter remains caller-cursor-only until an actual outer suspend-vector owner is introduced.
