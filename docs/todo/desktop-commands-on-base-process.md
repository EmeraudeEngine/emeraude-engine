---
id: desktop-commands-on-base-process
title: Desktop commands — run their programs through Base::Process
status: open
priority: unranked
scope: src/PlatformSpecific (Process.posix.cpp, Helpers.hpp, Desktop/Commands.linux.cpp, Desktop/Commands.mac.mm)
opened: 2026-12-12
tags: [process, cleanup, platform]
---

# Desktop commands — run their programs through Base::Process

## Why

emeraude-base gained `Base::runProcess()` / `Base::findExecutable()` (base `Process.hpp`, base 4a14a32, 2026-12-12):
no shell, a timeout, a `std::stop_token`, an output cap, no descriptor inherited but the three standard streams,
EINTR-safe, validated on the three OS (base suite `BaseProcess*`, the MCP client installer). The engine still has its
own POSIX pair, `PlatformSpecific::runProcessAndWait()` and `PlatformSpecific::runProcessCapturingOutput()`
(`Process.posix.cpp`, written 2026-11-11 to replace reproc and `popen()`), used by the desktop commands of Linux
(`xdg-open`, the dialogs) and macOS. Two implementations of the same contract drift apart.

## What remains

- The contracts differ today, and that difference is the decision (owner): the engine helpers have NO timeout (a
  dialog waits for the user) and the child INHERITS the caller's standard streams (`runProcessCapturingOutput()` pipes
  stdout only, 1 MiB kept); `Base::runProcess()` requires a positive timeout (30 s by default), gives an empty stdin,
  and captures stdout and stderr together (64 KiB kept by default). Either the base gains what the desktop commands
  need (an unbounded wait, inherited or separate streams), or the helpers stay and only share the base's spawn code,
  or they are left as they are.
- Then: each caller checked against the result — PATH lookup (`findExecutable()`), the `/bin/sh -c` callers (the base
  runs no shell on purpose).
- Windows keeps `ShellExecuteW()` (`Desktop/Commands.windows.cpp`): it opens documents, it does not run and wait for a
  program — out of scope unless a caller needs the exit code.
- Proof: the desktop commands on Linux and macOS (open a URL, a folder, a file dialog), the peers for macOS.

## References

- base `docs/subsystems/source-tree/31-process.md`; engine `docs/subsystems/console/08-7c-the-mcp-relay.md`.
- `PlatformSpecific/Helpers.hpp` (`runProcessAndWait()`, `runProcessCapturingOutput()`).
