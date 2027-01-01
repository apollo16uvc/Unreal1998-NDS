# R137 · NyLeve fish and horseflies

## PC reference

The audit compared the four class scripts with the embedded text in the local version 61 UNreal.u PC package, checked the AmbientFish and Firefly model vertices and animation poses, and used NyLeve's exported actor properties. The package version identifies the asset format. This was a script and map comparison without a side-by-side run of the retail PC executable. See [asset checks](assets.log). With the model bank staged, run `python3 tools/wildlife137.py /path/to/UnrealEngine` to repeat the checks and generate the skins and sound.

| NyLeve actors | Count | Radius in PC units | Behaviour |
|---|---:|---:|---|
| HorseFlySwarm1 and 0, slots 631 and 632 | 6 and 5 | 120 and 128 | Activate on sight and follow a player on land |
| BiterFishSchool5, slot 692 | 12 | 500 | Hard and Unreal difficulties only |
| BiterFishSchool4, slot 781 | 10 | 512 | Hunts swimmers |
| BiterFishSchool1 and 0, slots 841 and 847 | 7 each | 512 | Both hunt swimmers despite ATTITUDE_Ignore |

### BiterFish

The old importer treated AttitudeToPlayer 4 as a substitute for bNonAggressive. BiterFishSchool.SeePlayer sets Enemy directly. The swimming and contact code uses bNonAggressive, which neither of those pools sets. An explicit non-aggressive school still disables attacks.

- Schools add up to three fish every 0.1 seconds. Individuals choose between approaching a swimmer and swimming around the school. They accelerate toward a 180-unit/s top speed, pause between destinations and return to stasis out of sight.
- A new contact inflicts two base damage. Continuous overlap cannot repeatedly inflict damage. The PC Touch handler keeps the Swim1 animation running. Each swim leg uses an independent playback rate from 0.70 to 1.69 times the eight-frame sequence. The six 64×64 Jfish21–26 skins replace the shared single appearance.
- Stranded fish hop and flop, can die on land and resume swimming on re-entry. Damage below zero health produces a floating body. A hit taking a live fish below −20 produces a blood spurt instead. School casualties persist through saves.

### HorseFly

Flies pick their own upward-biased destinations around a moving leader. They fly at up to 200 units/s, avoid water and regroup when separated by solid geometry. They have no blocking or projectile collision. After loss of sight each arriving fly has a 10% chance to disperse. The four Flying poses play at 30 frames/s. The FlyBuzz loop uses the PC radius of 200 units and base volume of 64.

### Verification and limits

- All 32 host test programs passed with AddressSanitizer, UndefinedBehaviorSanitizer and leak detection. [Test log](sanitizers.log)
- [The melonDS probe](probe.py) booted the shipping ROM and entered NyLeve. It controlled player position and muted music and disabled nearby Brutes to isolate the encounters. Swarm 631 reached six flies. The mixed audio correlated with FlyBuzz at 0.050 and 2.495 seconds. The buzz stopped outside the swarm. School 841 reached seven fish and health dropped from 100 to 88. [Probe output](probe.log)
- NyLeve used 518,784 of 524,288 texture bytes. The probe found no VRAM registry or address errors, audio load errors, GPU overflows or underflows.
- [River swarm](flies_close44.png) · [Fish school](fish24.png) · [Fish close up](fish_close8.png)
- The DS staggers movement at 20 Hz and uses fixed-point collision and line-of-sight approximations. It shares one positional buzz channel among flies, prioritizing the loudest source. Temporary paths and member appearances regenerate after loading. The emulator test sampled two controllers and did not cover a physical DS.

ROM SHA-256 `5574b1d109852e3b50be18a51f48e3db4a848af1cc38a5f77f8d797fb8f64c8d`
