---
id: cutout-sprites-drawn-in-slices-on-intel-windows
title: Cutout sprites are drawn in thin curved slices on the Intel GPU under Windows
status: open
priority: high
scope: Saphir/AbstractVertexStage (the sprite matrix), Graphics/Material/ShaderResource, the light passes
opened: 2026-12-28
needs: [windows, intel-igpu]
tags: [sprites, cutout, depth, invariance, intel, windows]
---

# Cutout sprites are drawn in thin curved slices on the Intel GPU under Windows

## Why

A defect a user sees. In `light-and-shadow-debug particles=cutout` (instanced sprites drawn by the material written
as a file `Debug/ParticleRing`, a cutout which writes the depth), the rings are cut in thin curved slices on the Intel
RaptorLake-S Mobile GPU (Windows, driver 101.7095): a ring over the dark background shows as a few arcs. Present in
every picture, 15 s apart: not a loading effect. Found by the Windows peer on 2026-12-28 while verifying another lot.

- Not from the lot verified that day: the same slices on `develop@4a29cf5e` built apart, and the 197 scene shaders
  the two binaries dump are identical to the byte. The oldest head run is `4a29cf5e`: since when is unknown.
- Clean on the NVIDIA RTX 3500 Ada of the same machine, also with the screen-space lighting lane; clean on the
  RTX 3070 Ti (Linux) and the Apple M6.
- On the same Intel GPU `particles=smoke` (blended, no depth written) is clean, and the meshes are clean.

## What remains

1. Reproduce and narrow: which pass draws the slices (the ambient pass alone, each light pass alone).
2. The Windows peer's hypothesis, NOT proven: the light passes fail the depth test against the ambient pass. The 15
   sprite vertex programs declare `invariant gl_Position` and use the same expressions, but the sprite matrix goes
   through `inverse(pcMatrices.viewMatrix)` then `getBillBoardModelMatrix()` (`Saphir/AbstractVertexStage.cpp`), and
   this driver may not keep that result identical to the bit between programs; a mesh takes its matrix from a buffer.
   The test it proposes: the camera position from the view block in place of the inverse, and look again.
3. The fix is an owner's decision once the mechanism is proven (one source for the camera frame in every sprite
   program, an equal-depth light pass which does not depend on recomputed positions, ...). Unreal Engine 5 and Unity
   draw their lit translucent and masked sprites in one forward pass per object, without a second pass which must
   match the depth of the first: they are not exposed to this (from their public documentation, not re-read).
4. Run the same demo on the Intel UHD 770 under Linux (Mesa) and on AMD: not known.

## References

- Run `docs/rundb/2026-12-28-multi-material-surface-level-validation.md` (the peer's report).
