---
id: 2026-12-03-multi-release-1-4-1-validation
title: Release candidate engine 1.4.1 / base 1.6.4 — the gate and the three OS
date: 2026-12-03
kind: validation
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (GA102)"
    os: "Debian 13, Linux 7.2.9"
    driver: "NVIDIA 620.70.10"
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core"
    os: "macOS 27.2.1"
    driver: "AGXG18G 362.5.1, MoltenVK 1.4.2 (Vulkan 1.4.357)"
  - hardware: "Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11"
    driver: "NVIDIA 596.58 (Vulkan 1.4.329)"
build: Release
heads:
  emeraude-engine: develop@53ee6352
  emeraude-base: develop@1ed385f
idle: true
supersedes: []
tags: [release, peers, validation-layer, overflow-census, fastgltf]
---

# Release candidate engine 1.4.1 / base 1.6.4 — the gate and the three OS

## Goal

Can `main` move to `develop`? The range since 1.4.0 (`32346404`) / 1.6.3 (`1744c9b`):
- `CommandBuffer::pushConstants` (new);
- `EMEN_LEAN_API` on 16 `src/Vulkan` classes and in `Saphir/ShaderManager.hpp`;
- `Sync::MemoryBarrier` renamed `Sync::GlobalMemoryBarrier` (users: `IrradianceProbeVolume.cpp`, `OverflowCensus.cpp`,
  `CommandBuffer`);
- the base gives the fastgltf define `FASTGLTF_DISABLE_CUSTOM_MEMORY_POOL` to a consumer on Apple;
- documentation.

## Setup

- **Linux**: `GATE_SINCE=origin/main python3 tools/gate/gate.py feature` (GCC 14.2.0 and clang). The runtime check
  uses the Release tree: `ninja: no work to do` at the heads. Each demo runs once, one instance at a time, with
  `--window-less --disable-settings-autosave --enable-log=<scratch> --enable-remote-console=7780 --enable-mcp=17779
  --set-vk-layers=VK_LAYER_KHRONOS_validation`. The validation layer is proven loaded (`VK_LOADER_DEBUG=layer`), and
  the sound goes to a wave file (`ALSOFT_DRIVERS=wave`). Each run reads `PostProcess.getStatus()` 8 s after
  "successfully loaded". On `global-illumination` it first runs `Core.RendererService.setOverflowCensus(1)` and waits
  3 s.
- **macOS and Windows**: the peers, on the same heads, reconfigured. Both used the same runtime protocol. On top of it:
  - **macOS** checked the rebuilt fastgltf archives and ran `-Wdocumentation -Werror`;
  - **Windows** used `/W4 /WX` in Release and Debug, and ran `testOverflowCensus()` first.

## Results

### Gate `feature` (Linux)

| Step | Result |
|---|---|
| Builds GCC Release, clang, GCC Debug | 0 error, 0 warning |
| Template guard, direct-io | OK |
| clang-tidy 21.1.6, changed lines (23 TUs) | 1: bugprone-easily-swappable-parameters on `GlobalMemoryBarrier(VkAccessFlags, VkAccessFlags)`, kept on purpose (owner, 2026-12-03; engine ledger) |
| cppcheck (23 TUs) | 0 |
| include-what-you-use | clean |
| Base suite, Release | `2918 passed, 0 failed, 4 skipped … 2922/2922 tests ran` |
| Base suite, ASan + UBSan | `2918 passed, 0 failed, 4 skipped, 0 sanitizer report(s) … 2922/2922 tests ran` |
| Base suite, TSan | `2918 passed, 0 failed, 1 skipped, 0 sanitizer report(s) … 2919/2919 tests ran` |

### Builds and base suite on the peers

| OS | Toolchain | Release | Debug | Base suite (Release) |
|---|---|---|---|---|
| macOS | Apple clang 21.0.0 (clang-2100.4.1.1), arm64 | 673/673, 0 error, 0 warning | 673/673, 0 error, 0 warning | `2914 passed, 0 failed, 7 skipped; 2921/2921 tests ran` |
| Windows | MSVC 19.44.35230 (toolset 14.44.35207), `/W4 /WX`, full exports | 0 error, 0 warning | 0 error, 0 warning | 2914 passed, 0 failed, 4 skipped, 6 disabled (2924 listed) |

- **macOS, fastgltf**: the fastgltf archives (Release and Debug) were rebuilt on 2026-12-02.
  - Their `fastgltfConfig.cmake` exports `FASTGLTF_DISABLE_CUSTOM_MEMORY_POOL=$<BOOL:On>`.
  - `nm` finds 0 `pmr` symbol in the archives.
  - `nm -u` on the engine library finds 0 `pmr` import, in Release and in Debug.
- **macOS**, `clang -fsyntax-only -Wdocumentation -Werror` gives 0 diagnostic on:
  - `CommandBuffer.cpp`, `Image.cpp`, `IrradianceProbeVolume.cpp` and `OverflowCensus.cpp`;
  - the template guard, which on Apple is compiled through `TemplateInstantiation.mac.mm`.
- **Windows**: no macro clash on the renamed barrier (no C4005) in its four users.

### Runtime (Release, validation layer loaded on every run)

| OS | Demo | Loaded after | Lane | `VUID-` | `[Error]` | Exit |
|---|---|---|---|---|---|---|
| Linux | sponza | 12 s | — | 0 | 1 (see below) | 0 |
| Linux | global-illumination | 3 s | RayTracing: RTGI, RTR, RTAO effective | 0 | 1 | 0 |
| macOS | sponza | 5.1 s | — | 0 | 0 | 0 |
| macOS | global-illumination | 1.0 s | ScreenSpace only (no traced lane) | 0 | 0 | 0 |
| Windows | sponza | 6.9 s | — | 0 | 1 | 0 |
| Windows | global-illumination | 3.2 s | RayTracing: RTGI, RTR, RTAO effective | 0 | 1 | 0 |

- The single `[Error]` comes from the wave-writer sound mode: `[Error][AudioExternalInputService] There is no audio
  input device on the system!`. macOS ran without that mode.
- On `global-illumination`, ContactShadows falls back in the traced lane. That is expected: the scene's only light is
  a point light, and there is no main directional light.

### The overflow census on `global-illumination` (renamed barrier)

The census was armed by `setOverflowCensus(1)`; these lines are from `getStatus()` 3 s later.

**Linux**

```
Overflow census: ARMED — last counted frame 2138 (rendered 2141); window from frame 1543: 596 frames counted, 0 with an overflow, 0 stale
  SceneColour      921600/921600 texels  NaN 0  Inf 0  ceiling 0  peak 0.2  | window max 0 over 596 frames, peak 0.2
  ToneMapInput     921600/921600 texels  NaN 0  Inf 0  ceiling 0  peak 0.4  | window max 0 over 596 frames, peak 0.4
  RTGI_Trace       230400/230400 texels  NaN 0  Inf 0  ceiling 0  peak 0.3  | window max 0 over 596 frames, peak 0.3
  RTR_Trace        230400/230400 texels  NaN 0  Inf 0  ceiling 0  peak 0.0  | window max 0 over 596 frames, peak 0.0
```

**macOS**

```
Overflow census: ARMED — last counted frame 461 (rendered 464); window from frame 223: 239 frames counted, 0 with an overflow, 0 stale
  SceneColour      921600/921600 texels  NaN 0  Inf 0  ceiling 0  peak 0.7  | window max 0 over 239 frames, peak 0.7
  ToneMapInput     921600/921600 texels  NaN 0  Inf 0  ceiling 0  peak 0.7  | window max 0 over 239 frames, peak 0.7
```

**Windows**

Before arming it, `testOverflowCensus()` answered:

```
PASS (frame 1909): tested 256, NaN 21, Inf 12, ceiling 8, peak 65472. The census sees every class on this machine.
```

After arming it:

```
Overflow census: ARMED — last counted frame 2376 (rendered 2379); window from frame 1914: 463 frames counted, 0 with an overflow, 0 stale
  SceneColour      921600/921600 texels  NaN 0  Inf 0  ceiling 0  peak 0.3  | window max 0 over 463 frames, peak 0.3
  ToneMapInput     921600/921600 texels  NaN 0  Inf 0  ceiling 0  peak 0.7  | window max 0 over 463 frames, peak 0.7
  RTGI_Trace       230400/230400 texels  NaN 0  Inf 0  ceiling 0  peak 0.7  | window max 0 over 463 frames, peak 0.7
  RTR_Trace        230400/230400 texels  NaN 0  Inf 0  ceiling 0  peak 0.0  | window max 0 over 463 frames, peak 0.0
  ProbeIrradiance  131072/131072 texels  NaN 0  Inf 0  ceiling 0  peak 23.0  | window max 0 over 463 frames, peak 23.5
```

## Observations

- The range is green on the three OS. The only finding is the tidy one, kept on purpose.
- The gate on the range found the template guard broken by the rename (`c05c8b7d` fixed it). The `commit` gate had
  not been run on the rename commit itself.
- `testOverflowCensus()` was run on Windows only. On Linux and macOS a clean count is the census's own counts: their
  self-test was not repeated in this run.
- The engine's `## Unreleased` changelog section was still empty at these heads: the release commit must write it.

## References

- Engine `docs/static-analysis-ledger.md` and base `docs/static-analysis-ledger.md`, rows "Release candidate".
- Earlier release: 1.4.0 (`32346404`), whose verdicts are in the same ledgers. No run file exists for it, because the
  rundb was created after it.
- `docs/caution-points.md` § *a public name must not be a Windows macro*. Base `docs/caution-points.md` on fastgltf
  without std::pmr.
