# R53 · Extended world strip generation

R51 was the most recent available baseline. R53 searches up to 255 map faces ahead in the same material class, resolves links in either traversal direction and continues compatible triangle and quad strips beyond pairs. Nearby matches keep the original byte format. Longer matches use a sparse table of up to 15 entries per 64 faces. If memory is unavailable, the renderer can use short links alone or independent faces.

The renderer preserves face order. Shared corners must match in position, UV and light tag. Material and fog batch boundaries, the fan panel, masked surfaces and active flash overrides prevent unsafe joins. Selection still budgets full faces. The change reduces submitted vertices without raising the hardware limits.

## DeSmuME measurements

84 Vortex views, including two effects probes. Totals count one completed draw per pose.

| Measurement | R51 | R53 |
|---|---:|---:|
| Vertices saved by world strips | 7,324 | 9,132 |
| All submitted vertices | 281,572 | 279,764 |
| Peak sampled vertices | 5,422 | 5,354 |
| All submitted polygons | 132,943 | 132,943 |
| Peak sampled polygons | 2,033 | 2,033 |
| Prop selections | 330 | 330 |
| Mover selections | 521 | 521 |
| Static depth mismatches | 488 | 488 |
| Minimum free RAM in bytes | 1,234,624 | 1,232,640 |
| Recorded GPU overflows and underflows | 0 | 0 |

Strip savings rose 24.7%. Total submitted vertices fell 0.64%. 78 views improved and six were unchanged. Every vertex delta matched the strip counters. The selected world faces, sorted order, movers and props matched in every baseline comparison. No view gained a static depth mismatch. The same 488 mismatches remain. GPU registers are sampled every sixth render.

On the first completed draw per pose, visibility and submission together took 58,221 timer ticks in R51 and 58,222 in R53. Submission alone rose from 29,695 to 30,005 ticks. No FPS improvement was established. Minimum reported free RAM fell 1,984 bytes. The sparse table uses 1,742 bytes in Vortex and 1,518 in Nyleve.

## Checks and limitations

The independent host decoder validated 3,343 Vortex and 3,549 Nyleve links in both directions. It reconstructed the selected Vortex streams and checked winding, positions, UVs and lighting tags. The longest candidate run was five faces. The replay in strips.csv counts possible joins before runtime effect and batch exclusions. Use comparison.csv for actual savings.

The handle captures matched exactly. In separate R53 runs with links enabled and disabled, all 84 vertex differences matched the counters. Only 15 screen captures were pixel-identical. Brightness differences also occurred in repeat captures with strips left enabled. This prevents a claim of pixel equivalence. In the additional same-session toggle test, view 66 changed by 24 polygons after a camera nudge and seven further draws. That did not occur in the matched R51 and R53 measurements. The cause remains unconfirmed. See paired.csv and control.csv. The control keeps strips enabled in both samples.

The host regression suite passed. No continuous walkthrough or physical console test was performed. Nyleve received host geometry checks only.

## Reproduction

Run bash verification/vortex53/validate.sh in the built project with the included views.json.gz. The emulator scripts use PYTHONPATH=tools and the DeSmuME libretro core. Use sync.py and cold.py with revision 51 or 53, then visual.py off, paired.py, control.py, report.py and compare.py. Historical ROMs must be built separately if absent.

ROM SHA-256 `1cda26a628d1f45d4b0e102d445c68932479f47e7bd84f559ef17b75efc9ac72`
