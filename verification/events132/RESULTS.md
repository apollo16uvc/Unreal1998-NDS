# R132 · Scripted events and movers

The requested R130 scripting work follows the existing R130 wildlife and R131 physics revisions. Apply the source update over R131. The build uses the existing generated map and audio inputs.

## Changes guided by PC scripts and map exports

- `Dispatcher.uc` waits for each populated output in order. The DS stores the current slot, original pawn and one pending output. A running dispatcher ignores new triggers, including its own output. A saved game resumes the outstanding delay. `SpecialEvent.uc` distinguishes the immediate damage target from the pawn behind a kill event.
- `Trigger.uc` checks occupants on activation. The DS tracks the player and up to three live NPCs for pawn proximity. Repeat and retrigger timers run separately. A contact that failed its cooldown cannot release a door it never opened. Shoot triggers use the damage path.
- `ThingFactory.uc`, `CreatureFactory.uc` and `Spawnpoint.uc` inform player touch activation, choice of available spawn points, retry timing and distinct factory and successful spawn events. The Vortex heart factory counts its own active products and stops at capacity. The three NyLeve factories retain their single saved pawn slots, difficulty restrictions and covert placement checks.
- `Mover.uc` and the NyLeve exports for Mover52 (CaveLift) and Mover51 (WaLift) inform player bump forwarding. The exporter now includes both bump names. A guarded fixup supplies the omitted names for the existing packed map. AI, object and spawn clearance checks no longer generate player bumps. Controlled movers respond to the first arrival and last departure. Reversals preserve progress along the active key segment. If a carried move fails, the player and brush roll back together.

## Verification

- [Host run](host.log) passed 22 programs, including Vortex event chains, NyLeve encounters, all four difficulty populations, saves, movers, AI, combat and physics.
- [Instrumented event tests](sanitizers.log) passed with AddressSanitizer, leak checking and UndefinedBehaviorSanitizer. These include the additional packed NyLeve lift and spawn binding checks. Run `make test-gameplay` with the staged maps or `make test-sanitize` for the wider instrumented suite.
- [melonDS run](emulator.log) used the R132 ROM and [ARM9 symbols](symbols.txt) with the difficulty107 route on skills 0 through 3. Both maps loaded with the expected difficulty-dependent actors. The sampled frames reported zero VRAM registry and address errors, geometry overflows and underflows. These are map-entry checks. Detailed event timing was tested on the host. Physical DS hardware was not tested.

This implementation covers the supported actor types in these two maps. Arbitrary UnrealScript, class-based proximity filters, general multi-creature factories and multiplayer instigators remain outside its scope. The save structure size is unchanged. For a dispatcher already in progress in a pre-R132 save, the existing queued outputs keep their old schedule.

## Build

Run `python3 rebuild.py 132 --native --inputs inputs.zip` with the matching BlocksDS toolchain. The ROM is 15,926,272 bytes with SHA-256 `11ae6a5a1e46a40f487aea46738e9244d7dd00d4fe01c0931848cba4eaaa915c`.
