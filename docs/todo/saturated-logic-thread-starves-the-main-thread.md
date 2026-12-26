---
id: saturated-logic-thread-starves-the-main-thread
title: The fix of the frozen application under a heavy simulation, to verify on macOS and Windows
status: in-progress
priority: high
scope: Scenes/Manager.{hpp,cpp} (withLogicCycle, withExclusiveActiveScene, betweenLogicCycles, CycleAccessAnnouncement)
opened: 2026-12-26
needs: [macos]
tags: [threads, console, shutdown, starvation, measured]
---

# The fix of the frozen application under a heavy simulation, to verify on macOS and Windows

## Why

A logic thread over its budget took the cycle lock again at once and kept the main thread out, for seconds or minutes: no window, no
keyboard, no console, no `SIGTERM`. Fixed on 2026-12-26 (owner decision: the simulation gives way to the accesses already announced).
The diagnosis, the fix and the numbers: `docs/caution-points.md` § *a saturated logic thread kept the main thread out*; the contract:
`docs/subsystems/scenes/08-multi-scene-lifecycle.md`; the run: `docs/rundb/2026-12-26-rtx-3070-ti-saturated-logic-thread-lock.md`.

Proven on Linux only. The mutexes of macOS and Windows have another policy. On an Apple M6, before the fix, 5 launches of 15 commands were all answered,
the worst in 0.84 s (`docs/rundb/2026-12-26-apple-m6-logic-thread-policies.md`): the defect is not reproduced there. Windows: never measured.

## What remains

- [ ] macOS, then Windows: `balls-of-steel` with `balls=10000,lighting=false`, Release, `--window-less`, 10 launches before and 10 after, 15
  `Camera.getActive()` each: the worst answer after the fix stays near one cycle (the `logicsTask : N ms` lines of the log) plus one frame, and
  `SIGTERM` (or the close of the window) is served.

## ⚠️ Traps

- The heavy simulation itself is another item (`octree-refiling-saturates-the-logic-thread`): a faster one hides this defect, it does not
  fix it.
- A measuring script that waits for such a command on the version before leaves an instance behind that spoils the next one: give each
  command a limit, end the instance by its PID, wait for its exit.

## References

- Item `cold-pipeline-cache-starves-the-console`: another lock, the scene's, held by a frame that compiles.
