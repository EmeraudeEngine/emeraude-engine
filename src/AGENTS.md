# Core Framework Components


Context for the base components at the root of src/ in Emeraude Engine.


## Where the content is (router)

> ⚠️ This file is a ROUTER since 2026-09-27: its sections were moved VERBATIM to
> `docs/subsystems/source-tree/`, one file per topic (a very large section is a folder, one file per
> sub-topic). **Read only the file(s) matching the task** — never the whole folder. A reference
> elsewhere to "`src/AGENTS.md` § <Section>" means the row of that title below.

| Section | File | Size |
|---|---|---|
| Overview | [`docs/subsystems/source-tree/01-overview.md`](../docs/subsystems/source-tree/01-overview.md) | 1 KB |
| Main Components | [`docs/subsystems/source-tree/02-main-components.md`](../docs/subsystems/source-tree/02-main-components.md) | 35 KB |
| Development Patterns | [`docs/subsystems/source-tree/03-development-patterns.md`](../docs/subsystems/source-tree/03-development-patterns.md) | 4 KB |
| Critical Points | [`docs/subsystems/source-tree/04-critical-points.md`](../docs/subsystems/source-tree/04-critical-points.md) | 1 KB |
| Subsystem Integration | [`docs/subsystems/source-tree/05-subsystem-integration.md`](../docs/subsystems/source-tree/05-subsystem-integration.md) | 1 KB |
| Additional Documentation | [`docs/subsystems/source-tree/06-additional-documentation.md`](../docs/subsystems/source-tree/06-additional-documentation.md) | 1 KB |
| Dedicated threads stop through a `std::stop_token` (every `Base::Thread` owner, the `Core` loops' `m_loopsStop`, the defects found; Oct 2026) | [`docs/subsystems/source-tree/07-dedicated-threads-stop-tokens.md`](../docs/subsystems/source-tree/07-dedicated-threads-stop-tokens.md) | 5 KB |
| Startup fault injection (`EMERAUDE_FAULT_INJECTION`, `--inject-startup-failure=<service>`, `EmeraudeStartupFaultInjection`, `tools/stress/startup-fault-sweep.sh`; the defects the first sweep found; Oct 2026) | [`docs/subsystems/source-tree/08-startup-fault-injection.md`](../docs/subsystems/source-tree/08-startup-fault-injection.md) | 5 KB |
| The shutdown sequence (the stop requests and the veto, the joins, `terminate()`'s order, `~Core()`; why `ThreadPool::wait()` is not a shutdown tool; Oct 2026) | [`docs/subsystems/source-tree/09-shutdown-sequence.md`](../docs/subsystems/source-tree/09-shutdown-sequence.md) | 4 KB |
| **The lifecycle map** — the whole engine on one interactive page: chronogram of every service and thread, dependency graph replayed over the run, threads and their synchronization points, data flows, internals; its data is updated with any change to those (2026-11-15) | [`docs/schemas/lifecycle-map.html`](../docs/schemas/lifecycle-map.html) | 110 KB |
| **The frame path** — one frame from the scene graph to the presented pixel, for a human reader: stages in order (logic thread, rendering thread; internal-target and direct paths), the images and their formats, what a switch adds or removes, threads and waits, open points; its data is updated with any change to those (2026-11-29) | [`docs/schemas/frame-path.html`](../docs/schemas/frame-path.html) | 88 KB |
| **The GPU memory** — where the GPU memory lives and where it moves, for a human reader, measured with the memory families ledger: resident by family per scene, when each family is allocated, the movement once loaded (the per-frame churn), the allocator's path, open points; its data is updated with any change to those (2026-12-01) | [`docs/schemas/gpu-memory.html`](../docs/schemas/gpu-memory.html) | 90 KB |
| **The lighting lanes** — the lighting family for a human reader: the four slots and their screen-space and ray-traced occupants, how the lane is chosen, what each lane costs (measured), what the lanes share, where a new effect plugs in, open points; its data is updated with any change to those (2026-12-01) | [`docs/schemas/lighting-lanes.html`](../docs/schemas/lighting-lanes.html) | 87 KB |
| **The photometric chain** — the light from the scene's nits to the screen's codes for a human reader: the stages and a value followed through them, where light is lost (measured), who honours the units, manual or auto exposure (measured), the tone curve, the swap chain and an HDR output, open points; its data is updated with any change to those (2026-12-03) | [`docs/schemas/photometric-chain.html`](../docs/schemas/photometric-chain.html) | 93 KB |
| **The MCP map** — the MCP server for a human reader: the path of a call across the network and main threads, one command declaration read by four readers, what the application brings, patterns, checklist, what is set aside (2026-11-29). Plans for a human live in `docs/schemas/` | [`docs/schemas/mcp-map.html`](../docs/schemas/mcp-map.html), [`docs/schemas/README.md`](../docs/schemas/README.md) | 65 KB |
| **MCP in an application** — the MCP server around a call, for a human reader: who decides whether it is open and where, the discovery file and the relay across launches, the registration with the AI clients, per OS, trust boundaries, shipping checklist, open points; its data is updated with any change to those (2026-12-12) | [`docs/schemas/mcp-in-an-application.html`](../docs/schemas/mcp-in-an-application.html) | 84 KB |
