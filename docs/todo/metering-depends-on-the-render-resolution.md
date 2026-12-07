---
id: metering-depends-on-the-render-resolution
title: The auto-exposure meters the same scene differently at 1280 × 720 and 1920 × 1080 (the atrium +0.53 EV)
status: open
priority: high
scope: Graphics/Effects/Camera/ToneMapping (the luminance reduction chain)
opened: 2026-12-07
tags: [auto-exposure, tone-mapping, metering, resolution, defect]
---

# The auto-exposure meters the same scene differently at 1280 × 720 and 1920 × 1080 (the atrium +0.53 EV)

## Why

Run `docs/rundb/2026-12-07-rtx-3070-ti-photometric-chain-after-dead-band-fix.md` (Release, RTX 3070 Ti, the
adaptation history in float32, so the frame rate is ruled out): the same scene, the same camera, the same settings,
window-less (headless swap chain, 1280 × 720) against a Wayland window (1920 × 1080):

| Scene | Metered window-less → window | Moved |
|---|---|---|
| sponza (the atrium) | 37.76 → 54.71 nits | **+0.53 EV** |
| forest | 2 037 → 2 229 | +0.13 EV |
| sky-lab 12:00 | 5 355 → 5 613 | +0.07 EV |
| water-world | 2 046 → 1 946 | −0.07 EV |
| global-illumination | 133 → 125 | −0.09 EV |

The atrium runs under 50 FPS on both surfaces and moved by +0.55 EV on 2026-12-03 already (half-float history):
not the dead band. The noon sky's control rules out the frame rate (5 355.2 uncapped, 5 355.5 capped at the window's
390 FPS window-less, 5 612.5 on the window). A meter should give the same average for the same view whatever the
render resolution; 0.53 EV is a visible exposure difference between a window and a headless capture (or two window
sizes).

## Candidate (NOT verified)

`ToneMapping::create()` builds the reduction chain from the extract's half resolution, then `/ 4` per level with
integer division, and each level's pass reads a 4 × 4 footprint of the previous one. When a level is not exactly 4 × the
next, the footprints do not tile it: part of the frame is never read, and WHICH part depends on the resolution.

| Frame | The chain | The lossy steps (area read of the previous level) |
|---|---|---|
| 1280 × 720 | 640×360 → 160×90 → 40×22 → 10×5 → 2×1 → 1×1 | 160×90 → 40×22 (98 %), 40×22 → 10×5 (91 %), **10×5 → 2×1 (~64 %)** |
| 1920 × 1080 | 960×540 → 240×135 → 60×33 → 15×8 → 3×2 → 1×1 | 240×135 → 60×33 (98 %), 60×33 → 15×8 (97 %), **15×8 → 3×2 (~80 %)** |

(Areas from the sizes alone; the shader's sampling positions, `LuminanceDownsampleFragmentShader`, decide exactly
which texels are skipped or weighted twice.) A high-contrast scene (the atrium: a sunlit floor among dark arcades)
moves most when the skipped band changes.

## What remains

- Prove or refute: dump each level (or meter a synthetic frame with a known bright region) at both resolutions.
- If confirmed, the fix is an owner decision: e.g. a chain whose levels tile exactly (the last pass reads the whole
  remaining level, or a compute reduction), weighting the edge texels by their true coverage. Re-measure the seven scenes
  window-less and on a window: the gap must fall to the scenes' own noise.

## References

- Run `docs/rundb/2026-12-07-rtx-3070-ti-photometric-chain-after-dead-band-fix.md` (the measurements above);
  `2026-12-03-rtx-3070-ti-photometric-chain-window-1080p.md` (the same gap with the half-float history).
- Plan `docs/schemas/photometric-chain.html`, view "Manual or auto" (the window table).
