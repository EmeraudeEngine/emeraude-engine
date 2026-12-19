---
id: 2026-12-19-apple-m6-tracer-journal-lock-five-launches
title: The tracer's journal lock on macOS — five launches sharing one journal path
date: 2026-12-19
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores (2 Super, 4 Performance, 6 Efficiency), 16 GB unified memory, GPU Apple M6 12-core"
    os: "macOS 27.2.1"
    driver: "'Apple M6' (vendor 0x106b, device 0x0, driver com.apple.AGXG18G 362.5.1), MoltenVK"
build: Release
heads:
  emeraude-engine: develop@8a1510251ea4eb1f9866e8a6dae4308b5a1c21f2
  emeraude-base: develop@93d657751e9f81d09377706937268665f309d316
  projet-alpha: main@254c26ee4964512a3f329eee9fb2d081c615f5ed
idle: true
supersedes: []
tags: [tracer, logging, file-lock, macos, pipeline-cache]
---

# The tracer's journal lock on macOS — five launches sharing one journal path

## Goal

Does the tracer's journal lock (`Tracer`: one journal per live process, the base's `IO::FileLock` on a sidecar
`<journal>.lock`, POSIX `flock`) hold on macOS as it does on Windows and Linux (item
`tracer-truncates-a-journal-another-process-writes`)?

## Setup

- Reconfigure and Release build of the downstream testbed: EXIT 0, 554/554, 0 error, 0 warning.
- Base suite (Release): 3028 tests listed, 6 disabled; 3022 ran, 3015 passed, 7 skipped, 0 failed. `IOFileLock.*`
  10/10, `anotherProcessFindsTheLockHeldThenFree` included (a child process). The 7 skips are platform-gated
  (`BlobTrait.pathWithALoneSurrogate`, `NetworkHappyEyeballs` ×2, `NetworkHTTPSClientLive` ×3,
  `VertexFactoryShapeGenerator.shapeComputationsStartNoThread`).
- Five window-less launches, one journal directory `J` shared through `--enable-log=$J/journal.log`, each with its own
  CEF cache, ports 7780 / 17779 (A, C, D, E) and 7781 / 17781 (B), sound sent to OpenAL Soft's wave writer, the
  validation layer loaded in all five (`VK_LOADER_DEBUG`), no demo (menu only). No `--cache-directory`: the five used
  the default cache root.
  1. A alone; its first three lines saved.
  2. B beside A; then B stopped, A stopped (`Core.shutdown()`).
  3. C alone.
  4. D, killed with SIGKILL 3 s after its console listened.
  5. E alone.

## Results

| Step | Expectation | Result |
|---|---|---|
| 1 | A writes `journal.log` beside a 0-byte `journal.log.lock` | yes (`journal.log` 3 649 015 bytes, lock 0) |
| 2 | B writes `journal_2.log` and says why | yes, once: "The log file '<J>/journal.log' belongs to another running process (or could not be rotated) : this run writes '<J>/journal_2.log'." |
| 2 | A's head unchanged, byte for byte | yes |
| 2 | A ends with one header and its footer | yes: "====== Emeraude 1.5.1 execution …", last lines "*** Core level terminated ***" / "====== Log file closed properly ======"; sha256 6314e0dd…afc3, 3 694 043 bytes |
| 3 | `journal.previous.log` == A's journal | yes (6314e0dd…afc3) |
| 4 | D killed (wait code 137), its 4 CEF children gone 2 s later | yes; D's `journal.log` sha256 34ed0574…b8b3, 3 649 010 bytes |
| 5 | E writes `journal.log` itself (the lock died with D), no new slot | yes (still only `journal_2.*`) |
| 5 | `journal.previous.log` == D's journal | yes (34ed0574…b8b3) |

Final directory: `journal_2.log` 3 656 397, `journal_2.log.lock` 0, `journal.log` 3 693 394 (E: header 1, footer 1),
`journal.log.lock` 0, `journal.previous.log` 3 649 010.

Counts: every journal and every stderr holds one `[Error]`, "There is no audio input device on the system!" (the wave
driver has no capture); 0 `VUID-` everywhere. No process left; the captures folder unchanged (5 089 files before and
after).

## Observations

- The sidecar `journal_2.log.lock` (0 bytes) stays after the run, like `journal.log.lock`: by design, the lock is the
  `flock` on the open file, not the file's existence.
- **B ignored `Core.shutdown()` for 120 s** (then TERM, exit 143, so `journal_2.log` has a header and no footer). Its
  journal ends with "Graceful shutdown requested…", "All frames in-flight have completed.", then
  `Renderer::onTerminate()`'s "Waiting for the pipeline cache restore to finish (the driver cannot be
  interrupted)...": the restore thread was inside `Device::restorePipelineCache()` → `vkCreatePipelineCache` (MoltenVK)
  on a 23 548-byte blob that A, C, D and E each restored "in 0 ms". B's journal has its pipeline-cache UUID line but
  never "Pipeline cache restored"; the shutdown came about 3.6 s after B started. No `sample` of the wait was taken.
  Afterwards no `pipeline.cache.loading` marker was left and the cache file kept its size (23 604 bytes = header +
  23 548). Not reproduced in 3 attempts on a scratch copy of the cache root (`--cache-directory`, the pipeline cache,
  shader binaries and generated shaders copied): a second instance beside the first, shut down 5 s, 1 s and 0 s after
  its console listened, restored in 0 ms and exited 0 each time. Differences from the hung run: the real cache root
  (also holding a 1.8 GB texture cache) and the first launches after the rebuild.

## References

- Item `docs/todo/tracer-truncates-a-journal-another-process-writes.md` (the Windows and Linux runs of the same five
  launches are in its § Fixed).
- `docs/tracer-system.md`; base source-tree doc 35 (`IO::FileLock`).
