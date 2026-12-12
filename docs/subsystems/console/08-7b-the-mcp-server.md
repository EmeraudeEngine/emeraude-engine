## 7b. The MCP Server (`MCP/`, 2026-09-27)

Every typed command is also a Model Context Protocol tool, served over Streamable HTTP by
`MCP::Server` (owned by `Controller`, started in `onInitialize()` when `Core/MCP/Enabled`, and live by
`Controller::setMCPEnabled()` since 2026-12-11). Operator view (settings, connecting Claude Code, security):
[`docs/ai-runtime-control.md`](../../ai-runtime-control.md) § The MCP server. For a human reader:
[`docs/schemas/mcp-map.html`](../../schemas/mcp-map.html) (inside a call) and
[`docs/schemas/mcp-in-an-application.html`](../../schemas/mcp-in-an-application.html) (who opens it, across launches, per OS).

| File | Role |
|---|---|
| `MCP/Protocol.hpp/.cpp` | Everything that is not a socket: tool names, `collectTools()`, `toolDefinition()` (schema from the signature), `jsonToArguments()`, `callResult()` (image reduction), JSON-RPC envelopes, the safe JSON accessors |
| `MCP/Configuration.hpp/.cpp` | How the application shapes its server (a value given to `Core`'s constructor, 2026-12-10; it replaced `ApplicationGuide`): the client name the tool names are budgeted for, the instructions supplement, the default `Enabled` / `Port`, the exposure allowlist |
| `MCP/ClientInstaller.hpp/.cpp` | Registers the relay (`tools/mcp-relay/`) with Claude Code / Claude Desktop, on its own thread: § 7c, [`08-7c-the-mcp-relay.md`](08-7c-the-mcp-relay.md) |
| `MCP/Server.hpp/.cpp` | The MCP protocol on emeraude-base `Network::HTTPServer` (HTTP/1.1, limits, Host / Origin / bearer checks, SSE streams — extracted there 2026-10-04 for resource sharing, base `docs/subsystems/source-tree/24-network-http-server.md`): one endpoint `/mcp`, dual-era dispatch, the main-thread queue, the stream registry by connection id |

**Rules that keep it solid — each one answers a defect found while building it:**

- **Threads**: every socket operation on the server's network thread; the console tree only on the main
  thread. `tools/list` and `tools/call` are queued (`enqueue()`, ≤ 64) and run by
  `processPendingRequests()` from `Controller::poll()`; the answer is `asio::post`ed back. `initialize`,
  `server/discover`, `ping`, `subscriptions/listen` are answered on the network thread (no tree needed).
  A tool result with an image is BUILT on the network thread (the PNG is read and reduced there, never
  between two frames).
- **Client JSON**: only through `member()`/`stringMember()`/`boolMember()` — jsoncpp aborts the process
  on a type-mismatched access (`docs/caution-points.md` § Console / MCP).
- **Stale pointers**: a command may change the tree; the batch rebuilds its tool list when
  `Controller::consoleTreeRevision()` moved.
- **Names**: `toolName()` — the OBJECT that holds the command (its `Service` suffix dropped), `_`, the command:
  `Core.SceneManagerService.PostProcess.select` → `PostProcess_select`, `Core.RendererService.screenshot` →
  `Renderer_screenshot`, `Stage.loadDemo` → `Stage_loadDemo`; a command of `Core` itself is named alone
  (`shutdown`). The budget is `64 − len("mcp__<client name>__")` characters of `A-Za-z0-9_-` (Claude Code's limit;
  `Configuration::maxToolNameLength()`): 49 for `emeraude`, 46 for an 11-character name. An invalid or colliding
  name is left out and traced once.
  ⚠️ **The object-command rule replaced the full path on 2026-12-10** (owner decision): the full path
  (`SceneManager_DirectionalPushModifier_setDirection`, 49) no longer fit once an application registers the server
  under its own name — 14 component-adapter tools of projet-alpha were longer than 44 characters (measured
  2026-12-10, engine 49aa2d39, 307 / 320 tools). The longest name is now about 36 characters. Two objects of the same
  name holding the same command would collide: both are refused, `rejectedCommands` says so and the bench fails. Aliases are merged: `Command::primaryName()` is the first name of the
  list the command was bound with; `Command::description()` is the description without the usage line.
  ⚠️ **A command whose tool name does not fit is NOT a tool**, and a start-up warning used to be the only sign:
  `CelestialClock.findObservationWindows` (50) and `DirectionalLight.setShadowMapRenderedOnce` (54) stayed out of
  reach of every MCP client until 2026-11-29. Fixed by a shorter FIRST name, the old one kept as a console alias:
  `findObservations`, and `setShadowMapStatic` on the four light types (the budget left by `SceneManager_<Type>_` is
  19 characters for `DirectionalLight`, 21 for `CelestialClock`). The guard: a `tools/list` result carries
  `_meta["org.emeraude-engine/rejectedCommands"]` (`MetaRejectedCommandsKey`, one sentence per rejected command, an
  empty array when there is none) and `tools/mcp-conformance.py` FAILS on a non-empty one. Verified on Linux: 0
  rejected, the five new tool names listed, the old names still called from the console; bench 2191 / 2191.
  macOS and Windows, 2026-11-29 (engine 8b92c554): 0 warning, `rejectedCommands` `[]`, the five names listed among
  320 tools, both names in `SpotLight.help()`, the two "not exposed as a tool" warnings gone, bench 2191 / 2191.
- **Named → positional arguments**: `jsonToArguments()` leaves an `ArgumentType::Undefined` HOLE for an
  omitted argument followed by a supplied one; `selectArgument()` and the `std::optional` extractor read
  a hole as "not supplied". The command line never produces one.
- **Images**: `Output::image(path, mime, text)` / `CommandResult::image(…)` (kind `Image`) references a
  FILE; a text channel prints the message (TCP 7777 adds `path`), the MCP channel reduces it to
  1568 px (`Processor::downsample`, area filter) and inlines it. `Renderer.screenshot()` uses it.
- **List changes**: `Controller::markConsoleTreeChanged()` (called by `ControllableTrait` registration,
  binding and `Controller::add()/remove()`) increments `consoleTreeRevision()`; the server announces
  `notifications/tools/list_changed` on modern (`subscriptions/listen`, tagged with the subscription
  id) and handshake-era (GET) streams.
- **Shutdown**: the destructor posts, on the network thread, a graceful closure of each modern stream
  (its final response) and the closing of every socket, waits at most 3 s, then stops the loop — the
  same "close before join" order as `RemoteListener`.
- **Verification**: `tools/mcp-conformance.py` (both eras, headers, security, malformed JSON, every
  tool's validation, screenshot, keep-alive/pipelining/concurrency, streams; `--trigger-list-change`; the client
  name and its budget from the list's `_meta`, `--expect-client-name`).
  The official TypeScript SDK clients v1 (1.30.1) and v2 (2.1.0) were run against it on 2026-09-27.

### Lifecycle, token and discovery file (2026-12-11)

Owner decisions of 2026-12-11, for an install with no step a user has to understand: the engine's stdio relay
(§ 7c, [`08-7c-the-mcp-relay.md`](08-7c-the-mcp-relay.md); a `.mcpb` package was set aside on 2026-12-12 for an
in-application install button) finds the server through this file. `Controller::startMCPServer()` /
`stopMCPServer()` are the only two paths; `onInitialize()`, `poll()` and `onTerminate()` call them.

- **A token, always.** An empty `Core/MCP/BearerToken` gets a NEW random one at each start
  (`Base::Network::secureRandomHex()`: 32 bytes of LibreSSL's `RAND_bytes()`, 64 hex characters); a generator failure
  keeps the server CLOSED (never open without a token: any local process could drive the application). A token set in
  the settings still wins. The token is never traced. ⚠️ Consequence: `claude mcp add --transport http <name> <url>`
  without a header no longer works; a client reads the token in the discovery file (`--header "Authorization: Bearer
  <token>"`), and `tools/mcp-conformance.py` takes `--discovery <file>` (or `--token`).
- **The discovery file** `<configuration directory>/mcp-endpoint.json` (`Controller::MCPDiscoveryFilename`,
  `FileSystem::configDirectory()`, beside `settings.json`; `--config-directory` moves it with the rest). ⚠️ A run
  opened by `--enable-mcp=PORT` writes `mcp-endpoint-<PORT>.json` instead (owner decision 2026-12-11): a test instance
  beside the user's, in the same configuration directory, never replaces the user's file — a client would otherwise
  reach the test. The file holds one JSON line, `url`, `port` (the one actually bound), `token`, `pid`,
  `clientName`, `application`, `version`. Made private BEFORE the token is written into it (POSIX: `0600`; Windows:
  `std::filesystem::permissions` only toggles the read-only attribute, so the file keeps the ACL inherited from the
  configuration directory in the user's profile — the user, SYSTEM and the administrators, measured 2026-12-11; owner
  decision: no explicit ACL, an administrator can take any file anyway), written aside then
  renamed (a reader never sees half of it); removed by `stopMCPServer()` BEFORE the server stops, and only while it
  still holds what this process wrote (another instance sharing the directory may have replaced it). A crash leaves it
  behind: its port answers nothing or a 401, a client treats both as "the application is not running".
  `Core.remoteConsoleStatus()` gives its path (`mcpDiscoveryFile`), never its content.
- **Port fallback**: the settings port taken (in use, or access denied — Windows reports a port held exclusively that
  way), the server listens on a port the system chooses (`Network::HTTPServerOptions::fallbackToEphemeralPort`), with
  a warning; the discovery file gives it. `--enable-mcp=PORT` is a test's port: STRICT, no fallback. ⚠️ On Windows a
  listener used to set `SO_REUSEADDR`, which lets a bind SUCCEED on a port another non-exclusive socket holds (both
  then share it, and no fallback triggers): since 2026-12-11 every engine listener (MCP, TCP 7777, `Net::TCPServer`)
  goes through `Base::Network::setListeningAddressSharing()` — `SO_EXCLUSIVEADDRUSE` on Windows, `SO_REUSEADDR` on
  POSIX.
- **Live start and stop**: `Controller::setMCPEnabled(bool)` (inline, atomic: any thread, nothing to export on
  Windows) records the request; the next `poll()` saves `Core/MCP/Enabled` (the choice holds at the next launch) and
  starts or stops the server on the main thread. A start reads the settings of that moment (address, port, token); a
  run launched with `--enable-mcp=PORT` keeps that port and saves nothing (the argument promises untouched settings). The console command `Core.setMCPEnabled(enabled)` is
  `CommandExposure::ConsoleOnly`: an MCP client would cut its own connection, and a client must not open the door
  itself.

### The application's part (2026-11-28, a configuration since 2026-12-10)

The server is the APPLICATION's face, not only the engine's (owner decisions, 2026-11-28). Operator recipe:
`docs/ai-runtime-control.md` § The MCP server.

- **The contract is a `Console::MCP::Configuration`, nothing else** (owner decision 2026-12-10: "un configurateur au
  niveau de core pendant la construction pour finaliser la forme du MCP, son identification, ses paramètres et ce
  qu'expose le moteur"). A value object with chained setters: `setClientName()`, `setGuide()`, `setEnabledByDefault()`,
  `setDefaultPort()`, `expose()`. It replaced `ApplicationGuide` (2026-11-28), which only carried the supplement. Every piece of live state and every action
  of the application stays a TOOL — a typed command of its own `ControllableTrait`. Resources and prompts stay set
  aside (below).
- **Identity needs no new data**: `makeServerInfo()` builds `serverInfo` from `Identification` (application name and
  version); `title` cites the engine (`EngineName` + its version), as does the first sentence of the instructions.
- **The configuration is a constructor argument of `Core`** (`Console::MCP::Configuration`, last parameter, carried
  to `Controller`, then to `Server`, which copies it). ⚠️ Forced by the start order: the server starts INSIDE `Core`'s constructor
  (`initializeBaseLevel()` → `Controller::onInitialize()`), before the application's constructor body and before an
  override can be called. A setter or a virtual hook would come after a client could already have read the engine's
  text alone, and `server/discover` is cacheable for an hour (`ttlMs`).
- **Threads**: `Server::m_announcement` (`MCP::Announcement`: `serverInfo` + `instructions`) is written by the
  constructor BEFORE `m_http.start()` and never afterwards — immutable after publication, read by the network thread
  (`initialize`, `server/discover`, every modern result through `makeResult()`) and by the main thread without a
  lock. The `tools/call` answer, built on the network thread from a posted lambda, carries its own COPY of the
  announcement (no `this` in that lambda).
- **The supplement is application DATA** (`announcedInstructions()`, `Server.cpp`): over
  `Configuration::MaxInstructionsBytes` (4096) it is refused as a WHOLE with an error — half a guide misleads —
  and the engine's text is announced alone; invalid UTF-8 becomes U+FFFD with a warning; a total over
  `ClientInstructionsBudget` (4096 characters, what Claude Code 2.1.332 was MEASURED to keep on 2026-11-29; 2048 until
  then, from user reports) is announced whole with a warning.
- **The client name is the application's** (`setClientName()`, owner decision 2026-12-10: projet-alpha registers as
  `ProjetAlpha`): 1 to 24 characters of `A-Za-z0-9_-`; refused with an error otherwise, and absent, it is derived from
  the application name (`Configuration::clientNameFrom()`: other characters dropped, `emeraude` when nothing is
  left). The server traces it at start-up (the Controller then names the discovery file and the `claude mcp add` command
with its `Authorization` header, the token itself left out) and gives it in every
  `tools/list` `_meta` (`org.emeraude-engine/clientName`, `org.emeraude-engine/maxToolNameLength`). ⚠️ The engine
  cannot impose it: the client chooses the label it registers. A longer label than the declared one shortens the
  real budget, and a tool near the limit fails in that client only.
- **No application prefix on tool names**: the application's top-level console object is the namespace (`Stage_…`).
- **The default parameters are the application's**: `setEnabledByDefault()` / `setDefaultPort()` replace the engine's
  `DefaultMCPEnabled` / `DefaultMCPPort` as the defaults written on first run (`Controller::onInitialize()`); the
  value in the settings file still wins, and `--enable-mcp=PORT` still overrides both for one run.
- **The exposure is an ALLOWLIST over the engine's tree** (owner decisions 2026-12-10). `expose("<console path>")`
  names a whole branch (`Core.WindowService`) or one command (`Core.RendererService.screenshot`), written as the
  console shows it (`Configuration::covers()`: the same path or a dotted child — `Core.Window` does not cover
  `Core.WindowService`). No call = the whole engine (projet-alpha, the engine's testbed). After one call, only what
  is listed: an engine service added later stays hidden until the application lists it. The application's own
  objects (outside `Core`) are ALWAYS exposed. A hidden command is filtered in `collectTools()` BEFORE the name
  checks: absent from both eras' lists, `Unknown tool` to `tools/call`, never part of a collision, and still a console
  command (TCP 7777, the in-app console). A listed path that covers no command is traced (each time the set
  changes), not refused: a node may appear later (a scene's `PostProcess`).
- **State off the main thread is published, never awaited by blocking**: the publisher writes into a store the main
  thread owns, a read-only tool reads it; an action answers "accepted" and its outcome is read back through the
  state tool — or, for one call that carries the action to its end, through a deferred result (next point). A publishing command reached through the console must not become a tool: it is
  bound `ConsoleOnly` (next point).
- **Deferred results** (`Console::Deferral`, owner decisions 2026-12-11). A command whose outcome comes later (from
  another process, a web page, a job) returns `CommandResult::deferred(Deferral::create(wait, fallback))`, keeps the
  `Deferral` (copies share one state) and calls `complete(result)` on the main thread when the work ends.
  - **The MCP server waits, without blocking**: `processPendingRequests()` finds the `OutputKind::Deferred` mark the
    result carries (after the fallback's own outputs), strips it and parks the call (`Server::WaitingCall`); the
    deferral's listener posts the real result when `complete()` runs, and `expireWaitingCalls()` (each
    `processPendingRequests()`) answers the **fallback** once `wait` has passed (traced: `answered its fallback`).
    A `complete()` after that is ignored (it returns false). A command that completes before it returns (the work
    ended at once) is answered at once with the result. `~Server` detaches the listeners.
  - **Every other caller gets the fallback at once**: the in-application console and the remote console (TCP) print
    the fallback's outputs and skip the mark (`Controller::executeCommand()`, `RemoteProtocol::makeResponse()`), so a
    deferred command answers there exactly as a non-deferred command that returns its fallback.
  - **The fallback must be useful alone**: it is what a console user sees, and what an MCP client gets after the
    wait — typically a job id and the tool that reads the outcome later.
  - The wait counts from `create()` and stays below the clients' own request timeouts (an MCP client gives up on a
    call it waits for too long). The mark holds a `shared_ptr` to the state; nothing waits on a thread.
- **A console-only command is not a tool** (`Console::CommandExposure`, owner decision 2026-11-28). The projection
  was "every typed command is a tool"; the publish pattern breaks it: a web page publishes through the console
  (`window.engine.execute("<command>")` in projet-alpha), so the publishing command would be a tool too — a client
  would see it, could call it and write a false state. `bindCommand(…, hints, CommandExposure::ConsoleOnly)` keeps it
  out: `appendTools()` (`Protocol.cpp`) skips it, so it is in neither era's `tools/list`, and `tools/call` answers
  `Unknown tool` (-32602) exactly as for a name that does not exist — no second check. A separate attribute, not a
  `CommandHint`: the hints are "never enforced", this one is.
  ⚠️ **Not a security boundary**: the command still runs from the local console, from TCP 7777 and from any page
  holding the console driver; what it writes is application DATA, validated like any input.
  ⚠️ Binding or unbinding one moves `consoleTreeRevision()`: the server announces a `tools/list_changed` for a list
  that did not change. Harmless (the client reads the same list again), left as is.
  Verified 2026-11-28, Linux, with two commands of projet-alpha's `Stage` marked `ConsoleOnly` for one temporary
  build (one of each `bindCommand` overload): both still answered from TCP 7780, `describeCommands()` gave 2
  `consoleOnly` out of 327 (aliases included), `help` printed the line twice, and `tools/mcp-conformance.py
  --expect-hidden-tool Stage_openMenu --expect-hidden-tool Stage_unloadAct` passed 2149 / 2149. No engine command
  is `ConsoleOnly` today: the first user is projet-alpha's page-state publication.
- **Verified 2026-11-28, Linux** (window-less, ports 7780 / 17779, `coordinates-debug`): `serverInfo` =
  `projet-alpha` 0.7.51, title `projet-alpha (emeraude-engine 1.3.2)`; `tools/mcp-conformance.py
  --trigger-list-change --expect-server-name projet-alpha --expect-instructions-end …` 2155 / 2155. Refusal paths,
  one temporary build each: 4097 bytes → the error above, 572 characters announced (the engine's part alone);
  4096 bytes → announced whole (4670 characters) with the budget warning; a `0xFF` byte → U+FFFD and the warning;
  an empty guide → 572 characters, no trace. Every run exited 0. The four refusal runs predate the last signature
  rework (`Announcement`); `announcedInstructions()` was not touched by it and the bench was run again on the final
  binary.
- **A real client session, 2026-11-29** (Linux, `claude -p` 2.1.332 with `--mcp-config` on a window-less test
  instance, one temporary build whose supplement was 600 numbered markers, 3600 characters): the client received the
  identity sentence (`This server is projet-alpha 0.7.51, an application running o…`) and the supplement; of 4174
  announced characters it kept exactly 4096 — the model's last complete marker ended at character 4096 and the
  client's debug log says `Server instructions truncated from 4174 to 4096 chars`. The constant was corrected.
- **Verified 2026-11-28 on the three OS** (heads projet-alpha d6a2611a, engine 33cbff69, base 2378cc7): macOS
  (Apple M6, MoltenVK) — Release 0 warning, `-Wdocumentation -Werror` clean on the touched TUs, bench 2155 / 2155,
  0 `VUID-`, exit 0; Windows (MSVC 14.44, `/W4 /WX`) — Release and Debug 0 warning, the wide-character `Core`
  constructor compiled, bench 2155 / 2155, exit 0. `serverInfo` identical on the three. `CommandExposure` compiled
  on the three; its runtime path (`--expect-hidden-tool`) ran on Linux only, no shipped command being `ConsoleOnly`.

**Owner decisions (2026-09-27) that shaped it**: a pure PROJECTION of the console registry (a command added in
`onRegisterToConsole()` is a tool, no second declaration — an external stdio bridge was rejected); one tool per typed
command; TCP 7777 coexists on the same registry; loopback and closed by default, a bearer token mandatory off
loopback (and on loopback too since 2026-12-11: a random one when none is set, § Lifecycle, token and discovery file); both protocol eras (2026-07-28 and the handshake era, which Claude Code's v1 client runtime still speaks); in
the engine (LGPLv3), a capability of the free runtime.

**Set aside (owner, 2026-10-13, after the first real Claude Code session)**: progress notifications for long calls (an
SSE response and a progress hook in the command contract), resources (read-only state without a tool call), a minted
`Mcp-Session-Id` for legacy clients that insist on one, a per-command `outputSchema`. None is implemented; reopen one
only for a client that needs it.

⚠️ **A broken SSE stream loses the in-flight request** (no resumability in 2026-07-28): a long command must stay safe
to re-issue. ⚠️ **No C++ MCP SDK is vendored**: those found (gopher-mcp, fastmcpp) throw or pull heavy dependencies —
read them as references only (`-fno-exceptions`, LGPLv3).
