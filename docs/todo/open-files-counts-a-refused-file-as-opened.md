---
id: open-files-counts-a-refused-file-as-opened
title: Core.openFiles() answers a success for a file it took and could not open
status: open
priority: high
scope: src/Core.cpp (openFiles and what it calls), src/Core.hpp (UnopenedFiles, ViewerOpening)
opened: 2027-01-01
tags: [console, mcp, scene, json, defect]
---

# Core.openFiles() answers a success for a file it took and could not open

## Why

`Core.openFiles(Two.json)` while a scene named `Two` exists: the refusal is in the journal and on the screen, the console answers `ok` with "1 of 1 file(s) taken by the opening pipeline." (macOS, 2027-01-01). A client that reads the answer alone, an AI over MCP for
instance, believes the scene is there.

The opening is not deferred: the answer can know. Today "taken" means "this stage answers for the file", a failure being "reported to the user where it occurs" (`ViewerOpening::Taken`, `openAudioTrack()`): a notification on the screen, which a remote client
does not see. `openSceneDefinition()` and `openResourceIndex()` do the same. A file nothing answers for is counted in `UnopenedFiles::refused`.

## What remains

- The owner decides the meaning of the answer: count as refused every file taken and not opened (scene, index, audio track, model, image), or keep "taken" and give the reason of each failure in the answer.
- A scene loaded and not enabled, because a regular one is active, is opened: the answer may say that it waits. A model which loads in the background cannot be judged when the command returns.
- Proof: a name already taken, a definition that does not build, an index that is not one, an unreadable track; the same files in a list with a good one.

## References

- `docs/subsystems/console/10-9-json-scene-input.md`, `docs/subsystems/console/03-3-built-in-commands.md`.
