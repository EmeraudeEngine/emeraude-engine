---
id: 2026-12-11-rtx-3500-ada-mcp-token-discovery-port-fallback
title: The MCP server's random token, discovery file, port fallback and exclusive Windows listeners, validated on Windows
date: 2026-12-11
kind: validation
machines:
  - hardware: "Laptop, Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB + Intel UHD Graphics"
    os: "Windows 11 Pro build 26300 (10.0.26300), MSVC 14.44, Ninja"
    driver: "Discrete GPU device 'NVIDIA RTX 3500 Ada Generation Laptop GPU' - API driver 1.4.329 - Driver version 596.58 (OS: Nvidia 32.0.15.9658)"
build: Release
heads:
  projet-alpha: main@1081cf11
  emeraude-engine: develop@29f7bdd8 (plus the uncommitted change under test)
  emeraude-base: develop@5bd2815 (plus the uncommitted change under test)
idle: true
supersedes: []
tags: [mcp, console, security, token, discovery-file, port-fallback, network, windows, so-exclusiveaddruse]
---

# The MCP server's random token, discovery file, port fallback and exclusive Windows listeners, validated on Windows

## Goal
Run on Windows the validation of `2026-12-11-rtx-3070-ti-mcp-token-discovery-port-fallback` (Linux), with the point
only Windows can prove: the listening sockets are now exclusive (`SO_EXCLUSIVEADDRUSE`, base
`Network::setListeningAddressSharing()`), so a port another process holds is refused instead of silently shared, and
the settings port falls back to an ephemeral one.

## Setup
- Run by a peer session from detached worktrees at the heads above, with the same two patches applied (no CRLF
  complaint). Base `EmeraudeBaseUnitTests` and projet-alpha built in Release.
- The same scratch runtime script and scenarios A to D as the Linux run (console 7780; A `--enable-mcp=17779`;
  B settings port 17790 held by a plain Python listener; C `--enable-mcp=17791` held; D a fixed `BearerToken`).
  Before the run, the ports 7780, 17779, 17790, 17791 and 17792 were free and no instance was running.

## Results
- Base, `--gtest_filter=Network*`: 180 tests ran, 177 passed, 3 skipped (the live HTTPS tests, opt-in). Linux runs
  181 there: one test is compiled out on Windows (`#if !IS_WINDOWS`). `NetworkHTTPServer.TakenPortFailsWithoutTheFallback`,
  `TakenPortFallsBackToAnEphemeralOne` (their occupier is a plain listener) and `NetworkSecureRandom.*` passed.
- Base, full suite: 2925 tests ran, 2921 passed, 4 skipped, 0 failed (Linux runs 2929: four tests compiled out on Windows).
- projet-alpha Release: build EXIT 0, 0 warnings, the eight changed translation units compiled.
- Runtime: 43 checks, 41 passed, 2 failed, both explained below; bench 2107 / 2107 in A and in B.

| Scenario | Checked |
|---|---|
| A | as on Linux (per-port file, 64-hex token, 401 / 401 / 200, status names the file, bench, live stop and restart with a new token, no token in the logs, clean exit, file removed) EXCEPT the two failures below |
| B | port 17790 held by a plain listener: journal `MCP server: the port 17790 is taken (Une seule utilisation de chaque adresse de socket (protocole/adresse réseau/port) est habituellement autorisée.); listening on a port the system chooses instead.` then `MCP server listening on http://127.0.0.1:53354/mcp`; bench 2107 / 2107; `Enabled = false` saved, the token not saved; clean exit |
| C | `MCP server: unable to listen on 127.0.0.1:17791: Une seule utilisation de chaque adresse de socket (...) est habituellement autorisée. (the port is most likely taken by another process; Windows reports that as access denied). It stays closed.`; no file; clean exit |
| D | the settings token and port used; the fixed token accepted; clean exit |

The two failures:
1. `[A] file mode 0600 :: 0o666`: Windows has no POSIX mode; `std::filesystem::permissions` only toggles the read-only
   attribute. `icacls` on the file during A: `NT AUTHORITY\SYSTEM:(I)(F)`, `BUILTIN\Administrators:(I)(F)`, the user
   `(I)(F)` — inherited only, the same entries as its directory.
2. `[A] pid is the instance's :: 1244 vs 16476`: an artefact of the script. It prefixed the launch with `stdbuf` found on
   the PATH (Git for Windows' MSYS `stdbuf`), which SPAWNS the program instead of executing in place, so the script
   compared the `stdbuf` pid with the instance's. The file's pid (1244) was the instance's. The script now skips
   `stdbuf` on Windows.

No `VUID-` anywhere; `[Error]` only the two expected lines of C.

## Observations
- B is the proof: with `SO_REUSEADDR` (the code before; base caution point), Windows lets a bind succeed over a plain listener and
  shares the port, so no fallback would have triggered. With the exclusive listener the bind is refused as
  `WSAEADDRINUSE` ("address in use"), not `WSAEACCES`: access denied is what a process gets when the OTHER socket is
  the exclusive one.
- Fixed after this run, from its findings (not re-run on Windows): the bind error hint of `HTTPServer` and
  `RemoteListener` now depends on the error (in use vs access denied) instead of always naming access denied; the
  start-up trace says "not readable by other users" instead of "readable by this user only" (the owner chose to keep
  the inherited ACL rather than set an owner-only one: SYSTEM and the administrators can take any file anyway); the
  discovery file path is traced with one separator kind (`<cfg>/cfgB\mcp-endpoint.json` before).

## References
- Linux run: `2026-12-11-rtx-3070-ti-mcp-token-discovery-port-fallback`.
- Console doc `docs/subsystems/console/08-7b-the-mcp-server.md` § Lifecycle, token and discovery file; caution point
  "Windows reports a port held by another process as ACCESS DENIED"; base caution point `SO_REUSEADDR` on Windows.
