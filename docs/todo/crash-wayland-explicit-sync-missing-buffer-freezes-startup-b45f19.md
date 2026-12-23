---
id: crash-wayland-explicit-sync-missing-buffer-freezes-startup-b45f19
title: "Crash reports: Wayland explicit sync error 'Missing buffer' freezes the main loop at startup on Linux"
status: open
priority: high
scope: src/Window.linux.cpp (Wayland), the swap-chain presentation on Wayland
opened: 2026-11-18
tags: [crash, crash-report-auto, crash-wayland, linux, wayland, freeze, startup]
needs: [crash-reports]
---

# Crash reports: Wayland explicit sync error 'Missing buffer' freezes the main loop at startup on Linux

Triaged 2026-11-18. 2 machines, 3 reports, Linux, the main loop freezes at `ApplicationStarted`.

**Evidence:** in 2 of 3 reports the last error is the compositor's
`libwayland: wp_linux_drm_syncobj_surface_v1#<n>: error <n>: Missing buffer` — a protocol error of Wayland **explicit
synchronization** (`linux-drm-syncobj-v1`): a surface commit carried an acquire/release point without an attached
buffer. A Wayland protocol error is fatal for the connection, which matches the freeze that follows.

**Next.** Check the presentation path on Wayland (WSI / the driver's explicit-sync support, the first commits of the
window before the swap-chain presents), the compositors and drivers of the reports, and whether forcing implicit sync or
X11 avoids it.

**Already fixed after the release of these reports (2026-11-18).** The downstream release that sent them was built on
2026-11-12: its Linux engine symbols contain neither `Window::deliverRecordedEvents` (`94bcc9a1`, 2026-11-14: the
native-surface lock — a main-thread surface commit no longer races the WSI present; `0441aed4`, 2026-11-13) nor
`Window::refuseDispatchOnLostDisplay` (`7b6e9d50`, 2026-11-14: a dead display connection no longer keeps the main thread
inside the GLFW / libdecor dispatch — the freeze these reports show). See `docs/caution-points.md` § the buffer-less
commit of the window surface. Re-measured on `develop` (`ccd738b1`), 2026-11-18, explicit sync in use on both machines:
NVIDIA 620.70 + GNOME 48 (10 079 resizes) and RADV (Mesa 26.0.8) + GNOME 50 (14 264 resizes): no protocol error, no
freeze. The protocol trace of the RADV run shows that a client resize only commits the libdecor title-bar SUBSURFACE;
the parent surface is committed from the main thread on a compositor configure (focus, interactive resize, maximize,
output change) or a title / decoration redraw — the triggers to keep in mind. That trigger was exercised too (RADV: a title change every 10 ms
and a maximize / restore every 300 ms, 151 compositor configures): 4 450 main-thread commits of the swap-chain surface,
585 of them within 0.1 ms of a present, NONE inside a WSI acquire-point..commit sequence, no error — the lock holds. The
freeze's fix has a GLFW half too: `dependencies/glfw` `e7bb6749` ("Wayland: leave the event loop on a display in
error", 2026-11-14) — a checkout must have its submodule updated (`git submodule update dependencies/glfw`). Of the reports grouped here, only the
Arch one shows "Missing buffer"; the Zorin one (repeated stalls that resume) is another freeze. **Close this item on the
reports of the first release built after 2026-11-14.**

**Sibling (2026-11-19), closed on 2026-12-19 on the owner's word (a single report):**
`crash-wayland-explicit-sync-no-buffer-freezes-at-corestarted-81a754` — the same protocol error worded "Release or
Acquire point set but no buffer attached" (`wp_linux_drm_syncobj_surface_v1`), then `VK_ERROR_SURFACE_LOST_KHR` and the
main loop frozen at `CoreStarted`; Fedora Linux 44 Workstation, NVIDIA RTX 3060 (driver 615.71.09), from the same
pre-fix release (its Breakpad symbols hold neither `Window::refuseDispatchOnLostDisplay` nor
`Window::deliverRecordedEvents`, checked 2026-11-19). The crash-report tool flags a new report of it as a regression.

## Why

<!-- crash-reports:begin -->
| | |
|---|---|
| Machines | 40 — per version: 8.0.5 ×32, 8.0.6 ×1, 8.0.7 ×8 |
| Reports | 55 (first 2026-11-17, last 2026-12-22) |
| Versions | 8.0.5 ×38, 8.0.7 ×16, 8.0.6 ×1 |
| Platforms | linux ×55 |
| OS | Ubuntu 26.04.1 LTS ×22, CachyOS ×11, Arch Linux ×8, Pop!_OS 24.04 LTS ×4, EndeavourOS ×2, Bazzite ×1, … (7 more) |
| GPU (selected) | NVIDIA GeForce RTX 3060 Laptop GPU (driver 620.73.04) ×6, AMD Radeon RX 6600 XT (RADV NAVI23) (driver 26.2.6) ×2, AMD Radeon RX 6900 XT (RADV NAVI21) (driver 26.2.7) ×2, Intel(R) Iris(R) Xe Graphics (ADL GT2) (driver 26.0.8) ×2, Intel(R) Iris(R) Xe Graphics (TGL GT2) (driver 26.2.4) ×2, Intel(R) UHD Graphics 620 (KBL GT2) (driver 25.2.8) ×2, … (37 more) |
| ANGLE backend | vulkan ×54, gl ×1 |
| Died at milestone | ApplicationStarted ×43, QuitRequested ×7, Stopping ×5 |
| Single-instance lock | Acquired ×55 |

- **Cause (normalized):** `main loop frozen at ApplicationStarted on linux`
- **Where:** no source location
- **Signature:** `b45f19778506a683`

Last error before the death (else the last trace), by number of reports:

- ×15 `CrashReporter: The main loop has not cycled for <n> s (milestone 'ApplicationStarted').`
- ×7 `VulkanQueue: Unable to present an image : VK_ERROR_SURFACE_LOST_KHR !`
- ×5 `GLFW: Wayland: Failed to encode keysym as UTF-<n> (errno:<n>)`
- ×4 `Wayland: libwayland: wp_linux_drm_syncobj_surface_v1#<n>: error <n>: Missing buffer`
- ×3 `Core: Stop requested by the window system (close request).`
- ×3 `UIManagerService: Unable to show a system notification !`
- ×3 `Wayland: libwayland: wp_linux_drm_syncobj_surface_v1#<n>: error <n>: Release or Acquire point set but no buffer attached`
- ×2 `Application: Core updated the application surface.`
- ×2 `Core: *** Core level terminated ***`
- ×2 `Time::Elapsed::PrintScopeRealTime: logicsTask : <n> ms`
- … 7 other(s), 9 report(s)

Traces of the main journal (normalized, latest report; around the Fatal trace when there is one):

```
[Core][Info] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::onNotification`) Stop requested by the window system (close request).
[Core][Info] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::proceedStop`) ************************************************************** Engine is about to stop (User exit code: <n>) ! **************************************************************
[Core][Info] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::onNotification`) Stop requested by the window system (close request).
[Core][Info] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::proceedStop`) ************************************************************** Engine is about to stop (User exit code: <n>) ! **************************************************************
[Core][Info] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::onNotification`) Stop requested by the window system (close request).
[Core][Info] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::proceedStop`) ************************************************************** Engine is about to stop (User exit code: <n>) ! **************************************************************
[Core][Info] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::onNotification`) Stop requested by the window system (close request).
[Core][Info] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::proceedStop`) ************************************************************** Engine is about to stop (User exit code: <n>) ! **************************************************************
```

Archives:

- 55 archive(s), in the downstream application's crash-report mirror.
<!-- crash-reports:end -->

## What remains

- Read the journals of the archives counted above (in the downstream application's crash-report mirror).
- Find the defect, reproduce it, fix it where it lives.

## References

- The downstream application's crash-report documentation — what an archive holds, the flight recorder milestones.
- The downstream application's crash-report tool documentation — how this item was produced, how the cause is chosen.
