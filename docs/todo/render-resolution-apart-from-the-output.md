---
id: render-resolution-apart-from-the-output
title: Render resolution apart from the output — the 3D at 1920×1080 on a 4K screen, the interface sharp
status: open
priority: high
scope: src/Graphics (Renderer, PostProcessor, scene target), src/SettingKeys.hpp
opened: 2026-12-27
tags: [render-resolution, performance, fullscreen, upscaling, owner-request, owner-top-10, mobile-duel]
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

## The rule (owner, 2026-12-27)

**An OPTION, never imposed**: who uses the engine decides what the scene is computed at.

- **The output's size** (the display's scale included): today's behaviour, and it stays the engine's default. An application that
  asks for nothing sees no change.
- **The size in the settings**, what the owner wants for the testbed, which turns it on:

**The size in the settings is the size the 3D is computed at.** If they say 1920×1080, the scene is computed at 1920×1080
whatever the display's scale (HiDPI) asks for, then enlarged to the window the system gives.

Today the scale multiplies it, and the same setting means three things (read in the code and in GLFW):

| System | 1920×1080 in the settings is | The scene is computed at |
|---|---|---|
| Wayland | logical units | × the desktop's scale: 2880×1620 at 150 % |
| macOS | logical units | × 2 on a Retina display: 3840×2160 |
| Windows, X11 | pixels | 1920×1080 |

At 150 % that is 2.25 times the pixels asked for, and two systems at "the same" size are not comparable.

`GLFW_SCALE_FRAMEBUFFER = GLFW_FALSE` is not the answer: the buffer would be 1920×1080, but the compositor would enlarge the
interface with the scene, blurred.

## What remains

1. **The split**: the scene and its effects at the render size, the interface (CEF, ImGui, overlay) and the swap chain at the
   output size.
2. **The option**: a setting (the output's size / the settings' size), whose default an application can choose; changed live.
   Its name and whether a ratio is a third value: to decide with the owner.
3. **The size**, when the option is on: the existing keys (`Core/Video/Window/Width|Height`, `Core/Video/Fullscreen/Width|Height`), never multiplied by
   the scale. Proposal for a window the user resizes: the scene follows its LOGICAL size, still without the scale.
4. **The last enlargement**: 1080p to 4K is exactly ×2, to a 150 % window ×1.5. A first version with a simple filter (bilinear, or a sharper
   spatial one); the temporal upscalers are `temporal-upscalers-fsr-xess-dlss`, whose step 3 is this item.
5. **The mouse**: picking and the editor's gizmos work in output coordinates, the scene in render ones.
6. **Measure** 4K against 1080p enlarged, on the target GPUs, and compare the images on screen (`forest`, `terrain`: grass, leaves,
   thin lines) at ×1.5 and ×2, with the owner.

To decide with the owner:

- a full screen whose proportions differ from the requested size (1920×1080 on a 16:10 screen): keep the height and follow the
  screen's proportions (recommended), or black bars;
- where the enlargement goes (recommendation: after the tone mapping for the simple filter; the temporal upscalers want it
  before).

## ⚠️ Traps

- Where the option is on, the picture is softer than today on a scaled display, and ×1.5 is less clean than ×2. The
  measurements recorded at 2880×1620 stay valid for that size only.
- The gain exists only where the pixels are the limit: a scene limited by the processor stays as slow.
- Every pass that sizes itself on the main render target (`PostProcessor.cpp`, `mainRenderTarget()->extent()`), and every shader
  that turns `gl_FragCoord` into a UV, must name which of the two sizes it means.
- The effects at half resolution are at half of the RENDER size.
- Textures need a negative LOD bias at a reduced size, or they blur twice.
- A capture, a recording and a measurement must state both sizes.

## References

- `temporal-upscalers-fsr-xess-dlss` (step 3 lists the effects concerned), `fullscreen-mode-is-a-choice`.
