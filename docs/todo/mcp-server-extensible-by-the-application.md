---
id: mcp-server-extensible-by-the-application
title: The MCP server must be extensible by the application built on the engine, not only by console commands
status: open
priority: unranked
scope: Console/MCP
opened: 2026-10-13
tags: [console, mcp, ai-runtime, api]
---

# The MCP server must be extensible by the application built on the engine, not only by console commands

## Why

Any program built on emeraude-engine must be able to extend the MCP server for its own domain without patching the
engine (owner, 2026-10-13). The contract is delivered and documented (2026-11-28,
`docs/subsystems/console/08-7b-the-mcp-server.md` § The application's part): the server announces the application
(`serverInfo` from `Identification`, the engine cited in `title` and in the instructions) and the application gives its
instructions supplement to `Core`'s constructor (`Console::MCP::ApplicationGuide`). Proven on Linux from projet-alpha
(conformance bench 2155 / 2155, the four refusal paths).

## What remains

1. The other platforms: macOS and Windows build the cascade and run `tools/mcp-conformance.py --trigger-list-change
   --expect-server-name projet-alpha --expect-instructions-end "Stage_closeMenu before judging a screenshot."`
   (the peers, after the push). The Windows wide-character constructor of `Core` carries the new parameter and was
   compiled on no machine yet. The same request covers `Console::CommandExposure` (delivered the same day): it
   compiles on the three, and the bench passes.
2. A real client session (Claude Code connected to a running projet-alpha): the identity and the supplement are
   received, and how much of the instructions the client keeps is MEASURED (the 2048-character cut comes from user
   reports only) — correct `ClientInstructionsBudget` and the docs if it differs.
3. Then delete this file. The follow-ups have their own items: the application-side perimeter in projet-alpha's
   `docs/todo/`, `mcp-two-commands-exceed-the-tool-name-budget` here.

## ⚠️ Traps

- The engine repository is public: a downstream application's domain text never goes into the engine; it is the
  application's own string.
- Tool names are capped at 49 characters and must stay unique across engine and application commands (a colliding name
  is left out and traced once): an application prefix may be needed — decide it in step 1.

## References

- `docs/subsystems/console/08-7b-the-mcp-server.md` (the server, owner decisions, set-aside features, traps).
- `docs/ai-runtime-control.md` § The MCP server (operator view).
- MCP specification 2026-07-28: https://modelcontextprotocol.io/specification/2026-07-28/
