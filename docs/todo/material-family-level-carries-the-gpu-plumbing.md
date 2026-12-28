---
id: material-family-level-carries-the-gpu-plumbing
title: A family level under Material::Interface carries the GPU plumbing the five material classes copy
status: in-progress
priority: high
scope: Graphics/Material
opened: 2026-12-28
tags: [materials, refactoring, ave-robustus-ii]
---

# A family level under Material::Interface carries the GPU plumbing the five material classes copy

## Why

The five material classes are `final` directly under `Material::Interface` (`StandardResource`, `ShaderResource`,
`BeamResource`, `PathResource`, `SkyAtmosphereResource`), and each one copies the same GPU plumbing: the element of a shared
uniform buffer, one region of the block and one descriptor set per frame in flight, the dirty regions and their flush, the
accessors of the block. Read on 2026-12-28 (engine `develop` 672706f6):

- `PathResource.cpp` against `BeamResource.cpp`, from `create()` to `UBOOffset()`: 220 lines, 2 differ once the class name and
  the word of the error messages are neutralised, both comments (12 of the 166 lines first compared, the messages kept).
- `createElementInSharedBuffer()`, `writeEveryRegion()`, `updateVideoMemory()`, `markVideoMemoryDirty()`, `requestFlush()`,
  `UBOAlignment()`, `UBOOffset()`, `descriptorSet()`: the same text in the five classes, but for the name of the properties
  array and the word of the error message.
- `createElementInSharedBuffer()`, `createDescriptorSetLayout()` and `createDescriptorSet()` are pure virtuals of
  `Material::Interface` that nothing calls outside each class's own `create()`.

A sixth class (`Material::LayeredResource`, item `multi-layer-splat-material`) would copy it once more.

## Owner decisions (2026-12-28)

- **A family level carries the plumbing once, and the five classes migrate to it**, one by one, `StandardResource` last, each
  proven by a compared capture. It is the FIRST lot of `multi-layer-splat-material`, before anything layered: the new class is
  then written on the level. Not kept: the level proven on two classes only (the new one and `ShaderResource`); a sixth final
  class copying the plumbing.
- The priority of this item is the one of the item it opens (`multi-layer-splat-material`, high): the owner put it first, it
  was not ranked on its own.
- **The level is a new class, `Material::Abstract`**, between `Material::Interface` and the concrete classes: `Interface` stays
  what the renderer asks of a material, `Abstract` says how a material with a block answers it, with its state. Its header is
  included by the concrete classes only, and a material without a shared block stays possible. Not kept: the plumbing inside
  `Material::Interface` itself (the contract and the GPU mechanism in one file of 1122 lines, its types in every includer).
  Known and accepted: nothing branches at that level today, every class derives from it.
- **`Interface` and `Abstract` are not merged** (asked again the same day, once three classes were moved): keeping `Interface`
  apart is what lets an entirely custom material be written, installed in the video memory another way. Not kept: one class
  holding the contract and the mechanism, which no material could go around. Graphics doc `61` § *Why* holds the rule.
- **The proof is a compared picture per class.** After each class: the cascade compiles, then on the demo that carries it a
  window-less instance with the validation layers, a capture before and after at a pinned exposure, compared per pixel against
  the noise measured between two captures of the same binary, and 0 `VUID-`. The gate `commit` after each class; the gate
  `feature` and the macOS and Windows peers at the end of the five. The demos (projet-alpha): `paths` (`PathResource`), `beams`
  (`BeamResource`), `sky-lab` (`SkyAtmosphereResource`), `light-and-shadow-debug` (`ShaderResource`), `relief` and `terrain`
  (`StandardResource`). Not kept: the five compared at the end only; the generated GLSL compared as well.

## The contract (shown to the owner on 2026-12-28 with the two decisions above)

What the five classes do, in the same order (`create()`):

1. their own preparation (the textures of the components and the parallax iterations for the standard material, the textures
   for the file material, the atmosphere for the sky);
2. the element in the shared uniform buffer named by `getSharedUniformBufferIdentifier()`;
3. the descriptor set layout, got from the `LayoutManager` or declared (the bindings and their stages are the class's);
4. one descriptor set per frame in flight: the block's region at binding 0, then what the class binds;
5. the first upload of every region, the dirty regions armed under the lock of the properties;
6. their own ending (the file material registers its reloads).

The level makes steps 2 to 5 `final` and private, with these points of extension (protected, the class answers):

| Point | What the class answers | Who needs more than the default |
|---|---|---|
| the preparation, before step 2 | its own GPU objects; a refusal stops the creation | standard, file, sky |
| the identifier of the layout | the buffer's identifier by default | standard (`MeshBinding<n>`) |
| the bindings of the layout | the block's stages, then its samplers | all (the stages differ) |
| the writes of one set | what it binds after the block | standard, file, sky |
| the block's values | a view of its floats, read under the level's lock | all |
| the ending, after step 5 | what needs the material created | file |
| the release, first in `destroy()` | its own objects and registrations | standard, file |

The level owns: the renderer it flushes through, the shared buffer, its seat and its index, the layout, the sets, the dirty
regions and the lock of the properties (the classes' setters take it through the level).

## What remains

Done on 2026-12-28: the level `Material::Abstract` (`Graphics/Material/Abstract.{hpp,cpp}`, listed in the
template guard), the five classes moved onto it — `PathResource`, `BeamResource`, `SkyAtmosphereResource`,
`ShaderResource`, `StandardResource` — each proven by its compared pictures (runs
`docs/rundb/2026-12-28-rtx-3070-ti-material-family-level-path-and-beam.md`, `…-sky-atmosphere.md`,
`…-file-materials.md` and `…-standard-material.md`: no difference above what two launches of one binary show, the Moon
equal to the bit, 0 `VUID-`), the gate's `commit` profile after each, and an independent review of the whole (three
readers, one verifier: 15 findings, none a wrong behaviour; doc 61 § What differs from the old code, § Known gaps).
The level, its points of extension and how a material is written: graphics doc
`61-the-family-level-of-the-materials.md`.

- The gate's `feature` profile on the five classes (the owner decides when), then the macOS and Windows peers.
- Then **`Interface` keeps only what is called through it** (owner, 2026-12-28: what is no longer needed there, or not
  used from it, moves to `Abstract`). The list is shown to the owner before the contract is touched, and proven by the
  compilers (GCC and clang, the whole cascade), never by names alone.

  **The list, proven by clang on 2026-12-28** (nothing of the contract changed yet). Method: in a scratch copy of
  `src/`, each of the 68 member functions of `Interface` is marked `[[deprecated("probe:<name>")]]`, then every C++
  translation unit of the engine and of its testbed (887, the template guard included) is parsed by clang 19
  (`-fsyntax-only`) against that copy: a use whose static type is `Interface` raises one warning with its place, a call
  resolved to an override in a derived class raises none. ⚠️ clang reports nothing inside a function which is itself
  deprecated: a second pass marks the candidates alone, so the other members of `Interface` show what they call. A search
  by name covers what that build never parses (Debug and platform branches, the base, the tools, the other consumers).
  Result: **46 members are used through the interface outside `Graphics/Material/`; 22 are not**:
  - **the installation, 6 members, none used outside the level**: `createElementInSharedBuffer()`,
    `createDescriptorSetLayout()`, `createDescriptorSet()` (no use at all through `Interface`: the level calls its own
    private final answers), `getSharedUniformBufferIdentifier()` and `getSharedUniformBuffer()` (one use each, in
    `Abstract.cpp`), `destroy()` (no use through `Interface`: the destructors of the classes reach the level's);
  - **the address of the block, 3 members, no caller at all for a material**: `UBOIndex()`, `UBOAlignment()`,
    `UBOOffset()` (the calls with those names are the lights');
  - **the description of the surface, 10 members**: `usingTexture()`, `usingPrimaryTextureCoordinates()`,
    `computesPrimaryTextureCoordinates()`, `primaryTextureCoordinatesUses3D()`, the three of the secondary coordinates and
    `usingVertexColors()` are read by `StandardResource.cpp` and by `checkPrimaryTextureCoordinates()` /
    `checkSecondaryTextureCoordinates()` of `Material/Helpers.cpp` (which take a `const Interface &` and are called by
    the standard and the file materials only); `usingNormals()` and `usingTangentSpace()` have no caller in any
    repository, and their flags are dead with them (`UseNormalVectors` is raised by nobody, `UseTangentSpace` by
    `ShaderResource::parseRequirements()` alone, read by those two accessors alone). They describe the surface, not the
    installation: `Abstract`, the class which reads them, or the common level of description the layered material
    needs (`multi-layer-splat-material`) — the owner's choice;
  - **3 members stay though nothing outside calls them directly**: `create()` and `onBeforeCreation()` are called by
    `Interface::onDependenciesLoaded()` at the end of the load, and `enableBlending()` by
    `Interface::enableBlendingFromJson()`, which `SpriteResource` calls through the interface.
  With the first two groups gone a material written directly on `Interface` answers 17 pure virtuals instead of 25.
  Already searched by name on 2026-12-28, outside `Graphics/Material/`: the engine's `src/` and `tools/`, the base, the
  testbed, the other consumers of the engine on the development machine, the platform files (`.mm`, `.mac.cpp`,
  `.windows.cpp`: none names a material). Search again before the change itself (the gate flags touched files only).

  **Decided by the owner on 2026-12-28, on that list:**
  - the installation leaves `Interface`: `createElementInSharedBuffer()`, `createDescriptorSetLayout()` and
    `createDescriptorSet()` become private functions of `Abstract`; `getSharedUniformBufferIdentifier()`,
    `getSharedUniformBuffer()` and `destroy()` move to `Abstract`;
  - `UBOIndex()`, `UBOAlignment()` and `UBOOffset()` are REMOVED, from `Interface` and from `Abstract` (no caller);
  - the description of the surface WAITS for the common level of description of the layered material: the eight
    accessors which are read stay in `Interface` until then; `usingNormals()`, `usingTangentSpace()` and their two
    dead flags (`UseNormalVectors`, `UseTangentSpace`) are removed now;
  - the proof is the one of the five classes: the cascade compiles, compared pictures on the demos which carry the
    classes, 0 `VUID-`, the gate.

  With that change, from the review of 2026-12-28: the parameter `uniformBufferObject` of `createDescriptorSet()`
  goes (nothing reads it, and `create()` forms it from a pointer which is null when the bank is out of range), and
  `getSharedUniformBufferIdentifier()`, a point of extension of the level by then, gets `EMEN_EXCLUDES` like the others.
- Whether a SECOND level is worth it for the materials of the store (`StandardResource`, `ShaderResource`, the layered one:
  the physical material, the blending, the export to the rays) is judged once the first one stands, never before.

## ⚠️ Traps

- **The order inside `destroy()`**: the file material releases its reload registrations BEFORE the dirty regions are disarmed
  (a reload must not reach a material being destroyed); every class disarms the regions before it releases the seat.
- **The standard material writes its UV transforms between step 4 and step 5** (`syncComponentUVWTransforms()`): check what it
  reads before moving it into the preparation.
- **The sky reads its properties under the lock while it writes a set** (which surfaces were measured): the writes of a set
  must not be called with the level's lock held.
- **The members that own a registration are destroyed first**: the seat of the shared buffer is declared after the buffer it
  sits in (Ave Robustus II, the order of the members).
- **A class's own members are destroyed BEFORE the level's** (found on 2026-12-28): with a defaulted destructor the sets
  would outlive the textures or the atmosphere they point to by a few instructions, where every class released its sets
  first. A class which holds what its sets point to, or which overrides `releaseCreation()`, keeps `this->destroy()` in
  its own destructor; `PathResource` and `BeamResource` hold nothing of the kind.
- **The mean of sixteen pictures is not a noise floor for a thin line** (the eight phases of the anti-aliasing): pair each
  picture with its closest one in the other binary's pool (graphics doc `61`, § Proof).
- **A public name changed is searched in every consumer first**, by the CLASS names as well as by the members': on the
  development machine one consumer beside the testbed builds standard materials through their public component setters
  and hands them over as `Material::Interface` (a first search, by member names alone, had missed it); no consumer names a
  member this item moves or removes (2026-12-28). That is not a proof for the consumers which are not on that machine.
- **The generated GLSL must not change**: the proof of a migration is a picture that does not move, and the same program cache
  keys.

## References

- `src/Graphics/Material/Interface.hpp` (the pure virtuals of the GPU contract, `onBeforeCreation()`), `Interface.cpp`
  (`onDependenciesLoaded()`).
- The model of a family level: `src/Graphics/Renderable/Abstract.hpp` → `AbstractBackground.hpp`, `AbstractSea.hpp`.
- `docs/todo/multi-layer-splat-material.md` § The architecture (second round).
