---
id: demo-capture-bench-launches-without-the-test-switch-set
title: demo-capture-bench.py launches the application without the test switch set
status: open
priority: high
scope: tools/demo-capture-bench.py
opened: 2026-12-19
tags: [tooling, test-instance, defect]
---

# demo-capture-bench.py launches the application without the test switch set

## Why

Found on 2026-12-19 while closing the same defect in a downstream testbed's physics bench: `main()` launches
`<exe> --load-demo <demo> [--demo-options …] <extra args>` and nothing else. Without `--disable-settings-autosave`
the exit rewrites the user's settings; without `--enable-log=<file>` the startup rotates the user's journal. The tool
also relies on a settings file with `Core/Console/EnableRemoteListener` true (its docstring), written before the
per-run `--enable-remote-console=<port>` / `--enable-mcp=<port>` switches existed.

## What remains

- Launch with `--disable-settings-autosave`, `--enable-log=<log dir>/journal-<demo>.log`,
  `--enable-remote-console=<port>` and `--enable-mcp=<port>` (new arguments, test defaults 7780 / 17779), so that no
  settings copy is needed for the console.
- Do NOT add `--window-less` by default: its headless swap-chain is 1280×720 and would change what the bench measures;
  keep the window unless an option asks otherwise.
- Prove it: the same demo captured the old way and the new way at the same pose gives the same convergence and the
  same pixels within the bench's own noise floor (`--control`).

## References

- `tools/demo-capture-bench.py` (`main()`), `tools/wayland-protocol-trace.py` (its usage now shows the switches).
