---
id: crash-exit-code-98-after-stopping-80d5c2
title: "Crash reports: Exit code 98 after Stopping"
status: open
priority: high
scope: src/Core.cpp, src/Vulkan/Device.cpp
opened: 2026-10-21
tags: [crash, crash-report-auto, crash-device-lost]
needs: [crash-reports]
---

# Crash reports: Exit code 98 after Stopping

> Dropped by the downstream application's crash-report tool: a cause never seen before in the production crash reports.
> **Triage**: confirm it is a defect, give the file a better name, move it to the repository that owns the defect
> (an engine defect goes to `vendors/emeraude-engine/docs/todo/`, …) and rank it. The block between the
> `crash-reports` markers is rewritten at every run, wherever the item went (it is found by its signature line);
> write outside it. Deleting the item closes the cause: a new report of it is then flagged as a regression.

## Why

<!-- crash-reports:begin -->
| | |
|---|---|
| Machines | 96 — per version: 8.0.2 ×36, 8.0.3 ×34, 8.0.4 ×25, 8.0.5 ×1 |
| Reports | 142 (first 2026-10-16, last 2026-11-19) |
| Versions | 8.0.2 ×56, 8.0.3 ×56, 8.0.4 ×29, 8.0.5 ×1 |
| Platforms | windows ×131, macos ×8, linux ×3 |
| OS | Windows 11 Pro ×62, Windows 11 Home ×38, Windows 10 Home Single Language ×10, Windows 10 Home ×9, Windows 10 Pro ×9, Apple macOS 26.5 ×5, … (7 more) |
| GPU (selected) | Apple M1 (driver MoltenVK 1.4.2) ×8, NVIDIA GeForce GTX 1050 Ti (driver 581.80) ×8, Intel(R) Arc(TM) 140V GPU (16GB) (driver 101.8132) ×7, AMD Radeon Pro WX 3100 (driver 2.0.250) ×4, AMD Radeon RX 9070 XT (driver 2.0.416) ×4, NVIDIA GeForce MX150 (driver 511.69) ×4, … (76 more) |
| ANGLE backend | d3d11 ×131, metal ×8, vulkan ×3 |
| Died at milestone | Stopping ×142 |
| Single-instance lock | not recorded ×112, Acquired ×30 |

- **Cause (normalized):** `exit code 98 after Stopping`
- **Where:** no source location
- **Signature:** `80d5c2cb7a36e62d`

Last error before the death (else the last trace), by number of reports:

- ×80 `Core: The graphics device is lost or the renderer is no longer usable : the engine stops now (exit code <n>).`
- ×17 `WebView: [CEF-ACCEL] Unable to import the accelerated frame for 'View3D' (<n>x<n>px) !`
- ×14 `UIManagerService: Failed to create the startup error overlay web view !`
- ×12 `OverlayManagerService: Failed to process screen 'ApplicationUI' updates!`
- ×5 `UIManagerService: The browser of the web-view 'ViewLib' did not complete its close within <n> ms : left to CEF.`
- ×5 `WebView: [CEF-ACCEL] Unable to import the accelerated frame for 'ViewFile' (<n>x<n>px) !`
- ×2 `VulkanDevice: DEVICE LOST (Queue::present) — GPU diagnostics follow: [checkpoints] last GPU markers reached per queue: - queue <hex> stage=<hex> marker='t`
- ×2 `WebView: [CEF-ACCEL] Unable to create the D3D11.<n> device used to open shared texture handles !`
- ×1 `Core: *** Core level terminated ***`
- ×1 `VulkanDevice: DEVICE LOST (Fence::wait) — GPU diagnostics follow: [device_fault] extension not available on this driver. [checkpoints] last GPU markers re`
- … 3 other(s), 3 report(s)

Traces of the main journal (normalized, latest report; around the Fatal trace when there is one):

```
[PrimaryServices][Success] (vendors/emeraude-engine/src/PrimaryServices.cpp `EmEn::PrimaryServices::Impl::terminate`) NetAPIClientService primary service terminated gracefully! [main]
[PrimaryServices][Success] (vendors/emeraude-engine/src/PrimaryServices.cpp `EmEn::PrimaryServices::Impl::terminate`) SystemInfoService primary service terminated gracefully! [main]
[SettingsService][Success] (vendors/emeraude-engine/src/Settings.cpp `EmEn::Settings::onTerminate`) Settings file saved to "<path>" !
[PrimaryServices][Success] (vendors/emeraude-engine/src/PrimaryServices.cpp `EmEn::PrimaryServices::Impl::terminate`) SettingsService primary service terminated gracefully! [main]
[PrimaryServices][Success] (vendors/emeraude-engine/src/PrimaryServices.cpp `EmEn::PrimaryServices::Impl::terminate`) FileSystemService primary service terminated gracefully! [main]
[PrimaryServices][Success] (vendors/emeraude-engine/src/PrimaryServices.cpp `EmEn::PrimaryServices::Impl::terminate`) UserInfoService primary service terminated gracefully! [main]
[PrimaryServices][Success] (vendors/emeraude-engine/src/PrimaryServices.cpp `EmEn::PrimaryServices::Impl::terminate`) ArgumentsService primary service terminated gracefully! [main]
[Core][Success] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::~Core`) *** Core level terminated ***
```

Archives:

- 142 archive(s), in the downstream application's crash-report mirror.
<!-- crash-reports:end -->

## Triage (2026-10-21)

- **Owner**: the engine.
- **Machines**: ≈9 (reports grouped by CPU + RAM + OS fingerprint on 2026-10-21; several reports per machine
  when every launch fails).
- **Reading**: Exit code 98 = `Core::DeviceLostExitCode`: the GPU device was lost and the engine stopped cleanly (`stopOnDeviceLoss()`). A real incident (driver reset, TDR), reported on purpose.
- **Next step**: Read the `DEVICE LOST` diagnostics (checkpoints) in the journals: one recurring GPU marker = an engine command to fix; scattered = driver / hardware. Linked: `crash-exit-code-98-after-applicationready-39d5f0` (closed 2026-12-19, § Sibling closed below).
- **Plan**: `CrashReport Solucius`, wave W5 — a plan of the downstream application.

## 8.0.3 status (checked 2026-10-21)

**Not addressed.** A device loss is an incident, kept on purpose (exit 98). 8.0.3 changed nothing on its causes.

Checked against the changes between 8.0.2 and 8.0.3 in the four repositories (the application 1.1.1 → 1.1.2, engine 1.0.0 → 1.0.1, its kernel 1.3.1 → 1.3.2, its frontend `47cbe7cd9` → `c3ab7b390`); nothing relevant after 8.0.3. Proof only comes from the 8.0.3 reports (plan § 5).

## Journals read (2026-11-11, 59 of 100: all 12 of 8.0.4 and 47 of 8.0.3, 39 machines)

- Windows 50, macOS 7 (MoltenVK), Linux 2. The first DEVICE LOST dump came from `Fence::wait` 30, `Queue::submit` 15,
  `Fence::getStatus` 5, `Queue::present` 2, `Device::waitIdle` 1.
- **Every checkpoint dump names the SAME GPU marker: `transfer:image-layout-transition`** (37 journals, 22 machines,
  on every queue listed, stages TOP_OF_PIPE / BOTTOM_OF_PIPE only). No other region is ever named. The checkpoints
  extension was enabled in 45 journals (30 machines), `VK_EXT_device_fault` in 40 (26): most machines had the tooling,
  and it always pointed there. `device_fault`: empty 18, unsupported 6, a `WRITE_INVALID` address 5 (2 machines).
- No marker: 5 journals; no diagnostic extension: 11 (all 7 macOS + 4 Windows); no dump at all: 6.
- Around the stop: the overlay's surface updates failing (28: "Unable to update the content of surface", the UI screen
  disabled), staging buffers refused (23), semaphores refused `VK_ERROR_INITIALIZATION_FAILED` (20), device memory
  `OUT_OF_DEVICE_MEMORY` (16), the D3D11 import failing (`importFromWin32Handle`, `VK_ERROR_UNKNOWN`), the grab pass
  failing its own layout transition (3), monitor removals with "Unable to query the primary monitor" (3 + 5 first errors).
- First engine error of the run: fence / submit DEVICE_LOST 27, "no timeline semaphores" on an Intel HD (9 short runs),
  OUT_OF_DEVICE_MEMORY 7, the primary monitor query 5, INVALID_EXTERNAL_HANDLE 2.
- Devices: GTX 1050 Ti ×10, Apple M1 ×7, RTX 5050 Laptop ×4, … ; one machine selected the Dozen (D3D12) translation
  layer (fixed since: translation layers rank last).
- ⚠️ **NOT a lead (corrected 2026-11-12)**: the engine sets only THREE GPU checkpoints — `AS-build:begin`,
  `AS-build:end` (`AccelerationStructureBuilder.cpp`) and `transfer:image-layout-transition`
  (`TransferManager::transitionImageLayout()`). An application without ray tracing can reach only the last one, so
  "always the same marker" says nothing about where the device was lost; stage `0x2000` (BOTTOM_OF_PIPE) even says
  that transition had COMPLETED. The loss happens in work that carries no marker: the frame, the overlay
  composition, the accelerated copies of imported D3D11 frames.
- **2026-11-12 (engine, owner decision)**: checkpoints on that work — the frame's main command buffer (begin, scene,
  post-process, composite, overlay, end), the sky, shadow maps and render-to-textures, the overlay accelerated
  uploads / imported-frame copies, every transfer (`docs/subsystems/vulkan/02-vulkan-specific-rules.md` § GPU
  device-lost diagnostics). NVIDIA only.

## Sibling closed (2026-12-19): exit 98 after `ApplicationReady`

`crash-exit-code-98-after-applicationready-39d5f0` (1 report, 1 machine, 8.0.2) was closed on 2026-12-19 on the
owner's word: too rare for its own item; the crash-report tool flags a new report of it as a regression. Its journal
(read 2026-11-11): Windows 11, AMD RX 7700 XT (2.0.416); two overlay transition buffers committed, then `Queue::submit`
DEVICE_LOST right after `ApplicationReady`, `device_fault` "Device lost detected" without an address, no checkpoints on
that driver, the accelerated-copy submit of an overlay surface failing, the stop (98). The last error before the
death: a failed accelerated-frame import for the splash. No marker: same family as this item.

## What remains

- Read the markers of the first release that ships the checkpoints (NVIDIA machines: most of these reports); the region
  between the last marker reached and the next one holds the fault.
- Then find the defect, reproduce it, fix it where it lives.

## References

- The downstream application's crash-report documentation — what an archive holds, the flight recorder milestones.
- The downstream application's crash-report tool documentation — how this item was produced, how the cause is chosen.
