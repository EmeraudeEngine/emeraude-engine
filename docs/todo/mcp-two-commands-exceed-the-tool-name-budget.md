---
id: mcp-two-commands-exceed-the-tool-name-budget
title: Two typed commands are not MCP tools — their names exceed the 49-character budget
status: open
priority: high
scope: Console/MCP, Scenes
opened: 2026-11-28
tags: [console, mcp, defect]
---

# Two typed commands are not MCP tools — their names exceed the 49-character budget

## Why

Seen in the start-up log of a test instance on 2026-11-28 (`coordinates-debug`, Linux), traced once each by the
server:

```
[Warning][MCPServer] Command not exposed as a tool: 'Core.SceneManagerService.CelestialClock.findObservationWindows'
  → 'SceneManager_CelestialClock_findObservationWindows': not a valid tool name (1 to 49 characters of A-Za-z0-9_-).
[Warning][MCPServer] Command not exposed as a tool: 'Core.SceneManagerService.DirectionalLight.setShadowMapRenderedOnce'
  → 'SceneManager_DirectionalLight_setShadowMapRenderedOnce': not a valid tool name (1 to 49 characters of A-Za-z0-9_-).
```

50 and 54 characters. Both commands work from the TCP console; an MCP client cannot reach them, and nothing but that
warning says so (`tools/list` simply has 315 tools instead of 317). The budget is `MaxToolNameLength` = 64 minus
`mcp__emeraude__` (`src/Console/MCP/Protocol.hpp`); two other tools are exactly 49 characters long.

## What remains

1. Owner decision, with options and trade-offs: rename the two commands (shorter names, the old ones kept as aliases —
   `toolName()` uses the FIRST name of the bound list), shorten the projection for everyone (e.g. drop `Manager` from
   `SceneManager_`: 7 characters back, but 250 tool names change for every client), or another rule.
2. A guard so that it cannot come back silently: `tools/mcp-conformance.py` (or the gate) fails when the server
   reports a rejected command.
3. Docs: `docs/subsystems/console/08-7b-the-mcp-server.md` § Names, `docs/ai-runtime-control.md` (the tool counts).

## ⚠️ Traps

- `SpotLight`, `PointLight` and `LineLight` carry `setShadowMapRenderedOnce` too and fit (48 characters or fewer):
  the fix must keep the four light types consistent.

## References

- `src/Console/MCP/Protocol.cpp` (`isValidToolName()`, `collectTools()`), `src/Scenes/Component/LightConsoleAdapters.cpp`.
