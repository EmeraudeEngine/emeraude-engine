---
id: crash-overlay-upload-maps-an-invalid-buffer-58f02f
title: "The overlay upload maps a staging buffer whose memory is invalid"
status: open
priority: high
scope: src/Vulkan/DeviceMemory.cpp
opened: 2026-12-23
tags: [crash, crash-report-auto]
---

# The overlay upload maps a staging buffer whose memory is invalid

> Dropped by the downstream application's crash-report tool: a cause seen in its production crash reports.
> The block between the `crash-reports` markers is rewritten at every run of that tool (found by its signature line,
> names of the application redacted); write outside it. Deleting the item closes the cause: a new report of it from a
> newer version is then flagged as a regression.

## Why

<!-- crash-reports:begin -->
| | |
|---|---|
| Machines | 3 — per version: 8.0.5 ×2, 8.0.7 ×1 |
| Reports | 13 (first 2026-11-29, last 2026-12-21) |
| Versions | 8.0.7 ×8, 8.0.5 ×5 |
| Platforms | windows ×13 |
| OS | Windows 11 Pro ×13 |
| GPU (selected) | NVIDIA GeForce RTX 4070 (driver 621.1) ×8, NVIDIA GeForce GTX 1080 (driver 560.94) ×2, NVIDIA GeForce RTX 3050 Ti Laptop GPU (driver 610.74) ×2, NVIDIA GeForce RTX 3070 (driver 621.47) ×1 |
| ANGLE backend | d3d11 ×13 |
| Died at milestone | ApplicationStarted ×13 |
| Single-instance lock | Acquired ×13 |

- **Cause (normalized):** `EXCEPTION_ACCESS_VIOLATION_READ in the browser process: EmEn::Vulkan::DeviceMemory::mapMemory < EmEn::Vulkan::Buffer::writeData < EmEn::Vulkan::Image::writeData`
- **Where:** `vendors/emeraude-engine/src/Vulkan/DeviceMemory.cpp:117` — `EmEn::Vulkan::DeviceMemory::mapMemory`
- **Signature:** `58f02fac459654e9`

Last error before the death (else the last trace), by number of reports:

- ×13 `browser process, then the run died at ApplicationStarted`

Traces of the main journal (normalized, latest report; around the Fatal trace when there is one):

```
[VulkanBuffer][Error] (vendors/emeraude-engine/src/Vulkan/Buffer.cpp `EmEn::Vulkan::Buffer::createWithVMA`) Unable to create a buffer with VMA : VK_ERROR_OUT_OF_DEVICE_MEMORY ! (×2)
[VulkanImageTransferOperation][Error] (vendors/emeraude-engine/src/Vulkan/ImageTransferOperation.cpp `EmEn::Vulkan::ImageTransferOperation::createOnHardware`) Unable to create the stage buffer!
[VulkanTransferManagerService][Error] (vendors/emeraude-engine/src/Vulkan/TransferManager.cpp `EmEn::Vulkan::TransferManager::getAndReserveImageTransferOperation`) Unable to create a new staging buffer of <n> bytes !
[OverlaySurface][Warning] (vendors/emeraude-engine/src/Overlay/Surface.cpp `EmEn::Overlay::Surface::uploadActiveBuffer`) Partial upload failed for surface 'ViewUI', falling back to a full one.
[VulkanDeviceMemory][Error] (vendors/emeraude-engine/src/Vulkan/DeviceMemory.cpp `EmEn::Vulkan::DeviceMemory::createOnHardware`) Unable to allocate <n> bytes (alignment:<n> bytes) in the device memory <n> : VK_ERROR_OUT_OF_DEVICE_MEMORY !
[VulkanImage][Error] (vendors/emeraude-engine/src/Vulkan/Image.cpp `EmEn::Vulkan::Image::importFromWin32Handle`) Unable to import the external D3D11 texture memory (handle @@0000000000002B0C) !
[a line of the downstream application, redacted]
```

Native stacks of the latest report (minidumps, crashing thread; `?` = guessed by stack scanning):

```
EXCEPTION_ACCESS_VIOLATION_READ in the browser process
 0   Emeraude.dll!EmEn::Vulkan::DeviceMemory::mapMemory(unsigned long long, unsigned long long) const [vendors/emeraude-engine/src/Vulkan/DeviceMemory.cpp:117]
 1   Emeraude.dll!EmEn::Vulkan::Buffer::writeData(EmEn::Vulkan::MemoryRegion const&) const [vendors/emeraude-engine/src/Vulkan/Buffer.cpp:536]
 2   Emeraude.dll!EmEn::Vulkan::Image::writeData(EmEn::Vulkan::TransferManager&, EmEn::Vulkan::MemoryRegion const&) [vendors/emeraude-engine/src/Vulkan/Image.cpp:959]
 3   Emeraude.dll!EmEn::Overlay::Surface::uploadActiveBuffer(EmEn::Graphics::Renderer&, EmEn::Base::Math::Space2D::AARectangle<unsigned int> const&, unsigned long long&, bool&) [vendors/emeraude-engine/src/Overlay/Surface.cpp:447]
 4   Emeraude.dll!EmEn::Overlay::Surface::processUpdates(EmEn::Graphics::Renderer&) [vendors/emeraude-engine/src/Overlay/Surface.cpp:520]
 5   Emeraude.dll!EmEn::Overlay::UIScreen::processSurfaceUpdates(bool) [vendors/emeraude-engine/src/Overlay/UIScreen.cpp:72]
 6   Emeraude.dll!EmEn::Overlay::Manager::updateVideoMemory() [vendors/emeraude-engine/src/Overlay/Manager.cpp:713]
 7   Emeraude.dll!EmEn::Core::renderingTask(std::stop_token const&) [vendors/emeraude-engine/src/Core.cpp:411]
 8   Emeraude.dll!EmEn::Base::Thread::entryPoint(void*) [vendors/emeraude-engine/dependencies/emeraude-base/src/Thread.cpp:304]
 9   Emeraude.dll!thread_start<unsigned int (__cdecl*)(void *),<n>>(void* const) [src/appcrt/startup/thread.cpp:97]
10   KERNEL32.DLL + 0x000000000002dda6
11 ? ntdll.dll + 0x00000000000c9c6b
```

Archives:

- 13 archive(s), in the downstream application's crash-report mirror.
<!-- crash-reports:end -->

## Triage (2026-12-23)

`Overlay::Surface::uploadActiveBuffer()` writes into a staging buffer and `DeviceMemory::mapMemory()` reads an invalid
address. 3 machines, 13 reports: some machines crash at every run. Read the traces before the crash first (a failed allocation?).

## References

- The downstream application's crash-report documentation — what an archive holds, how the cause is chosen.
