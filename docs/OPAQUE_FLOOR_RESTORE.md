# Restored opaque floors

Production once again draws the authored mirror floors with their opaque
original base textures. They occlude the lower map. Ordinary translucent glass
and effects retain their alpha handling.

The reflection pass and its initialization, draw calls, VBlank upload wait,
image allocations and extra 48-polygon / 160-vertex reservations have been
removed from the runtime. The reflection object is no longer linked. Its source,
host tests and prior recordings remain as historical experimental material.
Original model geometry, 16×16 textures, visibility culling and the corrected
armoury/execution-room route remain available.

The rebuilt ROM passed the asset-budget and mirror-material checks. Six settled
emulator probes verify the armoury, upper hall, both floor heights and the view
from below. All report reflection activity/time of zero and texture VRAM of
55,296 bytes, reclaiming the experiment's 16,384-byte image reservation. The
production symbol table contains no reflection renderer or texture-allocation
symbols. The focused views show opaque floors without the map below.

These are paused renderer checks, not a new gameplay FPS benchmark or complete
walkthrough. Their HUD reports 30 FPS; physical DS performance remains untested.

Evidence: `build/opaque-restore-build.log`, `build/opaque-restore-tests.log`,
`build/opaque-restore-views/views.json` and the corresponding screenshots.
