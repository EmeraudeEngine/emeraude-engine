## The skeletal cross-fade (2026-12-29)

A clip takes over from another one over a FADE: both keep playing and their local poses are mixed. Until that day
`SkeletalAnimator::play()` was a cut: from a run to a hurt reaction, one joint moved by up to 87 % of the character's
height in ONE logic cycle.

```cpp
animator->play("walk");                                                     // a cut, the default (fade 0)
animator->play("hit_1", PlaybackWrap::Once, 0.1F);                          // takes over in 0.1 s
animator->play("run", PlaybackWrap::Loop, 0.2F, ClipStart::InPhase);        // from a walk: the same foot stays down
```

### Who does what

| Level | Owns |
|---|---|
| base `Animation::ClipCrossFader` | the clips being played (LAYERS), their clocks, their weights, the mix. No skeleton state, no allocation, unit-tested (base `docs/subsystems/source-tree/43-animation-cross-fade.md`: the algorithm) |
| `SkeletalAnimator` | the clips by name, the pose buffers (sized with the skeleton), the forward kinematics, the skinning matrices |
| the actor | WHEN a clip changes and how long it takes: the engine has no state machine |

### Contract

- **Interrupting a fade never makes the pose jump.** The clip replaced half-way keeps fading in while the next one covers
  it. At most 4 clips are mixed; beyond, the one that weighs least is dropped.
- **The active clip is the newest one**: `activeClipName()`, `isPlaying()`, `setSpeed()` speak of it alone. `isPlaying()` is
  false once a `Once` clip reached its end, even when its fade is longer than the clip; `isFading()` tells the rest.
- **`setSpeed()` never touches a clip on its way out**, and a fade runs in real time whatever the speed.
- **`ClipStart::InPhase`** starts a loop at the phase (time / duration) of the loop it replaces, which then follows the new
  one's phase until it is gone. Between anything else than two loops it starts at the first frame.
- **`evaluate(t)`** (timeline mode) ignores a fade: the active clip alone gives the pose.
- `pause()` freezes the fades too. `stop()` drops every clip and evaluates the bind pose, without a fade.
- **The pose is a function of the layers alone** (clips, times, weights), never of the frames drawn before: a copy of the
  `ClipCrossFader` is a complete saved state. That is why the owner chose it over the inertialization (2026-12-29), which
  keeps the velocity of the last frames: a rollback or a sequencer recomputes the pose at any instant.
- Several animators of one character stay in lockstep when they receive the same calls in the same cycle.
- A fade that is negative or not finite is refused with an error (`play()` answers false), as is a non-finite speed.

### Against Unreal Engine 5 and Unity

The transition is what both call a cross-fade (Unity `Animator.CrossFade`, the standard blend of an Unreal transition),
eased at both ends. Equal on: interruption, playing out, several clips mixed at once. **Below them** on:

- **phase**: Unreal's sync groups can align the gaits by MARKERS placed on the foot contacts. `InPhase` compares normalized
  times only: the two clips must start on the same foot. The testbed's three characters do (table below);
- additive clips, blend spaces (a clip over a part of the body: [`09-skeletal-overlays.md`](09-skeletal-overlays.md)): [`docs/todo/skeletal-animation-blending.md`](../../todo/skeletal-animation-blending.md).

### Driving it from the console and the MCP server

`Visual.getAnimationState(entity, component)` gives the clips of the character and, in `layers`, each clip being mixed with
its time, weight and fade. `Visual.playClip(entity, component, clip, wrap = "Loop", fade = 0)` starts one. ⚠️ The actor's
own logic keeps deciding: it replaces the clip at its next change of state. ⚠️ A character split into several meshes has one
`Visual`, hence one animation, per mesh.

### Measured

`animation-debug`, 75 s, a paladin fight, a revenant and a fox, the same binary with and without its fades
([the run](../../rundb/2026-12-29-rtx-3070-ti-skeletal-cross-fade.md)). The largest move of one joint in one logic cycle, in
% of the height of the character's joints:

| Change of clip | Cut | Fade: at the change | Fade: worst of the next 0.5 s |
|---|---|---|---|
| paladin, run → hurt | 87.5 | 9.9 | 21.6 |
| paladin, idle → run | 49.0 | 3.3 | 11.2 |
| paladin, walk → run (in phase) | 50.8 | 4.5 | 7.1 (another change interrupts one of them: 21.6) |
| revenant, walk → fire | 32.5 | 3.7 | 8.1 |
| revenant, run → walk (in phase) | 27.4 | 3.7 | 3.7 |
| fox, walk → idle | 40.6 | 10.4 | 10.4 |

For scale, the run of the paladin alone moves a joint by 8.9 % a cycle, the walk of the fox by 11.5 %.

The feet of the walk against those of the run at the SAME phase (correlation of their forward travel; 1 = together, −1 = the
other foot): paladin 0.94 (its best, 0.96, is 0.03 cycle away), revenant 0.75 (its best, 1.00, is 0.11 cycle away), fox 0.30
(its best: its run is a gallop). The same foot leads in the three.

### ⚠️ Traps

- **The mix is done on the LOCAL poses**, before the forward kinematics. Mixing world or skinning matrices shrinks the limbs.
- **The first clip of an animator never fades in from the bind pose.** But a `Visual` starts its own first clip before the
  actor finds the animator: the actor's first `play()` must be a cut, else the character spawns out of a clip it never plays.
- **A `play()` made after the animators of the cycle were advanced shows one cycle later**
  ([`docs/todo/skeletal-pose-misses-the-application-logic.md`](../../todo/skeletal-pose-misses-the-application-logic.md)).
- `Scenes::Component::NodeAnimation` shares the wrap of the time (base `wrapPlaybackTime()`), not the fade: its `play()` is
  still a cut (owner, 2026-12-29: not in this lot).
