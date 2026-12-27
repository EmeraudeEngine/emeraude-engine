---
id: crash-swap-chain-cannot-be-created-again-d481af
title: "Crash reports: the swap-chain cannot be created or recreated during use (seven signatures)"
status: open
priority: high
scope: src/Vulkan/SwapChain.cpp, src/Graphics/Renderer.cpp
opened: 2026-10-21
tags: [crash, crash-report-auto, crash-swap-chain]
needs: [crash-reports]
---

# Crash reports: the swap-chain cannot be created or recreated during use (seven signatures)

> Seven items merged on 2026-12-27 (owner): one family, one answer of the driver per signature. The block between the `crash-reports`
> markers is rewritten by the downstream application's crash-report tool and counts the FIRST signature only; the tool attaches the
> later reports of the others here through the "Same cause" lines, which must stay as they are written.

- **Same cause:** `b57f2b5123b7c98d` — the depth buffer cannot be created
- **Same cause:** `094481c5fcd9065f` — the creation answers `VK_ERROR_DEVICE_LOST`
- **Same cause:** `9703d338859b9c76` — the creation answers `VK_ERROR_OUT_OF_DEVICE_MEMORY`
- **Same cause:** `fa4b3be05a76caed` — the creation answers `VK_ERROR_OUT_OF_HOST_MEMORY`
- **Same cause:** `dab29460cd772348` — the creation answers `VK_ERROR_UNKNOWN`
- **Same cause:** `c02de321f3e2fc4c` — "Unable to refresh the swap-chain!"

## Why

Counts on 2026-12-27:

| Signature | What fails | Machines | Reports | Versions | Systems |
|---|---|---|---|---|---|
| `d481af` (this item) | the creation answers `VK_ERROR_INITIALIZATION_FAILED` | 17 | 21 (first 2026-10-21, last 2026-12-21) | 8.0.2 ×12, 8.0.3 ×9 | windows ×15, linux ×6 |
| `b57f2b` | the depth buffer cannot be created | 19 | 20 (first 2026-10-18, last 2026-12-08) | 8.0.3 ×11, 8.0.2 ×9 | windows ×20 |
| `094481` | the creation answers `VK_ERROR_DEVICE_LOST` | 4 | 4 (first 2026-10-17, last 2026-11-20) | 8.0.2 ×2, 8.0.3 ×2 | windows ×4 |
| `9703d3` | the creation answers `VK_ERROR_OUT_OF_DEVICE_MEMORY` | 11 | 11 (first 2026-10-20, last 2026-11-30) | 8.0.2 ×6, 8.0.3 ×5 | windows ×11 |
| `fa4b3b` | the creation answers `VK_ERROR_OUT_OF_HOST_MEMORY` | 14 | 26 (first 2026-10-17, last 2026-11-28) | 8.0.2 ×23, 8.0.3 ×3 | windows ×26 |
| `dab294` | the creation answers `VK_ERROR_UNKNOWN` | 2 | 3 (first 2026-10-29, last 2026-11-15) | 8.0.3 ×3 | windows ×3 |
| `c02de3` | "Unable to refresh the swap-chain!" | 3 | 3 (first 2026-10-15, last 2026-10-21) | 8.0.2 ×3 | linux ×3 |

**None of the seven is reported by 8.0.4 or later.** ⚠️ This does not prove a fix: since engine 1.1.0 a failed recreation is an Error,
retried 30 times (`8a5bfd58`), and the run then ends on another signature: exit 98 (`crash-exit-code-98-after-stopping-80d5c2`), or
exit 95 for the video memory (vulkan doc 24). The failures may live on there.

<!-- crash-reports:begin -->
| | |
|---|---|
| Machines | 17 — per version: 8.0.2 ×10, 8.0.3 ×8 |
| Reports | 21 (first 2026-10-21, last 2026-12-21) |
| Versions | 8.0.2 ×12, 8.0.3 ×9 |
| Platforms | windows ×15, linux ×6 |
| OS | Ubuntu 24.04.5 LTS ×6, Windows 11 Home ×5, Windows 11 Pro ×4, Windows 10 Pro ×3, Windows 10 Home ×2, Windows 10 Home Single Language ×1 |
| GPU (selected) | unknown ×6, Microsoft Direct3D12 (NVIDIA GeForce RTX 3070 Ti Laptop GPU) (driver 26.0.129.35) ×1, NVIDIA GeForce GTX 1050 Ti (driver 581.80) ×1, NVIDIA GeForce GTX 1050 Ti (driver 582.66) ×1, NVIDIA GeForce RTX 2070 (driver 617.42) ×1, NVIDIA GeForce RTX 2070 SUPER (driver 621.40) ×1, … (10 more) |
| ANGLE backend | d3d11 ×15, vulkan ×6 |
| Died at milestone | Stopping ×13, SessionOpened ×6, ApplicationStarted ×2 |
| Single-instance lock | not recorded ×21 |

- **Cause (normalized):** `VulkanSwapChain: Unable to create the swap-chain : VK_ERROR_INITIALIZATION_FAILED !`
- **Where:** `vendors/emeraude-engine/src/Vulkan/SwapChain.cpp` — `EmEn::Vulkan::SwapChain::createBaseSwapChain`
- **Signature:** `d481aff0b2611d4e`

Last error before the death (else the last trace), by number of reports:

- ×13 `died at Stopping`
- ×6 `died at SessionOpened`
- ×2 `died at ApplicationStarted`

Traces of the main journal (normalized, latest report; around the Fatal trace when there is one):

```
[a line of the downstream application, redacted] (×4)
[VulkanDevice][Error] (vendors/emeraude-engine/src/Vulkan/Device.cpp `EmEn::Vulkan::Device::dumpDeviceLostDiagnostics`) DEVICE LOST (Device::waitIdle) — GPU diagnostics follow: [device_fault] [checkpoints] last GPU markers reached per queue: - queue <hex> stage=<hex> marker='transfer:image-layout-transition' - queue <h
[VulkanDevice][Error] (vendors/emeraude-engine/src/Vulkan/Device.cpp `EmEn::Vulkan::Device::waitIdle`) Unable to wait the device 000001CE526AB9B0 : VK_ERROR_DEVICE_LOST ! Call location: Renderer::recreateSystem()
[VulkanSwapChain][Fatal] (vendors/emeraude-engine/src/Vulkan/SwapChain.cpp `EmEn::Vulkan::SwapChain::createBaseSwapChain`) Unable to create the swap-chain : VK_ERROR_INITIALIZATION_FAILED !
[VulkanSwapChain][Error] (vendors/emeraude-engine/src/Vulkan/SwapChain.cpp `EmEn::Vulkan::SwapChain::recreate`) Unable to recreate the base of the swap-chain !
```

Archives:

- 21 archive(s), in the downstream application's crash-report mirror.
<!-- crash-reports:end -->

## What the journals say (20 read on 2026-11-11, 6 on 2026-10-22)

The answer of the driver is a symptom; the causes behind it are few:

- **The video memory is exhausted**: every journal read of `b57f2b` (5) and `dab294` (2), two of three of `9703d3`, one of `fa4b3b`, one of
  `d481af`. Failed D3D11 imports, allocations of about 32 MB refused (a 3840x2054 frame each), then the swap-chain. `VK_ERROR_UNKNOWN` on
  the RX 580 is this too.
- **The device is already lost** (three of six of `d481af`): lost at `Device::waitIdle()`, then the recreation fails.
- **A resize storm on a tiny window** at the start: 15 to 19 "resized during the swap-chain (re)creation" lines, the surface at 1x1, 2x1 or
  4x3 px (two of `fa4b3b`, one of `9703d3`).
- **A monitor change** (`094481`, RX 6700 XT): two monitors removed, the primary one not found, then `VK_ERROR_DEVICE_LOST`.
- **Old Intel UHD drivers** (`fa4b3b`, 100.9805 and 101.21xx, six journals): a RECREATION long after the start. Engine `39236d0b` skips the
  recreation when a minimise reports a 0x0 extent and no longer destroys the old swap-chain twice: likely the fix, never proven.
- **The surface is lost on Linux** (`c02de3`, Intel iGPU, Mesa 25 and 26): `VK_ERROR_SURFACE_LOST_KHR` while the formats are read.
- The very first creation, once (`d481af`, Ubuntu 24.04, Intel ARL, Mesa 25.2.8, llvmpipe presenting too).
- One machine had the Dozen translation layer selected over its native NVIDIA device: fixed since (translation layers rank last).

## What remains

- **Log a creation**: neither the extent, the image count, the format, the present mode nor the presenting device and queue family is traced,
  so no journal can give them. Once per creation, or on a failure.
- The presentation across two GPUs (hybrid laptop: the window on the iGPU, the device on the other) is not addressed.
- Read the exit 98 and 95 reports of 8.0.4 and later for these causes. None left: delete this item.

## References

- The downstream application's crash-report documentation and its tool's documentation.
- Not merged, another cause: `crash-renderer-unable-to-create-the-swap-chain-69acc5` (at the startup, still reported by 8.0.7).
