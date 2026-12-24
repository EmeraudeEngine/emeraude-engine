---
id: tone-mapper-never-desaturates-highlights
title: The default tone mapper keeps a saturated colour saturated at any luminance
status: open
priority: unranked
scope: Graphics/Effects/Camera/ToneMapping
opened: 2026-12-24
tags: [tone-mapping, hdr, parity]
---

# The default tone mapper keeps a saturated colour saturated at any luminance

## Why

`ToneMapping::Operator::ACESFilmic`, the default, is K. Narkowicz's rational fit of the ACES RRT + ODT applied per
channel on linear sRGB, without the colour matrices (`Effects/Camera/ToneMapping.cpp`, `acesFilmic()`; its comment says
so). A per-channel curve moves no energy between channels: a saturated emitter (r, 0, 0) stays a pure red however
bright, and an orange turns into a pure yellow once its second channel reaches the shoulder. Nothing bleaches toward
white. Found by READING on 2026-12-24, while looking at the testbed's fire and explosion sprites (item
`fire-particles-show-blocky-red-squares-at-their-edge`); nothing measured yet.

**Parity** (`docs/agents/05-3-core-axioms.md` § Benchmark): Unreal Engine's filmic tone mapper and Unity HDRP's ACES
mode both run the curve in a wider working space with the transform's desaturation, so a bright saturated light goes
toward white (the "path to white"). On that point the engine is below both: fire, neon, lasers, coloured lamps, a low
sun.

**Owner decision (2026-12-24):** an item of its own, apart from the fire and explosion work — another operator moves
the picture of EVERY demo.

## What remains

- Measure first, at a PINNED exposure: a ramp of saturated emitters (red, orange, green, blue) from 1 to 100 000 nits
  through the current operator, then through each candidate.
- Candidates to show the owner with those captures: S. Hill's fit (the same curve between the ACES input and output
  matrices), AgX, the Khronos PBR Neutral tone mapper, a curve applied to the luminance with an explicit desaturation
  of the highlights.
- The owner decides between one more `Operator` value and a new default; a new default needs a before / after on the
  demos' reference poses.

## ⚠️ Traps

- The glare threshold is in nits and read BEFORE the tone mapper (`VeilingGlare`): it does not move with the operator.
- An auto-exposed frame settles nothing (graphics doc 13-12 § 35: suspect the exposure first).

## References

- K. Narkowicz, "ACES Filmic Tone Mapping Curve" (2016); S. Hill, the ACES fit with its input / output matrices
  (BakingLab).
- T. Sobotka, AgX; Khronos, "PBR Neutral Tone Mapper" (2024).
- Epic Games, Unreal Engine documentation, "Color Grading and the Filmic Tonemapper"; Unity, HDRP documentation,
  "Tonemapping" (Neutral, ACES, Custom).
