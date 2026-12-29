# docs/todo/ — one file, one idea

This directory replaces the former root `TODO.md`. It is the engine's open-work list.

## The rule (project-wide, all repositories)

1. **One file = one idea to do.** A concept that can be finished on its own gets its own file.
   Never a list of unrelated items in one file, never one idea spread over several files.
2. **Done = file deleted.** There is no `[x]`, no "DONE" section, no `done/` archive here.
   A file exists only while the work is open.
3. **The knowledge does NOT live here.** Measurements, traps and owner decisions that must
   survive the work belong in `docs/caution-points.md`, the `docs/` topic files and the
   `AGENTS.md` network — write them there *before* deleting the item file.
4. **Every file starts with the YAML front-matter below**, so an agent can sort the list
   without reading every body.
5. The file name IS the `id`: lowercase kebab-case, descriptive, stable.

## Front-matter contract

```yaml
---
id: volumetric-light-single-scattering   # == file name without .md
title: Volumetric light — real single-scattering pass
status: open          # open | in-progress | blocked | parked
priority: high        # high | medium | low | unranked
scope: Graphics/PostProcessing            # subsystem, or repo-relative path
opened: 2026-08-26    # YYYY-MM-DD, or "unknown" for items inherited from the old TODO.md
blocked-by: [csm-rework]                  # optional, list of ids
tags: [vulkan, shaders]                   # optional
needs: [macos, person]                    # optional, see `needs` below
---
```

- `needs` — what the work REQUIRES of the machine that does it (owner, 2026-12-19), so each session picks the items it
  can finish: every value is needed at once (a list is an AND). Absent = no special need: any machine that builds and
  runs the cascade. Name capabilities, never machines (no host name in a repository): the table that maps each
  capability to the machines that have it is the user-level `machines.md` (Claude's memory), so a machine bought or
  sold changes no item. An item whose steps need different things lists the need of its NEXT step and says the rest
  in **What remains**. A validation on several peer OS (macOS AND Windows) names the NEXT OS still to run; the session
  that runs it replaces the value by the following one (owner, 2026-12-19: one lane holds the item at a time). The
  vocabulary (a new value is added here first):
  - `linux`, `macos`, `windows` — the operating system;
  - `arm64` — an arm64 CPU (with `linux`: Linux arm64, where plain `char` is unsigned);
  - `nvidia`, `amd`, `intel-igpu` — the GPU and its driver family (`amd` is RADV);
  - `ray-tracing` — a device with the Vulkan ray-tracing extensions;
  - `quiet-machine` — an otherwise idle machine (a timing or memory measurement);
  - `cef` — the work runs the Chromium Embedded Framework itself (a CEF tool, its helper processes); added 2026-12-19;
  - `ram-16g` — at least 16 GB of memory (a load that does not fit in 8 GB); added 2026-12-19;
  - `crash-reports` — read access to the crash-report mirror of the downstream application the reports come from;
  - `person` — someone physically at the machine: a click, a key, looking at the screen, a gamepad, a password at the
    console. Without it the work is done alone (window-less instance, console / MCP, SSH).
- `status: parked` — deliberately not being worked on (an owner decision), kept so nobody
  re-opens the investigation by accident. It must say *why* in the body.
- tag `owner-top-10` — one of the items the owner put first (2026-12-27, ten at most): taken before the others, on whichever board
  they are. The tag leaves with the item, and only the owner names a replacement.
- tag `mobile-duel` — the item serves a mobile duel game planned on the engine (owner, 2026-12-29). It says who needs the work, never
  in which order: the priority and `owner-top-10` decide that.
- `status: blocked` — waiting on another item (`blocked-by`) or on an owner decision.
- `priority: unranked` — the owner never ranked it. Do not invent a priority.
- **A defect is `high` by default** (owner, 2026-10-07): an item describing something that works WRONGLY (a crash,
  a validation error, a race, a wrong result or image, a lie in a log) is opened at `priority: high` without asking.
  Only a non-defect (a feature, a performance or memory gain, tooling, a clean-up, an investigation) waits for the
  owner's ranking — `unranked` until then. When it is unclear whether an item is a defect, ask.
- **What becomes an item** (owner, 2026-12-19): a measured residual is opened as an item only when it is a defect a
  user can see, or when it leaves the engine BELOW Unreal Engine 5 / Unity. Otherwise it is written in the
  "Known gaps" section of its topic doc, with its measurement and the run that gave it. A result below UE5 / Unity is
  still never silent and never closes an item.

## Body layout

`# <title>` then free Markdown. Recommended sections: **Why**, **What remains**,
**⚠️ Traps**, **References**. Keep the item actionable; long-form knowledge goes to `docs/`.

## Conventions

- English only, like every other file in this repository.
- Reference code as `path/to/File.cpp:123`, and cross-reference other items by `id`.
- Adding an item is not a substitute for fixing an engine defect in the engine
  (see `AGENTS.md` § Co-Development Rule).

## Crash-report items (`crash-*`)

A downstream application's crash-report tool writes one `crash-<what>-<signature>.md` item per cause (tag
`crash-report-auto`). Each file is that cause's anchor and holds exactly one cause: the tool finds the item by its single
`**Signature:**` line, rewrites the block between its `crash-reports` markers at every run, and counts a signature
whose file is gone as CLOSED (a later report of it is flagged as a regression). Never merge two of them into one
file, never edit inside the markers.

Related causes are worked as a family through a tag (owner decision, 2026-12-19); list one with
`/usr/bin/grep -l 'crash-<family>' docs/todo/crash-*.md`:

| Tag | Causes | What they share |
|---|---|---|
| `crash-swap-chain` | 8 | the swap-chain (or its depth buffer) cannot be created or refreshed: `VulkanSwapChain` / `RendererService` Fatals, every `VK_ERROR_*` it returned |
| `crash-silent-start` | 3 | a silent death at `SessionOpened`, per OS |
| `crash-wayland` | 3 | the Wayland window path: a lost display connection (exit 96), the explicit-sync freeze, the cursor image |
| `crash-vulkan-driver` | 4 | inside the Vulkan driver or loader: an incompatible driver, access violations in a driver, a loader fast fail |
| `crash-window` | 2 | the window cannot be created: an invalid size, no monitor |
| `crash-device-lost` | 1 | the device lost (exit 98) |

A cause seen once on one machine can be closed on the owner's word (2026-12-19: six of them); its knowledge moves
first to the topic doc or to a sibling item of its family, and the tool reports it again if it recurs.
