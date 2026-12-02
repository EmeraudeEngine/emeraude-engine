---
id: schemas-interactive-plans-programme
title: Interactive plans for a human — the engine's programme
status: open
priority: unranked
scope: docs/schemas
opened: 2026-11-29
tags: [docs, schemas]
---

# Interactive plans for a human — the engine's programme

## Why

`docs/schemas/` holds the plans a HUMAN reads to understand the engine, decide and see what to improve
(`docs/schemas/README.md`). Two exist: the lifecycle map and the MCP map. The owner asked for more (2026-11-29) and
approved this list of subjects, with one rule: **one plan at a time, each one read by the owner before the next** —
a wrong plan is worse than none, and each plan will bring decisions that change its neighbours.

## What remains

The path of a frame (`frame-path.html`) and the GPU memory (`gpu-memory.html`, measured with the memory families
ledger) were approved by the owner on 2026-12-01 ("le plan est génial ! J'adore"). Next in the order agreed, then to
be ranked by the owner:

1. **The lighting family and its two lanes** — screen space and ray tracing, who occupies which slot, what switches live.
    WRITTEN 2026-12-01 (`lighting-lanes.html`, costs measured: run `docs/rundb/2026-12-01-rtx-3070-ti-lighting-lanes-cost.md`),
    awaiting the owner's reading; the owner asked it to support four decisions: what is worth its cost, the choice of
    the lane, what the lanes share, where a new effect plugs in.
2. The photometric chain — from the scene's nits to the screen: exposure, metering, tone mapping, HDR.
3. Shadows — cascades, classic maps, traced shadows, and who chooses which.
4. The lifecycle of a resource — request, asynchronous load, dependencies, upload, release.
5. Saphir — how a material becomes a shader, then a pipeline.
6. The scene graph — entities, nodes, components, and what each thread reads of it.
7. The physical sky — celestial clock, atmosphere, bodies, and the lighting derived from it.
8. Physics — one simulation step, from contact detection to integration (the algorithms of the foundation are
    linked, not redrawn).
9. Audio — from a source to the mix, and the link with the recorder.
10. Inputs — from the system event to the action, between the window, an application's UI and the game.
11. Settings — where a value comes from, when it is read, what is re-read live and what only at launch.

Each plan: written from the CODE (read it first; a document is a lead, not a source), drawn from a DATA section, in
the lifecycle map's visual language, checked and looked at, then a row in `docs/schemas/README.md`, an entry in
`docs/agents/11-7-documentation-index.md` and `src/AGENTS.md`. Delete a line here when its plan is approved; delete
the file with the last one.

## ⚠️ Traps

- **Cost before reading**: the lifecycle map took seven read-only agents (about 900 k tokens). Give the owner the
  estimate of a plan before fanning out; the heavy ones are 1, 5 and 6.
- Ask the owner what each view must let them DECIDE before drawing: the visual language is given, the views are not.
- Engine only, public: an application appears as the engine's plug points, never by name.
- A plan is kept true by every later session: do not draw what will change next week without saying so on the page.

## References

- `docs/schemas/README.md`, `docs/schemas/lifecycle-map.html`, `docs/schemas/mcp-map.html`
