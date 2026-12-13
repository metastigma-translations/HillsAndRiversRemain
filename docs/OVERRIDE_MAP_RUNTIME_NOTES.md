# Portable map-fill override runtime — implementation boundary

Last updated: 2026-12-13

## Confirmed native command and state owner

`Script::mapFillScript(std::string const&)` is Script opcode 25:
- ARMv7 handler entry: `0x6E48C`.
- Command bytes `+2` and `+3` are read as unsigned bytes and passed unchanged to `Scene::Game::mapFill(int,int)`.
- ARMv7 callee: `0x2A9F0`; paired ARMv6 callee: `0x2B908`.
- The handler returns zero synchronously. It does not set a wait state or mutate BASE_DATA.

The state owner is the `OverrideMapChip` vector at Game `+0xA3E0`. Each native record is 40 bytes:
- `+0x00`: two int32 key values;
- `+0x08`: source CGRect (x, y, width, height);
- `+0x18`: destination CGRect (x, y, width, height).

The native constructor `Scene::OverrideMapChip` copies these three components. `Scene::Game::drawOverrideMap()` at ARMv7 `0x20124` iterates the vector, uses the source rectangle for `Texture::uv()`, and draws the destination rectangle with the map-overlay texture at Game `+0x53AC`.

## Bounded mapFill scenario behavior

The selector is Game `+0xA7E0`, and the two command bytes are the numeric key pair:

| Selector | Native effect |
|---:|---|
| 20 or 36 | Find the first matching key pair and erase that chip; missing key is a no-op. |
| 30 | Toggle a matching key: erase if present; otherwise insert a predefined chip only for (3,1), (3,7), (1,4), or (5,4). |
| 39 | Clear the entire OverrideMapChip vector. |
| Other | No mutation. |

For selector 30 the source and destination CGRect values are:

| Key | Source CGRect | Destination CGRect |
|---|---|---|
| (3,1) | (16,176,96,320) | (736,352,96,320) |
| (3,7) | (144,208,96,288) | (736,960,96,288) |
| (1,4) | (288,224,192,64) | (448,768,192,64) |
| (5,4) | (288,352,160,64) | (960,768,160,64) |

These values and all four key-to-rectangle pairings match in ARMv6 and ARMv7.

## Explicit scope boundary for the portable owner

This task implements the mapFill-owned overlay records as portable presentation state; it does not implement a renderer or texture upload. The operation must remain separate from:
- opcode 27 `mapWriteScript` / `Scene::Game::mapReWrite`, which also updates a separate pair-keyed texture map at Game `+0x5110`;
- BASE_DATA type/owner/neighbor/passability state;
- actual map drawing and overlay texture selection.

The outer Game suspend adapter currently preserves two OverrideMap key streams as signed coordinate pairs. This mapFill implementation must not claim complete suspend restoration of all overlay rectangles or the separate texture map. Keep that restore/integration boundary open until the corresponding owners are connected.

## Implementation target

Add a platform-neutral `OverrideMapRuntime` that owns the 40-byte-chip logical records and reproduces the four selector cases above. Add a Script opcode-25 host that reads the two unsigned command bytes, validates cursor/length, applies the operation synchronously, and returns zero for ScriptFunc's common cursor postamble. Preserve the vector across the existing portable GameEngine snapshot copy/restore. Do not merge opcode 27 into this task.
