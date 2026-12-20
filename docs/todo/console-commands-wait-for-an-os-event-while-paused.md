---
id: console-commands-wait-for-an-os-event-while-paused
title: While the engine is paused, a remote-console or MCP command waits for the next OS event
status: open
priority: high
scope: Console/RemoteListener, Console/MCP, Core
opened: 2026-11-15
tags: [console, mcp, main-loop, verification]
---

# While the engine is paused, a remote-console or MCP command waits for the next OS event

## Why

Found while drawing `docs/schemas/lifecycle-map.html` (synchronization S5 / S12). The network threads only QUEUE a command
(`src/Console/RemoteListener.cpp` `RemoteListener::enqueueCommand()`, `m_commandsQueue.push`; `src/Console/MCP/Server.cpp`
`Server::enqueue()`, `m_pendingRequests.emplace_back`); the main thread executes it in `Controller::poll()` from
`Core::executeMainLoopCycle()` (`src/Core.cpp`). Nothing on the network side wakes the main loop:
`Input::Manager::wakeUpEventsLoop()` is called only by the shader-failure path and `scheduleMainLoopCycle()`.

- Running: the wait is bounded by 1 / `DefaultMainLoopFrequencyHz` (100 Hz → 10 ms). Harmless.
- PAUSED: the inner loop calls `waitSystemEvents(mainLoopWaitTimeout(0.0))` (`src/Core.cpp` `Core::run()`, the
  `while ( m_paused )` loop), and a fallback of
  0.0 means "wait indefinitely" unless a cycle was scheduled. A command sent while paused (the Pause key) is then
  executed only when some OS event arrives — including `Core.resume()` itself.

Read from the code only: not reproduced at runtime. Re-read at engine acc5102a (2026-12-20): unchanged — neither
`RemoteListener::enqueueCommand()` nor `Server::enqueue()` calls `Input::Manager::wakeUpEventsLoop()` or
`Core::scheduleMainLoopCycle()`, and the paused loop still waits on `mainLoopWaitTimeout(0.0)`.

A pause does not need the keyboard: the console's `keyPress` command reaches Core-level bindings, and
`Core::onKeyPress()` pauses on `KeyPause` (GLFW 284). Only the "with mouse motion" half of the reproduction needs
someone at the machine (owner decision 2026-12-20: `needs: [person]` dropped; the console pauses the engine itself,
so the measurement without mouse motion needs no one).

## What remains

1. Reproduce: a test instance, the Pause key, then a console / MCP command; measure the delay with and without moving
   the mouse over the window.
2. If confirmed: the network side wakes the main loop after queuing (`Input::Manager::wakeUpEventsLoop()`), or the
   paused wait gets a bound. The owner chooses.
3. Update the lifecycle map (S5, S12) and `docs/ai-runtime-control.md`.

## ⚠️ Traps

- `Core::m_pausable` is never set to true anywhere in the engine: the focus / visibility pause path
  (`Core::onNotification`, `OSNotifiesWindowLostFocus`) is dead today; only the Pause key (and `pause()` callers) pause.

## References

- `docs/schemas/lifecycle-map.html` → Threads & synchronization, S5 and S12.
