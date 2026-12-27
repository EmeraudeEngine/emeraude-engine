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

## What remains

- [ ] Prove the cause. Supposed: the light pass does not find to the bit the depth the ambient pass wrote, and `LESS_OR_EQUAL` refuses the fragment (`precise` is on both, Metal compiles the two shaders apart).
- [ ] Fix it with `reversed-z-depth`, which rewrites these comparisons: a light pass that declares its depth a few steps NEARER than the one it adds to. Its margin must not let the light reach a leaf behind.
- [ ] Verify on macOS: the woods forward against resolved at the two poses of the run, and a shadowed spot light near an imposter.

## References

- Graphics doc 56 § The imposters, `AbstractVertexStage::enableImposterFrontDepth()`.
