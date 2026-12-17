---
id: 2026-12-17-apple-m6-fp-contract-off-cpu-cost
title: The CPU cost of -ffp-contract=off on arm64 — within the noise on the logic and render threads
date: 2026-12-17
kind: ab
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6"
    os: "macOS 27.2.1"
    driver: "bundled MoltenVK (log: 'Name : Apple M6 / Driver : com.apple.AGXG18G 362.5.1')"
build: Release
heads:
  projet-alpha: main@df604ec2
  emeraude-engine: develop@08e8223a
  emeraude-base: develop@687e1b5
idle: true
supersedes: []
tags: [performance, cpu, floating-point, fma, arm64, peers, macos]
---

# The CPU cost of -ffp-contract=off on arm64 — within the noise on the logic and render threads

## Goal

Before committing the owner's decision (2026-12-17: the whole cascade builds with `-ffp-contract=off`): what does arm64
lose without its fused multiply-adds? Run by the macOS peer session.

## Setup

- A = the default Release tree (contraction ON), B = the same heads with `-DCMAKE_CXX_FLAGS=-ffp-contract=off
  -DCMAKE_C_FLAGS=-ffp-contract=off` (run `2026-12-17-apple-m6-fp-contract-off-bench`); both up to date.
- The test switch set, `--window-less`, no layer, sound to a wave file, one scratch pipeline cache for A and B.
- Window fixed in physics cycles: `getNodePhysics()` polled; at the first `sceneCycle` ≥ 120 and ≥ 1320 (20 s of
  physics), user + system CPU time of every thread through libproc (`PROC_PIDTHREADID64INFO`); the logic and render
  threads identified afterwards by `sample PID 1` (`Core::logicsTask`, `Core::renderingTask`), outside the window.
- `balls-of-steel balls=1000` (physics-heavy) then `city` (defaults; render-heavy), each ABABABABAB (5 pairs), a clean
  exit and 5 s between launches. Machine otherwise idle (load average 2.15 / 2.36 / 2.30 before, 1.92 / 2.13 / 2.16 after).

## Results

CPU seconds over the 1200-cycle window (wall 19.98-20.02 s each):

| # | bin | scene | logic | render |
|---|---|---|---|---|
| r01 | A | balls-of-steel | 5.974619 | 4.406108 |
| r02 | B | balls-of-steel | 4.824904 | 4.780232 |
| r03 | A | balls-of-steel | 5.973922 | 4.534772 |
| r04 | B | balls-of-steel | 6.019346 | 4.532956 |
| r05 | A | balls-of-steel | 6.057784 | 4.565953 |
| r06 | B | balls-of-steel | 5.879761 | 4.535324 |
| r07 | A | balls-of-steel | 6.005857 | 4.430333 |
| r08 | B | balls-of-steel | 5.969269 | 4.465906 |
| r09 | A | balls-of-steel | 5.957383 | 4.497080 |
| r10 | B | balls-of-steel | 5.983959 | 4.534193 |
| r11 | A | city | 1.295536 | 6.224328 |
| r12 | B | city | 1.266271 | 6.234528 |
| r13 | A | city | 1.287422 | 6.220165 |
| r14 | B | city | 1.285997 | 6.221272 |
| r15 | A | city | 1.286031 | 6.211407 |
| r16 | B | city | 1.276902 | 6.246362 |
| r17 | A | city | 1.282491 | 6.221108 |
| r18 | B | city | 1.263055 | 6.158064 |
| r19 | A | city | 1.264581 | 6.235404 |
| r20 | B | city | 1.249091 | 6.230843 |

| Scene | thread | A median [min-max] | B median [min-max] | B / A |
|---|---|---|---|---|
| balls-of-steel | logic | 5.975 [5.957-6.058] | 5.969 [4.825-6.019] | 0.999 |
| balls-of-steel | render | 4.497 [4.406-4.566] | 4.534 [4.466-4.780] | 1.008 |
| city | logic | 1.286 [1.265-1.296] | 1.266 [1.249-1.286] | 0.985 |
| city | render | 6.221 [6.211-6.235] | 6.231 [6.158-6.246] | 1.002 |

- Every launch exit 0, one `[Error]` (no audio input device in the wave-file mode: expected). Captures folder unchanged.

## Observations

- No measurable cost: every median within 1.6 %, inside the spread of each side. The physics is not bound by its
  multiply-adds on this CPU.
- r02 (B's first launch, its shader cache cold for that binary path: 4.20 s from load to cycle 120 against 2.47-2.54 s)
  is an unexplained outlier (lowest logic, highest render); without it B's balls-of-steel medians are 5.977 / 4.534.

## References

- Runs `2026-12-17-apple-m6-fp-contract-off-bench`, `2026-12-17-rtx-3070-ti-fp-contract-off-bench`; emeraude-base
  `docs/integration.md` § 2.
