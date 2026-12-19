# PlatformSpecific System


Context for developing Emeraude Engine platform-specific code.


## Where the content is (router)

> ⚠️ This file is a ROUTER since 2026-09-27: its sections were moved VERBATIM to
> `docs/subsystems/platformspecific/`, one file per topic (a very large section is a folder, one file per
> sub-topic). **Read only the file(s) matching the task** — never the whole folder. A reference
> elsewhere to "`src/PlatformSpecific/AGENTS.md` § <Section>" means the row of that title below.

| Section | File | Size |
|---|---|---|
| Module Overview | [`docs/subsystems/platformspecific/01-module-overview.md`](../../docs/subsystems/platformspecific/01-module-overview.md) | 1 KB |
| Critical Rules | [`docs/subsystems/platformspecific/02-critical-rules.md`](../../docs/subsystems/platformspecific/02-critical-rules.md) | 2 KB |
| Directory Structure | [`docs/subsystems/platformspecific/03-directory-structure.md`](../../docs/subsystems/platformspecific/03-directory-structure.md) | 4 KB |
| Windows: native file dialogs run on a dedicated STA thread | [`docs/subsystems/platformspecific/04-windows-native-file-dialogs-run-on-a-dedicated-sta-thread.md`](../../docs/subsystems/platformspecific/04-windows-native-file-dialogs-run-on-a-dedicated-sta-thread.md) | 8 KB |
| Linux: native dialogs pump the caller's event loop | [`docs/subsystems/platformspecific/05-linux-native-dialogs-pump-the-caller-s-event-loop.md`](../../docs/subsystems/platformspecific/05-linux-native-dialogs-pump-the-caller-s-event-loop.md) | 3 KB |
| Helpers System | [`docs/subsystems/platformspecific/06-helpers-system.md`](../../docs/subsystems/platformspecific/06-helpers-system.md) | 5 KB |
| UTF-8 Encoding Practices | [`docs/subsystems/platformspecific/07-utf-8-encoding-practices.md`](../../docs/subsystems/platformspecific/07-utf-8-encoding-practices.md) | 1 KB |
| Dialog System | [`docs/subsystems/platformspecific/08-dialog-system.md`](../../docs/subsystems/platformspecific/08-dialog-system.md) | 7 KB |
| Taskbar Progress | [`docs/subsystems/platformspecific/09-taskbar-progress.md`](../../docs/subsystems/platformspecific/09-taskbar-progress.md) | 1 KB |
| Development Patterns | [`docs/subsystems/platformspecific/10-development-patterns.md`](../../docs/subsystems/platformspecific/10-development-patterns.md) | 1 KB |
| Video Capture System | [`docs/subsystems/platformspecific/11-video-capture-system.md`](../../docs/subsystems/platformspecific/11-video-capture-system.md) | 2 KB |
| Storage Information (`PlatformSpecific::StorageInfo`) | [`docs/subsystems/platformspecific/12-storage-information.md`](../../docs/subsystems/platformspecific/12-storage-information.md) | 1 KB |
| CPU Hybrid Core Detection (SystemInfo Enhancement) | [`docs/subsystems/platformspecific/13-cpu-hybrid-core-detection.md`](../../docs/subsystems/platformspecific/13-cpu-hybrid-core-detection.md) | 1 KB |
| System Memory Query (`SystemInfo::getSystemMemoryInformation()`) | [`docs/subsystems/platformspecific/14-system-memory-query.md`](../../docs/subsystems/platformspecific/14-system-memory-query.md) | 1 KB |
| Common Pitfalls | [`docs/subsystems/platformspecific/15-common-pitfalls.md`](../../docs/subsystems/platformspecific/15-common-pitfalls.md) | 1 KB |
| Attention Points | [`docs/subsystems/platformspecific/16-attention-points.md`](../../docs/subsystems/platformspecific/16-attention-points.md) | 1 KB |
| Related Documentation | [`docs/subsystems/platformspecific/17-related-documentation.md`](../../docs/subsystems/platformspecific/17-related-documentation.md) | 1 KB |
| macOS: the Vulkan loader is pinned to the bundle's driver (Sep 2026) | [`docs/subsystems/platformspecific/18-macos-vulkan-driver-pinned-to-the-bundle.md`](../../docs/subsystems/platformspecific/18-macos-vulkan-driver-pinned-to-the-bundle.md) | 4 KB |
| User preferred language (`UserInfo::preferredLanguage()`, Oct 2026) | [`docs/subsystems/platformspecific/19-user-preferred-language.md`](../../docs/subsystems/platformspecific/19-user-preferred-language.md) | 2 KB |
| The machine's approximate place from its time zone (`approximateLocation()`, Oct 2026) | [`docs/subsystems/platformspecific/20-approximate-location.md`](../../docs/subsystems/platformspecific/20-approximate-location.md) | 2 KB |
| Operating system identity: the macOS product version read, never derived from Darwin (`fetchOSInformation()`, Dec 2026) | [`docs/subsystems/platformspecific/21-operating-system-identity.md`](../../docs/subsystems/platformspecific/21-operating-system-identity.md) | 2 KB |
