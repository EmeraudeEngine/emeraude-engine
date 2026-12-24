---
id: 2026-12-24-multi-llvmpipe-acceleration-structure-sort
title: The arm64 crash on llvmpipe is Mesa's own acceleration-structure sort, written for 8 lanes and run on 4
date: 2026-12-24
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB (the GPUs not used: the software device alone was listed)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "llvmpipe (LLVM 19.1.7, 256 bits) and, forced, (LLVM 19.1.7, 128 bits): Mesa 25.0.7-2+deb13u1, 26.1.6-1~bpo13+1, 26.2.8 and 26.3.3 (the last two built from the released sources)"
  - hardware: "Raspberry Pi 5 Model B Rev 1.1, 4 x Cortex-A76 (arm64), 8 GB"
    os: "Debian 13 arm64"
    driver: "llvmpipe (LLVM 19.1.7, 128 bits), Mesa 26.2.8-1~bpo13+0~rpt1, subgroupSize 4 (min 4, max 4)"
build: Release
heads:
  projet-alpha: main@82c34272
  emeraude-engine: develop@fa92bcfb
  emeraude-base: develop@62d4f48
idle: false (up to eight instances of the series at a time, 4 to 8 rasterizer threads each)
supersedes: []
tags: [crash, llvmpipe, arm64, vulkan, ray-tracing]
---

# The arm64 crash on llvmpipe is Mesa's own acceleration-structure sort

## Goal

Item `llvmpipe-sigsegv-at-startup-on-arm64`: is the out-of-bounds store an engine buffer too small, or the driver?

## Setup

- The driver is chosen by `VK_DRIVER_FILES=<icd.json>`, its vector width by `LP_NATIVE_VECTOR_WIDTH` (128 = what arm64 has). The selected
  device was read in each log.
- The testbed: `--window-less --disable-cef`, caches and a settings copy of their own, the validation layer on.
- A standalone Vulkan program without a line of the engine: one device, one bottom-level acceleration structure of N random triangles, one
  submission. Validation layer: 0 message.
- "26.2.8 changed": the same source, `lvp_radix_sort_config`'s three `subgroup_size_log2` set from the real vector width instead of 3.

## Results

The standalone program at 128 bits, 10 launches per cell (crash = SIGSEGV or SIGABRT):

| Mesa | 1 triangle | 2 | 12 | 128 | 1000 |
|---|---|---|---|---|---|
| 25.0.7 | - | - | 0 crash | 0 | 0 |
| 26.1.6 | - | - | - | - | 10 |
| 26.2.8 | 10 | 10 | 10 | 10 | 9 |
| 26.2.8 changed | 0 | 0 | 0 | 0 | 0 |
| 26.3.3 | 0 | 0 | 0 | 0 | 0 |
| 26.2.8, on the Raspberry Pi 5 | 10 | - | 10 | 10 | 10 |

- At 256 bits: 0 crash (25.0.7, 26.1.6, 26.2.8, 26.3.3).
- ⚠️ A single launch proves nothing: with 32 rasterizer threads, 1, 12 and 128 triangles passed once on 26.2.8; with 2 threads they crash
  10 times of 10.

The testbed, `default` unless stated:

| Mesa, width | Ray tracing | Result |
|---|---|---|
| 26.2.8, 128 | on | SIGSEGV 3 of 3 (5 s after the launch), `global-illumination` 1 of 1 |
| 26.2.8, 128 | off (`LightingLane` = `ScreenSpace`) | clean exit after 35 s, 3 of 3, `global-illumination` 1 of 1 |
| 26.2.8 changed, 128 | on | clean exit, 2 of 2, `global-illumination` 1 of 1 |
| 25.0.7, 128 | on | clean exit, 1 of 1 |
| 26.2.8, 256 | on | clean exit, 1 of 1, `global-illumination` 1 of 1 |
| 26.3.3, 128 | on | clean exit, 1 of 1, `global-illumination` 1 of 1 |

- The last line before the signal is the one of the item: `The resource 'OverlayQuad' (IndexedVertexResource) has no more dependency to wait
  for loading !`. 0 `VUID-`.
- The faulting instruction is the store of one float lane: `vmovd %xmm15,(%rcx)` (x86_64), `str s29, [x10]` (Raspberry Pi, the standalone
  program), `st1 {v7.s}[2], [x10]` (Raspberry Pi, the engine, 2026-12-22).
- The dispatches seen by gdb: the crash is in the fifth compute dispatch of the build, workgroup 128, 5120 bytes of shared memory: the scatter
  pass of the radix sort ((256 + 8 x 128) x 4 bytes).

## Observations

- **Cause**: `lvp_radix_sort_config` (Mesa, `lvp_acceleration_structure.c`) holds `subgroup_size_log2 = 3` in its histogram, prefix and scatter
  passes: 8 lanes. The device has `vector width / 32` lanes: 8 with AVX2, 4 with NEON. The rest of that file follows the real width.
- **Versions**: absent from 25.0.7, present from 25.1.0-rc1 to 26.2.8 (the last 26.2), gone in 26.3.0, which sorts another way.
- `global-illumination` died in 5.5 s on 25.0.7 at 256 bits (the driver limit of 2026-11-16) and runs on 26.2.8 and 26.3.3. `sponza`: dead on
  25.0.7, clean exit on 26.3.3. `light-and-shadow-debug`: dead after 38 s on 25.0.7, clean exit on 26.3.3.
- ⚠️ `animation-debug` on 26.3.3 at 256 bits did not answer the shutdown in 2 runs of 3 (killed); clean on 26.2.8 (1 of 1). Not analysed.
- NOT verified: the changed 26.2.8, 26.3.3 and the engine without ray tracing on the Raspberry Pi itself.

## References

- The item `llvmpipe-sigsegv-at-startup-on-arm64` (opened 2026-12-22).
- `docs/caution-points.md` § *The software device (llvmpipe, Mesa 25.1 to 26.2) writes out of bounds when it builds an acceleration structure
  with 4 lanes*, and § *… (llvmpipe, Mesa 25.0.7) gives a ray-query hit the identity of another instance*.
- The engine's answer, validated: `2026-12-24-multi-llvmpipe-ray-tracing-guard-validation.md`.
