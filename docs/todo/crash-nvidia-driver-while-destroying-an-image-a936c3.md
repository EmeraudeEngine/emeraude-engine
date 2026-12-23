---
id: crash-nvidia-driver-while-destroying-an-image-a936c3
title: "NVIDIA driver access violation while an image is destroyed"
status: open
priority: high
scope: src/Vulkan/Image.cpp
opened: 2026-12-23
tags: [crash, crash-report-auto]
---

# NVIDIA driver access violation while an image is destroyed

> Dropped by the downstream application's crash-report tool: a cause seen in its production crash reports.
> The block between the `crash-reports` markers is rewritten at every run of that tool (found by its signature line,
> names of the application redacted); write outside it. Deleting the item closes the cause: a new report of it from a
> newer version is then flagged as a regression.

## Why

<!-- crash-reports:begin -->
| | |
|---|---|
| Machines | 1 — per version: 8.0.5 ×1 |
| Reports | 1 (first 2026-11-30, last 2026-11-30) |
| Versions | 8.0.5 ×1 |
| Platforms | windows ×1 |
| OS | Windows 11 Pro ×1 |
| GPU (selected) | NVIDIA RTX 2000 Ada Generation Laptop GPU (driver 596.58) ×1 |
| ANGLE backend | d3d11 ×1 |
| Died at milestone | ApplicationStarted ×1 |
| Single-instance lock | Acquired ×1 |

- **Cause (normalized):** `EXCEPTION_ACCESS_VIOLATION_WRITE in the browser process: nvoglv64.dll < EmEn::Vulkan::Image::destroyFromHardware`
- **Where:** `vendors/emeraude-engine/src/Vulkan/Image.cpp:422` — `EmEn::Vulkan::Image::destroyFromHardware`
- **Signature:** `a936c327e82891d8`

Last error before the death (else the last trace), by number of reports:

- ×1 `browser process, then the run died at ApplicationStarted`

Traces of the main journal (normalized, latest report; around the Fatal trace when there is one):

```
[VulkanDeviceMemory][Error] (vendors/emeraude-engine/src/Vulkan/DeviceMemory.cpp `EmEn::Vulkan::DeviceMemory::createOnHardware`) Unable to allocate <n> bytes (alignment:<n> bytes) in the device memory <n> : VK_ERROR_OUT_OF_DEVICE_MEMORY !
[VulkanImage][Error] (vendors/emeraude-engine/src/Vulkan/Image.cpp `EmEn::Vulkan::Image::importFromWin32Handle`) Unable to import the external D3D11 texture memory (handle @@<n>) !
[a line of the downstream application, redacted]
[VulkanDeviceMemory][Error] (vendors/emeraude-engine/src/Vulkan/DeviceMemory.cpp `EmEn::Vulkan::DeviceMemory::createOnHardware`) Unable to allocate <n> bytes (alignment:<n> bytes) in the device memory <n> : VK_ERROR_OUT_OF_DEVICE_MEMORY !
[VulkanImage][Error] (vendors/emeraude-engine/src/Vulkan/Image.cpp `EmEn::Vulkan::Image::importFromWin32Handle`) Unable to import the external D3D11 texture memory (handle @@00000000000035F0) !
[a line of the downstream application, redacted]
[VulkanSwapChain][Error] (vendors/emeraude-engine/src/Vulkan/SwapChain.cpp `EmEn::Vulkan::SwapChain::createBaseSwapChain`) Unable to create the swap-chain : VK_ERROR_OUT_OF_DEVICE_MEMORY !
[VulkanSwapChain][Error] (vendors/emeraude-engine/src/Vulkan/SwapChain.cpp `EmEn::Vulkan::SwapChain::recreate`) Unable to recreate the base of the swap-chain !
```

Native stacks of the latest report (minidumps, crashing thread; `?` = guessed by stack scanning):

```
EXCEPTION_ACCESS_VIOLATION_WRITE in the browser process
 0   nvoglv64.dll + 0x0000000000e083a0
 1   Emeraude.dll!EmEn::Vulkan::Image::destroyFromHardware() [vendors/emeraude-engine/src/Vulkan/Image.cpp:422]
```

Archives:

- 1 archive(s), in the downstream application's crash-report mirror.
<!-- crash-reports:end -->

## Triage (2026-12-23)

One machine. Not diagnosed.

## References

- The downstream application's crash-report documentation — what an archive holds, how the cause is chosen.
