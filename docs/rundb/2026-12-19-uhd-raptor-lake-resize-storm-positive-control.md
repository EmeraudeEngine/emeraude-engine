---
id: 2026-12-19-uhd-raptor-lake-resize-storm-positive-control
title: The resize-storm bench at the heads before the fix does not hang either (Intel iGPU, Windows)
date: 2026-12-19
kind: test-series
machines:
  - hardware: "Lenovo laptop, Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, Intel UHD Graphics (Raptor Lake-S mobile, forced) + NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB (not used)"
    os: "Windows 11 (26H2)"
    driver: "'Intel(R) UHD Graphics' (vendor 0x8086, device 0xa788, driver Intel 32.0.101.7088)"
build: Release (MSVC, 915/915, 0 error / 0 warning)
heads:
  projet-alpha: main@b1cc317 (2026-11-19, before engine 79b4533f)
  emeraude-engine: develop@1c01630f (the parent of 79b4533f)
  emeraude-base: develop@f3f6334 (the last develop commit before 2026-11-18 23:03)
idle: unknown
supersedes: []
tags: [vulkan, intel, windows, resize, swap-chain, deadlock, positive-control, peer]
---

# The resize-storm bench at the heads before the fix does not hang either (Intel iGPU, Windows)

## Goal

Owner, 2026-12-19: a positive control before closing item `intel-hang-render-thread-frees-memory-during-resize`. Replay
the bench of run `2026-12-19-uhd-raptor-lake-resize-storm-current-head` at heads older than engine `79b4533f` (the
change that moved the release of what a recreation retires next to its `waitIdle()`): if it hangs, the bench is proven
and the item closes on the audit; if it does not, the bench cannot catch the defect and the item stays open. Run by the
Windows peer session, recorded here by the owning session from its report.

## Setup

- Old worktrees at the heads above, submodules identical to the current checkouts; MSVC Release, EXIT=0.
- The current-head bench, exactly: `ForceGPU` Intel through a settings copy, VSync off, `FrameRateLimit = 100000`
  (the pacing stands down: the limiter check is present at 1c01630f); 30 menu bursts + 10 scene bursts (`default`) per
  launch; bursts of 20 back-to-back resizes, 3 s apart; 4 launches without the validation layer, then 1 with it.
- Journal: `Graphics capable physical device selected: Intel(R) RaptorLake-S Mobile Graphics Controller (FORCED)`.

## Results

- Valid launches: 5, 200 bursts (150 menu + 50 scene): **0 hang**.
- 0 `VUID-`, 0 `[Error]`, every exit 0. Layer proven loaded on one launch (`Insert instance layer
  "VK_LAYER_KHRONOS_validation"`).
- Menu ~375-410 FPS, scene ~44 FPS.
- 531 journal lines match `swap.?chain.*recreat|recreating the swap` (112 / 106 / 105 / 105 / 103 per launch).
- One more launch is NOT counted: the first launch of the fresh binary started in 27.3 s (a cold driver cache, against
  3.0 s afterwards); the client's 20 s console timeout expired before any resize and the script killed its own
  process. A replacement launch was added.

## Observations

- **The bench does not catch the hang even at the heads before the fix.** "Not reproduced" at the current head is
  therefore no proof that the defect is gone; the item stays open (owner's rule).
- A difference seen, not proven: the report's hangs (2026-10-14) came from a bare menu presenting at ~4 800 FPS; at
  these heads the menu presents at ~380 FPS on the iGPU even unpaced (the menu is heavier now), so the old present
  rate cannot be recreated at these heads.
- The next step, an owner decision: the report's own head `900846fe` (2026-10-13, 11 of 11 hangs then) with projet-alpha
  of that date, its older web-engine archive (~370 MB download) and that era's ext-deps (which may no longer build).
  It would tell whether the procedure still catches the hang on today's driver and OS.

## References

- Item `intel-hang-render-thread-frees-memory-during-resize`; run `2026-12-19-uhd-raptor-lake-resize-storm-current-head`;
  Vulkan doc 12.
