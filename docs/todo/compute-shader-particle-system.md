---
id: compute-shader-particle-system
title: Create a particle system using compute shaders
status: open
priority: low
scope: Scenes/Component/ParticlesEmitter, Graphics (compute)
opened: unknown
tags: [compute, gpu]
---

# Create a particle system using compute shaders

## Owner request (2026-12-24)

After the volumetric fire and explosions (`fire-and-explosion-volumes`), the particle system itself is next, in this order:

1. **Better smoke.** It starts with a lit emitter that works: `lit-particles-pipeline`.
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
- Related: `lit-particles-pipeline` (a LIT emitter has no valid pipeline) — the GPU path must not inherit it.

## Origin

Inherited from the historical root `TODO.md`.
