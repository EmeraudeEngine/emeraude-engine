# Materials written in a GLSL file (2026-12-24)

A lit material without a C++ class: a JSON file of the `Materials` store names a GLSL file whose `surface()` says what the surface
is. The engine keeps the lighting, the shadows received, the reflections and the G-buffer. Lot 4, part 1, of
[`saphir-v2-proposal.md`](../../saphir-v2-proposal.md); what remains: [the item](../../todo/saphir-surface-materials.md).
The same idea for the image: [topic 48 of the effects](13-12-post-processing-effects/48-effects-written-in-a-file.md).
Reference: Unreal's *Custom* node and material instances, Unity's *Custom Function* node.

| Class | Role |
|---|---|
| `Material::ShaderResource` | The JSON file, class id `MaterialShaderResource`, container `ShaderMaterials` |
| `ShaderParameterList`, `ShaderParameter`, `ShaderValue` | The declared values and their std140 block, shared with the effects |
| `Material::getStoreMaterial()` | THE choice of a material's class by a mesh, a ground, a terrain, a scene or a console command |
| `Material::EnvironmentReflection` | The reflection of the environment, shared with `StandardResource` |

Owner decisions: the item. Opaque only in this part.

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
definition with the type `"Shader"`. The console commands `setGround()` and `createScene()` find the class from the file.

A **variant** gives only the values that change: `{ "Parent": "WetRock", "Parameters": { "Wetness": 0.9 } }`. A name the first
ancestor does not declare is refused; 8 parents at most. ⚠️ The files are merged at the load: a live change of the parent does not
reach its variants, **below** Unreal's material instances.

| `Surface` | Default | |
|---|---|---|
| `albedo`, `emissive` | 0.5, 0 | Linear; the emission in nits |
| `normal` | (0, 0, 1) | Tangent space, +Y up. Read only with `"Requires": ["TangentSpace"]` |
| `roughness`, `metalness`, `ambientOcclusion` | 0.5, 0, 1 | Brought back to [0, 1] |
| `opacity` | 1 | Not read yet (part 3) |

| `Requires` | In the GLSL |
|---|---|
| `UV`, `UV1` | `i.uv`, `i.uv1` |
| `WorldPosition`, `WorldNormal`, `ViewDirection` | `i.worldPosition` (metres), `i.worldNormal` (of the geometry), `i.viewDirection` (toward the eye) |
| `VertexColor` | `i.vertexColor` |
| `TangentSpace` | `s.normal` counts |

- An input that is not required does not exist: the GLSL is refused. A geometry without a required attribute is refused, and the
  message names it.
- **Values**: the types of the effects (`Float`, `Integer`, `Boolean`, `Vector2` to `Vector4`, `Color`). A `Color` is given as
  written: linear here, as `StandardResource` reads its own. 32 values, 12 textures at most.
- **Textures**: `Texture2D`, with `ColorSpace` (`sRGB` or `Linear`, the default), and `NormalMap`, read with `emNormalMap(map, uv)` or
  `emNormalMap(map, uv, strength)`: it stores two channels, a plain `texture()` gives a wrong Z.
- `setParameter()` changes a value for everything drawn with the material, at the next frame, without a compilation.
- `"PhysicalMaterial"` is read as for `StandardResource`.

## How it works

- **The environment is always reflected** (`useEnvironmentCubemap()`), as in Unreal and Unity; a `StandardResource` asks for it with
  `"Reflection": {"Type": "Automatic"}`. IOR 1.5: F0 = 0.04 for a dielectric.
- **Deferred lights**: always eligible (opaque, no advanced lobe): `surface()` runs once for them ([topic 38](38-deferred-punctual-lights.md)).
- **Program identity**: `Interface::codegenIdentity()`, the hash of the author's text with its includes and of all the declarations, is
  part of the three program keys. The layout alone is not enough: it only tells the size of the block and the number of textures.
  Two variants have the same identity and share one program. ⚠️ A new class of material whose GLSL is not entirely told by its layout
  and its flags MUST override it.

## Editing the file while the material is drawn

With `Core/Graphics/Shader/EnableHotReload`, or on demand with `Core.RendererService.reloadShaderSources()`
([saphir topic 28](../saphir/28-shader-sources-as-files.md)). Unreal and Unity do the same, and show an error the same way.

| The file | What is drawn |
|---|---|
| does not compile at the load, or an include is missing | magenta, at any exposure, until the file is corrected |
| is saved with a valid text | the new version, about 0.7 s after the save (0.5 s of it is the watcher's period) |
| is saved with an error | the last valid version; the message gives the author's file and line, once for all the variants |

- **The probe** (`ShaderResource::probeGLSL()`): the author's text and the material's declarations, alone in a small fragment
  shader. It tells whether a version compiles without touching the programs in use. At the load it runs on the loader thread;
  afterwards on the thread pool (`Material::ShaderReloader`, owned by the renderer).
- **A version is taken between two frames**, on the rendering thread: a frame draws one version. `ShaderReloader::generation()`
  then changes, and every instance prepares again (`isReadyToRender()`, `isReadyToCastShadows()`, the refusals). Only the programs
  of the edited material are new: the others are found in the caches.
- ⚠️ **Reserved names**: the author's text shares one program with the engine's. What starts with `em`, `sv`, `ub`, `ltc` or `gl_`
  belongs to the engine. Its generic functions got the `em` prefix for that reason (`emFresnelSchlick()`, `emRandom()`…): an author
  can name their own `random()`. The engine's names without a prefix (`View`, `PointLight`, `LightBlock`…, `EngineNames` in
  `ShaderResource.cpp`) are declared in the probe, which refuses them at once. **A new global name in the lighting code gets the
  `em` prefix, or a place in that list**: otherwise a text the probe accepts leaves its object undrawn.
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
- ⚠️ Not seen yet: AMD; the live editing on Windows and macOS.

## Known gaps

- **A new version stops the picture for one long frame**: 55 to 65 ms for two materials (idle machine, validation on). The probe is
  compiled aside, the real programs are not: they are made on the rendering thread, as for any object seen the first time
  (item [`logic-stalls-on-runtime-pipeline-compile`](../../todo/logic-stalls-on-runtime-pipeline-compile.md)). **Below** Unreal, which
  compiles them aside.
- Only the GLSL is read again, not the JSON: a new parameter or texture needs a new load.
- The programs of the previous versions stay in the caches until the end of the run.
- **Ray tracing**: a traced reflection sees the default grey dielectric (part 3).
- A material that needs the time, a cutout or a transparency: part 3.
- Nothing lowers `HighQualityEnabled` today: the low-quality branch and the one without bindless textures were never run.
