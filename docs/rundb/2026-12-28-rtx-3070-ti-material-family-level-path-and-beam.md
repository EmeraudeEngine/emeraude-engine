---
id: 2026-12-28-rtx-3070-ti-material-family-level-path-and-beam
title: The path and beam materials moved onto the family level, compared pictures, RTX 3070 Ti
date: 2026-12-28
kind: ab
machines:
  - hardware: "Intel i9-14900K, 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@46a0a6d7
  emeraude-engine: develop@672706f6 ("before"), develop@672706f6 with the family level `Material::Abstract` and the move of `PathResource` and `BeamResource`, uncommitted at the time of the run ("after")
  emeraude-base: develop@cde7bc5
idle: true (load average 1.2 to 2.5 at the start of each series, no build, no gate, no other instance; pictures alone, no timing)
supersedes: []
tags: [materials, refactoring, family-level, paths, beams, taa]
---

# The path and beam materials moved onto the family level, compared pictures

## Goal
`PathResource` and `BeamResource` lose their own copy of the GPU plumbing (the seat in the shared buffer, the layout,
one descriptor set per frame, the uploads) and inherit it from `Material::Abstract` (graphics doc
`61-the-family-level-of-the-materials.md`). Does any picture change, as loaded and after a value is changed live (the
path of the flush)?

## Setup
Two binaries: the build of `develop@672706f6` kept aside ("before"), the build of the working tree ("after"). For each
demo, four launches in the order before, after, before, after, the same script:

```
./projet-alpha --load-demo <demo> --disable-settings-autosave --enable-log=<scratch>/journal.log \
  --config-directory=<scratch>/cfg --cache-directory=<scratch>/cache --cef-cache-directory=<scratch>/cef \
  --enable-remote-console=7780 --enable-mcp=17779 --set-vk-layers=VK_LAYER_KHRONOS_validation --window-less
```

`VK_LOADER_DEBUG=layer` (the layer's insertion read in the log), a copy of the settings, the texture cache linked. Ten
seconds after the load: the exposure pinned, sixteen `Core.RendererService.screenshot()` 0.6 s apart (1280 × 720), the
live commands, four seconds, sixteen more, `Core.shutdown()`.

| Demo | Exposure | Before the first series | Live commands (`Core.SceneManagerService.`) |
|---|---|---|---|
| `paths` | `Camera.setExposure(Head, Eyes, 8, 0.008, 12800)` | `Path.setEnabled(CatmullRomLoop, Path, false)` (the one path which turns) | `Path.setColor(MiterZigzag, Path, 0, 1, 0)`, `Path.setWidth(RoundZigzag, Path, 0.2, false)`, `Path.setLuminance(BezierArch, Path, 20)` |
| `beams` | `Camera.setExposure(Head, Eyes, 2.8, 0.02, 400)` | nothing: the scene as it is, turret and arcs moving | `Beam.setEnabled(LaserTurret, Laser, false)`, `Beam.setEnabled(ArcPylons, ChasingArc, false)`, `Beam.setArcMotion(ArcPylons, Arc, 1, 0, 0)`, `Beam.setArcMotion(CoilArc, Arc, 1, 0, 0)` (the scene stands still from here), `Beam.setColor(RelayLaser, Laser, 0, 1, 0)`, `Beam.setWidth(RelayLaser, Laser, 0.03, 2)`, `Beam.setLuminance(FarLaser, Laser, 5000)` |

Comparison: every picture of one pool (the two launches of a binary, 32 pictures) is paired with its closest picture in
the other binary's pool, in both directions; the same between the two launches of one binary gives the noise. Mean
absolute difference over the three channels, 0 to 255.

## Results
Every one of the eight launches: exit code 0, 32 pictures, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]` line,
`Insert instance layer "VK_LAYER_KHRONOS_validation"` present, `Log file closed properly`. Every command answered
`ok=True`.

Closest picture in the other pool (minimum, median, maximum of the mean absolute difference; pixels beyond 4 levels in
the closest pair, median and maximum):

| Series | Pairing | Minimum | Median | Maximum | Pixels > 4 | Pictures without a twin |
|---|---|---|---|---|---|---|
| `paths`, as loaded | after (32) in before (32) | 0.00027 | 0.00031 | 0.00037 | 15, 19 | 0 |
| | before (32) in after (32) | 0.00027 | 0.00032 | 0.00042 | 15, 19 | 0 |
| | noise: before 1 in before 2 | 0.00019 | 0.00025 | 0.01896 | 18, 1558 | 2 of 16 |
| | noise: after 1 in after 2 | 0.00024 | 0.00033 | 0.00042 | 14, 20 | 0 |
| `paths`, changed live | after (32) in before (32) | 0.00026 | 0.00034 | 0.00040 | 16, 23 | 0 |
| | before (32) in after (32) | 0.00026 | 0.00036 | 0.00057 | 16, 21 | 0 |
| | noise: before 1 in before 2 | 0.00022 | 0.00035 | 0.01608 | 15, 914 | 4 of 16 |
| | noise: after 1 in after 2 | 0.00026 | 0.00038 | 0.01618 | 16, 732 | 2 of 16 |
| `beams`, frozen and changed live | after (32) in before (32) | 0.00156 | 0.00197 | 0.00248 | 0, 0 | 0 |
| | before (32) in after (32) | 0.00156 | 0.00163 | 0.00169 | 0, 0 | 0 |
| | noise: before 1 in before 2 | 0.00207 | 0.00208 | 0.08466 | 0, 4964 | 3 of 16 |
| | noise: after 2 in after 1 | 0.00225 | 0.00226 | 0.08487 | 0, 4964 | 5 of 16 |

A picture "without a twin" is more than ten times the median away from its closest one: a phase of the temporal
anti-aliasing the other launch of sixteen did not catch. With two launches pooled, none is left.

Mean of the sixteen pictures of a launch, whole frame: `paths` 9.2264 / 9.2250 (before) and 9.2244 / 9.2254 (after) as
loaded, 9.6864 / 9.6868 and 9.6870 / 9.6860 changed live; `beams` frozen 29.5787 / 29.5844 and 29.5816 / 29.5624.

`beams` as it is (moving, statistics only): mean 30.8722 / 30.8778 (before) and 30.8757 / 30.8411 (after); difference
of the mean pictures 0.134 between the two "before", 0.283 between the two "after", 0.121 to 0.262 across the binaries.

## Observations
- No difference between the two binaries above what two launches of one binary show, as loaded and after the live
  changes: the level's first upload and its flush write what the copies wrote.
- The mean picture of a launch is NOT a noise floor for a thin line. In the frozen `beams` series one launch ("after",
  the second) differed from the three others by more than 16 levels on 354 to 499 pixels of the arc between the pylons
  (box x 453 to 826, y 345 to 367), and from the other launch of its own binary by 405. Counted against one reference
  mean, the pictures take eight values only (193, 528, 667, 963, 1017, 1019, 1393, 1480 pixels beyond 16): the eight
  phases of the anti-aliasing's jitter, which sixteen pictures 0.6 s apart do not hold evenly (that launch caught the
  1480 one four times, two others never). Paired by closest picture the difference vanishes.
- The live changes are drawn: the mean of `paths` goes from 9.226 to 9.686 in both binaries.

## References
- Graphics doc `docs/subsystems/graphics/61-the-family-level-of-the-materials.md` (§ Proof, and the trap of the mean
  picture); doc `05-5-material-ubo-system.md` § Per-frame regions and the properties lock.
- Item `docs/todo/material-family-level-carries-the-gpu-plumbing.md`.
