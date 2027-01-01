## Music is streamed by the track mixer (2026-11-27)

### Why

A loaded track was held TWICE: decoded in the music resource (`MusicResource::m_localData`, 16-bit PCM) and copied
whole into OpenAL, one buffer per chunk, when its load ended (`onDependenciesLoaded()`); `Source::play()` then queued
every buffer of the track on the source. With a playlist of 32 tracks loaded up front, the memory census counted
367 MiB of PCM (2026-10-03) and OpenAL held about as much again (not measured). One track plays at a time.

### The contract

- **A music resource holds samples and metadata, no OpenAL object.** Its load no longer calls OpenAL at all.
- **The track mixer owns the playback of a music**: `TrackMixer::TrackStream`, one per source (A and B, for the
  cross-fade) — a ring of `StreamRingSize` = 8 OpenAL buffers created by `onInitialize()` and deleted by
  `onTerminate()`, and the cursor in the music they are filled from. With the default chunk
  (`Core/Audio/MusicChunkSize` = 8192 SAMPLES, so 4096 stereo frames) the ring holds about 0.68 s at 48 kHz, 256 KiB.
  A chunk is rounded down to whole frames.
- **The mixer's event thread feeds the rings** (`eventLoop()` → `serviceStream()`, every `EventPeriod` = 16 ms while a
  track is held or a fade runs; it sleeps otherwise): the buffers the source has played come back
  (`Source::unqueueProcessedBuffers()`), are refilled with the next chunks (`Buffer::feedData()`, a copy from memory —
  no file is read on that thread) and queued again (`Source::queueBuffers()`). Everything under `m_stateAccess`.
- **`Audio::PlayableInterface` is gone** (owner, 2026-11-27): with the music out of it, it had one implementer.
  `Source::play()` and `Audio::Manager::play()` take a `SoundResource`; a sound has one buffer
  (`SoundResource::buffer()`). A queue is a SERVICE of `Source` (`queueBuffers()`, `unqueueProcessedBuffers()`,
  `playQueue()`, `queuedBufferCount()`, `sampleOffset()` / `setSampleOffset()`, `detachBuffers()`), whose owner owns
  the buffers. If another kind of thing must play on a source one day, a contract is drawn again from two real cases.

### What the mixer does itself, since OpenAL only knows 0.7 s of the track

| | Before | Now |
|---|---|---|
| Position | `AL_SEC_OFFSET` over the whole queue | `streamPosition()`: the frame the stream was opened at + the frames of the buffers taken back + `AL_SAMPLE_OFFSET`, modulo the track |
| Seek | `AL_SEC_OFFSET` | `openStream(track, music, frame)`: the ring is emptied, filled from the chunk holding the frame, the source's cursor set to the remainder, the source started — and paused again when it was paused |
| Loop | `AL_LOOPING` | `fillStream()` wraps to the first chunk; the mode is read WHEN the end of the samples is reached, so `setPlayMode()` applies to the track being played. `AL_LOOPING` is off on a queue (a looping source never marks a buffer as processed) |
| End of a track | OpenAL Soft's source event (`AL_SOFT_events`) on OpenAL's thread | `serviceStream()`: the last chunk queued in Once mode (`exhausted`) and the source stopped with an empty queue. The track is freed (`m_playingTrack` = `None`) and the next one requested |
| Underrun | impossible | the source stopped while buffers remain: traced ("ran dry (underrun), restarted") and restarted |

- The OpenAL Soft event callback is no longer registered: the mixer has three threads, not four, and a playlist
  advances whatever the OpenAL implementation (without the extension it used to loop one track).
- `stop()` closes BOTH streams: a track fading out when the music was stopped went on playing at the gain the fade
  had left it.
- A cross-fade ends when the new track is at its gain AND the old stream is closed.

### Measured (Linux, Release, `default`, window-less, the mix written whole to a file, recorder off)

- The console scenario on the playlist `Kyrandia2` (MIDI tracks): `play`, the position read 3 s apart (+3.03 s), the
  natural end of track 1 (15.9 s) → track 2 at 3.52 s four seconds later; `pause` (position still), `seek(30)` while
  paused (30 s, still paused), resume (32.03 s two seconds later); cross-fade on, `next` ×3, `previous`, `stop`,
  `play`. 0 underrun line, 0 error in OpenAL Soft's log (`ALSOFT_LOGLEVEL=2`), 0 `VUID-`.
- The sound itself, `play("AirWolf8")` (an Ogg at 44.1 kHz, 60.5 s) against the same file decoded by ffmpeg to
  48 kHz, by normalized correlation of every 0.5 s window of the mix AT the position the continuity predicts:
  1.000 on the 25 windows after the start; `seek(40)` — 1.000 on 15 windows, the track at 39.98 s when the command
  was sent; Loop mode, `seek(58)` — 1.000 before the end and on the 10 windows after the wrap, the position shifted
  by 60.498 s, the track's length; Once mode, `seek(58)` — 1.000 to the end, then the first track of the playlist.
  ⚠️ Locate a window by the continuity, not by the correlation's maximum: the music repeats itself (a 5.05 s
  pattern) and the maximum lands on a louder repetition.
- ThreadSanitizer, the mixer's stress (`tools/stress/TrackMixerStress.cpp`, Debug, lavapipe, the playlist `Doom`,
  four threads calling every public method for 30 s plus the logic thread): 27 023 calls, 1 800 logic-thread reads,
  **781 positions read on a track that was streaming**, 0 report, 0 underrun line. The tool now counts those reads
  (`m_playingReads`): a run whose tracks never finish loading exercises no stream and proves nothing — its summary
  line must show a count above zero. (It also lacked `Audio/PlaylistResource.hpp`, which it used through another
  header.)
- The gate's `commit` profile: GCC Release and clang builds without a warning, clang-tidy, cppcheck and
  include-what-you-use clean on the touched files.
- Seen in that stress run: 29 `[Error][WaveFactory::FileFormatMIDI] processIStream(), failed to render audio !`
  lines. They are MIDI renderings CANCELLED by the shutdown, logged as errors (the testbed, the playlist `Doom`
  loaded and the application shut down two seconds later: 31 lines; left to load for 60 s: none, and the tracks
  play) — a fault of emeraude-base, fixed there the same day (its wavefactory doc 07): the same shutdown then logs
  none.
- macOS (engine 6a033c23, Apple M6, MoltenVK, Apple clang 21 with `-Werror -Wthread-safety`, 2026-11-27): Release
  and Debug without a warning; the console scenario on `default` (play `AirWolf8`, `seek(40)`, the wrap in Loop
  mode at 5.51 s, the next track in Once mode at 3.48 s, pause, a seek while paused, resume, cross-fade, `next` ×3,
  `previous`, stop, play) — 0 underrun line, 0 `VUID-`, 0 error in OpenAL Soft's log. ThreadSanitizer, the mixer's
  stress: 20 250 calls, 347 positions read on a streaming track, 0 report.
- Windows (engine 6a033c23, RTX 3500 Ada, MSVC 19.44 `/W4 /WX`, the same day): Release and Debug without a
  warning; the same scenario with the same answers — 0 underrun line, 0 `VUID-`, 0 error in OpenAL Soft's log; the
  mix of 14 s of `AirWolf8`: no exact-zero stretch in any of the 22 windows of 0.5 s (the longest run of zeros:
  0.00 ms). The correlation with the track was not measured there.
- ⚠️ A position is counted from the END OF THE LOAD: `play()` of a track not loaded yet answers at once and the
  track starts when it is decoded (1.0 s for `AirWolf8` on Linux, 1.8 s on Windows, resampled from 44.1 kHz) — 14 s
  after the command the position reads 13.0 s on Linux, 13.3 s on macOS, 12.2 s on Windows.
- ⚠️ NOT measured: the memory OpenAL gives back (no build of before was kept for an A/B); a starved event thread
  (no underrun was provoked).

### The playlist is a list of names — two tracks decoded, not the whole playlist (2026-11-27)

Owner decision the same day (the alternative weighed: the music resource releasing and reloading its samples through
the CPU-copy mechanism of `docs/subsystems/resources/11-cpu-copy-release.md`, the playlist's API unchanged).

- **A playlist entry is a NAME** (`TrackMixer::PlaylistEntry`). `loadPlaylist()` only checks each name against the
  music store (`isResourceExists()`): nothing is decoded. It used to ask the container for every track, which
  started every load — 367 MiB for 32 tracks, whatever was played.
- **The mixer holds a loaded music for three things only**: the track it plays (`m_playingMusic` and its stream),
  the track fading out (its stream) and the NEXT entry (`m_preloadedTrack`, asked from the store by
  `preloadNextTrack()` as soon as a track starts — `steppedIndex()` gives the entry `next()` would move to, the
  shuffle order included — so it is decoded when its turn comes). Plus a track it waits for (`m_loadingTrack`).
- **What nothing holds any more is forgotten by the container**: `closeStream()`, a change of the preloaded track,
  `clearPlaylist()` and `loadPlaylist()` raise `m_releaseRequested`; the event thread then calls
  `Container< MusicResource >::unloadUnusedResources()` OUTSIDE `m_stateAccess` (`releaseUnusedMusics()`). The
  store is asked outside that lock too (`resolveTrack()`): it takes its own lock and may start a load.
  ⚠️ It empties the container of EVERY music nothing holds, not only the mixer's: whoever wants a music kept decoded
  holds its `shared_ptr`.
- **A music the store does not hold** (a file dropped on the window: `Core` builds the resource itself) cannot be
  asked again: its entry keeps the resource (`PlaylistEntry::held`), decoded, for as long as the entry lives.
- API: `playlist()` and `Status::playlist` are the names (`std::vector< std::string >`); `Status::currentTrack` is
  gone (nothing read it); `addToPlaylist()` still takes a resource and keeps its name when the store holds it;
  `findPlaylistTrack()` asks the store for the entry found. `currentDuration()` is 0 while no source holds a track:
  the duration of an entry is not known before it is loaded. The console and the testbed's UI only list names.
- **A track asked for while the playing one ends is no longer lost.** `play(track)` of a track not loaded records it
  (`m_loadingTrack`); if the playing track reached its end before the load finished, the playlist advanced and the
  next entry superseded the request. The event thread now leaves the playlist where it is while a track is awaited.
  Reproduced before the fix: `play("Kyrandia2/Ferry")`, `seek(10.4)` (0.3 s before its end), `play("AirWolf8")` —
  five seconds later `nowPlaying` answered "Kyrandia2/Animated Scarecrow … Index: 1/32"; after: "Main Theme … 4 s /
  60.4981 s … outside the playlist". If that awaited track fails to load, nothing plays (as when nothing played).

Measured (Linux, Release, `default`, window-less, the playlist `Kyrandia2`, 32 MIDI tracks;
`Core.ResourcesManagerService.memoryCensus()`, the `MusicResource` row):

| Moment | Musics loaded | Bytes | Unused |
|---|---|---|---|
| Playlist loaded, stopped | none | — | — |
| Playing track 1 | 2 | 14.9 MB | 0 |
| After `next` | 2 | 15.1 MB | 0 |
| After `next` ×3 in two seconds | 2 | 12.2 MB | 0 |
| `playlistPlay(20)`, a far jump (the track starts about 1 s later) | 2 | 33.8 MB | 0 |
| Shuffle on, after two `next` | 2 | 52.8 MB | 0 |
| After a cross-faded `next` (the fade over) | 2 | 32.2 MB | 0 |
| `play("AirWolf8")`, a store music outside the playlist | 2 | 14.7 MB | 0 |
| Its natural end, back to the playlist | 2 | 14.9 MB | 0 |
| `stop` | 1 (the preloaded one) | 11.8 MB | 0 |
| `playlistClear` | none | — | — |

0 underrun line, 0 error in OpenAL Soft's log, 0 `VUID-`, 0 MIDI error. Gate `commit` clean. ThreadSanitizer, the
mixer's stress on this code: 29 335 calls, 0 report — ⚠️ only 9 positions read on a streaming track: with tracks
loaded on demand and four drivers calling `next` / `stop` at once, a track rarely gets to play; the run exercises the
loads, the preloads and the unloads far more than the streams (step 1's run: 781).
A music file given to the dropped-files pipeline (`Core.openFiles("<a copy of AirWolf8.ogg named DropTest.ogg>")`,
2026-11-27, Linux, the playlist `Kyrandia2` loaded): "1 of 1 file(s) taken"; five seconds later `nowPlaying` answers
"Main Theme … 5.0 s / 60.4981 s … Index: 33/33" (the entry `+DropTest`, held by the playlist); `next` plays 1/33;
`playlistPlay(33)` plays the dropped music again (4.0 s) and its natural end goes back to 1/33. The census does not
count it: the music container never held it (`MusicResource` loaded 1 — the preloaded entry).

The testbed's music page (CEF, read through the browser's debug port in its content frame, the same run): 32 rows
of names, the current one marked, "now playing" following `play`; after the drop 33 rows, `33.+DropTest` marked; after
`next` the first row marked; after `playlistPlay(33)` the dropped entry again. A screenshot shows the page with the
track playing, its position and its duration.
`clearPlaylist()` and `addToPlaylist()` notified nobody: the page kept its 33 rows after a console `playlistClear()`.
Since 2026-11-27 (owner decision) both emit `PlaylistChanged`, on the caller's thread, the mixer's lock released
(doc 09 § Observable Notifications). Proven the same way: 32 rows, console `playlistClear()` → 0 rows and "No track
selected", console `playlistAdd("AirWolf8")` → 1 row, `1.AirWolf8`; 0 `VUID-`.

macOS (engine 9fdce41a, Apple M6, MoltenVK, Apple clang 21 with `-Werror -Wthread-safety`, 2026-11-27) and Windows
(RTX 3500 Ada, MSVC 19.44 `/W4 /WX`, the same day): Release and Debug without a warning; the same scenario with the
census at every step — 2 musics loaded while a track plays (the same byte counts as Linux for the same tracks, within
208 bytes on Windows), 1 after `stop`, 0 after `playlistClear` and after `loadPlaylist`, never an unused byte; the
lost request fixed ("Main Theme … outside the playlist"); 0 underrun line, 0 MIDI error, 0 `VUID-`, 0 error in
OpenAL Soft's log. macOS, ThreadSanitizer, the mixer's stress: 22 460 calls, 17 positions read on a streaming track,
0 report. (With no music loaded the census keeps a `MusicResource` row holding zeros.)

### A MIDI song is rendered while it plays (2026-12-31)

Owner decision: a true live rendering, the level found ahead by a quick rendering (the alternatives weighed: rendering once in
the background into memory; an automatic gain).

- **The load** reads the file and renders it once at 11 025 Hz for its level and its length (base
  `MIDIRenderer::estimate()`): a quarter of a second for a usual song, 1.3 s at most over 28, 2.9 s for `Doom/038`. Both are
  then kept on disk (§ The level of a MIDI song is kept on disk). `MusicResource::midiSong()` gives
  the song, `localData()` is empty; 1.4 KB in the memory census for a song of 13 s, against 2.5 MB before.
- **`MIDIStream`** (one per playing track, two during a cross-fade) owns the thread that renders, a second ahead, into a ring
  of a second (192 KB at 48 kHz). The mixer's event thread takes what is ready (`read()`) and never waits for a rendering.
  Its destructor stops and joins that thread, under `m_stateAccess`: the time of a block of 1024 frames, a few milliseconds.
- **The source starts when the first chunks are ready**, a turn or two after `openStream()` (`TrackStream::started`), or at
  the resume when the mixer is paused. ⚠️ OpenAL calls "processed" the buffers queued on a source that is STOPPED: before the
  start, the mixer takes none back. It did, and a seek on a paused song ran away from its target (4 s asked, 10.4 s read).
- **Seek**: a new stream from the target. **Loop**: the renderer starts the song again when its end is RENDERED, so
  `setPlayMode()` applies to the playing track unless its last second is already rendered.
- **The length** is within half a second until the stream has rendered the end, about a second before it is heard, then
  exact; a seek opens a new stream, so the estimate is back. `currentDuration()` reads it from the stream: until
  2026-12-31 it read the resource, and said 12.87 s of a song of 13.14 s even after its loop (found on macOS).
- ⚠️ **Two rounds of a loop may differ in length**: after a seek the reverb has another past, and the tail dies earlier or
  later (`Kyrandia2/Ferry`: 13.30 s for the round of a `seek(8)`, 13.14 s for the next ones). `MIDIStream::songPosition()`
  keeps the place of each block in the song; a modulo by the length made the position jump by 0.17 s (found on Windows, 2026-12-31).
- A loop starts again when the tail of the song has died away, as it did when the song was rendered whole.
- A song can also be driven while it plays: next section.
- Unreal Engine 5 renders its generated music live too (MetaSounds, Harmonix); Unity has no MIDI player of its own.

Measured (Linux, Release, `default`, window-less, the mix written whole to a file, generated instruments then `FluidR3`):
play, loop, `seek(8)`, pause, `seek(4)` while paused, resume, a playlist, cross-fade, `next` ×3, `previous`, another song,
`seek(60)`. Correlation of each half second of the mix with the song rendered whole: 1.000 from the start, after the loop and
after the resume; 0.95 to 1.00 after a seek (the reverb has another past). 0 underrun line, 0 `VUID-`. ThreadSanitizer, the
mixer's stress: 20 905 calls, 132 positions read on a streaming track, 0 report; the second half of its run now lets the
tracks play (13 positions before that).
macOS and Windows, the same day: the same scenario, 0 underrun line, 0 `VUID-`; a seek while playing leaves a silence of 60
to 150 ms (runs `2026-12-31-apple-m6-midi-rendered-while-it-plays-validation` and `2026-12-31-rtx-3500-ada-midi-…`).
A slow machine (Raspberry Pi 5, the same day, run `2026-12-31-rpi5-midi-rendered-and-driven-while-it-plays`): 2 to 20 % of a core for
12 songs, 0 underrun line, `default` drawn by the processor beside included. ⚠️ What is long there is the START of a song: its
level is estimated over its whole length at the load (`MIDIRenderer::estimate()`), up to 4.7 s (`Doom/038`; 2.8 s on the Linux main machine).
Since 2027-01-01 only the first load of a song pays it: next section.

### The level of a MIDI song is kept on disk (`MIDILevelCache`, 2027-01-01)

Owner decision: the song plays at once from its second load on, in the same launch or in a later one; the sound is unchanged.

- `MIDILevelCache` belongs to `Audio::Manager`, opened at its start. `MusicResource::prepareMidi()` asks it for the level and
  the length; it reads them, or estimates them and writes them.
- One file of 40 bytes per song in `<cache directory>/midi-levels`, written aside then renamed. It is found by the CONTENT of
  the song and of its SoundFont (`SoundfontResource::contentHash()`), never by a name: an edited song is estimated again.
- **The sound has a version**, `MIDIRenderer::SoundVersion` (emeraude-base). The stamp of the directory holds it
  (`IO::ensureCacheSchema()`): another version empties the directory. ⚠️ Changing an instrument, a drum or the reverb without
  raising it would serve the former levels: the base test `theSoundVersionFollowsTheSound` fails then. It does not see a
  change under 0.5 % of the peaks of a family.
- A missing, damaged or foreign file is estimated again and replaced, without a message. A directory that cannot be used:
  one warning at the start (after the `[Error]` of `IO::createDirectory()`), and every song is estimated as before.
- Nothing prunes the directory: a few hundred songs hold a megabyte or two of disk blocks. It is to join the engine's
  sweep when that exists (item `renderer-cache-pruning`). `--clear-renderer-cache` does not clear it: it is no renderer cache.
- Unreal Engine 5 and Unity play a recorded music from samples prepared in the editor: nothing to find at the load. Here a song
  is read as it is, so its level is found once on the machine of the player: below them at the first listening, equal after.

Measured (Linux, Release, no scene, window-less, generated instruments, three launches of each, the machine otherwise idle;
run `2027-01-01-i9-14900k-midi-level-kept-on-disk`), from the command to a position above 0: `Doom/038` 2.9 s → 0.05 s,
`Tyrian/Zanacs` 1.1 s → 0.04 s, `Doom/001` 0.35 s → 0.07 s, `Kyrandia2/Ferry` 0.06 s → 0.03 s. The cases above were
each provoked. macOS, Windows and a Raspberry Pi 5, the same day (run `2027-01-01-multi-midi-level-kept-on-disk-validation`):
the same behaviour, `Doom/038` 1.1 s, 3.5 s and 5.2 s → 0.04 to 0.09 s. NOT measured: a real audio device.

### A MIDI song the game drives (`TrackMixer::playLive()`, 2026-12-31)

Owner decision: a mode apart, asked for a song. `play()` keeps the song as it is written and its margin of 1.7 s (making every
MIDI song reactive was weighed: less margin for the ones that are only listened to).

- `playLive(track)`, then `setLiveSpeed()`, `setLiveInstrument()` (a General MIDI family, or `Drums`), `setLiveChannel()` (1 to
  16): a value, the length of its transition, and when: now, next beat, next bar. They answer false when no song is driven or
  when a value is out of its range. What the renderer does with them: base `docs/subsystems/wavefactory/04-technical-details.md`
  § A song driven while it is rendered.
- **Heard 0.22 to 0.26 s later** (measured, 6 changes): a ring of 8 buffers of 21 ms (`LiveBufferMilliseconds`), a ring of 50 ms in
  `MIDIStream`, blocks of 512 frames. The price: a freeze of the machine of more than about 0.2 s is a gap.
- They can be asked as soon as `playLive()` returned, while the song loads (`m_loadingLive`): it starts with them.
- They last through a loop and a seek, until another track is asked for. A seek does at once what was in progress or waited
  for its beat. While the music is paused they wait for the resume.
- **Position and length are those of the song as it is written**: twice as fast, the position goes twice as fast. The length
  keeps the estimate of the load: what rings after the song depends on its speed, at each round, and the position waits at the
  end meanwhile. `MIDIStream` keeps the place in the song of each block (`Block`), for both modes; it replaces the
  start of each round.
- A music that is not a MIDI song plays, with a warning, and refuses the changes. While it still loads its kind is not known: a
  change is accepted then, and lost.
- Two changes not taken yet on the same thing: the last one is kept (`MIDIStream::change()`, one place each: a paused song does
  not pile them up).
- Unreal Engine 5 has Harmonix and MetaSounds for generated music, Quartz to start a sound on a beat or a bar; Unity has no
  MIDI player of its own. Not compared by ear.

Measured (Linux, Release, `default`, window-less, generated instruments): `Kyrandia2/Ferry` at 100, 200, 50 % then 300 %, the
pace of the position 0.995, 2.003, 0.499, 2.988 (run `2026-12-31-rtx-3070-ti-midi-song-driven-while-it-plays`); loop, seek, pause and resume; a second run with a change every 2.5 s for 30 s
while a gate and a build ran (load 16 on 32 threads): 0 underrun line, 0 `VUID-` in both.
macOS and Windows, the same day, on the real audio device: the pace within 0.5 % at 50, 100 and 200 %, 30 s of changes, 0
underrun line, 0 `VUID-` (runs `2026-12-31-apple-m6-midi-song-driven-while-it-plays-validation` and
`2026-12-31-rtx-3500-ada-midi-song-driven-while-it-plays-validation`).
Raspberry Pi 5, the same run as above: the margin never went under 209 of 218 ms, at 400 % included (65 % of a core for the heaviest song).
NOT measured: a SoundFont in the application, the delay on macOS, Windows and the Raspberry Pi.

### Limits

- A MIDI song keeps one thread busy about 1 % of a core while it plays (Linux main machine).

- Two or three tracks stay decoded in full (the longest of this playlist: 30 MB), MIDI songs excepted since 2026-12-31. Decoding on the fly from the file
  would bring that down to the ring alone; it was weighed and NOT decided (incremental decoders in emeraude-base, file
  reading off the mixer's thread, no answer for script musics). No item is open for it.
- A track is decoded again each time its turn comes (a MIDI is read again, its level comes from the disk): the preload hides it in a normal
  playback, a far jump waits for it.
- A track that finishes loading after the mixer let it go stays in the container until the next release request.
- A seek on a paused track starts the source and pauses it at once: a few milliseconds may be heard.
- A music can no longer be played as a positioned sound by a scene source. Nothing did.
