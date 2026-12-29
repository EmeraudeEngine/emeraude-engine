# 2D array textures: `Texture2DArray`, `AnimatedTexture2D` and what makes their image

> Written 2026-12-29 (lot 3 of the item `multi-layer-splat-material`). Owner's decision of 2026-12-29 between three
> forms: **"Nouvelle classe + code partagé"**. Runs: `docs/rundb/2026-12-29-rtx-3070-ti-array-image-shared-by-two-textures.md`.

## Two resources, one image

A 2D array texture is N images of one size behind one binding; the shader gives the layer in the third texture
coordinate (`sampler2DArray`). The engine has two resources which are one:

| Resource | Its layers are | Who picks the layer | Made from |
|---|---|---|---|
| `TextureResource::AnimatedTexture2D` | the frames of a movie | the scene time (`frameIndexAt()`) | a `MovieResource` (a store file, or generated frames) |
| `TextureResource::Texture2DArray` (2026-12-29) | slices the caller composed | the shader, from its own data (a layer index, a blend) | a list of pixmaps given to `load()` |

Unreal Engine 5: `UTexture2DArray` (a list of source textures of one size and format); Unity: `Texture2DArray`
(`CopyTexture` or `SetPixelData` per slice). Ours stands equal on the GPU object (one image, every layer with its own
block-compressed mip chain) and below on tooling: no asset file, no editor, the slices come from code.

Both make their image with the SAME functions, `TextureResource::ArrayImage` (`ArrayImage.hpp`): a slice is filtered,
compressed and uploaded the same way whatever the array means.

- `ArrayImage::create(renderer, description, stopToken)`: the image. `Description` names the owner (class id and name:
  the tag of the traces, the names of the Vulkan objects, the label of the cache entries), the slices (a span of
  pixmap pointers, nothing owned) and the three usage facts (`sRGB`, `normalMap`, `dataAlpha`). On a BC-capable device,
  unless `Core/Graphics/Texture/BlockCompression` is off: ONE format for every layer (BC5 for normal maps, BC4 only
  when every slice is an opaque grey map, BC7 otherwise: `TextureCompressor::selectFormat()`), each slice through the
  texture cache under the label `<name>#layer<index>`, the slices encoded in parallel. Otherwise, or when a slice
  fails to compress: the same chain built on the CPU (`MipChain::build()`), RGBA8 or R8. The count of levels is the
  full chain of the slices' size, capped by `Core/Graphics/Texture/MipMappingLevels`. A stop creates nothing.
- `ArrayImage::createView(image, classId, name)`: the view of the whole array (`VK_IMAGE_VIEW_TYPE_2D_ARRAY`).
- `ArrayImage::configureSampler(settings, createInfo)`: filtering, anisotropy and level cap from the texture settings,
  repeat addressing; given to `Renderer::getSampler()` under the resource's own sampler name.

What a description must respect is checked ALWAYS (once per texture, on a pool thread) and refused with an error: no
slice, a null or invalid one, two sizes, a channel count other than four (RGBA) or one (grey-scale).

## `Texture2DArray`

- **No store, no file**: its container is registered without a store (`Resources::Manager`, "Texture 2D array
  manager"); `load(path)` and `load(json)` are refused with a warning. It is made by the code which composes it:

  ```cpp
  auto & arrays = *resources.container< TextureResource::Texture2DArray >();
  const auto texture = arrays.getOrCreateResourceSync("Terrain/Albedo", [&] (TextureResource::Texture2DArray & array) {
  	return array.enableSRGB(true) && array.load(std::move(slices));
  });
  ```

  The usage (`enableSRGB()`, `enableNormalMap()`, `enableDataAlpha()`: doc 39 § *What the alpha of a texture means*)
  is stated BEFORE the load. A refused load leaves the default resource in its place (one grey 4 × 4 slice).
- **It resizes nothing**: every slice has the size and the channel count of the first one, or the load is refused
  naming the slice. Bringing sources of several sizes to one is the composer's work (the layered material).
- `sliceCount()`, `width()`, `height()`; `request3DTextureCoordinates()` is true (the layer is the third coordinate);
  `frameCount()` stays 1 and `duration()` 0: nothing in it moves with the time.
- Listed by `Core.RendererService.getTextureMemory()` under the class `Texture2DArrayResource` with its format, layers
  and levels.

## Proof (Linux, RTX 3070 Ti, Release, validation layer on; the rundb file holds the numbers)

- **The animated textures did not change.** A crate carrying a three-frame movie (albedo, sRGB) and a three-frame grey
  movie (roughness), `light-and-shadow-debug`, the binary of engine `dc04782f` against the lot:
  - on an EMPTY texture cache, both binaries write the same 241 files, same names, same bytes (the six of the proof
    movies among them: three BC7 sRGB, three BC4);
  - the same order of frames on twenty captures, compressed and uncompressed;
  - the 18 captures taken outside a change of frame differ by 0.04 to 0.35 level out of 255 between the two binaries
    (inside one binary, two successive captures of a held frame differ by 0.03 to 0.13 once settled, by 0.7 to 3 in
    the 8 s which follow a change of frame); the same reported memory (0.398 MiB compressed, 1.289 MiB uncompressed
    for the two textures);
  - 0 `VUID-`, 0 `[Error]`, exit 0 on the six launches.
- **`Texture2DArray`, by a temporary probe in a demo** (no user yet; the probe is not in the tree): four arrays created
  and read back in the texture report: BC7 sRGB 3 × 256², BC7 linear with a data alpha 4 × 512² (10 levels, 1.34 MiB),
  BC5 normals 2 × 256², BC4 grey 2 × 128²; three refusals traced (two sizes, no slice, three channels), each falling
  back to the default resource; 0 `VUID-`, exit 0. Nothing SAMPLED a `Texture2DArray` in that lot (see its first reader
  below).
- **macOS** (Apple M6, MoltenVK, `develop@0cd0cfc6`, run `2026-12-29-apple-m6-array-image-validation`): three trees
  and the bake tool build with 0 warning; `water-world` (twice), `terrain`, `liminal` and `light-and-shadow-debug`
  give 0 `VUID-`, 0 `[Error]` and compress no texture again; the texture reports equal the ones of `dc04782f`; the
  pictures differ from the old binary's by less than two launches of the old binary do. No `Texture2DArray` was
  created there.
- **Windows** (RTX 3500 Ada and Intel UHD, MSVC 14.44, `develop@0cd0cfc6`, run
  `2026-12-29-multi-array-image-validation-on-windows`): Release and Debug build with 0 warning; six launches give 0
  `VUID-`, 0 `[Error]`; none of the 120 ocean frames is compressed again and no older cache file changes; the texture
  reports hold the same figures as before. clang-tidy reported there, and only there, two
  `modernize-use-designated-initializers` on lines moved into `ArrayImage.cpp`: fixed in the layered material lot. No
  `Texture2DArray` was created there. AMD: not run.
- **Its first reader** is `Material::LayeredResource` (2026-12-29, graphics doc `63-layered-materials.md`): three
  arrays of up to sixteen 1024² slices created, sampled with `textureGrad`, 0 `VUID-` on Linux.

## Known gaps

- **The slices stay in memory after the upload**, like every generated image (resources doc 03 § *CPU Copies*):
  nothing can give them back, so nothing releases them. 4 MiB per 1024² RGBA slice; three arrays of four layers = 48
  MiB, of sixteen layers in 2048² = 768 MiB. Releasing them needs the composer to be able to compose again
  (`reloadLocalDataFromOwnSource()` on the model of the packed images, doc 39). UE5 and Unity both drop the CPU copy
  of a non-readable texture: below them here until then.
- **Not in the ray tracing's bindless table**: `BindlessTextureManager` registers 2D views (`sampler2D[]`), and
  `AnimatedTexture2D` gives it one 2D view per frame. A `Texture2DArray` has none: a material which reads one is not
  textured in the traced lanes until the rays lot of the layered material.
- **`AnimatedTextureCubemap`** still makes its own image (uncompressed, doc 39 § *Animated textures in BC7*): a cube
  array is another view type, not folded into `ArrayImage`.
- **Three channels are refused** rather than expanded: every image the engine decodes is already RGBA or grey when it
  reaches a texture (`Abstract::validatePixmap()` converts for `Texture2D`); a composer hands RGBA.

## Traps

- A probe or a test which keeps a `shared_ptr` to a texture in a STATIC outlives the renderer: the exit then reports
  VMA's "Some allocations were not freed", `VUID-vkDestroyDevice-device-05137` and a segmentation fault. Met while
  proving this lot; a resource is held by a scene object or a resource, never by a global.
- A capture which falls ON a change of frame of an animated texture mixes two frames through the temporal
  anti-aliasing: two launches differ there by up to 14 levels with nothing changed. Compare the captures of a held
  frame only (the proof movies hold each frame 20 s).
