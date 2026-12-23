---
id: crash-shader-manager-segfault-at-termination-ad2cd8
title: "ShaderManager segfault during the renderer termination"
status: open
priority: high
scope: src/Saphir/ShaderManager.cpp
opened: 2026-12-23
tags: [crash, crash-report-auto]
---

# ShaderManager segfault during the renderer termination

> Dropped by the downstream application's crash-report tool: a cause seen in its production crash reports.
> The block between the `crash-reports` markers is rewritten at every run of that tool (found by its signature line,
> names of the application redacted); write outside it. Deleting the item closes the cause: a new report of it from a
> newer version is then flagged as a regression.

## Why

<!-- crash-reports:begin -->
| | |
|---|---|
| Machines | 1 — per version: 8.0.5 ×1 |
| Reports | 1 (first 2026-12-05, last 2026-12-05) |
| Versions | 8.0.5 ×1 |
| Platforms | linux ×1 |
| OS | Nobara Linux 44 ×1 |
| GPU (selected) | AMD Radeon RX 7900 XTX (RADV NAVI31) (driver 26.2.6) ×1 |
| ANGLE backend | vulkan ×1 |
| Died at milestone | Stopping ×1 |
| Single-instance lock | Acquired ×1 |

- **Cause (normalized):** `SIGSEGV / SEGV_MAPERR in the browser process: EmEn::Saphir::ShaderManager::onTerminate < EmEn::Graphics::Renderer::onTerminate < EmEn::Core::terminate (found by stack scanning)`
- **Where:** `src/Saphir/ShaderManager.cpp:341` — `EmEn::Saphir::ShaderManager::onTerminate` (frames found by stack scanning)
- **Signature:** `ad2cd8d875915d74`

Last error before the death (else the last trace), by number of reports:

- ×1 `browser process, frames found by stack scanning, then the run died at Stopping`

Traces of the main journal (normalized, latest report; around the Fatal trace when there is one):

```
[RendererService][Success] (vendors/emeraude-engine/src/Graphics/Renderer.cpp `EmEn::Graphics::Renderer::savePipelineCache`) Pipeline cache saved (<n> bytes).
[RendererService][Success] (vendors/emeraude-engine/src/Graphics/Renderer.cpp `EmEn::Graphics::Renderer::onTerminate`) PostProcessorService sub-service terminated gracefully!
[RendererService][Success] (vendors/emeraude-engine/src/Graphics/Renderer.cpp `EmEn::Graphics::Renderer::onTerminate`) TextureCacheService sub-service terminated gracefully!
[RendererService][Success] (vendors/emeraude-engine/src/Graphics/Renderer.cpp `EmEn::Graphics::Renderer::onTerminate`) TextureCompressorService sub-service terminated gracefully!
[RendererService][Success] (vendors/emeraude-engine/src/Graphics/Renderer.cpp `EmEn::Graphics::Renderer::onTerminate`) VertexBufferFormatManagerService sub-service terminated gracefully!
[RendererService][Success] (vendors/emeraude-engine/src/Graphics/Renderer.cpp `EmEn::Graphics::Renderer::onTerminate`) SharedUBOManagerService sub-service terminated gracefully!
[RendererService][Success] (vendors/emeraude-engine/src/Graphics/Renderer.cpp `EmEn::Graphics::Renderer::onTerminate`) LayoutManagerService sub-service terminated gracefully!
[RendererService][Success] (vendors/emeraude-engine/src/Graphics/Renderer.cpp `EmEn::Graphics::Renderer::onTerminate`) VulkanTransferManagerService sub-service terminated gracefully!
```

Native stacks of the latest report (minidumps, crashing thread; `?` = guessed by stack scanning):

```
SIGSEGV / SEGV_MAPERR in the browser process
 0   libstdc++.so.6 + 0x00000000000dde43
 1 ? libEmeraude.so.1!glslang::TSymbolTableLevel::~TSymbolTableLevel()
 2 ? libEmeraude.so.1!ShFinalize
 3 ? libEmeraude.so.1!EmEn::Saphir::ShaderManager::onTerminate() [src/Saphir/ShaderManager.cpp:341]
 4 ? libEmeraude.so.1!EmEn::Graphics::Renderer::onTerminate() [src/Graphics/Renderer.cpp:1166]
 5 ? libEmeraude.so.1!EmEn::Core::terminate() [src/Core.cpp:2219]
 6 ? libEmeraude.so.1!EmEn::Core::run() [src/Core.cpp:853]
 7 ? <a frame of the downstream application>
 8 ? libc.so.6 + 0x0000000000003680
 9 ? libc.so.6 + 0x0000000000003797
10 ? <a frame of the downstream application>
11 ? <a frame of the downstream application>
```

Archives:

- 1 archive(s), in the downstream application's crash-report mirror.
<!-- crash-reports:end -->

## Triage (2026-12-23)

One machine, Linux. Frames found by stack scanning. Not diagnosed.

## References

- The downstream application's crash-report documentation — what an archive holds, how the cause is chosen.
