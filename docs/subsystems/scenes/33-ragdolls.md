## Ragdolls: a character left to the physics (owner decisions, 2026-12-30)

Accepted by the owner on the screen, 2026-12-31, in the four scenes of the testbed's `ragdoll-debug`.

`Node::letFall(fall)`. The character falls from the pose and with the speed it has; from then on its bodies give its pose. Its bodies: [`../animations/14-ragdoll-bodies.md`](../animations/14-ragdoll-bodies.md).

```cpp
/* A death by the sword: the clip begins it, then the body gives up during the fall, 76 logic cycles later at most. Asked for once, when it dies. */
node.letFall({.clipCycles = 76});

/* It collapses at once. */
node.letFall({});

/* Killed by an explosion: thrown at once. */
node.letFall({.blast = Physics::Blast{.position = where, .radius = 6.0F, .impulse = 2000.0F}});
```

Owner decisions:

- **When**: "according to the blow". A blast throws it at once; a sword or a fire begins with the death clip, and the physics takes over DURING the fall, at a moment set for each clip. That
  moment is the application's, `RagdollFall::clipCycles`; the engine counts it, and ends it sooner in two cases: a blast strikes the character (it is thrown in that cycle), or a wall is in the way.
- **Against a wall the physics takes over sooner** (2026-12-31: "Physique plus tôt"): as soon as a limb is about to touch one, whatever moment the clip had set. The limb never enters the wall, and
  nothing jumps on the screen (§ A wall in the way of the clip).
- **At rest it sleeps**: it keeps its pose, what touches it or a blast wakes it. `Core/Physics/MaxRagdolls` (16) characters keep their bodies; beyond, those that have been lying the longest
  are frozen, never one that still falls. What sleeps on a frozen one keeps its place, for it is still seen there (owner, 2026-12-31); once that character leaves the scene, it falls
  (`Ragdoll::frozenBounds()`, [`../physics/02-physics-specific-rules.md`](../physics/02-physics-specific-rules.md) § The places solids leave).
- **A corpse does not stop the living**: `AbstractEntity::setPassedByCharacters()`, neither an obstacle, nor pushed, nor a ground for their feet.
- Not in this lot: a partial ragdoll (an arm struck while the character walks), getting up again.

### What it is made of

- One node per part, `Ragdoll-<creation number of the character>-<part>`, under the ROOT of the scene: bodies like any other for the solver, the boundaries, the rays, the console.
- A joint named `Body` on each, to the part it hangs from: a hinge for a knee and an elbow, a cone and a twist for the others, their angles counted from the straight limb
  (`Joint::Attachment::rest`).
- The parts that touch while the character stands go through each other (`Node::setPassingThrough()`): two thighs, a hand and a hip.
- The node of the character follows, on the ground under the pelvis. It is no obstacle any more, and its place in the octrees stays true: the corpse does not vanish when the spot where it died
  leaves the view.
- `Scenes::Ragdoll` belongs to that node: it goes with it, and its bodies with it.

### In the cycle

`Scene::evaluatePoses()`, after the physics step and the application's logic:

1. `RagdollKeeper::take()`: those that were asked for since the last cycle (`requestRagdoll()`, any thread).
2. `follow()`: reads where the bodies are, moves the node. A `Playing` or a `Starting` one looks at the pose of the last cycle.
3. The poses: `Visual::followRagdoll()` puts the pose of the bodies in place of the clips'. What sleeps costs nothing: no pose, no upload.
4. `start()`: a `Playing` one counts the cycle and looks for a wall; when its clip is over, or for a `Starting` one, the pose of THIS cycle is there: the bodies are made in it, and their speeds are
   what the clip did between the two poses, with the one of the character.

`Playing` (its clips lead it, `clipCycles`) → `Falling` → `Resting` ↔ `Falling`; `Frozen` for good. `Starting` replaces `Playing` when nothing is to be played, or when a blast ends the clip
(`RagdollKeeper::feelBlast()` → `Ragdoll::interrupt()`).

### A wall in the way of the clip (2026-12-31)

`Ragdoll::isEnteringWall()`, once a cycle as long as the clip leads. The shape of every part, the one its body will have, is put where the part is in the pose of the cycle, and where it will be in the
next one if it goes on as it does; the way its middle went between the two counts as well. `Scene::wallDepths()` tells how deep each is in a wall
([`27-ray-cast-through-the-physics-world.md`](27-ray-cast-through-the-physics-world.md)).

- **A wall** is what does not move and the ground, where they are too steep to stand on (more than 45°). What a body lies on is none: every death ends on the ground, a few centimetres in it.
- **A part that was clear** when the clip began ends it at the first touch, in this pose or in the next one.
- **A part that was in a wall already** (a guard's back foot, a sword: the living put theirs through walls every day) ends it only when its middle is about to go through: until then the contacts push
  it out on the near side, beyond on the far one. Once out, it counts as the others. Many clips begin by taking it out: a guard whose back foot was 3 cm in the wall plays 97 cycles of his fall.
- What the character holds counts as its limbs do.
- A rising step is a wall: a man who falls back on a stair is taken over when his foot enters the step behind him.

### ⚠️ What keeps it in one piece

- **A least inertia** (`LeastGyration`, a quarter of the radius of gyration of the whole, 12 cm for a man). A hand, a forearm about its length, turn under almost no effort: at the end of a chain,
  under the weight of a heap, the solver never finds the one that holds them. Thirty heaps of eight dead men (2026-12-31, the same thirty, 24 s each):
  with it 29 sleep, 26 of their 3944 joints more than 5° beyond their limits, the worst by 59°; without it 24 sleep, 150 of their 3264 joints, the worst by 123°. Unreal does the same
  (*inertia conditioning*), so does Jolt (`RagdollSettings::Stabilize()`).
- **A blast throws the WHOLE of it with one speed**, each part a quarter more or less than the others. A paw shows ten times the surface of a back for its weight: thrown alone, it left ten times
  faster than what it hangs from.
- **The speed a clip gives is bounded** (12 m/s, 20 rad/s): a clip that was cut moved a hand in no time.
- **The mesh never stretches**: a joint takes the orientation of its body, only the pelvis its place. A violent blow opens the joints of the BODIES for a few cycles (a fox thrown on a wall at
  13 m/s: up to 24 cm); it is not seen.

### ⚠️ Traps

- `letFall()` is for good, and is asked for once. It answers false, with the reason traced, for a character without described bodies: the clip then plays to its end.
- A character made of several meshes: each animator reads the same bodies. The one found first tells where they start.
- `letFall()` may be called from inside a contact or an octree walk: it only asks. The body is taken at the next `evaluatePoses()`.
- Awake, it pays its skinning and its acceleration structure like any character (item `skinned-instances-pay-their-acceleration-structure-every-frame`).
- The bodies are of the scene: a node of the character that is removed takes them away at once, a scene that is emptied as well.
- A body removed by something else freezes the others.
- ⚠️ The number of a part, in the name of its body too, is its place in the order of the JOINTS OF THE SKELETON, not in the order of the file that describes them: in the paladin 7 is the shield and 17 a
  foot, where the file has a right arm and the shield. `getPhysicsJoints()` tells what each hangs from. Read the wrong way round, a foot in a wall passed for a shield (2026-12-31).

### Known gaps

- **Under a heap a joint gives way before a contact does** (the order of the solver, [`../physics/24-joints.md`](../physics/24-joints.md)): in the heaps above, 0.7 % of the joints rest more than 5° beyond
  their limits: shield, sword, back, feet. A man alone on flat ground or on a stair: none. Thrown by an explosion: one joint, 7°, a sword in its hand.
- **What was through a wall before the clip stays through it**: a part whose middle is past the surface when the character dies, or a blast that throws at once a character whose limb was in a wall
  (owner, 2026-12-31: accepted with "Physique plus tôt"; folding the pose back would cover it, at the price of a jump on the screen).
- **What moves is no wall for a clip**: a door on its hinges, a crate, a car. Neither is a hillside under 45°. The contacts push the bodies out of them after the hand-over.
- **Between two poses only the middle of a part is followed**: the tip of a sword that sweeps through a thin panel within one cycle is not seen.
- **One heap in thirty takes its time to sleep**: 47 s instead of 9 to 14, a limb wedged between the pelvis and the back of another man. Tried on the same thirty heaps and NOT kept, for
  they change nothing beyond the noise (28 or 29 asleep): one name for every single-point contact of two round shapes; the impulse of the nearest contact of the step before, within
  2 cm, when its name is not found (what Jolt does).
- **Walls do not shelter from a blast** ([`../physics/25-blast.md`](../physics/25-blast.md)).
- **No command of the console** makes a character fall, or answers the state of one. `getNodePhysics()`, `getPhysicsJoints()` and `recordNodePhysics()` read its bodies by their names.
- **The living do not step over a body**: they walk through it, their feet on the ground below (owner decision). Unreal's pawns do the same with the *Ragdoll* profile.

### The three systems, and the cost (2026-12-31)

- macOS (Apple M6) and Windows (RTX 3500 Ada) give the bodies of Linux to the bit in `blast` and `player`, where no clip is drawn. In `deaths` each character ends in one of two ways, the same two on both; Linux
  gives one of them each time. The testbed draws the clip of a death by the sword with the C library's `rand()`, which would explain it; the clip was not traced.
- One awake character, median of a logic cycle: 280 to 318 µs of logic (its bodies in the physics step) and 45 µs of poses on the M6; 110 to 125 µs and 22 to 24 µs on an i7-13850HX. Asleep, eight add 0.1 ms or
  less to the cycle on the second. Not measured on Linux.
- Runs [`2026-12-31-apple-m6-ragdoll-validation-and-cost`](../../rundb/2026-12-31-apple-m6-ragdoll-validation-and-cost.md),
  [`2026-12-31-rtx-3500-ada-ragdoll-validation-and-cost`](../../rundb/2026-12-31-rtx-3500-ada-ragdoll-validation-and-cost.md). In the `heap` of Windows a joint comes to rest 45.6° beyond its limit at
  the first turn of every launch, another 60.7° at the third: swords, the gap named above (*Under a heap a joint gives way*).
- Against a wall, both systems (six turns each, 132 joints read at each): no limb past it, no joint beyond its limit. The bench gives the 83 stations of Linux to the bit on both. Runs
  [`2026-12-31-apple-m6-bench-83-stations-and-ragdoll-wall`](../../rundb/2026-12-31-apple-m6-bench-83-stations-and-ragdoll-wall.md),
  [`2026-12-31-rtx-3500-ada-bench-83-stations-and-ragdoll-wall`](../../rundb/2026-12-31-rtx-3500-ada-bench-83-stations-and-ragdoll-wall.md).

### Against Unreal Engine 5 and Unity

*Simulate Physics* on a skeletal mesh and its Physics Asset; the bodies of the *Ragdoll Wizard*. The same service. In Unreal the bodies follow the clip before the hand-over and go on with
its speed, as here; in Unity a script gives it to them. Better than both: the engine bounds how many keep their bodies, the sizes need no editor, and a clip gives way before a limb enters a wall: both begin from
the pose of the clip, whatever it goes through, and leave the test to the project. Below: no *Physical Animation* (motors that follow a clip) and no blend back to a clip, both kept for a later lot (item `ragdoll-partial-and-getting-up`).
