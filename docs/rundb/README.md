# docs/rundb/ — one file, one run

The engine's run database: one Markdown file per measurement or validation run (performance, memory, a peer's
verification on another machine, an A/B between GPUs, drivers, lanes or settings), re-readable months later — which
build, which machine, which driver, which numbers. A run grows obsolete as the code changes; the drift between runs is
what reveals the points of attention.

## The rule

- **One file = one run.** Name: `YYYY-MM-DD-<platform>-<subject>.md`, lowercase kebab-case. `<platform>` is the
  hardware under test (`rtx-3070-ti`, `rtx-3500-ada`, `apple-m6`, `uhd-770`, `rpi5`), or `multi` for an A/B across
  several.
- **Machines are described by their hardware only**: CPU, RAM, GPU, OS, driver. Never a host name, a login, a person's
  name, a LAN address or a user path. This repository is public: never a downstream application's name either.
- **Frozen once written**: never edited, never deleted. A newer run on the same subject names the old one in
  `supersedes:`; a mistake found later is a NEW run file that says so.
- **A measurement is a Release build**, on every OS. A routine green test suite or a plain build gets no file.
- **The rundb is history, not knowledge**: a trap or a decision a run reveals is ALSO written into the topic document
  or `docs/caution-points.md`, which link back to the run file.
- English only.

## Front-matter (mandatory)

```yaml
---
id: 2026-12-01-rtx-3070-ti-lighting-lanes-cost   # == file name
title: What each lighting lane costs, scene by scene
date: 2026-12-01
kind: measurement            # measurement | validation | ab | test-series
machines:                    # one entry per machine, hardware only
  - hardware: "Intel Core i9-14900K, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2"
    driver: "NVIDIA 620.70.10"
build: Release
heads:                       # every repository involved, read from git log -1
  emeraude-engine: develop@<sha>
  emeraude-base: develop@<sha>
idle: true
supersedes: []
tags: []
---
```

Body: `# <title>`, then **Goal**, **Setup** (exact commands, arguments, settings that differ from the defaults, scene,
duration), **Results** (the raw numbers, exact trace lines), **Observations**, **References** (items, commits, topic
documents, earlier runs).

## The runs

| Run | Subject |
|---|---|
| [`2026-12-01-rtx-3070-ti-lighting-lanes-cost.md`](2026-12-01-rtx-3070-ti-lighting-lanes-cost.md) | What each lighting lane costs (GPU time per zone, memory per occupant) in seven scenes, launched `Auto` and `ScreenSpace` |
| [`2026-12-15-multi-bindless-frames-in-flight-validation.md`](2026-12-15-multi-bindless-frames-in-flight-validation.md) | Consolidation lot B2 (bindless slots rewritten under frames in flight) validated on macOS and Windows |
| [`2026-12-15-rtx-3070-ti-device-lock-wait-rushmaker.md`](2026-12-15-rtx-3070-ti-device-lock-wait-rushmaker.md) | Render-thread time blocked on the device-wide queue lock, with and without a RushMaker recording |
| [`2026-12-15-rtx-3070-ti-device-lock-wait-own-fences.md`](2026-12-15-rtx-3070-ti-device-lock-wait-own-fences.md) | The same, after the one-shot callers moved to their own fences (the A/B's after side) |
| [`2026-12-15-rtx-3500-ada-own-fences-validation.md`](2026-12-15-rtx-3500-ada-own-fences-validation.md) | Consolidation lot B3 (one-shot submissions wait for their own fence) validated on Windows |
| [`2026-12-15-multi-iwyu-debt-builds-validation.md`](2026-12-15-multi-iwyu-debt-builds-validation.md) | Consolidation lot C1 (the IWYU debt emptied) built on macOS (libc++) and Windows (MSVC), Release and Debug |
| [`2026-12-16-rtx-3070-ti-mdi-regular-programs.md`](2026-12-16-rtx-3070-ti-mdi-regular-programs.md) | Consolidation lot C3: multi-draw indirect on the regular programs — draw counts, growth past the former 4096 cap, pixel A/B against MDI off |
| [`2026-12-16-multi-mdi-regular-programs-validation.md`](2026-12-16-multi-mdi-regular-programs-validation.md) | Consolidation lot C3 validated on macOS (MoltenVK) and Windows: builds, draw counts, buffer growth, pixel A/B, conformance |
| [`2026-12-16-rtx-3070-ti-mdi-performance.md`](2026-12-16-rtx-3070-ti-mdi-performance.md) | What multi-draw indirect saves on the unlit opaque list: rendering-thread CPU and GPU ScenePass, 1000 to 10000 objects, two lighting lanes |
| [`2026-12-16-rtx-3070-ti-render-and-logic-thread-profile.md`](2026-12-16-rtx-3070-ti-render-and-logic-thread-profile.md) | `perf` profile of the rendering and logic threads at 10000 objects: render lists rebuilt per frame, the MDI batch builder's per-object cost, octree re-filing on the logic thread |
| [`2026-12-16-rtx-3070-ti-world-box-walls-sleep.md`](2026-12-16-rtx-3070-ti-world-box-walls-sleep.md) | The world box's walls as solver contacts: balls-of-steel census before / after (544 → 1 awake at 1000 balls), the logic thread at 5000 balls, physics-bench determinism, the walls in the continuous collision |
| [`2026-12-17-apple-m6-world-box-walls-validation.md`](2026-12-17-apple-m6-world-box-walls-validation.md) | The world box's walls as solver contacts validated on macOS: builds, base suite, the bullets' bounce identical to Linux, the balls-of-steel census (1000 balls asleep) |
| [`2026-12-17-rtx-3500-ada-world-box-walls-validation.md`](2026-12-17-rtx-3500-ada-world-box-walls-validation.md) | The world box's walls as solver contacts validated on Windows (MSVC): builds, base suite, the bullets' bounce identical to Linux and macOS, the balls-of-steel census (999 of 1000 asleep, the groove case) |
| [`2026-12-17-apple-m6-fp-contract-off-bench.md`](2026-12-17-apple-m6-fp-contract-off-bench.md) | arm64 without floating-point contraction — the bench drifts from x86-64 on 13 stations instead of 42 |
| [`2026-12-17-apple-m6-fp-contract-off-cpu-cost.md`](2026-12-17-apple-m6-fp-contract-off-cpu-cost.md) | The CPU cost of -ffp-contract=off on arm64 — within the noise on the logic and render threads |
| [`2026-12-17-apple-m6-fp-contract-off-official-build-validation.md`](2026-12-17-apple-m6-fp-contract-off-official-build-validation.md) | arm64 built with the cascade's own -ffp-contract=off reproduces the hand-flagged run to the bit |
| [`2026-12-17-apple-m6-physical-material-rolling-validation.md`](2026-12-17-apple-m6-physical-material-rolling-validation.md) | macOS validation of the physical material refactor and the rolling resistance — builds clean, the groove balls sleep, 0 of 1000 awake |
| [`2026-12-17-apple-m6-tyre-grip-validation.md`](2026-12-17-apple-m6-tyre-grip-validation.md) | macOS validation of the tyre grip — builds clean, the low-grip car matches Linux, the lot bit-neutral on arm64 |
| [`2026-12-17-multi-correctly-rounded-trig-port-validation.md`](2026-12-17-multi-correctly-rounded-trig-port-validation.md) | With emeraude-base's correctly rounded trigonometry (CORE-MATH port) the physics bench is bit-identical on Linux, macOS and Windows |
| [`2026-12-17-multi-libm-float-trig-cross-os-drift.md`](2026-12-17-multi-libm-float-trig-cross-os-drift.md) | The residual cross-OS physics drift is the C library's float trigonometry — through double, the three OS are bit-identical |
| [`2026-12-17-rtx-3070-ti-balls-of-steel-rolling-resistance-sleep.md`](2026-12-17-rtx-3070-ti-balls-of-steel-rolling-resistance-sleep.md) | balls-of-steel, 1000 balls with the rolling resistance and an angular drag of 0.01 — every ball asleep at 90 s |
| [`2026-12-17-rtx-3070-ti-bench-late-recording-start.md`](2026-12-17-rtx-3070-ti-bench-late-recording-start.md) | A late start of physics-bench's recording perturbs nothing — the control for the Windows tyre-grip run |
| [`2026-12-17-rtx-3070-ti-fp-contract-off-bench.md`](2026-12-17-rtx-3070-ti-fp-contract-off-bench.md) | -ffp-contract=off in the cascade changes nothing on x86-64 — the bench bit-identical, the base suite green |
| [`2026-12-17-rtx-3070-ti-groove-ball-angular-drag-probe.md`](2026-12-17-rtx-3070-ti-groove-ball-angular-drag-probe.md) | Groove balls at angular drag 0.05 instead of 0.5 — the creep is the angular drag's terminal speed (probe) |
| [`2026-12-17-rtx-3070-ti-groove-balls-rolling-resistance-and-light-angular-drag.md`](2026-12-17-rtx-3070-ti-groove-balls-rolling-resistance-and-light-angular-drag.md) | Groove balls with the rolling resistance 0.05 and an angular drag of 0.01 — all three sleep (A/B) |
| [`2026-12-17-rtx-3070-ti-physical-material-refactor-bench.md`](2026-12-17-rtx-3070-ti-physical-material-refactor-bench.md) | The contact moved from the body to the physical material — physics-bench identical to the cycle (A/B) |
| [`2026-12-17-rtx-3070-ti-rolling-resistance-groove-balls.md`](2026-12-17-rtx-3070-ti-rolling-resistance-groove-balls.md) | The rolling resistance in the soft-step solver — two of the three groove balls sleep, the third keeps drilling (A/B) |
| [`2026-12-17-rtx-3070-ti-torsion-probe-groove-balls.md`](2026-12-17-rtx-3070-ti-torsion-probe-groove-balls.md) | A throwaway torsion probe — the spin about the contact normal bounded like the roll puts the third groove ball to sleep |
| [`2026-12-17-rtx-3070-ti-tyre-grip-low-grip-slab.md`](2026-12-17-rtx-3070-ti-tyre-grip-low-grip-slab.md) | The tyre grip of the surface — the older bench stations unchanged, a car on a 0.3-grip slab |
| [`2026-12-17-rtx-3500-ada-fp-contract-off-msvc-unchanged.md`](2026-12-17-rtx-3500-ada-fp-contract-off-msvc-unchanged.md) | MSVC is untouched by the cascade's -ffp-contract=off — the bench identical to the run before it |
| [`2026-12-17-rtx-3500-ada-physical-material-rolling-validation.md`](2026-12-17-rtx-3500-ada-physical-material-rolling-validation.md) | Windows validation of the physical material refactor and the rolling resistance — MSVC clean, the groove balls sleep at Linux's cycles |
| [`2026-12-17-rtx-3500-ada-tyre-grip-validation.md`](2026-12-17-rtx-3500-ada-tyre-grip-validation.md) | Windows validation of the tyre grip — MSVC clean, the low-grip car matches Linux, the lot bit-neutral; MSVC is not bit-identical to GCC |
