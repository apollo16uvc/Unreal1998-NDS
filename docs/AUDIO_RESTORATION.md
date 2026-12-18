# Vortex sound restoration

Release ROM SHA256: `d6a9b47c6fd07829ca5e35cc44808862c61421aaf79b9f1dcb92e8bba0ba8ca8`.

Several apparent missing assets were playback problems. Ordinary actor one-shots incorrectly used ambient sound volume/radius/pitch, quiet loops competed with foreground cues, and the sample loader could fail even when the cache's byte estimate suggested enough space. These fixes improve existing cues and add missing player sound hooks; they do not complete every Unreal sound-producing behavior.

## Changes

- Separate ordinary transient parameters from ambient parameters. Ordinary one-shots use Unreal's default transient volume, 1600-unit radius and pitch 1. DynamicAmbientSound retains its explicitly scripted volume/radius behavior. Neither current map has explicit TransientSoundVolume overrides.
- Admit the two loudest ambient sources and duck them briefly for foreground events. Prioritize scripted events over incidental sounds and ambience.
- Increase the actor cache from 12 to 16 entries, with a 768 KiB original-WAV-byte budget. This is a cache accounting estimate, not exact resident decoder memory. Reclaim idle samples according to measured free main RAM and retry real Maxmod allocation failures. Preserve a post-load 128 KiB free-RAM guard.
- Queue failed foreground requests for bounded retries, up to two seconds. Check playback handles instead of counting unsuccessful starts as played.
- Coalesce requests for the same wave within six simulation ticks, approximately 100 ms. Prefer the louder emitter's position. Under pressure, interrupt lower-priority actor voices to admit important cues.
- Add original generic landing impact, male landing grunt, three male pain samples and male death sample. Pain/death/grunt samples load on demand. Correct the existing step set to the male metal samples. Original PCM rates and bit depths are retained.
- Expose audio counters in read-only emulator telemetry. The recording controller also handles falling onto the lower execution deck without repeatedly jumping at an unreachable upper waypoint; map physics and lift timing are unchanged.

Implementation: `source/main.c`, `tools/export_audio.py`, `tools/vortex_walkthrough.py`. Verification helpers: `tools/verify_player_audio.py`, `tools/verify_announcement_audio.py`, `tools/audit_audio_replay.py`.

## Final complete-run results

`build/vortex-audio-release-final2/` contains the recording, summary, metrics and compressed telemetry. The controller used ordinary buttons/touch with read-only RAM feedback: no memory writes, event injection, save states, inventory changes or debug map switching.

The run completed Vortex and reached NyLeve in 4:42, visited the execution room and armoury, acquired 100 armour, fired the pistol and remained alive. All 13 completion/resource checks passed, including matching ROM hash and no reported geometry overflow/raster underflow. The MP4 has stereo sound and both DS screens side by side at 512x192; 15 encoded frames/second, 6,109,918 bytes.

| Audio counter | Result |
|---|---:|
| Actor one-shot requests | 259 |
| Outside playback radius | 81 |
| In-range logical requests serviced | 178 |
| Requests expired without service | 0 |
| Serviced by coalescing with a recent identical wave | 53 |
| Independent actor playback starts | 125 |
| Lower-priority voice interruptions | 6 |
| Retry attempts | 39 |
| Transient handle failures before recovery | 59 |
| Allocation failures recovered through additional reclamation | 16 |
| Landing hooks observed in sampled run telemetry | 39 |
| Maximum admitted ambient sources | 2 |

Accounting is 259 = 178 serviced + 81 out of range. Zero expiry means all eligible requests in this tested route were represented, including shared playback. It does not mean every simultaneous PC voice or each clip's complete tail was reproduced. The failure/retry counters count attempts, not distinct permanently missing cues.

Average rendered rate was **19.17 FPS**, below the 30 FPS goal. Minimum estimated free main RAM was **195,992 bytes (191.4 KiB)**, compared with 455,264 bytes in the earlier memory-release run. These are whole-run minima at different moments, not an isolated allocation comparison. The larger audio cache restores cues at a material RAM cost. Minimum ARM7 free RAM was 44,624 bytes. Vortex texture/palette payload remains 294,144 / 34,800 bytes; graphics resolution and lighting policy are unchanged.

## Additional validation

- Host suite: 36 PASS results, including asset/resource budgets; native ROM built successfully with the existing warnings-as-errors configuration.
- Separate native emulator hook test observed two landings, two pain events and one death. Damage events were deliberately injected in that isolated test; it is not the input-only gameplay run and verifies hook execution rather than all audible mixes.
- Independent waveform matching found the original `VRikers.final6a` voiced excerpt in the final recording at 173.64 seconds, correlation 0.937. The earlier memory-release recording also contained that excerpt, at correlation 0.494; this supports clearer representation of this particular cue, not a universal fidelity score or proof that the entire announcement plays uninterrupted.
- Final metrics: `build/vortex-audio-release-final2/metrics.json`; counters: `build/audio-validation.json`; hook results: `build/player-audio-test.json`; waveform results: `build/announcement-waveform-test.json`.

## Remaining gaps

Sounds tied to unfinished Skaarj combat/death, carcasses and gibs, flare use, mesh animation notifies and some inherited actor behaviors still need their gameplay systems implemented. The campaign catalogue contains the 57 explicit Vortex sound references, but this does not cover every sound inherited from Unreal classes. Zone reverb, occlusion and full PC multi-source mixing remain incomplete. Ambient layering is deliberately limited to two sources, and voice preemption/coalescing can shorten or combine overlapping sounds.

No lighting effects were added. This release improves Vortex sound coverage; it is not a claim of a complete PC-faithful audio implementation.

Build: `python3 tools/build_sdk_low_disk.py all symbols`. Asset export requires the original game packages/reference files, which are excluded from the source archive.
