---
id: sfx-volume-setting-is-never-read
title: The sound-effects volume (Core/Audio/SFXVolume) is declared and never read
status: open
priority: high
scope: src/Audio (Manager, Source), src/SettingKeys.hpp
opened: 2026-12-29
tags: [audio, settings, defect, mobile-duel]
---

# The sound-effects volume (Core/Audio/SFXVolume) is declared and never read

## Why

`src/SettingKeys.hpp:212` declares `AudioSFXVolumeKey` ("Core/Audio/SFXVolume", default 0.6) beside the master and the music
volumes. Nothing reads it: `Audio::Manager` reads the master one, `Audio::TrackMixer` the music one. A user can lower the
music alone, never the effects alone, and a value written by hand changes nothing, with no line in the log.

Unreal Engine 5 (Sound Classes) and Unity (AudioMixer groups) both have a volume per category. The engine is BELOW them.

Found by reading the code (2026-12-29), not by a run.

## What remains

- Apply the setting to every sound that is not music. The gains are written at several sites: `Scenes/Component/SoundEmitter.cpp`
  (the emitter and its one-shot voices), `Scenes/Scene.cpp`, `Audio/Ambience.cpp`, `Audio/AmbienceChannel.cpp`, the default
  source of `Audio/Manager.cpp`. One place should hold the factor, not each site.
- A setter and a console command beside the master's, so a change is heard at once.
- Prove it: the same effect recorded at two values of the setting, the music unchanged.

To decide with the owner:

- whether the ambience follows the effects' volume or has its own;
- the default: applying 0.6 makes every effect quieter than today in every application (1.0 keeps today's level).

## ⚠️ Traps

- `Source` keeps a previous gain for its mute (`AL_GAIN` read back): the factor must not be applied twice when it returns.
- The music goes through `Source::setGain()` too (`TrackMixer`): a factor put blindly in that function lowers the music.

## References

- `docs/subsystems/audio/02-audio-specific-rules.md`, `docs/subsystems/audio/14-soundemitter-one-shot-voices.md`.
