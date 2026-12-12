---
id: 2026-12-11-rtx-3070-ti-mcp-token-discovery-port-fallback
title: The MCP server's random token, discovery file, port fallback and live toggle, validated on projet-alpha
date: 2026-12-11
kind: validation
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (GA102)"
    os: "Debian 13, Linux 7.2.9"
    driver: "NVIDIA 620.70.10"
build: Release
heads:
  projet-alpha: main@1081cf11
  emeraude-engine: develop@29f7bdd8 (plus the uncommitted change under test)
  emeraude-base: develop@5bd2815 (plus the uncommitted change under test)
idle: true
supersedes: []
tags: [mcp, console, security, token, discovery-file, port-fallback, network]
---

# The MCP server's random token, discovery file, port fallback and live toggle, validated on projet-alpha

## Goal
Check, on a running application, the four MCP lifecycle changes of 2026-12-11 (console doc 08-7b § Lifecycle, token and
discovery file): a random token when `Core/MCP/BearerToken` is empty, the discovery file, the fallback from a taken
settings port to an ephemeral one (strict for `--enable-mcp=PORT`), and `Core.setMCPEnabled()`.

## Setup
- projet-alpha Release (GCC, `-Werror` warning set), built against the engine and base under test.
- Every launch: `--window-less --config-directory=<scratch>/cfg<X> --cache-directory=<scratch>/cache<X>
  --cef-cache-directory=<scratch>/cef<X> --enable-log=<scratch>/journal<X>.log --enable-remote-console=7780`, no demo
  loaded; a fresh configuration directory per scenario. Driven by a scratch Python script (remote console 7780, HTTP,
  `tools/mcp-conformance.py --discovery <file> --expect-client-name ProjetAlpha --expect-hidden-tool setMCPEnabled`).
- A: `--enable-mcp=17779`. B: settings `Core/MCP/Enabled = true`, `Port = 17790`, port 17790 held by a plain
  listener of another process. C: `--enable-mcp=17791`, 17791 held. D: settings `Enabled = true`, `Port = 17792`,
  a fixed `BearerToken`.

## Results
43 checks, 43 passed (one earlier run: 22 / 23, the bench's keep-alive test sent no token — fixed in the bench).

| Scenario | Checked |
|---|---|
| A | `mcp-endpoint-17779.json` written (not `mcp-endpoint.json`), mode `0600`, keys `application clientName pid port token url version`, port 17779, `pid` = the instance, token 64 lowercase hex; no token → 401, wrong token → 401, right token → 200; `remoteConsoleStatus` names the file, not the token; bench 2107 / 2107; `setMCPEnabled(false)` → file removed, port closed, status `mcp: null`; `setMCPEnabled(true)` → file back on 17779 with a NEW token, the old one refused; neither token in the journal nor stdout; clean exit, file removed; settings `Core/MCP/Enabled` still `false` (nothing saved by an `--enable-mcp` run) |
| B | `mcp-endpoint.json` written on an ephemeral port; journal: `MCP server: the port 17790 is taken (Address already in use); listening on a port the system chooses instead.`; bench 2107 / 2107; `setMCPEnabled(false)` → file removed; saved settings `Enabled = false`, `BearerToken` still empty (the random token is never written to the settings); clean exit |
| C | strict port taken: no discovery file, `mcp: null`; clean exit |
| D | the settings token and port are used as is; the fixed token accepted; clean exit |

Start-up line (scratch path shortened): `The MCP endpoint and its token are in <cfg>/mcp-endpoint-17779.json (readable by this
user only). A client reads them there, e.g. claude mcp add --transport http ProjetAlpha http://127.0.0.1:17779/mcp
--header "Authorization: Bearer <token>"`.

## Observations
- Linux only. The Windows half of the change (`SO_EXCLUSIVEADDRUSE` in `Base::Network::setListeningAddressSharing()`,
  and the base test whose occupier is a plain listener) and macOS are not run yet.
- No `[Error]` and no `VUID-` in the journals of A and B.

## References
- Console doc `docs/subsystems/console/08-7b-the-mcp-server.md` § Lifecycle, token and discovery file;
  `docs/ai-runtime-control.md` § The MCP server; base source-tree doc 24 § How a listening port is shared, § Secure
  random bytes; base caution point `SO_REUSEADDR` on Windows.
