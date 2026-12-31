# Unreal 1998 for Nintendo DS

[Download R130 ROM](https://raw.githubusercontent.com/apollo16uvc/Unreal1998-NDS/main/unreal-ds-130.nds) · [Source archive](Unreal-DS-130-Source.zip) · [Verification](verification/behavior130/RESULTS.md) · [Revision notes](REVISIONS.md)

This work-in-progress port includes the castle flyby, Vortex Rikers and NyLeve Falls. It includes three save slots, persistent settings, loading screens, four difficulty levels, adjustable draw distance, five crosshair choices and a room reverb switch.

R130 improves Nali retreat, wildlife reactions, territorial movement and scripted Brute attacks. It includes the [R128 crate debris](verification/crate128/RESULTS.md) and [R129 flare animation](verification/flare129/RESULTS.md) fixes.

The game opens the main menu automatically during the castle flyby. Tap **Stats** or press **Select** for diagnostics. Tap again to return. Press **Start** during play to pause. Use **New Game** to select difficulty. **Save Game** is available while paused. **Load Game** is available from the title and pause menus.

For persistent saves, enable a writable homebrew SD image in your emulator or use a DLDI-enabled flashcart or DSi SD card. Keep the same card between sessions. If the menu shows **Session only**, saves last until shutdown.

![R80 castle flyby and main menu](verification/menu80/startup.png)

R130 passed melonDS difficulty checks for Vortex and NyLeve on all four settings. Difficulty affects damage and which actors appear. Physical DS operation remains unverified.

## Build R130

Use Python 3 and Docker from the project root. The build script checks generated inputs, uses the pinned BlocksDS image and compares the resulting ROM with the expected SHA-256.

```sh
python3 rebuild.py 130 --inputs inputs.zip
```

With a matching local BlocksDS toolchain, add `--native`. To verify an existing ROM named `unreal-ds.nds`, run `python3 rebuild.py 130 --verify-only`. The [R130 checksums](R130-SHA256SUMS.txt) cover the release downloads.

## Earlier releases

[R95](https://github.com/apollo16uvc/Unreal1998-NDS/releases/tag/R95) added four draw distances and atmospheric fog.

[R85](https://github.com/apollo16uvc/Unreal1998-NDS/releases/tag/R85) improved Vortex frame pacing and collision checks.

[R80](https://github.com/apollo16uvc/Unreal1998-NDS/releases/tag/R80) added menu-first startup.

[R77](https://github.com/apollo16uvc/Unreal1998-NDS/releases/tag/R77) introduced campaign saves and persistent settings.

[R53 and its historical archives](https://github.com/apollo16uvc/Unreal1998-NDS/releases/tag/R53) remain available. The [R53 build instructions](https://github.com/apollo16uvc/Unreal1998-NDS/blob/R53/README.md) explain how to restore the earlier source tree.

## Earlier project notes

Working together with ChatGPT Astra to make a Nintendo DS port of Unreal 1998
Thought some here might find it interesting to follow!
Should be easy to follow right now.
Uploaded Rev.21 on 12/12/2026; involving screenshots, build package, source code and .NDS ROM file.
Cheers!
