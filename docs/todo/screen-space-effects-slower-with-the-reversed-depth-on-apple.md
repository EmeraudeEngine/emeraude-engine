---
id: screen-space-effects-slower-with-the-reversed-depth-on-apple
title: On an Apple GPU, the screen-space effects cost 2 ms more since the depth is reversed
status: open
priority: unranked
scope: Graphics/Effects/Lighting (SSGI, SSAO, SSR), Graphics (what an effect reads as depth)
opened: 2026-12-28
tags: [performance, depth, ssgi, macos]
needs: [macos, quiet-machine]
---

# On an Apple GPU, the screen-space effects cost 2 ms more since the depth is reversed

## Why

Apple M6, 1280 x 720: `terrain` 37.6 -> 34.3 images per second, `sponza` 40.2 -> 37.0. The scene pass is the same; `SSGIEffect/internal` takes 6.6 -> 8.7 ms and 7.2 -> 8.9 ms, SSAO, SSR and the denoiser a little
([the run](../rundb/2026-12-28-apple-m6-reversed-depth.md)). An RTX 3070 Ti shows nothing of it on the SSGI.

The SSGI does the same work before and after. **Supposed, not proven**: an Apple GPU compresses its textures without loss; the conventional depth, whose values all stand near 1, compressed well, and the reversed one, whose
values spread over many exponents, does not. Every fetch then costs more bandwidth.

## What remains

- [ ] Prove the cause on macOS: the same SSGI reading a copy of the depth (R32F conventional, R32F reversed, R16F distance).
- [ ] If it holds: the effects read a half-float DISTANCE, with its mips for the far samples, made once a frame. Half the bits, and the far samples stay in the cache.
  It is what Unreal Engine 5 (its HZB and its half-resolution scene depth) and Intel's XeGTAO (a prefiltered 16-bit view depth with 5 mips) do; Unity HDRP reads a depth pyramid. Every GPU would gain, not only Apple's: measure on the RTX and the Intel too.

## ⚠️ Traps

- A half float holds 11 bits: the denoiser and the contact shadows compare near depths, they need the 32-bit one (graphics doc 60 § What a finer buffer revealed).
