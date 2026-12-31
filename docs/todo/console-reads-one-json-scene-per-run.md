---
id: console-reads-one-json-scene-per-run
title: The console reads one JSON scene per run
status: open
priority: high
scope: Scenes/Manager.cpp (loadSceneFromJson, loadScene)
opened: 2026-12-31
tags: [console, scene, resources, defect]
---

# The console reads one JSON scene per run

## Why

A line that starts with `{` builds a scene. The second one of a run is refused, whatever it says: "Failed to load scene definition !" (seen on 2026-12-31 with three valid scenes of different names, the first one passed).

`Manager::loadSceneFromJson()` creates its definition in the resource container under a fixed name, `ConsoleSceneDefinition`. It stays there: the second time `createResource()` answers the first definition, already
loaded, and its `load()` refuses. `Manager::loadScene(const std::filesystem::path &)` names its own after the stem of the file: by reading, the same file opened twice, or two files of the same name, meet the same
refusal (not run).

## What remains

- A definition read from a text or from a file has no reason to stay in the container: own it outside, as the console does for its ground, or give each a name of its own.
- Proof: three JSON scenes in one run, the same file twice.
