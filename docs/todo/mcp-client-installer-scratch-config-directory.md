---
id: mcp-client-installer-scratch-config-directory
title: MCP client installer — a run with --config-directory overwrites the user's real registration
status: open
priority: unranked
scope: src/Console/Controller.cpp (startMCPClientOperation), src/Console/MCP/ClientInstaller
opened: 2026-12-14
tags: [mcp, installer, test-isolation]
---

# MCP client installer — a run with --config-directory overwrites the user's real registration

## Why

The installer registers the discovery file `FileSystem::configDirectory() / mcp-endpoint.json` under the
application's client name (`Core.installMCPClient`, `Controller::startMCPClientOperation()`). A test or development
run started with `--config-directory=<scratch>` has a scratch configuration directory, but the SAME client name: an
installation from that run replaces the user's real registration (Claude Code's user-scope entry, the
`mcpServers` entry of Claude Desktop) with one that points to the scratch discovery file. Once the scratch directory
is gone, the user's own application is unreachable from the AI clients until they install again. Raised by a
downstream session on 2026-12-13; not observed yet.

## What remains

- Owner decision: when the configuration directory is not the default one, (a) refuse with a message, (b) install
  with a warning in the outcome, or (c) register under a derived name (`<clientName>-test`), which leaves the real
  entry alone.
- Proof: a test instance with `--config-directory=<scratch>` and an isolated Claude Code (`CLAUDE_CONFIG_DIR`), the
  outcome read through `Core.lastMCPClientOutcome()`. Claude Desktop's real file is never used for this proof.

## References

- `docs/subsystems/console/08-7c-the-mcp-relay.md` (the registration always names the settings-mode discovery file,
  owner decision 2026-12-12).
