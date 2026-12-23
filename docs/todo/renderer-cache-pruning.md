---
id: renderer-cache-pruning
title: Prune the on-disk renderer caches automatically
status: open
priority: high
scope: Graphics/Renderer, Vulkan/Device (the pipeline cache)
opened: unknown
tags: [cache, housekeeping]
---

# Prune the on-disk renderer caches automatically

## Why

Nothing cleans the cache directories except `--clear-renderer-cache` (which since Aug 2026 clears
ALL THREE on-disk renderer caches: the SPIR-V binary cache, the `VkPipelineCache` and the texture
cache). The engine is pre-release, so this is a structural gap, not a backlog of user data.

Two shapes of it, both of which pruning must cover:

1. **A directory that stops being written to** — the generated-GLSL dump was renamed
   `shader-sources/` → `generated-shaders/`.
2. **Entries whose FILENAME stops being produced** because a content-addressed key scheme changed
   — the texture-cache key fix orphaned 40 entries here. Orphaned, not invalidated: nothing ever
   opens them, so no header check can catch them.
   **2026-12-19, every user at once**: emeraude-base's `Hash::FNV1a()` now hashes unsigned octets (a plain `char`
   is unsigned on Linux arm64 only, base doc 02 § Hash), so every key of `TextureCache::cacheKey()` (a hash of the
   decoded pixels, nearly all bytes >= 0x80) and of `GPUTextureSet::sourceHash()` changed on x86-64, Windows and
   macOS: each texture is encoded once more and the whole former cache stays on disk, unreachable (3 143 entries,
   6.8 GB on the Linux workstation). Owner, 2026-12-19: keep the reference FNV-1a and raise this item to high, done
   next (UE5 versions its DDC keys and deletes the files unused for N days; Unity bounds its caches by LRU).

Both were cleared by passing the switch by hand, which is exactly what a mechanism should make
unnecessary.

## Owner decisions

2026-12-19 (UE5 versions its DDC keys and deletes the files unused for N days; Unity bounds its caches by LRU):
- **"Tampon + LRU + âge"**: a schema stamp per directory (a missing or wrong stamp empties it), a use stamp touched on
  every hit, then pruning by age and by LRU;
- **"Au démarrage, en tâche de fond"**: one sweep at startup, on a thread the Renderer owns, never on a frame;
- **"Primitive dans la base"**: the mechanism is emeraude-base's (`IO/CacheDirectory.hpp`), the engine only calls it;
- **"Un budget commun"**: the texture cache and the SPIR-V cache share ONE size budget (`Core/Cache/MaxSizeGiB`,
  10 GiB) and one age limit (`Core/Cache/MaxUnusedDays`, 30); 0 = no limit;
- **"Tout vider"**: an absent or wrong stamp empties the directory;
- **"Pipeline cache et downloads hors lot"**: the `VkPipelineCache` (an opaque blob, below) and the download cache are
  not part of this lot.

2026-12-20: **"Cache coupé pour la session"** — when `ensureCacheSchema()` fails on a directory (disk full, not
writable, the stamp cannot be written), that cache is disabled until the next launch, with a warning: no entry of an
unknown schema is ever read (UE5 disables its local DDC the same way and goes on without it).

## What remains

- [x] The base primitive: emeraude-base `IO/CacheDirectory.hpp` (`ensureCacheSchema()`, `touchCacheEntry()`,
  `pruneCacheDirectories()`), develop b76acf0, source-tree doc 37.
- [ ] The engine side: `ensureCacheSchema()` on the texture cache and the SPIR-V cache before their first use (a
  failure disables that cache for the session); `touchCacheEntry()` on every hit (`TextureCache::tryLoad()`,
  `ShaderManager::checkBinaryFromCache()`); a vanished entry is a silent miss and leaves the index; one startup sweep
  on a `Base::Thread` the Renderer owns, under the two settings above; a report line; the rundb of the first sweep
  on the Linux workstation (the 6.8 GB of orphaned texture entries).
- [ ] The `VkPipelineCache` — next section: moved to its own item when this lot closes.

## The pipeline cache (P2 step 2 of the M6 diagnosis, folded in 2026-10-13)

Why it matters beyond disk space: MoltenVK compiles EVERY Metal library of the restored blob inside
`vkCreatePipelineCache` when the machine's Metal shader cache is cold (M6: 113.6–114 s for the 40.7 MB blob; the M2
measured 153 s). Step 1 (engine `d58de797`, 2026-10-12) moved that restore to a worker
(`docs/subsystems/vulkan/18-vkpipelinecache-the-driver-cache-the-engine-now-owns.md` § "The asynchronous restore"):
the main thread no longer waits, but the worker still pays for every demo's pipelines. Data point: sponza alone saves
a 4.8 MB cache; the all-demo cache is 40.7 MB — sponza pays for citadel's.

The file is ONE for every device: a run on another GPU replaces it by its own, and the next run on the first one starts
empty ("The stored pipeline cache does not match this device or driver"). Seen on 2026-12-22, a test on the software device
(88 bytes) over the cache of an RTX 3070 Ti; a laptop that changes GPU pays it at every change. A file per device
(vendor, device) would end it, whatever the option below.

The blob is OPAQUE: one `VkPipelineCache` cannot be trimmed entry by entry, so pruning needs several caches keyed by
what the engine knows. Options, back to the owner with the step-1 numbers:
- (a) a size / age cap at save (the whole blob dropped past it);
- (b) one cache per scene, restored behind its loading screen (shared pipelines duplicated) — the macOS peer's leaning;
- (c) one blob per pipeline keyed by the engine's hash, LRU (on MoltenVK a per-pipeline restore on a cold Metal cache
  costs about a cold compile anyway).

The render-thread side of the same diagnosis is `logic-stalls-on-runtime-pipeline-compile` (P1); the other two cures
are P3 (folded into `logic-stalls-on-runtime-pipeline-compile` on 2026-12-20) and `label-effect-and-compute-pipelines` (P4).

## Note — not an item

`SpvOptions::disableOptimizer` in `ShaderManager.cpp`: glslang is built here with `ENABLE_OPT=OFF`
(`libSPIRV.a` contains zero SPIRV-Tools symbols), so the flag is SILENTLY IGNORED. Honouring it
would mean adding SPIRV-Tools to the dependency cascade for no gain — desktop NVIDIA/AMD drivers
re-optimise the SPIR-V they receive anyway.
