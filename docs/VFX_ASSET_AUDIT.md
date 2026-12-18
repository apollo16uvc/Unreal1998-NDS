# Vortex SFX, VFX and missing-asset audit

The walkthrough exposed real missing behavior and an incorrect transparency
conversion. The changes below address those defects in the native DS build.
They do not establish full original Unreal visual/audio fidelity.

## Black rectangles and missing translucency

The original explosion uses STY_Translucent: black contributes no light,
regardless of palette index. The old DS RGB256 path made only index zero
transparent. In the first imported explosion frame, 642 of 1,024 pixels use
black at index one; other nonzero entries are also black after RGB15 conversion.
They were rendered as opaque black. This is the cause of the rectangular border.

Explosion, blue impact and smoke animations now use DS A5I3 per-pixel alpha.
Alpha comes from maximum RGB intensity; colors are unpremultiplied and reduced
to an eight-color palette. Every black texel gets zero alpha. This approximates
Unreal's screen blend using DS alpha blending. Colored destination attenuation
and color precision differ from the PC renderer; this is not an exact blend.

The world importer also discarded PF_Translucent. It now preserves that bit,
creates separate opaque/translucent material variants when one texture is used
in both ways, and uploads translucent BSP/mover materials with A5I3 alpha.
Vortex has 101 material variants, including 11 translucent variants; NyLeve has
91, including seven. Masked textures retain their original binary treatment.
Modulated materials still require their own faithful implementation.

The opacity comparison uses a fixed camera and the same original animation
frame in two isolated, paused renderer diagnostics. Those diagnostics set
camera/effect state explicitly. They are separate from the input-only gameplay
recording and are not evidence of campaign progression.

## Restored effects, meshes and sounds

- Smoke generators now display eight original SmokeGray animation frames,
  replacing the static SmokePuff43 placeholder used by the generator's editor
  representation. Explosion and blue impact retain their original eight frames.
- The native ThingFactory subset now supports Vortex's PHeart prototype,
  matching Spawnpoint tags, capacity, maximum simultaneous items, intervals,
  covert checks and repeated production after debris expiry. The animated
  six-frame PHeartM mesh and original Jmisc1 skin are imported.
- BreakingGlass creates original Glass1 through Glass11 shard meshes using
  the map's particle count/size and its three authored glass/screen skins.
  Explicitly silent BreakingSound overrides are respected. Fragments fall,
  bounce against BSP and play original tink samples. This is bounded native
  particle physics, not the complete original fragment actor implementation.
- Five original gib impact samples and two glass tink samples are added,
  bringing the actor-sample catalog to 104. PlayAmbientSoundEffect now uses
  its Sound property and maintains an ambient override; it previously queued
  the wrong, often empty AmbientSound field.
- Flare0 and Wire0 were dropped entirely because one procedural texture slot
  could not be decoded. Their solid portions now import: 24 flare triangles
  and 104 wire triangles. Their 12 and eight procedural glow triangles remain
  excluded and are explicitly listed in the conversion report. Flare pickup/
  use behavior is still unfinished. Placed Vortex instances increase to 60
  with 23 skin textures.

Debris has 32 bounded slots and a separate 96-polygon rendering reservation.
This avoids taking room geometry back from the corrected world allocation.
The resource test counts 164,096 texture bytes, 59,680 palette bytes and
conservative input maxima of 2,003 polygons and 6,065 vertices. These payload
and submission bounds do not prove GPU clipping behavior, peak heap use or
physical DS performance.

## Remaining omissions

Some visible models are still omitted by the geometry budget even when their
assets were successfully imported. General visibility/LOD work remains needed.
The three Vortex procedural material fallbacks, the excluded flare/wire glows,
original lightmaps and dynamic illumination are unfinished. Explosion children,
complete smoke variations, blood trails/decals, other gib families and complete
enemy animation sound notifications remain incomplete. Weapon animation and
sound states are still native subsets. The port does not execute a general
UnrealScript VM or every original factory class.

## Verification

The sanitizer-enabled native tests cover PHeart factory spawning/capacity,
falling/bouncing, glass creation, event forwarding and absence of false blast
damage. The complete native route reaches the original NyLeve URL, creates
five gibs and 28 shards, and records zero unhandled event recipients along
that route. That counter does not imply complete actor fidelity.

Alpha regression tests exercise black at multiple nonzero palette indices,
dark edge intensity and preservation of background pixels. Material-variant
checks prevent translucent and opaque uses from sharing the wrong encoding.
Both retail converter fixtures pass. The paused renderer comparison also
visually confirms removal of the black rectangle.

The full input-only emulator walkthrough is preserved independently of the
paused rendering diagnostics. Final run results and the ROM hash are recorded
in the accompanying walkthrough validation JSON.

Reproduce from the supplied local game assets:

```sh
python3 tools/build_assets.py --iso /path/to/unreal.iso --source /path/to/UnrealEngine --asset-root /path/to/extracted-assets
make docker
make docker-symbols
make test
python3 tests/export_test.py
python3 tools/vortex_walkthrough.py --out build/my-vfx-walkthrough
python3 tools/analyze_vortex_walkthrough.py build/my-vfx-walkthrough
```
