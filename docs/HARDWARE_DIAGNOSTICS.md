# DS hardware diagnostics

Cycle Gameplay -> CPU/memory -> VRAM -> Gameplay with L+R+X. X alone remains
translator control. All pages fit the bottom screen's 32 x 24 character grid.
The translator takes priority while open; close it with X to see diagnostics.

## Counters and limits

- Main RAM unavailable/free retains the allocator estimate over 4 MiB. ARM9
  static image size and live heap allocations are shown separately. Unavailable
  includes memory reserved by the runtime, rather than only allocated objects.
  Free includes allocator holes and is not the largest contiguous allocation.
- ITCM shows linked code bytes / 32768. DTCM shows linked data bytes and the
  current user-stack depth / 16384 total. This is not a stack high-water mark;
  IRQ/SVC stacks and runtime reservations also occupy DTCM. Cache sizes are
  capacity only: the DS supplies no cache-occupancy counter.
- The custom ARM7 core preserves BlocksDS input, system FIFO, RTC and Maxmod
  services. Twice per second it sends a versioned 32-byte FIFO report with its
  allocator state, linked static size and active hardware sound channels.
  Its 96 KiB WRAM combines 64 KiB private SRAM and 32 KiB shared SRAM. The
  actual shared-WRAM ownership register is shown. Unavailable/free excludes a
  conservative 4096-byte user-stack budget and the runtime IRQ/SVC reservation.
  This is an allocator estimate, not byte-by-byte live SRAM measurement.
- Sound reports enabled hardware channels / 16; software voices sharing a
  hardware channel are not counted as additional hardware channels.
- Simulation, visibility and submission are ARM9 wall times in microseconds.
  Submission includes GPU stalls. They are not CPU-utilization percentages.
  True busy percentages for both CPUs are explicitly N/A.
- Enabled 2D background layer counts and sprite-engine enable flags are shown
  separately for engines A and B. The 3D layer is excluded from A's 2D count.
- HW P/V reads the geometry engine's accepted polygon/vertex RAM counts against
  2048 / 6144, before buffer swap, once every six renders. TX P/V totals all
  submitted world primitives, movers, props, pickups, debris, world/weapon
  effects, weapon viewmodel, muzzle flash and crosshair. The four polygons and
  fourteen vertices reserved by the effects budget are not falsely counted
  as emitted geometry. Hardware clipping can change accepted counts.
- Overflow/underflow counts sample intervals with latched geometry overflow
  or rasterizer underflow, clearing each flag after sampling. They are not
  exact counts of individual faults. Counters accumulate until ROM reset.
- FPS uses the DS refresh approximation 59.8261 Hz rather than exactly 60 Hz.

## Full VRAM map

The page reads VRAMCNT A-I and decodes each enabled bank's function and slot.
It totals the fixed 656 KiB across texture pixels, texture palettes, engine A/B
backgrounds, engine A/B sprites, extended palettes, CPU/LCD access, ARM7 RAM,
and disabled banks. Invalid mappings are reported as unknown, not free.

Current allocation:

| Banks | Capacity | Assignment |
| --- | ---: | --- |
| A/B/C/D | 512 KiB | 3D textures |
| H | 32 KiB | Engine B background / bottom-screen console |
| E/F/G | 96 KiB | 3D texture palettes |
| I | 16 KiB | Disabled / available for reassignment |
| Total | 656 KiB | |

Texture/palette numerators are successful resident allocation payload bytes,
with shared palettes counted once. Denominators are bank capacity read from
hardware, rather than hard-coded maximum DS capacities. Allocator padding is
not counted as payload. Background/sprite and CPU/LCD totals are reserved bank
capacity; their live-byte usage is explicitly N/A. Standard OAM (2 KiB) and
standard palette RAM (2 KiB) are separate from the 656 KiB VRAM total.

## Implementation and validation

The ROM now builds its own ARM7 core from `arm7/main.c`, derived from the
BlocksDS default core (original copyright/license notices retained). The core
uses `swiWaitForVBlank`, matching the bundled SDK core. The upstream cooperative
thread wait is incompatible with this SDK's startup path.

Read RAM_COUNT as one 32-bit access: this DeSmuME core returns zero for 16-bit
reads used by libnds glGetInt, despite implementing the 32-bit read. GPU counter
sampling waits for geometry completion; its synchronization cost is included
in submission time. Telemetry is deliberately sampled, not read per polygon.

Build: `python3 tools/build_sdk_low_disk.py all symbols` (or `make docker` and
`make docker-symbols`). Campaign builds no longer regenerate the unused embedded
soundbank C file; audio continues streaming from NitroFS.

Regression: `python3 tools/diagnostics_smoke.py`. It runs 60 emulated seconds,
cycles all three pages with controller input, switches Vortex/NyLeve four times,
checks RAM arithmetic and VRAM budgets, validates ARM7 FIFO reports, requires
nonzero in-range hardware geometry counts, checks latched GPU errors, and
requires audible PCM output. Captures put the two DS screens side by side.
This verifies emulator behavior, not physical-console performance or a complete
campaign playthrough.
