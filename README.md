# Unreal 1998 for Nintendo DS

[Download R53](https://github.com/apollo16uvc/Unreal1998-NDS/releases/tag/R53) · [Test results](verification/vortex53/RESULTS.md) · [Revision notes](REVISIONS.md)

This work-in-progress port focuses on Vortex Rikers. R53 extends triangle and quad strips across compatible world surfaces. In 84 DeSmuME views it submitted 1,808 fewer vertices than R51. The tests showed no measurable FPS improvement. The full campaign and physical DS operation remain unverified.

![R51 and R53 compared at three Vortex viewpoints](verification/vortex53/comparison.png)

## Build R53

Use Python 3 and Docker from the repository root. The build script checks the generated inputs, uses the pinned BlocksDS image and compares the resulting ROM with the expected SHA-256.

```sh
python3 rebuild.py 53 --inputs inputs.zip
```

With a matching local BlocksDS toolchain, add `--native`. To verify an existing ROM named `unreal-ds.nds`, run `python3 rebuild.py 53 --verify-only`.

## Recover the revision history

Extract `Unreal-DS-11-Build-Kit.tar.xz` into a clean directory, then extract `Unreal-DS-53-Source-Update.tar.xz` from the R53 release into the same directory. Merge the two `unreal-ds` folders and replace matching files. Run the build command there. The cumulative kit contains historical revisions that are not in the current source tree. R51 was the last available build before R53.

## Earlier project notes

Working together with ChatGPT Astra to make a Nintendo DS port of Unreal 1998
Thought some here might find it interesting to follow!
Should be easy to follow right now.
Uploaded Rev.21 on 12/12/2026; involving screenshots, build package, source code and .NDS ROM file.
Cheers!
