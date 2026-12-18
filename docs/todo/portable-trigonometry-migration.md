---
id: portable-trigonometry-migration
title: Route the remaining direct trigonometric calls of emeraude-engine through the Math wrappers
status: open
priority: unranked
scope: src/Graphics, src/Scenes, src/Animations
opened: 2026-12-18
tags: [determinism, floating-point, math, gate]
---

# Route the remaining direct trigonometric calls of emeraude-engine through the Math wrappers

## Why

Owner, 2026-12-17: every trigonometric call goes through emeraude-base's `Math::sine()` / `cosine()` / `tangent()` /
`arcTangent2()` (`Math/Base.hpp`), never `std::sin` / `cos` / `tan` / `atan2` directly. With
`EMERAUDE_PORTABLE_FLOATING_POINT` a `float` then gets the same bits on Linux, Windows and macOS (the libm of each OS
rounds those functions differently: emeraude-base `docs/subsystems/source-tree/32-math-correctly-rounded.md`), which is
what a replay or a lockstep simulation needs. The physics, the city and the tile world were migrated first (they are what
the replay testbed proves); the files below were frozen as found, in projet-alpha's `tools/gate/portable-math-allowlist.txt`,
by the gate step `portable-math` (projet-alpha `tools/gate/gate.py`, in the `commit` profile): a new direct call fails the
gate, an entry's count only goes DOWN.

## What remains

Migrate each file (a `double` stays a `double`: the wrappers send it to the standard library), then lower or remove its
allow-list entry in projet-alpha's `tools/gate/portable-math-allowlist.txt` in the same change:

- `src/Animations/FlameFlicker.cpp` — 3 line(s)
- `src/Animations/LampFlicker.cpp` — 2 line(s)
- `src/Graphics/CubemapMovieResource.cpp` — 6 line(s)
- `src/Graphics/CubemapResource.cpp` — 4 line(s)
- `src/Graphics/IrradianceProbeVolume.cpp` — 4 line(s)
- `src/Graphics/Material/StandardResource.cpp` — 2 line(s)
- `src/Graphics/MoonSurfacePhotometry.cpp` — 11 line(s)
- `src/Graphics/MovieResource.cpp` — 2 line(s)
- `src/Graphics/OceanWaves.cpp` — 4 line(s)
- `src/Graphics/Photometry.hpp` — 1 line(s)
- `src/Graphics/SkyAtmosphere.cpp` — 6 line(s)
- `src/Graphics/SkyEnvironment.cpp` — 2 line(s)
- `src/Graphics/StarCatalogueResource.cpp` — 3 line(s)
- `src/Graphics/ViewMatricesInterface.cpp` — 1 line(s)
- `src/Scenes/Component/Camera.cpp` — 1 line(s)
- `src/Scenes/Component/CelestialClock.cpp` — 3 line(s)
- `src/Scenes/Component/SpotLight.cpp` — 4 line(s)
- `src/Scenes/Component/SpotLight.hpp` — 1 line(s)
- `src/Scenes/Editor/Gizmo/Abstract.cpp` — 1 line(s)
- `src/Scenes/Editor/Manager.cpp` — 1 line(s)
- `src/Scenes/EffectsToolkit/CameraPresets.cpp` — 1 line(s)
- `src/Scenes/Loaders/WADParser.cpp` — 1 line(s)
- `src/Scenes/OrbitController.cpp` — 4 line(s)
- `src/Scenes/Scene.lighting.cpp` — 1 line(s)
- `src/Scenes/Scene.rendering.cpp` — 1 line(s)
- `src/Scenes/Viewers/ImageViewer.cpp` — 1 line(s)
- `src/Scenes/Viewers/ModelViewer.cpp` — 1 line(s)

72 lines in 27 files on 2026-12-18.

## ⚠️ Traps

- A local variable named `sine` / `cosine` hides the wrapper in its own initializer (`const auto sine = sine(x)`):
  rename the variable (emeraude-base source-tree doc 32).
- A migrated computation feeding the PHYSICS changes its bits with the option On: run the physics bench
  (`physics-bench.py --compare`) and say so; a rendering-only site changes nothing measurable.
- The gate counts LINES with a direct call (code only, comments and strings ignored).

## References

- emeraude-base `docs/subsystems/source-tree/32-math-correctly-rounded.md`, engine `docs/physics-system.md` § The same
  bits on every OS, engine `docs/subsystems/scenes/28-physics-digest-and-replay.md`.
- projet-alpha `.claude/skills/cascade-gate/SKILL.md` § 2 (`portable-math`).
