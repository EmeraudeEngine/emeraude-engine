---
id: skeletal-animation-retargeting
title: Retarget an animation clip from one skeleton to another
status: parked
priority: low
scope: Animations
opened: 2026-08-31
tags: [animation, skeleton, mocap]
---

# Retarget an animation clip from one skeleton to another

**Parked by the owner, 2026-12-27**: an idea, not a defect and not urgent; set aside so that the board shows the work in progress. Taken up on their word.

## Why

`Animations::SkeletalAnimator` can only play a clip authored against the very skeleton it holds.
Everything else poses the wrong joints, silently. That locks the engine out of every motion-capture
library, every AI motion source, and any reuse of one animation set across characters of different
proportions.

Nothing in the cascade does this — `rg "retarget"` over `emeraude-engine/src` and
`emeraude-base/src` finds no skeletal code (only two unrelated render-pass comments in `SSGI.cpp` / `RTGI.cpp`).
It is listed under "Remaining Work" in `docs/subsystems/animations/02-animations-specific-rules.md:294-302`,
with the `LeftLeg` thigh/shin naming trap.

**Owner decision (2026-08-30): a chantier of its own, generic and measured first**, not a
by-product of any particular motion source. It pays for itself independently of what feeds it.

**Owner direction (2026-08-31): write it to RUNTIME constraints.** The stated ambition is an engine
that generates animation during play, so the retargeter must be callable while the game runs.

⚠️ **"Runtime" here does NOT mean per-frame, and the distinction sets the bar.** One generation
produces a whole clip — seconds of motion at once — so retargeting runs **once per clip, on a
background thread**, then the result is played like any other animation. The requirement is
therefore *callable during play without stalling the loop*: allocation discipline, thread safety,
no hidden blocking. It is not extreme micro-optimisation. Measured context: generating 4 s of
motion costs 1.6 s at 20 diffusion steps (see [`../text-to-motion-kimodo.md`](../text-to-motion-kimodo.md)),
so the retarget is a small fraction of a cost that is already asynchronous.

## What remains

A prototype in Python proved the whole thing end to end and produced every number the C++ needs.
See [`../animation-retargeting.md`](../animation-retargeting.md) — mathematics, the SOMA-30
reference skeleton, the joint mapping, the traps, and the verification protocol.

- [ ] `Animations::Retargeter` — a joint correspondence table plus the bind-pose delta, producing
      an `AnimationClip` targeting the destination skeleton's joint indices.
- [ ] Root translation scaled by the **leg-length ratio** (not the stature). Coordinate with
      [`root-motion-mode.md`](root-motion-mode.md), which decides who consumes it.
      ⚠️ The HEIGHT is an affine map, not a scale — [`../animation-retargeting.md`](../animation-retargeting.md) § 8.3.
- [ ] Unmapped target joints keep their **rest** local rotation — never a zeroed quaternion.
- [ ] Explicit mapping for **prop bones** (`Sword_joint`, `Shield_joint`): they have no source
      counterpart and geometric proximity is not a substitute.
- [ ] A ground-contact pass. Measured residual after retargeting Kimodo onto the Paladin:
      **2 to 5 cm** of foot penetration, caused by the proportion mismatch, not by the source.
      ⚠️ Re-measure first: the scaled height alone predicts 4.6 cm of it (§ 8.3 of the reference).
- [ ] A **clip serializer**. `AnimationClipResource` loads from a path, a JSON value or memory, but
      nothing writes one back, so a retargeted clip does not survive the session.

## ⚠️ Traps

- **`LeftLeg` denotes a different bone in each skeleton** — the thigh in SOMA, the shin in Mixamo.
  The skeleton's own file names its limbs, its back and its head since 2026-12-30 (animations doc 11 § The file): the table starts from it. A by-name mapping (which `FBXLoader::loadAnimationClipsOnly()` already does for split-animation
  FBX) breaks the legs with no warning. Resolve through an explicit table.
- **The bind-pose delta vanishes only when both rest poses are the same pose with identity rest
  rotations.** True for SOMA↔Mixamo (both T-poses), false in general. Implementing the trivial case
  and calling it done produces a permanently twisted character on the first A-pose source.
- **`play()` takes the CLIP's own name, never the resource key**, and returns a bool that must be
  read — the documented cause of `asset-loader` cycling nothing.
- Verification order that isolates failures: **identity first** (retarget a skeleton onto itself,
  demand a bit-identical result), then rest pose, then proportions, then contact.

## References

- [`../animation-retargeting.md`](../animation-retargeting.md) — the full reference
- [`../text-to-motion-kimodo.md`](../text-to-motion-kimodo.md) — the source it was proven against
- [`root-motion-mode.md`](root-motion-mode.md) — the root translation's consumer
- Working Python prototype: `dependencies/kimodo.cpp/tools/`, with its own `README.md`. Replaying
  the chain reproduces its glTF output **byte for byte** — the regression test if it is ever
  touched. ⚠️ The checkout is **unversioned**: the prototype exists on this workstation only.
