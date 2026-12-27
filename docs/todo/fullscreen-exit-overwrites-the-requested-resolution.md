---
id: fullscreen-exit-overwrites-the-requested-resolution
title: Closing the application in full screen replaces the requested resolution by the one obtained
status: open
priority: high
scope: src/Window.cpp (onTerminate)
opened: 2026-12-27
tags: [window, fullscreen, settings, defect]
---

# Closing the application in full screen replaces the requested resolution by the one obtained

## Why

By reading, not reproduced (2026-12-27): `Window::onTerminate()`, in full screen, writes the FRAMEBUFFER size into
`Core/Video/Fullscreen/Width` and `Height`. The user's request is lost as soon as the obtained size differs:

- **Wayland**: the compositor ignores the request (1920×1080) and gives the whole screen; the setting then says 3840×2160;
- **a scaled display** (macOS Retina): the framebuffer is in pixels, the setting is read back in screen coordinates, so the next
  start asks for a mode twice as large. The windowed path had this very defect (the comment in `switchToFullscreenMode()`).

## What remains

- [ ] Reproduce: set 1920×1080, start in full screen on a larger screen, close, read the settings (Wayland, then macOS).
- [ ] Fix: a requested resolution is the user's, written only when the user changes it. Recommendation: stop writing it at the exit.
- [ ] Check the three OS.

## References

- `src/Window.cpp` (`onTerminate()`, `switchToFullscreenMode()`), `fullscreen-mode-is-a-choice`.
