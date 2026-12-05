---
id: srgb-swap-chain-encodes-the-tone-curve-twice
title: An `_SRGB` swap chain encodes the tone curve's output a second time — the frame reads washed out
status: open
priority: high
scope: Graphics (the final full-screen pass, composeFinalPassEffects), Vulkan/SwapChain (the surface format)
opened: 2026-12-03
tags: [tone-mapping, swap-chain, srgb, colour, defect]
---

# An `_SRGB` swap chain encodes the tone curve's output a second time

## Why

Found while measuring the photometric chain (plan `docs/schemas/photometric-chain.html`, 2026-12-03). With
`Core/Video/EnableSRGB` true, `SwapChain` asks for `VK_FORMAT_B8G8R8A8_SRGB` (colour space `SRGB_NONLINEAR`), so the
hardware sRGB-encodes every value written to the image. But the tone curve already ENCODES its output (a 2.2 power into
the `R8G8B8A8_UNORM` image "ToneMappingOutput"), and the final full-screen pass (`Renderer::composeFinalPassEffects()`)
copies those display codes into the swap-chain image without knowing its format: the image is encoded twice.

Measured on the lights bench (`light-and-shadow-debug`, its manual triad f/16, 1/125 s, ISO 100), RTX 3070 Ti,
window-less 1280 × 720, Release, validation layer loaded, 0 VUID: the image mean goes from 82.1 / 255 (UNORM, the
default) to 133.8 / 255 (`_SRGB`), every pixel changes; applying the sRGB encoding to the UNORM image predicts the
`_SRGB` one within 0.51 / 255 mean absolute difference (50.4 against the UNORM image itself). The same on a real
surface, a 1920 × 1080 window (Wayland, MAILBOX, 0 VUID): 81.8 → 133.5 / 255, every pixel changes, the prediction within
0.52 / 255. Run files: `docs/rundb/2026-12-03-rtx-3070-ti-photometric-chain.md` (window-less) and
`docs/rundb/2026-12-03-rtx-3070-ti-photometric-chain-window-1080p.md` (the window).

The selection outline and the path overlay already handle both formats (their `sRGBTarget` parameter decodes the
colour so the target re-encodes it); the final pass does not. The setting is off by default: every default run is right.

## What remains

- Owner decision (2026-12-05, among four options): **the final pass writes LINEAR values when the target is
  `_SRGB`**, the setting stays. It decodes the display codes with the INVERSE sRGB curve (IEC 61966-2-1) before the
  write, exactly as the selection outline and the path overlay already do (their `sRGBTarget`, `sRGBToLinear()`): the
  hardware re-encodes them to the same codes, so the `_SRGB` image equals the UNORM one. Set aside: decoding the curve's
  2.2 power instead (the darks would differ from the default image), the curve no longer encoding (the last writer
  encoding per target), removing the setting, reserving `_SRGB` to a future HDR output path.
- The overlay (composed in display codes, last) and the display effects that read 8-bit codes must agree, and the
  screenshot must still copy what the screen shows.
- Proof: the same scene, the setting off and on, the two images equal within the 8-bit rounding.

## ⚠️ Traps

- The tone curve's encoding is a pure 2.2 power, not the sRGB curve (photometric-chain plan, limit "A 2.2 power"). Only
  a decode by the inverse sRGB CURVE gives back the UNORM image after the `_SRGB` write; a decode by the 2.2 power gives
  the true sRGB encoding of the curve's output, darker than the UNORM image in the darks.
- Measured on the headless swap chain and on a Wayland window; not on X11, full screen, macOS or Windows surfaces.

## References

- `src/Vulkan/SwapChain.cpp` (`SwapChain::chooseSurfaceFormat()`), `src/SettingKeys.hpp` (`VideoEnableSRGBKey`,
  `DefaultEnableSRGB`), `src/Graphics/Renderer.cpp` (`composeFinalPassEffects()`),
  `src/Graphics/SelectionOutline.cpp` (`SelectionOutline::recordComposite()`, its `sRGBTarget`).
- Plan `docs/schemas/photometric-chain.html`, view "Tone mapping and HDR".
