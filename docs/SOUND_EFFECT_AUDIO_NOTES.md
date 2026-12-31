# Native SoundEffect WAV loading and playback

## Confirmed native ordering

The original ARMv7 Manager::loadSe function at 0xE07E4 constructs a
30-entry boost::array<std::string, 30> from PC-relative string literals and
appends one ipl::SoundEffect per entry to the manager collection. The
constructor sequence and literal targets establish the zero-based array order:

| Manager index | Loose file |
|---:|---|
| 0–20 | se_01.wav–se_21.wav |
| 21 | se_22_1.wav |
| 22 | se_22_2.wav |
| 23–28 | se_23.wav–se_28.wav |
| 29 | se_picker.wav |

Manager::playSe(int) indexes that vector by index × 8, assigns the configured
SE volume from CommonConfig, and calls SoundEffect::play(false). The native
manager method does not perform an index-range check. Script opcode 32 has its
own selector jump table; selector numbers are not file indexes. The exact
35-entry selector-to-manager-index mapping is recorded in
core/resources/native_sound_effect_catalog.hpp and tested independently.

The Script mapping is:
- selectors 0–1 → indexes 0–1;
- selectors 2–3 → 2; 4 → 3; 5 → 4; 6–7 → 5;
- selectors 8 → 6; 9 → 7; 10–11 → 8; 12–13 → 9;
- selectors 14–15 → 10; 16 → 11; 17 → 12; 18 → 13;
- selectors 19–20 → 14; 21 → 15; 22–23 → 16;
- selector 24 → 17; 25–26 → 18; 27–28 → 20;
- selector 29 → 23; 30 → 24; 31 → 25; 32 → 19;
- selector 33 → 21; selector 34 → 22.

## SDL3 runtime integration

The SDL3 host resolves a manager index through the confirmed table, then
loads the corresponding WAV directly from
<game-resource-root>/<filename> using SDL_LoadWAV. It caches decoded PCM
and creates a separate SDL audio stream for each active one-shot, allowing
independent effects to mix. The active stream list is bounded to prevent an
event burst from growing without limit.

The resource root is the same directory used for freemap.dat and the
neighbouring game resources (by default, the EXE directory). No subdirectory
search or repository-storage archive access is performed. Audio initialization
is optional: if the OS has no usable playback device, event execution and
battle settlement continue without sound.

The battle-capture Sound(4) request is Manager index 4, therefore se_05.wav;
the previous temporary Windows MessageBeep has been removed. ItemDrop's
returned SoundEffect index is also sent to the same playback host.

## Remaining audio fidelity work

- The Windows settings preference read/write path and settings UI that update
  the native shared volume are not connected yet; the current value is the
  recovered native constructor default of 0.5.
- The AAC/M4A decoder's compatibility with the ten original tracks, actual
  output-device playback and exact loop boundary still require a Windows
  run using the complete original loose app directory. The Actions smoke test
  compiles on both architectures but runs only when the optional companion
  repository token is configured.


## Native BGM track order

Original ARMv7 Manager::playBgm (0xE0434) initializes a ten-entry array of
basenames and passes the selected basename plus the ".m4a" suffix to
ipl::BackGroundMusic. The native index order is:
0 title.m4a, 1 menu.m4a, 2 scenario.m4a, 3 game.m4a, 4 chance.m4a,
5 pinch.m4a, 6 sorrow.m4a, 7 boss.m4a, 8 new_game.m4a,
9 add_scenario.m4a. Index values outside 0..9 are rejected by the port.

The ten-name table is recorded in
core/resources/native_background_music_catalog.hpp and covered by the
native sound catalog test. Windows .m4a decoding/looping remains the next
implementation stage.


## Native BGM playback — Windows

Manager::playBgm's ten-entry filename order is implemented in
core/resources/native_background_music_catalog.hpp. Windows playback uses
the Media Foundation Source Reader to decode the requested loose .m4a file
to interleaved 16-bit PCM. The PCM is streamed through a dedicated SDL3
audio stream, with its queue replenished in the main game loop from the
cached decoded track. This implements the native play(true) repeat behavior
without blocking script progression on decoder/device errors.

Script opcode31 starts the mapped BGM track; opcode30 retains the native
signed byte +1 == 1 condition and starts the requested track without
inventing a fade envelope; opcode33 stops playback. Files are read directly
from the game resource root beside the EXE. This implementation has no
ZIP/archive access and no subdirectory probing.

The recovered CommonConfig shared 0.5 gain is applied to the BGM stream,
matching the SE stream. Original file decoding, output-device playback and
loop-boundary parity still require verification using the original loose
.m4a assets. Non-Windows SDL builds retain a nonfatal unsupported M4A status.


## CommonConfig shared audio volume

ARMv7 CommonConfig's constructor at 0xD30E0 writes IEEE-754 0x3F000000
(0.5f) to the first float field, before the three boolean fields at offsets
+4..+6. Manager::playSe and Manager::playBgm both read that first float and
pass it to SoundEffect::setVolume / BackGroundMusic::setVolume. The Settings
bundle contains the sound volume UI and the app binary contains the
NSUserDefaults volume key accessors; the Windows port now uses the native
constructor default 0.5 until a Windows preference UI/store is connected.

Sdl3AudioHost applies this shared gain to each new SFX and BGM stream through
SDL_SetAudioStreamGain, and updates existing streams through
setNativeVolume(). The same value is used for effects and music; the port
does not invent separate SE/BGM sliders. Volume is clamped to 0..1, with
invalid non-finite values forced to silence. The Windows settings preference
load/save UI remains open.


## Loose audio playtest bundle and Windows decoder smoke test

The expanded-filesystem preparer now includes all 40 original top-level audio
files in its required runtime set: the ten Manager::playBgm M4A tracks and
the thirty Manager::loadSe WAV effects. It verifies the file_catalog.csv
inventory against the native filename tables and validates RIFF/WAVE and
ISO-BMFF ftyp signatures before writing the manifest.

For the companion repository storage representation only, m4a.zip and
wav.zip are additional source containers alongside dat/yas/png/English.
They are expanded into ordinary top-level loose audio files before the EXE
runs. They are never copied into the runtime folder and are never opened by
the game executable. Direct expanded-game mode copies the same forty loose
files and does not require or inspect any ZIP.

The Windows-only optional-resource CI smoke test now loads all thirty WAV
files through SDL_LoadWAV and decodes each of the ten M4A tracks through the
same Windows Media Foundation adapter used at runtime. It does not open an
audio playback device, so the test is suitable for the CI runner and verifies
the source audio can be decoded without claiming audible playback.


## PCM queue frame alignment

The looping BGM feeder rounds its maximum 64 KiB write size down to a whole
PCM block-alignment multiple, so multichannel formats do not split a sample
frame across adjacent SDL stream writes.


## Additional native root PNG assets

The current playtest bundle now stages seven root-level PNGs: cannon_001.png,
effect_001.png, effect_002.png, effect_003.png, effect_004.png,
base_flash.png and sound_seekbar.png. The latter four additions are ordinary
files in the expanded app tree and are checked against file_catalog.csv.
sound_seekbar.png is referenced by three native load/use paths including
Config::createTexture; Config::createSlider attaches that texture to the
Control::Slider object. The native slider geometry and event-seekbar drawing
are still separate renderer integration work. The PNG bytes are unpacked by
the pre-launch staging helper when the companion repo storage representation
is the input, but the EXE itself reads only the resulting loose files.

## Free Map viewer volume control

Press V to open the audio volume panel. Left/Down and Right/Up change the
shared native CommonConfig gain in 0.05 steps; Home/End set 0%/100%. The
slider accepts mouse click/drag and Escape/V closes the panel. Input is
captured while the panel is open so it cannot also trigger a map action. Its
screen geometry is derived from Config::createSlider's native
225,39,238x16 rectangle in 480x320 logical coordinates. Changes are applied
to existing and future SDL3 SFX/BGM streams immediately. Settings persistence
is not yet connected, and the visible bar/knob currently use SDL primitives:
the staged sound_seekbar.png atlas still needs its exact native slice/UV
rendering implementation.

## Persisting the shared audio volume

The Windows viewer loads and saves the CommonConfig shared volume through
SDL_GetPrefPath under the user's application preference directory. The
versioned audio-volume.ini is not a game resource and is not placed in the
game root. Keyboard changes save immediately; slider drags save once on
release/input cancellation. A missing or malformed file leaves the native
0.5 constructor default in place. Persistence is tested with isolated
temporary preference directories.


## Additional original root effect atlases

The four remaining standalone PNGs from the expanded app tree are now
checked in byte-for-byte and decoded by the same CgBI generator as the
existing YAS atlases. Their dimensions are:
- base_flash.png: 512x256 (eight visible icon cells in a 4x2 visual layout);
- effect_002.png: 512x256 (blue/green/yellow particle and impact artwork);
- effect_004.png: 512x256 (violet structure/particle artwork);
- sound_seekbar.png: 64x64 (thumb and two horizontal capsule states).

The sound seekbar regions are used by the Free Map audio panel. The other
three are embedded but are not submitted until their native selector and YAS
source-record callers identify the exact destination/crop/cadence. No atlas
cell is assigned to an effect selector by visual guesswork.
