---
id: 2026-12-27-rtx-3500-ada-shadow-of-one-light-and-file-material-parameters
title: The shadow of one light switched at runtime and the parameters of a file material set live, on Windows, RTX 3500 Ada and Intel UHD
date: 2026-12-27
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB + Intel UHD"
    os: "Windows 11 (26H2)"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU' (vendor 0x10de, device 0x27bb), driver 621.47, Vulkan 1.4.357; 'Intel(R) RaptorLake-S Mobile Graphics Controller' (vendor 0x8086, device 0xa788), driver 101.7095, Vulkan 1.4.323"
build: Release (Debug compiled only)
heads:
  projet-alpha: main@9a58fef5
  emeraude-engine: develop@f846d5da
  emeraude-base: develop@abb0387
  projet-alpha.data: main@f10eeb6
idle: false (functional runs, three instances at a time; no figure here is a duration)
supersedes: []
tags: [windows, intel-igpu, shadows, lights, console, materials, validation]
---

# The shadow of one light switched at runtime and the parameters of a file material set live, on Windows

## Goal

Whether the lot measured on Linux (`2026-12-27-rtx-3070-ti-shadow-of-one-light`, `2026-12-27-rtx-3070-ti-file-material-parameters-and-macro-limit`) builds and behaves the same with MSVC, on NVIDIA and on Intel.

## Setup

- Six launches, validation layer loaded in each (`Insert instance layer` line), exposure pinned for the comparisons.
- A figure is the mean difference per channel, out of 255, against the first picture, 3 s after a switch (10 s on Intel).

## Results

Build, reconfigured: Release and Debug, 0 error, 0 warning. Base suite: 3135 run, 3129 passed, 0 failed, 6 skipped, in Release and under MSVC ASan, 0 report. The four tests fewer than the 3139 of Linux were not looked for.
clang-tidy on the changed lines (20 files): the two `misc-no-recursion` kept on purpose. cppcheck: 0 finding on 16 engine and 4 base files.

`light-and-shadow-debug`:

| | noise | sun off | sun back | bulb off | bulb back | spot off | spot back |
|---|---:|---:|---:|---:|---:|---:|---:|
| RTX, ray-traced lane | 0.11 | 3.45 | 0.14 | 0.18 | 0.11 | 0.57 | 0.13 |
| RTX, screen-space lane | 0.11 | 3.49 | 0.10 | 0.17 | 0.09 | 0.61 | 0.09 |
| Intel, screen-space lane | 0.12 | 3.42 | 0.20 | 0.19 | 0.13 | 0.59 | 0.12 |

Only the shadow of the switched light goes. The samples of its map stop growing over 2 to 3 s while the two others grow, and the three grow once it is back.

`light-and-shadow-debug` with `particles=cutout`: `listShaderMaterials()` lists `Debug/ParticleRing` and its four parameters; `"[1.0, 0.0, 0.0, 1.0]"` turns the pale bands red; a colour of three numbers, `"nan"`, `"abc"` and an
unknown material are refused with a message, the picture unchanged. On this machine, whose regional format writes decimals with a comma, `0.05` is read as 0.05 and `0,05` is refused.

`terrain`, and `light-and-shadow-debug` with `particles=smoke`: nothing wrong. Every launch: 0 `VUID-`, 0 `[Error]`, exit 0.

## Observations

- The differences are those of Linux and of macOS (`2026-12-27-apple-m6-shadow-of-one-light-and-file-material-parameters`).
- The sun's shadow comes back slightly above the noise on Intel (0.20) and in the ray-traced lane (0.14); one series each.
- The request asked for a colour of three numbers: a mistake of the request.

## References

- `docs/static-analysis-ledger.md`, the lot's row; commits above.
