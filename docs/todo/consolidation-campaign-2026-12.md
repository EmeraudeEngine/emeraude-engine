---
id: consolidation-campaign-2026-12
title: Consolidation campaign (December 2026) — close proven defects before any new feature
status: in-progress
priority: unranked
scope: engine-wide (renderer core first)
opened: 2026-12-15
tags: [campaign, consolidation, freeze]
---

# Consolidation campaign (December 2026) — close proven defects before any new feature

## Why

Owner decision, 2026-12-15, after a quality review of the engine. The code discipline is high (the gate, Ave Robustus
II done, 11 `NOLINT` in about 458k lines), but the open-work board grows faster than it closes: from 2026-10-15 to
2026-12-15, 237 items were opened and 136 closed (96 / 56 since 2026-11-15). On 2026-12-15 the board held 269 items,
127 of them `high`, with 25 `in-progress` at once. This campaign applies the architecture rule "consolidate before
expanding": proven defects first, new territory after.

**Goal (owner, 2026-12-15): until the end of December 2026, close as many items as possible.** The lots below come
first; after them, the board is worked through for what can be closed: fixed, or found already done or obsolete and
deleted after its knowledge moved to `docs/`. **Repository order (owner, 2026-12-15): emeraude-base first, then
emeraude-engine, then projet-alpha.**

This item only coordinates the campaign. Each defect keeps its own item, and its fix follows the usual cycle: proof
first, the owner picks the fix, then the gate, the peers when platform code is touched, and the documentation.

## Freeze (owner decision: strict)

While this item is open, **no feature item starts**, and the feature items already `in-progress` stay paused where
they are: `celestial-clock-real-date-and-place`, `dynamic-sky-aerial-perspective`, `dynamic-sky-stars-and-milky-way`,
`geometry-content-dedup`, `geometry-lod-storage-architecture`, `intel-igpu-frame-rate-halved`,
`material-texture-canonical-repack`, `mesh-shading-surface-on-heightfield`, `ocean-fft-surface`,
`ocean-sheltered-water`, `physics-wheeled-vehicle`, `rt-material-packed-channels`, `terrain-cdlod-heightmap-clipmap`,
`tile-world-modular-grid`, `underwater-caustics-and-depth-light`, `underwater-light-shafts`, `underwater-view`,
`volumetric-cloud-entities`.

The freeze does not apply to a DEFECT, whether it is already in progress or found during the campaign.

## Lots, in order (owner decision)

**Closed so far** (2026-12-15): the RTTI chain — base `rtti-free-observer-payload` (the default of
`EMERAUDE_DISABLE_RTTI` is `On`), engine `rtti-removal`, projet-alpha `actor-trait-queries-without-rtti`
(`docs/cpp-conventions.md` § No Run-Time Type Information; run `2026-12-15-multi-rtti-free-cascade-validation`);
`translucent-sort-key-negative-float-to-unsigned` (lot B1). Parked by the owner: base
`drop-the-monotonic-block-arena-at-macos-14`.

**B — undefined behaviour and synchronization in the renderer**

1. ~~`translucent-sort-key-negative-float-to-unsigned`~~ — closed 2026-12-15 (engine `35df4cba` + MSVC hotfix
   `fd5aa428`, verified on the three OS; scenes doc 15 § Sort keys).
2. ~~`gpu-data-rewritten-under-frames-in-flight`~~ — closed 2026-12-15 (owner decisions: animated 2D textures one slot
   per frame in flight, the grab pass waits for the other frames, the overlay region upload on the renderer's queue,
   `clearTextureSet()` accepted; graphics doc 06-6 § Slots rewritten while frames are in flight, vulkan doc 25 § Write
   after read). Verified on the three OS (run `2026-12-15-multi-bindless-frames-in-flight-validation`). Untested on AMD.
3. ~~`queue-waitidle-holds-the-device-lock`~~ — closed 2026-12-15 (measured first: the rendering thread waited 2.3 to
   2.9 s of a 40 s recording for the device lock; owner decision: every one-shot caller waits for its own fence, owned
   and reused; after: 6 to 7 ms; vulkan doc 27). Follow-up opened: `blas-build-waits-transfer-queues-under-device-lock`.
   Verified on Windows (run `2026-12-15-rtx-3500-ada-own-fences-validation`). Untested on AMD and macOS.

**C — debt**

1. ~~`iwyu-debt-since-2026-10-21`~~ — closed 2026-12-15: 144 files analysable on Linux, 41 brought clean, converged;
   `src/Window.windows.cpp` left (no IWYU on Windows; owner decision: close on that residue). Ledger, lot C1 row.
   Built clean on macOS and Windows (run `2026-12-15-multi-iwyu-debt-builds-validation`).
2. ~~`run-unit-tests.py`~~ — removed 2026-12-15 (owner decision). It was not dead but a false green:
   `EMERAUDE_ENABLE_TESTS` is an emeraude-base option, so the script built `EmeraudeBaseUnitTests`, but `enable_testing()`
   is called in the base's directory only, and `ctest --test-dir <engine build root>` answered "No tests were found!!!"
   with exit 0 (checked on a configure probe). The base suite runs from a standalone base build.
3. ~~The latent MDI defects~~ (`mdi-batch-cap-drops-draws`, `mdi-draws-instanced-batches-wrong`,
   `mdi-wrong-texture-after-first-frame`) — closed 2026-12-16 (owner decisions: full support; an indirect draw is a
   regular draw; what cannot join a batch goes through the correct per-object path; the lit lists stay out of it).
   The MDI shader variant is removed: the batches use the regular programs, each object's InstanceTransforms slot in
   the command's `firstInstance`, a frame-linear indirect buffer that grows without a cap. Graphics doc 26-17 (with
   the defects of the former path, two more of them found while rewriting it). Verified on Linux (run
   `2026-12-16-rtx-3070-ti-mdi-regular-programs`); macOS and Windows pending (the peers, after the push).

**Candidates for a later lot (not ranked yet; the owner chooses)**

`renderable-flags-read-while-its-loader-writes-them` (an audit of a mechanism ThreadSanitizer reported),
`beam-and-path-resources-outlive-their-component` (measured: 161 shots leave 161 × 3 resources alive),
`ground-json-heightmap-read-before-loaded`, `editor-toggle-aborts-a-window-less-instance`,
`tracer-truncates-a-journal-another-process-writes`.

## Out of scope

The `crash-*` items. Their reports come only from a downstream application that does not use the engine's scenes, so
they cannot measure what this campaign changes. They stay on the board as they are.

## Exit criterion (proposed default; the owner may change it)

Every item of lots B and C is deleted (fixed, with its knowledge moved to `docs/`) or set to `parked` by the owner,
with the reason written in it. The freeze ends when this item is deleted.

## References

- `docs/todo/README.md`: the item rules.
- projet-alpha `.claude/rules/architecture.md`: "Consolidate before expanding".
