---
id: saphir-surface-materials
title: Saphir — materials from a supplied surface() function
status: blocked
priority: unranked
scope: Graphics/Material, Saphir
opened: 2026-12-23
blocked-by: [saphir-shader-source-files]
tags: [shaders, materials, saphir-v2]
---

# Saphir — materials from a supplied surface() function

## Why

A new kind of material needs a C++ class implementing `Material::Interface`; Unreal and Unity take custom surface code
and keep the engine's lighting. Lot 4 of [`docs/saphir-v2-proposal.md`](../saphir-v2-proposal.md): the contract is its § 4, the decisions its § 1.

## What remains

- [ ] Settle the class name and the JSON syntax with the owner (§ 4.2 is a proposal).
- [ ] The new resource class, beside `StandardResource`: uniform block, samplers and descriptor set layout derived from
      `Parameters`; the values are per material.
- [ ] `generateFragmentShaderCode()`, `setupLightGenerator()`, and the geometry checked against `Inputs`.
- [ ] `generateShadowAlphaTestCode()` calls the same `surface()` when the alpha test is on.
- [ ] The source hash and the parameter layout in the scene AND shadow program keys.
- [ ] The `RayTracing` block, exported through `exportRTMaterialData()`.
- [ ] Failure: the magenta material on a first load, the last valid program on a reload.
- [ ] Verify on Linux, Windows and macOS (MoltenVK), 0 `VUID-`.

**Done when** a `StandardResource` material rewritten as a file gives the same image, in both lighting lanes.

## ⚠️ Traps

- `LightGenerator::declareSurface*()` takes a variable NAME, never an expression.
- A procedural pattern does not appear in traced reflections or RTGI: a known gap, below Unreal and Unity (§ 4.4).
