---
id: 2026-12-15-rtx-3500-ada-own-fences-validation
title: Consolidation lot B3 (one-shot submissions wait for their own fence) validated on Windows
date: 2026-12-15
kind: validation
machines:
  - hardware: "Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2), MSVC 19.44.35230 (/W4 /WX, RTTI off by default)"
    driver: "NVIDIA 32.0.15.9658"
build: Release
heads:
  projet-alpha: main@2ca52523
  emeraude-engine: develop@be63da61
  emeraude-base: develop@e2597dc
idle: true
supersedes: []
tags: [vulkan, device-lock, fence, rushmaker, self-test, peers, windows]
---

# Consolidation lot B3 (one-shot submissions wait for their own fence) validated on Windows

## Goal

Lot B3 (vulkan doc 27) moved `VideoFrameConverter`, `VideoEncoderH265`, `IBLBaker`, `XRayAnalyzer`, `OceanWaves` and
`SkyAtmosphere::bake()` from `Queue::waitIdle()` to a fence of their own, and replaced two header includes by forward
declarations. Does it build under MSVC, do the GPU self-tests of those classes still match their references, and does a
hardware-encoded recording run clean under the validation layer?

## Setup

- Detached worktrees at the heads above, incremental build from `a01c4b9f` (252 TUs per configuration), Release and
  Debug in parallel at `-j 14` each, the machine otherwise idle.
- Every launch: window-less, `--disable-settings-autosave`, a scratch journal, ports 7780 / 17779,
  `--set-vk-layers=VK_LAYER_KHRONOS_validation`, `VK_LOADER_DEBUG=layer`, sound to the OpenAL wave writer.
- Self-tests: `sky-lab`, then 20 s after the load, one at a time, `Core.RendererService.testVideoFrameConverter()`,
  `testOceanWaves()`, `testVideoEncoderH265()`, then `Core.shutdown()`.
- Recording: `doom-loader` (a WAD in a scratch location) on a settings copy with `Core/RushMaker/EnableAudio` and
  `EnableVoiceOver` false (the owner's settings file unchanged, by sha256); `Core.toggleRecording()` 15 s after the load,
  stopped 21 s later, shutdown 15 s after that. A functional check under validation, not a timing measurement.

## Results

Builds:

| Configuration | Result |
|---|---|
| Release | `[255/255] Linking CXX executable Release\projet-alpha.exe`, EXIT 0, 0 error, 0 warning, 0 C4661 |
| Debug | `[255/255] Linking CXX executable Debug\projet-alpha.exe`, EXIT 0, 0 error, 0 warning, 0 C4661 |

Device and layer (both runs):
- `Graphics capable physical device selected: NVIDIA RTX 3500 Ada Generation Laptop GPU (Performance mode)`
- `Insert instance layer "VK_LAYER_KHRONOS_validation" (…\Release\vulkan\explicit_layer.d\VkLayer_khronos_validation.dll)`

`sky-lab` (loaded in 4.3 s):
- `Sky atmosphere 'SkyLabEarth': transmittance (256×64) and multiple scattering (32²) baked in RGBA32F; ground radius 6360 km, top 6460 km.`
- `testVideoFrameConverter()`: `GPU BGRA->I420 conversion matches the CPU reference byte-for-byte (1280x720, BT.709 integer path).`
- `testOceanWaves()`: `GPU ocean waves match the CPU reference: Dx err 0.000977326 / peak 1.97281; h err 0.000976879 / peak 1.98871; Dz err 0.000488583 / peak 0.840054; …`
- `testVideoEncoderH265()`: `90 frames hardware-encoded (2553708 bytes, 90 IDR) -> <captures>\hw-encode-test.h265`
- 0 VUID, 0 Fatal; one `[Error]`: `[AudioExternalInputService] There is no audio input device on the system!` (the wave
  writer mode, expected). Shutdown agreed, exit 0.

`doom-loader` recording (loaded in 3.1 s):
- `Video recording configured : 30 FPS (studio CFR), Preset: Medium, Encoder: hardware H.265`
- `Recording started : 1280x720 @ 30 FPS [Hardware H.265 / Medium] -> <captures>\<seconds>.h265`
- `Hardware encoding session finalized: 631 frames written to <captures>\<seconds>.h265 (0 CFR filler frames, 0 captures skipped).`
  (about 21 s at 30 fps)
- 0 VUID, 0 Fatal, the same single audio `[Error]`. Shutdown agreed, exit 0.

Captures: the three files the runs created (the self-test stream, the recording, its assemble script) were deleted,
each proven by sha256; the folder matched its listing from before the series.

## Observations

- The forward declarations that replaced `Vulkan/Buffer.hpp` / `Vulkan/Image.hpp` in `VideoEncoderH265.hpp` and
  `Vulkan/Image.hpp` in `VideoFrameConverter.hpp` hold under MSVC.
- On Windows the RushMaker assemble script is `<seconds>_assemble.ps1`, not `_assemble.sh`.
- The recording ran WITH the validation layer here (the Linux A/B of the lot ran without it): the fence path of
  `VideoFrameConverter` and `VideoEncoderH265` produces no VUID over 631 frames.
- Not covered: macOS, AMD, a windowed (present) run, a timing measurement on this machine.

## References

- vulkan doc 27 (`docs/subsystems/vulkan/27-one-shot-submissions-wait-for-their-own-fence.md`).
- The Linux A/B: `2026-12-15-rtx-3070-ti-device-lock-wait-rushmaker`, `2026-12-15-rtx-3070-ti-device-lock-wait-own-fences`.
- Engine commit `be63da61` (develop); `docs/static-analysis-ledger.md`, the lot B3 row.
