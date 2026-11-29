## LightSet & Background-Derived Lighting (Jul 2026)

**The "static lighting" mode was REMOVED** (`Saphir::StaticLighting`, `enableAsStaticLighting()`,
`isUsingStaticLighting()`, the `SimplePass` remap and its program-cache-key bit). It was a
performance shortcut (one forward pass with a single light baked as GLSL literals) predating the
photometric migration; owner decision: more trouble than it was worth. `RenderPassType::SimplePass`
is now strictly UNLIT (light set disabled or instance lighting disabled). The `LightSet` is a pure
aggregator: lights + photometric ambient (`setAmbientLightColor()` — a CHROMATICITY since 2026-09-25, scaled to unit
luminance before it reaches the GPU, `ambientEmissionChromaticity()` — + `setAmbientLightIntensity()` in LUX, the
delivered illuminance whatever the hue; `Graphics/AGENTS.md` § *A light colour is a CHROMATICITY*).

⚠️⚠️ **A DISABLED light set lights NOTHING** — not an ambient-only mode. `LightSet::initialize()` returns early (no
light is created on the hardware) and the render lists file every instance as unlit
(`isLighted = lightSet().isEnabled() && instance->isLightingEnabled()`), so a `Lighting::Lit` Visual draws its raw
albedo. Installing a background does not enable it; `LightSet::enable()` (or `applyBackgroundLighting()`) must run
BEFORE the scene is enabled. Since 2026-09-25 `initialize()` WARNS when lights were added to a disabled set
(`… yet N light(s) were added to it: they will light nothing !`) — it used to be one Info line, and a demo's three
fire lights were dead for an unknown time.

**A light that cannot be created is refused ALONE (owner, 2026-10-28).** A light needs a seat in its type's
`SharedUniformBuffer` (`Graphics/SharedUniformBuffer.hpp`, at most `MaxBankCount` banks: 256 since 2026-10-28, i.e.
28 928 spot lights). `add()` after the initialization always refused a light without a seat alone (logged, not in the
set). `initialize()` did NOT: one light without a seat among those added before it failed the WHOLE scene ("Unable to
initialize the light set" → "Unable to activate the scene") — `city` at side 128 (5800 street lamps + 1708 traffic
signals = 7508 spot lights, against 7232 seats at 64 banks) did not load at all. Now both paths agree:
`LightSet::createOnHardware(scene, refused)` (the locked part of `initialize()`) takes a light that fails out of its set
and of `m_lights`, says it (one error per light, one warning with the count per type), notifies its `…LightRemoved`
AFTER the lock, and the scene goes on; a refused main directional light hands the role to another one. Only a buffer
that cannot be created fails the initialization. A refused light keeps no reference to the buffer
(`AbstractLightEmitter::addToSharedUniformBuffer()` resets it). Proven by fault injection (`MaxBankCount` forced back to
64, `city 128,1,12,0` at night, validation layer): the scene loads, "276 spot light(s) refused by the light set of
scene 'city'", 7232 eligible lights, 0 VUID, exit 0.

**Light lifetime across the two threads (2026-09-03).** The light-set mutex guards the
CONTAINERS, nothing else. The render thread (`renderLightedSelection()`) takes it ONCE per call to
SNAPSHOT the three light lists, then records with the copies; the logic thread
(`updateCSMCascades()`) takes it once per tick to copy the CSM lights, then refits the cascades
outside it. ⚠️⚠️ It used to be taken **per render batch**, around the ambient and every light pass
— held while command buffers were recorded (most of the frame with the validation layers on) —
while the logic thread took the same mutex every tick: measured as one futex block per tick of the
logic thread on `game-logic`. **Never hold a shared mutex while recording.** Two consequences the
snapshot forces, both of which crashed the first attempt (`pure virtual method called` on the
render thread the moment a barrel exploded):

- **A light can outlive its entity on the render thread.** `Node::destroyTree()` →
  `clearComponents()` → `LightSet::remove()` runs on the logic thread while a frame still holds the
  snapshot; the node is then destroyed and the component's `m_parentEntity` dangles. Hence
  `AbstractLightEmitter::touch(sphere, readStateIndex)`: the render-thread culling reads position
  AND radius from the **published block** of the latched slot (`publishedBlock()`), never from the
  parent entity. **No render-thread code may reach a light's parent entity.**
- **A light's ENABLED state is published too** (`AbstractLightEmitter::publishedEnabled(readStateIndex)`, filled with
  the block; 2026-11-03, owner decision). Every render-side selection reads it, never the live `isEnabled()`: the
  frame's light lists (`Scene::renderLightedSelection()`), `LightSet::isDeferredPunctualLight()` and
  `DeferredLightResolve::prepare()`, the RT light SSBO's walk (`LightSet::updateVideoMemory()`), `LightGlints`.
  `enable()` / `toggle()` bump the logic generation BOTH ways (switching off republishes). The linked emissive
  material (`linkEmissiveMaterial()`) follows at the publication (`publishStateForRendering()`), not at `enable()` /
  `setIntensity()`: the bulb steps with its light (a material has no slot: its flush may still land one frame early,
  while the slot is being filled). **Why:** `setTimeOfDay` → `CelestialClock::apply()` → `enable(false)` on the main
  thread switched the sun off on the very next frame, while the sky, its IBL and the temporal-discontinuity epoch
  followed with the next slot — one UNMARKED frame of a day sky over a sunless land (Linux `city`: land 238 against
  251), which TAA blended at its stationary rate (graphics doc 13-12 § 43). Still live on the render thread, known: the
  shadow map's suspension (`syncShadowMapRendering()`: at worst one frame shows its last content). The sun's
  cascade matrices as three effects read them were fixed on 2026-11-28 (below, § the cascades an effect marches).
- **The MAIN directional light is published per render state slot** (2026-11-28, owner decision: a record of the
  light set, not the light's own accessors). `LightSet::publishStateForRendering(writeStateIndex)` — called by
  `Scene::publishStateForRendering()` AFTER the entities, on the logic thread — writes a
  `LightSet::PublishedMainLight`: the light itself (a `shared_ptr< const DirectionalLight >`, held so a frame
  outlives its removal; for what does not change with the frame: its shadow map, its cascade count), `enabled`,
  `direction`, `chromaticity`, `intensity` (lux), taken from the light's OWN publication of that slot
  (`publishedEmission()`, `publishedEnabled()`). The render thread reads `publishedMainLight(readStateIndex)`.
  - **Every effect that needs "the sun" reads that record**, with `frameView.readStateIndex()`: VolumetricClouds,
    VolumetricLight, VolumetricScattering, AtmosphericFog, LensFlare, WaterVolume (the entering light, the shafts'
    admission and their binding), SSContactShadows, RTContactShadows, and `Scene::recordCloudShadowMap()`. The
    chain's gate reads the same record: `PostProcessStack::FrameCapabilities::mainLight`, filled by the renderer
    (the selection) and by the post-processor (the recording) — an effect admitted for a frame finds its light in
    that frame.
  - `LightSet::mainDirectionalLight()` is the LIVE light, for the logic thread only (it takes the set's lock now;
    `m_mainDirectionalLight` is guarded by it). Never call it while recording a frame.
  - **Why:** until then those nine sites asked the live light. Which light was the main one, whether it was on, its
    direction and its illuminance could land one frame before the rest of the frame, and the reads raced the logic
    thread: ThreadSanitizer, macOS, `city`, 2026-11-27 — the render thread in `DirectionalLight::direction()` from
    `SSContactShadows::recordPreDenoisePasses()`, the logic thread in `DirectionalLight::setDirection()` from
    `DirectionalLight::move()` (the celestial clock's pivot), 2 reports in one launch of two.
  - **Verified** (Linux, RTX 3070 Ti, Release, the validation layer loaded, 2026-11-28): every one of the eight
    effects running — `water-world`, `city`, `light-and-shadow-debug`, `citadel`, `sky-lab`, `forest` on the
    ray-traced lane, `city` and `light-and-shadow-debug` on the screen-space lane, `light-and-shadow-debug` with
    `select("Fog", "AtmosphericFogEffect")` — 0 `VUID-`, the pictures as before (looked at). `water-world` with its
    dynamic sky, TAA off, `temporalCapture(40, 5, "…setTimeOfDay(…, 0.95)")` from noon, three jumps: the sky and
    the sea flat (116-117 / 51 of 255) up to the last day frame, then the night with its mark on the same frame
    (#8, #8, #6) — no frame between the two. ThreadSanitizer (Debug, lavapipe): `city` twice and
    `light-and-shadow-debug` once, 0 report.
    The sun IN VIEW (the default poses do not show it — Windows-PA's remark): `water-world` with its dynamic sky at
    noon, the camera turned to the clock's sun direction (`CelestialClock.getState`, `sun.direction`): the disc, its
    glow, the lens flare's ring centred on it and the glitter on the sea under it, 0 `VUID-`.
    Windows (engine e3cd8386, RTX 3500 Ada, MSVC 19.44 `/W4 /WX`, 2026-11-28): Release and Debug without a warning
    (the designated initializers, the ternary between the record and an empty one); `city`, `light-and-shadow-debug`,
    `citadel`, `water-world`, `forest` and the fog selected from the console: 0 `VUID-`, the scenes as before; no
    pose with the sun in view there.
    macOS (engine e3cd8386, Apple M6, MoltenVK, Apple clang 21, 2026-11-28): Release, Debug and the ThreadSanitizer
    tree without a warning (`LightSet.cpp` under `-Wthread-safety`); `city`, `light-and-shadow-debug`, `citadel`,
    `water-world`, `forest`: 0 `VUID-`; the day → night jump: sky / sea 114.1 / 41.1 flat up to frame #5, the night
    WITH its mark at #6, no frame between. ThreadSanitizer: `city` twice, 0 report — the binary of before
    (f34cae89) gave 3 + 3 there, all `DirectionalLight::direction()` read by `SSContactShadows` against
    `setDirection()`; `light-and-shadow-debug`: 0 report naming the main light, 1 naming the cascades (next entry).
    ⚠️ The binary of before was not measured for the jump (Linux has no pending frame to show a leading one), and
    the race was never reported on Linux: the proof of its absence is macOS's.
  - ⚠️ `shadowBias()`, `usesCSM()`, `cascadeCount()` and the shadow map pointer are still asked of the light
    object held by the record: settings made at construction or from the main thread, not frame state.
- **The cascades an effect marches are the FRAME's** (2026-11-28). `VolumetricClouds`, `VolumetricScattering` and
  `WaterVolume` (the shafts) copy the sun's cascade matrices and split distances into their own block while a frame
  is recorded; they asked `ViewMatricesCascadedUBO::cascadeViewProjectionMatrix(cascade)` and
  `splitDistance(cascade)`, which answer the LOGIC state the logic thread refits every tick
  (`DirectionalLight::updateCascades()`). They now ask `cascadeViewProjectionMatrix(readStateIndex, cascade)` (new)
  and `splitDistance(readStateIndex, cascade)` with `frameView.readStateIndex()`: the matrices the frame's shadow
  map was rendered with and its lit shaders sample with (the light's own block was already published per slot,
  `AbstractLightEmitter::m_publishedBlocks`). The two accessors without a slot are LOGIC THREAD only (their one
  caller left: `DirectionalLight::updateCascades()`).
  - Proof of the defect (Linux, Release, RTX 3070 Ti, `light-and-shadow-debug`, a temporary counter in the
    scattering comparing the live matrix of cascade 0 with the published one of the frame): the camera at rest
    0 of 3000 frames; the camera on an orbit (1216 `setPosition` in 25 s) 215 of about 4500 frames marched with
    cascades that were not the frame's. ThreadSanitizer on macOS (engine e3cd8386, before the fix): the write in
    `computeSplitDistances()` (logic thread) against the read in `splitDistance()` from
    `VolumetricScattering::execute()` (render thread). ⚠️ Linux's ThreadSanitizer run (lavapipe, a few dozen frames
    in 45 s) never reported it on the binary of before, although a trace proved the block was executed: a zero
    there is not a proof of absence.
  - After the fix (Linux, 2026-11-28): `light-and-shadow-debug` on an orbit, `forest` (the clouds), `water-world`
    with the camera under the sea (the shafts) and above it: 0 `VUID-`, the pictures as before. ThreadSanitizer
    (lavapipe): `light-and-shadow-debug` and `forest`, 0 report.
  - ⚠️ No difference was measured on a PICTURE: the cascades are fitted to the camera, one tick apart they differ
    by one tick of camera motion.
  - ⚠️ `light-and-shadow-debug` is the only builtin demo of the downstream testbed that runs the scattering;
    `forest` runs the clouds over cascades; the water shafts need the camera under the sea of `water-world`
    (its archipelago: cascades).
  - Windows (RTX 3500 Ada, MSVC 19.44 `/W4 /WX`), engine 34733b99, 2026-11-28: Release and Debug without a
    warning; `light-and-shadow-debug` (104 camera moves on a circle in 12 s), `forest` and `water-world` (above
    and under the sea): exit 0, 0 `VUID-`, the sun shadows sharp with no seam between cascades. The cloud shadows
    of `forest` and the shafts under the sea were not picked out by eye from the poses used, and that machine had
    no earlier picture of them to compare.
  - macOS (Apple M6, MoltenVK, Apple clang with `-Wthread-safety -Wdocumentation -Wshadow-all -Werror`), engine
    34733b99, 2026-11-28: Release, Debug and the ThreadSanitizer tree without a warning; the three demos exit 0,
    0 `VUID-`. **ThreadSanitizer, `light-and-shadow-debug`, the very run that gave the cascade report on
    e3cd8386: 0 report**; with the camera driven on a circle (108 poses) and in `forest` (72 poses): no report
    naming `splitDistance`, `computeSplitDistances`, `updateCascades` or `cascadeViewProjectionMatrix`. ⚠️ Those
    two driven runs gave 16 and 7 reports of ANOTHER race, raised by the driving itself: the downstream testbed's
    console commands that place and aim its player write the player's nodes on the main thread while the logic
    thread publishes them (item `console-camera-burst-tears-a-frame`). A TSan run that moves the camera through
    those commands is not clean until that item is closed.
- **A traced light entry carries the light's COLOUR PROJECTION** (2026-11-22, owner decision: "the pattern in the traced
  effects"). `LightSet::GPULightData` is nine vec4 (144 bytes, asserted): the four of before, then the projection —
  its kind (`NoProjection`, `PictureProjection`, `CubemapProjection`, in the fourth vec4's last slot), the bindless
  index of the texture and the boost, and the light's matrix (world → projection coordinates). They are copied from
  the published block: for a SPOT the very matrix, index and boost the raster light pass reads; for a POINT light its
  cubemap. RTR, RTGI and the irradiance probes read the list through ONE GLSL chunk,
  `Graphics/Effects/Shared/TracedLightGLSL.hpp`: `EmTracedLightStride` (9) and
  `emTracedLightProjection(base, litPosition, lightToPoint)`, the raster's `projectionColor` term for term (the base
  mip level: a ray has no screen derivative). ⚠️ The structure and the chunk stay in lockstep. **Why:** the traced
  lanes shaded their hit points with a projected light's FULL cone. A headlight whose dipped-beam pattern lets 2.4 %
  of its cone through (14 000 cd at its peak, 744 lm, where the full cone would be 31 400 lm) lit the reflections 42
  times too much: on a downstream testbed's car at night, the bonnet's reflection read 50.95 / 255 with the beam and
  1.20 with the Reflections slot off, against 9.72 without the beam — the reflections alone, RTR's hit shading. With
  the projection carried: 18.68 with the beam, 13.98 without, in one launch (Linux, RTX 3070 Ti, RT lane, a pinned
  exposure, validation on, 0 VUID). The traced zones of the GPU profiler do not move beyond 0.05 ms on one pair of
  launches at 1280×720 (RTR trace 0.50 → 0.54 ms, RTGI trace 1.24 → 1.31, the probes 0.61 → 0.64). **Not carried**: a
  directional light's projection (its matrix depends on the block layout, and a cascaded light does not project in
  the raster either) and a point light's ANIMATED cubemap (the traced lanes do not bind the cubemap arrays): those
  entries say `NoProjection` and keep the light's full emission, as before.
  Three OS (engine `060cb003`): Windows (RTX 3500 Ada, MSVC Release and Debug 0 warning, the RT lane, validation on,
  0 VUID) reads the bonnet 11.4 with the beams, 9.1 without, 1.2 with the Reflections slot off; macOS (Apple M6,
  AppleClang Release and Debug 0 warning, the template guard included) has no RT lane: a build check there, 0 VUID.
- **The RT light SSBO is one buffer PER FRAME IN FLIGHT, filled from the PUBLISHED state** (2026-11-11, owner decision;
  `LightSet::RTLightBuffer(frameIndex)`, bound by `RayTracing::bindFrame()` for the frame being rendered like
  the three `SceneMetaData` SSBOs beside it). `LightSet::updateVideoMemory()` writes only the recorded frame's buffer,
  from each light's `publishedBlock(readStateIndex)` (point and spot: position, radius, colour, intensity, the spot's
  forward axis and cone cosines — the offsets `DeferredLightResolve::prepare()` decodes) and, for a directional light,
  `DirectionalLight::publishedEmission(readStateIndex)` (chromaticity, `resolveDirection()`'s direction, intensity,
  copied from the CLASSIC buffer at each publication: a CSM block carries the emission only while
  `updateCascades()` refits it, i.e. for a shadow-casting light). **Why:** the single host-mapped buffer was rewritten
  every frame while RTGI, RTR and the probes of the submitted frames still traced it, and it read the LIVE
  coordinates, colour and intensity on the render thread (a data race with the logic thread). Measured on Linux
  (RTX 3070 Ti, `basic-scenery`, the flying point lights, a temporary probe comparing the two per frame): the former
  live entry sat up to **26.17 world units** from the published position the raster shaded with, the same frame
  (two 120-frame windows: 20.22, 26.17); with static lights the two were bit-identical (`light-and-shadow-debug
  --demo-options 1,0`: a CSM sun, a point, a spot; `labyrinth`: 548 spots; `basic-scenery`: 13 points, a sun), which
  proves the published decode. 0 VUID, 0 `[Error]` in the three, validation on. Three OSes (engine 70cd0936):
  macOS-PA (Apple M6, AppleClang 391/391, 0 warning; raster only, no RT lane) `basic-scenery` and
  `light-and-shadow-debug --demo-options 1,0`; Windows-PA (MSVC 14.44 Release and Debug 389/389, 0 warning) on the
  RTX 3500 Ada, lane RayTracing, `basic-scenery`, `light-and-shadow-debug --demo-options 1,0` and `labyrinth`, and on
  the Intel RaptorLake-S iGPU (ScreenSpace) `basic-scenery`: 0 VUID, 0 `[Error]`, exit 0 everywhere. ⚠️ The count of buffers is the
  frames in flight at `initialize()`; a frame index beyond it gets nullptr (an error trace, the RT stand-in bound),
  never another frame's buffer.
- **`LightSet::remove()` RETIRES, it does not destroy.** The light is erased from the sets and
  pushed to `m_retiredLights` stamped with the render frame counter; `destroyRetiredLights()`, called
  from `Scene::beginRenderFrame()` **behind the in-flight fence**, destroys the hardware of lights
  retired more than `framesInFlight()` frames ago, on the render thread. This also closed a defect
  older than the snapshot: `destroyFromHardware()` used to run synchronously on the LOGIC thread,
  resetting a shadow descriptor set and freeing a shared UBO element that frames in flight were
  still reading. `removeAllLights()` (scene teardown) drops the retired list with the others.

**Sky → LightSet bridge (OPT-IN)**: `Scene::applyBackgroundLighting(BackgroundLightingOptions)`
derives the scene lighting from the background photometric manifest — ambient = the ambient illuminance
in the hue of the average colour (a unit-luminance chromaticity since 2026-09-25), plus one `StaticEntity` + `DirectionalLight` per declared celestial body
(`Graphics::CelestialBody`; the entity sits at `direction × 1000`, the component default shines
along `-normalize(position)`). The first star becomes `mainDirectionalLight`. Options carry the
NON-photometric choices only: `applyAmbient`, `applyStars`, and the shadow policy as a
`DirectionalShadowOptions` sub-struct (`options.shadows`, since 2026-09-13 — the same type
`SceneDataConsumer::setDirectionalLightShadows()` takes for an asset's own directional lights;
call sites write `{.shadows = {.shadowMapResolution = 2048, .shadowCoverage = 500.0F}}`). Scene
JSON opt-in: `"ApplyLighting": true` in the `Background` block; console:
`setBackground(name, true)`.

⚠️ **A body declared IN the texture is masked out of the IBL bake (2026-09-13).**
`Scene::environmentStarMask()` picks the brightest star with `InTexture: true` and hands
`Graphics::Compute::IBLBaker::StarMask` (direction, cone half-angle = the body's angular diameter)
to `bakeEnvironment()`, which reads the sky at the rim of that cone instead of inside it, in both
the irradiance and the prefiltered chains; the visible skybox keeps the body. Why: the analytic
directional light derived from the manifest already carries that energy WITH shadows, and a bake
that kept it lit every surface a second time, unshadowed — on Kloppenheim 05 (the Sponza sky) the
in-texture sun is 80 % of the illuminance the whole sky pours on the ground. The mask is part of
the bake identity (`m_IBLBakedStarMask`): a manifest change re-bakes.
`applyStars = false` (Sponza: the asset's own `SUN` is the sun) still masks the body — the mask
follows the MANIFEST, not the stage, which is what makes the two paths consistent.
⚠️ **Since 2026-10-05 the SAME mask applies to the ray-traced lanes** that read the raw cubemap
(RTGI's and the irradiance probe volume's sky term, `Graphics/Effects/Shared/StarMaskGLSL.hpp`):
unmasked, a ray landing on the disc brought the sun back unshadowed — whole-frame probe flashes on
Sponza (`docs/caution-points.md` § The in-texture sun was counted twice by the ray-traced lanes).

⚠️⚠️ **FIXED 2026-09-25 — the store manifests' `Direction` vectors were Y-DOWN legacy** (found
2026-09-13): 13 manifests declared a negative Y where the doc says "toward the body, UP = +Y"; the
derived entity sat BELOW the ground and the star shone UPWARD (measured on `basic-scenery
--demo-options sky=clouds`: 50 klux sun, no ground shadow at all), and the mask of the IBL bake followed the
same wrong direction — a hole in empty sky while the painted body stayed in. Every body was measured
in its picture (`tools/sky-manifest.py --locate`), see `src/Graphics/AGENTS.md` § Background
photometric contract. ⚠️ A demo with `applyStars = false` (`terrain`, `sponza`, `relief`) still
depends on that direction: the mask is where its own sun stops being doubled by the painted one.

⚠️ **Threading contract (rewritten Jul 2026 after two live crashes)**: the entry point only
RAISES a request (`m_backgroundLightingRequested`, atomic) — it may be called from ANY thread
(console TCP thread, input callbacks, demo constructors). The actual application
(`applyBackgroundLightingNow()`: entity/light creation, LightSet, view UBOs) happens exclusively
at the top of `Scene::processLogics()` (logic thread), which POLLS the request and honors it once
the background resource `isLoaded()` — no observer, no notification race. Re-application
(background switch) first removes the star entities recorded in `m_backgroundStarEntities`, so
switching skies never stacks directional lights.

**Environment luminance is a View UBO value, not a baked literal**:
`Scene::refreshAmbientLightProperties()` pushes ambient color + intensity + background luminance
to EVERY render target's view UBO (main, render-to-view, render-to-texture — offsets
`EnvironmentLuminanceOffset` in the three `ViewMatrices*UBO`). Called at `LightSet::initialize()`,
`Scene::setBackground()`, background `LoadFinished`, and by `applyBackgroundLightingNow()`.
See `src/Graphics/AGENTS.md` § "Background photometric contract" for the manifest schema.

**IBL ambient replaces the scalar under the applyAmbient contract (Jul 2026, IBL lot 3)**:
when `applyBackgroundLighting({applyAmbient: true})` runs, `refreshAmbientLightProperties()`
pushes a **ZERO** scalar ambient intensity to the view UBOs (the baked irradiance cubemap
takes over in the ambient pass — a directional E(n) and a flat scalar would double-count
the same sky) while the LightSet keeps the photometric values for effects reading it
directly. With `applyAmbient: false` (RTGI demos, manual ambient) the irradiance slot is
NOT published (parked on the default black cubemap) and the scalar path stands alone —
`Scene::updateEnvironmentIBL()` re-evaluates that publication every tick, so a scene can
switch lighting modes after the bake. `Scene::setBackground()` now writes the bindless SET
directly when the cubemap is already created (the per-frame sync mirrors it; the late
adoption covers async loads) — the IBL re-bake is keyed on that set identity.

**Environment IBL follows the adopted cubemap (Jul 2026, IBL lot 2)**:
`Scene::updateEnvironmentIBL()` is polled every `processLogics` tick (idle cost: one mutex
lock + a pointer compare). When the identity of `BindlessTextureSet::environmentCubemap()`
changes — `setBackground()` can run on any thread, the late adoption of an async-loaded
cubemap runs on the render thread, so the mutex-protected set is the source of truth — the
scene bakes irradiance + prefiltered cubemaps through `Renderer::iblBaker()` (blocking GPU
job, ~1 ms) into a scene-owned **ping-pong pair** of `Graphics::IBLTexture` (frames in
flight keep sampling the published pair), then publishes via
`setIrradianceCubemap()/setPrefilteredCubemap()` (reserved bindless slots 1 and 2). The
engine default black cubemap is never baked. Failures mark the source as attempted — no
retry storm. See `src/Graphics/AGENTS.md` § "Graphics/Compute/IBLBaker".
