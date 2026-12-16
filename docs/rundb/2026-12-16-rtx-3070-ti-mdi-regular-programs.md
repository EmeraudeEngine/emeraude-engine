---
id: 2026-12-16-rtx-3070-ti-mdi-regular-programs
title: Multi-draw indirect rebuilt on the regular programs — draw counts, growth past the former cap, pixel A/B
date: 2026-12-16
kind: ab
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9 (backports)"
    driver: "nvidia 620.70.10, Vulkan loader 1.4.363 (shipped with the build), validation layer LunarG 1.4.363"
build: Release
heads:
  projet-alpha: main@aa3c1882 + the uncommitted lot (the balls-of-steel `lighting` option)
  emeraude-engine: develop@4a64852b + the uncommitted consolidation lot C3
  emeraude-base: develop@e2597dc
idle: true
supersedes: []
tags: [mdi, multi-draw-indirect, consolidation, pixel-ab, validation]
---

# Multi-draw indirect rebuilt on the regular programs — draw counts, growth past the former cap, pixel A/B

## Goal

Consolidation lot C3 replaced the multi-draw indirect shader variant by indirect draws of the regular programs
(graphics doc 26-17). Three questions:
1. Do batches form, and do they draw what the per-object path draws (pixels, validation)?
2. Does the indirect buffer grow past the former 4096-entry cap without dropping anything?
3. Does a scene MDI cannot batch (unique meshes) draw the same with the switch on?

## Setup

- Every run: `--disable-settings-autosave`, own journal, `--enable-remote-console=7780 --enable-mcp=17779`,
  `--set-vk-layers=VK_LAYER_KHRONOS_validation` (layer load proven by `VK_LOADER_DEBUG=layer`), `--window-less`
  (1280 × 720), sound into a wave file (OpenAL Soft wave writer), a settings COPY whose only change is
  `Core/Graphics/MDI/Enabled` false or true. The 5000 and 10000 runs under a cgroup memory cap of 8 GB.
- No build, gate or other instance ran during a pixel series.
- Test scene: projet-alpha `balls-of-steel` with its new option `lighting=false` (no light: every object goes to the
  unlit opaque list, the only list multi-draw indirect batches). Other demos: `doom-loader`, `basic-scenery`,
  `geometry-generator`.
- Statistics: `Core.RendererService.getMDIStats()` (last completed frame). Pixels: 3 captures per launch 2 s apart,
  per-pixel absolute difference, mean over RGB and share of pixels differing by more than 2 levels.
- Two binaries: the first series (A) ran before two fixes of the indirect buffer (sized for the whole frame, failure
  traced once per episode); the second series (B) re-ran the decisive cases on the fixed binary.

## Results

### Draw counts (MDI on)

| Series | Scene | Indirect calls / draws | Individual | Refused | Buffer capacity | VUID |
|---|---|---|---|---|---|---|
| A | `balls-of-steel lighting=false` (1000 balls), default pose | 1 / 453 | 2 | 0 | 1024 | 0 |
| A | same, `balls=5000` | 1 / 2111 | 2 | 0 | 4096 | 0 |
| A | same, `balls=10000`, pose (0, 1200, 1500) looking at the origin | 1 / 9335 | 2 | 0 | 16384 | 0 |
| A | `doom-loader` (unique meshes) | 0 / 0 | 56 | 0 | 1024 | 0 |
| A | `basic-scenery`, `geometry-generator` (everything lit) | 0 / 0 | 0 | 0 | — | 0 |
| B | `balls-of-steel lighting=false` (1000 balls) | 1 / 454 | 2 | 0 | 1024 | 0 |
| B | same, `balls=10000`, the same pose | 1 / 9375 | 2 | 0 | 16384 | 0 |

The growth, traced (series B, 10000 balls), once per frame in flight each time:

```
[Success][MDIBatchBuilder] Multi-draw indirect ready: 3 indirect buffers of 1024 commands, 4294967295 draws per call at most.
[Info][MDIBatchBuilder] Frame slot 1: the indirect buffer grew to 2048 commands (1038 asked, 0 already written).
[Info][MDIBatchBuilder] Frame slot 1: the indirect buffer grew to 16384 commands (9214 asked, 0 already written).
```

The 10000-ball image (series A) shows balls over the whole terrain, no region missing.

### Pixels (mean / share of pixels > 2 levels)

| Scene | Inside a launch, off | Inside a launch, on | Off against on | Off against off, two launches |
|---|---|---|---|---|
| `balls-of-steel lighting=false`, 60 s settle (A) | 0.031–0.033 / 0.02 % | 0.034–0.038 / 0.09 % | 0.127–0.132 / 0.82 % | 0.128–0.140 / 0.97 % |
| same (B) | 0.028–0.032 / 0.02 % | 0.037–0.040 / 0.04 % | 0.109–0.117 / 0.77 % | 0.118–0.124 / 0.79 % (B off against A off) |
| `doom-loader` (A) | 0.019–0.020 / 0.04 % | 0.017 / 0.03 % | 0.016–0.020 / 0.03–0.05 % | — |
| `basic-scenery` (A, MDI draws nothing) | 0.057–0.074 / 0.2 % | 0.065–0.083 / 0.3 % | 6.25 / 46 % | 7.30 / 46 % |

Every off-against-on difference sits inside the difference between two launches of the SAME setting.

### MCP conformance (series B, `tools/mcp-conformance.py --discovery`, the test instance's own discovery file)

`balls-of-steel lighting=false`, 1000 and 10000 balls, default pose: `2190 checks passed, 0 failed`, among them
`Renderer_getMDIStats: executed (read-only), well-formed result`.

## Observations

- In `balls-of-steel`, a run with 5000 balls had not come to rest after 60 s (captures of one launch differ by 15
  levels): only the 1000-ball scene is a pixel reference.
- `basic-scenery` differs by 6 to 7 levels between two launches of the same setting (the sky or the clock moves
  between launches): its off-against-on difference says nothing, and MDI draws nothing there anyway. The
  palm trunks of the former `mdi-wrong-texture-after-first-frame` report are lit now: that scene no longer exercises
  the path.
- The conformance bench timed out once (HTTP read, 60 s) during the per-tool calls, with 10000 balls AND the camera
  pose that puts ~9400 of them in view under the validation layer; the same scene at the default pose passed. Not
  investigated further: a frame of that load under validation is slow, and a tool that waits for frames waits with it.
- Not covered at runtime: several `renderOpaque()` calls with batches in ONE frame (a 2D render-to-texture plus the
  view, both with unlit repeated objects). No demo combines them; the frame-linear buffer and the whole-frame sizing
  are proven by reading only (caution point *a per-frame GPU buffer written by `renderOpaque()`*).

## References

- Graphics doc 26-17 (the path, the measured table), `docs/caution-points.md` § *Scenes — a per-frame GPU buffer
  written by `renderOpaque()`*.
- Item `consolidation-campaign-2026-12` lot C3; the deleted items `mdi-batch-cap-drops-draws`,
  `mdi-draws-instanced-batches-wrong`, `mdi-wrong-texture-after-first-frame`.
