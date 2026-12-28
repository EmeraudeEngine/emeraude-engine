---
id: 2026-12-28-rtx-3070-ti-material-surface-definition
title: The description level of the materials (Material::SurfaceDefinition) compared with the head before
date: 2026-12-28
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics adapters (operating system): 2 | 'GA102 [GeForce RTX 3070 Ti]' (vendor 0x10de, device 0x2207, driver nvidia 620.70.10) | 'Raptor Lake-S GT1 [UHD Graphics 770]'"
build: Release
heads:
  projet-alpha: main@9feb5710
  emeraude-engine: develop@a735909e (before, built in a detached worktree) against develop@a735909e + the working tree of the lot (after, not committed when measured)
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@f10eeb6
idle: false (no build, no gate and no other instance during the runs; load average 6.8 when the first picture series started)
supersedes: []
tags: [ab, materials, family-level, surface-definition, standard-material]
---

# The description level of the materials (Material::SurfaceDefinition) compared with the head before

## Goal

`Material::SurfaceDefinition` becomes the only reader of the standard material format; `StandardResource` applies a
definition and `Component::Texture` is built from a declaration. Does a material read through it hold the same state,
and draw the same picture, as before?

## Setup

- Every launch: window-less (1280x720), `VK_LAYER_KHRONOS_validation`, its own configuration, cache and CEF folders,
  the settings never written, its own journal, ports 7780 / 17779.
- **States**: `light-and-shadow-debug`, then `Core.RendererService.getStandardMaterialState(name)` on every name
  `listResources("MaterialStandardResource")` answers, one JSON line per state, the files compared with `cmp`. The
  whole-store run under `MemoryMax=8G`, `MemorySwapMax=0`.
- **Proof files** (added with `--add-data-directory`): 40 standard materials written for the run, one per branch of the
  reader (each function as a value and as a texture, the maps, the keys of the top level, the physical material, the
  older keys `Diffuse` / `Specular` / `Shininess`, optional keys of a wrong type), and 10 which must be refused (a
  texture without a name, a normal / an albedo / a map / a subsurface thickness given as a value, an occlusion given
  as a colour, a specular factor given as a colour, a component which is no object, a `FlipNormalMapY` which is no
  boolean, no albedo at all). The 10 were read by the new binary ONLY: several are undefined behaviour in the binary
  of before (the error line read the name of a null texture).
- **Pictures**: two launches of each binary, alternated, 16 captures each, exposure pinned where given:
  `light-and-shadow-debug` with 12 crates carrying 12 of the proof materials (exposure 16, 0.008, 100), `relief`
  `technique=parallax` (exposure 8, 0.0035, 100), `labyrinth`. Pooled comparison: every picture of a side against its
  closest picture of the other side, mean absolute difference in levels of 255 and count of pixels beyond 4 levels.
- The "after" side was run twice: once before the analysers' fixes (the application split into one function per
  component, includes), once on the final binary. The figures below are the final binary's.

## Results

| States | Before | After |
|---|---|---|
| Whole store, names / states written | 3935 / 3934 (reference of the run of `getStandardMaterialState`) | 3935 / 3934, **identical to the byte** (6 955 344 bytes), 122.8 s, exit 0, 0 `VUID-`, 24 `[Error]` lines (the file material `Debug/ParticleRing`, as before) |
| 40 proof files, states written / refused | 37 / 3, exit 0, 0 `VUID-`, 32 `[Error]` lines | 37 / 3, **the 37 identical to the byte**, the same 3 refused, exit 0, 0 `VUID-`, 32 `[Error]` lines |
| 10 files to refuse | not run (undefined behaviour) | 0 / 10, each refused with its component named, exit 0, 0 `VUID-`, journal closed properly |

The 3 proof files both binaries refuse: `LegacyDiffuseColorSpecularColorNoShininess`,
`LegacyDiffuseColorSpecularColorShininess`, `LegacySpecularTextureInverted`, each with
`Error while parsing the specular component for PBR material '...' resource from JSON file !`.

| Pictures (32 against 32) | Mean of a launch: before 1, before 2, after 1, after 2 | After in before: mean abs min / median / max | Noise of one binary: median | 0 `VUID-` |
|---|---|---|---|---|
| `light-and-shadow-debug` + 12 proof crates | 102.5414, 102.5400, 102.5433, 102.5425 | 0.035 / 0.043 / 0.052 | before 0.050 and 0.095, after 0.090 and 0.050 | 4 launches of 4 |
| `relief`, parallax | 128.4578, 128.4527, 128.4538, 128.4574 | 0.0001 / 0.423 / 0.523 | before 0.539 and 0.533, after 0.458 and 0.458 | 4 of 4 |
| `labyrinth` | 42.9372, 42.9341, 42.9345, 42.9222 | 0.038 / 0.046 / 0.244 | before 0.058 and 0.064, after 0.042 and 0.049 | 4 of 4 |

No picture is equal to the bit across the builds (nor between two launches of one build). Every launch: exit 0,
journal closed properly; the captures folder back to its listing of before.

## Observations

- **The store exercises 14 (component, filling) pairs only**: albedo colour and texture, ambient occlusion,
  anisotropy value, emission texture, clear coat value, height, metalness value, normal, opacity texture, the
  reflectivity map, roughness value and texture, subsurface value. A byte-identical store proves nothing for the other
  branches: the proof files are what covers them. The state does not print a texture's usage (sRGB, normal map, flip):
  the pictures of the 12 crates are the only proof of it here.
- **The key `Specular` has two meanings** (same result before and after): the roughness reads it as the older
  format's specular, then the KHR_materials_specular reader reads the same block and refuses anything but a value.
  The three refused proof files are that. 5 store files hold `Specular`, all as a value beside a `Roughness`.
- **One crate is not drawn, by both binaries**: `RoughnessMetalnessTextures` asks for a second set of texture
  coordinates the crate geometry does not have (8 `[Error]` lines per launch, the same on both sides). A fault of the
  proof scene, not of either reader.
- **One `labyrinth` picture of the second "after" launch is apart** (capture 1 of 16: mean 42.747 against 42.91 to
  42.97 for the fifteen others, 7090 pixels beyond 4 levels against its closest "before" picture; the noise of the
  "after" side against itself shows the same 7118). The first run of the "after" side (the binary before the
  analysers' fixes) had none: worst picture 283 pixels. Not explained; one launch, one capture.
- The picture noise of `relief` between two launches of ONE binary (0.46 to 0.54) is ten times the others': its
  comparison bounds little.

## References

- Item `docs/todo/multi-layer-splat-material.md` (the six decisions of the lot).
- Graphics doc 61 § The description level; `docs/static-analysis-ledger.md`, row of 2026-12-28.
- Earlier runs: `2026-12-28-rtx-3070-ti-material-surface-level`, `2026-12-28-multi-material-surface-level-validation`.
