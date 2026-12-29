---
id: compute-shader-particle-system
title: Create a particle system using compute shaders
status: parked
priority: low
scope: Scenes/Component/ParticlesEmitter, Graphics (compute)
opened: unknown
tags: [compute, gpu, mobile-duel]
---

# Create a particle system using compute shaders

**Parked by the owner, 2026-12-27**: an idea, not a defect and not urgent; set aside so that the board shows the work in progress. Taken up on their word.

## Owner request (2026-12-24)

After the volumetric fire and explosions (`fire-and-explosion-volumes`), the particle system itself is next, in this order:

1. **Better smoke.** A lit emitter works since 2026-12-27 (graphics doc 57). What is left is its look: each particle is lit as a flat card turned to
   the eye, very white in the sun. Unreal lights a smoke the same on both faces (*Volumetric Non Directional*), Unity has its six-way lighting.
   The testbed's `citadel` waits for that answer to get its smoke back (`src/Builtin/Citadel.cpp`).
2. **Sparks**, as in welding: tested at the impact point of the testbed's laser weapon. The ones of an explosion exist (2026-12-26, graphics doc 51),
   computed from its age, without a simulation: whether the laser's impact takes the same way is to settle first.
3. **Compute shaders** to make it fast.

The current sprites stay, as a fallback and as the retro style.

To settle with the owner before any code: which smoke is a medium volume and which one is particles, what a spark does when it
hits a surface (bounces, dies, leaves light), and the budget on the target GPU. The order of 2 and 3 too: sparks written for the
CPU emitter would be written again for the GPU one.

Unreal Engine 5 / Unity: Niagara and the VFX Graph simulate on the GPU, collide with the depth buffer, and draw a spark as a
quad stretched along its velocity. Below both today: the emitter is simulated on the CPU.

## What remains

- [ ] GPU particle simulation in a compute shader.

## References

- The compute-inside-an-effect precedent is complete in SSR's Hi-Z pyramid (~200 lines of private
  layout/pipeline/pool per pass, storage images written by raw `vkUpdateDescriptorSets`).
- The compute infrastructure: `docs/subsystems/graphics/29-gpu-compute-pipeline.md`, and `src/Vulkan/AGENTS.md`.
- Today's emitter is CPU-side: `src/Scenes/Component/ParticlesEmitter.cpp`.
- Graphics doc 57: what a blended sprite writes and does not write. The GPU path keeps those rules, and gives the vertex stage the matrix of a
  particle through `AbstractVertexStage::resolveWorldModelMatrix()`.

## Origin

Inherited from the historical root `TODO.md`.
