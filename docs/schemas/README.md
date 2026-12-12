# docs/schemas/ — the interactive plans, for a human reader

This directory holds the engine's **interactive plans**: one self-contained HTML page per subject, opened in a browser
straight from the checkout.

## Why it exists (owner, 2026-11-29)

A human needs something VISUAL to understand the engine and its components, to take decisions, and to see what can be
improved in a concept as a whole. These pages give that global view. The details of implementation and of code are
left to the other documents (`docs/`, the `AGENTS.md` network) and to the generative AI that reads them: a plan shows
how a thing works and what feeds it, never how each line is written.

Plans are added here as the engine grows, one subject at a time.

## The plans

| Page | Shows |
|---|---|
| [`lifecycle-map.html`](lifecycle-map.html) | One run of the engine: every service and thread over time, the dependency graph replayed step by step, the threads and their synchronization points, two data flows, each service's internals, the open points. |
| [`mcp-map.html`](mcp-map.html) | The MCP server: the path of a call from an AI client to a command and back, across the network thread and the main thread; one command declaration read by four readers; what the application brings (identity, guide, objects, commands); the patterns for dynamic content; the checklist to expose a final application; what is set aside. |
| [`mcp-in-an-application.html`](mcp-in-an-application.html) | MCP in a final application, around the server: who decides whether it is open and where (the engine's defaults, the application's configuration, the user's settings, a launch argument, the live switch); the server, its discovery file and an AI client's relay across the application's launches, a crash included; the relay's states and answers; the registration with Claude Code and Claude Desktop and where its outcome goes; what differs per OS; the trust boundaries, each with what it does not stop; the shipping checklist; the open points. |
| [`frame-path.html`](frame-path.html) | The path of a frame, from the scene graph to the presented pixel: every stage in order on the logic and rendering threads (the internal-target path and the direct one); the images a frame writes and reads, with their formats and computed sizes; what a setting, the scene or the camera adds or removes; the threads and where a frame waits; the open points. |
| [`gpu-memory.html`](gpu-memory.html) | Where the GPU memory lives and where it moves, MEASURED with the memory families ledger: what is resident by family in eleven scenes (and one on a 16 GB unified-memory machine), when each family is allocated in a run, what moves once a scene is loaded (allocations created and freed, uploads, CPU writes), the path of one allocation from its family to the report, the open points. |
| [`lighting-lanes.html`](lighting-lanes.html) | The lighting family and its two lanes: the four lighting slots in chain order and who occupies each in the screen-space and the ray-traced lane (what it reads, how it is composed and denoised), how the lane is chosen at launch, live and every frame (residency, the per-concept gates, the fallback), what each lane costs MEASURED in seven scenes (and what the traced lane costs while unused), what the lanes share, where a new effect plugs in, the open points. |
| [`photometric-chain.html`](photometric-chain.html) | The photometric chain, from the scene's nits to the screen's codes: the stages in order (sources, the pre-exposure latch, the half-float scene colour, the world caches, the lens, the metering, the exposure, the tone curve, the display effects, the swap chain) and a value followed through them; where light is lost (every window, clamp and rounding, MEASURED in seven scenes); who honours the units (every light, sky, emissive and importer, with its verdict); manual or auto exposure (MEASURED: the authored triad against the meter); the tone curve, the swap chain and where an HDR output would plug in; the open points. |

## Rules of a plan

- **For a human, visual first**: diagrams one can click, a detail panel beside them, short sentences. A wall of text
  belongs in `docs/`, not here.
- **Engine only, and PUBLIC**: an application appears as the engine's plug points, never by a private name.
- **English**, like everything in the repository.
- **A complete HTML document**, with no build step and no dependency but the web fonts (the system fonts take over
  offline). It follows the page it stands beside: the same colour tokens, light and dark, the same layout (a sticky
  tab bar, the views, a detail drawer), usable at phone width.
- **Drawn from a DATA section** in its script: a content change edits that data, never the drawing code.
- **From the code, never from memory**: a code reference is a SYMBOL (file + function), never a line number; the
  links open the file in the checkout, or on GitHub when the page is read from elsewhere.
- **A plan that drifts teaches the wrong engine**: a change to what a plan shows updates its data in the same session,
  and the date in its header.
- A new plan gets a row here and an entry in `docs/agents/11-7-documentation-index.md`.
- **Kept by the AI agents, with the code**: a change to what a plan describes updates the plan in the same session,
  exactly as it updates the `.md` documentation. The procedure, the checkers and the screenshot tool live in the
  testbed's `engine-schemas` skill (`.claude/skills/engine-schemas/` of projet-alpha).
