---
id: render-resolution-apart-from-the-output
title: Render resolution apart from the output — the 3D at 1920×1080 on a 4K screen, the interface sharp
status: open
priority: unranked
scope: src/Graphics (Renderer, PostProcessor, scene target), src/SettingKeys.hpp
opened: 2026-12-27
tags: [render-resolution, performance, fullscreen, upscaling, owner-request]
---

# Render resolution apart from the output — the 3D at 1920×1080 on a 4K screen, the interface sharp

## Why

Owner, 2026-12-27: his screens are 4K, and he wants to start the engine in full screen with a resolution such as 1920×1080.

Changing the SCREEN's mode cannot give it everywhere: a Wayland application may not change the mode (GLFW drops the requested
size, `_glfwSetWindowMonitorWayland()`), and it blurs the interface where it works. Today the scene, the G-buffer, the
post-process chain and the swap chain share one size: a full screen on a 4K screen is rendered in 4K, four times the pixels
of 1080p.

Unreal Engine 5 (`r.ScreenPercentage`, separate from the output) and Unity (HDRP dynamic resolution, URP render scale) both
separate the two. The engine is BELOW them.

## What remains

1. **The split**: the scene and its effects at the render size, the interface (CEF, ImGui, overlay) and the swap chain at the
   output size.
2. **The setting**: a fixed height (1080) or a ratio of the output, 100 % by default; changed live, windowed as well as full screen.
3. **The last enlargement**: 1080p to 4K is exactly ×2. A first version with a simple filter (bilinear, or a sharper
   spatial one); the temporal upscalers are `temporal-upscalers-fsr-xess-dlss`, whose step 3 is this item.
4. **The mouse**: picking and the editor's gizmos work in output coordinates, the scene in render ones.
5. **Measure** 4K against 1080p enlarged, on the target GPUs.

To decide with the owner: a fixed height or a ratio, and where the enlargement goes (recommendation: after the tone mapping
for the simple filter; the temporal upscalers want it before).

## ⚠️ Traps

- Every pass that sizes itself on the main render target (`PostProcessor.cpp`, `mainRenderTarget()->extent()`), and every shader
  that turns `gl_FragCoord` into a UV, must name which of the two sizes it means.
- The effects at half resolution are at half of the RENDER size.
- Textures need a negative LOD bias at a reduced size, or they blur twice.
- A capture, a recording and a measurement must state both sizes.

## References

- `temporal-upscalers-fsr-xess-dlss` (step 3 lists the effects concerned), `fullscreen-mode-is-a-choice`.
