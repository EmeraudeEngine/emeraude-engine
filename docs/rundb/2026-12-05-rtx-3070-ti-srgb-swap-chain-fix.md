---
id: 2026-12-05-rtx-3070-ti-srgb-swap-chain-fix
title: The sRGB swap chain no longer encodes the image twice — the setting off and on give the same frame
date: 2026-12-05
kind: ab
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (GA102)"
    os: "Debian 13, Linux 7.2.9"
    driver: "NVIDIA 620.70.10"
build: Release
heads:
  emeraude-engine: develop@8919a5a3 (+ the fix, uncommitted when measured)
  emeraude-base: develop@5bd2815
idle: true
supersedes: []
tags: [srgb, swap-chain, tone-mapping, overlay, gizmos, ab]
---

# The sRGB swap chain no longer encodes the image twice

## Goal

Prove the fix of the item `srgb-swap-chain-encodes-the-tone-curve-twice`: every writer of the swap chain (the final
pass, the overlay, the gizmos and the compass) decodes its display codes by the inverse sRGB curve when the swap chain
is `_SRGB`, so `Core/Video/EnableSRGB` off and on give the same image. Before the fix the lights bench's mean went from
82.1 to 133.8 / 255 (run `2026-12-03-rtx-3070-ti-photometric-chain.md`).

## Setup

- The testbed's Release build on the heads above with the fix in the working tree (built 0 error, 0 warning).
  Window-less (the headless swap chain, 1280 × 720), the validation layer LOADED in every run (`VK_LOADER_DEBUG=layer`),
  the wave audio driver, a 24 GB memory cap.
- Two settings copies of one development file, differing by `Core/Video/EnableSRGB` only (the copies of the
  2026-12-03 run; the log prints `EnableSRGB = Off` / `On`).
- Four launches, alternated: UNORM, `_SRGB`, UNORM, `_SRGB` (u1, s1, u2, s2), `--load-demo light-and-shadow-debug`
  (its manual triad f/16, 1/125 s, ISO 100). Through the remote console, 12 s after the scene loaded: three
  `screenshot()` one second apart (the scene), `Core.SceneManagerService.toggleCompass()` and two screenshots (the
  compass: `GizmoRendering`), the compass hidden, `Core.InputManagerService.keyPress(256, 0)` (the menu: the CEF
  overlay) and two screenshots 4 s later, `Core.shutdown()`.
- Statistics on copies of the PNGs: Rec. 709 luma mean; per pixel the mean and the maximum absolute difference over
  RGB, and the share of channels more than one code apart. Pairs of captures: the closest pair of each comparison
  (a static scene's capture depends on the phase of its temporal cycle). The compass and the menu are compared on the
  pixels each one changes (more than 8 codes from the same launch's scene capture).

## Results

Every launch: exit 0, the layer loaded, 0 `VUID-`, no `Recording started`, one `[Error]` (no audio input device in
the wave driver's mode), GPU line "GeForce RTX 3070 Ti".

### The scene (mean luma, then the closest pair)

| Launch | Swap chain | Mean (three captures) |
|---|---|---|
| u1 | `B8G8R8A8_UNORM` | 82.11 · 82.11 · 82.11 |
| s1 | `B8G8R8A8_SRGB` | 82.16 · 82.16 · 82.16 |
| u2 | `B8G8R8A8_UNORM` | 82.11 · 82.11 · 82.11 |
| s2 | `B8G8R8A8_SRGB` | 82.16 · 82.16 · 82.16 |

| Comparison | Mean abs. difference | Max | Channels > 1 code |
|---|---|---|---|
| Within one launch (u1, u2, s1, s2) | 0.077 · 0.084 · 0.080 · 0.086 | 35-69 | 1.7-1.9 % |
| UNORM against UNORM (u1-u2) | 0.013 | 28 | 0.28 % |
| `_SRGB` against `_SRGB` (s1-s2) | 0.007 | 31 | 0.16 % |
| UNORM against `_SRGB` (u1-s1, u2-s2, u1-s2, u2-s1) | 0.079 · 0.066 · 0.082 · 0.126 | 25-62 | 0.02-1.6 % |

### The overlays (on the pixels each one changes)

| Layer | Pixels | UNORM against `_SRGB` (u1-s1 · u2-s2) | Floor: UNORM against UNORM (u1-u2) |
|---|---|---|---|
| Compass (`GizmoRendering`) | 0.40 % | 0.54 · 0.19 mean, max 34 · 26 | 0.52 mean, max 31 |
| Menu (CEF, `OverlayRendering`) | 25.9 % | 0.35 · 0.35 mean, max 37, 3.1 % of channels > 1 code | 0.013 mean, max 28 |

Menu captures' mean: 70.90 (UNORM) against 71.04 (`_SRGB`). On a side-by-side of the menu and the absolute difference
(scaled ×8), the difference sits on the translucent pixels only: the faded "VIEWPORT" text and the menu's drop
shadow; the opaque panel and its text are equal.

## Observations

- **The setting no longer changes the image**: 82.11 against 82.16 / 255 (it was 82.1 against 133.8), and the
  per-pixel difference between the two formats is the scene's own noise between two captures of one launch.
- **What remains is the blending**: on an `_SRGB` target the hardware blends linear values, on a UNORM target codes;
  a translucent overlay pixel differs by a few codes. Accepted with the fix (engine `docs/subsystems/vulkan/
  02-vulkan-specific-rules.md` § Swap-Chain Format Configuration).
- The swap chain's format is not in `getStatus()`; that the `s` launches ran on `_SRGB` is shown by the log's
  `EnableSRGB = On`, by the same settings copy giving 133.8 before the fix, and by the menu's blending changing.
- Not measured: the editor's gizmos (same generator as the compass; toggling the editor aborts a window-less
  instance, item `editor-toggle-aborts-a-window-less-instance`), a window, X11, macOS, Windows.

## References

- Item `srgb-swap-chain-encodes-the-tone-curve-twice` (closed by this fix).
- Runs `2026-12-03-rtx-3070-ti-photometric-chain.md` and `2026-12-03-rtx-3070-ti-photometric-chain-window-1080p.md`
  (the defect measured, window-less and on a window).
- Plan `docs/schemas/photometric-chain.html`.
