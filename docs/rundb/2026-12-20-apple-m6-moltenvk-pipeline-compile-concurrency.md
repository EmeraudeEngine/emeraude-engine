---
id: 2026-12-20-apple-m6-moltenvk-pipeline-compile-concurrency
title: How far pipeline compiles parallelize through MoltenVK and Metal on an Apple M6, by pipeline-cache mode
date: 2026-12-20
kind: measurement
machines:
  - hardware: "Mac mini, Apple M6 12 cores (2 Super, 4 Performance, 6 Efficiency), 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27 (SDK 27.3, AppleClang 21.0.0)"
    driver: "MoltenVK 1.4.2 (the SDK of the cascade's ext-deps)"
build: Release
heads:
  emeraude-engine: develop@acc5102a (read for the key analysis; the measurement program is standalone)
idle: unknown  # not reported by the lane; two repetitions within 2 %
supersedes: []
tags: [macos, moltenvk, metal, pipeline-cache, threads, peer]
---

# How far pipeline compiles parallelize through MoltenVK and Metal on an Apple M6

## Goal

Item `logic-stalls-on-runtime-pipeline-compile` (P1, warm the scene's pipelines in parallel at load): before designing
the warm-up, how many threads can compile pipelines at once on the M6, and does the engine's single shared
`VkPipelineCache` limit them?

## Setup

Recorded by the session that owns the repository from the macOS lane's report.
- A standalone Vulkan program in its own bundle (its own Metal cache, deleted afterwards), on the MoltenVK of the
  cascade's ext-deps SDK. 96 unique graphics pipelines of about 105 ms each; a nonce in every shader keeps the Metal
  cache cold. Each configuration run twice, the two within 2 %.
- Three cache modes: `VK_NULL_HANDLE`; one `VkPipelineCache` per thread; ONE cache shared by every thread (what the
  engine does today through `Device::pipelineCache()`).
- Metal alone: 240 of the engine's own MSL sources (pulled out of cold MoltenVK caches) compiled with
  `newLibraryWithSource`, 1 to 8 threads.

## Results

Wall time for the 96 pipelines:

| Pipeline cache | 1 thread | 2 threads | 4 threads | 8 threads | Speed-up at 8 |
|---|---|---|---|---|---|
| `VK_NULL_HANDLE` | 10.07 s | 6.22 s | 3.40 s | 2.38 s | 4.2× |
| one per thread | 10.38 s | 6.20 s | 3.39 s | 2.41 s | 4.3× |
| one shared | 10.34 s | 5.39 s | 4.80 s | 4.82 s | 2.1× |

Metal alone: 46.1 s on 1 thread → 11.7 s on 6 threads (3.9×), flat beyond 6. `maximumConcurrentCompilationTaskCount`
answers 6; `shouldMaximizeConcurrentCompilation` changes nothing. Memory of the Metal compiler service: about 0.09 GB
on 1 thread, 0.23 GB on 8.

## Observations

- One shared `VkPipelineCache` caps the parallel compile at 2.1×: MoltenVK holds its `_shaderCacheLock` around the
  SPIR-V → MSL conversion and the library creation (read in upstream `MVKShaderModule.mm`). One cache per task, merged
  afterwards, removes the cap (owner decision 4 of the item, 2026-12-20).
- Beyond 6 threads nothing is gained on this machine: Metal's own compile concurrency is 6.
- Not measured: an in-engine warm-up (the engine has none yet); the harness stands in for it.
- The macOS lane's unbundled Metal-only harness wrote into the user's GENERIC Metal cache (shared by every unbundled
  process; its entries cannot be told apart): left in place.

## References

- Item `logic-stalls-on-runtime-pipeline-compile` (§ macOS, Apple M6 (2026-12-20); § Owner decisions).
- `docs/subsystems/vulkan/18-vkpipelinecache-the-driver-cache-the-engine-now-owns.md`.
