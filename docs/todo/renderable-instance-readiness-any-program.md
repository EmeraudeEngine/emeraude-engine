---
id: renderable-instance-readiness-any-program
title: isReadyToRender() accepts ANY program of the renderable, so lit and unlit instances cannot coexist
status: in-progress
priority: high
scope: Graphics/RenderableInstance, Graphics/Renderable, Scenes/Scene.rendering
opened: 2026-09-25
tags: [shaders, readiness, silent-failure, measured]
---

# isReadyToRender() accepts ANY program of the renderable, so lit and unlit instances cannot coexist

## Why

`RenderableInstance::Abstract::isReadyToRender()` used to answer "the RENDERABLE has a program cached for this render
pass" (`Renderable::Abstract::hasAnyCachedProgramsForRenderPass()`), and `Scene::getRenderableInstanceReadyForRendering()`
returned early on it. A program's key depends on the INSTANCE (lighting, depth write, instancing), so a second instance
of one renderable that needs different programs — lit next to unlit, instanced next to unique — was declared ready and
never given its own. Measured 2026-09-25 by the foliage diagnosis workflow: a lit `addMesh` copy of `Broadleaf0` beside
the unlit forest logged "no suitable render program" 1906 times per pass and was never drawn. The tree renderables are
shared BY NAME between demos (`Toolkit::generateTreeRenderable()` → `getOrCreateResource("Aspen0", …)`).

## Fixed (2026-10-24, `c225d682`)

Each instance records the targets its OWN `getReadyForRender()` succeeded for (`m_readyTargets`: the target, the render
pass handle and the renderable's `programCacheGeneration()`), and `isReadyToRender()` needs that record AND a program
cached for the pass: the item's "ready bit per instance and per render-pass handle". Proven then on the shape that
surfaced it (a missile's smoke trail, depth write off, on the sprite a smoke grenade had drawn first: 28 warnings before,
0 after; Linux, validation on, 0 `VUID-`). Read against the code on 2026-12-20 (the Linux arm64 lane's board audit, then
here): still in place.

## What remains

- The item's own proof, on its own shape: a lit and an unlit instance of ONE mesh renderable in one scene, both drawn
  (render statistics), 0 "There is no suitable render program". No demo and no console command makes that pair today
  (`addMesh` places a lit instance; the only unlit instances are sprites): a throwaway probe in a demo's `onBuilding()`.
  Then delete this item.

## References

- `caution-points.md` § An instance was declared ready on ANOTHER instance's program, `RenderableInstance::Abstract::isReadyToRender()` /
  `getReadyForRender()`.
- The lighting contract made explicit on 2026-09-25: `Graphics::RenderableInstance::Lighting`, a required argument of
  `Visual` / `MultipleVisuals`.
