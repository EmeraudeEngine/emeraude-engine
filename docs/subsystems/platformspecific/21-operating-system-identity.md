## Operating system identity (`SystemInfo::fetchOSInformation()`)

**Files**: `SystemInfo.hpp` (`OperatingSystem`), `SystemInfo.{linux,windows,mac}.cpp`

The start-up report prints the two fields every log header, crash report and diagnosis quotes:

```
 - System name : Apple macOS 27.2.1
 - System version : 27.2.0
```

| Field | Linux | Windows | macOS |
|-------|-------|---------|-------|
| `systemName` | `PRETTY_NAME` of `/etc/os-release` | registry `ProductName` (a "Windows 10" prefix renamed "Windows 11" from build 22000) | `"Apple macOS " + kern.osproductversion` |
| `systemVersion` | `uname().version` | registry `CurrentBuildNumber` | `kern.osrelease` (the Darwin release, whole) |

### macOS: the product version is read, never derived (2026-12-19)

- Until 2026-12-19 the macOS name was computed from the Darwin major number (`- 4` for Mac OS X, `- 9` for macOS 11
  to 15, `+ 1` from Darwin 25). Apple keeps no fixed offset: Darwin 25.6 is macOS 26.6, Darwin 27.2.0 is macOS
  27.2.1, which the table printed as `Apple macOS 28.2`. The Darwin minor is not the product minor either, and the
  patch number was dropped.
- `kern.osproductversion` (`sysctlbyname()`, macOS 10.13.4 and later; the engine requires 13.0) answers the product
  version itself, the value of `sw_vers -productVersion`. UE5 and Unity read the same value
  (`NSProcessInfo.operatingSystemVersion`), with no Darwin table.
- `systemVersion` keeps the Darwin release as the kernel gives it (`27.2.0`), no longer truncated to `major.minor`.
- **Owner decision (2026-12-19)**: when `kern.osproductversion` cannot be read, the name is
  `Apple macOS (Darwin <release>)` plus an error in the journal: never a guessed marketing number. The computer name
  and the machine UUID are read either way. A failure of `kern.osrelease` itself still fails the whole OS query.
- **Measured** (Release, Apple M6, macOS 27.2.1, build 26B131, 2026-12-19): the journal prints
  `System name : Apple macOS 27.2.1` and `System version : 27.2.0`, equal to `sw_vers -productVersion` and
  `sysctl kern.osrelease`. A binary built for the 13.0 deployment target is NOT answered the `10.16` compatibility
  version (that substitution happens only under `SYSTEM_VERSION_COMPAT=1` or for a binary linked against a pre-11 SDK).
- The `sscanf()` that parsed the Darwin release is gone with the table: the strings are used as the kernel gives them.

---
