## 12. Post-Processing Effects

### Available Effects

| Effect | File | Passes | Dependencies |
|--------|------|--------|-------------|
| **SSAO** | `Effects/Lighting/SSAO.hpp/cpp` | Multi-pass, half-res (its centre: the G-buffer texel of § 45) | Depth, Normals, MaterialProps |
| **SSR** | `Effects/Lighting/SSR.hpp/cpp` | 5-pass (Trace→Resolve→BlurH→BlurV→Composite) | Depth, Normals, HDR |
| **VeilingGlare** (ex-Bloom) | `Effects/Camera/VeilingGlare.hpp/cpp` | Multi-pass | HDR |
| **DepthOfField** | `Effects/Camera/DepthOfField.hpp/cpp` | 7-pass (Focus→Setup→DilateH/V→FarGather→NearGather→Composite) | Depth, MaterialProps, **camera-materialized** |
| **ToneMapping** | `Effects/Camera/ToneMapping.hpp/cpp`, `LuminanceHistogram.hpp/cpp` | Multi-pass (the metering: [topic 49](49-the-metering-of-the-auto-exposure.md)) | HDR, **camera-materialized** |
| **VolumetricLight** | `Effects/Atmosphere/VolumetricLight.hpp/cpp` | 2-pass (Occlusion+EMA ping-pong → RadialBlur); IGN-dithered march, jitter-compensated mask, `temporalAlpha` 0.2 (sub-pixel sources rasterize jitter-unstable — caution-points § dash train), whose history follows the camera; after `TemporalAA` since 2026-12-28 (§ 06) | Depth, HDR On a frame whose view is not clear of a sea that declares its water (`FrameContext::seaImmersion`) its mask also counts the sky seen THROUGH the sea's underside (the depth from before the translucent pass, Snell's window): [`44-watervolume`](44-watervolume-the-underwater-view.md) § 5 |

> [!CAUTION]
> **`VolumetricLight` is NOT a volumetric effect, and its settings keys are an OVERRIDE, not a
> default.** It is the screen-space radial-blur god ray (Mitchell, GPU Gems 3): the occlusion mask
> is a depth threshold at 0.9999 — "this pixel is sky" — and the second pass marches in SCREEN space
> toward the sun's projected position. `density` is a screen-space step multiplier, `decay` an ad-hoc
> geometric falloff, and `exposure` an arbitrary gain converting the light's **LUX** into the **nits**
> buffer. **There is no participating medium anywhere in it**: no scattering coefficient, no phase
> function, no height profile, and nothing shared with `AtmosphericFog`'s.
>
> ⚠️ Its keys (`Core/Graphics/PostProcessing/VolumetricLight/{Density,Decay,Exposure,SampleCount,TemporalAlpha}`)
> are read with `settings.get(key, m_parameters.x)` — **`get()`, not `getOrSetDefault()`, and the
> CURRENT parameter as the fallback**. This deliberately breaks the TAA/MotionBlur contract, where a
> setting overrides the constructor and registers itself in the file. Five demos pass deliberately
> tuned values (Citadel 1.2/0.97/0.12/96, Liminal 0.6/0.98/0.12/96, LightAndShadowDebug and
> BasicScenery 0.8/0.98/0.12/64) and an engine-wide default would **silently double their god rays**
> (exposure 0.12 against a 0.25 default); worse, `getOrSetDefault` would let whichever demo runs
> FIRST write its own values into a key the other seven then inherit. An absent key must change
> nothing.
>
> Verified: with no key the frame sits at 580 k differing pixels against a 634 k run-to-run noise
> floor — below it, so nothing moved; with `Exposure = 1.0` the sun-facing mean goes 188.4 → 240.5.
>
> **The keys exist to make this effect comparable at runtime**, because it had none at all while
> eight demos used it, and the world-space single-scattering pass meant to replace it needs an A/B
> that does not require a rebuild. Every one of these knobs becomes meaningless the day the medium
> is real.
| **AtmosphericFog** | `Effects/Atmosphere/AtmosphericFog.hpp/cpp` | 1-pass | Depth, HDR |
| **AerialPerspective** | `Effects/Atmosphere/AerialPerspective.hpp/cpp` | 1-pass, full-res (+ the sky's 32³ froxel volume, compute, `SkyAtmosphere::recordAerialPerspective()`) | Depth, HDR, MaterialProps (fog response), **the frame's submitted physical sky** (`Renderer::frameSkyAtmosphere()`) — **scene-driven: filed the first frame a `DynamicSkyResource` is submitted**; slot `AerialPerspective`, after the geometry and before `LocalMedia` / `Fog` (graphics doc 42) |
| **WaterVolume** | `Effects/Atmosphere/WaterVolume.hpp/cpp` | 1-pass, full-res, two pipeline variants (the surface at rest / the moving surface) | Depth, HDR, **the scene's sea when it declares its water** (`FrameContext::sea`, `FrameContext::seaImmersion`) — **scene-driven: filed the first frame the sea declares its water**; slot `WaterVolume`, after `Fog`; not executed on a `Clear` frame, the near plane standing clear of the water ([`44-watervolume`](44-watervolume-the-underwater-view.md)) |
| **VolumetricMedia** | `Effects/Atmosphere/VolumetricMedia.hpp/cpp` | FULL-res, plus a reduced pass for the near flames (doc 49); shader variants: with / without cascades, with / without a flame | Depth, HDR, **the scene's `MediumVolumeSet`** (clouds and flames), bindless (3D shapes + irradiance cubemap), the flames' noise and ramps, CSM when present — **scene-driven: never added by an application** |
| **RTR** | `Effects/Lighting/RTR.hpp/cpp` | 4-pass (Trace→BlurH→BlurV→Composite) | Depth, Normals, RT (TLAS+SSBOs) |
| **RTGI** | `Effects/Lighting/RTGI.hpp/cpp` | SVGF chain (Trace→Temporal→Moments→NormalHistory→À-trous×N→Apply); all post-trace passes live in the owned `GIDenoiser` | Depth, Normals, MaterialProps, Albedo, Velocity, RT (TLAS+SSBOs) |
| **RTAO** | `Effects/Lighting/RTAO.hpp/cpp` | Multi-pass | Depth, Normals, RT (TLAS+SSBOs) |
| **SSGI** | `Effects/Lighting/SSGI.hpp/cpp` | SkyVisibility (GTAO horizon search) → SVGF chain (Trace→GIDenoiser, same shape as RTGI) | Depth, Normals, MaterialProps, Albedo, Velocity, HDR, **bindless irradiance cubemap** |
| **RTContactShadows** | `Effects/Lighting/RTContactShadows.hpp/cpp` | Multi-pass, HALF-res | Depth, Normals (READ since Sep 2026 — the ray origin's normal offset), MaterialProps, LightSet, RT (TLAS+SSBOs) |
| **SSContactShadows** | `Effects/Lighting/SSContactShadows.hpp/cpp` | Multi-pass, FULL-res | Depth, Normals, MaterialProps (combine only), LightSet |
| **LensFlare** | `Effects/Camera/LensFlare.hpp/cpp` | 2 passes, half res (source + ghosts) | Depth (the sun probe), HDR; the main directional light is OPTIONAL (it is the injected sun) |
| **VolumetricScattering** | `Effects/Atmosphere/VolumetricScattering.hpp/cpp` | 1-pass (one output target): the world-space single scattering through the scene's participating medium, the physical sibling of AtmosphericFog | Depth, HDR, MaterialProps, LightSet |
| **StarField** | `Effects/Atmosphere/StarField.hpp/cpp` | 1-pass: the stars of a physical sky's catalogue drawn as points on the sky pixels (graphics doc 42 § The stars) | Depth, HDR |
| **LightGlints** | `Effects/Lighting/LightGlints.hpp/cpp` | 1-pass: the visible source of the point and spot lights that declare one (graphics doc 43) | Depth, HDR |
| **TAA** | `Effects/Resolve/TAA.hpp/cpp` | 1-pass HDR resolve, before DepthOfField / ToneMapping (topic 06 of this directory) | HDR, Depth, Velocity, **projection jitter** |

The table above lists the effects that own render targets (the multi-pass family). The DIRECT effects
(`Graphics::DirectPostProcessEffect`) own none: each one generates GLSL injected into the FINAL post-process
fragment shader — zero extra pass, zero target, unless one re-reads the image after others
([topic 47](47-direct-effects-live-values-and-passes.md)) or is written in a file ([topic 48](48-effects-written-in-a-file.md)). The final pass runs after the chain above, so behind a
`ToneMapping` they work on display-referred values (the `Resolve` ones are written for that):

| Directory | Effects |
|---|---|
| `Effects/Resolve/` | `FXAA` (3.11 Quality 12), `Sharpen` (CAS-style), `FXAASharpen` (both in one) |
| `Effects/Style/` | `BlackAndWhite`, `ChromaBleeding`, `ChromaticAberration`, `ColorGrading`, `CRTPhosphor`, `Dithering`, `DustAndHair`, `FilmGrain`, `Flicker`, `FrameMasking`, `PhosphorBloom`, `Pixelation`, `Retro`, `Scanlines`, `SignalGhosting`, `VerticalJitter`, `VHSAberration`, `Vignetting` |

(`Effects/Shared/` holds GLSL fragments shared by the effects, not effects. `FogEnvironment`, listed here until
2026-11-27, no longer exists: `AtmosphericFog` and `VolumetricScattering` are the fog of today.)

The quality keys an effect reads with `getOrSetDefault()` are BOUNDED (triad 7f, owner ruling 2026-10-01): outside
its range a value warns and takes the default (`Settings::getOrSetDefaultInRange()`, the ranges beside the
defaults in `SettingKeys.hpp`): `TemporalAA/Alpha` (0, 1], `TemporalAA/VarianceGamma` (0, 10], `TemporalAA/LargeChangeThreshold` (0, 1] (1 = off),
`MotionBlur/SampleCount` [1, 128], `MotionBlur/SoftDepthExtent` (0, 10], `Clouds/StepCount` [1, 512], `Combustion/StepCount` [1, 512],
`Clouds/LightStepCount` [1, 64], `DepthOfField/SampleCount` [1, 256], `DepthOfField/MaxRadius` [1, 128] px,
`DepthOfField/AutoFocusSpeed` (0, 100]. Triad 7g bounded the lighting effects' counts and sizes the same way (the list:
engine caution-points § "A number read from the settings file is a trust boundary"), and `VolumetricLight/SampleCount`
[1, 256] through `Settings::getInRange()`, which keeps the demo's value (its keys are overrides).
