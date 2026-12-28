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

## Known gaps

- The cost of a frame is the same on an RTX 3070 Ti (`terrain`, `sponza`, `city`). On an Apple M6 the scene pass is the same, and the effects which read the depth a lot cost 2.1 to 2.4 ms more, the SSGI first
  ([the run](../../rundb/2026-12-28-apple-m6-reversed-depth.md), item [`screen-space-effects-slower-with-the-reversed-depth-on-apple`](../../todo/screen-space-effects-slower-with-the-reversed-depth-on-apple.md)).
- A panel 1 mm behind another at 10 km may still be drawn in front, from some places: the positions in the world are 32-bit floats, rounded to about 1 mm there. The depth buffer is no longer the limit.
- The near plane stays at 0.1 m. A smaller one costs almost nothing now; nobody asked for it.

## References

- N. Reed, *Depth Precision Visualized*, 2015 (https://www.reedbeta.com/blog/depth-precision-visualized/); P. Upchurch, M. Desbrun, *Tightening the Precision of Perspective Rendering*, Journal of Graphics Tools 16(1), 2012.
- Unreal Engine 5, `TReversedZPerspectiveMatrix`; Unity, `UNITY_REVERSED_Z` (https://docs.unity3d.com/2018.4/Documentation/Manual/SL-PlatformDifferences.html).
