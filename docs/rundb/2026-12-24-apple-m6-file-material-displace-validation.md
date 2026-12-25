---
id: 2026-12-24-apple-m6-file-material-displace-validation
title: Materials written in a file - displace() on macOS
date: 2026-12-24
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1, Xcode 27.3, Apple clang 21.0.0"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release (Debug built, not run)
heads:
  projet-alpha: main@407e4be
  emeraude-engine: develop@d23e3f59
  emeraude-base: develop@4dd1a6b
idle: partly (the still crate in the decision view, the bounds, one TAA picture and the refusals ran with two or three instances at once)
supersedes: []
tags: [materials, saphir, displacement, motion-vectors, bounds, hot-reload, refusals]
---

# Materials written in a file - displace() on macOS

## Goal

The checks of [the Linux run](2026-12-24-rtx-3070-ti-file-material-displace.md) on another OS: same bench, same materials.

## Results

18 launches (an animated sprite lot included), window-less, screen-space lane, validation layer loaded: exit 0, 0 `VUID-`. Release
and Debug: 0 error, 0 warning. Mean differences out of 255.

| Check | Result |
|---|---|
| displaced / moved, all lights | 0.010 to 0.038 (one launch 0.020 to 0.034 ; 0.010 to 0.029) |
| sun ; spot ; bulb | 0.008 to 0.035 ; 0.011 to 0.016 ; 0.001 to 0.010. At most 0.14 % of pixels beyond 4 |
| decision view, blue excess above 5 | shaking crate 48.7 to 59.0 % of its zone (x 560-1040, y 200-460), still one 0.0 % |
| bounds, against the empty scene (0.028) | far crate 9.25 to 9.29, flat mesh 4.08 to 4.10, bound too small 0.99 to 1.00 |
| refusals | 36 `[Error]` lines, one reason per mesh, no crash |
| live editing | half / first 8.17 to 8.19, broken / half 0.007 to 0.033, restored / first 0.008 to 0.037 |

## Observations

- "No trail" was read by eye on two captures; Windows and Linux do have thin lines (see the Windows run): not established here.
- A failed compilation opens the web menu's Shader Debugger page over the picture, window-less included: close the menu after each edit.
- Half / first is 6.73 on Linux: not explained, the poses were not compared.
