## ExternalInput (Microphone Capture)

Audio capture service for recording from an external device (microphone). Uses OpenAL `ALC_EXT_CAPTURE` extension.

### Privacy by Design

**Microphone access is gated by `Core/Audio/Capture/Enable` (default: `false`; `true` with the `EMERAUDE_CAPTURE_DEFAULTS` profile, which projet-alpha sets).** The service does not initialize unless this setting is explicitly enabled. This ensures users are never recorded without consent.

### Opening: at the first recording, never at start-up (owner decision 2026-12-19)

The service's initialization only lists the capture devices (`selectDevice()`), writes them to the settings and reads
the frequency and the buffer size; it traces `The input audio device '<name>' will be opened at the first recording.`
The selected device is opened by `openDevice()`, called by both `start()` overloads, and stays open until
`onTerminate()` closes it. A run that never records never opens the microphone — test instances included.

Why: the device used to be opened in `onInitialize()`. On a Mac where the application had never been given the
microphone, `alcCaptureOpenDevice()` (OpenAL Soft → CoreAudio) waited for the user's answer to the system's
permission dialog, and the whole start-up with it: a window-less `sponza` loaded after 408 s, 404.6 s of them inside
that call (macOS peer, Apple M6, macOS 27.2.1, 2026-12-01; the owner saw the dialog and granted the access). That time
is a human's, not the device's: any first launch on a new Mac, or after the permission is reset, blocks as long as
nobody answers. And every launch opened the user's microphone, whatever the application needed.

**macOS — the camera's rule** (`VideoCaptureDevice::open()`, owner decision 2026-10-01, applied to the microphone on
2026-12-19): before opening, `openDevice()` calls `PlatformSpecific::requestMicrophoneAccess()`:

| TCC status | What happens |
|---|---|
| Authorized | The device is opened. |
| Not determined | The access is requested asynchronously (the system's dialog); this `start()` is refused with the warning `Microphone access requested: grant it, then start the recording again.` Nothing waits. |
| Denied / Restricted | Refused: `Microphone access is denied (System Settings > Privacy & Security > Microphone) !` |

The cost: the very first recording after an installation (a RushMaker voice-over, Ctrl+O in projet-alpha) is lost,
the time to grant the access. The application's `Info.plist` must carry `NSMicrophoneUsageDescription`
(projet-alpha's does). Linux and Windows open the device directly (no consent layer in front of OpenAL there).

Parity: Unreal Engine 5 opens its capture stream (`Audio::FAudioCapture`) when an `UAudioCaptureComponent` starts,
never at the engine's start-up; Unity opens the microphone in `Microphone.Start()`. The engine is at parity.

### Dual Recording Modes

ExternalInput supports two recording modes for different use cases:

| Mode | Method | Use Case | Data Flow |
|------|--------|----------|-----------|
| **Memory** | `start()` | Multiplayer voice chat, real-time processing | Samples accumulate in `m_samples` vector |
| **Streaming** | `start(path)` | RushMaker voice-over, long recordings | Samples stream directly to WAV file |

#### Memory Mode
- `start()` — Begin capture, samples stored in RAM
- `stop()` — Stop capture, join thread
- `saveRecord(path)` — Write accumulated samples to WAV via `WaveFactory`
- Suitable for short captures or when samples need real-time processing

#### Streaming Mode
- `start(path)` — Open WAV file, write placeholder header, begin capture
- `stop()` — Join thread, patch WAV header sizes, close file
- Crash-safe: data is on disk even if stop() is never called
- No RAM accumulation — suitable for arbitrarily long recordings

### Thread Safety

The recording thread (`recordingTask()`) polls `alcCaptureSamples()` in a loop. On `stop()`:
1. `alcCaptureStop()` is called
2. `m_isRecording` flag set to `false` (thread exit condition)
3. Thread is joined immediately — ensures all data is flushed before `stop()` returns

### Available Devices in Settings

On initialization, ExternalInput writes the list of available capture devices to `Core/Audio/Capture/AvailableDevices` in settings. This mirrors the pattern used by Vulkan for GPU enumeration, allowing users to see available microphones when editing the settings file and copy the desired device name into `Core/Audio/Capture/DeviceName`.

### Code References
- `ExternalInput.hpp` — Class declaration with dual-mode API
- `ExternalInput.cpp:onInitialize()` — Lists the devices, reads the settings; opens nothing
- `ExternalInput.cpp:openDevice()` — The opening at the first recording (macOS: the TCC status first)
- `PlatformSpecific/MicrophoneAccess.mac.mm:requestMicrophoneAccess()` — The macOS microphone access, never blocking
- `ExternalInput.cpp:start()` — Memory mode start
- `ExternalInput.cpp:start(path)` — Streaming mode start (opens WAV, writes header)
- `ExternalInput.cpp:stop()` — Joins thread, patches WAV header in streaming mode
- `ExternalInput.cpp:recordingTask()` — Capture loop (branches on `m_streamingMode`)
- `ExternalInput.cpp:writeWAVHeader()` — Standard 44-byte PCM mono WAV header
- `ExternalInput.cpp:saveRecord()` — Memory mode WAV export via WaveFactory
- `SettingKeys.hpp:AudioCaptureEnableKey` — Master capture enable gate
- `SettingKeys.hpp:AudioCaptureAvailableDevicesKey` — Available devices array
