# Unreal DS R77

Tap Menu on the flyby or use A. In play, press Start to pause and open the same settings. Use the stylus or D-pad with A to select and B to go back.

| Menu | Behaviour |
| --- | --- |
| New Game | Easy, Medium, Hard or Unreal. Medium is the initial default. Start from the flyby still quick-starts at the last chosen difficulty. |
| Video → Draw Distance | Short, Medium or Full. These use 50%, 75% or 100% of each campaign map's normal far plane. Full is the default. Weapon traces retain full reach. The flyby uses its own baked visibility. |
| Video → Crosshair | Classic, Dot, Cross, Ring or Off. Preview on the right. Visible in play once armed. |
| Audio → Room Reverb | Enables the existing room echoes in Vortex Rikers. Enabled by default. |
| Pause → Save Game | Three slots. Select a slot and confirm before replacing a previous save. Saving is disabled when dead or travelling. |
| Load Game | Available from the title and pause menus. Saves include the current map, difficulty, health, inventory, view, player motion, combat, actor and mover states, projectiles, debris and pending events. The music section restarts and one-shot sounds are cleared. |
| Loading screen | Bottom LCD during startup, new games, travel and restoration. |

## Storage

Enable writable homebrew SD / DLDI support in the emulator or use a DLDI-enabled flashcart or DSi SD card. In melonDS configure a writable homebrew SD image before loading the ROM. Keep the same image between sessions. The game creates UnrealDS at the root of the card. Settings are written when leaving a changed page or exiting the menu. Saved games use game1 through game3 and settings use settings, each with .a and .b generations. Keep both when backing up. The newest intact generation wins. Wait for the save confirmation before switching off.

Without mounted storage the settings pages show “Session only” and the three save slots use volatile RAM. A failed card write shows a failure message. The R77 checkpoint layout is versioned for these map builds. No save files from other games or emulators are required.

Difficulty follows the player damage rules in UnrealGameInfo.ReduceDamage for the current encounters. Charged-shot self-damage is one quarter, one half, full and full. Damage to a living Skaarj is 110%, 100%, 90% and 80% respectively. The packaged maps share their existing actor set across difficulties. PC skill-specific actor spawns are not included. Environmental damage stays unchanged.

## Verification

- DeSmuME libretro, 2,328 emulated refreshes. Started Hard from the title, saved at tick 89, turned, then restored the saved camera and clock. Saved in NyLeve Falls and loaded between both maps in both directions. The three-slot file and session handling, settings and checksum recovery also passed the host tests.
- A test DLDI driver on a disposable ROM copy exposed a 4 MiB FAT16 image to the DS filesystem. One process chose Short, Dot, reverb Off and Hard, then saved in Vortex. A separate process mounted the same card, restored all four settings and resumed from the title. The distributed ROM retains its standard DLDI reservation. No physical DS or flashcart was tested.
- With a fixed pistol view the five HUD choices produced 13, 5, 16, 36 and 0 green reticle pixels. In Vortex, observed render limits of 4800, 7200 and 9600. The active reverb zone went from 8 to 0 to 8, then from 13 to 0 to 13. This checks audio routing, not acoustic fidelity.
- The existing campaign regression passed both map spawns and pickup consumption. The file test ran separate processes and recovered the older intact copies after a truncated checkpoint and altered settings.

Run from the root after building the ROM and symbols. For emulator tests install Pillow and place the DeSmuME libretro core at tooling/desmume_libretro.so.

```sh
sh tests/save_game_test.sh
export PYTHONPATH=tools
python3 verification/menu77/test.py
python3 verification/menu77/sights.py
python3 verification/menu77/virtual_card.py write
python3 verification/menu77/virtual_card.py read
```
