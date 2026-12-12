---
id: 2026-12-12-apple-m6-mcp-token-discovery-port-fallback
title: The MCP server's random token, discovery file, port fallback and live toggle, validated on macOS
date: 2026-12-12
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 (integrated)"
    os: "macOS 27.2.1 (26B131), arm64, AppleClang 21.0.0.21000401, Ninja"
    driver: "Graphics adapters (operating system): 1 | 'Apple M6' (vendor 0x106b, device 0x0, driver com.apple.AGXG18G 362.5.1)"
build: Release
heads:
  projet-alpha: main@1081cf11
  emeraude-engine: develop@29f7bdd8 (plus the uncommitted change under test and the Output.hpp doc-comment fix)
  emeraude-base: develop@5bd2815 (plus the uncommitted change under test)
idle: true
supersedes: []
tags: [mcp, console, security, token, discovery-file, port-fallback, network, macos]
---

# The MCP server's random token, discovery file, port fallback and live toggle, validated on macOS

## Goal
Run on macOS the validation of `2026-12-11-rtx-3070-ti-mcp-token-discovery-port-fallback` (Linux) and
`2026-12-11-rtx-3500-ada-mcp-token-discovery-port-fallback` (Windows). On macOS, `SO_REUSEADDR` stays set: scenario B
shows that it does not let a bind succeed on a port another socket listens on.

## Setup
- Run by a peer session from detached worktrees at the heads above, with the patches of the Windows run applied. That is the
  change BEFORE the follow-up of the Windows run: the bind hint and the start-up trace still have their first wording.
- Base `EmeraudeBaseUnitTests` and projet-alpha built in Release. The same scratch runtime script and scenarios A to D
  as the other two runs (console 7780; A `--enable-mcp=17779`; B settings port 17790 held by a plain Python
  listener; C `--enable-mcp=17791` held; D a fixed `BearerToken`). No memory cap (macOS has no cgroup scope).

## Results
- **Engine develop@29f7bdd8 did not build with AppleClang.** The error is `src/Console/Output.hpp:164:8: error: duplicated
  command '@brief' [-Werror,-Wdocumentation]`. The doc comment of `Output::filePath()` was left orphaned above
  `deferred()`. GCC does not check doc comments, so it builds. Moving the 4-line comment back fixes it.
- Base, `--gtest_filter=Network*`: 181 tests ran, 176 passed, 5 skipped (2 `NetworkHappyEyeballs`: "This system
  does not leave a connect to a full listen queue unanswered"; 3 live HTTPS, opt-in), 0 failed. The three
  `NetworkHTTPServer` port-fallback tests and the four `NetworkSecureRandom` tests passed.
- Base, full suite: 2928 tests ran, 2921 passed, 7 skipped, 0 failed. Peak RSS 1018331136 bytes (`/usr/bin/time -l`).
- projet-alpha Release: build EXIT 0, 948 / 948, 0 warnings.
- Runtime: **43 checks, 43 passed**. The bench passed 2107 / 2107 in A and in B. Mode `0600` and `pid` checks passed.

| Scenario | Checked |
|---|---|
| A | per-port file, mode `0600`, `pid` = the instance, 64-hex token, 401 / 401 / 200, status names the file, bench, live stop and restart with a new token (old one refused), no token in the logs, clean exit, file removed |
| B | journal `[Warning][HTTPServer] MCP server: the port 17790 is taken (Address already in use); listening on a port the system chooses instead.` then `MCP server listening on http://127.0.0.1:65051/mcp`; bench 2107 / 2107; `Enabled = false` saved, token not saved; clean exit |
| C | `MCP server: unable to listen on 127.0.0.1:17791: Address already in use (...). It stays closed.`; no file; clean exit |
| D | the settings token and port used; the fixed token accepted; clean exit |

`[Error]` appears only in C, on the two expected lines. The journals have no `VUID-`, but that proves nothing: the
script launches without validation layers. The change touches no rendering.

## Observations
- The bench (`tools/mcp-conformance.py`) writes its screenshot and GPU-memory probe files into the user's real captures
  folder, even with `--config-directory`. That happened on this run: the peer removed the four files it wrote.
- Unrelated to MCP: the journal says `System name : Apple macOS 28.2` on macOS 27.2.1 (Darwin 27.2).
  `PlatformSpecific/SystemInfo.mac.cpp` derives the macOS version as Darwin major + 1, which this machine contradicts.

## References
- Linux run `2026-12-11-rtx-3070-ti-mcp-token-discovery-port-fallback`; Windows run
  `2026-12-11-rtx-3500-ada-mcp-token-discovery-port-fallback`.
- Console doc `docs/subsystems/console/08-7b-the-mcp-server.md` § Lifecycle, token and discovery file.
