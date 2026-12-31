---
id: 2026-12-31-apple-m6-ground-mask-brush-validation
title: The brush of the terrain masks, verified on macOS
date: 2026-12-31
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS (version not reported by the run)"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@8c64dd8236514eaff4fd45186c3fb779899e1336
  emeraude-engine: develop@344102a00c58e7609e7a2e9e8ae6eee3bd1d2df2
  emeraude-base: develop@207603fe675a3a7cf16489c8cc1fd6c9308c676f
  projet-alpha.data: main@7838898650c6c4fde6cedc702eb81d71101702d7
idle: not reported (nothing here is a timing)
supersedes: []
tags: [validation, macos, terrain, masks, layered-material, brush, console]
---

# The brush of the terrain masks, verified on macOS

## Goal

The masks of a terrain held in tiles and painted in place (run `2026-12-31-rtx-3070-ti-ground-mask-brush`) had been
compiled and run on Linux only. Do they build with AppleClang and libc++, and does the same series of commands give
the same numbers and the same pictures on an Apple M6 through MoltenVK?

## Setup

The protocol of the Linux run, sent to the macOS peer: the cascade built in Release and in Debug, the base suite
in Release; then the demo `terrain` of the testbed with `forest=false,start-phase=25,day-duration=100000`,
window-less (1280 x 720), the validation layer proven inserted, folders and ports of its own, the exposure pinned
(f/11, 0.008 s, ISO 100), the body in free flight 22 m above the ground at (782, 1752) (ground at 206.977 there)
looking at (770, 1738); the nine steps of the Linux run; then `tools/mcp-conformance.py` on a window-less instance
of the same scene. The pictures are compared on the crop (520, 150)-(1280, 720).

## Results

- **Build**: Release and Debug, 0 error, 0 warning. Base suite in Release: 3549 ran, 3544 passed, 5 skipped,
  0 failed (Linux: 3550 ran, 3546 passed, 4 skipped; one test fewer and one skip more is the usual difference on
  that system).
- **The series**: exit 0, 0 `VUID-`, 0 `[Error]`, "Log file closed properly". Every answer equal to Linux's:

| Step | Answer |
|---|---|
| 1, before | `masks` [0, 0, 0, 0], 4 207 tiles, 69 024 864 bytes, `share` 1 for `Grounds/Mud001` |
| 2, the dab | 16 points, zone (764, 1732)-(776, 1744); `masks` [0, 0, 0, 1]; 4 210 tiles, 69 074 016 bytes; +172 bytes uploaded; `share` 1 for `Grounds/gravels001` |
| 3, the stroke | 28 points, zone (752, 1724)-(788, 1752); `masks` [0.983823538, 0, 0, 1] at (771, 1739); +576 bytes |
| 4, saved | 4 096 cells; `mask-0.png` 16 447 bytes, sha256 `8bc735e6eb25611e4d706d33ae212e135c6a2b5fcaa005f03f91494b4b81ac02`; `mask-3.png` 858 163 bytes, sha256 `01d0e5ef578d82f69d588da72fd95d99220f2fd0b74aca1d45d4988a05d72c4a` |
| 5, erased | 16 points then 28; `masks` [0, 0, 0, 0]; 4 207 tiles, 69 024 864 bytes; the first command again: `{"points":0,"zone":null}` |
| 6, loaded | `masks` [0.978431344, 0, 0, 1]; 4 210 tiles; +5 242 880 bytes |
| 7, the border | no point beyond the corner nor at 10 000 km; 96 points at the edge, zone (8164, -28)-(8192, 28) |
| 9, loaded then saved again | the two `mask-0.png` equal by sha256, and the two `mask-3.png` |

- **The refusals** (step 8), as printed: "Argument 'mask' expects 0 to 3, got '4'."; "Argument 'value' expects 0 to
  1, got '1.5'."; "The radius is a finite number greater than 0 !"; "The end of a stroke is given by toX and toZ
  together, or not at all !"; "'../outside' is not a folder name of the saved masks !"; the same sentence for an
  absolute path; "No masks are saved under 'no-such-set' !". Nothing was written at either outside path.
- **The pictures** (pixels above 8 levels of 255, mean absolute difference; Linux in brackets):

| Pair | Pixels above 8 | Mean |
|---|---|---|
| before, before again | 0 (0) | 0.134 (0.17) |
| before, the dab | 40 619 (40 557) | 2.827 (2.83) |
| the dab, the stroke | 51 436 (51 217) | 3.167 (3.09) |
| before, erased | 0 (0) | 0.145 |
| the stroke, loaded | 0 (0) | 0.151 |

  Seen by the peer: after the dab, one roughly round patch of grey-brown gravel on the grassy brown slope, its edge
  irregular, no square tile and no seam; after the stroke, a band of green leafy forest floor with pale specks
  crossing the slope from top to bottom and passing UNDER the gravel, the patch staying gravel and the band showing
  on both sides of it. The loaded picture looks like the one after the stroke.
- **MCP conformance**: "2535 checks passed, 0 failed"; exit 0, 0 `VUID-`, 0 `[Error]`.

## Observations

- The numbers of the masks (points, zones, tiles, bytes, the two interpolated values to nine digits) are equal on
  the two systems, and the saved PNG files have the same sizes; the Linux files were not kept, their hashes were
  compared between macOS and Windows only (equal: run `2026-12-31-rtx-3500-ada-ground-mask-brush-validation`).
- The pose is the BODY 22 m above the ground: the eye's own height was not read back (`Camera.getActive()` gives no
  position); the counts of the two painted pairs within 0.5 % of Linux's say the view is the same.
- A run opened by `--enable-mcp=<port>` writes `mcp-endpoint-<port>.json`, not `mcp-endpoint.json`: the peer's
  first conformance launch looked for the second name and tested nothing.
- Not run: a windowed view, the Debug application (built only), any timing.

## References

- Run `2026-12-31-rtx-3070-ti-ground-mask-brush` (Linux, the reference); graphics doc `64-heightfield-masks.md`
  § The brush; item `multi-layer-splat-material`.
