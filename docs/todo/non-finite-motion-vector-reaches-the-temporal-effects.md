---
id: non-finite-motion-vector-reaches-the-temporal-effects
title: A motion vector that is not a number goes through the temporal anti-aliasing and the denoiser of the indirect light
status: open
priority: high
scope: Graphics/Effects/Resolve/TAA, Graphics/GIDenoiser, Saphir/Generator/SceneRendering
opened: 2026-12-27
tags: [taa, denoiser, motion-vectors, robustness]
---

# A motion vector that is not a number goes through the temporal anti-aliasing and the denoiser of the indirect light

## Why

`TAA.cpp` tests its HISTORY for NaN and infinity, never the velocity it reads. With a velocity that is not a number, `prevUV` is not one either: the test that refuses a point out of the
screen (`lessThan`, `greaterThan`) is false for NaN, the history is read at an undefined place, and `blendAlpha` comes from `clamp(NaN)`. The pixel written may be a NaN, which bloom then spreads.
`reproject()` in `GIDenoiser.cpp` uses the velocity without a test in the same way (its history samples are tested). An infinite velocity is refused by the same comparisons, in both.

The velocity is `current.xy / current.w - previous.xy / previous.w`, written as it is by `SceneRendering.cpp`. Since `displace()` (graphics topic 46) an author's file computes the PREVIOUS position
too: a `pow()` of a negative number or a `normalize(vec3(0))` at the previous time is enough, with a current position that is right.

Read in the code, 2026-12-27; no picture shows it yet.

## What remains

- [ ] Reproduce: a `displace()` whose previous position alone is not a number, the overflow census and `DebugNonFinite` on.
- [ ] Decide where it is stopped: written as 0 by the scene pass (one test per pixel, every reader protected: motion blur reads the velocity too), or refused by each reader as off-screen.
- [ ] Same picture everywhere else, to the bit.
