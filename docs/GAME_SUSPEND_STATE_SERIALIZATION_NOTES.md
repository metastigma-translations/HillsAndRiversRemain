# Suspend-save serialization of STATE_DATA and Hold timers

This note answers whether an active Hold effect survives the game's suspend-save / suspend-load path. The result is confirmed in both ARMv7 and ARMv6 slices.

## Result

**Yes.** The active Hold timer is serialized and restored as part of each faction's full `STATE_DATA` record.

The Hold value is `STATE_DATA +0x3C[4]`. The entire ten-element integer array beginning at `STATE_DATA +0x3C` is written into the suspend payload and copied back during suspend load. There is no special-case reset of this array in the restoration path. Therefore an in-progress Hold effect resumes with its saved remaining counter, rather than restarting at 450/600/750 or being cleared.

## Save path

`Scene::Game::suspendSave(bool)` walks the four `STATE_DATA` records beginning at `Game +0x5450`. The current-record pointer advances by 172 bytes (`0xAC`) per iteration, covering all four records.

For each record, the serializer appends:
- five leading scalar fields (at record offsets +4, +8, +12, +16, +20);
- the five-int array at +0x28;
- the ten-int array at +0x3C;
- the eight-int array at +0x64;
- the ten-int array at +0x84.

The Hold counter is element 4 of the ten-int array at +0x3C, so it is included in the serialized sequence. This is a whole-array copy, not a reconstruction from item inventory or a derived duration.

| ARM slice | Function / key instruction |
|---|---:|
| ARMv7 | `suspendSave()` entry `0x2BBAC`; source pointer for `STATE_DATA +0x3C` at `0x2C154–0x2C160`; next-record stride `0xAC` at `0x2C190` |
| ARMv6 | `suspendSave()` entry `0x2CAEC`; source pointer for `STATE_DATA +0x3C` at `0x2D094–0x2D0A0`; next-record stride `0xAC` at `0x2D0CC` |

The iteration begins from `Game +0x5450` and uses an end pointer four records later, so the four faction states are included.

## Load path

`Scene::Game::suspendLoad()` rebuilds the four `STATE_DATA` records after the game state is initialized. It reads the saved ten-int block and copies it into the target record at +0x3C. The target record pointer advances by the same 172-byte stride, and the loop ends at `Game +0x5700` (the address immediately after the four-record state array).

| ARM slice | Function / key instruction |
|---|---:|
| ARMv7 | `suspendLoad()` entry `0x389E8`; destination `STATE_DATA +0x3C` at `0x38E00–0x38E1C`; record stride `0xAC` at `0x38EB8` |
| ARMv6 | `suspendLoad()` entry `0x39BB8`; destination `STATE_DATA +0x3C` at `0x39FD0–0x39FEC`; matching loop is in the same four-record restore block |

Consequently, the exact remaining Hold count is restored before normal gameplay updates resume. As established in `docs/GAME_HOLD_ITEM_LIFECYCLE_NOTES.md`, the counter only ticks on eligible process-9 update passes; time while the game is suspended does not consume those update passes.

## Important distinction: compact StorySlot snapshot

`Scene::Game::createSaveData()` / `loadSaveData()` are separate compact StorySlot helpers. Their 72-byte copy concerns a selected faction's smaller subset of state fields; it is not the full suspend payload described above. Do not use the compact helper's omission of the `+0x3C` timer array to conclude that suspend-save drops Hold. The full `suspendSave()` / `suspendLoad()` path demonstrably includes and restores it.

## Scope

This proves persistence through the native suspend-save / resume mechanism. It does not by itself establish behavior of any external/manual save format not routed through these functions, nor does it test a live device session. The matching serialization and restoration control flow is statically confirmed in both executable slices.
