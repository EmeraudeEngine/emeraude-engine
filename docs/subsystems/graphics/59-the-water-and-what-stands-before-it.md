# The water, and what stands before it: the order of the blended objects (2026-12-27)

> The render lists: scenes doc [15](../scenes/15-render-list-categories.md). The blended sprites: docs [57](57-blended-sprites-and-the-lighting.md) and [58](58-the-air-in-front-of-the-sprites.md).
> The copy of the picture: doc [18-15c-bis](18-15c-bis-grabpass-the-color-grab-carries-a-mip-chain-and-only.md). The human's plan: `docs/schemas/frame-path.html`, stages "The water and what stands before it" and "Second copy".

Two defects had one cause. The scene's water was drawn last of all, whatever stood nearer (it is inserted at distance 0, and sorted back to front).

- **A smoke before the sea disappeared.** A smoke writes no depth: nothing told the water it was there, and the water covered it. In `city`, the trail of a missile was cut straight at the horizon.
- **A glass before the sea erased it.** A glass shows a copy of the picture, and the copy was taken before the water: the sand was seen through it, dry. A tinted pane did the same: it writes its depth, so the water was
  not drawn behind it.

Owner decision, 2026-12-27: **what is on the same side of the water as the eye is drawn after the water**, and the glasses get a second copy.

## The order

| Step | What | When |
|---|---|---|
| 1 | The opaque objects, the lights resolved from the G-buffer | always |
| 2 | `Scene::renderTranslucent()`: the blended objects **beyond** the water. Without a water, all of them | always |
| 3 | The copy of the picture and of its depth (after the first half of the chain when the frame is cut) | a water or a glass |
| 4 | `Scene::renderWater()`: the water, then the blended objects **on the eye's side** | a water |
| 5 | The second copy: the colour alone | a water AND a glass |
| 6 | `Scene::renderTranslucentGB()`: the glasses | a glass |

A water whose material needs no copy is merely blended: `renderTranslucent()` draws it itself, in the same order. An opaque water is an opaque object: nothing is split.

## Which side

`waterSideOf()` (`Scenes/WaterSide.hpp`, `constexpr`, proven by `static_assert`s): the height of the eye, the level of the water, the world box of the object. An object is drawn whole, once. It goes before the water when **more
than three quarters of its height** are beyond the surface; otherwise with the eye. Three quarters and not all: bubbles which rise must not jump from one side to the other when the first one touches the surface. The side is
found per view: a probe under the water has its own.

The level is the one of the water at rest (`SeaLevelInterface::getLevel()`), as everywhere on the CPU.

## The passes

Steps 4 and 6 open the RESUME variant of the scene pass (`Renderer::resumeScenePass()`, `SceneRenderTarget::resumeFramebuffer()`). It is compatible with the pipelines of the scene pass, which the smokes need: they are drawn in
step 2 or in step 4 with the same pipeline. The scene target had a second LOAD variant for the glasses, with its own pipelines: it is gone.

⚠️ The RESUME pass carries no dependency. `resumeScenePass()` records the barrier; whoever opens the pass by hand owes it.

⚠️ The second copy takes **no depth**. Its readers (a material whose opacity follows the depth of the water, `Effects::Atmosphere::WaterVolume`) want the depth from before the water: copying it again would put the bed of the sea at its surface.

## Parity

- Unreal Engine 5 draws its single layer water before every translucent object. A smoke is right over the sea, and [what is under the water disappears](https://forums.unrealengine.com/t/single-layer-water-issue-translucent-objects-rendered-underwater-do-not-appear/2690239). Here it is seen through the surface.
- Unity HDRP [sorts them pixel by pixel](https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@17.0/manual/Environment-Limitations.html), from a copy of the depth taken before the water. It is better for an object which crosses the surface; here such an object is on one side.

## Known gaps

- An object which crosses the surface is drawn on one side. With the eye: the surface hides what it has beyond. Beyond: what comes out of the water is covered by it.
- The waves do not count. A smoke lower than a crest can stand on the wrong side.
- A glass beyond the water is not seen through it, as before: a copy cannot hold what is drawn after it.
- A smoke before a glass and one behind it are not told apart: the glass is drawn last, over both.
- **Without post-processing** (`Renderer::renderFrameDirect()`: no effect in the chain, a camera with its HDR off), the old order stays: every blended object before the water, and a glass shows the picture without it. The second pass of the
  swap chain takes other pipelines than the first, and the first may be multisampled.

## Proof and cost

Linux, RTX 3070 Ti, 1280 × 720, run [`2026-12-27-rtx-3070-ti-smoke-and-glass-before-the-sea`](../../rundb/2026-12-27-rtx-3070-ti-smoke-and-glass-before-the-sea.md): the trail of a missile over the sea in `city`, two panes before the sea in
`water-world`, from above and from under the water, 0 `VUID-` and 0 `SYNC-HAZARD`. The sea alone costs nothing that can be measured; a sea and a glass, + 0.14 ms on a frame of 4.5 ms (the copy 0.07 ms, the rest is the
sea drawn behind the glass). A scene without water is the same picture.

macOS, Apple M6, run [`2026-12-27-apple-m6-smoke-and-glass-before-the-sea`](../../rundb/2026-12-27-apple-m6-smoke-and-glass-before-the-sea.md): the same pictures, 0 `VUID-`, 0 `SYNC-HAZARD`; the second copy and the glasses take 0.1 ms
of a frame of 12.3 ms. Windows, RTX 3500 Ada, run [`2026-12-27-rtx-3500-ada-smoke-and-glass-before-the-sea`](../../rundb/2026-12-27-rtx-3500-ada-smoke-and-glass-before-the-sea.md): the same in both lanes, 0 `VUID-`, 0 `SYNC-HAZARD`, the second copy
0.05 ms of 4.5 ms. Not run: AMD.
