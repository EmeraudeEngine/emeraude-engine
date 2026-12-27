---
id: bindless-3d-array-full-on-moltenvk
title: On MoltenVK the bindless 3D array is full with 32 clouds, and the smoke casts no shadow or some clouds vanish
status: open
priority: high
scope: Graphics/BindlessTextureManager, Scenes/BindlessTextureSet, Scenes/Scene.lighting, Scenes/Component/CloudVolume
opened: 2026-12-27
tags: [macos, bindless, clouds, smoke-shadow]
needs: [macos]
---

# On MoltenVK the bindless 3D array is full with 32 clouds, and the smoke casts no shadow or some clouds vanish

## Why

Seen on an Apple M6 (MoltenVK 1.4.2, engine 195450cf, Release, projet-alpha's `terrain`). The descriptor budget of the device (1212, set by `maxPerSetDescriptors`)
puts the bindless table in its reduced profile, whose 3D array holds 32 textures (`BindlessTextureManager::ReducedMaxTextures3D`; the desired profile has 256: neither Linux nor
Windows on a desktop GPU shows the defect). `terrain` files 32 clouds, one 3D slot each, and `Scene::prepareSmokeShadow()` asks for two more (density and boxes): 34 for 32.
Who comes last loses, and it changes from a launch to the next:

- one launch, 32 clouds of 32, and twice `[Scene][Error] The smoke of the explosions cannot be filed in the bindless table: it shades nothing.`;
- another, `[CloudVolume][Error] The bindless 3D array is full: the cloud 'Cumulus31' will not be drawn !`, the same for `Cumulus28`, then `Clouds ready: 30 of 32 (2 without a
  bindless shape slot yet, …)`.

The first launch had the validation layer and the options `sea=true,day-duration=100000,start-phase=16`, the second no layer and no sea: what decides who loses is not proven. No explosion was fired, and the missing clouds were not looked for in
a picture. The two slots of the smoke came with 81ea1ddd (read in the code; not compared with an older build).

The quota of the engine is 32 clouds (`MaxClouds`), so the reduced profile must hold 32 clouds, the shadow of the smoke, and what a scene brings of its own.

## What remains

The owner chooses:

1. **64 slots in the reduced 3D array, taken from the 2D one** (956 → 924). The smallest change; every other user of a 3D texture gets room too. Recommended.
2. Two reserved 3D slots for the shadow of the smoke, as the cube array has reserved ones: the clouds past the 30th still vanish.
3. The shapes of the clouds in one atlas: one slot for all of them, a new allocator, and a border to keep between two shapes.

Unreal Engine 5 (Metal argument buffers) and Unity bind the shadow of a local volume by itself, not through the table of the scene: the equivalent here would be a binding of the
lighting set, which costs a descriptor to every lit material.

Then: `terrain` on macOS, several launches, `Clouds ready: 32 of 32` and no `[Error]`; an explosion which shades the ground there.

## ⚠️ Traps

- The minimal profile (`MinimalMaxTextures3D` = 4) stays too small for that scene: the clouds which find no place must stay said in the log.
- The films of the explosions and the lit particles file nothing in this array (the films have a descriptor set of their own).

## References

Run `2026-12-27-apple-m6-sun-in-the-deferred-resolve` (§ Observations). `src/Graphics/BindlessTextureManager.{hpp,cpp}`, `src/Scenes/Scene.lighting.cpp` (`prepareSmokeShadow()`), `src/Scenes/Component/CloudVolume.cpp` (`registerShape()`).
