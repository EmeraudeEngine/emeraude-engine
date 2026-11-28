---
id: editor-toggle-aborts-a-window-less-instance
title: Toggling the editor in a window-less instance aborts — the pointer mode is set on a null window
status: open
priority: high
scope: Input/Manager (lockPointer, unlockPointer), Scenes/Editor/Manager (activate, deactivate)
opened: 2026-11-28
tags: [crash, window-less, input, editor]
---

# Toggling the editor in a window-less instance aborts — the pointer mode is set on a null window

## Why

`Scenes::Editor::Manager::activate()` calls `Input::Manager::unlockPointer()`, which passes `m_window.handle()` to
`glfwSetInputMode()`. A window-less instance (`--window-less`) has no GLFW window: the handle is null. Seen on
2026-11-28 (projet-alpha, Linux, Debug, `light-and-shadow-debug`, the editor's key injected with
`Core.InputManagerService.keyPress(292, 1)`): the process ends with exit code -6 on

    glfw/src/input.c:591: glfwSetInputMode: Assertion `window != NULL' failed.

A Release build compiles the assertion out and GLFW then dereferences the null window. `lockPointer()` has the same
shape. A windowed instance toggles the editor without a fault.

## What remains

- Decide what the pointer functions do without a window (the right refusal is an intent: nothing and a trace, or the
  editor refused in that mode), then guard every `glfwSetInputMode()` / GLFW call of `Input::Manager` that takes the
  window handle — list them, the two above are only the ones met.
- Proof: the editor toggled in a window-less instance, exit 0.

## References

- `src/Input/Manager.cpp` (`lockPointer()`, `unlockPointer()`), `src/Scenes/Editor/Manager.cpp` (`activate()`).
