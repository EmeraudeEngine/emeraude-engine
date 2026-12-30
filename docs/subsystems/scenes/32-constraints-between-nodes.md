## Constraints between nodes (2026-12-30)

`Scenes/Constraint/`, `Node::constrain()` / `releaseConstraint()`. A turret aims at what moves, a weapon goes from a hand to the other, a camera follows a car, a gear turns the
next one: the node takes its place, or a part of it, from other things of the scene. A node that follows a joint ([`31-node-following-a-joint.md`](31-node-following-a-joint.md)) is one
case of it.

### Use

```cpp
using namespace EmEn::Scenes;

/* A camera behind a car: 0.15 s of lag, the horizon level. */
eye->constrain(std::make_unique< Constraint::Follow >(
	"Behind",
	std::vector< Constraint::Target >{Constraint::Target{car, CartesianFrame< float >{Vector< 3, float >{0.0F, 1.8F, 5.0F}}}},
	Constraint::FollowSettings{.paces = {.position = {.lag = 0.15F}}, .levelled = true}
));

/* From a hand to the other in 0.35 s. */
sword->constraint("Hands")->goToTarget(1, 0.35F);
```

| Kind | What it gives | Settings |
|---|---|---|
| `Constraint::Follow` | the position and the orientation of its targets, each with its offset | a pace (lag, highest speed) for each of the two; the axes of the WORLD it follows; `turning`; `levelled` (the heading of the target alone); `FollowScale` |
| `Constraint::Aim` | the orientation, toward its targets | the axis pointed, the top; a range and a pace for the turn and for the lift; `AimRest::Own` (the angles count from the orientation the node has of its own) or `Level` (upright in the world) |
| `Constraint::CopyAngle` | the angle about one of its own axes, from the angle of another entity in ITS parent | the axis read, the ratio, the offset, a range, a pace. The turns are counted |

- **A node owns up to 4 constraints**, applied in their order: each one takes the place the one before gives. The camera above follows, then aims. One with the name of another
  takes its place in the list.
- **Up to 4 targets**: an entity, or a joint of a skinned one, with an offset in metres and a weight. Only the shares of the weights count.
- **A weight of 0 is the place the node has without the constraint**, 1 (default) the whole of it. `setWeight()`, `setTargetWeight()` and `goToTarget()` go there in a given time.
- **Exact by default** (owner, 2026-12-30): a pace of 0 is there at once, to the bit. Out of its ranges it stops at the edge.
- **The own place of the node stays reachable**: whoever moves the node meanwhile, the application or an animation, moves that one. A mount that aims can be carried by an animation.
- **What moves the node** (a `Follow` on one axis at least) takes it from the physics, and from the collisions until `setCollidable(true)`: let go, it keeps the speed it had, as a sword
  let go by a hand does. An `Aim` or a `CopyAngle` alone leaves the physics its node.
- **All the targets destroyed**: the constraint is released at the next cycle. One of them unknown for a while (a mesh still loading): the node waits where it is.

### Refused, nothing changed, the reason traced

A cycle (owner, 2026-12-30: "refuser en les nommant"): the error gives the chain of the objects, `'a' > 'b' > 'a'`. The root node; an entity of another scene; a joint the
skeleton has not; a fifth constraint; settings out of their domain (not finite, a range out of order, a negative time).

### When, and in what order

`Scene::evaluatePoses()`: every pose first, then `Constraint::Solver::solve()`, in the same cycle as what it depends on. A target and its parents go before what refers to them, on an
explicit stack; since a cycle is refused there is always such an order. A scene without a constraint pays an empty list.

### The console

`getConstraints(entity)`: their kind, weight, targets, and what is their own (the angles of an aim, how far it is from its target, whether this one is out of reach).
`setConstraintWeight(entity, constraint, weight, seconds)`.

### ⚠️ Traps

- **A turret is TWO nodes**: a mount whose lift is held at 0, a barrel under it whose turn is held at 0. One node does both at once, and a turret then tilts whole.
- **The local scale of the node is kept** with `FollowScale::Own`. Before 2026-12-30 `attachToJoint()` kept the scale it had in the WORLD at that moment: the same, unless its parent is scaled.
- **A copied angle is read in the parent of the source**: a gear on a ship that turns does not turn with it.
- **A copied angle counts from where the source IS when the constraint is set**, and `Node::constrain()` places a node at once. In a train of gears, the offset of one is not handed on
  to the next: each gear whose tooth must meet a gap takes its own half tooth, `180 / teeth` degrees. Without it the teeth of the third gear went 63 mm into those of the second
  (seen by the owner, 2026-12-30: the ratios measured were right all the same, a ratio says nothing of a phase).
- **A node is not a joint**: what turns a head is `SkeletalAnimator::lookAt()`, what puts a hand somewhere is `SkeletalAnimator::hold()` (animations docs 12 and 13).

### Verified on 2026-12-30 (Linux, RTX 3070 Ti, window-less, validation layer loaded, 0 `VUID-`)

Run [`2026-12-30-rtx-3070-ti-constraints-between-nodes`](../../rundb/2026-12-30-rtx-3070-ti-constraints-between-nodes.md), on the downstream testbed's `constraint-debug`. The four
scenes ran on macOS and Windows too, looked at, nothing measured: run [`2026-12-30-multi-constraints-between-nodes`](../../rundb/2026-12-30-multi-constraints-between-nodes.md).

- A turret without limits: 0.0000° from its target over a whole turn round it. The one with limits stops at 70.00°, goes at 50.00° a second at most, and has its target back as
  soon as this one is within its range.
- A camera with a lag of 0.15 s: within 0.0015 mm of the law computed apart; its horizon level to the last digit.
- Gears: ratios of -2.00000 and 1.33333, their teeth never cross over 1200 cycles. A steering wheel that makes two turns: the wheels stop at 35.00°.
- A sword that goes from a hand to the other: 9 mm and 0.8° at most during the pass.
- What followed a joint before (a cube that is let go and taken again, two swords, a rifle, a lever): the same places to the bit.

### Known gaps

- The car of the testbed keeps its own chase camera, written by hand: its target point is in a LEVEL frame of the chassis, an `Aim` reads the axes of the entity itself.
  A node between the two, that follows the chassis `levelled`, gives the same thing; not done, nobody asked for it.
- `recordNodePhysics()` reads the nodes of the first level alone: to record a barrel, a node that follows it.

### Against Unreal Engine 5 and Unity

Unity: *Aim*, *Look At*, *Parent*, *Position*, *Rotation* and *Scale Constraint*, components of a GameObject. Equal on what they give; above on the ranges, the paces, the turns counted, the
cycles (Unity reads the place of the frame before without a word). Unreal Engine 5: an attachment has one target, the lag is the *Spring Arm*'s, the rest is Control Rig on bones or written
by the game; a loop of attachments is refused too. Below Unity: the scale of several targets is not mixed, it is the one of the first that counts.
