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

## Supplied archive check

The exact supplied `Hills and Rivers Remain.zip` was inspected (337 non-directory entries). It contains neither:

- `window_serihu.png`
- `freemap_page_icon.png`

The second name is a **separate** Objective-C CFString reference used by the Free resource loader and ExplainItem's direct Texture-load path. It is not the key passed by EventText::createTexture to Manager::getTexture. Do not conflate the two references and do not alias one name to the other.

The archive does contain the original `English.lproj/skip_button.png` and `English.lproj/log_button.png`, already embedded for the SDL viewer. There is no confirmed page-icon/Window atlas bitmap in this archive.

## Implementation boundary

The key and both architecture call paths are confirmed, but the texture asset is absent from the delivered archive. The viewer therefore keeps the textual page counter and does not fabricate a sprite or CommonWindow texture. A different legitimate resource bundle would be needed to reproduce this subregion.

