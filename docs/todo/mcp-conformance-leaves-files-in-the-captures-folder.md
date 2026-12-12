---
id: mcp-conformance-leaves-files-in-the-captures-folder
title: mcp-conformance.py leaves its screenshot and GPU memory report in the user's captures folder
status: open
priority: unranked
scope: tools/mcp-conformance.py (and possibly FileSystem's captures directory)
opened: 2026-12-12
tags: [mcp, tooling, test-isolation]
---

# mcp-conformance.py leaves its screenshot and GPU memory report in the user's captures folder

## Why

`tools/mcp-conformance.py` calls every tool, so each run writes `<unix seconds>.png` (`Renderer_screenshot`) and
`gpu-memory-<unix seconds>.json` into `userDataDirectory("captures")` — the REAL captures folder of the user, also when
the application runs with `--config-directory` (that switch moves the configuration, not the user data). A test
session must then find and delete those files by hand (the procedure is documented on the application side). Reported
2026-12-12 by a downstream session; whether it is a defect (wrong) or tooling (inconvenient) is for the owner to rank.

## What remains

Choose one (owner):
1. The tool deletes what it caused: the screenshot's path is already parsed from the answer (`test_screenshot()`),
   the GPU memory report's path is in its tool's answer too; delete both at the end of the run, and say so.
2. An engine switch for the captures directory (like `--config-directory`), so a test instance writes its captures
   in a scratch directory — a wider change, it isolates every capture of a test instance, not only this tool's.

## References

- `tools/mcp-conformance.py` (`test_screenshot()`), `Graphics/Renderer.console.cpp` (the screenshot and the GPU memory
  report), `Core.cpp` (`userDataDirectory("captures")`).
