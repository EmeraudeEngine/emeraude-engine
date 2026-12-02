---
id: headless-device-requires-the-swap-chain-extension
title: A graphics device created without a window still requires and enables VK_KHR_swapchain
status: open
priority: unranked
scope: src/Vulkan/Instance
opened: 2026-12-01
tags: [vulkan, headless, off-screen]
---

# A graphics device created without a window still requires and enables VK_KHR_swapchain

## Why

`Instance::getGraphicsDevice(nullptr)` is the documented off-screen path, and a process without a window can build
an `Instance` on its own (measured 2026-12-01 in a child process of a downstream application: instance, device,
shader compiler, render passes, compute, read-back, on an RTX 3070 Ti). But the constructor adds
`VK_KHR_swapchain` to the required device extensions whatever the use, so:

- a device without that extension is refused although nothing will be presented;
- the extension is enabled on a device whose instance has no `VK_KHR_surface` (GLFW, never initialised in such a
  process, asks for no instance extension), which the validation layers may report as a missing dependency.

## What remains

- Require and enable the swap-chain extension only when a window is given.
- Run the off-screen path with the validation layers on and read what they say.
- The Vulkan library is opened by the platform manager only: an off-screen process must own a `Vulkan::Loader`
  and open it before `Instance::initialize()`. Decide whether `Instance` should do it when nobody did.

## ⚠️ Traps

- With the default API target the device also requires the whole scene feature set; the off-screen user lowered the
  target with `setTargetAPIVersion(VK_API_VERSION_1_1)` before `initialize()`.
- The graphics queue family is chosen WITHOUT compute when the device has such a family: an off-screen user that
  dispatches compute on its graphics queue must check the family's flags.
