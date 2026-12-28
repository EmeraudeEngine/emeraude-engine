---
id: fire-and-explosion-volumes
title: Fire and explosions as emissive volumes, with the style as a parameter
status: open
priority: unranked
scope: Graphics (Effects/Atmosphere, Photometry), Scenes/Component
opened: 2026-12-24
tags: [participating-medium, hdr, fire, explosion, procedural]
---

# Fire and explosions as emissive volumes, with the style as a parameter

> [!IMPORTANT]
> **Owner decisions (2026-12-24), do not re-litigate:**
> - **Volumes first**: a fire or an explosion is an emissive participating medium carried by an entity and marched,
>   the way the clouds are. Flipbooks baked from those volumes come later, for crowds and for distance.
> - **The style is a parameter**: realistic and filmic is the preferred default, but an arcade look and a painted
>   look must come out of the same code — an engine must be able to change its style, it does not produce realism
>   only.
> - **The sprites are NOT replaced**: they stay, as one of the styles. Their look has its own item
>   (`fire-particles-show-blocky-red-squares-at-their-edge`); what they owe the traced shadow and occlusion rays too
>   (`ray-types-have-no-visibility-mask`).
> - **The tone mapper is its own item** (`tone-mapper-never-desaturates-highlights`).
> - **One march for every local medium** (clouds, flames, smoke): the cloud family rises one level — a medium volume
>   — with one registry and one pass integrating them all, so that smoke in a cloud, a fire seen through a cloud and
>   the shafts or the flare behind smoke are right by construction. The clouds' picture and cost must stay within the
>   noise in a scene without fire: re-measured.
> - **The first lot's generator is procedural, in the shader**: temperature and density computed at every step from
>   parameters (a flame profile, a sphere that swells and cools, a rising noise) — no texture per effect, live from
>   the console and MCP, the three styles by parameters. The source stays an interface a simulation can plug into
>   later.
> - **Lumens first**: the author gives a luminous power, as for every light; it scales the volume's emission and
>   drives the companion light (colour, power, flicker in step); the volume is that light's face for the indirect
>   diffuse. The temperature sets the colour only.
> - **One component per phenomenon**: a family level for combustion (emission ramp, lumens, light link, style), then a
>   flame (permanent) and a blast (a duration, an evolution); smoke is the cooled part of both. Names proposed and
>   accepted with that choice: `FlameVolume`, `BlastVolume`, beside `CloudVolume`.
> - **The names** (the engine already says "medium": `AtmosphericMedium`, `WaterMedium`): the common level is
>   `Component::AbstractMediumVolume`, the combustion level `Component::AbstractCombustionVolume`; `CloudSet` becomes
>   `MediumVolumeSet`, the pass `VolumetricClouds` becomes `VolumetricMedia`, the slot `EffectSlot::Clouds` becomes
>   `EffectSlot::LocalMedia`. `CloudShapeResource` and `CloudShadowMap` keep their names: they are the clouds' own.
> - **Two quotas in one array: 32 clouds and 32 combustion volumes.** A battle never evicts a cloud, nor the reverse;
>   past a quota the visible, nearest volumes are kept. Up to 64 box tests per pixel instead of 32: to measure.
> - **The emission ramp travels as an atlas**: one small HDR texture, one row per ramp (256 texels) — the black body
>   is a row computed at start, an artist's ramp is a gradient (colours and nits) written into another; a volume
>   carries its row. One fetch per step.
> - **No setting is renamed**: `Core/Graphics/PostProcessing/Clouds/*` stay and concern the clouds only
>   (`Clouds/Enabled` switches the clouds off, nothing else); the fire gets `Combustion/Enabled` and
>   `Combustion/StepCount`. The pass runs as soon as one of the two families is present and enabled.
> - **An object of a scene can switch between the sprite and the volume** (2026-12-25): the engine keeps both usable side by
>   side, for the same fire or blast, at the same size and with the same luminous power; the switch itself belongs to the
>   application's actors.
> - **The black body keeps its real contrast, with a knob** (2026-12-25): the luminance follows the real law by default (a rim at
>   1000 K is almost black beside a core at 2000 K); one contrast value per volume softens it for a filmic or an arcade look.
> - **An artist's ramp is a named file** (2026-12-25): a small JSON resource of the data stores, shared by several fires, edited
>   without a build. No second way through the code.

## Why

(The fire has its volume since 2026-12-25, graphics doc 49; its sprite stays as one of the styles; the explosions since 2026-12-26, graphics doc 50.)

The testbed's fire and explosions are LDR pictures (64 × 64 texels, 16 colours for its `fire001`) multiplied by one
constant in nits (5 000 for the fire, 100 000 for the explosions): no dynamic range inside the flame, the whole of it
above the tone mapper's shoulder — "burnt", in the owner's word. Their luminance (nits, constant over the animation)
and their light's power (lumens, under an envelope) are two hand-set numbers nothing ties: an explosion keeps its
100 000 nits to its last frame while its flash has faded. And for the indirect diffuse such a sprite is a free emitter
next to its own point light: counted twice (graphics doc 13-12 § 42).

## The model proposed — each point is confirmed with the owner lot by lot

- **The data is a temperature and a density** (soot, smoke), never a colour. The radiance is an emission RAMP read at
  the temperature, in nits. The physical ramp is a black body: its chromaticity exists (`Graphics/Photometry.hpp`,
  `linearColorFromTemperature()`), but only from 1667 K and without the luminance — a flame needs ~800 K upward and
  both. An artist's ramp gives the painted styles.
- **One authoring quantity, the luminous power in lumens**: it scales the emission and drives a companion light (the
  beam and its line light, graphics doc 36); the volume is that light's face for the indirect diffuse (§ 42).
- **Out of the TLAS.** The traced and the screen-space reflections march the media along the reflected ray from the
  SAME description (the `Effects/Shared/MediumVolumeGLSL.hpp` rule: one file, one layout).
- **What exists to build on**: `Scenes::Component::CloudVolume`, `Scenes::MediumVolumeSet`, `VolumetricMedia` (boxes placed
  as entities, the union march — it already keeps a base step per hit, so volumes of very different sizes share a
  ray —, the transmittance handed to the shafts and the flare), the scene-driven slots of `EffectSlot`, the 3D bucket
  of the bindless set, the base's Worley noise.

## Parity (Unreal Engine 5, Unity)

- Unreal: Niagara flipbooks baked from a fluid simulation (the common practice), Niagara Fluids and Heterogeneous
  Volumes for hero volumes. Unity: VFX Graph flipbooks with six-way lighting (2022.2 and later), its volumetric
  outputs.
- ⚠️ A procedural motion (noise and an analytic evolution) stays BELOW a baked simulation on the richness of the
  motion (vortices, a rolling fireball). To be stated at every lot; this item does not close on that gap without the
  owner's decision.
- Cost reference, RTX 3070 Ti at 2880 × 1620: the cloud march, 1.8 ms on `forest`'s opening view and 5.3 ms with the
  camera inside a cloud. A 4 m fire at 1280 × 720: 0.4 to 0.9 ms from 5.5 to 1.5 m (graphics doc 49 § Cost and proof).

## What remains

- [x] **Lot 1, the family — not one pixel of a cloud changes.** Written and proven on the three systems on 2026-12-25:
  - [x] `Component::AbstractMediumVolume` holds what a cloud shares with a flame: the unscaled box and its
    render box, joining and leaving the scene's set (`createOnHardware()` / `destroyFromHardware()`: a cloud registers
    its shape there, a procedural flame has nothing to register). `CloudVolume` keeps its shape and its `Look`;
  - [x] the entity announces a medium volume the way it announces a light — one notification per concrete class
    (`AbstractEntity::linkComponent()` dispatches on the exact class UID) — and the set keeps the family pointer;
  - [x] `Effects/Shared/MediumVolumeGLSL.hpp` is the ONE description of a medium volume; the Beer shadow map reads the
    same file (`MediumVolumeSet::recordShadowMap()` calls the pass's gather);
  - [x] the gather keeps the clouds in view, the nearest ones past the quota (graphics doc 13-12 § VolumetricMedia,
    *Which clouds are drawn*);
  - [x] the protocol follows the names: `requiresMediumVolumes()`, `mediaTransmittanceTexture()` and its consumer hooks
    (`VolumetricLight`, `LensFlare`, `StarField`), `Renderer.cpp`'s `sceneMediumVolumeSet()`;
  - [x] proof on Linux: `forest` and `terrain`, the clouds' noise and the sun frozen, not one pixel of a cloud changed; the
    pass 12 to 17 % cheaper on `terrain`, the same on `forest`; 0 `VUID-`; past a quota lowered to 8, the nearest clouds
    are the ones kept (`docs/rundb/2026-12-25-rtx-3070-ti-medium-volume-family-clouds-before-after.md`); the pictures again on
    top of the perceptual quality factor (`…-medium-volume-family-on-the-quality-factor.md`); `forest` unloaded then loaded
    again, 0 `VUID-`;
  - [x] the two other systems: build, `forest` and `terrain`, 0 `VUID-`
    (`docs/rundb/2026-12-25-multi-medium-volume-family-validation.md`).
- [x] The second quota and the march of a medium that emits (2026-12-25, with the flame): the flames have a march of their own, the
  clouds' path is left as it is.
- [x] Lot 2, the emission ramp:
  - [x] the black body from 800 K to 6500 K with its luminance, the contrast, an artist's ramp from a file (2026-12-25, graphics
    doc 48, base source-tree doc 39);
  - [x] the texture of the ramps and the lumens → emission (2026-12-25, with the flame).
- [ ] Lot 3, the flame:
  - [x] written and proven on Linux on both lanes (2026-12-25): graphics doc 49;
  - [x] macOS and Windows: build, 0 `VUID-`, the cost (2026-12-25);
  - [x] the lines the temporal anti-aliasing drew across the flame, found by those two runs, corrected and proven on Linux (graphics doc
    13-12 § 06);
  - [x] that correction on macOS and Windows (2026-12-25);
  - [ ] AMD; the cost at 1440p.
- [ ] Lot 4, the explosion:
  - [x] written and proven on Linux on both lanes (2026-12-26): graphics doc 50 — the field, the march, the companion light, the preset files,
    the live commands, the preparation while the scene loads;
  - [ ] the cost on a machine at rest (the table of doc 50 § Cost was taken with a desktop's applications open), recorded in `docs/rundb/`;
  - [x] macOS and Windows (2026-12-26): 0 warning, 0 `VUID-`, the cost (doc 50 § Cost, two runs in `docs/rundb/`);
  - [x] the two corrections which came out of those runs (doc 50 § *Two explosions which overlap*), checked on both (2026-12-26);
  - [ ] one barrel costs a fifth more at 1 s since then, on the three machines: find the cause;
  - [x] the first explosion no longer freezes the picture (owner decision 2026-12-26: built in the background, the first instants of an unannounced one
    may not show): 656 ms to 21 or 31 on the RTX 3070 Ti, caches empty (doc 50 § *The first explosion*);
  - [x] the same checked on macOS (2026-12-26): 884 ms to 127, caches empty; the 115 ms left are the first lamp's shader (item
    `logic-stalls-on-runtime-pipeline-compile`);
  - [x] the same checked on Windows (2026-12-26): 168 ms to 8, the driver's cache not empty;
  - [x] an explosion follows the surface it bursts against, found by itself: a ground, a slope, a wall, a ceiling, or nothing in the air (owner request
    2026-12-26; doc 50 § *The surface it bursts against*). Proven on Linux on both lanes;
  - [x] the same on macOS and Windows (2026-12-26): the ten surfaces found, 0 `VUID-` (two runs in `docs/rundb/`);
  - [x] the sparks, welding sparks and embers (owner choice 2026-12-26: both), computed from the age of the explosion instead of the engine's particles
    (doc 51). Proven on Linux;
  - [x] the same on macOS and Windows (2026-12-26): the same pictures, 0 `VUID-`, no cost to be seen at rest (two runs in `docs/rundb/`);
  - [x] the cost of an explosion with its sparks on the RTX 3070 Ti at rest (2026-12-27): none to be seen;
  - [ ] the dotted pattern on the edges of the jets in the flash (doc 50 § Known gaps): find its cause;
  - [ ] several explosions at once: reduced together since 2026-12-28 (doc 50 § *Several explosions at once*). Left: the same measure on the Apple M6, whose frame took 21.2 ms at 200 ms before
    (run `2026-12-27-apple-m6-five-overlapping-explosions`). Not under 16.7 ms: a default of 2 volumes on macOS is the fallback, the owner's choice;
- [ ] Lot 6, the lit smoke (owner, 2026-12-26: a grid of light per explosion, on a filmed mock-up; doc 52):
  - [x] the lamps, the sun, the fire and the other explosions light the smoke and the dust, the smoke shades itself. Proven on Linux on both lanes;
  - [x] the same on macOS (2026-12-26, a run in `docs/rundb/`);
  - [x] the same on Windows (2026-12-26, a run in `docs/rundb/`);
  - [x] its cost on the RTX 3070 Ti at rest (2026-12-27): 0.12 ms at most;
  - [x] the shadow of the smoke on the ground and the walls, for the sun and the lamps (doc 52 § The shadow of the smoke). Look accepted by the owner on two films, by day
    and by night, 2026-12-26;
  - [x] its cost on the RTX 3070 Ti at rest (2026-12-27): 0.1 ms for one, 2.9 for eight in full fire (doc 52 § Cost);
  - [x] the same shadow on macOS (2026-12-27, a run in `docs/rundb/`): 6.5 ms for eight in full fire;
  - [x] the same shadow on Windows (2026-12-27, a run in `docs/rundb/`), both lanes: 2.7 ms for eight in full fire;
  - [x] the weave of the march in the smoke and the dust (2026-12-26): nine reduced rays read back instead of four (doc 52 § The weave of the march);
  - [x] the same on macOS (2026-12-26, a run in `docs/rundb/`): no cost to be seen;
  - [x] the same on Windows (2026-12-26);
  - [x] its cost on the RTX 3070 Ti at rest (2026-12-27): counted in the 0.12 ms of the lit smoke;
  - [ ] the very faint grid of 8 pixels left in the dust nearest the camera (doc 52 § Known gaps).
- [ ] Lot 5, the reflections (owner, 2026-12-27: the real formula, marched along the reflected ray, both lanes; doc 53):
  - [x] the flames and the explosions in the mirrors, the windows and the car bodies, out of the view too. Proven on Linux on both lanes;
  - [x] its cost on the RTX 3070 Ti: 0.3 ms at most;
  - [x] the same on macOS (2026-12-27, run `2026-12-27-apple-m6-fire-in-the-reflections`: 0.3 ms at most);
  - [x] the same on Windows, both lanes (2026-12-27, run `2026-12-27-rtx-3500-ada-fire-in-the-reflections`: 0.3 ms);
  - [ ] the clouds in the reflections, by the same way (optional).
- [ ] Lot 7, the light version (owner, 2026-12-27: filmed by the engine itself at load; the 4 largest on screen stay volumes, the others are films; doc 55):
  - [x] the films, the choice, the fade, the lit card, in the picture and in the reflections. Proven on Linux on both lanes;
  - [x] its cost on the RTX 3070 Ti at rest (2026-12-27): eight cost about what four do (doc 55 § Cost);
  - [x] the same on macOS and Windows (2026-12-27, runs `2026-12-27-apple-m6-films-of-the-explosions`, `2026-12-27-rtx-3500-ada-films-of-the-explosions`): choice, fade, stall and cost hold, 0 `VUID-`;
  - [x] the ring of dust of a film was wrong from 7 to 9° above, seen by both systems: the dust is marched live beside the film (owner, 2026-12-27; doc 55 § The dust, marched). Proven on Linux on both lanes;
  - [x] the live dust on macOS and Windows (2026-12-27, runs `2026-12-27-apple-m6-live-dust-and-lit-smoke`, `2026-12-27-rtx-3500-ada-live-dust-and-lit-smoke`): the full ring from three heights, 0 `VUID-`.
- [ ] The motion gap against a baked simulation (§ Parity) is stated at each lot and goes back to the owner.

## ⚠️ Traps

- **Never one resource per EVENT** (the beams' leak, graphics doc 33 § Traps): an explosion must cost a component and
  one entry of a block, nothing that stays in a store.
- `MaxCloudVolumes` is 32 and a pixel keeps 8 hits: a battle needs a budget and a fallback. ⚠️ Past a quota a volume
  vanishes at once: a fade is needed as soon as a demo reaches it.
- An auto-exposed frame settles nothing about a bright emitter (graphics doc 13-12 § 35).

## References

- S. Hillaire, *Physically-based & Unified Volumetric Rendering in Frostbite*, SIGGRAPH 2015 (absorption, scattering,
  emission and phase as one medium).
- Fuller, Krishnan, Mahrous, Hamann, Joy, *Real-time Procedural Volumetric Fire*, I3D 2007.
- A. Dunn, *Realistic Volumetric Explosions in Games*, GPU Pro 6 (2015).
- Nguyen, Fedkiw, Jensen, *Physically Based Modeling and Animation of Fire*, SIGGRAPH 2002; Fedkiw, Stam, Jensen,
  *Visual Simulation of Smoke*, SIGGRAPH 2001.
- K. Lozar, *Frame Blending with Motion Vectors* (2015) — the flipbooks of the later lot.
- Unity, Visual Effect Graph manual, "Six-way lighting"; Epic Games, Unreal Engine documentation, "Heterogeneous
  Volumes".
