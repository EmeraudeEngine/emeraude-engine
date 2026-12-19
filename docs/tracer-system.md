# Tracer System

> **FUNDAMENTAL RULE:** One trace = one complete log entry. A trace object creates a single entry with its own metadata (timestamp, thread, severity, source location). **NEVER use multiple traces to compose a single logical message.** Use `"\n"` within a single trace for multi-line content, or use a named trace variable to build the message across scopes.

The Tracer system provides logging with three distinct forms. **Choose the appropriate one based on your use case.**

The Tracer always appends a final newline. For multi-line content within a single trace, use `"\n"`.

## 1. Static Methods (Simple Messages)
Use `Tracer::level(tag, message)` for **simple messages without variables** (most performant):

```cpp
Tracer::info(ClassId, "Initialization complete.");
Tracer::warning(ClassId, "Feature not supported on this platform.");
Tracer::error(ClassId, "Failed to load configuration file.");
Tracer::fatal(ClassId, "Critical system failure.");
Tracer::debug(ClassId, "Entering function.");  // Only in DEBUG builds
```

## 2. Trace Classes — Inline (Formatted Messages)
Use `TraceLevel{tag} << ...` for **messages with variables or formatting**:

```cpp
TraceInfo{ClassId} << "Found " << count << " devices.";
TraceWarning{ClassId} << "Texture '" << name << "' not found, using fallback.";
TraceError{ClassId} << "Vulkan error: " << vkResultToCString(result);
TraceFatal{ClassId} << "Cannot allocate " << size << " bytes.";
TraceDebug{ClassId} << "Value: " << value;  // Only in DEBUG builds
```

## 3. Trace Classes — Named Variable (Multi-scope Messages)
Use a **named variable** when the message is built across multiple scopes, conditionals, or loops.
This produces **a single coherent trace entry** regardless of how many `<<` calls contribute to it:

```cpp
TraceWarning trace{ClassId};
trace <<
    "\n"
    "==============================" "\n"
    "  REPORT TITLE" "\n"
    "==============================" "\n";

if ( hasData )
{
    trace << "Data: " << data << "\n";
}

for ( const auto & item : items )
{
    trace << "  - " << item.name() << " (" << item.size() << " bytes)" "\n";
}

trace << "==============================";
// The trace is emitted as a single log entry when 'trace' goes out of scope.
```

## Critical Rules

1. **Always use braces `{}`** for Trace classes, never parentheses `()`:
   ```cpp
   TraceInfo{ClassId} << "Message";   // ✓ CORRECT
   TraceInfo(ClassId) << "Message";   // ✗ WRONG - compiles but inconsistent
   ```

2. **Use static methods for literal strings** (no variables):
   ```cpp
   Tracer::error(ClassId, "Connection failed.");  // ✓ CORRECT - more performant
   TraceError{ClassId} << "Connection failed.";   // ✗ Unnecessary overhead
   ```

3. **Use Trace classes when formatting is needed**:
   ```cpp
   TraceError{ClassId} << "Error code: " << code;  // ✓ CORRECT
   Tracer::error(ClassId, "Error code: " + std::to_string(code));  // ✗ Unnecessary string concatenation
   ```

4. **Each trace must be a coherent, self-contained message**:

   Each call to the Tracer creates an independent log entry with its own metadata (timestamp, thread ID, source location, severity). Therefore, **one trace = one complete piece of information**.

   ```cpp
   // ✗ WRONG - Multiple traces for one logical message
   TraceInfo{ClassId} << "========== Configuration ==========";
   TraceInfo{ClassId} << "Device: " << deviceName;
   TraceInfo{ClassId} << "Vendor: " << vendorName;
   TraceInfo{ClassId} << "====================================";

   // ✓ CORRECT - One trace, one-liner
   TraceInfo{ClassId} << "Device '" << deviceName << "' (Vendor: " << vendorName << ")";

   // ✓ CORRECT - One trace, multi-line via named variable
   TraceInfo trace{ClassId};
   trace << "Configuration:" "\n";
   trace << "  Device: " << deviceName << "\n";
   trace << "  Vendor: " << vendorName;
   ```

5. **Use `"\n"` for multi-line content**, never multiple trace calls:
   ```cpp
   // ✓ CORRECT - Single trace with newlines
   TraceInfo{ClassId} <<
       "Pipeline stats:" "\n"
       "  Shaders: " << shaderCount << "\n"
       "  Passes: " << passCount;

   // ✗ WRONG - Multiple traces for what should be one message
   TraceInfo{ClassId} << "Pipeline stats:";
   TraceInfo{ClassId} << "  Shaders: " << shaderCount;
   TraceInfo{ClassId} << "  Passes: " << passCount;
   ```

## Available Severity Levels
| Static Method | Trace Class | Use Case |
|---------------|-------------|----------|
| `Tracer::debug()` | `TraceDebug{}` | Development debugging (DEBUG builds only) |
| `Tracer::info()` | `TraceInfo{}` | General information |
| `Tracer::success()` | `TraceSuccess{}` | Successful operations |
| `Tracer::warning()` | `TraceWarning{}` | Non-critical issues |
| `Tracer::error()` | `TraceError{}` | Recoverable errors |
| `Tracer::fatal()` | `TraceFatal{}` | Unrecoverable errors |
| N/A | `TraceAPI{}` | External API calls (Vulkan, OpenAL, etc.) |

⚠️ **Fatal = the run ends, and only the code that ends it says so.** A function whose caller may recover (try the next
device, retry a swap-chain recreation, run without an optional service) traces an **Error**; the caller that gives up
traces the Fatal. A downstream crash reporter classifies a run by its **first Fatal**: a Fatal on a recovered path
files a later, unrelated crash under it (found in production crash reports, 2026-10-22; fixed in 1.1.0:
`Device::create()` / `createDevice()`, the whole `Vulkan::SwapChain`, `Physics::Manager::onInitialize()` — the end of
the run stays a Fatal of `Graphics::Renderer`, `Core`). Changing a traced message or its level changes that
reporter's signature for the cause: note the version.

## Console Output Encoding (Windows)

Traces are written as **raw bytes** to `std::cout`. On Windows the console renders those
bytes through its *output code page*, which defaults to an OEM one (437, 850, 1252, …) —
never UTF-8. A perfectly valid UTF-8 message therefore displayed as mojibake: an accented
file path traced with `TraceInfo` came out as `Ã©` or `├⌐`, which reads exactly like an
encoding bug in the traced data and sends you hunting in the wrong place.

The `Tracer` constructor now calls `enableConsoleUTF8Output()` (`#if IS_WINDOWS`), which
switches the attached console to `CP_UTF8` **before the first trace is emitted**. The
previous code page is saved and restored by `restoreConsoleOutputCodePage()` in the
destructor — the console object is shared with the parent shell, so leaving it on UTF-8
after exit would change the shell's behaviour behind the user's back.

| Situation | Behaviour |
|---|---|
| Development build (CONSOLE subsystem) | The console is switched to UTF-8, then restored at exit. |
| Public release build (WINDOWS subsystem, no console) | `GetConsoleOutputCP()` returns 0 → no-op, nothing to restore. |
| Several CEF sub-processes sharing one console | The first `Tracer` switches it; the others see `CP_UTF8` and take the early return, so they never save UTF-8 as a "previous" value to restore. |
| Output redirected to a pipe or a file (IDE run window, `> log.txt`) | **The code page is irrelevant** — the bytes are UTF-8 and it is the reader's decoding that matters (IDE console encoding, text editor). |

> [!IMPORTANT]
> This fixes the **rendering** only. A trace showing a wrong character can still come from
> genuinely corrupted data upstream — typically a `std::filesystem::path` built implicitly
> from a UTF-8 `std::string` or `const char *`, which goes through the ANSI code page on
> Windows. Always build such paths with `Base::IO::u8path()` and convert back with
> `Base::IO::toU8String()`. Note that streaming a `std::filesystem::path` directly into a
> trace (`<< somePath`) uses `path::operator<<`, i.e. a lossy ANSI conversion on Windows —
> stream `IO::toU8String(somePath)` instead. The decisive test to tell the two apart: if
> the *behaviour* is also wrong (`IO::fileExists()` failing on a file that exists), the
> data is corrupted; if only the display is wrong, it is the console.

## Log File (TracerLogger)

Besides the console, the Tracer can write every entry to a file through `TracerLogger` (a worker thread,
flushed after each batch, so the lines written before a crash are on disk).

- **When**: `Core/Tracer/EnableLogger` (engine default `false`), the `-l/--enable-log <path>` argument, or the
  application's forcing setting key (below) — all read in `Tracer::lateSetup()`, i.e. inside
  `PrimaryServices::initialize()`, in the `Core` constructor.
- **Where**: `<cache directory>/journal-<process name>.<log|json|html>` (`generateLogFilepath()`; the main
  process is named `main`). A child process started with `--disable-log` (a CEF helper, for instance) opens its
  own file later, under a name it chooses.
- **Application default** (since 1.0.0): `Tracer::getInstance().setLoggerEnabledByDefault(true)` replaces the
  engine default for one application. It must run **before the `Core`/`PrimaryServices` constructor** (in
  `main()`): `lateSetup()` reads it while the settings are loaded. The setting still wins once it holds a value —
  a settings file that already persisted `false` keeps it.
- **Forcing setting key** (since 1.0.0): `Tracer::getInstance().setLoggerForcingSettingKey("App/Feature/Enable", true)`
  names an **application** setting key that requests the logger whatever `Core/Tracer/EnableLogger` holds. It exists
  for a feature that is meaningless without the journals — a crash reporter built from them, typically: instead of
  writing the engine key behind the user's back, the application points at the switch its user already understands.
  While that key is true the logger is on; the moment it is false `Core/Tracer/EnableLogger` rules again, with the
  value the user left in it. Same timing constraint as the default above (read in `lateSetup()`). Both keys are read,
  and both persisted with their default, so `Core/Tracer/EnableLogger` stays present and meaningful in the settings
  file while the forcing key holds the decision. One key at a time; an empty string declares none (the default).
  ⚠️ Not retroactive and not revocable mid-run: a run's logger is decided once, in the `Core` constructor.
- **The previous journal is kept** (since 1.0.0): `enableLogger()` never truncates an existing journal any more.
  It first renames it to `Tracer::previousLogFilepath(path)` — `journal-main.log` → `journal-main.previous.log`,
  replacing the older one — so the complete log of the previous run survives the next launch. This is what lets
  an application report a crash at the next startup (as a downstream application does).
- **One journal, one live process** (since 1.5.1, engine item `tracer-truncates-a-journal-another-process-writes`,
  owner decisions 2026-12-19). The process that writes a journal holds an exclusive lock on the empty file beside it,
  `Tracer::lockFilepath()` = `journal-main.log.lock` (`Base::IO::FileLock`: `flock` / `LockFileEx`, released after the
  footer is written, dropped by the system when the process dies; the file is never deleted). `enableLogger()` tries
  the names of `Tracer::slotLogFilepath()` in turn — `journal-main.log`, then `journal-main_2.log` up to
  `journal-main_8.log` (`Tracer::MaxLogFileSlots`, the model of UE5's `Project_2.log`): a name whose lock another
  process holds is skipped; the first free one is locked, rotated (`journal-main_2.previous.log`), then written. A
  journal that cannot be renamed (Windows: another program holds it open) is never truncated either: the next name is
  tried. A lock file that cannot be created is warned about and the name used anyway. A run that writes another name
  says so in its own journal ("The log file '…' belongs to another running process … : this run writes '…'"), and
  `Tracer::logFilepath()` gives the name written — what a crash reporter reads for THIS run; the pattern
  `journal-*.log` covers every name. Eight names held: no journal for that run (a warning on the console).

- **Closing** (since 1.0.0): `~PrimaryServices()` calls `disableLogger()` once its services are destroyed, which
  writes the pending entries and the `====== Log file closed properly ======` footer while `main()` still runs. Left to
  the `Tracer` singleton's destructor, Windows never wrote them: it runs at `DLL_PROCESS_DETACH` inside `ExitProcess()`,
  after the logger thread was killed. A journal without the footer therefore means an abnormal end on every OS.

> [!WARNING]
> ⚠️ **The rotation happens in the `Core` constructor**, before any application code runs: the journal of the
> crashed run is `journal-<name>.previous.*` from then on, not `journal-<name>.*`.
> ⚠️ Two instances of one application ask for the same journal names: since 1.5.1 the second one writes
> `journal-<name>_2.*` (one journal per live process, above). Before, it rotated the running one's journal (Linux,
> macOS: the first instance went on writing into `.previous`) or truncated it (Windows: the rename fails on an open
> file; measured 2026-12-19, 21 993 lines of the running instance lost).

## Implementation Details

The Trace classes use the **CRTP pattern** (`T_TraceHelperBase`) to avoid code duplication while maintaining zero overhead. The message is accumulated internally via `operator<<` and flushed as a single log entry when the object is destroyed (RAII).