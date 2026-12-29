## Clips over a part of the body (2026-12-29)

A character does two things at once: its legs run, its torso strikes. `SkeletalAnimator` plays the clips of the whole BODY
([`08-skeletal-cross-fade.md`](08-skeletal-cross-fade.md)) and, over it, up to `MaxOverlays` = 3 OVERLAYS, each on a joint and
everything under it.

```cpp
animator->setOverlay(0, "Spine1", 3);                                               // once: a third, two thirds, then all of it
animator->play("run", PlaybackWrap::Loop, 0.2F);                                    // the body
animator->playOverlay(0, "strike_1", PlaybackWrap::Once, 0.1F, 0.2F);               // comes in 0.1 s, its return ends with the clip
animator->playOverlay(1, "guard", PlaybackWrap::Loop, 0.2F, 0.0F);                  // stays until releaseOverlay(1, 0.2F)
```

The algorithm, its guarantees and its cost: base `docs/subsystems/source-tree/44-animation-overlays.md` (`JointMask`,
`LayeredClipPlayer`).

### Contract

- **`setOverlay()` needs the skeleton**, and `setSkeleton()` drops the overlays: their joints were those of the former one. It
  refuses, with an error, an unknown joint or overlay.
- **The rotations are the choice of each overlay** (owner, 2026-12-29). `OverlayRotation::Model` (default): the torso keeps the
  orientation of its clip, a blow lands where it was animated. `OverlayRotation::Parent`: it turns with the hips, for a reaction
  whose clip turns its own hips far. Measured on the revenant: `hit_2` turns its hips by up to 86°, `strike_1` by 46°.
- **`play()`, `isPlaying()`, `isFading()`, `setSpeed()`, `activeClipName()` speak of the BODY alone.** The end of a clip played
  on an overlay is `isOverlayPlaying(overlay)`, false as soon as it gives its joints back.
- `pause()` freezes the overlays, `stop()` drops them, `evaluate(t)` (timeline mode) ignores them.
- `player()` gives the whole state: the body, each overlay, their weights. A copy of it is a complete saved state.
- Several animators of one character (one per mesh) receive the same calls in the same cycle, as for the body.

### Against Unreal Engine 5 and Unity

Equal to Unreal's *Layered blend per bone* on what this does: a blend depth down the branch, the rotation blend in mesh space
or not, a montage whose blend-out ends with it. Better than a Unity layer on two points: an `AvatarMask` takes a joint or leaves
it, with no transition, and its layers mix the rotations relative to the parent only. **Below both** on: additive clips and blend
spaces ([`docs/todo/skeletal-animation-blending.md`](../../todo/skeletal-animation-blending.md)); a mask is one branch, where Unreal
takes several with a weight per bone.

### Driving it from the console and the MCP server

`Visual.listJoints(entity, component)`; `setOverlay(…, overlay, joint, transition = 1, rotation = "Model")`; `playOverlay(…,
overlay, clip, wrap = "Once", fade = 0.1, return = 0.2)`; `releaseOverlay(…, overlay, fade = 0.2)`; `getAnimationState` shows each
overlay that has joints in `overlays`: its weight, whether it plays, its clips.

### ⚠️ Traps

- **Do not compare two copies side by side to judge an orientation.** At 1.4 m from the camera, two characters 0.8 m apart are
  seen 40° apart: the torso looked over-turned and was right. Same character, same place, same instant of the clip: full body
  against overlay.
- **A `Once` clip still covers the joints while it returns.** A test that starts the next one too early sees the end of the
  former over it (`strike_1`, 9 s at a fifth of the speed).
- An overlay keeps the legs of the body, whatever they do: a clip made with a step into the blow is better played whole by a
  character that stands still. That choice is the actor's.
