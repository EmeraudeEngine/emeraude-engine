# The family level of the materials: `Material::Abstract` (2026-12-28)

> The mechanism the level carries — the shared buffer, one region and one descriptor set per frame in flight, the lock of
> the values — is doc [05](05-5-material-ubo-system.md) § *Per-frame regions and the properties lock*. This document is
> the CLASS which carries it: what a material inherits, what it answers, how one is written.
> Open work: item `material-family-level-carries-the-gpu-plumbing` (the five classes are moved; what `Interface` still
> declares for nothing, the gate's `feature` profile and the other platforms remain).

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
files were not changed by the move. `Abstract` is ONE way to answer the contract, the usual one: a block in the shared
buffer, one descriptor set per frame in flight, the lock and the flush of the changed values. Every material class of the
engine is installed that way, so every one derives from the level.

Owner's decision (2026-12-28, asked again once three classes were moved): the two classes are **not merged**. Keeping
`Interface` apart is what lets an entirely custom material be written: a class installed in the video memory another way
derives from `Interface` and writes its own installation. It then answers by itself the questions of the contract which
suppose a block and a set per frame (`UBOIndex()`, `UBOAlignment()`, `UBOOffset()`, `descriptorSet(frameIndex)`,
`updateVideoMemory(frameIndex)`). A material installed the usual way derives from `Abstract`, never from `Interface`:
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

It makes these FINAL: `create()`, `destroy()`, `updateVideoMemory()`, `descriptorSetLayout()`, `descriptorSet()`,
`UBOIndex()`, `UBOAlignment()`, `UBOOffset()`. The block is at `Abstract::BlockBinding` (0) in every material's set.

What a concrete class reaches (protected): `propertiesAccess()` (the lock), `markVideoMemoryDirty()` (after a change),
`destroy()`.

## The creation and its points of extension

`Interface::onDependenciesLoaded()` calls `create()` once the dependencies are loaded, on a thread of the resource pool.
The level runs these steps in order; a step which fails stops the creation, traced with the class label:

| # | Step | Point of extension | Default |
|---|---|---|---|
| 1 | what the material must hold BEFORE its set exists (its textures on the device, its own objects) | `prepareCreation(renderer, stopToken)` | nothing, true |
| 2 | the seat in the shared buffer | `getSharedUniformBufferIdentifier()` (of `Interface`) | — (pure) |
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

- **The two rules of the destructor are prose** (the header, this document): a class which overrides
  `releaseCreation()` and forgets `destroy()` in its destructor loses the override in silence; one which holds what
  its sets point to and defaults its destructor frees the sets after them. No tool sees either.
- **`destroy()` on a live material is not refused**: it is protected, and its `@pre` is prose too.
- **A descriptor set layout holds 16 bindings, and the 17th aborts the application**: a standard material with 16
  distinct textures reaches it, as it did before the level (item `descriptor-set-layout-aborts-at-its-17th-binding`,
  found by reading, not run).
- **The level's `create()` forms a reference from `SharedUniformBuffer::uniformBufferObject()`**, null when the bank
  is out of range, for a parameter of `createDescriptorSet()` nothing reads: carried from the five classes, not
  reached with a granted seat; the parameter goes when the step leaves `Interface` (the item).

## Unreal Engine 5 and Unity

Nothing of the runtime changes here: the pictures above are the proof. For orientation, from their public
documentation, not read again for this lot: Unreal keeps a material's values in a uniform buffer rebuilt on the render
thread after a change (the material render proxy and its cache of uniform expressions); Unity's SRP Batcher keeps a
`UnityPerMaterial` block per material in the video memory and uploads it only when the material changes. Ours is the
same idea with one region per frame in flight, which lets a frame already submitted keep the values it was recorded
with.

## Traps

- ⚠️ A material does not declare `create()`, `destroy()` or `updateVideoMemory()` any more: they are final. What it
  needs around the mechanism goes into the points of extension, in the order of the table.
- ⚠️ `Interface` still declares `createElementInSharedBuffer()`, `createDescriptorSetLayout()` and
  `createDescriptorSet()` as pure virtuals, which the level answers and makes final; nothing outside a material's own
  creation ever called them. No class is outside the level any more (2026-12-28): they are the first names of the
  contract's clean-up, decided by the owner on 2026-12-28 (the item): the change which follows this one.
- ⚠️ The generated GLSL must not change with a move: the block's declaration (`getUniformBlock()`), its binding and the
  identifier of the layout are part of the pipeline cache's key.
- The trace tag of the creation is the class label (`classLabel()`), as before; the messages name "the material".
