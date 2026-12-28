---
id: imposters-lose-leaves-in-a-forward-light-pass
title: On macOS, a light drawn forward leaves part of the leaves of an imposter dark
status: open
priority: high
scope: Saphir (LightGenerator, AbstractVertexStage), Graphics (depth test of the light passes)
opened: 2026-12-27
tags: [imposters, depth, lighting, macos]
needs: [macos]
---

# On macOS, a light drawn forward leaves part of the leaves of an imposter dark

## Why

Since 2026-12-27 an imposter writes its relief in the depth (`gl_FragDepth`, graphics doc 56 § The imposters), and every pass that draws it computes that depth again. On an Apple M6 (MoltenVK 1.4.2), with
the sun drawn forward (`setDeferredDirectionalLights(0)`), 66 542 of the 537 600 pixels of the woods of `terrain` stay more than 8 levels too dark
([the run](../rundb/2026-12-27-apple-m6-sun-of-the-imposters-in-the-deferred-resolve.md)). The sun resolved from the G-buffer, the default, is right. Linux and Windows show nothing (NVIDIA, Intel).

What a user can see with the default settings: a point or spot light with a shadow or a projected picture near distant trees, and the pictures drawn without a G-buffer
(a camera's render to texture, a probe).

Unreal and Unity light their imposters from the G-buffer; a forward light there tests the depth of a pre-pass drawn by the same vertex code.

## What was done (2026-12-27; proven on macOS on 2026-12-28 for the sun and a lamp without a shadow)

With the depth of the views reversed ([graphics doc 60](../subsystems/graphics/60-the-reversed-depth-of-the-views.md)), a light pass declares the relief of an imposter nearer by a ten
thousandth of its distance than the ambient pass does (graphics doc 56 § The imposters): 5 cm at 500 m, less than the leaves behind it are away. The supposed cause: the light pass does not find to the bit the depth
the ambient pass wrote (`precise` is on both, Metal compiles the two shaders apart), and the depth test refuses the fragment.

## What remains

- [x] The sun forward against resolved, two poses of `terrain`: 6 056 pixels of the woods too dark instead of 59 923, then 458 instead of 38 884. A spot without a shadow: 46 pixels instead of 2 608
  ([the run](../rundb/2026-12-28-apple-m6-reversed-depth.md)).
- [ ] A SHADOWED spot or point light near an imposter: no console command makes one. Right: this item is deleted.

## References

- Graphics doc 56 § The imposters, `AbstractVertexStage::enableImposterFrontDepth()`.
