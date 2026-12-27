---
id: 2026-12-27-apple-m6-pairs-eight-at-a-time
title: The pairs of the physics step tested eight at a time and the list of the fixed obstacles, on Apple M6
date: 2026-12-27
kind: ab
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1 (26C91), as read by an earlier run of 2026-12-26"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357"
build: Release (Debug compiled only)
heads:
  projet-alpha: main@f9176aa7
  emeraude-engine: before = develop@81ea1ddd; after = develop@00ca3777
  emeraude-base: before = develop@1026c92; after = develop@097b784
  projet-alpha.data: main@4972705
idle: true (98 % idle before the launches; a third launch of the version of before is set aside, an indexer took about 95 % of a core during it)
supersedes: []
tags: [macos, performance, cpu, logic-thread, physics, simd, frame-rate, validation]
---

# The pairs of the physics step tested eight at a time, on Apple M6

## Goal

Whether the NEON version builds, gives the same physics to the bit, and whether the gains measured on Linux (`2026-12-27-rtx-3070-ti-pairs-eight-at-a-time`) are there.

## Setup

- `balls-of-steel` with `balls=10000,lighting=false`, `--window-less`, no layer, alternated launches.
- The version of before holds the shadow of the smoke (`81ea1ddd`): between the two sides, only this change and documentation.
- The journal writes a logic cycle only over 16.67 ms. The true cycle numbers were rebuilt from the time stamps (about ±1): in the version of after, 46 to 75 of the first 115
  cycles write nothing. The images are sampled by `getFrameDiagnostics()` and interpolated at the ends of the cycles (clocks aligned to about 0.1 s).

## Results

Build: Release 154 steps, Debug 409 steps, 0 error, 0 warning. Base suite 3123 tests: 3118 passed, 0 failed, 5 skipped, in Release and under ASan + UBSan (0 report). The 14 tests
`MathSIMD` pass. Physics bench (30 s): 58 stations, 1800 common cycles, 348 quantities, 0 differs.

True cycles, mean in ms, and images per second in brackets:

| cycles | before, 2 launches | after, 3 launches |
|---|---|---|
| 11-40 | 25.6 [356], 26.8 [354] | under 16.7 for 22 to 26 of the 30 [352, 348, 352] |
| 41-80 | 25.7 [351], 27.5 [350] | under 16.7 for 37 to 39 of the 40 [349, 347, 347] |
| 81-120 | 65.9 [335], 68.2 [336] | 8 to 10 under 16.7, the others 27.3, 29.1, 28.2 [331, 328, 329] |
| 200-240 | 89.3 [236], 98.9 [238] | 31.6, 31.6, 31.1 [234, 231, 231] |
| 300-340 | 99.4 [205], 116.6 [203] | 37.7, 37.5, 37.0 [202, 203, 201] |
| 500-540 | 80.8 [197], 93.2 [197] | 32.5, 32.9, 31.9 [197, 195, 194] |
| 700-740 | 87.0 [204], 94.9 [208] | 31.9, 32.1, 31.2 [204, 200, 206] |
| 895-935 | 97.0 [220], 101.8 [217] | 32.5, 32.4, 31.8 [214, 211, 217] |

Runtime, the validation layer proven in each of the 4 processes (`game-logic` with three explosions, `collision-debug`, `labyrinth`, `game-logic` then `city` then `balls-of-steel`):
0 `VUID-`, 0 `[Error]`, exit 0, journal closed properly.

Gate: clang-tidy 21 TUs, the one finding kept on purpose (cert-msc51-cpp, `test_MathSIMD.cpp`); cppcheck 0 finding, the known `internalAstError` of `ContactManifold.hpp`;
include-what-you-use not clean: `test_TemplateInstantiation.cpp` (base), `Scene.physics.cpp`, `Scene.hpp`, two headers of the test bed. Whether the ones of `Scene` are older was
not checked.

## Observations

- The cycles are about three times shorter from the 81st on. The images per second are 1 to 3 % lower at most, close to the spread of the launches.
- ⚠️ Counting the LINES of the journal compares different cycles as soon as one version gets under 16.67 ms: line 41 was the cycle 115 or so. Read that way, the same launches showed a drop
  of the images per second from 350 to 308 at least, which does not exist.
- Not run: ThreadSanitizer, Debug at runtime, a profile of the thread.

## References

- Physics doc 02; run `2026-12-27-rtx-3070-ti-pairs-eight-at-a-time`.
