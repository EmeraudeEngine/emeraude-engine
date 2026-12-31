---
id: multi-layer-splat-material
title: Multi-layer splat material — blend N texture sets under a mask, on large surfaces only
status: in-progress
priority: high
scope: Graphics/Material
opened: 2026-09-13
tags: [materials, terrain, saphir, shaders, owner-top-10]
---

# Multi-layer splat material — blend N texture sets under a mask, on large surfaces only

## Why

Authoring a dirt path inside grass on a ground surface. Before PBR this was one material with two
albedo textures and a mask. The reflex is now "it must be multi-pass"; it must not be, and the
analysis below says why and what the alternatives actually are.

**Mixing two materials means mixing BRDF PARAMETERS, not two radiances.** `mix(L(grass), L(dirt), m)`
differs from `L(mix(params))` as soon as roughness, metalness or the normal differ — and between
grass and packed dirt they all do. The legacy trick was exact only because the pipeline blended
diffuse colour alone, and `N·L` is linear. GGX and Fresnel are not, and a normal has a direction.

## Owner decisions (2026-09-13)

- **N layers addressed through a `sampler2DArray`** — chosen over N discrete samplers, bindless
  indices and an atlas.
- **Weights come from an RGBA mask texture** (4 weights). Vertex colours, procedural slope/height
  and height-blend were NOT retained for this round.
- **Scope: large surfaces only (ground / terrain).** This *revises* the earlier "every
  `StandardResource`" answer taken the same day. The feature must not tax the 28 parametric
  materials nor the glTF corpus — which settles the UBO question below towards a gated,
  conditional storage rather than a longer common block.
- **Nothing is to be coded yet.** This item records the analysis so a later session does not
  restart from the multi-pass reflex.

## Update (2026-12-27): a trial needs no engine code

The analysis below predates `Material::ShaderResource` (2026-12-24, `docs/subsystems/graphics/46-materials-written-in-a-file.md`).
A `surface()` written in a file can blend the PARAMETERS of several layers before the lighting, which is option O3, and a
terrain already takes such a material (checked on `terrain`, three OS, 0 `VUID-`, same topic § Verified). No splat was written yet.

- **Room**: 12 textures (`ShaderResource::MaxTextures`). At three per layer (albedo, normal, ORM): 4 layers without a mask, or
  3 layers and a mask. `WorldPosition` and `WorldNormal` give the altitude and the slope.
- **What the trial loses**:
  - the relief: a file material has no parallax and no `reliefDepth()`, so `TerrainResource` cancels the mesh-shading detail
    window;
  - the rays: one record per material, so a traced reflection shows one layer everywhere;
  - more than 4 layers: that needs the texture arrays below.

**The owner's answer (2026-12-27)**: "J'aimerais garder le relief, mais si c'est pour l'essai, on peut s'en passer. On trouvera une
astuce." So the trial may go without a relief; the engine version must have one.

**The weights of the trial (owner, 2026-12-27)**: "c'est bien comme premier test la découpe". The slope and the altitude, computed
in `surface()`: sand near the water, grass on gentle slopes, dirt in between, rock on steep slopes. No painted mask in the trial.
For the engine version the decision of 2026-09-13 (a painted RGBA mask alone) is to be asked again once the image is judged;
proposed: the computed weights as the base, an optional painted mask on top for the paths.

**The two steps**
1. The trial on `terrain`: grass, dirt, rock and sand. The owner judges the image; the cost of `ScenePass` is measured against the
   single material, same pose, pinned exposure, Release.
2. The engine version, once the image is accepted: the texture arrays, the mask, the relief and the ray-tracing answer
   (§ What remains).

**A lead for the relief, to be studied**: one height for the ground, the blend of the layers' heights under the same weights as the
colours, given to the detail window through `Material::Interface::generateSurfaceDisplacementCode()`. The mesh stage and the
fragment stage must compute the SAME weights, or the relief of the rock would stand under the picture of the grass. The same height
also drives the height-blend (§ Not retained this round).

**References to equal**: Unreal's landscape layers, painted or computed, cached in a runtime virtual texture; Unity HDRP's terrain,
8 layers. Four layers without a relief stay below both: the trial does not close this item.

**Against the visible repetition**, useful on every layer: a large-scale variation of the tint and of the roughness, and hex-tiling
(M. Mikkelsen, "Practical Real-Time Hex-Tiling", JCGT 2022), at the price of more fetches.

## Update (2026-12-28): the engine version directly, with a mask and uniform layers

Owner decisions of the day. They replace the two steps of 2026-12-27; the section above stays as the record of what a
file material can and cannot do.

- **No trial.** Asked between a short trial first, the engine version directly, and a trial without a mask: "Version moteur
  directement". The design is arbitrated before any code.
- **Not four layers.** Owner: "Pourquoi est-ce qu'on est limité à 4 couches ?" Four was the limit of the trial's vehicle (12
  textures per file material at three per layer, four weights in one RGBA mask), not of the engine version, which states its
  own bound and the reason of it.
- **A mask.** Owner: "J'aimerais aussi qu'on pense à une logique de masque, pour ne pas dépendre uniquement de la hauteur."
  - The logic kept is the HYBRID one: the computed rule (slope, altitude) is the base everywhere, sharp per pixel; the mask
    corrects it locally and carries its own authority (0: the rule decides, 1: the mask decides). An empty mask is the rule alone.
  - Not kept: the mask deciding everywhere (Unity's control map, Unreal's weightmaps; at 4 m per texel the edge between rock and
    grass loses the sharpness of the rule), and a mask of fields the rule reads (humidity, deposit).
  - What the first mask carries, the three of them: zones painted by hand; the drainage derived from the relief (flow
    accumulation: the talwegs and the gullies); the forest floor, from the woodland field of the `terrain` demo, which needs a
    texture given to the material from code.
  - ⚠️ The terrain of `terrain` is 16 384 m wide: 4096² is 4 m per texel and 85 MiB in RGBA8 with its mips, 8192² is 341 MiB.
    One mask over the whole terrain carries zones, not a path 2 m wide. Unreal paints one weightmap per landscape component and
    Unity one control map per terrain tile: equalling them takes a mask per tile.
  - A CPU can read a mask (physical material, footsteps, where a tree stands); it cannot read a rule written in a shader.
- **Uniform layers.** Owner: "il faut pour simplifier le shader, que chaque matériau soit compatible dans la multicouche. Si un
  composant n'est pas disponible sous forme de texture, il doit y avoir un fallback neutre en valeur."
- **The rule above the tree line**: the alpine level. The grass gives way to the dirt, then to the rock, on gentle slopes too:
  bare summits. Not kept: the slope alone at every altitude.
- **The four layers of `terrain`**, chosen on a contact sheet of the store: `Grounds/Grass001`, `Grounds/Mud001`,
  `Rocks/Rocks020`, `Grounds/Sand002`. ⚠️ Only `Sand002` has a roughness and an occlusion map; `Grass001` has a 512 px normal map.
- **The demo**: an opt-in `ground=layers` was chosen for the trial, because a file material loses the relief. To be asked again
  for the engine version.

### The architecture (owner, 2026-12-28, first round)

- **The rule runs in the shader, with a C++ twin.** The rule is declarative data (bands of slope and of altitude per layer),
  evaluated per pixel by the generated GLSL and by one C++ function for the CPU (physics, planting, a bake). Not kept: a weight
  texture baked at the load (4 m per texel on 16 km, re-baked at each tuning), and a weight clipmap computed on the GPU (80 MiB
  per four layers).
  - ⚠️ The slope a pixel reads is NOT sharp at every distance: `hfPixelNormalAt()` takes the normal of the clip level of the
    pixel's footprint, a tent-filtered mean (`Saphir/Generator/HeightfieldSurfaceHelper.cpp`). On a rough relief the edge of a
    layer moves with the camera's distance. Unreal's auto-materials do the same. Known gap, to be measured on
    `terrain relief=diamond-square`; the sharpness of an edge comes from the height-blend of the layers, not from the rule.
  - The two writings of the rule are kept in agreement by a measured comparison: the weights drawn as colours from above against
    the picture the C++ twin computes.
- **The masks belong to the terrain, the layers and the rule to the material.** One material serves several terrains; a mask is
  painted over ONE relief. The terrain's own descriptor set has a free binding (3, `HeightfieldSurface`), already seen by the
  vertex, fragment and mesh stages; the terrain knows its size, and the CPU reads the weights there. Unreal's weightmaps belong
  to the landscape and Unity's control maps to the `TerrainData`. ⚠️ The layout of that set is ONE shared object: every terrain
  then writes the binding, a neutral 1×1 mask when it has none.
- **A layer names a material of the store** (`Grounds/Mud001`). The reading of a material's JSON (a component is a texture, a
  value or nothing) leaves `StandardResource` for a level both classes use: one parser, no GPU texture created twice. Not kept:
  the images named again in the layered file; the whole `StandardResource` loaded as a dependency (about 16 MiB of VRAM lost
  per layer at 2048²). ⚠️ A refactoring of a class every material depends on: proven by the standard / file comparison of
  `docs/subsystems/graphics/46-materials-written-in-a-file.md` § Verified.
- **Sixteen layers at most.** The cost per pixel does not follow the count: the weights (rule and masks) are known before any
  texture is read, and only the layers whose weight is not zero are read (`textureGrad()`, the gradients taken before the
  branch). What a layer costs is VRAM: 16 MiB at 2048² with its mips, 4 MiB at 1024². Unity HDRP stops at 8.

### The architecture (owner, 2026-12-28, second round)

- **A family level first, the five classes migrated.** The five classes under `Material::Interface` each copy the same GPU
  plumbing (the element of a shared uniform buffer, one region and one descriptor set per frame in flight, the dirty regions and
  the flush): between `BeamResource` and `PathResource`, 12 lines of 166 differ; `createElementInSharedBuffer()` is the same in
  `StandardResource` and `ShaderResource` but for its message. A level under `Material::Interface` carries it once. It is the
  FIRST lot, before anything layered (DONE on 2026-12-28, graphics doc `61-the-family-level-of-the-materials.md`): the five classes
  migrate one by one, `StandardResource` last, each proven by a compared capture; `Material::LayeredResource` (the proposed name)
  is then written on it. Not kept: the level proven on two classes only; a sixth final class copying the plumbing; a mode of
  `StandardResource` (the flag 23 of September: one component per type, fixed GLSL names, a block of 152 floats — the generator
  of an 8400-line class would be doubled).
  State on 2026-12-28: the level stands (`Material::Abstract`, graphics doc `61-the-family-level-of-the-materials.md`)
  and `Material::Interface` keeps only what is called through it.
- **The common level of description takes the eight surface accessors of `Interface`** (owner, 2026-12-28:
  "Attendre le niveau de description"): `usingTexture()`, the three of the primary and the three of the secondary
  texture coordinates and `usingVertexColors()` are read inside `Graphics/Material/` only (`StandardResource.cpp`, the
  two checks of `Material/Helpers.cpp`, called by the standard and the file materials). They describe a surface, not an
  installation: they stay in `Interface` until this level exists, then move to it (doc 61 § What `Interface` keeps).
  **Done 2026-12-28** (lot 1 of the surface level): six moved to `Material::AbstractSurface`, the two dead ones removed
  (doc 61 § The surface level).
  The same level re-examines the flag `UseTangentSpace` (owner, 2026-12-28: kept for now): whether the requirements of
  a file material enter `codegenIdentity()` and the flag goes (doc 61 § Traps).
- **The rules stack in order.** Layer 0 is the ground; each following layer covers the ones below where its rule says so, like
  sheets. The weights sum to 1 by construction and tuning a layer leaves the share between the ones below untouched; the order
  of the file counts. Unreal's alpha blend of landscape layers. Not kept: normalised weights (Unreal's weight blend, Unity's
  control maps), where tuning one rule changes every share. The painted masks replace the rule where they are painted, whatever
  the order: `weight = rule × (1 − authority) + mask`, the authority being the sum of the masks.
- **The whole relief chain.** The heights of the layers are blended with the same weights in the mesh stage and in the parallax,
  the transitions sharpened by the heights (Unreal's height blend, Unity's height-based blend). The weights are computed ONCE,
  before the march, from the position that is not displaced; `reliefDepth()` answers the deepest layer (it sizes the band and
  lowers the ray-tracing proxy). The march reads one height per ACTIVE layer and per step: today's cost where one layer is
  alone, two to three times in the transitions — to be measured on the 8 GB card. Not kept: geometry then normal maps only
  (below what the terrain shows today); the parallax of the heaviest layer only (the offset jumps where the dominance flips).
  ⚠️ The mesh stage reads the normal of level 0 and the fragment the level of its footprint: inside the detail window both are
  level 0, to be checked by a measurement.
- **The rays: the detail for the reflections, the means for the diffuse.** A hit evaluates the same rule and the same masks. The
  reflections (RTR) read the textures of the active layers; the global illumination and the probes blend the MEAN colour of each
  layer, without any texture read (cheaper than today's single read). It needs a table of the layers for the rays and one 2D view
  per layer in the bindless table (48 slots of 4096 at worst, as `AnimatedTexture2D` does per frame). Lumen's split: the
  low-resolution surface cache by default, the whole material at the hit for the reflections ("hit lighting"). Not kept: the
  means everywhere (a flat colour per zone in a sharp reflection of the terrain); the detail everywhere.
- **The references, as read on 2026-12-28.** Unity HDRP: eight Terrain Layers at most; the height-based blend draws the layer of
  the highest height and reads the blue channel of the mask map; the Terrain master stack supports neither ray tracing nor path
  tracing (<https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@12.1/manual/Terrain-Lit-Shader.html>,
  <https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@17.5/manual/terrain-master-stack-reference.html>).
  NOT verified: a tessellation or a parallax on Unity's terrain (none found in its documentation), the Nanite displacement of
  Unreal's landscape.

### The architecture (owner, 2026-12-28, third round: an open system)

Owner, 2026-12-28: "J'aimerais que ce système soit le plus flexible possible. Je voudrais d'ailleurs savoir s'il sera possible de
gérer le mouillage du sable en bordure de mer."

- **The rule of a layer is a list of typed terms**, taken from a catalogue of the engine: the slope, the altitude, the height
  above the water, a noise, a mask. Each term exists once in GLSL and once in C++, so the CPU always reads the weights the
  picture shows. A new need (a curvature, an exposure to the wind) is a term added to the engine. More closed than Unreal's
  material graph, more open than Unity's control maps. Not kept: a GLSL function written by the author per layer (the freedom
  of Unreal's graph, but the CPU cannot evaluate it); the catalogue plus an optional GLSL function (the weights of the physics
  and of the picture could then differ).
- **A stage of modifiers after the blend, before the lighting**, driven by the same terms. The first one is the WETNESS: a wet
  sand is the same sand, darker and smoother (Ångström's model; H. W. Jensen, J. Legakis, J. Dorsey, "Rendering of Wet
  Materials", Eurographics Workshop on Rendering 1999), so it is not a layer — a layer would need a second set of textures and
  would wet the sand only. It lowers the albedo and the roughness of whatever the layers gave, without a texture.
- **The wetness is designed in now and delivered right after the layers**, as its own item
  (`wetness-modifier-of-the-layered-material`): the stage of modifiers and the term "height above the water" are part of this
  work, so that nothing is rebuilt. Not kept: the wet band in the first delivery; a plain "wet sand" layer placed by the
  altitude (a fixed line, the sand only, the shader reworked the day the rain comes).
- What "open" means here, as proposed to the owner with the two decisions above: a layer is any material of the store with its
  own adjustments (repeat, tint, roughness, relief), and two layers may share the same textures (a variant costs no VRAM); the
  masks come from a file or from code; the material works on any surface, the masks where the renderable has some; every value
  is tuned live from the console.

### The layered material, first round of its design (owner, 2026-12-28)

The description level is published (`Material::SurfaceDefinition`, engine `fffd2f70`, three OS). Asked whether the
setters lot comes first: no, the layered material does not need it to read its layers. Four answers:

- **"Structure générée, valeurs en bloc"**: the GLSL is generated per material — the count of layers and the terms of
  each rule are code, without a loop or a branch nobody needs; every VALUE (the bands, the repeat, the tint) is in the
  uniform block and tuned live. Adding a layer or a term compiles the program again. Unreal's compiled material. Not
  kept: one interpreted program for every layered material (Unity's TerrainLit: a fixed shader of 8 layers; dynamic
  loops in every pixel of the ground).
- **"UV d'abord, triplanaire par couche ensuite"**: the first picture reads a layer with the mesh coordinates and a
  repeat of its own; the layer's `Projection` key was to be in the format from the start (it came with the triplanar lot itself, 2026-12-29), and the triplanar reading (three
  fetches, no stretch on a cliff) is a following sub-lot, for the layers which ask for it. Unity HDRP's LayeredLit has
  a triplanar per layer, its TerrainLit none; Unreal does it by hand in the graph.
- **"Déclarée par le matériau, 1024 par défaut"**: the file of the layered material gives ONE size for the slices
  (512, 1024, 2048); every layer is resampled to it. About 4 MiB per layer for the three arrays with their mips at
  1024, 16 MiB at 2048. Not kept: the largest texture found (one 4096 image would take sixteen layers to 1 GiB without
  the file saying so); one size per array.
- **"Bandes multipliées"**: a term is a softened band — a quantity (the slope in degrees, the altitude in metres,
  later the height above the water, a noise, a mask), an interval and a feather at each end; the weight of a layer is
  the PRODUCT of its terms. An "or" is two layers of the same material, which share their slices. Not kept: an
  operator per term (the order of the terms would count).

Second round, the same day, four answers:

- **"Trois tableaux, hauteur en alpha des données + correctif"**: the albedo (BC7 sRGB), the normals (BC5, X and Y),
  the data (BC7 linear: occlusion, roughness, metalness, the height in the alpha) — the layout of the standard
  material's packed data texture, hence the same brick (`PackRecipe`). The latent defect of the alpha (below, § Read in
  the code: the mip chain of a BC7 image treats its alpha as an opacity) is corrected IN this work: the meaning of the
  alpha is stated by the texture's usage, not guessed from the block format. Unity HDRP's mask map. Not kept: a
  fourth array for the height alone (BC4).
- **"Pente + altitude, fondu par les hauteurs"**: the first picture the owner judges on `terrain` shows the four
  layers placed by the slope and the altitude, the alpine level included, the transitions sharpened by the layers'
  heights. No mask, no noise, no relief (neither parallax nor geometry), no ray: the ground is flatter than today's
  until the relief chain is delivered. Not kept: the noise term in the first picture; a linear fade alone.
- **"Opt-in 'ground=layers', défaut inchangé"**: `terrain` keeps its single material and its relief by default;
  `ground=layers` loads the layered one. It becomes the default when it equals today's relief, on the owner's decision.
  **Decided on 2026-12-29** ("oui c'est mieux pour la valeur par défaut", after the owner launched the demo and
  did not see the layers): `ground=layers` is the testbed's default, before the relief chain; `ground=mud` gives
  the former ground. Every "default ground" of a run file written before that date is `ground=mud`.
- **"Material::LayeredResource"**: the name of the class; container identifier `MaterialLayeredResource`.

The lots, in order, each proven alone: (1) the alpha's meaning by usage; (2) the guard of a block larger than a frame
region of a shared uniform buffer; (3) a non-animated array texture built from slices; (4) `Material::LayeredResource`
(format, layers read through `SurfaceDefinition`, the block, the generated GLSL: the rule, the stack, the height
blend); (5) the C++ twin of the rule and its measured agreement with the picture; (6) `terrain` `ground=layers`.

State on 2026-12-29: lots 1 and 2 are published (engine `dc04782f`). Lot 3, owner's choice of 2026-12-29 between three
forms: **"Nouvelle classe + code partagé"**: `TextureResource::Texture2DArray`, built from a list of slices; what makes
the array image (each slice through the texture cache, the upload) leaves `AnimatedTexture2D` for a function both
classes call, and the animated textures are proven again by pictures. Not taken: `AnimatedTexture2D` fed by a
`MovieResource` of layers as it is (the same GPU object, names that lie), and `Texture2DArray` as a level
`AnimatedTexture2D` would inherit (a concrete base class).

Lot 3 written and proven on Linux on 2026-12-29 (graphics doc `62-array-textures.md`, run
`2026-12-29-rtx-3070-ti-array-image-shared-by-two-textures`): `TextureResource::ArrayImage` (the shared functions),
`AnimatedTexture2D` on it (same cache files to the byte, same pictures), `TextureResource::Texture2DArray` created and
refused by a temporary probe. Left to lot 4, its first reader: a shader which SAMPLES one. Its defaults, stated to the
owner: the slices stay in memory (48 MiB for three arrays of four 1024² layers), it resizes nothing, it is not in the
ray tracing's bindless table.

Lot 4, two answers of the owner (2026-12-29):

- **"Fonctions partagées"**: `Material::LayeredResource` fills the same `Surface` structure as a file material, and
  what takes a `Surface` to the lighting (the structure, the bounds of its values, the declarations to the light
  generator, the environment reflection, what is asked of the vertex stage: about 250 lines of `ShaderResource`) leaves
  `ShaderResource` for functions both classes call, as `ArrayImage` did in lot 3. `ShaderResource` is touched: the file
  materials are proven again by pictures before and after. Unreal has one material compiler, Unity HDRP's LayeredLit
  and Lit share their includes. Not kept: a second writing of it inside `LayeredResource` (two writings of one
  contract); a `LayeredResource` which generates a text for an inner `ShaderResource` (12 2D textures and 32 named
  values at most, no array texture: widened for a use which is not its own).
- **"A — Termes typés explicites"**: a term of a rule is an object with its `Type` and named bounds. The file lives in
  the `Materials` store and is known by its `Layers` key (as a file material by its `Source` key):

  ```json
  {
  	"SliceSize": 1024,
  	"Layers": [
  		{ "Material": "Grounds/Sand002", "Repeat": 4.0 },
  		{ "Material": "Grounds/Grass001", "Repeat": 6.0,
  			"Rule": [
  				{ "Type": "Slope", "Min": 0, "Max": 28, "FeatherMin": 0, "FeatherMax": 8 },
  				{ "Type": "Altitude", "Min": 3, "Max": 900, "FeatherMin": 2, "FeatherMax": 150 }
  			] }
  	]
  }
  ```

  The values above are an illustration, not a tuning. Several terms of one type are allowed in a layer; a new term
  (a noise, a mask, the height above the water) adds a `Type`. Not kept: one key per type (`"Slope": [0, 28]`,
  `"SlopeFeather": [0, 8]`: one term of each type per layer, each new term its own writing); positional arrays
  (`["Slope", 0, 28, 0, 8]`).

Lot 4, first step, written and proven on Linux on 2026-12-29 (graphics doc
`61-the-family-level-of-the-materials.md` § From a surface function to the lighting, run
`2026-12-29-rtx-3070-ti-surface-program-shared-functions`): the passage is `Material::SurfaceProgram`, six free
functions and a `Description`; `ShaderResource` calls them and writes the same GLSL as before (450 shader binaries of
a scene with six file materials, same names and same bytes; pictures inside the noise).

Lot 4, second step, and the first picture, written and proven on Linux on 2026-12-29 (graphics doc
`63-layered-materials.md`, run `2026-12-29-rtx-3070-ti-layered-material-first-picture`): `Material::LayeredResource`
reads the file above, composes three array textures from the images of its layers' standard materials, and generates
a `surface()` on `Material::SurfaceProgram`. The testbed's `terrain` demo draws it with `ground=layers` (sand at the
shore, grass, earth on the slopes, rock on the cliffs and the summits). Stated to the owner, not asked:

- one key more than the agreed example, `BlendDepth` (0.01 to 1, 0.2 by default): how sharp the height blend is;
- `SliceSize` accepts 512, 1024 and 2048; `Repeat` is one number; a `Rule` on layer 0 is ignored with a warning;
- an image which has not the slice size is resized (reduced by the mip filter, enlarged by a Catmull-Rom); only a
  STANDARD material is a layer; the physical material is layer 0's;
- a scene definition names one as a ground material of `"Type": "Layered"` (written, not run);
- the terrain demo's rock lies in two places, so it is written as two layers (one slice duplicated).

Published on 2026-12-29 (engine `develop@1b126fa3`, the testbed and its data the same day); verified on macOS (run
`2026-12-29-apple-m6-layered-material-validation`: builds, gate, 0 validation error, block-compressed arrays) and
on Windows, on an NVIDIA and an Intel device (run `2026-12-29-multi-layered-material-validation-on-windows`).

**The noise and the far scale** (owner, 2026-12-29: "Go pour le terme bruit"; "Les deux" for what the noise does in
a rule, "Deux échelles + variation large" against the repetition), written and proven on Linux the same day
(graphics doc 63 § The noise, § The far scale and the variation; run
`2026-12-29-rtx-3070-ti-layered-material-noise-and-far-scale`):

- a `Slope` or `Altitude` term takes a `"Noise": { "Amplitude", "Scale", "Octaves", "Seed" }` which moves what it
  measures; a term of `"Type": "Noise"` is a band over the field itself; `"Variation"` tints the whole stack;
- a layer takes a `"FarRepeat"`, drawn where its tiles are under `"FarTileSize"` of the height of the view;
- `Material::SurfaceProgram` gives the size of the view to a surface function (`ViewSize`, open to the materials
  written in GLSL too: graphics doc 46).

Stated to the owner, not asked: the noise is a value noise over an integer hash (computable in C++ bit for bit),
read on the world's X and Z, band-limited by the pixel's footprint; two noises of the same three numbers are one
field, 8 fields at most per material; the far scale is chosen in the picture (the narrow side of the pixel against
the height of the view), not by the distance to the camera; the variation is one for the stack; the terrain demo's
file now has the earth as its ground and the sand as a layer (with the sand as the ground it showed inland wherever
two layers fade into each other).

**The rules asked in C++ (2026-12-29, the same day; owner: "On continue dans l'ordre", then "Masques + poids sans
textures", "Classe de valeur à part", "Commande + forêt du terrain").** The rule, its noises and the blend left
`LayeredResource` for a value class, `Material::LayerRules` (no GPU object), in which each piece is written twice
side by side: the GLSL of the fragment program and the C++ which answers for a point (`weights()`: the mask of each
layer, the shares of the stack with neutral heights, the dominant layer). The move changed no generated text (the
same shader sources by their hashes). A typed console command, `getLayeredMaterialLayersAt()`, asks it; the
testbed's terrain plants its forest with it under `ground=layers`. Measured agreement with the picture on a sphere
of flat-colour layers: 99.8 % of 17 454 points in the two lit views, every disagreement one pixel away from the
border. Graphics doc 63 § The rules asked in C++ and § Proof; run
`docs/rundb/2026-12-29-rtx-3070-ti-layered-material-rules-in-cpp.md`. The noise lot was verified the same day on
macOS and on Windows (two more run files, doc 63 § Cost).

**The rules in C++ verified on the other devices (2026-12-29)**: `b2469f5d` on macOS (Apple M6) and on Windows
(RTX 3500 Ada): the same forest to the tree and the same eight console answers as on Linux, 0 validation error
(`docs/rundb/2026-12-29-apple-m6-layered-material-rules-in-cpp-validation.md`,
`docs/rundb/2026-12-29-rtx-3500-ada-layered-material-rules-in-cpp-validation.md`; doc 63 § Known gaps).

**The painted masks (2026-12-29; owner: "On continue dans l'ordre", then "Clipmap aligné, 4 m", "Clé de couche
"Mask": 0 à 3", "Image du store, pinceau plus tard").** A terrain carries four 8-bit masks
(`Geometry::HeightfieldMasks`), stored on the GPU as a clipmap on the levels of its heights (binding 3 of the
heightfield set, 5 MiB whatever the terrain; `CDLODTerrainParameters::maskCells` is its fineness). A layer names the
mask which paints it (`"Mask": 0` to `3`); the generated program first lays the layers by their rules, then every
painted layer over the whole of it, its border shaped by the heights. The testbed's terrain paints the floor of its
forest under every tree and takes an image for the zones painted by hand. Graphics docs 64 (the masks) and 63
§ The painted masks (the layers); run `docs/rundb/2026-12-29-rtx-3070-ti-heightfield-masks.md`.

Stated to the owner, not asked: the formula first written from the decision (`rule × (1 − authority) + mask`) let
the GROUND show in the fade of a painted border (the rule lowered before the paint had covered it: a ring of earth
around every painted patch, seen on the first picture); the paint is laid OVER the finished stack instead, which
keeps the decision's meaning (where painted, the mask replaces the rule) without the ring. Two masks at one place:
the upper layer of the stack covers the other, no normalization. A painted layer without a rule lies only where it
is painted. A mask paints one layer. No `Mask` term in a rule (the owner's choice of the key).

**The drainage (2026-12-29; owner: "Flux multiple, exposant réglable", "Lits de gravier (ruisseau à sec)", "Deux
classes : DepressionFill + FlowAccumulation").** The third source of a mask is computed, not painted: the
foundation fills the closed depressions of a grid of heights and follows one unit of rain per cell down it, shared
between the lower neighbours by their slope raised to an exponent (emeraude-base source-tree doc
`42-algorithms-relief-drainage.md`, 20 unit tests). The testbed's terrain samples its relief every 8 m, gives the
sea as the outlet, and writes the drained area of each point (from 1 to 30 hectares, on a logarithmic scale) into
mask 3, which paints a seventh layer of gravel: dry stream beds which follow the talwegs down to the shore. The
engine changed nothing for it (doc 64 § The CPU object). Neither Unreal Engine 5 nor Unity computes such a mask in
the engine: both import it from a terrain tool (World Machine, Gaea, Houdini) as a weightmap; computed at load, ours
follows a relief which changes. Below both on one point: those tools erode the relief with the flow, ours only
paints it. Known gap, in the foundation's doc: straight beds across a filled depression. The values (exponent 4,
1 to 30 ha, the gravel) are first proposals shown to the owner on pictures.

**Left in this item, in the order proposed** (each one a lot with its own proof; the owner ranks them):

1. what is left of the masks (the DRAINAGE computed from the relief, the owner's third source, is delivered: the
   paragraph above this list). **The BRUSH is delivered on Linux (2026-12-31)**: the masks are held in tiles
   shared by pointer, `paintGroundMask()` paints one in place and uploads the texels it changed (172 bytes for a dab
   where a whole set is 5 MiB), `getGroundLevel()` answers the masks and the layers at a place, the testbed saves
   and loads a set (doc 64 § The brush, run `2026-12-31-rtx-3070-ti-ground-mask-brush`). Verified the same day on
   macOS and on Windows, the same numbers to the digit (runs `2026-12-31-apple-m6-ground-mask-brush-validation`,
   `2026-12-31-rtx-3500-ada-ground-mask-brush-validation`). **Left**: the tool it is not yet (doc 64 § Known gaps: one round
   shape, no undo, no stroke through points, its time not measured); what is planted by the masks does not follow a
   stroke (decided, next: the paragraph below).
   **The FINER MASKS are delivered on Linux (2026-12-31)**: the masks have levels of their own around the camera,
   finer than the heights' clip levels (`CDLODTerrainParameters::maskFineLevels`; 2 m then 1 m on the testbed's
   terrain, 1 MiB of video memory a level), held on the processor only where a stroke passed; a terrain without
   fine levels is what it was to the pixel, a path of 2 m is drawn, read back, saved and loaded (doc 64 § The
   finer masks, run `2026-12-31-rtx-3070-ti-finer-heightfield-masks`). **Verified on macOS and on Windows the same day** (every number equal, the saved set to
   the byte; doc 64). **Left**: the rays over a fine path (not isolated by a picture); a fine level is read point by point for the
   clipmap (21 ms once at a jump: doc 64 § Known gaps); fine tiles are never dropped.
   **Owner, 2026-12-31, three answers for the FINER MASKS and what is planted** (after the live tuning):
   "Niveaux propres près caméra" — the clipmap of the masks gets levels of its own, finer than the heights': 1 m
   then 2 m around the camera (the target is 1 m, the fineness of the heights: a default Unreal Engine 5
   landscape), 4 m beyond as today; about 1 MiB of video memory a level, whatever the size of the terrain (UE5:
   weight maps at the heights' resolution, their mips streamed by component, equal near the camera for less
   memory; Unity: one alpha map of 4096 a side for the whole terrain, 4 m on 16 km, below). Not kept: the whole
   terrain at 1 m (80 MiB for the default levels), and 4 m masks whose edge a noise breaks (no fine path can be
   painted; it stays a possible complement). "Tuiles fines où l'on peint" — on the CPU a fine tile exists only
   where something was painted fine, elsewhere a fine level reads the coarser one between its points: a mask
   computed over the whole map (the drainage) stays written at 4 m, a path painted at 1 m costs 16 KiB per square
   of 64 m. The contract of a tile which does not exist changes from "zeros" to "what the coarser level holds".
   Not kept: two sets of masks (a coarse computed one and a fine painted one: one more read a pixel), and the
   present store at 1 m (1 GiB for a mask over the whole map). "Le terrain notifie, l'appli replante" — the terrain
   tells its observers the rectangle a stroke changed, and the application plants again there (UE5: the grass
   types of a landscape are built again by component when a weight map changes, equal; Unity: trees and details
   do not follow the alpha map). Not kept now: a scattering system owned by the engine (an item of its own).
   **Owner, 2026-12-31, three answers for WHAT IS PLANTED** (after the finer masks, before any code): "La ressource
   terrain" — `Renderable::TerrainResource`, observable as every resource, emits the notification with the painted
   rectangle and the mask, after its locks are released, on the thread which paints (Unity:
   `TerrainCallbacks.textureChanged`, equal; UE5: the landscape components marked dirty, equal; not kept: the scene
   relaying it for every kind of ground). "Enlève et replante" — the testbed's forest plants its touched cells
   again, whole: a tree leaves under a painted path and comes back when the path is erased; it needs a seed PER
   CELL, where the forest draws ONE sequence over the whole map today, so the forest of the whole map changes once
   (other trees at the same seed, the same density); not kept: removing only (below UE5, whose grass appears where
   one paints). "Le pinceau commande" — where the forest floor is painted BY HAND (the mask the forest also writes
   under each tree), trees grow even outside the woods the noise draws, at the density of a wood; where another
   layer is painted over it, none (UE5: the density of the grass follows the weight of the painted layer, equal;
   not kept: the noise alone deciding where a wood may be). **Delivered on Linux the same day** (doc 64 § What the
   observers are told; run `2026-12-31-rtx-3070-ti-terrain-masks-notifications`; the testbed's side in its builtin
   doc 09 § The forest follows the brush): the terrain resource tells each stroke and each replacement with the
   revision of its masks, paints a batch of strokes as one change, and the testbed's forest plants its touched cells
   again on the logic thread. Defaults of the session, stated with the delivery: only a tree which APPEARS writes
   its disc of forest floor (the brush has the last word under a tree which stays); the forest judges its trees on
   the masks as PAINTED, kept beside the terrain's, and a saved set holds those. **Verified on macOS and on Windows
   the same day** (the same counts to the unit; doc 64, the testbed's two run files). The owner kept the revisions as
   they are ("Oui", asked with the other way named). **Left**: the cost per cell on a machine at rest.
   **Owner, 2026-12-31, three answers** (the lot which follows the parallax): "Le pinceau d'abord" (before the live
   tuning and before the finer masks); "Tuiles, copie à l'écriture" (the masks become tiles shared by pointer, a
   stroke replaces only the tiles it touches, the readers keep their view without a long lock, the tiles never
   painted share one empty tile: the same structure is the sparse store of the finer masks; close to the landscape
   components of Unreal Engine 5, where Unity's `SetAlphamaps` edits one whole map in place; not kept: the present
   object edited in place under a readers-writer lock, and a brush drawn on the GPU, which leaves the CPU copy
   behind); "Export par le moteur, fichier par l'application" (the engine gives a mask as a grey image and reads it
   back, the application decides the file: no path is chosen by the engine). **Three more, the commands** (owner,
   2026-12-31): "Une commande, vers une valeur" (`paintGroundMask(mask, value, radius, x, z, toX, toZ, hardness =
   0.5, opacity = 1)`: a dab or a straight stroke which pulls the mask toward `value`, as Unity's brush with its
   opacity and target strength; not kept: two commands which add and remove as the landscape paint tool of Unreal
   Engine 5, a stroke given as a list of points); "Étendre getGroundLevel" (it gains `normal`, `masks` and
   `layers`, no second command); "Stage, un PNG gris par masque" (the testbed's `Stage.saveGroundMasks(name)` and
   `Stage.loadGroundMasks(name)`, one grey PNG per mask which is not empty under the user's data folder; not
   kept: one RGBA image, whose fourth mask would be its alpha);
2. what is left of the triplanar per layer, delivered and proven on Linux on 2026-12-29 (doc 63 § The
   triplanar layers; owner: "Triplanaire, projections nulles sautées", "Repère tangent donné au matériau",
   "`TileMetres` et `FarTileMetres`", "Textures seulement, bruit ensuite"): (verified on macOS and
   on Windows; the owner saw it on the screen and kept the plane offset, 0.45: "non c'est beau !"; its cost is
   measured, doc 63 § Cost) a choice between the planes by the height of the texels instead of an average, if the softness
   the macOS run measured on a diagonal face is to go (doc 63 § Known gaps: to be proposed). The rule NOISE on a wall is delivered
   (2026-12-30, owner: "Clé par bruit, plan par défaut"; doc 63 § The noise, § Proof): a noise written
   `"Volume": true` is read over the three coordinates of the world; proven on a sphere against its C++ twin,
   Linux only; the testbed's terrain stays on the plane (owner, on the pictures and the cost: a heightfield has no
   vertical face, nothing was gained there);
3. the rays: delivered on 2026-12-30 (owner: "Les rayons voient les couches", "Table de tableaux sans liaison",
   "Tout d'un bloc"; doc 63 § What the rays see, § Proof, § Cost): a hit lays the same stack (rule, painted masks,
   wetness), the reflections read the slices at the cone's footprint, the diffuse bounce and the probes take the
   mean of each layer; proven on Linux (the rule in a mirror against the C++ twin, the masks, the wetness, the
   bounce), frame rate within the noise. The layers' normal maps at a hit followed the same day (owner: "Normales
   dans les reflets"; doc 63 § What the rays see, The normal maps at a hit). What is left: the hit height of a terrain's proxy against the wetness border; macOS (the
   sixth entry of the table of textures on MoltenVK) and Windows;
4. the wetness modifier after the blend (the wet sand at the shore): delivered, the fixed band then the band and
   the sheet which follow the waves (2026-12-29, doc 63 § The wetness, Linux only); what is left is in its own
   item, `wetness-modifier-of-the-layered-material`;
5. the relief chain from the blended height. The DISPLACEMENT is delivered (2026-12-30, owner: "Mêmes parts que la
   couleur", "Du matériau, clé pour corriger", "Mesh shader d'abord"; doc 63 § The relief as geometry, § Proof,
   § Cost): each layer digs a mesh-shading surface by its own depth, mixed by the shares of the picture; Linux
   only at first, verified on macOS (the flat fallback, unchanged) and on Windows the same day (run
   `2026-12-30-multi-layered-relief-as-geometry-on-macos-and-windows`). The PARALLAX is delivered too (2026-12-30,
   the owner's "whole relief chain" of 2026-12-28; doc 63 § The parallax of the layers): one march over the relief
   mixed by the shares of the picture, the masks computed once, triplanar layers included; it takes what the
   geometry hands over between 4 and 1 pixel of depth and draws the whole relief on a device without mesh shader.
   Linux (RTX 3070 Ti and the Intel integrated GPU as the device without mesh shader), macOS (Apple M6: 0
   `VUID-`, +0.1 to +0.6 ms of scene pass) and Windows (RTX 3500 Ada and its Intel GPU: 0 `VUID-`; run
   `2026-12-30-multi-layered-parallax-on-macos-and-windows`). A defect found on macOS, curtains where a thin layer
   covers another, is corrected and checked on the three OS (the march compares a layer in part by its averaged
   height, owner 2026-12-31; doc 63 § The shares of the march, § Cost: its price is given back on the RTX devices,
   in part on an Apple M6 and on an Intel integrated GPU). What is left: the parallax casts no shadow on itself and writes no depth (below Unreal Engine 5 and Unity
   HDRP there: doc 63 § Known gaps), the far scale of a layer in the relief, the stack on a flat displaced grid
   and on a mesh (no demo);
6. the LIVE TUNING is delivered on Linux (2026-12-31; owner: "Une liste + un réglage", "Export JSON à recopier"):
   `listLayeredMaterialNumbers()`, `setLayeredMaterialNumber()`, `getLayeredMaterialDefinition()` (doc 63 § The live
   tuning, with its proof and its limits: nothing is kept, a relief goes no deeper than the file's, a noise several
   terms share is not changed through one of them). Verified on macOS and on Windows the same day (every answer
   equal, MCP conformance 2554 / 0, two run files: doc 63 § The live tuning). **Left**: the release of
   the slices' CPU copy; a measured cost at the owner's screen size (measured at 1280 × 720 only: doc 63 § Cost);
7. smaller ones met on the way: a slice index per layer (a material written twice has its slices twice on the GPU,
   and is compressed twice on a cold cache); the owner of the three arrays in `getTextureMemory()`; a third scale
   or a stochastic tiling if the far tile's own repetition shows; a variation per layer; the physics and the sounds
   asking `LayerRules` for the layer under a contact (today the ground layer's physical material everywhere);
8. the painted masks are verified on macOS and on Windows at `efdda897` (the same numbers as Linux, two run
   files: doc 64 § Known gaps); the drainage is verified on Linux, macOS and Windows (the same numbers to the unit, the testbed's run
   files). ⚠️ Its first picture had a defect (thin beds as rows of dots): a mask meant as a line was written as a
   share, which the paint reads as a threshold on the heights. Fixed in the testbed the same day (the beds are
   traced by the foundation's `Algorithms::StreamCourses` and drawn whole, their size in their width). The peers
   then found one bed cut in two where the shared water spreads: the class now follows every course down to an
   outlet. Verified on the three OS the same day (the testbed's run files); its item there is closed.

## What remains

> **Study of 2026-12-28, the common level of description (read-only: five readers, one synthesis, the claims below
> read again in the code).**
>
> **The structure, decided by the owner on 2026-12-28 ("S1 : niveau surface + classe de définition")**: ONE family
> level between `Material::Abstract` and the classes which describe a surface (the standard material, the file
> material, the layered one) — it takes what is single-valued and common, first the accessors left in `Interface` —
> and, BESIDE it, a class for the read definition of a surface (per component: a texture, a value or nothing, with
> its neutral value; no GPU object), which the standard material holds once and the layered one up to sixteen
> times. Two lots, each proven alone: the level, then the definition. Not kept: two stacked levels (the second
> proven on one class), the level owning the hand-over to the lighting (it reaches into the two largest functions
> of the standard material and a `LightGenerator` nobody read), the reader alone with the level postponed. The
> names are the owner's (2026-12-28): `Material::AbstractSurface` for the level, `Material::SurfaceDefinition` for the
> definition. `BeamResource`, `PathResource` and `SkyAtmosphereResource` stay on `Material::Abstract`.
>
> **Three more decisions of the owner, 2026-12-28:**
> - the accessors ("Six, les deux morts supprimés"): six of the eight accessors left in `Interface` move to the
>   level; `ComputeSecondaryTextureCoordinates` and `SecondaryTextureCoordinatesUses3D`, which nothing raises, are
>   removed with the dead branches of the secondary coordinates check;
> - the program keys ("Restent des bits du mot de drapeaux"): the needs of the vertex stage stay bits of the
>   resource flag word, so no key and no cached pipeline changes; the first lot is a move proven by identical
>   pictures;
> - the definition ("Noms, usage, options, facteurs : données pures"): a read definition holds, for a texture, its
>   name, usage, sampling options and factors — no GPU object, no resource handle; the standard material resolves
>   it to its textures, the layered one to the images of its array slices.
>
> **Four more, 2026-12-28:**
> - what a need means ("Exige maintenant, intersection préparée"): the material REQUIRES the attribute, as today; the
>   level is written so that "can use, the geometry decides" is one function later (item
>   `vertex-attribute-presence-belongs-to-geometry`, still open: below Unreal Engine 5 and Unity until then, which
>   read zero for a missing channel);
> - what else the level takes ("Mat. physique + mélange + découpe"): the physical material and its JSON key, the
>   blending mode and the cutout declarations, written twice today (standard and file materials). Whether the
>   physical material goes up to `Material::Abstract` (the five classes hold one) is asked separately;
> - the reach of the definition ("Le JSON maintenant, les setters plus tard"): the JSON reading goes through
>   `SurfaceDefinition` now; the setters (glTF, FBX, USD, WAD loaders) are a named later lot with its own proof;
> - the proof of the second lot ("Images + définitions du store entier"): compared pictures per demo, plus the read
>   definition of every store file compared before and after — it needs a console command which writes a read
>   definition, proposed to the owner before it is written.
> - the proof command (owner, "getStandardMaterialState(name)"): written and published (engine `a735909e`); the
>   reference of before is taken (graphics doc 61 § The state read from the store);
> - the shape of the definition (owner, 2026-12-28, four answers):
>   - "Dans la définition": the conversions of the older formats (`Diffuse` read as the albedo, `Specular` read as an
>     inverted roughness, `Shininess`) are done BY the definition: it gives a normalised description, the standard
>     material only applies it, the layered material inherits them;
>   - "Un seul constructeur, depuis la définition": the JSON constructor of `Component::Texture` goes; the reading of
>     a texture block lives in the definition and the component is built from its record;
>   - "Plus tard, avec les setters": `planGPUTextures()`, `planPackedTextures()` and `declareSource()` stay
>     rewritings of the JSON ahead of the definition in this lot; they move onto it with the setters;
>   - "Tout le format": a definition describes everything a standard material file can say (every component, clear
>     coat, sheen, subsurface, transmission, iridescence, the index of refraction, the responses); the layered
>     material says what it takes of a layer and reports what it ignores (Unreal Engine 5's material layers carry the
>     whole attribute set; Unity HDRP's LayeredLit a fixed base, less flexible).
>   - "Tronc uniforme + paramètres typés par fonction": one table indexed by `ComponentType` holds the common trunk
>     (filling, value, colour, texture declaration, multiplying factor); each function has a small structure for the
>     factors of its own (height, clear coat, transmission, ...);
>   - "Valeurs résolues, constantes dans la définition": the definition always gives a value; the `Default*`
>     constants of the format move into it. Only where the ABSENCE decides a behaviour does an optional stay (no
>     `AlphaThreshold` = blending, no parallax iteration count = the engine-wide setting).
>
> - What two classes share today is thin: the eight accessors of `Interface` have no reader outside
>   `Graphics/Material/` (`Helpers.cpp` and `StandardResource.cpp`; the file material only raises the flags); two of
>   them never answer true (`ComputeSecondaryTextureCoordinates` and `SecondaryTextureCoordinatesUses3D` are named in
>   `Interface.hpp` alone); `ComputePrimaryTextureCoordinates` is raised by three sky boxes, through the constructor.
> - Two different things are common, to two different pairs: what a surface NEEDS of the vertex stage (the standard
>   and the file materials: one answer each), and the READING of a store definition (the standard and the layered
>   materials: one, or up to sixteen). An inheritance level carries the first; the second is something a class holds
>   several of.
> - The reading is not separable as it stands: the JSON constructor of `Component::Texture` requests the `Texture2D`
>   (`findStoreTexture()`) and holds the binding; the parsers raise `TextureEnabled` + `UsePrimaryTextureCoordinates`
>   at 47 sites of `StandardResource.cpp`. A layer needs images for an array slice, not a `Texture2D`.
> - The block of a standard material is 152 floats, 608 bytes (`MaterialPropertiesSize`): the "140-float block", the
>   line numbers and the first box below (a second conditional descriptor, a flag 23) date from the idea of a MODE of
>   `StandardResource`, which the owner did not keep.
> - The heightfield set declares three bindings (`getHeightfieldSurfaceDescriptorSetLayout()`: heights, normals,
>   uniforms); the ocean has a layout of its own. Binding 3 is free for the masks.
> - ⚠️ **A block larger than one frame region of a bank has no seat**: `SharedUniformBuffer::computeBlockAlignment()`
>   computes `(bank / frames) / aligned block`, zero above about 21 KiB at three frames, and the seat index is then a
>   modulo by zero. Nothing reaches it today (the largest block is 608 bytes); a layered block is estimated at 2 to
>   4 KiB. A guard at the creation of the buffer is owed before a larger block exists. **Written on 2026-12-28**
>   (lot 2 of the layered material): the buffer refuses such a block (graphics doc 05 § Per-frame regions).
> - The program keys hold the identity of the renderable (`Renderable::Abstract::cacheIdentity()`: the geometry, the
>   materials, the options fixed by the load) and the layer: two materials never meet under one key. `flags()` and
>   `codegenIdentity()` tell apart what ONE material becomes after its load.
> - `ground` already names an option of two other demos of the testbed, with another meaning (the relief): a
>   collision of names for a reader, not of code.
> - Found on the way: a transmission given as a texture did not compile (corrected the same day) and item
>   `shadow-cutout-ignores-the-uv-transform`; `Interface::setupLightGenerator()` has lost its doc comment and its
>   `[[nodiscard]]` to the function declared above it (since 2026-07-26).
> - Documents behind the code, to correct with the level: the layout comment of `StandardResource.hpp` (80 floats,
>   per-component UV slots), graphics docs 05 and 08, `docs/development-patterns.md`.

- [ ] Decide where the per-layer parameters live. The material UBO is a flat 140-float block
      dimensioning EVERY material element (`MaterialPropertiesSize`,
      `src/Graphics/Material/StandardResource.hpp:1922`, layout in
      `docs/subsystems/graphics/05-5-material-ubo-system.md` § Material Property Layout). With the narrowed scope, a **second,
      conditional descriptor** (UBO or SSBO, present only when the multi-layer flag is armed) is the
      candidate; a longer common block would tax every simple material.
- [ ] Decide the ray-tracing answer (see the trap below): dominant layer, a new bindless
      `sampler2DArray[]` table, or reuse the per-layer 2D views `AnimatedTexture2D` already builds.
- [ ] Decide the mask's UV source: the second UV set (selectable per map since `669353ae`, see the
      traps), or divide the primary set by the grid's UV multiplier (which the material cannot
      currently read).
- [ ] Add a non-animated `Texture2DArray` resource + its JSON (list of images, on the
      `CubemapResource` model). Reusing `AnimatedTexture2D` is a contract fault: its `frameCount()`
      / `duration()` drive `Material::isAnimated()`, which drives the render Z-sort
      (`src/Graphics/Material/Interface.hpp:228`).
- [ ] Add the 4 component types (`LayerAlbedoArray`, `LayerNormalArray`, `LayerORMArray`,
      `LayerMask`) — four samplers whatever N, which is the whole point of the array choice, since
      `m_components` holds ONE component per type
      (`src/Graphics/Material/StandardResource.hpp:1976`).
- [ ] Make the layer index come from the material, not from a vertex attribute. Today the `.z` of 3D
      UVs is baked into a vertex attribute (sprites).
- [ ] Index-address the per-layer tiling: `transformedTexCoords()` now reads a UBO index table
      with ONE slot per `ComponentType` (`src/Graphics/Material/StandardResource.cpp:3465`), so the N
      layers of one component type still share a single transform: it does not scale to N.
- [ ] Take the next free flag bit (**23** on 2026-10-13: 19 is now `AlphaHashedEnabled`, 20-22 are
      taken, `src/Graphics/Material/Interface.hpp:152-170`) for `MultiLayerEnabled` and make sure it
      reaches `ProgramCacheKey::materialFlags`.

## ⚠️ Traps

- **The RT lane does not follow.** `GPURTMaterialData` carries ONE texture index per role
  (`src/Graphics/Material/GPURTMaterialData.hpp:101`) and the `BindlessTextureManager` has no
  `sampler2DArray[]` table — its bindings are 1D/2D/3D/Cube/CubeArray
  (`docs/subsystems/graphics/06-6-bindless-textures-manager.md`). A splatted ground would be splatted in raster and uniform under
  RTR/RTGI/RTAO. RTGI demodulates by albedo, so this produces a disagreement between the indirect
  diffuse of primary surfaces and of reflected ones — the family of error that the pinned-exposure
  probes-vs-RTGI reading already cost a session.
- **Never a `sampler3D` instead of a 2D array.** `Texture3D` is right there and the substitution
  compiles: a 3D texture FILTERS BETWEEN layers (grass bleeding into dirt at every sample) and mips
  along depth. It must be a real `VK_IMAGE_VIEW_TYPE_2D_ARRAY` — per-layer mips, no inter-layer
  filtering.
- **At least TWO arrays, never one.** Albedo is sRGB, normal and ORM are UNORM. And the engine
  decides sRGB **by the GLSL variable name** (a `Color` suffix, `docs/material-json-format.md`):
  renaming one silently changes its colour space.
- **The material fragment code runs once per LIGHT PASS** in forward multi-pass. 4 layers × 3 arrays
  = 12 fetches × (1 + light count) per pixel, on a `ScenePass` that already costs 8.63 ms / 13.7 %
  of the frame (`docs/post-processing-pipeline.md`). `mrt-single-pass-deferred` is the real
  performance prerequisite of a rich splat. Partly relieved since 2026-10-04: an eligible material's
  unshadowed point / spot lights are resolved from the G-buffer
  (`docs/subsystems/graphics/38-deferred-punctual-lights.md`); the sun, line and shadowed lights
  still re-run the fragment code.
- **The second UV set is per map, through the UBO** (`669353ae`): `Component::Texture::UVWChannel()`
  (`src/Graphics/Material/Component/Texture.hpp:266`) set to 1 marks the map's entry in the UV index
  table (`src/Graphics/Material/StandardResource.cpp:1533-1538`); a set above 1 falls back to set 0
  with a warning. `textCoords()` (`StandardResource.cpp:3449`) still answers the primary set — the switch
  happens in `transformedTexCoords()`.
- **The grid's UV multiplier is BAKED into the vertex UVs** at generation time (default **500**,
  `src/Graphics/Geometry/VertexGridResource.hpp:73`, applied by emeraude-base's
  `VertexFactory/Grid::setUVMultiplier()`). The mask cannot reuse UV0 as is.
- **Array layers must share format, extent and mip count.** A 2048² grass and a 1024² dirt need
  resampling at import — the price of the array choice, and an argument for an assembly tool.
- **Vertex colours are already taken.** `TerrainResource` can load a vertex-colour map but the
  wiring is commented out (`src/Graphics/Renderable/TerrainResource.cpp:426-427`), and glTF `COLOR_0`
  reserves them for albedo modulation. Diverting them to splat weights is a contract conflict.

## Not retained this round

**Height-blend** — correcting the weights by each layer's height map, so dirt passes BETWEEN blades
of grass instead of cross-fading linearly. Nearly free once the splat exists (the engine already has
`ComponentType::Displacement` and POM), and it is the single detail that separates a credible splat
from a Photoshop fade. Worth reopening once the base splat lands.

## References

- Related item: `mrt-single-pass-deferred` (P1) — the deferred move that both reduces the splat's
  cost to once per pixel and unlocks option O5 (projected decals).
- `docs/subsystems/graphics/05-5-material-ubo-system.md`, `08-8-material-component-system.md`,
  `06-6-bindless-textures-manager.md` (under `docs/subsystems/graphics/`).
- `docs/material-json-format.md` — the JSON contract a layer set would extend.
