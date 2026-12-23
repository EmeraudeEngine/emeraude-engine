---
id: 2026-12-23-apple-m6-mass-follows-the-material-density-validation
title: The mass of a body whose material is still loading, on macOS - the declared density once the material is there
date: 2026-12-23
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b02020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357"
build: Release (run); Release and Debug (compiled)
heads:
  projet-alpha: main@1af2f841
  emeraude-engine: develop@96880932
  emeraude-base: develop@02a97008
idle: unknown (not reported)
supersedes: []
tags: [physics, mass, density, loading, macos]
---

# The mass of a body whose material is still loading, on macOS

## Goal

The fix measured on Linux (`2026-12-23-rtx-3070-ti-mass-follows-the-material-density.md`): does it build and give the same masses on macOS?

## Setup

- `game-logic`, `--window-less --disable-cef`; `ConcreteBlock` is 0.5 m³ on `Walls/Cement009`. A clone of the data declares 2417 kg/m³ for
  that material (1208.5 kg expected, 500 kg at the default density).
- The mass: no debugger (it needs an administrator password there). One line added at the start of
  `BodyPhysicalProperties::setProperties(float, …)` in a scratch copy, linked into a COPY of the framework, loaded by
  `DYLD_FRAMEWORK_PATH`. Only the values 500 and 1208.5 were kept.

## Results

| Launch | Data | Masses in order (kg) |
|---|---|---|
| 1 | density 2417 | 500, 500, **1208.5** (0.412 s after the first) |
| 1, after `reflexion-debug`, loaded again | density 2417 | 500, 500, **1208.5** (0.173 s) |
| 2 | as shipped | 500, 500, 500 |
| 3 | density 2417 | 500, 500, **1208.5** (0.379 s) |

- Launch 4, the framework as built, the validation layer loaded (`Insert instance layer "VK_LAYER_KHRONOS_validation"`), the two scene
  changes: 0 `VUID-`; the mass was not read there.
- 4 launches, 4 exit codes 0, no crash report. The one `[Error]`: no audio input device.
- Release and Debug: 0 error, 0 warning. `-Wdocumentation` clean (3 TUs, both configurations). clang-tidy 0 on the changed lines (4 TUs, the
  testbed's one included), cppcheck 0 (3 TUs).
- include-what-you-use, 2 files: `BodyPhysicalProperties.hpp` (`<ostream>` for `<iosfwd>`, `<string_view>`), `AbstractEntity.cpp` (`<ranges>`
  removed). Linux asks for none of them: not applied.

## Observations

- Not run: the code of before, Debug, ThreadSanitizer, an authored mass (the physics bench).

## References

- `docs/subsystems/physics/20-physical-material-and-contact.md` § *The mass that follows the matter*.
