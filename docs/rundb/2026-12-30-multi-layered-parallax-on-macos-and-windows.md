---
id: 2026-12-30-multi-layered-parallax-on-macos-and-windows
title: The parallax of the layers of a layered material on macOS and Windows, validation and cost on machines at rest
date: 2026-12-30
kind: measurement
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
  - hardware: "Laptop, Intel Core i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB, on mains power"
    os: "Windows 11 (10.0.26300), MSVC 14.44"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
  - hardware: "the same laptop, its Intel integrated GPU forced (no mesh shader)"
    os: "Windows 11 (10.0.26300)"
    driver: "Graphics device: 'Intel(R) RaptorLake-S Mobile Graphics Controller' (Integrated GPU device, vendor 0x8086, device 0xa788), driver 'Intel Corporation' (101.7095), driver version 101.7095, Vulkan 1.4.323."
build: Release
heads:
  projet-alpha: cef/parallax-layers@ad92a668 (a temporary branch; the commit is on main since)
  emeraude-engine: cef/parallax-layers@0bd7122e (on develop since); Windows: + one local patch, see Setup
  emeraude-base: cef/parallax-layers@c5064f5 (on develop since)
  projet-alpha.data: main@35623a5
idle: true
supersedes: []
tags: [measurement, validation, materials, layered-material, parallax, terrain, cost, macos, windows, intel-igpu, mesh-shader]
---

# The parallax of the layers of a layered material on macOS and Windows, validation and cost on machines at rest

## Goal

The run `2026-12-30-multi-layered-parallax-of-the-layers` measured the lot on a desktop in use. The same lot on the
two other OS, on machines nobody was using: does it build, run without a Vulkan error and draw a relief where no
mesh shader exists; what does the march cost; and do the two regimes of the scene pass seen on the RTX 3070 Ti
exist elsewhere?

## Setup

- Detached worktrees of the temporary branch, new Release trees. Recorded from the two peers' reports, their
  lines kept as sent.
- ⚠️ Windows: the branch did NOT build as pushed (two TUs of `Scenes/Constraint/`, error C2280: an exported class
  holding a `StaticVector` of a move-only element; a lot the branch carried, not this one). Everything on Windows
  ran with ONE local patch in `src/Scenes/Constraint/Set.hpp` (copy and move deleted, the destructor defaulted),
  the same change which is on `develop` since (`e4941075`).
- `terrain`, `--demo-options forest=false,start-phase=25,day-duration=100000`, window-less 1280 × 720. The count
  of steps through the setting `Core/Graphics/Texture/POMIterations`: 0, 4 (the default) and 16.
- Validation: under `VK_LAYER_KHRONOS_validation`, the layer proven loaded.
- Cost: no layer, `Core/Graphics/GPUProfiler/Enabled`, launches alternated 0 / 4 / 16; at each pose 6 s, the
  statistics cleared, 16 s. Mud pose: body (70, ground, −25) looking at (82, ground, −31). Rock pose, macOS: body
  (1640, 599.399, −1220) looking at (1632, 616.886, −1209.333), up a steep slope, half the picture ground; Windows:
  body (22, ground, −45) looking at (32, ground, −55).
- macOS: nobody using the machine, CPU 97.8 to 99.7 % idle before each launch, load average 0.74 to 2.22, memory
  free 76 to 77 %. No usable GPU load probe: the spread of the series is the evidence.
- Windows: CPU 0 to 9 % before each launch (two samples at 22 and 23 %), the RTX at 0 to 2 % and 7 to 8.6 W, no
  build, no other instance. ⚠️ The RTX is at its power limit during the windows (130 W, 77 to 84 °C).

## Results

### Build, suite, gate

| | macOS | Windows (patched) |
|---|---|---|
| Release build | 0 error, 0 warning | 0 error, 0 warning (unpatched: fails, see Setup) |
| Base suite | 3417 passed, 5 skipped, 0 failed (3422) | 3413 passed, 6 skipped, 0 failed (3419) |
| Gate `commit` | EXIT 2: ENV for the clang tree it does not have; every other step OK (clang-tidy 32 TUs 0, cppcheck 2.22.0 0; include-what-you-use judged no shared file there) | EXIT 0 (clang-tidy 31 TUs 0, cppcheck 0; include-what-you-use and the clang build N/A) |

Linux counted 3423 tests on the same heads.

### Validation

Every launch: exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, the journal closed.

- Apple M6 and the Windows Intel GPU: "no detail window, the device has no mesh shader. The CDLOD draws the whole
  ground, its relief is the parallax of the material." (twice in the Windows journal).
- RTX 3500 Ada: "mesh-shading detail window enabled, a relief of 240 mm as geometry up to 48 m at most, by its
  size on the screen."

Pixels beyond 16 of 255 between 0 and 4 steps, of 921 600:

| Pose | Apple M6 | Windows Intel | RTX 3500 Ada |
|---|---|---|---|
| mud | 186 184 | 174 397 | 0 |
| rock | 341 898 | 279 729 | 4 422 (rows 299 to 550) |
| mud and grass border | | 245 364 | 0 |
| grass | | 325 562 | 0 |
| mud from above | | 205 342 | 7 |

(macOS: exposure pinned; noise of two captures of one launch 0 to 603. Windows: exposure NOT pinned, noise 93 to
221; rock poses differ between the two machines.)

Windows, mean difference of the lower half between the Intel picture and the RTX picture drawn with geometry,
Intel at 0 → 4 steps: mud 11.30 → 4.13; rock 19.68 → 7.39; mud and grass 11.07 → 3.63; grass 14.57 → 6.74; from
above 10.26 → 3.08.

By eye. macOS: the relief clear on the rock, moderate on the mud, the same shapes at 4 and 16 steps; five stills
11 cm apart, no swimming seen. Windows: the mud clean, no seam at the mud and grass border; six stills 5 cm apart
on the rock, the bumps move like the geometry's. Continuous motion watched on neither.

**Two artefacts:**

- macOS, at a shore where the grass thins out over the sand (body (794.29, ground, 1763.57) looking at (803.5,
  ground, 1762.8)): at 4 steps the grass is smeared down the slope into hanging curtains with a sharp upper edge;
  at 16 steps the same patches are stacked slices. Plainly visible at eye height.
- Windows Intel, minor: notches of a few pixels on some edges of the bumps of the rock; there at 4 steps in two
  launches, another shape at 16, gone at 64 at that place.

### Cost, Apple M6 (avg, ms, launches 1 / 2 / 3 / 4; `Frame` does not contain the shadow map zone)

| Pose, steps | ScenePass | Shadow maps | Frame | Frames per second |
|---|---|---|---|---|
| mud, 0 | 2.626 / 2.629 / 2.628 / 2.616 | 2.630 / 2.647 / 2.629 / 2.638 | 9.901 / 9.923 / 9.947 / 9.929 | 77.95 / 77.93 / 78.01 / 78.00 |
| mud, 4 | 2.725 / 2.730 / 2.711 / 2.745 | 2.640 / 2.646 / 2.649 / 2.623 | 10.023 / 10.030 / 10.042 / 10.041 | 77.56 / 77.42 / 77.43 / 77.32 |
| mud, 16 | 2.859 / 2.858 / 2.840 / 2.858 | 2.627 / 2.623 / 2.629 / 2.641 | 10.191 / 10.183 / 10.119 / 10.202 | 76.65 / 76.77 / 76.70 / 76.74 |
| rock, 0 | 1.057 / 1.099 / 1.036 / 1.087 | 2.718 / 2.691 / 2.689 / 2.711 | 8.791 / 8.796 / 8.790 / 8.806 | 84.96 / 84.93 / 85.12 / 84.92 |
| rock, 4 | 1.681 / 1.723 / 1.776 / 1.708 | 2.725 / 2.714 / 2.709 / 2.744 | 9.471 / 9.523 / 9.531 / 9.554 | 80.30 / 80.17 / 80.05 / 80.00 |
| rock, 16 | 2.243 / 2.150 / 2.249 / 2.195 | 2.719 / 2.695 / 2.728 / 2.707 | 10.035 / 10.020 / 10.021 / 10.035 | 76.91 / 77.11 / 76.85 / 77.17 |

Footprint of the process at the mud pose (MB): 0 steps 3249 / 3255 / 3248 / 3249; 4 steps 3248 / 3250 / 3250 /
3253.

### Cost, RTX 3500 Ada (per launch, in the order run: ScenePass / shadow maps / Frame in ms, frames per second)

| Launch | Mud | Rock | Regime |
|---|---|---|---|
| 0 steps, 1 | 1.610 / 2.413 / 4.696, 138.4 | 1.950 / 2.476 / 5.640, 121.5 | high |
| 4 steps, 1 | 1.061 / 2.434 / 4.211, 147.8 | 1.860 / 2.503 / 5.506, 123.2 | low |
| 16 steps, 1 | 1.075 / 2.460 / 4.243, 147.0 | 1.969 / 2.494 / 5.667, 120.5 | low |
| 0 steps, 2 | 1.050 / 2.459 / 4.217, 147.3 | 1.631 / 2.503 / 5.285, 126.5 | low |
| 4 steps, 2 | 1.073 / 2.473 / 4.249, 146.2 | 1.939 / 2.508 / 5.598, 121.6 | low |
| 16 steps, 2 | 1.071 / 2.475 / 4.259, 146.2 | 2.008 / 2.506 / 5.663, 120.6 | low |
| 0 steps, 3 | 1.679 / 2.483 / 4.881, 133.8 | 2.039 / 2.519 / 5.719, 119.6 | high |
| 4 steps, 3 | 1.665 / 2.458 / 4.877, 134.2 | 2.209 / 2.501 / 5.888, 117.6 | high |
| 16 steps, 3 | 1.079 / 2.467 / 4.232, 146.7 | 1.974 / 2.500 / 5.678, 120.6 | low |
| 0 steps, 4 | 1.644 / 2.476 / 4.805, 134.9 | 1.979 / 2.512 / 5.697, 120.0 | high |
| 4 steps, 4 | 1.663 / 2.494 / 4.868, 133.7 | 2.204 / 2.525 / 5.887, 117.2 | high |
| 16 steps, 4 | 1.663 / 2.488 / 4.869, 133.9 | 2.305 / 2.521 / 5.973, 116.1 | high |
| 0 steps, 5 | 1.642 / 2.497 / 4.793, 134.9 | 1.982 / 2.533 / 5.690, 120.1 | high |
| 4 steps, 5 | 1.671 / 2.497 / 4.818, 134.6 | 2.210 / 2.527 / 5.899, 117.1 | high |
| 16 steps, 5 | 1.077 / 2.477 / 4.272, 145.6 | 2.019 / 2.506 / 5.680, 120.4 | low |

### Cost, Windows Intel GPU (per launch, four of each value, ms)

| | 0 steps | 4 steps | 16 steps |
|---|---|---|---|
| mud ScenePass | 20.262 20.294 20.327 20.305 | 21.834 21.793 21.810 21.787 | 22.810 22.792 22.789 22.847 |
| rock ScenePass | 26.728 26.708 26.731 26.794 | 31.713 31.709 31.723 31.655 | 34.469 34.474 34.533 34.470 |
| mud Frame | 77.344 77.350 77.502 77.299 | 78.976 78.890 78.937 78.685 | 79.803 79.857 79.845 79.968 |
| rock Frame | 94.225 94.279 94.350 94.323 | 99.321 99.258 99.358 99.098 | 101.915 101.862 102.202 101.823 |
| mud shadow maps | 13.759 13.715 13.677 13.686 | 13.681 13.724 13.630 13.786 | 13.783 13.672 13.617 13.666 |
| rock shadow maps | 13.953 13.946 13.872 13.940 | 13.950 14.076 13.964 14.026 | 13.953 14.035 13.902 13.997 |
| mud frames per second | 10.81 10.81 10.81 10.81 | 10.62 10.62 10.62 10.62 | 10.56 10.56 10.56 10.49 |
| rock frames per second | 9.12 9.06 9.12 9.12 | 8.69 8.75 8.68 8.75 | 8.50 8.50 8.50 8.56 |

## Observations

- **The two regimes of the scene pass exist on the second NVIDIA machine, under Windows, at rest**: mud 1.05 to
  1.08 ms (7 launches) or 1.61 to 1.68 ms (8), nothing between, decided per launch; the rock follows, 0.3 ms
  apart. Only `ScenePass` moves, the list of zones is the same, every launch restored a pipeline cache of the same
  size. Neither a busy desktop, nor Linux, nor the count of steps (low regime: 1 of 5 at 0 steps, 2 of 5 at 4,
  4 of 5 at 16) explains it.
- **No second regime where no mesh shader exists**: Apple M6 (spread of four launches at most 0.034 ms on the mud,
  0.099 on the rock) and the Windows Intel GPU (0.07 ms). The two devices which show it are the two which draw the
  terrain's mesh-shading detail window. A lead, not a cause.
- Medians over all launches of a value mix the regimes (they make 16 steps look cheaper than 0): the cost is read
  inside one regime.
- The march, 4 steps against 0: Apple M6 +0.10 ms on the mud, +0.64 ms on its steep rock slope (16 steps: +0.23
  and +1.15); RTX 3500 Ada about +0.02 ms on the mud and +0.23 to +0.27 ms on the rock, inside a regime (16 steps:
  +0.09 more on the rock); Windows Intel +1.5 ms on the mud (7 %), +5.0 ms on the rock (19 %), close to the Linux
  Intel GPU's +1.3 and +5.0.
- The shadow maps and the footprint do not move with the count.
- Seen during the same Windows session, not of this lot: behind a moving object of `constraint-debug` the
  uncovered ground shows a blocky trail; still there without motion blur, not seen without the temporal
  anti-aliasing. Not checked against an older tree.
- Not verified: Debug, the sanitizers, a windowed run, AMD, the tree of before the lot, pixels across OS.

## References

- Graphics doc 63 § The parallax of the layers, § Proof, § Cost, § Known gaps.
- Items `layered-parallax-curtains-where-a-thin-layer-covers`, `multi-layer-splat-material`.
- Earlier run: `2026-12-30-multi-layered-parallax-of-the-layers` (Linux, a desktop in use).
