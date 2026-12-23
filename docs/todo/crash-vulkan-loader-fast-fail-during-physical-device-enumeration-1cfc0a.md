---
id: crash-vulkan-loader-fast-fail-during-physical-device-enumeration-1cfc0a
title: "Crash reports: the Vulkan loader fast-fails while the physical devices are enumerated (the device list changes during enumeration)"
status: open
priority: high
scope: src/Vulkan/Instance.cpp (preparePhysicalDevices), src/Vulkan/PhysicalDevice.cpp
opened: 2026-11-18
tags: [crash, crash-report-auto, crash-vulkan-driver, vulkan, loader, startup, windows]
needs: [crash-reports]
---

# Crash reports: the Vulkan loader fast-fails while the physical devices are enumerated (the device list changes during enumeration)

Triaged 2026-11-18. 1 machine, 7 reports (every launch), Windows, at `SessionOpened`.

**Evidence:** `EXCEPTION_STACK_BUFFER_OVERRUN / FAST_FAIL_FATAL_APP_EXIT` inside `vulkan-1.dll`, reached from
`PhysicalDevice::PhysicalDevice` (`PhysicalDevice.cpp:58`) during `Instance::preparePhysicalDevices`. Just before, the
engine traced "The physical device list changed during its enumeration (… retries, last answer VK_INCOMPLETE)": the
loader or a driver changes the device list between two calls, and a query on one of those devices aborts in the loader.

**Next.** Read the report's GPUs and loader version; check what `PhysicalDevice.cpp:58` queries first and whether a
device that disappeared between the enumeration and the query can be skipped instead of queried. One machine: likely a
driver / layer installation issue, but the engine should survive it.

**Fix (2026-11-18, engine `develop`, not shipped yet).** The machines of the reports were found: 12 reports on 3 hybrid
Windows laptops, all with a 2020 AMD driver (27.20.10xx), all "8 retries, VK_INCOMPLETE" then the abort; no working
machine ever showed that trace. A list that never settles is no longer used: `Instance::preparePhysicalDevices()`
queries no device and fails, and the startup is refused as an outdated driver naming the GPUs the OS lists (exit 97,
"update the graphics driver"); `docs/subsystems/vulkan/22-startup-refusals-told-to-the-user.md`. Proven by
`--inject-unstable-device-list`. **Close this item only on the reports of the release that ships it** (the cause must
turn into a startup refusal).

## Why

<!-- crash-reports:begin -->
| | |
|---|---|
| Machines | 3 — per version: 8.0.5 ×3 |
| Reports | 16 (first 2026-11-17, last 2026-12-11) |
| Versions | 8.0.5 ×16 |
| Platforms | windows ×16 |
| OS | Windows 11 Home ×14, Windows 11 Pro ×2 |
| GPU (selected) | unknown ×16 |
| ANGLE backend | d3d11 ×16 |
| Died at milestone | SessionOpened ×16 |
| Single-instance lock | Acquired ×16 |

- **Cause (normalized):** `EXCEPTION_STACK_BUFFER_OVERRUN / FAST_FAIL_FATAL_APP_EXIT in the browser process: vulkan-1.dll`
- **Where:** `vulkan-1.dll` (no symbols: a driver or a system library)
- **Signature:** `1cfc0ac10a02b89a`

Last error before the death (else the last trace), by number of reports:

- ×16 `browser process, then the run died at SessionOpened`

Traces of the main journal (normalized, latest report; around the Fatal trace when there is one):

```
[a line of the downstream application, redacted] (×5)
[Core][Success] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::initializeCoreLevel`) PlatformManagerService service up!
[VulkanInstanceService][Warning] (vendors/emeraude-engine/src/Vulkan/Instance.cpp `EmEn::Vulkan::Instance::preparePhysicalDevices`) The physical device list changed during its enumeration (<n> retries, last answer VK_INCOMPLETE) : the last list is used.
[VulkanInstanceService][Info] (vendors/emeraude-engine/src/Vulkan/Instance.cpp `EmEn::Vulkan::Instance::preparePhysicalDevices`) <n> physical device(s) found.
```

Native stacks of the latest report (minidumps, crashing thread; `?` = guessed by stack scanning):

```
EXCEPTION_STACK_BUFFER_OVERRUN / FAST_FAIL_FATAL_APP_EXIT in the browser process
 0   vulkan-1.dll + 0x00000000000eae75
 1 ? vulkan-1.dll + 0x000000000007a641
 2 ? vulkan-1.dll + 0x00000000001642ef
 3 ? Emeraude.dll!EmEn::Vulkan::PhysicalDevice::PhysicalDevice(VkPhysicalDevice_T* const&, unsigned int) [vendors/emeraude-engine/src/Vulkan/PhysicalDevice.cpp:58]
 4 ? Emeraude.dll!EmEn::Vulkan::Instance::preparePhysicalDevices() [vendors/emeraude-engine/src/Vulkan/Instance.cpp:438]
 5 ? Emeraude.dll!EmEn::Vulkan::Instance::onInitialize() [vendors/emeraude-engine/src/Vulkan/Instance.cpp:332]
 6 ? Emeraude.dll!EmEn::ServiceInterface::initialize() [vendors/emeraude-engine/src/ServiceInterface.hpp:122]
 7 ? Emeraude.dll!EmEn::ServiceInterface::initialize(std::vector<EmEn::ServiceInterface *,std::allocator<EmEn::ServiceInterface *> >&) [vendors/emeraude-engine/src/ServiceInterface.hpp:142]
 8 ? Emeraude.dll!EmEn::Core::initializeCoreLevel() [vendors/emeraude-engine/src/Core.cpp:1225]
 9 ? Emeraude.dll!EmEn::Core::run() [vendors/emeraude-engine/src/Core.cpp:653]
10 ? <a frame of the downstream application>
11 ? <a frame of the downstream application>
```

Archives:

- 16 archive(s), in the downstream application's crash-report mirror.
<!-- crash-reports:end -->

## Audit (2026-12-19, Windows)

The fix is in `develop` (`25ca1409`). Windows, RTX 3500 Ada + Intel UHD, Release, validation layer:
`EmeraudeStartupFaultInjection --inject-unstable-device-list` queries no device, refuses the startup as "Graphics
driver too old" naming both GPUs, exit 97, 0 VUID (`docs/subsystems/vulkan/22-startup-refusals-told-to-the-user.md`
§ Verified). The proof stays the reports of the release that ships it.

## What remains

- Read the journals of the archives counted above (in the downstream application's crash-report mirror).
- Find the defect, reproduce it, fix it where it lives.

## References

- The downstream application's crash-report documentation — what an archive holds, the flight recorder milestones.
- The downstream application's crash-report tool documentation — how this item was produced, how the cause is chosen.
