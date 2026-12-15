---
id: translucent-sort-key-negative-float-to-unsigned
title: The translucent lists are ordered by a negative float converted to uint64 — undefined, back-to-front only by accident
status: open
priority: high
scope: Scenes/RenderBatch, Scenes/Scene.rendering
opened: 2026-12-01
tags: [rendering, translucency, undefined-behaviour, cross-platform]
---

# The translucent lists are ordered by a negative float converted to uint64 — undefined, back-to-front only by accident

## Why

Found while writing the frame path plan (`docs/schemas/frame-path.html`, open points), confirmed in the code on
2026-12-01; not yet reproduced at runtime.

A render list is a `std::multimap< uint64_t, RenderBatch >` (`RenderBatch::List`), iterated in ascending key order.
To draw the translucents back to front, `Scene::insertIntoRenderLists()` files them with a NEGATED distance —
`RenderBatch::create(m_renderLists[…Translucent…], distance * -1.0F, …)`, for `Translucent`, `TranslucentLighted`,
`TranslucentGB` and `TranslucentGBLighted` — and `RenderBatch::create()` turns it into the key with
`static_cast< uint64_t >(distance * DistanceMultiplier)` (`DistanceMultiplier` = 1000).

Converting a negative floating-point value to an unsigned integer is **undefined behaviour** ([conv.fpint]: the
truncated value cannot be represented). What each platform does with it:

- **x86-64 (GCC, clang)**: a value below 2^63 is converted through the SIGNED instruction (`cvttss2si`), so −d becomes
  2^64 − d: the farthest object gets the smallest key and the order comes out back to front. It works by accident.
- **arm64 (Apple silicon)**: `fcvtzu` saturates a negative value to 0. Every translucent would get the key 0, and a
  multimap keeps equal keys in insertion order: the order of the octree walk, NOT back to front. Expected symptom:
  overlapping translucent surfaces (glass, water, foliage cards, particles) blended in the wrong order on macOS.
  Not observed yet.
- **MSVC x64**: not checked.

A sanitizer sees it: clang's `-fsanitize=float-cast-overflow` reports the conversion.

## Status 2026-12-15 — fixed on Linux, not committed

Owner decisions (2026-12-15): the fix is "`KeyMax − quantized distance`" (`RenderBatch::backToFrontKey()`); a NaN, an
infinity or a too-large distance maps to the farthest key in the three key functions; the mechanism proof (code
generation for arm64 / x86-64 and UBSan) is enough, with no capture of the defect before the fix. Done: scenes doc 15
§ Sort keys, caution points § *Scenes — a render list's sort key*, ledger row of 2026-12-15. Remaining: the peers
(macOS: the `static_assert`s under AppleClang and a scene with overlapping translucents, now back to front; Windows:
the `static_assert`s under MSVC `/W4 /WX`, Release and Debug), then delete this item.

## What remains (as written on 2026-12-01)

1. Prove it: a scene with overlapping translucent surfaces at different distances, captured on Linux and on the
   macOS peer, compared. A capture of the order (a debug list of the keys) is stronger than the image.
2. The owner chooses the fix — options:
   - a key that is ordered back to front without a negative value: `KeyMax − quantized distance` (a positive
     distance, clamped);
   - a translucent list sorted with `std::greater` on a positive distance key;
   - a float key (a separate list type for the translucents).
3. Add the cross-platform proof to the fix: the same order on the three OS.

## ⚠️ Traps

- The opaque lists use the same `create()` with a POSITIVE distance (flagged opaques) or `createStateSorted()`
  (clamped, positive): only the four translucent lists take a negative value.
- Do not "fix" it by converting through `int64_t` first: that keeps the order on x86 but leaves the design relying on
  two's-complement wrap-around in an unsigned key.

## References

- `src/Scenes/RenderBatch.hpp` — `RenderBatch::create()`, `RenderBatch::List`.
- `src/Scenes/Scene.rendering.cpp` — `Scene::insertIntoRenderLists()`.
- `docs/schemas/frame-path.html` — open points, stage "Translucent pass".
