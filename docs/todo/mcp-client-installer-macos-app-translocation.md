---
id: mcp-client-installer-macos-app-translocation
title: MCP client installer — a translocated macOS application registers a relay path that vanishes
status: open
priority: unranked
scope: src/Console/Controller.cpp (startMCPClientOperation), src/Console/MCP/ClientInstaller
opened: 2026-12-14
tags: [mcp, macos, installer]
needs: [macos, person]
---

# MCP client installer — a translocated macOS application registers a relay path that vanishes

## Why

The installer registers the relay at `FileSystem::binaryDirectory() / emeraude-mcp-relay`. A quarantined `.app` that
the user launches from where it was downloaded (not moved to `/Applications`) runs under App Translocation: macOS
copies it to a random read-only mount under `/private/var/folders/…/AppTranslocation/…`, and that path disappears when
the application quits or the machine restarts. Claude Code and Claude Desktop would then hold a relay path that no
longer exists, and the user sees only "the server failed to start". Raised by a downstream session on 2026-12-13; not
observed yet (no packaged build with the relay has run).

## What remains

- Owner decision: detect it (`SecTranslocateIsTranslocatedURL()` from `Security.framework`, or the
  `/AppTranslocation/` path component) and REFUSE the installation with guidance ("move the application to
  Applications, then install again"), or register anyway with a warning.
- Proof on the macOS peer: a quarantined `.app` launched from `~/Downloads` (`xattr -l` shows
  `com.apple.quarantine`), the button pressed, the refusal or the warning read.

## References

- `docs/subsystems/console/08-7c-the-mcp-relay.md` (the installer's contract).
- Apple, "About App Translocation" (Gatekeeper path randomization, macOS 10.12+).
