---
id: macos-video-capture-ignores-requested-size
title: macOS video capture delivers 1920x1080 frames while it logs the requested 640x480
status: in-progress
priority: high
scope: PlatformSpecific/VideoCaptureDevice.mac.mm
opened: 2026-10-01
tags: [macos, video-capture, avfoundation]
needs: [macos, person]
---

# macOS video capture delivers 1920x1080 frames while it logs the requested 640x480

## Why

Measured by the macOS peer (triad 14, 2026-10-01, M2 + its built-in camera): the log says
`Video capture device '…' opened successfully on macOS (640x480)` (the `Core/Video/Capture/Width` / `Height`
defaults), but the three captures saved through KeyP were 1920×1080 RGBA. Either the requested size never reaches
the capture session, or the log reports the request instead of the delivered size. Linux (V4L2) and Windows (MF) both
delivered the requested 640×480.

## Where it stands (2026-12-19)

- Still present at engine 5eca619b. `open()` sets one of four presets on a session that has no input yet, adds the
  camera afterwards, and logs the REQUESTED size; `captureFrame()` then corrects `width()` / `height()` to the delivered
  size, so only the log and the first `width()` / `height()` lie.
- Owner decision 2026-12-19: the device's CLOSEST format (Unity's `WebCamTexture(width, height)` treats the size as a
  hint and reports the real one; UE5's Media Framework capture picks among the device's track formats). Scaling every
  frame on the CPU and refusing a size that is not exact were set aside. The macOS fix is written and gated, not proven:
  input added first, `AVCaptureDevice.formats` walked (the exact size, else the smallest covering both dimensions, else
  the largest; the highest frame rate between equal sizes — owner decision 2026-12-20, "covering first": never smaller
  than asked when the camera can do better), `setActiveFormat:` under `lockForConfiguration`, the size of the first
  frame taken.
- One log line on the three OS: `Video capture device '<id>' opened successfully on <Linux|macOS|Windows> (requested
  <W>x<H>, format <W>x<H>, delivered <W>x<H>).` — `format`: what V4L2 `VIDIOC_S_FMT` answered, the media type Media
  Foundation's reader kept (`MF_MT_FRAME_SIZE`), the active format on macOS; `delivered`: the first frame's size if one
  arrived during `open()`, else the format's. `width()` / `height()` return the delivered size.
- ⚠️ Blocked on a person: the first KeyP on a window-less instance traced `Camera access requested: grant it, then open
  the device again.` — macOS had never given the camera to the application, the engine asked without blocking (as
  designed) and the system dialog waits at the console. A person must click Allow; then the reproduction (old binary)
  and the proof (fixed binary). The test camera (USB) lists 54 formats from 160×120 to 2592×1944 with 640×480 active
  by default: the repro reads the log line and requests a size the old preset table maps badly (800×600).

## What remains

- [ ] Find the cause. Lead, not verified: `open()` calls `canSetSessionPreset:` / `setSessionPreset:` BEFORE
  `addInput:`, on a session that has no input yet. The preset's availability depends on the device, so the call may be
  refused silently, and the session keeps its default (`AVCaptureSessionPresetHigh`). Set the preset after the input is
  added (or pick the device's `activeFormat` inside `lockForConfiguration`), and trace when it is refused.
- [ ] Log the size actually delivered (the first frame's `CVPixelBufferGetWidth` / `Height`), on the three OS.
- [ ] Re-test on macOS: the frames have the requested size, and the log line matches them.

State on 2026-12-21: the macOS lane holds a patch (not integrated; `VideoCaptureDevice.mac.mm`: the closest format
covering the request, set through `setActiveFormat`, a log line requested / format / delivered; and platformspecific
doc 11), sha256 `04179f59b12b49b8ff9b383db8128b9661e26670866cce3d9458ac00e8ee700d`, applying on engine `18e009ad`; its
gate was OK. Its runtime proof is missing: the camera's privacy grant on the Mac needs a person at the machine.

## References

- `src/PlatformSpecific/VideoCaptureDevice.mac.mm` `open()` (the preset block, then `addInput:`).
- Apple, `AVCaptureSession.sessionPreset` and `canSetSessionPreset:`.
- projet-alpha `docs/plans/triad-engine-pass-report.md` (per-section record) § 14 (6).
