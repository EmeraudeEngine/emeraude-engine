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
> `docs/rundb/2026-12-29-multi-layered-material-triplanar-validation-on-windows.md`; the wetness:
> `docs/rundb/2026-12-29-rtx-3070-ti-layered-material-wetness.md`; what the rays see:
> `docs/rundb/2026-12-30-rtx-3070-ti-layered-material-seen-by-the-rays.md`; the relief as geometry:
> `docs/rundb/2026-12-30-rtx-3070-ti-layered-relief-as-geometry.md`.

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
| Named by a console command | whatever finds the class from the name with `Material::storeMaterialClass()` (`setGround()`, `createScene()`: graphics doc 46). Run on 2027-01-01 with `Grounds/TerrainLayers` |
| Given by code | `container< Material::LayeredResource >()->getResource(name)`, to anything which takes a `Material::Interface` |

## The file

```json
{
	"SliceSize": 1024,
	"BlendDepth": 0.2,
	"FarTileSize": 0.08,
	"Variation": { "Amplitude": 0.18, "Scale": 220, "Octaves": 3, "Seed": 3 },
	"Wetness": { "Sheet": { "Depth": 0.2 }, "Rule": [
		{ "Type": "HeightAboveWater", "Waves": 3, "Min": -100000, "Max": 0.4, "FeatherMax": 0.5,
			"Noise": { "Amplitude": 0.25, "Scale": 12, "Seed": 9 } }
	] },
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
| `Type` (term) | what the band is measured on | `Slope` (degrees from the horizontal, world normal of the geometry), `Altitude` (world Y, metres), `Noise` (a noise of the material, 0 to 1) or `HeightAboveWater` (metres above the level at rest of the scene's sea, negative under it; § The wetness) | mandatory |
| `Min`, `Max` (term) | the band where the term is 1 | two numbers, `Min` ≤ `Max` | mandatory |
| `FeatherMin`, `FeatherMax` (term) | the width over which the term falls to 0 below `Min` and above `Max` (smoothed) | 0 or more; 0 is a hard edge | 0 |
| `Noise` (a `Slope`, `Altitude` or `HeightAboveWater` term) | moves what the term measures by up to `Amplitude` either way, in the term's unit: the border leaves the level line | an object: `Amplitude` (0 or more), and the three numbers of a noise | none |
| `Scale`, `Octaves`, `Seed`, `Volume` (a noise: in a `Noise` object, in a term of type `Noise`, in `Variation`) | the size of the largest features in metres; how many finer levels are added; which field it is; whether it is read over the three coordinates of the world instead of X and Z | `Scale` above 0 (mandatory); `Octaves` 1 to 4; `Seed` 0 to 65535; `Volume` true or false | 3 octaves, seed 0, over X and Z |
| `Variation` | lightens and darkens the colour of the whole stack by up to `Amplitude`, following a noise | an object: `Amplitude` 0 to 1, and the three numbers of a noise | none |
| `FarRepeat` (layer) | a second, larger scale for the layer, drawn where its tiles become small in the picture | above 0 and under the layer's `Repeat` | none: one scale |
| `Wetness` | where the surface is wet, whatever the layers gave there: darker, and smoother out of the water (§ The wetness) | an object which holds a `Rule`, an array of 1 to 8 terms | none: nothing is wet, and the program is the one of before |
| `Waves` (a `HeightAboveWater` term of the `Wetness`) | how many root-mean-square heights of the waves, where the pixel is, the water reaches above its level: the term measures the height above that reach (§ The wetness which follows the waves) | 0 to 16; refused in a layer's rule and in a term of another type | 0: above the level at rest |
| `Sheet` (in `Wetness`) | the sheet of water a wave leaves just above itself: smooth, and flat over the relief | an object: `Depth` (metres above the surface of the sea over which it fades, above 0, 4 at most; mandatory), `Roughness` (0 to 1) | none; `Roughness` 0.08 |
| `ReliefDepth` (layer) | how deep the layer digs a mesh-shading surface, in metres: it replaces what the layer's material gives (§ The relief as geometry) | 0 to 10 (`LargestReliefDepth`); 0 = the layer digs nothing | the `Scale` of the height map of the layer's material × the metres of one unit of the surface's coordinates |
| `ParallaxIterations` | how many layers the march of the parallax of the stack reads at a grazing view (§ The parallax of the layers); a quarter of it facing the surface | 0 to 64 (`Graphics::ReliefMarchMaxLayers`); 0 = no parallax; a fractional number is truncated (`FastJSON::getValue`) | the engine-wide `Core/Graphics/Texture/POMIterations`, read when the material is created |
| `Porosity` (layer) | how much water the layer takes, which is how much a wetness darkens it | 0 to 1 | derived from the layer's roughness and metalness, per pixel |
| `FarTileSize` | the size of a tile, as a share of the height of the view, under which the far scale is drawn alone; the two are mixed up to twice that size | 0.005 to 1 | 0.08 |

- Layer 0 is the ground: drawn everywhere, a `Rule` on it is ignored with a warning. The layers above cover it in
  the order of the file: the last one written is on top.
- Several terms of one type are allowed in a layer. A layer which must lie in two places (the rock of the cliffs AND
  of the summits) is written twice: a slice is then duplicated in the arrays (the texture cache holds it once on
  disk, the GPU twice).
- **A noise** is a field of values from 0 to 1 (0.5 on average) read at the WORLD position: it does not follow
  the object. Over X and Z, the default, it is the same all the way down a vertical face and draws streaks there;
  **`"Volume": true`** (owner, 2026-12-30: "Clé par bruit, plan par défaut") reads it over X, Y and Z, for the
  noise of what lies on walls (the border of a rock placed by the slope). A volume reads eight corners an octave
  where the plane reads four: only the noises which ask for it pay. Two noises written with the same `Scale`,
  `Octaves`, `Seed` and `Volume` are ONE field, computed once per pixel: give the same numbers to terms whose borders must move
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
layer's; a slice has one), and for a triplanar layer any scale of the coordinates (its tile is given in metres). The height of the material decides the borders and, on a mesh-shading surface, digs the geometry by the `Scale` of
its height map (§ The relief as geometry, 2026-12-30). The parallax of the layer's material is not drawn, nor its
count of iterations read: the stack has ONE parallax, over the mixed relief of its layers (§ The parallax of the
layers, 2026-12-30).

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

The material set holds the block at binding 0 and the three samplers at 1 to 3 (fragment stage; the block and
the data array are also declared for the task and mesh stages, which read the heights of the layers). The block is an
array of `vec4` (`emLayered[]`, std140), written once at the load:

| Word | Content |
|---|---|
| 0 | `(BlendDepth, layer count, FarTileSize, 2 × FarTileSize)` |
| then, with a `Wetness` | `(film fade, sheet depth, sheet roughness, crest factor)`: `LayeredResource::WetFilmFade` 0.05 m, the `Sheet` (depth 0 without one), `SheetCrestFactor` 4; then the words of the terms of its rule, as a layer's: `(Min, Max, FeatherMin, FeatherMax)`, for a term with `Waves` `(Waves, 0, 0, 0)` and, for a term moved by a noise, `(Amplitude, 0, 0, 0)` |
| then, per noise | `(1 / Scale, Octaves, Seed, 0)` |
| then, with a `Variation` | `(Amplitude, 0, 0, 0)` |
| then, with a triplanar layer | `(plane offset, 0, 0, 0)`: `LayeredResource::TriplanarPlaneOffset`, 0.45 |
| then, with a `Wetness` | `(darkest factor, roughness share, porosity start, porosity end)`: `WetDarkestFactor` 0.2, `WetRoughnessShare` 0.5, `PorosityRoughnessStart` 0.5, `PorosityRoughnessEnd` 0.9 |
| then, per layer | `(scale.x, scale.y, normal scale, far scale over the near one)` (the scales of a triplanar layer are per metre: `1 / TileMetres`) followed, per term, by `(Min, Max, FeatherMin, FeatherMax)` and, for a term moved by a noise, by `(Amplitude, 0, 0, 0)` |

Then, with a `Wetness`, one word `(Porosity, 0, 0, 0)` follows the first word of each layer (−1, `DerivedPorosity`, for a layer which does not give it).

Then, with a relief (a layer with a height map; § The relief as geometry), at the END of the block: one word
`(Scale of the height map, ReliefDepth, 0, 0)` each time a layer is laid (one of the two is 0; a layer laid by its
rule and painted by a mask has two), then the word which bounds them, `(deepest Scale, deepest ReliefDepth, 0, 0)`,
then the word of the parallax, `(count of layers of its march, 0, 0, 0)` (§ The parallax of the layers; the
creation writes the engine-wide count there when the file gives none).

At most 3 + 8 + 16 × (1 + 2 × 8) = 283 words without a wetness, 283 + 2 + 16 + 3 × 8 = 325 with one (a term
which follows the waves takes a third word), 2 × 16 + 2 = 34 more with a relief: 359 words, 5744 bytes (the limit of a shared buffer region is about 21 KiB, doc 05). The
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
for `TangentFrame`, one with a `Wetness` or with a term `HeightAboveWater` for `SeaLevel` (`i.sea`, doc 46), one
whose wetness has a `Sheet` or a term with `Waves` for `SeaWaves` (the four `emSea…` functions, doc 46), one
with a relief and a triplanar layer for `ReliefOffset` (`i.reliefOffset`, § The relief as geometry), one with a
relief for `ViewDirection`, `TangentFrame` and `ReliefView` (`i.relief`, `i.metresPerUV`; § The parallax of the
layers).

### The noise (owner, 2026-12-29: "Les deux", the moved band and the `Noise` term)

Written only when the material holds a noise (`LayerRules::noiseFunctionsGLSL()`):

- `emHash(ivec2 cell, uint seed)`: pcg2d (M. Jarzynski, M. Olano, "Hash Functions for GPU Rendering", JCGT 9(3),
  2020), integer arithmetic up to its last line, which keeps the 24 high bits: the same number is computed in
  C++, bit for bit (`LayerRules::hash()`). The same family as the shore foam of the standard material
  (`sfHash`), which has no seed.
- `emValueNoise(p, seed)`: the four corners of the cell, smoothed.
- **A volume** (`"Volume": true`, 2026-12-30) has its own three functions, written only when a noise of the
  material is one: `emVolumeHash(ivec3 cell, uint seed)` is pcg3d of the same paper (the same last line: 24 bits,
  `LayerRules::volumeHash()` in C++), `emVolumeNoise()` the eight corners of the cell, `emVolumeField()` the same
  sum of octaves over `i.worldPosition` (2.03 times finer each; the offset between two octaves is (17.1, 11.3,
  5.7), the plane's two numbers on X and Z). Its `metres` is `emVolumeMetres`, what a pixel covers of the SURFACE
  (the derivatives of the three coordinates): on a wall seen from the front the plane's `emMetres` is near 0.
  Which of the two a field calls is written in the program, not read in the block: its word stays
  `(1 / Scale, Octaves, Seed, 0)`.
- `emField(position, metres, field)`: up to four octaves (2.03 times finer each, half the weight), normalized, then
  stretched by 2 around 0.5 and clamped. `metres` is the ground one pixel covers (`dFdx` / `dFdy` of the world
  position, taken once at the top): an octave whose cell falls under a pixel fades to 0.5 instead of sparkling, so
  far away a moved band comes back to its level line and a `Noise` term to the value 0.5.
- Every field of the material is computed ONCE at the top of `surface()` (`emField0`…), whatever the layers which
  read it; a term reads `emBand(emAltitude + amplitude × (2 × emFieldN − 1), band)` or `emBand(emFieldN, band)`.
- Unreal Engine 5: a noise node or a noise texture added to the height or to the layer weight in the landscape
  material graph, by hand; its noise node reads the world position in three dimensions, and its documentation
  warns of its cost and advises a baked texture (a volume here is one key of the file, paid by the noises which
  ask for it: equal). Unity HDRP: nothing built in (a custom shader graph). The rule tools of large terrains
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
  planes of a slope mix between 27° and 63° from an axis. It is a constant of the engine in the block, not a
  number of the file: the live tuning (§ The live tuning) does not reach it.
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
- **The rule noise is not triplanar** (owner: "Textures seulement, bruit ensuite"): only the three textures of the
  layer are projected. A noise which must not stretch down a wall is a volume (`"Volume": true`, § The noise).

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

### The wetness (owner, 2026-12-29: "Lagarde 2013, empirique")

Owner decisions, 2026-12-28: the wetness is a MODIFIER laid after the blend, not a layer; two steps, the fixed band
first, then the film which follows the waves. 2026-12-29: the look ("Plage réaliste, je juge à l'écran"), the model
("Lagarde 2013, empirique"), the porosity ("Déduite de la rugosité + clé par couche") and where it comes from
("Terme "hauteur au-dessus de l'eau", niveau donné par la scène"). On the screen, the same day, the ground under the
water darkened too and not made glossier: "Non c'est très bien en dessous de l'eau aussi".

- **The model** is S. Lagarde's, "Water drop 3b - Physically based wet surfaces" (2013,
  <https://seblagarde.wordpress.com/2013/04/14/water-drop-3b-physically-based-wet-surfaces/>), an empirical fit of
  H. W. Jensen, J. Legakis, J. Dorsey, "Rendering of Wet Materials" (1999) and of Lekner and Dorf's measurements:
  water in the pores keeps the light inside the material, which darkens and saturates it, and a film of water
  smooths what the light meets first. With `wet` the wetness of the pixel (0 to 1) and `porosity` what the layers
  gave there:
  - `factor = mix(1, 0.2, porosity)`;
  - `albedo *= mix(1, factor, wet)`;
  - `roughness *= mix(1, factor, 0.5 × film)`, `film` being `wet` out of the water and 0 under it;
  - the reflectance at normal incidence and the normal are not touched (the film which flattens the normal is the
    second step).
- **The porosity** of a layer is its `Porosity` when the file gives one; otherwise it is derived per pixel from what
  the layer's data texture holds there: `clamp((roughness − 0.5) / (0.9 − 0.5), 0, 1) × (1 − metalness)` (Lagarde's
  `saturate(−2.5 × gloss + 1.25)`: a smooth or a metallic surface takes no water). It is mixed by the cover of each
  layer like every other value, so a border between a sand and a rock has the porosity of what shows.
- **Where**: the rule of `Wetness`, a product of terms like the rule of a layer. Its usual term is
  `HeightAboveWater`: the world Y of the pixel minus the level AT REST of the scene's sea, in metres (`Min`, `Max`,
  the feathers and the amplitude of a noise are metres too). Without a sea in the scene the term gives 0: nothing is
  wet. Any other term may multiply it (a slope, a noise for puddles, later a painted mask). A layer may use
  `HeightAboveWater` in its own rule as well (a sand which follows the sea rather than an altitude).
- **Under the water** the ground is wet (darker) and keeps its roughness: a film of water in the air is what
  smooths a wet sand, and there is none under the sea; the smoothing fades over `WetFilmFade` (5 cm) under the level.
  ⚠️ A water whose colours were tuned over a DRY ground changes look when that ground darkens: the testbed's
  turquoise shallows turned grey-green (the owner saw both and kept the darkened ground).
- **Where the level comes from**: `seaLevel` of the VIEW uniform block (x = the level at rest, y = 1 with a sea),
  written each frame from `Scene`'s sea level interface (`Scene::updateVideoMemory()`, `Graphics::ViewSea`); the
  surface program copies it to `i.sea` when the material asks for `SeaLevel`. 16 bytes per view, no texture. It is
  in the view block and not in the sea's part of the light block (`Scenes::SeaLight`) because a material's
  `surface()` also runs in programs which have no light.
- **Computed only near the water**: the rule of the wetness is written BEFORE the layers, behind a bound,
  `emMayBeWet` (`LayerRules::WetnessText::bound`): false in a scene without a sea, and outside the band of every
  term `HeightAboveWater` widened by its feathers and by the amplitude of its noise (a noise moves a measure by its
  amplitude at most: `emField()` answers 0 to 1). Where it is false the wetness is 0 without reading anything; a
  noise which the wetness ALONE reads is not computed there (`LayerRules::fieldsGLSL()`: it is 0.5 outside the
  bound), and no layer computes its porosity where the wetness is 0. A second condition, `emWetEdge`, narrows it:
  where every term `HeightAboveWater` is 1 whatever its noise gives (inside its band, the amplitude of the noise
  away from both ends: `WetnessText::settled`), a noise which does nothing but MOVE those terms
  (`LayerRules::movesWaterTermsAlone()`) changes nothing and is not computed either: a ground deep under the sea is
  wet without a noise read, and the noise is left to the edge of the band, a strip of twice its amplitude plus the
  feathers. A noise shared with a layer's rule, or with the variation (`LayerRules::readField()`, the readers
  outside the rules), is computed everywhere as before; one read by a term of another type of the wetness, wherever
  the surface may be wet. A wetness without a term `HeightAboveWater` has no bound: everything is computed
  everywhere. Without it the first
  form cost the same far from any shore as on it (§ Cost).
- **A material without a `Wetness`** generates the `surface()` of before, character for character (no porosity is
  accumulated, no word is added): its `codegenIdentity()` does not change. Every program which declares the view
  block did gain the member `seaLevel` on 2026-12-29: each was compiled once more on its first launch.
- **Refused**, each traced with the material's name: a `Wetness` which is not an object holding a `Rule`; a rule
  which is not an array of 1 to 8 terms (a wetness without a term would wet everything); a term refused like a
  layer's; a `Porosity` outside 0 to 1. A `Porosity` in a material without a `Wetness` is a traced warning.
- Unreal Engine 5: nothing built in; the wet shore is written by hand in the landscape material (a height against
  the water's, a darkened base colour, a lowered roughness), and its Water plugin does not wet the landscape. Unity
  HDRP: a wetness DECAL placed by hand (darker, smoother), unrelated to its water system. Here: a key of the file,
  placed by the scene's own sea, laid over any layer. **Equal in look at this step (a fixed band), above both in
  that nothing is placed by hand**; the wetness which follows the waves (below) is above both.

### The wetness which follows the waves (owner, 2026-12-29: "les deux")

Asked on the screen, in front of the fixed band: "Est-ce qu'on peut rendre le niveau du mouillage dynamique en
fonction des vagues ?". Two levels were proposed and both taken: the height of the band follows the state of the
sea where the pixel is, and the gloss follows each wave. Three decisions the same day, each against a refused
alternative:

- **"Portée des vagues dessinées"** — the band rises by what the DRAWN waves reach, not by a run-up law of coastal
  engineering (Stockdon et al. 2006 was refused: it needs a beach slope and a wave period the scene does not
  state, and it would wet a ground the drawn water never touches), nor by the wind alone (a sheltered bay would be
  as wet as the open shore). A term `HeightAboveWater` with `"Waves": k` measures
  `height above the level at rest − k × σ`, σ being the root-mean-square height of the waves over the pixel, in
  metres. The surface of an FFT ocean is Gaussian: it stays under `3 σ` 99.7 % of the time, so `"Waves": 3` wets
  what the waves reach. σ is exact, not fitted:
  - per cascade, in the open sea: `sqrt(2 Σ |h₀(k)|²)` over the spectrum the cascade was built from
    (`OceanWaves::rootMeanSquareHeight()`, filled at each `uploadSpectrum()`; the time average of
    `|h₀(k) e^{iωt} + conj(h₀(−k)) e^{−iωt}|²` is `|h₀(k)|² + |h₀(−k)|²`, and Parseval sums it). It follows the
    wind, the fetch and the depth like the waves do;
  - over the pixel: `σ = length(weights × σ_cascades)`, `weights` being what the water keeps of each cascade there:
    1 in the open sea, the sheltered share where the land shelters it (the shelter map of doc 61, one texture
    read). A lake of the testbed's `terrain` keeps 0 / 0.3 / 1 of the three cascades: its band rises less.
- **"Une fonction moteur partagée"** — where the surface of the sea stands is read by ONE pair of GLSL functions,
  `emSeaCascadeWeights()` and `emSeaRise()` (`Graphics::SeaWavesGLSL`, `Effects/Shared/SeaWavesGLSL.hpp`), declared
  once per program (`Saphir::LightGenerator::declareSeaWavesFunctions()`): the light of the sun under the sea
  (`LightGenerator::seaLightCode()`, the caustics' light path) calls them, and so does a material which asks for
  `SeaWaves` (`SurfaceProgram`, doc 46). A copy inside the layered material was refused: two readers of one sea
  drift apart. What they read comes from the VIEW block for a material (`seaWaves[5]`, 80 bytes per view, beside
  `seaLevel`; `Graphics::ViewSea::waveWords()`, written from `Scene::viewSea()`, which copies what
  `Scene::syncSeaLight()` last noted under its mutex) and from the light block for the light, the same numbers.
- **"Brillance + normale aplanie"** — the sheet of water: where the ground stands just above the surface of the sea
  AT THIS INSTANT (`above = height above the level at rest − emSeaRiseAt(xz)`), the roughness goes to the sheet's
  (`Roughness`, 0.08) and the tangent-space normal to (0, 0, 1), by
  `sheet = wet × smoothstep(−0.02, 0, above) × (1 − smoothstep(0, Depth, above))`. Nothing under the surface (the
  2 cm, `SheetUnderFade`, are hidden by the water itself). No drying in time: the sheet is where the wave is, it
  leaves no trail (a trail needs a state per pixel of ground, a texture which follows the shore: refused for this
  step). The film of the fixed band (the roughness lowered out of the water) now ends under the surface of the
  instant near the level, and under the level at rest elsewhere, the two being the same far from it.

What is read, and where (the cost is bounded by height, like the fixed band's):

| Read | Where | Cost |
|---|---|---|
| `emSeaOpenWaveHeight()`: `length(σ_cascades)`, the most σ is anywhere | everywhere | no texture |
| the weights and σ of the pixel | at the edge of the band (`emWetEdge`, whose bounds are lifted by `Waves × σ_open`) and within `SheetCrestFactor × σ_open` (4: 6 pixels in 100 000 of a Gaussian surface are beyond) of the level, plus the sheet's depth above and the film's fade below | 1 read of the shelter map |
| the surface of the instant, `emSeaRiseAt()` | within `4 σ` of the level (σ of the pixel now: narrower in a sheltered water), the same margins, where the pixel is wet | 3 reads of each cascade the sea's finest cell can show, 6 with the default ocean (three passes of two: the lattice point which lands over the pixel is found by two fixed-point steps, as the light path does) |

⚠️ **The ground must place the surface where the MESH draws it** (2027-01-02, defect: behind a wave which drew back, a
pale band of sand 2 to 12 pixels wide followed the waterline of `terrain`). The sand there took itself for more than
2 cm under the surface, so it got no sheet, and the darker wet sand began further inland. Two causes, proven on waves
frozen by the pause, the mistaken sand painted red:
- **one fixed-point step was not enough** on the steep face of a wave: the lattice point found was not the one which lands
  over the pixel;
- **the 8 m cascade is not in the surface drawn.** Its texel is 3 cm, the finest cell of the mesh 50 cm:
  `ocCascadeWeight()` fades it out, and it only shades the water. `emSeaRise()` counted its height.

`emSeaRise()` now takes two steps and weighs each cascade by what the finest cell shows (`1 − smoothstep(2 texels,
4 texels, cell)`, the mesh's own rule). Over 18 frozen waves, the mistaken pixels went from 526 to 31, of which 21
are sand truly under water, seen through it. Following the flat triangles of the mesh exactly gained nothing more.
The reads are the same number (3 passes of 2 cascades instead of 2 of 3). Tested and ruled out on the way: the
screen-space effects, the shadow maps, the temporal anti-aliasing, a frame of lag. Run
`2027-01-02-rtx-3070-ti-pale-sand-behind-the-waterline`. Checked on macOS and Windows at 12 frames per second, pictures
of 60 with a pale band: 11 before and 3 after (thin lines, another defect), 15 and 0; no cost either (runs
`2027-01-02-apple-m6-histogram-metering-and-wet-sand` and `2027-01-02-rtx-3500-ada-histogram-metering-and-wet-sand`).

A sea at rest, or a scene without one, gives σ = 0 and no texture slot (`0xFFFFFFFF`): the band is the fixed one and
no sheet is drawn, without a read. In a program without the bindless table (an unlit instance) the four functions
answer the same zeros.

**Refused**, traced with the material's name: `Waves` in a term which is not `HeightAboveWater`, or in the rule of a
layer (a LAYER which moved with the sea state would move the forest and every placement the C++ twin gives: the
wetness alone follows the waves); `Waves` outside 0 to 16; a `Sheet` which is not an object, without a `Depth`, or
whose `Depth` is not above 0 and 4 at most; its `Roughness` outside 0 to 1.

Unreal Engine 5: the Water plugin gives a material its `WaterInfo` texture (the water's height and depth around
the camera) and Gerstner waves to evaluate again in the landscape material; a wet band which follows the waves is
written by hand from them, and nothing derives its height from the sea state. Unity HDRP: the water surface can be
sampled from a script (`WaterSearch`), not from a Lit shader; its "deformation" and "foam" masks do not wet the
ground. **Here: one key and one object of the file. Above both**, for a cost bounded to a strip around the shore
(§ Cost).

### The relief as geometry (owner, 2026-12-30)

Owner decisions: "J'aimerais qu'on rétablisse le MeshShader pour le multi-couche en suivant alors le merge des
différentes couches de relief dispo", "avec le system de fallback qu'on avait prévu"; then "Mêmes parts que la
couleur", "Du matériau, clé pour corriger", "Mesh shader d'abord".

On a mesh-shading surface (saphir doc 21: a terrain's detail window, a displaced grid) the stack moves the
vertices, as a standard material with a height map does. `LayeredResource::generateSurfaceDisplacementCode()` gives
the mesh stage one function, generated by `finalize()` beside `surface()`: `float emLayeredRelief(EmReliefInput)`,
how deep the stack digs under the surface at a vertex, in metres.

- **The merge: the shares of the picture.** Each layer digs `(1 − height) × its depth`. These depths are mixed
  layer after layer by the share `emCover()` gives the layer: the same masks, read from the same words of the
  block, in the same order as `surface()` (the painted layers last). The height carried to the next layer is mixed
  too. So a border lies where the picture puts it, and a relief stays inside its layer (§ Proof).
- **The depth of a layer** is the `Scale` of the height map of its material × the metres of one unit of the
  surface's coordinates, what `StandardResource` digs with the same file: on a terrain of 8 m a unit, 0.01 is 8 cm
  and 0.03 is 24 cm. A triplanar layer takes the same metres, not its tile. The key **`ReliefDepth`** replaces it,
  in metres, from 0 to 10; 0 = the layer digs nothing. A value outside, or which is not a number, refuses the layer
  (and the material). These bounds, and the next three defaults, are the session's, stated to the owner:
  - a layer whose material has no height map digs nothing: it keeps the neutral height (0.5) for its border, and a
    `ReliefDepth` written on it is ignored with a `[Warning]`;
  - only the NEAR scale of a layer is read: where its far scale shows, the relief is a few pixels deep;
  - a triplanar layer reads its height through the planes of its picture (`emHeightOnPlanes()`).
- **What a vertex reads.** A mesh stage has no derivative. The level of the height map follows the distance to
  the next vertex (`emHeightAt()`: `reach × scale × texture size`), as the relief of a standard material does. The
  measures of the rules are taken at the vertex, at its place BEFORE the relief: the slope from the normal of the
  base surface in the world, the altitude, the noises with the vertex spacing as their footprint
  (`LayerRules::vertexFieldsGLSL()`, only the noises a layer's rule reads), the painted masks through
  `hfMasksOver(xz, spacing)` (`Saphir::Generator::declareHeightfieldVertexMasks()`; zeros on a flat grid), the sea
  through the view block when a layer's rule reads `HeightAboveWater` (`LayerRules::layersReadWater()`).
- **The fallbacks.** No layer has a height map, or every `ReliefDepth` is 0: `reliefDepth()` answers 0, no relief
  text is generated, and a terrain cancels its detail window (the log line "no detail window, the material has no
  relief. The CDLOD draws the whole ground."). A device without `VK_EXT_mesh_shader`: no detail window either (the
  log line "no detail window, the device has no mesh shader. The CDLOD draws the whole ground, its relief is the
  parallax of the material.", `TerrainResource::prepareDetailWindow()`, 2026-12-30; before, nothing said why): the
  parallax of the layers draws the whole relief (§ The parallax of the layers). A caller which gives no place in
  the world: a traced `[Error]`, no relief.
- **`reliefDepth(metresPerCoordinate)`** (the contract of `Material::Interface` now takes the metres of a unit of
  the coordinates, and answers metres) is the DEEPEST layer: it sizes the band where the relief is geometry and
  lowers the ray-tracing proxy of a terrain. The task stage bounds a tile by the same value, read from the bound
  word (`generateSurfaceReliefBoundsCode()`: `max(word.x × metresPerUV, word.y)`); the stack gives no handover
  distance, a flat grid draws its whole relief as geometry.
- **Between 4 and 2 pixels of depth** the geometry fades (the depth is multiplied by the geometry share of the
  surface) and the parallax of the layers takes what it leaves, down to 1 pixel of depth, as the parallax of a
  standard material does (§ The parallax of the layers; until 2026-12-30 nothing took it but the normal maps).
- **A triplanar layer stays on its relief.** A pixel reads a triplanar layer at `i.worldPosition + i.reliefOffset`,
  its place before the relief, where the vertex read the height. `i.reliefOffset` is `Requirement::ReliefOffset`
  of `SurfaceProgram`: the mesh stage hands it as the smooth varying `emSurfaceReliefOffset`
  (`Material::SurfaceReliefOffsetVarying`) to a material which asks for it
  (`Interface::pixelsReadSurfaceReliefOffset()`: a stack with a relief and a triplanar layer); zero everywhere
  else. Read at the moved position, a side of the relief showed the top plane of the projection as vertical
  streaks (found on the first pictures, 2026-12-30). The rules of the pixel are still measured at the moved
  position: at most the depth of the relief away, not separable in a picture.
- **The shadow maps take the same mesh stage.** A material whose relief reads the world
  (`Interface::surfaceReliefReadsWorld()`) makes `ShadowCasting::prepareUniformSets()` enable the view set (the
  sea) and the scene-transforms set (the model matrix of the instance) for that program.
- `codegenIdentity()` combines the hash of the relief text with the one of `surface()`: two stacks which differ by
  a `ReliefDepth` alone share the program (a value of the block), two which differ by which layers have a relief
  do not.

⚠️ Two traps of the writing: `step` is a GLSL builtin, never a parameter name (`reach` here); and the block of
the stack has no instance name, which `Declaration::UniformBlock` requires: it is declared in a stage through the
supplied code (`LayeredResource::blockGLSL()`), and `generateSurfaceReliefBoundsCode()` supplies it to the task
stage only (the mesh stage holds it already, with the relief text).

### The parallax of the layers (owner, 2026-12-28: "Chaîne complète"; written 2026-12-30)

The owner's decision of 2026-12-28 (item `multi-layer-splat-material`, "The whole relief chain"): the heights of
the layers are blended with the same weights in the mesh stage and in the parallax; the weights are computed ONCE
before the march, from the position not displaced; the march reads one height per ACTIVE layer and per step.

**Amended on 2026-12-30 and 2026-12-31 (owner: "A : parts du masque seul", then, A measured against the geometry,
"G : hauteur moyennée")**: in the march, a layer which covers IN PART is compared by its height averaged over the
depth of the relief; the mesh stage and the colour keep the fine heights (`emCover()`). Why: § The shares of the
march, below.

The pixel draws the relief of the stack wherever no geometry draws it:

| Where | The share of the relief the pixel draws (`i.relief.x`) |
|---|---|
| A terrain's detail window | what the band of the view leaves: 0 where the relief is more than 4 pixels deep, rising to 1 at 2 pixels (`Graphics::reliefBand()`, handed flat by the mesh stage as `ReliefBand`) |
| The CDLOD of a terrain (beyond the window, or without one) | 1 |
| A device without `VK_EXT_mesh_shader` (macOS through MoltenVK, an Intel integrated GPU) | 1: the whole relief from the first metre |
| A mesh, a surface without displaced geometry | 1 |
| A mesh-shading surface which is not a terrain (a displaced grid) | 0: its geometry draws the whole relief, it hands nothing over |

Everywhere the parallax then ends by the size of the relief on the screen: whole at 2 pixels of depth, gone at 1
(`i.relief.z`, `i.relief.w`: `Graphics::ReliefThresholds`, the terrain's own on a terrain).

- **Two generated pieces** (`LayeredResource::finalize()`, only when a layer has a relief):
  - `marchFunctionGLSL()` writes, before `surface()`, the structure `EmMarch` and `float emReliefBy(EmMarch, vec3
    shift)`: how deep the stack digs `shift` metres away from the pixel on its surface. It is
    `emLayeredRelief()` for a pixel: the same layers in the same order (the painted ones last), the same relief
    words of the block, the same `emCover()`; only the height a layer which covers IN PART is compared by is
    averaged (`marchCoverGLSL()`; § The shares of the march). Where every mask is 0 or 1 the geometry and the
    parallax dig the same relief; where two layers mix, nearly the same (§ Known gaps);
  - `marchGLSL()` writes, at the head of `surface()`, the masks of the layers and the march.
- **The weights, once.** The mask of each layer (its rule, its painted mask) is computed once, at the place of the
  pixel, into `emLaid<rank>`, and handed to the march in `EmMarch.masks[]`. `surface()` mixes its layers with the
  same variables afterwards. A step reads one height per layer whose mask is not 0, nothing else: `emHeightBy()`
  (`textureGrad` of the alpha of the data array, with the gradients of the pixel BEFORE any shift, taken outside
  every branch: the march leaves its loop per pixel) or, for a triplanar layer, `emHeightByPlanes()` (the three
  frames of `emReadPlanes()`, a plane which weighs nothing not read). Only the NEAR scale of a layer is read, as in
  the mesh stage.
- **The march is the one of a standard material** (`StandardResource::generateFragmentShaderCode()`; the two share
  `Graphics::ReliefMarchMaxLayers`, 64, and `Graphics::ReliefMarchRefinements`, 5, in `ReliefThresholds.hpp`): a
  steep parallax (N. Tatarchuk, "Practical Parallax Occlusion Mapping", GDC 2006) over
  `clamp(floor(mix(N, N / 4, view.z) × fade), 1, 64)` layers, then five bisections of the last interval
  (F. Policarpo, M. Oliveira, J. Comba, "Real-Time Relief Mapping on Arbitrary Polygonal Surfaces", I3D 2005), then
  the crossing interpolated in what is left.
- **It runs along a shift on the surface, in metres of the world**, not in texture coordinates:
  `emSlide = −(T × view.x + B × view.y) × deepest × fade / max(view.z, 0.2)` (`i.tangentFrame`, the view in that
  frame; a grazing view shifts by five depths at most). A layer read at the coordinates turns the shift into
  coordinates by `i.metresPerUV` (u along T, v against B: the bitangent points where v decreases); a triplanar
  layer adds it to its place in the world. A layer of each kind is so read at the SAME place, which a march in
  texture coordinates could not give a triplanar layer.
- **Two depths.** The march goes down the DEEPEST depth among the layers which lie at the pixel (`emDeepest`: a
  layer whose mask is 0 does not count), and compares each step with `emReliefBy() / emDeepest`. How far the
  parallax shows follows the depth MIXED by the masks (`emMixedDepth`):
  `fade = i.relief.x × smoothstep(i.relief.w, i.relief.z, emMixedDepth × i.relief.y)`. A grass which digs 80 mm
  ends its parallax nearer than a rock which digs 240 mm, whatever the deepest layer of the stack (the band of
  the GEOMETRY is still sized by the deepest one: § Cost, the leads).
- **The shares of the march** (2026-12-30, 2026-12-31). Until then the march laid a layer as the mesh stage and
  the colour do, by `emCover()` on the fine heights: the mask is a threshold the difference of the two heights is
  compared with. Where a layer thins out over another (a grass over a sand at a shore), that share goes from 0 to
  1 within a few texels, and the relief jumps with it from the depth of one layer to the depth of the other: tufts
  of grass standing several centimetres over a sand which digs 55 mm at its mean height. A parallax cannot draw a
  wall: every pixel of it reads the same texels, and the grass was stretched down the slope into curtains
  (4 steps), into stacked slices (16 steps). Seen by the macOS peer on an Apple M6, reproduced on an Intel
  integrated GPU under Linux at the same pose (`terrain`, body (794.29, ground, 1763.57) looking at (803.5, ground,
  1762.8), and the same 0.8 m over the ground). What isolated it, each one launch at that pose, 4 steps:
  - `BlendDepth` 1 (the widest cover): no curtain; both layers at one `ReliefDepth`: curtains; the grass digging
    nothing: curtains; the SAND digging nothing: none. So the wall is the step of the cover between a deep layer
    and what covers it, not the difference of the two depths in the file;
  - the shares tried in the march, each against the picture the GEOMETRY of an RTX draws at the same pose (mean
    absolute difference of the lower half, 8 bits; two launches of one binary differ by 0.1 to 0.4), at the shore
    and on a slope where the rock lies in part over the grass on a wide area (`rock`, § Proof):

    | Share of a layer in the march | Shore | Rock slope |
    |---|---|---|
    | `emCover()` on the fine heights (until 2026-12-30) | curtains, slices | 7.5, the crests of the geometry |
    | the mask alone (owner's first choice, "A") | clean | **14.5**: a carpet of small bumps, the crests gone |
    | `emCover()` of two layers of one height (the mask sharpened) | clean | 10.9 |
    | `emCover()` on both heights averaged over 1 / 2 / 4 depths of the relief | clean | 8.7 / 9.8 / 10.9 |
    | **`emCover()` on the averaged height of the layer which covers, the fine height below ("G"), over 1 / 2 depths** | clean, 4 and 16 steps | **8.4** / 8.5, the crests back |
    | `emCover()` over a depth of 1; the parallax faded by `(2 m − 1)²` | small teeth left; a flat border over metres | not run |

    The seven other poses of § Proof do not move with the share (within 0.05). The owner chose the first on
    2026-12-30 on the shore alone; the rock slope was measured the day after, and the owner chose "G".
  The march so reads, per layer which lies there: its fine height; where its mask is 1, it replaces what lies
  under (what `emCover()` answers there); where its mask is below 1, `emCover(mask, its averaged height, the fine
  height below, the depth of the blend)`. The averaged height is ONE `textureLod` read (`emBroadHeightBy()`,
  `emBroadHeightByPlanes()` on the three planes of a triplanar layer) at the level of detail of a width:
  `max(ReliefShareReachText × the deepest relief at the pixel, the footprint of the pixel)` in metres, turned into
  texels of a slice laid once per unit, `log2` of it plus `ReliefShareLevelText` (−1: a read between two levels
  averages over two texels of its level, so the texel is half the width), computed once before the march
  (`m.broadLevel`, `m.broadLevelInWorld`); a layer adds the `log2` of its repeats. The height is so averaged over
  the depth of the relief (`ReliefShareReachText`, 1.0), never under the footprint of the pixel: the share cuts no
  wall narrower than the relief is deep while it still follows the broad shapes of the layer (its crests).
  Until 2026-12-31 that height was read by `textureGrad` over the gradients of the pixel widened to that width: an
  anisotropic read at each call of the march, which cost +0.66 ms of scene pass on a rock slope at 4 steps on an
  Apple M6, nearly as much as the whole parallax before (§ Cost). The read at a level gives the same picture
  (against the geometry's: 8.37 for 8.38 on the rock slope, 6.83 for 6.86 at the shore) and, on an Intel
  integrated GPU, takes back 2.5 to 3.3 ms of the 36.8 to 37.5 ms of the scene pass there; a level one higher is
  measurably softer, one lower closer to the curtains, and the averaged height read once per pixel instead of at
  each call was the most expensive form of all (run
  `2026-12-31-multi-layered-parallax-share-read-at-a-level-of-detail`). The colour is unchanged: at the place
  the march ends, the layers are laid by their fine heights. A wall is the geometry's to draw (a vertex every few
  centimetres smooths it): the mesh stage keeps `emCover()` on the fine heights.
- **What is read at the shifted place**: every texture of every layer (`emShiftedUV`, `emShiftedPoint`: albedo,
  normal, data, both scales). **What stays at the pixel's own place**: the rules, the noises, the painted masks,
  the variation and the wetness. A border between two layers does not move with the relief; inside it, the heights
  which shape it are read at the shifted place.
- **The count of layers** is a value of the block (the last word): the key `ParallaxIterations` of the stack, or
  without it the engine-wide `Core/Graphics/Texture/POMIterations`, read by `prepareCreation()` when the material
  is created (0 when the engine is built without its high-quality defaults, 4 with them: doc 07 of saphir), as a
  standard material which sets no count of its own. 0 = no march, the text unchanged. Two stacks which differ by it
  alone share the program. The count a layer's material gives is not read.
- **What the surface program gives** (`SurfaceProgram::Requirement::ReliefView`, doc 46): `i.relief` (x: the share
  above; y: the pixels one metre covers at the pixel; z, w: the two thresholds) and `i.metresPerUV` (exact on a
  terrain, `1 / hfSurface.textureCoordinates.x`; elsewhere measured from the derivatives of the pixel, which
  supposes coordinates of the same scale along both axes). On a terrain's detail window the mesh stage writes the
  flat varying `ReliefBand` (`Material::SurfaceReliefBandVarying`, the name a standard material's parallax reads)
  from the push constant `MeshSurfaceRelief`. It is the sixteenth and last bit of the requirement word.
- **Without a relief nothing changes**: `finalize()` writes the same text as before (§ Proof: the same shader
  binaries). With one, the block grows by a word: every stage which declares it (fragment, mesh, task, the shadow
  programs) has a new text.

The session's choices, stated to the owner (2026-12-30), the decision above leaving them open: a triplanar layer
marches on its planes; the engine-wide count, a key of the stack to change it; the reach on the mixed depth; a
device without mesh shader draws the whole relief by the parallax; no parallax on a mesh-shading surface which is
not a terrain; `ReliefView` is the engine's (a material written in a file cannot ask for it).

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
  painted (doc 64 § Proof). **Since 2026-12-31 `Core.SceneManagerService.getGroundLevel(x, z)` answers the layers
  of the GROUND at a place WITH its masks** (`layers`: per layer its material, `mask`, `painted` and `share`), and
  `paintGroundMask()` paints them live (doc 64 § The brush): a painted layer read back at share 1 where the picture
  shows it. A material reaches its rules without a cast through `Material::Interface::asLayered()`.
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
| `emVolumeHash()` | `LayerRules::volumeHash()` | the same bits |
| `emVolumeNoise()`, `emVolumeField()` | `LayerRules::field()`, for a field which is a volume | the same sums; `footprint` is `emVolumeMetres`. `field()` takes the point of the world: a field over X and Z does not read its Y |
| `emBand()` | `LayerRules::band()` | |
| `emCover()` | `LayerRules::cover()` | |
| `emSlope`, `emAltitude`, the mask of a layer, the stack | `LayerRules::weights({position, normal})` | the normal is normalized, as `i.worldNormal` is |
| `emWaterHeight`, `emWet` (the rule of the wetness) | `SurfacePoint::waterLevel` given to `weights()`, which answers `wetness` | the level at rest: a sea whose surface moves answers its flat level on the CPU too. Not given (or not finite): no sea, `HeightAboveWater` gives 0 |
| `emSeaWaves` (what a term with `Waves` counts) | `SurfacePoint::waveHeight`, given by the caller in metres | 0 unless given (a sea at rest): the CPU has neither the shelter map nor the spectrum. Negative or not finite reads 0 |

The arguments which could be exchanged by mistake are structures with named members (`SurfacePoint{position,
normal}`, `Heights{layer, below}`, a `Vector< 2 >` for the X and Z of a noise): the reading of clang-tidy
(`bugprone-easily-swappable-parameters`) on the first writing, fixed by the signatures.

`weights()` answers, for a world position and a world normal:

- `masks`: per layer, what its rule gives (1 for the ground);
- `shares`: per layer, what it shows once the layers above it are laid; they sum to 1. **No texture is read**: the
  heights are taken as neutral (0.5 against 0.5), so the shares are those of the picture inside a layer and differ
  from it across the border between two layers, over the width of the blend, by what the height maps decide there;
- `dominant`: the layer with the largest share (the upper one of two equal shares);
- `slope`: the angle the rules read, in degrees;
- `wetness`: what the rule of the wetness gives at the point, 0 to 1 (0 for a stack without one). The darkening
  itself needs the porosity, which is in the textures: it is not answered.

It answers WITHOUT any layer (empty `masks` and `shares`) for a stack without a layer, a position which is not finite
or a normal which is zero or not finite: check `shares.empty()` before reading `dominant`. A material which failed
to load holds no layer.

- **Thread**: `LayeredResource::rules()` answers a COPY of the rules (about 4.5 KB, no allocation), taken under the
  lock of the material's values (since 2026-12-31: a live tuning replaces them, § The live tuning); every const
  method of a copy may be called from any thread, and a copy keeps the numbers it took. Take it once for a batch
  of points, never once a point. ⚠️ **Hold the copy in a variable of your own**: `const auto & rules =
  material->rules();` inside a block, then a pointer to it kept after the block, reads a dead object. An
  application did exactly that when the answer became a copy (its planting aborted at a load, not at every
  launch, and no static tool reports it: only a sanitizer's use-after-scope would). The rules are complete when `LayeredResource::load()` has returned, before the
  images are: a consumer which needs them at once loads the material synchronously (`getResource(name, false)`),
  another one waits for `isLoaded()`.
- **Cost**: no allocation (`StaticVector`); per point, each noise of the stack (four hashes an octave, eight for a volume) and each
  term. The testbed's terrain asks it for 1.5 million points while planting.
- **Console**: `Core.RendererService.getLayeredMaterialLayersAt(material, x, y, z, normalX, normalY, normalZ[, waterLevel[, waveHeight]])`
  answers the slope, then per layer its material, its mask and its share, the dominant layer and the wetness, as JSON; `waterLevel` is the level of the sea the point is measured above (`Core.SceneManagerService.getSea()` gives the scene's), omitted for no sea; `waveHeight` is the root-mean-square height of its waves at the point, in metres (what a term with `Waves` counts), omitted for a sea at rest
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

## The live tuning (owner, 2026-12-31: "Une liste + un réglage", "Export JSON à recopier")

A number of the definition of a material IN USE is changed from the console, the picture follows at the next
frames, nothing is compiled and the file is not touched. Three commands of `Core.RendererService`
(`docs/ai-runtime-control.md`), over three functions of `LayeredResource`:

| Command | Function | |
|---|---|---|
| `listLayeredMaterialNumbers(material)` | `numbers()` | every number of the definition: its `path`, its `value` now, the value of the `file` (null for a number added since) |
| `setLayeredMaterialNumber(material, path, value)` | `setNumber(path, value)` | changes one; answers that number, or why it is refused |
| `getLayeredMaterialDefinition(material)` | `definition()` | the definition as it is now, JSON, nine significant digits: what to copy into the file of the store |

- **A path** is the keys and the ranks of the definition down to the number, joined by `/`: `BlendDepth`,
  `Layers/1/Repeat`, `Layers/2/Rule/0/Max`, `Layers/2/Rule/0/Noise/Amplitude`, `Wetness/Sheet/Depth`. The LAST key
  may be one the file does not write, in an object it writes (`BlendDepth`, `Layers/0/Porosity`,
  `ParallaxIterations`, `Wetness/Sheet/Roughness`): the number is added, and listed from then on. Never an object
  on the way (`Wetness/…` in a file without a wetness).
- **How a change is taken** (`LayeredResource::tune()`): the definition with that number is read again BY WHAT READS
  THE FILE (`read()` with the layers in use: what a layer took from its material is kept, no image is asked for),
  so the limits and the sentences are the file's; `compose()` — the body of the former `finalize()`, a pure function
  of what was read, written in stages by a `Composer` — gives the block and the texts; the table of the rays is written again from the means of the
  slices the creation kept (`rayTableOf()`). Then, under the lock of the values, the block, the table of the rays
  and the rules the C++ side reads are replaced TOGETHER, and the block is sent again (`markVideoMemoryDirty()`).
  One change at a time (`m_tuningAccess`, taken before the lock of the values, never after).
- **Refused, nothing changed, the sentence answered**:
  - a path which names no number, a rank out of the list, a value which is not finite;
  - a value the reader refuses (`layer 0: its 'Repeat' is a number above 0, up to 4096`; the limits which bind two
    numbers too: `Min` above `Max`, `FarRepeat` not under `Repeat`);
  - a value with which the GENERATED PROGRAM changes and not its numbers alone: a relief, a far scale or a sheet
    of water which appears or disappears, and a noise SEVERAL TERMS SHARE changed through one of them (the two
    terms then need two noises: one more field in the block). Unreal Engine 5 compiles a static switch parameter
    again; here the answer is to write it in the file and to load the material again;
  - `SliceSize` and the `Mask` of a layer, read once when the material is created (not listed either);
  - a relief deeper than the deepest one the FILE gave the stack (`reliefDepth()`, constant after the load): it
    bounds the geometry of what draws the material (a terrain sizes its detail window with it, once);
  - a number nothing reads (a misspelt key added, the `Rule` of layer 0): the block and the table come out the
    same, and the definition is not changed.
- **What is written in the definition**: the shortest decimal which gives the float back (0.3, not
  0.300000012: `shortestDecimal()`), and an integer where the definition holds one or nothing yet and the value is
  whole (a count of octaves, a seed). The three commands write with nine significant digits (their own writer,
  `layeredMaterialText()` in `Renderer.console.cpp`; the base's `FastJSON::stringify()` writes five, for reports):
  a float comes back to the bit. The keys of the definition are in alphabetical order (jsoncpp), not in the file's.
- **The refusal sentences of the load changed form with it** (2026-12-31): the reader now answers a sentence
  instead of tracing it, and the load traces `The layered material '<name>' is refused: layer 2: its 'Repeat' is …`
  where it traced `Layer 2 of the layered material '<name>' is refused: …` (the same for a term of a rule and for
  the wetness). The reasons are unchanged; the older sentences quoted in § Proof are those of their day.
- **Proof** (Linux, RTX 3070 Ti, Release, window-less 1280 × 720, validation layer loaded, exposure pinned at f/8,
  0.0026 s, ISO 100; run `docs/rundb/2026-12-31-rtx-3070-ti-layered-material-live-tuning.md`), on the testbed's
  `terrain`, the land part of the frame (417 600 pixels; the sea moves): two pictures of before differ by 0 pixel
  beyond 8 / 255 (mean 0.134); `Layers/0/Repeat` 1 → 4 changes 311 145 of them and no share; `Layers/1/Rule/0/Max`
  204 → 230 changes 417 437, and `getGroundLevel()` and `getLayeredMaterialLayersAt()` both answer the sand at
  share 1 where the mud had it; the numbers brought back, the picture is the one of before (0 pixel, mean 0.145),
  the shares too, and the definition answered equals the file (plus the `BlendDepth` added, at its default).
  76 numbers listed; 32 changes tried, each refusal with its sentence; 0 `VUID-`, 0 `[Error]`, exit 0; MCP
  conformance 2554 checks, 0 failed. The series ran again after `compose()` and `parseLayer()` were cut into
  stages (the gate's findings): the same 187 shader binaries, named by their source, the same answers line for
  line, every picture within the floor of the first series (0 pixel beyond 8 / 255).
- **Not proven**: the rays apart from the raster (the lane was the ray-traced one during the run and the table is
  written by the function of the creation, but no picture isolates a reflection or the diffuse light before and
  after a change); a change while another thread asks the rules at full rate (the locks are checked by clang's
  thread-safety analysis, no ThreadSanitizer run of the application).
- **On macOS and on Windows (2026-12-31)**, the same series at the published head: Apple M6 through MoltenVK
  (the screen-space lane) and RTX 3500 Ada. Every answer equal to Linux's, sentence for sentence, the decimals of
  the definition included (the three standard libraries write the same text for a float); the pictures within
  0.5 % of Linux's counts; 0 `VUID-`, 0 `[Error]`, exit 0; MCP conformance 2554 checks, 0 failed, on both. Runs
  `2026-12-31-apple-m6-layered-material-live-tuning-validation` and
  `2026-12-31-rtx-3500-ada-layered-material-live-tuning-validation`. Not run there: a Debug launch, the Intel
  device of the Windows machine, any timing.
- Unreal Engine 5: the scalar and vector parameters of a material instance, changed live, saved in the instance
  asset by the editor; a static switch compiles again. Unity: the properties of a material or of a `TerrainLayer`
  in the inspector, saved in the asset. Here: **equal for changing a number live; below both for keeping it** (no
  editor writes the file: the definition is answered, to be copied) **and for the relief, which cannot go deeper
  than the file's** (theirs is bounded by a static value too: UE5's displacement magnitude of the material, a
  bound of the mesh).

## What the rays see (owner, 2026-12-28: "Détail aux reflets, moyennes au diffus"; 2026-12-30: "Table de tableaux sans liaison", "Tout d'un bloc", "Normales dans les reflets")

A ray which hits a layered material lays the SAME stack as the raster at the hit: the same rule, the same painted
masks, the same wetness, in one text shared by the three programs of the rays
(`Graphics/Effects/Shared/RTLayeredGLSL.hpp`, `rtLayeredSurface()`). What a layer gives depends on the ray:

| Ray | A layer gives | Reads |
|---|---|---|
| A traced reflection (`RTR`) | the albedo, the data (occlusion, roughness, metalness, height) and the normal of its slices, at the level of detail of the ray's cone | three per layer which weighs (per plane which weighs for a triplanar layer), twice that where the far scale shows; two where the mesh gives no tangent frame |
| A diffuse bounce (`RTGI`), a probe ray (`IrradianceProbeVolume`) | the MEAN of its albedo slice (linear light) and of its data slice, and a neutral height (0.5): the border between two layers is the masks' alone | no texture |

Unreal Engine 5's hit lighting and Unity HDRP's ray-traced effects evaluate the full material at a hit; Lumen's
default path reads a surface cache instead (the material baked into cards). Ours stands between: the full stack
for the reflections, its relief included, a per-layer mean for the diffuse rays, nothing baked.

**The table of a material** (`Material::LayeredRayTable`, in words of four floats). `LayeredResource::rayTableOf()`
writes it once at the load: the stack's numbers, its noises, the wetness rule, then per layer a header (repeats,
flags, mask, porosity, the two means computed by `meansOf()` from the slices kept in memory) and its rule
(`LayerRules::appendRayFields()` / `appendRayRule()`, eight terms of two words, the missing ones at zero). 30 words
and 20 per layer: 350 for sixteen layers. `Interface::exportRTTable()` answers it; `Interface::collectRTArrayTextures()`
names the arrays a ray reads: the albedo, the data and the normal arrays, in that order (the slots of word 0;
the normal array since the lot of the normal maps at a hit, below).

**Where a hit finds it.** The ray-tracing set (set 0) gained **binding 5, the ray tables of the scene**
(`Scenes::RayTableLayout`): a storage buffer of 4096 words (64 KiB) per frame in flight, written by
`SceneMetaData::rebuild()` beside the fixed records:

- words 0 to 5: the sea (`Graphics::ViewSea`: level, presence, the five wave words), so a hit knows the height above
  the water and the waves at its place (`EMEN_RT_LAYERED_SEA_GLSL`, the view block's functions around the bindless
  2D table);
- a record of **fourteen words** per surface which gives masks (`RayTableLayout::SurfaceMasksWords`; ten until
  2026-12-31, when the masks got levels of their own: doc 64 § The finer masks)
  (`Geometry::Interface::exportRTSurfaceMasks()`, answered by `CDLODTerrainResource`: the bindless slot of its
  mask clipmap, the texel of its finest level, the count of its levels, then each level with its centre): the
  mesh record names it by `GPUMeshMetaData::surfaceMasksOffset` (word `[2].y`);
- the tables of the layered materials: the material record grew from six to **eight words**
  (`GPURTMaterialData::WordCount`, `RTMaterialStride` of `EMEN_RT_SUBGEOMETRY_GLSL`), its word `[7].x` is
  `tableOffset`, its flag `IsLayered` (bit 12) says a table follows. Offset 0 is "none": no record begins there.

**The arrays** are reached by a sixth entry of the bindless table, `sampler2DArray textures2DArray[]` (binding 5 of
that set, doc `06-6-bindless-textures-manager.md`): the same (uv, slice) read as the raster, the slots written by
the scene into word 0 of each table (`SceneMetaData::resolveArrayTextures()`, 0xFFFFFFFF where the table of textures
refused one: the hit then takes the means, traced once).

**The normal maps at a hit** (owner, 2026-12-30: "Normales dans les reflets"). A reflection lights a layered
hit with the relief of its layers, as the raster does and as Unreal Engine 5's hit lighting and Unity HDRP's
ray-traced reflections do (they evaluate the material's normal at the hit):

- `rtLayeredSurface()` takes the tangent frame of the hit (`frame`, `framed`) and answers `RtLayeredSurface::normal`
  in the tangent space, (0, 0, 1) being the geometry's. Its arithmetic is the raster's, term for term: the XY of
  the texel times the layer's normal scale (`rtBump()`), mixed by the share of each layer, Z rebuilt after the
  stack, flattened by the wave sheet. The caller carries it to the world;
- **the frame is the mesh's own**: `RTR` builds it from the tangent and the binormal of the hit when the mesh
  carries them (`mesh.normalOffsetFloats == 9u`, the signal a standard material's normal map already uses),
  through the object's matrix. A mesh without tangents, or a degenerate tangent at the hit, keeps the normal of
  the geometry and reads no normal slice. The ray-tracing proxy of a `CDLODTerrainResource` carries the frame;
- **a triplanar layer is bent as in the raster**: `emBendBy()` (`EMEN_LAYER_BEND_GLSL` of
  `Material/LayerRulesGLSL.hpp`) is the ONE text of the whiteout blend, called by the raster's `emBendOnPlane()`
  and by the hit's `rtLayerNormal()` with the same three frames;
- **only the reflections**: `RTGI` and the probes pass no frame and keep the geometry's normal (a diffuse ray
  takes means, owner 2026-12-28);
- no gloss is taken from the relief a level of detail smooths out (the raster does none either: § Known gaps).

**The footprints.** The level of detail of a read is `rtArrayLod()`: the texels one footprint covers.

| Program | Footprint of a hit |
|---|---|
| `RTR` | the width of the ray's cone at the hit for the repetition (far scale, noise); divided by the cosine of the incidence (floored at 0.05) for the level of detail |
| `RTGI` | `hitT × RtDiffuseFootprint` (0.25 m per metre travelled) |
| Probes | `hitT × 4 / sqrt(raysPerProbe)`: the sphere of a probe shared between its rays |

**When something does not fit**, the hit falls back and a warning is traced once: the ray tables full (a material
is then seen by its record alone: the means of its GROUND layer, `IsLayered` cleared; a surface gives no masks),
the table of array textures full (the means of every layer in place of the slices when the albedo or the data
array found no slot; the geometry's normal when only the normal array found none).

**⚠️ The record alone is the ground layer.** A program which does not read the tables (none in the engine today)
shows a layered material as its first layer's mean colour, roughness and metalness.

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

- **The wetness** (2026-12-29, the engine's working tree on `develop@29017065`; run
  `2026-12-29-rtx-3070-ti-layered-material-wetness`), window-less under the validation layer:
  - the testbed's `terrain`, sun frozen, no forest, with its file's `Wetness` and with the same file without that
    key (a data directory which replaces the one file): 0 `VUID-`, 0 `[Error]`, exit 0 on both; five poses on a
    shore, the same on both sides: a band along the water, darker and smoother, its line broken by the noise, the
    ground under the water darker, and nothing changed away from the shore;
  - the same demo with `sea=false`: 0 `VUID-`, 0 `[Error]`, the sand dry everywhere;
  - `i.sea` read by a material written in GLSL (`Requires: ["WorldPosition", "SeaLevel"]`, a crate coloured by what
    it reads): (200, 1) in `terrain`, whose sea is at 200 m; (0, 0) in `light-and-shadow-debug`, which has no sea;
  - the C++ twin on the terrain's file (`getLayeredMaterialLayersAt(..., 200)`): wetness 1 at 2 m and at 2 cm under
    the level and 0.2 m above it, 0.62 at 0.5 m above, 0 at 0.9 m and at 2 m; 0 at 0.2 m above without the water
    level. A file whose wetness is a product of three terms (the height, a slope, a noise) and whose second layer
    lies by `HeightAboveWater` loads and answers (the wetness 0 or 1 or between along a line, the layer from 1 m
    above the water);
  - 11 refusals of 11, each traced with its reason, the material failed: a `Wetness` which is a number, one without
    a `Rule`, a rule which is an object, an empty rule, 9 terms, a term of an unknown `Type`, `Min` above `Max`, a
    `Porosity` of 1.5, of −0.1, which is a string; a requirement `Sea` in a material written in GLSL (the message
    names `SeaLevel`). Accepted: 8 terms; a `Porosity` without a `Wetness` (a traced warning). A `waterLevel`
    which is `nan` or `inf` is refused by the console before the command runs ("expects a float").
  - ⚠️ Not proven by a number: that the darkening equals the model's (the pictures were looked at, and the owner
    judged them on the screen); the generated `surface()` of a material without a wetness against the one of
    before (read in the code: every wet line is behind `hasWetness()`).
- **The wetness which follows the waves** (2026-12-29, the engine's working tree on `develop@29017065`; same run
  file), window-less under the validation layer, exposure pinned, the testbed's `terrain` (sun frozen, no forest,
  no cloud, wind 16 m/s), its file with `"Waves": 3` and `"Sheet": { "Depth": 0.2 }`:
  - four launches on a sheltered shore of that demo (what the water keeps of the cascades: 0 / 0.3 / 1): exit 0,
    0 `VUID-`, 0 `[Error]` each. The band is the fixed one within a few centimetres (σ of the place is about 3 cm);
    after `setSeaShelteredShares(1, 1, 1)` on the running scene (the same shore as if nothing sheltered it) the
    dark band rises by more than a metre of height and the waves reach its upper part: looked at, four pictures a
    pose;
  - the sheet: with its share written in red by a temporary probe (removed), a strip which hugs the waterline,
    follows the foam from one picture to the next, and is wider on the opened shore. ⚠️ Its look without the probe
    was NOT told apart by this session under that light (a low sun, a dark sky): judged on the screen by the owner;
  - the heights: `testOceanWaves` (an ocean of its own, the default parameters, not the scene's) answers, per
    cascade, 0.545187, 0.0810444, 0.0100248 m realised at one instant and 0.545755, 0.0822989, 0.0100823 m from
    the spectrum (0.1 %, 1.5 % and 0.6 % apart: one instant of a random surface against its average). The heights
    of the SCENE's sea (what `waveHeight` of the C++ twin wants) are the `waves` member of `getSea()`'s answer
    (owner, 2026-12-29: "Bonne proposition");
  - the caustics before and after the light path calls the shared functions: the binary of the fixed band against
    this one, the same file (no `Waves`, no `Sheet`), the eye under the water looking at the bottom, eight pictures a
    second apart each: mean luminance 101.5 against 101.6 of 255, median 96.6 against 96.9, standard deviation 19.8
    against 19.2, 99th centile 162 against 157 (from 156 to 172 and from 152 to 162 over the eight); 0 `VUID-` on
    both. The pattern moves, so no pixel comparison;
  - the C++ twin (`getLayeredMaterialLayersAt(..., 200, waveHeight)`) on the terrain's file, 0.9 m above the
    level: wetness 0 without waves, 0.33 with 0.1 m, 1 with 0.3 m; 2 m above: 0 with 0.3 m, 1 with 0.6 m. A
    `waveHeight` of −1 is refused by the command, `nan` by the console;
  - a material written in GLSL which asks for `SeaLevel` and `SeaWaves` (a crate coloured by what the four
    functions answer): the functions agree in `terrain` (the weights from 0 to 1, the height of the place not
    above the open sea's, the surface within six heights of its level), and all answer 0 in
    `light-and-shadow-debug`, which has no sea. ⚠️ Found there: the trial compilation of such a file
    (`ShaderResource::probeGLSL()`) did not know the four functions and refused it;
    `SurfaceProgram::standaloneFunctionsGLSL()` gives it their sea-at-rest form;
  - 22 refusals of 22 on both scenes, each traced with its reason: the 11 of the fixed band, then `Waves` on a
    `Slope` term, in the rule of a layer, of 17, of −1, which is a string; a `Sheet` which is a number, without a
    `Depth`, with a `Depth` of 0, of 4.5, with a `Roughness` of 1.5; a requirement `Waves` in a material written in
    GLSL (the message names `SeaWaves`). Accepted: `Waves` 16 with a `Sheet` of 4 m and a roughness of 1, drawn on
    a crate; `Waves` 0.
- **A noise which is a volume** (2026-12-30, the engine's working tree on `develop@86fc753e`; run
  `2026-12-30-rtx-3070-ti-layered-material-volume-noise`), every launch window-less under the validation layer,
  exit 0, 0 `VUID-`, the journal closed:
  - **the plane is as before**: the sphere of flat colours of the C++ twin (20 m of radius, six layers, four
    noises; each pixel of the picture classified and compared with `getLayeredMaterialLayersAt()` at its point),
    its file unchanged, the new binary: 8707 points of 8727 agree from the side, 8715 from above, 6922 of 7029 from
    below, against 8707, 8714 and 6927 of 7034 on 2026-12-29; the points per dominant layer the C++ side answers
    are the same to the unit from the side and from above;
  - **the volume agrees with its twin**: the same sphere, three of its four noises written `"Volume": true` and
    one left over X and Z (both sets of functions in one program): 8687 of 8727 from the side (99.5 %), 8708 from
    above (99.8 %), 6918 of 7031 from below (98.4 %); no miss farther than 3 pixels from the side and from above;
    the mirrored control agrees at 54 to 69 %;
  - **what it changes is read on that sphere**: over X and Z the borders run straight down its sides, from the
    edge of its top to its waist; as volumes they turn into patches of the same size all around;
  - 2 refusals of 2 (`"Volume": 3`, `"Volume": "yes"`: "its noise has a 'Volume' which is true or false"), each
    with the three lines of a refused resource; `"Volume": false` loads, as the two spheres' files;
  - the testbed's `terrain`, the noise of its slopes and its variation written as volumes, four poses on its rock
    faces at a pinned exposure, against the same binary with the file of before: 0 `VUID-` on both; 3 to 5 % of
    the pixels differ by more than 16 of 255 (the borders and the light and dark of the variation lie elsewhere).
    ⚠️ **No stretch was seen to go on that ground**: a heightfield has no vertical face, and on its steepest
    slopes a noise of 45 m over X and Z is stretched two to three times, which neither picture shows. The key is
    for walls: a mesh, an overhang, a terrain of another kind; the testbed's terrain went back to the plane
    (owner, 2026-12-30, on those pictures and their cost: "Terrain reste en plan");
  - **on the other devices** (2026-12-30, at `c059e714`): a material which holds both the plane and the volume
    functions compiles and draws on an Apple M6 through MoltenVK (three launches) and on Windows on an RTX 3500
    Ada and an Intel Raptor Lake-S device (five launches), each exit 0, 0 `VUID-`; `getLayeredMaterialLayersAt()`
    answers the same values as Linux to the digit at five points on the three (runs
    `2026-12-30-apple-m6-layered-volume-noise-validation`,
    `2026-12-30-multi-layered-volume-noise-validation-on-windows`). Not run there: the picture against the twin,
    any cost. Not run: AMD.
- **What the rays see** (2026-12-30, the engine's working tree on `develop@22484b07`; run
  `2026-12-30-rtx-3070-ti-layered-material-seen-by-the-rays`), every launch window-less under the validation layer,
  ray-traced lane, exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, the journal closed; the three programs of the
  rays compile with the stack:
  - **the rule at a hit agrees with its C++ twin**: a sphere of flat colours (the stack of the twin's proof, sized
    to 1.5 m of radius) in front of a polished face of the testbed's `reflexion-debug`; each pixel of its
    REFLECTION classified and compared with `getLayeredMaterialLayersAt()` at the point it shows: 84.4 % of 1510
    points (the control with left and right exchanged: 47.6 %), and by distance to the nearest border the twin
    predicts: 61 % under 3 pixels, 86 % from 3 to 5, 94 % from 5 to 8, 99.3 % from 8 to 12, 100 % beyond 12. The
    misses are the blur of the reflection, which a standard material shows as well. Seen directly, the same
    sphere agrees at 99.7 % (3854 points);
  - **the slices are read, and their means are their average**: the testbed's `terrain` in a mirror box, the
    reflection program built once with the means in place of the slices: the reflected ground's mean colour is
    (92.8, 111.0, 43.8) with the slices and (93.8, 112.0, 44.2) with the means, its standard deviation (12.5,
    12.9, 6.9) against (9.2, 9.8, 6.0): the same colour, less texture; the sphere of the twin through the means:
    84.3 %;
  - **the painted masks at a hit**: the same terrain painted with a checker of 16 m squares against the unpainted
    one, the same pose: the squares appear in the mirror as zones with straight edges, the rest of the reflection
    unchanged (the pictures; not counted);
  - **the wetness at a hit**: a sphere with a wetness border across it beside a mirror, the sea at 200 m: the
    border stands at the same height in the reflection; wet or dry classified by brightness on the lit part,
    89.7 % of 2450 points agree with the twin in the mirror, 92.1 % seen directly: that method's ceiling is its
    own direct score (the shading of the sphere is in the brightness);
  - **the diffuse bounce takes the visible layer's colour**: a sphere of 2.5 m over a floor, green over red
    against red over green (the same two materials, the rule exchanged): the floor under it differs by −2.93 red
    and +1.36 green of 255, the pictures without the sphere equal within 0.01. `RTGI` and the probes are not
    separated by that test;
  - **the programs cut in two** (§ Traps) draw the same: the mirror of the terrain test has the same mean and
    deviation to the digit before and after the cut;
  - ⚠️ **to classify what a mirror shows, subtract the mirror**: a polished face lays its own tint over the
    reflection (bluish there), and the dominant channel of the raw pixel agreed with the twin at 36 %; the
    dominant channel of (pixel − the face where it reflects the sky) is the one to read;
  - **macOS** (Apple M6 through MoltenVK, `d71c90c5`, run
    `2026-12-30-apple-m6-layered-rays-and-rigid-motion-validation`): no ray-traced lane there, so nothing reads
    the sixth entry of the table of textures; the set is created with it at the reduced capacities (1D[32],
    2D[908], 3D[64], Cube[128], CubeArray[32], 2DArray[16]), six launches with 0 VUID and 0 `[Error]`, the builds
    without a warning (AppleClang refuses a literal of 65537 bytes and accepts the cut programs), the ground of
    the testbed's terrain unchanged. Not proven there: a 2D array texture written into that entry;
  - **Windows** (RTX 3500 Ada and the Intel integrated GPU of the same machine, MSVC 14.44, `d71c90c5`, run
    `2026-12-30-multi-layered-rays-validation-on-windows`): Release and Debug without a warning under `/W4 /WX`,
    no C2026 and no C1091 on the cut programs, their `static_assert` hold; nine launches (the testbed's `terrain`,
    `reflexion-debug`, `animation-debug`; the ray-traced lane on the NVIDIA device, "Reflections: RTREffect",
    "IndirectDiffuse: RTGIEffect", the probes enabled) with 0 VUID and 0 `[Error]`, no "The ray tables of the
    scene are full". The shore reflected in the sea: on minus off is grey-white under the rock, pink under the
    sand, the sky's colour on open water (below the sand 161/150/133 with the reflections, 150/144/130 without).
    The Intel device takes the full capacities (2DArray[64]), not the reduced profile. Not run there: the mirror
    against the twin, any cost;
  - not run: AMD; a reflection at a grazing angle; a terrain's hit height against its drawn surface.
- **The normal maps at a hit** (2026-12-30, the working tree on `develop@052787e1`; run
  `2026-12-30-rtx-3070-ti-layered-normal-maps-at-a-hit`), 17 launches window-less under the validation layer,
  ray-traced lane, each one exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, the journal closed. The control of
  every test is the SAME binary with the normal array not named to the scene (a temporary probe, removed): the hit
  then takes the geometry's normal, as before the lot.
  - **the relief in a mirror is the relief of the picture**: a sphere of 1.5 m wearing one grey layer whose
    material carries a normal map of round bumps and hollows, in the testbed's `reflexion-debug`; seen in a
    polished box (roughness 0.01) and seen by the raster from the image of the eye behind the mirror's plane, so
    both views show the same side under the same sun. Per place of the sphere (2188 bins of its normal), the
    luminance the relief adds (bumps minus the same layer without its map) in the mirror against the raster's:

    | Layer | Correlation | Left and right of the sphere exchanged (control) | Normal array not named |
    |---|---|---|---|
    | on the coordinates (`Repeat` 3) | +0.816 | −0.217 | +0.013 |
    | triplanar (`TileMetres` 1.5) | +0.884 | −0.049 | +0.001 |

    The slope is 0.54 in both: the mirror shows about half the contrast of the raster (its blur, its own tint).
    The deviation of what the relief adds in the mirror is 21.2 of 255 on the coordinates and 19.4 triplanar,
    0.5 and 0.3 with the array not named. The raster's picture is the same with and without the array named
    (0.05 of mean difference): the array given to the rays changes nothing of the raster;
  - **a terrain's proxy carries the frame**: the testbed's `terrain` with its ground replaced by that one layer
    (a data directory of the test), a mirror box of 6 m at the start pose, the sun of the mid-morning (`start-phase=12`): the bumps of
    the ground appear in the mirror (66 986 pixels of its face change by more than 8 of 255 against the array not
    named, 941 elsewhere in the picture; the face's luminance deviation 32.4 against 19.7);
  - **the store's ground gains nothing one can measure there**: the shipped `terrain` at the same pose, with and
    without the array named: 0.17 of mean difference in the mirror at noon (0.10 on the raster grass beside it,
    the noise), 371 pixels over 8 of 255 in a polished mirror, 57 with a low sun (the pose in a hill's shadow).
    Its normal maps are finer than the footprint of a hit (§ Known gaps);
  - a first pose of the sphere proved nothing and is kept as a trap: on the shaded side of the sphere the relief
    adds 1.3 of deviation in the mirror (a sun-lit relief is what a normal map changes; under the sky alone it is
    under the noise);
  - the raster's `emBendOnPlane()` now calls the shared `emBendBy()`: the same three statements moved into a
    function, the text of every triplanar program changed; not compared against the binary of before;
  - **macOS** (Apple M6 through MoltenVK, `dda33f8c`, run
    `2026-12-30-apple-m6-layered-normal-maps-and-held-axis-validation`): Release and Debug without a warning, the
    literals of the programs hold (`MaxProgramLiteralBytes`), base suite 3355 / 0 failed in Release and under
    ASan / UBSan, the gate's one expected finding, `terrain` at 0 `VUID-` with the same rock faces by eye and the
    same five `getLayeredMaterialLayersAt` answers. No ray-traced lane there: the normal maps at a hit are compiled
    in C++ and never run;
  - **Windows** (RTX 3500 Ada and the Intel integrated GPU of the same machine, MSVC 14.44, `dda33f8c`, run
    `2026-12-30-multi-layered-normal-maps-and-held-axis-validation-on-windows`): Release and Debug without a
    warning under `/W4 /WX`, base suite 3351 / 0 failed in Release and under ASan, the gate's one expected
    finding, `reflexion-debug` and `terrain` on the ray-traced lane at 0 `VUID-`, nothing odd in the reflected
    ground by eye; the relief in a reflection too faint at those views to say which side it is lit from: not a
    proof there;
  - not run: AMD; a mesh without tangents; the reduced and the minimal profiles of the table of textures with
    three arrays per material; the mirror against the raster on another device than the RTX 3070 Ti.
- **The relief as geometry** (2026-12-30, the working tree on `develop@dda33f8c`; run
  `2026-12-30-rtx-3070-ti-layered-relief-as-geometry`), 28 launches of the testbed, all but one of `terrain`
  (`forest=false,start-phase=25,day-duration=100000`), 22 of them window-less under the validation layer, each
  exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, the journal closed; 0 `[Error]` but in the three refusals. The ground of the
  demo against copies of it whose `ReliefDepth` differ (a data directory of the test): every layer at 0 ("flat"),
  the mud at 0.5 m and the others at 0, the rock at 0.6 m alone, the painted gravel at 0.5 m alone. Six poses at
  1.2 to 2 m over the ground, the exposure pinned; pixels which differ from the flat ground by more than 16 of 255,
  of 921 600:

  | Pose | The demo's ground | Mud alone | Rock alone | Gravel alone |
  |---|---|---|---|---|
  | on the mud | 140 684 | 249 731 | 31 | 21 |
  | on the mud, at its border with the grass | 168 998 | 242 564 | 19 | 16 |
  | along the painted gravel bed, grass around | 294 102 | 19 | 17 | 67 246 |
  | on a rock slope, mud around | 230 428 | 160 137 | 222 750 | 27 |
  | looking down at the mud | 168 440 | 423 299 | 0 | 0 |
  | on the grass | 286 225 | 49 | 21 | 21 |

  - **a relief stays inside its layer**: the rock's moves nothing on the mud, the grass or the bed, the mud's
    nothing on the grass or the bed, and the gravel's only the bed: its 67 246 pixels draw the bed's shape and
    nothing else (the painted mask read at the vertex, `hfMasksOver()`);
  - **the depth follows the material and the key**: the terrain logs "a relief of 240 mm as geometry up to 48 m at
    most" for the demo's ground (the rock, 0.03 × 8 m), 500 mm and 600 mm for the two copies, 80 mm with
    `ground=mud` and 14 mm for `water-world`'s sand (the standard material through the new bounds contract, the
    values of before);
  - **the fallback**: with every `ReliefDepth` at 0 the terrain logs "no detail window, the material has no relief.
    The CDLOD draws the whole ground." and draws as before the lot;
  - **the refusals**: a `ReliefDepth` of −0.1, of 10.5 and of `"deep"` each give "[Error] … Layer 0 of the layered
    material 'Grounds/TerrainLayers' is refused: its 'ReliefDepth' is a number of metres from 0 to 10 !", and the
    material fails to load;
  - **the rule of a layer which reads the sea** (the sand's `Altitude` term rewritten as `HeightAboveWater`: the
    view block declared in the mesh stage, in the shadow programs too): compiles and runs, the six poses the same
    as the demo's to 16 pixels at most;
  - **the shadow maps**: the cascaded and the classic (`sun-shadows=classic`) programs take the mesh stage with the
    new sets and run at 0 `VUID-`. NOT isolated in a picture: the shadow a relief of 8 to 24 cm casts;
  - **the mud under a rock border** (the rock slope, mud alone at 0.5 m): 160 137 pixels move although the rock
    digs nothing: the ground's relief shows where the border mixes the two (§ Known gaps);
  - **the triplanar rock on its relief**: read at the moved position, the sides of the rock's relief showed
    vertical streaks; read at the place before the relief (`i.reliefOffset`) the picture of the rock follows its
    bumps (two pictures of the same pose, by eye);
  - not run: the stack on a flat displaced grid; a device without mesh shader (the code path is the one of a stack
    without relief); a `ReliefDepth` on a layer without a height map (the warning: no such material in the test);
    macOS, Windows, AMD; a pixel comparison of `water-world` and of `ground=mud` against the binary of before (both
    run at 0 `VUID-` with their relief; the text of their mesh stage changed: the bounds asked of the material,
    `msSpacing` defined once).

- **The parallax of the layers** (2026-12-30; run `2026-12-30-multi-layered-parallax-of-the-layers`). `terrain`
  (`forest=false,start-phase=25,day-duration=100000`) window-less under the validation layer, nine poses at 1.2 to
  2 m over the ground, the exposure pinned, with the stack's `ParallaxIterations` absent (the setting: 4), at 0
  and at 16 (data directories of the test), on two devices of one machine:
  - **RTX 3070 Ti (mesh shader)**: each run exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`. At the near poses 4
    steps and 0 steps give the same picture (0 pixel beyond 16 of 255): the geometry draws everything there. The
    march shows where the geometry hands over: 2 268 pixels beyond 16 on the rock slope (rows 302 to 546 of 720),
    52 on the far rock, 16 along the gravel bed;
  - **the Intel integrated GPU forced** (`Core/Video/VulkanDevice/ForceGPU`, Mesa 25.0.7, no mesh shader): exit 0,
    0 `VUID-`, 0 `[Error]`, the journal line "no detail window, the device has no mesh shader. The CDLOD draws the
    whole ground, its relief is the parallax of the material."; 128 000 to 275 000 pixels of 921 600 beyond 16
    between 0 and 4 steps, at every pose;
  - **the parallax draws the relief the geometry draws**: mean absolute difference, of 255, between the lower half
    of the Intel picture and the same pose drawn with GEOMETRY on the RTX 3070 Ti:

    | Pose | 0 steps (flat) | 4 steps | 16 steps |
    |---|---|---|---|
    | on the mud | 9.36 | 3.37 | 3.35 |
    | on the mud, at its border with the grass | 9.48 | 3.17 | 3.23 |
    | along the painted gravel bed | 13.03 | 6.06 | 6.03 |
    | on a rock slope (triplanar) | 15.61 | 5.89 | 5.90 |
    | looking down at the mud | 8.09 | 2.71 | 2.71 |
    | on the grass | 14.12 | 7.79 | 7.84 |

    The distance to the geometry falls by half to two thirds; 16 steps bring nothing over 4 (the five bisections
    and the linear crossing do the precision). What is left holds the two GPUs' own differences and what a
    parallax cannot draw (a silhouette, a shadow of the relief). Three pictures looked at (rock, mud, far mud): no
    artefact seen;
  - **a stack without relief keeps its text**: with every `ReliefDepth` at 0, the 172 shader binaries of the demo
    carry the same names (a hash of the generated GLSL) before and after the lot. With a relief, 62 of 187 change:
    every stage which declares the block (one word more) and the mesh stage, which writes `ReliefBand`;
    `emLayeredRelief()` is unchanged;
  - **the generated GLSL read** (`EnableSourceCodeDump`): 30 fragment programs hold `emReliefBy()`, the masks
    computed once before the march, the layers read at the shifted place;
  - **the key**: 64 accepted, 4.5 accepted as 4 (the truncation of every integral key), 0 errors; 65, −1 and
    `"deep"` each refused with an `[Error]` naming the key, the material fails to load and the terrain draws its
    fallback ground, exit 0, 0 `VUID-`. ⚠️ Run with the refusal's first wording ("a whole number from 0 to 64"),
    reworded since ("a count from 0 to 64"): the text of today was not run again;
  - **the share of the march** (2026-12-31; run `2026-12-31-multi-layered-parallax-shares-of-the-march`): the
    Intel integrated GPU of the Linux machine forced (Mesa 25.0.7, no mesh shader), twelve poses, each form of the
    share against the picture the geometry of the RTX draws, the binary of before built apart and run the same day.
    The final binary: exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]` at 4 steps, at 16 steps and on the RTX; at the
    shore no curtain at 4 steps and no slice at 16 (looked at; the crop of grass and sand is at 6.86 from the
    geometry, 7.56 before); on the rock slope 8.40 (7.54 before, 14.46 with the mask alone); the eight other poses
    within 0.05 of the binary of before. ⚠️ These distances are not the ones of the table above (another moment of
    the clouds, another pinned exposure): compare inside one run. Run since on macOS and under Windows, with the
    cost (§ Cost; the item which followed it is closed, 2026-12-31). Not looked at: motion;
  - **macOS** (Apple M6, MoltenVK 1.4.2, the peer on 2026-12-30, branch head `0bd7122e`): Release 0 warning;
    `terrain` under the validation layer with 0, 4 and 16 steps, each exit 0, 0 `VUID-`, 0 `[Error]`, the journal
    line of the device without mesh shader; 186 184 pixels beyond 16 between 0 and 4 steps on the mud, 341 898 on
    a rock slope; the relief clear on the rock, moderate on the mud, the same shapes at 4 and 16 steps, no swimming
    seen over five stills 11 cm apart. ⚠️ **One artefact**: where the grass thins out over the sand at a shore,
    the parallax smears the grass into curtains, and into stacked slices at 16 steps (corrected on 2026-12-31:
    § The shares of the march). **Confirmed corrected there on 2026-12-31** (engine `72558673`, the binary of
    before run beside it, run `2026-12-31-apple-m6-layered-parallax-share-picture-and-cost`): 5 launches under the
    layer, each exit 0, 0 `VUID-`, 0 `[Error]`; at the shore no curtain at 4 steps (small separate tufts where the
    binary of before draws wide skirts) and no slice at 16 (4 against 16 steps on the crop: 1.20 of 255, 2.76
    before); on the rock slope the crests stay, a little softer (before against new, lower half: 2.88; one launch
    twice: 0.41). Short vertical streaks remain under some tufts of the slope, before and new (§ Known gaps).
    **And under Windows the same day** (RTX 3500 Ada and its Intel GPU forced, the same heads, run
    `2026-12-31-multi-layered-parallax-share-on-windows`; ⚠️ built with a warning of the base made non fatal, the
    sources unchanged): 4 launches under the layer, each exit 0, 0 `VUID-`, 0 `[Error]`; on the Intel GPU no curtain
    at 4 steps and no slice at 16, the crests of the rock slope following the RTX's (against its picture: 7.06 of
    255 at 4 steps, 17.29 at 0; the shore crop 6.88, 14.93 at 0); no seam seen on the RTX in the band its geometry
    hands over; the notches of 2026-12-30 still there (§ Known gaps);
  - **Windows** (RTX 3500 Ada and its Intel GPU forced, MSVC 14.44, the peer on 2026-12-30, the same heads with
    the fix of another lot the branch carried): Release 0 warning, gate `commit` OK; each launch exit 0, 0 `VUID-`,
    0 `[Error]`; the Intel GPU logs the line of the device without mesh shader and moves 174 397 to 325 562
    pixels between 0 and 4 steps over five poses, the RTX 0 to 7 at the near poses and 4 422 on the rock (rows 299
    to 550); the distance of the Intel picture to the geometry of the RTX falls from 10.3 – 19.7 to 3.1 – 7.4 of
    255; no seam seen at a mud and grass border; six stills 5 cm apart on the rock, the bumps move like the
    geometry's. One minor artefact on the Intel GPU: notches of a few pixels on some edges of the rock's bumps
    (§ Known gaps);
  - not run: AMD; a layered material outside a terrain (`i.metresPerUV` from the derivatives); a
    flat displaced grid; the parallax in motion (stills only).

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

### The wetness (2026-12-29)

The testbed's `terrain` with its layered ground, no forest, the sun frozen, ray-traced lane, WITHOUT the validation
layer, 1280 × 720, RTX 3070 Ti, a frozen binary of the working tree; a data directory replaces the one file: without
the key `Wetness`, with the fixed band, with the band which follows the waves (`"Waves": 5`) and the sheet. Three
launches of each alternated, three windows of 8 s per pose, medians; the machine otherwise at rest (a desktop, GPU at
11 % before the runs, no build, no other instance). Run `2026-12-29-rtx-3070-ti-layered-material-wetness`.

| Pose | Scene pass, no wetness | Fixed band | Waves and sheet | Frames per second, in that order |
|---|---|---|---|---|
| 9 m above a shore, along its line | 1.681 ms | 1.792 (+0.11) | 1.802 (+0.12) | 131.4 / 129.1 / 129.3 |
| 4 m above the waterline, looking down | 0.585 ms | 0.612 (+0.03) | 0.626 (+0.04) | 153.9 / 153.5 / 153.8 |
| The eye 310 m above the sea level, over 1 km of relief, shores and a sea bed | 2.218 ms | 2.371 (+0.15) | 2.343 (+0.13) | 133.3 / 130.6 / 131.4 |
| The eye 130 m above the sea level, looking down at a ground far from the sea | 0.626 ms | 0.651 (+0.03) | 0.654 (+0.03) | 166.1 / 164.8 / 164.7 |

The same shore with every cascade kept whole on it (`setSeaShelteredShares(1, 1, 1)`: the band 1.5 m higher, the
sheet over a wider strip), no wetness against the waves and the sheet: 1.686 → 1.823 ms (+0.14), 0.582 → 0.639
(+0.06), 2.212 → 2.331 (+0.12), 0.627 → 0.656 (+0.03); 132.1 → 130.0, 155.3 → 154.6, 135.3 → 132.9, 167.9 → 166.8
frames per second.

- **The wetness costs 0.03 to 0.15 ms of the scene pass** at that size, 0.3 to 2 % of the frames per second; the
  waves and the sheet add at most 0.03 ms to the fixed band (their six texture reads are bounded to the strip near
  the level, the weights and the height to the edge of the band).
- **The bounds (`emMayBeWet`, `emWetEdge`) gained little**: before them the same four poses cost +0.11, +0.04,
  +0.13 and +0.04 ms (another launch series of the same day, the same machine). ⚠️ A ground far from any water
  still pays +0.03 ms (4 % of its scene pass): what stays outside the bounds is the test itself and each layer's
  porosity, blended with the layers' shares. Where it goes was not searched further.
- **The bounds change no picture that could be told apart**: the testbed's file as it is against the same file
  whose band's noise is shared by a layer's rule (so computed everywhere), the same binary, five pictures a side
  from above the band, the exposure pinned, under the validation layer (0 `VUID-` on both). Mean absolute
  difference between two pictures of ONE launch 4.13 to 4.28 of 255 (the water moves); between the two sides 2.62
  to 4.27; means 122.83 against 122.85. A difference under that floor is not excluded.
- The widest view pays the most: every ground under the sea is wet (darkened), and its shores are long.
- No video memory: the wetness reads no texture of its own (the waves' are the ocean's).
- At 1280 × 720 only, as the rest of this section; Linux only.

### What the rays see (2026-12-30)

The testbed's `terrain` (the shipped layered ground, no forest, sun frozen, ray-traced lane, no validation layer,
1280 × 720, the four poses of the wetness above), three launches of the lot against three launches of the binary
of before, the same day; run `2026-12-30-rtx-3070-ti-layered-material-seen-by-the-rays`.

| | Before | With the layers at the hits |
|---|---|---|
| Frames per second, shore / band / mid / down (medians) | 127.0 / 150.4 / 129.0 / 161.8 | 126.2 / 149.0 / 128.1 / 160.8 |
| `IrradianceProbes` | about 0.29 ms | about 0.36 ms (+0.064 to +0.082) |
| `RTREffect` trace | | −0.006 to +0.047 ms |
| `RTGIEffect` trace | | +0.002 to +0.022 ms |
| Frame | | +0.03 to +0.10 ms |

- **Within the noise of the frame rate** (under 1 %); the probes pay the most, their rays being the longest and
  every hit of the ground evaluating the rule.
- Video memory: 64 KiB of ray tables per frame in flight; no new texture (the arrays are the raster's).
- A ground of few reflecting pixels: a scene whose mirror shows a layered ground over the whole screen was not
  timed. Linux only. ⚠️ The two binaries are not one change apart: the launches of before were taken earlier the
  same day, and three commits of animation code lie between them.

### The normal maps at a hit (2026-12-30)

The same scene, poses and method as the section above; four launches of the lot (two before and two after a
series spoiled by other work on the machine, discarded) against the three launches "with the layers at the hits"
of that section; run `2026-12-30-rtx-3070-ti-layered-normal-maps-at-a-hit`.

| | With the layers at the hits | With their normal maps |
|---|---|---|
| Frames per second, shore / band / mid / down (medians) | 126.2 / 149.0 / 128.1 / 160.8 | 126.8 / 150.5 / 129.5 / 161.9 |
| `RTREffect` trace, shore / band / mid / down | 0.304 / 0.326 / 0.215 / 0.129 ms | 0.344 / 0.354 / 0.248 / 0.129 ms (medians of four) |
| Frame | | −0.08 to −0.02 ms |

- **+0.03 to +0.04 ms of reflection trace** (+9 to +16 %) at the three poses where a layered ground is reflected,
  nothing where none is; `RTGIEffect` and the probes unchanged (they pass no frame). The frame and the frame rate
  stay within their noise.
- Video memory: none. The normal array is the raster's; it takes one more slot of the table of textures.
- ⚠️ The two sides are not one change apart: the launches of before are the morning's, and the animation lots
  integrated since (feet, gaze) lie between; two of the four launches ran on a data directory of the test without
  the store of the skeletons (five walkers without their feet stage, away from the poses). A ground of few
  reflecting pixels, as above. Linux only.

### A noise which is a volume (2026-12-30)

The testbed's `terrain`, the same binary, the noise of its slopes (three octaves, read by two layers) and its
variation (three octaves) over X and Z against the same two as volumes; the poses and the protocol of the wetness
above; run `2026-12-30-rtx-3070-ti-layered-material-volume-noise`.

| Pose | Scene pass, plane | Volumes | Frames per second, plane | Volumes |
|---|---|---|---|---|
| shore | 1.835 ms | 1.954 (+0.12) | 127.0 | 125.0 (−1.6 %) |
| band | 0.632 ms | 0.691 (+0.06) | 150.4 | 149.2 (−0.8 %) |
| mid | 2.410 ms | 2.558 (+0.15) | 129.0 | 125.7 (−2.6 %) |
| down | 0.674 ms | 0.728 (+0.05) | 161.8 | 159.8 (−1.2 %) |

- **About 0.03 to 0.07 ms a noise of three octaves** at that size: as much as the whole wetness. A volume is for
  the noise of what lies on a wall, not a default. Not measured on the Apple M6 nor on Windows, where the layered
  ground as a whole costs more milliseconds than here (the paragraph "On the two other devices" above).

### The relief as geometry (2026-12-30)

The demo's ground against the same ground with every `ReliefDepth` at 0 (no detail window: the CDLOD draws it),
three launches of each alternated, three windows of 8 s per pose, medians; no forest, sun frozen, ray-traced lane,
WITHOUT the validation layer, 1280 × 720, the machine otherwise at rest (a desktop, a browser; load average 0.6 to
3.7, no compiler seen). Run `2026-12-30-rtx-3070-ti-layered-relief-as-geometry`.

| Pose | Frames per second, flat → relief | Scene pass | The sun's four cascades |
|---|---|---|---|
| The eye 1.6 m over the grass | 155.5 → 126.8 (−18.5 %) | 0.85 → 1.70 ms (+0.85) | 1.82 → 2.35 ms (+0.53) |
| The eye 1.6 m over the mud | 149.6 → 125.0 (−16.4 %) | 1.04 → 1.74 ms (+0.70) | 1.86 → 2.40 ms (+0.54) |
| The eye 1.6 m over a rock slope | 132.8 → 114.0 (−14.2 %) | 1.37 → 2.03 ms (+0.66) | 1.82 → 2.37 ms (+0.55) |
| 200 m up, over 1 km of relief (no relief is geometry) | 132.9 → 130.4 (−1.9 %) | 2.07 → 2.13 ms (+0.06) | 1.63 → 1.77 ms (+0.14) |

- About +1.4 ms a frame at eye height, half in the scene pass and a third in the shadow maps, at 1280 × 720.
- ⚠️ **This is the cost of the whole detail window, not of the layers alone**: the flat side draws no mesh-shading
  surface at all. What a standard material pays for the same window (`ground=mud`, 80 mm) was not measured at
  these poses: the share of the layers in it is not known.
- Two leads, not measured: the band where the relief is geometry is sized by the DEEPEST layer everywhere (the
  rock's 240 mm over grass which digs 80 mm: three times the distance); the four cascades draw the relief of the
  stack, which a cascade's texel may not resolve.
- Linux only, one screen size.

### The parallax of the layers (2026-12-30)

`terrain` (`forest=false,start-phase=25,day-duration=100000`), Release, window-less 1280 × 720, WITHOUT the
validation layer, the GPU profiler on; the binary of before the lot, the lot with the march at its 4 steps, and the
lot with `ParallaxIterations` at 0 (the same programs: the count is a value of the block). Run
`2026-12-30-multi-layered-parallax-of-the-layers`. ⚠️ A desktop in use beside it (a browser at 11 to 30 % of the
GPU, in the second series another session's gate from its seventh launch on, which also relinked the lot's binary with
an unrelated audio header change): read the figures to 0.1 ms, no finer.

**On a device without mesh shader** (the Intel integrated GPU of the test machine, where the parallax draws the
whole relief; two launches of each side, the two within 0.1 ms; that GPU draws this scene at 10 to 13 frames per
second either way):

| Pose | Scene pass, 0 → 4 steps | Frames per second |
|---|---|---|
| The eye 1.6 m over the grass | 15.6 → 18.0 ms (+2.4) | 12.8 → 12.4 |
| The eye 1.6 m over the mud | 19.8 → 21.1 ms (+1.3) | 11.5 → 11.4 |
| The eye 1.6 m over a rock slope (triplanar: three reads a step) | 25.5 → 30.5 ms (+5.0) | 9.7 → 9.4 |
| The same slope from farther | 26.8 → 29.7 ms (+2.9) | 9.8 → 9.6 |
| 200 m up (no pixel within the reach of the parallax) | 36.4 → 36.4 ms (0) | 9.9 → 9.8 |

5 to 20 % of the scene pass where the relief is drawn, nothing where it is out of reach (the guard on the share
of the pixel skips the march).

**On Apple silicon** (Apple M6, MoltenVK 1.4.2, the macOS peer on 2026-12-30, branch head `0bd7122e`; a machine
nobody used, 12 launches alternated 0 / 4 / 16 steps, 16 s per pose; medians of four launches, their spread at most
0.03 ms on the mud and 0.10 ms on the rock; NO second regime seen there):

| Pose | Scene pass, 0 → 4 → 16 steps | Frames per second |
|---|---|---|
| The eye 1.6 m over the mud | 2.63 → 2.73 → 2.86 ms (+0.10, +0.23) | 78.0 → 77.4 → 76.7 |
| Up a steep rock slope (triplanar), half the picture ground | 1.07 → 1.72 → 2.22 ms (+0.64, +1.15) | 84.9 → 80.1 → 77.0 |

The sun's shadow maps do not move (2.62 to 2.74 ms), nor the footprint of the process (3 248 to 3 255 MB at the mud
pose with 0 or 4 steps). At most 5 % of the frame for the whole relief of the ground on that device.

**The averaged share of the march on that Apple M6** (2026-12-31, engine `72558673` against the binary of before
run beside it, 5 launches per side and per count of steps, the machine at rest, run
`2026-12-31-apple-m6-layered-parallax-share-picture-and-cost`), scene pass, median:

| Pose | Steps | Before | With the averaged share | |
|---|---|---|---|---|
| rock slope | 0 | 3.07 ms | 3.09 ms | +0.01 |
| rock slope | 4 | 3.80 ms | 4.46 ms | +0.66 |
| rock slope | 16 | 4.18 ms | 5.10 ms | +0.93 |
| shore | 0 | 4.05 ms | 4.06 ms | +0.01 |
| shore | 4 | 4.51 ms | 4.77 ms | +0.26 |
| shore | 16 | 4.75 ms | 5.08 ms | +0.33 |

The whole parallax at 4 steps goes from +0.72 to +1.38 ms on the rock slope (65.5 to 62.9 frames per second) and from
+0.46 to +0.72 ms at the shore. The march alone carries it (nothing at 0 steps), and most of it does not grow with
the count of steps: § Known gaps.

**The same share read at one level of detail, on that Apple M6** (2026-12-31, engine `01fdb409`, the same binary of
before and the same method, run `2026-12-31-apple-m6-layered-parallax-share-at-a-level-of-detail`), scene pass, median:

| Pose | Steps | Before | One level of detail | | With the anisotropic read |
|---|---|---|---|---|---|
| rock slope | 4 | 3.79 ms | 4.03 ms | +0.24 | +0.66 |
| rock slope | 16 | 4.17 ms | 4.48 ms | +0.32 | +0.93 |
| shore | 4 | 4.52 ms | 4.59 ms | +0.07 | +0.26 |
| shore | 16 | 4.74 ms | 4.83 ms | +0.09 | +0.33 |

About two thirds of the price of the share are given back: the whole parallax is +0.94 ms on the rock slope at
4 steps (64.7 frames per second) and +0.54 ms at the shore. The picture is the anisotropic form's (0.5 from it on
the rock slope for a floor of 0.4, 1.0 on the crop of the shore for a floor of 0.2; no curtain, no slice, the crests
kept; 0 `VUID-`).

**Under Windows the same day** (run `2026-12-31-multi-layered-parallax-share-on-windows`, 5 launches per count of
steps and per device, the machine at rest; against the figures of 2026-12-30 at the same rock pose, two sets of heads,
the averaged read not isolated): on the Intel GPU the parallax over 0 steps goes from +4.98 to +7.88 ms at 4 steps
and from +7.75 to +12.20 ms at 16 (scene pass 27.2 ms at 0 steps, 95 ms the whole frame); on the RTX 3500 Ada from
+0.23–0.27 to +0.39 ms at 4 steps and from about +0.34 to +0.53 ms at 16, inside a regime. At the shore on the RTX:
+0.04 ms, the geometry draws nearly everything there.

**Under Windows with the read at one level of detail** (2026-12-31, engine `01fdb409`, the same machine and method,
run `2026-12-31-multi-layered-parallax-share-at-a-level-of-detail-on-windows`), the parallax over 0 steps at 4 / 16
steps, scene pass, medians of 5 launches:

| Device, pose | One level of detail | The anisotropic read | 2026-12-30, before the share |
|---|---|---|---|
| RTX 3500 Ada, rock pose of 2026-12-30 | +0.25 / +0.34 ms | +0.39 / +0.53 | +0.23 to 0.27 / +0.32 to 0.36 |
| RTX 3500 Ada, rock slope | +0.35 / +0.45 ms | +0.52 / +0.68 | - |
| Intel Raptor Lake-S, rock pose of 2026-12-30 | +6.57 / +10.29 ms | +7.88 / +12.20 | +4.98 / +7.75 |
| Intel Raptor Lake-S, rock slope | +7.26 / +10.91 ms | +8.69 / +12.93 | - |
| Intel Raptor Lake-S, shore | +4.36 / +6.42 ms | +4.66 / +6.73 | - |

The RTX is back to its price of before the share. The Intel device gives back about 45 % of what the share had
added: 1.6 / 2.5 ms are left over 2026-12-30 (§ Known gaps). The picture is the anisotropic form's to the eye on
both devices (no curtain, no slice, the crests kept, 0 `VUID-`); on the Intel device it moves by 1.4 to 1.9 levels
on the rock slope, spread over the picture, with no repeat of that run to subtract.

**On the RTX 3070 Ti (mesh shader: the parallax takes the band between 4 and 1 pixel only)**:

- ⚠️ **The scene pass of this demo falls in one of two regimes from launch to launch**, with the same picture
  (0 pixel beyond 4 of 255), the same zones and the same shader names: on the mud 1.02 to 1.13 ms or 1.72 to
  1.87 ms, on the grass 1.25 to 1.34 ms or 1.68 to 1.81 ms (the two series); the shadow maps and the rest of the frame do not move.
  **It is not the lot's**: the binary of before does it too (1 launch of 9 in the low regime, against 7 of 14 for
  the lot: too few to say the lot changes the odds). **Cause found and fixed on 2026-12-31**: the draw order of the
  ground and of its detail window followed the address of their geometry, and the ground drawn first was shaded
  under the relief which hides it (scenes doc [15](../scenes/15-render-list-categories.md) § *The ground and its detail
  window*). Since then every launch is in the low regime (10 of 10 at rest under Windows, run
  `2026-12-31-multi-ground-draw-order-on-windows-and-macos`); the figures below, taken before, are read inside ONE
  regime.
- Inside a regime, at eye height, 15 launches alternated, two windows of 8 s:

  | Pose, regime | Before | The lot, 0 steps | The lot, 4 steps |
  |---|---|---|---|
  | mud, high regime | 1.74 ms (5 launches) | 1.79 (2) | 1.80 (2) |
  | mud, low regime | 1.02 ms (1) | 1.06 (1) | 1.10 (4) |
  | grass, high regime | 1.70 ms (5) | 1.75 (2) | 1.76 (2) |
  | grass, low regime | 1.25 ms (1) | 1.27 (1) | 1.29 (4) |

  About +0.05 ms for what the lot adds to every pixel of the stack (the masks kept, the two depths, the view in
  the frame), and 0.01 to 0.04 ms for the march itself: at these poses the geometry draws nearly everything.
  One or two frames per second of 126 to 140.
- On the rock slope (triplanar, the band of the parallax wide on the screen), the first series, high regime: 2.02 ms
  before (3 launches) → 2.10 with 0 steps (2) → 2.31 with 4 steps (ONE launch): about +0.3 ms, of which 0.2 for
  the march; from farther 1.89 → 1.98 → 2.18. The two other launches at 4 steps fell in the low regime (1.90 and
  1.84 ms), for which no launch of before exists at these poses. 200 m up: 2.10 → 2.24 → 2.15 (no march: this is
  the noise between launches).
- The sun's cascades do not move (2.35 to 2.43 ms on every side): a shadow program takes no parallax.
- **The two regimes are the engine's, not that desktop's**: a second machine at rest shows them under Windows
  (RTX 3500 Ada, run `2026-12-30-multi-layered-parallax-on-macos-and-windows`: mud 1.05 to 1.08 ms in 7 launches,
  1.61 to 1.68 ms in 8, nothing between, whatever the count of steps), and neither device without mesh shader
  does (Apple M6: four launches within 0.03 ms; the Intel GPU of that Windows machine within 0.07 ms). The two
  devices which show them are the two which draw the terrain's mesh-shading detail window: the lead which gave the
  cause (above). 0.4 to 0.7 ms of the scene pass at eye height (a third of it) was at stake, more than everything this
  lot costs.
- On that RTX 3500 Ada, inside a regime, 4 steps against 0: about +0.02 ms on the mud, +0.23 to +0.27 ms on a rock
  slope (16 steps: +0.09 more). On its Intel GPU: +1.5 ms on the mud (7 % of the scene pass), +5.0 ms on the rock
  (19 %), the figures of the Linux Intel GPU above.
- One screen size.

## Unreal Engine 5 and Unity

| | Unreal Engine 5 | Unity | Ours (2026-12-29) |
|---|---|---|---|
| Layers in one pass | landscape layers, bounded by the samplers of a component (shared samplers, or a runtime virtual texture which caches the blend) | URP: 4 per pass, more passes beyond; HDRP: 8 | 16, three samplers whatever the count |
| Placement | painted weights; slope / altitude / noise written in the material graph | painted splat maps; a rule needs a custom shader or a tool | a rule in the file (slope, altitude, noise), corrected by four painted masks of the terrain (doc 64): a rule without a graph, **but four painted layers at 4 m, no brush: below both for painting** |
| Repetition | distance blend and macro variation by graph nodes | a baked base map far away; a stochastic sampling node in Shader Graph | a far scale per layer chosen in the picture, a variation for the stack: equal to UE5's recipe, without its nodes |
| Border | height blend (`LB_HeightBlend`) | HDRP height-based blend | height blend, `BlendDepth` |
| Projection | triplanar by graph nodes (the world-aligned texture and normal functions, wired by hand per layer) | HDRP LayeredLit: a triplanar mapping per layer; its TerrainLit none | per layer, by a key of the file; a plane which weighs 0 is not read; sizes in metres: equal for the textures (whether theirs skip a plane was not verified), **the rule noise still stretches down a wall**; cost +0.2 to +0.3 ms of scene pass where the rock fills a 1280 × 720 view (§ Cost), theirs not measured |
| Rays (reflections, global illumination) | hit lighting: the full material; Lumen's default: a surface cache (cards) | the full material (HDRP) | reflections: the full stack (rule, masks, wetness, the slices at the cone's level, the layers' normal maps since 2026-12-30); diffuse rays: the stack with a mean per layer (§ What the rays see): equal for the reflections, lighter than their hit lighting for the diffuse rays (a mean, no texture read) |
| Relief of the layers as geometry | the Displacement output of the landscape material drives Nanite tessellation ("Using Nanite with Landscapes", Epic's documentation, read 2026-12-30); users report defects where it meets the layer blend (forum threads on 5.3 to 5.8, issue UE-370671: not verified here) | HDRP: tessellation is a mesh shader's (Lit Tessellation, Layered Lit Tessellation); the Terrain master stack page lists none and marks Depth Offset "N/A" (read 2026-12-30: no official sentence says "not supported") | each layer digs by its own depth, mixed by the shares of the picture, in the mesh stage of the terrain's detail window (§ The relief as geometry): equal to UE5 in principle, with a depth per layer in the file; above what Unity's terrain documents. Where no geometry draws it (the band the geometry hands over, a device without mesh shader), the same mixed relief is a parallax of the stack (§ The parallax of the layers, next row) |
| Relief of the layers in the pixel | the Parallax Occlusion Mapping material function marches ONE height map given as a texture object; Epic's landscape material pages (read 2026-12-30) describe the height blend of the weights, no march over the blended layers, and forum threads report that a texture object cannot be mixed ("Blending POM"): not verified by running it | HDRP: the Layered Lit shader lists a "Pixel displacement" mode (its documentation, read 2026-12-30); what it does with a triplanar layer was not verified; the Terrain master stack page lists no displacement | one march over the relief of the layers laid as the picture lays them (a layer in part by its averaged height), triplanar layers included, the count a value of the file or of the engine: above what either documents for a terrain. **No self-shadow and no depth written: below both there** (§ Known gaps) |
| Far cost | runtime virtual texture: independent of the layer count | per pixel | per pixel, a layer skipped where its mask is 0 |
| Which layer lies at a point, asked by the CPU | the painted weights; a graph-placed layer through a GPU readback | the painted alpha maps only | the rule itself, evaluated in C++ (`LayerRules::weights()`), no readback: equal or better for a rule; the painted masks through the terrain's CPU copy (`masksAt()`, not run yet) |
| Tuning while it runs | the parameters of a material instance, live, saved by the editor; a static switch compiles again | the properties of a material or of a `TerrainLayer` in the inspector, saved in the asset | every number of the file by its path, live, read again by the reader of the file (§ The live tuning): equal for the change; **below both for keeping it** (the definition is answered as JSON, no editor writes the file) |
| Wet shore | written by hand in the landscape material | a wetness decal placed by hand (HDRP) | a key of the file placed by the scene's sea, over any layer (§ The wetness): equal in look, nothing placed by hand; the band and a sheet of water follow the waves drawn at that place (§ The wetness which follows the waves): above both |

What closes the gaps is in the item `multi-layer-splat-material` (a brush and finer masks) and in `wetness-modifier-of-the-layered-material` (the wet look with the temporal anti-aliasing on).

## Known gaps

- **A relief smoothed by the level of detail leaves no gloss behind**: a normal map read at a wide footprint (a
  far ground in the raster, a hit at the cone's width in a reflection) tends to the flat normal and the surface
  reads smoother than it is. Unreal Engine 5 folds that lost variance into the roughness (its composite texture,
  "normal to roughness"); Unity HDRP has a normal-variance filter for the same loss. Not done here, in the raster
  or at a hit. Measured side of it: on the testbed's `terrain` the normal maps of the store's ground change a
  reflection by less than the noise at the two poses tried (§ Proof), their relief being finer than a hit's
  footprint.
- **A layered material on a mesh without tangents keeps a flat relief in a reflection** (the raster builds its
  frame from derivatives where the mesh gives none; a hit has no derivative). Not met in the testbed: its layered
  surfaces carry tangents.
- **Where two layers mix, the geometry and the parallax do not dig exactly one relief**: the mesh stage compares
  the fine heights, the march the averaged height of the layer which covers in part (§ The shares of the march):
  8.4 against 7.5 on the rock slope, by the distance to the geometry. In the band where a mesh-shading terrain
  hands its relief over (4 to 2 pixels of depth) the two are cross-faded by `i.relief.x`; no seam looked for in
  motion. On a device without mesh shader a tuft narrower than the relief is deep is painted on the relief of what
  it covers, it does not stand over it.
- **The averaged read of the march still costs +0.24 ms on a rock slope at 4 steps on an Apple M6** (+0.07 ms at
  the shore), a third more than the parallax of before the share, since it is one read at a level of detail (§ Cost;
  +0.66 ms with the anisotropic read it replaced). **On an Intel integrated GPU under Windows it still costs 1.6 ms
  at 4 steps and 2.5 ms at 16** over the parallax of before the share (a scene pass of 27 to 39 ms there; § Cost);
  on an RTX 3500 Ada, nothing measurable. What would take the rest: reading the averaged height once per layer and
  per march instead of at each call was measured to be the most expensive form (§ The shares of the march); not
  tried: a height averaged in advance in its own small slice, read without a level. A
  pixel still reads the relief once, once per linear step until it crosses, then a fixed count of bisections, and
  each of those calls reads a layer which covers in part twice (three planes each when it is triplanar).
- **Short vertical streaks under some tufts of grass on a rock slope** drawn by the parallax (Apple M6, 2026-12-31,
  4 and 16 steps, the binary of before as well): not explained; no picture of the geometry exists on that device to
  judge them against.
- **Notches of a few pixels on some edges of a bump drawn by the parallax** (the rock, an Intel GPU under
  Windows, 2026-12-30; still there on 2026-12-31 with the averaged share, stepped at 4 steps, milder at 16: not the
  share's): there at 4 steps in two launches, another shape at 16, gone at 64 at that place. Not
  explained (the peer's guess: the march steps over a thin bump from one pixel to the next). Minor.
- **The parallax of the layers casts no shadow on itself and writes no depth**: a bump it draws does not shade
  the ground beside it, its outline against another object or the sky stays the flat surface's, and the shadow
  maps of a device without mesh shader see a flat ground. The same holds for the parallax of a standard material.
  Unreal Engine 5's parallax occlusion function has a self-shadow output and a pixel depth offset, Unity HDRP's
  pixel displacement a depth offset: **below both there**; on a device with mesh shaders the geometry gives the
  three near the eye.
- **A border between two layers does not follow the parallax**: the masks are those of the pixel's own place
  (the owner's decision: computed once). At most the shift of the relief away, a few centimetres on the store's
  grounds.
- **The far scale of a layer has no relief** in the parallax (nor in the geometry): the march reads the near
  scale; where the far scale shows alone the relief is under a pixel deep on the store's grounds.
- **`i.metresPerUV` outside a terrain was not run**: no demo carries a layered material on a mesh. The measure
  from the derivatives supposes coordinates of one scale along both axes.
- **The relief of a border is softer than its picture**: a vertex reads the heights at the level of its spacing, a
  pixel at its own, so where two layers mix the shares of the relief are those of blurred heights. Seen with a
  ground set to dig 0.5 m under a rock which digs nothing: the ground's relief shows between the stones of the
  border (§ Proof). Not a defect at the depths of the store's materials.
- **A relief of the stack on a flat displaced grid was not run** (`water-world`'s sand is a standard material): the
  code path exists (masks of zeros, the tile's own frame), no demo carries it.
- **A hit of a terrain is on its ray-tracing proxy**, which the relief depth sinks under the drawn surface: the
  height above the water a hit computes is lower by that much. Not measured against the wetness border.
- **The diffuse bounce and the probes were proven together, not apart** (§ Proof): the floor under a sphere takes
  the colour of the visible layer; which of the two programs carried it was not separated.
- **The ray tables hold 4096 words for a scene**: its sea, eight surfaces with masks, about ten stacks of sixteen
  layers. Beyond, a warning and the fallbacks of § What the rays see.
- **The slices stay in memory** after the upload (doc 62 § Known gaps): 12 MiB of RGBA per layer at 1024² for the
  three arrays.
- **The wetness leaves no trail**: the sheet of water is where the wave is at this instant and the ground dries at
  once behind it; a drying which takes seconds needs a state per pixel of ground (a texture which follows the shore).
  The band's height follows the sea state, not each wave.
- **The waves on the C++ side are a number the caller gives** (`SurfacePoint::waveHeight`): the CPU has neither the
  spectrum's shelter map nor the displacement; `weights()` answers the wetness of a sea at rest unless told. `getSea()` answers the two ends in `waves`
  (`open`, `sheltered`: `Graphics::ViewSea::openWaveHeight()` and `shelteredWaveHeight()`, from what the render
  thread last noted of the sea); the place between the two is the caller's to know. Read on the testbed's `terrain`
  (wind 16 m/s, shares 0 / 0.3 / 1): cascades 0.2776, 0.10636 and 0.013594 m, open 0.29759 m, sheltered 0.034682 m.
- **The live tuning keeps nothing and has three limits** (§ The live tuning, 2026-12-31): the file is never
  written (the definition is answered, to be copied); a relief goes no deeper than the deepest one of the file (a
  file without any `ReliefDepth` in metres takes none: its reliefs come from its materials, per unit of the
  coordinates); a noise several terms share cannot be changed through one of them (the testbed's file shares three
  of its noises: their scales and seeds are refused, their amplitudes are per term and tuned); no layer, term or
  key which holds an object is added. Each is a load of the file again.
- **No reload of the file**: the arrays are found by name once created; a changed file needs a new launch.
- **The noise is read at the world position**: it does not move with an object (written for a terrain). Over X
  and Z, the default, it stretches down a vertical face; a volume does not (§ The noise). A triplanar layer does
  not change it: only its textures are projected.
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
- **A change of `surface()` is a change of `rtLayeredSurface()`** (2026-12-30): the rays lay the stack by a text of
  their own (`RTLayeredGLSL.hpp`), which reads the numbers from a table where the raster reads them from its
  block. The small functions are shared (`LayerRulesGLSL.hpp`: the cover, the noises, the porosity, the far
  share, the plane weights); the order of the layers, the wetness and the variation are written twice. A number
  added to the block is added to `LayeredRayTable` and to `rayTableOf()`, and the mirror test is run again.
- **The programs of the rays are close to the longest string literal a compiler takes** (2026-12-30): the stack
  took `RTR`'s and `RTGI`'s past 65535 bytes; they are two constants each, joined where the module is built, and
  each one asserts its length (`Effects::MaxProgramLiteralBytes`). `docs/caution-points.md` § *MSVC caps a single
  string literal*.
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
