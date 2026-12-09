# YAS format — recovered container and texture-record layout

Status: the container sections, fixed-width texture records, draw rectangle, source rectangle, and flip/modulation behavior are recovered from the original ARMv6/ARMv7 code. Several fields are deliberately left unknown because the relevant draw path does not read them.

## Native code evidence

| Method | ARMv7 address | ARMv6 address | Use |
|---|---:|---:|---|
| yas::Animation::open(char const*) | 0x78804 | 0x7a05c | Loads the named resource buffer |
| yas::Animation::loadTexture(ipl::Texture*) | 0x78eb8 | 0x7a710 | Parses YAS tables and frame records |
| yas::Animation::update() | 0x786e8 | 0x79f4c | Advances the current frame using its duration |
| yas::Animation::draw() const | 0x7932c | 0x7ab80 | Resolves frame texture indices and builds draw/UV state |
| ipl::Texture::coord(float,float,float,float) const | 0x5876c | 0x59ce0 | Stores UV rectangle corners |
| ipl::Texture::draw(float,float,float,float) const | 0x589a0 | 0x59f1c | Draws the textured quad and applies UV flips |

The ARMv6 and ARMv7 Animation::draw implementations read the same texture-record offsets and use the same structure.

## 32-byte header

All fields are little-endian uint32 values.

| Offset | Field | Observed / meaning |
|---|---|---|
| 0x00 | signature | ASCII YAS followed by NUL |
| 0x04 | version_field | 1 in all 87 supplied files |
| 0x08 | unknown_header_word | 0 in all 87 files; meaning unknown |
| 0x0C | frame_count | Number of variable-length frame records |
| 0x10 | sections_offset | First table offset; 0x20 in all supplied files |
| 0x14 | name_table_bytes | Size of the 32-byte texture-name slot table |
| 0x18 | texture_table_bytes | Size of the 32-byte texture-record table |
| 0x1C | frame_data_bytes | Size of the variable-length frame-record area |

Boundary invariant:
sections_offset + name_table_bytes + texture_table_bytes + frame_data_bytes == file_size

It holds exactly for all 87 supplied files. No trailing data or unexplained gap exists.

## Section 1 — texture-name slots

Starts at sections_offset. Every slot is exactly 32 bytes and contains a NUL-terminated ASCII resource name, zero-padded to the end of the slot.

- name_table_bytes is a multiple of 32.
- Slot index 0 is empty in all 87 files. Do not remove it.
- Other slots contain names such as heisi_s_attack.png, stage01_01.png, and title-screen PNG names.
- Total in the supplied archive: 214 slots.

## Section 2 — 32-byte texture records

Begins immediately after the name-slot table. The first uint32 is an index into Section 1. The native loader uses it to obtain the PNG name for the texture-loading path.

Animation::draw accesses the following fields:

| Offset | Type | Field / meaning | Evidence |
|---|---|---|---|
| 0x00 | u32 LE | name_slot | Used as index into the name table |
| 0x04 | s16 LE | draw_x | Local destination rectangle |
| 0x06 | s16 LE | draw_y | Local destination rectangle |
| 0x08 | u16 LE | Unknown | 70 values in sample; not read by Animation::draw |
| 0x0A | u16 LE | Unknown | Zero in all 11,878 records |
| 0x0C | s16 LE | draw_width | Local destination rectangle |
| 0x0E | s16 LE | draw_height | Local destination rectangle |
| 0x10 | s16 LE | source_x | Source coordinate in texture pixels |
| 0x12 | s16 LE | source_y | Source coordinate in texture pixels |
| 0x14 | s16 LE | source_width_signed | Absolute value is source width; sign controls horizontal flip |
| 0x16 | s16 LE | source_height_signed | Absolute value is source height; sign controls vertical flip |
| 0x18 | u16 LE | Unknown | Zero in all 11,878 records |
| 0x1A | u16 LE | Unknown | Zero in all 11,878 records |
| 0x1C–0x1E | 3 bytes | Opaque triplet | Not read by Animation::draw |
| 0x1F | u8 | draw_modulation_byte | Copied into all 16 RGBA vertex components |

### Destination and source rectangles

The destination rectangle is local to the animation:
(draw_x, draw_y, draw_width, draw_height)

The animation position and optional clipping/range-check path are applied around it before the native Texture::draw call.

The source rectangle is measured in texture pixels:
- left = source_x
- top = source_y
- width = abs(source_width_signed)
- height = abs(source_height_signed)

Animation::draw normalizes these coordinates against the loaded texture dimensions and passes the four UV corners to Texture::coord:
- u0 = source_x / texture_width
- v0 = source_y / texture_height
- u1 = (source_x + abs(source_width_signed)) / texture_width
- v1 = (source_y + abs(source_height_signed)) / texture_height

The sign is significant:
- Negative source_width_signed forces horizontal UV flipping. For nonnegative width, the animation-level horizontal flip flag is used.
- The high bit of the source-height word is copied into the texture vertical-flip flag.
- Texture::draw swaps the corresponding U/V corner pairs when those flags are set.

The parser therefore retains signed source width and height instead of storing only absolute dimensions.

### RGBA modulation

At ARMv7 Animation::draw address 0x793f4, the byte at record offset 0x1F is loaded, duplicated into all 16 bytes of a four-vertex/four-component color array, and passed to glColorPointer(4, GL_UNSIGNED_BYTE, 0, ...).

This is a uniform RGBA modulation value for the quad, not an alpha-only field. The three preceding bytes at 0x1C–0x1E are not consumed by this draw path and remain opaque.

### Unknown fields and sample distribution

Across all 11,878 records:
- unknown_u16_08 has 70 distinct values. The observed draw path does not read it; do not guess that it is a layer or blend mode.
- unknown_u16_0a, unknown_u16_18, and unknown_u16_1a are zero in every record.
- Bytes 0x1C–0x1E are equal within each record: (0xF8,0xF8,0xF8) in 10,897 records, (0xFF,0xFF,0xFF) in 894, and (0,0,0) in 87.
- 619 records have negative source width; 219 have negative source height.

All unknown bytes remain preserved in tools/inspect_yas.py.

## Section 3 — variable-length frame records

Begins immediately after the texture table. The loader consumes exactly frame_count records:

| Relative offset | Width | Interpretation |
|---|---:|---|
| +0x00 | signed int8 | duration_ticks |
| +0x01..+0x03 | 3 bytes | Unknown; preserved |
| +0x04 | signed int8 | Number of texture-record indices |
| +0x05..+0x07 | 3 bytes | Unknown; preserved |
| +0x08 | count × uint32 LE | Indices into Section 2 |

Record size = 8 + 4 * texture_ref_count.

The native loader allocates an internal 12-byte descriptor per frame containing duration, reference count, and a pointer to the copied uint32 index array. Animation::update increments elapsed time, compares it with the duration, and advances when the duration has elapsed. The draw path uses the uint32 values as indices into the texture table.

All 5,269 frame records in the supplied archive have duration 1. This is an observation about this archive, not a parser assumption.

## Validation across the supplied archive

| Measurement | Result |
|---|---:|
| YAS files parsed | 87 / 87 |
| Total frames | 5,269 |
| Texture-name slots | 214 |
| Texture records | 11,878 |
| Frame-to-texture-record references | 72,100 |
| Distinct frame durations | 1 (all are 1) |
| Maximum frames in one file | 938 |
| Maximum texture references in one frame | 83 |
| Section-boundary failures | 0 |
| Invalid texture-name references | 0 |
| Invalid frame texture-record references | 0 |
| Unconsumed frame-data bytes | 0 |

## Cross-check against available PNG dimensions

The trimmed archive includes 13 PNG files referenced by YAS records. Across 9,084 texture records referencing those included images, every source rectangle lies within the PNG dimensions.

Another 57 distinct referenced PNG names are not present in the trimmed archive (2,794 texture records). This prevents visual cross-checking for those entries but does not affect binary-structure validation. It is an input-archive limitation, not a parser failure.

## Read-only inspector

tools/inspect_yas.py parses the recovered container and exposes the decoded texture-record fields while preserving unknown bytes. It validates section boundaries, name slots, texture-record name-slot references, frame record sizes, and frame texture-record references.

Run:

    python tools/inspect_yas.py path/to/resource.yas
    python tools/inspect_yas.py path/to/resource.yas --json
    python -m unittest discover -s tests -v

Six automated tests cover valid geometry, signed flip cases, malformed boundaries, invalid references, and partial frame data. All 87 supplied YAS files have also been parsed locally.

## Next bounded task

Audit whether unknown_u16_08 or the remaining opaque texture-record bytes are consumed outside the known Animation::draw path. If no native read exists, retain them as opaque. Then begin a separate read-only analysis of map.dat and trial_map.dat.


## Animation playback modes and terminal state — ARMv6/ARMv7 checkpoint (2026-12-09)

The native Animation object uses separate fields for playback state, playing, mode, visibility, current frame, elapsed frame ticks, frame count, and the per-frame descriptor array. The following offsets are confirmed by the paired ARM implementations:

| Member offset | Observed role |
|---:|---|
| +0x08 | Playback state; 0 means closed/uninitialized, 3 means active, 5 is the terminal state reported by isPlayEnd |
| +0x0C | Playing flag |
| +0x10 | Numeric play mode argument |
| +0x14 | Visibility flag; set separately by setVisible(bool) |
| +0x44 | Frame count |
| +0x48 | Current frame index |
| +0x4C | Elapsed update ticks in the current frame |
| +0x5C | Pointer to 12-byte internal frame descriptors |

### play(int)

| Slice | Entry |
|---|---:|
| ARMv7 | 0x78538 |
| ARMv6 | 0x79D9C |

The method first checks state +0x08. If it is zero, it returns without starting. Otherwise it stores the passed argument in +0x10, sets +0x0C=1, resets current frame +0x48=0 and elapsed ticks +0x4C=0, then sets playback state +0x08=3. Thus play(1) is not merely a generic start flag; the numeric argument is retained as a playback completion mode.

### isPlayEnd(), stop(), and toEndFrame()

- isPlayEnd(): ARMv7 0x785B4 / ARMv6 0x79E18. Returns true exactly when state +0x08 == 5. It does not inspect the playing flag +0x0C, visibility +0x14, current frame or elapsed ticks.
- stop(): ARMv7 0x78594 / ARMv6 0x79DF8. If state is nonzero it only clears playing flag +0x0C. It does not set state 5; therefore stop() is not equivalent to isPlayEnd().
- toEndFrame(): ARMv7 0x78568 / ARMv6 0x79DCC. Sets playing=1, current frame=frameCount-1, mode=0, elapsed ticks=0, and playback state=5. This places the animation directly in the terminal state while selecting its last frame.
- setVisible(bool): ARMv7 0x785A8 / ARMv6 0x79E0C. Stores the argument's low byte at +0x14; visibility is an independent gate from playing/state.

### update() and the three observed completion modes

| Slice | Entry |
|---|---:|
| ARMv7 | 0x786E8 |
| ARMv6 | 0x79F4C |

Both implementations perform the same logic:

1. Return immediately unless playing +0x0C != 0 and visible +0x14 != 0.
2. Return immediately if playback state +0x08 == 5.
3. Increment elapsed ticks +0x4C by one.
4. Read the current frame descriptor's duration from the 12-byte descriptor array at +0x5C, indexed by currentFrame×12. If the incremented elapsed count is still less than the duration, return without advancing the frame.
5. When duration is reached, increment current frame +0x48, reset elapsed +0x4C to zero, and compare the new frame index with frameCount +0x44.
6. If more frames remain, return and let the next update consume the next frame.
7. At end-of-frame-list, branch on mode +0x10:

| Mode value | End-of-list behavior | Terminal state? |
|---:|---|---|
| 0 | Restore current frame index to frameCount-1 and set state +0x08=5; visibility is left unchanged | Yes |
| 1 | Set visibility +0x14=0, reset current frame index +0x48=0, then set state +0x08=5 | Yes, hidden |
| 2 | Reset current frame index +0x48=0 and return; state remains active and visibility unchanged | No; repeats from frame zero |
| Other values | No matching mode-0/1/2 completion branch; return without a defined terminal transition in this code | Not established |

ARMv7 mode branch is at 0x78758–0x78798; ARMv6 counterpart at 0x79FB0–0x79FF0. The mode-1 terminal path explicitly hides the animation before setting state 5. Mode 2 is the only one of these three branches that loops.

**Confirmed:** `play(1)` means play through the frame list once, then hide and set terminal state 5. `play(2)` repeats by resetting to frame zero without entering terminal state. `play(0)` ends on the last frame and sets state 5 but does not hide it. This is the native branch behavior, not an interpretation of the numeric names.

### Frame-duration unit

The update routine increments +0x4C once per `Animation::update()` call and compares that count with the current 12-byte frame descriptor's duration word. Every one of the 5,269 frame records in the supplied 87 YAS files has duration byte 1 (already recorded in this note). Thus each reached `Animation::update()` call advances one frame in this supplied corpus. This is a count of method calls; it is not a proven millisecond or rendered-frame duration.

## Stage-animation first-frame visibility under play(1)

The stage-animation caller's first frame update is not deferred to a later process-3 pass. In `Scene::Game::updateStageAnimation`, when Game +0xA890 reaches 4, the method sets the animation visible and calls `Animation::play(1)`, then branches to the common tail which calls `Animation::update()` before returning:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| setVisible(true) | 0x17114 | 0x17CBC |
| play(1) | 0x17120 | 0x17CC8 |
| common-tail Animation::update() | 0x17180 | 0x17D28 |

The drawing path follows the update in the same `EAGLView::drawView` callback. Process 3 selects `Game::drawStageAnimation()` in GameSceneDraw (ARMv7 process-3 branch at 0x3E490; ARMv6 0x3F7A4). That method calls `Animation::draw()` only after its map/base/flag and fade drawing (ARMv7 Animation::draw call 0x3E188; ARMv6 0x3F488).

`Animation::draw()` has two early gates: it returns unless playing flag +0x0C and visibility +0x14 are both nonzero (ARMv7 loads/checks at 0x79340–0x79358; ARMv6 at 0x7AB94–0x7ABAC). In its frame loop it loads current frame index +0x48 (ARMv7 0x79648; ARMv6 0x7AE9C) and uses that index to select the corresponding YAS frame descriptor and its texture references.

Because every supplied YAS frame duration is 1, the common-tail update immediately consumes the first frame's one update tick. Starting from frame index 0 set by play(1), the update advances +0x48 to 1 before GameSceneDraw invokes Animation::draw. Therefore:

- For an animation with at least two frames, frame index 0 is skipped by the stage-animation render path; the first draw after starting sees current frame index 1.
- For a one-frame animation, that same first update reaches the end of the frame list. Mode 1 hides the animation (+0x14=0), resets frame index to 0 and sets terminal state5. The subsequent Animation::draw fails its visibility gate, so no frame of a one-frame animation is drawn.
- This conclusion is specific to the stage process3 path, `play(1)`, duration-1 supplied YAS records, and the confirmed update-before-draw ordering. Other Animation callers can have different update/draw schedules or modes.

**Confirmed:** native calls, flags, frame index consumption and update-before-draw order in both slices establish the skip. The number of rendered visible frames for a file with F>1 is F-1 under this stage path, while F=1 produces no visible frame.

**Open:** the exact frame counts of the individual Story stage YAS resources selected by each map index have not yet been paired with this caller; no universal stage-animation runtime duration is asserted.

## Story process-3 YAS timing: first-frame advance and post-terminal delay

The Story process-3 update and draw methods use two different computed Animation receiver addresses in the retained disassembly: updateStageAnimation uses Game +0x4514, while drawStageAnimation uses Game +0xA614. Do not assume these receivers alias or are the same Animation instance until the constructor/field relationship is traced. This address mismatch is important to interpreting first-frame visibility. `Game::updateStageAnimation()` runs once when GameScene dispatches process3.

### Immediate first update after play(1)

When Game +0xA890 reaches 4, `updateStageAnimation` sets it to 5, calls `setVisible(true)`, calls `play(1)`, and then falls through to its common-tail `Animation::update()` in that same method invocation:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| updateStageAnimation entry | 0x170C0 | 0x17C68 |
| phase 4 → 5 | 0x17104–0x1710C | 0x17CAC–0x17CB0 |
| setVisible(true) | 0x17110 | 0x17CBC |
| play(1) | 0x17120 | 0x17CC8 |
| common-tail update() | 0x17180 | 0x17D28 |

`GameSceneDraw()` dispatches process3 to `Game::drawStageAnimation()` (ARMv7 0x3E490; ARMv6 0x3F7A4). The stage draw method renders the map/base/flags and fade first, then calls `Animation::draw()` (ARMv7 0x3E188; ARMv6 0x3F488). The outer application callback calls Manager::update before Manager::draw, so this draw occurs after the process3 update above.

`Animation::draw()` refuses to render unless both +0x0C (playing) and +0x14 (visible) are nonzero: ARMv7 checks 0x79340–0x79358; ARMv6 checks 0x7AB94–0x7ABAC. Its frame loop reads current index +0x48 at ARMv7 0x79648 / ARMv6 0x7AE9C and uses it to select the frame descriptor and its texture references. This proves which frame a given receiver draws, but not yet that the draw receiver Game+0xA614 is the same instance updated at Game+0x4514.

With the supplied YAS corpus (all frame durations are 1), the common-tail update immediately advances the current frame index on the Animation instance at Game+0x4514. However, the subsequent drawStageAnimation path passes Game+0xA614 to Animation::draw. The following skip behavior would result if those receivers are shown to alias or share frame state, but their relationship is not established yet: a clip with F>1 would first draw index1, and F=1 would be hidden before its first draw.

### Five-count A890 tail after Animation::isPlayEnd

When a mode-1 animation consumes its last frame, `Animation::update()` hides it and sets Animation state +0x08=5. `Game::updateStageAnimation()` does not re-check `isPlayEnd()` after the common-tail update; the terminal state is observed at the beginning of the next process3 update.

On every subsequent process3 invocation, the top-level `isPlayEnd()` succeeds and the method examines Game +0xA890. The branch is a compare-before-decrement sequence (`cmp current,#0; subgt; strgt; bgt`), so the branch condition is based on the original pre-decrement value. Starting from the retained value 5:

| Process3 invocation after Animation reaches state5 | Entry +0xA890 | Stored after conditional decrement | Branch |
|---:|---:|---:|---|
| 1 | 5 | 4 | tail update; still waiting |
| 2 | 4 | 3 | tail update; still waiting |
| 3 | 3 | 2 | tail update; still waiting |
| 4 | 2 | 1 | tail update; still waiting |
| 5 | 1 | 0 | still takes `bgt` because flags came from pre-decrement compare; tail update |
| 6 | 0 | 0 | no decrement/branch; close, dispose, set process1 and release pending script |

ARMv7 compare/decrement/branch is at 0x1712C–0x1713C; ARMv6 at 0x17CD4–0x17CE4. The close/dispose/process1/RunStartScript sequence is ARMv7 0x17140–0x17178 and ARMv6 0x17CE8–0x17D20. The routine still reaches its common-tail `Animation::update()` after that sequence (V7 0x17180; V6 0x17D28); after close this is a no-op because close has cleared playing and state.

Therefore process1 is selected on the **sixth process3 update after** the animation first enters state5, not on the fifth. The fifth call only decrements A890 from 1 to 0 and still branches to the tail because the condition flags reflect the comparison of the original value 1 against zero. On the sixth call the entry value is already zero, so the close/release branch executes.

**Confirmed:** the update receiver is Game+0x4514; the draw receiver is Game+0xA614; the methods, gates, current-frame reads and process3 call order match both ARM slices. Counts refer to process3 method invocations and Animation::update calls; they are not elapsed seconds or guaranteed device frames.

**Open:** whether the update and draw receivers alias/share state. Therefore the first-frame skip remains a hypothesis, not a confirmed visual result.

### Open receiver identity for process-3 animation update versus draw

The process-3 update receiver is computed in updateMapView/updateStageAnimation as Game +0x4514 (ARMv7 0x1722C–0x17240 and 0x170C8–0x170D0; ARMv6 0x17DD8–0x17DF4 and 0x17C70–0x17C7C). The process-3 draw receiver is computed in drawStageAnimation as Game +0xA614 (ARMv7 0x3E180–0x3E188; ARMv6 0x3F480–0x3F488). The Game object constructor has multiple Animation subobjects, so this is not a typo to normalize without proof. The actual field/receiver correspondence is Open; trace all constructor calls, field copies/aliases and direct method consumers of both locations before interpreting frame visibility.