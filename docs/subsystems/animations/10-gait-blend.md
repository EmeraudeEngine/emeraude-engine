## The gait blend: rest, walks and runs mixed by the velocity (2026-12-29)

A character plays ONE thing while it moves: the mix of its clips at rest, walking and running that its velocity asks for. Before,
each actor chose a clip at a threshold; a body held back near it changed clip several times a second.

```cpp
/* Where the model is loaded, once per kind of character: */
skeletalData->setGaitBlend(Animations::makeGaitBlend({
	.name = "locomotion",
	.restClipName = "idle",
	.paces = {
		{{.clipName = "walk", .cycle = {}}, {.clipName = "walk_back", .cycle = {}}, {.clipName = "walk_left", .cycle = {}}, {.clipName = "walk_right", .cycle = {}}},
		{{.clipName = "run", .cycle = {}}, /* … the same four ways */}
	},
	.feet = {.left = "LeftToeBase", .right = "RightToeBase"},
	.legs = Animations::LegJoints{.left = {.upper = "LeftUpLeg", .middle = "LeftLeg", .end = "LeftFoot"}, .right = {/* … */}},
	.metresPerUnit = 1.0F
}, *skeletalData->skeletonResource(), skeletalData->animationClips()));

animator->playGaitBlend("locomotion", 0.2F);	// like a clip: a blow covers it, and goes back to it, with the same fades
animator->setGaitVelocity({left, 0.0F, forward});	// every cycle: what the body REALLY does, in m/s, in its own frame
```

The algorithm and its guarantees: base `docs/subsystems/source-tree/45-animation-gait-blend.md`; the legs: `46-animation-limb-reach.md`.

### Contract

- **One gait per pace, or a ring.** A character that always goes where it faces gives one clip per pace. One that steps aside or
  backs away gives clips ALL AROUND it, three to eight a pace, in every pace. A ring with half a turn or more between two
  neighbours is refused: a walk and a walk backward alone say nothing of a step aside.
- **`makeGaitBlend()` finds by itself** when the feet of each clip land, how fast it goes and WHICH WAY, from the two joints named,
  and says it in the log (`GaitBlendMaker`, in degrees to the left): the order of the clips in a pace does not matter, their names
  neither. Name the toes rather than the ankles. A clip it reads wrong: give its `GaitSource::cycle` by hand, in the units of the model.
- The blend belongs to the RENDERABLE (`SkeletalDataTrait::setGaitBlend()`), shared by every character drawn with it. Each
  `Visual` hands it to its animator when it creates it: set it before.
- `metresPerUnit` is the size the character is DRAWN at: 1 when the loader scaled it (`uniformScale`), the scale of the
  renderable instance otherwise.
- **The frame**: the character faces +Z, its LEFT is +X. For a node: `{dot(v, rightVector()), 0, dot(v, backwardVector())}`.
- **`legs` puts the feet back in place** after a mix. Give them as soon as a pace is a ring: clips whose hips are turned differently
  cancel each other's legs otherwise. The joints are named, never guessed.
- **The legs may go through each other** half-way between two clips that pass them in different ways: a walk and a step to the side whose
  hips are turned. Keeping the feet apart was tried and dropped (base doc 45 § Known gap). What helps is content: clips whose feet pass the
  same way in neighbouring directions, up to eight a ring. A clip whose own feet cross, a strafe of many packs, is shown as it is made.
- `setSpeed()` stays the speed of a CLOCK; `setGaitVelocity()` is that of the body. Its vertical part is ignored, a velocity that
  is not finite is refused.
- `activeClipName()` gives the name of the blend while it plays. `evaluate(t)` (timeline mode) gives the pose it has after `t`
  seconds at the velocity of the body.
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

In every direction, on the paladin's four walks and four runs, the poses mixed joint by joint → with the legs
([the run](../../../dependencies/emeraude-base/docs/rundb/2026-12-29-i9-14900k-directional-gait-blend-foot-slip.md), all eight
directions):

| | 0.6 m/s | 1.1 m/s | 1.5 m/s | 2.5 m/s | 3.3 m/s |
|---|---|---|---|---|---|
| ahead | 56 → 13 | 28 → 10 | 13 → 9 | 8 → 6 | 9 → 7 |
| ahead and to the left | 91 → 18 | 90 → 21 | 73 → 12 | 65 → 11 | 64 → 12 |
| to the left | 42 → 22 | 22 → 22 | 16 → 15 | 13 → 10 | 14 → 10 |
| backward | 58 → 21 | 20 → 19 | 19 → 18 | 12 → 10 | 11 → 10 |

### Against Unreal Engine 5 and Unity

- Unreal, [*Blend Space*](https://dev.epicgames.com/documentation/en-us/unreal-engine/blend-spaces-in-unreal-engine) on two axes in
  a sync group: the same mix. Its foot markers are placed by hand or by an animation modifier in the editor, its samples are placed
  by hand on the axes; here both are read from the clips at load. Its poses are mixed joint by joint; what puts the feet right
  afterwards is a node the user adds
  ([*Pose Warping*](https://dev.epicgames.com/documentation/en-us/unreal-engine/pose-warping-in-unreal-engine)). Here the feet are held
  by construction.
- Unity, [*2D Freeform Directional*](https://docs.unity3d.com/Manual/BlendTree-2DBlending.html) blend tree: normalized time only.
  Its manual asks for clips prepared so that the feet land at the same phases.
- **Below Unreal**: its *Orientation Warping* turns the hips toward the way and needs neither crossed steps nor opposed diagonals. We do not
  have it; our diagonals are those of a blend space alone, legs that go through each other included.
- **Below both**: a blend plays on the whole body, not on an overlay, and there is no editor to see it. Nothing puts the feet on the
  GROUND: on a slope they float or sink ([`docs/todo/inverse-kinematics.md`](../../todo/inverse-kinematics.md)).

### Driving it from the console and the MCP server

`Visual.makeGaitBlend(entity, component, blend, rest, walks, runs, leftFoot, rightFoot, leftLeg = "", rightLeg = "", metresPerUnit = 1)`,
for one visual: `walks` and `runs` are one clip, or several separated by commas; a leg is `thigh,shin,foot`.
`playGaitBlend(…, blend, fade = 0)`; `setGaitVelocity(…, forward, left = 0)`. `getAnimationState` gives in `gaitBlends` whether the
blend is `directional` and `keepsFeet`, and for each gait its pace, speed, `degreesToTheLeft` and contacts; in `gaitVelocity` the one
of the body; and for a layer that plays a blend `legVelocity`, `stride`, `shares`.
⚠️ An actor that walks sets the velocity itself every logic cycle.
