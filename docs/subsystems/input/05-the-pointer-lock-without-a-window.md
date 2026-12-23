## The pointer lock is a state; the cursor follows it when there is a window (2026-12-23)

Owner decision 2026-12-23. Item `editor-toggle-aborts-a-window-less-instance`, closed.

### The contract

`Input::Manager::lockPointer()` and `unlockPointer()` do two things:

1. **The state**, `m_pointerLocked` (`isPointerLocked()`): the pointer listeners are served in relative mode (the motion)
   or in absolute mode (the position). Always.
2. **The cursor of the window**: hidden and captured, with the raw motion when the platform has it, or shown. Only when
   `Window::handle()` is not null.

A window-less instance (`--window-less`) has the state alone. So has an instance whose window is not created yet, or gone:
the test is on the handle, not on the mode.

### Why

⚠️ `Window::handle()` is null in window-less mode, although the window service is `usable()` there. GLFW takes a null window
for a programming error: `glfwSetInputMode()` is an assertion in Debug, a null dereference in Release. The two functions
handed it over, so the editor's key and the testbed's mouse-lock key ended a window-less instance: SIGSEGV on Linux and
macOS, `0xC0000005` on Windows.

The rest of `Input::Manager` already tested the mode (the listening switches, the per-frame copies of the devices, the
console's `pointerState`). `pointerState` still refuses without a window: it answers what GLFW believes, and there is no GLFW
window to ask. Outside this class, `CursorAtlas` and `Window` test it too; `Core::hangExecution()` (a key read on the window until the
space bar is pressed) does not, and nothing calls it.

Unreal Engine 5 has the same idea for its off-screen rendering, a cursor that does nothing (`FNullCursor`, public API
reference). Nothing was found on this case in Unity's documentation.

### What it gives

The scene editor can be driven without a window on anyone's screen, by the console: `keyPress(292, 1)` opens it, `mouseClick`
selects an entity and outlines it, the same key closes it.

Measured (Linux, 2026-12-23, `docs/rundb/2026-12-23-rtx-3070-ti-pointer-lock-without-a-window.md`): window-less, the two keys
ended the process before, exit 0 and 0 `VUID-` after. With a window (X11), `pointerState` gives the same answers before and after.
The same day on macOS and on Windows (`…-apple-m6-window-less-lock-and-mesh-layers-validation.md`,
`…-rtx-3500-ada-pointer-lock-and-mesh-layers-validation.md`): no crash left, Release and Debug; with a window, both answer as
Linux. Not run: Wayland.
