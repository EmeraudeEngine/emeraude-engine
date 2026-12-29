# Layered materials: `Material::LayeredResource`, a stack of standard materials placed by a rule

> Written 2026-12-29 (lot 4 of the item `multi-layer-splat-material`; the owner's decisions are quoted there). Runs:
> `docs/rundb/2026-12-29-rtx-3070-ti-layered-material-first-picture.md`.

## What it is

One material which draws up to sixteen standard materials of the store on one surface. Each pixel computes, for
every layer above the first, how much of it covers what lies under, from a RULE (bands of slope and of altitude) and
from the HEIGHTS of the two surfaces (the higher one wins at a border). It is written for large surfaces: a terrain.

`Material::LayeredResource` (`src/Graphics/Material/LayeredResource.{hpp,cpp}`) is a third class on
`Material::AbstractSurface`, beside `StandardResource` and `ShaderResource` (graphics doc 61): it fills the same
`Surface` structure as a material written in GLSL and reaches the lighting through the same functions,
`Material::SurfaceProgram`. Its `surface()` is GENERATED from the file; nobody writes GLSL.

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
	"Layers": [
		{ "Material": "Grounds/Sand002", "Repeat": 1.0 },
		{ "Material": "Grounds/Grass001", "Repeat": 1.0,
			"Rule": [
				{ "Type": "Slope", "Min": 0, "Max": 26, "FeatherMin": 0, "FeatherMax": 8 },
				{ "Type": "Altitude", "Min": 204, "Max": 620, "FeatherMin": 3, "FeatherMax": 160 }
			] }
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
| `Rule` (layer) | where the layer lies: the PRODUCT of its terms | an array of 0 to 8 terms (`MaxTerms`); none = everywhere | none |
| `Type` (term) | what the band is measured on | `Slope` (degrees from the horizontal, world normal of the geometry) or `Altitude` (world Y, metres) | mandatory |
| `Min`, `Max` (term) | the band where the term is 1 | two numbers, `Min` ≤ `Max` | mandatory |
| `FeatherMin`, `FeatherMax` (term) | the width over which the term falls to 0 below `Min` and above `Max` (smoothed) | 0 or more; 0 is a hard edge | 0 |

- Layer 0 is the ground: drawn everywhere, a `Rule` on it is ignored with a warning. The layers above cover it in
  the order of the file: the last one written is on top.
- Several terms of one type are allowed in a layer. A layer which must lie in two places (the rock of the cliffs AND
  of the summits) is written twice: a slice is then duplicated in the arrays (the texture cache holds it once on
  disk, the GPU twice).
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
layer's; a slice has one). The parallax relief of the material is not drawn; its height only decides the borders.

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
| 0 | `(BlendDepth, layer count, 0, 0)` |
| then, per layer | `(scale.x, scale.y, normal scale, 0)` followed by one word per term `(Min, Max, FeatherMin, FeatherMax)` |

At most 1 + 16 × (1 + 8) = 145 words, 2320 bytes (the limit of a shared buffer region is about 21 KiB, doc 05). The
values live in the block, the STRUCTURE (how many layers, which terms) in the generated text: a number will change
live without a compilation. `codegenIdentity()` is the hash of the generated text, which holds no name (a name of
the store never enters a shader source); `getSharedUniformBufferIdentifier()` holds the word count.

The generated `surface()` (`LayeredResource::finalize()`):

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
must give texture coordinates and a tangent space (a heightfield does).

## Proof (Linux, RTX 3070 Ti, Release; the rundb file holds the numbers)

Driver `nvidia 620.70.10`, the validation layer proven loaded, a window-less instance (1280 × 720), the engine's
working tree on `develop@0cd0cfc6`.

- **On a mesh** (`light-and-shadow-debug`, a crate added by the console with a four-layer stack whose rule is written
  for its size): 0 `VUID-`, 0 `[Error]`, exit 0; the picture shows the three bands the rule asks for (rock at the
  foot of the vertical faces, a grass band, earth above); the texture report lists
  `Layered/<name>/Albedo` BC7 sRGB, `/Normal` BC5, `/Data` BC7, 4 layers × 1024², 11 levels, 5.34 MiB each.
- **On a terrain** (the testbed's `terrain` demo with `ground=layers`, five layers, sun frozen at noon, no forest):
  0 `VUID-`, 0 `[Error]`, exit 0; five poses looked at: sand along the shore and under the water, grass on the
  gentle ground, earth on the slopes, rock on the cliffs and above 780 m. The same demo with its default ground:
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
- Not run: a scene definition with a `Layered` ground; a layer whose images are larger or smaller than the slice
  beyond 2048² → 1024² and 512² → 1024² (the store's sizes for the four materials used); a layer with a colour and
  no albedo texture; macOS, Windows, AMD.

## Cost

Measured on the terrain demo, `ground=layers` (five layers of 1024²) against its default ground (one standard
material, three 1024² textures), no forest, sun frozen, ray-traced lane, WITHOUT the validation layer, 1280 × 720,
three launches of each side alternated, three windows of 8 s per pose. The machine ran a desktop with a browser and
two chat applications (GPU at 1 to 16 % before the runs, no build, no other instance).

| Pose | Frames per second, one material (median of three launches) | Layered | Scene pass on the GPU, one material | Layered |
|---|---|---|---|---|
| 40 m up, looking along the relief | 173.6 | 169.8 (−2.2 %) | 0.68 ms | 0.86 ms (+0.18) |
| 200 m up, looking over 1 km of relief | 164.9 | 154.7 (−6.2 %) | 0.94 ms | 1.40 ms (+0.46) |
| 20 m up, looking straight down (one layer on the screen) | 170.7 | 171.9 (inside the spread) | 0.46 ms | 0.49 ms (+0.03) |

- The cost is per pixel, and paid where several layers meet: a pixel inside one layer reads that layer and the
  ground; a pixel on a border reads both. Where a mask is 0 the layer costs its mask only.
- **It was measured at 1280 × 720 only.** The scene pass scales with the pixels drawn: the +0.46 ms of the widest
  view is to be expected about four times larger at 2560 × 1440. A measure at the owner's screen size is owed.
- Video memory: three arrays of five 1024² layers are 20.0 MiB (6.68 MiB each, 11 levels); the demo's texture total
  goes from 226.2 to 242.9 MiB (+16.7: the three 1024² textures of its former ground leave). Main memory: the
  slices stay resident, 60 MiB for those five layers (Known gaps).
- Loading: the first launch compresses each slice once (twelve 1024² slices for four materials: the texture cache
  holds them by content, so a slice shared by two stacks, or written twice in one, is compressed once).

## Unreal Engine 5 and Unity

| | Unreal Engine 5 | Unity | Ours (2026-12-29) |
|---|---|---|---|
| Layers in one pass | landscape layers, bounded by the samplers of a component (shared samplers, or a runtime virtual texture which caches the blend) | URP: 4 per pass, more passes beyond; HDRP: 8 | 16, three samplers whatever the count |
| Placement | painted weights; slope / altitude written in the material graph | painted splat maps; a rule needs a custom shader or a tool | a rule in the file (slope, altitude); **no painted weight yet: below both** |
| Border | height blend (`LB_HeightBlend`) | HDRP height-based blend | height blend, `BlendDepth` |
| Projection | triplanar by graph nodes | HDRP triplanar per layer | the UV of the surface only: **steep faces stretch, below both** |
| Rays (reflections, global illumination) | the full material | the full material (HDRP) | a grey dielectric: **below both** |
| Far cost | runtime virtual texture: independent of the layer count | per pixel | per pixel, a layer skipped where its mask is 0 |

What closes the gaps is in the item `multi-layer-splat-material`: masks (the terrain's binding 3), triplanar per
layer, a noise term to break the contours and the repetition, the relief chain, the rays, the wetness modifier.

## Known gaps

- **No ray-tracing export**: `Interface`'s default answers (a grey dielectric). A ray-traced reflection or bounce
  of a layered ground has no colour of its own.
- **The slices stay in memory** after the upload (doc 62 § Known gaps): 12 MiB of RGBA per layer at 1024² for the
  three arrays.
- **No live tuning**: the numbers are in the block for it, the console command is not written (to be proposed).
- **No reload of the file**: the arrays are found by name once created; a changed file needs a new launch.
- **The repetition shows at a distance** and the borders follow smooth level lines: no noise term, no distance
  blend yet.
- **The C++ twin of the rule** (where a layer lies, asked by the placement of vegetation or by the physics) is not
  written.
- Not run: macOS, Windows, AMD; a device without block compression; the forward lane without bindless textures.

## Traps

- A new material class must override `Interface::codegenIdentity()` (two files of one class must not share a
  program) and be added to FOUR places: `Material::Types` (`Materials.hpp`), `getStoreMaterial()` and
  `storeMaterialClass()` (`StoreMaterial.cpp`), the container registration (`Resources/Manager.cpp`), the template
  guard (`tools/template-guard/TemplateInstantiation.cpp`).
- `AbstractSurface::usingPrimaryTextureCoordinates()` only looks at the coordinates with `TextureEnabled` raised:
  a class which samples textures raises both flags, or the vertex stage gives no UV and the program fails to link.
- A feather of 0 is a division by a floor (`max(feather, 1e-6)`), a hard edge: never a division by zero.
- `SliceSources` (the images of one layer at the slice size) keeps pointers into a vector reserved once: it refuses
  a seventh entry instead of growing.
- The slices are written with the base's `Pixmap::copyChannel()` and `fillChannel(Channel, value)`: `copyChannel()`
  refuses a channel the source has not (a grey image has one, named red), so the channel asked of an image is first
  brought to one it has (`readableChannel()`).
