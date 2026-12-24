---
id: saphir-surface-materials
title: Saphir — materials from a supplied surface() function
status: in-progress
priority: unranked
scope: Graphics/Material, Saphir
opened: 2026-12-23
tags: [shaders, materials, saphir-v2]
---

# Saphir — materials from a supplied surface() function

## Why

A new kind of material needs a C++ class implementing `Material::Interface`; Unreal and Unity take custom surface code
and keep the engine's lighting. Lot 4 of [`docs/saphir-v2-proposal.md`](../saphir-v2-proposal.md): the contract is its § 4, the decisions its § 1.

## Owner decisions (2026-12-24)

- **Name**: `Material::ShaderResource`, files in the `Materials` store.
- **Variants**: a material declares `Source` and `Parameters`, or names a `Parent` and gives only the values that change
  (Unreal's material instances). One class, one format.
- **Time**: `i.time` in this lot, on request; the scene's time, stopped by a pause.
- **Ray tracing**: constants, and the material's own textures named per role. A computed pattern stays invisible to the rays.

From lot 3, unless the owner objects: the keys `Source`, `Requires`, `Parameters`, the `u` prefix, an input not required is not computed.

Part 3 (2026-12-24):
- **Opacity**: a cutout with a fixed threshold only, the key `AlphaThreshold` of the standard material (Unreal's Masked, Unity's Alpha
  Clipping). The hashed cutout is not asked for. Blending is **part 4** of this item: until then the engine stays below Unreal
  (Translucent) and Unity (Surface Type Transparent) there, and the item stays open.
- **The shadow of a cutout**: the shadow pass calls the same `surface()`. A cutout which requires `ViewDirection` is **refused at
  load**, with the reason: a shadow map has no camera. Unreal and Unity accept it and give the light's eye, so the shadow leaves the
  picture (their known defect). Not kept: the light's eye; the main camera's position brought to every shadow pass.
- **The clock of `i.time`**: `Renderer::animationTime()`, the one of the ocean and of the clouds (every drawn frame, still during a
  pause, not reset by a scene change), folded on one hour as the ocean's. Not kept: `Scene::lifetimeUS()`, which steps at 60 Hz.
  Unreal's Time node and Unity's `_Time` advance the same way and lose their precision after hours.
- **The reactive mask**: the author's, per pixel, an output `reactive` of `Surface` (0 keeps the history, below 0.5 weakens it, above
  drops it), read when the material requires `Time`. Unreal has a flag for the whole material (Has Pixel Animation), Unity nothing for
  an opaque surface.
- **Its default: 0.49** (measured with the temporal anti-aliasing on: at 0 a scrolling pattern loses its contrast, at 1 the still
  parts lose their anti-aliasing; graphics topic 46).
- **A cutout whose surface reads the world position or normal, in a classic 2D shadow map**: that program pushes the model matrix
  alone and reads the view-projection matrix at the end of the 2D view block, for the materials that ask only. Not kept: the same
  form for every 2D depth program; two matrices pushed; a refusal at the load.
- **The words of the `RayTracing` block**: `SourceChannel` (the standard material's word for a colour channel; its `Channel` is the
  UV set) and `Factor`.
- Without an objection from the owner: the threshold is a value of the material's block, the same in the picture, the shadow and the
  rays, and a variant may change it or give one to an opaque parent; a cutout without an `Opacity` role nor a texture as `Albedo`
  warns once at the load.

From the review of part 3 (2026-12-24, four readers and four verifiers on the uncommitted change; the refusals are the owner's):
- **An `Opacity` number or `Float` parameter beside an `Albedo` texture is refused at the load**: the rays' one rule reads the alpha
  of that texture first, the number would never be looked at. Not kept: a bit in the record that makes the number win (the common
  ray test changes); leaving it and saying so. Unreal and Unity evaluate the material's mask at each ray.
- **A role that names a texture needs `"UV"` in `Requires`**, refused at the load otherwise. Not kept: the engine turning the
  requirement on by itself.
- **The `Factor` of a `Roughness` or of a `Metalness` goes from 0 to 1**: a number above 1 is refused at the load, a `Float`
  parameter raised above 1 live counts as 1. Not kept: saying so only; bounding the product in the ray shaders.
- **An instanced sprite's world space** (wrong in every pass, older than this part): its own lot, item
  [`lit-particles-pipeline`](lit-particles-pipeline.md), which already described the lit path of the same hole.
- Without an objection from the owner: a variant cannot take its parent's threshold away (`"AlphaThreshold": null` is refused, as in
  a material without parent); an author's TEXTURE named `AlphaThreshold` is refused like a value of that name; `i.time` stays
  below 3600 (the last 122 microseconds of the hour answer the last float below it).

Part 4, blending (2026-12-24, before the code):
- **The key `BlendingMode`** with `Normal` and `Add` (Unreal: Translucent, Additive; Unity HDRP: Alpha, Additive). No `Screen`:
  the pipeline has none on purpose. Refused beside `AlphaThreshold`. `Multiply` was first chosen with them, on a wrong statement
  of mine (the standard material does not read the key, and a lit surface writes nits, not a factor: the picture burnt); then
  chosen as an unlit filter; then, the filter brightening the ray-traced lane, **set aside by the owner**: "met multiply en item,
  s'il ne sert qu'aux sprites dans l'idée, on verra plus tard" → refused at the load, item `file-material-multiply-filter`.
- **A blended surface that requires `ViewDirection` is loaded and casts no shadow** (a warning at the load). Not kept: refused as
  a cutout is (no glass whose opacity follows the view angle); a full shadow.
- **Its shadow: a cutout at 0.5 drawn by the same `surface()`**, the shadow program of part 3 with a fixed threshold, in step with
  the rays' rule for a blended material. Not kept: no shadow (Unreal's default, and what this item said until now); the standard
  material's rule, which would depend on the `RayTracing` block.
- **The depth: as the engine does today**, written unless the instance turns it off. Unreal and Unity do not write it for a
  transparent surface by default: a gap of the whole engine, item `translucent-surfaces-write-depth`, not treated here. Not kept: a
  `DepthWrite` key of the file material alone.
- **A variant may give, change or take away the mode** (`"None"`), as Unreal's material instance does with its blend mode: the
  GLSL is the same, the pipeline changes.

## Done

[Graphics topic 46](../subsystems/graphics/46-materials-written-in-a-file.md), with its measurements and its known gaps:
- part 1, the opaque material, on Linux, Windows and macOS (2026-12-24);
- part 2, the live editing and the magenta material, on Linux, Windows and macOS (2026-12-24), with the defects a review found
  in it;
- part 3, the cutout and its shadow, the time, the reactive mask and the `RayTracing` block, on Linux, Windows and macOS
  (2026-12-24);
- part 4, the blended surface (`Normal`, `Add`), on Linux, Windows and macOS (2026-12-24).

## What remains

Part 3:
- [ ] Not run on any OS: an instanced renderable with a world-space cutout; a live `setParameter()` followed in a traced
  reflection.
- [ ] macOS, include-what-you-use (libc++) asks for includes in 15 engine files of part 3 that Linux's run accepts (`<string_view>`
  in ten of them; six others to judge): the list is in the Apple M6 run file. To apply and build on the three OS, or to keep on
  purpose in the ledger.

Part 4, blending:
- [ ] The warning "is a cutout or a blended surface the rays see whole" is printed on a machine without ray tracing too (seen
  on the Apple M6): to silence there, or to keep (the owner decides).

**Done when** a `StandardResource` material rewritten as a file gives the same image, in both lighting lanes (reached on Linux and on
Windows for an opaque, a cutout and a blended material, the rays through the `RayTracing` block; on macOS in the lane without
ray tracing, the only one MoltenVK has).

## ⚠️ Traps

- `LightGenerator::declareSurface*()` takes a variable NAME, never an expression.
- A procedural pattern does not appear in traced reflections or RTGI: a known gap, below Unreal and Unity (§ 4.4).
