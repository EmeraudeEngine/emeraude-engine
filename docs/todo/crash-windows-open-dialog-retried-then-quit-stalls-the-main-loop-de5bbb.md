---
id: crash-windows-open-dialog-retried-then-quit-stalls-the-main-loop-de5bbb
title: "Crash reports: Windows open-file dialog retried seven times, then the quit stalls the main loop"
status: open
priority: high
scope: src/PlatformSpecific/Desktop/Dialog/OpenFile.windows.cpp, PlatformSpecific/Helpers.hpp (runFileDialogOnDedicatedThread)
opened: 2026-11-19
tags: [crash, crash-report-auto, windows, dialog, freeze, quit]
---

# Crash reports: Windows open-file dialog retried seven times, then the quit stalls the main loop

## Reopened (2026-12-23)

Closed on 2026-12-19 as a cause seen once on one machine, with no fix. It is now 15 machines (11 in 8.0.5, 4 in 8.0.7): the
freeze at the quit is a real family. The file dialog of the first report is only one lead: its error is the last one before
the death in 2 of the 15 reports; read the others before choosing a fix.

## Triage

Triaged 2026-11-19. 1 report, Windows 11 Pro, RTX 4090 (driver 617.14) + AMD integrated GPU, the main loop
stalled at `QuitRequested`, then the run ended.

Timeline of the main journal (uptime; the journal's clock is in nanoseconds):

- 10 s `ApplicationStarted`. About 32 s: an open-file dialog is requested, `OpenFile::showDialog()` traces
  `SHCreateItemFromParsingName failed for the default directory !`; the main loop then does not cycle for 18 s.
- Six more requests within 18 s, the last three less than a second apart, each with the same error; five
  `Stop requested by the window system (close request)` in between; `QuitRequested` at 74 s; the main loop stalls
  11 s; the run ends without a clean exit.

Reading (from the code, not reproduced): `OpenFile::execute()` runs the dialog on a dedicated STA thread and the main
thread waits in a message-pumping wait (`runFileDialogOnDedicatedThread`), so the main loop does not cycle while a
dialog is open — the downstream application's main-loop watchdog counts an open dialog as a stall. The user's
behaviour (seven openings, five close attempts) suggests the dialog was not visible to them.

Open questions:

- Is the dialog shown (on screen, in front of its owner) when `SetFolder()` was skipped because the default directory
  was rejected?
- How do new dialog requests arrive while the main thread waits on one (re-entrance through the pumping wait)?
- A close request pumped during the wait cannot complete before the dialog returns: should it cancel the dialog?
- The error trace names neither the directory nor the `HRESULT`: add both.

## Why

<!-- crash-reports:begin -->
| | |
|---|---|
| Machines | 15 — per version: 8.0.5 ×11, 8.0.7 ×4 |
| Reports | 15 (first 2026-11-19, last 2026-12-20) |
| Versions | 8.0.5 ×11, 8.0.7 ×4 |
| Platforms | windows ×15 |
| OS | Windows 11 Pro ×10, Windows 11 Home ×4, Windows 10 Home ×1 |
| GPU (selected) | AMD Radeon RX 6700 (driver 2.0.353) ×1, AMD Radeon RX 6750 XT (driver 2.0.353) ×1, AMD Radeon RX 7600 (driver 2.0.283) ×1, AMD Radeon(TM) Graphics (driver 2.0.204) ×1, GeForce GT 710 (driver 456.71) ×1, Intel(R) UHD Graphics 620 (driver 101.2145) ×1, … (9 more) |
| ANGLE backend | d3d11 ×15 |
| Died at milestone | QuitRequested ×14, Stopping ×1 |
| Single-instance lock | Acquired ×15 |

- **Cause (normalized):** `main loop frozen at QuitRequested on windows`
- **Where:** no source location
- **Signature:** `de5bbbdbd5512681`

Last error before the death (else the last trace), by number of reports:

- ×4 `Core: Stop requested by the window system (close request).`
- ×4 `UIManagerService: Unable to show a system notification !`
- ×2 `OpenFile: SHCreateItemFromParsingName failed for the default directory !`
- ×2 `VulkanTransferManagerService: <n> staging buffer released (<n> MiB), <n> buffer and <n> image transfer operations kept.`
- ×1 `Core: WindowService secondary service terminated gracefully!`
- ×1 `GLFW: Win32: Failed to query monitor DPI (errno:<n>)`
- ×1 `VulkanQueue: Unable to submit work into the queue : VK_ERROR_OUT_OF_DEVICE_MEMORY !`

Traces of the main journal (normalized, latest report; around the Fatal trace when there is one):

```
[Core][Info] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::onNotification`) Stop requested by the window system (close request). (×6)
[a line of the downstream application, redacted]
[Core][Info] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::onNotification`) Stop requested by the window system (close request).
```

Archives:

- 15 archive(s), in the downstream application's crash-report mirror.
<!-- crash-reports:end -->

## What remains

- Answer the questions above on Windows (a default directory that does not exist, a forward-slash path, a
  UNC path), then fix where it lives.

## References

- The downstream application's crash-report documentation — what an archive holds, the flight recorder milestones.
- The downstream application's crash-report tool documentation — how this item was produced, how the cause is chosen.
