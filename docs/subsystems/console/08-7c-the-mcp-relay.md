## 7c. The MCP relay and the client installer (2026-12-12)

An MCP client registers a server once and starts it itself; the application's server (§ 7b) lives only while the
application runs, on a port and a token that change at every start. Two pieces close that gap, both in the engine
(owner decisions of 2026-12-12, below). For a human reader: [`docs/schemas/mcp-in-an-application.html`](../../schemas/mcp-in-an-application.html)
(the views *Across launches*, *The relay*, *Registration*, *Per OS*, *Trust boundaries*, *Shipping*):

- **`emeraude-mcp-relay`** (`tools/mcp-relay/`, CMake target `EmeraudeMCPRelay`, `EXCLUDE_FROM_ALL`, links the base
  only): a small stdio program the CLIENT starts. It reads the application's discovery file (§ 7b *Lifecycle, token and
  discovery file*), forwards each message to the running server, and survives the application's restarts.
- **`Console::MCP::ClientInstaller`** (`src/Console/MCP/ClientInstaller.hpp/.cpp`, owned by `Console::Controller`):
  registers the relay with Claude Code or Claude Desktop, removes it, reads whether it is there. Driven by three
  console commands of `Core`, which an application's interface calls (projet-alpha: its "AI Assistants" page).

The application ships the relay beside its binary (`FileSystem::binaryDirectory()`, macOS: `Contents/MacOS` of the
bundle): the engine builds it only when the application's build asks for the target
(`add_dependencies(<application> EmeraudeMCPRelay)`).

### The relay

`emeraude-mcp-relay <absolute discovery file> [--name <name>]` (exit 2 on bad arguments, `--help`). The discovery file
is given as an absolute path at registration (owner decision 2026-12-12: no search, no environment variable).

| File | Role |
|---|---|
| `main.cpp` | Arguments (`wmain` on Windows, UTF-16 → UTF-8), the log sink moved to stderr FIRST, `SIGPIPE` ignored, `Relay::run()` |
| `Endpoint.hpp/.cpp` | `parseDiscovery()`: the file's `url` (http, loopback ONLY — `localhost`, `127.0.0.0/8`, `::1`; anything else refused) and `token`; header values encoded for the modern era (`=?base64?…?=` when not printable ASCII) |
| `Exchange.hpp/.cpp` | One HTTP exchange with the server on asio (`Connection: close`, idle timeout, a cap on the answer), handlers for headers / body / end; `cancel()` and an idempotent `finish()` |
| `SSEDecoder.hpp` | WHATWG event-stream parsing (CRLF / LF / CR, multi-line data, comments, a per-event cap) |
| `StandardStreams.hpp/.cpp` | The stdin reader thread (`Base::Thread`; POSIX `poll` 100 ms, Windows `PeekNamedPipe` on a pipe), one line per message (8 MiB cap), the stdout writer, the stderr log sink |
| `Relay.hpp/.cpp` | The protocol: forwarding, the answers while the application is away, the presence stream, the polling |

**How it behaves** (owner decision 2026-12-12: a TRANSPARENT bridge for both protocol eras):

- **Forwarding**: each client line is POSTed as is to `/mcp` with the bearer token. Modern era (the message carries
  `_meta["io.modelcontextprotocol/protocolVersion"]`): `MCP-Protocol-Version`, `Mcp-Method` and, for `tools/call`,
  `Mcp-Name` are rebuilt from the message. Handshake era: `MCP-Protocol-Version` = the version negotiated by the
  client's `initialize` (captured from the server's answer). A JSON answer goes back as one line; an event-stream
  answer event by event; a 202 (notification) sends nothing.
- **Presence**: while the application runs, the relay holds the handshake era's GET stream open. It carries
  `notifications/tools/list_changed` (relayed once the client sent `notifications/initialized`) and proves the
  application alive: the server's keep-alive comment comes every 15 s, 45 s of silence (`StreamIdleTimeout`) = gone.
- **First verdict** (2026-12-13, owner decision): the client's lines received before the relay knows whether the
  application runs are HELD, then handled in order once the first reading of the discovery file concluded (present:
  its stream accepted; away: no file, a refusal, a 401) — bounded by `FirstVerdictTimeout` (2 s; a server that accepts
  the connection and never answers) and by `MaxPendingMessages` held lines (`Relay::concludeFirstVerdict()`). Before,
  a client that sent `initialize` at once — Claude Code does — always got the relay's "not running" answer while the
  application ran, and never the application's own instructions (found 2026-12-13 on a real installation: 287
  characters of the relay's instructions instead of the application's 1552).
- **Away**: the relay reads the discovery file every second (`PollInterval`, owner decision). A client of the handshake
  era is answered by the relay itself: `initialize` (its own result, the client's version echoed when known, title
  `<name> (not running)`, instructions saying to start the application), `ping`, an empty `tools/list`, a `tools/call`
  that answers `isError` with "start the application", `-32601` for anything else. A client of the modern era gets
  `-32603` "application closed". Each arrival or departure of the application sends
  `notifications/tools/list_changed` to an initialized client: it reads the list again.
- **Errors**: a parse error → `-32700` (id null); a batch → `-32600` (refused, as by the server); a connection refused
  or a 401 → the stream is dropped and the client answered as "away"; a server that closes before answering →
  `-32603`. A stale token (the discovery file of a crashed run) is reported once ("refused the token… an earlier run?")
  and kept away until the file changes.
- **Threads**: ONE io thread runs everything (`Relay::run()`); the stdin reader only posts lines to it. Every handler
  that captures `this` is queued in the `io_context`, declared first (destroyed last), so none runs after `run()`
  returned. The relay exits 0 when stdin closes, 1 when the client closed stdout.
- **A handler may end its own exchange**: `Relay::sendText()` on a closed stdout calls `stop()`, which cancels the
  exchange whose event is being written. `Exchange::deliver()` therefore holds the handlers while it calls them;
  `finish()` only lets go of its own reference. ⚠️ Until 2026-12-24 `finish()` destroyed them at once: the running
  handler, its state and the `SSEDecoder` still on the stack (heap-use-after-free in `SSEDecoder::endLine()`, by an
  event of the presence stream as by an event-stream answer).

⚠️ **Nothing may reach stdout but protocol messages**: the base's default log sink writes Debug / Info / Success to
STDOUT (base `docs/caution-points.md`); `main()` installs a stderr sink (`sendLogsToStandardError()`) before anything
else. A program that speaks a protocol on stdout must do the same.

⚠️ **Limitation, accepted (owner decision 2026-12-12)**: a client that connected while the application was DOWN keeps
the relay's `initialize` answer (its instructions, its title) until it reconnects (`/mcp` in Claude Code); the tools
arrive through `list_changed`, the application's own instructions do not. A client started while the application runs
gets the application's own answer (the first verdict, above).

### The installer

**Console commands of `Core`** (`Core.console.cpp`), all `CommandExposure::ConsoleOnly` — an MCP client must not
register itself, and `claude mcp get` would open a second connection to the very server in the middle of its call:

| Command | Does |
|---|---|
| `installMCPClient(client)` | `claude-code` or `claude-desktop`; also asks the MCP server to start (`setMCPEnabled(true)`, owner decision: the relay has nothing to reach otherwise) |
| `uninstallMCPClient(client)` | removes the registration (the server keeps running) |
| `mcpClientStatus()` | the registration state of both clients |
| `lastMCPClientOutcome()` | the outcome of the last operation that ended, at once (nothing run; an info line before the first) |

`Controller::startMCPClientOperation()` gathers the context on the main thread and starts the operation on the
installer's own `Base::Thread` (one at a time: a second command is refused "already running"). It returns a
`Console::Deferral` (wait `DeferralWaitSeconds` = 60 s, fallback `{"status":"running", …}`): the console and TCP 7777
print the fallback at once. ⚠️ So a console caller never receives the outcome of those three commands (2026-12-12,
found by the macOS / Windows protocol: the fallback's note even pointed at `mcpClientStatus()`, itself deferred): the
Controller keeps the last one (`Controller::lastMCPClientOutcome()`, read by the console-only
`Core.lastMCPClientOutcome()`, owner decision 2026-12-12) and traces it, one Info line per operation
(`MCP client operation 'install' for 'claude-code' ended: … [claude-code: …]`). When the operation ends,
`Controller::poll()` takes the outcome, completes the deferral, traces and keeps it,
and notifies **`Controller::MCPClientsChanged`** with the outcome as a JSON `std::string`; `Core` forwards it to the
application's `onCoreNotification()`. The outcome:
`{"operation", "client", "name", "ok", "message", "command"?, "status": {"claude-code": {…, "executable"}, "claude-desktop": {…}}}`,
each status `{"available", "registered", "current", "message", …}`.

- **The context**: the relay `binaryDirectory()/emeraude-mcp-relay[.exe]` (an install is refused when it is missing);
  the discovery file ALWAYS the settings-mode one, `configDirectory()/mcp-endpoint.json`, never a `--enable-mcp=PORT`
  run's file (the registration outlives the run); the name = the server's client name (`Configuration`, else derived
  from the application name).
- **Claude Code — through its own CLI, never its files** (owner decision 2026-12-12: `~/.claude.json` is never
  written). `claude` is looked up in PATH (`Base::findExecutable()`), then in `ClientInstallerContext::claudeKnownLocations`
  (owner decision 2026-12-12: an application started from a desktop launcher often lacks `~/.local/bin` in its PATH;
  `Controller` fills them: `~/.local/bin/claude` then `~/.claude/local/claude`, Windows `%USERPROFILE%\.local\bin\claude.exe`;
  Homebrew's `/opt/homebrew/bin` is not one of them), and run through `Base::runProcess()` (60 s
  timeout, the installer's stop token). Install = `claude mcp remove --scope user <name>` (its failure ignored) then
  `claude mcp add --scope user <name> -- <relay> <discovery file> --name <name>`: a re-install REPLACES the entry (the
  relay may have moved). Status = `claude mcp get <name>`: exit 0 = registered; "current" = its `Command:` line is
  this relay AND its `Args:` line holds this discovery file (format of Claude Code 2.1). When `claude` is found nowhere
  — or is npm's `claude.cmd` on Windows, which `runProcess()` refuses (batch files need cmd.exe) — the outcome carries
  `command`, the line a user runs in a terminal (`ClientInstaller::claudeCodeCommand()`). That line starts with a bare
  `claude` when PATH gave it (or nothing did), with its FULL PATH when only a known location did (owner decision
  2026-12-12, raised by the Windows protocol: a terminal may lack `~/.local/bin` in its PATH too); the path stays bare
  unless it holds a space or another shell character (then quoted: right for cmd.exe and the POSIX shells, while
  PowerShell needs `& "…"` in front — a quoted first word is a string to it). The Claude Code status also names the
  binary that runs, `executable` (empty when none), and the journal line repeats it (`Executable: …`).
- **Claude Desktop — its configuration file** (`userDirectory()` + `.config/Claude` on Linux, `Library/Application
  Support/Claude` on macOS, `AppData/Roaming/Claude` on Windows; `claude_desktop_config.json`). The directory missing =
  Claude Desktop not installed: refused, NOTHING created. A file over 4 MiB, not a JSON object, or whose
  `mcpServers` is not an object: refused, untouched. Otherwise `mcpServers.<name> = {"command": relay, "args":
  [discovery file, "--name", name]}` is merged in (other keys and servers kept), the previous file copied byte for byte
  to `claude_desktop_config.json.bak`, the new one written aside then renamed (`IO::filePutContentsAside`, which keeps the
  replaced file's permissions since 2026-12-13 — before, a 0600 file came back 0664: base `docs/caution-points.md`
  § *a write aside gave the replaced file the process's default permissions*). jsoncpp
  rewrites the file with sorted keys and tab indentation (owner decision: accepted; values kept). Claude Desktop reads
  the file at its start: the user restarts it.
- **Lifetime**: the installer owns its thread (declared last); `Controller::onTerminate()` calls `stop()`: a running
  `claude` is killed (`ProcessOutcome::Stopped`), the thread joined, the deferral released without completion.

### Shipping on Windows — updating a relay an AI client is running (owner decisions 2026-12-20)

An AI client starts the relay when the CLIENT starts and keeps it for its whole session, application open or closed;
it is registered by absolute path, `binaryDirectory()/emeraude-mcp-relay.exe`. Windows locks a running executable, so
an application installer that overwrites the files beside the application's binary fails on the relay while Claude
Code or Claude Desktop is open. **The recipe for the applications' installers** (owner decision 2026-12-20, option 1:
no change to the relay or to its registration):

- **Rename the running relay, then write the new one**: `emeraude-mcp-relay.exe` → `emeraude-mcp-relay.exe.old` in the
  same directory, then the new `emeraude-mcp-relay.exe` under the registered name. Or stage the new version in a
  sibling directory and swap the two directories by rename. A running image may be renamed (Windows maps it with
  share-delete), never overwritten, deleted or replaced by `MoveFileEx(…, MOVEFILE_REPLACE_EXISTING)`.
- **Same volume only**: a rename across volumes is a copy and a deletion, and the deletion is refused.
- **The `.old` left over** cannot be deleted while its relay runs. It is removed by whichever comes first: the
  application at its next start (`Console::Controller::removeStaleMCPRelay()`, from `Controller::onInitialize()` on the
  main thread: one `std::filesystem::remove()` with an `error_code`, nothing when the file is absent, an information
  line when the removal is refused — the old relay still runs, or the user cannot write in a per-machine install
  directory — and the next start tries again; Windows only: on Linux and macOS an installer renames the new file over
  the running one, which keeps its unlinked file, and nothing is left behind; POSIX semantics, not measured), the
  installer's next run, or a delete scheduled at reboot (`MoveFileEx(…, MOVEFILE_DELAY_UNTIL_REBOOT)`, NSIS
  `Delete /REBOOTOK`; administrator rights, so a per-machine install only). ⚠️ In a per-machine install
  (`Program Files`) the application, run by a plain user, cannot delete it: the installer must.
- **Compatibility across versions**: the renamed relay keeps serving its client, on the OLD binary, until that client
  restarts (the next client start runs the new file: the registered path did not change). Meanwhile an old relay
  talks to the NEW application: the discovery file's format and the transparent forwarding (§ The relay) must stay
  compatible across versions, or an update needs the AI clients restarted.
- The fallback any installer framework gives (MSI's FilesInUse dialog, the Restart Manager, Inno Setup's
  `CloseApplications`): name the process that holds the file and ask the user to close the AI clients.
- Set aside (2026-12-20): a relay that quits on its own after a long absence of the application (the client then shows
  the server failed until restarted, and an update made while the application is closed, the usual case, gains
  nothing), and a versioned relay re-registered at each update (a registration "not current" after every update, or
  the user's AI client configuration rewritten without asking, and the old copies piling up).

Measured on Windows (2026-12-19; Windows 11 26H2, NTFS, one volume; the relay of engine 71e6a3c6, Release, MSVC 19.44,
which imports `WS2_32.dll` and `KERNEL32.dll` only, so only the `.exe` is locked). For each case a fresh copy, started
with piped stdin / stdout and NO discovery file (the state under a client while the application is closed), answered
`ping` before and after the operation, then exited 0 within 0.03 s when its stdin closed:

| Operation on the RUNNING relay | Result | After the relay exited |
|---|---|---|
| overwrite in place | refused (`PermissionError`) | OK |
| delete | refused (access denied, 5) | OK |
| `MoveFileEx(staged, relay, MOVEFILE_REPLACE_EXISTING)` | refused (5) | OK |
| rename the running `.exe` to `.exe.old`, then write the new `.exe` under the old name | **OK** | — |
| delete that `.old` while the relay still runs | refused (5) | OK |
| rename the whole install directory | **OK** | — |
| delete the install directory | refused (5) | OK |

The start-up cleanup, verified on Windows (2026-12-20, MSVC Release, engine 85752b14 + this change; three window-less
launches of a build tree): no `.old` → no line; a stale `.old` → `Removed <binary directory>\emeraude-mcp-relay.exe.old,
the MCP relay an update replaced.` (Info) and the file gone; a `.old` RUNNING as a relay → `Kept … (<the system's
text, "Accès refusé." on that French Windows>): an AI client still runs it, or this user cannot write there. The next
start tries again.` (Info), the file kept, the relay alive, then deleted once it exited. No other `[Error]` than the
wave-writer run's usual "no audio input device".

**Not proven (needs a person at the machine)**: a real installer run while a logged-in Claude Desktop holds the
relay, then the new relay taken at Claude Desktop's restart — item `mcp-relay-locked-during-a-windows-update`, kept
for that proof alone.

### Verified on Linux (2026-12-12, worktree build on engine add89865 / base 0ad1ea0)

- **Relay, mock bench**: `tools/mcp-relay-bench.py --relay <binary>`, 26 / 26 at the time (28 cases since 2026-12-13, 29 since 2026-12-24) (away answers, parse error, batch,
  notification, non-loopback refused, appearance + `list_changed`, byte-for-byte relaying, negotiated version header,
  modern base64 `Mcp-Name`, an SSE answer on one line, a crash mid-call, a stale token, a restart with a new token, exit
  0 within 2 s when stdin closes); 8 parallel runs, 8 / 8.
- **Relay, real application**: `--discovery <test instance's mcp-endpoint-17779.json>`, 3 / 3 (`initialize`,
  `tools/list` 307 tools, exit with the input).
- **Installer**: a scratch program calling `ClientInstaller::run()` on scratch paths, with `CLAUDE_CONFIG_DIR` pointing
  at a scratch directory (Claude Code then reads and writes `$CLAUDE_CONFIG_DIR/.claude.json` only — the user's
  `~/.claude.json` and Claude Desktop file kept the same SHA-256): 25 / 25 (Desktop: missing directory, creation,
  merge, `.bak` byte for byte, idempotent re-install, uninstall, four hostile files, an oversized file, a missing
  relay; Code: real `claude` 2.1.346 install / re-install / another relay = "registered, not current" / uninstall; a
  stop before the run) and 2 / 2 with `claude` out of PATH (the command handed back); with `claude` out of PATH and
  given as the LAST known location after a missing path and a non-executable file: 4 / 4 (those two passed over, then
  status, install and uninstall through it).
- **Test instance** (window-less, 7780 / 17779, validation layer loaded, 0 `VUID-`): the three commands and their
  refusals (already running, unknown client, missing argument); `shutdown` while a slow `claude` ran (a fake one
  sleeping 60 s): killed, exit 0 in 0.63 s.
- **The binary named** (2026-12-12, on engine 22642a98 + this change): installer bench 25 / 25, 2 / 2 out of PATH (the
  bare command, no `executable`), 7 / 7 through a known location (`executable` = that path, the command starts with
  it, a path with a space quoted); the test instance's journal lines end with `Executable: <home>/.local/bin/claude`.
- **Console outcome** (engine 22642a98, base 2ca7e49; same instance, `CLAUDE_CONFIG_DIR` scratch):
  `Core.lastMCPClientOutcome()` answers "No MCP client operation has ended yet." before any operation, then the outcome
  of install, uninstall and status in turn; one journal line per operation.
- Not run anywhere: a real Claude Desktop registration (the only Claude Desktop on the three test machines is the
  user's own, on Linux; macOS and Windows have none, and their status answers "not installed"). Run by the user on
  2026-12-13: below.

### Verified on Linux with a real installation (2026-12-13, the user's own Claude Code and Claude Desktop)

The user installed both from the application's page (a Release build of engine `65d6a393`). Read afterwards:
- Claude Code: the user-scope entry is the relay of the build directory with the absolute discovery file and
  `--name <client name>`; the discovery file 0600, the server on its settings port.
- Claude Desktop: the entry merged; every other key and value identical to the `.bak` (compared as JSON; the keys
  re-sorted, accepted). **Defect found**: the file was 0600, the new one 0664 — fixed in the base (above).
- **Defect found** by a probe through the registered relay, `initialize` sent at once: the relay's own answer (title
  `<name> (not running)`, 287 characters of instructions) while the application ran; sent 2 s later, the application's
  (1552 characters). Fixed by the first verdict (above).
- After both fixes: the probe 3 / 3 gets the application's answer with `initialize` sent at once (1552 characters, 320
  tools); a missing discovery file still answers "not running" in 1 ms; the mock bench 28 / 28 (two new cases: an
  `initialize` sent at once reaches the running application; a server that never answers is ruled away after 2.0 s) —
  the former relay fails exactly those two (26 / 28). On a window-less test instance (other ports, validation layer
  loaded, 0 `VUID-`, 0 `[Error]`): the real bench 3 × 3 / 3 (307 tools), an immediate `initialize` 3 / 3 answered by the
  application in 1 ms, the former relay `(not running)`.
- macOS and Windows (2026-12-13, peers, engine `c4d0ec72`): builds 0 warning (Windows Release and Debug), mock bench
  28 / 28 on both (the silent server ruled away at 2.0 s), real bench on a window-less test instance 3 × 3 / 3 (307
  tools), 0 `VUID-`.
- The client closing stdout during an event (2026-12-24, Linux): the mock bench 29 / 29 with the AddressSanitizer and the
  Release relays; the former relay fails the new case under AddressSanitizer (28 / 29). Without AddressSanitizer that case
  only checks the exit code.
  macOS (Apple M6, AppleClang 21) and Windows (MSVC 19.44), the same day, engine 1f349ffb: builds Release and Debug 0 / 0,
  mock bench 29 / 29 in Release and Debug and under AddressSanitizer, no report; the relay of 32391917 fails the new case
  alone under AddressSanitizer on both, in `SSEDecoder::endLine()`. MSVC's AddressSanitizer exits with 1, the exit code
  the case expects: only the search for its report tells them apart.
- Still unverified: Claude Desktop actually starting the relay and listing the tools.

### Verified on macOS and Windows (2026-12-12, peer sessions)

Heads: round 1 on engine 58563a57 / base 4a14a32 (Windows with the constructor fix later pushed as base 2ca7e49);
round 2 on engine 22642a98 / base 2ca7e49. Test instances window-less on 7780 / 17779, validation layer loaded,
`CLAUDE_CONFIG_DIR` pointing at an empty scratch directory for every `claude` run; "claude-desktop" was never installed
nor removed.

| | macOS 27.2.1, Apple M6 (MoltenVK), AppleClang 21 | Windows 11, RTX 3500 Ada Laptop (driver 596.58), MSVC 14.44 |
|---|---|---|
| Builds | Release, 0 warning (`-Wdocumentation`, `-Wshadow-all`) | Release and Debug, `/W4 /WX`, 0 warning — after base 2ca7e49 (C2440 on base 4a14a32: base `docs/caution-points.md`) |
| Relay placement | `<app>.app/Contents/MacOS/emeraude-mcp-relay` | `emeraude-mcp-relay.exe` beside the executable (Release and Debug) |
| Base suite / `BaseProcess*` | 2935 passed, 7 skipped / 14 | 2935 passed, 4 skipped (6 disabled) / 14 (`aBatchFileIsRefused` included) |
| Relay benches | mock 26 / 26, real 3 / 3 (307 tools) | mock 26 / 26, real 3 / 3 (307 tools) |
| `claude` found | in PATH (`~/.local/bin`) | in PATH, then with `%USERPROFILE%\.local\bin` REMOVED from the instance's PATH: found at the known location `claude.exe` — the fallback proven |
| Install / uninstall / status (`lastMCPClientOutcome`) | registered + current, removed, both clients; ~1 s each | same, both runs; 1–2 s each |
| Registered line (`claude mcp get`) | the relay in `Contents/MacOS`, argument `~/Library/Preferences/org.ln-isle.projet-alpha/mcp-endpoint.json --name ProjetAlpha` | the relay `.exe`, argument `%LOCALAPPDATA%\LNIsle\projet-alpha\mcp-endpoint.json --name ProjetAlpha` |
| Shutdown | exit 0, 0 `VUID-`, the discovery file removed | exit 0, 0 `VUID-`, the discovery file removed |
| Left behind | nothing in either `.claude.json`, no Claude Desktop directory created, 0 capture | the same |

On Windows the configuration directory, hence the discovery file, is under `%LOCALAPPDATA%`, not `%APPDATA%`
(`FileSystem::configDirectory()`).

**The binary named, Windows** (round 3, engine 0f461cc5 / base 2ca7e49; Release `/W4 /WX` 0 warning): with
`%USERPROFILE%\.local\bin` removed from the instance's PATH (`where claude` finds nothing), the status answers
`executable` = `C:\Users\<user>\.local\bin\claude.exe` and a `command` starting with that path, unquoted; install,
uninstall and status succeed through it (1 s each) and the three journal lines end with `Executable: <that path>`. That
first word, typed in a PowerShell whose PATH lacks `.local\bin` (`claude` not found there), runs: `<path> --version` →
`2.1.346 (Claude Code)`. Shutdown exit 0, 0 `VUID-`, 0 `[Error]`, nothing left in either `.claude.json`, 0 capture.
