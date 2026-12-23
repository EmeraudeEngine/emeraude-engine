---
id: crash-vma-destroy-buffer-at-storage-buffer-release-ac4d2b
title: "vmaDestroyBuffer reads an invalid address while a storage buffer is released"
status: open
priority: high
scope: src/Vulkan/Buffer.cpp
opened: 2026-12-23
tags: [crash, crash-report-auto]
---

# vmaDestroyBuffer reads an invalid address while a storage buffer is released

> Dropped by the downstream application's crash-report tool: a cause seen in its production crash reports.
> The block between the `crash-reports` markers is rewritten at every run of that tool (found by its signature line,
> names of the application redacted); write outside it. Deleting the item closes the cause: a new report of it from a
> newer version is then flagged as a regression.

## Why

<!-- crash-reports:begin -->
| | |
|---|---|
| Machines | 1 — per version: 8.0.5 ×1 |
| Reports | 1 (first 2026-12-17, last 2026-12-17) |
| Versions | 8.0.5 ×1 |
| Platforms | macos ×1 |
| OS | Apple macOS 26.6 ×1 |
| GPU (selected) | Apple M4 (driver MoltenVK 1.4.2) ×1 |
| ANGLE backend | metal ×1 |
| Died at milestone | ApplicationStarted ×1 |
| Single-instance lock | Acquired ×1 |

- **Cause (normalized):** `EXC_BAD_ACCESS / KERN_INVALID_ADDRESS in the browser process: vmaDestroyBuffer < EmEn::Vulkan::Buffer::destroyFromHardware < std::__1::default_delete<EmEn::Vulkan::ShaderStorageBufferObject>::operator()[abi:nqe210106]`
- **Where:** `vendors/emeraude-engine/dependencies/VulkanMemoryAllocator/include/vk_mem_alloc.h:16974` — `vmaDestroyBuffer`
- **Signature:** `ac4d2bda7f2424ff`

Last error before the death (else the last trace), by number of reports:

- ×1 `browser process, then the run died at ApplicationStarted`

Traces of the main journal (normalized, latest report; around the Fatal trace when there is one):

```
[VulkanTransferManagerService][Info] (vendors/emeraude-engine/src/Vulkan/TransferManager.cpp `EmEn::Vulkan::TransferManager::releaseIdleStagingBuffers`) <n> staging buffers released (<n> MiB), <n> buffer and <n> image transfer operations kept.
[OverlaySurface][Success] (vendors/emeraude-engine/src/Overlay/Surface.cpp `EmEn::Overlay::Surface::importAcceleratedFrame`) Surface 'View3D' transition buffer committed by an accelerated frame (<n>x<n>px).
[VulkanTransferManagerService][Info] (vendors/emeraude-engine/src/Vulkan/TransferManager.cpp `EmEn::Vulkan::TransferManager::releaseIdleStagingBuffers`) <n> staging buffers released (<n> MiB), <n> buffer and <n> image transfer operations kept.
[VulkanTransferManagerService][Info] (vendors/emeraude-engine/src/Vulkan/TransferManager.cpp `EmEn::Vulkan::TransferManager::releaseIdleStagingBuffers`) <n> staging buffer released (<n>.52588e-<n> MiB), <n> buffer and <n> image transfer operations kept.
[VulkanTransferManagerService][Info] (vendors/emeraude-engine/src/Vulkan/TransferManager.cpp `EmEn::Vulkan::TransferManager::releaseIdleStagingBuffers`) <n> staging buffer released (<n> MiB), <n> buffer and <n> image transfer operations kept. (×4)
```

Native stacks of the latest report (minidumps, crashing thread; `?` = guessed by stack scanning):

```
EXC_BAD_ACCESS / KERN_INVALID_ADDRESS in the browser process
 0   Emeraude!vmaDestroyBuffer [vendors/emeraude-engine/dependencies/VulkanMemoryAllocator/include/vk_mem_alloc.h:16974]
 1   Emeraude!EmEn::Vulkan::Buffer::destroyFromHardware() [vendors/emeraude-engine/src/Vulkan/Buffer.cpp:149]
 2   Emeraude!std::__1::default_delete<EmEn::Vulkan::ShaderStorageBufferObject>::operator()[abi:nqe210106](EmEn::Vulkan::ShaderStorageBufferObject*) const [unique_ptr.h:77]
 3   Emeraude!EmEn::Vulkan::DeferredDestructor::retireObject(std::__1::shared_ptr<void>) [vendors/emeraude-engine/src/Vulkan/DeferredDestructor.hpp:164]
 4   Emeraude!EmEn::Graphics::Geometry::IndexedVertexResource::destroyFromHardware(bool) [vendors/emeraude-engine/src/Graphics/Geometry/IndexedVertexResource.cpp:171]
 5   Emeraude!EmEn::Graphics::Geometry::IndexedVertexResource::~IndexedVertexResource() [vendors/emeraude-engine/src/Graphics/Geometry/IndexedVertexResource.hpp:109]
 6   Emeraude!EmEn::Scenes::Editor::Gizmo::Rotate::~Rotate() [vendors/emeraude-engine/src/Scenes/Editor/Gizmo/Rotate.hpp:48]
 7   Emeraude!EmEn::Scenes::Editor::Manager::~Manager() [vendors/emeraude-engine/src/Scenes/Editor/Manager.cpp:298]
 8   Emeraude!EmEn::Scenes::Manager::~Manager() [vendors/emeraude-engine/src/Scenes/Manager.hpp:162]
 9   Emeraude!EmEn::Core::~Core() [vendors/emeraude-engine/src/Core.cpp:193]
10   <a frame of the downstream application>
11   dyld + 0x00000000000204e0
```

Archives:

- 1 archive(s), in the downstream application's crash-report mirror.
<!-- crash-reports:end -->

## Triage (2026-12-23)

One machine, macOS. Not diagnosed: the release order against the allocator is the first thing to check.

## References

- The downstream application's crash-report documentation — what an archive holds, how the cause is chosen.
