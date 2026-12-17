# Mandatory research and checkpoint workflow

This file is mandatory for every analysis, reverse-engineering, implementation, and resumed session in this repository.

## Mandatory working rule

> **Analyze → save the first confirmed fact → commit → verify → continue.**
>
> A commit is a checkpoint, **not** a stopping point. After every verified commit, continue the next analysis step automatically. Do not wait for approval or for the user to say “ok”.

1. Start by reading the current handoff/status, checking `main`, and resuming from the next recorded action.
2. The moment the **first independently confirmed fact** is found, document it immediately in the relevant technical document, update `docs/RESEARCH_STATUS.md` and `docs/HANDOFF.md`, then commit. Do not collect several findings before saving.
3. Verify the commit SHA and that `main` points to it. Record the SHA and next action.
4. **Immediately continue analysis after verification.** Repeat the same cycle for each new confirmed fact. Never stop just because a commit was made; never ask whether to continue.
5. Stop only when a real user decision/question or missing input is required, a genuine technical/access/tool blocker prevents further proof, or the user explicitly says to stop. Save confirmed work before raising a blocker.
6. Label evidence **Confirmed / Inferred / Open** and preserve exact addresses, bytes, offsets, call chains, sources, negative results, and corrections. Never present an inference as proof.
7. Keep the handoff and progress percentage current. The percentage measures documented research only unless explicitly stated otherwise; it is not a playability measure.

## Scope guard — explicit owner direction controls

- `docs/HANDOFF.md` selects exactly one active workstream. Follow that workstream; do not create parallel task queues.
- **Current owner direction (2026-12-17): prioritize reverse-engineering the original game binary.** This explicit direction supersedes the older implementation-first default until the project owner changes it.
- Do not switch back to portable feature implementation, renderer/platform work, CI housekeeping, or progress-report-only activity while this reverse-engineering priority is active.
- Implementation or analysis tooling is allowed only when it is strictly necessary to obtain, validate, or preserve native evidence. It must not replace the reverse-engineering deliverable.
- Focus on native behavior that blocks accurate runtime integration: exact ARMv6/ARMv7 callers, branch gates, argument sources, state ownership, ordering, resource inputs, and negative callsite results. Reuse confirmed notes; do not repeat closed audits.
- Reopen only the smallest native caller/data path needed to resolve a concrete blocker. Keep unrelated adjacent questions in Open/backlog.
- Never freeze a research-progress estimate without the project owner's explicit approval. The former approximately 70% figure was an assistant-imposed snapshot and must not be treated as a permanent baseline.
- Keep the research denominator tied to the finite Stage 0–3 workstreams already present in the roadmap; newly discovered adjacent questions belong in Open/backlog and must not silently expand that denominator.
- Recalculate the research estimate at verified checkpoints from the same pre-existing milestone set. Show the basis (completed / partial / open milestones) and the date; do not carry a stale percentage forward or replace it with an unsupported guess.
- Report research progress separately from implementation artifacts, runtime integration, and playable-port readiness. Research/documentation commits do not increase playable-port readiness.

**This workflow is mandatory for every analysis and implementation session.**

## Repository-specific file roles

- `docs/WORKING_RULES.md` — this mandatory workflow. Read it before doing any work.
- `docs/RESEARCH_STATUS.md` — concise current research status, completed/active/open areas, blockers, and research-only percentage.
- `docs/HANDOFF.md` — the single next bounded action, evidence already established, last verified commit, and exact resume point.
- `docs/PROJECT_STATUS.md` — detailed project and technical status; retain its existing subsystem evidence.
- `docs/ROADMAP.md` — stages and ordered technical milestones.
- `START_HERE__SOURCE_ARCHIVE_AND_SESSION_HANDOFF.md` — compatibility/start entry point. It must link to the files above and must not contradict the current handoff.

The concise status/handoff files are navigation and current-state records, not replacements for the detailed technical notes. Do not duplicate long technical analyses into them.

## Evidence and correction discipline

- The executable/archive is the authority for native behavior. A statement in an earlier assistant message or an existing document is a lead to verify, not proof by itself.
- Check both ARMv6 and ARMv7 when both slices exist. Record architecture-specific differences instead of smoothing them over.
- Keep facts, inferences, and unknowns visibly separate.
- A correction must explicitly identify the prior false statement, state the corrected behavior, and link the technical evidence. Do not leave contradictory old wording active elsewhere in the handoff/status.
- Do not claim a live playthrough, runtime capture, user-visible result, wall-clock duration, or parity unless that evidence was actually obtained.
- A green CI run validates only the tests that ran; it does not prove unrelated native behavior.
- Do not stop after a documentation or code commit. Verify the new main HEAD, then continue the next bounded task immediately.
- Never ask the user to repeat information already present in repository files or the existing archive/Library. Ask only when a genuine missing input or user decision blocks proof.
- Preserve all source resources and unknown binary fields. Do not quietly patch around a native parser/data discrepancy.
