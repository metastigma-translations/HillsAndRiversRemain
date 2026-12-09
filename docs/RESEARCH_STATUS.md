# Research status

Last updated: 2026-12-09

## Research-only progress

**Documented reverse-engineering coverage: approximately 70%.** This is a qualitative research estimate based on the breadth of native/data paths already documented and the remaining identified research areas. It is not a playability, port-completion, or platform-build percentage.

**Portable runtime / playable build:** not measured by this research percentage. The full game-state simulation, integrated rendering/UI, desktop shell, and Android shell have not been implemented.

## Confirmed

- Source archive identity and hashes are recorded in `docs/SOURCE_MATERIALS.md`; the supplied universal executable has ARMv6 and ARMv7 slices.
- YAS, indexed DAT containers, Free Map records, event-section framing, and the Script command dispatch table are documented. The event corpus currently has 66 terminating sections, 548 descriptors, and 12,955 nested command records; twelve mode-3/control-7-or-11 sections remain in the native non-advancing prefix loop.
- Native event handlers, condition categories, event scheduling, timer events, EventFlag storage/operations, and Script suspend serialization/replay behavior have dedicated technical notes.
- Story Result → next-map → type-0 initialization → Introduction → stage animation → deferred type-1 release ordering is documented in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`. This was previously written into the repository by the assistant in commit `6569d48`; it is assistant-authored research, not a user-provided finding.
- ARMv6/ARMv7 process-18 Result restore and Script scheduling are documented. The earlier claims that process18 suppresses EventCtrl and that Script overlays draw over Result were corrected: GameScene calls EventCtrl in process18, while Game::draw's process18 branch bypasses Script::DrawEventCtrl.
- The C++ reference/test set has 71 native test groups: 41 progression/resource, 19 battle, 6 MT19937, and 5 EventFlag. These isolated references are not an integrated simulation.

## Active investigation

**IntroductionText load/draw/update:** per line uses `createTextPtr(line,16,1,rgb)`: 16 becomes `UIFont.systemFontOfSize(16)`, mode1 centers via `abs(allocatedWidth-measuredWidth)/2` (mode2 right-aligns; other modes left). Text raster is power-of-two RGBA in zeroed 8-bit DeviceRGB context, GL_RGBA/UNSIGNED_BYTE; min/mag GL_LINEAR at draw. RGB +0/+4/+8 are signed 32-bit red/green/blue converted to float /255.0; alpha 1.0; Objective-C `colorWithRed:green:blue:alpha:` then `set` applies the fill.

Scroll completion is now traced: `isEnd()` returns byte +0x7A. `update()` computes strict bound `scrollOffset(+0x5C) < -21×(lineCount+1)`; crossing sets latch +0x79. On the following update +0x79 sets +0x7A, persists `SaveData::Skip[+0x58]` once and enables Manager multi-tap. `doubleTapEnd` has a separate gate: it only sets +0x7A if that skip entry is already true.

Touch paths now partly confirmed: `touchBegin` sets +0x60=0 and +0x6C=1; `touchCancel` sets +0x70=5, clears +0x6D/+0x6C and sets +0x74=-1. `touchEnd` clears +0x6C; if abs(+0x64)>1 it sets +0x6D=1, copies +0x64 to +0x60 and clears +0x64; otherwise it sets +0x70=5/+0x6D=0. Its double-tap path is strict elapsed(+0x74) < getDoubleTapDuration(), then +0x74=-1 and doubleTapEnd; the latter still requires a previously saved Skip bit. `touchMove` now has a confirmed delta and clamp trace: it reads only the first current/previous pair, stores `previousY-currentY` in +0x64, applies `new +0x5C = old + currentY-previousY`, applies a strict lower acceptance bound `36-abs(21*(N+1))`, selects upper bound 320 or 290 from +0x78, clamps only negative delta below -10, and clears |delta|<1. The positive delta is not capped at +10. See exact ARMv7/ARMv6 PCs in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`. Still open: the complete `update()` transform of +0x60/+0x70 after release, +0x78 latch transition in the integrator, exact ARMv6 float placement, text baseline/wrap, wrap S/T, gradation asset/alpha and object teardown. Next resolve the update integrator.

## Open / not yet proven

- The sequential Story loader stall for map.dat sections 6–9 (mode 3, control 7/11) remains unresolved; preserve bounded validation and do not patch around it without new native/runtime evidence.
- A live original-process Game-local MT19937 seed/state/output capture is still required for exact battle replay.
- Exact drawView callback frequency and wall-clock meaning of update-pass counters are not established globally.
- Full-state captured battle fixtures, exhaustive Sally invalidation proof, remaining turn/event paths, and portions of child-control visual behavior remain open.
- No integrated full-game runtime, desktop build, Android build, or playable parity release exists.

## Navigation

- Mandatory workflow: `docs/WORKING_RULES.md`
- Single next action: `docs/HANDOFF.md`
- Detailed evidence: `docs/PROJECT_STATUS.md`, `docs/ROADMAP.md`, and the subsystem notes linked there
- Session entry: `START_HERE__SOURCE_ARCHIVE_AND_SESSION_HANDOFF.md`
