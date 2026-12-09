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

**IntroductionText::loadText/draw path:** every line uses `createTextPtr(line,16,1,rgb)`; 16 becomes `UIFont.systemFontOfSize(16)`. Mode 1 horizontally centers text using `abs(allocatedWidth-measuredWidth)/2`; mode 2 uses the full remainder (right alignment); other modes use offset 0. The raster helper independently rounds width/height to 32/64/128/256/512/1024, allocates a zeroed RGBA buffer, creates an 8-bit DeviceRGB context and uploads RGBA/UNSIGNED_BYTE via `glTexImage2D`. At draw time, `IntroductionText::drawText` binds each line texture and calls `Texture::filter(0x2601)` (`GL_LINEAR`) before `Texture::draw(float,float)`. `Texture::filter` sets both MAG and MIN filters to the supplied value. The draw method uses logical dimensions at Texture +0x2C/+0x30. `IntroductionText::draw` orders background fill → text lines → full-screen gradation board; the board is separately bound/filtered linearly and drawn 320×480. ARMv6/ARMv7 calls and mode formulas are in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`. RGB conversion is now confirmed in both ARM slices: `ipl::Rgb` +0/+4/+8 are signed 32-bit red/green/blue components, each converted to float and divided by 255.0; alpha is fixed at 1.0; Objective-C `colorWithRed:green:blue:alpha:` then `set` applies the fill color before NSString drawing. Actual RGB object source/values and factory receiver class remain open. Other open areas: complete ARMv6 float-placement parity, text wrapping/baseline, wrap S/T state, gradation asset identity/alpha, and IntroductionText update/scroll/touch skip behavior. Next trace `update/isEnd/touch skip` and RGB/texture lifetime.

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
