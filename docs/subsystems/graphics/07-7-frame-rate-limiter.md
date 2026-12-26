## 7. Frame Rate Limiter

Optional software frame rate limiter for precise FPS control.

**Settings key:** `Core/Video/FrameRateLimit` (default: 0)

| Value | Behavior |
|-------|----------|
| `0` | Disabled (unlimited FPS) |
| `60` | Limit to 60 FPS |
| `144` | Limit to 144 FPS |
| etc. | Target FPS value |

**Implementation** (`Renderer::applyFrameRateLimit()`, at the end of `renderFrame()`, render thread):
- An **absolute deadline** (2026-12-20, owner decision): deadline N = origin + N × 1e9 / limit ns, recomputed from an
  integer frame index (never accumulated). A late wake-up shortens the next wait instead of adding to every frame. A
  frame that ends past its deadline does not wait; a debt above 4 periods (a load, a pause) re-anchors the origin
  instead of a burst. The first limited frame anchors the origin.
- `sleep_until(deadline − 1 ms)`, then a `yield()` spin to the deadline (the timer's own resolution).
- **macOS**: `Core::renderingTask()` puts the render thread under the time-constraint policy
  (`PlatformSpecific::setCurrentThreadTimeConstraint(period, period / 2)`) when a limit is set, for the reason of
  `docs/caution-points.md` § *macOS coalesces every non-real-time timed wait*. ⚠️ A frame that overruns that budget was not measured: the logic
  thread gave this policy up on 2026-12-26 because of it (item `macos-saturated-logic-thread-on-the-slow-cores`). A refusal is a warning; the deadline alone
  still keeps the average rate. The limit is read once at the renderer's initialization.
- ⚠️ **Before 2026-12-20 the deadline was RELATIVE** to the frame's start (`beginFrame()`): every overshoot of the sleep
  was added to every frame. On macOS (Apple M6, window-less, no vertical-sync wait) the sleep overshot by 4.3-6.6 ms on
  average (10 ms at most; 85 % of the sleeps by more than 2 ms): a limit of 30 / 48 / 60 gave 25.7 / 39.2 / 48.9 FPS. Now
  29.93-30.07 / 47.92-48.12 / 59.93-60.07 over 3 launches, the render thread at priority 97R in `ps -M`, 0 VUID (run
  `docs/rundb/2026-12-20-apple-m6-frame-rate-limiter-absolute-deadline.md`). Linux (RTX 3070 Ti, window-less): 29.94-30.07
  / 47.91-47.96 / 59.87-60.06, as before the change (run `docs/rundb/2026-12-20-rtx-3070-ti-frame-rate-limiter-absolute-deadline.md`).
  Windows on a window: the Intel iGPU, FIFO only at 165 Hz, 29.94-30.06 at 30 (22.0 with the relative deadline: 1/30 s
  is 5.5 vertical blanks there) and NVIDIA MAILBOX on the limit too (run
  `docs/rundb/2026-12-20-multi-frame-rate-limiter-windows-on-a-window.md`).
- The deadline is split into whole seconds and a remainder (`N / limit` s + `(N % limit) × 1e9 / limit` ns): `N × 1e9`
  would wrap 64 bits after 1.8e10 frames (213 days at 1000 FPS); the split is exact for 292 years.
- Parity: Unreal Engine 5 (`t.MaxFPS`: a sleep, then a short spin) and Unity (`Application.targetFrameRate`) pace the
  CPU with a timed wait too; the absolute deadline keeps the average rate on every OS and the real-time wake-up keeps
  each frame regular on macOS. Not measured against them on the same machine.

**When to use:**
- Linux with compositor (GNOME/KDE): VSync OFF + FrameRateLimit ON
- Reduce GPU power consumption without VSync
- Consistent frame pacing for recording/streaming

**Code references:**
- `Renderer.cpp:renderFrame()` - Frame limiting logic at end of function
- `Renderer.cpp:onInitialize()` - Setting initialization
- `Renderer.hpp:m_frameRateLimit`, `m_frameDuration`, `m_frameLimiterOrigin`, `m_framesSinceLimiterOrigin`,
  `frameRateLimitPeriod()`
- `Core.cpp:renderingTask()` - the macOS time-constraint policy of the render thread
- `SettingKeys.hpp:VideoFrameRateLimitKey`
