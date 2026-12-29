# The family level of the materials: `Material::Abstract` (2026-12-28)

> The mechanism the level carries — the shared buffer, one region and one descriptor set per frame in flight, the lock of
> the values — is doc [05](05-5-material-ubo-system.md) § *Per-frame regions and the properties lock*. This document is
> the CLASS which carries it: what a material inherits, what it answers, how one is written.
> Done on 2026-12-28, in two lots (the level, then `Interface` reduced to what is called through it), each verified on
> the three OS; its item is closed. The common level of DESCRIPTION of a surface follows, item
> `multi-layer-splat-material`: its first lot, `Material::AbstractSurface`, is § The surface level.

## Why

Every material class copied the same code: its seat in the shared buffer, its descriptor set layout, one set per frame,
the first upload, the flush of a changed value, the release. Measured on 2026-12-28 between `PathResource` and
`BeamResource`, once the class name and one word of the messages are neutralised: 220 lines, 2 of them different (two
comments). A sixth material would have copied it a sixth time, and a correction of the protocol (the per-frame regions
of 2026-11-11 were one) was written five times.

Owner's decision (2026-12-28): a family level, a new class `Material::Abstract` between `Material::Interface` and the
concrete classes, the five classes moved onto it one after the other, each proven by a compared picture.

| Level | What it is | File |
|---|---|---|
| `Material::Interface` | what the renderer and the shader generators ASK of a material | `Graphics/Material/Interface.hpp` |
| `Material::Abstract` | how a material SITS in the video memory: the mechanism and its state, final | `Graphics/Material/Abstract.{hpp,cpp}` |
| a concrete class | its values, its look, its shader code; a few points of extension | `PathResource`, `BeamResource`, … |

**The base of every material is `Material::Interface`, not this level.** Measured on 2026-12-28: 77 source files outside
`Graphics/Material/` name `Material::Interface`, none names `Material::Abstract`; `Interface` holds no state and its two
files were not changed by the move (they were by the clean-up of the contract which followed, § What `Interface`
keeps). `Abstract` is ONE way to answer the contract, the usual one: a block in the shared
buffer, one descriptor set per frame in flight, the lock and the flush of the changed values. Every material class of the
engine is installed that way, so every one derives from the level.

Owner's decision (2026-12-28, asked again once three classes were moved): the two classes are **not merged**. Keeping
`Interface` apart is what lets an entirely custom material be written: a class installed in the video memory another way
derives from `Interface` and writes its own installation. It then answers by itself the questions of the contract which
suppose a set per frame (`descriptorSetLayout()`, `descriptorSet(frameIndex)`, `updateVideoMemory(frameIndex)`) and
writes its own `create()`. A material installed the usual way derives from `Abstract`, never from `Interface`:
copying the mechanism once more is what the level ended. Nothing but this rule forbids it, the compiler does not.

State of the move:

| Class | On the level | Proof |
|---|---|---|
| `PathResource` | 2026-12-28 | run `2026-12-28-rtx-3070-ti-material-family-level-path-and-beam` |
| `BeamResource` | 2026-12-28 | the same run |
| `SkyAtmosphereResource` | 2026-12-28 | run `2026-12-28-rtx-3070-ti-material-family-level-sky-atmosphere` |
| `ShaderResource` | 2026-12-28 | run `2026-12-28-rtx-3070-ti-material-family-level-file-materials` |
| `StandardResource` | 2026-12-28 | run `2026-12-28-rtx-3070-ti-material-family-level-standard-material` |

## What the level owns

Private members, in this order (the order is the reverse of their destruction):

| Member | Role |
|---|---|
| `m_propertiesAccess` | the lock of the block's values and of everything they are derived from |
| `m_sharedUniformBuffer` | the buffer of the materials of this kind |
| `m_sharedUBOSeat` | the seat in it, a token: its end frees the seat (declared after the buffer) |
| `m_descriptorSetLayout` | the layout, shared by every material which declares the same one |
| `m_descriptorSets` | one set per frame in flight, each on its own region of the block |
| `m_renderer` | set by the creation: who flushes a changed value |
| `m_dirtyRegions` | the regions which still hold an older copy, and the registration to the flush |
| `m_sharedUBOIndex` | the index of the seat |

It makes these FINAL: `create()`, `updateVideoMemory()`, `descriptorSetLayout()`, `descriptorSet()`. `destroy()` is the
level's own, not virtual. The block is at `Abstract::BlockBinding` (0) in every material's set.

What a concrete class reaches (protected): `propertiesAccess()` (the lock), `markVideoMemoryDirty()` (after a change),
`destroy()`.

## The creation and its points of extension

`Interface::onDependenciesLoaded()` calls `create()` once the dependencies are loaded, on a thread of the resource pool.
The level runs these steps in order; a step which fails stops the creation, traced with the class label:

| # | Step | Point of extension | Default |
|---|---|---|---|
| 1 | what the material must hold BEFORE its set exists (its textures on the device, its own objects) | `prepareCreation(renderer, stopToken)` | nothing, true |
| 2 | the seat in the shared buffer | `getSharedUniformBufferIdentifier()` | — (pure) |
| 3 | the layout, got from the layout manager or declared | `descriptorSetLayoutIdentifier(layoutManager, bufferIdentifier)`, then `declareDescriptorSetLayout(layout, meshStages)` | the buffer's identifier; — (pure) |
| 4 | one set per frame in flight: the block written at `BlockBinding` on region `r`, then the rest | `writeDescriptorSet(descriptorSet, region)` | nothing, true |
| 5 | the first upload of every region, under the lock, the tracking armed first | `blockData()` | — (pure) |
| 6 | what follows the first upload | `finishCreation(renderer)` | nothing, true |

- `declareDescriptorSetLayout()` declares EVERY binding, the block included (the stages which read it are the
  material's own business); `meshStages` is the device's mesh-shading stages, zero without them.
- `writeDescriptorSet()` runs WITHOUT the lock: a material which must read its values there takes it itself, and never
  measures a texture or traces under it.
- `blockData()` is `EMEN_REQUIRES(propertiesAccess())`: the level calls it with the lock held, at the creation and at
  each flush. It returns the address of the values, `blockSize` bytes of them being copied by the shared buffer.
- `destroy()` runs `releaseCreation()` (default: nothing) then releases the level's own state: the tracking disarmed
  first, the seat, the sets, the layout, the buffer. The level's destructor releases that state too. ⚠️ A class which
  overrides `releaseCreation()` calls `destroy()` in its OWN destructor: once the level's destructor runs, the override
  is out of reach (the object is no longer of the derived class). So does a class which holds what its sets point to
  (textures, an atmosphere): its own members are destroyed before the level's, and `destroy()` in its destructor
  releases the sets before them. `PathResource` and `BeamResource` hold nothing of the kind and override nothing: their
  destructors are defaulted. `SkyAtmosphereResource` holds the atmosphere its sets bind: its destructor calls
  `destroy()`. So do `ShaderResource`'s and `StandardResource`'s, which hold textures and override
  `releaseCreation()`. ⚠️ One exception to "the sets before what they point to", as old as the class:
  `StandardResource::releaseCreation()` drops its components — maybe the last reference on a texture — BEFORE the
  level frees the sets, as its `destroy()` always did. A set which is never bound again may name a destroyed view:
  no `VUID-` was ever reported there.
- What `destroy()` does differently from the old `StandardResource::destroy()`, three points: the class's own
  release runs BEFORE the tracking is disarmed and the seat freed (it ran after), the sets are cleared before the
  layout is released (the layout went first), and the renderer's address is forgotten (it was kept). All equivalent,
  checked on 2026-12-28 and again by the review of that day: `destroy()` is called by the destructors only (nobody
  else holds the material by then, no setter can run, a flush asked there finds an expired weak pointer), and the
  shared buffer keeps the occupant's address as a mark of its seat without ever reading through it. ⚠️ "A
  destructor only" is the `@pre` of `destroy()`: called on a live material, the order would matter.

A value changes in three statements, from any thread:

```cpp
{
	const Base::MutexLock lock{this->propertiesAccess()};

	m_properties[WidthOffset] = halfWidth;
}

this->markVideoMemoryDirty();
```

`markVideoMemoryDirty()` is called AFTER the lock is released (`EMEN_EXCLUDES`): it raises every region and registers
the material once with `Renderer::requestMaterialVideoMemoryUpdate()`.

### A creation which stops (2026-12-28)

- **What the device cannot bind is refused by the level**, right after `declareDescriptorSetLayout()`: the layout
  is asked `Vulkan::DescriptorSetLayout::exceededDeviceLimit()` and the material is not created, with a line naming
  it, the count and the limit. The layout itself holds 28 bindings (a standard material with a texture on every
  component type, asserted at compile time). Mechanism, limits read on six devices, proof: vulkan doc
  [28](../vulkan/28-descriptor-set-layout-capacity-and-device-limits.md).
- **A creation stopped at one of the level's own steps gives back what the previous ones took** (the seat, the
  layout, the sets: `releaseVideoMemory()`): a refused material holds nothing until its destruction. Before, the
  seat stayed taken. A `finishCreation()` which fails is left as it was: what it started is the class's.
- A refused material is asked again without being created again (the resource keeps its failure): three requests
  in one instance, one refusal traced, the next material loads (the proof of doc 28).

## The lock is still proven by the compiler

The members a concrete class guards name the level's accessor: `EMEN_GUARDED_BY(propertiesAccess())`,
`EMEN_REQUIRES(propertiesAccess())`. `propertiesAccess()` is `EMEN_RETURN_CAPABILITY(m_propertiesAccess)`: clang's
analysis follows it through the base class. Checked on 2026-12-28 by two probes, each on a scratch copy: the lock
removed from the level's first upload (`calling function 'blockData' requires holding mutex 'm_propertiesAccess'
exclusively`), and one lock removed from a setter of `PathResource` (`writing variable 'm_color' requires holding mutex
'm_propertiesAccess' exclusively`). Both are errors under `-Wthread-safety -Werror`, the gate's clang build.

Every point of extension but `blockData()` is declared `EMEN_EXCLUDES(m_propertiesAccess)` on the level, and so are
`create()` and `destroy()`: three overrides take the lock themselves (`SkyAtmosphereResource::writeDescriptorSet()`,
`StandardResource::prepareCreation()` through its setters, `StandardResource::releaseCreation()`) and the mutex is not
recursive. clang reads the annotation of the function the call NAMES — the level's declaration, never the override's —
so the annotation sits on the level. Third probe, 2026-12-28, on two scratch copies: a lock taken around the level's
call of `writeDescriptorSet()` is refused (`cannot call function 'writeDescriptorSet' while mutex
'm_propertiesAccess' is held`); the same lock without the annotation compiles in silence, and would wait on itself at
the creation of a sky.

## Writing a material on the level

`PathResource` is the smallest example: beside its look and its shader code it answers four functions.

| It answers | With |
|---|---|
| `getSharedUniformBufferIdentifier()` | its class identifier: every path material sits in one buffer |
| `getUniformBlock(set, binding)` | the declaration of its block for the shader generators (of `Interface`) |
| `declareDescriptorSetLayout()` | `layout.declareUniformBuffer(BlockBinding, VERTEX \| FRAGMENT)` |
| `blockData()` | `m_properties.data()` |

A material with textures adds `prepareCreation()` (the textures on the device), declares their bindings in
`declareDescriptorSetLayout()` and writes them in `writeDescriptorSet()`.

`SkyAtmosphereResource` is the example of a material which binds more than its block: `prepareCreation()` creates the
atmosphere on the device (the background's, kept by `destroy()`), `declareDescriptorSetLayout()` declares the block,
the atmosphere's parameters, three tables and the surfaces, and `writeDescriptorSet()` writes them for each region. That
last one reads which surfaces were measured under the lock, then writes the set without it.

`ShaderResource` uses every point around the mechanism: `prepareCreation()` creates its textures on the device,
`declareDescriptorSetLayout()` declares the block and the samplers for the fragment stage, and for the vertex stage too
when the material displaces vertices, `writeDescriptorSet()` writes the textures from binding 1, `finishCreation()` takes
the first version of its GLSL files and starts following them, and `releaseCreation()` stops following them. Its
values are an array of words (`m_values`), which `blockData()` returns.

`StandardResource` is the largest: `prepareCreation()` refuses a material without a component, creates the texture
components (one binding per DISTINCT texture, doc [39](39-material-texture-packing.md)), takes the count of parallax
layers a height map did not configure from the settings, and writes the UV transform of every texture component into
the values (`syncComponentUVWTransforms()`: it reads the components and writes the values, nothing of the video
memory, so it runs before the seat exists and the first upload carries it). It is the one class which overrides
`descriptorSetLayoutIdentifier()`: with mesh shading, WHICH binding the mesh stage reads is part of the layout's key
(`MeshBinding<n>` appended to the buffer's identifier), since those bindings are declared for the mesh stages too.
`releaseCreation()` brings it back to a neutral material (flags, components and their bindings, values).

## What `Interface` keeps

Owner's decision (2026-12-28): `Interface` keeps only what is called THROUGH it; what the level alone used moved to the
level, what nobody called is gone. The list came from the compiler, not from names: each of the 68 member functions of
`Interface` marked `[[deprecated]]` in a scratch copy, every translation unit of the engine and of its testbed parsed by
clang against it (a use whose static type is `Interface` raises a warning, a call resolved to an override raises
none), a second pass on the candidates alone (clang says nothing inside a function which is itself deprecated), then a
search by name in what that build never parses. 46 members were used through the interface outside
`Graphics/Material/`, 22 were not.

| Left `Interface` | Now |
|---|---|
| `createElementInSharedBuffer()`, `createDescriptorSetLayout()`, `createDescriptorSet()` | private functions of `Abstract`, not virtual; the last one lost a parameter nothing read (it was formed from a pointer which could be null) |
| `getSharedUniformBufferIdentifier()` | a point of extension of `Abstract`, pure |
| `getSharedUniformBuffer()` | a private function of `Abstract`; its refusal is traced with the class label |
| `destroy()` | a protected function of `Abstract`, not virtual |
| `UBOIndex()`, `UBOAlignment()`, `UBOOffset()` | removed: no caller for a material (the calls with those names are the lights') |
| `usingNormals()`, `usingTangentSpace()`, the flag `UseNormalVectors` | removed: no caller, and nobody raised the flag |

A material written directly on `Interface` answers 17 pure virtuals instead of 25. The eight accessors which described a surface left it
later the same day (§ The surface level). Kept on purpose:

- `create()` and `onBeforeCreation()`: `Interface::onDependenciesLoaded()` calls them at the end of the load;
- `enableBlending()`: `Interface::enableBlendingFromJson()` calls it;
- the flag `UseTangentSpace`, though no accessor names it any more: the trap below.

## The surface level: `Material::AbstractSurface` (2026-12-28)

Owner, 2026-12-28 ("S1 : niveau surface + classe de définition", names "Material::AbstractSurface" and
"Material::SurfaceDefinition"): one thin family level between `Material::Abstract` and the materials which describe a
surface, and a class of pure data beside it for what a surface is made of (the second lot, not written yet).

```
Material::Interface            what the renderer asks of a material
└── Material::Abstract         how a material sits in the video memory
    ├── BeamResource, PathResource, SkyAtmosphereResource
    └── Material::AbstractSurface      what a surface needs of the vertex stage
        ├── StandardResource
        ├── ShaderResource
        └── LayeredResource            a stack of standard materials (2026-12-29, doc 63)

Material::SurfaceProgram       free functions: from a surface function to the lighting (ShaderResource, the layered one)
Material::LayerRules           a value class: where the layers of a stack lie, in GLSL and in C++ (2026-12-29, doc 63)
```

- **The needs of the vertex stage**: six answers, none virtual, read from the resource flag word: `usingTexture()`,
  `usingPrimaryTextureCoordinates()`, `computesPrimaryTextureCoordinates()`, `primaryTextureCoordinatesUses3D()`,
  `usingSecondaryTextureCoordinates()`, `usingVertexColors()`. They left
  `Interface`, where nothing called them through the interface (owner: "Six, les deux morts supprimés").
- **The flags stay bits of the flag word** (owner: "Restent des bits du mot de drapeaux"): the program keys read that
  word, so no key and no cached pipeline changes with the level.
- **Removed, dead**: `computesSecondaryTextureCoordinates()` and `secondaryTextureCoordinatesUses3D()` with their flags
  `ComputeSecondaryTextureCoordinates` (bit 6) and `SecondaryTextureCoordinatesUses3D` (bit 7), which nothing raised;
  the two bits are free. `checkSecondaryTextureCoordinates()` lost the branches they guarded (coordinates computed
  from the position, 3D coordinates of the geometry) and the generator parameter only those branches used: secondary
  coordinates are always the geometry's own 2D ones.
- **A need means "requires"** (owner: "Exige maintenant, intersection préparée"): a geometry without the attribute
  refuses the program, as before. "Can use, the geometry decides" is the open item
  `vertex-attribute-presence-belongs-to-geometry`; the two checks are the one place where it will be written.
- **The physical material and the blending mode** (owner: "Mat. physique + mélange + découpe"): the standard and the
  file materials each held a `Physics::PhysicalMaterial` and a `BlendingMode` with the same answers. The level holds
  them, private, and answers `physicalMaterial()` (both forms) and `blendingMode()` for `Interface`, final. A material
  calls `declareBlending(mode)` when ITS rule allows it — the standard material from `enableBlending()` before its
  creation, the file material from the key `BlendingMode` of its definition (its `enableBlending()` still refuses
  with a warning) — and `resetSurface()` when it gives its state back. `enableBlending()` stays each material's: the
  two rules differ.
- **The cutout threshold did not move**: the two classes share only the JSON key (`JKAlphaThreshold`,
  `Material/Helpers.hpp`, already common). The standard material keeps the threshold in a word of its block, the file
  material as a declared parameter of its list, each with its own refusals: there is no common state to hold.
- **The two checks take the level**: `checkPrimaryTextureCoordinates()` and `checkSecondaryTextureCoordinates()`
  (`Material/Helpers.hpp`) take a `const AbstractSurface &`.
- **Writing a surface material**: inherit `AbstractSurface` instead of `Abstract`; everything of § Writing a material
  on the level holds unchanged.
- Unreal Engine 5 and Unity have no class at this place: in both, the vertex inputs a material needs are found by
  compiling its graph (the material's "used with" flags and the interpolators of the generated shader in UE5, the
  shader's declared attributes in Unity). Ours is a declared answer per material, read by the generator: equal in what
  the runtime draws, simpler to prove, less automatic for a material written as a file (its requirements are declared
  in the file).

- **Proof** (2026-12-28, RTX 3070 Ti, Release, run `2026-12-28-rtx-3070-ti-material-surface-level`): the method of
  § Proof, in two steps (the move of the answers, then the physical material and the blending mode), each against the
  binary of before: 24 launches, 0 `VUID-`, 0 `[Error]`; file materials, a glTF with two sets of coordinates, one with
  vertex colours, one blended, `relief`, `labyrinth` (3D primary coordinates): every picture finds its twin as close
  as two launches of one binary are, but one of 32 in the flickering `labyrinth` (inside the flicker's own spread).
  Not settled: the blended smoke sprites (equal means, more pixels beyond 16 levels on two cross pairs than on the
  two same-binary pairs; two pairs are too few). The two-set and vertex-colour glTF are mostly hidden by the scene:
  proven by their programs drawn without an error more than by the picture. Gate `commit`: OK. macOS and Windows on
  `develop@e3d9a93f`: builds clean, 19 launches, 0 `VUID-`, 0 `[Error]` (run
  `2026-12-28-multi-material-surface-level-validation`). Not run: AMD.

## From a surface function to the lighting: `Material::SurfaceProgram` (2026-12-29)

Owner, 2026-12-29 ("Fonctions partagées"): a material which answers WHAT its surface is through a GLSL function
`void surface (in SurfaceInput i, inout Surface s)` does not write what takes that answer to the lighting. That passage
lived in `ShaderResource` (about 250 lines); it is now the free functions of the namespace
`Material::SurfaceProgram` (`Graphics/Material/SurfaceProgram.{hpp,cpp}`), as `TextureResource::ArrayImage` is to the
array textures. Who writes `surface()` differs — the author of a file for `ShaderResource`, the engine for
`LayeredResource` (doc [63](63-layered-materials.md), which generates it from its file) — and nothing else does.

| Function | It writes | Called from the material's |
|---|---|---|
| `structuresGLSL(description)` | `EmDefaultReactive`, `SurfaceInput` (the members asked for only) and `Surface` | declarations, before the text of `surface()` |
| `requestVertexInputs(generator, vertexShader, material, description)` | the checks of the geometry (texture coordinates, tangent space, normal, vertex colour) and the requests to the vertex stage, the camera position and the reflection coordinates | `generateVertexShaderCode()` |
| `requestShadowVertexInputs(vertexShader, description)` | the requests of the shadow's vertex stage | `generateShadowVertexCode()` |
| `writeSurfaceCall(generator, fragmentShader, description)` | the filling of `emInput` and the call: `emSurface` holds the answer | `generateFragmentShaderCode()` and the shadow of a cutout |
| `writeSurfaceResults(generator, fragmentShader, description)` | the bounded variables the lighting reads (`SurfaceAlbedoColor`…), the magenta of an error, the environment reflection | `generateFragmentShaderCode()`, after the call |
| `declareToLightGenerator(lightGenerator, description)` | nothing: it names those variables to the light generator (IOR 1.5, environment reflected, deferred lighting unless blended) | `setupLightGenerator()` |

- **`SurfaceProgram::Description`** is what they need to know of a material: its class identifier and how the traces
  call it ("shader material"), its name (a view: used at once, never kept), the `Requirement` bits of its surface
  function, whether it is blended, whether it is drawn as an error. A material builds one on the fly
  (`ShaderResource::surfaceDescription()`).
- **`SurfaceProgram::Requirement`** is the enumeration which was `ShaderResource::Requirement` (same values;
  `ShaderResource` keeps the name by a `using`).
  It gained `ViewSize` on 2026-12-29 (`i.viewSize`, the size in pixels of the view being drawn, from the view's
  block): asked by a layered material with a far scale (doc 63), open to a file material (`"Requires": ["ViewSize"]`,
  doc 46). A cutout which asks for it reads the view's block in its shadow pass, like one which asks for the time
  (`ShaderResource::shadowPassReadsView()`).
- **What stays the material's own**: its descriptor set and its block, the GLSL of its resources, the text of
  `surface()`, its cutout test (the threshold is a parameter of the file material: § The surface level), the shadow of
  a blended surface, a vertex displacement, `codegenIdentity()`.
- **The generated GLSL did not change** (run `2026-12-29-rtx-3070-ti-surface-program-shared-functions`): against the
  binary of `develop@0cd0cfc6`, a scene with six file materials — every input of `SurfaceInput` but `uv1` and
  `vertexColor`, a cutout with its shadow, a blended surface, a displaced one, a refused file — writes the same shader
  binaries to an empty cache, 450 of them, same names (the name holds the hash of the source) and same bytes; the
  pictures differ by 0.53 to 0.84 out of 255 where two captures of one launch differ by 1.1 to 1.5; 0 `VUID-`.
  Not run: a geometry with two sets of coordinates or vertex colours under a file material, the lane without bindless
  textures, macOS, Windows, AMD.
- Unreal Engine 5: every material graph ends in the same material attributes, and one translator writes what takes
  them to the shading models. Unity HDRP: `Lit` and `LayeredLit` both fill one `SurfaceData`, lit by the same includes.
  Ours is the same cut, equal at runtime (it is program text, generated once).

## The description level: `Material::SurfaceDefinition` (2026-12-28)

What a material file says of a surface, read ONCE and held as plain data: names, usages, sampling options, factors.
Nothing of the video memory, no texture requested. It is the only reader of the standard material format; the
standard material applies a definition, the layered material reads one per layer
(`LayeredResource::takeDefinition()`, doc [63](63-layered-materials.md)).

```
JSON of the file ──(planGPUTextures, planPackedTextures: rewritings, unchanged)──▶ JSON
JSON ──SurfaceDefinition::read()──▶ SurfaceDefinition          plain data, normalised
SurfaceDefinition ──StandardResource::applyDefinition()──▶ components, flags, values of the block
```

Owner decisions (2026-12-28), each one a question asked before the code:

| Decision | What it gives |
|---|---|
| "Dans la définition" | The conversions of the older formats are done by the definition: `Diffuse` read as the albedo, `Specular` read as an inverted roughness, `Shininess` as a glossiness. A reader gets a normalised description. |
| "Un seul constructeur, depuis la définition" | `Component::Texture` has no JSON constructor any more: it is built from a `SurfaceDefinition::TextureDeclaration`, and requests the store texture then. |
| "Plus tard, avec les setters" | `planGPUTextures()`, `planPackedTextures()` and `declareSource()` stay rewritings of the JSON ahead of the definition; they move onto it with the setters of the loaders (a later lot). |
| "Tout le format" | A definition describes everything a file can say; a reader says what it takes. |
| "Tronc uniforme + paramètres typés par fonction" | One table indexed by `ComponentType` (`Component`: filling, value, colour, texture declaration, factor) and one small structure per function for the factors of its own (`HeightParameters`, `ClearCoatParameters`, `TransmissionParameters`, ...). |
| "Valeurs résolues, constantes dans la définition" | A value the file does not give is the format's default, and the `Default*` constants of the format live in the definition (the standard material's are aliases of them). An optional stays only where the ABSENCE decides a behaviour: `AlphaThreshold` (absent = blending), `ParallaxIterations` (absent = the engine-wide setting), `ParallaxHandover`, the `Specular` factor block, and the keys of the top level (absent = the setter is not called). |

How it reads:

- `read(data, materialName)` reads a whole definition, in the order the format was always read in; `readComponent()`
  reads ONE component on top of what the definition holds (the components a loader declares by their source,
  `StandardResource::onLoadFinishing()`).
- `Component::factor` is what multiplies the component, from the key of its own block: `Value` beside a texture
  (roughness, metalness, clear coat, subsurface, anisotropy, transmission, iridescence), `Scale` (normal, height),
  `Amount` (reflection, refraction, emission, opacity, ambient occlusion).
- The identity a texture is requested with comes from the COMPONENT: `isColor()` (albedo, emission, reflection,
  refraction, sheen, specular colour: sRGB), `isNormalMap()` (normal, clear coat normal), `defaultSourceChannel()`
  (green for the two thickness maps). The variable a component is sampled with still says the colour space by its name
  (it ends with "Color"); `Component::Texture` refuses a declaration and a variable which disagree, so a renamed
  variable cannot change a colour space silently.
- `StandardResource::applyComponent()` dispatches over `ComponentType` to one `apply<Name>Component()` per function,
  with the same setter calls, in the same order, as the former readers; `applyTexture()` is the single place a
  texture component is made.

What changed in behaviour, on purpose:

- A texture block without a `Name`, with a `FlipNormalMapY` which is not a boolean, or a map given as a value, used to
  build a component WITHOUT a texture: the load then failed on `addDependency(nullptr)`, and its error line read the
  name of that null texture (undefined behaviour). The definition now refuses the file at the read, with the
  component's name; and `applyTexture()` refuses a declaration the store cannot serve before the component is kept.

Proof (Linux, RTX 3070 Ti, Release, 2026-12-28; run `2026-12-28-rtx-3070-ti-material-surface-definition`):

- **The whole store**: 3934 states of 3935 names, IDENTICAL TO THE BYTE to the reference taken before the lot (next
  section); 0 `VUID-`, the same 24 `[Error]` lines (the one file material the standard reading refuses).
- **What the store does not hold**: it exercises 14 (component, filling) pairs only — no reflection, refraction,
  sheen, transmission, iridescence, clear coat texture, no map but the reflectivity one, no key of the top level. 40
  files written for the proof cover every branch of the reader (both fillings of each function, the older keys, the
  wrong types of the optional keys), read by a binary of the head before (built apart, in a scratch worktree) and
  by the new one: 37 states identical to the byte, and the same 3 refused by both (below).
- **10 files which must be refused** (a texture without a name, a normal given as a value, a map given as a value,
  ...): all refused by the new binary with the component named, exit 0, the journal closed. Not run on the binary of
  before: several of them are the undefined behaviour described above.
- **macOS (Apple M6) and Windows (RTX 3500 Ada, Intel)**, engine `fffd2f70`: builds 0 error 0 warning, clang-tidy
  with the same 2 findings kept on purpose and no other, 13 launches with 0 `VUID-` and 0 `[Error]`, and the state of
  four store materials identical to the byte on the three systems (run
  `2026-12-28-multi-material-surface-definition-validation`). The proof files were not run there.

## The state read from the store: the proof tool of the definition lot (2026-12-28)

Owner, 2026-12-28 ("Images + définitions du store entier", then "getStandardMaterialState(name)"): the lot which
moves the JSON reading out of `StandardResource` into `Material::SurfaceDefinition` is proven by the pictures AND by
the state every store file gives once read, compared before and after. A reading error on a rare key changes no demo.

- `StandardResource::readState()` describes what the material holds (the console command
  `Core.RendererService.getStandardMaterialState(material)` returns it): the flag word, the blending mode, the
  density, the choices which are members and not flags, every component in the order of `ComponentType`, the 152
  words of the block as their 32-bit patterns. A description to compare, not a file format.
- **Method**: one window-less instance, every name of the container `MaterialStandardResource` loaded by
  `loadResource()`, waited for, described; one JSON line per material, in name order. The whole store takes 2 to
  5 minutes on the RTX 3070 Ti machine, under an 8 GB memory cap.
- **Reference taken before the lot** (engine `develop@e3d9a93f` plus the command): 3934 states of 3935 names, two
  passes identical to the byte. The missing one is `Debug/ParticleRing`, a material written as a file which the
  standard reading refuses, as it should (the store lists every material name in every material container).
- ⚠️ 36 texture components name the resource `Default` in that reference: the reading fell back on the default
  texture. Not studied (a missing store image, or a declaration the reading does not resolve); it is the same in both
  passes, so it does not disturb the comparison, and it is to be explained before the lot closes.
- The MCP conformance check passes with the command (2398 checks, 0 failed).

## Proof

The move changes no picture and no generated shader. Method, per class: the binary of before kept aside, two launches
of each binary on the demo which carries the class, sixteen pictures per launch at a pinned exposure, then values
changed LIVE through the console (the flush path) and sixteen more; every picture of one binary finds its twin in the
other binary's pool, as close as two launches of ONE binary are. The validation layer is loaded: 0 `VUID-`, a clean
stop.

| Class | Demo | Twin found for | Farthest twin (mean absolute difference, 0–255) | Between two launches of one binary |
|---|---|---|---|---|
| `PathResource` | `paths` | 64 of 64, as loaded; 64 of 64, changed live | 0.00042; 0.00057 | 0.00019 to 0.00046 |
| `BeamResource` | `beams`, frozen and changed live | 64 of 64 | 0.00248, no pixel beyond 4 | 0.00207 to 0.00228 |
| `SkyAtmosphereResource` | `sky-lab`, the day sky | 64 of 64, as loaded; 64 of 64, graded live | 0.01098, no pixel beyond 4; 0.00208, 4 pixels beyond 4 | 0.00514 to 0.01131; 0.00021 to 0.00360, up to 11 pixels |
| | `sky-lab`, the Moon at night through a 400 mm lens | the 8 pictures a binary draws, as loaded and graded live | equal to the bit, 8 of 8 | equal to the bit |
| `ShaderResource` | `light-and-shadow-debug`, two crates with file materials (two textures and two values; a `displace()` reading the block and a texture) | 64 of 64, as loaded; 64 of 64, changed live | 0.02851, 57 pixels beyond 4; 0.02706, 63 pixels | 0.00117 to 0.08298, up to 108 pixels; 0.01615 to 0.08251, up to 72 pixels |
| | the same demo, `particles=cutout` (instanced sprites, moving: statistics) | — | mean pictures 0.04 to 0.15 apart | 0.08 to 0.16 apart |
| `StandardResource` | `relief`, parallax occlusion mapping (the layer count taken at the creation) | 64 of 64, as loaded (twice); 64 of 64, two store crates added live | 0.52918 and 0.55132; 0.43568 | 0.38652 to 0.60432; 0.46758 to 0.49439 |
| | `relief`, mesh shaders (the block and the height map read by the mesh stage) | 64 of 64, as loaded (twice); 64 of 64, two crates added live | 0.51307 and 0.41744, one picture equal to the bit; 0.45769, a twin at 0.00002 | 0.44988 to 0.57867; 0.39403 to 0.45895 |
| | `labyrinth` under a flickering lamp, its panel's emission following the lamp on every frame, then the lamp switched off live | 64 of 64, lamp off; lamp on: the panel takes 16 levels in 16 pictures, the four launches alike | 0.01371, 1 pixel beyond 4 | 0.01287 to 0.01504, up to 8 pixels |
| | `terrain` (ground, forest, imposters, sea, clouds; it moves: the mean pictures of four launches of each binary, pair by pair) | — | 16 pairs: 0.38 to 1.20, median 0.82 | 12 pairs: 0.55 to 1.16, median 0.88 |

Runs: [`2026-12-28-rtx-3070-ti-material-family-level-path-and-beam`](../../rundb/2026-12-28-rtx-3070-ti-material-family-level-path-and-beam.md),
[`2026-12-28-rtx-3070-ti-material-family-level-sky-atmosphere`](../../rundb/2026-12-28-rtx-3070-ti-material-family-level-sky-atmosphere.md),
[`2026-12-28-rtx-3070-ti-material-family-level-file-materials`](../../rundb/2026-12-28-rtx-3070-ti-material-family-level-file-materials.md),
[`2026-12-28-rtx-3070-ti-material-family-level-standard-material`](../../rundb/2026-12-28-rtx-3070-ti-material-family-level-standard-material.md).

**The clean-up of `Interface`** (§ What `Interface` keeps) was compared the same way against the same binary of
before, one configuration per class (`paths`, `beams`, the Moon of `sky-lab`, the crates and the sprites of
`light-and-shadow-debug`, `relief` by parallax, `labyrinth`): 28 launches, 0 `VUID-`, every picture with its twin, no
pairing across the binaries farther than two launches of one binary, the Moon equal to the bit, the panel of the
labyrinth taking 16 levels in 16 pictures in the four launches. Run
[`2026-12-28-rtx-3070-ti-material-interface-clean-up`](../../rundb/2026-12-28-rtx-3070-ti-material-interface-clean-up.md);
`terrain` and the mesh-shader ground were not run again.

**The other platforms, the level alone** (`develop@75278127`, without the clean-up): AppleClang and MSVC (Release and
Debug) 0 error, 0 warning; the demos of the five classes load and draw with 0 `VUID-` on an Apple M6 (MoltenVK) and on
an RTX 3500 Ada (Windows), one picture per launch judged by eye, the Moon's levels on the M6 equal to Linux's within
0.006. No before / after comparison of binaries there. Runs
[`2026-12-28-apple-m6-material-family-level-validation`](../../rundb/2026-12-28-apple-m6-material-family-level-validation.md) and
[`2026-12-28-rtx-3500-ada-material-family-level-validation`](../../rundb/2026-12-28-rtx-3500-ada-material-family-level-validation.md).
NOT run: AMD, Intel.

**The other platforms, the clean-up of `Interface`** (`develop@359ee154`): AppleClang (Release, Debug and the
AddressSanitizer tree of the application) and MSVC (Release and Debug) 0 error, 0 warning: no unit relied on a name
it got through the removed forward declarations or includes, the `.mm` and `.mac.cpp` units included. The demos load
and draw with 0 `VUID-` (six on the Apple M6, seven on the RTX 3500 Ada with the mesh-shader ground). The Moon, the
one scene which can be compared to the bit across two heads: on the M6 the two pictures of the head of before each
have a twin equal to the bit among sixteen of the new one; on Windows the single picture has the same hash. Runs
[`2026-12-28-apple-m6-material-interface-clean-up-validation`](../../rundb/2026-12-28-apple-m6-material-interface-clean-up-validation.md) and
[`2026-12-28-rtx-3500-ada-material-interface-clean-up-validation`](../../rundb/2026-12-28-rtx-3500-ada-material-interface-clean-up-validation.md).
⚠️ The second corrects the first Windows run: its picture of the mesh-shader ground on `75278127` was taken before
the pipelines of an empty cache existed. NOT run: AMD, Intel, the Intel GPU of the Windows machine.

**The gate's `feature` profile over the two lots** (Linux): what it adds for them is the GCC Debug build, 0 error,
0 warning; its sanitizer suites run the base alone, which the lots do not touch, and prove nothing of the materials
(ledger, row of the clean-up).

The proof is as sharp as the scene's own noise: 0.0003 on `paths`, 0.02 on `light-and-shadow-debug`, which never repeats
a picture, and 0.5 on `relief`, a ground of high-contrast relief filling the picture. There the pictures equal to the
bit, or at 0.00002, across the two binaries say more than the bound does, and the sharp measurement of the standard
material is the `labyrinth` with its lamp off (0.014).

⚠️ **A scene which moves needs more than two launches of each binary.** On `terrain`, with two launches of each, the
pairs across the binaries went up to 5959 pixels beyond 16 levels against 1776 inside one binary: it read as a
difference. With four launches of each a pair inside ONE binary reaches 5113: the first reading was the noise's own
spread, sampled twice.

**The value which changes on every frame.** No console command changes a value of a standard material. The proof of
its flush went through `AbstractLightEmitter::linkEmissiveMaterial()`: in `labyrinth` the panel of a flickering lamp is
a standard material whose emission follows the lamp's animated intensity. Stand under it
(`Act.setPosition(-6, 0.01, 67.4)`, `Act.lookAt(-6, 3.94, 66)`), read sixteen pictures (the panel's level moves), then
`SpotLight.setEnabled(LabyrinthLamp576, LabyrinthLamp, false)`: the emission is written to zero and the picture
stands still. The panel of a lamp is found by its material's name, which carries the cell
(`Visual.getState(<panel>, LabyrinthFlickeringPanel)` → `Mesh(LabyrinthFlickeringPanel,LabyrinthLampPanel<cell>)`); its
lamp is the entity created just before it.

A still scene in the dark draws eight pictures only, one per phase of the temporal anti-aliasing, each equal to the bit
from one launch to the next: count the distinct pictures of each binary and their intersection, a sharper proof than
a mean difference.

⚠️ **The mean of sixteen pictures is not a noise floor for a thin line.** A beam or a path a pixel wide shows eight
different pictures, one per phase of the temporal anti-aliasing (`renderedFrame` modulo 8), and sixteen pictures taken
0.6 s apart do not hold the eight phases evenly: one launch of `beams` differed from the three others by more than 16
levels on about 400 pixels of the arc, the two binaries alike. Pair each picture with its closest one in the other
pool; a picture without a twin is a phase the other pool did not catch, never a difference.

## What differs from the old code

None of these is reached with the five classes as they are. An independent review listed them on 2026-12-28: three
readers (lifetime, lock and threads, equivalence with the old code), then a verifier; 15 findings, all confirmed, none
a wrong behaviour (the ledger holds the verdicts).

- **A refused binding fails the creation.** The five old `createDescriptorSetLayout()` dropped the result of
  `declareUniformBuffer()` / `declareCombinedImageSampler()`; `declareDescriptorSetLayout()` returns it and the level
  stops. `Vulkan::DescriptorSetLayout::declare()` refuses a layout already created, an invalid type and a binding
  declared twice: a fresh layout, fixed types and distinct numbers rule the three out.
- **`StandardResource` settles its UV transforms before its seat** (`syncComponentUVWTransforms()` in
  `prepareCreation()`; it ran after the sets): a creation which fails afterwards has already raised
  `UseSecondaryTextureCoordinates` and traced the two UV warnings. Nothing between the two places reads what it
  writes, and its three setters are called by the glTF loader before the load is declared done.
- **The sky reads which surfaces were measured once per frame region**, under the lock, in `writeDescriptorSet()`;
  the old code read them once for all the sets.
- **`PathResource` and `BeamResource` release their seat and their sets in the level's destructor**, after their own
  members: their sets point to the block alone.
- **The traces of the creation name "the material"**, the class label being their tag: the kind word is gone (`for
  path material`, `the PBR material`, `the shader material`), `Unable to update the initial video memory !` became
  `Unable to upload the initial data of the material '…' !`, and the two combined messages of the file material are
  four.

## Known gaps

- **Three abstract levels stacked, questioned by the owner (2026-12-29), kept for now** ("Tant pis on garde ce que
  t'as fait, on verra après"). The owner's objection: either `Abstract` and `AbstractSurface` inherit `Interface` side
  by side, or `Interface` and `Abstract` are one class. What the code says:
  - `Interface` has ONE child in the family, `Abstract`; the five materials all go through it. It is kept for a
    wholly custom material (owner, 2026-12-27), which does not exist yet. It is no pure interface either: 17 pure
    functions, about 25 with a default body, the flag bits.
  - `AbstractSurface` holds the physical material, which `Interface` asks of EVERY material: the beam, the path and
    the sky each hold their own copy. That member belongs to `Abstract`. Without it the surface level is the blending
    mode and six flag readers.
  - The other families have one root: `Renderable::Abstract` (then `AbstractBackground`, `AbstractSea`),
    `TextureResource::Abstract`, `Geometry::Interface`. Unreal Engine 5 has one root with state
    (`UMaterialInterface`), Unity one `Material` class.
  - The four ways out shown to the owner: one root (`Interface` + `Abstract`) with `AbstractSurface` below it, like
    the renderables; `Interface` kept and `AbstractSurface` removed, its content in `Abstract`; the three kept and
    the physical material alone moved up; the video memory mechanism as a member object instead of a base class
    (the owner's first form to the letter: side by side needs it, a diamond being out of reach without run-time type
    information). `Material::Interface` is named in 70 engine source files. None was chosen.
- **The two rules of the destructor are prose** (the header, this document): a class which overrides
  `releaseCreation()` and forgets `destroy()` in its destructor loses the override in silence; one which holds what
  its sets point to and defaults its destructor frees the sets after them. No tool sees either.
- **`destroy()` on a live material is not refused**: it is protected, and its `@pre` is prose too.
- **The device check judges the material's set alone**: a material can pass it and still be too much once the
  other sets of a pipeline are counted; the pipeline layout then refuses it, pass by pass (vulkan doc 28 § The sets
  of a pipeline together; item `material-sampler-budget-on-small-devices`). The abort at the 17th
  binding of a layout, which a standard material with 16 distinct textures reached, is corrected (2026-12-28,
  vulkan doc 28).
- **A `finishCreation()` which fails leaves the level's state in place** (the seat, the sets): only the level's own
  steps release on a stop.
- **The key `Specular` has two meanings, and the older one is half dead** (found 2026-12-28 by the proof files,
  the same before and after the definition): the roughness reads it as the older format's specular (a value, a
  colour with `Shininess`, a gloss map), then the KHR_materials_specular reader reads the SAME block and refuses
  anything but `"Type": "Value"`. A file whose `Specular` is a colour or a texture is therefore refused; only the
  value form loads, and its number is then both `1 - roughness` and the specular factor. No store file is refused
  for it (5 store files hold `Specular`, as a value beside a `Roughness`: the factor). Which meaning the key keeps is
  the owner's to decide.
- **Whether a SECOND level is worth it** for the materials which describe a surface (the standard one, the ones
  written in a file, the layered one) was left to be judged once this one stood: it is the study of the item
  `multi-layer-splat-material`, the owner's to decide.

## Unreal Engine 5 and Unity

Nothing of the runtime changes here: the pictures above are the proof. For orientation, from their public
documentation, not read again for this lot: Unreal keeps a material's values in a uniform buffer rebuilt on the render
thread after a change (the material render proxy and its cache of uniform expressions); Unity's SRP Batcher keeps a
`UnityPerMaterial` block per material in the video memory and uploads it only when the material changes. Ours is the
same idea with one region per frame in flight, which lets a frame already submitted keep the values it was recorded
with.

## Traps

- ⚠️ A material does not declare `create()`, `destroy()` or `updateVideoMemory()` any more: the first and the last
  are final, `destroy()` is the level's. What it
  needs around the mechanism goes into the points of extension, in the order of the table.
- ⚠️ **A flag bit nobody names may still be READ.** `flags()` goes whole into the keys of the programs
  (`Renderable::ProgramCacheKey::materialFlags`, the keys of the shader generators): "the program caches key on the
  descriptor layout and on these FLAG BITS" (the comment of `PostProcessReflectivityEnabled`). `UseTangentSpace` has one
  writer,
  `ShaderResource::parseRequirements()`, and no accessor since 2026-12-28; it is what separates two materials written
  in a file which differ by the `TangentSpace` requirement alone, a requirement which changes the generated code and
  adds no member to `SurfaceInput`, so that `codegenIdentity()` does not tell it. It was first listed as dead, from
  the compiler probe of the member functions, which cannot see such a read: before removing a flag, search `flags()`.
- ⚠️ The generated GLSL must not change with a move: the block's declaration (`getUniformBlock()`), its binding and the
  identifier of the layout are part of the pipeline cache's key.
- The trace tag of the creation is the class label (`classLabel()`), as before; the messages name "the material".
- ⚠️ **A public name changed is searched in every consumer first**, by the CLASS names as well as by the members':
  on the development machine one consumer beside the testbed builds standard materials through their public
  component setters and hands them over as `Material::Interface` (a first search, by member names alone, had missed
  it). No consumer named a member the two lots moved or removed (2026-12-28); that is not a proof for the consumers
  which are not on that machine.
