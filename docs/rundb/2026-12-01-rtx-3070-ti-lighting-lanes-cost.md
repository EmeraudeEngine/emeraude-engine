---
id: 2026-12-01-rtx-3070-ti-lighting-lanes-cost
title: What each lighting lane costs, scene by scene — GPU time per zone and memory per occupant
date: 2026-12-01
kind: ab
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (GA102)"
    os: "Debian 13, Linux 7.2.9"
    driver: "NVIDIA 620.70.10"
build: Release
heads:
  emeraude-engine: develop@f3377554
  emeraude-base: develop@4ef436d
idle: true
supersedes: []
tags: [lighting-lanes, ray-tracing, screen-space, gpu-profiler, gpu-memory]
---

# What each lighting lane costs, scene by scene — GPU time per zone and memory per occupant

## Goal

The figures of the plan `docs/schemas/lighting-lanes.html`: what the screen-space and the ray-traced lane of the four
lighting concepts cost per frame, what each occupant holds in memory, and what the traced lane's infrastructure (TLAS
build, probe refresh, structures) costs while the screen-space lane is selected.

## Setup

- The Release build of the testbed on the engine and base heads above (the engine binary was built from the tree that
  became `f3377554`: that commit changed comments only in code). Window-less, so the headless swap-chain: 1280 × 720.
  OpenAL on its wave-file driver (no sound on the speakers); a 24 GB memory cap on the process.
- Two settings files, copies of one development file (NOT the engine's defaults: every effect's own parameters as that
  file holds them), with `Core/Graphics/GPUProfiler/Enabled = true` and the four concept gates
  (`Core/Graphics/PostProcessing/<Concept>/Enabled`) `false`; one with `LightingLane = "Auto"`, one with
  `"ScreenSpace"`.
- One process per (scene, settings file), launched with `--load-demo <scene> --window-less --settings-filepath=<copy>
  --disable-settings-autosave --enable-log=<scratch> --enable-remote-console=<port>`, no validation layer during the
  timings (`--set-vk-layers=`; 0 `VUID-` in every run; a separate sponza run with the layer loaded gave 0 VUID).
- Driven through the remote console, 10 s after `The scene '<scene>' successfully loaded`:
  1. `Core.RendererService.getGPUMemory(3)` (step `base`), `getGPUTimings(reset)`, 6 s, `getGPUTimings()`;
  2. `Core.SceneManagerService.PostProcess.select(ContactShadows, SSContactShadowsEffect)`, then the same for
     `IndirectDiffuse SSGIEffect`, `Reflections SSREffect`, `AmbientOcclusion SSAOEffect`, the memory read 3 s after each
     (steps `ss1` to `ss4`); 2 s; timings over 6 s (step `ss`); `getStatus()`;
  3. under `Auto` only: the same with `RTContactShadowsEffect`, `RTGIEffect`, `RTREffect`, `RTAOEffect` (steps `rt1` to
     `rt4`, timings `rt`);
  4. `Core.shutdown()`.
- A zone's cost per frame = its average × its samples ÷ the samples of `Frame` (a zone recorded three times per frame
  counts three times). An occupant's cost = the sum of its zones directly under `PostFXChain` (`<Label>/trace`,
  `/internal`, `/temporal`; the GI denoiser's zones are nested inside `/internal`). An occupant's memory = the change of
  the ledger's live total at its creation (its targets are tagged `EffectTarget`, not by owner).
- Scenes: `sponza`, `global-illumination`, `reflexion-debug`, `forest`, `city`, `light-and-shadow-debug`,
  `water-world` (the testbed's demos, default options). The machine ran nothing else.

## Results

### Frame GPU time (ms per frame, the `Frame` zone)

| Scene | Auto, no effect | Auto, SS lane | Auto, RT lane | ScreenSpace launch, no effect | ScreenSpace launch, SS lane |
|---|---|---|---|---|---|
| sponza | 6.13 | 9.07 | 17.59 | 5.51 | 8.41 |
| global-illumination | 2.27 | 3.93 | 4.15 | 2.08 | 3.72 |
| reflexion-debug | 1.47 | 3.48 | 3.20 | 0.99 | 2.92 |
| forest | 16.44 | 18.37 | 19.79 | 16.33 | 18.23 |
| city | 5.20 | 7.00 | 8.80 | 2.93 | 5.12 |
| light-and-shadow-debug | 4.54 | 5.99 | 9.76 | 3.91 | 5.45 |
| water-world | 3.10 | 4.49 | 4.11 | 2.73 | 4.12 |

### The traced lane's infrastructure while the screen-space lane is selected (launched `Auto`)

| Scene | `IrradianceProbes` (ms) | `TLASBuild` (ms) | RayTracing + Probe live MiB, Auto / ScreenSpace launch | All live MiB, Auto / ScreenSpace launch (no effect) |
|---|---|---|---|---|
| sponza | 0.619 | 0.100 | 863.5 / 1.2 | 3656.9 / 2789.3 |
| global-illumination | 0.270 | 0.219 | 11.3 / 0.1 | 300.5 / 284.0 |
| reflexion-debug | 0.319 | 0.173 | 17.9 / 1.2 | 338.1 / 315.2 |
| forest | 0.558 | 0.076 | 225.0 / 1.2 | 1261.1 / 1031.6 |
| city | 0.607 | 1.340 | 292.4 / 8.1 | 1368.5 / 1078.9 |
| light-and-shadow-debug | 0.771 | 0.038 | 141.3 / 1.2 | 701.2 / 532.9 |
| water-world | 0.297 | 0.081 | 52.2 / 1.2 | 649.1 / 592.9 |

### The screen-space lane's zones (ms per frame, launched `Auto`)

| Scene | `SSContactShadowsEffect` | `SSGIEffect` | `SSREffect` | `SSAOEffect` | `SharedDenoise` | `Combine` (count) | `GIDenoiser/*` inside | `PostFXChain` |
|---|---|---|---|---|---|---|---|---|
| sponza | 0.094 | 1.73 | 0.701 | 0.132 | 0.159 | 0.111 (3) | 0.727 | 3.36 |
| global-illumination | fell back | 1.27 | 0.112 | 0.133 | 0.084 | 0.050 (2) | 0.721 | 1.85 |
| reflexion-debug | 0.087 | 1.00 | 0.580 | 0.096 | 0.141 | 0.093 (3) | 0.471 | 2.21 |
| forest | 0.085 | 1.02 | 0.499 | 0.064 | 0.130 | 0.130 (5) | 0.443 | 2.12 |
| city | 0.063 | 1.30 | 0.439 | 0.087 | 0.140 | 0.116 (4) | 0.699 | 1.20 |
| light-and-shadow-debug | 0.075 | 0.852 | 0.350 | 0.082 | 0.132 | 0.104 (4) | 0.421 | 2.44 |
| water-world | 0.076 | 0.713 | 0.226 | 0.041 | 0.132 | 0.108 (4) | 0.369 | 0.954 |

### The ray-traced lane's zones (ms per frame, launched `Auto`)

| Scene | `RTContactShadowsEffect` | `RTGIEffect` | `RTREffect` | `RTAOEffect` | `SharedDenoise` | `Combine` (count) | `GIDenoiser/*` inside | `PostFXChain` | `RTGIEffect/trace` |
|---|---|---|---|---|---|---|---|---|---|
| sponza | 0.396 | 9.38 | 1.13 | 0.019 | 0.311 | 0.241 (1) | 0.843 | 11.90 | 8.64 |
| global-illumination | fell back | 1.40 | 0.129 | 0.018 | 0.309 | 0.046 (1) | 0.817 | 2.08 | 0.670 |
| reflexion-debug | 0.038 | 1.08 | 0.282 | 0.017 | 0.152 | 0.144 (1) | 0.571 | 1.93 | 0.591 |
| forest | 0.105 | 2.44 | 0.550 | 0.017 | 0.160 | 0.196 (4) | 0.531 | 2.25 | 1.98 |
| city | 0.101 | 2.77 | 0.671 | 0.017 | 0.228 | 0.243 (3) | 0.792 | 1.60 | 2.08 |
| light-and-shadow-debug | 0.252 | 3.67 | 0.971 | 0.017 | 0.128 | 0.096 (2) | 0.508 | 6.00 | 3.23 |
| water-world | 0.033 | 0.508 | 0.189 | 0.015 | 0.108 | 0.096 (3) | 0.455 | 0.878 | 0.130 |

### Memory of each occupant at its creation (MiB, change of the live total)

| Scene | SSContactShadows | SSGI | SSR | SSAO | RTContactShadows | RTGI | RTR | RTAO |
|---|---|---|---|---|---|---|---|---|
| sponza | 22.50 | 22.51 | 37.81 | 0.71 | 5.62 | 20.63 | 18.64 | 2.82 |
| global-illumination | 0.00 (fell back, never created) | 22.50 | 37.82 | 0.70 | 0.00 (fell back) | 20.63 | 18.65 | 2.81 |
| reflexion-debug | 22.50 | 22.50 | 37.82 | 0.71 | 5.62 | 20.63 | 18.64 | 2.82 |
| forest | 22.50 | 22.50 | 37.82 | 0.70 | 5.63 | 20.62 | 18.65 | 2.81 |
| city | 21.35 | 22.50 | 37.82 | 0.70 | 5.63 | 20.62 | 18.47 | 2.99 |
| light-and-shadow-debug | 22.50 | 22.50 | 37.82 | 0.70 | 5.63 | 20.62 | 18.65 | 2.81 |
| water-world | 22.56 | 22.50 | 37.82 | 0.70 | 5.63 | 20.62 | 18.65 | 2.81 |

(city's and water-world's small differences include whatever else the scene created in those 3 s.)

### Status lines

`getStatus()` on `global-illumination`, both lanes: `ContactShadows: off  <- FALLBACK, you selected
SSContactShadowsEffect` (resp. `RTContactShadowsEffect`) — the scene has no main light. Every other slot of every
scene ran what was selected.

## Observations

- **Under `Auto`, the screen-space lane still pays the traced lane's infrastructure**: `IrradianceProbes` +
  `TLASBuild` 0.38 to 1.95 ms per frame (city: 0.61 + 1.34; its `TLASBuild` took 1.74 ms in the first window, before any effect was selected — the city varies),
  and the `RayTracing` + `Probe` families stay resident (863.5 MiB on sponza against 1.2 MiB in a `ScreenSpace`
  launch). Item `rt-infrastructure-paid-on-the-screen-space-lane`.
- **Neither lane is always the cheaper one.** The traced lane is cheaper on `reflexion-debug` and `water-world`, about
  equal on `global-illumination`, dearer on `sponza` (+8.5 ms: `RTGIEffect/trace` 8.64 ms), `light-and-shadow-debug`,
  `city`, `forest`. The traced GI's trace is most of the difference.
- **`RTAOEffect` costs 0.015 to 0.019 ms** because it reads the traced GI's occlusion lane; it was not measured alone.
- **`Combine` count**: the screen-space lane records 2 more combine passes than the traced one on uncut frames
  (`sponza`, `reflexion-debug`: 3 against 1); the count also holds other effects' combines and the translucent cut
  (2 to 5 passes). All together 0.05 to 0.24 ms per frame.
- **Both lanes stay created after a switch**: 83.5 MiB (screen space) + 47.7 MiB (traced) at 1280 × 720.
- One machine, one resolution, one settings file: the per-effect parameters and the size move these numbers.

## References

- Plan `docs/schemas/lighting-lanes.html` (its `COSTS` constant is generated from this run's files).
- Graphics doc 13-12 § *Two LANES per lighting concept* (`docs/subsystems/graphics/13-12-post-processing-effects/07-…`).
- Items `rt-infrastructure-paid-on-the-screen-space-lane`, `rt-allocations-every-frame`.
