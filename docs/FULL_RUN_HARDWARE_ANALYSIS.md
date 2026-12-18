# Complete Vortex run: performance and memory analysis

Vortex completed through the real exit into NyLeve at **292.08 seconds (4:52)**.
The continuous recording lasts **296.11 seconds (4:56)**, including four seconds
in the destination. The lower execution chamber's authored trigger was used,
its chair view inspected, and the armoury visited with the Kevlar pickup acquired.
Original models, 16x16 textures, culling and opaque floors were retained. This
run measures the delivered diagnostic build; it does not implement a renderer
optimization or establish a before/after improvement.

ROM SHA-256: `1730be3061ef177d9c99bb0da3ca4f482055cf532455de1d625ca98779d6e6df`.

## Results

| Measurement | Observed result |
| --- | ---: |
| Average completed renders / second | 18.68 FPS |
| Median one-second render rate | 18.25 FPS |
| Worst one-second render rate | 9.13 FPS |
| One-second windows below 20 FPS | 189 / 289 (65.4%) |
| One-second windows at least 29 FPS | 20 / 289 (6.9%) |
| Main RAM unavailable, maximum | 3,710,496 B / 3.539 MiB |
| Main allocator-free estimate, minimum | 483,808 B / 472.5 KiB |
| ARM7 WRAM unavailable, maximum | 53,680 B / 52.4 KiB |
| ARM7 WRAM free estimate | 44,624 B / 43.6 KiB |
| ARM7 linked static image | 49,008 B |
| Texture pixel payload / assigned capacity | 55,296 / 262,144 B (21.1%) |
| Texture palette payload / assigned capacity | 60,400 / 65,536 B (92.2%) |
| Hardware polygon usage, maximum sampled | 1,806 / 2,048 (88.2%) |
| Hardware vertex usage, maximum sampled | 5,705 / 6,144 (92.9%) |
| Complete source submission, maximum | 1,836 polygons / 5,741 vertices |
| GPU overflow / raster underflow reports | 0 / 0 |
| Hardware audio channels, median / maximum | 14 / 16 |
| Audio reports using all 16 channels | 187 / 580 (32.2%) |
| Actor sample-cache accounting, maximum | 523,506 B (511.2 KiB) |

Main RAM values are allocator availability estimates, not exact live-object size.
ARM7 unavailable includes a conservative 4 KiB user-stack budget and runtime
reservations. Its free SRAM does not imply free CPU cycles. Audio cache accounting
uses original WAV sizes as a conservative bound, not exact Maxmod allocation size.

## Where time goes

Representative stable render samples report median visibility work of **14.27 ms**
and submission of **10.54 ms**, including GPU waits and sampled diagnostics.
Their 95th percentiles are **26.53 ms** and **14.21 ms**. Simulation's median
**4.46 ms** and 95th percentile **12.57 ms** are for the last simulation tick,
not the whole simulation batch. The runtime can execute multiple ticks before
one render, so these three medians must not be added as a complete frame cost.
They are wall times, not CPU utilization or isolated GPU time.

| Route section, approximate waypoint grouping | Median FPS | Worst second | Median visibility / submission |
| --- | ---: | ---: | ---: |
| Execution detour and lift | 19.3 | 13.2 | 13.5 / 9.7 ms |
| Cells and prison gallery | 19.3 | 13.2 | 12.8 / 10.3 ms |
| Ventilation and upper gallery | 17.7 | 11.2 | 13.1 / 8.4 ms |
| Armoury approach and inspection | 19.8 | 14.2 | 11.6 / 10.0 ms |
| Medbay and access halls | 18.3 | 11.2 | 14.4 / 10.4 ms |
| Weapon area and rear machinery | 17.2 | 11.2 | 14.7 / 11.9 ms |
| Cargo and its lift | 15.2 | 9.1 | 19.4 / 12.7 ms |
| Upper cargo and exit | 24.3 | 18.3 | 7.8 / 4.5 ms |

The worst measured interval is around **4:21**, on the upper cargo/lift approach.
It is not a crash or VRAM exhaustion. Visibility traversal, simulation and
submission work remain expensive there. VBlank pacing adds latency when work
misses its intended display interval. Sustained 30 FPS has not been reached.

## Geometry completeness

No hardware capacity overflow occurred, but the engine's conservative submission
budgets still rejected candidates. At least one world-budget omission occurred
in **23 one-second windows**, with a maximum of **278 world primitives** omitted.
The model budget rejected up to **5,876 candidate model polygons** in a sample.
Moving brush budget omissions remained zero.

These are rejected conservative candidates, not a count of visible missing pixels
or missing textures. Some candidates are hidden by other geometry. Nevertheless,
they show why an overflow-free frame does not establish complete scene rendering.
The current model code budgets each complete mesh before hardware clipping and
emits independent triangles, costing three submitted vertices per polygon.

## Improvements, in priority order

1. **Reduce visibility work, especially around cargo.** Precompute portal adjacency
   and compact per-zone candidate lists so propagation does not repeatedly scan
   every portal. Preserve conservative zone-zero behavior until replacement
   visibility is validated against an uncapped reference. Optimize static world,
   mover and model queries separately; cache only with valid camera, actor and
   mover-state invalidation. This targets the largest measured render phase.
2. **Preserve model appearance while improving geometry submission.** Build strips
   or compatible quad groups from original triangles, respecting material and UV
   seams, and batch DS geometry FIFO commands. This can reduce duplicated vertex
   submissions and CPU calls without decimating the weapon or other models. It
   needs exact topology/UV checks and matched-view validation. Improve conservative
   occlusion so hidden whole meshes do not consume the available budget. Do not
   simply raise the existing caps: geometry storage is already over 90% utilized
   in sampled peak views, with additional effect/clipping reservations required.
3. **Reduce audio memory and prioritize audible voices.** The actor cache approaches
   its 512 KiB accounting cap while main-RAM headroom falls below 0.5 MiB. Test
   suitable ADPCM/sample rates, budget ambience separately, and prioritize nearby
   weapons, damage, dialogue and event sounds over distant loops. All 16 hardware
   voices were occupied in 32% of reports; this is saturation evidence, not proof
   of dropped sounds. Add explicit hardware voice-steal/drop telemetry before
   claiming missing SFX are fixed. Music remains required.
4. **Reduce collision/simulation spikes and inspect frame pacing.** Add separate
   counters for total simulation-batch time, each collision query class, actor
   events and audio scheduling. Profile tick catch-up and the unconditional VBlank
   wait before changing the fixed simulation cadence. Main simulation can repeat
   several times per render. Avoid trading physics correctness for a misleading
   render counter improvement.
5. **Use VRAM more effectively for future assets.** Pixel texture memory is lightly
   occupied, but the palette bank has only **5,136 B** spare. Share/deduplicate
   compatible palettes first. Banks F/G could add **32 KiB** of palette capacity,
   taking this payload to 61.4% of 96 KiB without enlarging textures. The console
   currently reserves all of bank C (128 KiB). A deliberately configured console
   layout in bank H (32 KiB), with compatible font/map offsets, would reclaim
   **96 KiB net** of bank capacity. Reclaimed VRAM requires explicit mappings and
   compatible access patterns; it does not automatically become main-RAM heap.
6. **Prepare map memory for larger levels.** Vortex's resident map package is
   1,598,328 B. Its largest chunks are positions (263,880 B), hull planes
   (256,632 B), UVs (175,920 B), bounds (175,920 B), collision BSP planes
   (119,826 B) and source faces (117,280 B). Evaluate compact encodings, removal
   of redundant runtime fields and zone-based residency while keeping the
   necessary collision/portal data available. Further shrinking 16x16 textures
   is unlikely to address the dominant CPU and geometry costs seen here.

These are evidence-based next steps, not measured speedup claims. Implement and
compare them one at a time using this same room-complete route. No additional
lighting effects, reflection pass or simplified weapon meshes were introduced.

## VRAM accounting

| Use | Assigned bank capacity | Tracked payload |
| --- | ---: | ---: |
| 3D texture pixels, A/B | 256 KiB | 54.0 KiB |
| 3D palettes, E | 64 KiB | 59.0 KiB |
| Bottom-screen background, C | 128 KiB | Live bytes not instrumented |
| Disabled D/F/G/H/I | 208 KiB | Not allocated to an active graphics use |
| Total | 656 KiB | Payload totals exclude allocator padding |

Usage remained stable throughout Vortex. Main free RAM dropped as sounds were
cached, then recovered through cache turnover; it ended at 594,456 B free before
travel. One run cannot establish absence of leaks. ARM7 memory stayed stable.

## Evidence and validation

- Video: `/workspace/unreal-ds-full-vortex-performance.mp4`, 512x192 horizontal DS
  screens, stereo AAC, 15 encoded video FPS, 5,832,968 B. Encoded FPS is independent
  of the measured game render rate.
- Chart: `/workspace/unreal-ds-full-run-performance.png`.
- Selected frames: `/workspace/unreal-ds-full-run-review.png`.
- Raw compressed full-rate telemetry, metrics, route, room manifest, checkpoints,
  summary, timing CSV and audio statistics: `build/hardware-full-run/`.
- All 13 automatic completion/resource checks passed. They verify the original
  unarmed start, survival, collected/fired pistol, physical room checks, real map
  travel, matching ROM, RAM accounting, GPU limits, and no debug/reset controls.
- Execution-room inspection ends at 0:39.7; armoury inspection at 2:09.1 with
  armour 100. Two translator intervals close with X after approximately five
  seconds (5.08 s and 5.05 s). The final exit message remains until travel.
- Decoded AAC peak is -1.58 dBFS and RMS -23.77 dBFS. This confirms non-silent
  recorded audio, not completeness of every authored sound or absence of clipping
  before encoding.
- GPU counter observations occur every six renders; ARM7 reports twice per second.
  Phase samples require a stable even render epoch and are deduplicated. Render
  rate derives from completed-epoch changes over emulator time, not host speed or
  the cached HUD FPS. One-second boundary quantization can produce a value just
  above 30; the native two-refresh cadence remains approximately 29.91 FPS.
- This is a walkthrough of the current native port, not proof of complete PC
  UnrealScript, enemy, VFX or asset fidelity. NyLeve arrival is verified; a full
  NyLeve run and physical Nintendo DS measurements are outside this recording.

Reproduce:

```sh
python3 tools/vortex_walkthrough.py --fast-route --compact-video --telemetry-gzip \
  --rooms build/vortex-required-rooms.json --route build/vortex-rooms-route.csv \
  --out build/hardware-full-run-repeat --seconds 450
python3 tools/analyze_hardware_run.py build/hardware-full-run-repeat
```
