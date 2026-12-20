---
id: console-input-injection-wheel-and-polled-buttons
title: Input injected by a console client stays held when the client disconnects, and the sword test is not scripted
status: open
priority: unranked
scope: engine Input (Manager console commands, PointerController, KeyboardController), Console (RemoteListener, MCP Server)
opened: 2026-10-07
tags: [console, mcp, input, testing]
---

# Input injected by a console client stays held when the client disconnects, and the sword test is not scripted

## Why

Found by the macOS and Windows peers on 2026-10-07, both unable to script projet-alpha's sword test in
`animation-debug` (the paladin-death deadlock fix, engine `ed17e501`): a weapon is selected only by the mouse wheel
(`Player::onMouseWheel()` → `cycleWeapon()`), and firing is POLLED (`PointerController::isButtonPressed()`), which the
console's event injection did not reach. A tooling lack: the owner ranks it.

## Done (engine `5f442b46`, 2026-10-24)

- `mouseWheel(x, y, xOffset, yOffset, modifiers)`: `Input::Manager::injectMouseWheelEvent()`, the GLFW scroll path
  (console and MCP, as every command).
- `mousePress` / `mouseRelease` hold a button in `PointerController::injectButtonState()`, OR'ed with the device state
  the polled reads see; `keyDown` / `keyUp` do the same for the keyboard (`KeyboardController::injectKeyState()`). The
  twin item `input-injection-reaches-polled-pointer-state` was closed by that commit.

Re-read at engine `7b591c8a` (2026-12-20, the board audit; owner decision "Recadrer injection": this item keeps only
what remains).

## What remains

- [ ] **Release what a client holds when it goes away.** Nothing clears the injected state when a console or MCP
      client disconnects: neither `Console::RemoteListener` (its `disconnect()` paths) nor the MCP `Server` touches
      `PointerController` / `KeyboardController` (read at `7b591c8a`). A client that dies between `mousePress` and
      `mouseRelease` (or `keyDown` and `keyUp`) leaves the button or key held for the rest of the session. The design
      (which client owns which held input, what a second client sees) goes to the owner first.
- [ ] **The sword test scripted end to end** (`animation-debug`: `mouseWheel` to select the sword, `mousePress` /
      `mouseRelease` to strike), then `tools/mcp-conformance.py` after any console change.

## References

- `src/Input/Manager.cpp` (the `mouse*` / `key*` commands, `injectMouseWheelEvent()`),
  `src/Input/PointerController.cpp` / `KeyboardController.cpp` (`injectButtonState()`, `injectKeyState()`,
  `s_injectedState`), `src/Console/RemoteListener.cpp`, `src/Console/MCP/Server.cpp`.
- projet-alpha `src/Actor/Player.cpp` (`onMouseWheel`, `cycleWeapon`, the polled fire).
