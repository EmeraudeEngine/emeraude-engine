---
id: 2026-12-23-rtx-3500-ada-mass-follows-the-material-density-validation
title: The mass of a body whose material is still loading, on Windows - the declared density once the material is there
date: 2026-12-23
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB + Intel UHD Graphics"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (597.34), driver version 597.34, Vulkan 1.4.329"
build: Release (run); Release and Debug (compiled, MSVC)
heads:
  projet-alpha: main@1af2f841
  emeraude-engine: develop@96880932
  emeraude-base: develop@02a97008
idle: unknown (not reported for these launches)
supersedes: []
tags: [physics, mass, density, loading, windows]
---

# The mass of a body whose material is still loading, on Windows

## Goal

The fix measured on Linux (`2026-12-23-rtx-3070-ti-mass-follows-the-material-density.md`): does it build and give the same masses on Windows?

## Setup

- `game-logic`, `--window-less`, CEF off; `ConcreteBlock` is 0.5 m³ on `Walls/Cement009`. A copy of the data declares 2417 kg/m³ for that
  material (1208.5 kg expected, 500 kg at the default density).
- The mass: a temporary trace at the end of `AbstractEntity::updateEntityProperties()`, undone afterwards.

## Results

| Data | Entity | Masses in order (kg) |
|---|---|---|
| density 2417, first load | `ConcreteBlock139` | 500, **1208.5** |
| density 2417, after `reflexion-debug`, loaded again | `ConcreteBlock273` | 500, **1208.5** |
| as shipped | `ConcreteBlock139` | 500, 500 |

- The launch at 2417 kg/m³ had the validation layer loaded (`Insert instance layer "VK_LAYER_KHRONOS_validation"`): 0 `VUID-`, the reload
  included. Both launches exit 0; the one `[Error]`: no audio input device.
- Release and Debug: 0 error, 0 warning. clang-tidy 0 on the changed lines (3 TUs), cppcheck 0 (3 TUs).

## Observations

- Not run: a launch in Debug, the sphere generator, an authored mass, the code of before.

## References

- `docs/subsystems/physics/20-physical-material-and-contact.md` § *The mass that follows the matter*.
