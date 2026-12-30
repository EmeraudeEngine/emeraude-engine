---
id: 2026-12-30-rtx-3070-ti-joint-followers-and-set-angles
title: The pose after the logic, the nodes that follow a joint, the rotations that are set
date: 2026-12-30
kind: test-series
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release
heads:
  projet-alpha: main@c53d1b0d + the working tree of the lot (the read-back series: main@c3e4c931 + the working tree)
  emeraude-engine: develop@c059e714 + the working tree of the lot (the read-back series: develop@86fc753e + the working tree)
  emeraude-base: develop@a7e897b + the working tree of the lot
idle: false (builds and analysers ran beside it; every value is read per logic cycle, none is a duration)
supersedes: []
tags: [animation, skeletal, scenes, joint, rotation, determinism]
---

# The pose after the logic, the nodes that follow a joint, the rotations that are set

## Goal

Is an order the application gives in a logic cycle drawn with that cycle? Does what a joint holds stay on it, in glTF and FBX, and fall with the
speed of the hand when it is let go? Does a rotation that is set give that rotation, over several turns? Does the physics stay the same to the bit?

## Setup

- `./projet-alpha --load-demo animation-debug --demo-options model=held-objects` or `model=turning-parts`, `--window-less
  --set-vk-layers=VK_LAYER_KHRONOS_validation`, own configuration, cache and CEF directories, ports of its own.
- Temporary traces (removed since) wrote the places at every logic cycle. The expected ones of `held-objects` come from Blender, for the same
  frames of the same file.
- `city`, `cells-per-side=8,record=true,revenants=N`: a 15 s drive through injected keys, then three replays side by side.
- The pause: two pictures 3 s apart, the ray-traced lane selected.

## Results

| Question | Measured |
|---|---|
| Orders of the application drawn in their own cycle | 60 of 60; one cycle late before the lot |
| Objects under a bone, against Blender | within 0.5 mm, scales kept, glTF and FBX |
| An object let go | leaves at −1.02 m/s, the speed of the hand; falls; is taken again by the other character |
| Two attachments in a chain | 0 gap at every cycle |
| A wheel turned by `LocalZAngle` | 2.04 turns, 0.7492 to 0.7515° per cycle (0.75 asked), its axis off by 0.0006° at most |
| Cabins that keep `WorldRotation` | place within 7e-06 m, scales 1.0 |
| Wrong values (another type, not finite, null quaternion) | 6 refused of 6, nothing moved, one error each |
| The entities built from 8 files (glTF, FBX) and 3 animation scenes, before and after the scene builder was split | the same names, parents and components in all 11 |
| Paused, 3 s apart | 3 pixels over 16 / 255 (the noise of the temporal effects); 123 238 between running and paused |
| Replay of `city` without revenants | the same digests as the recording on all common cycles (276, 335 and 449) |
| Replay of `city` at its default size, 4 revenants waiting out of range | the same digests on all 951 cycles |
| Replay of `city` at side 8 with 4 and 12 revenants, which fight at once | differs from the recording at scene cycle 1, with the binary of before the lot too |

Every launch: exit 0, 0 `VUID-`. `[Error]`: 0, except the refusals asked for and the replays that diverge.

The two parsers the lot split, under libFuzzer with ASan and UBSan, 46 s each from the demo's files: FBX 301 725 inputs, glTF 178 476, no crash.

## Observations

- Fights do not replay: their draws are not seeded, a known item of the testbed. The runs of 2026-12-18 (`2026-12-18-rtx-3070-ti-city-replay-determinism`)
  had their revenants out of range, as the default size has here.
- An object let go inside the shape of who held it is pushed out at about 0.65 m/s: no pair of bodies can ignore each other.

## References

- Animations doc 02 § The moment of the pose and § Turning a node or a static entity; scenes doc 31.
