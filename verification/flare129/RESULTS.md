# R129 flare animation

NyLeve loaded a single frame of FireEffect8 and skipped the shared animation update. Both maps now read the eight existing 64×64 frames and update the same texture slot at 12 frames per second. NyLeve keeps 32 KiB of frame data in main RAM because its models occupy the Vortex staging area. Map travel disconnects the stream before freeing its buffer. The upload budget stays at three copies per VBlank.

[NyLeve flame loop](flare.gif) shows the eight sampled melonDS top screens at the target playback rate.

| Staged scene | R128 distinct flame frames | R129 distinct flame frames |
| --- | ---: | ---: |
| Vortex | 8 | 8 |
| NyLeve | 1 | 8 |
| Return to Vortex | 8 | 8 |

The test holds a lit flare and camera still, advances the simulation clock by five ticks per sample and compares a 35×14 region over the flame. Every loop returned to its first image. No VRAM registration, addressing or geometry overflow and underflow errors were reported. The weapon lighting and Vortex logic host tests also passed. This checks animation and map travel in emulation, without measuring frame pacing on hardware.

Run from the project directory with the matching ROM and symbols.

```sh
python3 verification/flare129/flare.py --core "$CORE" --rom "$ROM" --symbols build/symbols.txt --out build/flare-test
```
