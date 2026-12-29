---
id: gltf-unlit-materials-are-lit
title: glTF — KHR_materials_unlit is not read, an unlit material is lit (or its file refused)
status: open
priority: high
scope: src/Scenes/Loaders (GLTFParser, GLTFLoader), Graphics/Material (StandardResource)
opened: 2026-12-29
tags: [gltf, material, defect, mobile-duel]
---

# glTF — KHR_materials_unlit is not read, an unlit material is lit (or its file refused)

## Why

`KHR_materials_unlit` is missing from the extensions the parser declares (`GLTFParser.cpp`, `parse()`, `declaredExtensions`), and
`GLTFLoader` never tests it:

- a file that lists it in `extensionsUsed` loads, and its material goes through the light passes;
- a file that lists it in `extensionsRequired` is refused whole (`fastgltf::Error::MissingExtensions`, the extension is named in
  the log).

The engine already has the mode: `StandardResource::enableUnlit()`, documented with this extension's semantics, used by the WAD
loader. Unreal Engine 5's and Unity's glTF importers both read the extension. The engine is BELOW them.

Found by reading the code (2026-12-29), not by a run.

## What remains

- Declare the extension, read the flag, call `enableUnlit()`, and set the mesh's `lightingEnabled` accordingly.
- Prove it on Khronos `UnlitTest` (in the testbed's glTF-Sample-Assets) against its reference, in both lighting lanes.

To decide with the owner: **the luminance of an unlit white, in nits.** The extension says the colour is the final one; the engine
is photometric. The WAD loader anchors its own at `FullBrightLuminance`. The choice belongs with
`remove-emissive-luminance-anchor`, which removes a constant of the same kind.

## ⚠️ Traps

- The unlit path writes `fragmentColor().rgb * emissionMultiplier()`: without an auto-illumination component the surface writes its
  raw [0, 1] colour and reads black under a photometric exposure.
- The amount of the auto-illumination is a mask clamped to [0, 1]; the nits go into the emissive strength.
- The extension ignores every other extension of the material, but keeps the base colour, its texture, the vertex colours, the alpha
  mode and the double-sided flag.

## References

- Khronos `KHR_materials_unlit` specification; `src/Scenes/Loaders/WADLoader.cpp` (the precedent);
  `docs/subsystems/scenes-loaders/07-gltf-conformance-bench-results.md`; item `remove-emissive-luminance-anchor`.
