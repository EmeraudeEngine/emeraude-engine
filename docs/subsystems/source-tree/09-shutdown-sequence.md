# The shutdown sequence (Oct 2026)

How a run ends, from the stop request to the last primary service, as the code does it (`src/Core.cpp`:
`stop()`, `proceedStop()`, the end of `run()`, `terminate()`, `~Core()`). Written for Ave Robustus II P6
(projet-alpha `docs/plans/ave-robustus-ii.md` § 6: "no document describes the whole shutdown sequence").

## 1. The stop request

Three ways in, one way through (`proceedStop()`):

| Request | The application's say | Then |
|---|---|---|
| `stop(exitCode)` — the user (window close, a key, the application's own code) | `onBeforeCoreStop()` may VETO; after `MaxStopVetoCount` vetoes AND `ForceQuitMinimumDelay` (10 s) since the first one, a "Force Quit / Wait More" dialog (one at a time; "Wait More" grants a new grace period) | `proceedStop()` |
| `requestStop(EXIT_SUCCESS, StopOrigin::Console)` — the console's `exit` (the remote console, an MCP client; also the bare built-in `exit`), 2026-12-10 | may VETO, counted as above, but **never the dialog** (modal on the main thread, which also serves the console and the MCP server: the caller hung until the user answered). The caller forces instead: `exit(force=true)` → `forceStopFromConsole()`, accepted only once a veto is `ForceQuitMinimumDelay` old (owner decisions 2026-12-10) | `proceedStop()`; forced: `ForceQuitExitCode` (99) and a last `onBeforeCoreStop()`, as "Force Quit" |
| `requestSystemStop(reason)` — a termination signal (SIGTERM / SIGHUP / SIGINT) caught since the beginning of `run()`, the start-up included, and taken by the main loop's cycle | asked as for `stop()`, but a veto only lasts until `SystemStopGracePeriod`; no veto counting, no dialog | `checkSystemStopDeadline()` forces `proceedStop()` at the deadline (exit code 0: the system ended the run) — unless the application cancels it first (`cancelStopRequest()`: its user said Cancel; macOS's "quit" Apple Event is answered "user canceled") |
| `stopOnDeviceLoss()` — the graphics device is lost | told (`onBeforeCoreStop()`, it may save its data), cannot refuse | `proceedStop()` with `DeviceLostExitCode` |
| `stopOnDisplayLoss()` — the display connection died (`Window::OSLostDisplayConnection`: GLFW's close request while `Window::isDisplayConnectionLost()`, Wayland) | same, cannot refuse | `proceedStop()` with `DisplayLostExitCode` (96) |

A termination signal usually reaches the whole process TREE (end of a session, systemd, a task runner): a child process
that must live until the application has stopped calls `PlatformSpecific::acceptTerminationFromParentOnly()`, else the
steps below run without it (`docs/caution-points.md` § *The system's stop*).

A signal received during the start-up waits for the first cycle of the main loop, so for the end of `onCoreStarted()`
(2026-12-22). A start-up that fails has no main loop: `run()` puts the previous handlers back before the refusal is told
to the user, and `tellStartupRefusal()` only logs it when a signal is already pending (neither `onStartupRefused()` nor
the dialog). A PAUSED engine takes every request of the table as a running one does (2026-12-22): the pause is a state of
the main loop (`02-main-components.md` § *The pause is a state of the main loop*).

`proceedStop()`: notifies `ExecutionStopping`; stops a running audio / video rush (`stopAudioVideoRecording()`);
requests the stop of the two loops (`m_loopsStop.request_stop()` — the stop token also wakes a rendering thread asleep
in on-demand mode, so it exits at once); lowers the main loop flag; notifies `ExecutionStopped`.

## 2. The end of `run()`

1. The main loop ends; the previous termination-signal handlers come back (an application's own teardown, e.g.
   projet-alpha's `CefShutdown()`, runs with them).
2. `ExitingMainLoop` is notified.
3. The rendering thread is joined, then the logic thread (`Base::Thread`: stop requested in step 1, joined here;
   `source-tree/07`).
4. `terminate()` — below. Nothing else touches the thread pool: every pool job that uses an object is OWNED by that
   object (`Base::TaskHandle` / `Base::TaskGroup`, Ave Robustus II P2, 2026-10-15) and stopped and waited by it when it
   goes. Core has no global cancel flag and no pool drain any more.

## 3. `Core::terminate()`

In this order (each step traced, a failing service counted, the exit code `EXIT_FAILURE` if any failed):

1. `Resources::Manager::stopBackgroundWork()` — the resource manager's OWN jobs (loads, reloads, the release pass) stop
   first, before the services they touch go. The one ordering Core states for background jobs.
2. The user services, in reverse order of their start; then `unloadUnusedResources()` (what they held).
3. The secondary services, in reverse order, with `unloadUnusedResources()` after EACH: the Vulkan resources (VMA
   allocations) must be freed before the device goes with the instance service.
4. Vulkan debug builds (`VulkanTrackingDebugEnabled`): every Vulkan object still alive is listed and counted as an error.

`terminate()` is idempotent; the services' own `onTerminate()` stop and join what they started (examples: the recorder
joins the rushes still encoding — announced, a rush is never cut, graphics `11-10-video-recording.md`; the renderer
finishes the files of a capture before the device goes, graphics `10-9b-frame-capture-screenshot-and-temporal-capture.md`; the console
controller detaches every registered object, console `11-critical-points.md`).

## 4. `~Core()`

1. A safety net (decision D3-a): a path that left user or secondary services registered calls `terminate()` here,
   before the primary services they depend on. A normal run has emptied both lists: nothing happens.
2. The primary services, in reverse order of their start, then `PrimaryServices::terminate()`. There the network
   services end what is still on the wire (owner decisions 2026-12-24):
   - `Net::Manager` first: a download in progress is interrupted at once (its partial file removed), a queued one
     dropped — it is a cache, the next run fetches again. The cache index is written.
   - `Net::APIClient` next: the calls already issued, the queued ones included, get `ShutdownGracePeriod` (2 s) to
     finish — a report posted just before quitting still leaves — then the running ones are interrupted and the queued
     ones dropped, with ONE warning line that counts them. Nothing pending, no wait. The same two steps as Unreal
     Engine's HTTP flush at shutdown (a soft limit, then the requests are cancelled).
   - ⚠️ What a stop cannot end: a name resolution in flight (`getaddrinfo()`), held until the system resolver answers
     or gives up (glibc: 5 s × 2 by default).

## `ThreadPool::wait()` is not a shutdown tool

It waits until the WHOLE pool is idle — every owner's tasks, not the caller's — and its own contract (base
`ThreadPool.hpp`) lists its limits: it may return while other threads keep enqueuing, and called from a pool task it
deadlocks once the pool is saturated. That is why the shutdown no longer calls it: an object waits for ITS work through
its `TaskHandle` / `TaskGroup` (`waitForAll()`), which neither sees nor waits for anyone else's.

`PrimaryServices::Impl::terminate()` still called it until 2026-12-24, before its services could stop anything: the whole
network queue ran to its end first, 64 of 96 API calls being SENT after the quit request (22 s, § Measured). A task
nobody owns (a raw `ThreadPool::enqueue()`) is still run: the pool's destructor finishes its queue, in
`~PrimaryServices`, after `Net::Manager` and `Net::APIClient` are destroyed — such a task must touch neither.

⚠️ A handle that waits in its owner's DESTRUCTOR is not enough when the job uses something that dies before the owner: the renderer's
members are destroyed after the device (2026-12-23, the capture's writer). Such a job is ended in `onTerminate()`.

## Measured

Shutdown request → "Core level terminated", Release, 2026-10-16/17: 0.25-0.65 s on the bench demos (Linux, macOS),
0.8-1.6 s on Windows (CEF's own `CefShutdown()` included); a signal at the beginning of a load, nine scenes: 0.5 to
24.4 s, the load included (`docs/rundb/2026-12-22-rtx-3070-ti-termination-signal-during-startup.md`); `terrain` 1.7 s (its scene destruction); a run in on-demand
mode stopped while the rendering thread sleeps: 0.74 s (Linux). With network exchanges in flight, before and after
2026-12-24: `docs/rundb/2026-12-24-rtx-3070-ti-quit-with-network-exchanges.md`. A quit right after a software rush waits for its
encode (12.7 s measured on an Apple M6).
