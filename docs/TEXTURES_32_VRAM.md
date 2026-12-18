# 32x32 textures and expanded DS VRAM pools

Weapons, doors/movers, floors, pickups, crates, enemies and other existing world
and model assets are re-exported at 32x32 from the original packages/PCX files.
Shared world materials and the resident animated texture sets also use 32x32;
the small generated radial particle remains 16x16. Original mesh geometry,
weapon animation frames, opacity handling, music and SFX are retained. Opaque
mirror-floor fallback and the existing culling policy remain enabled. No lights
or reflections were added.

## Bank allocation

| Banks | Use | Capacity | Vortex resident payload |
| --- | --- | ---: | ---: |
| A/B/C/D | Shared 3D texture slots 0/1/2/3 | 512 KiB | 220,416 B / 215.25 KiB |
| E/F/G | Texture palette slots 0-3/4/5 | 96 KiB | 60,400 B / 58.98 KiB |
| H | Bottom-screen font and map | 32 KiB | Reserved; not a live-byte counter |
| I | Disabled, available for later use | 16 KiB | 0 allocated |
| Total | | 656 KiB | |

World/mover textures, weapons, models, procedural frames and effects retain their
separate asset groups but allocate from shared pools rather than wasting one
fixed bank per category. This enables future use of all four texture slots;
current assets do not need to fill them. Existing per-map load/release remains.
This change does not add a room-streaming cache or automatic texture LOD.

The console uses BG0 with font tiles at offset 0 and its 2 KiB map at offset
16 KiB, fitting in H. Texture mappings must be established before loading the
console font: the boot mapping in C otherwise overlaps the new console address
range and causes the font to disappear when C changes to a texture slot.
Diagnostics report the new bank assignments and 512/96 KiB capacities.

## Export correctness

Pixel row/frame strides now follow TEXTURE_TEXELS rather than hard-coded 256-byte
records, including world, model, procedural, debris and Dispersion assets. World
UVs are re-exported at the new size. Original model UV bytes remain compact;
the prop renderer scales them to 32x32. Weapon, debris and projectile/pickup UV
records are scaled on export. Palette arrays remain 256 colours where required.
The bank allocator retains packed per-pixel alpha and shared effect palettes.

The collision BSP, actor data, strings/events, mover definitions, zone planes,
portals and collision hull data match the previous 16x16 map packages byte for
byte for both Vortex and NyLeve. Map payloads grew from 1,598,328 to 1,675,176 B
(Vortex), and 1,310,036 to 1,380,300 B (NyLeve). UV precision changes also change
some lossless quad-packing choices; original model topology is unchanged.

## Validation

- ROM build passed with warnings treated as errors.
- `make test` passed with ASan/UBSan, including original-model and texture-budget
  checks. Additional assertions require weapon/world pixel records to match the
  configured dimensions.
- `tests/export_test.py` passed on Entry, Vortex and NyLeve.
- The 60-second diagnostics regression passed: visible console on all three
  pages, ARM7 reports, audio output, four map switches, RAM and VRAM accounting,
  nonzero geometry counts and no GPU overflow/underflow reports.
- A controller/touch-only Vortex run completed both execution chamber and armoury,
  collected/fired the default pistol and reached NyLeve. Recording length is
  297.68 s, with four seconds after arrival. Room checks occurred at 38.24 s and
  137.20 s respectively. No memory writes, debug travel, event injection, save
  states or inventory grants were used. The controller route removes two
  redundant points at the execution lift's lower stop so it exits before the
  authored lift returns; game timing and collision were not changed.
- Average completed render rate was 18.42 FPS; minimum allocator-free main RAM
  was 267,528 B (261.26 KiB). Texture and palette payloads stayed constant in
  Vortex. There were no reported GPU faults. This is a quality increase, not a
  demonstrated performance optimization; sustained 30 FPS remains unmet.

The previous 16x16 run averaged 18.68 FPS and had 472.47 KiB minimum free RAM.
The route/navigation timing differs slightly, so this is not an isolated GPU
benchmark. The higher-resolution resident assets cost about 211 KiB additional
peak main-RAM headroom in these runs. Physical DS behavior is untested.

ROM SHA-256: `121f7284b907ea31c162e487879a368b45101b6309cfa66176eb0f935a2210a5`.

Evidence: `build/32x32-build.log`, `build/32x32-tests.log`,
`build/32x32-export-tests.log`, `build/32x32-diagnostics.log`,
`build/32x32-map-integrity.json`, and `build/32x32-complete/`.
The full recording is 512x192 with the DS screens horizontally arranged, stereo
audio and 15 encoded video FPS, independent of the measured game render rate.

Reproduce the full run with `build/vortex-32-route.csv` and
`build/vortex-32-rooms.json`, using the standard `tools/vortex_walkthrough.py`
flags. Analyze with `tools/analyze_hardware_run.py CAPTURE --texture-kib 512
--palette-kib 96 --console-kib 32 --disabled-kib 16 --phase-offset 2`.
