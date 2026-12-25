---
id: 2026-12-24-rtx-3500-ada-file-material-displace-validation
title: Materials written in a file - displace() on Windows, and the lines under the horizon
date: 2026-12-24
kind: validation
machines:
  - hardware: "Laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB (+ Intel UHD, not run)"
    os: "Windows 11 (26H2)"
    driver: "NVIDIA RTX 3500 Ada Generation Laptop GPU, driver 621.47, Vulkan 1.4.357"
build: Release (Debug built, not run)
heads:
  projet-alpha: main@407e4be
  emeraude-engine: develop@d23e3f59
  emeraude-base: develop@4dd1a6b
idle: partly (the refusals and the ray-traced check ran three instances at once)
supersedes: []
tags: [materials, saphir, displacement, motion-vectors, bounds, hot-reload, refusals]
---

# Materials written in a file - displace() on Windows, and the lines under the horizon

## Goal

The checks of [the Linux run](2026-12-24-rtx-3070-ti-file-material-displace.md) on another OS: same bench, same materials.

## Results

29 launches (an animated sprite lot included), validation layer loaded: exit 0, 0 `VUID-`. MSVC Release and Debug: 0 error, 0
warning. Mean differences out of 255.

| Check | Result |
|---|---|
| displaced / moved, all lights | 0.009 to 0.134 (one launch 0.112 to 0.133 ; 0.016 to 0.121) |
| sun ; spot ; bulb | 0.011 to 0.120 ; 0.016 to 0.069 ; 0.001 to 0.006. At most 0.15 % of pixels beyond 4 |
| decision view, blue excess above 5 | shaking crate 44.7 to 69.4 % of its zone (x 640-960, y 180-480), still one 0.0 % |
| temporal AA, normal picture | **NOT OK**: thin vertical lines, below |
| bounds | far crate 9.22 to 9.26, flat mesh 4.05 to 4.11, bound too small 1.06 to 1.08 |
| refusals | 36 `[Error]` lines, no crash |
| live editing | half / first 8.14 to 8.18, broken / half 0.085 to 0.132, restored / first 0.025 to 0.134 |
| ray-traced lane, three crates | 0 `[Error]`, the shapes move |

The lines: orange, 1 to 2 px wide, y 361 to 401, where the edges of the crate passed. Columns brighter than their neighbours by more
than 4 (x 820-1040), four captures: 5, 24, 0, 24 ; repeated 6, 24, 0, 25 ; at 60 frames per second 4, 11, 0, 8 ; without the crate,
temporal AA off, 0, 0, 0. The zeros are captures where the crate covers the zone.

## Observations

- The captures of the Linux run, read again at full resolution, hold the same lines in the same band: its "trails" remark covers the
  former defect only (no motion vector at all), not these.
- Cause and what remains: item [`taa-lines-under-the-horizon`](../todo/taa-lines-under-the-horizon.md).
