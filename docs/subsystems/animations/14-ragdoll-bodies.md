## The bodies of a character that is left to fall: the file, the measure (owner decisions, 2026-12-30)

What a character is made of once the physics takes it. How it falls is the scene's: [`../scenes/33-ragdolls.md`](../scenes/33-ragdolls.md). The measure itself is the base's
(`Animation/RagdollRig.hpp`, its source-tree doc 54: capsule or box, what is left out, the traps); this page is what the engine adds.

Owner decision: the file gives the parts, their weights and how far they bend; the engine computes their sizes from the meshes, the file may correct one.

### The file

The key `Body` of the skeleton's description ([`11-feet-on-the-ground.md`](11-feet-on-the-ground.md) § The file), 24 parts at most, the pelvis among them.

```json
"Body": [
	{ "Joint": "Hips", "Mass": 11.2 },
	{ "Joint": "Spine1", "Mass": 16.3, "Swing": 20, "Twist": 15 },
	{ "Joint": "LeftArm", "Mass": 2.7, "Swing": 80, "Twist": 60, "Middle": [1, -0.6, 0.5] },
	{ "Joint": "LeftForeArm", "Mass": 1.6 },
	{ "Joint": "Sword_joint", "Mass": 1.2, "Swing": 8, "Twist": 8, "Held": true }
]
```

- `Mass`: beside the others, in any unit. The weight of the whole is the character's.
- `Swing`, `Twist`: how far it leans to any side, how far it turns about its length, in degrees. A knee and an elbow have none: they fold as `Fold` says in `Legs` and `Arms`.
- `Middle`, optional: where the limb points in the middle of its cone, in the character in its bind pose. Where it points there when absent: right for a neck, wrong for an arm that is spread.
- `Thickness`, `Length`, optional: what the measured size is multiplied by.
- `Held`, optional: a thing the character holds. A part only for one whose meshes follow that joint.
- No finger, no toe, not every vertebra: a part costs a body and a joint. What has no body keeps the pose it had.
- Refused with a trace that names the joint: an unknown key, a weight or a size that is not above 0, an angle out of range, a joint named twice, a part that does not hang from the pelvis.

### From the file to the bodies

1. `RagdollResource::load(description, meshes)` waits for the meshes, then measures them on a thread of the pool. One per MODEL, shared by its characters.
2. `SkeletalDataTrait::setRagdoll()` gives it to each of the meshes of the character, before one is drawn. A sword of its own mesh is given in the list: it falls with who holds it.
3. `Node::letFall()` finds it there. Without one, or while it is loading, the character keeps to its clips and the call answers false.

`SkeletalAnimator::partPlaces()` and `setPartPlaces()` go from the pose to the bodies in the world, and back. They take the root transform of the skin and the place of the mesh: the ONE place
where the space of the skeleton meets the world's. Refused for a scale that is not the same along the three axes.

⚠️ `Renderable::Abstract::sharedGeometry()` (2026-12-31) gives the geometry to who reads its vertices after the load, as `Resources::ResourceTrait::acquireLocalData()` wants it. Null for
anything but a mesh.

### Against Unreal Engine 5 and Unity

The *Physics Asset* and the *Ragdoll Wizard*: see the base's page. The masses of a human there and here come from P. de Leva (1996).
