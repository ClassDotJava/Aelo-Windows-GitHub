# Contributing

Build and release tools live in [developer/](developer/). Start with [the build guide](docs/BUILDING.md). The files in `source/` form the
current update to the upstream viewer revision pinned in `source-lock.json`.

Keep changes focused, preserve upstream license notices, and run the checks
relevant to the affected feature. Update the corresponding source checksum when
changing a locked file. Platform builds are started manually from Actions.

For bug reports, include the Aelo version, operating system, steps to reproduce,
expected result and observed result. A screenshot or relevant log excerpt helps.
