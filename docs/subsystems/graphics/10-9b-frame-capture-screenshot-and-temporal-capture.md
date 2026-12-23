## 9b. Frame capture — screenshot and TEMPORAL capture (Graphics::FrameCapture, Sep 2026)

What is PRESENTED is captured INSIDE its own frame: `Renderer::renderFrame()` records, after the
last pass that writes the swap-chain image (UI overlay included) and before `commandBuffer->end()`,
a barrier final layout → `TRANSFER_SRC`, a copy into a staging buffer, a barrier back and a
buffer barrier `TRANSFER_WRITE → HOST_READ`. The copy rides the frame's own submit and fence; the
slot's next fence wait (`onFrameSlotRetired()`) proves it complete. It replaced
`SwapChain::capture()`, which downloaded an image the presentation engine owned
(`UNASSIGNED-non-acquired-swapchain-image-used` on MoltenVK and the Windows layers; the method now
refuses) and `Renderer::captureFramebuffer()` (deleted).
- **Screenshot**: `Renderer::captureFrames(1, false, timeout)` — console `screenshot()` and F12
  WAIT for the file (owner decision 2026-09-23: the console contract "Screenshot saved: <path>"
  holds). `<unix seconds>.png`.
- **Temporal capture** (DEV tool, owner request 2026-09-23, against shimmer and temporal artefacts):
  console `Core.RendererService.temporalCapture([N = 5])` — N CONSECUTIVE presented frames,
  `<unix seconds>-<n>.png` (n from 0) plus `<unix seconds>.json`: per frame the renderer frame
  serial, CPU record time and delta, TAA jitter (NDC and pixels), camera position, view matrix and
  exposure triad (+ auto flag). The N staging buffers are allocated at ARM time and nothing is
  read on the CPU before the last frame's fence (owner decision): the captured frames cost one GPU
  copy each, so they are the frames of a normal run. Read-back, PNG encoding (`parallelFor`) and
  the JSON run on the thread pool afterwards. Budget `FrameCapture::MaxCaptureBytes` = 1 GiB (57
  frames at 2880×1620); a larger request is refused with the maximum.
- Analysis: `tools/temporal-analysis.py <stem|json>` — the protocol of projet-alpha's
  `docs/temporal-stability-measurement.md` on the consecutive frames (flatness, per-pixel
  peak-to-peak and its tails, bands, worst tiles, gradient/Laplacian signature, `-ptp.png` and
  `-heat.png` maps).
- ⚠️ The TAA jitter is a Halton (2,3) cycle of **8** frames (verified in the JSON: the offsets repeat
  from frame 8): capture ≥ 8 frames to see a whole cycle; the default 5 does not.
- ⚠️ A swap-chain recreation (resize) abandons a running capture (its frames must share one extent
  and have no hole); so does an abandoned frame (a failed submit).
- ⚠️⚠️ **The stem is UNIQUE** (fixed 2026-09-24): still an integer `<unix seconds>`, but a second
  already used — by this process or by a file on disk — moves it to the next free one. Two
  screenshots in the same second used to share a name and the second failed ("Unable to write …
  (does it already exist?)"), reproduced by two `screenshot()` 0.3 s apart. A stem may therefore run
  a few seconds ahead of the clock in a burst: read the path the command answers, never rebuild it.
  The rule is ONE function since 2026-11-15, `FrameCapture::firstFreeStem(directory, prefix, suffixes, notBefore)`
  (public, static): the first second from now on for which no file `<prefix><stem><suffix>` exists, searched
  `StemSearchSpan` (3600) seconds ahead at most — past it the last candidate is returned and the write refuses to
  overwrite. `arm()` calls it with its own "not before" (`m_lastStem + 1`, under its lock) and the three suffixes of
  a capture; the console's `dumpRenderTarget` calls it with the prefix `rt-dump-` and the suffixes of its layer
  (`docs/render-targets.md`). Measured (Linux, Release): 4 `screenshot()` in 1.09 s, 4 distinct paths, 4 files.
  **Verified on the three OS (2026-11-15):** macOS (4 in 1.07 s) and Windows (4 in 0.45 s) answer four distinct
  paths, the four files exist and differ. The "second screenshot replaced the first" both peers had reported in
  October 2026 (the former item `screenshot-same-second-overwrite`) does not reproduce: a script which REBUILDS the
  name from the clock reads one file twice — the stem runs ahead of the clock in a burst. Read the path the command
  answers. The dumps: 10 distinct files of 10 on macOS (1.58 s) and on Windows (1.78 s).
- ⚠️⚠️ **A timed-out capture is CANCELLED** (fixed 2026-09-24): `waitForCompletion()` stops asking
  for frames, lets the copies already RECORDED drain through their fences (a recorded, not yet
  submitted copy is in flight too: its command buffer references the staging buffer) and goes back
  to idle, writing and publishing nothing (`A timed-out capture was cancelled and its frames
  released.`). It used to stay ARMED: the next request was refused "A capture is already in
  progress" and its late result went to nobody — seen on Windows right after a runtime scene switch
  (why no frame came: the next point). Stress-tested with a 20 ms timeout: 20 cancellations in a row, 20 releases,
  0 VUID. A request while a cancelled capture drains answers "retry in a moment".
- ⚠️⚠️ **A capture right after a switch to a scene whose pipelines are COLD waits for the render thread's
  compile frame** (the former item `screenshot-lost-across-scene-switch`, closed 2026-12-19 as a symptom of
  `logic-stalls-on-runtime-pipeline-compile`, P1 — the cure). The render thread creates every pipeline of the new
  scene at first use, INSIDE its frame (`Scene::prepareRender()` → `populateRenderLists()` → … →
  `GraphicsPipeline::createOnHardware()`), and presents nothing until the frame ends; the capture's 5 s run out and
  it answers honestly `Screenshot failed: No frame was presented within 5000 ms: the capture was cancelled.`
  The requests that follow answer "frames still on the GPU: retry" until that frame retires. Measured on Windows
  (2026-12-19, Intel UHD Raptor Lake-S, driver 32.0.101.7088, scenes never compiled on that iGPU: the Intel driver
  keeps its own disk shader cache, so an empty engine cache directory is not cold): after `basic-scenery` reported
  itself loaded, the render thread created 34 pipelines (10.8 s, up to 600 ms each) and the frames of the cancelled
  capture were released 12.15 s later, 0.02 s after the last creation; `citadel`: 156 creations over 81.5 s, a
  screenshot sent at once and another one 20.6 s later both timed out. The stacks during the wait (the P1 item holds
  them) rule out a deadlock: the main thread sleeps in `FrameCapture::waitForCompletion()`, nothing waits on it.
  On the RTX 3500 Ada the same switches answer in 0.24-1.47 s, a request sent DURING the switch included (menu open
  or not, 42 of 42), and warm switches on the Intel in 0.77-2.75 s (FIFO, 21 of 21). Not a capture defect: a
  screenshot is the next frame rendered, as in UE5 and Unity; a scene that compiles nothing on render (P1) has no
  such window.
- ⚠️⚠️ **A shutdown finishes the files first** (fixed 2026-12-23): `Renderer::onTerminate()` calls `FrameCapture::finish()` while the
  device is alive. An armed capture is abandoned. One being written is written whole; when its job had not started yet, it is
  taken back from the pool and written on the spot, so the shutdown never waits for the pool's other jobs and no file is lost. The
  log says `A capture is still being written: waiting for its files...`, and a failure to write is logged there, nobody waiting for
  the answer any more. Before, the write outlived the device and crashed (`docs/caution-points.md` § *a shutdown while a capture is
  being written crashed*). `abandon()` leaves a capture that is being written alone: a swap-chain recreation does not lose it.
- ⚠️ With MAILBOX presentation a submitted image may be replaced before it is displayed: the capture
  holds what the renderer produced, frame after frame.
- RushMaker records its video copy on the same hook since 2026-09-25 (§ 10, *Pipeline*): it used to
  copy AFTER the present, on another queue, and the video jumped back 3-4 frames.
