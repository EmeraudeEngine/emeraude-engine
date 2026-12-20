---
id: subsurface-component-defects
title: The Subsurface material component — missing 1/π, NaN at radius 0, dead intensity with a texture, and stale docs
status: open
priority: high
scope: Saphir/LightGenerator (PBR light pass, ambient pass), Graphics/Material/StandardResource, docs
opened: 2026-09-25
tags: [material, subsurface, photometry]
---

# The Subsurface material component — missing 1/π, NaN at radius 0, dead intensity with a texture, and stale docs

## Why

Found by the leaf-translucency design audit (2026-09-25), each confirmed by an adversarial code check. The
component (`StandardResource.hpp`: `setSubsurfaceComponent()`, `setSubsurfaceThicknessComponent()`, the
`setSubsurface*()` dynamic setters; light pass `src/Saphir/LightGenerator.PBR.cpp`
`LightGenerator::generatePBRFragmentShader()`: the two "SSS wrap diffuse" blocks, with and without clear coat, and the
"SSS back-lit transmittance" blocks, with and without a thickness map; re-checked against the code 2026-12-20) is the
engine's only back-lit term; its users are Porcelain and the Liminal
gems (their look changes when it is repaired).
- no 1/π in the back-lit transmittance (`sssTransmittance`, both blocks) — not photometric (the wrapped
  diffuse itself does divide by π: `sssDiffuse`, both blocks);
- the wrap reaches `N·L = -w`;
- the specular is not multiplied by `N·L` (`baseLighting` of the clear-coat SSS path, the plain SSS path's
  `(sssDiffuse + specular) * radiance`; the non-SSS paths do, e.g. the clear-coat path's `* radiance * NdotL`);
- `smoothstep(0.0, sssWrap, …)` / `smoothstep(sssWrap, 1.0, …)` are undefined at intensity 0 or 1 — no clamp
  (`wrapFactor`, both blocks);
- NaN at radius 0 with a thickness map (`exp(-thickness / sssRadius)`, the thickness-map transmittance block);
- with a TEXTURE the intensity is the texel `.r` alone: the UBO intensity (`setSubsurfaceIntensity`) is dead;
- the ambient SSS term (`src/Saphir/LightGenerator.cpp` `LightGenerator::generateAmbientFragmentShader()`,
  `sssAmbient`) is a unitless constant and is NOT multiplied by
  `IBLDiffuseWeight`, so it stays active under both lanes;
- stale docs: `docs/subsystems/saphir/13-pbr-advanced-material-features.md` § Subsurface Scattering (SSS) claims a
  0.99 clamp that does not exist and cites stale lines; `docs/subsystems/graphics/20-15b-level-of-detail.md`
  § A chain supplied by its producer (Sept 2026) says the term "needs a
  thickness" (false: a no-thickness branch exists, `exp(-0.5/radius)`).

## What remains

Fix each point, re-measure Porcelain and the Liminal gems at a pinned exposure (before/after), fix the docs.
Owner decision (2026-09-25): a prerequisite of `foliage-diffuse-transmission`, which gets its OWN component — the
Subsurface component stays the skin/wax model.
