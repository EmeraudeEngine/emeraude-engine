---
id: low-quality-pbr-glass-loses-refraction
title: A PBR glass generated at low quality loses its refraction (and transmission) in the ambient pass
status: open
priority: high
scope: src/Saphir/LightGenerator.cpp (ambient pass)
opened: 2026-10-13
tags: [saphir, lighting, glass, refraction, quality-tier, defect]
---

# A PBR glass generated at low quality loses its refraction (and transmission) in the ambient pass

## Why

Found by the board audit (2026-10-13) while closing `ambient-pass-dead-branches`. In the ambient-pass chain of
`LightGenerator::generateAmbientFragmentShader()` (`src/Saphir/LightGenerator.cpp`), the high-quality legs come first (reflection + refraction, reflection + transmission,
reflection alone, each gated by `generator.highQualityEnabled()`), then the low-quality fallbacks:
`else if ( m_useReflection )` and `else if ( m_useRefraction )`, the last two legs of that chain. A material with BOTH reflection and
refraction (a glass) generated without `HighQualityEnabled` therefore takes the reflection-only fallback: no refracted
leg at all, and the transmission / Beer absorption of the refraction fallback (its `if ( m_useTransmission )` block) never runs. The glass renders
as an opaque reflector.

**Latent today:** `SceneRendering` enables `HighQualityEnabled` unconditionally (the `SceneRendering` constructor's
`enableFlag(HighQualityEnabled)`, `src/Saphir/Generator/SceneRendering.hpp`, and the constructor's `@todo`), so no program is generated at low quality yet. It becomes visible the day item
`quality-tier-distance-driver` drives the flag by distance.

## What remains

- [ ] Give the low-quality chain a reflection + refraction leg (the Fresnel mix without the per-fragment
      `reflectionNormal` / `reflectionI`, the same approximation as the reflection fallback), with the refraction
      fallback's transmission / Beer absorption.
- [ ] Prove it: a glass material generated at both qualities (force the flag off for the test), the generated GLSL read,
      a pinned-exposure capture, 0 VUID.

## References

- `docs/caution-points.md` § Shader/GLSL Pitfalls, *The ambient-pass chain has ONE lighting model*.
- Item `quality-tier-distance-driver` (the switch that will expose it).
