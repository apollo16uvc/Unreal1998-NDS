# Unreal DS R124 texture filtering

Vortex Rikers and NyLeve Falls now use 64×64 base tiles with filtered 32×32 and 16×16 levels for up to 24 static materials per map. The castle flyby has 16 extra 32×32 tiles. All three scenes use the original 64×64 artwork at close range. The sky retains its 128×128 layers.

## Comparison

| Far distance preset | R123 | R124 |
| --- | --- | --- |
| Castle approach | ![R123 castle](r123/castle.png) | ![R124 castle](r124/castle.png) |
| Vortex corridor | ![R123 corridor](r123/corridor0.png) | ![R124 corridor](r124/corridor0.png) |
| NyLeve ridge | ![R123 ridge](r123/mountain0.png) | ![R124 ridge](r124/mountain0.png) |
| Nearby terrain | ![R123 valley](r123/valley0.png) | ![R124 valley](r124/valley0.png) |

The two slow pans use ten steps spaced 16 yaw units apart, about 0.18° per step. The moving cameras advance three map units per step. Each value below is the mean absolute change per RGB channel on a 0–255 scale across nine pairs of frames, measured in the same rectangles in both builds. Lower values indicate less pixel variation during that motion. This measure also includes real movement and lighting changes. It cannot isolate shimmer or measure frame rate.

| Sample | R123 | R124 | Change |
| --- | ---: | ---: | ---: |
| Corridor pan | 2.364 | 1.593 | −32.6% |
| Ridge pan | 2.769 | 2.476 | −10.6% |
| Hall, left | 2.614 | 2.485 | −4.9% |
| Hall, right | 2.666 | 2.649 | −0.6% |
| Valley, left | 7.986 | 7.971 | −0.2% |
| Valley, right | 2.838 | 2.838 | 0.0% |

## How it works

The build tool filters RGB555 colors using a separable 1–3–3–1 kernel that wraps around tile edges. A pair of gameplay mipmaps shares one fitted 16-color palette. Filtering happens during the build. Map loading ranks opaque tiles by frequency and surface extent. A missing mip pack or insufficient memory leaves the base texture available. Animated textures, cutouts, translucent layers, moving objects and the weapon stay on their existing render paths.

The DS samples each level with nearest-neighbor filtering. The renderer approximates the texel footprint using UV density and camera distance to the closest face bounds. It switches down at 1.5 and 3 estimated texels per pixel, and back up at 1.25 and 2.5. This keeps small movements around a threshold from repeatedly switching levels. The level is constant over a face, so large surfaces viewed at grazing angles can still shimmer and changes between levels can be visible.

Castle strips use the nearest vertex depth across each precomputed camera window. The build split 926 batches and assigned filtered textures to 20,189 of 38,804 eligible strip occurrences. The original geometry, materials and visibility masks were checked across 130 groups and six visibility windows per group. The largest list used 13,123 of 13,393 available words.

## Memory and checks

| Map with both weapons | R123 texture VRAM | R124 texture VRAM | Free of 512 KiB |
| --- | ---: | ---: | ---: |
| Vortex Rikers | 489.75 KiB | 504.75 KiB | 7.25 KiB |
| NyLeve Falls | 495.75 KiB | 510.75 KiB | 1.25 KiB |

Each map loaded 24 pairs of mipmaps using 15 KiB of texture space and at most 768 bytes of separate palette space. Required textures load first. Optional uploads prefer the smallest bank with sufficient free space, with a contiguous reservation for the Automag until optional uploads finish. The flyby temporarily uses another 16 KiB of bank C and restores that region when it exits.

- The host suite passed, including the sanitizer tests, checkerboard, wraparound seam, level thresholds, 191 material records and 780 castle windows. See [host log](host.log).
- The melonDS DS libretro probe visited 46 gameplay positions including a return to Vortex. Both 64×64 weapon textures remained available. No texture registry, address, GPU overflow or GPU underflow errors were reported. See [R123](baseline.log) and [R124](run.log).
- All 41 [renderer scenes](renderer.log) passed. The largest sampled hardware counts were 1,979 polygons and 5,287 vertices. All nine [waterfall coverage checks](waterfall.log) passed with solid diagnostic frames in emulator RAM. [Normal waterfall](renderer/falls.png), [fire](renderer/fire.png) and [overlapping effects](renderer/layers.png) are included.
- Verification used melonDS. Physical DS behavior has not been measured.

The clean native BlocksDS rebuild from the generated inputs matched the tested ROM byte for byte. Its SHA-256 is `64de304636629e5434b6dabce574051a02d9a36273c748ca444af67c2ac5fe6a`.

## Reproduce

From the extracted R124 source directory with the BlocksDS SDK and Python dependencies available, set CORE to the path of the melonDS DS libretro shared library. The probe stages the cameras and weapon state through emulator memory. Use the symbol file generated for the corresponding ROM. The comparison script reads the included R123 and R124 captures.

```sh
python3 rebuild.py 124 --native --inputs inputs.zip
make test
python3 verification/texture124/probe.py --core "$CORE" --out build/check-textures
python3 verification/texture124/compare.py
python3 verification/render121/probe.py --core "$CORE" --out build/check-render
python3 verification/waterfall122/probe.py --core "$CORE" --out build/check-falls --solid
```
