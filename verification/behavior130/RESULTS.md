# R130 · NyLeve behaviour

The requested R128 behaviour work follows R128 crate debris and R129 flare animation. Both earlier fixes remain in this build.

## PC script and map comparison

* **Nali.uc** — NyLeve's Levit Nali (699) uses Ambushing and has no matching ambush point or HomeBase. He stays in place on Easy and Medium until frightened. He selects the closest visible hostile, reassesses when it dies, backs away from close threats and prefers cover away from pursuit. A pursuer crossing the escape route forces a change of heading. The Nali can recover five health and fade after escaping out of sight. Only death activates CFMantaNali.
* **NaliRabbit.uc and Bird1.uc** — Rabbits flee on contact with a player or scripted creature. Nearby rabbits jump away from the shot origin when a rabbit is killed. Grazing pulls them back within their own WanderRadius. Meandering birds choose destinations inside CircleRadius. Injury interrupts circling.
* **BiterFishSchool.uc and HorseFlySwarm.uc** — School and swarm leaders pick headings relative to their current position and reverse when blocked. Fish remain water constrained. Passive schools retain their existing nonaggressive behaviour.
* **ScriptedPawn.uc and Brute.uc** — The exported FS and FS2 AlarmPoints include bStrafeTo and bAttackWhilePaused. LesserBrute3 faces the player on approach, pauses for a second at each point, and fires at PoorGuy first and the visible player second. The firing cursor survives saving between shots. Losing and regaining awareness no longer repeats FirstHatePlayerEvent.

NyLeve has no authored HomeBase territory to enforce on monsters. This port uses local navigation candidates for refuge, deterministic wildlife headings and sampled DS animations. The scripted pauses use a two-hand StillFire sequence with a nine-tick transition. They do not select a separate close-range GutShot. Timing is quantized to the AI update interval.

## Checks

* [Host log](host.log) covers 14 test programs including the retail map, save and restore, dispatchers, factories and population gates. [The new regression test](../../tests/behavior130.c) checks exported alarm fields and uses controlled scenes to isolate shot direction, save continuity, single alert, threat replacement, rabbit contact, grazing and bird bounds. It also passed [ASan, UBSan and leak detection](sanitizers.log).
* [melonDS log](emulator.log) covers Vortex and NyLeve on all four difficulty levels. The test selects difficulty through the menu and uses the map shortcut. It checks actor enable flags and renderer diagnostics. The encounter logic was tested on the host. This was not a physical DS run or a frame-by-frame PC comparison.

Run the difficulty check with the melonDS libretro adapter and the matching [symbols](symbols.txt).

```sh
for skill in 0 1 2 3; do
    SKILL=$skill PYTHONPATH=verification/render121 python3 -c 'import libretro_session,runpy;runpy.run_path("verification/encounters107/difficulty107.py")' \
        --rom "$ROM" --symbols verification/behavior130/symbols.txt --core "$CORE" --out "build/skill-$skill"
done
```

ROM SHA-256 `2a06fd92ac9a70b2d2e0eeeffb51174762518ed240c6e2f2e917003c799d30ad`
