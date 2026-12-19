---
id: mcp-relay-locked-during-a-windows-update
title: MCP relay — a running relay blocks the application's update on Windows
status: open
priority: unranked
scope: tools/mcp-relay, src/Console/MCP/ClientInstaller (and the applications' installers)
opened: 2026-12-14
tags: [mcp, windows, installer, packaging]
needs: [windows]
---

# MCP relay — a running relay blocks the application's update on Windows

## Why

Claude Desktop and Claude Code start `emeraude-mcp-relay.exe` when they start, and keep it running for their whole
session, application open or closed: that is the relay's purpose (it waits for the application and reconnects).
Windows locks a running executable, so an application installer (NSIS, MSI) that replaces the files beside the
application's binary cannot overwrite the relay while an AI client is open: the update fails or asks for a reboot.
Raised by a downstream session on 2026-12-13; not observed yet (no installed build with the relay has been updated).

## What remains

Choose (owner), possibly several:
1. The application's installer handles it: it detects the locked relay and asks the user to close the AI clients
   (an installer concern, documented for the applications).
2. The relay quits on its own when its executable is about to be replaced (it cannot know that in general) or after
   a long absence of the application (then the client shows the server as failed until it is restarted).
3. The registration points to a VERSIONED copy (`…/emeraude-mcp-relay-<version>.exe`), the installer leaves the old
   copy in place, and the next registration moves to the new one.
- Proof on the Windows peer: Claude Desktop running with the relay, the application's files replaced, the outcome read.

## References

- `docs/subsystems/console/08-7c-the-mcp-relay.md`.
