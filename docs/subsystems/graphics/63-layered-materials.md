# Layered materials: `Material::LayeredResource`, a stack of standard materials placed by a rule

> Written 2026-12-29 (lot 4 of the item `multi-layer-splat-material`; the owner's decisions are quoted there). Runs:
> `docs/rundb/2026-12-29-rtx-3070-ti-layered-material-first-picture.md`,
> `docs/rundb/2026-12-29-rtx-3070-ti-layered-material-noise-and-far-scale.md` (the noise and the far scale, added
> the same day), `docs/rundb/2026-12-29-rtx-3070-ti-layered-material-rules-in-cpp.md` (the rules asked in C++, the
> same day), and on the other devices `docs/rundb/2026-12-29-apple-m6-layered-material-validation.md`,
> `docs/rundb/2026-12-29-multi-layered-material-validation-on-windows.md`,
> `docs/rundb/2026-12-29-apple-m6-layered-material-noise-validation.md`,
> `docs/rundb/2026-12-29-multi-layered-material-noise-validation-on-windows.md`; the rules asked in C++ on the other
> devices: `docs/rundb/2026-12-29-apple-m6-layered-material-rules-in-cpp-validation.md`,
> `docs/rundb/2026-12-29-rtx-3500-ada-layered-material-rules-in-cpp-validation.md`; the painted masks:
> `docs/rundb/2026-12-29-rtx-3070-ti-heightfield-masks.md`; the triplanar layers:
> `docs/rundb/2026-12-29-rtx-3070-ti-layered-material-triplanar.md`, its cost
> `docs/rundb/2026-12-29-rtx-3070-ti-layered-material-triplanar-cost.md`, on macOS
> `docs/rundb/2026-12-29-apple-m6-layered-material-triplanar-validation.md`, on Windows
> `docs/rundb/2026-12-29-multi-layered-material-triplanar-validation-on-windows.md`.

## What it is

One material which draws up to sixteen standard materials of the store on one surface. Each pixel computes, for
every layer above the first, how much of it covers what lies under, from a RULE (bands of slope, of altitude and of
noise) and from the HEIGHTS of the two surfaces (the higher one wins at a border). It is written for large surfaces:
a terrain.

`Material::LayeredResource` (`src/Graphics/Material/LayeredResource.{hpp,cpp}`) is a third class on
`Material::AbstractSurface`, beside `StandardResource` and `ShaderResource` (graphics doc 61): it fills the same
`Surface` structure as a material written in GLSL and reaches the lighting through the same functions,
`Material::SurfaceProgram`. Its `surface()` is GENERATED from the file; nobody writes GLSL.

WHERE the layers lie (the rules, their noises, the blend) is a value class of its own, `Material::LayerRules`
(`src/Graphics/Material/LayerRules.{hpp,cpp}`), which the material owns: it writes that part of the GLSL and answers
the same question in C++ for a point (§ The rules asked in C++).

| | |
|---|---|
| Container | `Resources::LayeredMaterials`, class id `MaterialLayeredResource`, on the `Materials` store |
| Recognised in the store by | the `Layers` key of its file (`Material::storeMaterialClass()`), as a file material by `Source` / `Parent` |
| Named by a mesh file | `"MaterialType": "MaterialLayeredResource"` (`Material::isStoreMaterial()`, `getStoreMaterial()`) |
| Named by a scene definition | a ground whose material has `"Type": "Layered"` (`Scenes::DefinitionResource`) |
| Named by a console command | whatever finds the class from the file with `Material::storeMaterialClass()` (`setGround()`, `createScene()`: graphics doc 46); not run with a layered material |
| Given by code | `container< Material::LayeredResource >()->getResource(name)`, to anything which takes a `Material::Interface` |

## The file

```json
{
	"SliceSize": 1024,
	"BlendDepth": 0.2,
	"FarTileSize": 0.08,
	"Variation": { "Amplitude": 0.18, "Scale": 220, "Octaves": 3, "Seed": 3 },
	"Layers": [
		{ "Material": "Grounds/Mud001", "Repeat": 1.0, "FarRepeat": 0.17 },
		{ "Material": "Grounds/Grass001", "Repeat": 1.0, "FarRepeat": 0.17,
			"Rule": [
				{ "Type": "Slope", "Min": 0, "Max": 26, "FeatherMin": 0, "FeatherMax": 8,
					"Noise": { "Amplitude": 5, "Scale": 45, "Seed": 1 } },
				{ "Type": "Altitude", "Min": 204, "Max": 620, "FeatherMin": 3, "FeatherMax": 160 },
				{ "Type": "Noise", "Scale": 70, "Seed": 7, "Min": 0, "Max": 0.62, "FeatherMax": 0.08 }
			] },
		{ "Material": "Rocks/Rocks020", "Projection": "Triplanar", "TileMetres": 16, "FarTileMetres": 80,
			"Rule": [ { "Type": "Slope", "Min": 38, "Max": 90, "FeatherMin": 8 } ] }
	]
}
```

| Key | Meaning | Accepted | Default |
|---|---|---|---|
| `Layers` | the stack, the ground first | an array of 1 to 16 objects (`MaxLayers`) | mandatory |
| `SliceSize` | the side of every slice of the three array textures, in texels | 512, 1024 or 2048 | 1024 |
| `BlendDepth` | the share of the height range over which two layers mix at a border: small is a sharp contour which follows the relief of the textures, large a soft fade | 0.01 to 1 | 0.2 |
| `Material` (layer) | the name of a STANDARD material of the store | a file with neither `Source`, `Parent` nor `Layers` | mandatory |
| `Repeat` (layer) | multiplies the texture coordinates of the surface for this layer (then by the UVW scale the layer's material gives its textures) | above 0, up to 4096 | 1 |
| `Projection` (layer) | where the layer reads its textures: at the coordinates of the surface, or on the three planes of the world (§ The triplanar layers) | `"UV"` or `"Triplanar"` | `"UV"` |
| `TileMetres` (a triplanar layer) | the size of one tile of the layer, in metres of the world. It replaces `Repeat`, which a triplanar layer may not give | 0.01 to 100000 | mandatory for a triplanar layer |
| `FarTileMetres` (a triplanar layer) | the size of the tile of its far scale, in metres. It replaces `FarRepeat` | above its `TileMetres`, up to 100000 | none: one scale |
| `Rule` (layer) | where the layer lies: the PRODUCT of its terms | an array of 0 to 8 terms (`MaxTerms`); none = everywhere | none |
| `Mask` (layer) | the mask of the surface which PAINTS the layer (§ The painted masks) | 0 to 3 (`LayerRules::MaskCount`); a mask paints one layer | none: the layer is not painted |
| `Type` (term) | what the band is measured on | `Slope` (degrees from the horizontal, world normal of the geometry), `Altitude` (world Y, metres) or `Noise` (a noise of the material, 0 to 1) | mandatory |
| `Min`, `Max` (term) | the band where the term is 1 | two numbers, `Min` ≤ `Max` | mandatory |
| `FeatherMin`, `FeatherMax` (term) | the width over which the term falls to 0 below `Min` and above `Max` (smoothed) | 0 or more; 0 is a hard edge | 0 |
| `Noise` (a `Slope` or `Altitude` term) | moves what the term measures by up to `Amplitude` either way, in the term's unit: the border leaves the level line | an object: `Amplitude` (0 or more), and the three numbers of a noise | none |
| `Scale`, `Octaves`, `Seed` (a noise: in a `Noise` object, in a term of type `Noise`, in `Variation`) | the size of the largest features in metres; how many finer levels are added; which field it is | `Scale` above 0 (mandatory); `Octaves` 1 to 4; `Seed` 0 to 65535 | 3 octaves, seed 0 |
| `Variation` | lightens and darkens the colour of the whole stack by up to `Amplitude`, following a noise | an object: `Amplitude` 0 to 1, and the three numbers of a noise | none |
| `FarRepeat` (layer) | a second, larger scale for the layer, drawn where its tiles become small in the picture | above 0 and under the layer's `Repeat` | none: one scale |
| `FarTileSize` | the size of a tile, as a share of the height of the view, under which the far scale is drawn alone; the two are mixed up to twice that size | 0.005 to 1 | 0.08 |

- Layer 0 is the ground: drawn everywhere, a `Rule` on it is ignored with a warning. The layers above cover it in
  the order of the file: the last one written is on top.
- Several terms of one type are allowed in a layer. A layer which must lie in two places (the rock of the cliffs AND
  of the summits) is written twice: a slice is then duplicated in the arrays (the texture cache holds it once on
  disk, the GPU twice).
- **A noise** is a field of values from 0 to 1 (0.5 on average) read at the WORLD position, X and Z: it does not
  follow the object, and it stretches down a vertical face. Two noises written with the same `Scale`, `Octaves` and
  `Seed` are ONE field, computed once per pixel: give the same three numbers to terms whose borders must move
  together (the grass ends where the earth begins), other ones to what must not. A material holds 8 different
  fields at most (`MaxFields`): each one is computed for every pixel of the surface.
- **A term of type `Noise`** makes patches; it does not move the outer contour of the other terms. A sum of octaves
  seldom leaves the middle: the field is stretched by 2 around 0.5, and a band which starts at 0.62 still covers
  about a quarter of the surface.
- **The ground shows wherever nothing covers it**: between two layers which fade into each other (one ends over
  160 m, the next begins over the same 160 m) each is half there and the ground shows through. Write as layer 0 what
  may show there (the earth), and the special places (the sand of the shore) as layers above it.
- Every refusal is a traced `[Error]` which names the material, the layer, the term and what was expected; the
  material then fails to load (a mesh which depends on it fails with it). Nothing is clamped silently.
- The physical material (contacts, sounds) is the one of layer 0.

## What a layer takes from its material

The layer's file is read by `Material::SurfaceDefinition` (the only reader of the standard format, doc 61): the
conversions of the older formats are inherited. `LayeredResource::takeDefinition()` takes:

| Slice channel | From | Without it (the neutral value) |
|---|---|---|
| albedo RGB | the albedo texture, or its colour | white |
| normal XY | the normal map; its `Scale` goes to the block | a flat normal |
| data R, occlusion | the occlusion texture channel × factor, or its value | 1 |
| data G, roughness | the roughness texture channel × factor (inverted when the definition says so), or its value | 0.5 (`SurfaceDefinition::DefaultRoughness`) |
| data B, metalness | the metalness texture channel × factor, or its value | 0 (`DefaultMetalness`) |
| data A, height | the height texture channel | 0.5: no layer wins by default |

So every layer is uniform for the shader: three fetches, whatever its material had as textures. What a layer does
NOT take is traced once per layer at the load ("does not take from its material: …"): emission, opacity, reflection,
refraction, clear coat, subsurface, sheen, anisotropy, transmission, iridescence, a texture which is not a 2D
texture (a cubemap, an animated one), a second scale of the coordinates (the first textured component gives the
layer's; a slice has one), and for a triplanar layer any scale of the coordinates (its tile is given in metres). The parallax relief of the material is not drawn; its height only decides the borders.

## The three array textures

`prepareCreation()` composes, per layer, three RGBA slices and gives them to three
`TextureResource::Texture2DArray` (doc 62), named `Layered/<material>/Albedo`, `/Normal`, `/Data`:

| Array | Stated usage | Format on a BC device | Content |
|---|---|---|---|
| Albedo | `enableSRGB` | BC7 sRGB | RGB colour, A 255 |
| Normal | `enableNormalMap` | BC5 | X, Y (Z rebuilt in the shader) |
| Data | `enableDataAlpha` | BC7 linear | occlusion, roughness, metalness, height |

- The pixels come from `ImageResource` (the `Images` store, the same names as the textures): each image is a
  dependency of the material, leased for the composition (`acquireLocalData()`), then marked releasable.
- An image which has not the slice size is brought to it: reduced with the mip filter (Kaiser; in linear light for
  the albedo), enlarged as a repeating texture (Catmull-Rom). A material of 2048² in a 1024² stack loses its finest
  level; one of 512² gains nothing.
- The arrays are resources of their own: two layered materials never share one (the name holds the material's).

## The block and the generated program

The material set holds the block at binding 0 and the three samplers at 1 to 3 (fragment stage). The block is an
array of `vec4` (`emLayered[]`, std140), written once at the load:

| Word | Content |
|---|---|
| 0 | `(BlendDepth, layer count, FarTileSize, 2 × FarTileSize)` |
| then, per noise | `(1 / Scale, Octaves, Seed, 0)` |
| then, with a `Variation` | `(Amplitude, 0, 0, 0)` |
| then, with a triplanar layer | `(plane offset, 0, 0, 0)`: `LayeredResource::TriplanarPlaneOffset`, 0.45 |
| then, per layer | `(scale.x, scale.y, normal scale, far scale over the near one)` (the scales of a triplanar layer are per metre: `1 / TileMetres`) followed, per term, by `(Min, Max, FeatherMin, FeatherMax)` and, for a term moved by a noise, by `(Amplitude, 0, 0, 0)` |

At most 3 + 8 + 16 × (1 + 2 × 8) = 283 words, 4528 bytes (the limit of a shared buffer region is about 21 KiB, doc 05). The
values live in the block, the STRUCTURE (how many layers, which terms) in the generated text: a number will change
live without a compilation. `codegenIdentity()` is the hash of the generated text, which holds no name (a name of
the store never enters a shader source); `getSharedUniformBufferIdentifier()` holds the word count.

The generated `surface()` (`LayeredResource::finalize()`, with the writers of `LayerRules` for the functions
`emBand` / `emCover`, the measures, the noises and the mask of each layer; `BlockWords` gives each word added to the
block the name the GLSL reads it by):

- takes `dFdx(i.uv)` / `dFdy(i.uv)` once, outside every branch, and samples with `textureGrad`: a layer is only read
  where its mask is not 0, and a derivative taken inside a branch is undefined;
- `emSlope = degrees(acos(clamp(i.worldNormal.y, -1, 1)))`, `emAltitude = i.worldPosition.y`;
- `emBand(value, term)`: 1 inside `[Min, Max]`, falling to 0 over the feathers, each side smoothed (`t²(3 − 2t)`);
  the mask of a layer is the product of its terms;
- `emCover(mask, height, below, depth)`: the mask is a threshold the difference of the two heights is compared
  with, over `depth`. Exactly 0 where the mask is 0 and exactly 1 where it is 1, whatever the heights: a rule is
  never overridden by a texture, only its border is shaped by it;
- mixes albedo, normal XY and the four data channels by the cover, layer after layer, then writes `s.albedo`,
  `s.normal` (tangent space, Z rebuilt), `s.ambientOcclusion`, `s.roughness`, `s.metalness`.

The needs declared to `SurfaceProgram` are `UV`, `TangentSpace`, `WorldPosition` and `WorldNormal`: the geometry
must give texture coordinates and a tangent space (a heightfield does). A material with a `FarRepeat` (or a
`FarTileMetres`) also asks for `ViewSize`, one with a painted layer for `SurfaceMasks`, one with a triplanar layer
for `TangentFrame`.

### The noise (owner, 2026-12-29: "Les deux", the moved band and the `Noise` term)

Written only when the material holds a noise (`LayerRules::noiseFunctionsGLSL()`):

- `emHash(ivec2 cell, uint seed)`: pcg2d (M. Jarzynski, M. Olano, "Hash Functions for GPU Rendering", JCGT 9(3),
  2020), integer arithmetic up to its last line, which keeps the 24 high bits: the same number is computed in
  C++, bit for bit (`LayerRules::hash()`). The same family as the shore foam of the standard material
  (`sfHash`), which has no seed.
- `emValueNoise(p, seed)`: the four corners of the cell, smoothed.
- `emField(position, metres, field)`: up to four octaves (2.03 times finer each, half the weight), normalized, then
  stretched by 2 around 0.5 and clamped. `metres` is the ground one pixel covers (`dFdx` / `dFdy` of the world
  position, taken once at the top): an octave whose cell falls under a pixel fades to 0.5 instead of sparkling, so
  far away a moved band comes back to its level line and a `Noise` term to the value 0.5.
- Every field of the material is computed ONCE at the top of `surface()` (`emField0`…), whatever the layers which
  read it; a term reads `emBand(emAltitude + amplitude × (2 × emFieldN − 1), band)` or `emBand(emFieldN, band)`.
- Unreal Engine 5: a noise node or a noise texture added to the height or to the layer weight in the landscape
  material graph, by hand. Unity HDRP: nothing built in (a custom shader graph). The rule tools of large terrains
  (Ghost Recon Wildlands, Horizon Zero Dawn: GDC 2017 talks) displace their slope and altitude tests the same way.

### The triplanar layers (owner, 2026-12-29: "Triplanaire, projections nulles sautées")

A layer whose `Projection` is `"Triplanar"` is read at the WORLD position, on the planes the surface faces, instead
of the coordinates of the surface: a cliff of a heightfield, whose coordinates are laid flat on the ground, no
longer stretches its rock down the face. The choice is per layer: the grass and the sand of a ground stay on the
coordinates (one read), the rock pays for its three planes only where it shows. The functions are written into the
program only when a layer asks for them (`TriplanarFunctions`, `LayeredResource.cpp`).

- **The weights** (`emPlaneWeights(normal, offset)`): `max(|n| − offset, 0)`, brought to a sum of 1. A plane the
  surface faces by less than the offset weighs EXACTLY 0 and is not read (owner: "projections nulles sautées"): a
  level ground and a straight wall read one plane, a slope two, a corner three. The offset is 0.45
  (`TriplanarPlaneOffset`, under `1 / √3` so that one plane always weighs: a `static_assert` holds it): the two
  planes of a slope mix between 27° and 63° from an axis. It is in the block for a live tuning, the command is not
  written.
- **A plane is a frame in the world**, T where u grows, B where v DECREASES (a normal map has +Y up in the image and
  v goes down it), N the side faced, with `cross(N, T) = B` as on a mesh (`docs/coordinate-system.md` § Tangent
  space and normal maps). With `side` = −1 or 1 per axis (the sign of the normal):

  | Plane | T | B | N |
  |---|---|---|---|
  | facing X | (0, 0, −side.x) | (0, 1, 0) | (side.x, 0, 0) |
  | facing Y | (side.y, 0, 0) | (0, 0, −1) | (0, side.y, 0) |
  | facing Z | (side.z, 0, 0) | (0, 1, 0) | (0, 0, side.z) |

  On a wall the image stands upright (B is the world's up); on the two sides of a plane it is not mirrored (T
  turns with the side). `emReadPlane()` reads at `(dot(p, T), −dot(p, B))` with the derivatives of the position
  projected the same way; nothing else knows an axis.
- **The normal** (`emBendOnPlane()`, `emReadPlanesNormal()`): on each plane the normal of the GEOMETRY, seen in
  the frame of the plane, takes the X and Y of the texel and keeps its own lean (the "whiteout" blend: B. Golus,
  "Normal Mapping for a Triplanar Shader", 2017, bgolus.medium.com); the planes are summed by their weights in the
  world, and the result comes back to the tangent space of the geometry through `transpose(i.tangentFrame)`
  (owner: "Repère tangent donné au matériau"), since `Surface.normal` is written there. So the relief follows the
  surface, not the plane, and a triplanar layer mixes with a layer read on the coordinates like any other.
- **`TangentFrame`** is a requirement of `SurfaceProgram` (`Requirement::TangentFrame`, `i.tangentFrame`: the
  tangent, the bitangent and the normal of the geometry in the world, each of length 1), open to a material written
  in GLSL too (doc 46). The geometry must give a tangent space, or the program is refused by name.
- **The scales are in metres** (owner: "`TileMetres` et `FarTileMetres`"): a coordinate of a surface has no size, a
  position has. A triplanar layer which gives `Repeat` or `FarRepeat`, and a layer on the coordinates which gives
  `TileMetres` or `FarTileMetres`, are refused. The scale its material gives to its textures is NOT applied (traced
  once at the load when it is not 1): the file of the layered material states the size.
- **The far scale** is chosen as for the other layers, the narrow side of the pixel being measured in metres
  (`emLateralMetres`, from the derivatives of the position) instead of in the coordinates.
- **The rule noise is not triplanar** (owner: "Textures seulement, bruit ensuite"): it is still read on the world's
  X and Z and stretches down a wall. Only the three textures of the layer are projected.

### The far scale and the variation (owner, 2026-12-29: "Deux échelles + variation large")

- `emRead(map, uv, dx, dy, slice, word, farShare)` reads a slice at the layer's scale, at its far scale, or at both
  where `farShare` is strictly between 0 and 1: two reads instead of one in the transition only.
- `emFarWeight(tilesPerView, blend)`: `tilesPerView` is how many tiles of the layer fit in the height of the view,
  from the NARROW side of the pixel in the coordinates (`min(|dFdx(uv)|, |dFdy(uv)|)`: across the view, where the
  repetition is counted; the long side of a grazing pixel would bring the far scale under the feet) and from
  `i.viewSize.y`. The far scale is alone under `FarTileSize` of the view's height, the near one alone above twice
  that.
- It is measured in the picture, not in metres from the camera: a zoom and a larger screen move the transition as
  they should (a tile keeps its share of the view). Unreal Engine 5's distance blend is wired on the distance to the
  camera (a zoom shows the far scale too close); Unity's terrain replaces the layers by a baked low-resolution base
  map beyond its base map distance. The same measure as the reach of the parallax relief on a terrain (`docs/subsystems/saphir/21-the-mesh-shading-surface.md`, `ReliefThresholds`).
- The far scale of a 1024² slice at 6 times the near one is not magnified at the transition up to a view about
  2000 pixels high (0.08 × height × 6 pixels for 1024 texels); above, the far tile is slightly soft there.
- The variation multiplies the final albedo by `1 + Amplitude × (2 × field − 1)`, after the blend: one tint for the
  whole stack. Unreal Engine 5: the "macro variation" of its landscape materials (a texture read at three scales).
- **Not done**: a far scale does not remove the repetition, it moves it to a tile 6 times larger; a third scale, or
  a stochastic tiling (Heitz and Neyret 2018; Mikkelsen, JCGT 2022: three reads per layer everywhere), would. A
  variation per layer.

## The painted masks (the key `Mask`; owner, 2026-12-29)

Owner decisions: 2026-12-28, "Hybride : règle + correction" (a rule everywhere, corrected by hand where it is wrong)
and the masks "Au terrain"; 2026-12-29, "Clé de couche "Mask": 0 à 3". The masks themselves, their storage and their
reading are the surface's: graphics doc 64. Here: what a layer does with one.

A layer names the mask which paints it. The generated `surface()` then works in two rounds:

1. **the rules**: the ground, then every layer over what lies under it by its rule, exactly as without masks. A layer
   with a `Mask` and NO `Rule` lies nowhere in this round (a layer without both lies everywhere, as before);
2. **the paint**: every painted layer, in the order of the stack, covers the WHOLE of round 1 by its mask, with the
   same `emCover()` (the mask is the threshold, the border follows the heights of the textures).
   ⚠️ So a mask between 0 and 1 is a BORDER, never "a little of the layer": a thin shape written with a share
   (a stream bed at 0.3) comes out perforated, as dots where the layer's relief stands above the ground's. A line
   is written whole, its width in its geometry (met by the testbed's drainage on 2026-12-29, three OS).

- Where a mask is 1 its layer shows alone, whatever the rules drew, the rock of a cliff included; where it is 0
  nothing changes. In between, the heights decide: a painted border is never a straight fade.
- Two masks painted at one place: the layer written later in the file covers the other (an ordered stack, no
  normalization of the weights).
- The ground can be painted too: it then shows through every layer the rules laid over it.
- A mask paints ONE layer (a second `Mask` of the same number is refused); a layer has one mask.
- A stack without any `Mask` asks nothing of the surface, and its `surface()` is written as before this lot: the
  only text the lot adds is the second round and the `masks` member of the input, both under a painted layer.
  Proven by the PICTURE, not by the text (doc 64 § Proof: the terrain and a crate drawn with an unpainted stack,
  against the binary of before; the programs of a terrain changed for every material, their surface block having a
  new member). A stack with a `Mask` asks for `SurfaceProgram::Requirement::SurfaceMasks` and reads `i.masks`.
- On a geometry without masks (a mesh, a terrain loaded without them) every mask reads 0: a layer which is only
  painted never shows there.
- In C++: `LayerRules::addLayer(rule, paintedBy)`, `paintedBy(layer)`, `paintedLayer(mask)`, `isPainted()`,
  `liesByRule(layer)`; `SurfacePoint::masks` gives `weights()` what the surface paints at the point (zeros by
  default), and it answers, beside `masks` (the rules) and `shares` (the whole stack), `painted` (per layer, its
  mask there) and `authority` (how much of the rules the paint covers, 0 to 1). The GLSL of round 2 is the same
  `coverGLSL()` as round 1, given `paintedGLSL(layer)` (a component of `i.masks`) instead of the rule's expression.
- ⚠️ `getLayeredMaterialLayersAt()` gives no masks to `weights()` (a material has none, a terrain does): it answers
  the rules alone. The masks' side of `weights()` is run by a planting which owns the masks: the testbed's terrain
  gives it what was painted by hand at each point, and no tree stands where another layer than the forest floor is
  painted (doc 64 § Proof).
- Refused, each with a traced `[Error]` naming the material and the layer: a `Mask` which is not a number from 0 to
  3 ("its 'Mask' is one of the four masks of a surface, from 0 to 3"), a mask which already paints a layer under it
  ("its 'Mask' already paints a layer under it (a mask paints one layer)"). A fractional number truncates toward
  zero, as every integer key read through the base's `FastJSON::getValue()`.
- Unreal Engine 5 and Unity paint a WEIGHT per layer, normalized with the others (weight-blended layers), which
  replaces a rule entirely; UE5's non-weight-blended layers and its height blend are the closest to this: a painted
  layer which overrides, with a border shaped by the height. Here painting is a correction over a rule which already
  placed everything: nothing has to be painted for a terrain to be covered. Below both in that only four layers of a
  stack can be painted (doc 64).

## The rules asked in C++ (`Material::LayerRules`; owner, 2026-12-29)

Owner decisions: 2026-12-28, "the rule runs in the shader, with a C++ twin"; 2026-12-29, what it answers ("Masques +
poids sans textures"), where it lives ("Classe de valeur à part") and its first users ("Commande + forêt du
terrain").

`LayerRules` is a value class without any GPU object: one rule per layer (the ground first, a list of `Term`), the
noises (`Field`, each one once) and the blend depth. `LayeredResource` fills it from its file (`readField()`,
`addLayer()`, which answer the reason of a refusal; the material traces it with its name; a refused rule leaves
nothing behind, neither the layer nor a noise its first terms added) and gives it for reading
(`LayeredResource::rules()`). Every piece exists twice in ONE file, the C++ written under its GLSL in the same order
of operations:

| GLSL (the fragment program) | C++ | |
|---|---|---|
| `emHash()` | `LayerRules::hash()` | the same bits (unsigned integer arithmetic, 24 bits kept) |
| `emValueNoise()`, `emField()` | `LayerRules::field()` | the same sums; `footprint` is `emMetres` (0 = every octave) |
| `emBand()` | `LayerRules::band()` | |
| `emCover()` | `LayerRules::cover()` | |
| `emSlope`, `emAltitude`, the mask of a layer, the stack | `LayerRules::weights({position, normal})` | the normal is normalized, as `i.worldNormal` is |

The arguments which could be exchanged by mistake are structures with named members (`SurfacePoint{position,
normal}`, `Heights{layer, below}`, a `Vector< 2 >` for the X and Z of a noise): the reading of clang-tidy
(`bugprone-easily-swappable-parameters`) on the first writing, fixed by the signatures.

`weights()` answers, for a world position and a world normal:

- `masks`: per layer, what its rule gives (1 for the ground);
- `shares`: per layer, what it shows once the layers above it are laid; they sum to 1. **No texture is read**: the
  heights are taken as neutral (0.5 against 0.5), so the shares are those of the picture inside a layer and differ
  from it across the border between two layers, over the width of the blend, by what the height maps decide there;
- `dominant`: the layer with the largest share (the upper one of two equal shares);
- `slope`: the angle the rules read, in degrees.

It answers WITHOUT any layer (empty `masks` and `shares`) for a stack without a layer, a position which is not finite
or a normal which is zero or not finite: check `shares.empty()` before reading `dominant`. A material which failed
to load holds no layer.

- **Thread**: the rules are written by the load of the material and constant afterwards; every const method may
  then be called from any thread. They are complete when `LayeredResource::load()` has returned, before the images
  are: a consumer which needs them at once loads the material synchronously (`getResource(name, false)`), another
  one waits for `isLoaded()`.
- **Cost**: no allocation (`StaticVector`); per point, each noise of the stack (four hashes an octave) and each
  term. The testbed's terrain asks it for 1.5 million points while planting.
- **Console**: `Core.RendererService.getLayeredMaterialLayersAt(material, x, y, z, normalX, normalY, normalZ)`
  answers the slope, then per layer its material, its mask and its share, and the dominant layer, as JSON
  (`docs/ai-runtime-control.md`). It refuses a point which is not finite, a zero normal, a material which is not
  loaded.
- **First user**: the testbed's `terrain` demo with `ground=layers` plants a tree only where the grass layer
  dominates.
- Unreal Engine 5: the CPU knows the PAINTED weights of a landscape (`GetLayerWeightAtLocation`, the grass types,
  the physical material per layer); a layer placed by the material graph is read back from a GPU render (the
  landscape's physical material output, the grass maps). Unity: the painted alpha maps of a `TerrainData`
  (`GetAlphamaps`); a layer placed by a shader is unknown to the CPU. Here the rule is data, evaluated directly:
  **equal for what is asked (which layer lies here), better in that no readback and no baked map is needed; below
  both for painted weights, which do not exist yet**.

## Proof (Linux, RTX 3070 Ti, Release; the rundb file holds the numbers)

Driver `nvidia 620.70.10`, the validation layer proven loaded, a window-less instance (1280 × 720), the engine's
working tree on `develop@0cd0cfc6`.

- **On a mesh** (`light-and-shadow-debug`, a crate added by the console with a four-layer stack whose rule is written
  for its size): 0 `VUID-`, 0 `[Error]`, exit 0; the picture shows the three bands the rule asks for (rock at the
  foot of the vertical faces, a grass band, earth above); the texture report lists
  `Layered/<name>/Albedo` BC7 sRGB, `/Normal` BC5, `/Data` BC7, 4 layers × 1024², 11 levels, 5.34 MiB each.
- **On a terrain** (the testbed's `terrain` demo with `ground=layers`, five layers, sun frozen at noon, no forest):
  0 `VUID-`, 0 `[Error]`, exit 0; five poses looked at: sand along the shore and under the water, grass on the
  gentle ground, earth on the slopes, rock on the cliffs and above 780 m. The same demo with its single-material ground (`ground=mud`, its default until 2026-12-29):
  0 `VUID-`, 0 `[Error]`, the picture of before.
- **The refusals**, each loaded by name through the resource manager, each traced with its reason, the material
  failed (15 of 15): not an object, no `Layers`, an empty `Layers`, 17 layers, a `SliceSize` of 1000, a `BlendDepth`
  of 0, an unknown material, a material written in GLSL as a layer, a layered material as a layer, a negative
  `Repeat`, a term of an unknown `Type`, `Min` above `Max`, a `Min` which is not a number, a negative feather, 9
  terms. A mesh which names a refused material fails to load with it. 0 `VUID-` in that launch.
- **The limits accepted**: 16 layers of 8 terms each (137 words) load, create three arrays of 16 × 512² and draw;
  a one-layer stack with a rule on its ground loads with the warning.
- **The slices did not change between two writings of the composition** (the first one with its own loops, the
  second through `Pixmap::copyChannel()` / `fillChannel()`): the second binary compressed no slice again on the
  cache the first had filled, which is keyed by the content of each slice.
- **The noise, the far scale, the variation and `ViewSize`** (the same day, the working tree after `1b126fa3`;
  run `2026-12-29-rtx-3070-ti-layered-material-noise-and-far-scale`): 13 of 13 malformed files refused with their
  reason (a `FarRepeat` not under its `Repeat`, a `FarTileSize` of 2, a `Variation` of amplitude 3 or which is a
  number, a `Noise` inside a `Noise` term, a noise without `Scale` or with a `Scale` of 0, 5 octaves, a seed of
  70000, a negative amplitude, a `Noise` which is a number, a ninth field, an unknown `Type`); the fullest stack
  (16 layers, 8 terms each, 8 fields, a variation, two scales) loads and draws on a crate; a material written in
  GLSL which asks for `ViewSize` reads 1280 × 720 in the picture and casts its cutout shadow; the terrain with the
  demo's new file: 0 `VUID-`, 0 `[Error]`, five poses looked at (the borders leave the level lines, earth patches
  in the grass, no repetition visible at 600 m, the ground at 2 m unchanged); the single-material ground (`ground=mud`) unchanged
  (0.06 to 0.15 / 255 against the previous binary).
- **The rules moved to `LayerRules`, then asked in C++** (the same day, the working tree after `83b13e6c`; run
  `2026-12-29-rtx-3070-ti-layered-material-rules-in-cpp`):
  - the move changed no generated text: the terrain's launch wrote the same 165 shader binaries, each named by the
    hash of its source, as the binary of before; the 15 files of the refusals answer the same (26 distinct reasons,
    word for word); the pictures are within the noise (0.03 to 0.09 / 255 on the ground);
  - **the agreement of the two sides**: a sphere of 20 m with a stack of six flat-colour layers (red, green, blue;
    two altitude bands, three slope bands, two `Noise` terms, two moved terms), three views of 1280 × 720, one
    point in two of the sphere's disc asked through the console command and compared with the strongest channel of
    its pixel. Side view 8707 of 8727 points agree (99.77 %), view from above 8714 of 8727 (99.85 %): every
    disagreement is 1 pixel away from the colour asked. View from below 6927 of 7034 (98.5 %, 1693 points too dark
    to read left out): 96 of its 107 disagreements are in the darkest pixels read (a blue surface which a warm
    bounce shows as red at 12 to 25 / 255; above 25 / 255, 11 in 3627). The control (the picture mirrored) agrees at
    55 to 78 %;
  - the terrain's forest with `ground=layers`: 0 `VUID-`, 0 `[Error]`, 678 199 trees, 520 660 nodes left bare by
    the ground; with `ground=mud` 682 602 trees and 0 node left bare by the ground;
  - after the corrections of the gate (signatures, a refused rule which leaves no noise): the answers of the C++
    side are the same point by point, the two series of refusals and the forest give the same reasons and the same
    counts, and `tools/mcp-conformance.py` passes 2405 checks with the new command (0 failed).
- **The triplanar layers** (2026-12-29, the engine's working tree on `develop@e2924a94`, run
  `2026-12-29-rtx-3070-ti-layered-material-triplanar`):
  - the conventions, on a box of 3 m whose texture coordinates were written to EQUAL the three projections (tiles
    of 2 m), added by the console to `light-and-shadow-debug`: the same one-layer material read on the coordinates
    and read triplanar give the same picture, with a rock and with a brick wall (a picture which shows a mirror or
    a quarter turn at once). Four poses, three captures each, exposure pinned: 0 to 164 pixels of 921 600 differ by
    more than 8 / 255 between the two readings, where two captures of ONE reading differ on 12 to 1063 (the
    scene's own noise); the one place above it (761 pixels against 437, the brick, one pose) is a walking figure
    of the scene. The faces towards +X, +Y, +Z and −X were seen lit, so their normals agree with the tangent
    space path; −Y and −Z were seen in ambient light only;
  - the refusals: 13 files, each refused with its own message (a `Projection` which is neither word or not a
    string; no `TileMetres`, one too small, too large, not a number; `Repeat` or `FarRepeat` on a triplanar
    layer; a `FarTileMetres` under, equal to or far above the tile; `TileMetres` or `FarTileMetres` on a layer of
    the coordinates), and two accepted (`"Projection": "UV"` written out; a triplanar layer with two scales);
    0 `VUID-`;
  - a material written in GLSL which requires `TangentFrame`, opaque and as a cutout: both compile and draw,
    0 `VUID-`; its columns are of length 1 and `transpose(frame) * i.worldNormal` is (0, 0, 1) on every pixel. On
    the box the frame is right-handed on every face read; on a store crate it is LEFT-handed where the asset
    mirrors its texture (§ Traps);
  - on the testbed's `terrain`, its two rock layers made triplanar (16 m and 80 m, the sizes they had on the
    coordinates): 0 `VUID-`, 0 `[Error]`; on faces of 58° the grain of the rock no longer runs down the slope
    (pictures for the eye, not measured); the forest is the same to the tree (678 121 trees in 19 874 cells, 698 732
    nodes left bare by the ground): the rules asked in C++ read no texture;
  - **macOS** (Apple M6 through MoltenVK, `fea3c085`,
    `docs/rundb/2026-12-29-apple-m6-layered-material-triplanar-validation.md`): builds, base suite, gate and the
    terrain with and without its forest, 0 `VUID-`, every number equal to Linux to the unit; in the pictures of
    three rock faces no square, no hard line where planes meet, no relief lit from the wrong side; a softer
    relief where planes mix (§ Known gaps);
  - **Windows** (MSVC 14.44; RTX 3500 Ada 621.47 and Intel RaptorLake-S 101.7095, `fea3c085`,
    `docs/rundb/2026-12-29-multi-layered-material-triplanar-validation-on-windows.md`): builds, base suite
    (Release and ASan), gate, three launches with 0 `VUID-`, every number equal to Linux to the unit; the same
    rock on both devices (mean difference 0.8 to 1.3 / 255), none of the defects looked for;
  - NOT run: −Y and −Z of the box in direct light; a moving object; the box and the refusals outside Linux; AMD.
- Not run: a scene definition with a `Layered` ground; a layer whose images are larger or smaller than the slice
  beyond 2048² → 1024² and 512² → 1024² (the store's sizes for the four materials used); AMD. A layer with a colour
  and no albedo texture is what the agreement's sphere is made of.

## Cost

Measured on the terrain demo, `ground=layers` (five layers of 1024²) against `ground=mud` (one standard
material, three 1024² textures), no forest, sun frozen, ray-traced lane, WITHOUT the validation layer, 1280 × 720,
three launches of each side alternated, three windows of 8 s per pose. The machine ran a desktop with a browser and
two chat applications (GPU at 1 to 16 % before the runs, no build, no other instance).

| Pose | Frames per second, one material (median of three launches) | Layered | Scene pass on the GPU, one material | Layered |
|---|---|---|---|---|
| 40 m up, looking along the relief | 173.6 | 169.8 (−2.2 %) | 0.68 ms | 0.86 ms (+0.18) |
| 200 m up, looking over 1 km of relief | 164.9 | 154.7 (−6.2 %) | 0.94 ms | 1.40 ms (+0.46) |
| 20 m up, looking straight down (one layer on the screen) | 170.7 | 171.9 (inside the spread) | 0.46 ms | 0.49 ms (+0.03) |

**With the noise, the far scale and the variation** (the demo's file since 2026-12-29: five layers, a far scale on
each, 11 terms of which 6 are moved by a noise and one is a `Noise`, a variation: five fields), same protocol, run
`2026-12-29-rtx-3070-ti-layered-material-noise-and-far-scale`:

| Pose | Frames per second, one material | Layered | Scene pass on the GPU, one material | Layered |
|---|---|---|---|---|
| 40 m up, looking along the relief | 176.3 | 163.9 (−7.0 %) | 0.67 ms | 1.01 ms (+0.35) |
| 200 m up, looking over 1 km of relief | 168.1 | 144.8 (−13.9 %) | 0.92 ms | 1.82 ms (+0.90) |
| 20 m up, looking straight down (one layer on the screen) | 174.6 | 168.2 (−3.7 %) | 0.45 ms | 0.61 ms (+0.16) |

- **About twice the cost of the first form.** The straight-down pose isolates the noise: about +0.13 ms for five
  fields of three octaves over a whole 1280 × 720 picture (each field is computed for every pixel of the surface,
  whatever the layers which read it). The rest is not attributed: the file changed with the code, and a border
  moved by a noise or a patch is a band of pixels which read two layers.
- **Two reductions were measured and not kept** (under the 5 % of the plan Ave Performus; same pictures): not
  computing an octave of noise which fell under a pixel (nothing: inside the spread); computing every mask first and
  reading nothing under the highest layer whose mask is 1 (−3 % of the scene pass in the three poses, outside the
  spread). So the fetches of hidden layers are not where the cost is on that device. To be tried again on a device
  whose memory is slower (the 16 GB unified one) before being forgotten.
- **A triplanar layer** (run `2026-12-29-rtx-3070-ti-layered-material-triplanar-cost`: the testbed's terrain, its
  two rock layers on the coordinates against triplanar at the same sizes, three alternated launches of each side,
  a quiet machine): +0.19 to +0.30 ms of scene pass where rock fills the 1280 × 720 view (1.28 → 1.47 ms at 15 m
  from a face of 58°, 1.47 → 1.75 ms at 45 m, 1.43 → 1.72 ms over the rocky heights, 1.98 → 2.19 ms over 1 km of
  relief), 1.3 to 3.3 % of the frame rate; nothing where no rock shows (0.64 → 0.65 ms, inside the spread). The
  price of two or three reads of each slice where two planes or three weigh, and of the normals joined in the
  world. A layer left on the coordinates pays nothing.
- A file decides its own cost: fewer fields (terms which share one), fewer octaves, no `FarRepeat` on a layer
  which never shows far away.
- **On the two other devices** (the same heads, the same poses, three alternated launches of each ground): Apple M6
  through MoltenVK 81.2 → 76.2, 77.2 → 67.8, 83.1 → 81.4 frames per second (−6.2 / −12.2 / −2.0 %), scene pass
  +0.72 / +1.47 / +0.37 ms (`2026-12-29-apple-m6-layered-material-noise-validation`); NVIDIA RTX 3500 Ada laptop
  186.4 → 173.0, 178.9 → 154.9, 183.9 → 179.6, scene pass +0.36 / +0.81 / +0.14 ms
  (`2026-12-29-multi-layered-material-noise-validation-on-windows`). The same relative cost on the three devices;
  about twice the milliseconds on the unified-memory one.

- The cost is per pixel, and paid where several layers meet: a pixel inside one layer reads that layer and the
  ground; a pixel on a border reads both. Where a mask is 0 the layer costs its mask only.
- **It was measured at 1280 × 720 only.** The scene pass scales with the pixels drawn: the +0.90 ms of the widest
  view is to be expected about four times larger at 2560 × 1440, which is not a cost a ground may have on that
  device. A measure at the owner's screen size is owed, and with it the search of where the time goes (the
  arithmetic of the masks and of the noise, the anisotropic reads, the overdraw of a relief drawn without a depth
  pre-pass). Unreal Engine 5 answers this cost with a runtime virtual texture (the blend cached in texels, read
  once per pixel); nothing of that kind exists here: **below it**.
- Video memory: three arrays of five 1024² layers are 20.0 MiB (6.68 MiB each, 11 levels); the demo's texture total
  goes from 226.2 to 242.9 MiB (+16.7: the three 1024² textures of its former ground leave). Main memory: the
  slices stay resident, 60 MiB for those five layers (Known gaps).
- Loading: the first launch compresses each slice (twelve 1024² slices for four materials); the texture cache
  holds them by content, so a slice shared by two stacks is compressed once. ⚠️ A slice written TWICE in one stack
  can be compressed twice on a cold cache: the slices of an array are encoded in parallel and both miss the cache
  (14 compressions for 11 files on the macOS run and on the Windows run, `2026-12-29-apple-m6-layered-material-validation`,
  `2026-12-29-multi-layered-material-validation-on-windows`; read in the code, not proven). The cache holds one file and the next launch compresses nothing.

## Unreal Engine 5 and Unity

| | Unreal Engine 5 | Unity | Ours (2026-12-29) |
|---|---|---|---|
| Layers in one pass | landscape layers, bounded by the samplers of a component (shared samplers, or a runtime virtual texture which caches the blend) | URP: 4 per pass, more passes beyond; HDRP: 8 | 16, three samplers whatever the count |
| Placement | painted weights; slope / altitude / noise written in the material graph | painted splat maps; a rule needs a custom shader or a tool | a rule in the file (slope, altitude, noise), corrected by four painted masks of the terrain (doc 64): a rule without a graph, **but four painted layers at 4 m, no brush: below both for painting** |
| Repetition | distance blend and macro variation by graph nodes | a baked base map far away; a stochastic sampling node in Shader Graph | a far scale per layer chosen in the picture, a variation for the stack: equal to UE5's recipe, without its nodes |
| Border | height blend (`LB_HeightBlend`) | HDRP height-based blend | height blend, `BlendDepth` |
| Projection | triplanar by graph nodes (the world-aligned texture and normal functions, wired by hand per layer) | HDRP LayeredLit: a triplanar mapping per layer; its TerrainLit none | per layer, by a key of the file; a plane which weighs 0 is not read; sizes in metres: equal for the textures (whether theirs skip a plane was not verified), **the rule noise still stretches down a wall**; cost +0.2 to +0.3 ms of scene pass where the rock fills a 1280 × 720 view (§ Cost), theirs not measured |
| Rays (reflections, global illumination) | the full material | the full material (HDRP) | a grey dielectric: **below both** |
| Far cost | runtime virtual texture: independent of the layer count | per pixel | per pixel, a layer skipped where its mask is 0 |
| Which layer lies at a point, asked by the CPU | the painted weights; a graph-placed layer through a GPU readback | the painted alpha maps only | the rule itself, evaluated in C++ (`LayerRules::weights()`), no readback: equal or better for a rule; the painted masks through the terrain's CPU copy (`masksAt()`, not run yet) |

What closes the gaps is in the item `multi-layer-splat-material`: a brush and finer masks, the relief chain, the rays, the wetness modifier.

## Known gaps

- **No ray-tracing export**: `Interface`'s default answers (a grey dielectric). A ray-traced reflection or bounce
  of a layered ground has no colour of its own.
- **The slices stay in memory** after the upload (doc 62 § Known gaps): 12 MiB of RGBA per layer at 1024² for the
  three arrays.
- **No live tuning**: the numbers are in the block for it, the console command is not written (to be proposed).
- **No reload of the file**: the arrays are found by name once created; a changed file needs a new launch.
- **The noise is read on the world's X and Z**: it stretches down a vertical face, and it does not move with an
  object (written for a terrain). A triplanar layer does not change it: only its textures are projected.
- **A triplanar layer is read at the world position**: on an object which moves, its picture stays in the world
  and slides over the object. Written for a terrain and for what does not move; a projection in the object's own
  space is not written.
- **Where two or three planes weigh, a triplanar layer is softer**: a pixel is then the weighted average of
  reads which do not match, and an average loses contrast. Measured by the macOS run on the testbed's terrain,
  15 m from faces of 58° (`docs/rundb/2026-12-29-apple-m6-layered-material-triplanar-validation.md`): local
  contrast 21.3 → 14.2 % on a face whose slope points between X and Z (both upright planes weigh the same
  there), 32.7 → 26.5 % and 20.6 → 16.7 % on two faces which mostly face one axis (part of the figures of before
  was the stretch itself). The offset cannot remove it on a diagonal face. What would: choosing between the planes
  by the HEIGHT of the texels, as the borders of the layers are (`emCover`), instead of a plain average: not
  written, to be proposed. Unreal Engine 5's world-aligned functions and Unity HDRP's triplanar are weighted
  averages too, as far as their documentation is remembered (a contrast input narrows the transition in Unreal's):
  not read again for this lot, so "equal" here is not a verified claim.
- **A wall shows the image of its layer upright, and its repetition with it**: on the testbed's rock, 45 m from
  a face, the 16 m tile repeats every 150 pixels of a 720-pixel view (0.21 of its height: the near scale alone;
  by that pitch the far one, 80 m, begins to show from about 59 m and is alone from about 118 m), and a light-to-dark step across that image draws regular
  upright bands (both peers saw them and proved them to be the image, not a seam between planes). The coordinates
  hid it by stretching. What removes it is the repetition lot (a third scale, a stochastic tiling), or an image
  without such a step.
- **The cost of a triplanar layer is measured at 1280 × 720 on one device only** (§ Cost): not at the owner's
  screen size, not on the unified-memory device, not on the Windows ones.
- The offset of the planes (0.45) was judged by the owner on the screen, on the testbed's terrain, the rock read
  on the coordinates then triplanar at the same place 15 m from a face of 58° (2026-12-29: "non c'est beau !", to
  "do you want anything adjusted?"): kept. It stays one constant for every material, not a key of the file.
- **A material written twice in a stack has its slices twice on the GPU** (the rock of the cliffs and of the
  summits): the layers have no slice index of their own.
- **`getTextureMemory()` lists no owner for the three arrays**: its material part walks the standard materials only
  (found by the macOS run). The arrays are in its textures and in its total.
- **The C++ side of the rules reads no height map**: its shares are exact inside a layer, approximate across a
  border (§ The rules asked in C++). It also reads the exact slope of the point it is given, where the fragment
  program, far away, reads the slope of the relief's level of detail; and it reads every octave of a noise unless
  it is given a footprint.
- **Nothing but a planting asks the rules yet**: the physics and the sounds still read the ground layer's physical
  material everywhere (one contact material per surface).
- **`weights()` with painted masks is run by one caller only**, the testbed's forest (doc 64 § Proof: 7 892 nodes
  refused under two painted rectangles, no tree inside them in the picture). The console command answers the rules
  alone, so the agreement of the two sides is seen on that picture, not measured point by point as the rules' was.
- **Verified on macOS (Apple M6, MoltenVK) and on Windows (NVIDIA and Intel)** up to the noise, the far scale and
  the variation (`83b13e6c`: builds, gate, the terrain drawn with both grounds, 0 validation error, the cost). Not
  run there: the refusals of the new keys, a material written in GLSL which asks for `ViewSize` (compiled only), a
  cold texture cache. An array of five 1024² layers is 6.68 MiB on the NVIDIA devices, 6.72 MiB on the Apple one,
  7.75 MiB on the Intel one: not explained.
- **`LayerRules` in C++ verified on macOS (Apple M6) and on Windows (RTX 3500 Ada)** at `b2469f5d` (2026-12-29, the
  two run files named at the top): the same forest to the tree on the three OS (678 199 trees in 18 173 cells,
  woodland threshold 0.405808, 520 660 nodes left bare by the ground; 682 602 / 13 046 / 0.485292 / 0 with the
  ground `ground=mud`), the same eight answers of `getLayeredMaterialLayersAt()` to five printed digits, 0 validation
  error. Not run there: the Intel device on Windows, a Debug run, the costs. The painted masks: verified on macOS
  and on Windows (NVIDIA and Intel) at `efdda897` (doc 64 § Known gaps).
- Not run: AMD; a device without block compression; the forward lane without bindless textures; a cutout written
  in GLSL on the Intel device since `SurfaceProgram`.

## Traps

- A new material class must override `Interface::codegenIdentity()` (two files of one class must not share a
  program) and be added to FOUR places: `Material::Types` (`Materials.hpp`), `getStoreMaterial()` and
  `storeMaterialClass()` (`StoreMaterial.cpp`), the container registration (`Resources/Manager.cpp`), the template
  guard (`tools/template-guard/TemplateInstantiation.cpp`).
- `AbstractSurface::usingPrimaryTextureCoordinates()` only looks at the coordinates with `TextureEnabled` raised:
  a class which samples textures raises both flags, or the vertex stage gives no UV and the program fails to link.
- **A change of a function of `LayerRules` is a change of its twin**: the GLSL text and the C++ under it are kept in
  the same order of operations, and the agreement is measured (the sphere of the proof), never assumed.
- The terrain's `getNormalAt()` is an interpolated normal, NOT of unit length (base `VertexFactory::Grid`):
  `LayerRules::weights()` normalizes what it is given.
- **A triplanar layer reads `dFdx` / `dFdy` of the world position once, outside every branch**, like the
  coordinates: its planes are read inside branches (`planes.x > 0.0`), where a derivative is undefined.
- **The tangent frame of a geometry is not always right-handed**: where a mesh mirrors its texture,
  `cross(N, T) = −B` (seen on the top of a store crate, 2026-12-29). `emReadPlanesNormal()` only uses the frame's
  transpose as its inverse, which holds for both hands; it would not for a frame whose tangent and bitangent are
  far from a right angle (a strongly sheared texture: not met, not tested).
- **The three frames of the planes are written twice** (`emReadPlanes()` for the albedo and the data,
  `emReadPlanesNormal()` for the normal): a change of one without the other shows as a relief lit from the wrong
  side on one plane only. The box of the proof (coordinates equal to the projections) is the detector.
- A feather of 0 is a division by a floor (`max(feather, 1e-6)`), a hard edge: never a division by zero.
- `SliceSources` (the images of one layer at the slice size) keeps pointers into a vector reserved once: it refuses
  a seventh entry instead of growing.
- The slices are written with the base's `Pixmap::copyChannel()` and `fillChannel(Channel, value)`: `copyChannel()`
  refuses a channel the source has not (a grey image has one, named red), so the channel asked of an image is first
  brought to one it has (`readableChannel()`).
