---
id: test-instance-captures-land-in-the-user-folder
title: An isolated test instance still writes its captures into the user's captures folder
status: open
priority: high
scope: src/FileSystem.cpp, tools/mcp-conformance.py
opened: 2026-12-12
tags: [tooling, mcp, file-system, test-instance]
---

# An isolated test instance still writes its captures into the user's captures folder

## Why

A test run that isolates an instance with `--config-directory` and `--cache-directory` (the MCP token / discovery-file
runtime script does, one directory set per scenario) still writes into the REAL user data directory: every file built
from `FileSystem::userDataDirectory("captures")` lands in the user's captures folder. The command line can force the
config, cache and data directories (`src/FileSystem.cpp`, `--config-directory`, `--cache-directory`,
`--data-directory`), but not the user data directory.

Observed 2026-12-12 (macOS, Release): `tools/mcp-conformance.py --discovery`, run once per scenario, left 4 files in
the user's captures folder after two scenarios:

- two screenshots, because `test_screenshot()` executes `Renderer_screenshot`; the docstring calls this tool
  non-destructive because it "only writes a capture file";
- two `gpu-memory-<seconds>.json` reports, from `Renderer.console.cpp:1287` `userDataDirectory("captures")`.

They had to be found by listing the folder before the run and then deleted by hand. The same run on Linux and Windows
leaves the same files.

The same report reached the board twice on 2026-12-12; the second item (`mcp-conformance-leaves-files-in-the-captures-folder`,
the bench's view of it) was merged here by the board audit of 2026-12-19. Whether this is a defect (wrong) or tooling
(inconvenient) is the owner's ranking.

Observed 2026-12-27 (Linux, Release): two instances driven side by side by two different test runs share that folder, so
their screenshots collide. `FrameCapture` names a file `<unix seconds>.png`, moved to the next free second of ITS OWN
process and of the folder at the time of the check: two instances asked within the same second choose the same name, both
answer `Screenshot saved`, and one picture is lost. Three pictures out of about forty were the other run's scene, with no
`[Error]` line on either side. A comparison then measures two different scenes. The error line depends on the moment:
emeraude-base `PixelFactory::FileIO::write()` checks that the file does not exist, encodes the picture, then renames it
over the target (`IO::filePutContentsAside()`). A second writer which checks after the rename logs `already exists` (the
collision of 2026-12-23); one which checks while the first still encodes passes too, and the last rename wins in silence.
A folder of its own for each instance removes the cause; a name reserved exclusively BEFORE the encoding would remove it
for any two instances (a change of emeraude-base's `write()` or of `FrameCapture`).

## What remains

Owner's choice (none is decided):
- a `--user-data-directory=<path>` switch beside the three existing ones, so that an isolated instance is isolated
  completely; the runtime scripts and the `test-instance` procedure then pass it;
- and/or the bench removes what it created: the screenshot path it already parses, and the GPU memory report path, if
  the command returns it;
- or both, the bench cleaning up as a second line of defence.

## ⚠️ Traps

- The user's captures folder holds the owner's own captures: a clean-up must delete only the paths the run itself was
  given back, never by pattern or by date.

## References

- `src/FileSystem.cpp` (the forced-directory switches), `src/FileSystem.hpp` `userDataDirectory()`.
- `tools/mcp-conformance.py` `test_screenshot()`.
- `src/Graphics/Renderer.console.cpp:1287` (GPU memory report).
