# The depth of a view is reversed, a shadow map's is not (2026-12-27)

> Who reads the depth: the effects ([13-12](13-12-post-processing-effects/41-the-view-reconstruction-one-matrix-path-from-depth-to-position.md)), the lights resolved from the G-buffer
> ([56](56-deferred-directional-lights.md)), the water, the selection outline, the editor. The code: `Graphics/DepthConvention.hpp` (C++), `Graphics/Effects/Shared/ViewDepthGLSL.hpp` (GLSL).

**1 at the near plane, 0 at the far one, and 0 exactly where nothing was drawn.** A perspective stores the reciprocal of the distance, and a 32-bit float is finest near 0: reversed,
the far plane gets the precision. Unreal Engine 5 and Unity do the same (`TReversedZPerspectiveMatrix`, `UNITY_REVERSED_Z`).

One step of the buffer, computed (D32, near plane at 0.1 m, view of 25 km):

| | 100 m | 1 km | 2 km | 5 km | 10 km |
|---|---:|---:|---:|---:|---:|
| Conventional, before | 6 mm | 0.60 m | 2.4 m | 15 m | 59 m |
| Reversed | 0.01 mm | 0.07 mm | 0.15 mm | 0.46 mm | 0.46 mm |

## The two conventions (owner, 2026-12-27)

| | Near | Far, and the clear value | Depth test | Who |
|---|---:|---:|---|---|
| `ViewDepthConvention` = Reversed | 1 | 0 | `GREATER_OR_EQUAL` | the swap chain, the scene target, a render to texture, a probe, the bake of an imposter, the depth of a selection |
| `ShadowMapDepthConvention` = Conventional | 0 | 1 | `LESS_OR_EQUAL` | every shadow map, the cascades included |

- **A shadow map keeps the conventional range**: the sun's is orthographic, its precision is even over its whole length; a lamp reaches a short distance. Reversing them would bring nothing.
- **The far plane stays finite**: every camera keeps its view distance (Unity's choice; Unreal also offers an unlimited one). The cascades, the grid of the air and the culling read it.
- **One truth per target**: the view matrices of a target carry its convention (`ViewMatricesInterface::depthConvention()`). Its projection, its culling (`Frustum`), its depth test and its depth bias
  (`GraphicsPipeline::configureDepthStencilState()`, `configureRasterizationState()`) and its clear value ask it there.
- **The projection is the foundation's own**, given the two planes swapped (`depthRange()`): d' = 1 − d, no second matrix to maintain.

## Writing a shader

- ⚠️ Never a number, a `min`, a `max` or a comparison of two raw depths of a view. `emNothingDrawn(depth)`, `emIsNearer(a, b)`, `emNearestDepth(a, b)`, `emFarthestDepth(a, b)`, `EmNearPlaneDepth`, `EmFarPlaneDepth`.
  `ViewReconstructionGLSL::sourceGLSL()` brings them; a shader with an inverse matrix of its own adds `EMEN_VIEW_DEPTH_GLSL` once.
- ⚠️ An unprojection of the near plane starts from the depth 1. On the CPU: `nearPlaneDepth(ViewDepthConvention)` (`PostProcessor`'s immersion in the sea and the ray of the editor's mouse had a literal 0).
- A depth bias keeps its meaning: positive pushes away from the viewer (`depthBiasSign()`). A decal's factors did not change. ⚠️ The constant factor counts STEPS of the buffer: they are 16 000 times
  smaller at 2 km than they were, the slope factor does the work.
- ⚠️ What a shader reads where there is NOTHING changed its meaning: out of an image, a texel never written, a cleared target answer 0. It was the near plane, the careful side of every test; it is "nothing drawn" now, and a
  ray flies over what stands there. Never let a fetch leave the image ([caution points](../../caution-points.md) § *the reflection of the ground was cut at the edge of the screen*).
- `gl_FragDepth` farther than the geometry is `layout(depth_less)` (`FragmentShader::enableFartherDepth()`).
- An effect written in a file ([48](13-12-post-processing-effects/48-effects-written-in-a-file.md)): `emSceneDepth()` and `emIsSky()` did not change, `emRawDepth()` did.
- The depth goes back to a distance without a cancellation: `distance = P32 / (depth + P22)` adds two positive numbers. The conventional form subtracted two numbers near 1.

## Measured (RTX 3070 Ti, [the run](../../rundb/2026-12-27-rtx-3070-ti-reversed-depth.md))

- projet-alpha's `depth-precision` (pairs of panels 1 mm to 10 m apart, from 1 m to 20 km): no pixel shows the panel behind, at any distance. Before, 1 m apart was not told apart at 1 km, nor 10 m at 2 km.
- A light drawn forward reached far meshes up to 2.6 times (`terrain` without its imposters, beyond 2 km): once now.
- The shadows of the palms of `water-world`'s far island are whole again, and the far slopes need no margin.

## What a finer buffer revealed

A margin written for steps of a metre had been hiding other errors.

- **The ambient occlusion of the screen darkened bare far hills.** SSAO read the depth of the nearest texel: on a slope whose texel is wider than its radius (0.5 m), half of the samples stand behind that point. The old
  bias, two steps of the buffer, hid most of it. The surface under a sample is now interpolated between its four texels (`surfaceDepths()`), as SSGI does. On `terrain`, seen from
  760 m, the occlusion takes 0.03, 0.28 and 1.13 levels of the image from top to bottom, against 0.81, 1.84 and 1.48 before the change.
- **The ambient occlusion of the rays is filtered far away again.** Its blur compares depths kept in a half float; beyond some 200 m a conventional depth was rounded to 1.0, "the sky", and was skipped.
- **A sunlit slope was in its own shadow, in thin stripes**: the filter of the cascades is wider than the bias of the map. Far away the
  resolve's old margin of four steps hid it. The offset along the normal now follows the filter ([shadow mapping](../../shadow-mapping.md) § Normal-offset).
- **The light passes of an imposter declare their relief nearer by a ten thousandth of its distance**: a compiler may build the ambient pass and a light pass apart, and the two depths of a leaf then differ in their last bit
  ([56](56-deferred-directional-lights.md)).

## The 16-bit copy the SSGI reads (2026-12-28)

`Graphics/Effects/Shared/CompactDepthGLSL.hpp`, used by `SSGI` (`SSGI::recordCompactDepth()`). An Apple GPU reads the reversed 32-bit depth slower than the conventional one: the same SSGI fed with copies of the
depth told it ([the run](../../rundb/2026-12-28-multi-ssgi-depth-formats.md)). The values matter, not the format: a copy of the reversed depth is as slow as the depth itself, `1 - depth` is nearly as fast as before.

- **Once a frame, a full-screen pass writes a 16-bit code of the depth** (`R16_UINT`), and the horizon search and the trace take their SAMPLES there. The centre of a pixel stays read in the depth buffer.
- **The code is a float cut for this use**: the bits of the 32-bit depth between 2^-24 and 1, one code every 3072 of them. A perspective stores the reciprocal of the distance, so a step is a share of the distance: 0.018 to
  0.037 %, where a half float steps by 0.05 to 0.1 %. Share of the pixels whose sky visibility moves by more than 0.03 against 32 bits, with the same noise:

  | | `sponza` | far hills of `terrain`, the camera 460 m up |
  |---|---:|---:|
  | Half float | 0.26 % | 6.60 % |
  | Half float of `depth * 2^15` | 0.26 % | 3.61 % |
  | 16-bit logarithm (`R16_UNORM`) | 0.00 % | 0.02 % |
  | The integer code | 0.00 % | 0.03 % |

- **Decoding is one integer multiply-add.** The exact logarithm is as fine, but its `exp2()` per sample made the SSGI 0.1 ms slower than the 32-bit depth on an RTX 3070 Ti (2.03 against 1.92 ms).
- **Measured** (1280 x 720, `SSGIEffect/internal`, copy included): Apple M6 8.87 → 6.02 ms on `sponza` and 8.71 → 5.92 on `terrain`, under the 7.24 and 6.58 of the conventional depth (37.0 → 41.7 and 33.7 → 37.0 images per second);
  RTX 3070 Ti 1.91 → 1.92; Intel UHD 770 on Linux 26.1 → 26.5 (0.7 % of its frame). On Windows ([the run](../../rundb/2026-12-28-multi-windows-ssgi-16-bit-depth.md)): Intel UHD 35.3 → 28.1, under the 32.2 of the
  conventional depth; RTX 3500 Ada the same.
- ⚠️ The code is not affine in the screen: decode the four texels of a gather, THEN interpolate. ⚠️ An integer texture is read with a NEAREST sampler (`SSGI::writeSampleDepth()` gives it the depth's own: a render target's is linear).
- ⚠️ Perspective only: near the camera, an orthographic depth would step by 0.02 % of the whole range. An orthographic view or an oblique projection reads the depth buffer as before: `SSGI::Variant`, chosen per frame, never a branch in the march.
- The same idea elsewhere: Intel's XeGTAO reads a 16-bit float distance with 5 mips; Unreal Engine 5 traces its screen effects in a half-float HZB; Unity HDRP in a 32-bit pyramid of the depth. Ours has a finer step than a half float and no mips.

## Known gaps

- **The copy has no mips, and the SSGI alone reads it.** SSAO and SSR still read the 32-bit depth: on an Apple M6 they lost 0.1 to 0.25 ms each with the reversal (a part of the SSAO's is real work it gained).
- The cost of a frame is the same on an RTX 3070 Ti (`terrain`, `sponza`, `city`). On an Apple M6 the scene pass is the same, and the effects which read the depth a lot cost 2.1 to 2.4 ms more, the SSGI first
  ([the run](../../rundb/2026-12-28-apple-m6-reversed-depth.md)): the 16-bit copy above gives them back.
- A panel 1 mm behind another at 10 km may still be drawn in front, from some places: the positions in the world are 32-bit floats, rounded to about 1 mm there. The depth buffer is no longer the limit.
- The near plane stays at 0.1 m. A smaller one costs almost nothing now; nobody asked for it.

## References

- N. Reed, *Depth Precision Visualized*, 2015 (https://www.reedbeta.com/blog/depth-precision-visualized/); P. Upchurch, M. Desbrun, *Tightening the Precision of Perspective Rendering*, Journal of Graphics Tools 16(1), 2012.
- Unreal Engine 5, `TReversedZPerspectiveMatrix`; Unity, `UNITY_REVERSED_Z` (https://docs.unity3d.com/2018.4/Documentation/Manual/SL-PlatformDifferences.html).
