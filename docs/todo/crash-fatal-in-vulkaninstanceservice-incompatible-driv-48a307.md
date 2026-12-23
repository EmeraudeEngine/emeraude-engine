---
id: crash-fatal-in-vulkaninstanceservice-incompatible-driv-48a307
title: "Crash reports: Fatal in VulkanInstanceService — Incompatible driver !"
status: open
priority: high
scope: src/Vulkan/Instance.cpp
opened: 2026-10-21
tags: [crash, crash-report-auto, crash-vulkan-driver]
needs: [crash-reports]
---

# Crash reports: Fatal in VulkanInstanceService — Incompatible driver !

> Dropped by the downstream application's crash-report tool: a cause never seen before in the production crash reports.
> **Triage**: confirm it is a defect, give the file a better name, move it to the repository that owns the defect
> (an engine defect goes to `vendors/emeraude-engine/docs/todo/`, …) and rank it. The block between the
> `crash-reports` markers is rewritten at every run, wherever the item went (it is found by its signature line);
> write outside it. Deleting the item closes the cause: a new report of it is then flagged as a regression.

## Why

<!-- crash-reports:begin -->
| | |
|---|---|
| Machines | 80 — per version: 8.0.2 ×74, 8.0.4 ×2, 8.0.5 ×2, 8.0.7 ×2 |
| Reports | 263 (first 2026-10-15, last 2026-12-19) |
| Versions | 8.0.2 ×254, 8.0.4 ×3, 8.0.5 ×3, 8.0.7 ×3 |
| Platforms | windows ×262, linux ×1 |
| OS | Windows 10 Pro ×101, Windows 11 Pro ×66, Windows 10 Home ×54, Windows 11 Home ×15, Windows 10 Home Single Language ×10, Windows 10 Enterprise ×9, … (5 more) |
| GPU (selected) | unknown ×263 |
| ANGLE backend | d3d11 ×262, vulkan ×1 |
| Died at milestone | SessionOpened ×263 |
| Single-instance lock | not recorded ×254, Acquired ×9 |

- **Cause (normalized):** `VulkanInstanceService: Incompatible driver !`
- **Where:** `vendors/emeraude-engine/src/Vulkan/Instance.cpp` — `EmEn::Vulkan::Instance::onInitialize`
- **Signature:** `48a307142a440ca6`

Last error before the death (else the last trace), by number of reports:

- ×263 `died at SessionOpened`

Traces of the main journal (normalized, latest report; around the Fatal trace when there is one):

```
[a line of the downstream application, redacted] (×5)
[Core][Success] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::initializeCoreLevel`) PlatformManagerService service up!
[VulkanInstanceService][Fatal] (vendors/emeraude-engine/src/Vulkan/Instance.cpp `EmEn::Vulkan::Instance::onInitialize`) Incompatible driver !
[Core][Fatal] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::initializeCoreLevel`) VulkanInstanceService service failed to execute!
```

Native stacks of the latest report (minidumps, crashing thread; `?` = guessed by stack scanning):

```
EXCEPTION_ACCESS_VIOLATION_EXEC in the browser process
 0   ? + 0x0000000056a2007c
 1 ? ntdll.dll + 0x000000000005f3b4
 2 ? ntdll.dll + 0x0000000000017497
 3 ? KERNELBASE.dll + 0x000000000002ec44
 4 ? KERNELBASE.dll + 0x000000000006a78d
 5 ? KERNEL32.DLL + 0x0000000000024e7f
 6 ? libcef.dll!base::win::internal::ScopedHandleVerifier::CloseHandle(void*) [scoped_handle_verifier.cc:178]
 7 ? libcef.dll!partition_alloc::internal::StackTopRegistry::NotifyThreadDestroyed() [src/partition_alloc/stack/stack.cc:169]
 8 ? libcef.dll!base::win::HandleTraits::CloseHandle(void*) [scoped_handle.cc:38]
 9 ? libcef.dll!base::(anonymous namespace)::ThreadFunc(void*) [platform_thread_win.cc:131]
10 ? ntdll.dll + 0x000000000004ec6d
11 ? KERNEL32.DLL + 0x000000000001712c

EXCEPTION_ACCESS_VIOLATION_READ in the browser process
 0   nvoglv64.dll + 0x00000000009daf14
 1 ? nvoglv64.dll + 0x0000000001b888cf
 2 ? nvoglv64.dll + 0x0000000000a52190
 3 ? nvoglv64.dll + 0x0000000001b888cf
 4 ? nvoglv64.dll + 0x0000000001b888af
 5 ? nvoglv64.dll + 0x00000000009db00b
 6 ? nvoglv64.dll + 0x0000000001b888af
 7 ? nvoglv64.dll + 0x0000000000a51671
 8 ? nvoglv64.dll + 0x0000000001b888af
 9 ? nvoglv64.dll + 0x0000000001b8887f
10 ? nvoglv64.dll + 0x0000000001b888af
11 ? nvoglv64.dll + 0x00000000009db531
```

Archives:

- 263 archive(s), in the downstream application's crash-report mirror.
<!-- crash-reports:end -->

## Triage (2026-10-21)

- **Owner**: the engine.
- **Machines**: ≈61 (reports grouped by CPU + RAM + OS fingerprint on 2026-10-21; several reports per machine
  when every launch fails).
- **Reading**: `vkCreateInstance()` answers `VK_ERROR_INCOMPATIBLE_DRIVER`: no Vulkan driver usable. All 8.0.2 / engine 1.0.0, every report dies at `SessionOpened`, and each new launch reports the previous one: up to 15 reports per machine.
- **Next step**: Engine 1.0.1 (shipped with 8.0.3) classifies it as `NoVulkanDriver`: a dialog, exit code 97 (`docs/subsystems/vulkan/22-startup-refusals-told-to-the-user.md`). Confirm on the 8.0.3 reports that it is no longer a Fatal; what remains belongs to the downstream application: its crash reporter still reported an exit 97 as a crash at every launch.
- **Plan**: `CrashReport Solucius`, wave W1 — a plan of the downstream application.

## 8.0.3 status (checked 2026-10-21)

**Changed.** The machines have no usable Vulkan driver: the bundled loader (1.4.363) opens, then `vkCreateInstance()` answers `VK_ERROR_INCOMPATIBLE_DRIVER` — no ICD at all; the Vulkan 1.1 target of 8.0.3 does not change that. Engine 1.0.1 tells it instead of a Fatal: `NoVulkanDriver` dialog with the GPUs listed by the OS (`d166a93c`, `c4b115f8`), exit 97. These machines still cannot run the application, and its crash reporter still reported exit 97 at every launch.

Checked against the changes between 8.0.2 and 8.0.3 in the four repositories (the application 1.1.1 → 1.1.2, engine 1.0.0 → 1.0.1, its kernel 1.3.1 → 1.3.2, its frontend `47cbe7cd9` → `c3ab7b390`); nothing relevant after 8.0.3. Proof only comes from the 8.0.3 reports (plan § 5).

## What remains

- Read the journals of the archives counted above (in the downstream application's crash-report mirror).
- Find the defect, reproduce it, fix it where it lives.

## References

- The downstream application's crash-report documentation — what an archive holds, the flight recorder milestones.
- The downstream application's crash-report tool documentation — how this item was produced, how the cause is chosen.
