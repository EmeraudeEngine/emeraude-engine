---
id: saturated-logic-thread-starves-the-main-thread
title: A logic thread that cannot hold its rate keeps the cycle lock from the main thread — the application stops answering
status: open
priority: high
scope: Scenes/Manager.hpp (withLogicCycle, withExclusiveActiveScene, betweenLogicCycles), Core.cpp (logicsTask)
opened: 2026-12-26
tags: [threads, console, shutdown, starvation, measured]
---

# A logic thread that cannot hold its rate keeps the cycle lock from the main thread — the application stops answering

## Why

Measured on 2026-12-26 (`balls-of-steel balls=10000,lighting=false`, Release, i9-14900K, RTX 3070 Ti, Linux; engine `64e1a160`, and the
draw table of the nodes over it): a console command that asks an exclusive access of the scene (`Camera.getActive()`) got no
answer for more than 60 s in 3 launches out of 6, in the version before as in the version after.

One of these instances was read while it hung, ten minutes after its launch:
- the main thread waits in `pthread_mutex_lock()`;
- the owner of that mutex is the same thread at 5 readings out of 5, one of the two that fill a core, while cycles go on being
  traced (`logicsTask : 311 ms`);
- `SIGTERM`, sent eight minutes before, was not served: the main thread serves it;
- the short stop made by the debugger was enough: the main thread got the lock, and the program closed properly.

It needs no command. The application changes its active act through `betweenLogicCycles()` once the scene is enabled: when the first heavy
cycle starts before that call, the end of the load waits behind the simulation. 18 launches of the same scene, nobody asking anything
(cycles of about 180 ms): 13 passed before that cycle, 4 waited 0.3 to 1.7 s (3 of them in the version before), and one waited **190 s**.

The mechanism: `Core::logicsTask()` runs each cycle under `Manager::m_logicCycleAccess` and sleeps until the next one. When a cycle lasts
longer than its 16.7 ms there is no sleep any more: the lock is released and taken again at once. `std::mutex` promises no
order between its waiters, and a thread that is running takes it again before the one that sleeps in the kernel wakes up.

What a person sees: the main thread also serves the window, the keyboard and the stop. A scene whose simulation is too heavy is loaded, or
a console command comes (an AI assistant, the editor), and the application freezes for seconds or minutes.

Who asks for that lock on the main thread (read in the code, except where measured):
- the application, when it changes what the logic hook reads (`betweenLogicCycles()`): the end of a scene load, measured;
- the console and MCP commands that read or change the scene (measured), the editor switched on or off;
- the end of a pause (`Core::updateSceneTimersPause()`): the logic runs again when the timers are resumed. Its beginning is safe, the
  logic does not cycle any more;
- NOT the normal stop: `disableActiveScene()` takes the scene's own lock, whose waiters are announced. A window closed on a heavy scene
  closes, unless a command is already waiting: then neither the window nor `SIGTERM` is served.

⚠️ The comments of `withLogicCycle()` and `betweenLogicCycles()`, and scenes doc 08, promise "one cycle at most". That is what is wanted, not
what the code guarantees.

**Reference.** Unreal Engine 5 and Unity run their console and editor commands on the thread that runs the game: a heavy game slows them
down, it cannot shut them out. Below both today.

## What remains

- [ ] The owner chooses the fix:
  - (a) the waiter announces itself (a counter, as `ExclusiveAccessAnnouncement` does for the scene's own lock) and the logic thread
    waits, before its next cycle, until the announced ones have passed. "One cycle at most" becomes true; a flood of commands delays the
    simulation, as they already do. Recommended: the mechanism exists beside it;
  - (b) a lock that serves in the order of arrival, in emeraude-base: the same guarantee for every use, one more primitive to prove;
  - (c) a minimum sleep between two late cycles: one line, but a probability, not a guarantee.
- [ ] Prove it: `balls-of-steel balls=10000,lighting=false`, 20 launches, each command answered within two cycles, `SIGTERM` served; ThreadSanitizer.
- [ ] macOS and Windows: their mutexes have another policy (not measured).

## ⚠️ Traps

- The heavy simulation itself is another item (`octree-refiling-saturates-the-logic-thread`): a faster one hides this defect, it does not
  fix it.
- A measuring script that waits for such a command measures nothing, and leaves an instance behind that spoils the next one: wait for the
  exit, by PID, before the next launch.

## References

- `docs/subsystems/scenes/08-multi-scene-lifecycle.md` § Changing application state between two logic cycles.
- Items `cold-pipeline-cache-starves-the-console` (another lock, the scene's), `octree-refiling-saturates-the-logic-thread`.
