---
id: mcp-relay-locked-during-a-windows-update
title: MCP relay — prove the Windows update recipe under a logged-in Claude Desktop
status: open
priority: high
scope: tools/mcp-relay, Console::Controller (the start-up cleanup), the applications' installers
opened: 2026-12-14
tags: [mcp, windows, installer, packaging]
needs: [windows, person]
---

# MCP relay — prove the Windows update recipe under a logged-in Claude Desktop

## Why

A running relay is locked by Windows, so a naive installer cannot replace it while an AI client is open. Measured and
decided (2026-12-19 / 2026-12-20): the installers rename the running relay to `.exe.old` and write the new one; the
application removes the `.old` at its next start. The recipe, the measurement, the decisions and the cleanup are in
console doc 08-7c § *Shipping on Windows*. Only the end-to-end proof is left, and it needs a person at the machine.

## What remains

- On Windows, with Claude Desktop installed and LOGGED IN, the application's relay registered in it (the application's
  "AI Assistants" page) and Claude Desktop running (the relay started):
  1. an installer of the application that follows the recipe (or its two steps by hand: rename
     `emeraude-mcp-relay.exe` to `emeraude-mcp-relay.exe.old`, copy the new relay in): it succeeds with Claude Desktop
     open;
  2. Claude Desktop still lists the application's tools (the old relay serves until Claude Desktop restarts);
  3. Claude Desktop restarted: the new relay runs (its image path in the Task Manager), the `.old` no longer locked;
  4. the application started: its journal shows `Removed …emeraude-mcp-relay.exe.old, the MCP relay an update
     replaced.` and the file is gone.
- Then delete this item and mark the proof as done in 08-7c.

## References

- `docs/subsystems/console/08-7c-the-mcp-relay.md` § Shipping on Windows.
- `Console::Controller::removeStaleMCPRelay()`.
