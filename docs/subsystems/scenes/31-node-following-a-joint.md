## A node that follows a joint (2026-12-30)

`Node::attachToJoint()` / `detachFromJoint()`: a `Constraint::Follow` of one target, exact, named "Joint" ([`32-constraints-between-nodes.md`](32-constraints-between-nodes.md)). What a character holds or wears — a sword, a lantern, a hat
— is an ordinary node of the scene which takes its place from a joint. It carries anything a node can: visuals, lights, sounds, a
collision shape, other nodes.

Until that day an object under a joint in a file was dropped at import without a line in the log, and no joint could be read.

### Use

```cpp
sword->attachToJoint(knight, "mixamorig:RightHand", offset);   // knight: any entity whose visual is skinned
sword->attachToJoint(squire, "mixamorig:LeftHand", offset);    // from one to the other, no detach needed
sword->detachFromJoint();                                      // it falls with the speed of the hand
```

- **The node and the body need nothing in common in the scene graph.** The node keeps its parent; its local frame is computed
  so that its place in the world is the one of the joint.
- **`Constraint::FollowScale::Own`** (default): the node keeps its size and the offset is in metres. A Mixamo skeleton is in centimetres: with the scale of the
  joint, a sword of one metre would be a centimetre long. **`Constraint::FollowScale::Target`**: what a file holds under a joint, authored in its unit.
- **While it is held** the node is neither moved by the physics nor solid. `setCollidable(true)` after the attachment makes it
  solid: it then pushes what it touches.
- **Let go**, it stays where the joint would have taken it in this cycle and keeps the velocity the joint gave it, at its centre of mass
  (`Base::Math::motionBetween()`). With a mass and a collision shape it falls and rolls; without them it stays there, its velocity kept for
  the application that gives it a body. An object that hangs from what the body hangs from (the file of the character)
  goes under the root, else it would go on following the character.
- **The body destroyed**, its followers are let go at the next cycle, in the same way.
- **Refused**, with an error and nothing changed: the root node, no body, no name, an unknown joint, an offset that is not
  finite, a body whose place depends on the node (itself, its child, or a cycle a → b → a).
- **A mesh still loading**: the node waits where it is. A joint it turns out not to have is reported once.

### When: with the pose of the same cycle

`Scene::evaluatePoses()` (animations doc 02 § *The moment of the pose*) has two phases: every pose first, then `Constraint::Solver::solve()`
puts the followers in place. What a node hangs from goes before it: the lamp on the helmet of a rider after the helmet, itself after the rider
on his saddle. The walk uses an explicit stack, never the call stack.

⚠️ **The sword may not trail the hand by a frame**: that is why the pose is published in the render state slot of its cycle, with the frames of the
nodes ([`12-frame-synchronization-double-buffering-contract.md`](12-frame-synchronization-double-buffering-contract.md)).

### At import

`SceneData::jointNodes` (node → skeleton, joint) replaces the set of the joints' nodes: the loaders keep what hangs from a joint, and
`SceneDataConsumer` makes it a node that follows. A joint gives no node of its own, unless it carries a mesh; an object with its own clip gets a holder `<name>-Joint`
that follows, and keeps its clip under it. In static mode nothing can follow: a warning names the objects that stay at the rest pose.

### Measured (RTX 3070 Ti, Release, 2026-12-30)

`animation-debug model=held-objects`: a column of three bones with objects under them (the same file in glTF and FBX), and a cube two paladins drop
from the tip of their sword and take again in turn.

- The objects follow their bone within 0.5 mm of the positions Blender computes for the same frames, scales kept, in both formats.
- The cube leaves at −1.02 m/s, the speed of the hand, falls, rests on the ground, is taken again by the other paladin.
- A chain of two attachments: 0 gap at every cycle. 0 validation message, 0 error.

### Known gaps

- ⚠️ **What is let go inside the shape of who held it is pushed out** (about 0.65 m/s): no pair of bodies can be told to ignore
  each other. Unreal has `IgnoreActorWhenMoving()`, Unity `Physics.IgnoreCollision()`: below both on this point.
- A skinned object with a skeleton of its own, held under the joint of another (a bow that bends): it does not follow.
- FBX: a bone that no skin cluster names is not a joint; an object under it follows the nearest cluster above, at rest
  between the two. The FBX loader imports neither lights nor node animations.
- An empty node (a "socket" of the file) with nothing under it is not created: the application attaches by joint and offset.

### Against Unreal Engine 5 and Unity

`AttachToComponent()` to a socket, a child of the bone's Transform: the same use. Equal on the moment (the pose of the same frame) and
on the import. Better on one point: what is let go keeps the speed of the hand by itself, where both leave it to the game.
