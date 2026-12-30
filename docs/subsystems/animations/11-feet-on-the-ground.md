## The feet of a character on the ground, and the file that describes its skeleton (owner decisions, 2026-12-30)

A clip knows nothing of the world: on a slope or a stair a foot floats and the other sinks. The pose of the clips is corrected before the
skinning matrices are computed. The correction itself is the base's (`Animation/FootPlacer.hpp`, its source-tree doc 48: what a foot does,
the traps, the limits); this page is what the engine adds.

### The file: what the joints are

`Animations::SkeletonDescriptionResource`, data store `Skeletons`, one JSON file per skeleton, shared by every character of that skeleton and
edited without a build. The equivalent of Unreal Engine 5's IK Rig and of Unity's Avatar.

```json
{
	"Pelvis": "Hips",
	"Legs": [
		{ "Side": "Left", "Upper": "LeftThigh", "Middle": "LeftShin", "End": "LeftFoot", "Toe": "LeftToeBase", "Fold": [0, 150] },
		{ "Side": "Right", "Upper": "RightThigh", "Middle": "RightShin", "End": "RightFoot", "Toe": "RightToeBase", "Fold": [0, 150] }
	]
}
```

- `Gaze`, how the head turns: [`12-gaze.md`](12-gaze.md). Optional.
- `Arms`, the arms and their hands: [`13-hands.md`](13-hands.md). Optional.
- `Toe` is optional: without it the leg stands on its `End`. `Fold`, in degrees, is optional too (0 to 180). Eight legs at most.
- The gaits are read on the first leg of each side: for a quadruped, put first the pair whose clips agree.
- **It bounds the correction, never the clip**: a clip that goes beyond a limit is left as it was authored.
- **Refused with a trace**: an unknown key, a missing name, an absurd fold (the file alone); a joint the skeleton does not have, or a leg whose
  joints do not hang from one another (`rigFor()`, which knows the skeleton, and names the joint).
- ⚠️ The names are declared, never guessed: `LeftLeg` is the shin of a Mixamo skeleton and the thigh of a Soma one.

### From the file to the feet

1. `description->rigFor(skeleton)` finds the joints; `SkeletalDataTrait::setSkeletonRig()` gives them to every character of a renderable.
2. `Component::Visual` gives them to the animator it creates. Without a rig nothing changes: `SkeletalAnimator::update(dt)`, as before.
3. With one, `Scene::evaluatePoses()` (doc 02 § The moment of the pose: the body is where it will be drawn) calls
   `SkeletalAnimator::update(dt, body, ground)`: the place of the mesh and whether the body stands, then a `GroundFinderInterface`.
4. The ground is the scene's: `Scene::groundUnder()` (scenes doc 27). **Every solid object is ground, except the characters** (owner, 2026-12-30).
   The character is the entity, or the one with a character controller above it.

- `SkeletalAnimator::setFootPlacement(amount)`: 0 leaves the feet to the clip, 1 is the default. For a body that no longer stands on its feet: a
  corpse, a swimmer. In the air (`isGrounded()` false) it is released by itself. Both fade over 0.15 s.
- ⚠️ A character made of several skinned meshes has one animator per mesh: each one looks for the ground and finds the same.
- ⚠️ A body whose scale is not the same along its three axes keeps the pose of its clips.

### Reading it

`Visual.getAnimationState(entity, component)` gives `feet`: `applied` (0 to 1), `bodyShift` (metres, upward), `held` (one per leg, in the order of
the file); null without a file.

### Cost

Measured on 2026-12-30 (run [`2026-12-30-rtx-3070-ti-feet-on-the-ground-cost`](../../rundb/2026-12-30-rtx-3070-ti-feet-on-the-ground-cost.md),
i9-14900K, Release, the logic thread): **64 characters of one mesh, 0.65 to 0.67 ms per cycle, 0.07 without the feet**, that is about 10 µs per
character. Most of it is the search of the ground: 1.3 µs per place, 8.4 with one `castRay()` per place.

- The four meshes of the paladin look for the same ground: 27 to 29 µs per cycle, about 20 of which sharing would save. Not done.
- No distance beyond which the correction stops.

### Limits

- Of the arms nothing is read yet: their key is refused until the step that uses it
  ([`inverse-kinematics`](../../todo/inverse-kinematics.md)).
- Going up a stair, the toe that swings may cross the front of a step for a moment (base doc 48).
