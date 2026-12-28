## 12. Post-Processing Effects

### The temporal-discontinuity contract — the engine says WHEN, each integrator keeps its HOW (Nov 2026)

**Why.** On 2026-11-01/02 three mechanisms made a lighting change converge at once (the former item
`lighting-change-converges-over-frames`): TAA's large-change test (§ 06), the GI denoiser's pooled anti-lag and its
reset (§ 16), the sky's immediate IBL cycle (graphics doc 42 § The environment). The first two GUESSED, every frame and
for every pixel, an event the engine already knows — and paid for it every frame: on an Intel Raptor Lake iGPU
(1280×720, `reflexion-debug`) TAA +0.92 ms and the anti-lag +0.83 ms (the Intel bisect, [§ 46](46-the-intel-igpu-frame-time-bisect.md)). Owner
decision 2026-11-02: **unify the WHEN, keep each effect's HOW** — "sometimes divide to rule, sometimes unite to be
stronger: a middle ground". One signal, raised by the code that knows; each consumer keeps its own validated test, run
only on the frames the signal marks.

**The signal.** `IndirectPostProcessEffect::FrameContext::temporalDiscontinuity` (a `bool`), chosen by
`Renderer::latchTemporalDiscontinuity()` when the frame is recorded (after `renderSkyAtmosphere()`, before the chain),
handed through `PostProcessor::setFrameTemporalDiscontinuity()`. Never a flag the GPU reads back: frames in flight
each carry their own value; `Renderer.temporalCapture` writes each frame's value (`"temporalDiscontinuity"` in its
JSON, `FrameCapture::FrameMetadata`, owner decision 2026-11-03) — the only readout. It stays TRUE for `Renderer::TemporalDiscontinuityFrames` = **25 frames** from the last
raise, the raising frame included.

**The producers** (CPU, exact, no per-pixel work):

| Event | Where it is raised | Thread |
|---|---|---|
| A light added or removed (every type, a refused light too, `removeAllLights()`) | `LightSet::add()` / `remove()` → `m_temporalDiscontinuityEvents` | any |
| A light's EMISSION stepped: switched on or off, or a channel of `chromaticity × intensity` by ≥ ×2 | `AbstractLightEmitter::takeEmissionStep()`, collected by `LightSet::takeEmissionSteps()` in `Scene::publishStateForRendering()` | logic |
| The ambient's emission stepped (same rule) | `LightSet::setAmbientLightColor()` / `setAmbientLightIntensity()` → `noteAmbientStep()` | logic |
| A background swapped | `Scene::setBackground()` | any |
| A dynamic sky's IBL set completed by an IMMEDIATE cycle, taken by the scene | `Scene::updateDynamicSkyIBL()` (`SkyEnvironment::Publication::immediate`) | logic |
| A picture sky's IBL baked (it replaces the previous one at once) | `Scene::updateEnvironmentIBL()` | logic |
| The sky recorded an immediate cycle THIS frame (the frame its direct light jumps) | `SkyEnvironment::recordedImmediateCycle()`, read by `renderSkyAtmosphere()` | render |
| Another scene than the previous frame's | `latchTemporalDiscontinuity()` (a `weak_ptr`'s control block: a new scene at a reused address never compares equal) | render |
| An emission the engine cannot see step: an EMISSIVE MATERIAL switched by the code that owns it (a vehicle's brake lamps, a sign) | `Scene::raiseTemporalDiscontinuity()`, PUBLIC since 2026-11-22 (owner decision: "an engine call, raised by the car"), called by that code on the logic cycle that writes the step | any |

**The public raise** (2026-11-22). `Scene::raiseTemporalDiscontinuity()` was private "until a real case" (owner,
2026-11-03); the case came with a car's brake lamps, emissive materials and no light of the light set. Measured on a
downstream testbed (Linux, RTX 3070 Ti, the RT lane, 9 ms a frame, a fixed pose behind the parked car by night, the
count of red pixels around the lamps, 60 frames recorded across the switch): without the raise the glow on the body
and the road reaches 7 % of its final extent on the first frame after the brake and 37 % sixty frames later, and it
is still there sixty frames after the release; with it, 62 % on the first frame and 78 % sixty frames later, and the
release reads its final level on the FIRST frame. 25 frames marked at each switch, 0 VUID. ⚠️ One raise per step, on
the cycle that writes it: every marked frame pays TAA's large-change test and the denoiser's pooled reset.
Three OS (engine `01b3984d`, MSVC and AppleClang Release and Debug 0 warning, 0 VUID). Windows (RTX 3500 Ada, the RT
lane): 25 marked frames from the first frame after each switch; on the press the red pixels jump × 3.2 on that frame,
on the release they read their idle level from it on. macOS (Apple M6, the screen-space lane, 17 ms a frame): before
the raise the lamps' OWN pixels faded for 2.3 s after the release (median red 255 for 0.17 s, 127 at 0.88 s, 10 at
2.26 s); with it they read 7 / 255 on the first frame (the idle is 4), and on the press 244 on the first frame, the
halo at 82 % of its steady level. ⚠️ A capture also shows marks nobody asked for (frames before the command, a run
of 25 three seconds later): another producer of the scene, most likely its traffic signals switching colour (a
light's emission stepping per channel) — the JSON does not say who raised a mark.

**The transport: a monotonic epoch** (owner decision 2026-11-03). `Scene::publishStateForRendering()` writes, with each
render state slot, the scene's own counter plus the light set's (`Scene::temporalDiscontinuityEpoch(slot)`); both are
monotonic, so is their sum. The renderer compares the slot it latched with its previous frame's value: a different value
raises, so a raise survives slots the renderer skipped. No per-light table on the render thread. Rejected: a per-light
comparison of the published uniform blocks in the renderer (a new virtual accessor, the intensity's offset differs per
light type, a cost per light per frame).

**The step rule** — `AbstractLightEmitter::emissionStepped(before, now)`: a channel above
`TemporalDiscontinuityFloor` (1 %) of the brighter of both emissions steps by at least `TemporalDiscontinuityRatio`
(×2), either way. Per CHANNEL (owner decision 2026-11-03): a colour switched at the same luminance counts (`city`'s
traffic signals, red → green). Switching on or off counts; a non-finite value never does; a light's first check only
remembers its emission (its addition already raised). ⚠️ A light which dies within a few tens of milliseconds halves on no single cycle and
marks nothing after its burst. Counting its fall over eight cycles was tried for the explosions (2026-12-26) and REMOVED: nothing gained on the
picture, and a fire, which flickers, marked every frame for good. What the explosions needed is in the next table.

**The consumers** — each one builds TWO pipeline variants and records the one of the frame (owner decision 2026-11-03,
measured below; the FAST-forms precedent, § 41):

| Consumer | Unmarked frames `[0]` | Marked frames `[1]` |
|---|---|---|
| `TAA` (`m_pipelines`, define `EMEN_TAA_LARGE_CHANGE`) | the resolve without the large-change test | the 5×5 large-change test of 2026-11-01 (§ 06); `TemporalAA/LargeChangeThreshold` = 1 still keeps `[0]`. While a flame or an explosion is in the frame the threshold is `MediaLargeChangeShare` (0.3) of the setting (owner decision 2026-12-26): measured in graphics doc 50 § *Under the temporal anti-aliasing* |
| `GIDenoiser` anti-lag (`m_antiLagPipelines`, define `EMEN_GI_ANTILAG_POOLED`) | the PER-PIXEL test of before 2026-11-01 (3×3 spatial deviation, the slow moments' temporal one; the 6-frame cap), which still advances the fast window's mean and second moment | the pooled 5×5 test and its reset (§ 16) |

Later consumers (VolumetricLight, RTR accumulation, the clouds) read the same field.

**Why variants, not a uniform branch** — Intel UHD (Raptor Lake-S, driver 32.0.101.7088), `reflexion-debug`,
1280×720, layer off, Windows-PA 2026-11-03, idle machine, alternated T25 → T100 → N → T100 → N, 3 launches each, TAA
medians: threshold 0.25 **5.48 ms**; the block behind its uniform branch switched off (threshold 1) **4.82 / 4.82**; the
block REMOVED at compile time (a throwaway patch) **4.49 / 4.50**. A uniform branch switched off still cost 0.32 ms;
ScenePass flat (9.23-9.29) as the control; 0 VUID in the 20 runs. (A per-call uniform branch in a march loop had cost
+0.85 ms on the same iGPU, § 41.)

**The window, measured in frames** — the GI histories converge per FRAME. Linux, RTX 3070 Ti, `city` sunset jump
0.55 → 0.95, `FrameRateLimit` 25, TAA off, layer on, the land region's 8-bit mean at +100 / 500 / 1000 ms:

| RTGI | +0.1 s | +0.5 s | +1 s | +2 s |
|---|---|---|---|---|
| Per-frame tests (engine cf4c4432) | 16.3 | 15.8 | 15.6 | 15.3 |
| Contract, 8 frames | 20.5 | 17.9 | 17.1 | 15.4 |
| **Contract, 25 frames** | **16.0** | **15.6** | **15.5** | **15.2** |

SSGI is the same in the three (16.7-16.9 at +0.1 s, 13.8-14.2 at +1 s). Owner decision 2026-11-03: 25 frames.

**Validated** (Linux, RTX 3070 Ti, 2026-11-03, layer on, 0 VUID, 0 `[Error]`, 0 "Unable to compile"):
- TAA, `city` sunset at 40 FPS with GI off: 15.6 at +0.1 s, 14.9 at +1.4 s (the per-frame test of 2026-11-01: 15.95
  at +0.2 s); with RTGI 15.5 at +1 s.
- Parked (no raise but `city`'s traffic signals every 6-8 s): `relief` shimmer 0.612 (0.61 before); `city` day 5.31,
  the level of the test switched off (5.30) instead of 7.94 with the per-frame test — the sea's sun glints are averaged
  again. **Owner verdict 2026-11-03, eye A/B at the quay (pose (150, 12, 245) → (−150, 0, 300), f/8 · 1/125 · ISO 100,
  40 FPS), the contract against the mark forced on every frame: "no difference"** — TAA stays in the contract.
- GI parked, TAA off, both lanes: `sponza` age view 214.9 / 214.6, level 113.2 / 113.6, RTGI shimmer > 8: 1.64 %
  (1.66 % before, § 16); `city` day 111.8 / 113.9, shimmer 10.1 / 11.2 (9.7-10.4 / 11.0-12.1 before); `labyrinth` SSGI
  28.2-28.8 / 2.5-4.2 over 11 runs (28.3-28.6 / 3.5-4.1 before).
- `sky-lab` 0.76 → 0.80 (the sky's immediate cycle as the producer), both lanes, f/8 · 1/125 · ISO 800: the floor
  (R) 0.1 → 0.0 from the first captured frame — converged before the capture starts (its own console command after the
  jump; the reset converges in 2-3 frames), so this protocol no longer resolves the lag; 0 VUID, 0 `[Error]`.
- **The Intel gain, measured on the implementation** (Windows-PA 2026-11-03, Intel UHD Raptor Lake-S, driver
  32.0.101.7088, `reflexion-debug`, 1280×720, SSGI, layer off, idle machine, A = engine 95160d41 / B = ef0bb2bc
  alternated A B A B A B, 8 s windows after a 15 s settle): TAA **5.48 → 4.52 ms**, `GIDenoiser/antiLag` **1.21 →
  0.39 ms** (`SSGIEffect/internal` 14.48 → 13.68), ScenePass 9.26 → 9.28 (the control), the frame 45.99 → 44.29 ms
  (20.5 → 21.2 FPS); spread within an arm ~0.04 ms, the arms do not overlap — the frames after the load are unmarked.
  MSVC 14.44 Release and Debug 0 warning at `/W4 /WX`; on the RTX 3500 Ada (layer on) `city` RTGI 15.93 / 15.52 at
  +0.08 / 1 s against 15.01 at +8 s, SSGI 15.22 / 13.84 against 13.78, TAA alone 15.96 / 15.18 against 14.99;
  `sky-lab`, `relief` clean; 0 VUID, 0 `UNASSIGNED-`, 0 "Unable to compile" in every run.
- **macOS** (macOS-PA 2026-11-03, Apple M6, MoltenVK, AGXG18G 362.5.1, engine ef0bb2bc, 2560×1440, layer on): Release
  0 warning, AppleClang `-Wdocumentation -Werror` clean over the 264 TUs including a touched file; `city` sunset, SSGI
  (22 FPS, under the 25 cap) — the land box 14.95 / 14.07 / 13.87 / 13.83 at +0.1 / 0.5 / 1 / 2 s against 13.82 at
  +8 s (+0.4 % at 1 s); TAA alone at 34 FPS 14.35 / 13.84 at +0.1 / 1 s against 13.60 (+1.8 % at 1 s); `sky-lab`,
  `relief` clean; 0 VUID, 0 `UNASSIGNED-`, 0 "Unable to compile", 0 `[Error]` in the four runs.
- **AMD** (LinuxB-PA 2026-11-03, RADV RENOIR iGPU, Mesa 26.0.8, engine ef0bb2bc, 1280×720, layer on, ScreenSpace
  only): Release 0 warning; `city` sunset, SSGI, the land box 20.5 / 15.4 / 14.4 / 14.1 at +0.1 / 0.5 / 1 / 2 s against
  13.8 at +8 s; TAA alone, 4 runs: three fast (14.4 at +0.1 s, +0.7-2.2 % at 1 s), **one slow** (17.3 / 16.1 / 15.1 at
  +0.1 / 0.5 / 1 s, +9.4 % at 1 s: about 27 frames per e-fold, the UNMARKED rate) — the run whose jump landed inside
  the capture (frame #0 still day) and whose `getStatus` 10 ms after `disable(IndirectDiffuse)` still showed the
  pending switch; Linux's jump inside a capture was fast (240.2 day → 15.6 at +0.1 s). Not explained; `sky-lab`,
  `relief` clean; 0 VUID, 0 `UNASSIGNED-`, 0 "Unable to compile" in the 8 runs.
- **AMD, round 2** (LinuxB-PA, engine fd84b011, the readout; 26 jumps in 2 launches, GI proven off before the
  first): 24 fast (+0.9-2.1 % at 1 s), 2 SLOW (+7.4 %) — and the slow ones are MARKED from frame #0 (26 and 51
  frames): no raise was missed. Round 3 (the same captures): exposure constant, the sky unchanged; the excess sits on
  the ambient-only surfaces (the sea 6.1 against 0.0, the quay, a tree) and decays at 0.97 a frame (TAA's normal
  blend), while the lamp-lit walls start DARKER and rise; the sea at frame #0 takes three discrete values over the 26
  jumps (0.00 ×19, 0.20 ×5, 6.1 ×2). Reading: one or two frames after the jump render the night sky and sun with the
  day IBL (Linux captured one: land 240, sea 21); TAA rejects day → that frame, but not its dark residue → night.
  The renderer now adopts an immediate IBL set in the frame that recorded it (owner decision 2026-11-03, graphics doc
  42 § The environment, point 7): Linux 0 such frame in 20 jumps (4 in 6 before). **But AMD's round 4 on it (engine
  7e8742ba, 25 jumps) is unchanged**: sea 6.15 once (slow, +9.5 %), 0.20 in 7, 0.00 in 16 — that reading was wrong
  for AMD. Round 5 (TAA off, 26 jumps): the sea 0.00 at every frame, the land flat — the residue lives in TAA's
  history, fed by a frame BEFORE the capture.
- **The unmarked frame, found** (Linux, RTX 3070 Ti, 2026-11-03, `temporalCapture(60, 5, "…setTimeOfDay(…, 0.95)")`,
  the jump inside the capture — ai-runtime-control § Temporal capture): with TAA off, 2 jumps of 3 show frame #5
  UNMARKED with the day sky (255) over a land already dimmer (238 against 251), then the night, marked, from #6. The
  sun's DirectionalLight was switched off LIVE (`CelestialClock::apply()` → `enable(false)`, main thread) and the frame's
  light lists read the live flag, while the sky, its IBL and the epoch follow with the next slot. TAA blended that frame
  at its stationary rate. **Fixed** (owner decision 2026-11-03): the enabled state is published per slot
  (`AbstractLightEmitter::publishedEnabled()`, scenes doc 16): frame #5 stays day (251.1), the night and its mark
  arrive together, TAA off and on, 0 VUID.
- **AMD round 6** (LinuxB-PA, engine 0389c34e, 25 night-frame jumps + 8 in-capture jumps at 40 FPS and 4 at 8 FPS, 0
  VUID): the 6.x level and the slow jumps are GONE (0 of 25); the 0.20 level remains (9 of 25). Two causes found:
  - **Frames in flight read the new IBL.** In-capture (TAA off), frames #3-#4 — SUBMITTED before the command ran —
    show the day sun and sky over a night ambient, IBL and reflections (land 224 against 251), unmarked, in 8 of 8;
    at 8 FPS (nothing pending on the GPU) they vanish. The engine has ONE bindless descriptor set (UPDATE_AFTER_BIND);
    `BindlessTextureManager::syncTextureSet()` rewrites the three reserved IBL slots in place while submitted frames
    still read them. The IBL ring protects the images, not the descriptors. **Fixed** (owner decision 2026-11-03,
    the variant chosen over ring slots per IBL set): one IBL group PER FRAME IN FLIGHT, written by that frame only,
    its base carried by the view block and each effect's per-frame block (graphics doc 06-6 § Reserved Slots). Linux:
    every reader exercised (`reflexion-debug` on both lanes, `forest`, `water-world`, `sky-lab`, `city`), 0 VUID,
    0 "Unable to compile"; the in-capture jumps clean (Linux has no pending frame to show the defect). **AMD round 7
    (engine 4a29d706): verified** — the in-capture jump (TAA off) clean in 8 of 8 (land 251 up to the first night
    frame, marked, at 13.4), the sea 0.00 at frame #0 in 26 of 26 TAA jumps (0.20 in 9 of 25 before), no slow jump;
    `sky-lab`, `forest`, `reflexion-debug` looked at; 0 VUID, 0 `SYNC-`.
  - **The lamps one slot late.** In 6 of 25 the first night frame, marked, is dark (land 7.8 against 13.4, TAA off
    too): `Core::logicsTask()` ran the application's logic (`onCoreProcessLogics()`, where `city`'s lamp rule runs)
    AFTER the scene's publication, so the lamps lit by it reached the next slot, while the sun the console switched
    off between two cycles was in this one. **Fixed** (owner decision 2026-11-03): the hook runs between the scene's
    logic and its publication (source-tree doc 02). Linux, 10 in-capture jumps, TAA off: the first night frame
    marked and at the night level (15.44) in 10 of 10, no dark frame (1 in 4 before); `labyrinth`, `sponza` load
    clean, 0 VUID. AMD round 7: 1 dark first-night frame in 26 TAA jumps (6 in 25 before), none in 16 in-capture
    ones — the console's exclusive access could still land BETWEEN the hook (the lamps checked against a sun still
    up) and the publication, the cycle taking the scene's shared lock twice. **Fixed** (owner decision 2026-11-03):
    `Scenes::Manager::withLogicCycle()` holds a cycle lock over the scene's logic, the hook and the publication, and
    `withExclusiveActiveScene()` takes it BEFORE its announcement (the cycle's shared accesses wait for announced
    writers: announced while queuing, the writer would wait for a cycle waiting for it); an exclusive access asked
    inside the cycle on its thread is a contract fault (traced, aborted). Linux: 15 jump commands, 0 hang, 0 dark
    frame, 0 VUID. AMD round 8 (eed27ab5, 26 jumps): no dark or rising first-night frame, the sea 0.00 in 25 of 25,
    the console's latency unchanged (setTimeOfDay median 8-9 ms, max ~20 ms, as before).
  - **The glossy lift before the night** (AMD round 7, TAA off, in-capture): day frames just before the night read
    251.3 against 251.0 on 1.9 % of the pixels — windows, a mirror-like object, the lower facade, warm-tinted. At
    40 FPS it is on frames #3-#4, recorded BEFORE the jump ran (frames in flight); at 8 FPS only on the frame just
    before the night, in 4 of 8. Likely the lamps' bulbs (their linked emissive material, synced at the publication,
    scenes doc 16) seen in reflections: a material has no render state slot (its flush may land one frame early), and
    the 40 FPS case suggests its uniform data is also rewritten under frames in flight — the class of data
    rewritten under pending frames (graphics doc 06-6 § Slots rewritten while frames are in flight). Not proven, not pursued.
  A second raise 0.1-1.3 s after a jump, clock stopped, in 6 of the 26 (the street lamps' switch, checked every
  logic cycle, is the likely source; not proven).
- The readout (Linux, RTX 3070 Ti, layer on, `city` TAA alone at 40 FPS): a parked capture 60 frames unmarked;
  three sunset jumps, each 26 frames marked then unmarked (the sky's raise, then the lamps' and the sun's one tick
  later), the land box 16.1 → 15.6 over the first 8 frames; the third jump landed inside its capture (frame #0 at
  144.6, already marked) and converged as fast; 0 VUID.
- Raises observed: `city` — the load, each signal change (every 6-8 s), each time-of-day jump (the sky's immediate
  cycle, then the lamps and the sun stepping one tick later); `labyrinth` — the dying lamp (`Animations::LampFlicker`,
  71 ↔ ~1200 cd) about 8 times a second.

> [!NOTE]
> **A flickering light marks** (owner decision 2026-11-03): a flicker IS a discontinuity, and TAA and the GI follow it
> sharply, as since 2026-11-01. In a scene with a flickering light on screen the marked variants run most of the time:
> no gain there, the look of today. A change nobody signals (an emissive material switched without a light)
> converges at the pre-2026-11-01 rate — TAA ~20 frames per e-fold, the GI's 6-frame cap: the accepted
> trade-off (owner decision 2026-11-03); a public `Scene` call raising the epoch comes only with a real case.
> A camera cut is no longer one of them: it is a VIEW discontinuity (below, 2026-11-22).

- **The peers on engine eed27ab5** (2026-11-04; the four commits 0389c34e, 3e484a60, 4a29d706, eed27ab5):
  macOS-PA (M6, the REDUCED bindless profile — 1212 descriptors, Cube[128]) Release 0 warning, every `.mm` /
  `.mac.cpp` against the trimmed headers, AppleClang `-Wdocumentation` over 417 TUs 0; Windows-PA MSVC 14.44 `/W4 /WX`
  Release and Debug 0 warning, the 17 `.windows.cpp` TUs; both: `reflexion-debug` (both lanes on the RTX),
  `forest`, `water-world`, `sky-lab` looked at, `city`'s in-capture jumps clean (day up to the first night frame,
  marked, at the night level), 0 VUID, 0 "Unable to compile"; the Intel UHD loads `reflexion-debug` clean. **The
  per-frame IBL groups cost nothing measurable** (Windows-PA, Intel UHD, `reflexion-debug`, layer off, idle, A =
  ef0bb2bc / B = eed27ab5 interleaved A B A B A B): TAA 4.51 → 4.51 ms, `SSGIEffect/internal` 13.91 → 13.88, the
  anti-lag 0.45 → 0.45, à-trous 3.93 → 3.90, SSR trace 8.39 → 8.32, the frame 44.80 → 44.79; ScenePass 9.35 → 9.44
  (B above A in the three pairs, ~1 %, under the 5 % bar). The same code measured 13.68 / 0.39 / 44.29 one day
  earlier: compare across days only interleaved.
  **An observation of 2026-11-04, no longer reproduced** (Windows RTX, RT lane, TAA OFF): after the jump the sea box
  (0, 560, 400, 720 at 1280×720) kept a slow tail, 2.6-3.0 at the first night frame down to ~0.1 over ~1.4 s, a
  diagonal line of specks on the water; the ray-traced reflections' own history was suspected, Linux's RT lane read
  0.0 there, and the item `rt-reflections-trail-after-a-lighting-jump` tracked it. Re-checked on the same machine on
  2026-11-24 (engine 74beadf5, `temporalCapture(N, 5, …setTimeOfDay(…, 0.95))`, N = 60 then 150, two jumps a case),
  the item closed:

  | reflections | first night frame | ≤ 0.05 after |
  |---|---|---|
  | RTR as selected | 0.23 / 0.24 | 94 / 100 ms |
  | `disable(Reflections)` | 0.38 / 0.73 | 157 / 1316 ms |
  | back to RTR | 0.18 / 0.38 | 66 / 533 ms |
  | `select(Reflections, SSREffect)` | 0.28 / 0.17 | never in 1.5 s (0.10) / 61 ms |

  The first night frame is about ten times lower than on 2026-11-04, and **what is left does not follow RTR**: it is
  as large or larger with the reflections off. The reflections' history was not its source. Amplified, it is still
  a diagonal line of specks along the quay wall's edge, the same with RTR, without reflections and with SSR — its
  cause is not looked for. ⚠️ In several of those night captures the sea box steps up later on its own (0.00 → 0.60
  → 0.73) and decays over about 60 frames with the TAA off: night events of the scene (signals, lamps), not the
  jump.

> [!NOTE]
> **One unexplained freeze, never reproduced** (Linux, 2026-11-03, during the contract's validation): in a `labyrinth`
> GI-noise run (layer on, TAA off), right after `PostProcess.setLightingMode(ScreenSpace)`, the log stopped for good —
> the logic thread's per-tick probe lines too — and the instance had to be killed; its logs were overwritten. Not
> reproduced in 24 lane switches (layer on and off) and 12 full GI-noise runs under a stall watchdog. The probe of that
> build traced while holding `LightSet::m_lightsAccess` (removed since). If it comes back: `gdb -p <pid> -batch -ex
> "thread apply all bt 30"` before killing, and keep the log.

> [!WARNING]
> `labyrinth`'s GI noise runs vary from launch to launch (the dying lamp's flicker inside the 16-frame window: max
> ~189, the level dips — RTGI 14.8-18.0 in 3 runs of 14, SSGI 19.3 / 21.5 in 2 of 13). Compare its median over several
> runs, never one run.

### The VIEW discontinuity — a frame without a past (owner decision 2026-11-22)

**Why.** The mark above says the LIGHTING stepped: the histories still describe this view and must converge fast. A
camera cut (`Scene::switchToCamera()`) or another scene is something else: the previous frame is another picture, and
no history describes this one. Until 2026-11-22 nothing said so — the view matrices' frame history "does not signal
validity" — and the first frame of a cut was streaked from edge to edge: the velocity buffer measured the jump from
the previous camera, the motion blur walked it (projet-alpha's `city`, a car's chase camera cut to its cockpit camera
at 13 m/s: that frame differed from the next by 16.9 / 255 on average, the following ones by 0.6-0.8).

**The signal** is the view matrices' own (they own the frame history):
- `ViewMatricesInterface::breakFrameHistory()` — the PRODUCER. `RenderTarget::Abstract::onInputDeviceConnected()` calls
  it when another source feeds the target (data only: a counter of the view's logic state, `DataState::viewEpoch`,
  published with the matrices — so the break lands on the very frame that first renders the new view).
- `ViewMatricesInterface::latchFrameHistory(readStateIndex, broken)` — RENDER THREAD, once per frame, from
  `Renderer::latchTemporalDiscontinuity()` (before `Scene::prepareRender()` and the chain): the history continues
  when a frame was archived, its epoch is the frame's, and the caller does not say otherwise (`broken`: another scene
  than the previous frame's). When it does not, the PREVIOUS matrices become the frame's own — no camera motion.
- `frameHistoryContinues()`, read by the effects through `FrameView::frameHistoryContinues()`.
- `Renderer.temporalCapture` writes it per frame (`"viewDiscontinuity"`), beside `"temporalDiscontinuity"`.

**The consumers** drop what they accumulated, for that frame (each keeps its own way of starting over):

| Consumer | On a frame without a past |
|---|---|
| `TAA` | `m_historyValid = false`: the input passes through, the history restarts |
| `GIDenoiser` (`updateFrameData()`: RTGI, RTR, SSGI) | `m_historyValid = false`: as after its creation |
| `VolumetricLight` | `m_historyValid = false`: the previous mask is not blended (else it is reprojected, § 06) |
| `DepthOfField` | `m_focusValid = false`: the focus snaps to this view's subject instead of racking from the other's |
| `MotionBlur` | passes the frame through: its velocity measures nothing |

`ToneMapping` keeps its adaptation on purpose: two cameras of one scene meter the same light.

⚠️ **Zero camera motion is not enough for the motion blur.** With the previous matrices equal to the frame's, what
RIDES with a moving camera (a car's cabin seen from its cockpit) carries its whole world speed against a camera that
"did not move": measured, the cut frame at 13 m/s was still soft (mean gradient 4.19 against 7.96 for the next ones,
15.8 / 255 from the next) while a cut of the parked car was already clean (0.58 against 0.55). Hence the pass-through.

**Measured** (projet-alpha `city`, Linux RTX 3070 Ti, window-less 1280×720, validation layers on, 0 VUID, clean exit;
`temporalCapture(12, 4, "Core.InputManagerService.keyPress(67, 0)")`, the mark on exactly ONE frame each time):

| Cut | The cut frame against the next | The following frames among themselves |
|---|---|---|
| Parked, chase → cockpit | 0.57 / 255, gradient 8.38 → 8.29 | 0.54-0.57 |
| Parked, cockpit → bonnet | 0.99, gradient 12.09 → 11.90 | 0.88-0.95 |
| 13 m/s, chase → cockpit | 0.68, gradient 8.94 → 8.62 (before the fix: 16.9, gradient 3.55 → 4.7) | 0.70-0.90 |
| 13 m/s, cockpit → bonnet | 18.8, gradient 12.03 → 5.85: the ONE frame without motion blur, then the road's smear | 13.6-18.7 |

**The three OS** (2026-11-22, engine 0afa7ad5, the same captures; 0 VUID and a clean exit everywhere):

| | The mark | The marked frame |
|---|---|---|
| Windows (RTX 3500 Ada, MSVC 14.44, Release and Debug 0 warning) | one frame, parked and at 13.07 m/s | sharp; 1.18 / 255 from the next parked (the following ones 1.15-0.90), 1.00 at speed (0.99-1.27) |
| macOS (M6, MoltenVK 1.4.2, Release 0 warning, `-Wdocumentation` clean) | one frame, parked and at 13.68 m/s | sharp; 2.71 / 255 from the next parked (2.48-1.89: the exposure adapting, 60 ms a frame), 1.22 at speed (1.21-1.48) |

The differences from one frame to the next are each machine's own floor for that view (the auto-exposure adapts after
a cut: the two cameras do not frame the same light), never the streak of before (16.9).

**The scene switch** (`!sameScene`): on Windows, where the smear had been seen once in October, `--load-demo default`
then `Stage.loadDemo("sponza")` (answered after 3.54 s), ten screenshots in a row and one 6 s later: all sharp. The
first frame of the new scene cannot be captured by `temporalCapture` (the load outlasts any capture), so its mark was
read on no OS: the switch is covered by construction, and by those eleven frames.

References: § 06 (the TAA resolve), § 16 (the anti-lag), § 41
(the FAST forms), graphics doc 42 § The environment.
