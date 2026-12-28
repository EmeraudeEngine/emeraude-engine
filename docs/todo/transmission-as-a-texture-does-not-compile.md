---
id: transmission-as-a-texture-does-not-compile
title: A material whose Transmission is a texture does not compile its shader
status: open
priority: high
scope: Graphics/Material/StandardResource
opened: 2026-12-28
tags: [materials, json, shader-generation, latent]
---

# A material whose Transmission is a texture does not compile its shader

## Why

`docs/material-json-format.md` gives `Transmission` two types, `Value` and `Texture`, with the same extra keys
(`AttenuationColor`, `AttenuationDistance`, `Thickness`, `ScreenSpace`), and says that without `ScreenSpace` the
transmitted light is read in the environment cubemap.

`StandardResource::parseTransmissionComponent()` honours it for a `Value` only: that branch calls
`setTransmissionComponent()` (the environment) or `setTransmissionComponentFromGrabPass()` (`ScreenSpace`), which
choose the source of the transmitted light. The texture branch creates the component and sets the factors, never reads
`ScreenSpace` and chooses NO source. The generated fragment code then reads `SurfaceTransmissionColor`, which nothing
declared:

```
ERROR: 0:222: 'SurfaceTransmissionColor' : undeclared identifier
```

The program is refused with its trace and the object is not drawn (no crash). Found by a RUN on 2026-12-28
(`docs/rundb/2026-12-28-rtx-3070-ti-descriptor-set-layout-17th-binding-reproduction.md`).

- Latent in the store: 12 definitions give `Transmission` a value, none a texture.
- An imported asset is not concerned: it goes through the setters, which choose the source.

## What remains

1. **Decided by the owner on 2026-12-28** ("Respecter le contrat documenté"): the texture branch reads `ScreenSpace`
   and chooses the source as the value branch does. Not kept: refusing the type `Texture` at the load.
2. Proof: a definition with a transmission map, drawn on the environment and on the grab pass, 0 `VUID-`, 0 `[Error]`.
3. The same question for the code setters: a component created without a source must be refused where it is set,
   never at the compilation of the shader.

## References

- `src/Graphics/Material/StandardResource.cpp` (`parseTransmissionComponent()`, `setTransmissionComponent()`,
  `setTransmissionComponentFromGrabPass()`), `docs/material-json-format.md` § Optics.
