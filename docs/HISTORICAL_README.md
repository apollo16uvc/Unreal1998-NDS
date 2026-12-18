Current asset configuration: **32x32 weapons/doors/models, 16x16 static floors, original models, 512 KiB texture VRAM, 96 KiB palette VRAM, console in bank H**. See [mixed-resolution validation](docs/MIXED_TEXTURE_RESOLUTION.md).

# Unreal (1998) → Nintendo DS: textured weapon/audio prototype

A native DS homebrew ROM for exploring the retail Vortex2 map, with original
textures, two animated weapon prototypes, effects, and original music/sounds.
**This is not yet a playable port of the full game.**

The ROM starts at the map's single-player start (`PlayerStart5`). A camera-sized
sphere collides with the original BSP and slides along walls. Movement is a
flying inspection camera; gravity, stepping, enemies, interactive doors,
UnrealScript, saves and campaign transitions remain unimplemented.

## Included work

- 21,848 static world triangles, 8,559 original BSP collision planes and a
  balanced 4,095-node spatial tree.
- Frustum, backface and invisible-surface rejection; material/mask batching;
  cached stationary-camera visibility; fixed-point DS trig and view matrices.
  Hierarchical frustum-plane masks and precomputed per-triangle bounds reduce
  work when the camera moves. The bounds cost an additional 262,176 bytes of
  resident scene data.
  The spawn selects 1,176 triangles with zero omissions, versus 1,874 candidates
  before backface/invisible rejection. World submission is capped at 1,500
  triangles to leave room for weapons and effects.
- 95 map materials at 32×32 with original 256-color palettes. Ninety textures
  convert directly; five procedural materials use gray placeholders, listed
  in `build/bsp_report.json`. Masked material index zero is transparent.
  Lightmaps and procedural texture simulation remain unimplemented.
- Original Dispersion Pistol and AutoMag meshes, 64×64 skins, idle/shoot frames,
  weapon switching, ammunition counters, cooldowns and original-BSP ray hits.
  Viewmodel placement and native weapon logic are approximations, not the
  original UnrealScript. Both prototypes use immediate geometry hit tests;
  the Dispersion bolt is currently a visual effect, not a simulated projectile.
- Muzzle flashes anchored to the weapon animation, a traveling energy effect,
  small alpha-textured radial impacts with an angular-size limit, and a
  crosshair. Enemy damage, weapon pickups and reloading are not implemented.
- Original Vortex Rikers S3M music through Maxmod on the ARM7, plus original
  dispersion/AutoMag shots, weapon selection and metal footsteps. Music loops;
  pause silences it, and the lower-right touch region toggles music. A single
  volume-state path preserves pause while toggling mute and restores music
  after resetting from pause. Effects have additional mix headroom. Footsteps
  are provisional movement feedback, without grounded player physics.
- A separate synthetic movement chamber and UE200 package-table inspector.

The retail camera and weapon updates use a 60 Hz simulation clock derived from
VBlank, with a bounded catch-up loop, so rendering slowdown does not directly
slow movement or firing cadence. Frustum selection has no portal/occlusion
pass. Some views can exceed the draw cap; the HUD reports omissions. The full
scene is resident in RAM; there is no sector streaming yet.

## Controls

| Button | Action |
| --- | --- |
| D-pad | Move/strafe |
| L / R | Turn |
| Drag from the aim area or any empty inventory slot | Aim, including when a drag crosses the inventory strip |
| Tap a weapon or item | Equip the owned weapon, open the translator or throw one flare |
| L + R + X | Cycle original console, chipset, VRAM, then return to inventory |
| A | Fire in the retail map; package screen in the synthetic chamber |
| Select | Switch Dispersion Pistol / AutoMag |
| Y / B | Ascend/descend |
| Start | Pause |
| L + R + Select | Reset the retail camera and weapon state |
| X | Toggle the retail map / synthetic chamber |
| Hold R and press X | Toggle music |

Unreal’s Hud3 menu preset (HudMode 2) occupies a 32-pixel opaque hardware strip below a 256×160 viewport. It uses the original 32×32 armour, health and ammo icons. Three native 32×32 slots show recent distinct pickups newest first, followed by armour, health, ammo and HalfHud. Supply icons overlay their stack count or charge percentage. Exhausted supplies leave the row. The translator is available on the touch screen. White lines on the touch icons show remaining charge against PC default capacity. Stacks fill three pixels per copy up to ten copies; flares also have a numeric count. HalfHud shows owned weapon shortcuts, highlights the equipped weapon in white and displays proportional reserve bars with a low-ammo count. The touch screen fits ten weapons and thirteen inventory item types in fixed 32×24 stylus targets. Both groups start on the same row. The translator begins the five-item top row, and the ASMD sits directly below the Razor. Only owned gear appears. The sub-screen uses a dedicated 256-colour palette, short captions and a separate equipped-weapon marker. Weapon buttons use miniature renders of the original pickup meshes. The AutoMag model, animation stream, skin, sounds and HUD graphics load on acquisition in NyLeve. The Dispersion Pistol uses the two-frame idle for its current form. The AutoMag plays Sway1 and checks for Twiddle every 1.5 seconds while idle. Both viewmodels stream original animation frames from NitroFS.

Load `unreal-ds.nds` in a DS emulator or compatible homebrew flashcart. No retail
BIOS is bundled. Physical DS behavior and performance are unverified.

## Build and reproduce assets

Requires GNU Make, Docker and Python 3.12. The official BlocksDS toolchain image
is pinned by digest in `Makefile`. The source archive excludes copyrighted game
content and generated headers. To build the retail version, provide a local
ISO and the reference-source checkout containing original weapon/audio assets:

```sh
python3 -m venv .venv
.venv/bin/pip install -r tools/requirements.txt
.venv/bin/python tools/build_assets.py --iso /path/to/unreal.iso --source /path/to/UnrealEngine --asset-root /path/to/extracted-assets
make docker
make test
.venv/bin/python tests/export_test.py
```

The extraction step reads ISO packages without running the Windows installer.
`build_assets.py` extracts if its map/package files are absent, converts the
map and textures, imports original .3d weapon animation frames and PCX skins,
and extracts original S3M/WAV audio. It writes reports in `build/`. `make docker`
uses Maxmod's `mmutil` to build the soundbank and the matching ARM7 audio core.
Maxmod reports one unsupported S3M volume command (`V41`, above its `V40`
maximum); this prototype does not guarantee bit-identical soundtrack playback.

Individual conversion steps are also available:

```sh
.venv/bin/python tools/export_bsp.py /path/to/Vortex2.unr /path/to/extracted-assets/packages
.venv/bin/python tools/export_weapons.py /path/to/UnrealEngine
.venv/bin/python tools/export_audio.py /path/to/extracted-assets/packages /path/to/UnrealEngine
```

Optional package-table inspection:

```sh
.venv/bin/python tools/embed_package.py /path/to/UnrealEngine/Engine/Maps/Entry.unr
make docker
make inspect
./build/inspect_package /path/to/Vortex2.unr
```

Embedded inspection packages are limited to 256 KiB. Large packages are read
by the host tool. Running `make docker` without generated assets builds the
synthetic chamber. `make clean` removes generated headers and the ROM;
regenerate assets afterward. A native BlocksDS install can build with `make`
when `BLOCKSDS` and `WONDERFUL_TOOLCHAIN` point to the SDK.

## Source and asset baseline

- [RedPandaProjects/UnrealEngine](https://github.com/RedPandaProjects/UnrealEngine),
  commit `403fe5ebdd2a4dd755a7e25b856443af1d770854`: engine version 200,
  package version 61. Reference checkout is `../unreal-engine-reference`.
  `Core.h` accepts MSVC only; `UnVcWin32.h` contains x86 assembly. The engine
  itself has not been compiled or linked into this ROM.
- [abaelhe/unrealengine-old](https://github.com/abaelhe/unrealengine-old) is a
  later UE4-era source tree, unsuitable as the 1998 baseline.
- [OldUnreal/Unreal-testing](https://github.com/OldUnreal/Unreal-testing) is a
  227 patch/testing distribution; its README points to public SDK sources.
- Supplied ISO SHA-256:
  `690ded54a3d4ec490178dfd0dd4406b9105f4467e290c096a3c7857b1fd63aea`.
  It contains 54 map packages, mixing versions 60 and 61. Current readers
  accept **version 61 only**. `NyLeve.unr` is version 60 and is unsupported.
- Retail `Vortex2.unr`: 3,815,079 bytes, 8,837 names, 280 imports,
  8,594 exports. Static `Model0`: 21,848 triangles; quantized geometry uses
  393,264 bytes, before code and other data.

The parser is a new bounded implementation of the serialized format described
in `UnLinker.h`, `UnObj.cpp`, `UnName.h`, `UnModel.cpp`, `UnPrim.cpp` and
`Engine/Inc/UnObj.h`. Retail and reference packages have different observed
sphere layouts. The geometry converter accepts a layout only after checking
the classes of all six model database references.

Upstream engine and game content retain their original copyrights. The
reference repository's public availability is not a license grant. This
project does not assign an open-source license to that material.

## Verification

Host tests with address/undefined-behavior sanitizers cover movement, sphere
collision, frustum planes, draw-budget exhaustion, BSP ray hits, cooldowns,
ammunition, weapon switching, pause, original package parsing and malformed
input. Integration checks use both reference and retail geometry layouts,
select the single-player start, walk until blocked, sweep 360 degrees, and
check mesh/material indices and input geometry/VRAM budgets.

The full build reserves 105,728 bytes of texture VRAM and 49,680 bytes of palette
VRAM. Conservative maximum submitted input geometry is 1,863 polygons and
5,601 vertices including the larger weapon and effects reserve. These checks
do not replace physical hardware tests of clipping or performance.

The DeSmuME libretro smoke check boots the ROM, moves, turns, fires both weapons,
switches views and opens the package screen. It compares actual 3D framebuffer
captures and verifies non-silent stereo audio. An approximately eight-second
capture, including music and effects, is saved as `build/audio-preview.wav`.

```sh
.venv/bin/python tools/emulator_smoke.py /path/to/desmume_libretro.so
```

Screenshots and reports are in `build/`. Frame-rate figures on the HUD during
these tests are emulator observations, not physical DS measurements. Peak
runtime RAM, complete music-loop playback, and physical audio output have not
been measured on hardware.

## One-minute emulator regression test

Two complete 60.000-second H.264/AAC recordings are in
`build/minute-before/video.mp4` and `build/minute-after/video.mp4`. Each test runs
3,590 emulator frames (60.007 seconds of emulated time at 59.8261 Hz); output is
trimmed to one minute. The test exercises movement into a wall, strafing and
rotation, continuous firing with both weapons, touch aim, pause/mute, chamber
and package view switching, vertical motion, and reset from pause.

The baseline exposed two audio-state bugs: unmuting restarted music while
paused, and reset from pause left music silent despite the HUD showing ON.
The corrected capture remains silent after paused unmute (PCM RMS 1,349→0)
and restores music after reset (RMS 0→966). Hard-clipped PCM samples fall from
15 to zero. The captured camera, aim, ammo and shot count remain frozen during
pause. Forward movement stops at the BSP wall, both weapons fire, and reset
restores camera and ammo state.

Close-range impacts were oversized opaque squares. They now use a radial A5
alpha texture with a bounded angular radius. Viewmodels sit lower/right, and
muzzle flashes follow the mesh's animated muzzle. HUD fields clear old text;
the FPS window resets on view changes and divides by the elapsed interval.

| Script phase | Before median HUD FPS | After median HUD FPS |
| --- | ---: | ---: |
| Strafe and turn | 28 | 30 |
| AutoMag firing | 53 | 57 |
| Touch aiming | 30 | 33 |
| Firing and rotation stress | 37 | 41 |
| Final idle | 60 | 60 |

These are scenario observations in DeSmuME using 4 MiB system RAM, not physical
DS benchmarks or an isolated timing experiment. The same timed inputs can
produce slightly different camera paths as scheduling changes. An independent
864-pose visibility comparison produced identical selections and omissions
before and after the culling optimization (`4868bfc84c1160cd` fingerprint).

The draw cap remains a limitation: worst recorded omissions were 417 before
and 425 after. The optimization does not implement occlusion or streaming and
does not solve those omissions. The report preserves this result rather than
claiming every view renders completely.

Reproduce a new recording using FFmpeg and a local DeSmuME libretro core:

```sh
make docker-symbols
.venv/bin/python tools/emulator_minute.py --out build/my-minute
```

Preserve an old ROM, ELF symbol file and capture before rebuilding when doing a
comparison. `tools/analyze_minute.py` checks both captured audio and emulated RAM
telemetry. Results for this run are in `build/minute-comparison.json`:

```sh
.venv/bin/python tools/analyze_minute.py --before build/minute-before --after build/minute-after --output build/minute-comparison.json
```

## Next required work

1. Add portal/occlusion rejection and sector streaming to avoid visible-surface
   omissions in complex views and load larger maps.
2. Port original procedural materials and lighting, and improve texture quality
   using a visibility-managed VRAM cache.
3. Implement player gravity/stepping, movers, triggers and original actor logic;
   then enemy animation/AI, damage, pickups, reloads and real projectiles.
4. Port or replace the engine object/property system and UnrealScript runtime
   sufficiently to run the original campaign.
5. Add version-60 package support (including NyLeve), save state, streamed audio
   where needed, transitions, and physical DS validation.

The full game port remains unfinished. This milestone provides a native DS
renderer, real game content and audio, and testable weapon/effect prototypes.
