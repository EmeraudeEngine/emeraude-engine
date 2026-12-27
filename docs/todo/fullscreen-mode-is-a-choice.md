---
id: fullscreen-mode-is-a-choice
title: Full screen — borderless or exclusive, chosen by a setting, borderless by default
status: open
priority: unranked
scope: src/Window, src/SettingKeys.hpp, src/Core.cpp (Shift+F11), src/Vulkan/SwapChain
opened: 2026-12-27
tags: [window, fullscreen, settings, cross-platform]
---

# Full screen — borderless or exclusive, chosen by a setting, borderless by default

## Why

Owner, 2026-12-27: there are two kinds of full screen, the one that takes the screen over, and a borderless window that covers it.
The engine has one path (`Window::switchToFullscreenMode()`, and `Core/Video/Fullscreen/Enabled` at the start), and the REQUESTED SIZE
decides which one the user gets (read in the code and in GLFW, nothing run):

- a size other than the desktop's: GLFW changes the screen's mode (Windows, X11, macOS);
- the desktop's own size: GLFW changes nothing, a borderless window in effect;
- Wayland: the size is dropped, the compositor always decides.

The default is 1920×1080: on a larger screen the first full screen changes the mode without having been asked to. The parameter
`useNativeResolution` exists and nobody passes it.

Unreal Engine 5 (Fullscreen, WindowedFullscreen, Windowed) and Unity (ExclusiveFullScreen, FullScreenWindow, Windowed) let the
user choose. The engine is BELOW them.

## What remains

- A setting with three values, windowed / borderless / exclusive, at the start and at run time. Recommendation: **borderless by
  default**, at the desktop's size and rate.
- **Exclusive**: the size and the refresh rate chosen among the monitor's own modes (`Window::getMonitorModes()`).
- Where exclusive does not exist (Wayland): borderless, with a warning, never a silent difference.
- Windows: decide whether to ask for the exclusivity itself (`VK_EXT_full_screen_exclusive`, not used today: the driver decides).
- A console command to read and switch the mode; the settings page of the testbed.

A lower resolution for performance is NOT this item: `render-resolution-apart-from-the-output`.

## ⚠️ Traps

- The size is in screen coordinates for GLFW and in pixels for the framebuffer: a scale of 2 doubles one of them.
- `GLFW_AUTO_ICONIFY` minimises a full-screen window that loses the focus: right for exclusive, wrong for borderless with two
  screens.
- The way back must restore the size AND the position (`x11-fullscreen-round-trip-shrinks-the-window`).
- macOS: the green button's full screen (its own space) is a third path, taken by the system and not by the engine.
- Every change of these keys changes the settings of existing users: read the old ones.

## References

- `src/Window.cpp` (`switchToFullscreenMode()`, `switchToWindowedMode()`, `create()`), GLFW `acquireMonitor()` per platform.
- `fullscreen-exit-overwrites-the-requested-resolution`, `x11-get-back-on-desktop-leaves-the-window-minimised`.
