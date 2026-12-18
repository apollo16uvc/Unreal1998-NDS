# Gun and door texture audit; 16x16 floors

The previous weapon pixel array contained 1024 indexed pixels (32x32), rather
than an upscaled 16x16 array. Its exporter selected the nearest stored game mip.
Those prefiltered mips, especially non-square door textures stretched into square
DS textures, can still appear soft. Stored-mip selection has been replaced by
BOX resampling of the highest-resolution original image and quantization back
to the original palette. Gun/door textures remain 32x32. This changes their
source sampling, not weapon geometry, screen position or animation.

Opaque upward static BSP surfaces are marked with floor-detail bit 128. Their
GPU texture variants are 16x16 and their UVs are scaled by one half. Walls,
ceilings, moving brushes/doors, models and weapons retain 32x32. Translucent
water and effect planes retain their existing formats. Shared materials have
separate floor/nonfloor textures with shared palettes, so lowering a floor's
resolution does not lower a door or wall using the same material. Animated
transparent textures are excluded from floor classification.

The map's fixed-size source texture records remain 32x32; floor variants are
created during map upload. This does not shrink map-file/main-RAM texture records.
Extra shared-material variants mean total VRAM need not decrease.

## Emulator dimension audit

`tools/verify_texture_resolution.py` observes texture dimensions reported by the
resident libnds texture objects immediately after upload, plus the material
usage tables. It checks the current ROM on Vortex and NyLeve:

| Asset | Vortex | NyLeve |
| --- | --- | --- |
| Dispersion Pistol skin | 32x32 | 32x32 |
| AutoMag skin | 32x32 | 32x32 |
| Identified door materials | Three, all 32x32 | One, 32x32 |
| Floor variants | All 16x16 | All 16x16 |
| Floor-only materials | 6 | 13 |
| Shared floor/nonfloor materials | 46 | 35 |
| Texture payload | 227,584 B | 194,816 B |
| Palette payload | 60,400 B | 57,280 B |

Door materials checked: PlayrShp.Door.Vdoor1a, PlayrShp.Door.VDoor,
PlayrShp.Door.vDoor2 and Mine.Door.MDOOR1. Mixed textures share palettes rather
than duplicating them. All nine VRAM bank mappings remain as previously configured:
512 KiB texture capacity, 96 KiB palette capacity, 32 KiB console in H, I spare.

## Validation and evidence

- ROM build passed with warnings as errors.
- `make test` passed with ASan/UBSan. The asset budget additionally allows a
  conservative separate 16x16 variant for every world material. Exact allocation
  is independently checked by the emulator audit.
- Entry/Vortex/NyLeve exporter tests passed.
- The 60-second diagnostics regression passed, including map transitions,
  visible console, sound and GPU limits. No GPU fault reports were observed.
- Four settled paused views cover cells, prison gallery, armoury and execution
  room; these are debug-camera renderer inspections, not gameplay completion.
- Resolution evidence: `build/mixed-texture-resolution.json` and corresponding log.
- Source sampling comparison: `/workspace/unreal-ds-weapon-texture-audit.png`.
- Scene views: `/workspace/unreal-ds-mixed-texture-views.png`.

The renderer still uses nearest-neighbour sampling at 256x192. A 32x32 skin atlas
can occupy substantially fewer than 32 screen pixels on the viewmodel; its
resident texture dimensions and its apparent screen detail are different metrics.
