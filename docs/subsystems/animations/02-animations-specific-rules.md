## Animations-Specific Rules

### System Scope
- **Skeletal animations**: Skinning, mesh deformation via skeleton (IMPLEMENTED)
- **Animation interfaces**: Possibility to animate values via interfaces (property animation system)
- **NOT transform animations**: Use scene graph for position/rotation/scale animation

### Architecture

The animation system is split into three layers:

**Data layer (`Base/Animation/`)** — Stabilized, header-only:
| Type | File | Purpose |
|------|------|---------|
| `Joint` | `Base/Animation/Joint.hpp` | Joint struct: name, parentIndex, local T/R/S, inverseBindMatrix |
| `Skeleton` | `Base/Animation/Skeleton.hpp` | Ordered joint collection, name lookup, hierarchy validation |
| `AnimationChannel` | `Base/Animation/AnimationChannel.hpp` | Keyframes for ONE target (VectorKeyFrame for T/S, QuaternionKeyFrame for R), 3 interpolation modes (Step, Linear, CubicSpline), and the sampling itself: `sampleVector(t)` / `sampleQuaternion(t)` |
| `AnimationClip` | `Base/Animation/AnimationClip.hpp` | Named channel collection, duration auto-computed, skeleton-independent |
| `Skin` | `Base/Animation/Skin.hpp` | Mesh-to-skeleton binding: joint index remapping, inverse bind matrices, GLTF JOINTS_0 indirection |
| `PlaybackWrap` | `Base/Animation/PlaybackWrap.hpp` | The wrap enum (Once/Loop/PingPong) and `wrapPlaybackTime()`, the ONE function that brings a time back inside a clip |
| `JointPose` | `Base/Animation/JointPose.hpp` | The local T/R/S of a joint at one instant; `sampleClipPose()`, `mixPose()` |
| `ClipCrossFader` | `Base/Animation/ClipCrossFader.hpp` | The clips being played and mixed, their clocks and weights ([`08-skeletal-cross-fade.md`](08-skeletal-cross-fade.md)) |
| `JointMask`, `LayeredClipPlayer` | `Base/Animation/LayeredClipPlayer.hpp` | The clips of the whole body and those over a part of it ([`09-skeletal-overlays.md`](09-skeletal-overlays.md)) |
| `GaitBlend`, `analyzeGait()` | `Base/Animation/GaitBlend.hpp`, `GaitAnalysis.hpp` | The rest, the walks and the runs mixed by the velocity ([`10-gait-blend.md`](10-gait-blend.md)) |
| `SkeletonRig`, `FootPlacer` | `Base/Animation/SkeletonRig.hpp`, `FootPlacer.hpp` | What the joints are, the feet on the real ground ([`11-feet-on-the-ground.md`](11-feet-on-the-ground.md)) |
| `GazeTurner` | `Base/Animation/GazeTurner.hpp` | The head turned toward a place ([`12-gaze.md`](12-gaze.md)) |
| `HandPlacer` | `Base/Animation/HandPlacer.hpp` | The hands put on what they hold ([`13-hands.md`](13-hands.md)) |
| `RagdollRig` | `Base/Animation/RagdollRig.hpp` | The bodies of a character that is left to fall ([`14-ragdoll-bodies.md`](14-ragdoll-bodies.md)) |

**Resource layer (`src/Animations/`)** — Managed engine resources:
| Type | File | Purpose |
|------|------|---------|
| `SkeletonResource` | `SkeletonResource.hpp/.cpp` | Wraps `Skeleton<float>` as a named, shared resource via `Container<SkeletonResource>` |
| `AnimationClipResource` | `AnimationClipResource.hpp/.cpp` | Wraps `AnimationClip<float>` as a named, shared resource via `Container<AnimationClipResource>` |
| `RagdollResource` | `RagdollResource.hpp/.cpp` | The bodies of a kind of character, measured on its meshes ([`14-ragdoll-bodies.md`](14-ragdoll-bodies.md)) |

**Runtime layer (`src/Animations/`)** — Per-instance animation evaluation:
| Type | File | Purpose |
|------|------|---------|
| `SkeletalAnimator` | `SkeletalAnimator.hpp/.cpp` | Per-instance evaluator: clips by name, the base's `LayeredClipPlayer`, FK, skinning matrix computation |
| `PlaybackWrap` | `PlaybackWrap.hpp` | The base's wrap enum under the engine's name, SHARED by both clip evaluators |
| `Scenes::Component::NodeAnimation` | `Scenes/Component/NodeAnimation.hpp/.cpp` | The **second** clip evaluator: moves NODES, not joints (see below) |

**Property animation (existing, separate):**
| Type | File | Purpose |
|------|------|---------|
| `AnimationInterface` | `AnimationInterface.hpp` | Base interface for all value animations |
| `AnimatableInterface` | `AnimatableInterface.hpp/.cpp` | Mixin for objects that can be animated (map of animations, update loop) |
| `Sequence` | `Sequence.hpp/.cpp` | Keyframe-based value interpolation (Linear, Cosine). Orientations: the shortest way, at a constant speed |
| `ConstantValue` | `ConstantValue.hpp` | Always returns the same value |
| `RandomValue` | `RandomValue.hpp/.cpp` | Random value within range |
| `LampFlicker` | `LampFlicker.hpp/.cpp` | An ailing lamp: sag, breathing and dropout bursts, driven by a single `health` |
| `FlameFlicker` | `FlameFlicker.hpp/.cpp` | An open flame: buoyant puffing at a frequency set by its base diameter, turbulence, gusts |

### Turning a node or a static entity: a speed, an orientation, an angle (owner decision, 2026-12-30)

| Identifier (`Node`, `StaticEntity`) | Value | Each logic cycle |
|---|---|---|
| `LocalXRotation`…, `ParentXRotation`…, `WorldXRotation`… | a float, radians | TURNS by the value: a speed, not an angle |
| `LocalRotation`, `ParentRotation`, `WorldRotation` | a `Math::Quaternion< float >` | SETS the orientation. In the frame of the parent for the first two, in the world for the third (a cabin of a big wheel stays upright) |
| `LocalXAngle`, `LocalYAngle`, `LocalZAngle` | a float, radians | SETS the angle about its own axis, which keeps its direction: sails, a door, a clock |

- The position and the scale are kept.
- **A full turn is an angle**, or at least three orientations: between two orientations a `Sequence` turns the shortest way, less than half a turn.
- **The axis is the one the object had when its angle began to be animated** (`AbstractEntity::animatedAngle()`, base `Math::HeldAxis`): each angle is set from that orientation,
  never from the last one, so nothing adds up however long it turns. Whatever else turns the object meanwhile (a command, the application) gives it its new axis. The
  same guarantee as the Euler angles Unreal Engine 5 and Unity keep beside the rotation, without their three axes that depend on each other. One angle per object: a second one about
  another axis turns the first axis; use a child node.
- An angle depends on nothing but itself: a scene can be put at any time. The increments cannot (seeking, stopping at an angle).
- A value of the wrong type, not finite, or a quaternion without length is refused: nothing moves, an error names the type, at every cycle.
- Angle 0 is the orientation nearest to upright; an axis that points at the sky has none: base source-tree doc 47.
- The absolute identifiers existed and did nothing, in silence, until that day.
- Proof: `animation-debug model=turning-parts` (a big wheel, a drawbridge, a static sign), read back over 2 turns: 0.75° per cycle as
  asked, the cabins' orientation and place exact to the reading, 6 wrong values refused out of 6 without a move. The axis, read 80 times over 45 s: 3.60° off before the axis was kept and the conversion
  of a matrix fixed (base `docs/caution-points.md`), 0.00000° since (run `2026-12-30-rtx-3070-ti-axis-of-a-set-angle`).

### LampFlicker — why `RandomValue` is not enough (Aug 2026)

`RandomValue` draws a fresh uniform EVERY cycle, which is white noise at the logic rate: attached
to a light it strobes. A failing lamp is **correlated** — steady most of the time, then a burst of
brutal cuts. `LampFlicker` is a small state machine producing that, from one continuous parameter:

- `health` 1 → perfectly steady (it short-circuits and returns the nominal value, so attaching it
  to a healthy lamp costs a multiply), 0 → dead.
- **Sag**: the mean output drops as the health does, and the lamp *breathes* around it through two
  **incommensurate** oscillators (3.1 and 7.7 Hz) plus a little grain. Incommensurate on purpose —
  their sum never repeats, so the sag cannot be read as a loop the way a `Sequence` would.
- **Dropouts**: 2 to 12 cycles (~30-200 ms) at ~4% output, never a hard zero (a filament keeps a
  dull glow through a brief cut, and a true zero reads as the light being deleted). The per-cycle
  odds are QUADRATIC in the sag, and a dropout opens a burst window that multiplies them — which
  is what groups the cuts into the two-or-three stutter of a real bad contact.

⚠️ **It drives the INTENSITY only, and that is a design constraint, not an omission.**
`AnimatableInterface::updateAnimations()` calls `getNextValue()` once per REGISTERED animation, so
two channels fed from one generator would advance it twice per cycle and desynchronise. The colour
of a dying lamp tracks the average state of its supply — minutes — not the individual flickers, so
it is a pure function of the health: `LampFlicker::colorForHealth()`, applied once with
`setColor()` when the health changes. Physically right and structurally simpler.

The value it emits is a luminous intensity in CANDELA, matching the `Intensity` animation id:

```cpp
/* ⚠️ Since 2026-09-25 a light colour is a unit-luminance chromaticity: colorForHealth() only REDDENS the lamp, and
 * the dimming its cooler colour used to cost goes to the intensity through luminanceForHealth(). */
const auto candela = nominalCandela * LampFlicker::luminanceForHealth(healthyColor, 0.5F);

light->addAnimation(Component::SpotLight::Intensity, std::make_shared< LampFlicker >(candela, 0.5F));
light->setColor(LampFlicker::colorForHealth(healthyColor, 0.5F));
```

### A lamp's visible panel follows it — `linkEmissiveMaterial()` (2026-10-06)

A flickering light whose bulb, panel or tube keeps a steady glow reads wrong. A SECOND animation on the material
would desynchronise (two `AnimationInterface` registrations advance independently, see above), so the LIGHT drives
the material (owner decision 2026-10-06, `labyrinth`):

```cpp
/* Linked while the light is at its NOMINAL intensity: the panel's nominal luminance is the reference. */
light->linkEmissiveMaterial(panelMaterial, panelNominalNits);
light->addAnimation(Component::SpotLight::Intensity, std::make_shared< LampFlicker >(candela, health));
```

- `AbstractLightEmitter::linkEmissiveMaterial(material, emissiveStrength)` records the intensity at the call (I₀ > 0,
  refused otherwise); after every intensity change — any `Intensity` animation, the console, `setLuminousPower()` —
  and every `enable()`/`toggle()`, the material's emissive strength becomes `emissiveStrength × I / I₀`, and 0 while
  the light is disabled. Written through `StandardResource::setEmissiveStrengthValue()` (the dynamic path, uploaded
  on the next frame). `unlinkEmissiveMaterial()` stops it.
- ONE material per light (a shared one follows the last light that changed), LOADED before the link
  (`getOrCreateResourceSync()`: no loading thread may write it concurrently).
- The link also declares the material the light's FACE (`StandardResource::setLightFace(true)`, 2026-10-25): its
  emission is this light's, so the indirect diffuse never re-emits it — SSGI used to count every lamp twice. A panel
  material SHARED by many steady lamps is linked to none: declare it with `setLightFace(true)` (graphics doc 13-12 § 42).
- Proof (`labyrinth`, 2026-10-06): switching its 55 flickering lamps off from the console takes their panel from 133
  to 19.6 (the ceiling around it), back on 133; a steady lamp's panel 168.8 → 169.0.

### FlameFlicker — a flame is not a failing lamp (2026-09-28)

`LampFlicker` models a bad contact: steady, then cuts. An open flame never cuts; it BREATHES, at a
rhythm fixed by its size. `FlameFlicker (nominalCandela, baseDiameter, seed)` emits a candela value
(the `Intensity` animation id) = nominal × a level in [0.2, 1.5]:

- **Puffing**: a buoyant diffusion flame oscillates at f ≈ 1.5 / √D Hz, D the base diameter in metres
  (Cetegen & Ahmed, *Experiments on the periodic instability of buoyant plumes and pool fires*,
  Combustion and Flame 93, 1993) — a torch (0.08 m) ~5.3 Hz, a brazier (0.4 m) ~2.4 Hz, a bonfire
  (2 m) ~1 Hz. `puffingFrequency()` exposes it. Amplitude 10 %; the phase DIFFUSES (Wiener increment),
  so two identical fires drift apart and the puffing never reads as a sine.
- **Turbulence**: an Ornstein-Uhlenbeck process (8 %, τ 0.15 s), discretised exactly (no accumulation
  of a first-order error at a variable time step).
- **Gusts**: rare (0.08 / s) half-sine dips of 25-50 % over 0.4-1.2 s — a draught.
- The seed makes each fire independent and reproducible (`Base::Randomizer`, Box-Muller gaussians).

Cost: measured free — 18 animated lights in `citadel`, 12.3 ms per frame with it vs 12.9 without (noise).

### Complete Data Flow
```
Fichier glTF / MD5
  │
  ▼ Loaders
GLTFLoader / FileFormatMDx
  ├──→ SkeletonResource    (Container, shared via resource manager)
  ├──→ AnimationClipResource (Container, shared via resource manager)
  ├──→ MeshResource + SkeletalDataTrait (skeleton ref, skin value, clips refs)
  └──→ IndexedVertexResource (VBO with bone indices + weights via Weighted4)
  │
  ▼ Per-instance
Component::Visual
  ├── Detects SkeletalDataTrait on renderable (lazy init)
  ├── Creates SkeletalAnimator (setSkeleton, setSkin, addClip)
  ├── Creates skinning SSBO + descriptor set on RenderableInstance
  │   (one aligned section per frame in flight; DEDICATED device memory on portability-subset
  │    devices — MoltenVK residency, see Vulkan/AGENTS.md § Dedicated Device Memory)
  │
  ▼ Each logic cycle (logic thread) — § The moment of the pose
  ├── Scene::evaluatePoses() → Visual::evaluatePose() → SkeletalAnimator.update(dt) → skinningMatrices[]
  ├── Scene::publishStateForRendering() → RenderableInstance.publishSkinningMatrices(slot)
  │
  ▼ Each frame (rendering thread)
  ├── RenderableInstance.flushSkinningMatrices(slot latched by the frame) → SSBO upload, once
  │
  ▼ GPU render
  ├── Saphir generates vertex shader with skinning code
  │   (bone attributes + SSBO declaration + skinMatrix computation)
  ├── PerModel descriptor set bound between PerLight and PerModelLayer
  └── Vertex shader applies skinMatrix to position/normal/tangent/binormal
```

### The moment of the pose (owner decision, 2026-12-30)

One logic cycle, in order (`Core::logicsTask()`):

1. `Scene::processLogics()`: the node animations (doors, platforms: they move solid things), the components, then the physics;
2. `onCoreProcessLogics()`: the application's rules, which start the clips;
3. **`Scene::evaluatePoses()`: the pose of every skinned character**;
4. `Scene::publishStateForRendering()`: the bodies AND the poses, in one render state slot.

- **What the application decides in a cycle is drawn in the same cycle.** Until that day the poses were evaluated in step 1:
  a clip started in step 2 was drawn one cycle late, 16.7 ms. Measured on a paladin's blows (`animation-debug`), 60 orders out
  of 60 (`play()`, `playOverlay()`, `releaseOverlay()`, `playGaitBlend()`); none since.
- **The body is in its final place** when its pose is evaluated: the physics is over. What holds a hand or a foot to a place in
  the world can be computed there.
- **The application reads the joints of the PREVIOUS cycle**, as a Unity script does in `Update()`: `SkeletalAnimator::findJoint(name)` and
  `jointMatrix(index)` (in the space of the mesh), `Component::Visual::jointPlace(index)` (in the one of its entity).
- **What a joint carries is placed right after all the poses**, in the same step: scenes doc 31.
- **A character left to the physics** takes the pose of its bodies there, in place of its clips: scenes doc 33.
- **One evaluation per character and per cycle**, whatever the application changes meanwhile (a rollback which replays several
  of its own steps pays for one).
- **The rules and the physics see the same poses as before**: the sequence "rules, pose, rules, pose" is the same, and the
  collision shape of a character follows its pose where it always did, at the next step 1, before the physics reads it. The
  render box follows at once: it is published with the pose.
- ⚠️ **The collision shape no longer waits for the camera.** A character's box followed its pose only once the RENDERING thread
  had drawn it a first time (`hasSkinningResources()` guarded the box along with the upload): until then it collided with the
  box of its bind pose, arms spread, and the cycle where that changed depended on the frame rate and on where the player
  looked. The box follows the pose from the first one now, drawn or not.
- **Never in a pause**: `evaluatePoses()` advances the clips; a pause only publishes.
- **How**: `Component::Abstract::needsPoseEvaluation()` / `evaluatePose()`, false and empty for every component but `Visual`.
  The scene notes the entities concerned while it walks them in step 1: a scene without a character pays one test per entity.
  The components run under the same dispatch as `processLogics()` (`AbstractEntity::beginComponentDispatch()`).

Unreal Engine 5 evaluates a mesh after its actor's tick, Unity between `Update` and `LateUpdate`: equal. ⚠️ Below Unreal on one
point: it evaluates the characters on several threads, this stage on one (about 7 µs per character). The stage is where it
would be done.

### SkeletalAnimator — Dual Time Control

The `SkeletalAnimator` is agnostic about who controls time:
- **Direct mode** (`update(dt)`): Gameplay-driven, the animator advances its own clock. Use for character gameplay animations.
- **Timeline mode** (`evaluate(t)`): External timeline drives the time. Use for cutscenes, scripted sequences.

Both modes produce the same output: `skinningMatrices[]` ready for GPU upload.

⚠️ **Every influence a skinning shader reads is >= 0** (2026-11-16). The vertex stage and the ray-tracing mirror pass
read the four matrices of a vertex whatever their weight: an unused slot names matrix 0 with a zero weight in the
vertex buffer (base `Shape::writeInfluenceToVertexBuffer()`), never the `-1` of the CPU side — that one read
`bones[-2]`, before the matrices (`docs/caution-points.md` § an unused bone influence read the skinning matrices out
of bounds).

**Playback modes**: `PlaybackWrap::Once`, `Loop`, `PingPong`

**From one clip to the next**: a cut by default, or a cross-fade — `play(clip, wrap, fadeSeconds, start)`:
[`08-skeletal-cross-fade.md`](08-skeletal-cross-fade.md).

**Two clips at once**, the legs running and the torso striking, or shaken by a blow that is ADDED — `setOverlay()`, `playOverlay()`:
[`09-skeletal-overlays.md`](09-skeletal-overlays.md).

**At rest, walking, running, any way**, by the velocity of the body — `makeGaitBlend()`, `playGaitBlend()`, `setGaitVelocity()`:
[`10-gait-blend.md`](10-gait-blend.md).

### ⚠️ TWO clip evaluators — a clip's target is NOT always a joint

An `AnimationClip` is **target-agnostic**: `AnimationChannel::targetIndex` (renamed from
`jointIndex`, Aug 2026) names *the animated thing inside the structure the clip belongs to*.
Which structure that is depends on the evaluator:

| Evaluator | Reads | `targetIndex` indexes | Writes |
|---|---|---|---|
| `Animations::SkeletalAnimator` | `SceneData::animationClips` | the skeleton's joint array | skinning matrices → SSBO |
| `Scenes::Component::NodeAnimation` | `SceneData::nodeAnimationClips` | `SceneData::nodes` | each node's local `CartesianFrame` |

**Why the second one exists**: glTF animates skin joints and plain nodes through the very same
construct. A rotating glass cover, a swinging door, a turning wheel are TRS tracks on nodes with no
skeleton anywhere — `ChronographWatch.glb` and `IridescentDishWithOlives.glb` are exactly that
(1 animation, **0 skins** each). The skeletal animator has nothing to do with them.

⚠️ **The two lists are kept apart at the CONTRACT** (`Scenes::Loaders::SceneData`), never sorted out
downstream by looking at indices: a node clip fed to the skeletal animator poses the wrong joints in
silence. A glTF animation touching both kinds is **SPLIT by the loader into two clips sharing one
name**, in two resource key spaces (`…/animation/<name>` and `…/node-animation/<name>`) so the cache
cannot serve one half where the other was asked for.

⚠️ `NodeAnimation` deliberately does **NOT** go through `Animations::AnimatableInterface`: that map
is keyed by animation ID — one animation per node, no clip selection — while one clip drives many
nodes. The component sits on the **root** of the imported hierarchy and holds `weak_ptr` targets.

⚠️ **An animated node must never be flattened.** `SceneDataConsumer` drops a node carrying no mesh
and an identity transform — which is precisely the shape of a pivot waiting to be rotated. Flattened,
the clip would drive the PARENT and swing the whole asset. The consumer collects the animated node
indices *before* walking and exempts them.

### ⚠️ "No animation" and "start on THIS clip" are stated on the CONTENT, not called on the animator

`Component::Visual` creates its `SkeletalAnimator` **lazily**, on its first logic cycle — long after
the scene was built. A caller building a scene therefore has *nothing to call `play()` or `stop()`
on*, and the historical default (auto-play clip 0) was unreachable to override. Both intents live on
`Graphics::Renderable::SkeletalDataTrait`:

- `enableAutoPlayFirstClip(false)` — the asset appears in its **bind pose**. This is what
  `Scenes::Viewers::ModelViewer` sets on every skeletal renderable it imports, so a dropped model
  opens at rest and the space bar walks its clips (engine `docs/ai-runtime-control.md` § 3).
- `setAutoPlayClipName("Walk")` — the asset appears **already playing** that clip (implies auto-play on).

⚠️ These mutate a **cached resource**: the flag survives for every later instance of the same asset.

### ⚠️ `stop()` RESTORES a pose, it does not drop one

Both evaluators had, or would have had, the same defect: the consumer only pushes a pose while the
evaluator reports one, and **nothing rewrites what was already staged**. Clearing left the last
animated frame frozen on screen.

- `SkeletalAnimator::stop()` **evaluates the bind pose** (`sampleBindPose()` + FK + skinning) so the
  GPU staging is overwritten with it.
- `NodeAnimation::stop()` writes every target's captured **rest frame** back.

Measured on `asset-loader`: the Paladin returns to an exact, motion-blur-free T-pose after cycling
through all 49 clips, and the watch's second hand snaps back to 12.

### Loader Integration

**Shape no longer carries skeletal data.** The `ShapeLoadResult<V,I>` struct bundles `Shape` + `optional<Skeleton>` + `optional<Skin>`. All file format interfaces (`FileFormatInterface::readStream()`) use this struct.

**GLTF** (`Scenes/Loaders/GLTFLoader.cpp`) and **FBX** (`Scenes/Loaders/FBXLoader.cpp`); since 2026-10-18 their skins
and clips are built by `GLTFParser.cpp` / `FBXParser.cpp` (`describeSkins()` / `describeAnimations()`), the resources
created by the loaders:
- `loadSkins()` builds Skeleton, creates `SkeletonResource` via resource manager, stores `Skin` per skin index
- `loadAnimations()` reads channels/samplers (glTF) or resamples `anim_stack` at 30 Hz (FBX), creates `AnimationClipResource` via resource manager
- After loading: attaches skeletal data to renderables via `SkeletalDataTrait::setSkeletalData()`
- Pipeline order: Images → Materials → Meshes → Skins → Animations → **Attach skeletal data** → Nodes
- Bone influences detected from the shape: `shape->isSkinningAvailable()` (the skinning table of the `Shape`, allocated by the first vertex given one, 2026-11-26; it read `shape->vertices()[0].influences()[0] >= 0` before) sets `EnableInfluence | EnableWeight` geometry flags

**⚠️ glTF clips are rebased to t = 0 (2026-09-28, owner decision).** glTF keyframe times are absolute,
and an exporter may lay EVERY clip on one shared timeline — Sketchfab does: `Dragon.glb`'s
`Qishilong_fly2` runs from 31.6 s to 68.2 s. The clip's duration is its LAST keyframe
(`AnimationChannel::duration()`), so such a clip used to hold its first pose for 31.6 s before moving,
at every loop. `GLTFLoader::loadAnimations()` now shifts every animation so that its earliest keyframe
sits at 0 — both halves (joint and node channels) by the same amount, so they stay in step. The price:
a clip whose delay before its first key was DELIBERATE loses it — a rare case against a very common
export. A debug trace names every rebased clip. (FBX clips are resampled from their stack's own start
and never had the problem.)

**⚠️ `stripRootMotion` does not exist for glTF**, and the asset above shows why a single rule would not
fit: Mixamo's in-place strip zeroes the root's horizontal X/Z, but the dragon's moving bone is
`Bip001` (below two static roots), in a Z-up parent space, and it TURNS the whole body as well as
translating it. `citadel`'s dragon uses the flight as authored (its own trajectory, landing back on
its start) instead.

**FBX split-animation workflow** — `FBXLoader::loadAnimationClipsOnly(path, skeleton, output)` resamples a standalone animation FBX against an externally-loaded skeleton, resolving bones by **joint name**. Used for Mixamo / Maya / Blender per-action exports where the rig and each animation live in separate files. See `Scenes/Loaders/AGENTS.md` for the full recipe.

**MD5** (`VertexFactory/FileFormatMDx.hpp`):
- `loadMD5()` returns `ShapeLoadResult` with skeleton and skin alongside the shape
- Builds Skeleton (world→local transforms, inverse bind matrices), vertex influences/weights (top-4 by bias with renormalization)

### Resource System Integration

Both `SkeletonResource` and `AnimationClipResource` are managed resources:
- Registered in `Resources::Manager` under store `"Animations"`
- Type aliases: `Resources::Skeletons`, `Resources::AnimationClips`
- Created by loaders via `getOrCreateResourceSync()` with naming convention: `"prefix/skeleton/skinName"`, `"prefix/animation/clipName"`
- `Complexity::None` (no dependencies on other resources)

### GPU Skinning Pipeline

**Vertex data**: `VertexAttributeType::BoneInfluence` (location 18) and `BoneWeight` (location 19), both `vec4`. Bone indices stored as floats, cast to `ivec4` in shader.

**Descriptor sets**: `SetType::PerModel` (set index 2) used for bone matrix SSBO. Layout cached via `SkinningLayoutHelper::getSkinningDescriptorSetLayout()` through `LayoutManager`.

**Shader generation**: When `IsSkeletalAnimationEnabled` flag is set on the generator:
1. Input attributes `vaBoneInfluence` and `vaBoneWeight` declared
2. SSBO `SkinningMatrices` declared with `layout(std430) readonly buffer` and runtime-sized `mat4 bones[]` array
3. Skinning code injected in `Location::Top` of vertex shader: computes `skinMatrix`, `skinnedPosition`, `skinnedNormal` (+ tangent/binormal if tangent space enabled)
4. All position/normal synthesis methods use skinned variants instead of raw attributes

> [!CRITICAL]
> **The skinning SSBO MUST be declared `readonly`.** Without this qualifier, Vulkan considers the
> shader *may* write to the buffer, which requires the `vertexPipelineStoresAndAtomics` device
> feature. Many GPUs/drivers do not enable this feature by default, causing
> `VUID-RuntimeSpirv-NonWritable-06341` validation errors and pipeline creation failure.
> The bone matrices are CPU-written and GPU-read-only — `readonly` is both correct and required.

**Render-time binding**: SSBO descriptor set bound between PerLight and PerModelLayer in all three render paths:
- `castShadows()` — shadow passes
- `render()` — scene rendering (standard)
- `render()` with `RenderStateTracker` — scene rendering (optimized)

### Renderable Integration

**`SkeletalDataTrait`** (`Graphics/Renderable/SkeletalDataTrait.hpp`):
- Inherited by `MeshResource` and `SimpleMeshResource`
- Carries: `shared_ptr<SkeletonResource>`, `Skin<float>`, `vector<shared_ptr<AnimationClipResource>>`
- `hasSkeletalData()` returns true when skeleton is set
- `setSkeletalData(skel, skin, clips)` — full setter, called by GLTFLoader/FBXLoader after loading
- `setSkeletalData(skel, skin)` — sets skel + skin only, leaves clips untouched
- `addAnimationClips(clips)` — **appends** to the existing clip list (use for incremental loading from multiple sources, but mind the **order**: the runtime auto-plays index 0 at lazy init, see `Scenes::Component::Visual`)
- `setAnimationClips(clips)` — **replaces** the clip list (use when an external clip set should fully supersede whatever the loader attached, e.g. discarding a bind-pose clip embedded in the rig file in favor of split-animation clips)
- `enableAutoPlayFirstClip(bool)` / `setAutoPlayClipName(name)` / `isAutoPlayingFirstClip()` / `autoPlayClipName()` — what the asset shows when it appears; see the lazy-init section above

### Remaining Work
- **Retargeting** — playing a clip authored for ANOTHER skeleton. Absent today, which locks the
  engine out of every mocap library and every AI motion source. The mathematics, a measured worked
  example (Kimodo SOMA-30 onto the Mixamo Paladin) and the traps are in
  [`docs/animation-retargeting.md`](../../animation-retargeting.md); the open work is
  [`docs/todo/skeletal-animation-retargeting.md`](../../todo/skeletal-animation-retargeting.md).
  ⚠️ `LeftLeg` denotes the THIGH in one common skeleton and the SHIN in another — a by-name joint
  mapping, which `FBXLoader::loadAnimationClipsOnly()` already performs elsewhere, breaks the legs
  in silence.
- **Clip serialization** — `AnimationClipResource` loads from a path, a JSON value or memory, but
  nothing writes one back: a clip built at runtime does not survive the session.
- Animation state machine / controller: each actor's own code decides, over the primitives of docs
  [`08`](08-skeletal-cross-fade.md) (cross-fade), [`09`](09-skeletal-overlays.md) (a part of the body, additive clips) and
  [`10`](10-gait-blend.md) (gaits by the velocity) (owner, 2026-12-29: "the actors, for now"). Unreal and Unity have one, with an editor.
- The cross-fade of `Scenes::Component::NodeAnimation`, which cuts from one clip to the next (owner, 2026-12-29: not with the skeletal one)
- Timeline system (multi-track orchestration for cutscenes)
