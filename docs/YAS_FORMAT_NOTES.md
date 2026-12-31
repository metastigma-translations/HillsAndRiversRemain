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

## Native loadTexture texture-record read boundary — ARMv6/ARMv7

Date: 2026-12-13

The paired yas::Animation::loadTexture(ipl::Texture*) implementations read the 32-byte texture-record table only to resolve each record's first 32-bit word (the texture-name slot index). They use the fixed record stride of 32 bytes and store that word in the separate yas::TextureInfo map entry at TextureInfo +0x04.

| Role | ARMv7 | ARMv6 |
|---|---:|---:|
| yas::Animation::loadTexture(ipl::Texture*) entry | 0x78EB8 | 0x7A710 |
| texture-record first-word read using index × 32 | 0x79058 | 0x7A8B0 |
| store name-slot word to TextureInfo+0x04 | 0x7918C | 0x7A9E4 |
| routine exit | 0x79310 | 0x7AB64 |

### Data flow

1. The loader obtains the texture-record table pointer from Animation +0x58.
2. It indexes that table by a record index multiplied by the confirmed 32-byte stride.
3. The only texture-record field directly loaded by this routine is the leading u32 at record offset +0x00. The loader treats it as an index into the 32-byte texture-name slot table, multiplies that name-slot index by 32, constructs the selected resource name, and obtains/loads the corresponding ipl::Texture.
4. The same u32 name-slot index is stored in the separate TextureInfo map value at +0x04; this is not a read of texture-record offset +0x04.
5. Other reads in this method are from the independent frame-record stream: signed duration at frame-record +0x00, signed texture-reference count at +0x04, and the copied u32 texture-record indices beginning at frame-record +0x08. In particular, frame-record +0x08 is not texture-record +0x08.

### Evidence boundary

Confirmed: identical ARMv6/ARMv7 loadTexture structure; texture-table base at Animation +0x58; index × 32 addressing; first-word name-slot read; TextureInfo+0x04 write; separate frame-record reads.

Not claimed: that loadTexture assigns semantics to any other texture-record halfword or trailing byte. This closes only the loader's record-field access, not all possible consumers in the executable. Animation::draw() has its own separately documented consumer fields and whole-function negative reads. The outstanding field audit is limited to possible record consumers outside loadTexture and Animation::draw; do not confuse frame-record offsets with texture-record offsets.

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

## Story process-3 YAS timing: confirmed receiver, first-frame advance and post-terminal delay

The earlier claim that updateStageAnimation used Game +0x4514 while drawStageAnimation used Game +0xA614 was an address-decoding error. **Both methods use the same Animation subobject at Game +0x4514.** This is directly confirmed by the constructor and both method callsites in ARMv7 and ARMv6; the first-frame advance described in the preceding section is therefore confirmed for the ordinary process-3 update/draw path.

### One constructed Animation object at Game +0x4514

The Scene::Game constructor explicitly constructs an Animation object at Game +0x4514:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Game constructor entry (C2) | 0x32400 | 0x334D0 |
| Compute Game +0x4500 | 0x32754 | 0x33824 |
| Add +0x14 → Game +0x4514 | 0x32758 | 0x33828 |
| Pass receiver to Animation constructor | 0x32760 | 0x33830 |
| Call yas::Animation::Animation() | 0x32764 | 0x33834 |

Other Animation subobjects are also constructed by Game's constructor at different offsets, but process 3's stage animation is the object at +0x4514. The constructor call above proves the storage's native object type rather than inferring it from a method receiver alone.

### Update and draw use that same receiver

| Operation | ARMv7 | ARMv6 | Receiver |
|---|---:|---:|---|
| updateStageAnimation entry | 0x170C0 | 0x17C68 | this |
| Compute stage Animation receiver | 0x170C8–0x170CC | 0x17C70–0x17C74 | Game +0x4514 |
| setVisible(true) | 0x17114 | 0x17CBC | Game +0x4514 |
| play(1) | 0x17120 | 0x17CC8 | Game +0x4514 |
| common-tail Animation::update() | 0x17180 | 0x17D28 | Game +0x4514 |
| drawStageAnimation entry | 0x3E0E8 | 0x3F3E8 | this |
| Compute draw Animation receiver | 0x3E180–0x3E184 | 0x3F480–0x3F484 | Game +0x4514 |
| Animation::draw() call | 0x3E188 | 0x3F488 | Game +0x4514 |

The process-3 draw call appears after map/base/flag and fade drawing inside drawStageAnimation. GameSceneDraw dispatches process 3 to that method (ARMv7 branch 0x3E490; ARMv6 branch 0x3F7A4). The outer application path calls Manager::update before Manager::draw, so the common-tail update runs before this draw in the same EAGLView::drawView callback.

The value Game +0xA614 is **not** the stage-animation receiver. It is separately read and written by Scene::Game::updateSelectableBase:
- ARMv7 function entry 0xE5A8; load of +0xA614 at 0xE5BC; later store at 0xE630.
- ARMv6 function entry 0xEEF4; load through the corresponding literal at 0xEF08; store at 0xEF7C.
Its source-level name/purpose is not assigned here. The old +0xA614 animation receiver claim is withdrawn.

### Immediate first update after play(1)

When Game +0xA890 reaches 4, updateStageAnimation sets it to 5, makes the Animation visible, calls play(1), then reaches the common-tail Animation::update() in that same method invocation. play(1) resets current frame +0x48 and elapsed ticks +0x4C to zero. Every supplied YAS frame descriptor has duration 1, so that common-tail update consumes the first frame's full duration and advances or completes the same +0x4514 object before GameSceneDraw calls Animation::draw on it.

Animation::draw returns unless playing +0x0C and visible +0x14 are both nonzero (ARMv7 gates 0x79340–0x79358; ARMv6 0x7AB94–0x7ABAC). Its frame loop reads current index +0x48 (ARMv7 0x79648; ARMv6 0x7AE9C) to select the frame descriptor and its texture references. There is only one Animation::draw call in the process-3 stage method and no second pre-update frame-0 draw path.

Therefore, for the supplied duration-1 clips under the process-3 Story path:
- For a clip with F > 1 frames, the first normal draw sees frame index 1. Frame index 0 is consumed by the immediate update before that draw.
- For a one-frame clip, the immediate update reaches the end of the list. Mode 1 hides the Animation (+0x14=0), resets frame index to zero and sets terminal state +0x08=5. The subsequent draw fails its visibility gate, so no frame of that one-frame clip is drawn.
- This is specific to the stage process-3 path, play(1), duration-1 YAS records and update-before-draw ordering. Other Animation callers can use different modes or schedules.

**Confirmed:** constructor, update receiver, draw receiver, frame-index reader and update-before-draw ordering agree in both slices. The +0xA614 alternative is a corrected disassembly/field-identification error.

**Static render-path consequence (not live device capture):** supplied clips with F > 1 first draw index 1 and expose F−1 frames through this path; F=1 exposes no visible frame. The individual Story-stage YAS resource and frame count still need to be paired to each Story map/stage index before assigning a clip-specific result.

### Five-count A890 tail after Animation::isPlayEnd

When a mode-1 animation consumes its last frame, Animation::update hides it and sets Animation state +0x08=5. updateStageAnimation does not re-check isPlayEnd after the common-tail update; terminal state is observed at the beginning of the next process-3 update.

On each subsequent process-3 invocation, the top-level isPlayEnd succeeds and the method examines Game +0xA890. The branch is compare-before-decrement (cmp current,#0; subgt; strgt; bgt), so the branch condition is based on the original pre-decrement value. Starting from the retained value 5:

| Process-3 invocation after Animation reaches state5 | Entry +0xA890 | Stored after conditional decrement | Branch |
|---:|---:|---:|---|
| 1 | 5 | 4 | tail update; still waiting |
| 2 | 4 | 3 | tail update; still waiting |
| 3 | 3 | 2 | tail update; still waiting |
| 4 | 2 | 1 | tail update; still waiting |
| 5 | 1 | 0 | still takes bgt because flags came from pre-decrement compare; tail update |
| 6 | 0 | 0 | no decrement/branch; close, dispose, set process1 and release pending script |

ARMv7 compare/decrement/branch is at 0x1712C–0x1713C; ARMv6 at 0x17CD4–0x17CE4. The close/dispose/process1/RunStartScript sequence is ARMv7 0x17140–0x17178 and ARMv6 0x17CE8–0x17D20. The routine still reaches its common-tail Animation::update() after that sequence (V7 0x17180; V6 0x17D28); after close this is a no-op because close has cleared playing and state.

Therefore process1 is selected on the **sixth process-3 update after** the animation first enters state5, not on the fifth. The fifth call only decrements A890 from 1 to 0 and still branches to the tail because the condition flags reflect the comparison of the original value 1 against zero. On the sixth call the entry value is already zero, so the close/release branch executes.

**Open:** exact YAS resource selection and frame count for each Story stage/map index; the reduced archive does not yet have a proved one-to-one pairing from the Story section index to each process-3 clip. Also open: target-device visual capture. The native object identity and update/draw order themselves are no longer open.


## Story map index → stage YAS resource lookup — ARMv6/ARMv7

The process-4 Story path selects the stage-animation filename by direct indexing with Game +0xA7E0. This is not a guessed naming convention: both executable slices load a ten-entry pointer table, multiply the current stage index by four, read the selected filename pointer, and pass it to yas::Animation::open.

### Direct lookup path

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Game::startStoryGame entry | 0x3A420 | 0x3B664 |
| startStoryGame stores Game +0xA7E0 = 0 | 0x3A444 | 0x3B68C |
| Game::updateMapView entry | 0x17188 | 0x17D38 |
| Begin copying the static filename-pointer table | 0x17198 | 0x17D48 |
| Materialize table base in register | 0x171A0 | 0x17D54 |
| Current Game +0xA7E0 load | 0x17224 | 0x17DE0 |
| Multiply index by 4 | 0x17234 | 0x17DE8 |
| Read selected filename pointer from the local ten-pointer array | 0x17240 | 0x17DF0 |
| yas::Animation::open(char const*) | 0x17244 | 0x17DF4 |
| yas::Animation::loadTexture(ipl::Texture*) | 0x17250 | 0x17E00 |

The static pointer-array bases are ARMv7 0x00103968 and ARMv6 0x00105968. The code copies ten consecutive 32-bit pointers to a local stack array at updateMapView entry, then uses `filenameTable[Game +0xA7E0]`. The pointer-table index is direct: there is no add-one or subtract-one in the selection path.

### Confirmed ten-entry table

| Game +0xA7E0 (zero-based Story stage index) | YAS resource | ARMv7 cstring VA | ARMv6 cstring VA |
|---:|---|---:|---:|
| 0 | stage01.yas | 0x000F74A0 | 0x000F94A0 |
| 1 | stage02.yas | 0x000F74AC | 0x000F94AC |
| 2 | stage03.yas | 0x000F74B8 | 0x000F94B8 |
| 3 | stage04.yas | 0x000F74C4 | 0x000F94C4 |
| 4 | stage05.yas | 0x000F74D0 | 0x000F94D0 |
| 5 | stage06.yas | 0x000F74DC | 0x000F94DC |
| 6 | stage07.yas | 0x000F74E8 | 0x000F94E8 |
| 7 | stage08.yas | 0x000F74F4 | 0x000F94F4 |
| 8 | stage09.yas | 0x000F7500 | 0x000F9500 |
| 9 | stage10.yas | 0x000F750C | 0x000F950C |

The filename pointers were read from the static pointer arrays and matched against the actual null-terminated cstrings in each architecture slice. All ten names are exactly `stageNN.yas`; no stage title or player-facing name is inferred from the filename.

### Story section-index distinction

For Story selector 0, the existing Result/MapData path uses zero-based Game +0xA7E0 as the next stage index and loads the corresponding sequential map.dat section. In the map-event documentation, the physical DAT section number is one-based. Thus:
- Game +0xA7E0 = 0 → map.dat section 1 and stage01.yas;
- Game +0xA7E0 = 1 → map.dat section 2 and stage02.yas;
- …
- Game +0xA7E0 = 9 → map.dat section 10 and stage10.yas.

This section/YAS pairing is the native Story selector-0 lookup path. It must not be generalized to Free Map selector 1, selector 5, or special map-view branches that use other stage-index masks and process transitions. The sequential Story loader blocker for map.dat sections 6–9 remains unchanged; the table identifies the intended filename lookup if that stage index reaches process 4, not proof that the synchronous map loader successfully reaches it.

**Confirmed:** all ten pointer entries and direct index use match in ARMv6 and ARMv7. **Open:** frame counts and texture references per selected YAS clip are the next step; no live stage-animation capture is claimed.

### First clip checkpoint — map.dat section 1 / Story stage index 0 / stage01.yas

Source member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage01.yas` from the supplied archive ZIP (SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`).

| Header/section | Confirmed value |
|---|---:|
| File size | 44,892 bytes (`0xAF5C`) |
| File SHA-256 | `60ee00a671dfd8f608f70730cda6740912457332b109500f5fe193aca166fb3d` |
| Signature / version | `YAS\0` / 1 |
| Header unknown word | 0 |
| Frame count | 119 |
| Sections offset | `0x20` |
| Name table | 64 bytes / 2 slots |
| Texture table | 25,280 bytes / 790 records |
| Frame data | 19,516 bytes |
| Fully parsed end | `0xAF5C`, exactly file end |

The two name slots are slot0 = empty string and slot1 = `stage01_01.png`. All 790 texture records reference slot1. Every one of the 119 frames has duration 1 and exactly 39 texture references (4,641 references total). The union of the frame reference indices is exactly 0..789, so every texture record is referenced by at least one frame.

The first two ordered frame-reference lists show the record layout:
- frame0: `[0, 1 × 38]` (39 references);
- frame1: `[2, 3, 4, 5, 6, 0, 1 × 33]` (39 references).

Later frames have their own ordered indices; the parser validates every index against the 790-record texture table. The texture-record table itself remains the source of each record's draw rectangle, signed source rectangle/flip and modulation byte; the YAS inspector exposes those fields without renaming them.

**Stage-0 render consequence:** the already-confirmed immediate `play(1) → Animation::update() → Animation::draw()` path consumes frame0 before drawing. For this 119-frame clip, first draw uses frame1 and the static process-3 path can show at most 118 frames before the six-call terminal tail. This is not a live playback capture.




### Second clip checkpoint — map.dat section 2 / Story stage index 1 / stage02.yas

Source member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage02.yas` from the supplied archive ZIP (SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`).

| Header/section | Confirmed value |
|---|---:|
| File size | 59,244 bytes (`0xE76C`) |
| File SHA-256 | `4f0df5ab810991a076d08d1710ada475d774ca0bb0cbcbd58f496cf3f1bef696` |
| Signature / version | `YAS\0` / 1 |
| Header unknown word | 0 |
| Frame count | 119 |
| Sections offset | `0x20` |
| Name table | 64 bytes / 2 slots |
| Texture table | 33,920 bytes / 1,060 records |
| Frame data | 25,228 bytes |
| Fully parsed end | `0xE76C`, exactly file end |

The two name slots are slot0 = empty string and slot1 = `stage02_01.png`. All 1,060 texture records reference slot1. Every one of the 119 frames has duration 1 and exactly 51 texture references (6,069 references total). The union of the frame reference indices is exactly 0..1059, so every texture record is used.

The first two ordered frame-reference lists are:
- frame0: `[0, 1 × 50]` (51 references);
- frame1: `[2, 3, 4, 5, 6, 0, 1 × 45]` (51 references).



### Third clip checkpoint — map.dat section 3 / Story stage index 2 / stage03.yas

Source member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage03.yas`; source archive ZIP SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.

| Header/section | Confirmed value |
|---|---:|
| File size | 42,500 bytes (`0xA604`) |
| File SHA-256 | `7cce8df5df0d459168df6cbc471056d607b9c1928e0baad969273e65f026cc33` |
| Signature / version | `YAS\0` / 1 |
| Header unknown word | 0 |
| Frame count | 119 |
| Sections offset | `0x20` |
| Name table | 64 bytes / 2 slots |
| Texture table | 23,840 bytes / 745 records |
| Frame data | 18,564 bytes |
| Fully parsed end | `0xA604`, exactly file end |

Name slot0 is empty; slot1 is `stage03_01.png`, and all 745 texture records reference slot1. Each of the 119 frames has duration1 and exactly37 texture references (4,403 total). The union is exactly texture indices0..744; every record is referenced.

- frame0: `[0, 1 × 36]` (37 references);
- frame1: `[2, 3, 4, 5, 6, 0, 1 × 31]` (37 references).

**Stage-2 render consequence:** native immediate update consumes frame0; first draw sees frame1, with at most118 frames visible on the static process-3 path. This is not a live playback capture.

**Stage-1 render consequence:** the native immediate update consumes frame0 before the same callback's draw. For this 119-frame clip, the first draw uses frame1 and the static process-3 path can show at most 118 frames before the six-call terminal tail. This is not live playback capture.


### Fourth clip checkpoint — map.dat section 4 / Story stage index 3 / stage04.yas

Source member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage04.yas`; source archive ZIP SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.

| Header/section | Confirmed value |
|---|---:|
| File size | 44,892 bytes (`0xAF5C`) |
| File SHA-256 | `e8bdc62b343818322097b4e9b5ae26235fbadd6838c957be6cc3312193777986` |
| Signature / version | `YAS\0` / 1 |
| Header unknown word | 0 |
| Frame count | 119 |
| Sections offset | `0x20` |
| Name table | 64 bytes / 2 slots |
| Texture table | 25,280 bytes / 790 records |
| Frame data | 19,516 bytes |
| Fully parsed end | `0xAF5C`, exactly file end |

Name slot0 is empty; slot1 is `stage04_01.png`; all 790 texture records reference slot1. Each of the 119 frames has duration1 and exactly39 texture references (4,641 total). The union is exactly texture indices0..789; every record is referenced.

- frame0: `[0, 1 × 38]` (39 references);
- frame1: `[2, 3, 4, 5, 6, 0, 1 × 33]` (39 references).

**Stage-3 render consequence:** the native immediate update consumes frame0; first draw sees frame1, with at most118 frames visible on the static process-3 path. This is not a live playback capture.


## Stage01 vs stage04 — identical frame-reference topology, different atlas geometry

A complete record-by-record comparison was run over the parsed `stage01.yas` and `stage04.yas` members (same 119-frame / 790-record layout). This is a byte/data comparison, not a visual inference.

**Frame stream — identical**
- All 119 frame records match exactly in duration and ordered texture-index list.
- Every frame has 39 references and duration1 in both files.
- The complete 119-element `(duration, ordered refs)` sequence is identical, not merely the frame counts.
- Both clips reference the same set of record indices, 0..789, with all 790 records used.

**Texture records — partial difference**
- 330 of 790 32-byte texture records differ; 460 records are byte-identical.
- For all 790 records, the 32-bit name-slot index at +0..+3 matches (slot1 in both files).
- All 330 changed records differ only inside the first 24 bytes. Bytes +24..+31 match for every record, so the two unknown halfwords at +24/+26, three opaque bytes +28..+30, and modulation byte +31 are unchanged.
- The changing fields are geometric:
  - signed halfwords +4/+6 (draw X/Y): each differs in 330 records;
  - +8/+10 (unknown fields): no differences;
  - +12 (draw width): differs in 240 records;
  - +14 (draw height): differs in 210 records;
  - +16 (source X): differs in 300 records;
  - +18 (source Y): differs in 210 records;
  - +20 (signed source width): differs in 240 records;
  - +22 (signed source height): differs in 210 records.
- Both files use the same name-slot index, but slot1 resolves to different external names: `stage01_01.png` versus `stage04_01.png`.

**Confirmed relation:** stage01 and stage04 have identical per-frame reference topology and per-record name-slot/modulation/opaque fields, while a subset of texture records has different placement and source rectangles. This is not file identity and does not prove pixel identity, shared visual content, or a common player-facing stage theme. For the process-3 animation kernel, the same frame-reference schedule can be exercised with stage-specific texture geometry and a different named image resource.


### Fifth clip checkpoint — map.dat section 5 / Story stage index 4 / stage05.yas

Source member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage05.yas`; source archive ZIP SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.

| Header/section | Confirmed value |
|---|---:|
| File size | 32,932 bytes (`0x80A4`) |
| File SHA-256 | `98171629553e4fd7309288be6a1f1ea83cfc57d74157cfb4013c28e26fe0cfae` |
| Signature / version | `YAS\0` / 1 |
| Header unknown word | 0 |
| Frame count | 119 |
| Sections offset | `0x20` |
| Name table | 64 bytes / 2 slots |
| Texture table | 18,080 bytes / 565 records |
| Frame data | 14,756 bytes |
| Fully parsed end | `0x80A4`, exactly file end |

Name slot0 is empty; slot1 is `stage05_01.png`; all 565 texture records reference slot1. Each of the 119 frames has duration1 and exactly29 texture references (3,451 total). The union is exactly texture indices0..564; every record is referenced.

- frame0: `[0, 1 × 28]` (29 references);
- frame1: `[2, 3, 4, 5, 6, 0, 1 × 23]` (29 references).

**Stage-4 render consequence:** the native immediate update consumes frame0; first draw sees frame1, with at most118 frames visible on the static process-3 path. This is not a live playback capture.


### Sixth clip checkpoint — map.dat section 6 / Story stage index 5 / stage06.yas

Source member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage06.yas`; source archive ZIP SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.

| Header/section | Confirmed value |
|---|---:|
| File size | 52,068 bytes (`0xCB64`) |
| File SHA-256 | `49375a01ef94349a168316f24137f93602f351b495e398e827aca10f59ec5e28` |
| Signature / version | `YAS\0` / 1 |
| Header unknown word | 0 |
| Frame count | 119 |
| Sections offset | `0x20` |
| Name table | 64 bytes / 2 slots |
| Texture table | 29,600 bytes / 925 records |
| Frame data | 22,372 bytes |
| Fully parsed end | `0xCB64`, exactly file end |

Name slot0 is empty; slot1 is `stage06_01.png`; all 925 texture records reference slot1. Each of the 119 frames has duration1 and exactly45 texture references (5,355 total). The union is exactly texture indices0..924; every record is referenced.

- frame0: `[0, 1 × 44]` (45 references);
- frame1: `[2, 3, 4, 5, 6, 0, 1 × 39]` (45 references).

**Runtime distinction:** this YAS resource is selected by static Story stage index5 / map.dat section6 according to the ten-entry lookup table. However, map.dat section6 is one of the sequential Story sections whose native mode3/control7-or11 prefix loop does not advance. Successful parsing of stage06.yas does not prove that the Story path reaches process4/process3 or displays it. If that path were reached, the process-3 first draw would use frame1 and expose at most118 frames; this remains a conditional static render consequence, not runtime reachability proof.


### Seventh clip checkpoint — map.dat section 7 / Story stage index 6 / stage07.yas

Source member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage07.yas`; source archive ZIP SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.

| Header/section | Confirmed value |
|---|---:|
| File size | 52,068 bytes (`0xCB64`) |
| File SHA-256 | `473102498cdd09f90c9ea6a1e6b841736c66b28b7d79807546964787317e9929` |
| Signature / version | `YAS\0` / 1 |
| Header unknown word | 0 |
| Frame count | 119 |
| Sections offset | `0x20` |
| Name table | 64 bytes / 2 slots |
| Texture table | 29,600 bytes / 925 records |
| Frame data | 22,372 bytes |
| Fully parsed end | `0xCB64`, exactly file end |

Name slot0 is empty; slot1 is `stage07_01.png`; all 925 texture records reference slot1. Each of the 119 frames has duration1 and exactly45 texture references (5,355 total). The union is exactly texture indices0..924; every record is referenced.

- frame0: `[0, 1 × 44]` (45 references);
- frame1: `[2, 3, 4, 5, 6, 0, 1 × 39]` (45 references).

**Runtime distinction:** the table maps Story stage index6 to this YAS and map.dat section7. Section7 is within the native mode3/control7-or11 non-advancing loader span, so this is static file metadata only. If process3 were reached, immediate play(1) update would consume frame0 before draw; first draw would use frame1 and at most118 frames would be visible.


### Eighth clip checkpoint — map.dat section 8 / Story stage index 7 / stage08.yas

Source member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage08.yas`; source archive ZIP SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.

| Header/section | Confirmed value |
|---|---:|
| File size | 44,892 bytes (`0xAF5C`) |
| File SHA-256 | `e475609cd0ac1f0a1bd9349308626ed172220df1feb2f23270d692950f5f0e4d` |
| Signature / version | `YAS\0` / 1 |
| Header unknown word | 0 |
| Frame count | 119 |
| Sections offset | `0x20` |
| Name table | 64 bytes / 2 slots |
| Texture table | 25,280 bytes / 790 records |
| Frame data | 19,516 bytes |
| Fully parsed end | `0xAF5C`, exactly file end |

Name slot0 is empty; slot1 is `stage08_01.png`; all 790 texture records reference slot1. Each of the 119 frames has duration1 and exactly39 texture references (4,641 total). The union is exactly texture indices0..789; every record is referenced.

- frame0: `[0, 1 × 38]` (39 references);
- frame1: `[2, 3, 4, 5, 6, 0, 1 × 33]` (39 references).

**Runtime distinction:** the table maps Story stage index7 to this YAS and map.dat section8, but section8 is in the native mode3/control7-or11 non-advancing sequential prefix loop. This is static resource metadata only. If process3 were reached, immediate play(1) update would consume frame0 before draw; first draw would use frame1 and at most118 frames would be visible.


### Ninth clip checkpoint — map.dat section 9 / Story stage index 8 / stage09.yas

Source member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage09.yas`; source archive ZIP SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.

| Header/section | Confirmed value |
|---|---:|
| File size | 56,852 bytes (`0xDE14`) |
| File SHA-256 | `3af20649b851cffbdeec88f8517440e541ae273af9d567a1b1018c7844cc89f3` |
| Signature / version | `YAS\0` / 1 |
| Header unknown word | 0 |
| Frame count | 119 |
| Sections offset | `0x20` |
| Name table | 64 bytes / 2 slots |
| Texture table | 32,480 bytes / 1,015 records |
| Frame data | 24,276 bytes |
| Fully parsed end | `0xDE14`, exactly file end |

Name slot0 is empty; slot1 is `stage09_01.png`; all 1,015 texture records reference slot1. Each of the 119 frames has duration1 and exactly49 texture references (5,831 total). The union is exactly texture indices0..1014; every record is referenced.

- frame0: `[0, 1 × 48]` (49 references);
- frame1: `[2, 3, 4, 5, 6, 0, 1 × 43]` (49 references).

**Runtime distinction:** the table maps Story stage index8 to map.dat section9 and this YAS resource. Section9 remains in the native mode3/control7-or11 non-advancing prefix loop. This is static resource metadata only. If process3 were reached, immediate play(1) update would consume frame0 before draw; first draw would use frame1 and at most118 frames would be visible.


### Tenth clip checkpoint — map.dat section 10 / Story stage index 9 / stage10.yas

Source member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage10.yas`; source archive ZIP SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.

| Header/section | Confirmed value |
|---|---:|
| File size | 66,132 bytes (`0x10254`) |
| File SHA-256 | `382d73839d9cc67f742575f6795c919f030877fd1841c4bbb524a9716bbf34b0` |
| Signature / version | `YAS\0` / 1 |
| Header unknown word | 0 |
| Frame count | 119 |
| Sections offset | `0x20` |
| Name table | 64 bytes / 2 slots |
| Texture table | 37,952 bytes / 1,186 records |
| Frame data | 28,084 bytes |
| Fully parsed end | `0x10254`, exactly file end |

Name slot0 is empty; slot1 is `stage10_01.png`; all 1,186 texture records reference slot1. Each of the 119 frames has duration1 and exactly57 texture references (6,783 total). The union is exactly texture indices0..1185; every record is referenced.

- frame0: `[0, 1 × 56]` (57 references);
- frame1: `[2, 3, 4, 5, 6, 0, 1 × 51]` (57 references).

**Runtime distinction:** Story stage index9 / map.dat section10 is the final Story stage. Its Result completion path selects process21/Congraturation rather than incrementing to another Story section. If its process3 animation path is reached, the native immediate update consumes frame0 before draw; first draw uses frame1 and at most118 frames are visible. This is static resource/call-flow evidence, not a live playthrough.

## Complete ten-clip frame-reference topology comparison

A byte-structural comparison was performed across all ten Story YAS files after each had independently passed the bounded parser. For every frame, the comparison includes the signed duration byte and the complete ordered texture-record index list; it is not based on frame count or reference count alone.

### Exact topology equivalence groups

Only one multi-file equivalence class exists:

- `stage01.yas`, `stage04.yas`, and `stage08.yas` have identical complete 119-frame ordered reference streams.
- Their canonical topology SHA-256 is `eae9d5879daaff8b0ca377011fe5748c6d10826423b68f77a017ffbcfe6a86f9`.
- All three have 39 references per frame and duration1.

The remaining clips have unique ordered topology signatures:

| File | Refs per frame | Canonical frame-topology SHA-256 |
|---|---:|---|
| stage01.yas | 39 | eae9d5879daaff8b0ca377011fe5748c6d10826423b68f77a017ffbcfe6a86f9 |
| stage02.yas | 51 | 7dc4cfc2a8c10e7bd38417ac93b1f1171aeba0c7b140883ed24cade61198f024 |
| stage03.yas | 37 | 61b7bdc8b6927dea35e1566ed2e9adba6bdf10ac5ce5ce2619e3fb147a192f00 |
| stage04.yas | 39 | eae9d5879daaff8b0ca377011fe5748c6d10826423b68f77a017ffbcfe6a86f9 |
| stage05.yas | 29 | 3733fdcf65c90175ff0782ff4239a4ee85d78ba5179d6714da59b44a7af3f74f |
| stage06.yas | 45 | e85d45a9d54a1896681c7646728bad24ec25c66b0aef105d67a5911a258f6d34 |
| stage07.yas | 45 | 23e9a04d25eb86598771482a95a150b7df293498875607a1d66dcbac82c8e477 |
| stage08.yas | 39 | eae9d5879daaff8b0ca377011fe5748c6d10826423b68f77a017ffbcfe6a86f9 |
| stage09.yas | 49 | 5a34569c4b037b5f1aff3c3459776e708e1e842a9622babcd483af1dcddb13fe |
| stage10.yas | 57 | 865d42ad216e93548f2b2b233c63b69d25e0943c672cada0f6db564feecf18a0 |

The canonical digest bytes are generated deterministically per frame as: signed 8-bit duration, little-endian u32 reference count, then each ordered texture-record index as little-endian u32. SHA-256 is applied to the concatenated frame encodings. This is a digest of frame-reference topology, not the original file hash.

### Same reference count does not imply the same topology: stage06 vs stage07

Both clips have 119 frames and exactly45 references per frame, but their complete ordered frame-reference sequences are different:
- 72 of 119 frames differ; 47 match.
- Across those 72 frames, 719 reference positions differ.
- Zero-based equal-frame runs are 0–25, 59, 61, 63, 65, and 102–118.
- Zero-based differing-frame runs are 26–58, 60, 62, 64, and 66–101.
- Their canonical topology hashes are distinct: stage06 `e85d45a9d54a1896681c7646728bad24ec25c66b0aef105d67a5911a258f6d34`; stage07 `23e9a04d25eb86598771482a95a150b7df293498875607a1d66dcbac82c8e477`.

Their texture tables both contain925 records, but only419 corresponding records are byte-identical;506 differ. The 32-bit name-slot word +0..+3 matches at all925 indices (slot1 in both; the external names differ). Texture-record field differences are:
- draw X +4:420 records; draw Y +6:420;
- unknown halfword +8:172; +10:0;
- draw width +12:280; draw height +14:357;
- source X +16:360; source Y +18:349;
- signed source width +20:280; signed source height +22:357;
- unknown halfwords +24/+26 and opaque bytes +28..+30: no differences;
- draw modulation byte +31:156 records differ.
This is a different result from the stage01/04/08 family, where the final +24..+31 tail and unknown +8/+10 fields are unchanged and only the documented geometry fields differ.

### Limits

The topology groups describe frame command/texture-reference reuse, not pixel identity or a player-facing stage theme. Stage01/04/08 have different slot-1 texture filenames and record geometry; they are not byte-identical clips. Stage06/07 share per-frame reference counts but not reference topology. All ten clips still have119 duration-1 frames; on the static process-3 path each would first draw frame1, but Story indices5–8 remain runtime-blocked by the native sequential map.dat prefix loop.


## Stage01 / stage04 / stage08 — exact shared changed-record index set

The three clips in the identical frame-reference topology group were compared record-by-record as a three-way set, not just as separate pair totals.

**Confirmed:**
- All three pair comparisons have exactly the same changed texture-record index set: 330 indices.
- The other 460 of 790 indices are byte-identical across all three files.
- At each of the 330 changed indices, the complete 32-byte record is pairwise distinct among stage01, stage04, and stage08; no two stage variants share the same full record at those indices.
- The changed-index set spans 35..684. Its canonical index-list SHA-256 (ascending indices serialized as little-endian u32) is `2befaae527b9386177d56a29a280fe73d88e57e3b8c832533b8b4cb6bcef20eb`. The set begins 35,37,39,…,193; its final values are 612,613,615,617,619,621,623,624,625,626,627,628,629,631,633,635,637,639,641,643,645,647,649,651,653,655,657,659,661,664,666,668,670,672,674,676,678,680,682,684. The SHA is the unambiguous exact-set checkpoint; the middle entries are not implied to be a continuous range.

### Three-way per-field differences across all 790 record indices

For each field below, counts describe how many of the 790 corresponding indices have any difference among the three stage variants; the remaining counts are exact all-three equality.

| Texture record field | Any difference | All three identical |
|---|---:|---:|
| name-slot u32 +0 | 0 | 790 |
| draw X s16 +4 | 330 | 460 |
| draw Y s16 +6 | 330 | 460 |
| unknown s16 +8 | 0 | 790 |
| unknown s16 +10 | 0 | 790 |
| draw width s16 +12 | 330 | 460 |
| draw height s16 +14 | 330 | 460 |
| source X s16 +16 | 300 | 490 |
| source Y s16 +18 | 300 | 490 |
| source width s16 +20 | 330 | 460 |
| source height s16 +22 | 330 | 460 |
| unknown s16 +24 | 0 | 790 |
| unknown s16 +26 | 0 | 790 |
| opaque bytes +28..+30 | 0 | 790 |
| modulation byte +31 | 0 | 790 |

For the changed fields, the number of indices where **all three values are different** versus **exactly two values match** is:

| Field | All three values distinct | Exactly two match |
|---|---:|---:|
| draw X +4 | 330 | 0 |
| draw Y +6 | 330 | 0 |
| draw width +12 | 30 | 300 |
| draw height +14 | 120 | 210 |
| source X +16 | 210 | 90 |
| source Y +18 | 30 | 270 |
| source width +20 | 30 | 300 |
| source height +22 | 120 | 210 |

Thus every changed record changes its draw position for every pair of stages, while several size/source coordinates reuse one of the other stage values on part of the index set. The raw per-pair counts are retained above; no transform such as translation, scaling or shared atlas crop is inferred from these counts alone. The values are signed s16 and must remain signed, including negative source width/height flip semantics.

This closes the exact changed-index-set question. The next geometry analysis should inspect actual signed values for those same indices across the three files and check whether any stable coordinate relation is present; do not rename the fields or infer image/theme semantics without that proof.


## Numeric geometry relationships in the stage01 / stage04 / stage08 shared topology family

The signed s16 values were compared directly for the common 330 changed texture-record indices, keeping source width/height signed. The test is per-index and integer-exact; no floating-point fit was used.

### Exact relationships on all 330 stage-varying records

For every changed index in each of stage01, stage04 and stage08:
- `draw_width (+12) == source_width_signed (+20)`;
- `draw_height (+14) == source_height_signed (+22)`;
- both signed source sizes are positive (no flip flag is encoded by a negative source size on these 330 records).

The vertical position relation is an exact stage-specific constant over all 330 changed records:
- stage01: `draw_y (+6) - source_y (+18) == -51`;
- stage04: the same difference is `-45`;
- stage08: the same difference is `-46`.

The horizontal relation is not a constant offset. Across the 330 changed indices, `draw_x - source_x` has 9 distinct values in stage01, 9 in stage04 and 8 in stage08:
- stage01 values/runs: 44×60, 42×60, 54×30, 52×30, 50×30, 49×30, 46×30, 38×30, 33×30;
- stage04: 33×60, 28×60, 45×30, 37×30, 34×30, 23×30, 39×30, 32×30, 30×30;
- stage08: 43×60, 31×60, 24×60, 42×30, 35×30, 45×30, 37×30, 36×30.
These counts sum to 330 per clip. Do not assign a meaning such as anchor, centering or screen offset without tracing the renderer's coordinate transform.

When comparing one stage variant to another at the same changed record index:
- draw-width delta equals signed source-width delta for all330;
- draw-height delta equals signed source-height delta for all330;
- draw-X delta does not equal source-X delta at any of the330 indices;
- draw-Y delta does not equal source-Y delta at any of the330 indices.
A single global affine `destination = a*source + b` relation does not fit all changed records for drawX, drawY, sizes or source positions across any pair of the three variants. The exact candidate relation that does hold is the equality of draw and signed source dimensions, plus the stage-specific vertical difference above.

### Shared unchanged records carry the flip/size exceptions

All stage01/04/08 variants have the same indices where draw size is not equal to signed source size; these entries are outside the changed 330-record set and their records are byte-identical across all three files:
- 30 indices have `draw_width != source_width_signed`: 3,4,5,6,8,9,10,11,13,14,15,16,20,21,24,25,28,29,32,33,778,779,781,782,783,784,786,787,788,789.
- 38 indices have `draw_height != source_height_signed`: 3,4,5,6,8,9,10,11,13,14,15,16,18,19,20,21,22,23,24,25,26,27,28,29,31,33,776,777,778,779,781,782,783,784,786,787,788,789.
- 20 records have negative signed source width: 5,6,10,11,15,16,20,21,24,25,28,29,32,33,778,779,783,784,788,789.
- 20 records have negative signed source height: 4,6,9,11,14,16,19,21,23,25,27,29,31,33,777,779,782,784,787,789.

All four index sets are exactly the same in stage01, stage04 and stage08. This is consistent with the native signed-size flip encoding being carried in shared byte-identical records while the 330 stage-specific geometry records are unflipped one-to-one rectangles. It is not a player-facing classification of those records.

**Confirmed numeric result:** the 330 changing records obey draw-size = positive source-size and a constant per-file vertical draw/source offset; the unchanged record set contains all observed negative-size flip cases and the size/destination exceptions. The role of the numeric horizontal difference remains open until the native draw path is examined.


## Native YAS Animation::draw — frame reference to texture-record lookup (checkpoint 1)

The first half of the native draw path is now traced in the retained ARMv7 and ARMv6 slices. This checkpoint deliberately stops before assigning a full coordinate-system or pivot interpretation.

| Routine / operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `yas::Animation::draw() const` entry | `0x7932C` | `0x7AB80` |
| Enable `GL_COLOR_ARRAY` client state (`0x8076`) | `0x7935C` | `0x7ABB0` (constant-pool load) |
| `glColorPointer(4, GL_UNSIGNED_BYTE, 0, ...)` | `0x79460` | `0x7ACB4` |
| `ipl::Texture::coord(float,float,float,float) const` | `0x794F8` | `0x7AD4C` |
| `ipl::Texture::draw(CGRect) const` call family | `0x79690`, `0x796AC`, `0x79738`, `0x797D0` | `0x7AEE0`, `0x7AEFC`, `0x7AF88`, `0x7B020` |

### Confirmed record-selection sequence

1. The routine returns without issuing draw calls when either pointer at Animation +0x0C or the texture-table pointer at +0x14 is null (ARMv7 0x79340–0x79358; ARMv6 0x7AB94–0x7ABAC).
2. The current frame's ordered 32-bit texture-reference list is read through the object member at +0x0C (its list data pointer is loaded from that member at +8). The current loop index selects one u32 record index from this list (ARMv7 0x79394–0x793A4; ARMv6 0x7ABE8–0x7ABF8).
3. That record index is multiplied by 32 (`lsl #5`) and added to the texture-record table pointer at Animation +0x58. This is the exact 32-byte YAS texture-record stride, not a byte offset already present in the frame reference (ARMv7 0x793A8–0x793B4; ARMv6 0x7ABFC–0x7AC08).
4. When Animation +0x64 does not supply a direct Texture object, the first u32 of the selected 32-byte record is used as a key into the integer-to-`shared_ptr<ipl::Texture>` hash map at Animation +0x68. The selected Texture is then bound and filtered using Animation +0xA4 (ARMv7 0x793B8–0x793E8; ARMv6 0x7AC0C–0x7AC3C). If +0x64 is nonzero, that Texture is bound/filtered directly at ARMv7 0x79364–0x79380 / ARMv6 0x7ABB8–0x7ABD4.
5. The selected record's byte +31 is copied into all 16 bytes of a local 4-vertex × 4-channel color array. `glColorPointer` is configured with 4 components, `GL_UNSIGNED_BYTE (0x1401)`, stride 0, and that array pointer. Thus byte +31 is actually consumed by the native per-vertex color-array path; its higher-level modulation meaning is not named here (ARMv7 0x793F4–0x79460; ARMv6 0x7AC48–0x7ACB4).

### Confirmed source/destination fields consumed

The four source-rectangle fields are loaded from the selected 32-byte record as signed 16-bit values:
- source X: +16;
- source Y: +18;
- source width: +20;
- source height: +22 (loaded as halfword then explicitly sign-extended).

The signed source width and height are therefore not reinterpreted as unsigned magnitudes at the record-reader boundary. The draw path also uses the sign bits to write two control bytes on the currently selected Texture object:
- Texture +0x44 receives 1 when signed source width is negative; otherwise it receives Animation +0xA0;
- Texture +0x45 receives the sign bit of source height;
- Texture +0x3D is set to 1 on this path.

ARMv7 writer sequence: 0x79464–0x794C0. ARMv6: 0x7ACB8–0x7AD20. The following `Texture::coord` call receives source-rectangle-derived normalized float arguments. The precise flip consumption inside Texture::coord / Texture::draw and the exact source-coordinate divisor/register order are the next subtask; do not yet rename +0x44/+0x45 or claim which UV vertex is swapped.

The four destination fields are also loaded as signed halfwords:
- draw X: +4;
- draw Y: +6;
- draw width: +12;
- draw height: +14.

Their values feed one or more CGRect constructions before `Texture::draw(CGRect)`. The draw path additionally references an optional `std::vector<ipl::Vector2>` at Animation +0xA8 and a `boost::function1<bool, CGRect const&>` object at +0xB8. Their effect on the destination rectangle / draw filtering is still being separated; no coordinate origin or pivot label is assigned yet.

### Evidence classification

**Confirmed:** entry addresses, early null guards, frame-reference lookup, 32-byte record stride, texture-cache lookup key source, filtering call, byte +31 color-array use, signed record field reads, sign-derived Texture +0x44/+0x45 writes, Texture::coord call, and Texture::draw(CGRect) call family all appear in both executable slices.

**Inferred:** +0x44/+0x45 act as source-axis flip controls because their writes are derived from negative source width/height. This will only be upgraded to Confirmed after their consumers in Texture::coord/Texture::draw are traced.

**Open:** exact normalized-UV argument order; coordinate transform for draw X/Y; how the +0xA8 Vector2 list offsets/repeats records; the +0xB8 predicate's source-level purpose; whether record bytes +8/+10/+24/+26 are read elsewhere in Animation or Texture; downstream alpha/blend state; live rendered pixels.


## Native YAS Animation::draw — UV mapping, signed flips, destination CGRect and optional filtering

This is the second instruction-level checkpoint for the same draw path. ARMv7 and ARMv6 have matching dataflow; ARMv6's VFP arithmetic is emitted as raw instruction words in the disassembly, but the object offsets, branch structure, calls and resulting argument placement match.

### Source rectangle → normalized UV rectangle

Animation::draw reads the signed source rectangle from the 32-byte texture record:
- source X = signed s16 at +16;
- source Y = signed s16 at +18;
- source width = signed s16 at +20;
- source height = signed s16 at +22.

The code calculates absolute width and height for UV endpoints, while separately preserving the sign bits for flip selection. With the selected Texture's stored backing dimensions at Texture +0x2C (width) and +0x30 (height), it calls:

`Texture::coord(u0, v0, u1, v1)`

where:
- `u0 = sourceX / textureWidth`;
- `v0 = sourceY / textureHeight`;
- `u1 = (sourceX + abs(sourceWidth)) / textureWidth`;
- `v1 = (sourceY + abs(sourceHeight)) / textureHeight`.

ARMv7 argument construction is at 0x794A8–0x794F4; the call is 0x794F8. ARMv6's matching VFP/register sequence is at 0x7AD00–0x7AD48 and the call at 0x7AD4C. The divisions use the selected Texture's +0x2C/+0x30 values; this is backing-texture pixel normalization, not a division by the logical sprite destination dimensions.

Texture::setCoord(float,float,float,float) at ARMv7 0x58700 / ARMv6 0x59C74 stores the four normalized boundaries into an eight-float, four-corner sequence:
`(u0,v0), (u0,v1), (u1,v1), (u1,v0)`.
The storage positions are Texture +0x04, +0x08, +0x0C, +0x10, +0x14, +0x18, +0x1C, +0x20. Texture::getCoord() returns those eight values directly when its mode byte +0x3C is zero; when +0x3C is nonzero it assembles a reordered set from the boost::array<float,8> at Texture +0x04. That alternate-coordinate mode is not used to rename the YAS source record fields.

### Signed-size flip controls are now confirmed by their consumers

Before calling Texture::coord, Animation::draw writes:
- Texture +0x44 = 1 when signed source width is negative; otherwise it copies Animation byte +0xA0;
- Texture +0x45 = the sign bit of signed source height (1 for negative, 0 for nonnegative);
- Texture +0x3D = 1, enabling the subsequent Texture::draw path.

ARMv7 stores: +0x45 at 0x794A0, +0x3D at 0x794AC, +0x44 at 0x794C0. ARMv6 matching stores: 0x7AD04, 0x7ACFC, 0x7AD20. The +0x44 fallback to Animation +0xA0 means it is not correct to say that all nonnegative source widths force horizontal flip off; the native per-animation flag can request it.

The consumer proves the exact axes and operation. Texture::draw(float x,float y,float width,float height):
- ARMv7 entry 0x589A0; ARMv6 entry 0x59F1C;
- gets the eight UV floats through Texture::getCoord;
- if Texture +0x44 is nonzero, swaps UV array elements 0↔6 and 2↔4;
- if Texture +0x45 is nonzero, swaps elements 1↔3 and 5↔7.

Given the four-corner ordering above, the first pair of swaps reverses the horizontal (U) assignment across left/right vertices; the second reverses the vertical (V) assignment across top/bottom vertices. These flags therefore perform horizontal and vertical UV flips by swapping texture coordinates; they do not negate the destination CGRect or rewrite bitmap pixels.

Paired ARMv6 swap ranges are 0x59F84–0x59FE4 (horizontal) and 0x59FE8–0x5A048 (vertical). ARMv7 ranges are 0x58A04–0x58A68 and 0x58A6C–0x58ACC.

### Destination CGRect and per-instance offsets

Animation::draw reads destination geometry as signed s16 values:
- draw X: record +4;
- draw Y: record +6;
- draw width: record +12;
- draw height: record +14.

For the ordinary one-quad path (Animation +0xA8 vector empty), it converts these values to float and forms a CGRect with:
- `origin.x = drawX + Animation.float[+0x18]`;
- `origin.y = drawY + Animation.float[+0x1C]`;
- `size.width = drawWidth`;
- `size.height = drawHeight`.

The CGRect is assembled in ARMv7 0x7950C–0x79560 and passed to Texture::draw(CGRect) at 0x79690 / 0x796AC depending on the optional predicate branch. ARMv6 uses the corresponding sequence 0x7AD60–0x7ADB4 and calls 0x7AEE0 / 0x7AEFC. Texture::draw(CGRect) itself is only a field-forwarding wrapper: ARMv7 0x58B48–0x58B60 and ARMv6 0x5A0CC–0x5A0E4 unpack the CGRect fields and tail-branch to Texture::draw(float,float,float,float). It does not apply an extra transform.

When Animation's vector at +0xA8 is nonempty, it iterates its 8-byte Vector2 elements. For each item it computes origin.x = drawX + vector.x and origin.y = drawY + vector.y. Animation +0x18/+0x1C are not added in this branch. When the vector is empty, the ordinary single-rectangle branch instead computes origin.x = drawX + Animation[+0x18] and origin.y = drawY + Animation[+0x1C]. Width and height remain the record's signed draw dimensions in both branches. A separate CGRect is tested/drawn for each vector element. The vector offsets translate the destination rectangle; they do not alter source UVs.

### Animation +0xB8 callback is a positive draw predicate

Animation +0xB8 is invoked as `boost::function1<bool, CGRect const&>` with each candidate destination CGRect:
- if the function object is empty, the candidate proceeds directly to Texture::draw;
- if it is nonempty, a return value of true takes the draw branch;
- a return value of false skips that candidate and advances to the next record/vector item.

ARMv7 ordinary path: call at 0x79570, compare result 0x79574, true→0x7967C draw; false→0x7957C skip. Vector path calls at 0x795C4 and 0x79748; true reaches 0x79698/0x79724 draw, false advances without draw. ARMv6 corresponding calls/branches are 0x7ADC4–0x7ADD0 (ordinary), 0x7AE18–0x7AE24 and 0x7AF98–0x7AFA0 (vector path).

This proves a rectangle-acceptance predicate at this call boundary. It does not identify which component supplies the function object or assign a clipping/UI name to it.

### Final quad submission and field-use boundary

Texture::draw(float,float,float,float) first tests Texture byte +0x3D; zero returns without drawing. Otherwise it prepares four 2D vertices from the supplied x/y/width/height, provides the eight UV floats after applying the two flip swaps, and submits:
- `glTexCoordPointer(2, GL_FLOAT, 0, uvArray)`;
- `glVertexPointer(2, GL_FLOAT, 0, vertexArray)`;
- `glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, indexData)`.

ARMv7 sites: vertex/UV setup and draw at 0x58AD0–0x58B0C. ARMv6: 0x5A04C–0x5A088. The static element list supplies two triangles for the four-vertex quad. The CGRect wrapper passes components through without modification.

The following texture-record fields are not loaded by Animation::draw in either slice: +8, +10, +24, +26. Byte +31 is loaded and used only to fill the local color array consumed by glColorPointer on this path. This is a whole-function negative result, not a claim that those unused fields have no consumers anywhere else in the executable.

**Confirmed:** UV normalization, U/V flip behavior, Animation base offsets, per-instance Vector2 translation, callback true/false semantics, CGRect forwarding and indexed two-triangle submission all match in ARMv6 and ARMv7.

**Still open:** identify all writers/initializers of Animation +0xA0 and +0xA8/+0xB8; determine the origin/coordinate-space convention of record draw X/Y and Animation +0x18/+0x1C from producers/callers; trace who sets Texture +0x3C alternate-coordinate mode; audit texture-record +8/+10/+24/+26 for consumers outside Animation::draw; trace GL blend/alpha state at the Animation caller boundary and whether byte +31 values act as colour, opacity, or both. Do not invent semantics from field placement.


### Animation position/vector setters and constructor defaults

The field writers establish two mutually exclusive positioning modes:

| Routine | ARMv7 | ARMv6 | Confirmed effect |
|---|---:|---:|---|
| Animation constructor | 0x78CAC | 0x7A504 | Initializes +0xA8 vector empty, +0xA4=9728, +0xAC=0, +0xB8 callback empty, +0xA0 byte=0, +0x18/+0x1C=0 |
| setPositions(vector const&) | 0x7879C | 0x79FF4 | Assigns the supplied vector to Animation +0xA8 |
| setPosition(float,float) | 0x787B0 | 0x7A008 | Stores its two float arguments at +0x18/+0x1C and copies the current +0xA8 vector begin pointer to +0xAC |
| setPosition(CGPoint const&) | 0x787C8 | 0x7A020 | Loads CGPoint x/y and tail-branches to setPosition(float,float) |
| setRangeCheckFunction(function const&) | 0x78600 | 0x79E64 | Assigns the supplied boost::function to Animation +0xB8 |

The constructor constants are exact: +0xA4 receives integer 9728 (0x2600, GL_NEAREST), +0xA8/+0xAC are zeroed, +0xB8 is cleared, +0xA0 is zeroed, and +0x18/+0x1C are zero. The ARMv6 entries above are taken from the matching symbols in the ARMv6 slice. Both constructors initialize the same members and both setter implementations have the same object offsets and copy/assignment behavior.

This writer map explains the draw branch without assuming both position systems compose: a nonempty +0xA8 vector selects the per-element Vector2 offsets; an empty vector selects the two scalar position fields.

### Texture::draw quad vertices

After the optional flip swaps, Texture::draw(float x,float y,float width,float height) constructs the four destination vertices in the same order as the four UV pairs:

1. (x, y)
2. (x, y + height)
3. (x + width, y + height)
4. (x + width, y)

It then provides two-float GL_FLOAT vertex and texture-coordinate arrays and calls glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, indexData). The six indices form two triangles over the four vertices. ARMv7 vertex/UV setup and submission are at 0x58AD0–0x58B0C; ARMv6 at 0x5A04C–0x5A088. The CGRect overload only forwards its fields to this function; it does not transform them.

### Draw caller matrix context — stage animation versus GamePlay

The same Animation::draw implementation is called from different matrix contexts; its record coordinates must not be assigned one universal coordinate-space label.

- Stage YAS: Game::drawStageAnimation (ARMv7 entry 0x3E0E8; ARMv6 0x3F3E8) pushes the map matrix, translates/scales, draws map/base/flag, then calls glPopMatrix before base-count/PlayInfo and drawBlackFade. It calls Animation::draw at ARMv7 0x3E188 / ARMv6 0x3F488, after that pop. The YAS rectangles therefore do not receive that routine's map translation/scale transform.
- Start YAS: Game::drawStartAnimation similarly pops the map transform at ARMv7 0x3E0C4 / ARMv6 0x3F3C4 before Animation::draw at ARMv7 0x3E0E0 / ARMv6 0x3F3E0.
- GamePlay YAS: Game::DrawGamePlay calls Animation::draw at ARMv7 0x3DE78 / ARMv6 0x3F164 before the map transform is popped at ARMv7 0x3DF34 / ARMv6 0x3F220. In this caller the YAS quad is inside the map translate/scale matrix scope.

This is a caller-specific matrix distinction. It does not by itself establish the top-level projection, UIKit view scaling, or world-origin convention; those remain governed by the caller/outer Game draw setup.

### GL blend state — Animation does not set it itself

Whole-binary ARMv7 disassembly contains one glBlendFunc call at 0xDFDF8, in Manager::Manager (entry 0xDFC20), not in Manager::loadTexture. The constructor passes GL_ONE (1) and GL_ONE_MINUS_SRC_ALPHA (0x0303), then enables GL_TEXTURE_2D (0x0DE1), GL_BLEND (0x0BE2), GL_VERTEX_ARRAY (0x8074) and GL_TEXTURE_COORD_ARRAY (0x8078). ARMv6's matching constructor starts at 0xE1A10 and configures the same function at 0xE1BE8; its loaded second argument resolves to 0x0303. Manager::~Manager disables GL_TEXTURE_2D, GL_BLEND and the vertex/texture-coordinate client arrays (ARMv7 function entry 0xDF9FC, disable calls 0xDFA54–0xDFA6C; ARMv6 entry 0xE17DC, corresponding disable calls 0xE1834–0xE184C).

There are additional GL_BLEND toggles in Game/scene draw methods, including Game::drawMap (ARMv7 disable 0x29DA8 and re-enable 0x29EA0) and WarInfo drawing (ARMv7 disable 0x8E9A0 and re-enable 0x8E9C0). The Animation::draw and Texture::draw routines themselves do not call glBlendFunc, glEnable(GL_BLEND), or glDisable(GL_BLEND). Their draw is therefore dependent on the GL state established by the surrounding renderer at that call site. The Manager constructor's blend function is confirmed global setup, but it must not be treated as proof that GL_BLEND is enabled at every later Animation draw without checking the caller path.

Record byte +31 is expanded into a per-vertex four-channel color array and supplied through glColorPointer. The exact relationship between that byte and the final visual alpha/tint depends on the active fixed-function texture/color/blend state; keep its high-level meaning open pending caller-specific state verification.


## Animation producer checkpoint — ItemEffect Shield/Hold position vectors

The nonempty Animation +0xA8 positioning branch is used by real native ItemEffect routines; it is not merely an unused alternate path.

### Shield position list → animation key 11

- `ItemEffect::setShieldPositions(vector<ipl::Vector2> const&)`: ARMv7 0x9AE24; ARMv6 0x9C850.
- The method copies the supplied vector into the ItemEffect member vector at `ItemEffect +0x60`.
- It indexes the ItemEffect Animation map at `ItemEffect +0x8C` with integer key 11, obtains that Animation object and calls `yas::Animation::setPositions` (ARMv7 call 0x9AE5C; ARMv6 call 0x9C888).
- setPositions assigns the supplied vector to Animation +0xA8. Animation::draw consequently takes the nonempty-vector branch and emits a separately translated destination rectangle for each supplied Vector2.

`ItemEffect::updateShield()` is ARMv7 0x9AE68 / ARMv6 0x9C894. It checks whether ItemEffect +0x60 is empty and then selects the native update/close branch for animation key 11. The method is a consumer of the same position-list member; it does not rebuild the vector itself.

### Hold position list → animation key 10

- `ItemEffect::setHoldPositions(vector<ipl::Vector2> const&)`: ARMv7 0x9AEE8; ARMv6 0x9C918.
- It copies the supplied vector into `ItemEffect +0x54`.
- It indexes the Animation map at `ItemEffect +0x8C` with key 10 and calls `yas::Animation::setPositions` (ARMv7 0x9AF20; ARMv6 0x9C94C).
- This also populates Animation +0xA8; the same per-Vector2 destination branch applies.

`ItemEffect::updateHold()` is ARMv7 0x9AF2C / ARMv6 0x9C984. It checks whether ItemEffect +0x54 is empty and follows its native key-10 animation update/close branch.

### ItemEffect +0x38 → selected child Animation +0xB8

The ItemEffect callback installed by the Game constructor is actually copied to the selected YAS Animation before it is made visible and played. This is a shared generic path, not a Shield/Hold-only special case.

ItemEffect::play(int animationKey,int playMode):
- ARMv7 entry 0x9B228; ARMv6 entry 0x9CC58.
- It indexes the unordered Animation map at ItemEffect +0x8C with the first argument (animationKey). The map value contains the child yas::Animation at pair value +4.
- After opening/loading the selected animation and loading its texture, it reads ItemEffect +0x38 (V7 ldr lr,[r3,#0x38] at 0x9B334; V6 same member read at 0x9CD64) and tests whether the callback object is nonempty.
- When nonempty, it copies the whole boost::function<bool(CGRect const&)> from ItemEffect +0x38 via boost::function1::assign_to_own (V7 0x9B36C; V6 0x9CD9C), then calls yas::Animation::setRangeCheckFunction on the selected map child at pair value +4 (V7 0x9B384; V6 0x9CDB4). That setter writes the callback to child Animation +0xB8.
- When ItemEffect +0x38 is empty, the temporary function is cleared and the child is not given a nonempty range callback.
- After the callback branch, the same selected child is set visible and yas::Animation::play(playMode) is called (V7 setVisible/play 0x9B3EC/0x9B404; V6 0x9CE1C/0x9CE34). Thus the callback is installed before playback begins.

### Shield/Hold wrappers prove map keys 11 and 10 use that generic path

| Wrapper | ARMv7 | ARMv6 | Vector-presence gate | Generic call arguments |
|---|---:|---:|---|---|
| playShield() | 0x9B5C8 | 0x9CFF8 | return if ItemEffect +0x60 vector is empty | (this, 11, 2) |
| playHold() | 0x9B5F8 | 0x9D028 | return if ItemEffect +0x54 vector is empty | (this, 10, 2) |

Both wrappers tail-branch into the generic play(int,int) function after loading those arguments:
- Shield: V7 0x9B5E4–0x9B5F4; V6 0x9D014–0x9D024.
- Hold: V7 0x9B614–0x9B624; V6 0x9D044–0x9D054.

Therefore, when the Shield/Hold position-vector gate passes, map key 11 / key 10 selects the corresponding child Animation, the generic path copies ItemEffect +0x38 to its +0xB8 callback, then calls setVisible(true) and play(2). This confirms that both the Shield key-11 and Hold key-10 YAS children receive Game::inViewRect on the supplied path, in both ARM slices.

### Other ItemEffect paths sharing the same callback copy

The same generic callback-install branch is also reached by three explicit wrappers in both slices:
- playTeleportOut() passes map key 13 and play mode 1 (V7 call 0x9B454; V6 0x9CE84).
- playTeleportMove() passes map key 12 and play mode 2 (V7 call 0x9B4C0; V6 0x9CEF0).
- playTeleportIn() passes map key 6 and play mode 1 (V7 call 0x9B52C; V6 0x9CF5C).

These are explicit callsite values, not semantic names inferred from the numeric map key. Each call goes through the same generic callback +0x38 copy branch before its child becomes visible/plays. The general ItemEffect::play(int) wrapper also tail-branches to play(int,int) after deriving its map key; further callsite inventory can be added separately if needed.

**Confirmed:** ItemEffect +0x38 is not merely stored on the owner. Its generic play method copies it to the selected child Animation +0xB8 in ARMv6 and ARMv7. Shield key11, Hold key10, and the explicit ItemEffect keys 13,12,6 all pass through this path when invoked. The Game constructor provides a nonempty Game::inViewRect callback in both slices for this ItemEffect field.

**Still Open:** whether every possible ItemEffect animation entry is reached exclusively through this generic method, whether any special branch replaces/clears the callback after play, and the actual Vector2 coordinate-space/ordering of the Shield/Hold lists.

### What this proves — and what it does not

**Confirmed:** two independently named ItemEffect vector members (+0x60 Shield and +0x54 Hold) are copied into YAS Animation's +0xA8 vector, for animation map keys 11 and 10 respectively. Exact setter/caller/consumer addresses are present in both executable slices.

**Not yet confirmed:** the contents/order/coordinate space of the supplied Vector2 lists; whether they are absolute positions or offsets relative to record draw X/Y; whether key10/key11 are loaded by every item path; or the visual meaning of Shield/Hold animation keys. The draw code shows the vector entries replace scalar +0x18/+0x1C positioning rather than adding to it, but caller data is still needed before giving those entries a coordinate-system name.

**Next:** trace the producers of the Shield/Hold vectors and the other `setPositions` callsites, then inspect the three callback installations in AttackAnimation::play and the Cannon/Bomb animation play methods. Determine each callback target and its true/false rectangle predicate from the bound object fields and call path. Preserve the numeric animation keys and offsets.


## Animation callback producer checkpoint — owner-to-child propagation of CGRect predicates

The callback consumed by Animation::draw is not created by the YAS renderer. It is an optional `boost::function<bool(CGRect const&)>` stored on the owning animation/list object and copied into one or more child Animation objects immediately before play. The following owner/member/child paths are confirmed in ARMv7 and ARMv6.

### AttackAnimationList → AttackAnimation → three child YAS animations

- `AttackAnimationList::AttackAnimationList()`: ARMv7 0x49658; ARMv6 0x4A974. Constructs the unordered map at +0 and initializes the callback object at +0x1C empty (zero store V7 0x496D4 / V6 0x4A9F0; Boost clear in exceptional cleanup V7 0x49700 / V6 0x4AA20).
- `AttackAnimationList::add(int,int,int,int,int,CGPoint const&)`: V7 0x80614; V6 0x81ECC. Looks up/creates the AttackAnimation in the map, then calls setState and setPosition.
- If AttackAnimationList callback +0x1C is nonempty, add copies it using `boost::function1<bool,CGRect const&>::assign_to_own` and assigns it to the AttackAnimation object at +0x268. The final assignment is V7 0x80708 / V6 0x81FC0. (The receiver is map pair value +4 plus AttackAnimation offset +0x268; the pair-base immediate is +620.)
- AttackAnimation constructor V7 0x7F414 / V6 0x80CBC initializes +0x268 empty (V7 zero store 0x7F500; paired V6 constructor store in the same tail initialization block).
- `AttackAnimation::play()`: V7 0x7F60C / V6 0x80EBC. When +0x268 is nonempty it copies that callback and calls Animation::setRangeCheckFunction for the three embedded YAS animations at AttackAnimation offsets +0, +200 and +400:
  - V7 calls 0x7F6A4, 0x7F6F4, 0x7F748;
  - V6 calls 0x80F54, 0x80FA4, 0x80FF8.
  When the owner callback is empty, the three Animation callback fields are explicitly cleared instead.

Confirmed chain: `AttackAnimationList +0x1C → AttackAnimation +0x268 → child Animation +0xB8` (three copies). The list constructor initializes the source callback empty; the external writer that populates list +0x1C is not yet identified.

### CannonAnimation → the selected child animation for shot/target/hit

CannonAnimation constructs three embedded YAS Animation objects at offsets +4, +204 and +404. Its shared CGRect callback member is +0x27C:
- Constructor V7 0xD7614 / V6 0xD9360 constructs the three Animations and initializes vectors +0x25C/+0x260/+0x264/+0x268/+0x26C/+0x270 and callback +0x27C to zero. The related mode/progress bytes are initialized separately (+0x28C=1, +0x278=0, +0x28D=0, +0x290=0).
- Shot path `playShotAnimation()`: V7 0xD733C / V6 0xD9088. Requires its position vector at +0x25C nonempty, then when callback +0x27C is nonempty copies it into child Animation +0xCC (= +204) using setRangeCheckFunction at V7 0xD742C / V6 0xD9178. It then loads/plays that child and calls setPositions from +0x25C (V7 0xD74B8; V6 0xD9204).
- Target path `playTargetAnimation()`: ARMv7 entry 0xD7760; ARMv6 entry 0xD94AC. Both test the CannonAnimation vector at +0x268 (`add this,#616`; V7 0xD77B4–0xD77C0; V6 0xD9500–0xD950C) and assert if it is empty. The selected child is the first embedded Animation at CannonAnimation +0x04. When owner callback +0x27C is nonempty it is copied to that child and installed at Animation +0xB8 (V7 setRange 0xD7850; V6 0xD959C). The same vector +0x268 is then passed to that child via Animation::setPositions (V7 0xD78DC; V6 0xD9628), followed by setVisible(true) and play(1). The vector offset is now confirmed in both slices.
- Hit path `playHitAnimation()`: V7 0xD7928 / V6 0xD9674. It also requires the same CannonAnimation vector +0x268 to be nonempty; when callback +0x27C is nonempty it copies it to the third child Animation at +0x194 (= embedded Animation +404), setRangeCheckFunction V7 0xD7A00 / V6 0xD974C, then calls setPositions from +0x268 (V7 0xD7AA4; V6 0xD97F0). Thus +0x268 is a shared Vector2 list consumed by both playTargetAnimation (first child +4) and playHitAnimation (third child +404), whereas playShotAnimation uses the other list at +0x25C with the middle child +204.

The confirmed member +0x27C is a shared optional CGRect predicate fanned into the child currently being played. The setter/source code that populates CannonAnimation +0x27C remains open; constructor initializes it empty.

CannonAnimation's constructor initializes two vector triples, not six separate vectors: +0x25C/+0x260/+0x264 (the shot/other-child list used by playShotAnimation) and +0x268/+0x26C/+0x270 (the shared target/hit list). Both ARM slices zero-initialize these six words at constructor tails V7 0xD7708–0xD771C / V6 0xD9454–0xD9468. No producer/setter for the +0x268 vector has been identified yet; playTargetAnimation and playHitAnimation are confirmed consumers.

### BombAnimation → its single child YAS Animation

- Constructor V7 0xD7ED0 / V6 0xD9C24 constructs the YAS Animation at +4 and initializes its vector triple at +0xCC/+0xD0/+0xD4 and callback object +0xD8 to zero; state byte +0xE8 is initialized to 1.
- `BombAnimation::playHitAnimation()`: V7 0xD7C6C / V6 0xD99C0. If callback member +0xD8 is nonempty, it copies the function object from +0xD8 and installs it on child Animation +4 using setRangeCheckFunction at V7 0xD7CF8 / V6 0xD9A4C.
- It then plays the hit animation with the child position vector at +0xCC via Animation::setPositions (V7 0xD7D94 / V6 0xD9AE8). This uses the same nonempty Animation +0xA8 destination-vector branch.
- The function object source writer for BombAnimation +0xD8 and the caller that fills vector +0xCC remain open.

### SplashAnimationList → each appended Animation

- Constructor V7 0xDCB2C / V6 0xDE8D0 creates its Texture base/member, initializes the vector at +0x48 (begin/end/capacity +0x48/+0x4C/+0x50) empty, and clears callback +0x54 (V7 zero store 0xDCB50; V6 0xDE8F0).
- `SplashAnimationList::add(ipl::Vector2 const&)`: V7 0xDCBC0 / V6 0xDE964. It builds a temporary Animation and appends it to the vector at +0x48, opens/loads its YAS, sets visible, and uses the supplied point with scalar Animation::setPosition(CGPoint const&) (V7 0xDCCDC; V6 0xDEA80). It does not populate Animation +0xA8; this call uses the empty-vector scalar +0x18/+0x1C mode.
- If callback +0x54 is nonempty and the separate global guard loaded by the function is nonzero, it copies +0x54 into the new Animation with setRangeCheckFunction (V7 0xDCD24 / V6 0xDEAC8). If either condition fails, it clears the temporary function and leaves the child callback empty.
- SplashAnimationList::draw iterates the YAS Animation vector at +0x48; update similarly advances/removes those animations.

Confirmed chain: `SplashAnimationList +0x54 → each added Animation +0xB8`. The external writer of list +0x54 and the identity/purpose of the additional global guard are not yet established.

### Evidence classification / next action

**Confirmed:** all member offsets, constructors' empty-callback initialization, the conditional copy/assignment paths, selected child Animation offsets, setRangeCheckFunction callsites and the ARMv6/ARMv7 address pairs above.

**Open:** who assigns AttackAnimationList +0x1C, CannonAnimation +0x27C, BombAnimation +0xD8 and SplashAnimationList +0x54; whether those function objects contain the same target or distinct bound predicates; what CGRect fields each predicate tests; whether the Splash global guard is a Boost optional/static pointer check or a different condition; and the exact Cannon target-path vector offset.

Do not rename the callback “screen culling” or “viewport clipping” yet. That name requires the concrete bound function body and the Game/renderer values it reads. Next trace the writers/constructors/callers that populate these four owner fields and follow at least one callback target body to its return predicate, in both ARM slices.


## Game constructor callback bindings — five owner fields, four share Game::inViewRect

A whole-constructor cross-check shows that these CGRect predicates are not all supplied by external writers. Scene::Game::Game() builds Boost member-function binds and assigns them directly into five callback owner fields. The receiver is the current Game object; the final Boost argument is the CGRect placeholder.

### Four fields bound to Scene::Game::inViewRect

The member-function pointer data entries resolve to:
- ARMv7: Scene::Game::inViewRect(CGRect const&) const at 0x4B1AC; the corresponding member-pointer table entries carry this method address with zero this-adjustment.
- ARMv6: the same method at 0x4C4CC; its four member-pointer table entries likewise have zero this-adjustment.

The four assignments and owner-relative offsets are:

| Owner object/member | Destination in Game | ARMv7 bind → assignment | ARMv6 bind → assignment |
|---|---:|---:|---:|
| ItemEffect +0x38 | Game +0x4750 | 0x32F94 → 0x32FE4 | 0x34064 → 0x340B0 |
| First CannonAnimation +0x27C | Game +0x4B50 | 0x33030 → 0x3307C | 0x34100 → 0x3414C |
| BombAnimation +0xD8 | Game +0x4ED4 | 0x330CC → 0x33118 | 0x3419C → 0x341E0 |
| SplashAnimationList +0x54 | Game +0x4F3C | 0x33168 → 0x331B4 | 0x34238 → 0x3427C |

The owner object bases are confirmed by the constructor calls:
- ItemEffect constructor at Game +0x4718 (Game +0x4700 + 0x18);
- first CannonAnimation constructor at Game +0x48D4;
- BombAnimation constructor at Game +0x4DFC;
- SplashAnimationList constructor at Game +0x4EE8.

The Game constructor entries are ARMv7 0x32400 and ARMv6 0x334D0. Each bind produces a boost::function<bool(CGRect const&)> and assigns it using boost::function::operator=. The method-pointer table in ARMv7 __DATA,__const contains four pairs with function address 0x4B1AC and adjustment 0; ARMv6 __DATA,__const contains the paired 0x4C4CC entries and zero adjustments. This confirms the callback target rather than inferring it from a function template name.

### AttackAnimationList is a fifth, different constructor binding

The constructor also assigns a CGRect callback at Game +0x46C0, which is AttackAnimationList +0x1C (the list object starts at Game +0x46A4). The assignment sites are:
- ARMv7 bind 0x32EF8; boost::function assignment 0x32F48;
- ARMv6 bind 0x33FC8; boost::function assignment 0x34018.

This fifth bind has the same callable type and Game* receiver, but its member-function pointer is loaded from a different constant-data pair (ARMv7 address 0x103BC0; ARMv6 matching pair to be decoded separately). It is **not** one of the four inViewRect member-pointer entries above. The exact target member/address and its body remain Open. The former claim that AttackAnimationList +0x1C is populated by an unidentified external writer is withdrawn: its initial callback is assigned in the Game constructor; only its bound method identity remains unresolved.

### Scene::Game::inViewRect and the rectangle test

The wrapper is:
- ARMv7 0x4B1AC: adds 8 to the incoming CGRect pointer (the size field) and tail-calls inViewRange;
- ARMv6 0x4C4CC: same argument forwarding and member behavior.

Scene::Game::inViewRange(CGPoint const&, CGSize const&) is ARMv7 0x1FA88 / ARMv6 0x207B8. Both slices:
1. call Game::toLocalPoint(point) to convert the incoming point into Game-local coordinates;
2. form a CGRect whose origin is (-width,-height) and whose size is (480 + 2*width, 320 + 2*height);
3. call CGRectContainsPoint with that expanded rectangle and the transformed point;
4. return the containment result.

ARMv7 VFP sequence: width load/negate at 0x1FAB0–0x1FAB4; height at 0x1FAB8–0x1FAC8; doubled dimensions at 0x1FAD0–0x1FAD4; constants at literal addresses 0x1FB10=480.0f and 0x1FB14=320.0f; CGRect stores at 0x1FACC–0x1FAF8; CGRectContainsPoint call 0x1FB04. ARMv6 has the same raw VFP instruction sequence at 0x207E0–0x2082C and the same literal float values at 0x20840=480.0f and 0x20844=320.0f; the CGRectContainsPoint call is 0x20834.

This is the native positive/negative result predicate used by the four Game-bound callbacks. The rectangle expansion is confirmed, but the boundary convention of Apple's CGRectContainsPoint and the exact origin/transform contract of every caller remain separate questions. Do not assign inclusive/exclusive edge behavior without checking Foundation/CoreGraphics behavior. Do not assume the callback is used by every Animation that happens to have a +0xB8 field: the owner-to-child copies already documented determine which child instances receive it.

**Confirmed:** Game constructor directly assigns the four inViewRect predicates plus a fifth distinct AttackAnimationList predicate; ARMv6/ARMv7 agree on the four matching method-pointer entries and rectangle test.

**Open:** identify the different method bound to AttackAnimationList +0x1C; inspect how ItemEffect +0x38 is propagated to its child animations; follow Game::toLocalPoint to describe coordinate conversion only where its caller contract is proven; establish CGRectContainsPoint's exact edge behavior for the target runtime.



### AttackAnimationList callback target — ARMv7 resolved, ARMv6 table still open

The first Game-constructor callback has a different member-function pointer from the four inViewRect binds. ARMv7 can be resolved through the actual Boost member-function-pointer call ABI:

- Constructor loads the two-word member pointer from constant data VA 0x103BC0: first word 0x0000D2E4, second word 0x0000D2E8; bind call 0x32EF8, assignment to Game +0x46C0 at 0x32F48.
- boost::_mfi::cmf1<bool,Scene::Game,CGRect const&>::call at 0x427D8 interprets the first word as the direct code pointer and the second word as the encoded this-adjustment. Because 0xD2E8 is even, it takes the non-virtual branch, shifts the adjustment right by one and calls the first word with this = bound Game* + 0x6974.
- The target 0xD2E4 is Scene::Base::connected() in ARMv7. Its complete body is a single bx lr at 0xD2E4; it does not dereference this, inspect CGRect, write r0, or otherwise alter the return register.
- The Boost wrapper sets r0 to the adjusted this pointer immediately before BLX. The target returns without changing r0, so boost::function<bool(CGRect const&)> returns that same nonzero pointer value as bool for a valid Game instance.

**Confirmed ARMv7 effect:** AttackAnimationList +0x1C is not an in-view rectangle test. It is an always-accepting/nonzero callback on the valid Game-object path: it ignores the CGRect and returns truthy because the no-op target leaves the adjusted this pointer in r0. Therefore the AttackAnimationList child animations do not get rejected by this callback's boolean result. This states the observable machine-level behavior; it does not infer the original source-level intention for the odd member-pointer construction.

ARMv6 cross-check:
- The generic Boost call shim has the same two-word member-pointer algorithm at 0x43AF4–0x43B28.
- Scene::Base::connected() is a one-instruction bx lr stub at 0xDC1C.
- **Open:** the ARMv6 constructor load at 0x33FA4 and bind at 0x33FC8 are not yet reconciled to a valid constant-data pair. From the extracted ARMv6 thin Mach-O (FAT slice offset 0x1000; thin size 0x1EE2D0), the LDR literal resolves to VA 0x343A4, whose raw word is 0x0AFFFF1D (the encoded branch to 0x34020 in the constructor's exception-state switch). The following ADD/LDM sequence therefore does not point at the candidate __DATA,__const pair. Separately, the actual ARMv6 __DATA,__const pair at VA 0x105BC0 is {0xDC1C,0xDC20}, matching Scene::Base::connected()/connectFailed() entries, and sits after four contiguous 0x4C4CC inViewRect member-pointer pairs at 0x1059A0–0x1059B8. This is a strong candidate for the fifth callback table entry, but no direct constructor xref to it has been proved. Keep the constructor target/result Open; do not substitute the table candidate for the actual operand.

The two architectures therefore have matching Boost call mechanics and no-op Scene::Base::connected stubs, but only the ARMv7 callback target/result is confirmed at this checkpoint.


### ARMv6 candidate member-pointer table — raw pair confirmed, constructor xref unresolved

The ARMv6 thin Mach-O confirms that the relevant __DATA,__const region contains the four Game::inViewRect pairs followed immediately by the candidate fifth pair:

| VA | Two little-endian words |
|---:|---|
| 0x1059A0 | {0x4C4CC, 0} |
| 0x1059A8 | {0x4C4CC, 0} |
| 0x1059B0 | {0x4C4CC, 0} |
| 0x1059B8 | {0x4C4CC, 0} |
| 0x105BC0 | {0xDC1C, 0xDC20} |

The last pair's first word is the ARMv6 Scene::Base::connected() stub at 0xDC1C; the second word is Scene::Base::connectFailed() at 0xDC20. This is confirmed as a static data fact, and the contiguous placement strongly suggests the fifth Game constructor callback member-pointer entry.

However, this pair is not yet linked to the bind call. The instruction sequence at Game constructor 0x33FA4–0x33FC8 is:
- 0x33FA4: LDR r1,[pc,#0x398], which reads VA 0x343A4;
- 0x343A4 raw word: 0x0AFFFF1D;
- 0x33FB0: ADD r1,pc,r1;
- 0x33FB8: LDM r1,{r1,r2};
- 0x33FC8: boost::bind.

The word at 0x343A4 belongs to the constructor's exception-state branch table, not a pointer literal to __DATA. The 0x105BC0 pair is present in __DATA but there is no immediate relocation/rebase entry connecting the constructor's LDR to it in this Mach-O. This may indicate a real V6 binary/code-path anomaly, an alternate interpretation of the constructor block, or another dataflow detail not yet recovered; leave all three possibilities Open. Do not write ARMv6 always-accepts from the candidate table alone.

Raw byte verification used the extracted ARMv6 thin slice, not the FAT container: FAT ARMv6 slice starts at file offset 0x1000, thin Mach-O __TEXT has vmaddr 0x1000/fileoff 0, and __DATA starts at vmaddr 0x101000/fileoff 0x100000. This explicitly corrects the earlier scratch-check method that read VAs directly against the universal FAT file without adding the slice offset.


Additional Mach-O metadata check on the extracted ARMv6 thin executable:
- 25 load commands; no LC_DYLD_INFO / LC_DYLD_INFO_ONLY rebase/bind stream.
- LC_ENCRYPTION_INFO reports cryptoff 0x1000, cryptsize 0xFF000, cryptid 0 (not encrypted).
- __TEXT,__text section has nreloc=0.
- LC_DYSYMTAB reports extreloff 0x1502EC, nextrel 0x2B4, locreloff 0, nlocrel 0. None of the 692 external-relocation entries address the 0x32000–0x35000 constructor code range; no entry points at 0x33FA4 or 0x343A4.
- Therefore the 0x343A4 word is not explained by a normal local relocation, dynamic rebase stream, encryption placeholder or external relocation in this Mach-O. The fifth callback candidate data at 0x105BC0 still has no direct constructor xref.

This closes those specific loader-fixup hypotheses as negative results; it does not explain the contradictory constructor path. Keep the ARMv6 runtime callback target Open.


## CannonAnimation vector producer — Game::turnEndBombard source/target pairs — 2026-12-10

**Confirmed in ARMv7 and ARMv6:** the first Game-owned CannonAnimation instance receives both vectors from Scene::Game::turnEndBombard(). This is the first concrete producer for the constructor-initialized CannonAnimation vector members +0x25C and +0x268.

Function entry:
- ARMv7: Scene::Game::turnEndBombard() at 0x1D0A8.
- ARMv6: Scene::Game::turnEndBombard() at 0x1DD3C.

The routine walks the 100-entry BASE_DATA array beginning at Game +0x5700. For a record whose type word at BASE_DATA +0x00 equals 4, it increments that record's counter at +0x24. If the incremented value is positive, it resets +0x24 to zero, calls GetBombardTarget(baseIndex), and stores the returned target index in source BASE_DATA +0x28. A return value of -1 does not append coordinates. A valid target appends two Vector2 values in the same iteration and in the same list order:

1. Source list (local std::vector<ipl::Vector2> at ARMv7 stack +132 / ARMv6 stack +132): the source bombard base's stored Vector2 at BASE_DATA +0x84. Push sites ARMv7 0x1D18C, 0x1D34C, 0x1D3EC, 0x1D48C; ARMv6 0x1DE20 and corresponding repeated loop sites.
2. Target list (second local vector at stack +120): the selected target BASE_DATA record's Vector2 at BASE_DATA +0x84. Push sites ARMv7 0x1D1A8, 0x1D368, 0x1D408, 0x1D4A8; ARMv6 0x1DE3C and corresponding repeated loop sites.

The loop starts at base index 0, advances one record at a time through the 100 BASE_DATA records, and exits after index 99. In the disassembly this is implemented as three compact scan paths: an initial index-0 path, paired index+1 / index+2 paths, and an index += 3 loop back to the first path. The pair is appended only when the type-4 counter passes its positive threshold and GetBombardTarget returns a valid index. No placeholder is appended for a missing target, so the two local vectors remain aligned by pair insertion.

When the source list is nonempty, the routine copies the two local vectors into the CannonAnimation object at Game +0x48D4:
- First vector → Game +0x4B30 = (Game +0x48D4) +0x25C. This is the source-bombard-base position list.
- Second vector → Game +0x4B3C = (Game +0x48D4) +0x268. This is the selected-target position list.

Exact vector assignment and play calls:
- ARMv7: source-list assignment 0x1D23C; target-list assignment 0x1D250; CannonAnimation::play() at 0x1D258.
- ARMv6: source-list assignment 0x1DED0; target-list assignment 0x1DEE4; CannonAnimation::play() at 0x1DEEC.

The object-relative offset arithmetic therefore matches the child-animation consumers already documented:
- CannonAnimation +0x25C is the ordered source position list consumed by playShotAnimation's middle child at +0xCC.
- CannonAnimation +0x268 is the ordered target position list consumed by playTargetAnimation's first child at +0x04 and playHitAnimation's third child at +0x194.

The producer also stores the local source-vector empty() result into CannonAnimation +0x278 (ARMv7 0x1D224; ARMv6 0x1DEB8). Since the copy/play block is only reached when the source vector is nonempty, the value written on that path is zero. It then calls CannonAnimation::play() and sets Game byte +0xA804 to one (ARMv7 store 0x1D268; ARMv6 0x1DEFC). The resource pointer at Game +0x5064 is lazily loaded through ipl::Texture::load() if null before the vectors are assigned. These state/texture operations are documented as machine-level effects; their higher-level names are not inferred here.

**Architecture agreement:** both slices use BASE_DATA +0x84 as the Vector2 source, preserve source/target insertion order, assign to Game +0x48D4-relative offsets +0x25C/+0x268, call the same CannonAnimation::play() entry, and set Game +0xA804. Paired ARM addresses are above.

**Open:** this proves one producer for the first Game-owned CannonAnimation object. It does not yet identify every writer to these vector members, prove which other CannonAnimation instances receive vectors, or establish the precise coordinate transform applied between BASE_DATA +0x84/+0x88 and screen space. Keep the two Vector2 arrays numerically represented and paired; do not collapse them into one list or sort either list independently.


## Additional CannonAnimation vector producers — Script playLava and playCannonEffect — 2026-12-10

The whole-binary audit found two more real runtime producers, both in ARMv7 and ARMv6. They belong to different CannonAnimation owners; neither writes the first Game-owned instance at Game +0x48D4.

### Second Game-owned CannonAnimation — Script::playLava(int,int)

This object is based at Game +0x4B68:
- Game constructor creates it at ARMv7 0x3283C / ARMv6 0x3390C.
- Its vector triples are object-relative +0x25C/+0x260/+0x264 and +0x268/+0x26C/+0x270.
- It is distinct from the first CannonAnimation at Game +0x48D4.

Script::playLava entry:
- ARMv7: 0x728BC.
- ARMv6: 0x740E8.

The function obtains the parent Game pointer from the Script object and lazily loads the shared Game texture pointer at Game +0x5064 if it is null. It then prepares the second Game CannonAnimation:
- stores mode 1 at Game +0x4DE0 = CannonAnimation(Game+0x4B68) +0x278 (ARMv7 0x72A88; ARMv6 0x742B8);
- stores the Game +0x5064 texture pointer at Game +0x4B68 (ARMv7 0x72A8C; ARMv6 0x742B4);
- creates a one-element Vector2 vector from its first local coordinate pair and assigns it to Game +0x4DC4 = object +0x25C (ARMv7 operator= 0x72ABC; ARMv6 0x742E8);
- creates a second one-element Vector2 vector from a different local coordinate pair and assigns it to Game +0x4DD0 = object +0x268 (ARMv7 operator= 0x72AF4; ARMv6 0x74320);
- calls CannonAnimation::play() on Game +0x4B68 (ARMv7 0x72B60; ARMv6 0x7438C);
- sets Game byte +0xA805 to 1 (ARMv7 0x72B78; ARMv6 0x743A4).

The two local coordinate pairs are constructed through create1Vector; their exact numeric branch logic remains in the raw function. The second argument selects several branches (values 1, 3, 4, 5 and 7 are explicitly compared in both slices); preserve the input selectors and generated Vector2 floats instead of assigning names such as source/target or compass positions without a separate consumer trace.

Mode 1 is the CannonAnimation shot path. CannonAnimation::play() reads owner +0x278 and tail-dispatches mode 1 to playShotAnimation; when the shot child completes, updateShotAnimation calls playHitAnimation, which consumes the paired +0x268 list. Thus, for this producer, +0x25C feeds the shot child and +0x268 feeds the follow-up hit child. Unlike turnEndBombard, these one-element vectors are calculated locally from playLava arguments and must not be described as a BASE_DATA source/target pair.

The second Game Cannon is updated from Game::updateLavaAnimation (ARMv7 entry 0x16364, CannonAnimation::update call 0x16388; ARMv6 entry 0x16E98, update call 0x16EBC). The Game byte +0xA805 gates the call; after update, a nonzero byte at Game +0x4DF4 (CannonAnimation +0x28C) clears +0xA805. Game::draw draws this instance when its corresponding presentation branch is active (ARMv7 draw call 0x3DEF4; ARMv6 0x3F1E0). Keep the update flag and the CannonAnimation object mode field as separate members.


### Coordinate inputs in Script::playLava — confirmed comparisons, semantic labels remain open


### Exact local Vector2 formulas in Script::playLava

The ARMv7 VFP sequence and literal pool resolve the two one-element vectors without assigning them screen/world names.

**Vector assigned to CannonAnimation +0x25C** (local source at stack +0x6C/+0x70):
- If the BASE_DATA matrix match was found, the loaded pair at BASE_DATA +0x84/+0x88 is transformed as `(x + 80.0f, y + 64.0f)`.
- If no BASE_DATA record matches, the native literal defaults produce `(160.0f, 64.0f)`.
- ARMv7 matched loads: 0x72984/0x72988; no-match defaults: VFP literal loads 0x729B4/0x729B8. The additions are 0x729CC and 0x729D8; results are stored at stack +0x6C/+0x70 by 0x729D4/0x729E0.
- ARMv7 literals: 0x72D10=0.0f, 0x72D14=80.0f, 0x72D18=64.0f.
- ARMv6 uses raw VFP words at 0x741B0/0x741B4 for the matched BASE_DATA load and 0x741E0/0x741E4 plus 0x741E8/0x741EC for the defaults/addition setup. Its matching literals are 0x7453C=0.0f, 0x74540=80.0f, 0x74544=64.0f. The later VFP additions/stores are raw words 0x741F8, 0x741FC, 0x7420C and 0x74210. The register/branch shape and constants match ARMv7; preserve the raw words alongside the reconstructed result.

**Vector assigned to CannonAnimation +0x268** (local point at stack +0x64/+0x68):
- It is initialized to (0,0) before the selector branches (ARMv7 0x729DC/0x729E4; ARMv6 0x74204/0x74208).
- The only four branch pairs that replace it are:

| Argument 1 | Argument 2 | Resulting Vector2 |
|---:|---:|---:|
| 1 | 1 | (344.0f, 264.0f) |
| 3 | 3 | (664.0f, 552.0f) |
| 5 | 4 | (984.0f, 696.0f) |
| 7 | 5 | (1304.0f, 840.0f) |
| Other pairs | Other pairs | (0.0f, 0.0f) |

The two integer arguments are therefore not two independently named modes: the routine first uses (arg1-1,arg2-1) as a BASE_DATA matrix lookup, then the exact argument pair selects one of four literal Vector2 alternatives. Other pairs leave the initialized zero point unchanged.

ARMv7 literal values are at 0x72D30=264, 0x72D34=344, 0x72D38=552, 0x72D3C=664, 0x72D40=696, 0x72D44=984, 0x72D48=840 and 0x72D4C=1304. The branch/load PCs are 0x729EC–0x72A58. ARMv6 contains the same four pair comparisons at 0x74218–0x74284 and the matching literal words at 0x74560=264, 0x74564=344, 0x74568=552, 0x7456C=664, 0x74570=696, 0x74574=984, 0x74578=1304 and 0x7457C=840.

**Confirmed:** all four literal coordinate pairs, the (0,0) default, and the BASE_DATA-derived first vector formula match across both ARM slices. **Open:** what coordinate frame these floats inhabit and which downstream conversion, if any, maps them into the YAS draw coordinate frame.


The two integer arguments are saved separately at entry (ARMv7 0x728D4/0x728D8; ARMv6 0x740FC/0x74100). In the BASE_DATA scan the routine compares:
- argument 1 minus one against each candidate record's signed/native 32-bit matrix field at BASE_DATA +0x7C (ARMv7 representative comparison 0x729A4–0x729A8; ARMv6 0x741D0–0x741D8);
- argument 2 minus one against BASE_DATA +0x80 (ARMv7 initial scan compare 0x72974–0x7297C; ARMv6 corresponding 0x7419C–0x741AC).

On a matching record, it loads the stored position pair from BASE_DATA +0x84/+0x88 (ARMv7 0x72984/0x72988; ARMv6 equivalent raw VFP loads around 0x741B0–0x741B4). The matrix-match search advances records by 0xB4 and covers the 100-entry BASE_DATA region.

After this scan, both integer arguments are also used as selectors in the local Vector2 construction:
- argument 1 is compared with 1 at ARMv7 0x729C8; this chooses whether the second-stage branch logic at 0x729EC onward runs;
- argument 2 is compared with 1, 3, 4, 5 and 7 (ARMv7 0x729F0, 0x72A0C, 0x72A28, 0x72A44; corresponding ARMv6 comparisons 0x7421C, 0x74238, 0x74254, 0x74270);
- those branches load distinct literal float components into the local point at stack +0x64/+0x68; the base-derived point is held at stack +0x6C/+0x70 and is added to literal VFP constants before create1Vector.

The same arguments therefore participate both in BASE_DATA matrix matching and in the subsequent numeric point-selection branches. The code does not establish source/target, origin/center, or screen-space names for these generated positions. Retain the two arguments and local vectors as raw numeric values until the complete literal/transform relation is separately reconstructed. ARMv6 VFP instructions are rendered as .long in the current llvm disassembly, but the compare/branch structure and vector assignment destinations match ARMv7.

### Script-owned CannonAnimation — Script::playCannonEffect(int,int)

A third, separate CannonAnimation is embedded in Script at +0x888:
- Script constructor creates it at ARMv7 0x71204 / ARMv6 0x72A30.
- With Script itself embedded in Game at Game +0x04, this owner's absolute Game-relative offset is Game +0x88C. This is not either of the two Game-owned CannonAnimation objects above.

playCannonEffect entry:
- ARMv7: 0x72460.
- ARMv6: 0x73C88.

It retrieves the parent Game pointer from Script, obtains the shared texture pointer at Game +0x5064 (loading it if necessary), and searches BASE_DATA for a record whose matrix coordinates at +0x7C/+0x80 match the two command arguments after subtracting one. When the matching record is found, the function reads its stored position at BASE_DATA +0x84/+0x88 to form a Vector2. The function then:
- stores mode 2 at Script +0xB00 = Script-owned CannonAnimation +0x278 (ARMv7 0x72580; ARMv6 0x73DA8);
- stores Game +0x5064 at Script +0x888 (ARMv7 0x7258C; ARMv6 0x73DB4);
- creates a one-element Vector2 list and assigns it to Script +0xAF0 = object +0x268 (ARMv7 operator= 0x725AC; ARMv6 0x73DD8);
- calls CannonAnimation::play() on Script +0x888 (ARMv7 0x725F4; ARMv6 0x73E1C).

This path writes +0x268 only; it does not populate Script-owned CannonAnimation +0x25C. Mode 2 dispatches directly to playHitAnimation, which consumes +0x268. The raw function has additional fallback coordinate values for branches without a matching BASE_DATA point; the matched-base read above is confirmed, but do not claim every call must find a record.

The Script draw wrapper is drawCannonEffect() const:
- ARMv7 entry 0x70EE4; ARMv6 entry 0x72710.
- It returns immediately when the aliased byte Script +0xB14 = (Script +0x888) +0x28C is nonzero. This is CannonAnimation's own completion/inactive byte, not a separately controlled draw flag.
- Otherwise it calls CannonAnimation::draw() on Script +0x888 (ARMv7 call 0x70F00; ARMv6 0x7272C).

Script::playCannonEffect calls CannonAnimation::play() on Script +0x888; that method clears the aliased +0xB14/+0x28C byte to zero. The final hit-animation completion sets it back to one. The draw gate is therefore driven by the CannonAnimation lifecycle itself, not by an independent Script field writer. Do not equate it with Game +0xA805.



## Real opcode-18 Cannon command census — all four playLava literal branches — 2026-12-10

The four indexed source DATs were parsed with the repository's native event-directory/event-payload layout: post-span control byte, its mode prefix, 256 chained signed-BE16 cursor reads, then 30-byte descriptors and nested marker/length/payload strings. Exactly 66 of 78 sections reach event parsing; the other 12 are the already documented mode3/control7-or11 non-advancing sections.

Source pack SHA-256 values used:
- map.dat: b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177
- trial_map.dat: 4a525f3b33e4b13f96411016e296b9fa6f31c619dfded0069dd3219c4c8be37c
- tgs2009_map.dat: aff37299e0fa4bf6711b60a5853d0853b6f659a3532f9315bc77a3cba09630ca
- freemap.dat: 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089

### Census result

Across all 66 terminating sections:
- selector10 / mode0 (playCannonEffect): **0 commands**;
- selector16 / mode0 (playLava): **4 commands**, all in freemap.dat section 28 (one-based), event descriptor index5 (zero-based, event type4).
- No selector10/16 commands were found in map.dat, trial_map.dat or tgs2009_map.dat. No other selector16 command occurs in the remaining Free Map sections.

All four raw command strings are 12 bytes and use the exact same type-4 descriptor:

`04041303010100000000000000000000000001270f000000000000000000`

| Nested command index | Raw command hex | Selector +2 | Mode +4 | Bytes +5/+6 |
|---:|---|---:|---:|---|
| 5 | `120010000001010000000001` | 16 | 0 | (1,1) |
| 12 | `120010000003030000000001` | 16 | 0 | (3,3) |
| 20 | `120010000005040000000001` | 16 | 0 | (5,4) |
| 27 | `120010000007050000000001` | 16 | 0 | (7,5) |

This one bundled event therefore exercises all four literal argument-pair branches in Script::playLava. The observed four coordinates are not hypothetical branches only.

### Matching each real command against its own section's BASE_DATA

The same section's 100 input BASE_DATA records start at section offset 0x1F and are 14 bytes each. MapData::LoadMapData initializes every runtime record's matrix pair and position by index, including empty records:
- matrix_x = index % 10, stored at BASE_DATA +0x7C;
- matrix_y = index / 10, stored at BASE_DATA +0x80;
- BASE_DATA +0x84 = 160*matrix_x + 240;
- BASE_DATA +0x88 = 144*matrix_y + 160.

The command callees compare (arg1-1,arg2-1) against those matrix fields. The four pairs resolve as follows in freemap.dat section28:

| Command pair | Matched BASE_DATA index | Raw 14-byte record | Type / owner | Position at +0x84/+0x88 |
|---|---:|---|---|---|
| (1,1) | 0 | `02ff0aff0aff01000e000c000d00` | type2 / owner -1 | (240,160) |
| (3,3) | 22 | `00ff050cffff1700000000000000` | type0 / owner -1 | (560,448) |
| (5,4) | 34 | `ffff01ffffffff00000000000000` | type -1 (empty) / owner -1 | (880,592) |
| (7,5) | 46 | `00ff0524ffff2f000d0a0f0a0000` | type0 / owner -1 | (1200,736) |

**Important empty-slot result:** pair (5,4) maps to BASE_DATA index34, whose type byte is -1 (empty). Nevertheless the native playLava scan matches it by +0x7C/+0x80 and reads +0x84/+0x88; it does not test BASE_DATA +0x00 for occupancy before accepting the coordinate match. MapData initializes matrix coordinates and derived +0x84/+0x88 for the full 100-record array, including empty slots. This is confirmed by the scan's loads/compare at ARMv7 0x72974–0x72988 and 0x72998–0x729AC, paired ARMv6 0x741A0–0x741B8 and 0x741C8–0x741DC, plus the 100-row BASE_DATA initialization documented in MAP_RECORD_NOTES.md. Do not add an occupancy filter in a port.

### Resulting two Vector2 values for these four actual commands

Combining the matched BASE_DATA point with the already proven playLava arithmetic (+80,+64), and the second literal point table, the four actual pairs are:

| Command bytes +5/+6 | Vector assigned to +0x25C | Vector assigned to +0x268 | Delta (+0x268 minus +0x25C) |
|---|---|---|---|
| (1,1) | (320,224) | (344,264) | (24,40) |
| (3,3) | (640,512) | (664,552) | (24,40) |
| (5,4) | (960,656) | (984,696) | (24,40) |
| (7,5) | (1280,800) | (1304,840) | (24,40) |

Thus all four real selector16 payloads are **matching** BASE_DATA coordinate pairs, not playLava's no-match fallback. The first and second vectors differ by the same numeric offset (24,40) for every bundled occurrence. This is a data relation only; do not infer a named direction, cannon origin, screen-space anchor or visual meaning from it.

The selector10/playCannonEffect path has no demonstrated event-payload example in the 66 terminating sections. Its (0,0) no-match fallback and matched BASE_DATA path remain code-confirmed but are not exercised by these supplied nested event strings.
### Event command caller contract — Script::effectScript to both producers

The producer call inputs are now confirmed at the Script opcode-18 dispatcher in both slices:

- ARMv7 Script::effectScript entry: 0x72E64; ARMv6 entry: 0x746A0.
- It reads signed selector byte +2, signed placement/mode byte +4, and unsigned coordinate bytes +5/+6.
- It reaches the coordinate producer branch only for selector >9 with mode byte +4 exactly 0. Mode1 exits without starting this effect path; mode2 has a separate selector-11-only branch.
- Selector10 calls Script::playCannonEffect with the two coordinate bytes unchanged: ARMv7 call 0x72F1C; ARMv6 call 0x74758. The setup immediately before the call reloads r1 from command +5 and r2 from command +6.
- Selector16 calls Script::playLava with those same two unsigned bytes unchanged: ARMv7 call 0x72FE8; ARMv6 call 0x74824. The call setup likewise reloads r1 from +5 and r2 from +6.

Thus the event command wire fields are the raw unsigned pair (+5,+6), while the two producer routines independently perform their own matrix-match compare against (arg1-1,arg2-1). Do not apply a second subtract-one in the event parser or before calling the native-equivalent producer. Byte +10 remains the separate optional state-18 completion flag processed after the effect-specific branch.

### Exact matched-point and no-match behavior in Script::playCannonEffect

The complete coordinate fallback is now confirmed in both ARM slices:

- At entry the function initializes the local X/Y words at stack +0x50/+0x54 to integer zero (ARMv7 0x724E8–0x724F0; ARMv6 0x73D10–0x73D18).
- It scans BASE_DATA, comparing argument 1 minus one with candidate +0x7C and argument 2 minus one with +0x80. The paired comparisons are ARMv7 0x72520–0x72530 and 0x72550–0x72564; ARMv6 0x73D48–0x73D58 and 0x73D78–0x73D8C.
- On a match, it copies the selected record's +0x84 and +0x88 words into stack +0x50/+0x54 (ARMv7 0x72534–0x72540; ARMv6 0x73D5C–0x73D68).
- If all 100 records are exhausted without a match, neither initialized word is replaced. The function still calls create1Vector with the stack pair and assigns the resulting one-element vector to Script +0xAF0 (CannonAnimation +0x268), selects mode2, and calls CannonAnimation::play.

Therefore this producer's Vector2 is exactly the matched BASE_DATA stored position (+0x84,+0x88), or (0,0) on no match. A no-match path is not a skipped command and is not an invalid-vector branch. The current evidence does not establish whether the game-facing caller normally supplies coordinates that always match. Paired ARM code and object assignment details are listed above.

### CannonAnimation::play mode dispatch — confirmed owner-relative meaning

The dispatcher at ARMv7 0xD7AF4 / ARMv6 0xD9840 reads object +0x278:
- 0 → playTargetAnimation (uses +0x268);
- 1 → playShotAnimation (uses +0x25C; completion chains to playHitAnimation using +0x268);
- 2 → playHitAnimation (uses +0x268);
- any other value returns without selecting one of these animations.

This is why the three producers must be kept separate:
- first Game-owned instance (Game +0x48D4): turnEndBombard sets mode 0 and provides two aligned lists from BASE_DATA +0x84;
- second Game-owned instance (Game +0x4B68): Script::playLava sets mode 1 and provides two one-element calculated lists;
- Script-owned instance (Script +0x888): Script::playCannonEffect sets mode 2 and provides only +0x268.

**Exhaustive-write status:** the owner-specific code paths above confirm three runtime producer families. Same numeric displacements +0x25C/+0x268 elsewhere in the whole binary belong to other types (including Event::Map, AttackAnimation and Scene::Config) and must not be attributed to CannonAnimation without proving the owner pointer. Additional indirect/alias writers, if any, remain Open until every class-specific copy/assignment path is accounted for.

## CannonAnimation target/hit Vector2 list checkpoint — 2026-12-10

The CannonAnimation target path now has an exact owner-vector offset in both ARM slices. playTargetAnimation is ARMv7 0xD7760 / ARMv6 0xD94AC. It checks CannonAnimation +0x268 (V7 0xD77B4–0xD77C0; V6 0xD9500–0xD950C), asserts if empty, installs owner callback +0x27C into the first embedded Animation at +0x04 (setRangeCheckFunction V7 0xD7850; V6 0xD959C), then calls setPositions from vector +0x268 (V7 0xD78DC; V6 0xD9628), setVisible(true), play(1).

The same +0x268 vector is read by playHitAnimation and passed to the third embedded Animation at +0x194/+404 (V7 setRange call 0xD7A00 and setPositions 0xD7AA4; V6 0xD974C / 0xD97F0). The middle/shot child uses the distinct vector +0x25C and child +0xCC/+204. The constructor initializes two vector triples: +0x25C/+0x260/+0x264 and +0x268/+0x26C/+0x270. No producer of the second vector has been found yet; its source and meaning remain Open.


## CannonAnimation update/draw dispatch and owner-specific gates — 2026-12-10

The direct-call census of CannonAnimation::update() and CannonAnimation::draw() now identifies all three owner instances in the retained ARMv7/ARMv6 disassemblies. The same numeric fields are not shared across instances; each has its own update/draw path.

### First Game-owned CannonAnimation — Game +0x48D4 / mode0

- Runtime updater: Scene::Game::BombardFunc(), ARMv7 entry 0x1BE44 / ARMv6 0x1CABC.
- Its Cannon-update gate reads byte Game +0xA804 at ARMv7 0x1BE58–0x1BE64; if zero, the Cannon update branch is skipped. The matching ARMv6 gate loads the +0xA804 offset from its literal and checks it at 0x1CACc–0x1CADC.
- Normal update branch passes object pointer Game +0x48D4 to CannonAnimation::update(): ARMv7 call 0x1BEE0; ARMv6 call 0x1CB58. There is a separate stage-index-39 branch in BombardFunc; do not model that branch as an unconditional normal update.
- After update, BombardFunc checks byte at Game +0x4B60 (CannonAnimation +0x28C). When the native completion/cleanup path is taken, it scans the BASE_DATA target markers at +0x28 and clears the Game +0xA804 presentation gate at ARMv7 0x1C914–0x1C920; the ARMv6 matching loop returns through its corresponding end/clear branch.
- Draw path: Scene::Game::DrawGamePlay() ARMv7 entry 0x3DE00 reads Game +0xA804 at 0x3DEC0–0x3DECC and draws Game +0x48D4 at 0x3DED8 only when nonzero. ARMv6 DrawGamePlay entry 0x3F0EC reads the same byte at 0x3F1AC–0x3F1B8 and draws the same object at 0x3F1C4 only when nonzero.
- Per-update caller: updateGamePlay() V7 0x30B2C calls BombardFunc at 0x30DDC; V6 0x31B5C calls it at 0x31E0C. The Cannon update is therefore in the eligible process-9 GamePlay update sequence.

### Second Game-owned CannonAnimation — Game +0x4B68 / mode1

- Runtime updater: Scene::Game::updateLavaAnimation(), ARMv7 entry 0x16364 / ARMv6 0x16E98.
- It reads Game +0xA805 and returns immediately when zero (V7 0x1636C–0x1637C; V6 0x16EA0–0x16EB0). When nonzero, it passes Game +0x4B68 to CannonAnimation::update() (V7 0x16388; V6 0x16EBC).
- After update it checks Game +0x4DF4 (this CannonAnimation +0x28C); if nonzero, it clears Game +0xA805 (V7 0x1638C–0x1639C; V6 0x16EC0–0x16ED0).
- Draw path: DrawGamePlay reads Game +0xA805 (V7 0x3DEE0–0x3DEE8; V6 0x3F1CC–0x3F1D4) and draws Game +0x4B68 at V7 0x3DEF4 / V6 0x3F1E0 only when nonzero.
- Per-update caller: updateGamePlay() calls updateLavaAnimation after BombardFunc at V7 0x30DE4 and V6 0x31E14. Game +0xA805 is independent from the first instance's +0xA804.

### Script-owned CannonAnimation — Script +0x888 / mode2

- Runtime updater: Script::EffectFunc(), ARMv7 entry 0x733A8 / ARMv6 0x74BF0. It reads Script +0xB14 = (Script +0x888) +0x28C before checking Script +0x110. If the aliased CannonAnimation completion byte is zero, it passes Script +0x888 to CannonAnimation::update() at V7 0x733C8 / V6 0x74C10. If it is nonzero, it skips the already-completed Cannon update. Only after this update gate does EffectFunc test state +0x110 == 18 and dispatch its separate base-point/base-cursor effect updater.
- EventCtrl calls EffectFunc on its ordinary update chain: V7 call 0x73C3C; V6 call 0x75480. This is independent of whether the current Script operation state is 18; the +0xB14 check and Cannon update precede that state comparison.
- Draw path: Script::drawCannonEffect() const V7 0x70EE4 / V6 0x72710 reads the same aliased Script +0xB14/CannonAnimation +0x28C byte. Nonzero returns without drawing; zero calls CannonAnimation::draw() on Script +0x888 at V7 0x70F00 / V6 0x7272C. CannonAnimation::draw() independently checks its own +0x28C too; both gates observe identical storage.
- Game::DrawGamePlay invokes Script::drawCannonEffect at V7 0x3DF28 / V6 0x3F214. Therefore its draw path is in the GamePlay draw sequence, while its update path is reached through EventCtrl.

### Direct update/draw caller census

Direct owner-specific CannonAnimation::update() calls in the two retained slices are exactly:

| Owner | ARMv7 call | ARMv6 call |
|---|---:|---:|
| Game +0x48D4 in BombardFunc | 0x1BEE0 | 0x1CB58 |
| Game +0x4B68 in updateLavaAnimation | 0x16388 | 0x16EBC |
| Script +0x888 in EffectFunc | 0x733C8 | 0x74C10 |

Direct CannonAnimation::draw() calls are exactly:

| Owner | ARMv7 call | ARMv6 call |
|---|---:|---:|
| Game +0x48D4 in DrawGamePlay | 0x3DED8 | 0x3F1C4 |
| Game +0x4B68 in DrawGamePlay | 0x3DEF4 | 0x3F1E0 |
| Script +0x888 via drawCannonEffect | 0x70F00 | 0x7272C |

No fourth CannonAnimation owner-specific direct update/draw call was found in the complete retained ARMv7/ARMv6 call lists. The matching +0x25C/+0x268 data members on Event::Map, AttackAnimation and Scene::Config remain separate object types.

**Confirmed:** all three owners have distinct update/draw routes. The two Game-owned instances use separate Game-level presentation/update bytes +0xA804/+0xA805. The Script-owned instance's Script +0xB14 read is an exact alias of its own CannonAnimation +0x28C completion byte, so no independent Script writer exists. **Open:** full initializer/writer inventory for Game +0xA804/+0xA805 and any exceptional scene path invoking additional draw/update wrappers.

## CannonAnimation +0x28C completion byte — constructor, play reset, final hit writer — 2026-12-10

A complete direct-reference search of both retained disassemblies found the following owner-relative +0x28C accesses in CannonAnimation itself. The same member is present in all three CannonAnimation instances; each object's own address supplies a separate byte.

### Initialization

CannonAnimation::C2:
- ARMv7 entry 0xD7614; after initializing child Animation members and the two Vector2 vector triples, it stores byte 1 at object +0x28C at 0xD7724.
- ARMv6 entry 0xD9360; the equivalent store of byte 1 is at 0xD9470.
- It also initializes +0x278 (mode) to 0, +0x27C (callback object storage) to zero, +0x28D to zero, and +0x290 to zero. The initial +0x28C=1 means the new object begins inactive/completed for its update/draw short-circuit.

### Starting a play chain clears completion

CannonAnimation::play:
- ARMv7 entry 0xD7AF4; reads +0x278 and stores byte 0 into +0x28C at 0xD7B30 before dispatching mode0/1/2.
- ARMv6 entry 0xD9840; stores byte 0 into +0x28C at 0xD987C.
- It also clears the 32-bit progress field +0x290 to zero. It then dispatches mode0 to playTargetAnimation (+0x28D=1), mode1 to playShotAnimation (+0x28D=0), or mode2 to playHitAnimation (+0x28D=0). Unsupported modes return after the common +0x28C/+0x290 reset.

### Only the final hit-animation completion sets +0x28C back to one

CannonAnimation::updateHitAnimation:
- ARMv7 entry 0xD7504; updates child Animation at owner +0x194, calls isPlayEnd() at 0xD7520, and returns unchanged while the child is not finished. On true, it stores byte 1 into owner +0x28C at 0xD7534, then closes that child at 0xD7538.
- ARMv6 entry 0xD9250; updates child +0x194 at 0xD9264, calls isPlayEnd() at 0xD926C, and on true stores byte 1 into owner +0x28C at 0xD9280 before closing the child at 0xD9284.

The target and shot completion functions do not write +0x28C. Target completion chains to playShotAnimation; shot completion chains to playHitAnimation; the hit child is the final stage that sets the byte back to 1. This applies to the complete mode0 target→shot→hit chain, mode1 shot→hit chain, and mode2 hit-only chain.

### The byte gates both update and draw

CannonAnimation::update:
- ARMv7 entry 0xD7BC0 loads +0x28C at 0xD7BC0 and returns immediately when nonzero at 0xD7BC8; with zero it dispatches using +0x278 to updateTargetAnimation, updateShotAnimation or updateHitAnimation.
- ARMv6 entry 0xD990C loads +0x28C at 0xD990C and returns immediately when nonzero at 0xD9914; with zero it dispatches on +0x278 at 0xD9918 onward.

CannonAnimation::draw() const:
- ARMv7 entry 0xD75A4 loads +0x28C at 0xD75AC and returns at 0xD75B4 when nonzero. When zero, it chooses the child Animation by mode +0x278 and calls that child's draw().
- ARMv6 entry 0xD92F0 loads +0x28C at 0xD92F8 and returns at 0xD9300 when nonzero; its mode dispatch follows at 0xD9304 onward.

### Exhaustive direct access result

In the full ARMv7 listing the direct owner-relative byte accesses are: constructor store 0xD7724, play reset 0xD7B30, final hit completion store 0xD7534, draw load 0xD75AC, update load 0xD7BC0. ARMv6: constructor store 0xD9470, play reset 0xD987C, final hit completion store 0xD9280, draw load 0xD92F8, update load 0xD990C. No other direct CannonAnimation +0x28C load/store occurs in either slice.

**Confirmed:** +0x28C is the CannonAnimation chain's completed/inactive byte: constructor sets it, play clears it, final hit completion sets it, and update/draw both short-circuit while it is set. This writer belongs to the CannonAnimation object itself, so the same function handles the first Game, second Game, and Script-owned instances. The owner-side Game +0xA804/+0xA805 bytes are separate presentation/update gates cleared by their respective Game owner paths after observing the embedded +0x28C.

**Open:** exhaustive read/write/save/restore and initialization inventory for Game +0xA804 and Game +0xA805. Script +0xB14 is no longer an independent field: it aliases Script CannonAnimation +0x28C exactly and inherits its constructor/play/completion lifecycle.

## Script +0xB14 is an alias of Script CannonAnimation +0x28C — 2026-12-10

This resolves the apparent missing Script +0xB14 writer without inventing a separate flag. The Script-owned CannonAnimation object begins at Script +0x888. Adding its native completion-byte offset +0x28C gives:

`Script + 0x888 + 0x28C = Script + 0xB14`

Thus the two Script-level loads documented in EffectFunc and drawCannonEffect are reads of the exact same byte already managed by CannonAnimation:
- V7 EffectFunc read 0x733B0; drawCannonEffect read 0x70EEC.
- V6 EffectFunc read 0x74BF8; drawCannonEffect read 0x72718.

The child constructor at Script +0x888 calls CannonAnimation::C2 (constructor entries V7 0xD7614 / V6 0xD9360), which initializes +0x28C to1. Script::playCannonEffect calls CannonAnimation::play(), which clears that byte to0 (V7 0xD7B30 / V6 0xD987C). The final hit child sets it back to1 after isPlayEnd (V7 0xD7534 / V6 0xD9280). No additional store to Script +0xB14 is required or expected.

EffectFunc's pre-check and CannonAnimation::update's own +0x28C check are consequently redundant reads of the same state. drawCannonEffect's wrapper and CannonAnimation::draw's own early return likewise read the same storage. There is no separate Script-owned visibility/disable state at +0xB14.

**Confirmed:** exact address alias, full writer lifecycle and redundant wrapper/member gates. This corrects the former note/handoff framing that treated +0xB14 as a separate owner gate. Preserve the alias explicitly in a portable layout; do not allocate another bool for +0xB14.

## Game Cannon owner gates — GameSceneInit reset and A804 suspend round-trip — 2026-12-10

The owner-side Game bytes +0xA804 and +0xA805 are initialized by Game::GameSceneInit(). This reset is distinct from the embedded CannonAnimation +0x28C constructor/play/completion lifecycle.

### GameSceneInit clears both Game owner flags

Game::GameSceneInit entries:
- ARMv7: 0x38034.
- ARMv6: 0x391A0.

Within the common setup block:
- Game +0xA804 is cleared to zero at ARMv7 0x380DC and ARMv6 0x39250.
- Game +0xA805 is cleared to zero at ARMv7 0x380EC and ARMv6 0x39244.

ARMv7 computes the second byte offset as A804+1; ARMv6 loads A804 from literal 0x392B8, derives A805 by +1, then stores zero through both offsets. The two clears are separate stores to adjacent Game bytes. GameSceneInit also sets process 2 near its tail (V7 0x38134; V6 0x392A0). Thus whenever GameSceneInit runs, any prior Cannon owner-level presentation gate is reset before the new Game process begins.

### Game +0xA804 is explicitly included in the suspend scalar vector

Game::suspendSave entries: ARMv7 0x2BBAC / ARMv6 0x2CAEC.
- ARMv7 loads byte Game +0xA804 at 0x2BF4C and calls vector<int>::push_back at 0x2BF60 (the saved byte has been widened through the vector value slot).
- ARMv6 loads offset 0xA804 from literal 0x2D848 at 0x2CE80, reads the byte from the Game object at 0x2CE90, stores it into the temporary vector value at 0x2CE9C, then pushes it at 0x2CEA0.

During Game::suspendLoad, the saved integer is normalized to a boolean before it is written back:
- ARMv7: load saved value at 0x38B88, compare with zero and produce 0/1 at 0x38B8C–0x38B90, then store byte to Game +0xA804 at 0x38B94.
- ARMv6: load saved value at 0x39D50, compare with zero and produce 0/1 at 0x39D58–0x39D5C, offset literal 0x3A790 supplies 0xA804, and store byte at 0x39D64.

This is an exact save/restore path for the first Game Cannon owner gate. Preserve it as a normalized boolean in the suspend model, not as the CannonAnimation +0x28C byte.

### Exact suspend-vector element index for Game +0xA804

The vector object passed to each `std::vector<int>::push_back` call is the same stack-backed object at `sp + 19712 + 156` throughout this sequence. It is reserved before the first push (ARMv7 `0x2BD90`; ARMv6 `0x2CCCC`). `reserve()` allocates capacity but does not increment vector size. The first push is the following call, so the count starts at element zero.

ARMv7 first 15 push_back call sites, in exact order:
`0x2BDB0, 0x2BDD0, 0x2BDE8, 0x2BE00, 0x2BE18, 0x2BE30, 0x2BE48, 0x2BE60, 0x2BE78, 0x2BE90, 0x2BEA8, 0x2BECC, 0x2BF0C, 0x2BF24, 0x2BF38`.

The next call at ARMv7 `0x2BF60` pushes the widened byte loaded from Game +0xA804 at `0x2BF4C`. Therefore +0xA804 is **zero-based vector element 15** (the 16th integer), at byte offset `15*4 = 0x3C` from the start of this vector's data.

ARMv6 first 15 push_back call sites, in exact order:
`0x2CCF0, 0x2CD10, 0x2CD28, 0x2CD40, 0x2CD58, 0x2CD70, 0x2CD88, 0x2CDA0, 0x2CDB8, 0x2CDD0, 0x2CDE8, 0x2CE0C, 0x2CE4C, 0x2CE64, 0x2CE78`.

The next call at ARMv6 `0x2CEA0` pushes the byte read from Game +0xA804 at `0x2CE90`. This independently gives the same zero-based element 15 / byte offset 0x3C.

The corresponding suspendLoad cursor has already advanced past the saved scalar fields to this slot when it reads the `+0x2C` word from its current vector reader pointer: ARMv7 `0x38B80–0x38B88`; ARMv6 `0x39D48–0x39D50`. It then normalizes to 0/1 and stores to Game +0xA804 at V7 `0x38B94` / V6 `0x39D64`. This cross-check confirms the writer's vector position and reader's position refer to the same entry.

**Confirmed:** A804 is suspend vector element15 (byte offset0x3C), with fifteen preceding pushes and no hidden leading vector element. Preserve its bool normalization on restore.
### suspendLoad process branches that reset or preserve the restored Game +0xA804 flag

The saved Game +0xA804 byte is restored at V7 0x38B94 / V6 0x39D64 before suspendLoad dispatches the saved process at Game +0xA844. The complete process-switch region contains exactly three calls to GameSceneInit() in each architecture. Because GameSceneInit clears both +0xA804 and +0xA805, these calls define which restored owner flags are reset after the A804 restore.

**Branches that call GameSceneInit after the restore:**

| Saved process | ARMv7 | ARMv6 | Resulting process / follow-up |
|---:|---:|---:|---|
| 0 | GameStart(false) 0x393D8; GameSceneInit 0x393E0 | GameStart(false) 0x3A5A8; GameSceneInit 0x3A5B0 | Sets process0 and calls IntroductionText::show(restored stage index) |
| 2, 3 or 4 | GameStart(false) 0x39418; GameSceneInit 0x39420 | GameStart(false) 0x3A5E8; GameSceneInit 0x3A5F0 | Sets process2, then applies the restored selector/stage-index branch |
| 1, but only when nonzero-selector stage-mask test fails | GameStart(false) 0x394F8; GameSceneInit 0x39500 | GameStart(false) 0x3A6C8; GameSceneInit 0x3A6D0 | Rebuilds the Game state and sets process2 |

**Branches without a later GameSceneInit:**

- Saved process1 with selector0: RunStartScript at V7 0x394AC / V6 0x3A67C, then the selector0 success branch returns to Manager without GameStart(false)/GameSceneInit.
- Saved process1 with nonzero selector and a passing stage-mask bit (stage index29..36, `(1 << (stage-29)) & 0xBF` nonzero): follows the success return; no GameSceneInit.
- Saved process5 or6: RunStartScript V7 0x39534 / V6 0x3A704, then set process5/BaseSelectInfo; no GameSceneInit.
- Generic restored process7–9 and12–17 (plus the native default branch): RunStartScript V7 0x39630 / V6 0x3A838, restores dialog/process9; no GameSceneInit.
- Saved process18 special Result path: RunStartScript V7 0x392BC / V6 0x3A48C, restores Result data and calls toResultScene; no GameSceneInit.
- Other saved process paths that route to GameOver/Ending/Congraturation or Result do not call GameSceneInit from suspendLoad.

All three GameSceneInit callsites above occur after the saved Game scalar block, including A804, has already been read and restored. They therefore reset the restored A804 to0 and also reset A805 to0. In the successful/non-reloading branches, A804 retains the normalized saved value. This does not imply that CannonAnimation's own child animation state is restored; only this owner-side byte's behavior is described here.

**Confirmed:** all GameSceneInit callers inside suspendLoad are the three rows above in both slices; no fourth call exists in the process-switch region. Thus A804 survives restoration only on branches that do not subsequently call GameSceneInit; it is deliberately cleared on process0, process2–4, and the failed nonzero-selector process1 fallback.
### Game +0xA805 — current direct path and persistence scope

Direct current writers/readers:
- Game::GameSceneInit clears it: V7 0x380EC; V6 0x39244.
- Script::playLava sets it to1 after the second Game Cannon vectors are assigned and play() is called: V7 0x72B78; V6 paired store in playLava at 0x743A4.
- Game::updateLavaAnimation reads it as the update gate and clears it when the second Cannon object's +0x28C at Game +0x4DF4 is nonzero: V7 read 0x16370 / clear 0x1639C; V6 read 0x16EA8 / clear 0x16ED0.
- Game::DrawGamePlay reads it to gate drawing of Game +0x4B68: V7 0x3DEE0; V6 0x3F1CC.

No direct A805 scalar push/load pair analogous to the explicitly traced A804 access was found in the suspendSave/suspendLoad field sequence examined so far. The absence of that direct byte path is a **negative direct-reference result**, not yet a claim that no containing bulk copy or other indirect representation could preserve it. Keep A805 suspend persistence Open until its full surrounding vector/block layout is reconciled.

**Confirmed:** GameSceneInit resets both owner bytes; A804 is directly serialized and restored as a boolean; A805 is set/cleared by the expected playLava/updateLavaAnimation lifecycle and drawn separately. **Open:** complete proof that A805 is excluded from all save blocks or survives by another route, plus the full Game constructor/initial object memory initialization for the two flags.

## Game +0xA805 — first suspend-save source-range exclusions — 2026-12-10

This checkpoint records the exact source ranges around the second Game Cannon presentation flag. It is deliberately bounded: these copies/scalar fields do not serialize A805, but this section alone is not yet a whole-function proof that no other representation exists.

### The two early Game bulk copies end before A805

In Scene::Game::suspendSave(bool), the first two _memcpy calls copy Game-owned data to the stack-backed suspend snapshot:

| Source range | Length | Destination setup / call | ARMv7 | ARMv6 |
|---|---:|---|---:|---:|
| Game +0x5700 .. +0x9D4F | 0x4650 | first data block, _memcpy | 0x2BC64 | 0x2CBA4 |
| Game +0x9D50 .. +0xA3DF | 0x690 | second data block, _memcpy | 0x2BC8C | 0x2CBCC |

ARMv7 sets the first length explicitly with movw r2,#0x4650 at 0x2BC58. ARMv6 loads the same 0x4650 value from literal 0x2D82C for the call at 0x2CBA4. Both slices set the second length to decimal 1680 (=0x690) and use source Game +0x9D50. The exclusive end addresses are therefore +0x9D50 and +0xA3E0. Neither copy contains Game +0xA805.

### The neighbouring scalar sequence skips +0xA805

After these bulk copies, the scalar vector is built from a stack-backed std::vector<int>. The already documented Game +0xA804 byte is pushed as vector element 15:
- ARMv7: load byte at 0x2BF4C, push_back at 0x2BF60;
- ARMv6: load byte at 0x2CE90, push_back at 0x2CEA0.

The following source reads are:
- two boost::array<int,2> elements from Game +0xA808 and Game +0xA80C (ARMv7 indexing/push calls 0x2BF7C/0x2BF8C and 0x2BF98/0x2BFA8; ARMv6 0x2CEBC/0x2CECC and 0x2CED8/0x2CEE8);
- a separate scalar at Game +0xA624;
- ipl::copy<boost::array<bool,4>> from Game +0xA810, copying four bytes +0xA810..+0xA813 (ARMv7 call 0x2BFD8; ARMv6 0x2CF18);
- ipl::copy<boost::array<int,5>> from Game +0xA814, copying +0xA814..+0xA827 (ARMv7 0x2BFF0; ARMv6 0x2CF30).

No source operation in this adjacent scalar/copy sequence reads Game +0xA805. The two words at +0xA808/+0xA80C are word-aligned array elements; they are not a four-byte copy beginning at +0xA804 and do not include +0xA805. The next copied bool array begins at +0xA810, after the gap.

**Confirmed, ARMv7 and ARMv6:** the two early bulk copies and the adjacent scalar/array serialization region omit Game +0xA805. **Open:** complete whole-function proof across every later vector append, other payload blocks, and any indirect/aliased source representation. Do not yet label the flag “not saved” globally.

## Game +0xA805 — suspend override-map vector is a separate Game-owned payload — 2026-12-10

The final Game-owned vector appended by suspendSave is not an alias or bulk copy of the A800 scalar region. It is produced by Scene::Game::getSuspendOverrideMapData() and represents two OverrideMapChip containers.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| getSuspendOverrideMapData entry | 0x18884 | 0x194B4 |
| suspendSave getter call | 0x2C6EC | 0x2D62C |
| append returned integer vector | 0x2C724 | 0x2D664 |
| setSuspendOverrideMapData entry | 0x36C2C | 0x37D40 |
| suspendLoad setter call | 0x38350 | 0x3A4F0 |

Both getter implementations iterate the vector object at Game +0xA3E0 (begin/end/capacity at +0xA3E0/+0xA3E4/+0xA3E8) and the second at Game +0xA3EC (begin/end/capacity at +0xA3EC/+0xA3F0/+0xA3F4). The V7 base is formed as Game +0xA300 +0xE0 / +0xEC; V6 uses the paired literal/address sequence. setSuspendOverrideMapData reconstructs the same two vectors from the restored integer stream; its V7 entry loads +0xA3E0 at 0x36C3C and offsets the second container by +0x0C, with matching V6 source/member setup.

The other std::vector<int> payload appenders in this portion of suspendSave are returned by component getters: Script::getSuspendSaveData, Result::getSuspendSaveData, and EventText::getSuspendSaveData. None is a raw copy of the Game +0xA800 neighborhood. The fourth vector is getSuspendOverrideMapData, whose source is the two OverrideMapChip vectors above. The scalar A804/A808/A80C/A810/A814 sequence remains the only adjacent serialization of the relevant Game flag group found so far.

**Confirmed, ARMv7/ARMv6:** the last Game-owned vector payload is built from Game +0xA3E0/+0xA3EC and restored back to those containers; it does not read or carry Game +0xA805. This closes the override-map-vector false lead. **Open:** constructor initialization of A805 and exhaustive final cross-check of all remaining suspend scalar/array cursor positions.

## Game +0xA805 — Game constructor does not initialize either owner byte — 2026-12-10

The full Game::GameC2 constructor body was checked in both retained slices. Entry points are ARMv7 0x32400 and ARMv6 0x334D0. The constructor contains no direct access to Game +0xA804 or Game +0xA805, no call to GameSceneInit, and no whole-object memset/memcpy that covers the A800 area. The only relevant nearby generic fills have the following exact, bounded destinations:

| Constructor fill | Destination range | Fill value | ARMv7 call | ARMv6 call |
|---|---|---:|---:|---:|
| first Game-local vector/scalar initialization block | [Game +0xA830, Game +0xA844) | -1 | 0x33960 | 0x34A4C |
| second Game-local block | [Game +0xA854, Game +0xA87C) | 0 | 0x3393C | 0x34A28 |

The first fill uses a start pointer of Game +0xA830 and exclusive end Game +0xA844; its fill value is -1. The second uses Game +0xA854 through exclusive end +0xA87C; its fill value is 0. Neither range reaches +0xA804/+0xA805, and the gap between the first scalar owner flag pair and +0xA830 is not covered by either fill.

These are explicit constructor fills, not evidence that the object allocator returns zeroed memory. Game objects are allocated separately and their constructor does not initialize A804 or A805. The first explicit initialization of both owner bytes remains Game::GameSceneInit: ARMv7 +0xA804 store 0 at 0x380DC and +0xA805 store 0 at 0x380EC; ARMv6 +0xA805 store 0 at 0x39244 and +0xA804 store 0 at 0x39250.

**Confirmed, ARMv7/ARMv6:** Game::GameC2 does not initialize A804 or A805; neither byte is covered by its two generic fill ranges or a constructor-wide memory clear. Their values before the first GameSceneInit are therefore not guaranteed by this constructor and must not be modelled as zero. **Open:** complete suspendLoad restore-cursor proof for the neighbouring scalar/array block and final whole-payload reconciliation before stating A805 is absent from every serialized field.

## Game +0xA805 — complete suspend-save omission and resume behavior — 2026-12-10

This closes the A805 suspend-persistence audit in the retained ARMv7 and ARMv6 executable slices. It combines the complete Game-owned source ranges, component-vector getters, the mirrored suspendLoad destinations, and Game constructor initialization. Earlier subsections record the individual checkpoints.

### Save-side source inventory around the A800 region

Scene::Game::suspendSave(bool) has two `_memcpy` source ranges from the main Game arrays: Game +0x5700 length0x4650 (exclusive end +0x9D50; V7 call 0x2BC64 / V6 0x2CBA4) and Game +0x9D50 length0x690 (exclusive end +0xA3E0; V7 0x2BC8C / V6 0x2CBCC). Neither copy reaches A800.

The scalar `std::vector<int>` block then serializes A800-region fields individually. Around the Cannon flags its ordered source list is:

- a 32-bit value at Game +0xA800;
- byte Game +0xA804, widened to int and pushed (V7 load/push 0x2BF4C/0x2BF60; V6 0x2CE90/0x2CEA0);
- two `boost::array<int,2>` values from Game +0xA808 and +0xA80C;
- a separate scalar at Game +0xA624;
- `boost::array<bool,4>` from +0xA810 and `boost::array<int,5>` from +0xA814;
- the scalar values +0xA82C, +0xA828 and +0xA84C, followed by arrays at +0xA830 and +0xA854 and the four STATE_DATA records.

There is no source read or push for Game +0xA805. In particular, the word at +0xA800 ends at +0xA803; the next explicit byte is +0xA804; the two-int array starts at +0xA808, leaving +0xA805..+0xA807 out of the adjacent sequence. The later array copies start at +0xA810 and +0xA814.

The remaining Game-specific vector payload is returned by getSuspendOverrideMapData (V7 0x18884 / V6 0x194B4; calls from suspendSave V7 0x2C6EC / V6 0x2D62C) and contains only the two OverrideMapChip vectors at Game +0xA3E0/+0xA3EC. Other appended vectors are returned by Script, Result and EventText getters. There is no whole-Game-object copy after the two bounded memcpy calls. The complete suspendSave body contains no direct A805 source access.

### Restore-side source/destination sequence

suspendLoad mirrors the relevant fields but still does not restore A805:

| Field | ARMv7 restore | ARMv6 restore |
|---|---:|---:|
| +0xA804 normalized from saved word (nonzero→1) | 0x38B88–0x38B94 | 0x39D54–0x39D64 |
| +0xA808, first `boost::array<int,2>` element | 0x38BB4–0x38BC4 | 0x39D84–0x39D94 |
| +0xA80C, second `boost::array<int,2>` element | 0x38BD8–0x38BE8 | 0x39DA8–0x39DB8 |
| +0xA810..+0xA813, `boost::array<bool,4>` | `std::__copy` at 0x38C28 | `std::__copy` at 0x39DF8 |
| +0xA814..+0xA827, `boost::array<int,5>` | `std::__copy` at 0x38C68 | `std::__copy` at 0x39E38 |

The A804 path explicitly loads the saved scalar, normalizes it to 0/1, and stores the byte. The next destination is formed as Game +0xA800 +8 (A808); the array helper stores its two words at A808 and A80C. The next destinations are A810 and A814. There is no store to A805 or corresponding saved-input read. The later fields restore A82C, A828, A84C, A830, A854 and per-state arrays, none overlapping A805.

The suspendLoad component-vector tail calls setSuspendSaveData for Script/Result/EventText and setSuspendOverrideMapData for the two OverrideMapChip vectors. It does not contain a whole-Game restore copy that could implicitly restore A805. The full suspendLoad function contains no direct A805 destination/source access.

### Constructor and process-specific post-restore behavior

Game::GameC2 (ARMv7 0x32400 / ARMv6 0x334D0) has no direct A804/A805 access, no GameSceneInit call, and no whole-object memory clear covering this pair. Its two nearest generic fills are [Game+0xA830, Game+0xA844) = -1 (V7 0x33960 / V6 0x34A4C) and [Game+0xA854, Game+0xA87C) = 0 (V7 0x3393C / V6 0x34A28); neither includes A804/A805. The constructor therefore does not guarantee initial zero for either byte.

GameSceneInit is the explicit paired reset: A804=0 at V7 0x380DC / V6 0x39250 and A805=0 at V7 0x380EC / V6 0x39244. During suspendLoad, three process branches call GameSceneInit after the saved A804 restore: process0, process2–4, and failed nonzero-selector process1 stage-mask fallback. They reset A805 to zero as well. Successful process1, process5/6, generic process7–9/12–17 and process18 do not call GameSceneInit in suspendLoad, so there is no constructor or suspend-vector value guaranteeing A805 on those branches.

Outside GameSceneInit, the identified runtime set writer is Script::playLava (V7 0x72B78 / V6 0x743A4); updateLavaAnimation clears A805 after the second CannonAnimation completion (V7 0x1639C / V6 0x16ED0). These are runtime operations, not save/restore paths.

**Confirmed conclusion:** Game +0xA805 is not serialized by the retained suspendSave implementation and is not restored by suspendLoad. Game::GameC2 also does not initialize it. Process branches that run GameSceneInit reset it to zero; branches that do not run GameSceneInit have no saved/constructor-provided value and leave it dependent on object memory until an identified runtime writer changes it. This is a native persistence gap/initialization caveat, not evidence that A805 should be silently forced to zero in every resumed branch. Preserve the observed process-specific behavior in any port.

## yas::Animation constructor — initial state of +0xA0/+0xA8/+0xB8 — 2026-12-10

The complete `yas::Animation` C2 constructor was compared in the retained ARMv7 and ARMv6 executable slices. It establishes the initial state used by the draw branches documented above:

| Member | ARMv7 constructor store | ARMv6 constructor store | Confirmed initial value/state |
|---|---:|---:|---|
| +0xA0 | 0x78D8C | 0x7A5E4 | byte 0 |
| +0xA8 | 0x78D70 | 0x7A5CC | empty `std::vector<ipl::Vector2>` begin pointer |
| +0xAC | 0x78D78 | 0x7A5D0 | empty vector end pointer |
| +0xB0 | 0x78D7C | 0x7A5D4 | empty vector capacity pointer |
| +0xB8 | 0x78D80 | 0x7A5D8 | empty `boost::function<bool(CGRect const&)>` storage |

Constructor entries are ARMv7 0x78CAC and ARMv6 0x7A504. The three vector pointers +0xA8/+0xAC/+0xB0 are initialized to zero, so the nonempty-position-vector draw branch is inactive for a newly constructed Animation until `setPositions` or another owner assignment populates it. The separate scalar position fields +0x18/+0x1C are initialized to zero in the same constructor; `setPosition(float,float)` supplies their runtime values. The empty +0xB8 state means the callback predicate is skipped and the default candidate-draw path is used until a caller installs a function.

The +0xA0 byte is explicitly stored as zero in the constructor, independently of Texture +0x44. `Animation::draw` uses +0xA0 only as the nonnegative-source-width fallback for Texture +0x44; a negative source width selects the flip value directly. This proves the fresh-object default but does **not** prove that no later caller or inline store can change +0xA0. The external-writer audit remains open.

**Confirmed:** both slices initialize +0xA0=0, +0xA8/+0xAC/+0xB0 as an empty vector, +0xB8 as empty callback storage, and +0x18/+0x1C scalar offsets to zero. **Open:** whole-binary non-constructor writer inventory for +0xA0, plus the outstanding producer map for +0xA8 positions and +0xB8 callbacks.

## Animation +0xA0 — complete direct byte-writer inventory — 2026-12-10

A complete instruction-level search for byte stores to owner-relative displacement +0xA0 in the retained ARMv7 and ARMv6 disassemblies found exactly three direct stores per slice. The two non-constructor stores belong to Animation's copy constructor and copy-assignment operator; they propagate the source object's byte rather than calculate a new setting.

| Operation | ARMv7 | ARMv6 | Source/destination behavior |
|---|---:|---:|---|
| Animation default constructor | 0x78D8C | 0x7A5E4 | Stores constant zero to this +0xA0 |
| Animation copy constructor | 0x81868 | 0x83128 | Loads source +0xA0 and stores that byte to destination +0xA0 |
| Animation copy assignment | 0xDD814 | 0xDF5B8 | Loads source +0xA0 and stores that byte to destination +0xA0 |

Function entries:
- `yas::Animation::Animation()` C2: ARMv7 0x78CAC / ARMv6 0x7A504.
- `yas::Animation::Animation(yas::Animation const&)` C2: ARMv7 0x81790 / ARMv6 0x83050.
- `yas::Animation::operator=(yas::Animation const&)`: ARMv7 0xDD6E0 / ARMv6 0xDF484.

In both copy routines the instruction pair is explicit: `ldrb` from the source object at +0xA0, followed by `strb` to the destination object at +0xA0. The assignment's adjacent copies also preserve source +0xA4, vector +0xA8/+0xAC/+0xB0, and callback +0xB8. The copy constructor initializes the same members as part of constructing its destination. Thus +0xA0 is copied as part of Animation value semantics.

### Whole-binary direct-store result

For the direct byte instruction form `strb ..., [register, #0xA0]`, the complete retained disassembly lists are:
- ARMv7: 0x78D8C (default constructor), 0x81868 (copy constructor), 0xDD814 (copy assignment).
- ARMv6: 0x7A5E4 (default constructor), 0x83128 (copy constructor), 0xDF5B8 (copy assignment).

No fourth direct byte store to offset +0xA0 was found in either slice. The only other identified access in the YAS draw routine is the read at ARMv7 0x79498 / ARMv6 0x7ACF0, which uses the byte as the nonnegative-source-width fallback for Texture +0x44. This is a bounded result for direct object-relative byte accesses; it does not claim that every possible computed pointer/alias or external memory write has been mathematically excluded.

**Confirmed:** Animation +0xA0 defaults to zero, is then only directly propagated by the native copy constructor/assignment stores found in the complete byte-store xref list, and is consumed by Animation::draw as the horizontal-flip fallback. No independent setter or gameplay-calculated writer is present in the direct inventory. Preserve the byte in the portable Animation layout and copy operations; do not model an invented setter.

## ItemEffect bridge — Game::UseItem position vectors populate Animation +0xA8 — 2026-12-10

A further runtime producer for the nonempty Animation position-vector branch is now traced end-to-end from the Game item-application path. This is separate from the Shield/Hold setup helpers and from the CannonAnimation child vectors.

### ItemEffect's staging vector and its transfer into child Animation

`ItemEffect` owns a `std::vector<ipl::Vector2>` at subobject +0x48 (begin/end/capacity at +0x48/+0x4C/+0x50):

- `ItemEffect::setPositions(vector const&)` copies the supplied vector into +0x48 by `std::vector::operator=`: ARMv7 entry 0x9AD24, vector assignment 0x9AD30; ARMv6 entry 0x9C750, assignment 0x9C75C.
- `ItemEffect::setPosition(Vector2 const&)` resets the vector end pointer at +0x4C to its begin pointer +0x48, then `push_back`s the supplied Vector2: ARMv7 entry 0x9AD38, reset 0x9AD44 and append 0x9AD4C; ARMv6 entry 0x9C764, reset 0x9C770 and append 0x9C778. This makes the singular setter replace the prior vector contents with one point.

`ItemEffect::play(int itemID)` transfers the staging vector into a selected `yas::Animation` map entry:
- ARMv7 entry 0x9B628; ARMv6 entry 0x9D058.
- It validates raw itemID <=29, computes signed `itemID % 10` using truncation-toward-zero quotient/remainder arithmetic, and stores the remainder at ItemEffect +0x8C. The range assertion after the remainder calculation rejects an unsupported remainder value of 6 in the observed path; values with remainders 0..5 proceed.
- It obtains `AnimationMap[remainder]` from the unordered map at ItemEffect +0x8C, adds 4 to reach the mapped `yas::Animation` object, then calls `Animation::setPositions` with the source vector at ItemEffect +0x48. The calls are ARMv7 0x9B6EC and ARMv6 0x9D11C.
- It then tail-branches to `ItemEffect::play(int,int)` with the same remainder and mode argument 1 (the common texture/visibility/play setup).

`Animation::setPositions(vector const&)` assigns the supplied vector into Animation +0xA8/+0xAC/+0xB0: ARMv7 entry 0x7879C (vector assignment 0x787A8); ARMv6 entry 0x79FF4 (assignment 0x7A000). In `Animation::draw`, a nonempty +0xA8 vector replaces the scalar +0x18/+0x1C offset and causes the record position path to draw/filter per supplied Vector2.

### `Game::UseItem` callsites feeding the ItemEffect vector

The three `ItemEffect::play(int itemID)` callsites in `Game::UseItem` are present in both executable slices:

| Source call path | ARMv7 | ARMv6 | ItemEffect input setup immediately before play |
|---|---:|---:|---|
| multi-position branch A | 0x21E9C | 0x22C90 | `ItemEffect::setPositions` receives a temporary Vector2 list; caller then plays raw itemID |
| multi-position branch B | 0x22200 | 0x22FF4 | `ItemEffect::setPositions` receives a second temporary Vector2 list; caller then plays raw itemID |
| single-position branch | 0x2259C | 0x23390 | `ItemEffect::setPosition` appends one BASE_DATA Vector2 after clearing the previous list; caller then plays raw itemID |

The upstream `setPositions` calls are ARMv7 0x21E90 and 0x221F0; ARMv6 0x22C80 and 0x22FE8. The single-position calls are `ItemEffect::setPosition` at ARMv7 0x22590 / ARMv6 0x23384. Each caller uses the ItemEffect subobject at Game +0x4718, whose staging vector is therefore Game +0x4760/+0x4764/+0x4768.

**Confirmed:** three Game::UseItem branches stage one or more Vector2 points in ItemEffect +0x48 and then call `ItemEffect::play(itemID)`. That method maps the raw ID to child Animation key `itemID % 10` and copies the staged points to that Animation's +0xA8 vector through `setPositions`. This is a concrete gameplay producer for the nonempty Animation-position-vector draw branch. The semantic classification and exact membership rules for the two multi-position temporary vectors are kept separate for the next callsite-level pass; no visual label is inferred from the numeric key.

## Game::UseItem item-effect vectors — BASE_DATA membership for categories 1–4 — 2026-12-10

The two multi-position producers in Game::UseItem (ARMv7 0x21BBC / ARMv6 0x229B0) have now been traced at the record-filter and iteration level in both executable slices. They fill the temporary Vector2 list in ascending BASE_DATA index order, then copy it to ItemEffect +0x48 and through ItemEffect::play(itemID) to the selected Animation +0xA8.

### Categories 1, 2 and 3 — occupied bases owned by the selected state

For itemID % 10 == 1, 2 or 3, the switch enters the common owner-base list path:
- ARMv7 list scan starts at 0x21DD8; BASE_DATA base pointer is Game +0x5700 and exclusive end is Game +0x9D50; the per-record stride is 0xB4 (180 bytes).
- ARMv6 matching scan starts at 0x22BCC; BASE_DATA begin is Game +0x5700 and exclusive end is Game +0x9D50, with the same 0xB4 stride.
- Each candidate record is included only when BASE_DATA +0x00 != -1 (occupied) and signed owner at BASE_DATA +0x04 equals the supplied stateIndex (Game::UseItem's second argument, saved at stack +0x38).
- The pushed Vector2 is read directly from BASE_DATA +0x84/+0x88 (`push_back(BASE_DATA_record + 0x84)`).
- After all 100 records are tested, the temporary list is passed to ItemEffect::setPositions and ItemEffect::play(itemID): ARMv7 calls 0x21E90/0x21E9C; ARMv6 0x22C80/0x22C90.

The loop has alignment/unroll paths for the fixed 100-record array, but all paths advance by the same 180-byte record stride and preserve BASE_DATA[0]…BASE_DATA[99] order. It does not sort, deduplicate, or transform the two coordinates in this producer.

### Category 4 — occupied bases owned by a different, non-union state

For itemID % 10 == 4, a separate list scan builds the effect positions:
- ARMv7 list scan setup begins at 0x22134; BASE_DATA begins at Game +0x5700 and ends at Game +0x9D50. Each record advances by 0xB4.
- ARMv6 matching setup begins at 0x22F2C; it uses the same Game +0x5700/+0x9D50 bounds and 0xB4 stride.
- The candidate's signed owner is read from BASE_DATA +0x04. The loop excludes owner == stateIndex and owner == -1 before making the union call.
- It calls `Game::IsUnion(owner, stateIndex)` and includes the base only when the return is false. The included Vector2 is again copied directly from BASE_DATA +0x84/+0x88.
- It then calls ItemEffect::setPositions and ItemEffect::play(itemID): ARMv7 0x221F0/0x22200; ARMv6 0x22FE8/0x22FF4.

`Game::IsUnion(int,int) const` is exactly the team comparison used by that filter:
- ARMv7 entry 0x10044; ARMv6 entry 0x10A1C.
- Equal state indexes or either argument == -1 return false immediately.
- Otherwise it reads `STATE_DATA[owner].teamIndex` at +0x00 and `STATE_DATA[stateIndex].teamIndex` at +0x00, returning true only when the two values are equal.

Since the category-4 loop has already excluded owner == stateIndex and owner == -1, its IsUnion false result means a valid different owner whose teamIndex differs from the selected state's teamIndex. Allied states are therefore omitted; only non-neutral bases of non-union owners are appended. No separate BASE_DATA +0x00 occupancy test is present in this category-4 loop: the owner sentinel and IsUnion gate are the tests actually performed.

### Evidence boundary

**Confirmed:** category1–3 lists are selected-state-owned occupied bases; category4 lists are non-neutral bases owned by another team. Both scan BASE_DATA in ascending index order and copy the raw +0x84/+0x88 coordinate pair, without deduplication or sorting. ARMv6 and ARMv7 agree on the filter, record stride, bounds and call order.

**Not established by these list builders:** the visual/game-facing name of the selected Animation map key, any additional YAS-side spatial transformation after these raw positions are copied, or whether every valid category-specific temporary list is nonempty in actual gameplay.

## Game::UseItem Shield (category 5) — two-stage Animation +0xA8 pipeline — 2026-12-10

The Shield item does not use a single persistent animation. Its path populates a generic item Animation first, then replaces that with a dedicated shield-overlay Animation once the first item animation completes. The underlying per-base counter at BASE_DATA +0x30 is the source of the overlay's positions.

### 1. Category-5 item use updates the selected base's Shield counter

`Scene::Game::UseItem(int itemID,int stateIndex)` is ARMv7 0x21BBC / ARMv6 0x229B0. The item category is itemID modulo 10; category5 enters:
- ARMv7 category5 branch: 0x2221C;
- ARMv6 category5 branch: 0x23010.

The target BASE_DATA index comes from Game +0xA888. The code reads its signed counter at BASE_DATA +0x30 and computes:

`newCounter = min(oldCounter + 900 + 300 * trunc_toward_zero(itemID / 10), 1800)`

ARMv7 arithmetic and store: selected record's +0x30 read at 0x22264; q*300 assembled at 0x22270–0x22290; old+900+q*300 at 0x22294; cap comparison against 0x708 (1800) at 0x22298; selected value stored at +0x30 at 0x222B8. ARMv6 paired sequence: read 0x23058; q*300 at 0x23064–0x23084; sum at 0x23088; cap at 0x2308C; store at 0x230AC.

The division is signed truncation toward zero, implemented by the same multiply/shift quotient sequence in both slices. For the supplied nonnegative item IDs this is floor(itemID/10). The selected counter is capped above at 1800; this branch applies no lower clamp. The field is an integer update counter; this routine does not label it as seconds.

### 2. First-stage item effect — generic item Animation map key 5

After updating the selected base, the category5 branch calls Game::getShieldPositions() and stages its returned vector in the generic ItemEffect +0x48 vector:
- V7: getShieldPositions call 0x222D8; ItemEffect::setPositions 0x222EC.
- V6: getShieldPositions call 0x230CC; ItemEffect::setPositions 0x230E0.

The cleanup branch joins the common item-use tail, which calls ItemEffect::play(raw itemID) and sets Game process14:
- V7: ItemEffect::play 0x2259C; setProcess(14) 0x225B0.
- V6: ItemEffect::play 0x23390; setProcess(14) 0x233A4.

`ItemEffect::play(itemID)` calculates itemID%10 and copies the staged +0x48 Vector2 list into the matching generic Animation map entry. For Shield category5, the first-stage child key is therefore 5, and its positions are held in that child Animation +0xA8 vector. This is distinct from the shield-specific map-key-11 overlay below.

### 3. getShieldPositions — exact member filter and ordering

`Scene::Game::getShieldPositions() const` is ARMv7 0x1CCBC / ARMv6 0x1D950. It reserves initial capacity for 10 Vector2 values, then scans the 100-record BASE_DATA array at Game +0x5700 through exclusive end Game +0x9D50, record stride 0xB4 (180 bytes).

For each record, the sole inclusion predicate is the signed 32-bit value at BASE_DATA +0x30 being strictly greater than zero. A passing record contributes the raw Vector2 at BASE_DATA +0x84/+0x88 (`push_back(record + 0x84)`).

No BASE_DATA type/occupancy test (+0x00), owner/faction test (+0x04), union test, selected-state test or coordinate-range test is applied by this function. The loop's unrolled blocks and remainder path preserve ascending BASE_DATA index order; it does not sort, deduplicate or transform coordinates. Initial `reserve(10)` is only vector capacity, not a result-count limit; the function may append any number of matching rows up to the 100-record array size.

### 4. Completion replaces the generic animation with the dedicated Shield overlay

`Scene::Game::updateItemEffect()` is ARMv7 0x30FB4 / ARMv6 0x32030. It calls ItemEffect::update() and waits for ItemEffect byte +0x90 (Game +0x47A8) to become nonzero after the map-key-14 effect animation reports `isPlayEnd()`. It then clears Game +0xA6A8, sets process9, and closes the initial effect before branching on ItemEffect +0x8C (the raw item category).

For category5:
- V7 calls getShieldPositions at 0x31170, copies it through ItemEffect::setShieldPositions at 0x31184, then calls ItemEffect::playShield at 0x311CC.
- V6 calls getShieldPositions at 0x321EC, copies it through setShieldPositions at 0x32200, then calls playShield at 0x32248.

`ItemEffect::setShieldPositions(vector const&)` copies the list into its separate staging vector at ItemEffect +0x60/+0x64/+0x68, then looks up the child Animation map key 11 and calls Animation::setPositions to assign those points to child Animation +0xA8:
- ARMv7 entry 0x9AE24; vector assignment to +0x60 at 0x9AE3C; key11 lookup 0x9AE50; Animation::setPositions call 0x9AE5C.
- ARMv6 entry 0x9C850; assignment at 0x9C868; key11 lookup 0x9C87C; Animation::setPositions call 0x9C888.

`ItemEffect::playShield()` returns without starting an overlay if ItemEffect +0x60 is empty. Otherwise it tail-calls the shared `ItemEffect::play(11,2)` setup:
- ARMv7 playShield entry 0x9B5C8; key11/mode2 arguments at 0x9B5E8–0x9B5F4.
- ARMv6 entry 0x9CFF8; key11/mode2 at 0x9D014–0x9D024.

Thus the second-stage Shield overlay uses Animation map key11 and the separately held position vector +0x60; it is not the generic key5 Animation used for the initial item-use visual.

### 5. Position-list refresh and suspend reconstruction

The `updateGamePlay()` process9 path calls `ItemEffect::updateShield()` once per GamePlay update (V7 0x30D80; V6 0x31DB0). The helper is ARMv7 0x9AE68 / ARMv6 0x9C894. It advances the key11 child Animation; its branch when the separate +0x60 vector is empty is handled by the key11 Animation's +0xB8 callback-presence test and may close the child instead of advancing it.

`TurnEndFunc()` also refreshes ItemEffect +0x60 from the current `getShieldPositions()` result after its four-state update loop: V7 calls getShieldPositions/setShieldPositions at 0x25880/0x25894; V6 at 0x266D4/0x266E8. This callsite updates the existing overlay's position set; it does not itself call playShield.

The suspendLoad path independently reconstructs the Shield overlay from the restored BASE_DATA counters. In the relevant restore branch, it calls getShieldPositions (V7 0x39A24; V6 0x3AC2C), checks the returned vector is nonempty, and only then calls setShieldPositions + playShield (V7 0x39A58/0x39A60; V6 0x3AC60/0x3AC68). This is a conditional restore branch, not proof that all saved-process paths enter it. The BASE_DATA bulk suspend copy includes each row's +0x30 counter, so the recomputed positions derive from the restored data; the transient Animation vector itself is rebuilt rather than being the source of the counter.

### Evidence boundary

**Confirmed:** category5 adds 900 + 300×truncated itemID/10 to the selected base's +0x30 counter, capped at 1800; the first effect uses generic map key5 with all currently positive-counter base positions; after completion, a second shield overlay uses map key11 and its own ItemEffect +0x60/Animation +0xA8 vector. `getShieldPositions` uses only +0x30>0 and preserves ascending BASE_DATA order. TurnEndFunc refreshes the positions, and the inspected suspendLoad restore path rebuilds the key11 overlay when the list is nonempty.

**Open:** the full writer/decrement lifecycle of BASE_DATA +0x30 remains separate from this producer trace; this section does not assign the counter a wall-clock duration or visual name to the numeric Animation keys.

## Game::updateItemCursor — standalone Game Animation at +0x444C — 2026-12-10

`Game::updateItemCursor()` is the first of the three remaining scalar CGPoint producers. It positions a standalone `yas::Animation` embedded in the Game object; it does not populate that Animation's +0xA8 Vector2 list.

### Owner and constructor

The Animation object is at `Game +0x444C`:
- ARMv7 `Scene::Game::GameC2` computes Game +0x4400, then +0x4C, and calls `yas::Animation::Animation()` at 0x32744. The constructor target is `Game +0x444C`.
- ARMv6 `Scene::Game::GameC2` uses the same member address and calls the Animation constructor at 0x33814.

This is a single Game-owned Animation object, not an ItemEffect unordered-map child or a vector element.

### Position producer

`Scene::Game::updateItemCursor()` entries are ARMv7 0x1FA04 and ARMv6 0x2072C. The routine:
1. Reads signed Game +0xA624. A negative value takes `___assert_rtn`; the nonnegative value is used as the `boost::array<BASE_DATA,100>` index.
2. Calls `boost::array<BASE_DATA,100>::operator[]` with the array beginning at Game +0x5700.
3. Loads the selected record's two 32-bit values at BASE_DATA +0x84 and +0x88.
4. Constructs a CGPoint directly from those values: X is +0x84 and Y is +0x88; no `Game::toLocalPoint` call occurs in this setter path.
5. Calls `yas::Animation::setPosition(CGPoint const&)` on Game +0x444C, then immediately calls `yas::Animation::update()` on the same object.

Exact instruction sequence:
- ARMv7: read index at 0x1FA10–0x1FA18; resolve BASE_DATA at 0x1FA40–0x1FA48; form Animation pointer at 0x1FA4C; read coordinates at 0x1FA54/0x1FA58; place CGPoint at 0x1FA60/0x1FA64; call setPosition at 0x1FA68 and update at 0x1FA70.
- ARMv6: read index at 0x20738–0x20740; resolve BASE_DATA at 0x20768–0x20770; form Animation pointer at 0x20774; read coordinates at 0x2077C/0x20780; place CGPoint at 0x20788/0x2078C; call setPosition at 0x20790 and update at 0x20798.

The direct scalar setter writes Animation +0x18/+0x1C through `setPosition(float,float)`; it does not populate +0xA8/+0xAC/+0xB0. Consequently Animation::draw follows the empty-vector scalar-offset branch for this object unless a separate owner path copies positions into its vector.

### Update and draw scheduling

`updateGamePlay()` calls `updateItemCursor()` once along its per-update sequence after `updateSelectableBase()` and before `updateSeaRoute()`:
- ARMv7 call at 0x30D5C;
- ARMv6 call at 0x31D8C.

The GamePlay draw path calls `yas::Animation::draw()` on the same Game +0x444C object after `drawSelectableBase()` and `drawFlag()`, before the ItemEffect Shield overlay:
- ARMv7 `DrawGamePlay`: `drawSelectableBase` at 0x3DE68, `drawFlag` at 0x3DE70, Animation draw at 0x3DE78, then `drawShield` at 0x3DE88.
- ARMv6 `DrawGamePlay`: `drawSelectableBase` at 0x3F154, `drawFlag` at 0x3F15C, Animation draw at 0x3F164, then `drawShield` at 0x3F174.

DrawGamePlay is inside the Game map matrix push/pop region in both slices, so this Animation's direct BASE_DATA map point is consumed under that caller's map transform. The YAS draw routine still applies the ordinary per-record CGRect and scalar Animation offsets; the update setter itself has not converted the map-space coordinate.

**Confirmed:** `Game +0x444C` is the Animation owner; `Game +0xA624` selects the BASE_DATA record; its raw +0x84/+0x88 pair becomes CGPoint X/Y; `setPosition` and `update` run together in updateItemCursor; DrawGamePlay draws the same object inside the map matrix at the stated order. **Open:** the full writer/range of Game +0xA624 and the resource/open/play lifecycle that makes this Animation visible; do not infer a player-facing cursor name solely from the method name.

## Script::effectScript mode-2 selector-11 — exact head-base CGPoint formula — 2026-12-10

This closes the next scalar CGPoint producer from the current handoff. It is distinct from mode 0, where command bytes +5/+6 are used as direct map coordinates.

### Producer and object

Script::effectScript(std::string const&) entries:
- ARMv7: 0x72E64.
- ARMv6: 0x746A0.

The mode-2 path is selected only when signed command byte +4 equals 2. Within that path, the coordinate-producing branch requires signed selector byte +2 == 11. Other mode-2 selectors do not take this head-base Animation position path.

The target is the Script-owned yas::Animation at Script +0x7C0 (decimal offset 1984). If the resource-loaded byte at Script +0x874 is zero, the handler calls Animation::open and Animation::loadTexture for this object before positioning it. It then sets the Animation visible and calls play(1). The position is installed through Animation::setPosition(CGPoint const&):
- ARMv7 setPosition 0x73164; setVisible 0x73170; play 0x7317C.
- ARMv6 setPosition 0x749A0; setVisible 0x749AC; play 0x749B8.

### Input lookup chain

1. Command byte +5 is read as signed s8 (ldrsb), not unsigned. It is passed as the index to the four-element STATE_DATA array at Game +0x5450.
2. The selected STATE_DATA record's signed head-base index at +0x04 is read.
3. That value is passed to the 100-element BASE_DATA array at Game +0x5700.
4. The selected BASE_DATA record's raw 32-bit +0x84 and +0x88 fields are copied as a CGPoint {x,y}.
5. The point is passed through Scene::Game::toLocalPoint(CGPoint const&) const, whose hidden result pointer writes the transformed CGPoint into the caller's stack output pair.
6. effectScript applies a second, fixed native offset/scale operation described below, then passes the final pair to Animation::setPosition.

ARMv7 instruction landmarks:
- STATE_DATA base formation: 0x730D4–0x730E0; signed command state index at 0x730EC.
- STATE_DATA[] call: 0x730F8; head-base field +0x04 at 0x73100.
- BASE_DATA[] call: 0x73108; raw y/x loads +0x88/+0x84 at 0x73114/0x73118; temporary point stores at 0x73120/0x73124.
- toLocalPoint call: 0x73128.
- final setPosition: 0x73164.

ARMv6 instruction landmarks:
- signed state-index ldrsb at 0x74928; STATE_DATA[] call 0x74934; head-base +0x04 at 0x7493C.
- BASE_DATA[] call 0x74944; raw +0x88/+0x84 loads 0x74950/0x74954; point stores 0x7495C/0x74960.
- toLocalPoint call: 0x74964.
- final setPosition: 0x749A0.

The native code has no local friendly-state/head-base fallback in this branch: the signed state index and resolved head-base index are fed to fixed-size Boost arrays. A portable implementation must validate state index 0..3 and BASE_DATA index 0..99 before indexing; do not treat -1 headBase as a valid destination.

### Exact post-toLocalPoint formula

The ARMv7 VFP sequence establishes the following. Let p = Game +0xA644 interpreted as float32, and (lx,ly) be the CGPoint returned by toLocalPoint. Define:

scale = 2 * (1 - p) * 32 = 64 * (1 - p)

The final CGPoint passed to Animation::setPosition is:

- x = lx - (scale - 4) = lx - 64*(1-p) + 4
- y = ly - (scale + 4) = ly - 64*(1-p) - 4

Exact ARMv7 dataflow:
- vmov.f32 s16,#1.0 at 0x730D0.
- Load Game +0xA644 into s8 at 0x730E8.
- vsub.f32 d0,d8,d4 at 0x730F0 computes the low-lane 1.0-p; vadd.f32 d8,d0,d0 at 0x730F4 doubles it.
- Literal at 0x73338 is 0x42000000 = float32 32.0; it is loaded into s14 at 0x73130.
- vmul.f32 d6,d8,d7 at 0x73138 forms scale.
- vmov.f32 s4,#4.0 at 0x7312C provides the signed four-unit offset.
- After toLocalPoint, returned x/y words are loaded at 0x73144; y is moved to s6 at 0x73148 and x to s12 at 0x73158.
- vadd.f32 d5,d6,d2 at 0x7314C forms scale+4; vsub.f32 d0,d3,d5 at 0x73154 writes ly-(scale+4) to the output y slot at sp+0x0C.
- vsub.f32 d1,d6,d2 at 0x73150 forms scale-4; vsub.f32 d4,d6,d1 at 0x73160 writes lx-(scale-4) to the output x slot at sp+0x08.
- The resulting CGPoint is passed to setPosition at 0x73164.

This formula retains Game +0xA644 as a numeric float input; its source-level label/range is not inferred here. Preserve the float operation order; do not replace it with a rounded integer or derive a substitute from map dimensions.

### ARMv6 cross-check and evidence boundary

ARMv6 has the same branch gates, Script +0x7C0 target, signed +5 → STATE_DATA head-base → BASE_DATA +0x84/+0x88 → toLocalPoint → setPosition sequence, and matching visible/play calls. The VFP instruction words in the retained ARMv6 disassembly are emitted as raw .long rather than decoded mnemonics around 0x74910–0x7499C; the surrounding instructions/call contract are present at 0x7491C–0x749A0. The explicit scalar arithmetic above is decoded from ARMv7; do not claim independent mnemonic-level decoding of every ARMv6 VFP instruction.

**Confirmed:** mode-2/selector-11 resolves the chosen state's head base and positions Script +0x7C0 at the formula above in ARMv7; ARMv6 uses the same lookup/transform/setPosition call path and agrees on branch and object ownership.

**Open:** Game +0xA644 producer/range and the player-facing visual meaning of selector 11. Do not equate this head-base path with mode-0 direct coordinates or with the generic Animation +0xA8 multi-position vector.


## TutorialStatus — three delayed checkmark Animations and scalar CGPoint producer — 2026-12-10

`Scene::TutorialStatus` is embedded in the Game object at `Game +0x41E0`. The owner is constructed directly by Game::GameC2:
- ARMv7 constructor call: 0x326DC; it forms Game +0x4100 +0xE0 and passes that address to TutorialStatus::TutorialStatus().
- ARMv6 constructor call: 0x337AC; same Game-relative address and subobject constructor.

The TutorialStatus member layout established by constructor and method pointer arithmetic is:

| TutorialStatus-relative offset | Object | Role confirmed by native use |
|---:|---|---|
| +0x00 | `ipl::Texture` | first panel/window Texture, bound by drawWindow() |
| +0x10 | — | object begins with the first Texture at this address |
| +0x48 | `ipl::Texture` | shared Texture supplied to each delayed checkmark Animation through loadTexture() |
| +0x90 | `boost::unordered_map<int,yas::Animation>` | child Animation map, keys 0,1,2 |
| +0xAC | `boost::array<ipl::Texture,3>` | three localized section-label textures, indices 0..2 |
| +0x184 | `boost::array<int,3>` | three independent delayed-animation counters, indices 0..2 |

### Constructor defaults and creation of the three child resources

TutorialStatus C2 is ARMv7 0xE6414 / ARMv6 0xE8258. It constructs:
- first Texture at `this +0x00` (the constructor's incoming `this`);
- second Texture at `this +0x48`;
- unordered_map<int,yas::Animation> at `this +0x90`, initialized with bucket-count argument 11;
- three-element Texture array at `this +0xAC`;
- three wait-counter integers at `this +0x184..+0x18F`, all initialized to -1 by `std::fill`.

The fill range is ARMv7 0xE653C–0xE6548 (`[this+388,this+400)`, value -1) and ARMv6 0xE8380–0xE838C (same offsets). Thus none of the three delayed-animation slots begins counting until check(int) explicitly arms it.

`createTexture()` is ARMv7 0xE5F94 / ARMv6 0xE7DD8. It loads the two member Texture objects (`+0x00`, `+0x48`), then creates text textures in array indices 0,1,2 at +0xAC. Each getText(NSString*) result is rasterized through `ipl::Texture::createText(NSString*,12,0,Rgb const&)`; the font-size argument is 12 and the third integer argument is zero. The exact localized label keys and the source path for the shared +0x48 Texture are not yet assigned here.

The call to createTexture from Game is at ARMv7 0x16750 / ARMv6 0x1728C. The `createTexture` method creates the section-label textures once for this embedded TutorialStatus instance; it does not populate the delayed Animation map.

### check(int) — arm one of the three delayed slots

`TutorialStatus::check(int key)` is ARMv7 0xE6204 / ARMv6 0xE804C. It performs `unordered_map::find(key)` on the child map at +0x90:
- If an Animation already exists for the key, it returns without changing the corresponding counter.
- If no Animation exists, it indexes the three-entry counter array at +0x184 with `key` and writes zero to that slot.

ARMv7 find call is 0xE6224; missing-key branch writes zero at 0xE6234–0xE6240. ARMv6 find call is 0xE806C; missing-key branch writes zero at 0xE807C–0xE8088. `boost::array<int,3>::operator[]` is the only index accessor in the reset branch; callers must supply key 0..2. The method contains no semantic mapping from those numeric keys to localized descriptions.

### updateWait() — threshold, Animation creation and exact coordinates

`TutorialStatus::updateWait()` is ARMv7 0xE624C / ARMv6 0xE8094. It loops three times with local index `i=0,1,2` and operates on counter `this +0x184 + 4*i`:

1. A negative counter is inactive and skipped.
2. A nonnegative counter is incremented by exactly one and stored.
3. If the incremented value is <=30, the slot waits for another updateWait call.
4. If the incremented value is >30, the slot is reset to -1 and the method calls `Manager::playSe(20)`.
5. It indexes/creates `AnimationMap[i]` in the unordered_map at +0x90.
6. It opens `checkmark.yas` on that child Animation, loads the shared Texture at `TutorialStatus +0x48`, sets the Animation visible, assigns its CGPoint, then calls `play(0)`.

The threshold is strict: a counter armed at zero triggers on the **31st updateWait invocation** after check(key), not on the 30th. Counter values 1..30 remain pending; after value31 is stored, the slot is cleared to -1 before Animation creation. This is a count of TutorialStatus::updateWait calls, not milliseconds or seconds.

Resource and setup callsites:
- ARMv7: `Manager::playSe(20)` 0xE62C0–0xE62C8; AnimationMap[key] 0xE62CC–0xE62E4; `Animation::open("checkmark.yas")` 0xE62E8; map lookup + `Animation::loadTexture(this+0x48)` 0xE62EC–0xE6300; setVisible(true) 0xE6304–0xE6318; setPosition(CGPoint const&) 0xE635C–0xE6360; play(0) 0xE6364–0xE6378.
- ARMv6: `Manager::playSe(20)` 0xE8108–0xE8110; AnimationMap[key] 0xE8114–0xE812C; `Animation::open("checkmark.yas")` 0xE8130; map lookup + `Animation::loadTexture(this+0x48)` 0xE8134–0xE8148; setVisible(true) 0xE814C–0xE8160; setPosition 0xE81A0–0xE81A4; play(0) 0xE81A8–0xE81BC.

The PC-relative open path resolves to the same `checkmark.yas` C string in both thin slices: ARMv7 target VA 0xFA23C; ARMv6 target VA 0xFC23C. Keep the two architecture-local virtual addresses distinct.

### Exact position formula

Both slices use local slot index `i` (0..2) and set:

- `x = 341.0f`;
- `y = 26*i + 71`.

ARMv7 arithmetic: `i<<2` and `i<<4` are subtracted to form 12*i; add i gives 13*i; shift left one forms 26*i; add 71; `vcvt.f32.s32` converts y to float. The x literal at VA 0xE63A0 is `0x43AA8000` = float32 341.0. The x/y words are stored into the CGPoint at `[sp]` and `[sp+4]` before setPosition at 0xE6360.

ARMv6 computes the same integer expression (`16*i - 4*i`, then `+i`, then `*2 +71`) around 0xE8170–0xE8188. VFP instruction words around 0xE8190–0xE819C are raw `.long` in the stored disassembly, but the scalar input and setPosition call match ARMv7; do not claim independent mnemonic decode of those VFP instructions.

### Update and draw order

`TutorialStatus::update()` is ARMv7 0xE63A4 / ARMv6 0xE81E8. It calls updateWait first (V7 0xE63B4; V6 0xE81F8), then iterates every Animation in the map at +0x90 and calls `Animation::update()` once per entry. A newly created checkmark therefore receives its first Animation::update later in the same TutorialStatus::update invocation that passed the 31-call threshold.

`TutorialStatus::draw()` is ARMv7 0xE618C / ARMv6 0xE7FD4. It draws the window, then the three section Textures, then iterates every map Animation and calls Animation::draw(). The unordered-map iteration order is native container order and is not asserted to be key order.

`drawSections()` draws the three Texture objects at +0xAC in fixed index order 0,1,2. It binds and applies `GL_LINEAR` (`0x2601`) to each before drawing. The float arguments are X=364 and Y values 74,100,126 respectively (literals `0x43B60000`, `0x42940000`, `0x42C80000`, `0x42FC0000`). `drawWindow()` draws the first Texture object at +0x00 and applies `GL_NEAREST` (9728) before its UV/draw calls. The two sampler choices belong to different Texture roles; do not unify them.

**Confirmed:** TutorialStatus is Game +0x41E0; it owns three timer slots, an Animation map and a shared `+0x48` Texture. A missing Animation key 0..2 arms the matching slot at zero; after 31 `updateWait` calls, it opens `checkmark.yas`, binds the shared Texture, positions it at `{341.0, 71+26*i}`, and plays it. Update and draw ordering is confirmed in ARMv7/ARMv6.

**Open:** source-level labels for keys 0/1/2, exact localization text for the three section textures, the resource path loaded into shared Texture +0x48, and the complete callers/conditions that arm each key. Those caller paths are the next task.


## TutorialStatus::check caller keys and trigger gates — 2026-12-10

The three direct Game callsites of `TutorialStatus::check(int)` map exactly to wait slots 0,1,2. The receiver is always the TutorialStatus subobject at Game +0x41E0. The keys are numeric tutorial-state selectors; do not rename them from their trigger alone.

| Slot key | Caller | ARMv7 / ARMv6 call | Key source | Confirmed local gate/context |
|---:|---|---|---|---|
| 0 | `Scene::Game::troop(int)` | 0x22F54 / 0x23D58 | `r10`, initialized to 0 at method entry | `IsTroops(...)` succeeds; the selected BASE_DATA +0xA0 check is positive; after SetArmyMove, Game +0xA7E4 must equal 2 |
| 1 | `Scene::Game::longTap()` | 0x2A730 / 0x2B634 | literal `mov r1,#1` | after `sendHeadBase()`, Game +0xA7E4 must equal 2 |
| 2 | `Scene::Game::updateItemEffect()` | 0x311F8 / 0x32274 | Game +0xA7E4 value, which is compared with 2 and remains 2 at the call | after `ItemEffect::playShield()`, mode selector is 2 |

### Slot 0 — accepted troop action

`Game::troop(int)` entry is ARMv7 0x22E80 / ARMv6 0x23C84. ARMv7 initializes r10=0 at 0x22EA8 and passes it unchanged as the TutorialStatus key at 0x22F50. The method first calls `IsTroops(Game +0xA620, Game +0xA7E8, argument, 0)`; a false result exits before the later TutorialStatus call. It then resolves BASE_DATA[Game +0xA620] and requires its +0xA0 value to be positive before reaching the successful troop-send path. After `SetArmyMove`, it reads Game +0xA7E4 and calls `check(0)` only when the selector is exactly 2. ARMv6 has the same branch and literal-zero key.

This proves slot0 is armed after the validated troop-action path in selector2; it does not by itself assign a user-facing label to that step.

### Slot 1 — long-tap head-base action

`Game::longTap()` entry is ARMv7 0x2A610 / ARMv6 0x2B514. After its `sendHeadBase()` call (ARMv7 0x2A710), it checks Game +0xA7E4 == 2. On that exact branch it passes literal key 1 to `TutorialStatus::check` at 0x2A730 / 0x2B634. Thus slot1 is armed by this selector2 long-tap/head-base path, not by a generic long-press in every mode.

### Slot 2 — shield ItemEffect path

`Game::updateItemEffect()` entry is ARMv7 0x30FB4 / ARMv6 0x32030. After `ItemEffect::playShield()` (ARMv7 0x311CC / ARMv6 0x32248), it reads Game +0xA7E4 and calls TutorialStatus::check only when that value is 2 (ARMv7 0x311D8–0x311F8; ARMv6 0x3224C–0x32274). Because r1 still contains the selector value 2 at the call, the key is 2. The nearby `-1` stored in the stack slot at +0x14 is for the surrounding exception/unwind cleanup state; it is not the check key.

### Meaning and limits

These direct callsites establish the full key assignment:
- key0 — accepted Game::troop path in selector2;
- key1 — longTap/sendHeadBase path in selector2;
- key2 — shield ItemEffect completion/setup path in selector2.

All three feed the same `check` → counter → delayed `checkmark.yas` Animation path. Slot names remain numeric because the three `getText` strings and player-facing tutorial labels have not yet been resolved. The shared Texture +0x48 source path also remains open.

## TutorialStatus::createTexture — exact Texture paths and Objective-C localization inputs — 2026-12-10

This resolves the constant strings passed by TutorialStatus::createTexture and records an ARMv6/ARMv7 data mismatch rather than normalizing the two slices to one assumed localization table.

### Texture::load inputs

`TutorialStatus::createTexture()` is ARMv7 0xE5F94 / ARMv6 0xE7DD8. The first call loads member Texture +0x00; the second loads Texture +0x48.

| TutorialStatus member | ARMv7 CFString object | ARMv6 CFString object | Exact NSString value |
|---:|---:|---:|---|
| +0x00 | 0x1033DC | 0x1053DC | `window_tutorial_01.png` |
| +0x48 | 0x1033EC | 0x1053EC | `checkmark.png` |

Both CFString objects use the old 32-bit constant-string layout `[isa=0, flags=0x7C8, cStringPointer, length]`. The underlying bytes are identical across slices: `window_tutorial_01.png` is 22 bytes and `checkmark.png` is 13 bytes.

Instruction references:
- ARMv7: literal at 0xE6084 (0x1D424) + PC from add at 0xE5FB0 resolves 0x1033DC; literal at 0xE6088 (0x1D428) + PC from add at 0xE5FBC resolves 0x1033EC.
- ARMv6: literal at 0xE7EC8 (0x1D5E0) + PC from add at 0xE7DF4 resolves 0x1053DC; literal at 0xE7ECC (0x1D5E4) + PC from add at 0xE7E00 resolves 0x1053EC.

These are exact resource path strings passed to Texture::load(NSString*); the presence of the files in the reduced resource archive is a separate question.

### Three getText keys used by Texture[3]

createTexture indexes the three-element Texture array at TutorialStatus +0xAC in order 0,1,2. For each index it passes one constant NSString to `TutorialStatus::getText(NSString*)`, then passes that returned string to `Texture::createText(NSString*,12,0,Rgb const&)`.

| Texture array index | ARMv7 CFString object | ARMv7 key | ARMv6 CFString object | ARMv6 key |
|---:|---:|---|---:|---|
| 0 | 0x1033FC | `Troop` | 0x1045FC | `CommonSentence` |
| 1 | 0x10340C | `MoveHead` | 0x10540C | `MoveHead` |
| 2 | 0x102B9C | `Item` | 0x104A9C | `40` |

The constant-string contents are read directly from the CFString objects and their referenced cstring bytes. The differing V6 keys are not inferred translations of the V7 keys: the ARMv6 code references different constant-string objects. V6 also contains separate `Troop` and `Item` CFString objects (0x1053FC and 0x104B9C), but the createTexture instructions do not reference those objects for array indices 0 and 2.

ARMv7 key pointer derivation:
- Texture[0]: literal at 0xE608C (0x1D41C), add at 0xE5FD8 → CFString 0x1033FC (`Troop`).
- Texture[1]: literal at 0xE6094 (0x1D3EC), add at 0xE6018 → CFString 0x10340C (`MoveHead`).
- Texture[2]: literal at 0xE6098 (0x1CB44), add at 0xE6050 → CFString 0x102B9C (`Item`).

ARMv6 key pointer derivation:
- Texture[0]: literal at 0xE7ED0 (0x1C8D8), add at 0xE7E1C → CFString 0x1045FC (`CommonSentence`).
- Texture[1]: literal at 0xE7ED8 (0x1D5A8), add at 0xE7E5C → CFString 0x10540C (`MoveHead`).
- Texture[2]: literal at 0xE7EDC (0x1CD00), add at 0xE7E94 → CFString 0x104A9C (`40`).

The third argument to createText is 12, the fourth integer is 0, and a shared `Rgb const&` is passed as the stack argument. This note does not rename the label text from the key alone; it only records the lookup inputs.

### getText — localizedStringForKey:value:table: argument layout

`TutorialStatus::getText(NSString*) const` entries are ARMv7 0xE5F30 and ARMv6 0xE7D74. The second Objective-C message send in each method is the selector `localizedStringForKey:value:table:`:

| Slice | Selector-ref cell | Selector cstring | ObjC call site |
|---|---:|---:|---:|
| ARMv7 | 0x1005E0 | 0xF7D80 | 0xE5F74 |
| ARMv6 | 0x1025E0 | 0xF9D80 | 0xE7DB8 |

At that second message send, the original getText parameter is moved into r2 as the lookup key; a CFString fallback is in r3; and the CFString table name is placed in the first stack argument. The two constant-string inputs are:

| Slice | tableName object/value | fallback object/value |
|---|---|---|
| ARMv7 | CFString 0x10262C → `Tutorial` | CFString 0x102EFC → `wholebody_damon.png` |
| ARMv6 | CFString 0x10452C → `o_` | CFString 0x104EFC → `wholebody_damon.png` |

Both fallback objects are 19-byte CFStrings and both resolve to the exact same `wholebody_damon.png` cstring. ARMv7's tableName is the eight-byte string `Tutorial`; ARMv6's computed tableName is the two-byte string `o_`. Do not silently substitute `Tutorial` into the ARMv6 path merely because a separate V6 CFString with that value exists at 0x10462C: the `getText` add-PC instruction points to 0x10452C.

### Matching the V7 keys to the bundled English.strings table

The extracted application bundle contains a binary plist at `English.lproj/Tutorial.strings`. Its dictionary has 28 entries and contains all three V7 createTexture keys verbatim:

| V7 key | Exact value in English.lproj/Tutorial.strings |
|---|---|
| `Troop` | `Move Troops` |
| `MoveHead` | `Relocate HQ` |
| `Item` | `Items` |

This establishes the V7 visible section labels from the actual bundle data, not from inference based on the key names. The same file also contains numeric Story/tutorial keys 0..24; the three named labels are additional dictionary keys.

The V6 lookup inputs do not match that bundled table:
- computed tableName is `o_`; there is no `English.lproj/o_.strings` in the extracted .app;
- key0 `CommonSentence` is not a key in Tutorial.strings;
- key1 `MoveHead` exists in Tutorial.strings, but tableName still differs;
- key2 `40` is not a key in Tutorial.strings (it is a numeric key in the separate CommonSentence.strings file).

The reduced .app does contain `English.lproj/CommonSentence.strings`; its key `40` maps to the string `Woo hoo!\r\nNow we're cookin'!\r\n  `. That does not repair the V6 call as actually encoded, because its third argument is still `o_`, not `CommonSentence`. Do not claim that V6 retrieves the CommonSentence value through this path without explaining the table argument.

**Confirmed:** V7 getText inputs resolve to the three visible labels above through the bundled Tutorial.strings file.  
**Confirmed mismatch:** the V6 pointer-derived table and key set does not match that file.  
**Open:** whether V6 uses a different, absent localization table at runtime, whether its constant references are malformed, or whether the reduced archive omits the corresponding resource. The fallback `wholebody_damon.png` is passed as the NSString value argument if the lookup misses; no claim is made that this fallback was displayed on a device.

### Preceding Objective-C receiver setup — corrected: NSBundle mainBundle in both slices

The previous interpretation that the first TutorialStatus::getText message used `setFloat:forKey:` (ARMv7) or `networkStatusNotificationsEnabled` (ARMv6) was caused by a +0x100 address-calculation error and is withdrawn. The actual register-indexed loads resolve to the Objective-C selector `mainBundle` in both slices, and the class reference is externally relocated to `_OBJC_CLASS_$_NSBundle`.

#### ARMv7 exact effective addresses

The first objc_msgSend is at 0xE5F50:
- At 0xE5F3C, ldr r12,[pc,#0x3c] reads literal 0x1A5D8 from 0xE5F80.
- At 0xE5F40, ldr r0,[pc,#0x3c] reads literal 0x1A7E0 from 0xE5F84.
- At 0xE5F48, ldr r1,[pc,r12] uses PC=0xE5F50 and reads selector-ref cell 0x100528. That cell contains 0x000F5C28, whose cstring is `mainBundle`.
- At 0xE5F4C, ldr r0,[pc,r0] uses PC=0xE5F54 and reads class-ref cell 0x100734. The on-disk word is zero, but the Mach-O external relocation record at r_address 0x100734 resolves it to `_OBJC_CLASS_$_NSBundle`.

The external relocation details are: LC_DYSYMTAB external relocation record index 10; r_address=0x100734; r_info=0x0C00620E; symbol index 25102; pcrel=0; length=2 (32-bit word); extern=1; type=0. Thus zero bytes on disk are expected for this externally relocated class reference, not evidence that the classref is unresolved.

#### ARMv6 exact effective addresses

The first objc_msgSend is at 0xE7D94:
- At 0xE7D80, ldr r12,[pc,#0x3c] reads literal 0x1A794 from 0xE7DC4.
- At 0xE7D84, ldr r0,[pc,#0x3c] reads literal 0x1A99C from 0xE7DC8.
- At 0xE7D8C, ldr r1,[pc,r12] uses PC=0xE7D94 and reads selector-ref cell 0x102528. That cell contains 0x000F7C28, whose cstring is `mainBundle`.
- At 0xE7D90, ldr r0,[pc,r0] uses PC=0xE7D98 and reads class-ref cell 0x102734. Its on-disk word is zero; the external relocation resolves it to `_OBJC_CLASS_$_NSBundle`.

The ARMv6 external relocation is likewise record index 10, r_address=0x102734, r_info=0x0C00620E, symbol index 25102, pcrel=0, length=2, extern=1, type=0.

#### Correct native call sequence

Both slices therefore perform:
1. [NSBundle mainBundle] (class reference `_OBJC_CLASS_$_NSBundle`, selector `mainBundle`);
2. [bundle localizedStringForKey:key value:fallback table:tableName].

This matches the known-good IntroductionText lookup pattern; the TutorialStatus implementation does not have a receiver/classref anomaly. The earlier wrong SELRef addresses 0x100628 and 0x102228 were unrelated cells and must not be used for this call.

**Confirmed:** the receiver setup is the standard NSBundle mainBundle call in ARMv7 and ARMv6. The external relocation, not a nonzero file byte, supplies the NSBundle class pointer.

**Still open:** the separate architecture-specific V6 table/key mismatch (`o_`, `CommonSentence`, `MoveHead`, `40`) remains exactly as recorded above. The successful NSBundle binding does not explain or repair it; no `English.lproj/o_.strings` was found in the extracted app.


### V6 `o_` table-name CFString and extracted bundle localization inventory

The V6 tableName constant at CFString object VA 0x10452C is independently decoded from the actual __cfstring object, not just from the cstring label:
- CFString object: VA 0x10452C; file offset 0x10352C.
- 32-bit words: isa=0x00000000, flags=0x000007C8, cStringPointer=0x000FA210, length=2.
- The cstring at VA 0x0FA210 is exactly the two bytes `o_` followed by NUL.

The extracted app's Info.plist SHA-256 is `7a440225f43c837ffcdc17175ae5daa5545347c77a5ec14e6a07ae44179deb2b`. Relevant fields: CFBundleIdentifier=`com.square-enix.HillsAndRiversRemain`; CFBundleDevelopmentRegion=`English`; CFBundleLocalizations is absent. The only top-level localization directory in the extracted .app is `English.lproj`; additional `.lproj` directories are confined to `Settings.bundle` and contain only Root.strings.

Resource plist hashes and values:
- `English.lproj/Tutorial.strings`: 2,507 bytes; SHA-256 `c8691a3bdc1924bb5b1e48868c7fb37eb3bc2c23d9d4424982222bf83a47ce83`; 28 entries; exact V7 key mappings are listed above.
- `English.lproj/CommonSentence.strings`: 2,005 bytes; SHA-256 `04be52ac67c23ae0ce5f407cfcc8d332577910c7063534ba1fdf1c445f652a16`; 54 entries; key `40` maps to `Woo hoo!\r\nNow we're cookin'!\r\n  `.
- Complete extracted app file inventory contains no `o_.strings` under any `.lproj`, and no top-level `o_.lproj` or `o_.strings` resource. `English.lproj/CommonSentence.strings` is not an alias for table `o_` at the native call site.

**Confirmed for the extracted bundle:** no table named `o_` is supplied; the V6 call uses that exact table-name NSString. The bundle metadata defaults to English and does not enumerate alternative app localizations.

**Open boundary:** the source archive is a reduced app-bundle subset. This inventory proves absence from the supplied extracted bundle, not from an unprovided original/full app package or a runtime-generated resource. Do not silently route V6 to CommonSentence or Tutorial.

## TutorialStatus V6 missing-table fallback is passed through the text rasterizer — 2026-12-10

This checkpoint follows the V6 `NSBundle.localizedStringForKey:value:table:` result to the three section-label Texture objects. It keeps the distinction between an NSString fallback value and an image-resource path.

### Confirmed Objective-C arguments and three call sites

The V6 `TutorialStatus::getText(NSString*) const` call passes:
- receiver: `[NSBundle mainBundle]`, with the classref externally relocated to `_OBJC_CLASS_$_NSBundle`;
- selector: `localizedStringForKey:value:table:` (call at ARMv6 0xE7DB8);
- key: respectively `CommonSentence`, `MoveHead`, and `40`;
- fallback `value:`: CFString at VA 0x104EFC, cstring `wholebody_damon.png` (19 bytes);
- `table:`: CFString at VA 0x10452C, cstring `o_` (2 bytes).

The three call/consumer pairs in `TutorialStatus::createTexture` are:
- getText at ARMv6 0xE7E28, then `Texture::createText` at 0xE7E48;
- getText at 0xE7E68, then `Texture::createText` at 0xE7E80;
- getText at 0xE7EA0, then `Texture::createText` at 0xE7EB8.

Each `createText` call receives font-size 12, style/mode integer 0, and the same `Rgb const&`. The destination is the next element of the three-Texture array at TutorialStatus +0xAC. The method does not pass the returned NSString to `Texture::load`.

### Confirmed downstream path: the fallback is text, not a PNG load

ARMv6 `Texture::createText` is at 0x5A1BC; ARMv7 is at 0x58C30. Both wrappers call `ipl::createTextTexture` (ARMv6 0x5A214; ARMv7 0x58C88), then store the generated GL texture name and logical/backing dimensions in the Texture object. The rasterizer uses NSString line splitting and `UIFont.systemFontOfSize:` / `sizeWithFont:`, then `drawAtPoint:withFont:` into an RGBA bitmap before `glTexImage2D`. The complete shared text-raster path is documented above under “Confirmed two-pass NSString processing, dimensions, and text GL upload state” and “Confirmed CGSize truncation and the four distinct Texture dimensions”; the same function is used by this TutorialStatus caller.

Therefore `wholebody_damon.png` is consumed as the localized NSString value returned by `getText`, and then drawn as glyphs into a text Texture. It is **not** interpreted as a file name by this path. This is distinct from TutorialStatus member Texture +0x00 and +0x48, whose separate `Texture::load` arguments are `window_tutorial_01.png` and `checkmark.png`.

### Evidence classification

**Confirmed:**
- V6 supplies table `o_`, keys `CommonSentence`, `MoveHead`, `40`, and nonempty fallback `wholebody_damon.png`.
- The user's full extracted file_catalog.csv also contains no o_.strings or o_.lproj anywhere in the shipped app tree; English.lproj/CommonSentence.strings is not the table passed by this method.
- All three returned NSString values are passed directly into `Texture::createText(NSString*,12,0,Rgb const&)` and the shared NSString rasterizer, not `Texture::load`.
- All three destination Textures belong to TutorialStatus +0xAC[0..2] and are drawn in fixed slot order by `drawSections()`.

**Inferred for the full extracted app bundle under ordinary NSBundle lookup behavior:** since the requested table/key pairs are not present anywhere in the complete file_catalog.csv inventory, each lookup returns the supplied nonempty value: fallback. Consequently all three V6 section-label Textures contain the same rendered text `wholebody_damon.png`. This is a deterministic consequence of the documented API contract and the extracted resource inventory, but not a live-device capture.

Apple documents that `localizedString(forKey:value:table:)` returns `value` when the key is not found and the fallback value is nonnil/nonempty: https://developer.apple.com/documentation/foundation/bundle/localizedstring%28forkey%3Avalue%3Atable%3A%29 (checked 2026-12-10). Apple also documents the `NSShowNonLocalizedStrings` user-default exception: when enabled, the lookup logs and capitalizes the key instead. The executable/archive inspection has not established that this user default is enabled or disabled on any device; preserve that as a runtime condition, not as a reason to silently replace the key/table data.

**Open:**
- whether the original full V6 distribution contains an `o_.strings` resource omitted by this reduced archive;
- whether an app/runtime resource registration supplies an `o_` table outside the extracted bundle;
- actual rendered output and the device's `NSShowNonLocalizedStrings` setting.

`wholebody_damon.png` is present in the companion png.zip (stored PNG entry, 122,688 bytes), but this fallback-text path passes the literal name as a string and rasterizes text; it does not open that PNG.


## TutorialStatus initialization/update/draw are selector-2-only — complete direct-call census — 2026-12-10

This audit checks every direct TutorialStatus symbol reference in the retained ARMv7 and ARMv6 __TEXT,__text disassemblies, not merely the already known constructor path.

### Creation gate and all Game::createTexture callers

Scene::Game::createTexture() contains the sole direct call to TutorialStatus::createTexture() in each slice. Before reaching it, the method compares Game +0xA7E4 with literal 2:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Load mode selector | 0x16674–0x16678 | 0x171AC–0x171B4 |
| Compare selector with 2 | 0x1667C | 0x171B8 |
| Branch around TutorialStatus setup when unequal | 0x16680 → 0x16754 | 0x171BC → 0x17290 |
| Call TutorialStatus::createTexture | 0x16750 | 0x1728C |

All direct callers of Game::createTexture itself were also enumerated. They all converge through the selector comparison above:

| Caller | ARMv7 call/tail-branch | ARMv6 call/tail-branch |
|---|---:|---:|
| Game::updateIntroduction | 0x17614 | 0x181E0 |
| Game::startEpilogue | 0x382F4 | 0x39494 |
| Game::startTutorial | 0x39C68 | 0x3AE70 |
| Game::startNetworkGame | 0x3A090 | 0x3B2A0 |
| Game::startFreeGame | 0x3A3F8 | 0x3B620 |
| Game::startResumeGame | 0x3A6B8 | 0x3B910 |

The fact that updateIntroduction also calls the shared Game::createTexture method does not create a Story-mode TutorialStatus panel: the shared method skips that subobject's texture setup unless the current selector is exactly 2. Epilogue, Network, Free Map and Resume callers are subject to the same inner gate; their caller identity does not override it.

### Update gate

The only direct call to TutorialStatus::update() in each complete slice is from Game::updateGamePlay. The call is guarded by the same exact selector value:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Load Game +0xA7E4 | 0x30D9C | 0x31DCC |
| Compare with 2 | 0x30DA0 | 0x31DD0 |
| Skip call when unequal | 0x30DA4 → 0x30DB4 | 0x31DD4 → 0x31DE4 |
| Call TutorialStatus::update | 0x30DB0 | 0x31DE0 |

Thus the three delayed checkmark counters and their Animation map are advanced only on selector-2 GamePlay update passes. The previously documented threshold of 31 updateWait invocations is not a global-frame threshold for other modes.

### Draw gate

The only direct call to TutorialStatus::draw() in each complete slice is from Game::DrawGamePlay, again behind an exact selector-2 comparison:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Load selector | 0x3DFE4 | 0x3F2D0 |
| Compare with 2 | 0x3DFE8 | 0x3F2D4 |
| Skip call when unequal | 0x3DFEC → 0x3DFFC | 0x3F2D8 → 0x3F2E8 |
| Call TutorialStatus::draw | 0x3DFF8 | 0x3F2E4 |

For selector 2, the draw routine calls drawWindow, drawSections, then draws the entries in the Animation map. For selectors other than 2 this entire TutorialStatus draw call is skipped.

### Complete direct-reference census

A symbol-reference scan over the full retained ARMv7 and ARMv6 __TEXT,__text disassemblies found the same direct-call inventory in both slices:

| Symbol | ARMv7 direct calls | ARMv6 direct calls | Result |
|---|---:|---:|---|
| TutorialStatus::createTexture | 1 (Game::createTexture) | 1 (Game::createTexture) | sole creation route, selector-2 gate |
| TutorialStatus::getText | 3 (all inside createTexture) | 3 (all inside createTexture) | no secondary label producer |
| TutorialStatus::update | 1 (Game::updateGamePlay) | 1 (Game::updateGamePlay) | selector-2 gate |
| TutorialStatus::draw | 1 (Game::DrawGamePlay) | 1 (Game::DrawGamePlay) | selector-2 gate |
| TutorialStatus::check | 3 | 3 | previously documented troop / longTap / shield paths |
| TutorialStatus constructors/destructor | lifecycle calls | lifecycle calls | object ownership/cleanup, not an alternate label producer |

The only getText callers are the three slots in TutorialStatus::createTexture; no other method supplies alternate keys/table values to these three section textures. The only internal creation path reaches the already identified V6 constants/table. No in-binary direct override or mode-independent initialization path was found in the complete two-slice text section.

**Confirmed:** TutorialStatus texture creation, update and draw are all guarded by Game +0xA7E4 == 2 in both architectures. The V6 table/key mismatch is therefore confined to the selector-2 TutorialStatus implementation; no alternate internal callsite substitutes V7 keys or a different localization table.

**Scope limit:** this negative callsite census covers the retained executable's complete __TEXT,__text direct references. It does not exclude external code injection, runtime modification, or resources omitted from the reduced app archive. No such override is evidenced by the supplied binary.

## TutorialStatus image Texture::load failure path — no graceful missing-resource fallback — 2026-12-10

This traces the two filenames used by TutorialStatus: Texture +0x00 loads window_tutorial_01.png and Texture +0x48 loads checkmark.png. Both files are present in the companion repository's original png.zip (ZIP-LZMA entries: window_tutorial_01.png 4,287 bytes; checkmark.png 3,407 bytes). The full extracted catalogue confirms both as root-level files beside the archives: Payload/国破れて山河.app/window_tutorial_01.png and Payload/国破れて山河.app/checkmark.png. This matches the main-bundle root lookup used by Texture::load; only the earlier reduced checkout failed to materialize them as loose files. The Windows TutorialStatus renderer has not yet loaded/drawn this pair, so that is a port-integration gap rather than missing original art.

### Texture::load always disposes the prior GL texture first

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Texture::load entry | 0x58BD8 | 0x5A160 |
| Calls Texture::dispose | 0x58BEC | 0x5A174 |
| Calls ipl::createTexture | 0x58C00 | 0x5A188 |
| Stores successful returned GL name at Texture +0 | 0x58C14 | 0x5A19C |
| Texture::dispose entry | 0x58B84 | 0x5A10C |

Texture::dispose checks the current GL name: if nonzero, calls glDeleteTextures(1,&name); it then writes zero to Texture +0. The routine does not clear backing dimensions +0x2C/+0x30. Texture::load calls dispose before attempting the replacement load, then stores the new GL name and width/height only after ipl::createTexture returns successfully. It does not retain the old GL texture as a fallback.

### Bundle-resource read chain

Both slices use the same call chain:

Texture::load → ipl::createTexture → File::readAllFileBundle → File::bundlePath → File::readAllFile → UIImage imageWithData → createTextureFromImage.

| Routine / operation | ARMv7 | ARMv6 |
|---|---:|---:|
| ipl::createTexture entry | 0xB77C | 0xC0A4 |
| File::readAllFileBundle call | 0xB7E4 | 0xC10C |
| File::bundlePath entry | 0x576E0 | 0x58BFC |
| File::readAllFile call inside readAllFileBundle | 0xC218 | 0xCB50 |
| File::readAllFile entry | 0x577DC | 0x58CF8 |
| createTextureFromImage call | 0xB844 | 0xC16C |

bundlePath uses NSBundle mainBundle and pathForResource:ofType:, obtains UTF8String from the returned NSString, and constructs a std::string. There is no explicit nil/empty guard between the Objective-C path lookup, UTF8String and std::string construction. Therefore a missing NSBundle path is not routed to a named fallback resource by this helper.

### File-open failure is logged and asserted

File::readAllFile constructs an ifstream, opens the computed path, then tests the stream-state word after open:

- ARMv7: state load/check at 0x57858–0x57860. A nonzero state takes the error path, calls NSLog and then __assert_rtn at 0x57898; the assert line argument is 27.
- ARMv6: state load/check at 0x58D74–0x58D7C. A nonzero state takes the matching NSLog/assert path and calls __assert_rtn at 0x58ED4; the assert line argument is 43.

The format string in the executable is exactly “File::readAllFile : invalid file(%s)”. No branch returns an empty byte vector or a placeholder image from this invalid-file path. The relevant strings and call sequence are present in both slices.

If an image byte stream is obtained, createTexture then calls UIImage imageWithData: and passes the result to createTextureFromImage. That function immediately sends CGImage to the UIImage and calls CGImageGetWidth/CGImageGetHeight, with no preceding nil check: ARMv7 objc_msgSend 0xB590, CGImageGetWidth 0xB598, CGImageGetHeight 0xB5A4; ARMv6 0xBE9C, 0xBEA8, 0xBEB4. No substitute UIImage or fallback Texture is selected in this path for an undecodable image.

### Evidence classification and limits

**Confirmed:**
- Texture::load first disposes any prior GL texture and zeros Texture +0.
- The bundle read chain has no explicit nil-path fallback.
- A nonzero ifstream state after open reaches NSLog and __assert_rtn in both slices; no empty Texture or prior-texture recovery branch exists.
- Image decode output is dereferenced through CGImage without an explicit nil guard.

**Inferred conditionally:** if window_tutorial_01.png or checkmark.png is truly absent from the runtime bundle used by this code, Texture::load does not silently leave a usable prior texture or draw a built-in placeholder. Depending on the NSBundle path lookup result, failure reaches an unchecked null-string construction or the logged invalid-file assertion; a failed/empty UIImage has no checked fallback either.

**Open:** the companion png.zip contains both PNGs, but the original app's archive extraction/lookup behavior and exact runtime NSBundle path have not been verified on device. No live screen capture is available yet.

## TutorialStatus checkmark.yas — parsed resource and external Texture override — 2026-12-10

This closes the distinction between the .yas animation file and the PNG named in its internal texture-name table. ARMv6 and ARMv7 agree on the path.

### The supplied checkmark.yas resource parses to 15 frames and 11 texture records

Bundle member: `Hills and Rivers Remain/Payload/国破れて山河.app/checkmark.yas`.

- File size: 928 bytes (0x3A0).
- SHA-256: `c0760e64a719d686b2404d57afc077484d57463a9224c7a0c37124b94c7c846d`.
- Eight-word little-endian header: magic `YAS\0`; version field 1; unknown word 0; frame count 15; sections offset 0x20; name-table length 0x40; texture-record table length 0x160 (352); frame-data length 0x1E0 (480).
- Name slots: slot 0 is empty; slot 1 is exactly `checkmark.png` (NUL-terminated at file offset 0x40).
- Eleven 32-byte texture records begin at file offset 0x60. Every record's name_slot field is 1, so every record refers to the same `checkmark.png` slot.
- Fifteen frame records start at 0x1C0. Each has signed duration tick 1 and six texture references. Across the frames, the records referenced are indices 0..10. Parsing consumes exactly through 0x3A0; there is no trailing frame-data remainder.

These values use the existing inspector layout in `tools/inspect_yas.py`: header `<8I`, name slots 32 bytes, texture records `<I12h4B` (32 bytes), and variable frame records with an 8-byte prefix plus four bytes per texture reference. The result is a structural parse of the actual bundled file, not just a header/string scan.

### Animation::open reads the .yas through the same file reader

`yas::Animation::open(char const*)` is ARMv7 0x78804 / ARMv6 0x7A05C. It first calls `Animation::close()` (V7 0x78860; V6 0x7A0B8), builds a filename key and consults the shared YAS byte-content cache. On a cache miss it resolves the bundle path and reads the file using the common File helpers:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| File::bundlePath call | 0x78990 | 0x7A1E8 |
| File::readAllFile call | 0x789A4 | 0x7A1FC |

The common `File::readAllFile` failure behavior is the already documented `NSLog("File::readAllFile : invalid file(%s)")` followed by `__assert_rtn` when the ifstream open-state is invalid. The byte cache can avoid a repeated disk read after the named resource has been loaded successfully; it is not an alternate parser or a missing-file fallback. The supplied archive contains checkmark.yas at the exact bundle path above.

### TutorialStatus supplies a non-null shared Texture to Animation::loadTexture

The delayed-checkmark setup passes the address `TutorialStatus +0x48` as the second argument to `Animation::loadTexture`:

| Slice | Build second argument | Call |
|---|---:|---:|
| ARMv7 | 0xE62F8 (`add r1,r6,#72`) | 0xE6300 |
| ARMv6 | 0xE8140 (`add r1,r6,#72`) | 0xE8148 |

`TutorialStatus +0x48` is the shared Texture that `TutorialStatus::createTexture()` previously loaded from the constant path `checkmark.png`. It is not a null/default argument.

`Animation::loadTexture(ipl::Texture*)` is ARMv7 0x78EB8 / ARMv6 0x7A710. It stores the incoming argument in its local frame and tests it:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Compare supplied Texture pointer against zero | 0x7900C | 0x7A864 |
| Store a non-null pointer into Animation +0x64 | 0x79020 | 0x7A878 |
| Branch around internal per-record texture loading | 0x79024 → 0x79170 | 0x7A87C → 0x7A9C8 |
| Null-override path's `loadTexturePtr` call | 0x790BC | 0x7A914 |

When the supplied pointer is non-null, the method stores it at `Animation +0x64` and takes the branch that skips the `loadTexturePtr` call and its per-record image-loading path. The embedded name table and the 11 texture records are still parsed to build the YAS frame/texture geometry; they do not cause another PNG open in this override path.

For completeness, the null-override path calls `ipl::loadTexturePtr(NSString*)`: ARMv7 helper entry 0x49A8C, ARMv6 0x4ADA8. That helper allocates an `ipl::Texture`, calls its constructor, and calls `Texture::load(NSString*)` at ARMv7 0x49B30 / ARMv6 0x4AE4C. That is the generic standalone YAS texture route, but it is bypassed by TutorialStatus's non-null +0x48 override.

### Draw confirms the shared +0x64 Texture is actually used

`yas::Animation::draw() const` checks `Animation +0x64` before choosing the per-record shared_ptr map:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Draw entry | 0x7932C | 0x7AB80 |
| Load/test Animation +0x64 | 0x79364–0x7936C | 0x7ABB8–0x7ABC0 |
| Bind supplied Texture | 0x79374 | 0x7ABC8 |
| Apply supplied Texture filter | 0x7937C | 0x7ABD0 |
| If +0x64 is zero, find per-ID texture in Animation +0x68 map | 0x793CC–0x793E0 | 0x7AC20–0x7AC34 |

With a non-null +0x64 pointer, draw binds and filters that exact supplied Texture; only the zero case resolves individual per-ID Texture shared_ptrs from the map at +0x68. This verifies that TutorialStatus's common +0x48 texture is the image actually used to render the checkmark YAS records.

### Combined consequence for the reduced archive

**Confirmed:**
- `checkmark.yas` exists and its texture-name table contains `checkmark.png`.
- TutorialStatus passes the preloaded Texture at +0x48 into Animation::loadTexture in both slices.
- The non-null override is stored at Animation +0x64, causing loadTexture to bypass its internal loadTexturePtr/Texture::load-per-record route.
- Animation::draw binds this supplied override Texture and uses it for the animation frames.

**Inferred conditionally:** the YAS records themselves do not trigger a second independent read of `checkmark.png` when used by TutorialStatus. The image is still required earlier when TutorialStatus::createTexture loads its shared member Texture +0x48 from `checkmark.png` via the ordinary Texture::load path. If that PNG is genuinely absent from the runtime bundle, the earlier Texture::load failure path remains decisive; the presence of checkmark.yas cannot replace the missing bitmap.

**Confirmed:** checkmark.png is present at the original app-bundle root in the full extracted catalogue, matching the native main-bundle lookup location. **Open:** the SDL TutorialStatus renderer has not yet loaded/drawn this asset. No device runtime capture is available.

## TutorialStatus shared checkmark Texture ownership and Animation lifetime — 2026-12-10

This checkpoint follows the non-null Texture pointer passed to each TutorialStatus checkmark Animation through constructor, close/reopen, explicit texture disposal, per-Animation destruction and TutorialStatus member destruction. Both ARM slices agree.

### Animation +0x64 is a raw borrowed pointer, initialized null then assigned by loadTexture

`yas::Animation::Animation()` initializes the override pointer to null on its normal constructor path:
- ARMv7 Animation C2 entry 0x78CAC; normal epilogue stores zero at Animation +0x64 at 0x78E80.
- ARMv6 Animation C2 entry 0x7A504; normal epilogue stores zero at +0x64 at 0x7A6D8.

`Animation::loadTexture(ipl::Texture*)` stores a non-null second argument directly into Animation +0x64 (ARMv7 0x79020; ARMv6 0x7A878). This is a raw 32-bit pointer store; the handler does not construct/copy a `shared_ptr` for this member and does not increment a reference count. `Animation::draw()` uses the same pointer directly for bind/filter when nonzero (V7 0x79374/0x7937C; V6 0x7ABC8/0x7ABD0). The member is therefore a borrowed override pointer, not an owning Texture handle.

### close/open do not dispose or clear the borrowed Texture pointer

`Animation::close()` has matching instruction effects in both slices:
- ARMv7 entry 0x78614; ARMv6 entry 0x79E78.
- It resets playback/frame state and frees frame/index buffers +0x58/+0x5C; it zeroes ordinary playback/dimension fields including +0x48.
- It does **not** write Animation +0x64, clear the internal shared_ptr Texture map +0x68, or destroy the TextureInfo map +0x84.

`Animation::open()` calls close first (ARMv7 call 0x78860; ARMv6 call 0x7A0B8), then parses/rebuilds the selected YAS frame data. It does not dispose the borrowed Texture override. In the TutorialStatus path, the following `loadTexture(TutorialStatus +0x48)` call rewrites +0x64 with the current shared Texture address before the animation is shown/played.

### disposeTexture only clears Animation's internally owned per-ID Texture map

`Animation::disposeTexture()` is a very small method:
- ARMv7 entry 0x787D4; ARMv6 entry 0x7A02C.
- It adds 0x68 to `this` and invokes `boost::unordered_map<int,shared_ptr<ipl::Texture>>::clear()`.
- It does not write +0x64 and does not clear TextureInfo map +0x84.

The complete retained __TEXT,__text direct-call census finds exactly two direct callers in each slice, both on separate Game-owned stage/start Animation objects:

| Caller | Animation receiver offset from Game | ARMv7 disposeTexture call | ARMv6 call |
|---|---:|---:|---:|
| Game::updateStartAnimation | +0x45DC | 0x17060 | 0x17C00 |
| Game::updateStageAnimation | +0x4514 | 0x17154 | 0x17CFC |

No TutorialStatus method calls disposeTexture on its AnimationMap values. The map-owned checkmark Animation therefore keeps its borrowed +0x64 pointer until its own destruction; it does not lose that pointer during the stage-animation cleanup path.

### Animation destructor does not release the borrowed +0x64 pointer

`Animation::~Animation()` is ARMv7 0x78B30 / ARMv6 0x7A388. When the constructed flag at +0x04 is nonzero it calls close (V7 0x78B98; V6 0x7A3F0), then destroys its owned members:
- vector of marker/position records at +0xA8;
- TextureInfo map at +0x84;
- shared_ptr<Texture> map at +0x68;
- filename std::string at +0x60.

The destructor contains no delete, Texture destructor call, shared_ptr release, or zero-store for the raw override at +0x64. That is consistent with the raw borrowed-pointer behavior; it does not own the separately supplied TutorialStatus Texture.

### TutorialStatus member destruction order keeps the borrowed Texture alive through Animation teardown

`Scene::TutorialStatus::~TutorialStatus()` is ARMv7 0x467F0 / ARMv6 0x47B0C. The native member teardown order is:

| Member | ARMv7 destructor call | ARMv6 destructor call |
|---|---:|---:|
| three section Texture objects at TutorialStatus +0xAC | 0x46848 | 0x47B64 |
| AnimationMap<int,Animation> at +0x90 | 0x46880 / 0x46898 | 0x47B98 / 0x47BB0 |
| shared checkmark Texture at +0x48 | 0x468B0 / 0x468C8 | 0x47BCC / 0x47BE4 |
| window Texture at +0x00 | 0x468DC / 0x468FC | 0x47BF8 / 0x47C18 |

The AnimationMap destructor destroys its inline Animation values before the separately owned Texture at +0x48 is destroyed. Each Animation destructor may call close and releases its own +0x68 shared_ptr map, but it does not dereference or release +0x64. The borrowed checkmark Texture object therefore remains alive for the entire AnimationMap destruction sequence, and its own Texture destructor runs only afterward.

### Lifetime conclusion

**Confirmed:**
- Animation +0x64 is initialized null by Animation C2 and later receives a raw borrowed pointer from TutorialStatus +0x48.
- Animation close/open preserve +0x64; Animation disposeTexture clears only the independent +0x68 shared_ptr map.
- The only two disposeTexture callsites are Game::updateStartAnimation and Game::updateStageAnimation, using Game offsets +0x45DC and +0x4514. TutorialStatus's map values are not passed to those calls by any direct internal caller.
- Animation destructor destroys its owned +0x68/+0x84 containers but does not release +0x64.
- TutorialStatus destructor destroys the AnimationMap before the shared +0x48 Texture, so its normal teardown order does not leave a live Animation pointing to an already-destroyed Texture.

**Open boundary:** this proves the native object lifetime/order on the inspected direct path. It does not prove that the absent PNG exists in the full app bundle, and it does not provide a runtime screenshot or memory-sanitizer capture. A repeated TutorialStatus::createTexture call on the same live object would reload the Texture at a stable member address, but the normal caller/recreation frequency remains a separate Game lifecycle question.

## Game/TutorialStatus owner lifetime and the selector-2 creation sequence — 2026-12-10

This closes the normal Game-owned TutorialStatus lifetime around the shared checkmark Texture and AnimationMap. The exact member offset and control order are present in both ARMv7 and ARMv6.

### TutorialStatus is constructed once as a Game subobject at +0x41E0

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Game::GameC2 invokes TutorialStatus C1 | 0x326DC | 0x337AC |
| TutorialStatus receiver calculation | Game +0x4100 +0xE0 | Game +0x4100 +0xE0 |
| TutorialStatus relative object address | Game +0x41E0 | Game +0x41E0 |
| Game::GameD2 alternate cleanup calls | 0x31FA0 / 0x31FBC | 0x33070 / 0x3308C |

The paired destructor PCs are SjLj cleanup landing paths for the same TutorialStatus subobject, not two sequential destructions. The normal Game object owns one embedded TutorialStatus at +0x41E0. GameSceneInit does not reconstruct or destroy this member.

### startTutorial sets selector 2, initializes process 2, then creates the TutorialStatus textures

`Game::startTutorial()` is ARMv7 0x39C20 / ARMv6 0x3AE28. Its order is:

1. Store Game +0xA7E4 = 2 (V7 0x39C38; V6 0x3AE40).
2. Store the initial stage index and tutorial entry byte; call GameStart(false) (V7 0x39C58; V6 0x3AE60).
3. Call GameSceneInit (V7 0x39C60; V6 0x3AE68).
4. GameSceneInit initializes Game state and sets process 2 (V7 setProcess call 0x38134; V6 0x392A0). It does not call TutorialStatus constructor/destructor or clear AnimationMap +0x90.
5. Return to startTutorial and call Game::createTexture (V7 0x39C68; V6 0x3AE70), then tail-branch to loadStageTexture (V7 0x39C74; V6 0x3AE7C).

This confirms that the known selector-2 entry constructs the Game-owned TutorialStatus earlier, sets the process to 2, and then populates its window/checkmark textures before the stage texture load. It is not a transition through process 0 / updateIntroduction.

### The separate updateIntroduction createTexture call is a process-0 path

Game::updateIntroduction is ARMv7 0x175E8 / ARMv6 0x181B4. It updates IntroductionText, tests isEnd, and only on completion calls Game::createTexture (V7 0x17614; V6 0x181E0), then sets process 2 (V7 0x1761C; V6 0x181E8).

Since the Tutorial startTutorial path has already been set to process 2 by GameSceneInit, updateIntroduction is not the second call in that normal selector-2 startup sequence. The updateIntroduction call remains a separate direct Game::createTexture callsite, but its process-0 Introduction path is distinct. The mode gate inside Game::createTexture still independently rejects every selector other than 2 (V7 compare/branch 0x1667C/0x16680; V6 0x171B8/0x171BC).

Other Game::createTexture callers have separate mode-entry gates (Epilogue selector3, Network selector5, Free Map selector1, Resume argument restricted to 0/1); they cannot initialize TutorialStatus textures. The complete caller inventory is in the preceding selector-2 callsite census.

### Game::createTexture does not reset the TutorialStatus AnimationMap

The selector-2 branch in Game::createTexture loads the two member Texture objects at TutorialStatus +0x00 and +0x48, then writes the three section-label Textures at +0xAC[0..2]. It contains no call to TutorialStatus::check, no clear/destructor/construction for AnimationMap +0x90, and no reset of the three wait counters at +0x184.

Consequently, a hypothetical later call on the same live Game object would reuse the same TutorialStatus object and the same Texture object addresses. The `Animation +0x64` borrowed pointers would still point at TutorialStatus +0x48; Texture::load would synchronously dispose/reload the GL name inside that same Texture object. On a successful reload the pointer address remains valid and subsequent draw binds its current GL name. On failure, the already documented Texture::load failure path applies. This pointer-stability result is an object-layout/control-flow inference; no runtime re-entry was captured.

### Lifetime conclusion

**Confirmed:**
- Game embeds one TutorialStatus at +0x41E0; its constructor is called in Game::GameC2 and its destructor is run by Game::GameD2 cleanup.
- GameSceneInit sets process2 in both slices and does not reset/reconstruct TutorialStatus or clear its AnimationMap.
- The normal selector-2 startTutorial sequence calls Game::createTexture after GameSceneInit has set process2.
- The updateIntroduction call to Game::createTexture belongs to a separate process-0 Introduction transition and is not the second call in the normal tutorial startup sequence.
- Game::createTexture's selector-2 block does not call AnimationMap clear or TutorialStatus::check.

**Open boundary:** the disassembly proves the selector-2 start sequence and object lifetime. It does not prove that no external caller or future transition can re-enter Game::createTexture later on the same object; that is not evidenced by the retained direct-call inventory. It also does not provide a runtime texture/AnimationMap state capture.

## Tutorial selector-2 start flow and first TutorialStatus check triggers — 2026-12-10

This resolves the normal Tutorial entry path and the three native check(slot) callsites in both ARM slices. It replaces the tentative process2→3→4 path for selector2: the ordinary Tutorial startup follows process2→1→8→9.

### startTutorial → fade-in process 2 → pre-event process 1

`Game::startTutorial()` (V7 0x39C20; V6 0x3AE28) sets selector Game +0xA7E4=2, calls GameStart(false), calls GameSceneInit, calls Game::createTexture, then tail-branches to loadStageTexture:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| selector2 store | 0x39C38 | 0x3AE40 |
| GameStart(false) | 0x39C58 | 0x3AE60 |
| GameSceneInit | 0x39C60 | 0x3AE68 |
| createTexture | 0x39C68 | 0x3AE70 |
| tail to loadStageTexture | 0x39C74 | 0x3AE7C |

GameSceneInit sets process2 (V7 setProcess call 0x38134; V6 0x392A0); it does not reconstruct the embedded TutorialStatus or clear its AnimationMap. The next eligible GameScene process2 pass enters Game::updateFadeIn:

- V7 updateFadeIn entry 0x17314; V6 entry 0x17ED0.
- It increments Game +0xA890 and checks the incremented value against 37. While it is <=37, it remains in process2. The transition branch is taken only once the incremented value is >37 (V7 compare/branch 0x17370–0x17378; V6 0x17F2C–0x17F34); then +0xA890 is reset to zero.
- For selector2, the branch plays BGM selector3, sets process1, then calls Script::RunStartScript: V7 setProcess at 0x173D8 and RunStartScript at 0x173E4; V6 setProcess at 0x17F94 and RunStartScript at 0x17FA0.
- The selector3 branch instead sets process9; it is not the Tutorial selector2 branch. Selector1's route prepares process4/MapView. Do not mix those other selector paths into Tutorial startup.

Thus the selector2 fade-in edge is process2→process1, with RunStartScript called after process1 is stored. The call is after the current GameScene's EventCtrl (normal order is EventCtrl, isRun, then process handler), so it reserves the deferred Script +0x118 event for a later EventCtrl pass rather than executing it inline.

### process 1 → process 8 start YAS → process 9 gameplay

Game::updatePreEvent entry is V7 0x1754C / V6 0x18114. It calls EventText::update (V7 0x17560; V6 0x18128), then returns while Game byte +0xBE0 is zero (V7 load/test 0x17564–0x1756C; V6 0x1812C–0x18134). Once the EventText completion byte is nonzero:

- Only selector1 takes the special stage-mask/BaseSelectInfo branch.
- Selector2 skips that selector1 branch and tail-branches to Game::toStartAnimation (V7 0x175E0; V6 0x181A8).

`Game::toStartAnimation()` then checks selector1 before calling RunStartScript. Because Tutorial selector2 is not 1, this call is skipped (V7 compare/branch 0x151B8/0x151BC; V6 0x15C90/0x15C94). It still opens the Game-owned start YAS at Game +0x45DC, calls loadTexture(null), sets visible, plays it, and sets process8:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| toStartAnimation entry | 0x151A4 | 0x15C7C |
| optional mode1 RunStartScript call | 0x151C4 | 0x15C9C |
| start YAS open | 0x151DC | 0x15CB4 |
| set process8 | 0x15210 | 0x15CE8 |

Process8 is the special GameScene path that bypasses EventCtrl/isRun and calls updateStartAnimation. When the start YAS reports isPlayEnd, updateStartAnimation disposes that Game-owned animation's internal texture map, sets process9, resets Game +0xA6A8 to -1 and plays BGM3:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| updateStartAnimation entry | 0x17038 | 0x17BD8 |
| isPlayEnd call | 0x17050 | 0x17BF0 |
| disposeTexture | 0x17060 | 0x17C00 |
| set process9 | 0x1706C | 0x17C0C |

Therefore the confirmed normal Tutorial selector2 process path after GameSceneInit is: **2 (fade-in) → 1 (EventText/pre-event) → 8 (start YAS) → 9 (GamePlay)**. Process3/4 is a different stage/map-view route and is not the normal Tutorial selector2 path.

### First TutorialStatus check(slot) callsites

TutorialStatus::check(int) itself is ARMv7 0xE6204 / ARMv6 0xE804C. It looks up the supplied integer in the AnimationMap at TutorialStatus +0x90. If an Animation already exists for that key, it does nothing. If absent, it writes zero to the matching wait counter at TutorialStatus +0x184 + 4*slot. It does not create/open/play the YAS at this stage.

The only three direct check calls in the retained ARMv7 and ARMv6 executable slices are:

| Slot | Caller/action | ARMv7 check call | ARMv6 check call | Mode/action condition established by surrounding code |
|---:|---|---:|---:|---|
| 0 | Game::troop(int), after SetArmyMove | 0x22F54 | 0x23D58 | `Game +0xA7E4 == 2`; troop eligibility/IsTroops and destination/source checks must pass. Game::singleTapEnd reaches it through right-arrow `troop(3)` or the selected destination-base route. |
| 1 | Game::longTap(), after sendHeadBase() | 0x2A730 | 0x2B634 | `Game +0xA7E4 == 2`; reached from longTap's valid head-base interaction path. The native code does not test a bool result from sendHeadBase before the selector2 check. |
| 2 | Game::updateItemEffect(), after shield effect completion | 0x311F8 | 0x32274 | Effect selector Game +0x47A4 == 5 takes the shield branch; when ItemEffect::update reports completion the handler sets process9, closes ItemEffect, then checks selector2 and calls check(2). |

Slot0 details: Game::troop first calls IsTroops, requires the selected base's soldier count/available field at BASE_DATA +0xA0 to be positive, and then calls SetArmyMove. Only after that transition does it compare selector2 and call check(0). Its two Game::singleTapEnd callers are the right-arrow send (`troop(3)`, V7 0x30040; V6 0x31008) and the resolved selected destination route (V7 0x30104; V6 0x310CC).

Slot1 details: Game::longTap is reached from updateGamePlay's long-press threshold (V7 call 0x30B88; V6 call 0x31BB8). The valid head-base path calls sendHeadBase, then compares selector2 and calls check(1). The mode1-only touch-gauge branch is separate and does not change this selector2 check.

Slot2 details: Game::updateItemEffect is process14's handler in the GameScene process switch. The shield path builds positions, calls ItemEffect::setShieldPositions, destroys the temporary vector and calls ItemEffect::playShield. After the completion flag is observed, it sets process9, closes the ItemEffect object, then checks selector2 and calls check(2). The check is therefore registered at the completed shield-effect edge; TutorialStatus::updateWait does not tick until the next eligible process9 GamePlay pass.

### Where and when the three counters advance

TutorialStatus::update() is called only from Game::updateGamePlay and only when Game +0xA7E4 == 2:
- V7 compare/skip/call: 0x30DA0 / 0x30DA4 / 0x30DB0.
- V6 compare/skip/call: 0x31DD0 / 0x31DD4 / 0x31DE0.

In both slices, this call occurs after the beginning-of-GamePlay longTap/singleTap handling and after updateCharacter/updateItemCursor/updateSeaRoute/BattleNotify/updateShield/updateHold, but before updateComputer and TurnEndFunc. Therefore a slot0 check called from singleTapEnd/troop or slot1 check called from longTap earlier in that same updateGamePlay invocation can be incremented once immediately in the same pass. Slot2 is set from process14 updateItemEffect and first advances when process9 resumes on a later updateGamePlay pass.

updateWait() loops slots 0,1,2. For each nonnegative counter it increments by one, then tests the incremented value against 30. Values <=30 remain pending; the 31st updateWait pass after a zero initialization clears the counter to -1, plays SE20 and creates/opens the keyed checkmark Animation. Hence the threshold is **31 TutorialStatus::updateWait invocations after the zero write**, with the nuance above that slot0/slot1 may receive their first increment in the action's own GamePlay pass. This is a count of eligible selector2 process9 update passes, not wall-clock seconds or all-render-frame callbacks.

### Evidence status

**Confirmed in ARMv7 and ARMv6:** the selector2 start sequence 2→1→8→9; the three direct TutorialStatus::check callsites and slot arguments 0/1/2; mode/action gates; duplicate-AnimationMap guard; counter reset; updateWait threshold >30; and that TutorialStatus::update is selector2-only within process9.

**Open:** exact user-facing meaning of each slot's message/animation beyond the numeric event keys; the precise touch hit-area names and player instruction wording; live observed timing on device. Do not label the three slots from their numeric index alone.

## TutorialStatus slot predicates and checkmark.yas geometry — 2026-12-10

This completes the three TutorialStatus tutorial triggers with their numeric gates, duplicate behavior, exact animation position and actual YAS frame/texture geometry. The companion png.zip contains the original window_tutorial_01.png/checkmark.png bitmaps; user-facing instruction names remain unassigned until the atlas pixels and localization mapping are wired into the viewer.

### Slot 0 — troop move committed by Game::troop

`Game::troop(int)` is ARMv7 0x22E80 / ARMv6 0x23C84. It calls `IsTroops(Game +0xA620, Game +0xA7E8, troopArg, 0)` first (V7 0x22EB0; V6 0x23CB8). If that predicate fails it plays SE12 and returns. It then reads the selected source BASE_DATA record's +0xA0 field and requires it to be positive; a nonpositive value also takes the SE12 return path. On the surviving branch it performs the normal send preparation, calls `SetArmyMove(Game +0xABB8, troopArg, true)` (V7 0x22F30; V6 0x23D34), clears Game +0xA698, and only then, when Game +0xA7E4 == 2, calls TutorialStatus::check(0) (V7 0x22F54; V6 0x23D58).

`Game::singleTapEnd` reaches troop from two distinct map-touch branches: the right-arrow hit test sends `troop(3)` (V7 0x30040; V6 0x31008), and the resolved selected destination-base route passes its BASE_DATA index (V7 0x30104; V6 0x310CC). The tutorial check is not attached merely to touching an arrow: the inner IsTroops/source-count/SetArmyMove path must also pass.

### Slot 1 — longTap head-base send path

`Game::longTap()` is ARMv7 0x2A610 / ARMv6 0x2B514, reached from `updateGamePlay()` when its long-press counter crosses the computed threshold (V7 call 0x30B88; V6 0x31BB8). Its base-selection path resolves the touched map position through getBaseIndex, verifies a matching occupied base/map coordinate and checks its owner/state against the active state's head-base data. On the send-head-base branch it calls `Game::sendHeadBase() const` (V7 0x2A710; V6 0x2B614), then compares Game +0xA7E4 with 2 and calls `TutorialStatus::check(1)` (V7 0x2A730; V6 0x2B634).

The machine code does not test a boolean return from sendHeadBase between that call and the selector2 check. Preserve that exact ordering; do not rewrite it as a condition that only fires when a presumed return value is true. The selector1 touch-gauge branch is a separate path and is not the selector2 tutorial slot1 check.

### Slot 2 — completed shield ItemEffect

`Game::updateItemEffect()` is ARMv7 0x30FB4 / ARMv6 0x32030, dispatched as GameScene process14. When its ItemEffect completion byte Game +0x47A8 becomes nonzero, the routine resets Game +0xA6A8 to -1, sets process9, closes ItemEffect, then examines the stored effect selector at Game +0x47A4. Selector4 follows the Hold path; selector5 follows the Shield path.

In the selector5 branch it calls `getShieldPositions`, passes the result to `ItemEffect::setShieldPositions`, destroys the temporary vector and calls `ItemEffect::playShield` (V7 0x311CC; V6 0x32248). It then compares Game +0xA7E4 with 2 and calls `TutorialStatus::check(2)` (V7 0x311F8; V6 0x32274). The check is therefore registered only after the shield effect reaches its completion branch and the Game process is changed back to 9. `TutorialStatus::updateWait` does not run later in that same process14 dispatch; slot2's first increment occurs on a subsequent eligible process9 updateGamePlay pass.

### Duplicate-key behavior and one-shot presentation

`TutorialStatus::check(int)` searches the AnimationMap at +0x90 using the slot integer as the key. If the key already exists, it leaves the corresponding +0x184 counter untouched. Only a missing key resets that slot's counter to zero. Once `updateWait` creates the keyed Animation, later calls to `check` for the same slot do not restart its wait or recreate its animation. The three keys remain numeric 0,1,2; no localized text label is inferred from them.

### Exact position passed to checkmark Animation::setPosition

When a slot counter increments past 30, `updateWait` resets it to -1, plays SE20 and constructs/opens the keyed checkmark Animation. Before `setPosition`, its integer arithmetic is:

- `slotTimes13 = slot * 13`;
- `xInteger = 2 * slotTimes13 + 71 = 71 + 26*slot`;
- `yInteger` is loaded from the literal `0x43AA8000`, which decodes as IEEE-754 float **341.0**.

The code converts xInteger to float, stores it as CGPoint.x, and passes y=341.0 as CGPoint.y. Therefore:

| AnimationMap key / TutorialStatus slot | X | Y |
|---:|---:|---:|
| 0 | 71.0 | 341.0 |
| 1 | 97.0 | 341.0 |
| 2 | 123.0 | 341.0 |

ARMv7 arithmetic/setPosition setup is 0xE6330–0xE6360; ARMv6 counterpart is 0xE8170–0xE81A4. These are native YAS local-animation coordinates; no screen-origin/display-scale conversion is inferred here.

### Parsed checkmark.yas frame and source-rectangle geometry

The bundled `checkmark.yas` (928 bytes, SHA-256 c0760e64a719d686b2404d57afc077484d57463a9224c7a0c37124b94c7c846d) has 15 frames, all with duration tick1 and six references. Its name slot1 is `checkmark.png`; all eleven texture records reference slot1. The original checkmark.png is present in the companion png.zip (ZIP-LZMA entry, 3,407 bytes); the code repo has not yet embedded it for this TutorialStatus path, so this section still records geometry without claiming the live visual meaning.

The 11 texture records reduce to these source/draw rectangles (all sizes 8×8; source widths/heights are positive):

| Record(s) | Local draw rect (x,y) | Source rect in checkmark.png (x,y) | Modulation byte |
|---|---:|---:|---:|
| 0 | (0,0), 0×0 | (0,0), 0×0 | 248 |
| 1 / 2 | (0,0) | (8,8) | 184 / 248 |
| 3 / 4 | (0,8) | (8,16) | 184 / 248 |
| 5 / 7 | (8,8) | (16,16) | 184 / 248 |
| 6 / 8 | (8,0) | (16,8) | 184 / 248 |
| 9 / 10 | (16,0) | (24,8) | 184 / 248 |

Each frame's ordered six texture references are:

| Frame | Duration tick | Ordered texture refs |
|---:|---:|---|
| 0 | 1 | 0,0,0,0,0,0 |
| 1 | 1 | 1,0,0,0,0,0 |
| 2 | 1 | 2,3,0,0,0,0 |
| 3 | 1 | 2,4,5,6,0,0 |
| 4 | 1 | 2,4,7,8,9,0 |
| 5–14 | 1 | 2,4,7,8,10,0 |

Thus the YAS metadata specifies a 15-step one-tick-per-frame animation assembled from a small set of repeated 8×8 source patches, placed in local 8×8 cells at X positions 0/8/16 and Y positions 0/8. The bitmap pixels can now be recovered from the companion png.zip; confirming the visible semantic meaning still requires decoding/inspecting that image and validating the native placement at runtime.

### Timing nuance — when the first counter increment occurs

`TutorialStatus::update()` calls updateWait before updating the map's Animation objects. In `Game::updateGamePlay`, the TutorialStatus update call is after the longTap/singleTap input handling and later character/item-cursor/sea-route/BattleNotify/shield/hold updates, but before updateComputer/TurnEndFunc. Therefore slot0 (troop via singleTapEnd) and slot1 (longTap) can be reset and then incremented from 0 to 1 in the same GamePlay pass. Slot2 is set from process14 updateItemEffect after the effect has completed; process14 returns after registering it, so slot2 first increments in a subsequent process9 GamePlay pass.

The counter threshold remains strictly `incremented_value > 30`: after the initial zero write, it takes 31 updateWait invocations to create the checkmark Animation. For slot0/slot1, if the action's own GamePlay pass reaches updateWait, that pass counts as the first invocation. For slot2, counting starts on the first later GamePlay pass. These are process9 selector2 update calls, not milliseconds.

## TutorialStatus check is visual-only; checkmark animations persist after playback — 2026-12-10

This closes the pending question whether the three check(slot) calls gate tutorial/gameplay progression or only schedule a visual acknowledgement. The direct member access, callsites, animation update and draw paths agree in ARMv7 and ARMv6.

### check() has no result and only touches the AnimationMap/counter pair

`TutorialStatus::check(int)` has a void native signature and no return-value branch. Its complete behavior is:

- Find the integer key in AnimationMap at TutorialStatus +0x90.
- If the key exists, return immediately without changing the corresponding counter.
- If absent, write zero to `TutorialStatus +0x184 + 4*slot`.

ARMv7 body: 0xE6204–0xE6248. ARMv6 body: 0xE804C–0xE8090. The function does not write Game state, a process selector, a Script event slot, EventData, or a progression/save field.

The only direct callers in the complete retained code section remain the three already recorded actions: Game::troop → check(0), Game::longTap → check(1), and Game::updateItemEffect shield completion → check(2). All three callers continue through their own action/update control flow; none branches on a check() result because there is no return value.

### updateWait only turns a counter into a sound and an AnimationMap entry

`TutorialStatus::updateWait()` reads/writes only the three-element counter array +0x184 and the AnimationMap +0x90, then plays SE20 and configures a YAS Animation. After a counter increments above 30 it:

1. sets that counter to -1;
2. calls Manager::playSe(20);
3. obtains/inserts the keyed AnimationMap value;
4. opens `checkmark.yas`;
5. supplies the shared Texture +0x48, marks the Animation visible, sets its position, and calls `play(0)`.

ARMv7 body: 0xE624C–0xE6398. ARMv6 body: 0xE8094–0xE81DC. There is no branch to Game::setProcess, GameStart, EventCheck, ReserveScript, IntroductionText, save data, or any of the gameplay action handlers. The only external side effect apart from the Animation object setup is sound effect index 20.

### TutorialStatus::update is an Animation updater, not a completion gate

`TutorialStatus::update()` first calls updateWait, then iterates every value in AnimationMap +0x90 and calls `yas::Animation::update()` once for each entry:
- ARMv7: update entry 0xE63A4; updateWait call 0xE63B4; map begin 0xE63C0; per-entry Animation::update call 0xE63D8; return 0xE6410.
- ARMv6: update entry 0xE81E8; updateWait call 0xE81F8; map begin 0xE8204; per-entry Animation::update call 0xE821C; return 0xE8254.

The loop contains no `Animation::isPlayEnd()` call, no lookup result test, no map erase/clear, and no Game/Script callback. It simply advances the internal animation state.

### play(0) reaches a terminal frame but keeps the animation visible

`yas::Animation::play(int)` initializes the selected playback mode and starts the animation:
- ARMv7 0x78538–0x78564;
- ARMv6 0x79D9C–0x79DC8.

For the TutorialStatus `play(0)` call, the routine stores mode +0x10=0, active flag +0x0C=1, frame index +0x48=0, frame tick counter +0x4C=0, and playback state +0x08=4. The earlier `setVisible(true)` has stored +0x14=1 (V7 0x785A8; V6 0x79E0C).

`yas::Animation::update()` advances the current frame and its tick counter. At the end of playback mode 0 it stores the final frame index (frame_count - 1) and changes only the playback state +0x08 to 5:
- ARMv7 terminal branch: subtract/store at 0x78788–0x7878C; state 5 at 0x78790–0x78794.
- ARMv6 terminal branch: subtract/store at 0x79FE0–0x79FE4; state 5 at 0x79FE8–0x79FEC.

The terminal branch does not clear active flag +0x0C, visible flag +0x14, the current frame index +0x48, or the AnimationMap entry. `isPlayEnd()` merely reports whether +0x08 equals 5 (V7 0x785B4–0x785C4; V6 0x79E18–0x79E28); TutorialStatus::update never calls it.

`yas::Animation::draw()` has an early return only when active flag +0x0C is zero or visible flag +0x14 is zero. It does not test playback state +0x08 before drawing the current frame:
- ARMv7 entry/flag tests: 0x7932C–0x79358; draw later reads the current frame index and texture records.
- ARMv6 entry/flag tests: 0x7AB80–0x7ABAC; then the same current-frame/texture path.

Therefore, when the 15-frame `checkmark.yas` animation reaches state 5, its last frame remains the selected frame and continues to be drawn on subsequent TutorialStatus::draw calls. It is not automatically removed or hidden when playback ends.

### AnimationMap lifetime and direct-use census

Within TutorialStatus, the AnimationMap +0x90 is:

- searched by check() via `find`;
- populated by updateWait via keyed `operator[]` after the threshold;
- iterated by update() to advance every Animation;
- iterated by draw() to draw every Animation;
- destroyed only as part of TutorialStatus destruction.

The class methods contain no `erase`, `clear`, conditional `isPlayEnd` removal, or gameplay-completion callback for this map. The full direct TutorialStatus call census remains: three `check` callers, one `update` caller under selector2, one `draw` caller under selector2, and lifecycle constructor/destructor calls. The counter array's only class-relative reads/writes are in check() and updateWait().

**Confirmed conclusion:** TutorialStatus check(slot) is a delayed, one-shot visual acknowledgement with SE20. It does not gate gameplay progression or delay a process transition. After a 15-frame playback the final checkmark frame remains visible in AnimationMap until TutorialStatus is destroyed; a duplicate check(slot) sees the existing key and does not reset/replay it.

**Scope:** this is the native class/control-flow behavior in the retained ARMv6/ARMv7 executable. It establishes persistent final-frame behavior in the draw path, but no live screenshot or original PNG pixels are available to identify the icon's semantic artwork.

## TutorialStatus AnimationMap lifetime across Game process and scene transitions — 2026-12-10

This closes the distinction between an internal Game process/stage reset and an actual Manager scene replacement. It explains when the three persistent tutorial checkmark entries survive and when they are destroyed. ARMv6 and ARMv7 agree.

### Internal Result/Introduction/stage reloads retain the same Game and TutorialStatus

Game::updateResult runs on the existing Game object. For selector 1 it requests Manager scene 2; for selector 0 at the final Story stage index 9 it sets process21/Congraturation; for other selector/stage combinations it follows the in-object stage-advance path:

- ARMv7 updateResult entry 0x386A4; selector read/compare 0x386D8–0x386E4; selector1 Manager::setNextScene(2) at 0x3872C; generic stage increment +0xA7E0 at 0x38744–0x38748; GameStart(false) at 0x38758; GameSceneInit at 0x387A0; loadStageTexture at 0x387A8; process0 at 0x387B4; IntroductionText::show at 0x387C0.
- ARMv6 updateResult entry 0x39854; selector compare at 0x39888–0x39894; selector1 Manager::setNextScene(2) at 0x398DC; generic stage increment at 0x398F0–0x398FC; GameStart(false) at 0x39908; GameSceneInit at 0x39950; loadStageTexture at 0x39958; process0 at 0x39964; IntroductionText::show at 0x39970.

The selector2 Tutorial branch does not take the selector1 Manager scene-exit branch. It increments the stage index and calls GameStart(false)/GameSceneInit on the same Game instance; it does not call Manager::setNextScene or Game's constructor/destructor. `GameSceneInit` does not reconstruct TutorialStatus or clear AnimationMap +0x90. Therefore any checkmark AnimationMap keys already created remain present across this internal Result→Introduction→next-stage sequence.

When the next Introduction completes, `updateIntroduction` may call Game::createTexture again. For selector2 that reloads the same member Texture objects at TutorialStatus +0x00/+0x48 and writes the three section Textures, but Game::createTexture does not clear AnimationMap +0x90 or reset its keys/counters. The TutorialStatus object's address remains Game +0x41E0, and a borrowed Animation +0x64 continues pointing at the same member Texture +0x48 address while its GL name is reloaded.

### GameOver exit versus Retry are different lifetime paths

`Game::updateGameOver()` (ARMv7 0x3822C; ARMv6 0x393BC) calls GameOver::update, waits for Game byte +0x37B4 to become nonzero, disposes the GameOver view, then branches on Game +0x37B8:

| GameOver result | ARMv7 | ARMv6 | Native action |
|---:|---:|---:|---|
| 0 | Manager::setNextScene(1) call 0x38288 | Manager::setNextScene(1) call 0x39418 | Requests a Manager scene replacement (Title scene id 1) |
| 1 | retryGameStart tail branch 0x382B0 | retryGameStart tail branch 0x39440 | Restarts the current Game object in place |
| 2 | retryGameStart tail branch 0x382B0 | retryGameStart tail branch 0x39440 | Restarts the current Game object in place after restoring the selected scalar at Game +0xA84C |

`retryGameStart()` calls GameStart(false) and GameSceneInit on the same `this` pointer; it does not call Manager::setNextScene, Game constructor/destructor or TutorialStatus constructor/destructor. GameSceneInit does not clear TutorialStatus AnimationMap +0x90. Thus a GameOver Retry does **not** reset the already-created tutorial checkmarks. It preserves those map entries on the same TutorialStatus object.

### A real Manager scene change removes the old Game object from the scene map

`Manager::setNextScene(int)` and the scene-transition dispatcher are paired in both slices:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Manager::setNextScene entry | 0xDFFC0 | 0xE1DC0 |
| Manager::startChangeScene entry | 0xE0218 | 0xE2018 |
| Manager::update entry / invokes startChangeScene | 0xE03A8 / 0xE03CC | 0xE21A8 / 0xE21CC |

setNextScene ignores a new request while Manager +0x11C already contains a pending scene ID; otherwise it stores old current scene ID in +0x3C and requested ID in +0x11C. The next Manager::update calls startChangeScene for the pending ID and resets +0x11C to -1.

startChangeScene looks up the old current scene ID in the scene map at Manager +0x0C. If the entry exists and its shared_ptr is non-null, it calls shared_ptr::reset() and erases that old key from the map:
- ARMv7: find at 0xE0290; shared_ptr::reset at 0xE02D0; erase_key at 0xE02DC.
- ARMv6: find at 0xE2090; shared_ptr::reset at 0xE20D0; erase_key at 0xE20DC.

It then stores the old current scene ID in Manager +0x120, stores the requested new ID in Manager +0x04, obtains the new scene-map entry, calls sceneFactory(newID), and assigns the returned shared_ptr to the new entry (V7 factory call 0xE0318 / assignment 0xE032C; V6 factory call 0xE2118 / assignment 0xE212C). Manager::update later obtains the current entry and invokes its virtual update; no retained second Game object is selected by the normal scene-change path. This proves removal of Manager's previous scene-map ownership. Destruction follows when that shared_ptr is the last owner; no evidence of a separate long-lived Game owner appears in this path.

### Re-entering Tutorial scene id 4 constructs a new Game and a new TutorialStatus

`Manager::sceneFactory(int)` uses a switch on the requested scene ID. The case for ID 4 allocates exactly 0xAC44 bytes and invokes `Scene::Game::GameC1()`:

- ARMv7 sceneFactory entry 0xDF1A8; compare `sceneID <= 4` at 0xDF200; case4 branch at 0xDF218; allocation size 0xAC44 at 0xDF2EC; `operator new` call 0xDF2F8; Game constructor call 0xDF308.
- ARMv6 sceneFactory entry 0xE0F74; compare at 0xE0FCC; case4 branch 0xE0FE8; allocation size 0xAC44 at 0xE10B8; `operator new` call 0xE10C4; Game constructor call 0xE10D4.

`Manager::startTutorial()` requests scene ID 4 and records selector2:
- ARMv7 selector2/scene4 setup 0xE0038–0xE004C.
- ARMv6 selector2/scene4 setup 0xE1E38–0xE1E4C.

Because a real Manager scene change removes the old scene-map entry before `sceneFactory(4)` creates and assigns the new Game shared_ptr, a later Tutorial re-entry creates a new Game instance. The Game constructor then invokes TutorialStatus construction at Game +0x41E0 (V7 0x326DC; V6 0x337AC), initializing a new empty AnimationMap and zero counters. The prior Game's TutorialStatus destructor is part of Game destruction (V7 cleanup calls 0x31FA0/0x31FBC; V6 0x33070/0x3308C), and it destroys AnimationMap before Texture +0x48 as documented above.

### Lifecycle matrix

| Transition | Same Game object? | TutorialStatus AnimationMap |
|---|---|---|
| Process 9 gameplay ↔ process14 shield ↔ process18 Result | Yes | Retained; slots/animations persist |
| Selector2 Result → next stage GameStart(false)/GameSceneInit/process0 Introduction | Yes | Retained; Game::createTexture does not clear +0x90 |
| GameOver result1/2 → retryGameStart | Yes | Retained; retry is in-place |
| GameOver result0 → Manager scene1 | No after scene replacement | Old TutorialStatus destroyed with old Game |
| Later Manager::startTutorial → scene4 factory | New Game | New TutorialStatus; map/counters initialized fresh |
| Any other Manager::setNextScene replacement of Game scene4 | No after scene replacement | Old map destroyed with old Game; new scene gets its own object |

**Confirmed:** checkmark entries are persistent for the lifetime of a particular Game/TutorialStatus object. They survive process changes, selector2 stage-result/re-introduction cycles and in-place Retry. They reset only when the owning Game/TutorialStatus object is destroyed and a new Game is constructed (or if an explicit clear were introduced, for which no TutorialStatus map-clear callsite was found in the complete code census).

**Scope boundary:** Manager::startChangeScene explicitly resets and erases its scene-map shared_ptr entry. The observed normal path uses that map as the active scene owner; a hypothetical external extra shared_ptr owner or injected code is outside the retained binary's demonstrated call graph. No runtime heap-address capture is claimed.

## Complete Game-to-Manager::setNextScene caller census — 2026-12-10

The supplied original universal Mach-O was re-read from the Library archive (ZIP SHA-256 recorded in SOURCE_MATERIALS.md). A fresh symbolized disassembly of both thin slices was used to enumerate every direct branch/call to the native symbol `Manager::setNextScene(int)`. The census contains **18 references in ARMv7 and 18 in ARMv6**. Only four references originate inside `Scene::Game`; the paired addresses and gates are:

| Game caller / behavior | ARMv7 callsite | ARMv6 callsite | Confirmed gate / result |
|---|---:|---:|---|
| `Game::toEndEpilogueMode` | 0x17978 | 0x18570 | Called only by `Script::ToneFunc` after selector `Game +0xA7E4 == 3` (V7 0x709B8–0x709C4; V6 0x721D4–0x721E8). Requests scene 1. This is Epilogue, not Tutorial selector 2. |
| `Game::updateFadeOut` | 0x34E24 | 0x35F14 | After `endEventScene`, requires `Game +0xA850 == Game +0xA7E8`; then selector is read from `Game +0xA7E4`. Selector 0/1 goes to `toResultScene`; selector 2 updates SaveData::Mode bytes and requests scene 1; selector >2 returns without this scene request. If the two compared fields differ, it goes to `toGameOverScene`. |
| `Game::updateGameOver` | 0x38288 | 0x39418 | Only GameOver result `Game +0x37B8 == 0` requests scene 1. Results 1 and 2 call `retryGameStart` in place; they do not replace Game/TutorialStatus. |
| `Game::updateResult` | 0x3872C | 0x398DC | Only selector 1 requests scene 2. Selector 2 follows the in-object stage-advance path; selector 0 final-stage handling enters Congraturation or advances in place. |

The other 14 references per slice are outside `Scene::Game` (Boot, Result, Title, Free, Menu, NetworkMenu, Congraturation, and Manager's start* wrappers). Therefore the earlier TutorialStatus lifetime checkpoint was incomplete: **Tutorial selector 2 has a second confirmed Game exit in `Game::updateFadeOut`, in addition to GameOver result 0.** Both lead to Manager scene 1 and therefore enter the Manager scene-replacement lifecycle already traced above. Retry and selector2 stage advancement remain same-object paths.

**Confirmed:** the direct Game callsite census is complete for both retained slices; the four callsites above agree in control-flow role across ARMv6/ARMv7. The selector-2 fade-out exit is gated by equality of the two Game fields at +0xA850 and +0xA7E8; their source-level semantic names are not assigned here.

**Open:** Menu/return scene transitions must still be traced by their requested scene IDs and entry paths to determine whether any can route back to Tutorial without a fresh scene-4 Game construction. The callsite census alone does not establish those indirect user flows.


## Native Cannon mode-0 YAS clips and process-9 completion gate — 2026-12-31

The first Game-owned CannonAnimation instance (Game +0x48D4) is started by the turn-end bombard producer in mode 0. Its exact three-child resource mapping was resolved from the ARMv7 PC-relative yas::Animation::open() callsites and the executable's __TEXT,__cstring bytes:

| Child | ARM owner offset | Resource | Frames | Native role |
|---|---:|---|---:|---|
| Target | +0x04 | c_tar_001.yas | 15 | Target marker / warning |
| Shot | +0xCC (+204) | c_sho_001.yas | 7 | Cannon shot |
| Hit | +0x194 (+404) | c_hit_001.yas | 19 | Final hit |

All three supplied clips have duration 1 on every frame. Mode 0 therefore consumes 41 calls to CannonAnimation::update(): 15 target updates, 7 shot updates and 19 final-hit updates. The transition from target to shot and shot to hit is performed by the native parent animation update; the next child begins advancing on the following BombardFunc call. Only completion of the final hit child sets CannonAnimation +0x28C to one. The owner-side Game +0xA804 presentation gate is distinct from this embedded completion byte.

The same binary also contains c_hit_002.yas: CannonAnimation::playHitAnimation() selects it for mode 1, while mode 0 selects c_hit_001.yas. The latter is also the clip opened by the separate BombAnimation hit child. Do not substitute c_hit_002.yas into mode 0.

core/game/native_cannon_animation.hpp models the mode-0 target→shot→hit chain by one native update tick per caller update. The SDL host loads the three mode-0 clips beside freemap.dat, advances the sequence from process-9 BombardFunc, and invokes the native sampled casualty pass only after the final hit clip reaches its end. If a clip is missing or malformed, the 450 ms test-build marker fallback remains; the pending target and casualty transaction are not silently discarded.

### Renderer boundary

All three YAS files reference `cannon_001.png`. The original 256×128 Apple CgBI atlas was recovered from `HillsAndRiversRemainFiles/Payload/国破れて山河.app/png.zip`, copied byte-for-byte into `resources/sdl3/yas_atlases/`, decoded to premultiplied RGBA at build time, and uploaded as an SDL texture. The SDL host now submits each mode-0 child frame through `SDL_RenderGeometry`, using the native ordered frame references, source crop, signed UV flips, modulation byte, destination rectangles and the confirmed target/source position lists. Geometry outlines remain only as a failure fallback. The C++ sequence tests cover child order, resource-independent timing, and the original 15+7+19 = 41 update ticks.

**Confirmed:** exact mode-0 resource names and ARMv7 open() callsite strings, 15/7/19 frame counts, one-tick frame duration, target→shot→hit order, final-hit completion gate, and process-9 damage-resolution handoff.

**Open:** target-device visual validation of Cannon placement/cadence and the precise caller transform/range-check behavior. The original atlas load and YAS textured draw path are implemented; they are not yet claimed as pixel-perfect native parity.

## Teleporter YAS playback connected to process 14 — 2026-12-31

The native getAnimationFileName(int) mapping for the three Teleporter children is now consumed by the Free Map SDL host:

| ItemEffect child key | Resource | Native play mode | Frames in supplied asset | Native phase |
|---:|---|---:|---:|---|
| 6 | e_sodo_001.yas | 1 | 29 | inbound |
| 12 | e_jiwa_001.yas | 2 | 22 | movement |
| 13 | e_jien_001.yas | 1 | 15 | outbound |

All 66 frame records in these three supplied files have duration 1. This is one yas::Animation::update() call per frame, not one millisecond or one rendered SDL frame. The cursor in core/resources/yas_animation_resource.hpp models native playback values 0 (hold last frame and terminal state), 1 (hide and terminal state), and 2 (loop without terminal state); it also preserves the native distinction between stop() and isPlayEnd().

### ItemEffect phase and movement owner

ARMv7 ItemEffect::playTeleportIn/Move/Out entries are 0x9B50C, 0x9B4A0, and 0x9B434; their paired ARMv6 implementations were checked. They select (key,mode) pairs (6,1), (12,2), (13,1) and set the matching phase at ItemEffect +0x6C. Each child is initially positioned at boost::array<Vector2,2>[0].

setTeleportPosition stores the two raw BASE_DATA +0x84/+0x88 Vector2 values at ItemEffect +0x74 and calculates velocity (destination-source)/10.0f into +0x84/+0x88. updateTeleportMove at ARMv7 0x9B818 performs this order on every process-14 update: add velocity to point 0; set the looping key-12 animation position to point 1; update that animation; compare the remaining Euclidean distance to 1.2. When distance is no longer greater than 1.2, it stops key 12, starts key 13 in mode 1, and closes key 12. The outbound update sets ItemEffect +0x70 only when key 13 reaches isPlayEnd(); the process-14 owner then invokes teleportArmyArrival().

core/game/native_teleporter_animation.hpp models these phase boundaries and per-process-update movement order. For the supplied nonzero-distance examples, the nominal movement vector is consumed over ten updates; the native 1.2 threshold remains authoritative, so shorter/nearby routes can transition earlier. The Free Map host now loads the three sibling YAS files next to freemap.dat, drives this sequence from its process-14 handler, and resolves the temporary army only after outbound completion. If the YAS files cannot be loaded or positions are invalid, the existing 600 ms marker path remains as a fail-safe rather than blocking the game.

### Renderer boundary

The original `effect_001.png` and `effect_003.png` atlases were recovered from the companion files repository, copied byte-for-byte into the SDL resource directory and embedded as premultiplied RGBA at build time. The SDL host selects inbound/move/outbound YAS clips by native phase, uses the animation owner's per-phase `animationPosition`, and submits source crops, signed flips and modulation through `SDL_RenderGeometry`. Geometry/path markers remain as the renderer failure fallback. The phase clock and process-14 arrival gate are unchanged.

**Confirmed:** file mapping, all three frame counts/durations, play-mode semantics, source/destination vector order, /10.0f movement, 1.2 arrival threshold, inbound→move→outbound lifecycle, and process-14 arrival gate are represented in code and have focused native tests.

**Open:** target-device visual validation of Teleporter placement, camera transform and frame cadence. The original atlas load and YAS textured draw path are implemented; they are not yet claimed as pixel-perfect native parity.

## BombAnimation c_hit_001 YAS child connected to updateBombItem — 2026-12-31

The separate turn-end BombAnimation is not CannonAnimation mode 0. ARMv7 confirms one embedded YAS child at BombAnimation +0x04. `BombAnimation::playHitAnimation()` opens `c_hit_001.yas`, applies the owner +0xD8 range-check callback when present, assigns owner +0xCC target positions, makes the child visible and calls `play(1)`. `BombAnimation::play()` resets its own completion byte +0xE8 and dispatches that child. `updateHitAnimation()` advances the child, then sets +0xE8 only after `isPlayEnd()`; `BombAnimation::update()` skips updates once +0xE8 is set. The Game owner gates update/draw with Game +0xA806.

The supplied `c_hit_001.yas` contains 19 frames, all with duration 1. `core/game/native_bomb_animation.hpp` models the one-shot child as exactly 19 native update ticks. The Free Map SDL host loads this clip beside `freemap.dat`, starts its own BombAnimation sequence from the logical-turn `playBombAnimation()` callback, and advances it from `updateBombItem()`. `GameEngineRuntime::runNativeUpdateBombItem()` therefore resolves Bomb troop losses only after the native clip reaches its final frame. If the clip is missing or malformed, the prior bounded 450 ms marker fallback remains; the casualty transaction is still gated by the host completion result.

The resource's texture name is `cannon_001.png`. The original CgBI atlas is now embedded in the SDL viewer; Bomb's 19 one-tick YAS frames use the same texture-record geometry/UV/modulation path as Cannon mode 0. The turn-end owner and casualty completion gate remain independently timed.

**Confirmed:** single child +0x04, `c_hit_001.yas`, 19 one-tick frames, mode1 one-shot hide, owner completion byte +0xE8 and Game +0xA806 update/draw gate, process-9 `updateBombItem()` completion handoff.

**Open:** target-device visual validation of the Bomb origin, caller coordinate transform, and optional +0xD8 range-check predicate boundary. The original atlas upload and YAS frame-record draw path are implemented.


## Lava Cannon mode-1 YAS children and SDL textured frames — 2026-12-31

The companion repository's `yas.zip` contains `c_sho_001.yas` and `c_hit_002.yas`. Their ZIP-LZMA entries were decompressed and parsed independently:

| Clip | Frames | Texture records | Name slot 1 | Per-frame references |
|---|---:|---:|---|---:|
| `c_sho_001.yas` | 7 | 11 | `cannon_001.png` | 7 |
| `c_hit_002.yas` | 29 | 180 | `cannon_001.png` | 83 |

Every texture record in both clips references `cannon_001.png`. The same original CgBI atlas already embedded by the SDL build therefore covers Lava Cannon mode 1; no substitute image or additional atlas is required.

The SDL renderer now selects `c_sho_001` during the native shot phase and `c_hit_002` during hit, using the sequence snapshot's explicit shot/hit positions and current frame index. Both clips submit their original record crops, UV flips and modulation via the shared textured YAS draw path. If an atlas upload or crop validation fails, the existing shot-to-hit vector markers remain visible.

**Open:** validate shot/hit positioning and frame cadence in the Windows viewer against the actual Free Map resources. The native coordinate-space/caller transform still must not be generalized beyond the confirmed selector-16 caller.


## Script base-cursor atlas rendering — selector18..23

Original ARMv7 Script::drawBaseCursorEffect entry 0x719A0 reads:
- Script +0x110 and draws only for operation state18;
- Script +0x75C and draws only when it is 1 (the mode0 generic cursor path);
- Script +0x764 and draws only when its blink flag is 0;
- Script +0x768 as subtype1..6.

The source cell is selected exactly as column=(subtype & 3), row=(subtype >> 2).
Texture::uv receives x=column*128, y=row*128, width=128, height=128; the
same dimensions are passed to Texture::draw at each point in the vector
Script+0x76C. Therefore selectors18..23 map to:
18 (subtype1) → (128,0); 19 (2) → (256,0); 20 (3) → (384,0);
21 (4) → (0,128); 22 (5) → (128,128); 23 (6) → (256,128).
Cell0 and cell7 are not selected by this six-selector route.

Script::effectScript mode0 resolves the supplied matrix pair and stores the
matching BASE_DATA +0x84/+0x88 cell origin in the vector. The draw uses that
raw point as the top-left; it does not add the +32 base-center offset used
by separate base selection/army path helpers. Texture::filter(9728) is
GL_NEAREST, so the SDL texture is configured for nearest-neighbor sampling.

Script::updateBaseCursorEffect ARMv7 entry 0x73348 toggles Script+0x764
whenever Game+0xA690 modulo10 is zero, increments Script+0x760 once per
EventCtrl update and releases state18 after the counter exceeds60. The SDL
host now draws the recovered atlas cell at the native 128x128 world-space
rectangle and preserves the ten-update blink interval locally; exact absolute
blink phase awaits a Game+0xA690 frame-counter projection.
