---
id: crash-window-no-monitor-on-the-system-fff0f1
title: "Window — \"There is no monitor on the system\" is a Fatal"
status: in-progress
priority: high
scope: Window
opened: 2026-11-10
tags: [crash, crash-report-auto, crash-window]
---

# Window — "There is no monitor on the system" is a Fatal

> Dropped by the downstream application's crash-report tool: a cause never seen in its production crash reports.
> The block between the `crash-reports` markers is rewritten at every run of that tool (found by its signature line, names of the application redacted); write outside it.

## Why

<!-- crash-reports:begin -->
| | |
|---|---|
| Machines | 5 — per version: 8.0.3 ×1, 8.0.4 ×4 |
| Reports | 8 (first 2026-11-02, last 2026-12-22) |
| Versions | 8.0.3 ×4, 8.0.4 ×4 |
| Platforms | windows ×6, linux ×1, macos ×1 |
| OS | Windows 11 Pro ×6, Apple macOS 26.6 ×1, CachyOS ×1 |
| GPU (selected) | unknown ×8 |
| ANGLE backend | d3d11 ×6, metal ×1, vulkan ×1 |
| Died at milestone | SessionOpened ×8 |
| Single-instance lock | Acquired ×4, not recorded ×4 |

- **Cause (normalized):** `WindowService: There is no monitor on the system !`
- **Where:** `vendors/emeraude-engine/src/Window.cpp` — `EmEn::Window::checkMonitors`
- **Signature:** `fff0f154db101ffe`

Last error before the death (else the last trace), by number of reports:

- ×8 `died at SessionOpened`

Traces of the main journal (normalized, latest report; around the Fatal trace when there is one):

```
[a line of the downstream application, redacted]
[PlatformManagerService][Info] (vendors/emeraude-engine/src/PlatformManager.cpp `EmEn::PlatformManager::onInitialize`) Vulkan layer search path : '<path>'.
[VulkanLoader][Info] (vendors/emeraude-engine/src/Vulkan/Loader.cpp `EmEn::Vulkan::Loader::open`) Vulkan loader '<path>' opened (instance version <n>).
[Core][Success] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::initializeCoreLevel`) PlatformManagerService service up!
[VulkanInstanceService][Info] (vendors/emeraude-engine/src/Vulkan/Instance.cpp `EmEn::Vulkan::Instance::preparePhysicalDevices`) <n> physical device(s) found.
[Core][Success] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::initializeCoreLevel`) VulkanInstanceService service up!
[WindowService][Fatal] (vendors/emeraude-engine/src/Window.cpp `EmEn::Window::checkMonitors`) There is no monitor on the system !
[WindowService][Fatal] (vendors/emeraude-engine/src/Window.cpp `EmEn::Window::onInitialize`) There is no monitor connected to the system !
```

Archives:

- 8 archive(s), in the downstream application's crash-report mirror.
<!-- crash-reports:end -->

## Triage (2026-11-10)

- **Owner**: the engine. 1 Windows machine, 8.0.3, 3 reports at `SessionOpened` (a remote session, a display switched off?).
- **Question for the owner**: a defect (a Fatal where a told refusal would do) or an environment to refuse cleanly? Left `unranked` until ranked.

- **2026-11-11, ranked and fixed in the engine (owner decision)**: a startup refusal told to the user,
  `StartupRefusal::Cause::NoDisplay`, exit code 94 (`docs/subsystems/vulkan/22-startup-refusals-told-to-the-user.md`
  § No monitor). The Window's Fatal is an Error now: this signature cannot come back from a release that ships it.

## What remains

- The downstream application adds the `NoDisplay` case to its refusal switches (its texts, its crash reporter's exit
  code 94); then the engine change can be released together with it.
- Then delete this item.

## References

- The downstream application's crash-report documentation — what an archive holds, the flight recorder milestones.
- The downstream application's crash-report tool documentation — how this item was produced, how the cause is chosen.
