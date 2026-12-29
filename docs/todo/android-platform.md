---
id: android-platform
title: Android as a supported platform — a first 3D image on a phone
status: parked
priority: unranked
scope: the whole cascade (platform detection, dependencies, window and surface, Vulkan requirements, audio)
opened: 2026-12-29
tags: [android, mobile, platform, owner-request, mobile-duel]
---

# Android as a supported platform — a first 3D image on a phone

## Why it is parked

Owner, 2026-12-29: Android is accepted as a target, but it starts only once the engine works perfectly for the downstream
application that ships it. Nothing is to be started here before the owner says so.

## Why

The engine's vision names Android (`docs/agents/03-1b-vision.md`), and no code supports it. A mobile game planned on the engine
needs it. Unreal Engine 5 and Unity both ship on Android. The engine is BELOW them.

**Done when** a 3D scene with a character is drawn on a phone, survives being sent to the background, and comes back.

## What stands in the way (read in the code, 2026-12-29; nothing was run on a phone)

- **Detection**: the NDK defines `__linux__`, so `emeraude_platform.hpp` (emeraude-base) would choose desktop Linux. The
  generator of the external dependencies builds for Linux, macOS and Windows only.
- **Window and surface**: GLFW is the only path. `VK_ERROR_SURFACE_LOST_KHR` ends as an error in `src/Vulkan/SwapChain.cpp`, and the
  only call to `Renderer::recreateRenderingSubSystem()` passes `false`: the surface is never made again. Android takes it away each
  time the application leaves the screen.
- **Pause**: `Core::m_pausable` is read, and nothing sets it.
- **Vulkan loader**: opened from a path beside the binary (`src/Vulkan/Loader.cpp`), where Android provides its own.
- **Required features** (`src/Vulkan/Instance.cpp`, 3D from Vulkan 1.2 on): `fillModeNonSolid`, `samplerAnisotropy`,
  `independentBlend`, `depthBiasClamp`, `depthClamp`, `imageCubeArray`, `multiview`, `descriptorIndexing` and four of its options,
  `bufferDeviceAddress`, `multiDrawIndirect`, `drawIndirectFirstInstance`, `fragmentStoresAndAtomics`, plus
  `shaderDemoteToHelperInvocation` from 1.3 on. One missing refuses the device.
- **Descriptor sets**: a lit, skinned character uses 5 sets, 6 with the bindless one (`src/Saphir/Generator/SceneRendering.cpp`,
  `prepareUniformSets()`). `maxBoundDescriptorSets` is read nowhere, and Vulkan guarantees 4.
- **Audio**: the Oboe and OpenSL backends are off in the OpenAL Soft build of the external dependencies.
- **Not covered at all**: touch input, resources read from the application package, ASTC textures (`KTX2Decoder.cpp` transcodes to
  BC7 or RGBA32).

## What remains, when it opens

- Split this file: one item per blocker, in the repository that must change.
- Take the coverage of EVERY required feature above on phones from vulkan.gpuinfo.org before choosing which become optional.

To decide with the owner then:

- a window interface with GLFW behind it on the desktop and an Android implementation beside it, or another library;
- the lowest Vulkan version for 3D on a phone: 1.2 as today, or 1.1 with a path that has no bindless texture.

## References

- Neighbours that serve a phone and the desktop alike: `logic-stalls-on-runtime-pipeline-compile`,
  `render-resolution-apart-from-the-output`, `skeletal-animation-blending`.
