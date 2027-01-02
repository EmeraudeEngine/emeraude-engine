## 12. Post-Processing Effects

### The TAA resolve: the history is rejected by DEPTH, never by colour on unchanged geometry (Sep 2026)

`Effects/Resolve/TAA.cpp`, owner's design (2026-09-23): *"c'est le buffer de couleur qui doit être
anti-aliasé, pas le depth buffer"* — the COLOUR buffer is what accumulates, the DEPTH buffer (never
filtered) decides whether the history is still valid.
- The history target's **alpha holds the linear depth** of the surface it accumulated (nothing
  downstream reads that alpha: the tone mapper writes 1). The history is **rejected** (variance
  clip, `VarianceGamma`) **only where that depth is outside this frame's 3×3 depth range** (±1 %, by degrees up to 3 %
  since 2027-01-02: § The depth test goes by degrees) —
  a disocclusion, or a reprojection that landed on another surface. The range, not the centre
  depth: the depth is jittered too, so an edge pixel sees each surface in turn.
- **Why**: the colour clip compared the history (the filtered accumulation of every jitter phase)
  with the RAW jittered 3×3; on sub-pixel detail they differ by construction, the clip threw the
  valid history away every frame, and a PARKED camera shimmered. Measured on `relief` (far ground,
  16 consecutive frames, `temporalCapture`), per-pixel peak-to-peak: before, mean 3.73, **9.5 %** of
  pixels > 8/255, max 163, far band 21.2 with 61 % > 8; after, mean 0.69, **0.01 %** > 8, max 12, far
  band 2.4 with 0.09 % > 8. Jitter off (the reference of a still frame): mean 0.30. A 0.3 m camera
  jump reconverges in ~15 frames (1.6 % → 0.08 % of pixels > 16 away from the converged image).
- **Karis weights on the EXPOSED luminance**: `1/(1 + L·E)` with `E` = the RESIDUAL exposure
  `ToneMapping::displayExposure() / E_pre`, carried by `FrameContext::residualExposure` (0 = no tone
  mapper: plain EMA), since the scene colour holds nits × E_pre (graphics doc 41). The history is
  rescaled by `E_now / E_history` before it is blended (`historyRescale`). In nits `1/(1+L)` is `1/L` — a harmonic mean of the samples that let a DARK
  history texel outweigh a bright current one thousands of times (it stuck dark seams along the
  clouds of `relief` as soon as the clip stopped hiding it). UE4 `HdrWeight4(C, Exposure)`, FSR2
  `PrepareRgb`, HDRP pre-exposure all feed an exposed value.
- **History deringing** (FSR2): the Catmull-Rom result is clamped to its 2×2 bilinear footprint.
- **Stationary alpha**: `alpha · mix(0.5, 1, motion in pixels)` — the EMA at 0.1 lets 13.6 % of the
  8-phase jitter's first harmonic through, 0.05 half of it.
- ⚠️ **What the depth cannot see**: a SHADING change on unchanged geometry — a moving shadow, a
  light switched on, an animated texture, a reflection, a translucent surface absent from the depth
  buffer. Those FADE over the accumulation (~1/alpha frames) instead of snapping. A LARGE one is now
  caught by the large-change test below (2026-11-01); never bring back a per-pixel colour clip on still,
  unchanged geometry.
- **The LARGE-CHANGE test (owner decision 2026-11-01)** — the colour test that bullet foresaw, made
  visible by the macOS peer: after a time-of-day jump on `city` (0.55 → 0.95), the M6 took ~3 s to settle,
  and switching `TemporalAA` off alone made it final from +0.5 s (macOS-PA round 3; the former engine item
  `lighting-change-converges-over-frames`, closed 2026-11-02). The stationary alpha 0.05 is ~20 frames per e-fold: 0.2 s at
  100 FPS, ~3 s to settle at 35-45 FPS.
  - **The test**: the mean EXPOSED luminance (× the residual exposure, the history × `historyRescale`) of
    this frame's 5×5 neighbourhood against the history's, reprojected with the pixel's own motion. Above
    `TemporalAA/LargeChangeThreshold` (default **0.25**, range (0, 1]) of the larger mean, plus a 1e-3
    exposed floor for the near-black, the history is clipped like a disocclusion (the same variance box),
    ramped to full at twice the threshold so the noise cannot toggle it. The relative gap never reaches 1:
    1 switches the test off. Over 25 pixels a sub-pixel detail's jitter phase weighs 1/25 — the per-pixel
    gap that made the former colour clip shimmer. The neighbourhood statistics are NVIDIA's RELAX / ReBLUR
    (D. Zhdan, Ray Tracing Gems II, 2021), as the GI denoiser's anti-lag (§ 16).
  - **Cost**: the 5×5 box mean comes from 3×3 BILINEAR taps at −1.5, 0, +1.5 texels weighted 2, 1, 2 (a tap
    1.5 texels off the centre averages texels 1 and 2 equally): 9 fetches per image instead of 25, the exact
    mean on the frame's texel-centred taps. ⚠️ Exact only under LINEAR filtering: the history is an
    `IntermediateRenderTarget` (always linear); with `Core/Graphics/Texture/MagFilter = "nearest"` on a scene
    target the taps pick one texel of each pair, still a 9-texel neighbourhood mean. GPU time of
    `TAAEffect`, Linux RTX 3070 Ti, 1920×1080, city quay, day, no layer, profiler on, 2 alternated pairs ×
    3 windows of 6 s: test off 0.20-0.21 ms, 25 + 25 point taps 0.47-0.52 ms (rejected), **bilinear 0.30 ms**
    (+0.09 ms).
  - **Measured** (Linux, RTX 3070 Ti, `FrameRateLimit` 40 to stand in for the M6, TAA on, exposure pinned
    f/8 · 1/125 · ISO 25600, the land region's 8-bit mean after the jump):

    | Run | +0.2 s | +1 s | +2 s | +3 s |
    |---|---|---|---|---|
    | GI off, test off | 240 | 127 | 38 | 20 |
    | GI off, test on | 16 | 15.2 | 14.9 | 14.9 (final) |
    | Default (RTGI), test off | 247 | 170 | 57 | 23 |
    | Default (RTGI), test on | 230 | 66 | 22 | 17 |

    With RTGI on, what remained was the GI denoiser's own history, fixed by its anti-lag reset (graphics
    doc 13-12 § 16, The RESET, 2026-11-02).
  - **Parked shimmer** (16 consecutive frames, per-pixel 8-bit peak-to-peak, y < 1400): `relief` mean 0.61 /
    0.01 % > 8 / max 38 (off) against 0.61 / 0.009 % / max 27 (on) — unchanged. `city` at the quay (day):
    façade 0.19 / 0.18, sky 0.04 / 0.04, trees 1.26 / 1.35 (> 8: 1.40 / 1.82 %, the wind); the SEA 22 → 34. The
    sea is translucent, absent from the depth buffer: TAA used to average its sun glints over ~20 frames,
    the test lets them live. **Owner verdict 2026-11-01, eye A/B at the quay: "sur B les reflets sont plus
    nets" — B validated, the test on by default.**
  - **Since 2026-11-03 it runs only on the frames a temporal discontinuity marks** (owner decision; § 43, The
    temporal-discontinuity contract): `TAA` builds two pipelines, the resolve without the test and the one with it
    (`EMEN_TAA_LARGE_CHANGE`), and records the second while `FrameContext::temporalDiscontinuity` holds (25 frames
    after a light, ambient, background or sky step). Intel iGPU, the block removed by a throwaway patch: TAA 5.48 →
    4.49 ms (the implementation's own timing: § 43). The
    sea's glints at the quay are averaged again on those frames (`city` day shimmer 7.94 → 5.31, the level of the
    test off): **owner verdict 2026-11-03, eye A/B at the quay: "no difference".**
  - **Peers (engine 3c25c355, 2026-11-01)**, the city sunset with GI off, threshold 1 against 0.25, the land's mean:
    - macOS-PA (M6, MoltenVK, 2560×1440, 34-35 FPS): 180.8 / 85.0 / 26.0 / 16.0 at +0.5 / 1 / 2 / 3 s against
      13.1 / 13.5 / 13.6 / 13.6. With SSGI: about 1 s ahead (172 / 83 / 27 at +0.5 / 1 / 2 s against
      225 / 173 / 85). Opaque surfaces unchanged (façade 0.39 / 0.39, walkway 0.94 / 0.94), the sea 41.5 → 79.2.
      Cost +0.42 ms (`TAAEffect` 0.94 → 1.36 ms).
    - LinuxB-PA (AMD RADV Renoir, 17-26 FPS): 211.9 / 170.5 / 85.2 / 38.8 against 14.2 / 14.0 / 13.8 / 13.8;
      with SSGI 233 / 205 / 135 / 73 against 201 / 125 / 45 / 24. RADV compiles the shader. In A, the washed-out
      day frame at +0.5 s carries BLACK OUTLINES along every depth edge: only the depth-change pixels were
      clipped to the new light. The test removes them.
    - Windows-PA: MSVC Release 303/303 and Debug 366/366, 0 warning. Intel iGPU (13-19 FPS): 222 / 194 / 130 / 75
      (20.8 at +6 s) against 14.4 / 14.2 / 13.9 / 13.8. RTX 3500 Ada (~100 FPS): A settles at ~+2.5 s.
    - 0 VUID everywhere.
  - ⚠️ **It unmasks what TAA used to average away: a time-of-day jump is not applied in one frame.** With the test,
    the frames right after `setTimeOfDay` show the input as it is: the sky switches to night at once, the land's light
    follows ~90-180 ms later, then a few near-black frames, then the emissive windows. Without the test, TAA averaged
    the order away. In A, the sky decays smoothly from white (254.9 → 221.7 over 15 frames) while the input is
    already black. macOS-PA first read B's black sky in those frames as a defect of the test (it is not), and on the
    RTX the black frames leave an undershoot that climbs back at the stationary alpha. The cause was upstream of
    TAA, fixed the same day: graphics doc 42 § "The environment", item 7 (the IBL cycle in one frame on a jump) and
    `city`'s lamps checked every logic cycle.
- **Cross-OS (2026-09-23)**: macOS (M2, TAA forced on) whole frame > 8 = 0.01 %, max 11 — the Linux
  figure; Windows (RTX 3060, 720p, RayTracing lane) 0.30 % against 1.21 % with its TAA OFF; Linux in
  the RayTracing lane 0.27 %. The ScreenSpace/RayTracing gap is the lane, not the machine. ⚠️ OPEN: in
  the RayTracing lane the far band stays 1.9 % > 8 with TAA against 0.02 % without — the half-res
  traced effects vary with the jitter phase and the EMA does not fully average it (was 65 % before the
  fix; not visible to the owner). Both Windows and macOS had `TemporalAA/Enabled = false` in their
  settings: that, not the machine, is why they "did not shimmer".
- **Debug view of the resolve's decision (2026-09-28)**: `Core/Graphics/PostProcessing/TemporalAA/DebugView`, read
  at creation (0 = off). **1** red = history rejected (clipped, by the depth or by the motion marker), green =
  what the velocity dilation changed (the nearest neighbour's velocity against the pixel's own, 1 px = full),
  blue = reprojection length (8 px = full); **2** the history depth nearer (red) or farther (blue) than the 3×3
  range, green = the history carries the motion marker, yellow = marked and rejected; **3** the exposed luminance gap
  between the history the blend keeps and the current reconstruction (1/8 of the display range = full red).
  Magenta = off-screen reprojection. It is the SAME resolve recorded a second time into its own target
  (`TAA_DebugView`) and shown instead: the history keeps accumulating for real, so the view explains the
  actual feedback loop. ⚠️ Painting the decision into the resolve's output would feed the colours back as
  history — the output IS the history.
  ⚠️ "A neighbour's velocity was taken" is not a signal: on a grazing ground the nearest 3×3 depth is
  always another pixel, so the whole ground lit up. Only the velocity DIFFERENCE is.
- ⚠️ **What the depth cannot separate (measured 2026-09-28, `animation-debug`)**: an object from the ground it
  stands on, at a grazing angle — the ground's depth range over a 3×3 (and more so a 5×5) contains the depth of
  the object's feet, blade, shadow-caster. The centre-depth tag also LAUNDERS thin moving objects: a 1-3 px
  blade is a jittered edge almost everywhere, its colour enters the history tagged with the ground's depth half
  the time, and it is never rejected once the blade has gone (1-px lines, one per logic tick). Tagging the
  nearest 3×3 depth cuts those lines by 60 % but rejects a parked silhouette's own history every other jitter
  phase (`relief` horizon: max 7 → 39); a 5×5 acceptance range removes that cost and the benefit with it.
- **The motion marker (owner decision 2026-09-28, "option B")** answers it without a colour test. The history
  alpha is the SIGNED linear depth: **negative = the history holds moving content**. Written negative where the
  dilation brought a FOREIGN motion (the nearest neighbour's velocity more than 0.5 px away from the pixel's
  own), and kept negative while the pixel stays on an EDGE (3×3 depth range above 5 %) — between two logic
  ticks nothing moves, so the mark must survive them. A marked history whose 3×3 is no longer an edge has lost
  its object: rejected (clipped) like a disocclusion. A still scene never writes a mark, so the rule above (no
  colour clip on unchanged geometry) holds by construction. ⚠️ The alpha is read with a `textureGather` and
  blended by hand on the MAGNITUDES (the exact bilinear read of an unsigned depth): a filtered signed value
  would average a marked and an unmarked texel of the same surface towards 0 and reject it. Nothing downstream
  reads the TAA output's alpha (the DoF's `extractFromAlpha` reads its OWN setup target).
  Measured (Linux, RTX 3070 Ti, 2880×1620, 16 frames, exposure pinned):
  - `animation-debug` (lane `None`, DebugView 3, 1-2 px crests of the kept-history gap on the ground): the fans of
    1-px lines behind both swords are gone; crests 11 500-12 400 → 6 800-8 600 per frame (the rest is ground
    texture and actor outlines).
  - `relief` parked (f/8 · 1/125 · ISO 100, ScreenSpace): mean 0.436, 0.00 % > 8, max 7 — unchanged.
  - `forest --demo-options clouds=false,sun-effects=false`, parked, wind set to 0 for the bench: mean 1.180 / 1.83 % > 8 / max 116
    against 1.176 / 1.82 % / 119 — unchanged on thousands of silhouettes (TAA off: 2.48 / 8.3 %, the scene has
    temporal noise of its own).
  - Same forest in its wind: canopy gradient 16.3 against 15.5 (TAA off 41.8), temporal ptp 9.96 against 8.34 —
    the image follows the motion a little better; the canopy stays softer than with the TAA off (wind motion
    stays under the 0.5 px foreign-motion threshold).
- **Foliage in the wind — owner decision 2026-09-28: "le feuillage est bon visuellement".** No colour
  rectification while moving ("GATE") and no FSR2-style lock: both would trade against the parked shimmer, and
  the owner judges the canopy fine as it is. Do not reopen without a new owner report.
- **Trails under motion (owner report 2026-09-26, closed 2026-09-28) — what each one was:**
  - Camera turns: mostly the camera's MOTION BLUR (on by default since 2026-09-13, an owner decision): a
    camera step puts 25-30 % of the pixels near silhouettes above 8/255 for one frame with it, 5-7 % without.
  - A pure camera rotation (1°, 5°) leaves no ghost: the residual is symmetric (trailing/leading 0.59) and
    decays at 0.95 per frame — the history softened by the resampling, re-sharpened over ~10 frames.
  - A sideways step (`basic-scenery --demo-options sky=clouds`, 1 m) leaves a TAA-only residual: 5 % of the edge band
    above 8/255 right after the step, 2.3 % eight frames later (floor from the next frame with the TAA off).
    Not treated: judged acceptable after the fixes below.
  - The Paladin's sword comb: a velocity SOURCE, the skinned pose history advanced per logic tick (fixed,
    `docs/subsystems/scenes/13-instance-transforms.md`), then the 1-px lines: the motion marker above.
  - The FFT ocean's streaked whitecaps: another velocity source (`Graphics::OceanWaves` reported its current
    position as the previous one). **First check for any new trail report: does the moving thing report a
    previous position at all?** Then the debug view.
  - ⚠️ The first "provenance tag" (TAG, 2026-09-26: the history alpha = the depth its colour came from, 1 % and
    5 % separation) measured NO effect on camera steps (sideways 1 m: 2.30 / 2.31 / 2.39 % of the edge band
    above 8/255; forward 2 m: 3.18 / 3.12 / 3.15 %) — it was designed from a 1D scanline model, exact only for
    a vertical edge. Treat a model's ranking as a hypothesis to measure, never as a result.
- An HDRP-style anti-flicker (the clip widened with stationarity and temporal contrast) was tried
  the same day and reached far band 11.6 / 7.9 (base gamma 1.0 / 1.5, full strength): it only
  softens the wrong test. Removed.

> [!CAUTION]
> **Never read the folder to know how an effect executes.** `Resolve/` holds both mechanisms —
> TAA is an `IndirectPostProcessEffect`, FXAA/Sharpen/FXAASharpen are `DirectPostProcessEffect`s
> folded into the final swap-chain shader. That mix is the deliberate price of ordering by
> concept. The base class is the single answer to "how does this run", `EffectSlot::slot()` to
> "when", and the folder to "on what".

> [!NOTE]
> **Two renames landed with the reshuffle.** `Effects::Framebuffer::Bloom` is
> `Effects::Camera::VeilingGlare` (aligned on its `EffectSlot::Glare`, and no longer one letter
> away from `Effects::Style::PhosphorBloom` — a different effect entirely); its `ClassId` and
> tracer tag are now `"VeilingGlareEffect"`, which is the name the GPU profiler and RenderDoc
> emit. `ToneMapping::setBloomSource()` is `setGlareSource()`.
> ⚠️ The CAMERA's switch keeps the photographer's word — `Camera::enableBloom()`,
> `bloomThreshold()`, `bloomIntensity()` — because it is the user-facing API and it names the
> *intent*, not the class. `Scenes::EffectsToolkit::LensPresets` became `StylePresets` in the
> same pass, since it composes `Effects::Style::*`.

### The REACTIVE mask — light the velocity cannot explain (2026-09-28)

The depth rule cannot see a SHADING change on unchanged geometry, and an additive overlay outside the depth buffer
is exactly that: a beam that re-strikes its arc draws a new shape in place. The scene target carries a reactive
mask (red of an `R8G8B8A8_UNORM`, `R8G8_UNORM` until 2027-01-01, location 5, copied to the grab pass, `FrameContext::reactive`, binding 4), written by a material
with `Material::Interface::reactiveMaskExpression()`. The resolve:

- `blendAlpha = mix(blendAlpha, 1, reactive)`: the current frame wins where the mask is set;
- the history ALPHA of that pixel is written **0** — the REACTIVE tag (a linear depth is never 0; negative is still
  the motion marker). A history carrying a 0 tag is rejected UNCONDITIONALLY next frame, edge or not.

⚠️ Why a tag of its own: marking reactive pixels with the motion marker left the ghost line EXACTLY on the horizon —
the marker is deliberately kept on a depth edge (the sword-comb fix), and the horizon is one. Measured on `beams`:
before the mask, twelve re-strikes a second averaged into a straight white line between the arc's fixed ends; with
the zero tag, TAA on and TAA off leave the same persistent light (20 116 vs 20 461 pixels lit in all of 5 captures).
Details: `docs/subsystems/graphics/33-beams-lasers-and-electric-arcs.md`.

⚠️⚠️ **Two rules found by the macOS peer (2026-09-29), both needed** — the first version protected the beam's CURRENT
pixels only, and a sweeping laser left a fan of red streaks under TAA (macOS, then reproduced on Linux on the
ScreenSpace lane; the 2026-09-28 measurement above looked at the arc only and could not see it):
1. **The mask is read over the SAME 3x3 footprint as the reconstruction** (max of the 9 taps): the resolve's current
   colour is a Mitchell-Netravali blend of the 3x3, so a pixel NEXT to the beam borrows its light; read at the centre
   only, that pixel accumulated the light into an untagged history nothing ever rejected.
2. **A reactive-tagged history is REPLACED (blendAlpha = 1), not clipped**: a pixel next to the beam's new position has
   the beam in its 3x3 neighbourhood, the variance box spans it, and the old light survived the clip. Since 2026-12-27 the
   replacement comes from the mask alone, which rule 1 reads over that same 3x3: a tagged history with no beam around it now is
   clipped, the box holds nothing of the beam (`beams` before and after: the same pictures).
Validated: 10 captures over a full turn of the laser (ScreenSpace lane, TAA on), no streak, no trail, 0 validation
message.

**A region, not only a material, can set the mask (2026-10-13)**: `SceneInstanceTransforms::invalidateTemporalHistory()`
declares a world box whose history is invalid this frame; `Renderer::markInvalidTemporalHistory()` clears its screen
footprint to 1 in the reactive attachment at the end of the scene pass. The case: a path whose point count changed —
its OLD shape sat inside the ±1 % depth acceptance (a ribbon a few centimetres above the ground) and stayed as a
ghost for ~30 frames (2 565 pixels; 0 after). Graphics doc 35 § The point-count change.

**A volumetric flame asks for a CLIP, never a replacement (2026-12-25)**: a flame moves with no depth and no motion vector, and it is
drawn after the scene pass, so nothing marked it. Its light was averaged over some twenty frames everywhere, except where the depth
changes behind it: there the depth rule clips the history and the flame of the moment showed. Every edge behind a flame, the horizon
included, drew a line of 1 to 3 pixels, dark or bright. Seen on macOS and Windows, not on a Linux machine whose settings had the TAA off.
- `VolumetricMedia` writes what it asks, 0 to 1, in the second channel of its transmittance target (binding 5 here, handed by
  `PostProcessStack::syncSlotPairings()`): ten times the share of the pixel's light the flame sends beyond what it hides, so a faint flame
  before a bright wall leaves the wall its anti-aliasing.
- What only VEILS (the smoke and the dust of an explosion) asks in step with its opacity, never ten times it: a full answer from the first
  tenth of opacity cut the dust out of a ground whose history still held the flash (graphics doc 50 § *Under the temporal
  anti-aliasing*).
- The resolve CLIPS the history by that much, and tags it above 0.5. Replacing it as a beam does was tried first: the lines went, but
  every edge seen through the fire trembled with the jitter. A flame is smooth: the box of its 3x3 holds its present light alone, while an
  edge seen through it has a wide box and keeps its accumulation.
- Where a tagged history has no beam in its 3x3 now, the clip is enough: the box holds nothing of what left.
- Compiled in a variant (`EMEN_TAA_MEDIA`) recorded while the scene holds a medium (until 2026-12-28, while a flame burned): a scene without
  one pays nothing.

| `game-logic`, 1280 x 720, 3 m from the fire | The line on the horizon | Paused, 10 frames, peak to peak in the fire (mean, share > 8, most) |
|---|---|---|
| Before | up to 37 / 255 | not measured |
| History replaced | 0.8 | 1.72, 4 %, 136 |
| **History clipped** | 1.3 | 0.27, 0.09 %, 57 (the rest of the picture: 0.30) |

Cost: `TAAEffect` 0.089 -> 0.111 ms on an RTX 3070 Ti at 1280 x 720, only while a flame burns. A flame removed at once leaves no ghost in
the next frame. Run: `docs/rundb/2026-12-25-rtx-3070-ti-flame-lines-under-taa.md`. No line either on an Apple M6 (+0.03 ms) nor on an RTX
3500 Ada under Windows (+0.02 ms): `docs/rundb/2026-12-25-apple-m6-flame-lines-corrected.md`, `…-rtx-3500-ada-flame-lines-corrected.md`.

**A smoke of particles asks for a CLIP too, and leaves a tag (2026-12-27)**: the green of the mask says how much of the pixel the
blended sprites cover (doc [57](../57-blended-sprites-and-the-lighting.md)). Nothing else tells the resolve that a smoke is there: it writes no
depth and no velocity.
- The history is tagged from half a code of 255 on (every sprite which is drawn: its floor of opacity is the same, doc 57), and clipped WHOLE from there too, whatever the share. ⚠️ Not from 4 codes, as it
  was for a few hours: in full sun the light under them is brighter than a wall in the shade, and stayed in the history, one pale contour line per frame around a smoke which moves (run `2026-12-27-rtx-3070-ti-smoke-in-full-sun`). ⚠️ Clipped by that share, a smoke which
  grows fast ended on a hard step: the pixels it had just reached were clipped in part, those it covered the frame before in full (the tag). `city`, a
  missile's trail; the smoke grenade seen by a still camera also trembled more (4.0 / 255 from a frame to the next behind the smoke, 1.3 since).
- ⚠️ **The tag is what counts.** Without it, a smoke which moves on stays in the history of what it covered: the pixels whose depth
  rejects the history anyway, the edges, show the present image, and draw dark lines through a smoke already gone. It reads as edges
  which lag; it is the rest of the picture which does. View 1 of `Core/Graphics/PostProcessing/TemporalAA/DebugView` (red on the edges alone) told them apart.
- A sprite which ADDS its light (`BlendingMode::Add`) covers nothing: it asks in the red, below (2026-12-28).

**A light can raise the mask, and the mask is GRADED (owner decision, 2026-11-25)**: the caustics of a sea move over a
still seabed with no motion vector, and the history averaged them to less than half their contrast (graphics doc 45).
Three bands of ONE value (`Effects/Shared/ReactiveMaskGLSL.hpp`):
- **up to 0.49 — a graded request**: `blendAlpha = mix(blendAlpha, 1, reactive)` keeps less of the history (0.49 → the
  current frame weighs 0.54 instead of 0.1); nothing is tagged, nothing is thrown away, the anti-aliasing goes on over
  fewer frames;
- **0.6 — the clip** (2026-12-28): what moves is smooth and adds to the picture, a flame or a spark drawn as a sprite. The history is clipped
  to the present 3x3, whole, and tagged; the edges seen through it keep their accumulation;
- **from 0.7 on — the mark** of the sections above (the beam): the current frame wins and the history is tagged.
⚠️ `R8_UNORM` stores 0.5 as 128/255 = 0.502, ABOVE the mark: a graded writer stops at 0.49.
Who writes: the pass of a DIRECTIONAL light (`Graphics::renderPassIsDirectionalLightPass()`), every one of them, with
a **MAX** blend on the red channel — the value the sea term leaves (`LightGenerator::SeaReactiveVariable`,
`0.49 × temporalResponse × the caustics' weight at the fragment`), 0 for a light that carries no sea or a surface the
term skips. The shader declares the output and the pipeline unmasks it from the pass type alone, so a cached program
and its pipeline agree by construction. A material's own mask (outside a light pass, REPLACE) is unchanged, and MAX
keeps it. The other light types still mask the attachment.

### The WATER is known by what it is — the swell on a shore (owner decision, 2027-01-01)

**The report (owner, 2026-12-29)**: the swell smears on the shore. At 12 frames per second the foam stayed on the wet sand in white stripes, one per position
of the waterline; at 60 it was a comb of thin lines.

**The cause**, read in views 1 and 2 of `DebugView`: the water which draws back and the sand it uncovers stand at the same depth within the 1 % of the
depth rule, and the sand has no motion. Nothing told the resolve that the surface had changed, so the foam faded at the pace of the accumulation.

**The rule**: what shows water says so, and the history remembers it.
- `SceneRendering::showsWater()` — an ocean, or a surface whose material declares its water (`Material::Interface::waterVolume()`) — writes 1 in the **alpha of
  the reactive mask**, outside the light passes. It is REPLACED, with blend factors of its own: the red (caustics) and the green (sprites hidden by the sea) keep theirs.
- The history keeps it in the **last bit of its 16-bit depth** (`taggedDepth()`, `holdsWater()`): no image more, the precision of that depth halved (0.2 % at
  worst, against the 1 % of the test). Written on the early returns too (first frame, reprojection outside the picture).
- Rejected: a history which holds water where the 3x3 shows none (`waterLeft`), and a pixel of water whose history holds less than half (`waterCame`).
  Water anywhere in the 3x3 is no change: a still shoreline falls on both sides with the jitter and keeps its accumulation.

**What was tried and set aside**: telling the water by its SPEED (Unity HDRP's *speed rejection* compares velocities). The shore was right, but a leaf
crosses any threshold all the time: `forest` rejected about 5 % of its pixels instead of 3.6 %. Unreal's *Responsive AA* lowers the history of the whole
material: the sea would lose its anti-aliasing everywhere for a defect of its edge.

| Share of the pixels rejected, parked, 60 frames per second, two bursts | Before | Since |
|---|---|---|
| `forest` | 3.56 / 3.60 % | 3.58 / 3.61 % |
| `water-world` (an ocean) | 0.02 / 0.02 % | 0.03 / 0.03 % |
| `liminal` (a flat water, a still shoreline) | 0.00 / 0.00 % | 0.00 / 0.00 % |

The shore of `terrain` is clean at 12, 60 and 200 frames per second, and with the eye moving sideways at 60. Cost: 2 bytes per pixel in two images (the scene target and
the chain's copy), 19 MB at 2880 x 1620. At 1280 x 720 (Release, median of 5 launches), `TAAEffect` goes from 0.222 to 0.251 ms on an Apple M6 and from
0.090 to 0.098 ms on an RTX 3500 Ada; no other pass moves outside its spread. The stripes are gone on both (10 bursts of 10 before, 0 since, at 12 frames per second).
Runs of 2027-01-01: `rtx-3070-ti`, `apple-m6` and `rtx-3500-ada`, `…-taa-water-identity-on-a-shore`.

**Known gap, at 12 frames per second**: thin pale lines on the sand, one per position of the waterline (item `taa-thin-lines-on-the-sand`). The saw edge and the comb INSIDE the
water are gone since 2027-01-02 (next section). The pale slivers on the sand are gone since 2027-01-02: the history kept a pale band which the ground
drew behind the waterline, corrected at its source (graphics doc 63, § The wetness which follows the waves).

### What is no polygon and moves: the clouds, the light shafts, the sprites which add their light (2026-12-28)

**The report (owner, 2026-12-27)**: the resolve smears a lot on everything which is not a polygon; with it off, no smear is left. Each kind of
content had its own cause and got its own remedy (owner decision: "solution 3", one remedy per culprit). The owner's own proposal, no temporal
anti-aliasing outside the polygons, is right in its principle, but as an all-or-nothing cut it shows the jitter of the whole picture
where it is cut. What the references do: Unreal's *Responsive AA* on a translucent material, FSR 2's reactive mask, HDRP's motion vectors of transparent objects.

**How it was measured.** The camera moves by a held key, the engine is paused, and consecutive frames are captured: the first one against the
settled picture is what the history kept of the past. Run `2026-12-28-rtx-3070-ti-smear-of-what-is-no-polygon`.

| 1280 x 720, first still frame, share of the pixels past 8 / 255 | Before | Since |
|---|---|---|
| `forest`, the camera slides at 10 m/s, the sky (the clouds) | 12.9 % | 0.6 % |
| `forest`, the camera turns, the sky (the shafts) | 13.0 % | 0.0 % |
| `game-logic`, still camera, a fire of sprites | 38.9 % | 4.5 % |

The same day on the published change: Apple M6 (MoltenVK) 0.4 % for the clouds and 6.3 % for the fire, RTX 3500 Ada (Windows) 0.6 % and 3.3 % — the box of the
flame is not the same on each machine —, 0 `VUID-` (runs `2026-12-28-apple-m6-smear-of-what-is-no-polygon`, `2026-12-28-rtx-3500-ada-smear-of-what-is-no-polygon`).
The shafts behind a fog or under water and a sprite explosion were not run there; nothing was run on AMD.

**The media have a motion.** A cloud writes neither depth nor velocity: its history was read with the motion of the sky behind it. The march
knows where it stands (§ 13, `mediaStandingTexture()`); that point is projected into the previous picture (`emPreviousUV()`, § 41).
- From half its opacity on, the medium owns the pixel: its motion is the one the history is read with.
- Where it SLIDES over what is behind it (from 0.025 to 0.1 pixel between two frames), the history is clipped and tagged: one history cannot follow
  the cloud and what is seen through it. Zero for a still camera or one which only turns: a parked picture keeps its anti-aliasing.
- ⚠️ The medium is the one of the 3x3 (the most opaque texel), not of the pixel alone. The end of a cloud is a DITHER; the history of a pixel it
  has just left is clipped to a box which still holds its last dithered texels. Read at the pixel alone, that history was untagged and never
  clipped again: a grid of dots followed every cloud.
- ⚠️ A cloud ENTITY which moves by itself is not covered: only the camera's motion is known.

**The light shafts come after the resolve** (`EffectSlot::VolumetricLight`, after `TemporalAA`). They have no surface, and their mask accumulates on
its own over eight frames. ⚠️ That accumulation was itself a cause, unlike what the item said: read at the same place of the screen, it lagged
behind a turning camera. It now follows it: what blocks the light as its surface, the sky as a direction. A camera which TRAVELS uncovers sky
whose history is of what stood before it: it is clipped to the 3x3 of the mask, from 1 mm to 1 cm per frame. How the fog and the water still
stand in front of the shafts: § 35.

**A sprite which adds its light asks for a clip** (`SceneRendering::asksHistoryClip()`), the 0.6 of the red band above, where its light is past 0.002 of the
exposed unit: the quad of a flame is black for the most part. ⚠️ Not in the green: a share of coverage, even of one code, takes the
sprite out of the screen-space reflections (§ 11) and hides the surface's light.
⚠️ Only a sprite which writes NO depth asks (`disableDepthWrite(true)`, doc [57](../57-blended-sprites-and-the-lighting.md)): one which adds its light AND
writes its depth is a surface for everything that reads the G-buffer. The testbed's fires and explosions of sprites had been written that way.
What is left is one pixel wide, on the edges of the present flame: the clip keeps the accumulation of an edge.

**What nothing accumulates must hold no noise.** The shafts read the thickness of the fog after the resolve: taken from the march of
`VolumetricScattering`, whose origin is dithered, they trembled (1.19 / 255 from one frame to the next, 3.2 % of the pixels past 4). The air's
thickness is therefore computed in closed form (0.20 / 255, 0.03 %; 0.27 before the shafts moved).

**Cost** (RTX 3070 Ti, 1280 x 720): the resolve goes from 0.093 to 0.116 ms while the scene holds a medium, nothing otherwise; the chain of a
foggy scene with shafts from 2.34 to 2.38 ms.

### The depth test goes by degrees, and the box stays among the colours of the 3x3 (owner decisions, 2027-01-02)

Two defects, two causes, both in the resolve.

**A comb inside the water, beside the foam** (at 12 frames per second). The history keeps the depth its surface had a frame ago, and the test compared it with the depth of NOW. A
surface which moves along the sight fails by its motion alone: a swell crosses the 1 % at that rate. The share of the range changes from one row to the next, so a hard threshold kept a row and
rejected its neighbour (view 1 of `DebugView`), and the foam ended on teeth.
- The gap outside the 3x3 range is now graded: 0 up to 1 % (`SameSurfaceGap`, the rule of 2026-09-23, untouched), whole from 3 % on (`OtherSurfaceGap`), a `smoothstep` between. AMD's FSR 2 grades its depth
  clip too.
- ⚠️ Never the `smoothstep` alone: the sky's depth is infinite and its bilinear read may be a NaN. The plain comparison comes first, and what is neither inside nor below 3 % is rejected whole, as before.
- What it costs: a surface 1 to 3 % in front of another fades over a few frames instead of one. No trail measured at the feet of a figure (table).
- Not chosen: writing the depth of the previous frame with the velocity, as Unreal does, which makes the comparison exact whatever moves, for about 4 bytes per pixel (19 MB at 2880 x 1620) and a change
  in every velocity shader.

**Dark grains on the ground a figure has just uncovered** (`animation-debug`). There the history IS rejected, that is clipped to `mu ± gamma·sigma` of the 3x3. On a pale ground with thin bright lines
sigma is wide and `mu - sigma` is darker than the darkest of the nine pixels: what was left of the figure survived at that value. The box is now held between the least and the greatest of the nine, per channel.

| RTX 3070 Ti, 1280 x 720 | Before | Since |
|---|---|---|
| Shore, view 1, 36 bursts of 4: pixels whose decision jumps from both neighbouring rows | 101 574 | 55 930 |
| The worst picture of them | 2 951 | 1 269 |
| Figure, far ground: lone dark pixels, 84 then 97 pictures | 9 316 | 4 657 (6 846 in 83 without any anti-aliasing: the ground's own lines) |
| The worst picture of them | 445 | 209 (231 without) |
| Ring of 4 to 30 pixels around the figure, share away from the still ground by more than 12 / 255 | 6.12 % | 6.10 % (trial version) |
| Whole picture of the figure: pixels apart from their four neighbours by more than 25 (a dotted edge), mean per picture, screen-space lane | 85.5 ± 7.3 | 63.5 ± 3.8 (757 without) |
| The same, ray-traced lane, the first 36 pictures | 71.1 ± 9.3 | 48.3 ± 6.6 |
| `relief`, parked, 16 frames, peak to peak: mean, share > 8 | 1.130, 0.0156 % | 1.134, 0.0156 % |

⚠️ The count of lone dark pixels also takes the jagged edge of a sword or a shield which moves: in the ray-traced lane it stays at 416 in the worst picture (514 before) with no grain left on the ground.

The jumps left are in the far water, where a wave hides the next one: true edges. Run: `docs/rundb/2027-01-02-rtx-3070-ti-taa-depth-by-degrees.md` (the two rows of the whole picture were counted after it, on
its pictures and on one more launch in the ray-traced lane). Not measured: the cost, macOS, Windows.
