---
id: x11-multimonitor-nvidia-freeze
title: Linux/X11 multi-monitor freeze with the NVIDIA proprietary driver
status: parked
priority: low
scope: Platform/Window
opened: unknown
tags: [linux, nvidia, third-party]
needs: [linux, nvidia, person]
---

# Linux/X11 multi-monitor freeze with the NVIDIA proprietary driver

## Why

An external monitor freezes when the dedicated GPU is in use, on Linux/X11 with the NVIDIA
proprietary driver. Upstream report:
https://forums.developer.nvidia.com/t/external-monitor-freezes-when-using-dedicated-gpu/265406

## Status

Third-party driver behaviour, not an engine defect (recorded in `docs/caution-points.md` § Platform-Specific, so
nobody re-investigates it as ours). Parked: nobody works on it until a current driver is checked.

## What remains

- [ ] Re-check whether it still reproduces on a current driver; delete this file if it does not.

## Origin

Inherited from the historical root `TODO.md` (no date).
