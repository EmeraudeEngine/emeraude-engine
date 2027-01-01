---
id: 2027-01-01-rtx-3070-ti-scenes-from-json-and-unknown-names
title: "Several JSON scenes in one run, scene files opened again, unknown material names: before and after"
date: 2027-01-01
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release
heads:
  projet-alpha: main@98cba0e8
  emeraude-engine: develop@68748ef5 + local 59b945c1 (before), the same + the change of this run (after)
  emeraude-base: develop@aa9602c
  projet-alpha.data: main@7838898
idle: false (several instances side by side; nothing here is read from a clock)
supersedes: []
tags: [console, scene, json, materials, device-lost]
---

# Several JSON scenes in one run, scene files opened again, unknown material names: before and after

## Goal

Is the second JSON scene of a run accepted? Does a scene file open again, and two files of one name? Is an unknown material or image refused?

## Setup

- The downstream testbed, `--window-less --set-vk-layers=VK_LAYER_KHRONOS_validation`, own configuration, caches and ports, no demo active (`Stage.unloadAct(1)`).
- Scenes of boundary 50 m, a `Basic` ground, a camera. Files opened by `Core.openFiles()`; `demo` is also the name of a scene of the data store, loaded by a launch switch of the testbed.
- After, the materials ran on the `ScreenSpace` lane, 3 s apart; before, on the lane of the settings, 0.25 s apart.

## Results

| Case | Before | After |
|---|---|---|
| JSON scenes `One`, `Two`, `Three` in one run | the first; then `Failed to load scene definition !` | the three |
| `Two` again, then after its deletion | refused, refused | `already exists`, made |
| `{}` | refused | refused, twice, and no scene is left behind |
| A file opened, its scene deleted, opened again | opened | opened, with its new content (edited in between: not run before) |
| Another file of the same name in another folder | refused | opened |
| A file named as a scene of the store (`demo.json`) | refused | opened |
| The scene `demo` of the store | an empty scene `NoName` | the scene `Demo` |
| `setGround(NoSuchMaterial)` | `Ground set with material 'NoSuchMaterial'.` | `Unknown material 'NoSuchMaterial' (…). The ground was not changed.`, the picture the same |
| `createScene(…, NoSuchMaterial)` | the scene is made | refused, no scene |
| `addTexturedShape(…, NoSuchImage, …)` | not run (by reading: the default image) | refused |
| Known names: standard, file and layered materials, `default`, `Default`, a material made by the application | accepted | accepted |

- `tools/console-conformance.py`: 6962 checks, 0 failed. `tools/mcp-conformance.py`: 2582 checks, 0 failed.
- After, every launch: exit 0, 0 `VUID-`; the `[Error]` lines are those of the refusals.

## Observations

- Before, the deletion of a scene purged the container of its unused resources, the definitions included: a JSON scene was accepted again after it. No scene was deleted between the refused ones.
- The grounds of `createScene()` are dark under the sky `Miramar`: its ambient light is 5000 lx, the sky about 2000 nits. Not looked into.
- **The binary of before lost the graphics device** at the end of its series (exit code 98), after six `setGround()` 0.25 s apart: `Xid 13`, a shader read an unmapped address, 0 `VUID-` before. Seen once, not reproduced: item
  `graphics-device-lost-while-the-ground-is-replaced`.
- A JSON scene whose material is unknown keeps the default one, with a warning in the log: an invalid value of a definition reads as absent (owner ruling, 2026-09-30).

## References

- `docs/subsystems/console/10-9-json-scene-input.md`, `docs/ai-runtime-control.md` § Scene Creation via JSON.
