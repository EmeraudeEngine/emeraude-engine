---
id: tessellation-as-the-relief-fallback
title: Tessellation stages as the fallback of the mesh-shading relief
status: parked
priority: unranked
scope: Saphir (TesselationControlShader, TesselationEvaluationShader, Program, Generator), Vulkan/GraphicsPipeline
opened: 2026-12-24
tags: [relief, tessellation, mesh-shaders, macos, fallback]
needs: [macos]
---

# Tessellation stages as the fallback of the mesh-shading relief

**Parked by the owner, 2026-12-27**: an idea, not a defect and not urgent; set aside so that the board shows the work in progress. Taken up on their word.

## Why

Owner, 2026-12-24, asked whether the engine's tessellation stages should be removed: "on garde, mais faudra alors les activer
comme possibilité en fallback du mesh shader".

The displaced relief needs `VK_EXT_mesh_shader`. Without it (MoltenVK, older GPUs) the surface falls back to parallax occlusion
mapping: no true silhouette, no shadow of the relief. A tessellated surface gives real geometry there.

The order becomes: mesh shaders, else tessellation, else parallax; parallax stays the technique of the distance in every case.

## State of the code (read 2026-12-24)

- `Saphir::TesselationControlShader` and `TesselationEvaluationShader` exist since the first versions, with
  `Program::initTesselationControlShader()` / `initTesselationEvaluationShader()`. Nothing calls them: never run, never verified.
- `Saphir::Generator::Abstract` configures the pipeline with `configureTessellationState(0)`: Vulkan requires at least one
  control point per patch.
- `Graphics::Topology::PatchList` is declared; no geometry produces patches.

## What remains

- [ ] Measure first, on the Apple GPU (Release): MoltenVK supports tessellation, at a cost to know before writing the technique.
      Compare with the parallax it would replace.
- [ ] The stages take the per-vertex contract (`AbstractVertexStage`), so that the material, light and shadow code is shared
      with the vertex and mesh stages.
- [ ] Same relief as the mesh path: same height map, same handover band, same shadow, no crack between patches.
- [ ] The two surfaces the mesh path draws: the flat grid (`DisplacedGridResource`) and the window of a terrain.
- [ ] A way to force each technique for one run, to compare the three on one machine.

Unity HDRP proposes hardware tessellation in its materials; Unreal Engine 5 removed it in favour of Nanite. It is a fallback
here, never the main technique.

## References

- `surface-relief-as-an-engine-standard` (the goal it serves), `mesh-shader-displaced-surface`.
- `docs/subsystems/saphir/05-the-per-vertex-stage-contract-abstractvertexstage.md`, `20-task-and-mesh-stages.md`.
