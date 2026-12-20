---
id: portable-trigonometry-migration
title: Route the remaining direct trigonometric, exponential, logarithm and power calls of emeraude-engine through the Math wrappers
status: open
priority: unranked
scope: src/Graphics, src/Scenes, src/Animations
opened: 2026-12-18
tags: [determinism, floating-point, math, gate]
---

# Route the remaining direct trigonometric, exponential, logarithm and power calls of emeraude-engine through the Math wrappers

## Why

Owner, 2026-12-17: every trigonometric call goes through emeraude-base's `Math::sine()` / `cosine()` / `tangent()` /
`arcTangent2()` (`Math/Base.hpp`), never `std::sin` / `cos` / `tan` / `atan2` directly. With
`EMERAUDE_PORTABLE_FLOATING_POINT` a `float` then gets the same bits on Linux, Windows and macOS (the libm of each OS
rounds those functions differently: emeraude-base `docs/subsystems/source-tree/32-math-correctly-rounded.md`), which is
what a replay or a lockstep simulation needs. The physics, the city and the tile world were migrated first (they are what
the replay testbed proves); the files below were frozen as found, in projet-alpha's `tools/gate/portable-math-allowlist.txt`,
by the gate step `portable-math` (projet-alpha `tools/gate/gate.py`, in the `commit` profile): a new direct call fails the
gate, an entry's count only goes DOWN.

## Since 2026-12-20: the exponentials, logarithms and powers too

Owner decision 2026-12-20 ("Étendre l'item trigo"): this item also owns the direct `std::exp` / `exp2` / `log` / `log2`
/ `log10` / `pow` / `tanh` calls, routed through `Math::exponential()` / `exponential2()` / `logarithm()` /
`logarithm2()` / `logarithm10()` / `power()` / `hyperbolicTangent()` (emeraude-base, the same day: CORE-MATH's binary32
functions; MSVC's UCRT is not correctly rounded on any of them, emeraude-base run
`2026-12-20-i7-13850hx-msvc-ucrt-exp-log-pow`). The gate's `portable-math` step counts them since that day; their
entries carry this item's name. UE5 and Unity call the platform's libm on the CPU: neither gives these bits across OS. Read on 2026-12-20, none of the exponential sites reaches the physics today: `getAngularDragFactor()`'s one caller
(`MovableTrait`) passes `WorldPhysicsUpdateCycleDurationS` as the time step, an exponent of exactly 1;
`getStandardPressure()` and `getAirDensity()` have no caller; `Scene`'s `pow` gains are audio.

## What remains

Migrate each file (a `double` stays a `double`: the wrappers send it to the standard library; a structural square or
cube is a multiplication, never a `pow()`), then lower or remove its entry in projet-alpha's
`tools/gate/portable-math-allowlist.txt` in the same change. The allow-list is the authoritative list, file by file
with its count: 54 files, 145 lines for emeraude-engine on 2026-12-20 (trigonometry and the exponential family
together).

## ⚠️ Traps

- A local variable named `sine` / `cosine` hides the wrapper in its own initializer (`const auto sine = sine(x)`):
  rename the variable (emeraude-base source-tree doc 32).
- A migrated computation feeding the PHYSICS changes its bits with the option On: run the physics bench
  (`physics-bench.py --compare`) and say so; a rendering-only site changes nothing measurable.
- The gate counts LINES with a direct call (code only, comments and strings ignored).

## References

- emeraude-base `docs/subsystems/source-tree/32-math-correctly-rounded.md`, engine `docs/physics-system.md` § The same
  bits on every OS, engine `docs/subsystems/scenes/28-physics-digest-and-replay.md`.
- projet-alpha `.claude/skills/cascade-gate/SKILL.md` § 2 (`portable-math`).
