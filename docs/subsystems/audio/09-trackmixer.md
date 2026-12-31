## TrackMixer (Jukebox)

Music playlist manager with full playback control. Observable for state change notifications.

### Key Features
- Playlist management: `addToPlaylist()`, `clearPlaylist()`, `playlist()` — a list of resource NAMES since 2026-11-27: the mixer holds the track it plays and the next one only (doc 16)
- A MIDI song the game drives: `playLive()`, `setLiveSpeed()`, `setLiveInstrument()`, `setLiveChannel()` (2026-12-31, doc 16)
- Playback control: `play()`, `pause()`, `resume()`, `stop()`
- Navigation: `next()`, `previous()`
- Seek: `seek(float position)` - Jump to position in seconds
- Progress: `currentPosition()`, `currentDuration()` - For UI progress bars
- Shuffle mode: `enableShuffle(bool)`, `isShuffleEnabled()`
- Loop mode: `setLoopMode(bool)`, `isLoopEnabled()`
- Cross-fade: `enableCrossFader(bool)` - Smooth transitions between tracks
- Volume: `setVolume(float)`, `volume()`

### State Management (UserState enum)
See `TrackMixer.hpp:UserState`
- `Stopped` - No playback
- `Playing` - Active playback
- `Paused` - Paused (source retained)

### Thread safety — one lock, Clang-checked (2026-10-12)

Every public method may be called from any thread. Three threads use the mixer: the caller's (main, logic, console),
its own event thread (the streams, the end of a track and the next one, the cross-fade) and a resource loading
thread (`onNotification()` when a track is loaded). A MIDI song has a thread of its own, which only fills its `MIDIStream`
and never touches the mixer (2026-12-31, doc 16). Until 2026-11-27 OpenAL Soft's event thread was a
fourth one (`eventCallback()`, the end of a track): the mixer now streams its tracks and sees their end itself
(doc 16).

- **One mutex, `m_stateAccess` (`Base::Mutex`), guards every piece of state**: the playlist, the indices, the modes,
  the gain, the flags, the two streams (`TrackStream`) and the two OpenAL sources (`EMEN_PT_GUARDED_BY`: the cross-fade on the event thread and `play()`
  on the caller's used to race on the gains). Clang's `-Wthread-safety` proves it (decision D12, base
  `docs/subsystems/source-tree/26-thread-safety-annotations.md`): removing one lock gives six compile errors.
- **The observers are notified AFTER the lock is released**, on the calling thread (`pause()`, `resume()`, `stop()`
  notified under the lock: an observer calling the mixer back deadlocked). An observer may run on the event thread
  (the next track) or a loading thread: it must not assume the main thread (`Notifier::push()` is locked for that).
- **Accessors return copies**: `playlist()` (a vector copy), `loadedPlaylist()` (a `shared_ptr` copy), and
  `status()` — one consistent snapshot under one lock, used by the console and projet-alpha's UI push.
- **A track still loading is claimed once**: `play()` records it in `m_loadingTrack` and observes it; the
  `LoadFinished` notification and `play()`'s own re-check after `observe()` (a load finished in between used to be
  lost) both go through `playPendingTrack()`, which takes the claim under the lock. `stop()` drops the claim: a
  stopped mixer no longer starts a track that finishes loading afterwards.
- **No OpenAL callback any more** (2026-11-27, doc 16): the end of a track is seen by the event thread, under the
  lock. The callback had to be unregistered by `onTerminate()` and the destructor, never under `m_stateAccess`.
- A failed start leaves the state as it is (the old track when it was fading out, nothing otherwise).
- **Proof**: the TSan stress `tools/stress/TrackMixerStress.cpp` (four threads calling every public method for 30 s,
  ~28 000 calls, plus the logic thread reading `status()`): 0 report on six Linux runs (lavapipe) and on macOS
  (MoltenVK, 20 310 calls) — the mixer of 2026-10-12; the streaming mixer's runs are in doc 16. Procedure: projet-alpha
  `docs/unit-testing.md` § "ThreadSanitizer". On its way it found four other races, fixed with it: `Notifier::push()`,
  `Overlay::Surface` visibility, the overlay lock order, `MusicResource::duration()` during a load
  (`docs/caution-points.md`).

### Shuffle Implementation
- `Base::PortableRandom::shuffle()` with an `std::mt19937` seeded once (the cascade never uses `std::shuffle`)
- Maintains `m_shuffleOrder` vector of indices
- `playlistChanged()` regenerates it on every change of the playlist or of the shuffle mode (a stale order indexed past
  a shorter playlist after a swap); an order of the wrong size is never used
- `next()`/`previous()` respect shuffle order when enabled; a track played outside the playlist (index `SIZE_MAX`)
  continues from the first entry

### Observable Notifications
TrackMixer notifies observers on state changes:
- `MusicPlaying` / `MusicSwitching` - A track started (directly / through a cross-fade)
- `MusicPaused`, `MusicResumed`, `MusicStopped`
- `TrackChanged` - The current index changed without playback
- `PlaylistSwapped` - `loadPlaylist()` replaced the whole playlist (carries the manifest name)
- `PlaylistChanged` (2026-11-27) - `addToPlaylist()` appended an entry or `clearPlaylist()` emptied the playlist;
  emitted on the caller's thread once the mixer's lock is released, so an observer may read `status()` back.
  `loadPlaylist()` does not emit it (it fills the list itself and emits `PlaylistSwapped`).

### Code References
- `TrackMixer.hpp:previous()` - Navigate to previous track
- `TrackMixer.hpp:seek()` - Seek to position (the stream is opened again from there, doc 16)
- `TrackMixer.hpp:currentPosition()` - Get current position (`streamPosition()`, doc 16)
- `TrackMixer.hpp:currentDuration()` - Get duration via `MusicResource::duration()`
- `TrackMixer.hpp:enableShuffle()` - Toggle shuffle mode
- `Source.hpp:playbackPosition()` / `setPlaybackPosition()` - OpenAL `AL_SEC_OFFSET`, for a SOUND (the mixer no
  longer uses them)
- `MusicResource.hpp:duration()` - Returns `Wave::seconds()`

### Console Commands (Remote Console, TCP 7777)

Bound in `TrackMixer.console.cpp`. Prefix with the engine service path, e.g.:
`Core.AudioManagerService.TrackMixerService.<command>(<args>)`.

| Command | Arguments | Purpose |
|---------|-----------|---------|
| `play` | `[trackName]` | Resume if paused, else play the given track (exact resource name) or start the playlist. |
| `playLive` | `<trackName>` | Play a MIDI song that can be driven (doc 16). |
| `liveSpeed` | `<25..400> [seconds] [now\|beat\|bar]` | Its speed in percent, the pitch unchanged. |
| `liveLevel` | `<family or 1..16> <0..100> [seconds] [now\|beat\|bar]` | The level of an instrument family or of a channel. `status` lists what is not at 100 %. |
| `pause` | — | Pause current playback. |
| `stop` | — | Stop current playback. |
| `next` / `previous`,`prev` | — | Playlist navigation. |
| `volume`,`vol` | `[0..100]` | Get or set mixer volume. |
| `shuffle` | `[on\|off]` | Get or toggle shuffle. |
| `loop` | `[on\|off]` | Get or toggle loop mode. |
| `crossfade` | `[on\|off]` | Get or toggle crossfade transitions. |
| `seek` | `[seconds]` | Get or set playback position. |
| `status` | — | Overview of mixer state (volume, modes, index, position). |
| `nowPlaying`,`np` | — | **Atomic current-track query.** Returns title (filename fallback for MIDI/untagged files), artist, position, index — or "Index: outside the playlist" for a music played by name that the playlist does not hold. |
| `playlist`,`pl` | `[clear\|add <name>\|play <index>]` | List playlist or modify it. |

**`nowPlaying` rationale:** `status` only shows the playlist index (`N/32`), not the track identity. `nowPlaying` returns it atomically so scripts/AI agents don't race against shuffle-driven track changes (short MIDI + crossfade can switch tracks in ≈1 s). Output format is stable and one-block parseable.

### The playing track is recorded, the index is only its place in the playlist (2026-11-14)

`play("BaroqueSonata")` — a store music the playlist does not hold — plays it and sets `m_musicIndex` to `SIZE_MAX`
("outside the playlist", on purpose: `play()` without argument then restarts the playlist from its start). `status()`
built its track from the playlist alone, so `nowPlaying` answered "Playing state is inconsistent (no playlist entry
at current index) !" for a legal state. The mixer now keeps the resource its source holds (`m_playingMusic`, set by
`startTrack()`, emptied wherever `m_playingTrack` becomes `None`) and `Status::playingTrack` reports it whatever the
index; `Status::currentTrack` stays the playlist entry at the index.

Measured (Debian 13, Debug): `play(BaroqueSonata)` then `nowPlaying` — "Title: BaroqueSonata", "Index: outside the
playlist"; `status` — "Current track: outside the playlist"; `play()` — "Playing track 1/21.", `nowPlaying` —
"Index: 1/21"; `stop()` — "No track is currently playing."

**`currentDuration()` reads that track too (same day, second fix).** It still indexed the playlist, so a track played
outside it had a duration of 0 s — whatever the music, not the script music alone — and the console refused every
`seek`: "Position must be between 0 and 0 seconds." (`Position: 5.87s / 0s`; the macOS and Windows peers reported the
same line). It now returns the duration of the track the source holds, and of the playlist entry at the index only
when no source plays. Measured (Debian 13, Debug, `default`, the playlist `RetroWave`):
`play("Kyrandia2/Animated Scarecrow")` — before `5.87s / 0s`, `seek(5)` refused; after `5.89s / 15.8969s`, `seek(5)`
"Seeked to 5s" (position 7.03 s two seconds later), `seek(99)` "Position must be between 0 and 15.8969 seconds.";
`play(BaroqueSonata)` — `4.29s / 45s`; `play()` — `Mall Dreams`, `5.03s / 192.641s`, "Index: 1/21". 0 `[Error]`.

**The title and the index are of one track (2026-12-31).** After `next()` the index was already the entry asked for while the
source still played the one before, the time of the load (about 80 ms): `nowPlaying` gave the title of one and the index of the
other. `Status::playingIndex` is the place of the track that is heard; `nowPlaying`, `status`, `playlist` and the testbed's music
page read it. `Status::trackIndex` stays the entry asked for: `next()` counts from it.

### m_musicIndex Invariant (play(track) sync)

`play(const std::shared_ptr<MusicResource> &)` synchronizes `m_musicIndex` with the track's position in the playlist on every invocation. Before the fix, only `playIndex()`/`next()`/`previous()` updated the index, so a direct console call `play("Kyrandia2/Zanthia's Hut")` would leave `m_musicIndex` stale — producing wrong output from `nowPlaying`, `status`, `currentPosition`, and `currentDuration` (all read `m_playlist[m_musicIndex]`).

- If `track` is present in `m_playlist` → `m_musicIndex` = that entry's index.
- If `track` is not in the playlist (played ad-hoc) → `m_musicIndex = SIZE_MAX` as sentinel. Read paths guard via `m_musicIndex >= m_playlist.size()`.
- Linear scan is intentional: `m_playlist` is typically small (< 100 entries); an entry is compared by its name (by its resource for a music outside the store).
- Code reference: `TrackMixer.cpp:play(track)`.

### PlaylistResource & Playlist Swapping

Playlists are first-class resources backed by JSON manifests in the dedicated `MusicPlaylists/` store (separate from the audio store `Musics/` to avoid any confusion with the JSON synthesis recipes living in `Musics/`).

**Manifest schema** (minimal, intentional):
```json
{
	"tracks": [
		"Kyrandia2/Ferry",
		"Kyrandia2/Swamp"
	]
}
```
The playlist name is derived from the filename stem (`Kyrandia2.json` → `Kyrandia2`). Track entries are `MusicResource` names resolvable via the `Musics` container.

**Engine API** (`TrackMixer::loadPlaylist(const std::shared_ptr<PlaylistResource> &)`):
1. Captures persistent intent: `wasPlaying = (userState() == UserState::Playing)`. This is deliberately NOT `isPlaying()` — MIDI rendering is async, so a source may not yet be emitting when the swap is requested. `userState()` captures "the user wants music", which is the correct trigger for auto-resume.
2. Checks every track name against the `MusicResource` container BEFORE mutating state (nothing is loaded: an entry is a name, doc 16). Unknown entries are skipped with a warning.
3. If resolution yields zero tracks (manifest empty or all entries invalid), the call returns `false` and the previous playlist is left intact.
4. Otherwise: `stop()` → the tracks and the manifest replace the old ones in ONE locked step (no reader sees the new
   tracks under the old manifest) → `PlaylistSwapped` → if `wasPlaying`, `playIndex(0)` on the new playlist.
5. MIDI tracks may take a few seconds to render; `nowPlaying` will read "No track playing" until the async render completes and the `onNotification` callback triggers actual playback. This is expected behavior, not a bug.

**Console commands**:
- `listPlaylists` / `lpl` — enumerate all playlist manifests discovered in `MusicPlaylists/`.
- `loadPlaylist <query>` / `lp <query>` — swap the playlist. Resolution: (1) exact name via `isResourceExists`, (2) fuzzy case-insensitive substring on available playlist names. First match wins.

**Autoload** (projet-alpha): `App/Music/AutoloadPlaylist` + `App/Music/DefaultPlaylist` settings. Replaces the previous hardcoded prefix scan in `Application.cpp`.

**Adding a new playlist**: drop a new `<Name>.json` file in `data-stores/MusicPlaylists/`. On next startup (or via `listPlaylists` after an engine-side rescan) it appears immediately — no code changes needed.

**Code references**:
- `PlaylistResource.hpp/.cpp` — resource class, JSON parsing
- `TrackMixer.cpp:loadPlaylist()` — swap logic with atomic semantics
- `TrackMixer.console.cpp` — `listPlaylists` and `loadPlaylist` command bindings
- `Resources/Manager.cpp` — registers `Playlists` container bound to `MusicPlaylists` store

### Play Command Fuzzy Fallback (console)

`Core.AudioManagerService.TrackMixerService.play(<query>)` resolves `<query>` via two steps:

1. **Exact resource lookup** — uses `Container::isResourceExists(query)` to guard against `getResource()`'s silent `Default` fallback, then retrieves the resource if it actually exists. This preserves the ability to play tracks that live in the store but aren't in the current playlist.
2. **Playlist substring fallback** — if step 1 misses, calls `TrackMixer::findPlaylistTrack(query)` which performs a case-insensitive substring match on each playlist entry's `name()`. First match wins; no fuzzy algorithm beyond `String::toLower` + `std::string::find`.

If both steps fail, the command returns a descriptive error. Rationale for two steps: AI/remote console workflows pass approximate titles ("Snowy" → "Kyrandia2/Snowy Bridge"), while scripts or the UI still benefit from exact-name paths when possible.

- Code reference: `TrackMixer.console.cpp:play` command binding, `TrackMixer.cpp:findPlaylistTrack`.

### MusicResource.title() Fallback Behavior

`MusicResource::title()` returns the resource name (filename-derived, e.g. `Kyrandia2/Ferry`) when no ID3/metadata title has been set. Applies to formats without tag support — notably **MIDI** (TagLib cannot read MIDI metadata) and any audio file whose title tag is empty or missing.

- Sentinel: `MusicResource::DefaultInfo` = `"Unknown"` (private constant).
- Check order: not loaded yet → `name()`; `m_title.empty()` → `name()`; `m_title == DefaultInfo` → `name()`; else `m_title`.
- Artist: `"Unknown"` when the tag is absent, or while the resource is not loaded.
- `duration()` is 0 until the resource is loaded. The three accessors are thread-safe: the loading thread writes the
  samples and the metadata, `isLoaded()` publishes them (2026-10-12: a `duration()` during a MIDI rendering raced).
- Code reference: `MusicResource.hpp:title()`.
- Downstream impact: `TrackMixer.cpp:play()` notifications (`MusicPlaying`, `MusicSwitching`) now show meaningful names for MIDI tracks instead of `"Unknown"`.
