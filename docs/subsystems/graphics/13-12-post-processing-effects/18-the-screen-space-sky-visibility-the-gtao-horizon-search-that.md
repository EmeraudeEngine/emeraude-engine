## 12. Post-Processing Effects

### The screen-space sky visibility — the GTAO horizon search that made SSGI an owner (Sep 2026)

> [!CAUTION]
> **THE DEFECT.** The two lanes are supposed to be two costs of ONE lighting. In an enclosed space
> they were two lightings: measured on `sponza` (2026-09-13, RTX 3070 Ti, 2880×1620, exposure
> PINNED at f/11 · 1/250 s · ISO 100, upper gallery `setPosition(4.8, 8.4, -0.3)` +
> `lookAt(-6, 0, 0.5)`), the same frame read **11.2/255 mean in the RayTracing lane and 52.8 in the
> ScreenSpace lane** — the galleries lit as if the courtyard had no roof.
>
> **The cause was a contract, not a knob.** RTGI claims the indirect diffuse, so the scene switches
> the raster's diffuse IBL leg off and the sky reaches every surface through rays that measure its
> real visibility. SSGI claimed nothing and had no sky term, so the weight stayed 1 and the ambient
> pass applied the **full irradiance cubemap** — the sky as if nothing stood in the way — attenuated
> only by the short-range SSAO, with the SSGI bounce added on top.

**The mechanism** (`Effects/Lighting/SSGI.cpp`, pass `SSGI_SkyVisibility`, half-res RGBA16F; since 2026-11-24 the
centre of a pixel is the G-buffer texel `emGBufferTexel()` names, unprojected at that texel's centre — § 45):
a **GTAO horizon search** — Jimenez, Wu, Pesce, Jarabo, *"Practical Realtime Strategies for Accurate
Indirect Occlusion"* (SIGGRAPH 2016 courses); implementation reference **Intel XeGTAO** (MIT). Per
pixel, `SkyVisibilitySliceCount` planes through the view vector are walked on both sides; each depth
sample raises that side's horizon; the cosine-weighted arc between the two horizons is the
visibility **V**, and the mean direction of that arc is the **bent normal**. Since 2026-12-24 the slices, the samples
and V obey an invariant, § *An open plane reads V = 1 from every view* below. The trace pass then adds

```glsl
indirectLight += texture(texturesCube[iblSlotBase + IrradianceCubemapSlot], bentNormalWorld).rgb * skyLuminance * V;
```

right where it normalises its bounce estimator — so the sky rides the SAME demodulated convention
(an irradiance `E/PI`, the receiver albedo applied ONCE at the combine) and the SAME SVGF denoiser
as the bounce, exactly as RTGI's sky does. `SSGI::providesIndirectDiffuse()` then returns true and
the raster leg goes to 0.

> [!IMPORTANT]
> **Why the pass lives in SSGI and not in SSAO**, where the first plan put it: the slot order is
> `ContactShadows → IndirectDiffuse → Reflections → AmbientOcclusion`, and `SSR` flushes the combine
> group before it runs (`readsChainColorUpstream()`). A sky composited at the `AmbientOcclusion`
> slot lands AFTER the reflections have sampled the chain colour, so every screen-space reflection
> would reflect a world with no sky light — trading one incoherence for another. Composited at
> `IndirectDiffuse`, the reflections see it. Owner decision, 2026-09-13.

**Acceptance measurements** (2026-09-13, Sponza, SS lane, pinned exposure, validation layers on, **0 VUID**,
values linearised through the gamma and the ACES fit before any ratio). ⚠️ HISTORY: taken with the estimator of before
2026-12-24, whose V was too low on an open surface. The four poses measured again are in the section on the invariant:

| Test | Sky term OFF | Sky term ON | Reading |
|---|---|---|---|
| **Open sky** (Sponza's ROOF from above, `setPosition(-9, 22, 0)` + `lookAt(-9, 0, 2)`, four tile crops — REAL geometry under an open sky, see the caution below) | raster 0.178-0.243 | SSGI 0.150-0.198 | **0.81-0.90 of the raster leg it replaces**, and RTGI reads 0.78-0.83 on the same crops: with V ≈ 1 the two lanes deliver the same sky, at the `IndirectDiffuse/Intensity` = 0.8 the concept applies to both |
| **On-screen occluder** (the vault above, `setPosition(-9, 0, -2.5)` + `lookAt(-9, 1.2, 6)`) | 0.02643 | 0.01170 | ×0.44 — the arches occlude the sky |
| **Arcade floor** (`setPosition(-9, 5, 0)` + `lookAt(-9, 0, 0.6)`, seen from ABOVE) | 0.1031 | 0.0449 | implied V = 0.44 where the surface really sees **V ≥ 0.036** — the occluder is the arcade ceiling, BEHIND the camera. This line is the blind spot, measured; see the warning below |
| **Upper gallery** (the defect's own pose) | 0.0479 | 0.0212 | the gap to the traced lane falls from **8.4× to 3.7×** (RT 0.0057) |

> [!CAUTION]
> ⚠️⚠️⚠️ **The first published version of this table used "the grass outside Sponza" as its open-sky
> test and reported a bit-identical "ratio 1.0000". That grass is the SKYBOX.** The `sponza` demo
> builds no ground (it never calls `enableBasicGround()`) and the Intel asset is the building alone,
> so everything below the edge of its stone platform is the Kloppenheim05 cubemap — its own
> photographed meadow, rocks and flowers included. A background is drawn unlit, writes no albedo and
> no material-properties G-buffer, and no lighting term of any lane can move it: an A/B taken on it
> returns a perfect ratio for EVERY term under test, forever. It also explains the 0.21/255 of
> residual movement that made it look merely "insensitive" — that was the TAA reprojecting an edge,
> nothing more.
> **Two rules, in order**: identify WHAT SURFACE the crop holds — geometry or background — then check
> that it MOVES with the term under test before reading any ratio off it. A ratio of exactly 1.0000
> is not a result, it is a warning.

**Cost**: `SSGIEffect/internal` 6.02 ms → 7.02 ms average at 2880×1620 (RTX 3070 Ti, GPU profiler,
same pose sequence) — **≈ 1.0 ms** for 3 slices × 6 steps × 2 sides at half resolution. For scale,
`SSAOEffect/trace` is 0.40 ms and `RTGIEffect/trace` 39 ms on the same frame.
**Temporal stability**: static camera, consecutive frames, mean |Δ| 0.5-0.7/255, p99.9 ≤ 7/255,
0.001-0.013 % of pixels above 16 — the animated R2 noise is absorbed by the SVGF accumulation.

> [!WARNING]
> **What it still cannot see, by construction: an occluder that is OFF SCREEN.** A roof above and
> behind the camera does not occlude anything in a depth-buffer search. That is what the remaining
> 3.7× at the gallery pose is made of, and it is the structural limit of the lane, not a defect of
> this pass. ⚠️ Out-of-frame samples are **skipped, never clamped**: a clamp-to-edge sampler recycles
> the border depth and paints a false occlusion band along the frame (the trap the SSAO kernel
> already documents).
>
> ⚠️ **Do NOT "fix" the residual by scaling the lane down.** The missing quantity is a per-pixel
> visibility, not a level: a flat factor would darken the open bench that is now exactly right.
>
> ⚠️⚠️ **SETTLED, 2026-09-14 — and it went the other way.** This section first read that the traced
> lane "delivers 0.05 of the unoccluded sky where the geometry says 0.45", and opened an item on the
> traced lane under-lighting. **The 0.45 was a bad premise**: it assumed that floor sat at the bottom
> of an open 10 m slot. It does not — it is under the arcade. Attribution, in order:
> - `RTAO` is NOT the cause: switching the `AmbientOcclusion` concept off moves that floor by **1 %**
>   (0.00475 → 0.00479). `Reflections` carried 34 % of it, `ContactShadows` nothing. **RTGI alone:
>   0.00312**, i.e. 3.1 % of the unoccluded sky.
> - **The true sky visibility of that surface, measured**: put the camera AT the point and look
>   straight up (`setPosition(-9, 0, 0)` + `lookAt(-9, 10, 0.01)`), then integrate the sky pixels of
>   the capture weighted by `cos⁴θ` (the cosine-weighted solid angle of a rectilinear image plane).
>   The frame covers 62 % of the cosine-weighted hemisphere and the sky fills 3.6 % of it:
>   **V ≥ 0.036**. Six ground points probed the same way across the courtyard read V ≤ 0.054 — the
>   whole ground floor there is covered.
> - **Verdict: RTGI (0.031 of the unoccluded sky) matches the measured visibility (≥ 0.036). The
>   traced lane is right, and the residual gap is the screen-space lane still OVER-estimating** where
>   the occluder is off screen — exactly the structural limit above, and a 12× over-estimate in that
>   framing. On an open-sky surface the two lanes agree to ~6 %.
> - ⚠️ **The method is the transferable part**: a look-up capture measures the visibility of a
>   surface point directly, in 30 seconds, and settles which estimator is right. Reasoning from a
>   floor plan ("a courtyard is open") is what produced the false premise.

#### An open plane reads V = 1 from every view (2026-12-24)

> [!CAUTION]
> **THE DEFECT.** After a camera turn, a straight step crossed a plain floor on the old edge of the screen, for ~110
> frames (`default`, 17 to 23 levels over 255 on the first picture). The denoiser's history was not the cause: it lays two
> views side by side, and V depended on the view. The same open floor read 128 to 131 from one pose and 108 to 115 from
> another, against 161 to 165 in the traced lane.

**The invariant.** Under a sky nothing hides, a plane has V = 1 whatever the camera. Three errors broke it (the first
is the published GTAO's and XeGTAO's too):

| Error | What it did | The rule since |
|---|---|---|
| The slice angle was uniform in UV | The slices crowd along the long side of the image and across the ray of a pixel away from the centre: an open floor seen edge-on at the centre of a 16:9 image averages 0.80 | The angle is uniform around the VIEW VECTOR, in an orthonormal frame with V; the slice is then projected to the screen (same correction as M. Salm's GT-VBAO, Shadertoy XXGSDd, 2024; derived here, no code taken) |
| A sample took the depth of its nearest texel, at its own UV | A point beside the surface; the search keeps the highest, so a floor hides the sky from itself | The stored depth is interpolated between the four texels at the sample's UV: it is affine in the UV over a plane, so the point is ON the plane and IN the slice |
| V was `min(1, sum / sliceCount)` | Three slices give 0.91 to 1.05: the clamp cuts their noise on one side only | V = visible arc / open arc, summed on the same slices: exactly 1 when nothing rises above the tangent plane, 0 when both horizons reach the view vector |

Four details keep it, each one found by a measurement that failed without it:

- **The shortest step** is one texel AND four steps of the stored depth (the rule of SSAO's `depthStepMetres()`): the step
  of a D32 value grew as the square of the distance (as the distance since the depth is
  [reversed](../60-the-reversed-depth-of-the-views.md), 2026-12-27). With the texel alone a slope 2 km away read 0.91. Since 2026-12-28 the samples are read in a
  [16-bit copy](../60-the-reversed-depth-of-the-views.md) (§ The 16-bit copy the SSGI reads): four of its steps are 0.07 to 0.15 % of the distance, about a texel at 1280 pixels, so both terms count again.
- **`a + (b - a) * t`, never `mix()`**, for the interpolation: on four EQUAL depths `mix()` may be off by one step of the
  depth. A wall that faces the camera 2 km away read 0.66 with it (llvmpipe), 1.000 without.
- **The distance fade reads the front-most of the four texels** when it is farther than the point. Across a silhouette the
  interpolated point floats in the gap; with its own distance, an object out of the radius put an occluder inside it, on
  the view ray: a dark halo (0.92 at 3 × 6, 0.74 at 8 × 32) on a wall 20 m behind.
- **An orthographic camera** sees every pixel along the view axis: the slices turn around (0, 0, −1) there, not around the
  direction to the origin (an open floor read down to 0.71 with the other corrections alone).

**Measured on planes** (the shader itself, both `ProjectionForm`, on llvmpipe; V must be 1; mean / minimum):

| Case | Before 2026-12-24 | Now |
|---|---|---|
| Floor 1.7 m under the camera, pitch 2 / 5 / 20 degrees | 0.80 / 0.81 / 0.85 | 1.000 / 1.00 |
| Its last row under the sky | 0.44 to 0.53 | 1.000 / 1.00 |
| Edge of a roof against the sky, first texel | 0.74 to 0.87 | 1.000 / 1.00 |
| Wall 20 m behind an object 30 m away, 0 to 3 texels from its edge | 0.989 / 0.95 | 1.000 / 1.00 |
| Slope of 5 / 45 / 75 degrees at 1 km | 0.980 / 0.830 / 0.565 | 0.994 / 0.996 / 1.000 (minimum 0.96) |
| The same at 4 km | 0.989 / 0.831 / 0.565 | 1.000 / 1.00 |
| Orthographic floor, pitch 35 / 60 / 90 degrees | 0.69 to 0.90 | 1.000 / 1.00 |

**Measured on the demos** (1280 × 720, screen-space lane, exposure pinned, 0 VUID; run
[`2026-12-24-multi-ssgi-horizon-search-corrected`](../../../rundb/2026-12-24-multi-ssgi-horizon-search-corrected.md)):

- `default`: the step after an instant turn 21.6 → −0.1; the floor 127 to 131 and 108 to 115 → 150 to 151 and 152 from the
  two poses. What is left to the traced lane (161 to 165) is `IndirectDiffuse/Intensity` = 0.8: at 1.0 the floor reads
  165 to 167, the level without any indirect diffuse (item `indirect-diffuse-intensity-scales-the-sky`).
- The bent normal of an open floor is the floor's normal (0.0 degree; it leaned by 9 to 13 degrees in the mean before, by 35
  at most; measured on the planes).
- `sponza`, frame mean, before / now / traced: gallery 29.7 / 30.7 / 10.8; roof 89.8 / 89.9 / 84.5; vault 32.6 / 33.9 /
  5.5; arcade 54.6 / 58.6 / 3.0. What is left there is the off-screen occluder below.
- `jungle-ruins`: the ground 54.7 to 64.5 → 71.8 to 74.9; the far relief keeps its grain (5.5 % of pixels over 3 levels from
  their neighbours' median → 5.8 %; the snap to the texel's centre refused on 2026-11-25: 23.3 %).

**Cost** of `SSGIEffect/internal` at 1280 × 720: RTX 3070 Ti 0.730 → 0.740 ms, Intel UHD 770 7.99 → 8.56 ms (+7 %; the frame
14.88 → 15.42); medians of 6 and 5 launches a side, alternated.

**The history stays at 64 frames** (owner, 2026-12-24). A shorter one during a turn left the first picture as wrong (17
levels) and only shortened what follows. UE5's Lumen screen probe gather accumulates 10 frames by default, NVIDIA's NRD 30;
neither publishes a shorter history for a camera turn.

**Known gaps** (none hidden, none an item):

- **The default 3 slices × 6 steps under-estimate a small occluder**, and a little differently from each view: on a floor
  0.3 m from a wall 1 m high the exact V is 0.65, the default gives 0.75 to 0.86 and 16 × 64 gives 0.64 to 0.66 (a numerical
  transcription of the shader, five views). The false occlusion of before hid it (0.54 to 0.85). The contact itself is
  the ambient occlusion's and the contact shadows' work.
- **A closed room is not at 0**: the walls off the screen and the cone behind the camera stay open. A box 6 × 6 × 12 m seen
  from inside reads 0.71 (0.67 before).
- **A normal turned away from the eye** (a normal map at grazing view): 22 degrees past it V is 0.03 under the exact value,
  35 degrees past it up to 0.12; from ~45 the arc integrals are not defined and V is noise (it was ~0 before). The
  ambient pass turns its normal toward the viewer; the unlit pass does not (`LightGenerator`,
  `RenderPassType::SimplePass`).
- `ProjectionForm::Matrix` (a projection that is not sparse: none today) is as right on average and less exact far away
  (minimum 0.75 at 1 km, 0.41 at 2 km), its matrix product rounding more.

⚠️ **Two traps of this measurement.** Count in FRAMES: at 600 FPS the history's 110 frames last 0.2 s and nobody sees the
step (`Core/Video/FrameRateLimit` = 5 or 60 in a settings copy shows it). In `jungle-ruins` the traced lane falls back to this
one: `PostProcess.getStatus()` says so, the log does not; it is no reference there.

**Settings** (`Core/Graphics/PostProcessing/IndirectDiffuse/ScreenSpace/`): `SkyVisibilityEnabled`
(the A/B of the whole defect — off restores the raster's unoccluded leg), `SkyVisibilityRadius`
(**16 m**, and ⚠️ NOT `IndirectDiffuse/MaxDistance`: that one is the BOUNCE range, 8 m, and the two
are independent in the traced lane too — RTGI casts its ray to the FAR PLANE and only reads a bounce
from a hit closer than `MaxDistance`, because *"nothing hit within 8 m"* does not mean *"sees the
sky"*), `SkyVisibilitySliceCount` (3), `SkyVisibilityStepCount` (6), `SkyVisibilityFalloffRange`
(**0.2**, ⚠️ not XeGTAO's 0.615: that value keeps an ARTISTIC occlusion local, while a roof must
occlude the sky at full strength however far it is — the fade only smooths the last fifth of the
range, the same choice as the SSGI range fade).

> [!NOTE]
> **The deliberate deviations from XeGTAO**, documented in the shader: the slices turn around the view vector (XeGTAO's
> are uniform on the screen); the depth is interpolated at the sample's UV (XeGTAO moves the sample to its texel's
> centre, and warns against a linear read: the front-most fade above is the answer to its reason); V is divided by the
> open arc, not by the slice count; the shortest step also follows the depth's own resolution (XeGTAO: 1.3 pixels);
> and `FinalValuePower` (2.2) is NOT applied — it is a look control for an artistic AO, and this V is a physical
> visibility that multiplies a light source.
> **`SSAO` was deliberately left untouched** (owner decision, 2026-09-13): it keeps its short-range
> hemisphere kernel for its own multiply. Sharing one visibility between the two effects is a
> separate item, `docs/todo/ssao-consumes-the-sky-visibility-lane.md`.
