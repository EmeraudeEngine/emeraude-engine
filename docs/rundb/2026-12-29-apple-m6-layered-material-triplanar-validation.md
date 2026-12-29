---
id: 2026-12-29-apple-m6-layered-material-triplanar-validation
title: The triplanar layers of the layered material, verified on macOS
date: 2026-12-29
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@07aee930
  emeraude-engine: develop@fea3c085
  emeraude-base: develop@eed2a2b
  projet-alpha.data: main@e3df506
idle: not reported (no frame rate was measured; the milliseconds quoted are log values)
supersedes: []
tags: [validation, macos, moltenvk, layered-material, triplanar, tangent-frame, terrain, arm64]
---

# The triplanar layers of the layered material, verified on macOS

## Goal

The generated GLSL of a triplanar layer (`2026-12-29-rtx-3070-ti-layered-material-triplanar`) had only been
compiled and drawn on one NVIDIA device: does it compile to MSL through MoltenVK, does the terrain draw its rock
without a defect, are the numbers of the terrain those of Linux? Recorded from the peer session's report, its
lines quoted.

## Setup

The four heads above, trees clean before and after. Release, Debug and the ASan application tree built; the base
suite in Release and under ASan / UBSan; `GATE_SINCE=HEAD~1 python3 tools/gate/gate.py commit`; `-fsyntax-only
-Wdocumentation -Werror` on the touched units and those including the touched headers. Two launches of the
testbed's `terrain` with `day-duration=100000,start-phase=25`, window-less, the validation layer proven inserted:
A no other option, B `forest=false`. In B, three rock faces of 58 degrees each from 45 m and 15 m (the poses of
the Linux run), plus two wider views; each compared with the same pose taken just before the pull, on the previous
heads (the rock on the coordinates).

## Results

- Builds: Release, Debug and the ASan application tree, exit 0, 0 error, 0 warning (the last one not launched).
- Base suite, Release and ASan / UBSan, the same line in both: "3189 passed, 0 failed, 5 skipped, 0 sanitizer
  report(s), 0 bad exit(s); 3194/3194 tests ran" (one test less than Linux's 3195, as before). The filter
  `AnimationPlaybackWrap.*:AnimationJointPose.*:AnimationCrossFade.*`: "[  PASSED  ] 22 tests." in both trees.
- Gate: exit 2 by the `ENV` of "build (clang)" alone (no clang ASan tree on that machine, as before). clang-tidy
  5 TU(s), 0 finding(s) on the changed lines; cppcheck engine 3 TU, base 2 TU, 0 finding(s); the template guard 0
  missing; every other step OK. include-what-you-use judged nothing ("11 touched shared file(s) not judged here:
  Linux decides for them").
- `-fsyntax-only`: 25 units, 0 failed.
- Both launches: exit 0, 0 `VUID-`, 0 `[Error]`, the journal closed, the two lines "Layer 5 / Layer 6
  ('Rocks/Rocks020') of the layered material 'Grounds/TerrainLayers' does not take from its material:
  Reflection.", no "Unable to compile".
- A, equal to Linux to the unit: 2049 x 2049, 308774 raised (7.35456 %), 220735 stretches, 1971.81 km, 1295789
  points (in 521 ms); 678121 trees, 19874 cells, 20789 entities, 55365 visuals; woodland threshold 0.374078 for
  ~897936; left bare 1007660 / 2794823 / 634104 / 698732 / 10739; forest floor 2315267 points, 13.7933 %. B: the
  same Drainage line (523 ms).

**The pictures**

- The three faces are green-grey rock filling the frame. The grain which ran down the slope has no such direction
  now; the highlight follows the relief.
- By a pixel count over the eight pictures: 0 magenta, 0 black, 0 white pixel. By eye: no square, no hard line
  where planes meet, no relief lit from the wrong side, no mirrored or turned neighbour.
- Face 3 from 45 m: dark upright bands, nearly straight, around x = 200 and x = 340 in the upper left. They are
  the repeated tile, not a plane border: the rock's image is darker over part of its width (column means 67 to 86
  of 255), its edges wrap cleanly, and the brightness by column at that place is almost the same in the picture
  of before. The bands read more clearly now that the image stands upright on the wall.
- **Softer relief, from 15 m**: local contrast (deviation from a 6-pixel blur, over the mean) goes from 32.7 to
  26.5 % on face 1, 21.3 to 14.2 % on face 2, 20.6 to 16.7 % on face 3. One capture each, auto exposure (the means
  agree within 2 %), and part of the figure of before was the stretch itself. On face 2, around the pixel
  (900, 280), fine crossed scratches show instead of cracks: blended rock, not broken.
- Borders: the cliff of face 3 seen from (1290, 690, -960), and a wide view from (600, 800, -200): rock against
  grass, earth and gravel lies as before; only the inside of the rock changed.

Captures: 5089 before, 20 added (8 of them the reference pictures), 20 deleted (each proven by sha256), back to
the listing of before.

## Observations

- Face 2 is the diagonal one (its slope points between the world's X and Z): there the two upright planes weigh
  the same and the level one a little, so every pixel is the average of two or three reads of the rock. A sum of
  images which do not match loses contrast: that is the softness, and it is largest exactly where it was measured
  largest. Faces 1 and 3 mostly face one axis.
- The dark bands are the picture of the rock itself, repeated: the repetition item, not this lot.

## Not run

The box whose coordinates equal the projections; the refusals; any animation at run time; frame rate; TSan;
`drainage=false`, `ground=mud`; the texture bake tool; a moving camera; Windows.

## References

- `docs/subsystems/graphics/63-layered-materials.md` § The triplanar layers and § Known gaps; the Linux run
  `2026-12-29-rtx-3070-ti-layered-material-triplanar`; the item `multi-layer-splat-material`.
