## Joints: two bodies the physics holds together (2026-12-30)

`Physics/Joint/`, `Node::join()` / `releasePhysicsJoint()`. A door on its hinges, a chain and its lamp, a trailer behind a car, a lift on its rail. Both stay bodies of their own: they
weigh, they collide, they fall asleep. What gives a node its PLACE from another one (a weapon in a hand, a camera behind a car) is a constraint between nodes, not a joint
([`../scenes/32-constraints-between-nodes.md`](../scenes/32-constraints-between-nodes.md)).

### Use

```cpp
using namespace EmEn::Physics;

/* A door: its hinge on its left side, a quarter of a turn to each side, 6 N.m to turn it. */
door->join(std::make_unique< Joint::Hinge >(
	"Hinge",
	Joint::Attachment{.anchor = {-0.5F, 0.0F, 0.0F}, .axis = {0.0F, 1.0F, 0.0F}},
	Joint::Hinge::Settings{.limits = Joint::Hinge::Limits{.least = Radian(-90.0F), .most = Radian(90.0F)}, .friction = 6.0F}
), post);

/* It opens by itself. */
door->physicsJoint("Hinge")->as< Joint::Hinge >()->setMotor({.speed = 2.0F, .force = 60.0F, .goal = Radian(80.0F)});
```

| Kind | What it lets the node do | Settings |
|---|---|---|
| `Joint::Hinge` | turn about the axis | limits, spring, friction, motor: radians, newton metres. Its turns are counted |
| `Joint::Slider` | slide along the axis, without turning | the same: metres, newtons |
| `Joint::Ball` | turn about the point | a cone about the axis, a range of twist, friction, a spring to an orientation |
| `Joint::Fixed` | nothing | none. For what breaks: two things that never come apart are better made of one body |

- **The node owns it** (owner, 2026-12-30), by a name, up to `PhysicsJointSet::MaxJoints` (8); as many others as wanted may be joined TO a node. One with the name of another takes its place.
- **It is made where the two are**: there its angle, or its length, is 0. The point and the axis are given along the axes of the node, in metres; its scale is not read.
- **The other side** is a node, a static entity, or nothing: the world. At least one of the two is a body the physics moves. The other may be moved by something else, an animation, a
  character: the joint follows it with its velocity, and wakes up what hangs from it.
- **Where its angles are 0**: `Attachment::rest` (2026-12-31), the orientation of the node seen from what it is joined to. The node is not turned: a shoulder is joined with the arm raised, its
  cone counted from the arm that hangs. Without it, the orientation it has when it is joined.
- **Two joined bodies do not collide with each other** (owner, 2026-12-30), as in Unity; `Attachment::isColliding` puts it back. It holds for the contacts, the continuous collision and the wheels.
- **Two bodies no joint holds** go through each other when `Node::setPassingThrough(other, true)` says so (2026-12-31): two thighs of one body. Kept with the joints of the node, forgotten when
  one of the two is gone. Unity: `Physics.IgnoreCollision()`.
- **Every setting can change while it holds**: the bodies wake up. `settings()`, `value()`, `force()`, `torque()` read it.
- **It gives way** above `Attachment::breaking`, a force or a torque: it is gone at the end of the step, then the node notifies `PhysicsJointBroken` with its name. What counts is what holds
  the bodies together, limits included; a spring, a motor and friction do not.
- **One of the two is gone**: the joint goes with it, and the other one wakes up.

### From the console

`getPhysicsJoints(entity)`: the joints the node owns, what each is joined to (`with`, null for the world), whether it holds or waits for a body (`holding`), the load of the last step,
its angle or its distance, its limits and its motor.
`setPhysicsJointMotor(entity, joint, speed, force[, goal])`: degrees and newton metres for a hinge, metres and newtons for a slider; a force of 0 takes the motor away. A ball and a fixed
joint have none and say so (`Joint::Abstract::onAxis()` is null). Read on `physics-joint-debug` (2026-12-30): a door of 20 kg on one hinge bears 196.1 N and 98.07 N.m, its weight and
half its width; sent to 90° at 45°/s it was at 40.0° 0.9 s later. Unreal: the angular and linear drives of a constraint instance. Unity: `HingeJoint.motor`, the drives of a
Configurable Joint.

### Refused, nothing changed, the reason traced

The root node; an entity of another scene; two things the physics moves neither of; a node and one it hangs from in the scene graph (it would be moved twice); a ninth joint; settings
that mean nothing (not finite, limits the wrong way round, a null axis, a cone above half a turn).

### In the step

`PhysicsJointStep` (scene side), `SoftStepSolver::JointLink` (solver side), the maths in emeraude-base (`Math/Joints/`, its source-tree doc 53).

1. `begin()`, once the bodies are listed: the joints that lost a side are let go; a changed setting, or a support that moves, wakes the bodies.
2. `spreadWaking()`, after the pairs: what is woken wakes what is joined to it, down the whole chain.
3. `prepare()`: one link per joint of which a body is awake. A side the solver does not move is a support: an infinite mass at the point of the joint, which goes from where it was at the previous step to where it is now.
4. In each sub-step the joints go BEFORE the contacts, warm start and solve: what cannot satisfy both opens the joint, it never pushes a body through a wall. Twice as stiff as the
   contacts (60 Hz under the same cap, damping 2): Box2D v3's values.
5. The islands: a joint links its two bodies as a contact does. A motor that runs, or a support that moves, keeps its island awake.

The order is the one of the creation numbers of the nodes, then the one in which their joints were made: the same on every machine. A scene without a joint pays an empty list, and its
bodies move to the bit as before.

### Known gaps

- **A character is not kept apart** from what is joined to it: its own collide and slide does not read the joints.
- **No joint keeps two points at a distance** (a rope that goes slack, a rod): a chain does it. Unity's Spring Joint and Unreal's linear limits do; the owner's first lot (2026-12-30) is
  hinge, slider, ball, fixed.
- **A ball joint has one cone**, not two swings with their own limit as Unreal's Physics Constraint.
- **The cost of a joint is not measured** on a machine at rest.
- **A body with no collision shape is no body**: a joint waits, without an error, until one of its two sides is one (`PhysicsJointSet::Held::isHolding`).

### ⚠️ Traps

- **A chain is solved one joint after the other**: a light link that bears a heavy body stretches. See § Verified for how much.
- **The point of a joint is no lever for free**: a door 2 m high on ONE hinge is held as well as on two; the hinge holds its axis.

- **A support has already moved when the step begins**: an animation, a character, a trolley moves the node before the physics. The solver must take it from its PREVIOUS place and carry it to
  the present one (`PhysicsJointStep::Active::supportStart`). Taken from its present place, what hangs from it ran one cycle ahead: 15.8 mm at 0.94 m/s, measured on 2026-12-30.
- **What gave way is told by the joint itself, never by its name**: two joints may give way in one step, and the handler of the first may hang the second again under the same name. The
  new one must stay (`Node::breakPhysicsJoint()`).

### Verified

Run [`2026-12-30-rtx-3070-ti-physics-joints`](../../rundb/2026-12-30-rtx-3070-ti-physics-joints.md) (Linux). macOS and Windows give the same
physics to the bit, on the 73 stations of the bench: run [`2026-12-30-multi-physics-joints`](../../rundb/2026-12-30-multi-physics-joints.md). Not run: a Debug application, AMD. The stations
of the testbed's physics bench, each against its computed answer:

| What | Measured |
|---|---|
| Pendulum of 4 m, let go at 20° | 4.0444 s for 4.0442, over 6 periods; its swing keeps 1.368 m of 1.3681, its length 4.0001 m |
| Chain of ten links of 1 kg, 2.2 m, a load of 1 / 10 / 100 kg pushed at 1 m/s | stretches by 8.5 / 21.9 / 229 mm at most |
| Door thrown against its limit of 45° | stops at 45.0°, falls asleep there |
| Arm held by its motor; the same with too weak a one | 0.002° of sag; it falls |
| Bar driven at 2 rad/s; plate on a spring; lift to 2 m | 2.000 rad/s; 1.7521 m for 1.7516; 1.9991 m |
| Joint that breaks above a load, with less and with more than it | holds; gives way, told once by its name |
| What hangs from a node the scene moves at 0.93 m/s | 0.25 mm from it |
| The 61 stations without a joint, before and after | the same to the bit over 1800 cycles |

A chain bears about ten times the weight of one of its links without a visible stretch; beyond, give its links more mass, or make it shorter.
