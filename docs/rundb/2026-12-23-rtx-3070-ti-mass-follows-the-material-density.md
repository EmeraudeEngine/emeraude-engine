---
id: 2026-12-23-rtx-3070-ti-mass-follows-the-material-density
title: The mass of a body whose material is still loading - the default density for good before, the material's own after
date: 2026-12-23
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "NVIDIA 620.70.10. The ThreadSanitizer launches: the software device, llvmpipe (LLVM 19.1.7, 256 bits)."
build: Release under clang with AddressSanitizer (before and after, the same tree); GCC Release (after); Debug with ThreadSanitizer (after)
heads:
  projet-alpha: main@4898647c
  emeraude-engine: develop@4a2f8436 + this change, uncommitted (after); before, the binary built from the sources of 396d7798
  emeraude-base: develop@02a97008
idle: false (two or three instances of the series at a time)
supersedes: []
tags: [physics, mass, density, loading, concurrency]
---

# The mass of a body whose material is still loading

## Goal

Does a body of `Toolkit::generateCuboidInstance()` get the density its store material declares, when the material is asked for the first
time? Does an authored mass stay as it was?

## Setup

- The testbed, `--window-less --disable-cef`, each launch with its own configuration and cache folders.
- `game-logic`: its `ConcreteBlock` is a cuboid of 1 × 1 × 0.5 m (0.5 m³) on the store material `Walls/Cement009`, asked with
  `getResource()` on the line before. A copy of the data (`--data-directory`) adds `"PhysicalMaterial": {"Density": 2417}` to that
  material: 1208.5 kg expected, 500 kg at the default density.
- The mass read by gdb: a breakpoint on `BodyPhysicalProperties::setProperties(float, …)`, which prints its first argument when it is 500 or
  1208.5. The calls: the component's, the entity's when the component is linked, the entity's when the mesh is loaded.
- The authored masses: `tools/physics-bench.py` on `collision-debug`, 30 s, AddressSanitizer build before and after, compared cycle by cycle.

## Results

| `ConcreteBlock` | Before (kg) | After (kg) |
|---|---|---|
| first load, component / linked / mesh loaded | 500 / 500 / **500** | 500 / 500 / **1208.5** |
| the scene destroyed, another one, then loaded again | 500 / 500 / **500** | 500 / 500 / **1208.5** |
| the data as shipped (no density declared) | not run | 500 / 500 / 500 |

- After, the mass is right 0.2 to 0.4 s after the creation in GCC Release, 0.8 s under AddressSanitizer.
- The GCC Release build and the AddressSanitizer build agree, 0 `VUID-` with the validation layer proven loaded
  (`Insert instance layer "VK_LAYER_KHRONOS_validation"`, AddressSanitizer build), 0 AddressSanitizer report.
- `collision-debug`: 58 stations, 104400 station-cycles compared: 0 differing sample.
- ThreadSanitizer, `game-logic`, two launches: nothing in the cascade's physics, scenes nor materials. The first one reported three races in OpenAL
  Soft's effect states (a prebuilt library, `docs/caution-points.md`), the second none.

## Observations

- The item expected the second load of a scene to take the declared density. It does not when the first scene was destroyed: the material goes
  with it and is loaded again.
- Not seen here: the race on the density itself (ThreadSanitizer was not run on the code of before), a material already loaded when the body is
  created (its density is read at once, by reading of the code), a body without a material (no demo builds one).

## References

- `docs/subsystems/physics/20-physical-material-and-contact.md` § *The mass that follows the matter*; the item
  `toolkit-reads-the-density-of-a-material-still-loading`, closed by this change.
