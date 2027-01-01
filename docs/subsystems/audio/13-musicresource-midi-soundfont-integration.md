## MusicResource MIDI/Soundfont Integration

MusicResource automatically loads soundfonts as dependencies for MIDI rendering.

**A MIDI song is rendered while it plays (2026-12-31, owner decision)**: the resource holds the file, its SoundFont, its level
and its length (`MIDISong`), no sample; the track mixer plays it through a `MIDIStream`. Doc 16 § A MIDI song is rendered
while it plays.

### Architecture (v0.8.35+)

**Dependency-based approach** (no static globals):
1. `MusicResource::load()` queries `Core/Audio/MusicSoundfont` from settings
2. If configured and file is MIDI, loads `SoundfontResource` as dependency
3. The song is prepared in `onDependenciesLoaded()` once the soundfont is ready
4. Fallback to additive synthesis if no soundfont configured/available

### Configuration

Setting key: `Core/Audio/MusicSoundfont` (default: empty)

**No SoundFont by default** (owner decision, 2026-12-31): a MIDI song plays with the instruments the engine generates itself,
the additive synthesizer (emeraude-base `docs/subsystems/wavefactory/04-technical-details.md`). A SoundFont is a choice: the
setting names a resource of the `SoundBanks` store, found in the data directories like any other resource.

```cpp
// Example: Configure soundfont in settings
settings.set<std::string>("Core/Audio/MusicSoundfont", "8realgs20");
```

### Loading Flow

```
MusicResource::load(filepath)
    ├─ Is MIDI file? (.mid/.midi)
    │   ├─ Yes → Query soundfont name from settings
    │   │   ├─ Soundfont configured → Add as dependency, store pending path
    │   │   │   └─ Return success (wait for dependency)
    │   │   └─ No soundfont → prepareMidi() with additive synthesis
    │   └─ No → Standard audio loading (WAV, MP3, OGG)
    └─ onDependenciesLoaded()
        ├─ Pending MIDI? → prepareMidi() with the soundfont
```

The extension is compared in lower case: until 2026-12-31 a `SONG.MID` skipped the SoundFont configured and played with the
additive synthesizer. Checked in the application: `UpperCaseElise.MID` waits for its `FluidR3` dependency, then plays.

### Key Implementation Details

- **Complexity**: `DepComplexity::One` (single soundfont dependency)
- **Thread safety**: songs render at the same time with one SoundFont. The global lock over a whole rendering is gone
  (2026-12-31): the base locks the copy and the close of a SoundFont, all that the renderers share
- **Fallback**: Additive synthesis if soundfont unavailable
- **No global state**: Each MusicResource manages its own soundfont reference

### Code References
- `MusicResource.cpp:load()` - Dependency setup for MIDI files
- `MusicResource.cpp:prepareMidi()` - The file, its level and its length, for both kinds of instruments
- `MIDILevelCache.cpp:estimate()` - The level and the length, kept on disk (doc 16)
- `MIDIStream.hpp` - `MIDISong`, and the thread that renders it
- `MusicResource.cpp:onDependenciesLoaded()` - Finalization with soundfont
- `MusicResource.hpp:m_soundfontDependency` - Soundfont reference
- `MusicResource.hpp:m_pendingMidiPath` - MIDI path awaiting dependency
- `SettingKeys.hpp:AudioMusicSoundfontKey` - Setting key constant
