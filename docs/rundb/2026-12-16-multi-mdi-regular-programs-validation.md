---
id: 2026-12-16-multi-mdi-regular-programs-validation
title: Consolidation lot C3 (multi-draw indirect on the regular programs) validated on macOS and Windows
date: 2026-12-16
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 (Metal 4)"
    os: "macOS 27.2.1, Apple clang (Xcode/CLT 27.2), libc++, Ninja, arm64; Vulkan through the bundled MoltenVK ICD"
    driver: "Graphics adapters (operating system): 1 | 'Apple M6' (vendor 0x106b, device 0x0, driver com.apple.AGXG18G 362.5.1)"
  - hardware: "Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11, MSVC 19.44.35230 and its STL (/W4 /WX), Ninja"
    driver: "Graphics capable physical device selected: NVIDIA RTX 3500 Ada Generation Laptop GPU (Performance mode); driver Nvidia 32.0.15.9658"
build: Release (runtime); Release + Debug (builds)
heads:
  projet-alpha: main@21d633e0
  emeraude-engine: develop@40e5777e
  emeraude-base: develop@e2597dc
idle: true
supersedes: []
tags: [mdi, multi-draw-indirect, validation, peers, macos, windows, moltenvk, msvc, libc++]
---

# Consolidation lot C3 (multi-draw indirect on the regular programs) validated on macOS and Windows

## Goal

Engine `40e5777e` removes the MDI shader variant and batches the unlit opaque list into `vkCmdDrawIndexedIndirect`
with the regular programs (graphics doc 26-17). Linux measured it in run `2026-12-16-rtx-3070-ti-mdi-regular-programs`.
The questions here:
- do libc++ and MSVC's STL compile the IWYU forward declarations of `Saphir/Program.hpp` and `MeshShader.hpp`, and the
  macOS / Windows branches of `Vulkan/Instance.cpp` and of the template guard?
- does the indirect path draw the same thing as the per-object path through MoltenVK and the Windows NVIDIA driver?
- does the indirect buffer grow as on Linux, with 0 VUID?

## Setup

Each peer fast-forwarded to the heads above (Windows in fresh detached worktrees, its shared checkouts untouched) and
reconfigured (a header was deleted).

Builds: projet-alpha Release and Debug, the whole cascade. macOS also ran
`clang++ -fsyntax-only -Wdocumentation -Werror` (flags from `compile_commands.json`) on `Graphics/MDI/BatchBuilder.cpp`
and `Graphics/RenderableInstance/Abstract.cpp`.

Runtime, Release, every launch:
- `--window-less`, `--disable-settings-autosave`, its own `--enable-log`;
- `--enable-remote-console=7780 --enable-mcp=17779`;
- `--set-vk-layers=VK_LAYER_KHRONOS_validation`, the layer proven loaded;
- sound to OpenAL Soft's wave writer;
- a settings copy whose only change is `Core/Graphics/MDI/Enabled` (macOS: the OFF copy is equal to the user's file,
  whose value is false; Windows: checked by a flattened key diff).

The runs:
- (a) `balls-of-steel --demo-options lighting=false`, MDI on, `getMDIStats` 60 s after the load;
- (b) `balls=10000,lighting=false`, MDI on, `getMDIStats` at 60 s, then
  `targetActiveScene()` / `Act.setPosition(0, 1200, 1500)` / `Act.lookAt(0, 0, 0)`, 5 s, `getMDIStats` and a screenshot;
- (c) pixel A/B at rest, `lighting=false` (1000 balls), 60 s settle, 3 screenshots per launch, 2 to 2.5 s apart;
- (d) `doom-loader`, MDI on;
- (e) on run (a), before the shutdown, `tools/mcp-conformance.py --discovery <config dir>/mcp-endpoint-17779.json`.

## Results

### Builds

| | Release | Debug | Notes |
|---|---|---|---|
| macOS (Apple clang, libc++) | EXIT 0, 0 error, 0 warning | EXIT 0, 0 error, 0 warning | `Vulkan/Instance.cpp` and the guard (`TemplateInstantiation.mac.mm`, which includes `TemplateInstantiation.cpp`) compiled; `-Wdocumentation -Werror` on the two TUs: EXIT 0, no diagnostic |
| Windows (MSVC 19.44, `/W4 /WX`) | `[943/943] Linking CXX executable Release\projet-alpha.exe`, 0 error, 0 warning, C4661 0, D9025 0 | `[943/943] Linking CXX executable Debug\projet-alpha.exe`, the same counts | `Vulkan\Instance.cpp`, `TemplateInstantiation.cpp`, `MDI\BatchBuilder.cpp`, `Saphir\Program.cpp` compiled in both |

### Runtime, common lines

- Layer, macOS: `[MESSAGE:Insert instance layer "VK_LAYER_KHRONOS_validation" (<build>/Release/projet-alpha.app/Contents/Resources/vulkan/explicit_layer.d/libVkLayer_khronos_validation.dylib)]`.
- Layer, Windows: `[Vulkan Loader] INFO | LAYER:   Insert instance layer "VK_LAYER_KHRONOS_validation" (<build>\Release\vulkan\explicit_layer.d\VkLayer_khronos_validation.dll)`.
- `VUID-`: 0 in every run on both machines (macOS: 7 launches, Windows: 8).
- `[Error]`: one per run, the wave writer's own `[Error][AudioExternalInputService] There is no audio input device on
  the system!`; macOS (d) adds the missing WAD (below).
- Every exit clean, code 0 after `Core.shutdown()`.

### `getMDIStats`

| Run | macOS | Windows | Linux (earlier run) |
|---|---|---|---|
| (a) 1000 balls, 60 s | calls 1, indirect 460, individual 2, refused 0, capacity 1024 | calls 1, indirect 464, individual 2, refused 0, capacity 1024 | 1 / 453 / 2 / 0 / 1024 |
| (c) MDI-on launch | indirect 453, total 455 | indirect 451 (second on launch: 467) | — |
| (b) 10000 balls, 60 s | calls 1, indirect 3379, capacity 4096 | calls 1, indirect 2075, individual 2, capacity 4096 | — |
| (b) after the pose | calls 1, indirect 9552, individual 2, refused 0, capacity 16384 | calls 1, indirect 9647, individual 2, refused 0, capacity 16384 | 1 / 9335 (binary B: 9375) / 2 / 0 / 16384 |
| (d) `doom-loader` | not run (below) | calls 0, indirect 0, individual 56, capacity 1024 | 0 / 0 / 56 / 1024 |

MDI off, every launch on both machines: `{"enabled":false,"reason":"setting disabled or hardware unsupported"}`.

Windows (d): `Map E1M1 materialized: 55 textures, 8 light levels.`, the IWAD a copy of the Linux one (same sha256).

### Indirect buffer growth, run (b)

Three growths on both machines, each one logged once per frame slot (slots 0, 1 and 2, in a varying order):

```
Frame slot N: the indirect buffer grew to 2048 commands (1035 asked, 0 already written).
Frame slot N: the indirect buffer grew to 4096 commands (2061 asked, 0 already written).
Frame slot N: the indirect buffer grew to 16384 commands (10000 asked, 0 already written).
```

(macOS 1035 / 2061 asked, Windows 1025 / 2060.) Each one follows the matching
`the instance transforms grew to 262464 / 524928 / 2099712 bytes (… 10002 entries staged), a new descriptor set.`
macOS memory during (b): process RSS at most 0.81 GB, system-wide free memory never below 71 %.

Screenshots after the pose, looked at by each peer: balls over the whole visible terrain, no hole, no missing patch
(macOS: the unlit scene is nearly black, mean RGB about 11 / 255; brightened ×12 to check it).

### Pixel A/B at rest

Mean absolute difference per channel value (8 bit) / share of pixels whose largest channel difference is > 2 levels,
over all 9 cross pairs of two launches:

| | Off / on | Off / off (the floor between launches) | Inside one launch |
|---|---|---|---|
| macOS (launches off, on, off) | off1/on 0.012-0.019 (median 0.017), 0.082-0.161 %; off2/on 0.017-0.019 (median 0.018), 0.120-0.157 % | off1/off2 0.013-0.018 (median 0.018), 0.085-0.140 % | 0.000-0.007, one pair identical to the bit |
| Windows (launches off1, on, off2, on2, off3) | 0.140-0.193 mean, 0.94-1.42 % (6 pairs of launches) | 0.157-0.189 mean, 1.14-1.42 % (3 pairs) | median 0.025-0.034, max 0.039 |

Windows ran five launches instead of three: off1/on came out a little above off1/off2. The highest off/on values all
involve off1, which is just as far from off3 (0.185); every off/on pair without off1 sits at or below the off/off
floor. On/on: 0.135-0.147. No MDI signature on either machine.

### MCP conformance

Both machines, run (a): `2190 checks passed, 0 failed.`

### Captures

macOS: 15 files added (13 screenshots, the conformance screenshot and GPU memory report), all proven and deleted.
Windows: 18 (16 screenshots, the conformance pair), all proven and deleted. Both folders back to their earlier
listing.

## Observations

- **The growth takes three steps where Linux took two.** That is not a defect. The buffer is sized at each frame for
  what the unlit list holds that frame. The balls are added over several frames while they fall, so an intermediate
  frame with about 2060 visible balls asks for 4096. Linux's 5000-ball run also went 1024 → 4096.
- **The pose (0, 1200, 1500) of the protocol is not where the camera ends.** macOS read `Act.getPosition()` back:
  (0, 1200, 1500) right after `setPosition`, then (0.000000, 126.250000, 127.750000) 4 s later, free-fly on or off.
  This is `Scene::insideBoundaries()` clamping the player's capsule into the world box (physics doc 06 § The world
  boundaries hold the kinematic characters too). The Linux run did not read the position back. With the same code,
  its "pose (0, 1200, 1500)" was most likely the same clamped pose, about 128 m up and back, pitched down about 39°.
  The draw counts of every run were measured from that pose, so they still compare.
- **`doom-loader` cannot run on macOS as written.** Its IWAD path is hard-coded (`DefaultWADPath`,
  `/usr/share/games/doom/doom.wad`), and macOS's `/usr/share` is read-only under SIP. The load ends with
  `WAD file not found` then `Unable to create the built-in scene 'doom-loader' !`. This concerns the testbed, not the
  engine.
- **The noise floor depends on the machine.** At rest, between two launches: Apple M6 about 0.018, RTX 3070 Ti
  0.12-0.14, RTX 3500 Ada 0.16-0.19.
- **Untested on AMD.**

## References

- Linux run: `2026-12-16-rtx-3070-ti-mdi-regular-programs`.
- Graphics doc 26-17 (multi-draw indirect), physics doc 06 (world boundaries).
- `docs/static-analysis-ledger.md`, lot C3 row.
- Closed items: `mdi-batch-cap-drops-draws`, `mdi-draws-instanced-batches-wrong`,
  `mdi-wrong-texture-after-first-frame`.
