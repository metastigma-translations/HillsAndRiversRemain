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

Touch paths and the post-release update integrator are now traced in both ARM slices. `touchBegin` sets +0x60=0/+0x6C=1; `touchCancel` sets +0x70=5, clears +0x6D/+0x6C and sets +0x74=-1. `touchEnd` clears +0x6C; if abs(+0x64)>1 it sets +0x6D=1, copies +0x64 to +0x60 and clears +0x64; otherwise it sets +0x70=5/+0x6D=0. The double-tap path is strict elapsed(+0x74) < getDoubleTapDuration(), then disables +0x74 and calls doubleTapEnd; the latter still requires a previously saved Skip bit. `touchMove` reads only the first current/previous pair, stores previousY-currentY in +0x64 and applies new +0x5C=old+currentY-previousY. Its lower acceptance bound is 36-abs(21*(N+1)); it selects edge 320/290 via +0x78; negative touch delta is clamped only below -10; |delta|<1 is cleared; positive delta has no +10 cap. `update()` skips integration while +0x6C is active; otherwise it applies candidateOffset=oldOffset-(+0x60). A negative +0x60 step sets the one-way +0x78 latch; after that the upper edge is 290, and candidate offsets above the edge are clamped for negative steps. With +0x6D set, +0x60 is adjusted asymmetrically around 1.0 using +/- candidateOffset; when its crossing condition is met, +0x6D/+0x60 reset and +0x70 becomes 4. +0x70 counts down on later updates and sets +0x60=1.0 when it reaches zero, after which the offset advances by one per eligible update. Important correction: +0x78 is set by the **negative sign of +0x60**, not by crossing the candidate-offset threshold; the ARMv7 compare flags for candidate/edge are overwritten by the subsequent step/zero compare before the conditional store. Full branch/address detail is in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md` (technical checkpoint commits d4b24eb and d451129). The IntroductionText constructor/destructor and texture release path are now confirmed in both ARM slices: per-line vector of shared_ptr<Texture> at +0x04, embedded gradation Texture at +0x10, initial state/offset values, normal destruction order Texture(+0x10) → vector(+0x04) → Base, SjLj cleanup branches, and Texture::dispose glDeleteTextures-if-nonzero then ID=0. Exact PCs and the ARMv6 +0x74 constructor-store correction are in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`. The embedded gradation Texture path is now traced in both ARM slices. `loadGradationBoard()` at ARMv7 0x7CB7C / ARMv6 0x7E3E0 lazily loads the CFString resource `gradationboard.png` only when the GL id at IntroductionText +0x10 is zero; `show()` calls it after `loadText()` (V7 0x7D8D4; V6 0x7F15C). `Texture::load` reads via `File::readAllFileBundle`; the UIImage upload helper sets GL_TEXTURE_WRAP_S/T to GL_CLAMP_TO_EDGE; `drawGradationBoard()` explicitly applies GL_LINEAR and draws at 0,0 over 320×480. The two reduced ZIPs both have 348 members and neither contains the PNG, so its alpha/pixels remain unknown. Text raster textures use a separate createTextTexture route; do not generalize the UIImage wrap result to them. See `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`, checkpoint commit d116375. Still open: exact gradation PNG alpha/pixels, text baseline/wrap and text-texture wrap S/T, and remaining ARMv6 VFP detail. Next inspect the text rasterizer's measured dimensions, draw y/baseline and its own upload wrap state.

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


## IntroductionText update integrator checkpoint — 2026-12-09

Technical analysis: `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`, commits `d4b24eb6ed0de8df7db40be449f69cf6ec45158a` and correction `d451129d233801973adfb16a3db237710d510036`. ARMv7/ARMv6 update entries are 0x7CDD0/0x7E640. The `+0x78` correction is explicit: the VFP condition flags from candidate-vs-edge are overwritten by the following compare of old +0x60 against zero; the conditional store therefore sets +0x78 only for a negative step. The new technical note contains equations, strict/equal comparisons and paired instruction intervals. Next: IntroductionText constructor/destructor member ownership and gradation texture cleanup.


## IntroductionText constructor/destructor checkpoint — 2026-12-09

Technical note commits: `78091ac26ec3e54e4d3eb3ce830a3870752b8fa2` and ARMv6 address correction `04f939a591303a9e8ba0bbc22c302de073062848`. Confirmed constructor at ARMv7 0x7D254 / ARMv6 0x7EADC. It initializes the empty per-line shared_ptr vector at +0x04, constructs an embedded Texture at +0x10, initializes selected index/counters, offset +0x5C=320, step +0x60=1.0, and all touch/latch bytes to zero. Destructor D2 normal order: embedded Texture(+0x10), vector(+0x04), Base; D0 additionally operator-deletes the object. Texture::dispose deletes one GL name only when Texture +0 is nonzero and then clears it. Vector shared_ptr destruction releases owners; final GL deletion depends on last strong reference. Exception landing paths are recorded as state-controlled cleanup and rethrow, without over-interpreting their internal state numbers.

**Next:** trace IntroductionText's embedded gradation Texture load/creation and drawing consumers in both slices; identify the asset name from code/resource references and determine whether any extra shared owner exists. Then revisit text baseline/wrap S/T with native call sites and available assets.


## IntroductionText gradation texture checkpoint — 2026-12-09

Technical note commit: `d1163754e40d5f64bb2ce0d3ba2141793486b196`. Confirmed resource `gradationboard.png` via CFString objects at ARMv7 0x10248C and ARMv6 0x10448C, each pointing to a 18-byte cstring in the corresponding __cstring section. `loadGradationBoard` is lazy on GL id zero; `show()` calls it after `loadText`. Bundle load goes through File::readAllFileBundle; UIImage upload sets CLAMP_TO_EDGE on S/T; `drawGradationBoard` sets min/mag GL_LINEAR and draws 320×480. The PNG is absent from both supplied 348-member reduced ZIPs, so visual/alpha details remain Open. The UIImage upload parameter passed as 0x2601 is not consumed by createTextureFromImage; min/mag here are applied by the draw call, not by guessing from that argument.
