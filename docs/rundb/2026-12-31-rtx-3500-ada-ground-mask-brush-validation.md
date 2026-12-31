---
id: 2026-12-31-rtx-3500-ada-ground-mask-brush-validation
title: The brush of the terrain masks, verified on Windows
date: 2026-12-31
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel Core i7-13850HX, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (build not reported by the run)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@8c64dd8236514eaff4fd45186c3fb779899e1336
  emeraude-engine: develop@344102a00c58e7609e7a2e9e8ae6eee3bd1d2df2, with a local patch of src/Animations/SkeletonDescriptionResource.cpp (it did not build under MSVC; published since as 6cbbe3dd)
  emeraude-base: develop@207603fe675a3a7cf16489c8cc1fd6c9308c676f
  projet-alpha.data: main@7838898650c6c4fde6cedc702eb81d71101702d7
idle: not reported (nothing here is a timing)
supersedes: []
tags: [validation, windows, msvc, terrain, masks, layered-material, brush, console]
---

# The brush of the terrain masks, verified on Windows

## Goal

The masks of a terrain held in tiles and painted in place (run `2026-12-31-rtx-3070-ti-ground-mask-brush`) had been
compiled and run on Linux only. Do they build under MSVC (`/W4 /WX`), does the same series of commands give the same
numbers and pictures on an RTX 3500 Ada, and are the Windows forms of a path outside the saved masks refused?

## Setup

The protocol of the Linux run, sent to the Windows peer: the cascade built in Release and in Debug, the base suite
in Release and under MSVC AddressSanitizer; then the demo `terrain` of the testbed with
`forest=false,start-phase=25,day-duration=100000`, window-less (1280 x 720), the validation layer proven inserted,
folders and ports of its own, the exposure pinned (f/11, 0.008 s, ISO 100), free flight above the ground at
(782, 1752) looking at (770, 1738); the nine steps of the Linux run; then `tools/mcp-conformance.py`. The pictures
are compared on the crop (520, 150)-(1280, 720).

## Results

- **Build**: the engine head as published did NOT build: Release and Debug exit 2, the same 6 errors from one line
  of `src/Animations/SkeletonDescriptionResource.cpp` (a file of another lot), the first
  `error C3535` on `const auto * const number = std::ranges::find_if(numbers, ...)` over a `std::array`, then C2440,
  C2679, C2672, C2737, C3536; 0 warning. With the peer's patch of that file (a pointer filled by a range-for loop):
  Release and Debug exit 0, 1026 steps each, 0 error, 0 warning. The files of the brush needed nothing.
- **Base suite** (unmodified base): Release 3546 ran, 3540 passed, 6 skipped, 0 failed; under MSVC
  AddressSanitizer the same counts and 0 report (Linux: 3550 ran, 4 skipped; which tests differ was not listed).
- **The series**: exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, "Log file closed properly". Steps 1 to 7: the
  points, the zones, the masks (0.983823538 and 0.978431344 included), 4 207 then 4 210 tiles, 69 024 864 then
  69 074 016 bytes, all as on Linux. Bytes uploaded: 7 507 968, 7 508 140 (+172), 7 508 716 (+576), 7 509 464,
  12 752 344 (+5 242 880): the Linux numbers to the byte.
- **The saved set**: `mask-0.png` 16 447 bytes, sha256
  `8bc735e6eb25611e4d706d33ae212e135c6a2b5fcaa005f03f91494b4b81ac02`; `mask-3.png` 858 163 bytes, sha256
  `01d0e5ef578d82f69d588da72fd95d99220f2fd0b74aca1d45d4988a05d72c4a`: the hashes of the macOS run. Loaded then
  saved under another name: both pairs equal by sha256.
- **The refusals**: all refused, each with its sentence. As "is not a folder name of the saved masks !": by
  `saveGroundMasks`, `../outside`, `C:/Windows/Temp/outside-abs`, `//localhost/c$/outside-unc`; by
  `loadGroundMasks`, which reads the name through the same function, `C:\outside-abs`,
  `\\localhost\share\outside-unc`, `C:outside-rel`, `..\outside`, `sub\..\..\outside`. Nothing was written outside.
- **The pictures** (pixels above 8 levels of 255, mean absolute difference):

| Pair | The eye 22 m above the ground | The body 22 m above the ground | Linux |
|---|---|---|---|
| before, before again | 0, 0.18 | 0, 0.18 | 0, 0.17 |
| before, the dab | 43 572, 3.06 | 40 608, 2.86 | 40 557, 2.83 |
| the dab, the stroke | 54 630, 3.42 | 51 333, 3.18 | 51 217, 3.09 |
| before, erased | 0, 0.17 | not taken | 0 |
| the stroke, loaded | 0, 0.20 | not taken | 0 |

  Seen by the peer: after the dab, a round patch of grey and rust gravel on the brown grass slope, its outline
  ragged, following the texture and not a circle; after the stroke, a band of forest floor, green leaves on dark
  earth with pale stones, crossing from the top to the bottom of the slope and passing UNDER the gravel, which stays
  whole over it. No seam, no square tile edge.
- **MCP conformance**: "2535 checks passed, 0 failed.", exit 0; the instance: exit 0, 0 `VUID-`, 0 `[Error]`.

## Observations

- The pose of the Linux run is the player's BODY 22 m above the ground (the eye is 1.645 m higher): with the eye at
  22 m the painted pairs count 7 % more pixels; with the body there they agree with Linux within 0.3 %. A protocol
  which gives a height says of what.
- The same PNG bytes on macOS and on Windows: the masks and their writer give one file on two systems.
- The build break is the trap of `docs/caution-points.md` § *clang-tidy's `readability-qualified-auto` fix-it
  breaks MSVC on a `std::array` iterator*: GCC, clang and clang-tidy accept the line.
- Not run: the Intel device, a windowed view, any timing.

## References

- Run `2026-12-31-rtx-3070-ti-ground-mask-brush` (Linux, the reference) and
  `2026-12-31-apple-m6-ground-mask-brush-validation`; graphics doc `64-heightfield-masks.md` § The brush; item
  `multi-layer-splat-material`.
