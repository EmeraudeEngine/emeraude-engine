## Effects written in a GLSL file (2026-12-23)

A direct effect without a C++ class: a JSON file names a GLSL file and declares its parameters. Lot 3 of
[`saphir-v2-proposal.md`](../../../saphir-v2-proposal.md). How a pass is made: [topic 47](47-direct-effects-live-values-and-passes.md);
the GLSL files, their includes and their reading again: [saphir doc 28](../../saphir/28-shader-sources-as-files.md).
Reference: Unreal's post-process materials, Unity's Fullscreen Shader Graph.

| Class | Role |
|---|---|
| `ShaderEffectResource` | The JSON file (store `ShaderEffects`, container `ShaderEffects`): the source, the parameters and their defaults. Shared |
| `ShaderEffect` | What a camera or a stack lists: a resource, and its own values |
| `ShaderValue`, `ShaderParameter`, `ShaderParameterList` | A typed value; a declared parameter and its place in the block; the list, shared with the [materials](../46-materials-written-in-a-file.md) |

Owner decisions (2026-12-23): one full-screen pass per file effect, never merged; the parameters in a JSON resource; the depth and
the normals on request, at the final point; two families under `DirectPostProcessEffect`.

### Writing one

`data-stores/ShaderEffects/Bitmap.json`, then `data-stores/Shaders/Effects/Bitmap.glsl`:

```json
{
	"Source": "Effects/Bitmap",
	"Requires": ["Depth", "Normals"],
	"Parameters": { "Brightness": { "Type": "Float", "Value": 0.0, "Min": -1.0, "Max": 1.0 } }
}
```

```glsl
void effect (in EffectInput i, inout vec4 color)
{
	color.rgb += uBrightness;
}
```

```cpp
auto effect = std::make_shared< ShaderEffect >(resources.container< ShaderEffectResource >()->getResource("Bitmap"));
effect->setParameter("Brightness", 0.1F);
camera->addLensEffect(effect);
```

| In the GLSL | |
|---|---|
| `color` | The pixel the effects before this one left, in display codes; what `effect()` leaves is written |
| `i.uv`, `i.resolution`, `i.time` | The pixel (0 to 1), the image in pixels, the seconds |
| `emSceneColor(uv)` | The image at the entry of the pass, anywhere |
| `emSceneDepth(uv)`, `emRawDepth(uv)`, `emIsSky(uv)`, and the `emView…` helpers of `ViewReconstructionGLSL` | With `"Requires": ["Depth"]`: metres along the view axis, the buffer's value (⚠️ [reversed](../60-the-reversed-depth-of-the-views.md) since 2026-12-27: 1 at the near plane, 0 at the far one), nothing drawn there |
| `emSceneNormal(uv)` | With `"Requires": ["Normals"]`: view space, the camera looks down -Z; `vec3(0)` where there is none |
| `uName` | The parameter `Name` |

- **Types**: `Float`, `Integer`, `Boolean`, `Vector2`, `Vector3`, `Vector4`, `Color` (four display codes). 32 parameters at most.
- **A name** begins with an upper case letter, then letters and digits: with the `u` before it, `int` would read `uint`.
- `Min` and `Max` hold for each component. A default out of them refuses the file; a value set out of them is brought back.
- `Requires` makes the scene produce these images; a change of what the camera's effects need makes the scene target again.
  ⚠️ They carry the jitter of the temporal anti-aliasing while the colour no longer does: a thin line drawn from them can shimmer.
- The text is read as a material's (topic 46): `layout` is refused with its file and line, and a macro ends with the text, so an
  author's `#define` never reaches the engine's GLSL below it (2026-12-24).
- The JSON file is read once. The GLSL file can be edited while it is drawn, with `Core/Graphics/Shader/EnableHotReload` or
  `reloadShaderSources()`.

### How it works

- **Its own pass, always** (`PostProcessor::captureDirectEffects()`): a broken file removes only itself. Merged effects after it
  start another pass. 32 effects at most for the two families together.
- **Values** go to the region of the pass in the effects' uniform buffer (std140, laid out by the resource): no compilation.
- **Compilation**: `buildShaderEffect()` gives a new version to the thread pool, which turns GLSL into SPIR-V modules
  (`Generator::Abstract::compileShaders()`); the shader manager keeps them, and the render thread has only the pipeline left to
  create. The job holds no render pass nor render target, which the render thread may retire. `m_shaderEffectBuilds` owns the
  jobs and waits for them in `onTerminate()`.
- **The version drawn** is the last one that compiled (`runningSource()`). An effect is not drawn before its first one. A
  refused version is traced once, with the author's file and line, and never tried again.
- **Program key**: the hash of the source with its includes, of the parameters' declaration, and what is required.

⚠️ The sets of the passes after the first keep the depth and the normals bound even for an effect that reads neither.
`configure()` retires them with the previous grab pass: without that, its images were destroyed while in use
(`VUID-vkDestroyImage-image-01000`, found by the control below).

### Cost

RTX 3070 Ti, Release, 1280 × 720, no validation layer, 4 readings each, `DirectEffects` + `FinalComposite` of `sprite`:
nothing 0.039 ms, the 1-bit effect as a merged C++ class 0.041, as a file 0.053 (a scene with a display effect: one more pass).

### Verified

Linux, RTX 3070 Ti, the layer loaded, 0 `VUID-`, a control demo of 26 cases on `sprite`: eleven parameters of the seven types read
back exactly by the shader; values set while the file loads; unknown name, wrong type, not a number refused; a value clamped;
depth, normals; merged and file effects in every order, eight passes; 33 effects (32 drawn, one error); 14 invalid JSON files, a
missing one and a null resource (not drawn, a reason each); a file edited while drawn: green, then an error (green stays), then blue.
projet-alpha's 1-bit style, rewritten as a file: in a pause, 44 to 57 pixels of 921 600 differ from the C++ class, against 10 to 24
between two captures of the same one. The file reads the working image, 10 bits per channel, where the class read the 16-bit float one.
ThreadSanitizer (llvmpipe, 30 s): 12 000 values set on a file effect while it is drawn, effects replaced, the edited file valid then
refused three times: 0 report. macOS (Apple M6, MoltenVK 1.4.2), engine
b0beb990: the same cases and the application's own 1-bit style as expected, 0 `VUID-`; GPU time at 1280 × 720 (Release, 3 launches):
`FinalComposite` 0.020 ms without an effect, `DirectEffects` + `FinalComposite` about 0.033 ms with the style (only the sum is
reliable on a tile-based GPU). Windows (RTX 3500 Ada, driver 597.34), same engine: the same cases in 3 launches and the 1-bit style as
expected, 0 `VUID-`. Not verified: AMD.
