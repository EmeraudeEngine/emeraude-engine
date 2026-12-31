---
id: ragdoll-begins-with-a-limb-through-a-wall
title: A character who dies against a wall keeps the limb its clip put through it
status: open
priority: high
scope: Scenes/Ragdoll.cpp (start()), Animations/RagdollRig (emeraude-base) if a pose has to be folded
opened: 2026-12-31
tags: [ragdoll, physics, animation, defect]
---

# A character who dies against a wall keeps the limb its clip put through it

## Why

The death clip knows no wall. When the physics takes the body over, a limb may already be inside a solid, or on its other side. The bodies are made there, and nothing brings them back.

Seen on 2026-12-31, `ragdoll-debug scene=deaths` (`projet-alpha`), the paladin killed 50 cm in front of a wall 20 cm thick (its faces at z = -1.10 and -1.30), at the first cycle of the bodies: the
knee at z = -0.92, the middle of the shin at -1.14, inside the wall, the ankle at -1.31, the foot behind it. Asleep 112 cycles later, the ankle 47° beyond its limit, the shin half in the ground.
Three turns out of five in one launch: it depends on the clip that is drawn.

Unreal and Unity begin from the pose of the clip as well and have the same defect: a target, not a reference.

## What remains

The owner chooses how:

- **The hand-over comes sooner**: during a death clip, a ray from the pelvis along each limb; the first one that meets a fixed solid gives the body to the physics, whatever moment the clip had set. The
  limb never enters the wall. One group of rays per cycle and per dying character.
- **The pose is folded back at the hand-over**: from the pelvis outward, a part whose way from its parent crosses a fixed solid is turned until it stays on the near side. It also covers a blast that
  strikes a character whose clip was already through a wall. The mesh jumps, unless that turn is faded.

## ⚠️ Traps

- A living character's sword and hands go through walls every day: only what begins a fall is looked at.
- The ground is a solid too: a clip that lies on it enters it by a few centimetres, which the contacts already push out.
- The scene is the same at every launch: vary the place and the heading on purpose to have more than one sample.

## References

- `docs/subsystems/scenes/33-ragdolls.md` § Known gaps; run `docs/rundb/2026-12-31-rtx-3070-ti-ragdoll-the-same-at-every-launch.md`.
