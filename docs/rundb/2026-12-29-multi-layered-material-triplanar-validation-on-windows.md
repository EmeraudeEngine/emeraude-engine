---
id: 2026-12-29-multi-layered-material-triplanar-validation-on-windows
title: The triplanar layers of the layered material, verified on Windows on two devices
date: 2026-12-29
kind: validation
machines:
  - hardware: "Laptop, Intel Core i7-13850HX 20 cores / 28 threads, 80 GB, GPU NVIDIA RTX 3500 Ada Generation Laptop 12 GB"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
  - hardware: "The same laptop, its integrated GPU Intel RaptorLake-S Mobile Graphics"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'Intel(R) RaptorLake-S Mobile Graphics Controller' (Integrated GPU device, vendor 0x8086, device 0xa788), driver 'Intel Corporation' (101.7095), driver version 101.7095, Vulkan 1.4.323."
build: Release
heads:
  projet-alpha: main@07aee930
  emeraude-engine: develop@fea3c085
  emeraude-base: develop@eed2a2b7
  projet-alpha.data: main@e3df506d
idle: not reported (no frame rate was measured; the milliseconds quoted are log values)
supersedes: []
tags: [validation, windows, msvc, nvidia, intel-igpu, layered-material, triplanar, tangent-frame, terrain]
---

# The triplanar layers of the layered material, verified on Windows on two devices

## Goal

Does the generated GLSL of a triplanar layer (`2026-12-29-rtx-3070-ti-layered-material-triplanar`) build under
MSVC and draw the same rock on an NVIDIA and on an Intel device, with the numbers of Linux? Recorded from the peer
session's report, its lines quoted.

## Setup

The four heads above, trees clean before and after, reconfigured. MSVC 14.44, `/W4 /WX`, Release and Debug; the
base suite in Release and under MSVC ASan; `GATE_SINCE=HEAD~1 python3 tools/gate/gate.py commit`. Three launches
of the testbed's `terrain` with `day-duration=100000,start-phase=25`, window-less, own ports and folders, the
validation layer proven inserted: A (no other option) and B (`forest=false`) on the NVIDIA device, B on the Intel
one. In B, three rock faces of 58 degrees each from 45 m and 15 m (the poses of the Linux run), and two wider
views beside the pictures of the previous heads.

## Results

- Builds: Release 0 error, 0 warning; Debug 0 error, 0 warning.
- Base suite: "tests-release: 23 shards, 23 s — 3185 passed, 0 failed, 6 skipped, 0 sanitizer report(s), 0 bad
  exit(s); 3191/3191 tests ran"; "tests-asan: 28 shards, 252 s — 3185 passed, 0 failed, 6 skipped, 0 sanitizer
  report(s), 0 bad exit(s); 3191/3191 tests ran" (four tests less than Linux's 3195, as before). The filter
  `AnimationPlaybackWrap.*:AnimationJointPose.*:AnimationCrossFade.*`: 22 passed in both.
- Gate: exit 0. clang-tidy 21.1.6: 5 TUs, 0 finding on the changed lines; cppcheck 3 + 2 TUs, 0 finding;
  include-what-you-use and the clang build N/A on that OS; every other step OK.
- Each of the three launches: 'Insert instance layer "VK_LAYER_KHRONOS_validation"'; scene loaded, exit 0,
  0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, "Log file closed properly", no "Unable to compile shader"; the two
  lines "Layer 5 / Layer 6 ('Rocks/Rocks020') of the layered material 'Grounds/TerrainLayers' does not take from
  its material: Reflection.".
- A, equal to Linux to the unit: "Drainage: 2049 x 2049 points of the relief (8 m apart), 308774 raised to let
  the water out (7.35456 %), 220735 stretches of bed traced (from the rain of more than 1 ha), 1971.81 km, 1295789
  points of the ground's mask 3 painted (4 m apart) in 1256 ms."; 678121 trees in 19874 cells, 20789 entities,
  55365 instanced visuals; woodland threshold 0.374078 for ~897936 standable nodes; left bare 1007660 / 2794823 /
  634104 / 698732 / 10739.
- `[Warning]` lines: 15 "Slow pipeline creation: … (a pipeline cache MISS)" on the first launch of each device,
  182 to 274 ms each on the NVIDIA device, 542 to 806 ms each on the Intel one; none on the second launch on the
  same cache. No first-launch figure of the former shader exists to compare with.

**The pictures** (B, the three faces, 45 m and 15 m, both devices)

- Green-grey rock fills the frame, no grain running down the slope, the highlight follows the relief.
- 0 magenta, 0 pure black, 0 pure white pixel in the 9 frames of each device. By eye: no hard line where two
  planes would meet, no relief lit from the wrong side, no rock mirrored or turned between neighbouring faces.
- NVIDIA against Intel, same poses, pixels whose largest channel difference is above 32 / 255: 0 on five of the
  six rock frames, 1 on the other; mean difference 0.8 to 1.3 / 255.
- Face 3 from 45 m, both devices: straight upright bands, light on the left and dark on the right, around x = 200,
  325 and 480 in the upper half of the frame, regular. Not a seam: the rock's image wraps cleanly in U and V and
  goes from light to dark near u = 0.22 (column means 84 then 67, over 64 of 1024 columns), so each repeat shows
  an upright band.
- The pitch of the light patches on face 3 is about 150 pixels from 45 m and about 490 from 15 m: one tile size
  at both distances.
- Borders, from (600, 800, -200) looking at (-200, 300, -800) and from (300, 420, -500) looking at
  (-100, 250, -700): rock, earth and grass meet as before to the eye. Pixel by pixel some of the grass class moved
  (4002 to 14359 pixels of 921600), an edge that moved not being separated from noise or colour.

Captures: 30 added, 30 deleted (each by the sha256 of its copy), the folder back to its 4432 names.

## Observations

- **What repeats at 45 m is the 16 m tile, not the far one.** A tile of 150 pixels is 0.21 of the height of a
  720-pixel view: above twice `FarTileSize` (0.08), where the near scale is drawn alone (doc 63 § The far scale
  and the variation). By that pitch the far tile (80 m) begins to show from about 59 m on that view (a 16 m tile
  under 0.16 of the height) and is alone from about 118 m (under 0.08). The observation "repeated at the far tile" written in the macOS run of the same day
  (`2026-12-29-apple-m6-layered-material-triplanar-validation`) named the wrong tile; its measurements stand.
- The upright bands are the image itself (a light-to-dark step across its width), now standing upright on a wall
  where the coordinates stretched it: a property of that rock image under any untwisted projection.
- The same picture on two vendors within 1.3 / 255 on average: the generated program has no vendor-dependent path
  seen here.

## Not run

A on the Intel device; frame rate; `drainage=false`, `ground=mud`; the proof assets of the box and the refusals;
the skeletal cross-fade at run time; the MCP conformance; the Debug application at run time; AMD.

## References

- `docs/subsystems/graphics/63-layered-materials.md` § The triplanar layers and § Known gaps; the Linux run
  `2026-12-29-rtx-3070-ti-layered-material-triplanar`; the item `multi-layer-splat-material`.
