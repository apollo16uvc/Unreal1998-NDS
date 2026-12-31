# R114 verification

The clean native BlocksDS build from the supplied inputs matched the R113 ROM byte for byte. The SHA-256 for both revisions is `082e043c2d6b92350ae2fb133e758b134cff55e28368425b6eb68e882b90c7ac`. R114 changes host verification and build metadata only.

## Coverage

| R107 finding | R114 check |
| --- | --- |
| F08 · Stale or missing fixtures | The default suite reads Entry.unr, weapon UVs, textures, mirror flags and audio from staged inputs. Missing required files fail the run. |
| F09 · Indexed geometry | Each map expands to a dense fixture and repacks byte for byte. The face and hull plane streams also match independent SHA-256 digests from the original dense maps. |
| F21 · Leaked test maps | Skaarj and prop physics tests unload their maps after campaign teardown. The sanitizer runner enables leak detection and halts on memory or undefined behaviour errors. |

The geometry test uses the runtime plane accessors, checks both invalid index tables, and compares logical geometry before and after releasing upload data. It alternates Vortex and NyLeve eight times for each storage format. As a negative check, changing the first face or hull index to a different valid index in a private copy of either map failed the corresponding stream check in all four cases.

The asset tests verify 141 staged effects, 26 direct effects, three module records, eleven 128×128 NyLeve sky layers, the Vortex mirror flags for 104 source triangles, and crop coordinates for 138 world faces, 24 mover faces and 292 pistol triangles.

## Reproduce

From the standalone source archive, install the packages in `requirements-assets.txt` and use the project's BlocksDS SDK and a host compiler with sanitizer support.

```sh
python3 rebuild.py 114 --native --inputs inputs.zip
make test
```

[Full host log](host.log) includes 36 instrumented C runs, the enemy and world budget tests, save recovery and asset checks. The archived R77 save writer exercises compatibility when present and is included in this source bundle. No emulator or physical hardware run was needed for the unchanged ROM. These checks cover host memory use and build data. They cannot detect every DS-only issue.
