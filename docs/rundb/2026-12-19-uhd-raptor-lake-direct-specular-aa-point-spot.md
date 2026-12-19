---
id: 2026-12-19-uhd-raptor-lake-direct-specular-aa-point-spot
title: The direct specular's geometric antialiasing on the point and spot passes, timed (Intel iGPU, Windows)
date: 2026-12-19
kind: ab
machines:
  - hardware: "Lenovo laptop, Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, Intel UHD Graphics (Raptor Lake-S mobile, forced) + NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB (not used)"
    os: "Windows 11 Pro 26H2 (10.0.26300)"
    driver: "Graphics capable physical device selected: Intel(R) RaptorLake-S Mobile Graphics Controller (FORCED); Intel 32.0.101.7088"
build: Release (MSVC 19.44, 0 warning)
heads:
  projet-alpha: main@fa29526
  emeraude-engine: develop@71e6a3c6 (+ a throwaway probe switch, never committed, removed after the run)
  emeraude-base: develop@5fa51ae
idle: true
supersedes: []
tags: [intel, windows, shading, specular-antialiasing, gpu-timing, peer]
---

# The direct specular's geometric antialiasing on the point and spot passes, timed (Intel iGPU, Windows)

## Goal

The last open point of item `intel-igpu-frame-rate-halved`. On 2026-11-02 the compiler's statistics showed that the
geometric specular antialiasing block costs codegen on the point and spot light passes of the Intel iGPU: SIMD32 is
lost, and some variants spill. That cost was never timed. The run times it with the block stubbed on those two passes
only. Run by the Windows peer session, recorded here by the owning session from its report.

## Setup

- A throwaway switch read from an environment variable in `LightGenerator::generatePBRFragmentShader()`. With it set,
  the Point and Spot passes declare `pbrFilteredRoughness = clamp(roughness, 0, 1)`, and the same for the clear coat.
  This is the stub of the 2026-11-02 round 5; every other pass is unchanged. One binary, so arm A (the block) and arm B
  (the stub) differ only by the variable.
- The stub is proven in the SPIR-V (the binaries keep their names), by counting the fragment shaders that contain
  `pbrFilteredRoughnessNormalDdx`:

| | A | B |
|---|---|---|
| Point | 24 / 24 | 0 / 24 |
| Spot | 24 / 24 | 0 / 24 |
| Directional | 30 / 30 | 30 / 30 |

- A settings copy with ForceGPU Intel and `Core/Graphics/GPUProfiler/Enabled` true; `--window-less` (1280×720); no
  validation layer (timings); audio to a file.
- Arms alternated A B A B A B, one cache directory per arm. Per launch: `Stage.loadDemo`, then 5 s with no new "Slow
  pipeline creation", then a 15 s settle, then 16 readings of `getGPUTimings()` 0.5 s apart. The value per zone is the
  median of `last`.
- Quiet machine: nothing else ran. Before each launch of series 2 and of labyrinth, total CPU over 5 s was 1.3-2.6 %.
  `MoUsoCoreWorker.exe` was present before the last launch only (labyrinth B2).

## Results

Medians per launch, in ms, in the order A B A B A B:

| Scene | Zone | A | B | A → B (medians) |
|---|---|---|---|---|
| light-and-shadow-debug, series 1 | ScenePass | 52.798 / 52.874 / 52.840 | 52.539 / 52.463 / 52.529 | 52.840 → 52.529 (−0.31) |
| light-and-shadow-debug, series 1 | Frame | 93.837 / 93.773 / 93.935 | 93.242 / 93.326 / 93.546 | 93.837 → 93.326 |
| light-and-shadow-debug, series 2 | ScenePass | 52.880 / 52.748 / 52.832 | 52.508 / 52.428 / 52.535 | 52.832 → 52.508 (**−0.32**) |
| light-and-shadow-debug, series 2 | Frame | 93.896 / 93.728 / 93.660 | 93.448 / 93.189 / 93.356 | 93.728 → 93.356 |
| labyrinth | ScenePass | 6.131 / 6.334 / 6.561 | 6.213 / 6.127 / 6.147 | 6.334 → 6.147 (arms overlap) |
| labyrinth | Frame | 57.884 / 57.646 / 57.999 | 57.742 / 57.876 / 57.165 | — |

- `light-and-shadow-debug` (a sun with CSM, a point light "Bulb" with a 1024 cube shadow, a spot light "Spot" with a
  1024 shadow; about 8 FPS): the arms do not overlap in either series. The other zones stay within their spread
  (SSGIEffect/internal 10.275 / 10.097, TAAEffect 4.376 / 4.388, the shadow maps).
- `labyrinth` (ceiling spots without shadows, about 18 FPS): the spread of arm A is 0.43 ms, so the difference cannot be
  measured.
- 0 `VUID-` (layer off: these are timings); the only `[Error]` per run is the expected "There is no audio input device
  on the system!" (the audio-to-file mode). No capture written.

## Observations

- The block costs about 0.3 ms per frame (0.6 % of ScenePass) for a point and a spot light that cover a large part of
  the screen. That is far under the 5 % threshold of Ave Performus, and of the order of the directional cost the owner
  accepted on 2026-11-02 (0.8 ms).
- The codegen effects seen in the compiler's statistics (SIMD32 lost, spills) do not turn into a larger cost here.
- Owner decision 2026-12-19: accepted, and the block stays global. Unity HDRP and UE5 make it opt-in per material.

## References

- Item `intel-igpu-frame-rate-halved` (closed by this run); graphics doc 13-12 § 46 (the whole bisect);
  `docs/caution-points.md` § the direct specular's geometric antialiasing.
