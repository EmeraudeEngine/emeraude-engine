# Audio System


Context for developing the Emeraude Engine 3D spatial audio system.


## Where the content is (router)

> ⚠️ This file is a ROUTER since 2026-09-27: its sections were moved VERBATIM to
> `docs/subsystems/audio/`, one file per topic (a very large section is a folder, one file per
> sub-topic). **Read only the file(s) matching the task** — never the whole folder. A reference
> elsewhere to "`src/Audio/AGENTS.md` § <Section>" means the row of that title below.

| Section | File | Size |
|---|---|---|
| Module Overview | [`docs/subsystems/audio/01-module-overview.md`](../../docs/subsystems/audio/01-module-overview.md) | 1 KB |
| Audio-Specific Rules | [`docs/subsystems/audio/02-audio-specific-rules.md`](../../docs/subsystems/audio/02-audio-specific-rules.md) | 1 KB |
| Development Commands | [`docs/subsystems/audio/03-development-commands.md`](../../docs/subsystems/audio/03-development-commands.md) | 1 KB |
| Important Files | [`docs/subsystems/audio/04-important-files.md`](../../docs/subsystems/audio/04-important-files.md) | 1 KB |
| Development Patterns | [`docs/subsystems/audio/05-development-patterns.md`](../../docs/subsystems/audio/05-development-patterns.md) | 2 KB |
| Critical Points | [`docs/subsystems/audio/06-critical-points.md`](../../docs/subsystems/audio/06-critical-points.md) | 2 KB |
| SoundResource Default/Fallback Sound | [`docs/subsystems/audio/07-soundresource-default-fallback-sound.md`](../../docs/subsystems/audio/07-soundresource-default-fallback-sound.md) | 1 KB |
| MusicResource Default/Fallback Music | [`docs/subsystems/audio/08-musicresource-default-fallback-music.md`](../../docs/subsystems/audio/08-musicresource-default-fallback-music.md) | 2 KB |
| TrackMixer (Jukebox) | [`docs/subsystems/audio/09-trackmixer.md`](../../docs/subsystems/audio/09-trackmixer.md) | 9 KB |
| SoundfontResource (SF2 Sample Banks) | [`docs/subsystems/audio/10-soundfontresource.md`](../../docs/subsystems/audio/10-soundfontresource.md) | 2 KB |
| Recorder (Loopback Audio Capture) | [`docs/subsystems/audio/11-recorder.md`](../../docs/subsystems/audio/11-recorder.md) | 2 KB |
| ExternalInput (Microphone Capture) | [`docs/subsystems/audio/12-externalinput.md`](../../docs/subsystems/audio/12-externalinput.md) | 3 KB |
| MusicResource MIDI/Soundfont Integration | [`docs/subsystems/audio/13-musicresource-midi-soundfont-integration.md`](../../docs/subsystems/audio/13-musicresource-midi-soundfont-integration.md) | 2 KB |
| SoundEmitter one-shot voices, the clean source pool, Scene world sounds | [`docs/subsystems/audio/14-soundemitter-one-shot-voices.md`](../../docs/subsystems/audio/14-soundemitter-one-shot-voices.md) | 4 KB |
| The listener's medium: the sound under a sea (muffled, reverberating), the microphone stated every cycle | [`docs/subsystems/audio/15-the-listeners-medium.md`](../../docs/subsystems/audio/15-the-listeners-medium.md) | 6 KB |
| Music is streamed by the track mixer: the ring of buffers, the position / seek / loop / end the mixer does itself, the playable contract merged into SoundResource; the playlist is a list of names (two tracks decoded, not the playlist) | [`docs/subsystems/audio/16-music-streaming.md`](../../docs/subsystems/audio/16-music-streaming.md) | 11 KB |
| The volumes: master, effects, ambience, music; the family of a source (`SoundFamily`), how a volume reaches a playing sound | [`docs/subsystems/audio/17-the-volumes.md`](../../docs/subsystems/audio/17-the-volumes.md) | 3 KB |
