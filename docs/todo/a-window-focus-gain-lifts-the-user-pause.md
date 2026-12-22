---
id: a-window-focus-gain-lifts-the-user-pause
title: Coming back to the window lifts a pause the user had set
status: open
priority: high
scope: src/Core.cpp, Core::onNotification()
opened: 2026-12-22
tags: [core, window, pause]
---

# Coming back to the window lifts a pause the user had set

## Why

Pause with the Pause key, go to another window, come back: the engine runs again. Measured on Linux on 2026-12-22
(Release, X11 with a window manager, engine e9165cf7 and the same with the pause in the main loop: identical):

| Step | State |
|---|---|
| Pause key | paused |
| another window is activated | still paused |
| the application's window is activated again | **running** |
| the window minimised then restored | **running** |

- `Core::onNotification()` calls `resume()` on `Window::OSNotifiesWindowGetFocus` and `OSNotifiesWindowVisible`, whoever
  paused.
- Its counterpart is dead: the pause on `OSNotifiesWindowLostFocus` / `OSNotifiesWindowHidden` depends on
  `Core::m_pausable`, `false` and never set. So the engine never pauses by itself, it only lifts the pause of others.
- The engine's own dialogs lose the pause the same way. `displayCoreMessages()` and `toggleRemoteConsoleFromKeyboard()`
  keep a pause that was already set, on purpose, but closing the dialog gives the focus back to the window: paused
  before, running after (Debug build, windowed; still paused without a window).

In Unity (`Application.runInBackground`) and Unreal Engine (`t.IdleWhenNotForeground`) the focus stops and restarts the
execution, and never touches a pause the game set.

## What remains

The owner chooses the behaviour:
1. The window lifts only the pause the window set (proposed). Today it sets none, so a user's pause would simply stay.
2. The same, and the pause on a lost focus becomes a real option of the application (`m_pausable` gets its setter), off by
   default as today.
3. Both removed: the focus and the visibility no longer touch the pause.

Then: the table above again with the choice in place, the dialogs with a window, and the lifecycle map (the pause's line
in the run, its note).

## References

- `docs/subsystems/source-tree/02-main-components.md` § *The pause is a state of the main loop*;
  `docs/rundb/2026-12-22-rtx-3070-ti-paused-engine-one-main-loop.md`.
