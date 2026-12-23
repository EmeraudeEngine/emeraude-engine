---
id: 2026-12-23-rtx-3070-ti-movie-frames-leased-at-their-check
title: The frames of a movie are leased while they are compared, and the default movie is drawn - no animated texture lost any more
date: 2026-12-23
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357. ThreadSanitizer runs: the software device, llvmpipe (LLVM 19.1.7, 256 bits)."
build: Release (the slowed release, the broken movie); Debug (the broken movie); Debug with ThreadSanitizer (the races)
heads:
  projet-alpha: main@4a6753b4
  emeraude-engine: develop@396e4f08 (before), develop@5ede3482 (documents only) + this change, uncommitted (after)
  emeraude-base: develop@02a97008
idle: false (up to six instances of the series at a time; the analysis of the lot beside the runs of the other movies)
supersedes: []
tags: [tsan, concurrency, loading, textures, memory, fallback]
---

# The frames of a movie are leased while they are compared, and the default movie is drawn

## Goal

Two defects that together made an explosion or a fire disappear (`docs/caution-points.md` § *an animated texture missing at
random after a scene change*):

1. a movie compared its frames without a lease, while the release pass emptied the images they show;
2. the default movie, which should replace a movie that failed, had three channels: no upload takes them.

Are both gone, and does the lease add work to a load?

## Setup

- The testbed, window-less, no CEF, no sound device, each instance with its own configuration and cache folders. "Before" is the
  engine's library of the head without this change, put in front of the new one at launch: the application's binary is the same.
- **The slowed release** (Release, the real GPU). A pass lasts too short a time there to meet a movie's check by chance. The debugger
  stops at each image released and sleeps 20 ms, the other threads running:

  ```
  break EmEn::Graphics::ImageResource::onReleaseLocalData
  commands
  silent
  printf "RELEASING\n"
  call (int)usleep(20000)
  continue
  end
  run
  ```

  `default`, `Stage.loadDemo(node-relation)`, then `Stage.loadDemo(default)` 0.2, 0.5 or 1.2 s after the first "RELEASING".
- **ThreadSanitizer**: `default` / `node-relation` in turn, four changes 5 s apart, or `reflexion-debug` / `node-relation`, three changes.
- **The broken movie**: `game-logic`, whose fire is the movie `fire001`, on a copy of the data folder where that movie asks for a frame
  that does not exist (61 frames of 60, or a wrong image name). The validation layer loaded and proven
  (`Insert instance layer "VK_LAYER_KHRONOS_validation"`). The pictures come from `screenshot()` and were looked at.

## Results

**The slowed release**, Release on the RTX 3070 Ti

| The scene changes after | Before: movies refused | After: movies refused |
|---|---|---|
| 0.2 s (10 or 11 images released) | `fire001` | none |
| 0.5 s (23 or 24 images) | `explosion001`, `explosion003`, `fire001` | none |
| 1.2 s (54 or 55 images) | `explosion002`, `fire001` | none |

Before, for example: `Unable to load the movie 'fire001': frame 27 is 0x0 with 3 channel(s) but frame 0 is 64x64 with 4 !`. After, the
only `[Error]` is the missing microphone.

**ThreadSanitizer**

| | Launches | That lost movies | Reports on the check |
|---|---|---|---|
| Before | 6 | 3 (four, one and four movies) | 4, in two launches |
| After | 12 | 0 | 0 |

**The broken movie**, `game-logic`, 0 `VUID-` everywhere

| | Before | After |
|---|---|---|
| Release, 61 frames asked | nothing drawn, 30 lines of errors | the default movie drawn (a square of noise), 4 lines: the missing image |
| Release, a wrong image name | not run | the same |
| Debug, a wrong image name | nothing drawn, 28 lines | the default movie drawn (a plain colour), the same 4 lines |
| Release, the healthy movie | | the fire |

**The other refusals**, provoked on the code of after

| Provoked | Answer |
|---|---|
| a frame of the running scene's movie removed from the disk, the scene loaded again (`game-logic`, Release) | `Unable to load the movie 'fire001': frame 0 is empty !`, the default movie drawn, exit 0, 0 `VUID-` |
| the same while a slowed pass still holds the images, released (Release) | `Unable to load the movie 'fire001': the pixels of one of its images were released and cannot be loaded again !`, the default movie drawn, exit 0, 0 `VUID-` |
| the channel count of a frame forced to 3 with the debugger (`default`, Debug) | `Unable to load the movie 'explosion002': frame 0 has 3 channel(s), an animated texture takes 4 (RGBA) or 1 (grey-scale) !`, no error from the texture, exit 0 |

**The other movies**, Release, validation layer: `water-world` (7 movies, one of them generated: the water's normals), `doom-loader` (19, of which
13 flipbooks of the level), `sprite` (8): none refused, no `[Error]` but the microphone's, 0 `VUID-`, exit 0.

**The work of a load**: the journal's "The local data of '…' was reloaded from its store source" for the images of the movies. When the
whole set was released, 207 images, each reloaded once, before (one launch) as after (one launch): the check reloads them, the
upload that follows finds them there.

## Observations

- The images are there only because of the pass: the purge of a scene change drops what nobody holds, and the pass's snapshot holds
  every image. Loaded again without a pass in progress, `game-logic` read its images from the disk, as new resources.
- Without the debugger, 150 scene changes in Release, 4.75 to 6.4 s apart (the moment of the release), lost nothing on the code of
  before: the defect needs a slow or a busy machine. An absence of failure proved nothing here.
- One more ThreadSanitizer report, once, before the scene is loaded: the state of OpenAL Soft's reverb, created by the audio manager,
  read by the recorder's thread. The library is not instrumented, its atomics are invisible to the tool
  (`docs/caution-points.md` § *The ThreadSanitizer build of the engine*).
- In Release the noise of the default movie differs at each launch: five new entries in the texture cache each time.
- macOS and Windows were not run with this change.

## References

- `docs/subsystems/resources/03-resources-specific-rules.md` § CPU Copies,
  `docs/subsystems/resources/04-development-patterns.md` § *When a dependency FAILS*, `docs/caution-points.md`.
- Items `movie-refused-while-its-images-are-released` and `default-animated-texture-cannot-be-built`, closed by this change; found by
  `docs/rundb/2026-12-23-rtx-3070-ti-mesh-layers-read-once-published.md`.
