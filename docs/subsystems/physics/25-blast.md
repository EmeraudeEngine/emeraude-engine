## A blast: the bodies an explosion throws (2026-12-31)

`Physics::Blast` and `Scene::applyBlast(blast)`. Every body the physics moves within its radius is thrown away from it, awake or asleep; the answer is how many. The characters are left to
the application, which knows whether they die of it: a dead one is thrown as a whole ([`../scenes/33-ragdolls.md`](../scenes/33-ragdolls.md)).

```cpp
scene.applyBlast({.position = where, .radius = 6.0F, .impulse = 2000.0F});
```

- **By the surface it shows**: `impulse` is what one square metre facing the blast receives at its centre, in newton seconds. A door flies, a cannon ball does not. The surface is the one of
  the shape's box, seen from the blast.
- **It decreases in proportion to the distance**, to nothing at `radius`.
- **`fastest`** (12 m/s): a light body goes with the wind of the blast, never faster than it.
- At the centre of mass: a blast alone makes nothing spin. What it is joined to, or lies on, does.
- **Thread**: the scene's logic, outside the physics step, as `Scene::castRay()`. A blast that means nothing (not finite, a null radius) is refused with its reason.

### Known gap

**A wall does not shelter from it.** Unreal's *Apply Radial Damage* asks for a free line to the body; its radial force does not, nor does Unity's `AddExplosionForce()`. A `castRay()` per body
would close it.

### Against Unreal Engine 5 and Unity

`URadialForceComponent::FireImpulse()` and `Rigidbody.AddExplosionForce()` give every body the same impulse whatever its size: a pebble and a crate need two strengths. Here one strength
does for both.
