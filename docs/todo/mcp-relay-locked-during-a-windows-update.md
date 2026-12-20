---
id: mcp-relay-locked-during-a-windows-update
title: MCP relay — a running relay blocks the application's update on Windows
status: open
priority: high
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

## Measured on Windows (2026-12-19)

Windows 11 26H2, NTFS, one volume; the relay of engine 71e6a3c6 (Release, MSVC 19.44; its code is unchanged at
c0e12582). The relay is registered BY ABSOLUTE PATH (`binaryDirectory()/emeraude-mcp-relay.exe`, for Claude Code through
`claude mcp add`, for Claude Desktop in `claude_desktop_config.json`), runs for the client's whole session and exits only
when its stdin closes; it imports `WS2_32.dll` and `KERNEL32.dll` only, so only the `.exe` is locked. For each case a
fresh copy, started with piped stdin / stdout and NO discovery file (the state under a client while the application is
closed), answered `ping` before the operation and after it, then exited 0 within 0.03 s when its stdin closed:

| Operation on the RUNNING relay | Result | After the relay exited |
|---|---|---|
| overwrite in place | refused (`PermissionError`) | OK |
| delete | refused (access denied, 5) | OK |
| `MoveFileEx(staged, relay, MOVEFILE_REPLACE_EXISTING)` | refused (5) | OK |
| rename the running `.exe` to `.exe.old`, then write the new `.exe` under the old name | **OK** | — |
| delete that `.old` while the relay still runs | refused (5) | OK |
| rename the whole install directory | **OK** | — |
| delete the install directory | refused (5) | OK |

- A naive installer fails while an AI client runs (the item's premise holds); a running image may be RENAMED (it is
  mapped with share-delete), so rename-then-replace, or a staged sibling directory swapped by rename, updates with the
  clients open. The running relay keeps serving its client on the OLD binary until that client restarts; the
  registration path does not change, so the next start takes the new one.
- Left over: a `.old` that cannot be deleted until the old relay exits (the next installer run, the application at
  start, or a reboot-time delete, which needs administrator rights). Same volume only. An old relay talks to the NEW
  application until its client restarts: the discovery file and the forwarding must stay compatible across versions.
- Not done (needs a person at the machine): a real installer run while a logged-in Claude Desktop holds the relay.

## What remains

**Owner decisions 2026-12-20**: option 1 below, as the measured recipe (rename the running relay to `.exe.old`, then
install the new one; no change to the relay or to its registration), and the application deletes a stale
`emeraude-mcp-relay.exe.old` beside its binary at start (best effort, `error_code`, logged: an old relay still running
makes it fail harmlessly). To do: a § *Shipping on Windows* in console doc 08-7c (the recipe, same volume, the `.old`,
the old-relay / new-application compatibility rule) and the start-up cleanup; the installer run under a logged-in
Claude Desktop stays for a person at the machine. Options 2 and 3 were set aside.

The options as they were put:
1. The application's installer handles it: it detects the locked relay and asks the user to close the AI clients
   (an installer concern, documented for the applications).
2. The relay quits on its own when its executable is about to be replaced (it cannot know that in general) or after
   a long absence of the application (then the client shows the server as failed until it is restarted).
3. The registration points to a VERSIONED copy (`…/emeraude-mcp-relay-<version>.exe`), the installer leaves the old
   copy in place, and the next registration moves to the new one.
- Proof on the Windows peer: Claude Desktop running with the relay, the application's files replaced, the outcome read.

## References

- `docs/subsystems/console/08-7c-the-mcp-relay.md`.
