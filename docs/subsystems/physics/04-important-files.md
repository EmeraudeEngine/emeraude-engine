## Important Files

- `CollisionModelInterface.hpp` - Abstract interface for all collision models
- `PointCollisionModel.hpp/.cpp` - Zero-volume point collision
- `SphereCollisionModel.hpp/.cpp` - Sphere collision primitive
- `BoxCollisionModel.hpp` - Box that turns with its entity (was `AABBCollisionModel` until P3); every model is header-only since P3.a
- `BodyInertia.hpp` - `localInverseInertia()` (explicit tensor or the shape's) and `worldInverseInertia()`
- `CapsuleCollisionModel.hpp/.cpp` - Swept sphere (capsule) collision
- `NarrowPhase.hpp/.cpp` - Collision model → base primitive → base contact manifold (speculative margin)
- `BoxColumns.hpp` - World boxes in groups of eight, compared eight at a time (the pairs of the physics step)
- `SoftStepSolver.hpp/.cpp` - The contact solver of the physics step (Box2D v3 soft step, persistent impulses)
- `Joint/` - What holds two bodies together: `Hinge`, `Slider`, `Ball`, `Fixed` ([`24-joints.md`](24-joints.md)); `../Scenes/PhysicsJointSet.hpp` (those of a node), `../Scenes/PhysicsJointStep.hpp` (their place in the step)
- `Blast.hpp/.cpp` - An explosion as the bodies around it feel it ([`25-blast.md`](25-blast.md)); `Scene::applyBlast()`
- `../Scenes/Scene.physics.cpp` - The physics step itself (bodies, pairs, ground, solve, write-back, boundaries)
- `MovableTrait.hpp/.cpp` - Movement physics trait with GroundedSource tracking
- `Particle.hpp/.cpp` - Physics particle with velocity, lifetime, and modifier integration
- `@docs/physics-system.md` - Detailed architecture
- `@docs/coordinate-system.md` - Y-UP convention (CRITICAL)
