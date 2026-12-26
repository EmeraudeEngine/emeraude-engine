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
- The three rows "to judge" (the owner): `RenderTargetAccessList`, the unload passes, `getFirstElementNamed()`; and
  the random resource pick (its own item `random-resource-pick-follows-an-unordered-map`).
- ~~The other OS on the materials~~ DONE 2026-12-20 (run `2026-12-20-multi-tie-order-three-os`): Windows generates
  Linux's 37 shaders of DamagedHelmet byte for byte (with the same post-processing keys), and the city replay gives the
  same physics digests on all 1162 common cycles on Linux, Windows and macOS.

## Sweep of `src/` — state on 2026-12-20

The sweep (Windows peer, engine `develop@75366da6`) read every `std::sort` / `std::nth_element` / `std::partial_sort`
and every ordered container keyed by a pointer, and traced the `std::unordered_*` walks it could reach a result from.

| Site | Order that leaked | Reaches | State |
|---|---|---|---|
| `LightSet`, its five `std::set< std::shared_ptr< light > >` | heap address | which lights pass `MaxLights` / `MaxRTLights` at an equal rank, the light-buffer order, the default main directional light | **fixed** 2026-12-20 (readout `getDeferredLightSelection()`): `Component::LinkOrder` (entity `creationNumber()`, then the component's link ordinal, a new contract: `component-builder-pattern.md` § The link ordinal; graphics doc 38) |
| `Scene::gatherRenderingCandidates()` over the octree's `unordered_set`s | standard library + heap | the order of equal keys in every render list (view, shadow cascades, TLAS instances) | **fixed** 2026-12-20: candidates sorted by `creationNumber()` (the draw table keeps that order since 2026-12-26, scenes doc 30) (scenes doc 15 § Tie order) |
| `RenderBatch::createStateSorted()` | low 16 bits of the material and geometry addresses in the key | the standard opaques' draw order; visible only at exact coplanarity | **documented**, owner decision 2026-12-20 (scenes doc 15 § Known gaps) |
| `Scene::m_modifiers` (`std::set< std::weak_ptr< AbstractModifier >, std::owner_less<> >`, `forEachModifiers()`) | heap address | the order `Node` and `Particle` sum the modifiers' forces into a body: other bits from one run to the next once two modifiers push it (physics, replay) | **fixed** 2026-12-20: a `std::map` keyed by `ModifierKey` (the entity's `creationNumber()`, then the modifier's `linkOrdinal()`), owner decision "Ordre stable" |
| Persistent manifolds keyed `(keyA, keyB, keySub)` | — | contact order | total if the keys are unique: a Debug `std::adjacent_find` check, the physics lane's change |
| Physics sorts (body entities by `creationNumber()`, waking indices, `dynamicOrder` `(minX, index)`) | — | — | total already |
| `StandardResource::m_components` (`std::unordered_map< ComponentType, … >`) | `std::hash` of an enum: the identity in libstdc++ and libc++, FNV-1a over the bytes in MSVC's STL — the OS part ways | past `UVWTransformSlots` distinct transforms, WHICH map keeps the identity (`syncComponentUVWTransforms()`); `frameCount()` (and `duration()`) answer the FIRST animated map's; the generated GLSL text (`declareSharedFetches()`, `generateVertexShaderCode()` …: declarations emitted in walk order), hence its SPIR-V and a key built on the source | **fixed** 2026-12-20: a `std::map` (owner decision "std::map par ComponentType"; the Windows read had it harmless, the Linux arm64 lane's read corrected it) |
| Saphir `BlockInterface::m_structureDeclarations` (`std::unordered_map< Key, Structure >`, `Key = const char *`) | the string literals' ADDRESSES (linker layout): another order per build and per OS | the order of the `struct` declarations `UniformBlock`, `ShaderStorageBlock`, `PushConstantBlock`, `OutputBlock`, `InputBlock`, `AbstractBufferBackedBlock` emit; latent: a struct that uses another compiles or not by that order. Keyed by pointer, two equal names at two addresses were two keys | **fixed** 2026-12-20: a vector in declaration order, the names compared by their characters (owner decision "Ordre de déclaration") |
| `RenderTargetAccessList` (`std::set< std::weak_ptr< RenderTarget::Abstract >, std::owner_less<> >`: `m_renderToShadowMaps`, `m_renderToTextures`) | heap address | the order offscreen targets render in: reaches a result only if one samples another rendered the same frame | **to judge** (owner) |
| `Resources::Manager` unload passes, sorted by `complexity()` with ties, over an `unordered_map` | standard library | the unload order among equal complexities; passes repeat until nothing unloads | **to judge**: probably no result |
| `OctreeSector::getFirstElementNamed()` | heap address | which entity answers when two share a name (its @note says so): a console lookup, not a simulation result | **to judge** |
| Console listings sorted for display | — | text only | left as is |
| `Resources::Container::getRandomResource()` through an `unordered_map` | standard library | the default scene's sky box | **open** (why `default` is never compared across OS) |
| The other `std::unordered_*` walks of `src/` (about 70 walks over 63 names, every sort, every `owner_less` set and the one multimap read by the Linux arm64 lane on `develop@acc5102a`) | — | independent effects per element, lookups, statistics, reports sorted for display | harmless, the reasons in that lane's inventory (2026-12-20): loaders and rest poses (one effect per item), sorts of unique names, percentile sorts, the device choice (its tuple ends on the enumeration index). Not excluded: a walk through a type alias or an `auto` copy of another container |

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

Proofs on Linux (Debian 13, i9-14900K, RTX 3070 Ti, NVIDIA 620.70.10, GCC 14.2 Release, window-less, the validation
layer proven loaded), 2026-12-20:
- **Materials and Saphir** (`StandardResource::m_components` a `std::map`, the structure declarations in declaration
  order): projet-alpha `asset-loader` on DamagedHelmet, IridescentDishWithOlives and ChronographWatch, and `sponza`,
  two launches of three captures per binary, before (the modifiers' order only) and after. The closest pair of
  captures before / after stays at the noise of one binary (changed pixels: DamagedHelmet 1229 / 4118 against 1278 /
  4320 between two launches of one binary, IridescentDishWithOlives 53289 / 28882 against 33823 / 53023,
  ChronographWatch 33842 / 33842 against 33074 / 34159 within one launch, sponza 529651 / 534690 against 535447 /
  535244). 0 `VUID-`, 0 "Unable to compile shader" in the 16 launches. One "before" launch of ChronographWatch framed
  the watch 57 pixels higher (another aim of the locked view, stable over its three captures): a launch's own
  variance, not this change (both "after" launches match the first "before"). The generated GLSL of DamagedHelmet
  (`Core/Graphics/Shader/EnableSourceCodeDump`, an empty `--cache-directory`): the same 37 shaders, byte for byte,
  from the pushed heads and from the lot — libstdc++'s walk already gave these keys the order the `std::map` now
  imposes; the order that parted is MSVC's (the Windows comparison: What remains).
- **Scene modifiers**: the link ordinal is written before `ModifierCreated` is notified, so the key is complete when
  the scene stores it. No demo carries two modifiers (the only one is projet-alpha `particles`' `spiralBlower`): the
  summing order itself is exercised by no scene. `particles` loads, 0 `VUID-`, its column of sparks still follows
  the blower.
- **Nothing moved where the order was already total**: the whole lot (these engine changes, the Windows peer's light
  order and link ordinal, emeraude-base's exponentials of the same day) against a build of the pushed heads (engine
  `develop@acc5102a`, emeraude-base `develop@b76acf0`, projet-alpha `main@41676069`), same options: projet-alpha's
  physics bench (`physics-bench.py`, one launch each, `--compare`): 58 stations, 1800 common cycles each, 0 differing
  sample; the city drive of 2026-12-19 (`replay-1797636457.json`, run `2026-12-19-multi-manifold-merge-three-os`)
  replays to `the same physics digests on all 1162 common cycles`, and the two replay files the two builds wrote
  equal each other on all 2108 common cycles.

## References

- emeraude-base item `lightmap-uv-order-depends-on-the-standard-library`; projet-alpha `peer-validation` skill (why
  `default` is not compared across OS).
- Runs `docs/rundb/2026-12-20-rtx-3070-ti-material-and-saphir-order-pixel-ab.md` and
  `docs/rundb/2026-12-20-rtx-3070-ti-tie-order-lot-physics-unchanged.md`.
