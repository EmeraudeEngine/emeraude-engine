---
id: crash-intel-driver-crash-saving-the-pipeline-cache-cca27d
title: "Intel Vulkan driver — crash in vkGetPipelineCacheData while the pipeline cache is saved at exit"
status: open
priority: high
scope: src/Graphics/Renderer.cpp
opened: 2026-11-10
tags: [crash, crash-report-auto, crash-vulkan-driver]
needs: [crash-reports]
---

# Intel Vulkan driver — crash in vkGetPipelineCacheData while the pipeline cache is saved at exit

> Dropped by the downstream application's crash-report tool: a cause seen in its production crash reports.
> The block between the `crash-reports` markers is rewritten at every run of that tool (found by its signature line,
> names of the application redacted); write outside it. Deleting the item closes the cause: a new report of it from a
> newer version is then flagged as a regression.

## Why

<!-- crash-reports:begin -->
| | |
|---|---|
| Machines | 17 — per version: 8.0.4 ×4, 8.0.5 ×11, 8.0.7 ×2 |
| Reports | 66 (first 2026-11-09, last 2026-12-21) |
| Versions | 8.0.5 ×46, 8.0.4 ×18, 8.0.7 ×2 |
| Platforms | windows ×66 |
| OS | Windows 10 Pro ×37, Windows 11 Home ×24, Windows 10 Home ×2, Windows 11 Pro ×2, Windows 10 Enterprise ×1 |
| GPU (selected) | Intel(R) HD Graphics 530 (driver 100.8142) ×19, Intel(R) HD Graphics 510 (driver 100.8142) ×11, Intel(R) UHD Graphics 630 (driver 100.7925) ×8, Intel(R) UHD Graphics (driver 100.7926) ×7, Intel(R) UHD Graphics 630 (driver 100.7528) ×6, Intel(R) Iris(R) Plus Graphics (driver 100.7926) ×3, … (6 more) |
| ANGLE backend | d3d11 ×66 |
| Died at milestone | Stopping ×65, ApplicationStarted ×1 |
| Single-instance lock | Acquired ×66 |

- **Cause (normalized):** `EXCEPTION_ACCESS_VIOLATION_READ in the browser process: igvk64.dll`
- **Where:** `igvk64.dll` (no symbols: a driver or a system library)
- **Signature:** `cca27d1de81bb90a`

Last error before the death (else the last trace), by number of reports:

- ×65 `browser process, then the run died at Stopping`
- ×1 `browser process, then the run died at ApplicationStarted`

Traces of the main journal (normalized, latest report; around the Fatal trace when there is one):

```
[Core][Success] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::terminate`) OverlayManagerService secondary service terminated gracefully!
[SystemNotificationService][Info] (vendors/emeraude-engine/src/SystemNotification.cpp `EmEn::SystemNotification::onTerminate`) System notification service terminated.
[Core][Success] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::terminate`) SystemNotificationService secondary service terminated gracefully!
[Core][Success] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::terminate`) AudioManagerService secondary service terminated gracefully!
[Core][Success] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::terminate`) PhysicsManagerService secondary service terminated gracefully!
[RendererService][Info] (vendors/emeraude-engine/src/Graphics/Renderer.cpp `EmEn::Graphics::Renderer::requestShutdown`) Graceful shutdown requested. Waiting for frames in-flight to complete...
[RendererService][Info] (vendors/emeraude-engine/src/Graphics/Renderer.cpp `EmEn::Graphics::Renderer::requestShutdown`) All frames in-flight have completed.
[VulkanDevice][Info] (vendors/emeraude-engine/src/Vulkan/Device.cpp `EmEn::Vulkan::Device::getPipelineCacheData`) The restored and live pipeline caches merged in <n> ms.
```

Native stacks of the latest report (minidumps, crashing thread; `?` = guessed by stack scanning):

```
EXCEPTION_ACCESS_VIOLATION_READ in the browser process
 0   igvk64.dll + 0x000000000082a35c
 1 ? igvk64.dll + 0x000000000065da62
 2 ? Emeraude.dll!_malloc_base(unsigned long long) [src/appcrt/heap/malloc_base.cpp:34]
 3 ? ? + 0x0000025b904cdba7
 4 ? igvk64.dll + 0x000000000065c31e
 5 ? Emeraude.dll!std::vector<unsigned char,std::allocator<unsigned char> >::assign(const unsigned long long, unsigned char const&) [vector:1362]
 6 ? Emeraude.dll!EmEn::Vulkan::(anonymous namespace)::readPipelineCacheData(VkDevice_T*, VkPipelineCache_T*, std::vector<unsigned char,std::allocator<unsigned char> >&) [vendors/emeraude-engine/src/Vulkan/Device.cpp:1328]
 7 ? Emeraude.dll!EmEn::Vulkan::Device::getPipelineCacheData(std::vector<unsigned char,std::allocator<unsigned char> >&) const [vendors/emeraude-engine/src/Vulkan/Device.cpp:1400]
 8 ? Emeraude.dll!EmEn::Graphics::Renderer::savePipelineCache() const [vendors/emeraude-engine/src/Graphics/Renderer.cpp:4658]
 9 ? Emeraude.dll!EmEn::Graphics::Renderer::onTerminate() [vendors/emeraude-engine/src/Graphics/Renderer.cpp:1099]
10 ? Emeraude.dll!EmEn::Core::terminate() [vendors/emeraude-engine/src/Core.cpp:2284]
11 ? Emeraude.dll!EmEn::Core::run() [vendors/emeraude-engine/src/Core.cpp:861]
```

Archives:

- 66 archive(s), in the downstream application's crash-report mirror.
<!-- crash-reports:end -->

## Triage (2026-11-10)

- **Owner**: the engine. 1 Windows machine (Intel UHD Graphics 630, driver 100.7925), 4 reports in 8.0.4, every one
  at `Stopping`.
- **Stack** (symbolized): `Core::run()` → `Core::terminate()` → `Renderer::onTerminate()` →
  `Renderer::savePipelineCache()` → `Device::getPipelineCacheData()` → `readPipelineCacheData()` (`Device.cpp`, the
  `vkGetPipelineCacheData` call) → an access violation inside `igvk64.dll`. The driver crashes when asked for its
  cache data; the run had worked, only the exit fails (the crash is reported, the user's next launch starts).
- Found on 2026-11-10 once the crash-report tool named the causes of driver crashes without symbols (they were
  counted as silent deaths).

- **2026-11-15, mitigated (owner decision: a save marker)**. The minidump's stack holds the destination buffer
  already sized — the size query had returned, the DATA call is the one which dies (frames guessed by stack
  scanning: likely, not certain) — and every journal stops right after the merge of the restored and the live
  caches. The save now leaves a marker around the driver's calls; the launch which finds it writes a refusal naming
  the device and its driver, and the cache is no longer saved with them until the driver changes
  (`docs/subsystems/vulkan/18-vkpipelinecache-the-driver-cache-the-engine-now-owns.md` § A SAVE marker, and a
  refusal). That machine will crash ONCE more at exit with the first version which ships it, then stop. Proven on
  Linux by fault injection (nine launches). "Save earlier" was rejected (a death at exit would move into the
  session); a list of drivers was not needed. Verified on macOS and Windows the same day (peers' round 7, a marker
  created by hand, six launches each: vulkan doc 18).

## Sibling closed (2026-12-19): a write access violation in an Intel driver thread

`crash-intel-vulkan-driver-write-access-violation-feb826` (1 report, 1 Windows machine, 8.0.4, during use) was closed
on 2026-12-19 on the owner's word; the crash-report tool flags a new report of it as a regression. Intel Iris Xe,
driver 101.4502 (old); only `igvk64.dll` frames (and `RPCRT4.dll`): a thread of the driver itself, no engine frame. If
it comes back on more machines, compare the driver versions: an old-driver warning at startup may be the only lever.

## What remains

- None of the reports so far ran the mitigation (checked 2026-12-19): the downstream application's 8.0.5, the last
  version with reports, shipped engine `7a91488a` (tag 1.3.0, 2026-11-12), which predates `9f9ef6dd` (2026-11-15; first
  tag containing it: 1.3.1). Its builds for every OS were made before `9f9ef6dd` existed.
- On the reports of the first release which ships it: at most one report of this signature per machine and driver
  version, then none; the journal of the launch after it holds "The previous run crashed while saving the pipeline
  cache". Then delete the item.

## References

- The downstream application's crash-report documentation — what an archive holds, the minidumps.
- The downstream application's crash-report tool documentation — how this item was produced, how the cause is chosen.
