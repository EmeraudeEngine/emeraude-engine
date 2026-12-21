## Video Capture System

Cross-platform webcam/video capture via `VideoCaptureDevice`.

### Architecture

| File | Purpose |
|------|---------|
| `VideoCaptureDevice.hpp` | Common interface: `enumerateDevices()`, `open()`, `captureFrame()`, `close()` |
| `VideoCaptureDevice.cpp` | Shared code: `width()`, `height()`, `convertYUYVtoRGBA()` |
| `VideoCaptureDevice.linux.cpp` | V4L2 implementation (synchronous mmap) |
| `VideoCaptureDevice.mac.mm` | AVFoundation implementation (async delegate → sync copy) |
| `VideoCaptureDevice.windows.cpp` | Media Foundation implementation (synchronous IMFSourceReader) |

### Platform-Specific Details

**Linux (V4L2):**
- Direct `open()` → `ioctl(VIDIOC_*)` → `mmap` buffer → `select()` for frame readiness
- Format: YUYV (converted via shared `convertYUYVtoRGBA()`)

**macOS (AVFoundation):**
- `FrameCaptureDelegate` (ObjC class in .mm) receives frames asynchronously via `AVCaptureVideoDataOutputSampleBufferDelegate`
- Latest frame stored in `std::mutex`-protected buffer with `std::condition_variable` for first-frame synchronization
- `MacCaptureContext` struct (stored via `void* m_platformHandle`) holds `AVCaptureSession`, input, output, delegate, dispatch queue
- `open()` waits up to 3s for first frame arrival (AVFoundation's `startRunning` is async)
- The camera access is read first (TCC, owner decision 2026-10-01): never asked → requested asynchronously and this
  `open()` refused (`Camera access requested: grant it, then open the device again.`); denied → refused
- **Size: the device's closest format** (owner decision 2026-12-19, see § The requested size below)
- Format: BGRA (converted to RGBA by swapping B↔R per pixel)
- Uses `AVCaptureDeviceDiscoverySession` for device enumeration (handles deprecation of `devicesWithMediaType:`)
- All ObjC code wrapped in `@autoreleasepool`

**Windows (Media Foundation):**
- `MFCaptureContext` struct (stored via `void* m_platformHandle`) holds `IMFSourceReader`, `IMFMediaSource`, format/COM flags
- `open()` tries RGB32 first, falls back to YUY2
- RGB32 (BGRA) → RGBA via B↔R swap; YUY2 via shared `convertYUYVtoRGBA()`
- COM lifecycle: `CoInitializeEx`/`CoUninitialize` with `RPC_E_CHANGED_MODE` handling
- MF lifecycle: `MFStartup`/`MFShutdown` tracked per context
- String conversions use `convertWideToUTF8()`/`convertUTF8ToWide()` from `Helpers.hpp` (**no local duplicates**)

### CMake Dependencies (`SetupVideoCapture.cmake`)

| Platform | Linked Libraries |
|----------|-----------------|
| macOS | `AVFoundation`, `CoreMedia`, `CoreVideo` frameworks |
| Windows | `Mfplat.lib`, `Mfreadwrite.lib`, `Mf.lib`, `Mfuuid.lib` |
| Linux | None (V4L2 uses kernel headers) |

---

## Frame checks (triad 14, 2026-10-01)

- `convertYUYVtoRGBA()` returns `bool`: it refuses an odd width (YUYV packs pixel pairs; an odd pixel count wrote past
  the output), a row stride below the packed row, and source data shorter than the frame. It honours the stride
  (V4L2 `bytesperline`), so a padded row no longer skews the image.
- Linux refuses a device whose negotiated format is not YUYV (an MJPEG-only webcam answered `S_FMT` with another format,
  decoded as garbage). A short frame makes `captureFrame()` fail with a warning instead of returning stale data.
- Windows: the RGB32 path checks the buffer length (an over-read before), the frame size is read again on
  `MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED`, and `MFGetAttributeSize()`'s result is checked.
- macOS: the frame callback checks the lock, the base address, the BGRA non-planar format and the row length; `close()`
  detaches the delegate and drains the capture queue before freeing it.
- The platform objects live in `std::unique_ptr< PlatformContext > m_platformContext` (it was an owning `void *`).
- Measured on Linux (`/dev/video0`): YUYV 640×480 captured through projet-alpha's KeyP, 0 VUID.

---

## The requested size (macOS, 2026-12-19)

`open(devicePath, width, height)` receives the requested size (`Core/Video/Capture/Width` / `Height`, 640×480 by
default). Owner decision 2026-12-19: the request is a HINT, the device's closest format is used, and the size
actually DELIVERED is what the log and `width()` / `height()` report.

- **Before**: `open()` picked one of four session presets (640×480, 1280×720, 1920×1080, High) on an
  `AVCaptureSession` that had no input yet, then added the camera, and logged the requested size. The macOS peer
  (M2, built-in camera, 2026-10-01) got 1920×1080 frames from a log saying 640×480; `captureFrame()` then corrected
  `width()` / `height()` to the delivered size, so only the log lied.
- **Now** (`VideoCaptureDevice.mac.mm`): the input, the output and the format are configured in ONE session
  transaction (`beginConfiguration` … `commitConfiguration`). The input is added first, then `closestFormat()` walks
  `AVCaptureDevice.formats` and picks: the exact size; else the smallest format at least as large in both dimensions;
  else (every format smaller) the largest; among equal sizes, the highest frame rate. The video data output's
  `videoSettings` carry that format's `kCVPixelBufferWidthKey` / `kCVPixelBufferHeightKey` (no scaling: the frames are
  the camera's), the output is added, and the format is set LAST with `lockForConfiguration` + `setActiveFormat:`;
  `commitConfiguration` applies everything together. A refused lock or a device without a format keeps the current
  format, with a warning.
- ⚠️ macOS has no `AVCaptureSessionPresetInputPriority` (`API_UNAVAILABLE(macos)` in the SDK; it is the iOS behaviour
  that `setActiveFormat:` switches the session to it). The session keeps its preset (`High`), and a video data output
  WITHOUT a size scales every frame to it: setting the active format alone gave `format 640x480, delivered 1920x1080`
  (2026-12-21). `docs/caution-points.md` § *macOS: a video data output scales to the session preset*.
- The log line gives the three sizes: `Video capture device '<id>' opened successfully on macOS (requested 640x480,
  format 640x480, delivered 640x480).` — `format` is the device's `activeFormat` read back once the session runs (what
  the camera really does, not what was asked); `delivered` is the first frame's `CVPixelBufferGetWidth` / `Height`
  (`latestFrameDimensions` of the delegate); without a first frame within 3 s it stays the format's size.
- No scaling: a camera without the requested size gives the closest one, never a resized image (no CPU cost, no
  aspect distortion).
- Parity: Unity's `WebCamTexture(width, height)` takes the size as a request, opens the closest supported mode and
  reports the real one through `.width` / `.height`; Unreal Engine 5's Media Framework capture also picks among the
  device's track formats. The engine is at parity.
- The camera of the M6 test machine (USB, 046d:0821) lists 640×480 (`420v`, 60 fps; `yuvs`, 30 fps) among 54 formats
  from 160×120 to 2592×1944 (listed 2026-12-19): for a 640×480 request the rule picks `420v` 640×480 at 60 fps.

**Verified on macOS (Apple M6, macOS 27.2.1, MoltenVK, Release, 2026-12-21)**, USB camera 046d:0821 (28 distinct
sizes from 160×120 to 2592×1944), projet-alpha's KeyP pressed twice through the console on a window-less instance per
request, a settings copy per size, the validation layer loaded, 0 VUID in every run:

| Requested | `format` (read back) | `delivered` (first frame) | Saved PNG | Rule |
|---|---|---|---|---|
| 640×480 | 640×480 | 640×480 | 640×480 ×2 | exact |
| 800×600 | 800×600 | 800×600 | 800×600 ×2 | exact |
| 1000×700 | 1280×720 | 1280×720 | 1280×720 ×2 | smallest covering (1024×576 is too short) |
| 4000×3000 | 2592×1944 | 2592×1944 | 2592×1944 ×2 | none covers: the largest |

Before the fix (engine `a2be10c8`, same camera, 800×600 requested): `opened successfully on macOS (800x600)` and two
1920×1080 PNG — the defect reproduced. The first version of the fix (format set, output not sized) gave `requested
640x480, format 640x480, delivered 1920x1080`: the preset trap above. Run file:
`docs/rundb/2026-12-21-apple-m6-video-capture-requested-size.md`.
