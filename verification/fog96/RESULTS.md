# R96 · Atmospheric fog

The four Video → Draw Distance options keep the R95 clip distances. Haze builds earlier in the middle distance, with the strongest fade on Short and the lightest on Unlimited. Far remains the default.

## Same-camera comparison on Far

| View | R95 | R96 |
| --- | --- | --- |
| NyLeve mountain ridge | [Before](../distance95/wide-2.png) | [After](wide-2.png) |
| Castle during lightning | [Before](../distance95/fly11-2.png) | [After](fly11-2.png) |
| Vortex doorway | [Before](../distance95/vx1-2.png) | [After](vx1-2.png) |

| Preset | Castle | Vortex | NyLeve | Run |
| --- | --- | --- | --- | --- |
| Short | [Storm](fly11-0.png) | [Doorway](vx1-0.png) | [Valley](wide-0.png) | [Log](final0.log) |
| Medium | [Storm](fly11-1.png) | [Doorway](vx1-1.png) | [Valley](wide-1.png) | [Log](final1.log) |
| Far | [Storm](fly11-2.png) | [Doorway](vx1-2.png) | [Valley](wide-2.png) | [Log](final2.log) |
| Unlimited | [Storm](fly11-3.png) | [Doorway](vx1-3.png) | [Valley](wide-3.png) | [Log](final3.log) |

The NyLeve landscape is a synthetic long sightline. On Far, the standard deviation of 8-bit luminance across the distant mountains fell from 30.9 to 22.2, while a lower patch of terrain stayed at 5.7. Short also visibly softens that lower slope. The bottom centre remains clear. [Pixel measurements](comparison.log) use Pillow luminance and pixel boxes with exclusive right and bottom bounds.

## Rendering

- A smoother, stronger curve uses the 32-entry DS fog table. Vortex fades from steel blue to amber with the existing [corridor density](vx2.png). The [shaft](duct.png) and underwater zones retain their separate profiles.
- NyLeve uses daylight mist and darker cave haze. A translucent gradient follows the sky at the [mountain base](ridge.png). The [castle](castle240.png) uses the same technique with the camera roll and a blue tint driven by the storm lighting.
- The horizon uses one quad, four vertices and a 512-byte A5I3 texture with an existing palette. The flyby borrows a separate 512 bytes of bank C and restores it on exit. The horizon uses a depth-tested gradient. The DS can still show discrete bands, and clipping on Short can still expose the sky.

## Verification

[Host tests](unit.log) cover save recovery, settings, fog curves, gradient opacity, shaft isolation and corridor transitions. Each melonDS libretro run selected the preset in the menu, started Vortex, switched to NyLeve with Start + Select and switched back. The script used the camera probe and equipped the Automag by RAM writes. The distance setting came from menu input. The runs checked texture readiness, clip distances, active fog setting, VRAM errors and hardware geometry faults. Storage was disabled in the emulator. No physical DS test was performed.

A [separate Far flyby](loop.log) covered 3,300 VBlanks after menu setup. At the diagnostic sampling cadence the highest readings were 1,469 polygons and 4,238 vertices. No overflow or underflow was reported. Log columns give emulator frame, hardware polygons, vertices, overflows and underflows.

Run `bash verification/fog96/unit.sh` after building. For the emulator use `MODE=2 python3 verification/fog96/range.py --out run2 --core /path/to/melondsds_libretro.so --rom unreal-ds.nds` from the source root with matching build/symbols.txt. Change MODE from 0 to 3 with distinct output folders. Use flight.py for the longer flyby.

ROM SHA-256 `b11c81b4dd6bbf7a370b327adf19879000e7fb5b721effc8e86daff7aaa7d3d3`
