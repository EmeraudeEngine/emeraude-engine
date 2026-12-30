## The hands of a character on what they hold (owner decisions, 2026-12-30)

The hands of a skinned character go to a weapon it carries or to a thing of the world, over whatever its clips do. The correction is the base's (`Animation/HandPlacer.hpp`, its
source-tree doc 51: what it does, the palm, the limits, the traps); this page is what the engine adds.

Owner decisions: the GAME says when a hand holds and when it lets go, with a fade; out of reach, the hand lets go smoothly; the back does not help to reach.

### The file

The key `Arms` of the skeleton's description ([`11-feet-on-the-ground.md`](11-feet-on-the-ground.md) § The file), one arm a side at most.

```json
"Arms": [
	{ "Side": "Left", "Upper": "LeftArm", "Middle": "LeftForeArm", "End": "LeftHand", "Fingers": "LeftHandMiddle2", "ThumbSide": [0, 0, 1], "Fold": [0, 145], "Wrist": 75 }
]
```

- `Fingers`: a joint of the middle finger, or of the fingers together. The centre of the palm is half-way from the hand to it.
- `ThumbSide`, optional: where the thumb side of the hand is in the bind pose, in the character. Ahead when absent, as for arms that are spread, the palms down.
- `Fold`, optional, the elbow; `Wrist`, optional, the most the wrist bends. In degrees.
- Refused with a trace: a missing or unknown key, a limit out of range, a second arm on one side, an arm that carries a leg, fingers that do not hang from the hand, a thumb side along
  them.

### The orders

| Call, on `SkeletalAnimator` | Effect |
|---|---|
| `hold(side, grip, fade)` | the hand goes to the grip and stays on it. Once for a grip on a joint; at every cycle for a thing of the world that moves |
| `letGo(side, fade)` | the hand goes back to the clips |
| `arms()`, `handPlacer()` | the arms the file describes; what their hands do now |

- `HandGrip::jointName` empty is a place of the world, in metres. Else the frame is an offset from the joint, in metres: the SAME one as `Node::attachToJoint()` takes with
  `Constraint::FollowScale::Own`. The grip of a weapon is the offset of the weapon, then the place of the grip in the weapon.
- **A weapon held by one hand, the other one on it**: the weapon is attached to the hand that carries it, which has no order; the other hand has its grip on that same joint.
- **A weapon held by both**: it is attached to the chest (or to a joint of its own), and both hands have their grip on that joint. The way to give a blow with both hands over a clip
  made for one: the weapon goes its own way in front of the chest, in step with the clip, and the hands follow it. Attached to the hand of such a clip, the weapon goes where the other hand
  cannot: 0.36 to 1.00 m away, for an arm of 0.47 m.
- `hold()` answers false for a skeleton without that arm, and with an error traced for an unknown joint, a joint of the same arm, two hands that would each hold the other, or a frame that
  is not finite: nothing changes.
- **When**: with the feet and the gaze, after them, which move the shoulders (doc 02 § The moment of the pose).
- A character made of several skinned meshes gets the order on each of its animators.

### Reading it

`Visual.getAnimationState(entity, component)` gives `hands`, one per arm: `side`, `applied` (0 to 1), `holding` (false out of reach), `millimetresAway`, from the palm to its grip. Null
without `Arms` in the file.

### Verified on 2026-12-30 (Linux, RTX 3070 Ti, window-less, validation layer loaded, 0 `VUID-`)

Run [`2026-12-30-rtx-3070-ti-hands`](../../rundb/2026-12-30-rtx-3070-ti-hands.md), `animation-debug model=hands`.

- A sword that goes its own way in front of the chest, over the clip of a blow given with one hand: both hands hold it at every one of 780 cycles (13 s), and still with
  the sword 2 cm further away.
- A rifle on the chest: both hands take it, hold it 5.5 s, let it go 2.5 s, take it again.
- A lever of the world: the hand follows it, lets it go when it lies down out of reach, takes it back.

### Traps

- **A path that goes with a clip reads the time of the clip** (`player().body().layers().back().time`), never a counter of its own: the clip starts when its file is loaded, some cycles
  apart from one launch to the next, and a grip within reach at one moment of the clip is not at the next.
- **A hold is checked at every cycle, by the scene itself.** Read from the console, one cycle in three is seen: a hand that let go for one cycle at each blow was missed by 507 reads.

### Cost

`HandPlacer::place()` alone, both hands on a thing that moves: 2.4 µs per character and per cycle (median of 9 series of 200 000, 1.9 to 3.2; i9-14900K, GCC Release, other programs
running). 64 characters: 0.15 ms of a cycle of 16.7 ms. Nothing for a character whose hands hold nothing. A character of four meshes pays four times.

### Limits

- **The posture comes from the clip**: only the arms are moved. A new family of things to hold (a rifle, a weapon of two hands, a heavy load) wants a clip of its own, for the shoulders,
  the back and the legs; the things of one family share it, the hands go to the grips of each. As in Unreal Engine 5 and Unity, where the correction is laid over a pose made for the family.
- The fingers do not close on what is held: they keep the pose of the clip.
- The back does not lean to reach further, the shoulder blade does not move.
- Nothing is taken by itself: the application says what, and where on it.
