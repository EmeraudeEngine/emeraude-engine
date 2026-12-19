---
id: mcp-client-installer-homebrew-claude
title: MCP client installer — find a Homebrew claude on macOS
status: open
priority: unranked
scope: src/Console/Controller.cpp (startMCPClientOperation, the known locations)
opened: 2026-12-12
tags: [mcp, macos, installer]
needs: [macos]
---

# MCP client installer — find a Homebrew claude on macOS

## Why

The installer looks for `claude` in PATH, then in `ClientInstallerContext::claudeKnownLocations`
(`~/.local/bin/claude`, `~/.claude/local/claude`; Windows `%USERPROFILE%\.local\bin\claude.exe`). A macOS application
started from the Finder or the Dock gets launchd's PATH (`/usr/bin:/bin:/usr/sbin:/sbin`), which lacks Homebrew's
`/opt/homebrew/bin` (Apple silicon) and `/usr/local/bin` (Intel): a Claude Code installed through Homebrew is then
"not found" and the user gets the command to type. Homebrew was left out on purpose when the known locations were
decided (2026-12-12); this item asks whether to add it.

## What remains

- Owner decision: add `/opt/homebrew/bin/claude` and `/usr/local/bin/claude` (macOS only) after the two user
  locations, or not.
- If yes: `Controller::startMCPClientOperation()`, the doc `docs/subsystems/console/08-7c-the-mcp-relay.md`
  (§ The installer: the list, and the sentence that Homebrew is not one of them), the bench's known mode, and a macOS
  run with Claude Code installed by Homebrew and the application started outside a terminal.

## References

- `docs/subsystems/console/08-7c-the-mcp-relay.md` § The installer.
