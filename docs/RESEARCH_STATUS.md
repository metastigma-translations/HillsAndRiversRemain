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

**IntroductionText::loadText(int), post-lookup pipeline:** the localized lookup arguments have now been traced in both slices: `%d` decimal key formatting; `NSBundle.mainBundle`; table `Introduction`; the `value:` constant resolves to `kEntryState` (the earlier single-space claim is withdrawn). See `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`. Next trace the returned NSString through splitting, line measurement, font choice, text texture creation, vector ownership and failure/bounds branches, then finish `update/isEnd/draw`. The input integer is passed unchanged by `show(int)` (ARMv7 0x7D864–0x7D8C8; ARMv6 0x7F0EC onward). The supplied `English.lproj/Introduction.strings` plist has 17 numeric keys: 0–9, 29–34, 36. Do not assign stage names from numeric coincidences.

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
