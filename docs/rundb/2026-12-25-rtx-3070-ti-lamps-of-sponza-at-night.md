---
id: 2026-12-25-rtx-3070-ti-lamps-of-sponza-at-night
title: The lamps of sponza at night, forward against the depth resolve - the daylight comparison proved nothing
date: 2026-12-25
kind: validation
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@10693c09
  emeraude-engine: develop@300ef544 (the working tree held the imposter lot of the same day, which does not touch these passes)
  emeraude-base: develop@4dd1a6b
idle: true (the desktop session was open)
supersedes: []
tags: [lighting, validation]
---

# The lamps of `sponza` at night

## Goal

The run `2026-12-25-rtx-3070-ti-light-passes-without-a-margin` compared the lamps of `sponza` between the forward pass and the depth resolve by day. Did it look at the lamps?

## Setup

`sponza`, ray-traced lane, `--window-less` 1280×720, the post-processing off, the sun switched off, f/2.8, 1/30 s. By night `sun=animated,day-duration=40`. Two resolves and two
forwards, alternated, then every lamp off.

## Results

- **By day the lamps are 0.2 % of the light of the picture**: that comparison could not see one missing.
- At night they are 99.2 % of it, 29 % of the pixels lit, none saturated. The light drifts meanwhile: the second resolve has 4.8 % less than the first, and 0.095 % of the
  lit pixels under half of it.
- The first forward against the mean of the two resolves: energy 1.017, 0.016 % of the pixels under half. On the third of the lit pixels which drifted by less than 2 %: 1.003, 0.024 %.

## Observations

- No missing light beyond the drift. The drift of the lamps between two captures was not looked into; the night run of the Apple M6, which drifts less, is the
  better proof (energy 1.0006 and 0.9998).
- The table "The lamps of `sponza`" of the run above proves nothing, neither way.

## References

- `2026-12-25-apple-m6-relief-lot-validation`; graphics topic 38.
