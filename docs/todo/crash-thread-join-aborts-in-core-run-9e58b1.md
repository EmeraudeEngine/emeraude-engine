---
id: crash-thread-join-aborts-in-core-run-9e58b1
title: "Thread::join aborts in Core::run"
status: open
priority: high
scope: src/Core.cpp
opened: 2026-12-23
tags: [crash, crash-report-auto]
---

# Thread::join aborts in Core::run

> Dropped by the downstream application's crash-report tool: a cause seen in its production crash reports.
> The block between the `crash-reports` markers is rewritten at every run of that tool (found by its signature line,
> names of the application redacted); write outside it. Deleting the item closes the cause: a new report of it from a
> newer version is then flagged as a regression.

## Why

<!-- crash-reports:begin -->
| | |
|---|---|
| Machines | 1 — per version: 8.0.5 ×1 |
| Reports | 1 (first 2026-11-22, last 2026-11-22) |
| Versions | 8.0.5 ×1 |
| Platforms | linux ×1 |
| OS | CachyOS ×1 |
| GPU (selected) | NVIDIA GeForce RTX 4050 Laptop GPU (driver 620.70.06) ×1 |
| ANGLE backend | vulkan ×1 |
| Died at milestone | Stopping ×1 |
| Single-instance lock | Acquired ×1 |

- **Cause (normalized):** `SIGABRT in the browser process: EmEn::Base::Thread::join < EmEn::Core::run < main (found by stack scanning)`
- **Where:** `src/Thread.cpp:273` — `EmEn::Base::Thread::join` (frames found by stack scanning)
- **Signature:** `9e58b1c8b675613d`

Last error before the death (else the last trace), by number of reports:

- ×1 `browser process, frames found by stack scanning, then the run died at Stopping`

Traces of the main journal (normalized, latest report; around the Fatal trace when there is one):

```
[Core][Info] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::onNotification`) Stop requested by the window system (close request). (×3)
[a line of the downstream application, redacted]
[Core][Info] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::proceedStop`) ************************************************************** Engine is about to stop (User exit code: <n>) ! **************************************************************
[Core][Info] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::run`) Waiting for rendering thread to be joined ...
[Core][Success] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::logicsTask`) [THREAD] Logics process terminated successfully !
[VulkanTransferManagerService][Info] (vendors/emeraude-engine/src/Vulkan/TransferManager.cpp `EmEn::Vulkan::TransferManager::releaseIdleStagingBuffers`) <n> staging buffer released (<n> MiB), <n> buffer and <n> image transfer operations kept.
```

Native stacks of the latest report (minidumps, crashing thread; `?` = guessed by stack scanning):

```
SIGABRT in the browser process
 0   libc.so.6 + 0x00000000000b59e2
 1 ? libc.so.6 + 0x00000000000a9049
 2 ? libstdc++.so.6 + 0x000000000029fa9f
 3 ? libc.so.6 + 0x00000000000ae756
 4 ? libstdc++.so.6 + 0x000000000029fa3f
 5 ? libEmeraude.so.1!EmEn::Base::Thread::join() [src/Thread.cpp:273]
 6 ? libEmeraude.so.1!EmEn::Core::run() [src/Core.cpp:840]
 7 ? <a frame of the downstream application>
 8 ? libc.so.6 + 0x0000000000027d0d
 9 ? ? + 0x00007fff2617168b
```

Archives:

- 1 archive(s), in the downstream application's crash-report mirror.
<!-- crash-reports:end -->

## Triage (2026-12-23)

One machine, Linux. Frames found by stack scanning. Not diagnosed.

## References

- The downstream application's crash-report documentation — what an archive holds, how the cause is chosen.
