# Materials written in a GLSL file (2026-12-24)

A lit material without a C++ class: a JSON file of the `Materials` store names a GLSL file whose `surface()` says what the surface
is, and maybe a second one whose `displace()` moves its vertices. The engine keeps the lighting, the shadows received and cast,
the reflections and the G-buffer. Lots 4 and 5 of [`saphir-v2-proposal.md`](../../saphir-v2-proposal.md); what remains:
[the item of `surface()`](../../todo/saphir-surface-materials.md).
The same idea for the image: [topic 48 of the effects](13-12-post-processing-effects/48-effects-written-in-a-file.md).
Reference: Unreal's *Custom* node and material instances, Unity's *Custom Function* node.

| Class | Role |
|---|---|
| `Material::ShaderResource` | The JSON file, class id `MaterialShaderResource`, container `ShaderMaterials` |
| `ShaderParameterList`, `ShaderParameter`, `ShaderValue` | The declared values and their std140 block, shared with the effects |
| `Material::getStoreMaterial()` | THE choice of a material's class by a mesh, a ground, a terrain, a scene or a console command |
| `Material::EnvironmentReflection` | The reflection of the environment, shared with `StandardResource` |

Owner decisions: the items. Opaque, cutout or blended (§ A blended surface); its vertices moved or not (§ Moving the vertices).

## Writing one

`data-stores/Materials/WetRock.json`, then `data-stores/Shaders/Materials/WetRock.glsl`:

```json
{
	"Source": "Materials/WetRock",
	"Requires": ["UV", "TangentSpace"],
	"Parameters": {
		"Wetness": { "Type": "Float", "Value": 0.3, "Min": 0.0, "Max": 1.0 },
		"Rock": { "Type": "Texture2D", "Value": "Grounds/Rock-albedo", "ColorSpace": "sRGB" },
		"RockNormal": { "Type": "NormalMap", "Value": "Grounds/Rock-normal" }
	}
}
```

```glsl
void surface (in SurfaceInput i, inout Surface s)
{
	s.albedo = texture(uRock, i.uv).rgb;
	s.normal = emNormalMap(uRockNormal, i.uv);
	s.roughness = mix(0.9, 0.1, uWetness);
}
```

A mesh layer, a ground or a terrain names it with `"MaterialType": "MaterialShaderResource"` and `"MaterialName": "WetRock"`; a scene
definition with the type `"Shader"`. The console commands `setGround()` and `createScene()` find the class from the file,
or from the container which holds a material the application made; a name that nothing bears is refused (`Material::storeMaterialClass()` answers nothing, 2027-01-01).

A **variant** gives only the values that change: `{ "Parent": "WetRock", "Parameters": { "Wetness": 0.9 } }`. A name the first
ancestor does not declare is refused; 8 parents at most. ⚠️ The files are merged at the load: a live change of the parent does not
reach its variants, **below** Unreal's material instances.

| `Surface` | Default | |
|---|---|---|
| `albedo`, `emissive` | 0.5, 0 | Linear; the emission in nits |
| `normal` | (0, 0, 1) | Tangent space, +Y up. Read only with `"Requires": ["TangentSpace"]` |
| `roughness`, `metalness`, `ambientOcclusion` | 0.5, 0, 1 | Brought back to [0, 1] |
| `opacity` | 1 | Read with `"AlphaThreshold"` only: [a cutout](#a-cutout) |
| `reactive` | 0.49 | Read with `"Requires": ["Time"]` only: [the reactive mask](#the-time-and-the-reactive-mask) |

| `Requires` | In the GLSL |
|---|---|
| `UV`, `UV1` | `i.uv`, `i.uv1` |
| `WorldPosition`, `WorldNormal`, `ViewDirection` | `i.worldPosition` (metres), `i.worldNormal` (of the geometry), `i.viewDirection` (toward the eye) |
| `VertexColor` | `i.vertexColor` |
| `Time` | `i.time`, in seconds, from 0 to 3600 |
| `PerceptualQualityFactor` | `i.perceptualQualityFactor`, one for the image: 1 at rest, down to 0 while the picture turns fast ([topic 47](47-perceptual-quality-factor.md)). `surface()` only: `displace()` does not get it. 1 in a shadow map, a probe and a render to texture |
| `ViewSize` | `i.viewSize`, the size in pixels of the view being drawn (2026-12-29): the picture's, or the shadow map's in a cutout's shadow pass. `surface()` only. With `dFdx` / `dFdy` it turns a size in the coordinates into a share of the view |
| `SurfaceMasks` | `i.masks`, the four painted masks of the surface under the material, each from 0 to 1 (2026-12-29; [topic 64](64-heightfield-masks.md)): what a terrain was painted with. Zeros on a mesh, on an ocean, on a terrain without masks, and in a shadow pass. `surface()` only. Compiled with the layered material, **not run from a material written in GLSL** |
| `TangentSpace` | `s.normal` counts |
| `TangentFrame` | `i.tangentFrame`, a `mat3` whose columns are the tangent, the bitangent and the normal of the geometry in the world, each of length 1 (2026-12-29): `transpose(i.tangentFrame) * n` brings a normal computed in the world (a triplanar projection) to the tangent space `s.normal` is written in. The geometry must give a tangent space. `surface()` only. ⚠️ Where a mesh mirrors its texture the frame is left-handed (`cross(N, T) = −B`): never assume a hand. Used by the layered material ([topic 63](63-layered-materials.md) § The triplanar layers); run from a material written in GLSL, opaque and as a cutout (`docs/rundb/2026-12-29-rtx-3070-ti-layered-material-triplanar.md`) |
| `SeaLevel` | `i.sea`, a `vec2` (2026-12-29): x is the level at rest of the scene's sea, the world Y in metres; y is 1 when the scene has a sea, 0 without one (x is then 0). `i.worldPosition.y - i.sea.x` is the height above the water. The level at rest, not the moving surface: a wave does not change it. From `seaLevel` of the view block ([topic 63](63-layered-materials.md) § The wetness) |
| `SeaWaves` | four functions, no member of `i` (2026-12-29): `vec3 emSeaWeightsAt(vec2 xz)` — what the water keeps of each of the three wave cascades over a world XZ, 1 in the open sea, its sheltered share where the land shelters it (one texture read); `float emSeaWaveHeight(vec3 weights)` — the root-mean-square height of the waves there, in metres (no read; the surface stays under 3 times it 99.7 % of the time); `float emSeaOpenWaveHeight()` — the same in the open sea, the most the previous one answers (no read: what bounds a branch before the weights are read); `float emSeaRiseAt(vec2 xz, vec3 weights)` — how far the surface stands above its level at rest over that XZ at this instant, in metres (THREE texture reads for each cascade the sea's mesh draws, six by default: call it inside a branch). Zeros for a sea at rest, a scene without a sea, and a program without the bindless table. They read `seaWaves[5]` of the view block and call the two functions the sun's light under the sea calls ([topic 63](63-layered-materials.md) § The wetness which follows the waves, [topic 45](45-the-sun-under-a-sea.md)). Usually asked with `SeaLevel`. The trial compilation of the file (`probeGLSL()`) declares them in their sea-at-rest form (`SurfaceProgram::standaloneFunctionsGLSL()`): a requirement which gives FUNCTIONS, not members of `i`, must be added there too |

- `SurfaceProgram` has two requirements a file cannot ask for (2026-12-30), the layered material being their only
  user ([topic 63](63-layered-materials.md)):
  - `ReliefOffset` (`i.reliefOffset`): how far the relief of a mesh-shading surface moved the pixel. A material written
    in a file gives such a surface no relief, so it would always read zero (§ The relief as geometry);
  - `ReliefView` (`i.relief`, `i.metresPerUV`): what a parallax written in `surface()` needs to draw the relief the
    geometry does not. `i.relief` is a `vec4`: x, the share of the relief the geometry leaves at the pixel (1 without
    displaced geometry, the band of the view on a terrain's detail window, 0 on another mesh-shading surface); y, the
    pixels one metre covers at the pixel; z and w, the pixels of depth at which a parallax is whole and at which it
    ends (`Graphics::ReliefThresholds`). `i.metresPerUV` is the metres of one unit of `i.uv` (exact on a terrain,
    measured from the pixel's derivatives elsewhere, 1 without `UV`). It asks the camera of the view: never in a
    shadow pass. `SurfaceProgram::requestVertexInputs()` declares the flat varying `ReliefBand` in the mesh stage of
    a terrain's detail window, `writeReliefView()` fills the two members (§ The parallax of the layers).
  ⚠️ `ReliefView` is the sixteenth bit of the requirement word (`uint16_t`): the next requirement widens it.
- An input that is not required does not exist: the GLSL is refused. A geometry without a required attribute is refused, and the
  message names it.
- **Values**: the types of the effects (`Float`, `Integer`, `Boolean`, `Vector2` to `Vector4`, `Color`). A `Color` is given as
  written: linear here, as `StandardResource` reads its own. 32 values, 12 textures at most.
- **Textures**: `Texture2D`, with `ColorSpace` (`sRGB` or `Linear`, the default), and `NormalMap`, read with `emNormalMap(map, uv)` or
  `emNormalMap(map, uv, strength)`: it stores two channels, a plain `texture()` gives a wrong Z.
- `setParameter()` changes a value for everything drawn with the material, at the next frame, without a compilation.
- `"PhysicalMaterial"` is read as for `StandardResource`.

## A cutout

`"AlphaThreshold": 0.5` at the root, the key of `StandardResource`: a fragment whose `s.opacity` is below the threshold is not drawn.
Unreal's *Masked*, Unity's *Alpha Clipping*; the hashed cutout is not offered.

- The material stays in the opaque list, writes the depth and the G-buffer, and is lit by the deferred lights.
- **Its shadow is drawn by the same `surface()`**: the shadow follows whatever the function computes, a texture, the world position
  or the time. A cutout which requires `ViewDirection` is **refused at the load**: a shadow map has no camera (owner, 2026-12-24;
  Unreal and Unity give the light's eye there, and the shadow leaves the picture).
- The threshold is the `Float` parameter `AlphaThreshold` of the block, declared by the engine (an author's parameter of that name,
  a value or a texture, is refused): one value for the picture, the shadow and the rays, changed live by
  `setParameter("AlphaThreshold", …)` without a compilation.
- A **variant** may change the threshold, or give one to an opaque parent (the nearest wins): Unreal's material instance does the
  same with its *Opacity Mask Clip Value* and its blend mode. A variant that only changes the value shares its parent's program;
  one that turns an opaque parent into a cutout has its own. A variant cannot take the threshold away: `"AlphaThreshold": null` is
  refused like in a material without parent (a number from 0 to 1).

## The time and the reactive mask

`"Requires": ["Time"]` gives `i.time`: `Renderer::shaderTime()`, the clock of the ocean and of the clouds
(`Renderer::animationTime()`: every drawn frame, **still during a pause**, kept across a scene change) folded on one hour, so a
`float` keeps its precision. Unreal's *Time* node and Unity's `_Time` are not folded and lose theirs after hours. The same value in
every view of a frame: the shadow of an animated cutout moves with it.

`s.reactive` tells the temporal anti-aliasing how much to forget its history at that pixel, where the picture changes without
anything moving (a scrolling texture has no motion vector): 0 keeps the history, up to 0.5 weakens it, above drops it and marks the
pixel for the next frame (`Interface::reactiveMaskExpression()`, `Effects/Resolve/TAA.cpp`). It is read when the material requires
`Time`, and only then. Unreal has one flag for the whole material (*Has Pixel Animation*; *Responsive AA* for a translucent one),
Unity nothing for an opaque surface: there a scrolling texture smears until the author acts.

**The default is 0.49** (owner, 2026-12-24, on the measurement below): an author who writes nothing gets a sharp animation. Write
`s.reactive = 0.0` where nothing changes, a value above 0.5 where everything does.

| Temporal anti-aliasing on, 140 frames a second | `reactive` 0 | 0.49 | 1 |
|---|---|---|---|
| Bands scrolling at 57 pixels a second (0.4 a frame): contrast (146 when still) | 90 | 145 | 148 |
| … pixels between the dark and the bright level | 65 % | 10 % | 8 % |
| The same bands, still: change between two captures, levels out of 255 | 0.20 | 2.0 | 5.2 |

⚠️ Without the temporal anti-aliasing (`Core/Graphics/PostProcessing/TemporalAA/Enabled`) nothing reads the mask: the six cases are
the same picture.

## What the rays see: the `RayTracing` block

A ray does not run `surface()`: it reads one record of constants and textures per material (`GPURTMaterialData`). The block gives
that record, role by role; without it a traced reflection sees a grey dielectric (albedo 0.5, roughness 0.5).

```json
{
	"Source": "Materials/Lantern",
	"Requires": ["UV", "TangentSpace"],
	"AlphaThreshold": 0.5,
	"Parameters": {
		"Paint": { "Type": "Texture2D", "Value": "Props/Lantern-albedo", "ColorSpace": "sRGB" },
		"Relief": { "Type": "NormalMap", "Value": "Props/Lantern-normal" },
		"Packed": { "Type": "Texture2D", "Value": "Props/Lantern-orm" },
		"Glow": { "Type": "Color", "Value": [1.0, 0.6, 0.2, 1.0] },
		"GlowAmount": { "Type": "Float", "Value": 20000.0, "Min": 0.0 }
	},
	"RayTracing": {
		"Albedo": "Paint",
		"Normal": "Relief",
		"Roughness": { "Parameter": "Packed", "SourceChannel": 1 },
		"Metalness": { "Parameter": "Packed", "SourceChannel": 2, "Factor": 0.8 },
		"Emissive": { "Parameter": "Glow", "Factor": "GlowAmount" }
	}
}
```

| Role | Takes |
|---|---|
| `Albedo` | three numbers (linear, not below 0), a `Color` / `Vector3` / `Vector4` parameter, or a `Texture2D` |
| `Normal` | a `NormalMap` |
| `Roughness`, `Metalness` | a number from 0 to 1, a `Float` parameter, or a `Texture2D` |
| `Emissive` | three numbers, a colour parameter or a `Texture2D`; in nits once multiplied by its `Factor` (1 without one) |
| `Opacity` | a `Texture2D`: what a cutout is cut by. A number from 0 to 1 or a `Float` parameter only when `Albedo` is not a texture: one opacity for the whole surface |

- A role is a value, the name of a parameter, or `{ "Parameter": …, "SourceChannel": …, "Factor": … }`. `SourceChannel` (0 red to
  3 alpha, the word of `StandardResource`; red without it) picks the channel of the texture of a `Roughness`, a `Metalness` or an
  `Opacity`. `Factor`, a number not below 0 or the name of a `Float` parameter, multiplies an `Emissive`, and the texel of a
  `Roughness` or of a `Metalness` (owner, 2026-12-24, for the two words). For a `Roughness` and a `Metalness` it goes **from 0 to
  1**: a number above 1 is refused at the load, and a `Float` parameter raised above 1 live counts as 1 (owner, 2026-12-24: the
  record holds the factor of the texel, and the picture bounds the product, not the factor).
- **A role that names a texture needs `"UV"` in `Requires`** (owner, 2026-12-24), even when `surface()` never reads `i.uv` (a
  triplanar material): a ray reads a texture at the primary coordinates of the geometry, and only that requirement makes the
  engine refuse a geometry which has none, as it does for a `StandardResource`. Refused at the load otherwise.
- A parameter named by a role is read **live**: `setParameter()` reaches the record at its next export
  (`exportRTMaterialData()`, under the values' lock). A role given as a number does not change.
- **A cutout**: the rays cut it by its `Opacity` texture, else by the alpha of its `Albedo` texture, against the same threshold: the
  one rule of every material (`rtCandidateIsSolid()`, [post-processing 26](13-12-post-processing-effects/26-every-ray-query-judges-its-alpha-tested-candidates-rtalphate.md)).
  - With neither texture and no `Opacity`, the rays see the whole triangle, and the load says so once (a warning, in every
    lighting lane).
  - With no texture and an `Opacity` given as a number or a `Float` parameter, the surface has ONE opacity: the rays see the whole
    object or nothing of it, as the picture does when `surface()` writes that parameter into `s.opacity`.
  - ⚠️ An `Opacity` given as a number or a `Float` parameter beside an `Albedo` texture is **refused at the load** (owner,
    2026-12-24): the rule above reads the alpha of that texture and would never look at the number, the object would leave the
    picture and stay in its reflection. Unreal and Unity evaluate the material's opacity mask at each ray: the engine stays below
    them there (the rays do not run `surface()`, § Known gaps).
- A **variant** has no `RayTracing` block (refused): it takes its ancestor's, read with its own values.
- An unknown role, a wrong type, a `SourceChannel` out of 0 to 3 or without a texture, a `Factor` where none applies: each refused
  with its reason (twelve wrong blocks run, `BadRT*` of the run below; the refusals of a texture without `"UV"`, of an `Opacity`
  number beside an `Albedo` texture and of a `Factor` above 1 came with the review of the same day, § Verified).

## A blended surface

`"BlendingMode": "Normal"` or `"Add"` at the root (owner, 2026-12-24): Unreal's *Translucent* and *Additive*, Unity HDRP's
*Alpha* and *Additive*. `s.opacity`, bounded to [0, 1], is the alpha.

- The material leaves the opaque list for the translucent ones: drawn after the opaque surfaces, back to front by object, lit
  forward, one pass per light, each weighted by the alpha. It is not eligible to the deferred lights
  (`deferredLightingEligible()`). `Normal` blends over the picture, `Add` adds its light to it.
- **Refused**: `"Multiply"` (below), `"Screen"` and any other word; a `BlendingMode` beside an `AlphaThreshold`, the variant's
  included. ⚠️ `StandardResource` does not read this key: its `Opacity` component arms `Normal` and nothing else; `Add` and
  `Multiply` were only reached by the sprites until now.
- **Its shadow is the one of a cutout at 0.5**, drawn by the same `surface()` (`BlendedShadowTest`): a depth map holds no partial
  occlusion, and the rays cut a blended surface at the same 0.5 (`GPURTMaterialData::RTBlendedCutoff`, tied by a `static_assert`).
  A uniform glass at 0.6 casts a full shadow, at 0.3 none. ⚠️ Not the rule of `StandardResource`, which cuts only when it has an
  alpha texture and casts a full shadow otherwise: the same glass at 0.3 differs by its shadow, on purpose.
- **A blended surface that requires `ViewDirection` is loaded and casts no shadow** in the shadow maps (`castsNoShadow()`; a
  warning at the load): its shadow program discards everything, `surface()` is not called there. A cutout with that requirement
  is still refused. Unreal's default for a *Translucent* material.
- **The depth is written**, unless the instance turns it off, as for every blended material of the engine. Unreal and Unity do not
  write it by default (item [`translucent-surfaces-write-depth`](../../todo/translucent-surfaces-write-depth.md)).
- **The rays**: the material carries `GPURTMaterialData::IsBlended`; a ray meets it where the opacity the `RayTracing` block gives
  reaches 0.5. Without an `Opacity` role or an albedo texture the rays see the whole geometry (the warning of a cutout).
- A **variant** may give, change or take the mode away (`"BlendingMode": "None"`); the nearest wins. The mode is part of
  `codegenIdentity()`: two variants of one file in `Normal` and in `Add` have the same flags and the same GLSL, and would have
  shared one program, whose pipeline holds the blend state.
- `enableBlending()` from code is ignored with a warning: the definition decides.
- **`Multiply` is refused**: a file material is lit, it writes a radiance in nits, and the pipeline's `Multiply` multiplies the
  picture by what is written (measured: the mean of the picture from 42 to 148 out of 255, burnt white). A filter no light
  reaches is the item [`file-material-multiply-filter`](../../todo/file-material-multiply-filter.md), with what a first attempt
  met.

## Moving the vertices: `displace()`

`"Displace"` names a SECOND GLSL file, compiled in the vertex stage only; `"MaxDisplacement"` says the farthest it moves a vertex.
Unreal's *World Position Offset* with its *Max World Position Offset Displacement*, Unity's vertex stage of a Shader Graph. Owner
decisions, 2026-12-24 (§ *What was decided, and what was not kept*).

```json
{
	"Source": "Materials/Flag",
	"Displace": "Materials/FlagWave",
	"MaxDisplacement": 0.25,
	"Requires": ["UV", "Time"],
	"Parameters": { "Amplitude": { "Type": "Float", "Value": 0.25, "Min": 0.0, "Max": 0.25 } }
}
```

```glsl
void displace (in DisplaceInput i, inout Displacement d)
{
	d.position += i.normal * uAmplitude * i.uv.x * sin(i.time * 3.0 + i.worldPosition.x);
}
```

| `DisplaceInput` | |
|---|---|
| `position`, `normal` | **Object space**, after the skinning and the wind |
| `worldPosition` | Of `position`, in metres, read only: a phase read there is continuous from one object to the next |
| `uv`, `vertexColor`, `time` | With `UV`, `VertexColor`, `Time` in `"Requires"` — ONE list for both files |

| `Displacement` | Starts as | |
|---|---|---|
| `position` | the vertex | Object space: where the vertex goes |
| `normal` | the geometry's | Object space. The author writes it or leaves it: nothing derives it (Unity's model; Unreal does not correct it either) |

- **The last link of one chain**: skinning, then the wind, then `displace()`, then every consumer — the picture, the three kinds
  of shadow map, and the previous position of the motion vectors (`AbstractVertexStage::vertexPositionExpression()`,
  `previousVertexPositionExpression()`, `vertexFrameExpression()`). The shadow is the one of the displaced surface.
- **The parameters and the textures are the ones of `surface()`**: the block and the samplers are declared in both stages
  (the set's layout takes the vertex stage only for a material that displaces). A texture is read there at its first level.
- **`MaxDisplacement` is mandatory**, a number above 0, in the units of the object (it grows with the object's scale, as the
  displacement does): the VISIBLE bounding box and sphere of a mesh grow by it at the load
  (`Renderable::Abstract::publishDisplacedBounds()`, `visibleBoundingBox()`; a flat mesh too), so an object whose displaced surface is still in view is still drawn.
  ⚠️ A value below what `displace()` really does makes the object vanish near the edge of the screen and of the shadow maps;
  nothing checks it. A parameter that scales the displacement gets a `"Max"` that keeps it inside.
- **The normal**: a null one keeps the geometry's; the tangent is made orthogonal to the new normal (Gram-Schmidt) and the
  binormal keeps its handedness, so a normal map stays right on a displaced surface.
- **The time is `i.time` of `surface()`**. When the motion vectors are written, `displace()` runs a second time with the previous
  position, the previous model matrix and the time of the previous frame (`previousAnimationTime` of the three view blocks,
  `Scene::updateVideoMemory()`): a moving vertex reports its motion, the temporal anti-aliasing keeps it sharp. On the
  frame of the hourly fold of the clock the previous time is the current one: no motion for that frame, and `i.time` never goes
  below 0. A pause reports no motion.
  ⚠️ `"Time"` in `"Requires"` also makes `surface()` [reactive](#the-time-and-the-reactive-mask) (0.49 by default): where only the
  vertices move, write `s.reactive = 0.0` — they have motion vectors, the history can be kept.
- **A variant** may give its own `MaxDisplacement` (it raised the amplitude; the nearest wins), never a `Displace` file: refused,
  as `Source`. A `MaxDisplacement` on a family without a `Displace` file is refused.
- **Refused at the load**, each with its reason: one of the two keys without the other; a `Displace` that is not the name of an
  existing source; a `MaxDisplacement` that is not a number above 0.
- **Refused when the program is made** (the object is not drawn, the error names it): a geometry without a normal, or without
  the texture coordinates or the vertex colour `"Requires"` lists; a terrain, an ocean, an imposter, a beam, a path and a
  billboard (a sprite), whose position is their own; what is drawn by a mesh shader (a displaced grid, a terrain's detail window),
  whose stage is not given the material's set (owner, 2026-12-24).
- **The file is probed alone, as a vertex shader** (`MaterialDisplace <file>`), and followed like the first one: each file has its
  registration in `Material::ShaderReloader` (`ShaderFile::Surface`, `ShaderFile::Displace`). A `Displace` file that does not
  compile draws the material in magenta and leaves the vertices in place; an edit with an error keeps the last valid version.
  The reserved names of a `displace()` file: the ones of `surface()`, plus what starts with `va` or `pc`, and `Matrices`,
  `InstanceTransforms`, `SkinningMatrices` (`VertexEngineNames`).
- **In a shadow map** the depth program of a displacing material holds the view set (the time), the material's set (its block
  and textures) and a model matrix: the classic 2D one pushes the model matrix alone, as for a world-space cutout
  (`ShadowCasting::materialDisplacesVertices()`, `readsViewProjectionFromViewBlock()`). Its key holds the layout and
  `codegenIdentity()`, which hashes both texts.
- ⚠️ **A generator enables the displacement BEFORE anything reads the position** (`Interface::generateVertexDisplacementCode()`,
  called by `Generator::SceneRendering` and `ShadowCasting` themselves): the velocity outputs take the expression of the position
  at the moment they are synthesized. Enabled from `generateVertexShaderCode()`, which comes later, the displaced vertex
  reported no motion and the object left trails under the temporal anti-aliasing (found by the measurement, 2026-12-24).
- **Cost**: one call of `displace()` per vertex and per pass that draws the object, two in the pass that writes the motion
  vectors. No buffer, no extra pass.

### What was decided, and what was not kept (owner, 2026-12-24)

| Decision | Not kept |
|---|---|
| The space is the OBJECT's, the last link of the engine's chain (Unity's vertex stage) | An offset in world space after the model matrix (Unreal's): every pass would have to apply it after its own transform |
| The author may write the normal; nothing derives it (Unity's model) | Three calls a vertex to derive it; never corrected (the wind's state) |
| The clock of `surface()`, its previous value added to the view blocks | The wind's clock: another clock than the fragment's, not folded, absent for instanced renderables and cubemap targets |
| A mandatory `MaxDisplacement`, in the units of the object | A default bound: an object that vanishes without a word |
| A second file for the vertex stage | Both functions in one file: a fragment-only built-in would not compile in the vertex stage |
| The collision shape keeps the geometry's box (as Unreal and Unity) | A collision box grown by `MaxDisplacement` |
| A surface drawn by a mesh shader refuses `displace()`, with a message | Drawn undisplaced |

Minor defaults, never overruled: a variant gives its own `MaxDisplacement` but never a `Displace` file; a file that does not compile
draws in magenta and leaves the vertices in place; on the frame of the hourly fold of the clock no motion is reported; any finite
`MaxDisplacement` above 0 is taken.

## How it works

- **In the video memory** the class sits on the family level of the materials since 2026-12-28
  ([topic 61](61-the-family-level-of-the-materials.md)): the level carries the block, the sets and the flush of a changed value;
  `ShaderResource` creates its textures (`prepareCreation()`), declares and writes them, takes the first version of its files
  (`finishCreation()`) and stops following them (`releaseCreation()`).
- **The environment is always reflected** (`useEnvironmentCubemap()`), as in Unreal and Unity; a `StandardResource` asks for it with
  `"Reflection": {"Type": "Automatic"}`. IOR 1.5: F0 = 0.04 for a dielectric.
- **Deferred lights**: eligible unless blended (no advanced lobe): `surface()` runs once for them ([topic 38](38-deferred-punctual-lights.md)).
- **Program identity**: `Interface::codegenIdentity()`, the hash of the author's text with its includes and of all the declarations, is
  part of the three program keys. The layout alone is not enough: it only tells the size of the block and the number of textures.
  Two variants have the same identity and share one program. ⚠️ A new class of material whose GLSL is not entirely told by its layout
  and its flags MUST override it.
- **One call for the picture and the shadow**: `ShaderResource::writeSurfaceCall()` fills `emInput`, calls `surface()` and writes
  the cutout test; `generateFragmentShaderCode()` and `generateShadowAlphaTestCode()` both use it, and
  `generateShadowVertexCode()` asks the vertex stage for what `Requires` lists.
- **What surrounds `surface()` is not the class's own** (owner, 2026-12-29, "Fonctions partagées"): the two structures, the
  requests to the vertex stage, the call, the bounds of the answer, its hand-over to the light generator and the environment
  reflection are the functions of `Material::SurfaceProgram`, which every material with a surface function calls
  ([topic 61](61-the-family-level-of-the-materials.md) § *From a surface function to the lighting*). `ShaderResource` keeps what
  is a file's: the declared parameters and their block, the author's text and its includes, the probe which refuses a file, the
  cutout threshold, the shadow of a blended surface, `displace()` and the hot reload.
- **The depth-only program of a classic 2D shadow map has no view set and no model matrix**: it pushes the model-view-projection
  matrix alone. A material says what its shadow needs through `Interface::shadowPassReadsView()` (the time) and
  `Interface::shadowPassReadsWorldSpace()` (`WorldPosition`, `WorldNormal`), and `Generator::ShadowCasting` then binds the view set,
  and for the second pushes the model matrix alone: [`shadow-mapping.md`](../../shadow-mapping.md) § *The shadow of a cutout that
  reads the view or the world space*. A cubemap and a cascaded map already had both.
- **The time is in the three view blocks** (`animationTime`, a free lane after `iblSlotBase`: none of them grew for it), written at
  each upload by `ViewMatricesInterface::updateVideoMemory()`: `Scene::updateVideoMemory()` builds one `ViewUploadContext`
  per frame, with one `Renderer::shaderTime()` for every view of the frame. `previousAnimationTime`, the next free lane, is the
  value the previous frame was drawn with (§ Moving the vertices).

## Editing the file while the material is drawn

With `Core/Graphics/Shader/EnableHotReload`, or on demand with `Core.RendererService.reloadShaderSources()`
([saphir topic 28](../saphir/28-shader-sources-as-files.md)). Unreal and Unity do the same, and show an error the same way.

| The file | What is drawn |
|---|---|
| does not compile at the load, or an include is missing | magenta, at any exposure, until the file is corrected |
| is saved with a valid text | the new version, 0.6 to 1.2 s after the save (the watcher looks twice, 0.5 s apart), in a pause too |
| is saved with an error | the last valid version; the message gives the author's file and line, once for all the variants |

- **The probe** (`ShaderResource::probeGLSL()`): the author's text and the material's declarations, alone in a small shader
  of its own stage: a fragment one for `surface()`, a vertex one for `displace()`. It tells whether a version compiles without touching the programs in use. At the load it runs on the loader thread;
  afterwards on the thread pool (`Material::ShaderReloader`, owned by the renderer).
- **A version is taken between two frames**, on the rendering thread: a frame draws one version. `ShaderReloader::generation()`
  then changes, and every instance prepares again (`isReadyToRender()`, `isReadyToCastShadows()`, the refusals). Only the programs
  of the edited material are new: the others are found in the caches.
- ⚠️ **Reserved names**: the author's text shares one program with the engine's. What starts with `em`, `sv`, `ub`, `ltc`, `hf`, `oc`
  or `gl_` belongs to the engine. Its generic functions got the `em` prefix for that reason (`emFresnelSchlick()`, `emRandom()`…): an author
  can name their own `random()`. The engine's names without a prefix (`View`, `PointLight`, `LightBlock`…, `EngineNames` in
  `ShaderResource.cpp`) are declared in the probe, which refuses them at once. **A new global name in the lighting code gets the
  `em` prefix, or a place in that list**: otherwise a text the probe accepts leaves its object undrawn.
- **A parameter** whose GLSL name (`u` + its name) is the engine's is refused at the load: its declaration is in every version, the
  magenta one included.
- **The author's macros end with the text** (`#undef`, base source-tree doc 38): a `#define N 4` does not reach the engine's code.
- **`layout` is refused**, with the file and the line, in a material and in an effect: the compiler accepts a resource the pipeline
  layout does not have, and the driver then reads anything.
- ⚠️ The probe does not know the geometry: a text it accepts is still refused by a geometry without a required attribute, and that
  object alone is not drawn.

⚠️ **A generator must not read the material's block without asking.** The mesh-shading surface
([saphir topic 21](../saphir/21-the-mesh-shading-surface.md)) read `parallaxHandover` and `heightScale` for any material: with a file
material, the programs of a terrain's detail window failed to compile. It now asks for the relief first; without one, a tile is one quad.

## Verified (Linux, RTX 3070 Ti, 2026-12-24, 0 `VUID-`)

Lane without ray tracing, 1280×720, three captures a side, mean difference out of 255. The same scene, once with `StandardResource`
materials and once with their rewriting as files.

| Scene | Same materials, one launch | Same materials, two launches | Standard / file |
|---|---|---|---|
| `light-and-shadow-debug`: ground, textured, metal and emissive meshes, sun, bulb, spot | 0.002 to 0.004 | 0.003 to 0.004 | 0.005 to 0.007 |
| `terrain`, bare (CDLOD) | 0.20 to 0.31 | not measured | 0.23 to 0.31 |

- A live `setParameter()` on the terrain gives the picture of the variant that has the same value. An unknown name, another type and a
  NaN are refused; a value out of the limits is brought back.
- Eleven wrong definitions, each refused with its reason: a loop of parents, an unknown parent, name, source, texture or requirement,
  a wrong value, a wrong `Parameters`, a missing vertex attribute.
- macOS (Apple M6, MoltenVK 1.4.2, 0 `VUID-`): Standard / file 0.01 to 0.14, as two launches of the same materials (0.08 to 0.14).
- Windows (RTX 3500 Ada, driver 597.34, 0 `VUID-`): Standard / file 0.02 to 0.14, as two launches of the same materials (0.01 to 0.13).
  `terrain` and `relief` with mesh shaders: no shader error.

Live editing (Linux, RTX 3070 Ti, 2026-12-24, both lighting lanes, 0 `VUID-`), on `light-and-shadow-debug` with two broken materials,
one material and its variant:

- A wrong GLSL and a missing include are magenta from the load, then drawn once the file is corrected or created.
- A valid edit changes the material and its variant; an error leaves the picture as it was (0.026, as two captures of one state: 0.038),
  with one message that names `L4/Rock.glsl:8`; the correction is then taken.
- Three scenes destroyed while a new version compiled, and a stop of the engine during another: clean exits.
- After a review (the same day, each defect reproduced on the former code first): `#define N 4` and `#define F0 0.04` are drawn as the
  original (0.019; the object vanished before); `layout`, `hfHeight` and a recursion are refused with the file or the reason, the
  picture stays (0.008 to 0.035); a file saved in a pause is drawn 0.6 to 0.7 s later (never before); a file edited while the shadow maps are off
  keeps its shadowed lights when they come back (0.037; 2019 draws without a program before); a broken material on an object
  without a lighting is magenta (black before).
- macOS (Apple M6, MoltenVK 1.4.2, lane without ray tracing, 0 `VUID-`): the same scenarios, the version drawn 0.6 to 1.1 s after the
  save, the refused ones without a long frame (21 to 29 ms); clean exits.
- Windows (RTX 3500 Ada, driver 597.34, both lanes, 0 `VUID-`): the same scenarios, the version drawn 0.7 to 1.3 s after the save, the
  refused ones without a long frame (20 ms, two at 66 ms at most); clean exits.
- The corrections after the review, on macOS and on Windows (the machines above, 2026-12-24, 0 `VUID-`): the macros, the refusals, the
  shadow maps switched during an edit, the pause (drawn after 0.57 to 1.04 s) and the magenta without lighting, as on Linux.
- ⚠️ Not seen yet: AMD.

Part 3 (Linux, RTX 3070 Ti, 2026-12-24, every run 0 `VUID-`, 0 error, clean exit; the numbers and the commands:
[the run](../../rundb/2026-12-24-rtx-3070-ti-file-material-cutout-time-ray-tracing.md)). `light-and-shadow-debug`, three crates,
mean difference out of 255:

- **Cutout**, lane without ray tracing, eight captures a side: standard / file 0.005 to 0.027, as the captures of one launch (0.007
  to 0.027); the shadows of the sun, the bulb and the spot are cut. A variant at 0.95 matches the standard one at 0.95; a variant
  that gives a threshold to an opaque parent matches the cutout written directly (0.006 to 0.027).
- **World space in the shadow**: a cutout by the height draws its cut shadow in the three kinds of map, each light alone. A cutout
  that lets everything pass matches the opaque material, light by light: 0.000 to 0.008, all lights 0.000 to 0.011 (one launch:
  0.001 to 0.010). Before the model-pushed form, its classic 2D program did not compile and the spot's shadow was missing.
- **Time**: a crate blinking every two seconds and its shadow are in step in eight captures; three captures in a pause are the same
  picture (0.015 to 0.016).
- **Rays**, ray-traced lane, mirror ground, a cutout, a textured rock with its normal map and an emissive metal: standard / file
  with the block 0.037 to 0.048 (one launch: 0.035 to 0.037); without the block 4.3, 11.6 % of the pixels beyond 4 levels.
- Seventeen wrong definitions, each refused with its reason (five thresholds, twelve `RayTracing` blocks).
- **After the review of the same day** (four readers, four verifiers, on the uncommitted change; same machine, 0 `VUID-`, 0 error
  besides the refusals, clean exit; [the run](../../rundb/2026-12-24-rtx-3070-ti-file-material-review-refusals.md)): six more wrong
  definitions, each refused with its reason — an author's texture named
  `AlphaThreshold`, a variant's `"AlphaThreshold": null`, a role's texture without `"UV"`, an `Opacity` number then an `Opacity`
  `Float` parameter beside an `Albedo` texture, a `Factor` of 2 on a `Roughness`. Before the three refusals the last four loaded
  without a word (run on the binary of before). Five definitions that must still load do, in both lighting lanes: the same
  material without the block, an `Opacity` number and an `Opacity` parameter without an albedo texture, a `Factor` of 1, an
  `Emissive` factor of 5. The seventeen refusals above give the same 68 error lines as before, and the ray-traced comparison is
  unchanged (standard / file 0.034 to 0.048, one launch 0.040 to 0.049, at most 0.13 % of the pixels beyond 4 levels).
- **Part 3 on Windows and macOS** (engine `e9fa441a`, 2026-12-24): Release and Debug 0 error and 0 warning on both; RTX 3500 Ada,
  16 launches, and Apple M6 (MoltenVK, the lane without ray tracing), 19 launches: each exit 0, 0 `VUID-`, the layer proven; the
  cutout matches the standard one within the noise of one launch on both; the world-space cutout in the 224-byte 2D block draws
  its half shadow on both; the 17 + 6 refusals each with its reason. Runs:
  [RTX 3500 Ada](../../rundb/2026-12-24-rtx-3500-ada-file-material-part-3-validation.md),
  [Apple M6](../../rundb/2026-12-24-apple-m6-file-material-part-3-validation.md). ⚠️ Both saw the SHADOW of a blinking cutout
  follow the crate in a fade: the temporal anti-aliasing converging on the ground (about 0.45 s, measured on the M6 with the
  effect on and off), not the shadow pass.
- **A blended surface** ([run](../../rundb/2026-12-24-rtx-3070-ti-file-material-blending.md)): a glass at opacity 0.6 written
  as a file matches the `StandardResource` one, one crate a launch: lane without ray tracing 0.000 to 0.035 for 0.001 to 0.035
  inside one launch, no pixel beyond 4 levels; ray-traced lane, with its `RayTracing` block, 0.003 to 0.097 for 0.004 to 0.096,
  at most 0.05 % beyond 4. ⚠️ Without that block the ray-traced lane differs (0.37 to 0.48, up to 3.3 % beyond 4): the rays then
  see the default surface, not the glass. At 0.3 the two differ by the shadow alone, as decided (2.1 to 3.2, sun and spot). `Add`,
  a variant back to `"None"`, a blended surface that reads the view direction and a blended foliage draw as expected, by eye. Six
  wrong definitions are refused, each with its reason. The part 3 series gives its same refusals (68 and 24 error lines).
- **Part 4 on Windows and macOS** (engine `953c96a2`, 2026-12-24): Release and Debug 0 error and 0 warning on both; RTX 3500 Ada,
  13 launches in both lanes, and Apple M6 (MoltenVK, the lane without ray tracing), 11 launches: each exit 0, 0 `VUID-`, the
  layer proven. The glass at 0.6, standard / file, stays within the spread of one material on both (all lights 0.019 to 0.115
  and 0.009 to 0.133; a few pixels beyond 4 levels, as many between two captures of one material); ray-traced on Windows, with
  the block 0.032 to 0.121, without it 0.39 to 0.41. At 0.3 the two differ by the shadow alone (3.2), as decided. The six
  refusals each with its reason. ⚠️ A sun-alone pair falls near 0.01 or near 0.10 on both machines, inside one material too:
  never read one pair. Runs: [RTX 3500 Ada](../../rundb/2026-12-24-rtx-3500-ada-file-material-part-4-validation.md),
  [Apple M6](../../rundb/2026-12-24-apple-m6-file-material-part-4-validation.md).
- **`displace()`**: a crate lifted by 1.6 m against the same crate really placed there, 0.007 to 0.037 with all lights, 0.006 to
  0.019 under the sun alone, 0.007 to 0.013 the spot, at most 0.001 the bulb: the spread of one launch. Under the temporal
  anti-aliasing a shaking crate is reprojected in every capture; ⚠️ it leaves 1-2 px vertical lines on the ground just under the
  horizon, on Linux and Windows (corrected 2026-12-24, "no trail" was wrong: read on reduced pictures; item
  [`taa-lines-under-the-horizon`](../../todo/taa-lines-under-the-horizon.md)). An object 60 m out of view displaced back
  into it is drawn, a flat one too; with a `MaxDisplacement` too small it is culled. The collision box keeps the geometry's
  height (1.01 for 2.61 visible). Nine wrong definitions refused, and a mesh-shader surface. Live editing: a valid version taken,
  a broken one leaves the picture. 35 launches, parts 3 and 4 unchanged. Run:
  [RTX 3070 Ti](../../rundb/2026-12-24-rtx-3070-ti-file-material-displace.md).
- **`displace()` on macOS and Windows** (2026-12-24): validated, but for the lines above. Runs:
  [Apple M6](../../rundb/2026-12-24-apple-m6-file-material-displace-validation.md),
  [RTX 3500 Ada](../../rundb/2026-12-24-rtx-3500-ada-file-material-displace-validation.md).
- **`displace()` in the five cases never run before** (Linux, 2026-12-27): on a mesh blown by the wind, on one layer out of two, on a
  skinned mesh, on instances, in a render to texture and in a reflection probe, the object lifted by the function is the picture of the
  object really lifted, shadows included, and its motion vectors follow it. No defect, 0 `VUID-`. Run:
  [RTX 3070 Ti](../../rundb/2026-12-27-rtx-3070-ti-file-material-displace-wind-skin-instances.md).
- ⚠️ Not run for `displace()`: AMD; those five cases on Windows and macOS.
- ⚠️ Not run: AMD; a standard / file comparison of a blended FOLIAGE; two blended surfaces crossing;
  an instanced renderable with a world-space cutout (an instanced MESH reads right; an instanced sprite does not, § Known gaps);
  a live `setParameter()` followed in a traced reflection.

## Known gaps

- **A new version stops the picture for one long frame**: a text the driver has never compiled takes
  **0.40 s** (RTX 3070 Ti, Linux, idle), **0.6 to 0.75 s** (RTX 3500 Ada, Windows), **1.6 to 2.0 s** (Apple M6), its pipelines created one
  after the other. ⚠️ A known text takes 20 to 145 ms, the driver's own cache serves it: measure with a constant drawn at random. The probe is
  compiled aside, the real programs are not: they are made on the rendering thread, as for any object seen the first time
  (item [`logic-stalls-on-runtime-pipeline-compile`](../../todo/logic-stalls-on-runtime-pipeline-compile.md)). **Below** Unreal, which
  compiles them aside.
- Only the GLSL is read again, not the JSON: a new parameter or texture needs a new load.
- The programs of the previous versions stay in the caches until the end of the run.
- **Ray tracing**: a ray does not run `surface()`. A computed or animated pattern, a tiling or a scroll of the coordinates do not
  appear in a traced reflection or in the traced global illumination: the rays read the roles' textures at the mesh's own
  coordinates. **Below** Unreal and Unity, which evaluate the material at the hit. A broken (magenta) material still gives its
  declared roles to the rays.
- **A world-space cutout in a classic 2D shadow map** is not handled for the infinity view nor for a mesh-shading surface
  (`ShadowCasting::readsViewProjectionFromViewBlock()`): its program fails to compile there, the object casts no shadow in that map,
  and the log says so.
- A shadow map rendered once (`setShadowMapRenderedOnce()`) keeps the cutout of the frame it was rendered at: an animated cutout
  then has a still shadow, and so has an object a `displace()` moves with the time.
- **On an instanced sprite** (particles) a file material works since 2026-12-27, the world position and the shadow of a world-space
  cutout included (doc [57](57-blended-sprites-and-the-lighting.md)); the sprites of the stores still build their own material:
  only application code gives one a file material.
- A variant cannot make a cutout parent opaque again (no way to take a threshold away), nor blended.
- **A blended surface costs one pass per light and per object**, as every blended material of the engine: Unreal and Unity HDRP
  light a transparent surface in one pass. **Below** them as soon as many lights reach it. It is sorted by object, not by pixel
  (their default too), writes no motion vector (item
  [`particles-and-translucents-report-no-motion`](../../todo/particles-and-translucents-report-no-motion.md)) and has no
  refraction.
- **The rays do not see `displace()`**: the acceleration structures hold the geometry as it is in its buffers, as for the wind
  (owner, 2026-09-21). In the ray-traced lane the shadows, the reflections and the indirect light of a displaced object are
  those of its undisplaced shape. Unity HDRP is the same for a vertex animation of a Shader Graph; Unreal has a per-object
  option (*Evaluate World Position Offset in Ray Tracing*) that rebuilds the structure every frame: **below** Unreal there.
- **The physics, the picking and the tangent-space debug view do not see `displace()`** either. Only the visible volumes
  grow by `MaxDisplacement`: the automatic collision shape is fitted to the geometry (`Component::Visual::localBoundingBox()`; owner,
  2026-12-24, as Unreal and Unity).
- The bounds grow once, when the mesh finishes its load: a live edit of the `Displace` file that moves a vertex farther than
  `MaxDisplacement`, or a material given to the mesh afterwards, does not grow them.
- **A mesh-shading surface refuses `displace()`**: Unreal's Nanite takes a World Position Offset, **below** it there.
- `displace()` on a geometry without a vertex buffer or on what is drawn at infinity (a sky) is not in its shadow map: that depth program draws the geometry as it is.
- A variant cannot name another `Displace` file than its family's.
- An author's function with the name of a GLSL built-in (`max`, `mix`…) replaces it for the engine's code of that program too.
- Nothing lowers `HighQualityEnabled` today: the low-quality branch and the one without bindless textures were never run.
