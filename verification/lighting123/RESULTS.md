# R122 atmosphere and R123 model lighting

The combined ROM is R123. The previous R122 waterfall release remains the reference build. The comparison uses the same fixed cameras and poses on the melonDS DS libretro core. The first-person weapon is equipped through emulator memory. The shots are staged to hold the flash at its brightest tick.

## Far preset

| View | R122 waterfall release | R123 |
| --- | --- | --- |
| NyLeve ridge | ![Old ridge](r122/ridge.png) | ![New ridge](r123-2/ridge.png) |
| Submerged camera | ![Old pool](r122/pool.png) | ![New pool](r123-2/pool.png) |
| Automag flash | ![Old shot](r122/shot.png) | ![New shot](r123-2/shot.png) |
| Vortex doorway | ![Old ship](r122/door.png) | ![New ship](r123-2/door.png) |
| Castle | ![Old castle](r122/castle.png) | ![New castle](r123-2/castle.png) |

## Distance and atmosphere

The four presets retain their clip distances. A curved fog ramp starts clear, builds through the middle distance and levels off near the cutoff. The sky gradient uses the existing quad and texture. The castle follows the storm colour. NyLeve uses the camera's water zone and interpolates its horizon colour between daylight, cave and pool. The water blend can reverse before the eye finishes crossing the surface. Full immersion takes 12 VBlanks, about 0.2 seconds. A full cave transition takes 18 VBlanks, about 0.3 seconds.

| Preset | Flyby | Ship | Ridge | Water | Mean blue on slope |
| --- | --- | --- | --- | --- | ---: |
| [Short](r123-0.log) | [Castle](r123-0/castle.png) | [Door](r123-0/door.png) | [Ridge](r123-0/ridge.png) | [Pool](r123-0/pool.png) | 108.5 |
| [Medium](r123-1.log) | [Castle](r123-1/castle.png) | [Door](r123-1/door.png) | [Ridge](r123-1/ridge.png) | [Pool](r123-1/pool.png) | 70.9 |
| [Far](r123-2.log) | [Castle](r123-2/castle.png) | [Door](r123-2/door.png) | [Ridge](r123-2/ridge.png) | [Pool](r123-2/pool.png) | 35.6 |
| [Unlimited](r123-3.log) | [Castle](r123-3/castle.png) | [Door](r123-3/door.png) | [Ridge](r123-3/ridge.png) | [Pool](r123-3/pool.png) | 24.5 |

The blue channel measures how much the selected hillside picks up the cool haze in this view. The sampled pool region stayed between 73.7 and 73.8 across the presets. The [comparison script](compare.py) gives the pixel bounds and checks the changes on a 0–255 scale.

## Dynamic lighting

- Characters and decorations use their current pose, including rotating and reduced-detail meshes. Their two strongest nearby lights are evaluated per vertex. Further sources contribute at the model probe. The renderer keeps the existing eight-light limit, zone checks, baked surface references and protected shaft silhouettes.
- The Automag emits a three-tick warm flash. Both guns sample from eye to muzzle at nine points. The held weapon also picks up the water tint. In the Far shot, the barrel region averaged 32.3 red versus 22.3 previously. The enemy region gained 2.9 red from idle to flash versus 0.6 previously.
- Lit mover faces use their transformed vertices, including strip continuations and quads. Buried origins retain their existing surface probe. Glass, electrical arcs and the self-lit sonar display keep their material treatment. Flyby fixtures respond to the nearby flame cycle.
- These are vertex and probe approximations. A small light between widely spaced corners can be understated. The DS fog table has 32 entries and distant geometry can still show bands. Physical DS performance and appearance have not been verified.

## Reproduction

Build from the source archive, install Pillow and set CORE to the path to the melonDS DS libretro core. Run from the project root. The camera harness uses the renderer probe and the matching build symbols. The saved R122 captures were made on the original waterfall ROM with its own symbols.

```sh
make test
v=verification/lighting123
for i in 0 1 2 3
do
    MODE=$i python3 "$v/probe.py" --core "$CORE" --out "$v/r123-$i"
done
python3 "$v/compare.py"
python3 verification/waterfall122/probe.py --core "$CORE" --out build/flow
python3 verification/waterfall122/probe.py --solid --core "$CORE" --out build/flow-solid
python3 verification/render121/probe.py --core "$CORE" --out build/check-render
```

## Verification results

The clean BlocksDS rebuild matched the incremental ROM byte for byte. Its SHA-256 is `5acd0c86dc3b332aa8a8b3977f9ac6cf495c1859a510fbc8096fe50a104eeebb`.

- The [host suite](host.log) passed with address and undefined-behaviour sanitizers. The [additional model sampling test](model.log) sampled 60 of 60 Vortex props and 30 of 35 mover centres. The separate mover test covered all 45 lit opaque key positions, including five using surface fallbacks.
- The [renderer sweep](renderer.log) passed 41 fixed camera cases. The largest sampled hardware counts were 1,979 polygons and 5,277 vertices. No tested frame reported geometry overflow, underflow, VRAM errors or missed eligible enemies. [Selected captures](renderer/) include overlapping blasts, glass and foliage.
- Both [normal](waterfall-normal.log) and [diagnostic](waterfall-solid.log) runs passed all nine waterfall views. The cyan coverage counts match R122 at every pose.
