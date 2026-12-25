---
id: quality-level-from-the-view-motion
title: One quality level in the renderer, from the motion of the view, that any algorithm reads
status: in-progress
priority: unranked
scope: Graphics/Renderer, Graphics/FrameView, then each effect
opened: 2026-12-25
tags: [quality, performance, perception, parity]
---

# One quality level in the renderer, from the motion of the view, that any algorithm reads

## Why

Owner, 2026-12-25: "quand le joueur se déplace et bouge, il ne peut pas voir les détails, l'image bouge. donc on peut réduire
cette qualité. Cela à deux bénéfices ! Le calcule est moins lourd et rend le mouvement fluide, et quand on s'arrête pour
regarder, c'est plus joli." Then, generalized: "j'aimerais que tu généralises un paramètres dans le renderer pour le mouvement
caméra qui citerait une niveau de qualité questionnable par n'importe quelle algo, pour savoir jusqu'ou il a besoin d'aller dans
le détails"; "un paramètre général du renderer pour qu'il sache s'il doit pousser la qualité à fond ou pas."

## Decided (owner, 2026-12-25)

- At rest the quality goes up to the player's setting, never beyond it.
- Every effect is to read the level, the lighting included.

## The design (shown to the owner, to be tried)

- Its name in the code: `PerceptualQualityFactor` (PQF).
- One number, from 0 (the image moves fast) to 1 (the eye rests), computed once per frame from the view of this frame and of the
  previous one. The input is the speed of the IMAGE, in screen heights per second, never the speed of the player in metres.
- Down at once, back up smoothly.
- Always 1 for a capture and a recording.
- The threshold speeds come from a trial with the owner.

## What remains

- [ ] The level itself, with a way to read it and to pin it from the console.
- [ ] The relief first (`surface-relief-as-an-engine-standard`), then each effect in turn, each one with its gain measured.

## Traps

- An effect with a temporal history (indirect light, reflections, anti-aliasing) may flicker or restart when its sample count or its
  resolution changes: check the picture at each change of level.
- A value read when a pipeline or a target is BUILT cannot follow the level: a rebuild on every movement would cost more than it
  saves, and stutter.
- A measurement needs the level pinned, or two runs do not compare. A cut or a teleport is not a movement.
- Known limit: a followed character stays sharp to the eye while the scene moves. A slow pan still shows the details.
- `quality-tier-distance-driver` drives a shader tier from the distance: another input, not to be merged by accident.

## References

Abstracts and summaries read, not the full texts:

- M. Reddy, "Perceptually Modulated Level of Detail for Virtual Environments", PhD thesis, University of Edinburgh, 1997.
- L. Yang et al., "Visually Lossless Content and Motion Adaptive Shading in Games", Proc. ACM Comput. Graph. Interact. Tech. 2(1),
  article 6, 2019.
- Unreal Engine 5: dynamic resolution driven by the GPU time. Unity: the same, plus a URP sample deriving the shading rate from
  the velocity. No general level read by every algorithm was found in either.
