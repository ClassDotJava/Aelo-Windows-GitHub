# Building Aelo Viewer

The build tools fetch the exact Second Life revision recorded in
`source-lock.json`, verify the files in `source/`, and apply the current Aelo
source update. No historical upgrade patches are required.

Build and release tools are grouped under `developer/`. Run the commands below
from the repository root.

## Windows

Use Windows x64 with Git, Python 3.12, Visual Studio 2022's Desktop development
with C++ workload, and NSIS 3.

Create the installer with `py -3.12 developer/build_aurexa.py --installer`. For subsequent
local builds, use `py -3.12 developer/build_aurexa.py --incremental`. Outputs are written
to `dist/`.

On GitHub, open **Actions → Build Aelo for Windows → Run workflow**. Select
`build` and one compiler job. The `Aelo-Windows-x64` artifact contains the setup
executable, matching source archive and checksums.

## macOS

Use a Mac with full Xcode 26.3 or newer and Python 3.12. From the Mac repository:

```sh
python3 developer/build_macos.py --validate-kit
python3 developer/build_macos.py --incremental --jobs 2
```

On GitHub, open **Actions → Build Aelo for macOS → Run workflow**. Use
`macos-15-intel`, mode `build`, automatic compiler jobs and incremental rebuilding.
Leave the optional Xcode cache off for the first run. Each architecture uses
two compiler workers on a separate runner. The packaging job checks both
archives, combines the Intel and Apple Silicon executables and validates the
universal app before signing. Download **Aelo-macOS** for the DMG, matching
source archive and checksums.

Choose **Re-run failed jobs** within three days to reuse successful builds.
The two temporary `mac-app-` archives are intermediate files. After a workflow
change, start a fresh run on the updated branch. If only packaging changed, enter
the finished run's number under **Skip compiling** to package it without
compiling again.

The default Mac workflow uses ad-hoc signing. Public signed distributions require
Developer ID signing and notarization. See the options in
`python3 developer/build_macos.py --help`.

## Build reproducibility

Keep `source/` and `source-lock.json` from the same commit. Keep build caches and
downloaded dependencies outside version control. The packaging tools generate
a matching source archive for each installer or disk image.
