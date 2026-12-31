# Unreal DS R118–R121

The clean BlocksDS build of R121 matched the incremental ROM byte for byte. Its SHA-256 is `ae72cb480252cccd30abf37036ee3473eb6851cefee39df3b18e281c286cd05c`. R114 was the comparison build. The [host suite](host.log) passed, including 41 sanitizer test runs with leak detection.

## R118 · World visibility

The renderer reserves polygons and vertices for live effects, shortlisted halos, weapons and movers. It protects nearby faces on both maps and keeps sampled geometry and active occluders ahead of geometry that models may borrow. Large distant surfaces now take precedence over smaller details when the list fills.

Across 28 matched NyLeve poses, near-face counts were unchanged in every pose. The two runs each submitted 2,046 near faces in total. Prominent distant submissions rose from 2,560 to 2,800 (+9.4%). These are summed face counts across views. A face qualifies as distant at a box distance of at least 2,048 and prominent when its combined axis spans are at least one quarter of that distance. This estimates screen coverage and can overvalue a long edge-on surface.

| NyLeve view | World faces R114 → R121 | Near faces both builds | Prominent distant R114 → R121 |
| --- | ---: | ---: | ---: |
| [Corridor](r121/corridor.png) | 1,184 → 1,196 | 44 | 136 → 147 |
| [Gap](r121/gap.png) | 1,369 → 1,381 | 68 | 138 → 163 |
| [Gap 2](r121/gap2.png) | 1,385 → 1,397 | 133 | 117 → 118 |

Total world submissions rose from 27,531 to 27,650. Three views spent more geometry on models and submitted 13 to 30 fewer world faces each. Every eligible enemy was drawn in the sampled frames, including [five simultaneous enemies](r121/hill5.png). Counts remain subject to hardware limits and distance settings.

## R119 · Transparency

The gameplay renderer uses manual translucent sorting. A stable far-to-near queue interleaves glass, water, other translucent world faces, billboards, ripples, and Dispersion bolts. Adjacent compatible surfaces batch together. Effect IDs come from reserved polygon slots to reduce collisions. [Plants](r121/plant.png), [trees](r121/tree.png), [bird wings](r121/wings.png) and Manta skins honor index-zero cutouts across mixed material strips. The bird was placed in front of the camera for inspection.

[Glass](r121/glass.png) · [Waterfall](r121/falls.png) · [Ring, bubble, smoke and blast](r121/layers.png) · [Saturated effect pool](r121/saturated.png)

Sorting uses face centres or effect origins. Intersecting surfaces can still blend incorrectly. Movers, debris, model meshes and arc strips retain separate passes. The queue holds 384 entries with 52 reserved for effects. A world batch that cannot fit draws immediately. The highest sampled queue count was 139. The stress case reached 56 of 56 effect polygons including the four base slots.

## R120 · Light allocation and persistence

A ranked pool of up to 16 halo polygons considers projected size, brightness and continuity. Visible electrical arcs have first claim within this allowance. The eight dynamic illumination slots favor nearby bright sources under contention and preserve the flashlight. The [flyby](r121/flyby.png) and gameplay lenses use smooth gain curves with limited changes per update.

In melonDS, moving from x=3000 to x=2950 at y=1098, z=−8927 and yaw 15100 obstructed Light328 while it stayed in frame. Its fade state fell from 20 through 16, 14, 12, 10, 8, 6, 4 and 2 to zero, then returned to 20 after moving back. [Capture during decay](r121/residual.png)

## R121 · Ventilation shaft

The local green contribution now holds up at the last bend. Nearby forward-facing parent explosions temporarily reduce haze and warm its colour. The parent sprite retains per-texel alpha, bypasses the green post-blend tint and grows by 25% inside the shaft. Children and smoke still receive fog. The 42-tick PC palette and authored strobe rates are unchanged. The real scripted host encounter triggered all seven charges and reached seven simultaneous parent lights.

| View | R114 | R121 |
| --- | --- | --- |
| Idle | [Before](r114/idle.png) | [After](r121/idle.png) |
| Flash | [Before](r114/flash.png) | [After](r121/flash.png) |
| Amber | [Before](r114/amber.png) | [After](r121/amber.png) |
| Chain | [Before](r114/chain.png) | [After](r121/chain.png) |
| Exit | [Before](r114/exit.png) | [After](r121/exit.png) |

The archived PC reference shows a white centre with amber edges. In the DS flash capture, 1,549 pixels in the opening region had all RGB channels above 215, up from zero. The measurement uses x=90–159, y=55–118. The PC camera and timing differ, so exposure remains a visual approximation.

## Reproduction

The [R121 emulator run](r121/probe.log) covered 41 poses, including the 38 [R114 comparison poses](r114/probe.log), one staged bird and two synthetic effect stacks. The probe writes camera, actor and effect state. It checks hardware counters, VRAM errors, actor slots and world-list uniqueness. Peak sampled hardware counters were 1,979 polygons and 5,277 vertices with zero reported overflows or underflows. Physical DS behavior and continuous playthrough performance remain unverified.

Run from the built project with Pillow and the melonDS DS libretro core. Use the symbol table from the same ROM. The core used here had SHA-256 `3a2533677b458e1f2199748a001465a95c7a2e5f8b725ba054e1db93ebe39b77`.

```sh
v=verification/render121
python3 "$v/probe.py" --core "$CORE" --out build/checks
cc -std=c11 -O2 -Isource "$v/coverage.c" source/map_file.c source/scene.c -lm -o build/coverage
build/coverage <build/checks/world.txt >build/checks/coverage.csv
diff "$v/r121/coverage.csv" build/checks/coverage.csv
python3 "$v/compare.py"
```

The comparison script reads the archived captures and CSV files for both builds.
