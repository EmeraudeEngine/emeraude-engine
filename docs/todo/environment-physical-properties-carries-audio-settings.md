---
id: environment-physical-properties-carries-audio-settings
title: EnvironmentPhysicalProperties carries two audio rendering settings (Doppler factor, distance model)
status: open
priority: unranked
scope: Physics/EnvironmentPhysicalProperties, Audio
opened: 2026-12-17
tags: [physics, audio, architecture]
---

# EnvironmentPhysicalProperties carries two audio rendering settings (Doppler factor, distance model)

## Why

Found by the audit of the physical properties (2026-12-17, item `physical-material-carries-the-contact`): beside the
gravity, the atmospheric density, the planet radius and the speed of sound (physical quantities of the environment),
`EnvironmentPhysicalProperties` holds the Doppler factor and the distance model of the sound attenuation — choices of the
audio rendering, not properties of the world.

## What remains

- Move the Doppler factor and the distance model to the audio side (the audio manager's or the scene's audio settings);
  the speed of sound stays (physical). List their readers first; keep the defaults.

## References

- `src/Physics/EnvironmentPhysicalProperties.hpp`.
