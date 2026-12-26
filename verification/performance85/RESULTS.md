# R85 | Vortex Rikers

The slowest DeSmuME FPS window rose from 17.7 to 22.2. The two full R85 runs finished without any complete window below 20 FPS. The cargo lift still falls short of a consistent 30 FPS on DeSmuME.

| Emulator | Average FPS | Lowest reported FPS | Time below 20 FPS | Gaps of at least four refreshes |
|---|---:|---:|---:|---:|
| DeSmuME R84 | 28.85 | 17.7 | 5.05 s | 81 |
| DeSmuME R85 | 29.71 | 22.2 | 0 s | 4 |
| melonDS R84 | 29.89 | 28.4 | 0 s | 2 |
| melonDS R85 | 29.90 | 29.4 | 0 s | 0 |

![Lowest FPS readings by waypoint](Timeline.png)

## What changed

- Each small map can use a packed 32-bit culling record per face. It contains the zone pair, quad bit and facing test. Axis-aligned faces use the signed camera coordinate with the existing one-unit tolerance. Sloped faces use the original plane test. The engine still retests visibility as the camera moves.
- Precomputed material keys avoid repeated flag decoding. The cover pass skips faces that cannot form a large enough opaque rectangle. Projection and occlusion remain camera dependent.
- A 1,024-entry cache stores the exact fourth corner of static DS quads in the format the geometry unit expects. Face tags and a map reset protect against stale corners. Lighting and animated effects still run separately.
- The gameplay loop checks for elapsed refreshes before sleeping. If a render crossed a refresh, it processes the elapsed simulation ticks immediately. The existing presentation cap and tick limit are unchanged.

The optional per-face tables are limited to maps of at most 16,384 primitives and have fallbacks on allocation failure. R85 used about 102 KiB more main RAM at the low point on DeSmuME. Minimum free main RAM was 1,010.4 KiB on DeSmuME and 1,013.4 KiB on melonDS. ITCM used 31,384 of 32,768 bytes. The ROM grew 1,024 bytes. All 21 packed files matched R84 byte for byte.

## Remaining dips

![Average frame rates](FPS.png)

- **Lift, waypoint 139.** DeSmuME improved from 23.14 to 25.64 FPS on average. Its lowest window ended at refresh 12,052, near (1797, -2871, 1013). Sampled visibility and draw times averaged 17.40 and 18.94 ms in that window. The peak reached 1,997 of 2,048 polygons and 5,601 of 6,144 vertices. The geometry workload and moving viewpoint still exceed the 33.4 ms target. The lift segment's mean visibility cost actually rose from 13.43 to 14.89 ms, while draw time fell from 14.88 to 13.72 ms. Differences in time spent waiting for the platform affect those means.
- **Corridor, waypoints 95–96.** The average rose from 22.17 to 27.83 FPS. The slowest window was 26.5 FPS near (8, -3745, -658). Peak geometry reached 1,928 polygons and 5,094 vertices. Neither the lift nor corridor showed any four-refresh gaps in R85.
- **Duct entrance, waypoint 41.** The average rose from 25.40 to 28.09 FPS, with a 24.1 FPS minimum. One four-refresh gap coincided with explosion activity. A draw measurement reached 23.34 ms.
- **Medical door.** The average held at 29.85 FPS. Mean visibility rose from 3.22 to 6.83 ms. Small changes of camera angle can force recalculation during the wait.

No recorded geometry overflow or underflow occurred. Phase counters are sampled at refresh boundaries and can overlap adjacent windows. The simulation measurement includes campaign events and audio. These measurements do not establish the contribution of any individual change.

## Verification

The 30 FPS cap, Medium difficulty, same route targets and same libretro cores were used for both revisions. The input controller steered from read-only observations, so timing and camera poses differed. Both R85 runs visited the execution room, collected 100 armour in the armoury and reached NyLeve Falls. These are emulated results. No physical DS measurement was made.

Average FPS counts completed frame submissions per elapsed emulated second from refresh 350 to the map transition, excluding loading. The minimum uses the ROM's roughly one-second FPS reading. Duration below 20 counts complete windows between counter updates. The 59.8261 Hz refresh trace also measures individual gaps between observed completions. A four-refresh gap spans roughly 66.9 ms. These are submission counters, not a capture of display scanout.

The host suite reported 22 passes, including exact ordered face and budget comparisons with the fallback traversal at 1,447 Vortex and 1,200 NyLeve poses. The comparison includes 247 views on the lift. The host runner expects the prepared campaign fixtures in the development tree. The new culling test uses the packed maps under build/nitrofs.

Run python3 pacing.py from the extracted comparison archive to regenerate comparison.csv, dips.csv, pacing.csv and windows.csv. The emulator capture scripts refer to the original workspace layout and external cores. The source archive uses the separate shared inputs.zip. Build with python3 rebuild.py 85 --inputs inputs.zip from the source directory.

ROM SHA-256 `781f551bd4c8bd304d2cafab7ee9403e0302d54e804da346ed836d165a0b7df8`

## Short stalls and audio

A second DeSmuME run added read-only sample cache logging. All fields common to the two traces matched across 13,591 refreshes. The load-error counter remained zero. Run python3 samples.py in the comparison archive to regenerate the audio and long-gap tables.

| End refresh | Waypoint | Observations during the four-refresh interval |
|---:|---:|---|
| 1,368 | 16 | An explosion sample entered the cache. One simulation tick reached 30.34 ms. |
| 4,015 | 41 | Another explosion sample entered the cache while the duct effects were on screen. Submission peaked at 23.34 ms. |
| 9,172 | 109 | A simulation tick reached 11.31 ms and visibility reached 17.23 ms. No new sample was observed during this interval. |
| 13,040 | 151 | The glass-break sample entered the cache, debris rose from 0 to 14 and a simulation tick took 42.72 ms. |

Of 44 observed changes to simulation tick times of at least 10 ms, 30 had new sample entries nearby (three refreshes before through one after). A cache miss can call mmLoadEffect synchronously inside campaign_audio_tick. The log shows timing associations and does not isolate the cost of audio from debris creation and event logic. A useful next experiment is to preload the three implicated samples before their triggers and time campaign, debris and audio separately. Keep the existing eviction and voice limits during that experiment.

The separate probe file is from an instrumented R84 run stopped after the lift. It includes extra timing checkpoints and is excluded from all release comparisons. Its measurements pointed to world traversal and world drawing as the largest moving-camera costs. R85 was tested without those extra checkpoints.
