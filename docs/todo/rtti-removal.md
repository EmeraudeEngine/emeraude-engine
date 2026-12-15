---
id: rtti-removal
title: Build the engine without RTTI — replace every dynamic_cast, typeid, type_index and std::any
status: open
priority: low
scope: cascade-wide (Resources, Scenes, Graphics/Renderable, Vulkan/TextureInterface, Observer payload)
opened: 2026-09-08
tags: [architecture, cpp, rtti, cross-platform]
---

# Build the engine without RTTI — replace every dynamic_cast, typeid, type_index and std::any

## Why

**Owner goal (2026-09-08):** the cascade already builds without exceptions; RTTI is the last
C++ feature to remove, in the engine and in projet-alpha. The knob is emeraude-base's
`EMERAUDE_DISABLE_RTTI` (`-fno-rtti` / `/GR-`). CEF itself already builds with
`-fno-rtti` on Linux/macOS and `/GR-` on Windows, so the engine is the layer that resists.

Beyond the owner's discipline argument, the measurable benefits are binary size (typeinfo and
mangled type-name strings) and the removal of **cross-casts to mixin traits on hot paths**: an
Itanium-ABI `dynamic_cast` to a non-primary base walks the hierarchy comparing `type_info`, and
`Graphics/RenderableInstance/Abstract.cpp:725/829/851` do it per renderable instance.

Inventory (2026-09-08, re-counted 2026-10-13, excluding comments):

| Construct | Sites | Where |
|---|---|---|
| `dynamic_cast` / `dynamic_pointer_cast` | 38 in 23 files | see the groups below |
| `typeid` | 37 registrations + 2 lookups | `Resources/Manager.cpp:741-779`, `Resources/ResourceTrait.hpp:219,251` |
| `typeid` exact-type comparisons | 22 | `Scenes/AbstractEntity.cpp:445-543` (link/unlink dispatch) |
| `std::type_index` | 1 map key + 2 virtuals | `Resources/Manager.hpp:610`, `ResourceTrait.hpp:355,376` |
| ~~`std::any` / `any_cast`~~ | 0 since 2026-10-07 | Observer payload migrated to base `Base::Any` (group E done) |

Not affected: `std::function` (only `target()` needs RTTI), `std::variant`, `shared_ptr` other
than `dynamic_pointer_cast`. Third-party headers compiled in our TUs are clean: nlohmann json,
VMA (documented RTTI-free), imgui, magic_enum, glslang/SPIRV-Tools public headers, fastgltf,
ktx, meshoptimizer, reproc++; tinyusdz's `typeid` lives in its Python bindings, not included.
Prebuilt archives compiled with RTTI stay linkable: we derive from none of their polymorphic
classes.

## What remains

### Group A — cross-casts to a mixin trait → virtual accessor on the interface (returns `nullptr` by default)

**Written 2026-12-15, uncommitted** (gate: builds, cppcheck, IWYU OK; clang-tidy 8 findings kept on purpose, ledger
§ `src/Graphics` 7e; test instance below). Every accessor has a non-const and a const form; a `shared_ptr` is rebuilt
with the aliasing constructor on the owner's own pointer, never a second ownership.
- `Renderable::Abstract::skeletalData()` → `SkeletalDataTrait *`, overridden by `MeshResource` and
  `MultiLayerMeshResource` (8 engine sites; `Component::Visual` holds the locked renderable for the whole block).
- `Vulkan::TextureInterface::asResource()` → `Resources::ResourceTrait *`, overridden by
  `TextureResource::Abstract` and `CloudShapeResource` (the light emitters' colour projection, 6 sites).
- `Vulkan::TextureInterface::asRenderTarget()` and `RenderTarget::Abstract::asTexture()`, both overridden by
  `RenderTarget::Texture` and `RenderTarget::ShadowMap` (`StandardResource.cpp` `renderTargetScale()`,
  `Scene.rendering.cpp`, `Manager.console.cpp` `dumpRenderTargetLayer()`).
- `AVConsole::AbstractVirtualDevice::asRenderTarget()`, overridden by `RenderTarget::Abstract` (the video device
  removal in `Scene::checkAVConsoleNotification()`).
- `GroundLevelInterface::asRenderable()` / `SeaLevelInterface::asRenderable()`, overridden by
  `BasicGroundResource`, `TerrainResource`, `AbstractSea`; `Scene::renderableOf()` builds the aliasing pointer
  (constructor, `setGroundLevel()`, `setSeaLevel()`).
- Test instance (Linux, RTX 3070 Ti, nvidia 620.70.10, window-less, validation layer loaded): `animation-debug`,
  `light-and-shadow-debug` (colour projections), `water-world` (ground + sea), `reflexion-debug` (render-to-cubemap,
  skeletal dragon) — each loaded, exit 0, 0 `VUID-`, 0 `[Error]`, images as expected.
- Left to projet-alpha's item: its own `dynamic_cast< SkeletalDataTrait * >` (`AnimationDebug.cpp`) now has the
  accessor to use.

### Group B — down-casts to a concrete class → exact-type witness, wrapped as `as< T >()`

**Written 2026-12-15, uncommitted** (gate.py commit all OK). The engine has no `dynamic_cast` /
`dynamic_pointer_cast` left.
- Components: each of the 21 leaves (all `final`) answers `classUID()` = `getClassUID()` = `FNV1a(ClassId)`;
  `Component::Abstract::classUID()` is pure, `is(id)` (final) accepts the family id and the leaf id;
  `isComponent< T >()`, `as< T >()` (+ const) require `std::is_final_v< T >`; the virtual
  `isComponent(const char *)` and its `strcmp` are gone. Sites: `AbstractEntity.cpp` (character controller,
  vehicle), `AbstractEntity::getComponent< T >()` / `getComponentsOfType< T >()` (now final-only, exact type),
  `Scene.cpp`, `Scene.rendering.cpp`, `ModelViewer.cpp`, `ConsoleAdapter::act()`, `BeamConsoleAdapter.cpp`.
- Resources: `ResourceTrait::as< T >()` (+ const) on the resources' existing per-class `classUID()`:
  `DynamicSkyResource` (`Renderer.cpp`, `CelestialClock.cpp`, `Scene.lighting.cpp`), `AnimatedTexture2D`
  (`BindlessTextureManager.cpp`, through `asResource()`), `IndexedVertexResource` (`MeshResource.cpp`,
  `MultiLayerMeshResource.cpp`, then `static_pointer_cast`).
- Entities: `AbstractEntity::as< T >()` on `Node` / `StaticEntity`'s `classUID()` (`Editor/Manager.cpp`).
- Virtual accessors (group A style, not in the first inventory): `Material::Component::Interface::asTexture()`
  (`StandardResource.cpp` ×2), `ViewMatricesInterface::asCascaded()` (`WaterVolume.cpp`),
  `CollisionModelInterface::asTriangleMesh()` (`Scene.physics.cpp`).
- Test instance (Linux, RTX 3070 Ti, window-less, validation layer loaded): `collision-debug` (character
  controller, vehicle, triangle meshes), `particles`, `liminal` (animated textures), `water-world` (dynamic sky,
  LOD, cascades) — loaded, exit 0, 0 `VUID-`, 0 `[Error]`; `light-and-shadow-debug` driven by the console:
  `PointLight.getState(Bulb1, Bulb)` answers its JSON, `DirectionalLight.getState(Bulb1, Bulb)` is refused
  ("is a PointLight, not a DirectionalLight").

### Group C — `typeid` exact-type dispatch

**Written 2026-12-15, uncommitted.** `AbstractEntity::linkComponent()` / `unlinkComponent()` read the component's
`classUID()` once and compare it with each `Component::X::getClassUID()` (26 `typeid` comparisons gone).

### Group D — `Resources::Manager` type key

**Written 2026-12-15, uncommitted.** `AbstractServiceProvider::containerKey< T >()` = `FNV1a(T::ClassId)`
(constexpr); `container< T >()` passes it with `T::ClassId` (for the fatal message) to
`getContainerInternal(size_t, std::string_view)`; `m_containers` is an `unordered_map< size_t, … >`; the 40
registrations go through `Manager::registerContainer< T >()`, which refuses a taken key with a fatal trace — the
service then does not start (`onInitialize()` clears the constructed, never-initialized containers and returns
false). `<typeindex>` is gone from the engine. IWYU: `Manager.hpp` keeps `Resources/Container.hpp` as an
`IWYU pragma: export` (every `container< T >()` user needs `Container< T >`; dropping it broke 6 engine and 8
projet-alpha TUs, and would break any consumer).

**State of the engine (2026-12-15)**: the engine has no `dynamic_cast`, `typeid` or `std::type_index` left;
`.claude-build-nortti` (GCC 14 Release, `-DEMERAUDE_DISABLE_RTTI=On`) builds and links `libEmeraude.so` — the
remaining errors are projet-alpha's (16, item `actor-trait-queries-without-rtti`).
Test instance (Linux, RTX 3070 Ti, window-less, validation layer loaded): `light-and-shadow-debug`,
`collision-debug`, `liminal` — 82 "service up" lines each (every container), 0 refusal, 0 "No resource
container", lights and cameras notified, 0 `VUID-`, 0 `[Error]`.

### Group E — Observer payload

Done 2026-10-07 with base `Base::Any` (owner decision A): every `onNotification()` / `notify()` of the engine carries
a `const Base::Any &`; the reads already went through `Base::anyValue< T >()` (no `any_cast` was left). No
`std::any` / `<any>` remains in `src/`.

### Verification and flip

- [x] Linux, 2026-12-15 (GCC 14 Release, engine `develop@121abc83` + the testbed's trait accessors): the whole
      cascade builds and links with `-DEMERAUDE_DISABLE_RTTI=On`; the base suite built without RTTI passes
      2947 / 2947; the no-RTTI binary runs eight testbed demos with the validation layer loaded, 0 `VUID-`,
      0 `[Error]`, and matches the RTTI binary (same pickups, boarding, reload, flashlight state; `asset-loader`
      capture mean identical to the bit). Sizes and symbols (`nm`): `libEmeraude.so` 78.33 MB → 77.22 MB,
      `_ZTI` 2908 → 1316 (exported 857 → 16 — what remains comes from the statically linked third-party
      libraries, not yet attributed one by one), `_ZTS` 2912 → 1307; the testbed executable 5.85 → 5.56 MB,
      `_ZTI` 616 → 0.
- [ ] Windows build: `/GR-` turns every leftover `dynamic_cast`/`typeid` on a polymorphic type
      into **C4541**, an error under `/WX` — it is the residue detector. macOS after.
- [ ] A frame-time A/B on a skeletal scene (Group A hot path: `skeletalData()` replaced a `dynamic_cast` per
      skinned instance) — Release, before = an engine tree before `fd163e39`, recorded in the run database.
- [ ] Docs before deletion: `docs/cpp-conventions.md` (forbidden constructs and their
      replacements), the `docs/subsystems/` topic files of scenes, scenes-loaders
      (`03-implemented-loaders/03-fbxloader.md:121`), resources and graphics; projet-alpha's
      `.claude/rules/coding-style.md` and `docs/cef-integration.md` § Two compile policies
      (the `list(REMOVE_ITEM CEF_COMPILER_FLAGS /GR-)` stays: the base remains the single
      authority, it merely agrees with CEF from now on).

## Inventory by the compiler (2026-12-15)

The cascade configured with `-DEMERAUDE_DISABLE_RTTI=On` (`.claude-build-*` tree, GCC 14, Release) and built with
`-k 0`: emeraude-base compiles clean; the engine stops on 110 distinct error sites (182 failed objects, cascading
headers included): `typeid` ~67 (`Scenes/AbstractEntity.cpp` ~52, `Resources/Manager.cpp` ~40 lines with their
follow-on errors), `dynamic_cast` ~33 (groups A and B). projet-alpha was not reached (it needs the engine library).
This compiler list replaces the greps above as the inventory: rebuild that tree to see what is left.

## Campaign decisions (owner, 2026-12-15 — consolidation campaign, the base's item first)

The chain is worked now: this item, then projet-alpha's `actor-trait-queries-without-rtti`, then the base's flip.
- **Decision 2 → exact type, `T` must be `final`**: `as< T >()` / `getComponent< T >()` carry
  `requires std::is_final_v< T >`; a request for an abstract class is a compile error, never a silent change of
  behaviour. Every caller on 2026-12-15 asks a leaf type (projet-alpha `LightAndShadowDebug.cpp`: DirectionalLight,
  PointLight, SpotLight). An is-a query, if one is ever needed, gets an explicit accessor.
- **Decision 3 → `classUID()` per leaf**: each component returns `FNV1a(ClassId)` (compile time) and
  `isComponent` / `as< T >()` compare that integer; the `strcmp` goes. ⚠️ `is(id)` must ALSO accept the family id
  `Component::Abstract::getClassUID()` (FNV1a("Component")): `Node::onNotification()` and
  `AbstractEntity::onNotification()` recognise any component by it. Elsewhere `classUID()` only feeds log lines.
- **Groups A and D as written above** (virtual accessors returning `nullptr` by default; containers keyed on
  `FNV1a(ClassId)`, a duplicate refused at registration).
- **Delivery: one commit per group** (A, B, C, D, then the no-RTTI validation), each through `gate.py commit` and a
  test instance, each commit and push on the owner's OK; the peers at the end on the no-RTTI tree.

## Owner decisions (history)

1. ~~Payload type (A/B)~~ — **decided: A (base `Base::Any`), 2026-10-07**; implemented (group E).
2. **Is-a semantics of `as< T >()` / `getComponent< T >()`.** `dynamic_pointer_cast` accepts
   derived classes (asking for `AbstractLightEmitter` returns any light). Recommendation:
   `isComponent()` implemented as `own ClassId || Parent::isComponent(id)` so the hierarchy is
   preserved. Exact-match only is cheaper but changes behaviour.
3. **One type mechanism per component.** `Component::Abstract::classUID()` returns the hash of
   `"Component"` for every component (`Scenes/Component/Abstract.hpp:148-166`), i.e. not per leaf,
   while `isComponent()` does a `strcmp` on `ClassId`. Recommendation: make `classUID()` per
   leaf and implement `isComponent` on it (one integer compare), retiring the `strcmp`.

## ⚠️ Traps

- **`typeid(T)` on a non-polymorphic type is also an error under GCC/Clang `-fno-rtti`**: the
  static `typeid(resource_t)` in `ResourceTrait.hpp` must go too, not only the polymorphic uses.
- **Never replace a cross-cast with a `static_cast`** (`Abstract*` → `SkeletalDataTrait*` are
  unrelated subobjects): the accessor pattern is the only correct form.
- Group A accessors must be **`virtual` on the interface, overridden by the concrete class**,
  never a flag plus an unchecked cast (the renderable's `HasSkeletalAnimation` bit, which nothing set nor read, was
  removed on 2026-11-17: a renderable's flag word now only says what its type is).
- A Linux-only green build proves nothing for `std::any` (libstdc++ compiles it without RTTI);
  the Windows build is part of the acceptance.

## References

- Base item `emeraude-base/docs/todo/rtti-free-observer-payload.md`: it no longer blocks this one (its payload part,
  group E here, is done since 2026-10-07). The dependency now runs the other way: the base flips `EMERAUDE_DISABLE_RTTI`
  to `On` only after this item and projet-alpha's `actor-trait-queries-without-rtti` are closed.
- projet-alpha item: `projet-alpha/docs/todo/actor-trait-queries-without-rtti.md`.
- Sibling item `rtti-key-function-audit.md` (key-function / `-Wweak-vtables` hygiene; the macOS cross-image
  RTTI defect it came from).
- Existing type-identity contracts: `Base::ObservableTrait::classUID()/is()`
  (`emeraude-base/src/ObservableTrait.hpp:117,126`), `Component::Abstract::getComponentType()/
  isComponent()` (`src/Scenes/Component/Abstract.hpp:381,389`), `Base::Hash::FNV1a` (constexpr).
- Compile policy: `emeraude-base/CMakeLists.txt:345,376,410` (the three `EMERAUDE_DISABLE_RTTI`
  generator expressions).
