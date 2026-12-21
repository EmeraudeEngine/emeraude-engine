---
id: 2026-12-21-apple-m6-video-capture-requested-size
title: macOS video capture — the requested size against the device's closest format, before and after the fix
date: 2026-12-21
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 (Metal 4); USB camera 046d:0821"
    os: "macOS 27.2.1"
    driver: "MoltenVK 1.4.2; Metal driver com.apple.AGXG18G 362.5.1"
build: Release
heads:
  emeraude-engine: "develop@a2be10c8b942cbee5b9af2785103f984a516e786 + the fix, uncommitted (after); develop@c4dccbc4d0cea606eb55a9c1ef28f21648ee53d4 (before: its src/ is identical to a2be10c8's)"
  emeraude-base: "develop@5eec24e6ede123657611be83f81fddf63d306a4f (after); develop@21835a88bc03b327d73c5954a1460f953532e96a (before)"
  projet-alpha: "main@a1fce73e2f6669381b204bcf65a9ed6477113c50 (after); main@872a66fe66d2734be8d70da94f17b23e55a83cc2 (before)"
idle: true
supersedes: []
tags: [video-capture, macos, avfoundation, session-preset]
---

# macOS video capture — the requested size against the device's closest format, before and after the fix

## Goal

Item `macos-video-capture-ignores-requested-size`: does `VideoCaptureDevice::open()` on macOS deliver the device's
closest format to the requested size (owner decisions 2026-12-19 and 2026-12-20: the exact size, else the smallest
format covering both dimensions, else the largest; never a scaled image), and does its log line say what is delivered?

## Setup

- projet-alpha `--load-demo collision-debug --window-less`, a settings COPY per run with `Core/Video/Capture/Enable`
  true and `Core/Video/Capture/Width` / `Height` set to the request, `--disable-settings-autosave`, the journal in a
  scratch directory, console and MCP on test ports, `--set-vk-layers=VK_LAYER_KHRONOS_validation` (loaded: `Insert
  instance layer "VK_LAYER_KHRONOS_validation"` in every run), the sound to a wave file.
- After `Scene '…' loaded !`, `Core.InputManagerService.keyPress(80, 0)` (KeyP: open the device, capture a frame, save
  a PNG) twice, 3 s apart, then `Core.shutdown()`.
- The camera lists 28 distinct sizes: 160×120, 176×144, 320×176, 320×240, 352×288, 432×240, 544×288, 640×360,
  640×480, 752×416, 800×448, 800×600, 864×480, 960×544, 960×720, 1024×576, 1184×656, 1280×720, 1280×960, 1392×768,
  1504×832, 1600×896, 1600×1200, 1712×960, 1792×1008, 1920×1080, 2048×1536, 2592×1944.
- Camera access: granted to the application by a person beforehand (TCC).

## Results

The journal line of each run (the device id is the camera's `uniqueID`):

| Run | Line | PNG ×2 | VUID |
|---|---|---|---|
| before, 800×600 | `Video capture device '0x100000046d0821' opened successfully on macOS (800x600).` | 1920×1080 | 0 |
| fix v1, 640×480 | `… opened successfully on macOS (requested 640x480, format 640x480, delivered 1920x1080).` | 1920×1080 | 0 |
| after, 640×480 | `… opened successfully on macOS (requested 640x480, format 640x480, delivered 640x480).` | 640×480 | 0 |
| after, 800×600 | `… opened successfully on macOS (requested 800x600, format 800x600, delivered 800x600).` | 800×600 | 0 |
| after, 1000×700 | `… opened successfully on macOS (requested 1000x700, format 1280x720, delivered 1280x720).` | 1280×720 | 0 |
| after, 4000×3000 | `… opened successfully on macOS (requested 4000x3000, format 2592x1944, delivered 2592x1944).` | 2592×1944 | 0 |

`format` is the device's `activeFormat` read back once the session runs; `delivered` is the first frame's
`CVPixelBufferGetWidth` / `CVPixelBufferGetHeight`. One `[Error]` per run, expected: `There is no audio input device
on the system!` (the wave-file audio mode has no input device).

## Observations

- Before: the log gave the request, the frames were 1920×1080 (the session preset `High`): the defect reported by the
  macOS peer on 2026-10-01 (M2, built-in camera), reproduced on another camera.
- Fix v1 (the input added first, then `setActiveFormat:`) set the device right (`format 640x480`) and still delivered
  1920×1080: on macOS the session keeps its preset (there is no `AVCaptureSessionPresetInputPriority` there) and a
  video data output without a size scales every frame to it. The final fix sizes the output to the chosen format and
  configures input, output and format in one `beginConfiguration` / `commitConfiguration`.
- 1000×700 → 1280×720: the smallest size covering both dimensions (1024×576 is too short, 960×720 too narrow).
- 4000×3000 → 2592×1944: no format covers it, the largest is taken.

## References

- Item `docs/todo/macos-video-capture-ignores-requested-size.md`.
- `docs/subsystems/platformspecific/11-video-capture-system.md` § The requested size.
- `docs/caution-points.md` § *macOS: a video data output scales to the session preset*.
