# EventText CommonWindow resource lookup — 2026-12-30

## Exact cache key from EventText::createTexture

The embedded texture stored at EventText +0x38 is requested through the Manager texture cache with the exact key **`window_serihu.png`** (17 ASCII bytes).

| ARM slice | EventText::createTexture | PC-relative literal load | Computed cstring VA | Manager::getTexture |
|---|---:|---:|---:|---:|
| ARMv7 | 0x8296C | LDR 0x829C4; ADD 0x829D0 | 0xF6414 | BL 0x829F4 |
| ARMv6 | 0x8423C | LDR 0x84294; ADD 0x842A0 | 0xF8414 | BL 0x842C4 |

The instruction after the ADD uses the computed cstring as the source for `std::string(char const*, allocator const&)`; the resulting string is passed to `Manager::getTexture(std::string const&)`. The immediate `#8` observed in the surrounding ARM sequence is the saved SjLj unwind state, **not** the string length. Corrected PC+8 arithmetic places both addresses inside `__cstring` at the matching text `window_serihu.png`.

After the cache lookup, EventText stores the returned shared texture at +0x38. `drawRight()` uses the CommonWindow texture for its right-side content, including the page-indicator subregion at y=139/140 selected by EventText +0x18C.

## Manager cache path

- ARMv7 Manager::getTexture: 0xDF3B4.
- ARMv6 Manager::getTexture: 0xE1190.
- The method looks up the supplied string in Manager's unordered texture map at Manager +0x7C and retrieves the stored shared_ptr; it is a cache lookup, not a path-construction operation.
- The corresponding Manager::loadTexture paths populate that same key map after calling the underlying `ipl::loadTexturePtr`. Do not infer a disk lookup from getTexture alone.

## Supplied game-resource archive check

The owner-provided resource repository `metastigma-translations/HillsAndRiversRemainFiles` contains the extracted application resource archive:

`Payload/国破れて山河.app/png.zip`

Its central directory contains 327 PNG entries, including the exact CommonWindow cache key `window_serihu.png` and a separate `freemap_page_icon.png` entry. The EventText texture is the former:

- `window_serihu.png`: 4,953 bytes, 128×128 Apple CgBI PNG; SHA-256 `1d6a264913c1e21c56bd9b7aff026a0b5a566955e5618feee9dab14869a0dad2`.
- `freemap_page_icon.png`: a distinct resource referenced by a separate Objective-C CFString path. It is not the key passed by EventText::createTexture and is not aliased to the CommonWindow atlas.

The earlier statement that neither file occurred in the supplied archive was incorrect. The archive had been checked by treating the ZIP as an ordinary flat asset listing without inspecting its nested entries. The exact CommonWindow PNG was extracted and its CgBI pixel data decoded for the SDL build.

## Native icon region and SDL integration

Paired ARMv6/ARMv7 `EventText::drawRight()` confirms the CommonWindow subregion and destination:

- atlas source: `(112,112,16,16)`;
- destination in the 480×320 native stage: `(332,139 + EventText[+0x18C],16,16)`;
- the +0x18C bit therefore moves the same icon one pixel vertically; it does not select a different frame.

The SDL renderer embeds the original atlas at build time through the standard-library CgBI converter and draws only this confirmed 16×16 source rectangle after the existing all-lines fade gate. `ipl::Texture::load()` stores the decoded image width/height in object fields +0x2C/+0x30 (ARMv7 trace), and `Texture::uv(CGRect)` divides logical source coordinates by those fields. For the 128×128 CommonWindow atlas the native `(112,112,16,16)` region therefore maps directly to pixel rect `(112,112,16,16)`. It does not substitute `freemap_page_icon.png` or invent artwork. `CommonWindow::drawLeftSentence()` is connected to SDL using six original atlas slices: `(88,64,40,32)→(272,172,40,32)`, `(88,32,8,32)→(312,172,124,32)`, `(88,0,40,32)→(436,172,40,32)`, `(8,0,32,112)→(4,204,32,112)`, `(40,0,8,112)→(36,204,408,112)`, `(48,0,32,112)→(444,204,32,112)`.

`CommonWindow::drawRightSentence()` is also connected using six original atlas slices: `(88,0,40,32)→(4,21,40,32)`, `(88,32,8,32)→(44,21,124,32)`, `(88,64,40,32)→(168,21,40,32)`, `(8,0,32,112)→(4,53,32,112)`, `(40,0,8,112)→(36,53,408,112)`, `(48,0,32,112)→(444,53,32,112)`. Both variants normalize through the original 128×128 atlas. `EventText::draw()` gates both variants on +0x16 and selects the left variant for +0x30==0 and right for +0x30==1; +0x16 is cleared by `show()` but has later writers in touchEnd/add/skip that the SDL host does not yet project. Right-side portrait destination is `(348,9,124,148)` and name center `(95,33)`; the host uses native positions but keeps the debug-font width estimate. Windows EventText strings are now rasterized into cached RGBA SDL textures through a GDI Arial 16px adapter; proportional measured widths replace UTF-8 byte counts for name centering and body-block centering, and the per-line +0x1C8 fade controls texture alpha. This is only a Windows presentation approximation of UIKit `systemFontOfSize:16`, not pixel-perfect iOS glyph/black-shadow/RGB parity. Non-Windows remains on the existing debug-text fallback. The SDL host now models +0x16: a new EventText show/context or appended EventData row clears suppression, pointer touchEnd sets it only at the last EventData row, and Game::skip sets it unconditionally. The nine-group native frame/lifecycle regression has passed; Windows/MSVC and Apple Foundation jobs passed, with Windows CTest 7/7 on HEAD `32fef845e86b05ed9fc319b7568204c5fed23972` (viewer artifact `18261194002`). The GDI-only rasterizer regression passed as part of Windows CTest 7/7 on HEAD `76656a1a222300ff28ee694f9a4cc6ece71d4809` (artifact `18260821161`).

