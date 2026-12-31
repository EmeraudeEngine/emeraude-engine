## A ray through the physics world — `Scene::castRay()` (2026-11-22)

`Scene::castRay(origin, direction, maxDistance, ignored)` returns what a ray meets FIRST in the scene's physics
world, as a `Scene::RayHit` — the entity (null for the ground), the point, the surface's normal toward the origin, the
distance — or nothing. Asked for a direct-hit weapon of projet-alpha (a laser); it is a line of sight as well.

Owner decision (2026-11-22): the ray is the ENGINE's, on the physics world — not a test a game writes against its
own actors (a shot would then go through the walls and the ground).

### What it meets

The same shapes the bodies collide with, and nothing else:

| | How |
|---|---|
| the ground (`GroundLevelInterface::visitTriangles()`) | its triangles, met from ABOVE only, as for the bodies |
| a triangle mesh (a static solid, a kinematic mesh) | its FRONT faces only — both for a two-sided mesh |
| a convex shape: a capsule (a kinematic character), a box, a sphere | a point swept by the solver's narrow phase (`NarrowPhase::sweepCore()`, the base's `castRay()`: direct against a box since 2026-12-26) |
| what has no collision model (a visual, a decorative tree), what is not collidable | not met |
| `ignored` (the entity that casts the ray) | not met |
| a shape the ray STARTS inside | not met: the ray leaves it |

The ray is followed in stretches of 32 m, each with its own small box of triangles to visit (a diagonal ray of 200 m
spans a box of 2 hectares): the first stretch that meets something ends it. The entities the whole ray may meet are
gathered once (every entity of the physics octree whose box overlaps the ray's). It is cut at `MaxRayDistance`
(10 km). A value that is not finite, a zero direction, a distance that is not positive: nothing.

### ⚠️ A triangle is met EXACTLY, never by the bodies' swept point

The first version swept a point against every triangle with the narrow phase, as the continuous step does for a fast
body. That sweep advances CONSERVATIVELY (GJK, the base's `castRay()` in `Math/Space3D/Casts/ShapeCast.hpp`) and
gives up after its iterations. Measured in `city` (2 m quads): a ray of 32 m, 18° below the horizon, went THROUGH the
road — 38 triangles visited, the road's never "swept", and the only two answers were the BACK of the plinth's base
12 m lower, refused as back faces. A steep ray at 6 m and an oblique one at 14 m were met; the same ray to the lawn
and to a sidewalk went through.

A triangle is now met by the exact meeting of a segment and a triangle (the base's `Space3D::isIntersecting(Segment,
Triangle, Point)`: T. Möller, B. Trumbore, "Fast, Minimum Storage Ray-Triangle Intersection", Journal of Graphics
Tools 2(1), 1997), front face by the sign of direction · normal. The seven rays of that test are all met: the road at
15.97 m (twice, one of them exactly along an edge of the mesh), 14.35 m, 5.91 m and 5.96 m; the lawn at 10.29 m; a
sidewalk at 7.17 m. The convex shapes keep the swept point: their distance is exact, the advance converges at once
(a capsule met at 132.0 m).

⚠️ The bodies' continuous step still sweeps its triangles the conservative way: right for a body that moves a
fraction of a metre in a step, not for a ray — never route a long cast through it.

⚠️ **The cause was found on 2026-12-26, and it was not the number of steps**: near a flat surface, the direction the advance follows is rounding, and a
grazing ray was told it left. The BOXES had the same hole here until that day: of 20 000 rays cast here at an upright wall, turned from the
axes, 312 went through it 1000 m from the origin and 665 at 3100 m, most of them at less than 5° from it (run
`2026-12-26-i9-14900k-rays-through-far-walls`; none up to 100 m at more than 5°, none through a wall aligned with the axes). After the fix, none. The base now solves a ray against a box or a triangle directly (its `docs/caution-points.md`, "a ray
went through a box or a triangle it met"): the bodies' continuous step no longer has this limit for a point.

### Thread

The thread that runs the scene's logic, OUTSIDE the physics step: it takes the physics octree's lock. Called from
inside the step (a handler run under it) it is refused with an `[Error]` — the step holds that lock on the same
thread, the call would wait for itself. The step's own events (`NodeCollision`, the characters' `Landed` / `Struck`)
are emitted after it: a ray may be cast from them.

### The nearest surface around a point — `Scene::surfaceNear()` (2026-12-26)

`Scene::surfaceNear(point, reach, width)` returns the nearest WIDE surface around a point, as a `Scene::Surface` — the entity (null for the
ground), its point nearest to the one asked, its unit normal toward it — or nothing. It is what an explosion bursts against
(`Component::BlastVolume::build()`, graphics doc 50): a caller has no wall to name, nor a direction to give.

- **26 rays** leave the point toward the faces, the edges and the corners of a cube; each starts 6 % of the reach BEHIND it, so that a point
  lying on the surface itself, or a little inside, still meets it. The candidates are gathered once for all of them. Each face met counts by the
  distance of its PLANE, the nearest first.
- **Wide enough**: around the foot of the perpendicular, eight more rays at `width`; three at least must meet a surface turned the same way (within
  37°), no farther than 0.4 `width` from the plane. A pole or a crate is refused, the edge of a wall is not. The normal is the mean of what they
  met: the general slope of an uneven ground.
- **Only what does not move** (`hasMovableAbility()` false) and the ground: a car or a barrel is no surface.
- The rules of `castRay()` for the rest: the same shapes, the same thread, the same refusal inside the physics step.
- ⚠️ In a corner, ONE surface is returned, the nearest: at the foot of a wall, the ground or the wall.

- Cost (2026-12-26, RTX 3070 Ti machine, Release, not at rest): 0.07 ms in the middle of projet-alpha's `city`, 0.18 at most over 11 places; 0.01
  to 0.05 in a room. Once per explosion.

⚠️ It leans on the normal of a box, and that normal was wrong for every ray (a tower's wall answered "down"): corrected in emeraude-base the
same day (its `18-math-space3d-casts.md`). Whatever places an impact with `RayHit::normal` gains from it.

### The ground under several places — `Scene::groundUnder()` (owner decision, 2026-12-30)

`Scene::groundUnder(places, reach, ignored, grounds)` gives, for each place, the ground first met from above, within `reach` above and under it, as a
`Base::Animation::GroundPoint` (its position, its normal), or nothing. Written for the feet of the characters (animations doc 11): twenty-four
places a cycle for one of them.

- **What is ground**: the ground of the scene and every solid object, still or moving (a step, a crate, a lift). **A character is none, and hides
  none**: the ray goes through it. `ignored` is the one that stands.
- **The candidates are gathered ONCE** for all the places, in the sectors of the octree their box touches (`forTouchedSector()`): the places
  are meant to be near each other. `castRay()` visits every sector for each ray (item `ray-cast-walks-every-sector-of-the-physics-octree`).
  Six places at a time: 1.3 µs per place in `city`, against 8.3 to 8.5 with `castRay()`
  (run [`2026-12-30-rtx-3070-ti-feet-on-the-ground-cost`](../../rundb/2026-12-30-rtx-3070-ti-feet-on-the-ground-cost.md)).
- The rules of `castRay()` for the rest: the same shapes, the same thread, the same refusal inside the physics step, nothing for a place or a
  reach that is not finite.
- The equivalent of a batch of line traces in Unreal Engine 5, of `RaycastCommand` in Unity, on the calling thread.

### How deep solids are in the walls — `Scene::wallDepths()` (2026-12-31)

`Scene::wallDepths(shapes, depths)` puts solids somewhere (`Scene::PlacedShape`: a collision model, a frame) and gives, for each one, how deep it is in the walls it meets, in metres: under 0 for one closer than
the margin of the contacts (2 cm), nothing for one that is clear. Written for the limbs of a character whose death is played against a wall ([`33-ragdolls.md`](33-ragdolls.md) § A wall in the way of the
clip): thirty-six solids a cycle for a man of eighteen parts.

- **The contacts are those of the solver**, not rays: the same narrow phase, the same filter of the inner edges of a mesh. A capsule along a wall is seen on its whole length.
- **A wall** is what does not move (`hasMovableAbility()` false) and the ground, where the contact pushes the solid less than 45° upward (`CharacterController::DefaultMaxSlopeDegrees`). A ceiling is one.
  ⚠️ What a solid lies on is none HOWEVER DEEP it is in it; but a contact pushes out by the shortest way, so a foot deep in a step, near its edge, is in a wall.
- **What its middle went through on the way counts** (`PlacedShape::from`, where it was just before), however thin: the way is met as a ray of `castRay()` is, and the depth is then the one of its front from the
  face it went through. ⚠️ Without it a triangle mesh and the ground say NOTHING of a solid whose middle is past their face: they have one side only. A box goes on answering.
- ⚠️ The narrow phase counts the margin in the depth of a contact (`NarrowPhase.hpp`, "their depth then INCLUDES the margin"): it is taken out here. Left in, a limb 4 cm in a wall was said to be 6 cm in it,
  and a clip was cut after 4 cycles instead of 97 (2026-12-31).
- Checked in the testbed (2026-12-31, a capsule put at known places before a wall 20 cm thick, box and triangle mesh): exact within 0.1 mm from 1.5 cm before the face to 9 cm in it, and 40 cm past it when it is told where it
  came from. A ball 4 cm in a relief, 6744 places steeper than 45°: 6713 exact within 2 mm, the others on an edge, one not seen.
- The candidates are gathered ONCE, in the box of the solids and of their ways: they are meant to be near each other. A triangle mesh is not a solid here: nothing for it.
- The rules of `castRay()` for the thread, and the same refusal inside the physics step.
- The equivalent of an overlap test followed by `ComputePenetration` in Unreal Engine 5 and Unity, for several shapes in one call.

### Not done

- No filter but `ignored` (no layer, no "bodies only").
- A plain segment–triangle test is not watertight in floating point along a shared edge: of the rays aimed exactly at it, 6 % are lost 10 m from the
  origin, 0.1 % at 1000 m (measured on the base's function, 2026-12-26). The base's `castRay()` against a triangle loses none: not used here yet.
- `castRay()` is one ray a call: nothing is batched, the candidates are gathered at each call (a weapon's shot, not a per-pixel
  query).
