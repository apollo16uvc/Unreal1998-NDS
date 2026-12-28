# R89 · Vortex Rikers

## Artwork and renderer

The Vortex renderer loads 100 material records from the new pack. In the startup check 99 were bound at 64×64 and one was unused. The UDS file retains the previous geometry and its 32×32 source data for compatibility with the visibility and lighting bakes. The renderer doubles world, quad and mover texture coordinates to keep the original repeat scale.

The exporter samples the PC artwork, using 16-color indexed textures for opaque surfaces and A5I3 per-pixel transparency for the ten translucent materials. The prop pack includes 25 skins for the existing 60 instances. Door and mover details use 27 shared 64×64 texture pages for 55 regions. Narrow crops occupy a half or quarter page. This preserves the smaller crops without allocating an entire page for each strip.

Seven surface animations and two prop effects use one VRAM slot apiece. The ARM9 retains the frame data in main RAM and transfers up to three changed frames per vertical blank. Under load a phase change can be deferred. The emulator reported all 88 phases across the nine sequences, including steam and the sonar display. The pack test checks frame boundaries, uniqueness and atlas overlap.

The shared first-person weapon textures use the R88 64×64 assets. Separate debris skins, combat sprites, HUD, menu and flyby art retain their previous resolutions. The lower palette depth can cause color banding. The replay covers a scripted route and the opening of NyLeve. Physical hardware and every possible camera position remain unverified.

## Reproduce

From the source root, build with the shared inputs as described in README.md. Run emulator checks with the normal host libraries and supply a melonDS DS libretro core.

```sh
python3 tests/vortex64_test.py
python3 tests/nyleve_textures.py
python3 verification/vortex89/streams.py --out build/check89 --core /path/to/melondsds_libretro.so --rom unreal-ds.nds
python3 verification/vortex89/run.py --out build/replay89 --core /path/to/melondsds_libretro.so --rom unreal-ds.nds
python3 verification/vortex89/analyze.py verification/vortex89/run.csv.gz
```

The ROM uses the prebaked assets. To regenerate the Vortex textures from the original PC packages, run tools/vortex64.py with the package directory, then tools/export_vortex_meshes.py with Vortex2.unr, the package directory, the engine source root and --skins64. The converters require the matching BSP report. The generated inputs differ from the original 32×32 packs and must be used together.

## Map transition test

An initial replay completed the route while the model bank failed to allocate. The corrected build stores the nine Vortex animation sequences in a contiguous 288 KiB region and reuses that memory for the NyLeve model bank. Vortex prop textures are released during travel. Deployed flares in NyLeve use a single glow frame. The Vortex flare still cycles through eight frames.

The separate NyLeve camera test returned ny_ready = 1. camera4.png shows the interior creature view. The camera test and the animation phase check are separate from the input replay used to measure performance.

ROM SHA-256 `82481ce056721e334a4d73a9058707ca0c2d3dae612b3cdba82049533af4221d`. A second build in the workspace populated from the shared input archive matched the test ROM byte for byte.

## Final melonDS DS libretro replay

The input replay visited the execution room and armoury and reached all ten opening NyLeve checkpoints. Rates use completed render submissions per second of emulated DS time. The Vortex sample covers 218.62 seconds with 6,537 submitted frames. The minimum displayed rate is a rolling reading, not an instantaneous minimum.

| Vortex route | R88 | R89 |
| --- | ---: | ---: |
| Average rendered FPS | 29.91 | 29.90 |
| Lowest displayed FPS | 28.9 | 28.9 |
| Texture VRAM used in KiB | 417 | 485 |
| Minimum free main RAM in KiB | 1005.2 | 720.7 |
| Peak omitted world triangle counter | 551 | 556 |
| Peak skip_prop counter | 2709 | 2761 |

R89 recorded no geometry overflow, underflow, texture registry failure or VRAM address errors. The existing visibility and geometry budgets still skipped geometry in busy frames. During the NyLeve movement sample, ny_ready remained set and texture VRAM usage held at 451 KiB. That segment averaged 29.95 FPS.
