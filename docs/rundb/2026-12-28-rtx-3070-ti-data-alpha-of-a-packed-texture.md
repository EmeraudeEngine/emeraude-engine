---
id: 2026-12-28-rtx-3070-ti-data-alpha-of-a-packed-texture
title: The height in the alpha of a packed data texture is no longer read as an opacity
date: 2026-12-28
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics adapters (operating system): 2 | 'GA102 [GeForce RTX 3070 Ti]' (vendor 0x10de, device 0x2207, driver nvidia 620.70.10) | 'Raptor Lake-S GT1 [UHD Graphics 770]'"
build: Release
heads:
  projet-alpha: main@9feb5710
  emeraude-engine: develop@e3d9a93f (before) against develop@fffd2f70 + the working tree of the lot (after, not committed when measured)
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@f10eeb6
idle: false (no build, no gate and no other instance during the runs)
supersedes: []
tags: [ab, textures, packing, mip-chain, alpha, materials]
---

# The height in the alpha of a packed data texture is no longer read as an opacity

## Goal

The mip chain handled the alpha of every BC7 texture as an opacity. The packed Data texture keeps a height there.
Does a height with holes change the occlusion and the roughness packed beside it, and does
`TextureResource::Usage::dataAlpha` stop it?

## Setup

- `light-and-shadow-debug`, window-less 1280x720, `VK_LAYER_KHRONOS_validation`, exposure pinned (16, 0.008, 100),
  each launch with its own EMPTY cache folder; a crate added by
  `Core.SceneManagerService.addMesh("AlphaProof/<crate>", "ProofCrate", 0.0, 1.6, 3.0, 3.0)`, 4 captures a launch,
  their mean compared over the crate's face (255 x 255 pixels).
- The material (added with `--add-data-directory`): albedo a grey colour, `AmbientOcclusion` a 512 px checker
  (40 / 255), `Roughness` 512 px stripes (40 / 255), metalness 0, `Height` a 512 px map of two halves with
  `"Scale": 0.0` (the height itself draws nothing). The packer makes ONE Data texture of the three maps:
  `Packed/Data/AlphaProof/Checker.r|AlphaProof/Stripes.r|#255|AlphaProof/HalfHeight.r`.
- Three heights: `0 / 255` (holes at 0), `1 / 255` (a binary mask too: holes under the cutoff), `128 / 200` (graded,
  no hole: the control, where the old and the new chain do the same).
- Before: a binary of engine `e3d9a93f` kept from an earlier comparison (the texture path is the one of `fffd2f70`).

## Results

Mean absolute difference over the face, in levels of 255 (the largest of the three channels per pixel), and the
pixels beyond 3 levels of 65 025:

| Compared | Mean | Max | Pixels > 3 |
|---|---|---|---|
| Control, before against after | 0.229 | 2.0 | 0 |
| After, height 0 / 255 against the control | 0.228 | 2.0 | 0 |
| After, height 1 / 255 against the control | 0.224 | 2.0 | 0 |
| Before, height 0 / 255 against the control | 1.048 | 7.0 | 3736 |
| Before, height 1 / 255 against the control | 1.099 | 7.0 | 4100 |
| Before, 0 / 255 against 1 / 255 | 0.195 | 2.0 | 0 |
| Two captures of one launch (the noise) | 0.11 to 0.13 | 3 | 0 |

Six launches: exit 0, 0 `VUID-`, 0 `[Error]`; the captures folder back to its listing.

## Observations

- The first control was wrong: a height of 1 / 255 is a binary mask as well (`AlphaCoverage::isBinaryMask()` counts
  the texels near 0 and near 255), and a binary mask's holes are the texels under the alpha test's cutoff, not at 0.
  The binary of before draws the same face with 0 / 255 and 1 / 255, which looked like "no defect" until a graded
  control was added.
- The change of the face is small in this scene (1 level in the mean, 7 at most): the lit crate shows the occlusion
  and the roughness weakly. The measurement proves the path, not the size of the defect on a real ground.
- Not measured: the height of the mip levels (a binary height was rescaled to hold a "coverage"), the uncompressed
  path, the bake tool's `--data-alpha`.

## References

- Graphics doc 39 § What the alpha of a texture means; `docs/caution-points.md` (the texture cache versions).
- Item `docs/todo/multi-layer-splat-material.md` (lot 1 of the layered material).
