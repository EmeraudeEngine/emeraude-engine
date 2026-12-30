## Clips over a part of the body (2026-12-29)

A character does two things at once: its legs run, its torso strikes. `SkeletalAnimator` plays the clips of the whole BODY
([`08-skeletal-cross-fade.md`](08-skeletal-cross-fade.md)) and, over it, up to `MaxOverlays` = 3 OVERLAYS, each on a joint and
everything under it. An overlay REPLACES what its joints were doing, or ADDS to it (`OverlayMode`).

```cpp
animator->setOverlay(0, "Spine1", 3);                                               // once: a third, two thirds, then all of it
animator->play("run", PlaybackWrap::Loop, 0.2F);                                    // the body
animator->playOverlay(0, "strike_1", PlaybackWrap::Once, {.fadeSeconds = 0.1F, .returnSeconds = 0.2F}); // comes in 0.1 s, its return ends with the clip
animator->playOverlay(0, "guard", PlaybackWrap::Loop, {.fadeSeconds = 0.2F});       // stays until releaseOverlay(0, 0.2F)

animator->setOverlay(1, "Spine1", 3, OverlayRotation::Parent, OverlayMode::Add);    // once: this one adds
animator->playOverlay(1, "hit_1", PlaybackWrap::Once, {.fadeSeconds = 0.1F, .returnSeconds = 0.2F, .amount = 0.4F}); // two fifths of a blow, over the run or the guard
```

The algorithm, its guarantees and its cost: base `docs/subsystems/source-tree/44-animation-overlays.md` (`JointMask`,
`LayeredClipPlayer`).

### Contract

- **`setOverlay()` needs the skeleton**, and `setSkeleton()` drops the overlays: their joints were those of the former one. It
  refuses, with an error, an unknown joint or overlay.
- **The rotations are the choice of each overlay** (owner, 2026-12-29). `OverlayRotation::Model` (default): the torso keeps the
  orientation of its clip, a blow lands where it was animated. `OverlayRotation::Parent`: it turns with the hips, for a reaction
  whose clip turns its own hips far. Measured on the revenant: `hit_2` turns its hips by up to 86°, `strike_1` by 46°.
- **An overlay that adds** (owner, 2026-12-29: a mode of the overlay, not a property of the clip) adds what its clip did since a pose
  of reference: its first frame, or another instant, of any clip (`OverlayOptions::reference`). Any clip serves both ways, without a copy.
  `amount` says how much of it is seen: a blow shakes as far as it hurt. It goes after the overlays that replace, which would cover
  it. How the differences are made and mixed: base doc 44 § An overlay that adds.
- **`play()`, `isPlaying()`, `isFading()`, `setSpeed()`, `activeClipName()` speak of the BODY alone.** The end of a clip played
  on an overlay is `isOverlayPlaying(overlay)`, false as soon as it gives its joints back.
- `pause()` freezes the overlays, `stop()` drops them, `evaluate(t)` (timeline mode) ignores them.
- `player()` gives the whole state: the body, each overlay, their weights. A copy of it is a complete saved state.
- Several animators of one character (one per mesh) receive the same calls in the same cycle, as for the body.

### Against Unreal Engine 5 and Unity

Equal to Unreal's *Layered blend per bone* on what this does: a blend depth down the branch, the rotation blend in mesh space
or not, a montage whose blend-out ends with it. Better than a Unity layer on two points: an `AvatarMask` takes a joint or leaves
it, with no transition, and its layers mix the rotations relative to the parent only.

**Additive clips**: equal to Unreal's *Apply Additive* and *Apply Mesh Space Additive* (local or mesh space, a reference frame of
the clip or of another one, an alpha) and to Unity's additive layers and `SetAdditiveReferencePose()`. Unreal decides it in the
asset, once for every use; here a clip is played either way.

**Below both** on: a mask is one branch, where Unreal takes several with a weight per bone.

### Driving it from the console and the MCP server

`Visual.listJoints(entity, component)`; `setOverlay(…, overlay, joint, transition = 1, rotation = "Model", mode = "Replace")`;
`playOverlay(…, overlay, clip, wrap = "Once", fade = 0.1, return = 0.2, amount = 1, reference = "", referenceTime = 0)`;
`releaseOverlay(…, overlay, fade = 0.2)`; `getAnimationState` shows each overlay that has joints in `overlays`: its mode, its weight, whether it plays, its clips.

### ⚠️ Traps

- **Do not compare two copies side by side to judge an orientation.** At 1.4 m from the camera, two characters 0.8 m apart are
  seen 40° apart: the torso looked over-turned and was right. Same character, same place, same instant of the clip: full body
  against overlay.
- **A `Once` clip still covers the joints while it returns.** A test that starts the next one too early sees the end of the
  former over it (`strike_1`, 9 s at a fifth of the speed).
- An overlay keeps the legs of the body, whatever they do: a clip made with a step into the blow is better played whole by a
  character that stands still. That choice is the actor's.
