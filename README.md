# Unreal 1998 for Nintendo DS

[Download R77](https://github.com/apollo16uvc/Unreal1998-NDS/releases/tag/R77) · [Controls and verification](verification/menu77/RESULTS.md) · [Revision notes](REVISIONS.md)

This work-in-progress port includes the castle flyby, Vortex Rikers and NyLeve Falls. R77 adds three save slots, persistent settings, loading screens, four difficulty levels, adjustable draw distance, five crosshair choices and a room reverb switch.

Tap **Menu** during the flyby or press **Start** during play. Use **New Game** to select difficulty. **Save Game** is available while paused. **Load Game** is available from the title and pause menus.

For persistent saves, enable a writable homebrew SD image in your emulator or use a DLDI-enabled flashcart or DSi SD card. Keep the same card between sessions. If the menu shows **Session only**, saves last until shutdown.

![R77 difficulty, video, audio, save, load and restoration screens](Menu-77.png)

DeSmuME tests covered both maps and a restart with a virtual FAT16 card. Physical DS operation remains unverified. Difficulty affects combat damage. The maps currently share their actor placements across difficulty levels.

## Build R77

Use Python 3 and Docker from the project root. The build script checks generated inputs, uses the pinned BlocksDS image and compares the resulting ROM with the expected SHA-256.

```sh
python3 rebuild.py 77 --inputs inputs.zip
```

With a matching local BlocksDS toolchain, add `--native`. To verify an existing ROM named `unreal-ds.nds`, run `python3 rebuild.py 77 --verify-only`. The [R77 checksums](R77-SHA256SUMS.txt) cover the release downloads.

## Earlier releases

[R53 and its historical archives](https://github.com/apollo16uvc/Unreal1998-NDS/releases/tag/R53) remain available. The [R53 build instructions](https://github.com/apollo16uvc/Unreal1998-NDS/blob/R53/README.md) explain how to restore the earlier source tree.

## Earlier project notes

Working together with ChatGPT Astra to make a Nintendo DS port of Unreal 1998
Thought some here might find it interesting to follow!
Should be easy to follow right now.
Uploaded Rev.21 on 12/12/2026; involving screenshots, build package, source code and .NDS ROM file.
Cheers!
