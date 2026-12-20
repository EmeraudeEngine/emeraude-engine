---
id: results-that-depend-on-a-tie-order
title: The engine's results that depend on an order the standard library leaves open
status: open
priority: high
scope: every std::sort / std::nth_element / std::partial_sort and every unordered container walk of src/ whose order reaches a result
opened: 2026-12-20
tags: [determinism, cross-platform, sort, physics, rendering]
---

# The engine's results that depend on an order the standard library leaves open

## Why

An unstable sort on a key with ties, or a walk of an `std::unordered_*` container, gives an order the standard leaves to
the implementation: libstdc++, libc++ and MSVC's STL differ. Found in emeraude-base on 2026-12-20: the lightmap UVs of
`ShapeProcessor::generateLightmapUV()` differ between Linux and Windows for that reason alone (base item
`lightmap-uv-order-depends-on-the-standard-library`). The same shape in the engine would part the three OS wherever the
order reaches a result: the physics (contact or body order, island building), a replay digest, a render list
(translucent order, draw order of equal keys), a scene file written, a generated resource. Known instance, to judge in the
sweep: the default scene's sky box is a random pick through an `unordered_map`
(`Resources::Container::getRandomResource()`), one reason why `default` is never compared across OS.

Owner decision 2026-12-20: the base's sort fixed by a total order (ties broken by an index), and a sweep of the base AND
of the engine. The base's sweep is in its own item.

## What remains

- Sweep `src/`: every sort whose comparator is not a total order on the elements it can meet, and every unordered walk
  whose order reaches a result. Each one: a total order (a tie-break on a stable key: an index, an id), a sorted copy, or
  proven harmless (the reason written in its topic doc).
- Proof that nothing moved where it was already total: the physics bench (`physics-bench.py --compare`), the city's
  reference replay on the three OS.
- `docs/caution-points.md`: the trap, with a pointer to the base's.

## References

- emeraude-base item `lightmap-uv-order-depends-on-the-standard-library`; projet-alpha `peer-validation` skill (why
  `default` is not compared across OS).
