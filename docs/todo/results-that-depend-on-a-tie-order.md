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

- Finish the sweep (table below: what is fixed, documented and still open). Sweep `src/`: every sort whose comparator is not a total order on the elements it can meet, and every unordered walk
  whose order reaches a result. Each one: a total order (a tie-break on a stable key: an index, an id), a sorted copy, or
  proven harmless (the reason written in its topic doc).
- Proof that nothing moved where it was already total: the physics bench (`physics-bench.py --compare`), the city's
  reference replay on the three OS.
- `docs/caution-points.md`: the trap, with a pointer to the base's.

## Sweep of `src/` — state on 2026-12-20

The sweep (Windows peer, engine `develop@75366da6`) read every `std::sort` / `std::nth_element` / `std::partial_sort`
and every ordered container keyed by a pointer, and traced the `std::unordered_*` walks it could reach a result from.

| Site | Order that leaked | Reaches | State |
|---|---|---|---|
| `LightSet`, its five `std::set< std::shared_ptr< light > >` | heap address | which lights pass `MaxLights` / `MaxRTLights` at an equal rank, the light-buffer order, the default main directional light | **fixed** 2026-12-20 (readout `getDeferredLightSelection()`): `Component::LinkOrder` (entity `creationNumber()`, then the component's link ordinal, a new contract: `component-builder-pattern.md` § The link ordinal; graphics doc 38) |
| `Scene::gatherRenderingCandidates()` over the octree's `unordered_set`s | standard library + heap | the order of equal keys in every render list (view, shadow cascades, TLAS instances) | **fixed** 2026-12-20: candidates sorted by `creationNumber()` (scenes doc 15 § Tie order) |
| `RenderBatch::createStateSorted()` | low 16 bits of the material and geometry addresses in the key | the standard opaques' draw order; visible only at exact coplanarity | **documented**, owner decision 2026-12-20 (scenes doc 15 § Known gaps) |
| `Scene::m_modifiers` (`std::set< std::weak_ptr< AbstractModifier >, std::owner_less<> >`, `forEachModifiers()`) | heap address | the order the modifiers push a body (physics, latent) | **open**: the same `LinkOrder` key, the physics lane's change |
| Persistent manifolds keyed `(keyA, keyB, keySub)` | — | contact order | total if the keys are unique: a Debug `std::adjacent_find` check, the physics lane's change |
| Physics sorts (body entities by `creationNumber()`, waking indices, `dynamicOrder` `(minX, index)`) | — | — | total already |
| `StandardResource::m_components` | heap | UBO slot numbering and the generated GLSL text only | left as is (no result differs) |
| Console listings sorted for display | — | text only | left as is |
| `Resources::Container::getRandomResource()` through an `unordered_map` | standard library | the default scene's sky box | **open** (why `default` is never compared across OS) |
| 42 of the 106 `std::unordered_*` declarations of `src/` | not traced | unknown | **open**: each one traced, or proven harmless in its topic doc |

Proofs (Windows 11, i7-13850HX, RTX 3500 Ada Laptop, NVIDIA 32.0.15.9658, MSVC 19.44 Release, window-less):
- **Link ordinal**, a throwaway probe in a demo's `onBuilding()`: three point lights L1, L2, L3 linked to one node, L2
  removed, L4 and L5 linked: the node holds L1 = 1, L3 = 3, L4 = 4, L5 = 5 (no value reused, none renumbered), the
  removed L2 still reads 2; a node created earlier holds E1 = 1. A `std::set` with `LinkOrder` filled with
  {L5, E1, L3, L4, L1} walks E1 L1 L3 L4 L5; `find(L4)` hits, `erase(L3)` removes 1.
- **Render-list order**, a throwaway probe hashing (FNV-1a) the view's candidate `creationNumber()`s every 300 frames,
  three launches per side: without the tie-break, `city` 3 different hashes in 3 launches (`208dad09c389151e`,
  `84b47662fe9f6c52`, `0ce45d0750408ab0`), `forest` 3 in 3; with it, `city` `40ef034b259089a4` and `forest`
  `98386cea9909edde` on every launch and every sample. The ties are real: equal-key neighbours in `OpaqueLighted`,
  244 of 623 batches on `city`, 198 of 259 on `forest` (the distance part of the state-sorted key saturates at 65.535 m);
  one in `city`'s `TranslucentGBLighted`. Without the tie-break `forest` counted 198 or 199 by launch: the address bits
  of the state-sorted key (Known gaps).
- **Cost**: scenes doc 15 § Tie order (both variants within the noise; frame time unchanged).
- **Validation**: `light-and-shadow-debug`, `forest`, `city` with `VK_LAYER_KHRONOS_validation` (proven loaded), 0 `VUID-`.
- **Light selection at an equal rank**: projet-alpha `light-and-shadow-debug light-ring=1500` (1500 point lights at
  one rank around the start pose), read with `Core.RendererService.getDeferredLightSelection()`, validation layer on:
  `visible` 1500, `resolved` 1024 (`MaxLights`). With the patch, two launches answer the SAME list: RingLight0 to
  RingLight1023 (entity creation numbers 3 to 1026, link ordinal 1), in creation order. Without the `LightSet` order
  (the same tree, its two files reverted), two launches kept two DIFFERENT sets of 1024, neither in creation order
  (one starting with creation numbers 10, 11, 12…, the other 11, 13, 1234, 1233…), both different from the patched
  list. `listEntityComponents(RingLight0)` answers `[{"linkOrdinal":1,"name":"Light","type":"PointLight"}]`.
  0 `VUID-`. `tools/mcp-conformance.py`: 2209 checks passed, 0 failed (`Renderer_getDeferredLightSelection` executed).

## References

- emeraude-base item `lightmap-uv-order-depends-on-the-standard-library`; projet-alpha `peer-validation` skill (why
  `default` is not compared across OS).
