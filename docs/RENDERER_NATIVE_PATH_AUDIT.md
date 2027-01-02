# Native texture and 2D draw path — disassembly audit

Date: 2026-12-10  
Scope: the original universal Mach-O's PVR loader, ipl::Texture PVR/UIImage upload wrappers, texture sampler helper and textured-quad draw method. This is a bounded native-code audit, not a complete renderer reconstruction.

## 1. Exact input artifacts and reproducibility

The materialized source ZIP was inspected directly:

- ZIP: Hills and Rivers Remain.zip
- ZIP SHA-256: a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62
- ZIP members excluding directory records: 337
- Uncompressed bytes: 8,741,356
- Relevant inventory: 171 PNG, 87 YAS, 61 STRINGS, 5 DAT, 5 PLIST, 1 NIB, 1 CRC, 6 extensionless files
- PVR/PVRTC file members: zero

The executable extracted from Payload/国破れて山河.app/国破れて山河 is 4,047,536 bytes, SHA-256 fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de. The universal Mach-O header reports two slices: ARMv6 (file offset 4096, size 2,024,144) and ARMv7 (file offset 2,031,616, size 2,015,920).

The disassembly pass used LLVM's Mach-O disassembler separately for both slices:

    llvm-objdump --macho --arch=armv7 --disassemble --symbolize-operands GAME_MACHO
    llvm-objdump --macho --arch=armv6 --disassemble --symbolize-operands GAME_MACHO

The function addresses below are virtual addresses as shown in the corresponding slice's disassembly, not file offsets. The ARMv6 and ARMv7 instruction paths were compared at each listed method.

## 2. Methods actually disassembled

| Native method | ARMv7 | ARMv6 | What was read |
|---|---:|---:|---|
| PVRLoader::LoadFromMemory(void const*) | 0xDBCD0 | 0xDDA68 | Header checks, accepted format codes, dimensions, alpha flag, payload length, mip-size loop and success/failure returns |
| PVRLoader::Submit() | 0xDBE34 | 0xDDBD4 | Per-level glCompressedTexImage2D arguments and mip dimension progression |
| Texture::loadPvr(NSString*) | 0x58CEC | 0x5A278 | Texture disposal/create/bind, file-load/submit calls, wrap parameters and stored dimensions |
| Texture::getCoord() const | 0x58858 | 0x59DCC | Default coordinate copy and alternate coordinate-array path |
| Texture::filter(int) const | 0x58964 | 0x59ED8 | The two sampler filter writes |
| Texture::draw(float,float,float,float) const | 0x589A0 | 0x59F1C | Draw gate, UV generation/flip swaps, vertex and UV pointers, indexed quad submission |
| createTextureFromImage(UIImage*,int,unsigned long&,unsigned long&) | 0x0B528 | 0x0BE38 | CoreGraphics bitmap creation/draw, RGBA byte buffer, uncompressed GL upload and wrap parameters |

These are instruction-level findings from the executable, not conclusions inferred from symbol names alone.

## 3. PVR v2 loader: exact fields and accepted formats

PVRLoader::LoadFromMemory is the legacy PVR v2 path. It reads the 32-bit word at file offset +0x2C and checks its four bytes for PVR! (little-endian word 0x21525650). It then reads only the first byte at +0x10 as the pixel-format selector.

| File offset | Read performed by the native routine | Confirmed use |
|---:|---|---|
| +0x04 | little-endian u32 | Height |
| +0x08 | little-endian u32 | Width |
| +0x0C | Not read in this path | Header mip-count field is ignored |
| +0x10 | One byte | Only 24 and 25 are accepted |
| +0x14 | little-endian u32 | Declared compressed payload byte count |
| +0x28 | little-endian u32 | Stored by the wrapper as a boolean nonzero alpha-mask flag |
| +0x2C | little-endian u32 | PVR! magic |
| +0x34 | Fixed pointer increment of 52 bytes | First compressed payload byte |

Accepted format mapping:

- Byte 24 → GL internal format 0x8C03, GL_COMPRESSED_RGBA_PVRTC_2BPPV1_IMG.
- Byte 25 → GL internal format 0x8C02, GL_COMPRESSED_RGBA_PVRTC_4BPPV1_IMG.
- Every other format byte follows the native failure branch.

This proves the accepted subset of this PVRLoader path. It does not prove that no other resource loader or format exists elsewhere in the game.

## 4. Native mip-size arithmetic

Each compressed PVRTC block contributes 8 bytes. The native code enforces a minimum of two blocks in both dimensions.

For format 24 (2bpp):

    blocksX = max(width >> 3, 2)
    blocksY = max(height >> 2, 2)
    levelBytes = blocksX * blocksY * 8

For format 25 (4bpp):

    blocksX = max(width >> 2, 2)
    blocksY = max(height >> 2, 2)
    levelBytes = blocksX * blocksY * 8

After each level, width and height are both shifted right by one and clamped to at least 1. The native code appends a level entry containing its byte count and a pointer into the payload. It increments the level count and continues while the accumulated level bytes are below the header's declared byte count, with a 16-entry table limit.

Important distinction: the native method receives only a data pointer, not a buffer length, and performs no physical-input-bounds check. When the 16-entry table is exhausted, control still reaches the routine's success return; it does not report a separate “declared payload not fully covered” error. The portable parser intentionally uses stricter bounds and reports that case as mip_level_limit_exceeded.

## 5. Compressed upload and PVR texture object

PVRLoader::Submit iterates the inferred level count in ascending order. For each level it calls:

    glCompressedTexImage2D(
        GL_TEXTURE_2D, level, mappedInternalFormat,
        levelWidth, levelHeight, 0, levelByteCount, levelPayloadPointer)

The native code halves both dimensions after each upload, clamping each to 1.

Texture::loadPvr performs this sequence:

1. Disposes any previous texture object.
2. Calls glGenTextures(1,...).
3. Binds the generated name to GL_TEXTURE_2D.
4. Loads the PVR file through PVRLoader::LoadFromFile.
5. Calls PVRLoader::Submit.
6. Sets GL_TEXTURE_WRAP_S (0x2802) and GL_TEXTURE_WRAP_T (0x2803) to GL_CLAMP_TO_EDGE (0x812F).
7. Stores the loaded width and height in the Texture object's dimension fields at +0x2C and +0x30.

Filtering is a separate call. Texture::filter(int) writes the supplied value to both GL_TEXTURE_MAG_FILTER (0x2800) and GL_TEXTURE_MIN_FILTER (0x2801). The helper does not choose a filter itself.

## 6. UIImage/CoreGraphics upload path also inspected

The original binary has a separate uncompressed UIImage path. createTextureFromImage was disassembled in both slices at the addresses in section 2.

The observed sequence is:

1. Obtain CGImage width and height through CGImageGetWidth and CGImageGetHeight.
2. Allocate a byte vector of width * height * 4 bytes and initialize the storage.
3. Create a device-RGB color space.
4. Create a bitmap context with 8 bits per component and width * 4 bytes per row. The final CGBitmapContextCreate bitmap-info argument is the literal integer 8; its precise symbolic CoreGraphics interpretation/channel-order implications are not assigned here.
5. Draw the CGImage into that bitmap context and release the context/color space.
6. Generate and bind a GL_TEXTURE_2D name.
7. Upload level 0 using glTexImage2D, internal format GL_RGBA, source format GL_RGBA, type GL_UNSIGNED_BYTE.
8. Set wrap S/T to GL_CLAMP_TO_EDGE.

This is a confirmed UIImage/CoreGraphics-to-RGBA upload path. It is not a portable PNG decoder: UIKit and CoreGraphics are part of the original path and must be replaced by a platform-neutral image decoder/backend in the port.

The separate IntroductionText investigation already records per-line text-raster upload, line layout, texture lifetime, gradation-board loading and a whole-Mach-O glTexParameteri audit. See STORY_INTRO_EVENT_ORDER_NOTES.md, especially section 8 and the later confirmed texture/raster subsections. Those results are linked rather than re-labelled as new work in this note.

## 7. Textured quad submission inspected

Texture::draw(x,y,w,h) was read through its return path in both slices.

- It returns without drawing when the object's byte at +0x3D is zero.
- It obtains the eight-float UV array through Texture::getCoord().
- The byte at +0x44 conditionally swaps UV entries 0↔6 and 2↔4.
- The byte at +0x45 conditionally swaps UV entries 1↔3 and 5↔7.
- It submits two-component float UVs through glTexCoordPointer(2, GL_FLOAT, 0, uvPointer).
- It submits two-component float vertices through glVertexPointer(2, GL_FLOAT, 0, vertexPointer).
- It calls glDrawElements(GL_TRIANGLE_FAN, 4, GL_UNSIGNED_SHORT, indexPointer).

This establishes the Texture wrapper's four-vertex textured-quad primitive and two UV permutation flags. The flag bytes are retained as offsets here rather than assigned source-level member names. getCoord() has a default coordinate-copy branch and a separate transformed-coordinate branch selected by byte +0x3C; the latter's complete semantic meaning is not claimed in this audit.

## 8. Portable implementation and verification boundary

The repository's core/resources/pvr_texture.hpp is a bounded, non-owning parser for the confirmed header/mip subset. It does not decode PVRTC pixels and does not issue GL calls. The source buffer must outlive the returned view.

Its seven synthetic test groups cover both accepted formats, GL mapping, minimum block footprint, mip dimensions/size/offset sequence, alpha-mask handling, ignored header mip count, trailing bytes and malformed/truncated inputs. These tests do not use a production PVR file because the inspected ZIP has no PVR payload.

CI #1481 passed the parser test suite as part of 286 native groups, with 52 Python tests and the SDL3 platform build/CTest job also passing. Tested code SHA: 43f2769e30db9c193a81ed99c72dd51cb28c5dae; the current documentation head is a docs-only descendant.

## 9. Explicitly still open

The following were not established by this disassembly pass:

- Byte-for-byte validation against an actual PVR asset or a GPU upload of a real PVR file.
- Pixel decode on platforms without the IMG PVRTC compressed-texture extension, or a software PVRTC decoder.
- Symbolic meaning of the CoreGraphics bitmap-info integer 8 and full channel/alpha ordering.
- Complete GL client-array enable/disable setup, projection/viewport, blending, scissor, culling, render-target use, frame clear, scene composition and global draw ordering.
- Complete texture lifetime/sharing behavior across every scene/resource family.
- Whether formats outside 24/25 appear through another loader.

Do not turn this partial but concrete Texture/PVR path into a claim that the renderer is complete. The next renderer research task is the global GL state and scene-level draw order, not another speculative backend choice.


## 10. EAGLView framebuffer creation — ARMv6/ARMv7 paired trace

| Native method | ARMv7 | ARMv6 |
|---|---:|---:|
| EAGLView::createFramebuffer | 0x3F64 | 0x47E4 |
| EAGLView::drawView | 0x3C90 | 0x4500 |

The createFramebuffer method was disassembled from entry through its success/failure return in both slices. Its successful path:

1. Generates one framebuffer name with glGenFramebuffersOES.
2. Generates one renderbuffer name with glGenRenderbuffersOES.
3. Binds the framebuffer using GL_FRAMEBUFFER_OES (0x8D40).
4. Binds the renderbuffer using GL_RENDERBUFFER_OES (0x8D41).
5. Calls the Objective-C renderbufferStorage:fromDrawable: path using the EAGL drawable.
6. Attaches that renderbuffer to GL_COLOR_ATTACHMENT0_OES (0x8CE0) with glFramebufferRenderbufferOES.
7. Queries GL_RENDERBUFFER_WIDTH_OES (0x8D42) and GL_RENDERBUFFER_HEIGHT_OES (0x8D43) through glGetRenderbufferParameterivOES and stores the returned backing dimensions in the view.
8. Checks glCheckFramebufferStatusOES against GL_FRAMEBUFFER_COMPLETE_OES (0x8CD5).
9. On complete status it calls glOrthof with arguments decoded from the literal pool as (left=0, right=480, bottom=320, top=0, zNear=-1, zFar=1), then returns true. On incomplete status it logs the status and returns false.

Within this method the generated renderbuffer is attached as a color attachment; no depth renderbuffer creation or depth attachment appears in the inspected function. This statement is scoped to createFramebuffer, not to every possible GL use in the executable.

## 11. EAGLView::drawView — per-callback presentation order

ARMv7 entry 0x3C90 and ARMv6 entry 0x4500 have matching control flow:

1. Invoke the Objective-C drawable-binding call.
2. Call glViewport(0, 0, backingWidth, backingHeight), using width/height fields stored on EAGLView.
3. Call glClear with mask 0x4000 (GL_COLOR_BUFFER_BIT).
4. Call Manager::update().
5. Call Manager::draw() const.
6. Bind the EAGL color renderbuffer using glBindRenderbufferOES(GL_RENDERBUFFER_OES=0x8D41, renderbufferName).
7. Invoke the Objective-C presentRenderbuffer: method with GL_RENDERBUFFER_OES.

This is the actual callback-level order: update and draw both occur before the renderbuffer is presented. The dimensions used by glViewport are the queried drawable backing dimensions from createFramebuffer; the orthographic projection established at framebuffer creation uses the fixed 480×320 logical bounds.

## 12. Manager global GL baseline and teardown

The Manager constructor and destructor were disassembled through the GL calls in both slices.

| Method | ARMv7 | ARMv6 |
|---|---:|---:|
| Manager::Manager / Manager::Manager() | 0xDFC20 | 0xE1A10 |
| Manager::~Manager() | 0xDF9FC | 0xE17DC |

The constructor establishes the following process-wide GL state:

| Call | Values passed | State established |
|---|---|---|
| glBlendFunc | GL_ONE (1), GL_ONE_MINUS_SRC_ALPHA (0x0303) | Premultiplied-alpha blend factors |
| glEnable | GL_TEXTURE_2D (0x0DE1) | 2D texturing enabled |
| glEnable | GL_BLEND (0x0BE2) | Blending enabled |
| glEnableClientState | GL_VERTEX_ARRAY (0x8074) | Vertex client array enabled |
| glEnableClientState | GL_TEXTURE_COORD_ARRAY (0x8078) | Texture-coordinate client array enabled |
| glClearColor | (0, 0, 0, 1) | Opaque black clear color |

ARMv7 supplies most enum arguments as immediate values. ARMv6 loads the corresponding enum words from the constructor's literal pool; comparing those words gives the same values and call order.

The destructor performs the matching teardown before destroying its C++ containers:
- glDisable(GL_TEXTURE_2D)
- glDisable(GL_BLEND)
- glDisableClientState(GL_VERTEX_ARRAY)
- glDisableClientState(GL_TEXTURE_COORD_ARRAY)

No glScissor, depth-test or culling policy is inferred from this constructor/destructor pair. Those remain subject to a full call-site audit.

## 13. Manager and Game scene draw dispatch

### Manager::draw() const

| Slice | Address |
|---|---:|
| ARMv7 | 0xDF3CC |
| ARMv6 | 0xE11A8 |

The method returns immediately if Manager byte +0x40 is nonzero. It also returns unless Manager word +0x11C equals -1. If both gates pass, it looks up the current scene ID at Manager +0x04 in the scene table at Manager +0x0C, obtains its boost::shared_ptr<Scene::Base>, and calls the virtual method at vtable offset +0x0C. The table lookup and virtual dispatch sequence match in both ARM slices. This is one active-scene dispatch, not a loop drawing every retained scene.

### Scene::Game::draw()

| Slice | Address |
|---|---:|
| ARMv7 | 0x3E658 |
| ARMv6 | 0x3F980 |

The method calls glMatrixMode(GL_PROJECTION=0x1701), then glLoadIdentity(). It reads Game +0xABC0 and returns when the value is <=15. Only when the value is >15 does it call GameSceneDraw(). This proves that the Game scene resets the projection matrix on this draw path; it does not by itself establish the full projection contents after subsequent draw helpers.

### Scene::Game::GameSceneDraw()

| Slice | Address |
|---|---:|
| ARMv7 | 0x3E3F4 |
| ARMv6 | 0x3F708 |

The method reads the selector at Game +0xA844 and uses a 23-entry switch for values 0..22. The branch targets and called draw functions agree between ARMv6 and ARMv7:

| Selector | Native draw target |
|---:|---|
| 0 | IntroductionText::draw |
| 1 | Game::drawPreEvent |
| 2 | Game::drawFadeIn |
| 3 | Game::drawStageAnimation |
| 4 | Game::drawMapView |
| 5 | Game::drawStartAnimation |
| 6 | Game::drawBaseSelectInfo |
| 7 | Game::drawBaseSelect |
| 8 | Game::drawWaitBaseSelect |
| 9, 10 | Game::DrawGamePlay |
| 11 | Game::drawFadeOut |
| 12 | Game::drawItemSelect |
| 13 | Game::drawItemUsed |
| 14 | Game::drawItemEffect |
| 15, 16 | Game::drawSelectItemBase |
| 17 | Game::drawMenu |
| 18 | Scene::Result::draw |
| 19 | Scene::GameOver::draw |
| 20 | Scene::Ending::draw |
| 21 | Scene::Congraturation::draw |
| 22 | Game::drawWinAnimation |

The switch is not a uniform call-and-return table: several cases tail-call a dedicated draw method and return directly. The shared tail reached by other cases calls Script::DrawEventCtrl(); it then calls Game::drawDialog() when Game +0xA87C is nonzero. Additional drawSpecialFade branches are selected for process 11 and for process 9 when Game +0xA848 equals 15. Those fade calls and their visual geometry are not decoded by this checkpoint.

## 14. Game::DrawGamePlay — confirmed high-level drawing sequence

| Slice | Address |
|---|---:|
| ARMv7 | 0x3DE00 |
| ARMv6 | 0x3F0EC |

The method begins with glPushMatrix(). It passes the values at Game +0xA648 and +0xA64C to glTranslatef(x,y,0), and passes Game +0xA644 as equal X/Y scale values to glScalef(scale,scale,1). The ARMv6 and ARMv7 instructions use the same offsets and call order.

The first group of draw submissions is:

1. Game::drawMap
2. Game::drawBase
3. Game::drawGoldMineEffect
4. Game::drawSelectableBase
5. Game::drawFlag
6. yas::Animation::draw
7. ItemEffect::drawShield
8. Game::drawArmy
9. Game::drawShip
10. Game::drawArrow
11. Game::drawStopIcon
12. AttackAnimationList::draw
13. ItemEffect::drawHold
14. Optional CannonAnimation::draw when Game byte +0xA804 is nonzero
15. Optional second CannonAnimation::draw when Game byte +0xA805 is nonzero
16. Optional BombAnimation::draw when Game byte +0xA806 is nonzero
17. SplashAnimationList::draw
18. Script::drawCannonEffect
19. Script::drawBaseCursorEffect

It then calls glPopMatrix() and glLoadIdentity(), followed by the overlay/UI group:

1. Game::drawBombCountdown
2. Game::drawBuildFort
3. Game::drawGoldMineAnimation
4. Game::drawBaseCount
5. Game::drawCharacterCount
6. Game::drawArmyCount
7. Game::drawBattleGauge
8. Game::drawItemEffectIcon
9. Script::drawBasePointEffect
10. Game::DrawPlayInfo

After DrawPlayInfo:
- If Game +0xA7E4 equals 3, the method returns immediately.
- Otherwise WarInfo::draw is skipped only when Game +0xA87C is nonzero and Game +0xA7E4 is not 2.
- It then calls drawItemButton, one Control::Button::draw, drawTutorialButton and drawGauge.
- TutorialStatus::draw is called only when Game +0xA7E4 equals 2.
- BattleNotify::draw follows.
- Script::isRun is checked; if a script is still running, the method returns. Otherwise Scene::ChangeBaseUser::draw runs last.

This is a call-order record from the two native draw methods, not a claim that every called helper's internal geometry/blend/state has already been recovered.

## 15. Remaining graphics questions after this checkpoint

The frame lifecycle, Manager's baseline GL state, active-scene draw dispatch, Game process draw dispatch and the strategic gameplay draw-call order are now instruction-level documented. Still open:

- All later glEnable/glDisable/client-array changes made by individual draw helpers, and whether their state is reliably restored.
- Any additional glBlendFunc or alpha/color-array changes in scene-specific helpers.
- Complete GL matrix-mode/transform stack behavior within every branch, including helpers that push/pop or reset matrices.
- Scissor/viewport changes outside EAGLView::drawView.
- Fade/tone/flash paths and their exact geometry, blend behavior and layering.
- Complete scene transition ordering and the draw helpers for non-game scenes.
- Physical GPU validation of the recovered pipeline; CI currently builds only the SDL3 shell and does not create an EAGL-equivalent rendered scene.

The next bounded task is a whole-binary GL state call-site census, followed by disassembly of the helpers that mutate state (including fade and immediate-mode overlay paths). Do not choose a backend or claim visual parity until those contracts are closed.


## 16. Whole-Mach-O direct GL call-site census

A direct symbol-stub census was run over the complete saved ARMv7 and ARMv6 disassemblies, assigning every call to its containing function label. This counts direct imported GL calls in these Mach-O slices; it does not count indirect function pointers or calls hidden behind non-GL wrappers.

**Result:** 264 direct GL call sites across 37 distinct imported GL functions in ARMv7, and the same 264 sites / 37 functions in ARMv6. Every (GL function, containing native function) pair has the same frequency in both slices.

| Imported GL function | ARMv7 sites | ARMv6 sites |
|---|---:|---:|
| glBindFramebufferOES | 1 | 1 |
| glBindRenderbufferOES | 2 | 2 |
| glBindTexture | 5 | 5 |
| glBlendFunc | 1 | 1 |
| glCheckFramebufferStatusOES | 2 | 2 |
| glClear | 1 | 1 |
| glClearColor | 1 | 1 |
| glClipPlanef | 13 | 13 |
| glColorPointer | 28 | 28 |
| glCompressedTexImage2D | 1 | 1 |
| glDeleteFramebuffersOES | 1 | 1 |
| glDeleteRenderbuffersOES | 2 | 2 |
| glDeleteTextures | 1 | 1 |
| glDisable | 18 | 18 |
| glDisableClientState | 27 | 27 |
| glDrawArrays | 1 | 1 |
| glDrawElements | 10 | 10 |
| glEnable | 18 | 18 |
| glEnableClientState | 27 | 27 |
| glFramebufferRenderbufferOES | 1 | 1 |
| glGenFramebuffersOES | 1 | 1 |
| glGenRenderbuffersOES | 1 | 1 |
| glGenTextures | 3 | 3 |
| glGetRenderbufferParameterivOES | 2 | 2 |
| glLineWidth | 1 | 1 |
| glLoadIdentity | 5 | 5 |
| glMatrixMode | 4 | 4 |
| glOrthof | 1 | 1 |
| glPopMatrix | 15 | 15 |
| glPushMatrix | 15 | 15 |
| glScalef | 15 | 15 |
| glTexCoordPointer | 5 | 5 |
| glTexImage2D | 2 | 2 |
| glTexParameteri | 6 | 6 |
| glTranslatef | 15 | 15 |
| glVertexPointer | 11 | 11 |
| glViewport | 1 | 1 |
| **Total** | **264** | **264** |

The call-site frequencies also match by containing function, not only by aggregate API total. This is evidence that the audited rendering call graph is structurally aligned between these two executable slices.

### Direct imported names not present

No direct symbol-stub call site was found in either slice for:

- glScissor
- glBlendEquation / glBlendColor
- glDepthFunc / glDepthMask
- glColorMask
- glCullFace
- glAlphaFunc
- glPolygonOffset
- glStencilFunc / glStencilOp

This is scoped to direct imports visible in the two disassemblies. It does not rule out an indirect call, a differently named extension entry point or equivalent behavior implemented without those APIs. The positive finding is that the game has 13 direct glClipPlanef calls; rectangle clipping is not implemented through a direct glScissor call in these slices.

## 17. Native clip-plane helpers and their callers

The generic helper pair was disassembled through each function's return in both slices:

| Native method | ARMv7 | ARMv6 |
|---|---:|---:|
| ipl::pushClip(CGRect const&) | 0xAE048 | 0xAFA7C |
| ipl::popClip() | 0xAE02C | 0xAFA5C |

ipl::pushClip reads the CGRect float members, constructs two four-component plane records on the stack, defines GL_CLIP_PLANE0 (0x3000) and GL_CLIP_PLANE1 (0x3001) with glClipPlanef, then enables both planes. ipl::popClip disables both 0x3000 and 0x3001. This helper is the reusable two-plane clipping path. The exact geometric half-space orientation has not been fully normalized into a renderer-independent rectangle convention here.

Additional call sites, all confirmed in both slices:

| Caller | ARMv7 function / glClipPlanef sites | ARMv6 function / glClipPlanef sites | Observed plane handling |
|---|---|---|---|
| Scene::WarInfo::draw() | 0x8E93C / 0x8E970 | 0x902AC / 0x902E0 | Defines and enables plane 0; later disables plane 0 |
| Scene::ChangeBaseUser::pushClip(CGRect const&) | 0x9CA3C / 0x9CA74 | 0x9E470 / 0x9E4A8 | Defines and enables plane 0 |
| ipl::pushClip(CGRect const&) | 0xAE048 / 0xAE09C, 0xAE0A8 | 0xAFA7C / 0xAFAD0, 0xAFADC | Defines and enables planes 0 and 1 |
| Scene::TitlePicker::draw() | 0xBA960 / 0xBA9B8, 0xBA9E4, 0xBAA0C | 0xBC3EC / 0xBC444, 0xBC470, 0xBC498 | Three plane-0 equations; plane 0 enabled/disabled around the clipped draw |
| Control::NumberPicker::draw() | 0xD64C0 / 0xD6554, 0xD6590, 0xD65E8, 0xD6624 | 0xD81E0 / 0xD8274, 0xD82B0, 0xD8308, 0xD8344 | Four plane-0 definitions in two clipped regions; plane 0 enabled and disabled in the function |
| Control::LargePicker::draw() | 0xEABF0 / 0xEAC64, 0xEACA0 | 0xECAA0 / 0xECB14, 0xECB50 | Two plane-0 definitions; plane 0 enabled/disabled around the list |

Scene::ChangeBaseUser::draw() also has two GL_CLIP_PLANE0 disable sites: ARMv7 0x9D6D4/0x9D7D0 and ARMv6 0x9F100/0x9F1FC. These are native cleanup branches; do not silently substitute the generic ipl::popClip pair there.

Scene::WarInfo::draw() additionally changes blending around its state rendering: it disables GL_BLEND (0x0BE2) after drawFrame/drawWinRequirements, calls stateForEach for entries 0 and 2, re-enables GL_BLEND, calls stateForEach for entries 1, 3 and 4, then disables GL_CLIP_PLANE0. The same order appears in both slices.

## 18. Helper-level GL state changes confirmed in draw code

Several functions temporarily modify the global state established by Manager; the constructor values therefore cannot be treated as invariant throughout a frame.

### ipl::Graphic::drawLine

ARMv7 0x6B0C0 / ARMv6 0x6C850.

- Disables GL_TEXTURE_2D (0x0DE1).
- Enables GL_COLOR_ARRAY (0x8076).
- Submits a two-component float vertex array and a four-component unsigned-byte color array.
- Draws two GL_LINES vertices with glDrawElements.
- Re-enables GL_TEXTURE_2D and disables GL_COLOR_ARRAY before returning.

### ipl::Graphic::fillRect

ARMv7 0x6B1E0 / ARMv6 0x6C980.

- Enables GL_COLOR_ARRAY (0x8076).
- Disables GL_TEXTURE_2D (0x0DE1).
- Submits 2D float vertices and four-component unsigned-byte colors.
- Draws the four-vertex filled quad through glDrawElements.
- Re-enables GL_TEXTURE_2D and disables GL_COLOR_ARRAY before returning.

### Scene::Game::drawMap

ARMv7 0x29D8C / ARMv6 0x2AC70.

- Disables GL_BLEND (0x0BE2) before the repeated map-tile texture draw loop.
- Re-enables GL_BLEND after the loop, before drawOverrideMap and the following map overlay work.

This establishes that blend state is intentionally different for the map-tile pass and the later overlay pass.

The census shows that GL state is changed in many additional drawing helpers. Their argument enums and restore behavior must be read per function before treating the state as global or assigning a shared renderer abstraction.

## 19. What the whole-binary census closes — and what it does not

Confirmed by the direct-import census and the bounded caller disassembly:
- the complete set and frequency of direct GL symbol-stub imports visible in the ARMv6/ARMv7 slices;
- pairwise ARMv6/ARMv7 call-site frequency agreement;
- no direct glScissor import, with multiple positive glClipPlanef clipping paths;
- the two-plane ipl clip helper and the single-plane/temporary clip paths in WarInfo, ChangeBaseUser and picker drawing;
- representative helper-level changes to texturing, blending and client color-array state.

Still open:
- argument/state interpretation for every one of the 18 glEnable and 18 glDisable call sites;
- complete restoration behavior across every helper and exceptional/early-return path;
- exact clip-plane half-space orientation and how each helper's planes map to logical CGRect edges;
- matrix-stack correctness for all 15 push/pop pairs;
- fade/tone/flash geometry, non-Game scene composition and actual device-side visual comparison.

Next task: decode the remaining state-mutation callers from the direct-import census in bounded groups, beginning with GL_BLEND/GL_TEXTURE_2D and GL_COLOR_ARRAY toggles outside the already analyzed helpers. Keep each claim tied to its function and constant argument.


## 20. All direct glEnable/glDisable arguments classified

Every one of the 18 direct glEnable calls and 18 direct glDisable calls from the census in section 16 was traced to its caller and its enum argument in both executable slices. The argument classification agrees across ARMv6 and ARMv7.

The 18 enable calls divide into three groups:

| Enabled state | Calls | Native call sites |
|---|---:|---|
| GL_TEXTURE_2D (0x0DE1) | 6 | Manager constructor; Graphic::drawLine; Graphic::fillRect; CommonWindow::gradationLeftToRightRect; CommonWindow::gradationRect; Product::drawProductIcon |
| GL_BLEND (0x0BE2) | 4 | Manager constructor; Game::drawMap; Game::DrawStateGauge; WarInfo::draw |
| GL_CLIP_PLANE0/1 (0x3000/0x3001) | 8 | ipl::pushClip defines both planes; ChangeBaseUser::pushClip defines plane 0; WarInfo, TitlePicker, NumberPicker and LargePicker enable plane 0 (NumberPicker has two enable sites) |
| **Total** | **18** | |

The 18 disable calls divide into the matching groups:

| Disabled state | Calls | Native call sites |
|---|---:|---|
| GL_TEXTURE_2D (0x0DE1) | 6 | Manager destructor; Graphic::drawLine; Graphic::fillRect; CommonWindow::gradationLeftToRightRect; CommonWindow::gradationRect; Product::drawProductIcon |
| GL_BLEND (0x0BE2) | 4 | Manager destructor; Game::drawMap; Game::DrawStateGauge; WarInfo::draw |
| GL_CLIP_PLANE0/1 (0x3000/0x3001) | 8 | ipl::popClip disables both planes; ChangeBaseUser::draw has two plane-0 cleanup sites; WarInfo, TitlePicker, NumberPicker and LargePicker disable plane 0 |
| **Total** | **18** | |

The enable/disable totals are not a promise that every pair runs unconditionally in one straight-line path. In particular, ChangeBaseUser has two separate cleanup sites and NumberPicker has two plane-0 enable sites but one disable call site. Preserve each function's control flow rather than converting the census into a global state stack without further proof.

### Client-array arguments

All 27 glEnableClientState and all 27 glDisableClientState calls were also classified:

- Manager constructor/destructor account for one GL_VERTEX_ARRAY (0x8074) pair and one GL_TEXTURE_COORD_ARRAY (0x8078) pair.
- The other 25 enable sites and 25 disable sites pass GL_COLOR_ARRAY (0x8076).

The 25 non-Manager containing functions are:

1. Scene::Base::drawBlackFade
2. Scene::Game::drawTutorialButton
3. Scene::Game::drawItemButton
4. Scene::Game::drawSelectableBase
5. Scene::Title::drawPicker
6. ipl::Graphic::drawLine
7. ipl::Graphic::fillRect
8. yas::Animation::draw
9. Scene::EventText::drawSeekBar
10. Scene::EventText::drawSkipButton
11. Scene::EventText::drawRight
12. Scene::EventText::drawLeft
13. Scene::ItemSelect::drawSelectItem
14. Scene::ItemSelect::drawItems
15. Scene::ItemUsed::drawItem
16. Scene::CommonWindow::gradationLeftToRightRect
17. Scene::CommonWindow::gradationRect
18. Scene::TitlePicker::drawHelpText
19. Scene::GameOver::drawFace
20. Scene::StoryMenu::drawButton
21. Scene::FreeMenu::drawButton
22. Scene::ReplaceItem::draw
23. Control::NumberPicker::drawButton
24. Control::LargePicker::drawButton
25. Scene::Product::drawProductIcon

These are direct argument classifications, not proof that every individual draw helper restores state on every return path. Scene::ReplaceItem::draw has a conditional GL_COLOR_ARRAY disable branch; retain that condition in any port until its enclosing branch is reproduced.

### Additional confirmed stateful primitive detail

Scene::Product::drawProductIcon has a non-textured line primitive: it disables GL_TEXTURE_2D, enables GL_COLOR_ARRAY, sets glLineWidth(1.0), supplies two-component GL_FLOAT vertices and four-component GL_FLOAT colors, submits glDrawArrays(GL_LINES, 0, 2), then disables GL_COLOR_ARRAY and re-enables GL_TEXTURE_2D. This is separate from Graphic::drawLine, which uses indexed GL_LINES and an unsigned-byte color array.

The combined census and argument classification closes the enum values for the direct glEnable/glDisable and glEnableClientState/glDisableClientState calls. It does not close every state lifetime or early-return path, and it does not prove that the graphics contract is ready for visual parity.


## 21. Generic ipl vertical-band clip equations — instruction-level derivation

The complete functions were re-read from the ARMv7 and ARMv6 text dumps, including the stack writes immediately before each glClipPlanef call.

| Native method | ARMv7 | ARMv6 |
|---|---:|---:|
| ipl::pushClip(CGRect const&) | 0xAE048 | 0xAFA7C |
| ipl::popClip() | 0xAE02C | 0xAFA5C |

### Input fields actually consumed

The pushClip argument is a pointer to a 16-byte CGRect-compatible record. The implementation reads:
- float at +0x04 (origin.y);
- float at +0x0C (size.height).

It does not load the float at +0x00 (origin.x) or +0x08 (size.width). The VFP add computes origin.y + size.height.

### Exact plane vectors written on the stack

Immediately before the GL calls, both architecture slices construct these four-float vectors:

| GL plane | Equation vector | Scalar half-space before current model-view transform |
|---|---|---|
| GL_CLIP_PLANE0 (0x3000) | (0, +1, 0, -origin.y) | y >= origin.y |
| GL_CLIP_PLANE1 (0x3001) | (0, -1, 0, origin.y + size.height) | y <= origin.y + size.height |

The first vector is passed from stack address sp+16; the second from sp. The helper calls glClipPlanef for plane 0 and plane 1, then enables both planes. The values above are the object/user-coordinate equations supplied by the caller; OpenGL transforms clip-plane equations using the current model-view matrix when glClipPlanef executes. Therefore the equations alone do not establish final screen-space edges when a caller has a non-identity model-view transform.

**Confirmed conclusion:** the generic helper clips a vertical y-band from origin.y through origin.y+height in its input coordinate space. It is not a full CGRect clip: origin.x and size.width are ignored.

### popClip is disable-only, not a saved-state stack

ipl::popClip performs exactly two GL state operations:
- glDisable(GL_CLIP_PLANE0);
- glDisable(GL_CLIP_PLANE1).

It does not save/restore previous plane equations, enable bits or a nested clip stack. Any nesting semantics must be provided by the caller; no such stack is implemented by this helper.

### Concrete native callers

The full direct-call search in both slices found the generic helper used only by:
- Scene::EventText::drawRight() — push at ARMv7 0x838E4 / ARMv6 0x851D0;
- Scene::EventText::drawLeft() — push at ARMv7 0x83C14 / ARMv6 0x8550C.

The normal and exception/unwind pop sites are being traced separately in those two callers. The geometric conclusion above is independent of that pending caller-lifetime audit.

This section is deliberately limited to the generic helper. Other callers of glClipPlanef construct their own equations; their boundaries must not be inferred from this CGRect helper.


## 22. EventText caller bounds and normal/unwind cleanup for pushClip

Both direct generic pushClip callers were inspected from the GL_COLOR_ARRAY enable through their normal return and SjLj exception landing pads in ARMv7 and ARMv6.

| Method | ARMv7 function | ARMv6 function | GL_COLOR_ARRAY enable | pushClip |
|---|---:|---:|---:|---:|
| EventText::drawRight() const | 0x83780 | 0x85070 | 0x838BC | 0x838E4 / 0x851D0 |
| EventText::drawLeft() const | 0x83A6C | 0x85368 | 0x83BE0 | 0x83C14 / 0x8550C |

### Normal-return cleanup

The normal path in both methods is the same:

1. Finish the clipped texture loop.
2. Call ipl::popClip(), which disables clip planes 0 and 1.
3. Call glDisableClientState(GL_COLOR_ARRAY).
4. Unregister the SjLj frame and return.

Exact sites:

| Method | Slice | Normal popClip | Normal GL_COLOR_ARRAY disable |
|---|---|---:|---:|
| drawRight | ARMv7 | 0x83A00 | 0x83A08 |
| drawRight | ARMv6 | 0x852EC | 0x852F4 |
| drawLeft | ARMv7 | 0x83D3C | 0x83D44 |
| drawLeft | ARMv6 | 0x85634 | 0x8563C |

Thus the ordinary return restores both the two clip-plane enable bits and the color client-array enable bit.

### SjLj exception/unwind cleanup

Each function has a separate registered landing pad. On the observed unwind route it:

1. Reads the saved exception frame state.
2. Calls ipl::popClip(), disabling CLIP_PLANE0 and CLIP_PLANE1.
3. Calls __Unwind_SjLj_Resume to continue unwinding.

Exact sites:

| Method | Slice | Unwind popClip | Resume |
|---|---|---:|---:|
| drawRight | ARMv7 | 0x839E8 | 0x839F4 |
| drawRight | ARMv6 | 0x852D4 | 0x852E0 |
| drawLeft | ARMv7 | 0x83D24 | 0x83D30 |
| drawLeft | ARMv6 | 0x8561C | 0x85628 |

There is no glDisableClientState(GL_COLOR_ARRAY) call between the unwind popClip and __Unwind_SjLj_Resume in either method/slice. Therefore these functions do not themselves restore GL_COLOR_ARRAY on their SjLj resume path. This is a potential state leak across an exception unwind; it does not occur on the ordinary return path. Whether an outer landing pad or later draw resets the array is outside these two functions and is not inferred here.

### CGRect arguments constructed by drawRight/drawLeft

The 16-byte CGRect records are built on the stack immediately before pushClip. The four float fields are x, y, width, height at offsets 0, 4, 8, 12.

| Caller | Slice | x | y | width | height |
|---|---|---:|---:|---:|---:|
| drawRight | ARMv7 and ARMv6 | 20.0 | 77.0 | 472.0 | 90.0 |
| drawLeft | ARMv7 and ARMv6 | 148.0 | 228.0 - signed32(EventText + 0x20) | 472.0 | 90.0 |

Evidence for drawRight:
- ARMv7 stack stores at 0x838D0, 0x838D8, 0x838DC, 0x838E0; literal-pool values resolve to 90, 472, 20 and 77.
- ARMv6 stack stores at 0x851BC, 0x851C4, 0x851C8, 0x851CC; the PC-relative literal addresses resolve to the same four IEEE-754 values.
- Both pass the CGRect base at stack offset +0x5C to pushClip.

Evidence for drawLeft:
- ARMv7 computes the y scalar from the signed integer loaded at EventText +0x20: negate the field, add 228, convert to float, and store it at CGRect +4. The other fields are stored at 0x83C04, 0x83C08 and 0x83C0C; their literal-pool values resolve to x=148, width=472 and height=90.
- ARMv6 follows the same integer negate +228 dataflow, and its PC-relative literal values at the corresponding stack stores resolve to 148, 472 and 90. Its VFP instructions are emitted as raw .long words by the retained disassembler, so the scalar conversion mnemonic is read from the matching ARMv7 sequence; the integer address arithmetic and constants match.
- Both pass the CGRect base at stack offset +0x60 to pushClip.

Combining these caller records with section 21's generic helper equations:
- drawRight supplies the input-space y-band 77.0 through 167.0.
- drawLeft supplies the input-space y-band (228.0 - signed32(EventText + 0x20)) through that value + 90.0.
- x and width differ between the callers but are ignored by ipl::pushClip. They are present in the CGRect object but have no effect on the generic helper's two planes.

These are caller-space equations. The active model-view transform at each glClipPlanef call still determines the resulting eye-space planes. The caller-local normal/unwind cleanup does not establish that no outer code changes GL state later.

## Free Map ID23 special-base textures — native request and bundle resolution (2026-12-27)

### Fresh Free Map call chain

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::Game::startFreeGame(FreeModeData const&)` entry | `0x3A0D8` | `0x3B300` |
| Calls `Game::loadStageTexture()` | `0x3A098` | `0x3B2A8` |
| `Scene::Game::loadStageTexture()` entry | `0x382F8` | `0x3949C` |
| `loadStageTexture()` calls `loadOverrideMap()` | `0x38350` | `0x394F4` |
| `Scene::Game::loadOverrideMap()` entry | `0x14EBC` | `0x15984` |

`startFreeGame()` therefore reaches the override-map loader during a new Free Map start; this path does not depend on the unresolved `Game+0xABC0` tile-texture loop.

### Map ID23 switch branch and exact requested filenames

`loadOverrideMap()` dispatches on `Game+0xA7E0` (map ID), subtracts 4, and bounds the result at 35. Map ID23 is switch index19. The corresponding jump-table entries are ARMv7 `0x14F2C → 0x15044` and ARMv6 `0x159F4 → 0x15B0C`.

That paired branch performs two `Texture::loadPvr(NSString*)` calls:

| Resource | Format string CFString object | C string | ARMv7 load call | ARMv6 load call | Destination |
|---|---:|---:|---:|---:|---|
| `map_fr24_special_bases01.pvr` | V7 `0x101B1C`; V6 `0x103B1C` | V7 `0xF6A08`; V6 `0xF8A08` | `0x15078` | `0x15B40` | `Game+0x53AC` |
| `map_fr24_special_bases02.pvr` | V7 `0x101B2C`; V6 `0x103B2C` | V7 `0xF6A28`; V6 `0xF8A28` | `0x150A8` | `0x15B70` | `Game+0x53F4` |

Both format strings have length `0x1C` in their respective CFString records. The first call formats the literal integer 24. The second formats `Game+0xA7E0 + 1`; with the selected map ID23, this is also 24. The two filenames are therefore independently derived from the exact selected switch branch and its operands, not guessed from a naming convention.

### How `Texture::loadPvr` resolves the filename

`Texture::loadPvr(NSString*)` does not pass its input string directly to `ifstream`. In both slices it performs the following Objective-C calls before entering `PVRLoader::LoadFromFile`: 

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Texture::loadPvr(NSString*)` entry | `0x58CEC` | `0x5A278` |
| `[NSBundle mainBundle]` message send | `0x58D88` | `0x5A314` |
| `-[NSBundle pathForResource:ofType:]` message send | `0x58DA0` | `0x5A32C` |
| `-[NSString UTF8String]` message send | `0x58DAC` | `0x5A338` |
| Call `PVRLoader::LoadFromFile(char const*)` | `0x58DB8` | `0x5A344` |
| `PVRLoader::LoadFromFile(char const*)` entry | `0xDBF24` | `0xDDCC4` |
| `std::ifstream::open(char const*, openmode)` call | `0xDBF98` | `0xDDD38` |

The selector references resolve to `mainBundle` (V7 `0x100528`, V6 `0x102528`), `pathForResource:ofType:` (V7 `0x100524`, V6 `0x102524`) and `UTF8String` (V7 `0x1005E8`, V6 `0x1025E8`). The class reference used with `mainBundle` is V7 `0x100734` / V6 `0x102734`.

The `ofType:` argument is an empty CFString: V7 object `0x10187C` and V6 object `0x10387C`, each with length zero. The requested NSString already contains the `.pvr` extension. `UTF8String` returns the C path supplied to `PVRLoader::LoadFromFile`; that function passes the incoming pointer to `std::ifstream::open`, reads the file into its owned buffer, and calls the already documented `LoadFromMemory` parser.

This closes the native path as **generated resource name → main application bundle `pathForResource:ofType:@""` → UTF-8 filesystem path → `ifstream::open` → PVR memory parser**. PVR header, mip-size arithmetic, compressed upload and texture ownership remain in the existing sections above; they were not re-audited here.

### `loadMapTexture` timing is a separate open gate

The fresh `startFreeGame()` call chain above proves the two override PVR requests. It does not by itself prove when the separate per-tile `loadMapTexture()` path starts.

- `Scene::Game::update()` calls `loadMapTexture()` while signed `Game+0xABC0 <= 15`; once the value is greater than 15 it branches to `GameScene()`. The paired callers and `drawView → Manager::update → Game::update` callback path are already documented in `docs/GAME_UPDATE_DISPATCH_NOTES.md`.
- `startResumeGame()` also loops through the same `loadMapTexture()` path when `Game+0xA844 == 9`, while its counter is at most 15.
- `loadMapTexture()` obtains each filename through `getMapFileName(int,int,int,int)` and loads it through `ipl::loadPvrPtr`. The native mode/map-ID arguments and exact generated filenames for fresh Free Map ID23 remain the next bounded audit.
- Do not claim that `loadMapTexture()` is resume-only or that it is reached during a fresh Free Map before the initial value of `Game+0xABC0` is established.

### Evidence boundary

- **Confirmed:** new Free Map start calls `loadStageTexture()`, which calls `loadOverrideMap()` on both ARM slices.
- **Confirmed:** map ID23 selects the branch containing two PVR loads and constructs exactly `map_fr24_special_bases01.pvr` and `map_fr24_special_bases02.pvr` for Game texture fields `+0x53AC` and `+0x53F4`.
- **Confirmed:** `Texture::loadPvr` resolves the supplied filename through the main NSBundle with an empty `ofType:` extension, obtains `UTF8String`, and passes that path to `PVRLoader::LoadFromFile`, whose `ifstream::open` consumes it.
- **Open:** presence and bytes of these exact `.pvr` payloads in the original app bundle are not established by the trimmed source archive, which contains no PVR fixture. The binary's resource requests are confirmed; successful availability/upload of these particular packaged files is not claimed.
- **Open:** first fresh-map value and initialization of `Game+0xABC0`, and therefore the precise first-update reachability of the per-tile `loadMapTexture()` path.

## Free Map ID23 per-tile filename arguments — paired native call-site trace (2026-12-27)

`Scene::Game::loadMapTexture()` invokes the local helper `Scene::getMapFileName(int,int,int,int)` once per normal-return pass and passes four explicit scalar arguments. Both ARM slices agree on the argument order and counter decomposition.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::Game::loadMapTexture()` entry | `0x3A4B8` | `0x3B704` |
| Read `Game+0xABC0` | `0x3A508–0x3A510` | `0x3B750–0x3B75C` |
| Signed quotient/remainder preparation | `0x3A548–0x3A568` | `0x3B794–0x3B7B4` |
| Store remainder to local `[sp+4]` | `0x3A56C` | `0x3B7BC` |
| Store quotient to local `[sp]` | `0x3A574` | `0x3B7CC` |
| Load map ID into `r1` | `0x3A5AC` | `0x3B7FC` |
| Load resource/mode selector into `r0` | `0x3A5B0` | `0x3B800` |
| Load remainder into `r2` | `0x3A5B4` | `0x3B804` |
| Load quotient into `r3` | `0x3A5A4` | `0x3B7F0` |
| Call `Scene::getMapFileName(int,int,int,int)` | `0x3A5B8` | `0x3B808` |
| `Scene::getMapFileName` entry | `0x2ACF4` | `0x2BC18` |

The helper receives arguments according to the ARM procedure-call register order:

```text
r0 = Game + 0xA7E4          // resource/mode selector
r1 = Game + 0xA7E0          // map ID / selected section index
r2 = Game + 0xABC0 mod 4    // remainder
r3 = floor(Game + 0xABC0 / 4) // quotient
```

For the fresh Free Map ID23 route, the previously confirmed mode and map fields are selector1 and map ID23. The per-tile call sequence is therefore:

| `Game+0xABC0` before call | Args `(r0,r1,r2,r3)` |
|---:|---|
| 0 | `(1,23,0,0)` |
| 1 | `(1,23,1,0)` |
| 2 | `(1,23,2,0)` |
| 3 | `(1,23,3,0)` |
| 4 | `(1,23,0,1)` |
| 5 | `(1,23,1,1)` |
| 6 | `(1,23,2,1)` |
| 7 | `(1,23,3,1)` |
| 8 | `(1,23,0,2)` |
| 9 | `(1,23,1,2)` |
| 10 | `(1,23,2,2)` |
| 11 | `(1,23,3,2)` |
| 12 | `(1,23,0,3)` |
| 13 | `(1,23,1,3)` |
| 14 | `(1,23,2,3)` |
| 15 | `(1,23,3,3)` |

**Confirmed boundary:** the quotient and remainder are the exact third/fourth helper arguments, not guessed x/y coordinate labels. Their semantic orientation and the exact `NSString` produced for each tuple are not assigned in this checkpoint. The next step is to decode only selector1/mapID23's `getMapFileName` format string, map its `%` operands to these arguments, and record the resulting sixteen names. `loadPvrPtr` resolution then follows only those names; unrelated selector branches and asset listings remain out of scope.


## Free Map ID23 — exact sixteen per-tile PVR names (2026-12-27)

The selector1 / mapID23 branch of `Scene::getMapFileName(int,int,int,int)` uses the native format string `map_fr%02d_%d_%d.pvr` on both architectures. This is the selector1 branch's `mapID > 9` path; mapID23 satisfies that unsigned/signed comparison.

| Evidence | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::getMapFileName` entry | `0x2ACF4` | `0x2BC18` |
| selector1 jump-table branch | `0x2AD1C → 0x2AD54` | `0x2BC40 → 0x2BC78` |
| `mapID > 9` branch to format path | `0x2AD54–0x2AD58 → 0x2AD98` | `0x2BC78–0x2BC7C → 0x2BCBC` |
| `NSString` format-string object | `0x101C2C` | `0x103C2C` |
| underlying C string | `0xF6C6C` | `0xF8C6C` |
| format-string byte length | 20 | 20 |
| `mapID + 1` supplied as first formatting value | `0x2ADB8` | `0x2BCDC` |
| `NSString stringWithFormat:` call | `0x2AE68` | `0x2BD8C` |

The exact C-string bytes are `map_fr%02d_%d_%d.pvr` (20 bytes, excluding terminator). In this branch the native code passes:

- `%02d` = `mapID + 1` (`23 + 1 = 24`);
- first `%d` = helper argument3, which the caller `loadMapTexture()` supplies as `Game+0xABC0 % 4` (remainder);
- second `%d` = helper argument4, which the caller supplies as `floor(Game+0xABC0 / 4)` (quotient).

Thus for the sixteen normal-return counter values0..15, the exact resource names are:

| Counter | Filename | Counter | Filename |
|---:|---|---:|---|
| 0 | `map_fr24_0_0.pvr` | 8 | `map_fr24_0_2.pvr` |
| 1 | `map_fr24_1_0.pvr` | 9 | `map_fr24_1_2.pvr` |
| 2 | `map_fr24_2_0.pvr` | 10 | `map_fr24_2_2.pvr` |
| 3 | `map_fr24_3_0.pvr` | 11 | `map_fr24_3_2.pvr` |
| 4 | `map_fr24_0_1.pvr` | 12 | `map_fr24_0_3.pvr` |
| 5 | `map_fr24_1_1.pvr` | 13 | `map_fr24_1_3.pvr` |
| 6 | `map_fr24_2_1.pvr` | 14 | `map_fr24_2_3.pvr` |
| 7 | `map_fr24_3_1.pvr` | 15 | `map_fr24_3_3.pvr` |

**Confirmed:** all sixteen names are determined by the original helper's format string and the previously recorded paired caller argument trace. This is a static native request sequence; it does not prove that the packaged files exist or that the loader succeeds for every name.

**Next:** trace the already identified `loadPvrPtr` calls (ARMv7 `0x3A5C4`; ARMv6 `0x3B814`) into the exact PVR/file-loading implementation and record its bundle lookup and ownership path. Do not repeat the format-string or argument-order audit.

## Per-tile `loadPvrPtr` ownership and shared NSBundle path (2026-12-27)

`Scene::Game::loadMapTexture()` passes each generated `NSString*` to `ipl::loadPvrPtr`; the wrapper does not implement a separate resource lookup or file reader. It constructs the same `ipl::Texture` object and calls the previously traced `Texture::loadPvr(NSString*)` method with the original string pointer.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `loadMapTexture()` → `ipl::loadPvrPtr` call | `0x3A5C4` | `0x3B814` |
| `ipl::loadPvrPtr(NSString*)` entry | `0x49B74` | `0x4AE90` |
| Allocate `0x48`-byte `ipl::Texture` object | `0x49BCC–0x49BD0` | `0x4AEE8–0x4AEEC` |
| Call `ipl::Texture::Texture()` | `0x49BE0` | `0x4AEFC` |
| Load original `NSString*` argument and call `Texture::loadPvr()` | `0x49C14–0x49C18` | `0x4AF2C–0x4AF34` |
| Call `boost::shared_count::shared_count<ipl::Texture>(Texture*)` | `0x49C2C` | `0x4AF48` |
| `Texture::loadPvr(NSString*)` entry | `0x58CEC` | `0x5A278` |

The wrapper saves the hidden return-storage pointer (`r0`) and the incoming `NSString*` (`r1`) before allocating the object. It constructs `Texture`, reloads that same `NSString*` from its stack spill, and passes it unchanged as the `Texture::loadPvr` argument. It then stores the allocated `Texture*` into the returned shared-pointer object and creates its shared ownership count. Thus the texture-cache map in `loadMapTexture()` owns a `boost::shared_ptr<ipl::Texture>`, not a raw PVR buffer.

`Texture::loadPvr()` is already traced above in both slices: it calls `[NSBundle mainBundle]`, then `-[NSBundle pathForResource:ofType:]` with the empty type string, obtains `-[NSString UTF8String]`, and passes the resulting path to `PVRLoader::LoadFromFile`. Therefore all sixteen per-tile filenames use the **same main-bundle path lookup and PVR reader** as the two special-base textures. No separate `loadPvrPtr` bundle/file path exists.

### Evidence boundary

- **Confirmed:** both ARM slices allocate and construct a `Texture`, pass the original generated name to `Texture::loadPvr`, and return shared ownership via `boost::shared_ptr`.
- **Confirmed:** per-tile names therefore flow through the same `NSBundle mainBundle → pathForResource:ofType:@\"\" → UTF8String → PVRLoader::LoadFromFile` chain recorded above.
- **Historical boundary:** successful availability in the separate reduced archive used for this checkpoint was not proven. The full companion repository now confirms pvr.zip.001 through pvr.zip.004, and the user's extracted file_catalog.csv inventories 683 PVR files under Payload/国破れて山河.app/. This establishes source-resource presence and location, but the original PVR bytes have not yet been fetched into this branch and checked against the portable parser; do not claim payload-level production validation.
- **Next:** inspect only the native missing-resource/error path for `Texture::loadPvr` / `PVRLoader::LoadFromFile` (both slices), to establish how absent `pathForResource` results and failed file opens propagate to the caller. Do not re-audit the generated names or unrelated assets.

## `Texture::loadPvr` does not guard bundle-path or UTF8String results (2026-12-27)

The paired ARMv6/ARMv7 `Texture::loadPvr(NSString*)` caller contains no explicit null-result check between either Objective-C lookup and `PVRLoader::LoadFromFile(char const*)`. The dataflow is direct:

1. Call `[NSBundle mainBundle]`.
2. Call `-[NSBundle pathForResource:ofType:]` with the supplied resource name and the previously recorded empty type string.
3. Call `-[NSString UTF8String]` on the object returned by step 2.
4. Move the returned `UTF8String` pointer directly to the first argument of `PVRLoader::LoadFromFile`.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Texture::loadPvr` entry | `0x58CEC` | `0x5A278` |
| `[NSBundle mainBundle]` send | `0x58D88` | `0x5A314` |
| `[NSBundle pathForResource:ofType:]` send | `0x58DA0` | `0x5A32C` |
| `[NSString UTF8String]` send | `0x58DAC` | `0x5A338` |
| Move returned pointer to `r1` | `0x58DB0` | `0x5A33C` |
| `PVRLoader::LoadFromFile(char const*)` call | `0x58DB8` | `0x5A344` |

Between the `pathForResource:ofType:` send and the `UTF8String` send, neither slice compares the returned object against zero or branches around the message send. Between `UTF8String` and `LoadFromFile`, neither slice compares the returned C-string pointer or branches around the call. The `UTF8String` result in `r0` is copied to `r1` and passed unchanged.

**Confirmed boundary:** this proves absence of caller-side null guards in `Texture::loadPvr` on these two slices. It does not yet prove how `LoadFromFile` treats a null pointer, whether its `ifstream` construction/open throws, or whether the PVR parser can continue after a read failure. Those are the next callee-level questions; do not infer them from Objective-C nil messaging or from the reduced archive's missing PVR payloads.

## `PVRLoader::LoadFromFile` open-failure branch returns false before reading (2026-12-27)

After constructing the local `std::ifstream` and calling its `open(const char*, openmode)` method, both ARM slices inspect the stream-state word at the fixed stack location corresponding to the local stream object. A nonzero state takes the failure branch. That path writes a false result, destroys the stream, and exits without seeking, measuring the file, allocating the PVR read buffer, reading bytes, or calling `LoadFromMemory`.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `PVRLoader::LoadFromFile` entry | `0xDBF24` | `0xDDCC4` |
| Construct local `basic_ifstream` | `0xDBF88` | `0xDDD28` |
| Call `basic_ifstream::open(path, mode)` | `0xDBFA0` | `0xDDD40` |
| Read stream-state word | `0xDBFA4` | `0xDDD44` |
| Compare state with zero | `0xDBFA8` | `0xDDD48` |
| On nonzero state, store `false` as return value | `0xDBFB0–0xDBFB4` | `0xDDD50–0xDDD54` |
| Branch around seek/tell/alloc/read/parser | `0xDBFB8 → 0xDC058` | `0xDDD58 → 0xDDDF8` |
| Destroy local `ifstream` on the failure path | `0xDC064` | `0xDDE04` |
| Continue to common return/unregister path | `0xDC068 → 0xDC0C0` | `0xDDE08 → 0xDDE60` |
| Return stored boolean | load `sp+0x14` at `0xDC0C8` | load `sp+0x14` at `0xDDE68` |

The success branch is the only branch that reaches the stream `seekg`/`tellg` calls, `AllocReadBuffer`, `istream::read`, and the `LoadFromMemory` call (`0xDC020` ARMv7 / `0xDDDC0` ARMv6). Therefore a stream-open/state failure is a clean `false` return at this layer and does not reach the PVR header parser.

**Confirmed boundary:** this records the stream-state failure branch after `open`; it does not yet explain how `basic_ifstream::open` behaves for a null incoming filename pointer, nor does it claim every later short-read condition is checked. Those remain separate.

## `LoadFromFile` does not validate `istream::read` completion before parsing (2026-12-27)

On the successful-open branch, both slices call `std::istream::read(buffer, fileSize)` and then immediately call `PVRLoader::LoadFromMemory(buffer)`. No intervening load/compare of stream state, `gcount()`, EOF, failbit or badbit is present at the caller.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Seek/tell and compute file size | `0xDBFBC–0xDBFF4` | `0xDDD5C–0xDDD94` |
| Allocate read buffer using reported size | `0xDC000` | `0xDDDA0` |
| `istream::read(buffer, size)` call | `0xDC014` | `0xDDDB4` |
| Next native call: `LoadFromMemory(buffer)` | `0xDC020` | `0xDDDC0` |
| First comparison of the parser's boolean result | `0xDC024` | `0xDDDC4` |

The parser receives only the buffer pointer; its signature is `LoadFromMemory(void const*)`, not a pointer/length pair. `LoadFromFile` does not validate the read's completion before this call. On the observed path, a short/failed read after a successful open can therefore reach the fixed-offset PVR header checks in `LoadFromMemory`; actual contents beyond the bytes successfully read are not established by this static trace.

**Confirmed boundary:** absence of a caller-side stream-state/byte-count check between `read` and `LoadFromMemory` is confirmed in both ARMv6 and ARMv7. This does not claim that a particular truncated file exists or that the parser will always accept/reject it; parser behavior for invalid/truncated bytes remains governed by its own header and mip checks.

## `Texture::loadPvr` ignores `LoadFromFile`'s boolean result (2026-12-27)

`Texture::loadPvr(NSString*)` calls `PVRLoader::LoadFromFile(char const*)` and then unconditionally calls `PVRLoader::Submit()`. The returned `bool` is not compared or tested in either ARM slice; no conditional branch skips Submit when file loading or PVR parsing returns false.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Call `PVRLoader::LoadFromFile(char const*)` | `0x58DB8` | `0x5A344` |
| Next PVR operation: call `PVRLoader::Submit()` | `0x58DC0` | `0x5A34C` |
| First following GL wrap-parameter setup | `0x58DC4–0x58DE0` | `0x5A350–0x5A36C` |

The instruction following the `LoadFromFile` call prepares the loader-object pointer as `r0` for `Submit`; the return value in `r0` is overwritten. No `CMP`, `TST`, conditional branch or boolean store is performed for that return value.

**Confirmed boundary:** `Texture::loadPvr` does not use `LoadFromFile`'s success/failure return to gate `Submit`. This is a caller-side control-flow fact, not a claim that `Submit` uploads data after a failed parse; its zero-mip-count path is checked separately below/next.

## `PVRLoader::Submit` returns false when no mip levels were parsed (2026-12-27)

`PVRLoader::Submit()` begins by loading the mip-level count at loader offset `+0x90`. If this count is zero, it branches directly to the epilogue without issuing any `glCompressedTexImage2D` calls and without executing the success-value assignment. The loaded zero remains in `r0`, so the routine returns `false`.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `PVRLoader::Submit()` entry | `0xDBE34` | `0xDDBD4` |
| Load mip-level count from `this+0x90` | `0xDBE48` | `0xDDBE8` |
| Compare count with zero | `0xDBE4C` | `0xDDBEC` |
| Zero-count branch to epilogue | `0xDBE50 → 0xDBEC8` | `0xDDBF0 → 0xDDC64` |
| Nonzero-path success assignment `r0=1` (bypassed by zero branch) | `0xDBEC4` | `0xDDC60` |

The zero-count branch occurs before the loop body containing `glCompressedTexImage2D` (`0xDBE98` ARMv7 / `0xDDC34` ARMv6). Thus the native zero-level `Submit()` path performs no compressed texture upload and returns `false`.

**Confirmed boundary:** this establishes the `Submit()` behavior for a zero mip count. Whether `Texture::loadPvr` tests this return value and what it does with its dimension fields after that branch are recorded as the next caller-side step.

## `Texture::loadPvr` also ignores `Submit` failure and continues GL setup (2026-12-27)

`Texture::loadPvr(NSString*)` does not test the boolean returned by `PVRLoader::Submit()`. Immediately after the call, both slices proceed to `glTexParameteri` for `GL_TEXTURE_WRAP_S` and `GL_TEXTURE_WRAP_T`; there is no compare or conditional branch on the Submit result.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Call `PVRLoader::Submit()` | `0x58DC0` | `0x5A34C` |
| First following GL sampler setup | `0x58DC4–0x58DD0` | `0x5A350–0x5A35C` |
| Second wrap-parameter setup | `0x58DD4–0x58DE0` | `0x5A360–0x5A36C` |
| Continue to PVRLoader width/height reads | `0x58E10` | `0x5A39C` |

The return value from `Submit` is overwritten by the next argument setup for `glTexParameteri`. The zero-mip-count `false` return therefore does not gate either wrap-parameter call or the later Texture metadata path.

**Confirmed boundary:** this establishes continued execution after a failed/empty Submit. Whether the subsequent metadata reads use initialized values on failure is the next specific question.

## `PVRLoader` constructor leaves width/height words untouched (2026-12-27)

The paired `PVRLoader` constructors explicitly initialize only the mip-level count at `this+0x90` and the owned read-buffer pointer at `this+0x94`. There are no stores to the first two words (`this+0x00` and `this+0x04`) in either constructor body.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `PVRLoader::PVRLoader()` entry | `0xDBCC0` | `0xDDA58` |
| Store zero to `this+0x90` | `0xDBCC4` | `0xDDA5C` |
| Store zero to `this+0x94` | `0xDBCC8` | `0xDDA60` |
| Return | `0xDBCCC` | `0xDDA64` |

The constructor does not initialize `+0x00/+0x04`, the two words later loaded by `Texture::loadPvr` from the local PVRLoader object at `sp+0x40` and `sp+0x44`. This is a constructor write-set fact; the failed-parser write/return paths and resulting Texture dimension stores are traced separately below.


## Invalid PVR header leaves dimension words untouched, but `Texture` still stores them (2026-12-27)

`LoadFromMemory(void const*)` validates the `PVR!` magic and pixel-format byte before writing the two leading PVRLoader data words. All false-return branches for bad magic or unsupported format jump to the false epilogue before the first stores to `PVRLoader+0x00` and `PVRLoader+0x04`.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `LoadFromMemory` entry | `0xDBCD0` | `0xDDA68` |
| Reject bad magic / format and branch to false return | `0xDBCE8–0xDBD14 → 0xDBE1C` | `0xDDA80–0xDDAAC → 0xDDBB4` plus format gate `0xDDAB0–0xDDAD0 → 0xDDBB4` |
| First store to `PVRLoader+0x00` on the valid-header path | `0xDBD48` | `0xDDAE0` |
| First store to `PVRLoader+0x04` on the valid-header path | `0xDBD50` | `0xDDAE8` |
| False return value | `0xDBE1C–0xDBE28` | `0xDDBB4–0xDDBC0` |

The constructor write-set was recorded immediately above: it clears only `PVRLoader+0x90` and `PVRLoader+0x94`; it does not initialize `+0x00/+0x04`. Therefore the rejected magic/format path leaves those two words untouched. `LoadFromFile` propagates the parser's false result after freeing its read buffer, and the zero mip count sends `Submit` through its no-upload false branch.

Despite both false results, `Texture::loadPvr` continues into its metadata tail. It loads the two words at the local PVRLoader object's offsets `+0x00/+0x04` (`sp+0x40` / `sp+0x44`) and stores converted float values to the Texture dimension fields `Texture+0x2C` and `Texture+0x30`.

| Dimension dataflow | ARMv7 | ARMv6 |
|---|---:|---:|
| Load PVRLoader word `+0x00` | `0x58E10` | `0x5A39C` |
| Load PVRLoader word `+0x04` | `0x58E14` | `0x5A3A0` |
| Store converted first dimension to `Texture+0x2C` | `0x58E34` | raw VFP store word at `0x5A3C0` |
| Store converted second dimension to `Texture+0x30` | `0x58E38` | raw VFP store word at `0x5A3C4` |

**Confirmed boundary:** for bad magic/unsupported format, the native path can reach the Texture dimension stores using PVRLoader words that were neither initialized by the constructor nor written by the failed parser path. The exact numeric contents are allocator/stack residue and are not established; no concrete dimensions are inferred. This is a static ARMv6/ARMv7 finding, not a live runtime capture.

## External libstdc++ source reference for null filename input — version boundary (2026-12-27)

The original HRR Mach-O imports `std::basic_ifstream<char>::open(char const*, openmode)` from `/usr/lib/libstdc++.6.dylib`; the implementation is not defined inside the game image. **Historical note:** at the time this section was first written, the exact iPhoneOS 4.3 SDK dylib had not yet been located. That availability statement is superseded by the exact binary and matching load-command evidence in the later section `HRR ↔ iPhoneOS 4.3 SDK libstdc++ load-command match` below.

A separately published touchHLE support binary identifies `touchHLE_dylibs/libstdc++.6.0.9.dylib` as originating from `/usr/lib/` of the **iPhoneOS 4.0 SDK** (`xcode_3.2.3_and_ios_sdk_4.0.1.dmg`), not iPhoneOS 4.3. Its paired source reference is Apple's `libstdcxx-39` source tag. The source tag resolves to commit `dac27f80215d2c496945244c2cc83fadca676335` in `apple-oss-distributions/libstdcxx`.

### What that source says (reference only; not promoted to exact 4.3 proof)

In `libstdcxx/libstdc++-v3/include/bits/fstream.tcc`, `basic_filebuf::open(const char* __s, openmode)` checks whether the filebuf is already open and then forwards `__s` to `_M_file.open(__s, __mode)`. In `libstdcxx/libstdc++-v3/config/io/basic_file_stdio.cc`, `__basic_file<char>::open(const char* __name, openmode, int)` computes the mode string and, when the mode is valid and the file is not already open, calls `fopen(__name, __c_mode)` (or `fopen64` under the large-file configuration). There is no explicit null-pointer guard in these two libstdc++ source methods before the `fopen` call.

| External source | Pinned revision / blob | Finding |
|---|---|---|
| `apple-oss-distributions/libstdcxx`, tag `libstdcxx-39` | commit `dac27f80215d2c496945244c2cc83fadca676335`; `basic_file_stdio.cc` blob `41d914ad8599907061a5189a224d7078127dcd4b` | `__basic_file<char>::open` forwards `__name` directly to `fopen` / `fopen64` with no explicit null test |
| same tag | `fstream.tcc` blob `5520f9b6146210b6edba995c12fb59922b2bafef` | `basic_filebuf::open` forwards `__s` to `_M_file.open` after only checking whether the filebuf is already open |
| `touchHLE/touchHLE` `touchHLE_dylibs/README.md` | blob `75a545a5ef5c8f13f16866f85bc4c363cedc1a39` | Identifies the bundled `libstdc++.6.0.9.dylib` as iPhoneOS 4.0 SDK output; not 4.3 |

**Evidence boundary:** this source is a useful ABI-family reference, but it does not prove that the linked HRR iPhoneOS 4.3 `libstdc++.6.dylib` has byte-for-byte identical implementation or patches. It also does not determine the behaviour of Apple's `fopen(nullptr, ...)` implementation. Therefore the exact runtime outcome for a null `UTF8String` remains **Open**. Do not write 'crash', 'exception' or 'clean false return' for that case without the 4.3 library or a runtime reproduction.

## Pinned iPhoneOS 4.0 libstdc++ reference — `istream::read` short-read state (2026-12-27)

The pinned `libstdcxx-39` source implementation of `basic_istream::read(char_type* s, streamsize n)` performs the following:

1. Resets `_M_gcount` to zero.
2. Calls `rdbuf()->sgetn(s,n)` and stores the returned count in `_M_gcount`.
3. If `_M_gcount != n`, ORs `ios_base::eofbit | ios_base::failbit` into the pending state.
4. Applies the pending state with `setstate()` before returning the stream reference.

Source: `apple-oss-distributions/libstdcxx`, tag `libstdcxx-39`, pinned commit `dac27f80215d2c496945244c2cc83fadca676335`; file `libstdcxx/libstdc++-v3/include/bits/istream.tcc`, blob `13facc489a1aacdfedaac65ff4fc73fe0d67eb79`.

This means the iPhoneOS 4.0 reference library marks a short `read()` with both EOF and fail state, while retaining the actual byte count in `gcount()`. HRR's already documented `LoadFromFile` caller does not inspect the stream state or `gcount()` after `read`; it immediately invokes `PVRLoader::LoadFromMemory(buffer)`. Thus, for this reference implementation, the short-read flags do not themselves stop HRR's caller from reaching the parser.

**Version boundary:** this confirms the behavior of the pinned iPhoneOS 4.0 source reference only. It is not yet a source/binary identity proof for the `/usr/lib/libstdc++.6.dylib` used by the HRR app on iPhoneOS 4.3. The HRR call-site fact (no state/gcount check before `LoadFromMemory`) remains independently confirmed from the exact game Mach-O; the precise 4.3 stream implementation remains Open.

## Pinned iPhoneOS 4.0 libstdc++ reference — filebuf partial-read handling (2026-12-27)

The same `libstdcxx-39` source distinguishes the low-level file read wrapper from the higher-level `basic_filebuf::xsgetn` transfer:

- `__basic_file<char>::xsgetn(char* s, streamsize n)` calls POSIX `read(fd,s,n)` and retries only while the result is `-1` with `errno == EINTR`. A positive short count is returned immediately by this low-level wrapper.
- `basic_filebuf::xsgetn()` has an optimized input path when `n > buffer_length`, the codecvt facet reports `always_noconv()`, input mode is active, and the filebuf is not writing. That branch copies existing buffered bytes, then loops over `_M_file.xsgetn()` until the requested remaining count reaches zero or an underlying call returns zero (EOF). A `-1` return throws an I/O failure.
- Outside that exact optimization predicate, it delegates to the base streambuf `xsgetn` path.

Sources, both pinned to `apple-oss-distributions/libstdcxx` commit `dac27f80215d2c496945244c2cc83fadca676335` (tag `libstdcxx-39`):

| Source method | File | Blob |
|---|---|---|
| `__basic_file<char>::xsgetn` | `libstdcxx/libstdc++-v3/config/io/basic_file_stdio.cc` | `41d914ad8599907061a5189a224d7078127dcd4b` |
| `basic_filebuf::underflow` / `basic_filebuf::xsgetn` | `libstdcxx/libstdc++-v3/include/bits/fstream.tcc` | `5520f9b6146210b6edba995c12fb59922b2bafef` |

**Evidence boundary:** this conditional retry loop is confirmed in the iPhoneOS 4.0 reference source, not yet established for the exact HRR iPhoneOS 4.3 `libstdc++.6.dylib`. It also must not be generalized to all filebuf read paths without proving that the optimization predicate is true for the selected `basic_filebuf<char>` instance. The HRR Mach-O still independently proves that its own `LoadFromFile` caller does not test stream flags or gcount before calling `LoadFromMemory`.

## Pinned iPhoneOS 4.0 libstdc++ — default `ifstream<char>` selects `always_noconv` (2026-12-27)

This closes the predicate question for the pinned `libstdcxx-39` iPhoneOS 4.0 reference source. A default `std::basic_ifstream<char>` constructs its `basic_filebuf<char>` with the default streambuf locale; that locale contains the standard `codecvt<char,char,mbstate_t>` facet, whose `do_always_noconv()` returns true.

### Constructor and facet chain

1. `basic_ifstream()` constructs its member `_M_filebuf` with its default constructor and then calls `init(&_M_filebuf)`. The filename constructor uses the same `_M_filebuf()` default construction before `init()` and `open()`.
2. `basic_filebuf()` initializes its `basic_streambuf` base. `basic_streambuf()` initializes `_M_buf_locale` with `locale()`.
3. The default `locale()` calls `_S_initialize()`, then assigns `_M_impl = _S_global`. `_S_initialize_once()` sets `_S_global = _S_classic` and constructs the classic C locale `_Impl`.
4. The classic `_Impl` installs `codecvt<char,char,mbstate_t>` with `_M_init_facet(new (&codecvt_c) codecvt<char,char,mbstate_t>(1))`. The `_S_id_ctype` facet-category array includes `&codecvt<char,char,mbstate_t>::id`.
5. Back in `basic_filebuf()`, `has_facet<__codecvt_type>(_M_buf_locale)` succeeds and `_M_codecvt` is set to `&use_facet<__codecvt_type>(_M_buf_locale)`.
6. The specialization's `do_always_noconv()` returns `true` (and `do_encoding()` returns 1).

### Consequence for `basic_filebuf::xsgetn` in this reference implementation

For an ordinary `basic_ifstream<char>` whose default locale has not been replaced with `imbue()`, the `always_noconv()` predicate in the previously documented optimized `basic_filebuf::xsgetn` branch is true. When the remaining request is larger than the internal buffer, input mode is active and the filebuf is not writing, that branch loops over `_M_file.xsgetn()` results: positive short counts are accumulated and retried; zero ends the loop as EOF; `-1` throws an I/O failure. The later `istream::read()` receives the total count and sets `eofbit|failbit` only if that total is still below the requested size.

### Pinned source identities

| Component | File / blob | Role |
|---|---|---|
| `basic_ifstream` default/file constructors | `libstdcxx/libstdc++-v3/include/std/std_fstream.h`, blob `87f83a4439d648b18f66ac2e651726f56d698317` | Constructs default `_M_filebuf`, calls stream `init()` |
| `basic_streambuf` default constructor | `libstdcxx/libstdc++-v3/include/std/std_streambuf.h`, blob `9de7907120f1a422ff2d01460e2d9bef4b376327` | Initializes `_M_buf_locale(locale())` |
| `locale()` / global locale initialization | `libstdcxx/libstdc++-v3/src/locale.cc`, blob `12070eb2eb22c3a9b91c92edb09c2f337086945d`; `locale_init.cc`, blob `28ee484112f80d1a4c2f3e47ed67657f101f755c` | Default locale uses `_S_global == _S_classic`; classic C locale installs codecvt<char> |
| `basic_filebuf` facet selection | `libstdcxx/libstdc++-v3/include/bits/fstream.tcc`, blob `5520f9b6146210b6edba995c12fb59922b2bafef` | Gets codecvt facet from `_M_buf_locale` |
| `codecvt<char>` implementation | `libstdcxx/libstdc++-v3/src/codecvt.cc`, blob `e602c75c00bd8d368d8dfbd9be243a69ee7588f3` | `do_always_noconv() == true` |

All files above are pinned to `apple-oss-distributions/libstdcxx` tag `libstdcxx-39`, resolved commit `dac27f80215d2c496945244c2cc83fadca676335`.

**Evidence boundary:** this confirms the active predicate for an ordinary default-locale `ifstream<char>` in the iPhoneOS 4.0 reference source. It does not prove that the linked HRR iPhoneOS 4.3 `/usr/lib/libstdc++.6.dylib` is the same build or has identical locale/filebuf code. The exact 4.3 runtime remains Open; do not promote the 4.0 result to a native HRR 4.3 guarantee.

## Exact iPhoneOS 4.3 SDK `libstdc++.6.0.9.dylib` identified — Mach-O slices and UUIDs (2026-12-27)

The public `EachAndOther/Legacy-iOS-SDKs` archive contains the exact file at `iPhoneOS4.3.sdk/usr/lib/libstdc++.6.0.9.dylib`. The SDK repository README states that its iOS 4.3 SDK directory was obtained from an Xcode installation DMG. The binary was fetched through the GitHub file API as base64, whitespace-normalized, decoded in memory and checked against the GitHub blob size.

| Identity | Confirmed value |
|---|---|
| SDK repository | `EachAndOther/Legacy-iOS-SDKs` |
| Repository commit | `f188cd4e635c290c8a041ce857981c3d1baebdc9` |
| Path | `iPhoneOS4.3.sdk/usr/lib/libstdc++.6.0.9.dylib` |
| Git blob SHA | `d07a2c87ebf3df74016d4ec69b32afd74d0621b0` |
| Exact decoded byte size | `1,534,928` (matches API blob size) |
| Universal Mach-O | `FAT_MAGIC 0xCAFEBABE`, two slices |

### Slice identity

| Slice | CPU type | CPU subtype | Fat offset | Slice size | `LC_UUID` |
|---|---:|---:|---:|---:|---|
| ARMv7 | `CPU_TYPE_ARM (12)` | `9` | `0x1000` | `694,544` (`0xA9A10`) | `b2cac408951c3f3c9ba3cf563e54ce81` |
| ARMv6 | `CPU_TYPE_ARM (12)` | `6` | `0xAC000` | `830,416` (`0xCAE10`) | `1f0b199ef8fd388bbaed3eb6665d5b98` |

Both slices are 32-bit `MH_DYLIB` Mach-O files with 12 load commands. Each has the same `LC_ID_DYLIB` identity:

- Install name: `/usr/lib/libstdc++.6.dylib`.
- Current version: `7.9.0` (`0x00070900`).
- Compatibility version: `7.0.0` (`0x00070000`).
- Dependencies: `/usr/lib/libSystem.B.dylib` current `159.0.0`, and `/usr/lib/libgcc_s.1.dylib` current `249.0.0`.

The SDK directory also exposes a `libstdc++.6.dylib` entry of 21 bytes alongside the 1.53 MB `libstdc++.6.0.9.dylib`; the exact symlink-target text is not assigned in this note until its Git tree mode/blob is checked.

**Evidence boundary:** this confirms an exact Mach-O binary distributed in the iPhoneOS 4.3 SDK archive, including its ARMv6/ARMv7 slices and install/version identity. It does not by itself prove that a particular iOS 4.3 device image ships the identical UUID; that needs a system-image/runtime match. The next comparison is the original HRR executable's `LC_LOAD_DYLIB` command and import ABI against this exact SDK dylib, followed by direct inspection of the library's open/read/codecvt functions. The prior iPhoneOS 4.0 source remains reference-only and is no longer the sole evidence source.

## HRR ↔ iPhoneOS 4.3 SDK libstdc++ load-command match (2026-12-27)

The original `Hills and Rivers Remain` executable was independently re-read from the Library archive `Hills and Rivers Remain.zip` (SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`). Its universal Mach-O SHA-256 is `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`. Both executable slices contain a required `LC_LOAD_DYLIB` command for `/usr/lib/libstdc++.6.dylib` with current version `7.9.0` and compatibility version `7.0.0`.

| Binary | Slice | CPU subtype | Dylib install name | Current | Compatibility |
|---|---|---:|---|---:|---:|
| HRR executable | ARMv6 | `6` | `/usr/lib/libstdc++.6.dylib` | `7.9.0` | `7.0.0` |
| iPhoneOS 4.3 SDK dylib | ARMv6 | `6` | `/usr/lib/libstdc++.6.dylib` | `7.9.0` | `7.0.0` |
| HRR executable | ARMv7 | `9` | `/usr/lib/libstdc++.6.dylib` | `7.9.0` | `7.0.0` |
| iPhoneOS 4.3 SDK dylib | ARMv7 | `9` | `/usr/lib/libstdc++.6.dylib` | `7.9.0` | `7.0.0` |

The HRR Mach-O's two fat slices are CPU type ARM, subtypes 6 (ARMv6) and 9 (ARMv7). The SDK dylib has the same two architecture/subtype entries. It also has the same install name and both version fields in each thin-slice `LC_ID_DYLIB` as the executable requests in its corresponding `LC_LOAD_DYLIB`.

**Confirmed:** the iPhoneOS 4.3 SDK dylib found in `EachAndOther/Legacy-iOS-SDKs` is an architecture- and install/version-compatible match for the exact library dependency encoded by both HRR slices. The previous note's statement that no exact iPhoneOS 4.3 SDK dylib was available is withdrawn.

**Boundary:** `LC_LOAD_DYLIB` does not encode the linked library's `LC_UUID`. Therefore the match above proves name/version/architecture compatibility against the SDK copy, but not byte-for-byte identity with a specific runtime image installed on a physical iOS 4.3 device. No device system image has been inspected.

**Next:** use this exact SDK binary as the primary source for the HRR call boundary. Its ARMv6/ARMv7 UUIDs, symbol addresses, and `open`/`xsgetn`/`istream::read`/`codecvt` implementations are now the next bounded native trace; the iPhoneOS 4.0 GNU source remains a historical cross-check only.

## Exact iPhoneOS 4.3 SDK `__basic_file<char>::open` — no filename null guard (2026-12-27)

This is disassembly of the exact iPhoneOS 4.3 SDK binary identified above, not the iPhoneOS 4.0 source reference. The ARMv6 and ARMv7 functions both copy the incoming `const char*` filename argument into `r0`, select an `fopen` mode string into `r1`, and call the imported `_fopen` stub without a null-pointer check on the filename.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `__basic_file<char>::open(char const*, ios_base::openmode, int)` entry | `0x3EFAC` | `0x5CCAC` |
| Copy incoming filename argument to `r0` | `0x3EFB8` (`mov r0,r1`) | `0x5CCC0` (`mov r0,r1`) |
| Mode validation / dispatch | `0x3EFBA–0x3F044` | `0x5CCC4–0x5CE3C` |
| Check `this` file handle for already-open state | `0x3F05E–0x3F062` | `0x5CE6C–0x5CE74` |
| Call `_fopen` import stub | `0x3F046 → 0x44CCC` (`blx`) | `0x5CE40 → 0x65CCC` (`bl`) |
| Store `_fopen` result as the file handle | `0x3F04A` | `0x5CE4C` |
| Null-result branch / false return | `0x3F04C–0x3F058` | `0x5CE44–0x5CE60` |
| Success marker (`this+0x04 = 1`) and return `this` | `0x3F04E–0x3F054` | `0x5CE48–0x5CE54` |

The stub destinations are verified through the exact Mach-O `__picsymbolstub4` section and `LC_DYSYMTAB` indirect symbol table:

| Slice | Stub VA | Stub size | Indirect symbol-table slot | Symbol-table index | Resolved import |
|---|---:|---:|---:|---:|---|
| ARMv7 | `0x44CCC` | 16 bytes | 34 | 4335 | `_fopen` |
| ARMv6 | `0x65CCC` | 16 bytes | 34 | 4335 | `_fopen` |

The two stub byte sequences are identical: `04 C0 9F E5 0C C0 8F E0 00 F0 9C E5 68 68 00 00`. The undefined-symbol table identifies symbol 4335 as `_fopen` in both slices.

### What the function proves, and what it does not

- **Confirmed:** there is no explicit null test of the incoming filename pointer between entry and `_fopen`; the incoming pointer is preserved as the first argument to `_fopen` on the valid-mode / not-already-open path.
- **Confirmed:** when `_fopen` returns NULL, `__basic_file::open` stores that NULL handle and returns false; the success byte at `this+0x04` is not set.
- **Open:** the behavior of the C runtime implementation of `_fopen(nullptr, mode)` is not determined by this libstdc++ function. Do not claim a crash, signal, exception or clean false return for a null filename without inspecting the matching iOS 4.3 `libSystem` implementation/runtime.

The function bounds above stop before the appended literal/mode table bytes. The SDK binary identity, slice UUIDs and import/version match are recorded in the prior sections of this same document.

## Exact iPhoneOS 4.3 SDK `__basic_file<char>::xsgetn` — `read(2)` retry boundary (2026-12-27)

`__basic_file<char>::xsgetn(char*,int)` was disassembled directly from the exact iPhoneOS 4.3 SDK dylib in both ARM slices. It obtains the descriptor with `_fileno(FILE*)`, calls `_read(fd,buffer,count)`, and retries only the `-1 / errno == EINTR` case. A positive short byte count is returned immediately; this low-level helper does not compare the returned count with the requested count.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `__basic_file<char>::xsgetn` entry | `0x3F0A0` | `0x5CEB4` |
| Load `FILE*` from `this` | `0x3F0AE` | `0x5CECC` |
| `_fileno(FILE*)` call | `0x3F0B2 → 0x44CBC` | `0x5CED0 → 0x65CBC` |
| Move caller buffer to `r1` | `0x3F0B6` | `0x5CED4` |
| Move requested count to `r2` | `0x3F0B8` | `0x5CED8` |
| `_read(fd,buffer,count)` call | `0x3F0BA → 0x44EFC` | `0x5CEDC → 0x65EFC` |
| Compare return with `-1` | `0x3F0BE` | `0x5CEE0` |
| On `-1`, call `___error()` | `0x3F0C6 → 0x44BFC` | `0x5CEEC → 0x65BFC` |
| Load errno and compare with `4` (`EINTR`) | `0x3F0CA–0x3F0CC` | `0x5CEF0–0x5CEF4` |
| Retry `_fileno`/`_read` only for `EINTR` | `0x3F0CE → 0x3F0AE` | `0x5CEF8 → 0x5CECC` |
| Return stored `_read` result | `0x3F0D0–0x3F0D6` | `0x5CEFC–0x5CF04` |

The indirect-symbol table resolves the call stubs identically in both slices:

| Import | ARMv7 stub | ARMv6 stub | Indirect symbol slot | nlist index |
|---|---:|---:|---:|---:|
| `_fileno` | `0x44CBC` | `0x65CBC` | 33 | 4334 |
| `_read` | `0x44EFC` | `0x65EFC` | 69 | 4370 |
| `___error` | `0x44BFC` | `0x65BFC` | 21 | 4318 |

**Confirmed:** `__basic_file::xsgetn` retries interrupted system reads only when `_read` returns `-1` and errno is `EINTR` (numeric 4). It returns any positive result, including one smaller than the requested count, without a fill loop. Whether a higher-level `basic_filebuf::xsgetn` accumulates these positive short results is a separate layer and remains the next task.

## Exact iPhoneOS 4.3 SDK `basic_filebuf<char>::xsgetn` — positive short-read completion loop (2026-12-27)

The exact iPhoneOS 4.3 SDK `basic_filebuf<char>::xsgetn(char*,int)` was disassembled in both slices. Its optimized input path first drains any currently buffered get-area bytes, then calls the lower-level `__basic_file<char>::xsgetn` for the remaining request. Every positive return is accumulated and, if bytes are still missing, the loop advances the destination pointer and calls the lower-level reader again. A zero return terminates the loop as EOF; the distinct `-1` path enters the stream I/O error handling.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `basic_filebuf<char>::xsgetn` entry | `0xD84C` | `0x133A8` |
| Check `this+0x1EC` optimized-mode byte | `0xD856–0xD85E` | `0x133B8–0x133CC` |
| Require positive requested size | `0xD864–0xD866` | `0x133D0–0x133D4` |
| Require empty get area (`gptr == egptr`) | `0xD868–0xD86E` | `0x133D8–0x133E4` |
| Read size/threshold from `this+0x1DC`; require request above threshold | `0xD88E–0xD8A0` | `0x13414–0x1342C` |
| Obtain facet pointer from `this+0x1F0` and call `do_always_noconv()` via vtable slot `+0x18` | `0xD8A2–0xD8B0` | `0x13430–0x1344C` |
| Require `always_noconv()` true | `0xD8B2–0xD8B4` | `0x13450` |
| Require input mode bit `0x08` in `this+0x54` | `0xD8B6–0xD8BA` | `0x13454–0x13458` |
| Require state byte `this+0x1E2 == 0` | `0xD8BC–0xD8C2` | `0x1345C–0x13464` |
| Drain existing get-area bytes | `0xD8C4–0xD8EA` | `0x13468–0x134A8` |
| Call lower-level `__basic_file<char>::xsgetn` with remaining count | `0xD8EC–0xD8F6` | `0x134AC–0x134BC` |
| On positive return, subtract from remaining and accumulate | `0xD8FA–0xD910` | `0x134C0–0x134E8` |
| If bytes remain, advance destination and loop to lower-level reader | `0xD912–0xD914` | `0x134EC–0x134F0` |
| Zero-return / EOF handling | `0xD916–0xD926` | `0x134F4–0x13510` |
| Negative/error handling | `0xD928–0xD936` | `0x13514–0x13524` |
| Slow/general `xsgetn` fallback | `0xD938–0xD942` | `0x13528–0x13538` |

**Confirmed:** under the explicit optimized-path predicates above, positive short returns from the low-level `_read` wrapper are accumulated by `basic_filebuf::xsgetn`; the higher layer continues reading until the requested byte count is satisfied or an underlying call returns zero/error. This complements the previous fact that `__basic_file::xsgetn` itself does not retry positive short counts.

**Evidence boundary:** this confirms the optimized branch and its exact gates in the iPhoneOS 4.3 SDK binary. It does not yet establish that a default `ifstream<char>` instance necessarily satisfies the `always_noconv()` and other instance-state predicates on every path. The default locale/facet and `codecvt<char>::do_always_noconv()` are the next task. The zero/error final-state paths are present in the table but are not assigned broader user-facing semantics here.

## Exact iPhoneOS 4.3 SDK `codecvt<char>::do_always_noconv()` returns true (2026-12-27)

The exact iPhoneOS 4.3 SDK dylib's `std::codecvt<char,char,mbstate_t>::do_always_noconv() const` implementation is a constant-true leaf in both slices:

| Slice | Function entry | Instructions | Result |
|---|---:|---|---|
| ARMv7 | `0x2C64` | `movs r0,#1` at `0x2C64`; `bx lr` at `0x2C66` | `true` |
| ARMv6 | `0x3420` | `mov r0,#1` at `0x3420`; `bx lr` at `0x3424` | `true` |

The `basic_filebuf<char>::xsgetn` fast path obtains the codecvt vtable entry at offset `+0x18`, calls it indirectly, and tests the returned `r0`. Thus, if the filebuf's selected facet is this `codecvt<char>` implementation, the `always_noconv` gate itself succeeds.

**Confirmed boundary:** the virtual method implementation returns true in the exact 4.3 SDK ARMv6/ARMv7 slices. It does not alone prove that a default `basic_ifstream<char>` attaches this facet instance; the default locale/facet construction chain is the next question.

## Exact iPhoneOS 4.3 SDK default `basic_streambuf<char>` constructs a locale member (2026-12-27)

The default `basic_streambuf<char>` constructors in both slices explicitly construct a `std::locale` value in the embedded locale member at `this+0x1C`. Before that call they set the streambuf vtable and zero the seven get/put pointer slots at `+0x04..+0x18`.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `basic_streambuf<char>::basic_streambuf()` entry | `0x2D7BC` | `0x42818` |
| Store streambuf vtable pointer | `0x2D7C8` | `0x4282C` |
| Zero buffer pointer fields `+0x04..+0x18` | `0x2D7CC–0x2D7D6` | `0x42830–0x4284C` |
| Form destination `this+0x1C` for locale object | `0x2D7D8` | `0x4284C` |
| Call `std::locale::locale()` | `0x2D7DA → 0x88CC` | `0x42850 → 0xBE9C` |
| Return | `0x2D7DE` | `0x42854` |

The constructor therefore does not merely leave a zeroed/empty locale field: it constructs a real default `std::locale` object in-place. The member's subsequent contents are defined by the paired `std::locale()` constructor and its global-locale initialization path.

**Confirmed boundary:** default streambuf construction creates its own `std::locale` member and stores it at `+0x1C`. This does not yet identify which facets that default locale contains, and does not by itself prove that the filebuf later binds the `codecvt<char>` facet from it.

## Exact iPhoneOS 4.3 default `ifstream<char>` → `filebuf<char>` → `streambuf<char>` constructor chain (2026-12-27)

The default `std::basic_ifstream<char>` constructor constructs its embedded `std::basic_filebuf<char>` member, and the `basic_filebuf<char>` constructor calls its `basic_streambuf<char>` base constructor before initializing filebuf-specific state. Both native slices contain the same ownership/order chain.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `basic_ifstream<char>::basic_ifstream()` entry | `0xFE5C` | `0x169FC` |
| Call `basic_filebuf<char>::basic_filebuf()` | `0xFECE → 0xD55C` | `0x16AB8 → 0x12F88` |
| `basic_filebuf<char>::basic_filebuf()` entry | `0xD55C` | `0x12F88` |
| Call `basic_streambuf<char>::basic_streambuf()` | `0xD598 → 0x2D7BC` | `0x12FE0 → 0x42818` |
| `basic_streambuf<char>::basic_streambuf()` entry | `0x2D7BC` | `0x42818` |
| Call `std::locale::locale()` for member at `basic_streambuf+0x1C` | `0x2D7DA → 0x88CC` | `0x42850 → 0xBE9C` |

The stack-adjusted object pointer passed at each call is the embedded member/base address; the second constructor is not a later unrelated stream operation. The default `ifstream<char>` therefore reaches the default `basic_streambuf<char>` constructor and constructs a real `std::locale` object in its locale member before the `basic_filebuf` constructor queries for its `codecvt<char>` facet.

**Confirmed boundary:** this proves constructor chaining and the locale member construction in both exact iPhoneOS 4.3 SDK slices. It does not yet prove which facets are installed in the object returned by `std::locale::locale()`; the next step traces `_S_initialize` / `_S_initialize_once` and the classic/global implementation.

## Exact iPhoneOS 4.3 default `std::locale` C1/C2 → `_S_initialize` chain (2026-12-28)

The exact iPhoneOS 4.3 SDK `libstdc++.6.0.9.dylib` symbol table and paired ARM disassembly establish the following chain for the default `std::locale::locale()` constructor. This is native 4.3 binary evidence, not the earlier iPhoneOS 4.0 source reference.

| Native symbol / operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `std::locale::locale()` C1 entry | `0x88CC` | `0xBE9C` |
| `std::locale::locale()` C2 entry | `0x87E0` | `0xBD48` |
| C1 → C2 transfer | BL at `0x88D0` | unconditional branch at `0xBE9C` |
| `std::locale::_S_initialize()` entry | `0x875C` | `0xBC84` |
| C2 → `_S_initialize()` call | BL at `0x881E` | BL at `0xBDA8` |
| `std::locale::_S_initialize_once()` symbol entry | `0x8720` | `0xBC2C` |
| `std::locale::classic()` symbol entry | `0x878C` | `0xBCC8` |
| `std::locale::_S_classic` data symbol | `0x505B0` | `0x715B0` |

The paired Mach-O symbol table resolves all named entries above, including the architecture-specific `_S_initialize_once`, `classic()` and `_S_classic` addresses. The disassembly independently confirms the C1-to-C2 transfer and the call from C2 to `_S_initialize()`.

**Confirmed boundary:** default-locale construction reaches `_S_initialize()` on both ARM slices; `_S_initialize_once`, `classic()` and `_S_classic` symbols are identified. This checkpoint does not yet claim which branch `_S_initialize()` selects, whether `_S_initialize_once()` runs on this first construction, or which facets are installed in the selected `_Impl`.

**Next:** disassemble `_S_initialize()` and `_S_initialize_once()` in both slices, follow the guard/once branch to the concrete `_Impl` creation and `_S_global` assignment, then prove the `codecvt<char>` facet insertion and the `basic_filebuf` has/use-facet calls.

## Exact iPhoneOS 4.3 `_S_initialize` guard and classic/global implementation pointer (2026-12-28)

The exact iPhoneOS 4.3 ARMv6/ARMv7 symbol table, `__nl_symbol_ptr` indirect slots and disassembly show that `_S_initialize()` tests `std::locale::_S_classic` (not `_S_global`) and calls `_S_initialize_once()` only while `_S_classic` is null. The once routine constructs the static anonymous-namespace `c_locale_impl` as a `std::locale::_Impl` with constructor argument/refcount `2`, then writes that object address into both `_S_classic` and `_S_global`.

### Symbol and pointer-slot mapping

| Symbol / slot | ARMv7 | ARMv6 |
|---|---:|---:|
| `_S_initialize()` entry | `0x875C` | `0xBC84` |
| `_S_initialize_once()` entry | `0x8720` | `0xBC2C` |
| `_Impl::Impl(unsigned long)` entry used for `c_locale_impl` | `0x8714` | `0xBC28` |
| `c_locale_impl` static object | `0x4E274` | `0x6F274` |
| `_S_classic` data symbol | `0x505B0` | `0x715B0` |
| `_S_global` data symbol | `0x505B4` | `0x715B4` |
| non-lazy pointer slot resolving to `_S_classic` | `0x4B484` | `0x6C484` |
| non-lazy pointer slot resolving to `_S_global` | `0x4B41C` | `0x6C41C` |

The pointer-slot mapping is independently confirmed by the exact `__nl_symbol_ptr` words in the SDK dylib: ARMv7 slot `0x4B484` contains `0x505B0` and slot `0x4B41C` contains `0x505B4`; ARMv6 slot `0x6C484` contains `0x715B0` and slot `0x6C41C` contains `0x715B4`. These addresses match the named `_S_classic` and `_S_global` symbols.

### `_S_initialize()` guard

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Load pointer slot for `_S_classic` | `0x876E–0x8772` | `0xBCA0–0xBCA4` |
| Dereference `_S_classic` | `0x8774` | `0xBCA8` |
| Test for null | `0x8776` (`cbnz`) | `0xBCAC` (`cmp #0`) |
| Return without initialization when non-null | `0x877C` | `0xBCB0` (`popne`) |
| Enter `_S_initialize_once()` when null | `0x8778` | `0xBCB8` (tail branch) |

Thus the one-time guard checks `_S_classic` itself. The check is not a test of `_S_global`, and the two symbols must not be conflated even though the initializer subsequently points them at the same `_Impl` object.

### `_S_initialize_once()` assignments

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Pass `c_locale_impl` as `this` and `2` as constructor argument | `0x8724–0x872A` | `0xBC34–0xBC40` |
| Call `_Impl::Impl(unsigned long)` | `0x872C → 0x8714` | `0xBC44 → 0xBC28` |
| Resolve `_S_classic` through non-lazy pointer and store `c_locale_impl` | `0x8730–0x873C` | `0xBC48–0xBC5C` |
| Resolve `_S_global` through non-lazy pointer and store `c_locale_impl` | `0x873E–0x8744` | `0xBC60–0xBC68` |

**Confirmed:** after `_S_initialize_once()` performs its two pointer stores, both `_S_classic` and `_S_global` refer to the same static `c_locale_impl` object. The first pointer assignment establishes `_S_classic`; the second installs that same implementation as `_S_global`.

**Open:** the remaining instructions after these stores still construct/use the static `c_locale` locale object and initialize its facets. This checkpoint does not yet claim that `codecvt<char>` is already installed in `c_locale_impl`, nor that the default `basic_filebuf` has selected it.

## Exact iPhoneOS 4.3 `_S_initialize_once` constructs the static `c_locale` object (2026-12-28)

After the two pointer assignments to `_S_classic` and `_S_global`, `_S_initialize_once()` calls the named `std::locale::locale(std::locale::_Impl*)` C1 constructor to construct the static anonymous-namespace `c_locale` object from the just-created `c_locale_impl`.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `c_locale` static object | `0x4E288` | `0x6F288` |
| `c_locale_impl` static object | `0x4E274` | `0x6F274` |
| `std::locale::locale(_Impl*)` C1 symbol entry | `0x7344` | `0x9D88` |
| Call from `_S_initialize_once()` | `0x8746` | `0xBC6C` |
| `r0` (`this`) at constructor call | `0x4E288` | `0x6F288` |
| `r1` (`_Impl*`) at constructor call | `0x4E274` | `0x6F274` |

The exact Mach-O symbol table names these callees `__ZNSt6localeC1EPNS_5_ImplE` (ARMv7 `0x7344`; ARMv6 `0x9D88`). The `_S_initialize_once()` call-site instructions preserve `r0` as the `c_locale` address, set `r1` to the `c_locale_impl` address and call the C1 constructor after assigning `_S_classic`/`_S_global`.

**Confirmed:** a real static `std::locale` object named `c_locale` is constructed in-place from the `c_locale_impl` implementation in both slices. This establishes the object-construction step only; it does not by itself establish which facets have been installed in `c_locale_impl`.

**Next:** inspect `_Impl::Impl(unsigned long)` / its C2 body (`0x7EFC` ARMv7; `0xB07C` ARMv6) and the standard-facet category/id tables. Determine whether `codecvt<char>` is installed while constructing `c_locale_impl`, and preserve exact `_M_init_facet` / `_M_install_facet` calls. Then verify `basic_filebuf` selects this facet.

## Exact iPhoneOS 4.3 `_Impl(unsigned long)` constructor — initial table layout (2026-12-28)

The paired ARMv6/ARMv7 `std::locale::_Impl::_Impl(unsigned long)` C2 constructors initialize the same native object layout before the facet installation sequence. The constructor argument is preserved as the first 32-bit field; the next scalar field is set to `0x1C`, and two pointer-referenced arrays are cleared for exactly `0x1C` word entries.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `_Impl::_Impl(unsigned long)` C2 entry | `0x7EFC` | `0xB07C` |
| Save `this` and incoming constructor argument | `0x7F0E`, `0x7F14` | `0xB094`, `0xB0A8` |
| Store `0x1C` to `this+0x08` | `0x7F3C–0x7F3E` | `0xB0D0–0xB0D8` |
| Store incoming argument (`2` from `_S_initialize_once`) to `this+0x00` | `0x7F40–0x7F44` | `0xB0D4–0xB0E0` |
| Store first allocated/table address to `this+0x04` | `0x7F48–0x7F4A` | `0xB0E8–0xB0EC` |
| Store zero to `this+0x10` | `0x7F4C–0x7F50` | `0xB0F0–0xB0F4` |
| Store second allocated/table address to `this+0x0C` | `0x7F4C–0x7F54` | `0xB0F0–0xB0FC` |
| Loop clearing the two referenced arrays | `0x7F58–0x7F70` | `0xB104–0xB12C` |

The clearing loop uses the scalar at `this+0x08` as its bound and stores zero to both table addresses for indices `0..27`. It finishes only after all 28 entries in both arrays have been zeroed. This is a direct instruction-level description; the member names and higher-level semantics of these fields are intentionally not assigned here.

**Confirmed:** both architecture slices agree on the initial object layout and 28-entry paired-table clear. **Open:** the constructor continues by creating and registering the standard locale facets; identify those exact entries and especially the `codecvt<char>` registration before naming the table fields.

## Exact iPhoneOS 4.3 `codecvt<char>` construction and `_Impl` registration (2026-12-28)

The `_Impl::_Impl(unsigned long)` C2 constructor constructs the static anonymous-namespace `codecvt_c` object as `std::codecvt<char,char,mbstate_t>(1)`, then immediately registers that same object in the current `_Impl` with the exact `std::codecvt<char,char,mbstate_t>::id`. Both ARMv6 and ARMv7 use the same object → facet-ID → `_M_install_facet` sequence.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `_Impl::_Impl(unsigned long)` entry | `0x7EFC` | `0xB07C` |
| Static `codecvt_c` object | `0x4E5D8` | `0x6F5D8` |
| `codecvt<char>::codecvt(unsigned long)` C1 symbol | `0x2F7C` | `0x3878` |
| Call codecvt constructor (`codecvt_c`, argument `1`) | `0x7FEC` | `0xB1FC` |
| `codecvt<char>::id` data symbol | `0x4F410` | `0x70410` |
| non-lazy pointer slot used to obtain `codecvt<char>::id` | `0x4B470` | `0x6C470` |
| raw pointer stored in that slot | `0x4F410` | `0x70410` |
| `_Impl::_M_install_facet(id, facet)` entry | `0x758C` | `0xA14C` |
| call `_M_install_facet` after codecvt construction | `0x8000` | `0xB218` |

### Exact argument flow into `_M_install_facet`

| Argument | ARMv7 source/value | ARMv6 source/value |
|---|---|---|
| `r0`: target `_Impl*` (`this`) | `[sp+0x44]` — current `c_locale_impl` | `[sp+0x44]` — current `c_locale_impl` |
| `r1`: `codecvt<char>::id*` | load through slot `0x4B470` → `0x4F410` | load through slot `0x6C470` → `0x70410` |
| `r2`: `codecvt<char>` facet pointer | `[sp+0x38]` → `codecvt_c` `0x4E5D8` | `[sp+0x38]` → `codecvt_c` `0x6F5D8` |

The paired instruction sequence is:

```text
ARMv7:
  0x7FDC ldr.w r1, [pc, #0x5C8]   ; literal at 0x85A8 = 0x465F0
  0x7FE4 add    r1, pc             ; yields 0x4E5D8 = codecvt_c
  0x7FEA movs   r1, #1
  0x7FEC bl     0x2F7C             ; codecvt<char>::codecvt(1)
  0x7FF0 ldr.w r1, [pc, #0x5B8]   ; literal at 0x85AC = 0x43474
  0x7FF8 add    r1, pc             ; yields pointer slot 0x4B470
  0x7FFC ldr    r1, [r1]           ; obtains codecvt<char>::id = 0x4F410
  0x7FFE ldr    r2, [sp, #0x38]    ; codecvt_c
  0x8000 bl     0x758C             ; _Impl::_M_install_facet

ARMv6:
  0xB1E0 ldr    r1, [pc, #0x8D4]   ; literal at 0xBABC = 0x643E4
  0xB1EC add    r1, pc, r1         ; yields 0x6F5D8 = codecvt_c
  0xB1F8 mov    r1, #1
  0xB1FC bl     0x3878             ; codecvt<char>::codecvt(1)
  0xB200 ldr    r1, [pc, #0x8B8]   ; literal at 0xBAC0 = 0x61258
  0xB210 ldr    r1, [pc, r1]       ; slot 0x6C470 → codecvt<char>::id = 0x70410
  0xB214 ldr    r2, [sp, #0x38]    ; codecvt_c
  0xB218 bl     0xA14C             ; _Impl::_M_install_facet
```

**Confirmed:** `codecvt_c` is explicitly constructed with constructor argument `1` and registered in the current `_Impl` under `codecvt<char>::id` in both native slices. This is the actual iPhoneOS 4.3 SDK dylib, not an inference from the earlier 4.0 reference sources. It proves the facet is present in `c_locale_impl`; it does not yet prove which other facets are registered or that `basic_filebuf` retrieves this exact pointer into `this+0x1F0`.

## Exact iPhoneOS 4.3 `basic_filebuf<char>` conditional codecvt lookup and `+0x1F0` store (2026-12-28)

The default `basic_filebuf<char>` C2 constructor first constructs its `basic_streambuf<char>` base (whose embedded default `std::locale` member is at `filebuf+0x1C`). It then explicitly zeroes `filebuf+0x1F0`, calls `has_facet<codecvt<char>>` on the locale object at `filebuf+0x1C`, and conditionally retrieves/stores the facet with `use_facet<codecvt<char>>`.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `basic_filebuf<char>` C2 entry | `0xD55C` | `0x12F88` |
| Call `basic_streambuf<char>` base constructor | `0xD598 → 0x2D7BC` | `0x12FE0 → 0x42818` |
| Clear `filebuf+0x1F0` | `0xD634` | `0x130C4` |
| Form embedded locale address `filebuf+0x1C` | `0xD644` | `0x130D8–0x130E4` |
| Call `has_facet<codecvt<char>>` | `0xD64E → 0x1C124` | `0x130E8 → 0x2892C` |
| Branch when `has_facet` returns false | `0xD652 → 0xD69C` (`cbz`) | `0x130EC → 0x13164` (`beq`) |
| Call `use_facet<codecvt<char>>` when present | `0xD65A → 0x1C48C` | `0x13100 → 0x28E2C` |
| Store returned facet pointer to `filebuf+0x1F0` | `0xD660` | `0x13108` |

### What the helpers test

`has_facet<codecvt<char>>` obtains the numeric index from the exact `codecvt<char>::id`, reads the implementation pointer from the supplied locale object, checks the index against the implementation's facet-table bound, and returns whether that indexed table entry is non-null.

| Helper | ARMv7 | ARMv6 |
|---|---:|---:|
| `has_facet<codecvt<char>>` entry | `0x1C124` | `0x2892C` |
| Calls `codecvt<char>::id::_M_id()` | `0x1C162 → 0x74DC` | `0x28988 → 0xA020` |
| `use_facet<codecvt<char>>` entry | `0x1C48C` | `0x28E2C` |
| Calls `codecvt<char>::id::_M_id()` | `0x1C498 → 0x74DC` | `0x28E40 → 0xA020` |

At the `basic_filebuf` call site, the helper argument is the locale subobject at `filebuf+0x1C`, not the containing filebuf pointer. The `use_facet` return value is the pointer stored at `+0x1F0`.

**Confirmed boundary:** both architectures implement the same conditional protocol: zero the field, test the `codecvt<char>` entry for the embedded locale, and only on a true result call `use_facet` and store its returned pointer at `+0x1F0`. This checkpoint does not yet claim the condition is necessarily true for this default locale instance; that requires completing the default `std::locale()` → `_Impl` pointer path and confirming the constructed facet table used by the embedded locale.

## Exact iPhoneOS 4.3 default `std::locale()` C2 copies `_S_global` and increments its `_Impl` (2026-12-28)

The default `std::locale::locale()` C2 constructor (`0x87E0` ARMv7 / `0xBD48` ARMv6) calls `_S_initialize()`, obtains the current `_S_global` implementation pointer, atomically increments the first 32-bit word of that `_Impl`, then stores that same implementation pointer into the newly constructed locale object's first word.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| default `std::locale()` C2 entry | `0x87E0` | `0xBD48` |
| call `_S_initialize()` | `0x881E` | `0xBDA8` |
| call `get_locale_mutex()` | `0x8822` | `0xBDAC` |
| `_S_global` non-lazy pointer slot | `0x4B41C` | `0x6C41C` |
| raw pointer in slot → `_S_global` data symbol | `0x505B4` | `0x715B4` |
| `_S_global` data symbol | `0x505B4` | `0x715B4` |
| obtain `_S_global` value (the `_Impl*`) | `0x8830–0x8838` | `0xBDC0–0xBDCC` |
| atomic increment of first `_Impl` word | `0x883A–0x885C` | `0xBDD0–0xBE08` |
| reload `_S_global` value | `0x885E–0x8866` | `0xBE0C–0xBE18` |
| store `_Impl*` into `*this` | `0x8868` | `0xBE1C` |

The pointer-slot calculation is exact: ARMv7 literal at `0x88C0` is `0x42BE6`; the `add r3,pc` at `0x8832` resolves to slot `0x4B41C`, whose pointer value is `_S_global` at `0x505B4`. ARMv6 literal at `0xBE90` is `0x60650`; the PC-relative indexed load at `0xBDC4` resolves to slot `0x6C41C`, whose pointer value is `_S_global` at `0x715B4`.

The first word read via the `_S_global` value is updated with an exclusive-load/store retry loop (`ldrex`/`strex` in both slices). After that increment, the constructor reloads the global implementation pointer and writes it into `*this`. Earlier native initialization evidence shows `_S_global` is populated from `c_locale_impl` (`0x4E274` ARMv7 / `0x6F274` ARMv6) by `_S_initialize_once()`.

**Confirmed:** a default-constructed `std::locale` retains the current `_S_global` `_Impl*` and atomically increments its first word. Given the already confirmed `_S_global = c_locale_impl` assignment and `codecvt_c` registration in that implementation, the default locale implementation selected by this constructor is the same `_Impl` that contains the `codecvt<char>` facet.

**Open:** the exact `basic_streambuf<char>` constructor call that initializes the locale subobject passed by `basic_filebuf` at `filebuf+0x1C` has not yet been joined to this default C2 entry. The `basic_filebuf` call site and its `+0x1C` argument are already documented; the base-constructor handoff remains the next narrow step.

## Exact `basic_streambuf<char>` base constructor initializes locale at `this+0x1C` (2026-12-28)

The base-constructor edge identified in `basic_filebuf<char>::C2` is the named `std::basic_streambuf<char>::basic_streambuf()` C2 constructor. This function initializes the embedded `std::locale` subobject at `this+0x1C` by calling the default `std::locale()` C1 constructor.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `basic_filebuf<char>::C2` entry | `0xD55C` | `0x12F88` |
| Direct call to `basic_streambuf<char>::C2` | `0xD598 → 0x2D7BC` | `0x12FE0 → 0x42818` |
| `basic_streambuf<char>::C2` symbol entry | `0x2D7BC` | `0x42818` |
| Store base vtable pointer to `*this` | `0x2D7C8` | `0x4282C` |
| Clear other base fields `+0x04..+0x18` | `0x2DCC–0x2D D6` | `0x42834–0x42848` |
| Form embedded locale address `this+0x1C` | `0x2D D8` | `0x4284C` |
| Call default `std::locale()` C1 | `0x2DDA → 0x88CC` | `0x42850 → 0xBE9C` |
| C1 transfer to default `std::locale()` C2 | `0x88D0 → 0x87E0` | tail branch at `0xBE9C → 0xBD48` |

The `basic_streambuf<char>::C2` instructions set `r0=this+0x1C` immediately before the C1 call. The default C1/C2 route is therefore invoked on that exact member address, not on the outer filebuf pointer or a temporary locale.

Combining this with the already confirmed default `std::locale()` C2 body: it calls `_S_initialize()`, loads `_S_global`, atomically increments the selected `_Impl` first word, and stores the same `_Impl*` into this locale object. `_S_initialize_once()` has already assigned `c_locale_impl` to `_S_global`; `c_locale_impl` contains the registered `codecvt_c` facet.

**Confirmed:** `basic_filebuf<char>::C2` → `basic_streambuf<char>::C2` → `std::locale()` C1/C2 initializes the locale object at `filebuf+0x1C` with the `_Impl*` currently held in `_S_global`, which is the same `c_locale_impl` containing the installed `codecvt<char>` facet. The prior `has_facet`/`use_facet` branch therefore queries this implementation, not an unrelated or uninitialized locale object.

**Open:** the remaining low-level confirmation is the exact `_M_install_facet` table write (ID-to-slot mapping) joined to the `has_facet` table read; after that, enumerate remaining standard-facet registrations only as needed. Do not repeat the already closed base C2 → locale member call or default `_S_global` provenance.

## Exact `_M_install_facet` table write matches `has_facet`/`use_facet` reads (2026-12-28)

The iPhoneOS 4.3 `_Impl::_M_install_facet` implementation, `codecvt<char>` ID helper, and codecvt-specific `has_facet`/`use_facet` instantiations all use the same stable index from the same `std::codecvt<char,char,mbstate_t>::id` object. Installation writes the facet pointer to `_Impl`'s `+0x04` facet table at that index; both query helpers read that exact table entry.

### Shared ID and table-index path

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `_Impl::_M_install_facet` entry | `0x758C` | `0xA14C` |
| `_M_install_facet` calls `codecvt<char>::id::_M_id()` | `0x75CE → 0x74DC` | `0xA1B0 → 0xA020` |
| `codecvt<char>::id` pointer slot | `0x4B470` | `0x6C470` |
| `codecvt<char>::id` data object | `0x4F410` | `0x70410` |
| facet table pointer field | `_Impl+0x04` | `_Impl+0x04` |
| facet table bound field | `_Impl+0x08` | `_Impl+0x08` |
| final slot write `table[id_index] = codecvt_c` | `0x7716` | `0xA3F4` (empty initial slot) |

`id::_M_id()` returns a stable zero-based index. If the ID object's first word is already nonzero, it returns the stored value minus one. Otherwise it atomically allocates the next value from the shared high-water counter, stores the one-based value in the ID object, and returns the zero-based index. Thus calls made from `_M_install_facet`, `has_facet`, and `use_facet` for the same `codecvt<char>::id` object resolve to the same index.

| `id::_M_id()` operation | ARMv7 | ARMv6 |
|---|---:|---:|
| entry | `0x74DC` | `0xA020` |
| test cached ID word | `0x74E0` | `0xA02C–0xA034` |
| atomic allocate if still zero | `0x74EA–0x750C` | `0xA038–0xA07C` |
| store one-based value in ID object | `0x7510` | `0xA084` |
| return zero-based index | `0x7514–0x7516` | `0xA088–0xA08C` |

### Installation writes the same slot queried by `has_facet`

`_M_install_facet` first calls `id::_M_id()` and saves the returned index. It obtains/grows the facet pointer table through `_Impl+0x04` when required, computes `index*4`, and writes the incoming facet pointer at `table[index]`. For the fresh `c_locale_impl`, the slot is initially zero because the constructor has already cleared the complete 28-entry table; the codecvt install therefore takes the direct empty-slot store (`0x7716` V7; `0xA3F4` V6).

The codecvt-specific `has_facet` instantiation loads the same `codecvt<char>::id` address through the same pointer slot, invokes the same `id::_M_id()`, gets the locale's `_Impl*`, checks the same `+0x08` bound, then reads `table[index]` through the same `+0x04` table pointer:

| `has_facet<codecvt<char>>` operation | ARMv7 | ARMv6 |
|---|---:|---:|
| helper entry | `0x1C124` | `0x2892C` |
| ID pointer slot resolves to `codecvt<char>::id` | `0x4B470 → 0x4F410` | `0x6C470 → 0x70410` |
| call `id::_M_id()` | `0x1C162 → 0x74DC` | `0x28988 → 0xA020` |
| load `_Impl+0x04` table and `+0x08` bound | `0x1C168–0x1C16C` | `0x28990–0x28998` |
| compare index with bound | `0x1C16E` | `0x2899C` |
| load `table[index]` | `0x1C178` | `0x289A8` |
| convert non-null entry to `true` | `0x1C17C–0x1C180` | `0x289AC–0x289B4` |

### `use_facet` returns the installed object

`use_facet<codecvt<char>>` uses the same ID slot and `id::_M_id()` index, reads the same implementation table entry, and returns the stored facet pointer when non-null. The null/out-of-range path calls the native `bad_cast` path instead.

| `use_facet<codecvt<char>>` operation | ARMv7 | ARMv6 |
|---|---:|---:|
| helper entry | `0x1C48C` | `0x28E2C` |
| ID pointer slot resolves to `codecvt<char>::id` | `0x4B470 → 0x4F410` | `0x6C470 → 0x70410` |
| call `id::_M_id()` | `0x1C498 → 0x74DC` | `0x28E40 → 0xA020` |
| load `_Impl+0x04` table and `+0x08` bound | `0x1C49E–0x1C4A2` | `0x28E48–0x28E54` |
| load `table[index]` | `0x1C4A8` | `0x28E5C` |

### Result for default `basic_filebuf<char>`

The base `basic_streambuf<char>` constructor creates its locale subobject at `filebuf+0x1C` through default `std::locale()` C1/C2; that constructor selects `_S_global`, which is the same `c_locale_impl` populated by `_S_initialize_once()`. The codecvt registration and both helper instantiations use the exact same `codecvt<char>::id` object and stable table index. Consequently, for this default locale, the table entry queried by `has_facet` is non-null: `has_facet` returns true, `use_facet` returns the static `codecvt_c` pointer (`0x4E5D8` V7 / `0x6F5D8` V6), and `basic_filebuf<char>::C2` stores that pointer into `filebuf+0x1F0` (`0xD660` V7 / `0x13108` V6).

**Confirmed:** the default PVR file stream's `basic_filebuf<char>+0x1F0` field receives the exact static `codecvt<char>` facet object installed in `c_locale_impl`; the `has_facet` conditional is statically true on both supplied ARM slices. This closes the locale/facet dependency for the `ifstream` path; remaining `_Impl` facets are a separate inventory and do not alter this codecvt conclusion.

## Exact iPhoneOS 4.3 `ctype<char>` facet construction and first `_Impl` registration (2026-12-28)

The `_Impl::_Impl(unsigned long)` C2 constructor creates the static anonymous-namespace `ctype_c` object as a `std::ctype<char>` facet before constructing/registering `codecvt_c`. It calls the named `std::ctype<char>::ctype(const mask*, bool, size_t)` C1 constructor, then calls `_Impl::_M_install_facet` with the `ctype_c` object pointer. The two ARM slices agree on this order and call shape.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `_Impl::_Impl(unsigned long)` entry | `0x7EFC` | `0xB07C` |
| static `ctype_c` object | `0x4E390` | `0x6F390` |
| `std::ctype<char>::ctype(const mask*,bool,size_t)` C1 symbol | `0x4424` | `0x5750` |
| call ctype constructor | `0x7FC4` | `0xB1C0` |
| call `_Impl::_M_install_facet` | `0x7FD8 → 0x758C` | `0xB1DC → 0xA14C` |
| ID pointer slot read by the caller | `0x4B490` | `0x6C490` |
| value loaded from that slot and passed as `r1` | local pointer `0x505E0` | local pointer `0x715E0` |

At the ctype constructor call, `r0` is the static `ctype_c` object and `r1/r2` are zero; `r3` is `1`. At `_M_install_facet`, `r0` is the current `_Impl*` (`[sp+0x44]`), `r1` is loaded from the non-lazy pointer slot shown above, and `r2` is the saved `ctype_c` object pointer (`[sp+0x3C]`).

The dylib symbol table independently names the public `std::ctype<char>::id` object at ARMv7 `0x4F418` / ARMv6 `0x70418`, and the internal `std::locale::_Impl::_S_id_ctype` constant at `0x4BAF8` / `0x6CAF8`; the latter's data word points to the public ID object (`0x4F418` / `0x70418`). However, the local ID pointer actually passed at the ctype install call is the distinct address `0x505E0` / `0x715E0`. No symbol-table name currently resolves that local target, so these pointers are deliberately not conflated.

**Confirmed:** `ctype_c` is constructed as `std::ctype<char>` and passed to `_M_install_facet` before `codecvt_c` in both slices. **Open:** the local ID object at `0x505E0` / `0x715E0` and its relationship, if any, to the public `std::ctype<char>::id` object and `_Impl::_S_id_ctype` have not yet been proven. Do not claim that public ID matching until the caller's pointer provenance is reconciled.

## Exact ID symbol behind the first ctype-object registration is `time_put<char>::id` (2026-12-28)

The local ID pointer passed by the first `_Impl::_M_install_facet` call has now been resolved by the exact iPhoneOS 4.3 ARMv6/ARMv7 nlist symbol tables. It points to `std::time_put<char>::id`, not to the public `std::ctype<char>::id` object.

| ID / pointer | ARMv7 | ARMv6 |
|---|---:|---:|
| first facet install's non-lazy pointer slot | `0x4B490` | `0x6C490` |
| pointer value loaded and passed to `_M_install_facet` | `0x505E0` | `0x715E0` |
| exact symbol at that address | `std::time_put<char>::id` | `std::time_put<char>::id` |
| public `std::ctype<char>::id` symbol | `0x4F418` | `0x70418` |
| internal `_Impl::_S_id_ctype` constant | `0x4BAF8` | `0x6CAF8` |
| pointer stored by `_Impl::_S_id_ctype` | `0x4F418` | `0x70418` |

The static facet object passed in `r2` at that same install call is nevertheless the named `ctype_c` object (`0x4E390` V7 / `0x6F390` V6), whose immediately preceding constructor call is the named `std::ctype<char>::ctype(const mask*,bool,size_t)` C1 (`0x4424` V7 / `0x5750` V6). Thus the observed binary sequence is: construct `ctype_c` as `std::ctype<char>`, then call `_M_install_facet` with `std::time_put<char>::id` as the ID argument.

The exact `_M_install_facet` calls remain V7 `0x7FD8 → 0x758C` and V6 `0xB1DC → 0xA14C`. Its implementation calls `id::_M_id()` on the passed pointer, so the first installation's index is allocated/stored in the `time_put<char>::id` object, not in the separately named public ctype ID object.

**Confirmed:** this is a real symbol-level mismatch between the installed facet object's constructor/type (`ctype<char>`) and the ID object passed to the registration function (`time_put<char>::id`) in both native slices. The public ctype ID and `_Impl::_S_id_ctype` pointer are distinct and resolve to `0x4F418`/`0x70418`. **Open:** whether this is an intentional internal alias, a consequence of a wrapper/secondary ID scheme, or a native initialization defect. The ctype `has_facet`/`use_facet` lookups and all other subsequent facet registrations must be compared before assigning a semantic cause.

## `has_facet<ctype<char>>` and `use_facet<ctype<char>>` use the public ctype ID (2026-12-28)

The ctype-specific query helpers were decoded in their correct instruction state (Thumb for ARMv7, ARM state for ARMv6). Both `has_facet<ctype<char>>` and `use_facet<ctype<char>>` obtain the public `std::ctype<char>::id` pointer, not the `std::time_put<char>::id` pointer used by the earlier `ctype_c` installation call.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `has_facet<ctype<char>>` entry | `0x1C1D0` | `0x28A14` |
| load literal for ID slot | `0x1C204` (`ldr r0,[pc,#0x70]`) | `0x28A60` (`ldr r0,[pc,#0x90]`) |
| literal word location/value | `0x1C278 = 0x0002F182` | `0x28AF8 = 0x0004391C` |
| resolve ID pointer slot | Thumb PC-relative add at `0x1C20A` → `0x4B390` | ARM PC-relative indexed load at `0x28A6C` → `0x6C390` |
| pointer value in slot | `0x4F418` | `0x70418` |
| exact symbol at pointer value | `std::ctype<char>::id` | `std::ctype<char>::id` |
| call `id::_M_id()` | `0x1C20E → 0x74DC` | `0x28A70 → 0xA020` |

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `use_facet<ctype<char>>` entry | `0x44C8` | `0x5824` |
| load literal for ID | `0x44CE` | `0x5830` |
| literal word location/value | `0x44E0 = 0x0004AF44` | `0x584C = 0x0006ABDC` |
| resolve public ctype ID address | Thumb PC-relative add at `0x44D0` → `0x4F418` | ARM PC-relative add at `0x5834` → `0x70418` |
| call `id::_M_id()` | `0x44D2 → 0x74DC` | `0x5838 → 0xA020` |

The pointer-slot mapping is independently confirmed by the `__nl_symbol_ptr` contents: ARMv7 slot `0x4B390` contains `0x4F418`; ARMv6 slot `0x6C390` contains `0x70418`. Both resolve to the public `std::ctype<char>::id` symbol in the exact SDK dylib. The `use_facet` helpers form that public ID address directly from their literal/PC-relative add sequence.

Contrast with the earlier `_Impl` registration of `ctype_c`: its `r1` ID pointer came from slot `0x4B490` / `0x6C490`, which contains `0x505E0` / `0x715E0`, the separate `std::time_put<char>::id` symbol. Therefore the initial `ctype_c` installation and the ctype query helpers do **not** use the same ID object. By the already confirmed `_M_install_facet` / query semantics, that first registration alone cannot populate the table entry queried under public `ctype<char>::id`.

**Confirmed boundary:** the first `ctype_c` registration is keyed by `time_put<char>::id`, while both `has_facet<ctype<char>>` and `use_facet<ctype<char>>` are keyed by public `ctype<char>::id`; the two pointer values and symbols are distinct in both slices. **Open:** whether a later constructor call registers a facet under the public ctype ID (or otherwise aliases the table entry) remains unresolved; do not conclude yet that default `ctype` lookup is false or that this is a runtime defect.

## Exact iPhoneOS 4.3 `_Impl(unsigned long)` — complete `_M_install_facet` call-site census (2026-12-28)

The exact pinned iPhoneOS 4.3 `libstdc++.6.0.9.dylib` (`EachAndOther/Legacy-iOS-SDKs`, commit `f188cd4e635c290c8a041ce857981c3d1baebdc9`, blob `d07a2c87ebf3df74016d4ec69b32afd74d0621b0`, decoded size 1,534,928 bytes) was decoded and disassembled again for the complete `_Impl::_Impl(unsigned long)` C2 bodies. The ARMv7 function region is `0x7EFC..0x8714`; the ARMv6 region is `0xB07C..0xBC68`.

**Confirmed:** a direct-call census of each complete constructor body finds exactly **28 direct `BL` call sites to `_Impl::_M_install_facet`** in ARMv7 and exactly **28** in ARMv6. They occur in the same order. This is a count of the actual call instructions, not a count inferred from the 28-entry table bound.

| Order | ARMv7 call PC | ARMv6 call PC | Existing attribution |
|---:|---:|---:|---|
| 1 | `0x7FD8` | `0xB1DC` | first `ctype_c` install (already resolved) |
| 2 | `0x8000` | `0xB218` | `codecvt_c` install (already resolved) |
| 3 | `0x8040` | `0xB278` | first not-yet-attributed install |
| 4 | `0x8072` | `0xB2BC` | `num_get_c` → `num_get<char>::id` (attributed in raw-row note) |
| 5 | `0x809A` | `0xB2F4` | — |
| 6 | `0x80C2` | `0xB330` | — |
| 7 | `0x8102` | `0xB390` | — |
| 8 | `0x8142` | `0xB3F0` | — |
| 9 | `0x816A` | `0xB428` | — |
| 10 | `0x8192` | `0xB460` | — |
| 11 | `0x81D2` | `0xB4C0` | — |
| 12 | `0x81FA` | `0xB4F8` | — |
| 13 | `0x8222` | `0xB530` | — |
| 14 | `0x824A` | `0xB56C` | — |
| 15 | `0x826E` | `0xB5A8` | — |
| 16 | `0x8292` | `0xB5E4` | — |
| 17 | `0x82CA` | `0xB644` | — |
| 18 | `0x82EC` | `0xB67C` | — |
| 19 | `0x830E` | `0xB6B4` | — |
| 20 | `0x8332` | `0xB6F0` | — |
| 21 | `0x836A` | `0xB750` | — |
| 22 | `0x83A2` | `0xB7B0` | — |
| 23 | `0x83C4` | `0xB7E8` | — |
| 24 | `0x83E6` | `0xB820` | — |
| 25 | `0x841E` | `0xB880` | — |
| 26 | `0x8440` | `0xB8B8` | — |
| 27 | `0x8462` | `0xB8F0` | — |
| 28 | `0x8486` | `0xB92C` | — |

The first two call pairs are already attributed and remain closed:

- Pair 1: V7 `0x7FD8` / V6 `0xB1DC` registers `ctype_c`; its passed ID pointer resolves to `std::time_put<char>::id` (`0x505E0` / `0x715E0`), not public `std::ctype<char>::id`.
- Pair 2: V7 `0x8000` / V6 `0xB218` registers `codecvt_c` under the exact `codecvt<char>::id` (`0x4F410` / `0x70410`).

All 28 direct installer calls now have paired ARMv6/ARMv7 object and ID attribution. The historical detailed note for pair3 has been corrected: raw row3 (`0x8040 / 0xB278`) is `numpunct_c` under `numpunct<char>::id`; raw row4 (`0x8072 / 0xB2BC`) is `num_get_c` under `num_get<char>::id`. The earlier raw-row omission shifted historical detailed labels from pair4 onward by one relative to raw census ordinals; those established labels are retained, and the raw row4 attribution is kept as a separately named entry. The census itself does not show a registration under public `std::ctype<char>::id`.


## Exact `_Impl` facet-install pair 3 — `numpunct_c` under `numpunct<char>::id` (2026-12-28)

The third direct `_Impl::_M_install_facet` call in the exact iPhoneOS 4.3 `_Impl::_Impl(unsigned long)` C2 body registers static anonymous-namespace `numpunct_c` under the exact public `std::numpunct<char>::id`. Its immediately preceding call is the real `std::numpunct<char>` C2 constructor; the earlier note had mistakenly consumed the next call's `num_get_c` object/ID data.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| C2 constructor call site | `0x802C → 0x1D4B4` | `0xB25C → 0x2A548` |
| Exact constructor nlist symbol | `std::numpunct<char>::numpunct(__numpunct_cache<char>*,unsigned long)` | same |
| Constructor `r0`: static facet object | `0x4E5BC` | `0x6F5BC` |
| Constructor `r1`: saved cache pointer | `[sp+0x54]` | `[sp+0x54]` |
| Constructor `r2`: scalar | `1` | `1` |
| C2-installed vtable slot → vtable symbol | `0x4B030 → 0x4C860` | `0x6C030 → 0x6D860` |
| Derived vptr written into object | `0x4C868` | `0x6D868` |
| Installer call site | `0x8040 → 0x758C` | `0xB278 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: effective non-lazy ID pointer slot | `0x4B3AC` | `0x6C3AC` |
| ID pointer loaded from slot | `0x505D0` | `0x715D0` |
| Exact nlist symbol at ID pointer | `std::numpunct<char>::id` | same |
| `r2`: static facet object | `0x4E5BC` | `0x6F5BC` |
| Exact nlist symbol at facet object | anonymous-namespace `numpunct_c` | same |

### Caller literal and constructor evidence

- ARMv7: literal `0x85B8=0x46596` plus the `add r1,pc` at `0x8022` (PC `0x8026`) resolves the object at `0x4E5BC`. That pointer is preserved at `[sp+0x34]`, passed as C2 `r0`, and later reused as installer `r2`. C2 is called at `0x802C`; the saved cache pointer is `r1=[sp+0x54]`, and `r2=1`. The ID literal `0x85BC=0x43370` plus `add r1,pc` at `0x8038` (PC `0x803C`) resolves slot `0x4B3AC`, which loads `0x505D0`.
- ARMv6: literal `0xBACC=0x6436C` plus `add r3,pc,r3` at `0xB248` (ARM PC `0xB250`) resolves object `0x6F5BC`, saved at `[sp+0x34]` and passed to C2 as `r0`. C2 call is `0xB25C`, with cache pointer `r1=[sp+0x54]` and scalar `r2=1`. ID literal `0xBAD0=0x61130` plus `add r1,pc,r1` at `0xB274` (PC `0xB27C`) resolves slot `0x6C3AC`, which loads `0x715D0`.

### Constructor vtable evidence

- ARMv7 C2's derived-vtable sequence at `0x1D506–0x1D50E` uses literal `0x1D564=0x2DB24`; PC `0x1D50C` resolves non-lazy pointer slot `0x4B030`. Its value `0x4C860` has exact nlist symbol `__ZTVSt8numpunctIcE`; C2 adds 8 and writes derived vptr `0x4C868` into `numpunct_c`.
- ARMv6's paired sequence at `0x2A5C8–0x2A5D4` uses literal `0x2A648=0x41A5C`; PC `0x2A5D4` resolves slot `0x6C030`. Its value `0x6D860` resolves to the same exact `__ZTVSt8numpunctIcE` symbol; C2 adds 8 and writes `0x6D868`.

The exact nlist names agree in both slices: object `__ZN12_GLOBAL__N_110numpunct_cE`, constructor `__ZNSt8numpunctIcEC2EPSt16__numpunct_cacheIcEm`, ID `__ZNSt8numpunctIcE2idE`, and vtable `__ZTVSt8numpunctIcE`. A separate helper call within the constructor setup is retained without assigning it an unverified semantic name.

**Confirmed boundary:** raw census row3 / historical pair3 is `numpunct_c` under `std::numpunct<char>::id`. The next direct call, raw census row4 at `0x8072 / 0xB2BC`, is a separate `num_get_c` installation documented below.

## Historical `_Impl` facet-install pair 4 (raw census ordinal5) — `num_put_c` under `num_put<char>::id` (2026-12-28)

The fifth direct `_Impl::_M_install_facet` call in raw census order (historical detailed pair4) registers static `num_put_c` under `std::num_put<char,ostreambuf_iterator<char>>::id` in both native slices.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Raw census ordinal5 / historical pair4 call site | `0x809A → 0x758C` | `0xB2F4 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: non-lazy ID pointer slot | `0x4B3DC` | `0x6C3DC` |
| ID pointer loaded from slot | `0x505D8` | `0x715D8` |
| Exact nlist symbol at ID pointer | `std::num_put<char,ostreambuf_iterator<char>>::id` | same |
| `r2`: static facet object | `0x4E5D0` | `0x6F5D0` |
| Exact nlist symbol at facet object | anonymous-namespace `num_put_c` | same |
| Vtable pointer slot → vtable symbol | `0x4B0DC → 0x4C678` | `0x6C0DC → 0x6D678` |
| Derived vtable pointer installed in object | `0x4C680` | `0x6D680` |

The caller builds the `num_put_c` object address in `r2`, initializes its facet reference word, installs the derived `num_put` vtable pointer (`vtable + 8`), and loads the ID through the exact non-lazy pointer slot before calling `_M_install_facet`. The vtable symbols independently resolve to `std::num_put<char,ostreambuf_iterator<char>>::vtable` in the exact dylib.

**Confirmed boundary:** historical pair4 (raw census ordinal5) is `num_put_c` under `num_put<char>::id`, not under the public ctype ID. It follows raw row4 (`num_get_c` / `num_get<char>::id`) and historical pair3 (`numpunct_c` / `numpunct<char>::id`).

## Exact `_Impl` facet-install pair 5 — `collate_c` under `collate<char>::id` (2026-12-28)

The fifth direct `_Impl::_M_install_facet` call in the exact iPhoneOS 4.3 `_Impl::_Impl(unsigned long)` C2 body registers the static anonymous-namespace `collate_c` object under `std::collate<char>::id` in both slices.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Fifth `_M_install_facet` call site | `0x80C2 → 0x758C` | `0xB330 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: non-lazy ID pointer slot | `0x4B410` | `0x6C410` |
| ID pointer loaded from slot | `0x505EC` | `0x715EC` |
| Exact nlist symbol at ID pointer | `std::collate<char>::id` | same |
| `r2`: static facet object | `0x4E5B0` | `0x6F5B0` |
| Exact nlist symbol at facet object | anonymous-namespace `collate_c` | same |
| preceding constructor call in C2 | `0x80AE → 0x1CA44` | `0xB314 → 0x29660` |

The constructor-call setup passes the address of `collate_c` in `r0` and the scalar value `1` in `r1`. The subsequent `_M_install_facet` call retrieves the public `std::collate<char>::id` through the paired non-lazy pointer slot and passes `collate_c` as the facet object.

**Confirmed boundary:** pair 5 is `collate_c` under `collate<char>::id`; this is neither the public ctype ID nor either of the preceding `num_get`/`num_put` registrations. The constructor symbol spelling for the preceding call is not assigned in this entry; its caller PC, target and arguments are retained exactly. Pairs 6–28 remain open.

## Exact `_Impl` facet-install pair 6 — `moneypunct_cf` under `moneypunct<char,false>::id` (2026-12-28)

The sixth direct `_Impl::_M_install_facet` call in the exact iPhoneOS 4.3 `_Impl::_Impl(unsigned long)` C2 body registers static `moneypunct_cf` under the exact `std::moneypunct<char,false>::id` object in both native slices.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Sixth `_M_install_facet` call site | `0x8102 → 0x758C` | `0xB390 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: non-lazy ID pointer slot | `0x4B3E8` | `0x6C3E8` |
| ID pointer loaded from slot | `0x505C0` | `0x715C0` |
| Exact nlist symbol at ID pointer | `std::moneypunct<char,false>::id` | same |
| `r2`: static facet object | `0x4E5F0` | `0x6F5F0` |
| Exact nlist symbol at facet object | anonymous-namespace `moneypunct_cf` | same |
| preceding constructor call in C2 | `0x80EE → 0x1DB64` | `0xB374 → 0x2AEA4` |

The constructor-call setup places the new static object in `r0`, loads a second pointer from the saved local at `[sp+0x58]` into `r1`, and sets `r2=1`. This entry records those actual arguments without assigning the second pointer a higher-level semantic name.

**Confirmed boundary:** pair 6 registers `moneypunct_cf` under `moneypunct<char,false>::id`; the ID is not `std::ctype<char>::id`. Pairs 7–28 remain open.

## Exact `_Impl` facet-install pair 7 — `moneypunct_ct` under `moneypunct<char,true>::id` (2026-12-28)

The seventh direct `_Impl::_M_install_facet` call in the exact iPhoneOS 4.3 `_Impl::_Impl(unsigned long)` C2 body registers static `moneypunct_ct` under the exact `std::moneypunct<char,true>::id` object in both native slices.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Seventh `_M_install_facet` call site | `0x8142 → 0x758C` | `0xB3F0 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: non-lazy ID pointer slot | `0x4B40C` | `0x6C40C` |
| ID pointer loaded from slot | `0x505C4` | `0x715C4` |
| Exact nlist symbol at ID pointer | `std::moneypunct<char,true>::id` | same |
| `r2`: static facet object | `0x4E5E4` | `0x6F5E4` |
| Exact nlist symbol at facet object | anonymous-namespace `moneypunct_ct` | same |
| preceding constructor call in C2 | `0x812E → 0x1D80C` | `0xB3D4 → 0x2A9F0` |

The constructor-call setup places `moneypunct_ct` in `r0`, loads a second pointer from the saved local at `[sp+0x5C]` into `r1`, and sets `r2=1`. This entry records the observed argument flow without assigning an unproven semantic name to the second pointer.

**Confirmed boundary:** pair 7 is `moneypunct_ct` under `moneypunct<char,true>::id`. Together with pair 6, both distinct `moneypunct<char, bool>` specializations are now attributed; neither uses the public ctype ID. Pairs 8–28 remain open.

## Exact `_Impl` facet-install pair 8 — `money_get_c` under `money_get<char>::id` (2026-12-28)

The eighth direct `_Impl::_M_install_facet` call in the exact iPhoneOS 4.3 `_Impl::_Impl(unsigned long)` C2 body registers static `money_get_c` under `std::money_get<char,istreambuf_iterator<char>>::id` in both native slices.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Eighth `_M_install_facet` call site | `0x816A → 0x758C` | `0xB428 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: non-lazy ID pointer slot | `0x4B494` | `0x6C494` |
| ID pointer loaded from slot | `0x505C8` | `0x715C8` |
| Exact nlist symbol at ID pointer | `std::money_get<char,istreambuf_iterator<char>>::id` | same |
| `r2`: static facet object | `0x4E5FC` | `0x6F5FC` |
| Exact nlist symbol at facet object | anonymous-namespace `money_get_c` | same |
| vtable pointer slot → vtable symbol | `0x4B3C8 → 0x4C720` | `0x6C3C8 → 0x6D720` |
| Derived vtable pointer installed in object | `0x4C728` | `0x6D728` |

The caller loads `money_get_c` into `r2`, initializes its facet reference word, and installs the `money_get<char,istreambuf_iterator<char>>` vtable pointer (`vtable + 8`). It obtains the ID through the exact non-lazy pointer slot before calling `_M_install_facet`.

**Confirmed boundary:** pair 8 is `money_get_c` under `money_get<char>::id`, with the matching class vtable in both slices. It is not `money_put_c`; that is a separate later registration candidate and must be attributed by its own call arguments. Pairs 9–28 remain open.

## Exact `_Impl` facet-install pair 9 — `money_put_c` under `money_put<char>::id` (2026-12-28)

The ninth direct `_Impl::_M_install_facet` call in the exact iPhoneOS 4.3 `_Impl::_Impl(unsigned long)` C2 body registers static `money_put_c` under `std::money_put<char,ostreambuf_iterator<char>>::id` in both native slices.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Ninth `_M_install_facet` call site | `0x8192 → 0x758C` | `0xB460 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: non-lazy ID pointer slot | `0x4B4A4` | `0x6C4A4` |
| ID pointer loaded from slot | `0x505CC` | `0x715CC` |
| Exact nlist symbol at ID pointer | `std::money_put<char,ostreambuf_iterator<char>>::id` | same |
| `r2`: static facet object | `0x4E604` | `0x6F604` |
| Exact nlist symbol at facet object | anonymous-namespace `money_put_c` | same |
| vtable pointer slot → vtable symbol | `0x4B398 → 0x4C708` | `0x6C398 → 0x6D708` |
| Derived vtable pointer installed in object | `0x4C710` | `0x6D710` |

The caller builds the `money_put_c` address in `r2`, initializes its facet reference word, and installs the `money_put<char,ostreambuf_iterator<char>>` vtable pointer (`vtable + 8`). The `r1` ID pointer is loaded from the matching non-lazy pointer slot immediately before the installer call.

**Confirmed boundary:** pair 9 is `money_put_c` under `money_put<char>::id`; it is distinct from pair 8 (`money_get_c` / `money_get<char>::id`). No public `ctype<char>::id` is involved in this pair. Pairs 10–28 remain open.

## Exact `_Impl` facet-install pair 10 — `timepunct_c` under `__timepunct<char>::id` (2026-12-28)

The tenth direct `_Impl::_M_install_facet` call in the exact iPhoneOS 4.3 `_Impl::_Impl(unsigned long)` C2 body registers static `timepunct_c` under the exact internal `std::__timepunct<char>::id` object in both native slices.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Tenth `_M_install_facet` call site | `0x81D2 → 0x758C` | `0xB4C0 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: non-lazy ID pointer slot | `0x4B418` | `0x6C418` |
| ID pointer loaded from slot | `0x505DC` | `0x715DC` |
| Exact nlist symbol at ID pointer | `std::__timepunct<char>::id` | same |
| `r2`: static facet object | `0x4E60C` | `0x6F60C` |
| Exact nlist symbol at facet object | anonymous-namespace `timepunct_c` | same |
| preceding constructor call in C2 | `0x81BE → 0x1D2EC` | `0xB4A4 → 0x2A2D8` |

The constructor-call setup passes the static `timepunct_c` address as `r0`, a previously saved pointer in `r1`, and scalar value `1` in `r2`. The subsequent install loads the exact `__timepunct<char>::id` symbol through the paired ID slot. The additional saved pointer's higher-level meaning is not assigned in this entry.

**Confirmed boundary:** pair 10 registers `timepunct_c` under the internal `std::__timepunct<char>::id`; it is not the public `time_get<char>::id`, `time_put<char>::id`, or `ctype<char>::id`. Pairs 11–28 remain open.

## Exact `_Impl` facet-install pair 11 — `time_get_c` under `time_get<char>::id` (2026-12-28)

The eleventh direct `_Impl::_M_install_facet` call in the exact iPhoneOS 4.3 `_Impl::_Impl(unsigned long)` C2 body registers static `time_get_c` under `std::time_get<char,istreambuf_iterator<char>>::id` in both native slices.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Eleventh `_M_install_facet` call site | `0x81FA → 0x758C` | `0xB4F8 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: non-lazy ID pointer slot | `0x4B474` | `0x6C474` |
| ID pointer loaded from slot | `0x505E4` | `0x715E4` |
| Exact nlist symbol at ID pointer | `std::time_get<char,istreambuf_iterator<char>>::id` | same |
| `r2`: static facet object | `0x4E620` | `0x6F620` |
| Exact nlist symbol at facet object | anonymous-namespace `time_get_c` | same |
| vtable pointer slot → vtable symbol | `0x4B478 → 0x4C628` | `0x6C478 → 0x6D628` |
| Derived vtable pointer installed in object | `0x4C630` | `0x6D630` |

The caller loads `time_get_c` into `r2`, installs the `time_get<char,istreambuf_iterator<char>>` vtable pointer (`vtable + 8`), and obtains the ID through the paired non-lazy pointer slot immediately before `_M_install_facet`.

**Confirmed boundary:** pair 11 is `time_get_c` under `time_get<char>::id`, with the matching class vtable in both slices. It is not the public ctype ID or the preceding `timepunct` ID. Pairs 12–28 remain open.

## Corrected `_Impl` facet-install pair 12 — `time_put_c` under `time_put<char>::id` (2026-12-28)

**Correction:** the previous pair-12 attribution to `messages_c` was shifted by one call. The `messages_c` object is constructed after call `0x8222`/`0xB530` and is installed at the *next* call `0x824A`/`0xB56C` (pair13). The correct pair12 object is the static `time_put_c` object, resolved from the actual `r2` at call `0x8222`/`0xB530`.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Twelfth `_M_install_facet` call site | `0x8222 → 0x758C` | `0xB530 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: non-lazy ID pointer slot | `0x4B490` | `0x6C490` |
| ID pointer loaded from slot | `0x505E0` | `0x715E0` |
| Exact nlist symbol at ID pointer | `std::time_put<char>::id` | same |
| `r2`: static facet object | `0x4E628` | `0x6F628` |
| Exact nlist symbol at facet object | anonymous-namespace `time_put_c` | same |
| Object address literal and PC-relative add | literal `0x8638`; add at `0x8206` | literal `0xBB4C`; add at `0xB508` |

The actual argument sources are `r2 = 0x4E628 / 0x6F628` (`time_put_c`) and `r1 = [0x4B490] / [0x6C490] = 0x505E0 / 0x715E0` (`time_put<char>::id`). The object has its vptr prepared immediately before the installer call; the pointer at `[sp+0x30]` is used as part of that object setup, but it is not the facet-object argument to `_M_install_facet`.

Pair1 also passes `ctype_c` under the same `std::time_put<char>::id` pointer. Pair12 is therefore a second, distinct facet object (`time_put_c`) passed under the same ID. This entry records the two native argument tuples; it does not assign a final table-owner/overwrite outcome beyond the already documented `_M_install_facet` implementation.

**Confirmed boundary:** pair12 is `time_put_c` under `time_put<char>::id`. The `messages_c` object and `messages<char>::id` belong to pair13 (`0x824A` / `0xB56C`) and are intentionally not counted as pair12 evidence here.


## Exact `_Impl` facet-install pair 13 — `messages_c` under `messages<char>::id` (2026-12-28)

The thirteenth direct `_Impl::_M_install_facet` call in the exact iPhoneOS 4.3 `_Impl::_Impl(unsigned long)` C2 body registers static `messages_c` under `std::messages<char>::id` in both native slices. This is the call immediately after construction of that static object and is distinct from pair12's `time_put_c` installation.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Thirteenth `_M_install_facet` call site | `0x824A → 0x758C` | `0xB56C → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: non-lazy ID pointer slot | `0x4B3F8` | `0x6C3F8` |
| ID pointer loaded from slot | `0x505E8` | `0x715E8` |
| Exact nlist symbol at ID pointer | `std::messages<char>::id` | same |
| `r2`: static facet object | `0x4E630` | `0x6F630` |
| Exact nlist symbol at facet object | anonymous-namespace `messages_c` | same |
| preceding constructor call in C2 | `0x8236 → 0x1CE18` | `0xB550 → 0x29BD0` |

The constructor-call setup computes the object address from the exact literal at V7 `0x8644` / V6 `0xBB58`, stores the pointer in `[sp+0x1C]`, and invokes the object constructor with argument `1`. The installer then reloads the same saved object pointer into `r2` and loads `messages<char>::id` through the corresponding non-lazy pointer slot.

**Confirmed boundary:** pair13 is `messages_c` under `std::messages<char>::id`. Pair12 is separately corrected to `time_put_c` under `std::time_put<char>::id`; the two calls are adjacent but distinct. Pairs 14–28 remain open.

## Exact `_Impl` facet-install pair 14 — `ctype_w` under `ctype<wchar_t>::id` (2026-12-28)

The fourteenth direct `_Impl::_M_install_facet` call in the exact iPhoneOS 4.3 `_Impl::_Impl(unsigned long)` C2 body registers the static anonymous-namespace `ctype_w` object under the distinct public `std::ctype<wchar_t>::id` in both native slices.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Fourteenth `_M_install_facet` call site | `0x826E → 0x758C` | `0xB5A8 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: non-lazy ID pointer slot | `0x4B400` | `0x6C400` |
| ID pointer loaded from slot | `0x4F41C` | `0x7041C` |
| Exact nlist symbol at ID pointer | `std::ctype<wchar_t>::id` | same |
| `r2`: static facet object | `0x4E640` | `0x6F640` |
| Exact nlist symbol at facet object | anonymous-namespace `ctype_w` | same |
| preceding constructor call in C2 | `0x825C → 0x46A4` | `0xB58C → 0x5AD4` |

The constructor-call setup computes the `ctype_w` object address from the paired PC-relative literal, passes the object in `r0`, and supplies scalar argument `1` in `r1`. The subsequent `_M_install_facet` call loads `std::ctype<wchar_t>::id` through the corresponding non-lazy pointer slot.

**Confirmed boundary:** pair14 registers `ctype_w` under `ctype<wchar_t>::id`, not under the public narrow-character `std::ctype<char>::id` (`0x4F418` / `0x70418`). This is the first attributed wide-character ctype registration in the current constructor census. Pairs 15–28 remain open.

## Exact `_Impl` facet-install pair 15 — `codecvt_w` under `codecvt<wchar_t>::id` (2026-12-28)

The fifteenth direct `_Impl::_M_install_facet` call in the exact iPhoneOS 4.3 `_Impl::_Impl(unsigned long)` C2 body registers static `codecvt_w` under the exact `std::codecvt<wchar_t,wchar_t,mbstate_t>::id` in both native slices.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Fifteenth `_M_install_facet` call site | `0x8292 → 0x758C` | `0xB5E4 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: non-lazy ID pointer slot | `0x4B388` | `0x6C388` |
| ID pointer loaded from slot | `0x4F414` | `0x70414` |
| Exact nlist symbol at ID pointer | `std::codecvt<wchar_t,wchar_t,mbstate_t>::id` | same |
| `r2`: static facet object | `0x4EB78` | `0x6FB78` |
| Exact nlist symbol at facet object | anonymous-namespace `codecvt_w` | same |
| preceding constructor call in C2 | `0x8280 → 0x2D3C` | `0xB5C8 → 0x3568` |

The constructor-call setup computes the object address from the paired PC-relative literal, passes the new object in `r0`, and supplies scalar argument `1` in `r1`. The subsequent `_M_install_facet` call reloads that object from `[sp+0x14]` into `r2` and loads the wide `codecvt` ID through the paired slot.

**Confirmed boundary:** pair15 installs the wide-character `codecvt_w` under `codecvt<wchar_t>::id`. It is distinct from pair2's narrow `codecvt_c` under `codecvt<char>::id`. Pairs 16–28 remain open.

## Exact `_Impl` facet-install pair 16 — `numpunct_w` under `numpunct<wchar_t>::id` (2026-12-28)

The sixteenth direct `_Impl::_M_install_facet` call in the exact iPhoneOS 4.3 `_Impl::_Impl(unsigned long)` C2 body registers static `numpunct_w` under `std::numpunct<wchar_t>::id` in both native slices.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Sixteenth `_M_install_facet` call site | `0x82CA → 0x758C` | `0xB644 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: non-lazy ID pointer slot | `0x4B3F0` | `0x6C3F0` |
| ID pointer loaded from slot | `0x50670` | `0x71670` |
| Exact nlist symbol at ID pointer | `std::numpunct<wchar_t>::id` | same |
| `r2`: static facet object | `0x4EB5C` | `0x6FB5C` |
| Exact nlist symbol at facet object | anonymous-namespace `numpunct_w` | same |
| preceding constructor call in C2 | `0x82B8 → 0x32FEC` | `0xB628 → 0x4A780` |

The constructor-call setup places `numpunct_w` in `r0` and supplies the existing locale-related pointer saved at `[sp+0x60]` in `r1`; the call at V7 `0x82B8` / V6 `0xB628` returns before the installer reloads the same static object into `r2`. The exact meaning of the saved second pointer is not renamed here.

**Confirmed boundary:** pair16 registers the wide-character `numpunct_w` under `numpunct<wchar_t>::id`; it does not use or populate the narrow `numpunct<char>::id`. Pairs 17–28 remain open.

## Exact `_Impl` facet-install pair 17 — `num_get_w` under `num_get<wchar_t>::id` (2026-12-28)

The seventeenth direct `_Impl::_M_install_facet` call in the exact iPhoneOS 4.3 `_Impl::_Impl(unsigned long)` C2 body registers static `num_get_w` under `std::num_get<wchar_t,istreambuf_iterator<wchar_t>>::id` in both native slices.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Seventeenth `_M_install_facet` call site | `0x82EC → 0x758C` | `0xB67C → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: non-lazy ID pointer slot | `0x4B4B4` | `0x6C4B4` |
| ID pointer loaded from slot | `0x50674` | `0x71674` |
| Exact nlist symbol at ID pointer | `std::num_get<wchar_t,istreambuf_iterator<wchar_t>>::id` | same |
| `r2`: static facet object | `0x4EB68` | `0x6FB68` |
| Exact nlist symbol at facet object | anonymous-namespace `num_get_w` | same |

The actual installer arguments resolve independently from the paired PC-relative object literal (`0x866C` V7 / `0xBB80` V6) and ID slot (`0x4B4B4` V7 / `0x6C4B4` V6). This entry records the observed object and ID; the object's earlier constructor/lifecycle edge is not assigned without a separate call-path proof.

**Confirmed boundary:** pair17 is the wide-character `num_get_w` under `num_get<wchar_t>::id`, the wide counterpart to raw census row4's narrow `num_get_c` under `num_get<char>::id`. At the time of this historical checkpoint, pairs18–28 remained open; subsequent checkpoints in this file attribute the full tail.

## Exact `_Impl` facet-install pair 18 — `num_put_w` under `num_put<wchar_t>::id` (2026-12-28)

The eighteenth direct `_Impl::_M_install_facet` call in the exact iPhoneOS 4.3 `_Impl::_Impl(unsigned long)` C2 body registers static `num_put_w` under `std::num_put<wchar_t,ostreambuf_iterator<wchar_t>>::id` in both native slices.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Eighteenth `_M_install_facet` call site | `0x830E → 0x758C` | `0xB6B4 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: non-lazy ID pointer slot | `0x4B3E0` | `0x6C3E0` |
| ID pointer loaded from slot | `0x50678` | `0x71678` |
| Exact nlist symbol at ID pointer | `std::num_put<wchar_t,ostreambuf_iterator<wchar_t>>::id` | same |
| `r2`: static facet object | `0x4EB70` | `0x6FB70` |
| Exact nlist symbol at facet object | anonymous-namespace `num_put_w` | same |

The object and ID are resolved from the paired PC-relative object literal (`0x8678` V7 / `0xBB8C` V6) and ID slot (`0x4B3E0` V7 / `0x6C3E0` V6). This call's argument mapping is directly visible at the installer; no constructor/lifecycle edge is inferred here.

**Confirmed boundary:** pair18 is `num_put_w` under `num_put<wchar_t>::id`, distinct from pair4's narrow `num_put_c` under `num_put<char>::id`. Pairs 19–28 remain open.

## Exact `_Impl` facet-install pair 19 — `collate_w` under `collate<wchar_t>::id` (2026-12-28)

The nineteenth direct `_Impl::_M_install_facet` call in the exact iPhoneOS 4.3 `_Impl::_Impl(unsigned long)` C2 body registers static `collate_w` under `std::collate<wchar_t>::id` in both native slices.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Nineteenth `_M_install_facet` call site | `0x8332 → 0x758C` | `0xB6F0 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: non-lazy ID pointer slot | `0x4B3EC` | `0x6C3EC` |
| ID pointer loaded from slot | `0x5068C` | `0x7168C` |
| Exact nlist symbol at ID pointer | `std::collate<wchar_t>::id` | same |
| `r2`: static facet object | `0x4EB50` | `0x6FB50` |
| Exact nlist symbol at facet object | anonymous-namespace `collate_w` | same |
| preceding constructor call in C2 | `0x8320 → 0x3257C` | `0xB6D4 → 0x49898` |

The constructor-call setup computes the object address from the paired PC-relative literal, stores it at `[sp+0x0C]`, and invokes the object constructor with scalar argument `1`. The installer then reloads the same saved object pointer into `r2` and loads `collate<wchar_t>::id` through the paired ID slot.

**Confirmed boundary:** pair19 is the wide-character `collate_w` under `collate<wchar_t>::id`, distinct from pair5's narrow `collate_c` under `collate<char>::id`. Pairs 20–28 remain open.

## Exact `_Impl` facet-install pair 20 — `moneypunct_wf` under `moneypunct<wchar_t,false>::id` (2026-12-28)

The twentieth direct `_Impl::_M_install_facet` call in the exact iPhoneOS 4.3 `_Impl::_Impl(unsigned long)` C2 body registers static `moneypunct_wf` under `std::moneypunct<wchar_t,false>::id` in both native slices.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Twentieth `_M_install_facet` call site | `0x836A → 0x758C` | `0xB750 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: non-lazy ID pointer slot | `0x4B3A8` | `0x6C3A8` |
| ID pointer loaded from slot | `0x50660` | `0x71660` |
| Exact nlist symbol at ID pointer | `std::moneypunct<wchar_t,false>::id` | same |
| `r2`: static facet object | `0x4EB90` | `0x6FB90` |
| Exact nlist symbol at facet object | anonymous-namespace `moneypunct_wf` | same |
| preceding constructor call in C2 | `0x8358 → 0x3369C` | `0xB734 → 0x4B0DC` |

The constructor-call setup computes the object address from the paired PC-relative literal, stores it at `[sp+0x08]`, and invokes the constructor with the previously saved pointer at `[sp+0x64]` plus scalar argument `1`. The installer then reloads the same saved object into `r2` and loads the wide false-specialization ID through its non-lazy pointer slot.

**Confirmed boundary:** pair20 is the wide false-specialization `moneypunct_wf` under `moneypunct<wchar_t,false>::id`, distinct from pair6's narrow `moneypunct_cf` under `moneypunct<char,false>::id`. Pairs 21–28 remain open.

## Exact `_Impl` facet-install pair 21 — `moneypunct_wt` under `moneypunct<wchar_t,true>::id` (2026-12-28)

The twenty-first direct `_Impl::_M_install_facet` call in the exact iPhoneOS 4.3 `_Impl::_Impl(unsigned long)` C2 body registers static `moneypunct_wt` under `std::moneypunct<wchar_t,true>::id` in both native slices.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Twenty-first `_M_install_facet` call site | `0x83A2 → 0x758C` | `0xB7B0 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: non-lazy ID pointer slot | `0x4B3C0` | `0x6C3C0` |
| ID pointer loaded from slot | `0x50664` | `0x71664` |
| Exact nlist symbol at ID pointer | `std::moneypunct<wchar_t,true>::id` | same |
| `r2`: static facet object | `0x4EB84` | `0x6FB84` |
| Exact nlist symbol at facet object | anonymous-namespace `moneypunct_wt` | same |
| preceding constructor call in C2 | `0x8390 → 0x33344` | `0xB794 → 0x4AC28` |

The constructor-call setup computes the object address from the paired PC-relative literal, stores it at `[sp+0x04]`, and invokes the constructor with the previously saved pointer at `[sp+0x68]` plus scalar argument `1`. The installer then reloads the same saved object pointer into `r2` and loads the wide true-specialization ID through its non-lazy slot.

**Confirmed boundary:** pair21 is `moneypunct_wt` under `moneypunct<wchar_t,true>::id`, distinct from pair7's narrow `moneypunct_ct` under `moneypunct<char,true>::id`. Together with pair20, both wide `moneypunct<wchar_t,bool>` specializations are now attributed. Pairs 22–28 remain open.

## Exact `_Impl` facet-install pair 22 — `money_get_w` under `money_get<wchar_t>::id` (2026-12-28)

The twenty-second direct `_Impl::_M_install_facet` call in the exact iPhoneOS 4.3 `_Impl::_Impl(unsigned long)` C2 body registers static `money_get_w` under `std::money_get<wchar_t,istreambuf_iterator<wchar_t>>::id` in both native slices.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Twenty-second `_M_install_facet` call site | `0x83C4 → 0x758C` | `0xB7E8 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: effective non-lazy ID pointer slot | `0x4B414` | `0x6C414` |
| ID pointer loaded from slot | `0x50668` | `0x71668` |
| Exact nlist symbol at ID pointer | `std::money_get<wchar_t,istreambuf_iterator<wchar_t>>::id` | same |
| `r2`: static facet object | `0x4EB9C` | `0x6FB9C` |
| Exact nlist symbol at facet object | anonymous-namespace `money_get_w` | same |

### Non-obvious ID-slot address calculation

- ARMv7 loads literal `0x43056` at `0x83B4`, then `add r1,pc` at `0x83BA` uses aligned Thumb PC `0x83BE`, producing effective ID slot `0x4B414`. The next `ldr r1,[r1]` loads `0x50668` from the `__nl_symbol_ptr` entry.
- ARMv6 loads literal `0x60C28` at `0xB7D0`, then `ldr r1,[pc,r1]` at `0xB7E4` uses PC `0xB7EC`, producing effective ID slot `0x6C414`. This `__nl_symbol_ptr` entry loads `0x71668`.

The first literal is therefore a PC-relative displacement, not the final address of the ID object. Reading it as an absolute pointer would incorrectly land in `__text` and misclassify the value. The resolved slot and the exact `std::money_get<wchar_t,...>::id` nlist symbol match across ARMv7 and ARMv6.

**Confirmed boundary:** pair22 is `money_get_w` under `money_get<wchar_t>::id`, the wide counterpart to pair8's `money_get_c`. Pairs 23–28 remain open. No earlier constructor/lifecycle edge is assigned here.

## Exact `_Impl` facet-install pair 23 — `money_put_w` under `money_put<wchar_t>::id` (2026-12-28)

The twenty-third direct `_Impl::_M_install_facet` call in the exact iPhoneOS 4.3 `_Impl::_Impl(unsigned long)` C2 body registers static `money_put_w` under `std::money_put<wchar_t,ostreambuf_iterator<wchar_t>>::id` in both native slices.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Twenty-third `_M_install_facet` call site | `0x83E6 → 0x758C` | `0xB820 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: effective non-lazy ID pointer slot | `0x4B4AC` | `0x6C4AC` |
| ID pointer loaded from slot | `0x5066C` | `0x7166C` |
| Exact nlist symbol at ID pointer | `std::money_put<wchar_t,ostreambuf_iterator<wchar_t>>::id` | same |
| `r2`: static facet object | `0x4EBA4` | `0x6FBA4` |
| Exact nlist symbol at facet object | anonymous-namespace `money_put_w` | same |
| vtable pointer slot → vtable symbol | `0x4B4A0 → 0x4D250` | `0x6C4A0 → 0x6E250` |

### Paired literal arithmetic

- ARMv7: object literal at `0x86B8` contains `0x467D2`; `add r2,pc` at `0x83CE` uses Thumb PC `0x83D2`, giving `r2=0x4EBA4`. Vtable literal `0x86BC` contains `0x430C4`; `add r3,pc` at `0x83D8` uses PC `0x83DC`, giving vtable slot `0x4B4A0`. ID literal `0x86C0` contains `0x430CC`; `add r1,pc` at `0x83DC` uses PC `0x83E0`, giving ID slot `0x4B4AC`.
- ARMv6: object literal at `0xBBCC` contains `0x643A4`; `add r2,pc` at `0xB7F8` uses PC `0xB800`, giving `r2=0x6FBA4`. Vtable literal `0xBBD0` contains `0x60C8C`; `ldr r3,[pc,r3]` at `0xB80C` uses PC `0xB814`, giving vtable slot `0x6C4A0`. ID literal `0xBBD4` contains `0x60C88`; `ldr r1,[pc,r1]` at `0xB81C` uses PC `0xB824`, giving ID slot `0x6C4AC`.

Both vtable slots are `__nl_symbol_ptr` entries to the matching `std::money_put<wchar_t,ostreambuf_iterator<wchar_t>>` vtable; both ID slots are `__nl_symbol_ptr` entries to the matching `money_put<wchar_t>::id` symbol.

**Confirmed boundary:** pair23 is `money_put_w` under `money_put<wchar_t>::id`, the wide counterpart to pair9's narrow `money_put_c`. Pairs 24–28 remain open. No earlier constructor/lifecycle edge is asserted here.

## Exact `_Impl` facet-install pair 24 — `timepunct_w` under `__timepunct<wchar_t>::id` (2026-12-28)

The twenty-fourth direct `_Impl::_M_install_facet` call in the exact iPhoneOS 4.3 `_Impl::_Impl(unsigned long)` C2 body registers static `timepunct_w` under the exact internal `std::__timepunct<wchar_t>::id` in both native slices.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Twenty-fourth `_M_install_facet` call site | `0x841E → 0x758C` | `0xB880 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: effective non-lazy ID pointer slot | `0x4B3BC` | `0x6C3BC` |
| ID pointer loaded from slot | `0x5067C` | `0x7167C` |
| Exact nlist symbol at ID pointer | `std::__timepunct<wchar_t>::id` | same |
| `r2`: static facet object | `0x4EBAC` | `0x6FBAC` |
| Exact nlist symbol at facet object | anonymous-namespace `timepunct_w` | same |
| preceding constructor call in C2 | `0x840C → 0x32E24` | `0xB864 → 0x4A510` |

The constructor setup computes the object address from its paired PC-relative literal, stores it at `[sp]`, invokes the object's constructor with the previously saved pointer at `[sp+0x50]` and scalar argument `1`, then the installer reloads the same object pointer into `r2`. The ID is independently resolved through the paired `__nl_symbol_ptr` slot.

**Confirmed boundary:** pair24 installs `timepunct_w` under the internal wide `__timepunct<wchar_t>::id`, distinct from pair10's narrow `timepunct_c` / `__timepunct<char>::id`. Pairs 25–28 remain open.


## Exact `_Impl` facet-install pair 25 — `time_get_w` under `time_get<wchar_t>::id` (2026-12-28)

The next installer selected by the current handoff, V7 `0x8440` / V6 `0xB8B8`, passes the anonymous-namespace static `time_get_w` object under the exact `std::time_get<wchar_t,istreambuf_iterator<wchar_t>>::id` in both slices. This is a direct attribution from the object, ID and vtable pointer chains in the exact pinned iPhoneOS 4.3 SDK dylib, not an inference from facet order.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Installer call site | `0x8440 → 0x758C` | `0xB8B8 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: effective non-lazy ID pointer slot | `0x4B3B4` | `0x6C3B4` |
| ID pointer loaded from slot | `0x50684` | `0x71684` |
| Exact nlist symbol at ID pointer | `std::time_get<wchar_t,istreambuf_iterator<wchar_t>>::id` | same |
| `r2`: static facet object | `0x4EBC0` | `0x6FBC0` |
| Exact nlist symbol at facet object | anonymous-namespace `time_get_w` | same |
| vtable pointer slot → vtable symbol | `0x4B488 → 0x4D170` | `0x6C488 → 0x6E170` |
| derived vptr written into object | `0x4D178` | `0x6E178` |

### Paired literal and PC arithmetic

- ARMv7: the object displacement literal at `0x86D4` is `0x46794`; `add r2,pc` at `0x8428` uses Thumb PC `0x842C`, giving object `0x4EBC0`. The vtable displacement at `0x86D8` is `0x43052`; `add r3,pc` at `0x8432` uses PC `0x8436`, giving slot `0x4B488`, whose `__nl_symbol_ptr` value is `0x4D170`. The ID displacement at `0x86DC` is `0x42F7A`; `add r1,pc` at `0x8436` uses PC `0x843A`, giving ID slot `0x4B3B4`, which loads `0x50684`.
- ARMv6: the object literal at `0xBBE8` is `0x64328`; the `add r2,pc,r2` at `0xB890` uses PC `0xB898`, giving object `0x6FBC0`. The vtable literal at `0xBBEC` is `0x60BDC`; the indexed load at `0xB8A4` uses PC `0xB8AC`, giving slot `0x6C488`, whose `__nl_symbol_ptr` value is `0x6E170`. The ID literal at `0xBBF0` is `0x60AF8`; the indexed load at `0xB8B4` uses PC `0xB8BC`, giving ID slot `0x6C3B4`, which loads `0x71684`.

The exact nlist names independently agree across slices: object `__ZN12_GLOBAL__N_110time_get_wE`, vtable `__ZTVSt8time_getIwSt19istreambuf_iteratorIwSt11char_traitsIwEEE`, and ID `__ZNSt8time_getIwSt19istreambuf_iteratorIwSt11char_traitsIwEEE2idE`.

### Object setup boundary

No separate `time_get_w` constructor call appears in the immediately preceding setup. Instead, both slices copy the value saved at `[sp+0x30]` into object offset `+0`, write scalar `1` at offset `+4`, then replace offset `+0` with the derived vptr (`vtable+8`) before calling `_M_install_facet`. The transient `[sp+0x30]` value is left unnamed; no higher-level meaning or constructor lifecycle is inferred from this sequence.

**Confirmed boundary:** handoff-labelled pair25 is `time_get_w` under `std::time_get<wchar_t,istreambuf_iterator<wchar_t>>::id` in both ARM slices. In the 28-call census table above, this address is raw installer ordinal 26. The next contiguous installers are `0x8462 / 0xB8F0` and `0x8486 / 0xB92C`.

## Facet-install census numbering discrepancy — omitted raw call 4 (2026-12-28)

A direct disassembly check showed that census row4, V7 `0x8072` / V6 `0xB2BC`, is a direct `BL` to `_M_install_facet`. It is now attributed in the raw-row section below as `num_get_c` under `std::num_get<char,istreambuf_iterator<char>>::id`. The correction also exposed that the previous detailed pair3 note had mistakenly used row4's `num_get_c` object/ID data: actual raw row3 (`0x8040 / 0xB278`) is `numpunct_c` under `std::numpunct<char>::id`. The historical detailed pair4 at `0x809A / 0xB2F4` is raw census row5. Therefore historical detailed-pair labels from pair4 onward remain one lower than raw installer ordinals.

Do not silently renumber the already independently documented entries. All 28 direct installer rows are now attributed with paired ARMv6/ARMv7 object and ID evidence; the separate raw-row4 entry preserves the original census ordinal and resolves the historical gap.


## Exact `_Impl` facet-install pair 26 — `time_put_w` under `time_put<wchar_t>::id` (2026-12-28)

The next contiguous installer after pair25, V7 `0x8462` / V6 `0xB8F0`, passes the anonymous-namespace static `time_put_w` object under `std::time_put<wchar_t,ostreambuf_iterator<wchar_t>>::id` in both slices. Object, ID and vtable are resolved from the exact pinned iPhoneOS 4.3 dylib's pointer slots and nlist symbols.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Installer call site | `0x8462 → 0x758C` | `0xB8F0 → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: effective non-lazy ID pointer slot | `0x4B49C` | `0x6C49C` |
| ID pointer loaded from slot | `0x50680` | `0x71680` |
| Exact nlist symbol at ID pointer | `std::time_put<wchar_t,ostreambuf_iterator<wchar_t>>::id` | same |
| `r2`: static facet object | `0x4EBC8` | `0x6FBC8` |
| Exact nlist symbol at facet object | anonymous-namespace `time_put_w` | same |
| vtable pointer slot → vtable symbol | `0x4B4A8 → 0x4D1AC` | `0x6C4A8 → 0x6E1AC` |
| derived vptr written into object | `0x4D1B4` | `0x6E1B4` |

### Paired literal and PC arithmetic

- ARMv7: object displacement literal at `0x86E0` is `0x4677A`; `add r2,pc` at `0x844A` uses Thumb PC `0x844E`, giving `r2=0x4EBC8`. Vtable displacement literal at `0x86E4` is `0x43050`; `add r3,pc` at `0x8454` uses PC `0x8458`, giving vtable slot `0x4B4A8`, whose `__nl_symbol_ptr` value is `0x4D1AC`. ID displacement literal at `0x86E8` is `0x43040`; `add r1,pc` at `0x8458` uses PC `0x845C`, giving ID slot `0x4B49C`, which loads `0x50680`.
- ARMv6: object literal at `0xBBF4` is `0x642F8`; `add r2,pc,r2` at `0xB8C8` uses ARM PC `0xB8D0`, giving `r2=0x6FBC8`. Vtable literal at `0xBBF8` is `0x60BC4`; indexed load at `0xB8DC` uses PC `0xB8E4`, giving vtable slot `0x6C4A8`, whose `__nl_symbol_ptr` value is `0x6E1AC`. ID literal at `0xBBFC` is `0x60BA8`; indexed load at `0xB8EC` uses PC `0xB8F4`, giving ID slot `0x6C49C`, which loads `0x71680`. Note the ARMv6 ID-slot PC is `0xB8F4`, not `0xB8F0`; the latter is the installer call itself.

The exact nlist names agree in both slices: object `__ZN12_GLOBAL__N_110time_put_wE`, vtable `__ZTVSt8time_putIwSt19ostreambuf_iteratorIwSt11char_traitsIwEEE`, and ID `__ZNSt8time_putIwSt19ostreambuf_iteratorIwSt11char_traitsIwEEE2idE`.

### Object setup boundary

No separate `time_put_w` constructor call appears in the immediate setup. Both slices copy the value saved at `[sp+0x30]` into object offset `+0`, write scalar `1` at offset `+4`, then replace offset `+0` with the derived vptr (`vtable+8`) before calling `_M_install_facet`. The transient saved pointer remains unnamed; no higher-level meaning or constructor lifecycle is inferred.

**Confirmed boundary:** handoff-labelled pair26 is `time_put_w` under `std::time_put<wchar_t,ostreambuf_iterator<wchar_t>>::id` in both ARM slices. In the 28-call census this is raw installer ordinal27. The next and final contiguous census call is `0x8486 / 0xB92C`.


## Exact `_Impl` facet-install pair 27 — `messages_w` under `messages<wchar_t>::id` (2026-12-28)

The final contiguous installer in the constructor census, V7 `0x8486` / V6 `0xB92C`, registers the anonymous-namespace static object `messages_w` under `std::messages<wchar_t>::id` in both slices. Unlike pairs25–26, this object is explicitly constructed immediately before the installer call.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `messages<wchar_t>` C1 constructor call | `0x8474 → 0x32950` | `0xB910 → 0x49E08` |
| C1 constructor exact nlist symbol | `std::messages<wchar_t>::messages(unsigned long)` | same |
| C1 → C2 transition | `0x32954 → 0x327C8` | `0x49E08 → 0x49BD0` |
| C2 constructor exact nlist symbol | `std::messages<wchar_t>::messages(unsigned long)` | same |
| C2-installed vtable slot → vtable symbol | `0x4B210 → 0x4D2E8` | `0x6C210 → 0x6E2E8` |
| C2-derived vptr written into object | `0x4D2F0` | `0x6E2F0` |
| Installer call site | `0x8486 → 0x758C` | `0xB92C → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: effective non-lazy ID pointer slot | `0x4B38C` | `0x6C38C` |
| ID pointer loaded from slot | `0x50688` | `0x71688` |
| Exact nlist symbol at ID pointer | `std::messages<wchar_t>::id` | same |
| `r2`: constructed static facet object | `0x4EBD0` | `0x6FBD0` |
| Exact nlist symbol at facet object | anonymous-namespace `messages_w` | same |

### Caller argument derivation

- ARMv7: object-address literal at `0x86EC` is `0x46760`; the `add r1,pc` at `0x846C` uses Thumb PC `0x8470`, yielding `messages_w=0x4EBD0`. The caller sets `r1=1` and calls C1 at `0x8474`. After construction, the ID displacement literal at `0x86F0` is `0x42F0A`; `add r1,pc` at `0x847E` uses PC `0x8482`, yielding ID slot `0x4B38C`, which loads `0x50688`. The object pointer saved at `[sp+0x6C]` is then passed as `r2` at installer call `0x8486`.
- ARMv6: object-address literal at `0xBC00` is `0x642C8`; `add r3,pc,r3` at `0xB900` uses ARM PC `0xB908`, yielding `messages_w=0x6FBD0`. The caller sets `r1=1` and calls C1 at `0xB910`. ID displacement literal at `0xBC04` is `0x60A60`; `ldr r1,[pc,r1]` at `0xB924` uses PC `0xB92C`, yielding ID slot `0x6C38C`, which loads `0x71688`. The constructed object pointer saved at `[sp+0x6C]` is passed as `r2` at installer call `0xB92C`.

### Constructor/vtable evidence

- The C1 entry points are exact nlist symbols `__ZNSt8messagesIwEC1Em` at V7 `0x32950` and V6 `0x49E08`. V7 C1 is a wrapper that BLs C2 at `0x327C8`; V6 C1 branches to C2 at `0x49BD0`. Those C2 entry points resolve to `__ZNSt8messagesIwEC2Em`.
- In C2, the incoming object pointer is saved and subsequently used as the destination of the final vptr store. The vtable load at V7 `0x32816–0x3281E` resolves literal `0x32870=0x189F4` with PC `0x3281C` to non-lazy pointer slot `0x4B210`; its value is `0x4D2E8`, exact nlist `__ZTVSt8messagesIwE`. C2 adds 8 and writes derived vptr `0x4D2F0` to the object.
- The paired V6 C2 sequence at `0x49C48–0x49C54` resolves literal `0x49CC4=0x225BC` with PC `0x49C54` to slot `0x6C210`; its value is `0x6E2E8`, the same exact `__ZTVSt8messagesIwE` symbol in the V6 slice. C2 adds 8 and writes `0x6E2F0`.
- C2 also executes a preceding helper call at V7 `0x327FA → 0x44B3C` / V6 `0x49C1C → 0x65B3C`; this trace does not assign that helper a higher-level name. The final messages vtable and exact C2 nlist symbol establish the facet class independently.

The exact nlist names agree in both slices: object `__ZN12_GLOBAL__N_110messages_wE`, ID `__ZNSt8messagesIwE2idE`, constructor C1/C2 `__ZNSt8messagesIwEC1Em` / `__ZNSt8messagesIwEC2Em`, and vtable `__ZTVSt8messagesIwE`.

**Confirmed boundary:** handoff-labelled pair27 is a fully constructed `messages_w` facet registered under `std::messages<wchar_t>::id` in both ARM slices. This is raw installer ordinal28 and closes the final contiguous call in the 28-call census. The formerly omitted raw row4 is now attributed separately below as `num_get_c`; all 28 census calls are closed without silently renumbering historical detailed pair labels.


## Omitted raw census row4 — `num_get_c` under `num_get<char>::id` (2026-12-28)

The previously omitted fourth direct installer, V7 `0x8072` / V6 `0xB2BC`, registers the static anonymous-namespace `num_get_c` object under `std::num_get<char,istreambuf_iterator<char>>::id`. This is not a duplicate of historical pair3: pair3 is `numpunct_c` under `numpunct<char>::id`; the adjacent call here is a distinct object, ID and vtable.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Installer call site | `0x8072 → 0x758C` | `0xB2BC → 0xA14C` |
| `r0`: target `_Impl*` | `[sp+0x44]` | `[sp+0x44]` |
| `r1`: effective non-lazy ID pointer slot | `0x4B4B0` | `0x6C4B0` |
| ID pointer loaded from slot | `0x505D4` | `0x715D4` |
| Exact nlist symbol at ID pointer | `std::num_get<char,istreambuf_iterator<char>>::id` | same |
| `r2`: static facet object | `0x4E5C8` | `0x6F5C8` |
| Exact nlist symbol at facet object | anonymous-namespace `num_get_c` | same |
| First/base vtable slot → vtable | `0x4B3C4 → 0x4BAE0` | `0x6C3C4 → 0x6CAE0` |
| Final facet vtable slot → vtable | `0x4B498 → 0x4C6A8` | `0x6C498 → 0x6D6A8` |
| Derived vptr written into object | `0x4C6B0` | `0x6D6B0` |

### Literal and pointer-chain derivation

- ARMv7: object literal `0x85C4=0x46572` plus the `add r2,pc` at `0x8052` (PC `0x8056`) resolves `num_get_c=0x4E5C8`. The ID literal `0x85C8=0x43456` plus `add r1,pc` at `0x8056` (PC `0x805A`) resolves slot `0x4B4B0`, which loads ID pointer `0x505D4`. The first vtable literal `0x85C0=0x43370` plus PC `0x8054` resolves slot `0x4B3C4`; its value `0x4BAE0` is the `std::locale::facet` vtable. The final vtable literal `0x85CC=0x4342C` plus PC `0x806C` resolves slot `0x4B498`; its value `0x4C6A8` has nlist `__ZTVSt7num_getIcSt19istreambuf_iteratorIcSt11char_traitsIcEEE`. The caller writes the base-facet vptr first, sets the facet word at offset `+4` to `1`, then overwrites offset `+0` with derived vptr `0x4C6B0` before the installer call.
- ARMv6: object literal `0xBAD4=0x64338` plus `add r2,pc,r2` at `0xB288` (PC `0xB290`) resolves `num_get_c=0x6F5C8`. ID literal `0xBADC=0x61200` plus indexed load at `0xB2A8` (PC `0xB2B0`) resolves slot `0x6C4B0`, which loads `0x715D4`. First vtable literal `0xBAD8=0x61130` plus indexed load at `0xB28C` (PC `0xB294`) resolves slot `0x6C3C4`; its value `0x6CAE0` is `std::locale::facet` vtable. Final vtable literal `0xBAE0=0x611E4` plus indexed load at `0xB2AC` (PC `0xB2B4`) resolves slot `0x6C498`; its value `0x6D6A8` resolves to the matching `std::num_get<char,istreambuf_iterator<char>>` vtable. The caller writes the base-facet vptr, sets offset `+4` to `1`, then writes derived vptr `0x6D6B0` at offset `+0` before installation.

The exact nlist names agree across both slices: object `__ZN12_GLOBAL__N_19num_get_cE`, ID `__ZNSt7num_getIcSt19istreambuf_iteratorIcSt11char_traitsIcEEE2idE`, and derived vtable `__ZTVSt7num_getIcSt19istreambuf_iteratorIcSt11char_traitsIcEEE`. No separate `num_get_c` constructor call is present in this immediate setup; the paired base/derived vptr writes above are the observed initialization.

**Confirmed boundary:** raw census row4 is `num_get_c` under `std::num_get<char,istreambuf_iterator<char>>::id`. It is independent of historical pair3 (`numpunct_c` / `numpunct<char>::id`) and historical pair4 (`num_put_c`, raw census ordinal5).


## Exact iPhoneOS 4.3 std::locale::classic() returns the static c_locale object (2026-12-28)

The exact std::locale::classic() body performs no independent facet construction or installation. In both ARM slices it calls std::locale::_S_initialize(), forms the address of the already-defined static c_locale locale object, and returns that address.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| std::locale::classic() entry | 0x878C | 0xBCC8 |
| call _S_initialize() | 0x8790 → 0x875C | 0xBCD0 → 0xBC84 |
| address literal load | 0x8794 | 0xBCD4 |
| PC-relative address formation | 0x8796 | 0xBCD8 |
| static c_locale object returned | 0x4E288 | 0x6F288 |
| function return | 0x8798 | 0xBCDC |

- ARMv7 literal at 0x879C is 0x00045AEE; the Thumb add r0,pc at 0x8796 uses PC 0x879A, resolving 0x4E288.
- ARMv6 literal at 0xBCE0 is 0x000635A8; the ARM add r0,pc,r0 at 0xBCD8 uses PC 0xBCE0, resolving 0x6F288.

The returned address matches the static c_locale object already constructed by _S_initialize_once() from c_locale_impl (0x4E274 / 0x6F274). The classic accessor itself has no call to _Impl::_M_install_facet, _Impl::_M_install_cache, or any ctype constructor after _S_initialize().

**Confirmed boundary:** classic() is an accessor for the preconstructed static c_locale object, not a second facet-registration route. Any public ctype<char>::id installation must occur during construction of c_locale_impl or through a different caller/path outside classic().


## Exact _Impl::_M_install_cache is a separate cache-table writer, not a facet installer (2026-12-28)

The exact ARMv7 _Impl::_M_install_cache body at 0x79BC and ARMv6 body at 0xA82C both read the cache-table pointer from _Impl+0x0C and index it with the third argument (r2). If the selected slot is empty, the method increments the cache object's reference count at cache+4 and writes that cache pointer to _Impl+0x0C + 4*index. If a slot is already occupied, it follows the existing cache object's reference path. Neither slice reads nor writes the facet-pointer table at _Impl+0x04, and this method receives an already computed numeric index rather than a std::locale::id pointer.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| _Impl::_M_install_cache entry | 0x79BC | 0xA82C |
| read cache table pointer | ldr r3,[r1,#0x0C] at 0x7A0A | ldr r3,[r1,#0x0C] at 0xA8A4 |
| read indexed cache slot | 0x7A0E | 0xA8AC |
| increment cache object's +4 refcount when slot empty | 0x7A28–0x7A4E | 0xA8E0–0xA924 |
| write cache pointer into indexed cache slot | str r2,[r0,r3] at 0x7A56 | str r1,[r0,r3] at 0xA930 |

The caller scan and paired disassembly identify the six uses in each architecture as the template cache helpers, not ctype initialization:
 
| Cache helper | ARMv7 call → _M_install_cache | ARMv6 call → _M_install_cache |
|---|---:|---:|
| __use_cache<moneypunct_cache<char,true>> | 0x255F6 | 0x36AB0 |
| __use_cache<moneypunct_cache<char,false>> | 0x256F2 | 0x36C3C |
| __use_cache<numpunct_cache<char>> | 0x257EE | 0x36DC0 |
| __use_cache<moneypunct_cache<wchar_t,true>> | 0x3AFD2 | 0x56DCC |
| __use_cache<moneypunct_cache<wchar_t,false>> | 0x3B0CE | 0x56F50 |
| __use_cache<numpunct_cache<wchar_t>> | 0x3B1CC | 0x570D4 |

Each caller first obtains an index from the locale-id helper, tests the corresponding slot in _Impl+0x0C, creates/populates the relevant numeric or monetary cache only when empty, and then passes (Impl, cache pointer, index) to _M_install_cache. The three narrow and three wide cache specializations are confirmed by the exact nlist names and call PCs in both slices.

**Confirmed boundary:** _M_install_cache cannot explain an installation under public std::ctype<char>::id. Its destination is the separate _Impl+0x0C cache table, and its six observed call families are numpunct/moneypunct cache providers. The facet registry remains _Impl+0x04 and is changed by _M_install_facet / _M_replace_facet.


## Exact locale replacement call graph is a named-locale path, not part of classic initialization (2026-12-28)

The exact paired ARMv6/ARMv7 call graph separates the facet replacement helpers from the static classic-locale initialization:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `_Impl::_M_replace_facet` entry | `0x7780` | `0xA490` |
| direct call from `_Impl::_M_replace_category` | `0x77C8 → 0x7780` | `0xA510 → 0xA490` |
| `_Impl::_M_replace_category` entry | `0x77B8` | `0xA4F0` |
| direct call from `_Impl::_M_replace_categories` | `0x8B14 → 0x77B8` | `0xC1F4 → 0xA4F0` |
| `_Impl::_M_replace_categories` entry | `0x8AD0` | `0xC184` |
| direct call from named-locale C1 constructor | `0x942E → 0x8AD0` | `0xCFD4 → 0xC184` |
| named-locale `_Impl(const char*,size_t)` C1 entry | `0x93A8` | `0xCF0C` |
| named-locale `_Impl(const char*,size_t)` C2 entry | `0x8BB8` | `0xC2E0` |

The reverse path is direct in both slices: category replacement iterates its category ID list and dispatches each selected ID through `_M_replace_facet`. The named-locale C1 wrapper first calls its C2 body (`0x93AC → 0x8BB8` V7; `0xD1A8 → 0xC2E0` V6), then calls `_M_replace_categories` with its category-selection arguments.

By contrast, static classic initialization is a separate chain already confirmed in this audit: `_S_initialize_once()` calls `_Impl(unsigned long)` C1 with `this=c_locale_impl` and argument `2` (`0x872C → 0x8714` V7; `0xBC44 → 0xBC28` V6), then stores that same implementation into `_S_classic` and `_S_global`, and finally constructs the static `c_locale` wrapper from the implementation. It does not call `_M_replace_categories`, `_M_replace_category`, or `_M_replace_facet` on this initialization path.

**Confirmed boundary:** category replacement is available to named-locale construction, but the verified initial `c_locale_impl` construction does not execute this replacement chain. This path therefore cannot yet explain the public narrow ctype lookup in the classic implementation. The next discriminator is whether the distinct `time_put<char>::id` and public `ctype<char>::id` objects resolve to the same numeric `id::_M_id()` index.


## Named-locale ctype registration and locale-composition boundary (2026-12-28)

### Public named-locale constructor

The public `std::locale::locale(const char*)` path enters the named `_Impl(const char*,size_t)` constructor, not the static `_Impl(unsigned long)` constructor used by `_S_initialize_once()`.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| public `std::locale::locale(const char*)` C2 | `0x94BC` | `0xD078` |
| call named `_Impl` C1 | `0x957E` | `0xD1A8` |
| named `_Impl` C1 entry / C2 body | `0x93A8 → 0x8BB8` | `0xCF0C → 0xC2E0` |
| `ctype<char>` C1 call | `0x8D4E → 0x4490` | `0xC5AC → 0x57F0` |
| `ctype<char>` C2 body | `0x4430` | `0x5758` |
| `_M_install_facet` call | `0x8D68 → 0x758C` | `0xC5D4 → 0xA14C` |
| ID pointer slot in `r1` | `0x4B390` | `0x6C390` |
| loaded ID pointer | `0x4F418` | `0x70418` |
| exact ID symbol | `std::ctype<char>::id` | same |

The named-locale constructor requests `0x220` bytes before constructing the facet: V7 sets `r0=0x220` at `0x8D36` and calls `0x44BAC` at `0x8D3C`; V6 does so at `0xC588` and calls `0x65BAC` at `0xC58C`. The returned object is saved at `[sp+0x40]`, passed as `r0` to the ctype C1 constructor, and later passed as `r2` to `_M_install_facet`. Other observed C1 arguments are `r1=[sp+0xC0]`, `r2=0`, `r3=0`, and stack argument `[sp]=0`.

The C2 constructor resolves `__ZTVSt5ctypeIcE`: V7 literal `0x448C) and PC-relative add at `0x4444) yield vtable `0x4B944`, derived vptr `0x4B94C); V6 literal `0x57EC) and add at `0x5784) yield vtable `0x6C944`, derived vptr `0x6C94C`. C1/C2 nlist names are `__ZNSt5ctypeIcEC1EPiPKmbm` and `__ZNSt5ctypeIcEC2EPiPKmbm`.

**Confirmed:** a named locale creates a `std::ctype<char>` object and submits it under the exact public `std::ctype<char>::id` in both native slices. This is a separate constructor path from the 28-call static `_Impl(unsigned long)` census.

### Facet replacement and category coalescing

| Method | ARMv7 | ARMv6 | Direct caller |
|---|---:|---:|---|
| `_Impl::_M_replace_facet` | `0x7780` | `0xA490` | `_M_replace_category` |
| `_Impl::_M_replace_category` | `0x77B8` | `0xA4F0` | `_M_replace_categories` |
| `_Impl::_M_replace_categories` | `0x8AD0` | `0xC184` | `_M_coalesce` |
| `_M_coalesce` | `0x93B4` | `0xCF10` | locale-composition path |

`_M_replace_facet(dest,src,id)` obtains the index through `id::_M_id()`, reads the selected facet from the source `_Impl+0x04` table, and installs a non-null source facet into the destination with `_M_install_facet`. Category helpers iterate the requested facet IDs and call this operation.

The direct call sites from `_M_coalesce` are V7 `0x942E) and V6 `0xCFD4). At these calls, `r0` is the newly created destination `_Impl*` (V7 saved at `[sp+0x18]`), `r1` is the second/source locale implementation, and `r2` is the category mask. Thus category replacement can copy a public ctype facet from a named locale into a newly coalesced locale, but it does not patch the existing static `c_locale_impl` in place. The direct caller scan shows `_M_coalesce` as the caller of `_M_replace_categories`; no call from `_S_initialize_once()` or `classic()` was found.

**Confirmed boundary:** named-locale construction supplies the public ctype facet; category replacement may propagate it into a new combined locale. The inspected path does not install it into the pre-existing static classic implementation.

## Lazy `locale::id::_M_id()` index comparison — numeric assignment remains open (2026-12-28)

The exact `locale::id::_M_id()` entries are V7 `0x74DC` and V6 `0xA020`. The method reads the first word of the ID object; if nonzero, it returns the cached table index. If zero, it obtains a fresh value from the shared atomic ID allocator, stores that value in the same ID object's first word, and returns the adjusted index. This establishes that pair1 and pair12, which pass the same `std::time_put<char>::id` object pointer (`0x505E0 / 0x715E0`), reuse one numeric index and target the same table slot.

The public `std::ctype<char>::id` object (`0x4F418 / 0x70418`) and `std::time_put<char>::id` (`0x505E0 / 0x715E0`) are separate, zero-initialized common symbols; the common storage ranges are V7 `0x4F310–0x50604` and V6 `0x70310–0x71604`. Different addresses plus zero initialization show that the values begin independently, but do not by themselves establish the actual numeric indices assigned at runtime. The direct `_M_id()` call sites include calls within ctype constructor code as well as installer/replacement/query code; their argument provenance and execution order relative to pair1 still need to be resolved before writing numeric values.

**Open — follow the current HANDOFF:** recover the exact `r0` ID-object argument at every `_M_id()` call that can execute before/during the static `_Impl(unsigned long)` construction, especially the calls in the ctype constructor at V7 `0x44B6 / 0x44D2` and V6 `0x580C / 0x5838`. Then model the first-use sequence from the zeroed global counter to obtain the numeric indices for `time_put<char>::id` and public `ctype<char>::id` in both slices. Do not equate distinct pointer addresses with distinct final index values until the allocation sequence is proven.


## Correction and exact arguments at the four ctype use_facet `_M_id()` callsites (2026-12-28)

The current handoff labels V7 `0x44B6 / 0x44D2` and V6 `0x580C / 0x5838` as “ctype-constructor callsites”. Exact nlist names and paired instruction boundaries show that this wording is incorrect: these calls are inside the two `std::use_facet<ctype<...>>` template helpers, not inside either ctype constructor body.

| Helper / operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `use_facet<ctype<wchar_t>>` helper entry | `0x44AC` | `0x57F8` |
| `_M_id()` call inside wide helper | `0x44B6 → 0x74DC` | `0x580C → 0xA020` |
| ID argument formed in `r0` | `0x4F41C` | `0x7041C` |
| exact ID nlist | `std::ctype<wchar_t>::id` | same |
| `use_facet<ctype<char>>` helper entry | `0x44C8` | `0x5824` |
| `_M_id()` call inside narrow helper | `0x44D2 → 0x74DC` | `0x5838 → 0xA020` |
| ID argument formed in `r0` | `0x4F418` | `0x70418` |
| exact ID nlist | `std::ctype<char>::id` | same |

### Exact PC-relative address derivation

- ARMv7 wide helper: `ldr r0,[pc,#16]` at `0x44B2` reads literal `0x44C4=0x0004AF64`; `add r0,pc` at `0x44B4` uses Thumb PC `0x44B8`, yielding `0x4F41C`. The following BL at `0x44B6` calls `id::_M_id()`.
- ARMv7 narrow helper: `ldr r0,[pc,#16]` at `0x44CE` reads literal `0x44E0=0x0004AF44`; `add r0,pc` at `0x44D0` uses Thumb PC `0x44D4`, yielding `0x4F418`. The following BL at `0x44D2` calls `id::_M_id()`.
- ARMv6 wide helper: `ldr r0,[pc,#0x14]` at `0x5804` reads literal `0x5820=0x0006AC0C`; `add r0,pc,r0` at `0x5808` uses ARM PC `0x5810`, yielding `0x7041C`. The following BL at `0x580C` calls `id::_M_id()`.
- ARMv6 narrow helper: `ldr r0,[pc,#0x14]` at `0x5830` reads literal `0x584C=0x0006ABDC`; `add r0,pc,r0` at `0x5834` uses ARM PC `0x583C`, yielding `0x70418`. The following BL at `0x5838` calls `id::_M_id()`.

**Confirmed correction:** these four sites pass the public wide/narrow ctype ID objects to `_M_id()`, but they belong to the query helpers. Their existence alone does not establish that either helper executes during `_S_initialize_once()` or while `_Impl(2)` builds `c_locale_impl`. The next proof step is the exact direct caller/call-graph scan for these two helpers and the other `_M_id()` sites in the initialization window.


## Direct caller scan: ctype use_facet helpers are not called from _Impl(2) (2026-12-28)

An ARMv7/ARMv6 direct BL scan of the exact dylib finds no callsite to either ctype use_facet helper inside the _Impl(unsigned long) C2 body:

| Helper | ARMv7 entry | ARMv6 entry | Callsites in _Impl(2) |
|---|---:|---:|---:|
| use_facet<ctype<wchar_t>> | 0x44AC | 0x57F8 | 0 |
| use_facet<ctype<char>> | 0x44C8 | 0x5824 | 0 |

The direct caller lists for the wide helper include basic_ios<wchar_t>::_M_cache_locale (V7 0x130F4, V6 0x1B0BC), ws<wchar_t>, stream extraction/formatting and wide facet methods. The narrow helper callers include basic_ios<char>::_M_cache_locale (V7 0x133E4, V6 0x1B4E4), ws<char>, stream extraction/formatting and narrow facet methods.

The ctype C1 constructor calls from _Impl(2) are V7 0x7FC4 -> 0x4424 and V6 0xB1C0 -> 0x5750. Neither those constructor bodies nor the _Impl(2) body directly call either ctype use_facet helper.

Within _Impl(2), the direct _M_id caller families are the internal call from _M_install_facet (V7 0x75CE / V6 0xA1B0), reached once for each of the 28 installer calls, and eight explicit tail calls from _Impl(2) itself (V7 0x8496, 0x84AE, 0x84C6, 0x84DE, 0x84F6, 0x850E, 0x8526, 0x853E; V6 0xB944, 0xB968, 0xB98C, 0xB9B0, 0xB9D4, 0xB9F8, 0xBA1C, 0xBA40). The eight tail targets are already-registered numpunct/moneypunct/timepunct IDs, not either ctype ID.

**Confirmed boundary:** neither public ctype<char>::id nor ctype<wchar_t>::id is queried by a ctype use_facet helper from inside _Impl(2), and the ctype constructor bodies do not directly call _M_id. **Open:** a DSO module initializer could create a stream and reach basic_ios::_M_cache_locale before or around the first _S_initialize_once(); trace that startup route before assigning final numeric IDs.


## Exact dylib module initializer table contains no ios_base::Init or stream-cache bootstrap (2026-12-28)

The exact Mach-O __DATA,__mod_init_func section is 36 bytes in both architecture slices: nine 32-bit entries. The resolved entries are:

| Static initializer | ARMv7 function | ARMv6 function | Target |
|---|---:|---:|---|
| GNU free-list helper | 0x1C98 | 0x1B94 | __gnu_cxx free_list::_M_get state |
| palloc init mutex | 0x1EFC | 0x1F48 | internal mutex |
| freelist mutex | 0x2C28 | 0x33C0 | internal mutex |
| safe-base mutex | 0x59A4 | 0x7828 | internal mutex |
| locale-cache mutex | 0x7EEC | 0xB06C | internal locale-cache mutex |
| moneypunct<char,false>::intl | 0x258F8 | 0x36F40 | static monetary facet flag |
| moneypunct<wchar_t,false>::intl | 0x3B2D4 | 0x57254 | static monetary facet flag |
| emergency mutex | 0x42244 | 0x61F48 | internal emergency mutex |
| __cxa_get_globals_fast | 0x426EC | 0x625EC | exception runtime state |

ARMv7 mod_init_func entries contain Thumb function pointers with bit0 set (for example 0x1C99 points to symbol 0x1C98); ARMv6 entries are ARM-state function addresses. The section has no entry for std::ios_base::Init, std::cin/std::cout initialization, basic_ios::_M_cache_locale, or either ctype use_facet helper.

The dylib does contain std::ios_base::Init C1/C2 code symbols (V7 0x6F40 / 0x6BB4; V6 0x97D4 / 0x92E8), but neither entry appears in __mod_init_func. The complete direct _M_id caller scan also has no caller among the nine listed static initializer functions.

**Confirmed boundary:** loading this libstdc++ dylib does not itself schedule ios_base::Init or the basic_ios locale-cache path through its Mach-O module initializer table. **Open:** the consuming application may define its own global ios_base::Init object and call the library constructor after dylib loading. Inspect the Init constructor's direct caller and stream construction path separately; do not infer that application-level startup never reaches ctype queries.


## Exact clean-start iostream bootstrap: public ctype<char> receives classic-table index 27, which is empty (2026-12-28)

This section joins the exact `ios_base::Init` startup call order, the default `std::locale()` constructor, the complete 28-call `_Impl(2)` facet census, and the later `basic_ios<char>::_M_cache_locale` query. The conclusion is for the clean dylib startup path represented by this exact iPhoneOS 4.3 binary; application-specific global constructors which run before the application's `ios_base::Init` remain a separately bounded caveat below.

### Startup order: locale construction precedes basic_ios cache initialization

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `std::ios_base::Init` C2 body | `0x6BB4` | `0x92E8` |
| C1 wrapper | `0x6F40` | `0x97D4` |
| first call in C2: exception-frame registration | `0x6BE2 → 0x44B3C` | `0x932C → 0x65B3C` |
| first `basic_streambuf<char>` C2 | `0x6C40 → 0x2D7BC` | `0x93C0 → 0x42818` |
| second `basic_streambuf<char>` C2 | `0x6C6E → 0x2D7BC` | `0x9408 → 0x42818` |
| third `basic_streambuf<char>` C2 | `0x6CA0 → 0x2D7BC` | `0x9454 → 0x42818` |
| first narrow `basic_ostream<char>` C1 | `0x6CCE → 0x26264` | `0x9498 → 0x37D4C` |
| first narrow `basic_istream<char>` C1 | `0x6CE2 → 0x14B04` | `0x94B4 → 0x1D6EC` |

The first `ios_base::Init` C2 operation is the exception-runtime registration helper, not a locale ID lookup. It then constructs all three narrow `basic_streambuf<char>` bases before entering the narrow ostream/istream constructors.

Each `basic_streambuf<char>::C2` constructs its embedded default `std::locale` subobject at `this+0x1C`. The first locale subobject calls default `std::locale()` C1/C2:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `basic_streambuf<char>::C2` calls default locale C1 | `0x2DDA → 0x88CC` | `0x42850 → 0xBE9C` |
| locale C1 delegates to default locale C2 | `0x88D0 → 0x87E0` | `0xBE9C → 0xBD48` |
| default locale C2 calls `_S_initialize()` | `0x881E → 0x875C` | `0xBDA8 → 0xBC84` |
| `_S_initialize()` first-use body | `0x8720` | `0xBC2C` |
| `_S_initialize_once()` builds `c_locale_impl` through `_Impl(2)` | `0x872C → 0x8714` | `0xBC44 → 0xBC28` |

Thus `_S_initialize_once()` and the complete `_Impl(2)` facet-registration sequence run during construction of the first streambuf's embedded default locale, before the narrow `basic_ostream<char>` / `basic_istream<char>` objects are constructed. Their later `basic_ios<char>::init` calls are therefore after the classic implementation has been built.

### The 28 installer calls allocate 27 distinct lazy ID indices

The shared atomic allocator is `std::locale::id::_S_refcount` at V7 `0x505BC` / V6 `0x715BC`. Both values are in `__DATA,__common`, an S_ZEROFILL section (V7 `0x4F310..0x50714`; V6 `0x70310..0x71714`). The public `std::ctype<char>::id` object (V7 `0x4F418` / V6 `0x70418`) and `std::time_put<char>::id` (V7 `0x505E0` / V6 `0x715E0`) are also in this zero-filled common section. In the clean DSO image, the counter and first words of these ID objects therefore begin at zero.

The first use of an ID allocates the current zero-based index from the shared counter, stores the one-based value in the ID object, and returns the zero-based index. Subsequent use of that same ID object returns the cached value and does not advance the counter.

The paired `_Impl(2)` installer arguments, in actual call order, give the following first-use sequence. “Raw row” is the 1–28 call census ordinal; historical detailed pair labels are preserved separately where row4 was originally omitted.

| Raw row | Installer V7 / V6 | ID object passed in `r1` | First allocated index |
|---:|---:|---|---:|
| 1 | `0x7FD8 / 0xB1DC` | `std::time_put<char>::id` | 0 |
| 2 | `0x8000 / 0xB218` | `std::codecvt<char,char,mbstate_t>::id` | 1 |
| 3 | `0x8040 / 0xB278` | `std::numpunct<char>::id` | 2 |
| 4 | `0x8072 / 0xB2BC` | `std::num_get<char,istreambuf_iterator<char>>::id` | 3 |
| 5 | `0x809A / 0xB2F4` | `std::num_put<char,ostreambuf_iterator<char>>::id` | 4 |
| 6 | `0x80C2 / 0xB330` | `std::collate<char>::id` | 5 |
| 7 | `0x8102 / 0xB390` | `std::moneypunct<char,false>::id` | 6 |
| 8 | `0x8142 / 0xB3F0` | `std::moneypunct<char,true>::id` | 7 |
| 9 | `0x816A / 0xB428` | `std::money_get<char,istreambuf_iterator<char>>::id` | 8 |
| 10 | `0x8192 / 0xB460` | `std::money_put<char,ostreambuf_iterator<char>>::id` | 9 |
| 11 | `0x81D2 / 0xB4C0` | `std::__timepunct<char>::id` | 10 |
| 12 | `0x81FA / 0xB4F8` | `std::time_get<char,istreambuf_iterator<char>>::id` | 11 |
| 13 | `0x8222 / 0xB530` | `std::time_put<char>::id` (same object as raw row1) | 0 (cached) |
| 14 | `0x824A / 0xB56C` | `std::messages<char>::id` | 12 |
| 15 | `0x826E / 0xB5A8` | `std::ctype<wchar_t>::id` | 13 |
| 16 | `0x8292 / 0xB5E4` | `std::codecvt<wchar_t,wchar_t,mbstate_t>::id` | 14 |
| 17 | `0x82CA / 0xB644` | `std::numpunct<wchar_t>::id` | 15 |
| 18 | `0x82EC / 0xB67C` | `std::num_get<wchar_t,istreambuf_iterator<wchar_t>>::id` | 16 |
| 19 | `0x830E / 0xB6B4` | `std::num_put<wchar_t,ostreambuf_iterator<wchar_t>>::id` | 17 |
| 20 | `0x8332 / 0xB6F0` | `std::collate<wchar_t>::id` | 18 |
| 21 | `0x836A / 0xB750` | `std::moneypunct<wchar_t,false>::id` | 19 |
| 22 | `0x83A2 / 0xB7B0` | `std::moneypunct<wchar_t,true>::id` | 20 |
| 23 | `0x83C4 / 0xB7E8` | `std::money_get<wchar_t,istreambuf_iterator<wchar_t>>::id` | 21 |
| 24 | `0x83E6 / 0xB820` | `std::money_put<wchar_t,ostreambuf_iterator<wchar_t>>::id` | 22 |
| 25 | `0x841E / 0xB880` | `std::__timepunct<wchar_t>::id` | 23 |
| 26 | `0x8440 / 0xB8B8` | `std::time_get<wchar_t,istreambuf_iterator<wchar_t>>::id` | 24 |
| 27 | `0x8462 / 0xB8F0` | `std::time_put<wchar_t,ostreambuf_iterator<wchar_t>>::id` | 25 |
| 28 | `0x8486 / 0xB92C` | `std::messages<wchar_t>::id` | 26 |

The only repeated ID object in this 28-call list is `std::time_put<char>::id`: raw rows1 and13 pass the same pointer (`0x505E0 / 0x715E0`). Therefore 28 calls allocate exactly 27 unique indices, 0 through26. No constructor call in this sequence passes public narrow `std::ctype<char>::id`.

The eight explicit tail calls to `id::_M_id()` after the 28 installs are V7 `0x8496, 0x84AE, 0x84C6, 0x84DE, 0x84F6, 0x850E, 0x8526, 0x853E` and V6 `0xB944, 0xB968, 0xB98C, 0xB9B0, 0xB9D4, 0xB9F8, 0xBA1C, 0xBA40`. The direct argument audit records these as repeated lookups of already allocated numpunct/moneypunct/timepunct IDs; they do not first-use public `ctype<char>::id` or allocate additional indices.

### The first public narrow ctype query is index 27 and observes an empty slot

After the three narrow streambuf bases have completed their default-locale construction, the first narrow `basic_ios::init` path calls `basic_ios<char>::_M_cache_locale`:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `basic_ios<char>::init` calls `_M_cache_locale` | `0x13436 → 0x133E4` | `0x1B568 → 0x1B4E4` |
| `_M_cache_locale` calls `has_facet<ctype<char>>` | `0x133EE → 0x1C1D0` | `0x1B4F8 → 0x28A14` |
| helper's `r0` ID object | `0x4F418` | `0x70418` |
| helper calls `id::_M_id()` | `0x1C20E → 0x74DC` | `0x28A70 → 0xA020` |
| zero-based index allocated on clean startup | `27` | `27` |
| `_Impl+0x08` table bound | `28` | `28` |
| `table[27]` in freshly built `c_locale_impl` | zero | zero |
| conditional branch skipping `use_facet<ctype<char>>` | `0x133F2` (CBZ) | `0x1B500` (BEQ) |

Because the first 27 distinct ID objects in the constructor have already received indices 0 through26, the first subsequent use of the still-zero public `std::ctype<char>::id` allocates index27. The facet-table bound is 28, so this is an in-range lookup, not an out-of-range fallback. But the complete 28-call constructor census never installs a facet with that ID object, and `_Impl(2)` has cleared the whole table before those calls. Consequently `c_locale_impl->facet_table[27]` remains null. `has_facet<ctype<char>>` returns false and the branch in `_M_cache_locale` skips the `use_facet` call; the ctype cache field at `basic_ios+0x7C` is not populated by this path.

The apparently contradictory first install of a `ctype<char>` object does not change this result: raw row1 installs the object `ctype_c` under `std::time_put<char>::id` at index0, and raw row13 then installs `time_put_c` under the same ID and overwrites that slot. It does not create an alias at index27.

### Scope boundary

**Confirmed for the clean iPhoneOS 4.3 dylib startup path:** the DSO's nine `__mod_init_func` entries do not call `id::_M_id()`, initialize `ios_base::Init`, create standard streams or query ctype. When an application enters the standard `ios_base::Init` path, the first narrow streambuf's default locale subobject triggers `_S_initialize_once()` and completes `_Impl(2)` before `basic_ios<char>::init` runs the first ctype query. Under that verified order, public `ctype<char>::id` receives index27, and the classic implementation's slot27 is empty.

**Open external boundary:** the consuming application binary was not included in this SDK dylib analysis. An application-specific global constructor which runs before its `ios_base::Init` and explicitly allocates other locale IDs could advance the shared counter first. Do not generalize the numeric index27 to every arbitrary embedding process until that executable's initializer order is checked. The exact dylib's own module initializer table and the internally verified `ios_base::Init` route do not introduce such an earlier ID use.


## Consuming game Mach-O confirms app-level ios_base::Init runs in the first module initializer (2026-12-28)

The supplied project Library archive was already inventoried in `docs/SOURCE_MATERIALS.md`; it contains the original universal game executable. It was materialized read-only for this check and verified against the recorded identity:

- Bundle executable: `Payload/国破れて山河.app/国破れて山河`
- Size: `4,047,536` bytes
- SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`
- Universal Mach-O slices: ARMv6 and ARMv7
- The analyzed executable is the same one recorded in `docs/SOURCE_MATERIALS.md`; the original archive was not modified.

### First application module initializer, both slices

The app's `__DATA,__mod_init_func` section is `0x1FC` bytes in both slices, exactly 127 four-byte entries. The first entry in the array is the same translation-unit initializer in each slice:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `__mod_init_func` section start | `0xFF47C` | `0x10147C` |
| first initializer pointer | `0x34A4` | `0x3D10` |
| initializer symbol | `__GLOBAL__I__Z24IsDeviceOSVersionContainP8NSString` | same |
| static-initialization body | `0x3454` | `0x3CBC` |
| direct `ios_base::Init::C1` call | `0x3478 → app stub 0xF2818` | `0x3CE0 → app stub 0xF4818` |
| argument `r0`: this `__ioinit` object | `0x104ED0` | `0x106ED0` |
| `__cxa_atexit` destructor registration | `0x3490 → 0xF28CC` | `0x3CF8 → 0xF48CC` |

The first initializer wrapper passes `(1,0xFFFF)` to `__Z41__static_initialization_and_destruction_0ii`. That body resolves the object address and calls the imported `std::ios_base::Init::C1` constructor:

- ARMv7: `ldr r1,[pc,#0x20]` at `0x3470` reads literal `0x3498=0x00101A54`; `add r0,pc,r1` at `0x3474` uses ARM PC `0x347C`, giving `r0=0x00104ED0`. The app's exact local symbol at that address is `__ZStL8__ioinit`.
- ARMv6: `ldr r1,[pc,#0x24]` at `0x3CD8` reads literal `0x3D04=0x001031EC`; `add r0,pc,r1` at `0x3CDC` uses ARM PC `0x3CE4`, giving `r0=0x00106ED0`. The app's exact local symbol at that address is `__ZStL8__ioinit`.

The following `__cxa_atexit` call registers `ios_base::Init::D1` for the same object. This is a real app-level global `ios_base::Init` object, not just a reference to the constructor stub.

The app's disassembly has 126 direct `ios_base::Init::C1` callsites in each slice. The first one is in the first `__mod_init_func` entry; all other app module-initializer entries occur later in that array. The executable's Objective-C metadata contains no exact method named `load` or `initialize`; the sole `load` prefix match is the unrelated instance method `loadSe`. The app symbol table also has no undefined references to `locale::id::_M_id`, `has_facet`, `use_facet`, `ctype<char>::id`, or locale replacement helpers; its relevant undefined libstdc++ imports are `ios_base::Init::C1/D1` and ostream insertion helpers.

### Result and remaining external boundary

**Confirmed for this game's own C++/Objective-C initialization:** the first app `__mod_init_func` entry constructs its TU-local `__ioinit` by calling `ios_base::Init::C1`. That call starts the previously traced library path: the first `basic_streambuf<char>` default locale constructs `c_locale_impl` through `_S_initialize_once()` / `_Impl(2)` before `basic_ios<char>::init` performs the first `ctype<char>` query. The game's later app-level C++ global initializers therefore cannot allocate a locale ID before this first app `ios_base::Init` call. For this verified app-owned startup sequence, the public `ctype<char>::id` first-use index remains 27 and classic facet slot 27 remains null.

**Open system-dependency boundary:** the executable links Foundation, UIKit, OpenGLES, QuartzCore, AudioToolbox, CoreGraphics, OpenAL, StoreKit, SystemConfiguration, `libstdc++.6.dylib`, `libgcc_s.1.dylib`, `libSystem.B.dylib`, `libobjc.A.dylib`, and CoreFoundation. Those system framework/runtime Mach-O images are not included in the supplied reduced archive. Their own pre-app initializers are not audited here. The exact `libstdc++` DSO initializer table has already been checked and contains no `ios_base::Init`, `id::_M_id()`, or stream-cache bootstrap. Do not silently generalize the app-local result to arbitrary code in unaudited dependency images.


## iPhoneOS 4.3 SDK system-image initializer inventory (2026-12-28)

The reduced game ZIP does not contain system frameworks or runtime dylibs, but the separately pinned public SDK repository `EachAndOther/Legacy-iOS-SDKs` at commit `f188cd4e635c290c8a041ce857981c3d1baebdc9` contains ARMv6/ARMv7 Mach-O files at the corresponding `iPhoneOS4.3.sdk` paths. This makes binary inspection possible without asking for the same game ZIP again. These are **SDK candidates**; their UUIDs have not yet been matched to the exact device/runtime images from the game's launch environment.

### Framework/runtime images inspected

The architecture tuples are ARMv6 (CPU type `0x0C`, subtype `0x06`) and ARMv7 (CPU type `0x0C`, subtype `0x09`). Git blob SHA-1s below identify the exact SDK files at the pinned repository revision; the UUID pair is ARMv6 / ARMv7.

| SDK path (relative to `iPhoneOS4.3.sdk`) | File bytes | Git blob SHA-1 | Mach-O UUIDs: V6 / V7 | `__mod_init_func` |
|---|---:|---|---|---|
| `System/Library/Frameworks/Foundation.framework/Foundation` | 4,072,176 | `87dd8faf9b169bd3eed3a57a7843943c3b815bff` | `717fe9fa1b893c8bb0b37c8a48ff6754` / `09ff368178c5321c9715b9c8d491d53f` | absent in both slices |
| `System/Library/Frameworks/CoreFoundation.framework/CoreFoundation` | 4,003,570 | `c231496fc08ca04e4d22554a1e44ecfbdf22f08c` | `436c685ea7c73a9daacb0bf51b404074` / `a8444f997111304c9571b3ff974b769c` | absent in both slices |
| `System/Library/Frameworks/QuartzCore.framework/QuartzCore` | 2,584,725 | `a8dc8391038b515d398331256134269caddb13e1` | `b23a609740f532a1aead857043161498` / `ef9632c9781f3101916b65e9faae1579` | absent in both slices |
| `System/Library/Frameworks/SystemConfiguration.framework/SystemConfiguration` | 736,197 | `5bcaaadee44b1ada2891c1c6f1c56bd5070ea55b` | `ab934115d10c3e3cbe3cfbd30e3d2e2f` / `1d73b8a159363f96bb9c039655c5eae6` | absent in both slices |
| `System/Library/Frameworks/AudioToolbox.framework/AudioToolbox` | 4,260,957 | `60e5fb5bc2898ed9fc346ebf3cc879bc952128cf` | `79db143278753d82a53248ff3a7ac814` / `6619c8c13f8d328e923e797fa8d0df23` | absent in both slices |
| `System/Library/Frameworks/StoreKit.framework/StoreKit` | 118,911 | `2e417c06f576ac86b20379ebcc0ffa2087374697` | `e6f125b9034c34bfab686294872eabf4` / `0deee3e11c7632aab98ab3c026d41e41` | absent in both slices |
| `usr/lib/libgcc_s.1.dylib` | 57,081 | `efcb18baa85029e063cac6511554b441fce6f8f9` | `3fad368231a939018623ab94b13df8f4` / `a2631ac302f4310dae8367939e16b7c2` | absent in both slices |
| `usr/lib/libobjc.A.dylib` | 2,287,808 | `4c1097dfe511c70f5446bc2a296858ae290a2297` | `8e441dd98af23222976ef3dfb358f8bd` / `6b51e76fde9f381bb7b3bc5badbfee3a` | one 4-byte entry per slice |
| `usr/lib/libSystem.B.dylib` | 641,754 | `430d0f42111821fbb95b095d37f1e7a0293249d2` | `4f0e30bd1b4232378b86c802a246b31f` / `33dcf9a403ae3fd5971d6030ada2fcab` | one 4-byte entry per slice |

The six inspected framework binaries and `libgcc_s` have no `__mod_init_func` section in either architecture. This is only a statement about their Mach-O C/C++ module-initializer section; it does not exclude Objective-C `+load` processing by `libobjc`.

### The two runtime initializers found

- `libobjc.A.dylib`: its sole `__DATA,__mod_init_func` pointer resolves to `__objc_init` in both slices. ARMv6 stores `0x00001000`; ARMv7 stores Thumb pointer `0x00001001` for function symbol `0x00001000`. The library's dependencies include `libstdc++.6.dylib`, `libgcc_s.1.dylib`, and `libSystem.B.dylib`. Its imported-symbol scan did not find `ios_base::Init`, `std::locale::id::_M_id`, `has_facet`, `use_facet`, or the public ctype-ID helpers.
- `libSystem.B.dylib`: its sole initializer pointer resolves to `_libSystem_initializer`. ARMv6 pointer/symbol is `0x1280`; ARMv7 stores Thumb pointer `0x1421` for symbol `0x1420`. It depends on the `/usr/lib/system/lib*` runtime components, not on libstdc++; no matching C++ locale/iostream imports were found.

The inspected Foundation/CoreFoundation/QuartzCore/SystemConfiguration/AudioToolbox/StoreKit images likewise showed no imported Itanium C++ symbols for `ios_base::Init`, `std::locale::id::_M_id`, `has_facet`, or `use_facet`. They do import ordinary CF/NS locale APIs where expected; those are not the libstdc++ lazy-ID routine. QuartzCore and AudioToolbox list `libstdc++.6.dylib` as a dependency, but their own module-initializer section is absent.

### Evidence boundary / next action

**Confirmed:** the pinned SDK supplies real ARMv6/ARMv7 Mach-O candidates for these nine linked/dependency images; seven of the nine have no `__mod_init_func`, while `libobjc` and `libSystem` each have one initializer target as above. The app-linked game image still has its first app `__mod_init_func` constructing `__ioinit` before later app-level C++ global initializers.

**Open:** this checkpoint does not yet prove the SDK copies are UUID-identical to the exact device images loaded at runtime. It also does not close `__objc_init`'s Objective-C image mapping / `+load` effects, the internal call graph of `_libSystem_initializer`, or the remaining app-linked UIKit/OpenGLES/CoreGraphics/OpenAL and transitive/private dependencies. No claim is made that arbitrary Objective-C `+load` code cannot call into libstdc++ before the first app initializer. Trace the two runtime initializer bodies and complete the remaining dependency inventory next.


## Dyld image-state 45 runs Objective-C +load before the image's initializer table (2026-12-28)

This section closes the previously open **ordering** question for the inspected iPhoneOS 4.3 SDK candidates. It does not establish that the SDK UUIDs are identical to the device's exact loaded system images.

### Pinned binaries and paired code identities

Source repository: `EachAndOther/Legacy-iOS-SDKs`, commit `f188cd4e635c290c8a041ce857981c3d1baebdc9`.

| Image | SDK blob SHA-1 | ARMv6 UUID | ARMv7 UUID | Relevant function |
|---|---|---|---|---|
| `usr/lib/dyld` (465,056 bytes) | `4e00d5710638ce5c8bca2559633fc94a55a2df4c` | `052095a806f33890bdeea9f444024d7b` | `bb9bfc7d242331d29a79adf7ef7aaa18` | `ImageLoader::recursiveInitialization` |
| `usr/lib/system/libdyld.dylib` (42,880 bytes) | `de169454d0c7ec08a0130e19e8d6672bd107afd5` | from the pinned SDK binary | from the pinned SDK binary | `_dyld_register_image_state_change_handler` |
| `usr/lib/libobjc.A.dylib` (2,287,808 bytes) | `4c1097dfe511c70f5446bc2a296858ae290a2297` | `8e441dd98af23222976ef3dfb358f8bd` | `6b51e76fde9f381bb7b3bc5badbfee3a` | `__objc_init` |
| `usr/lib/libSystem.B.dylib` (641,754 bytes) | `430d0f42111821fbb95b095d37f1e7a0293249d2` | `4f0e30bd1b4232378b86c802a246b31f` | `33dcf9a403ae3fd5971d6030ada2fcab` | `_libSystem_initializer` |
| `System/Library/Frameworks/Foundation.framework/Foundation` | `87dd8faf9b169bd3eed3a57a7843943c3b815bff` | `717fe9fa1b893c8bb0b37c8a48ff6754` | `09ff368178c5321c9715b9c8d491d53f` | `+[NSObject(NSObject) load]` |

The dyld executable is a distinct Mach-O image with its own five-entry `__mod_init_func`; that table is not the game's or libstdc++'s initializer table.

### libobjc registers the early image callbacks

In `libobjc.A.dylib::__objc_init` (entry 0x1000 in both slices), the runtime registers two handlers through `_dyld_register_image_state_change_handler`:

| Architecture | callsite 1 | callsite 2 |
|---|---:|---:|
| ARMv6 | 0x1034 | 0x1048 |
| ARMv7 | 0x1028 | 0x1036 |

The first registration uses numeric image state `0x28` (40) with the batch flag set. The second uses numeric state `0x2D` (45) with the batch flag clear. The wrapper in `libdyld.dylib` (V6 0x1358 / V7 0x15B0) forwards these requests to dyld's internal handler table. I retain the numeric state values rather than assigning newer SDK enum labels to this iOS 4.3 ABI.

The state-45 callback enters the Objective-C image-load path. The matched ARMv6/ARMv7 libobjc symbols and bodies are:

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| `_load_images` | 0x2EEC | 0x2414 |
| `_prepare_load_methods` | 0x2F6C | 0x2468 |
| `_call_load_methods` | 0x3110 | 0x2574 |

Thus the runtime's image-state callback is distinct from a C++ `__mod_init_func` entry; it performs Objective-C class/category load-method preparation and dispatch.

### dyld proves state 45 notification precedes the image's initializers

The pinned `usr/lib/dyld` symbol table identifies `ImageLoader::recursiveInitialization` at V6 0x2FE0A33C and V7 0x2FE0A5BC. Both paired Thumb disassemblies show the same ordering after dependent images have been recursively initialized:

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| load immediate state 45 | 0xA420: `movs r3,#0x2D` | 0xA69C: `movs r3,#0x2D` |
| store image state at `ImageLoader+0x34` | 0xA426 | 0xA6A0 |
| set callback argument `r0=45` | 0xA42C | 0xA69E |
| indirect image-state `notify` via vtable slot `+0x20` | 0xA432 | 0xA6AC |
| call image initializer via vtable slot `+0x120` | 0xA442 | 0xA6BA |
| set image state 50 | 0xA446–0xA44C | 0xA6BE–0xA6C0 |
| notify state 50 | 0xA454 | 0xA6CC |

The state-45 notification completes **before** the current image's initializer virtual call. The state-50 notification follows it. Dyld's single-state handler registration also iterates already known images and invokes the handler for images whose current state exactly matches the requested value, so the Objective-C runtime can catch already-initialized image states as well as future transitions.

This directly establishes the relevant ordering for the SDK candidate: libobjc's state-45 callback, and therefore its `_load_images` / `_call_load_methods` path, runs before that image's C/C++ initializer table. It is not merely inferred from the public add-image callback documentation.

### Foundation's sole non-lazy category and its +load body

In both Foundation slices, `__objc_nlcatlist` contains one pointer, and `__objc_nlclslist` is absent. The category is named `NSObject`; its class-method list contains `load` and `initialize`. The `+load` IMP is V6 0x19C0A and V7 0x19504.

That method calls `__NSInitializePlatform` (V6 0xD2CA; V7 0xCF48). The helper reads environment flags through Foundation's `__NSGetEnvironmentVariable` (V6 symbol at 0x19C14), tests affirmative `Y/y` values and stores runtime diagnostic/platform flags. The relevant literals include `NSZombieEnabled` and `NSDeallocateZombies`. The ARMv6 and ARMv7 Foundation undefined-symbol tables contain no mangled Itanium C++ imports and no `ios_base::Init`, `locale::id::_M_id`, `has_facet`, `use_facet`, or narrow-ctype ID/query import.

Foundation is therefore a real pre-initializer Objective-C `+load` case, but the inspected body is environment/diagnostic configuration, not a direct libstdc++ locale-ID or stream-facet path. This is a bounded negative finding: it does not prove that every CF call or every uninspected private framework callback is incapable of entering C++ indirectly.

The other sampled direct app frameworks still show no non-lazy class/category list in the inspected ARM slices: UIKit, QuartzCore, AudioToolbox, StoreKit, OpenAL and OpenGLES. Their `__mod_init_func` and Objective-C non-lazy-list inventory is distinct from exhaustive inspection of their transitive/private dependencies.

### libSystem boundary

The sole `libSystem.B.dylib` initializer is V6 0x1280 / V7 Thumb 0x1421 (function symbol 0x1420). Its direct dependency list does not include libstdc++, and its undefined-symbol scan has no C++ locale/iostream imports. The initializer enters the low-level libkernel/bootstrap/mach/pthread/libc/keymgr/dispatch setup chain. No direct `std::locale::id` allocation route is evidenced in this image. This does not substitute for inspecting every implementation reached through its private `/usr/lib/system/lib*` dependencies.

### Result and limits

- **Confirmed, both ARMv6 and ARMv7:** dyld state 45 is notified before the current image's own initializer method; libobjc registers a single-image handler at state 45; Foundation's one non-lazy NSObject category is processed through the `+load` path at that point. Therefore this Foundation `+load` is scheduled before Foundation's own initializer table and before the main executable's first app `__ioinit`, after dependency initialization.
- **Confirmed for the inspected Foundation body:** `+load` reads environment flags and configures runtime diagnostic/platform flags; no direct C++ mangled imports or locale-ID query is present.
- **Confirmed for the inspected libSystem binary:** no libstdc++ dependency or direct C++ locale imports; this rules out a direct route in the image itself, not arbitrary behavior in every transitive system component.
- **Open:** the SDK image UUIDs are not yet matched against the exact runtime images loaded on the target device. UIKit/OpenGLES/CoreGraphics/OpenAL direct and private/transitive dependency closure is incomplete; the CoreGraphics Mach-O and private system components remain the next inventory items. The indirect behavior of all CoreFoundation APIs called by Foundation's +load is not exhaustively audited. Do not promote the current bounded negative findings to a whole-process guarantee.

## CoreGraphics framework Mach-O inventory — 2026-12-28

Pinned source remains `EachAndOther/Legacy-iOS-SDKs` commit `f188cd4e635c290c8a041ce857981c3d1baebdc9`.

| Slice | CPU/subtype | UUID | Slice file offset / size | `LC_ID_DYLIB` |
|---|---|---|---|---|
| ARMv6 | `0x0C / 0x06` | `ab0aeb3ff5013a5cbcd93c47e6a93407` | `0x1000 / 1,952,288` | `/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics`, current 600.0.0 / compat 64.0.0 |
| ARMv7 | `0x0C / 0x09` | `65f6c8701b563542820a26b0dfc4f6a4` | `0x1DDE00 / 1,528,496` | same install name and version tuple |

File size is 3,544,491 bytes; Git blob SHA-1 is `d12b86826267bab43d7d718f15eacfe42ad1a894`.

The load-command and section-table scan of both slices found:
- no `__mod_init_func`;
- no Objective-C `__objc_nlclslist`, `__objc_nlcatlist`, `__objc_classlist` or `__objc_catlist` sections;
- no undefined Itanium C++ imports and no `ios_base::Init`, `std::locale::id::_M_id`, `has_facet`, `use_facet` or ctype-ID symbols.

Both architectures have the same direct load dependencies:
1. `/usr/lib/libz.1.dylib`
2. `/usr/lib/libicucore.A.dylib`
3. `/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation`
4. `/usr/lib/libgcc_s.1.dylib`
5. `/usr/lib/libSystem.B.dylib`

The 262-entry undefined-symbol table contains CF locale API references such as `_CFLocaleCopyCurrent`, `_CFLocaleCreate`, `_CFLocaleGetSystem`, `_CFLocaleGetValue`, `_kCFLocaleLanguageCode` and ICU's `_uloc_getLocaleForLCID`. These are CoreFoundation/ICU C APIs, not Itanium C++ libstdc++ locale facet-ID routines. No Objective-C non-lazy load-method list is present in this CoreGraphics image.

**Confirmed, both slices:** this CoreGraphics candidate has neither a C/C++ module-initializer section nor Objective-C class/category metadata lists, and has no direct C++ locale import. Its direct dependency closure is exactly the five libraries listed above.

**Open:** this does not exclude initializers or callbacks in CoreFoundation, ICU, zlib, `libSystem`'s private dependencies or other images loaded transitively. As with the preceding SDK candidates, these UUIDs are not yet matched against the target device's exact loaded images.

## UIKit's first private-framework dependencies — 2026-12-28

These are exact ARMv6/ARMv7 SDK images from the same pinned `EachAndOther/Legacy-iOS-SDKs` revision (`f188cd4e635c290c8a041ce857981c3d1baebdc9`). All five listed images were fetched as complete Fat Mach-O files, not inferred from framework names.

| Image | Git blob SHA-1 | File bytes | ARMv6 UUID | ARMv7 UUID | Init / ObjC class-category sections |
|---|---|---:|---|---|---|
| `PrivateFrameworks/IOSurface.framework/IOSurface` | `d1046bb839d30b89a1980d625706bb73e8755ad3` | 95,307 | `4e39172cddd33afb9538e9bb0d101a3e` | `ad50e71624583d06b891344d832f9b08` | none in either slice |
| `PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag` | `425643424dba82f4b31e7db2197481911f33b556` | 96,331 | `8bdda91e742e300db939fc6253ed3b2d` | `8c35c090bc373cb181fc26b961b8dba5` | none in either slice |
| `PrivateFrameworks/GraphicsServices.framework/GraphicsServices` | `a692c7319e6dd724eaaca22152df96eebf0d35c7` | 248,523 | `0e69b9bdbca03e269a6fb32c0eae3c64` | `b5a7e43e0cd630739f56c4649b90c874` | none in either slice |

Each binary was checked for `__mod_init_func`, `__objc_nlclslist`, `__objc_nlcatlist`, `__objc_classlist` and `__objc_catlist`; none of those sections exists in either slice. Their undefined symbol tables also contain no mangled Itanium C++ imports or direct libstdc++ locale-ID symbols.

Direct dependencies (identical for V6/V7):

- **IOSurface:** CoreFoundation, IOKit, `libgcc_s`, `libSystem`.
- **MobileKeyBag:** Security, IOKit, CoreFoundation, `libgcc_s`, `libSystem`.
- **GraphicsServices:** AudioToolbox, IOKit, IOMobileFramebuffer, CoreFoundation, CoreGraphics, AppSupport, CoreTelephony, `libstdc++`, `libgcc_s`, `libSystem`.

GraphicsServices is notable because it explicitly depends on `libstdc++.6.dylib`, unlike IOSurface and MobileKeyBag. The scanned undefined symbol table contains CFPropertyList/CFReadStream imports but no mangled C++ symbols; its own load-command/section data shows no module initializer and no Objective-C class/category list. The mere LC_LOAD_DYLIB dependency therefore does not prove a direct call to libstdc++'s lazy locale-ID path.

**Confirmed:** all three candidates have no own module initializer or Objective-C class/category registration lists in either architecture. GraphicsServices nevertheless adds `IOMobileFramebuffer`, `CoreTelephony`, `AppSupport` and libstdc++ to the transitive dependency graph.

**Open:** IOKit, IOMobileFramebuffer, AppSupport, CoreTelephony and the rest of the transitive graph remain to be inspected; SDK UUIDs are still not matched to target-device runtime images.

## UIKit's IOKit / IOMobileFramebuffer / AppSupport dependency layer — 2026-12-28

All three are complete Fat Mach-O files from the same pinned iPhoneOS 4.3 SDK revision `f188cd4e635c290c8a041ce857981c3d1baebdc9`.

| Image | Git blob SHA-1 | File bytes | ARMv6 UUID | ARMv7 UUID | Relevant sections in both slices |
|---|---|---:|---|---|---|
| `Frameworks/IOKit.framework/Versions/A/IOKit` | `0e4680c04566f20927a3e0ce66a07dddb32a7670` | 850,764 | `8d19aa04937633138526059ab3c3a3d5` | `80ae313ad69d3363935c88e51a11862d` | no `__mod_init_func`, no Objective-C class/category lists |
| `PrivateFrameworks/IOMobileFramebuffer.framework/IOMobileFramebuffer` | `fd3eb5ff2d32c06459a4d711fcea6cfea6b093a9` | 62,937 | `f8acf6a15e5d3baab0945ab97de0a5e8` | `683f321680763e519d61541170ba2133` | no `__mod_init_func`, no Objective-C class/category lists |
| `PrivateFrameworks/AppSupport.framework/AppSupport` | `33f472cb3b8dd77364c321466c01185f4fadb6c5` | 740,997 | `09357d8e9f563d479b8e253573e2d531` | `0217468bd9f839229a47910b7816b3d5` | ordinary `__objc_classlist` (112 bytes) and `__objc_catlist` (16 bytes); no non-lazy lists; no `__mod_init_func` |

None of the three undefined symbol tables imports mangled Itanium C++ names or direct `std::locale::id::_M_id`, `ios_base::Init`, `has_facet` or `use_facet` symbols.

Direct dependencies in both slices:

- **IOKit:** CoreFoundation, `libz.1.dylib`, `libgcc_s.1.dylib`, `libSystem.B.dylib`.
- **IOMobileFramebuffer:** CoreFoundation, private CoreSurface, IOKit, CoreGraphics, `libgcc_s.1.dylib`, `libSystem.B.dylib`.
- **AppSupport:** IOKit, `libsqlite3.dylib`, Foundation, CoreFoundation, `libobjc.A.dylib`, Security, SystemConfiguration, `libicucore.A.dylib`, CoreGraphics, `libgcc_s.1.dylib`, `libSystem.B.dylib`.

AppSupport's ordinary Objective-C class/category lists are not the non-lazy `__objc_nlclslist` / `__objc_nlcatlist` sections consumed by the early `+load` preparation path. Since those non-lazy lists are absent in both slices, ordinary metadata alone does not establish a pre-initializer `+load` callback. Its full section table also has no `__mod_init_func`.

**Confirmed:** IOKit and IOMobileFramebuffer have no own C/C++ initializer or Objective-C class/category metadata lists. AppSupport has ordinary class/category metadata but no non-lazy lists and no module initializer. No direct C++ locale-ID route is imported by these images.

**Open:** IOMobileFramebuffer adds private CoreSurface to the graph; AppSupport also adds sqlite3, Security, SystemConfiguration and ICU. Those images and the other UIKit dependencies remain to be checked. SDK UUIDs remain candidates rather than proven target-device identities.


## Private CoreSurface framework Mach-O — 2026-12-29

Pinned source: EachAndOther/Legacy-iOS-SDKs@f188cd4e635c290c8a041ce857981c3d1baebdc9. Exact image: `iPhoneOS4.3.sdk/System/Library/PrivateFrameworks/CoreSurface.framework/CoreSurface`.

| Slice | CPU/subtype | UUID | Universal-file offset / slice size | `LC_ID_DYLIB` |
|---|---|---|---|---|
| ARMv6 | `0x0C / 0x06` | `c687b1ec5b6f332783d0980dbaeb7ad7` | `0x1000 / 22,688` | `/System/Library/PrivateFrameworks/CoreSurface.framework/CoreSurface` |
| ARMv7 | `0x0C / 0x09` | `7b83cd757da73e6e826693c29296d3fa` | `0x7000 / 22,688` | same install name |

The complete universal file is 51,360 bytes; Git blob SHA-1 is `9d338629b9013eb60946e53c073d0ce73feb0664`. Both slices have 14 load commands and the same eight-section layout: `__TEXT,__text`, `__picsymbolstub4`, `__stub_helper`, `__cstring`, plus `__DATA,__nl_symbol_ptr`, `__la_symbol_ptr`, `__cfstring` and `__const`. Neither slice contains `__mod_init_func`, any Objective-C class/category list (ordinary or non-lazy), or an Objective-C metadata section.

Both architectures have the same four direct dylib dependencies:

1. `/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation`
2. `/System/Library/PrivateFrameworks/IOSurface.framework/IOSurface`
3. `/usr/lib/libgcc_s.1.dylib`
4. `/usr/lib/libSystem.B.dylib`

The dynamic symbol table records 53 undefined symbols in each slice. The names resolve to CoreFoundation dictionary/retain APIs, IOSurface and IOSurfaceAccelerator C APIs, CF constant-string/allocator/boolean data, `kIOSurfaceCoreSurfaceLegacy`, and `dyld_stub_binder`. The two architecture tables match; neither contains an Itanium-mangled C++ import or direct `ios_base::Init`, `std::locale::id::_M_id`, `has_facet`, `use_facet` or ctype-ID helper.

**Confirmed, both ARM slices:** this CoreSurface SDK image contributes no own C/C++ module initializer and no Objective-C class/category registration or early `+load` list. Its import table has no direct C++ locale/facet route. The load-command dependency on IOSurface and CoreFoundation is not, by itself, evidence that either API calls the libstdc++ lazy-ID machinery.

**Open:** this is a bounded negative result for the CoreSurface image only. CoreFoundation/IOSurface indirect callback behavior and exact SDK UUID identity against the target device's loaded images remain separate questions. The remaining graph still includes CoreTelephony, Security, SystemConfiguration, sqlite3, liblockdown and other UIKit/system dependencies.


## CoreTelephony framework initializer inventory — 2026-12-29

Pinned source: EachAndOther/Legacy-iOS-SDKs at commit f188cd4e635c290c8a041ce857981c3d1baebdc9. Exact image: iPhoneOS4.3.sdk/System/Library/Frameworks/CoreTelephony.framework/CoreTelephony (public Frameworks path, not PrivateFrameworks).

| Slice | CPU/subtype | UUID | Universal-file offset / slice size | LC_ID_DYLIB |
|---|---|---|---|---|
| ARMv6 | 0x0C / 0x06 | 45b18e9342903ea2b47ba585c525bd56 | 0x1000 / 560,352 | /System/Library/Frameworks/CoreTelephony.framework/CoreTelephony |
| ARMv7 | 0x0C / 0x09 | bc7470708aa231fc8e24133b90f9ec32 | 0x8A000 / 555,168 | same install name |

The complete universal file is 1,120,416 bytes; Git blob SHA-1 is 209ad09742ea740dbc2b39fdbbf271505bbdefa8. Both slices have 21 sections and 20 load commands. The sole relevant early-registration section is __DATA,__mod_init_func, size 12 bytes (three function pointers) in each architecture. There are no Objective-C class/category lists, including __objc_nlclslist / __objc_nlcatlist, in either slice.

The three initializer pointers resolve as follows (the low Thumb bit is shown in the raw pointer; target address is even):

| Ordinal | ARMv6 raw pointer → target | ARMv7 raw pointer → target | Defined initializer symbol |
|---:|---|---|---|
| 1 | 0x2A761 → 0x2A760 | 0x298E1 → 0x298E0 | __GLOBAL__I__ZN14MmsContentTypeD2Ev |
| 2 | 0x2DEC9 → 0x2DEC8 | 0x2D165 → 0x2D164 | __GLOBAL__I__ZN11MmsMimePartC2EPKvjPKc |
| 3 | 0x34C39 → 0x34C38 | 0x33EAD → 0x33EAC | __GLOBAL__I_kMmsParameterNameQ |

Direct dependencies (identical in V6/V7):

1. /usr/lib/libsqlite3.dylib
2. /System/Library/Frameworks/CoreFoundation.framework/CoreFoundation
3. /System/Library/PrivateFrameworks/AppSupport.framework/AppSupport
4. /usr/lib/libobjc.A.dylib
5. /System/Library/Frameworks/Foundation.framework/Foundation
6. /System/Library/Frameworks/Security.framework/Security
7. /System/Library/PrivateFrameworks/MobileInstallation.framework/MobileInstallation
8. /usr/lib/libstdc++.6.dylib
9. /usr/lib/libgcc_s.1.dylib
10. /usr/lib/libSystem.B.dylib

The undefined-symbol tables contain 390 entries in ARMv6 and 374 in ARMv7. Both import C++ string and stream APIs, including std::string construction/copy/append/assign/destruction, basic_istringstream<char>, basic_ostringstream<char>, narrow stream insertion/extraction helpers, allocation/deallocation and exception helpers. Examples include __ZNSsC1EPKcRKSaIcE, __ZNSsC1ERKSs, __ZNSt19basic_istringstreamIcSt11char_traitsIcESaIcEEC1ERKSsSt13_Ios_Openmode, __ZNSt19basic_ostringstreamIcSt11char_traitsIcESaIcEEC1ESt13_Ios_Openmode and __ZSt16__ostream_insertIcSt11char_traitsIcEERSt13basic_ostreamIT_T0_ES6_PKS3_i. The two architectures also import __DefaultRuneLocale; no direct mangled locale-ID / ios_base::Init / has_facet / use_facet / ctype-ID symbol was found in the enumerated undefined-symbol names.

**Confirmed:** CoreTelephony is the first audited dependency in this branch with a non-empty module-initializer table (three entries per slice) and a substantial direct C++ string/stream ABI dependency. Unlike the preceding no-initializer candidates, it requires instruction-level initializer analysis before the early locale-ID question can be bounded.

**Open:** the three initializer bodies have not yet been followed through their helper calls. The C++ import table does not prove that the module initializers themselves invoke streams or allocate locale facet IDs. The image's direct libstdc++ dependency likewise proves load dependency only, not an actual early call path. The ten direct dependencies above expand the remaining graph, notably MobileInstallation and sqlite3. Exact SDK-vs-device UUID identity also remains Open.


## libstdc++ and CoreTelephony pre-app module initializers — paired ARMv6/ARMv7 trace (2026-12-29)

### Exact libstdc++ runtime image

Pinned source: EachAndOther/Legacy-iOS-SDKs at f188cd4e635c290c8a041ce857981c3d1baebdc9, path iPhoneOS4.3.sdk/usr/lib/libstdc++.6.0.9.dylib. Complete universal file: 1,534,928 bytes; Git blob SHA-1 d07a2c87ebf3df74016d4ec69b32afd74d0621b0. Both slices have LC_ID_DYLIB /usr/lib/libstdc++.6.dylib, matching CoreTelephony's dependency install name. Direct dependencies are /usr/lib/libSystem.B.dylib and /usr/lib/libgcc_s.1.dylib.

| Slice | UUID | Universal-file offset / size | __mod_init_func |
|---|---|---|---|
| ARMv7 | b2cac408951c3f3c9ba3cf563e54ce81 | 0x1000 / 694,544 | 0x4B654, 36 bytes, 9 pointers |
| ARMv6 | 1f0b199ef8fd388bbaed3eb6665d5b98 | 0xAC000 / 830,416 | 0x6C654, 36 bytes, 9 pointers |

The nine entries, in table order:

| Initializer target / static object | ARMv7 | ARMv6 |
|---|---:|---:|
| GNU allocator free-list static | 0x1C98 | 0x1B94 |
| pool allocator mutex | 0x1EFC | 0x1F48 |
| allocator free-list mutex | 0x2C28 | 0x33C0 |
| safe-base mutex | 0x59A4 | 0x7828 |
| locale-cache mutex | 0x7EEC | 0xB06C |
| moneypunct<char,false>::intl static | 0x258F8 | 0x36F40 |
| moneypunct<wchar_t,false>::intl static | 0x3B2D4 | 0x57254 |
| emergency mutex | 0x42244 | 0x61F48 |
| EH globals static | 0x426EC | 0x625EC |

### Locale facet guards versus ctype ID

The two moneypunct static-initialization helpers walk twelve guard-byte addresses apiece and set each byte to 1 if it is still zero. Symbol-table and address cross-checking identifies exactly 24 guard variables: twelve for narrow-character facets and twelve for wide-character facets.

| Ordinal | Narrow facet-ID guard | Wide facet-ID guard |
|---:|---|---|
| 1 | moneypunct<char,false>::id | moneypunct<wchar_t,false>::id |
| 2 | moneypunct<char,true>::id | moneypunct<wchar_t,true>::id |
| 3 | money_get<char>::id | money_get<wchar_t>::id |
| 4 | money_put<char>::id | money_put<wchar_t>::id |
| 5 | numpunct<char>::id | numpunct<wchar_t>::id |
| 6 | num_get<char>::id | num_get<wchar_t>::id |
| 7 | num_put<char>::id | num_put<wchar_t>::id |
| 8 | __timepunct<char>::id | __timepunct<wchar_t>::id |
| 9 | time_put<char>::id | time_put<wchar_t>::id |
| 10 | time_get<char>::id | time_get<wchar_t>::id |
| 11 | messages<char>::id | messages<wchar_t>::id |
| 12 | collate<char>::id | collate<wchar_t>::id |

The exact guard-address ranges are V7 narrow 0x505F0–0x50648 (8-byte stride), V7 wide 0x50690–0x506E8, V6 narrow 0x715F0–0x71648, and V6 wide 0x71690–0x716E8. All 24 corresponding __ZGVNSt...2idE guard symbols exist in each slice.

Crucially, the public std::ctype<char>::id object is not one of those 24 guards. Its symbol __ZNSt5ctypeIcE2idE is at V7 0x4F418 and V6 0x70418, both in __DATA,__common (zero-fill). The wide counterpart is at V7 0x4F41C and V6 0x7041C, also in __common. Neither slice has a __ZGVNSt5ctypeIcE2idE guard (nor a ctype<wchar_t> guard), and neither ctype ID object appears as a __mod_init_func target.

The two moneypunct helpers only test/set these guard bytes; they do not call a facet constructor, stream constructor, std::locale::id::_M_id, std::locale::_S_initialize_once, std::locale::_S_initialize, has_facet, or use_facet. Thus libstdc++ performs early guard-byte initialization for 24 other locale facet IDs, but the inspected DSO startup path does not assign the public narrow ctype ID or create its guard.

### CoreTelephony's three static-initialization helpers

Each CoreTelephony __mod_init_func wrapper invokes its __Z41__static_initialization_and_destruction_0ii helper with initialize_p=1 and priority=0xFFFF. Each wrapper and its helper were checked separately in both architectures.

| Initializer | ARMv6 wrapper → helper | ARMv7 wrapper → helper | Confirmed helper work |
|---|---|---|---|
| __GLOBAL__I__ZN14MmsContentTypeD2Ev | 0x2A760 → 0x2A6F0 | 0x298E0 → 0x29870 | Calls GNU hash_map<std::string,...> constructor (0x2A704 → 0x2A3F0; 0x29886 → 0x29578) and registers three destructors with __cxa_atexit. |
| __GLOBAL__I__ZN11MmsMimePartC2EPKvjPKc | 0x2DEC8 → 0x2DE60 | 0x2D164 → 0x2D0FC | Calls std::string(const char*, allocator) (V6 callsite 0x2DE96; V7 0x2D134) and registers two destructors. |
| __GLOBAL__I_kMmsParameterNameQ | 0x34C38 → 0x34C00 | 0x33EAC → 0x33E78 | Initializes its static data and registers one destructor with __cxa_atexit. |

Across these six helper bodies (three per architecture), there is no call to an istringstream / ostringstream constructor, ios_base::Init, std::locale::id::_M_id, std::locale::_S_initialize_once, std::locale::_S_initialize, has_facet, use_facet, or the ctype ID object. CoreTelephony's imported string-stream APIs therefore establish a runtime dependency/use outside these three module initializers, not execution from the startup path.

### Bounded conclusion

**Confirmed in the pinned SDK images, both ARMv6 and ARMv7:** loading CoreTelephony causes the libstdc++ image's nine module initializers to run before CoreTelephony's three. The two locale-related runtime initializers set guard bytes for 24 other facet IDs; they do not touch std::ctype<char>::id, which is a zero-fill __common object without a corresponding guard symbol in this image. CoreTelephony's three initializers build a hash map, construct one string, initialize one static datum and register destructors; none of their traced calls reaches stream construction or the ctype/locale-ID helper path.

**Open:** this bounds only the startup work in these two pinned SDK images. It does not exclude calls from other earlier-loaded system images, Objective-C callbacks in other dependencies, indirect platform services, or a mismatch between SDK UUIDs and the target device's actual loaded system images. Continue the single dependency-closure workstream through the next unresolved direct dependency, Security.



## Security.framework startup/dependency image — paired ARMv6/ARMv7 check (2026-12-29)

Pinned source: EachAndOther/Legacy-iOS-SDKs at f188cd4e635c290c8a041ce857981c3d1baebdc9, path iPhoneOS4.3.sdk/System/Library/Frameworks/Security.framework/Security. Complete universal Mach-O file is 847,648 bytes; Git blob SHA-1 b397a886cccc685a0d6b1308fa3a150477f59503.

| Slice | CPU/subtype | UUID | Universal-file offset / size | LC_ID_DYLIB |
|---|---|---|---|---|
| ARMv6 | 0x0C / 0x06 | 1260177567c53700abbbe799911a331d | 0x1000 / 471,408 | /System/Library/Frameworks/Security.framework/Security |
| ARMv7 | 0x0C / 0x09 | 6599f42a910b3b31a0e1d98c883d61cb | 0x75000 / 368,416 | same install name |

Both slices have 14 load commands and 12 sections. The section-name layout is identical: __TEXT has __text, __picsymbolstub4, __stub_helper, __const and __cstring; __DATA has __nl_symbol_ptr, __la_symbol_ptr, __data, __const, __cfstring, __bss and __common. Neither slice has __mod_init_func or any __objc_* section (including ordinary or non-lazy class/category lists).

Direct dependencies are identical in both slices:
1. /System/Library/Frameworks/CoreFoundation.framework/CoreFoundation
2. /System/Library/Frameworks/IOKit.framework/Versions/A/IOKit
3. /usr/lib/libgcc_s.1.dylib
4. /usr/lib/libSystem.B.dylib

Each slice has 206 undefined symbols. The two tables contain no Itanium-mangled C++ imports; Security has no direct libstdc++ load dependency. The imports include CommonCrypto C entry points (_CCCrypt, _CCCryptorCreate/Update/Final/Release, _CCHmac and MD2/MD4/MD5/SHA-family functions), CoreFoundation collection/string/data/property-list/run-loop/stream APIs, IOKit service/connection APIs and ordinary libSystem routines. __DefaultRuneLocale is also imported as a C runtime locale-data symbol; it is not a std::locale facet or C++ ABI import.

**Confirmed, both ARM slices:** this Security SDK image contributes no own C/C++ module initializer, no Objective-C early class/category registration list, no direct C++/libstdc++ dependency, and no direct ctype/locale-ID helper import. Its CFWriteStream imports are CoreFoundation C APIs, not C++ iostream constructors.

**Open:** Security's transitive CoreFoundation/IOKit behavior is not analyzed by this bounded image check. Exact SDK-vs-device UUID identity remains Open; the remaining dependency closure still includes SystemConfiguration, sqlite3, MobileInstallation, AppSupport, liblockdown and other system images.



## MobileInstallation private framework startup/dependency image — paired ARMv6/ARMv7 check (2026-12-29)

Pinned source: EachAndOther/Legacy-iOS-SDKs at f188cd4e635c290c8a041ce857981c3d1baebdc9, path iPhoneOS4.3.sdk/System/Library/PrivateFrameworks/MobileInstallation.framework/MobileInstallation. Complete universal Mach-O file is 62,000 bytes; Git blob SHA-1 47a75334976de5b82f480c3d04a19640a6d30700.

| Slice | CPU/subtype | UUID | Universal-file offset / size | LC_ID_DYLIB |
|---|---|---|---|---|
| ARMv6 | 0x0C / 0x06 | 2109c67da49938af85439eaf140a0935 | 0x1000 / 29,248 | /System/Library/PrivateFrameworks/MobileInstallation.framework/MobileInstallation |
| ARMv7 | 0x0C / 0x09 | 94b6d6c5d9883175af26764567528127 | 0x9000 / 25,136 | same install name |

Both slices have 15 load commands and 11 sections. The section-name layout is identical: __TEXT has __text, __picsymbolstub4, __stub_helper, __cstring and __const; __DATA has __nl_symbol_ptr, __la_symbol_ptr, __cfstring, __const, __data and __bss. There is no __mod_init_func and no __objc_* section in either architecture.

Direct dependencies are identical in both slices:
1. /System/Library/Frameworks/CoreFoundation.framework/CoreFoundation
2. /System/Library/PrivateFrameworks/Bom.framework/Bom
3. /System/Library/Frameworks/Security.framework/Security
4. /usr/lib/libgcc_s.1.dylib
5. /usr/lib/libSystem.B.dylib

Each slice has 69 undefined symbols. The two tables contain no Itanium-mangled C++ imports and no direct locale/ctype/ios_base/streambuf helper import. MobileInstallation has no direct libstdc++ load dependency. Its import table is consistent with the C/Objective-C platform service layer; the load commands add Bom as the newly exposed private dependency.

**Confirmed, both ARM slices:** this MobileInstallation SDK image contributes no own C/C++ module initializer, no Objective-C early class/category registration list, no direct C++/libstdc++ dependency, and no direct ctype/locale-ID helper import.

**Open:** Bom.framework is a newly exposed direct dependency and is the next bounded image to inspect. CoreFoundation/Security transitive behavior, remaining AppSupport/SystemConfiguration/sqlite3/liblockdown dependencies and exact SDK-vs-device UUID identity remain Open.



## Bom private framework startup/dependency image — paired ARMv6/ARMv7 check (2026-12-29)

Pinned source: EachAndOther/Legacy-iOS-SDKs at f188cd4e635c290c8a041ce857981c3d1baebdc9, path iPhoneOS4.3.sdk/System/Library/PrivateFrameworks/Bom.framework/Bom. Complete universal Mach-O file is 355,056 bytes; Git blob SHA-1 353d7f8996f6e4f6c3a567d5b658c129c0db7b12.

| Slice | CPU/subtype | UUID | Universal-file offset / size | LC_ID_DYLIB |
|---|---|---|---|---|
| ARMv6 | 0x0C / 0x06 | 819e3ecc4d6e35f68c24083eb7843aeb | 0x1000 / 175,040 | /System/Library/PrivateFrameworks/Bom.framework/Bom |
| ARMv7 | 0x0C / 0x09 | b178e3efb4d733c694bd5a55e57a314f | 0x2C000 / 174,832 | same install name |

Both slices have 15 load commands and 12 sections. The section-name layout is identical: __TEXT has __text, __picsymbolstub4, __stub_helper, __cstring and __const; __DATA has __nl_symbol_ptr, __la_symbol_ptr, __mod_term_func, __data, __const, __cfstring and __bss. There is no __mod_init_func and no __objc_* section in either architecture.

There is one __mod_term_func pointer (not an initializer):
- ARMv6: section address/file offset 0x2036C, raw pointer 0x107F, Thumb target 0x107E, symbol __destroyBufferPool.
- ARMv7: section address/file offset 0x20360, raw pointer 0x1AB1, Thumb target 0x1AB0, symbol __destroyBufferPool.

This is the image termination cleanup callback for the buffer pool. It is not executed as a pre-application module initializer.

Direct dependencies are identical in both slices:
1. /System/Library/Frameworks/CoreFoundation.framework/CoreFoundation
2. /usr/lib/libz.1.dylib
3. /usr/lib/libbz2.1.0.dylib
4. /usr/lib/libgcc_s.1.dylib
5. /usr/lib/libSystem.B.dylib

The undefined-symbol tables contain 205 entries in ARMv6 and 202 in ARMv7. Neither table has Itanium-mangled C++ imports or direct locale/ctype/ios_base/streambuf helpers; Bom has no direct libstdc++ load dependency. It imports CoreFoundation C stream APIs (CFReadStream / CFWriteStream), property-list, data, collection and string routines, plus zlib/bzip2, filesystem and libSystem routines. These CF stream calls are not C++ iostream constructors.

**Confirmed, both ARM slices:** Bom contributes no own C/C++ module initializer, no Objective-C early class/category registration list, no direct C++/libstdc++ dependency, and no direct ctype/locale-ID helper import. Its only constructor-like lifecycle section is absent; the single __mod_term_func entry instead points to __destroyBufferPool.

**Open:** Bom's CoreFoundation, compression-runtime and System transitive behavior is not analyzed by this bounded image check. The remaining graph includes SystemConfiguration, sqlite3, AppSupport and liblockdown; exact SDK-vs-device UUID identity remains Open.



## SystemConfiguration framework startup/dependency image — paired ARMv6/ARMv7 check (2026-12-29)

Pinned source: EachAndOther/Legacy-iOS-SDKs at f188cd4e635c290c8a041ce857981c3d1baebdc9, path iPhoneOS4.3.sdk/System/Library/Frameworks/SystemConfiguration.framework/SystemConfiguration. Complete universal Mach-O file is 724,128 bytes; Git blob SHA-1 5bcaaadee44b1ada2891c1c6f1c56bd5070ea55b.

| Slice | CPU/subtype | UUID | Universal-file offset / size | LC_ID_DYLIB |
|---|---|---|---|---|
| ARMv6 | 0x0C / 0x06 | ab934115d10c3e3cbe3cfbd30e3d2e2f | 0x2000 / 396,896 | /System/Library/Frameworks/SystemConfiguration.framework/SystemConfiguration |
| ARMv7 | 0x0C / 0x09 | 1d73b8a159363f96bb9c039655c5eae6 | 0x64000 / 314,528 | same install name |

Both slices have 13 load commands and 11 sections. The section-name layout is identical: __TEXT has __text, __picsymbolstub4, __stub_helper, __cstring and __const; __DATA has __nl_symbol_ptr, __la_symbol_ptr, __cfstring, __const, __data and __bss. Neither slice has __mod_init_func or any __objc_* section (ordinary or non-lazy class/category lists). No __mod_term_func is present either.

Direct dependencies are identical in both slices:
1. /System/Library/Frameworks/CoreFoundation.framework/CoreFoundation
2. /usr/lib/libgcc_s.1.dylib
3. /usr/lib/libSystem.B.dylib

Each slice has 345 undefined symbols. Neither table contains Itanium-mangled C++ imports, direct locale/ctype/ios_base/streambuf helpers, or a libstdc++ load dependency. The only name matched by a broad locale-text search is __DefaultRuneLocale, a C runtime rune-data symbol. The remaining imports are CoreFoundation and libSystem C APIs used for network/interface/configuration service and system access.

**Confirmed, both ARM slices:** this SystemConfiguration SDK image contributes no own C/C++ module initializer, no Objective-C early class/category registration list, no termination callback, no direct C++/libstdc++ dependency, and no direct ctype/locale-ID helper import.

**Open:** its CoreFoundation indirect behavior remains outside this image-level check. The remaining graph includes sqlite3, AppSupport, liblockdown and other system images; exact SDK-vs-device UUID identity remains Open.



## libsqlite3.dylib startup/dependency image — paired ARMv6/ARMv7 check (2026-12-29)

Pinned source: EachAndOther/Legacy-iOS-SDKs at f188cd4e635c290c8a041ce857981c3d1baebdc9, path iPhoneOS4.3.sdk/usr/lib/libsqlite3.dylib. Complete universal Mach-O file is 884,912 bytes; Git blob SHA-1 7b4ab683160c9baf61512268990ccdd0ce3a9bbd.

| Slice | CPU/subtype | UUID | Universal-file offset / size | LC_ID_DYLIB |
|---|---|---|---|---|
| ARMv6 | 0x0C / 0x06 | 561f3469373535b88723584b6415443c | 0x2000 / 508,784 | /usr/lib/libsqlite3.dylib |
| ARMv7 | 0x0C / 0x09 | 8a41cc6a6d9332308bc415d27577fd24 | 0x80000 / 360,624 | same install name |

Both slices have 12 load commands and 10 sections. The section-name layout is identical: __TEXT has __text, __picsymbolstub4, __stub_helper, __cstring and __const; __DATA has __nl_symbol_ptr, __la_symbol_ptr, __data, __const and __bss. Neither slice has __mod_init_func, __mod_term_func or any __objc_* section.

Direct dependencies are identical in both slices:
1. /usr/lib/libgcc_s.1.dylib
2. /usr/lib/libSystem.B.dylib

Each slice has 89 undefined symbols. Neither table contains Itanium-mangled C++ imports, locale/ctype/ios_base/streambuf helpers, or a libstdc++ load dependency. There are no Objective-C metadata sections. The undefined imports are C runtime support only; the database engine's exported sqlite3 API does not create an initializer/import path to the C++ standard library.

**Confirmed, both ARM slices:** this sqlite3 SDK image contributes no own C/C++ module initializer, no Objective-C class/category registration or termination callback, no direct C++/libstdc++ dependency, and no direct ctype/locale-ID helper import.

**Open:** this image-level result does not exclude application calls into sqlite3 during some other image's initializer, but the sqlite3 DSO itself has no early C++ route. The remaining graph includes AppSupport's ICU dependency, liblockdown and other system images; exact SDK-vs-device UUID identity remains Open.



## libicucore.A.dylib startup/dependency image — paired ARMv6/ARMv7 check (2026-12-29)

Pinned source: EachAndOther/Legacy-iOS-SDKs at f188cd4e635c290c8a041ce857981c3d1baebdc9, path iPhoneOS4.3.sdk/usr/lib/libicucore.A.dylib. Complete universal Mach-O file is 3,298,416 bytes; Git blob SHA-1 ab98cd5e4469f1dcc83c1f5a51adb1ffacb4d464.

| Slice | CPU/subtype | UUID | Universal-file offset / size | LC_ID_DYLIB |
|---|---|---|---|---|
| ARMv7 | 0x0C / 0x09 | bada0c2725bb31a483d5adf9aaf1f8df | 0x1000 / 1,638,208 | /usr/lib/libicucore.A.dylib |
| ARMv6 | 0x0C / 0x06 | 7a3c3c7dc5ac3bb285938bf6f4b9610f | 0x194000 / 1,643,632 | same install name |

Both slices have 13 load commands and 10 sections. Their section-name layout is identical: __TEXT has __text, __picsymbolstub4, __stub_helper, __cstring and __const; __DATA has __nl_symbol_ptr, __la_symbol_ptr, __const, __data and __bss. There is no __mod_init_func, __mod_term_func, __objc_* section or LC_ROUTINES command in either slice.

Direct dependencies are identical in both slices:
1. /usr/lib/libstdc++.6.dylib
2. /usr/lib/libgcc_s.1.dylib
3. /usr/lib/libSystem.B.dylib

The undefined-symbol table contains 118 entries in ARMv7 and 141 in ARMv6. It has a small C++ ABI surface in both slices: __ZTVN10__cxxabiv117__class_type_infoE, __ZTVN10__cxxabiv120__si_class_type_infoE, __ZTVN10__cxxabiv121__vmi_class_type_infoE, __ZdaPv, __ZdlPv and __Znam. These are RTTI vtables and allocation/deallocation operators; there are no direct std::locale, ios_base, ctype, has_facet, use_facet, streambuf, basic_istream or basic_ostream imports. The image also imports _setlocale and __DefaultRuneLocale, both C runtime locale interfaces/data rather than C++ facet-ID symbols.

**Confirmed, both ARM slices:** ICU directly loads libstdc++ and uses a limited C++ ABI for RTTI/allocation, but contributes no own C/C++ module initializer, Objective-C early class/category registration, termination callback or LC_ROUTINES initializer. No direct ctype/locale-ID helper is imported. Therefore its mere libstdc++ dependency does not add another pre-app constructor path; libstdc++'s own nine module initializers are the runtime startup work already traced above.

**Open:** ordinary later API-time ICU calls and indirect function-pointer routes from images not yet traced remain outside this no-constructor result. The CoreFoundation `LC_ROUTINES` path has now been checked separately below. AppSupport/liblockdown paths, remaining system images and exact SDK-vs-device UUID identity remain Open.



## liblockdown.dylib exact SDK image and startup/dependency audit (2026-12-29)

The exact binary exists in the pinned SDK at iPhoneOS4.3.sdk/usr/lib/liblockdown.dylib (it is not a PrivateFrameworks/Lockdown.framework image). Source: EachAndOther/Legacy-iOS-SDKs at f188cd4e635c290c8a041ce857981c3d1baebdc9. Complete universal Mach-O file is 157,712 bytes; Git blob SHA-1 6c1712a7202bf44c5e3be788e46d7850bef2e12a.

| Slice | CPU/subtype | UUID | Universal-file offset / size | LC_ID_DYLIB |
|---|---|---|---|---|
| ARMv7 | 0x0C / 0x09 | 14c89b7346433c1f8675f454531f6ca3 | 0x1000 / 71,664 | /usr/lib/liblockdown.dylib |
| ARMv6 | 0x0C / 0x06 | 811f722bd9ce398e80c0eb378107ea99 | 0x14000 / 75,792 | same install name |

Both slices have 15 load commands and 12 sections. The section-name layout is identical: __TEXT has __text, __picsymbolstub4, __stub_helper, __cstring and __const; __DATA has __nl_symbol_ptr, __la_symbol_ptr, __cfstring, __const, __data, __bss and __common. Neither slice has __mod_init_func, __mod_term_func, any __objc_* section or LC_ROUTINES.

Direct dependencies are identical in both slices:
1. /System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag
2. /System/Library/Frameworks/CoreFoundation.framework/CoreFoundation
3. /System/Library/Frameworks/Security.framework/Security
4. /usr/lib/libgcc_s.1.dylib
5. /usr/lib/libSystem.B.dylib

Each slice has 136 undefined symbols. Neither table contains Itanium-mangled C++ imports, locale/ctype/ios_base/streambuf helpers, _setlocale, or __DefaultRuneLocale. There is no direct libstdc++ dependency.

The defined data symbols _kLockdownLocaleKey (V7 0x8AA8 / V6 0x9AA8), _kLockdownSupportedLocalesKey (V7 0x8AB4 / V6 0x9AB4), and _kLockdownUserSetLocaleKey (V7 0x8BBC / V6 0x9BBC) are locale-related protocol key constants in the data/constant area. Their names describe values exchanged with the Lockdown service; they are not C++ locale facet IDs, initialization functions, or calls to setlocale.

**Confirmed, both ARM slices:** the actual liblockdown.dylib in this SDK contributes no own C/C++ module initializer, no Objective-C early class/category registration, no termination callback, no LC_ROUTINES initializer, no direct C++/libstdc++ dependency and no direct ctype/locale-ID helper path. Its locale-named exports are static key data only.

**Open:** liblockdown's direct MobileKeyBag, CoreFoundation and Security dependencies are separate images; MobileKeyBag, CoreFoundation and Security have their own bounded image checks recorded above. This result does not exclude other earlier system images calling Lockdown APIs at runtime. Exact SDK-vs-device UUID identity remains Open.



## libgcc_s.1.dylib exception runtime startup/dependency image — paired ARMv6/ARMv7 check (2026-12-29)

Pinned source: EachAndOther/Legacy-iOS-SDKs at f188cd4e635c290c8a041ce857981c3d1baebdc9, path iPhoneOS4.3.sdk/usr/lib/libgcc_s.1.dylib. Complete universal Mach-O file is 56,144 bytes; Git blob SHA-1 efcb18baa85029e063cac6511554b441fce6f8f9.

| Slice | CPU/subtype | UUID | Universal-file offset / size | LC_ID_DYLIB |
|---|---|---|---|---|
| ARMv6 | 0x0C / 0x06 | 3fad368231a939018623ab94b13df8f4 | 0x1000 / 27,760 | /usr/lib/libgcc_s.1.dylib |
| ARMv7 | 0x0C / 0x09 | a2631ac302f4310dae8367939e16b7c2 | 0x8000 / 23,376 | same install name |

Both slices have 11 load commands and 8 sections. __TEXT contains __text, __picsymbolstub4, __stub_helper and __cstring; __DATA contains __nl_symbol_ptr, __la_symbol_ptr, __data and __bss. Neither slice has __mod_init_func, __mod_term_func or any __objc_* section.

The only direct dependency in both slices is /usr/lib/libSystem.B.dylib. The undefined-symbol tables contain 17 entries in ARMv6 and 16 in ARMv7. Neither table contains Itanium-mangled C++ imports or locale/ctype/ios_base/streambuf helpers. There is no direct libstdc++ dependency.

**Confirmed, both ARM slices:** libgcc_s itself contributes no own C/C++ module initializer, no Objective-C early class/category registration, no termination callback, no direct C++/libstdc++ edge, and no direct ctype/locale-ID helper path. Its role in the examined chain is exception/unwind support; its remaining dependency is libSystem.

**Open:** libSystem.B.dylib is the next common runtime layer; its umbrella/re-export and actual initializer behavior must be checked separately. Exact SDK-vs-device UUID identity remains Open.



## libSystem.B.dylib umbrella initializer and libc handoff — paired ARMv6/ARMv7 trace (2026-12-29)

Pinned source: EachAndOther/Legacy-iOS-SDKs at f188cd4e635c290c8a041ce857981c3d1baebdc9, path iPhoneOS4.3.sdk/usr/lib/libSystem.B.dylib. This is a complete universal Mach-O image, not a text linker stub: 631,232 bytes; Git blob SHA-1 430d0f42111821fbb95b095d37f1e7a0293249d2.

| Slice | CPU/subtype | UUID | Universal-file offset / size | LC_ID_DYLIB |
|---|---|---|---|---|
| ARMv6 | 0x0C / 0x06 | 4f0e30bd1b4232378b86c802a246b31f | 0x1000 / 328,288 | /usr/lib/libSystem.B.dylib |
| ARMv7 | 0x0C / 0x09 | 33dcf9a403ae3fd5971d6030ada2fcab | 0x52000 / 295,360 | same install name |

Both slices have 26 load commands and 12 sections. The section-name layout is identical: __TEXT has __text, __picsymbolstub4, __stub_helper, __cstring and __const; __DATA has __nl_symbol_ptr, __la_symbol_ptr, __mod_init_func, __data, __const, __bss and __common. There is one __mod_init_func pointer per slice and no __mod_term_func, no __objc_* section and no LC_ROUTINES command.

The image has no LC_LOAD_DYLIB dependency commands. Instead, it exposes 16 LC_REEXPORT_DYLIB entries in both slices:
1. /usr/lib/system/libcache.dylib
2. /usr/lib/system/libcopyfile.dylib
3. /usr/lib/system/libdispatch.dylib
4. /usr/lib/system/libdnsinfo.dylib
5. /usr/lib/system/libdyld.dylib
6. /usr/lib/system/liblaunch.dylib
7. /usr/lib/system/libmacho.dylib
8. /usr/lib/system/libnotify.dylib
9. /usr/lib/system/libremovefile.dylib
10. /usr/lib/system/libsystem_blocks.dylib
11. /usr/lib/system/libsystem_c.dylib
12. /usr/lib/system/libsystem_dnssd.dylib
13. /usr/lib/system/libsystem_info.dylib
14. /usr/lib/system/libsystem_kernel.dylib
15. /usr/lib/system/libsystem_network.dylib
16. /usr/lib/system/libsystem_sandbox.dylib

The init-table pointers are:
- ARMv6: raw 0x1280, target 0x1280, symbol _libSystem_initializer. The next defined function is ___keymgr_initializer at 0x1368; the initializer body occupies 0xE8 bytes.
- ARMv7: raw 0x1421, Thumb target 0x1420, symbol _libSystem_initializer. The next defined function is ___keymgr_initializer at 0x14C4; the initializer body occupies 0xA4 bytes.

The paired instruction-level calls, in execution order, are:

| Operation | ARMv6 call PC / target | ARMv7 call PC / target |
|---|---|---|
| __libkernel_init | 0x1300 → 0x3516C | 0x146C → 0x2D174 |
| _bootstrap_init | 0x1304 → 0x351BC | 0x1470 → 0x2D1C4 |
| _mach_init | 0x1308 → 0x3521C | 0x1474 → 0x2D224 |
| _pthread_init | 0x130C → 0x3527C | 0x1478 → 0x2D284 |
| ___libc_init | 0x1330 → 0x350BC | 0x148C → 0x2D0C4 |
| ___keymgr_initializer | 0x1334 → 0x1368 | 0x1490 → 0x14C4 |
| __dyld_initializer | 0x1338 → 0x3512C | 0x1494 → 0x2D134 |
| _libdispatch_init | 0x133C → 0x3520C | 0x1498 → 0x2D214 |

The seven external targets resolve through the image's import stubs; ___keymgr_initializer is an internal direct call. The 45 undefined-symbol names include these low-level startup imports and pthread/mach/fork helpers. There are no Itanium-mangled C++ imports, no libstdc++ dependency, no locale/ctype/ios_base/streambuf/has_facet/use_facet helper imports, and no Objective-C metadata section.

**Confirmed, both ARM slices:** libSystem is a real umbrella Mach-O with a single early initializer. That initializer first brings up libkernel/bootstrap/mach/pthread services, then calls the imported ___libc_init, followed by keymgr, dyld and libdispatch initializers. It has no direct C++/locale route itself. The call to ___libc_init is an actual instruction-level edge into the re-exported libsystem_c layer, not a conclusion inferred from the umbrella load-command list.

**Open / next:** inspect the exact SDK target /usr/lib/system/libsystem_c.dylib in both ARM slices and trace ___libc_init plus its static initializers for setlocale, locale/ctype state, or further initializer callbacks. The remaining re-exported system libraries and exact SDK-vs-device UUID matching remain Open.



## libSystem umbrella initializer and libsystem_c locale-key path — paired ARMv6/ARMv7 trace (2026-12-29)

Pinned source: EachAndOther/Legacy-iOS-SDKs at f188cd4e635c290c8a041ce857981c3d1baebdc9. Images examined: iPhoneOS4.3.sdk/usr/lib/libSystem.B.dylib (universal Mach-O 631,232 bytes) and iPhoneOS4.3.sdk/usr/lib/system/libsystem_c.dylib.

### libSystem.B.dylib entry

Both ARM slices have exactly one __mod_init_func pointer, and no __objc_* sections:
- ARMv6: one pointer to 0x1280, exactly the start of __text.
- ARMv7: raw Thumb pointer 0x1421, target 0x1420, exactly the start of __text.

The section is one pointer (4 bytes) in each slice. The image is an umbrella that re-exports the lower system libraries, including libsystem_c; its own initializer makes the early bootstrap calls rather than providing the C library implementations itself.

The initializer's verified call sequence is the same in both architectures:
1. __libkernel_init
2. _bootstrap_init
3. _mach_init
4. _pthread_init
5. ___libc_init
6. local ___keymgr_initializer
7. __dyld_initializer
8. _libdispatch_init

The targets were resolved against the image's __picsymbolstub4 / indirect-symbol table, not inferred from proximity. No direct C++ mangled call, stream constructor, locale facet resolver or ctype-ID address appears in this initializer body. The important next edge is the explicit call into ___libc_init in libsystem_c.

### libsystem_c.dylib: ___libc_init and ___xlocale_init

The libsystem_c image itself has no __mod_init_func and no __objc_* startup sections. Nevertheless, libSystem calls its exported ___libc_init directly:
- ARMv6 ___libc_init: 0x33F8.
- ARMv7 ___libc_init: 0x3874.

The ___libc_init body contains seven direct internal calls in each architecture. Their resolved target addresses are:
- ARMv6: 0x6B3BC, 0x1C9B8, 0x6B1F4, 0x5EAA0, 0x1BF10, 0x69E5C, 0x6AB22.
- ARMv7: 0x69D78, 0x1D34C, 0x692E0, 0x5CA78, 0x1C8D8, 0x6671C, 0x68BA8.

One of these is confirmed as ___xlocale_init:
- ARMv6: 0x5EAA0.
- ARMv7: 0x5CA78.

The ___xlocale_init routine is short (V6 0x5EAA0–0x5EAD0; V7 0x5CA78–0x5CAAC). Its body checks the locale-specific pthread-key state and calls the pthread key initialization helper; it does not call setlocale, a C++ std::locale/ios_base routine, a stream constructor, has_facet/use_facet, or a ctype facet-ID resolver. This is a per-thread locale-state key setup, not evidence that std::ctype<char>::id has been assigned.

The C library also contains a __DATA,__constrw section whose exact first 12 bytes are 52 75 6E 65 4D 61 67 41 4E 4F 4E 45 (ASCII RuneMagANONE). This is locale/rune data, not a table of executable constructor pointers. Do not treat the section name as a module-init list: the actual __mod_init_func section is absent from libsystem_c.

### Bounded result and remaining edge

**Confirmed:** libSystem does run a real pre-application initializer. It bootstraps libkernel, bootstrap, Mach, pthread, libc, keymgr, dyld and libdispatch. The libc initialization path reaches ___xlocale_init, which establishes pthread-specific locale state but does not directly assign or resolve std::ctype<char>::id.

**Correction / superseded:** the V6 target list above was preliminary and incorrect; use the verified paired call census in the later section. All seven direct ___libc_init callees are now symbol-resolved in both slices and their relevant bodies have been traced. The remaining Open boundary is the broader set of libSystem re-exported images and exact SDK-vs-device UUID matching.



## libsystem_c.dylib bootstrap reached from libSystem — paired ARMv6/ARMv7 trace and correction (2026-12-29)

Pinned source: EachAndOther/Legacy-iOS-SDKs at f188cd4e635c290c8a041ce857981c3d1baebdc9, path iPhoneOS4.3.sdk/usr/lib/system/libsystem_c.dylib. Complete universal Mach-O file is 1,416,256 bytes; Git blob SHA-1 9441b388a5666afd54b01a950b77649e40b7fb5e.

| Slice | CPU/subtype | UUID | Universal-file offset / size | LC_ID_DYLIB |
|---|---|---|---|---|
| ARMv6 | 0x0C / 0x06 | 7eff3c4d4a943901aee81beef2b02406 | 0x1000 / 702,672 | /usr/lib/system/libsystem_c.dylib |
| ARMv7 | 0x0C / 0x09 | a7077267b6743ed3bbdd86d4380c75d9 | 0xAE000 / 703,552 | same install name |

Both slices have 12 load commands and 13 sections. Each has __TEXT code/stubs/strings/constants and __DATA __nl_symbol_ptr, __la_symbol_ptr, __data, __const, __constrw, __common and __bss. There is no __mod_init_func, no __mod_term_func, no __objc_* section and no LC_ROUTINES command. The only direct dylib dependency in both slices is /usr/lib/libSystem.B.dylib. Each slice has 234 undefined symbols; there are no Itanium-mangled C++ imports. The image defines C locale functions such as _setlocale, _loadlocale and ___xlocale_init, but these are C runtime symbols, not std::locale/facet-ID APIs.

### Correction: actual ___libc_init call census

The preceding preliminary note correctly identified seven calls in each architecture, but its ARMv6 target-address list was incorrect. Direct branch decoding from the pinned function bytes gives the following exact call census. The ARMv7 target list previously recorded was correct; the ARMv6 list below supersedes the earlier one.

| Order | ARMv6 call PC → target | ARMv7 call PC → target | Resolved target / evidence |
|---:|---|---|---|
| 1 | 0x3402 → 0x6B3BC | 0x3886 → 0x69D78 | __program_vars_init |
| 2 | 0x340C → 0x1C9B8 | 0x3890 → 0x1D34C | __libc_fork_init |
| 3 | 0x341A → 0x6B1F4 | 0x389E → 0x692E0 | __init_clock_port |
| 4 | 0x341E → 0x5EAA0 | 0x38A2 → 0x5CA78 | ___xlocale_init |
| 5 | 0x3424 → 0x1BF10 | 0x38A8 → 0x1C8D8 | ___guard_setup |
| 6 | 0x342A → 0x69E5C | 0x38AE → 0x6671C | ___malloc_entropy_setup |
| 7 | 0x3432 → 0x6AB22 | 0x38B6 → 0x68BA8 | _getenv |

The ARMv6 ___libc_init body returns at 0x3442; its later neighboring routine begins at 0x3450. In particular, the BL at 0x3462 (target 0x6B34C, ___error) is in that neighboring routine, not in ___libc_init, and must not be added to this call census. The ARMv7 ___libc_init continues past the nlist entry at 0x38AC: it makes the calls at 0x38AE and 0x38B6, then returns at 0x38C8. Truncating the scan at the next nlist symbol would omit these last two real calls.

For the V6 _getenv call at 0x3432, the preceding PC-relative literal sequence resolves r0 to the string at 0x72F78: ASCII `TET_EXECUTE` followed by NUL. The ARMv7 function has no corresponding direct _getenv call in this body.

### ___xlocale_init: pthread-key setup, not setlocale or a C++ facet query

The call at order 4 is confirmed in both slices:
- ARMv6: ___xlocale_init 0x5EAA0–0x5EAD0; BLX at 0x5EABC targets 0x60E70, exact symbol _pthread_key_init_np.
- ARMv7: ___xlocale_init 0x5CA78–0x5CAAC; BL at 0x5CA98 targets 0x5EBF0, exact symbol _pthread_key_init_np.

The function checks the existing pthread-specific locale-key state, uses _pthread_key_init_np to establish the key when required, stores the resulting key/state and returns. There is no call from either ___xlocale_init body to _setlocale, _loadlocale, std::locale, ios_base::Init, ctype<char>::id, has_facet, use_facet or a C++ stream constructor. This confirms an early C-library per-thread locale-state bootstrap; it does not prove or imply assignment of the separate C++ std::ctype<char>::id object.

### Correction to the rune-data label

The earlier wording that called the __constrw prefix an ASCII “RuneMagic” signature was imprecise. In both slices the exact first 12 bytes are `52 75 6E 65 4D 61 67 41 4E 4F 4E 45`, which decode to `RuneMagANONE`. __constrw is read-only locale/rune data, not an executable constructor-pointer section; the Mach-O section table independently confirms that __mod_init_func is absent.

**Confirmed, both ARM slices:** libsystem_c has no own initializer table, Objective-C early-load metadata or C++ ABI imports. It is nevertheless entered before the app initializer array because libSystem's _libSystem_initializer directly calls ___libc_init. That bootstrap calls ___xlocale_init, which establishes pthread-specific C locale state via _pthread_key_init_np but does not call setlocale or a C++ facet/ID resolver.

**Open:** the remaining direct ___libc_init callees must still be traced through their smallest relevant bodies/callees, especially the unsymbolized internal targets and the setup helpers, before excluding an indirect C ctype or setlocale route. Other libSystem re-exported libraries and exact SDK-vs-device UUID matching also remain Open.



## All seven libsystem_c bootstrap callees resolved — paired ARMv6/ARMv7 trace (2026-12-29)

The seven direct targets from ___libc_init are now resolved by the pinned image's nlist and their bounded function bodies were checked in both slices. This closes the earlier “unsymbolized target” status: V6 0x1C9B8 is __libc_fork_init; V7 0x6671C is ___malloc_entropy_setup; V7 0x68BA8 is _getenv.

| Order | Target | ARMv6 VA | ARMv7 VA | Confirmed role / relevant data |
|---:|---|---:|---:|---|
| 1 | __program_vars_init | 0x6B3BC | 0x69D78 | Saves process argument/environment pointers into _NXArgv_pointer, _NXArgc_pointer, _environ_pointer, ___progname_pointer and __mh_execute_header_pointer. V6 globals 0x8C944–0x8C954; V7 0x8BADC–0x8BAEC. No callees. |
| 2 | __libc_fork_init | 0x1C9B8 | 0x1D34C | Writes the three fork callback slots __libSystem_atfork_prepare / __libSystem_atfork_parent / __libSystem_atfork_child. V6 slots 0x8864C / 0x88650 / 0x88654; V7 0x877E4 / 0x877E8 / 0x877EC. No callees. |
| 3 | __init_clock_port | 0x6B1F4 | 0x692E0 | Calls host_get_clock_service, semaphore_create and abort; stores _clock_port and _clock_sem (V6 0x84D78 / 0x84D74; V7 0x83F10 / 0x83F0C). |
| 4 | ___xlocale_init | 0x5EAA0 | 0x5CA78 | Initializes the C-library per-thread locale key; exact paired state/callback evidence below. |
| 5 | ___guard_setup | 0x1BF10 | 0x1C8D8 | Reads /dev/urandom and seeds ___stack_chk_guard (V6 0x83C18; V7 0x82DB0); uses string/number parsing, open/read/close. |
| 6 | ___malloc_entropy_setup | 0x69E5C | 0x6671C | Parses the malloc_entropy setting and updates _malloc_entropy (V6 0x84D30; V7 0x83EC8); uses string/number parsing and arc4random. The V7 nlist symbol __malloc_vprintf at 0x66804 is the next function, not part of this initializer callee. |
| 7 | _getenv | 0x6AB22 | 0x68BA8 | Calls __NSGetEnviron and ___findenv. The V6 caller supplies the string TET_EXECUTE at 0x72F78. |

The setup-specific direct calls were resolved as follows:

- __init_clock_port: V6 PCs 0x6B206 / 0x6B21E / 0x6B226 → host_get_clock_service / semaphore_create / abort; V7 PCs 0x692F2 / 0x69308 / 0x6930E → the same three routines.
- ___guard_setup: V6 uses strstr, strchr, strlcpy, strtoull, open$NOCANCEL, read$NOCANCEL and close$NOCANCEL at PCs 0x1BF28, 0x1BF34, 0x1BF48, 0x1BF62, 0x1BFA2, 0x1BFB4, 0x1BFBC; V7 the corresponding PCs are 0x1C8F0, 0x1C8FC, 0x1C90E, 0x1C926, 0x1C970, 0x1C984, 0x1C98C.
- ___malloc_entropy_setup: V6 calls strstr/strchr/strlcpy/strtoull and arc4random at PCs 0x69E6A, 0x69E76, 0x69E8A, 0x69EA4, 0x69EDE, 0x69EE8, 0x69EFA and 0x69F00. V7 equivalents are 0x6672A, 0x66736, 0x6674A, 0x66762, 0x667A8, 0x667B2, 0x667CE and 0x667D4.
- _getenv: V6 calls __NSGetEnviron at 0x6AB2A then ___findenv at 0x6AB34; V7 calls them at 0x68BB0 and 0x68BBA.

### Exact C locale key state and key registration

___xlocale_init computes the address of ___locale_key from a PC-relative literal in each slice and checks its initial sentinel:

| Item | ARMv6 | ARMv7 |
|---|---:|---:|
| ___locale_key address | 0x84CAC | 0x83E44 |
| Initial value | 0xFFFFFFFF | 0xFFFFFFFF |
| ___pthread_tsd_first address | 0x84CEC | 0x83E84 |
| First word in ___pthread_tsd_first | 0x0000000A | 0x0000000A |
| ___xlocale_release callback pointer | 0x5F41D (Thumb) | 0x5D339 (Thumb) |
| _pthread_key_init_np target | 0x60E70 | 0x5EBF0 |
| Call PC from ___xlocale_init | 0x5EABC | 0x5CA98 |

When ___locale_key is still 0xFFFFFFFF, the code follows the ___pthread_tsd_first pointer to its first-word key number (10), stores that key number into ___locale_key, and calls _pthread_key_init_np with the key state and ___xlocale_release callback. The key initializer's own direct calls are lock operations only: V6 0x60EBC → _OSSpinLockLock and 0x60F04 → _OSSpinLockUnlock; V7 0x5EC1A/0x5EC80/0x5ECB2 → __spin_lock and 0x5EC42/0x5ECE6/0x5ECFC → __spin_unlock. It does not call setlocale, _loadlocale, ___global_locale, __CurrentRuneLocale, __DefaultRuneXLocale, C++ std::locale, ios_base::Init, ctype<char>::id, has_facet, use_facet or a stream constructor.

### Locale-reference census within the seven bootstrap callees

PC-relative literal-plus-PC references were resolved against both slice symbol tables. Outside ___xlocale_init's explicit ___locale_key / ___pthread_tsd_first accesses, the six other callees reference process argument globals, atfork callback slots, clock service state, ___stack_chk_guard, /dev/urandom strings, malloc_entropy state and environment lookup. No direct reference to ___global_locale, __CurrentRuneLocale, __DefaultRuneXLocale, ___c_locale, or any C++ facet-ID object was found in those six bodies. They also contain no direct call to setlocale, _loadlocale, setrunelocale, _pthread_key_init_np, a C++ locale helper or a C++ stream constructor.

**Confirmed, both ARM slices:** all seven direct ___libc_init callees are now symbol-resolved. The only early locale-specific action in this seven-callee set is creation/registration of the C-library pthread-specific locale key 10 via ___xlocale_init. The other six targets initialize process args, fork hooks, clock/stack-guard/malloc entropy and environment state. This does not assign or resolve std::ctype<char>::id.

**Open:** this closes the direct ___libc_init callee set, not the whole process startup graph. Other libSystem re-exported system images can have earlier initializers or callbacks; exact SDK-vs-device UUID matching is still Open. Continue with the next direct bootstrap dependency: /usr/lib/system/libsystem_kernel.dylib and its __libkernel_init path.


## libsystem_kernel.dylib: __libkernel_init and _mach_init bootstrap path — paired ARMv6/ARMv7 trace (2026-12-29)

Pinned source: EachAndOther/Legacy-iOS-SDKs at f188cd4e635c290c8a041ce857981c3d1baebdc9, path iPhoneOS4.3.sdk/usr/lib/system/libsystem_kernel.dylib. Complete universal Mach-O file is 325,760 bytes; Git blob SHA-1 86631cb465b4a0a4991dba06327d40c42325d3fc.

| Slice | CPU/subtype | UUID | Universal-file offset / size | LC_ID_DYLIB |
|---|---|---|---|---|
| ARMv6 | 0x0C / 0x06 | 832074c18f9e35ac86939c36f2006649 | 0x1000 / 178,496 | /usr/lib/system/libsystem_kernel.dylib |
| ARMv7 | 0x0C / 0x09 | a06ec84e53bf32098b63c0caebdb45b6 | 0x2D000 / 141,440 | same install name |

Both slices have 11 load commands and 8 sections: __TEXT __text/__cstring/__const and __DATA __nl_symbol_ptr/__const/__data/__common/__bss. There is no __mod_init_func, __mod_term_func or __objc_* section. The image has no LC_LOAD_DYLIB or LC_REEXPORT_DYLIB commands, no undefined symbols, and no direct C++/locale/rune import.

### __libkernel_init and MIG callback setup

libSystem's _libSystem_initializer calls __libkernel_init before _bootstrap_init, _mach_init, _pthread_init and ___libc_init. The real target in this image is:

| Slice | __libkernel_init entry | End |
|---|---:|---:|
| ARMv6 | 0x19040 | 0x19098 |
| ARMv7 | 0x10324 | 0x10364 |

The paired function bodies make one direct call to __mig_reply_port_callbacks: V6 PC 0x19074 → 0x4D4; V7 PC 0x10344 → 0x85C. The callback-registration routine is a short store-and-return body (V6 0x4D4–0x4F0; V7 0x85C–0x874) with no further calls. No locale/rune data or C++ helper appears in these bodies.

### _mach_init guard and _mach_init_doit

_mach_init uses its one-time guard and reaches _mach_init_doit only when the guard has not yet been set:

| Routine | ARMv6 | ARMv7 |
|---|---:|---:|
| _mach_init | 0x17C20–0x17C4C | 0xF520–0xF548 |
| _mach_init_doit | 0x17B9C–0x17C18 | 0xF4B8–0xF514 |

The paired _mach_init_doit bodies perform the following direct calls:

| Operation | ARMv6 PC → target | ARMv7 PC → target |
|---|---|---|
| Obtain task self port | 0x17BA4 → 0x1863C (_task_self_trap) | 0xF4BC → 0xFBD4 (_task_self_trap) |
| Obtain host self port | 0x17BB0 → 0x18648 (_host_self_trap) | 0xF4C6 → 0xFBE0 (_host_self_trap) |
| Set current pthread's Mach self state | 0x17BC0 → 0x524 (__pthread_set_self) | 0xF4D2 → 0x8B0 (__pthread_set_self) |
| Initialize MIG support | 0x17BC8 → 0x1892C (__mig_init) | 0xF4D8 → 0xFE54 (__mig_init) |

**Confirmed, both ARM slices:** the early libkernel bootstrap installs MIG reply-port callbacks; _mach_init then obtains task/host ports, sets pthread self state and initializes MIG. Neither __libkernel_init nor _mach_init/_mach_init_doit calls setlocale, xlocale, rune/ctype initialization, a C++ locale/facet resolver or a stream constructor. The libsystem_kernel image itself has no initializer table and no dependency imports that could supply a separate C++ startup path.

**Open / next:** libSystem's next initializer calls _bootstrap_init after __libkernel_init. Its exact implementation and any lower-level IPC/callback path have not yet been traced. Continue with the same pinned libSystem.B.dylib in both ARM slices; keep _pthread_init, remaining re-exported system images and SDK-vs-device UUID matching Open.


## liblaunch.dylib provider and exact _bootstrap_init behavior — paired ARMv6/ARMv7 trace (2026-12-29)

Pinned source: EachAndOther/Legacy-iOS-SDKs at f188cd4e635c290c8a041ce857981c3d1baebdc9, image iPhoneOS4.3.sdk/usr/lib/system/liblaunch.dylib, header iPhoneOS4.3.sdk/usr/include/mach/task_special_ports.h.

### Exact provider image

The call from libSystem.B.dylib's _libSystem_initializer to _bootstrap_init resolves to liblaunch.dylib, not libsystem_kernel.dylib. The exact universal Mach-O file is 96,528 bytes; Git blob SHA-1 0cd40fe4006923258243a196bcf0a57e83b4cbd2.

| Slice | CPU/subtype | UUID | Universal-file offset / size | LC_ID_DYLIB |
|---|---|---|---|---|
| ARMv6 | 0x0C / 0x06 | 2efd5c005dbb31419582046694877654 | 0x1000 / 51,584 | /usr/lib/system/liblaunch.dylib |
| ARMv7 | 0x0C / 0x09 | f5ccc8234aea3ebd9a88bd37f0fa23ae | 0xE000 / 39,184 | same install name |

Both slices have 13 load commands and 10 sections: __TEXT __text/__picsymbolstub4/__stub_helper/__cstring/__const and __DATA __nl_symbol_ptr/__la_symbol_ptr/__data/__const/__bss. There is no __mod_init_func, no __mod_term_func, no __objc_* section and no LC_ROUTINES command.

Direct dependencies in both slices:
1. /usr/lib/libgcc_s.1.dylib
2. /usr/lib/libSystem.B.dylib

Both slices have 68 undefined symbols. The undefined-symbol tables contain no Itanium-mangled C++ imports and no locale/ctype/rune/setlocale/ios_base/streambuf helpers. There is no direct libstdc++ dependency.

### _bootstrap_init exact calls, arguments and result branch

The nlist resolves the exact provider symbol:
- ARMv6 _bootstrap_init: VA 0x4C40, function extent 0x4C40–0x4C6C (44 bytes).
- ARMv7 _bootstrap_init: VA 0x314C, function extent 0x314C–0x316C (32 bytes).

The function's three call targets are resolved from the __picsymbolstub4 section's LC_DYSYMTAB indirect-symbol table, not by nearest-symbol guesswork:

| Operation | ARMv6 PC → stub / import | ARMv7 PC → stub / import |
|---|---|---|
| obtain current task's task port | 0x4C48 → 0x8978 / _task_self_trap | 0x3150 → 0x5978 / _task_self_trap |
| request the task special port | 0x4C58 → 0x8958 / _task_get_special_port | 0x315A → 0x5958 / _task_get_special_port |
| fatal error path | 0x4C64 → 0x8638 / _abort | 0x3160 → 0x5638 / _abort |

The SDK header defines TASK_BOOTSTRAP_PORT as integer 4, with the comment “Bootstrap environment for task”; its task_get_bootstrap_port(task, port) macro expands to task_get_special_port((task), TASK_BOOTSTRAP_PORT, (port)). The disassembly matches that API exactly:

- ARMv6 sets r1=4 at VA 0x4C50. A PC-relative literal at 0x4C68 contains 0x44F0; the ADD-PC instruction at 0x4C54 resolves the output pointer to VA 0x914C. The nlist identifies VA 0x914C as _bootstrap_port, initially zero.
- ARMv7 sets r1=4 at VA 0x3156. A PC-relative literal at 0x3168 contains 0x2FF0; the ADD-PC instruction at 0x3158 resolves the output pointer to VA 0x614C. The nlist identifies VA 0x614C as _bootstrap_port, initially zero.

Thus the effective call sequence in both slices is:

1. r0 = task_self_trap() — current task port.
2. r1 = TASK_BOOTSTRAP_PORT (4).
3. r2 = &_bootstrap_port (V6 0x914C; V7 0x614C).
4. task_get_special_port(r0, r1, r2).
5. If the Mach return code is zero, return normally with _bootstrap_port populated. If nonzero, call abort.

The failure/success split is visible in the function body, not inferred from the symbol name: ARMv6 compares r0 with zero at 0x4C5C and executes an EQ return at 0x4C60; the nonzero fall-through calls abort at 0x4C64. ARMv7's CBZ at 0x315E branches over the abort call to the normal return when r0==0; nonzero falls through to abort at 0x3160.

**Confirmed, both ARM slices:** the early libSystem _bootstrap_init edge initializes the process bootstrap port by asking the current task for TASK_BOOTSTRAP_PORT (flavor 4). The slot is _bootstrap_port (zero-initialized in the image); unsuccessful Mach lookup is fatal. The liblaunch image itself has no module initializer or Objective-C load list, no direct C++/libstdc++ dependency and no direct locale/rune/ctype route.

**Open / next:** the next call in libSystem.B.dylib's initializer is _mach_init (already traced through libsystem_kernel), followed by _pthread_init. Resolve the actual provider of _pthread_init and inspect its paired ARMv6/ARMv7 initialization path, with attention to thread-local state and any callback/locale interaction. Remaining libSystem re-exported images and exact SDK-vs-device UUID matching remain Open.



## libsystem_c _pthread_init: early thread/TSD bootstrap before ___libc_init — paired ARMv6/ARMv7 trace (2026-12-29)

Provider is the same pinned iPhoneOS 4.3 /usr/lib/system/libsystem_c.dylib documented above (blob SHA-1 9441b388a5666afd54b01a950b77649e40b7fb5e; ARMv6 UUID 7eff3c4d4a943901aee81beef2b02406; ARMv7 UUID a7077267b6743ed3bbdd86d4380c75d9). This function is called by libSystem.B.dylib's _libSystem_initializer after _mach_init and before ___libc_init.

### _pthread_init direct call census

| Operation / direct callee | ARMv6 call PC | ARMv7 call PC |
|---|---:|---:|
| _mach_host_self | 0x331D4 | 0x32C22 |
| _host_info | 0x331E8 | 0x32C2E |
| _printf (diagnostic path) | — | 0x32C3A |
| _pthread_attr_init | 0x33238 | 0x32C62 |
| __pthread_set_self | 0x33274 | 0x32C8A |
| __pthread_keys_init | 0x33278 | 0x32C8E |
| _sysctl | 0x332AC (BLX immediate) | 0x32CAA |
| _mach_thread_self | 0x332C8 | 0x32CB6 |
| __pthread_create | 0x332E0 | 0x32CC8 |
| __init_cpu_capabilities | — | 0x32CD8 |
| __get_cpu_capabilities | 0x332F8 | 0x32CDC |
| _mach_port_deallocate | 0x33340 | 0x32D0E |
| __pthread_fork_child_postinit | 0x33344 | 0x32D12 |
| _mig_init | 0x3334C (BLX immediate) | 0x32D18 |
| ___bsdthread_register | 0x33394 | 0x32D48 |
| ___thread_selfid | 0x33398 | 0x32D4C |
| _printf (diagnostic path) | 0x333BC (BLX immediate) | 0x32D6E |

Function extents: ARMv6 _pthread_init 0x33198–0x33428 (656 bytes); ARMv7 _pthread_init 0x32BF8–0x32DDC (484 bytes).

The direct PC-relative global references resolved in the function body belong to pthread/thread bootstrap state: _pthreadsize, default/minimum/maximum scheduling priority, __pthread_attr_default, __thread, ___pthread_head, __pthread_list_lock, __spin_tries, _workq_targetconc and __pthread_start. The paired references do not target ___global_locale, ___locale_key, ___c_locale, __CurrentRuneLocale or __DefaultRuneXLocale. The function has no direct call to setlocale, _loadlocale, ___xlocale_init, a C++ locale/stream helper or a facet-ID resolver.

### __pthread_set_self and low-level thread-pointer installation

The __pthread_set_self wrapper is V6 0x32FC0–0x33018 and V7 0x32AD0–0x32B00. V6 calls ___bzero at PC 0x32FF4, then ___pthread_set_self at 0x33004; V7 calls _bzero at PC 0x32AE8, then ___pthread_set_self at 0x32AF2.

The actual _pthread_init callsite passes the primary __thread record as non-null r0: V6 the address is 0x892F4 (formed into r6 before `mov r0,r6` at PC 0x3326C); V7 the address is 0x8848C (formed by ADD-PC at 0x32C6E and retained through the call at 0x32C8A). The wrapper therefore follows its non-null path: it stores the record pointer in the record's +0x48 slot, forms r0=record+0x48, then calls the low-level setter. The wrapper's separate null-input fallback obtains the static __thread record; only when that record's +0x48 slot is already nonzero does that fallback call ___bzero for 0xCC4 bytes before storing the self pointer. That null-input fallback is not taken by the _pthread_init callsite. ___pthread_set_self itself is only four instructions: V6 VA 0x35DD4 executes mov r3,#2; mov r12,#0x102; svc #0x80; bx lr. V7 VA 0x34BC8 has the corresponding Thumb sequence movs r0,#2; mov.w r12,#0x102; svc #0x80; bx lr.

This is the kernel thread-pointer/TLS-base setup path. It does not read or write ___locale_key, ___global_locale, __CurrentRuneLocale, or any C++ facet-ID object.

### __pthread_keys_init: static TSD range is already populated, legacy initializer branch skips

The exact helper extents are V6 0x60E2C–0x60E70 and V7 0x5EBBC–0x5EBF0. Its first operation reads ___pthread_tsd_first and compares it with the literal value 1; if it is not 1, the function returns immediately. Only the legacy value-1 path writes a replacement TSD range (start=5, end=10, max=10).

The actual pinned SDK data are already initialized as follows:

| TSD global | ARMv6 address / initial value | ARMv7 address / initial value |
|---|---|---|
| ___pthread_tsd_first | 0x84CEC / 0x0000000A | 0x83E84 / 0x0000000A |
| ___pthread_tsd_start | 0x84CF0 / 0x00000100 | 0x83E88 / 0x00000100 |
| ___pthread_tsd_end | 0x84CF4 / 0x00000300 | 0x83E8C / 0x00000300 |
| ___pthread_tsd_max | 0x84CF8 / 0x0000000A | 0x83E90 / 0x0000000A |

Therefore the actual __pthread_keys_init call from _pthread_init observes first=10, not 1, and takes the immediate return path in both architectures. It does not rewrite these TSD globals. This also establishes that the key number 10 later consumed by ___xlocale_init is present statically before the later C-locale key registration.

The later ___xlocale_init path remains as recorded above: it changes ___locale_key from 0xFFFFFFFF to TSD key 10 and registers ___xlocale_release via _pthread_key_init_np. That is a distinct step after _pthread_init, inside ___libc_init; do not merge the two initialization moments.

**Confirmed, both ARM slices:** _pthread_init initializes pthread/thread bookkeeping and the main thread pointer, while the TSD table's range is already statically defined. Its __pthread_keys_init helper skips the fallback initializer because ___pthread_tsd_first is already 10. The early _pthread_init/___pthread_set_self/__pthread_keys_init path does not assign or resolve std::ctype<char>::id and has no direct call/reference to the C locale globals or rune-locale pointer. The C locale TSD key 10 is registered later by ___xlocale_init.

**Open:** this bounds only the direct _pthread_init body and the targeted self/TSD helpers traced here. Other libSystem re-exported images and any independent early callbacks remain to be checked; exact SDK-vs-device UUID matching also remains Open. The next planned system-library boundary is still the broader libSystem re-export closure (e.g. libdispatch/workqueue, libsystem_info and related images); keep that separate from this now-bounded pthread-init body.


## libSystem ___keymgr_initializer registers dyld DWARF-unwind image callbacks — paired ARMv6/ARMv7 trace (2026-12-29)

___keymgr_initializer is the next internal call in libSystem.B.dylib's _libSystem_initializer after ___libc_init and before __dyld_initializer / _libdispatch_init. Exact entries: V6 0x1368–0x13B8 (80 bytes); V7 0x14C4–0x14FC (56 bytes).

Direct calls in order:

| Operation | ARMv6 PC → target | ARMv7 PC → target |
|---|---|---|
| obtain/lock process-wide keymgr pointer (key 0x12E) | 0x1378 → 0x33D20 | 0x14CC → 0x2BD7C |
| store/unlock process-wide keymgr pointer | 0x1388 → 0x15E0 | 0x14D8 → 0x1660 |
| register dyld add-image callback | 0x1394 → stub 0x3513C / __dyld_register_func_for_add_image | 0x14E0 → stub 0x2D144 / __dyld_register_func_for_add_image |
| register dyld remove-image callback | 0x13A0 → stub 0x3514C / __dyld_register_func_for_remove_image | 0x14E8 → stub 0x2D154 / __dyld_register_func_for_remove_image |

The callback function pointers resolve to:

| Callback | ARMv6 | ARMv7 |
|---|---:|---:|
| _dwarf2_unwind_dyld_add_image_hook | 0x13B8 | 0x14FC |
| _dwarf2_unwind_dyld_remove_image_hook | 0x33BD8 | 0x2BCB4 |

The initializer's first process-wide key argument is literal 0x12E in both architectures. It installs the keymgr state and registers the two DWARF2 unwind callbacks with dyld; it does not call locale, rune, C++ facet-ID or stream functions.

### Add-image callback

_dwarf2_unwind_dyld_add_image_hook has extents V6 0x13B8–0x140C and V7 0x14FC–0x1534. It allocates a 0x28-byte bookkeeping object with calloc(1, 0x28), then enters the keymgr process-wide pointer list through __keymgr_get_and_lock_processwide_ptr_2 and __keymgr_set_and_unlock_processwide_ptr. The observed calls are V6 calloc at 0x13D0 and keymgr helper at 0x13EC; V7 calloc at 0x1508, get/lock at 0x1520 and set/unlock at 0x152C. This is image-unwind bookkeeping on the dyld add-image notification path, not C++ locale/facet initialization.

### Remove-image callback

_dwarf2_unwind_dyld_remove_image_hook has extents V6 0x33BD8–0x33D20 and V7 0x2BCB4–0x2BD7C. It removes the image's unwind bookkeeping and has direct calls to ___cxa_finalize, __keymgr_get_and_lock_processwide_ptr_2, _dladdr, _abort, __keymgr_set_and_unlock_processwide_ptr and _free; there are also indirect callback/destructor calls through saved function pointers. The ___cxa_finalize call is in the image-removal callback, not in ___keymgr_initializer or the add-image callback. It is a later image-unload/finalization path and is not executed merely by registering the callback during the early initializer.

**Confirmed, both ARM slices:** ___keymgr_initializer sets up a process-wide keymgr entry and registers dyld add/remove image callbacks for DWARF2 unwind bookkeeping. The add-image callback allocates and links an unwind-record object; the remove-image callback later removes it and performs image finalization. Neither the initializer nor the traced add-image callback calls setlocale, xlocale, rune/ctype initialization, std::locale/ios_base, a C++ stream constructor or a facet-ID resolver. The ___cxa_finalize operation belongs to the remove-image callback and must not be misreported as an early constructor call.

**Open / next:** the next call in _libSystem_initializer is __dyld_initializer, followed by _libdispatch_init. Trace __dyld_initializer and its image-registration effects separately; retain SDK-vs-device UUID matching and the remaining re-exported system-image closure as Open.

## libdyld __dyld_initializer: thread-helper lookup and confirmed no-op TLV initializer — paired ARMv6/ARMv7 trace (2026-12-29)

Pinned source: EachAndOther/Legacy-iOS-SDKs revision f188cd4e635c290c8a041ce857981c3d1baebdc9.
- usr/lib/system/libdyld.dylib: universal Mach-O 42,176 bytes; blob SHA-1 de169454d0c7ec08a0130e19e8d6672bd107afd5. ARMv6 UUID 82131c729088313ead186fc36d16fbcd (slice offset 0x1000, size 17,584); ARMv7 UUID 41a7b5e5d9983449ab33affed0f635ad (offset 0x6000, size 17,600).
- usr/lib/dyld: universal Mach-O 465,056 bytes; blob SHA-1 4e00d5710638ce5c8bca2559633fc94a55a2df4c. ARMv6 UUID 052095a806f33890bdeea9f444024d7b (offset 0x1000, size 229,424); ARMv7 UUID bb9bfc7d242331d29a79adf7ef7aaa18 (offset 0x3A000, size 227,488).

### libdyld initializer calls dyld's thread-helper registration entry

The paired __dyld_initializer extents in libdyld are V6 0x1840–0x188C and V7 0x1940–0x1970. The sequence is:
1. dyldGlobalLockInitialize (V6 PC 0x184C → 0x0FD4; V7 PC 0x1946 → 0x1340).
2. __dyld_func_lookup (V6 PC 0x185C → 0x1034; V7 PC 0x1950 → 0x138C), with the exact cstring __dyld_register_thread_helpers at libdyld VA 0x1FA4 and a stack output slot for the returned function pointer.
3. If lookup returns non-null, indirect call through r3 (V6 PC 0x1874; V7 PC 0x195C), with r0 formed as the address 0x2054 — the LibSystemHelpers table in libdyld's __DATA,__data section. The first table word at 0x2054 is version 8 in both slices.
4. _tlv_initializer (V6 PC 0x1878 → 0x1B64; V7 PC 0x195E → 0x1B64).

The __dyld_func_lookup wrapper is a small indirect-dispatch stub: V6 0x1034–0x1048; V7 0x138C–0x13A0. The string and returned target are distinct: the symbol implementation resolved in the dyld executable is the internal C++ routine below, not a local function named exactly like the external lookup string.

### dyld's resolved thread-helper implementation

The dyld executable contains the internal function __ZL21registerThreadHelpersPKN4dyld16LibSystemHelpersE (demangles to the translation-unit-local registerThreadHelpers(dyld::LibSystemHelpers const*)):
- ARMv6 VA 0x2FE081B4, extent 60 bytes to 0x2FE081F0.
- ARMv7 VA 0x2FE083E4, extent 60 bytes to 0x2FE08420.

Important correction to the decoding convention: this function is Thumb code in both CPU slices, including the ARMv6 executable. Do not decode the V6 function as A32 merely because the Mach-O CPU subtype is ARMv6.

Both bodies store the incoming helper-table pointer through a dyld data pointer, set a helper-registration flag, read the first table word (version), and compare it with 4. For version >4 they load the callback at helper-table offset +0x2C, call it indirectly with r0=&local-key and r1=0, and, if the callback returns zero, call ___Unwind_SjLj_SetThreadKey with that key:
- ARMv6: callback BLX at PC 0x2FE081D8; success-path call ___Unwind_SjLj_SetThreadKey at PC 0x2FE081E0 → 0x2FE08C2A.
- ARMv7: callback BLX at PC 0x2FE08408; success-path call at PC 0x2FE0840E → 0x2FE08E5C.

The helper-table version passed by libdyld is 8, so the version>4 branch is reachable. The exact runtime target/value supplied at helper-table offset +0x2C has not yet been resolved: the corresponding __data word is zero in the static SDK file and may be populated through Mach-O relocation/binding. Keep the callback's exact identity Open until the external relocation table is decoded; do not label it pthread_key_create solely from the call signature.

### _tlv_initializer is an actual one-instruction return stub

In libdyld.dylib, _tlv_initializer is exactly one return instruction in each slice:
- ARMv6: VA 0x1B64, bytes 1E FF 2F E1 (little-endian word 0xE12FFF1E, bx lr); the __text section ends at 0x1B68.
- ARMv7: VA 0x1B64, halfword 0x4770 (bx lr); the __text section ends at 0x1B66.

The adjacent exported TLV entry points are also return-only stubs: _dyld_register_tlv_state_change_handler at 0x1B5C and _dyld_enumerate_tlv_storage at 0x1B60 in both slices. Their V6 bodies are one A32 bx lr; V7 bodies are one Thumb bx lr. Thus this SDK's libdyld _tlv_initializer itself performs no TLS allocation, pthread-key creation, callback registration or C++ initialization.

**Confirmed, both slices:** __dyld_initializer requests __dyld_register_thread_helpers, supplies the version-8 LibSystemHelpers table, then calls a no-op _tlv_initializer. The matching dyld implementation is a 60-byte Thumb routine that stores the helper-table pointer and, for versions above 4, invokes a function pointer at table offset +0x2C to obtain a key used by ___Unwind_SjLj_SetThreadKey. The target of that table callback remains Open pending relocation/binding analysis. No locale/ctype/rune or C++ facet-ID operation has been identified in this helper-registration routine.

**Open / next:** decode the ARMv6 and ARMv7 LC_DYSYMTAB external/local relocation records affecting libdyld __DATA,__data VA 0x2080 (helper-table +0x2C), identify the exact callback imported or relocated there, then trace that callback and ___Unwind_SjLj_SetThreadKey. Also inspect dyld's __mod_init_func list as a separate early-startup boundary; retain remaining libSystem re-exported images and SDK-vs-device UUID matching as Open.



## dyld thread-helper lookup is registered, but the pinned libdyld helper slots are zero — paired ARMv6/ARMv7 consistency check (2026-12-29)

Pinned inputs:
- iPhoneOS 4.3 SDK dyld executable: usr/lib/dyld, universal file 465,056 bytes, blob SHA-1 4e00d5710638ce5c8bca2559633fc94a55a2df4c; ARMv6 UUID 052095a806f33890bdeea9f444024d7b, ARMv7 UUID bb9bfc7d242331d29a79adf7ef7aaa18.
- iPhoneOS 4.3 SDK libdyld: usr/lib/system/libdyld.dylib, universal file 42,176 bytes, blob SHA-1 de169454d0c7ec08a0130e19e8d6672bd107afd5; ARMv6 UUID 82131c729088313ead186fc36d16fbcd, ARMv7 UUID 41a7b5e5d9983449ab33affed0f635ad.

### The dyld function lookup table does contain the thread-helper registration name

The dyld executable's local data symbol __ZL10dyld_funcs is at V6 VA 0x2FE27494 and V7 VA 0x2FE26494. It is an array of 8-byte {name pointer, implementation pointer} records. In both slices, zero-based entry 15 contains:
- V6 name pointer 0x2FE2326C -> "__dyld_register_thread_helpers"; implementation pointer 0x2FE081B5 (Thumb entry for function body at 0x2FE081B4).
- V7 name pointer 0x2FE22304 -> "__dyld_register_thread_helpers"; implementation pointer 0x2FE083E5 (Thumb entry for function body at 0x2FE083E4).

Thus the exact lookup string used by libdyld is present in dyld's function table and maps to the already-traced 60-byte registerThreadHelpers function in both architecture slices. The conditional call in libdyld is not explained by an absent dyld function-table entry.

### Static LibSystemHelpers table has no callback fixup at +0x2C or +0x30

The libdyld local symbol __ZL8sHelpers is the table passed by __dyld_initializer at VA 0x2054 in both slices. Its first word is version 8. The relevant static words are:
- V6 and V7 VA 0x2080 (table +0x2C): 0x00000000.
- V6 and V7 VA 0x2084 (table +0x30): 0x00000000.

The slot check is not based only on raw zero bytes:
- The __DATA,__data section has zero classic section relocations in both slices.
- LC_DYSYMTAB has extreloff=0/nextrel=0 and locreloff=0/nlocrel=0.
- LC_DYLD_INFO bind and lazy-bind streams contain no bind for 0x2080 or 0x2084. Lazy binds for _pthread_key_create and _pthread_setspecific instead target the __la_symbol_ptr entries at 0x2024 and 0x203C.
- The decoded rebase stream skips 0x2080 and 0x2084; neither slot is a rebase location. The stream rebases the nonzero local pointers in sHelpers but leaves these two zero fields untouched.

The dyld registerThreadHelpers body checks the table version against 4, then loads table+0x2C and calls it indirectly without a null check (V6 BLX PC 0x2FE081D8; V7 BLX PC 0x2FE08408). With the raw SDK table's version 8 and zero +0x2C slot, the static libdyld/dyld pair therefore presents an apparent ABI/runtime inconsistency. Do not assert that the call actually completes on-device from these SDK files alone. The table's +0x30 slot is also zero, while the subsequent ___Unwind_SjLj_SetThreadKey helper body loads table+0x30 and calls it indirectly (V6 body 0x2FE08C2A–0x2FE08C58; V7 0x2FE08E5C–0x2FE08E8C; BLX PCs V6 0x2FE08C44, V7 0x2FE08E76). The key setter stores the supplied key in _sThreadChainKey and clears _sStaticThreadChain after the helper call.

Source corroboration only, not a substitute for the SDK bytes: the Apple-FOSS-Mirror dyld source defines LibSystemHelpers version-5 slots as pthread_key_create and pthread_setspecific at offsets +0x2C and +0x30, respectively; its registerThreadHelpers implementation creates the SjLj key and calls __Unwind_SjLj_SetThreadKey. That source snapshot is newer than the pinned SDK binaries, so use it to identify the intended ABI fields, not to assume the runtime values in these binaries.

**Confirmed:** the dyld function table maps __dyld_register_thread_helpers to the traced registerThreadHelpers implementation in both slices; the pinned libdyld table advertises version 8 but has no relocation/bind/rebase for its +0x2C and +0x30 slots, both of which remain zero in the static image. This is a reproducible binary-level inconsistency, not evidence that the callback is null at the actual device runtime. **Open:** determine whether the SDK's dyld and libdyld files are an exact runtime-compatible pair or whether the missing helper fields are supplied by another runtime image/version before the callback executes.

### dyld's own module initializer array is five entries

The dyld __DATA,__mod_init_func section is 0x14 bytes in both slices. Its five raw entries resolve to:
| Order | ARMv6 target | ARMv6 symbol | ARMv7 target | ARMv7 symbol |
|---:|---:|---|---:|---|
| 1 | 0x2FE07A24 | __GLOBAL__I__Z30coresymbolication_unload_imageP25CSCppDyldSharedMemoryPagePK11ImageLoader | 0x2FE07D04 | same |
| 2 | 0x2FE0950C | __GLOBAL__I__Z20addImagesToAllImagesjPK15dyld_image_info | 0x2FE097BC | same |
| 3 | 0x2FE095DC | ___guard_setup | 0x2FE0988C | same |
| 4 | 0x2FE0BF80 | __GLOBAL__I__ZN11ImageLoader27fgImagesUsedFromSharedCacheE | 0x2FE0BFC0 | same |
| 5 | 0x2FE18BA0 | __GLOBAL__I__ZN12_GLOBAL__N_115emergency_mutexE | 0x2FE18D9C | same |

These entries are now confirmed as the dyld executable's complete five-slot module initializer array, but their bodies/callees have not yet been audited for locale, ctype, or stream initialization. Keep them Open until each paired target is traced.

**Open / next:** disassemble the five dyld __mod_init_func targets in both ARM slices and record direct calls plus data writes. In particular, check whether any target mutates libdyld sHelpers or reaches locale/ctype/rune/ios_base/stream initialization. In the same bounded pass, reconcile the version-8 sHelpers / zero callback-slot discrepancy against the runtime image pairing; do not treat the later source snapshot as proof of the SDK runtime.



## dyld's five __mod_init_func entries: vector statics, stack guard and emergency mutex — paired ARMv6/ARMv7 trace (2026-12-29)

Pinned executable: iPhoneOS4.3.sdk/usr/lib/dyld from EachAndOther/Legacy-iOS-SDKs revision f188cd4e635c290c8a041ce857981c3d1baebdc9. Universal Mach-O 465,056 bytes; SHA-1 4e00d5710638ce5c8bca2559633fc94a55a2df4c; ARMv6 UUID 052095a806f33890bdeea9f444024d7b (slice offset 0x1000, size 229,424); ARMv7 UUID bb9bfc7d242331d29a79adf7ef7aaa18 (offset 0x3A000, size 227,488).

### Complete __mod_init_func list

The __DATA,__mod_init_func section is 0x14 bytes in both slices. Its five raw entries resolve as follows:

| Order | ARMv6 raw → target | ARMv6 initializer | ARMv7 raw → target | ARMv7 initializer |
|---:|---|---|---|---|
| 1 | 0x2FE07A25 → 0x2FE07A24 | __GLOBAL__I__Z30coresymbolication_unload_imageP25CSCppDyldSharedMemoryPagePK11ImageLoader | 0x2FE07D05 → 0x2FE07D04 | same |
| 2 | 0x2FE0950D → 0x2FE0950C | __GLOBAL__I__Z20addImagesToAllImagesjPK15dyld_image_info | 0x2FE097BD → 0x2FE097BC | same |
| 3 | 0x2FE095DD → 0x2FE095DC | ___guard_setup | 0x2FE0988D → 0x2FE0988C | same |
| 4 | 0x2FE0BF81 → 0x2FE0BF80 | __GLOBAL__I__ZN11ImageLoader27fgImagesUsedFromSharedCacheE | 0x2FE0BFC1 → 0x2FE0BFC0 | same |
| 5 | 0x2FE18BA0 → 0x2FE18BA0 | __GLOBAL__I__ZN12_GLOBAL__N_115emergency_mutexE (A32) | 0x2FE18D9D → 0x2FE18D9C | same (Thumb) |

The first four entries use Thumb code in both architecture slices. Entry 5 is ARM-state in V6 and Thumb in V7.

### Three per-translation-unit C++ static initializers

The three __GLOBAL__ wrappers for CoreSymbolication, dyld image-info storage, and ImageLoader shared-cache storage each call a TU-local function with the same mangled name __Z41__static_initialization_and_destruction_0ii. These are distinct functions at different addresses, not one shared routine:

| Translation unit | ARMv6 helper extent | ARMv7 helper extent | Direct calls in each helper |
|---|---|---|---|
| CoreSymbolication / dyld image state | 0x2FE078AC–0x2FE07A24 (376 B) | 0x2FE07B8C–0x2FE07D04 (376 B) | 9 × ___cxa_atexit |
| dyld image-info lists | 0x2FE094B0–0x2FE0950C (92 B) | 0x2FE09760–0x2FE097BC (92 B) | 2 × ___cxa_atexit |
| ImageLoader shared-cache lists | 0x2FE0BF24–0x2FE0BF80 (92 B) | 0x2FE0BF64–0x2FE0BFC0 (92 B) | 2 × ___cxa_atexit |

Each __cxa_atexit call is made with r1=0 and the dyld image-header handle in r2 (0x2FE00000 in the decoded SDK mapping). Before registration, the helper zeroes the static object's first three pointer-sized fields. The r0 destructor target and r3 object address resolve to these exact pairs:

| Static object | Destructor wrapper | ARMv6 cxa_atexit PC | ARMv7 cxa_atexit PC |
|---|---|---:|---:|
| dyld::sAllImages | ___tcf_0 | 0x2FE078D8 | 0x2FE07BBA |
| dyld::sImageRoots | ___tcf_1 | 0x2FE078EE | 0x2FE07BD0 |
| dyld::sImageFilesNeedingTermination | ___tcf_2 | 0x2FE07904 | 0x2FE07BE6 |
| dyld::sImageFilesNeedingDOFUnregistration | ___tcf_3 | 0x2FE0791A | 0x2FE07BFC |
| dyld::sAddImageCallbacks | ___tcf_4 | 0x2FE07930 | 0x2FE07C12 |
| dyld::sRemoveImageCallbacks | ___tcf_5 | 0x2FE07946 | 0x2FE07C28 |
| dyld::sSingleHandlers | ___tcf_6 | 0x2FE07976 | 0x2FE07C56 |
| dyld::sBatchHandlers | ___tcf_7 | 0x2FE079A8 | 0x2FE07C8A |
| dyld::sDylibOverrides | ___tcf_8 | 0x2FE079BE | 0x2FE07CA2 |

The second TU registers the two image-info vectors:
- dyld's sImageInfos: destructor ___tcf_0; cxa_atexit PC V6 0x2FE094D8 / V7 0x2FE0978A.
- dyld's sImageUUIDs: destructor ___tcf_1; cxa_atexit PC V6 0x2FE094EE / V7 0x2FE097A0.

The third TU registers:
- ImageLoader::fgDynamicImageReExports: destructor ___tcf_0; cxa_atexit PC V6 0x2FE0BF4C / V7 0x2FE0BF8E.
- ImageLoader::fgInterposingTuples: destructor ___tcf_1; cxa_atexit PC V6 0x2FE0BF62 / V7 0x2FE0BFA4.

These are real C++ global initializers and destructor registrations, but the identified objects are dyld/ImageLoader container state. The traced helper bodies' direct calls are the ___cxa_atexit registrations; the vector default state is initialized inline by zeroing the three pointer fields. No locale, ctype, rune, ios_base, stream, or std::ctype<char>::id resolver call is present in these helper bodies.

### ___guard_setup

The third mod-init entry is ___guard_setup (V6 0x2FE095DC–0x2FE09678; V7 0x2FE0988C–0x2FE09918). Its traced direct calls include _strncmp (V6 PC 0x2FE095EC; V7 PC 0x2FE0989C) and _arc4random (V6 PC 0x2FE0965A; V7 PC 0x2FE098FC); this is stack-guard setup. No locale/ctype/rune or C++ facet call appears in the body. Keep its file/syscall fallback details separate from the C++ static-initializer analysis.

### emergency_mutex constructor and indirect function-pointer resolution

The fifth initializer reaches the per-TU static helper with arguments r0=1 and r1=0xFFFF. Its indirect function pointer resolves through dyld's __nl_symbol_ptr:
- ARMv6: slot VA 0x2FE270B4 contains 0x2FE189B0, symbol __ZN9__gnu_cxx7__mutexC2Ev.
- ARMv7: slot VA 0x2FE260B4 contains Thumb pointer 0x2FE18C51, body symbol __ZN9__gnu_cxx7__mutexC2Ev at 0x2FE18C50.

The constructor receives the global emergency_mutex object:
- ARMv6 object symbol __ZN12_GLOBAL__N_115emergency_mutexE at 0x2FE4E964.
- ARMv7 same symbol at 0x2FE4D964.

The constructor body is V6 0x2FE189B0–0x2FE18A20 (112 bytes, ARM state) and V7 0x2FE18C50–0x2FE18C94 (68 bytes, Thumb). Both bodies copy an initialized mutex state into the global object and make no direct function calls. The separate __gnu_cxx::__mutex::lock / unlock methods later call _pthread_mutex_lock / _pthread_mutex_unlock respectively and throw on failure; those are not called by the early constructor.

### Result and remaining boundary

**Confirmed, both slices:** dyld's complete five-entry module initializer table establishes C++ startup for its own vector/list state and emergency mutex, plus stack-guard setup. The only direct C++ runtime registration calls in the three vector TUs are ___cxa_atexit; their exact globals and destructor wrappers are mapped above. The emergency mutex constructor is called indirectly and resolved to __gnu_cxx::__mutexC2Ev. None of the five initializer paths writes the libdyld sHelpers table, calls setlocale/xlocale, accesses rune/ctype state, invokes ios_base/stream initialization, or assigns/resolves std::ctype<char>::id.

This result does **not** make a global negative claim about all of dyld, all image callbacks, or other system libraries. In particular, libdyld's version-8 sHelpers table still has zero at +0x2C (0x2080) and +0x30 (0x2084), while dyld's registerThreadHelpers attempts to call those slots for version>4. None of the five dyld module initializer paths above accounts for filling them. The mismatch between the pinned SDK libdyld/dyld pair and the runtime helper ABI remains **Open**.

**Open / next:** trace libSystem's next initializer target _libdispatch_init in its actual provider image, both ARM slices, and determine whether its early state or callbacks touch TLS helpers, locale/rune/ctype state, or the libdyld sHelpers slots. Keep exact device-runtime UUID matching for dyld/libdyld Open; do not infer runtime compatibility from the SDK archive alone.



## libdispatch _libdispatch_init registers three static pthread TSD destructor slots — paired ARMv6/ARMv7 trace (2026-12-29)

Pinned source: EachAndOther/Legacy-iOS-SDKs revision f188cd4e635c290c8a041ce857981c3d1baebdc9.
- Image: iPhoneOS4.3.sdk/usr/lib/system/libdispatch.dylib; universal Mach-O 170,448 bytes; blob SHA-1 34f4411670891597bce0989fcc6f1854d8131239.
- ARMv6 UUID 6bfd5efd048e37198b83dbdcf7c78fd6 (slice offset 0x1A000, size 63,952).
- ARMv7 UUID 9a0511ad5ebc3db898f1f49ed1a73d34 (slice offset 0x1000, size 99,184).
- Both slices have no __mod_init_func section. Direct dylib dependencies are /usr/lib/libgcc_s.1.dylib and /usr/lib/libSystem.B.dylib.

### Exact libSystem-to-libdispatch entry

libSystem.B.dylib's _libSystem_initializer calls _libdispatch_init last, after __dyld_initializer:
- ARMv6 libSystem stub 0x3520C, lazy pointer 0x480F8; indirect-symbol table resolves the import name to _libdispatch_init.
- ARMv7 stub 0x2D214, lazy pointer 0x400F8; indirect-symbol table resolves the same import.
- The libdispatch ARMv6 export is a direct function at VA 0x2F68.
- The ARMv7 export is a resolver symbol: export-trie flags 0x10 (EXPORT_SYMBOL_FLAGS_STUB_AND_RESOLVER), stub VA 0xC728 and resolver entry VA 0xB701 (Thumb body 0xB700). The resolver loads two implementation pointers from data cells 0xF4D4 and 0xF4D8: 0x2D51 (_libdispatch_init$VARIANT$mp) and 0x7E8D (_libdispatch_init$VARIANT$up). It reads a byte at fixed VA 0x40000021 and tests bit 0x80; when the bit is clear it returns the mp pointer, and when set it returns the up pointer. The meaning of this flag and the exact device runtime mapping are left Open; both implementations are traced below.

### Three static pthread keys registered by every _libdispatch_init implementation

All three implementations call the import _pthread_key_init_np exactly three times, with r0 equal to 0x14, 0x15 and 0x16 (decimal 20, 21, 22). This is not pthread_key_create: the private helper installs a destructor callback for a preassigned/static TSD key.
- ARMv6 _libdispatch_init extent 0x2F68–0x2FF8 (144 bytes); calls via the _pthread_key_init_np stub at 0x922C occur at PCs 0x2F7C, 0x2F8C and 0x2F9C.
- ARMv7 _libdispatch_init$VARIANT$mp extent 0x2D50–0x2DD8 (136 bytes); calls via stub 0xC888 occur at PCs 0x2D5A, 0x2D66 and 0x2D70.
- ARMv7 _libdispatch_init$VARIANT$up extent 0x7E8C–0x7F14 (136 bytes); calls via stub 0xC888 occur at PCs 0x7E96, 0x7EA2 and 0x7EAC.
- The stub-to-import mapping is taken from each slice's __picsymbolstub4 LC_DYSYMTAB indirect-symbol table: V6 stub 0x922C -> _pthread_key_init_np (stub index 54); V7 stub 0xC888 -> _pthread_key_init_np (stub index 112).

The exact second argument (r1, destructor callback) for each static key is:

| Architecture / variant | Key 0x14 (20) | Key 0x15 (21) | Key 0x16 (22) |
|---|---|---|---|
| ARMv6 | __dispatch_queue_cleanup, body 0x3E48 | _dispatch_release, pointer 0x5FA0 obtained from __nl_symbol_ptr slot 0xA044 | __dispatch_cache_cleanup, body 0x1D18 |
| ARMv7 mp | __dispatch_queue_cleanup, body 0x2DD8 | NULL (static data word at 0xE2A8 is zero) | __dispatch_cache_cleanup, body 0x1288 |
| ARMv7 up | __dispatch_queue_cleanup, body 0x7F14 | _dispatch_release$VARIANT$up, Thumb pointer 0x8D41 / body 0x8D40 (static data word at 0xF224) | __dispatch_cache_cleanup, body 0x63B0 |

The V6 key-21 pointer calculation is PC-relative: at 0x2F88, LDR r1,[pc,r1] uses PC=0x2F90 and r1=0x70B4, so it reads the non-lazy symbol pointer at 0xA044. That slot contains 0x5FA0, which matches the _dispatch_release nlist symbol. Do not confuse this with the nearby __cstring range.

The callbacks above are merely **registered** during _libdispatch_init. Their later invocation belongs to per-thread cleanup when the corresponding TSD value is destroyed; the initializer does not invoke them at registration time.

### _pthread_key_init_np provider and effect

The exact provider is iPhoneOS4.3.sdk/usr/lib/system/libsystem_c.dylib (previously identified blob SHA-1 9441b388a5666afd54b01a950b77649e40b7fb5e):
- ARMv6 _pthread_key_init_np: 0x60E70–0x60F34 (196 bytes). It saves r0 as the key and r1 as the destructor pointer, checks the static key range, takes the TSD lock (direct OSSpinLockLock at PC 0x60EBC -> 0x6A3FC), writes the key's registration marker and destructor pointer (the callback word is stored at the slot's +4 offset after an 8-byte key-stride), updates the maximum registered key when needed, unlocks at PC 0x60F04 -> 0x6A438, and returns zero. Invalid/out-of-range keys return 0x16.
- ARMv7 _pthread_key_init_np: 0x5EBF0–0x5EC6C (124 bytes). The paired body performs the same bounds checks, lock-protected static TSD destructor-table update and success/error return; its two lock helper calls are BLX sites at PCs 0x5EC1A and 0x5EC42.

Thus the libdispatch startup path populates reserved TSD destructor entries 20–22. It does not create dynamic keys with pthread_key_create. The C-locale key registration in ___xlocale_init (key 10, callback ___xlocale_release) is another use of this same helper, but it remains a separate key and separate initialization path.

**Confirmed, both architectures:** libdispatch has no module initializer of its own; its single explicit early entry from libSystem registers three fixed pthread TSD cleanup slots and then writes dispatch state. The only direct calls in the traced entry variants are the three _pthread_key_init_np calls. The traced entry bodies and key-registration helper contain no direct setlocale/xlocale, rune/ctype, ios_base/stream or std::ctype<char>::id call/reference. This is a bounded negative result for these exact early bodies, not for later per-thread cleanup callbacks or the rest of the system-image closure.

**Open / next:** determine the meaning of the fixed ARMv7 resolver flag byte at 0x40000021 and match the actual device libdispatch UUID/variant; keep the dyld/libdyld helper-table zero-slot discrepancy open. Next inspect libSystem's re-exported /usr/lib/system/libsystem_blocks.dylib (also used to satisfy Block runtime imports) for its own module initializer and early C++/locale side effects. Exact provider PCs, symbols, resolver pointers and TSD callback values are listed above.



## libsystem_blocks re-export: no module initializer; Block RR setup is explicit only — paired ARMv6/ARMv7 trace (2026-12-29)

Pinned source: EachAndOther/Legacy-iOS-SDKs revision f188cd4e635c290c8a041ce857981c3d1baebdc9.
- Image: iPhoneOS4.3.sdk/usr/lib/system/libsystem_blocks.dylib; universal Mach-O 35,968 bytes; blob SHA-1 04e6143be358833308e6fa3d304431bed042cd90.
- ARMv6 UUID e3b784d21f9131bc8239a6cf706d8774 (slice offset 0x1000, size 15,488).
- ARMv7 UUID ccc041df3de73eafb7a59e74cdb1702b (slice offset 0x5000, size 15,488).
- Both slices have 13 load commands and 9 sections. Neither has __mod_init_func, __mod_term_func, or any __objc_* load/class/category section.
- Direct dependencies are /usr/lib/libgcc_s.1.dylib and /usr/lib/libSystem.B.dylib. The undefined-symbol tables contain _OSAtomicCompareAndSwapInt, ___sprintf_chk, _free, _malloc, _memcpy, _memmove, _printf and _sprintf (plus dyld_stub_binder); no C++ mangled, locale, ctype, rune, ios_base or stream imports were found.

### Linkage through libSystem and libdispatch

libSystem.B.dylib has an LC_REEXPORT_DYLIB entry for /usr/lib/system/libsystem_blocks.dylib in both ARM slices. libdispatch.dylib imports __Block_copy and __Block_release in both slices; those symbols are satisfied by the Blocks runtime re-export. This is linkage for ordinary block copy/release operations, not a module initializer edge.

The libSystem _libSystem_initializer call list and the traced _libdispatch_init V6 / V7 mp / V7 up bodies do not call __Block_use_RR, __Block_use_GC, or __Block_use_GC5. libSystem's own undefined-symbol table has no __Block_use_RR import. Thus this explicit Block configuration API is not entered by the early libSystem/libdispatch initializer chain traced here.

### __Block_use_RR is an ordinary explicit callback setter

Exact symbol extents:
- ARMv6 __Block_use_RR: 0x1040–0x105C (28 bytes, ARM state).
- ARMv7 __Block_use_RR: 0x143C–0x1454 (24 bytes, Thumb).

It has no call instructions. It stores its two arguments into the global Block retain/release callback slots:
- r0 -> __Block_retain_object at VA 0x234C (V6 STR at PC 0x1044; V7 STR at PC 0x1440).
- r1 -> __Block_release_object at VA 0x233C (V6 STR at PC 0x104C; V7 STR at PC 0x1446).

This is an explicit function call that configures the Blocks runtime's ownership callbacks. It is not in __mod_init_func and is not called by the early initializer chain above.

For completeness, __Block_use_GC5 is also an explicit helper that forwards to __Block_use_GC (V6 call PC 0x1030 -> 0x0F3C; V7 call PC 0x142C -> 0x135C). These functions configure alternate Block memory-management callbacks when called; they are not automatic constructors.

**Confirmed, both slices:** libsystem_blocks is loaded/re-exported for the Block runtime but supplies no module initializer, Objective-C load callbacks, C++ imports or early locale/ctype path. Its __Block_use_RR and __Block_use_GC entry points are explicit callback setters, not automatic startup constructors; neither libSystem nor the traced libdispatch initializer calls them. This is a bounded conclusion for libsystem_blocks and the exact early call chain, not for explicit later Block API calls.

**Open / next:** inspect the next libSystem re-exported image /usr/lib/system/libsystem_info.dylib in ARMv6 and ARMv7, enumerate its initializer/ObjC surfaces, dependencies and C++/locale imports, and trace any early initializer that could reach locale/ctype. Keep the dyld/libdyld helper-table mismatch, ARMv7 libdispatch resolver flag meaning, exact device-runtime UUID matching and remaining re-exported system images Open.



## libsystem_info has no automatic initializer but imports BSD rune classification helpers — paired ARMv6/ARMv7 boundary (2026-12-29)

Pinned source: EachAndOther/Legacy-iOS-SDKs revision f188cd4e635c290c8a041ce857981c3d1baebdc9.
- Image: iPhoneOS4.3.sdk/usr/lib/system/libsystem_info.dylib; universal Mach-O 429,088 bytes; Git blob SHA-1 9b4e77a6feb653475bb45997b796afe1ed50a283.
- ARMv6 UUID 4f6432d37d1c3c59a9fa964499304461 (universal slice offset 0x1000, size 236,832).
- ARMv7 UUID 48016be86e3f3cd9aeee1c6590e1ac6f (slice offset 0x3C000, size 183,328).
- Both slices have 12 load commands and the same two direct dylib dependencies: /usr/lib/libgcc_s.1.dylib and /usr/lib/libSystem.B.dylib.
- Both slices have no __mod_init_func, no __mod_term_func, and no __objc_* sections. Their section sets consist of executable text/stubs, cstrings/constants and ordinary data/bss; there is no Objective-C load/class/category initializer surface.

### Undefined-symbol boundary

Both ARMv6 and ARMv7 have 183 undefined-symbol entries. Their undefined sets include the same BSD rune interfaces:
- __DefaultRuneLocale
- ___maskrune
- ___tolower

They do not contain Itanium-mangled C++ imports, std::locale/ios_base/stream/ctype facet helpers, setlocale, _loadlocale, or a named C++ ctype-ID resolver. The rune imports are C-library classification/lowercase helpers and must not be conflated with std::ctype<char>::id.

**Confirmed:** libsystem_info itself contributes no automatic module initializer or Objective-C load callback in either architecture. However, it does have direct unresolved references to the C rune locale interface (__DefaultRuneLocale / ___maskrune / ___tolower), so it cannot be closed as unrelated to locale without tracing those references and their callsites. The import presence by itself does not show that the pointers are read during process startup.

**Open / next:** map every ARMv6 and ARMv7 callsite / data reference to __DefaultRuneLocale, ___maskrune and ___tolower, resolve whether any lies on an early path reachable from the already-traced libSystem initializer or dyld callbacks, and inspect any owning caller's initializers. Keep all conclusions limited to actual call reachability; do not infer C++ facet-ID assignment from the C rune imports.



## libsystem_info rune imports are used by DNS/resolver and rhosts helpers, not by an image initializer — paired ARMv6/ARMv7 reference trace (2026-12-29)

Provider image and UUIDs are the libsystem_info binary recorded in the preceding section. This trace resolves the imports __DefaultRuneLocale, ___maskrune and ___tolower to concrete local functions and callsites.

### __DefaultRuneLocale GOT references in three duplicated ___istype implementations

The indirect-symbol table identifies the __DATA,__nl_symbol_ptr cell for __DefaultRuneLocale:
- ARMv6: cell VA 0x2B084, indirect-symbol index 33 (static file word zero pending external binding).
- ARMv7: cell VA 0x1E084, indirect-symbol index 33 (static file word zero pending external binding).

Each of the three local ___istype copies calculates this exact cell address and loads the bound pointer. The sequence then uses the _RuneLocale runetype array at structure offset +0x34 and the input byte index multiplied by four:
| Copy | ARMv6 instruction sequence | ARMv7 instruction sequence |
|---|---|---|
| 1 | literal LDR at 0x12B4 loads offset 0x29DC0; PC-relative register LDR at 0x12BC uses PC=0x12C4, yielding GOT cell 0x2B084 | LDR literal at 0x160A reads 0x1CA72; ADD PC at 0x160E forms 0x1E084; LDR [r3] at 0x1610 obtains the imported pointer |
| 2 | literal LDR at 0x4A54 loads 0x26620; register-offset LDR at 0x4A5C uses PC=0x4A64, yielding 0x2B084 | LDR literal at 0x3AB2 reads 0x1A5CA; ADD PC at 0x3AB6 forms 0x1E084; LDR [r3] at 0x3AB8 |
| 3 | literal LDR at 0x572C loads 0x25948; register-offset LDR at 0x5734 uses PC=0x573C, yielding 0x2B084 | LDR literal at 0x44CA reads 0x19BB2; ADD PC at 0x44CE forms 0x1E084; LDR [r3] at 0x44D0 |

These are C BSD rune-table accesses; they do not address the C++ static object std::ctype<char>::id. Each ___istype copy has a branch to ___maskrune for the non-ASCII path:
- V6: BL PCs 0x12D4, 0x4A74, 0x574C -> stub 0x27974.
- V7: BLX PCs 0x161E, 0x3AC6, 0x44DE -> stub 0x1A974.

### Imported rune calls and their owning functions

| Import | ARMv6 call PC / owner | ARMv7 call PC / owner |
|---|---|---|
| ___maskrune | 0x12D4 / ___istype at 0x12A4 | 0x161E / ___istype at 0x1600 |
| ___maskrune | 0x4A74 / ___istype at 0x4A44 | 0x3AC6 / ___istype at 0x3AA8 |
| ___maskrune | 0x574C / ___istype at 0x571C | 0x44DE / ___istype at 0x44C0 |
| ___maskrune | 0x2454C / ___ivaliduser_sa at 0x24478 | 0x18656 / ___ivaliduser_sa at 0x185C4 |
| ___tolower | 0x14A4 / _mklower at 0x147C | 0x175C / _mklower at 0x1744 |
| ___tolower | 0x24564 / ___ivaliduser_sa at 0x24478 | 0x18664 / ___ivaliduser_sa at 0x185C4 |

The local call graph for the first two helper families:
- Three ___istype copies are reached from DNS/resolver utility code:
  - V6 _dn_expand (call PC 0x1434) and _mklower (0x1494) -> ___istype at 0x12A4; _res_init (0x5158, 0x51EC) -> copy at 0x4A44; ___hostalias (0x5B68, 0x5BA4, 0x5BDC) -> copy at 0x571C.
  - V7 _dn_expand (0x1716) and _mklower (0x1754) -> copy at 0x1600; _res_init (0x4052, 0x40C4) -> copy at 0x3AA8; ___hostalias (0x47B2, 0x47D8, 0x47F6) -> copy at 0x44C0.
- _mklower is reached from _dn_comp: V6 call PCs 0x15A4 and 0x15B0; V7 0x17FC and 0x1804.
- ___ivaliduser_sa is reached from explicit rhosts/user-validation APIs:
  - V6 ___ivaliduser (0x2480C), _iruserok_sa (0x248A0), ___ivaliduser_af (0x25688).
  - V7 ___ivaliduser (0x1883E), _iruserok_sa (0x188A6), ___ivaliduser_af (0x19292).

**Confirmed:** libsystem_info directly uses the C default rune locale in its local ___istype copies, and calls the C rune functions ___maskrune / ___tolower from DNS/resolver and user-validation routines. These are ordinary callable API paths. The image has no __mod_init_func, no __mod_term_func and no Objective-C load surface, so it does not schedule those functions itself as an automatic image initializer. The traced libSystem initializer does not directly call these routines. This proves C-rune behavior inside libsystem_info, not C++ std::ctype<char>::id assignment.

**Open:** another system image or caller could explicitly invoke _res_init / DNS or user-validation APIs during its own startup. That cross-image early reachability has not been exhaustively ruled out by this local trace. Keep the missing libdyld sHelpers runtime values and all device UUID pairing questions Open.

**Next:** continue the single libSystem re-export audit with /usr/lib/system/libsystem_dnssd.dylib (ARMv6/ARMv7), checking initializer and Objective-C surfaces plus any direct C++/locale/rune interaction. Do not expand the scope into unrelated runtime API call paths without an actual startup caller.



## libsystem_dnssd has no automatic initializer or C++/locale import surface — paired ARMv6/ARMv7 boundary (2026-12-29)

Pinned source: EachAndOther/Legacy-iOS-SDKs revision f188cd4e635c290c8a041ce857981c3d1baebdc9.
- Image: iPhoneOS4.3.sdk/usr/lib/system/libsystem_dnssd.dylib; universal Mach-O 90,816 bytes; Git blob SHA-1 d1192a1778e16a72b6f21ba9ed0b4f6641975b67.
- ARMv6 UUID ae5699f9b74334ed851285c403719cb6 (slice offset 0x1000, size 45,824).
- ARMv7 UUID c7cfe523e2d73521abc01587313ef730 (slice offset 0xD000, size 37,568).
- Both slices have 13 load commands and the same two direct dylib dependencies: /usr/lib/libgcc_s.1.dylib and /usr/lib/libSystem.B.dylib.
- Both slices have no __mod_init_func, no __mod_term_func, and no __objc_* sections. Their exported surface is DNS-SD entry points and RPC routines; helper blocks such as ___DNSServiceSetDispatchQueue_block_invoke_1/_2 are ordinary explicit callback bodies, not module initializer entries.

### Undefined-symbol boundary

Both ARMv6 and ARMv7 have 55 undefined-symbol entries, identical in names. The imports include Block/dispatch and ordinary Mach/socket/memory helpers (__NSConcreteStackBlock, _dispatch_source_type_read, _dispatch_release, _dispatch_resume, _dispatch_source_create, _dispatch_source_cancel, dispatch source event/cancel handler setters, pthread mutex helpers, Mach messaging and socket functions).

The 55-entry sets contain no Itanium-mangled C++ imports, no __DefaultRuneLocale / ___maskrune / ___tolower, no std::locale/ios_base/stream/ctype facet helpers, no setlocale or _loadlocale, and no named C++ ctype-ID resolver.

**Confirmed, both slices:** libsystem_dnssd contributes no automatic module initializer, no Objective-C load surface and no direct C++/locale/rune import path. Its Block/dispatch imports are used by explicit DNS-SD APIs and callback handlers; their presence does not create an automatic constructor path. The negative result is bounded to this image's own initializer and import surface.

**Open / next:** other system images may explicitly call DNS-SD functions during their own startup; such cross-image reachability is separate and not established by this image's symbols. Continue the single libSystem re-export audit with /usr/lib/system/libsystem_network.dylib, checking ARMv6/ARMv7 initializer/Objective-C surfaces, C++/locale/rune imports and any direct early callbacks. Keep the known dyld/libdyld helper-table runtime mismatch and device UUID matching Open.



## libsystem_network has no automatic initializer or C++/locale import surface — paired ARMv6/ARMv7 boundary (2026-12-29)

Pinned source: EachAndOther/Legacy-iOS-SDKs revision f188cd4e635c290c8a041ce857981c3d1baebdc9.
- Image: iPhoneOS4.3.sdk/usr/lib/system/libsystem_network.dylib; universal Mach-O 47,168 bytes; Git blob SHA-1 4fccfb839c68d114dbbedb38685ca37d0aa29211.
- ARMv6 UUID 52bafe18513a3da1b773410e0bdce71e (slice offset 0x1000, size 22,608).
- ARMv7 UUID 39bf0f48bd8539169a77f8f61cdcd4c9 (slice offset 0x7000, size 18,496).
- Both slices have 18 load commands and the same seven direct dependencies: libdispatch.dylib, libdyld.dylib, libsystem_blocks.dylib, libsystem_c.dylib, libsystem_dnssd.dylib, libsystem_info.dylib and libsystem_kernel.dylib.
- Both slices have no __mod_init_func, no __mod_term_func and no __objc_* sections.

### Undefined-symbol boundary

Both ARMv6 and ARMv7 have 47 undefined-symbol entries, identical in names. They include DNS-SD calls (DNSServiceGetAddrInfo, DNSServiceResolve, DNSServiceSetDispatchQueue), Block copy/release, dispatch queue/source/timer APIs, getaddrinfo/freeaddrinfo, socket/connect/recv/send/setsockopt, and memory/string helpers. Neither undefined set contains Itanium-mangled C++ imports, std::locale/ios_base/stream/ctype facet helpers, __DefaultRuneLocale, ___maskrune, ___tolower, setlocale or _loadlocale.

**Confirmed, both slices:** libsystem_network adds no automatic module initializer or Objective-C load callback and has no direct C++/locale/rune import path. Its dispatch/Blocks/DNS-SD dependencies support explicit TCP connection and networking API operations; their presence does not create an automatic constructor. The result is bounded to this image's own initializer and import surface.

**Open / next:** inspect the local TCP connection creation functions and their block/callback setup only far enough to distinguish explicit API-time setup from anything registered at image load; there is no mod-init or ObjC load surface in this image. Then continue the single libSystem re-export audit with /usr/lib/system/libsystem_sandbox.dylib (paired ARMv6/ARMv7), keeping dyld/libdyld helper-table runtime pairing Open.



## libsystem_network TCP callback/source setup is reached through the explicit start/address path — paired ARMv6/ARMv7 trace (2026-12-29)

This is a bounded follow-up to the no-initializer / no-locale-import result above. The pinned image remains iPhoneOS4.3.sdk/usr/lib/system/libsystem_network.dylib (SHA-1 4fccfb839c68d114dbbedb38685ca37d0aa29211; V6 UUID 52bafe18513a3da1b773410e0bdce71e; V7 UUID 39bf0f48bd8539169a77f8f61cdcd4c9).

### Creation and start are separate stages

- The public nlist entries _tcp_connection_create_with_hostname, _tcp_connection_create_with_service, _tcp_connection_create and _tcp_connection_start are external text symbols in the image. _tcp_connection_allocate is the lower allocation helper.
- The create-with-hostname/service wrappers create the connection object through _tcp_connection_create / _tcp_connection_allocate. The allocation path sets up connection-owned context and a serial dispatch queue. It does not call dispatch_source_create.
- The exported _tcp_connection_start entry starts the explicit asynchronous operation by submitting a start block to libdispatch. The start/address block path resolves the target, advances through resolved addresses, creates/connects the socket and eventually reaches _tcp_connection_prepare_complete.
- _tcp_connection_prepare_complete is reached from the later address/socket completion path (including the address-start block), not from any module initializer. This image has no __mod_init_func and no Objective-C load surface, so it does not schedule TCP setup itself at image load. Whether another image explicitly invokes the exported TCP API from its own startup remains Open.

### Dispatch-source creation and callback registration

The paired _tcp_connection_prepare_complete function creates two dispatch sources, builds stack Block literals and passes those block addresses to the source handler setters. It resumes the sources only after handler registration:

| Operation | ARMv6 PC | ARMv7 PC |
|---|---:|---:|
| first dispatch_source_create | 0x2588 | 0x178E |
| first dispatch_source_set_event_handler | 0x25DC | 0x17C2 |
| first dispatch_source_set_cancel_handler | 0x2610 | 0x17E0 |
| second dispatch_source_create | 0x2654 | 0x180C |
| dispatch_source_set_timer | 0x26C4 | 0x184E |
| second dispatch_source_set_event_handler | 0x2704 | 0x1872 |
| dispatch_resume calls | 0x270C, 0x2714 | 0x1878, 0x187E |

The image contains local callback bodies named ___tcp_connection_prepare_complete_block_invoke_1, ___tcp_connection_prepare_complete_block_invoke_2 and ___tcp_connection_prepare_complete_block_invoke_3 in both slices. The setters receive stack block objects; their invoke callbacks execute later when libdispatch delivers the corresponding event/cancel/timer notification. The exact mapping of each ARMv7 stack literal to its invoke body has not been conclusively resolved in this pass; do not copy the V6 callback mapping to V7 by analogy.

The earlier explicit _tcp_connection_set_preparesocket / _tcp_connection_set_preparesocket_f API path separately copies and stores a user-supplied block with __Block_copy; its invoke block later calls the user-supplied function pointer. These are configuration APIs and are not startup constructors.

**Confirmed, both slices:** the TCP implementation separates object/queue creation from start and connection-completion. The dispatch sources and their event/cancel/timer callbacks are set up in _tcp_connection_prepare_complete after the explicit asynchronous TCP start/address path reaches socket completion. Their registration and subsequent resume are API-time operations, not a module initializer or Objective-C +load callback in this image. None of the traced network TCP setup functions calls setlocale/xlocale, accesses rune/ctype state, invokes ios_base/stream initialization or resolves std::ctype<char>::id.

**Open:** another system image could explicitly call a public TCP start API from its own early initializer; this cross-image possibility is not globally excluded. The exact ARMv7 stack-block-to-invoke mapping and exact device-runtime UUID match also remain Open.

**Next:** continue the single libSystem re-export audit with /usr/lib/system/libsystem_sandbox.dylib (ARMv6/ARMv7), checking its module-initializer and Objective-C load surfaces plus C++/locale/rune imports. Do not expand TCP runtime behavior beyond this bounded API-time path without evidence of a startup caller.



## libsystem_network TCP queue, block and dispatch-source setup is API-time — paired ARMv6/ARMv7 trace (2026-12-29)

Pinned image: `iPhoneOS4.3.sdk/usr/lib/system/libsystem_network.dylib`, from `EachAndOther/Legacy-iOS-SDKs@f188cd4e635c290c8a041ce857981c3d1baebdc9`.
- Universal Mach-O: 47,168 bytes; blob SHA-1 `4fccfb839c68d114dbbedb38685ca37d0aa29211`.
- ARMv6 UUID `52bafe18513a3da1b773410e0bdce71e`; ARMv7 UUID `39bf0f48bd8539169a77f8f61cdcd4c9`.
- Both slices have no `__mod_init_func`, no `__mod_term_func` and no `__objc_*` sections. The earlier section/import census confirms 47 undefined symbols and no direct C++/locale/rune import surface.

### Public create and setter entry points do not register sources

The following public API symbols are external `N_SECT` symbols in both slices. The complete direct-call scan over each image's `__text` produced these internal caller results:

| Entry point | ARMv6 range / internal caller | ARMv7 range / internal caller |
|---|---|---|
| `_tcp_connection_create_with_service` | `0x1B00–0x1B84`; no direct internal caller | `0x10B8–0x1130`; no direct internal caller |
| `_tcp_connection_create_with_hostname` | `0x1BF0–0x1C14`; no direct internal caller | `0x1178–0x118C`; no direct internal caller |
| `_tcp_connection_start` | `0x1C3C–0x1CA8`; no direct internal caller | `0x11A8–0x11EC`; no direct internal caller |
| `_tcp_connection_set_preparesocket_f` | `0x17BC–0x181C`; no direct internal caller | `0x0EA0–0x0EDC`; no direct internal caller |
| `_tcp_connection_set_preparesocket` | `0x178C–0x17BC`; sole direct caller is `_tcp_connection_set_preparesocket_f` at PC `0x1804` | `0x0E84–0x0EA0`; sole direct caller is `_tcp_connection_set_preparesocket_f` at PC `0x0EC6` |

`_tcp_connection_create_with_hostname` is a short wrapper around `_tcp_connection_create`: V6 call PC `0x1C04` → `0x1B84`; V7 PC `0x1182` → `0x1130`. The shared `_tcp_connection_create` path calls `_tcp_connection_allocate` and then `_dispatch_retain` (V6 PCs `0x1BD0`, `0x1BE8`; V7 `0x1160`, `0x1172`). `_tcp_connection_create_with_service` likewise calls `_tcp_connection_allocate` then `_dispatch_retain` (V6 `0x1B68`, `0x1B7C`; V7 `0x111A`, `0x1128`). These constructors do not call `dispatch_source_create`.

### Allocation creates a dispatch queue and attaches its context/finalizer

The shared `_tcp_connection_allocate` function builds a queue label, creates a dispatch queue with null attributes, stores that queue in the connection object at `+0x24`, installs the connection as queue context, and installs `_tcp_connection_free` as queue finalizer:

| Operation | ARMv6 PC / target | ARMv7 PC / target |
|---|---|---|
| `_dispatch_queue_create` | `0x1AB0` → stub `0x2B58` | `0x105A` → stub `0x1B58` |
| `_dispatch_set_context` | `0x1AC4` → stub `0x2B98` | `0x1066` → stub `0x1B98` |
| `_dispatch_set_finalizer_f` | `0x1AD4` → stub `0x2BA8` | `0x1070` → stub `0x1BA8` |

The three paired stub entries resolve through the `__picsymbolstub4` indirect-symbol table to the exact imports above. This is queue ownership/finalizer setup, not a dispatch source registration.

### The preparesocket _f API builds a stack block; the setter copies/replaces it

`_tcp_connection_set_preparesocket_f` constructs a stack block, with:
- `__NSConcreteStackBlock` loaded through `__nl_symbol_ptr` V6 `0x300C` / V7 `0x200C`;
- block invoke function V6 `___tcp_connection_set_preparesocket_f_block_invoke_1` at `0x11EC`, V7 at `0x0AE0`;
- descriptor `___block_descriptor_tmp_7.74` at V6 `0x3120` / V7 `0x2120`;
- captured input `r1` stored at block `+0x14`, and captured callback pointer `r2` at block `+0x18`.

The invoke body loads the callback pointer from `block+0x18`, loads the captured value from `block+0x14`, and calls the former with the latter as `r0` (V6 BLX-register PC `0x11FC`; V7 `0x0AEA`). The stack block is passed to `_tcp_connection_set_preparesocket` (V6 PC `0x1804`; V7 `0x0EC6`).

The setter reads the previously installed block from connection `+0x20`, calls `__Block_copy` for the supplied block, stores the copied result at connection `+0x20`, and calls `__Block_release` on the previous block when non-null:
- V6: `__Block_copy` PC `0x17A0` → stub `0x2AE8`; `__Block_release` PC `0x17B4` → stub `0x2AF8`.
- V7: `__Block_copy` PC `0x0E8E` → stub `0x1AE8`; `__Block_release` PC `0x0E98` → stub `0x1AF8`.

Thus the `_f` convenience API wraps the caller-supplied context/function pair in a stack block, and the setter copies it into the connection-owned slot. This path does not create or register a dispatch source.

### Explicit start schedules DNS/address work; completion creates write and timer sources

`_tcp_connection_start` retains the connection's queue and submits a stack block via `_dispatch_async`:
- V6: `_dispatch_retain` PC `0x1C50`; `_dispatch_async` PC `0x1C90`; block invoke `___tcp_connection_start_block_invoke_1` at `0x2268`.
- V7: `_dispatch_retain` PC `0x11B2`; `_dispatch_async` PC `0x11D6`; block invoke `___tcp_connection_start_block_invoke_1` at `0x15A0`.

That start block performs the API-time resolution work (V6 `getaddrinfo` at PC `0x22D4`, `DNSServiceResolve` `0x2338`, `DNSServiceSetDispatchQueue` `0x234C`, then resolver callbacks; V7 `getaddrinfo` `0x15D6`, `DNSServiceResolve` `0x1616`, `DNSServiceSetDispatchQueue` `0x1622`, then resolver callbacks). The DNS/name-result and retry path feeds `_tcp_connection_start_next_address`, then `_tcp_connection_start_address`; V6 direct call PC `0x1FC4`, V7 `0x13F4`. `_tcp_connection_start_address` creates the socket and schedules its own address block on the connection queue.

The actual dispatch-source installation is in `_tcp_connection_prepare_complete`, called directly from `_tcp_connection_start_address` (V6 PC `0x28AC`; V7 `0x198E`) and from `___tcp_connection_start_address_block_invoke_2` (V6 PC `0x2A6C`; V7 `0x1A7E`). Its paired ranges are V6 `0x24D8–0x27F8` and V7 `0x1718–0x1928`.

| Runtime setup | ARMv6 call PC → import | ARMv7 call PC → import |
|---|---|---|
| Create socket write source | `0x2588` → `_dispatch_source_create` | `0x178E` → `_dispatch_source_create` |
| Install write event handler | `0x25DC` → `_dispatch_source_set_event_handler` | `0x17C2` → `_dispatch_source_set_event_handler` |
| Install write cancel handler | `0x2610` → `_dispatch_source_set_cancel_handler` | `0x17E0` → `_dispatch_source_set_cancel_handler` |
| Cancel/release write source on error branch | `0x262C` / `0x2634` | `0x17F2` / `0x17F8` |
| Create timer source | `0x2654` → `_dispatch_source_create` | `0x180C` → `_dispatch_source_create` |
| Calculate timer deadline | `0x26A4` → `_dispatch_time` | `0x1834` → `_dispatch_time` |
| Set timer parameters | `0x26C4` → `_dispatch_source_set_timer` | `0x184E` → `_dispatch_source_set_timer` |
| Install timer event handler | `0x2704` → `_dispatch_source_set_event_handler` | `0x1872` → `_dispatch_source_set_event_handler` |
| Resume the two sources | `0x270C`, `0x2714` → `_dispatch_resume` | `0x1878`, `0x187E` → `_dispatch_resume` |

The source-type pointers are independently resolved from the indirect-symbol table, not inferred from zero/raw pointer words:
- V6 `__nl_symbol_ptr` `0x3008` → `__dispatch_source_type_write`; `0x3010` → `__dispatch_source_type_timer`.
- V7 `__nl_symbol_ptr` `0x2008` → `__dispatch_source_type_write`; `0x2010` → `__dispatch_source_type_timer`.

The associated block invoke functions also resolve in both slices:
- Write-source event handler: `___tcp_connection_prepare_complete_block_invoke_1`, V6 `0x2920` / V7 `0x19D8`; body checks socket completion using `getsockopt` / `getpeername`, then routes address-stop/next-address/notify-complete work.
- Write-source cancel handler: `___tcp_connection_prepare_complete_block_invoke_2`, V6 `0x14A4` / V7 `0x0CB4`; body closes the captured socket.
- Timer event handler: `___tcp_connection_prepare_complete_block_invoke_3`, V6 `0x28E0` / V7 `0x19B4`; body cancels/releases the source and advances to the next address.

### Reachability / startup boundary

**Confirmed, paired ARMv6/ARMv7:** the public create and preparesocket APIs have no direct internal callsite other than the documented hostname→create and `_f`→setter wrapper edges. The public `_tcp_connection_start` entry has no direct internal caller in this image. The queue is created by `_tcp_connection_allocate`; socket write/timer sources are created later by `_tcp_connection_prepare_complete` in the address-connect completion path. The source callback blocks are constructed and registered at those API/runtime operation sites, not in an image constructor.

The pinned image contains no `__mod_init_func` or Objective-C load section, so this library has no own load-time initializer path that creates these queues/sources or installs the preparesocket block. The conclusion is intentionally bounded to this image's own initializer/call graph; it does not rule out a different image explicitly calling one of these public APIs from its own constructor.

**Open / next:** continue the single libSystem re-export audit with `iPhoneOS4.3.sdk/usr/lib/system/libsystem_sandbox.dylib`, paired ARMv6/ARMv7. Check image identity, dependencies, `__mod_init_func` / Objective-C load surfaces and C++/locale/rune import boundary. Keep exact device-runtime UUID matching and the dyld/libdyld helper-table mismatch Open.



## libsystem_sandbox has no image-load initializer; sandbox initialization is reached through explicit API wrappers — paired ARMv6/ARMv7 trace (2026-12-29)

Pinned image: iPhoneOS4.3.sdk/usr/lib/system/libsystem_sandbox.dylib, from EachAndOther/Legacy-iOS-SDKs@f188cd4e635c290c8a041ce857981c3d1baebdc9.
- Universal Mach-O: 30,896 bytes; blob SHA-1 944a171a97f18720376271349126a5dad015a317.
- ARMv6 slice: offset 0x1000, size 14,528, UUID 596d0e229a4436c5a16cb3c4e2fa4d6f.
- ARMv7 slice: offset 0x5000, size 10,416, UUID f47c01d627853b328e088b3fdd08e87d.

### Image/load boundary and dependency/import census

Both slices contain 12 load commands and the same two direct dependencies: /usr/lib/libgcc_s.1.dylib and /usr/lib/libSystem.B.dylib. Neither slice has __mod_init_func, __mod_term_func, any __objc_* section, or LC_ROUTINES. The section inventory is identical in shape between slices (__text, __picsymbolstub4, __stub_helper, __cstring, two __const sections, __nl_symbol_ptr, __la_symbol_ptr, __data).

Both slices have exactly 12 undefined nlist entries, with identical names:
___error, ___sandbox_ms, ___strcpy_chk, _asprintf, _dlclose, _dlerror, _dlopen, _dlsym, _free, _malloc, _strerror, dyld_stub_binder.
There are no Itanium-mangled C++ imports, locale/ctype/ios_base/stream/rune helpers, or Objective-C runtime imports. The complete defined/exported surface consists of the sandbox API functions and profile/version constants; no hidden C++ initializer symbol appears in the 35-entry nlist.

**Confirmed, both slices:** this image contributes no automatic module initializer, no Objective-C load surface, and no direct C++/locale/rune import path. The dynamic loader APIs are imported by the explicit sandbox initialization helper, not by a module constructor.

### _sandbox_init_internal is reached only from the public initialization wrappers

The local helper _sandbox_init_internal is at:
- V6 ARM body 0x1578.
- V7 Thumb body 0x0820.

A complete direct BL/BLX scan of the image shows exactly three direct callers in each slice, each a public sandbox initialization API wrapper:

| Wrapper | Wrapper entry | Direct call PC → target |
|---|---:|---|
| _sandbox_init_with_extensions | V6 0x1C58 | V6 0x1C74 → 0x1578 |
| _sandbox_init_with_parameters | V6 0x1C80 | V6 0x1C9C → 0x1578 |
| _sandbox_init | V6 0x1CA8 | V6 0x1CC4 → 0x1578 |
| _sandbox_init_with_extensions | V7 0x0C7C | V7 0x0C8A → 0x0820 |
| _sandbox_init_with_parameters | V7 0x0C94 | V7 0x0CAA → 0x0820 |
| _sandbox_init | V7 0x0CB4 | V7 0x0CC6 → 0x0820 |

The helper body performs dynamic lookup of the sandbox service: it calls _dlopen, _dlerror, _asprintf, and multiple _dlsym lookups; on failure it formats errors using ___error / _strerror, and has a later _dlclose cleanup branch. Its repeated calls are all inside this explicit API helper's extent:
- V6 _sandbox_init_internal 0x1578–0x1C58.
- V7 _sandbox_init_internal 0x0820–0x0C7C.

The other sandbox APIs are distinct explicit operations: extension release/consume/issue, _sandbox_note, _sandbox_check, and error cleanup. Their own direct calls are to ___sandbox_ms, malloc/free and error helpers, not to the loader-init helper. Do not equate the name _sandbox_init_internal with an automatic image initializer: it is a local function called only by the three exported initialization wrappers listed above.

### Result and remaining boundary

**Confirmed, paired ARMv6/ARMv7:** libsystem_sandbox.dylib has no image-load constructor or Objective-C load callback. Its sandbox service-loading path is entered only when a caller invokes _sandbox_init, _sandbox_init_with_parameters, or _sandbox_init_with_extensions. The image has no direct C++/locale/rune import or initializer surface.

This result is bounded to the pinned SDK image's own sections, undefined symbols and direct call graph. It does not claim that no other image can explicitly invoke a sandbox API from its own constructor, and it does not establish that the SDK UUIDs match a particular device runtime.

**Open / next:** continue the single libSystem re-export audit with the next system image iPhoneOS4.3.sdk/usr/lib/system/libsystem_info.dylib, in ARMv6/ARMv7. Check binary identity, dependencies, module initializer/Objective-C load surfaces and C++/locale/rune imports. Keep exact device-runtime UUID matching and the dyld/libdyld helper-table runtime mismatch Open.



## libsystem_info uses C rune tables and lazy API-driven module/TSD initialization, not an image constructor — paired ARMv6/ARMv7 trace (2026-12-29)

Pinned image: `iPhoneOS4.3.sdk/usr/lib/system/libsystem_info.dylib`, from `EachAndOther/Legacy-iOS-SDKs@f188cd4e635c290c8a041ce857981c3d1baebdc9`.
- Universal Mach-O: 429,088 bytes; blob SHA-1 `9b4e77a6feb653475bb45997b796afe1ed50a283`.
- ARMv6: slice offset `0x1000`, size 236,832, UUID `4f6432d37d1c3c59a9fa964499304461`.
- ARMv7: slice offset `0x3C000`, size 183,328, UUID `48016be86e3f3cd9aeee1c6590e1ac6f`.
- Both slices depend directly only on `/usr/lib/libgcc_s.1.dylib` and `/usr/lib/libSystem.B.dylib`; each has 183 undefined nlist entries.
- Neither slice contains `__mod_init_func`, `__mod_term_func` or any `__objc_*` section. No Itanium C++ ABI undefined imports are present.

### C rune/ctype imports are real, but are not the C++ std::ctype facet

Both slices have the same three undefined rune imports:
`__DefaultRuneLocale`, `___maskrune`, `___tolower`.
There are no undefined C++ ABI imports, and this image has no direct `setlocale`, `ios_base`, stream, or mangled `std::ctype<char>::id` reference.

The non-lazy pointer to `__DefaultRuneLocale` is resolved through the indirect-symbol table:
- V6 `__DATA,__nl_symbol_ptr` slot VA `0x2B084`.
- V7 `__DATA,__nl_symbol_ptr` slot VA `0x1E084`.

The C classification helper `___istype` reads that pointer in both slices and falls back to `___maskrune`:
- V6 `___istype`: `0x12A4–0x12E8`; GOT-relative pointer load/dereference at PCs `0x12B4–0x12C4`, `___maskrune` call at `0x12D4`.
- V7 `___istype`: `0x1600–0x1630`; GOT-slot formation/use at PCs `0x160A–0x1616`, `___maskrune` call at `0x1620`.

Two further concrete C-rune call paths:
- `_mklower`: V6 `0x147C–0x14B4`, calls `___istype` at `0x1494` and `___tolower` at `0x14A4`; V7 `0x1744–0x1768`, calls at `0x1754` and `0x175C`.
- `___ivaliduser_sa`: V6 `0x24478–0x247C8`, calls `___maskrune` at `0x2454C` and `___tolower` at `0x24564`; V7 `0x185C4–0x18818`, calls at `0x18656` and `0x18664`.

**Confirmed distinction:** libsystem_info consumes the C library's rune table and private rune helpers for C character classification/case conversion. That is not a C++ locale facet construction, does not assign `std::ctype<char>::id`, and does not establish a path into libstdc++'s lazy facet-ID machinery.

### Four built-in SI modules are registered in a data table and lazily initialized on lookup

Both slices contain a four-entry static module table in `__DATA,__data`. Each record is 12 bytes: module-name pointer, initializer function pointer, cached module-instance pointer. The third word is initially zero for all four entries.

| Order / name | V6 table record | V6 initializer | V7 table record | V7 initializer |
|---:|---:|---:|---:|---:|
| 1 / search | `0x2B7E0` | `0x14EB0` | `0x1E7E0` | `0x0E831` (Thumb entry; body `0x0E830`) |
| 2 / cache | `0x2B7EC` | `0x09BB4` | `0x1E7EC` | `0x072C5` (Thumb entry; body `0x072C4`) |
| 3 / file | `0x2B7F8` | `0x0A098` | `0x1E7F8` | `0x07619` (Thumb entry; body `0x07618`) |
| 4 / mdns | `0x2B804` | `0x133AC` | `0x1E804` | `0x0D589` (Thumb entry; body `0x0D588`) |

The corresponding module-name strings resolve exactly to `search`, `cache`, `file`, and `mdns`:
- V6 string VAs: `0x2938C`, `0x296F4`, `0x296FC`, `0x299D4`.
- V7 string VAs: `0x1C38C`, `0x1C6F4`, `0x1C6FC`, `0x1C9D4`.

The table iteration and lazy initializer call are explicit in `_si_module_with_name`:
- V6 function extent `0x18F8C–0x19124`. It steps the table by 12 bytes (including `ADD r4,#12` at PC `0x18FBC)), reads the cached instance at `[record+8]`, and if null loads the initializer at `[record+4]` and calls it with `BLX r3` at PC `0x18FE4`. A non-null returned module instance is stored back at `[record+8]` (PC `0x18FEC`).
- V7 function extent `0x111C0–0x112C4`. It steps the table by 12 bytes (`ADD r4,#12` at PC `0x111D8)), reads `[record+8]` at PC `0x111EA), loads the initializer pointer from `[record+4]` at `0x111F0`, calls it with `BLX r3` at PC `0x111F2`, and stores a non-null result back into the instance slot at PC `0x111F6`.

Thus the four `_si_module_static_*` functions are function pointers in an ordinary module registry; they are not entries in a Mach-O initializer section. They are executed only when the corresponding module name is requested and its cached instance has not yet been created. Their own `dispatch_once` guards then execute the associated block callback at most once.

### What the four lazy module callbacks do

The four wrapper functions call `_dispatch_once` at:
- V6: cache `0x9BD8`, file `0xA0BC`, mdns `0x133D0`, search `0x14ED4`.
- V7: cache `0x72D8`, file `0x762C`, mdns `0xD59C`, search `0xE844`.

The callback bodies are:
- Cache: `___si_module_static_cache_block_invoke_1`, V6 `0x9B74–0x9BB4`, V7 `0x729C–0x72C4`; direct calls to `_strdup` and `_calloc`.
- File: `___si_module_static_file_block_invoke_1`, V6 `0x9C48–0x9C70`, V7 `0x7338–0x7354`; direct call to `_strdup`.
- mDNS: `___si_module_static_mdns_block_invoke_1`, V6 `0x13338–0x133AC`, V7 `0xD534–0xD588`; direct calls to `_strdup`, `_pthread_atfork`, and `_getenv`.
- Search: `___si_module_static_search_block_invoke_1`, V6 `0x14BCC–0x14EB0`, V7 `0xE648–0xE830`; builds category module configuration, opens/reads/parses its search configuration, compares tokens, and frees/closes the temporary input.

The search callback calls `_si_module_config_modules_for_category` twice:
- V6 call PCs `0x14C18`, `0x14E30`.
- V7 call PCs `0xE676`, `0xE7BA`.
That helper calls `_si_module_with_name` (V6 PC `0x14B5C`; V7 PC `0xE600`) to resolve modules required by each category.

The normal API route is visible through `_si_search`:
- V6 `_si_search` extent `0xF46C–0xF4A4`, calls `_si_module_with_name` at PC `0xF490`.
- V7 `_si_search` extent `0xAB60–0xAB8C`, calls `_si_module_with_name` at PC `0xAB70`.
This function is called by explicit system-information APIs such as passwd/group/host/network/service/protocol/RPC/filesystem lookups. The module registry callback therefore belongs to lookup-time work. The image has no load constructor which eagerly walks the four-entry registry.

### Separate lazy per-thread data key

libsystem_info also has its own, independent lazy TSD path for list/item helpers:
- V6 `_LI_get_thread_info`: `0x19124–0x192A4`; `pthread_once` call at `0x19144`.
- V7 `_LI_get_thread_info`: `0x112C4–0x113B0`; `pthread_once` call at `0x112D6`.

The once callback is `__LI_data_init`:
- V6 callback body `0x19304–0x19344`; `pthread_key_create` call at `0x1931C`.
- V7 callback body `0x113F0–0x11418`; `pthread_key_create` call at `0x113FC`.

The key is stored at `__info_key` (V6 `0x2C1A0`; V7 `0x1F1A0`), its destructor is `__LI_data_free` (V6 `0x1936C`; V7 `0x11430`), and the success flag is `__info_key_ok` (V6 `0x2C19C`; V7 `0x1F19C`). The once-control word `__info_key_initialized` is in `__data` at V6 `0x2B81C` / V7 `0x1E81C`, initially `0x30B1BCBA`. Direct callers of `_LI_get_thread_info` are only the list/item helpers:
- V6 call PCs `0x192B0`, `0x192DC`, `0x192F4`, `0x19350`.
- V7 call PCs `0x113B6`, `0x113D4`, `0x113E4`, `0x1141E`.

This pthread key is created when those list/item APIs first need thread data; it is not an image constructor and is distinct from both C locale TSD key 10 and C++ `std::ctype<char>::id`.

### Result and remaining boundary

**Confirmed, paired ARMv6/ARMv7:** libsystem_info has no automatic image initializer, no Objective-C load section and no C++ ABI import surface. It genuinely consumes C rune data and helpers via `___istype`, `___maskrune` and `___tolower`. Its four built-in SI module factories are invoked through the `_si_module_with_name` data-table callback only on API lookup, and guarded by per-module `dispatch_once`; its thread-specific key is separately created through `pthread_once` from list/item APIs. None of these is a load-time C++ locale-facet initializer, and none assigns `std::ctype<char>::id`.

This is a bounded result for this image's own sections, import surface and direct call graph. It does not claim that a different image could never invoke a system-information API from one of its own constructors. The exact device-runtime UUID match and the existing dyld/libdyld `sHelpers` ABI mismatch remain **Open**.

**Open / next:** continue the single libSystem re-export audit with the next pinned system image `iPhoneOS4.3.sdk/usr/lib/system/libsystem_dnssd.dylib`, paired ARMv6/ARMv7. Check binary identity, dependencies, `__mod_init_func` / Objective-C load surfaces and C++/locale/rune import boundary; trace any genuine image-load callbacks rather than treating lazy DNS/API work as constructors.



## libsystem_dnssd has no image-load initializer or C++/locale import surface — paired ARMv6/ARMv7 census (2026-12-29)

Pinned image: `iPhoneOS4.3.sdk/usr/lib/system/libsystem_dnssd.dylib`, from `EachAndOther/Legacy-iOS-SDKs@f188cd4e635c290c8a041ce857981c3d1baebdc9`.
- Universal Mach-O: 90,816 bytes; blob SHA-1 `d1192a1778e16a72b6f21ba9ed0b4f6641975b67`.
- ARMv6 slice: offset `0x1000`, size 45,824, UUID `ae5699f9b74334ed851285c403719cb6`.
- ARMv7 slice: offset `0xD000`, size 37,568, UUID `c7cfe523e2d73521abc01587313ef730`.
- Both slices have 12 load commands and the same two direct dependencies: `/usr/lib/libgcc_s.1.dylib` and `/usr/lib/libSystem.B.dylib`.
- Each slice has 55 undefined nlist entries. Neither slice contains `__mod_init_func`, `__mod_term_func`, any `__objc_*` section or `LC_ROUTINES`.
- Neither slice imports Itanium C++ ABI symbols, locale/ctype/rune helpers, or Objective-C runtime symbols.

The image's undefined imports relevant to its public asynchronous API are blocks and dispatch primitives: `__NSConcreteStackBlock`, `_dispatch_source_type_read`, `_dispatch_source_create`, `_dispatch_source_set_event_handler`, `_dispatch_source_set_cancel_handler`, `_dispatch_source_cancel`, `_dispatch_resume`, and `_dispatch_release`. It also imports Mach message/port operations and pthread mutex lock/unlock for its DNS-SD transport/operation state.

**Confirmed, paired ARMv6/ARMv7:** this image contributes no automatic module initializer, no Objective-C load callback, and no direct C++/locale/rune import path. The dispatch and blocks imports are used by its DNS-SD API operations, not evidence of an image-load constructor.

**Open / next:** trace `_DNSServiceSetDispatchQueue` and its paired block-invoke helpers in both slices, then follow any callers to establish exactly when the dispatch source/read event machinery is attached. Keep that API-time callback path distinct from image-load initialization. Exact callback PCs, ownership and state writes remain to be recorded in the next bounded checkpoint.



## libsystem_dnssd installs read-source blocks only when DNSServiceSetDispatchQueue is explicitly invoked — paired ARMv6/ARMv7 trace (2026-12-29)

Pinned provider: `iPhoneOS4.3.sdk/usr/lib/system/libsystem_dnssd.dylib`, identity and load-surface census in the preceding section. The following trace maps the public dispatch-queue API to its blocks and lifecycle. The paired caller image `libsystem_network.dylib` is the separately pinned SDK binary recorded above (universal SHA-1 `4fccfb839c68d114dbbedb38685ca37d0aa29211`).

### _DNSServiceSetDispatchQueue creates a read source and attaches two stack blocks

Public entry extents:
- V6 `_DNSServiceSetDispatchQueue`: `0x1C0C–0x1D80`.
- V7 `_DNSServiceSetDispatchQueue`: `0x1558–0x163C`.

Both variants obtain the socket through `_DNSServiceRefSockFD`, check the DNSServiceRef's existing dispatch-source / queue fields, then create and install the source only when the explicit API call reaches the setup path. The source and queue are stored in the DNSServiceRef:
- `ref+0x38`: dispatch read-source pointer (V6 store PC `0x1CA8`; V7 `0x15A8`).
- `ref+0x3C`: supplied dispatch queue pointer (V6 store PC `0x1CCC`; V7 `0x15BC`).

The imported source type and block class resolve through non-lazy pointer slots:
- V6 `__nl_symbol_ptr` `0x8008` → `__dispatch_source_type_read`; `0x800C` → `__NSConcreteStackBlock`.
- V7 `__nl_symbol_ptr` `0x6008` → `__dispatch_source_type_read`; `0x600C` → `__NSConcreteStackBlock`.

Paired direct calls in the API body:

| Operation | ARMv6 PC | ARMv7 PC |
|---|---:|---:|
| obtain socket via `_DNSServiceRefSockFD` | `0x1C24` | `0x1566` |
| create `dispatch_source_type_read` source | `0x1CA0` | `0x15A4` |
| install read event handler block | `0x1D00` | `0x15D8` |
| install cancel handler block | `0x1D34` | `0x15F6` |
| resume source | `0x1D3C` | `0x15FC` |

The event block uses descriptor `___block_descriptor_tmp_1.106` at V6 `0x80E4` / V7 `0x60E4`; the cancel block uses `___block_descriptor_tmp_2.108` at V6 `0x80EC` / V7 `0x60EC`. The two blocks' invoke targets are in the same image.

### Event block calls DNSServiceProcessResult; cancel block closes the captured socket

Read event block:
- V6 `___DNSServiceSetDispatchQueue_block_invoke_1`: `0x4B3C–0x4B44`. It loads the captured DNSServiceRef from `block+0x14` at `0x4B3C`, then tail-branches to `_DNSServiceProcessResult` at `0x472C` (branch at `0x4B40`).
- V7 `___DNSServiceSetDispatchQueue_block_invoke_1`: `0x33D4–0x33E0`. It loads the captured DNSServiceRef from `block+0x14` at `0x33D8`, then BL-calls `_DNSServiceProcessResult` at `0x33DA`; the callee begins at `0x3134`.

Cancel block:
- V6 `___DNSServiceSetDispatchQueue_block_invoke_2`: `0x1D80–0x1D94`. It loads the captured socket fd from `block+0x14` at `0x1D88`, then calls `_close$NOCANCEL` at `0x1D8C`.
- V7 `___DNSServiceSetDispatchQueue_block_invoke_2`: `0x163C–0x1648`. It loads the captured fd from `block+0x14` at `0x1640`, then BLX-calls `_close$NOCANCEL` at `0x1642`.

The V6 block literal layout stores the DNSServiceRef capture at stack `sp+0x2C` while the event block base is `sp+0x18`, i.e. block offset `+0x14). The cancel block is based at `sp` and stores its captured fd at `sp+0x14). The corresponding V7 block bodies load the same `+0x14` field.

### Source lifetime is tied to DNSServiceRef deallocation and result processing

`_DNSServiceRefDeallocate` cancels and releases the stored read source when present:
- V6 source-cancel PC `0x3A74`; `_dispatch_release` PC `0x3A7C`.
- V7 source-cancel PC `0x28F4`; `_dispatch_release` PC `0x28FA`.

`_DNSServiceProcessResult` also cancels/releases the source on its error/terminal branches:
- V6 cancel/release pairs at PCs `0x4850/0x4858` and `0x492C/0x4934`.
- V7 pairs at `0x31DA/0x31E0` and `0x3266/0x326C`.

When no dispatch source is attached, the deallocation path closes the socket directly; when a source has been installed, the cancel block owns the deferred close. This matches the stored source/queue fields and captured-fd cancel handler.

### External caller chain proves this is explicit DNS/TCP API work

A complete direct BL/BLX scan of the paired `libsystem_network.dylib` images resolves calls to the `_DNSServiceSetDispatchQueue` import stub:
- V6 stub `0x2AD8`: callers `_tcp_connection_resolve_srv_result` at PC `0x1EF8`, and `___tcp_connection_start_block_invoke_1` at `0x234C`.
- V7 stub `0x1AD8`: callers `_tcp_connection_resolve_srv_result` at `0x139A`, and `___tcp_connection_start_block_invoke_1` at `0x1622`.

The start block is submitted by the explicit TCP connection start API; the second caller is the subsequent SRV lookup result path. The DNS-SD dispatch source is therefore attached as part of explicit DNS/network activity. There are no direct internal callers of `_DNSServiceSetDispatchQueue` inside `libsystem_dnssd.dylib` itself.

### Result and remaining boundary

**Confirmed, paired ARMv6/ARMv7:** `_DNSServiceSetDispatchQueue` creates a read dispatch source, stores it at DNSServiceRef `+0x38`, stores the supplied queue at `+0x3C`, installs an event block which calls `_DNSServiceProcessResult`, installs a cancel block which closes the captured socket fd, and resumes the source. Deallocation/result processing cancels and releases that source. The direct cross-image callers are the explicit TCP-start/DNS-SRV resolution callbacks in `libsystem_network`; this is not a module-load constructor or startup initializer.

This result is bounded to the pinned SDK images' own call graph and the identified cross-image API callsites. Other images may independently invoke the public DNS-SD API, but the SDK pair's own initialization sections contain no automatic source registration.

**Open / next:** continue the single libSystem re-export audit with `iPhoneOS4.3.sdk/usr/lib/system/libdnsinfo.dylib`, paired ARMv6/ARMv7. Check binary identity, dependencies, `__mod_init_func` / Objective-C load surfaces and C++/locale/rune imports; trace any genuine image-load callbacks rather than treating DNS or resolver APIs as constructors.



## libdnsinfo lazy DNS initialization uses one shared pthread_once control — paired ARMv6/ARMv7 trace (2026-12-29)

Pinned image: `iPhoneOS4.3.sdk/usr/lib/system/libdnsinfo.dylib`, from `EachAndOther/Legacy-iOS-SDKs@f188cd4e635c290c8a041ce857981c3d1baebdc9`.
- Universal Mach-O: 31,072 bytes; blob SHA-1 `935adfefcaa16d64825a20dfae956de16b631847`.
- ARMv6 slice: offset `0x1000`, size 14,704, UUID `43a17d1ecb743609b51550c158f3b64b`.
- ARMv7 slice: offset `0x5000`, size 10,592, UUID `21415179ffa03f949fa8cc851c6c31c7`.
- Both slices depend directly only on `/usr/lib/libgcc_s.1.dylib` and `/usr/lib/libSystem.B.dylib`; each has 25 undefined nlist entries. Neither slice has `__mod_init_func`, `__mod_term_func`, `__objc_*`, `LC_ROUTINES`, C++ ABI undefined imports or locale/ctype/rune imports.

### _dns_configuration_copy supplies a lazy once callback; it is not called by this image's own constructor

The externally visible `_dns_configuration_copy` calls `_pthread_once`, passing the data word `__dns_initialized` as once-control and local callback `___dns_initialize` as the initializer:
- V6: `_dns_configuration_copy` extent `0x1678–0x1B6C`; literal loads at PCs `0x1694`/`0x1698`, PC-relative address formation at `0x169C`/`0x16A0`, and `_pthread_once` call at `0x16A4`. The two resolved arguments are r0 = `__dns_initialized` VA `0x2068`, r1 = `___dns_initialize` VA `0x1B6C`.
- V7: `_dns_configuration_copy` extent `0x0868–0x0BCC`; literal loads at PCs `0x0874`/`0x087A`, address formation at `0x087C`/`0x087E`, and `_pthread_once` call at `0x0880`. Resolved arguments are r0 = `__dns_initialized` VA `0x1068`, r1 = `___dns_initialize` VA `0x0BCC`.

The once-control data word is initially `0x30B1BCBA` in both slices:
- V6 `__dns_initialized`: `0x2068 = 0x30B1BCBA`.
- V7 `__dns_initialized`: `0x1068 = 0x30B1BCBA`.

Neither `_dns_configuration_copy` nor the once callback `___dns_initialize` is an entry in an image initializer section. The image contains no such section in either architecture slice. A complete direct BL/BLX scan finds no internal direct caller of the public `_dns_configuration_copy`; its initiating caller is outside `libdnsinfo.dylib` and remains an external API boundary.

### DNS configuration notify-key accessor shares the same once-control and callback

The externally visible `_dns_configuration_notify_key` is a second accessor, but **not** a second once-initializer or a pthread-key creator. It passes the exact same `__dns_initialized` control and `___dns_initialize` callback to `_pthread_once`, then calls the local getter `__dns_configuration_notify_key`:
- V6 `_dns_configuration_notify_key` extent `0x1B90–0x1BBC`; `_pthread_once` at PC `0x1BA8`; getter call at `0x1BAC`. Its resolved once arguments are r0 = `0x2068` (`__dns_initialized`), r1 = `0x1B6C` (`___dns_initialize`).
- V7 `_dns_configuration_notify_key` extent `0x0BE4–0x0C04`; `_pthread_once` at PC `0x0BF0`; getter call at `0x0BF4`. Arguments are r0 = `0x1068`, r1 = `0x0BCC).

The function named `__dns_configuration_notify_key` is the post-once getter:
- V6 body `0x1BBC–0x1BCC`: loads an address literal `0x35C` and returns the pointer to cstring VA `0x1F24`.
- V7 body `0x0C04–0x0C10`: loads address literal `0x31A) and returns pointer to cstring VA `0x0F24`.
- Both strings are exactly `com.apple.system.SystemConfiguration.dns_configuration`.

Therefore the two exported accessors converge on a single process-once initialization. There is no separate `pthread_key_create` path at `__dns_configuration_notify_key`; it simply returns the notify service-name string after the once operation. No direct internal caller of the exported `_dns_configuration_notify_key` was found in the complete `libdnsinfo` text scan; its external caller remains outside this image.

### ___dns_initialize registers only a child-at-fork handler

The shared once callback is short and has only one direct call:
- V6 `___dns_initialize`: `0x1B6C–0x1B90`; calls `_pthread_atfork` at PC `0x1B84).
- V7 `___dns_initialize`: `0x0BCC–0x0BE4`; calls `_pthread_atfork` at PC `0x0BD8).

The callback arguments register no prepare or parent handler; it supplies only the child handler `___dns_fork_handler`:
- V6 child-handler body `0x1604–0x1614`; clears the `__dns_server` word at VA `0x209C`.
- V7 body `0x081C–0x082C`; clears `__dns_server` at VA `0x109C`.

That reset invalidates the process's cached DNS server port in the forked child; subsequent explicit DNS configuration work can reacquire it. This is process-once fork bookkeeping, not a locale/ctype or C++ facet initializer.

### DNS configuration fetch is a runtime API path

`_dns_configuration_copy` later calls:
- `_shared_dns_infoGet`: V6 PC `0x16C4`; V7 PC `0x0892`. That helper performs a Mach IPC round trip (`_mig_get_reply_port`, `_mach_msg`, `_mig_put_reply_port`, `_mig_dealloc_reply_port`).
- `__dns_configuration_server_port`: V6 PC `0x173C`; V7 PCs `0x08DE` and `0x08E6`. The helper consults `_getenv`, calls `_bootstrap_look_up2` for the DNS configuration service and uses bootstrap/error diagnostics if that lookup fails.

The service-name getter returns the same SystemConfiguration DNS service string as above. These calls are nested beneath an explicit DNS configuration API invocation, not the image load phase. The once callback does not perform Mach lookup or load another library; it only registers the at-fork child reset.

### Result and remaining boundary

**Confirmed, paired ARMv6/ARMv7:** `libdnsinfo.dylib` has no image-load initializer, Objective-C load section, C++ ABI import or locale/rune import. Its DNS setup is lazy: `_dns_configuration_copy` and `_dns_configuration_notify_key` both pass the same `__dns_initialized` control and `___dns_initialize` callback to `pthread_once`. That callback only registers the at-fork child handler, which clears `__dns_server`. The notify-key-named local helper is a string getter, not a second once callback or TSD-key creator. DNS service lookup and Mach RPC occur later under the explicit `_dns_configuration_copy` API.

This result is bounded to the pinned image and direct caller scan; callers of the exported DNS configuration APIs reside outside `libdnsinfo.dylib`. Exact device-runtime UUID matching and the existing dyld/libdyld `sHelpers` ABI mismatch remain **Open**.

**Open / next:** continue the single libSystem re-export audit with the next pinned system image `iPhoneOS4.3.sdk/usr/lib/system/libsystem_blocks.dylib`, paired ARMv6/ARMv7. Check binary identity, dependencies, `__mod_init_func` / Objective-C load surfaces and C++/locale/rune imports; trace true image-load callbacks separately from block runtime API calls.



## libsystem_blocks has no image-load initializer or C++/locale import surface — paired ARMv6/ARMv7 census (2026-12-29)

Pinned image: `iPhoneOS4.3.sdk/usr/lib/system/libsystem_blocks.dylib`, from `EachAndOther/Legacy-iOS-SDKs@f188cd4e635c290c8a041ce857981c3d1baebdc9`.
- Universal Mach-O: 35,968 bytes; blob SHA-1 `04e6143be358833308e6fa3d304431bed042cd90`.
- ARMv6 slice: offset `0x1000`, size 15,488, UUID `e3b784d21f9131bc8239a6cf706d8774`.
- ARMv7 slice: offset `0x5000`, size 15,488, UUID `ccc041df3de73eafb7a59e74cdb1702b`.
- Both slices have 12 load commands and the same two direct dependencies: `/usr/lib/libgcc_s.1.dylib` and `/usr/lib/libSystem.B.dylib`.
- Each slice has exactly nine undefined imports: `_OSAtomicCompareAndSwapInt`, `___sprintf_chk`, `_free`, `_malloc`, `_memcpy`, `_memmove`, `_printf`, `_sprintf`, and `dyld_stub_binder`.
- Neither slice contains `__mod_init_func`, `__mod_term_func`, any `__objc_*` section or `LC_ROUTINES). There are no Itanium C++ ABI imports, locale/ctype/rune helpers, or Objective-C runtime imports.

### Static Block runtime tables are data, not constructor side effects

The `__DATA,__data` section holds the concrete block class descriptors and runtime function pointers:
- `__NSConcreteStackBlock` at VA `0x203C).
- `__NSConcreteMallocBlock` at `0x20BC).
- `__NSConcreteAutoBlock` at `0x213C).
- `__NSConcreteFinalizingBlock` at `0x21BC).
- `__NSConcreteGlobalBlock` at `0x223C).
- `__NSConcreteWeakBlockVariable` at `0x22BC).
- Function slots/data entries include `__Block_release_object`, `__Block_deallocator`, `__Block_assign_weak`, `__Block_assign`, `__Block_retain_object`, `__Block_allocator`, `__Byref_flag_initial_value`, `__Block_memmove`, `__Block_setHasRefcount`, `__Block_copy_flag`, `__Block_copy_class`, and `__Block_copy_finalizing_class`.

The defined code includes `__Block_use_GC`, `__Block_use_GC5`, `__Block_use_RR`, `__Block_copy_internal`, `__Block_copy`, `__Block_release`, `__Block_object_assign`, and `__Block_object_dispose`. The presence of these public runtime configuration and allocation routines does not imply they execute at image load: neither slice has a Mach-O initializer section or Objective-C load section.

**Confirmed, paired ARMv6/ARMv7:** this image contributes no automatic module initializer, no Objective-C load callback, and no direct C++/locale/rune import path. Its concrete block class identities and dispatch functions exist as ordinary statically laid-out data.

**Open / next:** trace the explicit Block runtime setup entry points `__Block_use_RR`, `__Block_use_GC), and `__Block_use_GC5` plus direct in-image callers and their data writes. Establish whether they only configure block memory-management function pointers when explicitly invoked, or whether any hidden path reaches them during the dyld/libSystem image-load phase. Keep the scope on paired ARMv6/ARMv7 and do not infer constructor execution from the function/data symbols alone.



## libobjc imports Block invocation helpers but not Block ownership/GC setup — paired ARMv6/ARMv7 trace (2026-12-29)

Pinned source: `EachAndOther/Legacy-iOS-SDKs@f188cd4e635c290c8a041ce857981c3d1baebdc9`, path `iPhoneOS4.3.sdk/usr/lib/libobjc.A.dylib`.
- Exact Git blob SHA-1: `4c1097dfe511c70f5446bc2a296858ae290a2297`; independently recomputed Git blob SHA-1 from the fetched bytes matches this value. The exact file length is **2,287,808 bytes**. This corrects the earlier table value 2,325,939 bytes; the fat-slice extents end exactly at byte 2,287,808.
- ARMv6 slice: file offset `0x1000`, size `1,153,376`, UUID `8e441dd98af23222976ef3dfb358f8bd`.
- ARMv7 slice: file offset `0x11B000`, size `1,128,640`, UUID `6b51e76fde9f381bb7b3bc5badbfee3a`.
- Direct dependencies are `/usr/lib/libstdc++.6.dylib`, `/usr/lib/libgcc_s.1.dylib`, and `/usr/lib/libSystem.B.dylib`. There is no direct `libsystem_blocks.dylib` load command; the Block symbols are reached through the existing libSystem re-export path.
- The only `__mod_init_func` entry in each slice points to `__objc_init`: V6 section VA `0xCB284`, pointer `0x1000`; V7 section VA `0xC5284`, Thumb pointer `0x1001`.
- The Block-related undefined imports are exactly `__Block_copy`, `__Block_has_signature`, `__Block_release`, and `__Block_use_stret`. Their V6 stubs are `0x1714C`, `0x1715C`, `0x1716C`, `0x1717C`; V7 stubs are `0x1112C`, `0x1113C`, `0x1114C`, `0x1115C`. `__Block_use_stret` is a distinct block stret helper, not one of the ownership/GC configuration setters.
- Neither architecture imports `__Block_use_RR`, `__Block_use_GC`, or `__Block_use_GC5`. A byte-string scan of each complete slice also finds none of those three symbol names, so there is no literal-name `dlsym` request for them in this image.
- The previously traced `__objc_init` body registers the dyld image-state callbacks (V6 call PCs `0x1034` and `0x1048`; V7 `0x1028` and `0x1036`). The initializer's Block imports are the four operations above; no import or direct symbol reference provides a call edge to the three setup functions.

**Confirmed, paired ARMv6/ARMv7:** `libobjc.A.dylib` uses ordinary Block copy/release/signature/stret facilities, but it does not directly import or directly name-call `__Block_use_RR`, `__Block_use_GC`, or `__Block_use_GC5`. This closes the proposed direct `libobjc` → Block ownership/GC setup edge; it does not prove that no other image or synthesized indirect lookup can call those APIs.

**Open / next:** check the pinned Foundation image's early Objective-C load path and its direct/indirect references to the three setup APIs. Preserve the dyld state-45-before-module-initializer ordering already established; keep all other images and dynamically synthesized lookup names Open.


## Foundation non-lazy NSObject +load does not configure Block ownership/GC callbacks — paired ARMv6/ARMv7 trace (2026-12-29)

Pinned source: `EachAndOther/Legacy-iOS-SDKs@f188cd4e635c290c8a041ce857981c3d1baebdc9`, path `iPhoneOS4.3.sdk/System/Library/Frameworks/Foundation.framework/Foundation`.
- Exact Git blob SHA-1: `87dd8faf9b169bd3eed3a57a7843943c3b815bff`; fetched Mach-O length **4,072,176 bytes** (corrects the earlier table value 4,140,045 bytes).
- ARMv6 slice: file offset `0x1000`, size `2,037,968`, UUID `717fe9fa1b893c8bb0b37c8a48ff6754`.
- ARMv7 slice: file offset `0x1F3300`, size `2,028,272`, UUID `09ff368178c5321c9715b9c8d491d53f`. Slice extents end exactly at the 4,072,176-byte file boundary.
- Neither slice has `__mod_init_func`. Each has one `__objc_nlcatlist` entry and no `__objc_nlclslist`: V6 list VA `0x1509A8` contains category pointer `0x12FBA4`; V7 VA `0x14E924` contains pointer `0x12DB20`. The category is the already identified `NSObject` category.
- The category's `+[NSObject(NSObject) load]` IMP is V6 `0x19C0A` and V7 `0x19504`. Direct instruction trace:
  - V6: BL at `0x19C0E` targets `__NSInitializePlatform` at `0x0D2CA`, then `pop {pc}` returns.
  - V7: BL at `0x19508` targets `__NSInitializePlatform` at `0x0CF48`, then `pop {pc}` returns.
  The +load body has no second call, indirect BLX, or Block-related operation in either slice.
- `__NSInitializePlatform` reads environment flags through Foundation's `__NSGetEnvironmentVariable`, including `NSZombieEnabled` and `NSDeallocateZombies`, and stores diagnostic/platform flags. It does not configure Block ownership or GC callbacks.
- Block-related undefined imports in both slices are `__Block_copy` and `__Block_release`. `_dlsym` is also imported, but neither slice imports any of `__Block_use_RR`, `__Block_use_GC`, or `__Block_use_GC5`; a complete-slice byte scan finds no literal occurrence of these three names.
- The +load body itself consists of one direct call to `__NSInitializePlatform` followed by return. Thus the fact that Foundation has an early Objective-C load method does not create an early Block setup call through that category. The imported `_dlsym` means this bounded result does not by itself exclude an unrelated path elsewhere in Foundation that constructs a symbol name dynamically; no target name or such path is established by this scan.

**Confirmed, paired ARMv6/ARMv7:** Foundation's pre-initializer `NSObject +load` path performs environment/diagnostic setup only. The image imports Block copy/release operations but not the three ownership/GC setup APIs, and its sole non-lazy category method has no direct or indirect call to them. This closes the proposed Foundation `+load` direct route, not every possible runtime-created function-pointer path elsewhere in the image.

**Open / next:** inspect the next image or call path that could supply a dynamically constructed Block setup symbol or indirect callback. Keep the `_dlsym` import as a potential general mechanism until its relevant callsites/arguments are traced; do not infer a target from the import alone. Exact device-runtime UUID matching remains Open.


## libobjc's direct dlsym caller resolves the CoreFoundation constant-string class, not Block setup — 2026-12-29

Additional caller-chain check for the pinned `libobjc.A.dylib` blob `4c1097dfe511c70f5446bc2a296858ae290a2297`:

- ARMv6 `__read_images` begins at `0x12E4`. Its dynamic-loader call sequence contains:
  - `_dlopen` at call PC `0x1414` → stub `0x173BC`;
  - `_dlsym` at call PC `0x1428` → stub `0x173CC`;
  - `_dlclose` at call PC `0x144C` → stub `0x173AC`.
- The second argument to the `_dlsym` at `0x1428` is directly reconstructed from the PC-relative literal at VA `0x1B4C`: the loaded addend is `0x174BC`; the following `ADD r1,r1,pc` uses PC `0x142C`, yielding cstring VA `0x188E8`. The string at that exact address is `__CFConstantStringClassReference`. This is the one direct `_dlsym` branch caller found in the ARMv6 `__text` branch scan.
- ARMv6 has a separate `_dlopen` call at `0x13D5C` inside `_map_images_nolock` (function start `0x13C3C`). It is not a `_dlsym` callsite; its image-path/handle lifecycle is a distinct dynamic-loader path and is not promoted here to a Block setup edge.
- ARMv7 `__read_images` is at `0x1214`. The paired Thumb-2 branch scan finds no direct branch call to the `_dlsym`, `_dlopen`, or `_dlclose` stubs in that slice. The `__CFConstantStringClassReference` cstring still exists at slice-relative offset `0x128C8`, but no direct `_dlsym` caller was established there.
- Neither architecture has the literal names `__Block_use_RR`, `__Block_use_GC`, or `__Block_use_GC5`; the sole Block-related undefined import remains `__Block_use_stret` alongside `__Block_copy`, `__Block_has_signature`, and `__Block_release`.

**Confirmed, paired ARMv6/ARMv7:** the only direct `libobjc` `_dlsym` caller located is ARMv6 `__read_images`, and its requested symbol is `__CFConstantStringClassReference`, not a Block setup API. ARMv6's separate `_map_images_nolock` `_dlopen` and ARMv7's lack of a corresponding direct stub branch remain separate observations.

**Open:** an indirect function-pointer call or a synthesized symbol name cannot be excluded solely by the direct branch scan. The known direct `_dlsym` request is now accounted for and does not provide the proposed Block setup path. Continue the caller census outside `libobjc` and Foundation, preserving exact architecture/slice boundaries.


## Remaining usr/lib/system leaf images do not contain Block setup initializers or imports — paired ARMv6/ARMv7 census (2026-12-29)

Pinned source: `EachAndOther/Legacy-iOS-SDKs@f188cd4e635c290c8a041ce857981c3d1baebdc9`. The six remaining leaf images in `iPhoneOS4.3.sdk/usr/lib/system/` were fetched as complete universal Mach-O blobs and parsed in both ARM slices:

| Image | Bytes / Git blob SHA-1 | ARMv6 UUID | ARMv7 UUID |
|---|---|---|---|
| `libcache.dylib` | 66,416 / `3894dba716910efd46eecade3b42cbdc8e34ab9d` | `b4cbcc631dc2382bacb361fa38ed309b` | `d2f7fd2a352b3cd59c564be34b53cf80` |
| `libcopyfile.dylib` | 79,552 / `6ddb471d177ba9b00924014c7a536a82a1e38ef3` | `bf3bbb42912635d0be7bd646be0e2fd9` | `e57c2b9054b831d9a37119baaa4947cb` |
| `liblaunch.dylib` | 96,528 / `0cd40fe4006923258243a196bcf0a57e83b4cbd2` | `2efd5c005dbb31419582046694877654` | `f5ccc8234aea3ebd9a88bd37f0fa23ae` |
| `libmacho.dylib` | 68,208 / `fcab7d186ec117151d574b62f0a5dec4ca251b67` | `be8211230b8e3e5a9f120e55c4484477` | `43311c113a9d3182b7d007129819f029` |
| `libnotify.dylib` | 97,984 / `38b307dec0c8b7986862e46353f7346c7792127f` | `76b688ed710534c4a015257be705ce55` | `9d7198e91de9386a9e5ea43608a66a57` |
| `libremovefile.dylib` | 36,192 / `af193d24c632f68921cddeb2d2e9fa029ab38ab4` | `93d0d060a12c3b3d9214654eaa402625` | `e8858a499d663e6a9e3c188521273cc1` |

For all six images, both slices have the same direct dependencies `/usr/lib/libgcc_s.1.dylib` and `/usr/lib/libSystem.B.dylib`. None has `__mod_init_func`, `__mod_term_func`, an Objective-C section, or `LC_ROUTINES`; none imports `__Block_use_RR`, `__Block_use_GC`, or `__Block_use_GC5`; none imports `_dlsym`, `_dlopen`, or `_dlclose`; and the complete-slice byte scans find none of the three setup names.

Block-related undefined imports are limited to:
- `libcache.dylib`: `__NSConcreteGlobalBlock`.
- `libnotify.dylib`: `__Block_copy`, `__Block_object_assign`, `__Block_object_dispose`, `__Block_release`, `__NSConcreteGlobalBlock`, `__NSConcreteStackBlock`.
- The other four images: no Block-related undefined import.

**Confirmed, paired ARMv6/ARMv7:** these six remaining `usr/lib/system` leaf images supply no initializer or Objective-C load surface and no direct import/dynamic-loader edge to the three Block ownership/GC setup APIs. `libnotify`'s ordinary Block copy/object assign/dispose imports are API implementation linkage, not setup callbacks. This closes only this six-image subset, not the higher-level framework closure.

**Open / next:** inspect `CoreFoundation.framework/CoreFoundation` next because `libobjc.__read_images` directly resolves `__CFConstantStringClassReference` from it in ARMv6. Then continue the early framework closure and search for actual setup imports/calls, not merely Block usage.


## CoreFoundation registers Block retain/release callbacks from its LC_ROUTINES image initializer — paired ARMv6/ARMv7 trace (2026-12-29)

Pinned source: `EachAndOther/Legacy-iOS-SDKs@f188cd4e635c290c8a041ce857981c3d1baebdc9`, path `iPhoneOS4.3.sdk/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation`.
- Exact Git blob SHA-1: `c231496fc08ca04e4d22554a1e44ecfbdf22f08c`; file length **3,937,936 bytes**.
- ARMv6 slice: file offset `0x1000`, size `1,977,536`, UUID `436c685ea7c73a9daacb0bf51b404074`.
- ARMv7 slice: file offset `0x1E4000`, size `1,955,472`, UUID `a8444f997111304c9571b3ff974b769c`.
- Direct dependencies in both slices: `libicucore.A.dylib`, `libobjc.A.dylib`, `libz.1.dylib`, `libgcc_s.1.dylib`, and `libSystem.B.dylib`. CoreFoundation has no `__mod_init_func`, but it does have `LC_ROUTINES` (command `0x11`) in both slices. It imports the Mach-O symbol `__Block_use_RR`; it does not import `__Block_use_GC` or `__Block_use_GC5`.
- The pinned `iPhoneOS4.3.sdk/usr/include/mach-o/loader.h` comment for `struct routines_command` states that the dynamic linker fully binds the module defining the routine and calls it before any modules are used from the library and before the library's module initialization routines (C++ static constructors). This makes `LC_ROUTINES` a loader-managed image-initialization entry, not a lazy public API path.

### Paired call chain

| Edge | ARMv6 | ARMv7 |
|---|---|---|
| `LC_ROUTINES.init_address` | `0x7BE69` (Thumb) | `0x79035` (Thumb) |
| Target symbol | `___CFInitialize` at `0x7BE68` | `___CFInitialize` at `0x79034` |
| `___CFInitialize` → `___CFOAInitialize` | Thumb BL at PC `0x7C21C` → `0x7BDE0` | Thumb BL at PC `0x79414` → `0x78FAC` |
| `___CFInitialize` → `___CFMakeNSBlockClasses` | Thumb BL at PC `0x7C240` → `0xBE33A` | Thumb BL at PC `0x7943A` → `0xB98EC` |
| `___CFMakeNSBlockClasses` → `__Block_use_RR` | Thumb BLX at PC `0xBE41A` → stub `0xC1AB8` | Thumb BLX at PC `0xB99CE` → stub `0xBCDC8` |

### Callback arguments are the Objective-C retain/release wrappers

The final two setup arguments are not guessed from names or neighboring code; they are reconstructed from the PC-relative literal loads and the following `ADD ..., PC` instructions immediately before the BLX:

| Value passed | ARMv6 | ARMv7 |
|---|---|---|
| `r0` (first callback) | `0x1A069` → Thumb entry `_sendRetain` at `0x1A068` | `0x19681` → Thumb entry `_sendRetain` at `0x19680` |
| `r1` (second callback) | `0x1DDC5` → Thumb entry `_sendRelease` at `0x1DDC4` | `0x1D039` → Thumb entry `_sendRelease` at `0x1D038` |

Literal/add calculations:
- V6: `LDR r0` reads `0xFFF5BC4F` from VA `0xBE470`; `ADD r0,PC` at `0xBE416` uses PC `0xBE41A`, producing `0x1A069`. `LDR r1` reads `0xFFF5F9A9` from `0xBE474`; `ADD r1,PC` at `0xBE418` uses PC `0xBE41C`, producing `0x1DDC5`.
- V7: `LDR r0` reads `0xFFF5FCB3` from `0xB9A20`; `ADD r0,PC` at `0xB99CA` uses PC `0xB99CE`, producing `0x19681`. `LDR r1` reads `0xFFF63669` from `0xB9A24`; `ADD r1,PC` at `0xB99CC` uses PC `0xB99D0`, producing `0x1D039`.

The existing paired trace of `libsystem_blocks.dylib::__Block_use_RR` shows that this setter stores r0 into `__Block_retain_object` and r1 into `__Block_release_object`. Thus CoreFoundation supplies `_sendRetain` and `_sendRelease` as the process's Block ownership callbacks. CoreFoundation reaches the setter through its ordinary `libSystem.B.dylib` dependency; libSystem's previously traced re-export of `libsystem_blocks.dylib` provides the Block runtime symbol.

CoreFoundation also has one `__objc_nlcatlist` entry for an `NSObject` category. That is a separate Objective-C load surface; the setup call chain proven here is specifically `LC_ROUTINES` → `___CFInitialize` → `___CFMakeNSBlockClasses` → `__Block_use_RR`, not an inference from the category's existence.

**Confirmed, paired ARMv6/ARMv7:** CoreFoundation automatically configures the Blocks runtime's retain/release callbacks as part of its loader-managed image initialization. The call reaches `__Block_use_RR` with `_sendRetain` and `_sendRelease`; it is not dependent on an application later calling a public Block API. This is the first confirmed automatic caller for the three Block setup functions in the audited early image closure. The inspected CoreFoundation path configures RR only; it does not use the GC or GC5 setters.

**Open / next:** trace the exact image-initialization ordering for `LC_ROUTINES` relative to the Objective-C `+load` callbacks and `__mod_init_func` processing in this pinned dyld. Preserve the distinction between the guaranteed loader routine ordering stated in `mach-o/loader.h` and any ordering among separate callback classes not yet established. Exact device-runtime UUID matching remains Open.


## dyld orders Objective-C +load before LC_ROUTINES, then __mod_init_func — paired ARMv6/ARMv7 proof (2026-12-29)

Pinned source: `EachAndOther/Legacy-iOS-SDKs@f188cd4e635c290c8a041ce857981c3d1baebdc9`, path `iPhoneOS4.3.sdk/usr/lib/dyld`.
- Exact Git blob SHA-1: `4e00d5710638ce5c8bca2559633fc94a55a2df4c`; independently recomputed Git blob SHA-1 matches. Exact file length is **465,056 bytes** (corrects the earlier 472,808-byte table value).
- ARMv6 slice: file offset `0x1000`, size `229,424`, UUID `052095a806f33890bdeea9f444024d7b`.
- ARMv7 slice: file offset `0x3A000`, size `227,488`, UUID `bb9bfc7d242331d29a79adf7ef7aaa18`.

### 1. Objective-C state-45 notification happens before the image initializer virtual method

The previously traced `libobjc.__objc_init` registers a single-image handler at numeric state `0x2D` (45). That callback enters `_load_images` → `_prepare_load_methods` / `_call_load_methods`, which processes class/category `+load` methods.

The pinned dyld symbol table identifies `ImageLoader::recursiveInitialization` at V6 `0x2FE0A33C` and V7 `0x2FE0A5BC`. After recursively initializing dependencies, both bodies set state 45, notify the image-state handlers, and only then make the virtual call at `ImageLoader + 0x120`:
- V6: state 45 is prepared at image-relative offsets `0xA420/0xA426`; callback argument `r0=45` at `0xA42C`; the notification call is at `0xA432`; the initializer virtual call is at `0xA442`.
- V7: state 45 is prepared at `0xA69C/0xA6A0`; callback argument `r0=45` at `0xA69E`; the notification call is at `0xA6AC`; the initializer virtual call is at `0xA6BA`.

The `ImageLoaderMachO` vtable independently identifies that virtual slot as `ImageLoaderMachO::doInitialization`:
- V6 vtable `__ZTV16ImageLoaderMachO` at `0x2FE277BC`; address point `0x2FE277C4`; slot `addressPoint + 0x120 = 0x2FE278E4` contains Thumb pointer `0x2FE0C8D9`, targeting `doInitialization@0x2FE0C8D8`.
- V7 vtable at `0x2FE267BC`; address point `0x2FE267C4`; slot `0x2FE268E4` contains Thumb pointer `0x2FE0C921`, targeting `doInitialization@0x2FE0C920`.

Therefore the state-45 Objective-C callback, including `+load` dispatch, completes before the current image's `doInitialization` method begins. The same recursive path later sets state 50 and sends the state-50 notification only after the initializer method returns (V6 image-relative offsets `0xA446–0xA454`; V7 `0xA6BE–0xA6CC`).

### 2. doInitialization calls LC_ROUTINES before __mod_init_func

The paired `ImageLoaderMachO::doInitialization` bodies make two direct calls, in this order:

| Phase | ARMv6 | ARMv7 |
|---|---|---|
| `doInitialization` entry | `0x2FE0C8D8` | `0x2FE0C920` |
| first direct call: `doImageInit` | PC `0x2FE0C8E0` → `0x2FE0C7DC` | PC `0x2FE0C928` → `0x2FE0C81C` |
| second direct call: `doModInitFunctions` | PC `0x2FE0C8E8` → `0x2FE0C684` | PC `0x2FE0C930` → `0x2FE0C6C8` |

`doImageInit` is the image-level routine phase for `LC_ROUTINES`; `doModInitFunctions` walks the `S_MOD_INIT_FUNC_POINTERS` / `__mod_init_func` section. The pinned `mach-o/loader.h` comment for `struct routines_command` separately specifies that the dynamic linker calls the routine before modules are used and before the library's module-initialization routines. The binary call order agrees with that contract.

### Resulting per-image order

**Confirmed, paired ARMv6/ARMv7:**

`dependency initializers` → `state 45 notification / Objective-C +load` → `LC_ROUTINES (doImageInit)` → `__mod_init_func (doModInitFunctions)` → `state 50 notification`.

This is the relative order for a Mach-O image as it is recursively initialized; absent phases are simply skipped. It is not inferred from the public header's C++-constructor guarantee: the state-45-before-virtual-call edge is established by `recursiveInitialization`, the virtual slot is resolved through the concrete `ImageLoaderMachO` vtable, and the two initializer phases are ordered by direct calls in `doInitialization`.

### Applying the order to CoreFoundation's Block setup

The pinned CoreFoundation image has one `__objc_nlcatlist` entry: a category named `NSObject`. Its class-method list contains `load` (V6 IMP `0x26456`, V7 IMP `0x25328`) and `initialize`. Thus its `+load` is processed during the CoreFoundation state-45 callback, **before** its `LC_ROUTINES` entry `___CFInitialize` runs.

CoreFoundation has no `__mod_init_func`; its actual relevant sequence is therefore:
1. its `NSObject` category `+load` callback;
2. `LC_ROUTINES.init_address` → `___CFInitialize`;
3. `___CFInitialize` → `___CFMakeNSBlockClasses` → `__Block_use_RR` with `_sendRetain` / `_sendRelease`.

Foundation directly depends on CoreFoundation in both slices. Because dyld recursively initializes dependencies first, CoreFoundation's state-45 callback and `___CFInitialize` complete before Foundation's own state-45 `NSObject +load` callback.

**Conclusion:** the Block retain/release setup is automatic during CoreFoundation's image initialization, but it does **not** precede CoreFoundation's own Objective-C `+load`; it follows that callback. It does precede any Foundation `+load` and any app `__mod_init_func` reached after Foundation's dependency chain. Exact device-runtime UUID matching remains Open; the sequence above is confirmed for the pinned iPhoneOS 4.3 SDK dyld and paired ARM slices.


## CoreFoundation NSObject +load is Objective-C metadata work and does not use Block setup before LC_ROUTINES — 2026-12-29

Follow-up to the paired dyld order trace above: inspected the actual `CoreFoundation` non-lazy category method implementation that runs at state 45, before its own `LC_ROUTINES`.

- The sole `__objc_nlcatlist` entry in both slices points to the category named `NSObject`. Its class-method list has 46 entries and includes selector `load`: V6 IMP `0x26457` (function symbol `+[NSObject(NSObject) load]@0x26456`), V7 IMP `0x25329` (symbol `@0x25328`).
- V6 `+load` extent: `[0x26456, 0x26604)`; V7 extent: `[0x25328, 0x254BC)`. The paired disassembly has 33 and 31 indirect Thumb `BLX` callsites, respectively. Their stub targets resolve to Objective-C class/method/protocol metadata functions:
  - `_objc_lookUpClass`, `_object_getClass`;
  - `_protocol_copyMethodDescriptionList`;
  - `_class_getInstanceMethod`, `_class_getClassMethod`;
  - `_method_getName`, `_method_getImplementation`, `_method_getTypeEncoding`;
  - `_class_addMethod`, `_class_replaceMethod`, `_class_addProtocol`;
  - `_free` (for the copied protocol-method description list).
- None of those `+load` call targets is a Block runtime stub. In particular, the function does not call `__Block_copy`, `__Block_release`, or `__Block_use_RR`. The unique direct `__Block_use_RR` callsite in the entire CoreFoundation image remains the BLX inside `___CFMakeNSBlockClasses` (V6 PC `0xBE41A`; V7 PC `0xB99CE`), reached only from `___CFInitialize` via `LC_ROUTINES`.
- Thus the actual CoreFoundation state-45 `NSObject +load` work is Objective-C runtime metadata inspection/installation; the process Block RR callbacks are installed later by the image routine. This is consistent with the dyld per-image ordering already established and supplies no evidence that CoreFoundation's `+load` depends on preinstalled Block ownership callbacks.

**Confirmed, paired ARMv6/ARMv7:** CoreFoundation's own `+load` precedes `___CFInitialize`, but its resolved indirect call targets are Objective-C metadata APIs and do not touch the Block setup setter. The setup call remains in the subsequent `LC_ROUTINES` path. Exact device-runtime UUID matching remains Open.


### Locale/rune imports are API-time helpers, not an ICU image initializer — paired ARMv6/ARMv7 trace (2026-12-29)

The undefined imports are not enough to establish startup execution. The direct caller and argument trace gives the following bounded result:

| API | ARMv6 callsite / caller | ARMv7 callsite / caller | Proven arguments / effect |
|---|---|---|---|
| `_setlocale` | `0x20708`, private helper `0x206F4` | `0x20200`, private helper `0x201E4` | `r1=0` (NULL); queries current category, does not set a new locale |
| `_nl_langinfo` | `0x207E2`, `_uprv_getDefaultCodepage@0x207A4` | `0x202CE`, `_uprv_getDefaultCodepage@0x20290` | `r0=0`, which is `CODESET` in the pinned `langinfo.h`; reads current codeset |
| `___maskrune` | `0x16C16`, `_uplug_getPluginFile@0x16BEC`; `0x483BA`, `_uloc_openKeywordList@0x48312` | `0x16550`, `_uplug_getPluginFile@0x16524`; `0x48760`, `_uloc_openKeywordList@0x486BC` | character classification inside plugin-path / locale-keyword APIs |
| `___toupper` | `0xC7EA6`, `_ucol_findReorderingEntry` | `0xC7482`, `_ucol_findReorderingEntry` | character normalization inside collation lookup |
| `_mbstowcs` / `_wcstombs` | `_u_strToWCS` / `_u_strFromWCS` | `_u_strToWCS` / `_u_strFromWCS` | explicit wide/multibyte conversion APIs, not image-load code |

The shared private ICU helper containing the `_setlocale` call is not a continuation of the adjacent exported `_u_versionFromUString` symbol; that nearest-symbol attribution was a symbol-range artefact. Its direct callers are:
- `_uprv_getDefaultLocaleID`: V6 BL at `0x15B6`, V7 BL at `0x1216`, with `r0=6`. The pinned `locale.h` defines `LC_MESSAGES=6`.
- `_uprv_getDefaultCodepage`: V6 BL at `0x207CC`, V7 BL at `0x202B4`, with `r0=2`. The pinned `locale.h` defines `LC_CTYPE=2`.

Inside the shared helper, V6 PC `0x20706` and V7 PC `0x201FE` set `r1=0` immediately before the `_setlocale` call. Therefore the exact operations are `setlocale(LC_MESSAGES, NULL)` and `setlocale(LC_CTYPE, NULL)`: current-locale queries, not changes to process locale. The code then compares/falls back to environment values such as `LC_ALL` / category-specific values / `LANG`.

For the default-codepage path, `_uprv_getDefaultCodepage` calls `_nl_langinfo` on the uncached path with `r0=0`; pinned `langinfo.h` defines `CODESET=0`. It then caches/uses the returned codeset name. Its direct caller is `_ucnv_getDefaultName` (V6 PC `0x329DE`, V7 PC `0x324A6`), a default-converter API path, not a Mach-O initializer.

### CoreFoundation's own early initializer does not enter ICU's locale/default-codepage APIs

The earlier CoreFoundation trace gives this image-routine sequence:
- `___CFInitialize` calls `___CFOAInitialize`, `___CFStringInitializeSystemEncoding`, then `___CFMakeNSBlockClasses` (paired call PCs already listed above).
- `___CFStringInitializeSystemEncoding` calls `_CFStringGetSystemEncoding` (V6 PC `0x825E0`, V7 PC `0x7F664`).
- `_CFStringGetSystemEncoding` makes calls to the CF-local `_CFStringEncodingGetConverter` wrapper and `___CFSetCharToUniCharFunc`; it does not branch to ICU imports.
- The converter wrapper itself calls CoreFoundation's own `___CFGetConverter`: V6 BLX at `0x36F0` → `0x89FB0`; V7 BLX at `0x38B8` → `0x86FC8`. A full direct-ICU-stub and indirect-BLX scan of both `___CFGetConverter` bodies finds no ICU call target.
- The paired CoreFoundation scan also finds no direct ICU import callsite in `___CFOAInitialize`, `___CFInitialize` or `___CFStringInitializeSystemEncoding`. Its other ICU callsites belong to separate public/API paths such as date formatting, time-zone lookup, locale component operations, number formatting and tokenization.

**Confirmed, paired ARMv6/ARMv7:** ICU has no own loader initializer; its rune/locale imports are reached by explicit ICU APIs. The two observed `_setlocale` calls query `LC_MESSAGES` / `LC_CTYPE` with NULL locale, and `_nl_langinfo(CODESET)` reads the current codeset. The CoreFoundation image initializer's system-encoding setup resolves through CF's internal `___CFGetConverter` and does not enter ICU's default-locale/default-codepage APIs or any direct ICU import stub. This closes the proposed `CoreFoundation LC_ROUTINES → ICU setlocale/default-codepage` edge for the exact inspected path, not every possible later or indirect call in the process.


## liblockdown.dylib has no image initializer; its CoreFoundation type registration and run-loop socket source are API-time — paired ARMv6/ARMv7 trace (2026-12-29)

Pinned source: `EachAndOther/Legacy-iOS-SDKs@f188cd4e635c290c8a041ce857981c3d1baebdc9`, path `iPhoneOS4.3.sdk/usr/lib/liblockdown.dylib`.
- Exact Git blob SHA-1: `6c1712a7202bf44c5e3be788e46d7850bef2e12a`; file length **157,712 bytes**.
- ARMv7 slice: file offset `0x1000`, size `71,664`, UUID `14c89b7346433c1f8675f454531f6ca3`.
- ARMv6 slice: file offset `0x14000`, size `75,792`, UUID `811f722bd9ce398e80c0eb378107ea99`.
- Both slices have 15 load commands. Direct dependencies are identical: `MobileKeyBag.framework/MobileKeyBag`, `CoreFoundation.framework/CoreFoundation`, `Security.framework/Security`, `libgcc_s.1.dylib`, and `libSystem.B.dylib`.
- Neither slice has `LC_ROUTINES`, `__mod_init_func`, `__mod_term_func`, `__objc_nlcatlist`, `__objc_nlclslist`, `__objc_classlist`, or `__objc_catlist`. The `__DATA,__cfstring` section holds CoreFoundation string constants; it is not Objective-C load metadata.
- Each slice has 136 undefined symbols. Neither imports Block APIs, ICU or C locale/rune helpers, Itanium C++ ABI / libstdc++ locale helpers, `pthread_once`, `_dlsym`, `_dlopen`, `_dlclose`, or dispatch-source APIs. Notable direct imports are CoreFoundation collections/property lists/run-loop/socket functions, Security SSL/key/certificate functions, MobileKeyBag entry points, POSIX sockets/file APIs and `_OSAtomicCompareAndSwap32`.

### CF runtime type registration is a first-use path guarded by an atomic CAS

The only direct callsites to the two CF runtime imports in the image are:

| Operation | ARMv7 | ARMv6 |
|---|---|---|
| `_LockdownServiceCreate` → `_LockdownServiceGetTypeID` | Thumb BL PC `0x3AD6` → `0x3A74` | ARM BL PC `0x4948` → `0x48B8` |
| `_LockdownServiceGetTypeID` → `_OSAtomicCompareAndSwap32` | Thumb BLX PC `0x3A80` → stub `0x3FE0` | ARM BL PC `0x48D0` → stub `0x4FE0` |
| `_LockdownServiceGetTypeID` → `__CFRuntimeRegisterClass` | Thumb BLX PC `0x3A8E` → stub `0x4220` | ARM BL PC `0x48E4` → stub `0x5220` |
| `_LockdownServiceCreate` → `__CFRuntimeCreateInstance` | Thumb BLX PC `0x3AE2` → stub `0x4210` | ARM BL PC `0x495C` → stub `0x5210` |

The guard and cached TypeID are ordinary BSS globals:
- `___gLockdownServiceTypeInitialized`: V7 `0x8D20`; V6 `0x9D20`.
- `___gLockdownServiceTypeID`: V7 `0x8D24`; V6 `0x9D24`.
Both lie in the zero-filled `__DATA,__bss` section.

The calling convention at the CAS call is reconstructed directly from the instructions:
- V7 `_LockdownServiceGetTypeID`: `r0=0`, `r1=1`, `r2=&___gLockdownServiceTypeInitialized`, then BLX at `0x3A80`.
- V6: same values, with ARM BL at `0x48D0`.
The pinned SDK `usr/include/libkern/OSAtomic.h` defines `OSAtomicCompareAndSwap32(oldValue,newValue,theValue)` as comparing the current value and atomically storing `newValue` on a match, returning TRUE when the swap succeeds. Therefore this is a once-only, first-use gate over the zero-filled BSS flag. On the successful path `_LockdownServiceGetTypeID` calls `__CFRuntimeRegisterClass` with the static `___LockdownServiceClass` descriptor and stores the returned TypeID into `___gLockdownServiceTypeID`; later calls return the cached TypeID. `_LockdownServiceCreate` calls this getter before `__CFRuntimeCreateInstance`.

**Confirmed, paired ARMv6/ARMv7:** CF class registration is lazy and API-time, reached when a caller requests/creates a Lockdown service. It is not executed by a module initializer or Objective-C `+load`; the image has no such initializer surface. The two CF runtime imports do not form an image-load registration path.

### Lockdown socket sources are CFRunLoop sources, not libdispatch dispatch_sources

The service lifecycle calls the following functions on explicit service/run-loop operations:

| Operation | ARMv7 | ARMv6 |
|---|---|---|
| `_LockdownServiceCreate` → `_CFSocketCreateWithNative` | PC `0x3B3C` | PC `0x49EC` |
| `_LockdownServiceScheduleWithRunLoop` → `_CFSocketCreateRunLoopSource` | PC `0x39F0` | PC `0x47F0` |
| `_LockdownServiceScheduleWithRunLoop` → `_CFRunLoopAddSource` | PC `0x3A1E` | PC `0x4838` |
| `_LockdownServiceInvalidate` → `_CFRunLoopRemoveSource` | PC `0x398A` | PC `0x473C` |
| `_LockdownServiceSendMessage` → `_CFSocketSendData` | PC `0x3D20` | PC `0x4CF4` |

This is the CoreFoundation CFSocket/CFRunLoop API path. The image has no `dispatch_source_create`, dispatch queue, or Block imports, so its socket/run-loop lifecycle is distinct from the explicit dispatch-source lifecycle previously traced in `_tcp_connection_prepare_complete` and `_DNSServiceSetDispatchQueue`. SSL handshake and keypair generation are also API-time calls from `_lockssl_handshake` and `_lockcrypto_genenerate_keypair`, not startup hooks.

**Confirmed, paired ARMv6/ARMv7:** `liblockdown.dylib` contributes no early loader/ObjC initializer or Block/locale/C++ setup path. Its CF type registration, CFRunLoop socket-source scheduling, Security operations and network service lifecycle occur when the Lockdown API is used. This closes only the pinned SDK image's own initialization surface; other images can still call into these APIs later. Exact device-runtime UUID matching remains Open.


## UIKit.framework/UIKit has no own loader initializer or non-lazy Objective-C +load list — paired ARMv6/ARMv7 inventory (2026-12-29)

Pinned source: `EachAndOther/Legacy-iOS-SDKs@f188cd4e635c290c8a041ce857981c3d1baebdc9`, path `iPhoneOS4.3.sdk/System/Library/Frameworks/UIKit.framework/UIKit`.
- Exact Git blob SHA-1: `9b10242c905fc667de23345b5ba834d3dc6a8cbd`; file length **13,249,248 bytes**; `LC_ID_DYLIB=/System/Library/Frameworks/UIKit.framework/UIKit`, current version `0x05DC0000`, compatibility `0x00010000`.
- ARMv6 slice: file offset `0x1000`, size `7,146,688`, UUID `bb84547dcc87306e9e1498d86089c366`.
- ARMv7 slice: file offset `0x6D2000`, size `6,097,632`, UUID `c271b78464d93cb7bf28c6e49df293ba`.
- Both slices have 42 load commands. Direct dependency count is 32 and the ordered install-name list is identical in V6/V7: IOSurface, IOKit, `liblockdown`, MobileKeyBag, Foundation, GraphicsServices, JavaScriptCore, CoreGraphics, CoreFoundation, libobjc, SystemConfiguration, ImageIO, AddressBook, AudioToolbox, QuartzCore, SpringBoardServices, AppSupport, CoreText, ICU, MobileCoreServices, sqlite3, WebKit, WebCore, ProofReader, CFNetwork, libAccessibility, Accelerate, PrintKit, Security, libstdc++, libgcc_s, and libSystem. The complete exact load-command dependency list is recoverable from the pinned binary; this grouped list is only a readable index.
- Neither slice has `LC_ROUTINES`, `__mod_init_func`, or `__mod_term_func`.
- Both slices have ordinary Objective-C metadata: `__objc_classlist` size `0x9D8` (630 pointer entries), `__objc_catlist` size `0x520` (328 category pointers), `__objc_const`, selrefs, classrefs, superrefs and imageinfo. Crucially, neither slice has `__objc_nlclslist` or `__objc_nlcatlist`. Ordinary class/category metadata therefore does not establish a pre-initializer `+load` method list for UIKit.
- Each slice has 1,247 undefined symbols. The only four Itanium C++ ABI imports are `__ZSt17__throw_bad_allocv`, `__ZSt20__throw_length_errorPKc`, `__ZdlPv`, and `__Znwm` (allocation/deallocation and exception helpers). There are no imports for `std::locale`, `std::ctype` IDs, `ios_base::Init`, `has_facet`, `use_facet`, streams or stream buffers.
- Block imports are ordinary Block copy/object assignment/disposal and concrete class symbols: `__Block_copy`, `__Block_object_assign`, `__Block_object_dispose`, `__NSConcreteGlobalBlock`, `__NSConcreteStackBlock`, plus API names that include “Block” in their service names. There is no import or literal occurrence of `__Block_use_RR`, `__Block_use_GC`, or `__Block_use_GC5`.
- Locale-related imports include `_CFLocaleCopyCurrent`, `_CFLocaleCreate`, `_CFLocaleGetIdentifier`, `_CFLocaleGetValue`, `_CFStringCompareWithOptionsAndLocale`, several `NSLocale` constants/class references, `__DefaultRuneLocale`, `___maskrune` and `___toupper`. There is no `_setlocale` or `_nl_langinfo` import. These imports indicate UIKit's locale-aware API surface, not a loader initializer or static locale constructor.

**Confirmed, paired ARMv6/ARMv7:** UIKit is a large Objective-C image with ordinary class/category metadata and locale-aware API imports, but it has no own `LC_ROUTINES`, C/C++ module-initializer table, terminator table, or non-lazy Objective-C load-method lists. Its C++ ABI surface is limited to allocation/exception helpers, not standard locale/facet or iostream initialization. The ordinary `__objc_classlist`/`__objc_catlist` entries are class metadata, not proof of eager `+load` execution. This is a bounded image-level conclusion; dependencies have their own initialization, and later UIKit API calls or an external image callback can still reach locale-aware methods. Exact SDK-vs-device UUID matching remains Open.


## OpenGLES and OpenAL framework images have no own loader initializer — paired ARMv6/ARMv7 baseline (2026-12-29)

Pinned source: `EachAndOther/Legacy-iOS-SDKs@f188cd4e635c290c8a041ce857981c3d1baebdc9`. Both binaries were confirmed as actual files in the SDK framework directories, not inferred from framework names.

| Image | Git blob SHA-1 | File bytes | ARMv6 UUID (offset / size) | ARMv7 UUID (offset / size) |
|---|---|---:|---|---|
| `OpenGLES.framework/OpenGLES` | `8d3f4ffcfd88e53bc086ee77c52966a43c78b022` | 190,096 | `807c84fb43dc34d48b5cf98c497b876e` (`0x1000 / 96,000`) | `5a76beaeaa013f0cbf16e5cb154598ab` (`0x19000 / 87,696`) |
| `OpenAL.framework/OpenAL` | `6b61327357f9e387cdb394975ccd8a390adfa8ee` | 289,408 | `d43f3f45d20d3b7a92f8786d0dc9d267` (`0x1000 / 162,624`) | `162722d7da273d649798b27ae0e4458c` (`0x29000 / 121,472`) |

### Initializer and Objective-C load surfaces

| Surface | OpenGLES V6/V7 | OpenAL V6/V7 |
|---|---|---|
| `LC_ROUTINES` | absent | absent |
| `__mod_init_func` | absent | absent |
| `__mod_term_func` | absent | absent |
| `__objc_nlclslist` / `__objc_nlcatlist` | absent | absent |
| ordinary ObjC class/category sections | one `__objc_classlist` pointer (8 bytes); no `__objc_catlist` | no `__objc_*` sections |
| undefined symbols | 56 | 93 |

OpenGLES' single ordinary class-list pointer does not constitute a non-lazy `+load` list. Neither image contains a dyld-managed C initializer, terminator or Objective-C non-lazy class/category loader list in either architecture. OpenAL's `__dof_OpenAL` section is DTrace metadata, not an initializer section.

### Direct dependency lists (same order in V6 and V7)

OpenGLES:
1. `/System/Library/Frameworks/OpenGLES.framework/libGFXShared.dylib`
2. `/System/Library/Frameworks/IOKit.framework/Versions/A/IOKit`
3. `/System/Library/Frameworks/Foundation.framework/Foundation`
4. `/System/Library/PrivateFrameworks/IOMobileFramebuffer.framework/IOMobileFramebuffer`
5. `/System/Library/PrivateFrameworks/IOSurface.framework/IOSurface`
6. `/usr/lib/libstdc++.6.dylib`
7. `/usr/lib/libgcc_s.1.dylib`
8. `/usr/lib/libSystem.B.dylib`
9. `/usr/lib/libobjc.A.dylib`
10. `/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation`

OpenAL:
1. `/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation`
2. `/System/Library/Frameworks/AudioToolbox.framework/AudioToolbox`
3. `/usr/lib/libstdc++.6.dylib`
4. `/usr/lib/libgcc_s.1.dylib`
5. `/usr/lib/libSystem.B.dylib`

### Import surfaces — classification only at this checkpoint

- OpenGLES has no direct C++ ABI, Block, dispatch, or locale/rune imports. It does import `_dlopen`, `_dlsym`, `_dlclose`, `_pthread_once`, mutex/TLS functions, Objective-C messaging and CoreFoundation string conversion. Those loader and once-only call paths are an API-level surface and are the next bounded trace; their presence alone does not establish that they run during image initialization.
- OpenAL has no Block/dispatch or dynamic-loader imports. It imports C rune helpers (`__DefaultRuneLocale`, `___maskrune`, `___toupper`) and a small C++ ABI surface: red-black-tree helpers, RTTI vtables/typeinfo, `operator new/delete`, and C++ exception runtime functions. These imports alone do not imply constructor execution; neither slice has a module initializer section or `LC_ROUTINES`.
- OpenAL's direct AudioToolbox dependency and its audio graph/unit imports belong to its normal audio API. The existence of those imports does not establish audio graph creation at image load.

**Confirmed, paired ARMv6/ARMv7:** neither OpenGLES nor OpenAL contributes its own dyld image initializer, C++ module-initializer table, terminator table or non-lazy Objective-C `+load` list. OpenGLES has an ordinary one-entry ObjC class list only; OpenAL has no ObjC sections. Exact device-runtime UUID matching remains Open.

**Open / next:** resolve OpenGLES' `dlopen/dlsym/dlclose` and `pthread_once` callsites, their actual target names, owner functions and arguments in both slices. Determine whether the path is lazy renderer/plugin selection or can be entered from any initializer. Keep OpenAL C++/rune callsites as API-time unless a real initializer caller is found.


### OpenGLES dynamic-loader entry is called from EAGLSharegroup initialization, not an image initializer — paired ARMv6/ARMv7 trace (2026-12-29)

The only direct branch-and-link callsite to the internal symbol `_eagl_init` in the complete `__text` section is inside the Objective-C instance initializer `-[EAGLSharegroup initWithAPI:]`:

| Slice | Caller | Call instruction | Target |
|---|---|---|---|
| ARMv6 | `-[EAGLSharegroup initWithAPI:] @ 0x6B54` | ARM BL at PC `0x6BFC` | `_eagl_init @ 0x7200` |
| ARMv7 | `-[EAGLSharegroup initWithAPI:] @ 0x4FAC` | Thumb BL at PC `0x5016` | `_eagl_init @ 0x5428` |

A full direct BL/BLX target scan over both architecture `__text` ranges found no other direct caller of `_eagl_init`. The two function ranges are bounded by the next nlist function symbols: V6 caller `[0x6B54, 0x6D48)`, callee `[0x7200, 0x76BC)`; V7 caller `[0x4FAC, 0x5100)`, callee `[0x5428, 0x57B0)`.

This is a normal Objective-C object-initialization path, not a Mach-O load hook. The OpenGLES image itself was independently checked above to have no `LC_ROUTINES`, `__mod_init_func`, `__mod_term_func`, `__objc_nlclslist` or `__objc_nlcatlist` in either slice. Therefore the dynamic engine loader is reached when code creates an `EAGLSharegroup` (and executes its `initWithAPI:` method), rather than being directly dispatched by OpenGLES' own automatic dyld initializer.

**Confirmed, paired ARMv6/ARMv7:** `_eagl_init` has exactly one direct in-image caller, `-[EAGLSharegroup initWithAPI:]`, with the call PCs above. This establishes the API-time entry boundary for the OpenGLES image. It does not by itself prove which higher-level caller constructs the sharegroup, nor exclude a different image's initializer explicitly constructing one; those are separate reachability questions.

**Next trace:** resolve the `_eagl_init` entry's `pthread_once` callback/control arguments and its CFBundle-derived `dlopen` path / `dlsym` symbol names. The imported calls are not evidence of execution until a caller reaches this method.


### OpenGLES _eagl_init pthread_once callback sets up the EAGL mutex and TLS destructor key — paired ARMv6/ARMv7 trace (2026-12-29)

The only direct _eagl_init caller found above invokes pthread_once before entering the remaining renderer discovery path. The call ABI and once callback are:

| Operation | ARMv6 | ARMv7 |
|---|---|---|
| _eagl_init entry | 0x7200 | 0x5428 |
| pthread_once call | ARM BL PC 0x7228 | Thumb BLX PC 0x5442 |
| once-control pointer (r0) | 0x114CC | 0xF4CC |
| initializer callback (r1) | _eagl_init_once@0x70CC | Thumb pointer 0x5365 (_eagl_init_once@0x5364) |

The control word is distinct from the TLS key and mutex storage:
- _eagl_mutex: V6 0x114D8; V7 0xF4D8.
- TLS key storage passed to pthread_key_create: V6 0x114D4; V7 0xF4D4.

The one-time callback bodies and their direct imported calls:

| Callback action | ARMv6 | ARMv7 |
|---|---|---|
| _eagl_init_once extent | [0x70CC,0x7110) | [0x5364,0x5390) |
| pthread_mutex_init(&_eagl_mutex, NULL) | ARM BL PC 0x70E0 | Thumb BLX PC 0x536E |
| check mutex-init result | cmp r0,#0; popne | cbnz r0, return |
| pthread_key_create(&tlsKey, _eagl_ctx_tls_destroy) | ARM BL PC 0x70FC | Thumb BLX PC 0x537C |
| TLS destructor function pointer | 0x7030 | Thumb pointer 0x52F5 (_eagl_ctx_tls_destroy@0x52F4) |

The first call's register setup is explicit: r0=&_eagl_mutex, r1=0 (NULL). If pthread_mutex_init reports failure, the callback returns without creating the TLS key. Otherwise the second call receives r0=&tlsKey, r1=_eagl_ctx_tls_destroy.

**Confirmed, paired ARMv6/ARMv7:** _eagl_init establishes this once-only EAGL synchronization/TLS substrate when an EAGLSharegroup init path reaches it. The callback does not call Block APIs, Objective-C registration, or any image initializer; it initializes a pthread mutex and a per-thread context-key destructor. This is separate from dyld image initialization and separate from the later dlopen/dlsym engine discovery.

**Next trace:** resolve the CFBundle lookup string, constructed engine path, dlopen flags, and all dlsym symbol names/indirect calls with the paired instruction and literal-pool addresses.


### OpenGLES resolves and invokes the GLEngine bundle API, then loads the MBX EGL interface — paired ARMv6/ARMv7 trace (2026-12-29)

The API-time path from _eagl_init was decoded against the exact V6 ARM / V7 Thumb instructions, literal pools, __cstring, __const and __cfstring sections.

#### Bundle path and GLEngine dlopen

The first CoreFoundation lookup is CFBundleGetBundleWithIdentifier:
- V6 call PC 0x7290 passes CFString object 0x11420; V7 call PC 0x5490 passes CFString object 0xF420.
- The paired __cfstring records point to the cstring "com.apple.opengles" (V6 payload 0x10CF8; V7 payload 0xECF8).

The code then follows the returned bundle URL through CFBundleCopyBundleURL, CFURLCopyAbsoluteURL, CFURLCopyFileSystemPath and CFStringGetCString into a local path buffer. It appends the exact suffix by calling strlcat:
- V6 PC 0x7314: r0=local path buffer, r1=0x10D0C ("/GLEngine.bundle/GLEngine"), r2=1024.
- V7 PC 0x54F2: r0=local path buffer, r1=0xED0C (same suffix), r2=1024.

The following dlopen call is:
- V6 ARM BL PC 0x7320; r0=the constructed path, r1=5.
- V7 Thumb BLX PC 0x54FA; r0=the constructed path, r1=5.

The pinned iPhoneOS 4.3 usr/include/dlfcn.h defines RTLD_LAZY=0x1 and RTLD_LOCAL=0x4, so flag value 5 is exactly **RTLD_LAZY | RTLD_LOCAL** (not RTLD_NOW or RTLD_GLOBAL). The returned handle is stored in image data for the subsequent symbol lookups.

#### GLEngine initialization symbol and its 18-entry GLI dispatch table

The first dlsym resolves "gliInitializeLibrary":
- V6: BL PC 0x7340, r1 resolves to cstring 0x10D28.
- V7: Thumb BLX PC 0x550C, r1 resolves to cstring 0xED28.
The returned function pointer is checked and then invoked indirectly:
- V6: BLX r6 at PC 0x73E8.
- V7: BLX r5 at PC 0x5580.

After that initialization call, a second dlsym callsite runs in a loop over an exact 18-entry name table in __const. The table begins at V6 0x10DC0 / V7 0xEDC0. Each name slot is 0x20 bytes, the loop increments the string pointer by 32 bytes and the destination function-pointer slot by 4 bytes, and it stops after 18 entries (576 bytes of names). The dlsym callsite is V6 PC 0x7414 / V7 PC 0x559E. It looks up each name against the saved GLEngine handle and writes the result into the 18-slot function table. A missing required pointer follows the failure path and closes the opened image.

The 18 names in order, identical in both slices:

| Index | Symbol |
|---:|---|
| 0 | gliChoosePixelFormat |
| 1 | gliDestroyPixelFormat |
| 2 | gliQueryRendererInfo |
| 3 | gliDestroyRendererInfo |
| 4 | gliCreateContext |
| 5 | gliCreateContextWithShared |
| 6 | gliDestroyContext |
| 7 | gliAttachDrawable |
| 8 | gliAttachDrawableWithOptions |
| 9 | gliSwapBuffers |
| 10 | gliSetInteger |
| 11 | gliGetInteger |
| 12 | gliGetAttribute |
| 13 | gliSetAttribute |
| 14 | gliCopyAttributes |
| 15 | gliGetVersion |
| 16 | gliBindViewES |
| 17 | gliPresentViewES |

The name table addresses are V6 0x10DC0 through 0x10FE0 and V7 0xEDC0 through 0xEFE0, at 0x20-byte intervals.

#### IOKit accelerator discovery and the MBX EGL interface bundle

The same _eagl_init path performs two early IOServiceMatching lookups using the literal service names:
- "IOAcceleratorES": V6 PC 0x7370; V7 PC 0x5532.
- "IOAcceleratorES_A0": V6 PC 0x7398; V7 PC 0x5546.

A later IOMasterPort / IOServiceMatching / IOServiceGetMatchingServices / IOIteratorNext sequence queries "AppleMBXDevice":
- IOServiceMatching call: V6 PC 0x74AC; V7 PC 0x5602.
- literal: V6 cstring 0x10D40; V7 cstring 0xED40.

It then uses the OpenGLES bundle itself to locate the separate MBX engine bundle:
- CFBundleGetBundleWithIdentifier again receives CFString "com.apple.opengles": V6 PC 0x74F4; V7 PC 0x563A.
- CFBundleCopyResourceURL receives CFString "MBXGLEngine" (V6 CFString object 0x11430 / V7 0xF430), type CFString "bundle" (0x11440 / 0xF440), and a NULL subdirectory: V6 PC 0x7514; V7 PC 0x5650.
- CFBundleCreate creates that resource bundle: V6 PC 0x7540; V7 PC 0x566E.
- CFBundleGetDataPointerForName receives CFString "GLESGetEGLInterface" (V6 CFString object 0x11450 / V7 0xF450): V6 PC 0x7568; V7 PC 0x5686.
- The returned interface function pointer is checked and invoked indirectly: V6 BLX r4 at PC 0x7574; V7 BLX r0 at PC 0x569C.

The four paired CFString objects are in the OpenGLES __DATA,__cfstring section:
- V6: 0x11420 com.apple.opengles; 0x11430 MBXGLEngine; 0x11440 bundle; 0x11450 GLESGetEGLInterface.
- V7: 0xF420, 0xF430, 0xF440, 0xF450 respectively.

**Confirmed, paired ARMv6/ARMv7:** _eagl_init does not merely import dlopen/dlsym. Once reached from EAGLSharegroup initialization, it constructs a bundle-relative GLEngine path, opens it with RTLD_LAZY|RTLD_LOCAL, calls gliInitializeLibrary, resolves an 18-entry GLI function table, queries IOKit accelerator services, then resolves/calls GLESGetEGLInterface from the MBXGLEngine.bundle resource. This remains an API-time path within the inspected OpenGLES image; the image itself has no loader initializer. Higher-level/cross-image callers of EAGLSharegroup construction are still Open.

**Open / next:** trace _eagl_dealloc and any paired gliTerminateLibrary/dlclose use so the lifetime/teardown side is attributed separately; do not assume the unload string is used by this initialization body.


### OpenGLES GLI engine teardown runs on final EAGLSharegroup deallocation — paired ARMv6/ARMv7 trace (2026-12-29)

The only direct in-image caller of _eagl_dealloc is the Objective-C deallocator -[EAGLSharegroup dealloc]:

| Slice | Caller | Call instruction | Target |
|---|---|---|---|
| ARMv6 | -[EAGLSharegroup dealloc]@0x6D48 | ARM BL PC 0x6DF0 | _eagl_dealloc@0x7110 |
| ARMv7 | -[EAGLSharegroup dealloc]@0x5100 | Thumb BL PC 0x5158 | _eagl_dealloc@0x5390 |

The paired _eagl_dealloc extents are V6 [0x7110,0x7200) and V7 [0x5390,0x5428). Its first operation is to lock the same global _eagl_mutex initialized by _eagl_init_once; the final operation unlocks that same mutex:
- V6: pthread_mutex_lock PC 0x7124, pthread_mutex_unlock PC 0x71D0, both with r0=&_eagl_mutex=0x114D8.
- V7: pthread_mutex_lock PC 0x5398, pthread_mutex_unlock PC 0x53FA, both with r0=&_eagl_mutex=0xF4D8.

#### Plugin reference-count guard

_eagl_init increments the data symbol _eagl_plugin_refcount using OSAtomicAdd32(+1, &refcount):
- V6 PC 0x7244, refcount 0x11504.
- V7 PC 0x5454, refcount 0xF504.

_eagl_dealloc performs the paired OSAtomicAdd32(-1, &refcount):
- V6 PC 0x7134, args r0=-1, r1=&_eagl_plugin_refcount=0x11504.
- V7 PC 0x53A4, args r0=-1, r1=&_eagl_plugin_refcount=0xF504.

The pinned usr/include/libkern/OSAtomic.h says OSAtomicAdd32 atomically adds the amount and returns the new value. The deallocator compares that returned value to zero and exits the cleanup path when it is nonzero. Therefore engine teardown is deferred until the final plugin/sharegroup reference is released. It also checks the BSS flag _eagl_initialized before entering final cleanup:
- V6 flag address 0x11508.
- V7 flag address 0xF508.

#### Final GLI teardown order

When the decremented count reaches zero and _eagl_initialized is set, and the saved GLEngine handle is non-null, the code performs this paired sequence:

| Order | Action | ARMv6 | ARMv7 |
|---:|---|---|---|
| 1 | Load the GLI function-table slot at handle-storage + 8; load opaque pixel-format value from 0x114C4 / 0xF4C4; indirect-call slot 1 (gliDestroyPixelFormat) | BLX r3 PC 0x7178 | BLX r3 PC 0x53C4 |
| 2 | Resolve gliTerminateLibrary using saved GLEngine handle | dlsym PC 0x718C, name cstring 0x10CE4 | dlsym PC 0x53CE, name cstring 0xECE4 |
| 3 | Invoke the returned termination function pointer | BLX r0 PC 0x7190 | BLX r0 PC 0x53D2 |
| 4 | Close the GLEngine handle | dlclose PC 0x7198 | dlclose PC 0x53D6 |
| 5 | Clear the saved GLEngine handle | store PC 0x719C | store PC 0x53DA |

The function-table slot mapping is unambiguous: the table begins at handle-storage + 4; slot 0 is gliChoosePixelFormat, slot 1 at +8 is gliDestroyPixelFormat, as established by the 18-name table recorded above. The opaque value passed to slot 1 is the pointer stored at V6 0x114C4 / V7 0xF4C4; no semantic label for this storage word is assumed here.

After the engine handle path:
- The function conditionally calls CFRelease on the retained _mbx_engine_bundle global (V6 0x1150C; V7 0xF50C) and clears that global.
- It clears an additional unnamed data slot at V6 0x114C8 / V7 0xF4C8.
- It clears _eagl_initialized (V6 0x11508; V7 0xF508) and unlocks _eagl_mutex.

The teardown entry is therefore not a call to gliTerminateLibrary merely because its name appears in __cstring: both disassemblies contain a direct dlsym(handle, "gliTerminateLibrary") call followed by an indirect call of its result and then dlclose(handle).

#### TLS destructor remains a separate ownership path

The pthread key destructor registered by _eagl_init_once is _eagl_ctx_tls_destroy (V6 0x7030, V7 0x52F4). Its body contains one call to objc_msgSend (V6 PC 0x7044; V7 PC 0x5300), while _eagl_ctx_tls_set is called from +[EAGLContext setCurrentContext:] (V6 PC 0x6A18; V7 PC 0x4ECA) and uses pthread_setspecific. The selector passed by the TLS destructor has not yet been conclusively resolved; do not identify it as release without resolving the selector object. No direct in-image BL caller of the registered TLS destructor exists, as expected for a pthread key callback.

**Confirmed, paired ARMv6/ARMv7:** GLI teardown is driven by -[EAGLSharegroup dealloc] through _eagl_dealloc, guarded by a decrement of the named _eagl_plugin_refcount. On the final reference it destroys the stored pixel-format value using GLI slot 1, resolves and invokes gliTerminateLibrary, closes the GLEngine handle, releases the retained MBX bundle, clears state and unlocks _eagl_mutex. This is the symmetric API-time counterpart to the earlier lazy loader path, not an image initializer.

**Open / next:** resolve the objc_msgSend selector used by _eagl_ctx_tls_destroy from its actual selector/data reference; then trace cross-image callers of EAGLSharegroup construction separately from the already-closed in-image loader/teardown paths.


### OpenGLES TLS destructor selector is release — paired ARMv6/ARMv7 reference resolution (2026-12-29)

The objc_msgSend in _eagl_ctx_tls_destroy can now be tied to the exact Objective-C selector reference rather than inferred from the ownership pattern.

| Slice | Literal / address calculation | Selector reference slot | Referenced selector string |
|---|---|---|---|
| ARMv6 | LDR literal at 0x7038 reads 0xA2E0; following LDR at 0x7040 uses ARM PC=0x7048, so the selector-ref slot is 0x7048+0xA2E0=0x11328 | __objc_selrefs slot 0x11328 contains 0x10A42 | cstring 0x10A42 = release |
| ARMv7 | LDR literal at 0x52F8 reads 0xA028; ADD PC at 0x52FC uses PC=0x5300, giving selector-ref slot 0x5300+0xA028=0xF328 | __objc_selrefs slot 0xF328 contains 0xEA42 | cstring 0xEA42 = release |

The callsites are V6 BL to objc_msgSend at PC 0x7044 and V7 Thumb BLX to objc_msgSend at PC 0x5300. Immediately before the send, both implementations load r0 from [r0], so the callback sends -release to the object pointer stored in the first word of the pthread-specific value passed to _eagl_ctx_tls_destroy.

This closes the selector identity but does not yet label the TLS value itself as an EAGLContext or another object type. _eagl_ctx_tls_set is called by +[EAGLContext setCurrentContext:] and passes the same r4 value to two pthread_setspecific calls; the exact role of the fixed key 30 versus the private _eagl_pkey still needs to be established from their callers and arguments.

**Confirmed, paired ARMv6/ARMv7:** _eagl_ctx_tls_destroy performs an Objective-C release on the object pointer held in the TLS payload. The earlier label was intentionally left unresolved until this selector-reference calculation; it is now proven. The type and exact ownership path of the TLS payload remain a separate question.


### EAGLContext TLS stores _EAGLContextPrivate* in fixed TSD slot 30 and the destructor key — paired ARMv6/ARMv7 trace (2026-12-29)

The implementation behind the two pthread_setspecific calls is now tied to the actual +[EAGLContext setCurrentContext:] argument flow, and the TLS payload type is identified from the Objective-C ivar/type metadata.

#### The payload is the EAGLContext private ivar, not the public object pointer

Both +[EAGLContext setCurrentContext:] implementations receive the new EAGLContext object in r2 and copy it to r4. When non-null, they load the _private ivar offset through an Objective-C metadata offset cell:
- V6: code at 0x6A04 loads the relative reference; the indirect data cell is 0x11240 in __objc_const and contains 4. The following indexed load reads [r4 + 4].
- V7: code at 0x4EBE loads the relative reference; the data cell is 0xF240 in __objc_const and contains 4. The following indexed load reads [r4 + 4].

That loaded value is the _EAGLContextPrivate* payload. The type encoding string in the paired __objc_const metadata begins:
- V6 cstring 0x805C: ^{_EAGLContextPrivate=@"EAGLContext"@"EAGLSharegroup"I...
- V7 cstring 0x605C: same layout.
The first field of _EAGLContextPrivate is an EAGLContext object pointer; the second is an EAGLSharegroup object pointer. The destructor's earlier LDR r0,[r0] therefore extracts the retained EAGLContext object from the private structure before sending release.

#### Two distinct TLS slots hold the same private pointer for different purposes

The caller flow is:
- V6 +[EAGLContext setCurrentContext:] extent [0x69E4,0x6A68); calls _eagl_ctx_tls_set at PC 0x6A18 with r0=_private (the result of [EAGLContext + 4]).
- V7 +[EAGLContext setCurrentContext:] extent [0x4EA8,0x4F00); calls _eagl_ctx_tls_set at PC 0x4ECA with r0=_private.

_eagl_ctx_tls_set saves that argument in r4 and passes the same value to two TLS registrations:

| Purpose | ARMv6 | ARMv7 |
|---|---|---|
| Set fixed TSD slot 30 | pthread_setspecific PC 0x7064, r0=30, r1=_EAGLContextPrivate* | PC 0x5316, r0=30, r1=_EAGLContextPrivate* |
| Set dynamically allocated key _eagl_pkey | pthread_setspecific PC 0x7080, r0=*(&_eagl_pkey) at 0x114D4, r1=same private pointer | PC 0x5328, r0=*(&_eagl_pkey) at 0xF4D4, r1=same private pointer |

The fixed slot 30 is also read directly by +[EAGLContext currentContext:]:
- V6 method extent [0x6A68,0x6A80); reads the thread pointer, then [threadBase + 0x78], and if non-null returns the first word of the private structure.
- V7 extent [0x4F00,0x4F10); performs the same thread-pointer + 0x78 load and first-field dereference.
0x78 is 30 * sizeof(void*), so the raw thread-specific slot used by currentContext is exactly slot 30. It provides a direct current-context lookup without calling pthread_getspecific.

The dynamic _eagl_pkey is separately created by _eagl_init_once using pthread_key_create and registers _eagl_ctx_tls_destroy as its destructor. Thus the same _EAGLContextPrivate* is mirrored:
1. in fixed thread-specific slot 30 for the currentContext getter;
2. in the private pthread key so thread exit runs the ownership destructor.

#### Setter retains the new EAGLContext and releases the previous one

+[EAGLContext setCurrentContext:] first compares the old private pointer from slot 30 against the new object's _private pointer. If unchanged, it takes the no-change return path. If changed, it invokes _eagl_ctx_tls_set. On success it:
- sends retain to the new public EAGLContext object in r4 (V6 objc_msgSend PC 0x6A34; V7 PC 0x4EDA; selector references resolve to retain);
- if an old private pointer existed, loads its first field (old EAGLContext object) and sends release (V6 objc_msgSend PC 0x6A4C; V7 PC 0x4EE8; selector references resolve to release).

At thread exit, the private key's _eagl_ctx_tls_destroy callback loads the same first field from the stored private structure and sends release. This balances the retain performed when the context became current on that thread.

**Confirmed, paired ARMv6/ARMv7:** the TLS value is _EAGLContextPrivate*, not EAGLContext*. Fixed slot 30 backs +[EAGLContext currentContext:], while the dynamically created _eagl_pkey carries the thread-exit release callback. setCurrentContext compares old/new private pointers, installs both slots, retains the new EAGLContext object and releases the previous one; the TLS destructor releases the context still current when the thread exits.

**Open / next:** trace the real cross-image callers of EAGLContext/EAGLSharegroup construction that can enter this OpenGLES API-time loader path. Keep application/framework callers distinct from OpenGLES' own already-closed in-image loader and lifetime code.


## QuartzCore WindowServer callers reach the CAEAGL factory through Display::eagl_context — paired ARMv6/ARMv7 trace (2026-12-29)

Pinned image: iPhoneOS4.3.sdk/System/Library/Frameworks/QuartzCore.framework/QuartzCore at EachAndOther/Legacy-iOS-SDKs@f188cd4e635c290c8a041ce857981c3d1baebdc9. Exact Git blob SHA-1: a8dc8391038b515d398331256134269caddb13e1. Universal file size: 2,542,352 bytes.

| Slice | CPU subtype | UUID | Slice offset | Slice bytes |
|---|---:|---|---:|---:|
| ARMv6 | 0x6 | b23a609740f532a1aead857043161498 | 0x1000 | 1,399,008 |
| ARMv7 | 0x9 | ef9632c9781f3101916b65e9faae1579 | 0x157000 | 1,137,424 |

QuartzCore directly depends on OpenGLES in both slices and imports the EAGLContext / EAGLSharegroup Objective-C classes. It also defines CAEAGL wrapper APIs: CAEAGLContextCreate, CAEAGLSharegroupCreate, CAEAGLContextSetCurrent, CAEAGLContextGetCurrent, CAEAGLContextAttachImage and CAEAGLContextSwapNotification.

### The cache-miss factory edge

The only direct branch-and-link caller of CAEAGLContextCreate found by scanning the complete QuartzCore text section in each slice is CA::WindowServer::Display::eagl_context(unsigned):

| Slice | Display method | Direct factory call |
|---|---|---|
| ARMv6 | 0x26D34 | ARM BL PC 0x26D54 → CAEAGLContextCreate 0x47280 |
| ARMv7 | 0x1ADFC | Thumb BL PC 0x1AE0A → CAEAGLContextCreate 0x31EF8 |

The method reads its cached context field at this+0x60. On the null/cache-miss path it calls CAEAGLContextCreate, stores the returned context at this+0x60, and stores the supplied display identifier at this+0x64. Thus the factory is called only when this Display object has no cached EAGL context.

### Direct callers of Display::eagl_context

A full direct BL scan of QuartzCore __text found these callers in each slice:

ARMv6:
- CA::WindowServer::MBXServer::gles_context(CA::Render::Update*) at 0xB43CC; ARM BL PC 0xB4534.
- CA::WindowServer::MBXServer::flush_command_stream() at 0xB4780; ARM BL PC 0xB47C0.
- CA::WindowServer::MBXServer::add_swap_token(unsigned,unsigned) at 0xB4858; ARM BL PC 0xB48A4.
- CA::WindowServer::M2Display::M2Display(__CFString const*,unsigned,bool) at 0xB5044; ARM BL PCs 0xB5088 and 0xB50AC.

ARMv7:
- CA::WindowServer::EAGLServer::renderer() at 0x7BB24; Thumb BL PC 0x7BB44.
- CA::WindowServer::EAGLServer::flush_command_stream() at 0x7BD0C; Thumb BL PC 0x7BD18.
- CA::WindowServer::EAGLServer::add_iosurface_accelerator_token(unsigned) at 0x7BD4C; Thumb BL PC 0x7BD5A.
- CA::WindowServer::EAGLServer::add_swap_token(unsigned,unsigned) at 0x7BD7C; Thumb BL PC 0x7BD90.
- CA::WindowServer::M2Display::M2Display(__CFString const*,unsigned,bool) at 0x80370; Thumb BL PCs 0x80396 and 0x803AC.

This proves both a WindowServer display-construction path and later EAGL / MBX rendering paths call Display::eagl_context. The M2Display constructor is particularly relevant because it can request the CAEAGL factory while a display object is being constructed. The constructor's own higher-level caller and the timing/source of Display creation have not yet been established here.

### Other CAEAGL wrapper callsites

The same full-text scans found the following direct uses, showing the later rendering lifecycle after a context exists:

ARMv6:
- CA::OGL::GLESContext::bind_image_impl(...) at 0x222D4 → CAEAGLContextAttachImage, PC 0x22660.
- CA::OGL::GLESContext::make_buffer_current(...) at 0x26828 → CAEAGLContextSetCurrent, PC 0x26864; CAEAGLContextAttachImage, PC 0x2691C; CAEAGLContextSetCurrent again, PC 0x26A68.
- CA::OGL::GLESContext::release_display_surface(...) at 0xA847C → CAEAGLContextGetCurrent, PC 0xA84AC; CAEAGLContextSetCurrent, PCs 0xA84C0 and 0xA84E4.
- CA::WindowServer::MBXServer::flush_command_stream() at 0xB4780 → CAEAGLContextGetCurrent, PC 0xB47CC; CAEAGLContextSetCurrent, PCs 0xB47E0 and 0xB47EC.
- CA::WindowServer::MBXServer::add_swap_token(...) at 0xB4858 → CAEAGLContextSwapNotification, PC 0xB48D0.

ARMv7:
- CA::OGL::GLESContext::bind_image_impl(...) at 0x17CB8 → CAEAGLContextAttachImage, PC 0x17F50.
- CA::OGL::GLESContext::make_buffer_current(...) at 0x1AA34 → CAEAGLContextSetCurrent, PC 0x1AA5A; CAEAGLContextAttachImage, PC 0x1AAE0; CAEAGLContextSetCurrent again, PC 0x1ABE8.
- CA::OGL::GLESContext::release_display_surface(...) at 0x7A57C → CAEAGLContextGetCurrent, PC 0x7A59A; CAEAGLContextSetCurrent, PCs 0x7A5A6 and 0x7A5BA.
- CA::WindowServer::EAGLServer::flush_command_stream() at 0x7BD0C → CAEAGLContextGetCurrent, PC 0x7BD20; CAEAGLContextSetCurrent, PCs 0x7BD2C and 0x7BD36.
- CA::WindowServer::EAGLServer::add_swap_token(...) at 0x7BD7C → CAEAGLContextSwapNotification, PC 0x7BDA8.

### Initializer qualification

This audit is a caller/callsite result, not a global startup-order claim. The QuartzCore load-command/section scan found no LC_ROUTINES, __mod_init_func, __mod_term_func, __objc_nlclslist or __objc_nlcatlist in either slice; it does have ordinary __objc_classlist and __objc_catlist metadata. The direct caller graph above includes M2Display construction and normal WindowServer rendering methods. The call graph alone does not establish when the higher-level code creates those display objects or whether a particular caller is entered from some other image's initializer.

Confirmed, paired ARMv6/ARMv7: QuartzCore has one direct in-image caller of CAEAGLContextCreate, Display::eagl_context; that method calls the factory only on a null context cache. Concrete callers of Display::eagl_context include M2Display constructors and WindowServer renderer/flush/swap methods listed above. The OpenGLES loader remains downstream of this QuartzCore factory path, through the already confirmed EAGLContext / EAGLSharegroup initializers.

Open: trace the constructors/callers which create M2Display and the WindowServer renderer objects; separately resolve CAEAGLContextCreate's Objective-C receiver, selector and arguments from its actual classref/selref/GOT locations. Do not label the QuartzCore path universally API-time until constructor reachability is proven.


### ensure_displays is reached from CADisplay class APIs — exact paired caller boundary (2026-12-29)

The only direct branch-and-link callers of the local function ensure_displays in the complete QuartzCore __text scan are three Objective-C class methods, in both ARM slices:

| Public class method | ARMv6 call PC | ARMv7 call PC |
|---|---:|---:|
| +[CADisplay displays] | ARM BL 0x2F620 | Thumb BL 0x211B8 |
| +[CADisplay TVOutDisplay] | ARM BL 0xD5630 | Thumb BL 0x974F4 |
| +[CADisplay mainDisplay] | ARM BL 0xD564C | Thumb BL 0x97508 |

The corresponding symbol starts are:
- ARMv6: ensure_displays 0x2F634; +[CADisplay displays] 0x2F618; +[CADisplay TVOutDisplay] 0xD5628; +[CADisplay mainDisplay] 0xD5644.
- ARMv7: ensure_displays 0x211C8; +[CADisplay displays] 0x211B4; +[CADisplay TVOutDisplay] 0x974F0; +[CADisplay mainDisplay] 0x97504.

This establishes that the display-enumeration helper is entered from CADisplay class API methods, not by a direct branch from a QuartzCore image initializer. QuartzCore has no LC_ROUTINES or __mod_init_func and no Objective-C non-lazy +load lists in these slices. This direct-call census does not exclude an external image calling one of these public class methods from its own initializer, nor indirect function-pointer entry into ensure_displays; those remain separate questions.

**Confirmed, paired ARMv6/ARMv7:** all direct in-image BL callers of ensure_displays are +[CADisplay displays], +[CADisplay TVOutDisplay] and +[CADisplay mainDisplay]. This gives a concrete API boundary for display discovery. Next trace the helper's display enumeration/open sequence and its indirect calls to the selected display subclass.


## UIKit does not import EAGLContext; QuartzCore owns the direct EAGL bridge — paired ARMv6/ARMv7 SDK comparison (2026-12-29)

Exact binaries at pinned Legacy-iOS-SDKs revision f188cd4e635c290c8a041ce857981c3d1baebdc9:

- UIKit blob SHA-1 9b10242c905fc667de23345b5ba834d3dc6a8cbd, 13,249,248 bytes; V6/V7 UUIDs bb84547dcc87306e9e1498d86089c366 / c271b78464d93cb7bf28c6e49df293ba.
- QuartzCore blob SHA-1 a8dc8391038b515d398331256134269caddb13e1, 2,542,352 bytes; V6/V7 UUIDs b23a609740f532a1aead857043161498 / ef9632c9781f3101916b65e9faae1579.

Paired undefined-symbol census:
- UIKit's only EAGL-family direct class import is _OBJC_CLASS_$_CAEAGLLayer. It has no direct undefined imports for _OBJC_CLASS_$_EAGLContext or _OBJC_CLASS_$_EAGLSharegroup in either slice, and no direct OpenGLES dependency.
- QuartzCore directly imports _OBJC_CLASS_$_EAGLContext, _OBJC_CLASS_$_EAGLSharegroup, _kEAGLContextPropertyAccelerated and _kEAGLContextPropertySharegroup in both slices. It directly depends on OpenGLES and defines the CAEAGL bridge functions _CAEAGLContextCreate and _CAEAGLSharegroupCreate.

**Confirmed, paired ARMv6/ARMv7:** the direct EAGLContext/EAGLSharegroup Objective-C bridge is in QuartzCore, not UIKit. UIKit has a CAEAGLLayer API surface, but the inspected UIKit binary does not directly import the EAGLContext or EAGLSharegroup classes. This is an image-level import conclusion; it does not exclude reflection, dynamic lookup or calls through another framework.

**Open / next:** resolve _CAEAGLContextCreate's exact Objective-C class receiver, selector refs and arguments from its ARMv6/ARMv7 PC-relative class/selector references and dyld binding data. Then continue the upstream M2Display / WindowServer constructor caller graph; do not infer global startup ordering from imports alone.


### CAEAGLContextCreate builds the EAGLContext via initWithAPI:properties — paired ARMv6/ARMv7 classref/selector and caller trace (2026-12-29)

The dyld bind stream identifies the exact Objective-C class-reference cells used by the QuartzCore factory:
| Imported class | ARMv6 bind/classref cell | ARMv7 bind/classref cell |
|---|---:|---:|
| NSMutableDictionary | 0xF5BD8 | 0xB6BB8 |
| EAGLSharegroup | 0xF5BD4 | 0xB6BB4 |
| EAGLContext | 0xF5BDC | 0xB6BBC |

The selector references in the same QuartzCore image resolve as follows:
| Selector | ARMv6 __objc_selrefs slot | ARMv7 __objc_selrefs slot |
|---|---:|---:|
| alloc | 0xF5508 | 0xB64E8 |
| init | 0xF5504 | 0xB64E4 |
| setObject:forKey: | 0xF5500 | 0xB64E0 |
| initWithAPI:properties: | 0xF54FC | 0xB64DC |
| release | 0xF54F8 | 0xB64D8 |

Inside _CAEAGLContextCreate (V6 extent [0x47280,0x47374); V7 [0x31EF8,0x31FB0)), the actual Objective-C message sequence is:

| Step | Operation | ARMv6 call PC | ARMv7 call PC |
|---:|---|---:|---:|
| 1 | +[NSMutableDictionary alloc] | 0x472A8 | 0x31F12 |
| 2 | -[NSMutableDictionary init] | 0x472B4 | 0x31F1C |
| 3 | -[NSMutableDictionary setObject:forKey:] (first property) | 0x472E0 | 0x31F3A |
| 4 | -[NSMutableDictionary setObject:forKey:] (optional second property) | 0x47304 | 0x31F52 |
| 5 | +[EAGLContext alloc] | 0x47314 | 0x31F5E |
| 6 | -[EAGLContext initWithAPI:properties:] | 0x47328 | 0x31F6C |
| 7 | -[NSMutableDictionary release] | 0x4733C | 0x31F7A |

The second dictionary insertion is conditional on the factory's original second argument:
- V6 saves input r1 to r8 at 0x4728C, compares r8 with zero at 0x472E4 and skips the second setObject:forKey: call when it is null (branch at 0x472E8).
- V7 saves input r1 to r8 at 0x31F00, compares r8 with zero at 0x31F3E and branches around the second insertion when null (0x31F42).

On the final initWithAPI:properties: call, the first factory argument is passed as init argument r2, and the constructed dictionary is passed as r3:
- V6: r2=r10 (saved original r0) and r3=r5 (dictionary) at call PC 0x47328.
- V7: r2=r10 (saved original r0) and r3=r5 at call PC 0x31F6C.

The one direct in-image caller of _CAEAGLContextCreate is Display::eagl_context(unsigned), already recorded above. Its cache-miss call arguments are explicitly:
- V6 at BL PC 0x26D54: r0 is the method's saved unsigned argument; r1 is zero because the method loaded its null cached context from this+0x60.
- V7 at Thumb BL PC 0x1AE0A: r0 is the saved unsigned argument; r1 is likewise zero from the null cached-context field.
After the factory returns, the caller stores the new context at this+0x60 and the unsigned argument at this+0x64 (V6 stores at PCs 0x26D58 / 0x26D60; V7 at 0x1AE0E / 0x1AE12).

**Confirmed, paired ARMv6/ARMv7:** QuartzCore's cache-miss Display factory path calls _CAEAGLContextCreate(unsigned, NULL). That factory creates a mutable properties dictionary, conditionally inserts a second property only when the optional second argument is non-null, allocates EAGLContext, invokes initWithAPI:properties: with the original unsigned argument and dictionary, releases the temporary dictionary and returns the initialized context. The caller's unsigned argument is forwarded unchanged; this trace does not independently assign a public EAGL API enum name to it.

**Open / next:** verify what EAGLContext's initWithAPI:properties: does when this dictionary lacks a sharegroup property, and whether that path creates EAGLSharegroup and reaches its initWithAPI: method (the only direct _eagl_init caller). Then return to the higher-level constructors/callers of M2Display and WindowServer renderer objects.


### CAEAGLContextCreate Objective-C message sequence and classref slots — ARMv6 first confirmed pass (2026-12-29)

Exact function extent in the ARMv6 slice: _CAEAGLContextCreate [0x47280, 0x47374). The instruction stream uses Objective-C class-reference slots and selector references, rather than a C++ factory call.

| Operation | Call PC | Selector reference | Receiver / argument evidence |
|---|---:|---:|---|
| First class alloc | 0x472A4 | __objc_selrefs slot 0xF5508 = alloc | class-reference slot 0xF5BD8 |
| Initialize allocated properties object | 0x472B4 | __objc_selrefs slot 0xF5504 = init | result of preceding alloc |
| Insert first property | 0x472E0 | __objc_selrefs slot 0xF5500 = setObject:forKey: | properties object; two values loaded through constant-pointer slots 0xEF24C and 0xEF250 |
| Insert optional property | 0x47304 | same __objc_selrefs slot 0xF5500 | conditional on the incoming r8 value being non-null |
| Second class alloc | 0x47314 | __objc_selrefs slot 0xF5508 = alloc | class-reference slot 0xF5BDC |
| Initialize backend object | 0x47328 | __objc_selrefs slot 0xF54FC = initWithAPI:properties: | r2 receives the API value preserved in r10; r3 receives the populated properties object in r5 |
| Release temporary properties object | 0x4733C | __objc_selrefs slot 0xF54F8 = release | receiver is the properties object retained in r5 |

The first class reference is read from the __objc_classrefs slot at 0xF5BD8; the second is read from the adjacent slot at 0xF5BDC. Their final class-symbol identities must be taken from the dyld bind/rebase data, not inferred solely from the selectors. The confirmed call sequence is: allocate/init a properties container, populate one required key/value pair and an optional second pair, allocate the object at the second classref, call initWithAPI:properties: with the original API argument and populated properties object, then release the temporary properties container.

**Confirmed, ARMv6:** the exact selector sequence, classref slot addresses, call PCs, two constant-pointer slots and init arguments above are read from the instruction stream and __objc_selrefs. **Inferred only:** the first classref is a mutable properties-container class because it receives alloc/init and setObject:forKey:; the second is the backend class because it receives initWithAPI:properties:. These names remain provisional until the classref slots are matched to exact dyld bind symbols.

**Open / next:** finish the ARMv7 parallel selector/callsite map and resolve both ARMv6/ARMv7 __objc_classrefs slots 0xF5BD8 / 0xF5BDC and their V7 counterparts against the exact dyld bind data. Also resolve the two __const indirections at 0xEF24C / 0xEF250 to their CFString/key/value identities before naming the property fields.


### Display cache-miss path creates a default EAGLSharegroup and reaches the OpenGLES GLEngine loader — paired ARMv6/ARMv7 trace (2026-12-29)

This closes the missing in-image link between the QuartzCore factory and the already established sole caller of OpenGLES _eagl_init.

#### QuartzCore properties dictionary semantics

The QuartzCore dyld bind stream identifies these exact key/value locations:

| Binding | ARMv6 | ARMv7 |
|---|---:|---:|
| kCFBooleanTrue | 0xEF24C | 0xB0250 |
| kEAGLContextPropertyAccelerated | 0xEF250 | 0xB0254 |
| kEAGLContextPropertySharegroup | 0xEF254 | 0xB0258 |

Inside _CAEAGLContextCreate:
- The unconditional first NSMutableDictionary setObject:forKey: call (V6 PC 0x472E0; V7 PC 0x31F3A) inserts kCFBooleanTrue under kEAGLContextPropertyAccelerated.
- The second setObject:forKey: call (V6 PC 0x47304; V7 PC 0x31F52) is guarded by the original second factory argument: V6 saves r1 in r8 and tests it at 0x472E4/branches at 0x472E8; V7 saves r1 in r8 and tests it at 0x31F3E/branches at 0x31F42. When present, this second argument is inserted under kEAGLContextPropertySharegroup.
- The only current caller, Display::eagl_context(unsigned), passes r1=0 on the cache-miss factory call (V6 PC 0x26D54; V7 PC 0x1AE0A). Therefore this factory call creates a dictionary with the accelerated property but no sharegroup property.

#### OpenGLES EAGLContext initializer reads the sharegroup property

The OpenGLES image contains an actual CFString object for the Objective-C dictionary key:
- ARMv6 CFString object 0x113B0 points to cstring 0x7E64, "EAGLContextPropertySharegroup".
- ARMv7 CFString object 0xF3B0 points to cstring 0x5E64, the same string.

In -[EAGLContext initWithAPI:properties:], the objectForKey: lookup is:
- V6: selector reference __objc_selrefs slot 0x11324 ("objectForKey:"), CFString key object 0x113B0, objc_msgSend PC 0x5C58.
- V7: selector reference slot 0xF324 ("objectForKey:"), CFString key object 0xF3B0, Thumb objc_msgSend PC 0x456E.

The result is tested for null:
- V6: result saved in r5; cmp r5,#0 at PC 0x5C5C; BNE at 0x5C60 skips the default-creation block and enters the non-null supplied-sharegroup path at 0x5C8C.
- V7: result saved in r5; CBNZ at PC 0x4574 branches to the non-null path at 0x4594. A null result falls through to default-sharegroup creation.

#### Null sharegroup path constructs EAGLSharegroup with the same API value

The default path uses the local EAGLSharegroup class reference and these exact selector references:

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| EAGLSharegroup classref slot | 0x11350 | 0xF350 |
| EAGLSharegroup class object | 0x1139C | 0xF39C |
| alloc selector slot | 0x11338 | 0xF338 |
| initWithAPI: selector slot | 0x11320 | 0xF320 |
| +[EAGLSharegroup alloc] objc_msgSend | PC 0x5C74 | Thumb PC 0x4582 |
| -[EAGLSharegroup initWithAPI:] objc_msgSend | PC 0x5C84 | Thumb PC 0x458E |

The original API argument is preserved by -[EAGLContext initWithAPI:properties:] and passed as r2 to -[EAGLSharegroup initWithAPI:] (V6 r2=r6 immediately before 0x5C84; V7 r2=r6 immediately before 0x458E). The newly initialized sharegroup is therefore created for the same API requested by the QuartzCore Display factory caller.

This reaches the previously confirmed sole direct caller of the internal OpenGLES engine initializer:
- V6: -[EAGLSharegroup initWithAPI:] ARM BL PC 0x6BFC → _eagl_init@0x7200.
- V7: -[EAGLSharegroup initWithAPI:] Thumb BL PC 0x5016 → _eagl_init@0x5428.

_eagl_init then performs the already documented pthread_once EAGL mutex/TLS setup, constructs the bundle-relative /GLEngine.bundle/GLEngine path, calls dlopen with RTLD_LAZY|RTLD_LOCAL, resolves/calls gliInitializeLibrary and builds the GLI function table.

**Confirmed, paired ARMv6/ARMv7 end-to-end in-image path:** QuartzCore Display::eagl_context(unsigned) on an empty context cache calls _CAEAGLContextCreate(api, NULL). The factory inserts kCFBooleanTrue under kEAGLContextPropertyAccelerated and, because its second argument is null, does not insert kEAGLContextPropertySharegroup. OpenGLES -[EAGLContext initWithAPI:properties:] looks up the absent sharegroup key, allocates a default EAGLSharegroup, and calls its initWithAPI: with the same API value. That method calls _eagl_init, reaching the lazy GLEngine loader. The cross-image framework call path is therefore proven through the display cache-miss method; this is not evidence that the path is run by a Mach-O initializer.

**Open / next:** trace the higher-level construction/dispatch callers of M2Display and WindowServer renderer objects to determine when Display::eagl_context is actually entered. Keep that timing question separate from the now-confirmed QuartzCore → OpenGLES in-image call chain.


### CAWindowServer::_detectDisplays walks the architecture-specific display open_funcs table — paired ARMv6/ARMv7 trace (2026-12-29)

The static local table used by -[CAWindowServer _detectDisplays] is not just a symbol inventory: the function invokes its entries indirectly and advances over the pointer array until it reaches a null entry.

| Slice | _detectDisplays range | open_funcs array | First open callback call |
|---|---|---|---|
| ARMv6 | [0xD64E4,0xD6638) | 0xFA05C in __const | ARM BLX r3 PC 0xD6544 |
| ARMv7 | [0x97F3C,0x9802C) | 0xBB368 in __const | Thumb BLX r3 PC 0x97F7A |

Exact 32-bit entries in order:

| Index | ARMv6 target | ARMv7 target |
|---:|---|---|
| 0 | 0xAF8D8 — H1CLCDDisplay::open | 0x804E5 — M2CLCDDisplay::open (Thumb entry 0x804E4) |
| 1 | 0xAF858 — H1TVOutDisplay::open | 0x8048D — M2TVOutDisplay::open (Thumb entry 0x8048C) |
| 2 | 0xB525C — M2CLCDDisplay::open | 0x7C551 — H3CLCDDisplay::open (Thumb entry 0x7C550) |
| 3 | 0xB51DC — M2TVOutDisplay::open | 0x7C4ED — H3RGBOutDisplay::open (Thumb entry 0x7C4EC) |
| 4 | null | 0x7CC3D — H4CLCDDisplay::open (Thumb entry 0x7CC3C) |
| 5 | null | 0x7CBD5 — H4RGBOutDisplay::open (Thumb entry 0x7CBD4) |
| 6 | null | null sentinel at 0xBB380 |

V6 table starts at 0xFA05C; its null sentinel is slot 4 at 0xFA06C. V7 starts at 0xBB368; its null sentinel is slot 6 at 0xBB380. The V7 stored function pointers carry the Thumb bit (low bit set); the symbol body addresses are one less than the stored pointers.

The method's iteration is visible in the paired instruction flow:
- V6 invokes the current callback through BLX r3 at PC 0xD6544. It tests the returned pointer; a null result skips the per-display setup path. The table pointer is advanced by 4 at 0xD6600, the next entry is loaded at 0xD6604, compared with zero at 0xD6608 and the loop branches back to the indirect call at 0xD660C while the entry is non-null.
- V7 invokes the current callback through BLX r3 at PC 0x97F7A. It tests the returned pointer; a null result skips per-display setup. The table pointer advances by 4 at PC 0x97FF6; the next entry is loaded/tested at 0x97FFA–0x98002, and the loop branches back to the callback site at 0x98004 while the entry is non-null.
- The method also calls Server::attach_contexts (V6 ARM BL PC 0xD659C; V7 Thumb BL PC 0x97FBA) on the display/server setup path.

**Confirmed, paired ARMv6/ARMv7:** _detectDisplays iterates a compile-time, architecture-specific open callback list. In the V6 slice it tests H1 and M2 display implementations; in the V7 slice it tests M2, H3 and H4 implementations. The callbacks are invoked indirectly in table order, with a null table entry terminating enumeration and a null callback result skipping that entry's setup. This identifies the dispatch mechanism and candidate display implementations; it does not prove which callback succeeds on a particular device or that all display hardware is present.

**Open / next:** identify the Objective-C/C++ path that invokes -[CAWindowServer _detectDisplays] and when its CAWindowServer instance is initialized. The whole table and iteration are inside this method, but a full-text direct BL scan found no direct call instruction to this Objective-C method; resolve its selector/reference and caller rather than assuming it runs during image load.


### CAWindowServer server singleton invokes shared_server_init and _detectDisplays via dispatch_once_f — paired ARMv6/ARMv7 trace (2026-12-29)

The immediate caller of -[CAWindowServer _detectDisplays] is now identified. It is not a direct C++ constructor call and not an image initializer: it is part of the lazy CAWindowServer singleton setup.

#### Singleton gate and once callback

| Operation | ARMv6 | ARMv7 |
|---|---|---|
| +[CAWindowServer server] body | [0xD6724,0xD6778) | [0x980D0,0x9810C) |
| dispatch_once_f call | ARM BL PC 0xD6758 | Thumb BLX PC 0x980EC |
| once-control storage | __ZZ24+[CAWindowServer server]E4once at 0xFAB70 | same static symbol at 0xBBE4C |
| callback | __ZL18shared_server_initv at 0xD6778 | Thumb entry 0x9810D (__ZL18shared_server_initv body 0x9810C) |

Before invoking dispatch_once_f, +[CAWindowServer server] checks the shared-server global; when it is already populated it skips the once callback and returns the existing singleton. The callback therefore runs only on the uninitialized singleton path.

#### shared_server_init body

The static callback begins at V6 0xD6778 / V7 0x9810C. It first registers and starts the Render::Server service:
- V6 calls Render::Server::register_name at PC 0xD6788 and Render::Server::start at PC 0xD678C.
- V7 calls the matching methods at Thumb PCs 0x98116 and 0x9811A.

It then constructs and publishes the CAWindowServer singleton through Objective-C messages:
| Step | Selector | ARMv6 objc_msgSend PC | ARMv7 Thumb PC |
|---:|---|---:|---:|
| 1 | +[CAWindowServer alloc] | 0xD67A4 | 0x9812C |
| 2 | -[CAWindowServer _init] | 0xD67B4 | 0x98138 |
| 3 | store resulting object in shared-server storage | V6 store at 0xD67C0 | V7 store at 0x98142 |
| 4 | -[CAWindowServer _detectDisplays] | 0xD67C4 | 0x98144 |

The selector references confirm the final two messages:
- V6 _init slot 0xF5BB8; _detectDisplays slot 0xF5BB4.
- V7 _init slot 0xB6B98; _detectDisplays slot 0xB6B94.

Thus the open_funcs enumeration recorded above is entered from the singleton's once callback after the CAWindowServer object has been allocated, privately initialized and stored as the shared instance.

**Confirmed, paired ARMv6/ARMv7:** the in-image call chain is +[CAWindowServer server] → dispatch_once_f(&once, ..., shared_server_init) → [CAWindowServer alloc] → [_init] → store singleton → [_detectDisplays]. The display open_funcs table runs as part of this lazy singleton initialization. This is an explicit dispatch_once_f API path, not a Mach-O image initializer. It does not yet identify which external caller first invokes +[CAWindowServer server], so process-start timing remains Open.

**Open / next:** find the in-image/external caller path that first requests +[CAWindowServer server], then connect the M2 open callback to the M2Display constructor and its Display::eagl_context call. Do not equate singleton laziness with "not during process startup": another image may call the API from its own initialization.


### M2Display open callback dispatch reaches an architecture-specific virtual server factory — paired ARMv6/ARMv7 trace (2026-12-29)

The virtual call made by -[CAWindowServer _detectDisplays] after a display-open callback succeeds is the M2Display::new_server override when the callback returned an M2Display instance.

- V6: _detectDisplays loads vptr from the returned object and the function pointer at vptr+0x98, then BLX r3 at PC 0xD6574.
- V7: it performs the equivalent load at [vptr+0x98], then Thumb BLX r3 at PC 0x97F9C.
- M2Display's vtable symbol is V6 __ZTVN2CA12WindowServer9M2DisplayE at 0xF9658 and V7 at 0xBA968. The vtable's two leading ABI header words precede the address point; raw slot 40 (symbol+0xA0) is therefore virtual offset +0x98 from the object's vptr.
- That slot points to M2Display::new_server: V6 value 0xB5160; V7 stored Thumb pointer 0x80431, body 0x80430.

The paired M2Display::new_server bodies select different concrete WindowServer renderer classes:
- ARMv6 new_server [0xB5160,0xB51DC) allocates and invokes MBXServer::MBXServer(IOMFBDisplay*, CFString const*) at BL PC 0xB51AC, target body 0xB4774; it then invokes the WindowServer::Server base constructor at BL PC 0xB51C8, target entry 0xB59B4.
- ARMv7 new_server [0x80430,0x8048C) allocates and invokes EAGLServer::EAGLServer(IOMFBDisplay*, CFString const*, unsigned) at Thumb BL PC 0x80464, target constructor entry 0x7BC90; it then invokes WindowServer::Server base constructor at Thumb BL PC 0x80478, target entry 0x80988.

This establishes a real architecture-specific renderer-server split in the pinned QuartzCore binaries: after an M2 display-open succeeds, V6 constructs MBXServer while V7 constructs EAGLServer. The vtable and indirect call are the reason the new_server method is reached; it is not called directly by the callback loop.

**Confirmed, paired ARMv6/ARMv7:** _detectDisplays invokes M2Display::new_server through virtual slot +0x98 after a non-null M2 display-open callback result. That override constructs MBXServer in V6 and EAGLServer in V7. This does not yet establish when the EAGLServer path actually succeeds at runtime or whether a particular device selects the M2 callbacks.

**Open / next:** trace M2Display::M2Display's two calls to Display::eagl_context and the EAGLServer constructor's use of the context; determine the exact API arguments and connect the V7 M2 display constructor to the earlier QuartzCore → OpenGLES default EAGLSharegroup → _eagl_init path. Keep V6 MBXServer's separate renderer path distinct.


### M2Display constructor passes the EAGL API enum values 2 and 1 — paired ARMv6/ARMv7 trace (2026-12-29)

The exact enum values are confirmed by the pinned SDK header, not inferred from usage:
- Source iPhoneOS4.3.sdk/System/Library/Frameworks/OpenGLES.framework/Headers/EAGL.h, Git blob SHA-1 e4537a2f40fcabc0b2524c2bed42c5e165d5fde9.
- Its EAGLRenderingAPI enum explicitly defines kEAGLRenderingAPIOpenGLES1 = 1 and kEAGLRenderingAPIOpenGLES2 = 2.

The M2Display constructor makes two direct calls to the shared QuartzCore Display::eagl_context(unsigned) method:

| Slice | First call | First arg | Second call | Second arg |
|---|---|---:|---|---:|
| ARMv6 | ARM BL PC 0xB5088 | r1=2 (OpenGLES2) | ARM BL PC 0xB50AC | r1=1 (OpenGLES1) |
| ARMv7 | Thumb BL PC 0x80396 | r1=2 (OpenGLES2) | Thumb BL PC 0x803AC | r1=1 (OpenGLES1) |

The two calls do not have an unconditional "try ES2, then fallback ES1" relationship. The constructor first clears its status/state field at this+0x1BC, calls eagl_context(2), and writes value 2 to that field only when the return value is null:
- V6 compares r0 with zero at PC 0xB508C and conditionally writes 2 at PC 0xB5094.
- V7 compares r0 with zero at PC 0x8039A and conditionally writes 2 at PC 0x8039E.

It reloads and tests this+0x1BC; only if that field remains zero does it make the second call eagl_context(1):
- V6 field test at PC 0xB509C and branch at 0xB50A0; second API1 call at 0xB50AC.
- V7 field test at PC 0x803A6 and branch at 0x803A6; second API1 call at 0x803AC.

If the second call returns null, it conditionally writes 1 to the same field:
- V6 compare/move/store PCs 0xB50B0 / 0xB50B4 / 0xB50B8.
- V7 compare/move/store PCs 0x803B0 / 0x803B2 / 0x803B4.

**Confirmed, paired ARMv6/ARMv7:** the M2Display constructor requests EAGL API 2 (OpenGLES2) first. It requests API 1 (OpenGLES1) only when the first call did not set the state field to 2; the exact return/field condition is documented above. If the second call is reached and returns null, it records 1. This is a concrete native API-version selection path from the display constructor into the already traced QuartzCore Display::eagl_context and OpenGLES EAGL object path.

**Open / next:** resolve the state field at this+0x1BC and the Display::eagl_context cache/return semantics before describing the branch as fallback or as two independent context requests. Then trace the V7 EAGLServer constructor's use of the M2Display/context object and connect it to the EAGL renderer path.


### Display::eagl_context caches one API and rejects a different API request — corrected M2Display constructor interpretation (2026-12-29)

The exact bodies of QuartzCore Display::eagl_context(unsigned) establish that the per-Display cache stores a single EAGLContext and its API id:

| Slice | Function extent | Cached context field | Cached API field |
|---|---|---:|---:|
| ARMv6 | [0x26D34,0x26D80) | this+0x60 | this+0x64 |
| ARMv7 | [0x1ADFC,0x1AE24) | this+0x60 | this+0x64 |

The cache behavior is:
1. Load this+0x60. If null, call _CAEAGLContextCreate(requestedAPI, null), save requestedAPI at this+0x64 and returned context at this+0x60, then return that context.
2. If this+0x60 is already non-null, load this+0x64 and compare it with the requested API.
3. If the cached API differs, return null without creating or replacing a context.
4. If the cached API matches, return the existing context pointer.

Paired instruction evidence:
- V6 loads context at PC 0x26D40, tests it at 0x26D48, and on cache miss calls _CAEAGLContextCreate at 0x26D54; it stores API at 0x26D58 and context at 0x26D60. On cache hit it loads cached API at 0x26D68, compares against the requested value at 0x26D6C, returns null on mismatch through the conditional move at 0x26D70, otherwise returns the cached context.
- V7 loads context at PC 0x1AE02, tests at 0x1AE06, and on cache miss calls _CAEAGLContextCreate at 0x1AE0A; stores API at 0x1AE0E and context at 0x1AE12. On cache hit it loads cached API at 0x1AE16, compares at 0x1AE18, and returns null on mismatch at 0x1AE1C; otherwise returns the cached context.

This corrects the interpretation of the prior M2Display constructor trace. The constructor:
- first requests API 2 (OpenGLES2): V6 PC 0xB5088 / V7 PC 0x80396;
- if that call returns non-null, its state field at this+0x1BC remains zero, so it proceeds to request API 1 (OpenGLES1): V6 PC 0xB50AC / V7 PC 0x803AC;
- because the per-Display cache is already populated with API 2, the second API 1 call returns null on the cached-API mismatch and does not create an ES1 context;
- the constructor then writes 1 into this+0x1BC (V6 PC 0xB50B8 / V7 PC 0x803B4).
If the initial API 2 request returns null, it writes 2 into this+0x1BC (V6 PC 0xB5094 / V7 PC 0x8039E), and the later API 1 request is skipped.

**Confirmed, paired ARMv6/ARMv7:** one Display instance can cache only one EAGLContext at a time; it does not create a second context when asked for a different API after cache initialization. On the observed M2Display constructor path, API 1 is not an ES1 fallback after successful API 2 creation: it is rejected because the cache is already holding API 2. The exact semantic label of this+0x1BC remains Open; the code only proves the numeric writes and branch condition.

**Open / next:** identify all reads/writes of M2Display this+0x1BC to determine its actual meaning; then inspect EAGLServer constructor fields and the server's context usage. Do not label this field as selected API or fallback status until its consumers are traced.


### V7 EAGLServer renderer reacquires the M2Display EAGL context and wraps it in GLESContext — paired caller/constructor trace (2026-12-29)

The V7-only EAGLServer object receives the API value selected by M2Display::new_server and uses the same Display::eagl_context cache to obtain the rendering context.

#### Constructor argument propagation

M2Display::new_server reads this+0x1BC and, when it equals 2, creates EAGLServer:
- V7 load field PC 0x8044E, compare with 2 at 0x80452; non-equal branches to the generic Server allocation.
- On the equal path, it sets r3 from the field (value 2) and calls EAGLServer C1 at Thumb PC 0x80464 (entry 0x7BC90).

The EAGLServer base constructor body is V7 [0x7BC1C,0x7BC90):
- it first calls IOMFBServer C2 at Thumb PC 0x7BC24;
- saves its third constructor argument r3 into this+0xE0 at PC 0x7BC2A;
- it also installs the EAGLServer vtable and initializes other fields / environment-dependent options. The option/environment fields are not treated as the EAGL API selector; the stored r3 value is the one later read by renderer().

Therefore on the observed M2Display field==2 path, EAGLServer receives API value 2 and stores it at this+0xE0.

#### EAGLServer::renderer obtains Display::eagl_context and creates GLESContext

V7 EAGLServer::renderer body is [0x7BB24,0x7BBAC):
1. It first checks its cached renderer pointer at this+0xDC; if already non-null it returns the cached value.
2. On cache miss, it obtains the display pointer from the inherited EAGLServer/IOMFBServer object, loads the saved API value from this+0xE0, and calls Display::eagl_context(display, api) at Thumb BL PC 0x7BB44. The second argument is explicitly loaded from [this,#0xE0] immediately before the call.
3. It tests the returned EAGLContext pointer and takes the no-context return path if null.
4. For a non-null context, it calls GLESContext::supports_api_version(unsigned) at Thumb PC 0x7BB62, allocates a GLESContext and calls its constructor at Thumb PC 0x7BB76.
5. The constructed GLESContext is stored in this+0xDC at PC 0x7BB7A. The method then obtains context feature information and calls Render::Context::set_feature_flags at PC 0x7BB96.

The EAGLServer render_update method [0x7BBAC,0x7BBDC) calls renderer() at PC 0x7BBB6, then calls Render::render_display at 0x7BBC0 and the base Server::render_update at 0x7BBD6. Thus renderer() is the concrete context-acquisition step used by the V7 EAGLServer update path, not an unused helper.

**Confirmed, paired architecture context:** this EAGLServer implementation exists in the V7 slice (no corresponding EAGLServer symbols in V6). On the M2Display field==2 branch, M2Display::new_server passes value 2 to its constructor; EAGLServer stores that value at this+0xE0; renderer() passes it back as the API argument to Display::eagl_context and wraps the returned EAGLContext in a GLESContext. If the context cache is still empty, this re-enters the already proven QuartzCore → CAEAGLContextCreate → OpenGLES default EAGLSharegroup → _eagl_init/GLEngine path. If an earlier API2 call populated the cache, this later request reuses the same API2 context.

**Open / next:** identify the exact semantic name of M2Display this+0x1BC by tracing all M2Display reads/writes; then determine who calls EAGLServer::render_update and when renderer() first runs. Do not equate server creation with renderer() execution.


### M2Display +0x1BC is consumed as a renderer-backend discriminator; V7 EAGLServer reuses the saved API — paired trace (2026-12-29)

A targeted scan of the complete ARMv6 and ARMv7 QuartzCore __text sections for immediate-offset memory instructions touching M2Display's nearby fields found these direct +0x1BC accesses in M2Display-owned functions:

- ARMv6:
  - constructor initializes this+0x1BC at PC 0xB5084, conditionally writes 2 at 0xB5094, reads at 0xB5098 / 0xB50C0, and conditionally writes 1 at 0xB50B8;
  - new_server reads this+0x1BC at PC 0xB518C and compares it with 1 at 0xB5190.
- ARMv7:
  - constructor initializes this+0x1BC at PC 0x80390, conditionally writes 2 at 0x8039E, reads at 0x803A2 / 0x803BA, and conditionally writes 1 at 0x803B4;
  - new_server reads this+0x1BC at PC 0x8044E and compares it with 2 at 0x80452.

No other direct immediate-offset +0x1BC accesses owned by M2Display methods were found in either __text slice. This is a bounded instruction-level result; register-derived or indirect field access is not excluded by that exact search.

The value selects the concrete WindowServer backend on the corresponding architecture:
- V6: value 1 enters the MBXServer allocation/constructor branch (PC 0xB5194 branch gate, allocation at 0xB5198, MBXServer C1 at 0xB51AC); other values enter the generic Server branch.
- V7: value 2 enters the EAGLServer allocation/constructor branch (PC 0x80452 compare, allocation at 0x80456, EAGLServer C1 at 0x80464); other values enter the generic Server branch.

This field is therefore confirmed as a backend-selection discriminator by its producer and consumer, but the original member name is not recovered and must remain unnamed.

#### V7 EAGLServer carries the selected API into its renderer path

- M2Display::new_server passes the selected value from this+0x1BC in r3 to EAGLServer C1 (V7 PC 0x80464).
- EAGLServer C2 stores its incoming r3 value at this+0xE0 (V7 PC 0x7BC2A).
- EAGLServer::renderer checks cached renderer this+0xDC, then reads the display pointer from its inherited object and API from this+0xE0; it calls Display::eagl_context(display, api) at PC 0x7BB44.
- A non-null EAGLContext is API-checked through GLESContext::supports_api_version at PC 0x7BB62 and passed to GLESContext construction at PC 0x7BB76. The resulting GLESContext is stored at this+0xDC at PC 0x7BB7A.
- EAGLServer::render_update calls renderer() at PC 0x7BBB6 and then Render::render_display at 0x7BBC0.

**Confirmed, paired architecture context:** M2Display's +0x1BC value is written only by its constructor and read by new_server among the direct M2Display field accesses found; it chooses MBXServer for V6 value 1 and EAGLServer for V7 value 2. On V7, EAGLServer stores that chosen API value at +0xE0 and later re-enters Display::eagl_context with it to obtain the EAGLContext used by GLESContext. The name/semantic origin of +0x1BC and the runtime timing of renderer() remain separate Open questions.

**Open / next:** trace the virtual scheduler/caller of EAGLServer::render_update (likely via the Server base vtable and server thread) and determine when renderer() first runs. Continue searching for a source-level or type-metadata clue for the unnamed +0x1BC field, but do not infer a field name from values 1/2 alone.


### WindowServer timer callback enters render_for_time, which virtually dispatches Server::render_update — paired ARMv6/ARMv7 trace (2026-12-29)

The render update path is now traced from the WindowServer timer callback into the per-server virtual render method.

#### Timer callback → render_for_time

- ARMv6 WindowServer::Server::timer_callback body starts at 0x12874 and calls Server::render_for_time at ARM BL PC 0x12894.
- ARMv7 timer_callback body starts at 0xC998 and calls render_for_time at Thumb BL PC 0xC9AA.
- The timer callback obtains the current media time and forwards it into render_for_time; this callback is not itself the virtual render_update call.

#### render_for_time → virtual render_update

Function extents:
- ARMv6 Server::render_for_time: [0x1289C,0x130F4).
- ARMv7 Server::render_for_time: [0xC9B0,0xD030).

Both implementations prepare a Render::Update and then invoke the Server render method through vtable address-point offset +0x14:

| Slice | Load virtual function | Indirect call | Receiver |
|---|---|---|---|
| ARMv6 | LDR r3,[r3,#0x14] at PC 0x12E20 | BLX r3 at PC 0x12E24 | r0 = current Server object in r10 |
| ARMv7 | LDR r3,[r3,#0x14] at PC 0xCDF8 | BLX r3 at PC 0xCDFA | r0 = current Server object in r10 |

The argument registers at this dispatch are set up as the current Server receiver in r0 plus the prepared update / frame-state references in r1 and r2. The exact local stack object layout is not named here.

The virtual slot is independently matched against the previously decoded WindowServer::Server and EAGLServer vtables: EAGLServer overrides the Server::render_update entry at vptr+0x14. Therefore when the current server object is an EAGLServer, this dispatch reaches EAGLServer::render_update; its body calls EAGLServer::renderer at V7 PC 0x7BBB6, then CA::OGL::render_display, then the base Server::render_update.

This connects the timer-driven render path to the API-time EAGL context acquisition:
1. WindowServer::Server::timer_callback invokes render_for_time.
2. render_for_time dispatches the current Server object's vptr+0x14 render_update method.
3. For an EAGLServer receiver, EAGLServer::render_update calls renderer().
4. renderer() calls Display::eagl_context(display, saved API) and creates/caches GLESContext around the returned EAGLContext.
5. If the Display context cache is empty, the call can enter the already-confirmed QuartzCore factory → OpenGLES default EAGLSharegroup → _eagl_init / GLEngine path. If already populated, the matching API is returned from the Display cache.

**Confirmed, paired ARMv6/ARMv7:** the timer callback invokes render_for_time, and render_for_time invokes the virtual Server::render_update slot at vptr+0x14 (V6 PC 0x12E24 / V7 PC 0xCDFA). Because EAGLServer overrides that slot, a scheduled render pass on an EAGLServer receiver enters EAGLServer::renderer and can acquire the EAGLContext there. This is the first proven timer/render-loop path to the EAGL context use; it does not yet establish when the timer is first registered or whether a particular device selects an EAGLServer receiver.

**Open / next:** identify the code that schedules/registers WindowServer::Server::timer_callback, the callback context/interval and the owner lifetime. Also trace the server iteration/container around the render_for_time virtual call, so the exact EAGLServer receiver origin and first renderer execution are fully grounded.




### Server::set_next_update computes a finite callback deadline and registers CallbackBehavior 3 — paired ARMv6/ARMv7 (2026-12-29)

The base method takes two double arguments. It treats the second argument as the requested fire date, with a zero sentinel meaning “use the current media time”; the first argument supplies a lower bound when nonzero.

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| _CACurrentMediaTime call when second double is zero | BL PC 0x121BC | BL PC 0xC50A |
| virtual update_delay() dispatch through primary vptr slot +0x10 | BLX PC 0x121DC | BLX PC 0xC522 |
| minimum deadline = first double + update_delay() | VADD PC 0x121E4 | VADD PC 0xC528 |
| compare candidate against minimum and clamp upward when candidate is earlier | VCMP/conditional move PCs 0x121E8/0x121F0 | VCMP/VMOVMI PCs 0xC52C/0xC536 |
| Render::Server::add_callback call | BL PC 0x12208 | Thumb BL PC 0xC546 |

Register/argument evidence:
- The first double is copied from r1:r2 to d9 (V6 PC 0x121AC; V7 PC 0xC500).
- The second double is copied from the caller's stack argument to d8 (V6 VPOP/VLDR path beginning at 0x12198/0x121A4; V7 at 0xC4EE/0xC4F6).
- If d8 is zero, _CACurrentMediaTime supplies the candidate deadline in d8.
- If d9 is nonzero, the method calls virtual update_delay() on this, adds d9+return value, and sets d8 to that minimum only if the existing candidate is earlier. Thus the effective deadline is max(secondArg-or-currentMediaTime, firstArg+update_delay()) when firstArg is nonzero; with firstArg zero, it is simply secondArg-or-currentMediaTime.
- It registers callback pointer Server::timer_callback (V6 target 0x12874; V7 Thumb pointer 0xC999 / body 0xC998), behavior numeric 3 (V6 MOV r2,#3 at 0x121FC; V7 MOVS r2,#3 at 0xC540), and this as callback context (V6 STR [sp] at 0x12204; V7 STR [sp] at 0xC544).

**Confirmed, paired ARMv6/ARMv7:** Server::set_next_update does not create a CFRunLoopTimer. It computes a deadline from the two caller-supplied doubles using current media time and a virtual update-delay lower bound, then submits that deadline and the timer_callback/Server context tuple to Render::Server::add_callback with behavior value 3. The semantic names of the two input doubles are not assigned here.

### WindowServer::Server::set_next_update registers timer_callback in Render::Server::add_callback — paired ARMv6/ARMv7 trace (2026-12-29)

The timer callback is not registered through CFRunLoopTimer or a dispatch source in the inspected call path. The exact registration site is WindowServer::Server::set_next_update(double,double), which passes the address of its static callback and the Server instance context to Render::Server::add_callback.

Function extents:
- ARMv6 set_next_update: [0x1218C,0x12228); add_callback starts at 0x12228.
- ARMv7 set_next_update: [0xC4E8,0xC564); add_callback starts at 0xC564.

Exact registration call:
| Item | ARMv6 | ARMv7 |
|---|---|---|
| callback address construction | LDR literal at PC 0x121F4 reads 0x66C; ADD r3,PC,r3 at 0x12200 | LDR literal at PC 0xC53A reads 0x0453; ADD r3,PC,r3 at 0xC542 |
| computed callback pointer | 0x12874 = WindowServer::Server::timer_callback | Thumb pointer 0xC999 = WindowServer::Server::timer_callback body 0xC998 |
| CallbackBehavior value | r2=3 at PC 0x121FC | r2=3 at PC 0xC540 |
| callback context | Server instance pointer r4, stored to the outgoing stack argument at PC 0x12204 | Server instance pointer r4, stored to the outgoing stack argument at PC 0xC544 |
| add_callback call | ARM BL PC 0x12208 → Render::Server::add_callback@0x12228 | Thumb BL PC 0xC546 → Render::Server::add_callback@0xC564 |

The Itanium signature of the target helper is Render::Server::add_callback(double, Render::Server::CallbackBehavior, void (*)(double, void *), void *). This establishes that set_next_update registers timer_callback as a function pointer with the current WindowServer::Server instance as its opaque callback context; it is not a direct call to timer_callback.

The callback's static function address is formed PC-relatively:
- V6: PC-relative LDR at 0x121F4 retrieves 0x66C from the literal at 0x12224; the ADD at 0x12200 uses architectural PC 0x12208, producing 0x12874.
- V7: the literal at 0xC560 contains 0x0453; the ADD at 0xC542 uses the aligned Thumb PC 0xC546, producing 0xC999 (Thumb bit set).

**Confirmed, paired ARMv6/ARMv7:** WindowServer::Server::set_next_update registers Server::timer_callback through Render::Server::add_callback, with CallbackBehavior numeric value 3 and the WindowServer::Server pointer as callback context. This locates the timer callback in the Render::Server callback queue rather than a CFRunLoopTimer/dispatch source for this particular path. The behavior value 3 has not yet been mapped to a named enum constant or a specific scheduling policy.

**Open / next:** identify all callers of set_next_update and inspect add_callback's behavior-3 handling and callback queue lifecycle, including delay/deadline calculation, cancellation/removal and context ownership.


### WindowServer::Server::set_next_update is called only by IOMFBServer::set_next_update — paired ARMv6/ARMv7 caller census (2026-12-29)

A full direct branch-and-link scan of each QuartzCore __text slice identified exactly one direct in-image caller of WindowServer::Server::set_next_update(double,double):

| Slice | Caller extent | Direct call instruction | Target |
|---|---|---|---|
| ARMv6 | IOMFBServer::set_next_update [0x12060,0x1218C) | ARM BL PC 0x120C4 | Server::set_next_update@0x1218C |
| ARMv7 | IOMFBServer::set_next_update [0xC418,0xC4E8) | Thumb BL PC 0xC44A | Server::set_next_update@0xC4E8 |

No other direct BL/Thumb BL caller of Server::set_next_update was found in the complete QuartzCore text scan for either slice. This is a bounded direct-call result; virtual calls, function-pointer callbacks and cross-image entry paths are not excluded by it.

The caller then delegates to Server::set_next_update, which registers the actual Server::timer_callback function pointer using Render::Server::add_callback as documented above. Therefore the exact direct registration chain is:

IOMFBServer::set_next_update → Server::set_next_update → Render::Server::add_callback(timer_callback, Server context).

**Confirmed, paired ARMv6/ARMv7:** the in-image direct caller of the WindowServer timer-registration wrapper is IOMFBServer::set_next_update, with call PCs V6 0x120C4 and V7 0xC44A. Who invokes the IOMFBServer method and what values it supplies remain Open.

**Open / next:** decode IOMFBServer::set_next_update arguments and its own callers. Establish whether the method receives an interval/deadline from the display-link or framebuffer update path; do not identify it as IOMFBDisplayLink-driven until a concrete call/data link is found.


### IOMFBServer::set_next_update has a VSync coalescing branch and a generic callback-queue branch — corrected ARMv6/ARMv7 control-flow trace (2026-12-29)

The method receives the IOMFBServer object in r0, a first double in r1:r2, and a second double in r3 plus the incoming stack argument. It loads the associated IOMFBDisplay pointer from this+0x34 and calls its virtual enabled-state query through vtable slot +0x24:

| Slice | Display load | Virtual slot load | Call |
|---|---:|---:|---:|
| ARMv6 | PC 0x1207C | PC 0x12094 | BLX PC 0x12098 |
| ARMv7 | PC 0xC428 | PC 0xC434 | BLX PC 0xC436 |

The IOMFBDisplay vtable confirms slot +0x24 is IOMFBDisplay::is_enabled:
- V6 vtable symbol 0xF94C0; method body 0x12180.
- V7 vtable symbol 0xBA82C; Thumb function pointer 0xC4DD, body 0xC4DC.
The method body reads display byte +0x1B9, masks bit zero and returns it.

**Correction to the earlier statement in this section:** the earlier text said that a zero return from is_enabled skipped Server::set_next_update, and that only enabled plus a null +0xC4 source reached the base method. That branch interpretation was false. The actual BEQ/CBZ target is the base-call block, so a zero return also delegates to Server::set_next_update.

The complete branch is:
1. If is_enabled returns zero, branch directly to the base-call block: V6 BEQ PC 0x120A0 → 0x120B0; V7 CBZ PC 0xC438 → 0xC440.
2. If is_enabled is nonzero, load this+0xC4. If it is zero, fall through to the same base-call block: V6 LDR/CMP PCs 0x120A4/0x120A8 and BNE PC 0x120AC; V7 LDR/CBNZ PCs 0xC43A/0xC43E.
3. Only when is_enabled is nonzero **and** this+0xC4 is non-null does the method take the VSync coalescing branch, rather than calling the base callback-queue method.

The generic base-call block passes the original double arguments unchanged, with r0=this and the second double's high word on the outgoing stack:
- V6 BL PC 0x120C4 → Server::set_next_update@0x1218C.
- V7 Thumb BL PC 0xC44A → Server::set_next_update@0xC4E8.

#### VSync branch coalesces the stored second-double deadline under the instance mutex

When the VSync source at +0xC4 is already installed:
- It locks the mutex at this+0x78 (V6 ADD/BL PCs 0x1213C/0x12140; V7 ADD/BLX PCs 0xC49E/0xC4A2).
- It loads the previously stored double from this+0xCC (V6 VLDR PC 0x12144; V7 VLDR PC 0xC4AC).
- It compares the new second double argument against the stored value (V6 VMOV/VCMPE PCs 0x12148/0x12150; V7 VMOV/VCMPE PCs 0xC4B4/0xC4BC).
- If the new value is earlier, it enters the update block; if it is equal or later, it branches directly to unlock and returns without changing the saved time (V6 BMI PC 0x12158 branches to 0x120CC, otherwise branch PC 0x1215C → unlock; V7 BMI PC 0xC4C0 branches to 0xC450, otherwise branch PC 0xC4BE → unlock).
- The update block checks that the new second-double value is not NaN and not ±infinity (V6 VCMPE self PC 0x120D4 and VABS/VCMP against +infinity PCs 0x120E0/0x120E8; V7 PCs 0xC458/0xC45E/0xC464).
- For a finite value, it checks this+0xD4. If zero, it resolves the framebuffer from the associated display, calls _IOMobileFramebufferEnableVSyncNotifications with the VSync callback and this as context, then writes numeric value 3 to +0xD4 (V6 load/test/call/store PCs 0x120F4/0x120F8/0x12100–0x1211C/0x12120/0x12124; V7 0xC470/0xC474/0xC476–0xC488/0xC48A/0xC48E). If +0xD4 was already nonzero, the enable call is skipped.
- It stores the new second-double argument at +0xCC/+0xD0 and unlocks the mutex (V6 stores 0x12128/0x1212C, unlock 0x12134; V7 stores 0xC492/0xC496, unlock 0xC49C).

The callback address passed to _IOMobileFramebufferEnableVSyncNotifications resolves to the same IOMFBServer::vsync_callback already traced above:
- V6 literal at 0x1217C is 0x14E60; PC-relative ADD at 0x12118 uses PC 0x12120 and produces callback body 0x26F80.
- V7 literal is in the tail literal pool at 0xC4E8; the ADD at 0xC46E uses Thumb PC 0xC472 and forms the Thumb callback pointer (body 0x1AFA4). The V7 API call is at PC 0xC488.

**Confirmed, paired ARMv6/ARMv7:** the previous base-call-only description was incorrect. The method has two distinct behaviors: a generic branch to Server::set_next_update when is_enabled is zero or the VSync source field +0xC4 is null; and, when is_enabled is nonzero and +0xC4 is non-null, a mutex-protected coalescing path that retains only an earlier second-double value at +0xCC/+0xD0 and conditionally reissues VSync notification registration through the +0xD4 state gate. The meaning/name of +0xD4 and the numeric state value 3 remain Open; this trace does not assign a semantic enum label.

**Open / next:** verify the Render::Server::add_callback behavior-3 duplicate rule and its queue ordering/callback lifecycle. Keep that Render callback path separate from this IOMFB VSync-source coalescing branch.


## IOMFBServer +0xC4 is the retained VSync CFRunLoopSourceRef — paired ARMv6/ARMv7 trace (2026-12-29)

The +0xC4 field guarded by IOMFBServer::set_next_update is identified by its producer and consumer, not by a guessed field name.

### add_vsync_source produces and stores the VSync source

ARMv6 IOMFBServer::add_vsync_source [0x1FB7C,0x1FC10):
- Reads this+0xC4 at PC 0x1FB84 and returns immediately when non-null (CMP 0x1FB8C / conditional return 0x1FB90).
- Uses the associated IOMFBDisplay at this+0x34; the method checks Display::benchmark_mode before proceeding (BL PC 0x1FB98).
- Calls _IOMobileFramebufferEnableVSyncNotifications (BL PC 0x1FBD8).
- Calls _IOMobileFramebufferGetVSyncRunLoopSource (BL PC 0x1FBF0), then stores the returned r0 at this+0xC4 (STR PC 0x1FBF8).

ARMv7 IOMFBServer::add_vsync_source [0x16120,0x1617C):
- Reads this+0xC4 at Thumb PC 0x16124 and returns if already non-null (CBNZ at 0x1612A).
- Uses the associated display at this+0x34 and checks Display::benchmark_mode (Thumb BL PC 0x1612E).
- Enables VSync notifications through the IOMobileFramebuffer import call at Thumb PC 0x16150.
- Obtains the VSync run-loop source through the IOMobileFramebuffer import call at Thumb PC 0x1615E.
- Stores the returned r0 at this+0xC4 (STR.W PC 0x16164).

### remove_vsync_source consumes, unregisters and clears the same source

ARMv6 IOMFBServer::remove_vsync_source [0x1B7C0,0x1B82C):
- Reads this+0xC4 at PC 0x1B7C8 and returns if null.
- Gets the associated framebuffer from the display at this+0x34 and calls _IOMobileFramebufferDisableVSyncNotifications (BL PC 0x1B800).
- Loads the run-loop pointer at this+0xC0 and the source pointer at this+0xC4 (LDR PCs 0x1B808 / 0x1B80C).
- Resolves the run-loop mode through the referenced constant and calls _CFRunLoopRemoveSource (BL PC 0x1B818).
- Clears this+0xC4 to zero (STR PC 0x1B820).

ARMv7 IOMFBServer::remove_vsync_source [0x13464,0x134A4):
- Reads this+0xC4 at Thumb PC 0x13468 and returns if null (CBZ 0x1346E).
- Calls the IOMobileFramebuffer disable-VSync import at Thumb PC 0x13482.
- Loads this+0xC0 and this+0xC4 (LDR.W PCs 0x13488 / 0x1348C), resolves the run-loop mode and calls _CFRunLoopRemoveSource (Thumb PC 0x13496).
- Clears this+0xC4 to zero (STR.W PC 0x1349C).

**Confirmed, paired ARMv6/ARMv7:** IOMFBServer +0xC4 stores the VSync CFRunLoopSourceRef returned by _IOMobileFramebufferGetVSyncRunLoopSource; +0xC0 stores the run-loop reference used to remove it. The source is registered/removed by the matching IOMobileFramebuffer VSync notification enable/disable calls. Therefore the set_next_update guard at +0xC4 tests whether this VSync source is currently installed; it is not an unnamed boolean. This explains the value's lifecycle, but not yet which higher-level caller invokes the virtual set_next_update slot.

**Open / next:** resolve the virtual call at IOMFBDisplay::finish_update_ PC V6 0x26E68 / V7 0x1AEC0, which loads a candidate object from IOMFBDisplay +0x1B4 and dispatches virtual slot 3. Prove the stored object's type and connect it to IOMFBServer::set_next_update.


## Correction: IOMFBDisplay +0x1B4 dispatches CommandStream::flush_command_stream, not IOMFBServer::set_next_update — paired ARMv6/ARMv7 (2026-12-29)

The virtual call in IOMFBDisplay::finish_update_ was the wrong candidate for the IOMFBServer timer-registration caller. Its receiver is a secondary CommandStream subobject.

### Constructor stores the secondary subobject, not the primary IOMFBServer object

ARMv6 MBXServer::MBXServer C2:
- Base IOMFBServer::C2 is called at BL PC 0xB45D0 with the original MBXServer object pointer in r0.
- The constructor sets a secondary vptr at outer this+0xD8. The calculated address point is 0xF9644 (vtable symbol __ZTVN2CA12WindowServer9MBXServerE at 0xF9600, secondary group after its -0xD8 offset-to-top and typeinfo words).
- It loads the IOMFBDisplay pointer from outer this+0x34 (PC 0xB4718), forms r0=outer this+0xD8 (ADD PC 0xB471C), and stores that pointer into display+0x1B4 (STR PC 0xB4720).

ARMv7 EAGLServer::EAGLServer C2:
- Base IOMFBServer::C2 is called at Thumb BL PC 0x7BC24 with the original EAGLServer object pointer in r0.
- The constructor sets its secondary vptr at outer this+0xD8 to address point 0xBA2F0 (vtable symbol __ZTVN2CA12WindowServer10EAGLServerE at 0xBA2A4; secondary group follows the -0xD8 offset-to-top and typeinfo words).
- It loads the IOMFBDisplay pointer from outer this+0x34 (PC 0x7BC6A), forms r0=outer this+0xD8 (ADD.W PC 0x7BC6C), and stores it into display+0x1B4 (STR.W PC 0x7BC70).

### The secondary vtable's slot 3 is the CommandStream flush method

The virtual call sites in IOMFBDisplay::finish_update_ are:
- V6 PC 0x26E68: load pointer from this+0x1B4, load vptr slot +0x0C, BLX.
- V7 PC 0x1AEC0: same Thumb sequence.

The stored pointer is the CommandStream subobject at outer server this+0xD8, not the primary IOMFBServer subobject:
- V6 secondary address point 0xF9644; its slot 3 at 0xF9650 contains 0xB4778, the non-virtual thunk __ZThn216_N2CA12WindowServer9MBXServer20flush_command_streamEv.
- V7 secondary address point 0xBA2F0; its slot 3 at 0xBA2FC contains 0x7BD05, the non-virtual thunk __ZThn216_N2CA12WindowServer10EAGLServer20flush_command_streamEv.

By contrast, the primary IOMFBServer vtable address point is the vtable symbol + 8:
- V6 IOMFBServer vtable symbol 0xF959C, address point 0xF95A4; virtual slot 3 at address 0xF95B0 points to IOMFBServer::set_next_update@0x12060.
- V7 IOMFBServer vtable symbol 0xBA908, address point 0xBA910; virtual slot 3 at address 0xBA91C points to IOMFBServer::set_next_update@0xC418.

**Confirmed, paired ARMv6/ARMv7 correction:** IOMFBDisplay::finish_update_ virtual slot-3 call through display+0x1B4 is CommandStream::flush_command_stream. It is not a caller of IOMFBServer::set_next_update. The pointer is explicitly the derived server's secondary subobject at +0xD8.

**Open / next:** resume the full-image search for virtual dispatch through the *primary* IOMFBServer vptr/slot 3 (addresspoint+0x0C), and inspect VSync callback/update paths. Do not reuse the finish_update_ CommandStream call as evidence for timer scheduling.


## Server::render_for_time dispatches primary virtual slot 3 from the VSync callback context — paired ARMv6/ARMv7 trace (2026-12-29)

This identifies the real primary-vtable dispatch path after excluding the false IOMFBDisplay::finish_update_ CommandStream call.

### VSync callback forwards its callback context as Server::render_for_time this

ARMv6:
- IOMFBServer::vsync_callback starts at 0x26F80. It loads the callback's final stack argument into r6 from SP+0x84 at PC 0x26F94.
- It later passes r0=r6 at PC 0x27060 and directly calls Server::render_for_time at BL PC 0x2706C.
- The callback therefore uses its opaque callback-context value as the this argument to Server::render_for_time.

ARMv7:
- IOMFBServer::vsync_callback starts at 0x1AFA4. It loads the callback-context stack argument into r6 at Thumb PC 0x1AFB0 (SP+0x7C).
- It moves r6 to r0 at PC 0x1B036 and calls Server::render_for_time at Thumb BL PC 0x1B03C.
- This is the same callback-context to base-method handoff in the Thumb slice.

### Server::render_for_time invokes the primary object's virtual slot 3

ARMv6 Server::render_for_time extent [0x1289C,0x130F4):
- Saves incoming this from r0 in r10 at PC 0x128B8.
- Loads the primary vptr from [r10] at PC 0x13024.
- Loads vtable slot +0x0C into r12 at PC 0x13030.
- Sets r0=r10 (the same this pointer) at PC 0x1304C.
- Calls BLX r12 at PC 0x13050.

ARMv7 Server::render_for_time extent [0xC9B0,0xD030):
- Saves incoming this in r10 at Thumb PC 0xC9BE (MOV r10,r0).
- Loads the primary vptr from [r10] at Thumb PC 0xCF8C.
- Loads slot +0x0C into r12 at PC 0xCF90.
- Sets r0=r10 at Thumb PC 0xCFAA.
- Calls BLX r12 at Thumb PC 0xCFB2.

This is unambiguously a virtual dispatch through the receiver's primary vptr, slot index 3 (vptr-relative byte offset +0x0C); it is not the secondary CommandStream vtable previously seen in IOMFBDisplay::finish_update_.

### Dynamic IOMFBServer-derived vtables map this slot to set_next_update

The primary IOMFBServer address points and their derived implementations are already independently confirmed:
- V6 MBXServer primary vtable address point 0xF9608, slot 3 at 0xF9614 → IOMFBServer::set_next_update@0x12060.
- V7 EAGLServer primary vtable address point 0xBA2AC, slot 3 at 0xBA2B8 → Thumb pointer 0xC419, body IOMFBServer::set_next_update@0xC418.
- The base IOMFBServer primary vtables have the same slot-3 target in each respective architecture.

**Confirmed, paired ARMv6/ARMv7:** the VSync callback forwards its opaque callback context as this to Server::render_for_time. That base method dispatches primary virtual slot 3 on the same object. When that callback context is an IOMFBServer-derived receiver, the resolved implementation is IOMFBServer::set_next_update, whose guard checks display enabled and the VSync source at +0xC4 before scheduling the timer. This is the primary vtable caller path; the earlier finish_update_ call was unrelated CommandStream dispatch.

**Open / next:** identify where the VSync callback's info/callback-context pointer is bound to the concrete IOMFBServer or derived MBXServer/EAGLServer object. Trace the registration/setup path or the source context construction; do not infer the context type solely from the static callback's class-qualified symbol.


## IOMFBServer +0xC8 is the separate HotPlug CFRunLoopSourceRef — paired ARMv6/ARMv7 trace (2026-12-29)

The parallel hotplug path gives a second source field with an independently demonstrated producer/consumer lifecycle.

### add_hotplug_source produces and stores the HotPlug source

ARMv6 IOMFBServer::add_hotplug_source [0xB3668,0xB36FC):
- Reads this+0xC8 at PC 0xB3670 and returns when already non-null.
- Uses the associated IOMFBDisplay pointer at this+0x34. It checks the display through its vtable slot +0x1C (BLX PC 0xB368C), then tests the returned display/framebuffer state byte at offset 0x1BA.
- Calls IOMFBServer::add_runloop_source (BL PC 0xB36B0).
- Resolves the framebuffer through the same display vtable slot +0x1C (BLX PC 0xB36C0).
- Calls _IOMobileFramebufferEnableHotPlugDetectNotifications (BL PC 0xB36D0).
- Resolves the framebuffer again through display vtable slot +0x1C (BLX PC 0xB36E0), calls _IOMobileFramebufferGetHotPlugRunLoopSource (BL PC 0xB36E4), and stores its result at this+0xC8 (STR PC 0xB36EC).

ARMv7 IOMFBServer::add_hotplug_source [0x7F960,0x7F9B8):
- Reads this+0xC8 at Thumb PC 0x7F964 and returns if already non-null (CBNZ PC 0x7F96A).
- Uses the associated display at this+0x34; display vtable slot +0x1C is called at PC 0x7F972, then the path tests the display's byte flag at offset 0x1BA.
- Calls IOMFBServer::add_runloop_source (Thumb BL PC 0x7F986).
- Calls the display vtable slot +0x1C again (BLX PC 0x7F990), then _IOMobileFramebufferEnableHotPlugDetectNotifications (Thumb BL PC 0x7F998).
- Calls the display vtable slot +0x1C again (BLX PC 0x7F9A2), calls _IOMobileFramebufferGetHotPlugRunLoopSource (Thumb BL PC 0x7F9A4), and stores the returned r0 at this+0xC8 (STR.W PC 0x7F9AA).

### remove_hotplug_source unregisters and clears the same source

ARMv6 IOMFBServer::remove_hotplug_source [0xB35FC,0xB3668):
- Reads this+0xC8 at PC 0xB3604 and returns if null.
- Calls the display vtable slot +0x1C (BLX PC 0xB3620) and checks the result; when the framebuffer remains available it resolves the framebuffer again (BLX PC 0xB3638) and calls _IOMobileFramebufferDisableHotPlugDetectNotifications (BL PC 0xB363C).
- Loads run loop this+0xC0 and source this+0xC8 at PCs 0xB3644 / 0xB3648, resolves the run-loop mode, calls _CFRunLoopRemoveSource (BL PC 0xB3654), then clears this+0xC8 (STR PC 0xB365C).

ARMv7 IOMFBServer::remove_hotplug_source [0x7F91C,0x7F960):
- Reads this+0xC8 at PC 0x7F920 and returns if null.
- Uses display vtable slot +0x1C (BLX PC 0x7F92E); when the framebuffer remains available, resolves it again (BLX PC 0x7F938) and calls _IOMobileFramebufferDisableHotPlugDetectNotifications (Thumb BL PC 0x7F93A).
- Loads run loop this+0xC0 and source this+0xC8 (LDR.W PCs 0x7F940 / 0x7F944), resolves the run-loop mode, calls _CFRunLoopRemoveSource (Thumb BL PC 0x7F94E), then clears this+0xC8 (STR.W PC 0x7F954).

**Confirmed, paired ARMv6/ARMv7:** IOMFBServer +0xC8 stores the HotPlug CFRunLoopSourceRef returned by _IOMobileFramebufferGetHotPlugRunLoopSource; +0xC0 is the run loop used for CFRunLoopRemoveSource. The notification enable/disable pair is _IOMobileFramebufferEnableHotPlugDetectNotifications / _IOMobileFramebufferDisableHotPlugDetectNotifications. Thus the server owns two distinct sources: HotPlug +0xC8 and VSync +0xC4, registered against the shared run loop.

**Open / next:** inspect IOMFBServer::hotplug_callback and vsync_callback prologues and trace the callback-context construction/binding. The source getters themselves do not show where the opaque callback info pointer becomes a server object.


## IOMobileFramebuffer callback dispatch proves VSync/HotPlug info is the IOMFBServer instance — paired ARMv6/ARMv7 trace (2026-12-29)

Pinned iOS 4.3 SDK binary:
- iPhoneOS4.3.sdk/System/Library/PrivateFrameworks/IOMobileFramebuffer.framework/IOMobileFramebuffer
- Git blob SHA-1 fd3eb5ff2d32c06459a4d711fcea6cfea6b093a9; 61,904 bytes; contains ARMv6 and ARMv7 slices.

This resolves the callback-context type by following registration storage and the actual notify dispatch in the IOMobileFramebuffer binary, then matching the exact arguments passed by QuartzCore.

### VSync registration: callback pointer + IOMFBServer* are explicitly passed

QuartzCore IOMFBServer::add_vsync_source:
- ARMv6: display framebuffer getter is called through vtable slot +0x1C at PC 0x1FBC8. At 0x1FBCC, LDR r1,[pc,#0x30] reads literal 0x73A4 at 0x1FC04; MOV r2,r4 at 0x1FBD0 makes r2 the outer IOMFBServer*; ADD r1,pc,r1 at 0x1FBD4 uses ARM PC 0x1FBDC and resolves r1 to 0x26F80, exactly IOMFBServer::vsync_callback. The API call is _IOMobileFramebufferEnableVSyncNotifications at BL PC 0x1FBD8.
- ARMv7: the display framebuffer getter returns through BLX at PC 0x16148. LDR r1,[PC,#0x24] at 0x1614A reads 0x4E53 from literal 0x16170; MOV r2,r4 at 0x1614C; ADD r1,pc,r1 at 0x1614E uses Thumb PC 0x16152 and resolves r1 to 0x1AFA5 (Thumb pointer to callback body 0x1AFA4). _IOMobileFramebufferEnableVSyncNotifications is called at Thumb BL PC 0x16150.

Therefore, both QuartzCore slices call the API with the three meaningful arguments: framebuffer object in r0, vsync_callback function pointer in r1, and the IOMFBServer object in r2.

IOMobileFramebuffer itself stores those exact values:
- ARMv6 _IOMobileFramebufferEnableVSyncNotifications at 0x1E8C: stores r2 at framebuffer-wrapper offset +0x100 (STR PC 0x1EA8) and r1 at +0xFC (STR PC 0x1EAC), then submits scalar method selector 9 via _IOConnectCallScalarMethod (BL PC 0x1EF0).
- ARMv7 function at 0x1538: stores r1 at +0xFC (STR.W PC 0x1546) and r2 at +0x100 (STR.W PC 0x154A), then submits selector 9 (BLX PC 0x1572).

### VSync notify dispatch passes the stored info as the callback's final argument

IOMobileFramebuffer _IOMobileFramebufferVsyncNotifyFunc:
- ARMv6 at 0x251C: saves framebuffer as r5 and notification payload as r4; loads callback pointer from [r5+0xFC] into r12 at PC 0x2540; loads stored info from [r5+0x100] at PC 0x258C; writes that value to callback stack argument [sp+0x0C] at PC 0x2590; invokes callback with BLX r12 at PC 0x259C.
- ARMv7 at 0x197C: loads callback pointer from [r5+0xFC] into r12 at PC 0x1990; loads info from [r5+0x100] at PC 0x19BA; stores it at [sp+0x0C] at PC 0x19BE; invokes callback with BLX r12 at PC 0x19C4.

QuartzCore IOMFBServer::vsync_callback reads precisely that incoming stack argument:
- ARMv6 callback at 0x26F80 loads [sp+0x84] into r6 at PC 0x26F94; its prologue frame allocation makes this incoming callback argument offset SP_entry+0x0C. It later passes r0=r6 to Server::render_for_time at BL PC 0x2706C.
- ARMv7 callback at 0x1AFA4 loads [sp+0x7C] into r6 at Thumb PC 0x1AFB0; its prologue likewise makes this SP_entry+0x0C. It later passes r0=r6 to Server::render_for_time at Thumb BL PC 0x1B03C.

The exact dataflow is therefore:
QuartzCore r2=this → IOMobileFramebuffer wrapper +0x100 → _IOMobileFramebufferVsyncNotifyFunc stack argument +0x0C → IOMFBServer::vsync_callback r6 → Server::render_for_time r0/this → primary vtable slot 3 → IOMFBServer::set_next_update.

### HotPlug registration uses the same server context pattern

QuartzCore IOMFBServer::add_hotplug_source passes:
- ARMv6 callback pointer 0xB348C: literal at 0xB36F8 is 0xFFFFFDB8; ADD r1,pc,r1 at 0xB36CC uses PC 0xB36D4 and resolves to 0xB348C; MOV r2,r4 at 0xB36C8; API call _IOMobileFramebufferEnableHotPlugDetectNotifications at BL PC 0xB36D0.
- ARMv7 Thumb callback pointer 0x7F7F9 (body 0x7F7F8): literal 0xFFFFFE5F at 0x7F9B4; ADD r1,pc,r1 at 0x7F996 uses PC 0x7F99A and resolves to 0x7F7F9; MOV r2,r4 at 0x7F994; API call at Thumb BL PC 0x7F998.

IOMobileFramebuffer stores the HotPlug function/context pair separately:
- ARMv6 _IOMobileFramebufferEnableHotPlugDetectNotifications at 0x18E8: stores r2 at +0x110 (PC 0x1904) and r1 at +0x10C (PC 0x1908), then calls _IOConnectCallScalarMethod at 0x194C with selector 21.
- ARMv7 function at 0x11B4: stores r1 at +0x10C (STR.W 0x11C2) and r2 at +0x110 (STR.W 0x11C6), then submits selector 21 at 0x11EE.

The notify dispatchers load these fields:
- _IOMobileFramebufferHotPlugNotifyFunc V6 0x2470: callback pointer [+0x10C] at PC 0x248C, info [+0x110] into r3 at 0x24AC, then branches to callback at 0x24B4.
- V7 0x1910: callback pointer [+0x10C] at 0x1920, info [+0x110] into r3 at 0x192E, then BLX callback at 0x1938.
- QuartzCore callback bodies move r3 into r0 (V6 IOMFBServer::hotplug_callback PC 0xB3494; V7 0x7F7FC) before dispatching their server-side handler.

**Confirmed, paired ARMv6/ARMv7:** QuartzCore passes its IOMFBServer* as the callback info argument to both VSync and HotPlug registration APIs. The pinned IOMobileFramebuffer binary stores the supplied function and info pointers in distinct fields and its notification dispatchers pass the stored context to those callback functions. For VSync, the context is demonstrably the this pointer used by Server::render_for_time, whose primary slot 3 resolves to IOMFBServer::set_next_update. This closes the prior Open question about the primary virtual receiver's concrete type.

**Open / next:** trace the timer scheduling action inside IOMFBServer::set_next_update and the matching timer callback created by IOMFBServer::thread_body; record the exact guard, timer ownership, fire-date update, callback arguments and re-arm/stop paths in both slices.


## IOMFBServer thread_body owns a 100-year no-op CFRunLoopTimer sentinel — paired ARMv6/ARMv7 trace (2026-12-29)

This CFRunLoopTimer is distinct from the real per-frame scheduling callback registered by Server::set_next_update through CA::Render::Server::add_callback.

### The timer callback is a no-op

- ARMv6 callback symbol target null_timer at 0xB3448 contains exactly one instruction: BX LR (0xE12FFF1E).
- ARMv7 callback target null_timer at 0x7F7BC contains exactly one instruction: BX LR (0x4770), followed by an alignment NOP (0xBF00).
- The CFRunLoopTimerContext info argument is zero in both thread_body implementations (r6=0 stored at stack +0x10); the callout does not inspect it.

### The fire date and interval are both 100 years

Both ARM slices load the same IEEE-754 double constant:
- V6 literal words at 0xB359C/0xB35A0: low/high 0xC0000000 / 0x41E77F03.
- V7 literal words at 0x7F8D0/0x7F8D4: low/high 0xC0000000 / 0x41E77F03.
- Interpreted as little-endian IEEE-754 binary64, the value is exactly 3,153,600,000 seconds (100 years as represented by this constant).

The setup sequence:
- V6 calls CFAbsoluteTimeGetCurrent at PC 0xB34E4, loads the 100-year double into d7 with VLDR at 0xB34E8, moves current time into d6, adds d7=d6+d7 at 0xB3518, and moves that sum into r1:r2 at 0xB351C. It passes 0xC0000000 in r3 and the high word 0x41E77F03 in the first stack argument at [sp].
- V7 calls CFAbsoluteTimeGetCurrent in the corresponding setup path, loads the same double into d6, moves current time into d7, adds d7=d6+d7, and moves the sum into r1:r2 before CFRunLoopTimerCreate at Thumb BL PC 0x7F86C. It passes the same interval double split across r3 and [sp].
- Remaining CFRunLoopTimerCreate arguments are flags=0, order=0, callout=null_timer, context=NULL. The callout pointer is formed from the PC-relative negative literal:
  - V6 LDR literal at 0xB34EC reads 0xFFFFFF48 at 0xB35A8; ADD at 0xB34F8 uses PC 0xB3500 and yields 0xB3448.
  - V7 LDR literal at 0x7F842 reads 0xFFFFFE6D at 0x7F8DC; ADD at 0x7F84C uses PC 0x7F850 and yields Thumb pointer 0x7F7BD (body 0x7F7BC).
- CFRunLoopTimerCreate is called at V6 PC 0xB3520 / V7 Thumb PC 0x7F86C.

**Confirmed, paired ARMv6/ARMv7:** thread_body creates a timer with fire date CFAbsoluteTimeGetCurrent()+3,153,600,000 and repeating interval 3,153,600,000, flags/order zero, null_timer callout and null context. The callback body does nothing. This is not the callback used for Server::set_next_update.

### Local ownership and run-loop lifetime

- thread_body obtains the current run loop and stores it in this+0xC0 (V6 store PC 0xB34E0; V7 STR.W PC 0x7F836).
- It keeps the created CFRunLoopTimer in a local callee-saved register (V6 r5; V7 r5), adds it to the saved run loop (V6 CFRunLoopAddTimer BL PC 0xB3540; V7 Thumb BL PC 0x7F884), then calls CFRunLoopRun (V6 PC 0xB3554; V7 PC 0x7F894).
- On return from CFRunLoopRun it removes the same timer from the same run loop (V6 CFRunLoopRemoveTimer PC 0xB356C; V7 PC 0x7F8A6), CFReleases the timer (V6 PC 0xB3574; V7 PC 0x7F8AC), clears this+0xC0 and this+0x74 (V6 STR PCs 0xB357C / 0xB3580; V7 STR.W PCs 0x7F8B2 / 0x7F8B6), signals the condition and unlocks.
- **Inferred purpose:** the far-future repeating no-op timer is a run-loop sentinel/keepalive, while the actual frame-timing callback uses the separate CA::Render callback queue described below. The binary proves its interval, no-op callout and lifetime; it does not contain a source comment naming the design intent.

**Open / next:** finish the exact IOMFBServer::set_next_update guard/re-arm path and the base Server::set_next_update deadline clamp. Confirm how its CallbackBehavior=3 entry is queued, what deadline is passed to Server::timer_callback, and what conditions stop or re-arm that callback.


## Render callback behavior 3 coalesces by callback/context; server thread waits until the earliest deadline — paired ARMv6/ARMv7 trace (2026-12-29)

### add_callback stores a deadline-sorted list of callback/context records

Function ranges:
- ARMv6 Render::Server::add_callback: [0x12228,0x12398).
- ARMv7 Render::Server::add_callback: [0xC564,0xC660).

Each allocated callback record has this observed layout:
- +0x00: next-list pointer.
- +0x04: binary64 deadline.
- +0x0C: callback function pointer.
- +0x10: callback context pointer.

The add path searches existing records by the exact pair:
- callback comparison at V6 PC 0x12270 / V7 PC 0xC592 (record+0x0C versus incoming callback).
- context comparison at V6 PC 0x1227C / V7 PC 0xC59A (record+0x10 versus incoming context).

When the behavior argument is numeric 3 and a matching callback/context record is found:
- It loads the old deadline from record+0x04 (V6 PC 0x12298; V7 PC 0xC5A6).
- It compares old deadline to the new incoming deadline (V6 VCMPE PC 0x1229C; V7 VCMPE PC 0xC5AA).
- If old deadline is earlier than the new deadline, the method keeps the existing record and returns without inserting the later request (V6 BPL PC 0x122A4 falls through the early-return block at 0x122A8–0x122B0; V7 BPL PC 0xC5B2 enters 0xC5B4–0xC5BC).
- If old deadline is equal to or later than the new deadline, it unlinks the old record and continues through the normal insertion path (V6 unlink starts at 0x122B4; V7 at 0xC5BE). The replacement therefore uses the earlier-or-equal new deadline.

If no matching callback/context record exists, the path validates the new deadline (NaN rejected by comparing the value to itself; ±infinity rejected by comparing its absolute value to +infinity), allocates a record with _x_mem_alloc_bucket(2), writes the callback at +0x0C and context at +0x10, and stores the double deadline at +0x04:
- V6 allocation PC 0x12300; fields at PCs 0x12304, 0x12308; deadline store PC 0x12310.
- V7 allocation PC 0xC5EC; fields at PCs 0xC5F2, 0xC5F4; deadline store PC 0xC5FA.

The linked list is sorted in ascending deadline order. The insertion scan compares the new deadline to each existing deadline and advances while the new value is greater than or equal to the current node:
- V6 VCMPE/BGE PCs 0x12330/0x12338.
- V7 VCMPE/BGE PCs 0xC60C/0xC614.
It inserts before the first later deadline or at the tail if none is later.

On a successful new/replacement insertion, the method calls kick_server:
- V6 BL PC 0x12358.
- V7 Thumb BL PC 0xC62A.
The behavior-3 branch that retains an already earlier matching record returns without performing this new insertion/kick path.

**Confirmed, paired ARMv6/ARMv7:** behavior value 3 deduplicates entries by callback function plus context, preserving the earliest outstanding deadline. A later request for the same pair does not postpone an already earlier callback; an earlier/equal request replaces the old node. New/replacement nodes are inserted in deadline order.

### remove_callback cancels a matching pair and kicks the render thread only when a record was removed

The explicit cancellation method searches using the same record fields +0x0C (callback) and +0x10 (context), unlinks a match, and frees it with _x_mem_dealloc_bucket(2):
- ARMv6 remove_callback extent [0x814E0,0x8157C); spinlock acquisition PC 0x81500; callback/context tests at PCs 0x81518/0x81528; unlink at 0x81534; deallocation at 0x81538.
- ARMv7 extent [0x5BF94,0x5BFF0); spinlock acquisition PC 0x5BFA8; callback/context tests at 0x5BFB2/0x5BFB8; unlink at 0x5BFBC; deallocation at 0x5BFC4.

If a node was actually removed, the method kicks the render server:
- V6 restores its frame and tail-branches at PC 0x81568 to kick_server@0x12398.
- V7 BL PC 0x5BFDC calls kick_server@0xC660.
If no matching record exists, it returns without that wake call.

### kick_server wakes the server thread when a queue change occurs off-thread

The add path and successful remove path converge on kick_server. In both slices it:
- Checks a one-byte in-progress guard and exits when the guard is already nonzero.
- Calls pthread_self and compares the current thread with the stored render-server thread ID; it does not send a wake message when already executing on that server thread.
- For an external caller, sets the guard, builds a Render::Message and sends it through mach_msg, then clears the guard.

Paired direct calls:
| Action | ARMv6 | ARMv7 |
|---|---:|---:|
| pthread_self | PC 0x123B8 | PC 0xC672 |
| Render::Message::init | PC 0x123FC | PC 0xC69A |
| mach_msg send | PC 0x1241C | PC 0xC6AC |

### server_thread pumps due callbacks and turns the next deadline into a Mach receive timeout

A complete direct BL/BLX scan of each QuartzCore __text slice found exactly one direct in-image caller of Render::Server::run_callbacks: Render::Server::server_thread.

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| server_thread extent | [0x81914,0x81BE0) | [0x5C25C,0x5C45C) |
| call run_callbacks | BL PC 0x81980 | Thumb BL PC 0x5C2AA |
| resolve port set | BL PC 0x8199C | Thumb BL PC 0x5C2BC |
| receive via mach_msg | BL PC 0x819B4 | Thumb BLX PC 0x5C2D4 |

run_callbacks does the following under the callback-list spinlock:
1. Gets current media time (_CACurrentMediaTime: V6 PC 0x127B0; V7 PC 0xC8FA).
2. Reads the head record's deadline and computes (deadline - currentMediaTime) * 1000.0; the binary64 multiplier is 1000.0. It converts the result to a signed integer millisecond value (VCVT.s32.f64).
3. If the result is positive, it leaves the record queued and returns that positive millisecond delay in r0.
4. If the result is zero/negative, it unlinks the due record, clears the list's spinlock before invoking the callback, passes max(deadline,currentMediaTime) as the callback's double argument and record+0x10 as context, frees the record, reacquires the list lock, and checks the next head. This repeats for all records already due.
5. If the queue becomes empty it returns zero. If the next head is in the future it returns its positive integer-millisecond delay.

The callback invocation and node cleanup are paired:
- V6 indirect callback BLX r3 PC 0x12820; _x_mem_dealloc_bucket(2,node) PC 0x1282C; list lock reacquisition PC 0x12834.
- V7 indirect callback BLX r3 PC 0xC952; _x_mem_dealloc_bucket(2,node) PC 0xC958; list lock reacquisition PC 0xC95E.
The callback is invoked after the list spinlock has been released, so it can safely re-enter add_callback.

server_thread uses run_callbacks' return value to configure its next Mach receive:
- With a nonzero future delay, it adds MACH_RCV_TIMEOUT (0x100) to MACH_RCV_MSG | MACH_RCV_LARGE (0x2 | 0x4) and passes the returned delay as the mach_msg timeout.
- With zero (no queued future callback), it omits MACH_RCV_TIMEOUT and blocks waiting for the next message without a timeout.
- The pinned iPhoneOS 4.3 usr/include/mach/message.h defines MACH_RCV_MSG=0x2, MACH_RCV_LARGE=0x4, MACH_RCV_TIMEOUT=0x100, and documents mach_msg_timeout_t in milliseconds.

Thus adding/removing a callback from another thread wakes the render thread through kick_server; the thread reruns run_callbacks and either drains due records or arms a timed Mach receive for the earliest queued deadline. If the queue is empty, the thread waits without a timeout. No per-callback CFRunLoopTimer is created by this queue mechanism.

### timer_callback samples the actual current media time and re-enters render_for_time

The registered callback does not forward the original scheduled deadline as the render time:
- V6 calls _CACurrentMediaTime at PC 0x12880, moves its result to the double argument, sets the timestamp pointer argument to NULL, restores the callback-context pointer as this, and tail-branches to Server::render_for_time at 0x1289C.
- V7 calls _CACurrentMediaTime at PC 0xC99E, sets the timestamp pointer to NULL, restores the callback-context pointer as this, and calls Server::render_for_time at PC 0xC9AA → 0xC9B0.

The previously established Server::render_for_time path dispatches primary virtual slot +0x0C on the same receiver. For an IOMFBServer-derived receiver this re-enters IOMFBServer::set_next_update, which may add a new generic callback through the base method or use the separate VSync-source coalescing path.

**Confirmed, paired ARMv6/ARMv7:** this closes the Render callback queue's normal re-arm/stop mechanism. Records are one-shot and removed before invocation; render_for_time may submit the next deadline. remove_callback cancels a queued callback/context pair and wakes the thread to recalculate. An empty queue yields an indefinite Mach receive wait. This queue is distinct from the IOMFB VSync CFRunLoopSource stored at +0xC4 and from the 100-year no-op CFRunLoopTimer sentinel in thread_body.

**Open:** the IOMFB-specific +0xD4 state field is still not semantically named; value 3 is observed but its enum/clear/reset lifecycle remains unresolved.

### IOMFBServer +0xD4 is a three-notification VSync countdown, not a boolean or enum flag — paired ARMv6/ARMv7 complete access census (2026-12-29)

A complete immediate-offset memory-access scan of both QuartzCore __text slices found the IOMFBServer-object +0xD4 accesses in the following methods. Other +0xD4 offsets in the image are stack/local or unrelated object accesses; these entries are the ones where the base register is proven to be the IOMFBServer this/callback context.

| State transition / access | ARMv6 | ARMv7 |
|---|---:|---:|
| IOMFBServer C2 initializes +0xD4 to zero | STR PC 0xB372C | STR.W PC 0x7F9D2 |
| add_vsync_source checks +0xD4 before enabling notifications after installing/obtaining the source | LDR PC 0x1FBB0 | LDR.W PC 0x1613C |
| set_next_update tests +0xD4 before enabling notifications | LDR PC 0x120F4 | LDR.W PC 0xC474 |
| set_next_update writes countdown value 3 after EnableVSyncNotifications | STR PC 0x12124 | STR.W PC 0xC48E |
| vsync_callback reads countdown | LDR PC 0x26FB0 | LDR.W PC 0x1AFC0 |
| vsync_callback decrements and stores countdown | STR PC 0x26FC8 | STR.W PC 0x1AFC8 |

#### Constructor initializes the countdown and separate deadline state

In IOMFBServer::IOMFBServer C2, r4 is the original this pointer (V6 PC 0xB3704 / V7 PC 0x7F9C2). The constructor:
- writes zero to this+0xD4 (V6 PC 0xB372C; V7 PC 0x7F9D2);
- initializes the saved binary64 deadline at this+0xCC/+0xD0 to positive infinity (low word zero, high word 0x7FF00000), via V6 stores at 0xB3734/0xB3738 and V7 at 0x7F9DA/0x7F9DE.
This distinguishes the +0xD4 countdown from the separate +0xCC/+0xD0 VSync deadline value.

#### set_next_update starts a three-notification window

The previously traced finite-earlier-deadline branch calls _IOMobileFramebufferEnableVSyncNotifications with the existing VSync callback and the IOMFBServer this pointer, then stores literal integer 3 at +0xD4:
- V6: API call PC 0x1211C; store 3 at PC 0x12124.
- V7: API call PC 0xC488; store 3 at PC 0xC48E.

The callback entry is registered by the IOMobileFramebuffer API with IOMFBServer as callback context. The callback also receives its IOMobileFramebuffer object in r0.

#### Each VSync callback consumes one count and disables notifications when it reaches zero

IOMFBServer::vsync_callback holds the same this+0x78 mutex used by the set_next_update coalescing path:
- V6 locks at PC 0x26FAC; V7 at 0x1AFBC.
- It loads this+0xD4 (V6 PC 0x26FB0; V7 PC 0x1AFC0).
- If the count is zero, it skips the decrement/disable block.
- If nonzero, it subtracts one and stores the result back to this+0xD4 (V6 SUB/CMP/STR PCs 0x26FC0/0x26FC4/0x26FC8; V7 SUBS/STR.W PCs 0x1AFC2/0x1AFC4/0x1AFC8).
- If the decremented result is still nonzero, it skips the disable call.
- If the decremented result becomes zero, it calls _IOMobileFramebufferDisableVSyncNotifications with the original callback framebuffer object from r5:
  - V6 BL PC 0x26FD4 → stub 0xDE1B8.
  - V7 Thumb BLX PC 0x1AFD0 → stub 0x9D9D0.
The pinned dyld indirect-symbol/stub table resolves these exact stubs to _IOMobileFramebufferDisableVSyncNotifications in both slices. It then unlocks this+0x78 (V6 PC 0x26FDC; V7 0x1AFD6) and continues its time calculation/render_for_time path.

The setter's +0xD4 zero test and value-3 store are therefore a countdown protocol:
- zero means no VSync-notification countdown is currently active;
- a qualifying earlier deadline enables VSync notifications and arms the count at 3;
- each delivered VSync callback decrements the count;
- the third callback changes it from 1 to 0 and disables VSync notifications through the IOMobileFramebuffer API.

add_vsync_source has a matching state check after creating/storing the CFRunLoopSource: if +0xD4 is zero it leaves notification delivery disabled; if nonzero it follows the enable-notification path. remove_vsync_source removes the CFRunLoopSource and disables notifications; the complete direct +0xD4 write census finds no +0xD4 reset there. The only direct writes to the IOMFBServer +0xD4 field in the two inspected __text slices are the constructor's zero initialization, set_next_update's store of 3, and vsync_callback's decrement/store.

**Confirmed, paired ARMv6/ARMv7:** IOMFBServer +0xD4 is a small VSync-notification countdown initialized to zero, armed with value 3 when VSync notifications are enabled for a qualifying update deadline, decremented once per VSync callback, and used to disable notifications when it reaches zero. It is not a boolean and the observed value 3 is a count, not an enum member. This describes the counter's lifecycle; it does not yet prove the higher-level policy reason for choosing a three-callback window or when a later render re-arms it.

**Open / next:** trace the conditional path from vsync_callback through render_for_time to the next set_next_update call, and establish exactly when the countdown is re-armed versus left at zero. Also inspect the IOMFBServer shutdown/destructor and add/remove-vsync source path for any indirect reset or callback-state edge; the immediate-offset census found no additional direct +0xD4 writes.


### VSync countdown re-arm is conditional on render_for_time reaching the normal scheduling dispatch — paired ARMv6/ARMv7 trace (2026-12-29)

The VSync callback reaches Server::render_for_time after the countdown decrement/optional DisableVSyncNotifications call:
- V6: BL PC 0x2706C → Server::render_for_time@0x1289C.
- V7: BL PC 0x1B03C → Server::render_for_time@0xC9B0.

Before its normal update-processing path, render_for_time tests bit 2 of the byte at this+0x70:
- V6: LDRB PC 0x128DC; LSR PC 0x128E0; ANDS #1 PC 0x128E4; BEQ PC 0x128E8.
- V7: LDRB.W PC 0xC9E4; LSRS PC 0xC9E8; ANDS #1 PC 0xC9EA; BEQ PC 0xC9EE.
When bit 2 is clear, the BEQ enters the normal render/update path. When bit 2 is set, the function instead calls an alternate helper (V6 BL PC 0x128F4; V7 BLX PC 0xC9F8) and branches directly to its epilogue (V6 B PC 0x128F8; V7 B PC 0xC9FC → 0xCFE0). That early path bypasses the normal scheduling dispatch through the receiver's primary vtable slot +0x0C.

On the normal scheduling path, render_for_time dispatches the primary slot +0x0C on the same server receiver:
- V6 loads [vptr+0x0C] at PC 0x13030 and calls it with BLX at PC 0x13050.
- V7 loads [vptr+0x0C] at PC 0xCF90 and calls it with BLX at PC 0xCFB2.
For an IOMFBServer-derived object this is IOMFBServer::set_next_update. If that path supplies a finite earlier deadline, set_next_update sees the already-decremented +0xD4 value zero and can call EnableVSyncNotifications and re-arm the countdown at 3.

The callback also resets the stored VSync deadline to positive infinity before entering render_for_time:
- V6: stores low word zero at this+0xCC (PC 0x27058) and high word 0x7FF00000 at this+0xD0 (PC 0x2705C), then calls render_for_time at 0x2706C.
- V7: stores low word zero at this+0xCC (PC 0x1B02E) and high word 0x7FF00000 at this+0xD0 (PC 0x1B032), then calls render_for_time at 0x1B03C.
This prepares the saved-deadline comparison for a new finite next-update request.

**Confirmed, paired ARMv6/ARMv7:** reaching the third VSync callback disables notifications and sets +0xD4 to zero. The callback then enters render_for_time and clears the previous deadline to +infinity. If render_for_time follows its normal path and reaches the +0x0C scheduling dispatch, IOMFBServer::set_next_update can re-enable notifications and set +0xD4 back to 3 when it receives a qualifying finite earlier deadline. If the +0x70 bit-2 early-exit path is taken, the scheduling dispatch is skipped and +0xD4 remains zero. The exact semantic name/owner of the +0x70 bit and any additional conditions on the normal scheduling path remain Open; this trace does not call the bit “paused” or “disabled”.


## WindowServer Server+0x70 bit 2 is the shutdown latch — paired ARMv6/ARMv7 access census (2026-12-29)

The byte at base WindowServer::Server + 0x70 is a flags byte. Its bit 2 is the shutdown latch used to make shutdown idempotent and to block further scheduled rendering.

### The writer is Server::shutdown

In both slices, Server::shutdown preserves the other flag bits, tests bit 2, and sets bit 2 if it was previously clear:

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Load byte [this+0x70] | LDRB PC 0xB602C, base r5=this | LDRB.W PC 0x80DB6, base r5=this |
| Shift right by 2 / test bit 2 | MOV LSR PC 0xB6030; ANDS #1 PC 0xB6034 | LSRS PC 0x80DBA; TST #1 PC 0x80DBC |
| If already set, skip the write | BNE PC 0xB6038 | BNE PC 0x80DC0 |
| Preserve byte and OR bit 2 | ORR r3,r2,#4 PC 0xB603C | ORR.W r3,r2,#4 PC 0x80DC2 |
| Store [this+0x70] | STRB PC 0xB6044, base r5=this | STRB.W PC 0x80DC8, base r5=this |

The initial value is preserved by ORing 0x04 into the original loaded byte. This is not a full-byte assignment and does not clear neighboring flags. The already-set branch prevents a second write and allows the shutdown path to proceed without repeating its one-time transition.

### The consumers use the same bit

- Server::render_for_time tests bit 2 before its normal +0x0C scheduling dispatch: V6 LDRB/MOV-LSR/ANDS/BEQ at PCs 0x128DC/0x128E0/0x128E4/0x128E8; V7 LDRB.W/LSRS/TST/BEQ at 0xC9E4/0xC9E8/0xC9EA/0xC9EE. Set means take the alternate helper/early epilogue path and do not dispatch the normal next-update virtual call.
- Server D0 checks the same byte and bit before its conditional shutdown path: V6 LDRB/TST/conditional branch at 0xB7310/0xB7314/0xB7318; V7 at 0x8172A/0x8172E/0x81732.
- Server D2 repeats the same guard: V6 0xB73FC/0xB7400/0xB7404; V7 0x817B6/0x817BA/0x817BE.
- Server::context_created reads the same byte but tests bit 0, not bit 2: V6 LDRB/TST at 0xB719C/0xB71A0; V7 at 0x81B6A/0x81B6E. It is therefore a different flag in the same byte.

### Neighboring blanked state is bit 1 and preserves the shutdown latch

Server::set_blanked reads the same byte and tests bit 1:
- V6: LDRB PC 0x1EBC0; MOV LSR #1 at 0x1EBC4; ANDS #1 at 0x1EBC8. If the requested bool differs, it clears mask 0x02 from the original byte (BIC at 0x1EBD8), inserts the new bool into bit 1 (ORR at 0x1EBDC), and stores the result at 0x1EBE0.
- V7: LDRB.W PC 0x15724; LSRS #1 at 0x15728; TST #1 at 0x1572A. Its update sequence clears mask 0x02 (BIC.W at 0x15734), inserts the shifted input in bit 1 (ORR.W at 0x15738), and stores at 0x1573C.

The update operates from the original loaded byte, masks only bit 1, and therefore preserves bit 2. This independently distinguishes the blanked flag from the shutdown latch.

### Exact-offset write/reader result

The paired immediate-offset scan for Server/IOMFBServer functions found:
- The only direct byte store to base Server+0x70 that sets bit 2 is Server::shutdown at V6 PC 0xB6044 / V7 PC 0x80DC8.
- Server::set_blanked is the other direct byte writer, but its read-modify-write changes only bit 1.
- render_for_time and both Server destructors read/test bit 2; context_created reads/tests bit 0.
- render_context_layer also has byte accesses at +0x70, but its base operand is SP (the function's stack frame), not the Server this pointer; those are not Server+0x70 field accesses.
- The complete immediate-offset access scan found no direct clear of bit 2 in either __text slice. Indirect/bulk aliases are not ruled out solely by this instruction-form scan.

**Confirmed, paired ARMv6/ARMv7:** Server+0x70 is a flags byte; bit 2 is set once by Server::shutdown, tested by render_for_time and both base destructors, and preserved by the independent bit-1 update in set_blanked. This identifies the previously unnamed render_for_time early-exit gate as the shutdown latch. It is not labelled “pause”, “blanked” or a renderer mode.

**Open:** establish the IOMFBServer-specific teardown order around this base shutdown latch, its VSync CFRunLoopSource at +0xC4, and the +0xD4 notification countdown. In particular, determine whether destructor or shutdown dispatches remove_vsync_source and whether any indirect cleanup path resets +0xD4.


## IOMFBServer shutdown removes VSync/hotplug sources before stopping its worker; destructors require shutdown — paired ARMv6/ARMv7 (2026-12-29)

Pinned image: QuartzCore universal Mach-O blob a8dc8391038b515d398331256134269caddb13e1, iPhoneOS 4.3 SDK revision f188cd4e635c290c8a041ce857981c3d1baebdc9. UUIDs V6 b23a609740f532a1aead857043161498, V7 ef9632c9781f3101916b65e9faae1579.

### Explicit shutdown call order

IOMFBServer::shutdown has the same ordered call sequence in both slices:

| Step | Operation | ARMv6 | ARMv7 |
|---:|---|---:|---:|
| 1 | Base Server::shutdown (sets the Server+0x70 bit-2 _shutdown_called latch) | ARM BL PC 0xB378C | Thumb BL PC 0x7FA16 |
| 2 | IOMFBServer::remove_vsync_source | ARM BL PC 0xB3794 | Thumb BL PC 0x7FA20 |
| 3 | IOMFBServer::remove_hotplug_source | ARM BL PC 0xB379C | Thumb BL PC 0x7FA26 |
| 4 | Lock the worker mutex at this+0x78 | _pthread_mutex_lock PC 0xB37A4 | _pthread_mutex_lock PC 0x7FA2C |
| 5 | If the worker/run-loop pointer at this+0x74 is non-null, call _CFRunLoopStop(this+0xC0) | PC 0xB37BC | PC 0x7FA38 |
| 6 | Wait on condition this+0xA4 using mutex this+0x78 while this+0xC0 remains non-null | _pthread_cond_wait PC 0xB37CC; loop test 0xB37D0/0xB37D4/0xB37D8 | _pthread_cond_wait PC 0x7FA44; loop test 0x7FA48/0x7FA4C/0x7FA4E |
| 7 | Unlock mutex | PC 0xB37E0 | PC 0x7FA52 |

Thus source removal is not a destructor side effect: it is an explicit step after the base shutdown latch has been set and before the worker thread is stopped/waited.

### remove_vsync_source owns the +0xC4 source removal and clear

IOMFBServer::remove_vsync_source first reads this+0xC4 and returns if null:
- V6 LDR PC 0x1B7C8, null branch 0x1B7D4.
- V7 LDR.W PC 0x13468, null branch 0x1346E.

When a source exists, it:
1. Uses the display/framebuffer at this+0x34 and its virtual method slot +0x1C to obtain the framebuffer object; if available, it calls _IOMobileFramebufferDisableVSyncNotifications (V6 PC 0x1B800; V7 PC 0x13482).
2. Loads the run loop at this+0xC0 and the source at this+0xC4, then calls _CFRunLoopRemoveSource (V6 PC 0x1B818; V7 PC 0x13496).
3. Stores zero to this+0xC4 (V6 STR PC 0x1B820; V7 STR.W PC 0x1349C).

The function has no access to this+0xD4; it removes and clears the CFRunLoopSource pointer but does not reset the separate three-notification counter.

### add_vsync_source and add_runloop_source establish the matching ownership path

IOMFBServer::add_vsync_source:
- Checks this+0xC4 first and returns if a source is already installed (V6 LDR/CMP/branch at 0x1FB84/0x1FB8C/0x1FB90; V7 LDR.W/CBNZ at 0x16124/0x1612A).
- Uses Display::benchmark_mode as an early gate (V6 call PC 0x1FB98; V7 0x1612E).
- Obtains the source through _IOMobileFramebufferGetVSyncRunLoopSource (V6 PC 0x1FBF0; V7 0x1615E), stores the returned pointer at this+0xC4 (V6 PC 0x1FBF8; V7 0x16164), and sends the non-null source to add_runloop_source (V6 PC 0x1FBAC; V7 0x16138).
- Reads the independent countdown this+0xD4 only as a guard before _IOMobileFramebufferEnableVSyncNotifications (V6 load/call PCs 0x1FBB0/0x1FBD8; V7 0x1613C/0x16150). There is no +0xD4 store in this method.

IOMFBServer::add_runloop_source(CFRunLoopSource*):
- Locks this+0x78 (V6 PC 0x1FC28; V7 0x1618A).
- If the thread marker this+0x74 is not initialized, calls _x_thread_create (V6 PC 0x1FC44; V7 0x16198).
- Waits on condition this+0xA4 while the worker has not published this+0xC0 (V6 _pthread_cond_wait PC 0x1FC58; V7 0x161A6).
- Calls _CFRunLoopAddSource with the run loop from this+0xC0 and the supplied source (V6 PC 0x1FC78; V7 0x161BC), then unlocks this+0x78 (V6 PC 0x1FC80; V7 0x161C2).

The exact CFRunLoop mode literal is left unnamed here; this trace does not need a guessed mode string to establish source ownership and ordering.

### Destructors do not remove sources; base destructor asserts shutdown was called

IOMFBServer D2 only destroys synchronization primitives and chains to base Server D2:
- V6 _pthread_mutex_destroy(this+0x78) PC 0xB346C; _pthread_cond_destroy(this+0xA4) PC 0xB3474; base Server::D2 call PC 0xB347C.
- V7 mutex destroy PC 0x7F7D2; condition destroy 0x7F7DA; base Server::D2 call 0x7F7E0.

D1 is a thunk to D2 (V6 branch at 0xB3488; V7 BL at 0x7F7F0). D0 independently destroys the same mutex/condition, calls base Server::D2, and frees the 0xD8-byte allocation:
- V6 PCs 0xB35D4, 0xB35DC, 0xB35E4, _x_mem_dealloc_size 0xB35F0.
- V7 PCs 0x7F8FA, 0x7F902, 0x7F908, _x_mem_dealloc_size 0x7F910.

No IOMFBServer D0/D1/D2 body calls remove_vsync_source, remove_hotplug_source, _CFRunLoopRemoveSource, or _IOMobileFramebufferDisableVSyncNotifications. Source shutdown therefore has to occur through the explicit IOMFBServer::shutdown method before destruction.

The base Server::D2 (and D0) destructor independently checks this+0x70 bit 2 and calls ___assert_rtn if the bit is clear. The assert strings in both slices identify the violated invariant:
- V6: ~Server at cstring 0xE39FC, source file windowserver-server.cpp at 0xE39D0, expression _shutdown_called at 0xE39E8, line 123 (MOV r2,#0x7B at PC 0xB741C; assert call PC 0xB7424).
- V7: ~Server at 0xA4EBC, file windowserver-server.cpp at 0xA4E54, expression _shutdown_called at 0xA4E6C, line 123 (MOVS r2,#0x7B at PC 0x817CE; assert call PC 0x817D0). The Thumb ADD-PC instructions at 0x817C8/0x817CA/0x817CC resolve the three LDR-literal offsets at 0x817C0/0x817C2/0x817C6 to these exact cstrings.

**Confirmed, paired ARMv6/ARMv7:** the native lifecycle is explicitly Server::shutdown → remove_vsync_source → remove_hotplug_source → stop/wait for the worker run loop → later destructor. The destructor is not a fallback source-removal path; base Server::~Server asserts _shutdown_called if shutdown was not done.

### Teardown does not reset IOMFBServer +0xD4

A fresh full immediate-offset scan of both __text slices for +0xD4 references, classified by owning function and the this/base register, reconfirms the direct IOMFBServer state accesses:
- V6 constructor initializes zero at 0xB372C; set_next_update reads at 0x120F4 and stores 3 at 0x12124; add_vsync_source reads at 0x1FBB0; vsync_callback reads/decrements/stores at 0x26FB0/0x26FC8.
- V7 constructor initializes zero at 0x7F9D2; set_next_update reads/stores at 0xC474/0xC48E; add_vsync_source reads at 0x1613C; vsync_callback reads/decrements/stores at 0x1AFC0/0x1AFC8.
- Neither IOMFBServer::shutdown, D0/D1/D2, remove_vsync_source, remove_hotplug_source, nor add_runloop_source contains a direct this+0xD4 access in either slice.
- The disable API in remove_vsync_source receives the framebuffer object, not a pointer to the countdown. Its adjacent this+0xC4 store is the source-pointer clear, not a counter reset.

**Confirmed, paired ARMv6/ARMv7:** shutdown disables notifications, removes the CFRunLoopSource at +0xC4, and clears +0xC4; the +0xD4 countdown is not reset by any identified direct teardown path. After shutdown the base Server bit-2 latch blocks the normal render/re-arm dispatch, and source removal disables VSync notification delivery. Indirect effects inside the external IOMobileFramebuffer implementation remain outside the binary path proved here.

**Open / next:** trace IOMFBServer::thread_body to verify exactly where the worker publishes and clears this+0xC0, signals this+0xA4, and exits after _CFRunLoopStop; then inspect source retain/release ownership around CFRunLoopAddSource/CFRunLoopRemoveSource. Keep any external device-side VSync cancellation semantics Open unless the pinned API binary/header proves them.


### IOMFBServer::thread_body publishes and clears the worker CFRunLoop under the condition mutex — paired ARMv6/ARMv7 (2026-12-29)

Exact function extents in the pinned QuartzCore image:
- ARMv6: IOMFBServer::thread_body [0xB34A0,0xB35B4).
- ARMv7: IOMFBServer::thread_body [0x7F804,0x7F8E8).

The worker has a two-phase publication/teardown protocol, both under IOMFBServer mutex this+0x78, with condition variable this+0xA4:

| Phase | Operation | ARMv6 | ARMv7 |
|---|---|---:|---:|
| Entry | Set pthread name | call PC 0xB34C4 | 0x7F81C |
| Entry | Set Render::Server thread priority | call PC 0xB34CC | 0x7F824 |
| Publish | Lock this+0x78 | 0xB34D4 | 0x7F82A |
| Publish | CFRunLoopGetCurrent | 0xB34D8 | 0x7F82E |
| Publish | Store returned run loop to this+0xC0 | STR PC 0xB34E0 | STR.W PC 0x7F838 |
| Publish | Create the far-future run-loop timer sentinel | CFRunLoopTimerCreate PC 0xB3520 | 0x7F86C |
| Publish | Add sentinel timer to this+0xC0 | CFRunLoopAddTimer PC 0xB3540 | 0x7F884 |
| Publish | Signal this+0xA4 | pthread_cond_signal PC 0xB3548 | 0x7F88A |
| Publish | Unlock this+0x78 | 0xB3550 | 0x7F890 |
| Run | Enter CFRunLoopRun | PC 0xB3554 | 0x7F894 |
| Exit | Re-lock this+0x78 after CFRunLoopRun returns | 0xB355C | 0x7F89A |
| Exit | Remove sentinel timer from the run loop | CFRunLoopRemoveTimer PC 0xB356C | 0x7F8A6 |
| Exit | CFRelease sentinel timer | PC 0xB3574 | 0x7F8AC |
| Unpublish | Clear this+0xC0 | STR PC 0xB357C | STR.W PC 0x7F8B2 |
| Unpublish | Clear this+0x74 | STR PC 0xB3580 | STR.W PC 0x7F8B6 |
| Unpublish | Signal this+0xA4 | pthread_cond_signal PC 0xB3584 | 0x7F8BA |
| Unpublish | Unlock this+0x78 | PC 0xB358C | 0x7F8C0 |

The initial publication stores the CFRunLoop pointer before signalling the condition variable. This is the event awaited by IOMFBServer::add_runloop_source: after waking, it can read the now-non-null this+0xC0 and call CFRunLoopAddSource for the VSync/hotplug source.

The exit side performs the reverse ordering: CFRunLoopRun returns after the shutdown path requests CFRunLoopStop; the worker removes/releases its sentinel timer, clears both the run-loop pointer (+0xC0) and worker marker (+0x74), and only then signals the condition variable. IOMFBServer::shutdown waits under the same mutex/condition pair until +0xC0 is null, so the signal after the clear releases the shutdown waiter.

The worker's sentinel is the previously traced far-future/no-op CFRunLoopTimer. Its presence keeps the thread's CFRunLoop alive while waiting for sources; it is removed and released after the stop request has made CFRunLoopRun return.

**Confirmed, paired ARMv6/ARMv7:** +0xC0 is the published current CFRunLoop pointer; +0x74 is the worker marker; +0x78 is their synchronization mutex; +0xA4 is the condition variable used both by add_runloop_source and shutdown. The worker publishes +0xC0 before its first signal and clears +0xC0/+0x74 before its exit signal. This closes the worker-side half of the source registration/shutdown wait protocol.

The thread_body function does not access the IOMFBServer VSync countdown at +0xD4. It does not own the VSync-source pointer at +0xC4 beyond allowing the run loop to host it.

**Open / next:** determine source ownership around CFRunLoopAddSource and CFRunLoopRemoveSource: check the pinned CoreFoundation API/header or implementation evidence for whether the run loop retains/releases the source, and compare with any explicit CFRetain/CFRelease in the QuartzCore callers. Do not assign ownership semantics from naming alone.


## CoreFoundation CFRunLoop source collections retain CFRunLoopSource values — pinned iOS 4.3 implementation, paired ARMv6/ARMv7 (2026-12-29)

Pinned CoreFoundation binary:
- SDK archive revision: EachAndOther/Legacy-iOS-SDKs@f188cd4e635c290c8a041ce857981c3d1baebdc9
- Mach-O blob SHA-1: c231496fc08ca04e4d22554a1e44ecfbdf22f08c
- ARMv6 is the first Thumb slice; ARMv7 is the second Thumb slice. Both were decoded as Thumb code.
Pinned header:
- CoreFoundation.framework/Headers/CFSet.h, blob SHA-1 3d7767a781295baa2cde98e66a442effb3acd16b.

### CFRunLoopAddSource passes kCFTypeSetCallBacks to the source collections

The callback-table pointer is resolved from the actual PC-relative instructions and __nl_symbol_ptr, not inferred from an external API contract:

| Slice | Literal load / PC-relative calculation | __nl_symbol_ptr cell | Cell value → callback table |
|---|---|---:|---:|
| ARMv6 | LDR literal at 0x1DFEC (literal slot 0x1E0A4, value 0xCD29A), then ADD r2,PC at 0x1DFF2 (PC 0x1DFF6) | 0xEB290 | 0x00105CE4 |
| ARMv7 | LDR literal at 0x1D24E (literal slot 0x1D304, value 0xC9032), then ADD r2,PC at 0x1D252 (PC 0x1D256) | 0xE6288 | 0x00100C74 |

The two callback table objects are in __DATA,__const:
- V6 kCFTypeSetCallBacks at 0x105CE4: version 0, retain callback pointer 0x7BDBB, release callback pointer 0x7BD8B, then copyDescription/equal/hash callbacks.
- V7 at 0x100C74: version 0, retain callback pointer 0x78F8D, release callback pointer 0x78F61, then copyDescription/equal/hash callbacks.

The pointer is loaded into r2 immediately before CFSetCreateMutable:
- V6 first source-set creation: BL at 0x1DFFE; the result is stored at the current run-loop mode +0x3C. A second set is created at 0x1E00A and stored at +0x40.
- V7 first source-set creation: BL at 0x1D25E; result stored at mode +0x3C. Second set: BL at 0x1D26A; result stored at +0x40.

The original CFRunLoopSourceRef is preserved from the public CFRunLoopAddSource source argument:
- V6 entry moves r1 to r4 at PC 0x1DED6.
- V7 entry moves r1 to r4 at PC 0x1D13A.

The function then passes that same r4 source value to CFSetAddValue for both collections:
- V6: first set +0x3C, BL PC 0x1E03E; second set +0x40, BL PC 0x1E048.
- V7: first set +0x3C, BL PC 0x1D29E; second set +0x40, BL PC 0x1D2A8.

This ties the callback table to the collections which actually receive the source object. It is not merely a different CFSet used for unrelated run-loop state.

### The callback table's retain/release entries call CFRetain and CFRelease

The CFSet.h definition of CFSetCallBacks explicitly states:
- retain adds a retain for the set on each value as it is put into the set.
- release removes the retain previously added for the set when a value is removed.
- kCFTypeSetCallBacks is the predefined callback structure for sets whose values are CFTypes.
- CFSetCreateMutable copies and uses the supplied CFSetCallBacks structure; a null retain/release callback would mean no set-owned retain/release.

The implementation of the callback functions in the same pinned binary confirms the actual operations:

| Callback | ARMv6 body / call | ARMv7 body / call |
|---|---|---|
| ___CFTypeCollectionRetain | body 0x7BDBA; _CFRetain BL PC 0x7BDC4 | body 0x78F8C; _CFRetain BL PC 0x78F96 |
| ___CFTypeCollectionRelease | body 0x7BD8A; _CFRelease BL PC 0x7BD94 | body 0x78F60; _CFRelease BL PC 0x78F6A |

**Confirmed, paired ARMv6/ARMv7:** inserting the VSync/hotplug CFRunLoopSource into the run-loop's two internal source CFSet collections causes those collections to retain it using _CFRetain. Removing it from those collections causes the corresponding set release callbacks to call _CFRelease. Thus CFRunLoop owns set-managed references while the source is registered; CFRunLoopAddSource does not need an explicit direct _CFRetain call in its own body to provide that ownership.

### CFRunLoopRemoveSource uses a separate temporary retain while removing

CFRunLoopRemoveSource preserves the source argument in r5 and brackets the collection-removal operation with a temporary retain/release:
- V6 saves source argument from r1 to r5 at PC 0x1FA42; moves it to r0 and calls _CFRetain at PC 0x1FA88; removes it from the two mode collections via _CFSetRemoveValue at PCs 0x1FA98 and 0x1FAA2; then moves the same saved source to r0 and calls _CFRelease at PC 0x1FB0A.
- V7 saves source argument from r1 to r5 at PC 0x1EA76; moves it to r0 and calls _CFRetain at PC 0x1EAC0; removes it from the two collections via _CFSetRemoveValue at PCs 0x1EAD2 and 0x1EADA; then calls _CFRelease on the saved source at PC 0x1EB3C.

This temporary retain is distinct from the collection's own retain: it protects the source while the collection entries are removed and their release callbacks run.

### QuartzCore does not add a separate explicit retain/release around its VSync source field

In the previously traced QuartzCore IOMFBServer callsites:
- add_vsync_source obtains _IOMobileFramebufferGetVSyncRunLoopSource, stores the returned pointer at this+0xC4, then passes it through add_runloop_source → CFRunLoopAddSource. There is no direct CFRetain/CFRelease in these functions.
- remove_vsync_source disables VSync notifications, calls CFRunLoopRemoveSource(this+0xC0,this+0xC4), and clears this+0xC4. There is no additional direct CFRetain/CFRelease around the field clear.

**Confirmed, paired ARMv6/ARMv7:** the run loop's internal CFSet collections provide the registered source's retain/release ownership. QuartzCore relies on this CFRunLoop registration/removal behavior and does not add an explicit CFRetain/CFRelease at its +0xC4 field callsites.

**Open:** this does not establish whether _IOMobileFramebufferGetVSyncRunLoopSource returns a borrowed reference or an independently owned (+1) reference. The QuartzCore callsites show no balancing CFRelease for a separate returned ownership. Resolve the return convention from the pinned IOMobileFramebuffer binary/header/API evidence before assigning ownership to the +0xC4 storage itself.
