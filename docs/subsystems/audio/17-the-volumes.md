# The volumes — master, effects, ambience, music

Owner decisions of 2027-01-02 (defect `sfx-volume-setting-is-never-read`): the ambience has its own volume, every volume starts at 1,
the console reads and sets them all, and the engine never writes them in the settings.

| Volume | What it covers | Setting (default) | C++ | Who holds it |
|---|---|---|---|---|
| master | everything | `Core/Audio/MasterVolume` (0.75) | `Audio::Manager::setMainLevel()` | the OpenAL listener's gain |
| effects | the sources of `SoundFamily::Effects`: world sounds, emitters, `Manager::play()` | `Core/Audio/SFXVolume` (1) | `Audio::Manager::setFamilyVolume()` | each source, by its family |
| ambience | the sources of `SoundFamily::Ambience`: a scene's `Audio::Ambience` (loop and random sounds), the sound of being under water | `Core/Audio/AmbienceVolume` (1) | `Audio::Manager::setFamilyVolume()` | each source, by its family |
| music | the two tracks of the mixer | `Core/Audio/MusicVolume` (0.5) | `TrackMixer::setVolume()` | the track mixer ([`09-trackmixer.md`](09-trackmixer.md)) |

Until 2027-01-02 `Core/Audio/SFXVolume` was declared (default 0.6) and read by nothing: the effects played at 1 whatever it said.

## The family of a source

- `Audio::Manager::requestSource(family)` takes the family: no default, whoever asks for a source says what it will play.
- A `SoundEmitter` plays effects; `SoundEmitter::setFamily(SoundFamily::Ambience)` for a waterfall, a wind placed in the world. It
  applies at once to the emitter's own sound and to its one-shot voices.
- The music is no family: it is streamed by the track mixer on its own two sources, which fade by reading their gain back.

## How it applies

- A `Source` keeps its OWN gain (`gain()`, `setGain()`) and the volume of its family apart; OpenAL receives the product
  (`Source::applyGain()`). `gain()` answers what was set, never the product: a fade or a mute is not applied twice.
- The two bounds (`AL_MIN_GAIN`, `AL_MAX_GAIN`) are multiplied too. OpenAL holds the gain between them AFTER the distance: without
  it, an emitter of gain 3 heard close by stays at its maximum of 1 and does not follow the volume.
- `setFamilyVolume()` goes over the whole pool under `m_sourcePoolMutex`, then the default source: a playing sound follows at once.
  The default source is created, played and destroyed under that lock too (`play()` read it without it until 2027-01-02).
  The gain of a source has its own lock (`m_gainAccess`), always taken after the pool's.
- A muted source stays muted when its gain or its volume changes (`setMuteState(false)` gives the last gain back).

Measured on recorded tones (Linux, 2027-01-02, run
[`2027-01-02-rtx-3070-ti-volumes-per-family`](../../rundb/2027-01-02-rtx-3070-ti-volumes-per-family.md)): each volume changes its
own sounds alone, in the stated ratio, on a playing sound; the level at the defaults is the one of before. To repeat it, three pure
tones at once and a projection on each frequency separate what a mix adds up. `setMuteState()` has no caller: read, not run.

## Unreal Engine 5 and Unity

Both let the game declare as many groups as it wants (Sound Classes and their mixes; AudioMixer groups with exposed parameters). Here
the list is fixed: **below them, accepted by the owner** (2027-01-02). A new family is one enumerator of `SoundFamily`, which the
compiler then asks for in each `switch`, its setting and its member in `Audio::Manager`.

## Console

`Core.AudioManagerService.getVolumes()` answers the four as JSON; `setVolume(volume, level)` sets `master`, `effects`, `ambience` or
`music`, from 0 to 1, and answers the four. Nothing is written in the settings: a trial in the console does not change the next launch.
An application that has a sound page writes the keys itself when the player validates it.
