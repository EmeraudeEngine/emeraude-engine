---
id: crash-nvidia-vulkan-driver-read-access-violation-3890c2
title: "NVIDIA Vulkan driver — read access violation inside the driver"
status: open
priority: high
scope: Vulkan driver
opened: 2026-11-10
tags: [crash, crash-report-auto, crash-vulkan-driver]
needs: [crash-reports]
---

# NVIDIA Vulkan driver — read access violation inside the driver

> Dropped by the downstream application's crash-report tool: a cause seen in its production crash reports.
> The block between the `crash-reports` markers is rewritten at every run of that tool (found by its signature line,
> names of the application redacted); write outside it. Deleting the item closes the cause: a new report of it from a
> newer version is then flagged as a regression.

## Why

<!-- crash-reports:begin -->
| | |
|---|---|
| Machines | 6 — per version: 8.0.4 ×3, 8.0.5 ×2, 8.0.7 ×1 |
| Reports | 9 (first 2026-11-06, last 2026-12-21) |
| Versions | 8.0.7 ×4, 8.0.4 ×3, 8.0.5 ×2 |
| Platforms | windows ×9 |
| OS | Windows 11 Pro ×6, Windows 10 Home ×1, Windows 10 Pro ×1, Windows 11 Home ×1 |
| GPU (selected) | NVIDIA GeForce RTX 3070 Ti Laptop GPU (driver 621.47) ×4, Intel(R) UHD Graphics 770 (driver 101.6129) ×1, NVIDIA GeForce GTX 1060 (driver 566.36) ×1, NVIDIA GeForce RTX 3060 (driver 610.62) ×1, NVIDIA GeForce RTX 3080 (driver 616.92) ×1, unknown ×1 |
| ANGLE backend | d3d11 ×9 |
| Died at milestone | ApplicationStarted ×8, CoreStarted ×1 |
| Single-instance lock | Acquired ×9 |

- **Cause (normalized):** `EXCEPTION_ACCESS_VIOLATION_READ in the browser process: nvoglv64.dll`
- **Where:** `nvoglv64.dll` (no symbols: a driver or a system library)
- **Signature:** `3890c27630f0c7de`

Last error before the death (else the last trace), by number of reports:

- ×8 `browser process, then the run died at ApplicationStarted`
- ×1 `browser process, then the run died at CoreStarted`

Traces of the main journal (normalized, latest report; around the Fatal trace when there is one):

```
[VulkanSwapChain][Error] (vendors/emeraude-engine/src/Vulkan/SwapChain.cpp `EmEn::Vulkan::SwapChain::createFramebuffer`) Unable to create the swap-chain images !
[VulkanSwapChain][Error] (vendors/emeraude-engine/src/Vulkan/SwapChain.cpp `EmEn::Vulkan::SwapChain::recreate`) Unable to complete the framebuffer !
[VulkanDeviceMemory][Error] (vendors/emeraude-engine/src/Vulkan/DeviceMemory.cpp `EmEn::Vulkan::DeviceMemory::createOnHardware`) Unable to allocate <n> bytes (alignment:<n> bytes) in the device memory <n> : VK_ERROR_OUT_OF_DEVICE_MEMORY !
[VulkanImage][Error] (vendors/emeraude-engine/src/Vulkan/Image.cpp `EmEn::Vulkan::Image::importFromWin32Handle`) Unable to import the external D3D11 texture memory (handle @@00000000000011D0) !
[a line of the downstream application, redacted]
[VulkanDeviceMemory][Error] (vendors/emeraude-engine/src/Vulkan/DeviceMemory.cpp `EmEn::Vulkan::DeviceMemory::createOnHardware`) Unable to allocate <n> bytes (alignment:<n> bytes) in the device memory <n> : VK_ERROR_OUT_OF_DEVICE_MEMORY !
[VulkanImage][Error] (vendors/emeraude-engine/src/Vulkan/Image.cpp `EmEn::Vulkan::Image::importFromWin32Handle`) Unable to import the external D3D11 texture memory (handle @@00000000000011D0) !
[a line of the downstream application, redacted]
```

Native stacks of the latest report (minidumps, crashing thread; `?` = guessed by stack scanning):

```
EXCEPTION_ACCESS_VIOLATION_READ in the browser process
 0   nvoglv64.dll + 0x0000000000e0b2af
 1 ? nvoglv64.dll + 0x0000000000dc9d32
 2 ? nvoglv64.dll + 0x0000000000dc9d32
 3 ? nvoglv64.dll + 0x0000000000dc6be4
 4 ? nvoglv64.dll + 0x0000000000dc9f62
 5 ? nvoglv64.dll + 0x0000000000dc8dd2
 6 ? nvoglv64.dll + 0x0000000000dc8f40
 7 ? nvoglv64.dll + 0x0000000000dc8980
 8 ? nvoglv64.dll + 0x0000000000e15f62
 9 ? nvoglv64.dll + 0x0000000000e041e0
10 ? nvoglv64.dll + 0x0000000000dfd3b9
11 ? nvoglv64.dll + 0x00000000010b4cf7
```

Archives:

- 9 archive(s), in the downstream application's crash-report mirror.
<!-- crash-reports:end -->

## Triage (2026-11-10)

- **Owner**: the engine (a driver crash in its process). 2 Windows machines in 8.0.4, during use: an RTX 3060
  (driver 610.62) and a hybrid machine whose SELECTED device is an Intel UHD Graphics 770 — the NVIDIA driver
  (`nvoglv64.dll`, NVIDIA's Vulkan driver) is loaded anyway by the device enumeration and crashes in its own code.
- **Stack**: only `nvoglv64.dll` frames, no engine frame.
- Found on 2026-11-10 once the crash-report tool named the causes of driver crashes without symbols.

## Measured (2026-12-19, Windows hybrid): the unselected NVIDIA driver keeps a thread of its own

Windows, i7-13850HX, Intel UHD (RaptorLake-S, driver 101.7088) + NVIDIA RTX 3500 Ada Laptop (driver 596.58) — the
same hybrid layout as the report whose selected device is an Intel UHD 770. projet-alpha Release, engine `c4124146`,
window-less, the modules and every thread's start address read from outside the process 10 s after startup, then
15 s after loading `default`:

| Selected device | NVIDIA modules loaded | Threads started in `nvoglv64.dll` | Threads started in `nvcuda64.dll` |
|---|---|---|---|
| Intel, forced (`ForceGPU`) | `nvoglv64.dll`, `nvgpucomp64.dll` | **1**, for the whole run | 0 |
| NVIDIA (the default choice) | `nvoglv64.dll`, `nvgpucomp64.dll` | 8 | 3 |

So on a hybrid machine running on the Intel device, NVIDIA's Vulkan driver (`nvoglv64.dll`, its ICD) is loaded by the
instance — the Vulkan loader loads every ICD at `vkCreateInstance()` / `vkEnumeratePhysicalDevices()` and keeps them
until `vkDestroyInstance()` — and it runs a thread of its own for the whole run. A crash on that thread has only driver
frames, which matches the report's stack (no engine frame, `ntdll` and `KERNELBASE` in between). Not traced: whether
an engine call still reaches the unselected driver after the selection (only the thread counts were read).

What the engine could do, NOT decided (owner): select the device on a probe instance, destroy it, then create the real
instance with the loader restricted to the chosen driver (`VK_LOADER_DRIVERS_SELECT`, loader 1.3.234+; set in the
process environment before `vkCreateInstance()`), so an unselected driver never runs in the process. Cost: a second
instance at startup and a dependency on the loader's filter. Unreal Engine 5 and Unity: no such filter is known from
their public documentation (not researched further), so they likely carry the same exposure. Of the 3 reports only ONE is the hybrid case (one ran on the RTX 3060 it selected, one names
no GPU), so it would answer a third of this item at most: wait for more reports before deciding.

## What remains

- With more reports: compare the driver versions; on the hybrid machine, check what calls into the unselected
  NVIDIA driver (the enumeration, a second device for compute, the video encoder).

## References

- The downstream application's crash-report documentation — what an archive holds, the minidumps.
- The downstream application's crash-report tool documentation — how this item was produced, how the cause is chosen.
