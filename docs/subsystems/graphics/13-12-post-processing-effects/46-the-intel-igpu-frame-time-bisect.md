## 12. Post-Processing Effects

### The Intel iGPU's frame time, October to November 2026 — a bisect, and what became of each cost

**Why.** A report said a Windows Intel Raptor Lake iGPU rendered `reflexion-debug` at "~47 FPS in October, 20 today".
The premise was false: the ~47 FPS were `sky-lab` captures attributed to `reflexion-debug` (a DST night, when a local
hour happens twice). The October 25 tree (engine 29077468, base f00c579), built and run on the same machine and driver
(Intel 32.0.101.7088, unchanged since October), gave `reflexion-debug` **21.7 FPS (43.2 ms GPU) then, 19.8 FPS
(47.2 ms) on 2026-11-02: +9 %, not ×2**; `sky-lab` ~45 FPS both times.

**The bisect of the +4 ms** (Intel, 1280×720, validation layer off, 3 launches per point, medians of
`Core.RendererService.getGPUTimings()`; 2026-11-02, four rounds; ~3.7 ms of the 4 attributed):

| Cost | Engine commit | Intel | RTX 3070 Ti | What became of it |
|---|---|---|---|---|
| SSGI +0.73 ms | e64e67da: the matrix view reconstruction at every march step | 13.35 → 14.08 | +0.02 | FIXED by the FAST forms, two pipeline variants: SSGI 15.17 → 14.55 ms on the Intel ([§ 41](41-the-view-reconstruction-one-matrix-path-from-depth-to-position.md), The FAST forms) |
| SSGI +0.41 ms | f85402e1: the light-face test, one material-properties fetch per hit | 14.21 → 14.62 | +0.075 | ACCEPTED by the owner on 2026-12-19, the cost of a quality feature ([§ 42](42-emission-in-the-indirect-diffuse-a-light-s-face-never-re-emits.md)) |
| GI anti-lag +0.83 ms | e2a7320e: the 5×5 pooled detector (`GIDenoiser/antiLag`, a CHILD of `SSGIEffect/internal`) | 0.378 → 1.212 | 0.08 → 0.14 | a cheaper sampling regressed the shimmer, refused ([§ 16](16-gidenoiser-the-shared-gi-temporal-denoiser-component.md)); then run only on the frames a discontinuity marks: 1.21 → 0.39 ms ([§ 43](43-the-temporal-discontinuity-contract.md)) |
| ScenePass +0.77 ms | 33df4a4a: the direct lights' geometric specular antialiasing (29a923b8, the IBL and the clear coat, +0.04) | 8.47 → 9.24 | — | ACCEPTED by the owner on 2026-11-02 (the directional passes) and 2026-12-19 (the point and spot passes, −0.32 ms when stubbed): engine `docs/caution-points.md` § the direct specular's geometric antialiasing |
| TAA +0.92 ms | 3c25c355: the large-change test | 4.57 → 5.49 | 0.20 → 0.30 | run only on the frames a discontinuity marks: 5.48 → 4.52 ms ([§ 43](43-the-temporal-discontinuity-contract.md)) |

The bisect is closed (2026-12-19): every cost is fixed, moved behind the temporal-discontinuity contract, or accepted
by the owner. The remaining ~0.3 ms of the +4 ms were never attributed.

**⚠️ Traps met on the way.**
- A capture's unix-second stem is UTC: on a DST night a local hour happens twice. Match a capture to its run by its
  metadata (camera, exposure), never by the hour alone.
- An October projet-alpha tree builds against a later engine with ONE patch only, up to the engine of 2026-11-02: the
  `Paladin.cpp` `nonEmissiveMaterialNames` initializer (engine 861a7d64). Past engine ~6f2a930f a later base is needed
  too (base e31c56b).
- A per-call uniform branch in a march loop cost the Intel +0.85 ms ([§ 41](41-the-view-reconstruction-one-matrix-path-from-depth-to-position.md)).
- A modest GPU feels a pure-arithmetic or a per-pixel-derivative cost that a large one does not show at all: measure
  a shading change on the Intel iGPU (Windows) before calling it free.
