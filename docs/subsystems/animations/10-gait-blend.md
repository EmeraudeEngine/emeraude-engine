## The gait blend: rest, walk and run mixed by the speed (2026-12-29)

A character plays ONE thing while it moves: the mix of its clips at rest, walking and running that its speed asks for. Before,
each actor chose a clip at a threshold; a body held back near it changed clip several times a second.

```cpp
/* Where the model is loaded, once per kind of character: */
skeletalData->setGaitBlend(Animations::makeGaitBlend({
	.name = "locomotion",
	.restClipName = "idle",
	.gaits = {{.clipName = "walk", .cycle = {}}, {.clipName = "run", .cycle = {}}},
	.feet = {.left = "LeftToeBase", .right = "RightToeBase"},
	.metresPerUnit = 1.0F
}, *skeletalData->skeletonResource(), skeletalData->animationClips()));

animator->playGaitBlend("locomotion", 0.2F);	// like a clip: a blow covers it, and goes back to it, with the same fades
animator->setGaitSpeed(speed);			// every cycle: what the body REALLY does, in m/s
```

The algorithm and its guarantees: base `docs/subsystems/source-tree/45-animation-gait-blend.md`.

### Contract

- **`makeGaitBlend()` finds by itself** when the feet of each clip land and how fast it goes, from the two joints named, and says
  it in the log (`GaitBlendMaker`). Name the toes rather than the ankles. A clip it reads wrong: give its `GaitSource::cycle` by hand, in the units of the model.
- The blend belongs to the RENDERABLE (`SkeletalDataTrait::setGaitBlend()`), shared by every character drawn with it. Each
  `Visual` hands it to its animator when it creates it: set it before.
- `metresPerUnit` is the size the character is DRAWN at: 1 when the loader scaled it (`uniformScale`), the scale of the
  renderable instance otherwise.
- `setSpeed()` stays the speed of a CLOCK; `setGaitSpeed()` is that of the body.
- `activeClipName()` gives the name of the blend while it plays. `evaluate(t)` (timeline mode) gives the pose it has after `t`
  seconds at the speed of the body.
- Overlays, fades, interruptions: nothing changes ([`08-skeletal-cross-fade.md`](08-skeletal-cross-fade.md),
  [`09-skeletal-overlays.md`](09-skeletal-overlays.md)).

### Measured, 2026-12-29

The slip of a toe that is down, in % of the way of the body, before (a clip chosen by a threshold) and after, on the clips of the
testbed's characters ([the run](../../../dependencies/emeraude-base/docs/rundb/2026-12-29-i9-14900k-gait-blend-foot-slip.md)):

| | half the walk | the walk | halfway to the run | the run | 1.25 × the run |
|---|---|---|---|---|---|
| revenant (glTF) | 5.5 → 6.8 | 5.2 → 5.0 | 5.2 → 4.2 | 6.7 → 6.4 | 6.7 → 6.2 |
| paladin (FBX) | 104 → 50 | 8.9 → 9.2 | 48 → 7.8 | 10 → 10 | 23 → 9.9 |
| fox, hind feet (glTF) | 140 → 41 | 41 → 41 | 32 → 12 | 22 → 22 | 29 → 22 |

What is left at the walk and at the run is in the clips: the feet of the fox slide in its own walk. The revenant's clips were
already played at the speed of the body, those of the two others were not.

### Against Unreal Engine 5 and Unity

- Unreal, *Blend Space 1D* in a sync group: the same mix. Its foot markers are placed by hand or by an animation modifier in the
  editor, its axis is filled in by hand; here both are read from the clip at load. Its play rate follows the speed through
  *Stride Warping* or a curve the user makes; here the feet are held by construction.
- Unity, *1D Blend Tree*: normalized time only. Its manual asks for clips prepared so that the feet land at the same phases.
- **Below both**: one dimension. A strafe or a walk backwards needs the direction as well (2D blend space, 2D blend tree):
  [`docs/todo/directional-gait-blend.md`](../../todo/directional-gait-blend.md). A blend plays on the whole body, not on an overlay. Small
  steps from a rest far from the walk (a guard) slide and sink, for want of inverse kinematics on the legs
  ([`docs/todo/inverse-kinematics.md`](../../todo/inverse-kinematics.md)); base doc 45, Known gap.

### Driving it from the console and the MCP server

`Visual.makeGaitBlend(entity, component, blend, rest, walk, run, leftFoot, rightFoot, metresPerUnit = 1)`, for one visual;
`playGaitBlend(…, blend, fade = 0)`; `setGaitSpeed(…, speed)`. `getAnimationState` gives in `gaitBlends` the speed and the
contacts of each gait, in `gaitSpeed` the speed of the body, and for a layer that plays a blend `legSpeed`, `stride`, `shares`.
⚠️ An actor that walks sets the speed itself every logic cycle.
