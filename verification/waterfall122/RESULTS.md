# R122 · NyLeve waterfall

The renderer submitted both waterfall panels (5898 and 5900) at every sampled angle. The old fixed translation left parts of the water and cliff at the same quantized depth. Changing the camera angle changed which parts disappeared.

R122 adjusts the projection depth only while drawing NyLeve material 60. The adjustment scales with the farthest corner in the batch. The depth test stays enabled and the original texture, alpha, animation, geometry and collision are unchanged.

## Ledge views with the game's animated water

These are fixed-camera melonDS captures. The camera uses the reported player location of (-1254, 143, -485) plus 20 scene units for eye height. The angles approximate the screenshots. The test camera leaves the player and inventory at map start.

| Yaw and pitch | R121 | R122 |
| --- | --- | --- |
| 179.7°, −2.7° | ![Before](r121/normal/ledge0.png) | ![After](r122/normal/ledge0.png) |
| 192.8°, −20.7° | ![Before](r121/normal/ledge1.png) | ![After](r122/normal/ledge1.png) |
| 157.3°, −5.3° | ![Before](r121/normal/ledge2.png) | ![After](r122/normal/ledge2.png) |

## Depth check

A second run replaced only the waterfall frames in emulator RAM with nearly opaque cyan. This separates holes caused by the depth test from the texture's transparent margins. Each result counts viewport rows containing at least one cyan pixel. The test also checks a minimum pixel area to catch partial losses within rows.

| View | R121 rows | R122 rows | R121 pixels | R122 pixels |
| --- | ---: | ---: | ---: | ---: |
| ledge0 | 54 | 88 | 171 | 932 |
| ledge1 | 73 | 86 | 523 | 896 |
| ledge2 | 42 | 94 | 116 | 1209 |
| ledge3 | 65 | 85 | 163 | 843 |
| ledge4 | 70 | 88 | 354 | 956 |
| ledge5 | 20 | 88 | 189 | 977 |
| pool | 132 | 132 | 1450 | 2960 |
| side | 160 | 160 | 8215 | 8306 |
| base | 160 | 160 | 17711 | 16839 |

All nine R122 diagnostic views had continuous coverage between the first and last visible rows. The near views have a different footprint because the old translation moved the panels sideways on screen. Both runs stayed within hardware geometry limits with no reported overflows, underflows or VRAM errors. These checks cover sampled views in melonDS. Physical hardware and every possible occlusion angle remain unverified.

## Reproduction

The clean and incremental ROMs matched SHA-256 `96ef9d5b2ba62cd86c72752d7b55b5a4e56b1d9f6592965b987c37097a271b52`. The [host suite](host.log) passed. After rebuilding from the R122 source archive, run from the project root with Pillow installed and CORE set to the melonDS DS libretro core path.

```sh
python3 verification/waterfall122/probe.py --core "$CORE" --out build/waterfall
python3 verification/waterfall122/probe.py --solid --core "$CORE" --out build/waterfall-depth
```

The [regular run](r122/normal.log) checks panel submission and hardware counters. The [diagnostic run](r122/solid.log) also checks row continuity and area. The solid diagnostic is expected to fail on R121.
